#Requires -Version 5.1
<#
.SYNOPSIS
    Reproducible Release x64 benchmark harness for OmniTube 5 (05_PERFORMANCE_OPTIMIZATION_SPEC.md).
    Measures 3 repetitions of startup, stable idle window, and minimized window (CPU%, RAM, VRAM, Handles).
    Outputs strictly sanitized JSON (no personal usernames or paths) to docs/performance/benchmark_v070.json.
#>

param(
    [int]$Repetitions = 3,
    [int]$IdleWindowSec = 10,
    [string]$OutJson = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$exePath = Join-Path $repoRoot "dist\development\Release\OmniTube5.exe"
if (-not (Test-Path -LiteralPath $exePath)) {
    Write-Error "Ejecutable no encontrado en $exePath. Compila primero en Release."
    exit 1
}
if ([string]::IsNullOrWhiteSpace($OutJson)) {
    $OutJson = Join-Path $repoRoot "docs\performance\benchmark_v070.json"
}
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $OutJson) | Out-Null

Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class Win32Bench {
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
}
"@

function Get-Percentile([double[]]$arr, [double]$p) {
    if ($arr.Count -eq 0) { return 0.0 }
    $s = $arr | Sort-Object
    $idx = [math]::Round($p * ($s.Count - 1))
    return [math]::Round([double]$s[$idx], 2)
}

function Sample-GpuMemoryMb([int]$targetPid) {
    $ded = 0.0
    $shr = 0.0
    try {
        $c1 = (Get-Counter "\GPU Process Memory(pid_$targetPid*)\Dedicated Usage" -ErrorAction Stop).CounterSamples
        $ded = (($c1 | Measure-Object -Property CookedValue -Sum).Sum) / 1MB
        $c2 = (Get-Counter "\GPU Process Memory(pid_$targetPid*)\Shared Usage" -ErrorAction Stop).CounterSamples
        $shr = (($c2 | Measure-Object -Property CookedValue -Sum).Sum) / 1MB
    } catch { }
    return @{ dedicatedMb = [math]::Round($ded, 2); sharedMb = [math]::Round($shr, 2) }
}

$logicalCpus = [Environment]::ProcessorCount
$version = (Get-Content (Join-Path $repoRoot "VERSION") -Raw).Trim()
$commit = (git -C $repoRoot rev-parse --short HEAD).Trim()

$bootMsList = @()
$idleCpuList = @()
$idleWsList = @()
$idlePrivList = @()
$idleVramDedList = @()
$idleVramShrList = @()
$idleHandlesList = @()
$minCpuList = @()
$minPrivList = @()

for ($rep = 1; $rep -le $Repetitions; $rep++) {
    Write-Host "[Rep $rep/$Repetitions] Midiendo arranque, reposo ($IdleWindowSec s) y minimizada ($IdleWindowSec s)..." -ForegroundColor Cyan
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $proc = Start-Process -FilePath $exePath -PassThru
    $null = $proc.WaitForInputIdle(15000)
    $sw.Stop()
    $bootMs = [math]::Round($sw.Elapsed.TotalMilliseconds, 1)
    $bootMsList += $bootMs

    Start-Sleep -Seconds 2
    $proc.Refresh()
    $cpuStart = $proc.TotalProcessorTime.TotalMilliseconds
    $t0 = [System.Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds $IdleWindowSec
    $t0.Stop()
    $proc.Refresh()
    $cpuDelta = $proc.TotalProcessorTime.TotalMilliseconds - $cpuStart
    $idleCpuPct = [math]::Round(($cpuDelta / ($t0.Elapsed.TotalMilliseconds * $logicalCpus)) * 100.0, 2)
    $idleWsMb = [math]::Round($proc.WorkingSet64 / 1MB, 2)
    $idlePrivMb = [math]::Round($proc.PrivateMemorySize64 / 1MB, 2)
    $gpu = Sample-GpuMemoryMb -targetPid $proc.Id

    $idleCpuList += $idleCpuPct
    $idleWsList += $idleWsMb
    $idlePrivList += $idlePrivMb
    $idleVramDedList += $gpu.dedicatedMb
    $idleVramShrList += $gpu.sharedMb
    $idleHandlesList += $proc.HandleCount

    # Minimize and measure
    if ($proc.MainWindowHandle -ne [IntPtr]::Zero) {
        [void][Win32Bench]::ShowWindow($proc.MainWindowHandle, 6) # SW_MINIMIZE
    }
    Start-Sleep -Seconds 1
    $proc.Refresh()
    $mCpuStart = $proc.TotalProcessorTime.TotalMilliseconds
    $tm = [System.Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds $IdleWindowSec
    $tm.Stop()
    $proc.Refresh()
    $mCpuDelta = $proc.TotalProcessorTime.TotalMilliseconds - $mCpuStart
    $minCpuPct = [math]::Round(($mCpuDelta / ($tm.Elapsed.TotalMilliseconds * $logicalCpus)) * 100.0, 2)
    $minPrivMb = [math]::Round($proc.PrivateMemorySize64 / 1MB, 2)
    $minCpuList += $minCpuPct
    $minPrivList += $minPrivMb

    # Clean shutdown
    $null = $proc.CloseMainWindow()
    if (-not $proc.WaitForExit(5000)) {
        $proc.Kill()
        $null = $proc.WaitForExit(3000)
    }
    Start-Sleep -Milliseconds 500
}

$report = [ordered]@{
    timestampUtc  = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")
    version       = $version
    commit        = $commit
    logicalCpus   = $logicalCpus
    repetitions   = $Repetitions
    idleWindowSec = $IdleWindowSec
    bootMs        = [ordered]@{ samples = $bootMsList; median = (Get-Percentile $bootMsList 0.5); p95 = (Get-Percentile $bootMsList 0.95); max = (Get-Percentile $bootMsList 1.0) }
    idle          = [ordered]@{
        cpuPct        = [ordered]@{ samples = $idleCpuList; median = (Get-Percentile $idleCpuList 0.5); max = (Get-Percentile $idleCpuList 1.0) }
        workingSetMb  = [ordered]@{ samples = $idleWsList; median = (Get-Percentile $idleWsList 0.5); max = (Get-Percentile $idleWsList 1.0) }
        privateRamMb  = [ordered]@{ samples = $idlePrivList; median = (Get-Percentile $idlePrivList 0.5); max = (Get-Percentile $idlePrivList 1.0) }
        vramDedMb     = [ordered]@{ samples = $idleVramDedList; median = (Get-Percentile $idleVramDedList 0.5); max = (Get-Percentile $idleVramDedList 1.0) }
        vramSharedMb  = [ordered]@{ samples = $idleVramShrList; median = (Get-Percentile $idleVramShrList 0.5); max = (Get-Percentile $idleVramShrList 1.0) }
        handles       = [ordered]@{ samples = $idleHandlesList; median = (Get-Percentile $idleHandlesList 0.5); max = (Get-Percentile $idleHandlesList 1.0) }
    }
    minimized     = [ordered]@{
        cpuPct        = [ordered]@{ samples = $minCpuList; median = (Get-Percentile $minCpuList 0.5); max = (Get-Percentile $minCpuList 1.0) }
        privateRamMb  = [ordered]@{ samples = $minPrivList; median = (Get-Percentile $minPrivList 0.5); max = (Get-Percentile $minPrivList 1.0) }
    }
}

$report | ConvertTo-Json -Depth 6 | Set-Content -Encoding UTF8 -Path $OutJson
Write-Host "[OK] Benchmark guardado en $OutJson" -ForegroundColor Green
Get-Content $OutJson
exit 0
