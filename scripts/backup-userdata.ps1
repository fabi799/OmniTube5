#Requires -Version 5.1
<#
.SYNOPSIS
    Safe local backup and restore utility for OmniTube 5 user data (%LOCALAPPDATA%\OmniTube5).
    Preserves scenes, guitar profiles, settings, OmniTabs library/SyncMaps/mixes/SoundFonts,
    practice history, and recordings. Never modifies AmpliTube 5 original presets.
#>

param(
    [switch]$Backup,
    [switch]$Restore,
    [string]$SourceDataDir = (Join-Path $env:LOCALAPPDATA "OmniTube5"),
    [string]$OutputDir = (Join-Path $env:USERPROFILE "Documents\OmniTube5_Backups"),
    [string]$BackupZip = "",
    [string]$TargetDataDir = "",
    [switch]$ForceOverwrite
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

if (-not $Backup -and -not $Restore) {
    Write-Host "Uso:" -ForegroundColor Cyan
    Write-Host "  Copia de seguridad: .\scripts\backup-userdata.ps1 -Backup [-OutputDir <carpeta>]"
    Write-Host "  Restauracion:       .\scripts\backup-userdata.ps1 -Restore -BackupZip <archivo.zip> -TargetDataDir <carpeta>"
    exit 0
}

if ($Backup) {
    if (-not (Test-Path -LiteralPath $SourceDataDir)) {
        throw "No existe la carpeta de datos de usuario: $SourceDataDir"
    }

    $running = @(Get-Process -Name "OmniTube5" -ErrorAction SilentlyContinue)
    if ($running.Count -gt 0) {
        Write-Warning "OmniTube 5 esta abierto. Para garantizar consistencia total, cierra la aplicacion antes de respaldar."
    }

    New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
    $stamp = (Get-Date).ToString("yyyyMMdd_HHmmss")
    $stage = Join-Path ([System.IO.Path]::GetTempPath()) ("omnitube5_backup_" + [Guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Force -Path $stage | Out-Null

    try {
        # Copy user data excluding ephemeral WebView2 browser cache/profile
        $excludeDirs = @("webview2_profile", "downloads")
        Get-ChildItem -LiteralPath $SourceDataDir | ForEach-Object {
            if ($_.PSIsContainer -and ($excludeDirs -contains $_.Name)) { return }
            $dst = Join-Path $stage $_.Name
            if ($_.PSIsContainer) {
                Copy-Item -LiteralPath $_.FullName -Destination $dst -Recurse -Force
                foreach ($ex in $excludeDirs) {
                    $nested = Join-Path $dst $ex
                    if (Test-Path -LiteralPath $nested) { Remove-Item -LiteralPath $nested -Recurse -Force }
                }
            } else {
                Copy-Item -LiteralPath $_.FullName -Destination $dst -Force
            }
        }

        $repoRoot = Split-Path -Parent $PSScriptRoot
        $appVersion = "0.6.0"
        $verPath = Join-Path $repoRoot "VERSION"
        if (Test-Path -LiteralPath $verPath) {
            $v = (Get-Content -Raw -LiteralPath $verPath).Trim()
            if ($v -ne "") { $appVersion = $v }
        }

        $manifest = [ordered]@{
            appName            = "OmniTube 5"
            appVersion         = $appVersion
            createdUtc         = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")
            storageFormat      = "Atomic JSON + managed files (no SQLite)"
            schemaVersions     = [ordered]@{
                AppSettings      = 2
                SongLibrary      = 2
                SyncMap          = 1
                TrackMixerModel  = 1
                SoundFontManager = 1
                SceneManager     = 1
            }
        }
        $manifest | ConvertTo-Json -Depth 5 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $stage "backup-manifest.json")

        $zipPath = Join-Path $OutputDir "OmniTube5-v$appVersion-userdata-$stamp.zip"
        if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
        Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zipPath
        $sha = (Get-FileHash -Algorithm SHA256 -LiteralPath $zipPath).Hash.ToLowerInvariant()
        Write-Host "[OK] Copia de seguridad creada: $zipPath" -ForegroundColor Green
        Write-Host "[OK] SHA-256: $sha" -ForegroundColor Cyan
    } finally {
        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    }
    exit 0
}

if ($Restore) {
    if ($BackupZip -eq "" -or -not (Test-Path -LiteralPath $BackupZip)) {
        throw "Indica un archivo -BackupZip valido."
    }
    if ($TargetDataDir -eq "") {
        throw "Por seguridad, indica explicitamente -TargetDataDir (p. ej. una carpeta temporal o %LOCALAPPDATA%\OmniTube5 con -ForceOverwrite)."
    }

    $realUserData = [System.IO.Path]::GetFullPath((Join-Path $env:LOCALAPPDATA "OmniTube5")).TrimEnd('\')
    $normTarget   = [System.IO.Path]::GetFullPath($TargetDataDir).TrimEnd('\')
    if ($normTarget -ieq $realUserData -and -not $ForceOverwrite) {
        throw "Seguridad: para restaurar sobre %LOCALAPPDATA%\OmniTube5 debes cerrar OmniTube 5 y pasar -ForceOverwrite."
    }

    New-Item -ItemType Directory -Force -Path $TargetDataDir | Out-Null
    Expand-Archive -LiteralPath $BackupZip -DestinationPath $TargetDataDir -Force
    Write-Host "[OK] Datos restaurados en: $TargetDataDir" -ForegroundColor Green
    exit 0
}
