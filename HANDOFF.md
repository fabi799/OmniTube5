# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-07
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`); hito de **Fase 7 (`OMNI-070` — Tone Lab, Quintaje, Tensión y Gestión de Guitarras)** listo para commit y push.
- **Fase activa**: Fase 7 (`OMNI-070` IMPLEMENTED con 40/40 suites automatizadas, arranque real GUI, ZIP portable y regresión VST3 VERIFIED) -> siguiente: **Fase 8 (`OMNI-080` — MIDI, Reamping, Looper y Teoría)** o verificación física guiada.
- **Tarea actualmente en desarrollo**: `OMNI-070` (cerrando entrega y sincronización).
- **Estado exacto de tareas**:
  - `OMNI-000`, `OMNI-001`, `OMNI-002`: **VERIFIED**
  - `OMNI-003`: **VERIFIED (remoto privado)** — `fabi799/OmniTube5` sincronizado; CI `.github/workflows/ci.yml` pendiente de fijar SHAs completos
  - `OMNI-010`–`OMNI-070`: **IMPLEMENTED** (compilaciones Debug WASAPI y Release ASIO, 40/40 suites automatizadas, arranque real GUI de Debug y `dist/stable`, ZIP portable y sonda real `OmniTube5Vst3Probe` VERIFIED; pendientes pruebas físicas con **Behringer UMC204HD** + micrófono + guitarra **Squier Affinity Stratocaster HSS** + preset real de AmpliTube 5).
- **Archivos creados/modificados en este hito (`OMNI-070`)**:
  - `src/audio/AudioEngine.h/.cpp` (ring-buffer `wetRingBuffer` lock-free de 65536 muestras pre-metrónomo/pre-backing-track y `copyRecentWetSamples`)
  - `src/tonelab/ToneLabAnalyzer.h/.cpp` (FFT radix-2 calibrado a 0 dBFS con ventanas Hann y Blackman-Harris, centroide espectral, 6 bandas, análisis de ruido/red 50 Hz, sustain T20/T40 con guardia de piso de ruido, osciloscopio disparado, comparador de pastillas HSS con igualación de nivel RMS y `SpectrumSmoother`)
  - `src/tonelab/IntonationAndTension.h/.cpp` (asistente de quintaje traste 12 armónico vs pulsada sin inventar vueltas de tornillo + calculadora física de tensión por ecuación de Mersenne)
  - `src/tonelab/GuitarProfileManager.h/.cpp` (perfiles independientes de guitarra e historial de mantenimiento con precarga honesta únicamente de datos conocidos de Squier Affinity Stratocaster HSS)
  - `src/ui/ToneLabComponent.h/.cpp`, `src/ui/MainComponent.h/.cpp`, `CMakeLists.txt` (7.ª pestaña operativa «Tone Lab y Guitarra» con 3 sub-pestañas)
  - `tests/CoreTests.cpp` (`ToneLabFftAndNoiseTests`, `IntonationAndTensionTests`, `GuitarProfileManagerTests`)
  - `ROADMAP.md`, `HANDOFF.md`, `TEST_REPORT.md`, `ARCHITECTURE.md`, `CHANGELOG.md`
- **Funcionalidades realmente verificadas**:
  - Compilación Debug WASAPI y Release ASIO x64 sin errores.
  - `OmniTube5Tests`: **40/40 suites PASS (0 fallos)** en Debug (`0.88 s`) y Release (`0.48 s`).
  - Arranque real de GUI verificado: `build/Debug/OmniTube5.exe` y `dist/stable/OmniTube5.exe` (`GUI OK, Responding=True`).
  - Empaquetado portable: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (`SHA-256: 202533a5cfccdfdc0765aa4bc9510d9687e525e08281bb18ecd30cda319e961f`).
  - Regresión `OmniTube5Vst3Probe.exe` contra `AmpliTube 5.vst3` v5.10.9: **PASS** (`deltaRMS = 0.00 dB`, `13752` bytes, `7` muestras de latencia).
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` (Release x64 con WASAPI + ASIO).
- **Errores pendientes**: ninguno en compilación ni pruebas automatizadas.
- **Próxima acción concreta**:
  - Iniciar **Fase 8 (`OMNI-080` — MIDI, Reamping offline/RT sobre tomas DI, Looper sincronizado al compás y Teoría interactiva)** o realizar prueba física guiada con **Behringer UMC204HD** y **Squier Affinity Stratocaster HSS**.
- **Siguientes tres tareas recomendadas**:
  1. `OMNI-080` (Fase 8): Reamping DI -> AmpliTube VST3 (conservando siempre el DI original), Looper sincronizado al compás, MIDI Learn/Program Change y herramientas de teoría musical (diapasón interactivo, escalas, acordes).
  2. `OMNI-090` (Fase 9): Acabado, instalador, actualizador seguro con verificación SHA-256 y `.github/workflows/ci.yml` con acciones fijadas a SHAs completos.
  3. Verificación física del núcleo (`OMNI-010`–`OMNI-070`) con Behringer UMC204HD + guitarra real + AmpliTube 5.
