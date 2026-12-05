#include "bond_core.h"
#include "bond_daycount_shared.h"
#include <iostream>

int main() {
    // Create a simple bond pricing example
    // This is a minimal example - in practice you would have more complex logic
    
    // Create a calendar and pricing engine
    bond::Calendar calendar;
    bond::PricingEngine pricing(calendar);
    
    // Define bond parameters (simplified)
    int settlement_year = 2025;
    int settlement_month = 1;
    int settlement_day = 1;
    
    // Define coupon schedule
    std::vector<int> coupon_years = {2025, 2026, 2027, 2028, 2029};
    std::vector<int> coupon_months = {1, 1, 1, 1, 1};  // Annual coupons
    std::vector<int> coupon_days = {15, 15, 15, 15, 15};
    
    // Define face value and coupon rate
    double face_value = 1000.0;
    double coupon_rate = 0.05;  // 5% annual coupon
    
    // Calculate bond price
    double price = pricing.calculate_bond_price(
        settlement_year, settlement_month, settlement_day,
        coupon_years, coupon_months, coupon_days,
        face_value, coupon_rate
    );
    
    std::cout << "Bond price: " << price << std::endl;
    
    return 0;
}