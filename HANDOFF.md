# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-07
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`); hito de **Aislamiento de Entrada de Guitarra + Fase 5 (`OMNI-050`)** listo para commit y push.
- **Fase activa**: Fase 5 (`OMNI-050` IMPLEMENTED con 25/25 suites automatizadas, paquete portable y regresión VST3 VERIFIED) -> siguiente: prueba física en Behringer UMC204HD (guitarra + micro) y Fase 6 (`OMNI-060`).
- **Tarea actualmente en desarrollo**: `OMNI-050` (cerrando entrega y sincronización).
- **Estado exacto de tareas**:
  - `OMNI-000`, `OMNI-001`, `OMNI-002`: **VERIFIED**
  - `OMNI-003`: **VERIFIED (remoto privado)** — `fabi799/OmniTube5` sincronizado; CI `.github/workflows/ci.yml` pendiente de fijar SHAs completos
  - `OMNI-010`, `OMNI-020`, `OMNI-030`, `OMNI-040`, `OMNI-050`: **IMPLEMENTED** (todas las compilaciones Debug WASAPI y Release ASIO, 25/25 suites de pruebas automatizadas, `OmniTube5ScanWorker`, ZIP portable y sonda real `OmniTube5Vst3Probe` VERIFIED; pendientes pruebas físicas/GUI con **Behringer UMC204HD** + micrófono + guitarra **Squier Affinity Stratocaster HSS** + preset real de AmpliTube 5).
- **Archivos creados/modificados en este hito (`OMNI-050` + aislamiento de entrada de guitarra)**:
  - `src/core/AppSettings.h/.cpp` (`guitarInputChannelIndex` persistido en `settings.json`)
  - `src/practice/MetronomeEngine.h/.cpp` (metrónomo por reloj de muestras: BPM 30–300, Tap Tempo, compases, subdivisiones 1–4, acento, swing, count-in 0–2 compases, volumen seguro, telemetría lock-free)
  - `src/audio/AudioEngine.h/.cpp` (`computeActiveCallbackSlot`, `setGuitarInputChannel`, apertura de 2 entradas para UMC204HD, aislamiento estricto de canal DI hacia `OmniTune` y `AmpliTube 5 VST3`, mezcla de metrónomo post-VST3 fuera del ring-buffer DI)
  - `src/ui/DashboardComponent.h/.cpp` (pestaña `Inicio` con datos reales de audio/entrada/latencia/CPU/XRuns, AmpliTube/escena, OmniTune/guitarra y metrónomo interactivo con barra visual de pulsos)
  - `src/ui/SettingsComponent.h/.cpp` (pestaña `Ajustes` con selector de entrada de guitarra sincronizado, acceso a ajustes de audio, perfil de guitarra, arranque seguro y diagnóstico real copiable)
  - `src/ui/MainComponent.h/.cpp`, `src/main.cpp`, `CMakeLists.txt` (selector persistente `Entrada Guitarra:` en la barra maestra + 5 pestañas operativas reales)
  - `tests/CoreTests.cpp` (`GuitarInputChannelIsolationTests` + `MetronomeEngineTests`)
  - `ARCHITECTURE.md`, `TEST_REPORT.md`, `ROADMAP.md`, `CHANGELOG.md`, `HANDOFF.md`
- **Funcionalidades realmente verificadas**:
  - Compilación Debug WASAPI y Release ASIO x64 sin errores.
  - `OmniTube5Tests`: **25/25 suites PASS (0 fallos)** en Debug (`0.74 s`) y Release (`0.37 s`), incluyendo prueba de aislamiento de micrófono (1000 Hz en IN 1 sin cruce hacia `OmniTune` afinando E2 82.41 Hz en IN 2) y precisión de reloj de muestras del metrónomo (24000 muestras/pulso exactas en 16 pulsos a 120 BPM / 48 kHz, cero cruce al DI).
  - Empaquetado portable: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (`SHA-256: 19a63110a50b3d34d584846a4cc1d9eb450a62bb47b4588965d3753b8d248b6c`).
  - Arranque real verificado de `build/Debug/OmniTube5.exe` y `dist/stable/OmniTube5.exe` (`RUNNING OK, Responding=True`, corregido el bug de `CMAKE_CL_SHOWINCLUDES_PREFIX` en Windows en español que dejaba `.obj` desfasados en Ninja).
  - Regresión `OmniTube5Vst3Probe.exe` contra `AmpliTube 5.vst3` v5.10.9: **PASS** (`deltaRMS = 0.00 dB`, `13752` bytes, `7` muestras de latencia).
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` (Release x64 con WASAPI + ASIO).
- **Errores pendientes**: ninguno en compilación ni pruebas automatizadas.
- **Próxima acción concreta**:
  - Realizar prueba física guiada con `dist/stable/OmniTube5.exe` en **Behringer UMC204HD** (comprobando selector `Entrada Guitarra:` para aislar el micrófono, `OmniTune` con la guitarra real, carga/editor de `AmpliTube 5.vst3`, guardado de escena y metrónomo) y luego iniciar **Fase 6 (`OMNI-060`)**.
- **Siguientes tres tareas recomendadas**:
  1. Verificación física del núcleo (`OMNI-010`–`OMNI-050`) con Behringer UMC204HD + micrófono + Squier Affinity Stratocaster HSS + AmpliTube 5.
  2. `OMNI-060` (Fase 6): reproductor de pistas de acompañamiento / práctica (A-B loop, cambio de velocidad/tono) y grabador rápido DI + Wet.
  3. Añadir `.github/workflows/ci.yml` con acciones externas fijadas a commits SHA completos verificados (`OMNI-003`).
