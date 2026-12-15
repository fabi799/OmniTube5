# Auditoría profunda previa a Release — OmniTube 5 v0.6.0

- **Fecha**: 2026-12-15
- **Versión auditada**: `0.6.0` (promovida desde `feat/v0.5-perf-opt` a `main`, rama `release/0.6`, etiqueta `v0.6.0`)
- **Punto de recuperación preservado**: `v0.5.0` y `release/0.5` intactos en `e41d862` (experimento IA archivado en `exp/ai-v0.7-test`, sin afectar `main`).

## 1. Hallazgos de la auditoría profunda y correcciones aplicadas

| # | Área | Hallazgo detectado | Corrección aplicada | Estado |
|---|---|---|---|---|
| 1 | `src/ui/OmniTabsComponent.cpp` | El botón `Modo Ligero` intentaba activar `"sonivox"` (purgado en `OT-18`), fallando silenciosamente. | Reemplazado por **`Restaurar HQ`** que restaura `FluidR3_GM.sf2` (o el banco disponible seguro) y recarga `./__active_soundfont`. | FIXED |
| 2 | `src/ui/OmniTabsComponent.cpp` | El respaldo de `/__active_soundfont` apuntaba directo a `sonivox.sf2` y la rama de error `soundFontStatus` comprobaba `!= "sonivox"`, pudiendo reintentar en bucle si fallaba el único banco. | Priorizado `FluidR3_GM.sf2` antes que `sonivox.sf2` y añadida guarda `newId != prevId` en `soundFontStatus`. | FIXED |
| 3 | `src/ui/OmniTabsComponent.cpp` | El texto placeholder de WebView2 diferido aún listaba `MS Basic + FluidR3Mono + Sonivox` y solo `AmpliTube 5`. | Actualizado a `FluidR3_GM.sf2 v3.1 (141.5 MB estéreo PCM, MIT)` y `AmpliTube 5 / TONEX`. | FIXED |
| 4 | `tests/CoreTests.cpp` | Warning MSVC `C4244` (`double` → `float`) en línea 3079. | Conversión explícita `static_cast<float>(...)`. | FIXED |
| 5 | `scripts/backup-userdata.ps1`, `install.ps1`, `OmniTube5.iss` | Versión `"0.5.0"` fija en backup manifest/ZIP y fallbacks de instalación. | Lectura dinámica de `VERSION` en `backup-userdata.ps1`; fallbacks actualizados a `0.6.0`. | FIXED |
| 6 | `THIRD_PARTY_LICENSES.md`, `README.md`, `KNOWN_ISSUES.md` | Licencias y documentación desactualizadas respecto a `FluidR3_GM.sf2`, `TONEX`, Songsterr y `v0.6.0`. | Documentación actualizada con SHA-256 exactos, licencias MIT y estado real de pruebas. | FIXED |
| 7 | `dist/stable/` y activos desplegados | Comprobación de ausencia de bancos antiguos (`MS_Basic.sf3`, `FluidR3Mono_GM.sf3`, `sonivox.sf2`) y ZIPs viejos `0.5.0`. | Limpiados ZIPs `0.5.0` de `dist/stable/`; verificado E2E con únicamente `FluidR3_GM.sf2` + `FluidR3_GM_License.md`. | VERIFIED |
| 8 | Higiene de código y Git | Búsqueda de rutas hardcodeadas (`C:\Users`, `D:\`, `OmniTube5_AI`), `TODO/FIXME/HACK` y exclusión de `references/`/`build/`/`dist/`. | 0 rutas hardcodeadas, 0 `TODO/FIXME/HACK`, `git ls-files -- references/ build/ dist/` vacío. | VERIFIED |

## 2. Evidencia de verificación `v0.6.0`

- **Compilación Release x64 ASIO (`-PromoteStable`)**: **PASS** (273/273 objetos limpios con `VERSION = 0.6.0`, 0 errores).
- **Pruebas automatizadas (`scripts/test.ps1 -Config Release`)**: **82/82 suites PASS, 0 fallos (`5.32 s`)**:
  - `OmniTuneV050AuditTests`: `meanAbs = 0.0019 ct`, `maxAbs = 0.0050 ct`, `missed = 0`.
  - `CallbackTimingAndPerfV05Tests`: `0` overruns en `64/128/256/512` muestras y soak RT de 20 000 bloques (`~106.7 s`, `nonFinite = 0`).
  - `RigEngineSelectionAndTonexTests`: 4/4 PASS.
  - `SongsterrOptimizationV05Tests`: 5/5 PASS (incluye descarga paralela, cancelación, JSON sin doble escape, afinaciones y `HTTP 429`).
- **Sondas VST3 reales duales (`OmniTube5Vst3Probe.exe`)**:
  - `AmpliTube 5.vst3` v5.11.0 (`IK Multimedia`): **PASS** (`13,752` bytes, `7` muestras latencia, `deltaRMS = 0.00 dB`).
  - `TONEX.vst3` v2.3.1 (`IK Multimedia`): **PASS** (`651` bytes, `3` muestras latencia, `deltaRMS = 0.00 dB`).
- **Arranque real GUI (`dist/stable/OmniTube5.exe`)**: **PASS** (`GUI_ALIVE=True`, `RESPONDING=True`, cierre limpio).
- **Empaquetado `stable` y E2E aislado (`scripts/install.ps1` en `%TEMP%\omnitube5_e2e_v060`)**: **PASS** (`E2E_EXE=True`, `E2E_WORKER=True`, `E2E_VER=0.6.0`, `SF_FILES=FluidR3_GM.sf2,FluidR3_GM_License.md`, `%LOCALAPPDATA%\OmniTube5` intacto).
- **Hashes SHA-256 (`dist/stable/SHA256SUMS.txt`)**:
  - `OmniTube5-0.6.0-win-x64-portable.zip` (`132.18 MB`): `53b87d6bf2391b95160ffbcebd8d2fb88a84e5d437e8b492e2c77e34fd11b267`
  - `OmniTube5-0.6.0-win-x64-installer.zip` (`132.19 MB`): `ff0172ee457d6e17202a303551711b016dbfd72edeaa19f5f7c1e36799242296`
  - `update-manifest.json`: `7c3d50ecd7769a588ae73b4bd535f445fca029a9b1a010526bf6a876ee363f1f`

## 3. Declaración honesta de pruebas físicas pendientes
- La reproducción en vivo de **OmniTabs + YouTube IFrame + cursor continuo** fue verificada en directo por el usuario.
- La prueba física en directo con **Behringer UMC204HD** (ASIO + aislamiento guitarra/micrófono) y guitarra real **Squier Affinity Stratocaster HSS** sobre **AmpliTube 5 MAX v2 / TONEX 2** queda documentada con transparencia para comprobación física del usuario tras la publicación.
