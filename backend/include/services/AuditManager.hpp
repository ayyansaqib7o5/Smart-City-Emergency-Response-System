#pragma once
// AuditManager - records administrative actions on a dsa::Stack (the most
// recent action is always on top: "Recent activity" = peek / top-N).
// UndoManager    - a second dsa::Stack of reversible operations; undo pops
// the most recent one (LIFO), exactly like an editor's undo.
#include <cstdint>
#include <string>
#include <vector>

#include "dsa/Stack.hpp"
#include "models/Admin.hpp"
#include "services/Persistable.hpp"

namespace ercs {

class AuditManager : public Persistable {
public:
    static constexpr std::size_t kMaxStored = 2000;

    void record(const std::string& actor, const std::string& action, const std::string& entityType, int entityId,
                const std::string& summary, std::int64_t now);
    std::vector<AuditEntry> recent(std::size_t limit) const { return log_.toVector(limit); }
    std::vector<AuditEntry> forEntity(const std::string& entityType, int entityId, std::size_t limit = 50) const;
    std::size_t size() const { return log_.size(); }
    const dsa::Stack<AuditEntry>& stack() const { return log_; }

    std::vector<std::string> storageNames() const override { return {"audit_logs"}; }
    json serialize(const std::string&) const override;
    void deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) override;

private:
    dsa::Stack<AuditEntry> log_;
    int nextId_ = 1;
};

enum class UndoKind { CreateEmergency, DeleteEmergency, CreateVehicle, DeleteVehicle, CreateHospital, DeleteHospital };

struct UndoAction {
    int id = 0;
    UndoKind kind = UndoKind::CreateEmergency;
    int entityId = 0;
    json snapshot;            // full record for delete-undo (restore)
    std::string description;  // e.g. "Delete vehicle ISB-AMB-101"
    std::string actor;
    std::int64_t timestamp = 0;

    json toPublicJson() const {
        return {{"id", id}, {"entityId", entityId}, {"description", description},
                {"actor", actor}, {"timestamp", timestamp}};
    }
};

class UndoManager {
public:
    static constexpr std::size_t kMaxEntries = 25;

    void push(UndoKind kind, int entityId, json snapshot, std::string description, std::string actor,
              std::int64_t now);
    bool isEmpty() const { return stack_.isEmpty(); }
    const UndoAction& peek() const { return stack_.peek(); }
    UndoAction pop() { return stack_.pop(); }
    std::vector<UndoAction> list(std::size_t limit = 10) const { return stack_.toVector(limit); }
    std::size_t size() const { return stack_.size(); }
    // Drops undo entries that refer to an entity (e.g. emergency was dispatched).
    void forget(UndoKind kind, int entityId);

private:
    dsa::Stack<UndoAction> stack_;
    int nextId_ = 1;
};

}  // namespace ercs
