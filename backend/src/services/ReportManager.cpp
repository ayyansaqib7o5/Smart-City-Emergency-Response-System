#include "services/ReportManager.hpp"

#include <cmath>
#include <map>

#include "core/Time.hpp"
#include "dsa/PriorityQueue.hpp"

namespace ercs {

namespace {
double round1(double v) { return std::round(v * 10.0) / 10.0; }
}  // namespace

json ReportManager::dashboardStats() const {
    int total = 0, pending = 0, critical = 0, completed = 0, cancelled = 0, active = 0, sample = 0;
    for (const auto& e : em_.all()) {
        ++total;
        sample += e.isSample() ? 1 : 0;
        if (e.isPending()) ++pending;
        if (e.isActive()) ++active;
        if (e.status() == EmergencyStatus::Completed) ++completed;
        if (e.status() == EmergencyStatus::Cancelled) ++cancelled;
        if (e.severity() == Severity::Critical && !e.isClosed()) ++critical;
    }
    int beds = 0, bedsTotal = 0, operational = 0;
    for (const auto& h : hm_.all()) {
        if (h.status() == HospitalStatus::Operational) {
            ++operational;
            beds += h.availableCapacity();
            bedsTotal += h.totalCapacity();
        }
    }
    return {{"totalEmergencies", total},
            {"pendingEmergencies", pending},
            {"criticalEmergencies", critical},
            {"activeDispatches", dm_.list("active").size()},
            {"activeEmergencies", active},
            {"availableVehicles", vm_.countByStatus(VehicleStatus::Available)},
            {"busyVehicles", vm_.countByStatus(VehicleStatus::Dispatched)},
            {"maintenanceVehicles", vm_.countByStatus(VehicleStatus::Maintenance)},
            {"totalVehicles", vm_.size()},
            {"completedEmergencies", completed},
            {"cancelledEmergencies", cancelled},
            {"totalHospitals", hm_.size()},
            {"operationalHospitals", operational},
            {"availableBeds", beds},
            {"totalBeds", bedsTotal},
            {"sampleRecords", sample}};
}

json ReportManager::dashboardRecent(std::size_t limit) const {
    ListQuery q;
    q.sort = "createdAt";
    q.descending = true;
    q.algo = dsa::SortAlgorithm::Heap;
    ListMeta meta;
    auto items = em_.query(q, meta);
    json recent = json::array();
    for (std::size_t i = 0; i < items.size() && i < limit; ++i) {
        json j = items[i].toJson();
        j["locationName"] = city_.locationName(items[i].locationId());
        recent.push_back(j);
    }

    json active = json::array();
    for (const auto& d : dm_.list("active")) active.push_back(dm_.enrich(d));

    // Critical alerts: open Critical/High pending emergencies in triage order.
    std::vector<Emergency> urgent;
    for (const auto& e : em_.all())
        if (e.isPending() && (e.severity() == Severity::Critical || e.severity() == Severity::High)) urgent.push_back(e);
    dsa::PriorityQueue<Emergency, EmergencyPriority> pq(urgent);
    json alerts = json::array();
    while (!pq.isEmpty() && alerts.size() < 6) {
        Emergency e = pq.extractTop();
        json j = e.toJson();
        j["locationName"] = city_.locationName(e.locationId());
        alerts.push_back(j);
    }

    json activity = json::array();
    for (const auto& a : audit_.recent(8)) activity.push_back(a.toJson());

    return {{"recentEmergencies", recent}, {"activeDispatches", active}, {"criticalAlerts", alerts},
            {"recentActivity", activity}};
}

json ReportManager::dashboardAnalytics(std::int64_t now) const {
    json byTypeAvail = json::object();
    for (const auto& t : allVehicleTypes()) byTypeAvail[t] = {{"Available", 0}, {"Dispatched", 0}, {"Maintenance", 0}};
    for (const auto& v : vm_.all()) {
        auto& slot = byTypeAvail[toString(v->type())][toString(v->status())];
        slot = slot.get<int>() + 1;
    }
    return {{"trend", trends("all", 7, now)}, {"types", emergencyTypes("all")}, {"vehicleAvailability", byTypeAvail}};
}

json ReportManager::emergencyTypes(const std::string& source) const {
    json byType = json::object(), bySeverity = json::object(), byStatus = json::object();
    for (const auto& t : allEmergencyTypes()) byType[t] = 0;
    for (const auto& s : allSeverities()) bySeverity[s] = 0;
    for (const auto& s : allEmergencyStatuses()) byStatus[s] = 0;
    for (const auto& e : em_.all()) {
        if (!include(e.isSample(), source)) continue;
        byType[toString(e.type())] = byType[toString(e.type())].get<int>() + 1;
        bySeverity[toString(e.severity())] = bySeverity[toString(e.severity())].get<int>() + 1;
        byStatus[toString(e.status())] = byStatus[toString(e.status())].get<int>() + 1;
    }
    return {{"byType", byType}, {"bySeverity", bySeverity}, {"byStatus", byStatus}};
}

json ReportManager::trends(const std::string& source, int days, std::int64_t now) const {
    if (days < 1) days = 1;
    if (days > 90) days = 90;
    std::vector<std::string> keys;
    std::map<std::string, std::map<std::string, int>> counts;
    for (int i = days - 1; i >= 0; --i) {
        std::string k = time::dayKey(now - static_cast<std::int64_t>(i) * 86400);
        if (keys.empty() || keys.back() != k) keys.push_back(k);
    }
    for (const auto& e : em_.all()) {
        if (!include(e.isSample(), source)) continue;
        counts[time::dayKey(e.createdAt())][toString(e.type())]++;
    }
    json series = json::object();
    for (const auto& t : allEmergencyTypes()) series[t] = json::array();
    json totals = json::array();
    for (const auto& k : keys) {
        int sum = 0;
        for (const auto& t : allEmergencyTypes()) {
            int c = counts.count(k) && counts[k].count(t) ? counts[k][t] : 0;
            series[t].push_back(c);
            sum += c;
        }
        totals.push_back(sum);
    }
    std::map<std::string, int> monthly;
    for (const auto& e : em_.all())
        if (include(e.isSample(), source)) monthly[time::monthKey(e.createdAt())]++;
    json months = json::array();
    for (const auto& [m, c] : monthly) months.push_back({{"month", m}, {"count", c}});
    return {{"labels", keys}, {"series", series}, {"totals", totals}, {"monthly", months}};
}

json ReportManager::vehicleUtilization(const std::string& source) const {
    json units = json::array();
    std::map<std::string, std::pair<int, int>> typeTotals;  // dispatches, vehicles
    for (const auto& v : vm_.all()) {
        int dispatches = 0, completed = 0, cancelled = 0;
        double km = 0;
        for (const auto& d : dm_.forVehicle(v->id())) {
            if (!include(d.isSample(), source)) continue;
            ++dispatches;
            if (d.status() == DispatchStatus::Completed) {
                ++completed;
                km += d.sceneRoute().distanceKm + d.hospitalRoute().distanceKm;
            }
            if (d.status() == DispatchStatus::Cancelled) ++cancelled;
        }
        units.push_back({{"id", v->id()},
                         {"code", v->code()},
                         {"name", v->name()},
                         {"type", toString(v->type())},
                         {"status", toString(v->status())},
                         {"dispatches", dispatches},
                         {"completed", completed},
                         {"cancelled", cancelled},
                         {"distanceKm", round1(km)}});
        auto& tt = typeTotals[toString(v->type())];
        tt.first += dispatches;
        tt.second += 1;
    }
    json byType = json::object();
    for (const auto& [t, p] : typeTotals)
        byType[t] = {{"dispatches", p.first}, {"vehicles", p.second},
                     {"avgPerVehicle", p.second ? round1(static_cast<double>(p.first) / p.second) : 0.0}};
    int total = static_cast<int>(vm_.size());
    int busy = vm_.countByStatus(VehicleStatus::Dispatched);
    return {{"units", units},
            {"byType", byType},
            {"currentUtilizationPercent", total ? round1(100.0 * busy / total) : 0.0}};
}

json ReportManager::hospitalStats() const {
    json list = json::array();
    int total = 0, available = 0, operational = 0, full = 0;
    for (const auto& h : hm_.all()) {
        list.push_back({{"id", h.id()},
                        {"name", h.name()},
                        {"totalCapacity", h.totalCapacity()},
                        {"availableCapacity", h.availableCapacity()},
                        {"occupancyPercent", round1(h.occupancyPercent())},
                        {"availability", h.availability()},
                        {"sample", h.isSample()}});
        if (h.status() == HospitalStatus::Operational) {
            ++operational;
            total += h.totalCapacity();
            available += h.availableCapacity();
        }
        if (h.availability() == "Full") ++full;
    }
    return {{"hospitals", list},
            {"totalCapacity", total},
            {"availableCapacity", available},
            {"operational", operational},
            {"full", full},
            {"occupancyPercent", total ? round1(100.0 * (total - available) / total) : 0.0}};
}

json ReportManager::overview(const std::string& source) const {
    int total = 0, sample = 0, operational = 0, completed = 0;
    double handlingSum = 0;
    int handlingCount = 0;
    for (const auto& e : em_.all()) {
        if (e.isSample()) ++sample;
        else ++operational;
        if (!include(e.isSample(), source)) continue;
        ++total;
        if (e.status() == EmergencyStatus::Completed && e.completedAt() > e.createdAt()) {
            ++completed;
            handlingSum += (e.completedAt() - e.createdAt()) / 60.0;
            ++handlingCount;
        }
    }
    double etaSum = 0, distSum = 0, assignDelaySum = 0;
    int etaCount = 0, dispatchCount = 0;
    for (const auto& d : dm_.list()) {
        if (!include(d.isSample(), source)) continue;
        ++dispatchCount;
        if (d.status() == DispatchStatus::Cancelled) continue;
        etaSum += d.sceneRoute().etaMinutes;
        distSum += d.sceneRoute().distanceKm;
        if (const Emergency* e = em_.find(d.emergencyId())) assignDelaySum += (d.assignedAt() - e->createdAt()) / 60.0;
        ++etaCount;
    }
    return {{"source", source},
            {"totalEmergencies", total},
            {"completedEmergencies", completed},
            {"totalDispatches", dispatchCount},
            {"averageSimulatedResponseMinutes", etaCount ? round1(etaSum / etaCount) : 0.0},
            {"averageRouteDistanceKm", etaCount ? round1(distSum / etaCount) : 0.0},
            {"averageTimeToAssignMinutes", etaCount ? round1(assignDelaySum / etaCount) : 0.0},
            {"averageHandlingMinutes", handlingCount ? round1(handlingSum / handlingCount) : 0.0},
            {"recordCounts", {{"sample", sample}, {"operational", operational}}},
            {"breakdown", emergencyTypes(source)}};
}

}  // namespace ercs
