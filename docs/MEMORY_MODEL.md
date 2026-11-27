# Modelo de Memoria Híbrido (`MEMORY_MODEL.md`)

## 1. Categorías de recursos

- **Owned**: propietario único responsable de la liberación determinista.
- **Borrowed (`&T`)**: préstamo compartido no nulo, de solo lectura.
- **Mutable borrowed (`&mut T`)**: préstamo mutable exclusivo, no nulo.
- **Shared / Concurrent (`Mutex<T>`, `Channel<T>`)**: sincronización explícita POSIX `pthreads`.
- **Manual (`ptr<T>`, `alloc<T>(n)`, `free(p)`)**: memoria manual compatible con C ABI.
- **Static**: constantes y literales estáticos.

## 2. Reglas de contrato

1. `alloc<T>(n)` reserva `n` elementos inicializados a cero (`axv_alloc`) y devuelve `null` si falla.
2. `defer expr` ejecuta la acción en orden LIFO (inverso) al salir del ámbito, incluso antes de `return`, `break`, `continue` y propagación `?`.
3. Las referencias `&T` y `&mut T` no pueden devolver direcciones a variables locales (`O005`).
4. Las referencias `&mut T` exigen exclusividad frente a otros préstamos en la misma llamada (`O003`).
5. Los índices fuera de rango en `T[N]` y `Vec<T>` producen pánico controlado (`stderr`, código `101`).

## 3. Verificación estática y de runtime actual

- `compiler/ownership/ownership_checker.cpp` verifica estáticamente doble `free` (`O001`), uso después de `free` (`O002`), conflictos de exclusividad `&mut`/`&` (`O003`), retorno de referencia local (`O005`) y conflicto entre `free` explícito y `defer free` (`O006`), cubierto por `tests/ownership/test_ownership.cpp`.
- `make test-asan` valida el runtime con AddressSanitizer (`ASAN_OPTIONS=detect_leaks=0`) sobre operaciones de memoria, `Vec<T>`, UTF-8 y concurrencia `pthreads`.
