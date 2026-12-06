# Informe de pruebas — OmniTube 5

Registro real de comprobaciones, compilaciones y pruebas ejecutadas. Ningún resultado se inventa ni se asume sin ejecución real.

## Entorno evaluado (2026-12-06)

- **Sistema operativo**: Windows 11 x64 (`C:\`, `D:\`)
- **Git**: `C:\Program Files\Git\cmd\git.exe` (`git version 2.56.1.windows.2`)
- **GitHub CLI**: `C:\Program Files\GitHub CLI\gh.exe` (`gh version 2.106.1`), no autenticado (`You are not logged into any GitHub hosts`)
- **Toolchain C++**: **AUSENTE** (sin MSVC/Visual Studio, sin CMake, sin Windows SDK headers/libs)
- **Software/hardware de audio detectado localmente**:
  - `AmpliTube 5` v5.10.9 (`C:\Program Files\IK Multimedia\AmpliTube 5\AmpliTube 5.exe`)
  - `AmpliTube 5.vst3` (`C:\Program Files\Common Files\VST3\AmpliTube 5.vst3`)
  - `UMC ASIO Driver` registrado en `HKLM:\SOFTWARE\ASIO` (`{0351302F-B1F1-4A5D-8613-787F77C20EA4}`)

## Registro de comprobaciones ejecutadas

| Fecha | Comando | Área evaluada | Resultado | Limitaciones / Observaciones |
|---|---|---|---|---|
| 2026-12-06 | `git init -b main` + `git check-ignore -v -- references/CarpetaDePrueba/archivo.txt` + `git ls-files -- references/` | Inicialización Git y exclusión de referencias (`OMNI-000`) | **PASS** | `.gitignore:2:/references/` confirmado; `ls-files -- references/` devolvió 0 rutas. |
| 2026-12-06 | Auditoría local de `references/` (`git rev-parse HEAD`, `LICENSE*`, `JUCE.spdx.json`) | Revisiones y licencias de referencias (`OMNI-001`) | **PASS** | JUCE 9.0.6 (`654bdbc7...`, AGPLv3/Commercial; VST3 SDK 3.8.0 MIT; ASIO SDK 2.3 GPLv3/Steinberg), AmpForge (`77032009...`), Plectrify (`ed4baf26...`), PitchDetectorTuner (`c66080af...`, MIT), GuitarToolkit (`e28150fb...`, MIT). |
| 2026-12-06 | `gh auth status` (fuera de sandbox) | Autenticación GitHub (`OMNI-000`) | **BLOCKED** | No hay sesión iniciada en `gh`; el desarrollo continúa en Git local (§28, §29). |
| 2026-12-06 | Detección de compiladores/SDK (`vswhere`, registro, `PATH`, `C:\`, `D:\`) | Requisitos de compilación C++20 (`OMNI-001`, `OMNI-002`) | **BLOCKED** | No hay compilador C++ ni CMake ni Windows SDK instalados. Requiere autorización del usuario (§21, §25). |
| 2026-12-06 | `[System.Management.Automation.Language.Parser]::ParseFile(...)` sobre `scripts/*.ps1` | Sintaxis PowerShell 5.1 de `setup.ps1`, `build.ps1`, `test.ps1`, `package.ps1` | **PASS** | 0 errores de sintaxis en los 4 scripts. |
| 2026-12-06 | `powershell -ExecutionPolicy Bypass -File .\scripts\setup.ps1` | Diagnóstico reproducible de entorno (solo lectura) | **PASS (exit 2 esperado)** | Detecta correctamente Git, `gh`, `references\JUCE`, `AmpliTube 5.exe`, `AmpliTube 5.vst3`, `UMC ASIO Driver` y reporta falta de CMake/MSVC/Windows SDK sin instalar nada automáticamente. |

## Pruebas pendientes (NO verificadas todavía)

- [ ] Compilación Debug y Release x64 con MSVC + CMake + JUCE 9.0.6 (`OMNI-002`).
- [ ] Ejecución de `OmniTube5Tests.exe` (`AudioMathTests`, matriz de regresión §32.1 de `RecoveryJournalTests`, `AmpliTubeLocatorTests`) (`OMNI-002`).
- [ ] PoC ejecutable de detección, instanciación, editor nativo, procesamiento DI, `getStateInformation`/`setStateInformation` y restauración en nueva instancia con `AmpliTube 5.vst3` (`OMNI-001`, `OMNI-020`).
- [ ] Verificación de audio físico con **Behringer UMC204HD** en WASAPI compartido/exclusivo y ASIO (`OMNI-010`).
- [ ] Verificación cuantitativa de afinador con señales sintéticas y con guitarra real Squier Affinity Stratocaster HSS (`OMNI-040`).
