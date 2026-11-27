# Changelog (`CHANGELOG.md`)

## [0.3.0] - 2026-11-26

### Implementado
- **Fase 0**: Inicialización de `axiovar/`, `LICENSE` (MIT), `CMakeLists.txt` y `Makefile`.
- **Fase 1**: Especificación formal en `docs/` con separación entre reglas originales, formalizaciones mecánicas, bloqueos `OWNER_DECISION_REQUIRED` (`ODR-001`..`ODR-007`) y matriz `docs/TRACEABILITY.md`.
- **Fase 2**: Frontend completo en C++23 (`SourceManager`, `DiagnosticEngine`, `Lexer`, `AST`, `Parser`, `SemanticChecker`, CLI `axv`) y suites base.
- **Fase 3**: IR propia tipada (`IrModule`, `IrBuilder`) y optimizador (`Optimizer`) con constant folding verificado diferencialmente contra la aritmética modular de runtime (`test_arithmetic`).
- **Fase 4**: Backend C23 (`C23Codegen`, compilación vía `gcc -std=c2x`) y runtime propio `libaxiovar_rt.a` (`rt_numeric.c`, `rt_core.c`, `rt_stdlib.c`) con enteros `i4..i1024`/`u4..u1024`, minifloats `f4`/`f8`, `alloc`/`free`, panic de límites con código `101`, UTF-8 e hilos POSIX (`spawn`, `Task<T>`, `Mutex<T>`, `Channel<T>`).
- **Fase 5**: Verificador estático de ownership y borrowing (`OwnershipChecker`, `O001`..`O006`), `defer` en orden LIFO en el lowering de IR y monomorfización de funciones genéricas.
- **Fase 6**: Interoperabilidad C y C++ con emisión de `.a`, `.so`, cabeceras C ABI (`.h`) y wrappers C++23 (`.hpp`), verificada con llamadores reales C23 y C++23.
- **Fase 7**: `ModuleResolver` y 8 módulos de biblioteca estándar en `std/*/*.axv` (`core`, `math`, `collections`, `fs`, `console`, `json`, `sqlite` vía `dlopen("libsqlite3.so.0")`, `time`), manteniendo el rechazo de `std.io` bajo `ODR-003`.
- **Fase 8**: Gestor de paquetes `axpm` (`init`, `add`, `resolve`, `build`, `test`) con manifiesto `axiovar.toml`, lockfile `axiovar.lock` y SemVer local.
- **Fase 9**: Herramientas `axfmt` (preservando las 3 formas de operadores), `axlint` (`L001`/`L002` con soporte de interpolación `{expr}` en `console.*`) y servidor `axiovar-lsp` JSON-RPC 2.0.
- **Fase 10**: Backend textual LLVM IR (`LlvmCodegen`, `axv emit-llvm`) con emisión estructural `.ll` verificada (`IMPLEMENTED`; sin `llc`/`clang` en el contenedor para bajada a objeto nativo desde `.ll`).
- **Fase 11**: Saneamiento ASan (`make test-asan`), actualización documental, matriz de trazabilidad y script reproducible `scripts/check_all.sh`.
