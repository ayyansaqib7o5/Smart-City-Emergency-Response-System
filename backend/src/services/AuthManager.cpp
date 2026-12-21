#include "services/AuthManager.hpp"

#include "core/Crypto.hpp"
#include "core/Validation.hpp"
#include "dsa/Sorting.hpp"

namespace ercs {

AuthManager::AuthManager(std::uint32_t hashIterations) : iterations_(hashIterations) {
    dummyHash_ = crypto::hashPassword(crypto::randomToken(16), iterations_);
}

const Admin& AuthManager::createAdmin(const json& body, const std::string& createdBy, std::int64_t now) {
    InputReader in(body);
    auto fullName = in.text("fullName", true, 2, 80, "Full name");
    auto username = in.text("username", true, 3, 32, "Username");
    auto email = in.text("email", true, 5, 120, "Email");
    std::string password = body.value("password", "");
    std::string confirm = body.value("confirmPassword", "");

    if (fullName && !isValidPersonName(*fullName))
        in.addError("fullName", "Full name may contain letters, spaces, dots, apostrophes and hyphens only.");
    if (username && !isValidUsername(*username))
        in.addError("username", "Username: 3-32 characters, letters, digits, '.', '_' or '-', starting with a letter or digit.");
    if (email && !isValidEmail(*email)) in.addError("email", "Enter a valid email address.");
    std::string problem = passwordProblem(password);
    if (!problem.empty()) in.addError("password", problem);
    if (password != confirm) in.addError("confirmPassword", "Passwords do not match.");

    if (username && admins_.contains(toLower(*username))) in.addError("username", "This username is already taken.");
    if (email) {
        std::string e = toLower(*email);
        bool dup = false;
        admins_.forEach([&](const std::string&, const Admin& a) { dup |= toLower(a.email()) == e; });
        if (dup) in.addError("email", "An administrator with this email already exists.");
    }
    in.throwIfErrors();

    Admin admin(nextId_++, *fullName, *username, *email, crypto::hashPassword(password, iterations_), now, createdBy);
    std::string key = toLower(*username);
    admins_.insert(key, admin);
    return *admins_.search(key);
}

const Admin* AuthManager::findByIdentifier(const std::string& identifier) const {
    std::string key = toLower(trim(identifier));
    if (const Admin* a = admins_.search(key)) return a;  // O(1) hash lookup by username
    const Admin* found = nullptr;
    admins_.forEach([&](const std::string&, const Admin& a) {
        if (!found && toLower(a.email()) == key) found = &a;
    });
    return found;
}

UserSession AuthManager::login(const std::string& identifier, const std::string& password, std::int64_t now) {
    std::string key = toLower(trim(identifier));
    if (key.empty() || password.empty()) {
        json errors = json::object();
        if (key.empty()) errors["identifier"] = "Enter your username or email.";
        if (password.empty()) errors["password"] = "Enter your password.";
        throw ApiError::validation(errors);
    }
    FailureInfo* fail = failures_.search(key);
    if (fail && fail->lockedUntil > now) {
        throw ApiError(429, "LOCKED", "Too many failed attempts. Try again in " +
                                          std::to_string((fail->lockedUntil - now + 59) / 60) + " minute(s).");
    }

    const Admin* admin = findByIdentifier(key);
    // Always run one PBKDF2 verification so response time does not reveal
    // whether the username exists.
    bool ok = crypto::verifyPassword(password, admin ? admin->passwordHash() : dummyHash_) && admin;
    if (!ok) {
        if (!fail) {
            failures_.insert(key, FailureInfo{});
            fail = failures_.search(key);
        }
        if (++fail->count >= kMaxFailures) {
            fail->lockedUntil = now + kLockoutSeconds;
            fail->count = 0;
        }
        throw ApiError::unauthorized("Invalid username or password.");
    }
    if (!admin->isActive()) throw ApiError::forbidden("This administrator account has been deactivated.");
    failures_.remove(key);
    purgeExpired(now);

    UserSession s;
    s.token = crypto::randomToken(32);
    s.csrfToken = crypto::randomToken(32);
    s.adminId = admin->id();
    s.username = admin->username();
    s.createdAt = now;
    s.lastSeenAt = now;
    s.absoluteExpiry = now + kAbsoluteTimeout;
    sessions_.insert(s.token, s);
    if (Admin* m = findMutableById(admin->id())) m->recordLogin(now);
    return s;
}

void AuthManager::logout(const std::string& token) {
    if (!token.empty()) sessions_.remove(token);
}

const UserSession* AuthManager::validate(const std::string& token, std::int64_t now) {
    if (token.size() != 64) return nullptr;
    UserSession* s = sessions_.search(token);
    if (!s) return nullptr;
    const Admin* admin = findById(s->adminId);
    if (now - s->lastSeenAt > kIdleTimeout || now > s->absoluteExpiry || !admin || !admin->isActive()) {
        sessions_.remove(token);
        return nullptr;
    }
    s->lastSeenAt = now;
    return s;
}

void AuthManager::purgeExpired(std::int64_t now) {
    std::vector<std::string> dead;
    sessions_.forEach([&](const std::string& t, const UserSession& s) {
        if (now - s.lastSeenAt > kIdleTimeout || now > s.absoluteExpiry) dead.push_back(t);
    });
    for (const auto& t : dead) sessions_.remove(t);
}

Admin* AuthManager::findMutableById(int id) {
    Admin* found = nullptr;
    admins_.forEachMutable([&](const std::string&, Admin& a) {
        if (a.id() == id) found = &a;
    });
    return found;
}

const Admin* AuthManager::findById(int id) const { return const_cast<AuthManager*>(this)->findMutableById(id); }

const Admin& AuthManager::getById(int id) const {
    const Admin* a = findById(id);
    if (!a) throw ApiError::notFound("Administrator #" + std::to_string(id));
    return *a;
}

std::vector<Admin> AuthManager::list() const {
    std::vector<Admin> all = admins_.values();
    dsa::SortStats stats;
    dsa::mergeSort(all, [](const Admin& a, const Admin& b) { return a.id() < b.id(); }, stats);
    return all;
}

int AuthManager::activeAdminCount() const {
    int n = 0;
    admins_.forEach([&](const std::string&, const Admin& a) { n += a.isActive() ? 1 : 0; });
    return n;
}

const Admin& AuthManager::updateAdmin(int id, const json& body, int actorId) {
    Admin* admin = findMutableById(id);
    if (!admin) throw ApiError::notFound("Administrator #" + std::to_string(id));
    InputReader in(body);
    auto fullName = in.text("fullName", false, 2, 80, "Full name");
    auto email = in.text("email", false, 5, 120, "Email");
    auto active = in.boolean("active", false, "Active");
    if (fullName && !isValidPersonName(*fullName)) in.addError("fullName", "Enter a valid full name.");
    if (email) {
        if (!isValidEmail(*email)) in.addError("email", "Enter a valid email address.");
        std::string e = toLower(*email);
        bool dup = false;
        admins_.forEach([&](const std::string&, const Admin& a) { dup |= a.id() != id && toLower(a.email()) == e; });
        if (dup) in.addError("email", "An administrator with this email already exists.");
    }
    in.throwIfErrors();
    if (active && !*active && admin->isActive()) {
        if (id == actorId) throw ApiError::conflict("You cannot deactivate your own account.");
        if (activeAdminCount() <= 1) throw ApiError::conflict("At least one active administrator must remain.");
    }
    if (fullName) admin->setFullName(*fullName);
    if (email) admin->setEmail(*email);
    if (active) {
        admin->setActive(*active);
        if (!*active) revokeSessions(id);
    }
    return *admin;
}

Admin AuthManager::deleteAdmin(int id, int actorId) {
    const Admin* admin = findById(id);
    if (!admin) throw ApiError::notFound("Administrator #" + std::to_string(id));
    if (id == actorId) throw ApiError::conflict("You cannot delete your own account while signed in.");
    if (admin->isActive() && activeAdminCount() <= 1)
        throw ApiError::conflict("The only active administrator cannot be removed.");
    Admin copy = *admin;
    revokeSessions(id);
    admins_.remove(toLower(copy.username()));
    return copy;
}

void AuthManager::changePassword(int adminId, const std::string& current, const std::string& next,
                                 const std::string& confirm, const std::string& keepToken, std::int64_t now) {
    Admin* admin = findMutableById(adminId);
    if (!admin) throw ApiError::notFound("Administrator");
    json errors = json::object();
    if (!crypto::verifyPassword(current, admin->passwordHash()))
        errors["currentPassword"] = "Current password is incorrect.";
    std::string problem = passwordProblem(next);
    if (!problem.empty()) errors["newPassword"] = problem;
    else if (next == current) errors["newPassword"] = "New password must differ from the current password.";
    if (next != confirm) errors["confirmPassword"] = "Passwords do not match.";
    if (!errors.empty()) throw ApiError::validation(errors);
    admin->setPasswordHash(crypto::hashPassword(next, iterations_), now);
    revokeSessions(adminId, keepToken);  // sign out other devices
}

void AuthManager::revokeSessions(int adminId, const std::string& exceptToken) {
    std::vector<std::string> dead;
    sessions_.forEach([&](const std::string& t, const UserSession& s) {
        if (s.adminId == adminId && t != exceptToken) dead.push_back(t);
    });
    for (const auto& t : dead) sessions_.remove(t);
}

std::size_t AuthManager::sessionCountFor(int adminId) const {
    std::size_t n = 0;
    sessions_.forEach([&](const std::string&, const UserSession& s) { n += s.adminId == adminId ? 1 : 0; });
    return n;
}

json AuthManager::serialize(const std::string&) const {
    json records = json::array();
    for (const auto& a : list()) records.push_back(a.toStorageJson());
    return makeEnvelope(nextId_, records);
}

void AuthManager::deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) {
    admins_.clear();
    nextId_ = data.value("nextId", 1);
    if (!data.contains("records") || !data["records"].is_array()) return;
    for (const auto& r : data["records"]) {
        try {
            Admin a = Admin::fromJson(r);
            if (a.id() >= nextId_) nextId_ = a.id() + 1;
            if (!admins_.insert(toLower(a.username()), a))
                warnings.push_back("Duplicate admin username skipped: " + a.username());
        } catch (const std::exception&) {
            warnings.push_back("Skipped a malformed administrator record.");
        }
    }
}

}  // namespace ercs
