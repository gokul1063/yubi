#include "pricing.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace bond {

const char* status_name(SolveStatus s) {
    switch (s) {
        case SolveStatus::OK: return "OK";
        case SolveStatus::NO_CONVERGENCE: return "NO_CONVERGENCE";
        case SolveStatus::PRICE_OUT_OF_RANGE: return "PRICE_OUT_OF_RANGE";
        case SolveStatus::BAD_INPUT: return "BAD_INPUT";
    }
    return "UNKNOWN";
}

namespace {

struct Built {
    Schedule schedule;
    std::vector<CashFlow> flows;       // future flows only (payment > settlement)
    std::vector<int> flow_period;      // index into schedule.periods per flow
    std::vector<double> times;         // year fraction settlement -> cash-flow date
    int settlement_period = -1;
    double accrued = 0.0;
    double frequency = 1.0;
};

PriceResult fail(SolveStatus status, const std::string& message, const Date& settlement) {
    PriceResult r;
    r.status = status;
    r.message = message;
    r.settlement = settlement;
    return r;
}

RefPeriod ref_of(const CouponPeriod& p, Frequency frequency) {
    return RefPeriod{p.accrual_start, p.accrual_end, frequency_value(frequency)};
}

double period_fraction(const BondSpec& spec, const CouponPeriod& p) {
    if (spec.daycount == DayCount::ACT_ACT_ICMA) {
        const RefPeriod ref = ref_of(p, spec.frequency);
        return year_fraction(spec.daycount, p.accrual_start, p.accrual_end, &ref);
    }
    return year_fraction(spec.daycount, p.accrual_start, p.accrual_end);
}

// Year fraction between two arbitrary dates using the bond's convention. ICMA
// needs the current coupon period as its reference period.
double dated_fraction(const BondSpec& spec, const CouponPeriod& period, const Date& start,
                      const Date& end) {
    if (spec.daycount == DayCount::ACT_ACT_ICMA) {
        const RefPeriod ref = ref_of(period, spec.frequency);
        return year_fraction(spec.daycount, start, end, &ref);
    }
    return year_fraction(spec.daycount, start, end);
}

bool build(const BondSpec& spec, const Date& settlement, Built& out, std::string& error) {
    if (!(spec.face > 0.0)) {
        error = "face must be positive";
        return false;
    }
    if (!(spec.coupon_rate >= 0.0)) {
        error = "coupon rate must be non-negative";
        return false;
    }
    if (!spec.issue.valid() || !spec.maturity.valid()) {
        error = "issue and maturity must be valid dates";
        return false;
    }
    if (!(spec.issue < spec.maturity)) {
        error = "issue must be before maturity";
        return false;
    }
    if (!(settlement >= spec.issue) || !(settlement < spec.maturity)) {
        error = "settlement must satisfy issue <= settlement < maturity";
        return false;
    }

    try {
        out.schedule = generate_schedule(spec.issue, spec.maturity, spec.frequency, spec.end_of_month,
                                         spec.bdc, spec.calendar);
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }

    const int f = frequency_value(spec.frequency);
    out.frequency = static_cast<double>(f);

    // The settlement period is the first coupon that has not yet been paid.
    for (size_t i = 0; i < out.schedule.periods.size(); ++i) {
        if (out.schedule.periods[i].payment > settlement) {
            out.settlement_period = static_cast<int>(i);
            break;
        }
    }
    if (out.settlement_period < 0) {
        error = "settlement is on or after the final payment date";
        return false;
    }

    const CouponPeriod& sp = out.schedule.periods[out.settlement_period];
    if (settlement > sp.accrual_start && settlement < sp.accrual_end) {
        const RefPeriod ref = ref_of(sp, spec.frequency);
        out.accrued = spec.face * spec.coupon_rate *
                      year_fraction(spec.daycount, sp.accrual_start, settlement, &ref);
    } else if (settlement >= sp.accrual_end) {
        out.accrued = spec.face * spec.coupon_rate * period_fraction(spec, sp);
    } else {
        out.accrued = 0.0;
    }
    if (!std::isfinite(out.accrued)) {
        error = "accrued interest is not finite";
        return false;
    }

    // Discounting follows the coupon-period chain used by QuantLib: the first
    // (possibly partial) period contributes couponPeriod - accruedPeriod, and
    // every later period contributes coupon-to-coupon. This is required for
    // non-additive conventions such as 30/360 around month ends.
    Date last_date = settlement;
    double cumulative_time = 0.0;
    for (size_t i = static_cast<size_t>(out.settlement_period); i < out.schedule.periods.size(); ++i) {
        const CouponPeriod& p = out.schedule.periods[i];
        double dt = 0.0;
        if (last_date != p.accrual_start) {
            dt = dated_fraction(spec, p, p.accrual_start, p.payment) -
                 dated_fraction(spec, p, p.accrual_start, last_date);
        } else {
            dt = dated_fraction(spec, p, last_date, p.payment);
        }
        if (!std::isfinite(dt) || !(dt >= 0.0)) {
            error = "invalid discounting time";
            return false;
        }
        cumulative_time += dt;
        last_date = p.payment;

        const double fraction = period_fraction(spec, p);
        double amount = spec.face * spec.coupon_rate * fraction;
        const bool redemption = (i + 1 == out.schedule.periods.size());
        if (redemption) amount += spec.face;
        if (!std::isfinite(fraction) || !std::isfinite(amount)) {
            error = "non-finite coupon amount";
            return false;
        }
        if (amount == 0.0) continue;

        const double t = cumulative_time;
        if (!(t >= 0.0) || !std::isfinite(t)) {
            error = "invalid discounting time";
            return false;
        }
        out.flows.push_back(CashFlow{p.payment, amount, redemption});
        out.flow_period.push_back(static_cast<int>(i));
        out.times.push_back(t);
    }

    if (out.flows.empty()) {
        error = "no future cash flows";
        return false;
    }
    return true;
}

// Dirty price plus risk statistics at a given annual yield.
bool evaluate(const Built& b, double yield, double& dirty, double& macaulay, double& convexity,
              std::string& error) {
    const double f = b.frequency;
    if (!(yield > -f)) {
        error = "yield must be greater than -frequency";
        return false;
    }
    const double base = 1.0 + yield / f;

    double price = 0.0;
    double weighted = 0.0;
    double convex = 0.0;
    for (size_t i = 0; i < b.flows.size(); ++i) {
        const double t = b.times[i];
        const double discount = std::pow(base, -f * t);
        const double pv = b.flows[i].amount * discount;
        if (!std::isfinite(pv)) {
            error = "price overflow";
            return false;
        }
        price += pv;
        weighted += t * pv;
        convex += pv * t * (t + 1.0 / f);
    }
    if (!(price > 0.0) || !std::isfinite(price)) {
        error = "non-finite price";
        return false;
    }
    dirty = price;
    macaulay = weighted / price;
    convexity = convex / price / (base * base);
    return true;
}

void fill_risk(PriceResult& r, const Built& b, double yield) {
    double dirty = 0.0, macaulay = 0.0, convexity = 0.0;
    std::string error;
    if (!evaluate(b, yield, dirty, macaulay, convexity, error)) return;
    r.dirty = dirty;
    r.clean = dirty - b.accrued;
    r.accrued = b.accrued;
    r.macaulay = macaulay;
    r.modified = macaulay / (1.0 + yield / b.frequency);
    r.convexity = convexity;
    r.dv01 = dirty * r.modified * 1e-4;
    r.periods = b.schedule.periods;
    r.cashflows = b.flows;
}

}  // namespace

Schedule schedule_for(const BondSpec& spec) {
    return generate_schedule(spec.issue, spec.maturity, spec.frequency, spec.end_of_month, spec.bdc,
                             spec.calendar);
}

PriceResult price_from_yield(const BondSpec& spec, const Date& settlement, double yield) {
    Built built;
    PriceResult r;
    r.settlement = settlement;
    std::string build_error;
    if (!build(spec, settlement, built, build_error)) {
        return fail(SolveStatus::BAD_INPUT, build_error, settlement);
    }

    double dirty = 0.0, macaulay = 0.0, convexity = 0.0;
    std::string error;
    if (!evaluate(built, yield, dirty, macaulay, convexity, error)) {
        return fail(SolveStatus::BAD_INPUT, error, settlement);
    }

    r.status = SolveStatus::OK;
    r.ytm = yield;
    fill_risk(r, built, yield);
    return r;
}

PriceResult price_from_clean(const BondSpec& spec, const Date& settlement, double clean_price) {
    Built built;
    PriceResult r;
    r.settlement = settlement;
    std::string build_error;
    if (!build(spec, settlement, built, build_error)) {
        return fail(SolveStatus::BAD_INPUT, build_error, settlement);
    }

    const double target = clean_price + built.accrued;
    if (!(target > 0.0) || !std::isfinite(target)) {
        return fail(SolveStatus::PRICE_OUT_OF_RANGE, "clean price plus accrued must be positive", settlement);
    }

    const double f = built.frequency;
    const double lo = -0.5 * f;  // (1 + y/f) = 0.5 remains numerically safe
    double hi = 1.0;

    auto price_at = [&](double y, double& p) -> bool {
        double mac = 0.0, conv = 0.0;
        std::string err;
        return evaluate(built, y, p, mac, conv, err);
    };

    double p_lo = 0.0, p_hi = 0.0;
    if (!price_at(lo, p_lo)) {
        return fail(SolveStatus::PRICE_OUT_OF_RANGE, "cannot bracket at the negative-yield end", settlement);
    }
    if (p_lo < target) {
        return fail(SolveStatus::PRICE_OUT_OF_RANGE, "target price above the model maximum", settlement);
    }
    if (!price_at(hi, p_hi)) {
        return fail(SolveStatus::NO_CONVERGENCE, "cannot evaluate price at the high-yield end", settlement);
    }
    while (p_hi > target && hi < 1e6) {
        hi *= 2.0;
        if (!price_at(hi, p_hi)) break;
    }
    if (!(p_hi < target) && !(std::fabs(p_hi - target) <= 1e-12 * std::max(1.0, target))) {
        return fail(SolveStatus::PRICE_OUT_OF_RANGE, "target price below the model minimum", settlement);
    }

    double a = lo;
    double b = hi;
    double y = 0.05;
    if (!(y > a && y < b)) y = 0.5 * (a + b);

    const double tolerance = 1e-12 * std::max(1.0, target);
    bool converged = false;
    for (int iter = 0; iter < 200; ++iter) {
        double p = 0.0;
        if (!price_at(y, p)) {
            return fail(SolveStatus::NO_CONVERGENCE, "price evaluation failed while solving", settlement);
        }
        const double error = p - target;
        if (std::fabs(error) <= tolerance) {
            converged = true;
            break;
        }
        if (error > 0.0) {
            a = y;
        } else {
            b = y;
        }

        // Analytic derivative of the dirty price with respect to yield.
        double derivative = 0.0;
        const double base = 1.0 + y / f;
        for (size_t i = 0; i < built.flows.size(); ++i) {
            const double t = built.times[i];
            const double pv = built.flows[i].amount * std::pow(base, -f * t);
            derivative += -t * pv / base;
        }

        double next = y - error / derivative;
        if (!std::isfinite(next) || !(next > a && next < b)) {
            next = 0.5 * (a + b);
        }
        if (std::fabs(next - y) <= 1e-15 * std::max(1.0, std::fabs(y))) {
            y = next;
            converged = true;
            break;
        }
        y = next;
    }

    if (!converged) {
        return fail(SolveStatus::NO_CONVERGENCE, "yield solver did not converge", settlement);
    }

    r.status = SolveStatus::OK;
    r.ytm = y;
    fill_risk(r, built, y);
    return r;
}

}  // namespace bond
