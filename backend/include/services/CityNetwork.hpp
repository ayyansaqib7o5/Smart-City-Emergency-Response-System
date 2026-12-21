#pragma once
// CityNetwork - the simulated Islamabad road network.
// Owns Location / Road records and builds a dsa::Graph from the OPEN roads.
// Closing a road (e.g. blocked by an incident) rebuilds the graph, so
// Dijkstra automatically routes around it - or reports "unreachable".
#include <string>
#include <vector>

#include "dsa/Graph.hpp"
#include "models/CityModels.hpp"
#include "services/Persistable.hpp"

namespace ercs {

class CityNetwork : public Persistable {
public:
    bool hasLocation(const std::string& id) const { return graph_.hasVertex(id); }
    const Location* location(const std::string& id) const;
    std::string locationName(const std::string& id) const;
    const std::vector<Location>& locations() const { return locations_; }
    const std::vector<Road>& roads() const { return roads_; }
    const dsa::Graph& graph() const { return graph_; }

    dsa::Graph::DijkstraResult dijkstraFrom(const std::string& source) const { return graph_.dijkstra(source); }
    dsa::Graph::PathResult pathTo(const dsa::Graph::DijkstraResult& r, const std::string& source,
                                  const std::string& target) const {
        return graph_.pathTo(r, source, target);
    }
    dsa::Graph::PathResult route(const std::string& from, const std::string& to) const {
        return graph_.shortestPath(from, to);
    }

    // Throws ApiError if the road does not exist.
    const Road& setRoadClosed(int roadId, bool closed);

    json networkJson() const;

    std::vector<std::string> storageNames() const override { return {"locations", "roads"}; }
    json serialize(const std::string& name) const override;
    void deserialize(const std::string& name, const json& data, std::vector<std::string>& warnings) override;

private:
    void rebuildGraph();

    std::vector<Location> locations_;
    std::vector<Road> roads_;
    dsa::Graph graph_;
    int nextRoadId_ = 1;
};

}  // namespace ercs
