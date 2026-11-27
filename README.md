# Axiovar

Lenguaje de programación Axiovar: especificación formal, compilador en C++23, backend nativo en C23, runtime propio (`axiovar_rt`), biblioteca estándar, emisor LLVM IR textual y herramientas del ecosistema.

## Características implementadas y verificadas

- **Tipado estricto e inferencia local (`:=`)**, inmutabilidad por defecto (`mut` explícito).
- **Tipos numéricos de ancho definido**: `i4`..`i1024`, `u4`..`u1024`, `usize`, `isize`, `f4` (E2M1), `f8` (E5M2), `f16`..`f1024`.
- **Semántica aritmética determinista**: wrap-around modular, `x / 0 == 0`, `x % 0 == x`, `MIN / -1 == MIN`, `safe.{add,sub,mul,div,rem,cast}` -> `Result<T, E>`, conversión float->int saturada con `NaN -> 0`.
- **Tres formas equivalentes de operadores**: simbólica (`!`, `&&`, `||`, `==`, `!=`), mayúsculas (`NOT`, `AND`, `OR`, `IS`, `DIFFERENT`) y minúsculas (`not`, `and`, `or`, `is`, `different`), aceptadas por el compilador/linter y preservadas sin normalización por `axfmt`.
- **Interpolación exclusiva en consola**: `{expr}` y escapes `{{`/`}}` solo en `console.out`, `console.raw`, `console.err`.
- **Memoria híbrida**: análisis estático de ownership y borrowing (`&T`, `&mut T`, `O001`..`O006`), `alloc<T>(n)`, `free`, aborto de límites con código `101`, y `defer` en orden LIFO.
- **Errores sin excepciones y genéricos**: `Result<T, E>`, `Option<T>`, `ok(...)`, `err(...)`, operador `?` y monomorfización por tipo.
- **Concurrencia real**: `spawn`, `Task<T>`, `Mutex<T>`, `Channel<T>` respaldados por POSIX pthreads en `axiovar_rt`.
- **Biblioteca estándar (8 módulos)**: `std.core`, `std.math`, `std.collections`, `std.fs`, `std.console`, `std.json`, `std.sqlite` (vía `libsqlite3.so.0` con `dlopen`), `std.time`. (`std.io` bloqueado por `ODR-003`).
- **Ecosistema CLI**: `axv`, `axfmt`, `axlint`, `axpm`, `axiovar-lsp`.

## Estado actual del proyecto

Consulta `docs/TRACEABILITY.md` y `docs/ROADMAP.md` para la matriz detallada de trazabilidad:

- **Fases 0–9 y 11**: Completadas y verificadas en compilación y ejecución real (`axiovar/scripts/check_all.sh`).
- **Fase 10 (LLVM IR)**: Emisor textual `.ll` (`axv emit-llvm`) implementado y probado estructuralmente (`IMPLEMENTED`). `llc`/`clang` no están instalados en este contenedor para compilar `.ll` a binario nativo directo.
- **Bloqueos de especificación**: `ODR-001`..`ODR-007` permanecen marcados como `OWNER_DECISION_REQUIRED`.

## Compilación y pruebas (Linux / GCC 12+)

En este entorno Linux (`g++` 12.2.0 `-std=c++23`, `gcc` 12.2.0 `-std=c2x`, GNU `make` 4.3):

```bash
cd axiovar
make all
make test
make test-asan
# O ejecución limpia completa:
./scripts/check_all.sh
```

Nota sobre CMake: `CMakeLists.txt` está mantenido, pero `cmake` y `ninja` no se encuentran instalados en este contenedor.

## Uso del toolchain

```bash
# Compilar y ejecutar un programa Axiovar
./build/bin/axv run examples/hello.axv
./build/bin/axv build examples/operators.axv -o /tmp/operators && /tmp/operators

# Inspeccionar etapas del compilador y backends
./build/bin/axv check examples/structs_enums_generics.axv
./build/bin/axv ir examples/operators.axv
./build/bin/axv emit-c examples/hello.axv -o /tmp/hello.c
./build/bin/axv emit-llvm examples/hello.axv -o /tmp/hello.ll

# Interoperabilidad C / C++
./build/bin/axv build mi_lib.axv --static-lib --emit-header --emit-cpp-wrapper -o /tmp/libmi.a

# Formateo, linting, paquetes y LSP
./build/bin/axfmt --check examples/operators.axv
./build/bin/axlint examples/operators.axv
./build/bin/axpm --help
./build/bin/axiovar-lsp
```

## Licencia

MIT (`LICENSE`).
