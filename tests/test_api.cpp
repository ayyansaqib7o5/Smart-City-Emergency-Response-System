// HTTP-level tests: the real ApiServer on a free local port, exercised with
// an httplib client (authentication, authorization, CSRF, JSON errors).
#include <httplib.h>

#include <thread>

#include "TestFramework.hpp"
#include "TestSupport.hpp"
#include "api/ApiServer.hpp"

using namespace ercs;
using namespace testsupport;

namespace {
class LiveServer {
public:
    explicit LiveServer(const TempDir& dir) : cc_(makeCenter(dir)) {
        ApiServer::Options opts;
        opts.port = 0;  // any free port
        opts.logRequests = false;
        server_ = std::make_unique<ApiServer>(*cc_, opts);
        port_ = server_->bind();
        thread_ = std::thread([this] { server_->listen(); });
        while (!server_->isRunning()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    ~LiveServer() {
        server_->stop();
        thread_.join();
    }
    int port() const { return port_; }
    ControlCenter& center() { return *cc_; }

private:
    std::unique_ptr<ControlCenter> cc_;
    std::unique_ptr<ApiServer> server_;
    std::thread thread_;
    int port_ = 0;
};

struct Session {
    std::string cookie;
    std::string csrf;
};

json parse(const httplib::Result& r) { return r && !r->body.empty() ? json::parse(r->body) : json(); }

Session login(httplib::Client& cli, const std::string& user, const std::string& pass) {
    auto r = cli.Post("/api/auth/login", json{{"identifier", user}, {"password", pass}}.dump(), "application/json");
    Session s;
    if (!r || r->status != 200) return s;
    std::string setCookie = r->get_header_value("Set-Cookie");
    s.cookie = setCookie.substr(0, setCookie.find(';'));
    s.csrf = parse(r)["csrfToken"].get<std::string>();
    return s;
}

httplib::Headers authHeaders(const Session& s, bool withCsrf = true) {
    httplib::Headers h{{"Cookie", s.cookie}};
    if (withCsrf) h.insert({"X-CSRF-Token", s.csrf});
    return h;
}
}  // namespace

TEST(Http, SetupLoginAuthorizationAndCsrf) {
    TempDir dir;
    LiveServer srv(dir);
    httplib::Client cli("127.0.0.1", srv.port());

    // Protected endpoints reject anonymous requests.
    CHECK_EQ(cli.Get("/api/emergencies")->status, 401);
    CHECK_EQ(cli.Get("/api/dashboard/stats")->status, 401);
    CHECK_EQ(cli.Post("/api/admins", adminBody("intruder").dump(), "application/json")->status, 401);

    auto status = parse(cli.Get("/api/auth/status"));
    CHECK(status["setupRequired"].get<bool>());
    CHECK_EQ(cli.Post("/api/auth/login", R"({"identifier":"a","password":"b"})", "application/json")->status, 409);

    // First-run setup works exactly once.
    CHECK_EQ(cli.Post("/api/auth/setup", adminBody("ayyan").dump(), "application/json")->status, 201);
    CHECK_EQ(cli.Post("/api/auth/setup", adminBody("intruder").dump(), "application/json")->status, 403);

    // Wrong password.
    auto bad = cli.Post("/api/auth/login", R"({"identifier":"ayyan","password":"Wrong1234"})", "application/json");
    CHECK_EQ(bad->status, 401);
    CHECK_EQ(parse(bad)["error"]["code"].get<std::string>(), std::string("UNAUTHORIZED"));

    Session s = login(cli, "ayyan", "Secure123");
    CHECK(!s.cookie.empty());
    auto loginRes = cli.Post("/api/auth/login", R"({"identifier":"ayyan","password":"Secure123"})", "application/json");
    std::string setCookie = loginRes->get_header_value("Set-Cookie");
    CHECK(setCookie.find("HttpOnly") != std::string::npos);
    CHECK(setCookie.find("SameSite=Strict") != std::string::npos);
    CHECK(loginRes->body.find("passwordHash") == std::string::npos);
    CHECK(loginRes->body.find(setCookie.substr(13, 64)) == std::string::npos);  // token not in body

    auto me = cli.Get("/api/auth/me", authHeaders(s, false));
    CHECK_EQ(me->status, 200);
    CHECK_EQ(parse(me)["admin"]["username"].get<std::string>(), std::string("ayyan"));

    json emergency{{"callerName", "Http Test"}, {"callerPhone", "0300-5555555"}, {"type", "Medical"},
                   {"severity", "High"}, {"description", "HTTP test emergency"}, {"location", "G-7"},
                   {"peopleAffected", 2}};
    // State-changing request without the CSRF token is refused.
    auto noCsrf = cli.Post("/api/emergencies", authHeaders(s, false), emergency.dump(), "application/json");
    CHECK_EQ(noCsrf->status, 403);
    CHECK_EQ(parse(noCsrf)["error"]["code"].get<std::string>(), std::string("CSRF_FAILED"));
    // Cross-origin request is refused even with a valid token.
    auto h = authHeaders(s);
    h.insert({"Origin", "http://evil.example"});
    CHECK_EQ(cli.Post("/api/emergencies", h, emergency.dump(), "application/json")->status, 403);
    // Non-JSON body is refused.
    CHECK_EQ(cli.Post("/api/emergencies", authHeaders(s), "callerName=x", "application/x-www-form-urlencoded")->status, 415);
    CHECK_EQ(cli.Post("/api/emergencies", authHeaders(s), "{bad json", "application/json")->status, 400);

    auto created = cli.Post("/api/emergencies", authHeaders(s), emergency.dump(), "application/json");
    CHECK_EQ(created->status, 201);
    int id = parse(created)["emergency"]["id"].get<int>();
    CHECK_EQ(cli.Get(("/api/emergencies/" + std::to_string(id)).c_str(), authHeaders(s))->status, 200);
    CHECK_EQ(cli.Get("/api/emergencies/999999", authHeaders(s))->status, 404);

    // Validation errors carry per-field messages.
    json invalid = emergency;
    invalid["severity"] = "Unknown";
    auto inv = cli.Post("/api/emergencies", authHeaders(s), invalid.dump(), "application/json");
    CHECK_EQ(inv->status, 422);
    CHECK(parse(inv)["error"]["fields"].contains("severity"));

    // Logged-in admin can create another admin.
    CHECK_EQ(cli.Post("/api/admins", authHeaders(s), adminBody("taha").dump(), "application/json")->status, 201);
    Session t = login(cli, "taha", "Secure123");
    CHECK(!t.cookie.empty());

    // Logout invalidates the session.
    CHECK_EQ(cli.Post("/api/auth/logout", authHeaders(s), "", "application/json")->status, 200);
    CHECK_EQ(cli.Get("/api/auth/me", authHeaders(s, false))->status, 401);
}

TEST(Http, DispatchWorkflowOverHttp) {
    TempDir dir;
    LiveServer srv(dir);
    httplib::Client cli("127.0.0.1", srv.port());
    cli.Post("/api/auth/setup", adminBody("ayyan").dump(), "application/json");
    Session s = login(cli, "ayyan", "Secure123");

    auto rec = parse(cli.Get("/api/dispatches/recommend/1012", authHeaders(s)));
    CHECK(rec["eligible"].get<bool>());
    int vid = rec["recommendedVehicle"]["id"].get<int>();
    auto assigned = cli.Post("/api/dispatches/assign", authHeaders(s),
                             json{{"emergencyId", 1012}, {"vehicleId", vid}}.dump(), "application/json");
    CHECK_EQ(assigned->status, 201);
    int did = parse(assigned)["dispatch"]["id"].get<int>();
    // Second assignment of the same vehicle conflicts.
    CHECK_EQ(cli.Post("/api/dispatches/assign", authHeaders(s), json{{"emergencyId", 1015}, {"vehicleId", vid}}.dump(),
                      "application/json")->status, 409);
    std::string base = "/api/dispatches/" + std::to_string(did);
    CHECK_EQ(cli.Put((base + "/status").c_str(), authHeaders(s), R"({"status":"On The Way"})", "application/json")->status, 200);
    CHECK_EQ(cli.Post((base + "/complete").c_str(), authHeaders(s), "{}", "application/json")->status, 200);
    auto stats = parse(cli.Get("/api/dashboard/stats", authHeaders(s)));
    CHECK_EQ(stats["completedEmergencies"].get<int>(), 7);
    auto route = cli.Post("/api/city/route", authHeaders(s), R"({"from":"F-11","to":"FAIZABAD"})", "application/json");
    CHECK_EQ(route->status, 200);
    CHECK(parse(route)["found"].get<bool>());
    auto hist = parse(cli.Get("/api/history?algo=quick&sort=completedAt&order=desc", authHeaders(s)));
    CHECK_EQ(hist["items"][0]["id"].get<int>(), 1012);
    CHECK_EQ(hist["sort"]["algorithm"].get<std::string>(), std::string("quick"));
    CHECK_EQ(cli.Get("/api/nope", authHeaders(s))->status, 404);
}
