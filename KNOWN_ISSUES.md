# Errores conocidos y limitaciones — OmniTube 5

Registro vivo de bloqueos técnicos, limitaciones arquitectónicas y riesgos conocidos.

## Bloqueos activos del entorno local (2026-12-06)

1. **Sin toolchain C++20 / MSVC / Windows SDK / CMake instalado localmente**
   - **Impacto**: impide compilar y ejecutar en esta máquina la PoC de `OMNI-001`, el ejecutable `OmniTube5.exe` y las pruebas `OmniTube5Tests.exe` (`OMNI-002`).
   - **Causa verificada**: no existen Visual Studio / Build Tools (`cl.exe`), cabeceras/bibliotecas de Windows SDK ni `cmake.exe` en `C:\` o `D:\`.
   - **Acción requerida**: autorización del usuario para instalar Visual Studio Build Tools (workload C++ + Windows 11 SDK) y CMake (o instalación manual siguiendo `scripts/setup.ps1`). No se instala automáticamente (§21, §25).

2. **GitHub CLI (`gh`) no autenticado**
   - **Impacto**: impide verificar identidad de cuenta, crear/vincular el repositorio privado remoto `OmniTube5` y sincronizar commits mediante `push`.
   - **Mitigación**: el desarrollo continúa localmente en el repositorio Git local (`main`) conforme a §28 y §29.
   - **Acción requerida**: ejecutar `gh auth login` cuando el usuario desee habilitar la sincronización remota.

3. **Workflow de GitHub Actions (`.github/workflows/ci.yml`) pospuesto**
   - **Motivo**: §31 exige fijar acciones externas a commits SHA completos de 40 caracteres y no inventar SHAs ni activar CI antes de verificar el build local.

## Limitaciones arquitectónicas documentadas

4. **Alojamiento VST3 en proceso (§8.2, §32.1)**
   - Un fallo nativo dentro de un plugin VST3 alojado en proceso puede provocar el cierre inesperado de OmniTube 5.
   - Mitigado mediante escaneo en subproceso (Fase 2), `RecoveryJournal` con marcador previo y arranque en Modo Seguro sin autorrecarga en bucle.

5. **Licencias de JUCE 9.0.6 y ASIO SDK 2.3 (§31, §32.2)**
   - JUCE 9.0.6 es `AGPL-3.0-only OR LicenseRef-JUCE-Commercial`; el ASIO SDK 2.3 incluido es `LicenseRef-Steinberg-ASIO OR GPL-3.0-only`.
   - El build por defecto compila con WASAPI (`OMNITUBE_ENABLE_ASIO=OFF`); habilitar ASIO (`-EnableAsio`) es válido para uso personal local, pero cualquier distribución pública requerirá decisión explícita de licencia.

6. **SmartScreen y ejecutables sin firma Authenticode (§27.6)**
   - Las compilaciones locales y futuras distribuciones sin certificado Authenticode de confianza pública mostrarán advertencias de Windows SmartScreen.

7. **Carga programática de presets de AmpliTube 5 pendiente de prueba en ejecución (§9.4)**
   - No se asume que los archivos de disco en `AmpliTube 5\Presets` puedan cargarse mediante API programática directa; se verificará en la PoC VST3 de `OMNI-001`/`OMNI-020`, manteniendo como flujo seguro la selección en el editor nativo y captura de estado VST3 opaco.
