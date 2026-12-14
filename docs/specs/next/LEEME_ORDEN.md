# OmniTube 5 — paquete de ampliación y validación (local-first)

Estos 13 documentos técnicos (00–12) complementan los prompts que ya tienes. No sustituyen `PROJECT_SPEC.md`, `REDESIGN_SPEC.md`, `OMNITABS_SPEC.md` ni `OMNITABS_REFINEMENT_SPEC.md`, y no crean aplicaciones o repositorios nuevos. Copia esta carpeta al proyecto, por ejemplo `docs/specs/next/` (conserva los nombres). Los módulos se integran en OmniTube 5, muchos dentro de OmniTabs.

## Orden recomendado (no enviar todos los prompts a la vez)

| Archivo | Prioridad / dependencia | Resultado |
|---|---|---|
| `00_LOCAL_FIRST.md` | Transversal, leer inicialmente y al implementar IA | Worker local, privacidad, modelos, GPU/CPU, offline |
| `01_OMNITABS_CIERRE_SPEC.md` | P0 funcional, tras refinamiento | Verificar/cerrar sonido, mixer, biblioteca, sync |
| `02_SCENE_AUTOMATION_SPEC.md` | P1, tras 01 | Cambios seguros de escena por compás |
| `03_STEM_SEPARATION_LOCAL_SPEC.md` | P1, tras 01 y 00 | Separar guitarra/bajo/batería/voz localmente |
| `04_FUNCTIONAL_AUDIT_SPEC.md` | Puerta de calidad, tras 01–03 | Matriz de requisitos, bugs y precisión del afinador |
| `05_PERFORMANCE_OPTIMIZATION_SPEC.md` | Tras 04 | Benchmark y optimización real |
| `06_STABILITY_STRESS_SPEC.md` | Tras 04–05 | Regresión, soak test, recuperación |
| `07_STABLE_RELEASE_SPEC.md` | Tras 04–06, aprobación explícita | Candidato, instalador, actualización, rollback |
| `08_REAL_USE_FEEDBACK_SPEC.md` | Tras 07 | Sesiones reales y feedback privado |
| `09_PLAYING_EVALUATION_LOCAL_SPEC.md` | Avanzada, tras estabilidad | Evaluación monofónica local tipo Rocksmith |
| `10_AUDIO_TO_TAB_LOCAL_SPEC.md` | Avanzada; usa 00 y opcional 03 | Audio→MIDI→tablatura editable |
| `11_MULTITRACK_LOOPER_SPEC.md` | Avanzada; puede adelantarse si núcleo estable | Looper multipista no destructivo |
| `12_ADAPTIVE_PRACTICE_LOCAL_SPEC.md` | Tras 09 validada | Práctica adaptativa con historial local |

Fases 09–12 requieren repetir pruebas 04–07 **solo en módulos afectados y una regresión integral antes de una nueva stable**. No bloquees un candidato estable por una función opcional no iniciada. P0/P1 aquí reflejan orden recomendado, no evidencia de bugs. Los documentos no son código ya implementado. 08 requiere sesiones del usuario y no es una espera obligatoria del agente. No es necesario instalar IA para la app básica.

## Mensaje inicial para Codex / Antigravity

> Lee AGENTS.md, HANDOFF.md y ROADMAP.md. Añade al roadmap las tareas de docs/specs/next/LEEME_ORDEN.md, sin cambiar las existentes ni crear otro repositorio. Usa docs/specs/next/00_LOCAL_FIRST.md como contrato común. Empieza por 01_OMNITABS_CIERRE_SPEC.md, verificando si ya está completo; si lo está, conserva su código y avanza a la siguiente fase seleccionada. Implementa y prueba de verdad, registra evidencia, commit y push según protocolo. No leas los otros prompts completos hasta que sean pertinentes. No publiques estable sin aprobación. Todo análisis de IA debe funcionar localmente sin API de pago ni subida de audio, aprovechando RTX 5070 cuando sea compatible y CPU cuando proceda.

## Cómo continuar
Cuando termine una fase, envía: «Continúa con [nombre exacto del archivo] respetando 00_LOCAL_FIRST.md y el estado real de HANDOFF.md. No dupliques funciones ni rompas la sincronización». Si se agota la cuota, cambia de agente con el mismo repo y último commit verificado. No ejecutes dos agentes escribiendo los mismos archivos a la vez.

## Política de Internet y fuentes
Los enlaces son puntos de partida: verificar versión, licencia, permisos, compatibilidad y tamaños. Puede investigar y descargar repositorios relevantes a references/, pero no ejecutar código externo a ciegas ni descargar grandes modelos sin consentimiento. La IA de ejecución será offline después de instalar recursos; búsqueda de canciones/vídeo y GitHub son funcionalidades de red separadas. No extraer audio de plataformas de streaming ni redistribuir contenido sin permisos. Se revisó documentación pública de alphaTab, JUCE, Demucs, Basic Pitch, audio-separator, PyTorch y ONNX Runtime al preparar los prompts; no se ha compilado ni inspeccionado el código actual de OmniTube ni validado hardware real. Los demás enlaces son candidatos de investigación; el agente debe confirmar los que utilice.
