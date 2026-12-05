#include "date.h"

#include <cstdio>
#include <stdexcept>

namespace bond {

bool Date::valid() const {
    if (y < 1 || y > 9999) return false;
    if (m < 1 || m > 12) return false;
    if (d < 1 || d > days_in_month(y, m)) return false;
    return true;
}

bool is_leap_year(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m) {
    static const int table[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && is_leap_year(y)) return 29;
    if (m < 1 || m > 12) return 0;
    return table[m - 1];
}

// Howard Hinnant's algorithm. Epoch is 1970-01-01.
int64_t days_from_civil(int y, int m, int d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = static_cast<unsigned>((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(doe) - 719468;
}

Date civil_from_days(int64_t z) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp + (mp < 10 ? 3 : -9);
    return Date(y + (m <= 2), static_cast<int>(m), static_cast<int>(d));
}

int day_of_week(const Date& dt) {
    // 1970-01-01 was a Thursday (4 when Sunday = 0).
    const int64_t z = days_from_civil(dt);
    return static_cast<int>(((z % 7) + 11) % 7);
}

bool is_weekend(const Date& dt) {
    const int wd = day_of_week(dt);
    return wd == 0 || wd == 6;
}

static long long floor_div(long long a, long long b) {
    long long q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}

Date add_months(const Date& dt, int months) {
    const long long total = static_cast<long long>(dt.y) * 12 + (dt.m - 1) + months;
    const int ny = static_cast<int>(floor_div(total, 12));
    const int nm = static_cast<int>(total - static_cast<long long>(ny) * 12) + 1;
    const int nd = dt.d < days_in_month(ny, nm) ? dt.d : days_in_month(ny, nm);
    return Date(ny, nm, nd);
}

Date end_of_month(const Date& dt) {
    return Date(dt.y, dt.m, days_in_month(dt.y, dt.m));
}

bool is_end_of_month(const Date& dt) {
    return dt.d == days_in_month(dt.y, dt.m);
}

int64_t days_between(const Date& a, const Date& b) {
    return days_from_civil(b) - days_from_civil(a);
}

Date parse_date(const std::string& text) {
    int y = 0, m = 0, d = 0;
    char c1 = 0, c2 = 0;
    if (std::sscanf(text.c_str(), "%d%c%d%c%d", &y, &c1, &m, &c2, &d) != 5 || c1 != '-' || c2 != '-') {
        throw std::invalid_argument("invalid date '" + text + "', expected YYYY-MM-DD");
    }
    Date dt(y, m, d);
    if (!dt.valid()) throw std::invalid_argument("invalid calendar date '" + text + "'");
    return dt;
}

std::string to_iso(const Date& dt) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", dt.y, dt.m, dt.d);
    return std::string(buf);
}

}  // namespace bond
