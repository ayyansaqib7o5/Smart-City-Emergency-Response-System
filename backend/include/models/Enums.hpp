#pragma once
// Domain enumerations with string conversion (JSON uses the display strings).
#include <optional>
#include <string>
#include <vector>

namespace ercs {

enum class EmergencyType { Medical, Fire, Police };
enum class Severity { Critical, High, Medium, Low };  // declaration order = priority order
enum class EmergencyStatus { Pending, Assigned, OnTheWay, Completed, Cancelled };
enum class VehicleType { Ambulance, FireTruck, PoliceVehicle };
enum class VehicleStatus { Available, Dispatched, Maintenance };
enum class HospitalStatus { Operational, Closed };
enum class DispatchStatus { Assigned, OnTheWay, Completed, Cancelled };

std::string toString(EmergencyType v);
std::string toString(Severity v);
std::string toString(EmergencyStatus v);
std::string toString(VehicleType v);
std::string toString(VehicleStatus v);
std::string toString(HospitalStatus v);
std::string toString(DispatchStatus v);

std::optional<EmergencyType> parseEmergencyType(const std::string& s);
std::optional<Severity> parseSeverity(const std::string& s);
std::optional<EmergencyStatus> parseEmergencyStatus(const std::string& s);
std::optional<VehicleType> parseVehicleType(const std::string& s);
std::optional<VehicleStatus> parseVehicleStatus(const std::string& s);
std::optional<HospitalStatus> parseHospitalStatus(const std::string& s);
std::optional<DispatchStatus> parseDispatchStatus(const std::string& s);

// 0 = Critical (highest priority) ... 3 = Low
inline int severityRank(Severity s) { return static_cast<int>(s); }
inline bool isActiveStatus(EmergencyStatus s) {
    return s == EmergencyStatus::Assigned || s == EmergencyStatus::OnTheWay;
}
inline bool isClosedStatus(EmergencyStatus s) {
    return s == EmergencyStatus::Completed || s == EmergencyStatus::Cancelled;
}
// Order used when sorting by status (workflow order).
inline int statusRank(EmergencyStatus s) { return static_cast<int>(s); }

std::vector<std::string> allEmergencyTypes();
std::vector<std::string> allSeverities();
std::vector<std::string> allEmergencyStatuses();
std::vector<std::string> allVehicleTypes();
std::vector<std::string> allVehicleStatuses();

}  // namespace ercs
