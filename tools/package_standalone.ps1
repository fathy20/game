# Builds the standalone distribution:
#   release\standalone\Asteroids.exe          single executable (SFML static, assets embedded, icon, version info)
#   release\standalone\Asteroids-Setup.exe    installer (Desktop and Start Menu shortcuts, uninstaller)
#   release\Asteroids-Portable.zip            portable folder with the exe, runtime DLLs and documents
# Each file gets a SHA-256 checksum file.
# Usage: powershell -ExecutionPolicy Bypass -File tools\package_standalone.ps1
$ErrorActionPreference = 'Stop'
$solution = Split-Path -Parent $PSScriptRoot
$msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe'
$redist = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Redist\MSVC\14.44.35112\x64\Microsoft.VC143.CRT'
$standalone = Join-Path $solution 'release\standalone'

& $msbuild (Join-Path $solution 'ChessForRealThisTime.sln') /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Release build failed ($LASTEXITCODE)." }

Remove-Item $standalone -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $standalone | Out-Null
Copy-Item (Join-Path $solution 'x64\Release\Asteroids.exe') $standalone
foreach ($d in 'MSVCP140.dll', 'VCRUNTIME140.dll', 'VCRUNTIME140_1.dll') { Copy-Item (Join-Path $redist $d) $standalone }

# Portable ZIP: exe, runtime DLLs, README, licenses and the Word report.
$portable = Join-Path $env:TEMP 'Asteroids-Portable'
Remove-Item $portable -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $portable | Out-Null
Copy-Item (Join-Path $standalone '*') $portable -Exclude 'Asteroids-Setup.exe'
Copy-Item (Join-Path $solution 'README.md') $portable
Copy-Item (Join-Path $solution 'docs\LICENSES') (Join-Path $portable 'LICENSES') -Recurse
Copy-Item (Join-Path $solution 'docs\Asteroids_Software_Design_Patterns_Report.docx') $portable
$zip = Join-Path $solution 'release\Asteroids-Portable.zip'
Remove-Item $zip -Force -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $portable '*') -DestinationPath $zip
Remove-Item $portable -Recurse -Force

# Installer.
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'installer\build_setup.ps1')
if ($LASTEXITCODE -ne 0) { throw 'Installer build failed.' }

# Checksums.
foreach ($f in @((Join-Path $standalone 'Asteroids.exe'), (Join-Path $standalone 'Asteroids-Setup.exe'), $zip)) {
    $hash = (Get-FileHash $f -Algorithm SHA256).Hash.ToLower()
    "$hash  $(Split-Path $f -Leaf)" | Set-Content -Path "$f.sha256" -Encoding ASCII
    Write-Host "$(Split-Path $f -Leaf)  SHA-256 $hash"
}
