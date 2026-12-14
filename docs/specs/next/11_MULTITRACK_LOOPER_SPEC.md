# 11 — Looper multipista y grabación sincronizada

## Objetivo
Convertir o ampliar el looper existente como herramienta de capas de guitarra, integrada en práctica/Rig y OmniTabs. Sin necesidad de IA ni plugins extra. No construir otra DAW ni reemplazar grabador actual. Prioridad: audio real, timing estable, no clipping y undo no destructivo.

## 1. Arquitectura y UX
- Inventariar grabador DI/wet y transporte. Bus looper independiente, reutiliza motor, reloj en muestras y metrónomo. Guitarra DI→AmpliTube→bus monitor; ruta de grabación seleccionable DI o wet claramente indicada, playback de capas wet no pasa otra vez por plugin; DI reamp solo acción explícita. No grabar YouTube ni otro audio remoto. Selección de origen local autorizada y permisos claros.
- Panel compacto: Rec, Play, Overdub, Stop, Undo/Redo, Clear (confirmación si pierde toma), cuantización Off/Beat/Bar, compás, BPM, longitud compases, count-in, medidores, lista de capas con mute/solo/volumen/pan si estéreo. Atajos/MIDI compatibles sin conflicto, estado de grabación persistente visible. Modo libre primer loop define longitud, modo tempo fija frames antes de iniciar. Bloqueo de cambio de tempo mientras graba salvo tratamiento explícito. Loop A/B de OmniTabs se vincula solo con autorización; no sobrescribe transporte global.

## 2. Reloj y audio realtime
- Máquina de estados Idle/Armed/Recording/Playing/Overdub/Stopping/Error; transiciones deterministas por eventos en reloj de audio. Cuantizar inicio/final al sample/beat según política, considerar latency compensation calibrada; diferenciar latencia de entrada vs salida. Acumular fracciones de samples sin deriva, calcular duración por mapa tempo, compás y sample rate. Manejar count-in, cambios de dispositivo, stop/pause y loop de transporte. Nunca depender de timer de UI.
- Preasignar buffers o streaming con writer fuera de callback y colas lock-free. Límite de duración/pistas según RAM medida; mostrar presupuesto y disco; no asignar buffers grandes en callback. Overdub no destructivo, capas por separado, undo/redo con manifest y versiones, crossfade corto ajustable o rampas de borde para clics sin alterar duración; manejar transitorios. Mezclador con headroom, medidores reales, evitar feedback y saturación. No recursión de mezcla grabada sobre sí misma.
- Persistencia de proyecto: tempo, signature, frames, offset, rate, source DI/wet, escena referenciada, capas, mezcla, version, estado, rutas relativas. Escrituras atómicas y autosave fuera de audio; recuperación de toma parcial como borrador sin presentar completa. Export WAV por capa y mix con ganancia clara. Cambio de sample rate/resampling no altera duración o lo advierte. Nunca borrar original por limpiar caché.

## 3. Pruebas
Fixtures con impulsos y tonos propios: cuantización beat/bar, 1000 loops o simulación equivalente, drift de frames, overdub alineado, undo/redo, mute/solo, crossfade, mono/stereo, tempo 60/120/180, firmas distintas, 44.1/48 kHz y buffers. Verificar no doble procesamiento y no grabación de backing no autorizado. Test límite memoria/disco, cancelación, desconexión, crash recovery y cierre. Probar 4/8 capas con carga de AmpliTube, medir callback, CPU/RAM y XRuns. Objetivo nativo: duración exacta en frames para loop fijo, sin deriva acumulada, margen de latencia calibrada para overdub. Prueba física con guitarra pendiente si no hay acceso.

## Fuentes
- https://docs.juce.com/master/ — AudioBuffer, AudioTransportSource, AudioFormatWriter y FIFO; verificar framework real.
- https://github.com/Signalsmith-Audio/signalsmith-stretch — candidato opcional si se admite cambio de tempo preservando tono; comprobar licencia y latencia.
- https://github.com/juce-framework/JUCE — ejemplos de audio.

## Entrega
Looper funcional con capas, sincronía y exportación, persistencia/recovery, pruebas de tiempo real. Mantener modo básico si stretch/cambio de tempo experimental no es estable.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
