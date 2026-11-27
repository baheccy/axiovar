# Runtime de Axiovar (`RUNTIME.md`)

El runtime `axiovar_rt` (licencia MIT, compilado con `gcc -std=c2x -Wall -Wextra -Wpedantic -Werror` en `build/libaxiovar_rt.a`) se encuentra implementado en `runtime/axiovar_rt/` (`axiovar_rt.h`, `rt_numeric.c`, `rt_core.c`, `rt_stdlib.c`).

## Módulos y responsabilidades implementadas

1. **Enteros de ancho fijo y grandes (`rt_numeric.c`)**:
   - Operaciones signed/unsigned de 4 a 64 bits con wrap-around modular (`axv_add_*`, `axv_sub_*`, `axv_mul_*`, `axv_neg_*`, `axv_div_*`, `axv_rem_*`, `axv_shl_*`, `axv_shr_*`) evitando UB de C.
   - Enteros `i128`..`i1024` y `u128`..`u1024` mediante `axv_bigint` de 16 limbs de 64 bits (aritmética modular completa, división binaria, bitops y conversión decimal).
   - División definida: `x / 0 = 0`, `x % 0 = x`, `MIN / -1 = MIN`.
   - Operaciones `safe.*` (`axv_safe_*_i` y `axv_safe_*_u`).
2. **Minifloats y saturación (`rt_numeric.c`)**:
   - `axv_f4` (E2M1) y `axv_f8` (E5M2) promovidos a `float` (`f32`) con redondeo ties-to-even.
   - `axv_f64_to_i_sat` y `axv_f64_to_u_sat`: saturación al rango destino y `NaN -> 0`.
3. **Memoria, límites y pánico (`rt_core.c`)**:
   - `axv_alloc` inicializado a cero, `axv_free`, `axv_bounds_check` y `axv_panic` / `axv_rt_panic` con salida a `stderr` y código de salida `101`.
4. **Strings UTF-8 y `Vec<T>` (`rt_core.c`)**:
   - `axv_str` con `byte_len`, `char_len` (codepoints), `char_at`, `concat`, `eq`, `cmp`, `find`, `replace`, `substr`, `split`, `join` y formateadores.
   - `axv_vec` con crecimiento geométrico y comprobación de límites (`101`).
5. **Consola y Concurrencia POSIX (`rt_core.c`)**:
   - `axv_console_out`, `raw`, `err`, `input`, `readkey` (`termios`).
   - `axv_task_spawn` / `join`, `axv_mutex_*`, `axv_channel_*` sobre `pthreads`.
6. **Adaptadores de sistema (`rt_stdlib.c`)**:
   - `fs`, `time`, parser/serializador JSON completo y cliente dinámico `libsqlite3.so.0` (`dlopen`).
