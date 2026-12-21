#include "core/Validation.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace ercs {

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool containsControlChars(const std::string& s) {
    for (unsigned char c : s)
        if (c < 0x20 && c != '\n' && c != '\t' && c != '\r') return true;
    return false;
}

bool isValidEmail(const std::string& s) {
    if (s.size() < 5 || s.size() > 120) return false;
    auto at = s.find('@');
    if (at == std::string::npos || at == 0 || s.find('@', at + 1) != std::string::npos) return false;
    std::string domain = s.substr(at + 1);
    auto dot = domain.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 2 > domain.size()) return false;
    for (unsigned char c : s)
        if (std::isspace(c) || c < 0x21) return false;
    return true;
}

bool isValidPhone(const std::string& s) {
    if (s.size() < 7 || s.size() > 20) return false;
    int digits = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        unsigned char c = s[i];
        if (std::isdigit(c)) ++digits;
        else if (c == '+' && i == 0) continue;
        else if (c == '-' || c == ' ' || c == '(' || c == ')') continue;
        else return false;
    }
    return digits >= 7 && digits <= 15;
}

bool isValidPersonName(const std::string& s) {
    if (s.size() < 2 || s.size() > 80) return false;
    bool hasLetter = false;
    for (unsigned char c : s) {
        if (std::isalpha(c) || c >= 0x80) hasLetter = true;  // allow UTF-8 letters
        else if (c == ' ' || c == '.' || c == '\'' || c == '-') continue;
        else return false;
    }
    return hasLetter;
}

bool isValidUsername(const std::string& s) {
    if (s.size() < 3 || s.size() > 32) return false;
    for (unsigned char c : s)
        if (!(std::isalnum(c) || c == '_' || c == '.' || c == '-')) return false;
    return std::isalnum(static_cast<unsigned char>(s.front())) != 0;
}

std::string passwordProblem(const std::string& p) {
    if (p.size() < 8) return "Password must be at least 8 characters.";
    if (p.size() > 128) return "Password must be at most 128 characters.";
    bool upper = false, lower = false, digit = false;
    for (unsigned char c : p) {
        upper |= std::isupper(c) != 0;
        lower |= std::islower(c) != 0;
        digit |= std::isdigit(c) != 0;
    }
    if (!upper || !lower || !digit)
        return "Password must contain upper-case and lower-case letters and a number.";
    return "";
}

std::optional<std::string> InputReader::text(const std::string& key, bool required, std::size_t minLen,
                                             std::size_t maxLen, const std::string& label) {
    if (!has(key)) {
        if (required) addError(key, label + " is required.");
        return std::nullopt;
    }
    if (!body_[key].is_string()) {
        addError(key, label + " must be text.");
        return std::nullopt;
    }
    std::string v = trim(body_[key].get<std::string>());
    if (v.empty() && required) {
        addError(key, label + " is required.");
        return std::nullopt;
    }
    if (containsControlChars(v)) {
        addError(key, label + " contains invalid characters.");
        return std::nullopt;
    }
    if (!v.empty() && v.size() < minLen) {
        addError(key, label + " must be at least " + std::to_string(minLen) + " characters.");
        return std::nullopt;
    }
    if (v.size() > maxLen) {
        addError(key, label + " must be at most " + std::to_string(maxLen) + " characters.");
        return std::nullopt;
    }
    return v;
}

std::optional<std::int64_t> InputReader::integer(const std::string& key, bool required, std::int64_t min,
                                                 std::int64_t max, const std::string& label) {
    if (!has(key)) {
        if (required) addError(key, label + " is required.");
        return std::nullopt;
    }
    const json& v = body_[key];
    std::int64_t value;
    if (v.is_number_integer()) value = v.get<std::int64_t>();
    else if (v.is_number_float() && std::floor(v.get<double>()) == v.get<double>())
        value = static_cast<std::int64_t>(v.get<double>());
    else if (v.is_string()) {
        try {
            std::size_t pos = 0;
            std::string s = trim(v.get<std::string>());
            value = std::stoll(s, &pos);
            if (pos != s.size()) throw std::invalid_argument("trailing");
        } catch (...) {
            addError(key, label + " must be a whole number.");
            return std::nullopt;
        }
    } else {
        addError(key, label + " must be a whole number.");
        return std::nullopt;
    }
    if (value < min || value > max) {
        addError(key, label + " must be between " + std::to_string(min) + " and " + std::to_string(max) + ".");
        return std::nullopt;
    }
    return value;
}

std::optional<double> InputReader::number(const std::string& key, bool required, double min, double max,
                                          const std::string& label) {
    if (!has(key)) {
        if (required) addError(key, label + " is required.");
        return std::nullopt;
    }
    const json& v = body_[key];
    double value;
    if (v.is_number()) value = v.get<double>();
    else if (v.is_string()) {
        try {
            value = std::stod(v.get<std::string>());
        } catch (...) {
            addError(key, label + " must be a number.");
            return std::nullopt;
        }
    } else {
        addError(key, label + " must be a number.");
        return std::nullopt;
    }
    if (!std::isfinite(value) || value < min || value > max) {
        addError(key, label + " is out of range.");
        return std::nullopt;
    }
    return value;
}

std::optional<bool> InputReader::boolean(const std::string& key, bool required, const std::string& label) {
    if (!has(key)) {
        if (required) addError(key, label + " is required.");
        return std::nullopt;
    }
    if (!body_[key].is_boolean()) {
        addError(key, label + " must be true or false.");
        return std::nullopt;
    }
    return body_[key].get<bool>();
}

}  // namespace ercs
