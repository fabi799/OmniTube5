# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-07
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Ramas y punto de recuperación**:
  - `pre-redesign-backup` conservada intacta en `dd434c7` (punto de recuperación previo al rediseño).
  - `redesign/pro-ui` y `main` sincronizadas con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`).
- **Estado global**:
  - Fases funcionales `OMNI-000`–`OMNI-090` y rediseño profesional *Slate & Copper* `UI-000`–`UI-080` (`REDESIGN_SPEC.md`, `ADR-0003`) **completados y verificados** en Windows 11 x64.
- **Funcionalidades realmente verificadas en este hito**:
  - Compilación Debug WASAPI y Release ASIO (`-PromoteStable`) sin errores.
  - `OmniTube5Tests`: **55/55 suites PASS (0 fallos)** en Debug (`1.82 s`) y Release (`0.60 s`).
  - Validación visual real con capturas sanitizadas (`C:\Users\Public\OmniTube5_Demo`, sin datos personales) en `docs/screenshots/before/`, `docs/screenshots/after/` (`1920×1080`) y `docs/screenshots/validation/` (`1280×720` y `2560×1440`).
  - Optimización de rendimiento medida: **CPU en reposo reducida un 59.7 %** (`0.77 %` → `0.31 %`, `765.6 ms` → `312.5 ms` en 5 s), RAM privada `160.74 MB` → `157.03 MB`, arranque `1834 ms`.
  - Empaquetado Release: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (`SHA-256: 08e07bc6b1148f7d427b9f5dfa14252b59ae6c14474beb4b140dae1e618cd817`), `OmniTube5-0.1.0-dev-win-x64-installer.zip`, `update-manifest.json`, `SHA256SUMS.txt`.
  - Selector rápido de escenas/favoritos en 1 clic dentro de `Rig` y en la pastilla superior `Escena:` verificado (corregida la reconstrucción a 30 Hz que impedía hacer clic directo sobre los presets).
  - Logo original de púa e icono Windows multi-resolución (`assets/omnitube5.ico`, `assets/omnitube5_logo.png`, `assets/omnitube5_logo.svg`) incrustados y verificados en `dist/stable/OmniTube5.exe` (`EMBEDDED_ICON_OK`), ventana/barra superior e instalador.
  - Regresión `OmniTube5Vst3Probe.exe` contra `AmpliTube 5.vst3` v5.10.9: **PASS** (`deltaRMS = 0.00 dB`, `13752` bytes, `7` muestras de latencia).
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe`.
- **Pendiente de intervención física / aprobación del usuario**:
  1. Verificación física con **Behringer UMC204HD** + micrófono + **Squier Affinity Stratocaster HSS** + **AmpliTube 5** (latencia ASIO, aislamiento de canal, guardado/recuperación de escena y afinador real).
  2. Aprobación explícita del usuario para etiquetar y publicar la primera Release estable.
