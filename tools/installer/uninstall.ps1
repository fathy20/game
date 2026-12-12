# Removes ASTEROIDS installed by install.ps1: program folder, shortcuts and the Apps entry.
$ErrorActionPreference = 'Continue'
$target = Join-Path $env:LOCALAPPDATA 'Programs\Asteroids'
$desktop = [Environment]::GetFolderPath('Desktop')
$startMenu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\ASTEROIDS'

Remove-Item (Join-Path $desktop 'Asteroids.lnk') -Force -ErrorAction SilentlyContinue
Remove-Item $startMenu -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\ASTEROIDS' -Recurse -Force -ErrorAction SilentlyContinue

# The uninstaller runs from inside the folder it deletes, so remove the folder after this script exits.
$cleanup = "Start-Sleep -Seconds 2; Remove-Item -LiteralPath '$target' -Recurse -Force"
Start-Process powershell -ArgumentList @('-NoProfile', '-WindowStyle', 'Hidden', '-Command', $cleanup)
Write-Host 'ASTEROIDS has been removed.'
