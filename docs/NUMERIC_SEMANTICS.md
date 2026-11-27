# Semántica Numérica de Axiovar (`NUMERIC_SEMANTICS.md`)

La semántica numérica es idéntica en todos los backends y no depende del comportamiento indefinido del compilador anfitrión (C++23 o C23).

## 1. Tipos enteros

- Con signo: `i4`, `i8`, `i16`, `i32`, `i64`, `i128`, `i256`, `i512`, `i1024`, `isize`.
- Sin signo: `u4`, `u8`, `u16`, `u32`, `u64`, `u128`, `u256`, `u512`, `u1024`, `usize`.
- `uN` es alias de `unsigned iN`. `signed` es redundante.

## 2. Overflow modular (wrap-around)

Para cualquier entero de $N$ bits ($M = 2^N$):

$$R(x) = x \bmod 2^N$$

- Para enteros sin signo: el valor es $R(x) \in [0, 2^N - 1]$.
- Para enteros con signo (complemento a dos):

$$S(R) = \begin{cases} R & \text{si } R < 2^{N-1} \\ R - 2^N & \text{si } R \ge 2^{N-1} \end{cases}$$

Se aplica a suma, resta, multiplicación, negación unaria, operadores compuestos y conversiones narrowing.

## 3. División y módulo

- `x / 0 == 0`
- `x % 0 == x`
- `MIN / -1 == MIN` (para enteros con signo en complemento a dos)
- La división con signo trunca hacia cero; el módulo conserva el signo del dividendo salvo cuando el divisor es `0`.

## 4. Operaciones seguras (`safe.*`)

Complementan (sin sustituir) a los operadores aritméticos mediante `Result<T, E>`:
`safe.add`, `safe.sub`, `safe.mul`, `safe.div`, `safe.rem`, `safe.cast`.

## 5. Flotantes y minifloats

- Tipos: `f4`, `f8`, `f16`, `f32`, `f64`, `f128`, `f256`, `f512`, `f1024`.
- `unsigned` está prohibido en tipos flotantes.
- `f4` (E2M1) y `f8` (E5M2): las operaciones se promueven a `f32`, se ejecutan en IEEE 754 y se redondean al formato destino usando **round-to-nearest, ties-to-even**.
- Conversión float-to-int: saturación al mínimo/máximo del tipo entero destino; `NaN` produce `0`.
- Conversión int-to-float: redondeo al valor representable más cercano.
