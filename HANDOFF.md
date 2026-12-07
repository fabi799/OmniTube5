# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-07
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`); hito de **Fase 6 (`OMNI-060`) + corrección de diálogo OS en `OmniTube5ScanWorker`** listo para commit y push.
- **Fase activa**: Fase 6 (`OMNI-060` IMPLEMENTED con 33/33 suites automatizadas, arranque real GUI, ZIP portable y regresión VST3 VERIFIED) -> siguiente: prueba física en Behringer UMC204HD o Fase 7 (`OMNI-070` Tone Lab FFT y mantenimiento).
- **Tarea actualmente en desarrollo**: `OMNI-060` (cerrando entrega y sincronización).
- **Estado exacto de tareas**:
  - `OMNI-000`, `OMNI-001`, `OMNI-002`: **VERIFIED**
  - `OMNI-003`: **VERIFIED (remoto privado)** — `fabi799/OmniTube5` sincronizado; CI `.github/workflows/ci.yml` pendiente de fijar SHAs completos
  - `OMNI-010`–`OMNI-060`: **IMPLEMENTED** (compilaciones Debug WASAPI y Release ASIO, 33/33 suites automatizadas, arranque real GUI de Debug y `dist/stable`, `OmniTube5ScanWorker` sin diálogos emergentes, ZIP portable y sonda real `OmniTube5Vst3Probe` VERIFIED; pendientes pruebas físicas con **Behringer UMC204HD** + micrófono + guitarra **Squier Affinity Stratocaster HSS** + preset real de AmpliTube 5).
- **Archivos creados/modificados en este hito (`OMNI-060` + fix `ScanWorker`)**:
  - `src/amplitube/scan_worker_main.cpp` (`SetErrorMode` + `SetThreadErrorMode` en Windows para suprimir el diálogo «Imagen incorrecta 0xc000012f» al escanear `.vst3` corruptos)
  - `src/core/AppPaths.h/.cpp` (`getPracticeDir()`, `getRecordingsDir()`)
  - `src/practice/MetronomeEngine.h/.cpp` (`SpeedTrainerConfig` ascendente/descendente + `ppqPosition` y `completedBars`)
  - `src/amplitube/Vst3PluginHost.h/.cpp` (`setPlayHead` para sincronización de tempo VST3)
  - `src/practice/BackingTrackPlayer.h/.cpp` (reproductor WAV/FLAC/OGG/MP3 con forma de onda, bucle A-B, velocidad 0.5x–1.5x, biblioteca JSON atómica, post-VST3 y aislado del DI)
  - `src/practice/SessionRecorder.h/.cpp` (grabador lock-free SPSC `AbstractFifo` + hilo escritor WAV 24-bit PCM / 32-bit Float DI mono + Wet estéreo simultáneos con marcadores y cierre seguro)
  - `src/practice/PracticeSessionTracker.h/.cpp` (seguimiento manual de sesiones de práctica con persistencia atómica)
  - `src/audio/AudioEngine.h/.cpp` (`HostPlayHead`, integración de `BackingTrackPlayer` y `SessionRecorder` sin I/O en el hilo RT)
  - `src/ui/PracticeComponent.h/.cpp`, `src/ui/MainComponent.h/.cpp`, `src/main.cpp`, `CMakeLists.txt` (6.ª pestaña operativa «Práctica y Grabación» con arrastrar y soltar)
  - `tests/CoreTests.cpp` (`SpeedTrainerAndPlayHeadTests`, `BackingTrackPlayerTests`, `SessionRecorderTests`, `PracticeSessionTrackerTests`)
  - `ROADMAP.md`, `HANDOFF.md`, `TEST_REPORT.md`, `ARCHITECTURE.md`, `CHANGELOG.md`
- **Funcionalidades realmente verificadas**:
  - Compilación Debug WASAPI y Release ASIO x64 sin errores.
  - `OmniTube5Tests`: **33/33 suites PASS (0 fallos)** en Debug (`1.01 s`) y Release (`0.40 s`), sin ningún diálogo emergente de Windows.
  - Arranque real de GUI verificado: `build/Debug/OmniTube5.exe` y `dist/stable/OmniTube5.exe` (`RUNNING OK, Responding=True`).
  - Empaquetado portable: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (`SHA-256: 37aeee29b0a308ce23ea302b2cba74e4d871eba578fc179cd2724d82d63a7d4f`).
  - Regresión `OmniTube5Vst3Probe.exe` contra `AmpliTube 5.vst3` v5.10.9: **PASS** (`deltaRMS = 0.00 dB`, `13752` bytes, `7` muestras de latencia).
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` (Release x64 con WASAPI + ASIO).
- **Errores pendientes**: ninguno en compilación ni pruebas automatizadas.
- **Próxima acción concreta**:
  - Prueba física guiada en **Behringer UMC204HD** (aislamiento de entrada guitarra/micro, OmniTune, AmpliTube 5 VST3, backing tracks y grabación DI+Wet) o iniciar **Fase 7 (`OMNI-070` — Tone Lab FFT, quintaje y mantenimiento)**.
- **Siguientes tres tareas recomendadas**:
  1. Verificación física del núcleo (`OMNI-010`–`OMNI-060`) con Behringer UMC204HD + guitarra real + AmpliTube 5.
  2. `OMNI-070` (Fase 7): Tone Lab (analizador FFT en tiempo real, respuesta espectral DI vs Wet, asistente de quintaje y mantenimiento).
  3. Añadir `.github/workflows/ci.yml` con acciones externas fijadas a commits SHA completos verificados (`OMNI-003`).
