# Biblioteca Estándar de Axiovar (`STDLIB.md`)

Módulos oficiales implementados bajo `std/` y verificados con `axv check std/*/*.axv` y `tests/stdlib/test_stdlib.cpp`:

1. `std.core` (`std/core/core.axv`): pánico controlado (`panic`), utilidades UTF-8 (`str_byte_len`, `str_char_len`, `str_char_at`, `str_concat`, `str_eq`, `str_cmp`, `str_find`, `str_replace`, `str_substr`).
2. `std.math` (`std/math/math.axv`): constantes (`PI`, `TAU`, `E`), aritmética (`abs_*`, `min_*`, `max_*`, `clamp_*`) y funciones matemáticas (`sqrt_f64`, `pow_f64`, `sin_f64`, `cos_f64`, `floor_f64`, `ceil_f64`, `round_f64`) sobre `<math.h>` / `-lm`.
3. `std.collections` (`std/collections/collections.axv`): `split`, utilidades sobre `&Vec<i32>` (`sum_i32`, `contains_i32`, `index_of_i32`) y soporte de runtime para `Vec<T>`.
4. `std.fs` (`std/fs/fs.axv`): `exists`, `read_file` -> `Result<str, str>`, `write_file` -> `Result<bool, str>`, `remove`, `mkdir`, `size`, `path_join`.
5. `std.console` (`std/console/console.axv`): `println`, `print`, `eprintln`, `read_line`, `read_key` (complementando los intrínsecos `console.out`, `console.raw`, `console.err`, `console.input`, `console.readkey`).
6. `std.json` (`std/json/json.axv`): parser y serializador JSON propio en `rt_stdlib.c` con errores explícitos vía `Result<ptr<void>, str>`, `release`, `kind`, `as_bool`, `as_number`, `as_string`, `array_len`, `array_get`, `object_get`, `stringify`.
7. `std.sqlite` (`std/sqlite/sqlite.axv`): `open`, `close`, `exec`, `prepare`, `bind_int`, `bind_text`, `step`, `col_int`, `col_text`, `finalize`. Carga dinámicamente `libsqlite3.so.0` mediante `dlopen` debido a la ausencia de `/usr/include/sqlite3.h` en el entorno.
8. `std.time` (`std/time/time.axv`): `now_ms`, `now_ns`, `sleep_ms`, `format_utc`, `elapsed_ms`.

Nota de conformidad (`ODR-003`): `import std.io` es rechazado explícitamente con diagnóstico `M003` hasta recibir decisión del propietario.
