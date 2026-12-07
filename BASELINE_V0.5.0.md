# BASELINE_V0.5.0 — Línea base de rendimiento y métricas reales (OmniTube 5 v0.5.0)

- **Fecha de medición**: 2026-12-07
- **Commit de partida (ANTES)**: `476ca49bf30817d3d102fa7a71e8d8179a8a5e60` (`0.1.0-dev`)
- **Versión consolidada (DESPUÉS)**: `0.5.0` (Release x64 ASIO + WASAPI)
- **Equipo efectivo de prueba**:
  - **CPU**: Intel Core i5-14600K (14 núcleos físicos / 20 procesadores lógicos; CPU% normalizado al conjunto de 20 procesadores lógicos)
  - **GPU**: NVIDIA GeForce RTX 5070 (12,227 MiB VRAM total)
  - **RAM**: 31.7 GB DDR4
  - **SO**: Microsoft Windows 11 Pro `10.0.26300` x64
  - **Plan de energía**: Equilibrado (`381b4222-f694-41f0-9685-ff5bb260df2e`)
  - **Resolución de capturas**: `1920×1080` y `2560×1440`
  - **Herramientas**: PowerShell 5.1 (`System.Diagnostics.Process`, `Stopwatch`, contadores Windows `\GPU Process Memory(pid_*)\Dedicated Usage` y `Shared Usage`), `nvidia-smi`, `OmniTube5Tests.exe` (Release), `OmniTube5Vst3Probe.exe` (Release).

## 1. Comparativa ANTES vs. DESPUÉS (Release x64 ASIO)

| Escenario | Métrica | Antes (`0.1.0-dev`) | Después (`0.5.0`) | Diferencia | Método y limitaciones |
|---|---|---|---|---|---|
| 1. Aplicación recién iniciada | Tiempo de arranque (`WaitForInputIdle`) | `1696 ms` | `1606 ms` | `-90 ms` (`-5.3 %`) | `Stopwatch` sobre `dist\stable\OmniTube5.exe` (WebView2 diferido) |
| 2. Aplicación en reposo (5 s) | CPU media (20 hilos lógicos) | `0.11 %` (`109.4 ms`) | `0.19 %` (`187.5 ms`) | `+0.08 pp` | Ventana de 5 s en módulo `Rig` sin dispositivo abierto |
| 2. Aplicación en reposo (5 s) | RAM Working Set / Privada | `137.76 MB` / `156.48 MB` | `137.66 MB` / `159.75 MB` | `-0.10 MB` / `+3.27 MB` | `Process.WorkingSet64` / `PrivateMemorySize64` |
| 2. Aplicación en reposo (5 s) | VRAM Dedicada / Compartida (proceso) | `56.70 MB` / `3.80 MB` | `58.27 MB` / `3.79 MB` | `+1.57 MB` / `-0.01 MB` | Contadores Windows `\GPU Process Memory(pid_*)` |
| 3. Aplicación minimizada (5 s) | CPU media / RAM Privada | `0.20 %` / `156.48 MB` | `0.28 %` / `159.79 MB` | `+0.08 pp` / `+3.31 MB` | `ShowWindow(SW_MINIMIZE)`; temporizador UI pausado |
| 4. Motor de audio activo sin plugins | Soak 10,000 bloques RT (48 kHz / 256) | PASS (`0` XRuns sintéticos) | PASS (`0` XRuns sintéticos) | Sin regresión | `ProlongedAudioSoakTests` (~53.3 s simulados en callback RT); loopback físico `NO MEDIDO` (requiere interfaz física conectada) |
| 5. AmpliTube 5 VST3 (`5.10.9`) | Descubrimiento + 2 instancias + estado 13.7 KB | `6430 ms` (`deltaRMS=0.00 dB`) | `4749 ms` (`deltaRMS=0.00 dB`) | `-1681 ms` (`-26.1 %`) | `OmniTube5Vst3Probe.exe` real (latencia declarada por plugin: `7` muestras @ 48 kHz/256; loopback físico `NO MEDIDO`) |
| 6. OmniTabs (bibliotecas masivas) | Importación `N=10 / 100 / 1000` (Release) | `14.9 / 91.1 / 667.1 ms` | `8.6 / 42.3 / 582.4 ms` | `-12.7 %` en `N=1000` | `OmniTabsBulkImportAndBenchmarkTests` (`indexInPlace`); búsqueda `N=1000`: `2.25 ms` |
| 6–7. OmniTabs reproduciendo tab/sync (WebView2 vivo) | CPU/RAM proceso hijo `msedgewebview2.exe` | `NO MEDIDO` | `NO MEDIDO` | — | Requiere sesión interactiva GUI con apertura de pestaña OmniTabs y escucha humana |
| 8–10. Tone Lab / Grabación / Combinado físico | CPU/XRuns con UMC204HD + guitarra real | `NO MEDIDO` | `NO MEDIDO` | — | Validado en soak sintético (`ProlongedAudioSoakTests` + `SessionRecorderTests` + `ToneLabFftAndNoiseTests`); pendiente hardware físico |

## 2. Precisión cuantitativa del afinador (`OmniTuneV050AuditTests`, Release 48 kHz, `A4 = 440 Hz`, algoritmo MPM)

- **42 casos (6 cuerdas estándar `E2..E4` × `{-10, -5, -1, 0, +1, +5, +10}` cents)**:
  - Error absoluto medio: **`0.0019 ct`**
  - Error absoluto máximo: **`0.0050 ct`**
  - Fallos de detección / errores de octava: **`0 / 42`**
- **Señal débil (`-36 dBFS`)**: `0.001 ct`
- **Onda con armónicos (1.º–4.º)**: `0.001 ct`
- **Ruido moderado (`SNR ~20 dB`)**: `0.395 ct`
- **Afinación alternativa (`Drop D`, `D2 = 73.42 Hz`)**: `0.002 ct`
- **Estabilización en salto `A2 -> E4`**: `1` bloque de análisis (`~85.3 ms` @ 4096 muestras / 48 kHz)
- **Nota honesta**: resultados obtenidos sobre señales sintéticas deterministas con el motor real de producción `OmniTuneEngine`; la precisión con guitarra física (`Squier Affinity Stratocaster HSS` + `UMC204HD`) requiere verificación local del usuario.
