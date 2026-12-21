#include "api/ApiServer.hpp"

#include <iostream>

#include "ApiHelpers.hpp"
#include "core/Crypto.hpp"

namespace ercs {

using api::cookieValue;

// ------------------------------------------------------------------ Ctx
const std::string& ApiServer::Ctx::actor() const {
    static const std::string anonymous = "anonymous";
    return session ? session->username : anonymous;
}
int ApiServer::Ctx::actorId() const { return session ? session->adminId : 0; }
std::string ApiServer::Ctx::query(const char* key, const std::string& fallback) const {
    return req.has_param(key) ? req.get_param_value(key) : fallback;
}
int ApiServer::Ctx::idParam(const char* key) const {
    auto it = req.path_params.find(key);
    if (it == req.path_params.end()) throw ApiError::badRequest("Missing identifier.");
    std::int64_t v = api::toInt64(it->second, -1);
    if (v <= 0 || v > 1000000000) throw ApiError::notFound("Record '" + it->second + "'");
    return static_cast<int>(v);
}

// ------------------------------------------------------------------ server
ApiServer::ApiServer(ControlCenter& cc, Options options)
    : cc_(cc), options_(std::move(options)), server_(std::make_unique<httplib::Server>()) {
    installInfrastructure();
    registerAuthRoutes();
    registerAdminRoutes();
    registerEmergencyRoutes();
    registerVehicleRoutes();
    registerHospitalRoutes();
    registerDispatchRoutes();
    registerCityRoutes();
    registerReportRoutes();
    registerSystemRoutes();
}

ApiServer::~ApiServer() = default;

int ApiServer::bind() {
    if (options_.port == 0) boundPort_ = server_->bind_to_any_port(options_.host);
    else boundPort_ = server_->bind_to_port(options_.host, options_.port) ? options_.port : -1;
    return boundPort_;
}
void ApiServer::listen() { server_->listen_after_bind(); }
void ApiServer::stop() { server_->stop(); }
bool ApiServer::isRunning() const { return server_->is_running(); }

static void writeError(httplib::Response& res, int status, const std::string& code, const std::string& message,
                       const json& fields = json::object()) {
    res.status = status;
    json body{{"error", {{"code", code}, {"message", message}}}};
    if (!fields.empty()) body["error"]["fields"] = fields;
    res.set_content(body.dump(), "application/json; charset=utf-8");
}

void ApiServer::installInfrastructure() {
    auto& svr = *server_;
    svr.set_payload_max_length(1024 * 1024);  // 1 MiB request bodies
    svr.set_read_timeout(10, 0);
    svr.set_write_timeout(10, 0);
    svr.set_keep_alive_max_count(50);

    if (!options_.frontendDir.empty()) {
        svr.set_mount_point("/", options_.frontendDir);
        svr.set_file_extension_and_mimetype_mapping("js", "text/javascript; charset=utf-8");
        svr.set_file_extension_and_mimetype_mapping("css", "text/css; charset=utf-8");
        svr.set_file_extension_and_mimetype_mapping("svg", "image/svg+xml");
    }

    // Security headers on every response (API and static files).
    svr.set_post_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_header("X-Frame-Options", "DENY");
        res.set_header("Referrer-Policy", "no-referrer");
        res.set_header("Cross-Origin-Opener-Policy", "same-origin");
        res.set_header("Content-Security-Policy",
                       "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; "
                       "img-src 'self' data:; connect-src 'self'; font-src 'self' data:; object-src 'none'; "
                       "frame-ancestors 'none'; base-uri 'self'; form-action 'self'");
        if (req.path.rfind("/api/", 0) == 0) res.set_header("Cache-Control", "no-store");
        else res.set_header("Cache-Control", "no-cache");
    });

    svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        if (req.path.rfind("/api/", 0) == 0) {
            if (res.body.empty())
                writeError(res, res.status == 405 ? 405 : 404, "NOT_FOUND", "The requested API endpoint does not exist.");
        } else if (res.status == 404) {
            res.set_content("<!DOCTYPE html><title>Not found</title><p>Page not found. <a href=\"/\">Open the console</a>.</p>",
                            "text/html; charset=utf-8");
        }
    });

    svr.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr) {
        writeError(res, 500, "INTERNAL_ERROR", "An unexpected server error occurred.");
    });

    if (options_.logRequests) {
        svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
            if (req.path.rfind("/api/", 0) != 0) return;
            std::cout << "  " << req.method << " " << req.path << " -> " << res.status << std::endl;
        });
    }
}

void ApiServer::route(const char* method, const std::string& pattern, Access access, Handler handler) {
    const std::string m = method;
    auto wrapped = [this, m, access, handler](const httplib::Request& req, httplib::Response& res) {
        try {
            const bool mutating = m != "GET";
            if (mutating) {
                // Cross-site request protection (in addition to SameSite=Strict
                // cookies and the CSRF token): reject foreign origins.
                std::string origin = req.get_header_value("Origin");
                std::string host = req.get_header_value("Host");
                if (!origin.empty() && origin != "http://" + host)
                    throw ApiError::forbidden("Cross-origin requests are not allowed.");
                std::string site = req.get_header_value("Sec-Fetch-Site");
                if (!site.empty() && site != "same-origin" && site != "none")
                    throw ApiError::forbidden("Cross-site requests are not allowed.");
            }

            std::lock_guard<std::mutex> lock(cc_.mutex());
            Ctx ctx{req, res};
            if (access == Access::Authenticated) {
                ctx.session = cc_.auth().validate(cookieValue(req, kSessionCookie), time::now());
                if (!ctx.session) {
                    res.set_header("Set-Cookie", std::string(kSessionCookie) +
                                                     "=; HttpOnly; SameSite=Strict; Path=/; Max-Age=0");
                    throw ApiError::unauthorized("Your session has expired. Please sign in again.");
                }
                if (mutating &&
                    !crypto::constantTimeEquals(req.get_header_value("X-CSRF-Token"), ctx.session->csrfToken))
                    throw ApiError(403, "CSRF_FAILED", "Security token missing or invalid. Reload the page and try again.");
            }
            if (mutating && !req.body.empty()) {
                if (req.get_header_value("Content-Type").find("application/json") == std::string::npos)
                    throw ApiError(415, "UNSUPPORTED_MEDIA_TYPE", "Requests must be sent as JSON.");
                try {
                    ctx.body = json::parse(req.body);
                } catch (const json::parse_error&) {
                    throw ApiError(400, "INVALID_JSON", "The request body is not valid JSON.");
                }
                if (!ctx.body.is_object()) throw ApiError(400, "INVALID_JSON", "The request body must be a JSON object.");
            }
            json out = handler(ctx);
            res.status = ctx.status;
            res.set_content(out.dump(), "application/json; charset=utf-8");
        } catch (const ApiError& e) {
            writeError(res, e.status(), e.code(), e.what(), e.fields());
        } catch (const json::exception&) {
            writeError(res, 400, "BAD_REQUEST", "The request contained a value of the wrong type.");
        } catch (const std::exception& e) {
            std::cerr << "  [error] " << m << " " << req.path << ": " << e.what() << std::endl;
            writeError(res, 500, "INTERNAL_ERROR", "An unexpected server error occurred.");
        }
    };
    if (m == "GET") server_->Get(pattern, wrapped);
    else if (m == "POST") server_->Post(pattern, wrapped);
    else if (m == "PUT") server_->Put(pattern, wrapped);
    else if (m == "DELETE") server_->Delete(pattern, wrapped);
}

// ------------------------------------------------------------------ auth
static std::string sessionCookie(const std::string& token) {
    return std::string(ApiServer::kSessionCookie) + "=" + token + "; HttpOnly; SameSite=Strict; Path=/; Max-Age=" +
           std::to_string(AuthManager::kAbsoluteTimeout);
}

void ApiServer::registerAuthRoutes() {
    route("GET", "/api/auth/status", Access::Public, [this](Ctx&) {
        return json{{"setupRequired", cc_.auth().setupRequired()},
                    {"application", "Smart City Emergency Response System"},
                    {"version", ERCS_VERSION}};
    });

    route("POST", "/api/auth/setup", Access::Public, [this](Ctx& c) {
        if (!cc_.auth().setupRequired())
            throw ApiError::forbidden("Initial setup has already been completed. Ask an administrator for an account.");
        const Admin& a = cc_.auth().createAdmin(c.body, "initial-setup", time::now());
        cc_.audit(a.username(), "admin.setup", "admin", a.id(), "Initial administrator account created: " + a.username());
        cc_.persist({&cc_.auth()});
        c.status = 201;
        return json{{"admin", a.toPublicJson()}, {"message", "Administrator created. You can now sign in."}};
    });

    route("POST", "/api/auth/login", Access::Public, [this](Ctx& c) {
        if (cc_.auth().setupRequired()) throw ApiError(409, "SETUP_REQUIRED", "Create the first administrator account first.");
        std::string identifier = c.body.value("identifier", c.body.value("username", ""));
        std::string password = c.body.value("password", "");
        UserSession s;
        try {
            s = cc_.auth().login(identifier, password, time::now());
        } catch (const ApiError& e) {
            if (e.status() == 401 || e.status() == 429)
                cc_.audit(trim(identifier).substr(0, 40), "auth.login_failed", "admin", 0, "Failed sign-in attempt.");
            cc_.persist({});
            throw;
        }
        const Admin& a = cc_.auth().getById(s.adminId);
        cc_.audit(a.username(), "auth.login", "admin", a.id(), a.fullName() + " signed in.");
        cc_.persist({&cc_.auth()});
        c.res.set_header("Set-Cookie", sessionCookie(s.token));
        return json{{"admin", a.toPublicJson()}, {"csrfToken", s.csrfToken},
                    {"session", s.toPublicJson(AuthManager::kIdleTimeout)}};
    });

    route("POST", "/api/auth/logout", Access::Public, [this](Ctx& c) {
        std::string token = cookieValue(c.req, kSessionCookie);
        if (const UserSession* s = cc_.auth().validate(token, time::now())) {
            cc_.audit(s->username, "auth.logout", "admin", s->adminId, s->username + " signed out.");
            cc_.persist({});
        }
        cc_.auth().logout(token);
        c.res.set_header("Set-Cookie", std::string(kSessionCookie) + "=; HttpOnly; SameSite=Strict; Path=/; Max-Age=0");
        return json{{"message", "Signed out."}};
    });

    route("GET", "/api/auth/me", Access::Authenticated, [this](Ctx& c) {
        const Admin& a = cc_.auth().getById(c.session->adminId);
        return json{{"admin", a.toPublicJson()}, {"csrfToken", c.session->csrfToken},
                    {"session", c.session->toPublicJson(AuthManager::kIdleTimeout)}};
    });

    route("POST", "/api/auth/change-password", Access::Authenticated, [this](Ctx& c) {
        cc_.auth().changePassword(c.actorId(), c.body.value("currentPassword", ""), c.body.value("newPassword", ""),
                                  c.body.value("confirmPassword", ""), c.session->token, time::now());
        cc_.audit(c.actor(), "auth.change_password", "admin", c.actorId(), c.actor() + " changed their password.");
        cc_.persist({&cc_.auth()});
        return json{{"message", "Password changed. Other sessions were signed out."}};
    });
}

// ------------------------------------------------------------------ admins
void ApiServer::registerAdminRoutes() {
    auto adminJson = [this](const Admin& a) {
        json j = a.toPublicJson();
        j["activeSessions"] = cc_.auth().sessionCountFor(a.id());
        return j;
    };

    route("GET", "/api/admins", Access::Authenticated, [this, adminJson](Ctx&) {
        json items = json::array();
        for (const auto& a : cc_.auth().list()) items.push_back(adminJson(a));
        return json{{"items", items}, {"activeCount", cc_.auth().activeAdminCount()}};
    });

    route("GET", "/api/admins/:id", Access::Authenticated, [this, adminJson](Ctx& c) {
        const Admin& a = cc_.auth().getById(c.idParam());
        json actions = json::array();
        for (const auto& e : cc_.audits().recent(500))
            if (e.actor == a.username() && actions.size() < 15) actions.push_back(e.toJson());
        return json{{"admin", adminJson(a)}, {"recentActions", actions}};
    });

    route("POST", "/api/admins", Access::Authenticated, [this, adminJson](Ctx& c) {
        const Admin& a = cc_.auth().createAdmin(c.body, c.actor(), time::now());
        cc_.audit(c.actor(), "admin.create", "admin", a.id(), "Created administrator " + a.username() + ".");
        cc_.persist({&cc_.auth()});
        c.status = 201;
        return json{{"admin", adminJson(a)}};
    });

    route("PUT", "/api/admins/:id", Access::Authenticated, [this, adminJson](Ctx& c) {
        int id = c.idParam();
        bool wasActive = cc_.auth().getById(id).isActive();
        const Admin& a = cc_.auth().updateAdmin(id, c.body, c.actorId());
        std::string what = wasActive != a.isActive() ? (a.isActive() ? "Activated" : "Deactivated") : "Updated";
        cc_.audit(c.actor(), "admin.update", "admin", id, what + " administrator " + a.username() + ".");
        cc_.persist({&cc_.auth()});
        return json{{"admin", adminJson(a)}};
    });

    route("DELETE", "/api/admins/:id", Access::Authenticated, [this](Ctx& c) {
        Admin removed = cc_.auth().deleteAdmin(c.idParam(), c.actorId());
        cc_.audit(c.actor(), "admin.delete", "admin", removed.id(), "Removed administrator " + removed.username() + ".");
        cc_.persist({&cc_.auth()});
        return json{{"message", "Administrator " + removed.username() + " removed."}};
    });
}

// ------------------------------------------------------------------ system
void ApiServer::registerSystemRoutes() {
    route("GET", "/api/system/info", Access::Authenticated, [this](Ctx&) {
        return json{{"application", "Smart City Emergency Response System"},
                    {"version", ERCS_VERSION},
                    {"course", "Data Structures Lab"},
                    {"startedAt", cc_.startedAt()},
                    {"serverTime", time::now()},
                    {"team", {"Muhammad Ayyan (Team Lead)", "Hafiz Muhammad Taha Anwar", "Mahnoor Usman", "Mahnoor Ansar"}},
                    {"instructor", "Shareef Hussain"},
                    {"disclaimer", "Academic simulation. Not connected to any real emergency service, GPS or hospital system."}};
    });

    route("GET", "/api/settings", Access::Authenticated, [this](Ctx& c) {
        json files = json::array();
        std::uintmax_t totalBytes = 0;
        for (const auto& f : cc_.files().listDataFiles()) {
            files.push_back({{"name", f.name}, {"bytes", f.bytes}, {"modified", f.modified}});
            totalBytes += f.bytes;
        }
        const Admin& a = cc_.auth().getById(c.actorId());
        return json{{"simulation", cc_.settings().toJson()},
                    {"profile", a.toPublicJson()},
                    {"session", c.session->toPublicJson(AuthManager::kIdleTimeout)},
                    {"storage", {{"dataDirectory", cc_.files().dataDir()}, {"files", files}, {"totalBytes", totalBytes}}},
                    {"security",
                     {{"passwordHashing", "PBKDF2-HMAC-SHA256 (Windows CNG), random 16-byte salt"},
                      {"iterations", cc_.config().hashIterations},
                      {"sessionIdleMinutes", AuthManager::kIdleTimeout / 60},
                      {"sessionMaxHours", AuthManager::kAbsoluteTimeout / 3600}}}};
    });

    route("PUT", "/api/settings/simulation", Access::Authenticated, [this](Ctx& c) {
        cc_.settings().update(c.body);
        cc_.audit(c.actor(), "settings.update", "system", 0, "Updated simulated vehicle speeds.");
        cc_.persist({&cc_.settings()});
        return cc_.settings().toJson();
    });

    route("GET", "/api/audit", Access::Authenticated, [this](Ctx& c) {
        std::int64_t limit = api::toInt64(c.query("limit", "50"), 50);
        if (limit < 1) limit = 1;
        if (limit > 500) limit = 500;
        json items = json::array();
        for (const auto& e : cc_.audits().recent(static_cast<std::size_t>(limit))) items.push_back(e.toJson());
        return json{{"items", items}, {"total", cc_.audits().size()}};
    });

    route("GET", "/api/undo", Access::Authenticated, [this](Ctx&) {
        json items = json::array();
        for (const auto& a : cc_.undo().list(10)) items.push_back(a.toPublicJson());
        return json{{"items", items}, {"size", cc_.undo().size()}};
    });

    route("POST", "/api/undo", Access::Authenticated, [this](Ctx& c) { return cc_.undoLast(c.actor()); });
}

}  // namespace ercs
