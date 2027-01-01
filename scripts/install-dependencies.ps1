<#
.SYNOPSIS
    Installs and verifies prerequisites for Desktop Companion on Windows.

.DESCRIPTION
    Checks for:
      1. Visual Studio 2022+ with Desktop development with C++ (MSVC & Windows SDK)
      2. CMake and Ninja (bundled in Visual Studio or system PATH)
      3. Python 3 (used to run the automated Qt installer)
      4. Qt 6 (6.5+ MSVC 64-bit kit with Core, Gui, Qml, Quick)
    
    If Qt 6 is not found, this script can automatically download and install official
    prebuilt Qt 6 binaries using 'aqtinstall' without requiring an interactive GUI
    or a Qt account login.

.PARAMETER InstallDir
    Target directory for automated Qt installation. Default is C:\Qt.

.PARAMETER QtVersion
    Qt 6 version to install if automated installation is used. Default is 6.8.2.

.PARAMETER QtRoot
    Explicit path to an existing Qt MSVC kit (e.g. C:\Qt\6.8.2\msvc2022_64).

.PARAMETER AutoInstallQt
    Automatically install Qt 6 without interactive prompt if not found.

.PARAMETER SkipQt
    Skip checking and installing Qt.
#>

[CmdletBinding()]
param(
    [string]$InstallDir = "C:\Qt",
    [string]$QtVersion = "6.8.2",
    [string]$QtRoot = "",
    [switch]$AutoInstallQt,
    [switch]$SkipQt
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$qtPathFile = Join-Path $repoRoot ".qt-path"

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host " Desktop Companion — Dependency Verification & Installer" -ForegroundColor Cyan
Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "Repository root: $repoRoot`n"

$allOk = $true

# ---------------------------------------------------------------------------
# 1. Visual Studio / MSVC C++ Toolchain
# ---------------------------------------------------------------------------
Write-Host "[1/4] Checking Visual Studio C++ Toolchain..." -ForegroundColor Yellow
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsFound = $false
$vsPath = ""

if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($vsPath -and (Test-Path $vsPath)) {
        $vsFound = $true
        $vsVersion = & $vswhere -latest -products * -property catalog_productDisplayVersion
        Write-Host "  [OK] Found Visual Studio ($vsVersion) at: $vsPath" -ForegroundColor Green
    }
}

if (-not $vsFound) {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) {
        Write-Host "  [OK] cl.exe found in PATH." -ForegroundColor Green
        $vsFound = $true
    } else {
        Write-Host "  [MISSING] Visual Studio 2022 with 'Desktop development with C++' was not detected." -ForegroundColor Red
        Write-Host "            You can install it via winget by running:" -ForegroundColor Yellow
        Write-Host "            winget install Microsoft.VisualStudio.2022.BuildTools --override `"--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended`"" -ForegroundColor White
        Write-Host "            or download the Visual Studio installer from: https://visualstudio.microsoft.com/" -ForegroundColor Yellow
        $allOk = $false
    }
}

# ---------------------------------------------------------------------------
# 2. CMake and Ninja
# ---------------------------------------------------------------------------
Write-Host "`n[2/4] Checking CMake and Ninja..." -ForegroundColor Yellow

$cmakeCmd = Get-Command cmake.exe -ErrorAction SilentlyContinue
$ninjaCmd = Get-Command ninja.exe -ErrorAction SilentlyContinue

$bundledCmake = if ($vsPath) { Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" } else { "" }
$bundledNinja = if ($vsPath) { Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" } else { "" }

if ($cmakeCmd) {
    Write-Host "  [OK] cmake.exe found in PATH: $($cmakeCmd.Source)" -ForegroundColor Green
} elseif ($bundledCmake -and (Test-Path $bundledCmake)) {
    Write-Host "  [OK] CMake is bundled with Visual Studio: $bundledCmake" -ForegroundColor Green
    Write-Host "       (Will be loaded automatically by start-project.ps1)" -ForegroundColor DarkGray
} else {
    Write-Host "  [MISSING] CMake was not found." -ForegroundColor Red
    Write-Host "            Install via: winget install Kitware.CMake" -ForegroundColor Yellow
    $allOk = $false
}

if ($ninjaCmd) {
    Write-Host "  [OK] ninja.exe found in PATH: $($ninjaCmd.Source)" -ForegroundColor Green
} elseif ($bundledNinja -and (Test-Path $bundledNinja)) {
    Write-Host "  [OK] Ninja is bundled with Visual Studio: $bundledNinja" -ForegroundColor Green
    Write-Host "       (Will be loaded automatically by start-project.ps1)" -ForegroundColor DarkGray
} else {
    Write-Host "  [MISSING] Ninja build tool was not found." -ForegroundColor Red
    Write-Host "            Install via: winget install Ninja-build.Ninja" -ForegroundColor Yellow
    $allOk = $false
}

# ---------------------------------------------------------------------------
# 3. Python 3 (used for automated Qt installer)
# ---------------------------------------------------------------------------
Write-Host "`n[3/4] Checking Python 3..." -ForegroundColor Yellow
$pyCmd = Get-Command python.exe -ErrorAction SilentlyContinue
if ($pyCmd) {
    try {
        $pyVer = & python.exe --version 2>&1
        Write-Host "  [OK] $pyVer found at: $($pyCmd.Source)" -ForegroundColor Green
    } catch {
        Write-Host "  [!] python.exe found but failed to run." -ForegroundColor Yellow
    }
} else {
    Write-Host "  [NOTE] Python 3 not detected in PATH. (Optional, required only for automated Qt download via aqtinstall)." -ForegroundColor DarkGray
}

# ---------------------------------------------------------------------------
# 4. Qt 6 (MSVC 64-bit kit with Core, Gui, Qml, Quick)
# ---------------------------------------------------------------------------
Write-Host "`n[4/4] Checking Qt 6 MSVC 64-bit installation..." -ForegroundColor Yellow

function Find-ExistingQtKit {
    param([string]$Explicit)

    $candidates = @()
    if ($Explicit) { $candidates += $Explicit }
    if (Test-Path $qtPathFile) {
        $saved = (Get-Content $qtPathFile -ErrorAction SilentlyContinue).Trim()
        if ($saved) { $candidates += $saved }
    }
    if ($env:QT_DIR) { $candidates += $env:QT_DIR }
    if ($env:CMAKE_PREFIX_PATH) { $candidates += $env:CMAKE_PREFIX_PATH }

    # Standard locations under C:\Qt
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

    # User profile location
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
        $trimmed = $cand.Trim()
        if ((Test-Path (Join-Path $trimmed "lib\cmake\Qt6")) -or (Test-Path (Join-Path $trimmed "bin\qmake.exe"))) {
            return (Resolve-Path $trimmed).Path
        }
    }
    return $null
}

if ($SkipQt) {
    Write-Host "  [SKIPPED] Skipping Qt check as requested (-SkipQt)." -ForegroundColor DarkGray
} else {
    $existingQt = Find-ExistingQtKit -Explicit $QtRoot

    if ($existingQt) {
        Write-Host "  [OK] Found compatible Qt 6 kit at: $existingQt" -ForegroundColor Green
        Set-Content -Path $qtPathFile -Value $existingQt -Encoding UTF8
        Write-Host "  Configuration saved to: $qtPathFile" -ForegroundColor DarkGray
    } else {
        Write-Host "  [MISSING] No compatible Qt 6 MSVC 64-bit kit was found." -ForegroundColor Yellow
        Write-Host "            Desktop Companion requires Qt >= 6.5 with MSVC 64-bit (Core, Gui, Qml, Quick)." -ForegroundColor Yellow

        $shouldInstall = $AutoInstallQt
        if (-not $shouldInstall -and [Environment]::UserInteractive -and -not [Console]::IsInputRedirected) {
            $choice = Read-Host "`nWould you like to automatically download and install Qt $QtVersion to '$InstallDir' now? (Y/n)"
            if ($choice -eq "" -or $choice -match "^[yY]") {
                $shouldInstall = $true
            }
        }

        if ($shouldInstall) {
            Write-Host "`nStarting automated Qt installation via aqtinstall..." -ForegroundColor Cyan
            Write-Host "Target directory: $InstallDir" -ForegroundColor Cyan
            Write-Host "Qt Version:       $QtVersion (win64_msvc2022_64)`n" -ForegroundColor Cyan

            # Ensure python and pip
            if (-not (Get-Command python.exe -ErrorAction SilentlyContinue)) {
                throw "Python 3 is required for automated Qt installation. Please install Python or install Qt manually."
            }

            Write-Host "Ensuring 'aqtinstall' package is installed..." -ForegroundColor Cyan
            & python.exe -m pip install --quiet --upgrade aqtinstall

            if (-not (Test-Path $InstallDir)) {
                New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
            }

            Write-Host "Downloading and extracting Qt $QtVersion packages (this may take a few minutes)..." -ForegroundColor Cyan
            & python.exe -m aqt install-qt windows desktop $QtVersion win64_msvc2022_64 -O $InstallDir

            if ($LASTEXITCODE -ne 0) {
                throw "aqtinstall failed with exit code $LASTEXITCODE."
            }

            $installedKit = Find-ExistingQtKit -Explicit (Join-Path $InstallDir "$QtVersion\msvc2022_64")
            if ($installedKit) {
                Write-Host "`n  [OK] Qt $QtVersion successfully installed to: $installedKit" -ForegroundColor Green
                Set-Content -Path $qtPathFile -Value $installedKit -Encoding UTF8
                Write-Host "  Configuration saved to: $qtPathFile" -ForegroundColor DarkGray
            } else {
                throw "Qt installation completed, but kit directory was not found at expected location."
            }
        } else {
            Write-Host "`nTo install Qt manually:" -ForegroundColor Cyan
            Write-Host "  1. Download the official Qt Online Installer from:" -ForegroundColor White
            Write-Host "     https://www.qt.io/download-qt-installer" -ForegroundColor White
            Write-Host "  2. Select Qt 6.5+ -> MSVC 2022 64-bit (including Qt Quick/QML)." -ForegroundColor White
            Write-Host "  3. Once installed, re-run this script with the path to the kit:" -ForegroundColor White
            Write-Host "     .\scripts\install-dependencies.ps1 -QtRoot `"C:\Qt\<version>\msvc2022_64`"" -ForegroundColor White
            $allOk = $false
        }
    }
}

Write-Host "`n==========================================================" -ForegroundColor Cyan
if ($allOk) {
    Write-Host " All dependencies are verified and ready!" -ForegroundColor Green
    Write-Host " You can now start the project by running: .\start.ps1" -ForegroundColor Green
} else {
    Write-Host " Please resolve the missing dependencies above to build Desktop Companion." -ForegroundColor Yellow
}
Write-Host "==========================================================" -ForegroundColor Cyan
