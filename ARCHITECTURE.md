# Arquitectura — OmniTube 5

Documento técnico vivo de la arquitectura de OmniTube 5 (Windows 11 x64, C++20, JUCE 9.0.6, CMake, MSVC).

## 1. Estructura de carpetas

```text
OmniTube5/
├── CMakeLists.txt           # Configuración raíz CMake (LANGUAGES C CXX, C++20)
├── VERSION                  # Fuente única de verdad de la versión SemVer
├── cmake/
│   └── Dependencies.cmake   # Resolución fijada de JUCE 9.0.6 (FetchContent u offline)
├── src/
│   ├── main.cpp             # Punto de entrada JUCEApplication
│   ├── core/                # Lógica sin UI: versión, rutas Windows, matemáticas DSP, journal §32.1
│   ├── audio/               # Motor de audio desacoplado (WASAPI / ASIO opcional, seguridad, medidores)
│   ├── amplitube/           # Localización solo lectura de AmpliTube 5 (exe, VST3, carpeta presets)
│   └── ui/                  # Interfaz nativa JUCE 9 (tema oscuro grafito/ámbar/cobre)
├── tests/                   # Pruebas automatizadas deterministas (OmniTube5Tests / CTest)
├── scripts/                 # Scripts PowerShell reproducibles (setup, build, test, package)
├── assets/                  # Recursos visuales propios o autorizados
├── docs/                    # Documentación complementaria e índice del maestro
├── third_party/             # Código de terceros autorizado con avisos (actualmente vacío)
└── references/              # Consultas locales excluidas de Git (.gitignore)
```

Los directorios `build/` y `dist/` (`dist/development/`, `dist/stable/`) se crean únicamente al compilar o empaquetar y están excluidos de Git.

## 2. Módulos y responsabilidades

- **`omnitube_core` (`src/core/`, `src/audio/`, `src/amplitube/`)**: biblioteca estática desacoplada de la interfaz gráfica (`juce_gui_basics` no es necesario para las pruebas unitarias del núcleo).
  - `OmniTubeVersion.h`: constantes de versión generadas desde `VERSION` y estado de compilación ASIO.
  - `AudioMath.h`: utilidades puras en tiempo real (dBFS, RMS, pico, clipping, `cents = 1200 * log2(f / f0)`, validación de muestras finitas).
  - `AppPaths`: resolución oficial mediante `SHGetKnownFolderPath` (`FOLDERID_LocalAppData` para datos propios de OmniTube y `FOLDERID_Documents` para localización solo lectura de presets de AmpliTube, contemplando OneDrive y Unicode).
  - `AppSettings`: ajustes JSON versionados y atómicos en `%LOCALAPPDATA%\OmniTube5\config\settings.json` (carpeta personalizada de presets, `lastUsedSceneId`, opción de autorrestauración silenciada, guitarra por defecto `Squier Affinity Stratocaster HSS`).
  - `RecoveryJournal`: máquina de estados persistente (§32.1) para recuperación segura ante fallos de plugins VST3 y cierres abruptos.
  - `AmpliTubeLocator` & `PresetBackup`: detección solo lectura de AmpliTube 5 (exe, VST3, presets con detección de placeholders cloud-only) y copia de seguridad opcional local con manifiesto SHA-256 (`%LOCALAPPDATA%\OmniTube5\backups\`).
  - `SceneManager`: gestión de escenas propias en `%LOCALAPPDATA%\OmniTube5\scenes\` (metadatos JSON versionados + estado VST3 opaco verificado con SHA-256, categorías, favoritos, búsqueda/filtro, duplicado, exportación/importación `.omniscene.json` y detección de cambio de versión del plugin).
  - `Vst3PluginHost`: descubrimiento in-process y en subproceso aislado (`scanVst3InSubprocess`), instanciación VST3, configuración de buses mono->estéreo, `processBlock`, captura/restauración de estado opaco y soporte de doble de prueba determinista para CTest.
  - `StandaloneLauncher`: detección solo lectura del proceso `AmpliTube 5.exe` (`CreateToolhelp32Snapshot`, sin forzar cierres), lanzamiento limpio y apertura de carpetas en Explorer.
  - `OmniTuneEngine` & `TuningDefinitions` (`src/tuner/` + núcleo DSP MIT en `third_party/pitch-detector-tuner/`): detección YIN/MPM ejecutada **fuera** del callback de audio leyendo el ring-buffer DI lock-free de 65536 muestras de `AudioEngine`, con 18 afinaciones (§10.4 + 7/8 cuerdas y bajo 4/5 cuerdas), offsets por cuerda, mediana de 5 muestras, suavizado balístico, métrica de estabilidad y fase estroboscópica real vinculada al error en Hz.
  - `AudioEngine`: gestión de `juce::AudioDeviceManager`, propiedad del `Vst3PluginHost`, buffers RT preasignados, ring-buffer DI lock-free (65536 muestras), Mute de afinación, generador de tono de referencia seguro (techo ≤ −18,4 dBFS), mutaciones seguras mediante pausa controlada del callback con rampas de silencio (`withAudioCallbackPaused`), cero bloqueos ni asignaciones en el callback de audio, telemetría atómica lock-free y suspensión limpia para modo Standalone.
- **`OmniTube5` (`src/ui/`, `src/main.cpp`)**: aplicación de escritorio nativa JUCE 9 con ventana redimensionable para el editor nativo VST3 (`PluginEditorWindow`, destruida siempre antes de descargar el plugin o cerrar la app), controles de Rig, Modo Seguro interactivo (§32.1) y traspaso a Standalone.
- **`OmniTube5ScanWorker` (`src/amplitube/scan_worker_main.cpp`)**: ejecutable auxiliar de escaneo VST3 en proceso separado, empaquetado junto a `OmniTube5.exe`.
- **`OmniTube5Tests` (`tests/`)**: ejecutable de consola registrado en CTest que ejecuta pruebas deterministas sin requerir hardware físico ni AmpliTube licenciado.

## 3. Arquitectura de hilos y reglas del hilo de audio

```text
[Hilo de Audio (Real-Time)]
  Selección estricta de 1 canal físico de guitarra (computeActiveCallbackSlot -> aísla micrófonos)
  -> Captura DI limpio en RingBuffer lock-free (65536 muestras -> OmniTuneEngine fuera del hilo RT)
  -> Medición DI (lock-free) -> Ganancia DI suavizada -> Vst3PluginHost (AmpliTube 5 VST3 + HostPlayHead + MIDI lock-free)
  -> Ganancia salida + Mute de emergencia / Tuner Mute + Tono de referencia seguro
  -> Captura lock-free SPSC (AbstractFifo -> SessionRecorder hilo de disco WAV 24-bit/32-bit DI+Wet)
  -> Captura Wet limpio en wetRingBuffer lock-free (65536 muestras -> ToneLabAnalyzer DI vs Wet FFT)
  -> LooperEngine estéreo sincronizado al compás (post-VST3, con Undo y exportación WAV)
  -> Mezcla aditiva de MetronomeEngine (reloj de muestras + Speed Trainer) y BackingTrackPlayer (A-B loop, varispeed)
  -> Comprobación finita y techo [-1, +1] -> Salida estéreo
  * PROHIBIDO: disco, red, mutex bloqueantes, asignaciones dinámicas, llamadas UI.

[Hilo de Mensajes / UI]
  - Lectura periódica de snapshots atómicos (std::atomic) desde AudioEngine.
  - Control de dispositivos, apertura del editor VST3, persistencia y RecoveryJournal.

[Subproceso auxiliar (Fase 2 — OMNI-020)]
  - Escaneo de plugins VST3 en proceso separado para aislar caídas durante descubrimiento.
```

## 4. Alojamiento VST3 y recuperación segura (§32.1)

El alojamiento de plugins VST3 dentro del proceso principal implica que un fallo nativo dentro del plugin puede cerrar la aplicación completa; ni `try/catch` ni un escaneo aislado evitan esa limitación. Para garantizar recuperación determinista sin pérdida de datos:

1. **Separación de copias**: `candidate` (en evaluación), `last_known_good` (última escena validada) y `previous_validated` (copia anterior).
2. **Escritura atómica + SHA-256**: toda persistencia escribe en archivo temporal y reemplaza atómicamente, verificando hash SHA-256 del bloque opaco VST3.
3. **Marcador previo a la carga**: antes de instanciar o restaurar un candidato se persiste `pending_attempt.json` fuera del hilo de audio.
4. **Puerta de validación**: un candidato solo se promueve a `last_known_good` tras `prepareToPlay`, al menos un bloque procesado con muestras finitas y confirmación de estabilidad fuera del callback.
5. **Modo seguro al arrancar**: si al iniciar existe `pending_attempt.json`, falla la integridad SHA-256 o permanece el centinela de cierre abrupto (`session_active.lock`), la aplicación arranca en **Modo Seguro** sin cargar plugins y con salida silenciada, evitando bucles de reinicio y ofreciendo recuperar la copia validada anterior, continuar limpio o reintentar una vez.

## 5. Persistencia, actualizaciones seguras y protección de datos personales

- **Datos propios de OmniTube 5**: `%LOCALAPPDATA%\OmniTube5\` (`config/`, `scenes/`, `journal/`, `logs/`, `backups/`, `practice/`, `recordings/`, `updates/`), estrictamente fuera del directorio de instalación y fuera del repositorio Git.
- **Migraciones versionadas**: `AppSettings` v2 migra automáticamente configuraciones `schemaVersion = 1` preservando todos los campos previos y creando una copia de respaldo `settings.schema1.bak.json`.
- **Actualizador nativo (`src/updater/UpdateManager.h/.cpp`)**: verificación criptográfica **ECDSA P-256** + **SHA-256** por Windows CNG (`bcrypt.dll`), credenciales opcionales de solo lectura en Windows Credential Manager (`wincred.h`), protección de audio (`UpdateSafetyGuard`), instalación por usuario con respaldo automático `rollback/<versión>/` (`scripts/install.ps1` / `scripts/uninstall.ps1`) y CI/CD en `.github/workflows/ci.yml` + `release.yml` con SHAs fijados.
- **Presets originales de AmpliTube 5**: tratados en modo **solo lectura** por defecto. Ningún módulo escribe, renombra, mueve ni elimina archivos en `Documents\IK Multimedia\AmpliTube 5\Presets`.


## Módulo integrado OmniTabs (`src/omnitabs/`, `src/ui/OmniTabsComponent.*`, `assets/omnitabs/`, `ADR-0004`)

- **Núcleo nativo desacoplado (`omnitube_core`)**: `ScoreImporter` (validación estricta de extensiones/tamaño/ZIP/XXE y copia gestionada preservando originales en solo lectura), `SongLibrary` (`%LOCALAPPDATA%\OmniTube5\omnitabs\library.json` + `scores/` + `syncmaps/`), `SyncMap` (puntos de anclaje por compás, Undo/Redo y exportación `FlatSyncPoint`), `TransportCoordinator` (reloj único con `sessionGeneration`, bucle A-B y Speed Trainer), `TabSearchProviders` (YouTube Data API v3 con clave opcional en Credential Manager, MusicBrainz v2 y enlaces externos autorizados sin scraping) y `LocalAudioAligner` (onsets + DTW cancelable fuera del hilo RT).
- **Host WebView2 diferido (`OmniTube5` GUI exclusivamente)**: `JUCE_WEB_BROWSER=1` y `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` habilitados solo en `OmniTube5`, instanciando `WebView2` al abrir por primera vez la pestaña `OmniTabs` (`Ctrl+9`). Todos los activos de **alphaTab 1.9.0**, **Bravura** y **sonivox.sf2** se sirven offline vía `withResourceProvider` (`https://juce.backend/`).
- **Audio local y AmpliTube 5**: en modo `Audio Local (Post-VST3)`, OmniTabs controla `AudioEngine::BackingTrackPlayer` para reproducir la grabación sincronizada en el bus post-VST3 mientras la guitarra sigue procesándose en tiempo real a través de AmpliTube 5 VST3.
