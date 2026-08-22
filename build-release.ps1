# ============================================================
# KBQuick - Release Build Script (tracked template)
# NOTE: This file is committed to the repo as a TEMPLATE with
# EMPTY environment paths. Fill in your local paths before
# running, and do NOT commit your personal paths back to the repo.
# ============================================================

# --- Developer environment configuration (FILL IN YOUR PATHS) ---
$vcvars = ""       # TODO: e.g. D:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat
$cmake = ""        # TODO: e.g. C:\Program Files\CMake\bin\cmake.exe
$windeployqt = ""  # TODO: e.g. C:\Qt\6.8.3\msvc2022_64\bin\windeployqt6.exe
$qtPrefix = ""     # TODO: Qt install prefix, e.g. C:/Qt/6.8.3/msvc2022_64

# --- Project paths (auto detected) ---
$srcDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = "$srcDir\build-release"

# --- Validate developer environment ---
foreach ($envVar in @($vcvars, $cmake, $windeployqt, $qtPrefix)) {
    if ([string]::IsNullOrWhiteSpace($envVar)) {
        Write-Error "Environment paths are not configured. Please fill in vcvars/cmake/windeployqt/qtPrefix at the top of this script."
        exit 1
    }
}

Write-Host "=== Clean Build Directory ===" -ForegroundColor Cyan
if (Test-Path $buildDir) { Remove-Item -Recurse -Force $buildDir }
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

# vcvarsall.bat must run in cmd.exe for env vars to persist
Write-Host "=== Initialize MSVC Environment ===" -ForegroundColor Cyan
$vcInitCmd = "`"$vcvars`" x64 && `"$cmake`" -S `"$srcDir`" -B `"$buildDir`" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -G `"Visual Studio 17 2022`" -DCMAKE_PREFIX_PATH=`"$qtPrefix`""

cmd /c $vcInitCmd
if ($LASTEXITCODE -ne 0) { Write-Error "CMake configure failed"; exit 1 }

Write-Host "=== CMake Build (Release) ===" -ForegroundColor Cyan
$vcBuildCmd = "`"$vcvars`" x64 && `"$cmake`" --build `"$buildDir`" --config Release"
cmd /c $vcBuildCmd
if ($LASTEXITCODE -ne 0) { Write-Error "CMake build failed"; exit 1 }

Write-Host "=== Deploy Qt Runtime ===" -ForegroundColor Cyan
& $windeployqt --release "$buildDir\Release\KBQuick.exe"
if ($LASTEXITCODE -ne 0) { Write-Warning "windeployqt reported warnings (may be non-fatal)" }

Write-Host "Build succeeded!" -ForegroundColor Green
Write-Host "Output: $buildDir\Release\KBQuick.exe"
