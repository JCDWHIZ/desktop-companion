<#
.SYNOPSIS
    Compiles src/character/shaders into the .qsb packs committed next to them.
.DESCRIPTION
    Only needed after editing a shader. The MSVC Qt kit used for the app does
    not include Qt Shader Tools, so any other Qt 6.8+ qsb can be used here.
    Direct3D bytecode is compiled here because compiling at launch takes
    seconds. The output format is pinned to an older version so that the app's kit can read it.
#>
param([string]$QsbPath = "C:\msys64\ucrt64\bin\qsb.exe")

$ErrorActionPreference = "Stop"
if (-not (Test-Path -LiteralPath $QsbPath)) { throw "qsb was not found: $QsbPath" }
$shaders = Join-Path $PSScriptRoot "..\src\character\shaders"
$fxc = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\fxc.exe" -ErrorAction SilentlyContinue |
    Sort-Object FullName | Select-Object -Last 1
if (-not $fxc) { throw "fxc.exe was not found. Install the Windows SDK so that shaders ship precompiled." }
$oldPath = $env:PATH
$env:PATH = "$(Split-Path -Parent $QsbPath);$($fxc.DirectoryName);$oldPath"
try {
    foreach ($name in "robot.vert", "robot.frag", "ink.vert", "ink.frag", "fx.vert", "fx.frag") {
        $source = Join-Path $shaders $name
        & $QsbPath --qsbversion 65 --glsl "300 es,330" --hlsl 50 --fxc --msl 12 -o "$source.qsb" $source
        if ($LASTEXITCODE -ne 0) { throw "Baking $name failed." }
    }
}
finally { $env:PATH = $oldPath }
Write-Host "Baked shaders in $((Resolve-Path $shaders).Path)"
