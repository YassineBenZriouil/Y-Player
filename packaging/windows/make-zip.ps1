<#
.SYNOPSIS
  Build Y-Player (Release) and package a portable zip that runs on a clean Windows box (ADR-025).

.DESCRIPTION
  powershell -ExecutionPolicy Bypass -File packaging\windows\make-zip.ps1 [-Version 1.2.3] [-SkipBuild]

  Output: build\package\Y-Player-<version>-windows-x64.zip with one top-level folder holding
  Y-Player.exe, libmpv-2.dll, the windeployqt output (Qt DLLs + plugins) and the app-local MSVC
  runtime DLLs (the dev build skips those: app/CMakeLists.txt runs windeployqt --no-compiler-runtime).
  -Version defaults to the CMake project version. -SkipBuild reuses build\release.
#>
param(
    [string]$Version = '',
    [switch]$SkipBuild
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $Version) {
    $m = Select-String -Path (Join-Path $Root 'CMakeLists.txt') -Pattern '^project\(YPlayer VERSION ([0-9.]+)'
    if (-not $m) { throw 'could not read the project version from CMakeLists.txt' }
    $Version = $m.Matches[0].Groups[1].Value
}

$Bin = Join-Path $Root 'build\release\bin'
$QtBin = Join-Path $Root 'deps\qt\6.9.3\msvc2022_64\bin'
$PkgDir = Join-Path $Root 'build\package'
$Name = "Y-Player-$Version-windows-x64"
$Stage = Join-Path $PkgDir "windows\$Name"
$Zip = Join-Path $PkgDir "$Name.zip"

if (-not $SkipBuild) {
    # Fetches deps, finds MSVC, configures and builds the app only (no tests).
    & (Join-Path $Root 'scripts\build.cmd') release exe
    if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
}
foreach ($f in @("$Bin\Y-Player.exe", "$Bin\libmpv-2.dll", "$QtBin\windeployqt.exe")) {
    if (-not (Test-Path $f)) { throw "missing $f (build first)" }
}

Write-Host "== staging $Stage"
if (Test-Path (Join-Path $PkgDir 'windows')) { Remove-Item -Recurse -Force (Join-Path $PkgDir 'windows') }
New-Item -ItemType Directory -Force -Path $Stage | Out-Null
Copy-Item "$Bin\Y-Player.exe", "$Bin\libmpv-2.dll" -Destination $Stage

Write-Host '== windeployqt'
# Same switches as the dev build (app/CMakeLists.txt): D3D11 needs neither the system d3dcompiler copy
# nor the software OpenGL fallback; translations are embedded (:/i18n).
& "$QtBin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw `
    --no-compiler-runtime --verbose 1 (Join-Path $Stage 'Y-Player.exe')
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed ($LASTEXITCODE)" }

Write-Host '== MSVC runtime (app-local)'
$redist = $env:VCToolsRedistDir
if (-not $redist) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found: install Visual Studio Build Tools' }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'no Visual Studio with the C++ x64 tools found' }
    $redist = Get-ChildItem (Join-Path $vs 'VC\Redist\MSVC') -Directory |
        Where-Object { $_.Name -match '^\d+\.' } | Sort-Object { [version]$_.Name } | Select-Object -Last 1 |
        ForEach-Object { $_.FullName }
}
$crt = Get-ChildItem (Join-Path $redist 'x64') -Directory -Filter 'Microsoft.VC*.CRT' -ErrorAction SilentlyContinue |
    Sort-Object Name | Select-Object -Last 1
if (-not $crt) { throw "no Microsoft.VC*.CRT folder under $redist\x64" }
Get-ChildItem $crt.FullName -Filter '*.dll' | Copy-Item -Destination $Stage
Write-Host "  from $($crt.FullName)"

Write-Host '== checking'
foreach ($f in @('Y-Player.exe', 'libmpv-2.dll', 'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Widgets.dll',
                 'platforms\qwindows.dll', 'vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll')) {
    if (-not (Test-Path (Join-Path $Stage $f))) { throw "package is missing $f" }
}

Write-Host "== zip $Zip"
if (Test-Path $Zip) { Remove-Item -Force $Zip }
Compress-Archive -Path $Stage -DestinationPath $Zip -CompressionLevel Optimal
Write-Host ''
Write-Host "Package OK: $Zip"
