#include "json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace cli {

const Json* Json::find(const std::string& key) const {
    if (type != Type::Object) return nullptr;
    for (const auto& kv : object) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

namespace {

struct Parser {
    const std::string& text;
    size_t pos = 0;

    explicit Parser(const std::string& t) : text(t) {}

    void skip() {
        while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\n' || text[pos] == '\r')) {
            ++pos;
        }
    }

    bool consume(char c) {
        skip();
        if (pos < text.size() && text[pos] == c) {
            ++pos;
            return true;
        }
        return false;
    }

    bool parse_value(Json& out, std::string& error) {
        skip();
        if (pos >= text.size()) {
            error = "unexpected end of JSON";
            return false;
        }
        const char c = text[pos];
        if (c == '{') return parse_object(out, error);
        if (c == '[') return parse_array(out, error);
        if (c == '"') {
            out.type = Json::Type::String;
            return parse_string(out.string, error);
        }
        if (c == 't' || c == 'f') return parse_bool(out, error);
        if (c == 'n') return parse_null(out, error);
        return parse_number(out, error);
    }

    bool parse_object(Json& out, std::string& error) {
        out.type = Json::Type::Object;
        ++pos;  // {
        skip();
        if (consume('}')) return true;
        while (true) {
            skip();
            if (pos >= text.size() || text[pos] != '"') {
                error = "expected object key string";
                return false;
            }
            std::string key;
            if (!parse_string(key, error)) return false;
            if (!consume(':')) {
                error = "expected ':' after object key";
                return false;
            }
            Json value;
            if (!parse_value(value, error)) return false;
            out.object.emplace_back(std::move(key), std::move(value));
            skip();
            if (consume('}')) return true;
            if (!consume(',')) {
                error = "expected ',' or '}' in object";
                return false;
            }
        }
    }

    bool parse_array(Json& out, std::string& error) {
        out.type = Json::Type::Array;
        ++pos;  // [
        skip();
        if (consume(']')) return true;
        while (true) {
            Json value;
            if (!parse_value(value, error)) return false;
            out.array.push_back(std::move(value));
            skip();
            if (consume(']')) return true;
            if (!consume(',')) {
                error = "expected ',' or ']' in array";
                return false;
            }
        }
    }

    bool parse_string(std::string& out, std::string& error) {
        if (pos >= text.size() || text[pos] != '"') {
            error = "expected string";
            return false;
        }
        ++pos;
        out.clear();
        while (pos < text.size()) {
            const unsigned char c = static_cast<unsigned char>(text[pos++]);
            if (c == '"') return true;
            if (c != '\\') {
                out.push_back(static_cast<char>(c));
                continue;
            }
            if (pos >= text.size()) {
                error = "unterminated escape";
                return false;
            }
            const char e = text[pos++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    if (pos + 4 > text.size()) {
                        error = "bad \\u escape";
                        return false;
                    }
                    unsigned code = 0;
                    for (int i = 0; i < 4; ++i) {
                        const char h = text[pos++];
                        code <<= 4;
                        if (h >= '0' && h <= '9') code |= static_cast<unsigned>(h - '0');
                        else if (h >= 'a' && h <= 'f') code |= static_cast<unsigned>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') code |= static_cast<unsigned>(h - 'A' + 10);
                        else {
                            error = "bad hex in \\u escape";
                            return false;
                        }
                    }
                    if (code < 0x80) {
                        out.push_back(static_cast<char>(code));
                    } else if (code < 0x800) {
                        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
                        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                    } else {
                        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
                        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                    }
                    break;
                }
                default:
                    error = std::string("bad escape '\\") + e + "'";
                    return false;
            }
        }
        error = "unterminated string";
        return false;
    }

    bool parse_bool(Json& out, std::string& error) {
        if (text.compare(pos, 4, "true") == 0) {
            pos += 4;
            out.type = Json::Type::Bool;
            out.boolean = true;
            return true;
        }
        if (text.compare(pos, 5, "false") == 0) {
            pos += 5;
            out.type = Json::Type::Bool;
            out.boolean = false;
            return true;
        }
        error = "invalid literal";
        return false;
    }

    bool parse_null(Json& out, std::string& error) {
        if (text.compare(pos, 4, "null") == 0) {
            pos += 4;
            out.type = Json::Type::Null;
            return true;
        }
        error = "invalid literal";
        return false;
    }

    bool parse_number(Json& out, std::string& error) {
        const size_t start = pos;
        if (pos < text.size() && (text[pos] == '-' || text[pos] == '+')) ++pos;
        while (pos < text.size()) {
            const char c = text[pos];
            if ((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
                ++pos;
            } else {
                break;
            }
        }
        if (pos == start) {
            error = "expected number";
            return false;
        }
        const std::string token = text.substr(start, pos - start);
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (end == nullptr || *end != '\0') {
            error = "invalid number '" + token + "'";
            return false;
        }
        out.type = Json::Type::Number;
        out.number = value;
        return true;
    }
};

}  // namespace

bool parse_json(const std::string& text, Json& out, std::string& error) {
    Parser p(text);
    if (!p.parse_value(out, error)) return false;
    p.skip();
    if (p.pos != text.size()) {
        error = "trailing characters after JSON value";
        return false;
    }
    return true;
}

std::string json_quote(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 2);
    out.push_back('"');
    for (char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                    out += buf;
                } else {
                    out.push_back(c);
                }
        }
    }
    out.push_back('"');
    return out;
}

std::string format_number(double value) {
    if (!std::isfinite(value)) return "null";
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%.15g", value);
    return std::string(buf);
}

}  // namespace cli
