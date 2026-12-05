#include "daycount.h"
#include <iostream>

int main() {
    using namespace bond;
    double result = daycount_30u360_us(2020, 2, 28, 2020, 3, 15, true);
    std::cout << "Result: " << result << std::endl;
    return 0;
}