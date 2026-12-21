#pragma once
// =============================================================================
//  DispatchManager - the dispatch workflow
//
//  records_  dsa::LinkedList<Dispatch>  master store in chronological order
//
//  Recommendation (never dispatches by itself - an admin must confirm):
//    1. Emergency must be Pending.
//    2. Candidate vehicles = Available units whose canRespondTo() (virtual)
//       accepts the emergency type.
//    3. ONE Dijkstra run from the emergency location gives the road distance
//       to every vehicle and hospital location (graph is undirected).
//    4. Nearest reachable vehicle wins; ties are broken by the vehicle type's
//       round-robin CircularQueue.
//    5. Medical emergencies also get the nearest reachable Operational
//       hospital with free capacity.
//    ETA = distance / configured simulated speed (clearly an estimate).
//
//  Triage queues (rebuilt from the current pending set on every request):
//    dsa::PriorityQueue (binary heap): Critical > High > Medium > Low,
//                                       then earlier registration first.
//    dsa::Queue (FIFO): arrival order.
// =============================================================================
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "dsa/LinkedList.hpp"
#include "models/Dispatch.hpp"
#include "services/CityNetwork.hpp"
#include "services/EmergencyManager.hpp"
#include "services/HospitalManager.hpp"
#include "services/Persistable.hpp"
#include "services/VehicleManager.hpp"

namespace ercs {

// Simulated average speeds per vehicle type (configurable in Settings).
class SimulationSettings : public Persistable {
public:
    SimulationSettings();
    double speedFor(VehicleType t) const { return speeds_[static_cast<int>(t)]; }
    void update(const json& body);
    json toJson() const;

    std::vector<std::string> storageNames() const override { return {"settings"}; }
    json serialize(const std::string&) const override { return toJson(); }
    void deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) override;

private:
    double speeds_[3];
};

// Ordering used by the triage priority queue.
struct EmergencyPriority {
    bool operator()(const Emergency& a, const Emergency& b) const {
        if (a.severity() != b.severity()) return severityRank(a.severity()) < severityRank(b.severity());
        if (a.createdAt() != b.createdAt()) return a.createdAt() < b.createdAt();
        return a.id() < b.id();
    }
};

class DispatchManager : public Persistable {
public:
    DispatchManager(EmergencyManager& em, VehicleManager& vm, HospitalManager& hm, CityNetwork& city,
                    const SimulationSettings& settings)
        : emergencies_(em), vehicles_(vm), hospitals_(hm), city_(city), settings_(settings) {}

    json recommend(int emergencyId) const;
    // hospitalId: -1 = use recommended hospital (medical), 0 = none, >0 = specific
    const Dispatch& assign(int emergencyId, int vehicleId, int hospitalId, const std::string& actor, std::int64_t now,
                           bool sample = false);
    const Dispatch& markOnTheWay(int dispatchId, std::int64_t now);
    const Dispatch& complete(int dispatchId, int patientsAdmitted, std::int64_t now);
    const Dispatch& cancel(int dispatchId, const std::string& reason, bool requeue, std::int64_t now);

    const Dispatch* find(int id) const;
    Dispatch& get(int id);
    std::vector<Dispatch> list(const std::string& statusFilter = "") const;  // newest first
    std::vector<Dispatch> forVehicle(int vehicleId) const;
    std::vector<Dispatch> forEmergency(int emergencyId) const;
    bool hospitalHasActiveDispatch(int hospitalId) const;
    std::size_t size() const { return records_.size(); }
    const dsa::LinkedList<Dispatch>& records() const { return records_; }

    json queues() const;               // priority order + FIFO order + raw heap
    double etaMinutes(double distanceKm, VehicleType t) const;
    json enrich(const Dispatch& d) const;  // dispatch + emergency/vehicle/hospital summaries

    // Repairs inconsistent states after loading files (e.g. a vehicle marked
    // Dispatched with no active dispatch). Returns human readable notes.
    std::vector<std::string> reconcile();

    std::vector<std::string> storageNames() const override { return {"dispatches"}; }
    json serialize(const std::string&) const override;
    void deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) override;

private:
    RouteInfo makeRoute(const dsa::Graph::PathResult& p, VehicleType t, bool reverse) const;

    EmergencyManager& emergencies_;
    VehicleManager& vehicles_;
    HospitalManager& hospitals_;
    CityNetwork& city_;
    const SimulationSettings& settings_;
    dsa::LinkedList<Dispatch> records_;
    int nextId_ = 5001;
};

}  // namespace ercs
