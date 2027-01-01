param(
    [ValidateSet("windows-debug", "windows-release", "windows-package", "msys2-ucrt64-3d")]
    [string]$Preset,

    [switch]$Release,

    [string]$QtRoot = "",

    [switch]$Reconfigure,

    [switch]$BuildOnly,

    [switch]$SkipTests,

    [string[]]$ApplicationArguments = @()
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

if ($Release -and $Preset -ne "msys2-ucrt64-3d") {
    $Preset = "windows-release"
} elseif (-not $Preset) {
    # For everyday use the optimised MSYS2 build, which needs far less processor
    # time than Debug, if its tools are installed. A given Qt kit is an MSVC one.
    $msys2Tools = "bin\cmake.exe", "bin\ninja.exe", "bin\g++.exe", "lib\cmake\Qt6Quick\Qt6QuickConfig.cmake"
    $missing = $msys2Tools | Where-Object { -not (Test-Path (Join-Path "C:\msys64\ucrt64" $_)) }
    $Preset = if ($QtRoot -or $missing) { "windows-debug" } else { "msys2-ucrt64-3d" }
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$qtPathFile = Join-Path $repoRoot ".qt-path"

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host " Desktop Companion - Build and Launch" -ForegroundColor Cyan
Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "Repository: $repoRoot"
Write-Host "Preset:     $Preset`n"

# 1. Initialize MSVC Environment
function Initialize-VsDevEnvironment {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) {
        Write-Host "MSVC compiler already active in session." -ForegroundColor Green
        return $true
    }

    Write-Host "Initializing Visual Studio developer environment..." -ForegroundColor Cyan
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) {
        throw "vswhere.exe was not found. Please install Visual Studio 2022+ with C++ development tools."
    }

    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vsPath -or -not (Test-Path $vsPath)) {
        throw "Visual Studio with C++ development tools was not found."
    }

    $devShell = Join-Path $vsPath "Common7\Tools\Launch-VsDevShell.ps1"
    if (Test-Path $devShell) {
        & $devShell -Arch amd64 -HostArch amd64 | Out-Null
    } else {
        throw "Launch-VsDevShell.ps1 could not be found in Visual Studio."
    }

    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        throw "Failed to initialize MSVC compiler (cl.exe). Verify Visual Studio installation."
    }

    Write-Host "MSVC compiler initialized." -ForegroundColor Green
    return $true
}

$isMsys2 = $Preset -eq "msys2-ucrt64-3d"
if (-not $isMsys2) {
    Initialize-VsDevEnvironment | Out-Null
    if (-not (Get-Command cmake.exe -ErrorAction SilentlyContinue)) {
        throw "cmake.exe was not found in PATH after initializing Visual Studio."
    }
    if (-not (Get-Command ninja.exe -ErrorAction SilentlyContinue)) {
        throw "ninja.exe was not found in PATH after initializing Visual Studio."
    }
}

# 2. Discover Qt 6 kit
function Resolve-QtKit {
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

    $userQt = Join-Path $env:USERPROFILE "Qt"
    if (Test-Path $userQt) {
        $qtDirs = Get-ChildItem $userQt -Directory -ErrorAction SilentlyContinue |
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

if ($isMsys2) {
    $resolvedQt = "C:\msys64\ucrt64"
    if (-not (Test-Path (Join-Path $resolvedQt "lib\cmake\Qt6Quick\Qt6QuickConfig.cmake"))) {
        throw "Qt Quick was not found in $resolvedQt. Install mingw-w64-ucrt-x86_64-qt6-declarative from the MSYS2 UCRT64 shell."
    }
    $cmakeExecutable = Join-Path $resolvedQt "bin\cmake.exe"
    $ctestExecutable = Join-Path $resolvedQt "bin\ctest.exe"
    $env:QML2_IMPORT_PATH = (Join-Path $resolvedQt "share\qt6\qml")
    $env:QT_PLUGIN_PATH = (Join-Path $resolvedQt "share\qt6\plugins")
} else {
    $resolvedQt = Resolve-QtKit -Explicit $QtRoot
    if (-not $resolvedQt) { throw "Qt 6 kit was not found. Run .\scripts\install-dependencies.ps1 or pass -QtRoot." }
    $cmakeExecutable = "cmake.exe"
    $ctestExecutable = "ctest.exe"
    $env:QML2_IMPORT_PATH = (Join-Path $resolvedQt "qml")
    $env:QT_PLUGIN_PATH = (Join-Path $resolvedQt "plugins")
}
$env:CMAKE_PREFIX_PATH = $resolvedQt
$qtBin = Join-Path $resolvedQt "bin"
if ($env:PATH -notlike "*$qtBin*") { $env:PATH = "$qtBin;" + $env:PATH }
Write-Host "Using Qt from: $resolvedQt" -ForegroundColor Green

# 3. Configure CMake
Push-Location $repoRoot
try {
    $subDir = if ($Preset -eq "windows-debug") { "debug" } elseif ($Preset -eq "windows-release") { "release" } elseif ($Preset -eq "windows-package") { "package" } else { "msys2-ucrt64-3d" }
    $ninjaBuildFile = Join-Path $repoRoot "build\$subDir\build.ninja"

    if ($Reconfigure -or (-not (Test-Path $ninjaBuildFile))) {
        Write-Host "`nConfiguring CMake preset: $Preset..." -ForegroundColor Cyan
        & $cmakeExecutable --preset $Preset
        if ($LASTEXITCODE -ne 0) {
            throw "CMake configure failed with exit code $LASTEXITCODE."
        }
    } else {
        Write-Host "CMake configuration is up to date (use -Reconfigure to force reconfigure)." -ForegroundColor DarkGray
    }

    # 4. Build
    Write-Host "`nBuilding preset: $Preset..." -ForegroundColor Cyan
    & $cmakeExecutable --build --preset $Preset
    if ($LASTEXITCODE -ne 0) {
        throw "CMake build failed with exit code $LASTEXITCODE."
    }
    Write-Host "Build succeeded." -ForegroundColor Green

    # 5. Run Tests
    if ($Preset -ne "windows-release" -and -not $SkipTests) {
        Write-Host "`nRunning behaviour tests..." -ForegroundColor Cyan
        & $ctestExecutable --preset $Preset --output-on-failure --parallel 4
        if ($LASTEXITCODE -ne 0) {
            throw "Behaviour tests failed with exit code $LASTEXITCODE."
        }
        Write-Host "All tests passed." -ForegroundColor Green
    }

    # 6. Launch Application
    if (-not $BuildOnly) {
        $executable = Join-Path $repoRoot "build\$subDir\DesktopCompanion.exe"
        if (-not (Test-Path $executable)) {
            throw "Executable was not found at: $executable"
        }

        $qtBin = Join-Path $resolvedQt "bin"
        if ($env:PATH -notlike "*$qtBin*") {
            $env:PATH = "$qtBin;" + $env:PATH
        }
        $qmlDirectory = if ($isMsys2) { "share\qt6\qml" } else { "qml" }
        $pluginDirectory = if ($isMsys2) { "share\qt6\plugins" } else { "plugins" }
        $env:QML2_IMPORT_PATH = (Join-Path $resolvedQt $qmlDirectory)
        $env:QT_PLUGIN_PATH = (Join-Path $resolvedQt $pluginDirectory)

        Write-Host "`n==========================================================" -ForegroundColor Green
        Write-Host " Launching Desktop Companion!" -ForegroundColor Green
        Write-Host " Executable: $executable" -ForegroundColor Gray
        Write-Host "==========================================================" -ForegroundColor Green
        # Only one companion runs at a time; this build takes over from another.
        if ($ApplicationArguments -notcontains "--benchmark-clip") {
            Start-Process -FilePath $executable -ArgumentList "--quit" -Wait
        }
        # Windows PowerShell refuses an empty argument list.
        $launch = @{ FilePath = $executable; WorkingDirectory = $repoRoot }
        if ($ApplicationArguments) { $launch.ArgumentList = $ApplicationArguments }
        Start-Process @launch
    } else {
        Write-Host "`nBuild complete (-BuildOnly specified, skipping launch)." -ForegroundColor Green
    }
}
finally {
    Pop-Location
}
