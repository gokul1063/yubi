// C-linkage wrappers for Python ctypes bindings
// This file provides C-linkage versions of the bond library functions

#include "daycount.h"
#include "calendar.h"
#include "schedule.h"

// Extern C wrappers for daycount functions
extern "C" {

int64_t date_to_ordinal_c(int y, int m, int d) {
    return bond::date_to_ordinal(y, m, d);
}

void ordinal_to_date_c(int64_t ord, int *y, int *m, int *d) {
    int yy, mm, dd;
    bond::ordinal_to_date(ord, yy, mm, dd);
    *y = yy;
    *m = mm;
    *d = dd;
}

bool is_leap_year_c(int y) {
    return bond::is_leap_year(y);
}

int days_in_month_c(int y, int m) {
    return bond::days_in_month(y, m);
}

void next_day_c(int y, int m, int d, int *out_y, int *out_m, int *out_d) {
    auto result = bond::next_day(y, m, d);
    *out_y = std::get<0>(result);
    *out_m = std::get<1>(result);
    *out_d = std::get<2>(result);
}

void prev_day_c(int y, int m, int d, int *out_y, int *out_m, int *out_d) {
    auto result = bond::prev_day(y, m, d);
    *out_y = std::get<0>(result);
    *out_m = std::get<1>(result);
    *out_d = std::get<2>(result);
}

int day_of_week_c(int y, int m, int d) {
    return bond::day_of_week(y, m, d);
}

bool is_weekend_c(int y, int m, int d) {
    return bond::is_weekend(y, m, d);
}

double daycount_c(double start, double end, int convention) {
    return bond::daycount(start, end, static_cast<bond::DayCount>(convention));
}

double daycount_c_cal(int sy, int sm, int sd, int ey, int em, int ed, int convention) {
    return bond::daycount(sy, sm, sd, ey, em, ed, static_cast<bond::DayCount>(convention));
}

double daycount_30u360_us_c(int sy, int sm, int sd, int ey, int em, int ed, bool eod_month_rule) {
    return bond::daycount_30u360_us(sy, sm, sd, ey, em, ed, eod_month_rule);
}

double daycount_30e360_c(int sy, int sm, int sd, int ey, int em, int ed) {
    return bond::daycount_30e360(sy, sm, sd, ey, em, ed);
}

double daycount_30i360_c(int sy, int sm, int sd, int ey, int em, int ed) {
    return bond::daycount_30i360(sy, sm, sd, ey, em, ed);
}

double demand_elasticity_c(double price, double elasticity, double amplitude) {
    return bond::demand_elasticity(price, elasticity, amplitude);
}

double yield_elasticity_of_price_c(double modified_duration, double yield) {
    return bond::yield_elasticity_of_price(modified_duration, yield);
}

} // extern "C"