# Builds the speech recogniser (whisper.cpp, MIT licence) into build\whisper.
# Needs an active MSVC environment; package.ps1 provides one. It is fixed to one
# commit, so everyone builds the same source.
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$version = "v1.9.6"
$commit = "96ec4d9823e9d0211944172da35f9f29134af990"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$source = Join-Path $repoRoot "build\whisper-src"
$output = Join-Path $repoRoot "build\whisper"

if (-not (Test-Path (Join-Path $source "CMakeLists.txt"))) {
    git -c advice.detachedHead=false clone --quiet --depth 1 --branch $version https://github.com/ggml-org/whisper.cpp.git $source
    if ($LASTEXITCODE -ne 0) { throw "whisper.cpp could not be downloaded." }
}
$actual = (git -C $source rev-parse HEAD).Trim()
if ($actual -ne $commit) { throw "whisper.cpp $version is $actual, expected $commit." }

# One self-contained program for every processor with AVX2 (2013 and later).
cmake -S $source -B "$source\build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF `
    -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `
    -DGGML_NATIVE=OFF -DGGML_OPENMP=OFF -DGGML_CCACHE=OFF -DWHISPER_BUILD_TESTS=OFF -DWHISPER_BUILD_SERVER=OFF -Wno-dev | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Configuring whisper.cpp failed." }
# The compiler reads extra options from CL. This one keeps the folder names of
# this computer out of the program's error messages.
$previous = $env:CL
$env:CL = "/d1trimfile:`"$($source.Replace("\", "/"))/`" $previous"
try { cmake --build "$source\build" --target whisper-cli | Out-Null } finally { $env:CL = $previous }
if ($LASTEXITCODE -ne 0) { throw "Building whisper.cpp failed." }

New-Item -ItemType Directory -Force $output | Out-Null
Copy-Item (Join-Path $source "build\bin\whisper-cli.exe") $output -Force
Copy-Item (Join-Path $source "LICENSE") (Join-Path $output "LICENSE.txt") -Force
Write-Host "Speech recogniser: $output" -ForegroundColor Green
