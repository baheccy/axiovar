# Especificación del Lenguaje Axiovar (`LANGUAGE_SPEC.md`)

Versión base: **Axiovar v0.3 + decisiones definitivas del propietario**.

## 1. Estructura de módulos y visibilidad

- Extensión de archivo: `.axv`. Cada archivo es un módulo.
- Elementos de nivel superior: `import`, `const`, `fn`, `struct`, `enum`, `trait`, `impl`, `extern "C" fn`.
- Visibilidad: privada por defecto; `pub` expone el elemento fuera del módulo.

## 2. Variables y constantes

- Declaración tipada: `[mut | const] tipo:nombre [= expr]`
- Inferencia local: `[mut] nombre := expr`
- Las variables son inmutables por defecto y requieren inicialización salvo cuando llevan `mut` (en cuyo caso toman valor cero por defecto: `0`, `false`, `""` o `null`).
- Reasignación únicamente sobre variables `mut` mediante `=`, `+=`, `-=`, `*=`, `/=`, `%=`.

## 3. Operadores trivalentes

Las tres formas de los operadores lógicos y de igualdad tienen idéntica semántica y precedencia, sin advertencias ni preferencia obligatoria:

| Operación | Simbólica | Mayúscula | Minúscula |
|---|---|---|---|
| Negación lógica | `!` | `NOT` | `not` |
| AND lógico | `&&` | `AND` | `and` |
| OR lógico | `\|\|` | `OR` | `or` |
| Igualdad | `==` | `IS` | `is` |
| Desigualdad | `!=` | `DIFFERENT` | `different` |

## 4. Funciones y métodos

- Declaración: `fn TipoRetorno:nombre<Gen>(params) { ... }`
- Parámetros inmutables por defecto (`mut` explícito para mutar localmente), con valores predeterminados opcionales (`tipo:param = expr`).
- Receptores de método válidos: `&self` y `&mut self`.

## 5. Control de flujo

- `if cond { ... } elif cond { ... } else { ... }` y forma corta `: sentencia`. No exige paréntesis.
- `while cond { ... }`, `for [tipo:]var in inicio..fin { ... }`, `for [tipo:]var in inicio..=fin { ... }`, `loop { ... }`.
- `switch expr { patron => cuerpo ... }`: exhaustivo, sin fallthrough, `_` como comodín.

## 6. Estructuras, enumeraciones, arreglos y vectores

- `struct Nombre { tipo:campo, ... }`, instanciado con `Nombre{ campo = valor, ... }`.
- `enum Nombre { Variante(tipos...), ... }`.
- Arreglos fijos `T[N]` y vectores dinámicos `Vec<T>` con verificación de límites en ejecución (pánico controlado a `stderr` y código de salida `101`).

## 7. Consola e interpolación

- `console.out`, `console.raw`, `console.err`, `console.input`, `console.readkey`.
- La interpolación `{expr}` (y escapes `{{`, `}}`) es válida **exclusivamente** en los argumentos de cadena de `console.out`, `console.raw` y `console.err`. En cualquier otro literal de cadena produce un diagnóstico de compilación.
