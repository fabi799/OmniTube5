#Requires -Version 5.1
<#
.SYNOPSIS
    Read-only environment and toolchain diagnostic for OmniTube 5.
    Never installs drivers, SDKs, or system software automatically (PROJECT_SPEC.md §21, §25).
#>

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
Write-Host "=== OmniTube 5 — Diagnostico del entorno (solo lectura) ===" -ForegroundColor Cyan
Write-Host "Workspace: $repoRoot"

$missingToolchain = @()

# 1. Git
$gitCmd = Get-Command git -ErrorAction SilentlyContinue
$gitPath = if ($gitCmd) { $gitCmd.Source } elseif (Test-Path "C:\Program Files\Git\cmd\git.exe") { "C:\Program Files\Git\cmd\git.exe" } else { $null }
if ($gitPath) {
    $gitVer = & $gitPath --version
    Write-Host "[OK]   Git: $gitVer ($gitPath)" -ForegroundColor Green
} else {
    Write-Host "[MISS] Git no encontrado" -ForegroundColor Red
    $missingToolchain += "Git.Git"
}

# 2. GitHub CLI
$ghCmd = Get-Command gh -ErrorAction SilentlyContinue
$ghPath = if ($ghCmd) { $ghCmd.Source } elseif (Test-Path "C:\Program Files\GitHub CLI\gh.exe") { "C:\Program Files\GitHub CLI\gh.exe" } else { $null }
if ($ghPath) {
    $ghVer = (& $ghPath --version | Select-Object -First 1)
    Write-Host "[OK]   GitHub CLI: $ghVer ($ghPath)" -ForegroundColor Green
} else {
    Write-Host "[WARN] GitHub CLI (gh) no encontrado" -ForegroundColor Yellow
}

# 3. CMake
$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
$cmakePath = if ($cmakeCmd) { $cmakeCmd.Source } elseif (Test-Path "C:\Program Files\CMake\bin\cmake.exe") { "C:\Program Files\CMake\bin\cmake.exe" } else { $null }
if ($cmakePath) {
    $cmakeVer = (& $cmakePath --version | Select-Object -First 1)
    Write-Host "[OK]   CMake: $cmakeVer ($cmakePath)" -ForegroundColor Green
} else {
    Write-Host "[MISS] CMake (>= 3.22) no encontrado" -ForegroundColor Red
    $missingToolchain += "Kitware.CMake"
}

# 4. Visual Studio / MSVC Build Tools
$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$msvcFound = $false
if (Test-Path $vswhere) {
    $vsInstalls = & $vswhere -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($vsInstalls) {
        $msvcFound = $true
        Write-Host "[OK]   MSVC C++ Tools: $($vsInstalls -join '; ')" -ForegroundColor Green
    }
}
if (-not $msvcFound) {
    Write-Host "[MISS] Visual Studio / MSVC Build Tools (C++ x64) no encontrado" -ForegroundColor Red
    $missingToolchain += "Microsoft.VisualStudio.2022.BuildTools"
}

# 5. Windows 10/11 SDK headers
$winSdkInclude = "C:\Program Files (x86)\Windows Kits\10\Include"
if (Test-Path $winSdkInclude) {
    $sdkVersions = Get-ChildItem $winSdkInclude -Directory -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Name
    if ($sdkVersions) {
        Write-Host "[OK]   Windows SDK Include: $($sdkVersions -join ', ')" -ForegroundColor Green
    } else {
        Write-Host "[MISS] Windows SDK sin versiones en $winSdkInclude" -ForegroundColor Red
    }
} else {
    Write-Host "[MISS] Windows 10/11 SDK headers no encontrados ($winSdkInclude)" -ForegroundColor Red
}

# 6. Local JUCE reference
$localJuce = Join-Path $repoRoot "references\JUCE\CMakeLists.txt"
if (Test-Path $localJuce) {
    Write-Host "[OK]   Referencia local JUCE disponible en references\JUCE" -ForegroundColor Green
} else {
    Write-Host "[INFO] references\JUCE no presente (CMake usara FetchContent fijado)" -ForegroundColor Yellow
}

# 7. AmpliTube 5 & ASIO driver (read-only)
$atExe = "C:\Program Files\IK Multimedia\AmpliTube 5\AmpliTube 5.exe"
$atVst3 = "C:\Program Files\Common Files\VST3\AmpliTube 5.vst3"
Write-Host ("{0} AmpliTube 5 Standalone: {1}" -f $(if (Test-Path $atExe) { "[OK]  " } else { "[INFO]" }), $atExe)
Write-Host ("{0} AmpliTube 5 VST3:       {1}" -f $(if (Test-Path $atVst3) { "[OK]  " } else { "[INFO]" }), $atVst3)

$asioDrivers = Get-ChildItem "HKLM:\SOFTWARE\ASIO" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty PSChildName
if ($asioDrivers) {
    Write-Host "[OK]   Drivers ASIO registrados: $($asioDrivers -join ', ')" -ForegroundColor Green
} else {
    Write-Host "[INFO] Sin drivers ASIO registrados en HKLM:\SOFTWARE\ASIO" -ForegroundColor Yellow
}

if ($missingToolchain.Count -gt 0) {
    Write-Host ""
    Write-Host "=== Accion requerida (requiere autorizacion del usuario) ===" -ForegroundColor Yellow
    Write-Host "Faltan componentes para compilar C++20/JUCE en Windows x64."
    Write-Host "Comandos sugeridos (ejecutar solo con aprobacion explicita):"
    Write-Host '  winget install --id Kitware.CMake -e'
    Write-Host '  winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"'
    exit 2
}

Write-Host ""
Write-Host "Entorno listo para compilar con .\scripts\build.ps1" -ForegroundColor Green
exit 0
