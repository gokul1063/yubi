#include "schedule.h"
#include "pricing.h"
#include "calendar.h"
#include <cmath>
#include <algorithm>

namespace bond {

// ============================================================================
// Date ordinal conversion
// ============================================================================

// Use date_to_ordinal from daycount.h - no _int suffix

// ============================================================================
// Schedule generation
// ============================================================================

int32_t generate_schedule(double face, double coupon_rate, int32_t frequency,
                          int issue_yy, int issue_mm, int issue_dd,
                          int mat_yy, int mat_mm, int mat_dd,
                          int sett_yy, int sett_mm, int sett_dd,
                          BusinessDayConvention conv,
                          const HolidayCalendar& cal,
                          std::vector<CashFlow>& schedule,
                          std::tuple<int,int,int>& first_coupon_date) {
    // Input validation
    if (frequency <= 0 || frequency > 12) {
        return -1;
    }
    if (face <= 0.0) {
        return -2;
    }
    if (coupon_rate < 0.0) {
        return -3;
    }

    // Adjust settlement and maturity to business days
    auto [sett_y, sett_m, sett_d] = adjust_business_day(sett_yy, sett_mm, sett_dd, conv, cal);
    auto [mat_y, mat_m, mat_d] = adjust_business_day(mat_yy, mat_mm, mat_dd, conv, cal);

    schedule.clear();

    if (coupon_rate > 0.0) {
        // Generate coupon schedule going backward from maturity
        int interval_months = 12 / frequency;

        // Collect all coupon dates going backward from maturity
        struct CouponDate {
            int64_t ordinal;
            int y, m, d;
        };
        std::vector<CouponDate> all_coupons;

        // Start from the adjusted maturity date
        int cy = mat_y, cm = mat_m, cd = mat_d;

        int max_iterations = 500;
        int iter = 0;

        while (iter < max_iterations) {
            // Adjust this date for business days
            auto [adj_y, adj_m, adj_d] = adjust_business_day(cy, cm, cd, conv, cal);
            int64_t ord = date_to_ordinal(adj_y, adj_m, adj_d);
            all_coupons.push_back({ord, adj_y, adj_m, adj_d});

            // Check if we've gone past the issue date
            int64_t issue_ord = date_to_ordinal(issue_yy, issue_mm, issue_dd);
            if (ord <= issue_ord) break;

            // Step backward by interval_months months
            int new_m = cm - interval_months;
            int new_y = cy;
            while (new_m <= 0) {
                new_m += 12;
                new_y--;
            }
            // Cap day if needed
            int max_d = days_in_month(new_y, new_m);
            cd = (cd > max_d) ? max_d : cd;
            cm = new_m;
            cy = new_y;

            iter++;
        }

        // Remove duplicates (same ordinal)
        std::sort(all_coupons.begin(), all_coupons.end(),
                  [](const CouponDate& a, const CouponDate& b) { return a.ordinal < b.ordinal; });
        all_coupons.erase(std::unique(all_coupons.begin(), all_coupons.end(),
                                     [](const CouponDate& a, const CouponDate& b) {
                                         return a.ordinal == b.ordinal;
                                     }),
                          all_coupons.end());

        // all_coupons[0] is earliest (closest to issue), all_coupons.back() is closest to maturity

        // Find the last coupon on or before settlement
        int64_t sett_ord = date_to_ordinal(sett_y, sett_m, sett_d);

        int last_coupon_idx = -1;
        for (int i = static_cast<int>(all_coupons.size()) - 1; i >= 0; i--) {
            if (all_coupons[i].ordinal <= sett_ord) {
                last_coupon_idx = i;
                break;
            }
        }

        // Find the first coupon after settlement
        int first_after_sett_idx = -1;
        for (size_t i = 0; i < all_coupons.size(); i++) {
            if (all_coupons[i].ordinal > sett_ord) {
                first_after_sett_idx = static_cast<int>(i);
                break;
            }
        }

        // Determine coupon amount per period
        double annual_coupon = face * coupon_rate;
        double coupon_per_period = annual_coupon / frequency;

        // Set first_coupon_date output parameter
        if (first_after_sett_idx >= 0 && first_after_sett_idx < static_cast<int>(all_coupons.size())) {
            first_coupon_date = std::make_tuple(
                all_coupons[first_after_sett_idx].y,
                all_coupons[first_after_sett_idx].m,
                all_coupons[first_after_sett_idx].d);
        } else if (!all_coupons.empty()) {
            // No coupon after settlement; use the earliest
            first_coupon_date = std::make_tuple(
                all_coupons.back().y,
                all_coupons.back().m,
                all_coupons.back().d);
        } else {
            first_coupon_date = std::make_tuple(mat_y, mat_m, mat_d);
        }

        // Identify the last coupon date
        int64_t last_coupon_ord = -1;
        int last_coupon_y = 0, last_coupon_m = 0, last_coupon_d = 0;
        bool found_last = false;

        if (last_coupon_idx >= 0) {
            last_coupon_ord = all_coupons[last_coupon_idx].ordinal;
            last_coupon_y = all_coupons[last_coupon_idx].y;
            last_coupon_m = all_coupons[last_coupon_idx].m;
            last_coupon_d = all_coupons[last_coupon_idx].d;
            found_last = true;
        }

        // Generate cash flows: only those AFTER settlement
        if (first_after_sett_idx >= 0) {
            // Collect coupons after settlement, in chronological order
            std::vector<CouponDate> remaining_coupons;
            for (int i = first_after_sett_idx; i < static_cast<int>(all_coupons.size()); i++) {
                remaining_coupons.push_back(all_coupons[i]);
            }

            // Check if the last one is at maturity
            bool last_is_maturity = false;
            if (!remaining_coupons.empty()) {
                const auto& last = remaining_coupons.back();
                last_is_maturity = (last.y == mat_y && last.m == mat_m && last.d == mat_d);
            }

            // Generate cash flows
            for (size_t i = 0; i < remaining_coupons.size(); i++) {
                const auto& cd = remaining_coupons[i];

                // Time from settlement to this cash flow
                double time_from_settlement = daycount(
                    sett_y, sett_m, sett_d,
                    cd.y, cd.m, cd.d,
                    DayCount::ACT_365F);

                // Determine amount and type
                bool is_coupon = true;
                double amount = 0.0;

                if (is_coupon) {
                    amount = coupon_per_period;
                } else {
                    // Face value payment (only the last at maturity)
                    if (last_is_maturity && i == remaining_coupons.size() - 1) {
                        amount = face;
                    } else {
                        amount = coupon_per_period;
                        is_coupon = true;
                    }
                }

                schedule.push_back({time_from_settlement, amount, is_coupon,
                                    cd.ordinal, "coupon"});
            }

            // Sort schedule by time
            std::sort(schedule.begin(), schedule.end(),
                      [](const CashFlow& a, const CashFlow& b) { return a.time < b.time; });

        } else {
            // No coupons after settlement - only face at maturity
            double dc = daycount(sett_y, sett_m, sett_d, mat_y, mat_m, mat_d, DayCount::ACT_365F);
            schedule.push_back({dc, face, false, date_to_ordinal(mat_y, mat_m, mat_d), "face"});
        }

    } else {
        // Zero-coupon bond: only face value at maturity
        double dc = daycount(sett_y, sett_m, sett_d, mat_y, mat_m, mat_d, DayCount::ACT_365F);
        schedule.push_back({dc, face, false, date_to_ordinal(mat_y, mat_m, mat_d), "face"});
    }

    // Set first_coupon_date
    if (coupon_rate == 0.0) {
        first_coupon_date = std::make_tuple(mat_y, mat_m, mat_d);
    }

    return static_cast<int32_t>(schedule.size());
}

// ============================================================================
// Stub classification
// ============================================================================

StubType classify_stub(int issue_yy, int issue_mm, int issue_dd,
                        int first_coupon_yy, int first_coupon_mm, int first_coupon_dd,
                        int maturity_yy, int maturity_mm, int maturity_dd,
                        int last_coupon_yy, int last_coupon_mm, int last_coupon_dd,
                        int32_t frequency) {
    double full_period_years = 1.0 / frequency;

    // First stub: from issue date to first coupon date
    double first_stub_years = daycount(
        issue_yy, issue_mm, issue_dd,
        first_coupon_yy, first_coupon_mm, first_coupon_dd,
        DayCount::THIRTY_360_US);

    // Last stub: from last coupon date to maturity date
    double last_stub_years = daycount(
        last_coupon_yy, last_coupon_mm, last_coupon_dd,
        maturity_yy, maturity_mm, maturity_dd,
        DayCount::THIRTY_360_US);

    bool first_is_short = (first_stub_years < full_period_years * 0.5);
    bool first_is_long  = (first_stub_years > full_period_years * 1.5);
    bool last_is_short  = (last_stub_years < full_period_years * 0.5);
    bool last_is_long   = (last_stub_years > full_period_years * 1.5);

    if (first_is_short && !last_is_short && !last_is_long) return StubType::SHORT_FIRST;
    if (!first_is_short && last_is_short) return StubType::SHORT_LAST;
    if (first_is_long && !first_is_short) return StubType::LONG_FIRST;
    if (last_is_long && !first_is_long) return StubType::LONG_LAST;

    return StubType::NONE;
}

// ============================================================================
// Accrued interest
// ============================================================================

double compute_accrued_interest(const std::vector<CashFlow>& schedule,
                                 int settlement_y, int settlement_m, int settlement_d,
                                 int last_coupon_y, int last_coupon_m, int last_coupon_d,
                                 double face, double coupon_rate, int32_t frequency) {
    if (coupon_rate == 0.0) return 0.0;

    // Use actual days calculation
    int64_t last_ord = date_to_ordinal(last_coupon_y, last_coupon_m, last_coupon_d);
    int64_t sett_ord = date_to_ordinal(settlement_y, settlement_m, settlement_d);
    int64_t days_since_coupon = last_ord - sett_ord; // should be >= 0

    if (days_since_coupon <= 0) return 0.0;

    // Approximate period days: 1/frequency years = 365/frequency days
    double period_years = 1.0 / frequency;
    double period_days_approx = period_years * 365.0;

    double coupon_amount = face * coupon_rate / frequency;
    double proportion = static_cast<double>(days_since_coupon) / period_days_approx;

    // Clamp proportion
    if (proportion < 0.0) proportion = 0.0;
    if (proportion > 1.0) proportion = 1.0;

    return coupon_amount * proportion;
}

// Helper: actual days between two dates
// Double-precision version for C API compatibility
double stub_actual_days(int sy, int sm, int sd, int ey, int em, int ed) {
    return static_cast<double>(date_to_ordinal(ey, em, ed) - date_to_ordinal(sy, sm, sd));
}

// ============================================================================
// Full pricing function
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
    // Adjust maturity to business days
    auto [mat_y, mat_m, mat_d] = adjust_business_day(mat_yy, mat_mm, mat_dd, conv, cal);
    // Get settlement day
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

    // Bisection - use ytm_val to avoid shadowing parameter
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

    // Set outputs
    dirty_price = dirty;
    clean_price = clean;
    ytm_out = ytm_val;
    success = true;

    return true;
}

// ============================================================================
// Flat yield curve pricing
// ============================================================================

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