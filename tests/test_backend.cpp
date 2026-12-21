// Backend workflow tests: managers driven directly against a temporary data
// folder (authentication, emergencies, dispatch, persistence, reports, undo).
#include <fstream>

#include "TestFramework.hpp"
#include "TestSupport.hpp"
#include "core/Crypto.hpp"
#include "core/Time.hpp"

using namespace ercs;
using namespace testsupport;

static bool throwsStatus(int status, const std::function<void()>& fn) {
    try {
        fn();
    } catch (const ApiError& e) {
        return e.status() == status;
    }
    return false;
}

// ------------------------------------------------------------------ crypto
TEST(Crypto, PasswordHashingAndTokens) {
    std::string h1 = crypto::hashPassword("Secure123", 1000);
    std::string h2 = crypto::hashPassword("Secure123", 1000);
    CHECK(h1 != h2);  // random salt
    CHECK(h1.rfind("pbkdf2_sha256$1000$", 0) == 0);
    CHECK(h1.find("Secure123") == std::string::npos);
    CHECK(crypto::verifyPassword("Secure123", h1));
    CHECK(!crypto::verifyPassword("secure123", h1));
    CHECK(!crypto::verifyPassword("Secure123", "garbage"));
    CHECK_EQ(crypto::randomToken(32).size(), 64u);
    CHECK(crypto::randomToken(32) != crypto::randomToken(32));
    bool ok = false;
    CHECK(crypto::base64Decode(crypto::base64Encode({1, 2, 3, 250}), &ok) == (std::vector<unsigned char>{1, 2, 3, 250}));
    CHECK(ok);
}

// ------------------------------------------------------------------ auth
TEST(Auth, FirstRunSetupLoginLogout) {
    TempDir dir;
    auto cc = makeCenter(dir);
    auto& auth = cc->auth();
    CHECK(auth.setupRequired());
    const Admin& a = auth.createAdmin(adminBody("ayyan"), "initial-setup", time::now());
    CHECK_EQ(a.username(), std::string("ayyan"));
    CHECK(!auth.setupRequired());
    CHECK(!a.toPublicJson().contains("passwordHash"));  // never exposed

    UserSession s = auth.login("ayyan", "Secure123", time::now());
    CHECK_EQ(s.token.size(), 64u);
    CHECK(s.csrfToken != s.token);
    CHECK(auth.validate(s.token, time::now()) != nullptr);
    CHECK(auth.login("AYYAN@example.com", "Secure123", time::now()).adminId == a.id());  // email login
    auth.logout(s.token);
    CHECK(auth.validate(s.token, time::now()) == nullptr);
}

TEST(Auth, ValidationAndWrongPassword) {
    TempDir dir;
    auto cc = makeCenter(dir, false);
    auto& auth = cc->auth();
    auth.createAdmin(adminBody("ayyan"), "setup", time::now());
    CHECK(throwsStatus(422, [&] { auth.createAdmin(adminBody("ayyan"), "x", time::now()); }));  // duplicate
    CHECK(throwsStatus(422, [&] { auth.createAdmin(adminBody("weak", "password"), "x", time::now()); }));
    json mismatch = adminBody("taha");
    mismatch["confirmPassword"] = "Other1234";
    CHECK(throwsStatus(422, [&] { auth.createAdmin(mismatch, "x", time::now()); }));
    CHECK(throwsStatus(401, [&] { auth.login("ayyan", "Wrong1234", time::now()); }));
    CHECK(throwsStatus(401, [&] { auth.login("nobody", "Secure123", time::now()); }));
}

TEST(Auth, LockoutAfterRepeatedFailures) {
    TempDir dir;
    auto cc = makeCenter(dir, false);
    auto& auth = cc->auth();
    auth.createAdmin(adminBody("mahnoor"), "setup", time::now());
    std::int64_t now = time::now();
    for (int i = 0; i < AuthManager::kMaxFailures; ++i)
        CHECK(throwsStatus(401, [&] { auth.login("mahnoor", "Wrong1234", now); }));
    CHECK(throwsStatus(429, [&] { auth.login("mahnoor", "Secure123", now); }));  // locked even with right password
    CHECK(auth.login("mahnoor", "Secure123", now + AuthManager::kLockoutSeconds + 1).adminId > 0);
}

TEST(Auth, SessionIdleExpiry) {
    TempDir dir;
    auto cc = makeCenter(dir, false);
    auto& auth = cc->auth();
    auth.createAdmin(adminBody("ayyan"), "setup", time::now());
    std::int64_t now = time::now();
    UserSession s = auth.login("ayyan", "Secure123", now);
    CHECK(auth.validate(s.token, now + 60) != nullptr);
    CHECK(auth.validate(s.token, now + 60 + AuthManager::kIdleTimeout + 1) == nullptr);
}

TEST(Auth, AdminManagementRules) {
    TempDir dir;
    auto cc = makeCenter(dir, false);
    auto& auth = cc->auth();
    int first = auth.createAdmin(adminBody("ayyan"), "setup", time::now()).id();
    CHECK(throwsStatus(409, [&] { auth.deleteAdmin(first, first); }));                       // self
    CHECK(throwsStatus(409, [&] { auth.updateAdmin(first, {{"active", false}}, first); }));  // self deactivate
    int second = auth.createAdmin(adminBody("taha"), "ayyan", time::now()).id();
    CHECK_EQ(auth.activeAdminCount(), 2);
    auth.updateAdmin(second, {{"active", false}}, first);
    CHECK_EQ(auth.activeAdminCount(), 1);
    CHECK(throwsStatus(403, [&] { auth.login("taha", "Secure123", time::now()); }));  // deactivated
    // second admin cannot remove the only active admin
    CHECK(throwsStatus(409, [&] { auth.deleteAdmin(first, second); }));
    auth.deleteAdmin(second, first);
    CHECK(auth.findById(second) == nullptr);
}

TEST(Auth, ChangePasswordRevokesOtherSessions) {
    TempDir dir;
    auto cc = makeCenter(dir, false);
    auto& auth = cc->auth();
    int id = auth.createAdmin(adminBody("ayyan"), "setup", time::now()).id();
    UserSession a = auth.login("ayyan", "Secure123", time::now());
    UserSession b = auth.login("ayyan", "Secure123", time::now());
    CHECK(throwsStatus(422, [&] { auth.changePassword(id, "Wrong1234", "Newpass123", "Newpass123", a.token, time::now()); }));
    auth.changePassword(id, "Secure123", "Newpass123", "Newpass123", a.token, time::now());
    CHECK(auth.validate(a.token, time::now()) != nullptr);
    CHECK(auth.validate(b.token, time::now()) == nullptr);
    CHECK(auth.login("ayyan", "Newpass123", time::now()).adminId == id);
}

// ------------------------------------------------------------------ sample data
TEST(SampleData, ConsistentInitialState) {
    TempDir dir;
    auto cc = makeCenter(dir);
    CHECK_EQ(cc->emergencies().size(), 15u);
    CHECK_EQ(cc->vehicles().size(), 14u);
    CHECK_EQ(cc->hospitals().size(), 11u);
    CHECK_EQ(cc->city().locations().size(), 20u);
    CHECK_EQ(cc->city().roads().size(), 30u);
    CHECK_EQ(cc->city().graph().connectedComponents(), 1);
    // Every dispatched vehicle has exactly one matching active dispatch.
    for (const auto& v : cc->vehicles().all()) {
        if (v->status() != VehicleStatus::Dispatched) continue;
        const Dispatch* d = cc->dispatches().find(v->currentDispatchId());
        CHECK(d != nullptr);
        CHECK(d->isActive());
        CHECK_EQ(cc->emergencies().get(d->emergencyId()).assignedVehicleId(), v->id());
    }
    CHECK(cc->dispatches().reconcile().empty());  // nothing to repair
    for (const auto& e : cc->emergencies().all()) CHECK(e.isSample());
}

TEST(SampleData, CleanStartIsDefaultAndKeepsCityMap) {
    CHECK(!ControlCenter::Config{}.seedSampleData);  // production default: no demo records
    TempDir dir;
    {
        auto cc = makeCenter(dir, false);
        CHECK_EQ(cc->emergencies().size(), 0u);
        CHECK_EQ(cc->vehicles().size(), 0u);
        CHECK_EQ(cc->hospitals().size(), 0u);
        CHECK_EQ(cc->dispatches().size(), 0u);
        // The road network is application data, not sample data.
        CHECK_EQ(cc->city().locations().size(), 20u);
        CHECK_EQ(cc->city().roads().size(), 30u);
        // Real records can be created immediately on a clean start.
        json body{{"callerName", "Ali Khan"}, {"callerPhone", "0000-1234567"}, {"type", "Medical"},
                  {"severity", "High"}, {"description", "First real emergency"}, {"location", "F-8"},
                  {"peopleAffected", 1}};
        const Emergency& e = cc->emergencies().create(body, cc->city(), "ayyan", time::now());
        CHECK(!e.isSample());
        cc->persist({&cc->emergencies()});
    }
    auto again = makeCenter(dir, false);  // restart keeps the record and adds nothing
    CHECK_EQ(again->emergencies().size(), 1u);
    CHECK_EQ(again->vehicles().size(), 0u);
}

// ------------------------------------------------------------------ emergencies
TEST(Emergencies, CreateValidateUpdateDelete) {
    TempDir dir;
    auto cc = makeCenter(dir);
    auto& em = cc->emergencies();
    json body{{"callerName", "Ali Khan"}, {"callerPhone", "0300-1234567"}, {"type", "Fire"}, {"severity", "High"},
              {"description", "Shop fire near the market"}, {"location", "G-9"}, {"peopleAffected", 3}};
    const Emergency& e = em.create(body, cc->city(), "ayyan", time::now());
    int id = e.id();
    CHECK(id > 1015);
    CHECK(e.isPending());
    CHECK_EQ(e.code(), "EM-" + std::to_string(id));
    CHECK(em.find(id) != nullptr);
    CHECK(em.idIndex().contains(id));

    json bad = body;
    bad["location"] = "MARS";
    bad["severity"] = "Extreme";
    bad["callerPhone"] = "abc";
    try {
        em.create(bad, cc->city(), "ayyan", time::now());
        CHECK(false);
    } catch (const ApiError& err) {
        CHECK_EQ(err.status(), 422);
        CHECK(err.fields().contains("location"));
        CHECK(err.fields().contains("severity"));
        CHECK(err.fields().contains("callerPhone"));
    }

    em.update(id, {{"severity", "Critical"}, {"peopleAffected", 5}}, cc->city(), time::now());
    CHECK(em.get(id).severity() == Severity::Critical);
    CHECK_EQ(em.get(id).peopleAffected(), 5);

    // Active emergency cannot be deleted; pending can.
    int active = 0;
    for (const auto& x : em.all())
        if (x.isActive()) active = x.id();
    CHECK(throwsStatus(409, [&] { em.remove(active); }));
    Emergency removed = em.remove(id);
    CHECK(em.find(id) == nullptr);
    CHECK(!em.idIndex().contains(id));
    em.restore(removed);
    CHECK(em.find(id) != nullptr);
}

TEST(Emergencies, SearchSortAndBinaryLookup) {
    TempDir dir;
    auto cc = makeCenter(dir);
    ListQuery q;
    q.q = "EM-1005";
    ListMeta meta;
    auto byId = cc->emergencies().query(q, meta);
    CHECK_EQ(byId.size(), 1u);
    CHECK_EQ(meta.searchMethod, std::string("binary"));
    CHECK(meta.searchStats.comparisons <= 4u);

    ListQuery text;
    text.q = "fire";
    ListMeta m2;
    auto hits = cc->emergencies().query(text, m2);
    CHECK_EQ(m2.searchMethod, std::string("linear"));
    CHECK(hits.size() >= 2u);

    for (auto algo : {dsa::SortAlgorithm::Bubble, dsa::SortAlgorithm::Quick, dsa::SortAlgorithm::Heap}) {
        ListQuery s;
        s.sort = "severity";
        s.algo = algo;
        ListMeta m3;
        auto sorted = cc->emergencies().query(s, m3);
        for (std::size_t i = 1; i < sorted.size(); ++i)
            CHECK(severityRank(sorted[i - 1].severity()) <= severityRank(sorted[i].severity()));
    }
    ListQuery f;
    f.type = "Police";
    f.scope = "history";
    ListMeta m4;
    for (const auto& e : cc->emergencies().query(f, m4)) {
        CHECK(e.type() == EmergencyType::Police);
        CHECK(e.isClosed());
    }
}

// ------------------------------------------------------------------ dispatch
TEST(Dispatch, PriorityQueueOrdersPendingEmergencies) {
    TempDir dir;
    auto cc = makeCenter(dir);
    json q = cc->dispatches().queues();
    CHECK_EQ(q["pendingCount"].get<int>(), 4);
    CHECK_EQ(q["priority"][0]["severity"].get<std::string>(), std::string("Critical"));
    CHECK_EQ(q["priority"][3]["severity"].get<std::string>(), std::string("Low"));
    // FIFO queue is ordered by registration time.
    for (std::size_t i = 1; i < q["fifo"].size(); ++i)
        CHECK(q["fifo"][i - 1]["createdAt"].get<std::int64_t>() <= q["fifo"][i]["createdAt"].get<std::int64_t>());
}

TEST(Dispatch, RecommendAssignCompleteWorkflow) {
    TempDir dir;
    auto cc = makeCenter(dir);
    auto& dm = cc->dispatches();
    // Pending critical medical emergency in F-6 (sample EM-1012).
    json rec = dm.recommend(1012);
    CHECK(rec["eligible"].get<bool>());
    CHECK_EQ(rec["requiredVehicleType"].get<std::string>(), std::string("Ambulance"));
    int vid = rec["recommendedVehicle"]["id"].get<int>();
    auto route = rec["recommendedVehicle"]["route"];
    CHECK_EQ(route["path"].back().get<std::string>(), std::string("F-6"));  // ends at the emergency
    CHECK(route["distanceKm"].get<double>() > 0);
    CHECK(!rec["recommendedHospital"].is_null());

    // Wrong vehicle type is rejected.
    int fireTruck = vehicleIdByCode(*cc, "ISB-FIRE-202");
    CHECK(throwsStatus(422, [&] { dm.assign(1012, fireTruck, 0, "ayyan", time::now()); }));

    int hospitalId = rec["recommendedHospital"]["id"].get<int>();
    int before = cc->hospitals().get(hospitalId).availableCapacity();
    const Dispatch& d = dm.assign(1012, vid, -1, "ayyan", time::now());
    int did = d.id();
    CHECK(cc->emergencies().get(1012).status() == EmergencyStatus::Assigned);
    CHECK(cc->vehicles().get(vid).status() == VehicleStatus::Dispatched);
    CHECK_EQ(d.hospitalId(), hospitalId);

    // Duplicate assignment of the same vehicle / same emergency is prevented.
    CHECK(throwsStatus(409, [&] { dm.assign(1015, vid, -1, "ayyan", time::now()); }));
    CHECK(throwsStatus(409, [&] { dm.assign(1012, vehicleIdByCode(*cc, "ISB-AMB-105"), -1, "ayyan", time::now()); }));

    dm.markOnTheWay(did, time::now());
    CHECK(cc->emergencies().get(1012).status() == EmergencyStatus::OnTheWay);
    CHECK(throwsStatus(409, [&] { dm.markOnTheWay(did, time::now()); }));

    dm.complete(did, 1, time::now());
    CHECK(cc->emergencies().get(1012).status() == EmergencyStatus::Completed);
    CHECK(cc->vehicles().get(vid).isAvailable());
    CHECK_EQ(cc->vehicles().get(vid).locationId(), cc->hospitals().get(hospitalId).locationId());
    CHECK_EQ(cc->hospitals().get(hospitalId).availableCapacity(), before - 1);
    CHECK_EQ(cc->emergencies().history().front(), 1012);  // newest history entry
    CHECK(throwsStatus(409, [&] { dm.complete(did, 1, time::now()); }));
}

TEST(Dispatch, CancelWithRequeueReleasesVehicle) {
    TempDir dir;
    auto cc = makeCenter(dir);
    auto& dm = cc->dispatches();
    int vid = vehicleIdByCode(*cc, "ISB-POL-301");
    int did = dm.assign(1014, vid, 0, "ayyan", time::now()).id();  // police, I-8
    dm.cancel(did, "Unit redirected", true, time::now());
    CHECK(cc->emergencies().get(1014).isPending());  // back in the queue
    CHECK_EQ(cc->emergencies().get(1014).assignedVehicleId(), 0);
    CHECK(cc->vehicles().get(vid).isAvailable());
    CHECK(dm.find(did)->status() == DispatchStatus::Cancelled);
    // cancel without requeue closes the emergency
    int did2 = dm.assign(1014, vid, 0, "ayyan", time::now()).id();
    dm.cancel(did2, "False alarm", false, time::now());
    CHECK(cc->emergencies().get(1014).status() == EmergencyStatus::Cancelled);
}

TEST(Dispatch, UnreachableLocationAndNoVehicle) {
    TempDir dir;
    auto cc = makeCenter(dir);
    // Isolate F-11 by closing both of its roads (F-10/F-11 and F-11/G-11).
    for (const auto& r : cc->city().roads())
        if (r.from() == "F-11" || r.to() == "F-11") cc->city().setRoadClosed(r.id(), true);
    CHECK_EQ(cc->city().graph().connectedComponents(), 2);
    CHECK(!cc->city().route("F-11", "G-8").found);
    // EM-1015 is a pending medical emergency in F-11.
    json rec = cc->dispatches().recommend(1015);
    CHECK(!rec["eligible"].get<bool>());
    CHECK(rec["reason"].get<std::string>().find("closed roads") != std::string::npos);
    CHECK(throwsStatus(409, [&] {
        cc->dispatches().assign(1015, vehicleIdByCode(*cc, "ISB-AMB-105"), 0, "ayyan", time::now());
    }));
    // No available fire truck: put all available ones into maintenance.
    for (const auto& v : cc->vehicles().all())
        if (v->type() == VehicleType::FireTruck && v->isAvailable()) v->setMaintenance(true);
    json fire = cc->dispatches().recommend(1013);  // pending fire emergency
    CHECK(!fire["eligible"].get<bool>());
    CHECK(fire["recommendedVehicle"].is_null());
}

TEST(Dispatch, RoundRobinBreaksTies) {
    TempDir dir;
    auto cc = makeCenter(dir);
    auto& em = cc->emergencies();
    auto& vm = cc->vehicles();
    // Two new ambulances at the same station location -> equal distance.
    auto addAmb = [&](const char* code) {
        return vm.create({{"type", "Ambulance"}, {"code", code}, {"name", code}, {"station", "Test Station"},
                          {"location", "H-9"}, {"capacity", 2}}, cc->city(), time::now()).id();
    };
    int a = addAmb("TST-AMB-1"), b = addAmb("TST-AMB-2");
    json body{{"callerName", "Test Caller"}, {"callerPhone", "0300-1111111"}, {"type", "Medical"}, {"severity", "High"},
              {"description", "Round robin test case"}, {"location", "H-9"}, {"peopleAffected", 1}};
    int e1 = em.create(body, cc->city(), "t", time::now()).id();
    int first = cc->dispatches().recommend(e1)["recommendedVehicle"]["id"].get<int>();
    CHECK(first == a || first == b);
    int d1 = cc->dispatches().assign(e1, first, 0, "t", time::now()).id();
    cc->dispatches().complete(d1, 0, time::now());  // back at H-9, available again
    int e2 = em.create(body, cc->city(), "t", time::now()).id();
    int second = cc->dispatches().recommend(e2)["recommendedVehicle"]["id"].get<int>();
    CHECK(second != first);  // the other tied unit gets its turn
    CHECK(second == a || second == b);
}

// ------------------------------------------------------------------ persistence
TEST(Persistence, DataSurvivesRestart) {
    TempDir dir;
    int emergencyId, dispatchId, adminId;
    {
        auto cc = makeCenter(dir);
        adminId = cc->auth().createAdmin(adminBody("ayyan"), "setup", time::now()).id();
        json body{{"callerName", "Persist Test"}, {"callerPhone", "0300-2222222"}, {"type", "Police"},
                  {"severity", "Medium"}, {"description", "Persistence check"}, {"location", "F-7"}, {"peopleAffected", 1}};
        emergencyId = cc->emergencies().create(body, cc->city(), "ayyan", time::now()).id();
        dispatchId = cc->dispatches().assign(emergencyId, vehicleIdByCode(*cc, "ISB-POL-301"), 0, "ayyan", time::now()).id();
        cc->persist({&cc->auth(), &cc->emergencies(), &cc->vehicles(), &cc->dispatches()});
    }
    auto cc2 = makeCenter(dir);  // restart: must load, not re-seed
    CHECK(!cc2->auth().setupRequired());
    CHECK(cc2->auth().findById(adminId) != nullptr);
    CHECK_EQ(cc2->emergencies().size(), 16u);
    CHECK(cc2->emergencies().get(emergencyId).status() == EmergencyStatus::Assigned);
    CHECK(cc2->dispatches().find(dispatchId) != nullptr);
    CHECK(cc2->vehicles().get(vehicleIdByCode(*cc2, "ISB-POL-301")).status() == VehicleStatus::Dispatched);
}

TEST(Persistence, CorruptFileIsQuarantinedNotReseeded) {
    TempDir dir;
    { auto cc = makeCenter(dir); }
    {
        std::ofstream out(dir.path() / "hospitals.json", std::ios::trunc);
        out << "{ this is not json";
    }
    auto cc = makeCenter(dir);
    CHECK_EQ(cc->hospitals().size(), 0u);  // started empty, sample NOT re-written
    bool quarantined = false;
    for (const auto& e : std::filesystem::directory_iterator(dir.path()))
        quarantined |= e.path().filename().string().rfind("hospitals.json.corrupt-", 0) == 0;
    CHECK(quarantined);
    CHECK_EQ(cc->emergencies().size(), 15u);  // other files unaffected
}

TEST(Persistence, ReconcileRepairsInconsistentFiles) {
    TempDir dir;
    { auto cc = makeCenter(dir); }
    // Hand-edit: mark an available vehicle as Dispatched with a bogus dispatch.
    auto path = dir.path() / "vehicles.json";
    json data;
    { std::ifstream in(path); in >> data; }
    for (auto& v : data["records"])
        if (v["code"] == "ISB-AMB-105") { v["status"] = "Dispatched"; v["currentDispatchId"] = 99999; }
    { std::ofstream out(path, std::ios::trunc); out << data.dump(); }
    auto cc = makeCenter(dir);
    CHECK(cc->vehicles().get(vehicleIdByCode(*cc, "ISB-AMB-105")).isAvailable());
}

// ------------------------------------------------------------------ reports
TEST(Reports, DashboardStatsMatchRecords) {
    TempDir dir;
    auto cc = makeCenter(dir);
    json s = cc->reports().dashboardStats();
    CHECK_EQ(s["totalEmergencies"].get<int>(), 15);
    CHECK_EQ(s["pendingEmergencies"].get<int>(), 4);
    CHECK_EQ(s["activeDispatches"].get<int>(), 3);
    CHECK_EQ(s["completedEmergencies"].get<int>(), 6);
    CHECK_EQ(s["cancelledEmergencies"].get<int>(), 2);
    CHECK_EQ(s["busyVehicles"].get<int>(), 3);
    CHECK_EQ(s["maintenanceVehicles"].get<int>(), 1);
    CHECK_EQ(s["availableVehicles"].get<int>(), 10);
    CHECK_EQ(s["totalHospitals"].get<int>(), 11);
    // After registering one more emergency, the stats change accordingly.
    json body{{"callerName", "Stats Test"}, {"callerPhone", "0300-3333333"}, {"type", "Medical"},
              {"severity", "Critical"}, {"description", "Stats check"}, {"location", "G-8"}, {"peopleAffected", 1}};
    cc->emergencies().create(body, cc->city(), "t", time::now());
    json s2 = cc->reports().dashboardStats();
    CHECK_EQ(s2["totalEmergencies"].get<int>(), 16);
    CHECK_EQ(s2["pendingEmergencies"].get<int>(), 5);
    CHECK_EQ(s2["criticalEmergencies"].get<int>(), s["criticalEmergencies"].get<int>() + 1);
    json ov = cc->reports().overview("operational");
    CHECK_EQ(ov["totalEmergencies"].get<int>(), 1);  // only the admin-entered record
    CHECK_EQ(cc->reports().overview("sample")["totalEmergencies"].get<int>(), 15);
}

// ------------------------------------------------------------------ undo
TEST(Undo, DeleteAndCreateAreReversible) {
    TempDir dir;
    auto cc = makeCenter(dir);
    int vid = vehicleIdByCode(*cc, "ISB-AMB-105");
    json snap = cc->vehicles().remove(vid);
    cc->undo().push(UndoKind::DeleteVehicle, vid, snap, "Delete vehicle", "t", time::now());
    CHECK(cc->vehicles().find(vid) == nullptr);
    cc->undoLast("t");
    CHECK(cc->vehicles().find(vid) != nullptr);
    CHECK(throwsStatus(409, [&] { cc->undoLast("t"); }));  // stack now empty

    json body{{"callerName", "Undo Test"}, {"callerPhone", "0300-4444444"}, {"type", "Fire"}, {"severity", "Low"},
              {"description", "Undo check"}, {"location", "G-6"}, {"peopleAffected", 1}};
    int eid = cc->emergencies().create(body, cc->city(), "t", time::now()).id();
    cc->undo().push(UndoKind::CreateEmergency, eid, json::object(), "Register", "t", time::now());
    cc->undoLast("t");
    CHECK(cc->emergencies().find(eid) == nullptr);
}
