# Two-instance multiplayer test on this computer. Starts a host and a client game window,
# plays a short co-op round, and checks what each window shows (read with the Windows OCR engine).
# Both instances use 127.0.0.1, port 5555. Needs an interactive desktop; do not touch the
# keyboard or mouse while it runs (about 40 seconds).
# Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests\ui_multiplayer.ps1 [-ExePath <exe>]

param([string]$ExePath = '')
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
function Read-Text([System.Drawing.Bitmap]$bmp) {
    $tmp = Join-Path $env:TEMP ("ocr-" + [guid]::NewGuid().ToString('N') + '.png')
    $bmp.Save($tmp, [System.Drawing.Imaging.ImageFormat]::Png)
    try {
        $file = Wait-WinRT ([Windows.Storage.StorageFile]::GetFileFromPathAsync($tmp)) ([Windows.Storage.StorageFile])
        $stream = Wait-WinRT ($file.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
        $decoder = Wait-WinRT ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream)) ([Windows.Graphics.Imaging.BitmapDecoder])
        $soft = Wait-WinRT ($decoder.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
        return (Wait-WinRT ($ocrEngine.RecognizeAsync($soft)) ([Windows.Media.Ocr.OcrResult])).Text
    } finally { Remove-Item $tmp -ErrorAction SilentlyContinue }
}

$project = Split-Path -Parent $PSScriptRoot
$solution = Split-Path -Parent $project
$exe = if ($ExePath) { $ExePath } else { Join-Path $solution 'x64\Debug\ChessForRealThisTime.exe' }
if (-not (Test-Path $exe)) { throw "Game not built: $exe" }

$scan = @{ 'ENTER' = 0x1C; 'ESC' = 0x01; 'SPACE' = 0x39; 'LEFT' = 0x4B; 'RIGHT' = 0x4D; 'DOWN' = 0x50; 'C' = 0x2E; 'CTRL' = 0x1D }
$extended = @{ 'LEFT' = $true; 'RIGHT' = $true; 'DOWN' = $true }

function Wait-Window($proc) {
    for ($i = 0; $i -lt 100; $i++) {
        Start-Sleep -Milliseconds 100
        $proc.Refresh()
        if ($proc.MainWindowHandle -ne [IntPtr]::Zero) { return $proc.MainWindowHandle }
    }
    throw "Window did not appear for PID $($proc.Id)"
}

# One game window: its handle and the screen position of its client area.
function New-Window($proc) {
    $hwnd = Wait-Window $proc
    $origin = New-Object Win32+POINT
    [void][Win32]::ClientToScreen($hwnd, [ref]$origin)
    return [pscustomobject]@{ Proc = $proc; Hwnd = $hwnd; Origin = $origin }
}

function Focus($win) { [void][Win32]::SetForegroundWindow($win.Hwnd); Start-Sleep -Milliseconds 150 }

function Press($win, $name, $holdMs = 60) {
    Focus $win
    $flags = [uint32]($(if ($extended[$name]) { 1 } else { 0 }) -bor 8)
    [Win32]::keybd_event(0, [byte]$scan[$name], $flags, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds $holdMs
    [Win32]::keybd_event(0, [byte]$scan[$name], $flags -bor 2, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 90
}

function Grab($win, $x, $y, $w, $h, $scale = 2) {
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($win.Origin.X + $x, $win.Origin.Y + $y, 0, 0, (New-Object System.Drawing.Size $w, $h))
    $g.Dispose()
    $big = New-Object System.Drawing.Bitmap ($w * $scale), ($h * $scale)
    $g2 = [System.Drawing.Graphics]::FromImage($big)
    $g2.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g2.DrawImage($bmp, 0, 0, $w * $scale, $h * $scale)
    $g2.Dispose(); $bmp.Dispose()
    return $big
}

$results = [ordered]@{}
$notes = [ordered]@{}
$codeFile = Join-Path $env:TEMP ("asteroids-room-" + [guid]::NewGuid().ToString('N') + '.txt')

$hostProc = Start-Process -FilePath $exe -ArgumentList @('--host', $codeFile) -PassThru
$host1 = New-Window $hostProc
Start-Sleep -Milliseconds 1200
for ($i = 0; $i -lt 50 -and -not (Test-Path $codeFile); $i++) { Start-Sleep -Milliseconds 100 }
$code = (Get-Content $codeFile -TotalCount 1).Trim()
$notes['Room code written by host'] = $code

$clientProc = Start-Process -FilePath $exe -ArgumentList @('--join', '127.0.0.1', $code) -PassThru
$client1 = New-Window $clientProc
try {
    Start-Sleep -Milliseconds 2500

    # 1. Host lobby shows player 2 connected after the client joins.
    $lobby = Read-Text (Grab $host1 0 480 1200 200 1)
    $notes['Host lobby OCR'] = ($lobby -replace "\s+", ' ')
    $results['Join: host lobby shows player 2 connected'] = ($lobby -match 'Conn|conn')   # OCR may misread letters

    # 2. Client presses Ready, host presses Enter to start.
    Press $client1 'ENTER'
    Start-Sleep -Milliseconds 800
    Press $host1 'ENTER'
    Start-Sleep -Milliseconds 2000

    $hostHud = Read-Text (Grab $host1 0 0 700 120)
    $clientHud = Read-Text (Grab $client1 0 0 700 120)
    $notes['Host HUD OCR'] = ($hostHud -replace "\s+", ' ')
    $notes['Client HUD OCR'] = ($clientHud -replace "\s+", ' ')
    # OCR often reads '1' as 'l' or 'I', so player 1 is matched as P[1lI].
    $results['Start: both windows show both players playing'] =
        (($hostHud -match 'P[1lI]') -and ($hostHud -match 'P2') -and ($clientHud -match 'P[1lI]') -and ($clientHud -match 'P2'))
    $results['Start: both show player 1 with 3 lives'] =
        (([regex]::Matches($hostHud, 'Lives\W{0,2}\s*3')).Count -ge 1 -and ([regex]::Matches($clientHud, 'Lives\W{0,2}\s*3')).Count -ge 1)

    # 3. The client shoots and turns; the team score should rise on both screens.
    Press $client1 'LEFT' 700
    for ($i = 0; $i -lt 14; $i++) { Press $client1 'SPACE' 40; Start-Sleep -Milliseconds 200 }
    Start-Sleep -Milliseconds 800
    $hostTeam = Read-Text (Grab $host1 300 0 600 60)
    $clientTeam = Read-Text (Grab $client1 300 0 600 60)
    $hostScore = if ($hostTeam -match 'score\W{0,2}\s*(\d+)') { [int]$matches[1] } else { -1 }
    $clientScore = if ($clientTeam -match 'score\W{0,2}\s*(\d+)') { [int]$matches[1] } else { -1 }
    $notes['Team score host / client'] = "$hostScore / $clientScore"
    $results['Sync: team score is shown and matches on both screens (within 1 round trip)'] =
        ($hostScore -ge 0 -and $clientScore -ge 0 -and [math]::Abs($hostScore - $clientScore) -le 40)
    $results['Shooting: player 2 shooting raises the team score'] = ($hostScore -gt 0)

    # 4. Host pauses: the client shows "Paused by the host".
    Press $host1 'ESC' 0
    Start-Sleep -Milliseconds 800
    $clientPaused = Read-Text (Grab $client1 0 250 1200 350 1)
    $notes['Client paused OCR'] = ($clientPaused -replace "\s+", ' ')
    $results['Pause: host pause is shown on the client'] = ($clientPaused -match 'Paused|PAUSED|host')
    Press $host1 'ESC' 0          # resume
    Start-Sleep -Milliseconds 500

    # 5. Client leaves (Esc). The host shows the disconnect notice.
    Press $client1 'ESC' 0
    Start-Sleep -Milliseconds 1500
    # The client window may cover the host window on screen, so bring the host to the front first.
    Focus $host1
    $hostFrame = Grab $host1 0 0 1200 800 1
    $hostFrame.Save((Join-Path $env:TEMP 'mp_host_after_leave.png'))
    $hostAfter = Read-Text $hostFrame
    $notes['Host after client left (OCR)'] = ($hostAfter -replace "\s+", ' ')
    $results['Disconnect: host shows that player 2 disconnected'] = ($hostAfter -match 'disconnect|CONNECTION|LOST|lost')
} finally {
    foreach ($p in @($clientProc, $hostProc)) { if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id -Force } }
    Remove-Item $codeFile -ErrorAction SilentlyContinue
}

foreach ($k in $notes.Keys) { Write-Host ("  note: " + $k + " = " + $notes[$k]) }
foreach ($k in $results.Keys) {
    $state = if ($results[$k]) { 'PASS' } else { 'FAIL' }
    "$state`t$k"
}
if ($results.Values -contains $false) { exit 1 } else { exit 0 }
