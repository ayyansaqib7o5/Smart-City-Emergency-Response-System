// =============================================================================
//  Smart City Emergency Response System - server entry point
//
//  Usage:  ercs_server [--port 8080] [--host 127.0.0.1] [--data-dir PATH]
//                      [--frontend-dir PATH] [--sample] [--quiet]
//
//  The app starts with no operational records. --sample creates fictional
//  demonstration hospitals, vehicles and emergencies (only into a data folder
//  that does not have those files yet).
//
//  Paths default to the project folder (never the current working directory),
//  so a clean rebuild never touches the data/ folder.
// =============================================================================
#include <csignal>
#include <filesystem>
#include <iostream>
#include <string>

#include "api/ApiServer.hpp"
#include "core/Time.hpp"
#include "services/ControlCenter.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace {
ercs::ApiServer* g_server = nullptr;

void onSignal(int) {
    if (g_server) g_server->stop();
}

fs::path executableDir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return fs::path(buf).parent_path();
#endif
    return fs::current_path();
}

// Project root: compile-time path if it still exists, otherwise search upwards
// from the executable for a folder containing frontend/index.html.
fs::path projectRoot() {
    std::error_code ec;
    fs::path compiled = fs::u8path(ERCS_PROJECT_ROOT);
    if (fs::exists(compiled / "frontend" / "index.html", ec)) return compiled;
    for (fs::path p = executableDir(); !p.empty(); p = p.parent_path()) {
        if (fs::exists(p / "frontend" / "index.html", ec)) return p;
        if (p == p.parent_path()) break;
    }
    return fs::current_path();
}

std::string u8(const fs::path& p) {
    auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    fs::path root = projectRoot();
    ercs::ApiServer::Options opts;
    opts.frontendDir = u8(root / "frontend");
    ercs::ControlCenter::Config cfg;
    cfg.dataDir = u8(root / "data");

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char* name) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << name << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        if (a == "--port") opts.port = std::stoi(next("--port"));
        else if (a == "--host") opts.host = next("--host");
        else if (a == "--data-dir") cfg.dataDir = next("--data-dir");
        else if (a == "--frontend-dir") opts.frontendDir = next("--frontend-dir");
        else if (a == "--sample") cfg.seedSampleData = true;
        else if (a == "--no-sample") cfg.seedSampleData = false;  // default; kept for compatibility
        else if (a == "--quiet") opts.logRequests = false;
        else if (a == "--help" || a == "-h") {
            std::cout << "Usage: ercs_server [--port 8080] [--host 127.0.0.1] [--data-dir PATH] "
                         "[--frontend-dir PATH] [--sample] [--quiet]\n";
            return 0;
        } else {
            std::cerr << "Unknown option: " << a << " (use --help)\n";
            return 2;
        }
    }

    std::cout << "==============================================================\n"
              << "  SMART CITY EMERGENCY RESPONSE SYSTEM  v" << ERCS_VERSION << "\n"
              << "  Data Structures Lab project - academic simulation only\n"
              << "==============================================================\n";

    try {
        ercs::ControlCenter cc(cfg);
        std::cout << "Data folder:     " << cfg.dataDir << "\n"
                  << "Frontend folder: " << opts.frontendDir << "\n\n";
        for (const auto& line : cc.load()) std::cout << "  " << line << "\n";
        if (cc.auth().setupRequired())
            std::cout << "\n  No administrator exists yet - the browser will show the Initial Admin Setup page.\n";

        ercs::ApiServer server(cc, opts);
        if (server.bind() < 0) {
            std::cerr << "\nERROR: could not listen on " << opts.host << ":" << opts.port
                      << ". Is another copy of the server already running?\n"
                      << "Close it or start with a different port, e.g.  ercs_server --port 8081\n";
            return 1;
        }
        g_server = &server;
        std::signal(SIGINT, onSignal);
        std::signal(SIGTERM, onSignal);
        std::cout << "\n  Server running at  http://" << opts.host << ":" << opts.port << "\n"
                  << "  Press Ctrl+C to stop. All changes are saved immediately.\n\n";
        server.listen();
        g_server = nullptr;
        std::cout << "Server stopped.\n";
    } catch (const std::exception& e) {
        std::cerr << "FATAL: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
