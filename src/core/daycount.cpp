#include "daycount.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace bond {

namespace {

bool is_last_of_february(const Date& d) {
    return d.m == 2 && d.d == days_in_month(d.y, 2);
}

// 30/360 numerator in days, shared by the US (NASD) and European variants.
long long thirty360_days(const Date& start, const Date& end, bool us_style) {
    int d1 = start.d;
    int d2 = end.d;

    if (us_style) {
        // NASD's February end-of-month rule applies before the day-31 rules.
        if (is_last_of_february(start)) d1 = 30;
        if (is_last_of_february(end) && is_last_of_february(start)) d2 = 30;
        if (d1 == 31) d1 = 30;
        if (d2 == 31 && d1 == 30) d2 = 30;
    } else {
        // 30E/360 caps both the start and the end date at 30.
        if (d1 == 31) d1 = 30;
        if (d2 == 31) d2 = 30;
    }

    return 360LL * (end.y - start.y) + 30LL * (end.m - start.m) + (d2 - d1);
}

std::string normalized(const std::string& text) {
    std::string out;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u)) out.push_back(static_cast<char>(std::toupper(u)));
    }
    return out;
}

}  // namespace

const char* daycount_name(DayCount dc) {
    switch (dc) {
        case DayCount::ACT_360: return "ACT/360";
        case DayCount::ACT_365F: return "ACT/365F";
        case DayCount::THIRTY_360_US: return "30/360 US";
        case DayCount::THIRTY_E_360: return "30E/360";
        case DayCount::ACT_ACT_ISDA: return "ACT/ACT ISDA";
        case DayCount::ACT_ACT_ICMA: return "ACT/ACT ICMA";
    }
    return "UNKNOWN";
}

bool parse_daycount(const std::string& text, DayCount& out) {
    const std::string n = normalized(text);
    if (n == "ACT360" || n == "ACTUAL360") { out = DayCount::ACT_360; return true; }
    if (n == "ACT365F" || n == "ACT365" || n == "ACTUAL365F" || n == "ACTUAL365FIXED" || n == "ACT365FIXED") {
        out = DayCount::ACT_365F;
        return true;
    }
    if (n == "30360US" || n == "30360" || n == "THIRTY360US" || n == "NASD" || n == "BONDBASIS") {
        out = DayCount::THIRTY_360_US;
        return true;
    }
    if (n == "30E360" || n == "THIRTYE360" || n == "EUROBONDBASIS" || n == "30EURO360") {
        out = DayCount::THIRTY_E_360;
        return true;
    }
    if (n == "ACTACTISDA" || n == "ACTUALACTUALISDA" || n == "ACTACT") {
        out = DayCount::ACT_ACT_ISDA;
        return true;
    }
    if (n == "ACTACTICMA" || n == "ACTUALACTUALICMA" || n == "ACTACTISMA" || n == "ISMA") {
        out = DayCount::ACT_ACT_ICMA;
        return true;
    }
    return false;
}

double year_fraction(DayCount dc, const Date& start, const Date& end, const RefPeriod* ref) {
    if (start == end) return 0.0;
    // 30/360 day counts are not antisymmetric when the day-31 and February rules
    // are applied in date order, so they are always evaluated directly (also for
    // negative intervals). The actual-day conventions are antisymmetric.
    const bool is_thirty_360 = dc == DayCount::THIRTY_360_US || dc == DayCount::THIRTY_E_360;
    if (end < start && !is_thirty_360) return -year_fraction(dc, end, start, ref);

    const int64_t actual_days = days_between(start, end);

    switch (dc) {
        case DayCount::ACT_360:
            return static_cast<double>(actual_days) / 360.0;

        case DayCount::ACT_365F:
            return static_cast<double>(actual_days) / 365.0;

        case DayCount::THIRTY_360_US:
            return static_cast<double>(thirty360_days(start, end, true)) / 360.0;

        case DayCount::THIRTY_E_360:
            return static_cast<double>(thirty360_days(start, end, false)) / 360.0;

        case DayCount::ACT_ACT_ISDA: {
            double sum = 0.0;
            Date cursor = start;
            while (cursor < end) {
                const Date year_end(cursor.y + 1, 1, 1);
                const Date segment_end = std::min(end, year_end);
                const double denominator = is_leap_year(cursor.y) ? 366.0 : 365.0;
                sum += static_cast<double>(days_between(cursor, segment_end)) / denominator;
                cursor = segment_end;
            }
            return sum;
        }

        case DayCount::ACT_ACT_ICMA: {
            if (ref == nullptr) {
                throw std::invalid_argument("ACT/ACT ICMA requires a reference coupon period");
            }
            const int64_t ref_days = days_between(ref->start, ref->end);
            if (ref_days <= 0 || ref->frequency <= 0) {
                throw std::invalid_argument("invalid ACT/ACT ICMA reference period");
            }
            return (static_cast<double>(actual_days) / static_cast<double>(ref_days)) /
                   static_cast<double>(ref->frequency);
        }
    }
    return 0.0;
}

}  // namespace bond
