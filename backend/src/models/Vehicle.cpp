#include "models/Vehicle.hpp"

#include "core/Validation.hpp"

namespace ercs {

ResponseVehicle::ResponseVehicle(int id, VehicleDetails details, bool sample)
    : id_(id), details_(std::move(details)), sample_(sample) {}

void ResponseVehicle::dispatch(int dispatchId) {
    if (status_ == VehicleStatus::Dispatched)
        throw ApiError::conflict(details_.code + " is already dispatched to another emergency.");
    if (status_ == VehicleStatus::Maintenance)
        throw ApiError::conflict(details_.code + " is under maintenance and cannot be dispatched.");
    status_ = VehicleStatus::Dispatched;
    currentDispatchId_ = dispatchId;
}

void ResponseVehicle::release() {
    status_ = VehicleStatus::Available;
    currentDispatchId_ = 0;
}

void ResponseVehicle::setMaintenance(bool on) {
    if (status_ == VehicleStatus::Dispatched)
        throw ApiError::conflict(details_.code + " is on an active dispatch; complete or cancel it first.");
    status_ = on ? VehicleStatus::Maintenance : VehicleStatus::Available;
}

json ResponseVehicle::toJson() const {
    json j{{"id", id_},
           {"code", details_.code},
           {"name", details_.name},
           {"type", toString(type())},
           {"station", details_.station},
           {"location", details_.locationId},
           {"status", toString(status_)},
           {"capacity", details_.capacity},
           {"operatorName", details_.operatorName},
           {"operatorContact", details_.operatorContact},
           {"currentDispatchId", currentDispatchId_},
           {"speedKmh", defaultSpeedKmh()},
           {"capabilities", capabilitySummary()},
           {"sample", sample_}};
    j["extra"] = extraJson();
    return j;
}

// ---- Ambulance ----------------------------------------------------------------
std::string Ambulance::capabilitySummary() const {
    return lifeSupport_ + " life support, up to " + std::to_string(details_.capacity) + " patient(s)";
}
void Ambulance::applyExtra(const json& input, json& errors) {
    if (!input.contains("lifeSupport") || input["lifeSupport"].is_null()) return;
    std::string v = input["lifeSupport"].is_string() ? trim(input["lifeSupport"].get<std::string>()) : "";
    if (v != "Basic" && v != "Advanced") errors["lifeSupport"] = "Life support must be Basic or Advanced.";
    else lifeSupport_ = v;
}

// ---- FireTruck ----------------------------------------------------------------
std::string FireTruck::capabilitySummary() const {
    return std::to_string(waterLitres_) + " L water tank, crew of " + std::to_string(details_.capacity);
}
void FireTruck::applyExtra(const json& input, json& errors) {
    if (!input.contains("waterCapacityLitres") || input["waterCapacityLitres"].is_null()) return;
    InputReader r(input);
    auto v = r.integer("waterCapacityLitres", true, 500, 50000, "Water capacity");
    if (!v) errors["waterCapacityLitres"] = "Water capacity must be between 500 and 50000 litres.";
    else waterLitres_ = static_cast<int>(*v);
}

// ---- PoliceVehicle --------------------------------------------------------------
std::string PoliceVehicle::capabilitySummary() const {
    return unitType_ + " unit, " + std::to_string(details_.capacity) + " officer(s)";
}
void PoliceVehicle::applyExtra(const json& input, json& errors) {
    if (!input.contains("unitType") || input["unitType"].is_null()) return;
    std::string v = input["unitType"].is_string() ? trim(input["unitType"].get<std::string>()) : "";
    if (v != "Patrol" && v != "Rapid Response") errors["unitType"] = "Unit type must be Patrol or Rapid Response.";
    else unitType_ = v;
}

// ---- factories ------------------------------------------------------------------
std::unique_ptr<ResponseVehicle> makeVehicle(VehicleType type, int id, VehicleDetails d, bool sample) {
    switch (type) {
        case VehicleType::Ambulance: return std::make_unique<Ambulance>(id, std::move(d), sample);
        case VehicleType::FireTruck: return std::make_unique<FireTruck>(id, std::move(d), sample);
        case VehicleType::PoliceVehicle: return std::make_unique<PoliceVehicle>(id, std::move(d), sample);
    }
    return nullptr;
}

std::unique_ptr<ResponseVehicle> vehicleFromJson(const json& j) {
    auto type = parseVehicleType(j.at("type").get<std::string>());
    auto status = parseVehicleStatus(j.value("status", "Available"));
    int id = j.at("id").get<int>();
    if (!type || !status || id <= 0) throw std::runtime_error("invalid vehicle record");
    VehicleDetails d;
    d.code = j.at("code").get<std::string>();
    d.name = j.value("name", d.code);
    d.station = j.value("station", "");
    d.locationId = j.at("location").get<std::string>();
    d.capacity = j.value("capacity", 0);
    d.operatorName = j.value("operatorName", "");
    d.operatorContact = j.value("operatorContact", "");
    auto v = makeVehicle(*type, id, std::move(d), j.value("sample", false));
    json ignored = json::object();
    if (j.contains("extra") && j["extra"].is_object()) v->applyExtra(j["extra"], ignored);
    v->status_ = *status;
    v->currentDispatchId_ = j.value("currentDispatchId", 0);
    return v;
}

VehicleType requiredVehicleFor(EmergencyType t) {
    switch (t) {
        case EmergencyType::Medical: return VehicleType::Ambulance;
        case EmergencyType::Fire: return VehicleType::FireTruck;
        case EmergencyType::Police: return VehicleType::PoliceVehicle;
    }
    return VehicleType::Ambulance;
}

}  // namespace ercs
