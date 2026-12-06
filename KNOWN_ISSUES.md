# Errores conocidos y limitaciones — OmniTube 5

Registro vivo de bloqueos técnicos, limitaciones arquitectónicas y riesgos conocidos.

## Bloqueos resueltos (2026-12-06)

- ~~Toolchain C++20 / MSVC / Windows SDK / CMake ausente~~ — **RESUELTO**: instalados VS 2022 BuildTools (`MSVC 14.44.35207`, `CMake 3.31.6-msvc6`, `Ninja 1.12.1`) y `Windows 11 SDK 10.0.26100.0`.
- ~~GitHub CLI (`gh`) no autenticado~~ — **RESUELTO**: autenticado en cuenta `fabi799`.
- ~~Error `juceaide.exe rcfile Unhandled exception` con rutas Windows Unicode (`Fabisuç`)~~ — **RESUELTO**: `JUCE_MODULES_ONLY=ON` + recurso `.rc` configurado por CMake (`src/resources/OmniTube5.rc.in`).

## Pendientes y limitaciones documentadas

1. **Workflow de GitHub Actions (`.github/workflows/ci.yml`) pendiente**
   - **Motivo**: §31 exige fijar acciones externas a commits SHA completos verificados de 40 caracteres. Se añadirá tras sincronizar el repositorio privado remoto `OmniTube5`.

2. **Alojamiento VST3 en proceso (§8.2, §32.1)**
   - Un fallo nativo dentro de un plugin VST3 alojado en proceso puede provocar el cierre inesperado de OmniTube 5.
   - Mitigado mediante `RecoveryJournal` (verificado en pruebas unitarias y en `OmniTube5Vst3Probe`) y escaneo en subproceso previsto en `OMNI-020`.

3. **`AmpliTube 5.vst3` expone `0` programas VST3 (verificado empíricamente el 2026-12-06)**
   - `OmniTube5Vst3Probe` confirmó que `AmpliTube 5` v5.10.9 expone `Programs: 0` y `Parameters: 2097`.
   - Por tanto, la selección inicial de presets existentes se realizará mediante el editor nativo oficial y su posterior recuperación instantánea mediante captura/restauración de estado VST3 opaco (`13752` bytes verificados con `deltaRMS = 0.00 dB`), conforme a §9.4.

4. **Licencias de JUCE 9.0.6 y ASIO SDK 2.3 (§31, §32.2)**
   - JUCE 9.0.6 es `AGPL-3.0-only OR LicenseRef-JUCE-Commercial`; el ASIO SDK 2.3 incluido es `LicenseRef-Steinberg-ASIO OR GPL-3.0-only`.
   - Uso personal privado sin distribución está cubierto; cualquier distribución pública requerirá decisión explícita de licencia.

5. **SmartScreen y ejecutables sin firma Authenticode (§27.6)**
   - Las compilaciones locales y futuras distribuciones sin certificado Authenticode de confianza pública mostrarán advertencias de Windows SmartScreen.

6. **Pruebas físicas pendientes**
   - La prueba real de latencia/estabilidad con **Behringer UMC204HD** (`OMNI-010`), el editor nativo gráfico de AmpliTube con un preset personal (`OMNI-020`/`OMNI-030`) y el afinador con guitarra real (`OMNI-040`) requieren intervención física del usuario.
