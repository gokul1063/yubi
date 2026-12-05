#include "calendar.h"

#include <algorithm>
#include <cctype>

namespace bond {

const char* bdc_name(BusinessDayConvention bdc) {
    switch (bdc) {
        case BusinessDayConvention::UNADJUSTED: return "UNADJUSTED";
        case BusinessDayConvention::FOLLOWING: return "FOLLOWING";
        case BusinessDayConvention::MODIFIED_FOLLOWING: return "MODIFIED_FOLLOWING";
        case BusinessDayConvention::PRECEDING: return "PRECEDING";
    }
    return "UNKNOWN";
}

bool parse_bdc(const std::string& text, BusinessDayConvention& out) {
    std::string n;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u)) n.push_back(static_cast<char>(std::toupper(u)));
    }
    if (n == "U" || n == "UNADJUSTED" || n == "NONE") { out = BusinessDayConvention::UNADJUSTED; return true; }
    if (n == "F" || n == "FOLLOWING" || n == "FOLLOW") { out = BusinessDayConvention::FOLLOWING; return true; }
    if (n == "MF" || n == "MODIFIEDFOLLOWING" || n == "MODFOLLOWING") {
        out = BusinessDayConvention::MODIFIED_FOLLOWING;
        return true;
    }
    if (n == "P" || n == "PRECEDING" || n == "PRECEEDING" || n == "PRECEDE") {
        out = BusinessDayConvention::PRECEDING;
        return true;
    }
    return false;
}

bool Calendar::is_business_day(const Date& d) const {
    if (is_weekend(d)) return false;
    return !std::binary_search(holidays.begin(), holidays.end(), d);
}

Date Calendar::adjust(const Date& d, BusinessDayConvention bdc) const {
    if (bdc == BusinessDayConvention::UNADJUSTED || is_business_day(d)) return d;

    if (bdc == BusinessDayConvention::FOLLOWING) {
        Date out = d;
        while (!is_business_day(out)) out = civil_from_days(days_from_civil(out) + 1);
        return out;
    }

    if (bdc == BusinessDayConvention::PRECEDING) {
        Date out = d;
        while (!is_business_day(out)) out = civil_from_days(days_from_civil(out) - 1);
        return out;
    }

    // Modified following: roll forward, but never across a month boundary.
    // If the forward roll crosses into the next month, roll backward instead.
    Date forward = d;
    while (!is_business_day(forward)) forward = civil_from_days(days_from_civil(forward) + 1);
    if (forward.m == d.m && forward.y == d.y) return forward;

    Date backward = d;
    while (!is_business_day(backward)) backward = civil_from_days(days_from_civil(backward) - 1);
    return backward;
}

Date Calendar::advance_business_days(const Date& d, int n) const {
    Date out = d;
    if (n >= 0) {
        for (int i = 0; i < n; ++i) {
            out = civil_from_days(days_from_civil(out) + 1);
            while (!is_business_day(out)) out = civil_from_days(days_from_civil(out) + 1);
        }
    } else {
        for (int i = 0; i < -n; ++i) {
            out = civil_from_days(days_from_civil(out) - 1);
            while (!is_business_day(out)) out = civil_from_days(days_from_civil(out) - 1);
        }
    }
    return out;
}

Calendar make_calendar(std::vector<Date> holidays) {
    Calendar cal;
    std::sort(holidays.begin(), holidays.end());
    holidays.erase(std::unique(holidays.begin(), holidays.end()), holidays.end());
    cal.holidays = std::move(holidays);
    return cal;
}

}  // namespace bond
