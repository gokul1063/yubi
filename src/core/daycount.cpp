#include "daycount.h"
#include <cmath>

namespace bond {

// ============================================================================
// Internal implementation dispatcher
// ============================================================================

double daycount_impl(int64_t actual_days, DayCount convention) {
    switch (convention) {
        case DayCount::ACT_ACT_ICMA:
            return static_cast<double>(actual_days) / 365.0;
        case DayCount::ACT_ACT_ISDA:
            return static_cast<double>(actual_days) / 365.2422;
        case DayCount::ACT_360:
            return static_cast<double>(actual_days) / 360.0;
        case DayCount::ACT_365F:
            return static_cast<double>(actual_days) / 365.0;
        case DayCount::THIRTY_360_US:
        case DayCount::THIRTY_360_EU:
        case DayCount::THIRTY_360_ICMA:
            return static_cast<double>(actual_days) / 360.0;
        default:
            throw std::invalid_argument("Unsupported day-count convention");
    }
}

// ============================================================================
// String conversion
// ============================================================================

std::string daycount_name(DayCount convention) {
    switch (convention) {
        case DayCount::ACT_ACT_ICMA:  return "ACT/ACT ICMA";
        case DayCount::ACT_ACT_ISDA:  return "ACT/ACT ISDA";
        case DayCount::ACT_360:       return "ACT/360";
        case DayCount::ACT_365F:      return "ACT/365F";
        case DayCount::THIRTY_360_US: return "30/360 US";
        case DayCount::THIRTY_360_EU: return "30E/360";
        case DayCount::THIRTY_360_ICMA: return "30/360 ICMA";
        default: return "UNKNOWN";
    }
}

// ============================================================================
// Ordinal date conversion ( Howard Hinnant's algorithm )
// ============================================================================

int64_t date_to_ordinal(int y, int m, int d) {
    if (m <= 2) { y -= 1; }
    int64_t era = (y >= 0 ? y : y - 399) / 146097;
    int64_t doe = y - era * 146097;
    int64_t yoe = (doe - doe/1460 + doe/36524 - doe/146097) * 365 + doe/4 - doe/100;
    int64_t doy = yoe + (d + (153*(m+1))/5 - 428) + 365*365 + 719468;
    return doy;
}

void ordinal_to_date(int64_t ord, int& y, int& m, int& d) {
    y = static_cast<int>(ord / 365);
    bool done = false;
    while (!done) {
        int64_t test_ord = date_to_ordinal(y, 1, 1);
        if (test_ord <= ord) {
            for (m = 1; m <= 12; m++) {
                int64_t month_ord = date_to_ordinal(y, m, 1);
                if (month_ord <= ord && ord < month_ord + 31) {
                    d = static_cast<int>(ord - month_ord) + 1;
                    done = true;
                    break;
                }
            }
            if (!done) y++;
        } else {
            y--;
        }
        if (y < 0) { y = 0; m = 1; d = 1; break; }
    }
}

// ============================================================================
// Leap year and days-in-month
// Defined in calendar.cpp - declared in calendar.h
// ============================================================================

// ============================================================================
// Date arithmetic
// Defined in calendar.cpp - declared in calendar.h
// ============================================================================

// ============================================================================
// Day-of-week (Zeller's congruence): 0=Saturday, 1=Sunday, 2=Monday, ..., 6=Friday
// Defined in calendar.cpp
// ============================================================================

// ============================================================================
// Day-count fraction between two ordinal dates
// ============================================================================

double daycount(double start, double end, DayCount convention) {
    int64_t actual = static_cast<int64_t>(end - start);
    return daycount_impl(actual, convention);
}

// ============================================================================
// Day-count fraction between two calendar dates
// ============================================================================

double daycount(int sy, int sm, int sd, int ey, int em, int ed, DayCount convention) {
    int64_t start_ord = date_to_ordinal(sy, sm, sd);
    int64_t end_ord = date_to_ordinal(ey, em, ed);
    return daycount(static_cast<double>(start_ord), static_cast<double>(end_ord), convention);
}

// ============================================================================
// 30/360 US (NASD) with optional EOD rule
// ============================================================================

double daycount_30u360_us(int sy, int sm, int sd, int ey, int em, int ed,
                          bool eod_month_rule) {
    int s_d = sd;
    int e_d = ed;

    // Standard NASD rules
    if (s_d == 31) s_d = 30;
    if (e_d == 31) {
        if (!(sd == 30 && sm == 2 && em != 2)) {
            e_d = 30;
        }
    }

    // EOD rule
    if (eod_month_rule) {
        bool start_last_month = (sd == 31 || (sd == 28 + is_leap_year(sy) && sm == 2));
        bool end_last_month   = (ed == 31 || (ed == 28 + is_leap_year(ey) && em == 2));
        if (start_last_month) s_d = 30;
        if (end_last_month)   e_d = 30;
    }

    int32_t days = (360 * (ey - sy))
        + (30 * (em - sm))
        + (e_d - s_d);

    return static_cast<double>(days) / 360.0;
}

// ============================================================================
// 30E/360 (European)
// ============================================================================

double daycount_30e360(int sy, int sm, int sd, int ey, int em, int ed) {
    int s_d = (sd > 30) ? 30 : sd;
    int e_d = (ed > 30) ? 30 : ed;
    int32_t days = (360 * (ey - sy))
        + (30 * (em - sm))
        + (e_d - s_d);
    return static_cast<double>(days) / 360.0;
}

// ============================================================================
// 30/360 ICMA
// ============================================================================

double daycount_30i360(int sy, int sm, int sd, int ey, int em, int ed) {
    int s_d = (sd > 30) ? 30 : sd;
    int e_d = (ed > 30) ? 30 : ed;
    int32_t days = (360 * (ey - sy))
        + (30 * (em - sm))
        + (e_d - s_d);
    return static_cast<double>(days) / 360.0;
}

// ============================================================================
// Demand elasticity: Q = a * P^(-e)
// ============================================================================

double demand_elasticity(double price, double elasticity, double amplitude) {
    if (price <= 0.0) return 0.0;
    if (elasticity <= 0.0) elasticity = std::abs(elasticity);
    return amplitude * std::pow(price, -elasticity);
}

// ============================================================================
// Yield-elasticity of price: -ModDur * y
// ============================================================================

double yield_elasticity_of_price(double modified_duration, double yield) {
    return -modified_duration * yield;
}

} // namespace bond