# 07 — Distribución, actualizaciones, copias y publicación estable

## Objetivo
Preparar una versión estable reproducible de OmniTube 5 tras pasar las fases 01–06; no introducir funciones nuevas. Conservar la infraestructura GitHub existente, todos los datos y la posibilidad de volver atrás. La publicación estable requiere aprobación explícita del usuario según AGENTS/PROJECT_SPEC; preparar artefactos no equivale a publicarlos.

## 1. Puerta de release
Verificar matriz de requisitos y P0/P1, build Release x64 limpio, pruebas automatizadas y manuales realizadas, limitaciones de hardware explicitadas. Si falta una prueba crítica de audio/instalador, generar candidato de prueba, no declarar estable. Confirmar rama, remoto, privacidad, permisos y versiones; evitar recrear repositorio o cambiar visibilidad. Versionado SemVer siguiendo proyecto (no imponer 6.0). Changelog incluye cambios, fixes, requisitos, offline, limitaciones y migraciones.

## 2. Instalación y componentes
Reutilizar sistema real de empaquetado/updater (Velopack si ya elegido, no introducirlo a ciegas). Setup x64, opcional portable si previsto; rutas correctas de datos y desinstalación que conserva datos por defecto. Runtime WebView2, VC++ y componentes necesarios según versión real; comprobar disponibilidad/redistribución y no instalar drivers sin permiso. No empaquetar AmpliTube, presets, modelos/pesos no autorizados ni colecciones musicales. IA como descarga opcional posterior con manifest, tamaños, offline tras instalación, importación local; el programa base funciona sin Python/modelos/GPU. No descargar gigabytes durante setup silenciosamente. Licencias y avisos visibles; inventario SBOM/dependencias si viable. Firmar binarios si hay certificado autorizado, no afirmar firmado si no existe; checksum SHA-256 de artefactos e identidad del publicador.

## 3. Actualización y recuperación
- Canales existentes, comprobar versiones sin bloquear arranque ni audio, descarga explícita/según preferencia. HTTPS, verificación de procedencia, hash/firmas según tecnología, fail closed para integridad; no confiar en manifest no autenticado por sí solo. Private repo requiere acceso adecuado sin token embebido; usar mecanismo existente y permisos mínimos. Si falla autenticación, informe y actualización manual, no cambiar repo a público.
- No actualizar mientras graba/toca/procesa; informar y solicitar cierre seguro. Guardar escena validada, DB y settings antes de migrar; backup transaccional, versión de esquema, restauración documentada. No sobrescribir biblioteca ni modelos. Prueba update N-1→N y reinstalación, descarga interrumpida/corrupta, downgrade/rollback compatible, sin espacio, sin red, cancelación. Si migración no reversible, rollback requiere backup compatible, no usar DB nueva con versión antigua sin comprobación.
- Copias locales exportables con preview de contenido (escenas propias, biblioteca, sync, ajustes, historial; excluir credenciales y contenido sin derechos). Restauración en perfil aislado con comprobación; preservar originales. No subir backups automáticamente. Permitir borrar caché/modelos sin borrar proyectos.

## 4. CI y GitHub
Revisar workflows con permisos mínimos, pin de acciones y dependencias, cache sin secretos, tests fixture propios, artifact nombrado con versión/commit, no modelos ni audio privado. Ejecutar local y CI según disponibilidad, distinguir resultados. Antes de push revisar staged diff, `git ls-files -- references/`, archivos sensibles y remoto. Crear candidato local/draft solo si autorización y política lo permiten. No publicar stable, tag definitivo o release pública hasta aprobación. Evitar force push y commits de otros proyectos.

## 5. Entrega
Setup y/o paquete, hash, versión, commit, estado de CI, changelog, guía de instalación/update/rollback, pruebas en perfil aislado, lista de pruebas físicas pendientes, manifest de IA y licencias. Informe explícito «candidato» o «aprobado/publicado» con evidencia de URL real si se publica. No inventes enlace ni firma.

## Fuentes
- https://docs.velopack.io/ — solo si se usa ese updater.
- https://docs.github.com/en/actions y https://docs.github.com/en/repositories/releasing-projects-on-github — CI/release.
- https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/distribution — WebView2.
- https://learn.microsoft.com/en-us/windows/win32/seccrypto/signtool — firmado.
- https://www.cisa.gov/sbom — inventario de componentes.

## Protocolo común (obligatorio)
- Trabaja en la aplicación OmniTube 5 existente: mismo repositorio, instalador, perfiles, biblioteca y motor de audio. No crees otra aplicación. Consulta `00_LOCAL_FIRST.md`, `AGENTS.md`, `HANDOFF.md`, `ROADMAP.md` y únicamente las secciones pertinentes de `PROJECT_SPEC.md`, `OMNITABS_SPEC.md`, `OMNITABS_REFINEMENT_SPEC.md` y `REDESIGN_SPEC.md`. Si existe contradicción, conserva la seguridad y el comportamiento validado, registra la decisión y no sobrescribas datos.
- Antes de editar, comprueba el estado de Git, inventaría lo realmente implementado, ejecuta baseline y protege cambios del usuario. Si ya existe el módulo, mejora solo las carencias; no lo dupliques. Trabaja por hitos pequeños; no termines tras presentar un plan.
- Investiga las fuentes primarias indicadas y otras pertinentes; descarga solo repositorios necesarios en `references/` (excluido de Git), verifica revisión, licencia de código y pesos/datos por separado. Fija dependencias, no ejecutes scripts externos sin inspección ni instales drivers o paquetes globales sin autorización. No descargues grandes pesos ni modelos sin mostrar tamaño y obtener consentimiento. Sin servicios de IA remotos ni claves de API para inferencia.
- No bloquees el callback de audio: nada de disco, red, locks contenciosos, inferencia, UI, carga de plugins o asignaciones evitables. Preserva ASIO/WASAPI, reloj y mapas de sincronía existentes; conserva niveles seguros y silencio ante fallo. Si una prueba requiere guitarra, interfaz o licencia real y no está disponible, márcala pendiente.
- Actualiza `ROADMAP.md`, `HANDOFF.md`, `DECISIONS.md`, `TEST_REPORT.md`, `KNOWN_ISSUES.md`, `CHANGELOG.md` y avisos de terceros de forma selectiva. Registra comandos, resultados, condiciones, commit y límites. Commit/push de hitos verificados al remoto existente autorizado; nunca fuerces push ni subas modelos, audio, partituras, presets, cachés, secretos o datos personales. Stable solo con aprobación explícita conforme al protocolo original.
- Define criterios verificables antes de cambiar código. Estados: VERIFIED (evidencia), IMPLEMENTED (sin validación completa), PARTIAL, FAILED, BLOCKED, PENDING, DEFERRED. No afirmes que compilar equivale a funcionar; no inventes medidas. Si hay bloqueo documenta y avanza con lo independiente. Compila y ejecuta pruebas pertinentes; release completa solo en fase 07.

## Instrucción de ejecución
Comienza ahora por el inventario y baseline de este módulo, ejecuta las tareas en orden, corrige regresiones y entrega evidencias y el siguiente paso en HANDOFF.md. No inicies automáticamente otra fase extensa ni publiques estable sin autorización.
