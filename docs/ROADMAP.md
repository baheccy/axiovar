# Hoja de Ruta (`ROADMAP.md`)

- **Fase 0 — Inicialización**: Estructura, licencia MIT, CMake/Makefile, inspección del entorno.
- **Fase 1 — Especificación ejecutable**: Documentación formal en `docs/` y matriz de trazabilidad.
- **Fase 2 — Compilador mínimo**: SourceManager, Diagnostics, Lexer, AST, Parser, Type Checker inicial, driver `axv`.
- **Fase 3 — IR propia**: Bloques básicos, instrucciones tipadas (`INTEGER_ADD_WRAP`, `INTEGER_DIV_DEFINED`, etc.) y pruebas de IR.
- **Fase 4 — Backend C23 y Runtime `axiovar_rt`**: Emisión C23, enteros grandes/minifloats, runtime POSIX, compilación y ejecución de binarios nativos.
- **Fase 5 — Semántica completa**: Monomorfización de genéricos, traits, ownership/borrowing estático, `defer`, `Result`/`Option`.
- **Fase 6 — Interoperabilidad C y C++**: `extern "C"`, generación de `.h`, `.a`, `.so` y wrappers C++.
- **Fase 7 — Biblioteca estándar**: `core`, `math`, `collections`, `fs`, `console`, `json`, `sqlite`, `time`.
- **Fase 8 — Paquetes (`axpm`)**: Manifiestos TOML, lockfile, resolución SemVer.
- **Fase 9 — Herramientas**: `axfmt`, `axlint`, LSP.
- **Fase 10 — Backend LLVM**: Traducción IR -> LLVM IR.
- **Fase 11 — Estabilización**: Conformidad diferencial, benchmarks, auditorías.
