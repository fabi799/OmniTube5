# HANDOFF — OmniTube 5

- **Fecha de última actualización**: 2026-12-07
- **Versión del proyecto**: `0.1.0-dev` (definida en `VERSION`)
- **Rama y último commit relevante**: `main` sincronizada con remoto privado `origin` (`https://github.com/fabi799/OmniTube5.git`, `isPrivate: true`); hito final de **Fase 9 (`OMNI-090` — Acabado profesional, Actualizador CNG ECDSA/SHA-256, Instalador Windows, CI con SHAs fijados, Soak 10 000 bloques y Manual en español)** listo para commit y push.
- **Fase activa**: **Todas las fases de desarrollo (Fases 0 a 9: `OMNI-000`–`OMNI-090`) completadas a nivel de código, compilación y pruebas automatizadas/E2E locales**.
- **Estado exacto de tareas**:
  - `OMNI-000`, `OMNI-001`, `OMNI-002`, `OMNI-003`: **VERIFIED**
  - `OMNI-010`–`OMNI-090`: **IMPLEMENTED** (compilaciones Debug WASAPI y Release ASIO, **54/54 suites automatizadas** incluyendo soak de 10 000 bloques RT y aceptación de actualización CNG ECDSA P-256/SHA-256, arranque real GUI de Debug y `dist/stable`, empaquetado portable + instalador + `update-manifest.json`, prueba E2E real de instalación/actualización/desinstalación preservando datos de usuario y sonda real `OmniTube5Vst3Probe` VERIFIED; pendientes únicamente pruebas físicas con **Behringer UMC204HD** + micrófono + guitarra **Squier Affinity Stratocaster HSS** + preset real de AmpliTube 5, y aprobación explícita del usuario para etiquetar/publicar la primera Release estable).
- **Archivos creados/modificados en este hito (`OMNI-090`)**:
  - `src/core/AppPaths.h/.cpp` (`getUpdatesDir()`), `src/core/AppSettings.h/.cpp` (migración `schemaVersion` 1 -> 2 con respaldo `settings.schema1.bak.json`, modos visuales y configuración de actualizaciones)
  - `src/updater/UpdateManager.h/.cpp` (SemVer 2.0, canales, verificación Windows CNG `bcrypt.dll` ECDSA P-256 + SHA-256 streaming, Windows Credential Manager, `UpdateSafetyGuard`, staging y rollback atómico)
  - `src/ui/SettingsComponent.h/.cpp` (2 sub-pestañas: «General y Diagnóstico» y «Actualizaciones y Rendimiento»), `src/ui/MainComponent.h/.cpp` (`TooltipWindow`, atajos globales `Ctrl+M`/`F12`/`Ctrl+1..8`/`F2`/`Ctrl+Shift+C`/`Ctrl+Shift+L`, modo compacto y modo bajo consumo visual 10 Hz), `src/main.cpp` (traspaso seguro «Instalar al cerrar» tras liberar audio y VST3), `CMakeLists.txt` (enlace `Bcrypt` y `Advapi32`)
  - `scripts/install.ps1`, `scripts/uninstall.ps1`, `scripts/sign-manifest.ps1`, `scripts/OmniTube5.iss`, `scripts/package.ps1`
  - `.github/workflows/ci.yml` (`contents: read`) y `.github/workflows/release.yml` (manual `--draft`) con SHAs completos de 40 caracteres verificados
  - `tests/CoreTests.cpp` (`SemanticVersionAndChannelTests`, `UpdateCryptoAndManifestTests`, `UpdateSafetyGuardAndMigrationTests`, `ProlongedAudioSoakTests`)
  - `docs/MANUAL_USUARIO.md`, `DECISIONS.md` (`ADR-0002`), `README.md`, `KNOWN_ISSUES.md`, `ARCHITECTURE.md`, `TEST_REPORT.md`, `CHANGELOG.md`, `ROADMAP.md`, `HANDOFF.md`
- **Funcionalidades realmente verificadas**:
  - Compilación Debug WASAPI y Release ASIO x64 sin errores.
  - `OmniTube5Tests`: **54/54 suites PASS (0 fallos)** en Debug (`2.24 s`) y Release (`0.75 s`).
  - Arranque real de GUI verificado: `build/Debug/OmniTube5.exe` y `dist/stable/OmniTube5.exe` (`GUI OK, Responding=True`).
  - Empaquetado completo: `dist/development/OmniTube5-0.1.0-dev-win-x64-portable.zip` (`SHA-256: 2da4c8572aab58163397df0c4434fc6893ff2c2683de600f1a8846e76301835a`), `OmniTube5-0.1.0-dev-win-x64-installer.zip`, `update-manifest.json`, `SHA256SUMS.txt` y `RELEASE_NOTES.md`.
  - Prueba E2E real de firma ECDSA P-256 + `install.ps1` + upgrade con rollback + `uninstall.ps1` preservando `%LOCALAPPDATA%\OmniTube5\`: **PASS**.
  - Regresión `OmniTube5Vst3Probe.exe` contra `AmpliTube 5.vst3` v5.10.9: **PASS** (`deltaRMS = 0.00 dB`, `13752` bytes, `7` muestras de latencia).
- **Estado de compilación**: **VERDE (Debug WASAPI y Release ASIO x64)**.
- **Último ejecutable estable disponible**: `dist/stable/OmniTube5.exe` + `dist/stable/OmniTube5ScanWorker.exe` (Release x64 con WASAPI + ASIO).
- **Errores pendientes**: ninguno en compilación ni pruebas automatizadas.
- **Próximas acciones recomendadas (requieren participación del usuario)**:
  1. Verificación física guiada con **Behringer UMC204HD** + micrófono + **Squier Affinity Stratocaster HSS** + **AmpliTube 5** (aislamiento de canal, latencia ASIO, guardado/recuperación de escena real y afinador) para promover `OMNI-010`–`OMNI-090` a `VERIFIED`.
  2. Generar clave de firma ECDSA P-256 local fuera del repo (`scripts/sign-manifest.ps1 -GenerateKeys`) si se desea habilitar firma de producción en Releases.
  3. Aprobación explícita del usuario para fijar versión `1.0.0` y publicar la primera Release estable.
