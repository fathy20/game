# Asteroids — Test Report

Team: Fathy Ahmed (192200211), Abdullah Reda (192200212), Ahmed Ragab (192200247), Mohamed Mohsen (192200233)

Each result is **PASS**, **FAIL** or **NOT TESTED**. A feature is PASS only when a test ran and passed. Results are from the runs listed in §1; nothing is marked PASS on assumption.

## 1. Runs and results

| Suite | Script | Build / where | Result |
|---|---|---|---|
| Logic tests (78 cases) | `tests\run_tests.ps1` | Debug x64, branch `multiplayer-mvp` | **78 PASS, 0 FAIL, 0 NOT TESTED** |
| UI smoke (7 checks) | `tests\ui_smoke.ps1` | Debug x64 | **7 PASS, 0 FAIL** |
| UI smoke (7 checks) | `tests\ui_smoke.ps1 -ExePath <release exe> -WorkingDir C:\` | Release x64 package | **7 PASS, 0 FAIL** |
| Gameplay UI (8 checks) | `tests\ui_gameplay.ps1` | Debug x64 | **8 PASS, 0 FAIL** |
| Two-instance multiplayer (7 checks) | `tests\ui_multiplayer.ps1` | Debug x64, two windows, 127.0.0.1 | **7 PASS, 0 FAIL** |
| Two-instance multiplayer (7 checks) | `tests\ui_multiplayer.ps1 -ExePath <release exe>` | Release x64 package | **Blocked**: the Windows Firewall prompt for the new exe path blocks the host. A firewall rule for the package exe is needed (see §4). Not counted as PASS. |
| Screenshots | `tests\capture_screenshots.ps1` | Release x64 package | Five screenshots saved (menu, HUD, pause, how to play, about) |

Earlier runs that failed were investigated and are recorded in §5.

## 2. Logic tests (`tests/GameTests.cpp`)

| Group | Cases | Result |
|---|---|---|
| Resources: images, sounds, font exist and load | 2 | PASS |
| Pattern Singleton: one `SoundManager`, not copyable | 1 | PASS |
| Pattern Observer: subject notify and unregister; ScoreBoard counts kills only | 2 | PASS |
| Pattern Factory: entities configured (players start left and right of centre) | 1 | PASS |
| Pattern Strategy: weapons fire through `World` | 1 | PASS |
| Physics: bullet, asteroid wrap, thrust, drag and speed cap, reverse thrust, collision boundary | 5 | PASS |
| World: new game setup, bullet kill scores and splits, ship collision | 3 | PASS |
| Bomb: inventory and detonation, stock capped | 2 | PASS |
| Level: clear grants bomb and next level, asteroid count capped at 20 | 2 | PASS |
| Sound: events map to effects; real playback starts and ends | 2 | PASS |
| Game menus, pause, input, weapon keys, bomb key, shooting sound | 9 | PASS |
| HUD: score, bombs, level, weapon text; banner expires; lives and active power-up | 3 | PASS |
| Power-ups: falling, 12 s expiry, 3 s flashing, duration, re-pick refresh, weapon modes, Double Shot, Triple Shot, Extra Life cap, Extra Bomb cap, Double Score, Laser, Speed Boost, Slow Motion, pause freezes timers, drop chance, unlock levels | 17 | PASS |
| Lives, shield, game over, restart | 4 | PASS |
| Mystery Box: spawns every five levels; reveals a random power-up | 2 | PASS |
| Multiplayer rules: independent movement, friendly fire disabled, kill scores the shooter, power-up owner, separate lives and spectators, game over when both out, shared levels, one box per milestone, snapshot round trip, command round trip, oversized packet rejected, room codes, menu, join form | 14 | PASS |
| Networking on real sockets (127.0.0.1): connect and exchange, wrong code refused, full room refused, bad address fails fast, leave seen by host, latency measured | 6 | PASS |
| Stress: random play with invariants checked every frame; 200 start/pause/restart cycles | 2 | PASS |

Stress run details (last run): 60 games of 3000 frames; 21,822 shots, 396 bombs, 392 level changes, 5,567 ship hits; 200 restart cycles. No invariant failed. The debug CRT leak check at exit reported no leaked blocks. A deliberate-leak probe was reported correctly, so the check is effective.

## 3. UI tests

### 3.1 Smoke (`ui_smoke.ps1`)
Start Game shows a changed screen; the playing screen keeps changing; Esc pauses and the pause screen freezes; Esc resumes; M returns to the main menu (matches the first menu screenshot); Exit closes the game. Result: 7/7 on Debug and 7/7 on the Release package started from `C:\`.

### 3.2 Gameplay (`ui_gameplay.ps1`, OCR and pixels)
Banner shown at start (yellow pixels); HUD reads "Score: 0 / Level: 1 / Bombs: 1"; banner hidden after about 2 s; Left and Right change the ship area (pixel count against an idle control of 0); clearing the field with the bomb starts level 2 with the banner; HUD reads "Level: 2 / Bombs: 1"; score above 0 after the bomb; Exit closes the game. Result: 8/8 on Debug.

### 3.3 Two-instance multiplayer (`ui_multiplayer.ps1`)
Two real windows on one PC. The host creates a room and writes its code to a file. The client joins with the code. Checks:
1. Host lobby shows player 2 connected — PASS.
2. Both windows show both players playing — PASS.
3. Both show player 1 with 3 lives — PASS.
4. Team score shown and matching on both screens (within 40 points) — PASS.
5. Player 2 shooting raises the team score — PASS.
6. Host pause is shown on the client — PASS.
7. Client leaves; host shows "Player 2 disconnected" — PASS.

Result: 7/7 on Debug (last run). Earlier runs with the same script failed for reasons recorded in §5.

## 4. Release package and the firewall

- The Release build of the multiplayer branch builds and links. `tools\package.ps1` creates the folder and the ZIP with `sfml-network-3.dll`, the Visual C++ runtime DLLs, images, sounds and documents.
- Single-player smoke tests pass on the packaged exe.
- The two-instance test on the packaged exe is blocked: Windows Firewall shows an "Allow access" prompt when a new exe starts listening. The firewall rule created for the Debug exe does not cover the package exe. To run the test on the package, a rule must be created for the packaged exe path (run in an administrator PowerShell):
  `New-NetFirewallRule -DisplayName "Asteroids LAN release" -Direction Inbound -Program "<full path to ChessForRealThisTime.exe>" -Action Allow -Protocol TCP -LocalPort 5555`

## 5. Failures found during testing and what was done

| Run | Failure | Cause | Fix |
|---|---|---|---|
| Logic, after World refactor | Factory test expected the ship at the centre | Player 1 now starts left of centre | Test updated to the new spawn positions |
| Logic, network | Message text lost; full-room reason not received | The worker read the type byte from the packet it forwarded; a closed socket with unread data reset the connection | Worker reads the type from a copy; the host reads the Hello before refusing a third player |
| Logic, menu | Menu navigation expected 2 items | Menu now has 6 items | Tests updated (Exit is the 6th item) |
| Smoke, first run after menu change | "M returns to main menu" failed once | Timing of the screenshot comparison | Repeated: passed. Treated as test flakiness, to be watched. |
| Two-instance, runs 1–3 | Host window showed the wrong screen; lobby text not found | A stale game process from an earlier run was still open | Test start now stops old processes; the test passed afterwards |
| Two-instance, client overlap | Host screenshot taken while the client window covered it | Windows overlap at the same position | Host brought to front before the disconnect check |
| Two-instance, pause overlay | Client showed "Esc - Resume" although it cannot resume | Overlay reused the host text | Client now shows "PAUSED BY THE HOST" and "M - leave the match" |

## 6. Not tested

| Feature | Status | Reason |
|---|---|---|
| Internet multiplayer through a relay | NOT TESTED | Relay not deployed (no hosting account or deployment tool) |
| Two computers on different networks | NOT TESTED | Requires a second network and a relay |
| Audible sound output | NOT TESTED | Tests confirm the device accepts and plays the sounds, not what is heard |
| Release two-instance multiplayer | NOT TESTED (blocked) | Firewall prompt for the package exe (see §4) |
| Win32 configurations | NOT TESTED | Only x64 was built |
| Long real-time sessions (hours) | NOT TESTED | Longest sessions were minutes |
| Gameplay of power-up visuals on screen | NOT TESTED | Power-ups are tested by rules and snapshot data; their drawing is not checked by pixels |
