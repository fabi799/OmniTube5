# 10 — Transcripción de audio a MIDI y tablatura mediante IA local

## Objetivo
Importar audio local de guitarra propio/autorizado, estimar notas y generar una tablatura editable. Separación fase 03 opcional como preprocesado de mezcla. No prometer reconstrucción exacta ni digitación real del intérprete. Todo el análisis es local y no necesita LLM.

## 1. Backend y comparación
Candidato inicial Basic Pitch (Spotify, audio→MIDI con pitch bends, dispone de formatos ONNX/TFLite/CoreML/TensorFlow según repo). Evaluar ONNX o CPU primero para modelo ligero; GPU si mejora de verdad y compatible con 00. Verifica licencia de pesos y runtime, versión, sample rate y preprocesado del modelo. Alternativa DSP monofónica de OmniTune para grabaciones DI limpias; investigar otros modelos especializados solo si evidencia justifica. No instalar múltiples runtimes enormes por defecto. Procesar guitarra aislada; si mezcla completa, ofrecer usar stem estimado y advertir contaminación. No descargar/capturar audio de YouTube.

## 2. Flujo de usuario
En OmniTabs: «Crear tablatura desde audio» → elegir archivo/DI local o stem existente → afinación, número de cuerdas, capo, tipo de guitarra, rango de trastes, monofónico/polifónico experimental, tempo manual/estimado, compás, modelo → ejecutar trabajo cancelable → vista de revisión. Permitir escuchar original y notas sintetizadas por separado, editar notas, tiempos, duración, tempo, cuerda/traste y correcciones. Mostrar incertidumbre y marcas de revisión, no convertir automáticamente todo en tablatura definitiva. Guardar nuevo arreglo con procedencia y versión; original intacto. Export MIDI y MusicXML/GP únicamente si escritura soportada y probada; si no, export formato intermedio documentado. No confundir MIDI con tablatura.

## 3. Pipeline técnico
- Decodificar y convertir a rate/canales del modelo con resampler validado; preservar offsets, sample count y mapping al original. Preprocesamiento moderado (sin eliminar ataques). Inferencia por chunks con overlap según modelo; evitar duplicados en bordes, guardar confidence y timestamps, pitch bend si fiable. Resultados versionados con modelo/opciones/hash y JSON schema. No cuantizar antes de guardar raw events.
- `NoteEvent` orientativo: id, onsetSec, offsetSec, midiPitch, velocity/confidence según disponibilidad, bendCurve opcional, source. Detectar silencio y notas imposibles, no inventar velocity si no hay. Postproceso configurable de duración mínima, falsos octavas, threshold, legato; conservar eventos crudos y edición no destructiva.
- Beat/downbeat/tempo: estimar mediante DSP (librosa beat/onset u otro) o manual. Tempo variable, pickups y métricas complejas: permitir anclas, cuantización seleccionable (negras/corcheas/semicorcheas/tresillos), preservar microtiming raw y visualizar desviación. No afirmar detectar compás de forma fiable por BPM solo. Generar mapa sincronizado al archivo y reutilizar editor existente, no reemplazar mapas de canciones ajenas.
- Inferencia de digitación: para pitch p, candidatos por cada cuerda con `fret=p-openPitch` dentro de rango considerando capo una sola vez. Resolver secuencia mediante DP/Viterbi o búsqueda acotada con costes de desplazamiento de mano, saltos de cuerda, posiciones preferidas, cuerdas al aire, extensión, acordes simultáneos y restricciones de una nota por cuerda; no inventar cuerda/traste si ambiguo. Permitir seleccionar alternativas, bloquear decisiones y corregir manualmente. Acordes imposibles o notas fuera de rango marcados sin modificar pitch. Bends y técnicas solo si evidencias; no inferir palm mute, picking o digitación original.
- Render con alphaTab y flujo de score propio; importar/exportar roundtrip de fixture verificando notas, timing, afinación y metadata. Mantener separada partitura generada de origen de terceros; no subir audio/resultado sin permiso.

## 4. Pruebas y calidad
Fixtures de notas/intervalos/acordes, guitarra estándar/drop D, capo, 7 cuerdas solo si soportadas, pitch fuera de rango, bend, ruido, silencio, mezcla y sample rates variados. Usar ground truth MIDI+DI propio cuando disponible; medir onset precision/recall/F1 con tolerancias declaradas, pitch accuracy, note duration y cobertura. Separar métricas mono vs poly, score vs stem. Medir porcentaje de notas con digitación válida, restricciones de cuerda, cost/tiempo, casos no resueltos; no evaluar exactitud de digitación sin anotaciones reales. Probar edición, export/reimport y sync inicio/medio/final. Medir tiempo/VRAM/RAM y offline, cancelación, fallo de modelo, disco lleno. Comparar CPU vs GPU si útil. Si transcripción insuficiente, ofrecer revisión y marcar experimental, no prometer «cualquier canción». 

## Fuentes
- https://github.com/spotify/basic-pitch — inferencia, modelos y licencias.
- https://github.com/microsoft/onnxruntime y https://onnxruntime.ai/docs/ — backend local.
- https://github.com/CoderLine/alphaTab — importación/exportación real según versión.
- https://github.com/librosa/librosa y https://github.com/groupmm/synctoolbox — beats/alineación local.
- https://github.com/craffel/mir_eval — métricas de transcripción.
- https://www.w3.org/2021/06/musicxml40/ — formato MusicXML.

## Entrega
Asistente integrado, transcripción local verificable, edición y exportación real, informe de calidad y limitaciones, preservación de audio y sincronía. Reutilizar worker de fase 03 sin duplicarlo.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
