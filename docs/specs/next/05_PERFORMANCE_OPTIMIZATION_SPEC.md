# 05 — Optimización de CPU, RAM, VRAM, latencia y recursos

## Objetivo
Reducir consumo sin sacrificar fidelidad, sincronización o calidad del audio. Medir antes/después en la misma máquina y versión de drivers. No buscar cifras arbitrarias a costa de desactivar funciones. Prioridad: tiempo real sin cortes, luego recursos y fluidez.

## 1. Protocolo de benchmark reproducible
Define comandos existentes y un harness automatizado `scripts/` (nombres adaptables), salida JSON/CSV con timestamp, commit, configuración, hardware, sample rate, buffer, plugin/escena, modo de reproducción, DPI, temperatura/energía si relevante. Build Release x64, calentamiento, al menos 3 repeticiones por escenario y ventana estable (por ejemplo 60–120 s); separar cold/warm startup. Registra mediana, p95, máximos y dispersión, no solo captura puntual. CPU porcentaje normalizado respecto a capacidad total y/o por núcleo, working set/private bytes/commit diferenciados, GPU engine y memoria dedicada/compartida, árbol de procesos WebView/worker sin doble contabilización. Identifica datos no disponibles en vez de estimarlos.

Escenarios: inicio frío/caliente, idle rig sin plugin, con AmpliTube autorizado, monitor guitarra activa, OmniTabs render score pequeño/grande, playback MIDI/local/stems y vídeo, minimizada (audio activo e inactivo), cambio de módulos repetido, importación 1k/10k entradas sintéticas, separación/transcripción GPU y CPU cuando existan, grabación y cierre. Prueba carga pesada junto a audio solo a niveles seguros. Mide latencia de transporte y cursor separada de latencia física.

## 2. Instrumentación de audio
Mide callback duration con reloj de alta resolución y contador lock-free preasignado; volcado diferido. Presupuesto por bloque = frames/sampleRate (128 a 48 kHz ≈ 2.67 ms). Registrar p50/p95/p99/máximo y overruns; distinguir exceder presupuesto de XRuns observados realmente por driver. No logging en callback. Capturar latencia reportada por driver y plugin y, cuando hardware lo permita, round-trip mediante loopback a niveles seguros; no confundir buffer con latencia medida. Comparar 64/128/256/512 y tasas soportadas sin cambiar configuración real del usuario sin permiso. Cero cortes en prueba controlada como objetivo, no garantía general.

## 3. Optimización dirigida por evidencia
- Perfilado con Windows Performance Recorder/Analyzer, Visual Studio profiler, PerfMon, Process Explorer, GPUView/nvidia-smi si útiles. No instalar herramientas globales/administrador sin permiso. Evitar mediciones de depuración como baseline Release.
- Elimina timers y repaint redundantes, limita medidores 20–60 Hz según fluidez, no dibujar módulos ocultos, cachear geometría/forma de onda, virtualizar listas y batches, evitar WebView duplicados, liberar handlers. Minimizada reduce UI sin parar audio, biblioteca debe responder durante indexación.
- Decodificar/analizar en worker, ring buffers preasignados, mensajes de estado pequeños, prefetch de loops, no locks o asignaciones evitables en callback. No reducir precisión del afinador o muestreo para mejorar CPU sin prueba y decisión. Mide calidad y sync tras cada cambio.
- Modelos: carga perezosa, no dejar Python/GPU residentes sin uso, chunks ajustados a VRAM, CPU threads limitados, una tarea pesada, pausa si amenaza audio, no descargar modelos extra. Perf de IA incluye RTF y calidad; no cambiar precisión FP16/quantización sin prueba de equivalencia.
- Memoria: sesiones repetidas, score/escena cambios, cierre de procesos, heap snapshots y pendiente de crecimiento tras warmup. No declarar leak por working set que crece y se estabiliza; investigar memoria privada no recuperada y handles. No forzar GC continuamente ni usar trucos de trim como mejora falsa.

## 4. Objetivos y decisión
Objetivos orientativos (no condiciones absolutas): idle sin plugin cerca de <1 % CPU total; minimizar actividad cuando no hay audio; arranque sin plugins cercano a <2 s si viable; RAM/VRAM propias bajas y sin crecimiento sostenido. Compara con baseline real, incluyendo coste de WebView y modelos. No imponer 150 MB si arquitectura medida no lo permite. Define presupuestos tras baseline y registra justificación de regresiones. Un cambio se conserva solo si mejora medible o aporta estabilidad sin regresión relevante; revertir cambios problemáticos sin afectar usuario.

## 5. Entrega
`docs/performance/` con harness, escenarios, JSON/CSV sanitizados, tablas antes/después, commits y perfil de cuellos, limitaciones y recomendaciones concretas. Pruebas de regresión completas en módulos tocados. No publicar números inventados ni datos de usuario. Mantén test corto de rendimiento para CI y test largo local separado.

## Fuentes
- https://learn.microsoft.com/en-us/windows-hardware/test/wpt/ — WPR/WPA.
- https://learn.microsoft.com/en-us/sysinternals/downloads/process-explorer — procesos y memoria.
- https://learn.microsoft.com/en-us/windows/win32/perfctrs/performance-counters-portal — contadores Windows.
- https://docs.nvidia.com/deploy/nvidia-smi/ — GPU y limitaciones de medición.
- https://docs.juce.com/master/classjuce_1_1AudioProcessor.html — audio.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
