# Changelog — OmniTube 5

Todos los cambios relevantes del proyecto se registran aquí siguiendo [Semantic Versioning](https://semver.org/).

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

### Bloqueos conocidos
- Compilación y ejecución de pruebas C++ pendientes de instalación autorizada de Visual Studio Build Tools (MSVC x64 + Windows 11 SDK) y CMake.
- Sincronización con repositorio privado remoto `OmniTube5` pendiente de autenticación con `gh auth login`.
