#include "services/ControlCenter.hpp"

#include "core/Time.hpp"
#include "services/SampleData.hpp"

namespace ercs {

ControlCenter::ControlCenter(Config config)
    : config_(std::move(config)),
      files_(config_.dataDir),
      startedAt_(time::now()),
      auth_(config_.hashIterations),
      dispatches_(emergencies_, vehicles_, hospitals_, city_, settings_),
      reports_(emergencies_, vehicles_, hospitals_, dispatches_, city_, audit_) {}

void ControlCenter::loadOrSeed(Persistable& p, const std::string& name, const json* seed,
                               std::vector<std::string>& log, bool& seeded) {
    std::vector<std::string> warnings;
    auto result = files_.load(name);
    seeded = false;
    switch (result.status) {
        case FileManager::LoadStatus::Ok:
            p.deserialize(name, result.data, warnings);
            log.push_back("Loaded " + name + ".json");
            break;
        case FileManager::LoadStatus::Missing:
            if (seed) {
                p.deserialize(name, *seed, warnings);
                files_.save(name, p.serialize(name));
                seeded = true;
                log.push_back("Created " + name + ".json" +
                              (name == "locations" || name == "roads" ? " (city road network)" : " with sample data"));
            } else {
                p.deserialize(name, json::object(), warnings);
                files_.save(name, p.serialize(name));
                log.push_back("Created empty " + name + ".json");
            }
            break;
        case FileManager::LoadStatus::Corrupt:
            // Never re-seed over a damaged file: start empty, keep the copy.
            p.deserialize(name, json::object(), warnings);
            log.push_back("WARNING: " + result.message + " - starting with no " + name + " records.");
            break;
    }
    for (const auto& w : warnings) log.push_back("WARNING (" + name + "): " + w);
}

std::vector<std::string> ControlCenter::load() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> log;
    bool seeded = false;
    const bool seedOn = config_.seedSampleData;

    loadOrSeed(settings_, "settings", nullptr, log, seeded);
    loadOrSeed(auth_, "admins", nullptr, log, seeded);
    loadOrSeed(audit_, "audit_logs", nullptr, log, seeded);

    json locs = sample::locations(), roads = sample::roads(), hosp = sample::hospitals(), veh = sample::vehicles();
    // The simulated city network is part of the application (emergencies,
    // vehicles and hospitals must be placed on it), so it is always created.
    // Only operational records (hospitals, vehicles, emergencies) are optional
    // sample data.
    loadOrSeed(city_, "locations", &locs, log, seeded);
    loadOrSeed(city_, "roads", &roads, log, seeded);
    loadOrSeed(hospitals_, "hospitals", seedOn ? &hosp : nullptr, log, seeded);
    loadOrSeed(vehicles_, "vehicles", seedOn ? &veh : nullptr, log, seeded);

    bool emergenciesMissing = !files_.exists("emergencies");
    bool dispatchesMissing = !files_.exists("dispatches");
    if (emergenciesMissing && dispatchesMissing && seedOn) {
        // Build the sample scenario through the real workflow, then save.
        std::vector<std::string> ignore;
        emergencies_.deserialize("emergencies", json::object(), ignore);
        dispatches_.deserialize("dispatches", json::object(), ignore);
        sample::runScenario(emergencies_, dispatches_, vehicles_, time::now());
        files_.save("emergencies", emergencies_.serialize("emergencies"));
        files_.save("dispatches", dispatches_.serialize("dispatches"));
        files_.save("vehicles", vehicles_.serialize("vehicles"));
        files_.save("hospitals", hospitals_.serialize("hospitals"));
        log.push_back("Created emergencies.json and dispatches.json with a sample scenario");
        audit_.record("system", "system.seed", "system", 0,
                      "Sample demonstration data created (all records marked as sample).", time::now());
        files_.save("audit_logs", audit_.serialize("audit_logs"));
    } else {
        loadOrSeed(emergencies_, "emergencies", nullptr, log, seeded);
        loadOrSeed(dispatches_, "dispatches", nullptr, log, seeded);
    }

    // Repair impossible states (e.g. files edited by hand) and save repairs.
    auto notes = dispatches_.reconcile();
    for (const auto& n : notes) log.push_back("REPAIRED: " + n);
    if (!notes.empty()) {
        files_.save("emergencies", emergencies_.serialize("emergencies"));
        files_.save("dispatches", dispatches_.serialize("dispatches"));
        files_.save("vehicles", vehicles_.serialize("vehicles"));
    }
    return log;
}

void ControlCenter::persist(std::initializer_list<const Persistable*> managers) {
    for (const Persistable* p : managers)
        for (const auto& name : p->storageNames()) files_.save(name, p->serialize(name));
    files_.save("audit_logs", audit_.serialize("audit_logs"));
}

void ControlCenter::audit(const std::string& actor, const std::string& action, const std::string& entityType,
                          int entityId, const std::string& summary) {
    audit_.record(actor, action, entityType, entityId, summary, time::now());
}

json ControlCenter::undoLast(const std::string& actor) {
    if (undo_.isEmpty()) throw ApiError::conflict("There is nothing to undo.");
    UndoAction a = undo_.pop();  // LIFO: most recent reversible action
    std::string result;
    switch (a.kind) {
        case UndoKind::CreateEmergency: {
            const Emergency* e = emergencies_.find(a.entityId);
            if (!e) throw ApiError::conflict("Cannot undo: the emergency no longer exists.");
            if (!e->isPending() || !dispatches_.forEmergency(a.entityId).empty())
                throw ApiError::conflict("Cannot undo: " + e->code() + " has already been processed.");
            std::string code = e->code();
            emergencies_.remove(a.entityId);
            persist({&emergencies_});
            result = "Removed newly registered emergency " + code + ".";
            break;
        }
        case UndoKind::DeleteEmergency: {
            const Emergency& e = emergencies_.restore(Emergency::fromJson(a.snapshot));
            persist({&emergencies_});
            result = "Restored emergency " + e.code() + ".";
            break;
        }
        case UndoKind::CreateVehicle: {
            const ResponseVehicle* v = vehicles_.find(a.entityId);
            if (!v) throw ApiError::conflict("Cannot undo: the vehicle no longer exists.");
            if (!v->isAvailable() || !dispatches_.forVehicle(a.entityId).empty())
                throw ApiError::conflict("Cannot undo: " + v->code() + " has already been used or changed status.");
            std::string code = v->code();
            vehicles_.remove(a.entityId);
            persist({&vehicles_});
            result = "Removed newly added vehicle " + code + ".";
            break;
        }
        case UndoKind::DeleteVehicle: {
            const ResponseVehicle& v = vehicles_.restore(a.snapshot);
            persist({&vehicles_});
            result = "Restored vehicle " + v.code() + ".";
            break;
        }
        case UndoKind::CreateHospital: {
            const Hospital* h = hospitals_.find(a.entityId);
            if (!h) throw ApiError::conflict("Cannot undo: the hospital no longer exists.");
            bool referenced = false;
            dispatches_.records().forEach([&](const Dispatch& d) { referenced |= d.hospitalId() == a.entityId; });
            if (referenced) throw ApiError::conflict("Cannot undo: " + h->name() + " is referenced by dispatches.");
            std::string name = h->name();
            hospitals_.remove(a.entityId);
            persist({&hospitals_});
            result = "Removed newly added hospital " + name + ".";
            break;
        }
        case UndoKind::DeleteHospital: {
            const Hospital& h = hospitals_.restore(Hospital::fromJson(a.snapshot));
            persist({&hospitals_});
            result = "Restored hospital " + h.name() + ".";
            break;
        }
    }
    audit(actor, "undo", "system", a.entityId, "Undo: " + a.description + " - " + result);
    persist({});
    return {{"undone", a.toPublicJson()}, {"message", result}};
}

}  // namespace ercs
