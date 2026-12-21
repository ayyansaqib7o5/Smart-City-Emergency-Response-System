#pragma once
// Admin account and login session models.
// The password hash never leaves the backend: toPublicJson() omits it.
#include <cstdint>
#include <string>

#include "core/Errors.hpp"

namespace ercs {

class Admin {
public:
    Admin() = default;
    Admin(int id, std::string fullName, std::string username, std::string email, std::string passwordHash,
          std::int64_t createdAt, std::string createdBy)
        : id_(id), fullName_(std::move(fullName)), username_(std::move(username)), email_(std::move(email)),
          passwordHash_(std::move(passwordHash)), createdAt_(createdAt), createdBy_(std::move(createdBy)) {}

    int id() const noexcept { return id_; }
    const std::string& fullName() const noexcept { return fullName_; }
    const std::string& username() const noexcept { return username_; }
    const std::string& email() const noexcept { return email_; }
    const std::string& passwordHash() const noexcept { return passwordHash_; }
    bool isActive() const noexcept { return active_; }
    std::int64_t createdAt() const noexcept { return createdAt_; }
    std::int64_t lastLoginAt() const noexcept { return lastLoginAt_; }
    std::int64_t passwordChangedAt() const noexcept { return passwordChangedAt_; }
    const std::string& createdBy() const noexcept { return createdBy_; }

    void setFullName(std::string v) { fullName_ = std::move(v); }
    void setEmail(std::string v) { email_ = std::move(v); }
    void setActive(bool v) { active_ = v; }
    void setPasswordHash(std::string h, std::int64_t now) {
        passwordHash_ = std::move(h);
        passwordChangedAt_ = now;
    }
    void recordLogin(std::int64_t now) { lastLoginAt_ = now; }

    json toPublicJson() const {
        return {{"id", id_},           {"fullName", fullName_},       {"username", username_},
                {"email", email_},     {"active", active_},           {"createdAt", createdAt_},
                {"lastLoginAt", lastLoginAt_}, {"passwordChangedAt", passwordChangedAt_},
                {"createdBy", createdBy_}};
    }
    json toStorageJson() const {
        json j = toPublicJson();
        j["passwordHash"] = passwordHash_;
        return j;
    }
    static Admin fromJson(const json& j) {
        Admin a(j.at("id").get<int>(), j.at("fullName").get<std::string>(), j.at("username").get<std::string>(),
                j.value("email", ""), j.at("passwordHash").get<std::string>(), j.value("createdAt", (std::int64_t)0),
                j.value("createdBy", ""));
        a.active_ = j.value("active", true);
        a.lastLoginAt_ = j.value("lastLoginAt", (std::int64_t)0);
        a.passwordChangedAt_ = j.value("passwordChangedAt", a.createdAt_);
        if (a.id_ <= 0 || a.username_.empty() || a.passwordHash_.empty())
            throw std::runtime_error("invalid admin record");
        return a;
    }

private:
    int id_ = 0;
    std::string fullName_, username_, email_, passwordHash_;
    bool active_ = true;
    std::int64_t createdAt_ = 0, lastLoginAt_ = 0, passwordChangedAt_ = 0;
    std::string createdBy_;
};

// In-memory login session (not persisted: a server restart signs everyone out).
struct UserSession {
    std::string token;      // 256-bit random, sent only as an HttpOnly cookie
    std::string csrfToken;  // 256-bit random, sent in X-CSRF-Token header
    int adminId = 0;
    std::string username;
    std::int64_t createdAt = 0;
    std::int64_t lastSeenAt = 0;
    std::int64_t absoluteExpiry = 0;

    json toPublicJson(std::int64_t idleTimeout) const {
        return {{"createdAt", createdAt},
                {"lastSeenAt", lastSeenAt},
                {"idleExpiresAt", lastSeenAt + idleTimeout},
                {"absoluteExpiresAt", absoluteExpiry},
                {"idleTimeoutMinutes", idleTimeout / 60}};
    }
};

// One audit-log line (admin actions, newest kept on top of a dsa::Stack).
struct AuditEntry {
    int id = 0;
    std::int64_t timestamp = 0;
    std::string actor;       // admin username or "system"
    std::string action;      // e.g. "emergency.create"
    std::string entityType;  // emergency | vehicle | hospital | dispatch | admin | road | system
    int entityId = 0;
    std::string summary;     // human readable sentence

    json toJson() const {
        return {{"id", id},         {"timestamp", timestamp},   {"actor", actor}, {"action", action},
                {"entityType", entityType}, {"entityId", entityId}, {"summary", summary}};
    }
    static AuditEntry fromJson(const json& j) {
        AuditEntry e;
        e.id = j.at("id").get<int>();
        e.timestamp = j.at("timestamp").get<std::int64_t>();
        e.actor = j.value("actor", "system");
        e.action = j.value("action", "");
        e.entityType = j.value("entityType", "");
        e.entityId = j.value("entityId", 0);
        e.summary = j.value("summary", "");
        return e;
    }
};

}  // namespace ercs
