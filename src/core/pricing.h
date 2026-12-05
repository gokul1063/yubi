#pragma once

#include "calendar.h"
#include "daycount.h"
#include "schedule.h"

#include <string>
#include <vector>

namespace bond {

enum class SolveStatus {
    OK,
    NO_CONVERGENCE,
    PRICE_OUT_OF_RANGE,
    BAD_INPUT,
};

const char* status_name(SolveStatus s);

struct BondSpec {
    double face = 100.0;
    double coupon_rate = 0.0;  // annual rate as a decimal, e.g. 0.10 = 10%
    Frequency frequency = Frequency::ANNUAL;
    DayCount daycount = DayCount::ACT_365F;
    Date issue;
    Date maturity;
    bool end_of_month = false;
    BusinessDayConvention bdc = BusinessDayConvention::FOLLOWING;
    Calendar calendar;
};

struct CashFlow {
    Date date;
    double amount = 0.0;
    bool redemption = false;
};

struct PriceResult {
    SolveStatus status = SolveStatus::BAD_INPUT;
    std::string message;
    Date settlement;
    double dirty = 0.0;
    double clean = 0.0;
    double accrued = 0.0;
    double ytm = 0.0;
    double macaulay = 0.0;
    double modified = 0.0;
    double convexity = 0.0;
    double dv01 = 0.0;
    std::vector<CashFlow> cashflows;
    std::vector<CouponPeriod> periods;

    bool ok() const { return status == SolveStatus::OK; }
};

// Price a bond from a yield (yield given as an annual decimal).
PriceResult price_from_yield(const BondSpec& spec, const Date& settlement, double yield);

// Solve the yield from a clean price, using Newton-Raphson safeguarded by
// bisection with automatic bracket expansion.
PriceResult price_from_clean(const BondSpec& spec, const Date& settlement, double clean_price);

// Exposed for tests and the UI cash-flow table.
Schedule schedule_for(const BondSpec& spec);

}  // namespace bond
