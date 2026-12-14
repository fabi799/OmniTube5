# DECISIONS — OmniTube5

Registro de decisiones arquitectónicas (ADR). Estado actual: **ADR-0001 ACCEPTED** (arquitectura verificada con compilación Debug WASAPI, Release ASIO, `OmniTube5Tests` al 100 % y PoC real contra `AmpliTube 5.vst3` v5.10.9). Las preferencias y requisitos de `PROJECT_SPEC.md` siguen vigentes.

## ADR-0001 — Arquitectura y dependencias iniciales

- **Estado**: **ACCEPTED** (verificado el 2026-12-06).
- **Fecha**: 2026-12-06.
- **Tarea**: `OMNI-001`.
- **Decisión**: Desarrollar OmniTube 5 como aplicación nativa de escritorio en **C++20 + JUCE 9.0.6 (commit fijado `654bdbc7a9db0dae90849b44abe91f339e9f0768`, `LANGUAGES C CXX`, `JUCE_MODULES_ONLY=ON`) + CMake (`3.31.6-msvc6`) + Ninja Multi-Config (`1.12.1`) + MSVC x64 (`14.44.35207`, Windows 11 SDK `10.0.26100.0`)**, usando directamente las APIs oficiales de JUCE (`AudioDeviceManager`, `AudioPluginFormatManager`, `VST3PluginFormat`, `AudioPluginInstance`, inspiradas en `extras/AudioPluginHost`) sin hacer fork de AmpForge ni Plectrify.
- **Nota técnica verificada (`JUCE_MODULES_ONLY=ON`)**: `juceaide.exe` en JUCE 9.0.6 usa `main(int, char**)` ANSI y falla con rutas Windows que contienen caracteres no ASCII (p. ej. `Fabisuç`). Activar la opción oficial `JUCE_MODULES_ONLY=ON` configura todos los módulos `juce::juce_*` sin depender de `juceaide`, sustituyendo el `.rc` por `src/resources/OmniTube5.rc.in` configurado por CMake.
- **Resultado de la PoC real (§30.3)**:
  - `OmniTube5Tests` (Debug WASAPI y Release ASIO): **9/9 suites PASS, 0 fallos**.
  - `OmniTube5Vst3Probe.exe` contra `C:\Program Files\Common Files\VST3\AmpliTube 5.vst3`: descubrió `AmpliTube 5` (`IK Multimedia`, `5.10.9`, `UID VST3-AmpliTube 5-203de07c-64d69c5c`), instanció bus mono->estéreo (`1/2`) a 48 kHz / 256 muestras (latencia reportada `7` muestras, `0` programas VST3 expuestos, `2097` parámetros), procesó DI sintético de 440 Hz con salida finita, capturó estado opaco (`13752` bytes, validado vía `RecoveryJournal`), descargó limpiamente y restauró en una instancia nueva con `deltaRMS = 0.00 dB`.
  - **Implicación empírica para §9.4**: `AmpliTube 5.vst3` expone `0` programas VST3, confirmando que el flujo obligatorio de §9.4 (selección en el editor nativo + captura/restauración de estado VST3 opaco en escenas de OmniTube) es el mecanismo fiable.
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

## ADR-0002 — Actualizador seguro nativo Windows CNG (ECDSA P-256 + SHA-256) e instalador por usuario

- **Estado**: **ACCEPTED** (2026-12-07).
- **Tarea**: `OMNI-090` (§27.4, §27.6–§27.11, §31).
- **Evaluación de Velopack (§27.6)**:
  - Velopack (`Velopack.C` + CLI `vpk` + bootstrapper `Update.exe`) requiere instalar el SDK de .NET/CLI adicional y está orientado principalmente a feeds públicos o servidores propios; en este entorno Windows 11 no están instalados .NET SDK, `vpk` ni Inno Setup, y el repositorio es **privado** (`fabi799/OmniTube5`) donde no se permiten tokens incrustados en binarios.
- **Decisión**:
  - Implementar un motor nativo auditable sin dependencias externas en `src/updater/UpdateManager.h/.cpp` apoyado en las APIs oficiales de Windows:
    - **Windows CNG (`bcrypt.dll`)**: verificación criptográfica **ECDSA P-256** (`BCRYPT_ECCPUBLIC_BLOB` 72 bytes + firma 64 bytes `(r||s)`) y cálculo **SHA-256** por streaming (64 KB) sobre paquetes ZIP. Compatible bit a bit con `.NET ECDsaCng` usado en `scripts/sign-manifest.ps1`.
    - **Windows Credential Manager (`advapi32.dll`, `CredReadW`/`CredWriteW`/`CredDeleteW`)**: almacenamiento opcional revocable de un token de solo lectura (`OmniTube5/UpdateReadOnlyToken`) sin guardarlo jamás en Git, JSON ni en el binario.
    - **`UpdateSafetyGuard`**: bloquea cualquier reinicio automático durante grabación, Looper activo, guardado de escena, exportación o audio activo sin MUTE, priorizando «Instalar al cerrar» tras liberar `AudioEngine` y VST3.
  - **Instalador Windows x64 por usuario**: `scripts/install.ps1` + `scripts/uninstall.ps1` (instalación en `%LOCALAPPDATA%\Programs\OmniTube5`, respaldo automático en `rollback\<versión>\`, registro `HKCU\...\Uninstall\OmniTube5` y preservación estricta de `%LOCALAPPDATA%\OmniTube5\`) más plantilla `scripts/OmniTube5.iss` para compilar `setup.exe` cuando Inno Setup 6 esté disponible.
  - **CI / Releases**: `.github/workflows/ci.yml` (`contents: read`) y `.github/workflows/release.yml` (solo `workflow_dispatch` creando Release en borrador `--draft`), con todas las acciones externas fijadas a commits SHA de 40 caracteres verificados.
- **Limitaciones documentadas**:
  - Los binarios sin certificado Authenticode de confianza pública mostrarán advertencias de **Windows SmartScreen**.
  - Las claves privadas de firma ECDSA P-256 se generan y almacenan exclusivamente fuera del repositorio (`%USERPROFILE%\.omnitube5-signing\`).

## ADR-0003 — Rediseño profesional de interfaz: sistema *Slate & Copper Studio Workstation*

- **Estado**: **ACCEPTED** (2026-12-07).
- **Tareas**: `UI-000`–`UI-080` (`REDESIGN_SPEC.md`).
- **Investigación real en Internet (§3)**:
  - **Estaciones de guitarra (`Neural DSP`, `Guitar Rig 7`, `Helix Native`, `AmpliTube 5`)**: `Neural DSP` destaca por cero ruido visual y flujo *plug-and-play* inmediato; `Helix Native` aporta el diagrama de bloques lineal de la cadena de señal (`DI -> Procesador -> Salida`); `Guitar Rig 7` destaca por su navegador basado en etiquetas/filtros rápidos; `AmpliTube 5` advierte del riesgo de congestión cuando se abusa de texturas densas y textos diminutos.
  - **DAWs e instrumentación técnica (`Bitwig Studio`, `DaVinci Resolve`, `FabFilter`, `iZotope`)**: arquitectura de 4 zonas (barra superior utilitaria fina, rail lateral estable, área de trabajo central limpia e inspector contextual colapsable a la derecha), medidores de alta precisión con *peak-hold* y clic para resetear *clip*, espectros con rejilla calibrada dBFS/Hz y fondos oscuros neutros de baja fatiga visual donde el color se reserva para estados reales.
  - **Afinadores de precisión (`Peterson StroboSoft`, `TC Electronic PolyTune`)**: enfoque híbrido combinando la macro-legibilidad instantánea de nota/desviación de PolyTune con la precisión continua sin saltos del estroboscopio de fase de Peterson.
- **Auditoría previa al rediseño (`dd434c7`) y métricas baseline (§4, §13.3)**:
  - Problemas detectados: `OmniLookAndFeel.cpp` casi por defecto (17 líneas), 8 pestañas horizontales en la parte superior más sub-pestañas anidadas, barra de título gigante repitiendo el nombre, 3 tarjetas genéricas en `Inicio`, medidores DI/OUT en texto plano en lugar de barras LED con *peak-hold*, ausencia de persistencia de ventana/módulo/inspector y temporizador a 30 Hz reconstruyendo textos de pestañas ocultas incluso minimizado.
  - **Baseline real medido (`dist/stable/OmniTube5.exe` en Windows 11 x64, i5-14600K)**: `BootMs = 1840 ms`, `WorkingSet = 135.84 MB`, `PrivateMemory = 160.74 MB`, `IdleCpu = 0.77 %` (`765.6 ms` de CPU en 5 s de reposo).
- **Dirección visual seleccionada (§6, §7, §8)**:
  - Híbrido coherente **Slate & Copper Studio Workstation** (Propuestas A + B + C): paleta `#181A1B` / `#232627` / `#2D3031` / `#35393A` / `#3C4142`, texto `#E1E3DF` / `#A0A7A5`, acento cobre moderado `#C18B59`, estados semánticos `#86A878` / `#D4B16A` / `#C46D65` / `#7296B1` acompañados siempre de texto/símbolo; radios de `3 px` sin botones píldora ni degradados decorativos.
  - Tipografía nativa Windows verificada localmente: `Segoe UI` / `Segoe UI Semibold` para interfaz y `Cascadia Mono` (fallback `Consolas`) para cifras tabulares (dBFS, Hz, cents, BPM, latencia).
  - Iconografía 100 % vectorial propia mediante `juce::Path` (`StudioIcon`), cero emojis y cero dependencias externas nuevas.
  - Framework conservado: **JUCE 9.0.6 nativo** (sin cambios de framework ni pérdida de funcionalidades).

## ADR-0004 — Integración de OmniTabs: alphaTab 1.9.0 en WebView2 diferido + núcleo nativo C++20

- **Estado**: **ACCEPTED** (2026-12-07).
- **Tareas**: `OT-00`–`OT-09` (`OMNITABS_SPEC.md`).
- **Contexto**: Integrar una experiencia de tablaturas interactivas tipo Songsterr / Guitar Pro 8 / Soundslice como nueva pestaña dentro de OmniTube 5, sin romper el motor de audio nativo C++/JUCE, sin añadir dependencias de Node/npm en la máquina del usuario y respetando estrictamente licencias y términos de servicio de terceros.
- **Decisión**:
  - **Motor de partitura y tablatura**: adoptar el paquete oficial precompilado **`@coderline/alphatab` `1.9.0`** (`MPL-2.0`, SHA-256 `e9e9b795f9803fda6cf00c0e6c8cb412c6e1033fb7979fc1bc40c1e1ecccaf35`), junto con su fuente SMuFL **Bravura** (`OFL-1.1`) y SoundFont **`sonivox.sf2`** (`Apache-2.0`), servidos localmente mediante `juce::WebBrowserComponent::Options::withResourceProvider` bajo el origen virtual `https://juce.backend/` (100 % operativo offline, sin CDN ni servidor HTTP local en `localhost`).
  - **Host embebido diferido**: habilitar `JUCE_WEB_BROWSER=1` y `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` **únicamente** en el ejecutable GUI `OmniTube5` usando el paquete oficial **`Microsoft.Web.WebView2` `1.0.2903.40`** (`BSD-3-Clause`, SHA-256 `ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74`), manteniendo `omnitube_core`, `OmniTube5Tests` y `OmniTube5ScanWorker` libres de WebView2 (`JUCE_WEB_BROWSER=0`). La instancia de `WebView2` se crea de forma **diferida** al abrir por primera vez la pestaña `OmniTabs` para mantener `0 ms` de sobrecoste en el arranque de OmniTube 5.
  - **Núcleo nativo C++20 en `omnitube_core` (`src/omnitabs/`)**: `ScoreImporter` (validación estricta de extensiones, límite 32 MB, protección ZIP-bomb/path-traversal/XXE, SHA-256 y copia gestionada preservando originales en solo lectura), `SongLibrary` (JSON versionado atómico en `%LOCALAPPDATA%\OmniTube5\omnitabs\`), `SyncMap` (puntos de anclaje por compás con Undo/Redo y exportación `FlatSyncPoint` con clave `barOccurence`), `TransportCoordinator` (reloj único con generación de sesión y 3 modos mutuamente excluyentes: `alphaTabSynth`, `localAudioNative`, `youtubeIframe`), `TabSearchProviders` (YouTube Data API v3 con clave opcional en Windows Credential Manager, MusicBrainz v2 y enlaces externos autorizados sin scraping) y `LocalAudioAligner` (detección de onsets + DTW cancelable fuera del hilo RT).
  - **Coexistencia de audio real con AmpliTube 5**: para pistas de audio locales (`.wav`, `.flac`, `.mp3`, `.ogg`), OmniTabs reutiliza `AudioEngine::BackingTrackPlayer` en el bus post-VST3 para que la guitarra continúe procesándose a través de AmpliTube 5 VST3 sin conflictos de driver ASIO/WASAPI. Para YouTube, se incrusta el **YouTube IFrame Player API oficial** en un contenedor visible (`>= 300×170 px`) sin descarga ni extracción de audio.
- **Alternativas descartadas**:
  - **Scraper / API privada de Songsterr o Ultimate Guitar**: descartado por incumplir términos de servicio y ser frágil.
  - **Renderizador de tablatura propio desde cero en JUCE `Graphics`**: descartado por complejidad desproporcionada frente a la madurez de alphaTab para GP3/GP4/GP5/GPX/GP/MusicXML.
  - **Electron / Chromium embebido / servidor local Node**: descartado por coste de RAM, tamaño del binario y duplicidad de ecosistemas.
- **Referencias auditadas**: registradas con commits y licencias en `docs/OMNITABS_REFERENCES.md` y `THIRD_PARTY_LICENSES.md`.

## ADR-0005 — Refinamiento de OmniTabs: SoundFonts MIT SF3 (`MS Basic` / `FluidR3Mono`), Mezclador real por pista e Importación masiva

- **Estado**: **ACCEPTED** (2026-12-07).
- **Tareas**: `OT-10`–`OT-15` (`OMNITABS_REFINEMENT_SPEC.md`).
- **Diagnóstico real de síntesis (§2)**:
  - La causa principal de la baja calidad percibida en la guitarra sintetizada era el banco por defecto `sonivox.sf2` (**`1.29 MB`**, **`132` presets**, solo **`182` muestras totales** en todo el banco GM — wavetable móvil legado de Android).
  - `alphaTab 1.9.0` soporta nativamente SoundFont 2 (`.sf2`) y SoundFont 3 comprimido Ogg Vorbis (`.sf3`, `@since 1.4.0`), así como `changeTrackMute`, `changeTrackSolo`, `changeTrackVolume` y `masterVolume` en vivo sin reiniciar reproducción ni romper la sincronización.
  - Inspección real del código fuente `TinySoundFont.ts` (`L206-208`): `isChannelMuted = _mutedChannels.has(ch) || (anySolo && !_soloChannels.has(ch))`. Mute prevalece sobre Solo, desactivar Solo conserva los silenciamientos previos y se permiten múltiples pistas en Solo simultáneamente.
- **Decisión de SoundFonts (§3)**:
  - Incluir dos bancos GM de licencia **`MIT`** verificada procedentes de `musescore/MuseScore/share/sound/`, fijados por SHA-256 en `cmake/Dependencies.cmake`:
    - **`MS_Basic.sf3`** (`48.90 MB`, `309` presets, **`2,194` muestras** — 12.1× más muestras que `sonivox.sf2`, SHA-256 `5ea2375e8bd7d8e71def1036978c1621e85b66934169b6a2744b27b9b3c2d99c`, `MIT`) como banco recomendado de máxima calidad.
    - **`FluidR3Mono_GM.sf3`** (`22.61 MB`, `197` presets, **`1,186` muestras** — 6.5× más muestras que `sonivox.sf2`, SHA-256 `2aacd036d7058d40a371846ef2f5dc5f130d648ab3837fe2626591ba49a71254`, `MIT`) como modo equilibrado.
    - **`sonivox.sf2`** (`1.29 MB`, `182` muestras, `Apache-2.0`) se conserva siempre como modo ligero y fallback offline garantizado.
  - Soportar importación local por el usuario de cualquier `.sf2`/`.sf3` autorizado (p. ej. `FluidR3_GM.sf2` 148 MB `MIT` o `GeneralUser-GS.sf2` 32 MB bajo *GeneralUser GS License v2.0*, que no se empaqueta por defecto debido a su descargo de procedencia de muestras).
  - Entregar el SoundFont activo por streaming binario vía `withResourceProvider` (`/__active_soundfont`) sin sobrecoste Base64.
- **Decisión de Mezclador y Biblioteca masiva (§4–§5)**:
  - Implementar `SoundFontManager`, `TrackMixerModel` y `BulkLibraryImporter` en C++20 dentro de `omnitube_core`, con migración limpia `SongLibrary` `v1 -> v2` (copia de seguridad automática `library.schema1.bak.json`) que preserva todas las canciones, `SyncMap`s y ajustes existentes.
  - Conservar sin cambios la sincronización (`SyncMap`, `TransportCoordinator`, `BackingTrackPlayer` post-VST3 y YouTube IFrame) y el canal de guitarra real (AmpliTube 5 VST3).
  - Documentar **Demucs/UVR5** (separación de stems por IA) como tarea P3 opcional futura en proceso externo por requerir Python + PyTorch + pesos multi-GB, sin añadir dependencias pesadas al núcleo C++.

## ADR-0006 — Consolidación y publicación del punto de recuperación `v0.5.0`

- **Estado**: **ACCEPTED** (2026-12-07).
- **Tarea**: `REL-050` (`RELEASE_V0.5.0_SPEC.md`).
- **Decisión**: Consolidar el estado actual como versión **`0.5.0`** con etiqueta anotada `v0.5.0`, rama de mantenimiento `release/0.5`, informes `BASELINE_V0.5.0.md` / `MINI_AUDIT_V0.5.0.md` / `RECOVERY_V0.5.0.md`, utilidad `scripts/backup-userdata.ps1` y GitHub Release en el repositorio privado `fabi799/OmniTube5` marcada como **pre-release (`--prerelease`)** para reflejar honestamente que las pruebas físicas de hardware (`Behringer UMC204HD` + `Squier Affinity Stratocaster HSS` + escucha humana) quedan pendientes de verificación local del usuario.
- **Desarrollo futuro**: toda nueva funcionalidad (`docs/specs/next/`) se desarrollará en ramas separadas sin modificar `release/0.5` ni la etiqueta `v0.5.0`.

## ADR-0007 — Integración opcional de proveedor comunitario Songsterr en OmniTabs (Opción A, sin SQLite)

- **Estado**: **ACCEPTED** (2026-12-10, en rama `feat/omnitabs-songsterr`).
- **Contexto**: El usuario desarrolló y validó localmente un prototipo en `PruebaIntegracion/` (20/20 canciones reales convertidas a `.gp` vía `songsterr.js` + `Gp7Exporter`) y solicitó integrarlo de forma segura en OmniTabs sin romper la biblioteca ni el motor existente, eligiendo explícitamente **Opción A** (sin añadir SQLite).
- **Decisión**:
  - **Cero dependencias nuevas de terceros**: se integra `SongsterrHttpClient` (WinHTTP endurecido enlazando `Winhttp.lib`, HTTPS obligatorio, allowlist estricta `www.songsterr.com` / `dqsljvtekg760.cloudfront.net` / `d3d3l6a6rcgkaf.cloudfront.net`, límite de respuesta 16 MB y cancelación cooperativa) + `SongsterrClient` (UTF-8 seguro, backoff cancelable, guardas `isBlocked`/`hasPlayer`/`tracks`/`ERR_ACCESS_POLICY`, fallback CDN y parser de `/api/video-points` -> `SyncMap` + `linkedYouTubeVideoId`).
  - **Persistencia unificada en `SongLibrary` v2**: el `.gp` exportado en WebView2 por `assets/omnitabs/vendor/songsterr.js` (adaptación MIT de `nparbs/tabplayer`) se valida e importa vía `SongLibrary::importAndAddScore(...)` con `origin = "songsterr"` y `originalSourcePath = "songsterr://<id>/<rev>"`, habilitando acierto de caché local `0 HTTP` mediante `SongLibrary::findBySongsterrId(...)`, compatibilidad total con `SoundFontManager` SF3, `TrackMixerModel`, `SyncMap`, `YouTube IFrame` y `scripts/backup-userdata.ps1`.
  - **Aislamiento y política de degradación**: el buscador vive en una ventana no modal dedicada (`SongsterrSearchWindow`, HWND propio sobre WebView2). Nunca se eluden CAPTCHAs ni controles anti-bot: ante `ERR_ACCESS_POLICY`/bloqueo, se muestra error claro y el botón `Abrir en navegador` (`fallbackUrl`) sin afectar a las canciones locales ni al núcleo de audio.
  - **Higiene Git**: `/PruebaIntegracion/` excluido en `.gitignore` para no versionar copias duplicadas de JUCE/WebView2/alphaTab ni bases de datos locales.

## ADR-0008 — Automatización segura de escenas AmpliTube por canción y compás (`NX-02`)

- **Estado**: **ACCEPTED** (2026-12-14, en rama `develop`).
- **Tareas**: `NX-02` (`docs/specs/next/02_SCENE_AUTOMATION_SPEC.md`, `NEXT_PHASE_V0.7.0_SPEC.md` §5).
- **Decisión**:
  - **Sin segundo host VST3**: reutilizar el único `AudioEngine` + `Vst3PluginHost` + `SceneManager` + `RecoveryJournal` existentes. No instanciar una segunda instancia de AmpliTube 5 por defecto (coste de CPU/RAM, licencia y riesgos de estabilidad).
  - **Tres tipos de cue honestos (`src/omnitabs/SceneAutomation.{h,cpp}`)**:
    1. `snapshot`: restauración de estado opaco VST3 precargado en memoria (`PreloadedScenePayload`, cero I/O de disco en la transición) vía `AudioEngine::restoreAutomatedSceneState` (`withAudioCallbackPaused` con fade-out/fade-in seguro de ~25 ms + techo de ganancia `kMaxSafeAutomatedOutputGain = 0.50f` + preservación estricta de `emergencyMute`).
    2. `midiProgramOrCc`: inyección lock-free SPSC (`AudioEngine::automationMidiFifo`, 64 slots, productor único Message Thread -> consumidor único RT Audio Thread) directamente en `pluginMidiBuffer`, sin pausas de callback ni asignaciones, usando canal/PC/CC explícitamente configurados por el usuario.
    3. `manualReminder`: aviso visual no intrusivo sin tocar el plugin (recomendado como fallback honesto para modos con jitter alto como YouTube IFrame).
  - **Modelo temporal y persistencia**: `SceneCue` direccionado por `(barOccurrence, barIndex, barPosition)` para distinguir repeticiones/endings/saltos; `derivedTimeMs` recalculado desde `SyncMap` (nunca única fuente de verdad); estrictamente **opt-in** por canción (`automationEnabled = false`, `autoLoadInitialSceneOnOpen = false`); persistencia JSON atómica independiente en `%LOCALAPPDATA%\OmniTube5\omnitabs\automation\<songId>.automation.json` (`schemaVersion = 1`) sin romper `SongLibrary` v2 ni modificar partituras originales.
  - **Protecciones operativas**: políticas configurables de Seek (por defecto restaura como máximo el último cue previo sin disparar en cascada los intermedios saltados), rearme limpio en seek atrás / bucle A-B / cambio de velocidad, `OverrideMode` manual (`untilNextCue` / `lockedUntilReenabled`), circuito de protección tras `2` fallos consecutivos y aviso explícito de límites de precisión por backend (`Audio Local` vs `Synth alphaTab` vs `YouTube IFrame`).

## ADR-0009 — Infraestructura compartida de IA local (`LocalComputeService` + `LocalModelManager`, `NX-00`)

- **Estado**: **ACCEPTED** (2026-12-14, en rama `develop`).
- **Tareas**: `NX-00` (`docs/specs/next/00_LOCAL_FIRST.md`, `NEXT_PHASE_V0.7.0_SPEC.md` §6).
- **Hardware local verificado**: `NVIDIA GeForce RTX 5070` (`12,227 MiB` VRAM, driver `621.47`, CUDA UMD `13.5`, Compute Capability `12.0` / Blackwell `sm_120`), `E:\` con `431.3 GB` libres y `uv 0.13.15` disponible sin necesidad de modificar Python/CUDA globales de Windows.
- **Decisión**:
  - **100 % local-first y opt-in**: cero APIs de IA externas, cero subida de audio/DI/datos, y cero descargas automáticas multi-GB sin consentimiento explícito (`scripts/setup-local-ai.ps1` exige `-AcceptDownload` y muestra tamaños y licencias antes de instalar).
  - **Aislamiento total del hilo RT (`src/ai/LocalComputeService.{h,cpp}`)**: proceso auxiliar separado sin puertos de red ni shell (`CreateProcessW` con argumentos escapados + pipes anónimos Win32 `stdin`/`stdout` en JSONL `protocolVersion = 1` con cota `1 MB`), adjuntado a un **Windows Job Object (`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`)** para garantizar cero procesos huérfanos en cancelación, timeout o cierre.
  - **Cola acotada, staging atómico y prioridad al audio**: máximo `1` trabajo pesado simultáneo, staging en `.tmp_<jobId>` movido atómicamente solo tras validación de artefactos, y callback `isAudioBusyCallback` que pospone trabajos pesados durante grabación/audio crítico.
  - **Portabilidad y gestor de modelos (`src/ai/LocalModelManager.{h,cpp}`)**: raíz configurable en `AppSettings` (`customAiStorageDir`, sin letras de unidad hardcodeadas), rutas relativas en `models_manifest.json`, verificación de espacio libre/permisos (`GetDiskFreeSpaceExW` + sonda de escritura), importación estrictamente solo lectura con `.part` + verificación SHA-256 y claves de caché deterministas por contenido.
  - **Runtime Blackwell `sm_120` y fallback CPU**: `scripts/setup-local-ai.ps1` prepara un venv aislado Python `3.12` vía `uv` con PyTorch CUDA `cu128` (`BSD-3-Clause`, `https://download.pytorch.org/whl/cu128`, ~2.5 GB) o variante `-CpuOnly` (~250 MB); `scripts/ai_worker.py` fuerza modo offline (`HF_HUB_OFFLINE=1`, `TORCH_HUB_OFFLINE=1`), acota hilos CPU y libera VRAM (`torch.cuda.empty_cache()` + `gc.collect()`) al concluir cada trabajo.

## ADR-0010 — Separación local de instrumentos (`htdemucs_6s` + `StemSetManager` + `StemPlayer`, `NX-03`)

- **Estado**: **ACCEPTED** (2026-12-14, en rama `develop`).
- **Tareas**: `NX-03` (`docs/specs/next/03_STEM_SEPARATION_LOCAL_SPEC.md`, `NEXT_PHASE_V0.7.0_SPEC.md` §7).
- **Verificación real del runtime Blackwell `sm_120` en `E:\OmniTube5_AI\venv` (`NX-00` cerrado a `VERIFIED`)**:
  - `Python 3.12.16`, `torch 2.11.0+cu128`, `torchaudio 2.11.0+cu128`, `demucs 4.1.0`, `soundfile 0.14.0`, `numpy 2.5.5`.
  - `probeHardware` real sobre **NVIDIA GeForce RTX 5070** (`12,227 MiB`, driver `621.47`, CC `12.0`): `archList` incluye `sm_120`, `gpuTensorTestPassed = true` y `cpuTensorTestPassed = true`.
- **Resultados del PoC real `htdemucs_6s` (fixture sintético multitrack propio de `12.0 s` @ `44.1 kHz`, `529,200` frames)**:
  - **GPU RTX 5070 (descarga inicial pesos `htdemucs_6s` en `E:\OmniTube5_AI\models\torch_hub`)**: `20.18 s`, `peakVramMb = 734.78 MB` (`6 %` de VRAM).
  - **GPU RTX 5070 100 % offline (`HF_HUB_OFFLINE=1`, `TORCH_HUB_OFFLINE=1`)**: `7.12 s` (`RTF = 0.593`, incluyendo arranque frío Python/CUDA y escritura de 6 WAV 24-bit), `peakVramMb = 734.78 MB`, `recompositionErrorDb = -17.13 dB`, **`529,200 / 529,200` frames exactos (`0` frames de deriva)**.
  - **CPU (i5-14600K, 4 hilos) 100 % offline**: `5.32 s` (`RTF = 0.4431` en clip corto de 12 s sin sobrecoste de arranque CUDA), `peakVramMb = 0.0 MB`, `recompositionErrorDb = -17.96 dB`, **`529,200 / 529,200` frames exactos**.
  - **Nota honesta de calidad**: `htdemucs_6s` (`MIT`, Meta AI Research) aísla 6 pistas (`vocals`, `drums`, `bass`, `guitar`, `piano`, `other`), con `guitar` y `piano` etiquetados honestamente como **experimentales**; la evaluación auditiva humana sobre grabaciones musicales reales con guitarra física queda pendiente de prueba por el usuario. El candidato alternativo `RoFormer` (`python-audio-separator`) queda registrado en el catálogo opt-in para evaluación futura si la audición humana requiere mayor aislamiento de guitarra.
- **Integración nativa C++20**:
  - `StemSetManager` (`src/ai/StemSetManager.{h,cpp}`): validación estricta de SR, frames idénticos y muestras finitas, caché por contenido (`<aiRoot>/cache/stems/<cacheKey>/`) y asociación por canción sin alterar `SongLibrary` v2 ni archivos originales.
  - `StemPlayer` (`src/audio/StemPlayer.{h,cpp}`): reproducción nativa lock-free/zero-allocation de hasta 6 stems sincronizados en el bus **post-VST3** de `AudioEngine` (jamás pasan por AmpliTube VST3 ni contaminan el ring-buffer DI), sin normalizar stems individualmente, con presets honestos (`Quitar guitarra`, `Solo guitarra`, `Quitar voz`, `Solo batería`, `Restaurar`) y conmutación A/B sin doble audio en `OmniTabsComponent`.
  - **Política YouTube**: nunca se captura PCM ni se separa audio de YouTube; el botón `Separar Stems (IA)` opera exclusivamente sobre archivos de audio locales autorizados.




