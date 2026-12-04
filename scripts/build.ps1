<#
Builds the plugin for the OBS version installed on this PC (Windows x64 Release).
Needs: Visual Studio 2022 or newer (or Build Tools) with "Desktop development
with C++", CMake 3.22+, Git, and an internet connection for the first build.

  powershell -ExecutionPolicy Bypass -File scripts\build.ps1
#>
param([string]$ObsDir)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$work = Join-Path $root 'build'
$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force -Path $work | Out-Null

function Invoke-Checked([string]$What, [scriptblock]$Command) {
    & $Command
    if ($LASTEXITCODE -ne 0) { throw "$What failed (exit code $LASTEXITCODE)." }
}

# --- dependency checks -------------------------------------------------------
foreach ($tool in 'git', 'cmake') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        throw "'$tool' is not installed or not on PATH. See docs\INSTALLATION.md."
    }
}
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw "Visual Studio / Build Tools not found. See docs\INSTALLATION.md." }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "The C++ build tools are missing: install 'Desktop development with C++'." }

# Load the MSVC environment (needed for dumpbin.exe and lib.exe).
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}

# --- OBS headers matching the installed version ------------------------------
$obs = Find-ObsDir $ObsDir
$version = Get-ObsVersion $obs
if ($version.Major -lt $MinObsMajor) { throw "OBS $version is too old. Version $MinObsMajor or newer is required." }
Write-Host "OBS $version at $obs"

$src = Join-Path $work "obs-studio-$version"
if (-not (Test-Path (Join-Path $src 'libobs\obs-module.h'))) {
    if (Test-Path $src) { Remove-Item -Recurse -Force $src }
    Invoke-Checked 'Downloading OBS headers' {
        git clone --depth 1 --branch "$version" --filter=blob:none --sparse https://github.com/obsproject/obs-studio.git $src
    }
    Invoke-Checked 'Selecting libobs' { git -C $src sparse-checkout set libobs }
}

# --- import library generated from the installed obs.dll ---------------------
$dll = Join-Path $obs 'bin\64bit\obs.dll'
if (-not (Test-Path $dll)) { throw "obs.dll not found at $dll" }
$exports = @(dumpbin /nologo /exports $dll | ForEach-Object {
    if ($_ -match '^\s+\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]{8}\s+(\S+)') { $Matches[1] }
})
if ($exports.Count -lt 100) { throw "Could not read the export table of obs.dll." }
$def = Join-Path $work 'obs.def'
$lib = Join-Path $work 'obs.lib'
@('LIBRARY obs', 'EXPORTS') + $exports | Set-Content -Path $def -Encoding ascii
Invoke-Checked 'Creating obs.lib' { lib /nologo "/def:$def" /machine:x64 "/out:$lib" }

# --- build, test, package ----------------------------------------------------
$bin = Join-Path $work "plugin-$version"
Invoke-Checked 'CMake configure' {
    cmake -S $root -B $bin -A x64 "-DOBS_SOURCE_DIR=$($src -replace '\\','/')" "-DOBS_LIB=$($lib -replace '\\','/')"
}
Invoke-Checked 'Build' { cmake --build $bin --config Release }
Invoke-Checked 'Unit tests' { ctest --test-dir $bin -C Release --output-on-failure }
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
Invoke-Checked 'Packaging' { cmake --install $bin --config Release --prefix $dist }

@{ obsVersion = "$version" } | ConvertTo-Json |
    Set-Content -Path (Join-Path $dist "$PluginName\build-info.json") -Encoding ascii

Write-Host ""
Write-Host "Done. Plugin package: $dist\$PluginName"
Write-Host "Next: close OBS and run scripts\install.ps1"
