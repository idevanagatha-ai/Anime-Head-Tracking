<# Removes only this plugin. A backup is kept. #>
param([string]$ObsDir, [switch]$Portable)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

Assert-ObsClosed
if ($Portable) {
    $target = Join-Path (Find-ObsDir $ObsDir) "plugins\$PluginName"
} else {
    $target = Join-Path $env:ProgramData "obs-studio\plugins\$PluginName"
}
if (-not (Test-Path $target)) {
    Write-Host "Nothing to remove at $target"
    return
}
Backup-Folder $target
Remove-Item -Recurse -Force $target
Write-Host "Removed $target"
Write-Host "WARNING: without the plugin, OBS shows your webcam UNFILTERED."
