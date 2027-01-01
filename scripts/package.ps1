#Requires -Version 5.1
<#
.SYNOPSIS
    Packages Release x64 OmniTube 5 deliverables:
    - Portable ZIP
    - Offline Installer ZIP (with install.ps1, uninstall.ps1, Install-OmniTube5.cmd)
    - Optional Inno Setup .exe installer (if ISCC.exe is installed locally)
    - Canonical update-manifest.json
    - SHA256SUMS.txt & RELEASE_NOTES.md
#>

param(
    [ValidateSet("Release")]
    [string]$Config = "Release",
    [ValidateSet("development", "beta", "stable")]
    [string]$Channel = "development"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$repoRoot = Split-Path -Parent $PSScriptRoot
$version = (Get-Content (Join-Path $repoRoot "VERSION") -Raw).Trim()

$sourceExe = Join-Path $repoRoot "dist\$Channel\OmniTube5.exe"
if (-not (Test-Path $sourceExe)) {
    $sourceExe = Join-Path $repoRoot "dist\development\$Config\OmniTube5.exe"
}
if (-not (Test-Path $sourceExe)) {
    Write-Error "No se encontro ejecutable en $sourceExe. Compila primero con .\scripts\build.ps1 -Config Release."
    exit 1
}

$sourceDir = Split-Path -Parent $sourceExe
$sourceWorker = Join-Path $sourceDir "OmniTube5ScanWorker.exe"

$outDir = Join-Path $repoRoot "dist\$Channel"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

# 1. Stage Portable Bundle
$portableStage = Join-Path $repoRoot "dist\staging\portable-$version"
if (Test-Path $portableStage) { Remove-Item -Recurse -Force $portableStage }
New-Item -ItemType Directory -Force -Path $portableStage | Out-Null

Copy-Item -Force $sourceExe (Join-Path $portableStage "OmniTube5.exe")
if (Test-Path $sourceWorker) {
    Copy-Item -Force $sourceWorker (Join-Path $portableStage "OmniTube5ScanWorker.exe")
}
$sourceTabsAssets = Join-Path $sourceDir "omnitabs_assets"
if (Test-Path -LiteralPath $sourceTabsAssets) {
    Copy-Item -Recurse -Force $sourceTabsAssets (Join-Path $portableStage "omnitabs_assets")
}
foreach ($doc in @("README.md", "CHANGELOG.md", "THIRD_PARTY_LICENSES.md", "KNOWN_ISSUES.md", "VERSION")) {
    $docPath = Join-Path $repoRoot $doc
    if (Test-Path $docPath) { Copy-Item -Force $docPath (Join-Path $portableStage $doc) }
}
$manualPath = Join-Path $repoRoot "docs\MANUAL_USUARIO.md"
if (Test-Path $manualPath) {
    $docsStage = Join-Path $portableStage "docs"
    New-Item -ItemType Directory -Force -Path $docsStage | Out-Null
    Copy-Item -Force $manualPath (Join-Path $docsStage "MANUAL_USUARIO.md")
}
$assetsStage = Join-Path $portableStage "assets"
New-Item -ItemType Directory -Force -Path $assetsStage | Out-Null
foreach ($asset in @("omnitube5.ico", "omnitube5_logo.png")) {
    $ap = Join-Path $repoRoot "assets\$asset"
    if (Test-Path $ap) { Copy-Item -Force $ap (Join-Path $assetsStage $asset) }
}

$portableZip = Join-Path $outDir "OmniTube5-$version-win-x64-portable.zip"
if (Test-Path $portableZip) { Remove-Item -Force $portableZip }
Compress-Archive -Path (Join-Path $portableStage "*") -DestinationPath $portableZip

# 2. Stage Self-Contained Installer Bundle
$installerStage = Join-Path $repoRoot "dist\staging\installer-$version"
if (Test-Path $installerStage) { Remove-Item -Recurse -Force $installerStage }
New-Item -ItemType Directory -Force -Path $installerStage | Out-Null

Copy-Item -Recurse -Force (Join-Path $portableStage "*") $installerStage
Copy-Item -Force (Join-Path $repoRoot "scripts\install.ps1") (Join-Path $installerStage "install.ps1")
Copy-Item -Force (Join-Path $repoRoot "scripts\uninstall.ps1") (Join-Path $installerStage "uninstall.ps1")
@"
@echo off
powershell.exe -ExecutionPolicy Bypass -File "%~dp0install.ps1" -SourceDir "%~dp0"
pause
"@ | Set-Content -Encoding ASCII (Join-Path $installerStage "Install-OmniTube5.cmd")

$installerZip = Join-Path $outDir "OmniTube5-$version-win-x64-installer.zip"
if (Test-Path $installerZip) { Remove-Item -Force $installerZip }
Compress-Archive -Path (Join-Path $installerStage "*") -DestinationPath $installerZip

# 3. Optional Inno Setup .exe if ISCC.exe is installed
$setupExe = $null
$isccCandidates = @(
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe",
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
)
$isccCmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
if ($isccCmd) { $isccCandidates = @($isccCmd.Source) + $isccCandidates }
foreach ($regRoot in @(
    "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*",
    "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*",
    "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*"
)) {
    $entries = Get-ItemProperty $regRoot -ErrorAction SilentlyContinue | Where-Object { $_.PSObject.Properties['DisplayName'] -and $_.DisplayName -like "*Inno Setup*" }
    foreach ($e in $entries) {
        if ($e.PSObject.Properties['InstallLocation'] -and $e.InstallLocation) {
            $isccCandidates += (Join-Path $e.InstallLocation "ISCC.exe")
        }
    }
}
$isccExe = $null
foreach ($c in $isccCandidates) {
    if ($c -and (Test-Path -LiteralPath $c)) { $isccExe = $c; break }
}
if ($isccExe) {
    $issFile = Join-Path $repoRoot "scripts\OmniTube5.iss"
    & $isccExe "/DAppVersion=$version" "/DStageDir=$portableStage" "/DOutputDir=$outDir" $issFile
    if ($LASTEXITCODE -ne 0) {
        throw "ISCC.exe fallo con codigo $LASTEXITCODE al generar el instalador Inno Setup."
    }
    $candidateExe = Join-Path $outDir "OmniTube5-$version-win-x64-setup.exe"
    if (Test-Path $candidateExe) { $setupExe = $candidateExe }
}

# 4. Generate RELEASE_NOTES.md
$releaseNotesPath = Join-Path $outDir "RELEASE_NOTES.md"
$notesContent = @"
# OmniTube 5 v$version ($Channel)

- Plataforma: Windows 10/11 x64
- Proteccion de datos: %LOCALAPPDATA%\OmniTube5\ y presets de AmpliTube 5 se conservan intactos al actualizar o desinstalar.
- Aviso SmartScreen: ejecutable sin firma Authenticode comercial; Windows SmartScreen puede solicitar confirmacion manual.
- Consulta CHANGELOG.md y KNOWN_ISSUES.md para el detalle completo de cambios y pruebas fisicas locales pendientes.
"@
Set-Content -Encoding UTF8 -Path $releaseNotesPath -Value $notesContent

# 5. Generate canonical update-manifest.json (matching omnitube::updater::UpdateManifest)
$portableHash = (Get-FileHash -Algorithm SHA256 -Path $portableZip).Hash.ToLowerInvariant()
$portableSize = (Get-Item $portableZip).Length
$manifestObj = [ordered]@{
    manifestVersion      = 1
    version              = $version
    channel              = $Channel
    publishedUtc         = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")
    releaseNotes         = $notesContent
    minCompatibleVersion = "0.1.0"
    packageFileName      = (Split-Path -Leaf $portableZip)
    packageUrl           = ""
    packageSizeBytes     = $portableSize
    sha256Hex            = $portableHash
    signatureBase64      = ""
    previousVersions     = @()
}
$manifestPath = Join-Path $outDir "update-manifest.json"
$manifestObj | ConvertTo-Json -Depth 6 | Set-Content -Encoding UTF8 $manifestPath

# 6. Generate SHA256SUMS.txt covering all generated deliverables
$artifacts = @($portableZip, $installerZip, $manifestPath)
if ($setupExe) { $artifacts += $setupExe }
$sumLines = @()
foreach ($art in $artifacts) {
    $h = (Get-FileHash -Algorithm SHA256 -Path $art).Hash.ToLowerInvariant()
    $sumLines += "$h  $(Split-Path -Leaf $art)"
}
$sumsPath = Join-Path $outDir "SHA256SUMS.txt"
$sumLines | Set-Content -Encoding UTF8 $sumsPath

Remove-Item -Recurse -Force $portableStage
Remove-Item -Recurse -Force $installerStage

Write-Host "[OK] Paquete portable:   $portableZip" -ForegroundColor Green
Write-Host "[OK] Paquete instalador: $installerZip" -ForegroundColor Green
if ($setupExe) {
    Write-Host "[OK] Instalador EXE:     $setupExe" -ForegroundColor Green
}
Write-Host "[OK] Manifiesto update:  $manifestPath" -ForegroundColor Green
Write-Host "[OK] SHA-256 (portable): $portableHash" -ForegroundColor Cyan
exit 0
