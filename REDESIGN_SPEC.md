# OMNITUBE 5 — REDISEÑO PROFESIONAL, EXPERIENCIA DE USUARIO Y OPTIMIZACIÓN VISUAL

## 1. Objetivo principal

Quiero que realices una revisión profunda y un rediseño profesional de la aplicación existente OmniTube 5.

Actualmente, la aplicación tiene una apariencia demasiado genérica, transmite la sensación de haber sido diseñada por inteligencia artificial y su distribución resulta poco intuitiva.

Quiero transformarla en una estación de trabajo musical de escritorio profesional, atractiva, intuitiva, compacta, coherente y agradable de utilizar diariamente.

No quiero que simplemente cambies algunos colores, tamaños o iconos. Quiero una mejora integral de la experiencia de usuario, la identidad visual y la organización de las herramientas.

Debes trabajar sobre el proyecto existente, conservar sus funcionalidades y evitar reconstruir innecesariamente la aplicación.

## 2. Contexto y continuidad del proyecto

Antes de realizar cambios:

- Lee AGENTS.md.
- Consulta HANDOFF.md.
- Revisa ROADMAP.md.
- Consulta DECISIONS.md y ARCHITECTURE.md si existen.
- Consulta las secciones pertinentes de PROJECT_SPEC.md.
- Comprueba el estado actual de Git.
- Identifica la última versión estable.
- Revisa las funcionalidades realmente implementadas.
- Comprueba los problemas conocidos.
- Identifica la arquitectura y el framework gráfico utilizados actualmente.

No sobrescribas la documentación existente ni pierdas el historial del proyecto.

Conserva un punto de recuperación antes de comenzar el rediseño.

Mantén el repositorio de GitHub existente y utiliza una rama de desarrollo apropiada.

## 3. Investigación obligatoria en Internet

Tienes autorización para investigar en Google, Google Imágenes, GitHub, páginas oficiales, documentación técnica, vídeos, foros y otros recursos públicos.

Quiero que investigues cómo están diseñadas las aplicaciones musicales profesionales antes de decidir cómo rediseñar OmniTube 5.

No dependas exclusivamente de tus conocimientos previos.

Busca capturas reales, diseños actuales, opiniones de usuarios, demostraciones y ejemplos de interfaces funcionales.

Si no tienes acceso a un navegador o buscador, documenta esa limitación y utiliza las referencias locales disponibles. No inventes investigaciones ni fuentes.

### 3.1. Aplicaciones musicales de referencia

Investiga especialmente:

- AmpliTube 5.
- Neural DSP.
- Guitar Rig 7.
- TONEX.
- Helix Native.
- BIAS FX.
- Fender Tone.
- REAPER.
- Ableton Live.
- Studio One.
- Cubase.
- Bitwig Studio.
- FL Studio.
- FabFilter.
- iZotope Ozone.
- Peterson StroboSoft.
- Universal Audio Console.
- Focusrite Control.
- RME TotalMix FX.

También puedes investigar aplicaciones de escritorio profesionales que destaquen por su organización visual:

- Blender.
- Visual Studio Code.
- DaVinci Resolve.
- Qt Creator.
- Affinity Photo.

Estas referencias son orientativas. Busca otras alternativas si encuentras mejores soluciones.

### 3.2. Aspectos que debes investigar

Analiza:

- Distribución de herramientas.
- Organización de controles.
- Navegación entre módulos.
- Paletas de colores.
- Tipografías.
- Iconografía.
- Jerarquía visual.
- Medidores de señal.
- Controles de volumen.
- Gestión de presets.
- Representación de cadenas de efectos.
- Afinadores profesionales.
- Visualización de formas de onda.
- Analizadores de espectro.
- Bibliotecas musicales.
- Barras de transporte.
- Paneles acoplables.
- Menús contextuales.
- Atajos de teclado.
- Densidad de información.
- Aprovechamiento del espacio.
- Accesibilidad.
- Escalado de interfaz.
- Comportamiento al redimensionar ventanas.

Investiga también opiniones de usuarios sobre las ventajas y problemas de usabilidad de estas aplicaciones.

Busca proyectos de código abierto que puedan aportar componentes gráficos, controles musicales, sistemas de navegación o ejemplos de implementación útiles.

Prioriza componentes compatibles con el framework actual de OmniTube 5.

No introduzcas dependencias pesadas únicamente para cambiar la apariencia.

### 3.3. Identidad propia

Puedes inspirarte en las aplicaciones investigadas, pero no copies literalmente sus interfaces, logotipos, recursos gráficos propietarios ni elementos protegidos.

OmniTube 5 debe tener una identidad visual propia.

Documenta las referencias seleccionadas y explica brevemente qué principios has aprovechado de cada una.

## 4. Auditoría de la interfaz actual

Antes de modificar la aplicación, realiza una auditoría real de su interfaz.

Ejecuta la versión actual si es posible y captura sus pantallas.

Identifica:

- Problemas de jerarquía visual.
- Problemas de navegación.
- Controles mal distribuidos.
- Acciones que requieren demasiados clics.
- Espacios desperdiciados.
- Elementos excesivamente grandes.
- Inconsistencias entre módulos.
- Problemas de contraste.
- Textos innecesarios.
- Problemas de escalado.
- Elementos desalineados.
- Controles difíciles de comprender.
- Funcionalidades importantes demasiado escondidas.
- Elementos que aparentan ser funcionales pero no lo son.
- Problemas de rendimiento gráfico.

Documenta los principales problemas detectados.

No te detengas después de presentar la auditoría. Utilízala para comenzar directamente el rediseño.

## 5. Eliminar la estética genérica de inteligencia artificial

Quiero eliminar los patrones visuales habituales de las interfaces generadas por IA.

Evita especialmente:

- Tarjetas grandes innecesarias.
- Exceso de bordes redondeados.
- Botones con forma de píldora.
- Degradados decorativos.
- Efectos de cristal o glassmorphism.
- Sombras exageradas.
- Colores excesivamente saturados.
- Brillos de neón.
- Iconos gigantes.
- Exceso de badges.
- Márgenes desproporcionados.
- Grandes espacios vacíos.
- Encabezados gigantes.
- Textos promocionales dentro de la aplicación.
- Repetición innecesaria del nombre OmniTube 5.
- Paneles que parecen una página web.
- Diseños que recuerdan a dashboards empresariales genéricos.
- Interfaces pensadas para dispositivos móviles.
- Animaciones puramente decorativas.
- Gráficos ficticios.
- Métricas que no aportan utilidad.

No confundas diseño minimalista con desperdiciar espacio.

Tampoco confundas diseño profesional con utilizar indiscriminadamente una paleta oscura.

Quiero una aplicación de escritorio real, no una landing page ni una demostración conceptual.

## 6. Dirección visual y libertad creativa

Estudia al menos tres posibles direcciones visuales:

### Propuesta A: estudio musical profesional

Inspirada en Neural DSP, AmpliTube y TONEX.

Características:

- Controles musicales atractivos.
- Identidad visual sólida.
- Gran protagonismo de las herramientas de guitarra.
- Medidores y controles físicos estilizados.
- Apariencia de equipamiento musical profesional.

### Propuesta B: estación de trabajo técnica

Inspirada en REAPER, Ableton Live, Bitwig y DaVinci Resolve.

Características:

- Alta densidad de información.
- Paneles organizados.
- Controles compactos.
- Barras de herramientas funcionales.
- Flujos de trabajo rápidos.
- Navegación estable.

### Propuesta C: instrumentación profesional minimalista

Inspirada en FabFilter, iZotope y aplicaciones de análisis de audio.

Características:

- Jerarquía visual muy clara.
- Excelente legibilidad.
- Gráficos técnicos precisos.
- Controles discretos.
- Uso inteligente del color.
- Interfaz limpia sin decoración innecesaria.

Compara las propuestas y selecciona la que mejor encaje con OmniTube 5.

Puedes combinar elementos de las tres si el resultado mantiene una identidad coherente.

No tienes que solicitarme aprobación para cada decisión estética.

Tienes libertad creativa para mejorar la distribución, los colores, la navegación y los controles, siempre que conserves las funcionalidades.

## 7. Paleta cromática orientativa

La dirección Slate & Copper puede utilizarse como punto de partida:

| Elemento | Color orientativo |
|---|---|
| Fondo principal | #181A1B |
| Paneles | #232627 |
| Barra de herramientas | #2D3031 |
| Controles elevados | #35393A |
| Separadores | #3C4142 |
| Texto principal | #E1E3DF |
| Texto secundario | #A0A7A5 |
| Acento cobre | #C18B59 |
| Selección | #504236 |
| Estado correcto | #86A878 |
| Advertencia | #D4B16A |
| Error y clipping | #C46D65 |
| Información técnica | #7296B1 |

Esta paleta no es obligatoria.

Si durante la investigación encuentras una combinación más atractiva, profesional y legible, puedes sustituirla completamente.

Utiliza el color de acento con moderación.

Reserva el verde, amarillo y rojo principalmente para estados que tengan significado real.

No dependas únicamente del color para transmitir información importante.

## 8. Sistema de diseño interno

Crea un sistema de diseño centralizado y reutilizable.

Debe definir:

- Paleta de colores.
- Tipografías.
- Tamaños de texto.
- Jerarquías.
- Espaciados.
- Márgenes.
- Bordes.
- Radios de esquinas.
- Iconografía.
- Botones.
- Menús.
- Pestañas.
- Listas.
- Tablas.
- Deslizadores.
- Controles rotatorios.
- Medidores.
- Tooltips.
- Diálogos.
- Estados de selección.
- Estados de error.
- Estados deshabilitados.
- Estados de foco de teclado.
- Gráficos técnicos.

Evita estilos duplicados y valores visuales dispersos por todo el código.

Si el proyecto utiliza JUCE, estudia la implementación de un LookAndFeel personalizado y componentes gráficos reutilizables.

Si utiliza otro framework, emplea su sistema equivalente.

No cambies de framework únicamente por motivos estéticos sin demostrar que es necesario.

### 8.1. Tipografía

Prioriza fuentes profesionales, legibles y compatibles con Windows.

Considera:

- Segoe UI.
- Segoe UI Variable.
- Inter, respetando su licencia.
- Roboto, respetando su licencia.
- Cascadia Mono para valores técnicos.

Evita tamaños de texto excesivamente pequeños o grandes.

Utiliza números de anchura fija en medidores, frecuencias, BPM, cents y valores técnicos cuando resulte conveniente.

### 8.2. Iconografía

Utiliza iconos coherentes, profesionales y reconocibles.

Investiga bibliotecas de iconos con licencias compatibles.

No utilices emojis como iconos principales de navegación.

Los iconos importantes deben acompañarse de etiquetas cuando su significado no sea evidente.

No introduzcas recursos externos sin comprobar su licencia.

### 8.3. Controles musicales

Cuando resulte útil, utiliza:

- Potenciómetros rotatorios.
- Faders.
- Interruptores.
- Medidores LED.
- Indicadores de clipping.
- Controles de transporte.
- Selectores de presets.

No añadas controles decorativos que no representen parámetros reales.

Cada control debe tener una interacción clara y precisa.

## 9. Arquitectura general de la interfaz

Reorganiza la aplicación para que resulte intuitiva desde el primer momento.

Estudia una estructura basada en:

### 9.1. Barra superior

Debe ofrecer acceso compacto a:

- Archivo.
- Configuración.
- Escena activa.
- Dispositivo de audio.
- Frecuencia de muestreo.
- Tamaño del búfer.
- Latencia.
- Estado de AmpliTube.
- Ajustes rápidos.

No es necesario mostrar toda esta información permanentemente si existen soluciones más claras mediante menús desplegables o indicadores compactos.

### 9.2. Navegación lateral

Utiliza una barra lateral compacta y estable.

Posibles módulos:

- Inicio.
- Rig.
- Mis sonidos.
- Afinador.
- Práctica.
- Backing tracks.
- Grabaciones.
- Tone Lab.
- Guitarras.
- Ajustes.

Puedes modificar esta organización, agrupar módulos o reducir el número de elementos si mejora la experiencia de usuario.

Los nombres deben ser fáciles de comprender.

### 9.3. Área de trabajo central

Debe contener la herramienta principal del módulo seleccionado.

Aprovecha adecuadamente el espacio disponible.

No dividas innecesariamente el área central en múltiples tarjetas.

### 9.4. Inspector contextual

Cuando sea útil, incorpora un panel lateral derecho para:

- Propiedades.
- Ajustes secundarios.
- Información del preset.
- Notas.
- Parámetros.
- Resultados de análisis.

Debe poder ocultarse o redimensionarse cuando sea necesario.

### 9.5. Barra persistente de audio

Estudia la incorporación de una barra compacta que permanezca visible entre módulos.

Puede contener:

- Medidor de entrada.
- Medidor de salida.
- Ganancia.
- Mute.
- Bypass.
- Escena activa.
- Estado de monitorización.
- Afinador compacto.
- Controles de transporte.

Los controles persistentes deben ser realmente útiles y no ocupar un espacio excesivo.

## 10. Rediseño individual de los módulos

### 10.1. Inicio

Elimina el concepto de dashboard genérico lleno de tarjetas.

La pantalla inicial debe servir para comenzar a tocar rápidamente.

Prioriza:

- Escena actual.
- Estado de audio.
- Estado de AmpliTube.
- Guitarra seleccionada.
- Nivel de señal.
- Últimos sonidos utilizados.
- Favoritos.
- Acceso rápido al afinador.
- Acceso rápido al metrónomo.
- Acceso rápido a grabación.
- Últimas backing tracks.
- Problemas que requieren atención.

Considera si merece la pena eliminar el Dashboard como pantalla independiente y abrir directamente el Rig al iniciar la aplicación.

### 10.2. Rig

Debe ser el centro de la experiencia musical de OmniTube 5.

Prioriza:

- Integración de AmpliTube 5.
- Editor nativo del plugin.
- Escena activa.
- Selector de sonidos.
- Ganancia de entrada.
- Ganancia de salida.
- Bypass.
- Mute.
- Monitorización.
- Medidores de audio.
- Favoritos.
- Acceso rápido a configuraciones.

Si existe una cadena de procesamiento real, represéntala de forma comprensible.

No inventes amplificadores, pedales ni efectos que no estén disponibles.

No intentes rediseñar internamente la interfaz propietaria de AmpliTube.

Si el editor VST3 requiere una ventana independiente, mejora su integración mediante un comportamiento coherente de apertura, cierre, foco y restauración.

El usuario debe poder conectar la guitarra y comenzar a tocar con el menor número de acciones posible.

### 10.3. Mis sonidos

Rediseña la biblioteca de presets como una herramienta profesional.

Utiliza listas, tablas, árboles o vistas híbridas.

Debe facilitar:

- Búsqueda.
- Filtrado.
- Ordenación.
- Favoritos.
- Categorías.
- Etiquetas.
- Guitarra asociada.
- Afinación.
- Fecha de modificación.
- Notas.
- Duplicación.
- Renombrado.
- Carga de escenas.

Los presets deben distinguir claramente entre estados nativos recuperables, referencias externas y configuraciones que requieran AmpliTube.

Conserva el sistema existente de recuperación de estados VST3.

No modifiques los archivos originales de AmpliTube ni utilices ingeniería inversa innecesaria.

### 10.4. Afinador OmniTune

Investiga afinadores profesionales como Peterson, TC Electronic PolyTune y aplicaciones de afinación de precisión.

Quiero un afinador visualmente atractivo, preciso y muy fácil de interpretar.

Incluye o mejora, según las funcionalidades existentes:

- Nota actual destacada.
- Frecuencia detectada.
- Desviación en cents.
- Aguja de afinación.
- Estroboscopio.
- Indicadores de estabilidad.
- Nivel de señal.
- Afinaciones predefinidas.
- Afinaciones personalizadas.
- Referencia de frecuencia.
- Modo cromático.
- Modo guitarra.
- Modo bajo, si está soportado.

Utiliza una representación grande de la información principal sin desperdiciar espacio en elementos secundarios.

Evita que la aguja oscile visualmente de manera innecesaria.

No suavices la visualización hasta el punto de ocultar errores de afinación reales.

No inventes precisión ni resultados.

La interfaz debe reflejar las capacidades reales del algoritmo de detección.

### 10.5. Práctica

Organiza la sección alrededor de las herramientas realmente disponibles:

- Metrónomo.
- BPM.
- Compás.
- Subdivisiones.
- Acentos.
- Speed Trainer.
- Ejercicio actual.
- Duración.
- Progreso.
- Historial.
- Resultados.

Prioriza controles rápidos.

El metrónomo debe ser accesible sin navegar por varias pantallas.

Evita gráficos de progreso ficticios o decorativos.

### 10.6. Backing tracks

Rediseña esta sección como un reproductor musical profesional.

Estudia una distribución con:

- Biblioteca lateral.
- Buscador.
- Forma de onda central.
- Línea temporal.
- Controles de transporte.
- Velocidad.
- Tono.
- Volumen.
- Loop A/B.
- Duración.
- Escena asociada.
- Notas.

Utiliza una visualización de forma de onda real.

No bloquees el hilo de audio al calcular formas de onda ni cargar archivos.

Las funciones de cambio de velocidad y tono solo deben mostrarse como operativas si están realmente implementadas.

### 10.7. Grabaciones

Diseña esta sección alrededor de sesiones y tomas.

Incluye, cuando estén implementados:

- Nombre de la toma.
- Fecha.
- Duración.
- Tipo de señal DI o procesada.
- Forma de onda.
- Reproducción.
- Grabación.
- Exportación.
- Renombrado.
- Organización.
- Reamping.

Diferencia claramente las acciones destructivas de las no destructivas.

Protege los archivos originales del usuario.

### 10.8. Tone Lab

Quiero que esta sección parezca una herramienta científica y técnica de análisis de audio.

Investiga analizadores profesionales como FabFilter e iZotope.

Mejora:

- FFT.
- Osciloscopio.
- Espectrograma.
- Medición de sustain.
- Comparación de pastillas.
- Análisis de ruido.
- Comparación de señales.
- Selector de fuente.
- Escalas.
- Unidades.
- Leyendas.
- Zoom.
- Controles de visualización.

Los gráficos deben tener ejes, escalas y unidades comprensibles.

Evita gráficos meramente decorativos.

Si no hay señal disponible, muestra un estado vacío real.

No generes datos de demostración que puedan confundirse con mediciones reales.

### 10.9. Guitarras

Diseña esta sección como una biblioteca de instrumentos.

Debe permitir consultar fácilmente:

- Guitarra activa.
- Perfiles.
- Configuración de pastillas.
- Afinaciones.
- Calibre de cuerdas.
- Mantenimiento.
- Quintaje.
- Notas.
- Escenas asociadas.
- Historial de mantenimiento.

Prioriza una lista lateral con ficha técnica central, si resulta apropiado.

### 10.10. Herramientas musicales y teoría

Si existen módulos de teoría musical, escalas, acordes o entrenamiento auditivo, intégralos de forma coherente.

Estudia:

- Mástiles interactivos.
- Diagramas de acordes.
- Escalas.
- Intervalos.
- Posiciones.
- Afinaciones alternativas.

Elimina elementos visuales innecesarios.

Utiliza representaciones musicales comprensibles.

### 10.11. Ajustes

Organiza los ajustes por categorías:

- Audio.
- Dispositivos.
- ASIO y WASAPI.
- MIDI.
- AmpliTube.
- Apariencia.
- Idioma.
- Atajos.
- Rutas de archivos.
- Actualizaciones.
- Diagnóstico.
- Privacidad.
- Datos y copias de seguridad.

Utiliza descripciones breves y claras.

No conviertas los ajustes en una lista desordenada de interruptores.

Los cambios importantes deben indicar si requieren reiniciar el motor de audio o la aplicación.

## 11. Experiencia de usuario

La aplicación debe resultar intuitiva incluso para una persona que la abra por primera vez.

Optimiza especialmente estas acciones:

- Conectar la guitarra y comenzar a tocar.
- Cargar AmpliTube.
- Cambiar de escena.
- Afinar.
- Activar el metrónomo.
- Iniciar una grabación.
- Reproducir una backing track.
- Ajustar el volumen.
- Cambiar de dispositivo de audio.
- Recuperar una sesión anterior.

Mide el número de interacciones necesarias antes y después del rediseño.

Reduce los pasos innecesarios sin eliminar confirmaciones de seguridad importantes.

### 11.1. Atajos de teclado

Implementa o mejora atajos para las acciones frecuentes.

Evita conflictos con los controles de texto y con el editor nativo de AmpliTube.

No captures globalmente teclas que deban utilizar otras aplicaciones.

### 11.2. Persistencia de interfaz

Recuerda, cuando corresponda:

- Último módulo abierto.
- Tamaño de ventana.
- Posición de ventana.
- Tamaño de paneles.
- Paneles abiertos y cerrados.
- Modo compacto.
- Preferencias visuales.
- Configuración de navegación.

Garantiza que una configuración visual corrupta no impida iniciar la aplicación.

### 11.3. Estados vacíos y errores

Diseña estados claros para:

- Ausencia de señal de guitarra.
- Interfaz de audio desconectada.
- Plugin no encontrado.
- Plugin no autorizado.
- Escena incompatible.
- Biblioteca vacía.
- Archivo no encontrado.
- Grabación inexistente.
- Error de procesamiento.
- Actualización disponible.

Los mensajes deben explicar qué sucede y qué puede hacer el usuario.

### 11.4. Accesibilidad

Mejora:

- Contraste.
- Tamaños de texto.
- Navegación por teclado.
- Indicadores de foco.
- Tooltips.
- Escalado DPI.
- Legibilidad de controles.
- Diferenciación de estados.

No utilices únicamente colores para distinguir señales correctas, advertencias o errores.

## 12. Compatibilidad con mi equipo

La aplicación se utilizará principalmente en:

- Windows 11 de 64 bits.
- Intel Core i5-14600K.
- NVIDIA RTX 5070 de 12 GB.
- 32 GB de RAM DDR4.
- Monitor QHD de 170 Hz.
- Interfaz de audio Behringer UMC204HD.
- Guitarra Squier Stratocaster HSS.
- AmpliTube 5.

Optimiza la interfaz para monitores de escritorio, especialmente 2560 × 1440.

Comprueba también:

- 1280 × 720, para detectar límites de tamaño.
- 1920 × 1080.
- 2560 × 1440.
- 3840 × 2160, cuando resulte posible.

Comprueba los escalados de Windows:

- 100 %.
- 125 %.
- 150 %.
- 175 %.
- 200 %.

No presupongas que una interfaz de guitarra necesita renderizarse permanentemente a 170 FPS.

Prioriza estabilidad, respuesta inmediata y bajo consumo.

## 13. Optimización de rendimiento

El rediseño debe mejorar o conservar el rendimiento.

No quiero una aplicación más atractiva a costa de consumir innecesariamente recursos.

### 13.1. Interfaz gráfica

Investiga y optimiza:

- Repintados innecesarios.
- Temporizadores redundantes.
- Renderizado de módulos ocultos.
- Animaciones.
- Carga de iconos.
- Uso de memoria gráfica.
- Cachés.
- Actualización de gráficos.
- Construcción repetitiva de componentes.
- Procesamiento al minimizar la ventana.

Actualiza los medidores y gráficos únicamente a la frecuencia necesaria.

Reduce la actividad de la interfaz cuando esté minimizada o no sea visible, sin interrumpir el procesamiento de audio.

No mantengas renderizando continuamente herramientas que no estén abiertas.

### 13.2. Motor de audio

El hilo de audio en tiempo real es prioritario.

No introduzcas en el callback de audio:

- Bloqueos innecesarios.
- Acceso al disco.
- Operaciones de red.
- Asignaciones dinámicas evitables.
- Cálculos gráficos.
- Esperas del hilo principal.
- Operaciones de interfaz.

Utiliza mecanismos seguros para comunicar valores entre el motor de audio y la interfaz.

Conserva la estabilidad de ASIO, WASAPI y VST3.

No cambies el tamaño de búfer ni la frecuencia de muestreo automáticamente para ocultar problemas de rendimiento.

### 13.3. Uso de recursos

Mide antes y después:

- CPU en reposo.
- CPU con la interfaz activa.
- CPU durante procesamiento de audio.
- RAM.
- GPU.
- VRAM.
- Tiempo de arranque.
- Tiempo de respuesta.
- Fluidez visual.
- Latencia.
- Dropouts.
- XRuns, cuando puedan medirse.
- Estabilidad durante sesiones prolongadas.

Realiza las comparaciones utilizando condiciones equivalentes.

Distingue los recursos consumidos por OmniTube de los consumidos por AmpliTube y otros plugins cuando las herramientas permitan hacerlo.

No inventes resultados.

## 14. Restricciones fundamentales

No quiero perder las funcionalidades existentes.

Por tanto:

- No rehagas toda la aplicación desde cero.
- No cambies innecesariamente la arquitectura.
- No sustituyas el framework gráfico sin una justificación técnica.
- No rompas el motor de audio.
- No rompas la integración de AmpliTube.
- No elimines funciones porque sean difíciles de rediseñar.
- No modifiques los presets originales.
- No cambies formatos de almacenamiento sin migración.
- No elimines datos del usuario.
- No introduzcas dependencias innecesariamente pesadas.
- No añadas telemetría.
- No introduzcas servicios en la nube innecesarios.
- No añadas funciones falsas.
- No uses valores ficticios para hacer más atractiva la interfaz.
- No copies interfaces propietarias.
- No realices refactorizaciones ajenas al objetivo actual.
- No publiques una versión con regresiones conocidas graves.

Si una funcionalidad todavía no está implementada, conserva su estado real y documenta lo pendiente.

No presentes una demostración visual como si fuese una funcionalidad operativa.

## 15. Plan de ejecución

### Fase 0 — Protección y medición inicial

- Comprueba el estado del repositorio.
- Identifica la versión estable actual.
- Ejecuta las pruebas existentes.
- Compila el proyecto.
- Captura la interfaz actual.
- Registra el consumo inicial de recursos.
- Crea un punto de recuperación.
- Documenta problemas previos al rediseño.

### Fase 1 — Investigación

- Investiga las referencias visuales en Internet.
- Examina las referencias locales.
- Estudia las tres direcciones visuales.
- Analiza opiniones de usuarios.
- Identifica soluciones compatibles con la arquitectura actual.
- Selecciona la dirección visual más adecuada.

No dediques recursos excesivos a recopilar referencias repetitivas.

### Fase 2 — Diseño y componentes

- Define el sistema visual.
- Centraliza colores, tipografías y estilos.
- Crea componentes reutilizables.
- Define la navegación.
- Organiza la estructura principal.
- Establece criterios de escalado.

### Fase 3 — Rediseño de la estructura principal

Implementa:

- Ventana principal.
- Navegación.
- Barra de herramientas.
- Área de trabajo.
- Paneles contextuales.
- Barra persistente de audio.
- Sistema de estados.
- Menús.
- Diálogos.

### Fase 4 — Módulos prioritarios

Rediseña primero:

1. Rig.
2. Mis sonidos.
3. OmniTune.
4. Inicio.
5. Ajustes de audio.

Estos módulos deben recibir especial atención porque representan el uso más frecuente de la aplicación.

### Fase 5 — Resto de módulos

Rediseña progresivamente:

- Práctica.
- Backing tracks.
- Grabaciones.
- Tone Lab.
- Guitarras.
- Herramientas musicales.
- Ajustes restantes.

### Fase 6 — Optimización

- Elimina repintados innecesarios.
- Optimiza los componentes.
- Reduce el consumo en reposo.
- Revisa el comportamiento de gráficos.
- Comprueba el rendimiento con AmpliTube.
- Corrige problemas de concurrencia.
- Comprueba la estabilidad del motor de audio.

### Fase 7 — Validación visual y funcional

- Ejecuta la aplicación.
- Genera capturas.
- Comprueba resoluciones y escalados.
- Revisa todas las pantallas.
- Ejecuta pruebas automatizadas.
- Corrige regresiones.
- Realiza pruebas de navegación.
- Comprueba la recuperación de sesiones.
- Verifica la persistencia de ajustes.

### Fase 8 — Distribución

- Compila la versión Release.
- Genera el instalador.
- Verifica el mecanismo de actualización.
- Actualiza la documentación.
- Realiza los commits.
- Sincroniza GitHub.
- Prepara la nueva versión estable conforme al protocolo existente.

## 16. Validación visual automatizada

No consideres terminado el rediseño simplemente porque el código compile.

Debes ejecutar la aplicación y obtener capturas reales de su interfaz.

Cuando las herramientas lo permitan:

- Automatiza la apertura de la aplicación.
- Automatiza la navegación por los módulos.
- Captura cada pantalla.
- Comprueba dimensiones.
- Comprueba recortes.
- Detecta desbordamientos.
- Comprueba escalados.
- Revisa las capturas visualmente.
- Corrige los problemas.
- Genera nuevas capturas.

Puedes desarrollar scripts de PowerShell, pruebas de interfaz o herramientas internas para facilitar estas comprobaciones.

Organiza las capturas en:

- docs/screenshots/before/
- docs/screenshots/after/
- docs/screenshots/validation/

No incluyas información personal, nombres de usuario, rutas privadas ni presets personales en capturas que vayan a GitHub.

Si no puedes inspeccionar visualmente una captura, guárdala y marca la revisión visual como pendiente.

No afirmes que una interfaz ha sido validada visualmente si solamente has comprobado que compila.

## 17. Pruebas de regresión

Comprueba que el rediseño no haya roto ninguna funcionalidad existente.

Verifica especialmente:

- Inicio de la aplicación.
- Cierre correcto.
- Persistencia de configuración.
- Selección de dispositivos de audio.
- ASIO.
- WASAPI.
- Escaneo de plugins.
- Carga de AmpliTube.
- Apertura del editor VST3.
- Guardado de escenas.
- Recuperación de escenas.
- Presets.
- Afinador.
- Metrónomo.
- Grabaciones.
- Backing tracks.
- Análisis de audio.
- Perfiles de guitarra.
- Actualizaciones.
- Instalador.
- Recuperación ante fallos.

Comprueba también:

- Aperturas y cierres repetidos.
- Cambio rápido entre módulos.
- Redimensionamiento continuo.
- Minimización y restauración.
- Desconexión de la interfaz de audio.
- Plugin no disponible.
- Sesiones corruptas.
- Archivos inexistentes.
- Uso prolongado.

Distingue las pruebas automatizadas, manuales y pendientes.

Si necesitas físicamente mi guitarra o interfaz de audio para completar una prueba, no inventes su resultado. Documenta el procedimiento para que pueda realizarla posteriormente.

## 18. Criterios de aceptación

El rediseño solamente podrá considerarse terminado cuando:

- La aplicación tenga una identidad visual propia.
- No presente una estética genérica de dashboard generado por IA.
- La navegación sea coherente.
- Las funciones principales sean fácilmente accesibles.
- Exista consistencia visual entre módulos.
- La interfaz aproveche correctamente el espacio.
- Los controles sean comprensibles.
- No existan problemas graves de alineación.
- No existan elementos recortados en las resoluciones verificadas.
- No se hayan eliminado funcionalidades existentes.
- El motor de audio conserve su estabilidad.
- La integración con AmpliTube siga operativa en las pruebas que puedan realizarse.
- Los recursos consumidos sean razonables.
- Las pruebas automatizadas pertinentes hayan sido ejecutadas.
- Las compilaciones necesarias funcionen.
- El instalador haya sido generado.
- La documentación esté actualizada.

Si algún criterio no puede verificarse, registra el motivo y no lo marques como aprobado.

## 19. Optimización del consumo de tokens

Trabaja de manera eficiente.

- No releas PROJECT_SPEC.md completo en cada tarea.
- Utiliza los índices y rangos existentes.
- Consulta únicamente los archivos relevantes.
- No analices todos los repositorios de referencia simultáneamente.
- Evita investigaciones redundantes.
- No generes documentación innecesariamente extensa.
- Reutiliza componentes existentes.
- No reescribas archivos completos cuando basten modificaciones puntuales.
- No realices compilaciones completas innecesarias.
- Utiliza compilaciones incrementales durante el desarrollo.
- Ejecuta pruebas específicas después de cada modificación.
- Ejecuta la batería completa antes de preparar una versión estable.
- Registra los avances para permitir continuar en otra sesión o con otro agente.

Prioriza el código funcional y las mejoras verificables sobre explicaciones excesivamente largas.

## 20. GitHub y publicación

Utiliza el repositorio existente de OmniTube 5.

No crees un nuevo repositorio innecesariamente.

Respeta el protocolo de GitHub ya establecido en AGENTS.md y PROJECT_SPEC.md.

Realiza:

- Commits descriptivos.
- Push después de hitos verificados.
- Actualización del ROADMAP.
- Actualización del HANDOFF.
- Registro de decisiones visuales.
- Actualización del CHANGELOG.
- Actualización del informe de pruebas.
- Registro de problemas conocidos.
- Actualización de documentación y licencias.

No subas:

- Credenciales.
- Tokens.
- Presets personales.
- Grabaciones privadas.
- Archivos propietarios de AmpliTube.
- Recursos gráficos sin licencia.
- Referencias externas completas.
- Cachés.
- Compilaciones temporales.

Cuando termines, genera:

- Compilación Release x64.
- Ejecutable funcional.
- Instalador compatible con el mecanismo existente.
- Paquete de actualización, si corresponde.
- Notas de versión.
- Informe de pruebas.
- Informe comparativo de rendimiento.

Comprueba que el mecanismo de actualización preserve las configuraciones, escenas, guitarras, grabaciones y preferencias del usuario.

Publica la nueva versión estable únicamente conforme al protocolo de autorización existente y después de superar los criterios de aceptación.

## 21. Informe final

Al finalizar, proporciona un informe que incluya:

### Rediseño

- Problemas originales detectados.
- Referencias investigadas.
- Dirección visual seleccionada.
- Cambios implementados.
- Módulos rediseñados.
- Mejoras de navegación.
- Capturas de antes y después.

### Rendimiento

Tabla comparativa de:

- CPU.
- RAM.
- GPU.
- VRAM.
- Tiempo de arranque.
- Fluidez.
- Latencia.
- Dropouts, si pueden medirse.

Indica las condiciones exactas de cada prueba.

### Calidad técnica

- Pruebas ejecutadas.
- Pruebas aprobadas.
- Pruebas fallidas.
- Regresiones corregidas.
- Advertencias de compilación.
- Problemas pendientes.
- Limitaciones de las verificaciones.

### Distribución

- Versión resultante.
- Commit.
- Estado de GitHub.
- Ejecutable.
- Instalador.
- Estado del sistema de actualización.
- Estado de publicación.

## 22. Instrucción final de ejecución

No quiero que te limites a recomendar cambios, generar diseños conceptuales, presentar una auditoría o modificar superficialmente la paleta de colores.

Quiero que investigues, analices, diseñes, implementes, compiles, ejecutes, captures, compares, optimices y verifiques el rediseño real de OmniTube 5.

Tienes autonomía para tomar decisiones visuales fundamentadas.

Aprovecha las mejores ideas de aplicaciones profesionales existentes y crea una interfaz propia, atractiva y funcional.

Conserva el motor de audio y todas las funcionalidades existentes.

Si encuentras un bloqueo, documéntalo y continúa con las tareas que puedan completarse.

Mantén actualizado el sistema de continuidad del proyecto para poder reanudar el trabajo si se agota la cuota o cambia el agente de programación.

No te detengas después de presentar el plan inicial.

El objetivo final es que OmniTube 5 deje de parecer una aplicación generada por inteligencia artificial y se convierta en una estación de trabajo musical profesional que resulte agradable, intuitiva y eficiente de utilizar diariamente.

Comienza ahora con la auditoría de la aplicación existente y continúa directamente con la implementación.
