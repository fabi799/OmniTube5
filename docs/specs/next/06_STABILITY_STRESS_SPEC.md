# 06 — Pruebas intensivas, recuperación y regresiones

## Objetivo
Detectar problemas que no aparecen durante una sesión breve y convertirlos en pruebas reproducibles. Usar perfiles de prueba aislados, no la biblioteca real. No ejecutar acciones destructivas en instalaciones/datos del usuario.

## 1. Harness y matriz
Configura modo test/smoke y fixtures propios si no existe; usar dispositivo virtual/mock únicamente para pruebas de lógica, no como evidencia de ASIO físico. Ejecutar Debug y Release x64, registrar códigos de salida, duración, logs, errores, commit y dependencias. Clasificar pruebas automatizadas/manuales/bloqueadas. Sanitizar paths, audio y nombres de usuario. Crea script de orquestación con timeout, salida y parada segura; no matar procesos ajenos. No usar 50 lanzamientos de plugin real si licencia/dispositivo no permiten.

## 2. Ciclos y sesiones largas
- 50 arranques/cierres sin plugin, 20–50 ciclos de módulo/score y editor, 100 seeks/loops/cambios de pista y cues con plugin fixture. Repetir casos con AmpliTube cuando se pueda verificar. Confirmar no proceso/hilo/handle huérfano, puerto abierto ni ventana negra tras cierre. Reinicio de Windows solo con permiso o checklist manual, no forzar.
- Soak test 2–4 horas (configurable), alternando play/stop, grabación de fixture, navegación, cambio de preset, minimización, importación y análisis opcional. Registrar intervalos de RAM/VRAM/CPU, callback, XRuns, drift, handles, crashes; comparar tras warmup. No afirmar que se ejecutó si no se ejecutó durante el tiempo previsto. No dejar tareas background del agente sin control.
- Dispositivo desconectado/reconectado, tasa/buffer no soportado, audio ocupado, cambios de salida, hotplug y sleep/resume; pruebas físicas manuales seguras. Mantener mute seguro, aviso y recuperación sin cambiar driver predeterminado a escondidas.

## 3. Fallos deliberados (solo sandbox de prueba)
Plugin fixture que falla al scan/carga/estado, crash tras candidato de escena; journal y safe mode. Config corrupta/truncada, DB bloqueada o migración fallida, archivo original movido, disco lleno simulado, ZIP traversal/compresión excesiva, XML malformado, score vacío, modelo ausente/corrupto, worker colgado/OOM/cancelación, red desconectada, error de proveedor y YouTube no embebible. No usar malware real ni llenar disco del usuario. Simular pérdida de proceso propio durante escritura; comprobar backup, restauración y atomicidad. Verificar no bucles de arranque, no duplicación de audio ni resultados parciales.

## 4. Aceptación y regresiones
Cada bug reproducible obtiene prueba y clasificación P0–P3 de fase 04. Criterios: ningún crash reproducible crítico ni pérdida de datos, ningún proceso propio persistente tras cierre normal, no crecimiento sostenido no explicado, ausencia de cortes observados en condiciones definidas, navegación y sync correctas, recuperación de datos validada. Tests largos y hardware pendiente deben quedar explícitos. Prueba instalador/update/rollback en perfil aislado conforme fase 07; no desinstalar versión real. Repite pruebas afectadas tras cada fix y suite completa al final.

## 5. Entrega
`docs/validation/STABILITY_REPORT.md`, resultados machine-readable y scripts, tiempos realmente ejecutados, lista de fallos con causa y estado, resultados pre/post, checklist de hardware y acciones manuales. Si la cuota se agota, deja último commit y próxima prueba exacta, nunca marque verde por conveniencia.

## Fuentes
- https://learn.microsoft.com/en-us/windows/win32/wer/windows-error-reporting — diagnóstico de fallos.
- https://learn.microsoft.com/en-us/sysinternals/downloads/procdump — dumps locales con privacidad y permiso.
- https://learn.microsoft.com/en-us/cpp/sanitizers/asan — sanitizers MSVC donde compatible.
- https://docs.juce.com/master/ — pruebas/lifecycle según framework.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
