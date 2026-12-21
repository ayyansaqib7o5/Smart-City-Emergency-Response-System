#include "core/FileManager.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/Time.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace ercs {

namespace {
fs::path u8path(const std::string& s) {
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(s.begin(), s.end()));
#else
    return fs::u8path(s);
#endif
}

bool atomicReplace(const fs::path& tmp, const fs::path& target) {
#ifdef _WIN32
    return MoveFileExW(tmp.wstring().c_str(), target.wstring().c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code ec;
    fs::rename(tmp, target, ec);
    return !ec;
#endif
}
}  // namespace

FileManager::FileManager(std::string dataDir) : dataDir_(std::move(dataDir)) {
    std::error_code ec;
    fs::create_directories(u8path(dataDir_), ec);
}

std::string FileManager::pathFor(const std::string& name) const {
    return dataDir_ + "/" + name + ".json";
}

bool FileManager::exists(const std::string& name) const {
    std::error_code ec;
    return fs::exists(u8path(dataDir_) / u8path(name + ".json"), ec);
}

FileManager::LoadResult FileManager::load(const std::string& name) const {
    LoadResult r;
    fs::path p = u8path(dataDir_) / u8path(name + ".json");
    std::error_code ec;
    if (!fs::exists(p, ec)) {
        r.status = LoadStatus::Missing;
        r.message = name + ".json not found";
        return r;
    }
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        r.status = LoadStatus::Corrupt;
        r.message = "cannot open " + name + ".json";
        return r;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    in.close();
    try {
        r.data = json::parse(ss.str());
        r.status = LoadStatus::Ok;
        r.message = "loaded " + name + ".json";
    } catch (const std::exception&) {
        // Keep the damaged file for inspection instead of overwriting it.
        fs::path quarantine = p;
        quarantine += ".corrupt-" + std::to_string(time::now());
        fs::rename(p, quarantine, ec);
        r.status = LoadStatus::Corrupt;
        r.message = name + ".json is malformed; moved to " + quarantine.filename().string();
    }
    return r;
}

void FileManager::save(const std::string& name, const json& data) const {
    fs::path dir = u8path(dataDir_);
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::path target = dir / u8path(name + ".json");
    fs::path tmp = dir / u8path(name + ".json.tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) throw ApiError::storage("Could not write " + name + ".json (is the data folder writable?)");
        out << data.dump(2);
        out.flush();
        if (!out) throw ApiError::storage("Failed while writing " + name + ".json");
    }
    if (!atomicReplace(tmp, target)) {
        fs::remove(tmp, ec);
        throw ApiError::storage("Could not replace " + name + ".json");
    }
}

FileManager::FileInfo FileManager::info(const std::string& name) const {
    FileInfo fi;
    fi.name = name + ".json";
    fs::path p = u8path(dataDir_) / u8path(fi.name);
    std::error_code ec;
    if (!fs::exists(p, ec)) return fi;
    fi.exists = true;
    fi.bytes = fs::file_size(p, ec);
    auto ftime = fs::last_write_time(p, ec);
    if (!ec) {
        auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            ftime - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
        fi.modified = std::chrono::duration_cast<std::chrono::seconds>(sctp.time_since_epoch()).count();
    }
    return fi;
}

std::vector<FileManager::FileInfo> FileManager::listDataFiles() const {
    std::vector<FileInfo> out;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(u8path(dataDir_), ec)) {
        if (!entry.is_regular_file()) continue;
        auto p = entry.path();
        if (p.extension() != ".json") continue;
        out.push_back(info(p.stem().string()));
    }
    return out;
}

}  // namespace ercs
