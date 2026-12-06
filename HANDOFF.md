# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-06
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` (repositorio Git local inicializado en esta sesión; commit de Fase 0 en curso, sin remoto `origin` todavía)
- **Fase activa**: Fase 0 (Preparación y base compilable)
- **Tarea actualmente en desarrollo**: `OMNI-001` / `OMNI-002` (bloqueadas localmente en compilación)
- **Estado exacto de tareas**:
  - `OMNI-000`: **VERIFIED (local)** — inventario real, Git local `main`, verificación `.gitignore` (`references/` excluido), creación de los 7 documentos faltantes de continuidad. Remoto GitHub (`OMNI-003`) pendiente de `gh auth login`.
  - `OMNI-001`: **BLOCKED** — `ADR-0001` completado en `DECISIONS.md` con auditoría de las 5 referencias locales y licencias SPDX exactas; PoC compilable bloqueada por falta de MSVC/Windows SDK/CMake.
  - `OMNI-002`: **BLOCKED (IMPLEMENTED sin compilar)** — CMake fijado a JUCE 9.0.6 (`654bdbc7a9db0dae90849b44abe91f339e9f0768`), scripts PowerShell 5.1 (`setup/build/test/package`), `omnitube_core`, `OmniTube5` y `OmniTube5Tests` implementados en código fuente, pero sin compilar ni ejecutar todavía por ausencia de toolchain C++.
- **Archivos creados/modificados en esta sesión**:
  - Raíz: `VERSION`, `ARCHITECTURE.md`, `THIRD_PARTY_LICENSES.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md`, `README.md`, `TEST_REPORT.md`, `DECISIONS.md`, `AGENTS.md`, `ROADMAP.md`, `HANDOFF.md`, `CMakeLists.txt`
  - CMake/Scripts: `cmake/Dependencies.cmake`, `scripts/setup.ps1`, `scripts/build.ps1`, `scripts/test.ps1`, `scripts/package.ps1`
  - Código fuente: `src/core/OmniTubeVersion.h.in`, `src/core/AudioMath.h`, `src/core/AppPaths.h/.cpp`, `src/core/RecoveryJournal.h/.cpp`, `src/amplitube/AmpliTubeLocator.h/.cpp`, `src/audio/AudioEngine.h/.cpp`, `src/ui/OmniLookAndFeel.h/.cpp`, `src/ui/MainComponent.h/.cpp`, `src/ui/MainWindow.h/.cpp`, `src/main.cpp`
  - Pruebas: `tests/TestMain.cpp`, `tests/CoreTests.cpp`
- **Funcionalidades realmente verificadas**:
  - Inicialización Git local (`main`) con identidad local temporal (`OmniTube5 Local <omnitube5@local.invalid>`) y exclusión verificada de `references/`.
  - Auditoría de revisiones y licencias SPDX de `JUCE` 9.0.6, `AmpForge`, `Plectrify`, `PitchDetectorTuner` y `GuitarToolkit`.
  - Validación sintáctica PowerShell 5.1 de los 4 scripts y ejecución real de `scripts/setup.ps1` (detectó `AmpliTube 5.exe`, `AmpliTube 5.vst3` y `UMC ASIO Driver`).
- **Estado de compilación**: **NO COMPILADO** (sin ejecutable estable ni de desarrollo todavía; bloqueado por ausencia de MSVC/Windows SDK/CMake).
- **Último ejecutable estable disponible**: ninguno.
- **Último comando ejecutado**: `powershell -ExecutionPolicy Bypass -File .\scripts\setup.ps1` (exit 2 esperado: falta CMake/MSVC/Windows SDK).
- **Resultado de las últimas pruebas**: sintaxis PowerShell PASS (4/4); `setup.ps1` PASS; `OmniTube5Tests` pendiente de compilación.
- **Errores / bloqueos pendientes**:
  1. **Toolchain C++20 ausente**: faltan Visual Studio Build Tools (MSVC x64 + Windows 11 SDK) y CMake (>= 3.22). Requiere autorización explícita del usuario antes de instalar (§21, §25).
  2. **GitHub CLI no autenticado**: `gh auth status` sin sesión; impide crear/vincular el repositorio privado `OmniTube5` y configurar CI.
- **Decisiones técnicas recientes**:
  - `ADR-0001` (provisional): C++20 + JUCE 9.0.6 (`654bdbc7...`, `LANGUAGES C CXX`) + CMake + MSVC x64; WASAPI por defecto (`OMNITUBE_ENABLE_ASIO=OFF`), ASIO nativo activable con `-EnableAsio` usando headers ASIO SDK 2.3 incluidos en JUCE 9.0.6.
- **Próxima acción concreta**:
  1. Tras autorización del usuario para instalar MSVC Build Tools + Windows 11 SDK + CMake, ejecutar `.\scripts\setup.ps1`, compilar `.\scripts\build.ps1 -Config Debug -JuceDir .\references\JUCE` y ejecutar `.\scripts\test.ps1 -Config Debug`.
- **Siguientes tres tareas recomendadas**:
  1. Compilar y verificar `OMNI-002` (Debug/Release x64 + `OmniTube5Tests` en verde).
  2. Ejecutar PoC real de `AmpliTube 5.vst3` (`OMNI-001` / `OMNI-020`: detección, instanciación, editor nativo, procesamiento DI, `getStateInformation`/`setStateInformation` y restauración en nueva instancia).
  3. Tras `gh auth login`, crear/vincular repositorio privado `OmniTube5`, sincronizar commits y añadir `.github/workflows/ci.yml` con SHAs completos verificados (`OMNI-003`).
