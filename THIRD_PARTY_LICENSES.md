# Licencias de terceros — OmniTube 5

Inventario real de dependencias directas, componentes incluidos en ellas y repositorios de referencia auditados localmente el 2026-12-06. Las licencias declaradas se contrastaron con los archivos `LICENSE*` y `JUCE.spdx.json` de las revisiones exactas inspeccionadas.

## 1. Dependencia directa fijada del producto

| Componente | Repositorio / Fuente | Revisión / Versión fijada | Licencia exacta | Alcance y condiciones |
|---|---|---|---|---|
| **JUCE Framework** | https://github.com/juce-framework/JUCE | `9.0.6` (`654bdbc7a9db0dae90849b44abe91f339e9f0768`, 2026-11-19) | `AGPL-3.0-only OR LicenseRef-JUCE-Commercial` (JUCE 9 EULA); ejemplos `ISC`; `extras/AudioPluginHost` `AGPL-3.0-only OR LicenseRef-JUCE-Commercial` | Framework de audio, hosting VST3 y UI nativa. Uso privado local sin distribución no exige publicación; cualquier distribución externa requiere cumplir AGPLv3 o licencia comercial JUCE 9 (§31, §32.2). |
| **Steinberg VST3 SDK** (incluido en JUCE 9.0.6) | `modules/juce_audio_processors_headless/format_types/VST3_SDK` (upstream: https://github.com/steinbergmedia/vst3sdk) | `3.8.0` (según `JUCE.spdx.json`) | `MIT` | Interfaces oficiales de alojamiento VST3. Conservar aviso MIT. |
| **Steinberg ASIO SDK** (incluido en JUCE 9.0.6, opcional) | `modules/juce_audio_devices/native/asio` (upstream: https://www.steinberg.net/developers) | `2.3` (según `JUCE.spdx.json`) | `LicenseRef-Steinberg-ASIO OR GPL-3.0-only` | Solo se enlaza si se compila con `-DOMNITUBE_ENABLE_ASIO=ON` (`JUCE_ASIO=1`, `JUCE_ASIO_USE_EXTERNAL_SDK=0`). Por defecto deshabilitado en el primer build WASAPI. Antes de distribuir binarios con ASIO bajo licencia no GPL se requiere acuerdo firmado con Steinberg (§32.2). |
| **zlib** (incluido en `juce_core`) | `modules/juce_core/zip/zlib` | `1.3.2` (según `JUCE.spdx.json`) | `Zlib` | Dependencia transitiva interna de JUCE. |
| **PitchDetectorTuner (núcleo DSP)** | `third_party/pitch-detector-tuner/` (upstream: https://github.com/mainstaudiolabs/pitch-detector-tuner) | `c66080af1f05b71de561f9300778e90cd569f639` (2026-09-02) | `MIT` (Copyright (c) 2026 Emiliano Tegli) | Integrado en `omnitube_core` para `OmniTune` (`PitchDetector.h`, `WindowedCorrelation.h`, `SignalConditioner.h`, `YinPitchDetector`, `MpmPitchDetector`). Aviso íntegro conservado en `third_party/pitch-detector-tuner/LICENSE`. Adaptación local mínima en `MpmPitchDetector.cpp:92` (`pos = 0` en lugar de `minPeriod` para no omitir el primer pico cerca de 1480 Hz). |
| **alphaTab** (`@coderline/alphatab`) | https://github.com/CoderLine/alphaTab (paquete npm `1.9.0`) | `1.9.0` (SHA-256 `e9e9b795f9803fda6cf00c0e6c8cb412c6e1033fb7979fc1bc40c1e1ecccaf35`) | `MPL-2.0` | Motor de renderizado y síntesis de tablaturas Guitar Pro / MusicXML embebido en `omnitabs_assets/vendor/` dentro del ejecutable GUI. Los archivos fuente de alphaTab se consumen sin modificar. |
| **Bravura (SMuFL)** (en `@coderline/alphatab`) | `package/dist/font/Bravura.woff2` | Incluido en `1.9.0` | `OFL-1.1` | Tipografía musical SMuFL local servida a alphaTab sin CDN. Aviso `Bravura-OFL.txt` conservado en `omnitabs_assets/vendor/`. |
| **Sonivox SoundFont** (en `@coderline/alphatab`) | `package/dist/soundfont/sonivox.sf2` | Incluido en `1.9.0` | `Apache-2.0` | SoundFont GM ligero (`1.29 MB`, fallback offline) para el sintetizador de alphaTab. Aviso `LICENSE` conservado en `omnitabs_assets/vendor/soundfont/`. |
| **FluidR3Mono GM (`FluidR3Mono_GM.sf3`)** | https://github.com/musescore/MuseScore (`share/sound/FluidR3Mono_GM.sf3`) | SHA-256 `2aacd036d7058d40a371846ef2f5dc5f130d648ab3837fe2626591ba49a71254` (`22.61 MB`, `197` presets, `1,186` muestras) | `MIT` (Frank Wen 2000–2008; Michael Cowgill 2014–2016) | Banco SoundFont 3 equilibrado de calidad para OmniTabs. Aviso `FluidR3Mono_License.md` conservado íntegramente en `omnitabs_assets/vendor/soundfont/`. |
| **MS Basic (`MS_Basic.sf3`)** | https://github.com/musescore/MuseScore (`share/sound/MS Basic.sf3`) | SHA-256 `5ea2375e8bd7d8e71def1036978c1621e85b66934169b6a2744b27b9b3c2d99c` (`48.90 MB`, `309` presets, `2,194` muestras) | `MIT` (MuseScore / S. Christian Collins / Frank Wen / contribuidores) | Banco SoundFont 3 de alta calidad para OmniTabs. Aviso `MS_Basic_License.md` conservado íntegramente en `omnitabs_assets/vendor/soundfont/`. |
| **Microsoft.Web.WebView2 SDK** | https://www.nuget.org/packages/Microsoft.Web.WebView2 | `1.0.2903.40` (SHA-256 `ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74`) | `BSD-3-Clause` | Headers nativos (`WebView2.h`, `WebView2EnvironmentOptions.h`) y cargador estático (`WebView2LoaderStatic.lib`) enlazados solo en `OmniTube5` para alojar Edge WebView2 en la pestaña OmniTabs. |
| **Songsterr → alphaTab Converter (`songsterr.js`)** | Adaptado del diseño de https://github.com/nparbs/tabplayer (`public/songsterr.js`) | `assets/omnitabs/vendor/songsterr.js` | `MIT` | Conversor JS puro de metadatos/pistas Songsterr a `alphaTab.model.Score` + exportación `.gp` (`Gp7Exporter`) integrado como proveedor comunitario opcional en OmniTabs. Conservar cabecera MIT. |

> **Nota sobre compatibilidad de licencias (§31, §32.2):** OmniTube 5 es actualmente un proyecto privado en desarrollo local. No se adopta ninguna licencia de distribución pública sin aprobación explícita del usuario. Si en el futuro se distribuye fuera del uso personal, deberá decidirse formalmente entre cumplimiento íntegro AGPLv3/GPLv3 o licencias comerciales (JUCE 9 + Steinberg ASIO).

## 2. Repositorios de referencia locales evaluados (excluidos de Git en `references/`)

Estos repositorios se inspeccionaron únicamente como referencia técnica y **no** forman parte del código distribuido ni del árbol versionado:

| Referencia | URL oficial | Commit auditado | Licencia verificada | Decisión |
|---|---|---|---|---|
| **AmpForge** | https://github.com/sakku116/ampforge | `77032009b14e7d91a95d557d59bdc5297f6a456a` | `AGPL-3.0` | Solo referencia arquitectónica (patrón `ScanWorker` y ciclo de vida VST3). No se hace fork. |
| **Plectrify** | https://github.com/patrickiel/plectrify | `ed4baf2619002bbc9509b4ad90f62f23d8006e0e` | `AGPL-3.0` | Solo referencia funcional. Descartada su arquitectura Svelte/WebView2. |
| **PitchDetectorTuner** | https://github.com/mainstaudiolabs/pitch-detector-tuner | `c66080af1f05b71de561f9300778e90cd569f639` | `MIT` (Copyright (c) 2026 Emiliano Tegli) | Candidato aprobado para reutilizar su núcleo DSP sin dependencias (`Source/DSP/`) en Fase 4 (`OMNI-040`), conservando íntegramente su aviso MIT. |
| **GuitarToolkit** | https://github.com/LuTiK1984/GuitarToolkit | `e28150fb7d585c12e4d537763ef0b13d5372de68` | `MIT` (Copyright (c) 2026 LuTiK1984) | Pospuesto a Fase 8 (`OMNI-080`) solo como referencia algorítmica de teoría/práctica (no mezclar C#/WPF con C++/JUCE). |

## 3. Software y marcas de terceros del usuario (nunca redistribuidos)

- **IK Multimedia AmpliTube 5** (instalación local legítima v5.10.9): usado únicamente a través de interfaces oficiales (ejecutable standalone y plugin VST3). OmniTube 5 no incluye, modifica ni redistribuye binarios, presets, modelos ni logotipos de IK Multimedia.
- **Behringer UMC ASIO Driver**: controlador de audio instalado por el usuario; nunca se redistribuye ni se modifica.
- VST y ASIO son marcas registradas de Steinberg Media Technologies GmbH.
- **Dependencias opcionales de IA local (instaladas bajo demanda fuera del repositorio vía `scripts/setup-local-ai.ps1 -AcceptDownload`, NO redistribuidas en el binario ni en Git)**:
  - **PyTorch / torchaudio (`cu128`)**: licencia `BSD-3-Clause` (`https://pytorch.org/`).
  - **Demucs v4 (`htdemucs_6s`)**: Meta AI Research, licencia `MIT` (`https://github.com/facebookresearch/demucs`); verificar condiciones de pesos antes de cualquier redistribución.
  - **NumPy / SoundFile**: licencias `BSD-3-Clause`.
