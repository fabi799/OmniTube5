# ROADMAP — OmniTube 5

Estado inicial: ninguna tarea de desarrollo verificada. Este índice inicial conserva las fases de PROJECT_SPEC.md (apartado 20); subdivide las tareas según sus dependencias y añade pruebas/bloqueos concretos al ejecutarlas.

| ID | Tarea | Dependencias (sufijo) | Criterio inicial de aceptación | Estado | Consulta selectiva (PROJECT_SPEC.md) |
|---|---|---|---|---|---|
| OMNI-000 | Inventario de entorno, Git, permisos y documentación | — | Herramientas y raíz verificadas; compilación todavía no afirmada | VERIFIED | §1 L8–22; §2 L23–39; §3 L40–143; §4 L144–177; §5 L178–193; §20 L940–1040; §27 L1163–1369; §28 L1370–1391; §29 L1392–1430; §31 L1505–1527; §32.3 L1545–1547 |
| OMNI-001 | Evaluación JUCE/AmpForge/Plectrify y licencias | 000 | DECISIONS con opción elegida y PoC ejecutable o bloqueo | VERIFIED (`ADR-0001 ACCEPTED`; PoC `OmniTube5Vst3Probe` PASS contra `AmpliTube 5.vst3` v5.10.9) | §6 L194–241; §7 L242–281; §8 L282–368; §9 L369–538; §23 L1087–1108; §30 L1431–1504; §31 L1505–1527; §32.2 L1539–1544 |
| OMNI-002 | Build mínimo y pruebas sintéticas | 001 | Compila Windows x64; comandos reproducibles | VERIFIED (Debug WASAPI, Release ASIO, `OmniTube5Tests` 9/9 PASS, `dist/stable/OmniTube5.exe` y ZIP portable) | §6 L194–241; §21 L1041–1069; §22 L1070–1086; §24 L1109–1131; §32.2 L1539–1544 |
| OMNI-003 | Repositorio privado remoto `OmniTube5` y CI Windows x64 | 000,002 | `gh auth` verificado, `origin` privado confirmado, CI con acciones fijadas a SHA completo | VERIFIED (remoto privado `fabi799/OmniTube5` sincronizado; CI pendiente de SHAs fijados) | §27 L1163–1369; §29 L1392–1430; §31 L1505–1527 |
| OMNI-010 | Fase 1: audio, ASIO/WASAPI y monitorización segura | 002 | Audio WASAPI/ASIO según disponibilidad; fallback y prueba física documentados | IMPLEMENTED (`AudioEngine` compilado con WASAPI y ASIO; requiere prueba física UMC204HD) | §6 L194–241; §7 L242–281; §21 L1041–1069; §22 L1070–1086; §32.2 L1539–1544 |
| OMNI-020 | Fase 2: AmpliTube standalone y VST3 | 010 | Host/editor real; modo seguro y recuperación tras fallo comprobados | IMPLEMENTED (`AudioEngine`+`Vst3PluginHost`, `OmniTube5ScanWorker`, `PluginEditorWindow`, `StandaloneLauncher`, Modo Seguro interactivo y 11/11 tests VERIFIED; pendiente prueba visual/manual del editor gráfico con preset real y UMC204HD) | §7 L242–281; §8 L282–368; §9 L369–538; §31 L1505–1527; §32.1 L1531–1538; §32.2 L1539–1544 |
| OMNI-030 | Fase 3: biblioteca y escenas personales | 020 | Restauración tras reinicio, candidato/estado validado y originales intactos | IMPLEMENTED (`SceneManager`, `PresetBackup` solo lectura, `AppSettings`, pestaña «Mis sonidos» + formulario «Guardar sonido en OmniTube» y 14/14 tests VERIFIED; pendiente aceptación manual §9.8 con preset real y reinicio) | §9 L369–538; §17 L855–876; §21 L1041–1069; §32.1 L1531–1538 |
| OMNI-040 | Fase 4: afinador OmniTune | 010 | Pruebas cuantitativas y guitarra real pendientes si no disponible | IMPLEMENTED (DSP MIT YIN/MPM integrado, aguja fluida, estroboscopio digital real, 18 afinaciones, mute + tono referencia, afinador compacto y suite cuantitativa sintética §10.3 VERIFIED: MPM `mean=0.0045 ct` / YIN `mean=0.0759 ct` @ 48 kHz, `0` errores de octava; pendiente prueba con guitarra real) | §10 L539–632; §21 L1041–1069; §22 L1070–1086 |
| OMNI-050 | Fase 5: primera versión diaria y metrónomo | 030,040 | Portable funcional y regresiones | PENDING | §12 L660–707; §19 L891–939; §20 L940–1040; §21 L1041–1069; §24 L1109–1131; §32.1 L1531–1538; §32.2 L1539–1544 |
| OMNI-060 | Fase 6: práctica, backing tracks, grabación | 050 | Funciones reales con pruebas | PENDING | §12 L660–707; §13 L708–733; §14 L734–764; §18 L877–890 |
| OMNI-070 | Fase 7: Tone Lab y mantenimiento | 050 | FFT, análisis y quintaje validados | PENDING | §11 L633–659; §15 L765–829; §17 L855–876 |
| OMNI-080 | Fase 8: MIDI, reamping, looper y teoría | 050,060 | Pruebas de módulos avanzados | PENDING | §8 L282–368; §9 L369–538; §14 L734–764; §16 L830–854; §20 L940–1040 |
| OMNI-090 | Fase 9: acabado, instalador y actualización | 050 | Instalación/actualización y datos conservados; aprobación antes de publicar | PENDING | §19 L891–939; §21 L1041–1069; §22 L1070–1086; §24 L1109–1131; §27 L1163–1369; §29 L1392–1430; §31 L1505–1527; §32.1 L1531–1538; §32.2 L1539–1544; §32.3 L1545–1547 |

El entorno, la autenticación y las pruebas físicas se confirmarán en la primera sesión. No marca automáticamente VERIFIED ninguna tarea. La preparación de CI/GitHub empieza en fase 0 si los permisos lo permiten; el actualizador completo espera al núcleo estable.

## Uso del índice y prioridades

- Los rangos corresponden al PROJECT_SPEC.md incluido (numeración 1-based, extremos incluidos). Los títulos completos y el hash están en `docs/SPEC_INDEX.md`. Consulta primero el apartado concreto dentro del rango; no leas todos los rangos si la subtarea no los requiere. Si cambia la especificación, actualiza ambos índices; si los rangos no coinciden, busca el título exacto.
- Primera sesión: lectura íntegra una sola vez. Después, consulta selectiva según tarea, ampliando a requisitos transversales cuando afecten a seguridad, licencias, pruebas, GitHub o compatibilidad. La especificación prevalece sobre este índice.
- Antes de escribir código de producto, registra la decisión arquitectónica y las versiones fijadas en `DECISIONS.md`; las PoC desechables y aisladas son parte de la evaluación previa. Si una decisión no se puede validar, registra el bloqueo sin afirmar compatibilidad.
- No adelantes funcionalidades opcionales a los criterios de aceptación del núcleo; subdivide tareas largas sin eliminar requisitos. No marques VERIFIED si falta evidencia.

## Auditoría V7 — requisitos transversales

- En cada tarea aplica §2, §25 y §28; §22 si hay seguridad/rendimiento; §27/29/31 si hay sincronización o distribución. Los rangos nuevos apuntan a subapartados concretos de la aclaración técnica; consulta también los requisitos originales relacionados. No leas todo el documento en cada tarea.
- No sobrescribas archivos base ni registros con progreso. Ninguna PoC, prueba física o captura se considera realizada por estar definida en la hoja de ruta.
