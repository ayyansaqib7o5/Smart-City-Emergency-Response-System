#include "services/HospitalManager.hpp"

#include "core/Validation.hpp"

namespace ercs {

namespace {
struct HospitalInput {
    std::optional<std::string> name, location, contact;
    std::optional<std::int64_t> total, available;
    std::optional<HospitalStatus> status;
    std::optional<std::vector<std::string>> specialties;
};

HospitalInput readHospital(const json& body, bool required, const CityNetwork& city) {
    InputReader in(body);
    HospitalInput h;
    h.name = in.text("name", required, 3, 100, "Hospital name");
    h.location = in.text("location", required, 1, 40, "Location");
    h.contact = in.text("contact", required, 7, 20, "Contact number");
    h.total = in.integer("totalCapacity", required, 1, 5000, "Total capacity");
    h.available = in.integer("availableCapacity", required, 0, 5000, "Available capacity");
    if (h.location && !city.hasLocation(*h.location)) in.addError("location", "Select a location from the city network.");
    if (h.contact && !isValidPhone(*h.contact)) in.addError("contact", "Enter a valid contact number.");
    if (in.has("status")) {
        h.status = parseHospitalStatus(body.value("status", ""));
        if (!h.status) in.addError("status", "Status must be Operational or Closed.");
    }
    if (in.has("specialties")) {
        if (!body["specialties"].is_array()) in.addError("specialties", "Specialties must be a list.");
        else {
            std::vector<std::string> list;
            for (const auto& s : body["specialties"]) {
                if (!s.is_string() || trim(s.get<std::string>()).empty() || s.get<std::string>().size() > 40) {
                    in.addError("specialties", "Each specialty must be 1-40 characters.");
                    break;
                }
                list.push_back(trim(s.get<std::string>()));
            }
            if (list.size() > 12) in.addError("specialties", "At most 12 specialties.");
            h.specialties = list;
        }
    }
    in.throwIfErrors();
    return h;
}
}  // namespace

Hospital& HospitalManager::get(int id) {
    Hospital* h = store_.search(id);
    if (!h) throw ApiError::notFound("Hospital #" + std::to_string(id));
    return *h;
}

const Hospital& HospitalManager::create(const json& body, const CityNetwork& city) {
    HospitalInput in = readHospital(body, true, city);
    if (*in.available > *in.total)
        throw ApiError::validation({{"availableCapacity", "Available capacity cannot exceed total capacity."}});
    for (const auto& h : all())
        if (toLower(h.name()) == toLower(*in.name))
            throw ApiError::validation({{"name", "A hospital with this name already exists."}});
    Hospital h(nextId_++, *in.name, *in.location, *in.contact, static_cast<int>(*in.total),
               static_cast<int>(*in.available), in.specialties.value_or(std::vector<std::string>{}), false);
    if (in.status) h.setStatus(*in.status);
    int id = h.id();
    store_.insert(id, h);
    return *store_.search(id);
}

const Hospital& HospitalManager::update(int id, const json& body, const CityNetwork& city) {
    Hospital& h = get(id);
    HospitalInput in = readHospital(body, false, city);
    int total = static_cast<int>(in.total.value_or(h.totalCapacity()));
    int available = static_cast<int>(in.available.value_or(h.availableCapacity()));
    if (available > total)
        throw ApiError::validation({{"availableCapacity", "Available capacity cannot exceed total capacity."}});
    if (in.name)
        for (const auto& other : all())
            if (other.id() != id && toLower(other.name()) == toLower(*in.name))
                throw ApiError::validation({{"name", "A hospital with this name already exists."}});
    h.setCapacity(total, available);
    h.setDetails(in.name.value_or(h.name()), in.location.value_or(h.locationId()), in.contact.value_or(h.contact()),
                 in.specialties.value_or(h.specialties()));
    if (in.status) h.setStatus(*in.status);
    return h;
}

const Hospital& HospitalManager::setCapacity(int id, const json& body) {
    Hospital& h = get(id);
    InputReader in(body);
    auto available = in.integer("availableCapacity", true, 0, 5000, "Available capacity");
    in.throwIfErrors();
    h.setCapacity(h.totalCapacity(), static_cast<int>(*available));
    return h;
}

Hospital HospitalManager::remove(int id) {
    Hospital copy = get(id);
    store_.remove(id);
    return copy;
}

const Hospital& HospitalManager::restore(const Hospital& h) {
    if (store_.contains(h.id())) throw ApiError::conflict("A hospital with this ID already exists.");
    store_.insert(h.id(), h);
    return *store_.search(h.id());
}

std::vector<Hospital> HospitalManager::all() const {
    std::vector<Hospital> v = store_.values();
    dsa::SortStats s;
    dsa::quickSort(v, [](const Hospital& a, const Hospital& b) { return a.id() < b.id(); }, s);
    return v;
}

std::vector<Hospital> HospitalManager::query(const ListQuery& q, ListMeta& meta) const {
    std::vector<Hospital> items = all();
    std::vector<Hospital> filtered;
    std::string needle = toLower(q.q);
    if (!needle.empty()) meta.searchMethod = "linear";
    for (const auto& h : items) {
        if (!needle.empty()) {
            ++meta.searchStats.comparisons;
            bool hit = toLower(h.name()).find(needle) != std::string::npos ||
                       toLower(h.locationId()).find(needle) != std::string::npos ||
                       h.contact().find(needle) != std::string::npos;
            for (const auto& s : h.specialties()) hit |= toLower(s).find(needle) != std::string::npos;
            if (!hit) continue;
        }
        if (!q.availability.empty() && toLower(h.availability()) != toLower(q.availability)) continue;
        if (!q.status.empty() && toLower(toString(h.status())) != toLower(q.status)) continue;
        if (q.source == "sample" && !h.isSample()) continue;
        if (q.source == "operational" && h.isSample()) continue;
        filtered.push_back(h);
    }
    const std::string field = q.sort;
    auto less = [&](const Hospital& a, const Hospital& b) {
        if (field == "name" && a.name() != b.name()) return a.name() < b.name();
        if (field == "availableCapacity" && a.availableCapacity() != b.availableCapacity())
            return a.availableCapacity() < b.availableCapacity();
        if (field == "totalCapacity" && a.totalCapacity() != b.totalCapacity())
            return a.totalCapacity() < b.totalCapacity();
        if (field == "occupancy" && a.occupancyPercent() != b.occupancyPercent())
            return a.occupancyPercent() < b.occupancyPercent();
        if (field == "location" && a.locationId() != b.locationId()) return a.locationId() < b.locationId();
        return a.id() < b.id();
    };
    const bool desc = q.descending;
    meta.sortStats = dsa::sortWith(q.algo, filtered, [&](const Hospital& a, const Hospital& b) {
        return desc ? less(b, a) : less(a, b);
    });
    meta.total = filtered.size();
    return filtered;
}

json HospitalManager::serialize(const std::string&) const {
    json records = json::array();
    for (const auto& h : all()) records.push_back(h.toJson());
    return makeEnvelope(nextId_, records);
}

void HospitalManager::deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) {
    store_.clear();
    nextId_ = data.value("nextId", 1);
    if (!data.contains("records") || !data["records"].is_array()) return;
    for (const auto& r : data["records"]) {
        try {
            Hospital h = Hospital::fromJson(r);
            if (!store_.insert(h.id(), h)) {
                warnings.push_back("Duplicate hospital ID skipped.");
                continue;
            }
            if (h.id() >= nextId_) nextId_ = h.id() + 1;
        } catch (const std::exception&) {
            warnings.push_back("Skipped a malformed hospital record.");
        }
    }
}

}  // namespace ercs
