# Informe de pruebas — OmniTube 5

Registro real de comprobaciones, compilaciones y pruebas ejecutadas. Ningún resultado se inventa ni se asume sin ejecución real.

## Entorno evaluado (2026-12-06)

- **Sistema operativo**: Windows 11 x64 (`C:\`, `D:\`)
- **Git**: `C:\Program Files\Git\cmd\git.exe` (`git version 2.56.1.windows.2`)
- **GitHub CLI**: `C:\Program Files\GitHub CLI\gh.exe` (`gh version 2.106.1`), autenticado en cuenta `fabi799` (verificado fuera de sandbox)
- **Toolchain C++**: **INSTALADO Y VERIFICADO** — `MSVC 14.44.35207` (cl `19.44.35230.0`, VS 2022 BuildTools), `Windows 11 SDK 10.0.26100.0`, `CMake 3.31.6-msvc6`, `Ninja 1.12.1`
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

| 2026-12-06 | `powershell -ExecutionPolicy Bypass -File .\scripts\setup.ps1` (tras instalar BuildTools) | Diagnóstico completo de entorno | **PASS (exit 0)** | Detectados Git, `gh`, CMake `3.31.6-msvc6`, Ninja `1.12.1`, MSVC `14.44.35207`, Windows SDK `10.0.26100.0`, `references\JUCE`, `AmpliTube 5.exe`, `AmpliTube 5.vst3`, `UMC ASIO Driver`. |
| 2026-12-06 | `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Debug -JuceDir .\references\JUCE` | Compilación Debug x64 WASAPI (`OMNI-002`) | **PASS** | Compilados `omnitube_core`, `OmniTube5.exe` y `OmniTube5Tests.exe` (0 errores). |
| 2026-12-06 | `powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Debug` | Suite automatizada Debug (`OMNI-002`) | **PASS** | `9 test suites, 0 failures` (`AudioMathTests` 17/17, `RecoveryJournalTests` §32.1 46/46, `AmpliTubeLocatorTests` 10/10) en `0.21 s`. |
| 2026-12-06 | `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE -PromoteStable` | Compilación Release x64 con ASIO (`JUCE_ASIO=1`) + promoción estable | **PASS** | Compilados `OmniTube5.exe`, `OmniTube5Tests.exe` y `OmniTube5Vst3Probe.exe`; promovido a `dist/stable/OmniTube5.exe`. |
| 2026-12-06 | `powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Release` | Suite automatizada Release (`OMNI-002`) | **PASS** | `9 test suites, 0 failures` en `0.23 s`. |
| 2026-12-06 | `powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -Config Release -Channel development` | Empaquetado portable ZIP + SHA-256 | **PASS** | Generado `OmniTube5-0.1.0-dev-win-x64-portable.zip` + `SHA256SUMS.txt`. |
| 2026-12-06 | `.\build\Release\OmniTube5Vst3Probe.exe` (fuera de sandbox) | PoC real con `AmpliTube 5.vst3` v5.10.9 (`OMNI-001` / `OMNI-020`) | **PASS** | Descubierto `AmpliTube 5` (`IK Multimedia`, `5.10.9`), instanciado `1/2` @ 48 kHz / 256 muestras, latencia `7` muestras, `0` programas VST3, `2097` parámetros, DI 440 Hz finita (`avgRMS=-87.88 dBFS`), estado opaco `13752` bytes (`SHA-256 b6f6c115...`) validado en `RecoveryJournal`, descarga limpia y restauración en instancia #2 con `deltaRMS=0.00 dB`. |
| 2026-12-06 | `gh repo create fabi799/OmniTube5 --private` + `gh repo view` + `git push -u origin main` | Sincronización repositorio privado GitHub (`OMNI-003`) | **PASS** | Verificado `nameWithOwner=fabi799/OmniTube5`, `isPrivate=true`, `origin` push URL exacta y 0 archivos de `references/`, `build/` o `dist/` versionados. |
| 2026-12-06 | `scripts/build.ps1` + `scripts/test.ps1` (Debug WASAPI y Release ASIO, fase `OMNI-020`) | Enrutado `AudioEngine`+`Vst3PluginHost` (`PluginHostAudioRoutingTests` 14/14) y subproceso `ScanWorkerSubprocessTests` (7/7) | **PASS** | `11 test suites, 0 failures` en Debug (`0.27 s`) y Release (`0.29 s`); `dist/stable/` actualizado con `OmniTube5.exe` y `OmniTube5ScanWorker.exe`; ZIP portable actualizado. |
| 2026-12-06 | `.\build\Release\OmniTube5ScanWorker.exe --vst3 "C:\Program Files\Common Files\VST3\AmpliTube 5.vst3" --out <tmpXml>` | Escaneo VST3 aislado en subproceso sobre `AmpliTube 5.vst3` real (`OMNI-020`) | **PASS** | `SCAN_EXIT=0`; XML generado con `AmpliTube 5`, `IK Multimedia`, `5.10.9`, `Fx\|Distortion`. |
| 2026-12-06 | `.\build\Release\OmniTube5Vst3Probe.exe` (regresión tras `OMNI-020`) | Regresión real sobre `AmpliTube 5.vst3` v5.10.9 | **PASS** | `1/2` @ 48 kHz / 256 muestras, latencia `7` muestras, estado `13752` bytes, restauración en instancia #2 con `deltaRMS=0.00 dB`. |
| 2026-12-06 | `scripts/build.ps1` + `scripts/test.ps1` + `scripts/package.ps1` (Debug WASAPI y Release ASIO, fase `OMNI-030`) | `SceneManagerTests` (27/27), `PresetBackupTests` (10/10), `AppSettingsTests` (9/9) + regresión completa | **PASS** | `14 test suites, 0 failures` en Debug (`0.39 s`) y Release (`0.39 s`); `dist/stable/OmniTube5.exe` y ZIP portable actualizados; regresión `OmniTube5Vst3Probe.exe` PASS (`deltaRMS=0.00 dB`). |
| 2026-12-06 | `scripts/build.ps1` + `scripts/test.ps1` + `scripts/package.ps1` (Debug WASAPI y Release ASIO, fase `OMNI-040`) | Validación cuantitativa `OmniTuneQuantitativeTests` (§10.3: 30,87–1480 Hz a 48/44,1 kHz, armónicos+ruido SNR 20 dB+decaimiento, clipping, silencio, saltos de nota, 18 afinaciones, estroboscopio real, ring-buffer DI + Mute de afinación) | **PASS (sintético)** | `19 test suites, 0 failures` (Debug `0.74 s`, Release `0.36 s`). **Métricas medidas**: YIN @ 48 kHz `mean=0.0759 ct`, `p95/max=0.4710 ct`, `0` octavas; MPM @ 48 kHz `mean=0.0045 ct`, `p95/max=0.0150 ct`, `0` octavas; YIN @ 44.1 kHz `mean=0.1167 ct`, `p95/max=0.7787 ct`, `0` octavas; MPM @ 44.1 kHz `mean=0.0204 ct`, `p95/max=0.0701 ct`, `0` octavas; Armónicos+Ruido+Decaimiento `max=0.2474 ct`, `0` octavas. Regresión `OmniTube5Vst3Probe.exe` PASS (`deltaRMS=0.00 dB`). *Nota §10.3/§31: resultados sobre señales sintéticas controladas; la precisión física con guitarra real Squier Affinity Stratocaster HSS + UMC204HD queda pendiente.* |

## Pruebas pendientes (NO verificadas todavía)

- [x] Compilación Debug WASAPI y Release ASIO x64 con MSVC + CMake + JUCE 9.0.6 (`OMNI-002`).
- [x] Ejecución de `OmniTube5Tests.exe` en Debug y Release (`AudioMathTests`, matriz §32.1 de `RecoveryJournalTests`, `AmpliTubeLocatorTests`).
- [x] PoC headless de detección, instanciación, procesamiento DI, `getStateInformation`/`setStateInformation` y restauración en nueva instancia con `AmpliTube 5.vst3` (`OMNI-001`).
- [ ] Apertura del editor nativo gráfico de `AmpliTube 5.vst3` dentro de `OmniTube5.exe` y flujo completo con preset personal del usuario (`OMNI-020`, `OMNI-030`).
- [ ] Verificación de audio físico con **Behringer UMC204HD** en WASAPI compartido/exclusivo y ASIO (`OMNI-010`).
- [ ] Verificación cuantitativa de afinador con señales sintéticas y con guitarra real Squier Affinity Stratocaster HSS (`OMNI-040`).


### Fase 5 (`OMNI-050`) + Aislamiento de entrada de guitarra (2026-12-06)
- **Debug WASAPI**: `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Debug -JuceDir .\references\JUCE` -> **PASS** (0 errores).
- **Tests Debug (CTest + `OmniTube5Tests`)**: `powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Debug` -> **PASS** (**25/25 suites, 0 fallos, `0.74 s`**):
  - `GuitarInputChannelIsolationTests` (3 sub-tests): mapeo `computeActiveCallbackSlot` (estéreo, mono en IN 2, canales dispersos), aislamiento de micrófono `1000 Hz` en `IN 1` vs guitarra `E2 82.41 Hz` en `IN 2` (cero fuga hacia `OmniTune`), y persistencia de `guitarInputChannelIndex` en `AppSettings`.
  - `MetronomeEngineTests` (3 sub-tests): espaciado exacto de `24000` muestras/pulso en 16 pulsos a `120 BPM / 48 kHz` (deriva 0), acento > pulso normal, subdivisión con swing 60 % + Tap Tempo (`120.0 BPM`), y cero fuga del click al ring-buffer DI de `AudioEngine`.
- **Release ASIO + promoción estable**: `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE -PromoteStable` -> **PASS** (`dist/stable/OmniTube5.exe` y `dist/stable/OmniTube5ScanWorker.exe`).
- **Tests Release (CTest + `OmniTube5Tests`)**: `powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Release` -> **PASS** (**25/25 suites, 0 fallos, `0.37 s`**).
- **Empaquetado portable**: `powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -Config Release -Channel development` -> **PASS** (`dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip`, SHA-256 `7aed71d028efabe4eeb9c74c9ca9fa20f72f81e681be65646c553172a92fee4c`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`13752` bytes, latencia `7` muestras, `deltaRMS = 0.00 dB`).
- **Pendiente de verificación física local**:
  - [ ] Prueba real con **Behringer UMC204HD** con micrófono y guitarra conectados simultáneamente comprobando aislamiento del canal seleccionado (`Entrada Guitarra:`) en `OmniTune` y `AmpliTube 5.vst3`.
  - [ ] Prueba auditiva del metrónomo junto a AmpliTube 5 y prueba con guitarra real **Squier Affinity Stratocaster HSS**.

### Corrección de arranque `0xC0000005` y compilación limpia (2026-12-07)
- **Fix CMake/Ninja `msvc_deps_prefix`** en `CMakeLists.txt`: verificado `rules.ninja` en UTF-8 exacto (`4E 6F 74 61 3A 20 69 6E 63 6C 75 73 69 C3 B3 6E ...`), cero líneas `Nota: inclusión del archivo:` filtradas al log.
- **Debug WASAPI (`-Clean`) + Tests**: **PASS** (`25/25` suites, 0 fallos).
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (`25/25` suites, 0 fallos).
- **Paquete portable**: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (SHA-256 `19a63110a50b3d34d584846a4cc1d9eb450a62bb47b4588965d3753b8d248b6c`).
- **Sonda VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** (`deltaRMS = 0.00 dB`).
- **Prueba real de arranque de ejecutables**: `build\Debug\OmniTube5.exe` y `dist\stable\OmniTube5.exe` -> **PASS** (`RUNNING OK`, `Responding=True`, sin `0xC0000005`).

### Fase 6 (`OMNI-060`) + supresión de diálogo OS en `ScanWorker` (2026-12-07)
- **Fix `OmniTube5ScanWorker.exe`**: `SetErrorMode` + `SetThreadErrorMode` suprimen el diálogo «Imagen incorrecta (0xc000012f)» de Windows en `ScanWorkerSubprocessTests` y en escaneos de `.vst3` corruptos.
- **Debug WASAPI + Tests**: **PASS** (**33/33 suites, 0 fallos, `1.01 s`**):
  - `SpeedTrainerAndPlayHeadTests` (3 sub-tests): progresión ascendente/descendente de BPM + sincronización de `HostPlayHead` (BPM, compás, PPQ) hacia plugin VST3.
  - `BackingTrackPlayerTests` (2 sub-tests): decodificación WAV, envolvente de forma de onda (256 bins), bucle A-B `[0.25s, 0.50s]` a `1.5x`, cero fuga al ring-buffer DI y biblioteca JSON atómica.
  - `SessionRecorderTests` (2 sub-tests): grabación simultánea DI mono + Wet estéreo en WAV 24-bit PCM (`0` frames perdidos, longitudes exactas, marcadores) y WAV 32-bit Float solo DI.
  - `PracticeSessionTrackerTests`: inicio/fin manual, duración y persistencia atómica.
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (**33/33 suites, 0 fallos, `0.40 s`**).
- **Paquete portable**: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (SHA-256 `37aeee29b0a308ce23ea302b2cba74e4d871eba578fc179cd2724d82d63a7d4f`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** (`deltaRMS = 0.00 dB`).
- **Arranque real GUI**: `build\Debug\OmniTube5.exe` y `dist\stable\OmniTube5.exe` -> **PASS** (`RUNNING OK`, `Responding=True`).

### Fase 7 (`OMNI-070` — Tone Lab, Quintaje, Tensión y Guitarras) (2026-12-07)
- **Debug WASAPI + Tests**: **PASS** (**40/40 suites, 0 fallos, `0.88 s`**):
  - `ToneLabFftAndNoiseTests` (4 sub-tests): calibración `0.0 dBFS` (±0.25 dB) en seno 1 kHz con Hann y Blackman-Harris, detección de zumbido de red 50/100/150 Hz sobre piso de ruido, sustain T20/T40 en decaimiento exponencial + bloqueo de T40 cuando el ruido impide medirlo, y `AudioEngine::copyRecentWetSamples` (+6.02 dB vs DI con cero fuga de metrónomo).
  - `IntonationAndTensionTests` (2 sub-tests): dirección de selleta en aguda/grave/correcta sin inventar vueltas de tornillo + tensión física de Mersenne para `9-42`/`10-46` en escalas `24.75"` y `25.5"`.
  - `GuitarProfileManagerTests`: precarga honesta de `Squier Affinity Stratocaster HSS` sin fabricar año ni número de serie + persistencia atómica de mantenimiento.
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (**40/40 suites, 0 fallos, `0.48 s`**).
- **Paquete portable**: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (SHA-256 `202533a5cfccdfdc0765aa4bc9510d9687e525e08281bb18ecd30cda319e961f`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** (`deltaRMS = 0.00 dB`).
- **Arranque real GUI**: `build\Debug\OmniTube5.exe` y `dist\stable\OmniTube5.exe` -> **PASS** (`GUI OK`, `Responding=True`).

### Fase 9 (`OMNI-090` — Acabado profesional, Actualizador CNG, Instalador, CI SHAs fijados y Soak) (2026-12-07)
- **Debug WASAPI + Tests**: **PASS** (**54/54 suites, 0 fallos, `2.24 s`**):
  - `SemanticVersionAndChannelTests`: ordenación SemVer 2.0, filtrado de canales (`stable`/`beta`/`development`) y bloqueo de retrocesos no autorizados.
  - `UpdateCryptoAndManifestTests`: generación y verificación real de firma **ECDSA P-256** (Windows CNG `bcrypt.dll`) + **SHA-256** streaming, rechazo de manifiesto alterado, clave pública incorrecta, ZIP truncado/corrupto, URLs no-HTTPS y staging atómico.
  - `UpdateSafetyGuardAndMigrationTests`: bloqueo de reinicio durante grabación/Looper/exportación/audio activo sin MUTE, migración `AppSettings` v1 -> v2 con respaldo `settings.schema1.bak.json`, actualización real entre 2 versiones ZIP preservando datos de usuario y rollback automático tras fallo simulado a mitad de escritura.
  - `ProlongedAudioSoakTests`: **10 000 bloques consecutivos (~53,3 s de audio simulado @ 48 kHz / 256 muestras)** con `GainTestPlugin` + Metrónomo/Speed Trainer + Looper Record->Play->Overdub + `SessionRecorder` DI+Wet 24-bit + sondeo periódico de `OmniTuneEngine` y FFT `ToneLabAnalyzer`: `0` muestras no finitas, dentro del presupuesto RT (< `5.333 ms/bloque`) y WAV DI/Wet > 50 s íntegros.
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (**54/54 suites, 0 fallos, `0.75 s`**).
- **Empaquetado completo (`scripts/package.ps1 -Config Release -Channel development`)**: **PASS**
  - `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (SHA-256 `2da4c8572aab58163397df0c4434fc6893ff2c2683de600f1a8846e76301835a`)
  - `dist/development/OmniTube5-0.1.0-dev-win-x64-installer.zip`
  - `dist/development/update-manifest.json`, `SHA256SUMS.txt` y `RELEASE_NOTES.md`.
- **Prueba E2E real de instalador, firma ECDSA P-256, actualización y desinstalación (`%TEMP%`, `-NoShortcuts -SkipRegistry`)**: **PASS** (`sign-manifest.ps1` -> `install.ps1` v1 -> actualización v2 con `RollbackBackup=True`, `ManualInstalled=True` -> `uninstall.ps1` con `BinariesRemoved=True`, `UserDataPreserved=True`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`13752` bytes, `7` muestras de latencia, `deltaRMS = 0.00 dB`).
- **Arranque real GUI**: `build\Debug\OmniTube5.exe` (`PID=2884`) y `dist\stable\OmniTube5.exe` (`PID=9044`) -> **PASS** (`GUI OK`, `Responding=True`).

### Rediseño profesional *Slate & Copper* (`UI-000`–`UI-080`, `REDESIGN_SPEC.md`) (2026-12-07)
- **Debug WASAPI + Tests**: **PASS** (**55/55 suites, 0 fallos, `1.82 s`**), incluyendo nueva prueba de persistencia y clamping seguro de geometría/módulo/inspector (`AppSettings v2 UI layout persistence`).
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (**55/55 suites, 0 fallos, `0.60 s`**).
- **Empaquetado Release (`scripts/package.ps1 -Config Release -Channel development`)**: **PASS** (`OmniTube5-0.1.0-dev-win-x64-portable.zip`, SHA-256 `89969bda85a880501827d506c29834d92b98808105e97c86b89008ed55a78200`, más instalador ZIP, `update-manifest.json`, `SHA256SUMS.txt`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`13752` bytes, `7` muestras de latencia, `deltaRMS = 0.00 dB`).
- **Validación visual automatizada sanitizada (`--capture-ui`, `C:\Users\Public\OmniTube5_Demo`)**:
  - Capturas `before/` (`1920×1080`), `after/` (`1920×1080`, 8 módulos), `validation/1280x720/` (8 módulos) y `validation/2560x1440/` (8 módulos).
  - Defectos detectados y corregidos tras inspección visual real: (1) `drawTabAreaBehindFrontButton` ocultaba sub-pestañas inactivas, (2) contraste bajo en botón deshabilitado con texto oscuro, (3) 2 guiones `—` sin `fromUTF8`, (4) ruta temporal `%TEMP%` exponiendo nombre corto de usuario -> sustituida por `C:\Users\Public\OmniTube5_Demo`.
- **Comparativa real de rendimiento (Windows 11 x64, i5-14600K, `dist\stable\OmniTube5.exe`, ventana activa en reposo 5 s)**:
  - **Tiempo de arranque**: `1840 ms` (antes) → **`1834 ms`** (después)
  - **RAM Working Set**: `135.84 MB` (antes) → **`137.32 MB`** (después)
  - **RAM Privada**: `160.74 MB` (antes) → **`157.03 MB`** (después, `−3.71 MB`)
  - **CPU en reposo (5 s)**: `0.77 %` / `765.6 ms` (antes) → **`0.31 %` / `312.5 ms`** (después, **`−59.7 %`**)
  - *Nota*: GPU/VRAM en reposo y latencia/XRuns reales con Behringer UMC204HD requieren verificación física local del usuario.

### Fase 8 (`OMNI-080` — Looper, Reamping, MIDI, Mástil/Teoría y Expresión) (2026-12-07)
- **Debug WASAPI + Tests**: **PASS** (**46/46 suites, 0 fallos, `1.21 s`**):
  - `LooperEngineTests`: Record -> Play -> Overdub -> Undo exacto, Mute, exportación WAV 24-bit legible.
  - `ReampEngineTests`: bloqueo de sobrescritura in-place, reamping DI 220 Hz a través de `GainTestPlugin` (2x) con pico exacto `0.50` (+6.02 dB) y SHA-256 del DI original 100 % intacto.
  - `MidiControllerTests`: MIDI Learn CC#64, persistencia JSON, disparo de callback y drenaje lock-free hacia `juce::MidiBuffer`.
  - `MusicTheoryEngineTests`: notas/intervalos exactos en E Standard, ventana CAGED y digitaciones validadas con apertura <= 4 trastes.
  - `PracticeMetricsTests`: bend +200 ct + vibrato 5.5 Hz y detección de tendencia «Retrasado» (+15 ms) + rechazo de silencio como no fiable.
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (**46/46 suites, 0 fallos, `0.61 s`**).
- **Paquete portable**: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (SHA-256 `e296291bb1f32695e725bf51082e8c9ead7a2ea5672a7005decd579b03b2f854`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** (`deltaRMS = 0.00 dB`).
- **Arranque real GUI**: `build\Debug\OmniTube5.exe` y `dist\stable\OmniTube5.exe` -> **PASS** (`GUI OK`, `Responding=True`).

### Fase 9 (`OMNI-090` — Acabado profesional, Actualizador CNG, Instalador, CI SHAs fijados y Soak) (2026-12-07)
- **Debug WASAPI + Tests**: **PASS** (**54/54 suites, 0 fallos, `2.24 s`**):
  - `SemanticVersionAndChannelTests`: ordenación SemVer 2.0, filtrado de canales (`stable`/`beta`/`development`) y bloqueo de retrocesos no autorizados.
  - `UpdateCryptoAndManifestTests`: generación y verificación real de firma **ECDSA P-256** (Windows CNG `bcrypt.dll`) + **SHA-256** streaming, rechazo de manifiesto alterado, clave pública incorrecta, ZIP truncado/corrupto, URLs no-HTTPS y staging atómico.
  - `UpdateSafetyGuardAndMigrationTests`: bloqueo de reinicio durante grabación/Looper/exportación/audio activo sin MUTE, migración `AppSettings` v1 -> v2 con respaldo `settings.schema1.bak.json`, actualización real entre 2 versiones ZIP preservando datos de usuario y rollback automático tras fallo simulado a mitad de escritura.
  - `ProlongedAudioSoakTests`: **10 000 bloques consecutivos (~53,3 s de audio simulado @ 48 kHz / 256 muestras)** con `GainTestPlugin` + Metrónomo/Speed Trainer + Looper Record->Play->Overdub + `SessionRecorder` DI+Wet 24-bit + sondeo periódico de `OmniTuneEngine` y FFT `ToneLabAnalyzer`: `0` muestras no finitas, dentro del presupuesto RT (< `5.333 ms/bloque`) y WAV DI/Wet > 50 s íntegros.
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (**54/54 suites, 0 fallos, `0.75 s`**).
- **Empaquetado completo (`scripts/package.ps1 -Config Release -Channel development`)**: **PASS**
  - `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (SHA-256 `2da4c8572aab58163397df0c4434fc6893ff2c2683de600f1a8846e76301835a`)
  - `dist/development/OmniTube5-0.1.0-dev-win-x64-installer.zip`
  - `dist/development/update-manifest.json`, `SHA256SUMS.txt` y `RELEASE_NOTES.md`.
- **Prueba E2E real de instalador, firma ECDSA P-256, actualización y desinstalación (`%TEMP%`, `-NoShortcuts -SkipRegistry`)**: **PASS** (`sign-manifest.ps1` -> `install.ps1` v1 -> actualización v2 con `RollbackBackup=True`, `ManualInstalled=True` -> `uninstall.ps1` con `BinariesRemoved=True`, `UserDataPreserved=True`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`13752` bytes, `7` muestras de latencia, `deltaRMS = 0.00 dB`).
- **Arranque real GUI**: `build\Debug\OmniTube5.exe` (`PID=2884`) y `dist\stable\OmniTube5.exe` (`PID=9044`) -> **PASS** (`GUI OK`, `Responding=True`).

### Rediseño profesional *Slate & Copper* (`UI-000`–`UI-080`, `REDESIGN_SPEC.md`) (2026-12-07)
- **Debug WASAPI + Tests**: **PASS** (**55/55 suites, 0 fallos, `1.82 s`**), incluyendo nueva prueba de persistencia y clamping seguro de geometría/módulo/inspector (`AppSettings v2 UI layout persistence`).
- **Release ASIO (`-PromoteStable`) + Tests**: **PASS** (**55/55 suites, 0 fallos, `0.60 s`**).
- **Empaquetado Release (`scripts/package.ps1 -Config Release -Channel development`)**: **PASS** (`OmniTube5-0.1.0-dev-win-x64-portable.zip`, SHA-256 `89969bda85a880501827d506c29834d92b98808105e97c86b89008ed55a78200`, más instalador ZIP, `update-manifest.json`, `SHA256SUMS.txt`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`13752` bytes, `7` muestras de latencia, `deltaRMS = 0.00 dB`).
- **Validación visual automatizada sanitizada (`--capture-ui`, `C:\Users\Public\OmniTube5_Demo`)**:
  - Capturas `before/` (`1920×1080`), `after/` (`1920×1080`, 8 módulos), `validation/1280x720/` (8 módulos) y `validation/2560x1440/` (8 módulos).
  - Defectos detectados y corregidos tras inspección visual real: (1) `drawTabAreaBehindFrontButton` ocultaba sub-pestañas inactivas, (2) contraste bajo en botón deshabilitado con texto oscuro, (3) 2 guiones `—` sin `fromUTF8`, (4) ruta temporal `%TEMP%` exponiendo nombre corto de usuario -> sustituida por `C:\Users\Public\OmniTube5_Demo`.
- **Comparativa real de rendimiento (Windows 11 x64, i5-14600K, `dist\stable\OmniTube5.exe`, ventana activa en reposo 5 s)**:
  - **Tiempo de arranque**: `1840 ms` (antes) → **`1834 ms`** (después)
  - **RAM Working Set**: `135.84 MB` (antes) → **`137.32 MB`** (después)
  - **RAM Privada**: `160.74 MB` (antes) → **`157.03 MB`** (después, `−3.71 MB`)
  - **CPU en reposo (5 s)**: `0.77 %` / `765.6 ms` (antes) → **`0.31 %` / `312.5 ms`** (después, **`−59.7 %`**)
  - *Nota*: GPU/VRAM en reposo y latencia/XRuns reales con Behringer UMC204HD requieren verificación física local del usuario.


## Ejecución 2026-12-07 — Integración completa de OmniTabs (`OT-00`–`OT-09`, `ADR-0004`)

- **Compilación Debug WASAPI**: `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Debug -JuceDir .\references\JUCE` -> **PASS** (`OmniTube5.exe` enlazado estáticamente con `Microsoft.Web.WebView2 1.0.2903.40` y `omnitabs_assets/` desplegado).
- **Tests Debug (`OmniTube5Tests`)**: `powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Debug` -> **60/60 suites PASS, 0 fallos (`2.09 s`)**.
- **Compilación Release ASIO (`-PromoteStable`)**: `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Release -EnableAsio -PromoteStable -JuceDir .\references\JUCE` -> **PASS** (`dist/stable/OmniTube5.exe` + `dist/stable/omnitabs_assets/`).
- **Tests Release (`OmniTube5Tests`)**: `powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Release` -> **60/60 suites PASS, 0 fallos (`0.83 s`)**.
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`13752` bytes, `deltaRMS = 0.00 dB`).
- **Validación visual sanitizada**: `.\dist\stable\OmniTube5.exe --capture-ui docs\screenshots\omnitabs --width 1920 --height 1080` -> 9 PNGs generados (`01_rig.png`..`09_omnitabs.png`); inspeccionadas `01_rig.png` y `09_omnitabs.png`, corregidos 2 guiones UTF-8 (`—`) y re-verificada `09_omnitabs.png`.
- **Rendimiento Release ASIO (WebView2 diferido)**: `BootMs = 1839 ms`, `WorkingSet = 137.3 MB`, `PrivateRAM = 155.62 MB`, `IdleCpu = 0.38 %` (`375 ms` en 5 s).
- **Empaquetado y prueba E2E aislada del instalador**: `scripts/package.ps1 -Config Release -Channel development` (`SHA-256 portable: 73aea18fa1ba433422acdacd6fda482b15727f96353009f1991efbd697eb6548`) + `scripts/install.ps1` en carpeta temporal aislada -> **PASS** (`OmniTube5.exe`, `alphaTab.min.js`, `Bravura.woff2`, `sonivox.sf2`, `omnitube_demo_riff.musicxml` verificados; `%LOCALAPPDATA%\OmniTube5\` intacto).


## Ejecución 2026-12-07 — Refinamiento de OmniTabs (`OT-10`–`OT-15`, `ADR-0005`)

- **Diagnóstico objetivo RIFF `sfbk`**:
  - `sonivox.sf2`: `1.29 MB` (`1,351,896 B`), `132` presets, `182` muestras (`Apache-2.0`).
  - `FluidR3Mono_GM.sf3`: `22.61 MB` (`23,712,790 B`), `197` presets, `1,186` muestras (`MIT`).
  - `MS_Basic.sf3`: `48.90 MB` (`51,278,610 B`), `309` presets, `2,194` muestras (`MIT`).
  - *(Valoración auditiva subjetiva marcada como pendiente de escucha humana en `dist/stable/OmniTube5.exe`.)*
- **Tests Debug WASAPI (`OmniTube5Tests`)**: **64/64 suites PASS, 0 fallos (`7.62 s`)**.
  - Benchmark masivo Debug: `N=10` (`22.7 ms` / `0.42 ms`), `N=100` (`183.1 ms` / `2.03 ms`), `N=1000` (`3351.2 ms` / `25.04 ms`).
- **Tests Release ASIO (`OmniTube5Tests`)**: **64/64 suites PASS, 0 fallos (`3.14 s`)**.
  - Benchmark masivo Release: `N=10` (`14.9 ms` / `0.03 ms`), `N=100` (`91.1 ms` / `0.41 ms`), `N=1000` (`667.1 ms` / `2.25 ms`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v5.10.9 (`13752` bytes, `deltaRMS = 0.00 dB`).
- **Validación visual sanitizada (`1920×1080` y `2560×1440`)**: inspeccionadas `docs/screenshots/omnitabs_v2/1080p/09_omnitabs.png` y `1440p/09_omnitabs.png` sin recortes, solapamientos ni datos privados.
- **Rendimiento Release ASIO**: `BootMs = 1583 ms`, `WorkingSet = 137.39 MB`, `PrivateRAM = 157.61 MB`, `IdleCpu = 0.27 %` (`265.6 ms` en 5 s).
- **Empaquetado y prueba E2E aislada**: `SHA-256 portable: 736e3e06766313ca56d8a764eb41cc22b773868a11eb227257026b44ab711e43`; `E2E_INSTALL_V2: MS_Basic=True FluidR3Mono=True Sonivox=True Quartet=True`; `%LOCALAPPDATA%\OmniTube5\` intacto.


## Ejecución 2026-12-07 — Consolidación y Miniauditoría `v0.5.0` (`REL-050`)

- **Release ASIO (`VERSION = 0.5.0`, `-PromoteStable`)**: **PASS**, `OmniTube5Tests` **66/66 suites PASS, 0 fallos (`2.52 s`)**.
  - `OmniTuneV050AuditTests` (42 casos 6×7 @ 48 kHz `A4=440 Hz`, MPM): `meanAbs = 0.0019 ct`, `maxAbs = 0.0050 ct`, `missed = 0`, `weak(-36 dBFS) = 0.001 ct`, `harm = 0.001 ct`, `snr20dB = 0.395 ct`, `dropD = 0.002 ct`, estabilización `1` bloque (`~85.3 ms`).
  - `OmniTabsBulkImportAndBenchmarkTests` (Release): `N=10` (`8.6 ms` / `0.02 ms`), `N=100` (`42.3 ms` / `0.26 ms`), `N=1000` (`582.4 ms` / `2.25 ms`).
  - `StabilityAndRecoveryV050Tests`: 50 ciclos repetidos + recuperación de JSON corrupto **PASS (255/255)**.
- **Debug WASAPI**: compilación limpia (`0` errores); la ejecución completa de las 66 suites en `/Od` superó el timeout de 60 s debido al soak de 10 000 bloques + benchmark de 1 000 archivos + 126 bloques de afinador sin optimización (Release verifica 66/66 en `2.52 s`).
- **Regresión VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** (`AmpliTube 5` v5.10.9, `13752 B`, `deltaRMS = 0.00 dB`, `4749 ms`).
- **Rendimiento Release x64 (`dist\stable\OmniTube5.exe`)**: `BootMs = 1606 ms`, `IdleCpu = 0.19 %`, `WS = 137.66 MB`, `PrivRAM = 159.75 MB`, `VRAM Dedicada = 58.27 MB`, `VRAM Compartida = 3.79 MB`.
- **Capturas sanitizadas `v0.5.0`**: `docs/screenshots/v0.5.0/1080p/` y `1440p/` (9 vistas c/u); `01_rig.png`, `03_omnitune.png` y `09_omnitabs.png` inspeccionadas visualmente confirmando `v0.5.0 (WASAPI+ASIO)`.
- **Empaquetado `stable` y E2E**: `OmniTube5-0.5.0-win-x64-portable.zip` (`SHA-256: 523cf6e65a600cb0282ea0da06b46868204e07812b35990521dd6842bdb904fd`), `OmniTube5-0.5.0-win-x64-installer.zip` (`SHA-256: 91b6d5633d6ff47fe5507352b9077ed7525f7079cc70e5762e6fcc3b5ef4a630`), `update-manifest.json` (`SHA-256: 617f49301978a70d9291c9888c1b0ff927a43b5571d09230fc0a77874a68d642`); E2E `install.ps1` (instalación + reinstalación + rollback `0.5.0`) y `backup-userdata.ps1` (backup + restore) **PASS**.

## Registro de pruebas — Cierre OmniTabs `NX-01` (`2026-12-14`, rama `develop`)

- **Copia de seguridad previa (`scripts/backup-userdata.ps1 -Backup`)**: **PASS** (`OmniTube5-v0.5.0-userdata-20261214_033928.zip`, SHA-256 `033d863962df18a5239bcb5c7f0dd05c5df5f6e48f36ce450cde6b73814132fe`, guardado localmente fuera de Git).
- **Compilación Release ASIO incremental (`scripts/build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE`)**: **PASS** (`0` errores, `17 s`).
- **Pruebas automatizadas (`scripts/test.ps1 -Config Release`)**: **75/75 suites PASS (`3.00 s`, `0` fallos)**, incluyendo las 4 sub-suites nuevas de `OmniTabsClosureV060Tests`:
  - `TrackMixerModel::playThisTrack` / `restorePrePlayMix` sobre cuarteto de 4 pistas (`14` aserciones PASS).
  - Detección de `scoreRevisionHash` distinto y remapeo seguro por `stableTrackId` (`9` aserciones PASS).
  - Importación de playlist `.m3u8` con `#EXTINF:` y matching local (`9` aserciones PASS).
  - Benchmark de metadatos `N = 10,000`: **`buildMs = 165.0 ms`**, **`searchMs = 15.66 ms`** (`4` aserciones PASS).
- **Pendiente de verificación física**: escucha humana de SoundFonts SF3 / mezclador y pruebas físicas UMC204HD + guitarra real.

## Registro de pruebas — Automatización de escenas `NX-02` (`2026-12-14`, rama `develop`)

- **Compilación Release ASIO incremental (`scripts/build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE`)**: **PASS** (`0` errores, `27 s`).
- **Pruebas automatizadas (`scripts/test.ps1 -Config Release`)**: **78/78 suites PASS (`2.69 s`, `0` fallos)**, incluyendo las 3 suites nuevas de `02_SCENE_AUTOMATION_SPEC.md`:
  - `SceneAutomationModelAndPersistenceTests`: opt-in por defecto, CRUD, ordenación con repeticiones `barOccurrence`, recálculo `SyncMap`, Undo/Redo, persistencia JSON atómica y aviso por desajuste de revisión/SyncMap (`33` aserciones PASS).
  - `SceneAutomationTimingAndPolicyTests`: reproducción normal sin duplicados, seek adelante sin cascada de saltados, seek atrás / bucle A-B, velocidades `50/100/150 %`, `OverrideMode`, rechazo de `sessionGeneration` obsoleto y circuit-breaker tras 2 fallos (`30` aserciones PASS).
  - `SceneAutomationVst3AndMidiSafetyTests`: **100 transiciones automatizadas consecutivas** (`50` MIDI PC/CC vía FIFO SPSC lock-free + `50` snapshots VST3 precargados en RAM), latencia sintética `p50 = 2.00 ms / p95 = 2.00 ms / max = 2.00 ms`, `0` duplicados, `0` NaN/clipping, `emergencyMute` preservado y techo de ganancia seguro `<= 0.50` (`77,120` aserciones PASS).
- **Sonda local VST3 real (`.\build\Release\OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5` v5.11.0 (`13,752` bytes estado opaco, `finite = true`, `deltaRMS = 0.00 dB`).
- **Pendiente de verificación física**: audición manual de transiciones de escenas en vivo con AmpliTube 5 + Behringer UMC204HD + guitarra real a volumen seguro.

## Registro de pruebas — Infraestructura compartida de IA local `NX-00` (`2026-12-14`, rama `develop`)

- **Diagnóstico de hardware local**: `NVIDIA GeForce RTX 5070` (`12,227 MiB` VRAM, driver `621.47`, CUDA UMD `13.5`, Compute Capability `12.0` Blackwell `sm_120`), `E:\` `431.3 GB` libres, `uv 0.13.15` detectado.
- **Compilación Release ASIO incremental (`scripts/build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE`)**: **PASS** (`0` errores, `37 s`, `ai_worker\ai_worker.py` desplegado junto a `OmniTube5.exe`).
- **Pruebas automatizadas (`scripts/test.ps1 -Config Release`)**: **80/80 suites PASS (`4.90 s`, `0` fallos)**, incluyendo:
  - `LocalAiModelManagerAndStorageTests` (`24` aserciones PASS): `AppSettings` IA portable roundtrip, `checkStorageHealth` (espacio libre/permisos/espacio insuficiente), `computeCacheKey`, importación read-only verificada por SHA-256, rechazo de hash corrupto sin residuos `.part`, recarga de manifiesto y limpieza de caché.
  - `LocalComputeServiceIsolationTests` (`19` aserciones PASS contra `OmniTube5AiTestWorker.exe` real): pipes Win32 JSONL v1, progreso + staging atómico, cancelación cooperativa + Windows Job Object sin huérfanos, timeout forzado, crash sin resultados parciales, guardia `isAudioBusyCallback` y coexistencia con bloques RT de `AudioEngine`.
- **Sonda local VST3 real (`.\build\Release\OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5` v5.11.0 (`deltaRMS = 0.00 dB`).
- **Validación en seco de scripts IA**: `scripts/ai_worker.py` (`probeHardware` JSONL v1 PASS sin descargas) y `scripts/setup-local-ai.ps1 -AiRootDir "E:\OmniTube5_AI"` sin `-AcceptDownload` (modo solo lectura verificado, `0` descargas).
- **Pendiente de consentimiento del usuario**: ejecutar `scripts/setup-local-ai.ps1 -AiRootDir "E:\OmniTube5_AI" -AcceptDownload` (~2.6 GB PyTorch `cu128` aislado) para completar la verificación real de tensor en RTX 5070 `sm_120` y avanzar a `NX-03` (separación local de stems).

## Registro de pruebas — Verificación GPU Blackwell `NX-00` y Separación de Stems `NX-03` (`2026-12-14`, rama `develop`)

- **Instalación aislada autorizada (`E:\OmniTube5_AI\venv`)**: **PASS** (`2m26s`, `Python 3.12.16`, `torch 2.11.0+cu128`, `torchaudio 2.11.0+cu128`, `demucs 4.1.0`, `soundfile 0.14.0`, `numpy 2.5.5`, cero cambios globales en Windows).
- **Verificación real de tensor GPU/CPU (`ai_worker.py` `probeHardware`)**: **PASS** — `NVIDIA GeForce RTX 5070` (`CC 12.0`, `sm_120` en `archList`), `gpuTensorTestPassed = true`, `cpuTensorTestPassed = true`.
- **PoC real `htdemucs_6s` sobre fixture multitrack sintético propio (`12.0 s` @ `44.1 kHz`, `529,200` frames)**:
  - **GPU RTX 5070 offline (`HF_HUB_OFFLINE=1`, `TORCH_HUB_OFFLINE=1`)**: **PASS** (`7.12 s`, `RTF = 0.593`, `peakVramMb = 734.78 MB`, `recompositionErrorDb = -17.13 dB`, `0` frames de deriva en los 6 stems WAV 24-bit).
  - **CPU offline (4 hilos)**: **PASS** (`5.32 s`, `RTF = 0.4431`, `peakVramMb = 0.0 MB`, `recompositionErrorDb = -17.96 dB`, `0` frames de deriva).
- **Compilación Release ASIO incremental (`scripts/build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE`)**: **PASS** (`0` errores, `15 s`).
- **Pruebas automatizadas (`scripts/test.ps1 -Config Release`)**: **81/81 suites PASS (`3.80 s`, `0` fallos)**, incluyendo `StemSetAndPlayerTests` (`36` aserciones PASS: validación SR/frames/finitos, recomposición `<-60 dB`, rechazo de longitud inconsistente, `muteGuitar`/`soloDrums`/`restoreAllStems`, loop A-B + varispeed `1.5x` y aislamiento estricto post-VST3 con `0.0` fuga al DI ring buffer).
- **Sonda local VST3 real (`.\build\Release\OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5` v5.11.0 (`deltaRMS = 0.00 dB`).
- **Pendiente de verificación física**: audición humana de separación `htdemucs_6s` sobre canciones reales autorizadas con guitarra física y pruebas hardware con UMC204HD.

## Registro de pruebas — Estabilización y Candidata `v0.7.0-rc1` (`NX-04`..`NX-07`, `2026-12-14`, rama `develop`)

- **Compilación Release ASIO (`0.7.0-rc1`)**: **PASS** (`0` errores, `5m05s` tras cambio de `VERSION`).
- **Pruebas automatizadas (`scripts/test.ps1 -Config Release`)**: **82/82 suites PASS (`7.15 s`, `0` fallos)**, incluyendo `CallbackTimingAndStressV070Tests` (`64/128/256/512` @ 48 kHz: `0` overruns; soak `20,000` bloques `~106.7 s`: `p99 = 12.10 µs`, `0` overruns, `0` NaN).
- **Sonda local VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5` v5.11.0 (`deltaRMS = 0.00 dB`).
- **Benchmark GUI (`scripts/benchmark-v070.ps1`, 3 reps × 10 s)**: `BootMs = 2474.2 ms` mediana, `IdleCPU = 0.22 %`, `MinCPU = 0.04 %`, `WS = 129.45 MB`, `PrivRAM = 156.53 MB`, `VRAM Dedicada = 56.95 MB`, `Handles = 792` (`docs/performance/benchmark_v070.json`).
- **Estabilidad GUI (`scripts/stability-check.ps1 -Cycles 10`)**: **PASS** (`10/10` ciclos, `0` fallos, `0` procesos huérfanos, `PrivRAM 155.12 -> 155.75 MB`).
- **Empaquetado candidato `dist/beta/` y E2E aislado `0.5.0 -> 0.7.0-rc1`**: **PASS** tras corregir el hallazgo P1 en `scripts/install.ps1` (`rollback/0.5.0` creado, `ai_worker\ai_worker.py` y `scripts\setup-local-ai.ps1` presentes, cero pesos/venv en ZIPs; `OmniTube5-0.7.0-rc1-win-x64-portable.zip` SHA-256 `65ea063974ceffce05ffd3fabc87b22b9ee29ba61959f4548a19be3699dffb05`, `installer.zip` SHA-256 `62350f87f46f5ca4e436d7ec0293287a5ab221d74ba4372deb01875b14c97468`).
