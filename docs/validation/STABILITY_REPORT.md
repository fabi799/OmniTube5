# Informe de Estabilidad, Estrés y Recuperación — OmniTube 5 (`v0.7.0-rc1`)

- **Fecha**: 2026-12-14 | **Rama**: `develop` | **Versión candidata**: `0.7.0-rc1`

## 1. Pruebas automatizadas y ciclos ejecutados

| Prueba | Alcance real ejecutado | Resultado | Detalle medido |
|---|---|---|---|
| Batería completa `OmniTube5Tests` (Release x64) | **82/82 suites** | **PASS** | `0` fallos en `7.15 s` |
| Sonda VST3 real (`OmniTube5Vst3Probe.exe`) | `AmpliTube 5.vst3` v5.11.0 | **PASS** | `13,752 B` estado opaco, `finite=true`, `deltaRMS=0.00 dB` |
| Ciclos arranque/cierre GUI (`scripts/stability-check.ps1 -Cycles 10`) | `10` ciclos completos | **PASS** | `0` fallos, **`0` procesos huérfanos**, `PrivRAM 155.12 -> 155.75 MB`, `Handles 821 -> 798` |
| Soak RT combinado (`CallbackTimingAndStressV070Tests`) | `20,000` bloques (`~106.7 s` @ 48 kHz/256) | **PASS** | `p99=12.10 µs` (`budget=5333.3 µs`), `0` overruns, `0` muestras no finitas |
| Transiciones automatizadas (`SceneAutomationVst3AndMidiSafetyTests`) | `100` cambios consecutivos (50 MIDI + 50 snapshot) | **PASS** | `77,120` aserciones, `p50=p95=max=2.00 ms`, `0` duplicados/clipping |
| Aislamiento worker IA (`LocalComputeServiceIsolationTests`) | Pipes Win32 + Job Object | **PASS** | Staging atómico, cancelación, timeout `500 ms`, crash sin parciales, audio-busy guard |
| E2E actualización aislada `v0.5.0 -> v0.7.0-rc1` | `%TEMP%\omnitube5_v070_e2e` | **PASS** | `rollback/0.5.0` creado, `ai_worker.py` y `setup-local-ai.ps1` instalados, datos preservados |

## 2. Matriz de fallos deliberados cubiertos en sandbox
- Crash simulado en carga VST3 / `last_known_good` truncado -> **Modo Seguro + rollback** (`RecoveryJournalTests`).
- `AppSettings` JSON corrupto / geometría fuera de pantalla -> **fallback seguro + clamping** (`AppSettingsTests`, `UpdateSafetyGuardAndMigrationTests`).
- ZIP malicioso (Zip Slip, ratio bomba, `.exe`) / MusicXML XXE -> **rechazado sin escribir fuera** (`OmniTabsScoreImporterTests`, `OmniTabsBulkImportAndBenchmarkTests`).
- Modelo IA con SHA-256 corrupto / espacio insuficiente -> **rechazado sin dejar `.part`** (`LocalAiModelManagerAndStorageTests`).
- Worker IA colgado / cancelado / crash abrupto -> **terminación Job Object sin huérfanos ni parciales** (`LocalComputeServiceIsolationTests`).
- Escenas automatizadas faltantes/fallidas -> **circuit-breaker tras 2 fallos sin bucles** (`SceneAutomationTimingAndPolicyTests`).

## 3. Pruebas largas y físicas pendientes (checklist manual del usuario)
- [ ] Soak prolongado `2–4 h` y `50` ciclos completos (ejecutable localmente con `scripts/stability-check.ps1 -Cycles 50`).
- [ ] Hotplug / desconexión física y sleep/resume con **Behringer UMC204HD** (driver `UMC ASIO Driver`).
- [ ] Prueba auditiva humana con **Squier Affinity Stratocaster HSS** + **AmpliTube 5** en vivo: afinador, escenas automatizadas, SoundFonts SF3, Songsterr en vivo y separación de stems `htdemucs_6s` sobre canciones reales.
