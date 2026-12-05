#pragma once

#include <cstdint>
#include <string>
#include <stdexcept>
#include <cmath>

namespace bond {

/// Day-count convention types
enum class DayCount : uint8_t {
    ACT_ACT_ICMA,   // ACT/ACT ICMA
    ACT_ACT_ISDA,   // ACT/ACT ISDA
    ACT_360,        // ACT/360
    ACT_365F,       // ACT/365 Fixed
    THIRTY_360_US,  // 30/360 US (NASD)
    THIRTY_360_EU,  // 30E/360 (European)
    THIRTY_360_ICMA // 30/360 ICMA
};

static_assert(static_cast<int>(DayCount::THIRTY_360_ICMA) + 1 == 7,
    "DayCount enum must have 7 values, contiguous from 0");

/// Convert DayCount to string (definition in daycount.cpp)
std::string daycount_name(DayCount convention);

// Ordinal date conversion (days since year 0 month 1 day 1)
// Definition in daycount.cpp
int64_t date_to_ordinal(int y, int m, int d);
void ordinal_to_date(int64_t ord, int& y, int& m, int& d);

// Leap year and days-in-month (definitions in daycount.cpp)
bool is_leap_year(int y);
int days_in_month(int y, int m);

// Date arithmetic (definitions in daycount.cpp)
std::tuple<int,int,int> next_day(int y, int m, int d);
std::tuple<int,int,int> prev_day(int y, int m, int d);

// Day-of-week (Zeller's congruence): 0=Saturday, 1=Sunday, 2=Monday, ..., 6=Friday
int day_of_week(int y, int m, int d);
bool is_weekend(int y, int m, int d);

// Day-count fraction between two ordinal dates (definition in daycount.cpp)
double daycount(double start, double end, DayCount convention);

// Day-count fraction between two calendar dates (definition in daycount.cpp)
double daycount(int sy, int sm, int sd, int ey, int em, int ed, DayCount convention);

// 30/360 US (NASD) with optional EOD rule (definition in daycount.cpp)
double daycount_30u360_us(int sy, int sm, int sd, int ey, int em, int ed,
                          bool eod_month_rule = false);

// 30E/360 (European) (definition in daycount.cpp)
double daycount_30e360(int sy, int sm, int sd, int ey, int em, int ed);

// 30/360 ICMA (definition in daycount.cpp)
double daycount_30i360(int sy, int sm, int sd, int ey, int em, int ed);

// Demand elasticity: Q = a * P^(-e) (definition in daycount.cpp)
double demand_elasticity(double price, double elasticity, double amplitude = 1.0);

// Yield-elasticity of price: -ModDur * y (definition in daycount.cpp)
double yield_elasticity_of_price(double modified_duration, double yield);

} // namespace bond