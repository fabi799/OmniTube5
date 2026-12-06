# Referencias locales — OmniTube5

Consulta primero los candidatos de prioridad alta que correspondan a la tarea activa. Los nombres de carpeta coinciden con el descargador. No hay compatibilidad ni reutilización garantizadas.

| Carpeta en `references/` | Repositorio oficial | Prioridad | Licencia orientativa | Qué evaluar |
|---|---|---|---|---|
| `AmpForge/` | [sakku116/ampforge](https://github.com/sakku116/ampforge) | Alta | AGPL-3.0 | Candidato a base de audio: host VST3, ASIO, editor, estados y escaneo. Validar AmpliTube real. No adoptar sin resolver licencias. |
| `Plectrify/` | [patrickiel/plectrify](https://github.com/patrickiel/plectrify) | Alta | AGPL-3.0 | Alternativa para sesiones, cadenas, afinador, metrónomo y looper; evaluar coste de adaptar su interfaz. |
| `JUCE/` | [juce-framework/JUCE](https://github.com/juce-framework/JUCE) | Alta | AGPL/comercial, verificar revisión | SDK y ejemplo AudioPluginHost. Elegir versión fijada; no asumir que la revisión descargada es la dependencia definitiva. |
| `PitchDetectorTuner/` | [mainstaudiolabs/pitch-detector-tuner](https://github.com/mainstaudiolabs/pitch-detector-tuner) | Alta | MIT (núcleo DSP) | YIN/MPM reutilizable si supera las pruebas de afinación. Revisar licencia de todos los archivos y dependencias. |
| `GuitarToolkit/` | [LuTiK1984/GuitarToolkit](https://github.com/LuTiK1984/GuitarToolkit) | Posterior | MIT | Herramientas de teoría/práctica. No es un host VST3; evitar duplicar frameworks. |

Revisa README, LICENSE y avisos de terceros antes de incorporar código. Fija una revisión compatible, documenta las pruebas en DECISIONS.md y TEST_REPORT.md. No subas `references/` al repositorio de producto. Las licencias AGPL/GPL y MPL requieren una evaluación de sus obligaciones concretas. No copies código sin permiso.

Ruta oficial del ejemplo: https://github.com/juce-framework/JUCE/tree/master/extras/AudioPluginHost (revisar LICENSE.md completo de JUCE antes de elegir versión).

Orden de evaluación: JUCE/AudioPluginHost y PoC VST3; AmpForge o Plectrify como alternativas sujetas a licencia; núcleo DSP MIT después; GuitarToolkit solo cuando proceda. No es necesario integrar los cinco.

Los enlaces de los candidatos se revisaron el 2026-12-05 en sus páginas públicas. No se descargó, compiló ni auditó su código completo. La licencia aplicable es la de los archivos y revisiones efectivamente utilizados, no esta tabla.
