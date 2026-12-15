# OmniTube 5 — Professional Guitar Workstation

Aplicación nativa de escritorio para Windows 11 x64 que centraliza la conexión de guitarra eléctrica, el motor de amplificación **AmpliTube 5** y **TONEX** (instalaciones legítimas del usuario), la recuperación segura de presets/escenas y herramientas de afinación, tablaturas interactivas, práctica y análisis.

> **Estado actual (`0.6.0` estable):** Compilación Release x64 ASIO verificada, **82/82 suites automatizadas PASS**, sonda VST3 real dual (`AmpliTube 5.vst3` v5.11.0 y `TONEX.vst3` v2.3.1, `deltaRMS = 0.00 dB`), optimizaciones de arranque/reposo e instrumentación RT lock-free, OmniTabs con banco único realista `FluidR3_GM.sf2`, importador opcional Songsterr optimizado y reproducción sincronizada en YouTube IFrame verificada en vivo. *Nota honesta:* la verificación física en directo con Behringer UMC204HD + guitarra real sigue marcada para comprobación local del usuario.

## Manual de usuario

- Consulta [docs/MANUAL_USUARIO.md](docs/MANUAL_USUARIO.md) para la guía completa en español (instalación, aislamiento guitarra/micrófono en UMC204HD, AmpliTube 5 VST3 y escenas, OmniTune, Práctica, Tone Lab, Looper/Reamping/MIDI/Mástil, actualizaciones y atajos de teclado).

## Requisitos previos para compilar (Windows x64)

- **Windows 10/11 x64**
- **Visual Studio 2022 o 2026 Build Tools** con carga de trabajo *Desarrollo para el escritorio con C++* y **Windows 10/11 SDK**
- **CMake 3.22 o superior**
- **Git** (ya instalado en el entorno actual)
- Opcional para pruebas reales: **Behringer UMC204HD** (driver `UMC ASIO Driver`) e instalación legítima de **IK Multimedia AmpliTube 5**

## Comprobación del entorno

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\setup.ps1
```

Este script es estrictamente de solo lectura: verifica herramientas instaladas, rutas de AmpliTube 5, driver ASIO registrado y referencia local de JUCE, y muestra los comandos exactos en caso de faltar el toolchain C++.

## Compilación y pruebas

```powershell
# Compilación inicial WASAPI (Debug x64), reutilizando JUCE local si está disponible
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Debug -JuceDir .\references\JUCE

# Compilación Release x64 con soporte ASIO nativo (headers ASIO incluidos en JUCE 9.0.6)
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Release -EnableAsio -JuceDir .\references\JUCE

# Ejecutar pruebas automatizadas (CTest + OmniTube5Tests)
powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Debug

# Empaquetar versión portable ZIP, paquete instalador, update-manifest.json y SHA256SUMS.txt
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -Config Release

# Instalar por usuario en %LOCALAPPDATA%\Programs\OmniTube5 (preserva datos de usuario)
powershell -ExecutionPolicy Bypass -File .\scripts\install.ps1 -PackageZip .\dist\stable\OmniTube5-0.6.0-win-x64-portable.zip
```

Las compilaciones de desarrollo se guardan en `dist/development/<Config>/`. La carpeta `dist/stable/` no se sobrescribe automáticamente salvo que se promueva explícitamente tras verificación.

## Seguridad de archivos y datos de usuario

- Los datos propios de OmniTube 5 se almacenan en `%LOCALAPPDATA%\OmniTube5\`, fuera de la carpeta de instalación y fuera de Git.
- La biblioteca original de presets de AmpliTube 5 (`Documents\IK Multimedia\AmpliTube 5\Presets`) se trata en **modo solo lectura** por defecto y nunca se modifica ni se sube a Git.
- El motor de audio arranca **silenciado** por defecto y dispone de mute de emergencia siempre visible.

## Documentación de continuidad

- [PROJECT_SPEC.md](PROJECT_SPEC.md) — Especificación maestra del proyecto.
- [AGENTS.md](AGENTS.md) — Instrucciones permanentes y protocolo de desarrollo.
- [ROADMAP.md](ROADMAP.md) — Hoja de ruta, dependencias y estado real de tareas.
- [HANDOFF.md](HANDOFF.md) — Punto exacto de reanudación entre sesiones.
- [DECISIONS.md](DECISIONS.md) — Registro de decisiones arquitectónicas (ADR).
- [ARCHITECTURE.md](ARCHITECTURE.md) — Diseño de módulos, hilos y recuperación segura.
- [TEST_REPORT.md](TEST_REPORT.md) — Registro real de comprobaciones y pruebas.
- [KNOWN_ISSUES.md](KNOWN_ISSUES.md) — Limitaciones y bloqueos activos.
- [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) — Dependencias y obligaciones de licencia.


## Módulo integrado OmniTabs (`Ctrl+9`)

OmniTube 5 integra **OmniTabs** directamente como novena pestaña del workstation:
- **Tablaturas interactivas offline**: importa archivos Guitar Pro (`.gp`, `.gpx`, `.gp5`, `.gp4`, `.gp3`) y MusicXML (`.musicxml`, `.xml`, `.mxl`) desde `+ Archivos`, `Carpeta`, `ZIP` o el buscador comunitario opcional **`+ Songsterr`** (con descarga paralela, selector de pista inicial y guardado local `.gp`). Los archivos originales del usuario nunca se modifican.
- **Reproducción sincronizada (3 modos)**: sintetizador offline **alphaTab 1.9.0** (`Bravura` + banco realista único **`FluidR3_GM.sf2`** v3.1 MIT), **Audio Local post-VST3** (coexiste con **AmpliTube 5 / TONEX VST3**) y **YouTube IFrame Player oficial** visible con conmutación en 1 clic (`YouTube real` / `Audio: Sinte HQ`) y cursor continuo a 60 fps.
- **Mezclador real por pista y Sync Map**: Mute/Solo/Multi-Solo y volumen `0–150%` en vivo, editor manual de `SyncMap` (`+ Anclar compas`, `Lead-in`, `Undo`/`Redo`) y alineador DTW offline para audio local.
- **Integración con el Rig**: asocia cada canción a una escena de **AmpliTube 5** o **TONEX** y cárgala en 1 clic desde el panel derecho.
