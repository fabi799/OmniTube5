# OmniTube 5 — Professional Guitar Workstation

Aplicación nativa de escritorio para Windows 11 x64 que centraliza la conexión de guitarra eléctrica, el motor de amplificación **AmpliTube 5** (instalación legítima del usuario), la recuperación segura de presets/escenas y herramientas de afinación, práctica y análisis.

> **Estado actual (`0.1.0-dev`):** Fases 0 a 9 implementadas con compilación verificada en Windows 11 x64 (Debug WASAPI y Release ASIO), **54/54 suites automatizadas PASS** (incluyendo pruebas de actualización ECDSA P-256/SHA-256 y soak de 10 000 bloques RT), sonda VST3 real contra `AmpliTube 5.vst3` v5.10.9, paquete portable + instalador por usuario y CI GitHub Actions con SHAs fijados. Pendiente únicamente la verificación física local con Behringer UMC204HD + guitarra real + aprobación explícita para publicar la primera Release estable.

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
powershell -ExecutionPolicy Bypass -File .\scripts\install.ps1 -PackageZip .\dist\development\OmniTube5-0.1.0-dev-win-x64-portable.zip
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
- **Tablaturas interactivas offline**: importa archivos Guitar Pro (`.gp`, `.gpx`, `.gp5`, `.gp4`, `.gp3`) y MusicXML (`.musicxml`, `.xml`, `.mxl`) arrastrando y soltando o desde `+ Importar Tab`, o prueba el riff original incluido con `Cargar Demo`. Los archivos originales del usuario nunca se modifican.
- **Reproducción sincronizada (3 modos)**: sintetizador offline **alphaTab 1.9.0** (`Bravura` + `sonivox.sf2`), **Audio Local post-VST3** (toca encima a través de **AmpliTube 5 VST3** sin conflictos de audio) y **YouTube IFrame Player oficial** visible.
- **Sync Map Editor y alineador DTW**: ancla compases manualmente (`+ Anclar compas`, `Lead-in`, `Undo`/`Redo`) o ejecuta `Alinear (DTW)` sobre audio local fuera del hilo de audio para revisión manual.
- **Integración con el Rig**: asocia cada canción a una escena de **AmpliTube 5** y cárgala en 1 clic desde el panel derecho.
