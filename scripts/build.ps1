#Requires -Version 5.1
<#
.SYNOPSIS
    Reproducible Windows x64 CMake + MSVC + Ninja Multi-Config build script for OmniTube 5.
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

function Find-FirstExistingPath {
    param([string[]]$Candidates)
    foreach ($c in $Candidates) {
        if ($c -and (Test-Path $c)) { return $c }
    }
    return $null
}

$vsRoots = @(
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools",
    "C:\Program Files\Microsoft Visual Studio\2022\Community",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional",
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise",
    "C:\Program Files\Microsoft Visual Studio\2026\BuildTools",
    "C:\Program Files\Microsoft Visual Studio\2026\Community"
)

# Locate CMake
$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
$cmakeCandidates = @()
if ($cmakeCmd) { $cmakeCandidates += $cmakeCmd.Source }
$cmakeCandidates += "C:\Program Files\CMake\bin\cmake.exe"
foreach ($vr in $vsRoots) {
    $cmakeCandidates += (Join-Path $vr "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe")
}
$cmakeExe = Find-FirstExistingPath $cmakeCandidates
if (-not $cmakeExe) {
    Write-Error "CMake no esta instalado. Ejecuta .\scripts\setup.ps1 para ver los requisitos."
    exit 1
}

# Locate Ninja
$ninjaCmd = Get-Command ninja -ErrorAction SilentlyContinue
$ninjaCandidates = @()
if ($ninjaCmd) { $ninjaCandidates += $ninjaCmd.Source }
foreach ($vr in $vsRoots) {
    $ninjaCandidates += (Join-Path $vr "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe")
}
$ninjaExe = Find-FirstExistingPath $ninjaCandidates
if (-not $ninjaExe) {
    Write-Error "Ninja no encontrado. Instala Visual Studio Build Tools con el componente CMake/Ninja."
    exit 1
}

# Locate and load vcvars64.bat
$vcvarsCandidates = @()
foreach ($vr in $vsRoots) {
    $vcvarsCandidates += (Join-Path $vr "VC\Auxiliary\Build\vcvars64.bat")
}
$vcvarsBat = Find-FirstExistingPath $vcvarsCandidates
if (-not $vcvarsBat) {
    Write-Error "vcvars64.bat no encontrado. Instala Visual Studio Build Tools con carga de trabajo C++."
    exit 1
}

Write-Host "Cargando entorno MSVC x64 desde $vcvarsBat ..." -ForegroundColor Cyan
$envLines = cmd.exe /d /s /c "`"$vcvarsBat`" >nul && set"
if ($LASTEXITCODE -ne 0) {
    Write-Error "Error al cargar vcvars64.bat (exit $LASTEXITCODE)."
    exit $LASTEXITCODE
}
foreach ($line in $envLines) {
    $eqIdx = $line.IndexOf('=')
    if ($eqIdx -gt 0) {
        $k = $line.Substring(0, $eqIdx)
        $v = $line.Substring($eqIdx + 1)
        [System.Environment]::SetEnvironmentVariable($k, $v, 'Process')
    }
}

# Force embedded debug info (/Z7) so parallel Ninja builds never depend on mspdbsrv.exe
[System.Environment]::SetEnvironmentVariable('_CL_', '/Z7', 'Process')

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Limpiando directorio build/..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
}

$asioArg = if ($EnableAsio) { "ON" } else { "OFF" }
$cmakeArgs = @(
    "-S", $repoRoot,
    "-B", $buildDir,
    "-G", "Ninja Multi-Config",
    "-DCMAKE_MAKE_PROGRAM=$ninjaExe",
    "-DCMAKE_C_COMPILER=cl",
    "-DCMAKE_CXX_COMPILER=cl",
    "-DCMAKE_POLICY_DEFAULT_CMP0141=NEW",
    "-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded",
    "-DOMNITUBE_ENABLE_ASIO=$asioArg",
    "-DOMNITUBE_BUILD_TESTS=ON"
)

if ($JuceDir -ne "") {
    $resolvedJuce = (Resolve-Path $JuceDir).Path
    $cmakeArgs += "-DOMNITUBE_JUCE_DIR=$resolvedJuce"
}

Write-Host "Configurando CMake (Generator=Ninja Multi-Config, Config=$Config, ASIO=$asioArg)..." -ForegroundColor Cyan
& $cmakeExe @cmakeArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Compilando OmniTube 5 ($Config x64)..." -ForegroundColor Cyan
& $cmakeExe --build $buildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$exeCandidates = @(
    (Join-Path $buildDir "$Config\OmniTube5.exe"),
    (Join-Path $buildDir "OmniTube5_artefacts\$Config\OmniTube 5.exe"),
    (Join-Path $buildDir "OmniTube5_artefacts\$Config\OmniTube5.exe")
)
$exePath = Find-FirstExistingPath $exeCandidates
if (-not $exePath) {
    Write-Error "No se encontro el ejecutable esperado en build/$Config/OmniTube5.exe."
    exit 1
}

$devOutDir = Join-Path $repoRoot "dist\development\$Config"
New-Item -ItemType Directory -Force -Path $devOutDir | Out-Null
Copy-Item -Force $exePath (Join-Path $devOutDir "OmniTube5.exe")

$workerPath = Join-Path $buildDir "$Config\OmniTube5ScanWorker.exe"
if (Test-Path $workerPath) {
    Copy-Item -Force $workerPath (Join-Path $devOutDir "OmniTube5ScanWorker.exe")
}
$tabsAssetsSrc = Join-Path (Split-Path -Parent $exePath) "omnitabs_assets"
if (Test-Path -LiteralPath $tabsAssetsSrc) {
    $tabsAssetsDev = Join-Path $devOutDir "omnitabs_assets"
    if (Test-Path -LiteralPath $tabsAssetsDev) { Remove-Item -LiteralPath $tabsAssetsDev -Recurse -Force }
    Copy-Item -Recurse -Force $tabsAssetsSrc $tabsAssetsDev
}
$aiWorkerSrc = Join-Path (Split-Path -Parent $exePath) "ai_worker"
if (Test-Path -LiteralPath $aiWorkerSrc) {
    $aiWorkerDev = Join-Path $devOutDir "ai_worker"
    if (Test-Path -LiteralPath $aiWorkerDev) { Remove-Item -LiteralPath $aiWorkerDev -Recurse -Force }
    Copy-Item -Recurse -Force $aiWorkerSrc $aiWorkerDev
}
Write-Host "[OK] Compilacion de desarrollo guardada en: $devOutDir\OmniTube5.exe" -ForegroundColor Green

if ($PromoteStable) {
    if ($Config -ne "Release") {
        Write-Error "Solo se puede promover a dist/stable/ una compilacion Release verificada."
        exit 1
    }
    $stableOutDir = Join-Path $repoRoot "dist\stable"
    New-Item -ItemType Directory -Force -Path $stableOutDir | Out-Null
    Copy-Item -Force $exePath (Join-Path $stableOutDir "OmniTube5.exe")
    if (Test-Path $workerPath) {
        Copy-Item -Force $workerPath (Join-Path $stableOutDir "OmniTube5ScanWorker.exe")
    }
    if (Test-Path -LiteralPath $tabsAssetsSrc) {
        $tabsAssetsStable = Join-Path $stableOutDir "omnitabs_assets"
        if (Test-Path -LiteralPath $tabsAssetsStable) { Remove-Item -LiteralPath $tabsAssetsStable -Recurse -Force }
        Copy-Item -Recurse -Force $tabsAssetsSrc $tabsAssetsStable
    }
    if (Test-Path -LiteralPath $aiWorkerSrc) {
        $aiWorkerStable = Join-Path $stableOutDir "ai_worker"
        if (Test-Path -LiteralPath $aiWorkerStable) { Remove-Item -LiteralPath $aiWorkerStable -Recurse -Force }
        Copy-Item -Recurse -Force $aiWorkerSrc $aiWorkerStable
    }
    Write-Host "[OK] Compilacion promovida a: $stableOutDir\OmniTube5.exe" -ForegroundColor Green
}

exit 0
