# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-06
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`); commit de Fase 2 (`OMNI-020`) en curso
- **Fase activa**: Fase 2 (`OMNI-020` IMPLEMENTED, pendiente validación manual GUI/UMC204HD) -> siguiente: Fase 3 (`OMNI-030` Mis sonidos / escenas) y Fase 4 (`OMNI-040` OmniTune)
- **Tarea actualmente en desarrollo**: `OMNI-020` (cerrando entrega y pruebas automatizadas)
- **Estado exacto de tareas**:
  - `OMNI-000`, `OMNI-001`, `OMNI-002`: **VERIFIED**
  - `OMNI-003`: **VERIFIED (remoto privado)** — `fabi799/OmniTube5` sincronizado; CI `.github/workflows/ci.yml` pendiente de fijar SHAs completos
  - `OMNI-010`: **IMPLEMENTED** (`AudioEngine` con WASAPI + ASIO y enrutado completo; pendiente prueba física con Behringer UMC204HD)
  - `OMNI-020`: **IMPLEMENTED** (`AudioEngine`+`Vst3PluginHost`, `OmniTube5ScanWorker.exe`, `PluginEditorWindow`, `StandaloneLauncher`, Modo Seguro interactivo y 11/11 tests VERIFIED; pendiente verificación manual interactiva del editor gráfico de AmpliTube 5 con un preset personal y UMC204HD)
- **Archivos creados/modificados en este hito (`OMNI-020`)**:
  - `src/amplitube/Vst3PluginHost.h/.cpp`, `src/amplitube/scan_worker_main.cpp`, `src/amplitube/StandaloneLauncher.h/.cpp`
  - `src/audio/AudioEngine.h/.cpp`
  - `src/ui/PluginEditorWindow.h/.cpp`, `src/ui/MainComponent.h/.cpp`, `src/ui/MainWindow.h/.cpp`, `src/main.cpp`
  - `CMakeLists.txt`, `scripts/build.ps1`, `scripts/package.ps1`, `tests/CoreTests.cpp`
  - `ARCHITECTURE.md`, `TEST_REPORT.md`, `ROADMAP.md`, `CHANGELOG.md`, `HANDOFF.md`
- **Funcionalidades realmente verificadas**:
  - Compilación Debug WASAPI y Release ASIO x64 sin errores.
  - `OmniTube5Tests`: **11/11 suites PASS (0 fallos)** en Debug y Release (`AudioMath`, `RecoveryJournal` §32.1, `AmpliTubeLocator`, `PluginHostAudioRoutingTests`, `ScanWorkerSubprocessTests`).
  - `OmniTube5ScanWorker.exe` sobre `AmpliTube 5.vst3` real: `SCAN_EXIT=0` (XML válido con `AmpliTube 5`, `IK Multimedia`, `5.10.9`).
  - `OmniTube5Vst3Probe.exe` sobre `AmpliTube 5.vst3` real: `PASS` (`13752` bytes, `deltaRMS = 0.00 dB`).
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` (Release x64 con WASAPI + ASIO).
- **Errores pendientes**: ninguno en compilación ni pruebas automatizadas.
- **Próxima acción concreta**:
  - Probar manualmente `dist/stable/OmniTube5.exe` con la **Behringer UMC204HD**: cargar `AmpliTube 5 (VST3)`, abrir el editor nativo, elegir uno de tus presets, desactivar `MUTE DE EMERGENCIA`, guardar snapshot, cambiar preset, restaurar snapshot y verificar tras reinicio (§9.8).
- **Siguientes tres tareas recomendadas**:
  1. `OMNI-030` (Fase 3): biblioteca «Mis sonidos» (navegador solo lectura de presets de AmpliTube + gestor de escenas con nombre, categorías, favoritos, búsqueda, etiquetas, recuperación de última escena y copia de seguridad opcional de presets originales).
  2. `OMNI-040` (Fase 4): afinador profesional `OmniTune` integrando y validando cuantitativamente el núcleo DSP MIT de `PitchDetectorTuner` (YIN/MPM), aguja fluida, estroboscopio real y afinaciones.
  3. Añadir `.github/workflows/ci.yml` con acciones externas fijadas a commits SHA completos verificados (`OMNI-003`).
