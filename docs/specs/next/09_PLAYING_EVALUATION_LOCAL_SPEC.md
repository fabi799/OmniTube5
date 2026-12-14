# 09 — Evaluación de interpretación tipo Rocksmith, IA/DSP local

## Objetivo
Comparar las notas de la guitarra física con una tablatura de OmniTabs en tiempo real para practicar precisión de nota y ritmo, sin enviar audio fuera del PC. Primera versión monofónica (riffs, solos, escalas); acordes/polifonía y técnicas complejas solo tras validación independiente. No prometer puntuación profesional universal.

## 1. Señal, reloj y calibración
- Toma DI antes de AmpliTube y de mezcla/metrónomo, sin modificar señal monitorizada. Tap preasignado hacia ring buffer lock-free y worker DSP. No inferencia dentro de callback. Evitar feedback y leakage con auriculares; ruido/silencio deben producir abstención, no notas falsas. Entrada configurable y medidor. No grabar DI por defecto; análisis efímero, guardar métricas locales solo si opt-in.
- Genera eventos esperados desde score expandido: occurrenceId, beat/tick, noteId, cuerda/traste esperados, pitch MIDI, articulación, ventana de onset/duración y tempo. Manejar repeticiones, tuning/capo, transposición, velocidad, seek, loops y tempo variable. No inferir posición de cuerda/traste por pitch DI (varias posiciones equivalentes). Desacoplar cursor visual de scoring. En synth/local utilizar reloj canónico, para vídeo externo marcar precisión limitada.
- Calibrar latencia de captura+salida y latencia del detector mediante fixture/loopback seguro o procedimiento guiado; registrar backend, sample rate, buffer, incertidumbre. No confundir latencia reportada con física. Permitir recalibrar cuando cambie hardware. Offset configurable y tolerancias visibles, sin ajustar automáticamente para inflar puntuación. Reloj monotónico, timestamps de muestras, compensación de ventana DSP.

## 2. Motor monofónico MVP
Reutiliza OmniTune (YIN/MPM u otro detector validado) y añade detección de onset local (flujo espectral, energía, histéresis) y tracking de pitch. Ventanas adaptadas a frecuencia, solapamiento, umbral de confianza, notas débiles, armónicos/octavas, vibrato y ruido. Diferenciar ataque real de sustain/legato. Pitch cents respecto objetivo, nota esperada vs detectada, onset error ms, duración solo si fiable. Matching monotónico por ventana temporal con tolerancia configurable según tempo y latencia, evitar contabilizar una nota doble. Identificar fallos de detección vs notas ausentes; abstenerse en ambigüedad. No penalizar silencio fuera de nota ni sustain por frame.

## 3. UI y feedback
Modo práctica opt-in en OmniTabs: resaltado de acierto/error/temprano/tarde/indeterminado (color + símbolo), resumen por compás, notas incorrectas, distribución temporal, sugerencia de repetir fragmento. No mostrar exactitud ficticia; explica denominador y exclusiones. Desactivar feedback en vivo si distrae, revisión posterior. Métricas separadas: acierto pitch sobre notas evaluables, cobertura, precision/recall/F1 de eventos en fixtures, mediana de error temporal, confianza. No mezclar notas no evaluables como fallos; no considerar 100 % si cobertura baja. No subir rankings ni datos.

## 4. Extensión polifónica y articulaciones (experimental)
Comparar Basic Pitch ONNX/TFLite offline por ventanas para acordes o análisis posterior; no prometer tiempo real, medir retardo/contexto y coste. Considerar DSP multipitch/plantillas armónicas, modelos especializados de guitarra de licencia compatible; no entrenar un modelo pesado salvo justificación posterior. Bends: comparar trayectoria de cents cuando score la representa; vibrato, slides, hammer-ons/pull-offs, palm mute y armónicos requieren evidencia específica. Si detector no puede distinguir técnicas, limitar a pitch/onset y mostrar no evaluado. No marcar digitación correcta solo por pitch.

## 5. Validación científica
- Fixtures con ground truth sintético y DI propia autorizada: notas aisladas de distintas cuerdas/frecuencias, riffs, tempo variable, ruido, distorsión fuera de tap, bend/vibrato, silencio, notas faltantes/extra, ataques temprano/tarde conocidos, octavas, acordes no evaluables. Medir onset MAE/percentiles, pitch error cents, tasa falsa, precisión/recall/F1 por tolerancia declarada, coverage, latencia end-to-end. Ground truth humana para DI cuando sea necesaria, no usar resultados del mismo detector como verdad.
- Objetivos iniciales para fixture limpio monofónico: documentar umbrales realistas y establecer baseline, p.ej. precisión/recall >= 95 % y error mediano onset <= 30 ms tras calibración como aspiración, no garantizar para guitarra real; baja confianza o limitaciones se reportan. Probar carga con AmpliTube y stems simultáneos, sin XRuns observados, CPU antes de GPU. Desactivar evaluación si no hay sincronía fiable.
- Prueba offline, cancelación/stop/seek, recarga de partitura, cambios de dispositivo, rollback. Guardar solo métricas y fixtures propios, no grabaciones privadas en Git.

## Fuentes
- https://alphatab.net/docs/features/play-sync/midi-event-stream — eventos de audio realmente reproducidos en modos compatibles; verifica versión.
- https://alphatab.net/docs/reference/api/ — posición y beats.
- https://github.com/spotify/basic-pitch — modelo candidato para polifonía posterior.
- https://librosa.org/doc/main/generated/librosa.pyin.html y https://librosa.org/doc/main/onset.html — referencia DSP offline, no dependencia obligatoria de tiempo real.
- https://github.com/craffel/mir_eval — métricas de transcripción/onset, tolerancias documentadas.

## Entrega
Modo monofónico funcional y calibrado, feedback, métricas reproducibles y límites. Polifonía claramente experimental o pendiente; no bloquear entrega monofónica. Datos para fase 12.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
