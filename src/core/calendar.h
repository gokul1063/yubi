#pragma once

#include "date.h"

#include <string>
#include <vector>

namespace bond {

enum class BusinessDayConvention {
    UNADJUSTED,
    FOLLOWING,
    MODIFIED_FOLLOWING,
    PRECEDING,
};

const char* bdc_name(BusinessDayConvention bdc);
bool parse_bdc(const std::string& text, BusinessDayConvention& out);

// Weekends (Sat/Sun) plus an optional explicit holiday list. This mirrors
// QuantLib's WeekendsOnly calendar with addHoliday(), which is enough for the
// challenge data and keeps the calendar immutable and cheap to copy.
struct Calendar {
    std::vector<Date> holidays;  // kept sorted

    bool is_business_day(const Date& d) const;
    Date adjust(const Date& d, BusinessDayConvention bdc) const;
    Date advance_business_days(const Date& d, int n) const;
};

Calendar make_calendar(std::vector<Date> holidays);

}  // namespace bond
