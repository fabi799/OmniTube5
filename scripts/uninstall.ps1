#Requires -Version 5.1
<#
.SYNOPSIS
    Per-user Windows x64 uninstaller for OmniTube 5.
    BY DEFAULT preserves %LOCALAPPDATA%\OmniTube5\ (scenes, recordings, audio settings, profiles).
    Never touches AmpliTube 5 presets or installation.
#>

param(
    [string]$InstallDir = (Join-Path $env:LOCALAPPDATA "Programs\OmniTube5"),
    [switch]$RemoveUserData,
    [switch]$NoShortcuts,
    [switch]$SkipRegistry
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$userDataRoot = Join-Path $env:LOCALAPPDATA "OmniTube5"

if (-not $NoShortcuts) {
    $startMenuDir = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\OmniTube 5"
    if (Test-Path -LiteralPath $startMenuDir) { Remove-Item -LiteralPath $startMenuDir -Recurse -Force }
    $deskShortcut = Join-Path ([Environment]::GetFolderPath("Desktop")) "OmniTube 5.lnk"
    if (Test-Path -LiteralPath $deskShortcut) { Remove-Item -LiteralPath $deskShortcut -Force }
}

if (-not $SkipRegistry) {
    $regPath = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\OmniTube5"
    if (Test-Path $regPath) { Remove-Item -Recurse -Force $regPath }
}

if (Test-Path -LiteralPath $InstallDir) {
    $normInstall = [System.IO.Path]::GetFullPath($InstallDir).TrimEnd('\')
    $normUserData = [System.IO.Path]::GetFullPath($userDataRoot).TrimEnd('\')
    if ($normInstall -ieq $normUserData) {
        throw "Seguridad: InstallDir coincide con los datos de usuario. Cancelando eliminacion."
    }
    Remove-Item -LiteralPath $InstallDir -Recurse -Force
    Write-Host "[OK] Binarios de OmniTube 5 eliminados de: $InstallDir" -ForegroundColor Green
}

if ($RemoveUserData) {
    if (Test-Path -LiteralPath $userDataRoot) {
        Remove-Item -LiteralPath $userDataRoot -Recurse -Force
        Write-Host "[AVISO] Datos de usuario eliminados por solicitud explicita (-RemoveUserData): $userDataRoot" -ForegroundColor Yellow
    }
} else {
    Write-Host "[OK] Datos de usuario CONSERVADOS intactos en: $userDataRoot" -ForegroundColor Cyan
}

exit 0
