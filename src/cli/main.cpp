#include "cli/json.h"
#include "core/date.h"
#include "core/daycount.h"
#include "core/elasticity.h"
#include "core/pricing.h"
#include "core/schedule.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

std::atomic<int> g_stop_code{0};

void handle_signal(int sig) {
    g_stop_code.store(sig == SIGINT ? 130 : 143);
}

enum class InFormat { Jsonl, Csv };
enum class Command { Price, SolveYield, Elasticity, DayCount, Gen };

struct Result {
    std::string id;
    bool ok = false;
    std::string code;
    std::string message;
    bool elasticity = false;
    bool daycount = false;
    bool has_fit = false;
    double fit_a = 0.0;
    double fit_e = 0.0;
    double year_fraction = 0.0;
    long long actual_days = 0;
    bond::PriceResult price;
    bond::ElasticityResult elas;
};

struct InputRecord {
    cli::Json value;
    std::string parse_error;
};

bool get_string(const cli::Json& obj, const std::string& key, std::string& out) {
    const cli::Json* v = obj.find(key);
    if (v == nullptr) return false;
    if (v->type == cli::Json::Type::String) {
        out = v->string;
        return true;
    }
    if (v->type == cli::Json::Type::Number) {
        out = cli::format_number(v->number);
        return true;
    }
    if (v->type == cli::Json::Type::Bool) {
        out = v->boolean ? "true" : "false";
        return true;
    }
    return false;
}

bool get_number(const cli::Json& obj, const std::string& key, double& out) {
    const cli::Json* v = obj.find(key);
    if (v == nullptr) return false;
    if (v->type == cli::Json::Type::Number) {
        out = v->number;
        return true;
    }
    if (v->type == cli::Json::Type::String) {
        char* end = nullptr;
        const double value = std::strtod(v->string.c_str(), &end);
        if (end != nullptr && *end == '\0' && !v->string.empty()) {
            out = value;
            return true;
        }
    }
    return false;
}

bool get_bool(const cli::Json& obj, const std::string& key, bool& out) {
    const cli::Json* v = obj.find(key);
    if (v == nullptr) return false;
    if (v->type == cli::Json::Type::Bool) {
        out = v->boolean;
        return true;
    }
    if (v->type == cli::Json::Type::Number) {
        out = v->number != 0.0;
        return true;
    }
    if (v->type == cli::Json::Type::String) {
        if (v->string == "true" || v->string == "1") { out = true; return true; }
        if (v->string == "false" || v->string == "0") { out = false; return true; }
    }
    return false;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

bool parse_holidays(const cli::Json& rec, std::vector<bond::Date>& holidays, std::string& error) {
    holidays.clear();
    const cli::Json* v = rec.find("holidays");
    if (v == nullptr || v->type == cli::Json::Type::Null) return true;

    std::vector<std::string> tokens;
    if (v->type == cli::Json::Type::Array) {
        for (const auto& item : v->array) {
            if (item.type != cli::Json::Type::String) {
                error = "holidays array must contain strings";
                return false;
            }
            tokens.push_back(item.string);
        }
    } else if (v->type == cli::Json::Type::String) {
        std::string current;
        for (char c : v->string) {
            if (c == ',' || c == ';' || c == '|') {
                if (!trim(current).empty()) tokens.push_back(trim(current));
                current.clear();
            } else {
                current.push_back(c);
            }
        }
        if (!trim(current).empty()) tokens.push_back(trim(current));
    } else {
        error = "holidays must be an array or a delimited string";
        return false;
    }

    try {
        for (const auto& t : tokens) {
            if (!t.empty()) holidays.push_back(bond::parse_date(t));
        }
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
    return true;
}

struct ParsedBond {
    std::string id;
    bond::BondSpec spec;
    bond::Date settlement;
    bool has_yield = false;
    bool has_clean = false;
    double yield = 0.0;
    double clean = 0.0;
};

bool parse_bond(const cli::Json& rec, ParsedBond& out, std::string& error) {
    get_string(rec, "id", out.id);

    std::string issue_text, maturity_text;
    if (!get_string(rec, "issue", issue_text)) {
        error = "missing field 'issue'";
        return false;
    }
    if (!get_string(rec, "maturity", maturity_text)) {
        error = "missing field 'maturity'";
        return false;
    }
    try {
        out.spec.issue = bond::parse_date(issue_text);
        out.spec.maturity = bond::parse_date(maturity_text);
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }

    double number = 0.0;
    out.spec.face = get_number(rec, "face", number) ? number : 100.0;
    out.spec.coupon_rate = get_number(rec, "coupon", number) ? number : 0.0;
    out.spec.end_of_month = get_bool(rec, "eom", out.spec.end_of_month) ? out.spec.end_of_month : false;

    out.spec.frequency = bond::Frequency::SEMIANNUAL;
    if (get_number(rec, "frequency", number)) {
        if (!bond::parse_frequency_int(static_cast<int>(std::llround(number)), out.spec.frequency)) {
            error = "frequency must be one of 1, 2, 4, 12";
            return false;
        }
    } else {
        std::string freq_text;
        if (get_string(rec, "frequency", freq_text) && !freq_text.empty()) {
            if (!bond::parse_frequency(freq_text, out.spec.frequency)) {
                error = "frequency must be one of 1, 2, 4, 12";
                return false;
            }
        }
    }

    out.spec.daycount = bond::DayCount::ACT_365F;
    std::string daycount_text;
    if (get_string(rec, "daycount", daycount_text) && !daycount_text.empty()) {
        if (!bond::parse_daycount(daycount_text, out.spec.daycount)) {
            error = "unknown daycount '" + daycount_text + "'";
            return false;
        }
    }

    out.spec.bdc = bond::BusinessDayConvention::FOLLOWING;
    std::string bdc_text;
    if (get_string(rec, "bdc", bdc_text) && !bdc_text.empty()) {
        if (!bond::parse_bdc(bdc_text, out.spec.bdc)) {
            error = "unknown business-day convention '" + bdc_text + "'";
            return false;
        }
    }

    std::vector<bond::Date> holidays;
    if (!parse_holidays(rec, holidays, error)) return false;
    out.spec.calendar = bond::make_calendar(std::move(holidays));

    std::string settlement_text, trade_text;
    if (get_string(rec, "settlement", settlement_text) && !settlement_text.empty()) {
        try {
            out.settlement = bond::parse_date(settlement_text);
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    } else if (get_string(rec, "trade_date", trade_text) && !trade_text.empty()) {
        bond::Date trade;
        try {
            trade = bond::parse_date(trade_text);
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
        int settlement_days = 0;
        if (get_number(rec, "settlement_days", number)) {
            settlement_days = static_cast<int>(std::llround(number));
        }
        out.settlement = out.spec.calendar.advance_business_days(trade, settlement_days);
    } else {
        error = "missing field 'settlement' (or 'trade_date' plus 'settlement_days')";
        return false;
    }

    if (get_number(rec, "yield", number)) {
        out.has_yield = true;
        out.yield = number;
    }
    if (get_number(rec, "clean", number)) {
        out.has_clean = true;
        out.clean = number;
    } else if (get_number(rec, "price", number)) {
        out.has_clean = true;
        out.clean = number;
    }
    return true;
}

Result process_bond(const cli::Json& rec, Command command) {
    Result r;
    ParsedBond parsed;
    std::string error;
    if (!parse_bond(rec, parsed, error)) {
        r.id = parsed.id;
        r.code = "BAD_INPUT";
        r.message = error;
        return r;
    }
    r.id = parsed.id;

    if (command == Command::SolveYield || !parsed.has_yield) {
        if (!parsed.has_clean) {
            r.code = "BAD_INPUT";
            r.message = "missing field 'clean' (or 'price') for yield solving";
            return r;
        }
        r.price = bond::price_from_clean(parsed.spec, parsed.settlement, parsed.clean);
    } else {
        r.price = bond::price_from_yield(parsed.spec, parsed.settlement, parsed.yield);
    }

    r.ok = r.price.ok();
    if (!r.ok) {
        r.code = bond::status_name(r.price.status);
        r.message = r.price.message;
    }
    return r;
}

Result process_elasticity(const cli::Json& rec) {
    Result r;
    get_string(rec, "id", r.id);

    double a = 0.0, e = 0.0, price = 0.0;
    bool has_a = get_number(rec, "a", a);
    bool has_e = get_number(rec, "e", e);
    bool has_price = get_number(rec, "price", price);

    const cli::Json* prices = rec.find("prices");
    const cli::Json* quantities = rec.find("quantities");
    if (prices != nullptr && quantities != nullptr) {
        if (prices->type != cli::Json::Type::Array || quantities->type != cli::Json::Type::Array ||
            prices->array.size() != quantities->array.size()) {
            r.code = "BAD_INPUT";
            r.message = "prices and quantities must be arrays of equal length";
            return r;
        }
        std::vector<double> p, q;
        for (size_t i = 0; i < prices->array.size(); ++i) {
            if (prices->array[i].type != cli::Json::Type::Number ||
                quantities->array[i].type != cli::Json::Type::Number) {
                r.code = "BAD_INPUT";
                r.message = "prices and quantities must contain numbers";
                return r;
            }
            p.push_back(prices->array[i].number);
            q.push_back(quantities->array[i].number);
        }
        bond::FitResult fit = bond::fit_log_log(p, q);
        if (!fit.ok) {
            r.code = "BAD_INPUT";
            r.message = fit.message;
            return r;
        }
        r.has_fit = true;
        r.fit_a = fit.a;
        r.fit_e = fit.e;
        if (!has_price) {
            price = p.back();
            has_price = true;
        }
        if (!has_a) { a = fit.a; has_a = true; }
        if (!has_e) { e = fit.e; has_e = true; }
    }

    if (!has_a || !has_e || !has_price) {
        r.code = "BAD_INPUT";
        r.message = "elasticity needs 'a', 'e' and 'price' (or 'prices'/'quantities' for a fit)";
        return r;
    }
    if (!(price > 0.0) || !(a > 0.0) || !(e > 0.0)) {
        r.code = "BAD_INPUT";
        r.message = "a, e and price must be positive";
        return r;
    }

    r.elasticity = true;
    r.elas = bond::analyze_constant_elasticity(a, e, price);
    r.ok = true;
    return r;
}

Result process_daycount(const cli::Json& rec) {
    Result r;
    get_string(rec, "id", r.id);

    std::string start_text, end_text, dc_text;
    if (!get_string(rec, "start", start_text) || !get_string(rec, "end", end_text)) {
        r.code = "BAD_INPUT";
        r.message = "daycount needs 'start' and 'end' dates";
        return r;
    }
    if (!get_string(rec, "daycount", dc_text)) {
        r.code = "BAD_INPUT";
        r.message = "daycount needs a 'daycount' name";
        return r;
    }

    bond::Date start, end;
    bond::DayCount dc;
    try {
        start = bond::parse_date(start_text);
        end = bond::parse_date(end_text);
    } catch (const std::exception& e) {
        r.code = "BAD_INPUT";
        r.message = e.what();
        return r;
    }
    if (!bond::parse_daycount(dc_text, dc)) {
        r.code = "BAD_INPUT";
        r.message = "unknown daycount '" + dc_text + "'";
        return r;
    }

    bond::RefPeriod ref;
    const bond::RefPeriod* ref_ptr = nullptr;
    std::string ref_start_text, ref_end_text;
    if (get_string(rec, "ref_start", ref_start_text) && get_string(rec, "ref_end", ref_end_text)) {
        double frequency = 2.0;
        get_number(rec, "frequency", frequency);
        try {
            ref.start = bond::parse_date(ref_start_text);
            ref.end = bond::parse_date(ref_end_text);
        } catch (const std::exception& e) {
            r.code = "BAD_INPUT";
            r.message = e.what();
            return r;
        }
        ref.frequency = static_cast<int>(std::llround(frequency));
        ref_ptr = &ref;
    }

    try {
        r.year_fraction = bond::year_fraction(dc, start, end, ref_ptr);
    } catch (const std::exception& e) {
        r.code = "BAD_INPUT";
        r.message = e.what();
        return r;
    }
    r.actual_days = bond::days_between(start, end);
    r.daycount = true;
    r.ok = true;
    return r;
}

bool has_elasticity_header(Command command) { return command == Command::Elasticity; }

std::string render_json(const Result& r) {
    std::ostringstream os;
    os << "{\"id\":" << cli::json_quote(r.id) << ",\"ok\":" << (r.ok ? "true" : "false");
    if (!r.ok) {
        os << ",\"error\":{\"code\":" << cli::json_quote(r.code)
           << ",\"message\":" << cli::json_quote(r.message) << "}";
    } else if (r.daycount) {
        os << ",\"year_fraction\":" << cli::format_number(r.year_fraction)
           << ",\"days\":" << r.actual_days;
    } else if (r.elasticity) {
        os << ",\"elasticity\":" << cli::format_number(r.elas.elasticity)
           << ",\"quantity\":" << cli::format_number(r.elas.quantity)
           << ",\"revenue\":" << cli::format_number(r.elas.revenue)
           << ",\"behavior\":" << cli::json_quote(bond::revenue_behavior_name(r.elas.behavior))
           << ",\"has_finite_maximum\":" << (r.elas.has_finite_maximum ? "true" : "false")
           << ",\"revenue_maximizing_price\":" << cli::format_number(r.elas.revenue_maximizing_price);
        if (r.has_fit) {
            os << ",\"fit\":{\"a\":" << cli::format_number(r.fit_a)
               << ",\"e\":" << cli::format_number(r.fit_e) << "}";
        }
    } else {
        os << ",\"settlement\":" << cli::json_quote(bond::to_iso(r.price.settlement))
           << ",\"dirty\":" << cli::format_number(r.price.dirty)
           << ",\"clean\":" << cli::format_number(r.price.clean)
           << ",\"accrued\":" << cli::format_number(r.price.accrued)
           << ",\"ytm\":" << cli::format_number(r.price.ytm)
           << ",\"macaulay\":" << cli::format_number(r.price.macaulay)
           << ",\"modified\":" << cli::format_number(r.price.modified)
           << ",\"convexity\":" << cli::format_number(r.price.convexity)
           << ",\"dv01\":" << cli::format_number(r.price.dv01)
           << ",\"cashflows\":[";
        for (size_t i = 0; i < r.price.cashflows.size(); ++i) {
            if (i) os << ",";
            const auto& cf = r.price.cashflows[i];
            os << "{\"date\":" << cli::json_quote(bond::to_iso(cf.date))
               << ",\"amount\":" << cli::format_number(cf.amount)
               << ",\"redemption\":" << (cf.redemption ? "true" : "false") << "}";
        }
        os << "]";
    }
    os << "}";
    return os.str();
}

std::string csv_escape(const std::string& text) {
    if (text.find_first_of(",\"\n\r") == std::string::npos) return text;
    std::string out = "\"";
    for (char c : text) {
        if (c == '"') out += "\"\"";
        else out.push_back(c);
    }
    out.push_back('"');
    return out;
}

std::string csv_number(double v) {
    if (!std::isfinite(v)) return "";
    return cli::format_number(v);
}

std::string csv_header(Command command) {
    if (command == Command::DayCount) {
        return "id,ok,error_code,error_message,year_fraction,days";
    }
    if (has_elasticity_header(command)) {
        return "id,ok,error_code,error_message,elasticity,quantity,revenue,behavior,has_finite_maximum,"
               "revenue_maximizing_price,fit_a,fit_e";
    }
    return "id,ok,error_code,error_message,settlement,dirty,clean,accrued,ytm,macaulay,modified,"
           "convexity,dv01";
}

std::string render_csv(const Result& r, Command command) {
    std::ostringstream os;
    os << csv_escape(r.id) << "," << (r.ok ? "true" : "false") << "," << csv_escape(r.code) << ","
       << csv_escape(r.message);
    if (r.ok && r.daycount) {
        os << "," << csv_number(r.year_fraction) << "," << r.actual_days;
    } else if (r.ok && r.elasticity) {
        os << "," << csv_number(r.elas.elasticity) << "," << csv_number(r.elas.quantity) << ","
           << csv_number(r.elas.revenue) << "," << bond::revenue_behavior_name(r.elas.behavior) << ","
           << (r.elas.has_finite_maximum ? "true" : "false") << ","
           << csv_number(r.elas.revenue_maximizing_price) << ","
           << (r.has_fit ? csv_number(r.fit_a) : "") << "," << (r.has_fit ? csv_number(r.fit_e) : "");
    } else if (r.ok) {
        os << "," << bond::to_iso(r.price.settlement) << "," << csv_number(r.price.dirty) << ","
           << csv_number(r.price.clean) << "," << csv_number(r.price.accrued) << ","
           << csv_number(r.price.ytm) << "," << csv_number(r.price.macaulay) << ","
           << csv_number(r.price.modified) << "," << csv_number(r.price.convexity) << ","
           << csv_number(r.price.dv01);
    } else {
        int pad = 9;
        if (command == Command::DayCount) pad = 2;
        else if (command == Command::Elasticity) pad = 8;
        for (int i = 0; i < pad; ++i) os << ",";
    }
    return os.str();
}

std::vector<std::vector<std::string>> parse_csv(const std::string& text, std::string& error) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string field;
    bool quoted = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < text.size() && text[i + 1] == '"') {
                    field.push_back('"');
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field.push_back(c);
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            row.push_back(field);
            field.clear();
        } else if (c == '\n') {
            row.push_back(field);
            field.clear();
            if (!(row.size() == 1 && row[0].empty())) rows.push_back(row);
            row.clear();
        } else if (c != '\r') {
            field.push_back(c);
        }
    }
    if (!field.empty() || !row.empty()) {
        row.push_back(field);
        if (!(row.size() == 1 && row[0].empty())) rows.push_back(row);
    }
    if (rows.empty()) error = "empty CSV input";
    return rows;
}

std::vector<InputRecord> parse_input(const std::string& text, InFormat format, std::string& fatal) {
    std::vector<InputRecord> records;
    if (format == InFormat::Jsonl) {
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            if (trim(line).empty()) continue;
            InputRecord rec;
            if (!cli::parse_json(line, rec.value, rec.parse_error)) {
                rec.parse_error = "invalid JSON: " + rec.parse_error;
            }
            records.push_back(std::move(rec));
        }
        return records;
    }

    std::string error;
    auto rows = parse_csv(text, error);
    if (!error.empty()) {
        fatal = error;
        return records;
    }
    const std::vector<std::string>& header = rows.front();
    for (size_t r = 1; r < rows.size(); ++r) {
        InputRecord rec;
        if (rows[r].size() != header.size()) {
            rec.parse_error = "CSV row has " + std::to_string(rows[r].size()) + " columns, expected " +
                              std::to_string(header.size());
            records.push_back(std::move(rec));
            continue;
        }
        rec.value.type = cli::Json::Type::Object;
        for (size_t c = 0; c < header.size(); ++c) {
            cli::Json cell;
            cell.type = cli::Json::Type::String;
            cell.string = rows[r][c];
            rec.value.object.emplace_back(header[c], std::move(cell));
        }
        records.push_back(std::move(rec));
    }
    return records;
}

Result record_error(const InputRecord& in, const std::string& message) {
    Result r;
    if (in.value.type == cli::Json::Type::Object) get_string(in.value, "id", r.id);
    r.code = "BAD_INPUT";
    r.message = message;
    return r;
}

Result process_record(const InputRecord& in, Command command) {
    if (!in.parse_error.empty()) return record_error(in, in.parse_error);
    if (command == Command::Elasticity) return process_elasticity(in.value);
    if (command == Command::DayCount) return process_daycount(in.value);
    return process_bond(in.value, command);
}

std::string read_all(std::istream& in) {
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

int current_rss_mb() {
    std::ifstream statm("/proc/self/statm");
    long long total_pages = 0, resident_pages = 0;
    if (!(statm >> total_pages >> resident_pages)) return 0;
    return static_cast<int>((resident_pages * 4096LL) / (1024LL * 1024LL));
}

int peak_rss_mb() {
    std::ifstream status("/proc/self/status");
    std::string key;
    while (status >> key) {
        if (key == "VmHWM:") {
            long long kb = 0;
            if (status >> kb) return static_cast<int>(kb / 1024LL);
        }
        std::string rest;
        std::getline(status, rest);
    }
    return current_rss_mb();
}

std::string gen_record(std::mt19937_64& rng, int index) {
    std::uniform_int_distribution<int> year_dist(2010, 2024);
    std::uniform_int_distribution<int> month_dist(1, 12);
    std::uniform_int_distribution<int> day_dist(1, 28);
    std::uniform_int_distribution<int> term_dist(1, 30);
    std::uniform_int_distribution<int> freq_dist(0, 3);
    std::uniform_int_distribution<int> dc_dist(0, 5);
    std::uniform_int_distribution<int> bdc_dist(0, 3);
    std::uniform_int_distribution<int> bool_dist(0, 1);
    std::uniform_real_distribution<double> coupon_dist(0.0, 0.12);
    std::uniform_real_distribution<double> yield_dist(-0.01, 0.15);

    const int freq_values[4] = {1, 2, 4, 12};
    const char* daycounts[6] = {"ACT/360", "ACT/365F", "30/360 US", "30E/360", "ACT/ACT ISDA",
                                "ACT/ACT ICMA"};
    const char* bdcs[4] = {"UNADJUSTED", "FOLLOWING", "MODIFIED_FOLLOWING", "PRECEDING"};

    bond::Date issue(year_dist(rng), month_dist(rng), day_dist(rng));
    const int term_months = term_dist(rng) * 12;
    bond::Date maturity = bond::add_months(issue, term_months);
    const int64_t span = bond::days_between(issue, maturity);
    std::uniform_int_distribution<int64_t> settle_dist(0, std::max<int64_t>(1, span - 1));
    bond::Date settlement = bond::civil_from_days(bond::days_from_civil(issue) + settle_dist(rng));
    const int frequency = freq_values[freq_dist(rng)];

    std::ostringstream os;
    os << "{\"id\":\"gen-" << index << "\",\"issue\":\"" << bond::to_iso(issue)
       << "\",\"maturity\":\"" << bond::to_iso(maturity) << "\",\"settlement\":\""
       << bond::to_iso(settlement) << "\",\"coupon\":" << cli::format_number(coupon_dist(rng))
       << ",\"frequency\":" << frequency << ",\"face\":100,\"daycount\":\""
       << daycounts[dc_dist(rng)] << "\",\"bdc\":\"" << bdcs[bdc_dist(rng)]
       << "\",\"eom\":" << (bool_dist(rng) ? "true" : "false")
       << ",\"yield\":" << cli::format_number(yield_dist(rng)) << "}";
    return os.str();
}

void print_usage(std::ostream& os) {
    os << "bondprice - high-precision bond pricing engine\n\n"
       << "Usage:\n"
       << "  bondprice price      --input FILE|- [--format jsonl|csv] [--out-format jsonl|csv]\n"
       << "                       [--threads N] [--timeout SECONDS] [--max-rss-mb MB] [--stats]\n"
       << "  bondprice solve-yield --input FILE|- [options]\n"
       << "  bondprice elasticity --input FILE|- [options]\n"
       << "  bondprice daycount   --input FILE|- [options]\n"
       << "  bondprice gen        --count N --seed S [--format jsonl|csv]\n"
       << "  bondprice --help\n\n"
       << "Input fields (JSON Lines object per line, or CSV header):\n"
       << "  id, issue, maturity, settlement (or trade_date + settlement_days),\n"
       << "  coupon (annual decimal), frequency (1|2|4|12), face, daycount,\n"
       << "  bdc, eom, holidays, yield, clean (alias: price)\n\n"
       << "Day counts: ACT/360, ACT/365F, 30/360 US, 30E/360, ACT/ACT ISDA, ACT/ACT ICMA\n"
       << "Business-day conventions: UNADJUSTED, FOLLOWING, MODIFIED_FOLLOWING, PRECEDING\n\n"
       << "Exit codes: 0 ok, 1 usage/IO, 2 invalid records, 3 memory guard,\n"
       << "            124 timeout, 130 SIGINT, 143 SIGTERM\n"
       << "With --stats, a JSON timing summary is written to stderr.\n";
}

bool parse_format(const std::string& text, InFormat& out) {
    if (text == "jsonl" || text == "json") { out = InFormat::Jsonl; return true; }
    if (text == "csv") { out = InFormat::Csv; return true; }
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    if (argc < 2) {
        print_usage(std::cerr);
        return 1;
    }

    const std::string first = argv[1];
    if (first == "--help" || first == "-h" || first == "help") {
        print_usage(std::cout);
        return 0;
    }

    Command command;
    if (first == "price") command = Command::Price;
    else if (first == "solve-yield") command = Command::SolveYield;
    else if (first == "elasticity") command = Command::Elasticity;
    else if (first == "daycount") command = Command::DayCount;
    else if (first == "gen") command = Command::Gen;
    else {
        std::cerr << "unknown command '" << first << "'\n";
        print_usage(std::cerr);
        return 1;
    }

    std::string input_path = "-";
    InFormat format = InFormat::Jsonl;
    InFormat out_format = InFormat::Jsonl;
    bool out_format_set = false;
    int threads = 0;
    int timeout_seconds = 0;
    int max_rss_mb = 0;
    int count = 1000;
    unsigned long long seed = 42;
    bool stats = false;

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage(std::cout);
            return 0;
        }
        if (arg == "--input" && i + 1 < argc) {
            input_path = argv[++i];
        } else if (arg == "--format" && i + 1 < argc) {
            if (!parse_format(argv[++i], format)) {
                std::cerr << "invalid --format\n";
                return 1;
            }
        } else if (arg == "--out-format" && i + 1 < argc) {
            if (!parse_format(argv[++i], out_format)) {
                std::cerr << "invalid --out-format\n";
                return 1;
            }
            out_format_set = true;
        } else if (arg == "--threads" && i + 1 < argc) {
            threads = std::atoi(argv[++i]);
        } else if (arg == "--timeout" && i + 1 < argc) {
            timeout_seconds = std::atoi(argv[++i]);
        } else if (arg == "--max-rss-mb" && i + 1 < argc) {
            max_rss_mb = std::atoi(argv[++i]);
        } else if (arg == "--count" && i + 1 < argc) {
            count = std::atoi(argv[++i]);
        } else if (arg == "--seed" && i + 1 < argc) {
            seed = std::strtoull(argv[++i], nullptr, 10);
        } else if (arg == "--stats") {
            stats = true;
        } else {
            std::cerr << "unknown argument '" << arg << "'\n";
            return 1;
        }
    }

    if (!out_format_set) out_format = format;
    if (threads <= 0) {
        threads = static_cast<int>(std::thread::hardware_concurrency());
        if (const char* env = std::getenv("BONDPRICE_THREADS")) {
            const int from_env = std::atoi(env);
            if (from_env > 0) threads = from_env;
        }
        if (threads <= 0) threads = 1;
    }
    if (count < 0) count = 0;

    if (command == Command::Gen) {
        std::mt19937_64 rng(seed);
        std::ostream* out = &std::cout;
        std::ofstream file;
        if (input_path != "-") {
            file.open(input_path);
            if (!file) {
                std::cerr << "cannot open output file '" << input_path << "'\n";
                return 1;
            }
            out = &file;
        }
        if (out_format == InFormat::Csv) {
            *out << "id,issue,maturity,settlement,coupon,frequency,face,daycount,bdc,eom,yield\n";
        }
        for (int i = 0; i < count; ++i) {
            const std::string json = gen_record(rng, i);
            if (out_format == InFormat::Jsonl) {
                *out << json << "\n";
            } else {
                cli::Json parsed;
                std::string error;
                cli::parse_json(json, parsed, error);
                auto field = [&](const char* key) {
                    const cli::Json* v = parsed.find(key);
                    return v == nullptr ? std::string() : (v->type == cli::Json::Type::String ? v->string : cli::format_number(v->number));
                };
                *out << field("id") << "," << field("issue") << "," << field("maturity") << ","
                     << field("settlement") << "," << field("coupon") << "," << field("frequency") << ","
                     << field("face") << "," << field("daycount") << "," << field("bdc") << ","
                     << field("eom") << "," << field("yield") << "\n";
            }
        }
        return 0;
    }

    std::string text;
    if (input_path == "-") {
        text = read_all(std::cin);
    } else {
        std::ifstream file(input_path);
        if (!file) {
            std::cerr << "cannot open input file '" << input_path << "'\n";
            return 1;
        }
        text = read_all(file);
    }

    std::string fatal;
    std::vector<InputRecord> inputs = parse_input(text, format, fatal);
    if (!fatal.empty()) {
        std::cerr << fatal << "\n";
        return 1;
    }
    if (inputs.empty()) {
        std::cerr << "no input records\n";
        return 1;
    }

    const size_t n = inputs.size();
    std::vector<Result> results(n);
    std::vector<std::atomic<bool>> done(n);
    std::vector<long long> durations_ns(n, 0);
    for (size_t i = 0; i < n; ++i) done[i].store(false);

    std::atomic<size_t> next{0};
    const auto started = std::chrono::steady_clock::now();

    auto worker = [&]() {
        while (true) {
            if (g_stop_code.load() != 0) return;
            const size_t i = next.fetch_add(1);
            if (i >= n) return;
            if (timeout_seconds > 0) {
                const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::steady_clock::now() - started);
                if (elapsed.count() >= timeout_seconds) {
                    int expected = 0;
                    g_stop_code.compare_exchange_strong(expected, 124);
                    return;
                }
            }
            if (max_rss_mb > 0 && (i % 64 == 0) && current_rss_mb() > max_rss_mb) {
                int expected = 0;
                g_stop_code.compare_exchange_strong(expected, 3);
                return;
            }
            const auto t0 = std::chrono::steady_clock::now();
            results[i] = process_record(inputs[i], command);
            const auto t1 = std::chrono::steady_clock::now();
            durations_ns[i] = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
            done[i].store(true);
        }
    };

    std::vector<std::thread> pool;
    const int workers = std::max(1, std::min<int>(threads, static_cast<int>(n)));
    for (int t = 1; t < workers; ++t) pool.emplace_back(worker);
    worker();
    for (auto& t : pool) t.join();

    size_t completed = 0;
    bool any_failed = false;
    for (size_t i = 0; i < n; ++i) {
        if (!done[i].load()) continue;
        ++completed;
        if (!results[i].ok) any_failed = true;
    }

    if (completed > 0 && out_format == InFormat::Csv) {
        std::cout << csv_header(command) << "\n";
    }
    for (size_t i = 0; i < n; ++i) {
        if (!done[i].load()) continue;
        if (out_format == InFormat::Csv) std::cout << render_csv(results[i], command) << "\n";
        else std::cout << render_json(results[i]) << "\n";
    }

    if (stats) {
        const auto finished = std::chrono::steady_clock::now();
        const double wall = std::chrono::duration<double>(finished - started).count();
        std::vector<long long> samples;
        samples.reserve(completed);
        double sum = 0.0;
        for (size_t i = 0; i < n; ++i) {
            if (!done[i].load()) continue;
            samples.push_back(durations_ns[i]);
            sum += static_cast<double>(durations_ns[i]);
        }
        std::sort(samples.begin(), samples.end());
        auto percentile = [&](double p) -> double {
            if (samples.empty()) return 0.0;
            size_t idx = static_cast<size_t>(std::ceil(p / 100.0 * samples.size()));
            if (idx == 0) idx = 1;
            if (idx > samples.size()) idx = samples.size();
            return static_cast<double>(samples[idx - 1]) / 1000.0;
        };
        const double mean = samples.empty() ? 0.0 : (sum / samples.size()) / 1000.0;
        std::cerr << "{\"stats\":{\"count\":" << completed
                  << ",\"threads\":" << workers
                  << ",\"wall_s\":" << cli::format_number(wall)
                  << ",\"bonds_per_sec\":" << cli::format_number(wall > 0 ? completed / wall : 0.0)
                  << ",\"mean_us\":" << cli::format_number(mean)
                  << ",\"p50_us\":" << cli::format_number(percentile(50))
                  << ",\"p95_us\":" << cli::format_number(percentile(95))
                  << ",\"p99_us\":" << cli::format_number(percentile(99))
                  << ",\"peak_rss_mb\":" << peak_rss_mb() << "}}\n";
    }

    const int stop_code = g_stop_code.load();
    if (stop_code != 0) return stop_code;
    return any_failed ? 2 : 0;
}
