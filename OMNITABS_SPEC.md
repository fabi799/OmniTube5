# OMNITUBE 5 — OMNITABS: TABLATURAS Y CANCIONES SINCRONIZADAS

**Especificación complementaria de implementación · 7 de diciembre de 2026**

## 1. Objetivo y alcance

Implementa OmniTabs como una **nueva pestaña integrada en la aplicación existente OmniTube 5**. No es otra aplicación, otro repositorio ni un servicio independiente. Debe compartir la navegación, el sistema visual, los perfiles de guitarra, las escenas, el motor de audio, la configuración, el instalador y el mecanismo de actualización existentes.

La experiencia deseada se inspira en Songsterr, Guitar Pro 8 y Soundslice: buscar una canción por título o artista, seleccionar una tablatura, escuchar la grabación correspondiente (audio local o vídeo original de YouTube), seguir un cursor sobre los compases y notas, repetir fragmentos, reducir velocidad y tocar simultáneamente con el sonido de guitarra de AmpliTube 5.

El objetivo principal es minimizar la intervención manual. No reduzcas el módulo a un simple visor de archivos ni a enlaces externos: construye primero un reproductor real y una biblioteca persistente, después incorpora búsqueda y sincronización automatizadas cuando existan fuentes y permisos adecuados. Si no es posible acceder legítimamente a un catálogo, mantén importación y búsqueda de enlaces, explica el límite y continúa con el resto.

No reconstruyas OmniTube, no cambies el framework por capricho, no alteres el comportamiento de otras pestañas, no inventes una integración con AmpliTube ni reemplaces el motor de audio funcional.

## 2. Estado inicial y continuidad

- Lee AGENTS.md, HANDOFF.md, ROADMAP.md, DECISIONS.md, ARCHITECTURE.md, TEST_REPORT.md y KNOWN_ISSUES.md si existen.
- Consulta las secciones pertinentes de PROJECT_SPEC.md y REDESIGN_SPEC.md. Lee esta especificación completa una vez; después usa lectura selectiva.
- Comprueba Git, rama, cambios pendientes y última compilación estable. Preserva cambios del usuario; no hagas reset, checkout destructivo ni stash sin entender su alcance.
- Identifica el framework real, el sistema de navegación, el motor de audio, el reproductor de backing tracks, la persistencia, la integración VST3 y la infraestructura de compilación. No presupongas que todo el spec anterior está implementado.
- Compila y ejecuta las pruebas existentes antes de modificar código. Registra el punto de partida y problemas preexistentes.
- Añade una referencia a OMNITABS_SPEC.md en AGENTS.md y tareas identificadas OT-00 a OT-09 en ROADMAP.md, con criterios de aceptación y secciones a consultar. No sobrescribas los documentos anteriores ni crees un segundo repositorio de aplicación.
- Utiliza la arquitectura y convenciones reales del código. El stack candidato es C++/JUCE/CMake/MSVC con un componente web local para la partitura; confirma antes de decidir.
- Trabaja por hitos verificables, con commits descriptivos, push al repositorio privado existente según las autorizaciones y HANDOFF.md actualizado. No publiques estable sin el protocolo de aprobación existente.

Equipo objetivo: Windows 11 x64, Intel Core i5-14600K, RTX 5070 12 GB, 32 GB DDR4, monitor QHD 170 Hz, Behringer UMC204HD, Squier Stratocaster HSS y AmpliTube 5. No obligues a utilizar GPU o Python para abrir una tablatura.

## 3. Investigación y descarga de referencias

Tienes autorización para investigar Google, GitHub, documentación oficial, ejemplos, incidencias, licencias y versiones actuales, y para descargar repositorios públicos útiles como referencias locales. No es necesario preguntar por cada clonación ordinaria. Si no tienes red, documenta el bloqueo y avanza con lo disponible.

Antes de implementar una solución compleja, examina ejemplos reales y elige una base mantenible. No descargues todos los repositorios ni leas todos sus archivos por defecto. Empieza por alphaTab, su documentación y It's MyTabs; añade otros solo si resuelven una necesidad concreta.

Usa `references/omnitabs/` dentro de OmniTube5, excluido del Git propio. Comprueba el `.gitignore` antes de clonar. Ejemplo orientativo:

```powershell
New-Item -ItemType Directory -Force references/omnitabs | Out-Null
# Solo si no existe ya la referencia y el repositorio está verificado:
git clone --depth 1 --no-tags --no-recurse-submodules https://github.com/CoderLine/alphaTab.git references/omnitabs/alphaTab
```

No ejecutes scripts de repositorios externos sin inspeccionarlos. No desactives TLS, no incluyas credenciales, no sobrescribas clones previos y no descargues bases masivas, audio comercial ni modelos grandes sin necesidad. Usa dependencias oficiales, versiones fijadas y lockfiles. Los clones son referencias, no dependencias automáticas ni submódulos del producto. Si integras código, registra origen, commit, licencia y modificaciones, mantén avisos y cumple obligaciones de distribución. No asumas que una licencia del software concede derechos sobre las canciones que procesa.

Crea o actualiza `docs/OMNITABS_REFERENCES.md`: URL, fecha, commit/tag, licencia comprobada, finalidad, archivos relevantes, estado (dependencia / referencia / descartada / pendiente) y motivo. Examina vulnerabilidades, mantenimiento, tamaño y compatibilidad. Si hay una referencia duplicada en `references/`, reutilízala. Puedes crear un script idempotente `scripts/Get-OmniTabsReferences.ps1` si es útil; no lo conviertas en requisito para ejecutar el producto.

## 4. Repositorios concretos y prioridad

| Repositorio | Uso esperado | Decisión inicial |
|---|---|---|
| https://github.com/CoderLine/alphaTab | Renderizado Guitar Pro/MusicXML, cursor, síntesis, sincronización y ejemplos | P0, candidato principal; MPL-2.0 comprobada en el repositorio, verifica versión y avisos |
| https://github.com/louislam/its-mytabs | UX, biblioteca, reproductor y sincronización local/YouTube | P0, referencia; evita importar todo su servidor |
| https://github.com/tablatures/tablatures | Interfaz, navegación, alphaTab y vídeo | P1, referencia; revisar licencia y fuentes de contenido |
| https://github.com/tablatures/tablatures-api | Arquitectura de adaptadores, búsqueda paralela, normalización, errores | P1, referencia; no copiar accesos no autorizados |
| https://github.com/teaqu/guitar-pro-youtube-sync | Estructura de puntos de sincronización, conversión y correspondencia temporal | P1, referencia técnica; no ejecutar descargadores ni reutilizar accesos internos sin autorización |
| https://github.com/nparbs/tabplayer | Conversión de datos musicales a modelo de alphaTab y UX de vídeo | P2, pista de investigación; confirmar existencia, mantenimiento y licencia |
| https://github.com/groupmm/synctoolbox | Alineación temporal multiescala mediante DTW | P1 para sincronización automática; licencia MIT comprobada, revisar dependencias y pesos |
| https://github.com/librosa/librosa | Cromagramas, ataques, tempo, características MIR | P2, alternativa o complemento local |
| https://github.com/MTG/essentia | Análisis de audio | P2, evaluar AGPL/licencia comercial; evitar introducir obligaciones incompatibles |
| https://github.com/spotify/basic-pitch | Transcripción local audio a MIDI | P3, futura; no equivale a una tablatura de guitarra correcta |
| https://github.com/facebookresearch/demucs | Separación de instrumentos para audio local | P3, opcional; verificar mantenimiento, licencia de pesos y compatibilidad Blackwell |
| https://github.com/Anjok07/ultimatevocalremovergui | Referencia de separación de fuentes y modelos | P3, opcional; no integrar su GUI completa |
| https://github.com/pnlong/PDMX | MusicXML, ejemplos y posible catálogo abierto | P2, descargar solo muestras con licencia comprobada |
| https://github.com/Pilfer/ultimate-guitar-scraper | Pista para comprender formatos y fragilidad de integraciones no oficiales | Solo investigación documental; no incorporar ni utilizar autenticación no autorizada, suplantación o elusión de controles |

P0 = MVP; P1 = primera ampliación; P2 = según utilidad real; P3 = futura. Excepto las licencias explícitamente comprobadas arriba, las licencias y versiones de los demás proyectos deben comprobarse en el commit seleccionado; las afirmaciones de terceros no constituyen una auditoría.

Referencias complementarias: https://github.com/juce-framework/JUCE y los repositorios ya presentes de OmniTube. Consulta el reproductor de backing tracks propio antes de duplicar funcionalidad.

## 5. Documentación técnica y fuentes primarias

### 5.1 alphaTab

- https://www.alphatab.net/ — documentación general y versiones.
- https://github.com/CoderLine/alphaTab — código, ejemplos, issues y releases.
- https://www.npmjs.com/package/@coderline/alphatab — paquete web oficial; fija versión, no uses `latest` en producción.
- https://alphatab.net/docs/guides/audio-video-sync/ — arquitectura de sincronización externa.
- https://alphatab.net/docs/guides/media-sync-editor — creación y ajuste de puntos.
- https://docs.alphatab.net/docs/features/play-sync/ — reproducción y sincronización.
- https://docs.alphatab.net/docs/features/play-sync/video-sync — contrato de reproducción externa.
- https://docs.alphatab.net/docs/features/play-sync/backing-track-audio — audio asociado, GP8 y limitaciones de síntesis.
- https://github.com/CoderLine/alphaTab/blob/develop/LICENSE — licencia actual de esa rama; revisa la del tag elegido.

La documentación confirma sincronización externa, audio embebido en GP8 y cursor controlado por el tiempo de otro reproductor. Verifica los nombres y contratos de API contra la versión instalada (por ejemplo, IExternalMediaHandler, updatePosition, FlatSyncPoint y updateSyncPoints). No inventes clases ni eventos. El modo de backing track de alphaTab no mezcla automáticamente su sintetizador con el audio original; trata ambos como fuentes distintas y evita prometer mezcla si no se ha implementado.

### 5.2 Plataformas y permisos

- Songsterr: https://www.songsterr.com/terms ; https://www.songsterr.com/help ; https://www.songsterr.com/ai.txt ; https://www.songsterr.com/robots.txt . Comprueba las condiciones vigentes y el alcance de las herramientas independientes. Su ayuda describe exportación de partituras y limita la reutilización externa del catálogo. La política ai.txt debe verificarse directamente: no se pudo confirmar su texto en la investigación previa.
- Ultimate Guitar: https://www.ultimate-guitar.com/ y términos enlazados desde su sitio; verificar mecanismos oficiales de acceso/licencia, no API privada como base.
- Guitar Pro: https://www.guitar-pro.com/ ; https://support.guitar-pro.com/ — formatos y sincronización de pista de audio de GP8; exportaciones disponibles según versión y derechos.
- Soundslice: https://www.soundslice.com/ — referencia UX de tablatura sincronizada y edición temporal, no fuente automática de contenido.
- GProTab: https://www.gprotab.net/ — investigar licencia por obra y mecanismos permitidos, no asumir que "gratis" significa redistribuible.
- SongBook: investigar producto concreto y formatos; nombre ambiguo, no asumir API/catálogo.

### 5.3 Vídeo y metadatos

- https://developers.google.com/youtube/data/getting-started
- https://developers.google.com/youtube/data/reference/rest/v3/search/list
- https://developers.google.com/youtube/data/reference/rest/v3/videos/list
- https://developers.google.com/youtube/data/determine_quota_cost
- https://developers.google.com/youtube/iframe_api_reference
- https://developers.google.com/youtube/player_parameters
- https://developers.google.com/youtube/terms/developer-policies-guide
- https://developers.google.com/youtube/terms/required-minimum-functionality
- https://developer.microsoft.com/microsoft-edge/webview2/ y https://learn.microsoft.com/microsoft-edge/webview2/ — runtime, seguridad e integración nativa.
- https://musicbrainz.org/doc/MusicBrainz_API y https://musicbrainz.org/doc/MusicBrainz_API/Rate_Limiting — metadatos de artista, grabación e identificadores; no fuente de audio.
- https://developers.deezer.com/ — comprobar disponibilidad, credenciales y condiciones actuales; previews no son canción completa.
- https://developer.spotify.com/documentation/web-api — metadatos/reproducción según permisos y productos; no suponer preview_url ni PCM disponibles.
- https://developer.jamendo.com/v3.0 — catálogo y API; revisar licencias y permisos por pista.
- https://archive.org/developers/ — búsqueda y metadatos; revisar derechos por elemento.
- https://zenodo.org/records/15571083 y https://github.com/pnlong/PDMX — dataset de MusicXML; contiene discrepancias de licencias documentadas, excluir conflictos y revisar cada muestra.
- https://groupmm.github.io/synctoolbox/ ; https://librosa.org/doc/latest/ ; https://essentia.upf.edu/ — alineación y MIR.

Consulta precios, límites y condiciones actuales antes de fijarlos. La documentación de YouTube consultada indica una cuota de búsqueda separada; no codifiques el antiguo supuesto de 100 unidades por búsqueda. Trata los límites como configuración del proveedor y ofrece pegado de URL sin clave como alternativa.

## 6. Pistas de investigación aportadas por otro agente

Un agente externo afirma haber observado que el servicio de Songsterr dispone de metadatos de canciones, revisiones de partituras y asociaciones vídeo-compás, incluyendo identificadores de vídeo, pistas y restricciones territoriales. El repositorio guitar-pro-youtube-sync documenta también la existencia de datos de puntos temporales por compás. Estas observaciones son **pistas de investigación, no contratos de API ni permisos**. No hemos verificado de forma independiente las respuestas en vivo, los endpoints completos, sus esquemas, la licencia de cada dato ni la autorización de acceso directo.

Investiga si existe una vía oficial, exportación autorizada o permiso explícito para utilizar estos datos en OmniTabs. Determina si los puntos se corresponden con la revisión exacta de la partitura y si su granularidad es por compás, beat o nota. Si no hay autorización suficiente, no implementes el proveedor de descarga/sincronización directa; utiliza importación autorizada, enlace al servicio y sincronización propia de datos del usuario. No trates un error de acceso como un problema que haya que esquivar.

La otra investigación también apunta a APIs móviles privadas de Ultimate Guitar, formatos JSON y URLs CDN. No las trates como interfaces públicas. No generes credenciales de aplicaciones ajenas, simules clientes para evadir controles, reutilices sesiones/cookies de navegador ni elimines restricciones Plus, publicidad o limitaciones de acceso. Que una solicitud responda no demuestra permiso. Evita scraping masivo y no distribuyas un catálogo ajeno dentro del instalador.

Objetivo: conseguir la mejor automatización **posible con fuentes compatibles**, no que el producto dependa de ingeniería inversa frágil. Registra qué se comprobó realmente, fecha, enlaces oficiales, estado de acceso, licencia, necesidad de clave y limitaciones. Si no puedes verificarlo, etiqueta PENDING/BLOCKED. No inventes JSON, endpoints, licencias ni respuestas reales.

## 7. Arquitectura integrada

Mantén el proceso principal y la navegación actual. La pestaña OmniTabs debe crearse de forma diferida al abrirla por primera vez, sin penalizar el inicio normal de OmniTube. Diseña componentes con responsabilidades claras:

- OmniTabsView: interfaz nativa integrada y partitura embebida, según framework existente.
- TabRenderer: envoltorio alphaTab con versión fijada, callbacks y recursos locales.
- SongLibrary: usa persistencia existente cuando convenga; SQLite si hay necesidad justificada, con migraciones y copias seguras.
- ScoreImporter: validación, lectura de metadatos, importación de ficheros y control de tamaños.
- TabProvider: búsqueda, enlaces, importación autorizada y estado de permisos.
- MediaProvider: audio local, vídeo YouTube y medios compatibles.
- TransportCoordinator: fuente única de posición, play, pause, seek, velocidad y bucles.
- SyncMap: correspondencia reproducible entre posición musical y tiempo de grabación.
- AudioBridge: integración con el motor nativo y buses existentes.
- AlignmentWorker: análisis opcional de audio local, fuera del hilo de audio.

Los nombres son orientativos, adapta al código real. No crees clases vacías ni abstracciones innecesarias. Usa contratos tipados, resultados de error explícitos, cancelación y pruebas de unidad. Documenta el flujo y la decisión tecnológica en DECISIONS.md/ARCHITECTURE.md.

### 7.1 alphaTab y WebView2

Evalúa si JUCE WebBrowserComponent con backend WebView2 puede alojar alphaTab. Si OmniTube usa otro framework, aprovecha su integración nativa. Haz una prueba pequeña de renderizado de partitura local, eventos JS↔nativo, redimensionamiento, DPI, enfoque y reproducción, antes de modificar toda la aplicación.

Empaqueta assets JS, workers, fuentes musicales y SoundFonts autorizados de la versión elegida localmente; no dependas de CDN ni de conexión para abrir archivos locales. Verifica licencias de cada fuente y banco de sonido. Node/npm puede ser dependencia de construcción, no requisito del usuario final. Incluye runtime WebView2 según el método de distribución soportado y muestra error recuperable si falta. Evita descargar binarios en silencio; usa instalador oficial y permisos del usuario.

Usa origen local seguro mediante mecanismos documentados de WebView2 y navegación restringida. No expongas un puente privilegiado a iframes o páginas externas. Valida origen, esquema, tipos, tamaños e identificadores de mensajes; no ejecutes JS arbitrario recibido de fuentes externas. No uses `file://` ni desactives seguridad del navegador como atajo. Si se requiere un servidor loopback, solo localhost, puerto efímero, acceso acotado y cierre limpio; no servidor público ni suscripción. Separa contenido no confiable del puente nativo. No permitas acceso arbitrario al disco, shell, credenciales o Git desde JavaScript.

### 7.2 Contrato de reloj y transporte

Usa una autoridad temporal por modo: sintetizador, reloj del motor nativo para audio local, o posición reportada por el reproductor oficial de YouTube para vídeo. No mantengas dos relojes independientes acumulando deriva. Utiliza timestamps monotónicos para interpolación visual, pero realinea en cambios de estado, buffering, seek y loop. Distingue posición musical (tick/beat/compás) de milisegundos de contenido y de tiempo real a velocidad reducida.

Usa identificadores de sesión/generación para descartar callbacks antiguos al cambiar de canción. El cursor debe detenerse al pausar, al quedarse sin buffer o al perder el medio. Nunca extrapoles durante una publicidad, buffering o estado desconocido. Las capacidades de seek y velocidad dependen del reproductor activo. No afirmes sincronización a nivel de muestra para YouTube.

## 8. Diseño de la nueva pestaña

Mantén el diseño profesional actual de OmniTube y su sistema de colores/componentes. Inspírate en Songsterr, Soundslice, Guitar Pro y It's MyTabs sin copiar logos, recursos ni interfaces literalmente. Evita estética de dashboard IA, tarjetas gigantes y decoración. El área de la tablatura manda.

Distribución propuesta, adaptable:

- Barra compacta superior: buscador título/artista, abrir archivo, canción actual, versión, pista, afinación y estado de sincronización.
- Biblioteca lateral plegable: canciones guardadas, recientes, favoritos, filtros y búsqueda.
- Centro amplio: notación/tablatura, cursor de reproducción, compases numerados, marcadores de secciones, zoom y desplazamiento automático.
- Panel derecho plegable: instrumentos, volumen por pista cuando sea posible, vídeo visible en modo YouTube, selección de fuente y ajustes de sincronización. Respeta las dimensiones mínimas del reproductor oficial.
- Barra de transporte inferior: play/pause, stop, posición/duración, retroceso/avance de compás, velocidad, loop A/B, cuenta atrás, volumen de acompañamiento, metrónomo cuando sea compatible.
- Controles globales existentes de guitarra, escena, mute y audio siempre accesibles sin duplicarlos de forma incoherente.

Permite vista horizontal y paginada si alphaTab lo soporta, modo práctica con el máximo espacio para la tablatura, tema claro/oscuro de partitura según legibilidad, zoom, navegación por teclado y restauración de paneles. No ocultes el reproductor YouTube para convertirlo en servicio de audio en segundo plano. No cubras controles ni publicidad con overlays. Si se abandona la pestaña, aplica política de reproducción compatible con el proveedor y deja el motor de guitarra intacto.

Estados reales: sin canción, cargando, archivo incompatible, sin medio, sincronización parcial, lista para tocar, buffer, error de red, cuota agotada, vídeo no embebible, permiso pendiente, audio no disponible, dispositivo ocupado. Mostrar recuperación y alternativas. No rellenar con canciones o gráficos falsos. Las demos deben estar identificadas y usar material autorizado.

## 9. Importación y biblioteca de tablaturas

Prioriza Guitar Pro (.gp3, .gp4, .gp5, .gpx, .gp) y MusicXML (.musicxml, .xml, .mxl); confirma compatibilidad real de GP6/7/8 en alphaTab seleccionado. No prometas importar formatos no probados. MIDI o texto ASCII, PDF y formatos adicionales son futuros: MIDI no contiene necesariamente digitación/cuerdas y PDF/ASCII no tienen tiempos fiables. No simules sincronía precisa a partir de texto sin reconstrucción musical validada.

Arrastrar y soltar, abrir archivo, importar múltiples archivos cuando sea razonable. Conserva el original en modo lectura; guarda cambios de sincronización como metadatos propios o exportación explícita de copia. Detecta archivos duplicados por hash, versiones distintas, afinaciones y revisiones. Identifica título, artista, instrumentos, pistas, afinación, compás, tempos, repeticiones, anacrusas, duración calculada, autor/fuente y licencia si se conoce. No confundir información de partitura con metadatos verificados de grabación.

Renderiza técnicas soportadas (bends, slides, hammer-on/pull-off, vibrato, palm mute, armónicos, ligados, pausas, acordes y compases complejos); marca limitaciones reales. Selecciona pistas, permite visualizar tablatura y notación cuando esté disponible. Resalta la nota/beat actual y permite ir a un compás al hacer clic.

Protección ante archivos malformados, ZIP bomb, tamaños excesivos, XML con entidades externas, rutas fuera de destino, nombres inesperados, entradas duplicadas, ficheros parciales. Usa límites configurables y errores sin cerrar toda la app. No ejecutes archivos adjuntos.

Biblioteca local: favoritos, historial, búsqueda por artista/título, estado de sincronización, última posición, velocidad, loop, notas, pista preferida, guitarra y escena asociadas. Opciones de mover/revincular archivos y borrar solo registro o copia administrada con confirmación; no borrar originales. Mantén offline la biblioteca local y la síntesis, no prometas vídeo offline.

## 10. Búsqueda de canciones y fuentes

Experiencia objetivo:

1. Escribe título/artista en OmniTabs.
2. Busca primero coincidencias locales; en paralelo, proveedores autorizados habilitados.
3. Presenta resultados reales agrupados por canción y versión, no por una única coincidencia opaca.
4. Permite escoger tablatura de guitarra principal, rítmica, bajo u otras pistas según metadatos disponibles.
5. Propón grabaciones compatibles y permite confirmar la versión exacta.
6. Importa puntos autorizados existentes o crea un mapa propio.
7. Guarda la asociación para abrir la próxima vez sin repetir la búsqueda.

Implementa adaptadores independientes, timeout, cancelación al escribir otra consulta, debounce, limitación de frecuencia, paginación, deduplicación, retroceso exponencial limitado, cache permitido con caducidad y manejo de 401/403/429. No reintentar bloqueos indefinidamente. No uses búsquedas de Google mediante scraping automatizado; si se necesita, abre consulta en navegador o usa API autorizada.

Normaliza título, artista, alias, versión (estudio, directo, remaster, cover, instrumental), duración, identificadores y disponibilidad. MusicBrainz ayuda a resolver entidades; respeta sus límites y condiciones. El ranking no debe convertir un resultado incierto en coincidencia definitiva.

Proveedores iniciales:

- Local: completamente funcional y sin clave.
- Importación Guitar Pro/MusicXML autorizada: completamente funcional.
- Catálogo abierto: muestras seleccionadas o búsqueda autorizada, con licencia por ítem.
- Songsterr y Ultimate Guitar: investigación prioritaria de integración oficial; si no está autorizada, enlaces para abrir, exportar/importar mediante la plataforma y datos introducidos por usuario. El estado de la UI debe explicarlo.
- Proveedores adicionales: solo si condiciones y costes son aceptables. No incluir contenido comercial en fixtures ni en GitHub.

No prometas acceso a todas las canciones. Diseña el núcleo para sobrevivir sin proveedor de red. No contrates servicios de pago sin autorización. Mantén las claves proporcionadas por usuario en almacén seguro local (por ejemplo Windows Credential Manager/DPAPI si encaja con la arquitectura), nunca en el repositorio, logs, argumentos expuestos ni binario distribuido.

## 11. Búsqueda y reproducción de vídeo original

YouTube Data API para búsqueda oficial, si el usuario configura una clave. YouTube IFrame Player API para vídeo embebido. Implementa pegado de URL/ID sin clave de búsqueda cuando sea posible. Valida formato y dominios; evita abrir URLs arbitrarias o ejecutar protocolos peligrosos.

Prioriza grabación oficial del artista/sello, versión de estudio y duración compatible; presenta alternativas. No equipares videoclip a versión de álbum si hay introducciones o cortes diferentes. No afirmes que una grabación es original sin datos suficientes. Cuando no exista vídeo embebible, muestra alternativa, abre en navegador si el usuario lo decide y no prometas sincronización con el navegador externo.

Comprueba requisitos actuales de identidad/referrer, origen, dimensiones, autoplay, branding, región, edad, permisos y errores del reproductor. Respeta publicidad, controles y políticas. La reproducción debe ser visible y por interacción de usuario; no descargues vídeo, extraigas PCM, separes audio, uses cookies externas ni eludas limitaciones de plataforma. No incorpores yt-dlp como mecanismo de reproducción de YouTube. Conserva únicamente metadatos/IDs y puntos propios cuando esté permitido, con sus políticas de almacenamiento.

Usa estados y posición reales del reproductor para sincronizar. Muestra solo velocidades que devuelve como soportadas; bucles por seek son aproximados y pueden sufrir buffering. Si un anuncio o estado no identificable interrumpe el medio, suspende el cursor y recupera el sincronismo al volver. No fuerces el procesamiento de YouTube por AmpliTube.

Audio local: WAV, FLAC, MP3 y formatos ya soportados por el motor; comprueba licencias/codecs. Reutiliza el reproductor y el cambio de velocidad/tono de Backing Tracks si existen, en vez de duplicarlos. Importa audio integrado en GP8 cuando sea compatible y autorizado. Mantén archivo original intacto.

Spotify, Deezer, Jamendo, Internet Archive y YouTube Music: candidatos de investigación, no dependencias iniciales. Distingue metadatos, preview, reproducción completa, permisos de sincronización y disponibilidad territorial. No supongas que una API de reproducción ofrece audio descargable ni que puede alinearse con una partitura.

## 12. Sincronización de tablatura y grabación

Esta es la función diferenciadora. Implementa un mapa temporal persistente, no una animación que avanza solo con BPM fijo.

### 12.1 Datos de sincronización existentes

Si la partitura GP8 contiene puntos y audio, utiliza los mecanismos documentados de alphaTab. Admite importación de puntos propios mediante esquema versionado y validado. Cuando exista una fuente explícitamente autorizada con puntos por compás, conviértelos al contrato interno y verifica revisión, grabación, unidades (segundos/ms), índice de compás, anacrusas, repeticiones, volta y orden real de ejecución. No asumas que compás escrito equivale a aparición única.

Guarda puntos como mínimo con posición musical (tick o beat, compás y ocurrencia en la secuencia reproducida), tiempo de medio en ms, origen (embebido, importado, manual, automático), revisión/hash de partitura, ID/hash de medio, versión del esquema y fecha. Define precisión, monotonía y reglas de interpolación. Permite segmentos no alineados y marcar introducciones/pausas; no inventes notas durante ellas. Rechaza puntos incompatibles o corruptos. No sobrescribas ajustes manuales automáticamente.

### 12.2 Editor manual

Implementa editor sencillo inspirado en Media Sync Editor:

- Seleccionar compás/beat y marcar el instante actual del vídeo/audio.
- Ir al punto, reproducir desde unos segundos antes, ajustar con teclado y campos numéricos.
- Añadir/eliminar/mover puntos, deshacer/rehacer y guardar.
- Ajustar offset inicial y correcciones locales; importar/exportar mapa en JSON propio, opcional GP8 solo si está soportado.
- Vista de forma de onda para audio local real; para YouTube, posición y controles autorizados, sin acceso a audio bruto.
- Validación de orden, duplicados, límites y deriva; mostrar tramos no sincronizados y estado parcial.
- Probar principio, mitad, final y cambios de tempo; permitir refinamiento por beat si por compás no basta.

La sincronización de vídeo sin puntos existentes debe funcionar mediante editor manual. No exigir servicio de IA, API de pago ni audio extraído del vídeo.

### 12.3 Alineación automática de audio local (fase avanzada)

Evalúa Sync Toolbox y librosa para comparar una representación de la partitura (MIDI/síntesis temporal) con grabación local autorizada. Prueba características cromáticas, ataques y DTW multiescala o alternativas robustas. Considera diferencias de afinación, compases omitidos, repeticiones, rubato, ruido y mezcla completa. Evita confiar solo en BPM global.

Ejecuta análisis fuera del proceso de audio en tiempo real; si Python aporta valor, usa un worker opcional aislado con protocolo versionado, timeout, cancelación, límites de memoria, logs sin datos sensibles y dependencias fijadas. No instalar Python global ni exigir CUDA para funciones básicas. Prueba CPU primero. GPU solo si una dependencia compatible con RTX 5070 aporta beneficio medido.

Genera candidatos de puntos con calidad/confianza calibrada contra pruebas reales; si no está calibrada, denomínala puntuación heurística. Presenta revisión manual, no guardar sobre datos del usuario sin consentimiento. En versiones distintas de canción, devolver fallo o coincidencia parcial es preferible a sincronización falsa.

Para vídeo YouTube sin acceso autorizado a datos de alineación, no pretendas ejecutar DTW sobre el vídeo: usar puntos importados legítimamente o editor manual. No capturar el audio de YouTube para analizarlo. El alineador trabaja con medios locales autorizados.

### 12.4 Criterios de sincronización

Usa fixtures sintéticos propios: tempos fijos y variables, introducción con silencio, cambios de compás, repetición, anacrusa, offsets, seek y bucles. Genera referencia temporal conocida y registra error absoluto mediano, p95 y máximo, deriva y latencia visual; distingue error del mapa de error de renderizado/reloj. Objetivos de ingeniería iniciales: cursor local p95 <= 50 ms en prueba controlada con mapa exacto; vídeo p95 <= 150 ms en condiciones estables cuando sea medible. No son garantías: documenta hardware, estado del player, método, muestras, resultados y desviaciones. Para DTW, mide error de puntos sobre conjunto etiquetado y muestra incertidumbre; no marques aprobado solo por verse razonable.

## 13. Integración de audio y AmpliTube

La guitarra debe seguir sonando al navegar por OmniTabs. Reutiliza el motor actual y la instancia de plugin existente. No arranques otra instancia de AmpliTube, no cambies el dispositivo ni reinicies el motor al abrir una tablatura sin necesidad.

Flujo de audio local:

```text
Guitarra DI -> motor de guitarra -> AmpliTube VST3 -> bus guitarra --+
Audio local / sintetizador autorizado -> bus acompañamiento --------+--> mezcla -> salida UMC204HD
Metrónomo / cuenta atrás (si compatible) -> bus práctica ------------+
```

Controles independientes de volumen, mute y medidores reales. La canción no debe pasar por la distorsión de la guitarra. Protege contra clipping de suma, evita cambios bruscos de ganancia y mantiene niveles seguros. Si grabas, usa selección explícita de DI/wet según arquitectura y permisos; no grabes contenido de YouTube como parte del módulo.

El vídeo de YouTube usa su salida de audio del sistema conforme a su API, no PCM extraído. Prueba coexistencia con ASIO de la UMC204HD y WASAPI compartido; un driver exclusivo puede impedir salida simultánea. No instales drivers virtuales ni alteres dispositivo por defecto automáticamente. Si no es posible, explica opciones (WASAPI compartido cuando sea aceptable, ajuste del dispositivo aprobado, audio local dentro del motor), sin ocultar latencia adicional ni simular compatibilidad.

El sintetizador de alphaTab puede usar WebAudio/otra salida según backend. Evalúa su convivencia con ASIO; si es viable y aporta valor, enruta síntesis generada legítimamente al mezclador nativo mediante mecanismo soportado o MIDI/sintetizador nativo licenciado, sin duplicar la salida. No introduzcas un segundo reloj en conflicto. Distingue los tres modos: synth, audio local y vídeo. Ofrece controles independientes solo cuando los buses existan realmente.

No hacer E/S, bloqueos, red, decodificación pesada, comunicación WebView ni asignaciones evitables dentro del callback de audio. Usa buffers y colas adecuados, thread safety, cambios de estado fuera del hilo realtime y cierre ordenado. La navegación, renderizado o análisis no deben provocar XRuns. Preserva recuperación de escenas y arranque seguro ya existentes.

## 14. Herramientas de práctica

MVP: play/pause/stop, selección de pista, cursor, auto-scroll, salto a compás, velocidad soportada, volumen acompañamiento, loop A/B y biblioteca. Usa selección de compases y visualización clara del rango. Prueba loop con repeticiones, tempo variable y final de canción.

Después: cuenta atrás, metrónomo coherente con mapa temporal, entrenador de velocidad progresiva (p. ej., incremento configurable tras N repeticiones), marcadores intro/verso/estribillo/solo, notas y progreso por sesión. Para audio local, cambio de velocidad preservando tono si el DSP existente lo permite; mide artefactos y latencia. YouTube solo velocidades admitidas y sin procesamiento de su audio. No ofrecer transposición del vídeo como si fuese PCM local.

En modo sintetizado: mute/solo de instrumentos y volumen individual si el motor lo permite; selección de pista a mostrar independiente de la pista a escuchar. En grabación estéreo no hay mute individual real: deshabilita con explicación, salvo que existan stems autorizados. No confundir ocultar notación con silenciar sonido.

Asocia canción a perfil de guitarra, afinación y preset/escena de AmpliTube mediante IDs existentes. Cargar una escena debe ser acción clara del usuario al principio. Cambio automático por compás/beat como fase posterior, opt-in, con anticipación y política segura; no cargar plugin o estado pesado en callback realtime. Prueba cambios sin picos, cortes ni pérdida de sincronía; si no es seguro, usa aviso de cambio manual. No manipular formatos propietarios de AmpliTube.

## 15. Funciones avanzadas opcionales, no bloquear MVP

- Separación de instrumentos sobre audio local autorizado mediante Demucs/UVR u otros modelos con licencia compatible. Evalúa disponibilidad real de modelo de guitarra, calidad de separación, compatibilidad GPU y CPU. Procesar de forma cancelable fuera de audio realtime; conservar original, advertir artefactos y distinguir stem estimado de pista aislada original. No descargar automáticamente gigabytes de modelos.
- Evaluación de notas tocadas: aprovechar pitch detector de OmniTune para ejercicios monofónicos; calibrar latencia de entrada/salida y tempo. No puntuar acordes/polifonía sin algoritmo y validación adecuados. Mostrar confianza y limitaciones, no métricas ficticias.
- Transcripción automática de audio local con Basic Pitch u otro modelo compatible; MIDI estimado no determina cuerda/traste sin inferencia adicional. Revisión humana y exportación no destructiva. No prometer equivalencia a una tablatura profesional.
- Importación/exportación ampliada, edición de tablatura completa o colaboración: solo después de asegurar el núcleo, según utilidad y licencia. No construir otra DAW ni un servidor innecesario.

## 16. Persistencia y seguridad

Integra almacenamiento existente si cumple requisitos; SQLite candidata para biblioteca y mapas si aporta transacciones e índices. Tablas/entidades orientativas: Song, ScoreRevision, Track, MediaSource, SyncMap, SyncPoint, PracticeSettings, SceneAssociation y Provenance. Versiona el esquema, usa consultas parametrizadas, transacciones y migraciones reversibles o copias. Guarda rutas relativas/administradas cuando tenga sentido, nunca exporta rutas privadas por defecto. Detecta cambios de archivo mediante hash/metadata y no aplica mapa obsoleto sin advertir.

Caché de proveedores solo cuando esté permitida, con caducidad y limpieza. Permite borrar caché, exportar biblioteca propia y recuperar copia. No guardar vídeos de YouTube ni contenidos ajenos para acceso offline sin autorización. Biblioteca propia offline sí: ficheros locales, configuraciones, puntos propios y fuentes con permiso. No enviar grabaciones, bibliotecas, perfiles o presets del usuario a terceros; búsqueda externa solo con consulta necesaria y aviso claro de proveedor. Sin telemetría añadida.

Incluye protección ante mensajes maliciosos de WebView, entradas no confiables, URLs, nombres de archivo, JSON/ZIP/XML, API keys, errores de red, respuestas enormes y cierre durante análisis. Mantén secretos fuera de GitHub. Registra licencias de código, fuentes, SoundFonts, muestras, codecs y modelos por separado. No confundir licencia del código con derechos de contenido musical.

## 17. Rendimiento y experiencia real

No aumentes de manera innecesaria CPU/RAM/GPU/VRAM de OmniTube. Carga WebView y sus recursos de forma diferida. Reutiliza una instancia cuando sea seguro, libera tareas/handlers al cerrar y limita el tamaño de cachés. No renderices partitura o vídeo ocultos de manera continua. Evita mantener worker Python residente cuando no se usa. Respeta el comportamiento de vídeo requerido por el proveedor.

Mide baseline y cambio en Release x64: arranque sin abrir OmniTabs, tiempo de primera apertura y de segunda, importación de partitura pequeña/grande, tiempo de render, RAM/CPU/GPU/VRAM del proceso y subprocesses WebView, consumo al navegar/minimizar, audio con/sin AmpliTube, XRuns, latencia y memoria después de cambios repetidos. Distingue procesos, modo de reproducción y hardware. Realiza comparación con las mismas condiciones, no declares cero fugas sin observación. Registra regresiones y justificaciones; prioriza audio sin cortes antes que FPS visual. Muestra progreso y cancelación de análisis largo.

Prueba escalado Windows 100/125/150 %, 1920x1080 y 2560x1440, además del tamaño mínimo real. Usa capturas reales en docs/screenshots/omnitabs/ si el mecanismo existente lo permite. Protege datos privados en capturas. Revisa foco/teclado de WebView, menú, zoom, DPI y cambios de monitor; no afirmar inspección visual si solo se compiló.

## 18. Plan de ejecución por hitos

| ID | Tarea | Lectura principal | Aceptación mínima |
|---|---|---|---|
| OT-00 | Auditoría inicial y evaluación de referencias | §§1–7 | Build baseline, decisión registrada, pruebas y licencias identificadas |
| OT-01 | Pestaña integrada y prueba alphaTab | §§7–9 | Abre fixture propio, render y navegación real sin alterar audio existente |
| OT-02 | Biblioteca e importador, síntesis y transporte | §§9, 12, 14, 16 | Guarda/reabre canción, cursor y pista, seek y loop en modo local/synth |
| OT-03 | Audio local + AmpliTube | §§11–13 | Mezcla autorizada, volúmenes independientes, no degradación realtime demostrada en pruebas disponibles |
| OT-04 | Editor de sincronización y GP8 | §12 | Puntos persistentes, corrección por compás, fixture de tempo variable verificado |
| OT-05 | YouTube oficial y búsqueda de grabaciones | §§5, 10–12 | URL o búsqueda autorizada, vídeo visible sincronizado, fallbacks y errores |
| OT-06 | Proveedores de tablaturas | §§5–6, 9–10 | Búsqueda local y proveedor autorizado si existe; enlace/importación cuando no exista |
| OT-07 | Práctica y asociación de escenas | §§13–14 | Entrenador, loop y asociación cuando soportados, sin regressiones |
| OT-08 | Alineación automática local | §§12.3–12.4, 17 | Prueba de concepto medible, editor de revisión, cancelación y fallbacks |
| OT-09 | Optimización, QA, distribución | §§16–21 | Pruebas reales, documentación, build/instalador y paquete según protocolo |

Funciones P3 de §15 no bloquean la primera estable de OmniTabs. En OT-06, un proveedor externo no autorizado es BLOCKED, no motivo para bloquear el módulo local ni para inventar resultados. Prioriza OT-01 a OT-05 para conseguir una experiencia útil pronto. Si el entorno impide pruebas hardware o acceso a API, documenta y continúa. No declares completado un hito por haber escrito únicamente código o documentación.

## 19. Pruebas automatizadas y manuales

Genera fixtures propios o con licencia explícita: pequeña canción original con 2 pistas, cambio de tempo, repetición y grabación sintética alineada; mapa exacto, mapa parcial y mapa malformado. No usar tablaturas comerciales ni vídeos descargados como datos de CI. Si necesitas un vídeo real, prueba manual con reproductor oficial y contenido autorizado, no almacenar su audio.

Pruebas mínimas:

- Importación de cada formato soportado, corrupción, tamaños máximos, rutas, ZIP/XML y caracteres internacionales.
- Render, zoom, selección de pista, cursor, click a compás, auto-scroll y teclado.
- Reproducción sintética, local y vídeo autorizado; play/pause/seek, velocidad, loop y cambio de canción; comprobar que no suenan dos fuentes por error.
- Mapa de tiempos, unidades, repetición, anacrusa, cambios de tempo, offset, saltos y puntos no monótonos; persistencia, migración y deshacer.
- Simulador de reproductor externo para buffering, error, vídeo no embebible, cuota, desconexión, respuesta tardía y cambio de fuente. Diferenciar mock de prueba en vivo.
- Proveedores: parser de contratos documentados y fixtures propios, rate limit, cancelación, ausencia de clave, cache, datos incompletos y errores; no realizar scraping en CI.
- Motor de guitarra: bypass, mute, escenas, arranque y cierre, reproducción simultánea, buffers, carga UI, XRuns, salida correcta y recuperación; probar hardware real si está disponible. Si falta UMC204HD o licencia AmpliTube, marcar prueba manual pendiente.
- Recursos y estabilidad: cambios repetidos de canción y pestaña, navegación rápida, cierre durante carga/análisis, desconexión, archivos eliminados, sesión corrupta y reinicio; comprobar subprocesses propios y memoria.
- Seguridad WebView: navegación externa, mensajes de iframes no confiables, entradas maliciosas, rutas y secretos. Confirmar que no hay puente privilegiado accesible a contenido remoto.
- No regresión de OmniTube: Rig, OmniTune, Mis sonidos, práctica, backing tracks, grabación, Tone Lab, guitarras, ajustes, updater y funciones reales existentes.
- Instalador limpio, actualización desde versión estable, migraciones, desinstalación sin eliminar datos del usuario salvo confirmación, funcionamiento sin red para medios locales y ausencia de claves embebidas.

Registra método, entorno, datos, commit, resultados, capturas, mediciones y limitaciones en TEST_REPORT.md. Estados VERIFIED, IMPLEMENTED, PARTIAL, BLOCKED, PENDING, FAILED; utiliza los estados equivalentes ya establecidos si difieren. Solo VERIFIED cuando se ha ejecutado y superado la prueba pertinente. Un test unitario no prueba ASIO, ni una captura prueba precisión temporal.

## 20. GitHub, instalador y continuidad

OmniTabs pertenece al repositorio de OmniTube5. No crear repositorio separado, segundo ejecutable principal ni updater paralelo. Trabaja sobre rama apropiada, preserva cambios previos, commits por hitos, push de hitos verificados con autorización existente. No publicar versiones estables sin aprobación conforme a AGENTS.md/PROJECT_SPEC.md.

Excluye referencias, media, archivos de partituras del usuario, presets, capturas privadas, modelos pesados, tokens, logs privados y compilaciones. Comprueba archivos staged y remotos antes de subir. Incluye código propio, dependencias incorporadas autorizadas, avisos de licencia, lockfiles, scripts revisados y fixtures propios. Mantén THIRD_PARTY_LICENSES.md con versión, fuente, obligaciones y forma de acceso al código fuente cubierto por MPL cuando corresponda.

Compila Release x64 y Debug si corresponde, ejecuta batería pertinente, genera ejecutable/instalador existente y verifica instalación/update. No publicar si hay fallos críticos o regresiones de audio. Documenta nuevas opciones y limitaciones. Actualiza ROADMAP, HANDOFF, DECISIONS, ARCHITECTURE, TEST_REPORT, KNOWN_ISSUES y CHANGELOG según convenciones. En HANDOFF: hito activo, commit, tests, archivos, decisiones, bloqueos, siguiente paso concreto y últimas compilaciones válidas. No reemplazar documentación anterior.

## 21. Entregables y criterio de finalización

Entrega una pestaña real y usable integrada en OmniTube que pueda abrir una tablatura, reproducirla, mostrar cursor sincronizado con un medio, permitir practicar con AmpliTube cuando la configuración de audio lo permita, guardar asociaciones y trabajar offline con medios propios. Añade búsqueda autorizada y vídeo integrado con alternativas cuando no haya catálogo/clave. Documenta claramente las funciones efectivamente disponibles y las pendientes. No marques el módulo completo por tener una maqueta.

Informe final conciso: funcionalidades verificadas/parciales/pendientes; proveedores autorizados y no disponibles; versiones y licencias; capturas reales; pruebas de sincronización y rendimiento; comparación de audio y recursos; limitaciones hardware/red; versión, commit, instalador y estado de GitHub. Señala si falta validar coexistencia ASIO/YouTube o permisos de catálogo. No afirmes que has obtenido autorización ni que has ejecutado pruebas que no hiciste.

No dediques toda la sesión a investigar. Empieza por OT-00, prueba alphaTab y continúa hacia una implementación real. No releas todos los specs ni clones todas las referencias en cada turno. Usa los ejemplos y documentación correspondientes a la versión instalada, pruebas específicas y builds incrementales; conserva la batería completa para hitos de distribución. Si una fuente externa falla, sigue con el modo local. Prioriza un núcleo que funcione y no rompa OmniTube sobre añadir muchas opciones sin verificar.

**Comienza ahora. OmniTabs debe ser una pestaña más de OmniTube 5, no una aplicación independiente.**
