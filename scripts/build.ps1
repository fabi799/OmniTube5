#Requires -Version 5.1
<#
.SYNOPSIS
    Reproducible Windows x64 CMake build script for OmniTube 5.
    Copies outputs to dist/development/<Config>/ and never overwrites dist/stable/ unless -PromoteStable is explicitly requested.
#>

param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Debug",
    [switch]$EnableAsio,
    [string]$JuceDir = "",
    [switch]$Clean,
    [switch]$PromoteStable
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $repoRoot "build"

$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
$cmakeExe = if ($cmakeCmd) { $cmakeCmd.Source } elseif (Test-Path "C:\Program Files\CMake\bin\cmake.exe") { "C:\Program Files\CMake\bin\cmake.exe" } else { $null }
if (-not $cmakeExe) {
    Write-Error "CMake no esta instalado. Ejecuta .\scripts\setup.ps1 para ver los requisitos."
    exit 1
}

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Limpiando directorio build/..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
}

$asioArg = if ($EnableAsio) { "ON" } else { "OFF" }
$cmakeArgs = @(
    "-S", $repoRoot,
    "-B", $buildDir,
    "-A", "x64",
    "-DOMNITUBE_ENABLE_ASIO=$asioArg",
    "-DOMNITUBE_BUILD_TESTS=ON"
)

if ($JuceDir -ne "") {
    $resolvedJuce = (Resolve-Path $JuceDir).Path
    $cmakeArgs += "-DOMNITUBE_JUCE_DIR=$resolvedJuce"
}

Write-Host "Configurando CMake (Config=$Config, ASIO=$asioArg)..." -ForegroundColor Cyan
& $cmakeExe @cmakeArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Compilando OmniTube 5 ($Config x64)..." -ForegroundColor Cyan
& $cmakeExe --build $buildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$exePath = Join-Path $buildDir "OmniTube5_artefacts\$Config\OmniTube 5.exe"
if (-not (Test-Path $exePath)) {
    Write-Error "No se encontro el ejecutable esperado en: $exePath"
    exit 1
}

$devOutDir = Join-Path $repoRoot "dist\development\$Config"
New-Item -ItemType Directory -Force -Path $devOutDir | Out-Null
Copy-Item -Force $exePath (Join-Path $devOutDir "OmniTube5.exe")
Write-Host "[OK] Compilacion de desarrollo guardada en: $devOutDir\OmniTube5.exe" -ForegroundColor Green

if ($PromoteStable) {
    if ($Config -ne "Release") {
        Write-Error "Solo se puede promover a dist/stable/ una compilacion Release verificada."
        exit 1
    }
    $stableOutDir = Join-Path $repoRoot "dist\stable"
    New-Item -ItemType Directory -Force -Path $stableOutDir | Out-Null
    Copy-Item -Force $exePath (Join-Path $stableOutDir "OmniTube5.exe")
    Write-Host "[OK] Compilacion promovida a: $stableOutDir\OmniTube5.exe" -ForegroundColor Green
}

exit 0
