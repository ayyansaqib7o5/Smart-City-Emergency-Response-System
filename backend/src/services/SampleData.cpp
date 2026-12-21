#include "services/SampleData.hpp"

#include "core/Validation.hpp"
#include "services/DispatchManager.hpp"
#include "services/EmergencyManager.hpp"
#include "services/VehicleManager.hpp"

namespace ercs::sample {

json locations() {
    // x / y are SVG map coordinates (viewBox 0 0 1000 620); west is left.
    struct L { const char* id; const char* name; const char* cat; double x, y; const char* desc; };
    const L list[] = {
        {"F-6", "Sector F-6", "Residential", 780, 170, "Supermarket area and embassies road (simulated node)."},
        {"F-7", "Sector F-7", "Residential", 665, 170, "Jinnah Super market area (simulated node)."},
        {"F-8", "Sector F-8", "Residential", 550, 170, "Residential sector with courts area (simulated node)."},
        {"F-9", "F-9 Park", "Landmark", 435, 170, "Large public park in the city centre (simulated node)."},
        {"F-10", "Sector F-10", "Residential", 320, 170, "Residential sector with markaz (simulated node)."},
        {"F-11", "Sector F-11", "Residential", 205, 170, "North-western residential sector (simulated node)."},
        {"BLUE_AREA", "Blue Area", "Commercial", 760, 240, "Central business district along the main avenue (simulated node)."},
        {"G-6", "Sector G-6", "Residential", 780, 300, "Older residential sector near the markets (simulated node)."},
        {"G-7", "Sector G-7", "Residential", 665, 300, "Residential sector with offices (simulated node)."},
        {"G-8", "Sector G-8", "Medical Hub", 550, 300, "Hospital and medical services hub (simulated node)."},
        {"G-9", "Sector G-9", "Commercial", 435, 300, "Busy markaz and commercial centre (simulated node)."},
        {"G-10", "Sector G-10", "Residential", 320, 300, "Residential sector (simulated node)."},
        {"G-11", "Sector G-11", "Residential", 205, 300, "Western residential sector (simulated node)."},
        {"H-8", "Sector H-8", "Institutional", 550, 430, "Educational and institutional sector (simulated node)."},
        {"H-9", "Sector H-9", "Institutional", 435, 430, "Markets and institutions (simulated node)."},
        {"I-8", "Sector I-8", "Residential", 550, 540, "South-eastern residential sector (simulated node)."},
        {"I-9", "Sector I-9", "Industrial", 435, 540, "Industrial and logistics area (simulated node)."},
        {"I-10", "Sector I-10", "Industrial", 320, 540, "Industrial area with warehouses (simulated node)."},
        {"ZERO_POINT", "Zero Point", "Interchange", 880, 330, "Major interchange on the expressway (simulated node)."},
        {"FAIZABAD", "Faizabad", "Interchange", 900, 520, "Interchange towards the twin city (simulated node)."},
    };
    json records = json::array();
    for (const auto& l : list)
        records.push_back({{"id", l.id}, {"name", l.name}, {"category", l.cat}, {"x", l.x}, {"y", l.y},
                           {"description", l.desc}});
    return {{"nextId", 0}, {"records", records}};
}

json roads() {
    struct R { const char* a; const char* b; double km; const char* name; };
    const R list[] = {
        {"F-6", "F-7", 2.3, "Margalla Road (F-6/F-7)"},      {"F-7", "F-8", 2.4, "Margalla Road (F-7/F-8)"},
        {"F-8", "F-9", 2.4, "Margalla Road (F-8/F-9)"},      {"F-9", "F-10", 2.5, "Margalla Road (F-9/F-10)"},
        {"F-10", "F-11", 2.3, "Margalla Road (F-10/F-11)"},  {"G-6", "G-7", 2.3, "Service Road North (G-6/G-7)"},
        {"G-7", "G-8", 2.4, "Service Road North (G-7/G-8)"}, {"G-8", "G-9", 2.4, "Service Road North (G-8/G-9)"},
        {"G-9", "G-10", 2.5, "Service Road North (G-9/G-10)"}, {"G-10", "G-11", 2.3, "Service Road North (G-10/G-11)"},
        {"F-6", "BLUE_AREA", 1.5, "7th Avenue (north)"},     {"BLUE_AREA", "G-6", 1.3, "7th Avenue (south)"},
        {"F-7", "G-7", 2.7, "Jinnah Avenue link (F-7/G-7)"}, {"F-8", "G-8", 2.7, "Jinnah Avenue link (F-8/G-8)"},
        {"F-9", "G-9", 2.8, "9th Avenue (north)"},           {"F-10", "G-10", 2.7, "Jinnah Avenue link (F-10/G-10)"},
        {"F-11", "G-11", 2.7, "Jinnah Avenue link (F-11/G-11)"}, {"BLUE_AREA", "ZERO_POINT", 3.2, "Jinnah Avenue (east)"},
        {"G-6", "ZERO_POINT", 2.2, "Khayaban Link (G-6)"},  {"ZERO_POINT", "FAIZABAD", 4.0, "Expressway (north section)"},
        {"ZERO_POINT", "H-8", 7.2, "Kashmir Highway (east)"}, {"G-8", "H-8", 2.7, "Kashmir Highway link (G-8/H-8)"},
        {"G-9", "H-9", 2.7, "9th Avenue (south)"},           {"H-8", "H-9", 2.4, "Service Road (H-8/H-9)"},
        {"H-8", "I-8", 2.3, "Link Road (H-8/I-8)"},          {"H-9", "I-9", 2.3, "Link Road (H-9/I-9)"},
        {"I-8", "I-9", 2.4, "IJP Road (I-8/I-9)"},           {"I-9", "I-10", 2.5, "IJP Road (I-9/I-10)"},
        {"I-8", "FAIZABAD", 7.3, "IJP Road (east)"},         {"H-9", "I-10", 3.3, "Industrial Link (H-9/I-10)"},
    };
    json records = json::array();
    int id = 1;
    for (const auto& r : list)
        records.push_back({{"id", id++}, {"from", r.a}, {"to", r.b}, {"distanceKm", r.km}, {"name", r.name},
                           {"closed", false}});
    return {{"nextId", id}, {"records", records}};
}

json hospitals() {
    struct H { const char* name; const char* loc; const char* contact; int total, avail; const char* status;
               std::vector<std::string> spec; };
    const H list[] = {
        {"Capital General Hospital", "G-8", "000-5550101", 450, 96, "Operational", {"Emergency", "Trauma", "Cardiac"}},
        {"Margalla Medical Complex", "F-8", "000-5550102", 220, 41, "Operational", {"Emergency", "Orthopaedics"}},
        {"Blue Area Trauma Centre", "BLUE_AREA", "000-5550103", 120, 0, "Operational", {"Trauma", "Surgery"}},
        {"Federal Care Hospital", "G-6", "000-5550104", 300, 58, "Operational", {"Emergency", "General Medicine"}},
        {"Crescent Children's Hospital", "F-7", "000-5550105", 90, 17, "Operational", {"Paediatrics"}},
        {"Northern Heart Institute", "F-10", "000-5550106", 150, 22, "Operational", {"Cardiac"}},
        {"Kohsar Community Hospital", "G-10", "000-5550107", 160, 35, "Operational", {"Emergency", "Maternity"}},
        {"H-8 Burns & Trauma Unit", "H-8", "000-5550108", 80, 9, "Operational", {"Burns", "Trauma"}},
        {"Rawal Teaching Hospital", "I-8", "000-5550109", 260, 64, "Operational", {"Emergency", "Neurology"}},
        {"Faizabad District Hospital", "FAIZABAD", "000-5550110", 180, 27, "Operational", {"Emergency", "General Medicine"}},
        {"Westridge Clinic", "I-10", "000-5550111", 60, 12, "Closed", {"Outpatient"}},
    };
    json records = json::array();
    int id = 1;
    for (const auto& h : list)
        records.push_back({{"id", id++}, {"name", h.name}, {"location", h.loc}, {"contact", h.contact},
                           {"totalCapacity", h.total}, {"availableCapacity", h.avail}, {"status", h.status},
                           {"specialties", h.spec}, {"sample", true}});
    return {{"nextId", id}, {"records", records}};
}

json vehicles() {
    struct V { const char* code; const char* name; const char* type; const char* station; const char* loc;
               int cap; const char* op; const char* phone; json extra; const char* status; };
    const V list[] = {
        {"ISB-AMB-101", "Rescue Ambulance 101", "Ambulance", "G-8 Medical Station", "G-8", 2, "Imran Saeed", "0000-5550111", {{"lifeSupport", "Advanced"}}, "Available"},
        {"ISB-AMB-102", "Rescue Ambulance 102", "Ambulance", "G-8 Medical Station", "G-8", 2, "Bilal Ahmed", "0000-5550112", {{"lifeSupport", "Basic"}}, "Available"},
        {"ISB-AMB-103", "Rescue Ambulance 103", "Ambulance", "F-7 Ambulance Post", "F-7", 2, "Kashif Mehmood", "0000-5550113", {{"lifeSupport", "Advanced"}}, "Available"},
        {"ISB-AMB-104", "Rescue Ambulance 104", "Ambulance", "I-9 Ambulance Post", "I-9", 2, "Waqas Haider", "0000-5550114", {{"lifeSupport", "Basic"}}, "Available"},
        {"ISB-AMB-105", "Rescue Ambulance 105", "Ambulance", "G-11 Ambulance Post", "G-11", 2, "Adnan Rafiq", "0000-5550115", {{"lifeSupport", "Advanced"}}, "Available"},
        {"ISB-AMB-106", "Rescue Ambulance 106", "Ambulance", "Faizabad Ambulance Post", "FAIZABAD", 2, "Junaid Akram", "0000-5550116", {{"lifeSupport", "Basic"}}, "Maintenance"},
        {"ISB-FIRE-201", "Fire Tender 201", "Fire Truck", "Blue Area Fire Station", "BLUE_AREA", 6, "Shahid Nawaz", "0000-5550121", {{"waterCapacityLitres", 9000}}, "Available"},
        {"ISB-FIRE-202", "Fire Tender 202", "Fire Truck", "G-9 Fire Station", "G-9", 6, "Asif Iqbal", "0000-5550122", {{"waterCapacityLitres", 8000}}, "Available"},
        {"ISB-FIRE-203", "Fire Tender 203", "Fire Truck", "I-10 Industrial Fire Station", "I-10", 8, "Naveed Akhtar", "0000-5550123", {{"waterCapacityLitres", 12000}}, "Available"},
        {"ISB-FIRE-204", "Fire Tender 204", "Fire Truck", "F-10 Fire Station", "F-10", 6, "Rizwan Ali", "0000-5550124", {{"waterCapacityLitres", 8000}}, "Available"},
        {"ISB-POL-301", "Patrol Unit 301", "Police Vehicle", "F-6 Police Station", "F-6", 4, "Inspector Salman Khan", "0000-5550131", {{"unitType", "Patrol"}}, "Available"},
        {"ISB-POL-302", "Rapid Response 302", "Police Vehicle", "G-10 Police Station", "G-10", 4, "Inspector Farhan Aziz", "0000-5550132", {{"unitType", "Rapid Response"}}, "Available"},
        {"ISB-POL-303", "Patrol Unit 303", "Police Vehicle", "H-9 Police Station", "H-9", 3, "Sub-Inspector Ali Raza", "0000-5550133", {{"unitType", "Patrol"}}, "Available"},
        {"ISB-POL-304", "Highway Patrol 304", "Police Vehicle", "Zero Point Highway Post", "ZERO_POINT", 3, "Inspector Danish Malik", "0000-5550134", {{"unitType", "Rapid Response"}}, "Available"},
    };
    json records = json::array();
    int id = 1;
    for (const auto& v : list)
        records.push_back({{"id", id++}, {"code", v.code}, {"name", v.name}, {"type", v.type}, {"station", v.station},
                           {"location", v.loc}, {"capacity", v.cap}, {"operatorName", v.op},
                           {"operatorContact", v.phone}, {"extra", v.extra}, {"status", v.status},
                           {"currentDispatchId", 0}, {"sample", true}});
    return {{"nextId", id}, {"records", records}};
}

void runScenario(EmergencyManager& em, DispatchManager& dm, VehicleManager& vm, std::int64_t now) {
    const std::int64_t MIN = 60, HOUR = 3600, DAY = 86400;
    auto vehicleId = [&](const std::string& code) {
        for (const auto& v : vm.all())
            if (v->code() == code) return v->id();
        throw std::runtime_error("sample vehicle missing: " + code);
    };
    auto add = [&](EmergencyType t, Severity s, const char* caller, const char* phone, const char* desc,
                   const char* loc, int people, std::int64_t ago) {
        return em.insertNew(t, s, caller, phone, desc, loc, people, now - ago, true).id();
    };
    auto completed = [&](int eid, const char* vcode, std::int64_t at, std::int64_t duration, int hospital) {
        int did = dm.assign(eid, vehicleId(vcode), hospital, "system", at, true).id();
        dm.markOnTheWay(did, at + 2 * MIN);
        dm.complete(did, -1, at + duration);
    };
    using T = EmergencyType;
    using S = Severity;

    // --- closed history (completed / cancelled) ---
    int e1 = add(T::Medical, S::Critical, "Ahmed Raza", "0000-5551001", "Elderly man with severe chest pain, became unconscious at home.", "F-8", 1, 12 * DAY);
    completed(e1, "ISB-AMB-103", now - 12 * DAY + 3 * MIN, 48 * MIN, -1);
    int e2 = add(T::Fire, S::High, "Sana Tariq", "0000-5551002", "Kitchen fire in apartment block, smoke reported on third floor.", "G-9", 6, 11 * DAY);
    completed(e2, "ISB-FIRE-202", now - 11 * DAY + 2 * MIN, 75 * MIN, 0);
    int e3 = add(T::Medical, S::High, "Usman Ali", "0000-5551003", "Road traffic accident, two injured motorcyclists near the signal.", "I-9", 2, 8 * DAY);
    completed(e3, "ISB-AMB-104", now - 8 * DAY + 4 * MIN, 55 * MIN, -1);
    int e4 = add(T::Fire, S::Critical, "Kamran Javed", "0000-5551004", "Warehouse fire in industrial area, spreading to neighbouring unit.", "I-10", 12, 6 * DAY);
    completed(e4, "ISB-FIRE-203", now - 6 * DAY + 2 * MIN, 150 * MIN, 0);
    int e5 = add(T::Police, S::High, "Ayesha Siddiqui", "0000-5551005", "Street robbery at gunpoint, suspect fled on foot towards the markaz.", "G-10", 1, 5 * DAY);
    completed(e5, "ISB-POL-302", now - 5 * DAY + 3 * MIN, 40 * MIN, 0);
    int e6 = add(T::Medical, S::Critical, "Omar Farooq", "0000-5551006", "Cardiac arrest at office building, bystander CPR in progress.", "G-7", 1, 1 * DAY);
    completed(e6, "ISB-AMB-101", now - 1 * DAY + 2 * MIN, 42 * MIN, -1);

    int e7 = add(T::Medical, S::Low, "Rabia Noor", "0000-5551007", "Minor fall at home, possible wrist fracture.", "F-10", 1, 3 * DAY);
    em.get(e7).markCancelled("Caller arranged private transport", now - 3 * DAY + 10 * MIN);
    em.addToHistory(e7);

    int e8 = add(T::Police, S::Low, "Zainab Hussain", "0000-5551008", "Noise complaint and verbal dispute between neighbours.", "H-9", 3, 2 * DAY);
    int d8 = dm.assign(e8, vehicleId("ISB-POL-303"), 0, "system", now - 2 * DAY + 5 * MIN, true).id();
    dm.cancel(d8, "Dispute resolved before arrival", false, now - 2 * DAY + 15 * MIN);

    // --- active dispatches ---
    int e9 = add(T::Fire, S::High, "Tariq Mahmood", "0000-5551009", "Electrical fire in commercial plaza basement, building evacuated.", "BLUE_AREA", 15, 40 * MIN);
    int d9 = dm.assign(e9, vehicleId("ISB-FIRE-201"), 0, "system", now - 37 * MIN, true).id();
    dm.markOnTheWay(d9, now - 35 * MIN);
    int e10 = add(T::Medical, S::High, "Saima Akhtar", "0000-5551010", "Construction worker fell from scaffolding, leg injury.", "H-8", 1, 25 * MIN);
    dm.assign(e10, vehicleId("ISB-AMB-102"), -1, "system", now - 22 * MIN, true);
    int e11 = add(T::Police, S::Critical, "Hamza Qureshi", "0000-5551011", "Multi-vehicle collision blocking the expressway, aggressive driver on scene.", "FAIZABAD", 4, 15 * MIN);
    int d11 = dm.assign(e11, vehicleId("ISB-POL-304"), 0, "system", now - 13 * MIN, true).id();
    dm.markOnTheWay(d11, now - 12 * MIN);

    // --- pending (waiting for an operator to dispatch) ---
    add(T::Medical, S::Critical, "Mariam Iqbal", "0000-5551012", "Severe allergic reaction, patient has difficulty breathing.", "F-6", 1, 6 * MIN);
    add(T::Fire, S::Low, "Nadia Aslam", "0000-5551013", "Smoke from rubbish container near the market.", "G-6", 1, 12 * MIN);
    add(T::Police, S::Medium, "Faisal Mehmood", "0000-5551014", "Suspicious unattended bag reported at a bus stop.", "I-8", 20, 9 * MIN);
    add(T::Medical, S::Medium, "Hira Khan", "0000-5551015", "Diabetic patient feeling faint and confused.", "F-11", 1, 3 * MIN);
    (void)HOUR;
}

}  // namespace ercs::sample
