# Benchmark de Rendimiento — OmniTube 5 (`feat/v0.5-perf-opt`)

- **Fecha**: 2026-12-15
- **Base de comparación (ANTES)**: `5fb7dab` (`v0.5.0 + Songsterr`, sin IA ni automatización de escenas)
- **Rama optimizada (DESPUÉS)**: `feat/v0.5-perf-opt` (conservando `v0.5.0`, `main` y `release/0.5` intactos en `e41d862`, y archivando el experimento de IA en `exp/ai-v0.7-test`)
- **Compilación**: Release x64, MSVC `14.44.35207`, C++20, JUCE `9.0.6`, `OMNITUBE_ENABLE_ASIO=ON`
- **Harness**: `scripts/benchmark-v05.ps1` (`3` repeticiones, ventana de reposo `10 s` + ventana minimizada `10 s`, 20 hilos lógicos, Windows 11 x64)
- **Datos crudos sanitizados**:
  - ANTES: `docs/performance/benchmark_v05_baseline.json`
  - DESPUÉS: `docs/performance/benchmark_v05_after.json`

## 1. Comparativa GUI y consumo de recursos (ANTES vs DESPUÉS)

| Métrica | ANTES (`5fb7dab`, mediana) | DESPUÉS (`feat/v0.5-perf-opt`, mediana) | Variación |
|---|---:|---:|---:|
| **Arranque (`BootMs`, mediana)** | `2708.6 ms` (máx `2969.8 ms`) | **`2456.2 ms`** (mín `2109.0 ms`, máx `2471.5 ms`) | **`-252.4 ms` (`-9.3 %` mediana / `-16.8 %` máx)** |
| **CPU en reposo (`Idle`, 10 s)** | `0.30 %` (máx `0.30 %`) | **`0.27 %`** (máx `0.28 %`) | **`-10.0 %`** |
| **Working Set (`Idle`)** | `128.93 MB` | **`127.31 MB`** | **`-1.62 MB`** |
| **Private RAM (`Idle`)** | `155.06 MB` | **`154.08 MB`** | **`-0.98 MB`** |
| **VRAM Dedicada (`Idle`)** | `56.70 MB` | **`56.70 MB`** | `0.00 MB` |
| **VRAM Compartida (`Idle`)** | `4.07 MB` | **`4.07 MB`** | `0.00 MB` |
| **CPU minimizada (10 s)** | `0.05 %` (mín `0.05 %`) | **`0.05 %`** (mín `0.02 %`) | Estable |
| **Handles (`Idle`)** | `788` | `789` | `+1` |

## 2. Instrumentación RT lock-free del callback de audio (`CallbackTimingAndPerfV05Tests`)

Medido con `AudioEngine::getCallbackTimingStats()` (ring buffer lock-free de 256 muestras en `std::atomic`, cero asignaciones, cero locks y cero logging en el callback RT) a `48 kHz` con metrónomo activo:

| Buffer (muestras) | Presupuesto (`µs`) | `p50` (`µs`) | `p95` (`µs`) | `p99` (`µs`) | `max` (`µs`) | Overruns |
|---:|---:|---:|---:|---:|---:|---:|
| `64` (300 bloques) | `1333.3` | `0.70` | `0.90` | `0.90` | `3.00` | `0` |
| `128` (300 bloques) | `2666.7` | `1.30` | `1.30` | `2.50` | `7.30` | `0` |
| `256` (300 bloques) | `5333.3` | `2.50` | `3.70` | `4.80` | `4.90` | `0` |
| `512` (300 bloques) | `10666.7` | `4.80` | `6.50` | `9.40` | `9.60` | `0` |
| **Soak `20,000` bloques (`~106.7 s` @ 256)** | `5333.3` | `2.50` | `3.00` | `4.80` | `104.10` | **`0`** (`0` no finitos) |

## 3. Regresión funcional y VST3 real

- **Pruebas automatizadas (`scripts/test.ps1 -Config Release`)**: **`73/73` suites PASS** en `2.78 s` (`0` fallos), incluyendo `CallbackTimingAndPerfV05Tests` (barrido `64/128/256/512`, soak de `20,000` bloques y no-regresión del fast-path de silencio en `OmniTuneEngine` con tono A2 `110 Hz` a `-45 dBFS`).
- **Sonda VST3 real (`OmniTube5Vst3Probe.exe`)**: **PASS** contra `AmpliTube 5.vst3` v`5.11.0` (`13,752` bytes de estado opaco, `finite=true`, `deltaRMS=0.00 dB`).

## 4. Resumen de optimizaciones aplicadas

1. **Arranque diferido (lazy loading)**:
   - `MySoundsComponent::ensureLoaded()` pospone el escaneo recursivo de `AmpliTube 5\Presets` y escenas hasta abrir la pestaña «Mis sonidos».
   - `OmniTabsComponent::ensureLibraryLoaded()` pospone la lectura de `library.json` y el refresco de SoundFonts/escenas hasta abrir «OmniTabs».
   - `AudioEngine::initialiseDefaultDevice()` omite el escaneo multi-backend cuando el dispositivo predeterminado ya es UMC/Behringer y limita el auto-sondeo inicial a `ASIO` y `Windows Audio` sin doble `scanForDevices()`.
2. **Eliminación de repintados y asignaciones en reposo (bucle UI 30 Hz)**:
   - Caché de nombres de canales de entrada en `AudioEngine` (actualizado solo en eventos de dispositivo, nunca en RT).
   - Dirty-checking en `MainComponent` (`updateMuteVisualState`, `updateControlStates`, `compactTunerButton`, `refreshGuitarInputSelector`), short-circuit de `OmniTune` en silencio cuando no hay pestañas de afinación visibles, throttling de `SettingsComponent::syncFromState` (~5 Hz) y dirty-check de tooltips en `StatusPill` + snap limpio a `-90 dB` en `LevelMeterWidget`.
   - Fast-path de silencio digital (`peak < 1e-5f`) en `OmniTuneEngine::analyzeBuffer()`.
3. **Instrumentación RT lock-free**:
   - `AudioCallbackTimingStats` expuesto en `AudioEngine::getCallbackTimingStats()` y visible en `Ajustes -> General y Diagnóstico`.

## 5. Pendiente de validación física

- Pruebas físicas reales con **Behringer UMC204HD** + **Squier Affinity Stratocaster HSS** + **AmpliTube 5** (latencia real ASIO, aislamiento de canal DI y flujo diario de práctica).
