#pragma once
// =============================================================================
//  Response vehicle class hierarchy (inheritance + polymorphism)
//
//          ResponseVehicle  (abstract base: common data + workflow)
//           /       |        |
//     Ambulance  FireTruck  PoliceVehicle   (override virtual behaviour)
//
//  Virtual methods give each unit type its own:
//    * canRespondTo()      - which emergency types it is suitable for
//    * defaultSpeedKmh()   - simulated average speed used for ETA estimates
//    * capabilitySummary() - human readable description
//    * extraJson()/applyExtra() - type-specific attributes
//  The dispatcher only talks to ResponseVehicle&; it never switches on type.
// =============================================================================
#include <cstdint>
#include <memory>
#include <string>

#include "core/Errors.hpp"
#include "models/Enums.hpp"

namespace ercs {

struct VehicleDetails {  // common editable fields
    std::string code;          // registration / call sign, e.g. "ISB-AMB-101"
    std::string name;          // display name
    std::string station;       // home station
    std::string locationId;    // current simulated location (graph vertex)
    int capacity = 0;          // seats / patients
    std::string operatorName;
    std::string operatorContact;
};

class ResponseVehicle {
public:
    ResponseVehicle(int id, VehicleDetails details, bool sample);
    virtual ~ResponseVehicle() = default;
    ResponseVehicle(const ResponseVehicle&) = default;
    ResponseVehicle& operator=(const ResponseVehicle&) = default;

    // ---- polymorphic interface ---------------------------------------------
    virtual VehicleType type() const = 0;
    virtual bool canRespondTo(EmergencyType t) const = 0;
    virtual double defaultSpeedKmh() const = 0;
    virtual std::string capabilitySummary() const = 0;
    virtual json extraJson() const = 0;
    // Validates and applies type-specific fields; adds messages to `errors`.
    virtual void applyExtra(const json& input, json& errors) = 0;
    virtual std::unique_ptr<ResponseVehicle> clone() const = 0;

    // ---- common accessors ---------------------------------------------------
    int id() const noexcept { return id_; }
    const VehicleDetails& details() const noexcept { return details_; }
    const std::string& code() const noexcept { return details_.code; }
    const std::string& name() const noexcept { return details_.name; }
    const std::string& locationId() const noexcept { return details_.locationId; }
    VehicleStatus status() const noexcept { return status_; }
    int currentDispatchId() const noexcept { return currentDispatchId_; }
    bool isSample() const noexcept { return sample_; }
    bool isAvailable() const noexcept { return status_ == VehicleStatus::Available; }

    void setDetails(VehicleDetails d) { details_ = std::move(d); }
    void moveTo(const std::string& locationId) { details_.locationId = locationId; }

    // ---- workflow -----------------------------------------------------------
    void dispatch(int dispatchId);   // Available -> Dispatched
    void release();                  // Dispatched -> Available
    void setMaintenance(bool on);    // Available <-> Maintenance

    json toJson() const;  // common fields + extraJson() + virtual info

protected:
    int id_;
    VehicleDetails details_;
    VehicleStatus status_ = VehicleStatus::Available;
    int currentDispatchId_ = 0;
    bool sample_;

    friend std::unique_ptr<ResponseVehicle> vehicleFromJson(const json& j);
};

class Ambulance final : public ResponseVehicle {
public:
    Ambulance(int id, VehicleDetails d, bool sample, std::string lifeSupport = "Advanced")
        : ResponseVehicle(id, std::move(d), sample), lifeSupport_(std::move(lifeSupport)) {}
    VehicleType type() const override { return VehicleType::Ambulance; }
    bool canRespondTo(EmergencyType t) const override { return t == EmergencyType::Medical; }
    double defaultSpeedKmh() const override { return 45.0; }
    std::string capabilitySummary() const override;
    json extraJson() const override { return {{"lifeSupport", lifeSupport_}}; }
    void applyExtra(const json& input, json& errors) override;
    std::unique_ptr<ResponseVehicle> clone() const override { return std::make_unique<Ambulance>(*this); }

private:
    std::string lifeSupport_;  // "Basic" or "Advanced"
};

class FireTruck final : public ResponseVehicle {
public:
    FireTruck(int id, VehicleDetails d, bool sample, int waterLitres = 8000)
        : ResponseVehicle(id, std::move(d), sample), waterLitres_(waterLitres) {}
    VehicleType type() const override { return VehicleType::FireTruck; }
    bool canRespondTo(EmergencyType t) const override { return t == EmergencyType::Fire; }
    double defaultSpeedKmh() const override { return 35.0; }
    std::string capabilitySummary() const override;
    json extraJson() const override { return {{"waterCapacityLitres", waterLitres_}}; }
    void applyExtra(const json& input, json& errors) override;
    std::unique_ptr<ResponseVehicle> clone() const override { return std::make_unique<FireTruck>(*this); }

private:
    int waterLitres_;
};

class PoliceVehicle final : public ResponseVehicle {
public:
    PoliceVehicle(int id, VehicleDetails d, bool sample, std::string unitType = "Patrol")
        : ResponseVehicle(id, std::move(d), sample), unitType_(std::move(unitType)) {}
    VehicleType type() const override { return VehicleType::PoliceVehicle; }
    bool canRespondTo(EmergencyType t) const override { return t == EmergencyType::Police; }
    double defaultSpeedKmh() const override { return 55.0; }
    std::string capabilitySummary() const override;
    json extraJson() const override { return {{"unitType", unitType_}}; }
    void applyExtra(const json& input, json& errors) override;
    std::unique_ptr<ResponseVehicle> clone() const override { return std::make_unique<PoliceVehicle>(*this); }

private:
    std::string unitType_;  // "Patrol" or "Rapid Response"
};

// Factory functions
std::unique_ptr<ResponseVehicle> makeVehicle(VehicleType type, int id, VehicleDetails d, bool sample);
std::unique_ptr<ResponseVehicle> vehicleFromJson(const json& j);  // throws on malformed records
VehicleType requiredVehicleFor(EmergencyType t);

}  // namespace ercs
