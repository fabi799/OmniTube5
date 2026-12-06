# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-06
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`); commit de Fase 3 (`OMNI-030`) en curso
- **Fase activa**: Fase 3 (`OMNI-030` IMPLEMENTED con 14/14 tests VERIFIED) -> siguiente: Fase 4 (`OMNI-040` Afinador profesional OmniTune)
- **Tarea actualmente en desarrollo**: `OMNI-030` (cerrando entrega y pruebas automatizadas)
- **Estado exacto de tareas**:
  - `OMNI-000`, `OMNI-001`, `OMNI-002`: **VERIFIED**
  - `OMNI-003`: **VERIFIED (remoto privado)** — `fabi799/OmniTube5` sincronizado; CI `.github/workflows/ci.yml` pendiente de fijar SHAs completos
  - `OMNI-010`: **IMPLEMENTED** (`AudioEngine` con WASAPI + ASIO; pendiente prueba física con Behringer UMC204HD)
  - `OMNI-020`: **IMPLEMENTED** (host VST3, editor nativo, `ScanWorker`, Standalone handoff y Modo Seguro implementados y probados en headless/tests; pendiente prueba manual interactiva del editor gráfico)
  - `OMNI-030`: **IMPLEMENTED** (`SceneManager`, `PresetBackup` solo lectura, `AppSettings`, pestaña «Mis sonidos», formulario «Guardar sonido en OmniTube» y 14/14 tests VERIFIED; pendiente aceptación manual §9.8 con preset real del usuario y reinicio)
- **Archivos creados/modificados en este hito (`OMNI-030`)**:
  - `src/core/AppSettings.h/.cpp`, `src/amplitube/PresetBackup.h/.cpp`, `src/scenes/SceneManager.h/.cpp`
  - `src/ui/MySoundsComponent.h/.cpp`, `src/ui/MainComponent.h/.cpp`, `src/ui/MainWindow.h/.cpp`, `src/main.cpp`
  - `CMakeLists.txt`, `tests/CoreTests.cpp`, `ARCHITECTURE.md`, `TEST_REPORT.md`, `ROADMAP.md`, `CHANGELOG.md`, `HANDOFF.md`
- **Funcionalidades realmente verificadas**:
  - Compilación Debug WASAPI y Release ASIO x64 sin errores.
  - `OmniTube5Tests`: **14/14 suites PASS (0 fallos)** en Debug (`0.39 s`) y Release (`0.39 s`), incluyendo `SceneManagerTests` (27/27), `PresetBackupTests` (10/10) y `AppSettingsTests` (9/9).
  - Regresión `OmniTube5Vst3Probe.exe` contra `AmpliTube 5.vst3` v5.10.9: **PASS** (`deltaRMS = 0.00 dB`).
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` (Release x64 con WASAPI + ASIO).
- **Errores pendientes**: ninguno en compilación ni pruebas automatizadas.
- **Próxima acción concreta**:
  - Implementar **Fase 4 (`OMNI-040` — Afinador profesional OmniTune)**: integrar el núcleo DSP MIT de `references/PitchDetectorTuner/Source/DSP/` (YIN + MPM con avisos MIT en `third_party/` y `THIRD_PARTY_LICENSES.md`), ring-buffer lock-free desde señal DI limpia en `AudioEngine`, aguja fluida (−50 a +50 cents), estroboscopio digital real, afinaciones estándar/drop/abiertas, mute durante afinación y validación cuantitativa automatizada (§10.3).
- **Siguientes tres tareas recomendadas**:
  1. `OMNI-040` (Fase 4): Afinador profesional `OmniTune` + validación cuantitativa (sinusoides, armónicos, ruido, silencio, clipping, rango 30–1500 Hz).
  2. `OMNI-050` (Fase 5): Metrónomo por reloj de muestras + Dashboard de uso diario + pruebas de regresión.
  3. Prueba física guiada con **Behringer UMC204HD** + **Squier Affinity Stratocaster HSS** para marcar `VERIFIED` `OMNI-010`, `OMNI-020` y `OMNI-030`.
