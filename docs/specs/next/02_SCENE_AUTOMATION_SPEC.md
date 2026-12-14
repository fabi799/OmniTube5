# 02 — Automatización de escenas de AmpliTube por canción y compás

## Objetivo
Desde OmniTabs, permitir que el usuario programe cambios de sonido (limpio, distorsión, solo) vinculados a una posición de la canción, sin cortar el acompañamiento ni alterar el sonido de otros buses. No crear un segundo host. La automatización será opt-in por canción y desactivable de inmediato.

## 1. Modelo de datos y edición
- `SceneCue` orientativo: ID, songId, scoreRevisionId, media/syncMapId, occurrenceId de compás expandido, tick/beat, sceneId existente, tipo (manual reminder, parameter/MIDI, snapshot), pre-roll configurable, enabled. No usar solo número de compás: repeticiones, anacrusas, saltos y endings generan ocurrencias distintas. Guardar timestamps derivados, no como única verdad.
- Editor compacto en tablatura/línea temporal, lista ordenada con buscar escena, añadir marcador en beat actual, mover, duplicar, eliminar, probar, revertir. No alterar partitura original. Mostrar siguiente escena y estado de preparación, advertir si revisión o mapa difieren. Persistir con migración y deshacer básico.
- Al abrir la canción se muestra escena asociada, no se carga automáticamente sin preferencia explícita. Al saltar, política configurable de restaurar última escena válida anterior o mantener manual; por defecto no disparar todos los cues saltados. Loop, seek hacia atrás y cambios de velocidad deben rearmar eventos correctamente. El usuario puede bloquear escena o hacer override hasta próximo cue / hasta reactivar; indicar estado.

## 2. Motor temporal
Reutiliza el reloj canónico de OmniTabs para synth/local/vídeo y el mapa temporal ya validado. No usar exclusivamente un timer de UI o segundos de pared. Para audio nativo, posición en muestras y conversión tempo/ticks; para WebView usa eventos/posición soportados, reloj monotónico y compensación medida. Vídeo externo tiene precisión limitada: no prometer sample-accurate. Prepara cola de eventos fuera del callback con generación de transporte para invalidar cues tras seek/pause/stop. Disparar una vez por ocurrencia, no repetidamente por frame. Precarga anticipada y política visible si no llega a tiempo: mantener escena anterior/aviso manual, nunca bloquear transporte.

## 3. Seguridad de VST3 y transiciones
- Identifica mecanismos reales del plugin: parámetros publicados, MIDI PC/CC si documentados, estado opaco `getStateInformation`/`setStateInformation` conforme a contrato host/plugin. No inventes IDs, no editar presets propietarios, no copiar audio ni modificar licencia. Prueba primero con plugin de test propio.
- Cambios ligeros por parámetros mediante mecanismo soportado y rampas; snapshots pesados fuera de callback, sincronización conforme al host (suspensión controlada/cola) y medición de dropouts. No usar locks o llamadas de restauración pesadas en processBlock. No cargar una segunda instancia de AmpliTube por defecto; un crossfade con instancias requiere pruebas, licencia, consumo y decisión explícita. Rampas de ganancia o mute breve seguro si necesario; no vender seamless si no lo es.
- Conservar último estado validado y journal de intento. Plugin ausente, estado corrupto, timeout o crash: mantener/restaurar escena válida cuando posible, iniciar seguro sin plugin tras fallo repetido, no reintentar en bucle. Botón desactivar automatización/mute; cambios de escena no elevan ganancias sin control. No confundir éxito de comando con escena auditivamente correcta.

## 4. Validación
Fixture propio con cambios de tempo, repetición, salto, intro, cues simultáneos, pause/seek/loop, 50/100/150 % de velocidad en modos admitidos. Registrar tiempo objetivo y aplicado (p50/p95/máximo), eventos omitidos/duplicados, jitter y diferencia por backend. Objetivo inicial para cambios ligeros nativos: dentro de un bloque de audio más incertidumbre de reloj medida; no aplicar a carga pesada. Verificar no cortes, clipping ni cambio de volumen de backing/guitarra no previsto. 100 cambios con plugin fixture, luego AmpliTube autorizado y prueba manual auditiva a volumen seguro. Si no se alcanza precisión, limitar modo a aviso manual y registrar.

## Fuentes
- https://alphatab.net/docs/reference/api/ y https://alphatab.net/docs/features/play-sync/midi-event-stream — eventos de posición y MIDI; comprobar disponibilidad según modo.
- https://docs.juce.com/master/classjuce_1_1AudioProcessor.html — estado, procesamiento, parámetros.
- https://steinbergmedia.github.io/vst3_dev_portal/ — contratos VST3.
- https://www.ikmultimedia.com/products/amplitube5/ — documentación oficial del plugin; comprobar manual y MIDI de la versión instalada.

## Entrega
Editor de cues, motor seguro, persistencia, pruebas reproducibles y descripción de límites por modo. Mantener el modo manual anterior funcional.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
