# Guía de Axiovar para aprender a programar

> Lenguaje de programación pensado para la enseñanza.
> Todos los programas completos de esta guía fueron **compilados y ejecutados** con el compilador `axv` del proyecto.

---

## Índice

1. [Cómo usar esta guía](#1-cómo-usar-esta-guía)
2. [Tu primer programa](#2-tu-primer-programa)
3. [Comentarios, variables y constantes](#3-comentarios-variables-y-constantes)
4. [Tipos de datos](#4-tipos-de-datos)
5. [Operadores](#5-operadores)
6. [Mostrar texto: `console` e interpolación](#6-mostrar-texto-console-e-interpolación)
7. [Control de flujo](#7-control-de-flujo)
8. [Funciones y módulos propios](#8-funciones-y-módulos-propios)
9. [Estructuras, enumeraciones, traits y genéricos](#9-estructuras-enumeraciones-traits-y-genéricos)
10. [Arreglos y vectores](#10-arreglos-y-vectores)
11. [Manejo de errores con `Result` y `?`](#11-manejo-de-errores-con-result-y-)
12. [Memoria: `alloc`, `free`, `defer` y referencias](#12-memoria-alloc-free-defer-y-referencias)
13. [Concurrencia](#13-concurrencia)
14. [Las 8 librerías estándar](#14-las-8-librerías-estándar)
    - [14.1 `std.core`](#141-stdcore--texto-utf-8-y-pánico)
    - [14.2 `std.math`](#142-stdmath--matemáticas)
    - [14.3 `std.collections`](#143-stdcollections--vectores-y-split)
    - [14.4 `std.fs`](#144-stdfs--archivos)
    - [14.5 `std.console`](#145-stdconsole--entrada-y-salida)
    - [14.6 `std.json`](#146-stdjson--json)
    - [14.7 `std.sqlite`](#147-stdsqlite--base-de-datos)
    - [14.8 `std.time`](#148-stdtime--tiempo)
15. [Errores frecuentes y cómo leerlos](#15-errores-frecuentes-y-cómo-leerlos)
16. [Limitaciones conocidas (léelas, te ahorran tiempo)](#16-limitaciones-conocidas)
17. [Herramientas del proyecto](#17-herramientas-del-proyecto)
18. [Chuleta rápida](#18-chuleta-rápida)
19. [Ejercicios](#19-ejercicios)

---

## 1. Cómo usar esta guía

Cada tema tiene una explicación corta y un ejemplo. Los bloques marcados como programa completo se pueden guardar en un archivo `.axv` y ejecutar tal cual.

### Compilar y ejecutar

```bash
axv run programa.axv                 # compila y ejecuta
axv build programa.axv -o programa   # genera un ejecutable
./programa
axv check programa.axv               # solo revisa errores, no ejecuta
```

### Requisito para las librerías estándar

Cuando usas `import std.algo`, el compilador necesita saber dónde están los archivos de `std/`. Si `axv` falla diciendo que no encuentra un módulo, define esta variable (cambia la ruta por la de tu proyecto):

```bash
export AXIOVAR_STD_DIR=/ruta/a/axiovar/std
```

### Dos reglas de oro de Axiovar

1. **Todo es inmutable por defecto.** Si quieres cambiar una variable, debes escribir `mut`.
2. **Los tipos se escriben así: `tipo:nombre`.** Primero el tipo, luego dos puntos, luego el nombre. Esto vale para variables, parámetros, campos y funciones.

---

## 2. Tu primer programa

```axiovar
fn void:main() {
    console.out("Hola, mundo")
}
```

Desglose:

| Parte | Significado |
|---|---|
| `fn` | Palabra clave: "esto es una función". |
| `void` | El tipo que devuelve. `void` significa "no devuelve nada". |
| `:` | Separa el tipo del nombre. |
| `main` | Nombre especial: el programa empieza aquí. |
| `()` | Parámetros (aquí, ninguno). |
| `{ ... }` | El cuerpo de la función. |
| `console.out(...)` | Imprime texto y salta de línea. |

No necesitas `;` al final de cada línea. El salto de línea termina la sentencia. Si quieres poner dos sentencias en una línea, sepáralas con `;`:

```axiovar
fn void:main() {
    a := 1; b := 2
    console.out("a={a} b={b}")
}
```

---

## 3. Comentarios, variables y constantes

### Comentarios

```axiovar
// Comentario de una línea

/* Comentario
   de varias líneas */

fn void:main() {
    console.out("los comentarios no se ejecutan")
}
```

### Variables

Hay dos formas de declarar una variable:

| Forma | Ejemplo | Cuándo usarla |
|---|---|---|
| Con inferencia `:=` | `edad := 20` | El compilador deduce el tipo. |
| Con tipo explícito | `i32:edad = 20` | Tú eliges el tipo exacto. |

Para poder **cambiar** una variable, agrega `mut`:

```axiovar
fn void:main() {
    nombre := "Axiovar"        // inmutable, tipo str
    i32:edad = 20              // inmutable, tipo i32
    mut contador := 0          // mutable
    contador += 5              // contador = contador + 5
    contador *= 2

    mut i32:resto = 7
    resto %= 4                 // resto = 7 % 4 = 3

    console.out("{nombre} {edad} {contador} {resto}")
}
```

Operadores de asignación: `=`, `+=`, `-=`, `*=`, `/=`, `%=`.

Si intentas cambiar una variable sin `mut`, el compilador lo impide:

```
error [S004]: No se puede reasignar una variable o parámetro inmutable
  ayuda: Declare la variable con 'mut' si necesita modificarla
```

Una variable `mut` sin valor inicial arranca en cero: `0`, `false`, `""` o `null` según su tipo.

### Constantes

Se escriben `const tipo:NOMBRE = valor` y por costumbre en MAYÚSCULAS. Se pueden declarar fuera de las funciones:

```axiovar
const i32:MAXIMO = 100
const str:SALUDO = "hola"

fn void:main() {
    console.out("{SALUDO}, el máximo es {MAXIMO}")
}
```

> **Cuidado:** la sintaxis es `const str:NOMBRE = ...`, **no** `const NOMBRE: str = ...`.

---

## 4. Tipos de datos

| Categoría | Tipos | Ejemplo |
|---|---|---|
| Enteros con signo | `i8`, `i16`, `i32`, `i64` (y `i4`, `i128`… `i1024`, `isize`) | `i32:x = -5` |
| Enteros sin signo | `u8`, `u16`, `u32`, `u64` (y `u4`, `u128`… `u1024`, `usize`) | `u8:b = 255` |
| Decimales | `f32`, `f64` (y `f4`, `f8`, `f16`, `f128`… `f1024`) | `f64:pi = 3.14` |
| Booleano | `bool` (`true` / `false`) | `bool:listo = true` |
| Carácter | `char` (un carácter Unicode, entre comillas simples) | `char:c = 'A'` |
| Texto | `str` (UTF-8, entre comillas dobles) | `str:s = "hola"` |
| Nada | `void` | solo como retorno de función |

El número del tipo son los **bits**: `i8` guarda de -128 a 127, `u8` de 0 a 255. Para empezar, usa `i32` para enteros y `f64` para decimales.

### Aritmética predecible (sin sorpresas)

Axiovar define con exactitud qué pasa en los casos raros. Es muy útil para enseñar:

```axiovar
fn void:main() {
    i8:desborde = 127 + 1      // da vuelta: -128 (wrap-around)
    i32:div0 = 42 / 0          // 0, el programa NO se cae
    i32:mod0 = 42 % 0          // 42
    i32:ent = 3.9 as i32       // 3 (se trunca)

    console.out("desborde={desborde} div0={div0} mod0={mod0} ent={ent}")
}
```

| Caso | Resultado |
|---|---|
| Desbordar un entero (`i8`: `127 + 1`) | Da la vuelta: `-128` |
| `x / 0` | `0` |
| `x % 0` | `x` |
| Decimal a entero con `as` | Se trunca; si está fuera de rango, se satura; `NaN` da `0` |

### Conversiones

- **Ensanchar es automático:** de `i32` a `i64`, o de entero a `f64`.
- **Estrechar o pasar de decimal a entero** requiere `as`.
- **No se pueden mezclar** enteros con signo y sin signo en una operación.
- **`bool` nunca se convierte** a otro tipo, ni con `as`.

```axiovar
fn void:main() {
    i32:edad = 20
    i64:ancho = edad           // automático
    f64:decimal = edad         // automático
    i32:grande = 300
    i8:chico = grande as i8    // explícito: 300 -> 44
    console.out("{ancho} {decimal} {chico}")
}
```

Errores típicos de tipos:

```
error [S006]: no se pueden mezclar enteros con signo (i32) y sin signo (u32)
error [S007]: Conversión inválida mediante 'as' de 'bool' a 'i32'
error [S008]: Operación binaria inválida entre 'str' y 'i32'
```

> El texto **no** se concatena con `+`. Usa `core.str_concat` (ver [`std.core`](#141-stdcore--texto-utf-8-y-pánico)).

### Aritmética que avisa del desborde: `safe`

Si quieres **detectar** el desborde en vez de dar la vuelta, usa `safe.add`, `safe.sub`, `safe.mul`, `safe.div`, `safe.rem` y `safe.cast`. Devuelven un `Result` (ver [sección 11](#11-manejo-de-errores-con-result-y-)):

```axiovar
fn Result<i8, str>:prueba(i8:a, i8:b) {
    console.out("antes")
    s := safe.add(a, b)?       // si hay desborde, la función termina aquí
    console.out("suma segura: {s}")
    return ok(s)
}

fn Result<bool, str>:todo() {
    prueba(100, 20)?           // 120 cabe en i8: sigue
    prueba(100, 100)?          // 200 NO cabe: corta aquí
    console.out("esto no se imprime")
    return ok(true)
}

fn void:main() {
    todo()
    console.out("main sigue")
}
```

Salida:

```
antes
suma segura: 120
antes
main sigue
```

`safe.add`, `safe.sub`, `safe.mul`, `safe.div` y `safe.rem` reciben dos números. **`safe.cast` recibe un solo argumento** y el tipo destino lo da la variable donde guardas el resultado:

```axiovar
fn Result<i8, str>:convertir() {
    i32:grande = 300
    c := safe.cast(grande)?    // 300 no cabe en i8 -> error
    return ok(c)
}

fn void:main() {
    convertir()
    console.out("fin")
}
```

---

## 5. Operadores

### Aritméticos y de bits

| Operador | Significado |
|---|---|
| `+` `-` `*` `/` `%` | suma, resta, multiplicación, división, resto |
| `&` `\|` `^` | AND, OR, XOR a nivel de bits |
| `~` | NOT a nivel de bits |
| `<<` `>>` | desplazamiento de bits |
| `<` `<=` `>` `>=` | comparación |

### Lógicos y de igualdad: tres formas equivalentes

Axiovar te deja escribir estos operadores como símbolos, en MAYÚSCULAS o en minúsculas. Todas significan lo mismo. Elige la que te resulte más legible:

| Significado | Símbolo | MAYÚSCULAS | minúsculas |
|---|---|---|---|
| Negación | `!` | `NOT` | `not` |
| Y lógico | `&&` | `AND` | `and` |
| O lógico | `\|\|` | `OR` | `or` |
| Igual a | `==` | `IS` | `is` |
| Distinto de | `!=` | `DIFFERENT` | `different` |

```axiovar
fn void:main() {
    a := true
    b := false
    x := 6

    if a AND NOT b {
        console.out("a y no b")
    }
    if x IS 6 and (10 DIFFERENT 20) {
        console.out("x es 6 y 10 es distinto de 20")
    }
    console.out("bits: {x & 3} {x | 1} {x ^ 2} {x << 1} {x >> 1} {~x}")
}
```

Puedes mezclar formas (`a AND !b and ...`) sin problema.

---

## 6. Mostrar texto: `console` e interpolación

`console` tiene tres funciones de salida incorporadas en el lenguaje:

| Función | Qué hace |
|---|---|
| `console.out("...")` | Imprime y **salta de línea** (stdout) |
| `console.raw("...")` | Imprime **sin** salto de línea (stdout) |
| `console.err("...")` | Imprime en la salida de errores (stderr) |

### Interpolación: meter valores dentro del texto

Escribe una expresión entre llaves `{ }` y Axiovar la reemplaza por su valor:

```axiovar
fn i32:doble(i32:n) {
    return n * 2
}

fn void:main() {
    nombre := "Ana"
    edad := 30
    console.out("Hola {nombre}, tienes {edad} años")
    console.out("El doble de 21 es {doble(21)}")
    console.out("¿Mayor de edad? {edad >= 18}")
}
```

### Reglas importantes de la interpolación

1. **Solo funciona dentro de `console.out`, `console.raw` y `console.err`.** En cualquier otro texto, las llaves no se interpolan.
2. **Para escribir una llave literal**, duplícala: `{{` da `{` y `}}` da `}`.
3. **Dentro de `{ }` no puedes usar comillas.** Si necesitas pasar un texto a una función, calcula el resultado antes en una variable.

```axiovar
import std.core

fn void:main() {
    console.out("llaves literales: {{ así }}")

    // MAL:  console.out("pos={core.str_find(texto, "mundo")}")   <- comillas dentro de { }
    // BIEN: calcular primero
    texto := "hola mundo"
    pos := core.str_find(texto, "mundo")
    console.out("pos={pos}")
}
```

### Secuencias de escape

| Escape | Significa |
|---|---|
| `\n` | salto de línea |
| `\t` | tabulador |
| `\\` | una barra invertida |
| `\"` | una comilla doble |

### Cómo se muestran los números decimales

Los decimales se imprimen de forma compacta: `5.0` se muestra como `5`, y `3.14159265` como `3.14159`. No es un error: es solo el formato de impresión.

---

## 7. Control de flujo

### `if` / `elif` / `else`

Sin paréntesis obligatorios. Tiene dos formas: con bloque `{ }` o forma corta con `:`.

```axiovar
fn i32:signo(i32:n) {
    if n < 0: return -1
    elif n IS 0: return 0
    else: return 1
}

fn void:main() {
    x := 15
    if x > 10 {
        console.out("grande")
    } elif x > 5 {
        console.out("mediano")
    } else {
        console.out("chico")
    }
    console.out("signo de -9 = {signo(-9)}")
}
```

La condición **debe ser `bool`**. No existe "truthy": `if 1 { }` es un error.

### `for`: recorrer un rango

```axiovar
fn void:main() {
    for i in 0..3 {            // 0, 1, 2  (el final NO se incluye)
        console.out("excl {i}")
    }
    for i32:j in 0..=2 {       // 0, 1, 2  (el final SÍ se incluye)
        console.out("incl {j}")
    }
}
```

### `while`: mientras se cumpla una condición

```axiovar
fn void:main() {
    mut x := 3
    while x > 0 {
        x -= 1
        if x IS 1: continue    // salta a la siguiente vuelta
        console.out("x={x}")
    }
}
```

### `loop`: repetir hasta un `break`

```axiovar
fn void:main() {
    mut n := 0
    loop {
        n += 1
        if n >= 3: break       // sale del ciclo
    }
    console.out("n={n}")
}
```

### `switch`: elegir entre varios casos

No hay "caída" entre casos (no existe el *fallthrough*) y debe ser **exhaustivo**: cubre todos los casos o agrega `_` (comodín, "cualquier otro").

```axiovar
fn void:main() {
    nombre := "pedro"
    switch nombre {
        "pedro" => console.out("hola pedro")
        "ana", "luis" => {                       // varios valores en un caso
            console.out("hola ana o luis")
        }
        _ => console.out("otro")
    }

    num := 7
    switch num {
        0 => console.out("cero")
        1..5 => console.out("entre 1 y 5")       // rango
        _ => console.out("grande")
    }
}
```

---

## 8. Funciones y módulos propios

### Declarar una función

```
fn TipoRetorno:nombre(tipo:param1, tipo:param2) { ... }
```

```axiovar
fn i32:suma(i32:a, i32:b) {
    return a + b
}

fn void:saludar(str:nombre) {
    console.out("Hola {nombre}")
}

fn void:main() {
    saludar("Ana")
    console.out("2 + 3 = {suma(2, 3)}")
}
```

### Parámetros con valor por defecto

```axiovar
fn i32:sumar(i32:a, i32:b = 10) {
    return a + b
}

fn void:main() {
    console.out("{sumar(1)} {sumar(1, 2)}")     // 11 y 3
}
```

### Tus propios módulos

Cada archivo `.axv` es un módulo. Lo que marcas con `pub` se puede usar desde otro archivo; lo demás es privado.

`util.axv`:

```axiovar
pub fn i32:doble(i32:x) {
    return x * 2
}

pub const i32:VERSION = 3

fn i32:privada() {              // sin pub: solo visible dentro de util.axv
    return 1
}
```

`main.axv` (en la misma carpeta):

```axiovar
import util

fn void:main() {
    console.out("doble={util.doble(21)} version={util.VERSION}")
}
```

Se llama con el nombre del módulo como prefijo: `util.doble(...)`.

---

## 9. Estructuras, enumeraciones, traits y genéricos

### `struct`: agrupar datos

```axiovar
struct Punto {
    f64:x,
    f64:y
}

fn void:main() {
    p := Punto{ x = 1.0, y = 2.0 }
    console.out("x={p.x} y={p.y}")
}
```

Se crea con `Nombre{ campo = valor, ... }` y se lee con `.campo`.

### `impl`: darle métodos a un struct

`&self` significa "una referencia de solo lectura al propio objeto". `&mut self` permite modificarlo (y entonces el objeto debe ser `mut`).

```axiovar
struct Punto {
    f64:x,
    f64:y
}

impl Punto {
    fn f64:suma(&self) {
        return self.x + self.y
    }
    fn void:mover(&mut self, f64:dx) {
        self.x += dx
    }
}

fn void:main() {
    mut p := Punto{ x = 1.0, y = 2.0 }
    p.mover(10.0)
    console.out("x={p.x} suma={p.suma()}")      // x=11 suma=13
}
```

### `trait`: un contrato que varios tipos pueden cumplir

```axiovar
trait Saludo {
    fn str:saludar(&self)
}

struct Perro {
    i32:edad
}

impl Saludo for Perro {
    fn str:saludar(&self) {
        return "guau"
    }
}

fn void:main() {
    d := Perro{ edad = 3 }
    console.out("{d.saludar()} (edad {d.edad})")
}
```

### `enum`: un valor que puede ser de varias formas

Cada variante puede llevar datos. Se consulta con `switch`:

```axiovar
enum Forma {
    Circulo(f64),
    Rect(f64, f64),
    Nada
}

fn void:describir(Forma:f) {
    switch f {
        Circulo(r) => console.out("círculo de radio {r}")
        Rect(w, h) => console.out("rectángulo {w} x {h}")
        Nada => console.out("nada")
    }
}

fn void:main() {
    describir(Circulo(2.5))
    describir(Rect(2.0, 3.0))
    describir(Nada)
}
```

### Genéricos: una función para varios tipos

`T` es un "tipo comodín". `<T: Ord>` exige que `T` se pueda ordenar (comparar con `>`).

```axiovar
fn T:maximo<T: Ord>(T:a, T:b) {
    if a > b: return a
    return b
}

fn void:main() {
    console.out("{maximo(12, 45)} {maximo(1.5, 0.5)}")    // 45 y 1.5
}
```

---

## 10. Arreglos y vectores

### Arreglo de tamaño fijo: `tipo[N]:nombre`

Se escribe con corchetes. **Para cambiar un elemento, el arreglo debe ser `mut`.**

```axiovar
fn void:main() {
    mut i32[3]:arr = [10, 20, 30]
    arr[1] = 99
    console.out("{arr[0]} {arr[1]} {arr[2]}")     // 10 99 30
}
```

### Vector dinámico: `Vec<T>`

Un vector crece a medida que le agregas elementos. Hay que **liberarlo** con `free()`, y lo más cómodo es hacerlo con `defer` (ver [sección 12](#12-memoria-alloc-free-defer-y-referencias)).

```axiovar
fn void:main() {
    mut Vec<i32>:v = Vec.new()
    defer v.free()                 // se libera solo al terminar la función
    v.push(1)
    v.push(2)
    v.push(3)
    console.out("{v[0]} {v[2]}")   // 1 3
}
```

### Salirse del rango detiene el programa

Acceder a una posición que no existe no corrompe memoria: el programa se detiene con un mensaje claro y código de salida `101`.

```
axiovar panic: índice fuera de rango (índice = 5, longitud = 1)
```

> **Nota:** el vector no ofrece un `len()` utilizable todavía. Lleva la cuenta tú en una variable (`usize:n = 3`), tal como hacen las funciones de [`std.collections`](#143-stdcollections--vectores-y-split).

---

## 11. Manejo de errores con `Result` y `?`

Axiovar **no tiene excepciones**. Una función que puede fallar declara que devuelve un `Result<T, E>`:

- `T` es el tipo del valor si todo sale bien.
- `E` es el tipo del error (normalmente `str`, un mensaje).

Se construye con `ok(valor)` o `err("mensaje")`.

```axiovar
fn Result<i32, str>:dividir(i32:a, i32:b) {
    if b IS 0: return err("division por cero")
    return ok(a / b)
}
```

### El operador `?`: "si falló, termina aquí y pasa el error"

`expresion?` hace dos cosas:

- Si salió bien, te entrega el valor de dentro.
- Si falló, **termina la función actual** devolviendo ese mismo error.

```axiovar
fn Result<i32, str>:dividir(i32:a, i32:b) {
    if b IS 0: return err("division por cero")
    return ok(a / b)
}

fn Result<i32, str>:calcular() {
    r := dividir(10, 2)?           // r vale 5
    return ok(r * 2)               // devuelve 10
}

fn void:main() {
    calcular()
    console.out("listo")
}
```

> **Regla:** solo puedes usar `?` dentro de una función que a su vez devuelve `Result`. Por eso `main` (que devuelve `void`) no puede usarlo. Se acostumbra a crear una función auxiliar que devuelva `Result` y llamarla desde `main`.

### Patrón recomendado para programas completos

En la versión actual del lenguaje, un `Result` **solo se puede "abrir" con `?`**. No se puede preguntar `.is_ok()` ni usar `switch` sobre un `Result` (ver [limitaciones](#16-limitaciones-conocidas)). Por eso, para saber hasta dónde llegó tu programa, **imprime el progreso** o comprueba el resultado final:

```axiovar
import std.fs

fn Result<bool, str>:escribir() {
    console.out("1) escribiendo...")
    fs.write_file("/tmp/prueba_axv.txt", "hola")?
    console.out("2) escrito")
    return ok(true)
}

fn void:main() {
    escribir()
    if NOT fs.exists("/tmp/prueba_axv.txt") {
        console.err("ERROR: no se pudo crear el archivo")
    }
}
```

> **Importante:** si llamas a una función que devuelve `Result` y no haces nada con él, **un error pasa en silencio**. Siempre verifica que lo esperado ocurrió (como arriba con `fs.exists`) o imprime mensajes de progreso.

### Cuando algo es irrecuperable: `core.panic`

```axiovar
import std.core

fn void:main() {
    console.out("a")
    core.panic("algo salió mal")       // imprime en stderr y termina con código 101
}
```

---

## 12. Memoria: `alloc`, `free`, `defer` y referencias

Axiovar no tiene recolector de basura: la memoria que pides manualmente, la liberas tú. El compilador te ayuda a no equivocarte.

### `alloc` y `free`

`alloc<T>(n)` reserva espacio para `n` elementos, inicializados en cero. Devuelve `null` si no hay memoria.

```axiovar
fn void:main() {
    ptr<i32>:buf = alloc<i32>(5)
    if buf IS null {
        return
    }
    defer free(buf)
    buf[0] = 42
    buf[4] = 7
    console.out("{buf[0]} {buf[4]}")
}
```

### `defer`: "haz esto al salir"

`defer accion` programa una acción para cuando termine la función, sin importar por dónde salga (incluso con `return` o con un `?` que falla). Si hay varios `defer`, se ejecutan en **orden inverso** (el último programado, primero):

```axiovar
fn void:main() {
    defer console.out("defer 1")
    defer console.out("defer 2")
    console.out("cuerpo")
}
```

Salida:

```
cuerpo
defer 2
defer 1
```

### Referencias: `&` y `&mut`

Una referencia te deja **usar** una variable sin copiarla.

| Sintaxis | Significado |
|---|---|
| `&i32:n` (parámetro) | Referencia de solo lectura |
| `&mut i32:n` (parámetro) | Referencia que permite modificar |
| `&x` / `&mut x` (al llamar) | Pasa la referencia |

```axiovar
fn void:incrementar(&mut i32:n) {
    n += 1
}

fn i32:leer(&i32:n) {
    return n
}

fn void:main() {
    mut c := 0
    incrementar(&mut c)
    console.out("c={c} leer={leer(&c)}")      // c=1 leer=1
}
```

Regla de oro: puedes tener **varias** referencias de lectura **o una sola** `&mut`, nunca ambas a la vez.

### El compilador detecta errores de memoria

```axiovar
fn void:main() {
    ptr<i32>:p = alloc<i32>(2)
    free(p)
    free(p)                    // error O001: doble liberación
}
```

| Código | Error |
|---|---|
| `O001` | Doble liberación (`free` dos veces) |
| `O002` | Uso de un recurso ya liberado |
| `O003` | Conflicto entre `&mut` y otras referencias |
| `O005` | Devolver una referencia a una variable local |
| `O006` | `free` explícito junto con `defer free` |

---

## 13. Concurrencia

Axiovar permite ejecutar código en paralelo con hilos reales.

| Herramienta | Para qué sirve |
|---|---|
| `spawn { ... }` | Ejecuta un bloque en otro hilo |
| `Task<T>` | Representa un trabajo en marcha; `t.join()` espera y entrega el resultado |
| `Channel` | Canal para enviar datos entre hilos: `send` y `recv` |
| `Mutex` | Candado: `lock` y `unlock` |

```axiovar
fn void:main() {
    m := Mutex.new(0)
    defer m.free()

    // Tarea que devuelve un valor
    Task<i32>:t = spawn {
        return 1 + 1
    }
    r := t.join()                  // espera y obtiene 2

    // Canal para comunicar hilos
    ch := Channel.new()
    defer ch.free()
    spawn {
        ch.send(5)
    }
    v := ch.recv()                 // espera a recibir 5

    m.lock()
    defer m.unlock()
    console.out("r={r} v={v}")
}
```

---

## 14. Las 8 librerías estándar

Se importan con `import std.nombre` y se usan con el prefijo `nombre.`. Por ejemplo: `import std.fs` y luego `fs.exists(...)`.

| # | Librería | Para qué sirve |
|---|---|---|
| 1 | `std.core` | Texto (cadenas) y `panic` |
| 2 | `std.math` | Matemáticas |
| 3 | `std.collections` | `split` y utilidades de vectores |
| 4 | `std.fs` | Archivos y carpetas |
| 5 | `std.console` | Entrada y salida de terminal |
| 6 | `std.json` | Leer y escribir JSON |
| 7 | `std.sqlite` | Base de datos SQLite |
| 8 | `std.time` | Reloj, pausas y fechas |

> `import std.io` está bloqueado a propósito. Su trabajo se reparte entre `std.console` (terminal) y `std.fs` (archivos).

---

### 14.1 `std.core` — Texto UTF-8 y pánico

| Función | Qué hace |
|---|---|
| `core.str_byte_len(s)` | Longitud en **bytes** |
| `core.str_char_len(s)` | Longitud en **caracteres** |
| `core.str_char_at(s, idx)` | Carácter en la posición `idx` (empieza en 0) |
| `core.str_concat(a, b)` | Une dos textos |
| `core.str_eq(a, b)` | ¿Son iguales? (`bool`) |
| `core.str_cmp(a, b)` | Compara: `-1`, `0` o `1` |
| `core.str_find(texto, buscado)` | Posición de la primera aparición, o `-1` |
| `core.str_replace(s, de, a)` | Reemplaza todas las apariciones |
| `core.str_substr(s, inicio, largo)` | Trozo del texto (en bytes) |
| `core.panic(mensaje)` | Detiene el programa (código `101`) |

```axiovar
import std.core

fn void:main() {
    texto := "hola mundo"
    console.out("bytes={core.str_byte_len(texto)} chars={core.str_char_len(texto)}")

    pos := core.str_find(texto, "mundo")        // 5
    nada := core.str_find(texto, "xyz")         // -1
    console.out("pos={pos} nada={nada}")

    cambiado := core.str_replace(texto, "mundo", "axiovar")
    saludo := core.str_concat(cambiado, "!")
    trozo := core.str_substr(saludo, 0, 4)
    console.out("{saludo} | {trozo}")           // hola axiovar! | hola

    iguales := core.str_eq("a", "a")
    orden := core.str_cmp("a", "b")
    primera := core.str_char_at(texto, 0)
    console.out("iguales={iguales} orden={orden} primera={primera}")
}
```

**Acentos y emojis:** un texto con `ñ` o `é` ocupa más bytes que caracteres. `str_byte_len("año")` da `4`, mientras que `str_char_len("año")` da `3`. Usa la de caracteres para "contar letras".

> ⚠️ Mira la [limitación sobre acentos](#16-limitaciones-conocidas): hoy conviene evitar que una letra con acento vaya seguida de una letra de la `a` a la `f` o de un dígito.

---

### 14.2 `std.math` — Matemáticas

**Constantes:** `math.PI`, `math.TAU` (2π) y `math.E`.

| Grupo | Funciones |
|---|---|
| Enteros | `abs_i32(x)`, `abs_i64(x)`, `min_i32(a, b)`, `max_i32(a, b)`, `clamp_i32(v, lo, hi)` |
| Decimales | `abs_f64(x)`, `min_f64(a, b)`, `max_f64(a, b)` |
| Potencias | `sqrt_f64(x)`, `pow_f64(base, exp)` |
| Trigonometría | `sin_f64(x)`, `cos_f64(x)` (en radianes) |
| Redondeo | `floor_f64(x)` (hacia abajo), `ceil_f64(x)` (hacia arriba), `round_f64(x)` (al más cercano) |

`clamp_i32(v, lo, hi)` "encierra" un valor dentro de un rango.

```axiovar
import std.math

fn void:main() {
    // Teorema de Pitágoras con catetos 3 y 4
    hipotenusa := math.sqrt_f64(math.pow_f64(3.0, 2.0) + math.pow_f64(4.0, 2.0))
    console.out("hipotenusa={hipotenusa}")                 // 5

    acotado := math.clamp_i32(150, 0, 100)
    console.out("acotado={acotado}")                       // 100

    area := math.PI * math.pow_f64(2.0, 2.0)
    console.out("área del círculo r=2: {area}")            // 12.5664

    console.out("abs={math.abs_i32(-5)} min={math.min_i32(3, 9)} max={math.max_i32(3, 9)}")
    console.out("floor={math.floor_f64(2.7)} ceil={math.ceil_f64(2.1)} round={math.round_f64(2.5)}")
    console.out("sin(0)={math.sin_f64(0.0)} cos(0)={math.cos_f64(0.0)}")
}
```

Recuerda que los argumentos de las funciones `_f64` deben ser decimales: escribe `2.0`, no `2`.

---

### 14.3 `std.collections` — Vectores y `split`

| Función | Qué hace |
|---|---|
| `collections.split(texto, separador)` | Divide un texto y devuelve un `Vec<str>` |
| `collections.sum_i32(&vec, n)` | Suma los primeros `n` elementos de un `Vec<i32>` |
| `collections.contains_i32(&vec, n, valor)` | ¿Está `valor` entre los primeros `n`? |
| `collections.index_of_i32(&vec, n, valor)` | Posición de `valor`, o `-1` |

Todas las de `Vec<i32>` reciben **la referencia `&vec`** y **la cantidad `n` de elementos** (de tipo `usize`).

```axiovar
import std.collections

fn void:main() {
    mut Vec<i32>:nums = Vec.new()
    defer nums.free()
    nums.push(10)
    nums.push(20)
    nums.push(30)

    usize:n = 3                                    // llevamos la cuenta nosotros
    suma := collections.sum_i32(&nums, n)          // 60
    idx := collections.index_of_i32(&nums, n, 20)  // 1
    hay := collections.contains_i32(&nums, n, 99)  // false
    console.out("suma={suma} idx={idx} hay99={hay}")

    for usize:i in 0..n {
        console.out("nums[{i}]={nums[i]}")
    }

    partes := collections.split("uno,dos,tres", ",")
    p1 := partes[1]
    console.out("p1={p1}")                         // dos
}
```

---

### 14.4 `std.fs` — Archivos

| Función | Qué hace |
|---|---|
| `fs.exists(ruta)` | ¿Existe? (`bool`) |
| `fs.read_file(ruta)` | Lee todo el archivo → `Result<str, str>` |
| `fs.write_file(ruta, texto)` | Crea o **sobrescribe** el archivo → `Result<bool, str>` |
| `fs.remove(ruta)` | Borra un archivo (`bool`) |
| `fs.mkdir(ruta)` | Crea **una** carpeta (`bool`) |
| `fs.size(ruta)` | Tamaño en bytes, o `-1` si no existe |
| `fs.path_join(a, b)` | Une dos partes de ruta con `/` |

#### Tres trampas que debes conocer

1. **`~` no funciona.** El `~` (tu carpeta personal) lo expande la terminal, no el programa. Escribe la ruta completa: `/home/tu_usuario/...`.
2. **`mkdir` crea un solo nivel.** Para `/a/b/c` debes crear `/a`, luego `/a/b`, luego `/a/b/c`. Si la carpeta ya existe, `mkdir` devuelve `false` sin hacer daño; puedes protegerte con `fs.exists`.
3. **`read_file` y `write_file` devuelven `Result`.** Úsalos con `?` dentro de una función que devuelva `Result`.

```axiovar
import std.fs
import std.core

const str:CARPETA = "/tmp/mi_carpeta_axv"

fn Result<bool, str>:demo_archivos() {
    if NOT fs.exists(CARPETA) {
        fs.mkdir(CARPETA)
    }
    ruta := fs.path_join(CARPETA, "nota.txt")

    fs.write_file(ruta, "hola mundo\n")?
    contenido := fs.read_file(ruta)?
    editado := core.str_replace(contenido, "mundo", "axiovar")
    fs.write_file(ruta, core.str_concat(editado, "linea extra\n"))?

    final := fs.read_file(ruta)?
    console.out("existe={fs.exists(ruta)} bytes={fs.size(ruta)}")
    console.out("{final}")

    borrado := fs.remove(ruta)
    console.out("borrado={borrado} existe={fs.exists(ruta)} size={fs.size(ruta)}")
    return ok(true)
}

fn void:main() {
    demo_archivos()
}
```

Salida:

```
existe=true bytes=25
hola axiovar
linea extra

borrado=true existe=false size=-1
```

Si el archivo no existe, `fs.read_file(...)?` termina la función con un error (y lo que viene después no se ejecuta).

---

### 14.5 `std.console` — Entrada y salida

`console.out`, `console.raw` y `console.err` ya vienen con el lenguaje (sección 6). Con `import std.console` obtienes además estas funciones con nombres explícitos:

| Función | Qué hace |
|---|---|
| `console.println(s)` | Imprime `s` con salto de línea |
| `console.print(s)` | Imprime `s` **sin** salto de línea |
| `console.eprintln(s)` | Imprime `s` en stderr con salto de línea |
| `console.read_line()` | Lee una línea escrita por el usuario |
| `console.read_key()` | Lee una sola tecla, sin esperar `Enter` |

Las primitivas `console.input()` y `console.readkey()` hacen lo mismo que `read_line` y `read_key`.

> `println`, `print` y `eprintln` reciben un `str` ya armado: **no interpolan `{...}`**. Para interpolar usa `console.out`.

```axiovar
import std.console

fn void:main() {
    console.print("Escribe tu nombre: ")
    nombre := console.read_line()
    console.println("Bienvenido:")
    console.out("Hola, {nombre}!")           // aquí sí hay interpolación
    console.eprintln("esto va a stderr")
}
```

Leer una sola tecla:

```axiovar
fn void:main() {
    console.raw("Pulsa una tecla: ")
    k := console.readkey()
    console.out("tecla={k}")
}
```

---

### 14.6 `std.json` — JSON

Los valores JSON se manejan con un "puntero opaco" (`ptr<void>`) que **debes liberar** con `json.release(raíz)`, de preferencia con `defer`.

| Función | Qué hace |
|---|---|
| `json.parse(texto)` | Convierte texto en JSON → `Result<ptr<void>, str>` |
| `json.release(v)` | Libera el árbol JSON (solo la raíz) |
| `json.kind(v)` | Tipo del nodo (ver tabla abajo) |
| `json.as_bool(v)` | Valor `bool` |
| `json.as_number(v)` | Valor `f64` |
| `json.as_string(v)` | Valor `str` |
| `json.array_len(v)` | Cantidad de elementos de un arreglo |
| `json.array_get(v, i)` | Elemento `i` del arreglo |
| `json.object_get(v, "clave")` | Valor de una clave del objeto |
| `json.stringify(v)` | Convierte de vuelta a texto |

Códigos de `json.kind`: `0` null · `1` bool · `2` número · `3` texto · `4` arreglo · `5` objeto.

**Atención con las llaves:** un JSON escrito dentro de un texto literal usa llaves, y fuera de `console.*` las llaves se escriben dobles (`{{` y `}}`). Las comillas internas van con `\"`. Si el JSON viene de un archivo (`fs.read_file`), no hace falta escapar nada.

```axiovar
import std.json

fn Result<bool, str>:leer_json() {
    raw := "{{\"lang\":\"Axiovar\",\"ver\":3,\"ok\":true,\"tags\":[\"c23\",\"rt\"]}}"
    root := json.parse(raw)?
    defer json.release(root)

    lang := json.as_string(json.object_get(root, "lang"))
    ver := json.as_number(json.object_get(root, "ver"))
    okv := json.as_bool(json.object_get(root, "ok"))
    tags := json.object_get(root, "tags")
    n := json.array_len(tags)
    primero := json.as_string(json.array_get(tags, 0))
    tipo := json.kind(root)

    console.out("lang={lang} ver={ver} ok={okv} n={n} tag0={primero} tipo={tipo}")
    texto := json.stringify(root)
    console.out("json={texto}")
    return ok(true)
}

fn void:main() {
    leer_json()
}
```

Salida:

```
lang=Axiovar ver=3 ok=true n=2 tag0=c23 tipo=5
json={"lang":"Axiovar","ver":3,"ok":true,"tags":["c23","rt"]}
```

Un JSON inválido hace que `json.parse(...)?` termine la función con un error.

---

### 14.7 `std.sqlite` — Base de datos

Usa SQLite. **Requisito:** debe estar instalada la librería del sistema `libsqlite3.so.0` (en Debian/Ubuntu: paquete `libsqlite3-0`; normalmente ya viene).

| Función | Qué hace |
|---|---|
| `sqlite.open(ruta)` | Abre una base. `":memory:"` usa memoria; o una ruta de archivo → `Result` |
| `sqlite.close(db)` | Cierra la base (usa `defer`) |
| `sqlite.exec(db, sql)` | Ejecuta SQL directo (crear tablas, etc.) → `Result` |
| `sqlite.prepare(db, sql)` | Prepara una consulta con parámetros `?` → `Result` |
| `sqlite.bind_int(st, i, valor)` | Rellena un parámetro entero. **`i` empieza en 1** |
| `sqlite.bind_text(st, i, valor)` | Rellena un parámetro de texto. **`i` empieza en 1** |
| `sqlite.step(st)` | Avanza la consulta (ver tabla abajo) |
| `sqlite.col_int(st, c)` | Lee una columna entera. **`c` empieza en 0** |
| `sqlite.col_text(st, c)` | Lee una columna de texto. **`c` empieza en 0** |
| `sqlite.finalize(st)` | Libera la consulta preparada (usa `defer`) |

Valores que devuelve `sqlite.step`:

| Valor | Significado |
|---|---|
| `1` | Hay una fila disponible para leer |
| `0` | Terminó (ya no hay más filas) |
| `-1` | Error |

Usar `prepare` + `bind_*` (parámetros `?`) es la forma segura: evita la **inyección SQL**.

```axiovar
import std.sqlite

fn Result<bool, str>:demo_db() {
    db := sqlite.open(":memory:")?
    defer sqlite.close(db)

    sqlite.exec(db, "CREATE TABLE usuarios(id INTEGER, nombre TEXT);")?

    ins := sqlite.prepare(db, "INSERT INTO usuarios VALUES(?, ?);")?
    defer sqlite.finalize(ins)
    sqlite.bind_int(ins, 1, 7)
    sqlite.bind_text(ins, 2, "Ana")
    sqlite.step(ins)

    sel := sqlite.prepare(db, "SELECT id, nombre FROM usuarios;")?
    defer sqlite.finalize(sel)
    while sqlite.step(sel) IS 1 {
        id := sqlite.col_int(sel, 0)
        nombre := sqlite.col_text(sel, 1)
        console.out("usuario #{id}: {nombre}")
    }
    return ok(true)
}

fn void:main() {
    demo_db()
}
```

Salida: `usuario #7: Ana`

Un SQL mal escrito hace que `sqlite.exec(...)?` termine la función con el mensaje de error de SQLite.

---

### 14.8 `std.time` — Tiempo

| Función | Qué hace |
|---|---|
| `time.now_ms()` | Milisegundos desde 1970-01-01 (época UNIX) |
| `time.now_ns()` | Nanosegundos desde 1970-01-01 |
| `time.sleep_ms(ms)` | Pausa el programa `ms` milisegundos |
| `time.format_utc(ms)` | Convierte milisegundos a texto `AAAA-MM-DDTHH:MM:SSZ` (UTC) |
| `time.elapsed_ms(inicio)` | Milisegundos transcurridos desde `inicio` |

`sleep_ms` y `format_utc` trabajan con `i64`.

```axiovar
import std.time

fn void:main() {
    inicio := time.now_ms()
    fecha := time.format_utc(inicio)
    time.sleep_ms(25)
    pasado := time.elapsed_ms(inicio)

    console.out("fecha UTC: {fecha}")
    console.out("pasaron al menos 25 ms: {pasado >= 25}")
    console.out("el día cero: {time.format_utc(0)}")      // 1970-01-01T00:00:00Z
}
```

---

## 15. Errores frecuentes y cómo leerlos

El compilador muestra el archivo, la línea, la columna, un código y una explicación. Ejemplo:

```
main.axv:3:5: error [S004]: No se puede reasignar una variable o parámetro inmutable
   3 |     x = 6
     |     ^
  ayuda: Declare la variable con 'mut' si necesita modificarla
```

| Código | Qué significa | Cómo se arregla |
|---|---|---|
| `S004` | Cambiaste una variable inmutable (también un arreglo) | Declárala con `mut` |
| `S006` | Mezclaste entero con signo y sin signo | Usa el mismo tipo o convierte con `as` |
| `S007` | Conversión `as` no permitida (`bool`) | Usa un `if` en lugar de convertir |
| `S008` | Operación no válida entre tipos (`"a" + 1`) | Usa `core.str_concat` o convierte antes |
| `S010` | La condición del `if` no es `bool` | Usa una comparación (`x > 0`, `x IS 3`) |
| `S013` | `switch` incompleto | Agrega el caso `_ => ...` |
| `S036` | Nombre no declarado | Revisa la ortografía o el `import` |
| `S043` | Cantidad de argumentos incorrecta (ej. `safe.cast`) | Revisa cuántos argumentos pide |
| `S047` | Usaste `?` sobre algo que no es `Result` | Úsalo solo con `Result` |
| `P001`/`P002` | Error de sintaxis (falta `)`, comilla, etc.) | Revisa la línea indicada y la anterior |
| `P009` | `const` mal escrita | Usa `const str:NOMBRE = ...` |
| `P032` | Se esperaba una expresión | Revisa que no haya algo suelto como `_ :=` |
| `O001` / `O002` | Doble `free` / uso después de `free` | Libera una sola vez y no uses lo liberado |

**Errores en ejecución** (el programa arranca y se detiene):

| Mensaje | Causa | Código de salida |
|---|---|---|
| `axiovar panic: índice fuera de rango` | Acceso fuera de un arreglo o `Vec` | `101` |
| `axiovar panic: <tu mensaje>` | Llamaste a `core.panic` | `101` |

---

## 16. Limitaciones conocidas

Esta guía describe el lenguaje **tal como funciona hoy**. Estas son las diferencias respecto a la documentación original del proyecto, comprobadas con el compilador:

| # | Limitación | Qué hacer |
|---|---|---|
| 1 | **No se puede leer un `Result` en `main`** sin `?`. `.is_ok()` no existe y `switch` sobre `Result` falla al compilar a C. | Usa `?` en una función auxiliar y comprueba el efecto final (por ejemplo con `fs.exists`) o imprime mensajes de progreso. |
| 2 | **`_ := llamada()` no compila** (error `P032`), aunque aparezca en algún ejemplo de la documentación antigua. | Llama a la función directamente (`demo()`), o guarda el resultado con un nombre (`r := demo()`). |
| 3 | **`Option<T>` no se puede usar con un valor**: no existen `some(...)` ni `none`, y solo `null` es compatible. | Usa `Result<T, str>` en su lugar. |
| 4 | **Comillas dentro de `{ }` en la interpolación** no se admiten. | Calcula el valor antes en una variable. |
| 5 | **`~` en rutas** no se expande. | Escribe la ruta absoluta (`/home/usuario/...`). |
| 6 | **`fs.mkdir` no es recursivo.** | Crea cada nivel por separado. |
| 7 | **No hay forma de leer variables de entorno** (como `$HOME`) desde `std`. | Escribe la ruta completa en una constante. |
| 8 | **`Vec` no ofrece un `len()` usable.** | Lleva la cuenta en una variable `usize`. |
| 9 | **Acentos seguidos de un carácter hexadecimal.** Si un carácter no ASCII (`ñ`, `é`, `✓`…) va justo antes de `0-9`, `a-f` o `A-F` dentro de un texto literal, el compilador genera mal el texto (aparece un carácter roto y, además, un aviso `hex escape sequence out of range` de GCC). Por ejemplo `"ñandú"` y `"añb"` fallan; `"año"` y `"canción"` funcionan. | Evita esa combinación en tus textos literales, o pide corregir el generador de C (conviene usar escapes octales de 3 dígitos). |
| 10 | **Los `switch` sobre `enum` necesitan cubrir todas las variantes** o tener `_`. | Agrega las variantes que falten o `_`. |

---

## 17. Herramientas del proyecto

| Herramienta | Uso | Para qué |
|---|---|---|
| `axv run archivo.axv` | Compila y ejecuta | Probar rápido |
| `axv build archivo.axv -o salida` | Genera un ejecutable | Distribuir tu programa |
| `axv check archivo.axv` | Solo verifica | Ver errores sin ejecutar |
| `axv lex archivo.axv` | Muestra los tokens | Entender cómo se lee el código |
| `axv parse archivo.axv` | Muestra el AST (árbol sintáctico) | Entender la estructura |
| `axv ir archivo.axv` | Muestra la representación intermedia | Curiosidad avanzada |
| `axv emit-c archivo.axv -o salida.c` | Traduce a C23 | Ver el código C equivalente |
| `axv emit-llvm archivo.axv -o salida.ll` | Emite LLVM IR textual | Avanzado |
| `axv --version` / `axv --help` | Versión y ayuda | — |
| `axfmt` | Formateador de código | Ordenar la sangría |
| `axlint` | Analizador estático | Avisa de variables sin usar |
| `axpm` | Gestor de paquetes | Dependencias |

`axfmt`, `axlint` y `axpm` se compilan con `make all` en el proyecto y quedan en `build/bin/`.

### Traducir a C (o usarlo desde C++)

```bash
axv emit-c programa.axv -o programa.c
gcc -std=c2x -Iruntime/axiovar_rt programa.c build/libaxiovar_rt.a -lpthread -lm -ldl -o programa
```

Para usar código Axiovar desde C++, marca las funciones con `pub` y genera una librería:

```bash
axv build mi_lib.axv --static-lib --emit-header --emit-cpp-wrapper -o libmi.a
```

---

## 18. Chuleta rápida

```axiovar
// ---- variables ----
x := 5                     // inmutable, tipo inferido
mut y := 0                 // mutable
i32:z = 10                 // tipo explícito
const i32:MAX = 100        // constante

// ---- funciones ----
fn i32:suma(i32:a, i32:b) { return a + b }
fn void:main() { }

// ---- decisiones ----
if x > 3 { } elif x IS 3 { } else { }
if x > 3: return                         // forma corta

// ---- repeticiones ----
for i in 0..5 { }                        // 0..4
for i in 0..=5 { }                       // 0..5
while x > 0 { }
loop { break }

// ---- switch ----
switch x { 1 => a() , 2..5 => b() , _ => c() }

// ---- datos ----
struct P { f64:x, f64:y }
p := P{ x = 1.0, y = 2.0 }
enum E { A(i32), B }
mut i32[3]:arr = [1, 2, 3]
mut Vec<i32>:v = Vec.new()

// ---- errores ----
fn Result<i32, str>:f() { return ok(1) }     // o: return err("mensaje")
valor := f()?                                // solo dentro de otra función Result

// ---- memoria ----
p := alloc<i32>(4)
defer free(p)

// ---- salida ----
console.out("x={x}")                         // con salto de línea
console.raw("sin salto")
console.err("a stderr")

// ---- librerías ----
// import std.core  std.math  std.collections  std.fs
//        std.console  std.json  std.sqlite  std.time
```

---

## 19. Ejercicios

Resuélvelos en orden; cada uno usa lo aprendido en la sección indicada.

1. **Saludo personalizado** (secciones 2, 3 y 6): pide el nombre con `console.read_line()` y salúdalo con `console.out`.
2. **Tabla del 7** (sección 7): con un `for`, imprime `7 x 1 = 7` hasta `7 x 10 = 70`.
3. **¿Par o impar?** (secciones 5 y 8): escribe `fn bool:es_par(i32:n)` y pruébala con varios números. *Pista: `n % 2 IS 0`.*
4. **Calculadora segura** (secciones 8 y 11): `fn Result<i32, str>:dividir(i32:a, i32:b)` que devuelva `err("division por cero")` cuando `b` sea 0, y otra función que la use con `?`.
5. **Figuras** (sección 9): crea un `enum Figura { Cuadrado(f64), Circulo(f64) }` y una función que calcule el área con `switch`. Usa `math.PI` para el círculo.
6. **Contar palabras** (secciones 10 y 14): con `collections.split("uno dos tres", " ")`, recorre las partes e imprímelas una por línea.
7. **Diario** (sección 14.4): escribe un programa que cree `/tmp/diario.txt`, le agregue una línea con la hora (`std.time`) y muestre el contenido.
8. **Agenda con base de datos** (sección 14.7): crea una tabla `contactos(nombre TEXT, edad INTEGER)`, inserta tres filas y muéstralas.
9. **Cronómetro** (sección 14.8): mide cuánto tarda en sumarse un ciclo de 0 a 1 000 000 y muéstralo en milisegundos.
10. **Mini JSON** (sección 14.6): lee `{"nombre":"Ana","edad":30}` y muestra los dos campos.

---

*Guía generada a partir del código fuente del proyecto Axiovar y verificada compilando y ejecutando cada programa completo.*
