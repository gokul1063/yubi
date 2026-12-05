#pragma once

#include "daycount.h"
#include "calendar.h"
#include <vector>
#include <tuple>
#include <cstdint>
#include <stdexcept>

namespace bond {

// ============================================================================
// Cash-flow structure
// ============================================================================

struct CashFlow {
    double time;          // Time in years from settlement (positive = after settlement)
    double amount;        // Cash flow amount (positive = receipt)
    bool is_coupon;       // True if coupon payment, false if face value
    int64_t date;         // Date ordinal
    std::string reason;   // "coupon" or "face"
};

// ============================================================================
// Schedule generation
// ============================================================================

/// Generate a bond cash-flow schedule from terms.
/** \\param face Face value (notional), paid at maturity
 *  \\param coupon_rate Annual coupon rate (0 for zero-coupon)
 *  \\param frequency Coupon frequency: 1=annual, 2=semi-annual, 4=quarterly, 12=monthly
 *  \\param issue_yy, issue_mm, issue_dd Issue date
 *  \\param mat_yy, mat_mm, mat_dd Maturity date
 *  \\param sett_yy, sett_mm, sett_dd Settlement date
 *  \\param conv Business-day convention
 *  \\param cal Holiday calendar
 *  \\param[out] schedule Output vector of cash flows (sorted by time from settlement)
 *  \\param[out] first_coupon_date Date of first coupon after settlement
 *  \\return Number of cash flows generated, negative on error */
int32_t generate_schedule(double face, double coupon_rate, int32_t frequency,
                          int issue_yy, int issue_mm, int issue_dd,
                          int mat_yy, int mat_mm, int mat_dd,
                          int sett_yy, int sett_mm, int sett_dd,
                          BusinessDayConvention conv,
                          const HolidayCalendar& cal,
                          std::vector<CashFlow>& schedule,
                          std::tuple<int,int,int>& first_coupon_date);

// ============================================================================
// Stub period classification
// ============================================================================

enum class StubType {
    NONE,
    SHORT_FIRST,
    LONG_FIRST,
    SHORT_LAST,
    LONG_LAST
};

// Classify the stub period type
StubType classify_stub(int issue_yy, int issue_mm, int issue_dd,
                        int first_coupon_yy, int first_coupon_mm, int first_coupon_dd,
                        int maturity_yy, int maturity_mm, int maturity_dd,
                        int last_coupon_yy, int last_coupon_mm, int last_coupon_dd,
                        int32_t frequency);

// ============================================================================
// Accrued interest computation
// ============================================================================

/// Compute accrued interest as of settlement date.
/** \\param schedule The generated cash-flow schedule
 *  \\param settlement_y, settlement_m, settlement_d Settlement date
 *  \\param last_coupon_y, last_coupon_m, last_coupon_d Last coupon date on or before settlement
 *  \\param face Face value
 *  \\param coupon_rate Annual coupon rate
 *  \\param frequency Coupon frequency
 *  \\return Accrued interest amount */
double compute_accrued_interest(const std::vector<CashFlow>& schedule,
                                 int settlement_y, int settlement_m, int settlement_d,
                                 int last_coupon_y, int last_coupon_m, int last_coupon_d,
                                 double face, double coupon_rate, int32_t frequency);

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