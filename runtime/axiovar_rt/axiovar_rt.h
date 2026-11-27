#ifndef AXIOVAR_RT_H
#define AXIOVAR_RT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * 1. Memoria y Pánico controlado (Código de salida 101)
 * ========================================================================= */
void axv_panic(const char* message);
void* axv_alloc(size_t elem_size, size_t count);
void axv_free(void* ptr);
size_t axv_bounds_check(int64_t index, size_t length);

/* =========================================================================
 * 2. Semántica entera modular y división/módulo definidos (hasta 64 bits)
 * ========================================================================= */
int64_t axv_wrap_signed(uint64_t bits, uint16_t width);
uint64_t axv_wrap_unsigned(uint64_t bits, uint16_t width);

int64_t axv_add_i(int64_t a, int64_t b, uint16_t width);
int64_t axv_sub_i(int64_t a, int64_t b, uint16_t width);
int64_t axv_mul_i(int64_t a, int64_t b, uint16_t width);
int64_t axv_neg_i(int64_t a, uint16_t width);
int64_t axv_div_i(int64_t a, int64_t b, uint16_t width);
int64_t axv_rem_i(int64_t a, int64_t b, uint16_t width);
int64_t axv_shl_i(int64_t a, int64_t b, uint16_t width);
int64_t axv_shr_i(int64_t a, int64_t b, uint16_t width);

uint64_t axv_add_u(uint64_t a, uint64_t b, uint16_t width);
uint64_t axv_sub_u(uint64_t a, uint64_t b, uint16_t width);
uint64_t axv_mul_u(uint64_t a, uint64_t b, uint16_t width);
uint64_t axv_neg_u(uint64_t a, uint16_t width);
uint64_t axv_div_u(uint64_t a, uint64_t b, uint16_t width);
uint64_t axv_rem_u(uint64_t a, uint64_t b, uint16_t width);
uint64_t axv_shl_u(uint64_t a, uint64_t b, uint16_t width);
uint64_t axv_shr_u(uint64_t a, uint64_t b, uint16_t width);

/* =========================================================================
 * 3. Enteros grandes (i128, u128, i256, u256, i512, u512, i1024, u1024)
 * ========================================================================= */
typedef struct {
    uint64_t limbs[16]; /* little-endian, hasta 1024 bits */
} axv_bigint;

axv_bigint axv_big_from_u64(uint64_t v);
axv_bigint axv_big_from_i64(int64_t v, uint16_t width);
axv_bigint axv_big_from_dec(const char* s, uint16_t width, bool is_signed);
axv_bigint axv_big_mask(axv_bigint a, uint16_t width, bool is_signed);

axv_bigint axv_big_add(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_sub(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_mul(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_neg(axv_bigint a, uint16_t width, bool is_signed);
axv_bigint axv_big_div(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_rem(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_and(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_or(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_xor(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
axv_bigint axv_big_not(axv_bigint a, uint16_t width, bool is_signed);
axv_bigint axv_big_shl(axv_bigint a, uint32_t shift, uint16_t width, bool is_signed);
axv_bigint axv_big_shr(axv_bigint a, uint32_t shift, uint16_t width, bool is_signed);
int axv_big_cmp(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed);
int64_t axv_big_to_i64(axv_bigint a);
uint64_t axv_big_to_u64(axv_bigint a);

/* =========================================================================
 * 4. Minifloats (f4 E2M1, f8 E5M2), f16 y conversiones Float->Int
 * ========================================================================= */
typedef uint8_t axv_f4; /* 4 bits bajos: S(1) E(2, bias=1) M(1) */
typedef uint8_t axv_f8; /* S(1) E(5, bias=15) M(2) */
typedef uint16_t axv_f16;

float axv_f4_to_f32(axv_f4 v);
axv_f4 axv_f32_to_f4(float f);
axv_f4 axv_f4_add(axv_f4 a, axv_f4 b);
axv_f4 axv_f4_sub(axv_f4 a, axv_f4 b);
axv_f4 axv_f4_mul(axv_f4 a, axv_f4 b);
axv_f4 axv_f4_div(axv_f4 a, axv_f4 b);

float axv_f8_to_f32(axv_f8 v);
axv_f8 axv_f32_to_f8(float f);
axv_f8 axv_f8_add(axv_f8 a, axv_f8 b);
axv_f8 axv_f8_sub(axv_f8 a, axv_f8 b);
axv_f8 axv_f8_mul(axv_f8 a, axv_f8 b);
axv_f8 axv_f8_div(axv_f8 a, axv_f8 b);

int64_t axv_f64_to_i_sat(double v, uint16_t width);
uint64_t axv_f64_to_u_sat(double v, uint16_t width);

/* =========================================================================
 * 5. Operaciones seguras (safe.*)
 * ========================================================================= */
typedef struct {
    bool is_ok;
    int64_t value;
    const char* err_msg;
} axv_safe_i64_result;

typedef struct {
    bool is_ok;
    uint64_t value;
    const char* err_msg;
} axv_safe_u64_result;

axv_safe_i64_result axv_safe_add_i(int64_t a, int64_t b, uint16_t width);
axv_safe_i64_result axv_safe_sub_i(int64_t a, int64_t b, uint16_t width);
axv_safe_i64_result axv_safe_mul_i(int64_t a, int64_t b, uint16_t width);
axv_safe_i64_result axv_safe_div_i(int64_t a, int64_t b, uint16_t width);
axv_safe_i64_result axv_safe_rem_i(int64_t a, int64_t b, uint16_t width);
axv_safe_i64_result axv_safe_cast_i(int64_t v, uint16_t target_width);

axv_safe_u64_result axv_safe_add_u(uint64_t a, uint64_t b, uint16_t width);
axv_safe_u64_result axv_safe_sub_u(uint64_t a, uint64_t b, uint16_t width);
axv_safe_u64_result axv_safe_mul_u(uint64_t a, uint64_t b, uint16_t width);
axv_safe_u64_result axv_safe_div_u(uint64_t a, uint64_t b, uint16_t width);
axv_safe_u64_result axv_safe_rem_u(uint64_t a, uint64_t b, uint16_t width);
axv_safe_u64_result axv_safe_cast_u(uint64_t v, uint16_t target_width);

/* =========================================================================
 * 6. Cadenas UTF-8 (str) y Formato
 * ========================================================================= */
typedef struct {
    const char* data;
    size_t byte_len;
    bool owned;
} axv_str;

axv_str axv_str_from_cstr(const char* s);
axv_str axv_str_empty(void);
void axv_str_free(axv_str s);
size_t axv_str_byte_len(axv_str s);
size_t axv_str_char_len(axv_str s);
uint32_t axv_str_char_at(axv_str s, size_t char_index);
axv_str axv_str_concat(axv_str a, axv_str b);
bool axv_str_eq(axv_str a, axv_str b);
int32_t axv_str_cmp(axv_str a, axv_str b);
int64_t axv_str_find(axv_str haystack, axv_str needle);
axv_str axv_str_replace(axv_str s, axv_str from, axv_str to);
axv_str axv_str_substr(axv_str s, size_t start, size_t len);
void axv_rt_panic(axv_str message);

axv_str axv_fmt_i64(int64_t v);
axv_str axv_fmt_u64(uint64_t v);
axv_str axv_fmt_f64(double v);
axv_str axv_fmt_bool(bool v);
axv_str axv_fmt_char(uint32_t cp);
axv_str axv_fmt_bigint(axv_bigint v, uint16_t width, bool is_signed);

/* =========================================================================
 * 7. Vectores dinámicos (Vec<T>)
 * ========================================================================= */
typedef struct {
    uint8_t* data;
    size_t len;
    size_t cap;
    size_t elem_size;
} axv_vec;

axv_vec axv_vec_new(size_t elem_size);
void axv_vec_free(axv_vec* v);
void axv_vec_push(axv_vec* v, const void* elem);
void axv_vec_pop(axv_vec* v, void* out_elem);
void* axv_vec_get_ptr(axv_vec* v, int64_t index);
size_t axv_vec_len(const axv_vec* v);
axv_vec axv_str_split(axv_str s, axv_str sep);
axv_str axv_str_join(const axv_vec* parts, axv_str sep);

/* =========================================================================
 * 8. Consola
 * ========================================================================= */
void axv_console_out(axv_str s);
void axv_console_raw(axv_str s);
void axv_console_err(axv_str s);
axv_str axv_console_input(void);
uint32_t axv_console_readkey(void);

/* =========================================================================
 * 9. Concurrencia POSIX (Task<T>, Mutex<T>, Channel<T>)
 * ========================================================================= */
typedef void* (*axv_task_fn)(void* arg);
typedef struct axv_task axv_task;
typedef struct axv_mutex axv_mutex;
typedef struct axv_channel axv_channel;

axv_task* axv_task_spawn(axv_task_fn fn, void* arg);
void* axv_task_join(axv_task* task);

axv_mutex* axv_mutex_new(size_t value_size, const void* initial_value);
void axv_mutex_lock(axv_mutex* m);
void axv_mutex_unlock(axv_mutex* m);
void* axv_mutex_data(axv_mutex* m);
void axv_mutex_free(axv_mutex* m);

axv_channel* axv_channel_new(size_t elem_size);
void axv_channel_send(axv_channel* ch, const void* elem);
void axv_channel_recv(axv_channel* ch, void* out_elem);
void axv_channel_free(axv_channel* ch);

/* =========================================================================
 * 10. Biblioteca estándar C23 (fs, time, json, sqlite)
 * ========================================================================= */
bool axv_fs_exists(axv_str path);
bool axv_fs_write_file(axv_str path, axv_str content);
bool axv_fs_read_file(axv_str path, axv_str* out_content);
bool axv_fs_remove(axv_str path);
bool axv_fs_mkdir(axv_str path);
int64_t axv_fs_size(axv_str path);
axv_str axv_fs_path_join(axv_str a, axv_str b);

int64_t axv_time_now_ms(void);
int64_t axv_time_now_ns(void);
void axv_time_sleep_ms(int64_t ms);
axv_str axv_time_format_utc(int64_t epoch_ms);

typedef enum {
    AXV_JSON_NULL = 0,
    AXV_JSON_BOOL,
    AXV_JSON_NUMBER,
    AXV_JSON_STRING,
    AXV_JSON_ARRAY,
    AXV_JSON_OBJECT
} axv_json_kind;

typedef struct axv_json_val axv_json_val;
axv_json_val* axv_json_parse(axv_str input, axv_str* out_err);
void axv_json_free(axv_json_val* v);
axv_json_kind axv_json_type(const axv_json_val* v);
bool axv_json_as_bool(const axv_json_val* v);
double axv_json_as_number(const axv_json_val* v);
axv_str axv_json_as_string(const axv_json_val* v);
size_t axv_json_array_len(const axv_json_val* v);
const axv_json_val* axv_json_array_get(const axv_json_val* v, size_t idx);
const axv_json_val* axv_json_object_get(const axv_json_val* v, axv_str key);
axv_str axv_json_stringify(const axv_json_val* v);

typedef struct axv_sqlite_db axv_sqlite_db;
typedef struct axv_sqlite_stmt axv_sqlite_stmt;

axv_sqlite_db* axv_sqlite_open(axv_str path, axv_str* out_err);
void axv_sqlite_close(axv_sqlite_db* db);
bool axv_sqlite_exec(axv_sqlite_db* db, axv_str sql, axv_str* out_err);
axv_sqlite_stmt* axv_sqlite_prepare(axv_sqlite_db* db, axv_str sql, axv_str* out_err);
bool axv_sqlite_bind_int(axv_sqlite_stmt* st, int index, int64_t val);
bool axv_sqlite_bind_text(axv_sqlite_stmt* st, int index, axv_str val);
int axv_sqlite_step(axv_sqlite_stmt* st); /* 1 = row, 0 = done, -1 = err */
int64_t axv_sqlite_col_int(axv_sqlite_stmt* st, int col);
axv_str axv_sqlite_col_text(axv_sqlite_stmt* st, int col);
void axv_sqlite_finalize(axv_sqlite_stmt* st);

/* Wrappers portables basados en ptr<void> para bindings std/ */
void* axv_rt_json_parse(axv_str input, axv_str* out_err);
void axv_rt_json_free(void* v);
int32_t axv_rt_json_type(void* v);
bool axv_rt_json_as_bool(void* v);
double axv_rt_json_as_number(void* v);
axv_str axv_rt_json_as_string(void* v);
uint64_t axv_rt_json_array_len(void* v);
void* axv_rt_json_array_get(void* v, uint64_t idx);
void* axv_rt_json_object_get(void* v, axv_str key);
axv_str axv_rt_json_stringify(void* v);

void* axv_rt_sqlite_open(axv_str path, axv_str* out_err);
void axv_rt_sqlite_close(void* db);
bool axv_rt_sqlite_exec(void* db, axv_str sql, axv_str* out_err);
void* axv_rt_sqlite_prepare(void* db, axv_str sql, axv_str* out_err);
bool axv_rt_sqlite_bind_int(void* st, int32_t index, int64_t val);
bool axv_rt_sqlite_bind_text(void* st, int32_t index, axv_str val);
int32_t axv_rt_sqlite_step(void* st);
int64_t axv_rt_sqlite_col_int(void* st, int32_t col);
axv_str axv_rt_sqlite_col_text(void* st, int32_t col);
void axv_rt_sqlite_finalize(void* st);

#ifdef __cplusplus
}
#endif

#endif
