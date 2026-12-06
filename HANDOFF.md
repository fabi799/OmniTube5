# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-06
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`); último commit de código verificado `2fbd4cd`
- **Fase activa**: Transición de Fase 0 (VERIFIED) a Fase 1/2 (`OMNI-010` / `OMNI-020`)
- **Tarea actualmente en desarrollo**: `OMNI-020` (integración AmpliTube VST3 en `AudioEngine` + editor nativo + botón Standalone + `ScanWorker`)
- **Estado exacto de tareas**:
  - `OMNI-000`: **VERIFIED**
  - `OMNI-001`: **VERIFIED** (`ADR-0001 ACCEPTED`, PoC real contra `AmpliTube 5.vst3` v5.10.9 en verde)
  - `OMNI-002`: **VERIFIED** (Debug WASAPI + Release ASIO compilados, `OmniTube5Tests` 9/9 PASS en Debug y Release, paquete portable ZIP + SHA-256 generado)
  - `OMNI-003`: **VERIFIED (remoto privado)** — `fabi799/OmniTube5` creado (`isPrivate: true`) y `main` sincronizada; workflow CI `.github/workflows/ci.yml` pendiente de fijar SHAs completos
  - `OMNI-010`: **IMPLEMENTED** (`AudioEngine` compilado con WASAPI y ASIO; falta prueba física con Behringer UMC204HD)
  - `OMNI-020`: **IN_PROGRESS** (`Vst3PluginHost` probado contra `AmpliTube 5.vst3` real; falta integrar editor nativo en GUI, `ScanWorker` y botón Standalone)
- **Archivos modificados/añadidos en este hito**:
  - `cmake/Dependencies.cmake`, `CMakeLists.txt`, `src/resources/OmniTube5.rc.in`
  - `scripts/setup.ps1`, `scripts/build.ps1`, `scripts/test.ps1`, `scripts/package.ps1`
  - `src/core/AppPaths.cpp`, `src/amplitube/Vst3PluginHost.h`, `src/amplitube/Vst3PluginHost.cpp`
  - `tests/TestMain.cpp`, `tests/CoreTests.cpp`, `tests/Vst3ProbeMain.cpp`
  - `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `ROADMAP.md`, `CHANGELOG.md`, `AGENTS.md`, `HANDOFF.md`
- **Funcionalidades realmente verificadas**:
  - Compilación reproducible Windows x64 (`MSVC 14.44.35207`, `CMake 3.31.6-msvc6`, `Ninja 1.12.1`, `Windows 11 SDK 10.0.26100.0`, `JUCE 9.0.6` con `JUCE_MODULES_ONLY=ON`).
  - Pruebas deterministas `OmniTube5Tests`: 9/9 suites PASS (0 fallos) en Debug y Release (`AudioMath`, matriz §32.1 de `RecoveryJournal`, `AmpliTubeLocator` solo lectura con Unicode).
  - PoC real `OmniTube5Vst3Probe` contra `AmpliTube 5.vst3` v5.10.9: descubrimiento, instanciación mono->estéreo (`1/2`, latencia `7` muestras, `0` programas VST3, `2097` parámetros), procesamiento DI 440 Hz finita, captura opaca `13752` bytes validada en `RecoveryJournal`, descarga limpia y restauración en instancia nueva con `deltaRMS = 0.00 dB`.
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` (Release x64 con WASAPI + ASIO).
- **Último comando de compilación/prueba ejecutado**:
  - `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE -PromoteStable` -> PASS
  - `powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Release` -> PASS (9/9)
  - `.\build\Release\OmniTube5Vst3Probe.exe` -> PASS (`deltaRMS = 0.00 dB`)
- **Errores pendientes**: ninguno en compilación ni pruebas automatizadas.
- **Próxima acción concreta**: crear y verificar el repositorio privado `fabi799/OmniTube5` en GitHub y sincronizar la rama `main`.
- **Siguientes tres tareas recomendadas**:
  1. Integrar `Vst3PluginHost` dentro de `AudioEngine` + ventana de editor nativo de AmpliTube 5 + botón Abrir Standalone (liberando ASIO) + subproceso `ScanWorker` (`OMNI-020`).
  2. Probar físicamente `dist/stable/OmniTube5.exe` con **Behringer UMC204HD** en WASAPI y ASIO (`OMNI-010`).
  3. Implementar biblioteca de escenas «Mis sonidos» (`OMNI-030`) y afinador `OmniTune` reutilizando el núcleo DSP MIT de `PitchDetectorTuner` (`OMNI-040`).
