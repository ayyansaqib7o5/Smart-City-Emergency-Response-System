#pragma once
// Emergency - an incident registered by a control-room operator.
// Encapsulation: all fields are private; state changes go through methods
// that enforce the workflow (Pending -> Assigned -> On The Way -> Completed,
// or Cancelled).
#include <cstdint>
#include <string>

#include "core/Errors.hpp"
#include "models/Enums.hpp"

namespace ercs {

class Emergency {
public:
    Emergency() = default;
    Emergency(int id, std::string callerName, std::string callerPhone, EmergencyType type, Severity severity,
              std::string description, std::string locationId, int peopleAffected, std::int64_t createdAt,
              std::string createdBy, bool sample = false);

    // ---- accessors ----------------------------------------------------------
    int id() const noexcept { return id_; }
    std::string code() const { return "EM-" + std::to_string(id_); }
    const std::string& callerName() const noexcept { return callerName_; }
    const std::string& callerPhone() const noexcept { return callerPhone_; }
    EmergencyType type() const noexcept { return type_; }
    Severity severity() const noexcept { return severity_; }
    const std::string& description() const noexcept { return description_; }
    const std::string& locationId() const noexcept { return locationId_; }
    int peopleAffected() const noexcept { return peopleAffected_; }
    EmergencyStatus status() const noexcept { return status_; }
    std::int64_t createdAt() const noexcept { return createdAt_; }
    std::int64_t updatedAt() const noexcept { return updatedAt_; }
    std::int64_t completedAt() const noexcept { return completedAt_; }
    int assignedVehicleId() const noexcept { return assignedVehicleId_; }
    int dispatchId() const noexcept { return dispatchId_; }
    int hospitalId() const noexcept { return hospitalId_; }
    const std::string& createdBy() const noexcept { return createdBy_; }
    const std::string& closeReason() const noexcept { return closeReason_; }
    bool isSample() const noexcept { return sample_; }

    bool isPending() const noexcept { return status_ == EmergencyStatus::Pending; }
    bool isActive() const noexcept { return isActiveStatus(status_); }
    bool isClosed() const noexcept { return isClosedStatus(status_); }

    // ---- editable details (validated by EmergencyManager) -------------------
    void setCaller(std::string name, std::string phone, std::int64_t now);
    void setDescription(std::string d, std::int64_t now);
    void setPeopleAffected(int n, std::int64_t now);
    void setSeverity(Severity s, std::int64_t now);
    // Type and location can only change while Pending (no vehicle en route).
    void setType(EmergencyType t, std::int64_t now);
    void setLocation(std::string locationId, std::int64_t now);

    // ---- workflow transitions (throw ApiError on illegal transitions) -------
    void markAssigned(int vehicleId, int dispatchId, int hospitalId, std::int64_t now);
    void markOnTheWay(std::int64_t now);
    void markCompleted(std::int64_t now);
    void markCancelled(const std::string& reason, std::int64_t now);
    void returnToPending(std::int64_t now);  // dispatch cancelled, emergency re-queued

    json toJson() const;
    static Emergency fromJson(const json& j);  // throws on malformed records

private:
    void requirePendingForEdit(const char* field) const;

    int id_ = 0;
    std::string callerName_;
    std::string callerPhone_;
    EmergencyType type_ = EmergencyType::Medical;
    Severity severity_ = Severity::Medium;
    std::string description_;
    std::string locationId_;
    int peopleAffected_ = 1;
    EmergencyStatus status_ = EmergencyStatus::Pending;
    std::int64_t createdAt_ = 0;
    std::int64_t updatedAt_ = 0;
    std::int64_t completedAt_ = 0;
    int assignedVehicleId_ = 0;
    int dispatchId_ = 0;
    int hospitalId_ = 0;
    std::string createdBy_;
    std::string closeReason_;
    bool sample_ = false;
};

}  // namespace ercs
