#include "pricing.h"
#include "schedule.h"
#include "calendar.h"
#include <cmath>
#include <algorithm>

namespace bond {

// ============================================================================
// Duration and convexity implementations
// ============================================================================

double compute_macaulay_duration(const std::vector<CashFlow>& schedule,
                                 double ytm, double settlement_time) {
    // Macaulay = sum(t * PV(CF_t)) / Price
    // where t is time from settlement in years, PV = CF * exp(-yt)
    double discounted_sum = 0.0;  // This is the price
    double time_weighted_sum = 0.0;

    for (const auto& cf : schedule) {
        double df = std::exp(-ytm * cf.time);
        double pv = cf.amount * df;
        discounted_sum += pv;
        time_weighted_sum += cf.time * pv;
    }

    if (discounted_sum <= 0.0) return 0.0;
    return time_weighted_sum / discounted_sum;
}

double compute_convexity(const std::vector<CashFlow>& schedule,
                         double ytm, double settlement_time) {
    // Convexity = sum(t^2 * PV) / Price / (1+ytm)^2
    double price = 0.0;
    double time_weighted2_sum = 0.0; // sum(t^2 * PV)

    for (const auto& cf : schedule) {
        double df = std::exp(-ytm * cf.time);
        double pv = cf.amount * df;
        price += pv;
        time_weighted2_sum += (cf.time * cf.time) * pv;
    }

    if (price <= 0.0) return 0.0;
    return time_weighted2_sum / price / ((1.0 + ytm) * (1.0 + ytm));
}

double compute_dv01(const std::vector<CashFlow>& schedule, double ytm) {
    // DV01 = -dP/dy * 0.0001
    // dP/dy = -sum(t * CF * exp(-yt)) = -time_weighted_pv_sum
    // So DV01 = sum(t * CF * exp(-yt)) * 0.0001

    double time_weighted_pv = 0.0;
    for (const auto& cf : schedule) {
        double df = std::exp(-ytm * cf.time);
        time_weighted_pv += cf.time * cf.amount * df;
    }

    // DV01 = positive value representing price drop for 1bp increase in yield
    // Since dP/dy is negative, -dP/dy is positive
    return time_weighted_pv * 0.0001;
}

// ============================================================================
// Full pricing function implementation
// ============================================================================

bool price_bond(double face, double coupon_rate, int32_t frequency,
                int issue_yy, int issue_mm, int issue_dd,
                int mat_yy, int mat_mm, int mat_dd,
                int sett_yy, int sett_mm, int sett_dd,
                BusinessDayConvention conv,
                const HolidayCalendar& cal,
                DayCount daycount_conv,
                double& dirty_price, double& clean_price,
                double& accrued_interest,
                double& ytm_out, bool& success,
                double& dv01, double& macaulay_output,
                double& modified_output) {
    // Avoid shadowing: use ytm_val instead of ytm
    // Generate schedule
    std::vector<CashFlow> schedule;
    std::tuple<int,int,int> first_coupon;

    int32_t n_cf = generate_schedule(face, coupon_rate, frequency,
                                      issue_yy, issue_mm, issue_dd,
                                      mat_yy, mat_mm, mat_dd,
                                      sett_yy, sett_mm, sett_dd,
                                      conv, cal, schedule, first_coupon);

    if (n_cf <= 0) {
        success = false;
        return false;
    }

    // Determine last coupon date on or before settlement
    // First adjust maturity to business days to get mat_y, mat_m, mat_d
    auto [mat_y, mat_m, mat_d] = adjust_business_day(mat_yy, mat_mm, mat_dd, conv, cal);

    // Get settlement day from adjust_business_day
    auto [sett_y, sett_m, sett_d] = adjust_business_day(sett_yy, sett_mm, sett_dd, conv, cal);

    int64_t sett_ord = date_to_ordinal(sett_y, sett_m, sett_d);

    // Re-generate coupon dates to find the last one before settlement
    struct CouponDate {
        int64_t ordinal;
        int y, m, d;
    };
    std::vector<CouponDate> all_coupons;

    int interval_months = 12 / frequency;
    int cy = mat_y, cm = mat_m, cd = mat_d;

    // Generate coupons going backward from maturity
    for (int i = 0; i < 100; i++) {
        auto [adj_y, adj_m, adj_d] = adjust_business_day(cy, cm, cd, conv, cal);
        int64_t ord = date_to_ordinal(adj_y, adj_m, adj_d);
        all_coupons.push_back({ord, adj_y, adj_m, adj_d});

        // Check if we've gone past the issue date
        int64_t issue_ord = date_to_ordinal(issue_yy, issue_mm, issue_dd);
        if (ord <= issue_ord) break;

        // Step backward
        int new_m = cm - interval_months;
        int new_y = cy;
        while (new_m <= 0) { new_m += 12; new_y--; }
        int max_d = days_in_month(new_y, new_m);
        cd = (cd > max_d) ? max_d : cd;
        cm = new_m;
        cy = new_y;

        if (i > 200) break; // safety
    }

    // Sort and find last coupon <= settlement
    std::sort(all_coupons.begin(), all_coupons.end(),
              [](const CouponDate& a, const CouponDate& b) { return a.ordinal < b.ordinal; });

    int last_coupon_idx = -1;
    int last_coupon_y = 0, last_coupon_m = 0, last_coupon_d = 0;
    bool found_last = false;

    for (int i = static_cast<int>(all_coupons.size()) - 1; i >= 0; i--) {
        if (all_coupons[i].ordinal <= sett_ord) {
            last_coupon_idx = i;
            break;
        }
    }

    if (last_coupon_idx >= 0) {
        last_coupon_y = all_coupons[last_coupon_idx].y;
        last_coupon_m = all_coupons[last_coupon_idx].m;
        last_coupon_d = all_coupons[last_coupon_idx].d;
        found_last = true;
    }

    // Compute accrued interest
    accrued_interest = compute_accrued_interest(
        schedule, sett_y, sett_m, sett_d,
        last_coupon_y, last_coupon_m, last_coupon_d,
        face, coupon_rate, frequency);

    // Solve for YTM: find y such that PV(y) = price_at_coupon
    // Compute price at coupon_rate first
    double price_at_coupon = 0.0;
    for (const auto& cf : schedule) {
        double df = std::exp(-coupon_rate * cf.time);
        price_at_coupon += cf.amount * df;
    }

    // Bisection to find ytm where PV = price_at_coupon
    double y_lo = 0.0;
    double y_hi = 1.0; // 100% yield
    double target = price_at_coupon;

    // Expand upper bracket if needed
    for (int expand = 0; expand < 30; expand++) {
        double pv_hi = 0.0;
        for (const auto& cf : schedule) {
            pv_hi += cf.amount * std::exp(-y_hi * cf.time);
        }
        if (pv_hi < target) break;
        y_hi *= 2.0;
        if (y_hi > 100.0) { y_hi = 100.0; break; }
    }

    // Bisection - use local ytm_val to avoid shadowing
    double ytm_val = coupon_rate; // start with coupon rate
    for (int iter = 0; iter < 50; iter++) {
        double pv = 0.0;
        for (const auto& cf : schedule) {
            pv += cf.amount * std::exp(-ytm_val * cf.time);
        }
        if (std::abs(pv - target) < 1e-12) break;
        if (pv > target) {
            y_lo = ytm_val;
        } else {
            y_hi = ytm_val;
        }
        ytm_val = (y_lo + y_hi) / 2.0;
        if (y_hi - y_lo < 1e-15) break;
    }

    // Compute clean price = PV of schedule at YTM
    double clean = 0.0;
    for (const auto& cf : schedule) {
        double df = std::exp(-ytm_val * cf.time);
        clean += cf.amount * df;
    }

    // Compute dirty price = clean + accrued interest
    double dirty = clean + accrued_interest;

    // Compute risk measures
    macaulay_output = compute_macaulay_duration(schedule, ytm_val, 0.0);
    modified_output = compute_modified_duration(macaulay_output, ytm_val);
    dv01 = compute_dv01(schedule, ytm_val);

    // Set outputs - assign through reference parameters
    dirty_price = dirty;
    clean_price = clean;
    ytm_out = ytm_val;
    success = true;

    return true;
}

double price_bond_flat_yield(double face, double coupon_rate, int32_t frequency,
                              int issue_yy, int issue_mm, int issue_dd,
                              int mat_yy, int mat_mm, int mat_dd,
                              int sett_yy, int sett_mm, int sett_dd,
                              double flat_yield,
                              BusinessDayConvention conv,
                              const HolidayCalendar& cal,
                              DayCount daycount_conv) {
    // Generate schedule
    std::vector<CashFlow> schedule;
    std::tuple<int,int,int> first_coupon;

    int32_t n_cf = generate_schedule(face, coupon_rate, frequency,
                                      issue_yy, issue_mm, issue_dd,
                                      mat_yy, mat_mm, mat_dd,
                                      sett_yy, sett_mm, sett_dd,
                                      conv, cal, schedule, first_coupon);

    if (n_cf <= 0) return 0.0;

    // Compute dirty price by discounting cash flows at flat_yield
    double dirty_price = 0.0;
    for (const auto& cf : schedule) {
        double df = std::exp(-flat_yield * cf.time);
        dirty_price += cf.amount * df;
    }

    // Compute accrued interest (simplified: assume 0 for now)
    double accrued_interest = 0.0;

    // Clean price = dirty - accrued
    double clean_price = dirty_price - accrued_interest;

    return dirty_price;
}

} // namespace bond