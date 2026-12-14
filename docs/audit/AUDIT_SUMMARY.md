# Resumen de Auditoría Funcional y Técnica — OmniTube 5 (`v0.7.0-rc1`)

- **Fecha**: 2026-12-14 | **Rama**: `develop` | **Base de recuperación preservada**: `v0.5.0` (`e41d862`)
- **Cobertura sobre requisitos aplicables (`20` ítems en `REQUIREMENTS_MATRIX.md`)**:
  - **Verificados íntegramente (automatizados / hardware local)**: `12 / 20`
  - **Verificados offline con validación física/auditiva humana pendiente (`UMC204HD`, guitarra real, escucha humana)**: `8 / 20`
  - **Fallidos / rotos**: `0 / 20`
  - **Diferidos por alcance (`NX-09..12`)**: `4` (no contabilizados como fallo)
- **Defectos detectados y resueltos durante la auditoría**:
  - **[P1 RESUELTO] Staging de `ai_worker/ai_worker.py` en empaquetado e instalador**: `scripts/build.ps1`, `scripts/package.ps1` y `scripts/install.ps1` no copiaban `ai_worker/` ni `scripts/setup-local-ai.ps1` al destino instalado. Corregido y verificado mediante prueba E2E aislada `0.5.0 -> 0.7.0-rc1` (`ai_worker.py: True`, `setup-local-ai.ps1: True`, `rollback/0.5.0` creado).
  - **[P2 REGISTRADO] Arranque frío/caliente (`2474 ms` mediana vs `1606 ms` en `v0.5.0`)**: causado por la llamada síncrona inicial a `probeHostHardwareBasic()` (`nvidia-smi.exe`) en el constructor de `SettingsComponent`. No bloquea `v0.7.0-rc1`; queda registrado para diferir la sonda GPU al abrir la pestaña `Ajustes -> IA Local`.
- **Estado de puerta de release**:
  - **P0 abiertos**: `0` | **P1 abiertos**: `0`
  - **Clasificación honesta**: **`CANDIDATA LOCAL (v0.7.0-rc1)`** — lista para pruebas físicas/auditivas del usuario; **NO** declarada estable ni publicada en GitHub Releases sin validación física y aprobación explícita.
