# Informe de Rendimiento — OmniTube 5 `v0.7.0-rc1` vs `v0.5.0`

- **Fecha**: 2026-12-14 | **Equipo**: Intel Core i5-14600K (20 hilos lógicos), NVIDIA GeForce RTX 5070 (12,227 MiB, driver `621.47`), 31.7 GB RAM, Windows 11 Pro x64.
- **Harness reproducible**: `scripts/benchmark-v070.ps1` (`3` repeticiones × `10 s` reposo + `10 s` minimizada) -> datos sanitizados en [benchmark_v070.json](file:///e:/Projectos/OmniTube5/docs/performance/benchmark_v070.json).

## 1. Comparativa de recursos GUI (`Release x64 ASIO`, WebView2 diferido, sin modelos IA en VRAM)

| Escenario / Métrica | Baseline `v0.5.0` | `v0.7.0-rc1` (mediana 3 reps) | `v0.7.0-rc1` (máx) | Variación |
|---|---:|---:|---:|---|
| Arranque (`WaitForInputIdle`) | `1606 ms` | `2474.2 ms` | `2528.6 ms` | `+868 ms` *(causa identificada: sonda `nvidia-smi` en constructor de `Ajustes`, P2 diferible)* |
| Reposo CPU media (20 hilos) | `0.19 %` | **`0.22 %`** | `0.23 %` | `+0.03 pp` (objetivo `< 1 %` cumplido) |
| Reposo Working Set | `137.66 MB` | **`129.45 MB`** | `132.00 MB` | **`-8.21 MB`** |
| Reposo RAM Privada | `159.75 MB` | **`156.53 MB`** | `156.81 MB` | **`-3.22 MB`** |
| Reposo VRAM Dedicada / Compartida | `58.27 / 3.79 MB` | **`56.95 / 3.72 MB`** | `57.70 / 3.97 MB` | **`-1.32 / -0.07 MB`** (cero modelos IA residentes) |
| Reposo Handles | — | **`792`** | `824` | Estable |
| Minimizada CPU media (10 s) | `0.28 %` | **`0.04 %`** | `0.06 %` | **`-0.24 pp`** |
| Minimizada RAM Privada | `159.79 MB` | **`156.53 MB`** | `156.81 MB` | **`-3.26 MB`** |

## 2. Instrumentación lock-free del callback de audio RT (`48 kHz`, `CallbackTimingAndStressV070Tests`)

| Tamaño de bloque | Presupuesto (`µs`) | `p50 (µs)` | `p95 (µs)` | `p99 (µs)` | `máx (µs)` | Overruns |
|---:|---:|---:|---:|---:|---:|---:|
| `64` muestras | `1333.3` | `0.70` | `0.80` | `0.80` | `10.20` | **`0`** |
| `128` muestras | `2666.7` | `1.30` | `1.40` | `2.50` | `2.60` | **`0`** |
| `256` muestras | `5333.3` | `2.60` | `3.20` | `5.00` | `5.00` | **`0`** |
| `512` muestras | `10666.7` | `5.00` | `7.00` | `9.70` | `65.80` | **`0`** |
| **Soak 20,000 bloques (`~106.7 s`)** | `5333.3` | `6.60` | `10.60` | `12.10` | `1928.20` | **`0`** (`0` NaN) |

## 3. Separación local IA (`htdemucs_6s`, proceso auxiliar aislado, fixture `12.0 s` @ `44.1 kHz`)

| Dispositivo | Tiempo total | RTF | VRAM pico | Recomposición | Deriva frames |
|---|---:|---:|---:|---:|---:|
| **GPU RTX 5070 (`sm_120`, offline)** | `7.12 s` | `0.593` | `734.78 MB` (liberada al salir) | `-17.13 dB` | **`0`** |
| **CPU i5-14600K (4 hilos, offline)** | `5.32 s` | `0.443` | `0.0 MB` | `-17.96 dB` | **`0`** |

## 4. No medido / pendiente de hardware físico
- Latencia round-trip loopback física y XRuns de driver ASIO real con **Behringer UMC204HD**.
- Consumo del proceso hijo `msedgewebview2.exe` reproduciendo partituras en vivo y vídeo YouTube.
