#pragma once
// Persistable - abstraction implemented by every manager that owns data.
// The ControlCenter loads / seeds / saves managers only through this
// interface, so it never needs to know how a manager stores its records.
//
// Storage format of each file:  { "nextId": <int>, "records": [ ... ] }
#include <string>
#include <vector>

#include "core/Errors.hpp"

namespace ercs {

class Persistable {
public:
    virtual ~Persistable() = default;
    // File names (without .json) owned by this manager.
    virtual std::vector<std::string> storageNames() const = 0;
    virtual json serialize(const std::string& storageName) const = 0;
    // Replaces in-memory state; invalid individual records are skipped and
    // reported through `warnings` instead of aborting the whole load.
    virtual void deserialize(const std::string& storageName, const json& data,
                             std::vector<std::string>& warnings) = 0;
};

// Helper for the common {nextId, records} envelope.
inline json makeEnvelope(int nextId, json records) {
    return json{{"nextId", nextId}, {"records", std::move(records)}};
}

}  // namespace ercs
