#pragma once

#include "calendar.h"
#include "date.h"

#include <string>
#include <vector>

namespace bond {

enum class Frequency {
    ANNUAL = 1,
    SEMIANNUAL = 2,
    QUARTERLY = 4,
    MONTHLY = 12,
};

int frequency_value(Frequency f);
bool parse_frequency(const std::string& text, Frequency& out);
bool parse_frequency_int(int value, Frequency& out);

// Accrual dates are unadjusted (as QuantLib does with Unadjusted accrual);
// only the payment date is rolled by the business-day convention.
struct CouponPeriod {
    Date accrual_start;
    Date accrual_end;
    Date payment;
};

struct Schedule {
    Date issue;
    Date maturity;
    Frequency frequency = Frequency::ANNUAL;
    std::vector<CouponPeriod> periods;
};

// Backward generation from maturity with a short first stub. Throws
// std::invalid_argument when the dates or frequency are unusable.
Schedule generate_schedule(const Date& issue, const Date& maturity, Frequency frequency,
                           bool end_of_month, BusinessDayConvention bdc, const Calendar& calendar);

}  // namespace bond
