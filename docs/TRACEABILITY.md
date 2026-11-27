# Matriz de Trazabilidad Permanente de Axiovar (`docs/TRACEABILITY.md`)

Estados permitidos: `SPECIFIED`, `DESIGNED`, `IMPLEMENTED`, `TESTED`, `INTEGRATED`, `STABLE`, `BLOCKED`.

| ID | Característica | Especificación | Archivo | Prueba | Estado | Observaciones |
|---|---|---|---|---|---|---|
| AXV-001 | Estructura de proyecto y licencia MIT | Sec. 12, 20 | `LICENSE`, `CMakeLists.txt`, `Makefile` | `make test` | INTEGRATED | GCC 12.2.0 (`-std=c++23`, `-std=c2x`), Make 4.3 (`cmake`/`ninja` no instalados en contenedor) |
| AXV-002 | Source Manager y ubicaciones | Sec. 12.1 | `compiler/source/source_manager.{hpp,cpp}` | `test_lexer`, `axv` | TESTED | Probado en compilación y ejecución real |
| AXV-003 | Motor de diagnósticos con contexto | Sec. 10, 12.1 | `compiler/diagnostics/diagnostic.{hpp,cpp}` | `test_lexer`, `test_parser`, `test_semantics` | TESTED | Formato archivo:línea:col + caret |
| AXV-004 | Lexer completo y 3 formas de operadores | Sec. 4.2, 4.5, 4.8, 4.10, 12.2 | `compiler/lexer/{token.hpp,lexer.hpp,lexer.cpp}` | `tests/lexer/test_lexer.cpp` | TESTED | `!`/`NOT`/`not`, `&&`/`AND`/`and`, `\|\|`/`OR`/`or`, `==`/`IS`/`is`, `!=`/`DIFFERENT`/`different` |
| AXV-005 | Terminación por salto de línea y `;` | Sec. 4.3 | `compiler/lexer/lexer.cpp` | `tests/lexer/test_lexer.cpp` | TESTED | Continuación en operadores, `,`, `=`, `=>`, `(`, `[`, `{` |
| AXV-006 | AST tipado sintácticamente | Sec. 5, 12.4 | `compiler/ast/{ast.hpp,ast_printer.hpp,ast_printer.cpp}` | `tests/parser/test_parser.cpp` | TESTED | Separado de la IR |
| AXV-007 | Parser gramática v0.3 y precedencia 13 niveles | Sec. 4.10–4.20, 5, 12.3 | `compiler/parser/parser.{hpp,cpp}` | `tests/parser/test_parser.cpp` | TESTED | Pratt parser + descenso recursivo |
| AXV-008 | Type Checker completo y reglas de conversión | Sec. 4.4–4.9, 4.17, 7 | `compiler/types/type.hpp`, `compiler/semantic/semantic.{hpp,cpp}` | `tests/semantics/test_semantics.cpp`, `test_integration` | INTEGRATED | Inmutabilidad, `unsigned f32` prohibido, sin mezcla signed/unsigned, `bool` no convertible, `safe.*`, alias de módulos |
| AXV-009 | Interpolación exclusiva de consola | Sec. 4.18 | `compiler/semantic/semantic.cpp`, `compiler/ir/ir_builder.cpp` | `tests/semantics/test_semantics.cpp`, `test_stdlib` | INTEGRATED | Solo `console.out`, `console.raw`, `console.err` (con `{{`/`}}`) |
| AXV-010 | Driver CLI `axv` (`lex`, `parse`, `check`, `ir`, `emit-c`, `emit-llvm`, `build`, `run`) | Sec. 18 | `compiler/driver/main.cpp` | `tests/integration/test_integration.cpp` | INTEGRATED | Flags `--static-lib`, `--shared-lib`, `--emit-header`, `--emit-cpp-wrapper` |
| AXV-011 | IR propia tipada e independiente + optimizador | Sec. 12.6, Fase 3 | `compiler/ir/{ir.hpp,ir.cpp,ir_builder.hpp,ir_builder.cpp}`, `compiler/optimizer/optimizer.{hpp,cpp}` | `tests/arithmetic/test_arithmetic.cpp` | TESTED | Constant folding verificada diferencialmente contra runtime (`wrap`, `div/0`, `MIN/-1`) |
| AXV-012 | Backend C23 | Sec. 13, Fase 4 | `backends/c23/c23_codegen.{hpp,cpp}` | `tests/integration/test_integration.cpp` | INTEGRATED | Compila con `gcc -std=c2x`; GCC 12 carece de `_BitInt` |
| AXV-013 | Runtime `axiovar_rt` (wrap-around, div/0, `i128..i1024`, minifloats, strings, pthreads, `101`) | Sec. 6, 9, 11, 13.1 | `runtime/axiovar_rt/{axiovar_rt.h,rt_numeric.c,rt_core.c,rt_stdlib.c}` | `tests/arithmetic/`, `tests/runtime/`, `make test-asan` | TESTED | Verificado con ASan (`ASAN_OPTIONS=detect_leaks=0`) y pruebas POSIX pthreads |
| AXV-014 | Ownership, borrowing estático, `defer` LIFO y monomorfización | Sec. 4.16, 8, Fase 5 | `compiler/ownership/ownership_checker.{hpp,cpp}`, `compiler/ir/ir_builder.cpp` | `tests/ownership/test_ownership.cpp`, `tests/integration/` | TESTED | Detecta `O001`..`O006`; monomorfización por tipo verificada en `test_integration` |
| AXV-015 | Interoperabilidad C y C++ | Sec. 15, Fase 6 | `backends/c23/`, `compiler/driver/main.cpp` | `tests/integration/test_integration.cpp` | INTEGRATED | Llamadores reales C23 y C++23 enlazados con `.a` y `.so` + `.h`/`.hpp` |
| AXV-016 | Biblioteca estándar (`core`, `math`, `collections`, `fs`, `console`, `json`, `sqlite`, `time`) | Sec. 16, Fase 7 | `std/*/*.axv`, `compiler/modules/module_resolver.{hpp,cpp}`, `runtime/axiovar_rt/rt_stdlib.c` | `tests/stdlib/test_stdlib.cpp`, `axv check std/*/*.axv` | INTEGRATED | SQLite mediante `dlopen("libsqlite3.so.0")` al faltar `sqlite3.h`; `std.io` rechazado (`M003` / ODR-003) |
| AXV-017 | Gestor de paquetes `axpm` | Sec. 17, Fase 8 | `compiler/packages/manifest.{hpp,cpp}`, `tools/axpm/main.cpp` | `tests/integration/test_integration.cpp` | INTEGRATED | Manifiestos `axiovar.toml`, lockfile `axiovar.lock` (FNV-1a), SemVer local (`^`, `~`, `>=`, `<=`, `=`, `*`) |
| AXV-018 | Herramientas `axfmt`, `axlint`, `axiovar-lsp` | Sec. 18, Fase 9 | `tools/{axfmt,axlint,lsp}/main.cpp` | `tests/integration/test_integration.cpp` | INTEGRATED | `axfmt` preserva las 3 formas de operador; LSP JSON-RPC sobre stdio verificado |
| AXV-019 | Backend LLVM IR textual (`.ll`) | Sec. 14, Fase 10 | `backends/llvm/llvm_codegen.{hpp,cpp}` | `tests/integration/test_integration.cpp` | IMPLEMENTED | Emite `.ll` con `target triple = "x86_64-pc-linux-gnu"`; `llc`/`clang` no disponibles en contenedor para compilación nativa directa desde `.ll` |
| ODR-001 | `for` estilo C y `++` vs EBNF `for..in` | Sec. 4.12 vs Sec. 5 | `docs/GRAMMAR.md` | — | BLOCKED | `OWNER_DECISION_REQUIRED` |
| ODR-002 | `impl` genérico `impl<T> Trait for Type<T>` | Sec. 5 | `docs/GRAMMAR.md` | — | BLOCKED | `OWNER_DECISION_REQUIRED` |
| ODR-003 | `import std.io` vs 8 módulos `std` | Sec. 4.20 vs Sec. 2/16 | `docs/GRAMMAR.md` | `tests/stdlib/test_stdlib.cpp` | BLOCKED | `OWNER_DECISION_REQUIRED` |
| ODR-004 | Sintaxis formal de `dyn` en tipos | Sec. 4.16 vs Sec. 5 | `docs/GRAMMAR.md` | — | BLOCKED | `OWNER_DECISION_REQUIRED` |
| ODR-005 | Sintaxis de sufijos de literales numéricos | Sec. 4.5 | `docs/GRAMMAR.md` | — | BLOCKED | `OWNER_DECISION_REQUIRED` |
| ODR-006 | Patrón `..=` en `switch` | Sec. 4.12 vs Sec. 5 | `docs/GRAMMAR.md` | — | BLOCKED | `OWNER_DECISION_REQUIRED` |
| ODR-007 | Structs vacíos y coma final en `struct` | Sec. 5 | `docs/GRAMMAR.md` | — | BLOCKED | `OWNER_DECISION_REQUIRED` |
