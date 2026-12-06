# OmniTube 5 — Professional Guitar Workstation

Aplicación nativa de escritorio para Windows 11 x64 que centraliza la conexión de guitarra eléctrica, el motor de amplificación **AmpliTube 5** (instalación legítima del usuario), la recuperación segura de presets/escenas y herramientas de afinación, práctica y análisis.

> **Estado actual (`0.1.0-dev`):** Fase 0 completada a nivel documental y de infraestructura C++20/JUCE 9.0.6/CMake. La compilación local y la PoC VST3 están pendientes de instalar el toolchain C++ (MSVC Build Tools + Windows SDK + CMake).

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

# Empaquetar versión portable ZIP + SHA256SUMS.txt
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -Config Release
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
