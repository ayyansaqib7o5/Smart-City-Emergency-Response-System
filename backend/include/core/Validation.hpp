#pragma once
// Input validation helpers and an InputReader that collects per-field errors
// from a JSON request body, so a form gets all of its messages at once.
#include <cstdint>
#include <optional>
#include <string>

#include "core/Errors.hpp"

namespace ercs {

std::string trim(const std::string& s);
std::string toLower(std::string s);
bool isValidEmail(const std::string& s);
bool isValidPhone(const std::string& s);
bool isValidPersonName(const std::string& s);
bool isValidUsername(const std::string& s);
// Returns an empty string when the password is acceptable, otherwise the reason.
std::string passwordProblem(const std::string& password);
bool containsControlChars(const std::string& s);

class InputReader {
public:
    explicit InputReader(const json& body) : body_(body.is_object() ? body : json::object()) {}

    bool has(const std::string& key) const { return body_.contains(key) && !body_[key].is_null(); }

    // Text field: trimmed, length-checked, control characters rejected.
    std::optional<std::string> text(const std::string& key, bool required, std::size_t minLen,
                                    std::size_t maxLen, const std::string& label);
    std::optional<std::int64_t> integer(const std::string& key, bool required, std::int64_t min,
                                        std::int64_t max, const std::string& label);
    std::optional<double> number(const std::string& key, bool required, double min, double max,
                                 const std::string& label);
    std::optional<bool> boolean(const std::string& key, bool required, const std::string& label);

    void addError(const std::string& key, const std::string& message) {
        if (!errors_.contains(key)) errors_[key] = message;
    }
    bool ok() const { return errors_.empty(); }
    void throwIfErrors() const {
        if (!errors_.empty()) throw ApiError::validation(errors_);
    }
    const json& raw() const { return body_; }

private:
    json body_;
    json errors_ = json::object();
};

}  // namespace ercs
