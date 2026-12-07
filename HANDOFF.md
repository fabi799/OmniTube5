# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-07
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Ramas y punto de recuperación**:
  - `pre-redesign-backup` conservada intacta en `dd434c7` (punto de recuperación previo al rediseño).
  - `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`).
- **Estado global**:
  - Fases funcionales `OMNI-000`–`OMNI-090`, rediseño profesional *Slate & Copper* `UI-000`–`UI-080` (`ADR-0003`) y módulo integrado **OmniTabs (`OT-00`–`OT-09`, `OMNITABS_SPEC.md`, `ADR-0004`)** implementados y verificados en Windows 11 x64.
- **Funcionalidades realmente verificadas en este hito (`OmniTabs`)**:
  - **Compilación Debug WASAPI y Release ASIO (`-PromoteStable`)**: **VERDE**, con enlace estático de `Microsoft.Web.WebView2` `1.0.2903.40` solo en `OmniTube5.exe` (`JUCE_WEB_BROWSER=0` en `omnitube_core`, `OmniTube5Tests` y `OmniTube5ScanWorker`) y staging automático de `omnitabs_assets/` (`alphaTab 1.9.0`, `Bravura.woff2`, `sonivox.sf2`, `omnitube_demo_riff.musicxml`).
  - **`OmniTube5Tests`**: **60/60 suites PASS (0 fallos)** en Debug (`2.09 s`) y Release (`0.83 s`), incluyendo 5 nuevas suites OmniTabs (`ScoreImporter`, `SyncMap`, `SongLibrary`, `TransportCoordinator` + `TabSearchProviders`, `LocalAudioAligner`).
  - **Regresión `OmniTube5Vst3Probe.exe`** contra `AmpliTube 5.vst3` v5.10.9: **PASS** (`deltaRMS = 0.00 dB`, `13752` bytes, `7` muestras de latencia).
  - **Validación visual sanitizada**: capturadas las 9 vistas (`docs/screenshots/omnitabs/01_rig.png`..`09_omnitabs.png`), inspeccionada visualmente `09_omnitabs.png` y corregidos 2 guiones UTF-8 (`—`).
  - **Rendimiento Release ASIO (WebView2 diferido)**: `BootMs = 1839 ms` (+5 ms respecto al baseline `1834 ms`), `WorkingSet = 137.3 MB`, `PrivateRAM = 155.62 MB`, `IdleCpu = 0.38 %` (`375 ms` en 5 s).
  - **Empaquetado y prueba E2E aislada del instalador**: `OmniTube5-0.1.0-dev-win-x64-portable.zip` (`SHA-256: 73aea18fa1ba433422acdacd6fda482b15727f96353009f1991efbd697eb6548`), `OmniTube5-0.1.0-dev-win-x64-installer.zip`, `update-manifest.json`, `SHA256SUMS.txt`; instalación aislada verificada con `OmniTube5.exe` + `omnitabs_assets/` completos y preservación estricta de `%LOCALAPPDATA%\OmniTube5\`.
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` + `dist/stable/omnitabs_assets/`.
- **Pendiente de intervención física / validación interactiva del usuario**:
  1. Verificación física con **Behringer UMC204HD** + micrófono + **Squier Affinity Stratocaster HSS** + **AmpliTube 5** (latencia ASIO, aislamiento de canal, guardado/recuperación de escena y afinador real).
  2. Prueba interactiva en vivo de **OmniTabs** en `dist/stable/OmniTube5.exe` (renderizado WebView2 con alphaTab 1.9.0, síntesis Sonivox, reproducción local post-VST3 tocando encima con AmpliTube 5 y reproducción YouTube IFrame oficial con red).
  3. Aprobación explícita del usuario para etiquetar y publicar la primera Release estable en GitHub.
