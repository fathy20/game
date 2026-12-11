# Downloads the SFML 3.0.2 runtime DLLs (the same version the project links against)
# into <solution>\sfml-bin, which the Visual Studio post-build step copies next to the exe.
# Run once per clone:  powershell -ExecutionPolicy Bypass -File tools\get_sfml.ps1

$ErrorActionPreference = 'Stop'
$solution = Split-Path -Parent $PSScriptRoot
$target = Join-Path $solution 'sfml-bin'
$url = 'https://github.com/SFML/SFML/releases/download/3.0.2/SFML-3.0.2-Windows.VS2022.x64.zip'

if ((Test-Path $target) -and (Get-ChildItem $target -Filter *.dll -ErrorAction SilentlyContinue)) {
    Write-Host "sfml-bin already contains DLLs: $target"
    exit 0
}

$work = Join-Path ([IO.Path]::GetTempPath()) ("sfml-get-" + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
$zip = Join-Path $work 'sfml.zip'

Write-Host "Downloading $url"
Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing
Expand-Archive -Path $zip -DestinationPath (Join-Path $work 'x') -Force

$bin = Get-ChildItem (Join-Path $work 'x') -Recurse -Directory -Filter bin | Select-Object -First 1
if (-not $bin) { throw 'No bin folder found in the SFML archive.' }

New-Item -ItemType Directory -Force $target | Out-Null
Copy-Item (Join-Path $bin.FullName '*.dll') $target -Force
Remove-Item $work -Recurse -Force

Get-ChildItem $target -Filter *.dll | ForEach-Object { Write-Host "  $($_.Name)" }
Write-Host "Done: $target"
