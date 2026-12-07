# OmniTube 5 — OmniTabs: refinamiento de sonido, mezclador y biblioteca

## 1. Objetivo y alcance

Trabaja sobre la aplicación existente OmniTube 5 y su pestaña OmniTabs. El usuario confirma que la reproducción y sincronización funcionan, pero percibe un sonido de guitarra sintetizada de baja calidad, no puede silenciar libremente las pistas y necesita importar colecciones enteras de canciones sin buscarlas una por una.

No crees una aplicación ni repositorio independiente. No rehagas el reproductor, el motor de audio, la sincronización ni la interfaz general si ya funcionan. Este documento complementa OMNITABS_SPEC.md; no lo sustituye. Lee AGENTS.md, HANDOFF.md, ROADMAP.md y las secciones pertinentes de las especificaciones previas. Inspecciona código, versiones y estado de Git antes de decidir. Las tecnologías propuestas aquí son candidatas, no una descripción verificada del código actual.

Prioridades: P0 conservar la sincronización y el audio de guitarra real; P1 mejorar la síntesis y añadir mezclador funcional; P2 importar e indexar bibliotecas; P3 mejoras avanzadas opcionales. Ejecuta las tareas, no te limites a proponerlas. Si un proveedor externo no está disponible, continúa con el núcleo local.

## 2. Diagnóstico de audio antes de cambiar nada

- Identifica si el sonido deficiente corresponde al sintetizador de tablaturas, al audio original, al monitor de guitarra DI/procesada o a una mezcla de ellos. Prueba las tres rutas por separado.
- Identifica la versión efectiva de alphaTab, el modo de reproducción, sintetizador, banco SF2/SF3, programas MIDI, canales, instrumentos de percusión, sample rate, resampling, ganancia, clipping y dispositivo de salida.
- Comprueba que el banco se descarga o lee correctamente, que la carga termina antes de reproducir y que no existe fallback silencioso a un oscilador o instrumento equivocado. Registra errores y tiempos de carga.
- Comprueba mapeo General MIDI, especialmente guitarras limpias, acústicas, overdrive y distorsionadas, bajo y batería. Respeta programa y canal de percusión del archivo; no conviertas una tablatura multicanal a una sola pista.
- Conserva bend, vibrato, slide, palm mute, notas muertas, hammer-on/pull-off y articulaciones en la medida en que la versión y los instrumentos los soporten. Identifica limitaciones reales en vez de prometer fidelidad perfecta.
- Guarda una línea base reproducible: archivos propios o de licencia comprobada, misma secuencia, volumen, velocidad, sample rate y dispositivo. Si es posible, renderiza o captura muestras WAV locales del sintetizador antes y después, sin grabar contenido privado ni publicar material sin permiso.
- Si el problema es la guitarra física, corrige su ruta DI/AmpliTube por separado. No apliques procesamiento de tablaturas al canal de guitarra real ni modifiques presets originales.

## 3. Mejorar la síntesis musical

### 3.1 Bancos de sonidos

Si se utiliza alphaTab, estudia la API de la versión instalada para cargar SoundFonts SF2/SF3. Prueba primero el banco actual frente a FluidR3 GM y MS Basic; evalúa GeneralUser GS y bancos especializados en guitarra, bajo y batería de procedencia y licencia verificables. No presupongas que un banco más grande suena mejor o que todas las funciones del estándar SF2 son compatibles con el sintetizador.

Fuentes iniciales:
- https://github.com/CoderLine/alphaTab
- https://www.alphatab.net/docs/tutorial-web/player/
- https://www.alphatab.net/docs/reference/api/
- https://alphatab.net/docs/features/play-sync/custom-soundfonts
- https://www.alphatab.net/docs/guides/multiple-soundfonts/
- https://musescore.org/en/handbook/3/soundfonts-and-sfz-files
- https://handbook.musescore.org/en/sound-and-playback/soundfonts
- https://github.com/mrbumpy409/GeneralUser-GS
- https://schristiancollins.com/generaluser.php
- https://github.com/Meowchestra/SoundFonts/blob/main/LICENSE (referencia de procedencia/licencia, no sustituye la licencia del archivo exacto descargado)
- https://github.com/FluidSynth/fluidsynth (alternativa de síntesis, no añadir dependencia si alphaTab basta)

Tienes permiso para investigar en Google, GitHub y documentación oficial y descargar código de referencia y bancos autorizados cuando sean necesarios. Verifica archivo exacto, tamaño, origen, licencia de las muestras y condiciones de redistribución; conserva avisos y hashes/versiones. GeneralUser GS requiere revisar sus condiciones y procedencia de muestras antes de redistribuir. Usa exclusivamente muestras que se puedan utilizar de forma legítima. No descargues colecciones masivas sin revisar tamaño y permisos. Los bancos opcionales se instalan de forma explícita desde ajustes o mediante importación local; no exijas descargar gigabytes para iniciar la aplicación.

### 3.2 Implementación y calidad

- Añade selector global de banco de sonidos, opción de importar SF2/SF3 local, muestra nombre, tamaño, procedencia, licencia y estado de carga.
- Ofrece modo ligero y modo de calidad si se comprueba que existe diferencia útil; permite volver al banco anterior.
- Evalúa carga de bancos por familia de instrumentos solamente si la API real permite combinar programas sin conflictos. Mantén mapeo GM y fallback explícito para programas faltantes.
- Si procede, permite elegir timbre de cada pista sin modificar el archivo fuente. Guarda los overrides en metadatos de biblioteca, no en la tablatura original.
- Gestiona cargas asíncronas, cancelación, memoria y errores. No bloquees GUI ni callback de audio; no cargues bancos por cada nota o al cambiar de pestaña.
- Compara sonido limpio, distorsión, acústica, bajo y batería a nivel comparable, incluyendo acordes, palm mute, bends y notas largas. Comprueba clipping, ruido, notas perdidas, desafinación y cortes. Si no puedes escuchar, guarda WAV de comparación y deja valoración subjetiva pendiente; no declares que suena mejor solo por el tamaño del banco.
- Mantén un banco base funcional offline. Si no hay autorización de distribución para un banco, permite que el usuario lo importe por su cuenta desde la fuente legítima.
- Como opción avanzada, investiga instrumentos VST3 que realmente generen audio a partir de MIDI y su enrutamiento independiente. Un amplificador como AmpliTube procesa audio, no sustituye un instrumento MIDI. No instales plugins, no alteres licencias y no añadas un segundo motor de audio sin justificación.

## 4. Mezclador de pistas real

Usa las funciones públicas de alphaTab si están disponibles en la versión efectiva: changeTrackMute, changeTrackSolo y changeTrackVolume. Comprueba firma, escala de volumen y semántica con documentación y pruebas, no supongas porcentajes internos. Referencias:
- https://www.alphatab.net/docs/reference/api/
- https://demos.alphatab.net/docs/features/play-sync/per-track-mixing
- https://docs.alphatab.net/docs/reference/types/alphatabapi/
- https://docs.alphatab.net/docs/features/play-sync/backing-track-audio

Requisitos:
- Lista de todas las pistas reales del Score, con identificador estable, nombre, instrumento y controles M (mute), S (solo), volumen. Seleccionar qué tablatura se visualiza es independiente de silenciar pistas.
- Mute y solo funcionan durante playback sin reiniciar canción ni perder posición. Permite varias pistas solo simultáneamente. Define claramente precedencia mute/solo y prueba todas las combinaciones; no alteres silenciamientos previos al desactivar solo.
- Acciones rápidas: silenciar pista seleccionada, solo pista, silenciar todas, restaurar, tocar sin guitarra principal, tocar solo acompañamiento. Los presets de mezcla deben respetar pistas reales, sin adivinar cuando el nombre/instrumento es ambiguo.
- Guarda preferencias por canción/revisión, restaura de forma segura cuando cambie el número de pistas. No uses índices inestables sin validación.
- Faders accesibles por ratón y teclado, estados visibles sin depender solo del color, etiquetas/tooltip. Medidores únicamente si proceden de señales reales. Panel lateral plegable, compacto, coherente con la UI actual.
- Volumen maestro de tablatura, audio original y guitarra real independientes cuando la ruta lo permita. No hagas pasar la canción por AmpliTube por defecto. Conserva margen de mezcla, evita clipping y saltos de volumen. Evita bloqueos del hilo de audio.
- Distingue modos: sintetizado MIDI (mute/solo por pista); audio local estéreo o vídeo externo (solo volumen/mute global de esa fuente); stems independientes (control por stem cuando existan y estén alineados). No representes como funcional un mute por instrumento sobre una mezcla estéreo.
- Si el usuario silencia una pista de tablatura con vídeo activo, aclara si afecta al sintetizador solamente. No silencies por error el vídeo, toda la mezcla ni el monitor de guitarra real.

## 5. Biblioteca e importación masiva

Añade dentro de OmniTabs una vista Biblioteca, sin crear otra aplicación. Acciones visibles: Importar archivos, Importar carpeta, Importar ZIP, Añadir carpeta vigilada opcional, Importar playlist/manifiesto, Buscar, Filtrar y Actualizar índice. Soporta selección múltiple y drag & drop.

### 5.1 Fuentes y formatos

- Archivos locales adquiridos o creados legítimamente: .gp3, .gp4, .gp5, .gpx, .gp, MusicXML (.musicxml, .xml, .mxl), y otros formatos que soporte realmente la versión instalada. GP7/8 suelen usar .gp; valida contenido, no solo extensión. No prometas convertir TXT sin datos rítmicos a reproducción precisa.
- Audio local MP3, WAV, FLAC y otros formatos soportados; GP8 con audio/puntos embebidos cuando el motor los admita. Permite asociar una grabación externa y conservar sincronización existente.
- Importa directorios recursivamente con vista previa, progreso, pausa/cancelación cuando sea viable, reintento y resumen de importados, duplicados, incompatibles y errores. No sobrescribas originales. Evita bucles por symlinks/junctions y rutas fuera de la carpeta elegida.
- Importa ZIP local de forma segura: límites de archivos, profundidad, tamaño expandido y ratio de compresión, protección contra path traversal/Zip Slip, enlaces peligrosos y archivos ejecutables. No ejecutes contenido de la colección. No cargues gigabytes en RAM. Soporta ZIP con subcarpetas.
- Opción indexar en su ubicación o copiar a biblioteca administrada. No borres originales al retirar una entrada del catálogo. Señala archivos movidos o inaccesibles y permite relocalizarlos.
- Permite actualizar incrementalmente por fecha/tamaño/hash; no reproceses toda la biblioteca al iniciar. Deduplicación exacta mediante hash de contenido; agrupa variantes por artista/título normalizados sin eliminar arreglos diferentes. Conserva afinación, instrumento, pistas, duración, tempo, compositor, álbum, origen, licencia, ID/revisión y ruta si están disponibles. No inventes metadatos ausentes.
- Utiliza la base de datos actual si ya existe; SQLite con índices/búsqueda de texto es una opción si hace falta. Paginación/virtualización y parsing en worker limitado. No renderices todas las tablaturas durante importación. Conserva asociaciones de audio, puntos de sync, mezcla, favoritos, presets y notas del usuario mediante migraciones comprobadas.
- Importación/exportación de un manifiesto JSON o CSV documentado con versión de esquema: artista, título, archivo o enlace autorizado, ID/revisión de proveedor, audio local o URL de vídeo, puntos de sync si están disponibles, licencia/origen. Resuelve rutas relativas seguras. Las exportaciones no incluyen archivos de terceros ni credenciales por defecto.
- Permite importar listas de canciones (CSV/JSON/texto o playlists autorizadas) en una cola: resolver metadatos, sugerir coincidencias de tablatura de proveedores habilitados, presentar resultados agrupados y permitir aceptar varias a la vez. No confundas coincidencias sugeridas con archivos ya disponibles. Si falta tablatura o audio, deja la entrada pendiente. No prometas que toda playlist tenga automáticamente tablatura y sync.

### 5.2 Catálogos y referencias

Investiga estas fuentes para colecciones legítimas y mecanismos de importación:
- https://github.com/pnlong/PDMX y https://zenodo.org/records/15571083 : colección de más de 250.000 partituras MusicXML, no equivalente a catálogo de rock/metal ni a tablaturas de guitarra. Filtra por instrumento, formato, licencia y campo license_conflict; excluye los casos dudosos. Empieza por una muestra pequeña; consulta tamaño antes de descargar el dataset completo. Comprueba derechos por obra/arreglo y disponibilidad local.
- https://support.guitar-pro.com/hc/en-us/articles/204846962-GP8-Where-can-I-find-Guitar-Pro-tabs : fuentes y formatos oficiales. Los permisos del catálogo mySongBook no se presuponen por tener Guitar Pro.
- https://github.com/tablatures/tablatures y https://github.com/tablatures/tablatures-api : estudiar biblioteca, importación/exportación y arquitectura de proveedores, no asumir que la licencia del código se extiende a las canciones.
- https://github.com/louislam/its-mytabs : biblioteca, reproducción y sincronización como referencia.
- https://docs.alphatab.net/docs/introduction y https://github.com/CoderLine/alphaTab : formatos y parser.
- https://musicbrainz.org/doc/MusicBrainz_API : metadatos y correspondencias, no almacén de tablaturas ni grabaciones.
- https://developers.google.com/youtube/v3 y https://developers.google.com/youtube/iframe_api_reference : búsqueda/playlist y reproducción de vídeo autorizadas; documenta cuota, requisitos de claves y restricciones vigentes.
- https://www.songsterr.com/terms : condiciones de Songsterr. Conserva el proveedor existente si está autorizado; no amplíes automáticamente un acceso individual a extracción masiva. Si no hay permiso/API documentada para importar colecciones completas, usa enlaces, importación de archivos legítimos o listas de títulos para búsqueda interactiva.
- Investiga otros catálogos de composiciones, arreglos y grabaciones con licencia abierta o dominio público, y mecanismos de exportación ofrecidos por servicios utilizados por el usuario. Registra diferencias entre licencia de código, partitura/arreglo y grabación.

No utilices volcados de procedencia dudosa, elusión de paywalls, autenticación emulada, bypass de bloqueos ni extracción masiva sin autorización. No almacenes cookies, claves o credenciales de servicios en Git. No reutilices datos por el mero hecho de que un endpoint responda. Las colecciones modernas de rock/metal no están garantizadas; informa al usuario de las opciones reales y sus costes.

### 5.3 Asociación automática y sincronización

Conserva el mecanismo actual que ya funciona. No recalcules ni descartes puntos válidos al importar. Usa ID y revisión de partitura, ID de vídeo o hash de grabación para validar correspondencia; no apliques tiempos de otra versión de la canción. Busca coincidencias con artista, título, duración y versión (estudio/directo/remaster); solicita confirmación ante ambigüedad. Para archivos locales autorizados, investiga alineación automática con Sync Toolbox (https://github.com/groupmm/synctoolbox) como tarea opcional, no requisito para importar. Para vídeos externos usa el reloj del reproductor autorizado y los puntos válidos o ajuste manual. Nunca descargues el audio de YouTube sin permiso para analizarlo. Conserva el editor de sincronización y una cola de canciones pendientes de verificar. No bloquees la importación si no hay vídeo.

## 6. Opcional: acompañamientos con pistas separadas

Investiga únicamente después de estabilizar P1/P2: https://github.com/facebookresearch/demucs y https://github.com/Anjok07/ultimatevocalremovergui. Permite separar audio local autorizado mediante un proceso separado y opcional; comprueba licencias del código y modelos, compatibilidad CUDA/RTX 5070, consumo de VRAM, descarga explícita de pesos, calidad y artefactos. No prometas separar lead/rítmica de forma fiable. No ejecutes separación durante callback de audio. Los stems deben conservar duración, offset y sample rate o registrar conversión y compensación. No bloquees ni alteres el audio de guitarra real. No distribuyas grabaciones ni stems sin permisos.

## 7. Validación obligatoria

Registra resultados reales en TEST_REPORT.md o informe equivalente. Clasifica VERIFIED / PARTIAL / BLOCKED / FAILED. No declares una función verificada por compilar.

- Comparativa de audio: reproducir el mismo score con banco anterior y candidato, guardar muestras si es posible, medir pico/clipping, carga, CPU/RAM y cortes; evaluación auditiva humana pendiente cuando no puedas escuchar.
- Mute/Solo: canción sintética propia con al menos cuatro instrumentos distinguibles, verifica silencio/energía de salida por pista aislada y mezcla, volumen cero/máximo, varios solos, mute+solo, restauración, cambio de canción, seek, loop y velocidad. Verifica que la posición se conserva y que el audio original y la guitarra real no se silencian accidentalmente.
- Sync: compara mismo archivo, mismo reloj y mismos puntos antes/después, incluyendo compases al inicio/mitad/final, pause/resume, seek y loop. Registra desviación medible y no regresión; si necesitas hardware o vídeo real, deja prueba manual pendiente.
- Importación: fixtures propios/abiertos de 10, 100 y 1000 entradas, y 10.000 si viable con metadata/fixtures sintéticos. Mide tiempo, RAM, respuesta y búsqueda; no uses miles de descargas externas para benchmark. Prueba duplicados, versiones diferentes, Unicode, archivos inválidos, ZIP malicioso sintético, carpetas vacías, cancelación, reinicio, reindexado incremental, rutas desaparecidas, metadatos ausentes y migración de la biblioteca existente.
- Prueba manual de integración con AmpliTube, ASIO/WASAPI y monitor de guitarra sin cortes. Distingue audio externo (WebView/YouTube puede usar otra salida) de mezcla nativa; no cambies backend automáticamente para ocultar limitaciones. No captures ni reproduzcas audio fuerte sin niveles seguros.
- Capturas reales del mezclador y biblioteca en 1080p/1440p y DPI habitual; conserva estilo visual actual, evita pantallas duplicadas, no subas datos privados. No declares revisión visual si no puedes inspeccionarlas.

## 8. Ejecución, continuidad y GitHub

1. Reproduce el fallo y registra baseline. Protege cambios locales del usuario, no resetees ni sobrescribas su trabajo.
2. Implementa diagnóstico y selección de SoundFont; valida calidad y fallback offline.
3. Implementa mezclador conectado al sintetizador real; valida mute/solo/volumen y persistencia sin regresión de sync.
4. Implementa biblioteca e importación múltiple, carpeta y ZIP; añade índice y deduplicación. Después manifiestos y cola de playlists, con proveedores habilitados solo si se verifica permiso.
5. Ejecuta pruebas completas y compara recursos. Corrige regresiones; deja lo opcional fuera de la primera entrega si compromete estabilidad.
6. Actualiza ROADMAP, HANDOFF, DECISIONS, CHANGELOG, TEST_REPORT, licencias y AGENTS según protocolo. Crea commits por hito verificado y push al remoto existente autorizado. No crees otro repositorio ni subas references/, bancos no autorizados, bibliotecas personales, vídeos, partituras, stems, claves o capturas privadas.
7. Compila Release x64, prepara instalador y paquete de actualización conforme a la infraestructura existente; comprueba preservación de escenas, biblioteca y ajustes. Respeta aprobación de publicación estable ya definida. No publiques estable si fallan criterios críticos.

Entrega informe con causa real del sonido deficiente, banco elegido y alternativas, enlaces y licencias verificados, pruebas de mute/solo/volumen, importación y búsqueda, límites del catálogo, estado de sincronización, resultados de rendimiento, commit y compilación. Si una parte no puede probarse, explica qué falta y cómo comprobarla. No hagas afirmaciones de calidad subjetiva sin escucha. Trabaja de forma incremental y consulta solo archivos relevantes para ahorrar cuota; no reescribas funcionalidades ya correctas.

Comienza ahora por el diagnóstico y continúa con la implementación real.
