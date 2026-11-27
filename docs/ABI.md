# Interfaz Binaria de Aplicación (`ABI.md`)

## 1. Frontera principal

- La frontera de interoperabilidad inicial es el **ABI de C** en Linux x86_64 (System V AMD64 ABI).
- Las funciones declaradas con `extern "C" fn ...` siguen la convención de llamada C sin name mangling.
- Los tipos `usize` e `isize` coinciden con el ancho de puntero del target (`64` bits en Linux x86_64).

## 2. Mapeo de tipos al ABI C23 (Diseño para Fase 4/6)

- `i8..i64`, `u8..u64` -> `int8_t..int64_t`, `uint8_t..uint64_t`.
- `i4`, `u4`, `i128..i1024`, `u128..u1024` -> representaciones explícitas de ancho fijo en `axiovar_rt` (o `_BitInt(N)` cuando la toolchain C23 lo soporte hasta ese ancho).
- `f4`, `f8` -> almacenamiento compacto (`uint8_t`) con aritmética emulada vía `float` (`f32`).
- `ptr<T>` -> `T*`.
- `&T` / `&mut T` -> punteros no nulos `const T*` / `T*` con invariantes verificadas en frontend.
- `str` -> estructura runtime UTF-8 (`axv_str`: puntero + longitud en bytes).
