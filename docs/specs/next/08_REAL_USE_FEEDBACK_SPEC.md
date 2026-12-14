# 08 — Validación con uso real y registro local de incidencias

## Objetivo
Tras obtener candidato estable, utilizarlo durante sesiones reales y recoger evidencia de qué merece mejorar. No simular semanas de uso ni hacer telemetría. El agente prepara herramientas, checklist y correcciones reproducibles; el usuario realiza las sesiones cuando quiera.

## 1. Checklist de usuario (10–30 min por sesión)
Iniciar, comprobar dispositivo/ganancia a nivel seguro, cargar escena, afinar, cambiar sonido, buscar/importar canción, silenciar pista, tocar con synth y con audio local, loop A/B y speed, grabar DI/wet si procede, cerrar y reabrir. Una sesión con stems locales si instalados y otra sin Internet. Probar escenarios que el usuario realmente utiliza y anotar qué fue incómodo, no imponerlos todos en cada sesión. No interrumpir práctica con prompts frecuentes.

## 2. Registro de feedback privado
Crear plantilla `docs/validation/USER_SESSION_TEMPLATE.md`: fecha opcional, versión, dispositivo/modo, duración aproximada, tarea, pasos, expected/actual, frecuencia, impacto, si pudo resolverlo, captura opcional y consentimiento para compartir. Local por defecto. Botón exportar diagnóstico redactado si resulta útil, revisable antes de compartir; rutas, canción, grabaciones, presets y claves ocultos. Sin monitorización automática ni subida. Evitar incluir eventos de audio real en logs salvo elección explícita.

## 3. Usabilidad y prioridades
Medir pasos reales para empezar a tocar, afinar, cambiar escena, silenciar pista, buscar canción, importar carpeta y grabar. Evaluación de errores/tiempo con observación, no inventar resultados de usuario. Distinguir P0/P1 de ergonomía y nuevas ideas. Agrupar feedback repetido, convertir en tareas pequeñas y pruebas. Si algo funciona y no aporta mejora, no refactorizar. Si no se han realizado sesiones, dejar estado PENDING_USER_VALIDATION, no afirmar completado.

## 4. Entrega
Checklist, plantilla, mecanismo opcional de diagnóstico local sin telemetría, tareas reproducidas y correcciones verificadas. No esperar indefinidamente ni inventar feedback: continúa con fase avanzada solo si el usuario lo decide y las puertas críticas están superadas.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
