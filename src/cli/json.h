#pragma once

#include <string>
#include <utility>
#include <vector>

namespace cli {

// Minimal JSON value + parser. The engine only needs flat records plus small
// arrays (holidays, elasticity point series), so a compact recursive parser is
// enough and avoids adding a third-party dependency to the pinned image.
struct Json {
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<Json> array;
    std::vector<std::pair<std::string, Json>> object;

    const Json* find(const std::string& key) const;
};

bool parse_json(const std::string& text, Json& out, std::string& error);
std::string json_quote(const std::string& text);
std::string format_number(double value);

}  // namespace cli
