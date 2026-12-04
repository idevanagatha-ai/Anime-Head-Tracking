# Shared helpers. Dot-sourced by build.ps1, install.ps1 and uninstall.ps1.
$PluginName = 'anime-head-privacy-filter'
$MinObsMajor = 31

function Find-ObsDir([string]$Requested) {
    $candidates = @()
    if ($Requested) {
        $candidates += $Requested
    } else {
        foreach ($key in 'HKLM:\SOFTWARE\OBS Studio', 'HKLM:\SOFTWARE\WOW6432Node\OBS Studio') {
            $item = Get-Item -Path $key -ErrorAction SilentlyContinue
            if ($item) { $candidates += $item.GetValue('') }
        }
        $candidates += (Join-Path $env:ProgramFiles 'obs-studio')
    }
    foreach ($dir in $candidates) {
        if ($dir -and (Test-Path (Join-Path $dir 'bin\64bit\obs64.exe'))) {
            return (Resolve-Path $dir).Path
        }
    }
    throw "OBS Studio (64-bit) was not found. Pass its folder with -ObsDir 'D:\path\to\obs-studio'."
}

function Get-ObsVersion([string]$ObsDir) {
    $info = (Get-Item (Join-Path $ObsDir 'bin\64bit\obs64.exe')).VersionInfo
    foreach ($text in $info.ProductVersion, $info.FileVersion) {
        if ($text -match '^\s*(\d+)\.(\d+)\.(\d+)') {
            return [version]"$($Matches[1]).$($Matches[2]).$($Matches[3])"
        }
    }
    throw "Could not read the OBS version from obs64.exe."
}

function Backup-Folder([string]$Folder) {
    # Kept outside the plugin directory so OBS never scans the backups.
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
    $dest = Join-Path $env:LOCALAPPDATA "$PluginName\backups\$stamp"
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    Copy-Item -Path $Folder -Destination $dest -Recurse -Force
    Write-Host "Backup saved to $dest"
}

function Assert-ObsClosed {
    if (Get-Process -Name obs64 -ErrorAction SilentlyContinue) {
        throw "OBS is running. Close OBS completely, then run this script again."
    }
}
