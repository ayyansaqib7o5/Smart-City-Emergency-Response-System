#pragma once
// =============================================================================
//  FileManager - reusable JSON file persistence abstraction
//
//  * load(): reads data/<name>.json. Missing file -> LoadResult::Missing.
//    Malformed file -> renamed to <name>.json.corrupt-<timestamp> (kept for
//    inspection, never silently overwritten) and LoadResult::Corrupt.
//  * save(): writes to <name>.json.tmp, flushes, then atomically replaces the
//    target with MoveFileExW(MOVEFILE_REPLACE_EXISTING | WRITE_THROUGH).
//    A crash mid-write can never leave a half-written data file.
// =============================================================================
#include <cstdint>
#include <string>
#include <vector>

#include "core/Errors.hpp"

namespace ercs {

class FileManager {
public:
    enum class LoadStatus { Ok, Missing, Corrupt };

    struct LoadResult {
        LoadStatus status = LoadStatus::Missing;
        json data;
        std::string message;  // human readable (for the startup log)
    };

    struct FileInfo {
        std::string name;
        std::uintmax_t bytes = 0;
        std::int64_t modified = 0;  // epoch seconds
        bool exists = false;
    };

    explicit FileManager(std::string dataDir);

    const std::string& dataDir() const noexcept { return dataDir_; }
    std::string pathFor(const std::string& name) const;

    LoadResult load(const std::string& name) const;
    // Throws ApiError::storage on failure (callers report it to the user).
    void save(const std::string& name, const json& data) const;
    bool exists(const std::string& name) const;
    FileInfo info(const std::string& name) const;
    std::vector<FileInfo> listDataFiles() const;

private:
    std::string dataDir_;
};

}  // namespace ercs
