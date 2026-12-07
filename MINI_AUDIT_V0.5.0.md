# MINI_AUDIT_V0.5.0 — Informe de miniauditoría y consolidación (OmniTube 5 v0.5.0)

- **Fecha**: 2026-12-07
- **Commit de partida**: `476ca49bf30817d3d102fa7a71e8d8179a8a5e60` (`0.1.0-dev`)
- **Alcance**: consolidación v0.5.0 antes de iniciar nuevas especificaciones en `docs/specs/next/` (no iniciadas).

## 1. Miniauditoría funcional (§3)

| Funcionalidad | Estado | Evidencia real | Limitaciones / pendiente |
|---|---|---|---|
| Inicio y cierre de aplicación | `VERIFIED` | Arranque `dist\stable\OmniTube5.exe` (`1606 ms`, `0` huérfanos), `01_rig.png` muestra `v0.5.0 (WASAPI+ASIO)` | En automatización PowerShell sin foco GUI `CloseMainWindow()` no cierra ventana; cierre interactivo vía `MainWindow::closeButtonPressed()` |
| Motor de audio WASAPI / ASIO y selección de dispositivos | `IMPLEMENTED` | Compilado con WASAPI + ASIO (`JUCE_ASIO=1`), aislamiento de canal verificado en tests (`GuitarInputChannelIsolationTests`), soak 10,000 bloques PASS | Prueba física real con **Behringer UMC204HD** pendiente del usuario |
| Integración AmpliTube 5 y carga/recuperación VST3 | `VERIFIED` (host/estado) / `IMPLEMENTED` (editor visual) | `OmniTube5Vst3Probe.exe` PASS (`AmpliTube 5` v5.10.9, `13752 B`, `deltaRMS=0.00 dB`, `4749 ms`), `RecoveryJournalTests` + `ScanWorkerSubprocessTests` PASS | Prueba interactiva del editor gráfico nativo con preset real del usuario pendiente |
| Guardado de presets y escenas | `VERIFIED` | `SceneManagerTests` (27/27), `PresetBackupTests` (10/10), selector rápido 1 clic en `Rig` | Verificación manual tras reinicio con preset real pendiente |
| Afinador `OmniTune` y metrónomo | `VERIFIED` (sintético) / `IMPLEMENTED` (físico) | `OmniTuneV050AuditTests` (`meanAbs=0.0019 ct`, `maxAbs=0.0050 ct`, `0` fallos en 42 casos), `MetronomeEngineTests` PASS | Prueba física con guitarra real pendiente |
| Práctica, Speed Trainer y Backing Tracks | `VERIFIED` | `SpeedTrainerAndPlayHeadTests`, `BackingTrackTests`, `PracticeSessionTrackerTests` PASS | Prueba física con audio real pendiente |
| Grabación DI + Wet y Tone Lab | `VERIFIED` (sintético) / `IMPLEMENTED` (físico) | `SessionRecorderTests`, `ToneLabFftAndNoiseTests`, `IntonationAndTensionTests` PASS | Medición con guitarra real pendiente |
| Perfiles de guitarra, Looper, Reamp, MIDI y Teoría | `VERIFIED` | `GuitarProfileManagerTests`, `LooperEngineTests`, `ReampEngineTests`, `MidiControllerTests`, `MusicTheoryEngineTests`, `PracticeMetricsTests` PASS | Prueba física con interfaz MIDI/guitarra pendiente |
| OmniTabs: importación GP/MusicXML, renderizado y sync | `VERIFIED` (núcleo/binario) / `IMPLEMENTED` (WebView2 vivo) | `OmniTabsScoreImporterTests`, `OmniTabsSyncMapTests`, `OmniTabsTransportAndProvidersTests`, `OmniTabsSyncNoRegressionTests`, entrega binaria `/__active_score` | Sincronización confirmada por el usuario en sesión previa; pendiente nueva validación interactiva tras v0.5.0 |
| Calidad sonido sintetizado (SoundFonts MIT SF3) | `VERIFIED` (técnico) / `IMPLEMENTED` (auditivo) | `MS_Basic.sf3` (`48.90 MB`, `2,194` muestras, `MIT`) + `FluidR3Mono_GM.sf3` (`22.61 MB`, `1,186` muestras, `MIT`) + `sonivox.sf2` fallback, `OmniTabsSoundFontManagerTests` (15/15) | Valoración subjetiva de timbre pendiente de escucha humana |
| Mezclador individual (Mute / Solo / Volumen por pista) | `VERIFIED` (modelo/bridge) / `IMPLEMENTED` (auditivo) | `OmniTabsTrackMixerTests` (38/38 sobre cuarteto 4 pistas), precedencia exacta `TinySoundFont.ts`, pestaña `Mezclador` inspeccionada en 1080p/1440p | Prueba auditiva interactiva pendiente; en audio externo/YouTube estéreo el mute MIDI no silencia instrumentos de la grabación estéreo |
| Importación masiva de bibliotecas, manifiestos y cola | `VERIFIED` | `OmniTabsBulkImportAndBenchmarkTests` (44/44), benchmark Release `N=1000` en `582.4 ms`, búsqueda `2.25 ms`, Zip Slip/exe bloqueados | — |
| Persistencia de configuraciones y copia de seguridad | `VERIFIED` | `AppSettings` v1->v2, `SongLibrary` v1->v2 con respaldo automático, E2E `scripts/backup-userdata.ps1` backup+restore PASS | — |
| Sistema de actualizaciones e instalador | `VERIFIED` | `UpdateCryptoAndManifestTests` (CNG ECDSA P-256 + SHA-256), `UpdateSafetyGuardAndMigrationTests`, E2E `scripts/install.ps1` instalación+reinstalación+rollback `0.5.0` PASS | Sin firma comercial Authenticode (aviso SmartScreen esperado); `ISCC.exe` no instalado localmente (se entrega `OmniTube5-0.5.0-win-x64-installer.zip` + `OmniTube5.iss`) |

## 2. Problemas encontrados y corregidos en la miniauditoría (§4, §6)

1. **[CRÍTICO — CORREGIDO] Posible `std::terminate()` en hilos de fondo repetidos de OmniTabs (`src/ui/OmniTabsComponent.cpp`)**: `bulkThread` y `alignThread` (`std::unique_ptr<std::thread>`) podían quedar `joinable()` tras terminar un trabajo y provocar `std::terminate()` al lanzar una segunda importación masiva o segunda alineación DTW. Corregido haciendo `.join()` y `.reset()` antes de crear un nuevo hilo.
2. **[OPTIMIZACIÓN — CORREGIDO] Temporizador innecesario a 20 Hz en `OmniTabsComponent`**: el temporizador arrancaba incondicionalmente al abrir la pestaña aunque el modo fuera `alphaTabSynth` o estuviera detenido/minimizado. Ahora solo corre en modo `localAudioNative` mientras reproduce, se detiene en pausa/stop/desactivación y se salta si la ventana está minimizada.
3. **[LIMPIEZA — CORREGIDO] Liberación explícita de WebView2 en destructor (`~OmniTabsComponent`)**: añadido `webView.reset()` explícito para garantizar cierre limpio de procesos hijos `msedgewebview2.exe`.
4. **[VERSIONADO — CORREGIDO] Consistencia de versión `0.5.0`**: actualizado `VERSION`, `scripts/install.ps1`, `scripts/OmniTube5.iss` y `User-Agent` en `TabSearchProviders.cpp`.
5. **[RESPALDO — AÑADIDO] Utilidad de copia de seguridad local (`scripts/backup-userdata.ps1`)**: respalda y restaura `%LOCALAPPDATA%\OmniTube5\` con manifiesto de esquemas v0.5.0 y protección contra sobrescritura accidental.

## 3. Tabla comparativa de rendimiento (§5, §15)

| Escenario | Métrica | Antes (`0.1.0-dev`) | Después (`0.5.0`) | Diferencia | Método y limitaciones |
|---|---|---|---|---|---|
| Arranque | `BootMs` | `1696 ms` | `1606 ms` | `-90 ms` (`-5.3 %`) | Release x64 `dist\stable\OmniTube5.exe`, WebView2 diferido |
| Reposo (5 s) | CPU media (20 hilos) | `0.11 %` | `0.19 %` | `+0.08 pp` | Ventana breve 5 s; ambos valores < 0.25 % |
| Reposo (5 s) | RAM WS / Privada | `137.76` / `156.48 MB` | `137.66` / `159.75 MB` | `-0.10` / `+3.27 MB` | `Process.WorkingSet64` / `PrivateMemorySize64` |
| Reposo (5 s) | GPU VRAM Ded. / Comp. | `56.70` / `3.80 MB` | `58.27` / `3.79 MB` | `+1.57` / `-0.01 MB` | Contadores Windows `\GPU Process Memory(pid_*)` |
| Minimizado (5 s) | CPU media | `0.20 %` | `0.28 %` | `+0.08 pp` | `SW_MINIMIZE`, sin actividad de repintado |
| AmpliTube 5 VST3 | Sonda completa | `6430 ms` | `4749 ms` | `-1681 ms` (`-26.1 %`) | `OmniTube5Vst3Probe.exe`, `deltaRMS = 0.00 dB` |
| Biblioteca masiva | Import `N=1000` (Release) | `667.1 ms` | `582.4 ms` | `-84.7 ms` (`-12.7 %`) | `OmniTabsBulkImportAndBenchmarkTests`, búsqueda `2.25 ms` |
| Afinador sintético | Error medio / máx (42 casos) | `0.0045` / `0.0150 ct` | `0.0019` / `0.0050 ct` | `0` fallos | `OmniTuneV050AuditTests` @ 48 kHz MPM (`A4 = 440 Hz`) |

## 4. Seguridad, licencias y limitaciones (§11)
- **Escaneo de secretos**: `0` tokens, claves API ni credenciales encontrados en `src/`, `scripts/` o `assets/omnitabs/`.
- **Higiene Git**: `references/`, `build/` y `dist/` excluidos de Git; repositorio `fabi799/OmniTube5` privado intacto.
- **Licencias**: todas las dependencias directas (`JUCE 9.0.6`, `VST3 SDK 3.8.0 MIT`, `ASIO SDK 2.3`, `PitchDetectorTuner MIT`, `alphaTab 1.9.0 MPL-2.0`, `Bravura OFL-1.1`, `sonivox.sf2 Apache-2.0`, `MS_Basic.sf3 MIT`, `FluidR3Mono_GM.sf3 MIT`, `WebView2 SDK BSD-3-Clause`) documentadas con avisos conservados en `THIRD_PARTY_LICENSES.md` y `omnitabs_assets/vendor/`.
- **Integridad vs. Autenticidad**: los hashes en `SHA256SUMS.txt` verifican integridad de descarga; no sustituyen a una firma criptográfica Authenticode/ECDSA de producción.
- **Limitación conocida en pruebas Debug**: en compilación Debug sin optimizaciones (`/Od`), la suite combinada de 66 tests (que incluye soak de 10,000 bloques + benchmark de 1,000 archivos + 126 bloques de afinador) superó el timeout de 60 s; en **Release x64** las **66/66 suites pasan en `2.52 s` con 0 fallos**.
