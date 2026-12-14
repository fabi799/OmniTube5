# Changelog — OmniTube 5

Todos los cambios relevantes del proyecto se registran aquí siguiendo [Semantic Versioning](https://semver.org/).

## [0.7.0-rc1] — Rama `develop` (Candidata local, 2026-12-14)

### Estabilización, Auditoría y Rendimiento (`NX-04`..`NX-07`)
- **Instrumentación lock-free del callback RT (`AudioEngine::getCallbackTimingStats`)**: medición `p50/p95/p99/max` y overruns con `getHighResolutionTicks()` sin logging ni asignaciones en RT (`CallbackTimingAndStressV070Tests`: `0` overruns en `64/128/256/512` muestras y soak `20,000` bloques).
- **Corrección P1 de empaquetado/instalación**: `scripts/build.ps1`, `scripts/package.ps1` y `scripts/install.ps1` despliegan e instalan correctamente `ai_worker/ai_worker.py` y `scripts/setup-local-ai.ps1` (verificado en E2E `0.5.0 -> 0.7.0-rc1` con rollback automático y preservación de datos; sin empaquetar Python/PyTorch/pesos).
- **Informes y harnesses reproducibles**: `scripts/benchmark-v070.ps1`, `scripts/stability-check.ps1`, `docs/audit/{REQUIREMENTS_MATRIX,AUDIT_SUMMARY}.md`, `docs/performance/{BENCHMARK_V0.7.0.md,benchmark_v070.json}` y `docs/validation/STABILITY_REPORT.md` (**82/82 suites PASS**, `IdleCPU = 0.22 %`, `MinCPU = 0.04 %`, `PrivRAM = 156.53 MB`, `VRAM = 56.95 MB`, `10/10` ciclos sin huérfanos).

### Añadido
- **Separación local de instrumentos (Stems IA) (`NX-03`, `ADR-0010`, `03_STEM_SEPARATION_LOCAL_SPEC.md`)**:
  - `scripts/ai_worker.py`: separación real de 6 pistas (`vocals`, `drums`, `bass`, `guitar`, `piano`, `other`) con **Demucs `htdemucs_6s` (MIT)** en modo 100 % offline tras descarga inicial en `<aiRoot>/models/torch_hub`, preservación exacta de frames (`0` deriva), medición `RTF` / VRAM pico y liberación inmediata de VRAM. Verificado en **RTX 5070 Blackwell `sm_120`** (`7.12 s`, `734.78 MB` VRAM) y fallback **CPU** (`5.32 s` en fixture 12 s).
  - `src/ai/StemSetManager.{h,cpp}` y `src/audio/StemPlayer.{h,cpp}`: validación de SR/frames/finitos, caché por contenido, reproducción lock-free/zero-allocation de hasta 6 stems sincronizados en el bus **post-VST3** de `AudioEngine` (sin contaminar el DI ni pasar por AmpliTube VST3).
  - `OmniTabsComponent`: botón `Separar Stems (IA)` / `Cancelar IA` en `Sync` (solo audio local autorizado; nunca captura YouTube) y conmutador A/B `Usar Stems IA` + presets (`Quitar Guit.`, `Solo Guit.`, `Quitar Voz`, `Solo Bat.`, `Restaurar IA`) en `Mezclador`.
  - Suite `StemSetAndPlayerTests` (`36` aserciones); **81/81 suites Release PASS (`3.80 s`)**.
- **Infraestructura compartida de IA local (`NX-00`, `ADR-0009`, `00_LOCAL_FIRST.md`)**:
  - `src/ai/LocalModelManager.{h,cpp}`: almacenamiento portable configurable (`AppSettingsData::customAiStorageDir`), `checkStorageHealth` (`GetDiskFreeSpaceExW` + prueba de escritura), catálogo opt-in (`htdemucs_6s`, candidato RoFormer), importación read-only atómica con `.part` y SHA-256, limpieza de caché y claves deterministas por contenido.
  - `src/ai/LocalComputeService.{h,cpp}`: worker aislado por pipes anónimos Win32 + JSONL `protocolVersion = 1` (sin puertos de red ni shell), Windows Job Object (`KILL_ON_JOB_CLOSE`, cero procesos huérfanos), staging atómico `.tmp_<jobId>`, cola acotada (1 trabajo pesado) y prioridad al audio RT (`isAudioBusyCallback`).
  - `scripts/ai_worker.py` (desplegado en `ai_worker/ai_worker.py`, modo offline forzado y liberación inmediata de VRAM), `scripts/setup-local-ai.ps1` (opt-in con `-AcceptDownload` para venv aislado Python 3.12 + PyTorch CUDA `cu128` Blackwell `sm_120` o `-CpuOnly`) y sub-pestaña **`IA Local`** en `Ajustes`.
  - Suites `LocalAiModelManagerAndStorageTests` y `LocalComputeServiceIsolationTests` (`OmniTube5AiTestWorker.exe`); **80/80 suites Release PASS (`4.90 s`)**.
- **Cierre de OmniTabs (`NX-01`, `01_OMNITABS_CIERRE_SPEC.md`)**:
  - Acción reversible **«Tocar esta pista»** (`TrackMixerModel::playThisTrack` / `restorePrePlayMix` + botón en `OmniTabsComponent`) para silenciar solo la pista seleccionada en modo sintetizador MIDI.
  - Seguimiento de revisión de partitura (`scoreRevisionHash`) en `TrackMixerModel` con advertencia explícita al remapear mezclas sobre una revisión modificada.
  - Soporte de importación de playlists **`.m3u` / `.m3u8`** (`#EXTINF:`) en `BulkLibraryImporter::importSongListToQueue`.
  - Suite `OmniTabsClosureV060Tests` incluyendo benchmark de metadatos `N = 10,000` (`165.0 ms` indexado / `15.66 ms` búsqueda).
- **Automatización segura de escenas AmpliTube por canción y compás (`NX-02`, `ADR-0008`, `02_SCENE_AUTOMATION_SPEC.md`)**:
  - `src/omnitabs/SceneAutomation.{h,cpp}`: modelo `SceneCue` con `barOccurrence` (repeticiones/endings), 3 modos de acción (`snapshot`, `midiProgramOrCc`, `manualReminder`), persistencia JSON atómica en `%LOCALAPPDATA%\OmniTube5\omnitabs\automation\`, Undo/Redo, motor temporal acoplado a `TransportCoordinator`/`SyncMap`, precarga en RAM sin I/O en transición, políticas de Seek/Override y circuit-breaker.
  - `AudioEngine`: FIFO SPSC lock-free `automationMidiFifo` (`enqueueAutomationMidiMessage`) para cues MIDI PC/CC sin pausa del callback RT y `restoreAutomatedSceneState` con techo de ganancia seguro y preservación estricta de `emergencyMute`.
  - `OmniTabsComponent` + `MainComponent`: 4.ª pestaña compacta **`Escenas`** en el panel derecho de OmniTabs enlazada al único host VST3 existente (con override automático cuando el usuario cambia manualmente de escena en Rig/Mis sonidos).
  - 3 suites nuevas (`SceneAutomationModelAndPersistenceTests`, `SceneAutomationTimingAndPolicyTests`, `SceneAutomationVst3AndMidiSafetyTests` con 100 transiciones consecutivas); **78/78 suites Release PASS (`2.69 s`)** y `OmniTube5Vst3Probe` **PASS** contra `AmpliTube 5` v5.11.0.

## [Unreleased] — Rama `feat/omnitabs-songsterr` (2026-12-10)

### Añadido
- **Proveedor comunitario opcional Songsterr en OmniTabs (`ADR-0007`, Opción A sin SQLite)**:
  - `src/omnitabs/SongsterrHttpClient.{h,cpp}`: cliente WinHTTP endurecido con HTTPS obligatorio, allowlist estricta de hosts (`www.songsterr.com` y CDNs CloudFront), límite de respuesta de 16 MB y cancelación cooperativa.
  - `src/omnitabs/SongsterrClient.{h,cpp}`: búsqueda por texto/URL/`songId`, descarga `/api/meta` -> CloudFront (con fallback CDN) -> `/api/video-points`, decodificación UTF-8 segura, backoff cancelable, guardas `isBlocked`/`hasPlayer`/`tracks`/`ERR_ACCESS_POLICY` y conversión automática de `video-points` a `SyncMap` + `linkedYouTubeVideoId`.
  - `assets/omnitabs/vendor/songsterr.js` (MIT, basado en `nparbs/tabplayer`) integrado en WebView2 + `window.OmniTabsBridge.convertSongsterrBundleUrl(...)` para exportar `.gp` e importarlo directamente en `SongLibrary` v2 (`SongLibrary::findBySongsterrId` para caché local 0-HTTP).
  - Ventana no modal `SongsterrSearchWindow` (botón `+ Songsterr` en barra superior de OmniTabs) con botón de respaldo `Abrir en navegador`.
  - Suite offline `SongsterrImporterAndVideoPointsTests` en `tests/CoreTests.cpp`.

## [0.5.0] — 2026-12-07 (Punto de recuperación consolidado)

### Corregido y optimizado (Miniauditoría v0.5.0)
- **Concurrencia (`src/ui/OmniTabsComponent.cpp`)**: corregido posible `std::terminate()` al relanzar importaciones masivas o alineaciones DTW uniendo explícitamente (`join()`) el `std::thread` previo antes de reasignar.
- **Optimización UI (`src/ui/OmniTabsComponent.cpp`)**: eliminado el temporizador innecesario a 20 Hz cuando OmniTabs no está reproduciendo audio local; se detiene en pausa/stop/desactivación y se salta minimizado.
- **Cierre limpio WebView2**: liberación explícita `webView.reset()` en `~OmniTabsComponent()`.
- **Copia de seguridad local (`scripts/backup-userdata.ps1`)**: respaldo/restauración con manifiesto de esquemas v0.5.0 (`AppSettings v2`, `SongLibrary v2`, `SyncMap v1`, `TrackMixerModel v1`, `SoundFontManager v1`) protegiendo `%LOCALAPPDATA%\OmniTube5\`.
- **Auditoría y recuperación**: añadidos `BASELINE_V0.5.0.md`, `MINI_AUDIT_V0.5.0.md`, `RECOVERY_V0.5.0.md`, `OmniTuneV050AuditTests` y `StabilityAndRecoveryV050Tests` (**66/66 suites PASS en Release `2.52 s`**), versión fijada en `0.5.0`, etiqueta anotada `v0.5.0`, rama `release/0.5` y Release GitHub.

## [Unreleased] — 0.1.0-dev (2026-12-06)

### Añadido
- Sistema de continuidad y gobernanza completo (`VERSION`, `ARCHITECTURE.md`, `THIRD_PARTY_LICENSES.md`, `KNOWN_ISSUES.md`, `TEST_REPORT.md`, `README.md`, `CHANGELOG.md`).
- Decisión arquitectónica `ADR-0001` en `DECISIONS.md` (provisional pendiente de compilación local de PoC) con auditoría de las 5 referencias locales y sus licencias SPDX exactas.
- Sistema de compilación reproducible CMake (`CMakeLists.txt`, `cmake/Dependencies.cmake`, `src/core/OmniTubeVersion.h.in`) fijado a JUCE 9.0.6 (`654bdbc7a9db0dae90849b44abe91f339e9f0768`), con soporte WASAPI por defecto y opción explícita `OMNITUBE_ENABLE_ASIO`.
- Scripts PowerShell 5.1 reproducibles en `scripts/`: `setup.ps1`, `build.ps1`, `test.ps1`, `package.ps1`.
- Biblioteca base `omnitube_core` (C++20):
  - `src/core/AudioMath.h` (cálculo de cents, RMS, pico, dBFS, clipping y verificación de muestras finitas).
  - `src/core/AppPaths` (resolución oficial Windows Known Folders `FOLDERID_LocalAppData` y `FOLDERID_Documents`).
  - `src/core/RecoveryJournal` (máquina de estados de recuperación segura §32.1 con escritura atómica, SHA-256, marcador de intento pendiente y Modo Seguro).
  - `src/amplitube/AmpliTubeLocator` (detección solo lectura de AmpliTube 5 Standalone, VST3 y carpeta de presets).
  - `src/audio/AudioEngine` (motor desacoplado WASAPI/ASIO opcional, inicio silenciado, rampas sin clics y medidores lock-free).
- Interfaz nativa inicial `OmniTube5` (`src/ui/`, `src/main.cpp`) con telemetría real, mute de emergencia, banner de Modo Seguro y estado de detección de AmpliTube 5.
- Suite de pruebas unitarias `OmniTube5Tests` (`tests/CoreTests.cpp`, `tests/TestMain.cpp`) cubriendo matemáticas DSP, matriz de regresión §32.1 de `RecoveryJournal` y escaneo solo lectura de `AmpliTubeLocator`.

### Verificado
- Compilación real Windows x64 (`MSVC 14.44.35207`, `CMake 3.31.6-msvc6`, `Ninja 1.12.1`, `Windows SDK 10.0.26100.0`, `JUCE_MODULES_ONLY=ON`) en Debug WASAPI y Release con ASIO (`JUCE_ASIO=1`), promoviendo `dist/stable/OmniTube5.exe`.
- Pruebas automatizadas `OmniTube5Tests` (9/9 suites, 0 fallos en Debug y Release) y empaquetado portable ZIP + `SHA256SUMS.txt`.
- Host real `Vst3PluginHost` y sonda `OmniTube5Vst3Probe` validados contra `AmpliTube 5.vst3` v5.10.9 (instanciación mono->estéreo `1/2`, latencia `7` muestras, `0` programas VST3, `2097` parámetros, captura/restauración de estado opaco `13752` bytes con `deltaRMS = 0.00 dB`).
- Fase 2 (`OMNI-020`): integración real-time segura de `Vst3PluginHost` dentro de `AudioEngine` (cero bloqueos/asignaciones en callback, bypass y transiciones con rampa), subproceso aislado `OmniTube5ScanWorker.exe`, ventana nativa redimensionable `PluginEditorWindow`, traspaso seguro a AmpliTube Standalone (`StandaloneLauncher` liberando ASIO), barra interactiva de Modo Seguro (§32.1) y 11/11 suites automatizadas en verde (`PluginHostAudioRoutingTests` + `ScanWorkerSubprocessTests`).
- Fase 3 (`OMNI-030`): biblioteca «Mis sonidos» (`MySoundsComponent`) con gestor de escenas (`SceneManager` con SHA-256, 8 categorías, favoritos, búsqueda, duplicado, exportación/importación `.omniscene.json` y aviso de cambio de versión de plugin), navegador estrictamente solo lectura de presets originales de AmpliTube 5, copia de seguridad local opcional con manifiesto SHA-256 (`PresetBackup`), ajustes persistentes (`AppSettings`), barra maestra de seguridad persistente sobre pestañas y 14/14 suites automatizadas en verde.
- Fase 4 (`OMNI-040`): afinador profesional `OmniTune` (`OmniTuneEngine`, `TuningDefinitions` con 18 afinaciones, `OmniTuneComponent` con aguja fluida −50..+50 ct, estroboscopio digital real vinculado a fase, mute de afinación, tono de referencia seguro ≤ −18,4 dBFS y afinador compacto en la barra maestra), núcleo DSP MIT de `PitchDetectorTuner` en `third_party/pitch-detector-tuner/` (con corrección en `MpmPitchDetector::findPeaks()`), ring-buffer DI lock-free de 65536 muestras en `AudioEngine` y 19/19 suites automatizadas en verde (`MPM mean=0.0045 ct`, `YIN mean=0.0759 ct` @ 48 kHz, `0` errores de octava en señales sintéticas).

- **Aislamiento de entrada de guitarra + Fase 5 (`OMNI-050`)**:
  - Selector explícito y persistente de canal físico de guitarra (`Entrada Guitarra:` en la barra maestra y en `Ajustes`, `AppSettings::guitarInputChannelIndex`, `AudioEngine::computeActiveCallbackSlot` + apertura de 2 entradas) para aislar completamente micrófonos conectados a la misma interfaz (p. ej. Behringer UMC204HD) respecto a `OmniTune` y `AmpliTube 5 VST3`.
  - Metrónomo exacto por reloj de muestras (`MetronomeEngine`: BPM 30–300, Tap Tempo, compases, subdivisiones 1–4, acento en tiempo 1, swing 0–66 %, count-in 0–2 compases, volumen seguro y tira visual de pulsos) mezclado estrictamente post-VST3 y aislado del DI.
  - Pestaña `Inicio` (`DashboardComponent`, solo datos reales) y pestaña `Ajustes` (`SettingsComponent` con perfil de guitarra, arranque seguro y diagnóstico real copiable).
  - 25/25 suites automatizadas en verde (Debug `0.74 s`, Release `0.37 s`), `dist/stable/OmniTube5.exe`, paquete portable ZIP y regresión real `OmniTube5Vst3Probe` (`deltaRMS = 0.00 dB`).

### Corregido (2026-12-07)
- **Fallo de arranque `0xC0000005` en Windows en español (CMake + Ninja + MSVC)**: corregida la doble codificación OEM/UTF-8 de `CMAKE_CL_SHOWINCLUDES_PREFIX` en `CMakeLists.txt` (`Nota: inclusión del archivo: ` en UTF-8 exacto `C3 B3`) para que Ninja rastree todas las cabeceras `.h` y nunca deje `.obj` desfasados (como `MainWindow.cpp.obj` con el tamaño anterior de `MainComponent`).
- **Aserción UTF-8 en Debug (`RecoveryJournal.cpp`)**: envueltos los mensajes en español con tildes en `juce::String::fromUTF8(...)`.
- Recompilación limpia Debug WASAPI y Release ASIO (`-PromoteStable`), 25/25 suites PASS y verificación de arranque real de `build\Debug\OmniTube5.exe` y `dist\stable\OmniTube5.exe` (`RUNNING OK, Responding=True`).

- **Fase 6 (`OMNI-060` — Práctica, Backing Tracks y Grabación DI + Wet) + Fix `ScanWorker` (2026-12-07)**:
  - `OmniTube5ScanWorker.exe`: suprimido el diálogo modal de Windows «Imagen incorrecta (0xc000012f)» mediante `SetErrorMode` / `SetThreadErrorMode` al escanear `.vst3` inválidos.
  - `MetronomeEngine` + `AudioEngine::HostPlayHead`: añadido **Speed Trainer** (progresión ascendente/descendente de BPM cada N compases) y sincronización de tempo/compás/PPQ hacia plugins VST3.
  - `BackingTrackPlayer` + `BackingTrackLibrary`: reproducción local WAV/FLAC/OGG/MP3, arrastrar y soltar, forma de onda clicable, bucle A-B exacto, velocidad `0.50x–1.50x`, volumen independiente, asociación de escena y mezcla post-VST3 aislada del DI.
  - `SessionRecorder`: grabación lock-free simultánea de DI limpio (mono) y Wet de AmpliTube (estéreo) en WAV 24-bit PCM o 32-bit Float con escritura en hilo de fondo, marcadores y cierre seguro sin pérdida de datos.
  - `PracticeSessionTracker` y pestaña operativa **«Práctica y Grabación»** (`PracticeComponent`).
  - 33/33 suites automatizadas en verde (Debug `1.01 s`, Release `0.40 s`), arranque real GUI verificado, `dist/stable/OmniTube5.exe`, paquete portable ZIP y regresión `OmniTube5Vst3Probe` (`deltaRMS = 0.00 dB`).

- **Fase 7 (`OMNI-070` — Tone Lab, Quintaje, Tensión y Gestión de Guitarras) (2026-12-07)**:
  - `AudioEngine`: añadido `wetRingBuffer` lock-free (65536 muestras) y `copyRecentWetSamples(...)` para comparación en vivo DI vs Wet sin fuga de metrónomo ni backing track.
  - `ToneLabAnalyzer`: FFT radix-2 calibrado a 0 dBFS (1024/2048/4096/8192, ventanas Hann y Blackman-Harris), espectrograma, osciloscopio disparado con congelación, análisis de ruido y armónicos de red 50 Hz, analizador de sustain T20/T40 (sin fabricar T40 en ruido alto) y comparador de pastillas HSS con superposición e igualación RMS.
  - `IntonationAndTension`: asistente guiado de quintaje en traste 12 (armónico vs pulsada, recomendación direccional sin inventar vueltas de tornillo) y calculadora física aproximada de tensión por ecuación de Mersenne.
  - `GuitarProfileManager` y pestaña operativa **«Tone Lab y Guitarra»** (`ToneLabComponent`): perfiles independientes de guitarra con precarga honesta únicamente de datos conocidos de `Squier Affinity Stratocaster HSS` e historial de mantenimiento con mediciones manuales claramente etiquetadas.
  - 40/40 suites automatizadas en verde (Debug `0.88 s`, Release `0.48 s`), arranque GUI real verificado, `dist/stable/OmniTube5.exe`, paquete portable ZIP y regresión `OmniTube5Vst3Probe` (`deltaRMS = 0.00 dB`).

- **Fase 8 (`OMNI-080` — Looper, Reamping, MIDI, Mástil/Teoría y Expresión) (2026-12-07)**:
  - `LooperEngine`: looper estéreo preasignado sin asignaciones RT (`Record`, `Play`, `Overdub`, `Stop`, `Undo`, `Clear`, `Mute`, sincronización al compás y exportación WAV 24-bit).
  - `ReampEngine` + `AudioEngine::reampDiFileOffline`: reamping offline no destructivo de tomas DI a través de AmpliTube 5 VST3 conservando siempre intacto el DI original.
  - `MidiControllerManager`: detección de entradas MIDI reales, `MIDI Learn` (CC/PC) con persistencia JSON, acciones del workstation (Mute, Bypass, Metrónomo, Looper, Escenas) y reenvío MIDI lock-free hacia AmpliTube 5 VST3.
  - `MusicTheoryEngine` + `StudioAndTheoryComponent` (8.ª pestaña **«Estudio y Teoría»**): mástil interactivo diestro/zurdo adaptado a cualquier afinación, 12 escalas/modos, 10 acordes/arpegios, CAGED, generador/validador de digitaciones e inversiones, favoritos y tono de referencia auditivo seguro.
  - `PracticeMetricsAnalyzer`: análisis cuantitativo de bends/vibrato y precisión rítmica con calibración de latencia.
  - 46/46 suites automatizadas en verde (Debug `1.21 s`, Release `0.61 s`), arranque GUI real verificado, `dist/stable/OmniTube5.exe`, paquete portable ZIP y regresión `OmniTube5Vst3Probe` (`deltaRMS = 0.00 dB`).

- **Fase 9 (`OMNI-090` — Acabado profesional, Actualizador CNG, Instalador Windows, CI SHAs fijados, Soak y Manual) (2026-12-07)**:
  - **Acabado profesional y accesibilidad**: `TooltipWindow` global, tooltips/títulos accesibles en la barra maestra, atajos de teclado globales (`Ctrl+M`/`F12` Mute, `Ctrl+1..8` pestañas, `F2` editor AmpliTube, `Ctrl+Shift+C` modo compacto, `Ctrl+Shift+L` modo bajo consumo visual 10 Hz), optimización de sondeo selectivo por pestaña y migración versionada `AppSettings` v1 -> v2 con respaldo `settings.schema1.bak.json`.
  - **Actualizador seguro nativo (`src/updater/UpdateManager.h/.cpp`, `ADR-0002`)**: SemVer 2.0, canales (`stable`/`beta`/`development`), verificación criptográfica **ECDSA P-256** + **SHA-256** vía Windows CNG (`bcrypt.dll`), almacenamiento opcional de token de solo lectura en **Windows Credential Manager**, protección de audio (`UpdateSafetyGuard`), instalación al cerrar tras liberar audio/VST3, rollback automático y sección **«Actualizaciones y Rendimiento»** dentro de *Ajustes*.
  - **Instalador y empaquetado**: `scripts/install.ps1`, `scripts/uninstall.ps1` (conservando `%LOCALAPPDATA%\OmniTube5\`), `scripts/sign-manifest.ps1`, `scripts/OmniTube5.iss` (Inno Setup 6) y `scripts/package.ps1` generando portable ZIP, instalador ZIP, `update-manifest.json`, `SHA256SUMS.txt` y `RELEASE_NOTES.md`.
  - **CI/CD GitHub Actions**: `.github/workflows/ci.yml` (`contents: read`) y `.github/workflows/release.yml` (manual `--draft`) con acciones fijadas a SHAs completos verificados de 40 caracteres (`actions/checkout`, `actions/cache`, `actions/upload-artifact`).
  - **Manual de usuario en español**: `docs/MANUAL_USUARIO.md`.
  - **Verificación completa**: **54/54 suites PASS** (incluyendo soak de 10 000 bloques RT), E2E real de firma/instalación/actualización/desinstalación, arranque GUI real (Debug y `dist/stable`) y regresión `OmniTube5Vst3Probe` (`deltaRMS = 0.00 dB`).

- **Rediseño profesional *Slate & Copper Studio Workstation* (`UI-000`–`UI-080`, `ADR-0003`) (2026-12-07)**:
  - **Sistema de diseño centralizado**: `src/ui/DesignSystem.h` (paleta *Slate & Copper*, tipografía nativa `Segoe UI`/`Segoe UI Semibold` + `Cascadia Mono` tabular, radios `3 px`), `OmniLookAndFeel` rediseñado integralmente y librería reutilizable `src/ui/StudioWidgets.h/.cpp` (`StudioIcon` vectorial `juce::Path`, `LevelMeterWidget` LED con *peak-hold* y reset `CLIP`, `StudioKnob`, `StatusPill`, `SignalChainWidget`, `SidebarNav`).
  - **Arquitectura de 4 zonas (`MainComponent` + `MainWindow`)**: barra superior utilitaria (38 px), rail lateral colapsable (`Ctrl+B`), área central limpia, inspector contextual colapsable en `Rig` (`Ctrl+I`), barra inferior persistente de audio (52 px) con medidores LED DI/OUT y persistencia segura de ventana/módulo/inspector en `AppSettings` v2.
  - **Módulos rediseñados**: `Rig` con diagrama real `DI -> AmpliTube 5 VST3 -> Salida` y potenciómetros rotatorios, `OmniTune` híbrido Peterson/PolyTune a pantalla completa, `Tone Lab` con rejilla calibrada dBFS/Hz y estado vacío real, e `Inicio` compacto con metrónomo de estudio.
  - **Optimización UI y validación visual**: actualización exclusiva del módulo activo y pausa UI al minimizar (**−59.7 % CPU en reposo**: `0.77 % -> 0.31 %`), modo sanitizado `--capture-ui` con capturas `before/`, `after/` y `validation/` (`1280×720`, `1920×1080`, `2560×1440`), **55/55 suites PASS** y regresión `OmniTube5Vst3Probe` PASS.
  - **Selector rápido de escenas y favoritos en `Rig` (1 clic)**: añadido selector desplegable `ESCENA RÁPIDA:`, botones `<`/`>`, tira de hasta 6 botones de acceso directo (favoritos o recientes) en `Rig` y menú desplegable en la pastilla superior `Escena:`; corregida la reconstrucción accidental a 30 Hz en `timerCallback()` y el disparo asíncrono en botones de favoritos para que el clic directo funcione siempre al instante.
  - **Identidad visual de púa e icono Windows (`.ico`)**: generados `assets/omnitube5_logo.png` (512×512 RGBA), `assets/omnitube5_logo.svg` y `assets/omnitube5.ico` multi-resolución (`256, 128, 64, 48, 32, 16 px`, mediante `scripts/generate-logo.ps1`), incrustado en `OmniTube5.exe` (`101 ICON` en `OmniTube5.rc.in`), en el título/barra de tareas (`MainWindow::setIcon`), en la barra superior (`OmniBrandWidget`), en los accesos directos (`scripts/install.ps1`) y en Inno Setup (`scripts/OmniTube5.iss`).

- **Módulo integrado OmniTabs (`OT-00`–`OT-09`, `OMNITABS_SPEC.md`, `ADR-0004`) (2026-12-07)**:
  - **Núcleo nativo C++20 (`src/omnitabs/`)**: `ScoreImporter` (allowlist `.gp/.gpx/.gp5/.gp4/.gp3/.musicxml/.xml/.mxl`, límite 32 MB, protección ZIP-bomb/path-traversal/XXE, SHA-256 y copia gestionada preservando originales en solo lectura), `SongLibrary` (JSON atómico en `%LOCALAPPDATA%\OmniTube5\omnitabs\`, búsqueda sin tildes, favoritos, deduplicación por SHA-256), `SyncMap` (puntos de anclaje por compás con interpolación lineal por tramos, lead-in, Undo/Redo y exportación `FlatSyncPoint` con clave `barOccurence`), `TransportCoordinator` (reloj único con `sessionGeneration`, bucle A-B por compases y Speed Trainer), `TabSearchProviders` (parser estricto YouTube, clave opcional YouTube Data API v3 en Windows Credential Manager, MusicBrainz v2 y enlaces externos autorizados sin scraping) y `LocalAudioAligner` (detección de onsets + DTW cancelable fuera del hilo RT).
  - **Pestaña integrada «OmniTabs» (`Ctrl+9`) y frontend local (`assets/omnitabs/`)**: `OmniTabsComponent` con instanciación **diferida** de `Edge WebView2` (`Microsoft.Web.WebView2` `1.0.2903.40` enlazado estáticamente solo en `OmniTube5`), motor **alphaTab 1.9.0** (`MPL-2.0`) + **Bravura** (`OFL-1.1`) + **Sonivox SF2** (`Apache-2.0`) servidos 100 % offline vía `withResourceProvider`, riff demo original `omnitube_demo_riff.musicxml`, audio local sincronizado vía `AudioEngine::BackingTrackPlayer` post-VST3 (coexiste con AmpliTube 5 VST3), contenedor visible de **YouTube IFrame Player API oficial**, editor manual de `SyncMap` y asociación en 1 clic con escenas de AmpliTube 5.
  - **Verificación**: **60/60 suites PASS** en Debug WASAPI (`2.09 s`) y Release ASIO (`0.83 s`), `OmniTube5Vst3Probe` PASS (`deltaRMS = 0.00 dB`), arranque Release sin regresión (`1839 ms`, `IdleCpu = 0.38 %`), captura sanitizada `docs/screenshots/omnitabs/09_omnitabs.png` inspeccionada y prueba E2E aislada del instalador verificando `omnitabs_assets/`.

- **Refinamiento de OmniTabs (`OT-10`–`OT-15`, `OMNITABS_REFINEMENT_SPEC.md`, `ADR-0005`) (2026-12-07)**:
  - **SoundFonts MIT SF3 de alta calidad (`SoundFontManager`)**: diagnosticada la causa raíz (`sonivox.sf2` 1.29 MB / 182 muestras) e integrados **`MS_Basic.sf3`** (`48.90 MB`, `309` presets, `2,194` muestras, `MIT`) y **`FluidR3Mono_GM.sf3`** (`22.61 MB`, `197` presets, `1,186` muestras, `MIT`) junto con `sonivox.sf2` como fallback offline, selector global, importación local `.sf2`/`.sf3`, entrega binaria `/__active_soundfont` y panel de diagnóstico `Sonido SF3`.
  - **Mezclador real por pista (`TrackMixerModel`)**: controles en vivo `Ver`, `M` (Mute), `S` (Solo / Multi-Solo con precedencia exacta de `TinySoundFont.ts`) y volumen `0–150%` accesibles por ratón y teclado sin reiniciar reproducción ni romper sincronización, presets (`Sin Guit.`, `Solo Acomp.`, `Mute Todas`, `Restaurar`), volúmenes independientes (`Tab Master` vs `Audio Ext`), persistencia por canción y cuarteto de prueba `omnitube_quartet_test.musicxml`.
  - **Biblioteca masiva (`SongLibrary` v2 + `BulkLibraryImporter`)**: migración `v1 -> v2` con respaldo automático `library.schema1.bak.json`, importación multi-archivo, carpeta recursiva (guarda anti-bucles symlink, incremental), ZIP seguro (Zip Slip/ratio/ejecutables), indexación in-place o copia, detección/relocalización de faltantes, manifiestos JSON/CSV, carpetas vigiladas y cola de listas/playlists (TXT/CSV/JSON).
  - **Verificación**: **64/64 suites PASS** (Debug `7.62 s`, Release `3.14 s`), benchmark masivo Release (`1,000` canciones en `667.1 ms`, búsqueda `2.25 ms`), `OmniTube5Vst3Probe` PASS (`deltaRMS = 0.00 dB`), capturas sanitizadas `1080p`/`1440p` inspeccionadas, `BootMs = 1583 ms`, `IdleCpu = 0.27 %` y E2E instalador PASS.
