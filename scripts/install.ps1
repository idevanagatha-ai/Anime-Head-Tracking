<#
Installs the built plugin. Close OBS first.

  powershell -ExecutionPolicy Bypass -File scripts\install.ps1
  ... -Portable -ObsDir D:\obs-portable     (portable OBS 33+)
#>
param([string]$ObsDir, [string]$PackageDir, [switch]$Portable)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$logDir = Join-Path $env:LOCALAPPDATA $PluginName
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
Start-Transcript -Path (Join-Path $logDir 'install.log') -Append | Out-Null
try {
    if (-not $PackageDir) { $PackageDir = Join-Path $PSScriptRoot "..\dist\$PluginName" }
    $files = "$PluginName.dll", 'data\locale\en-US.ini', 'data\shaders\censor.effect', 'build-info.json'
    foreach ($file in $files) {
        $path = Join-Path $PackageDir $file
        if (-not (Test-Path $path) -or (Get-Item $path).Length -eq 0) {
            throw "Package is incomplete (missing $file). Run scripts\build.ps1 first."
        }
    }

    Assert-ObsClosed
    $obs = Find-ObsDir $ObsDir
    $version = Get-ObsVersion $obs
    $built = [version](Get-Content (Join-Path $PackageDir 'build-info.json') -Raw | ConvertFrom-Json).obsVersion
    if ($version.Major -lt $built.Major -or ($version.Major -eq $built.Major -and $version.Minor -lt $built.Minor)) {
        throw "Plugin was built for OBS $built but OBS $version is installed. OBS would refuse to load it."
    }

    if ($Portable) {
        if ($version.Major -lt 33) { throw "-Portable is only supported for OBS 33 or newer." }
        $pluginsRoot = Join-Path $obs 'plugins'
    } else {
        $pluginsRoot = Join-Path $env:ProgramData 'obs-studio\plugins'
    }
    $target = Join-Path $pluginsRoot $PluginName

    # Only our own folder is ever touched.
    if (Test-Path $target) {
        Backup-Folder $target
        Remove-Item -Recurse -Force $target
    }
    # OBS 33 changed the layout; older versions use bin\64bit.
    if ($version.Major -ge 33) { $binDir = $target } else { $binDir = Join-Path $target 'bin\64bit' }
    New-Item -ItemType Directory -Force -Path $binDir | Out-Null
    Copy-Item (Join-Path $PackageDir "$PluginName.dll") $binDir -Force
    Copy-Item (Join-Path $PackageDir 'data') $target -Recurse -Force

    if (-not (Test-Path (Join-Path $binDir "$PluginName.dll"))) {
        throw "The DLL was not copied. Antivirus software may have blocked it."
    }
    Write-Host "Installed to $target (OBS $version)."
    Write-Host "Open OBS, then: webcam source > Filters > Effect Filters > + > Anime Head Privacy Filter"
} catch [System.UnauthorizedAccessException] {
    Write-Host "Access denied. Start PowerShell with 'Run as administrator' and try again."
    throw
} finally {
    Stop-Transcript | Out-Null
}
