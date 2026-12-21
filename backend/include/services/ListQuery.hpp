#pragma once
// Common list/filter/sort/paginate parameters shared by list endpoints.
#include <cstdint>
#include <string>

#include "core/Errors.hpp"
#include "dsa/Searching.hpp"
#include "dsa/Sorting.hpp"

namespace ercs {

struct ListQuery {
    std::string q;          // free-text search
    std::string type;       // filter (exact, case-insensitive)
    std::string severity;
    std::string status;
    std::string scope;      // emergencies: all | open | pending | active | history
    std::string source;     // all | sample | operational
    std::string availability;
    std::int64_t from = 0;  // createdAt >= from (epoch seconds), 0 = no bound
    std::int64_t to = 0;    // createdAt <= to
    std::string sort = "id";
    bool descending = false;
    dsa::SortAlgorithm algo = dsa::SortAlgorithm::Merge;
    int page = 1;
    int pageSize = 25;      // 0 = no pagination
};

// Metadata describing which algorithms served the request (shown in the UI).
struct ListMeta {
    std::size_t total = 0;
    dsa::SortStats sortStats;
    std::string searchMethod = "none";  // linear | binary | none
    dsa::SearchStats searchStats;

    json toJson(const ListQuery& q) const {
        return {{"total", total},
                {"page", q.page},
                {"pageSize", q.pageSize},
                {"sort",
                 {{"field", q.sort},
                  {"order", q.descending ? "desc" : "asc"},
                  {"algorithm", dsa::sortAlgorithmName(q.algo)},
                  {"comparisons", sortStats.comparisons},
                  {"moves", sortStats.moves}}},
                {"search", {{"method", searchMethod}, {"comparisons", searchStats.comparisons}}}};
    }
};

// Applies pagination to an already filtered + sorted vector.
template <typename T>
std::vector<T> paginate(const std::vector<T>& items, const ListQuery& q) {
    if (q.pageSize <= 0) return items;
    std::size_t start = static_cast<std::size_t>((q.page < 1 ? 0 : q.page - 1)) * q.pageSize;
    std::vector<T> out;
    for (std::size_t i = start; i < items.size() && out.size() < static_cast<std::size_t>(q.pageSize); ++i)
        out.push_back(items[i]);
    return out;
}

}  // namespace ercs
