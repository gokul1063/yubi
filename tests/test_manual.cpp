#include "daycount.h"
#include "calendar.h"
#include <cstdio>
#include <cmath>

int main() {
    using namespace bond;
    
    int errors = 0;
    
    // Test ACT/360
    double dc_act360 = daycount(0.0, 180.0, DayCount::ACT_360);
    if (std::abs(dc_act360 - 180.0/360.0) > 1e-10) {
        printf("FAIL: ACT/360 got %f, expected %f\n", dc_act360, 180.0/360.0);
        errors++;
    } else {
        printf("PASS: ACT/360\n");
    }
    
    // Test ACT/365F
    double dc_act365f = daycount(0.0, 365.0, DayCount::ACT_365F);
    if (std::abs(dc_act365f - 1.0) > 1e-10) {
        printf("FAIL: ACT/365F got %f, expected %f\n", dc_act365f, 1.0);
        errors++;
    } else {
        printf("PASS: ACT/365F\n");
    }
    
    // Test 30/360 US
    double dc_30u360 = daycount_30u360_us(2020, 1, 31, 2020, 3, 15, false);
    double expected_30u = 404.0 / 360.0;
    if (std::abs(dc_30u360 - expected_30u) > 1e-10) {
        printf("FAIL: 30/360 US got %f, expected %f\n", dc_30u360, expected_30u);
        errors++;
    } else {
        printf("PASS: 30/360 US\n");
    }
    
    // Test 30E/360
    double dc_30e360 = daycount_30e360(2020, 1, 31, 2020, 3, 15);
    double expected_30e = 404.0 / 360.0;
    if (std::abs(dc_30e360 - expected_30e) > 1e-10) {
        printf("FAIL: 30E/360 got %f, expected %f\n", dc_30e360, expected_30e);
        errors++;
    } else {
        printf("PASS: 30E/360\n");
    }
    
    // Test business day adjustment
    HolidayCalendar cal;
    cal.add_holiday("2025-01-01");
    
    auto result = adjust_business_day(2025, 1, 1, BusinessDayConvention::FOLLOWING, cal);
    if (std::get<0>(result) != 2025 || std::get<1>(result) != 1 || std::get<2>(result) != 2) {
        printf("FAIL: FOLLOWING 2025-01-01 got %d-%d-%d, expected 2025-01-02\n",
               std::get<0>(result), std::get<1>(result), std::get<2>(result));
        errors++;
    } else {
        printf("PASS: FOLLOWING 2025-01-01\n");
    }
    
    result = adjust_preceding_business_day(2025, 1, 1, BusinessDayConvention::PRECEDING, cal);
    if (std::get<0>(result) != 2024 || std::get<1>(result) != 12 || std::get<2>(result) != 31) {
        printf("FAIL: PRECEDING 2025-01-01 got %d-%d-%d, expected 2024-12-31\n",
               std::get<0>(result), std::get<1>(result), std::get<2>(result));
        errors++;
    } else {
        printf("PASS: PRECEDING 2025-01-01\n");
    }
    
    printf("\n=== Results: %d errors ===\n", errors);
    return errors > 0 ? 1 : 0;
}