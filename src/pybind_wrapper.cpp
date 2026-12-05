#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include "daycount.h"
#include "calendar.h"
#include "schedule.h"
#include "pricing.h"

namespace bond = ::bond;

// ============================================================================
// Day-count bindings
// ============================================================================

pybind11::module& init_daycount(pybind11::module& m) {
    m.def("daycount_name", &bond::daycount_name,
          "Convert DayCount enum to string");
    m.def("date_to_ordinal", &bond::date_to_ordinal,
          "Convert date to ordinal (days since year 0 month 1 day 1)");
    m.def("ordinal_to_date", &bond::ordinal_to_date,
          "Convert ordinal to date");
    m.def("is_leap_year", &bond::is_leap_year,
          "Check if a year is a leap year");
    m.def("days_in_month", &bond::days_in_month,
          "Get number of days in a month");
    m.def("next_day", &bond::next_day,
          "Get the next day");
    m.def("prev_day", &bond::prev_day,
          "Get the previous day");
    m.def("day_of_week", &bond::day_of_week,
          "Get day of week (0=Saturday, 1=Sunday, ..., 6=Friday)");
    m.def("is_weekend", &bond::is_weekend,
          "Check if date is a weekend");
    m.def("daycount", &bond::daycount,
          "Compute day-count fraction between two ordinal dates");
    m.def("daycount", static_cast<double (bond::*)(int, int, int, int, int, int, bond::DayCount)>(&bond::daycount),
          "Compute day-count fraction between two calendar dates");
    m.def("daycount_30u360_us", &bond::daycount_30u360_us,
          "Compute 30/360 US day-count fraction");
    m.def("daycount_30e360", &bond::daycount_30e360,
          "Compute 30E/360 (European) day-count fraction");
    m.def("daycount_30i360", &bond::daycount_30i360,
          "Compute 30/360 ICMA day-count fraction");
    m.def("demand_elasticity", &bond::demand_elasticity,
          "Compute demand elasticity Q = a * P^(-e)");
    m.def("yield_elasticity_of_price", &bond::yield_elasticity_of_price,
          "Compute yield-elasticity of price: -ModDur * y");
    return m;
}

// ============================================================================
// Holiday calendar bindings
// ============================================================================

pybind11::module& init_calendar(pybind11::module& m) {
    m.def("HolidayCalendar", [](pybind11::object holidays = pybind11::none()) {
        bond::HolidayCalendar cal;
        if (holidays.isNone()) return pybind11::cast(cal);
        auto hlist = holidays.cast<pybind11::list>();
        for (auto item : hlist) {
            std::string h = item.cast<std::string>();
            cal.add_holiday(h);
        }
        return pybind11::cast(cal);
    },
    "Create a holiday calendar with optional list of holidays");

    m.def("add_holiday", &bond::HolidayCalendar::add_holiday,
          "Add a holiday date (YYYY-MM-DD format)");

    m.def("add_holiday_ymd", [](int y, int m, int d) {
        bond::HolidayCalendar cal;
        cal.add_holiday(y, m, d);
        return pybind11::cast(cal);
    },
    "Add a holiday from year/month/day");

    m.def("is_holiday", &bond::HolidayCalendar::is_holiday,
          "Check if a date is a holiday");

    m.def("get_holidays", &bond::HolidayCalendar::get_holidays,
          "Get all holidays");

    m.def("adjust_business_day", &bond::adjust_business_day,
          "Adjust date to business day");

    m.def("adjust_preceding_business_day", &bond::adjust_preceding_business_day,
          "Adjust date to preceding business day");

    m.def("add_business_days", &bond::add_business_days,
          "Add N business days to a date");

    m.def("BusinessDayConvention", [](std::string name) {
        if (name == "FOLLOWING") return bond::BusinessDayConvention::FOLLOWING;
        if (name == "MODIFIED_FOLLOWING") return bond::BusinessDayConvention::MODIFIED_FOLLOWING;
        if (name == "PRECEDING") return bond::BusinessDayConvention::PRECEDING;
        if (name == "UNMODIFIED") return bond::BusinessDayConvention::UNMODIFIED;
        throw std::invalid_argument("Unknown convention");
    },
    "Convert string to BusinessDayConvention");

    return m;
}

// ============================================================================
// Main module initialization
// ============================================================================

pybind11::module init_bond_pricing(pybind11::module& m) {
    // Expose the namespace
    m.attr("DayCount") = pybind11::cast(bond::DayCount::ACT_360); // placeholder
    
    // Initialize daycount
    init_daycount(m);
    
    // Initialize calendar
    init_calendar(m);
    
    // Initialize schedule
    m.def("generate_schedule", &bond::generate_schedule,
          "Generate bond cash-flow schedule");
    m.def("classify_stub", &bond::classify_stub,
          "Classify stub period type");
    m.def("compute_accrued_interest", &bond::compute_accrued_interest,
          "Compute accrued interest");
    m.def("price_bond", &bond::price_bond,
          "Price bond and compute risk measures");
    m.def("price_bond_flat_yield", &bond::price_bond_flat_yield,
          "Price bond using flat yield curve");
    
    return m;
}