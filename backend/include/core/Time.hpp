#pragma once
// Time helpers. All timestamps are stored as Unix epoch seconds (UTC); the
// frontend formats them in the operator's local time zone.
#include <chrono>
#include <cstdint>
#include <ctime>
#include <string>

namespace ercs::time {

inline std::int64_t now() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

// Local calendar day key "YYYY-MM-DD" (used for trend buckets).
inline std::string dayKey(std::int64_t epoch) {
    std::time_t t = static_cast<std::time_t>(epoch);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
    return buf;
}

inline std::string monthKey(std::int64_t epoch) { return dayKey(epoch).substr(0, 7); }

}  // namespace ercs::time
