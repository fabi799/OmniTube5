#Requires -Version 5.1
<#
.SYNOPSIS
    Opt-in reproducible isolated Local AI environment setup for OmniTube 5 (00_LOCAL_FIRST.md, ADR-0009).
    NEVER modifies global Windows Python, CUDA toolkit, or GPU drivers.
    Requires explicit -AcceptDownload confirmation before downloading any runtime or model packages.
#>

param(
    [string]$AiRootDir = "",
    [switch]$CpuOnly,
    [switch]$AcceptDownload
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($AiRootDir)) {
    $AiRootDir = Join-Path $env:LOCALAPPDATA "OmniTube5\ai"
}
$venvDir = Join-Path $AiRootDir "venv"
$manifestPath = Join-Path $AiRootDir "runtime_manifest.json"

Write-Host "=== OmniTube 5 — Configuracion opt-in de IA Local (00_LOCAL_FIRST.md) ===" -ForegroundColor Cyan
Write-Host "Carpeta destino aislada : $AiRootDir"
Write-Host "Entorno virtual aislado : $venvDir"
Write-Host "Modo seleccionado       : $(if ($CpuOnly) { 'CPU only (~250 MB)' } else { 'NVIDIA CUDA cu128 para RTX 5070 Blackwell sm_120 (~2.6 GB)' })"
Write-Host ""
Write-Host "Componentes previstos (aislados en venv, cero cambios globales en Windows):" -ForegroundColor Yellow
Write-Host "  1. Python 3.12 gestionado por uv (~25 MB, PSF License)"
if ($CpuOnly) {
    Write-Host "  2. PyTorch + torchaudio CPU (~220 MB, BSD-3-Clause, https://download.pytorch.org/whl/cpu)"
} else {
    Write-Host "  2. PyTorch + torchaudio CUDA 12.8 cu128 (~2.5 GB, BSD-3-Clause, https://download.pytorch.org/whl/cu128)"
}
Write-Host "  3. numpy / soundfile / demucs (MIT / BSD-3-Clause, ~40 MB)"
Write-Host "  * Los pesos de modelos de separacion (htdemucs_6s ~210 MB MIT / RoFormer ~350 MB) se descargan bajo demanda"
Write-Host "    en <AiRootDir>\models\torch_hub con consentimiento y luego operan 100 % offline."
Write-Host ""

$uvCmd = Get-Command uv -ErrorAction SilentlyContinue
if (-not $uvCmd) {
    Write-Warning "No se encontro 'uv' en PATH. Instala uv (https://docs.astral.sh/uv/) o proporciona un Python 3.12 aislado."
    exit 1
}
Write-Host "[OK] uv detectado: $($uvCmd.Source)" -ForegroundColor Green

if (-not $AcceptDownload) {
    Write-Host ""
    Write-Host "[MODO SOLO LECTURA] No se ha descargado ni instalado ningun paquete." -ForegroundColor Yellow
    Write-Host "Para autorizar la descarga e instalacion aislada, vuelve a ejecutar con -AcceptDownload:" -ForegroundColor Cyan
    Write-Host "  powershell -ExecutionPolicy Bypass -File .\scripts\setup-local-ai.ps1 -AiRootDir `"$AiRootDir`" -AcceptDownload"
    exit 0
}

New-Item -ItemType Directory -Force -Path $AiRootDir | Out-Null

Write-Host "Creando entorno virtual Python 3.12 aislado en $venvDir ..." -ForegroundColor Cyan
& $uvCmd.Source venv --python 3.12 $venvDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$pyExe = Join-Path $venvDir "Scripts\python.exe"
$indexUrl = if ($CpuOnly) { "https://download.pytorch.org/whl/cpu" } else { "https://download.pytorch.org/whl/cu128" }

Write-Host "Instalando PyTorch + torchaudio desde $indexUrl ..." -ForegroundColor Cyan
& $uvCmd.Source pip install --python $pyExe torch torchaudio --index-url $indexUrl
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Instalando dependencias auxiliares (numpy, soundfile, demucs MIT)..." -ForegroundColor Cyan
& $uvCmd.Source pip install --python $pyExe numpy soundfile einops julius pyyaml tqdm dora-search openunmix
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $uvCmd.Source pip install --python $pyExe --no-deps demucs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Ejecutando verificacion real de tensor GPU/CPU con ai_worker.py..." -ForegroundColor Cyan
$repoRoot = Split-Path -Parent $PSScriptRoot
$workerPy = Join-Path $repoRoot "scripts\ai_worker.py"
$probeReq = '{"protocolVersion":1,"cmd":"run","jobId":"setup_probe","type":"probeHardware"}'
$probeOut = $probeReq | & $pyExe $workerPy
Write-Host $probeOut

$manifest = [ordered]@{
    schemaVersion = 1
    installedUtc  = (Get-Date).ToUniversalTime().ToString("o")
    aiRootDir     = $AiRootDir
    pythonExe     = $pyExe
    indexUrl      = $indexUrl
    cpuOnly       = [bool]$CpuOnly
}
$manifest | ConvertTo-Json -Depth 4 | Set-Content -Path $manifestPath -Encoding UTF8
Write-Host "[OK] Manifiesto de runtime guardado en $manifestPath" -ForegroundColor Green
exit 0
