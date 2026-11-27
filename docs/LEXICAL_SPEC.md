# Especificación Léxica de Axiovar (`LEXICAL_SPEC.md`)

## 1. Codificación y archivos

- Los archivos fuente utilizan extensión `.axv` y codificación UTF-8.
- Un archivo constituye un módulo.

## 2. Comentarios y espacios en blanco

- Espacios horizontales: `' '`, `'\t'`, `'\r'`. Se ignoran fuera de literales.
- Comentario de línea: `//` hasta el fin de línea (`\n` o EOF).
- Comentario de bloque: `/* ... */`. Un comentario sin cierre produce error léxico con su posición de apertura.

## 3. Terminadores (`TERM`) y continuación de líneas (Sección 4.3)

1. Una sentencia termina con salto de línea (`NEWLINE`) o con `;`.
2. El salto de línea **no** emite `TERM` (se ignora como continuación) si:
   - El paréntesis `(` o corchete `[` está abierto (`paren_depth > 0 || bracket_depth > 0`).
   - El token significativo inmediatamente anterior fue uno de:
     - Operador binario/unario/rango: `+`, `-`, `*`, `/`, `%`, `&`, `|`, `^`, `~`, `<<`, `>>`, `<`, `<=`, `>`, `>=`, `==`, `IS`, `is`, `!=`, `DIFFERENT`, `different`, `&&`, `AND`, `and`, `||`, `OR`, `or`, `!`, `NOT`, `not`, `as`, `..`, `..=`
     - Delimitador o asignación: `,`, `=`, `:=`, `+=`, `-=`, `*=`, `/=`, `%=`, `=>`, `(`, `[`, `{`, `.`, `:`
3. Los saltos de línea consecutivos se colapsan en un único `NEWLINE`.
4. Una línea que comienza por `elif` o `else` continúa la estructura `if` previa (el parser consume `NEWLINE` opcional antes de `elif` y `else`).

## 4. Identificadores y palabras reservadas

- `IDENT`: `[A-Za-z_][A-Za-z0-9_]*`, salvo `_` aislado (token `UNDERSCORE` para comodín de `switch`) y palabras reservadas.
- Palabras reservadas de control y declaraciones:
  `import`, `pub`, `extern`, `const`, `fn`, `struct`, `enum`, `trait`, `impl`, `mut`, `self`, `signed`, `unsigned`, `if`, `elif`, `else`, `while`, `for`, `in`, `loop`, `switch`, `break`, `continue`, `return`, `defer`, `alloc`, `spawn`, `as`, `ptr`, `dyn`, `true`, `false`, `null`.
- Palabras reservadas de operadores (Sección 4.10):
  `NOT`, `not`, `AND`, `and`, `OR`, `or`, `IS`, `is`, `DIFFERENT`, `different`.
  *(El lexer distingue las tres variantes `SYMBOLIC`, `UPPER`, `LOWER` para que `axfmt` preserve la escritura original sin normalizar).*
- Tipos primitivos reservados:
  `i4`, `i8`, `i16`, `i32`, `i64`, `i128`, `i256`, `i512`, `i1024`,
  `u4`, `u8`, `u16`, `u32`, `u64`, `u128`, `u256`, `u512`, `u1024`,
  `f4`, `f8`, `f16`, `f32`, `f64`, `f128`, `f256`, `f512`, `f1024`,
  `usize`, `isize`, `bool`, `char`, `str`, `void`.

## 5. Literales

- **Enteros decimales**: `[0-9]([0-9_]*[0-9])?` (tipo por defecto `i32`).
- **Enteros hexadecimales**: `0[xX][0-9a-fA-F]([0-9a-fA-F_]*[0-9a-fA-F])?`.
- **Enteros binarios**: `0[bB][01]([01_]*[01])?`.
- **Flotantes**: `[0-9]([0-9_]*[0-9])?\.[0-9]([0-9_]*[0-9])?([eE][+-]?[0-9]([0-9_]*[0-9])?)?` (tipo por defecto `f64`).
  - *Regla léxica crítica*: `0..10` y `0..=10` **no** deben tokenizarse como flotante `0.`; el punto decimal exige un dígito inmediatamente después de `.`.
- **Caracteres (`char`)**: `'...'` con un único punto de código Unicode o escape válido (`\n`, `\t`, `\r`, `\0`, `\\`, `\"`, `\'`).
- **Cadenas (`str`)**: `"..."` UTF-8 con escapes `\n`, `\t`, `\r`, `\0`, `\\`, `\"`, `\'`.
