#include "models/Emergency.hpp"

namespace ercs {

Emergency::Emergency(int id, std::string callerName, std::string callerPhone, EmergencyType type,
                     Severity severity, std::string description, std::string locationId, int peopleAffected,
                     std::int64_t createdAt, std::string createdBy, bool sample)
    : id_(id), callerName_(std::move(callerName)), callerPhone_(std::move(callerPhone)), type_(type),
      severity_(severity), description_(std::move(description)), locationId_(std::move(locationId)),
      peopleAffected_(peopleAffected), createdAt_(createdAt), updatedAt_(createdAt),
      createdBy_(std::move(createdBy)), sample_(sample) {}

void Emergency::requirePendingForEdit(const char* field) const {
    if (status_ != EmergencyStatus::Pending)
        throw ApiError::conflict(std::string("The ") + field +
                                 " can only be changed while the emergency is Pending.");
}

void Emergency::setCaller(std::string name, std::string phone, std::int64_t now) {
    callerName_ = std::move(name);
    callerPhone_ = std::move(phone);
    updatedAt_ = now;
}
void Emergency::setDescription(std::string d, std::int64_t now) {
    description_ = std::move(d);
    updatedAt_ = now;
}
void Emergency::setPeopleAffected(int n, std::int64_t now) {
    peopleAffected_ = n;
    updatedAt_ = now;
}
void Emergency::setSeverity(Severity s, std::int64_t now) {
    if (isClosed()) throw ApiError::conflict("Severity cannot be changed on a closed emergency.");
    severity_ = s;
    updatedAt_ = now;
}
void Emergency::setType(EmergencyType t, std::int64_t now) {
    if (t == type_) return;
    requirePendingForEdit("emergency type");
    type_ = t;
    updatedAt_ = now;
}
void Emergency::setLocation(std::string loc, std::int64_t now) {
    if (loc == locationId_) return;
    requirePendingForEdit("location");
    locationId_ = std::move(loc);
    updatedAt_ = now;
}

void Emergency::markAssigned(int vehicleId, int dispatchId, int hospitalId, std::int64_t now) {
    if (status_ != EmergencyStatus::Pending)
        throw ApiError::conflict(code() + " is not pending (current status: " + toString(status_) + ").");
    status_ = EmergencyStatus::Assigned;
    assignedVehicleId_ = vehicleId;
    dispatchId_ = dispatchId;
    hospitalId_ = hospitalId;
    updatedAt_ = now;
}

void Emergency::markOnTheWay(std::int64_t now) {
    if (status_ != EmergencyStatus::Assigned)
        throw ApiError::conflict(code() + " must be Assigned before it can be marked On The Way.");
    status_ = EmergencyStatus::OnTheWay;
    updatedAt_ = now;
}

void Emergency::markCompleted(std::int64_t now) {
    if (!isActive()) throw ApiError::conflict(code() + " has no active dispatch to complete.");
    status_ = EmergencyStatus::Completed;
    completedAt_ = now;
    updatedAt_ = now;
}

void Emergency::markCancelled(const std::string& reason, std::int64_t now) {
    if (isClosed()) throw ApiError::conflict(code() + " is already " + toString(status_) + ".");
    status_ = EmergencyStatus::Cancelled;
    closeReason_ = reason;
    completedAt_ = now;
    updatedAt_ = now;
}

void Emergency::returnToPending(std::int64_t now) {
    if (!isActive()) throw ApiError::conflict(code() + " is not currently dispatched.");
    status_ = EmergencyStatus::Pending;
    assignedVehicleId_ = 0;
    dispatchId_ = 0;
    hospitalId_ = 0;
    updatedAt_ = now;
}

json Emergency::toJson() const {
    return json{{"id", id_},
                {"code", code()},
                {"callerName", callerName_},
                {"callerPhone", callerPhone_},
                {"type", toString(type_)},
                {"severity", toString(severity_)},
                {"description", description_},
                {"location", locationId_},
                {"peopleAffected", peopleAffected_},
                {"status", toString(status_)},
                {"createdAt", createdAt_},
                {"updatedAt", updatedAt_},
                {"completedAt", completedAt_},
                {"assignedVehicleId", assignedVehicleId_},
                {"dispatchId", dispatchId_},
                {"hospitalId", hospitalId_},
                {"createdBy", createdBy_},
                {"closeReason", closeReason_},
                {"sample", sample_}};
}

Emergency Emergency::fromJson(const json& j) {
    Emergency e;
    e.id_ = j.at("id").get<int>();
    e.callerName_ = j.at("callerName").get<std::string>();
    e.callerPhone_ = j.value("callerPhone", "");
    auto type = parseEmergencyType(j.at("type").get<std::string>());
    auto sev = parseSeverity(j.at("severity").get<std::string>());
    auto st = parseEmergencyStatus(j.at("status").get<std::string>());
    if (!type || !sev || !st || e.id_ <= 0) throw std::runtime_error("invalid emergency record");
    e.type_ = *type;
    e.severity_ = *sev;
    e.status_ = *st;
    e.description_ = j.value("description", "");
    e.locationId_ = j.at("location").get<std::string>();
    e.peopleAffected_ = j.value("peopleAffected", 1);
    e.createdAt_ = j.at("createdAt").get<std::int64_t>();
    e.updatedAt_ = j.value("updatedAt", e.createdAt_);
    e.completedAt_ = j.value("completedAt", static_cast<std::int64_t>(0));
    e.assignedVehicleId_ = j.value("assignedVehicleId", 0);
    e.dispatchId_ = j.value("dispatchId", 0);
    e.hospitalId_ = j.value("hospitalId", 0);
    e.createdBy_ = j.value("createdBy", "");
    e.closeReason_ = j.value("closeReason", "");
    e.sample_ = j.value("sample", false);
    return e;
}

}  // namespace ercs
