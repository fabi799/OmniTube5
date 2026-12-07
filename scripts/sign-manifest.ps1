#Requires -Version 5.1
<#
.SYNOPSIS
    Offline ECDSA P-256 keypair generator and update-manifest.json signer using Windows CNG (.NET ECDsaCng).
    Private keys are stored OUTSIDE the Git repository by default (%USERPROFILE%\.omnitube5-signing\).
#>

param(
    [switch]$GenerateKeys,
    [string]$KeyDir = (Join-Path $env:USERPROFILE ".omnitube5-signing"),
    [string]$ManifestPath = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$privPath = Join-Path $KeyDir "omnitube5_ecdsa_p256.priv.bin"
$pubHexPath = Join-Path $KeyDir "omnitube5_ecdsa_p256.pub.hex"

if ($GenerateKeys) {
    New-Item -ItemType Directory -Force -Path $KeyDir | Out-Null
    $creationParams = New-Object System.Security.Cryptography.CngKeyCreationParameters
    $creationParams.ExportPolicy = [System.Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
    $key = [System.Security.Cryptography.CngKey]::Create(
        [System.Security.Cryptography.CngAlgorithm]::ECDsaP256,
        [NullString]::Value,
        $creationParams
    )
    $pubBlob = $key.Export([System.Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)
    $privBlob = $key.Export([System.Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
    $key.Dispose()

    [System.IO.File]::WriteAllBytes($privPath, $privBlob)
    $pubHex = ([System.BitConverter]::ToString($pubBlob) -replace '-', '').ToLowerInvariant()
    Set-Content -Encoding ASCII -NoNewline -Path $pubHexPath -Value $pubHex

    Write-Host "[OK] Par de claves ECDSA P-256 generado fuera del repo:" -ForegroundColor Green
    Write-Host "     Privada (NO SUBIR A GIT): $privPath" -ForegroundColor Yellow
    Write-Host "     Publica (72 bytes hex):   $pubHexPath" -ForegroundColor Cyan
    exit 0
}

if ($ManifestPath -eq "") {
    Write-Error "Indica -GenerateKeys o -ManifestPath <ruta\update-manifest.json>."
    exit 1
}

if (-not (Test-Path $privPath)) {
    Write-Error "No existe clave privada en $privPath. Ejecuta primero con -GenerateKeys."
    exit 1
}
if (-not (Test-Path $ManifestPath)) {
    Write-Error "Manifiesto no encontrado: $ManifestPath"
    exit 1
}

$m = Get-Content -Raw -Encoding UTF8 $ManifestPath | ConvertFrom-Json
$payload = "$($m.version)|$($m.channel)|$($m.packageFileName)|$($m.packageSizeBytes)|$($m.sha256Hex.ToLowerInvariant())|$($m.minCompatibleVersion)"

$privBytes = [System.IO.File]::ReadAllBytes($privPath)
$cngKey = [System.Security.Cryptography.CngKey]::Import($privBytes, [System.Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
$ecdsa = [System.Security.Cryptography.ECDsaCng]::new($cngKey)
$ecdsa.HashAlgorithm = [System.Security.Cryptography.CngAlgorithm]::Sha256
$sigBytes = $ecdsa.SignData([System.Text.Encoding]::UTF8.GetBytes($payload))
$ecdsa.Dispose()
$cngKey.Dispose()

$m.signatureBase64 = [Convert]::ToBase64String($sigBytes)
$m | ConvertTo-Json -Depth 6 | Set-Content -Encoding UTF8 $ManifestPath
Write-Host "[OK] Manifiesto firmado con ECDSA P-256: $ManifestPath" -ForegroundColor Green
exit 0
