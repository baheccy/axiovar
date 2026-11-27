# Administrador de Paquetes (`PACKAGE_MANAGER.md`)

El administrador `axpm` (`tools/axpm/main.cpp` + `compiler/packages/manifest.{hpp,cpp}`) gestiona manifiestos y resolución reproducible de dependencias locales y de sistema.

## Manifiesto `axiovar.toml` y Lockfile `axiovar.lock`

- `axiovar.toml`: declara `[package]` (`name`, `version`, `entry`) y `[dependencies]` (`version`, `path`, `system_lib`).
- `axiovar.lock`: registra paquete resuelto, versión, origen (`path:...` o `system`) y digest FNV-1a de integridad.
- Restricciones SemVer soportadas (`SemVer::satisfies`): `^`, `~`, `>=`, `<=`, `=`, `*` y versión exacta.

## Comandos implementados

- `axpm init [nombre]`: crea estructura `src/main.axv`, `tests/` y `axiovar.toml`.
- `axpm add <dep> [--path <ruta>] [--ver <semver>] [--system-lib <lib>]`: registra dependencia en `axiovar.toml`.
- `axpm resolve`: valida restricciones SemVer de dependencias locales leyendo su `axiovar.toml` y genera `axiovar.lock`.
- `axpm build [-o <salida>]`: ejecuta `resolve` e invoca `axv build <entry> -o <salida>`.
- `axpm test`: ejecuta todos los archivos `tests/*.axv` mediante `axv run`.

## Alcance en este entorno

- **Implementado y verificado**: paquetes locales por ruta (`--path`), bibliotecas del sistema (`--system-lib`), validación SemVer y generación/validación de `axiovar.lock` (`test_integration`).
- **Fuera de alcance en entorno offline**: descarga remota de registros/git por red.

**Estado actual**: `INTEGRATED` (paquetes locales/sistema y lockfile reproducibles).
