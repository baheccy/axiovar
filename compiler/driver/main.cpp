#include "ast/ast_printer.hpp"
#include "c23/c23_codegen.hpp"
#include "diagnostics/diagnostic.hpp"
#include "ir/ir_builder.hpp"
#include "lexer/lexer.hpp"
#include "llvm/llvm_codegen.hpp"
#include "modules/module_resolver.hpp"
#include "optimizer/optimizer.hpp"
#include "ownership/ownership_checker.hpp"
#include "parser/parser.hpp"
#include "semantic/semantic.hpp"
#include "source/source_manager.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace {

void print_usage() {
    std::cout << "Uso: axv <comando> <archivo.axv> [opciones]\n"
              << "Comandos:\n"
              << "  lex <archivo.axv>           Tokeniza el archivo y muestra los tokens\n"
              << "  parse <archivo.axv>         Analiza el archivo y muestra el AST\n"
              << "  check <archivo.axv>         Verifica sintaxis, tipos, módulos y ownership\n"
              << "  ir <archivo.axv>            Muestra la IR tipada e independiente\n"
              << "  emit-c <archivo.axv>        Genera código C23 (-o archivo.c)\n"
              << "  emit-llvm <archivo.axv>     Genera LLVM IR textual (-o archivo.ll)\n"
              << "  build <archivo.axv>         Compila y enlaza con axiovar_rt\n"
              << "      -o <salida>             Ruta del ejecutable o biblioteca\n"
              << "      --static-lib            Genera biblioteca estática .a\n"
              << "      --shared-lib            Genera biblioteca compartida .so\n"
              << "      --emit-header           Emite encabezado C ABI (.h)\n"
              << "      --emit-cpp-wrapper      Emite wrapper C++23 (.hpp)\n"
              << "  run <archivo.axv>           Compila a temporal y ejecuta retornando su exit code\n"
              << "  --version                   Muestra la versión de Axiovar\n"
              << "  --help                      Muestra esta ayuda\n";
}

std::string find_dir_containing(const std::string& exe_dir, const std::string& filename,
                                const char* env_var, const std::vector<std::string>& extra_rels) {
    if (env_var) {
        if (const char* e = std::getenv(env_var)) {
            if (fs::exists(fs::path(e) / filename)) return e;
        }
    }
    std::vector<fs::path> cands;
    for (const auto& rel : extra_rels) {
        if (!exe_dir.empty()) cands.push_back(fs::path(exe_dir) / rel);
        cands.push_back(fs::path(rel));
    }
    std::error_code ec;
    for (const auto& c : cands) {
        if (fs::exists(c / filename, ec)) {
            return fs::weakly_canonical(c, ec).string();
        }
    }
    return ".";
}

std::string shell_quote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out += "'";
    return out;
}

int run_shell_status(const std::string& cmd) {
    int rc = std::system(cmd.c_str());
    if (rc == -1) return 1;
    if (WIFEXITED(rc)) return WEXITSTATUS(rc);
    if (WIFSIGNALED(rc)) return 128 + WTERMSIG(rc);
    return 1;
}

bool write_text_file(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << content;
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    std::string exe_dir;
    if (argv[0]) {
        std::error_code ec;
        exe_dir = fs::weakly_canonical(fs::path(argv[0]), ec).parent_path().string();
    }

    std::string cmd = argv[1];
    if (cmd == "--help" || cmd == "-h") {
        print_usage();
        return 0;
    }
    if (cmd == "--version" || cmd == "-v") {
        std::cout << "axv (Axiovar Compiler) 0.3.0\n";
        return 0;
    }

    bool valid_cmd = (cmd == "lex" || cmd == "parse" || cmd == "check" ||
                      cmd == "ir" || cmd == "emit-c" || cmd == "emit-llvm" ||
                      cmd == "build" || cmd == "run");
    if (!valid_cmd || argc < 3) {
        print_usage();
        return 1;
    }

    std::string path;
    std::string out_path;
    bool static_lib = false;
    bool shared_lib = false;
    bool emit_header = false;
    bool emit_cpp_wrapper = false;

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-o" && i + 1 < argc) {
            out_path = argv[++i];
        } else if (a == "--static-lib") {
            static_lib = true;
        } else if (a == "--shared-lib") {
            shared_lib = true;
        } else if (a == "--emit-header") {
            emit_header = true;
        } else if (a == "--emit-cpp-wrapper") {
            emit_cpp_wrapper = true;
        } else if (path.empty()) {
            path = a;
        }
    }

    if (path.empty()) {
        print_usage();
        return 1;
    }

    axiovar::SourceManager sm;
    std::string load_err;
    auto file_id = sm.load_file(path, load_err);
    if (!file_id) {
        std::cerr << "error: " << load_err << "\n";
        return 1;
    }

    axiovar::DiagnosticEngine diags;
    axiovar::Lexer lexer(sm, *file_id, diags);
    auto tokens = lexer.tokenize();

    if (cmd == "lex") {
        for (const auto& t : tokens) {
            std::cout << t.span.line << ":" << t.span.column << "\t"
                      << axiovar::token_kind_name(t.kind) << "\t'" << t.lexeme << "'\n";
        }
        if (diags.has_errors()) {
            diags.render_all(sm, std::cerr);
            return 1;
        }
        return 0;
    }

    axiovar::Parser parser(std::move(tokens), diags);
    axiovar::Program root_prog = parser.parse_program();

    if (cmd == "parse") {
        if (diags.has_errors()) {
            diags.render_all(sm, std::cerr);
            return 1;
        }
        axiovar::AstPrinter printer(std::cout);
        printer.print(root_prog);
        return 0;
    }

    axiovar::ModuleResolver resolver(sm, diags, exe_dir);
    axiovar::ResolvedProgram resolved = resolver.resolve(std::move(root_prog), path);

    if (!diags.has_errors()) {
        axiovar::SemanticChecker sem(diags, 64);
        sem.set_module_aliases(resolved.module_aliases);
        sem.check(resolved.program);
    }

    if (!diags.has_errors()) {
        axiovar::OwnershipChecker own(diags);
        own.check(resolved.program);
    }

    if (diags.has_errors()) {
        diags.render_all(sm, std::cerr);
        return 1;
    }

    if (cmd == "check") {
        std::cout << "OK: " << path << " (" << resolved.program.items.size()
                  << " elementos verificados)\n";
        return 0;
    }

    axiovar::ir::IrBuilder builder(diags, 64);
    builder.set_module_aliases(resolved.module_aliases);
    axiovar::ir::IrModule ir_mod = builder.build(resolved.program);
    axiovar::ir::Optimizer opt;
    opt.optimize(ir_mod);

    if (diags.has_errors()) {
        diags.render_all(sm, std::cerr);
        return 1;
    }

    if (cmd == "ir") {
        axiovar::ir::print_ir(ir_mod, std::cout);
        return 0;
    }

    if (cmd == "emit-llvm") {
        axiovar::llvm::LlvmCodegen llvm_gen;
        std::string ll = llvm_gen.emit_module(ir_mod);
        if (out_path.empty()) {
            std::cout << ll;
        } else if (!write_text_file(out_path, ll)) {
            std::cerr << "error: no se pudo escribir '" << out_path << "'\n";
            return 1;
        }
        return 0;
    }

    axiovar::c23::C23Codegen cgen;
    if (cmd == "emit-c") {
        std::string header_name;
        if (emit_header && !out_path.empty()) {
            fs::path hp = fs::path(out_path);
            hp.replace_extension(".h");
            header_name = hp.filename().string();
            write_text_file(hp.string(), cgen.emit_header(ir_mod));
            if (emit_cpp_wrapper) {
                fs::path hpp = fs::path(out_path);
                hpp.replace_extension(".hpp");
                write_text_file(hpp.string(), cgen.emit_cpp_wrapper(ir_mod, header_name));
            }
        }
        std::string c_src = cgen.emit_source(ir_mod, header_name);
        if (out_path.empty()) {
            std::cout << c_src;
        } else if (!write_text_file(out_path, c_src)) {
            std::cerr << "error: no se pudo escribir '" << out_path << "'\n";
            return 1;
        }
        return 0;
    }

    // build o run
    std::string rt_inc_dir = find_dir_containing(exe_dir, "axiovar_rt.h", "AXIOVAR_RT_DIR",
                                                 {"../../runtime/axiovar_rt", "../runtime/axiovar_rt",
                                                  "runtime/axiovar_rt", "axiovar/runtime/axiovar_rt"});
    std::string rt_lib_dir = find_dir_containing(exe_dir, "libaxiovar_rt.a", "AXIOVAR_LIB_DIR",
                                                 {"..", ".", "build", "axiovar/build"});
    std::string rt_lib_path = (fs::path(rt_lib_dir) / "libaxiovar_rt.a").string();

    std::string stem = fs::path(path).stem().string();
    std::string tmp_base = "/tmp/axv_" + stem + "_" + std::to_string(static_cast<long>(getpid()));
    std::string c_file = tmp_base + ".c";

    std::string header_file;
    std::string header_basename;
    if (emit_header || static_lib || shared_lib || emit_cpp_wrapper) {
        std::string base_out = out_path.empty() ? stem : out_path;
        fs::path hp(base_out);
        if (hp.extension() == ".a" || hp.extension() == ".so") {
            hp.replace_extension(".h");
        } else {
            hp = fs::path(base_out + ".h");
        }
        header_file = hp.string();
        header_basename = hp.filename().string();
        if (!write_text_file(header_file, cgen.emit_header(ir_mod))) {
            std::cerr << "error: no se pudo escribir encabezado '" << header_file << "'\n";
            return 1;
        }
        if (emit_cpp_wrapper) {
            fs::path hpp = hp;
            hpp.replace_extension(".hpp");
            write_text_file(hpp.string(), cgen.emit_cpp_wrapper(ir_mod, header_basename));
        }
    }

    // Siempre incluimos axiovar_rt.h directamente para la unidad .c si no compartimos header en misma carpeta tmp
    std::string c_code = cgen.emit_source(ir_mod, "");
    if (!write_text_file(c_file, c_code)) {
        std::cerr << "error: no se pudo escribir C temporal '" << c_file << "'\n";
        return 1;
    }

    if (static_lib) {
        std::string final_a = out_path.empty() ? ("lib" + stem + ".a") : out_path;
        std::string obj_file = tmp_base + ".o";
        std::string cc_cmd = "gcc -std=c2x -O2 -fPIC -I" + shell_quote(rt_inc_dir) +
                             " -c " + shell_quote(c_file) + " -o " + shell_quote(obj_file);
        int rc = run_shell_status(cc_cmd);
        if (rc == 0) {
            std::string ar_cmd = "ar rcs " + shell_quote(final_a) + " " + shell_quote(obj_file);
            rc = run_shell_status(ar_cmd);
        }
        fs::remove(c_file);
        fs::remove(obj_file);
        return rc;
    }

    if (shared_lib) {
        std::string final_so = out_path.empty() ? ("lib" + stem + ".so") : out_path;
        std::string cc_cmd = "gcc -std=c2x -O2 -shared -fPIC -I" + shell_quote(rt_inc_dir) +
                             " " + shell_quote(c_file) +
                             " -Wl,--whole-archive " + shell_quote(rt_lib_path) +
                             " -Wl,--no-whole-archive -lpthread -lm -ldl -o " + shell_quote(final_so);
        int rc = run_shell_status(cc_cmd);
        fs::remove(c_file);
        return rc;
    }

    std::string target_bin = (cmd == "run") ? (tmp_base + ".out")
                                            : (out_path.empty() ? stem : out_path);
    std::string cc_cmd = "gcc -std=c2x -O2 -I" + shell_quote(rt_inc_dir) +
                         " " + shell_quote(c_file) + " " + shell_quote(rt_lib_path) +
                         " -lpthread -lm -ldl -o " + shell_quote(target_bin);
    int rc = run_shell_status(cc_cmd);
    fs::remove(c_file);
    if (rc != 0) return rc;

    if (cmd == "run") {
        int exec_rc = run_shell_status(shell_quote(target_bin));
        fs::remove(target_bin);
        return exec_rc;
    }

    return 0;
}
