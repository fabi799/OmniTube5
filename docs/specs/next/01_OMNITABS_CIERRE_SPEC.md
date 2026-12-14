# 01 — Cierre de OmniTabs: sonido, mezclador, biblioteca y sincronía

## Objetivo
Completar y verificar lo solicitado en OMNITABS_REFINEMENT_SPEC.md. El usuario ha comprobado que la sincronización funciona; el sonido sintetizado era pobre, no podía silenciar pistas libremente y faltaba importar colecciones. No presupongas que las correcciones ya están terminadas. Esta fase es una puerta de entrada a las avanzadas.

## 1. Inventario y diagnóstico
- Identifica si el audio deficiente sale del sintetizador alphaTab, SoundFont, instrumento asignado, conversión, clipping, frecuencia de muestreo o de la guitarra física. Graba fixtures sintéticos propios de guitarra limpia, distorsionada, bajo y batería con el mismo score/velocidad/nivel. Inspecciona programas GM, canal de percusión, velocidad MIDI, pitch bend, efectos y latencia. No cambies la cadena AmpliTube para arreglar la síntesis.
- Compara banco actual con GeneralUser GS, FluidR3 GM y bancos de guitarra/batería permitidos, usando el mismo material. Comprueba licencia, tamaño, versión y mapeo. Selector de SF2/SF3 solo si soportados por la versión real. Precarga asíncrona, fallback offline conocido, restauración si falla. No distribuir muestras sin permiso. Documenta escucha humana separada de mediciones; evita prometer sonido idéntico a grabación real.

## 2. Mezclador real
- Pistas por ID estable: Mute, Solo múltiple, volumen, reset, selección de notación independiente de audio. Define Mute prioritario sobre Solo o política coherente documentada. API alphaTab `changeTrackMute`, `changeTrackSolo`, `changeTrackVolume` verificando versión y firmas. Los controles actúan sobre sintetizador real, no solo el DOM. Mantén posiciones, loop, velocidad y mapeo al cambiar de pista. Persiste por revisión de score; remapea con advertencia si cambia la revisión.
- Modo synth: pistas separadas. Modo stems locales: buses reales. Modo original estéreo/video: solo volumen general, no controles falsos de instrumentos. No silenciar guitarra DI ni AmpliTube. Evitar doble audio al conmutar modos. Botón «Tocar esta pista» silencia únicamente pista seleccionada en modos compatibles, ofrece restaurar mezcla. Metrónomo independiente.

## 3. Biblioteca e importación
Archivos GP soportados y MusicXML/MIDI según parser real; selección múltiple, carpetas recursivas, ZIP con límites de tamaño, número de ficheros, path traversal y symlinks. No eliminar originales. Indexado incremental, deduplicación hash + identidad musical (no fusionar arreglos distintos), Unicode, búsqueda artista/título/afinación/instrumento, etiquetas, favoritos. Importar CSV/TXT/M3U y listas autorizadas de YouTube como metadatos con resolución por proveedor permitida, cola cancelable, reintentos limitados, preview de coincidencias y pendientes; no scraping masivo ni descargar vídeo. Asociar vídeo y revisión de score sin sustituir mapa existente por uno no validado. Exportar manifest local y copia de biblioteca con permisos. Catalogar por páginas; no cargar miles de scores renderizados en RAM.

## 4. Pruebas de salida
- Score propio con cuatro pistas distintas: mide energía de buses mute/solo/volumen, verifica solo múltiple y restauración en seek/loop/tempo. Comprueba monitor de guitarra y salida original intactos.
- Antes/después con misma canción y mapa: medir error de cursor en puntos inicio/medio/final, pause/resume, seek, loop y cambios de velocidad. No alterar sincronía sin evidencia; diferencia modo local y video.
- Importar fixtures de 10/100/1000/10000 metadatos; registra tiempos, RAM, búsqueda, cancelación, repetición, restauración y archivo inválido. ZIP malicioso sintético rechazado sin escribir fuera.
- Probar visualmente 1080p/QHD, escala 100/125/150 %, navegación de teclado y ausencia de clips. Comparar recursos y no falsear audición.

## Fuentes
- https://alphatab.net/docs/reference/api/ y https://docs.alphatab.net/docs/features/play-sync/ — mixer y reproducción.
- https://github.com/CoderLine/alphaTab — referencia principal.
- https://github.com/mrbumpy409/GeneralUser-GS y https://musescore.org/en/handbook/3/soundfonts-and-sfz-files — candidatos de bancos, licencia a comprobar.
- https://github.com/tablatures/tablatures y https://github.com/pnlong/PDMX — biblioteca y catálogo abierto con filtrado de derechos.
- https://developers.google.com/youtube/v3 y https://developers.google.com/youtube/iframe_api_reference — búsqueda y reproductor autorizado.

## Entrega
Mezclador real, biblioteca masiva, banco elegido y comparación; informe de regresión de sincronía. Si falta un proveedor autorizado, importar local debe seguir funcionando y el límite debe quedar visible. No bloquear fase 02 por un catálogo remoto.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
