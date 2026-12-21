# Smart City Emergency Response System

An academic simulation of an emergency control room for a fictional Islamabad road network. A C++17 backend serves a REST API and a browser dashboard at **http://127.0.0.1:8080**. Administrators register emergencies, triage them, dispatch ambulances, fire trucks and police vehicles along shortest routes, route patients to hospitals, and review history and reports. Every feature runs on data structures written from scratch for the course.

> **Simulation notice.** This system is not connected to any real emergency department, government database, GPS service, ambulance tracker or hospital. The city map (20 sector locations and 30 roads) is a simplified model. The optional demonstration data (`--sample`) uses invented people, vehicles, hospitals and phone numbers that start with `0000`/`000`, which is not a real dialling prefix. Travel times are *estimates* calculated from simulated road distances and configurable average speeds.

**Course:** Data Structures Lab  **Instructor:** Shareef Hussain
**Team:** Muhammad Ayyan (Team Lead), Hafiz Muhammad Taha Anwar, Mahnoor Usman, Mahnoor Ansar

## Summary

- **Backend:** C++17 with 11 hand-written data structures and algorithm families. Each one is the live store or engine behind a feature: the hash tables, the BST and AVL indexes, the linked-list history, the stacks for audit and undo, the queues for triage and round robin, and a road graph with Dijkstra, BFS and DFS.
- **Design:** object-oriented, with an abstract `ResponseVehicle` and three subclasses. The REST API returns consistent JSON errors, and data is saved as JSON files with atomic writes and corrupt-file protection.
- **Security:** an admin-only login with salted PBKDF2 password hashing, HttpOnly SameSite cookie sessions, CSRF protection and server-side validation of every input.
- **Interface:** a dark command-centre dashboard with 11 modules, including an interactive city map and a page that shows the data structures working live.
- **Verified:** 51 automated tests pass, and the main workflows were driven in a real browser (section 8).

---

## 1. Quick start (Windows)

| Step | Command | What it does |
|---|---|---|
| Build | `build.bat` | Configures CMake on the first run, then compiles the server and the tests with Ninja + GCC |
| Run | `run.bat` | Builds if needed, starts the server and opens http://127.0.0.1:8080 in your browser |
| Test | `test.bat` | Builds if needed and runs the full test suite (`test.bat dsa` runs only the matching tests) |

Double-clicking `run.bat` is enough. Press **Ctrl+C** in its window to stop the server.

**First launch.** No administrator exists yet, so the app shows **Initial Admin Setup**. Create the first administrator; after that only the sign-in screen is shown, and new administrators can be added only from **Admin Management** by someone who is signed in. There is no public registration.

**Starting data.** The system starts with **no emergencies, vehicles or hospitals**. Only the city map (locations and roads) is built in. Add your hospitals and response vehicles first, then register emergencies. To explore the app with ready-made demonstration records, use `run.bat --sample` with an empty data folder (see section 6).

### Requirements

- Windows 10 or 11 (password hashing and random numbers use the Windows CNG API)
- MinGW-w64 GCC with C++17 support, CMake 3.16 or later, and Ninja. The quickest way to get all three:
  `winget install BrechtSanders.WinLibs.POSIX.UCRT`
  (WinLibs bundles GCC, CMake and Ninja). `build.bat` finds them on `PATH`, in the winget package folder, in `C:\msys64\ucrt64` or in `C:\mingw64`.
- A modern browser (Edge, Chrome or Firefox).

No internet connection is needed. cpp-httplib **v0.72.0**, nlohmann/json **v3.12.0**, Chart.js **4.4.7** and the Lucide **0.469.0** icons are stored inside the project (`third_party/` and `frontend/`).

### Server options

```
build\bin\ercs_server.exe [--port 8080] [--host 127.0.0.1] [--data-dir PATH] [--frontend-dir PATH] [--sample] [--quiet]
```

`run.bat` passes its arguments through, for example `run.bat --port 9090`. `--sample` fills a data folder that does not have them yet with fictional demonstration hospitals, vehicles and emergencies; without it the system starts empty. Set `ERCS_NO_BROWSER=1` to stop `run.bat` opening a browser.

---

## 2. Features

| Module | Main capabilities |
|---|---|
| Login and setup | First-run admin setup, sign-in, sign-out, 30-minute idle and 12-hour absolute session expiry, lockout after 5 failed attempts |
| Dashboard | Live KPIs, 7-day emergency trend, type split, critical alerts in priority order, active dispatches, fleet availability, recent activity, quick actions |
| Emergencies | Register, view, edit, cancel and delete; search by ID or text; filter by type, severity, status and date range; sort by any column with a selectable algorithm; pagination; detail view with dispatch records and timeline |
| Dispatch Center | Priority queue and FIFO queue views, recommended unit and route (Dijkstra), every candidate with distance and estimated time, hospital choice for medical cases, admin confirmation before any dispatch, then On The Way, Complete (patients admitted) and Cancel (with or without returning the emergency to the queue) |
| Vehicles | Ambulance, Fire Truck and Police Vehicle subclasses with type-specific fields; Available and Maintenance states (Dispatched is set only by the dispatch workflow); assignment history; round-robin rotation view |
| Hospitals | Fictional hospitals with bed capacity, availability (Available, Limited, Full, Closed), specialties, capacity updates and transfer history |
| City Map | Interactive SVG of 20 locations and 30 roads with live markers for emergencies, vehicles and hospitals; shortest-route planner; animated BFS and DFS traversal; close and re-open roads; highlighting of active dispatch routes |
| Emergency History | Completed and cancelled emergencies with search, filters and sorting |
| Reports & Analytics | Totals, completion rate, simulated response averages, trends (7–90 days), breakdowns by type, severity and status, monthly volume, vehicle utilisation and hospital capacity; filter All / Operational / Sample (shown only when demonstration records exist); print view |
| Admin Management | Create, edit, activate, deactivate and delete administrators (you cannot deactivate or delete your own account, or remove the last active admin); audit log |
| DSA Overview | Live internals of every data structure, linear vs binary search comparison, and a benchmark of all six sorting algorithms |
| Settings | Profile, password change (signs out your other sessions), session and security details, simulated vehicle speeds, undo history, data files, project and team information |

Reversible actions (creating or deleting emergencies, vehicles and hospitals) show an **Undo** button and can also be undone from Settings.

---

## 3. Architecture

```
Browser (HTML5, CSS3, vanilla ES modules, Chart.js)
        |  fetch() + JSON, HttpOnly session cookie + X-CSRF-Token header
        v
ApiServer (cpp-httplib)  -- routes, auth and CSRF checks, validation, JSON errors
        v
ControlCenter (owns every manager and one mutex)
  AuthManager  EmergencyManager  VehicleManager  HospitalManager
  DispatchManager  CityNetwork  ReportManager  AuditManager / UndoManager
        v
Custom data structures (backend/include/dsa)      FileManager -> data/*.json
```

```
backend/
  include/dsa/       header-only data structures and algorithms
  include/core/      errors, validation, crypto, file storage, time
  include/models/    Emergency, ResponseVehicle (+3 subclasses), Hospital, Dispatch, Admin, City models
  include/services/  managers that hold the data structures and the business rules
  src/               implementations; src/api = REST routes
  main.cpp           command line, startup, shutdown
frontend/            index.html, css/, js/ (one module per page), assets/
tests/               test framework + DSA, backend and HTTP tests
third_party/include/ pinned cpp-httplib and nlohmann/json headers
data/                created on first run (JSON files)
```

### Object-oriented design

- **Encapsulation:** all model fields are private. State changes go through methods that enforce the rules, for example `Emergency::markAssigned()` throws if the emergency is not Pending.
- **Abstraction and inheritance:** `ResponseVehicle` is an abstract base class; `Ambulance`, `FireTruck` and `PoliceVehicle` override `type()`, `canRespondTo()`, `defaultSpeedKmh()`, `capabilitySummary()` and `clone()`, and handle their own extra fields.
- **Polymorphism:** the dispatcher asks each vehicle `canRespondTo(emergencyType)` through a base-class pointer, and the AVL tree stores `shared_ptr<ResponseVehicle>`.
- **Interfaces:** every manager that saves data implements `Persistable` (`serialize` / `deserialize`).
- **RAII:** AVL nodes are `unique_ptr`; linked-list, stack and queue nodes are freed in destructors; the mutex is held with `std::lock_guard`; CNG algorithm handles are closed immediately after use.

---

## 4. Where each data structure is used

| Structure (file) | Real use in the system |
|---|---|
| Hash table, separate chaining, rehash at load factor 0.75 (`HashTable.hpp`) | Emergency master store (key: ID), hospitals, admins by username, sessions, failed-login tracking |
| Binary search tree (`BST.hpp`) | Ordered emergency ID index. Its inorder traversal gives the sorted array that binary search uses |
| AVL tree (`AVLTree.hpp`) | Master index of response vehicles (key: vehicle ID) with automatic rebalancing |
| Singly linked list (`LinkedList.hpp`) | Emergency history (newest first), dispatch records, graph adjacency lists |
| Stack (`Stack.hpp`) | Audit log (newest on top), undo of reversible actions, iterative BST traversals, DFS |
| Queue (`Queue.hpp`) | Pending emergencies in arrival (FIFO) order, BFS frontier |
| Circular queue (`CircularQueue.hpp`) | Round-robin rotation of each vehicle type; breaks ties between equally close units |
| Binary-heap priority queue (`PriorityQueue.hpp`) | Triage order (severity, then waiting time, then ID); frontier for Dijkstra |
| Graph, adjacency list (`Graph.hpp`) | Road network. Dijkstra for routing, BFS and DFS for traversal and reachability, connected components when roads close |
| Linear and binary search (`Searching.hpp`) | Free-text search uses linear search; exact `EM-####` lookups use binary search over the BST order |
| Bubble, selection, insertion, merge, quick and heap sort (`Sorting.hpp`) | Every list sorts with the algorithm chosen in the UI (`?algo=`); candidate units are ranked with insertion sort; the DSA page benchmarks all six |

List pages show which algorithm handled the request and its cost, in the form *"Sorted by severity (desc) using heap sort · N comparisons, M moves"*, plus the search method and comparisons when a search is active.

### Dispatch recommendation

1. Run Dijkstra once from the emergency location over **open** roads.
2. Keep vehicles that are Available and whose type `canRespondTo()` the emergency type (Medical → Ambulance, Fire → Fire Truck, Police → Police Vehicle).
3. Rank by road distance (insertion sort). Units within 0.01 km of each other are ordered by the circular-queue rotation.
4. For medical emergencies, suggest the nearest reachable, operational hospital with free beds.
5. If nothing qualifies, explain why: no units registered, all busy or in maintenance, or cut off by closed roads.
6. Nothing changes until an administrator confirms. Estimated time = distance ÷ configured speed for that vehicle type.

---

## 5. REST API (summary)

Every response is JSON. Errors always use the shape `{"error": {"code", "message", "fields"?}}`, with status codes 400, 401, 403, 404, 409, 415, 422 or 500. Every route except the first four auth routes requires a session. Every POST, PUT and DELETE also needs the `X-CSRF-Token` header and a same-origin request.

| Area | Endpoints |
|---|---|
| Auth | `GET /api/auth/status`, `POST /api/auth/setup`, `POST /api/auth/login`, `POST /api/auth/logout`, `GET /api/auth/me`, `POST /api/auth/change-password` |
| Admins | `GET/POST /api/admins`, `GET/PUT/DELETE /api/admins/:id` |
| Emergencies | `GET/POST /api/emergencies`, `GET/PUT/DELETE /api/emergencies/:id`, `GET /api/history` |
| Vehicles | `GET/POST /api/vehicles`, `GET/PUT/DELETE /api/vehicles/:id`, `GET /api/vehicles/rotation` |
| Hospitals | `GET/POST /api/hospitals`, `GET/PUT/DELETE /api/hospitals/:id`, `PUT /api/hospitals/:id/capacity` |
| Dispatch | `GET /api/dispatches/queue`, `GET /api/dispatches/recommend/:id`, `GET /api/dispatches`, `GET /api/dispatches/:id`, `POST /api/dispatches/assign`, `PUT /api/dispatches/:id/status`, `POST /api/dispatches/:id/complete`, `POST /api/dispatches/:id/cancel` |
| City | `GET /api/city/locations`, `GET /api/city/roads`, `GET /api/city/network`, `POST /api/city/route`, `GET /api/city/traverse`, `PUT /api/city/roads/:id` |
| Dashboard and reports | `GET /api/dashboard/{stats,recent,analytics}`, `GET /api/reports/{overview,emergency-types,trends,vehicle-utilization,hospitals}` |
| DSA | `GET /api/dsa/overview`, `GET /api/dsa/search?id=`, `POST /api/dsa/sort-benchmark` |
| System | `GET /api/system/info`, `GET /api/settings`, `PUT /api/settings/simulation`, `GET /api/audit`, `GET/POST /api/undo` |

List endpoints accept `q`, `type`, `severity`, `status`, `scope`, `source`, `from`, `to`, `sort`, `order`, `algo`, `page` and `pageSize`.

---

## 6. Data storage

- Each collection is a JSON file in `data/`: admins, emergencies, vehicles, hospitals, dispatches, locations, roads, audit_logs and settings. Each file holds `{"nextId": n, "records": [...]}`.
- **Atomic writes:** data is written to `<file>.tmp` first, then swapped in with `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`, so a crash never leaves a half-written file.
- **Corrupt files** are renamed to `<file>.corrupt-<timestamp>` and that collection starts empty. The server logs a warning and never overwrites real data with sample data.
- **City map** (`locations.json`, `roads.json`) is created automatically the first time, because every emergency, vehicle and hospital must be placed on it.
- **Demonstration data** is created only with `--sample`, and only for files that do not exist yet. Those records carry `"sample": true`, show a *Sample* badge, and can be separated in Reports and History. By default no demonstration records are created.
- After loading, a consistency pass repairs contradictions between files, for example a vehicle marked Dispatched with no active dispatch.
- To start fresh, stop the server and delete the `data/` folder.

---

## 7. Security

| Requirement | Implementation |
|---|---|
| No plaintext passwords | PBKDF2-HMAC-SHA256 from Windows CNG (`BCryptDeriveKeyPBKDF2`), 310,000 iterations, random 16-byte salt per password, stored as `pbkdf2_sha256$iterations$salt$hash` |
| No home-made crypto | Only the operating system's vetted primitives are used (CNG PBKDF2 and `BCryptGenRandom`) |
| Unpredictable sessions | 256-bit tokens from `BCryptGenRandom`, stored server-side in a hash table |
| Cookie flags | `ercs_session` cookie: `HttpOnly; SameSite=Strict; Path=/`; the token never appears in a response body |
| CSRF | A per-session CSRF token is required in the `X-CSRF-Token` header for every state-changing request, plus Origin / `Sec-Fetch-Site` checks and a required `application/json` content type |
| Backend authorisation | Every protected route checks the session on the server; hiding pages in the UI is not relied on |
| Input validation | Every field is validated on the server (types, ranges, lengths, formats, allowed values, references to existing locations) with per-field error messages |
| No secrets in responses | Password hashes, salts and session tokens are never returned |
| No secrets in localStorage | Only the optional "remember username" preference is stored in the browser |
| Brute force | Constant-time hash comparison, the same hashing work for unknown usernames, lockout for 120 s after 5 failures |
| Browser hardening | Content-Security-Policy (`script-src 'self'`, no inline scripts), `X-Frame-Options: DENY`, `X-Content-Type-Options: nosniff`, `Referrer-Policy: no-referrer`, `Cache-Control: no-store` on the API |

---

## 8. Test results

`test.bat` builds and runs `build\bin\ercs_tests.exe`. Latest run on 20 December 2026, after deleting `build/` and rebuilding from scratch with `test.bat`:

```
51 passed, 0 failed, 3105 checks, 1.49s
ALL TESTS PASSED
```

| Group | Tests | Covers |
|---|---|---|
| Data structures (28) | LinkedList 4, Stack 2, Queue 1, CircularQueue 2, PriorityQueue 2, BST 3, AVL 3, HashTable 3, Graph 4, Searching 1, Sorting 3 | Normal and empty cases, deletion cases, all four AVL rotations, collisions and rehashing, Dijkstra with unreachable and invalid vertices, all six sorts checked against `std::sort` on random data, and stability of merge, insertion and bubble sort |
| Backend (21) | Crypto, Auth ×6, SampleData ×2, Emergencies ×2, Dispatch ×5, Persistence ×3, Reports, Undo | Setup/login/logout, validation, lockout, idle expiry, admin rules, password change; CRUD and search; triage order; recommend → assign → complete; cancel with requeue; no unit and unreachable cases; round robin; clean start (map only, no records) is the default; restart persistence; corrupt-file quarantine; reconcile; report numbers; undo |
| HTTP (2) | Live server on a random port | 401 without a session, single-use setup, cookie flags, token not in the body, CSRF and cross-origin rejection (403), 415, 400 for invalid JSON, 422 field errors, the whole dispatch workflow over HTTP |

### Browser checks

On the same build, the interface was driven in headless Microsoft Edge on fresh data folders (the walkthrough and write-flow checks used the `--sample` demonstration data). There were **no console errors and no unexpected failed requests**; the only 4xx responses were the ones the checks provoke on purpose.

- **Walkthrough:** first-run setup, sign-in, all 11 pages, emergency registration with validation messages, `EM-####` search, dispatch → On The Way → Complete (patient admitted), map routing and BFS traversal, the DSA search and sort benchmark, a 390 px mobile layout with no horizontal overflow, and logout. The session cookie was confirmed `HttpOnly` and `SameSite=Strict`, and local storage held only the remembered username.
- **Write flows (50 of 50 checks passed):**
  - **Vehicles:** create one of each type with its own extra field; field-level errors for an invalid water capacity and a duplicate vehicle number; edit; delete, then undo; rotation view.
  - **Hospitals:** create with specialties; capacity slider; over-capacity rejection; edit; delete.
  - **Emergencies:** delete, then undo; cancel with a reason.
  - **Dispatch:** cancel with and without returning the emergency to the queue.
  - **Map:** close a road from the map and re-open it from the location panel; DFS.
  - **Admins:** weak-password rejection, create, deactivate and re-activate, detail view.
  - **Settings:** profile update reflected in the top bar; speed validation under the right field; speed save; password change, after which the old password fails and the new one works.
- **Clean start (26 of 26 checks):** on an empty system every page loads with sensible empty states and no sample wording. Adding the first hospital, ambulance and emergencies works: IDs start at EM-1001, a fire emergency explains that no fire truck is registered, and a critical medical emergency is recommended the new ambulance and hospital, then dispatched and completed.
- **Restart check:** an emergency and a road closure created through the API were still there after the server restarted, sample data was not added again, and existing sessions ended (sessions are kept in memory).

## 9. Known limitations

- **Password hashing uses PBKDF2-HMAC-SHA256, not Argon2id.** Argon2id would need an extra third-party library, so the vetted PBKDF2 built into Windows was used, with a high iteration count. It is acceptable but less resistant to GPU attacks than Argon2id.
- **Sessions are kept in memory.** Restarting the server signs everyone out. This is intentional, so no session tokens are written to disk.
- **Local HTTP only.** The server listens on 127.0.0.1 without TLS. The cookie is therefore not marked `Secure`. Do not expose it on a network without putting it behind HTTPS.
- **Windows only.** Crypto, file replacement and the batch scripts use Windows APIs.
- **Single process, single lock.** One mutex serialises API requests. That is ample for a classroom demo, not for heavy concurrent use.
- **Simulated geography and times.** The map is a simplified graph of 20 locations. Distances are approximate and estimated times ignore traffic. Vehicles appear at their last location; they do not move continuously along routes.
- **Undo covers create and delete** of emergencies, vehicles and hospitals (last 25 actions, cleared on restart). Edits, dispatch actions and admin changes are not undoable but are all recorded in the audit log.
- **No roles.** Every administrator has the same permissions.
