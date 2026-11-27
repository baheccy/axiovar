extern "C" {
#include "axiovar_rt.h"
}

#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sys/wait.h>

namespace fs = std::filesystem;

namespace {

int run_cmd(const std::string& cmd) {
    int rc = std::system(cmd.c_str());
    if (rc == -1) return 1;
    if (WIFEXITED(rc)) return WEXITSTATUS(rc);
    return 1;
}

void test_runtime_stdlib() {
    // std.fs
    std::string tmp_path = "/tmp/axv_stdlib_test_file.txt";
    axv_str p = axv_str_from_cstr(tmp_path.c_str());
    axv_str body = axv_str_from_cstr("axiovar std.fs ok");
    assert(axv_fs_write_file(p, body));
    assert(axv_fs_exists(p));
    assert(axv_fs_size(p) == 17);
    axv_str read_back = axv_str_empty();
    assert(axv_fs_read_file(p, &read_back));
    assert(axv_str_eq(read_back, body));
    axv_str_free(read_back);
    assert(axv_fs_remove(p));
    assert(!axv_fs_exists(p));

    // std.time
    int64_t t1 = axv_time_now_ms();
    axv_time_sleep_ms(10);
    int64_t t2 = axv_time_now_ms();
    assert(t2 >= t1);
    axv_str utc = axv_time_format_utc(0);
    assert(axv_str_eq(utc, axv_str_from_cstr("1970-01-01T00:00:00Z")));
    axv_str_free(utc);

    // std.json
    axv_str jerr = axv_str_empty();
    axv_json_val* j = axv_json_parse(axv_str_from_cstr("{\"lang\":\"Axiovar\",\"ver\":3,\"ok\":true,\"nums\":[1,2]}"), &jerr);
    assert(j != nullptr);
    assert(axv_json_type(j) == AXV_JSON_OBJECT);
    assert(axv_str_eq(axv_json_as_string(axv_json_object_get(j, axv_str_from_cstr("lang"))),
                      axv_str_from_cstr("Axiovar")));
    assert(axv_json_as_number(axv_json_object_get(j, axv_str_from_cstr("ver"))) == 3.0);
    assert(axv_json_as_bool(axv_json_object_get(j, axv_str_from_cstr("ok"))) == true);
    const axv_json_val* nums = axv_json_object_get(j, axv_str_from_cstr("nums"));
    assert(axv_json_array_len(nums) == 2);
    axv_str serialized = axv_json_stringify(j);
    assert(axv_str_find(serialized, axv_str_from_cstr("Axiovar")) >= 0);
    axv_str_free(serialized);
    axv_json_free(j);

    axv_json_val* bad = axv_json_parse(axv_str_from_cstr("{invalido"), &jerr);
    assert(bad == nullptr);
    assert(axv_str_byte_len(jerr) > 0);
    axv_str_free(jerr);

    // std.sqlite vía libsqlite3.so.0 dinámica
    axv_str serr = axv_str_empty();
    axv_sqlite_db* db = axv_sqlite_open(axv_str_from_cstr(":memory:"), &serr);
    assert(db != nullptr);
    assert(axv_sqlite_exec(db, axv_str_from_cstr("CREATE TABLE t(id INTEGER, name TEXT);"), &serr));
    axv_sqlite_stmt* ins = axv_sqlite_prepare(db, axv_str_from_cstr("INSERT INTO t VALUES(?, ?);"), &serr);
    assert(ins != nullptr);
    assert(axv_sqlite_bind_int(ins, 1, 7));
    assert(axv_sqlite_bind_text(ins, 2, axv_str_from_cstr("axiovar")));
    assert(axv_sqlite_step(ins) == 0);
    axv_sqlite_finalize(ins);

    axv_sqlite_stmt* sel = axv_sqlite_prepare(db, axv_str_from_cstr("SELECT id, name FROM t;"), &serr);
    assert(sel != nullptr);
    assert(axv_sqlite_step(sel) == 1);
    assert(axv_sqlite_col_int(sel, 0) == 7);
    axv_str row_name = axv_sqlite_col_text(sel, 1);
    assert(axv_str_eq(row_name, axv_str_from_cstr("axiovar")));
    axv_str_free(row_name);
    assert(axv_sqlite_step(sel) == 0);
    axv_sqlite_finalize(sel);
    axv_sqlite_close(db);
}

void test_axv_std_imports_end_to_end() {
    std::string prog_path = "/tmp/axv_test_stdlib_e2e.axv";
    {
        std::ofstream out(prog_path);
        out << R"(import std.core
import std.math
import std.fs
import std.time
import std.json
import std.sqlite
import std.console

fn Result<bool, str>:correr() {
    f64:r = math.sqrt_f64(16.0)
    if r DIFFERENT 4.0: return err("sqrt fallo")

    str:joined = core.str_concat("axio", "var")
    if joined != "axiovar": return err("concat fallo")

    str:fpath = "/tmp/axv_e2e_fs_check.txt"
    fs.write_file(fpath, "contenido")?
    str:leido = fs.read_file(fpath)?
    if leido != "contenido": return err("fs fallo")
    fs.remove(fpath)

    ptr<void>:jv = json.parse("{{\"n\":42}}")?
    defer json.release(jv)
    ptr<void>:nv = json.object_get(jv, "n")
    if json.as_number(nv) != 42.0: return err("json fallo")

    ptr<void>:db = sqlite.open(":memory:")?
    defer sqlite.close(db)
    sqlite.exec(db, "CREATE TABLE x(v INTEGER);")?
    sqlite.exec(db, "INSERT INTO x VALUES(99);")?
    ptr<void>:st = sqlite.prepare(db, "SELECT v FROM x;")?
    defer sqlite.finalize(st)
    if sqlite.step(st) IS 1 {
        i64:val = sqlite.col_int(st, 0)
        console.out("sqlite_val={val}")
    }

    i64:t0 = time.now_ms()
    if t0 <= 0: return err("time fallo")
    console.println("console_mod_ok")
    return ok(true)
}

fn void:main() {
    r := correr()
    console.out("stdlib_e2e_ok")
}
)";
    }

    int rc = run_cmd("build/bin/axv run " + prog_path + " >/tmp/axv_stdlib_out.txt");
    assert(rc == 0);
    std::ifstream in("/tmp/axv_stdlib_out.txt");
    std::string out_txt((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    assert(out_txt.find("sqlite_val=99") != std::string::npos);
    assert(out_txt.find("stdlib_e2e_ok") != std::string::npos);
    fs::remove(prog_path);
    fs::remove("/tmp/axv_stdlib_out.txt");

    // Verificar rechazo estricto de import std.io por ODR-003
    std::string odr_path = "/tmp/axv_test_odr003.axv";
    {
        std::ofstream out(odr_path);
        out << "import std.io\nfn void:main() {}\n";
    }
    int odr_rc = run_cmd("build/bin/axv check " + odr_path + " 2>/dev/null");
    assert(odr_rc != 0);
    fs::remove(odr_path);
}

} // namespace

int main() {
    test_runtime_stdlib();
    test_axv_std_imports_end_to_end();
    std::cout << "[PASS] stdlib tests (core, math, fs, json, sqlite, time, console, ODR-003)\n";
    return 0;
}
