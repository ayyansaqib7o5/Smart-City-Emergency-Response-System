#pragma once
// Demonstration data written ONLY when a data file does not exist yet.
// Every record is flagged "sample": true and all names, phone numbers and
// facilities are fictional. Locations and distances are illustrative.
#include <cstdint>

#include "core/Errors.hpp"

namespace ercs {
class EmergencyManager;
class DispatchManager;
class VehicleManager;

namespace sample {
json locations();
json roads();
json hospitals();
json vehicles();
// Creates sample emergencies and runs them through the real dispatch
// workflow (assign / on the way / complete / cancel) so every record is
// consistent. Timestamps are spread over the last two weeks.
void runScenario(EmergencyManager& em, DispatchManager& dm, VehicleManager& vm, std::int64_t now);
}  // namespace sample
}  // namespace ercs
