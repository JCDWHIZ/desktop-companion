param(
    [Parameter(Mandatory = $false)]
    [string]$QtRoot = "",

    [Parameter(Mandatory = $false)]
    [ValidateSet("windows-debug", "windows-release")]
    [string]$Preset = "windows-debug",

    [Parameter(Mandatory = $false)]
    [switch]$Run
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$repositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$qtPathFile = Join-Path $repositoryRoot ".qt-path"

function Require-Command {
    param([Parameter(Mandatory = $true)][string]$Name)

    if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) {
        throw "Required command '$Name' was not found. See README.md for prerequisites or use .\scripts\start-project.ps1."
    }
}

Require-Command "cmake"
Require-Command "ninja"

function Resolve-QtPath {
    param([string]$Explicit)

    $candidates = @()
    if ($Explicit) { $candidates += $Explicit }
    if (Test-Path $qtPathFile) {
        $saved = (Get-Content $qtPathFile -ErrorAction SilentlyContinue).Trim()
        if ($saved) { $candidates += $saved }
    }
    if ($env:QT_DIR) { $candidates += $env:QT_DIR }
    if ($env:CMAKE_PREFIX_PATH) { $candidates += $env:CMAKE_PREFIX_PATH }

    if (Test-Path "C:\Qt") {
        $qtDirs = Get-ChildItem "C:\Qt" -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -match "^6\." } |
            Sort-Object Name -Descending

        foreach ($d in $qtDirs) {
            $msvcDirs = Get-ChildItem $d.FullName -Directory -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -match "^msvc.*64" } |
                Sort-Object Name -Descending
            foreach ($m in $msvcDirs) {
                $candidates += $m.FullName
            }
        }
    }

    foreach ($cand in $candidates) {
        if (-not $cand) { continue }
        $resolved = $cand.Trim()
        if ((Test-Path (Join-Path $resolved "lib\cmake\Qt6")) -or (Test-Path (Join-Path $resolved "bin\qmake.exe"))) {
            return (Resolve-Path $resolved).Path
        }
    }
    return $null
}

$resolvedQt = Resolve-QtPath -Explicit $QtRoot
if ($resolvedQt) {
    $env:CMAKE_PREFIX_PATH = $resolvedQt
    Write-Host "Using Qt from: $resolvedQt"
}

Push-Location $repositoryRoot

try {
    Write-Host "Configuring preset: $Preset"
    cmake --preset $Preset

    Write-Host "Building preset: $Preset"
    cmake --build --preset $Preset

    if ($Preset -eq "windows-debug") {
        Write-Host "Running tests"
        ctest --preset windows-debug
    }

    if ($Run) {
        $configuration = if ($Preset -eq "windows-debug") { "debug" } else { "release" }
        $executable = Join-Path $repositoryRoot "build\$configuration\DesktopCompanion.exe"

        if (-not (Test-Path $executable)) {
            throw "Build succeeded but the executable was not found at: $executable"
        }

        if ($resolvedQt) {
            $qtBin = Join-Path $resolvedQt "bin"
            if ($env:PATH -notlike "*$qtBin*") {
                $env:PATH = "$qtBin;$env:PATH"
            }
            $env:QML2_IMPORT_PATH = (Join-Path $resolvedQt "qml")
            $env:QT_PLUGIN_PATH = (Join-Path $resolvedQt "plugins")
        }

        Write-Host "Launching Desktop Companion"
        Start-Process -FilePath $executable
    }
}
finally {
    Pop-Location
}
