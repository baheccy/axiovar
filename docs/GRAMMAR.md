# Gramática Formal de Axiovar (`GRAMMAR.md`)

Este documento separa explícitamente:
- **Reglas originales** (Sección 5 del diseño obligatorio de Axiovar v0.3).
- **Formalizaciones mecánicas** (derivadas exclusivamente de los ejemplos y reglas de la Sección 4 sin introducir sintaxis nueva).
- **Puntos pendientes (`OWNER_DECISION_REQUIRED`)** donde existe conflicto o ausencia de especificación.

---

## 1. Reglas originales de Axiovar v0.3

```ebnf
programa   = { item } ;

item       = [ "pub" ] ( funcion | struct | enum | trait | impl | const )
           | externfn | import ;

import     = "import" IDENT { "." IDENT } TERM ;

externfn   = "extern" STRING funcion_sin_cuerpo ;

funcion    = "fn" tipo ":" IDENT [ gen ] "(" [ params ] ")" bloque ;

gen        = "<" gparam { "," gparam } ">" ;

gparam     = IDENT [ ":" IDENT { "+" IDENT } ] ;

params     = param { "," param } ;

param      = "&" [ "mut" ] "self"
           | [ "mut" ] tipo ":" IDENT [ "=" expr ] ;

tipo       = [ "signed" | "unsigned" ] base { "[" [ expr ] "]" } ;

base       = PRIMITIVO
           | "&" [ "mut" ] base
           | "ptr" "<" tipo ">"
           | IDENT [ "<" tipo { "," tipo } ">" ] ;

struct     = "struct" IDENT [ gen ] "{" campo { "," campo } "}" ;

campo      = tipo ":" IDENT ;

enum       = "enum" IDENT [ gen ] "{" variante { "," variante } "}" ;

variante   = IDENT [ "(" tipo { "," tipo } ")" ] ;

trait      = "trait" IDENT "{" { funcion_sin_cuerpo } "}" ;

impl       = "impl" IDENT [ "for" IDENT ] "{" { funcion } "}" ;

bloque     = "{" { sentencia } "}" ;

sentencia  = ( simple TERM )
           | if
           | while
           | for
           | loop
           | switch
           | bloque ;

simple     = decl
           | asign
           | "return" [ expr ]
           | "break"
           | "continue"
           | "defer" simple
           | expr ;

decl       = [ "mut" | "const" ]
             ( tipo ":" IDENT [ "=" expr ]
             | IDENT ":=" expr ) ;

asign      = expr ( "=" | "+=" | "-=" | "*=" | "/=" | "%=" ) expr ;

cuerpo     = bloque | ":" simple ;

if         = "if" expr cuerpo
             { "elif" expr cuerpo }
             [ "else" cuerpo ] ;

while      = "while" expr bloque ;

for        = "for" [ tipo ":" ] IDENT "in"
             expr ( ".." | "..=" ) expr bloque ;

loop       = "loop" bloque ;

switch     = "switch" expr "{" { brazo } "}" ;

brazo      = patron { "," patron } "=>" ( bloque | simple ) TERM ;

patron     = "_"
           | literal [ ".." literal ]
           | IDENT [ "(" [ IDENT { "," IDENT } ] ")" ] ;

expr       = binaria ;

unaria     = ( "NOT" | "!" | "-" | "~" | "*" | "&" [ "mut" ] ) unaria
           | postfija ;

postfija   = primaria
             { "(" args ")"
             | "[" expr "]"
             | "." IDENT
             | "?" } ;

primaria   = literal
           | IDENT
           | IDENT "{" campoinit { "," campoinit } "}"
           | "(" expr ")"
           | "[" [ expr { "," expr } ] "]"
           | "alloc" "<" tipo ">" "(" expr ")"
           | "spawn" bloque ;

TERM       = NEWLINE | ";" ;
```

---

## 2. Formalizaciones mecánicas de producciones auxiliares

Derivadas exclusivamente de las Secciones 4.1–4.20:

```ebnf
const              = "const" tipo ":" IDENT "=" expr TERM ;

funcion_sin_cuerpo = "fn" tipo ":" IDENT [ gen ] "(" [ params ] ")" TERM ;

args               = [ expr { "," expr } ] ;

campoinit          = IDENT "=" expr ;

literal            = INT_LIT
                   | FLOAT_LIT
                   | STRING
                   | CHAR_LIT
                   | "true"
                   | "false"
                   | "null" ;

PRIMITIVO          = "i4" | "i8" | "i16" | "i32" | "i64" | "i128" | "i256" | "i512" | "i1024"
                   | "u4" | "u8" | "u16" | "u32" | "u64" | "u128" | "u256" | "u512" | "u1024"
                   | "f4" | "f8" | "f16" | "f32" | "f64" | "f128" | "f256" | "f512" | "f1024"
                   | "usize" | "isize" | "bool" | "char" | "str" | "void" ;
```

### Desambiguación de `IDENT "{" campoinit ... "}"`

Conforme a la Sección 4.13, los nombres de tipos comienzan por mayúscula por convención y el parser utiliza esta regla (junto con el patrón `IDENT { IDENT = ... }`) para distinguir un literal de estructura (`Punto{ x = 1.0, y = 2.0 }`) de un identificador seguido de bloque (`spawn { ... }`, `if cond { ... }`).

### Precedencia y asociatividad de `binaria` (Sección 4.10)

| Nivel | Operadores | Asociatividad |
|---|---|---|
| 1 | `()` `[]` `.` `?` | Izquierda |
| 2 | `NOT` `!` `not` `-` `~` `*` `&` `&mut` | Prefija (derecha) |
| 3 | `as` *(postfija con `tipo`)* | Izquierda |
| 4 | `*` `/` `%` | Izquierda |
| 5 | `+` `-` | Izquierda |
| 6 | `<<` `>>` | Izquierda |
| 7 | `&` | Izquierda |
| 8 | `^` | Izquierda |
| 9 | `\|` | Izquierda |
| 10 | `<` `<=` `>=` `>` | Izquierda |
| 11 | `IS` `DIFFERENT` `is` `different` `==` `!=` | Izquierda |
| 12 | `AND` `and` `&&` | Izquierda |
| 13 | `OR` `or` `\|\|` | Izquierda |

La asignación es sentencia (`asign`), no expresión.

---

## 3. Puntos `OWNER_DECISION_REQUIRED` detectados

1. **ODR-001 — Bucle `for` estilo C y operador `++` (Sección 4.12 vs Sección 5)**:
   - La Sección 4.12 incluye un ejemplo `for (i16 x = 0;x<=5;x++)` (sin `:` en `i16 x` y con operador `x++`), mientras que la gramática formal de la Sección 5 únicamente define `for = "for" [ tipo ":" ] IDENT "in" expr ( ".." | "..=" ) expr bloque ;` y no incluye `++`/`--` en la tabla de precedencia (4.10) ni en `asign`.
   - **Estado actual**: El parser implementa estrictamente la regla formal `for ... in ...` de la Sección 5. Se solicita decisión del propietario sobre si el `for` estilo C y `++`/`--` deben incorporarse a la gramática o retirarse del ejemplo.
2. **ODR-002 — `impl` genérico y tipos parametrizados en `impl` (Sección 5)**:
   - La regla `impl = "impl" IDENT [ "for" IDENT ] "{" { funcion } "}" ;` no contempla `impl<T> Trait for Tipo<T>`. Se requiere autorización antes de ampliar la regla si se desean `impl` genéricos.
3. **ODR-003 — Módulo `std.io` vs catálogo `std` (Sección 4.20 vs Secciones 2 y 16)**:
   - El ejemplo de la Sección 4.20 usa `import std.io`, mientras que las Secciones 2 y 16 fijan exactamente los 8 módulos iniciales: `core`, `math`, `collections`, `fs`, `console`, `json`, `sqlite`, `time`.
4. **ODR-004 — `dyn` en la gramática formal de `tipo`/`base` (Sección 4.16 vs Sección 5)**:
   - La Sección 4.16 menciona despacho dinámico mediante `dyn`, pero la producción `base` de la Sección 5 no incluye `"dyn" IDENT`. Se requiere definición sintáctica exacta (p. ej., `&dyn Trait`, `ptr<dyn Trait>` o `dyn Trait`) antes de implementarlo.
5. **ODR-005 — Sufijos de literales numéricos (Sección 4.5)**:
   - La Sección 4.5 indica "Literal entero sin sufijo: `i32`. Literal decimal sin sufijo: `f64`", sin especificar la forma léxica de los sufijos (p. ej. `42i64` vs `42_i64`).
6. **ODR-006 — Sintaxis de patrones de rango inclusivo en `switch` (Sección 5 vs 4.12)**:
   - La producción `patron` solo incluye `literal [ ".." literal ]`, mientras `for` distingue `..` y `..=`. Se consulta si `..=` debe admitirse en `patron`.
7. **ODR-007 — `structs` sin campos y `campo` con coma final (Sección 5)**:
   - `struct = "struct" IDENT [ gen ] "{" campo { "," campo } "}" ;` exige al menos 1 campo y no permite coma final opcional. Se sigue estrictamente hasta confirmación.
