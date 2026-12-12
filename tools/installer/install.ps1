# Installs ASTEROIDS for the current user (no administrator rights needed).
# Copies Asteroids.exe to %LOCALAPPDATA%\Programs\Asteroids, creates Desktop and Start Menu
# shortcuts, and registers an uninstaller in Windows Settings (Apps).
$ErrorActionPreference = 'Stop'
$source = $PSScriptRoot
$target = Join-Path $env:LOCALAPPDATA 'Programs\Asteroids'
New-Item -ItemType Directory -Force $target | Out-Null

Copy-Item (Join-Path $source 'Asteroids.exe') $target -Force
Copy-Item (Join-Path $source '*.dll') $target -Force   # Visual C++ runtime DLLs
Copy-Item (Join-Path $source 'uninstall.ps1') $target -Force
Copy-Item (Join-Path $source 'README.md') $target -Force -ErrorAction SilentlyContinue

$shell = New-Object -ComObject WScript.Shell
function New-Shortcut($path) {
    $link = $shell.CreateShortcut($path)
    $link.TargetPath = Join-Path $target 'Asteroids.exe'
    $link.WorkingDirectory = $target
    $link.IconLocation = Join-Path $target 'Asteroids.exe'
    $link.Description = 'ASTEROIDS - space arcade game'
    $link.Save()
}
$desktop = [Environment]::GetFolderPath('Desktop')
$startMenu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs'
New-Shortcut (Join-Path $desktop 'Asteroids.lnk')
New-Item -ItemType Directory -Force (Join-Path $startMenu 'ASTEROIDS') | Out-Null
New-Shortcut (Join-Path $startMenu 'ASTEROIDS\Asteroids.lnk')

$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\ASTEROIDS'
New-Item -Path $key -Force | Out-Null
Set-ItemProperty $key -Name DisplayName -Value 'ASTEROIDS'
Set-ItemProperty $key -Name DisplayVersion -Value '1.0.0'
Set-ItemProperty $key -Name Publisher -Value 'Software Design Patterns course team'
Set-ItemProperty $key -Name InstallLocation -Value $target
Set-ItemProperty $key -Name DisplayIcon -Value (Join-Path $target 'Asteroids.exe')
Set-ItemProperty $key -Name UninstallString -Value ("powershell -NoProfile -ExecutionPolicy Bypass -File `"" + (Join-Path $target 'uninstall.ps1') + "`"")
Set-ItemProperty $key -Name NoModify -Value 1 -Type DWord
Set-ItemProperty $key -Name NoRepair -Value 1 -Type DWord

Write-Host "ASTEROIDS installed to $target"
Write-Host "Shortcuts: Desktop and Start Menu > ASTEROIDS."
