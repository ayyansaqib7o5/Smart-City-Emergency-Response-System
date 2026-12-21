// Dashboard, reports and DSA inspection routes.
#include <chrono>

#include "ApiHelpers.hpp"

namespace ercs {

namespace {
std::string sourceParam(const ApiServer::Ctx& c) {
    std::string s = c.query("source", "all");
    return (s == "sample" || s == "operational") ? s : "all";
}

template <typename T>
json firstN(const std::vector<T>& v, std::size_t n) {
    json out = json::array();
    for (std::size_t i = 0; i < v.size() && i < n; ++i) out.push_back(v[i]);
    return out;
}
}  // namespace

void ApiServer::registerReportRoutes() {
    // ---------------------------------------------------------- dashboard
    route("GET", "/api/dashboard/stats", Access::Authenticated, [this](Ctx&) { return cc_.reports().dashboardStats(); });
    route("GET", "/api/dashboard/recent", Access::Authenticated, [this](Ctx&) { return cc_.reports().dashboardRecent(); });
    route("GET", "/api/dashboard/analytics", Access::Authenticated,
          [this](Ctx&) { return cc_.reports().dashboardAnalytics(time::now()); });

    // ---------------------------------------------------------- reports
    route("GET", "/api/reports/overview", Access::Authenticated,
          [this](Ctx& c) { return cc_.reports().overview(sourceParam(c)); });
    route("GET", "/api/reports/emergency-types", Access::Authenticated,
          [this](Ctx& c) { return cc_.reports().emergencyTypes(sourceParam(c)); });
    route("GET", "/api/reports/trends", Access::Authenticated, [this](Ctx& c) {
        int days = static_cast<int>(api::toInt64(c.query("days", "14"), 14));
        return cc_.reports().trends(sourceParam(c), days, time::now());
    });
    route("GET", "/api/reports/vehicle-utilization", Access::Authenticated,
          [this](Ctx& c) { return cc_.reports().vehicleUtilization(sourceParam(c)); });
    route("GET", "/api/reports/hospitals", Access::Authenticated, [this](Ctx&) { return cc_.reports().hospitalStats(); });

    // ---------------------------------------------------------- DSA inspection
    route("GET", "/api/dsa/overview", Access::Authenticated, [this](Ctx&) {
        auto& em = cc_.emergencies();
        const auto& table = em.table();
        const auto& bst = em.idIndex();
        const auto& avl = cc_.vehicles().tree();

        auto codes = [](const std::vector<int>& ids, std::size_t n) {
            json out = json::array();
            for (std::size_t i = 0; i < ids.size() && i < n; ++i) out.push_back("EM-" + std::to_string(ids[i]));
            return out;
        };

        json avlNodes = json::array();
        for (const auto& n : avl.levelOrder()) {
            const ResponseVehicle* v = cc_.vehicles().find(n.key);
            avlNodes.push_back({{"key", n.key}, {"code", v ? v->code() : ""}, {"height", n.height},
                                {"balance", n.balance}, {"depth", n.depth}});
        }

        json rotations = json::object();
        for (int t = 0; t < 3; ++t) {
            json order = json::array();
            for (int id : cc_.vehicles().rotationOrder(static_cast<VehicleType>(t))) {
                const ResponseVehicle* v = cc_.vehicles().find(id);
                order.push_back(v ? v->code() : std::to_string(id));
            }
            rotations[toString(static_cast<VehicleType>(t))] = order;
        }

        json auditTop = json::array();
        for (const auto& a : cc_.audits().recent(5)) auditTop.push_back({{"summary", a.summary}, {"actor", a.actor}});
        json undoTop = json::array();
        for (const auto& u : cc_.undo().list(5)) undoTop.push_back(u.description);

        std::vector<int> historyIds = em.history().toVector();
        json dispatchFirst = json::array();
        std::size_t k = 0;
        cc_.dispatches().records().forEach([&](const Dispatch& d) {
            if (k++ < 8) dispatchFirst.push_back(d.code());
        });

        json queues = cc_.dispatches().queues();
        json pqOrder = json::array(), fifoOrder = json::array();
        for (const auto& e : queues["priority"]) pqOrder.push_back(e["code"].get<std::string>() + " (" + e["severity"].get<std::string>() + ")");
        for (const auto& e : queues["fifo"]) fifoOrder.push_back(e["code"]);

        auto chains = table.chainLengths();
        return json{
            {"hashTable",
             {{"usedFor", "Emergency master store (key: ID), hospitals, admin usernames, sessions"},
              {"file", "backend/include/dsa/HashTable.hpp"},
              {"size", table.size()},
              {"buckets", table.bucketCount()},
              {"loadFactor", table.loadFactor()},
              {"collisions", table.collisionCount()},
              {"longestChain", table.longestChain()},
              {"usedBuckets", table.usedBuckets()},
              {"chainLengths", firstN(chains, 64)},
              {"adminBuckets", cc_.auth().adminTable().bucketCount()}}},
            {"bst",
             {{"usedFor", "Ordered emergency ID index; inorder traversal feeds binary search"},
              {"file", "backend/include/dsa/BST.hpp"},
              {"size", bst.size()},
              {"height", bst.height()},
              {"inorder", codes(bst.inorder(), 40)},
              {"preorder", codes(bst.preorder(), 40)},
              {"postorder", codes(bst.postorder(), 40)}}},
            {"avl",
             {{"usedFor", "Balanced master index of response vehicles (key: vehicle ID)"},
              {"file", "backend/include/dsa/AVLTree.hpp"},
              {"size", avl.size()},
              {"height", avl.height()},
              {"rotations", avl.rotationCount()},
              {"rootBalance", avl.rootBalanceFactor()},
              {"balanced", avl.isBalanced()},
              {"nodes", avlNodes}}},
            {"priorityQueue",
             {{"usedFor", "Emergency triage: severity first, then earliest registration"},
              {"file", "backend/include/dsa/PriorityQueue.hpp"},
              {"size", queues["pendingCount"]},
              {"heapArray", queues["heapArray"]},
              {"serviceOrder", pqOrder}}},
            {"queue",
             {{"usedFor", "Incoming emergency requests in arrival order (FIFO); BFS frontier"},
              {"file", "backend/include/dsa/Queue.hpp"},
              {"order", fifoOrder}}},
            {"circularQueue",
             {{"usedFor", "Round-robin rotation of response units per type (dispatch tie-break)"},
              {"file", "backend/include/dsa/CircularQueue.hpp"},
              {"rotations", rotations}}},
            {"stack",
             {{"usedFor", "Recent admin actions (audit log) and undo of reversible operations"},
              {"file", "backend/include/dsa/Stack.hpp"},
              {"auditSize", cc_.audits().size()},
              {"auditTop", auditTop},
              {"undoSize", cc_.undo().size()},
              {"undoTop", undoTop}}},
            {"linkedList",
             {{"usedFor", "Emergency history (newest first) and dispatch records; graph adjacency lists"},
              {"file", "backend/include/dsa/LinkedList.hpp"},
              {"historyLength", historyIds.size()},
              {"historyHead", codes(historyIds, 15)},
              {"dispatchRecords", cc_.dispatches().size()},
              {"dispatchHead", dispatchFirst}}},
            {"graph",
             {{"usedFor", "Simulated Islamabad road network; BFS, DFS and Dijkstra routing"},
              {"file", "backend/include/dsa/Graph.hpp"},
              {"vertices", cc_.city().graph().vertexCount()},
              {"edges", cc_.city().graph().edgeCount()},
              {"components", cc_.city().graph().connectedComponents()},
              {"adjacency", cc_.city().graph().display()}}}};
    });

    // Linear vs binary search for one emergency ID.
    route("GET", "/api/dsa/search", Access::Authenticated, [this](Ctx& c) {
        int id = parseEmergencyCode(c.query("id"));
        if (id <= 0) throw ApiError::validation({{"id", "Enter an emergency ID such as EM-1005."}});
        std::vector<Emergency> unsorted = cc_.emergencies().all();  // hash-table order
        dsa::SearchStats lin, bin;
        long li = dsa::linearSearch(unsorted, [&](const Emergency& e) { return e.id() == id; }, &lin);
        long bi = cc_.emergencies().binaryFindIndex(id, bin);
        return json{{"id", id},
                    {"code", "EM-" + std::to_string(id)},
                    {"found", li >= 0},
                    {"records", unsorted.size()},
                    {"linear", {{"index", li}, {"comparisons", lin.comparisons}, {"over", "unsorted hash-table values"}}},
                    {"binary", {{"index", bi}, {"comparisons", bin.comparisons}, {"over", "BST inorder (sorted IDs)"}}},
                    {"hashTable", {{"bucket", cc_.emergencies().table().bucketIndex(id)}, {"expectedProbes", "O(1)"}}}};
    });

    // Runs all six sorting algorithms on the current emergency records.
    route("POST", "/api/dsa/sort-benchmark", Access::Authenticated, [this](Ctx& c) {
        std::string field = c.body.value("field", "severity");
        if (field != "id" && field != "severity" && field != "createdAt" && field != "status")
            throw ApiError::validation({{"field", "Field must be id, severity, createdAt or status."}});
        std::vector<Emergency> base = cc_.emergencies().all();
        json results = json::array();
        for (auto algo : {dsa::SortAlgorithm::Bubble, dsa::SortAlgorithm::Selection, dsa::SortAlgorithm::Insertion,
                          dsa::SortAlgorithm::Merge, dsa::SortAlgorithm::Quick, dsa::SortAlgorithm::Heap}) {
            std::vector<Emergency> data = base;
            auto less = [&](const Emergency& a, const Emergency& b) { return EmergencyManager::lessBy(field, a, b); };
            auto t0 = std::chrono::steady_clock::now();
            dsa::SortStats s = dsa::sortWith(algo, data, less);
            auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
            json head = json::array();
            for (std::size_t i = 0; i < data.size() && i < 5; ++i) head.push_back(data[i].code());
            results.push_back({{"algorithm", dsa::sortAlgorithmName(algo)},
                               {"comparisons", s.comparisons},
                               {"moves", s.moves},
                               {"microseconds", us},
                               {"sorted", dsa::isSorted(data, less)},
                               {"first", head}});
        }
        return json{{"field", field}, {"records", base.size()}, {"results", results}};
    });
}

}  // namespace ercs
