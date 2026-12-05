#include "schedule.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace bond {

namespace {
std::string normalized(const std::string& text) {
    std::string out;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u)) out.push_back(static_cast<char>(std::toupper(u)));
    }
    return out;
}
}  // namespace

int frequency_value(Frequency f) { return static_cast<int>(f); }

bool parse_frequency_int(int value, Frequency& out) {
    switch (value) {
        case 1: out = Frequency::ANNUAL; return true;
        case 2: out = Frequency::SEMIANNUAL; return true;
        case 4: out = Frequency::QUARTERLY; return true;
        case 12: out = Frequency::MONTHLY; return true;
        default: return false;
    }
}

bool parse_frequency(const std::string& text, Frequency& out) {
    const std::string n = normalized(text);
    if (n == "1" || n == "ANNUAL" || n == "YEARLY" || n == "A") { out = Frequency::ANNUAL; return true; }
    if (n == "2" || n == "SEMIANNUAL" || n == "SEMI" || n == "S") { out = Frequency::SEMIANNUAL; return true; }
    if (n == "4" || n == "QUARTERLY" || n == "Q") { out = Frequency::QUARTERLY; return true; }
    if (n == "12" || n == "MONTHLY" || n == "M") { out = Frequency::MONTHLY; return true; }
    return false;
}

Schedule generate_schedule(const Date& issue, const Date& maturity, Frequency frequency,
                           bool eom_flag, BusinessDayConvention bdc, const Calendar& calendar) {
    if (!issue.valid()) throw std::invalid_argument("invalid issue date");
    if (!maturity.valid()) throw std::invalid_argument("invalid maturity date");
    if (!(issue < maturity)) throw std::invalid_argument("issue date must be before maturity date");

    const int months = 12 / frequency_value(frequency);

    // Walk backward from maturity so the final coupon lands exactly on the
    // maturity date. Every candidate is computed from maturity rather than from
    // the previous (possibly clamped) date, which keeps the day-of-month
    // anchored to maturity across leap and short-month boundaries.
    const bool anchor_eom = eom_flag && is_end_of_month(maturity);
    std::vector<Date> descending;
    for (int step = 0;; ++step) {
        Date candidate = add_months(maturity, -step * months);
        if (anchor_eom) candidate = end_of_month(candidate);
        if (candidate <= issue) break;
        descending.push_back(candidate);
        if (step > 100000) throw std::invalid_argument("schedule generation did not terminate");
    }
    std::reverse(descending.begin(), descending.end());

    std::vector<Date> dates;
    dates.reserve(descending.size() + 1);
    dates.push_back(issue);
    for (const Date& d : descending) dates.push_back(d);

    Schedule schedule;
    schedule.issue = issue;
    schedule.maturity = maturity;
    schedule.frequency = frequency;
    schedule.periods.reserve(dates.size() - 1);

    for (size_t i = 0; i + 1 < dates.size(); ++i) {
        CouponPeriod p;
        p.accrual_start = dates[i];
        p.accrual_end = dates[i + 1];
        p.payment = calendar.adjust(p.accrual_end, bdc);
        if (!(p.accrual_start < p.accrual_end)) {
            throw std::invalid_argument("empty coupon period generated");
        }
        schedule.periods.push_back(p);
    }

    if (schedule.periods.empty()) throw std::invalid_argument("no coupon periods generated");
    return schedule;
}

}  // namespace bond
