#pragma once

#include "daycount.h"
#include "calendar.h"
#include "schedule.h"
#include <vector>
#include <tuple>
#include <cstdint>
#include <stdexcept>

namespace bond {

// ============================================================================
// Yield solver utilities
// ============================================================================

/// Newton-Raphson step for YTM solving (inline - definition in .h)
inline double newton_raphson_step(double y_current, double price_at_y,
                                  double dP_dy) {
    if (std::abs(dP_dy) < 1e-15) {
        return y_current; // derivative too small
    }
    return y_current - (price_at_y / dP_dy);
}

/// Modified duration: Macaulay / (1 + ytm) (inline)
inline double compute_modified_duration(double macaulay_duration, double ytm) {
    if (ytm <= 0.0) return macaulay_duration;
    return macaulay_duration / (1.0 + ytm);
}

/// Macaulay duration: sum(t * PV) / Price (definition in pricing.cpp)
double compute_macaulay_duration(const std::vector<CashFlow>& schedule,
                                 double ytm, double settlement_time);

/// Convexity: sum(t^2 * PV) / Price / (1+ytm)^2 (definition in pricing.cpp)
double compute_convexity(const std::vector<CashFlow>& schedule,
                         double ytm, double settlement_time);

// DV01: price change for 1bp yield move (definition in pricing.cpp)
double compute_dv01(const std::vector<CashFlow>& schedule, double ytm);

// ============================================================================
// Full pricing function
// ============================================================================

/// Price a single bond and compute all risk measures.
/** \\param face Face value
 *  \\param coupon_rate Annual coupon rate (0 for zero-coupon)
 *  \\param frequency Coupon frequency: 1=annual, 2=semi-annual, 4=quarterly, 12=monthly
 *  \\param issue_yy, issue_mm, issue_dd Issue date
 *  \\param mat_yy, mat_mm, mat_dd Maturity date
 *  \\param sett_yy, sett_mm, sett_dd Settlement date
 *  \\param conv Business-day convention
 *  \\param cal Holiday calendar
 *  \\param daycount_conv Day-count convention for accrual and pricing
 *  \\param[out] dirty_price Output dirty price
 *  \\param[out] clean_price Output clean price (dirty - accrued)
 *  \\param[out] accrued_interest Output accrued interest
 *  \\param[out] ytm Output yield-to-maturity (solved from price)
 *  \\param[out] success Whether pricing succeeded
 *  \\param[out] dv01 Output DV01 (price change for 1bp yield move)
 *  \\param[out] macaulay_output Output Macaulay duration in years
 *  \\param[out] modified_output Output Modified duration
 *  \\return true if pricing succeeded */
bool price_bond(double face, double coupon_rate, int32_t frequency,
                int issue_yy, int issue_mm, int issue_dd,
                int mat_yy, int mat_mm, int mat_dd,
                int sett_yy, int sett_mm, int sett_dd,
                BusinessDayConvention conv,
                const HolidayCalendar& cal,
                DayCount daycount_conv,
                double& dirty_price, double& clean_price,
                double& accrued_interest,
                double& ytm, bool& success,
                double& dv01, double& macaulay_output,
                double& modified_output);

// ============================================================================
// Flat yield curve pricing
// ============================================================================

/// Price a bond using a flat yield curve.
/** \\param face Face value
 *  \\param coupon_rate Annual coupon rate
 *  \\param frequency Coupon frequency
 *  \\param issue_yy, issue_mm, issue_dd Issue date
 *  \\param mat_yy, mat_mm, mat_dd Maturity date
 *  \\param sett_yy, sett_mm, sett_dd Settlement date
 *  \\param flat_yield Flat annual yield (continuously compounded)
 *  \\param conv Business-day convention
 *  \\param cal Holiday calendar
 *  \\param daycount_conv Day-count convention
 *  \\return Dirty price */
double price_bond_flat_yield(double face, double coupon_rate, int32_t frequency,
                              int issue_yy, int issue_mm, int issue_dd,
                              int mat_yy, int mat_mm, int mat_dd,
                              int sett_yy, int sett_mm, int sett_dd,
                              double flat_yield,
                              BusinessDayConvention conv,
                              const HolidayCalendar& cal,
                              DayCount daycount_conv);

} // namespace bond