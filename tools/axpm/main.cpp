#include "packages/manifest.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/wait.h>

namespace fs = std::filesystem;

namespace {

int run_cmd(const std::string& cmd) {
    int rc = std::system(cmd.c_str());
    if (rc == -1) return 1;
    if (WIFEXITED(rc)) return WEXITSTATUS(rc);
    return 1;
}

std::string find_axv_bin(const char* argv0) {
    if (argv0) {
        std::error_code ec;
        fs::path p = fs::weakly_canonical(fs::path(argv0), ec).parent_path() / "axv";
        if (fs::exists(p, ec)) return p.string();
    }
    if (fs::exists("build/bin/axv")) return "build/bin/axv";
    return "axv";
}

void print_usage() {
    std::cout << "Uso: axpm <subcomando> [argumentos]\n"
              << "  init [nombre]                     Inicializa proyecto con axiovar.toml y src/main.axv\n"
              << "  add <dep> --path <ruta> [--ver v] Añade dependencia local con SemVer a axiovar.toml\n"
              << "  resolve                           Valida SemVer y genera axiovar.lock reproducible\n"
              << "  build [-o salida]                 Resuelve dependencias y compila con axv\n"
              << "  test                              Ejecuta tests/*.axv con axv run\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    std::string sub = argv[1];
    std::string axv = find_axv_bin(argv[0]);

    if (sub == "--help" || sub == "-h") {
        print_usage();
        return 0;
    }

    if (sub == "init") {
        std::string raw_arg = (argc >= 3) ? argv[2] : "";
        fs::path root = raw_arg.empty() ? fs::current_path() : fs::path(raw_arg);
        std::string pkg_name = root.filename().string();
        if (pkg_name.empty()) pkg_name = "app";
        std::error_code ec;
        fs::create_directories(root / "src", ec);
        fs::create_directories(root / "tests", ec);

        axiovar::pkg::PackageManifest m;
        m.name = pkg_name;
        m.version = "0.1.0";
        m.entry = "src/main.axv";
        std::string err;
        if (!m.save_file((root / "axiovar.toml").string(), err)) {
            std::cerr << "error: " << err << "\n";
            return 1;
        }
        std::ofstream main_axv(root / "src/main.axv");
        main_axv << "fn void:main() {\n    console.out(\"hola desde " << pkg_name << "\")\n}\n";
        std::cout << "Proyecto Axiovar '" << pkg_name << "' inicializado en " << root.string() << "\n";
        return 0;
    }

    if (sub == "add") {
        if (argc < 3) {
            print_usage();
            return 1;
        }
        axiovar::pkg::DependencySpec dep;
        dep.name = argv[2];
        for (int i = 3; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--path" && i + 1 < argc) dep.path = argv[++i];
            else if ((a == "--ver" || a == "--version") && i + 1 < argc) dep.version_req = argv[++i];
            else if (a == "--system-lib" && i + 1 < argc) dep.system_lib = argv[++i];
        }
        std::string err;
        auto m = axiovar::pkg::PackageManifest::load_file("axiovar.toml", err);
        if (!m) {
            std::cerr << "error: " << err << "\n";
            return 1;
        }
        m->dependencies[dep.name] = dep;
        if (!m->save_file("axiovar.toml", err)) {
            std::cerr << "error: " << err << "\n";
            return 1;
        }
        std::cout << "Dependencia '" << dep.name << "' añadida a axiovar.toml\n";
        return 0;
    }

    if (sub == "resolve" || sub == "build") {
        std::string err;
        auto m = axiovar::pkg::PackageManifest::load_file("axiovar.toml", err);
        if (!m) {
            std::cerr << "error: " << err << "\n";
            return 1;
        }

        axiovar::pkg::Lockfile lf;
        for (const auto& [dname, dspec] : m->dependencies) {
            std::string resolved_ver = "0.1.0";
            std::string checksum = axiovar::pkg::compute_file_digest("axiovar.toml");
            if (!dspec.path.empty()) {
                fs::path dep_toml = fs::path(dspec.path) / "axiovar.toml";
                if (fs::exists(dep_toml)) {
                    std::string derr;
                    auto dm = axiovar::pkg::PackageManifest::load_file(dep_toml.string(), derr);
                    if (!dm) {
                        std::cerr << "error en dependencia '" << dname << "': " << derr << "\n";
                        return 1;
                    }
                    auto sv = axiovar::pkg::SemVer::parse(dm->version);
                    if (!sv || !sv->satisfies(dspec.version_req)) {
                        std::cerr << "error: dependencia '" << dname << "' versión " << dm->version
                                  << " no satisface requisito '" << dspec.version_req << "'\n";
                        return 1;
                    }
                    resolved_ver = dm->version;
                    checksum = axiovar::pkg::compute_file_digest(dep_toml.string());
                }
            }
            lf.packages.push_back(axiovar::pkg::LockEntry{
                dname, resolved_ver, dspec.path.empty() ? "system" : ("path:" + dspec.path), checksum});
        }
        if (!lf.save_file("axiovar.lock", err)) {
            std::cerr << "error: " << err << "\n";
            return 1;
        }
        if (sub == "resolve") {
            std::cout << "Resuelto axiovar.lock (" << lf.packages.size() << " dependencias)\n";
            return 0;
        }

        std::string out_bin = "target/" + m->name;
        for (int i = 2; i < argc; ++i) {
            if (std::string(argv[i]) == "-o" && i + 1 < argc) out_bin = argv[++i];
        }
        fs::create_directories(fs::path(out_bin).parent_path());
        std::string cmd = "\"" + axv + "\" build \"" + m->entry + "\" -o \"" + out_bin + "\"";
        int rc = run_cmd(cmd);
        if (rc == 0) std::cout << "Compilado: " << out_bin << "\n";
        return rc;
    }

    if (sub == "test") {
        std::error_code ec;
        if (!fs::exists("tests", ec)) {
            std::cout << "axpm test: no existe directorio tests/\n";
            return 0;
        }
        int total = 0;
        for (const auto& entry : fs::directory_iterator("tests", ec)) {
            if (entry.path().extension() == ".axv") {
                ++total;
                std::cout << "Ejecutando " << entry.path().string() << "...\n";
                int rc = run_cmd("\"" + axv + "\" run \"" + entry.path().string() + "\"");
                if (rc != 0) return rc;
            }
        }
        std::cout << "axpm test: " << total << " prueba(s) superada(s)\n";
        return 0;
    }

    print_usage();
    return 1;
}
