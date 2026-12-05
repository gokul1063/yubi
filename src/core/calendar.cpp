#include "calendar.h"
#include "daycount.h"
#include <cstring>

namespace bond {

// ============================================================================
// Holiday calendar implementations
// ============================================================================

void HolidayCalendar::add_holiday(const std::string& yyyy_mm_dd) {
    holidays_.insert(yyyy_mm_dd);
}

void HolidayCalendar::add_holiday(int y, int m, int d) {
    char buf[11];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", y, m, d);
    holidays_.insert(buf);
}

bool HolidayCalendar::is_holiday(int y, int m, int d) const {
    char buf[11];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", y, m, d);
    return holidays_.count(buf) > 0;
}

bool HolidayCalendar::is_holiday(const std::string& yyyy_mm_dd) const {
    return holidays_.count(yyyy_mm_dd) > 0;
}

// get_holidays() is inline in the header class declaration — no definition needed here

// ============================================================================
// Date arithmetic implementations
// ============================================================================

bool is_leap_year(int y) {
    return (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
}

int days_in_month(int y, int m) {
    static const int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && is_leap_year(y)) return 29;
    return dim[m - 1];
}

std::tuple<int,int,int> next_day(int y, int m, int d) {
    d++;
    if (d > days_in_month(y, m)) {
        d = 1;
        m++;
        if (m > 12) {
            m = 1;
            y++;
        }
    }
    return {y, m, d};
}

std::tuple<int,int,int> prev_day(int y, int m, int d) {
    d--;
    if (d < 1) {
        m--;
        if (m < 1) {
            m = 12;
            y--;
        }
        d = days_in_month(y, m);
    }
    return {y, m, d};
}

int day_of_week(int y, int m, int d) {
    int y2 = y, m2 = m;
    if (m2 < 3) { y2--; m2 += 12; }
    int K = y2 % 100;
    int J = y2 / 100;
    return (d + (13*(m2+1))/5 + K + K/4 + J/4 + 5*J) % 7;
}

bool is_weekend(int y, int m, int d) {
    return day_of_week(y, m, d) == 0 || day_of_week(y, m, d) == 1;
}

// ============================================================================
// Business-day adjustment implementations
// ============================================================================

namespace detail {

/// Simple forward business-day walk
inline std::tuple<int,int,int> walk_forward(int y, int m, int d,
                                            BusinessDayConvention conv,
                                            const HolidayCalendar& cal) {
    // Check if the date itself is a business day
    bool is_hol = cal.is_holiday(y, m, d);
    bool is_weak = is_weekend(y, m, d);
    bool is_biz = !is_hol && !is_weak;

    if (conv == BusinessDayConvention::UNMODIFIED) {
        return {y, m, d};
    }

    if (conv == BusinessDayConvention::FOLLOWING) {
        if (is_biz) return {y, m, d};

        // Move forward day by day until we find a business day
        int cy = y, cm = m, cd = d;
        for (int attempts = 0; attempts < 365; attempts++) {
            auto [ny, nm, nd] = next_day(cy, cm, cd);
            cy = ny; cm = nm; cd = nd;
            if (!cal.is_holiday(cy, cm, cd) && !is_weekend(cy, cm, cd)) {
                return {cy, cm, cd};
            }
        }
        return {cy, cm, cd};
    }

    if (conv == BusinessDayConvention::PRECEDING) {
        if (is_biz) return {y, m, d};

        // Move backward day by day until we find a business day
        int cy = y, cm = m, cd = d;
        for (int attempts = 0; attempts < 365; attempts++) {
            auto [py, pm, pd] = prev_day(cy, cm, cd);
            cy = py; cm = pm; cd = pd;
            if (!cal.is_holiday(cy, cm, cd) && !is_weekend(cy, cm, cd)) {
                return {cy, cm, cd};
            }
        }
        return {cy, cm, cd};
    }

    if (conv == BusinessDayConvention::MODIFIED_FOLLOWING) {
        if (is_biz) return {y, m, d};

        int odow = day_of_week(y, m, d);
        bool is_fri = (odow == 6);   // 6 = Friday
        bool is_sat = (odow == 0);   // 0 = Saturday
        bool is_sun = (odow == 1);   // 1 = Sunday
        bool is_thu = (odow == 5);   // 5 = Thursday

        if (is_fri) {
            // Friday: keep it if it's a business day, otherwise follow
            if (!is_hol) return {y, m, d};
        }

        if (is_sat) {
            // Saturday: move to next business day (following from Monday)
            int cy = y, cm = m, cd = d;
            // Skip to Monday (2 days from Sat)
            auto [ny, nm, nd] = next_day(cy, cm, cd); // Sun
            cy = ny; cm = nm; cd = nd;
            auto [ny2, nm2, nd2] = next_day(cy, cm, cd); // Mon
            cy = ny2; cm = nm2; cd = nd2;
            // Apply following from Mon
            for (int attempts = 0; attempts < 365; attempts++) {
                auto [ny, nm, nd] = next_day(cy, cm, cd);
                cy = ny; cm = nm; cd = nd;
                if (!cal.is_holiday(cy, cm, cd) && !is_weekend(cy, cm, cd)) {
                    return {cy, cm, cd};
                }
            }
            return {cy, cm, cd};
        }

        if (is_sun) {
            // Sunday: move to following business day (Mon)
            int cy = y, cm = m, cd = d;
            auto [ny, nm, nd] = next_day(cy, cm, cd); // Mon
            cy = ny; cm = nm; cd = nd;
            // Apply following from Mon
            for (int attempts = 0; attempts < 365; attempts++) {
                auto [ny, nm, nd] = next_day(cy, cm, cd);
                cy = ny; cm = nm; cd = nd;
                if (!cal.is_holiday(cy, cm, cd) && !is_weekend(cy, cm, cd)) {
                    return {cy, cm, cd};
                }
            }
            return {cy, cm, cd};
        }

        if (is_thu) {
            // Thursday: modified following should result in Friday if Fri is biz day
            int fy = y, fm = m, fd = d + 1;
            if (fd > days_in_month(y, m)) {
                fd = 1;
                fm++;
                if (fm > 12) { fm = 1; fy++; }
            }
            if (!cal.is_holiday(fy, fm, fd) && !is_weekend(fy, fm, fd)) {
                return {fy, fm, fd};
            }
            // Fall through to following
        }

        // Default: regular following
        int cy = y, cm = m, cd = d;
        for (int attempts = 0; attempts < 365; attempts++) {
            auto [ny, nm, nd] = next_day(cy, cm, cd);
            cy = ny; cm = nm; cd = nd;
            if (!cal.is_holiday(cy, cm, cd) && !is_weekend(cy, cm, cd)) {
                return {cy, cm, cd};
            }
        }
        return {cy, cm, cd};
    }

    return {y, m, d};
}

} // namespace detail

std::tuple<int,int,int> adjust_business_day(int y, int m, int d,
                                            BusinessDayConvention conv,
                                            const HolidayCalendar& cal) {
    return detail::walk_forward(y, m, d, conv, cal);
}

std::tuple<int,int,int> adjust_preceding_business_day(int y, int m, int d,
                                                    BusinessDayConvention conv,
                                                    const HolidayCalendar& cal) {
    // Similar logic but backward
    bool is_hol = cal.is_holiday(y, m, d);
    bool is_weak = is_weekend(y, m, d);
    bool is_biz = !is_hol && !is_weak;

    if (conv == BusinessDayConvention::UNMODIFIED) {
        return {y, m, d};
    }

    if (conv == BusinessDayConvention::PRECEDING) {
        if (is_biz) return {y, m, d};

        int cy = y, cm = m, cd = d;
        for (int attempts = 0; attempts < 365; attempts++) {
            auto [py, pm, pd] = prev_day(cy, cm, cd);
            cy = py; cm = pm; cd = pd;
            if (!cal.is_holiday(cy, cm, cd) && !is_weekend(cy, cm, cd)) {
                return {cy, cm, cd};
            }
        }
        return {cy, cm, cd};
    }

    if (conv == BusinessDayConvention::MODIFIED_FOLLOWING) {
        // From preceding, just go forward
        return adjust_business_day(y, m, d, BusinessDayConvention::FOLLOWING, cal);
    }

    return {y, m, d};
}

std::tuple<int,int,int> add_business_days(int y, int m, int d,
                                          int N,
                                          BusinessDayConvention conv,
                                          const HolidayCalendar& cal) {
    if (N == 0) return {y, m, d};
    if (N > 0) {
        for (int i = 0; i < N; i++) {
            auto result = adjust_business_day(y, m, d, conv, cal);
            y = std::get<0>(result);
            m = std::get<1>(result);
            d = std::get<2>(result);
        }
    } else {
        // Negative N: use preceding
        for (int i = 0; i < -N; i++) {
            auto result = adjust_preceding_business_day(y, m, d, BusinessDayConvention::PRECEDING, cal);
            y = std::get<0>(result);
            m = std::get<1>(result);
            d = std::get<2>(result);
        }
    }
    return {y, m, d};
}

} // namespace bond