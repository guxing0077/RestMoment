# Build C++ Release and create Inno Setup installer
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
if ([string]::IsNullOrWhiteSpace($Root)) { $Root = (Get-Location).Path }
Set-Location -LiteralPath $Root

$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path -LiteralPath $vswhere)) { throw "Visual Studio vswhere not found" }

$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ([string]::IsNullOrWhiteSpace($vsPath)) { throw "VS Build Tools with C++ not found" }

$cmake = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (-not (Test-Path -LiteralPath $cmake)) { $cmake = "cmake" }

Write-Host "=== RestMoment C++ publish ==="
Write-Host "Configuring (CMake + MSVC)..."
& $cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

Write-Host "Building C++ Release (MSVC)..."
& $cmake --build build --config Release -- /nologo /v:m
if ($LASTEXITCODE -ne 0) { throw "build failed" }

$exe = Join-Path $Root "build\Release\RestMoment.exe"
if (-not (Test-Path -LiteralPath $exe)) { throw "exe not found: $exe" }

$publish = Join-Path $Root "publish"
if (Test-Path -LiteralPath $publish) { Remove-Item -LiteralPath $publish -Recurse -Force }
New-Item -ItemType Directory -Path $publish | Out-Null
Copy-Item -LiteralPath $exe -Destination $publish
Copy-Item -LiteralPath (Join-Path $Root "Assets") -Destination (Join-Path $publish "Assets") -Recurse

$iscc = $null
$localApp = [Environment]::GetFolderPath('LocalApplicationData')
foreach ($p in @(
    (Join-Path $localApp "Programs\Inno Setup 6\ISCC.exe"),
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe"
  )) {
  if ($p -and (Test-Path -LiteralPath $p)) { $iscc = $p; break }
}
if (-not $iscc) { throw "Inno Setup ISCC.exe not found" }

# Pack outside Desktop (AV often locks Desktop\dist / .pack-out during EndUpdateResource)
$packOut = Join-Path $localApp "RestMoment-build\pack-out"
$dist = Join-Path $Root "dist"
Write-Host "Pack output: $packOut"

if (Test-Path -LiteralPath $packOut) {
  Remove-Item -LiteralPath $packOut -Recurse -Force -ErrorAction SilentlyContinue
  Start-Sleep -Milliseconds 500
}
New-Item -ItemType Directory -Path $packOut -Force | Out-Null
if (-not (Test-Path -LiteralPath $dist)) { New-Item -ItemType Directory -Path $dist | Out-Null }

Write-Host "Packing installer (Inno Setup)..."
$iss = Join-Path $Root "installer\setup.iss"
& $iscc $iss ("/O" + $packOut)
if ($LASTEXITCODE -ne 0) { throw "ISCC failed (if AV locks files, exclude: $packOut)" }

$setupTemp = Join-Path $packOut "RestMoment-Setup.exe"
if (-not (Test-Path -LiteralPath $setupTemp)) { throw "setup not generated: $setupTemp" }

$setup = Join-Path $dist "RestMoment-Setup.exe"
Copy-Item -LiteralPath $setupTemp -Destination $setup -Force

$exeSize = (Get-Item -LiteralPath $exe).Length / 1MB
$pubSize = ((Get-ChildItem -LiteralPath $publish -Recurse -File | Measure-Object Length -Sum).Sum) / 1MB
$setupSize = (Get-Item -LiteralPath $setup).Length / 1MB
Write-Host ("RestMoment.exe : {0:N2} MB  (C++ native)" -f $exeSize)
Write-Host ("publish/       : {0:N2} MB" -f $pubSize)
Write-Host ("Setup.exe      : {0:N2} MB" -f $setupSize)
Write-Host "Done: $setup"
