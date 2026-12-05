#include <iostream>
#include "daycount.h"

int main() {
    double result = daycount_30u360_us(2020, 1, 31, 2020, 3, 15, false);
    double expected = 404.0 / 360.0;
    std::cout << "Result: " << result << std::endl;
    std::cout << "Expected: " << expected << std::endl;
    std::cout << "Difference: " << std::abs(result - expected) << std::endl;
    return 0;
}