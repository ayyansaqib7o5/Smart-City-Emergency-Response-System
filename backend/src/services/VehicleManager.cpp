#include "services/VehicleManager.hpp"

#include <cctype>
#include <optional>

#include "core/Validation.hpp"

namespace ercs {

ResponseVehicle* VehicleManager::find(int id) {
    VehiclePtr* p = store_.search(id);  // O(log n) AVL lookup
    return p ? p->get() : nullptr;
}
const ResponseVehicle* VehicleManager::find(int id) const { return const_cast<VehicleManager*>(this)->find(id); }

ResponseVehicle& VehicleManager::get(int id) {
    ResponseVehicle* v = find(id);
    if (!v) throw ApiError::notFound("Vehicle #" + std::to_string(id));
    return *v;
}

std::vector<VehicleManager::VehiclePtr> VehicleManager::all() const {
    std::vector<VehiclePtr> out;
    store_.inorder([&](const int&, const VehiclePtr& v) { out.push_back(v); });
    return out;
}

int VehicleManager::countByStatus(VehicleStatus s) const {
    int n = 0;
    store_.inorder([&](const int&, const VehiclePtr& v) { n += v->status() == s ? 1 : 0; });
    return n;
}

VehicleDetails VehicleManager::readDetails(const json& body, const VehicleDetails* existing, const CityNetwork& city,
                                           json& errors, int selfId) const {
    bool required = existing == nullptr;
    InputReader in(body);
    auto code = in.text("code", required, 3, 24, "Vehicle number");
    auto name = in.text("name", required, 2, 60, "Vehicle name");
    auto station = in.text("station", required, 2, 80, "Assigned station");
    auto location = in.text("location", required, 1, 40, "Current location");
    auto capacity = in.integer("capacity", required, 1, 60, "Capacity");
    auto opName = in.text("operatorName", false, 0, 80, "Operator name");
    auto opContact = in.text("operatorContact", false, 0, 20, "Operator contact");

    if (code) {
        for (char c : *code)
            if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == ' '))
                in.addError("code", "Vehicle number may contain letters, digits, spaces and '-'.");
        std::string lc = toLower(*code);
        store_.inorder([&](const int& id, const VehiclePtr& v) {
            if (id != selfId && toLower(v->code()) == lc) in.addError("code", "Another vehicle already uses this number.");
        });
    }
    if (location && !city.hasLocation(*location)) in.addError("location", "Select a location from the city network.");
    if (opName && !opName->empty() && !isValidPersonName(*opName)) in.addError("operatorName", "Enter a valid operator name.");
    if (opContact && !opContact->empty() && !isValidPhone(*opContact))
        in.addError("operatorContact", "Enter a valid contact number.");

    VehicleDetails d = existing ? *existing : VehicleDetails{};
    if (code) d.code = *code;
    if (name) d.name = *name;
    if (station) d.station = *station;
    if (location) d.locationId = *location;
    if (capacity) d.capacity = static_cast<int>(*capacity);
    if (opName) d.operatorName = *opName;
    if (opContact) d.operatorContact = *opContact;
    try {
        in.throwIfErrors();
    } catch (const ApiError& e) {
        for (auto it = e.fields().begin(); it != e.fields().end(); ++it)
            if (!errors.contains(it.key())) errors[it.key()] = it.value();
    }
    return d;
}

const ResponseVehicle& VehicleManager::create(const json& body, const CityNetwork& city, std::int64_t) {
    json errors = json::object();
    auto typeText = body.contains("type") && body["type"].is_string() ? body["type"].get<std::string>() : "";
    auto type = parseVehicleType(typeText);
    if (!type) errors["type"] = "Vehicle type must be Ambulance, Fire Truck or Police Vehicle.";
    VehicleDetails d = readDetails(body, nullptr, city, errors, 0);
    std::unique_ptr<ResponseVehicle> v;
    if (type) {
        v = makeVehicle(*type, nextId_, d, false);
        if (body.contains("extra") && body["extra"].is_object()) v->applyExtra(body["extra"], errors);
    }
    if (body.contains("status")) {
        auto st = parseVehicleStatus(body.value("status", ""));
        if (!st || *st == VehicleStatus::Dispatched) errors["status"] = "New vehicles must be Available or Maintenance.";
        else if (v && *st == VehicleStatus::Maintenance) v->setMaintenance(true);
    }
    if (!errors.empty()) throw ApiError::validation(errors);
    int id = nextId_++;
    store_.insert(id, VehiclePtr(std::move(v)));
    rebuildRotations();
    return *find(id);
}

const ResponseVehicle& VehicleManager::update(int id, const json& body, const CityNetwork& city) {
    ResponseVehicle& v = get(id);
    json errors = json::object();
    if (body.contains("type") && parseVehicleType(body.value("type", "")) != v.type())
        errors["type"] = "Vehicle type cannot be changed; create a new vehicle instead.";
    if (v.status() == VehicleStatus::Dispatched && body.contains("location") &&
        body.value("location", "") != v.locationId())
        errors["location"] = "Location of a dispatched vehicle is managed by the dispatch workflow.";
    VehicleDetails d = readDetails(body, &v.details(), city, errors, id);

    std::optional<VehicleStatus> newStatus;
    if (body.contains("status")) {
        newStatus = parseVehicleStatus(body.value("status", ""));
        if (!newStatus) errors["status"] = "Unknown availability status.";
        else if (*newStatus == VehicleStatus::Dispatched && v.status() != VehicleStatus::Dispatched)
            errors["status"] = "Vehicles are dispatched from the Dispatch Center.";
        else if (*newStatus != VehicleStatus::Dispatched && v.status() == VehicleStatus::Dispatched)
            errors["status"] = "This vehicle is on an active dispatch; complete or cancel the dispatch first.";
    }
    // Validate type-specific attributes on a copy so a failed update changes nothing.
    std::unique_ptr<ResponseVehicle> probe = v.clone();
    if (body.contains("extra") && body["extra"].is_object()) probe->applyExtra(body["extra"], errors);
    if (!errors.empty()) throw ApiError::validation(errors);

    if (body.contains("extra") && body["extra"].is_object()) v.applyExtra(body["extra"], errors);
    v.setDetails(d);
    if (newStatus && *newStatus != v.status()) v.setMaintenance(*newStatus == VehicleStatus::Maintenance);
    return v;
}

json VehicleManager::remove(int id) {
    ResponseVehicle& v = get(id);
    if (v.status() == VehicleStatus::Dispatched)
        throw ApiError::conflict(v.code() + " is on an active dispatch and cannot be deleted.");
    json snapshot = v.toJson();
    store_.remove(id);
    rebuildRotations();
    return snapshot;
}

const ResponseVehicle& VehicleManager::restore(const json& snapshot) {
    auto v = vehicleFromJson(snapshot);
    int id = v->id();
    if (store_.contains(id)) throw ApiError::conflict("A vehicle with ID " + std::to_string(id) + " already exists.");
    for (const auto& other : all())
        if (toLower(other->code()) == toLower(v->code()))
            throw ApiError::conflict("Vehicle number " + v->code() + " is now used by another vehicle.");
    v->release();
    store_.insert(id, VehiclePtr(std::move(v)));
    rebuildRotations();
    return *find(id);
}

std::vector<VehicleManager::VehiclePtr> VehicleManager::query(const ListQuery& q, ListMeta& meta) const {
    std::vector<VehiclePtr> items = all();
    std::vector<VehiclePtr> filtered;
    std::string needle = toLower(q.q);
    if (!needle.empty()) {
        meta.searchMethod = "linear";
        auto hits = dsa::linearSearchAll(items, [&](const VehiclePtr& v) {
            return toLower(v->code()).find(needle) != std::string::npos ||
                   toLower(v->name()).find(needle) != std::string::npos ||
                   toLower(v->details().station).find(needle) != std::string::npos ||
                   toLower(v->locationId()).find(needle) != std::string::npos ||
                   toLower(v->details().operatorName).find(needle) != std::string::npos;
        }, &meta.searchStats);
        std::vector<VehiclePtr> tmp;
        for (auto i : hits) tmp.push_back(items[i]);
        items.swap(tmp);
    }
    for (const auto& v : items) {
        if (!q.type.empty() && toLower(toString(v->type())) != toLower(q.type)) continue;
        if (!q.status.empty() && toLower(toString(v->status())) != toLower(q.status)) continue;
        if (q.source == "sample" && !v->isSample()) continue;
        if (q.source == "operational" && v->isSample()) continue;
        filtered.push_back(v);
    }
    const std::string field = q.sort;
    auto less = [&](const VehiclePtr& a, const VehiclePtr& b) {
        if (field == "name" && a->name() != b->name()) return a->name() < b->name();
        if (field == "code" && a->code() != b->code()) return a->code() < b->code();
        if (field == "type" && a->type() != b->type()) return static_cast<int>(a->type()) < static_cast<int>(b->type());
        if (field == "status" && a->status() != b->status())
            return static_cast<int>(a->status()) < static_cast<int>(b->status());
        if (field == "location" && a->locationId() != b->locationId()) return a->locationId() < b->locationId();
        return a->id() < b->id();
    };
    const bool desc = q.descending;
    meta.sortStats = dsa::sortWith(q.algo, filtered, [&](const VehiclePtr& a, const VehiclePtr& b) {
        return desc ? less(b, a) : less(a, b);
    });
    meta.total = filtered.size();
    return filtered;
}

// ---- round robin ----------------------------------------------------------
void VehicleManager::rebuildRotations() {
    // Preserve the existing rotation order where possible, append new IDs,
    // drop deleted IDs.
    for (int t = 0; t < 3; ++t) {
        std::vector<int> previous = rotation_[t].toVector();
        std::vector<int> ids;
        for (int id : previous)
            if (const ResponseVehicle* v = find(id); v && static_cast<int>(v->type()) == t) ids.push_back(id);
        store_.inorder([&](const int& id, const VehiclePtr& v) {
            if (static_cast<int>(v->type()) != t) return;
            for (int x : ids)
                if (x == id) return;
            ids.push_back(id);
        });
        dsa::CircularQueue<int> cq(ids.size() + 8);  // spare capacity
        for (int id : ids) cq.enqueue(id);
        rotation_[t] = std::move(cq);
    }
}

int VehicleManager::preferredInRotation(VehicleType type, const std::vector<int>& tiedIds) const {
    // First vehicle in circular-queue order that is one of the tied candidates.
    for (int id : rotation_[static_cast<int>(type)].toVector())
        for (int t : tiedIds)
            if (t == id) return id;
    return tiedIds.empty() ? 0 : tiedIds.front();
}

void VehicleManager::advanceRotation(VehicleType type, int servedVehicleId) {
    auto& cq = rotation_[static_cast<int>(type)];
    // Rotate until the served vehicle is at the front, then once more so it
    // moves to the rear (it has just had its turn).
    for (std::size_t i = 0; i < cq.size(); ++i) {
        if (cq.front() == servedVehicleId) {
            cq.rotate();
            return;
        }
        cq.rotate();
    }
}

std::vector<int> VehicleManager::rotationOrder(VehicleType type) const {
    return rotation_[static_cast<int>(type)].toVector();
}

json VehicleManager::serialize(const std::string&) const {
    json records = json::array();
    for (const auto& v : all()) records.push_back(v->toJson());
    return makeEnvelope(nextId_, records);
}

void VehicleManager::deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) {
    store_.clear();
    nextId_ = data.value("nextId", 1);
    if (data.contains("records") && data["records"].is_array()) {
        for (const auto& r : data["records"]) {
            try {
                auto v = vehicleFromJson(r);
                int id = v->id();
                if (!store_.insert(id, VehiclePtr(std::move(v)))) {
                    warnings.push_back("Duplicate vehicle ID skipped: " + std::to_string(id));
                    continue;
                }
                if (id >= nextId_) nextId_ = id + 1;
            } catch (const std::exception&) {
                warnings.push_back("Skipped a malformed vehicle record.");
            }
        }
    }
    for (auto& cq : rotation_) cq.clear();
    rebuildRotations();
}

}  // namespace ercs
