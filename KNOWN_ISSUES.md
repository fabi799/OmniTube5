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

2. **`AmpliTube 5.vst3` y `TONEX.vst3` exponen `0` programas VST3 (verificado empíricamente)**
   - `OmniTube5Vst3Probe` confirmó que `AmpliTube 5` v5.11.0 (`Programs: 0`, `Parameters: 2097`, estado opaco `13,752` bytes) y `TONEX` v2.3.1 (`Programs: 0`, `Parameters: 21`, estado opaco `651` bytes, latencia `3` muestras) no exponen bancos de programas VST3.
   - Por tanto, la selección inicial de presets/modelos se realiza mediante el editor nativo oficial y su posterior recuperación instantánea mediante captura/restauración de estado VST3 opaco (verificados ambos con `deltaRMS = 0.00 dB`), conforme a §9.4.

3. **Licencias de JUCE 9.0.6 y ASIO SDK 2.3 (§31, §32.2)**
   - JUCE 9.0.6 es `AGPL-3.0-only OR LicenseRef-JUCE-Commercial`; el ASIO SDK 2.3 incluido es `LicenseRef-Steinberg-ASIO OR GPL-3.0-only`.
   - Uso personal privado sin distribución está cubierto; cualquier distribución pública requerirá decisión explícita de licencia.

4. **SmartScreen, firma Authenticode y clave pública de producción (§27.6, §31)**
   - Las compilaciones locales y distribuciones sin certificado Authenticode comercial de confianza pública mostrarán advertencias de Windows SmartScreen.
   - Para actualizaciones firmadas de producción, el propietario debe generar su par de claves ECDSA P-256 fuera del repositorio mediante `scripts/sign-manifest.ps1 -GenerateKeys` y anclar su clave pública de 72 bytes antes de publicar una Release estable.
   - Inno Setup (`ISCC.exe`) no está instalado localmente; el empaquetado genera siempre ZIP portable + ZIP instalador autónomo (`install.ps1`/`uninstall.ps1`) y deja listo `scripts/OmniTube5.iss` para compilar `setup.exe` cuando `ISCC.exe` esté presente.

5. **Pruebas físicas e interactivas pendientes y límites de terceros**
   - La prueba real de latencia/estabilidad y aislamiento guitarra/micrófono con **Behringer UMC204HD** (`OMNI-010`/`OMNI-050`), el editor nativo gráfico de AmpliTube 5 / TONEX con presets personales (`OMNI-020`/`OMNI-030`/`RIG-052`) y el afinador/Tone Lab con guitarra real **Squier Affinity Stratocaster HSS** (`OMNI-040`/`OMNI-070`/`OMNI-080`) requieren intervención física del usuario.
   - En **OmniTabs**: la reproducción en vivo de WebView2 + alphaTab 1.9.0 + YouTube IFrame oficial con seguimiento continuo del cursor fue validada en vivo por el usuario; queda pendiente la verificación en directo de coexistencia de audio WASAPI/ASIO tocando guitarra real sobre OmniTabs.
   - **Songsterr (`+ Songsterr`)**: es un proveedor comunitario opcional bajo demanda. Si se realizan muchas peticiones seguidas, Songsterr puede aplicar límite temporal (`HTTP 429` / `ERR_ACCESS_POLICY`); OmniTabs muestra un aviso claro para esperar 30–60 s o usar `'Abrir en navegador'`, y todas las canciones ya importadas permanecen 100 % offline en `.gp`.
