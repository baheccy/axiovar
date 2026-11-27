# Arquitectura del Compilador y Ecosistema Axiovar

## 1. Visión general

Axiovar está implementado como una cadena de herramientas nativa escrita en **C++23**, con backend principal **C23** (C2x en GCC 12) apoyado en el runtime `axiovar_rt` para Linux `x86_64`, y un segundo emisor textual **LLVM IR** (`.ll`) construido sobre la misma Representación Intermedia (IR) independiente.

## 2. Pipeline de compilación

1. **Source Manager (`compiler/source/`)**: Carga archivos `.axv`, asigna identificadores de archivo y resuelve ubicaciones `(línea, columna, offset)`.
2. **Lexer (`compiler/lexer/`)**: Tokeniza `.axv` preservando las tres formas de operadores (`!`/`NOT`/`not`, `&&`/`AND`/`and`, `||`/`OR`/`or`, `==`/`IS`/`is`, `!=`/`DIFFERENT`/`different`), comentarios y reglas de terminación/continuación de línea.
3. **Parser (`compiler/parser/`)**: Descenso recursivo + Pratt parsing para la precedencia de 13 niveles. Construye un AST tipado sintácticamente.
4. **Module Resolver (`compiler/modules/`)**: Resuelve `import std.*` (rechazando `std.io` bajo `M003` / `ODR-003`), módulos locales relativos `.axv` con detección de ciclos (`M002`) y dependencias locales definidas en `axiovar.toml`, aplicando mangling `__axvmod_<ruta>__<simbolo>` (preservando nombres `extern "C"`).
5. **Semantic & Type Checker (`compiler/semantic/`, `compiler/types/`)**: Resolución de símbolos, alias de módulos, visibilidad (`pub`), mutabilidad por defecto inmutable, inferencia local (`:=`), reglas de conversión, `safe.*` y verificación de interpolación exclusiva de consola.
6. **Ownership Checker (`compiler/ownership/`)**: Verificación estática de doble liberación (`O001`), uso tras liberación (`O002`), exclusividad de préstamos `&mut T` / `&T` (`O003`), referencias colgantes (`O005`) y conflicto entre `free` explícito y `defer free` (`O006`).
7. **IR propia (`compiler/ir/`)**: Representación en bloques básicos con instrucciones tipadas de semántica explícita (`INTEGER_ADD_WRAP`, `INTEGER_DIV_DEFINED`, `INTEGER_REM_DEFINED`, `FLOAT_TO_INT_SAT`, `SAFE_*`, `BORROW_*`, `SPAWN_TASK`, etc.) y monomorfización de funciones genéricas.
8. **Optimizador (`compiler/optimizer/`)**: Plegado de constantes que preserva estrictamente el wrap-around modular de `N` bits y las reglas definidas de división/módulo (`x / 0 = 0`, `x % 0 = x`, `MIN / -1 = MIN`).
9. **Backends (`backends/c23/`, `backends/llvm/`)**:
   - `c23`: Generación de `.c`, `.h` (C ABI) y wrappers `.hpp` (C++23), compilados con `gcc -std=c2x`.
   - `llvm`: Emisor textual `.ll` para `target triple = "x86_64-pc-linux-gnu"`.
10. **Runtime (`runtime/axiovar_rt/`)**: Enteros grandes hasta 1024 bits, `i4`/`u4`, minifloats `f4`/`f8`, operaciones `safe.*`, strings UTF-8, `Vec<T>`, `alloc`/`free`/pánico `101`, consola, POSIX `pthreads` (`Task`, `Mutex`, `Channel`) y adaptadores `fs`/`time`/`json`/`sqlite`.
11. **Ecosistema (`compiler/driver/`, `tools/`)**: `axv`, `axfmt`, `axlint`, `axpm` y `axiovar-lsp`.

## 3. Entorno verificado actual

- SO: Linux `x86_64`
- Compilador C++23: `g++ 12.2.0` (`-std=c++23`)
- Compilador C23: `gcc 12.2.0` (`-std=c2x`; GCC 12 carece de `_BitInt`, por lo que `axiovar_rt` provee aritmética portátil de ancho fijo y 128..1024 bits)
- Build: `GNU Make 4.3` (`Makefile` verificado); `CMakeLists.txt` incluido pero `cmake` y `ninja` no están instalados en el contenedor.
- Concurrencia: `/usr/include/pthread.h` disponible y probado.
- SQLite: `/usr/include/sqlite3.h` no está instalado; `axiovar_rt` carga `libsqlite3.so.0` dinámicamente mediante `dlopen`.
- LLVM: `llc` y `clang` no están instalados en el contenedor; la emisión textual LLVM IR (`.ll`) se valida mediante `axv emit-llvm` y pruebas de integración.
