#pragma once
// =============================================================================
//  Graph - custom weighted, undirected graph stored as adjacency lists
//
//  Vertices  = simulated Islamabad locations (keys such as "F-7", "BLUE_AREA")
//  Edges     = simulated road connections, weight = illustrative distance (km)
//
//  Storage:
//    * std::vector<Vertex>               - vertex array (index = vertex id)
//    * dsa::LinkedList<Edge> per vertex  - adjacency list
//    * dsa::HashTable<string,int>        - key -> vertex index lookup
//
//  Algorithms:
//    * BFS        - uses dsa::Queue  (reachability / hop levels)
//    * DFS        - uses dsa::Stack  (iterative depth-first exploration)
//    * Dijkstra   - uses dsa::PriorityQueue (binary heap, lazy deletion)
//                   Handles unreachable vertices (distance = infinity).
//
//  Complexity: Dijkstra O((V + E) log V), BFS / DFS O(V + E).
// =============================================================================
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "dsa/HashTable.hpp"
#include "dsa/LinkedList.hpp"
#include "dsa/PriorityQueue.hpp"
#include "dsa/Queue.hpp"
#include "dsa/Stack.hpp"

namespace dsa {

class Graph {
public:
    static constexpr double kInfinity = std::numeric_limits<double>::infinity();

    struct Edge {
        int to;
        double weight;
        int roadId;  // identifier of the road record (for route output)
    };

    struct PathResult {
        bool found = false;
        double distance = kInfinity;
        std::vector<std::string> path;  // vertex keys from source to target
        std::vector<int> roadIds;       // roads used, in travel order
        std::size_t verticesSettled = 0;
    };

    struct DijkstraResult {
        std::vector<double> dist;  // per vertex index
        std::vector<int> prev;     // predecessor vertex index (-1 = none)
        std::vector<int> prevRoad; // road used to reach the vertex
        std::size_t settled = 0;
    };

private:
    struct Vertex {
        std::string key;
        LinkedList<Edge> adjacency;
    };

    std::vector<Vertex> vertices_;
    HashTable<std::string, int> index_;
    std::size_t edgeCount_ = 0;

    // Heap entry for Dijkstra: (tentative distance, vertex index).
    struct Frontier {
        double dist;
        int vertex;
    };
    struct Closer {  // smaller distance = higher priority
        bool operator()(const Frontier& a, const Frontier& b) const { return a.dist < b.dist; }
    };

public:
    Graph() : index_(32) {}

    // Returns the vertex index (existing index if the key is already present).
    int addVertex(const std::string& key) {
        if (const int* existing = index_.search(key)) return *existing;
        int id = static_cast<int>(vertices_.size());
        vertices_.push_back(Vertex{key, {}});
        index_.insert(key, id);
        return id;
    }

    bool hasVertex(const std::string& key) const { return index_.contains(key); }
    int indexOf(const std::string& key) const {
        const int* idx = index_.search(key);
        return idx ? *idx : -1;
    }
    const std::string& keyOf(int index) const { return vertices_.at(index).key; }

    // Adds an undirected weighted edge. Returns false for invalid input
    // (unknown vertex, self loop, non-positive weight).
    bool addEdge(const std::string& a, const std::string& b, double weight, int roadId = 0) {
        int u = indexOf(a), v = indexOf(b);
        if (u < 0 || v < 0 || u == v || !(weight > 0)) return false;
        vertices_[u].adjacency.insertBack(Edge{v, weight, roadId});
        vertices_[v].adjacency.insertBack(Edge{u, weight, roadId});
        ++edgeCount_;
        return true;
    }

    std::size_t vertexCount() const noexcept { return vertices_.size(); }
    std::size_t edgeCount() const noexcept { return edgeCount_; }

    std::vector<std::pair<std::string, double>> neighbours(const std::string& key) const {
        std::vector<std::pair<std::string, double>> out;
        int u = indexOf(key);
        if (u < 0) return out;
        vertices_[u].adjacency.forEach([&](const Edge& e) { out.push_back({vertices_[e.to].key, e.weight}); });
        return out;
    }

    // "Display graph": adjacency list as text lines, e.g. "F-7 -> F-6(2.1), G-7(2.4)"
    std::vector<std::string> display() const {
        std::vector<std::string> lines;
        for (const auto& v : vertices_) {
            std::string line = v.key + " ->";
            bool first = true;
            v.adjacency.forEach([&](const Edge& e) {
                char w[32];
                std::snprintf(w, sizeof w, "(%.1f)", e.weight);
                line += (first ? " " : ", ") + vertices_[e.to].key + w;
                first = false;
            });
            lines.push_back(line);
        }
        return lines;
    }

    // ---- Breadth-first search (dsa::Queue) ---------------------------------
    // Returns vertex keys in visiting order; hopsOut (optional) receives the
    // number of road segments from the start to each visited vertex.
    std::vector<std::string> bfs(const std::string& start, std::vector<int>* hopsOut = nullptr) const {
        std::vector<std::string> order;
        int s = indexOf(start);
        if (s < 0) return order;
        std::vector<int> hops(vertices_.size(), -1);
        Queue<int> q;
        q.enqueue(s);
        hops[s] = 0;
        while (!q.isEmpty()) {
            int u = q.dequeue();
            order.push_back(vertices_[u].key);
            if (hopsOut) hopsOut->push_back(hops[u]);
            vertices_[u].adjacency.forEach([&](const Edge& e) {
                if (hops[e.to] == -1) {
                    hops[e.to] = hops[u] + 1;
                    q.enqueue(e.to);
                }
            });
        }
        return order;
    }

    // ---- Depth-first search (iterative, dsa::Stack) ------------------------
    std::vector<std::string> dfs(const std::string& start) const {
        std::vector<std::string> order;
        int s = indexOf(start);
        if (s < 0) return order;
        std::vector<bool> visited(vertices_.size(), false);
        Stack<int> st;
        st.push(s);
        while (!st.isEmpty()) {
            int u = st.pop();
            if (visited[u]) continue;
            visited[u] = true;
            order.push_back(vertices_[u].key);
            // Push neighbours in reverse so they are explored in list order.
            std::vector<Edge> adj = vertices_[u].adjacency.toVector();
            for (auto it = adj.rbegin(); it != adj.rend(); ++it)
                if (!visited[it->to]) st.push(it->to);
        }
        return order;
    }

    bool isReachable(const std::string& from, const std::string& to) const {
        if (!hasVertex(from) || !hasVertex(to)) return false;
        for (const auto& k : bfs(from))
            if (k == to) return true;
        return false;
    }

    // Number of connected components (BFS from every unvisited vertex).
    int connectedComponents() const {
        std::vector<bool> seen(vertices_.size(), false);
        int components = 0;
        for (std::size_t i = 0; i < vertices_.size(); ++i) {
            if (seen[i]) continue;
            ++components;
            for (const auto& k : bfs(vertices_[i].key)) seen[indexOf(k)] = true;
        }
        return components;
    }

    // ---- Dijkstra single-source shortest paths -----------------------------
    // Greedy: repeatedly settle the unsettled vertex with the smallest
    // tentative distance (top of the binary heap) and relax its edges.
    // Stale heap entries (dist larger than the best known) are skipped
    // ("lazy deletion"), so no decrease-key operation is needed.
    DijkstraResult dijkstra(const std::string& source) const {
        DijkstraResult r;
        r.dist.assign(vertices_.size(), kInfinity);
        r.prev.assign(vertices_.size(), -1);
        r.prevRoad.assign(vertices_.size(), 0);
        int s = indexOf(source);
        if (s < 0) return r;

        std::vector<bool> settled(vertices_.size(), false);
        PriorityQueue<Frontier, Closer> pq;
        r.dist[s] = 0.0;
        pq.insert({0.0, s});
        while (!pq.isEmpty()) {
            Frontier f = pq.extractTop();
            if (settled[f.vertex] || f.dist > r.dist[f.vertex]) continue;  // stale
            settled[f.vertex] = true;
            ++r.settled;
            vertices_[f.vertex].adjacency.forEach([&](const Edge& e) {
                double candidate = r.dist[f.vertex] + e.weight;
                if (candidate < r.dist[e.to]) {        // relaxation
                    r.dist[e.to] = candidate;
                    r.prev[e.to] = f.vertex;
                    r.prevRoad[e.to] = e.roadId;
                    pq.insert({candidate, e.to});
                }
            });
        }
        return r;
    }

    // Reconstructs the path to `target` from a Dijkstra result.
    PathResult pathTo(const DijkstraResult& r, const std::string& source, const std::string& target) const {
        PathResult out;
        int s = indexOf(source), t = indexOf(target);
        out.verticesSettled = r.settled;
        if (s < 0 || t < 0 || r.dist.empty() || r.dist[t] == kInfinity) return out;
        out.found = true;
        out.distance = r.dist[t];
        Stack<int> reversed;  // walk predecessors back from target
        std::vector<int> roads;
        for (int v = t; v != -1; v = r.prev[v]) {
            reversed.push(v);
            if (v != s) roads.push_back(r.prevRoad[v]);
            if (v == s) break;
        }
        while (!reversed.isEmpty()) out.path.push_back(vertices_[reversed.pop()].key);
        for (auto it = roads.rbegin(); it != roads.rend(); ++it) out.roadIds.push_back(*it);
        return out;
    }

    PathResult shortestPath(const std::string& source, const std::string& target) const {
        return pathTo(dijkstra(source), source, target);
    }

    void clear() {
        vertices_.clear();
        index_.clear();
        edgeCount_ = 0;
    }
};

}  // namespace dsa
