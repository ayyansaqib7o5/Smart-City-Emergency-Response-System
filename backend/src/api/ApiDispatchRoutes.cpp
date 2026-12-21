// REST routes for the dispatch workflow and the city road network.
#include <cmath>

#include "ApiHelpers.hpp"

namespace ercs {

void ApiServer::registerDispatchRoutes() {
    route("GET", "/api/dispatches/queue", Access::Authenticated, [this](Ctx&) { return cc_.dispatches().queues(); });

    route("GET", "/api/dispatches/recommend/:id", Access::Authenticated, [this](Ctx& c) {
        return cc_.dispatches().recommend(c.idParam());
    });

    route("GET", "/api/dispatches", Access::Authenticated, [this](Ctx& c) {
        std::string status = c.query("status", "all");
        json items = json::array();
        for (const auto& d : cc_.dispatches().list(status)) items.push_back(cc_.dispatches().enrich(d));
        return json{{"items", items}, {"total", items.size()}};
    });

    route("GET", "/api/dispatches/:id", Access::Authenticated, [this](Ctx& c) {
        return json{{"dispatch", cc_.dispatches().enrich(cc_.dispatches().get(c.idParam()))}};
    });

    route("POST", "/api/dispatches/assign", Access::Authenticated, [this](Ctx& c) {
        InputReader in(c.body);
        auto emergencyId = in.integer("emergencyId", true, 1, 1000000000, "Emergency");
        auto vehicleId = in.integer("vehicleId", true, 1, 1000000000, "Vehicle");
        auto hospitalId = in.integer("hospitalId", false, -1, 1000000000, "Hospital");
        in.throwIfErrors();
        int hid;
        if (c.body.contains("hospitalId") && c.body["hospitalId"].is_null()) hid = 0;
        else if (hospitalId) hid = static_cast<int>(*hospitalId);
        else {
            const Emergency& e = cc_.emergencies().get(static_cast<int>(*emergencyId));
            hid = e.type() == EmergencyType::Medical ? -1 : 0;  // default: nearest hospital for medical
        }
        const Dispatch& d = cc_.dispatches().assign(static_cast<int>(*emergencyId), static_cast<int>(*vehicleId), hid,
                                                    c.actor(), time::now());
        cc_.undo().forget(UndoKind::CreateEmergency, d.emergencyId());
        json view = cc_.dispatches().enrich(d);
        cc_.audit(c.actor(), "dispatch.assign", "emergency", d.emergencyId(),
                  "Dispatched " + view["vehicle"].value("code", std::string()) + " to " +
                      view["emergency"].value("code", std::string()) + " (" + d.code() + ", " +
                      std::to_string(d.sceneRoute().distanceKm).substr(0, 4) + " km).");
        cc_.persist({&cc_.emergencies(), &cc_.vehicles(), &cc_.dispatches()});
        c.status = 201;
        return json{{"dispatch", view}};
    });

    route("PUT", "/api/dispatches/:id/status", Access::Authenticated, [this](Ctx& c) {
        int id = c.idParam();
        auto status = parseDispatchStatus(c.body.value("status", ""));
        if (!status || *status != DispatchStatus::OnTheWay)
            throw ApiError::validation({{"status", "Use status \"On The Way\" here; use complete / cancel for the other transitions."}});
        const Dispatch& d = cc_.dispatches().markOnTheWay(id, time::now());
        cc_.audit(c.actor(), "dispatch.on_the_way", "emergency", d.emergencyId(), d.code() + " is on the way.");
        cc_.persist({&cc_.emergencies(), &cc_.dispatches()});
        return json{{"dispatch", cc_.dispatches().enrich(d)}};
    });

    route("POST", "/api/dispatches/:id/complete", Access::Authenticated, [this](Ctx& c) {
        int id = c.idParam();
        InputReader in(c.body);
        auto patients = in.integer("patientsAdmitted", false, 0, 10000, "Patients admitted");
        in.throwIfErrors();
        const Dispatch& d = cc_.dispatches().complete(id, patients ? static_cast<int>(*patients) : -1, time::now());
        std::string extra = d.hospitalId() ? " " + std::to_string(d.patientsAdmitted()) + " patient(s) admitted." : "";
        cc_.audit(c.actor(), "dispatch.complete", "emergency", d.emergencyId(), d.code() + " completed." + extra);
        cc_.persist({&cc_.emergencies(), &cc_.vehicles(), &cc_.dispatches(), &cc_.hospitals()});
        return json{{"dispatch", cc_.dispatches().enrich(d)}};
    });

    route("POST", "/api/dispatches/:id/cancel", Access::Authenticated, [this](Ctx& c) {
        int id = c.idParam();
        InputReader in(c.body);
        auto reason = in.text("reason", false, 0, 300, "Reason");
        auto requeue = in.boolean("requeue", false, "Return to queue");
        in.throwIfErrors();
        std::string why = reason && !reason->empty() ? *reason : "Cancelled by operator";
        const Dispatch& d = cc_.dispatches().cancel(id, why, requeue.value_or(true), time::now());
        cc_.audit(c.actor(), "dispatch.cancel", "emergency", d.emergencyId(),
                  d.code() + " cancelled (" + why + ")" +
                      (requeue.value_or(true) ? "; emergency returned to the queue." : "; emergency closed."));
        cc_.persist({&cc_.emergencies(), &cc_.vehicles(), &cc_.dispatches()});
        return json{{"dispatch", cc_.dispatches().enrich(d)}};
    });
}

void ApiServer::registerCityRoutes() {
    route("GET", "/api/city/locations", Access::Authenticated, [this](Ctx&) {
        json items = json::array();
        for (const auto& l : cc_.city().locations()) {
            json j = l.toJson();
            j["roads"] = cc_.city().graph().neighbours(l.id()).size();
            items.push_back(j);
        }
        return json{{"items", items}};
    });

    route("GET", "/api/city/roads", Access::Authenticated, [this](Ctx&) {
        json items = json::array();
        for (const auto& r : cc_.city().roads()) items.push_back(r.toJson());
        return json{{"items", items}};
    });

    // Full network + entities placed on it (for the SVG map).
    route("GET", "/api/city/network", Access::Authenticated, [this](Ctx&) {
        json net = cc_.city().networkJson();
        json hospitals = json::array(), vehicles = json::array(), emergencies = json::array(), dispatches = json::array();
        for (const auto& h : cc_.hospitals().all())
            hospitals.push_back({{"id", h.id()}, {"name", h.name()}, {"location", h.locationId()},
                                 {"availability", h.availability()}, {"availableCapacity", h.availableCapacity()}});
        for (const auto& v : cc_.vehicles().all())
            vehicles.push_back({{"id", v->id()}, {"code", v->code()}, {"type", toString(v->type())},
                                {"status", toString(v->status())}, {"location", v->locationId()}});
        for (const auto& e : cc_.emergencies().all())
            if (!e.isClosed())
                emergencies.push_back({{"id", e.id()}, {"code", e.code()}, {"type", toString(e.type())},
                                       {"severity", toString(e.severity())}, {"status", toString(e.status())},
                                       {"location", e.locationId()}, {"dispatchId", e.dispatchId()}});
        for (const auto& d : cc_.dispatches().list("active")) dispatches.push_back(cc_.dispatches().enrich(d));
        net["hospitals"] = hospitals;
        net["vehicles"] = vehicles;
        net["emergencies"] = emergencies;
        net["activeDispatches"] = dispatches;
        return net;
    });

    route("POST", "/api/city/route", Access::Authenticated, [this](Ctx& c) {
        std::string from = c.body.value("from", ""), to = c.body.value("to", "");
        json errors = json::object();
        if (!cc_.city().hasLocation(from)) errors["from"] = "Unknown start location.";
        if (!cc_.city().hasLocation(to)) errors["to"] = "Unknown destination.";
        if (!errors.empty()) throw ApiError::validation(errors);
        auto p = cc_.city().route(from, to);
        json names = json::array();
        for (const auto& id : p.path) names.push_back(cc_.city().locationName(id));
        json res{{"from", from}, {"to", to}, {"found", p.found}, {"path", p.path}, {"pathNames", names},
                 {"roadIds", p.roadIds}, {"verticesSettled", p.verticesSettled}, {"algorithm", "Dijkstra (binary heap)"}};
        res["distanceKm"] = p.found ? json(std::round(p.distance * 100.0) / 100.0) : json(nullptr);
        if (p.found) {
            json etas = json::object();
            for (const auto& t : allVehicleTypes()) {
                double speed = cc_.settings().speedFor(*parseVehicleType(t));
                etas[t] = std::round(p.distance / speed * 600.0) / 10.0;
            }
            res["etaMinutes"] = etas;
        } else {
            res["message"] = "No open road connects " + cc_.city().locationName(from) + " and " +
                             cc_.city().locationName(to) + ".";
        }
        return res;
    });

    route("GET", "/api/city/traverse", Access::Authenticated, [this](Ctx& c) {
        std::string start = c.query("start", "BLUE_AREA");
        std::string mode = c.query("mode", "bfs");
        if (!cc_.city().hasLocation(start)) throw ApiError::validation({{"start", "Unknown start location."}});
        json res{{"start", start}, {"mode", mode == "dfs" ? "dfs" : "bfs"}};
        if (mode == "dfs") {
            res["order"] = cc_.city().graph().dfs(start);
            res["structure"] = "Stack (iterative depth-first search)";
        } else {
            std::vector<int> hops;
            res["order"] = cc_.city().graph().bfs(start, &hops);
            res["hops"] = hops;
            res["structure"] = "Queue (breadth-first search)";
        }
        res["reachable"] = res["order"].size();
        res["totalLocations"] = cc_.city().locations().size();
        return res;
    });

    route("PUT", "/api/city/roads/:id", Access::Authenticated, [this](Ctx& c) {
        InputReader in(c.body);
        auto closed = in.boolean("closed", true, "Closed");
        in.throwIfErrors();
        const Road& r = cc_.city().setRoadClosed(c.idParam(), *closed);
        cc_.audit(c.actor(), *closed ? "road.close" : "road.open", "road", r.id(),
                  (*closed ? "Closed road " : "Re-opened road ") + r.name() + ".");
        cc_.persist({&cc_.city()});
        return json{{"road", r.toJson()}, {"components", cc_.city().graph().connectedComponents()}};
    });
}

}  // namespace ercs
