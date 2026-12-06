# DECISIONS — OmniTube5

Registro de decisiones arquitectónicas (ADR). Estado actual: **ADR-0001 PROVISIONAL** (arquitectura fijada tras auditoría de referencias locales; PoC compilable bloqueada localmente hasta instalar MSVC/Windows SDK/CMake). Las preferencias y requisitos de `PROJECT_SPEC.md` siguen vigentes.

## ADR-0001 — Arquitectura y dependencias iniciales

- **Estado**: PROVISIONAL (bloqueado localmente en compilación de PoC por ausencia de toolchain C++/CMake/Windows SDK).
- **Fecha**: 2026-12-06.
- **Tarea**: `OMNI-001`.
- **Decisión**: Desarrollar OmniTube 5 como aplicación nativa de escritorio en **C++20 + JUCE 9.0.6 (commit fijado `654bdbc7a9db0dae90849b44abe91f339e9f0768`, `LANGUAGES C CXX`) + CMake (>= 3.22) + MSVC x64 (Windows 11 x64)**, usando directamente las APIs oficiales de JUCE (`AudioDeviceManager`, `AudioPluginFormatManager`, `VST3PluginFormat`, `AudioPluginInstance`, inspiradas en `extras/AudioPluginHost`) sin hacer fork de AmpForge ni Plectrify.
- **Alternativas descartadas**:
  - **Fork de AmpForge**: descartado como base directa porque acopla OmniTube 5 a su UI de pedalboard, añade headers VST2 innecesarios, usa JUCE 8.0.2 flotante y está bajo `AGPL-3.0`. Se conserva solo como referencia de patrones (p. ej., subproceso `ScanWorker`).
  - **Fork de Plectrify**: descartado porque su interfaz Svelte 5 + WebView2 introduce un segundo ecosistema (Node/pnpm/WebView2) con alto coste de adaptación y licencia `AGPL-3.0`.
  - **Mezclar C#/WPF (GuitarToolkit)**: descartado por duplicar runtime/UI y no ofrecer alojamiento VST3/ASIO nativo de baja latencia.
- **Evaluación acotada de referencias locales (§30.3)**:

| Repositorio | URL oficial | Revisión / Commit exacto | Licencia verificada y alcance | Componentes candidatos | PoC / Estado | Compatibilidad | Esfuerzo adaptación | Riesgos | Decisión y motivo |
|---|---|---|---|---|---|---|---|---|---|
| **JUCE** | https://github.com/juce-framework/JUCE | `9.0.6` (`654bdbc7a9db0dae90849b44abe91f339e9f0768`, 2026-11-19) | `AGPL-3.0-only OR LicenseRef-JUCE-Commercial` (ejemplos `ISC`; `extras/AudioPluginHost` AGPL/Commercial). Incluye **VST3 SDK 3.8.0 (`MIT`)** y **ASIO SDK 2.3 (`LicenseRef-Steinberg-ASIO OR GPL-3.0-only`)** según `JUCE.spdx.json`. | `juce_audio_devices`, `juce_audio_processors`, `juce_audio_utils`, `juce_cryptography`, `juce_gui_basics`, `extras/AudioPluginHost` | PoC CMake/C++ preparada; compilación bloqueada por falta de MSVC/CMake local | Alta (Windows 11 x64, WASAPI, ASIO, VST3, C++20; exige `LANGUAGES C CXX`) | Bajo | Dual-license exige decisión antes de distribución pública; ASIO SDK exige GPLv3 o acuerdo Steinberg | **ADOPTAR (provisional)** como SDK único de audio, VST3 y UI nativa. |
| **AmpForge** | https://github.com/sakku116/ampforge | `77032009b14e7d91a95d557d59bdc5297f6a456a` (2026-09-19) | `AGPL-3.0` (JUCE 8.0.2 + ASIO SDK 2.3 + VST2 clean-room MIT) | Patrón `AmpForgeScanWorker` (escaneo aislado), lifecycle de host VST3 | Inspección de `README.md`, `LICENSE`, `CMakeLists.txt` | Media (Windows JUCE 8) | Alto si se forkea UI/modelo | Copyleft AGPLv3 y deuda de refactorizar UI ajena | **DESCARTAR como base**; consultar solo como referencia de `ScanWorker`. |
| **Plectrify** | https://github.com/patrickiel/plectrify | `ed4baf2619002bbc9509b4ad90f62f23d8006e0e` (2026-11-10) | `AGPL-3.0` (JUCE 8 + Svelte 5) | Gestión de sesiones/escenas (conceptual) | Inspección de `README.md` y árbol | Baja para UI nativa prevista | Muy alto (Svelte/pnpm/WebView) | Doble stack C++ + JS/WebView2 + AGPLv3 | **DESCARTAR como base**; solo referencia conceptual. |
| **PitchDetectorTuner** | https://github.com/mainstaudiolabs/pitch-detector-tuner | `c66080af1f05b71de561f9300778e90cd569f639` (2026-09-02) | `MIT` (Copyright 2026 Emiliano Tegli) | `Source/DSP/` (`PitchDetector.h`, `MpmPitchDetector`, `YinPitchDetector`, `NoteMapper`, `SignalConditioner.h`, `WindowedCorrelation.h`) sin dependencias UI y con buffers preasignados en `prepare()` | Inspección de headers DSP y `LICENSE`; validación cuantitativa pendiente en `OMNI-040` | Alta (C++20 puro, lock-free tras `prepare()`) | Bajo | Precisión real debe medirse con pruebas sintéticas y guitarra real (§10.3) | **CANDIDATO APROBADO para Fase 4 (`OMNI-040`)**, conservando aviso MIT. |
| **GuitarToolkit** | https://github.com/LuTiK1984/GuitarToolkit | `e28150fb7d585c12e4d537763ef0b13d5372de68` (2026-07-01) | `MIT` (Copyright 2026 LuTiK1984) | Referencia algorítmica de escalas/acordes/teoría | Inspección de `LICENSE` y commit | Baja (C#/WPF, no es host VST3) | Alto si se mezclaran stacks | Mezclar C#/WPF con C++/JUCE | **POSPONER a Fase 8 (`OMNI-080`)** solo como referencia de lógica musical. |

- **Estructura elegida, límites entre módulos y persistencia**:
  - `omnitube_core` (estática, sin UI): `src/core/` (`Version`, `AudioMath`, `AppPaths`, `RecoveryJournal`), `src/audio/` (`AudioEngine`), `src/amplitube/` (`AmpliTubeLocator`).
  - `OmniTube5` (GUI nativa JUCE 9): `src/ui/`, `src/main.cpp`.
  - `OmniTube5Tests` (consola CTest): `tests/`.
  - Persistencia propia en `%LOCALAPPDATA%\OmniTube5\` mediante `SHGetKnownFolderPath(FOLDERID_LocalAppData)` con JSON versionado (`schemaVersion: 1`), escritura atómica y SHA-256; presets originales de AmpliTube en `FOLDERID_Documents` estrictamente en solo lectura.
- **Política ASIO / WASAPI (§32.2)**:
  - `JUCE_WASAPI=1` habilitado siempre (soporta modos `shared`, `exclusive` y `sharedLowLatency`).
  - `OMNITUBE_ENABLE_ASIO` (opción CMake, por defecto `OFF` en el primer build limpio WASAPI): cuando se activa (`ON`), compila con `JUCE_ASIO=1` y `JUCE_ASIO_USE_EXTERNAL_SDK=0` usando los headers ASIO SDK 2.3 incluidos en JUCE 9.0.6 (`modules/juce_audio_devices/native/asio`). No requiere descargar SDK externo ni instalar drivers; el entorno local ya tiene registrado `UMC ASIO Driver`.
- **Toolchain / SDK / runtime y versiones objetivo**:
  - Windows 11 x64, MSVC (Visual Studio 2022/2026 Build Tools, C++20), Windows 10/11 SDK, CMake >= 3.22.
  - Estado local real (2026-12-06): Git `2.56.1.windows.2` y `gh 2.106.1` instalados; **MSVC, Windows SDK y CMake ausentes** (bloqueo registrado).
- **Dependencias, fuente, versión/commit, licencia y mecanismo de fijado**:
  - Única dependencia directa: `JUCE` (`https://github.com/juce-framework/JUCE.git`, tag `9.0.6`, commit fijado `654bdbc7a9db0dae90849b44abe91f339e9f0768`), declarada en `cmake/Dependencies.cmake` mediante `FetchContent` fijado al SHA completo de 40 caracteres y con opción offline `-DOMNITUBE_JUCE_DIR=<ruta>` para reutilizar un checkout local sin versionar `references/`.
- **Riesgos, consecuencias, criterio de reevaluación y próxima acción**:
  - **Riesgo 1 (Toolchain)**: hasta que el usuario autorice instalar MSVC Build Tools + Windows SDK + CMake, la PoC no puede compilarse ni ejecutarse localmente.
  - **Riesgo 2 (Crash VST3 en proceso)**: documentado en `ARCHITECTURE.md` y `KNOWN_ISSUES.md`; mitigado con `RecoveryJournal` (§32.1) y futuro `ScanWorker` en Fase 2.
  - **Riesgo 3 (Licencias)**: antes de cualquier publicación externa o Release pública se revisarán formalmente las obligaciones AGPLv3/GPLv3 vs. licencias comerciales JUCE/Steinberg.
  - **Criterio de cierre de ADR-0001**: compilar y pasar `OmniTube5Tests` + ejecutar PoC real con `AmpliTube 5.vst3` (detección, instanciación, editor, procesamiento DI, `getStateInformation`/`setStateInformation` y restauración en nueva instancia).

## Riesgos y alternativas evaluados (V7)

- C++/JUCE 9.0.6/CMake/MSVC queda seleccionado provisionalmente; licencias JUCE/ASIO verificadas sobre `JUCE.spdx.json` y `LICENSE.txt` locales; WASAPI habilitado por defecto y ASIO configurable vía `OMNITUBE_ENABLE_ASIO` (§32.2).
- Hosting VST3 en proceso documentado con `RecoveryJournal` (candidato, `last_known_good`, copia anterior, marcador previo `pending_attempt.json` y Modo Seguro sin bucle de recarga); el aislamiento de escaneo en subproceso no equivale a aislamiento de ejecución (§32.1).

