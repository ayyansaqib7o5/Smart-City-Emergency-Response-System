#pragma once
// Dispatch - links one emergency to one response vehicle (and optionally a
// destination hospital), with the route computed by Dijkstra at assignment.
#include <cstdint>
#include <string>
#include <vector>

#include "core/Errors.hpp"
#include "models/Enums.hpp"

namespace ercs {

struct RouteInfo {
    std::vector<std::string> path;  // location ids in travel order
    std::vector<int> roadIds;
    double distanceKm = 0;
    double etaMinutes = 0;          // simulated estimate (distance / configured speed)

    json toJson() const {
        return {{"path", path}, {"roadIds", roadIds}, {"distanceKm", distanceKm}, {"etaMinutes", etaMinutes}};
    }
    static RouteInfo fromJson(const json& j) {
        RouteInfo r;
        if (!j.is_object()) return r;
        r.path = j.value("path", std::vector<std::string>{});
        r.roadIds = j.value("roadIds", std::vector<int>{});
        r.distanceKm = j.value("distanceKm", 0.0);
        r.etaMinutes = j.value("etaMinutes", 0.0);
        return r;
    }
};

class Dispatch {
public:
    Dispatch() = default;
    Dispatch(int id, int emergencyId, int vehicleId, int hospitalId, RouteInfo toScene, RouteInfo toHospital,
             std::string startLocation, std::int64_t now, std::string assignedBy, bool sample = false);

    int id() const noexcept { return id_; }
    std::string code() const { return "DSP-" + std::to_string(id_); }
    int emergencyId() const noexcept { return emergencyId_; }
    int vehicleId() const noexcept { return vehicleId_; }
    int hospitalId() const noexcept { return hospitalId_; }
    DispatchStatus status() const noexcept { return status_; }
    const RouteInfo& sceneRoute() const noexcept { return sceneRoute_; }
    const RouteInfo& hospitalRoute() const noexcept { return hospitalRoute_; }
    const std::string& startLocation() const noexcept { return startLocation_; }
    std::int64_t assignedAt() const noexcept { return assignedAt_; }
    std::int64_t updatedAt() const noexcept { return updatedAt_; }
    std::int64_t completedAt() const noexcept { return completedAt_; }
    const std::string& assignedBy() const noexcept { return assignedBy_; }
    int patientsAdmitted() const noexcept { return patientsAdmitted_; }
    bool isActive() const noexcept {
        return status_ == DispatchStatus::Assigned || status_ == DispatchStatus::OnTheWay;
    }
    bool isSample() const noexcept { return sample_; }

    void markOnTheWay(std::int64_t now);
    void markCompleted(int patientsAdmitted, std::int64_t now);
    void markCancelled(const std::string& reason, std::int64_t now);

    json toJson() const;
    static Dispatch fromJson(const json& j);

private:
    int id_ = 0;
    int emergencyId_ = 0;
    int vehicleId_ = 0;
    int hospitalId_ = 0;
    DispatchStatus status_ = DispatchStatus::Assigned;
    RouteInfo sceneRoute_;
    RouteInfo hospitalRoute_;
    std::string startLocation_;
    std::int64_t assignedAt_ = 0;
    std::int64_t updatedAt_ = 0;
    std::int64_t completedAt_ = 0;
    std::string assignedBy_;
    std::string cancelReason_;
    int patientsAdmitted_ = 0;
    bool sample_ = false;
};

}  // namespace ercs
