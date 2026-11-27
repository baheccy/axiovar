# Guía de Aprendizaje y Uso de Axiovar (`GUIA_APRENDIZAJE.md`)

Esta guía explica qué hace Axiovar, cómo aprender su sintaxis paso a paso con ejemplos reales del compilador actual y cómo usar sus opciones de compilación, transpilación a C23, emisión de LLVM IR e interoperabilidad con C y C++23.

---

## 1. ¿Qué es Axiovar y qué hace el compilador?

**Axiovar** es un lenguaje compilado de sistemas y propósito general diseñado alrededor de tres ideas centrales:

1. **Predecibilidad numérica total**: los enteros tienen ancho explícito (`i4..i1024`, `u4..u1024`, `usize`, `isize`), aritmética modular (*wrap-around*), división segura (`x / 0 == 0`, `x % 0 == x`, `MIN / -1 == MIN`) y funciones `safe.{add,sub,mul,div,rem,cast}` que devuelven `Result<T, E>` cuando quieres detectar desbordamientos.
2. **Seguridad de memoria sin recolector de basura**: inmutabilidad por defecto (`mut` explícito), verificación estática de *ownership* y préstamos (`&T`, `&mut T`, reglas `O001`..`O006`), `defer` determinista en orden LIFO, `alloc<T>(n)`/`free` y comprobación en tiempo de ejecución de acceso fuera de límites (aborto controlado con código de salida `101`).
3. **Legibilidad flexible y errores explícitos**: tres formas equivalentes para operadores lógicos y de igualdad (`!`/`NOT`/`not`, `&&`/`AND`/`and`, `||`/`OR`/`or`, `==`/`IS`/`is`, `!=`/`DIFFERENT`/`different`), sin excepciones (`Result<T, E>`, `Option<T>`, operador `?`) y concurrencia mediante hilos POSIX (`spawn`, `Task<T>`, `Mutex<T>`, `Channel<T>`).

### Qué hace internamente el compilador `axv`

Cuando ejecutas `axv` sobre un archivo `.axv`, ejecuta una tubería en etapas:

1. **Lexer (`axv lex`)**: convierte el código fuente en tokens validando escapes, literales y conservando la variante exacta de operador usada.
2. **Parser (`axv parse`)**: construye el AST respetando los 13 niveles de precedencia.
3. **Resolvedor de módulos, Semántica y Ownership (`axv check`)**: carga imports `std.*` o locales, comprueba tipos/conversiones y valida *ownership*/*borrowing*.
4. **IR propia y Optimizador (`axv ir`)**: baja el AST a una representación intermedia tipada, monomorfiza genéricos, inserta `defer` en orden LIFO y aplica *constant folding* + DCE.
5. **Backends de salida**:
   - **C23 (`axv emit-c` / `axv build` / `axv run`)**: transpila la IR a código C estándar (`-std=c2x`) y lo enlaza con el runtime propio `libaxiovar_rt.a`.
   - **LLVM IR (`axv emit-llvm`)**: emite un archivo textual `.ll`.

---

## 2. Compilar el toolchain y ejecutar tu primer programa

Desde el directorio `axiovar/`:

```bash
# Compilar compilador, runtime y herramientas (axv, axfmt, axlint, axpm, axiovar-lsp)
make all

# Ejecutar todas las suites de prueba + ejemplos + stdlib
make test

# Verificar runtime con AddressSanitizer
make test-asan
```

Para ejecutar directamente un archivo `.axv`:

```bash
./build/bin/axv run examples/hello.axv
```

Para compilar a un binario nativo persistente:

```bash
./build/bin/axv build examples/hello.axv -o /tmp/hello
/tmp/hello
```

---

## 3. Aprender Axiovar paso a paso

### 3.1 Estructura mínima, variables e inmutabilidad

El punto de entrada es `fn void:main()`. Las variables son **inmutables por defecto**; usa `mut` cuando necesites modificarlas:

```axiovar
fn void:main() {
    // Inferencia local (inmutable)
    nombre := "Axiovar"
    edad := 20

    // Declaración con tipo explícito: tipo:nombre = valor
    i32:limite = 100

    // Variable mutable
    mut contador := 0
    contador += 1

    console.out("Hola {nombre}, contador = {contador}")
}
```

> **Regla importante de consola**: la interpolación `{expr}` **solo** es válida en `console.out(...)`, `console.raw(...)` y `console.err(...)`. En cualquier otro string del programa, si quieres llaves literales debes escaparlas como `{{` y `}}`.

---

### 3.2 Tipos numéricos, conversiones y aritmética segura

- **Enteros**: `i4..i1024` (con signo), `u4..u1024` (sin signo), `isize`, `usize`.
- **Flotantes**: `f4` (E2M1), `f8` (E5M2), `f16..f1024` (en runtime `f32`/`f64`). No existe `unsigned` para flotantes (`unsigned f32` es error de compilación).
- **Reglas estrictas de tipos**:
  - No se permite mezclar `signed` y `unsigned` en expresiones binarias ni convertir `bool` (ni siquiera usando `as`).
  - Las conversiones explícitas usan `as` (`3.9 as i32` satura al rango entero; `NaN as i32` produce `0`).

```axiovar
fn Result<i8, str>:calculo_seguro() {
    // Si hay overflow, safe.add devuelve err(...) y '?' propaga el error
    suma := safe.add(100, 20)?
    return ok(suma)
}

fn void:main() {
    i8:wrap = 127 + 1      // -128 (wrap-around determinista)
    i32:div0 = 42 / 0      // 0 (sin crash)
    i32:mod0 = 42 % 0      // 42
    console.out("wrap={wrap}, div0={div0}, mod0={mod0}")
}
```

---

### 3.3 Operadores en tres formas equivalentes

Axiovar permite elegir entre escritura simbólica, en MAYÚSCULAS o en minúsculas (incluso combinadas), y `axfmt` respeta la forma que hayas escrito:

| Significado | Simbólica | Mayúsculas | Minúsculas |
|---|---|---|---|
| Negación lógica | `!` | `NOT` | `not` |
| Y lógico | `&&` | `AND` | `and` |
| O lógico | `||` | `OR` | `or` |
| Igualdad | `==` | `IS` | `is` |
| Desigualdad | `!=` | `DIFFERENT` | `different` |

```axiovar
fn void:main() {
    a := true
    b := false

    if a AND !b and (10 DIFFERENT 20) {
        console.out("todas las formas son válidas")
    }
}
```

Además, puedes omitir `;` al final de línea (se termina por salto de línea si la expresión está completa) o separar múltiples sentencias en una misma línea con `;`:

```axiovar
p := 1; q := 2
```

---

### 3.4 Control de flujo (`if`, `for`, `while`, `loop`, `switch`)

Los condicionales permiten forma de bloque `{ ... }` o forma corta con `:`:

```axiovar
fn i32:mayor(i32:a, i32:b) {
    if a > b: return a
    elif b > a: return b
    else: return a
}

fn void:main() {
    // Rango exclusivo 0..5 y rango inclusivo 0..=5
    for i in 0..5 {
        console.out("exclusivo: {i}")
    }
    for i32:j in 0..=5 {
        console.out("inclusivo: {j}")
    }

    mut x := 3
    while x > 0 {
        x -= 1
    }

    loop {
        if x IS 0: break
    }

    nombre := "pedro"
    switch nombre {
        "pedro" => console.out("hola pedro")
        "santiago", "juan" => {
            console.out("hola!")
        }
        _ => console.out("otro")
    }
}
```

---

### 3.5 `struct`, `enum`, `trait`, `impl` y genéricos

```axiovar
struct Punto {
    f32:x,
    f32:y
}

trait Imprimible {
    fn str:texto(&self)
}

impl Imprimible for Punto {
    fn str:texto(&self) {
        return "punto"
    }
}

enum Forma {
    Circulo(f32),
    Rect(f32, f32),
    Nada
}

fn T:maximo<T: Ord>(T:a, T:b) {
    if a > b: return a
    return b
}

fn void:main() {
    p := Punto{ x = 1.0, y = 2.0 }
    f := Circulo(2.5)

    switch f {
        Circulo(r) => console.out("radio = {r}")
        Rect(w, h) => console.out("rect = {w} x {h}")
        Nada => console.out("nada")
    }

    console.out("max={maximo(12, 45)}")
}
```

---

### 3.6 Errores (`Result`, `?`), memoria (`alloc`, `free`, `defer`) y préstamos

- **Errores explícitos**: usa `Result<T, E>` con `ok(valor)`, `err(error)` y propagación `?`.
- **Préstamos (`&T`, `&mut T`)**: puedes tener múltiples préstamos inmutables o un único préstamo mutable, verificados en compilación (`O001`..`O006`).
- **`defer`**: garantiza limpieza en orden inverso (LIFO) al salir del ámbito.

```axiovar
fn Result<i32, str>:dividir(i32:a, i32:b) {
    if b IS 0: return err("division por cero")
    return ok(a / b)
}

fn void:incrementar(&mut i32:n) {
    n += 1
}

fn void:main() {
    mut c := 0
    incrementar(&mut c)

    ptr<i32>:buf = alloc<i32>(10)
    if buf IS null {
        return
    }
    defer free(buf)
    buf[0] = 42

    res := dividir(10, 2)
    console.out("c={c}, buf0={buf[0]}")
}
```

---

### 3.7 Concurrencia (`spawn`, `Task<T>`, `Mutex<T>`, `Channel<T>`)

```axiovar
fn void:main() {
    m := Mutex.new(0)
    defer m.free()

    Task<i32>:t = spawn {
        return 1 + 1
    }
    r := t.join()

    ch := Channel.new()
    defer ch.free()
    spawn {
        ch.send(5)
    }
    v := ch.recv()

    m.lock()
    defer m.unlock()

    console.out("r = {r}, v = {v}")
}
```

---

### 3.8 Biblioteca estándar (`import std.*`)

Están implementados los **8 módulos** definidos por la arquitectura actual:
- `std.core`
- `std.math`
- `std.collections` (`Vec<T>`, `Map`)
- `std.fs` (lectura/escritura de archivos)
- `std.console` (`out`, `raw`, `err`, `input`, `readkey`)
- `std.json` (parseo y consulta)
- `std.sqlite` (acceso a SQLite vía `libsqlite3.so.0`)
- `std.time` (marcas temporales y pausa)

*(Nota: `import std.io` es rechazado deliberadamente por el compilador mientras siga pendiente la decisión `ODR-003`).*

---

## 4. ¿Cómo transpilar a otros lenguajes o integrarlo con C / C++?

Es importante ser preciso sobre **qué opciones de salida existen realmente** en `axv`:

| Objetivo | Comando / Flags | Qué genera | Estado |
|---|---|---|---|
| **Transpilar a C23** | `axv emit-c archivo.axv -o salida.c` | Código fuente C23 (`-std=c2x`) equivalente | Completo |
| **Emitir LLVM IR textual** | `axv emit-llvm archivo.axv -o salida.ll` | Representación intermedia `.ll` (`x86_64`) | Emisión `.ll` implementada (`llc`/`clang` no incluidos en este contenedor) |
| **Biblioteca + bindings C/C++** | `axv build lib.axv --static-lib --emit-header --emit-cpp-wrapper -o libmi.a` | `.a` (o `.so` con `--shared-lib`), cabecera C `.h` y wrapper C++23 `.hpp` | Completo |
| **Otros lenguajes** (Python, Rust, JS, etc.) | — | No existe backend hacia esos lenguajes | No implementado |

### 4.1 Transpilar a C23 y compilar manualmente con GCC

Si quieres inspeccionar, modificar o integrar el código C23 generado por Axiovar:

```bash
cd axiovar

# 1. Transpilar programa.axv -> /tmp/programa.c
./build/bin/axv emit-c examples/hello.axv -o /tmp/programa.c

# 2. Compilar manualmente el C generado enlazando con el runtime de Axiovar
gcc -std=c2x -O2 -Iruntime/axiovar_rt /tmp/programa.c build/libaxiovar_rt.a -lpthread -lm -ldl -o /tmp/programa

# 3. Ejecutar
/tmp/programa
```

También puedes omitir `-o` (`./build/bin/axv emit-c examples/hello.axv`) para imprimir el código C23 directamente en consola.

### 4.2 Exportar una librería Axiovar para usarla desde C23 o C++23

Marca con `pub fn` las funciones que quieras exponer en `mi_lib.axv`:

```axiovar
pub fn i32:axv_suma(i32:a, i32:b) {
    return a + b
}

pub fn str:axv_saludo() {
    return "hola desde axiovar"
}
```

Genera la librería estática `.a` (o `.so`), la cabecera C (`.h`) y el wrapper C++23 (`.hpp`):

```bash
./build/bin/axv build mi_lib.axv --static-lib --emit-header --emit-cpp-wrapper -o /tmp/libmylib.a
```

Esto crea `/tmp/libmylib.a`, `/tmp/libmylib.h` y `/tmp/libmylib.hpp`:

- **Uso desde C23 (`caller.c`)**:
  ```c
  #include "libmylib.h"
  #include <stdio.h>

  int main(void) {
      printf("suma = %d\n", axv_suma(20, 22));
      axv_str s = axv_saludo();
      printf("%s\n", s.data);
      return 0;
  }
  ```
  Compilar con:
  ```bash
  gcc -std=c2x -I/tmp -Iruntime/axiovar_rt caller.c /tmp/libmylib.a build/libaxiovar_rt.a -lpthread -lm -ldl -o /tmp/c_caller
  ```

- **Uso desde C++23 (`caller.cpp`)**:
  ```cpp
  #include "libmylib.hpp"
  #include <iostream>

  int main() {
      std::cout << axiovar_ffi::axv_suma(100, 23) << "\n";
      std::cout << axiovar_ffi::axv_saludo() << "\n";
      return 0;
  }
  ```
  Compilar con:
  ```bash
  g++ -std=c++23 -I/tmp -Iruntime/axiovar_rt caller.cpp /tmp/libmylib.a build/libaxiovar_rt.a -lpthread -lm -ldl -o /tmp/cpp_caller
  ```

Si prefieres biblioteca dinámica, sustituye `--static-lib -o /tmp/libmylib.a` por `--shared-lib -o /tmp/libmylib.so`.

### 4.3 Emitir LLVM IR (`.ll`)

```bash
./build/bin/axv emit-llvm examples/operators.axv -o /tmp/operators.ll
```

El archivo `.ll` contiene la representación LLVM IR textual lista para inspección o para bajarse a código máquina en entornos externos que dispongan de `llc` o `clang`.

---

## 5. Herramientas complementarias (`axfmt`, `axlint`, `axpm`, `axiovar-lsp`)

- **Formateador (`axfmt`)**:
  ```bash
  ./build/bin/axfmt --check archivo.axv   # verifica estilo sin modificar
  ./build/bin/axfmt -w archivo.axv        # formatea in-place preservando !/NOT/not
  ```
- **Linter (`axlint`)**:
  ```bash
  ./build/bin/axlint archivo.axv          # detecta L001 (sin usar) y L002 (mut innecesario)
  ```
- **Gestor de paquetes (`axpm`)**:
  ```bash
  ./build/bin/axpm init mi_proyecto       # crea axiovar.toml, src/main.axv y tests/
  ./build/bin/axpm add dep --path ../dep --ver "^0.1.0"
  ./build/bin/axpm resolve                # genera axiovar.lock
  ./build/bin/axpm build                  # compila target/mi_proyecto
  ./build/bin/axpm test                   # ejecuta tests/*.axv
  ```
- **Servidor LSP (`axiovar-lsp`)**: responde mensajes JSON-RPC 2.0 sobre `stdin`/`stdout` para editores compatibles.
