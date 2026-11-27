#include "packages/manifest.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace axiovar::pkg {

namespace {

std::string trim(std::string s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string unquote(std::string s) {
    s = trim(std::move(s));
    if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

uint64_t fnv1a_64(const std::string& data) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : data) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

} // namespace

std::optional<SemVer> SemVer::parse(const std::string& s) {
    std::string clean = trim(s);
    if (!clean.empty() && clean[0] == 'v') clean = clean.substr(1);
    std::vector<int> parts;
    std::stringstream ss(clean);
    std::string tok;
    while (std::getline(ss, tok, '.')) {
        if (tok.empty()) return std::nullopt;
        for (char c : tok) {
            if (!std::isdigit(static_cast<unsigned char>(c))) return std::nullopt;
        }
        parts.push_back(std::atoi(tok.c_str()));
    }
    if (parts.empty() || parts.size() > 3) return std::nullopt;
    SemVer v;
    v.major = parts[0];
    if (parts.size() >= 2) v.minor = parts[1];
    if (parts.size() >= 3) v.patch = parts[2];
    return v;
}

std::string SemVer::to_string() const {
    return std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
}

int SemVer::compare(const SemVer& o) const {
    if (major != o.major) return major < o.major ? -1 : 1;
    if (minor != o.minor) return minor < o.minor ? -1 : 1;
    if (patch != o.patch) return patch < o.patch ? -1 : 1;
    return 0;
}

bool SemVer::satisfies(const std::string& req_raw) const {
    std::string req = trim(req_raw);
    if (req.empty() || req == "*") return true;
    if (req[0] == '^') {
        auto base = parse(req.substr(1));
        if (!base) return false;
        if (compare(*base) < 0) return false;
        if (base->major > 0) return major == base->major;
        if (base->minor > 0) return major == 0 && minor == base->minor;
        return major == 0 && minor == 0 && patch == base->patch;
    }
    if (req[0] == '~') {
        auto base = parse(req.substr(1));
        if (!base) return false;
        return compare(*base) >= 0 && major == base->major && minor == base->minor;
    }
    if (req.rfind(">=", 0) == 0) {
        auto base = parse(req.substr(2));
        return base && compare(*base) >= 0;
    }
    if (req.rfind("<=", 0) == 0) {
        auto base = parse(req.substr(2));
        return base && compare(*base) <= 0;
    }
    if (req[0] == '=') {
        auto base = parse(req.substr(1));
        return base && compare(*base) == 0;
    }
    auto exact = parse(req);
    return exact && compare(*exact) == 0;
}

std::optional<PackageManifest> PackageManifest::load_file(const std::string& path, std::string& err) {
    std::ifstream in(path);
    if (!in) {
        err = "no se pudo abrir manifiesto '" + path + "'";
        return std::nullopt;
    }

    PackageManifest m;
    std::string section;
    std::string line;
    while (std::getline(in, line)) {
        size_t hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = trim(line);
        if (line.empty()) continue;

        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            continue;
        }

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));

        if (section == "package") {
            if (key == "name") m.name = unquote(val);
            else if (key == "version") m.version = unquote(val);
            else if (key == "entry") m.entry = unquote(val);
            else if (key == "abi") m.c_abi_mode = unquote(val);
        } else if (section == "dependencies") {
            DependencySpec dep;
            dep.name = key;
            if (!val.empty() && val.front() == '{' && val.back() == '}') {
                std::string inner = val.substr(1, val.size() - 2);
                std::stringstream ss(inner);
                std::string kv;
                while (std::getline(ss, kv, ',')) {
                    size_t keq = kv.find('=');
                    if (keq == std::string::npos) continue;
                    std::string dk = trim(kv.substr(0, keq));
                    std::string dv = unquote(kv.substr(keq + 1));
                    if (dk == "version") dep.version_req = dv;
                    else if (dk == "path") dep.path = dv;
                    else if (dk == "git") dep.git = dv;
                    else if (dk == "system_lib") dep.system_lib = dv;
                }
            } else {
                dep.version_req = unquote(val);
            }
            m.dependencies[dep.name] = std::move(dep);
        }
    }

    if (m.name.empty()) {
        err = "el manifiesto '" + path + "' carece de [package].name";
        return std::nullopt;
    }
    return m;
}

bool PackageManifest::save_file(const std::string& path, std::string& err) const {
    std::ofstream out(path);
    if (!out) {
        err = "no se pudo escribir manifiesto '" + path + "'";
        return false;
    }
    out << "[package]\n"
        << "name = \"" << name << "\"\n"
        << "version = \"" << version << "\"\n"
        << "entry = \"" << entry << "\"\n"
        << "abi = \"" << c_abi_mode << "\"\n\n"
        << "[dependencies]\n";
    for (const auto& [nm, d] : dependencies) {
        out << nm << " = { version = \"" << d.version_req << "\"";
        if (!d.path.empty()) out << ", path = \"" << d.path << "\"";
        if (!d.git.empty()) out << ", git = \"" << d.git << "\"";
        if (!d.system_lib.empty()) out << ", system_lib = \"" << d.system_lib << "\"";
        out << " }\n";
    }
    return true;
}

std::optional<Lockfile> Lockfile::load_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) return std::nullopt;
    Lockfile lf;
    LockEntry cur;
    bool in_pkg = false;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#') continue;
        if (line == "[[package]]") {
            if (in_pkg && !cur.name.empty()) lf.packages.push_back(cur);
            cur = LockEntry{};
            in_pkg = true;
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos || !in_pkg) continue;
        std::string k = trim(line.substr(0, eq));
        std::string v = unquote(line.substr(eq + 1));
        if (k == "name") cur.name = v;
        else if (k == "version") cur.version = v;
        else if (k == "source") cur.source = v;
        else if (k == "checksum") cur.checksum = v;
    }
    if (in_pkg && !cur.name.empty()) lf.packages.push_back(cur);
    return lf;
}

bool Lockfile::save_file(const std::string& path, std::string& err) const {
    std::ofstream out(path);
    if (!out) {
        err = "no se pudo escribir lockfile '" + path + "'";
        return false;
    }
    out << "# Axiovar reproducible lockfile (axiovar.lock)\n\n";
    for (const auto& p : packages) {
        out << "[[package]]\n"
            << "name = \"" << p.name << "\"\n"
            << "version = \"" << p.version << "\"\n"
            << "source = \"" << p.source << "\"\n"
            << "checksum = \"" << p.checksum << "\"\n\n";
    }
    return true;
}

std::string compute_file_digest(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return "0000000000000000";
    std::ostringstream ss;
    ss << in.rdbuf();
    uint64_t h = fnv1a_64(ss.str());
    char buf[24];
    snprintf(buf, sizeof(buf), "fnv1a:%016llx", static_cast<unsigned long long>(h));
    return std::string(buf);
}

std::optional<std::string> find_manifest_upwards(const std::string& start_dir) {
    std::error_code ec;
    fs::path p = fs::absolute(start_dir, ec);
    if (ec) return std::nullopt;
    while (!p.empty()) {
        fs::path cand = p / "axiovar.toml";
        if (fs::exists(cand, ec)) return cand.string();
        if (p == p.parent_path()) break;
        p = p.parent_path();
    }
    return std::nullopt;
}

} // namespace axiovar::pkg
