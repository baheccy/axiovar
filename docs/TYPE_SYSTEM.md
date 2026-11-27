# Sistema de Tipos de Axiovar (`TYPE_SYSTEM.md`)

## 1. Categorías de tipos

- **Enteros con signo**: `i4`, `i8`, `i16`, `i32`, `i64`, `i128`, `i256`, `i512`, `i1024`, `isize`.
- **Enteros sin signo**: `u4`, `u8`, `u16`, `u32`, `u64`, `u128`, `u256`, `u512`, `u1024`, `usize`.
- **Flotantes**: `f4`, `f8`, `f16`, `f32`, `f64`, `f128`, `f256`, `f512`, `f1024`.
- **Primitivos adicionales**: `bool`, `char` (Unicode 32 bits), `str` (UTF-8), `void`.
- **Compuestos y punteros**: `ptr<T>`, `&T`, `&mut T`, `T[N]`, `Vec<T>`, `struct`, `enum`.
- **Errores y concurrencia**: `Result<T, E>`, `Option<T>`, `Task<T>`, `Mutex<T>`, `Channel<T>`.

## 2. Reglas de compatibilidad y conversión (Sección 4.17 y 7)

1. Ensanchar enteros del mismo signo (`i8 -> i32`, `u8 -> u64`): implícito y exacto.
2. Estrechar enteros: wrap-around modular (permitido en inicialización/asignación tipada o `as T`).
3. Mezclar enteros `signed` y `unsigned` en una operación binaria: **error de compilación**.
4. `as T`: conversión explícita entre tipos numéricos (y punteros según reglas de FFI).
5. `bool` **nunca** se convierte a otro tipo ni desde otro tipo, ni siquiera mediante `as`.
6. Ensanchar flotantes (`f32 -> f64`) o entero a flotante: implícito (entero a float redondea al más cercano representable).
7. Float-to-int: requiere `as T`, satura fuera de rango y `NaN` produce `0`.
8. No se permiten conversiones ambiguas.

## 3. Genéricos y Traits

- Los parámetros genéricos `<T: TraitA + TraitB>` se monomorfizan estáticamente en compilación.
- Los traits soportan despacho estático (`impl Trait for Struct`) y, sujeto a definición formal de sintaxis en `GRAMMAR.md` (ODR-004), despacho dinámico con `dyn`.
