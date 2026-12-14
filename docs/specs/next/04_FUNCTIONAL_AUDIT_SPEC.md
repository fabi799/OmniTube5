# 04 — Auditoría funcional y técnica de OmniTube 5

## Objetivo
Antes de añadir más funciones, comprobar el alcance realmente entregado. No inferir funcionamiento por pantallas, nombres de clases o mocks. Crear matriz de trazabilidad y priorizar correcciones; no reescribir todo ni cambiar estética sin necesidad.

## 1. Inventario
Lee índices y capítulos relevantes de PROJECT_SPEC, REDESIGN, OMNITABS y REFINEMENT, más 02/03 cuando estén implementados. Obtén versión, commit, árbol, toolchain, dependencias fijadas, comandos de build, instalador, workflows, datos, arquitectura real, rutas de usuario y logs. Compila baseline Debug y Release x64 con comandos del proyecto. Si ya hay fallos, clasificarlos preexistentes; no resetear cambios. Crea `docs/audit/REQUIREMENTS_MATRIX.md` o CSV con ID, requisito, fuente/sección, prioridad, componente, evidencia de código, prueba ejecutada, estado, defecto, siguiente acción. No contar DEFERRED como fallo de MVP, ni usar porcentaje sin denominador y definición.

## 2. Áreas a auditar
- Audio: ASIO/WASAPI, canales, sample rates, buffers, medidores reales, clipping, mono/estéreo, bypass/mute, latencia, desconexión, recuperación y cierre. Verificar separación DI/wet, plugin scan, VST3, editor, presets opacos, journal y última escena validada; no modificar originales AmpliTube.
- OmniTune: comparar detector con frecuencias conocidas, armónicos, ruido, silencio, transitorios, vibrato, afinaciones y calibración A4. Generar fixtures reproducibles a 44.1/48 kHz y otras tasas soportadas; medir error cents = 1200 log2(f_estim/f_ref), mediana/percentil 95/máximo en región estable, tiempo hasta detección, tasa de falsos positivos/octavas y abstención. No afirmar 0.1 cents por resolución de pantalla. Medir señal real si hardware disponible. Quintaje: revisar direcciones y avisos, no diagnóstico concluyente.
- OmniTabs: formatos, búsqueda autorizada, playback synth/local/video, sync, speed, loop, mute/solo, bancos, biblioteca importación/duplicados, playlist, presets por compás, stems y modelos locales. Validar mapa por revisión, latencia, permisos y offline. No confundir video estéreo con stems.
- Práctica, backing tracks, grabación DI/wet, reamp, looper si existe, Tone Lab FFT/ejes/unidades/sustain, perfiles, escalas/acordes, mantenimiento. Diferenciar pendiente/partial; verificar archivos y exportaciones reales. Probar un flujo completo con fixtures propios por módulo.
- UI: acciones clave, estados vacíos, teclado, foco WebView, DPI, persistencia, mensajes de error, capturas reales. No inventar revisión visual.
- Persistencia/seguridad: migraciones, backups, SQLite parametrizado, rutas, ZIP/XML/JSON maliciosos sintéticos, recursos externos, secretos, dependencias vulnerables, licencias JUCE/ASIO/alphaTab/modelos/SoundFonts, pipeline de updater e integridad. Revisar concurrencia, lifetime, leak, logs y red. No ejecutar malware real ni publicar vulnerabilidades privadas.

## 3. Clasificación y corrección
P0: pérdida de datos, audio peligroso, crash crítico, seguridad, licencia incompatible. P1: función principal rota, sync incorrecta, instalación o recuperación bloqueadas. P2: rendimiento/usabilidad importante. P3: refinamiento y opcional. Corregir P0/P1 con tests de regresión; no mezclar features futuras. Registrar reproducibilidad, expected/actual, entorno, causa y fix. Abrir tareas pendientes para 05/06/07. Si hardware no disponible, marca BLOCKED y proporciona checklist manual. No manipular porcentaje para cerrar.

## 4. Entrega verificable
Matriz completa, `AUDIT_SUMMARY.md` (riesgos, decisiones, prioridades, cobertura), informe de pruebas y comandos, lista de P0/P1 pendientes, baseline ejecutable, evidencias privadas y capturas sanitizadas. Reportar cuántos requisitos se verificaron de cuántos aplicables y cuántos no comprobables. No dar aprobación estable si P0/P1 abiertos.

## Fuentes
- https://docs.juce.com/master/ — API del audio y componentes.
- https://alphatab.net/docs/reference/api/ — capacidades reales de versión.
- https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi — backend audio.
- https://owasp.org/www-project-cheat-sheets/ — controles de validación y almacenamiento.
- https://docs.github.com/en/code-security — auditoría de dependencias y secretos.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
