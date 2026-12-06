#Requires -Version 5.1
<#
.SYNOPSIS
    Runs automated CTest and OmniTube5Tests suite for the given build configuration.
#>

param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Debug"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $repoRoot "build"

if (-not (Test-Path $buildDir)) {
    Write-Error "No existe build/. Ejecuta .\scripts\build.ps1 -Config $Config primero."
    exit 1
}

$vsRoots = @(
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools",
    "C:\Program Files\Microsoft Visual Studio\2022\Community",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional",
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise",
    "C:\Program Files\Microsoft Visual Studio\2026\BuildTools",
    "C:\Program Files\Microsoft Visual Studio\2026\Community"
)

$ctestCmd = Get-Command ctest -ErrorAction SilentlyContinue
$ctestCandidates = @()
if ($ctestCmd) { $ctestCandidates += $ctestCmd.Source }
$ctestCandidates += "C:\Program Files\CMake\bin\ctest.exe"
foreach ($vr in $vsRoots) {
    $ctestCandidates += (Join-Path $vr "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe")
}

$ctestExe = $null
foreach ($c in $ctestCandidates) {
    if ($c -and (Test-Path $c)) { $ctestExe = $c; break }
}
if (-not $ctestExe) {
    Write-Error "CTest no encontrado. Ejecuta .\scripts\setup.ps1 para comprobar el entorno."
    exit 1
}

Write-Host "Ejecutando pruebas automatizadas (CTest, Config=$Config)..." -ForegroundColor Cyan
& $ctestExe --test-dir $buildDir -C $Config --output-on-failure --verbose
exit $LASTEXITCODE
