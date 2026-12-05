#pragma once

#include "date.h"

#include <string>

namespace bond {

enum class DayCount {
    ACT_360,
    ACT_365F,
    THIRTY_360_US,
    THIRTY_E_360,
    ACT_ACT_ISDA,
    ACT_ACT_ICMA,
};

const char* daycount_name(DayCount dc);
bool parse_daycount(const std::string& text, DayCount& out);

// ACT/ACT ICMA is only meaningful with the coupon period that contains the
// accrual. Callers must pass it; omitting it is a programming error.
struct RefPeriod {
    Date start;
    Date end;
    int frequency;
};

double year_fraction(DayCount dc, const Date& start, const Date& end, const RefPeriod* ref = nullptr);

}  // namespace bond
