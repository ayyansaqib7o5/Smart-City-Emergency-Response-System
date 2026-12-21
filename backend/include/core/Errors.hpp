#pragma once
// Application error type. Thrown by managers and translated by the API layer
// into a consistent JSON error response:
//   { "error": { "code": "VALIDATION_ERROR", "message": "...", "fields": {...} } }
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

namespace ercs {

using json = nlohmann::json;

class ApiError : public std::runtime_error {
public:
    ApiError(int httpStatus, std::string code, const std::string& message, json fields = json::object())
        : std::runtime_error(message), status_(httpStatus), code_(std::move(code)), fields_(std::move(fields)) {}

    int status() const noexcept { return status_; }
    const std::string& code() const noexcept { return code_; }
    const json& fields() const noexcept { return fields_; }

    static ApiError badRequest(const std::string& msg, json fields = json::object()) {
        return ApiError(400, "BAD_REQUEST", msg, std::move(fields));
    }
    static ApiError validation(json fields, const std::string& msg = "Please correct the highlighted fields.") {
        return ApiError(422, "VALIDATION_ERROR", msg, std::move(fields));
    }
    static ApiError notFound(const std::string& what) {
        return ApiError(404, "NOT_FOUND", what + " was not found.");
    }
    static ApiError conflict(const std::string& msg) { return ApiError(409, "CONFLICT", msg); }
    static ApiError unauthorized(const std::string& msg = "Please sign in to continue.") {
        return ApiError(401, "UNAUTHORIZED", msg);
    }
    static ApiError forbidden(const std::string& msg) { return ApiError(403, "FORBIDDEN", msg); }
    static ApiError storage(const std::string& msg) { return ApiError(500, "STORAGE_ERROR", msg); }

private:
    int status_;
    std::string code_;
    json fields_;
};

}  // namespace ercs
