# Builds what people download: the installer, a portable zip and checksums.
# Results go to build\dist. Used on this computer and by GitHub alike.
param(
    [string]$QtRoot = "",
    # Package the existing build again without compiling or testing it.
    [switch]$SkipBuild,
    # A release tag such as v1.2.3; packaging stops if it is not this version.
    [string]$Tag = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$buildDir = Join-Path $repoRoot "build\package"
$stageDir = Join-Path $repoRoot "build\stage\DesktopCompanion"
$distDir = Join-Path $repoRoot "build\dist"

$cmakeText = Get-Content (Join-Path $repoRoot "CMakeLists.txt") -Raw
if ($cmakeText -notmatch 'project\(DesktopCompanion VERSION (\d+\.\d+\.\d+)') { throw "No version found in CMakeLists.txt." }
$version = $Matches[1]
if ($Tag -and $Tag -ne "v$version") { throw "The tag is $Tag, but CMakeLists.txt says $version. Change one of them." }

$innoSetup = @(
    Get-Command ISCC.exe -ErrorAction SilentlyContinue | ForEach-Object Source
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe"
) | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $innoSetup) { throw "Inno Setup 6 was not found. Install it from https://jrsoftware.org/isdl.php" }

if (-not $SkipBuild) {
    # Also prepares the compiler and Qt environment used below.
    & (Join-Path $PSScriptRoot "start-project.ps1") -Preset windows-package -QtRoot $QtRoot -BuildOnly
}

if (-not (Test-Path (Join-Path $repoRoot "build\whisper\LICENSE.txt"))) { & (Join-Path $PSScriptRoot "build-whisper.ps1") }

$cache = Get-Content (Join-Path $buildDir "CMakeCache.txt")
$qtDir = ($cache | Select-String '^Qt6_DIR:PATH=(.+)$').Matches[0].Groups[1].Value
$windeployqt = Join-Path $qtDir "..\..\..\bin\windeployqt.exe"
$compiler = ($cache | Select-String '^CMAKE_CXX_COMPILER:\w+=(.+)$').Matches[0].Groups[1].Value

# Only ever this script's own output.
foreach ($directory in $stageDir, $distDir) {
    if (Test-Path $directory) { Remove-Item -Recurse -Force $directory }
    New-Item -ItemType Directory -Force $directory | Out-Null
}
Copy-Item (Join-Path $buildDir "DesktopCompanion.exe") $stageDir

$env:PATH = "$(Split-Path $windeployqt);$env:PATH"
& $windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime `
    --qmldir (Join-Path $repoRoot "qml") (Join-Path $stageDir "DesktopCompanion.exe") | Out-Null
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed with exit code $LASTEXITCODE." }

Copy-Item -Recurse (Join-Path $repoRoot "build\whisper") (Join-Path $stageDir "whisper")

# The files are public; the folder names of this computer are not.
foreach ($program in Get-ChildItem $stageDir -Recurse -Filter *.exe) {
    $content = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($program.FullName))
    foreach ($folder in $repoRoot, $repoRoot.Replace("\", "/"), $env:USERPROFILE) {
        if ($content.IndexOf($folder, [StringComparison]::OrdinalIgnoreCase) -ge 0) { throw "$($program.Name) contains the folder name $folder." }
    }
}

# The C++ runtime goes next to the program, so nothing else has to be installed.
$vcRoot = $compiler -replace '[\\/]Tools[\\/]MSVC[\\/].*$', ''
$runtime = Get-ChildItem (Join-Path $vcRoot "Redist\MSVC\*\x64\Microsoft.VC*.CRT") -Directory |
    Sort-Object { [version]$_.Parent.Parent.Name } | Select-Object -Last 1
if (-not $runtime) { throw "The Visual C++ runtime was not found below $vcRoot." }
foreach ($name in "msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll", "vcruntime140.dll", "vcruntime140_1.dll") {
    Copy-Item (Join-Path $runtime.FullName $name) $stageDir
}

Copy-Item (Join-Path $repoRoot "LICENSE") (Join-Path $stageDir "LICENSE.txt")
Copy-Item (Join-Path $repoRoot "packaging\licenses\LGPL-3.0.txt") $stageDir
Copy-Item (Join-Path $repoRoot "packaging\THIRD-PARTY.txt") $stageDir
Copy-Item (Join-Path $repoRoot "docs\PRIVACY.md") $stageDir

& $innoSetup /Qp "/DAppVersion=$version" "/DStageDir=$stageDir" "/DOutputDir=$distDir" (Join-Path $repoRoot "packaging\installer.iss")
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed with exit code $LASTEXITCODE." }
Compress-Archive -Path $stageDir -DestinationPath (Join-Path $distDir "DesktopCompanion-$version-portable.zip")

$sums = Get-ChildItem $distDir -File | ForEach-Object { "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower())  $($_.Name)" }
$sums | Set-Content (Join-Path $distDir "SHA256SUMS.txt")
Get-ChildItem $distDir | ForEach-Object { Write-Host ("{0,8:N1} MB  {1}" -f ($_.Length / 1MB), $_.Name) }
