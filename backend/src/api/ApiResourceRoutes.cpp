// REST routes for emergencies, emergency history, vehicles and hospitals.
#include "ApiHelpers.hpp"

namespace ercs {

namespace {
json emergencyView(ControlCenter& cc, const Emergency& e) {
    json j = e.toJson();
    j["locationName"] = cc.city().locationName(e.locationId());
    const ResponseVehicle* v = e.assignedVehicleId() ? cc.vehicles().find(e.assignedVehicleId()) : nullptr;
    j["vehicleCode"] = v ? v->code() : "";
    const Hospital* h = e.hospitalId() ? cc.hospitals().find(e.hospitalId()) : nullptr;
    j["hospitalName"] = h ? h->name() : "";
    return j;
}

json vehicleView(ControlCenter& cc, const ResponseVehicle& v) {
    json j = v.toJson();
    j["locationName"] = cc.city().locationName(v.locationId());
    j["simulatedSpeedKmh"] = cc.settings().speedFor(v.type());
    return j;
}

json hospitalView(ControlCenter& cc, const Hospital& h) {
    json j = h.toJson();
    j["locationName"] = cc.city().locationName(h.locationId());
    return j;
}
}  // namespace

// ============================================================ emergencies
void ApiServer::registerEmergencyRoutes() {
    route("GET", "/api/emergencies", Access::Authenticated, [this](Ctx& c) {
        ListQuery q = api::parseListQuery(c, "createdAt", true);
        ListMeta meta;
        auto items = cc_.emergencies().query(q, meta);
        json out = json::array();
        for (const auto& e : paginate(items, q)) out.push_back(emergencyView(cc_, e));
        json res = meta.toJson(q);
        res["items"] = out;
        return res;
    });

    route("GET", "/api/emergencies/:id", Access::Authenticated, [this](Ctx& c) {
        const Emergency& e = cc_.emergencies().get(c.idParam());
        json dispatches = json::array();
        for (const auto& d : cc_.dispatches().forEmergency(e.id())) dispatches.push_back(cc_.dispatches().enrich(d));
        json timeline = json::array();
        for (const auto& a : cc_.audits().forEntity("emergency", e.id())) timeline.push_back(a.toJson());
        dsa::SearchStats binary;
        long idx = cc_.emergencies().binaryFindIndex(e.id(), binary);
        return json{{"emergency", emergencyView(cc_, e)},
                    {"dispatches", dispatches},
                    {"timeline", timeline},
                    {"lookup",
                     {{"hashTableBucket", cc_.emergencies().table().bucketIndex(e.id())},
                      {"binarySearchIndex", idx},
                      {"binarySearchComparisons", binary.comparisons}}}};
    });

    route("POST", "/api/emergencies", Access::Authenticated, [this](Ctx& c) {
        const Emergency& e = cc_.emergencies().create(c.body, cc_.city(), c.actor(), time::now());
        cc_.undo().push(UndoKind::CreateEmergency, e.id(), json::object(), "Register emergency " + e.code(), c.actor(),
                        time::now());
        cc_.audit(c.actor(), "emergency.create", "emergency", e.id(),
                  "Registered " + toString(e.severity()) + " " + toString(e.type()) + " emergency " + e.code() + " at " +
                      cc_.city().locationName(e.locationId()) + ".");
        cc_.persist({&cc_.emergencies()});
        c.status = 201;
        return json{{"emergency", emergencyView(cc_, e)}};
    });

    route("PUT", "/api/emergencies/:id", Access::Authenticated, [this](Ctx& c) {
        int id = c.idParam();
        EmergencyStatus before = cc_.emergencies().get(id).status();
        const Emergency& e = cc_.emergencies().update(id, c.body, cc_.city(), time::now());
        std::string what = before != e.status() ? "Cancelled emergency " + e.code() + "." : "Updated emergency " + e.code() + ".";
        cc_.audit(c.actor(), before != e.status() ? "emergency.cancel" : "emergency.update", "emergency", id, what);
        cc_.persist({&cc_.emergencies()});
        return json{{"emergency", emergencyView(cc_, e)}};
    });

    route("DELETE", "/api/emergencies/:id", Access::Authenticated, [this](Ctx& c) {
        Emergency removed = cc_.emergencies().remove(c.idParam());
        cc_.undo().push(UndoKind::DeleteEmergency, removed.id(), removed.toJson(), "Delete emergency " + removed.code(),
                        c.actor(), time::now());
        cc_.audit(c.actor(), "emergency.delete", "emergency", removed.id(),
                  "Deleted emergency " + removed.code() + " (" + toString(removed.status()) + ").");
        cc_.persist({&cc_.emergencies()});
        return json{{"message", "Emergency " + removed.code() + " deleted. You can undo this action."}};
    });

    // Emergency history: sequential traversal of the history linked list,
    // then filtering (linear search) and sorting (selected algorithm).
    route("GET", "/api/history", Access::Authenticated, [this](Ctx& c) {
        ListQuery q = api::parseListQuery(c, "completedAt", true);
        std::vector<Emergency> list = cc_.emergencies().historyList();
        std::string needle = toLower(q.q);
        ListMeta meta;
        std::vector<Emergency> filtered;
        if (!needle.empty()) meta.searchMethod = "linear";
        for (const auto& e : list) {
            if (!needle.empty()) {
                ++meta.searchStats.comparisons;
                const ResponseVehicle* v = e.assignedVehicleId() ? cc_.vehicles().find(e.assignedVehicleId()) : nullptr;
                bool hit = toLower(e.code()).find(needle) != std::string::npos ||
                           toLower(e.callerName()).find(needle) != std::string::npos ||
                           toLower(e.locationId()).find(needle) != std::string::npos ||
                           toLower(e.description()).find(needle) != std::string::npos ||
                           (v && toLower(v->code()).find(needle) != std::string::npos);
                if (!hit) continue;
            }
            if (!q.type.empty() && toLower(toString(e.type())) != toLower(q.type)) continue;
            if (!q.severity.empty() && toLower(toString(e.severity())) != toLower(q.severity)) continue;
            if (!q.status.empty() && toLower(toString(e.status())) != toLower(q.status)) continue;
            if (q.source == "sample" && !e.isSample()) continue;
            if (q.source == "operational" && e.isSample()) continue;
            if (q.from > 0 && e.createdAt() < q.from) continue;
            if (q.to > 0 && e.createdAt() > q.to) continue;
            filtered.push_back(e);
        }
        const std::string field = q.sort;
        const bool desc = q.descending;
        meta.sortStats = dsa::sortWith(q.algo, filtered, [&](const Emergency& a, const Emergency& b) {
            return desc ? EmergencyManager::lessBy(field, b, a) : EmergencyManager::lessBy(field, a, b);
        });
        meta.total = filtered.size();
        json items = json::array();
        for (const auto& e : paginate(filtered, q)) {
            json j = emergencyView(cc_, e);
            // Last dispatch (if any) for vehicle information.
            auto ds = cc_.dispatches().forEmergency(e.id());
            if (!ds.empty()) {
                const ResponseVehicle* v = cc_.vehicles().find(ds.front().vehicleId());
                j["vehicleCode"] = v ? v->code() : "Vehicle #" + std::to_string(ds.front().vehicleId());
            }
            items.push_back(j);
        }
        json res = meta.toJson(q);
        res["items"] = items;
        res["historyLength"] = cc_.emergencies().history().size();
        return res;
    });
}

// ============================================================ vehicles
void ApiServer::registerVehicleRoutes() {
    route("GET", "/api/vehicles/rotation", Access::Authenticated, [this](Ctx&) {
        json out = json::object();
        for (int t = 0; t < 3; ++t) {
            VehicleType type = static_cast<VehicleType>(t);
            const auto& cq = cc_.vehicles().rotation(type);
            json order = json::array();
            for (int id : cq.toVector()) {
                const ResponseVehicle* v = cc_.vehicles().find(id);
                order.push_back({{"id", id}, {"code", v ? v->code() : "?"}, {"status", v ? toString(v->status()) : ""}});
            }
            out[toString(type)] = {{"order", order},
                                   {"capacity", cq.capacity()},
                                   {"frontIndex", cq.frontIndex()},
                                   {"rearIndex", cq.rearIndex()}};
        }
        return out;
    });

    route("GET", "/api/vehicles", Access::Authenticated, [this](Ctx& c) {
        ListQuery q = api::parseListQuery(c, "id", false);
        ListMeta meta;
        auto items = cc_.vehicles().query(q, meta);
        json out = json::array();
        for (const auto& v : paginate(items, q)) out.push_back(vehicleView(cc_, *v));
        json res = meta.toJson(q);
        res["items"] = out;
        res["counts"] = {{"Available", cc_.vehicles().countByStatus(VehicleStatus::Available)},
                         {"Dispatched", cc_.vehicles().countByStatus(VehicleStatus::Dispatched)},
                         {"Maintenance", cc_.vehicles().countByStatus(VehicleStatus::Maintenance)}};
        return res;
    });

    route("GET", "/api/vehicles/:id", Access::Authenticated, [this](Ctx& c) {
        const ResponseVehicle& v = cc_.vehicles().get(c.idParam());
        json history = json::array();
        for (const auto& d : cc_.dispatches().forVehicle(v.id())) history.push_back(cc_.dispatches().enrich(d));
        return json{{"vehicle", vehicleView(cc_, v)},
                    {"assignmentHistory", history},
                    {"avl", {{"balanceFactor", cc_.vehicles().tree().balanceFactor(v.id())},
                             {"treeHeight", cc_.vehicles().tree().height()}}}};
    });

    route("POST", "/api/vehicles", Access::Authenticated, [this](Ctx& c) {
        const ResponseVehicle& v = cc_.vehicles().create(c.body, cc_.city(), time::now());
        cc_.undo().push(UndoKind::CreateVehicle, v.id(), json::object(), "Add vehicle " + v.code(), c.actor(), time::now());
        cc_.audit(c.actor(), "vehicle.create", "vehicle", v.id(), "Added " + toString(v.type()) + " " + v.code() + ".");
        cc_.persist({&cc_.vehicles()});
        c.status = 201;
        return json{{"vehicle", vehicleView(cc_, v)}};
    });

    route("PUT", "/api/vehicles/:id", Access::Authenticated, [this](Ctx& c) {
        const ResponseVehicle& v = cc_.vehicles().update(c.idParam(), c.body, cc_.city());
        cc_.audit(c.actor(), "vehicle.update", "vehicle", v.id(),
                  "Updated vehicle " + v.code() + " (" + toString(v.status()) + ").");
        cc_.persist({&cc_.vehicles()});
        return json{{"vehicle", vehicleView(cc_, v)}};
    });

    route("DELETE", "/api/vehicles/:id", Access::Authenticated, [this](Ctx& c) {
        int id = c.idParam();
        json snapshot = cc_.vehicles().remove(id);
        std::string code = snapshot.value("code", "");
        cc_.undo().push(UndoKind::DeleteVehicle, id, snapshot, "Delete vehicle " + code, c.actor(), time::now());
        cc_.audit(c.actor(), "vehicle.delete", "vehicle", id, "Deleted vehicle " + code + ".");
        cc_.persist({&cc_.vehicles()});
        return json{{"message", "Vehicle " + code + " deleted. You can undo this action."}};
    });
}

// ============================================================ hospitals
void ApiServer::registerHospitalRoutes() {
    route("GET", "/api/hospitals", Access::Authenticated, [this](Ctx& c) {
        ListQuery q = api::parseListQuery(c, "id", false);
        ListMeta meta;
        auto items = cc_.hospitals().query(q, meta);
        json out = json::array();
        for (const auto& h : paginate(items, q)) out.push_back(hospitalView(cc_, h));
        json res = meta.toJson(q);
        res["items"] = out;
        return res;
    });

    route("GET", "/api/hospitals/:id", Access::Authenticated, [this](Ctx& c) {
        Hospital& h = cc_.hospitals().get(c.idParam());
        json dispatches = json::array();
        for (const auto& d : cc_.dispatches().list())
            if (d.hospitalId() == h.id()) dispatches.push_back(cc_.dispatches().enrich(d));
        return json{{"hospital", hospitalView(cc_, h)}, {"dispatches", dispatches}};
    });

    route("POST", "/api/hospitals", Access::Authenticated, [this](Ctx& c) {
        const Hospital& h = cc_.hospitals().create(c.body, cc_.city());
        cc_.undo().push(UndoKind::CreateHospital, h.id(), json::object(), "Add hospital " + h.name(), c.actor(), time::now());
        cc_.audit(c.actor(), "hospital.create", "hospital", h.id(), "Added hospital " + h.name() + ".");
        cc_.persist({&cc_.hospitals()});
        c.status = 201;
        return json{{"hospital", hospitalView(cc_, h)}};
    });

    route("PUT", "/api/hospitals/:id", Access::Authenticated, [this](Ctx& c) {
        const Hospital& h = cc_.hospitals().update(c.idParam(), c.body, cc_.city());
        cc_.audit(c.actor(), "hospital.update", "hospital", h.id(), "Updated hospital " + h.name() + ".");
        cc_.persist({&cc_.hospitals()});
        return json{{"hospital", hospitalView(cc_, h)}};
    });

    route("PUT", "/api/hospitals/:id/capacity", Access::Authenticated, [this](Ctx& c) {
        const Hospital& h = cc_.hospitals().setCapacity(c.idParam(), c.body);
        cc_.audit(c.actor(), "hospital.capacity", "hospital", h.id(),
                  "Set available capacity of " + h.name() + " to " + std::to_string(h.availableCapacity()) + ".");
        cc_.persist({&cc_.hospitals()});
        return json{{"hospital", hospitalView(cc_, h)}};
    });

    route("DELETE", "/api/hospitals/:id", Access::Authenticated, [this](Ctx& c) {
        int id = c.idParam();
        if (cc_.dispatches().hospitalHasActiveDispatch(id))
            throw ApiError::conflict("This hospital is the destination of an active dispatch.");
        Hospital removed = cc_.hospitals().remove(id);
        cc_.undo().push(UndoKind::DeleteHospital, id, removed.toJson(), "Delete hospital " + removed.name(), c.actor(),
                        time::now());
        cc_.audit(c.actor(), "hospital.delete", "hospital", id, "Deleted hospital " + removed.name() + ".");
        cc_.persist({&cc_.hospitals()});
        return json{{"message", removed.name() + " deleted. You can undo this action."}};
    });
}

}  // namespace ercs
