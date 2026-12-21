#pragma once
// =============================================================================
//  AuthManager - administrator accounts, login, sessions
//
//  * Admin accounts are stored in a dsa::HashTable keyed by lower-case
//    username (O(1) average lookup at login).
//  * Active sessions are stored in a second dsa::HashTable keyed by the
//    random session token.
//  * Passwords: PBKDF2-HMAC-SHA256 via Windows CNG, random salt per user.
//  * Brute-force protection: 5 failed logins lock the username for 2 minutes.
//  * Sessions expire after 30 minutes idle or 12 hours absolute.
// =============================================================================
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "dsa/HashTable.hpp"
#include "models/Admin.hpp"
#include "services/Persistable.hpp"

namespace ercs {

class AuthManager : public Persistable {
public:
    static constexpr std::int64_t kIdleTimeout = 30 * 60;
    static constexpr std::int64_t kAbsoluteTimeout = 12 * 60 * 60;
    static constexpr int kMaxFailures = 5;
    static constexpr std::int64_t kLockoutSeconds = 120;

    explicit AuthManager(std::uint32_t hashIterations);

    bool setupRequired() const { return admins_.isEmpty(); }

    // Validates input (fullName, username, email, password, confirmPassword).
    const Admin& createAdmin(const json& body, const std::string& createdBy, std::int64_t now);

    // identifier = username or email. Throws 401 / 429 on failure.
    UserSession login(const std::string& identifier, const std::string& password, std::int64_t now);
    void logout(const std::string& token);
    // Returns the live session (refreshing its idle timer) or nullptr.
    const UserSession* validate(const std::string& token, std::int64_t now);

    const Admin* findById(int id) const;
    const Admin& getById(int id) const;
    std::vector<Admin> list() const;  // sorted by id (merge sort)
    int activeAdminCount() const;

    const Admin& updateAdmin(int id, const json& body, int actorId);
    Admin deleteAdmin(int id, int actorId);
    void changePassword(int adminId, const std::string& current, const std::string& next,
                        const std::string& confirm, const std::string& keepToken, std::int64_t now);
    void revokeSessions(int adminId, const std::string& exceptToken = "");
    std::size_t sessionCount() const { return sessions_.size(); }
    std::size_t sessionCountFor(int adminId) const;

    const dsa::HashTable<std::string, Admin>& adminTable() const { return admins_; }

    std::vector<std::string> storageNames() const override { return {"admins"}; }
    json serialize(const std::string&) const override;
    void deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) override;

private:
    Admin* findMutableById(int id);
    const Admin* findByIdentifier(const std::string& identifier) const;
    void purgeExpired(std::int64_t now);

    struct FailureInfo {
        int count = 0;
        std::int64_t lockedUntil = 0;
    };

    dsa::HashTable<std::string, Admin> admins_;          // key: lower-case username
    dsa::HashTable<std::string, UserSession> sessions_;  // key: session token
    dsa::HashTable<std::string, FailureInfo> failures_;  // key: lower-case identifier
    int nextId_ = 1;
    std::uint32_t iterations_;
    std::string dummyHash_;  // equalises timing for unknown usernames
};

}  // namespace ercs
