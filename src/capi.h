#ifndef BOND_CAPI_H
#define BOND_CAPI_H

#include <stdint.h>

/* Day-count conventions - match bond::DayCount enum values */
typedef enum {
    DAYCOUNT_ACT_ACT_ICMA = 0,
    DAYCOUNT_ACT_ACT_ISDA = 1,
    DAYCOUNT_ACT_360 = 2,
    DAYCOUNT_ACT_365F = 3,
    DAYCOUNT_THIRTY_360_US = 4,
    DAYCOUNT_THIRTY_360_EU = 5,
    DAYCOUNT_THIRTY_360_ICMA = 6
} DayCount;

/* Date functions */
int64_t date_to_ordinal(int y, int m, int d);
void ordinal_to_date(int64_t ord, int *y, int *m, int *d);
bool is_leap_year(int y);
int days_in_month(int y, int m);
void next_day(int y, int m, int d, int *out_y, int *out_m, int *out_d);
void prev_day(int y, int m, int d, int *out_y, int *out_m, int *out_d);
int day_of_week(int y, int m, int d);
bool is_weekend(int y, int m, int d);

/* Day-count fractions */
double daycount(double start, double end, DayCount convention);
double daycount_cal(int sy, int sm, int sd, int ey, int em, int ed, DayCount convention);
double daycount_30u360_us(int sy, int sm, int sd, int ey, int em, int ed, bool eod_month_rule);
double daycount_30e360(int sy, int sm, int sd, int ey, int em, int ed);
double daycount_30i360(int sy, int sm, int sd, int ey, int em, int ed);

/* Demand elasticity */
double demand_elasticity(double price, double elasticity, double amplitude);

/* Yield-elasticity of price */
double yield_elasticity_of_price(double modified_duration, double yield);

/* Schedule */
double stub_actual_days(int sy, int sm, int sd, int ey, int em, int ed);

#endif /* BOND_CAPI_H */