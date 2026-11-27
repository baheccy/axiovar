# Plan y Suite de Pruebas (`TESTING.md`)

## Suites automatizadas implementadas

1. `tests/lexer/test_lexer.cpp` (`test_lexer`): tokens, las 3 formas de operadores (`!`/`NOT`/`not`, `&&`/`AND`/`and`, `||`/`OR`/`or`, `==`/`IS`/`is`, `!=`/`DIFFERENT`/`different`), literales numéricos/carácter/cadena, rangos `0..10`, escapes, comentarios de línea/bloque y terminación por salto de línea/`;`.
2. `tests/parser/test_parser.cpp` (`test_parser`): funciones con parámetros por defecto, `struct` vs bloque, `enum`, `trait`, `impl`, genéricos, precedencia de 13 niveles, control de flujo (`if`/`elif`/`else`, `while`, `for..in`, `loop`, `switch`), `alloc`/`defer`, `Result`/`?`, `spawn`/`Task`.
3. `tests/semantics/test_semantics.cpp` (`test_semantics`): inferencia `:=`, inmutabilidad por defecto, prohibición de `unsigned` en flotantes, prohibición de mezcla `signed`/`unsigned`, prohibición de conversión `bool` incluso con `as`, interpolación exclusiva `{expr}` en `console.out`/`raw`/`err` (con rechazo `S012` fuera de consola), validación de `safe.*` y alias de módulos.
4. `tests/arithmetic/test_arithmetic.cpp` (`test_arithmetic`): evaluación diferencial entre `IrBuilder` + `Optimizer` (constant folding) y `axiovar_rt` (`rt_numeric.c`) para wrap-around `i4..i1024`/`u4..u1024`, `x / 0 == 0`, `x % 0 == x`, `MIN / -1 == MIN`, `safe.*`, minifloats `f4` (E2M1) / `f8` (E5M2) y conversión saturada float->int con `NaN -> 0`.
5. `tests/ownership/test_ownership.cpp` (`test_ownership`): verificación de errores `O001`..`O006` (uso tras move, préstamo mutable mientras hay préstamo activo, préstamo sobre variable movida, mutación directa bajo préstamo inmutable y copia válida de primitivos).
6. `tests/runtime/test_runtime.cpp` (`test_runtime` y `test_runtime_asan`): `alloc<T>(n)`/`free`, aborto con mensaje en `stderr` y código `101` al acceder fuera de límites (verificado con `fork`/`waitpid`), strings UTF-8, `Vec`, `Map`, `spawn`/`Task<T>`, `Mutex<T>`, `Channel<T>` sobre POSIX pthreads.
7. `tests/stdlib/test_stdlib.cpp` (`test_stdlib`): ejecución nativa de programas que importan `std.core`, `std.math`, `std.collections`, `std.fs`, `std.console`, `std.json`, `std.sqlite` (vía `libsqlite3.so.0` con `dlopen`) y `std.time`, además del rechazo de `import std.io` (`M003` / `ODR-003`).
8. `tests/integration/test_integration.cpp` (`test_integration`): compilación y ejecución de programas completos vía `axv build` (`examples/hello.axv`, `examples/operators.axv`, `examples/structs_enums_generics.axv`, `examples/errors_memory_concurrency.axv`), interoperabilidad FFI real desde llamadores C23 y C++23 enlazando `.a` y `.so` con `--emit-header`/`--emit-cpp-wrapper`, verificación de emisión LLVM IR (`axv emit-llvm`), pruebas end-to-end de `axpm`, `axfmt`, `axlint` y protocolo JSON-RPC de `axiovar-lsp`.
9. Verificación de módulos y ejemplos: `axv check` sobre todos los `std/*/*.axv` y `examples/*.axv`.

## Ejecución

```bash
cd axiovar
make all
make test
make test-asan
# O todo en una pasada limpia:
./scripts/check_all.sh
```
