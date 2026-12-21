#include "services/AuditManager.hpp"

namespace ercs {

void AuditManager::record(const std::string& actor, const std::string& action, const std::string& entityType,
                          int entityId, const std::string& summary, std::int64_t now) {
    AuditEntry e;
    e.id = nextId_++;
    e.timestamp = now;
    e.actor = actor;
    e.action = action;
    e.entityType = entityType;
    e.entityId = entityId;
    e.summary = summary;
    log_.push(std::move(e));
    if (log_.size() > kMaxStored + 200) {
        // Trim the oldest entries (bottom of the stack) in one batch.
        auto items = log_.toVectorBottomUp();
        log_.clear();
        for (std::size_t i = items.size() - kMaxStored; i < items.size(); ++i) log_.push(items[i]);
    }
}

std::vector<AuditEntry> AuditManager::forEntity(const std::string& entityType, int entityId,
                                                std::size_t limit) const {
    std::vector<AuditEntry> out;
    for (const auto& e : log_.toVector()) {  // newest first
        if (e.entityType == entityType && e.entityId == entityId) {
            out.push_back(e);
            if (out.size() >= limit) break;
        }
    }
    return out;
}

json AuditManager::serialize(const std::string&) const {
    json records = json::array();
    auto items = log_.toVectorBottomUp();  // oldest first in the file
    std::size_t start = items.size() > kMaxStored ? items.size() - kMaxStored : 0;
    for (std::size_t i = start; i < items.size(); ++i) records.push_back(items[i].toJson());
    return makeEnvelope(nextId_, records);
}

void AuditManager::deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) {
    log_.clear();
    nextId_ = data.value("nextId", 1);
    if (!data.contains("records") || !data["records"].is_array()) return;
    for (const auto& r : data["records"]) {
        try {
            AuditEntry e = AuditEntry::fromJson(r);
            if (e.id >= nextId_) nextId_ = e.id + 1;
            log_.push(std::move(e));
        } catch (const std::exception&) {
            warnings.push_back("Skipped a malformed audit log entry.");
        }
    }
}

void UndoManager::push(UndoKind kind, int entityId, json snapshot, std::string description, std::string actor,
                       std::int64_t now) {
    UndoAction a;
    a.id = nextId_++;
    a.kind = kind;
    a.entityId = entityId;
    a.snapshot = std::move(snapshot);
    a.description = std::move(description);
    a.actor = std::move(actor);
    a.timestamp = now;
    stack_.push(std::move(a));
    if (stack_.size() > kMaxEntries) {
        auto items = stack_.toVectorBottomUp();
        stack_.clear();
        for (std::size_t i = items.size() - kMaxEntries; i < items.size(); ++i) stack_.push(items[i]);
    }
}

void UndoManager::forget(UndoKind kind, int entityId) {
    while (stack_.removeIf([&](const UndoAction& a) { return a.kind == kind && a.entityId == entityId; })) {
    }
}

}  // namespace ercs
