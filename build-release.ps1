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
# Release builds disable spdlog logging (zero overhead, no spdlog/fmt linked); use build-debug.ps1 for logs
$vcInitCmd = "`"$vcvars`" x64 && `"$cmake`" -S `"$srcDir`" -B `"$buildDir`" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -G `"Visual Studio 17 2022`" -DCMAKE_PREFIX_PATH=`"$qtPrefix`" -DKBQUICK_ENABLE_LOGGING=OFF"

cmd /c $vcInitCmd
if ($LASTEXITCODE -ne 0) { Write-Error "CMake configure failed"; exit 1 }

Write-Host "=== CMake Build (Release) ===" -ForegroundColor Cyan
$vcBuildCmd = "`"$vcvars`" x64 && `"$cmake`" --build `"$buildDir`" --config Release"
cmd /c $vcBuildCmd
if ($LASTEXITCODE -ne 0) { Write-Error "CMake build failed"; exit 1 }

Write-Host "=== Minimal Deploy Qt Runtime ===" -ForegroundColor Cyan
$deployDir = "$buildDir\Release"
& $windeployqt --release --no-compiler-runtime --no-system-d3d-compiler --no-opengl-sw "$deployDir\KBQuick.exe"
if ($LASTEXITCODE -ne 0) { Write-Warning "windeployqt reported warnings (may be non-fatal)" }

Write-Host "=== Trim to minimal packaging ===" -ForegroundColor Cyan
# 移除 GPU 回退 / 着色器编译等非必需的大型 DLL
@("dxcompiler.dll","dxil.dll","D3Dcompiler_47.dll","opengl32sw.dll") | ForEach-Object {
    $p = Join-Path $deployDir $_
    if (Test-Path $p) { Remove-Item -Force $p; Write-Host "removed: $_" }
}
# 仅保留中英文 Qt 翻译，删除其余语言文件
Get-ChildItem "$deployDir\translations" -Filter "qt_*.qm" -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -notin @("qt_zh_CN.qm","qt_en.qm") } |
    Remove-Item -Force

Write-Host "Build succeeded!" -ForegroundColor Green
Write-Host "Output: $deployDir\KBQuick.exe"
