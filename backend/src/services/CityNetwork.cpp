#include "services/CityNetwork.hpp"

namespace ercs {

const Location* CityNetwork::location(const std::string& id) const {
    for (const auto& l : locations_)
        if (l.id() == id) return &l;
    return nullptr;
}

std::string CityNetwork::locationName(const std::string& id) const {
    const Location* l = location(id);
    return l ? l->name() : id;
}

void CityNetwork::rebuildGraph() {
    graph_.clear();
    for (const auto& l : locations_) graph_.addVertex(l.id());
    for (const auto& r : roads_)
        if (!r.isClosed()) graph_.addEdge(r.from(), r.to(), r.distanceKm(), r.id());
}

const Road& CityNetwork::setRoadClosed(int roadId, bool closed) {
    for (auto& r : roads_) {
        if (r.id() == roadId) {
            r.setClosed(closed);
            rebuildGraph();
            return r;
        }
    }
    throw ApiError::notFound("Road #" + std::to_string(roadId));
}

json CityNetwork::networkJson() const {
    json locs = json::array(), rds = json::array();
    for (const auto& l : locations_) locs.push_back(l.toJson());
    for (const auto& r : roads_) rds.push_back(r.toJson());
    return {{"locations", locs},
            {"roads", rds},
            {"graph",
             {{"vertices", graph_.vertexCount()},
              {"edges", graph_.edgeCount()},
              {"components", graph_.connectedComponents()},
              {"adjacency", graph_.display()}}}};
}

json CityNetwork::serialize(const std::string& name) const {
    json records = json::array();
    if (name == "locations") {
        for (const auto& l : locations_) records.push_back(l.toJson());
        return makeEnvelope(0, records);
    }
    for (const auto& r : roads_) records.push_back(r.toJson());
    return makeEnvelope(nextRoadId_, records);
}

void CityNetwork::deserialize(const std::string& name, const json& data, std::vector<std::string>& warnings) {
    const json empty = json::array();
    const json& records = data.contains("records") && data["records"].is_array() ? data["records"] : empty;
    if (name == "locations") {
        locations_.clear();
        for (const auto& r : records) {
            try {
                Location l = Location::fromJson(r);
                if (location(l.id())) {
                    warnings.push_back("Duplicate location skipped: " + l.id());
                    continue;
                }
                locations_.push_back(std::move(l));
            } catch (const std::exception&) {
                warnings.push_back("Skipped a malformed location record.");
            }
        }
    } else {
        roads_.clear();
        nextRoadId_ = data.value("nextId", 1);
        for (const auto& r : records) {
            try {
                Road road = Road::fromJson(r);
                if (!location(road.from()) || !location(road.to()) || road.from() == road.to()) {
                    warnings.push_back("Road #" + std::to_string(road.id()) + " references an unknown location; skipped.");
                    continue;
                }
                if (road.id() >= nextRoadId_) nextRoadId_ = road.id() + 1;
                roads_.push_back(std::move(road));
            } catch (const std::exception&) {
                warnings.push_back("Skipped a malformed road record.");
            }
        }
    }
    rebuildGraph();
}

}  // namespace ercs
