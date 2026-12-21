#pragma once
// Location (graph vertex) and Road (graph edge) of the simulated city network.
// Coordinates are SVG map coordinates, not GPS; distances are illustrative.
#include <string>

#include "core/Errors.hpp"

namespace ercs {

class Location {
public:
    Location() = default;
    Location(std::string id, std::string name, std::string category, double x, double y, std::string description)
        : id_(std::move(id)), name_(std::move(name)), category_(std::move(category)), x_(x), y_(y),
          description_(std::move(description)) {}

    const std::string& id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    const std::string& category() const noexcept { return category_; }
    double x() const noexcept { return x_; }
    double y() const noexcept { return y_; }
    const std::string& description() const noexcept { return description_; }

    json toJson() const {
        return {{"id", id_}, {"name", name_}, {"category", category_}, {"x", x_}, {"y", y_},
                {"description", description_}};
    }
    static Location fromJson(const json& j) {
        Location l(j.at("id").get<std::string>(), j.at("name").get<std::string>(), j.value("category", "Sector"),
                   j.at("x").get<double>(), j.at("y").get<double>(), j.value("description", ""));
        if (l.id_.empty()) throw std::runtime_error("invalid location record");
        return l;
    }

private:
    std::string id_, name_, category_;
    double x_ = 0, y_ = 0;
    std::string description_;
};

class Road {
public:
    Road() = default;
    Road(int id, std::string from, std::string to, double distanceKm, std::string name, bool closed = false)
        : id_(id), from_(std::move(from)), to_(std::move(to)), distanceKm_(distanceKm), name_(std::move(name)),
          closed_(closed) {}

    int id() const noexcept { return id_; }
    const std::string& from() const noexcept { return from_; }
    const std::string& to() const noexcept { return to_; }
    double distanceKm() const noexcept { return distanceKm_; }
    const std::string& name() const noexcept { return name_; }
    bool isClosed() const noexcept { return closed_; }
    void setClosed(bool c) { closed_ = c; }

    json toJson() const {
        return {{"id", id_}, {"from", from_}, {"to", to_}, {"distanceKm", distanceKm_}, {"name", name_},
                {"closed", closed_}};
    }
    static Road fromJson(const json& j) {
        Road r(j.at("id").get<int>(), j.at("from").get<std::string>(), j.at("to").get<std::string>(),
               j.at("distanceKm").get<double>(), j.value("name", ""), j.value("closed", false));
        if (r.id_ <= 0 || !(r.distanceKm_ > 0)) throw std::runtime_error("invalid road record");
        return r;
    }

private:
    int id_ = 0;
    std::string from_, to_;
    double distanceKm_ = 0;
    std::string name_;
    bool closed_ = false;
};

}  // namespace ercs
