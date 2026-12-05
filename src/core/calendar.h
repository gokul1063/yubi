#pragma once

#include <cstdint>
#include <string>
#include <set>
#include <tuple>

namespace bond {

// ============================================================================
// Business-day convention
// ============================================================================

enum class BusinessDayConvention : uint8_t {
    FOLLOWING,
    MODIFIED_FOLLOWING,
    PRECEDING,
    UNMODIFIED
};

// ============================================================================
// Holiday calendar
// ============================================================================

class HolidayCalendar {
public:
    HolidayCalendar() = default;

    /// Add a holiday date (YYYY-MM-DD format)
    void add_holiday(const std::string& yyyy_mm_dd);

    /// Add a holiday from year/month/day
    void add_holiday(int y, int m, int d);

    /// Is a given date a holiday?
    bool is_holiday(int y, int m, int d) const;

    /// Is a given date string a holiday?
    bool is_holiday(const std::string& yyyy_mm_dd) const;

    /// Get all holidays (inline definition)
    const std::set<std::string>& get_holidays() const { return holidays_; }

private:
    std::set<std::string> holidays_;
};

// ============================================================================
// Date arithmetic declarations (definitions in calendar.cpp)
// ============================================================================

/// Check if a year is a leap year
bool is_leap_year(int y);

// Days in month
int days_in_month(int y, int m);

// Advance date by one day
std::tuple<int,int,int> next_day(int y, int m, int d);

// Retreat date by one day
std::tuple<int,int,int> prev_day(int y, int m, int d);

// Day-of-week (Zeller's congruence): 0=Saturday, 1=Sunday, 2=Monday, ..., 6=Friday
int day_of_week(int y, int m, int d);
bool is_weekend(int y, int m, int d);

// ============================================================================
// Business-day adjustment function declarations
// ============================================================================

/// Adjust a date to the next business day following the given date,
/// respecting the convention and holiday calendar.
std::tuple<int,int,int> adjust_business_day(int y, int m, int d,
                                            BusinessDayConvention conv,
                                            const HolidayCalendar& cal);

/// Adjust a date to the preceding business day,
std::tuple<int,int,int> adjust_preceding_business_day(int y, int m, int d,
                                                    BusinessDayConvention conv,
                                                    const HolidayCalendar& cal);

/// Add N business days to a date
std::tuple<int,int,int> add_business_days(int y, int m, int d,
                                          int N,
                                          BusinessDayConvention conv,
                                          const HolidayCalendar& cal);

} // namespace bond