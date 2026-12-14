# 03 — Separación de instrumentos mediante IA local

## Objetivo
Añadir en OmniTabs una acción «Separar instrumentos» para audio local autorizado y «Tocar sin guitarra». Procesar previamente una canción para generar acompañamiento con stems, sin suscripción, sin enviar audio a ningún servidor y sin bloquear guitarra/AmpliTube. Usar 5070 cuando sea compatible; CPU como alternativa. No prometer separación perfecta ni lead/rítmica individual.

## 1. Investigación y PoC
- Candidato inicial: Demucs `htdemucs_6s` (voz, batería, bajo, guitarra, piano, otros); repositorio original archivado, verificar mantenimiento/fork y licencia de pesos. Su guitarra/piano son experimentales. El modelo de cuatro stems no aísla guitarra: nunca ofrecer «sin guitarra» restando `other` entero.
- Comparar `python-audio-separator` y modelos UVR/MDX/Roformer que indiquen explícitamente guitarra. Verificar licencia individual, fuentes auténticas, tamaños, formato seguro y compatibilidad real. No descargar todos los modelos. Elegir uno inicial que funcione, candidato alternativo únicamente si calidad justifica. No usar checkpoints arbitrarios ni descargar herramientas ejecutables desconocidas. Si un modelo solo extrae guitarra, resto puede calcularse como mezcla menos estimación si está alineada, indicando artefactos.
- PoC con audio propio multitrack (guitarra limpia/distorsionada, bajo, batería, voces si autorizadas), mezcla y stems de referencia. Comparar residual de guitarra y daño a otros instrumentos; elegir por escucha y métricas medibles, no ranking externo. Registrar tiempo, peak VRAM/RAM, RTF (segundos de proceso/duración), versión, opciones y errores. Probar CPU y GPU si disponibles, en entorno fijado según 00.

## 2. Flujo de usuario y datos
- Botón en canción con fuente local válida; modal compacto con modelo, stems reales soportados, calidad/rápido, dispositivo Auto/GPU/CPU, tamaño de descarga y disco requerido. Descarga inicial solo con consentimiento. Cola de trabajos con progreso, cancelar, reanudar/reintentar si soportado, no «reanudar» inferencia no checkpointable. Estado al cerrar/reabrir y limpieza de temporales.
- Guardar `StemSet` con songId, mediaHash, modelId/revision, options, sampleRate, frames, canales, offsets, gain/reconstructionPolicy, estado y rutas. Salidas WAV/FLAC local, originales intactos. Validar duración, canales, NaN/Inf, alineación y tamaño; compensar resampling/latencia de inferencia y documentar. No normalizar cada stem independientemente por defecto: rompe relación de mezcla. Master headroom y clipping, exportación opcional con selección y normalización de mezcla coherente.
- Cache por contenido/modelo/opciones; reutilizar resultados, permitir regenerar, comparar A/B original vs recomposición, limpiar caché con confirmación. Cambiar archivo invalida asociación temporal. Exportar solo si el usuario tiene derechos.

## 3. Reproducción integrada
- Selección de modo Original / MIDI / Stems. Reutilizar mezclador individual de 01. Cada stem sincronizado por un transporte común, resampling coherente a interfaz; seek, pause, loops, velocidad y cambio de pista sin reiniciar mapa. Preferir decodificación anticipada/streaming acotado y mezcla nativa. No enviar stems a AmpliTube; solo guitarra DI pasa por plugin.
- Acciones «Quitar guitarra», «Solo guitarra», «Quitar voz», «Solo batería», «Restaurar mezcla» solo cuando existen stems. Etiquetar «estimado por IA», mostrar contaminación/artefactos posibles. Si el usuario quiere silenciar lead/rítmica, explicar que modelo guitarra genérica no separa partes individuales; usar tablatura sintetizada como alternativa.
- YouTube embebido: no capturar PCM ni descargar ni separar su audio; pedir archivo local legítimo de la misma versión y validar mapa antes de reutilizarlo. No confundir video con stems.

## 4. Rendimiento y seguridad
Usar servicio compartido 00, proceso separado, una inferencia pesada, límites de hilos y GPU; pausar trabajos durante grabación si interfieren. OOM: cancelar limpio o ofrecer segmentación/CPU con pruebas. No hacer streaming de inferencia en callback. Probar con AmpliTube activo, registrar impacto y si debe posponerse. Verifica salida sin Internet después de instalar pesos.

## 5. Pruebas
- Fixture de mezcla con stems conocidos: SDR/SI-SDR por stem cuando hay ground truth y métrica válida, fuga de guitarra residual y energía de bajo/batería tras mute. Informar si métrica no procede, escucha humana requerida. Medir diferencia temporal (cross-correlation y frames) y recomposición; exactitud de longitud de stems, evitar desplazamiento entre ellos.
- Canción local de 30 s y 3–5 min autorizada, sample rates distintos, mono/estéreo, silencio, archivo corrupto, disco lleno, cancelar a mitad, GPU ausente/OOM, reinicio, modelo faltante. Verificar sincronía al inicio/mitad/final, seek/loop, 50–150 % si el DSP lo admite. Guardar resultados privados fuera de Git.
- Criterio: al menos un modelo real aislando guitarra, stems válidos reproducidos individualmente, local offline verificado, original preservado, no regresión de audio. Calidad insuficiente: etiquetar experimental, ofrecer original y no marcar separación profesional como verificada.

## Fuentes
- https://github.com/facebookresearch/demucs — README y modelo 6 fuentes.
- https://github.com/nomadkaraoke/python-audio-separator — wrapper/modelos; comprobar repo actual y manifest.
- https://github.com/Anjok07/ultimatevocalremovergui — referencia GUI y modelos.
- https://github.com/adefossez/demucs — investigar estado del fork anunciado por autor.
- https://github.com/sigsep/bsseval y https://github.com/aliutkus/speechmetrics — candidatos de métricas; comprobar mantenimiento y licencia; no dependencia obligatoria.
- https://github.com/Signalsmith-Audio/signalsmith-stretch — time stretch si no existe uno compatible.

## Entrega
Separación funcional integrada en OmniTabs, gestor de modelos compartido, controles de stems, informe calidad/recursos con evidencia y limitaciones, instrucciones offline y fallback.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
