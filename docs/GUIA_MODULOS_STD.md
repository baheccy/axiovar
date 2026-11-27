# Guía Completa de los 8 Módulos Estándar de Axiovar (`GUIA_MODULOS_STD.md`)

Axiovar incluye **8 módulos estándar** oficiales bajo `std/`:

1. `std.core`
2. `std.math`
3. `std.collections`
4. `std.fs`
5. `std.console`
6. `std.json`
7. `std.sqlite`
8. `std.time`

> **Nota sobre `std.io`**: `import std.io` se rechaza deliberadamente en compilación (`M003`, bloqueo `ODR-003`) porque su funcionalidad vive separada entre `std.console` (terminal) y `std.fs` (archivos).

---

## Cómo funcionan los `import`

Al importar `import std.<nombre>`, el compilador registra automáticamente `<nombre>` como alias de espacio de nombres:

```axiovar
import std.math
import std.fs

fn void:main() {
    r := math.sqrt_f64(25.0)
    existe := fs.exists("datos.txt")
    console.out("r={r}, existe={existe}")
}
```

*(Si llamas a `axv` desde fuera de la carpeta del repositorio, asegúrate de tener definido `AXIOVAR_STD_DIR=/ruta/a/axiovar/std`).*

---

## 1. `std.core` — Cadenas UTF-8 y Pánico Controlado

Provee utilidades fundamentales sobre cadenas UTF-8 (`str`) y terminación controlada de emergencia.

### API pública (`core.*`)

| Símbolo | Firma | Descripción |
|---|---|---|
| `panic` | `core.panic(str:message) -> void` | Imprime `message` en `stderr` y aborta el proceso con código de salida `101`. |
| `str_byte_len` | `core.str_byte_len(str:s) -> usize` | Longitud de la cadena en bytes. |
| `str_char_len` | `core.str_char_len(str:s) -> usize` | Número de caracteres (puntos de código Unicode UTF-8). |
| `str_char_at` | `core.str_char_at(str:s, usize:idx) -> char` | Carácter Unicode en `idx` (pánico `101` si está fuera de rango). |
| `str_concat` | `core.str_concat(str:a, str:b) -> str` | Concatena `a` y `b` devolviendo un nuevo `str`. |
| `str_eq` | `core.str_eq(str:a, str:b) -> bool` | Compara igualdad exacta de contenido. |
| `str_cmp` | `core.str_cmp(str:a, str:b) -> i32` | Comparación lexicográfica (`-1`, `0`, `1`). |
| `str_find` | `core.str_find(str:haystack, str:needle) -> i64` | Posición en bytes de la primera coincidencia, o `-1` si no aparece. |
| `str_replace` | `core.str_replace(str:s, str:from, str:to) -> str` | Reemplaza todas las ocurrencias de `from` por `to`. |
| `str_substr` | `core.str_substr(str:s, usize:start, usize:len) -> str` | Subcadena desde el byte `start` con longitud `len` en bytes. |

### Ejemplo

```axiovar
import std.core

fn void:main() {
    texto := "hola mundo"
    n_bytes := core.str_byte_len(texto)
    n_chars := core.str_char_len(texto)
    pos := core.str_find(texto, "mundo")
    cambiado := core.str_replace(texto, "mundo", "axiovar")
    saludo := core.str_concat(cambiado, "!")
    trozo := core.str_substr(saludo, 0, 4)

    console.out("bytes={n_bytes}, chars={n_chars}, pos={pos}, res={saludo}, trozo={trozo}")
}
```

---

## 2. `std.math` — Constantes y Funciones Matemáticas

Incluye constantes de doble precisión (`f64`) y funciones aritméticas/trigonométricas enlazadas con `libm` (`-lm`).

### Constantes públicas

- `math.PI` = `3.14159265358979323846` (`f64`)
- `math.TAU` = `6.28318530717958647692` (`f64`)
- `math.E` = `2.71828182845904523536` (`f64`)

### Funciones públicas (`math.*`)

| Grupo | Funciones | Descripción |
|---|---|---|
| Enteros `i32`/`i64` | `abs_i32(x)`, `abs_i64(x)`, `min_i32(a, b)`, `max_i32(a, b)`, `clamp_i32(v, lo, hi)` | Valor absoluto, mínimo, máximo y acotación de rango `[lo, hi]`. |
| Flotantes `f64` | `abs_f64(x)`, `min_f64(a, b)`, `max_f64(a, b)` | Valor absoluto y extremos en `f64`. |
| Potencias y raíces | `sqrt_f64(x)`, `pow_f64(base, exp)` | Raíz cuadrada y potencia. |
| Trigonometría | `sin_f64(x)`, `cos_f64(x)` | Seno y coseno en radianes. |
| Redondeo | `floor_f64(x)`, `ceil_f64(x)`, `round_f64(x)` | Piso, techo y redondeo al entero más cercano (en `f64`). |

### Ejemplo

```axiovar
import std.math

fn void:main() {
    hip := math.sqrt_f64(math.pow_f64(3.0, 2.0) + math.pow_f64(4.0, 2.0))
    acotado := math.clamp_i32(150, 0, 100)
    area := math.PI * math.pow_f64(2.0, 2.0)
    console.out("hip={hip}, acotado={acotado}, area={area}")
}
```

---

## 3. `std.collections` — Vectores Dinámicos (`Vec<T>`) y Utilidades

Combina la estructura genérica `Vec<T>` integrada en el runtime con utilidades del módulo `std.collections`.

### Operaciones de `Vec<T>` integradas

- `mut Vec<T>:v = Vec.new()`: crea un vector dinámico vacío.
- `v.push(valor)`: añade un elemento al final.
- `v[i]`: acceso indexado con comprobación de límites (pánico `101` si `i` está fuera de rango).
- `v.free()` (recomendado con `defer v.free()`): libera la memoria del vector.
- *(Nota: aunque el runtime e IR soportan `v.len()`, el verificador semántico actual evalúa ese método como `void`, por lo que conviene llevar el tamaño en una variable `usize` explícita al pasarlo a funciones de `std.collections`).*

### Funciones públicas de `std.collections` (`collections.*`)

| Símbolo | Firma | Descripción |
|---|---|---|
| `split` | `collections.split(str:s, str:sep) -> Vec<str>` | Divide `s` usando el separador `sep` devolviendo un `Vec<str>`. |
| `sum_i32` | `collections.sum_i32(&Vec<i32>:xs, usize:len) -> i32` | Suma los primeros `len` elementos de un vector `i32`. |
| `contains_i32` | `collections.contains_i32(&Vec<i32>:xs, usize:len, i32:target) -> bool` | Indica si `target` está en `xs[0..len]`. |
| `index_of_i32` | `collections.index_of_i32(&Vec<i32>:xs, usize:len, i32:target) -> i64` | Devuelve el índice de `target` o `-1` si no existe. |

### Ejemplo

```axiovar
import std.collections

fn void:main() {
    mut Vec<i32>:nums = Vec.new()
    defer nums.free()
    nums.push(10)
    nums.push(20)
    nums.push(30)

    usize:n = 3
    suma := collections.sum_i32(&nums, n)
    idx := collections.index_of_i32(&nums, n, 20)
    hay := collections.contains_i32(&nums, n, 99)

    partes := collections.split("uno,dos,tres", ",")
    p1 := partes[1]
    console.out("suma={suma}, idx={idx}, hay99={hay}, p1={p1}")
}
```

---

## 4. `std.fs` — Archivos y Rutas POSIX

Proporciona operaciones directas sobre archivos en disco y construcción de rutas.

### API pública (`fs.*`)

| Símbolo | Firma | Descripción |
|---|---|---|
| `exists` | `fs.exists(str:path) -> bool` | Verifica si existe la ruta (`stat`). |
| `read_file` | `fs.read_file(str:path) -> Result<str, str>` | Lee todo el archivo en un `str` o devuelve `err(...)`. |
| `write_file` | `fs.write_file(str:path, str:content) -> Result<bool, str>` | Crea o sobrescribe el archivo con `content`. |
| `remove` | `fs.remove(str:path) -> bool` | Elimina un archivo (`unlink`). |
| `mkdir` | `fs.mkdir(str:path) -> bool` | Crea un directorio (`0755`). |
| `size` | `fs.size(str:path) -> i64` | Tamaño en bytes, o `-1` si no existe/falla. |
| `path_join` | `fs.path_join(str:a, str:b) -> str` | Une dos segmentos de ruta agregando `/` cuando hace falta. |

### Ejemplo (crear, leer, editar y borrar)

```axiovar
import std.fs
import std.core

fn Result<bool, str>:demo_archivos() {
    fs.mkdir("/tmp/mi_dir_axv")
    ruta := fs.path_join("/tmp/mi_dir_axv", "nota.txt")

    fs.write_file(ruta, "hola mundo\n")?
    contenido := fs.read_file(ruta)?
    editado := core.str_replace(contenido, "mundo", "axiovar")
    fs.write_file(ruta, core.str_concat(editado, "linea extra\n"))?

    final := fs.read_file(ruta)?
    tam := fs.size(ruta)
    console.out("bytes={tam}\n{final}")

    fs.remove(ruta)
    return ok(true)
}

fn void:main() {
    _ := demo_archivos()
}
```

---

## 5. `std.console` — Entrada y Salida de Terminal

Axiovar incorpora `console.out`, `console.raw`, `console.err`, `console.input()` y `console.readkey()` como primitivas del lenguaje. El módulo `std.console` añade funciones estándar con nombres explícitos para usar mediante `import std.console`.

### API pública (`console.*` del módulo `std.console`)

| Símbolo | Firma | Descripción |
|---|---|---|
| `println` | `console.println(str:s) -> void` | Imprime `s` en `stdout` con salto de línea. |
| `print` | `console.print(str:s) -> void` | Imprime `s` en `stdout` sin salto de línea (hace `fflush`). |
| `eprintln` | `console.eprintln(str:s) -> void` | Imprime `s` en `stderr` con salto de línea. |
| `read_line` | `console.read_line() -> str` | Lee una línea completa desde `stdin` (sin el `\n` final). |
| `read_key` | `console.read_key() -> char` | Lee una tecla/carácter inmediato en modo *raw* sin esperar `Enter`. |

> **Nota sobre interpolación `{expr}`**: la interpolación automática funciona **directamente** dentro de las primitivas `console.out("...")`, `console.raw("...")` y `console.err("...")`. Si llamas a `console.println(s)`, pasa una variable `str` o literal sin `{expr}`.

### Ejemplo

```axiovar
import std.console

fn void:main() {
    console.print("Escribe tu nombre: ")
    nombre := console.read_line()
    console.println("Bienvenido:")
    console.out("Hola, {nombre}!")
}
```

---

## 6. `std.json` — Parseo, Consulta y Serialización JSON

Implementa un parser y serializador JSON nativo en `axiovar_rt`. Maneja nodos dinámicos mediante punteros opacos `ptr<void>` que deben liberarse con `json.release(root)`.

### Códigos de tipo devueltos por `json.kind(v)`

- `0` -> `null`
- `1` -> `bool`
- `2` -> `number` (`f64`)
- `3` -> `string` (`str`)
- `4` -> `array`
- `5` -> `object`

### API pública (`json.*`)

| Símbolo | Firma | Descripción |
|---|---|---|
| `parse` | `json.parse(str:input) -> Result<ptr<void>, str>` | Parsea JSON o devuelve `err(mensaje)`. |
| `release` | `json.release(ptr<void>:v) -> void` | Libera recursivamente el árbol JSON raíz (usar con `defer`). |
| `kind` | `json.kind(ptr<void>:v) -> i32` | Devuelve el tipo del nodo (`0..5`). |
| `as_bool` | `json.as_bool(ptr<void>:v) -> bool` | Extrae valor booleano. |
| `as_number` | `json.as_number(ptr<void>:v) -> f64` | Extrae número en `f64`. |
| `as_string` | `json.as_string(ptr<void>:v) -> str` | Extrae cadena `str`. |
| `array_len` | `json.array_len(ptr<void>:v) -> u64` | Longitud de un arreglo JSON. |
| `array_get` | `json.array_get(ptr<void>:v, u64:idx) -> ptr<void>` | Elemento `idx` del arreglo (o `null`). |
| `object_get` | `json.object_get(ptr<void>:v, str:key) -> ptr<void>` | Valor asociado a `key` en un objeto (o `null`). |
| `stringify` | `json.stringify(ptr<void>:v) -> str` | Serializa un valor JSON de vuelta a `str`. |

> **Recuerda**: en cadenas literales fuera de `console.*`, las llaves `{` y `}` deben escribirse escapadas como `{{` y `}}`. Si el JSON viene de un archivo con `fs.read_file(...)`, no hace falta ningún escape manual.

### Ejemplo

```axiovar
import std.json

fn Result<bool, str>:leer_json() {
    raw := "{{\"lang\":\"Axiovar\",\"ver\":3,\"tags\":[\"c23\",\"rt\"]}}"
    root := json.parse(raw)?
    defer json.release(root)

    lang := json.as_string(json.object_get(root, "lang"))
    ver := json.as_number(json.object_get(root, "ver"))
    tags := json.object_get(root, "tags")
    n_tags := json.array_len(tags)
    primero := json.as_string(json.array_get(tags, 0))
    serializado := json.stringify(root)

    console.out("lang={lang}, ver={ver}, tags={n_tags}, tag0={primero}")
    console.out("json={serializado}")
    return ok(true)
}

fn void:main() {
    _ := leer_json()
}
```

---

## 7. `std.sqlite` — Base de Datos SQLite

Conecta con `libsqlite3.so.0` mediante carga dinámica (`dlopen`), permitiendo bases de datos en archivo o `:memory:` con sentencias preparadas seguras frente a inyección SQL.

### API pública (`sqlite.*`)

| Símbolo | Firma | Descripción |
|---|---|---|
| `open` | `sqlite.open(str:path) -> Result<ptr<void>, str>` | Abre base de datos (`":memory:"` o ruta en disco). |
| `close` | `sqlite.close(ptr<void>:db) -> void` | Cierra la conexión (usar con `defer`). |
| `exec` | `sqlite.exec(ptr<void>:db, str:sql) -> Result<bool, str>` | Ejecuta sentencias DDL/DML directas. |
| `prepare` | `sqlite.prepare(ptr<void>:db, str:sql) -> Result<ptr<void>, str>` | Prepara una consulta parametrizada (`?`). |
| `bind_int` | `sqlite.bind_int(ptr<void>:st, i32:index, i64:val) -> bool` | Enlaza parámetro entero (**índice basado en `1`**). |
| `bind_text` | `sqlite.bind_text(ptr<void>:st, i32:index, str:val) -> bool` | Enlaza parámetro de texto (**índice basado en `1`**). |
| `step` | `sqlite.step(ptr<void>:st) -> i32` | Avanza consulta: `1` = fila disponible, `0` = terminado, `-1` = error. |
| `col_int` | `sqlite.col_int(ptr<void>:st, i32:col) -> i64` | Lee columna entera (**índice basado en `0`**). |
| `col_text` | `sqlite.col_text(ptr<void>:st, i32:col) -> str` | Lee columna de texto (**índice basado en `0`**). |
| `finalize` | `sqlite.finalize(ptr<void>:st) -> void` | Libera la sentencia preparada (usar con `defer`). |

### Ejemplo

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
    _ := demo_db()
}
```

---

## 8. `std.time` — Reloj, Pausas y Formato UTC

Ofrece marcas de tiempo de alta resolución (`CLOCK_REALTIME`), pausas en milisegundos y formateo ISO-8601 UTC.

### API pública (`time.*`)

| Símbolo | Firma | Descripción |
|---|---|---|
| `now_ms` | `time.now_ms() -> i64` | Época UNIX actual en milisegundos. |
| `now_ns` | `time.now_ns() -> i64` | Época UNIX actual en nanosegundos. |
| `sleep_ms` | `time.sleep_ms(i64:ms) -> void` | Pausa el hilo actual `ms` milisegundos. |
| `format_utc` | `time.format_utc(i64:epoch_ms) -> str` | Formatea un timestamp en ms a ISO-8601 UTC (`YYYY-MM-DDTHH:MM:SSZ`). |
| `elapsed_ms` | `time.elapsed_ms(i64:start_ms) -> i64` | Milisegundos transcurridos desde `start_ms`. |

### Ejemplo

```axiovar
import std.time

fn void:main() {
    inicio := time.now_ms()
    utc := time.format_utc(inicio)
    time.sleep_ms(25)
    transcurrido := time.elapsed_ms(inicio)
    ns := time.now_ns()

    console.out("UTC={utc}, elapsed={transcurrido}ms, ns={ns}")
}
```
