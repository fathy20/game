# Gameplay checks on the real game window: HUD text (read with the Windows OCR engine),
# level-up banner (yellow text pixels), Left/Right rotation (ship pixels), bomb count and level.
# Keys are sent as hardware scan codes, so the keyboard layout does not matter.
# Needs the built game (x64\Debug\ChessForRealThisTime.exe) and an interactive desktop session.
# Do not touch the keyboard or mouse while it runs (about 30 s).
# Usage:  powershell -ExecutionPolicy Bypass -File tests\ui_gameplay.ps1   (Windows PowerShell 5.1)

param(
    # Which exe to test (default: the Debug build). Use the Release exe to test the package.
    [string]$ExePath = '',
    # Folder the game is started in. Any folder works; the default is a folder that is not the exe folder.
    [string]$WorkingDir = $env:TEMP
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Runtime.WindowsRuntime
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win32 {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr hWnd, ref POINT p);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
}
'@

# Windows OCR (WinRT). Loaded once; used to read the HUD text from screenshots.
[void][Windows.Media.Ocr.OcrEngine, Windows.Foundation, ContentType = WindowsRuntime]
[void][Windows.Graphics.Imaging.BitmapDecoder, Windows.Foundation, ContentType = WindowsRuntime]
[void][Windows.Graphics.Imaging.SoftwareBitmap, Windows.Foundation, ContentType = WindowsRuntime]
[void][Windows.Storage.StorageFile, Windows.Foundation, ContentType = WindowsRuntime]
[void][Windows.Storage.FileAccessMode, Windows.Foundation, ContentType = WindowsRuntime]
$asTask = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]

function Wait-WinRT($op, [Type]$resultType) {
    $task = $asTask.MakeGenericMethod($resultType).Invoke($null, @($op))
    [void]$task.Wait(-1)
    return $task.Result
}

$ocrEngine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages()
$ocrAvailable = $null -ne $ocrEngine

function Read-Text([System.Drawing.Bitmap]$bmp) {
    if (-not $ocrAvailable) { return $null }
    $tmp = Join-Path $env:TEMP ("ocr-" + [guid]::NewGuid().ToString('N') + '.png')
    $bmp.Save($tmp, [System.Drawing.Imaging.ImageFormat]::Png)
    try {
        $file = Wait-WinRT ([Windows.Storage.StorageFile]::GetFileFromPathAsync($tmp)) ([Windows.Storage.StorageFile])
        $stream = Wait-WinRT ($file.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
        $decoder = Wait-WinRT ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream)) ([Windows.Graphics.Imaging.BitmapDecoder])
        $soft = Wait-WinRT ($decoder.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
        $result = Wait-WinRT ($ocrEngine.RecognizeAsync($soft)) ([Windows.Media.Ocr.OcrResult])
        return $result.Text
    } finally {
        Remove-Item $tmp -ErrorAction SilentlyContinue
    }
}

$project = Split-Path -Parent $PSScriptRoot
$solution = Split-Path -Parent $project
$exe = if ($ExePath) { $ExePath } else { Join-Path $solution 'x64\Debug\ChessForRealThisTime.exe' }
if (-not (Test-Path $exe)) { throw "Game not built: $exe" }

$scan = @{ 'ENTER' = 0x1C; 'ESC' = 0x01; 'M' = 0x32; 'DOWN' = 0x50; 'LEFT' = 0x4B; 'RIGHT' = 0x4D; 'SPACE' = 0x39; 'TWO' = 0x03 }
$extended = @{ 'DOWN' = $true; 'LEFT' = $true; 'RIGHT' = $true }

$script:hwnd = [IntPtr]::Zero
$script:origin = New-Object Win32+POINT

function Focus-Game {
    [void][Win32]::SetForegroundWindow($script:hwnd)
    Start-Sleep -Milliseconds 120
}

# Holds a key for $holdMs (0 = tap).
function Press($name, $holdMs = 60) {
    Focus-Game
    $flags = [uint32]($(if ($extended[$name]) { 1 } else { 0 }) -bor 8)
    [Win32]::keybd_event(0, [byte]$scan[$name], $flags, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds $holdMs
    [Win32]::keybd_event(0, [byte]$scan[$name], $flags -bor 2, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 80
}

# Captures a rectangle of the game client area (game coordinates: 0..1200 x 0..800).
function Grab($x, $y, $w, $h, $scale = 1) {
    $p = $script:origin
    $bmp = New-Object System.Drawing.Bitmap ($w * $scale), ($h * $scale)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.CopyFromScreen($p.X + $x, $p.Y + $y, 0, 0, (New-Object System.Drawing.Size ($w), ($h)))
    $scaled = New-Object System.Drawing.Bitmap ($w * $scale), ($h * $scale)
    $g2 = [System.Drawing.Graphics]::FromImage($scaled)
    $g2.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g2.DrawImage($bmp, 0, 0, $w * $scale, $h * $scale)
    $g.Dispose(); $g2.Dispose(); $bmp.Dispose()
    return $scaled
}

# Pixels of the banner colour (pure yellow, 255,255,0). The threshold is strict because
# orange explosion sprites also pass a loose "yellow" test.
function Count-Yellow($bmp) {
    $n = 0
    for ($y = 0; $y -lt $bmp.Height; $y += 2) {
        for ($x = 0; $x -lt $bmp.Width; $x += 2) {
            $c = $bmp.GetPixel($x, $y)
            if ($c.R -gt 240 -and $c.G -gt 240 -and $c.B -lt 40) { $n++ }
        }
    }
    return $n
}

# Counts pixels that differ between two same-size bitmaps (sampled every 2 px).
function Count-Diff($a, $b) {
    $n = 0
    for ($y = 0; $y -lt $a.Height; $y += 2) {
        for ($x = 0; $x -lt $a.Width; $x += 2) {
            if ($a.GetPixel($x, $y).ToArgb() -ne $b.GetPixel($x, $y).ToArgb()) { $n++ }
        }
    }
    return $n
}

$results = [ordered]@{}
$notes = [ordered]@{}

$proc = Start-Process -FilePath $exe -WorkingDirectory $WorkingDir -PassThru
for ($i = 0; $i -lt 100 -and $script:hwnd -eq [IntPtr]::Zero; $i++) {
    Start-Sleep -Milliseconds 100
    $proc.Refresh()
    $script:hwnd = $proc.MainWindowHandle
}
if ($script:hwnd -eq [IntPtr]::Zero) { Stop-Process -Id $proc.Id -Force; throw 'Game window did not appear.' }
[void][Win32]::ClientToScreen($script:hwnd, [ref]$script:origin)
Start-Sleep -Milliseconds 1200
Focus-Game

try {
    # 1. Menu -> game. The level-up banner is shown when a game starts.
    Press 'ENTER' 0
    Start-Sleep -Milliseconds 250
    $banner = Grab 0 200 1200 160
    $yellowStart = Count-Yellow $banner
    $results['Banner: shown when a game starts'] = ($yellowStart -gt 200)
    $notes['Banner yellow pixels at start'] = $yellowStart

    # 2. HUD at start (OCR).
    $hudText = Read-Text (Grab 0 0 300 110 3)
    $notes['HUD OCR at start'] = ($hudText -replace "\s+", ' ')
    if ($null -eq $hudText) {
        $results['HUD: score/level/bombs text (OCR)'] = $null
    } else {
        # OCR sometimes reads ':' as '.', so the separator is any short run of punctuation.
        $results['HUD: score/level/bombs text (OCR)'] = (($hudText -match 'Score\W{0,2}\s*0\b') -and ($hudText -match 'Level\W{0,2}\s*1\b') -and ($hudText -match 'Bombs\W{0,2}\s*1\b'))
    }

    # 3. Banner goes away after about 2 s.
    Start-Sleep -Milliseconds 2600
    $yellowLater = Count-Yellow (Grab 0 200 1200 160)
    $results['Banner: hidden after about 2 s'] = ($yellowLater -lt 20)
    $notes['Banner yellow pixels after 2.6 s'] = $yellowLater

    # 4. Rotation: ship region changes when Left or Right is held. A control run without keys is
    #    taken over the same time, because asteroids also move through the area.
    $shipRegion = { Grab 520 320 160 160 }
    $before = & $shipRegion
    Press 'LEFT' 900
    $afterLeft = & $shipRegion
    $diffLeft = Count-Diff $before $afterLeft
    $before2 = & $shipRegion
    Start-Sleep -Milliseconds 900
    $afterWait = & $shipRegion
    $diffControl = Count-Diff $before2 $afterWait
    $before3 = & $shipRegion
    Press 'RIGHT' 900
    $afterRight = & $shipRegion
    $diffRight = Count-Diff $before3 $afterRight
    $notes['Rotation: changed pixels (Left, Right, idle control)'] = "$diffLeft, $diffRight, $diffControl"
    $results['Rotation: Left and Right turn the ship (indirect, pixels)'] = (($diffLeft -gt 100) -and ($diffRight -gt 100))

    # 5. Bomb: key 2 selects the bomb, Space detonates it. The field clears, so level 2 starts
    #    and the bomb count goes 1 -> 0 -> 1.
    Press 'TWO' 0
    Press 'SPACE' 0
    Start-Sleep -Milliseconds 700   # the banner lasts about 2 s from the level start
    $yellowLevel2 = Count-Yellow (Grab 0 200 1200 160)
    $results['Level: clearing the field starts level 2 (banner)'] = ($yellowLevel2 -gt 200)
    Start-Sleep -Milliseconds 600
    $hud2 = Read-Text (Grab 0 0 300 110 3)
    $notes['HUD OCR after bomb'] = ($hud2 -replace "\s+", ' ')
    if ($null -eq $hud2) {
        $results['HUD: level 2, bombs 1 after clearing (OCR)'] = $null
        $results['HUD: score is above 0 after bomb (OCR)'] = $null
    } else {
        $results['HUD: level 2, bombs 1 after clearing (OCR)'] = (($hud2 -match 'Level\W{0,2}\s*2\b') -and ($hud2 -match 'Bombs\W{0,2}\s*1\b'))
        # OCR sometimes reads the 'S' of 'Score' as '*', so only the tail 'ore' is required.
        $results['HUD: score is above 0 after bomb (OCR)'] = ($hud2 -match '(Score|ore|core)\W{0,2}\s*[1-9]')
    }

    # 6. Leave the game: Esc (pause), M (menu), Down, Enter (Exit).
    Press 'ESC' 0
    Start-Sleep -Milliseconds 300
    Press 'M' 0
    Start-Sleep -Milliseconds 300
    for ($d = 0; $d -lt 5; $d++) { Press 'DOWN' 0 }   # Exit is the 6th menu item
    Press 'ENTER' 0
    Start-Sleep -Milliseconds 1200
    $proc.Refresh()
    $results['Exit: game closes from the menu'] = $proc.HasExited
} finally {
    if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
}

Write-Host ("OCR available: " + $ocrAvailable)
foreach ($k in $notes.Keys) { Write-Host ("  note: " + $k + " = " + $notes[$k]) }
foreach ($k in $results.Keys) {
    $v = $results[$k]
    $state = if ($null -eq $v) { 'NOT TESTED' } elseif ($v) { 'PASS' } else { 'FAIL' }
    "$state`t$k"
}
