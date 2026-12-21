#include "models/Dispatch.hpp"

namespace ercs {

Dispatch::Dispatch(int id, int emergencyId, int vehicleId, int hospitalId, RouteInfo toScene, RouteInfo toHospital,
                   std::string startLocation, std::int64_t now, std::string assignedBy, bool sample)
    : id_(id), emergencyId_(emergencyId), vehicleId_(vehicleId), hospitalId_(hospitalId),
      sceneRoute_(std::move(toScene)), hospitalRoute_(std::move(toHospital)), startLocation_(std::move(startLocation)),
      assignedAt_(now), updatedAt_(now), assignedBy_(std::move(assignedBy)), sample_(sample) {}

void Dispatch::markOnTheWay(std::int64_t now) {
    if (status_ != DispatchStatus::Assigned)
        throw ApiError::conflict(code() + " can only move to On The Way from Assigned (current: " +
                                 toString(status_) + ").");
    status_ = DispatchStatus::OnTheWay;
    updatedAt_ = now;
}

void Dispatch::markCompleted(int patientsAdmitted, std::int64_t now) {
    if (!isActive()) throw ApiError::conflict(code() + " is already " + toString(status_) + ".");
    status_ = DispatchStatus::Completed;
    patientsAdmitted_ = patientsAdmitted;
    completedAt_ = now;
    updatedAt_ = now;
}

void Dispatch::markCancelled(const std::string& reason, std::int64_t now) {
    if (!isActive()) throw ApiError::conflict(code() + " is already " + toString(status_) + ".");
    status_ = DispatchStatus::Cancelled;
    cancelReason_ = reason;
    completedAt_ = now;
    updatedAt_ = now;
}

json Dispatch::toJson() const {
    return json{{"id", id_},
                {"code", code()},
                {"emergencyId", emergencyId_},
                {"vehicleId", vehicleId_},
                {"hospitalId", hospitalId_},
                {"status", toString(status_)},
                {"sceneRoute", sceneRoute_.toJson()},
                {"hospitalRoute", hospitalRoute_.toJson()},
                {"startLocation", startLocation_},
                {"assignedAt", assignedAt_},
                {"updatedAt", updatedAt_},
                {"completedAt", completedAt_},
                {"assignedBy", assignedBy_},
                {"cancelReason", cancelReason_},
                {"patientsAdmitted", patientsAdmitted_},
                {"sample", sample_}};
}

Dispatch Dispatch::fromJson(const json& j) {
    Dispatch d;
    d.id_ = j.at("id").get<int>();
    d.emergencyId_ = j.at("emergencyId").get<int>();
    d.vehicleId_ = j.at("vehicleId").get<int>();
    d.hospitalId_ = j.value("hospitalId", 0);
    auto st = parseDispatchStatus(j.at("status").get<std::string>());
    if (!st || d.id_ <= 0) throw std::runtime_error("invalid dispatch record");
    d.status_ = *st;
    d.sceneRoute_ = RouteInfo::fromJson(j.value("sceneRoute", json::object()));
    d.hospitalRoute_ = RouteInfo::fromJson(j.value("hospitalRoute", json::object()));
    d.startLocation_ = j.value("startLocation", "");
    d.assignedAt_ = j.at("assignedAt").get<std::int64_t>();
    d.updatedAt_ = j.value("updatedAt", d.assignedAt_);
    d.completedAt_ = j.value("completedAt", static_cast<std::int64_t>(0));
    d.assignedBy_ = j.value("assignedBy", "");
    d.cancelReason_ = j.value("cancelReason", "");
    d.patientsAdmitted_ = j.value("patientsAdmitted", 0);
    d.sample_ = j.value("sample", false);
    return d;
}

}  // namespace ercs
