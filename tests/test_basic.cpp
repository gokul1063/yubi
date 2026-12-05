#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "daycount.h"
#include "calendar.h"
#include <cmath>

TEST_CASE("Day-count conventions", "[daycount]") {
    using namespace bond;
    
    // Test ACT/360
    double dc_act360 = daycount(0.0, 180.0, DayCount::ACT_360);
    REQUIRE(std::abs(dc_act360 - 180.0/360.0) < 1e-10);
    
    // Test ACT/365F
    double dc_act365f = daycount(0.0, 365.0, DayCount::ACT_365F);
    REQUIRE(std::abs(dc_act365f - 1.0) < 1e-10);
    
    // Test 30/360 US with EOD rule
    double dc_30u360_us = daycount_30u360_us(2020, 2, 28, 2020, 3, 15, true);
    double expected = 390.0 / 360.0;
    REQUIRE(std::abs(dc_30u360_us - expected) < 1e-10);
    
    // Test 30E/360
    double dc_30e360 = daycount_30e360(2020, 1, 31, 2020, 3, 15);
    double expected_eu = 404.0 / 360.0;
    REQUIRE(std::abs(dc_30e360 - expected_eu) < 1e-10);
}

TEST_CASE("Business day adjustment", "[calendar]") {
    using namespace bond;
    
    HolidayCalendar cal;
    cal.add_holiday("2025-01-01");
    
    // Test following convention
    auto result = adjust_business_day(2025, 1, 1, BusinessDayConvention::FOLLOWING, cal);
    REQUIRE(std::get<0>(result) == 2025);
    REQUIRE(std::get<1>(result) == 1);
    REQUIRE(std::get<2>(result) == 2);
    
    // Test preceding convention
    result = adjust_preceding_business_day(2025, 1, 1, BusinessDayConvention::PRECEDING, cal);
    REQUIRE(std::get<0>(result) == 2024);
    REQUIRE(std::get<1>(result) == 12);
    REQUIRE(std::get<2>(result) == 31);
}