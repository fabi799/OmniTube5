# OMNITUBE 5 — CONTINUACIÓN DEL DESARROLLO TRAS V0.5.0

**Alcance:** evolución hacia v0.6.0 y v0.7.0. Este documento coordina las especificaciones existentes; no las sustituye. OmniTabs y las funciones de IA forman parte de OmniTube 5, no son aplicaciones independientes.

## 1. Contexto actual

La versión 0.5.0 de OmniTube 5 ha sido consolidada y publicada como pre-release de recuperación.

Punto de recuperación comunicado por la miniauditoría anterior:

- Repositorio privado: https://github.com/fabi799/OmniTube5
- Release: https://github.com/fabi799/OmniTube5/releases/tag/v0.5.0
- Commit: `e41d8627a2ab21a4e37f2ed28fa6d9a67b63168d`.
- Etiqueta anotada: `v0.5.0`.
- Rama de mantenimiento: `release/0.5`.
- 66/66 pruebas automatizadas aprobadas en Release.
- Sonda VST3 de AmpliTube 5 aprobada.
- Instalador mediante scripts y versión portable publicados.
- Copia de seguridad y recuperación verificadas según el informe anterior.
- Pendientes: pruebas físicas con UMC204HD y guitarra, escucha humana, pruebas de YouTube con red y ejecución completa de Debug (timeout previo).

Verifica estos datos contra los archivos locales y Git antes de asumir que siguen vigentes. Conserva intactos la etiqueta v0.5.0 y su punto de recuperación. No confundas una pre-release de recuperación con una versión completamente validada.

## 2. Recuperación del contexto

Consulta inicialmente, si existen:

- `AGENTS.md`.
- `HANDOFF.md`.
- `ROADMAP.md`.
- `DECISIONS.md`.
- `MINI_AUDIT_V0.5.0.md`.
- `BASELINE_V0.5.0.md`.
- `KNOWN_ISSUES.md`.
- `docs/specs/next/LEEME_ORDEN.md`.
- `docs/specs/next/00_LOCAL_FIRST.md`.

No releas innecesariamente todas las especificaciones anteriores. Consulta los índices y rangos de líneas disponibles. Comprueba qué funcionalidades ya están implementadas antes de comenzar nuevas tareas. Integra las especificaciones pendientes en ROADMAP.md, respetando dependencias y sin duplicar tareas existentes. Si falta un documento, localízalo o registra su ausencia, sin inventar su contenido.

Este documento coordina exclusivamente el alcance de v0.6.0 y v0.7.0; los documentos especializados conservan sus requisitos técnicos. Si detectas contradicciones, regístralas en DECISIONS.md y resuélvelas priorizando seguridad, datos del usuario y estabilidad del audio.

## 3. Protección del estado actual

Antes de realizar cambios:

- Comprueba `git status`, rama activa, remotos y commit actual. Verifica que `origin` corresponde al repositorio de OmniTube5.
- Verifica la existencia del punto de recuperación remoto sin modificarlo.
- Respeta los cambios locales del usuario: no los descartes ni los incluyas automáticamente en commits sin revisarlos.
- Realiza una copia de seguridad local de los datos del usuario mediante `scripts/backup-userdata.ps1 -Backup` si es compatible con el estado actual. Comprueba que se completó correctamente y registra su ubicación sin subir datos privados.
- Trabaja en `develop` o ramas independientes por funcionalidad, a partir de la base apropiada verificada.
- No modifiques directamente `release/0.5`.
- No sobrescribas la etiqueta `v0.5.0`, ni elimines su Release o artefactos.
- No utilices force push, reset destructivo ni clean destructivo sobre el trabajo del usuario.
- Conserva las funcionalidades existentes, incluyendo ASIO/WASAPI y AmpliTube.
- Registra las pruebas físicas que continúen pendientes. Si el usuario ya las realizó, recoge sus resultados; de lo contrario, no las des por aprobadas.
- Prueba las migraciones de datos sobre copias aisladas y documenta el procedimiento de recuperación antes de aplicarlas a datos reales.

Si encuentras un bloqueo crítico de estabilidad en la base actual, resuélvelo antes de ampliar el módulo afectado o documenta por qué debe aplazarse. No borres la base de recuperación.

## 4. Fase 1 — Consolidación de OmniTabs

**Documento principal:** `docs/specs/next/01_OMNITABS_CIERRE_SPEC.md`.

Comprueba qué requisitos se completaron durante el desarrollo anterior y la miniauditoría. No vuelvas a implementar funcionalidades que ya funcionan. Consulta también las secciones pertinentes de `OMNITABS_SPEC.md` y `OMNITABS_REFINEMENT_SPEC.md` cuando sea necesario.

Completa únicamente lo pendiente:

- Calidad de los instrumentos sintetizados y selección de SoundFonts.
- Mezclador individual, silenciado y solo de pistas, y volumen por instrumento.
- Importación masiva de archivos y bibliotecas de canciones.
- Importación de playlists y resolución de coincidencias mediante fuentes autorizadas.
- Asociación de tablaturas y grabaciones, diferenciando versiones de estudio y directo.
- Persistencia de configuraciones y puntos de sincronización por canción.
- Rendimiento con bibliotecas grandes, deduplicación y cancelación de importaciones.
- Corrección de errores de reproducción, navegación y recuperación.

Protege especialmente la sincronización que ya funciona. No confundas el mute de una pista MIDI con la eliminación de un instrumento de una grabación estéreo. La música externa y sus servicios se usarán conforme a sus permisos y condiciones; no eludas restricciones ni copies catálogos sin autorización. Mantén operativo el modo local si un proveedor externo falla.

**Aceptación:** prueba importación, reproducción, seek, loop, cambios de velocidad, mute/solo/volumen, recuperación de configuraciones, importación masiva repetida y coexistencia con el motor de audio. Compara la sincronización con el comportamiento previo. Registra pruebas reales y escucha humana pendiente por separado.

## 5. Fase 2 — Automatización de escenas

**Documento principal:** `docs/specs/next/02_SCENE_AUTOMATION_SPEC.md`.

Implementa la automatización de escenas y presets de AmpliTube vinculados a canciones y tablaturas. El usuario debe poder:

- Asociar varios sonidos a una canción.
- Seleccionar compases o posiciones temporales.
- Programar cambios automáticos de sonido.
- Modificar y eliminar automatizaciones.
- Activar o desactivar la automatización y recuperar el control manual.
- Recuperar configuraciones al volver a abrir una canción.

Evita bloqueos, silencios inesperados, clipping y cambios peligrosos de volumen. Investiga métodos seguros de preparación anticipada de estados VST3. No realices operaciones pesadas dentro del callback de audio ni supongas que un plugin permite cargar estados de forma segura desde cualquier hilo. Respeta las restricciones documentadas del host y del plugin.

Prueba cambios durante reproducción normal, pausa, seek, cambio de velocidad, bucles, repetición de compases, inicio en mitad de una canción, presets ausentes y cambio manual. Evita disparos duplicados o eventos que lleguen después de cancelar la reproducción. Conserva una vía de recuperación si falla la carga de un estado.

**Hito v0.6.0:** una vez completadas y verificadas las fases 1 y 2, prepara una candidata a publicación independiente. Registra lo comprobado, los errores pendientes y las verificaciones físicas necesarias. No declares estable una candidata con comprobaciones críticas pendientes.

## 6. Fase 3 — Infraestructura compartida de IA local

**Documento principal:** `docs/specs/next/00_LOCAL_FIRST.md`.

Implementa una infraestructura común para las futuras funcionalidades de inteligencia artificial, reutilizando la arquitectura actual de OmniTube en lugar de crear aplicaciones separadas.

### Hardware de destino

- Intel Core i5-14600K.
- NVIDIA RTX 5070 de 12 GB, arquitectura Blackwell.
- 32 GB de RAM.
- Windows 11 x64.
- Interfaz Behringer UMC204HD.
- Posible SSD SATA Samsung 860 EVO de 500 GB para proyectos y modelos.

Investiga y selecciona las versiones compatibles de CUDA, PyTorch, ONNX Runtime y demás dependencias necesarias. Verifica compatibilidad real con la GPU y sus controladores mediante una inferencia de prueba, no únicamente mediante detección de CUDA. No des por hecho que cualquier rueda precompilada funciona en Blackwell.

### Prioridades obligatorias

- Inferencia completamente local.
- Sin APIs de inteligencia artificial externas.
- Sin suscripciones adicionales ni envío de grabaciones, tablaturas privadas o datos personales.
- Aceleración mediante GPU cuando resulte beneficiosa.
- Alternativa mediante CPU cuando sea viable, con información honesta de sus limitaciones.
- Gestor de modelos descargables y opcionales.
- Caché compartida y versiones de modelos/dependencias fijadas.
- Descargas verificadas mediante hashes o firmas de fuentes confiables cuando estén disponibles; documenta procedencia y licencias.
- Cola acotada, progreso, cancelación, gestión de errores y liberación de recursos.
- Procesos auxiliares aislados del callback de audio, con cierre limpio y recuperación de fallos.
- Funcionamiento offline después de descargar los modelos y dependencias requeridos.
- Evitar que los modelos permanezcan cargados permanentemente cuando no se utilizan.

No instales múltiples entornos de IA redundantes. No descargues modelos innecesarios. No ejecutes scripts de terceros sin revisar su procedencia y contenido. Verifica por separado las licencias del código, los pesos y los recursos redistribuibles.

### Almacenamiento y portabilidad

Permite seleccionar una ubicación personalizada para los modelos, dependencias pesadas y cachés, incluyendo un SSD secundario. No presupongas una letra de unidad concreta. Utiliza rutas configurables y comprueba espacio libre, permisos, ausencia de la unidad y recuperación de descargas incompletas. Si el proyecto se traslada a otro SSD, evita rutas absolutas rígidas y documenta cómo regenerar el entorno.

No subas modelos pesados, entornos virtuales ni cachés a GitHub. No modifiques globalmente Windows, Python, CUDA ni los controladores gráficos sin autorización. Prefiere dependencias aisladas y reproducibles.

**Aceptación:** prueba una tarea mínima real con GPU y, cuando exista alternativa compatible, CPU; cancelación; cierre sin procesos huérfanos; falta de modelo; descarga corrupta; falta de espacio; recuperación tras error; ejecución offline. Mide los recursos del proceso auxiliar y del programa principal por separado.

## 7. Fase 4 — Separación local de instrumentos

**Documento principal:** `docs/specs/next/03_STEM_SEPARATION_LOCAL_SPEC.md`.

Investiga y evalúa los siguientes candidatos y otros mantenidos que encuentres:

- Demucs: https://github.com/facebookresearch/demucs
- HTDemucs de seis instrumentos (`htdemucs_6s`), como candidato con pista de guitarra.
- Ultimate Vocal Remover: https://github.com/Anjok07/ultimatevocalremovergui
- Python Audio Separator: https://github.com/nomadkaraoke/python-audio-separator
- Modelos RoFormer y variantes compatibles, comprobando la capacidad real de separar guitarra.
- Otros modelos locales mantenidos y compatibles.

Consulta documentación oficial, repositorios y licencias actuales. Descarga únicamente los candidatos útiles, y guarda las referencias de código en la ubicación de referencias existente excluida de Git. No selecciones automáticamente el primer modelo encontrado ni presupongas que los repositorios históricos están mantenidos o que sus pesos permiten redistribución.

### Comparación de candidatos

Realiza comparaciones reales con archivos locales autorizados y condiciones equivalentes:

- Calidad de separación y eliminación de guitarra.
- Artefactos sonoros y contaminación entre pistas.
- Tiempo de procesamiento y factor de tiempo real.
- Consumo máximo de VRAM y RAM.
- Compatibilidad efectiva con RTX 5070.
- Licencias del código y los pesos.
- Tamaño de modelos y facilidad de instalación.

Cuando dispongas de pistas de referencia, utiliza métricas objetivas apropiadas y documenta el conjunto de prueba. Si no existen referencias o no puedes escuchar el resultado, no inventes una valoración de calidad; deja la revisión auditiva humana pendiente. No presentes modelos de cuatro pistas como capaces de extraer guitarra individualmente si no lo soportan.

### Integración funcional

Permite separar archivos de audio locales en pistas independientes cuando el modelo lo soporte:

- Voz.
- Guitarra.
- Bajo.
- Batería.
- Piano.
- Otros instrumentos.

Integra las pistas resultantes en el mezclador de OmniTabs. Permite silenciar la guitarra original para que el usuario interprete esa parte utilizando AmpliTube. Conserva los archivos originales. Mantén la alineación temporal de las pistas, verifica duración y frecuencia de muestreo, y comprueba la sincronización con la tablatura, incluyendo seek y loop A-B.

No prometas separación perfecta ni ocultes artefactos generados por los modelos. No descargues ni extraigas audio de servicios que no lo autoricen; utiliza archivos locales a los que el usuario tenga acceso legítimo.

Implementa cola de procesamiento con progreso, cancelación, caché y gestión de errores. Evita resultados parciales visibles como completos. No permitas que la separación interfiera con el procesamiento de guitarra en tiempo real: comprueba la carga combinada, limita la concurrencia y ofrece la posibilidad de aplazar o pausar trabajos pesados cuando proceda.

**Hito v0.7.0:** prepara una candidata independiente cuando la infraestructura local y la separación estén implementadas y verificadas. Si falta una comprobación crítica, deja explícito el bloqueo y no marques la versión como estable.

## 8. Estrategia de rendimiento

Utiliza como referencia las mediciones comunicadas de la versión 0.5.0:

| Métrica | Referencia v0.5.0 |
|---|---:|
| CPU en reposo | 0,19 % |
| RAM privada | 159,75 MB |
| VRAM dedicada | 58,27 MB |
| Tiempo de arranque | 1606 ms |
| Pruebas automatizadas Release | 66 aprobadas |

Estas cifras proceden de las condiciones originales de medición (reposo de 5 s, Release x64); no son garantías universales ni mediciones independientes de este documento. Consulta BASELINE_V0.5.0.md y conserva metodología y unidades para las comparaciones. Amplía la duración de las muestras cuando sea útil, informando de los cambios en el procedimiento.

La incorporación de IA no debe provocar que los modelos permanezcan cargados permanentemente cuando no se utilizan. Prioriza mantener el consumo en reposo próximo al de la versión 0.5.0.

Registra por separado, cuando la atribución técnica lo permita:

- Consumo de OmniTube.
- Consumo de WebView2 y sus procesos asociados.
- Consumo de AmpliTube; si está alojado dentro del proceso principal, explica las limitaciones de atribución y usa escenarios comparables con/sin plugin.
- Consumo de los procesos auxiliares de IA.

Mide CPU, RAM privada, VRAM dedicada/compartida, tiempo de arranque, picos durante inferencia, liberación de recursos, dropouts/XRuns y latencia cuando sea medible. No inventes resultados ni sustituyas la latencia física por una estimación de búfer sin indicarlo.

No sacrifiques la estabilidad del motor de audio para acelerar la IA. No modifiques silenciosamente el búfer, frecuencia de muestreo o calidad de audio para obtener mejores benchmarks.

## 9. Uso eficiente de Antigravity Orchestrator

Utiliza Orchestrator de forma eficiente, con los mecanismos de planificación y delegación realmente disponibles en la instalación actual.

- Reserva el planificador para decisiones arquitectónicas y problemas complejos.
- Delega tareas rutinarias en los ejecutores cuando sea posible.
- Evita crear subagentes innecesarios y trabajos simultáneos sobre los mismos archivos.
- Evita investigaciones repetitivas.
- Consulta únicamente los documentos relevantes para cada fase.
- Reutiliza bibliotecas y componentes existentes cuando sus licencias y calidad lo permitan.
- Utiliza compilaciones incrementales.
- Ejecuta pruebas específicas después de cada modificación.
- Ejecuta la batería completa antes de consolidar una versión.
- Evita refactorizaciones ajenas a la tarea actual.
- No releas todos los repositorios de referencia de golpe ni cargues todos los documentos de futuras fases simultáneamente.

No consumas cuota generando explicaciones extensas que no aporten valor al desarrollo. Guarda el progreso a intervalos razonables; no dependas de conocer en tiempo real el porcentaje de cuota restante. Si la plataforma muestra avisos de límite, prioriza cerrar el hito actual, documentarlo y sincronizarlo de forma segura.

## 10. Continuidad y GitHub

Después de cada hito verificado:

- Actualiza `ROADMAP.md` con tareas, estados, dependencias y referencia al documento aplicable.
- Actualiza `HANDOFF.md` con estado actual, último commit, pruebas, bloqueos y siguiente acción concreta.
- Registra decisiones técnicas en `DECISIONS.md`.
- Actualiza `TEST_REPORT.md` y `CHANGELOG.md`.
- Revisa los archivos que se van a incluir y realiza un commit descriptivo.
- Sincroniza los cambios con el repositorio privado existente de GitHub, conforme a AGENTS.md y los permisos vigentes.

No esperes hasta el final de la sesión para guardar el progreso. Si se agota la cuota, debe ser posible continuar desde el último hito sin repetir investigaciones ni implementaciones.

No subas modelos pesados, entornos virtuales, grabaciones, bibliotecas musicales privadas, credenciales, recursos propietarios ni repositorios de referencia completos. No crees un nuevo repositorio para OmniTabs o la infraestructura de IA. Mantén excluidos los datos privados y las cachés. No alteres etiquetas anteriores ni hagas force push.

Si no hay conectividad o autorización para push, conserva el commit local y registra la sincronización pendiente sin afirmar que se realizó.

## 11. Límites de esta etapa

Todavía no implementes:

- Evaluación de interpretación tipo Rocksmith (`09_PLAYING_EVALUATION_LOCAL_SPEC.md`).
- Generación automática de tablaturas (`10_AUDIO_TO_TAB_LOCAL_SPEC.md`).
- Entrenamiento adaptativo (`12_ADAPTIVE_PRACTICE_LOCAL_SPEC.md`).
- Ampliaciones avanzadas del looper (`11_MULTITRACK_LOOPER_SPEC.md`).

Estas funcionalidades tienen sus propias especificaciones y se realizarán posteriormente. No las elimines del roadmap.

Tampoco repitas la auditoría exhaustiva de toda la aplicación después de cada cambio. Las especificaciones 04–08 de auditoría, rendimiento, estabilidad, publicación y uso real siguen vigentes para la etapa de estabilización; consulta sus partes pertinentes para las verificaciones de cada hito, sin dar esa etapa completa por realizada. Realiza pruebas de regresión proporcionadas al alcance de las modificaciones.

## 12. Criterios de publicación

Prepara las versiones 0.6.0 y 0.7.0 como hitos independientes si se completan sus funcionalidades correspondientes.

Antes de preparar cada Release:

1. Compila en Release x64 y ejecuta la batería de pruebas pertinente. Revisa las advertencias relevantes y registra cualquier prueba omitida, fallida o bloqueada.
2. Comprueba las regresiones, especialmente ASIO/WASAPI, VST3, afinador, grabación, OmniTabs y recuperación de sesiones.
3. Genera los paquetes correspondientes a partir del commit que se etiquetará. Verifica su integridad con SHA-256 y su correspondencia con el código.
4. Comprueba instalación, actualización, preservación de datos del usuario y recuperación en un entorno aislado. No presupongas que una versión antigua entiende los formatos nuevos de datos: respalda y prueba restauración/migración.
5. Documenta las pruebas físicas pendientes con el procedimiento para realizarlas. No declares estable una versión que todavía tenga comprobaciones críticas pendientes.
6. Respeta las licencias de redistribución, la visibilidad privada y el protocolo de autorización de publicación existente. No reutilices la autorización específica de v0.5.0 para publicar versiones nuevas sin el permiso que corresponda.
7. Mantén la posibilidad de regresar a v0.5.0 utilizando sus artefactos y copias de datos compatibles.

Las candidatas pueden prepararse localmente y registrarse en Git. La publicación y promoción a estable deberán seguir el protocolo vigente; no actives actualizaciones automáticas hacia una candidata no validada.

## 13. Instrucción final

Comienza comprobando el estado actual de OmniTube 5 y continúa directamente con la primera fase pendiente.

No te limites a presentar un plan. Investiga, implementa, compila, prueba, mide, corrige y sincroniza los avances. Trabaja de forma progresiva, priorizando funcionalidades reales, inteligencia artificial local, estabilidad, calidad de sonido, rendimiento y facilidad de recuperación.

Si encuentras un bloqueo, documéntalo y continúa con las tareas independientes que puedan completarse. No inventes mediciones, fuentes, funcionalidades o pruebas superadas. No declares terminado un módulo porque exista su interfaz o porque compile.

Al cerrar cada hito, entrega un resumen breve de los cambios, pruebas realizadas, mediciones, commit, estado remoto, artefactos, limitaciones, decisiones pendientes y siguiente paso. Actualiza la documentación de continuidad antes de dar el hito por finalizado.

El objetivo de esta etapa es avanzar desde la versión 0.5.0 hacia una versión 0.7.0 que incorpore OmniTabs perfeccionado, automatización de presets y separación de instrumentos mediante inteligencia artificial local, manteniendo la versión anterior como recuperación segura.

Comienza ahora por la primera fase pendiente. No inicies las fases posteriores fuera de este alcance.
