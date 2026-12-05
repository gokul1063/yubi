#include "capi.h"

// Forward declarations of bond:: functions (declared in daycount.h/calendar.h)
namespace bond {
    int64_t date_to_ordinal(int y, int m, int d);
    void ordinal_to_date(int64_t ord, int *y, int *m, int *d);
    bool is_leap_year(int y);
    int days_in_month(int y, int m);
    void next_day(int y, int m, int d, int *out_y, int *out_m, int *out_d);
    void prev_day(int y, int m, int d, int *out_y, int *out_m, int *out_d);
    int day_of_week(int y, int m, int d);
    bool is_weekend(int y, int m, int d);
    
    double daycount(double start, double end, DayCount convention);
    double daycount_cal(int sy, int sm, int sd, int ey, int em, int ed, DayCount convention);
    double daycount_30u360_us(int sy, int sm, int sd, int ey, int em, int ed, bool eod_month_rule);
    double daycount_30e360(int sy, int sm, int sd, int ey, int em, int ed);
    double daycount_30i360(int sy, int sm, int sd, int ey, int em, int ed);
    
    double demand_elasticity(double price, double elasticity, double amplitude);
    double yield_elasticity_of_price(double modified_duration, double yield);
    
    double stub_actual_days(int sy, int sm, int sd, int ey, int em, int ed);
}

// Day-count implementations
extern "C" {

int64_t date_to_ordinal_c(int y, int m, int d) {
    return bond::date_to_ordinal(y, m, d);
}

void ordinal_to_date_c(int64_t ord, int *y, int *m, int *d) {
    int yy, mm, dd;
    bond::ordinal_to_date(ord, &yy, &mm, &dd);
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
    bond::next_day(y, m, d, out_y, out_m, out_d);
}

void prev_day_c(int y, int m, int d, int *out_y, int *out_m, int *out_d) {
    bond::prev_day(y, m, d, out_y, out_m, out_d);
}

int day_of_week_c(int y, int m, int d) {
    return bond::day_of_week(y, m, d);
}

bool is_weekend_c(int y, int m, int d) {
    return bond::is_weekend(y, m, d);
}

double daycount_c(double start, double end, DayCount convention) {
    return bond::daycount(start, end, convention);
}

double daycount_c_cal(int sy, int sm, int sd, int ey, int em, int ed, DayCount convention) {
    return bond::daycount_cal(sy, sm, sd, ey, em, ed, convention);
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

double stub_actual_days_c(int sy, int sm, int sd, int ey, int em, int ed) {
    return bond::stub_actual_days(sy, sm, sd, ey, em, ed);
}

} // extern "C"