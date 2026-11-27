#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace axiovar::pkg {

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;

    static std::optional<SemVer> parse(const std::string& s);
    std::string to_string() const;
    int compare(const SemVer& o) const;
    bool satisfies(const std::string& req) const;
};

struct DependencySpec {
    std::string name;
    std::string version_req = "*";
    std::string path;
    std::string git;
    std::string system_lib;
};

struct PackageManifest {
    std::string name;
    std::string version = "0.1.0";
    std::string entry = "src/main.axv";
    std::string c_abi_mode = "c23";
    std::map<std::string, DependencySpec> dependencies;

    static std::optional<PackageManifest> load_file(const std::string& path, std::string& err);
    bool save_file(const std::string& path, std::string& err) const;
};

struct LockEntry {
    std::string name;
    std::string version;
    std::string source;
    std::string checksum;
};

struct Lockfile {
    std::vector<LockEntry> packages;

    static std::optional<Lockfile> load_file(const std::string& path);
    bool save_file(const std::string& path, std::string& err) const;
};

std::string compute_file_digest(const std::string& path);
std::optional<std::string> find_manifest_upwards(const std::string& start_dir);

} // namespace axiovar::pkg
