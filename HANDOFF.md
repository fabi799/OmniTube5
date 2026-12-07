# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-07
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Ramas y punto de recuperación**:
  - `pre-redesign-backup` conservada intacta en `dd434c7`.
  - `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`).
- **Estado global**:
  - Fases funcionales `OMNI-000`–`OMNI-090`, rediseño *Slate & Copper* `UI-000`–`UI-080` (`ADR-0003`), módulo **OmniTabs (`OT-00`–`OT-09`, `ADR-0004`)** y refinamiento **OmniTabs (`OT-10`–`OT-15`, `OMNITABS_REFINEMENT_SPEC.md`, `ADR-0005`)** implementados y verificados en Windows 11 x64.
- **Funcionalidades realmente verificadas en este hito (`OT-10`–`OT-15`)**:
  - **SoundFonts MIT de alta calidad**: causa raíz diagnosticada (`sonivox.sf2`: 1.29 MB / 182 muestras); integrados **`MS_Basic.sf3`** (`48.90 MB`, `309` presets, `2,194` muestras, `MIT`) y **`FluidR3Mono_GM.sf3`** (`22.61 MB`, `197` presets, `1,186` muestras, `MIT`) junto con `sonivox.sf2` (fallback offline), `SoundFontManager` (importación SF2/SF3 local + diagnóstico real) y entrega binaria vía `/__active_soundfont`.
  - **Mezclador real por pista (`TrackMixerModel` + UI `Mezclador`)**: Mute/Solo/Multi-Solo/Volumen `0–150%` en vivo vía `alphaTab 1.9.0` sin reiniciar ni perder sincronización, presets (`Sin Guit.`, `Solo Acomp.`, `Mute Todas`, `Restaurar`), volumen independiente de Tab Master y Audio Externo, persistencia por canción y cuarteto de prueba `omnitube_quartet_test.musicxml`.
  - **Biblioteca masiva (`SongLibrary` v2 + `BulkLibraryImporter`)**: migración `v1 -> v2` con respaldo `library.schema1.bak.json`, importación multi-archivo, carpeta recursiva (sin bucles symlink, incremental), ZIP seguro (Zip Slip/ratio/ejecutables), detección/relocalización de faltantes, manifiestos JSON/CSV y cola de playlists/listas (TXT/CSV/JSON).
  - **`OmniTube5Tests`**: **64/64 suites PASS (0 fallos)** en Debug (`7.62 s`) y Release (`3.14 s`). Benchmark masivo en Release: `N=10` (`14.9 ms` / `0.03 ms` búsqueda), `N=100` (`91.1 ms` / `0.41 ms`), `N=1000` (`667.1 ms` / `2.25 ms`).
  - **Regresión `OmniTube5Vst3Probe.exe`**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`deltaRMS = 0.00 dB`, `13752` bytes).
  - **Validación visual sanitizada**: capturadas e inspeccionadas visualmente `docs/screenshots/omnitabs_v2/1080p/09_omnitabs.png` (`1920×1080`) y `1440p/09_omnitabs.png` (`2560×1440`).
  - **Rendimiento Release ASIO**: `BootMs = 1583 ms`, `WorkingSet = 137.39 MB`, `PrivateRAM = 157.61 MB`, `IdleCpu = 0.27 %`.
  - **Empaquetado y prueba E2E aislada del instalador**: `OmniTube5-0.1.0-dev-win-x64-portable.zip` (`SHA-256: 736e3e06766313ca56d8a764eb41cc22b773868a11eb227257026b44ab711e43`), verificando instalación completa de `MS_Basic.sf3`, `FluidR3Mono_GM.sf3`, `sonivox.sf2` y `omnitube_quartet_test.musicxml` con `%LOCALAPPDATA%\OmniTube5\` preservado.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` + `dist/stable/omnitabs_assets/`.
- **Pendiente de validación auditiva / física / aprobación del usuario**:
  1. Escucha humana comparativa en `dist\stable\OmniTube5.exe` (pestaña `OmniTabs -> Sonido SF3` y `Mezclador`) de `MS Basic` vs `FluidR3Mono` vs `Sonivox`, y prueba auditiva en vivo de `M`/`S`/volumen sobre `Demo 4P` y tablaturas propias.
  2. Verificación física con **Behringer UMC204HD** + **Squier Affinity Stratocaster HSS** + **AmpliTube 5**.
  3. Aprobación explícita del usuario antes de publicar una Release estable en GitHub.
