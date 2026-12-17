<#
.SYNOPSIS
  Test the Home Assistant protocol code and render the firmware UI on a PC
  (no board needed), then regenerate docs/images.

.DESCRIPTION
  Builds two programs with MSVC against small ESP-IDF stubs:
    proto_test.exe  feeds Home Assistant WebSocket messages to main/ha/ha_proto.c
    preview.exe     runs main/ui + the demo home through a scripted session
  then converts the frames to PNG stills, hero.png and demo.gif with frames.py
  (pip install pillow numpy).

  LVGL and cJSON come from managed_components, which appear after the first
  firmware build (tools/build.ps1 puts them in its work folder).

.EXAMPLE
  .\tools\preview\render.ps1
  .\tools\preview\render.ps1 -ComponentsDir C:\esp-build\s31-home-panel\managed_components
#>
param(
    [string]$ComponentsDir,
    [string]$OutDir,
    [string]$WorkDir = (Join-Path $env:TEMP 's31-home-panel-preview'),
    [switch]$TestOnly
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$root = Split-Path -Parent (Split-Path -Parent $here)
if (-not $OutDir) { $OutDir = Join-Path $root 'docs\images' }
if (-not $ComponentsDir) {
    $candidates = @(
        (Join-Path $root 'managed_components'),
        (Join-Path $env:USERPROFILE 'esp-build\s31-home-panel\managed_components')
    )
    $ComponentsDir = $candidates | Where-Object { Test-Path (Join-Path $_ 'lvgl__lvgl\lvgl.h') } | Select-Object -First 1
    if (-not $ComponentsDir) { throw 'managed_components not found: build the firmware once, or pass -ComponentsDir' }
}
$lvgl = Join-Path $ComponentsDir 'lvgl__lvgl'
$cjson = Join-Path $ComponentsDir 'espressif__cjson\cJSON'

# MSVC environment
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio with the C++ workload is required' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}
New-Item -ItemType Directory -Force $WorkDir | Out-Null

function Build-Exe([string]$name, [string[]]$sources) {
    $obj = Join-Path $WorkDir "obj-$name"
    New-Item -ItemType Directory -Force $obj | Out-Null
    $rsp = Join-Path $WorkDir "$name.rsp"
    $lines = @(
        '/nologo', '/O2', '/MP', '/std:c11', '/utf-8', '/W0',
        '/DLV_CONF_INCLUDE_SIMPLE', '/D_CRT_SECURE_NO_WARNINGS', '/D_USE_MATH_DEFINES',
        "/I`"$here`"", "/I`"$here\stubs`"", "/I`"$lvgl`"", "/I`"$cjson`"",
        "/I`"$root\main\ui`"", "/I`"$root\main\ha`"", "/I`"$root\main\app`"",
        "/FI`"$here\stubs\compat.h`"",
        "/Fo`"$obj\\`"", "/Fe`"$WorkDir\$name.exe`""
    ) + ($sources | ForEach-Object { "`"$_`"" })
    # UTF-16 so cl reads non-ASCII paths correctly
    [IO.File]::WriteAllLines($rsp, $lines, [Text.Encoding]::Unicode)
    cl "@$rsp" | Where-Object { $_ -match ': (fatal )?error|warning C4013' }
    if ($LASTEXITCODE) { throw "compile of $name failed ($LASTEXITCODE)" }
}

$common = @((Join-Path $cjson 'cJSON.c'), "$root\main\ha\model.c", "$root\main\app\status.c")
Build-Exe 'proto_test' ($common + "$here\proto_test.c", "$root\main\ha\ha_proto.c")
& "$WorkDir\proto_test.exe"
if ($LASTEXITCODE) { throw "protocol test failed" }
if ($TestOnly) { return }

$ui = @(Get-ChildItem -Recurse -Filter *.c (Join-Path $lvgl 'src') | ForEach-Object FullName)
$ui += Get-ChildItem "$root\main\ui\*.c", "$root\main\fonts\*.c" | ForEach-Object FullName
$ui += $common + "$root\main\ha\demo.c", "$here\preview.c"
Build-Exe 'preview' $ui

foreach ($lang in 'en', 'zh') {
    & "$WorkDir\preview.exe" "$WorkDir\frames-$lang.raw" "$WorkDir\stills-$lang.txt" $lang | Out-Null
    if ($LASTEXITCODE) { throw "preview ($lang) failed ($LASTEXITCODE)" }
}
python (Join-Path $here 'frames.py') $WorkDir $OutDir
