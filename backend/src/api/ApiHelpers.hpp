#pragma once
// Internal helpers shared by the route files (not part of the public API).
#include <httplib.h>

#include <string>

#include "api/ApiServer.hpp"
#include "core/Time.hpp"
#include "core/Validation.hpp"
#include "services/ListQuery.hpp"

namespace ercs::api {

inline std::string cookieValue(const httplib::Request& req, const std::string& name) {
    std::string header = req.get_header_value("Cookie");
    std::size_t pos = 0;
    while (pos < header.size()) {
        std::size_t end = header.find(';', pos);
        if (end == std::string::npos) end = header.size();
        std::string part = trim(header.substr(pos, end - pos));
        std::size_t eq = part.find('=');
        if (eq != std::string::npos && part.substr(0, eq) == name) return part.substr(eq + 1);
        pos = end + 1;
    }
    return "";
}

inline std::int64_t toInt64(const std::string& s, std::int64_t fallback) {
    try {
        std::size_t p = 0;
        std::int64_t v = std::stoll(s, &p);
        return p == s.size() ? v : fallback;
    } catch (...) {
        return fallback;
    }
}

// Builds a ListQuery from ?q=&type=&severity=&status=&scope=&source=&from=&to=&sort=&order=&algo=&page=&pageSize=
inline ListQuery parseListQuery(const ApiServer::Ctx& c, const std::string& defaultSort = "id",
                                bool defaultDesc = false) {
    ListQuery q;
    q.q = trim(c.query("q"));
    if (q.q.size() > 100) q.q = q.q.substr(0, 100);
    q.type = c.query("type");
    q.severity = c.query("severity");
    q.status = c.query("status");
    q.scope = c.query("scope", "all");
    q.source = c.query("source", "all");
    q.availability = c.query("availability");
    q.from = toInt64(c.query("from", "0"), 0);
    q.to = toInt64(c.query("to", "0"), 0);
    q.sort = c.query("sort", defaultSort);
    std::string order = c.query("order", defaultDesc ? "desc" : "asc");
    q.descending = order == "desc";
    bool ok = true;
    q.algo = dsa::parseSortAlgorithm(c.query("algo", "merge"), &ok);
    q.page = static_cast<int>(toInt64(c.query("page", "1"), 1));
    if (q.page < 1) q.page = 1;
    q.pageSize = static_cast<int>(toInt64(c.query("pageSize", "25"), 25));
    if (q.pageSize < 0) q.pageSize = 25;
    if (q.pageSize > 500) q.pageSize = 500;
    return q;
}

}  // namespace ercs::api
