# OMNITUBE 5 — MINIAUDITORÍA Y PUBLICACIÓN DE LA VERSIÓN 0.5.0

## 1. Objetivo

Antes de comenzar la implementación de nuevas funcionalidades avanzadas, consolida el estado actual de OmniTube 5 como versión 0.5.0.

Realiza una miniauditoría técnica, funcional, visual y de rendimiento para detectar y corregir problemas existentes. El objetivo es disponer de una versión funcional, recuperable y suficientemente estable antes de incorporar nuevos módulos de inteligencia artificial local y herramientas avanzadas.

No quiero una auditoría exhaustiva que consuma innecesariamente toda la cuota. Prioriza problemas reales, medibles y relevantes. No amplíes el alcance con nuevas funcionalidades ni comiences todavía las especificaciones de `docs/specs/next/`.

## 2. Revisión inicial y protección del estado actual

Consulta, si existen:

- `AGENTS.md`.
- `PROJECT_SPEC.md`.
- `REDESIGN_SPEC.md`.
- `OMNITABS_SPEC.md`.
- `OMNITABS_REFINEMENT_SPEC.md`.
- `ROADMAP.md`.
- `HANDOFF.md`.
- `DECISIONS.md`.
- Documentación técnica existente.

Comprueba el estado de Git, la arquitectura actual, las funcionalidades implementadas y los problemas conocidos. No releas innecesariamente toda la documentación: utiliza índices y consulta las secciones pertinentes.

Antes de modificar código, registra el commit de partida, revisa los cambios sin confirmar y conserva un punto de recuperación local de los archivos legítimos del proyecto. No sobrescribas, descartes ni incluyas automáticamente cambios ajenos, secretos o datos personales. Si existen cambios no confirmados, consérvalos de forma segura y documenta su relación con la versión funcional actual. No uses `git reset --hard`, `git clean -fdx` ni force push.

Comprueba si ya existe la etiqueta `v0.5.0`, local o remota. Si existe, no la muevas ni sobrescribas: verifica su contenido y documenta cualquier conflicto de versión antes de publicar.

## 3. Miniauditoría funcional

Comprueba las funcionalidades actualmente disponibles:

- Inicio y cierre de la aplicación.
- Motor de audio, ASIO y WASAPI.
- Selección de dispositivos.
- Integración de AmpliTube 5.
- Carga y recuperación de plugins VST3.
- Guardado de presets y escenas.
- Afinador y metrónomo.
- Herramientas de práctica y backing tracks.
- Grabaciones y Tone Lab.
- Perfiles de guitarra y herramientas de teoría musical.
- OmniTabs e importación de Guitar Pro.
- Reproducción de tablaturas y sincronización de canciones.
- Calidad del sonido sintetizado.
- Mezclador individual, mute, solo y volumen por instrumento.
- Importación de bibliotecas.
- Persistencia de configuraciones.
- Sistema de actualizaciones.

Clasifica cada funcionalidad:

| Estado | Significado |
|---|---|
| VERIFIED | Implementada y comprobada mediante evidencia reproducible. |
| IMPLEMENTED | Implementada, pero no completamente validada. |
| PARTIAL | Parcialmente implementada. |
| BROKEN | Presenta errores. |
| PENDING | Pendiente de implementación. |
| BLOCKED | No puede comprobarse actualmente. |

Registra la prueba, evidencia, resultado y limitaciones para cada función. No marques funcionalidades como verificadas únicamente porque existe un botón o porque el código compila. No conviertas funcionalidades pendientes en nuevas tareas de implementación para esta versión; déjalas documentadas.

## 4. Miniauditoría del código

Revisa especialmente:

- Errores potenciales y excepciones no controladas.
- Fugas de memoria y recursos que no se liberan.
- Código duplicado relevante.
- Condiciones de carrera y problemas de concurrencia.
- Bloqueos del hilo principal.
- Operaciones inseguras en el hilo de audio (bloqueos, E/S, asignaciones evitables, red y trabajo gráfico).
- Temporizadores innecesarios.
- Procesos que permanecen activos al cerrar.
- Archivos temporales acumulados.
- Gestión de errores, configuraciones y rutas incorrectas.
- Dependencias innecesarias.
- Funcionalidades aparentemente implementadas que realmente no funcionan.

Corrige los problemas críticos y las mejoras sencillas de alto impacto. No realices una reestructuración completa de la arquitectura ni refactorizaciones masivas. Realiza cambios pequeños, reversibles y acompañados de pruebas de regresión.

## 5. Miniauditoría de rendimiento

Realiza mediciones reales del consumo de recursos de OmniTube 5.

Equipo objetivo:

- Intel Core i5-14600K.
- NVIDIA RTX 5070 de 12 GB.
- 32 GB DDR4.
- Windows 11 x64.
- Behringer UMC204HD.
- Monitor QHD de 170 Hz.

Mide, cuando exista instrumentación adecuada:

- CPU media y máxima (indica si se normaliza al conjunto de procesadores lógicos).
- RAM utilizada (working set y memoria privada, si es posible).
- GPU y VRAM dedicada y compartida, cuando puedan atribuirse al proceso.
- Tiempo de arranque y cierre.
- Tiempo de carga de plugins y tablaturas.
- Tiempo de cambio entre módulos.
- Latencia de audio; distingue latencia calculada o declarada por el driver de latencia física medida mediante loopback.
- Dropouts y XRuns, cuando puedan medirse.
- Uso de disco y actividad innecesaria en segundo plano.

Escenarios:

1. Aplicación recién iniciada.
2. Aplicación en reposo.
3. Aplicación minimizada.
4. Motor de audio activo sin plugins.
5. AmpliTube 5 activo, si está disponible.
6. OmniTabs reproduciendo una tablatura.
7. OmniTabs reproduciendo una canción sincronizada.
8. Tone Lab realizando análisis.
9. Grabación de audio.
10. Uso combinado de AmpliTube y OmniTabs.

Diferencia el consumo propio de OmniTube del consumo de plugins y procesos auxiliares cuando sea técnicamente posible. Si el plugin está alojado en el mismo proceso, compara escenarios equivalentes con y sin plugin y explica que la diferencia no es una atribución exacta. Incluye los procesos hijos de WebView2 y otros auxiliares sin contar dos veces sus recursos.

Mantén las mismas condiciones antes y después: configuración Release, dispositivo, frecuencia de muestreo, búfer, archivos de prueba, resolución, estado del plugin, duración de muestreo y plan de energía. Registra herramientas, intervalos, repeticiones, fecha y equipo efectivo de prueba. Utiliza ventanas breves y representativas; reserva las pruebas de varias horas para la fase posterior.

Registra los resultados en `BASELINE_V0.5.0.md` para comparar las futuras versiones con IA local. Conserva tanto las mediciones iniciales como las finales. No inventes mediciones ni utilices estimaciones como resultados reales. Si no puedes medir algo, indica `NO MEDIDO` y el motivo.

## 6. Optimización ligera

Aplica optimizaciones seguras que no comprometan la estabilidad:

- Reducir repintados innecesarios.
- Reducir actividad gráfica cuando la ventana esté minimizada.
- Suspender visualizaciones de módulos ocultos.
- Liberar recursos no utilizados.
- Eliminar temporizadores redundantes.
- Optimizar la carga de archivos y el tiempo de arranque.
- Evitar bloqueos durante operaciones de disco.
- Reducir consumo innecesario de CPU, RAM y VRAM.
- Mejorar el cierre de procesos auxiliares.
- Optimizar WebView2 y alphaTab si están presentes.

No interrumpas el procesamiento de audio al minimizar la aplicación. No reduzcas la calidad del sonido ni la precisión del afinador para conseguir mejores cifras de rendimiento. No aumentes automáticamente el búfer de audio para ocultar problemas de procesamiento. No modifiques la sincronización de OmniTabs sin una regresión reproducible y pruebas que justifiquen el cambio.

## 7. Miniauditoría del afinador

Realiza una batería breve de pruebas utilizando señales sintéticas conocidas:

- Frecuencias correspondientes a las seis cuerdas de guitarra.
- Desviaciones de afinación de ±1, ±5 y ±10 cents.
- Sensibilidad a señales débiles.
- Detección con armónicos.
- Detección con ruido moderado.
- Tiempo de estabilización.
- Afinaciones alternativas.

Genera las frecuencias objetivo usando `f = f_ref * 2^(cents/1200)` y compara la frecuencia estimada con la verdadera mediante `error_cents = 1200 * log2(f_est / f_true)`. Usa la referencia de afinación configurada, habitualmente A4 = 440 Hz. Prueba el algoritmo real de producción, no una implementación paralela creada solo para pasar los tests.

Registra el error absoluto medio, máximo, condiciones de prueba y fallos de detección. Distingue la precisión numérica con señales sintéticas de la precisión real utilizando una guitarra física. No atribuyas al afinador una precisión que no hayas comprobado.

## 8. Miniauditoría de OmniTabs

Presta especial atención a esta funcionalidad porque es una de las incorporaciones más recientes.

Comprueba:

- Importación de archivos Guitar Pro.
- Renderizado de tablaturas.
- Sincronización y desplazamiento automático.
- Reproducción MIDI y bancos de sonidos.
- Calidad de los instrumentos, sin confundir comprobaciones objetivas con valoraciones auditivas no realizadas.
- Silenciado individual, solo y control de volumen por pista.
- Control de velocidad y bucles A-B.
- Importación masiva y detección de duplicados.
- Persistencia de la biblioteca y recuperación de canciones.
- Integración simultánea con AmpliTube.
- Gestión de errores de proveedores externos.

Comprueba que cambiar de canción, realizar búsquedas o importar archivos no bloquee el motor de audio. Conserva la sincronización que actualmente funciona correctamente.

Distingue reproducción sintetizada multipista de grabaciones estéreo o vídeos externos: el mute de una pista MIDI no elimina un instrumento de una grabación estéreo. No presentes una limitación inherente a la fuente como un fallo del mezclador.

Utiliza archivos de prueba propios o con permisos adecuados. No redistribuyas tablaturas, canciones, bancos de sonido ni recursos externos sin autorización.

## 9. Miniauditoría visual y de usabilidad

Ejecuta la aplicación y revisa sus módulos. Comprueba:

- Elementos desalineados, textos recortados y controles superpuestos.
- Problemas de contraste e inconsistencias visuales.
- Botones que no responden y navegación confusa.
- Problemas al redimensionar y escalado DPI de Windows.
- Estados vacíos y mensajes de error.

Prioriza las resoluciones 1920 × 1080 y 2560 × 1440. Realiza capturas cuando sea posible. Corrige defectos visuales evidentes, pero no comiences otro rediseño completo. Si no puedes inspeccionar visualmente las capturas, deja la revisión manual pendiente. No subas capturas con información personal.

## 10. Pruebas rápidas de estabilidad

Realiza pruebas automatizadas y manuales cuando sea posible:

- Aperturas y cierres repetidos.
- Cambio rápido entre módulos.
- Carga y descarga repetida de canciones.
- Cambios de presets.
- Carga y cierre de plugins.
- Reproducción prolongada dentro del alcance de esta miniauditoría.
- Minimización y restauración.
- Recuperación de configuraciones.
- Archivos inexistentes o dañados.
- Ausencia de dispositivos de audio.
- Cierre inesperado y recuperación.

Comprueba que no se produzca un crecimiento sostenido e injustificado de la memoria. Diferencia cachés reutilizables de posibles fugas; comprueba el comportamiento tras repetir ciclos y liberar recursos.

No realices pruebas destructivas sobre mis datos personales. Utiliza perfiles y directorios temporales para las pruebas. No cierres forzosamente sesiones reales de trabajo del usuario ni sobrescribas configuraciones de audio personales.

La auditoría intensiva de varias horas se realizará posteriormente mediante las especificaciones avanzadas.

## 11. Seguridad y licencias

Realiza una revisión básica de:

- Credenciales incluidas accidentalmente en el código o archivos a publicar.
- Tokens de GitHub y claves de APIs.
- Dependencias vulnerables conocidas.
- Permisos innecesarios.
- Integridad y autenticidad de los paquetes de actualización.
- Licencias de bibliotecas externas y SoundFonts.
- Recursos propietarios y protección de datos locales.

No subas archivos personales ni recursos propietarios de terceros. No muestres valores de secretos en logs o informes. No modifiques la visibilidad de los repositorios.

Si una dependencia o recurso tiene una licencia incompatible con la distribución prevista, documenta el problema y corrígelo antes de publicar los binarios afectados. Comprueba también las obligaciones de atribución y distribución de código aplicables.

No describas un hash SHA-256 como sustituto de una firma digital: el hash permite verificar integridad frente a un valor fiable, pero no autentica por sí solo el origen. Respeta el mecanismo de firma y publicación existente; no debilites sus verificaciones.

## 12. Copia de seguridad de datos

Identifica las rutas de almacenamiento utilizadas por OmniTube. Comprueba cómo respaldar y recuperar:

- Presets y escenas.
- Perfiles de guitarra.
- Configuraciones y preferencias.
- Bibliotecas musicales, tablaturas y puntos de sincronización.
- Grabaciones.
- Bancos de sonidos.
- Historial de práctica.

Genera o documenta un procedimiento sencillo de copia de seguridad local. Si hay una base SQLite, utiliza una copia consistente mediante el mecanismo de backup apropiado o con la aplicación cerrada correctamente; ten en cuenta archivos WAL y datos relacionados.

Registra la versión del esquema de almacenamiento y verifica la restauración en un perfil temporal. No sustituyas automáticamente los datos reales del usuario. Comprueba que reinstalar la versión 0.5.0 no elimina los datos del usuario y documenta las posibles incompatibilidades futuras de formatos de almacenamiento.

Conserva una copia de datos compatible con v0.5.0 antes de que versiones futuras ejecuten migraciones. Restaurar el ejecutable antiguo no garantiza que pueda leer una base de datos migrada por una versión nueva.

No subas mis datos personales a GitHub.

## 13. Compilación y pruebas finales

Después de corregir los problemas detectados:

- Compila en Debug x64, cuando esté soportado.
- Compila en Release x64.
- Ejecuta todas las pruebas automatizadas disponibles.
- Corrige los errores de compilación y revisa las advertencias relevantes.
- Ejecuta la aplicación compilada.
- Comprueba que las funcionalidades existentes siguen operativas.
- Genera el instalador.
- Comprueba el funcionamiento del instalador en un entorno de prueba seguro, sin sustituir la instalación de uso diario sin necesidad.
- Verifica la versión mostrada dentro de la aplicación y la versión de los paquetes.

Establece la versión como 0.5.0. Conserva el método actual de compilación y empaquetado. Documenta las herramientas y dependencias con versiones fijadas o información suficiente para reproducir la compilación.

No afirmes que las pruebas físicas de guitarra, interfaz de audio o AmpliTube han sido superadas si no has podido realizarlas. Indica qué verificaciones requieren intervención del usuario.

## 14. Publicación y punto de recuperación en GitHub

Utiliza el repositorio existente de OmniTube 5. No crees otro repositorio innecesariamente. Antes de hacer push, verifica que `origin` corresponde a OmniTube 5 y comprueba su visibilidad y el protocolo vigente de distribución. No cambies la visibilidad ni publiques información privada.

Realiza:

- Commit descriptivo del estado consolidado, incluyendo documentación y archivos legítimos necesarios para reproducir la compilación.
- Push a GitHub.
- Etiqueta Git anotada `v0.5.0` en el commit final verificado.
- Rama de mantenimiento `release/0.5` apuntando inicialmente al mismo commit.
- Verificación de la etiqueta, rama y commit remotos.
- GitHub Release correspondiente, si procede conforme a los criterios indicados abajo.

Ejemplo orientativo, solo después de comprobar el estado de Git y que las referencias no existen:

```bash
git tag -a v0.5.0 -m "OmniTube 5 v0.5.0 - recovery baseline" <COMMIT_VERIFICADO>
git branch release/0.5 <COMMIT_VERIFICADO>
git push origin release/0.5
git push origin refs/tags/v0.5.0
git ls-remote origin refs/heads/release/0.5 refs/tags/v0.5.0 "refs/tags/v0.5.0^{}"
```

Sustituye `<COMMIT_VERIFICADO>` por el SHA real; no ejecutes literalmente ese marcador. Adapta los comandos a la política de ramas del repositorio. No sobrescribas etiquetas ni versiones anteriores.

Incluye en la Release:

- Instalador `Setup.exe` (o el nombre real del instalador existente).
- Versión portable, si está soportada.
- Código fuente correspondiente a la etiqueta, mediante los archivos que genera GitHub o el procedimiento existente.
- Notas de versión y funcionalidades disponibles.
- Requisitos del sistema y problemas conocidos.
- Hashes SHA-256 de los archivos publicados, por ejemplo `SHA256SUMS.txt`.

Comprueba que los binarios corresponden exactamente al código de la versión etiquetada. Si el versionado incorpora el SHA de Git, verifícalo. Genera o verifica los artefactos desde el commit final, sin depender de modificaciones locales no registradas. Descarga y comprueba al menos el instalador publicado y su hash, si tienes acceso.

### Criterios de publicación

Te autorizo expresamente a publicar v0.5.0 si supera las verificaciones críticas:

- Compilación Release correcta y pruebas automatizadas relevantes aprobadas.
- Arranque, cierre y funciones críticas disponibles sin regresiones graves detectadas.
- Sin riesgo conocido de pérdida de datos, fallos críticos de audio, distribución no autorizada ni problemas graves de seguridad.
- Instalador generado y verificado de forma segura.
- Copia de seguridad y procedimiento de recuperación documentados.
- Código, etiqueta y binarios coherentes y disponibles según el acceso previsto.

Si faltan pruebas físicas, documenta el alcance exacto de la validación. Si esas pruebas son imprescindibles para verificar una función crítica, no la declares estable sin verificarlas.

Si existen errores graves o faltan verificaciones críticas, conserva el punto de recuperación en GitHub y utiliza, si es seguro, una Release preliminar claramente identificada. No distribuyas binarios inseguros ni habilites su instalación automática. Si existe un problema de seguridad o licencias que impide subir archivos, no los publiques siquiera como preliminares.

Si GitHub no está disponible, conserva el commit, la etiqueta local y los artefactos legítimos; registra lo pendiente sin afirmar que están publicados. Mantén la visibilidad privada del repositorio salvo que exista una autorización previa para otro mecanismo de distribución. No incluyas tokens privados en el ejecutable ni en el instalador.

## 15. Documentación

Actualiza, sin sobrescribir el historial existente:

- `ROADMAP.md`.
- `HANDOFF.md`.
- `CHANGELOG.md`.
- `TEST_REPORT.md`.
- `KNOWN_ISSUES.md`.
- `THIRD_PARTY_LICENSES.md`.
- `DECISIONS.md`, cuando corresponda.

Crea:

- `BASELINE_V0.5.0.md`: mediciones de referencia, condiciones y resultados antes/después.
- `MINI_AUDIT_V0.5.0.md`: informe de auditoría.
- `RECOVERY_V0.5.0.md`: procedimiento de recuperación.

El informe de auditoría debe contener funcionalidades comprobadas, problemas detectados, corregidos y pendientes, pruebas realizadas, resultados, limitaciones y riesgos futuros. Incluye una tabla comparativa de rendimiento:

| Escenario | Métrica | Antes | Después | Diferencia | Método y limitaciones |
|---|---|---|---|---|---|
| Por completar | Por completar | NO MEDIDO | NO MEDIDO | — | Sustituir solo con mediciones reales |

El procedimiento de recuperación debe incluir:

1. Enlace al repositorio y a la Release; SHA exacto y etiqueta.
2. Descarga del instalador y verificación de SHA-256.
3. Copia de seguridad de los datos actuales antes de reinstalar.
4. Restauración de la versión de datos compatible, si es necesaria y autorizada.
5. Instalación de la v0.5.0 sin destruir datos ni activar inmediatamente una actualización incompatible.
6. Recuperación del código fuente en una carpeta o rama separada, sin alterar el trabajo posterior.
7. Compilación reproducible y comprobaciones básicas tras restaurar.

Por ejemplo, para inspeccionar o compilar el código de la etiqueta sin modificar el directorio de trabajo principal, considera `git worktree add --detach ../OmniTube5-v0.5.0 v0.5.0` si el repositorio y la ruta lo permiten. Documenta las rutas y comandos reales del proyecto.

## 16. Preparación del desarrollo futuro

Una vez consolidada la versión 0.5.0:

- Conserva intacta su etiqueta Git.
- Continúa el desarrollo posterior en `develop` o ramas independientes por funcionalidad.
- No implementes nuevas funcionalidades directamente en `release/0.5`.
- Mantén la posibilidad de recuperar la versión anterior.
- Documenta las futuras migraciones de datos.
- No utilices operaciones destructivas de Git.
- Mantén las especificaciones de inteligencia artificial local preparadas para la siguiente etapa.

No comiences todavía separación de instrumentos, generación automática de tablaturas, evaluación tipo Rocksmith u otras funcionalidades avanzadas. Primero finaliza este punto de recuperación y entrega el informe; detén esta tarea ahí.

Optimiza el consumo de tokens: consulta únicamente secciones relevantes, realiza cambios acotados, utiliza compilaciones incrementales y pruebas específicas durante el trabajo, y ejecuta la batería completa antes de cerrar. Registra los hitos en HANDOFF.md para poder cambiar de agente o continuar en otra sesión.

## 17. Informe final obligatorio

Al finalizar, proporciona:

1. Versión publicada o estado real de publicación.
2. Commit exacto y etiqueta.
3. Enlace al repositorio.
4. Enlace a la Release, si existe.
5. Estado de compilación y del instalador.
6. Número de pruebas aprobadas, fallidas y omitidas.
7. Funcionalidades verificadas.
8. Problemas encontrados y corregidos.
9. Consumo real de CPU, RAM, GPU y VRAM.
10. Tiempo de arranque.
11. Resultados de precisión del afinador.
12. Problemas pendientes y pruebas físicas no realizadas.
13. Procedimiento para recuperar la versión y los datos compatibles.
14. Recomendaciones para la siguiente fase.

No te limites a presentar un plan. Realiza la miniauditoría, aplica las correcciones pertinentes, ejecuta las pruebas, mide el rendimiento, genera los binarios y consolida la versión 0.5.0 en GitHub según los criterios anteriores.

Prioriza estabilidad, eficiencia, resultados verificables y recuperación segura de la aplicación. Si hay bloqueos, documenta las causas y completa las tareas independientes que sean posibles; no inventes resultados ni declares una publicación que no se haya verificado.
