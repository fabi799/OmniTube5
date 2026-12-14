#Requires -Version 5.1
<#
.SYNOPSIS
    Per-user Windows x64 installer and atomic updater for OmniTube 5.
    Strictly preserves %LOCALAPPDATA%\OmniTube5\ user data and AmpliTube 5 presets.
#>

param(
    [string]$SourceDir = "",
    [string]$PackageZip = "",
    [string]$ManifestPath = "",
    [string]$PublicKeyHex = "",
    [string]$InstallDir = (Join-Path $env:LOCALAPPDATA "Programs\OmniTube5"),
    [switch]$CreateDesktopShortcut,
    [switch]$NoShortcuts,
    [switch]$SkipRegistry,
    [int]$WaitPid = 0
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

function Wait-ForProcessExit {
    param([int]$ProcessId)
    if ($ProcessId -le 0) { return }
    for ($i = 0; $i -lt 30; $i++) {
        $p = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
        if (-not $p) { return }
        Start-Sleep -Milliseconds 500
    }
}

function Verify-SignedManifest {
    param(
        [string]$ManifestFile,
        [string]$ZipFile,
        [string]$PubKeyHex
    )

    if (-not (Test-Path $ManifestFile)) { throw "Manifiesto no encontrado: $ManifestFile" }
    if (-not (Test-Path $ZipFile)) { throw "Paquete ZIP no encontrado: $ZipFile" }

    $m = Get-Content -Raw -Encoding UTF8 $ManifestFile | ConvertFrom-Json
    $actualSize = (Get-Item $ZipFile).Length
    if ($actualSize -ne [int64]$m.packageSizeBytes) {
        throw "Tamano de paquete invalido (esperado $($m.packageSizeBytes), obtenido $actualSize)."
    }

    $actualHash = (Get-FileHash -Algorithm SHA256 -Path $ZipFile).Hash.ToLowerInvariant()
    if ($actualHash -ne $m.sha256Hex.ToLowerInvariant()) {
        throw "SHA-256 no coincide con el manifiesto."
    }

    if ($PubKeyHex -ne "") {
        $cleanHex = ($PubKeyHex -replace '\s', '')
        if ($cleanHex.Length -ne 144) { throw "PublicKeyHex debe tener 144 caracteres hex (72 bytes EccPublicBlob)." }
        $pubBytes = New-Object byte[] 72
        for ($i = 0; $i -lt 72; $i++) {
            $pubBytes[$i] = [Convert]::ToByte($cleanHex.Substring($i * 2, 2), 16)
        }
        $payload = "$($m.version)|$($m.channel)|$($m.packageFileName)|$($m.packageSizeBytes)|$($m.sha256Hex.ToLowerInvariant())|$($m.minCompatibleVersion)"
        $sigBytes = [Convert]::FromBase64String($m.signatureBase64)
        $cngKey = [System.Security.Cryptography.CngKey]::Import($pubBytes, [System.Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)
        $ecdsa = [System.Security.Cryptography.ECDsaCng]::new($cngKey)
        $ecdsa.HashAlgorithm = [System.Security.Cryptography.CngAlgorithm]::Sha256
        $ok = $ecdsa.VerifyData([System.Text.Encoding]::UTF8.GetBytes($payload), $sigBytes)
        $ecdsa.Dispose()
        $cngKey.Dispose()
        if (-not $ok) { throw "Firma ECDSA P-256 invalida en el manifiesto." }
    }
}

# Safety guard: NEVER allow InstallDir to overlap %LOCALAPPDATA%\OmniTube5
$userDataRoot = Join-Path $env:LOCALAPPDATA "OmniTube5"
$normInstall = [System.IO.Path]::GetFullPath($InstallDir).TrimEnd('\')
$normUserData = [System.IO.Path]::GetFullPath($userDataRoot).TrimEnd('\')
if ($normInstall -ieq $normUserData -or $normInstall.StartsWith($normUserData + '\', [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Seguridad: InstallDir no puede solaparse con los datos de usuario ($userDataRoot)."
}

if ($WaitPid -gt 0) {
    Wait-ForProcessExit -ProcessId $WaitPid
}

if ($ManifestPath -ne "" -and $PackageZip -ne "") {
    Verify-SignedManifest -ManifestFile $ManifestPath -ZipFile $PackageZip -PubKeyHex $PublicKeyHex
}

# Resolve payload source
$tempExtract = $null
if ($PackageZip -ne "") {
    if (-not (Test-Path $PackageZip)) { throw "PackageZip no encontrado: $PackageZip" }
    $tempExtract = Join-Path ([System.IO.Path]::GetTempPath()) ("omnitube5_install_" + [Guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Force -Path $tempExtract | Out-Null
    Expand-Archive -Path $PackageZip -DestinationPath $tempExtract -Force
    $SourceDir = $tempExtract
} elseif ($SourceDir -eq "") {
    $SourceDir = $PSScriptRoot
}

if (-not (Test-Path -LiteralPath (Join-Path $SourceDir "OmniTube5.exe"))) {
    if ($tempExtract -and (Test-Path -LiteralPath $tempExtract)) { Remove-Item -LiteralPath $tempExtract -Recurse -Force }
    throw "No se encontro OmniTube5.exe en $SourceDir."
}

New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null

# Backup existing installation binaries to rollback/<oldVersion>/
$backupDir = $null
$existingExe = Join-Path $InstallDir "OmniTube5.exe"
if (Test-Path $existingExe) {
    $oldVersion = "previous"
    $oldVerFile = Join-Path $InstallDir "VERSION"
    if (Test-Path $oldVerFile) {
        $v = (Get-Content -Raw $oldVerFile).Trim()
        if ($v -ne "") { $oldVersion = ($v -replace '[^0-9A-Za-z._-]', '_') }
    }
    $backupDir = Join-Path $InstallDir "rollback\$oldVersion"
    if (Test-Path -LiteralPath $backupDir) { Remove-Item -LiteralPath $backupDir -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
    Get-ChildItem -Path $InstallDir -File | ForEach-Object {
        Copy-Item -Force $_.FullName (Join-Path $backupDir $_.Name)
    }
}

try {
    Get-ChildItem -Path $SourceDir -File | ForEach-Object {
        Copy-Item -Force $_.FullName (Join-Path $InstallDir $_.Name)
    }
    $docsSrc = Join-Path $SourceDir "docs"
    if (Test-Path -LiteralPath $docsSrc) {
        $docsDst = Join-Path $InstallDir "docs"
        New-Item -ItemType Directory -Force -Path $docsDst | Out-Null
        Copy-Item -Recurse -Force (Join-Path $docsSrc "*") $docsDst
    }
    $tabsSrc = Join-Path $SourceDir "omnitabs_assets"
    if (Test-Path -LiteralPath $tabsSrc) {
        $tabsDst = Join-Path $InstallDir "omnitabs_assets"
        if (Test-Path -LiteralPath $tabsDst) { Remove-Item -LiteralPath $tabsDst -Recurse -Force }
        Copy-Item -Recurse -Force $tabsSrc $tabsDst
    }
    foreach ($sub in @("ai_worker", "scripts", "assets")) {
        $subSrc = Join-Path $SourceDir $sub
        if (Test-Path -LiteralPath $subSrc) {
            $subDst = Join-Path $InstallDir $sub
            if (Test-Path -LiteralPath $subDst) { Remove-Item -LiteralPath $subDst -Recurse -Force }
            Copy-Item -Recurse -Force $subSrc $subDst
        }
    }

    # Ensure install.ps1 and uninstall.ps1 are present in InstallDir for future updates/uninstalls
    foreach ($helper in @("install.ps1", "uninstall.ps1")) {
        $localHelper = Join-Path $PSScriptRoot $helper
        $targetHelper = Join-Path $InstallDir $helper
        if ((Test-Path $localHelper) -and ($localHelper -ne $targetHelper)) {
            Copy-Item -Force $localHelper $targetHelper
        }
    }
}
catch {
    Write-Warning "Error durante la instalacion: $_. Ejecutando rollback automatico..."
    if ($backupDir -and (Test-Path $backupDir)) {
        Get-ChildItem -Path $backupDir -File | ForEach-Object {
            Copy-Item -Force $_.FullName (Join-Path $InstallDir $_.Name)
        }
        Write-Warning "Rollback completado desde $backupDir."
    }
    if ($tempExtract -and (Test-Path -LiteralPath $tempExtract)) { Remove-Item -LiteralPath $tempExtract -Recurse -Force }
    throw
}
finally {
    if ($tempExtract -and (Test-Path -LiteralPath $tempExtract)) { Remove-Item -LiteralPath $tempExtract -Recurse -Force }
}

$installedVersion = "0.5.0"
$verFile = Join-Path $InstallDir "VERSION"
if (Test-Path $verFile) {
    $installedVersion = (Get-Content -Raw $verFile).Trim()
}

if (-not $NoShortcuts) {
    $wsh = New-Object -ComObject WScript.Shell
    $startMenuDir = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\OmniTube 5"
    New-Item -ItemType Directory -Force -Path $startMenuDir | Out-Null
    $lnk = $wsh.CreateShortcut((Join-Path $startMenuDir "OmniTube 5.lnk"))
    $lnk.TargetPath = Join-Path $InstallDir "OmniTube5.exe"
    $lnk.IconLocation = "$(Join-Path $InstallDir 'OmniTube5.exe'),0"
    $lnk.WorkingDirectory = $InstallDir
    $lnk.Description = "OmniTube 5 - Professional Guitar Workstation"
    $lnk.Save()

    if ($CreateDesktopShortcut) {
        $desk = [Environment]::GetFolderPath("Desktop")
        $dlnk = $wsh.CreateShortcut((Join-Path $desk "OmniTube 5.lnk"))
        $dlnk.TargetPath = Join-Path $InstallDir "OmniTube5.exe"
        $dlnk.IconLocation = "$(Join-Path $InstallDir 'OmniTube5.exe'),0"
        $dlnk.WorkingDirectory = $InstallDir
        $dlnk.Description = "OmniTube 5 - Professional Guitar Workstation"
        $dlnk.Save()
    }
}

if (-not $SkipRegistry) {
    $regPath = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\OmniTube5"
    New-Item -Path $regPath -Force | Out-Null
    $uninstallScript = Join-Path $InstallDir "uninstall.ps1"
    Set-ItemProperty -Path $regPath -Name "DisplayName" -Value "OmniTube 5"
    Set-ItemProperty -Path $regPath -Name "DisplayVersion" -Value $installedVersion
    Set-ItemProperty -Path $regPath -Name "Publisher" -Value "OmniTube 5 Project"
    Set-ItemProperty -Path $regPath -Name "InstallLocation" -Value $InstallDir
    Set-ItemProperty -Path $regPath -Name "DisplayIcon" -Value "$(Join-Path $InstallDir 'OmniTube5.exe'),0"
    Set-ItemProperty -Path $regPath -Name "UninstallString" -Value "powershell.exe -ExecutionPolicy Bypass -File `"$uninstallScript`" -InstallDir `"$InstallDir`""
    Set-ItemProperty -Path $regPath -Name "NoModify" -Value 1 -Type DWord
    Set-ItemProperty -Path $regPath -Name "NoRepair" -Value 1 -Type DWord
}

Write-Host "[OK] OmniTube 5 v$installedVersion instalado en: $InstallDir" -ForegroundColor Green
Write-Host "[OK] Datos de usuario preservados en: $userDataRoot" -ForegroundColor Cyan
exit 0
