#include "models/Enums.hpp"

#include "core/Validation.hpp"

namespace ercs {

namespace {
template <typename E, std::size_t N>
std::optional<E> parseFrom(const std::string& s, const std::pair<const char*, E> (&table)[N]) {
    std::string key = toLower(trim(s));
    for (const auto& [name, value] : table)
        if (key == toLower(name)) return value;
    return std::nullopt;
}

const std::pair<const char*, EmergencyType> kTypes[] = {
    {"Medical", EmergencyType::Medical}, {"Fire", EmergencyType::Fire}, {"Police", EmergencyType::Police}};
const std::pair<const char*, Severity> kSeverities[] = {
    {"Critical", Severity::Critical}, {"High", Severity::High}, {"Medium", Severity::Medium}, {"Low", Severity::Low}};
const std::pair<const char*, EmergencyStatus> kStatuses[] = {{"Pending", EmergencyStatus::Pending},
                                                             {"Assigned", EmergencyStatus::Assigned},
                                                             {"On The Way", EmergencyStatus::OnTheWay},
                                                             {"Completed", EmergencyStatus::Completed},
                                                             {"Cancelled", EmergencyStatus::Cancelled}};
const std::pair<const char*, VehicleType> kVehicleTypes[] = {{"Ambulance", VehicleType::Ambulance},
                                                             {"Fire Truck", VehicleType::FireTruck},
                                                             {"Police Vehicle", VehicleType::PoliceVehicle}};
const std::pair<const char*, VehicleStatus> kVehicleStatuses[] = {{"Available", VehicleStatus::Available},
                                                                  {"Dispatched", VehicleStatus::Dispatched},
                                                                  {"Maintenance", VehicleStatus::Maintenance}};
const std::pair<const char*, HospitalStatus> kHospitalStatuses[] = {{"Operational", HospitalStatus::Operational},
                                                                    {"Closed", HospitalStatus::Closed}};
const std::pair<const char*, DispatchStatus> kDispatchStatuses[] = {{"Assigned", DispatchStatus::Assigned},
                                                                    {"On The Way", DispatchStatus::OnTheWay},
                                                                    {"Completed", DispatchStatus::Completed},
                                                                    {"Cancelled", DispatchStatus::Cancelled}};

template <typename E, std::size_t N>
std::string nameOf(E v, const std::pair<const char*, E> (&table)[N]) {
    for (const auto& [name, value] : table)
        if (value == v) return name;
    return "Unknown";
}
template <typename E, std::size_t N>
std::vector<std::string> namesOf(const std::pair<const char*, E> (&table)[N]) {
    std::vector<std::string> out;
    for (const auto& entry : table) out.push_back(entry.first);
    return out;
}
}  // namespace

std::string toString(EmergencyType v) { return nameOf(v, kTypes); }
std::string toString(Severity v) { return nameOf(v, kSeverities); }
std::string toString(EmergencyStatus v) { return nameOf(v, kStatuses); }
std::string toString(VehicleType v) { return nameOf(v, kVehicleTypes); }
std::string toString(VehicleStatus v) { return nameOf(v, kVehicleStatuses); }
std::string toString(HospitalStatus v) { return nameOf(v, kHospitalStatuses); }
std::string toString(DispatchStatus v) { return nameOf(v, kDispatchStatuses); }

std::optional<EmergencyType> parseEmergencyType(const std::string& s) { return parseFrom(s, kTypes); }
std::optional<Severity> parseSeverity(const std::string& s) { return parseFrom(s, kSeverities); }
std::optional<EmergencyStatus> parseEmergencyStatus(const std::string& s) { return parseFrom(s, kStatuses); }
std::optional<VehicleType> parseVehicleType(const std::string& s) { return parseFrom(s, kVehicleTypes); }
std::optional<VehicleStatus> parseVehicleStatus(const std::string& s) { return parseFrom(s, kVehicleStatuses); }
std::optional<HospitalStatus> parseHospitalStatus(const std::string& s) { return parseFrom(s, kHospitalStatuses); }
std::optional<DispatchStatus> parseDispatchStatus(const std::string& s) { return parseFrom(s, kDispatchStatuses); }

std::vector<std::string> allEmergencyTypes() { return namesOf(kTypes); }
std::vector<std::string> allSeverities() { return namesOf(kSeverities); }
std::vector<std::string> allEmergencyStatuses() { return namesOf(kStatuses); }
std::vector<std::string> allVehicleTypes() { return namesOf(kVehicleTypes); }
std::vector<std::string> allVehicleStatuses() { return namesOf(kVehicleStatuses); }

}  // namespace ercs
