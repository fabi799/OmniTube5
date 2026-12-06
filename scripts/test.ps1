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

$ctestCmd = Get-Command ctest -ErrorAction SilentlyContinue
$ctestExe = if ($ctestCmd) { $ctestCmd.Source } elseif (Test-Path "C:\Program Files\CMake\bin\ctest.exe") { "C:\Program Files\CMake\bin\ctest.exe" } else { $null }
if (-not $ctestExe) {
    Write-Error "CTest no encontrado. Ejecuta .\scripts\setup.ps1 para comprobar el entorno."
    exit 1
}

Write-Host "Ejecutando pruebas automatizadas (CTest, Config=$Config)..." -ForegroundColor Cyan
& $ctestExe --test-dir $buildDir -C $Config --output-on-failure
exit $LASTEXITCODE
