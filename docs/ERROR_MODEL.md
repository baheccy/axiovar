# Modelo de Errores (`ERROR_MODEL.md`)

Axiovar no posee excepciones tradicionales (`try`/`catch`/`throw`).

## 1. Tipos de error del lenguaje

- `Result<T, E>`: construido con `ok(valor)` y `err(error)`.
- `Option<T>`: valor opcional (`Some`/`None` o `null` según tipo).
- Propagación explícita mediante el operador postfijo `?` dentro de funciones que devuelven `Result<..., E>` u `Option<...>`.

## 2. Taxonomía de errores

1. **Error de compilación**: diagnósticos léxicos, sintácticos, de tipos o de ownership con archivo, línea, columna y contexto fuente.
2. **Error recuperable de biblioteca/SO**: devuelto explícitamente como `Result<T, E>`.
3. **Pánico controlado**: violación de invariantes en tiempo de ejecución (p. ej. índice fuera de rango en `T[N]` o `Vec<T>`). Imprime diagnóstico en `stderr` y termina con código de salida `101`.
