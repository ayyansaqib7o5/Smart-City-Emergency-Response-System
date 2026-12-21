#include "services/DispatchManager.hpp"

#include <cmath>

#include "dsa/PriorityQueue.hpp"
#include "dsa/Queue.hpp"
#include "dsa/Sorting.hpp"

namespace ercs {

// ============================================================ SimulationSettings
SimulationSettings::SimulationSettings() {
    // Defaults come from the polymorphic vehicle classes themselves.
    speeds_[0] = Ambulance(0, {}, false).defaultSpeedKmh();
    speeds_[1] = FireTruck(0, {}, false).defaultSpeedKmh();
    speeds_[2] = PoliceVehicle(0, {}, false).defaultSpeedKmh();
}

json SimulationSettings::toJson() const {
    json speeds = json::object();
    for (int t = 0; t < 3; ++t) speeds[toString(static_cast<VehicleType>(t))] = speeds_[t];
    return {{"speeds", speeds}, {"note", "Simulated average speeds used only for ETA estimates."}};
}

void SimulationSettings::update(const json& body) {
    if (!body.contains("speeds") || !body["speeds"].is_object())
        throw ApiError::validation({{"speeds", "Provide speeds for each vehicle type."}});
    json errors = json::object();
    double next[3] = {speeds_[0], speeds_[1], speeds_[2]};
    for (auto it = body["speeds"].begin(); it != body["speeds"].end(); ++it) {
        auto type = parseVehicleType(it.key());
        if (!type) {
            errors[it.key()] = "Unknown vehicle type.";
            continue;
        }
        if (!it.value().is_number() || it.value().get<double>() < 10 || it.value().get<double>() > 120)
            errors[it.key()] = "Speed must be between 10 and 120 km/h.";
        else
            next[static_cast<int>(*type)] = it.value().get<double>();
    }
    if (!errors.empty()) throw ApiError::validation(errors);
    for (int t = 0; t < 3; ++t) speeds_[t] = next[t];
}

void SimulationSettings::deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) {
    if (!data.is_object() || !data.contains("speeds")) return;  // new / empty file: keep defaults
    try {
        update(data);
    } catch (const std::exception&) {
        warnings.push_back("settings.json contained invalid speeds; defaults used.");
    }
}

// ============================================================ DispatchManager
double DispatchManager::etaMinutes(double distanceKm, VehicleType t) const {
    double speed = settings_.speedFor(t);
    double minutes = distanceKm / speed * 60.0;
    return std::round(minutes * 10.0) / 10.0;
}

RouteInfo DispatchManager::makeRoute(const dsa::Graph::PathResult& p, VehicleType t, bool reverse) const {
    RouteInfo r;
    if (!p.found) return r;
    r.path = p.path;
    r.roadIds = p.roadIds;
    if (reverse) {  // path was computed from the emergency outwards
        for (std::size_t i = 0, j = r.path.size(); i + 1 < j; ++i, --j) std::swap(r.path[i], r.path[j - 1]);
        for (std::size_t i = 0, j = r.roadIds.size(); i + 1 < j; ++i, --j) std::swap(r.roadIds[i], r.roadIds[j - 1]);
    }
    r.distanceKm = std::round(p.distance * 100.0) / 100.0;
    r.etaMinutes = etaMinutes(p.distance, t);
    return r;
}

json DispatchManager::recommend(int emergencyId) const {
    const Emergency& e = emergencies_.get(emergencyId);
    json out;
    out["emergency"] = e.toJson();
    out["emergency"]["locationName"] = city_.locationName(e.locationId());
    VehicleType needed = requiredVehicleFor(e.type());
    out["requiredVehicleType"] = toString(needed);
    out["recommendedVehicle"] = nullptr;
    out["recommendedHospital"] = nullptr;
    out["candidates"] = json::array();
    out["hospitalCandidates"] = json::array();
    out["warnings"] = json::array();

    if (!e.isPending()) {
        out["eligible"] = false;
        out["reason"] = e.code() + " is " + toString(e.status()) + "; only Pending emergencies can be dispatched.";
        return out;
    }
    if (!city_.hasLocation(e.locationId())) {
        out["eligible"] = false;
        out["reason"] = "The emergency location is not part of the city network.";
        return out;
    }

    // One Dijkstra run from the emergency gives distances to every location.
    auto dj = city_.dijkstraFrom(e.locationId());

    struct Candidate {
        VehicleManager::VehiclePtr v;
        dsa::Graph::PathResult path;
    };
    std::vector<Candidate> reachable;
    int suitable = 0, busy = 0, unreachable = 0;
    for (const auto& v : vehicles_.all()) {
        if (!v->canRespondTo(e.type())) continue;  // polymorphic suitability check
        ++suitable;
        if (!v->isAvailable()) {
            ++busy;
            continue;
        }
        auto p = city_.pathTo(dj, e.locationId(), v->locationId());
        if (!p.found) {
            ++unreachable;
            continue;
        }
        reachable.push_back({v, p});
    }
    // Nearest first (insertion sort: small, nearly-sorted candidate lists).
    dsa::SortStats s;
    dsa::insertionSort(reachable, [](const Candidate& a, const Candidate& b) {
        return a.path.distance < b.path.distance;
    }, s);

    for (const auto& c : reachable) {
        json cj = c.v->toJson();
        cj["route"] = makeRoute(c.path, c.v->type(), true).toJson();
        cj["locationName"] = city_.locationName(c.v->locationId());
        out["candidates"].push_back(cj);
    }

    if (reachable.empty()) {
        out["eligible"] = false;
        if (suitable == 0) out["reason"] = "No " + toString(needed) + " units are registered in the system.";
        else if (busy == suitable) out["reason"] = "All " + toString(needed) + " units are currently dispatched or in maintenance.";
        else out["reason"] = std::to_string(unreachable) + " available " + toString(needed) +
                             " unit(s) cannot reach " + city_.locationName(e.locationId()) +
                             " because of closed roads.";
    } else {
        // Ties (equal distance) -> round-robin order from the CircularQueue.
        double best = reachable.front().path.distance;
        std::vector<int> tied;
        for (const auto& c : reachable)
            if (std::fabs(c.path.distance - best) < 0.01) tied.push_back(c.v->id());
        int chosen = vehicles_.preferredInRotation(needed, tied);
        for (std::size_t i = 0; i < reachable.size(); ++i) {
            if (reachable[i].v->id() == chosen) {
                out["recommendedVehicle"] = out["candidates"][i];
                break;
            }
        }
        out["tieBrokenByRotation"] = tied.size() > 1;
        out["eligible"] = true;
    }

    if (e.type() == EmergencyType::Medical) {
        std::vector<std::pair<Hospital, dsa::Graph::PathResult>> hs;
        for (const auto& h : hospitals_.all()) {
            if (!h.canAdmit()) continue;
            auto p = city_.pathTo(dj, e.locationId(), h.locationId());
            if (p.found) hs.push_back({h, p});
        }
        dsa::insertionSort(hs, [](const auto& a, const auto& b) { return a.second.distance < b.second.distance; }, s);
        for (std::size_t i = 0; i < hs.size() && i < 5; ++i) {
            json hj = hs[i].first.toJson();
            hj["route"] = makeRoute(hs[i].second, VehicleType::Ambulance, false).toJson();
            hj["locationName"] = city_.locationName(hs[i].first.locationId());
            out["hospitalCandidates"].push_back(hj);
        }
        if (!hs.empty()) out["recommendedHospital"] = out["hospitalCandidates"][0];
        else out["warnings"].push_back("No reachable hospital with free capacity. The ambulance can still be dispatched.");
    }
    return out;
}

const Dispatch& DispatchManager::assign(int emergencyId, int vehicleId, int hospitalId, const std::string& actor,
                                        std::int64_t now, bool sample) {
    // All checks happen before any state changes, under the caller's lock,
    // so two concurrent requests can never assign the same vehicle.
    Emergency& e = emergencies_.get(emergencyId);
    if (!e.isPending())
        throw ApiError::conflict(e.code() + " is " + toString(e.status()) + "; it cannot be dispatched again.");
    ResponseVehicle& v = vehicles_.get(vehicleId);
    if (!v.canRespondTo(e.type()))
        throw ApiError::validation({{"vehicleId", "A " + toString(v.type()) + " cannot respond to a " +
                                                  toString(e.type()) + " emergency."}});
    if (!v.isAvailable())
        throw ApiError::conflict(v.code() + " is " + toString(v.status()) + " and cannot be assigned.");
    if (!city_.hasLocation(e.locationId()))
        throw ApiError::conflict("The emergency location is not part of the city network.");

    auto dj = city_.dijkstraFrom(e.locationId());
    auto scenePath = city_.pathTo(dj, e.locationId(), v.locationId());
    if (!scenePath.found)
        throw ApiError::conflict("No open road connects " + city_.locationName(v.locationId()) + " to " +
                                 city_.locationName(e.locationId()) + ".");

    RouteInfo hospitalRoute;
    int chosenHospital = 0;
    if (hospitalId != 0) {
        if (e.type() != EmergencyType::Medical)
            throw ApiError::validation({{"hospitalId", "Hospitals are only assigned to medical emergencies."}});
        if (hospitalId < 0) {  // automatic: nearest admitting hospital
            double best = dsa::Graph::kInfinity;
            for (const auto& h : hospitals_.all()) {
                if (!h.canAdmit()) continue;
                auto p = city_.pathTo(dj, e.locationId(), h.locationId());
                if (p.found && p.distance < best) {
                    best = p.distance;
                    chosenHospital = h.id();
                    hospitalRoute = makeRoute(p, v.type(), false);
                }
            }
        } else {
            Hospital& h = hospitals_.get(hospitalId);
            if (!h.canAdmit()) throw ApiError::conflict(h.name() + " is not admitting patients (closed or full).");
            auto p = city_.pathTo(dj, e.locationId(), h.locationId());
            if (!p.found) throw ApiError::conflict(h.name() + " is not reachable from the emergency location.");
            chosenHospital = h.id();
            hospitalRoute = makeRoute(p, v.type(), false);
        }
    }

    Dispatch d(nextId_++, e.id(), v.id(), chosenHospital, makeRoute(scenePath, v.type(), true), hospitalRoute,
               v.locationId(), now, actor, sample);
    int dispatchId = d.id();
    e.markAssigned(v.id(), dispatchId, chosenHospital, now);  // Emergency: Pending -> Assigned
    v.dispatch(dispatchId);                                    // Vehicle: Available -> Dispatched
    vehicles_.advanceRotation(v.type(), v.id());               // round robin: served unit to rear
    records_.insertBack(std::move(d));
    return records_.back();
}

Dispatch& DispatchManager::get(int id) {
    Dispatch* d = records_.find([&](const Dispatch& x) { return x.id() == id; });
    if (!d) throw ApiError::notFound("Dispatch DSP-" + std::to_string(id));
    return *d;
}

const Dispatch* DispatchManager::find(int id) const {
    return records_.find([&](const Dispatch& x) { return x.id() == id; });
}

const Dispatch& DispatchManager::markOnTheWay(int dispatchId, std::int64_t now) {
    Dispatch& d = get(dispatchId);
    Emergency& e = emergencies_.get(d.emergencyId());
    if (d.status() != DispatchStatus::Assigned)
        throw ApiError::conflict(d.code() + " is " + toString(d.status()) + ".");
    e.markOnTheWay(now);
    d.markOnTheWay(now);
    return d;
}

const Dispatch& DispatchManager::complete(int dispatchId, int patientsAdmitted, std::int64_t now) {
    Dispatch& d = get(dispatchId);
    if (!d.isActive()) throw ApiError::conflict(d.code() + " is already " + toString(d.status()) + ".");
    Emergency& e = emergencies_.get(d.emergencyId());
    int admitted = 0;
    std::string finalLocation = e.locationId();
    if (d.hospitalId() > 0) {
        if (Hospital* h = hospitals_.find(d.hospitalId())) {
            int requested = patientsAdmitted < 0 ? e.peopleAffected() : patientsAdmitted;
            if (requested > e.peopleAffected())
                throw ApiError::validation({{"patientsAdmitted", "Cannot admit more patients than people affected (" +
                                                                     std::to_string(e.peopleAffected()) + ")."}});
            if (h->status() == HospitalStatus::Operational) admitted = h->admit(requested);
            finalLocation = h->locationId();  // ambulance ends at the hospital
        }
    }
    e.markCompleted(now);
    emergencies_.addToHistory(e.id());
    d.markCompleted(admitted, now);
    if (ResponseVehicle* v = vehicles_.find(d.vehicleId())) {
        v->release();
        if (city_.hasLocation(finalLocation)) v->moveTo(finalLocation);
    }
    return d;
}

const Dispatch& DispatchManager::cancel(int dispatchId, const std::string& reason, bool requeue, std::int64_t now) {
    Dispatch& d = get(dispatchId);
    if (!d.isActive()) throw ApiError::conflict(d.code() + " is already " + toString(d.status()) + ".");
    Emergency& e = emergencies_.get(d.emergencyId());
    if (requeue) e.returnToPending(now);  // back into the triage queues
    else {
        e.markCancelled(reason, now);
        emergencies_.addToHistory(e.id());
    }
    d.markCancelled(reason, now);
    if (ResponseVehicle* v = vehicles_.find(d.vehicleId())) v->release();  // stays at its start location
    return d;
}

std::vector<Dispatch> DispatchManager::list(const std::string& statusFilter) const {
    std::vector<Dispatch> out;
    records_.forEach([&](const Dispatch& d) {
        if (statusFilter.empty() || statusFilter == "all" ||
            (statusFilter == "active" && d.isActive()) || toString(d.status()) == statusFilter)
            out.push_back(d);
    });
    // newest first
    for (std::size_t i = 0, j = out.size(); i + 1 < j; ++i, --j) std::swap(out[i], out[j - 1]);
    return out;
}

std::vector<Dispatch> DispatchManager::forVehicle(int vehicleId) const {
    std::vector<Dispatch> out;
    for (const auto& d : list())
        if (d.vehicleId() == vehicleId) out.push_back(d);
    return out;
}

std::vector<Dispatch> DispatchManager::forEmergency(int emergencyId) const {
    std::vector<Dispatch> out;
    for (const auto& d : list())
        if (d.emergencyId() == emergencyId) out.push_back(d);
    return out;
}

bool DispatchManager::hospitalHasActiveDispatch(int hospitalId) const {
    return records_.find([&](const Dispatch& d) { return d.isActive() && d.hospitalId() == hospitalId; }) != nullptr;
}

json DispatchManager::enrich(const Dispatch& d) const {
    json j = d.toJson();
    if (const Emergency* e = emergencies_.find(d.emergencyId())) {
        j["emergency"] = {{"id", e->id()},           {"code", e->code()},         {"type", toString(e->type())},
                          {"severity", toString(e->severity())}, {"status", toString(e->status())},
                          {"location", e->locationId()}, {"locationName", city_.locationName(e->locationId())},
                          {"callerName", e->callerName()}, {"peopleAffected", e->peopleAffected()},
                          {"createdAt", e->createdAt()}};
    } else {
        j["emergency"] = nullptr;
    }
    if (const ResponseVehicle* v = vehicles_.find(d.vehicleId()))
        j["vehicle"] = {{"id", v->id()}, {"code", v->code()}, {"name", v->name()}, {"type", toString(v->type())},
                        {"location", v->locationId()}};
    else
        j["vehicle"] = nullptr;
    if (const Hospital* h = d.hospitalId() ? hospitals_.find(d.hospitalId()) : nullptr)
        j["hospital"] = {{"id", h->id()}, {"name", h->name()}, {"location", h->locationId()},
                         {"locationName", city_.locationName(h->locationId())}};
    else
        j["hospital"] = nullptr;
    j["startLocationName"] = city_.locationName(d.startLocation());
    return j;
}

json DispatchManager::queues() const {
    std::vector<Emergency> pending;
    for (const auto& e : emergencies_.all())
        if (e.isPending()) pending.push_back(e);

    auto summary = [&](const Emergency& e) {
        return json{{"id", e.id()},
                    {"code", e.code()},
                    {"type", toString(e.type())},
                    {"severity", toString(e.severity())},
                    {"location", e.locationId()},
                    {"locationName", city_.locationName(e.locationId())},
                    {"peopleAffected", e.peopleAffected()},
                    {"callerName", e.callerName()},
                    {"description", e.description()},
                    {"createdAt", e.createdAt()}};
    };

    // Priority queue: built in O(n) with heapify, served by extractTop.
    dsa::PriorityQueue<Emergency, EmergencyPriority> pq(pending);
    json heap = json::array();
    for (const auto& e : pq.raw()) heap.push_back(e.code());
    json priority = json::array();
    int rank = 1;
    for (const auto& e : pq.drainCopy()) {
        json s = summary(e);
        s["rank"] = rank++;
        priority.push_back(s);
    }

    // FIFO queue: arrival (registration) order.
    std::vector<Emergency> byArrival = pending;
    dsa::SortStats st;
    dsa::mergeSort(byArrival, [](const Emergency& a, const Emergency& b) {
        return a.createdAt() != b.createdAt() ? a.createdAt() < b.createdAt() : a.id() < b.id();
    }, st);
    dsa::Queue<Emergency> fifo;
    for (const auto& e : byArrival) fifo.enqueue(e);
    json fifoJson = json::array();
    int pos = 1;
    while (!fifo.isEmpty()) {
        json s = summary(fifo.dequeue());
        s["position"] = pos++;
        fifoJson.push_back(s);
    }
    return {{"priority", priority}, {"fifo", fifoJson}, {"heapArray", heap}, {"pendingCount", pending.size()}};
}

std::vector<std::string> DispatchManager::reconcile() {
    std::vector<std::string> notes;
    std::int64_t now = 0;
    records_.forEachMutable([&](Dispatch& d) {
        if (!d.isActive()) return;
        Emergency* e = emergencies_.find(d.emergencyId());
        ResponseVehicle* v = vehicles_.find(d.vehicleId());
        bool emergencyOk = e && e->isActive() && e->dispatchId() == d.id();
        bool vehicleOk = v && v->status() == VehicleStatus::Dispatched && v->currentDispatchId() == d.id();
        if (emergencyOk && vehicleOk) return;
        now = d.updatedAt();
        d.markCancelled("Automatically cancelled: inconsistent records detected at startup", d.updatedAt());
        if (e && e->isActive() && e->dispatchId() == d.id()) e->returnToPending(now);
        if (v && v->currentDispatchId() == d.id()) v->release();
        notes.push_back(d.code() + " was inconsistent and has been cancelled.");
    });
    for (const auto& vp : vehicles_.all()) {
        if (vp->status() != VehicleStatus::Dispatched) continue;
        const Dispatch* d = find(vp->currentDispatchId());
        if (!d || !d->isActive() || d->vehicleId() != vp->id()) {
            vp->release();
            notes.push_back(vp->code() + " was marked Dispatched without an active dispatch; released.");
        }
    }
    for (const auto& snapshot : emergencies_.all()) {
        if (!snapshot.isActive()) continue;
        const Dispatch* d = find(snapshot.dispatchId());
        if (!d || !d->isActive() || d->emergencyId() != snapshot.id()) {
            emergencies_.get(snapshot.id()).returnToPending(snapshot.updatedAt());
            notes.push_back(snapshot.code() + " had no active dispatch; returned to Pending.");
        }
    }
    return notes;
}

json DispatchManager::serialize(const std::string&) const {
    json records = json::array();
    records_.forEach([&](const Dispatch& d) { records.push_back(d.toJson()); });
    return makeEnvelope(nextId_, records);
}

void DispatchManager::deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) {
    records_.clear();
    nextId_ = data.value("nextId", 5001);
    if (!data.contains("records") || !data["records"].is_array()) return;
    for (const auto& r : data["records"]) {
        try {
            Dispatch d = Dispatch::fromJson(r);
            if (find(d.id())) {
                warnings.push_back("Duplicate dispatch skipped: " + d.code());
                continue;
            }
            if (d.id() >= nextId_) nextId_ = d.id() + 1;
            records_.insertBack(std::move(d));
        } catch (const std::exception&) {
            warnings.push_back("Skipped a malformed dispatch record.");
        }
    }
}

}  // namespace ercs
