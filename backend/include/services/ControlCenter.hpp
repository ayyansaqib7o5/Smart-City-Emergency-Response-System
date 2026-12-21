#pragma once
// =============================================================================
//  ControlCenter - composition root of the backend
//
//  Owns the FileManager and every manager (composition), wires their
//  dependencies, loads all data at startup (seeding missing files with
//  sample data), and provides:
//    * one mutex guarding all shared state (HTTP handlers run concurrently)
//    * persist()  - saves the given managers through the Persistable interface
//    * audit()    - records an admin action
//    * undoLast() - pops the undo stack and reverses the operation
// =============================================================================
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "core/FileManager.hpp"
#include "services/AuditManager.hpp"
#include "services/AuthManager.hpp"
#include "services/CityNetwork.hpp"
#include "services/DispatchManager.hpp"
#include "services/EmergencyManager.hpp"
#include "services/HospitalManager.hpp"
#include "services/ReportManager.hpp"
#include "services/VehicleManager.hpp"

namespace ercs {

class ControlCenter {
public:
    struct Config {
        std::string dataDir;
        std::uint32_t hashIterations = 310000;
        bool seedSampleData = false;  // demonstration records only with --sample
    };

    explicit ControlCenter(Config config);
    ControlCenter(const ControlCenter&) = delete;
    ControlCenter& operator=(const ControlCenter&) = delete;

    // Loads every data file; returns human readable startup messages.
    std::vector<std::string> load();

    std::mutex& mutex() { return mutex_; }
    void persist(std::initializer_list<const Persistable*> managers);
    void audit(const std::string& actor, const std::string& action, const std::string& entityType, int entityId,
               const std::string& summary);
    json undoLast(const std::string& actor);

    FileManager& files() { return files_; }
    const Config& config() const { return config_; }
    std::int64_t startedAt() const { return startedAt_; }

    AuthManager& auth() { return auth_; }
    AuditManager& audits() { return audit_; }
    UndoManager& undo() { return undo_; }
    CityNetwork& city() { return city_; }
    EmergencyManager& emergencies() { return emergencies_; }
    VehicleManager& vehicles() { return vehicles_; }
    HospitalManager& hospitals() { return hospitals_; }
    DispatchManager& dispatches() { return dispatches_; }
    SimulationSettings& settings() { return settings_; }
    ReportManager& reports() { return reports_; }

private:
    void loadOrSeed(Persistable& p, const std::string& name, const json* seed, std::vector<std::string>& log,
                    bool& seeded);

    Config config_;
    FileManager files_;
    std::mutex mutex_;
    std::int64_t startedAt_;

    AuthManager auth_;
    AuditManager audit_;
    UndoManager undo_;
    SimulationSettings settings_;
    CityNetwork city_;
    EmergencyManager emergencies_;
    VehicleManager vehicles_;
    HospitalManager hospitals_;
    DispatchManager dispatches_;
    ReportManager reports_;
};

}  // namespace ercs
