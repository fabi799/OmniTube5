# RECOVERY_V0.5.0 — Procedimiento de recuperación de OmniTube 5 v0.5.0

Este documento permite recuperar de forma exacta y segura el estado consolidado **OmniTube 5 v0.5.0** antes de iniciar el desarrollo de módulos avanzados de IA local (`docs/specs/next/`).

## 1. Identificación del punto de recuperación

- **Repositorio privado**: `https://github.com/fabi799/OmniTube5`
- **Release GitHub**: `https://github.com/fabi799/OmniTube5/releases/tag/v0.5.0`
- **Etiqueta Git anotada**: `v0.5.0`
- **Rama de mantenimiento**: `release/0.5`
- **Commit exacto**: consultar `git rev-list -n 1 v0.5.0` (registrado en `HANDOFF.md` y en las notas de la Release `v0.5.0`).

## 2. Descarga del instalador y verificación de SHA-256

Descarga desde la Release `v0.5.0` los archivos `OmniTube5-0.5.0-win-x64-installer.zip` (o `OmniTube5-0.5.0-win-x64-portable.zip`) y `SHA256SUMS.txt` y comprueba la integridad en PowerShell 5.1:

```powershell
Get-FileHash -Algorithm SHA256 .\OmniTube5-0.5.0-win-x64-installer.zip
Get-Content .\SHA256SUMS.txt
```

> **Nota de seguridad**: el hash SHA-256 verifica integridad frente a alteraciones o corrupción en descarga, pero no sustituye a una firma digital comercial Authenticode.

## 3. Copia de seguridad de datos actuales antes de reinstalar

Cierra OmniTube 5 por completo y ejecuta el script incluido en el repositorio:

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\backup-userdata.ps1 -Backup
```

Esto crea un ZIP con fecha y hora en `%USERPROFILE%\Documents\OmniTube5_Backups\` junto con `backup-manifest.json` (`appVersion: 0.5.0`, `AppSettings: v2`, `SongLibrary: v2`, `SyncMap: v1`, `TrackMixerModel: v1`, `SoundFontManager: v1`).
Los datos de usuario residen en `%LOCALAPPDATA%\OmniTube5\` (`config/`, `scenes/`, `backups/`, `practice/`, `recordings/`, `omnitabs/`). Los presets originales de AmpliTube 5 en `Documentos\IK Multimedia\AmpliTube 5\Presets\` nunca se modifican.

## 4. Restauración de datos compatibles con v0.5.0 (solo si una versión futura migró esquemas)

Si una versión futura (`> 0.5.0`) migró formatos de almacenamiento y deseas volver a la copia de v0.5.0:

```powershell
# Prueba primero en una carpeta temporal:
powershell -ExecutionPolicy Bypass -File .\scripts\backup-userdata.ps1 -Restore -BackupZip "<ruta_backup.zip>" -TargetDataDir "$env:TEMP\omnitube5_restore_check"

# Solo cuando hayas verificado el contenido y con OmniTube 5 cerrado:
powershell -ExecutionPolicy Bypass -File .\scripts\backup-userdata.ps1 -Restore -BackupZip "<ruta_backup.zip>" -TargetDataDir "$env:LOCALAPPDATA\OmniTube5" -ForceOverwrite
```

## 5. Reinstalación segura de v0.5.0 sin destruir datos

1. Descomprime `OmniTube5-0.5.0-win-x64-installer.zip` en una carpeta temporal.
2. Ejecuta `Install-OmniTube5.cmd` o:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\install.ps1 -SourceDir .
   ```
3. El instalador guarda un respaldo de la versión anterior en `%LOCALAPPDATA%\Programs\OmniTube5\rollback\`, instala v0.5.0 y **preserva intacto `%LOCALAPPDATA%\OmniTube5\`**.
4. Al abrir v0.5.0, en `Ajustes -> Actualizaciones`, verifica que «Comprobar al iniciar» no fuerce una actualización automática a una rama futura si deseas permanecer en v0.5.0.

## 6. Recuperación del código fuente en carpeta separada (sin alterar trabajo posterior)

Para inspeccionar o compilar exactamente el código de `v0.5.0` sin tocar tu rama de trabajo actual:

```powershell
git fetch origin --tags
git worktree add --detach ..\OmniTube5-v0.5.0 v0.5.0
```

Cuando termines, puedes eliminar el worktree temporal con `git worktree remove ..\OmniTube5-v0.5.0`.

## 7. Compilación reproducible y comprobaciones básicas tras restaurar

Desde `..\OmniTube5-v0.5.0` (con MSVC x64 `14.44`, CMake `>= 3.22`, Ninja y Windows 11 SDK):

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config Release -EnableAsio -PromoteStable
powershell -ExecutionPolicy Bypass -File .\scripts\test.ps1 -Config Release
.\build\Release\OmniTube5Vst3Probe.exe
```

Criterio de verificación tras restaurar: `66/66` suites PASS en `OmniTube5Tests`, `OmniTube5Vst3Probe` PASS (`deltaRMS = 0.00 dB`) y `dist\stable\OmniTube5.exe` mostrando `v0.5.0 (WASAPI+ASIO)`.
