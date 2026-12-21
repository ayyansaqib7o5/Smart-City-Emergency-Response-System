#pragma once
// ReportManager - computes dashboard statistics and analytics from the
// stored records (nothing is hard-coded). `source` filters records:
// "all" | "operational" (entered by admins) | "sample" (demonstration data).
#include <cstdint>
#include <string>

#include "services/AuditManager.hpp"
#include "services/CityNetwork.hpp"
#include "services/DispatchManager.hpp"
#include "services/EmergencyManager.hpp"
#include "services/HospitalManager.hpp"
#include "services/VehicleManager.hpp"

namespace ercs {

class ReportManager {
public:
    ReportManager(const EmergencyManager& em, const VehicleManager& vm, const HospitalManager& hm,
                  const DispatchManager& dm, const CityNetwork& city, const AuditManager& audit)
        : em_(em), vm_(vm), hm_(hm), dm_(dm), city_(city), audit_(audit) {}

    json dashboardStats() const;
    json dashboardRecent(std::size_t limit = 6) const;
    json dashboardAnalytics(std::int64_t now) const;

    json overview(const std::string& source) const;
    json emergencyTypes(const std::string& source) const;
    json trends(const std::string& source, int days, std::int64_t now) const;
    json vehicleUtilization(const std::string& source) const;
    json hospitalStats() const;

private:
    bool include(bool isSample, const std::string& source) const {
        return source == "sample" ? isSample : source == "operational" ? !isSample : true;
    }

    const EmergencyManager& em_;
    const VehicleManager& vm_;
    const HospitalManager& hm_;
    const DispatchManager& dm_;
    const CityNetwork& city_;
    const AuditManager& audit_;
};

}  // namespace ercs
