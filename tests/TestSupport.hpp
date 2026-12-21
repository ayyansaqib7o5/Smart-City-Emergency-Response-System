#pragma once
// Shared helpers for backend workflow tests: temporary data folders and a
// ControlCenter preloaded with the sample scenario.
#include <filesystem>
#include <memory>
#include <string>

#include "core/Crypto.hpp"
#include "services/ControlCenter.hpp"

namespace testsupport {

// Creates a fresh temporary folder and deletes it when destroyed.
class TempDir {
public:
    TempDir() {
        path_ = std::filesystem::temp_directory_path() / ("ercs_test_" + ercs::crypto::randomToken(6));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    std::string str() const { return path_.string(); }
    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

inline std::unique_ptr<ercs::ControlCenter> makeCenter(const TempDir& dir, bool sample = true) {
    ercs::ControlCenter::Config cfg;
    cfg.dataDir = dir.str();
    cfg.hashIterations = 1000;  // fast hashing for tests (production: 310,000)
    cfg.seedSampleData = sample;
    auto cc = std::make_unique<ercs::ControlCenter>(cfg);
    cc->load();
    return cc;
}

inline ercs::json adminBody(const std::string& username, const std::string& password = "Secure123") {
    return {{"fullName", "Test Admin"},
            {"username", username},
            {"email", username + "@example.com"},
            {"password", password},
            {"confirmPassword", password}};
}

inline int vehicleIdByCode(ercs::ControlCenter& cc, const std::string& code) {
    for (const auto& v : cc.vehicles().all())
        if (v->code() == code) return v->id();
    return 0;
}

}  // namespace testsupport
