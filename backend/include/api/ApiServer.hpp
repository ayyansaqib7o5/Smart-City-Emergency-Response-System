#pragma once
// =============================================================================
//  ApiServer - HTTP layer (cpp-httplib)
//
//  * Serves the frontend (static files) and the REST API under /api.
//  * Every API route goes through route(), which centrally handles:
//      - the global ControlCenter mutex (thread safety)
//      - session authentication (HttpOnly cookie) for protected routes
//      - CSRF protection (X-CSRF-Token header + Origin / Fetch-Metadata check)
//      - JSON body parsing and Content-Type enforcement
//      - consistent JSON errors: {"error":{"code","message","fields"}}
//  * Internal errors never leak details to the browser.
// =============================================================================
#include <functional>
#include <memory>
#include <string>

#include "services/ControlCenter.hpp"

namespace httplib {
class Server;
struct Request;
struct Response;
}  // namespace httplib

namespace ercs {

class ApiServer {
public:
    struct Options {
        std::string host = "127.0.0.1";
        int port = 8080;
        std::string frontendDir;
        bool logRequests = true;
    };

    enum class Access { Public, Authenticated };

    struct Ctx {
        const httplib::Request& req;
        httplib::Response& res;
        const UserSession* session = nullptr;
        json body = json::object();
        int status = 200;

        const std::string& actor() const;
        int actorId() const;
        std::string query(const char* key, const std::string& fallback = "") const;
        int idParam(const char* key = "id") const;
    };
    using Handler = std::function<json(Ctx&)>;

    ApiServer(ControlCenter& cc, Options options);
    ~ApiServer();

    // Binds to the configured host/port; returns the bound port or -1.
    // Port 0 binds to any free port (used by the HTTP tests).
    int bind();
    void listen();  // blocks until stop()
    void stop();
    bool isRunning() const;

    static constexpr const char* kSessionCookie = "ercs_session";

private:
    void route(const char* method, const std::string& pattern, Access access, Handler handler);
    void installInfrastructure();
    void registerAuthRoutes();
    void registerAdminRoutes();
    void registerEmergencyRoutes();
    void registerVehicleRoutes();
    void registerHospitalRoutes();
    void registerDispatchRoutes();
    void registerCityRoutes();
    void registerReportRoutes();
    void registerSystemRoutes();

    ControlCenter& cc_;
    Options options_;
    std::unique_ptr<httplib::Server> server_;
    int boundPort_ = -1;
};

}  // namespace ercs
