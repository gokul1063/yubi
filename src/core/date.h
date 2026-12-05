#pragma once

#include <cstdint>
#include <string>
#include <tuple>

namespace bond {

// A plain civil date. No time zones, no clocks: bond math only needs the
// calendar day. Using Howard Hinnant's days_from_civil/civil_from_days keeps
// conversions O(1) and branch-light.
struct Date {
    int y = 0;
    int m = 0;
    int d = 0;

    Date() = default;
    Date(int year, int month, int day) : y(year), m(month), d(day) {}

    bool is_null() const { return y == 0 && m == 0 && d == 0; }
    bool valid() const;

    auto tie() const { return std::tie(y, m, d); }
    bool operator<(const Date& o) const { return tie() < o.tie(); }
    bool operator<=(const Date& o) const { return tie() <= o.tie(); }
    bool operator>(const Date& o) const { return tie() > o.tie(); }
    bool operator>=(const Date& o) const { return tie() >= o.tie(); }
    bool operator==(const Date& o) const { return tie() == o.tie(); }
    bool operator!=(const Date& o) const { return tie() != o.tie(); }
};

// Days since 1970-01-01 (may be negative).
int64_t days_from_civil(int y, int m, int d);
inline int64_t days_from_civil(const Date& dt) { return days_from_civil(dt.y, dt.m, dt.d); }
Date civil_from_days(int64_t z);

bool is_leap_year(int y);
int days_in_month(int y, int m);
int day_of_week(const Date& dt);  // 0 = Sunday ... 6 = Saturday
bool is_weekend(const Date& dt);

// Month arithmetic clamps the day to the target month's length.
Date add_months(const Date& dt, int months);
Date end_of_month(const Date& dt);
bool is_end_of_month(const Date& dt);

int64_t days_between(const Date& a, const Date& b);

Date parse_date(const std::string& text);  // ISO YYYY-MM-DD, throws std::invalid_argument
std::string to_iso(const Date& dt);

}  // namespace bond
