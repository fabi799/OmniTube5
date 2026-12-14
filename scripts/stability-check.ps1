#Requires -Version 5.1
<#
.SYNOPSIS
    Automated launch/close stability & orphan-process check harness for OmniTube 5 (06_STABILITY_STRESS_SPEC.md).
    Defaults to 10 cycles (configurable up to 50+) without modifying real user installations.
#>

param(
    [int]$Cycles = 10,
    [int]$TimeoutSec = 10
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$exePath = Join-Path $repoRoot "dist\development\Release\OmniTube5.exe"
if (-not (Test-Path -LiteralPath $exePath)) {
    Write-Error "Ejecutable no encontrado en $exePath."
    exit 1
}

$failures = 0
$privRamSamples = @()
$handleSamples = @()
$bootSamples = @()

for ($i = 1; $i -le $Cycles; $i++) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $exePath -PassThru
    $idleOk = $p.WaitForInputIdle($TimeoutSec * 1000)
    $sw.Stop()
    Start-Sleep -Milliseconds 700
    $p.Refresh()
    if ($p.HasExited) {
        Write-Warning "[Cycle $i/$Cycles] Salida prematura (code=$($p.ExitCode))"
        $failures++
        continue
    }
    $bootSamples += [math]::Round($sw.Elapsed.TotalMilliseconds, 1)
    $privRamSamples += [math]::Round($p.PrivateMemorySize64 / 1MB, 2)
    $handleSamples += $p.HandleCount

    $null = $p.CloseMainWindow()
    if (-not $p.WaitForExit($TimeoutSec * 1000)) {
        Write-Warning "[Cycle $i/$Cycles] No cerro en $TimeoutSec s; terminando proceso propio."
        $p.Kill()
        $null = $p.WaitForExit(3000)
        $failures++
    } elseif ($p.ExitCode -ne 0) {
        Write-Warning "[Cycle $i/$Cycles] Codigo de salida no cero: $($p.ExitCode)"
        $failures++
    }
}

Start-Sleep -Milliseconds 500
$orphans = @(Get-Process -Name "OmniTube5","OmniTube5ScanWorker","OmniTube5AiTestWorker" -ErrorAction SilentlyContinue)
Write-Host "=== STABILITY CHECK ($Cycles cycles) ===" -ForegroundColor Cyan
Write-Host "Failures        : $failures"
Write-Host "Orphan processes: $($orphans.Count)"
Write-Host "Boot ms (min/max): $(($bootSamples | Measure-Object -Minimum).Minimum) / $(($bootSamples | Measure-Object -Maximum).Maximum)"
Write-Host "PrivRAM MB (first/last): $($privRamSamples[0]) / $($privRamSamples[-1])"
Write-Host "Handles (first/last): $($handleSamples[0]) / $($handleSamples[-1])"

if ($failures -gt 0 -or $orphans.Count -gt 0) { exit 1 }
exit 0
