# Errores conocidos y limitaciones — OmniTube 5

Registro vivo de bloqueos técnicos, limitaciones arquitectónicas y riesgos conocidos.

## Bloqueos resueltos (2026-12-06)

- ~~Toolchain C++20 / MSVC / Windows SDK / CMake ausente~~ — **RESUELTO**: instalados VS 2022 BuildTools (`MSVC 14.44.35207`, `CMake 3.31.6-msvc6`, `Ninja 1.12.1`) y `Windows 11 SDK 10.0.26100.0`.
- ~~GitHub CLI (`gh`) no autenticado~~ — **RESUELTO**: autenticado en cuenta `fabi799`.
- ~~Error `juceaide.exe rcfile Unhandled exception` con rutas Windows Unicode (`Fabisuç`)~~ — **RESUELTO**: `JUCE_MODULES_ONLY=ON` + recurso `.rc` configurado por CMake (`src/resources/OmniTube5.rc.in`).
- ~~Workflow de GitHub Actions (`.github/workflows/ci.yml`) pendiente~~ — **RESUELTO (2026-12-07)**: creados `.github/workflows/ci.yml` (`contents: read`) y `.github/workflows/release.yml` (manual `--draft`) con acciones fijadas a SHAs completos verificados de 40 caracteres.

## Pendientes y limitaciones documentadas

1. **Alojamiento VST3 en proceso (§8.2, §32.1)**
   - Un fallo nativo dentro de un plugin VST3 alojado en proceso puede provocar el cierre inesperado de OmniTube 5.
   - Mitigado mediante `RecoveryJournal` (verificado en pruebas unitarias y en `OmniTube5Vst3Probe`) y escaneo en subproceso `OmniTube5ScanWorker.exe`.

2. **`AmpliTube 5.vst3` expone `0` programas VST3 (verificado empíricamente el 2026-12-06)**
   - `OmniTube5Vst3Probe` confirmó que `AmpliTube 5` v5.10.9 expone `Programs: 0` y `Parameters: 2097`.
   - Por tanto, la selección inicial de presets existentes se realiza mediante el editor nativo oficial y su posterior recuperación instantánea mediante captura/restauración de estado VST3 opaco (`13752` bytes verificados con `deltaRMS = 0.00 dB`), conforme a §9.4.

3. **Licencias de JUCE 9.0.6 y ASIO SDK 2.3 (§31, §32.2)**
   - JUCE 9.0.6 es `AGPL-3.0-only OR LicenseRef-JUCE-Commercial`; el ASIO SDK 2.3 incluido es `LicenseRef-Steinberg-ASIO OR GPL-3.0-only`.
   - Uso personal privado sin distribución está cubierto; cualquier distribución pública requerirá decisión explícita de licencia.

4. **SmartScreen, firma Authenticode y clave pública de producción (§27.6, §31)**
   - Las compilaciones locales y distribuciones sin certificado Authenticode comercial de confianza pública mostrarán advertencias de Windows SmartScreen.
   - Para actualizaciones firmadas de producción, el propietario debe generar su par de claves ECDSA P-256 fuera del repositorio mediante `scripts/sign-manifest.ps1 -GenerateKeys` y anclar su clave pública de 72 bytes antes de publicar una Release estable.
   - Inno Setup (`ISCC.exe`) no está instalado localmente; el empaquetado genera siempre ZIP portable + ZIP instalador autónomo (`install.ps1`/`uninstall.ps1`) y deja listo `scripts/OmniTube5.iss` para compilar `setup.exe` cuando `ISCC.exe` esté presente.

5. **Pruebas físicas e interactivas pendientes**
   - La prueba real de latencia/estabilidad y aislamiento guitarra/micrófono con **Behringer UMC204HD** (`OMNI-010`/`OMNI-050`), el editor nativo gráfico de AmpliTube con un preset personal (`OMNI-020`/`OMNI-030`) y el afinador/Tone Lab con guitarra real **Squier Affinity Stratocaster HSS** (`OMNI-040`/`OMNI-070`/`OMNI-080`) requieren intervención física del usuario.
   - En **OmniTabs (`OT-01`..`OT-06`)**: la verificación interactiva en vivo de WebView2 + alphaTab 1.9.0 con sonido Sonivox, YouTube IFrame oficial con conexión a Internet y coexistencia de audio WASAPI/ASIO con UMC204HD requiere prueba interactiva local del usuario.
   - Proveedores externos (Songsterr, Ultimate Guitar): no existe API pública oficial de exportación; OmniTabs abre búsquedas autorizadas en el navegador del usuario e importa archivos locales autorizados sin scraping.
