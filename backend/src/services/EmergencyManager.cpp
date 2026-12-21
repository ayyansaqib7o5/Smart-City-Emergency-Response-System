#include "services/EmergencyManager.hpp"

#include <cctype>

#include "core/Validation.hpp"

namespace ercs {

int parseEmergencyCode(const std::string& text) {
    std::string t = toLower(trim(text));
    if (t.rfind("em-", 0) == 0) t = t.substr(3);
    else if (t.rfind("em", 0) == 0) t = t.substr(2);
    if (t.empty() || t.size() > 9) return 0;
    for (char c : t)
        if (!std::isdigit(static_cast<unsigned char>(c))) return 0;
    return std::stoi(t);
}

void EmergencyManager::indexInsert(const Emergency& e) {
    idIndex_.insert(e.id(), e.createdAt());
    if (e.isClosed()) addToHistory(e.id());
}

void EmergencyManager::addToHistory(int id) {
    if (!history_.contains(id)) history_.insertFront(id);  // newest first
}

Emergency& EmergencyManager::get(int id) {
    Emergency* e = store_.search(id);
    if (!e) throw ApiError::notFound("Emergency EM-" + std::to_string(id));
    return *e;
}
const Emergency& EmergencyManager::get(int id) const { return const_cast<EmergencyManager*>(this)->get(id); }

const Emergency& EmergencyManager::create(const json& body, const CityNetwork& city, const std::string& actor,
                                          std::int64_t now) {
    InputReader in(body);
    auto callerName = in.text("callerName", true, 2, 80, "Caller name");
    auto callerPhone = in.text("callerPhone", true, 7, 20, "Caller phone");
    auto typeText = in.text("type", true, 1, 20, "Emergency type");
    auto sevText = in.text("severity", true, 1, 20, "Severity");
    auto description = in.text("description", true, 5, 1000, "Description");
    auto location = in.text("location", true, 1, 40, "Location");
    auto people = in.integer("peopleAffected", true, 1, 10000, "People affected");

    if (callerName && !isValidPersonName(*callerName))
        in.addError("callerName", "Caller name may contain letters, spaces, dots, apostrophes and hyphens only.");
    if (callerPhone && !isValidPhone(*callerPhone))
        in.addError("callerPhone", "Enter a valid phone number (7-15 digits; +, -, spaces allowed).");
    auto type = typeText ? parseEmergencyType(*typeText) : std::nullopt;
    if (typeText && !type) in.addError("type", "Emergency type must be Medical, Fire or Police.");
    auto severity = sevText ? parseSeverity(*sevText) : std::nullopt;
    if (sevText && !severity) in.addError("severity", "Severity must be Critical, High, Medium or Low.");
    if (location && !city.hasLocation(*location))
        in.addError("location", "Select a location from the city network.");
    in.throwIfErrors();

    Emergency e(nextId_++, *callerName, *callerPhone, *type, *severity, *description, *location,
                static_cast<int>(*people), now, actor, false);
    int id = e.id();
    store_.insert(id, e);
    indexInsert(e);
    return *store_.search(id);
}

const Emergency& EmergencyManager::update(int id, const json& body, const CityNetwork& city, std::int64_t now) {
    Emergency& e = get(id);
    if (e.isClosed() && !(body.size() == 1 && body.contains("description")))
        throw ApiError::conflict(e.code() + " is " + toString(e.status()) +
                                 "; closed records cannot be edited (except the description).");
    InputReader in(body);
    auto callerName = in.text("callerName", false, 2, 80, "Caller name");
    auto callerPhone = in.text("callerPhone", false, 7, 20, "Caller phone");
    auto typeText = in.text("type", false, 1, 20, "Emergency type");
    auto sevText = in.text("severity", false, 1, 20, "Severity");
    auto description = in.text("description", false, 5, 1000, "Description");
    auto location = in.text("location", false, 1, 40, "Location");
    auto people = in.integer("peopleAffected", false, 1, 10000, "People affected");
    auto statusText = in.text("status", false, 1, 20, "Status");
    auto reason = in.text("closeReason", false, 0, 300, "Reason");

    if (callerName && !isValidPersonName(*callerName)) in.addError("callerName", "Enter a valid caller name.");
    if (callerPhone && !isValidPhone(*callerPhone)) in.addError("callerPhone", "Enter a valid phone number.");
    auto type = typeText ? parseEmergencyType(*typeText) : std::nullopt;
    if (typeText && !type) in.addError("type", "Emergency type must be Medical, Fire or Police.");
    auto severity = sevText ? parseSeverity(*sevText) : std::nullopt;
    if (sevText && !severity) in.addError("severity", "Severity must be Critical, High, Medium or Low.");
    if (location && !city.hasLocation(*location)) in.addError("location", "Select a location from the city network.");
    auto status = statusText ? parseEmergencyStatus(*statusText) : std::nullopt;
    if (statusText && (!status || (*status != EmergencyStatus::Cancelled && *status != e.status())))
        in.addError("status", "Status changes are made through the Dispatch Center; only cancelling a pending emergency is allowed here.");
    in.throwIfErrors();

    // Workflow rules are enforced by the Emergency class itself.
    if (type) e.setType(*type, now);
    if (location) e.setLocation(*location, now);
    if (severity && *severity != e.severity()) e.setSeverity(*severity, now);
    if (callerName || callerPhone)
        e.setCaller(callerName.value_or(e.callerName()), callerPhone.value_or(e.callerPhone()), now);
    if (description) e.setDescription(*description, now);
    if (people) e.setPeopleAffected(static_cast<int>(*people), now);
    if (status && *status == EmergencyStatus::Cancelled && e.status() != EmergencyStatus::Cancelled) {
        if (!e.isPending())
            throw ApiError::conflict(e.code() + " has an active dispatch; cancel it from the Dispatch Center.");
        e.markCancelled(reason.value_or("Cancelled by operator"), now);
        addToHistory(e.id());
    }
    return e;
}

Emergency EmergencyManager::remove(int id) {
    Emergency& e = get(id);
    if (e.isActive())
        throw ApiError::conflict(e.code() + " has an active dispatch. Complete or cancel the dispatch first.");
    Emergency copy = e;
    store_.remove(id);
    idIndex_.remove(id);
    history_.remove(id);
    return copy;
}

const Emergency& EmergencyManager::restore(const Emergency& e) {
    if (store_.contains(e.id())) throw ApiError::conflict("An emergency with ID " + e.code() + " already exists.");
    store_.insert(e.id(), e);
    indexInsert(e);
    return *store_.search(e.id());
}

const Emergency& EmergencyManager::insertNew(EmergencyType type, Severity severity, const std::string& callerName,
                                             const std::string& callerPhone, const std::string& description,
                                             const std::string& location, int people, std::int64_t createdAt,
                                             bool sample) {
    Emergency e(nextId_++, callerName, callerPhone, type, severity, description, location, people, createdAt,
                "system", sample);
    int id = e.id();
    store_.insert(id, e);
    indexInsert(e);
    return *store_.search(id);
}

long EmergencyManager::binaryFindIndex(int id, dsa::SearchStats& stats) const {
    std::vector<int> sortedIds = idIndex_.inorder();  // BST inorder = ascending
    return dsa::binarySearch(sortedIds, id, &stats);
}

bool EmergencyManager::lessBy(const std::string& field, const Emergency& a, const Emergency& b) {
    auto tie = [&]() { return a.id() < b.id(); };
    if (field == "severity") {
        if (a.severity() != b.severity()) return severityRank(a.severity()) < severityRank(b.severity());
        if (a.createdAt() != b.createdAt()) return a.createdAt() < b.createdAt();
        return tie();
    }
    if (field == "createdAt") return a.createdAt() != b.createdAt() ? a.createdAt() < b.createdAt() : tie();
    if (field == "completedAt") return a.completedAt() != b.completedAt() ? a.completedAt() < b.completedAt() : tie();
    if (field == "status") return a.status() != b.status() ? statusRank(a.status()) < statusRank(b.status()) : tie();
    if (field == "type") return a.type() != b.type() ? toString(a.type()) < toString(b.type()) : tie();
    if (field == "location") return a.locationId() != b.locationId() ? a.locationId() < b.locationId() : tie();
    if (field == "peopleAffected")
        return a.peopleAffected() != b.peopleAffected() ? a.peopleAffected() < b.peopleAffected() : tie();
    return tie();  // "id"
}

std::vector<Emergency> EmergencyManager::query(ListQuery q, ListMeta& meta) const {
    std::vector<Emergency> items;
    int codeId = q.q.empty() ? 0 : parseEmergencyCode(q.q);

    if (codeId > 0) {
        // Exact ID search: binary search on the sorted ID sequence from the BST.
        meta.searchMethod = "binary";
        if (binaryFindIndex(codeId, meta.searchStats) >= 0) items.push_back(*store_.search(codeId));
    } else {
        items = store_.values();
    }

    auto matchesFilters = [&](const Emergency& e) {
        if (!q.type.empty() && toLower(toString(e.type())) != toLower(q.type)) return false;
        if (!q.severity.empty() && toLower(toString(e.severity())) != toLower(q.severity)) return false;
        if (!q.status.empty() && toLower(toString(e.status())) != toLower(q.status)) return false;
        if (q.scope == "open" && e.isClosed()) return false;
        if (q.scope == "pending" && !e.isPending()) return false;
        if (q.scope == "active" && !e.isActive()) return false;
        if (q.scope == "history" && !e.isClosed()) return false;
        if (q.source == "sample" && !e.isSample()) return false;
        if (q.source == "operational" && e.isSample()) return false;
        if (q.from > 0 && e.createdAt() < q.from) return false;
        if (q.to > 0 && e.createdAt() > q.to) return false;
        return true;
    };

    std::vector<Emergency> filtered;
    if (codeId == 0 && !q.q.empty()) {
        // Free text: linear search across several fields.
        meta.searchMethod = "linear";
        std::string needle = toLower(q.q);
        auto hits = dsa::linearSearchAll(items, [&](const Emergency& e) {
            return toLower(e.callerName()).find(needle) != std::string::npos ||
                   e.callerPhone().find(needle) != std::string::npos ||
                   toLower(e.description()).find(needle) != std::string::npos ||
                   toLower(e.locationId()).find(needle) != std::string::npos ||
                   toLower(toString(e.type())).find(needle) != std::string::npos ||
                   toLower(e.code()).find(needle) != std::string::npos;
        }, &meta.searchStats);
        for (auto i : hits)
            if (matchesFilters(items[i])) filtered.push_back(items[i]);
    } else {
        for (const auto& e : items)
            if (matchesFilters(e)) filtered.push_back(e);
    }

    const std::string field = q.sort;
    const bool desc = q.descending;
    meta.sortStats = dsa::sortWith(q.algo, filtered, [&](const Emergency& a, const Emergency& b) {
        return desc ? lessBy(field, b, a) : lessBy(field, a, b);
    });
    meta.total = filtered.size();
    return filtered;
}

std::vector<Emergency> EmergencyManager::historyList() const {
    std::vector<Emergency> out;
    history_.forEach([&](int id) {  // sequential linked-list traversal
        if (const Emergency* e = store_.search(id)) out.push_back(*e);
    });
    return out;
}

json EmergencyManager::serialize(const std::string&) const {
    json records = json::array();
    for (int id : idIndex_.inorder()) records.push_back(store_.search(id)->toJson());
    return makeEnvelope(nextId_, records);
}

void EmergencyManager::deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) {
    store_.clear();
    idIndex_.clear();
    history_.clear();
    nextId_ = data.value("nextId", 1001);
    if (!data.contains("records") || !data["records"].is_array()) return;
    std::vector<Emergency> closed;
    for (const auto& r : data["records"]) {
        try {
            Emergency e = Emergency::fromJson(r);
            if (!store_.insert(e.id(), e)) {
                warnings.push_back("Duplicate emergency ID skipped: " + e.code());
                continue;
            }
            idIndex_.insert(e.id(), e.createdAt());
            if (e.isClosed()) closed.push_back(e);
            if (e.id() >= nextId_) nextId_ = e.id() + 1;
        } catch (const std::exception&) {
            warnings.push_back("Skipped a malformed emergency record.");
        }
    }
    // Rebuild history newest-first: sort closed records by completion time
    // ascending and insert each at the front of the linked list.
    dsa::SortStats s;
    dsa::mergeSort(closed, [](const Emergency& a, const Emergency& b) { return lessBy("completedAt", a, b); }, s);
    for (const auto& e : closed) history_.insertFront(e.id());
}

}  // namespace ercs
