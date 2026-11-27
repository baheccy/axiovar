#define _POSIX_C_SOURCE 200809L
#include "axiovar_rt.h"

#include <ctype.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* =========================================================================
 * Sistema de archivos (std.fs)
 * ========================================================================= */
static char* to_cstr(axv_str s) {
    char* p = (char*)malloc(s.byte_len + 1);
    if (s.byte_len > 0) memcpy(p, s.data, s.byte_len);
    p[s.byte_len] = '\0';
    return p;
}

bool axv_fs_exists(axv_str path) {
    char* cp = to_cstr(path);
    struct stat st;
    bool ok = (stat(cp, &st) == 0);
    free(cp);
    return ok;
}

bool axv_fs_write_file(axv_str path, axv_str content) {
    char* cp = to_cstr(path);
    FILE* f = fopen(cp, "wb");
    free(cp);
    if (!f) return false;
    size_t w = (content.byte_len > 0) ? fwrite(content.data, 1, content.byte_len, f) : 0;
    fclose(f);
    return w == content.byte_len;
}

bool axv_fs_read_file(axv_str path, axv_str* out_content) {
    char* cp = to_cstr(path);
    FILE* f = fopen(cp, "rb");
    free(cp);
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) {
        fclose(f);
        return false;
    }
    char* buf = (char*)malloc((size_t)sz + 1);
    size_t rd = (sz > 0) ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    buf[rd] = '\0';
    *out_content = (axv_str){buf, rd, true};
    return true;
}

bool axv_fs_remove(axv_str path) {
    char* cp = to_cstr(path);
    bool ok = (unlink(cp) == 0);
    free(cp);
    return ok;
}

bool axv_fs_mkdir(axv_str path) {
    char* cp = to_cstr(path);
    bool ok = (mkdir(cp, 0755) == 0);
    free(cp);
    return ok;
}

int64_t axv_fs_size(axv_str path) {
    char* cp = to_cstr(path);
    struct stat st;
    int r = stat(cp, &st);
    free(cp);
    return (r == 0) ? (int64_t)st.st_size : -1;
}

axv_str axv_fs_path_join(axv_str a, axv_str b) {
    if (a.byte_len == 0) return axv_str_concat(b, axv_str_empty());
    if (b.byte_len == 0) return axv_str_concat(a, axv_str_empty());
    if (a.data[a.byte_len - 1] == '/') return axv_str_concat(a, b);
    axv_str slash = axv_str_from_cstr("/");
    axv_str tmp = axv_str_concat(a, slash);
    axv_str res = axv_str_concat(tmp, b);
    axv_str_free(tmp);
    return res;
}

/* =========================================================================
 * Tiempo (std.time)
 * ========================================================================= */
int64_t axv_time_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
}

int64_t axv_time_now_ms(void) {
    return axv_time_now_ns() / 1000000LL;
}

void axv_time_sleep_ms(int64_t ms) {
    if (ms <= 0) return;
    struct timespec req;
    req.tv_sec = ms / 1000;
    req.tv_nsec = (ms % 1000) * 1000000LL;
    nanosleep(&req, NULL);
}

axv_str axv_time_format_utc(int64_t epoch_ms) {
    time_t sec = (time_t)(epoch_ms / 1000);
    struct tm tmv;
    gmtime_r(&sec, &tmv);
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                     tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
                     tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    char* out = (char*)malloc((size_t)n + 1);
    memcpy(out, buf, (size_t)n + 1);
    return (axv_str){out, (size_t)n, true};
}

/* =========================================================================
 * JSON (std.json)
 * ========================================================================= */
typedef struct axv_json_kv {
    char* key;
    axv_json_val* val;
} axv_json_kv;

struct axv_json_val {
    axv_json_kind kind;
    bool bool_val;
    double num_val;
    char* str_val;
    size_t str_len;
    axv_json_val** arr_items;
    size_t arr_len;
    axv_json_kv* obj_items;
    size_t obj_len;
};

typedef struct {
    const char* p;
    const char* end;
    const char* err;
} json_parser;

static void json_skip_ws(json_parser* jp) {
    while (jp->p < jp->end && (*jp->p == ' ' || *jp->p == '\t' || *jp->p == '\n' || *jp->p == '\r')) {
        ++jp->p;
    }
}

static axv_json_val* json_alloc(axv_json_kind k) {
    axv_json_val* v = (axv_json_val*)calloc(1, sizeof(axv_json_val));
    v->kind = k;
    return v;
}

static char* json_parse_raw_str(json_parser* jp, size_t* out_len) {
    if (jp->p >= jp->end || *jp->p != '"') {
        jp->err = "se esperaba '\"' en cadena JSON";
        return NULL;
    }
    ++jp->p;
    size_t cap = 32;
    size_t len = 0;
    char* buf = (char*)malloc(cap);
    while (jp->p < jp->end && *jp->p != '"') {
        char c = *jp->p++;
        if (c == '\\') {
            if (jp->p >= jp->end) { jp->err = "escape sin terminar en JSON"; free(buf); return NULL; }
            char e = *jp->p++;
            switch (e) {
                case '"': c = '"'; break;
                case '\\': c = '\\'; break;
                case '/': c = '/'; break;
                case 'b': c = '\b'; break;
                case 'f': c = '\f'; break;
                case 'n': c = '\n'; break;
                case 'r': c = '\r'; break;
                case 't': c = '\t'; break;
                default: c = e; break;
            }
        }
        if (len + 2 >= cap) { cap *= 2; buf = (char*)realloc(buf, cap); }
        buf[len++] = c;
    }
    if (jp->p >= jp->end || *jp->p != '"') {
        jp->err = "cadena JSON sin cerrar";
        free(buf);
        return NULL;
    }
    ++jp->p;
    buf[len] = '\0';
    *out_len = len;
    return buf;
}

static axv_json_val* json_parse_value(json_parser* jp);

static axv_json_val* json_parse_value(json_parser* jp) {
    json_skip_ws(jp);
    if (jp->p >= jp->end) { jp->err = "fin inesperado en JSON"; return NULL; }
    char c = *jp->p;
    if (c == 'n' && jp->end - jp->p >= 4 && memcmp(jp->p, "null", 4) == 0) {
        jp->p += 4;
        return json_alloc(AXV_JSON_NULL);
    }
    if (c == 't' && jp->end - jp->p >= 4 && memcmp(jp->p, "true", 4) == 0) {
        jp->p += 4;
        axv_json_val* v = json_alloc(AXV_JSON_BOOL);
        v->bool_val = true;
        return v;
    }
    if (c == 'f' && jp->end - jp->p >= 5 && memcmp(jp->p, "false", 5) == 0) {
        jp->p += 5;
        axv_json_val* v = json_alloc(AXV_JSON_BOOL);
        v->bool_val = false;
        return v;
    }
    if (c == '"') {
        size_t len = 0;
        char* s = json_parse_raw_str(jp, &len);
        if (!s) return NULL;
        axv_json_val* v = json_alloc(AXV_JSON_STRING);
        v->str_val = s;
        v->str_len = len;
        return v;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        char* endptr = NULL;
        double num = strtod(jp->p, &endptr);
        if (endptr == jp->p) { jp->err = "número JSON inválido"; return NULL; }
        jp->p = endptr;
        axv_json_val* v = json_alloc(AXV_JSON_NUMBER);
        v->num_val = num;
        return v;
    }
    if (c == '[') {
        ++jp->p;
        axv_json_val* arr = json_alloc(AXV_JSON_ARRAY);
        json_skip_ws(jp);
        if (jp->p < jp->end && *jp->p == ']') { ++jp->p; return arr; }
        size_t cap = 4;
        arr->arr_items = (axv_json_val**)malloc(cap * sizeof(axv_json_val*));
        while (true) {
            axv_json_val* item = json_parse_value(jp);
            if (!item) { axv_json_free(arr); return NULL; }
            if (arr->arr_len == cap) {
                cap *= 2;
                arr->arr_items = (axv_json_val**)realloc(arr->arr_items, cap * sizeof(axv_json_val*));
            }
            arr->arr_items[arr->arr_len++] = item;
            json_skip_ws(jp);
            if (jp->p < jp->end && *jp->p == ',') { ++jp->p; continue; }
            if (jp->p < jp->end && *jp->p == ']') { ++jp->p; break; }
            jp->err = "se esperaba ',' o ']' en arreglo JSON";
            axv_json_free(arr);
            return NULL;
        }
        return arr;
    }
    if (c == '{') {
        ++jp->p;
        axv_json_val* obj = json_alloc(AXV_JSON_OBJECT);
        json_skip_ws(jp);
        if (jp->p < jp->end && *jp->p == '}') { ++jp->p; return obj; }
        size_t cap = 4;
        obj->obj_items = (axv_json_kv*)malloc(cap * sizeof(axv_json_kv));
        while (true) {
            json_skip_ws(jp);
            size_t klen = 0;
            char* key = json_parse_raw_str(jp, &klen);
            if (!key) { axv_json_free(obj); return NULL; }
            json_skip_ws(jp);
            if (jp->p >= jp->end || *jp->p != ':') {
                free(key);
                jp->err = "se esperaba ':' en objeto JSON";
                axv_json_free(obj);
                return NULL;
            }
            ++jp->p;
            axv_json_val* val = json_parse_value(jp);
            if (!val) { free(key); axv_json_free(obj); return NULL; }
            if (obj->obj_len == cap) {
                cap *= 2;
                obj->obj_items = (axv_json_kv*)realloc(obj->obj_items, cap * sizeof(axv_json_kv));
            }
            obj->obj_items[obj->obj_len++] = (axv_json_kv){key, val};
            json_skip_ws(jp);
            if (jp->p < jp->end && *jp->p == ',') { ++jp->p; continue; }
            if (jp->p < jp->end && *jp->p == '}') { ++jp->p; break; }
            jp->err = "se esperaba ',' o '}' en objeto JSON";
            axv_json_free(obj);
            return NULL;
        }
        return obj;
    }
    jp->err = "carácter inesperado en JSON";
    return NULL;
}

axv_json_val* axv_json_parse(axv_str input, axv_str* out_err) {
    json_parser jp = {input.data, input.data + input.byte_len, NULL};
    axv_json_val* root = json_parse_value(&jp);
    if (!root) {
        if (out_err) *out_err = axv_str_from_cstr(jp.err ? jp.err : "error de parseo JSON");
        return NULL;
    }
    json_skip_ws(&jp);
    if (jp.p != jp.end) {
        axv_json_free(root);
        if (out_err) *out_err = axv_str_from_cstr("datos extra tras valor JSON");
        return NULL;
    }
    return root;
}

void axv_json_free(axv_json_val* v) {
    if (!v) return;
    free(v->str_val);
    for (size_t i = 0; i < v->arr_len; ++i) axv_json_free(v->arr_items[i]);
    free(v->arr_items);
    for (size_t i = 0; i < v->obj_len; ++i) {
        free(v->obj_items[i].key);
        axv_json_free(v->obj_items[i].val);
    }
    free(v->obj_items);
    free(v);
}

axv_json_kind axv_json_type(const axv_json_val* v) { return v ? v->kind : AXV_JSON_NULL; }
bool axv_json_as_bool(const axv_json_val* v) { return v && v->bool_val; }
double axv_json_as_number(const axv_json_val* v) { return v ? v->num_val : 0.0; }
axv_str axv_json_as_string(const axv_json_val* v) {
    return (v && v->str_val) ? (axv_str){v->str_val, v->str_len, false} : axv_str_empty();
}
size_t axv_json_array_len(const axv_json_val* v) { return v ? v->arr_len : 0; }
const axv_json_val* axv_json_array_get(const axv_json_val* v, size_t idx) {
    return (v && idx < v->arr_len) ? v->arr_items[idx] : NULL;
}
const axv_json_val* axv_json_object_get(const axv_json_val* v, axv_str key) {
    if (!v || v->kind != AXV_JSON_OBJECT) return NULL;
    for (size_t i = 0; i < v->obj_len; ++i) {
        if (strlen(v->obj_items[i].key) == key.byte_len &&
            memcmp(v->obj_items[i].key, key.data, key.byte_len) == 0) {
            return v->obj_items[i].val;
        }
    }
    return NULL;
}

typedef struct {
    char* buf;
    size_t len;
    size_t cap;
} str_builder;

static void sb_append(str_builder* sb, const char* s, size_t n) {
    if (sb->len + n + 1 > sb->cap) {
        sb->cap = (sb->cap == 0) ? (n + 64) : (sb->cap * 2 + n);
        sb->buf = (char*)realloc(sb->buf, sb->cap);
    }
    memcpy(sb->buf + sb->len, s, n);
    sb->len += n;
    sb->buf[sb->len] = '\0';
}

static void json_write_str(str_builder* sb, const char* s, size_t n) {
    sb_append(sb, "\"", 1);
    for (size_t i = 0; i < n; ++i) {
        char c = s[i];
        if (c == '"') sb_append(sb, "\\\"", 2);
        else if (c == '\\') sb_append(sb, "\\\\", 2);
        else if (c == '\n') sb_append(sb, "\\n", 2);
        else if (c == '\r') sb_append(sb, "\\r", 2);
        else if (c == '\t') sb_append(sb, "\\t", 2);
        else sb_append(sb, &c, 1);
    }
    sb_append(sb, "\"", 1);
}

static void json_write_val(str_builder* sb, const axv_json_val* v) {
    if (!v || v->kind == AXV_JSON_NULL) { sb_append(sb, "null", 4); return; }
    switch (v->kind) {
        case AXV_JSON_NULL: sb_append(sb, "null", 4); break;
        case AXV_JSON_BOOL: sb_append(sb, v->bool_val ? "true" : "false", v->bool_val ? 4 : 5); break;
        case AXV_JSON_NUMBER: {
            char nb[64];
            int nn = snprintf(nb, sizeof(nb), "%g", v->num_val);
            sb_append(sb, nb, (size_t)nn);
            break;
        }
        case AXV_JSON_STRING: json_write_str(sb, v->str_val, v->str_len); break;
        case AXV_JSON_ARRAY:
            sb_append(sb, "[", 1);
            for (size_t i = 0; i < v->arr_len; ++i) {
                if (i > 0) sb_append(sb, ",", 1);
                json_write_val(sb, v->arr_items[i]);
            }
            sb_append(sb, "]", 1);
            break;
        case AXV_JSON_OBJECT:
            sb_append(sb, "{", 1);
            for (size_t i = 0; i < v->obj_len; ++i) {
                if (i > 0) sb_append(sb, ",", 1);
                json_write_str(sb, v->obj_items[i].key, strlen(v->obj_items[i].key));
                sb_append(sb, ":", 1);
                json_write_val(sb, v->obj_items[i].val);
            }
            sb_append(sb, "}", 1);
            break;
    }
}

axv_str axv_json_stringify(const axv_json_val* v) {
    str_builder sb = {NULL, 0, 0};
    json_write_val(&sb, v);
    return (axv_str){sb.buf, sb.len, true};
}

/* =========================================================================
 * SQLite modular mediante carga dinámica de libsqlite3.so.0 (std.sqlite)
 * ========================================================================= */
typedef int (*fn_sqlite3_open)(const char*, void**);
typedef int (*fn_sqlite3_close)(void*);
typedef int (*fn_sqlite3_exec)(void*, const char*, void*, void*, char**);
typedef void (*fn_sqlite3_free)(void*);
typedef const char* (*fn_sqlite3_errmsg)(void*);
typedef int (*fn_sqlite3_prepare_v2)(void*, const char*, int, void**, const char**);
typedef int (*fn_sqlite3_bind_int64)(void*, int, int64_t);
typedef int (*fn_sqlite3_bind_text)(void*, int, const char*, int, void(*)(void*));
typedef int (*fn_sqlite3_step)(void*);
typedef int64_t (*fn_sqlite3_column_int64)(void*, int);
typedef const unsigned char* (*fn_sqlite3_column_text)(void*, int);
typedef int (*fn_sqlite3_finalize)(void*);

static struct {
    bool initialized;
    bool loaded;
    void* handle;
    fn_sqlite3_open open;
    fn_sqlite3_close close;
    fn_sqlite3_exec exec;
    fn_sqlite3_free sfree;
    fn_sqlite3_errmsg errmsg;
    fn_sqlite3_prepare_v2 prepare_v2;
    fn_sqlite3_bind_int64 bind_int64;
    fn_sqlite3_bind_text bind_text;
    fn_sqlite3_step step;
    fn_sqlite3_column_int64 column_int64;
    fn_sqlite3_column_text column_text;
    fn_sqlite3_finalize finalize;
} g_sqlite = {0};

static bool ensure_sqlite_loaded(axv_str* out_err) {
    if (g_sqlite.initialized) {
        if (!g_sqlite.loaded && out_err) {
            *out_err = axv_str_from_cstr("libsqlite3.so.0 no disponible en el sistema");
        }
        return g_sqlite.loaded;
    }
    g_sqlite.initialized = true;
    g_sqlite.handle = dlopen("libsqlite3.so.0", RTLD_LAZY);
    if (!g_sqlite.handle) g_sqlite.handle = dlopen("libsqlite3.so", RTLD_LAZY);
    if (!g_sqlite.handle) {
        if (out_err) *out_err = axv_str_from_cstr("no se pudo cargar libsqlite3.so.0");
        return false;
    }
    *(void**)(&g_sqlite.open) = dlsym(g_sqlite.handle, "sqlite3_open");
    *(void**)(&g_sqlite.close) = dlsym(g_sqlite.handle, "sqlite3_close");
    *(void**)(&g_sqlite.exec) = dlsym(g_sqlite.handle, "sqlite3_exec");
    *(void**)(&g_sqlite.sfree) = dlsym(g_sqlite.handle, "sqlite3_free");
    *(void**)(&g_sqlite.errmsg) = dlsym(g_sqlite.handle, "sqlite3_errmsg");
    *(void**)(&g_sqlite.prepare_v2) = dlsym(g_sqlite.handle, "sqlite3_prepare_v2");
    *(void**)(&g_sqlite.bind_int64) = dlsym(g_sqlite.handle, "sqlite3_bind_int64");
    *(void**)(&g_sqlite.bind_text) = dlsym(g_sqlite.handle, "sqlite3_bind_text");
    *(void**)(&g_sqlite.step) = dlsym(g_sqlite.handle, "sqlite3_step");
    *(void**)(&g_sqlite.column_int64) = dlsym(g_sqlite.handle, "sqlite3_column_int64");
    *(void**)(&g_sqlite.column_text) = dlsym(g_sqlite.handle, "sqlite3_column_text");
    *(void**)(&g_sqlite.finalize) = dlsym(g_sqlite.handle, "sqlite3_finalize");

    g_sqlite.loaded = (g_sqlite.open && g_sqlite.close && g_sqlite.exec &&
                       g_sqlite.prepare_v2 && g_sqlite.step && g_sqlite.finalize);
    if (!g_sqlite.loaded && out_err) {
        *out_err = axv_str_from_cstr("símbolos requeridos de libsqlite3 no encontrados");
    }
    return g_sqlite.loaded;
}

struct axv_sqlite_db { void* raw; };
struct axv_sqlite_stmt { void* raw; };

axv_sqlite_db* axv_sqlite_open(axv_str path, axv_str* out_err) {
    if (!ensure_sqlite_loaded(out_err)) return NULL;
    char* cp = to_cstr(path);
    void* raw = NULL;
    int rc = g_sqlite.open(cp, &raw);
    free(cp);
    if (rc != 0) {
        if (out_err) *out_err = axv_str_from_cstr(raw ? g_sqlite.errmsg(raw) : "error al abrir sqlite");
        if (raw) g_sqlite.close(raw);
        return NULL;
    }
    axv_sqlite_db* db = (axv_sqlite_db*)malloc(sizeof(axv_sqlite_db));
    db->raw = raw;
    return db;
}

void axv_sqlite_close(axv_sqlite_db* db) {
    if (!db) return;
    if (g_sqlite.loaded && db->raw) g_sqlite.close(db->raw);
    free(db);
}

bool axv_sqlite_exec(axv_sqlite_db* db, axv_str sql, axv_str* out_err) {
    if (!db || !g_sqlite.loaded) return false;
    char* csql = to_cstr(sql);
    char* errmsg = NULL;
    int rc = g_sqlite.exec(db->raw, csql, NULL, NULL, &errmsg);
    free(csql);
    if (rc != 0) {
        if (out_err) *out_err = axv_str_from_cstr(errmsg ? errmsg : "error SQL");
        if (errmsg && g_sqlite.sfree) g_sqlite.sfree(errmsg);
        return false;
    }
    return true;
}

axv_sqlite_stmt* axv_sqlite_prepare(axv_sqlite_db* db, axv_str sql, axv_str* out_err) {
    if (!db || !g_sqlite.loaded) return NULL;
    char* csql = to_cstr(sql);
    void* stmt = NULL;
    int rc = g_sqlite.prepare_v2(db->raw, csql, -1, &stmt, NULL);
    free(csql);
    if (rc != 0 || !stmt) {
        if (out_err) *out_err = axv_str_from_cstr(g_sqlite.errmsg(db->raw));
        return NULL;
    }
    axv_sqlite_stmt* st = (axv_sqlite_stmt*)malloc(sizeof(axv_sqlite_stmt));
    st->raw = stmt;
    return st;
}

bool axv_sqlite_bind_int(axv_sqlite_stmt* st, int index, int64_t val) {
    return st && g_sqlite.loaded && g_sqlite.bind_int64(st->raw, index, val) == 0;
}

bool axv_sqlite_bind_text(axv_sqlite_stmt* st, int index, axv_str val) {
    return st && g_sqlite.loaded &&
           g_sqlite.bind_text(st->raw, index, val.data, (int)val.byte_len, (void(*)(void*))-1) == 0;
}

int axv_sqlite_step(axv_sqlite_stmt* st) {
    if (!st || !g_sqlite.loaded) return -1;
    int rc = g_sqlite.step(st->raw);
    if (rc == 100) return 1; /* SQLITE_ROW */
    if (rc == 101) return 0; /* SQLITE_DONE */
    return -1;
}

int64_t axv_sqlite_col_int(axv_sqlite_stmt* st, int col) {
    if (!st || !g_sqlite.loaded) return 0;
    return g_sqlite.column_int64(st->raw, col);
}

axv_str axv_sqlite_col_text(axv_sqlite_stmt* st, int col) {
    if (!st || !g_sqlite.loaded) return axv_str_empty();
    const unsigned char* txt = g_sqlite.column_text(st->raw, col);
    return txt ? axv_str_from_cstr((const char*)txt) : axv_str_empty();
}

void axv_sqlite_finalize(axv_sqlite_stmt* st) {
    if (!st) return;
    if (g_sqlite.loaded && st->raw) g_sqlite.finalize(st->raw);
    free(st);
}

void* axv_rt_json_parse(axv_str input, axv_str* out_err) { return (void*)axv_json_parse(input, out_err); }
void axv_rt_json_free(void* v) { axv_json_free((axv_json_val*)v); }
int32_t axv_rt_json_type(void* v) { return (int32_t)axv_json_type((const axv_json_val*)v); }
bool axv_rt_json_as_bool(void* v) { return axv_json_as_bool((const axv_json_val*)v); }
double axv_rt_json_as_number(void* v) { return axv_json_as_number((const axv_json_val*)v); }
axv_str axv_rt_json_as_string(void* v) { return axv_json_as_string((const axv_json_val*)v); }
uint64_t axv_rt_json_array_len(void* v) { return (uint64_t)axv_json_array_len((const axv_json_val*)v); }
void* axv_rt_json_array_get(void* v, uint64_t idx) { return (void*)axv_json_array_get((const axv_json_val*)v, (size_t)idx); }
void* axv_rt_json_object_get(void* v, axv_str key) { return (void*)axv_json_object_get((const axv_json_val*)v, key); }
axv_str axv_rt_json_stringify(void* v) { return axv_json_stringify((const axv_json_val*)v); }

void* axv_rt_sqlite_open(axv_str path, axv_str* out_err) { return (void*)axv_sqlite_open(path, out_err); }
void axv_rt_sqlite_close(void* db) { axv_sqlite_close((axv_sqlite_db*)db); }
bool axv_rt_sqlite_exec(void* db, axv_str sql, axv_str* out_err) { return axv_sqlite_exec((axv_sqlite_db*)db, sql, out_err); }
void* axv_rt_sqlite_prepare(void* db, axv_str sql, axv_str* out_err) { return (void*)axv_sqlite_prepare((axv_sqlite_db*)db, sql, out_err); }
bool axv_rt_sqlite_bind_int(void* st, int32_t index, int64_t val) { return axv_sqlite_bind_int((axv_sqlite_stmt*)st, index, val); }
bool axv_rt_sqlite_bind_text(void* st, int32_t index, axv_str val) { return axv_sqlite_bind_text((axv_sqlite_stmt*)st, index, val); }
int32_t axv_rt_sqlite_step(void* st) { return (int32_t)axv_sqlite_step((axv_sqlite_stmt*)st); }
int64_t axv_rt_sqlite_col_int(void* st, int32_t col) { return axv_sqlite_col_int((axv_sqlite_stmt*)st, col); }
axv_str axv_rt_sqlite_col_text(void* st, int32_t col) { return axv_sqlite_col_text((axv_sqlite_stmt*)st, col); }
void axv_rt_sqlite_finalize(void* st) { axv_sqlite_finalize((axv_sqlite_stmt*)st); }
