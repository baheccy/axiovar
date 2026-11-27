#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

int run_cmd(const std::string& cmd) {
    int rc = std::system(cmd.c_str());
    if (rc == -1) return 1;
    if (WIFEXITED(rc)) return WEXITSTATUS(rc);
    return 1;
}

std::string slurp(const std::string& p) {
    std::ifstream in(p);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void test_examples_compile_and_run() {
    const std::string log_path = "/tmp/axv_int_examples.txt";
    assert(run_cmd("build/bin/axv run examples/hello.axv >" + log_path) == 0);
    assert(slurp(log_path).find("13") != std::string::npos);

    assert(run_cmd("build/bin/axv run examples/operators.axv >" + log_path) == 0);
    assert(slurp(log_path).find("total = 6") != std::string::npos);

    assert(run_cmd("build/bin/axv run examples/structs_enums_flow.axv >" + log_path) == 0);
    std::string sef = slurp(log_path);
    assert(sef.find("hola pedro") != std::string::npos);
    assert(sef.find("radio = 2.5") != std::string::npos);

    assert(run_cmd("build/bin/axv run examples/errors_memory_concurrency.axv >" + log_path) == 0);
    std::string emc = slurp(log_path);
    assert(emc.find("r = 2, v = 5") != std::string::npos);
    fs::remove(log_path);
}

void test_runtime_oob_panic_e2e() {
    const std::string p = "/tmp/axv_int_oob.axv";
    {
        std::ofstream out(p);
        out << "fn void:main() {\n"
               "    i32[3]:arr = [10, 20, 30]\n"
               "    i32:x = arr[5]\n"
               "    console.out(\"{x}\")\n"
               "}\n";
    }
    int rc = run_cmd("build/bin/axv run " + p + " 2>/dev/null");
    assert(rc == 101);
    fs::remove(p);
}

void test_generics_and_safe_e2e() {
    const std::string p = "/tmp/axv_int_gen_safe.axv";
    const std::string out_txt = "/tmp/axv_int_gen_safe.out";
    {
        std::ofstream out(p);
        out << R"(fn T:mayor<T: Ord>(T:a, T:b) {
    if a > b: return a
    return b
}

fn Result<i8, str>:prueba_segura() {
    a := safe.add(10, 20)?
    return ok(a)
}

fn void:main() {
    i32:m1 = mayor(12, 45)
    f64:m2 = mayor(1.5, 9.25)
    i8:w = 127 + 1
    i32:z = 42 / 0
    console.out("m1={m1},m2={m2},w={w},z={z}")
}
)";
    }
    assert(run_cmd("build/bin/axv run " + p + " >" + out_txt) == 0);
    std::string s = slurp(out_txt);
    assert(s.find("m1=45") != std::string::npos);
    assert(s.find("m2=9.25") != std::string::npos);
    assert(s.find("w=-128") != std::string::npos);
    assert(s.find("z=0") != std::string::npos);
    fs::remove(p);
    fs::remove(out_txt);
}

void test_c_and_cpp_ffi_interop() {
    std::string dir = "/tmp/axv_ffi_test";
    fs::remove_all(dir);
    fs::create_directories(dir);

    std::string axv_lib = dir + "/mylib.axv";
    {
        std::ofstream out(axv_lib);
        out << R"(pub fn i32:axv_suma(i32:a, i32:b) {
    return a + b
}

pub fn str:axv_saludo() {
    return "hola desde axiovar abi"
}
)";
    }

    assert(run_cmd("build/bin/axv build " + axv_lib + " -o " + dir + "/libmylib.a --static-lib --emit-header --emit-cpp-wrapper") == 0);
    assert(fs::exists(dir + "/libmylib.a"));
    assert(fs::exists(dir + "/libmylib.h"));
    assert(fs::exists(dir + "/libmylib.hpp"));

    // Llamador C23 puro
    {
        std::ofstream c_caller(dir + "/caller.c");
        c_caller << "#include \"libmylib.h\"\n"
                    "#include <assert.h>\n"
                    "#include <string.h>\n"
                    "int main(void) {\n"
                    "    assert(axv_suma(20, 22) == 42);\n"
                    "    axv_str s = axv_saludo();\n"
                    "    assert(strcmp(s.data, \"hola desde axiovar abi\") == 0);\n"
                    "    return 0;\n"
                    "}\n";
    }
    assert(run_cmd("gcc -std=c2x -I" + dir + " -Iruntime/axiovar_rt " + dir + "/caller.c " +
                   dir + "/libmylib.a build/libaxiovar_rt.a -lpthread -lm -ldl -o " + dir + "/c_caller") == 0);
    assert(run_cmd(dir + "/c_caller") == 0);

    // Llamador C++23 con wrapper generado
    {
        std::ofstream cpp_caller(dir + "/caller.cpp");
        cpp_caller << "#include \"libmylib.hpp\"\n"
                      "#include <cassert>\n"
                      "int main() {\n"
                      "    assert(axiovar_ffi::axv_suma(100, 23) == 123);\n"
                      "    assert(axiovar_ffi::axv_saludo() == \"hola desde axiovar abi\");\n"
                      "    return 0;\n"
                      "}\n";
    }
    assert(run_cmd("g++ -std=c++23 -I" + dir + " -Iruntime/axiovar_rt " + dir + "/caller.cpp " +
                   dir + "/libmylib.a build/libaxiovar_rt.a -lpthread -lm -ldl -o " + dir + "/cpp_caller") == 0);
    assert(run_cmd(dir + "/cpp_caller") == 0);

    // Shared library (.so)
    assert(run_cmd("build/bin/axv build " + axv_lib + " -o " + dir + "/libmylib.so --shared-lib") == 0);
    assert(fs::exists(dir + "/libmylib.so"));

    fs::remove_all(dir);
}

void test_llvm_emitter() {
    std::string ll_out = "/tmp/axv_int_llvm.ll";
    assert(run_cmd("build/bin/axv emit-llvm examples/operators.axv -o " + ll_out) == 0);
    std::string ll = slurp(ll_out);
    assert(ll.find("target triple") != std::string::npos);
    assert(ll.find("define i32 @main()") != std::string::npos);
    assert(ll.find("@axv_console_out") != std::string::npos);
    fs::remove(ll_out);
}

void test_tools_fmt_lint_pm_lsp() {
    // 1. axfmt preserva las 3 formas de operadores sin normalizarlas
    std::string fmt_in = "/tmp/axv_fmt_test.axv";
    {
        std::ofstream out(fmt_in);
        out << "fn void:main() {\n"
               "if !true && true OR false IS true DIFFERENT false {\n"
               "console.out(\"ok\")\n"
               "}\n"
               "}\n";
    }
    std::string fmt_out = "/tmp/axv_fmt_out.axv";
    assert(run_cmd("build/bin/axfmt " + fmt_in + " >" + fmt_out) == 0);
    std::string f = slurp(fmt_out);
    assert(f.find("!true && true OR false IS true DIFFERENT false") != std::string::npos);
    assert(f.find("    console.out(\"ok\")") != std::string::npos);
    fs::remove(fmt_in);
    fs::remove(fmt_out);

    // 2. axlint no falla ni advierte por formas de operador válidas
    assert(run_cmd("build/bin/axlint examples/operators.axv >/dev/null") == 0);

    // 3. axpm init / resolve / build / test
    std::string pm_dir = "/tmp/axv_pm_proj";
    fs::remove_all(pm_dir);
    assert(run_cmd("build/bin/axpm init " + pm_dir + " >/dev/null") == 0);
    assert(fs::exists(pm_dir + "/axiovar.toml"));
    assert(run_cmd("cd " + pm_dir + " && " + fs::current_path().string() + "/build/bin/axpm resolve >/dev/null") == 0);
    assert(fs::exists(pm_dir + "/axiovar.lock"));
    assert(run_cmd("cd " + pm_dir + " && " + fs::current_path().string() + "/build/bin/axpm build >/dev/null") == 0);
    fs::remove_all(pm_dir);

    // 4. LSP JSON-RPC handshake + didOpen diagnostics + shutdown/exit
    auto make_frame = [](const std::string& json) {
        return "Content-Length: " + std::to_string(json.size()) + "\r\n\r\n" + json;
    };
    std::string lsp_in =
        make_frame("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{}}") +
        make_frame("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{\"uri\":\"file:///t.axv\",\"text\":\"fn void:main() { x := 1 }\"}}}") +
        make_frame("{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"shutdown\"}") +
        make_frame("{\"jsonrpc\":\"2.0\",\"method\":\"exit\"}");
    std::string lsp_in_file = "/tmp/axv_lsp_in.txt";
    std::string lsp_out_file = "/tmp/axv_lsp_out.txt";
    {
        std::ofstream out(lsp_in_file, std::ios::binary);
        out << lsp_in;
    }
    assert(run_cmd("build/bin/axiovar-lsp <" + lsp_in_file + " >" + lsp_out_file) == 0);
    std::string lsp_out = slurp(lsp_out_file);
    assert(lsp_out.find("axiovar-lsp") != std::string::npos);
    assert(lsp_out.find("publishDiagnostics") != std::string::npos);
    fs::remove(lsp_in_file);
    fs::remove(lsp_out_file);
}

} // namespace

int main() {
    test_examples_compile_and_run();
    test_runtime_oob_panic_e2e();
    test_generics_and_safe_e2e();
    test_c_and_cpp_ffi_interop();
    test_llvm_emitter();
    test_tools_fmt_lint_pm_lsp();
    std::cout << "[PASS] integration tests (end-to-end C23 binaries, C/C++ ABI, LLVM IR, tools, LSP)\n";
    return 0;
}
