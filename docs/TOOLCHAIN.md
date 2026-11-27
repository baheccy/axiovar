# Toolchain de Axiovar (`TOOLCHAIN.md`)

Todos los binarios se compilan en `axiovar/build/bin/` mediante `make all`.

## 1. Compilador `axv` (`compiler/driver/main.cpp`)

- `axv lex <archivo.axv>`: Tokenización completa con preservación léxica de las 3 formas de operadores (`!`/`NOT`/`not`, `&&`/`AND`/`and`, `||`/`OR`/`or`, `==`/`IS`/`is`, `!=`/`DIFFERENT`/`different`).
- `axv parse <archivo.axv>`: Análisis sintáctico y volcado de AST.
- `axv check <archivo.axv>`: Resolución de módulos, análisis semántico/tipos y verificación estática de ownership/borrowing (`O001`..`O006`).
- `axv ir <archivo.axv>`: Construcción de IR propia tipada + pasadas de optimización (constant folding verificado contra reglas numéricas y DCE).
- `axv emit-c <archivo.axv> [-o archivo.c] [--emit-header] [--emit-cpp-wrapper]`: Emisión de código C23 compatible con `gcc -std=c2x`, con cabecera C ABI (`.h`) y wrapper C++23 (`.hpp`) opcionales.
- `axv emit-llvm <archivo.axv> [-o archivo.ll]`: Emisión de LLVM IR textual (`.ll`) con `target triple = "x86_64-pc-linux-gnu"`.
- `axv build <archivo.axv> [-o salida] [--static-lib] [--shared-lib] [--emit-header] [--emit-cpp-wrapper]`: Compila a ejecutable nativo enlazado con `libaxiovar_rt.a`, biblioteca estática `.a` o biblioteca compartida `.so`.
- `axv run <archivo.axv>`: Compila en un archivo temporal en `/tmp`, ejecuta el binario y devuelve su código de salida (limpiando temporales al terminar).
- `axv --version` / `axv --help`.

## 2. Formateador `axfmt` (`tools/axfmt/main.cpp`)

- Uso: `axfmt [--check | -w | --write] <archivo.axv>`.
- Valida tokenización previa, normaliza indentación (4 espacios) y líneas en blanco preservando exactamente las 3 formas autorizadas de operadores sin reescribirlas ni alterar comentarios o literales.

## 3. Analizador estático `axlint` (`tools/axlint/main.cpp`)

- Uso: `axlint <archivo.axv>`.
- Ejecuta el frontend completo (`check` + `OwnershipChecker`) y reglas de lint (`L001` variable local no utilizada, `L002` variable `mut` nunca reasignada).
- Reconoce interpolaciones `{expr}` dentro de `console.out`/`console.raw`/`console.err` y acepta las 3 formas de operadores sin emitir falsos positivos.

## 4. Gestor de paquetes `axpm` (`tools/axpm/main.cpp`)

- Uso: `axpm <init | add | resolve | build | test> [...]`.
- Ver detalles completos en `docs/PACKAGE_MANAGER.md`.

## 5. Servidor LSP `axiovar-lsp` (`tools/lsp/main.cpp`)

- Protocolo JSON-RPC 2.0 sobre `stdin`/`stdout` con cabeceras `Content-Length`.
- Métodos soportados: `initialize`, `initialized`, `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didClose`, `textDocument/publishDiagnostics`, `shutdown`, `exit`.
