#Requires -Version 5.1
<#
.SYNOPSIS
    Packages a built Release x64 OmniTube 5 portable ZIP and SHA-256 checksum manifest.
#>

param(
    [ValidateSet("Release")]
    [string]$Config = "Release",
    [ValidateSet("development", "stable")]
    [string]$Channel = "development"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$repoRoot = Split-Path -Parent $PSScriptRoot
$version = (Get-Content (Join-Path $repoRoot "VERSION") -Raw).Trim()
$sourceExe = Join-Path $repoRoot "dist\$Channel\OmniTube5.exe"
if ($Channel -eq "development") {
    $sourceExe = Join-Path $repoRoot "dist\development\$Config\OmniTube5.exe"
}

if (-not (Test-Path $sourceExe)) {
    Write-Error "No se encontro ejecutable en $sourceExe. Compila primero con .\scripts\build.ps1 -Config Release."
    exit 1
}

$stageDir = Join-Path $repoRoot "dist\staging\OmniTube5-$version-win-x64"
if (Test-Path $stageDir) { Remove-Item -Recurse -Force $stageDir }
New-Item -ItemType Directory -Force -Path $stageDir | Out-Null

Copy-Item -Force $sourceExe (Join-Path $stageDir "OmniTube5.exe")
$sourceWorker = Join-Path (Split-Path -Parent $sourceExe) "OmniTube5ScanWorker.exe"
if (Test-Path $sourceWorker) {
    Copy-Item -Force $sourceWorker (Join-Path $stageDir "OmniTube5ScanWorker.exe")
}
foreach ($doc in @("README.md", "CHANGELOG.md", "THIRD_PARTY_LICENSES.md", "KNOWN_ISSUES.md", "VERSION")) {
    $docPath = Join-Path $repoRoot $doc
    if (Test-Path $docPath) {
        Copy-Item -Force $docPath (Join-Path $stageDir $doc)
    }
}

$outDir = Join-Path $repoRoot "dist\$Channel"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$zipPath = Join-Path $outDir "OmniTube5-$version-win-x64-portable.zip"
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }

Compress-Archive -Path (Join-Path $stageDir "*") -DestinationPath $zipPath
$hash = (Get-FileHash -Algorithm SHA256 -Path $zipPath).Hash.ToLowerInvariant()
$manifestPath = Join-Path $outDir "SHA256SUMS.txt"
"$hash  $(Split-Path -Leaf $zipPath)" | Set-Content -Encoding UTF8 $manifestPath

Remove-Item -Recurse -Force $stageDir
Write-Host "[OK] Paquete portable generado: $zipPath" -ForegroundColor Green
Write-Host "[OK] SHA-256: $hash" -ForegroundColor Green
exit 0
