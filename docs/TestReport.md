# Asteroids – Test Report

Team: Fathy Ahmed (192200211), Abdullah Reda (192200212), Ahmed Ragab (192200247), Mohamed Mohsen (192200233)

A feature is **PASS** only when a test ran and passed. **FAIL** means a test ran and failed. **NOT TESTED** means no test covered it in the runs listed below. Nothing is marked PASS on an assumption.

## Test suites

| Suite | File | What it does | Run |
|---|---|---|---|
| Logic tests (39) | `ChessForRealThisTime/tests/GameTests.cpp` | Rules, physics, patterns, sound mapping, Game menu/pause/input handlers, HUD text, two stress tests, real audio playback. No OS keyboard. Debug CRT leak check at exit. | `tests\run_tests.ps1` |
| UI smoke (7) | `tests/ui_smoke.ps1` | Starts the real exe, sends keys as scan codes, compares screenshots: menu, play, pause freeze, resume, M to menu, Exit. | `tests\ui_smoke.ps1 [-ExePath ...] [-WorkingDir ...]` |
| UI gameplay (8) | `tests/ui_gameplay.ps1` | Same key method. Reads the HUD with the Windows OCR engine, checks the yellow level banner in pixels, checks ship pixels for Left/Right rotation, bomb and level change, exit. | `tests\ui_gameplay.ps1 [-ExePath ...] [-WorkingDir ...]` |

Keys are sent as hardware scan codes, so results do not depend on the keyboard layout (SendKeys could not type M on an Arabic layout).

## Runs in this report

| Run | Build | Working directory | Result |
|---|---|---|---|
| Logic tests | Debug x64 | project folder | **39 PASS, 0 FAIL, 0 NOT TESTED** (includes 6 gift tests) |
| UI smoke | Debug x64 | %TEMP% | **7 PASS, 0 FAIL** |
| UI smoke | Release x64 (copied package folder) | C:\ | **7 PASS, 0 FAIL** |
| UI gameplay | Debug x64 | %TEMP% | **8 PASS, 0 FAIL** |
| UI gameplay | Release x64 (extracted ZIP) | C:\ | **8 PASS, 0 FAIL** |

Earlier in this round the UI gameplay run on the packaged exe failed one check ("level 2 banner"). The cause was a loose yellow test that also matched orange explosion sprites. The threshold was tightened to pure yellow and the wait was lengthened; the check then passed on both builds (see the final rows above).

Logic test summary in the last run: `stress: shots=21754 bombs=1749 levelChanges=1740 shipHits=31174 events=62941`; restarts: 200.

## Feature results

### Menu, pause and game flow

| Feature | Result | Evidence |
|---|---|---|
| Menu Up/Down wrap-around | PASS | Logic: "Menu: navigation with wrap" |
| Start Game begins play | PASS | Logic: "Menu: Start Game begins play"; UI smoke: screen changes |
| Esc in menu and Exit item close the game | PASS | Logic: 2 tests; UI smoke and UI gameplay: process exits |
| Esc pauses, screen freezes while paused | PASS | Logic: "Pause: ..."; UI smoke: two screenshots 0.8 s apart are identical |
| Esc resumes | PASS | Logic; UI smoke: screen moves again |
| M returns to menu while paused | PASS | Logic; UI smoke: menu screenshot matches the first menu screenshot |
| Restarts (200 start/pause/menu cycles) | PASS | Logic: "Stress: 200 start/pause/menu restarts" |

### Movement and shooting

| Feature | Result | Evidence |
|---|---|---|
| Thrust, drag, max speed 15 | PASS | Logic: "Physics: thrust, drag, speed cap" |
| Left / Right rotate the ship | PASS (indirect) | UI gameplay: ship region changes by 223–407 pixels when Left is held and by 225–572 when Right is held, against 0 pixels in an idle control run. Angle itself is not read; this is a pixel check. |
| Asteroid screen wrap | PASS | Logic: "Physics: asteroid edge wrap" |
| Bullet travels and expires | PASS | Logic: "Physics: bullet movement and expiry" |
| Space fires the blaster | PASS | Logic: "Weapons: keys 1/2 ..."; sound test |
| Bullet kill scores and splits big asteroid | PASS | Logic: "World: bullet kill scores and splits" |
| Collision boundary | PASS | Logic: "Physics: collision boundary" |
| Ship collision resets the ship and reports a crash | PASS | Logic: "World: ship collision and crash event" |

### Score, bombs and levels

| Feature | Result | Evidence |
|---|---|---|
| Score: 20 per big, 50 per small asteroid | PASS | Logic: ScoreBoard and bomb tests |
| HUD score text | PASS | Logic: "HUD: score, bombs, level, weapon text"; UI gameplay: OCR reads "Score: 0" at start and "Score: 160" after the bomb |
| HUD bomb count | PASS | Logic: HUD test; UI gameplay: OCR reads "Bombs: 1" at start and after the level clear |
| HUD level number | PASS | Logic: HUD test; UI gameplay: OCR reads "Level: 1" and "Level: 2" |
| Level-up banner shows at game start and at each new level | PASS | Logic: "HUD: level banner expires and returns"; UI gameplay: yellow pixels present at start and after the bomb |
| Banner hides after about 2 s | PASS | Logic: banner frames; UI gameplay: 0 yellow pixels at 2.6 s |
| Bomb inventory: starts 1, +1 per cleared level, max 5 | PASS | Logic: 3 tests |
| Bomb with 0 bombs shows "No bombs left!" | PASS | Logic: HUD test and weapon test |
| Bomb key 2 + Space destroys all asteroids | PASS | Logic; UI gameplay: level 2 reached, score rose |
| Level progression: 3 + 2 × level asteroids, capped at 20 | PASS | Logic: 2 tests |

### Sound

| Feature | Result | Evidence |
|---|---|---|
| Each game event starts the right sound (shoot, hit, crash, bomb, levelup) | PASS | Logic: "Sound: events map to effects" (checks which sound was started) |
| Space plays the shoot sound through Game | PASS | Logic: "Shooting: Space plays shoot sound" |
| Audio device accepts a sound and it plays for its length, then ends | PASS | Logic: "Sound: real playback starts and ends" (status reported Playing, then not playing after the file's duration) |
| Sound is audible through the speakers | NOT TESTED | No test listens to the output. The checks above prove the sound was started and played on the device, not that it was heard. Needs a person to listen. |

### Resources, build and package

| Feature | Result | Evidence |
|---|---|---|
| All images, sounds load (paths exist, load without error) | PASS | Logic: 2 resource tests |
| Font present (system Arial) | PASS | Logic: "Resources: sounds and font present" |
| Exe works from any working directory | PASS | UI smoke and UI gameplay started with the working directory set to C:\ and to %TEMP% (exe chdirs to its own folder at start) |
| Debug build copies images, sounds and SFML DLLs next to the exe | PASS | Post-build event; `x64\Debug` contains them after a build |
| Release build (x64) builds and links | PASS | MSBuild Release x64 succeeded |
| Release package runs without Visual Studio on this PC | PASS (partly) | Package folder and extracted ZIP run the UI tests. Visual Studio is still installed on this PC, so "no VS" is only shown by the file list and the imported-DLL check, not on a clean machine. |
| Release package on a clean Windows PC | NOT TESTED | No second computer was available. Required files are in the ZIP (see `THIRD_PARTY.txt`). |
| Double-click in Explorer | NOT TESTED | Automated tests start the exe with Start-Process, not from Explorer. |

### Crashes, memory and stability

| Feature | Result | Evidence |
|---|---|---|
| No crashes in logic stress (60 × 3000 frames, random shooting, bombs, collisions, level changes) | PASS | Logic: "Stress: random play, invariants every frame" (every frame checks bomb range, finite ship position in the screen, score never falls, level never falls, entity count sane) |
| No crashes in 200 restart cycles | PASS | Logic: restart stress |
| No memory leaks at exit (Debug build, logic suite) | PASS | Debug CRT leak report at exit printed nothing. A deliberate-leak probe was reported correctly, so the check works. |
| No memory leaks in a long real-time session | NOT TESTED | Only the logic suite runs under the leak check. The Release exe was not checked for leaks. |
| Invalid resource references | PASS (for listed files) | All images and sounds named in the code exist and load. Missing files are printed to stderr when the game starts. |
| Long real-time play (hours) | NOT TESTED | Runs were a few minutes at most. |

## Bugs found and fixed in this round

1. **Release x64 did not build.** The Release configuration had no SFML libraries and no include path, and used the default C++ standard. Fixed in `ChessForRealThisTime.vcxproj`.
2. **The exe depended on its working directory.** Assets are loaded by relative path, so launching the exe from another folder showed no images. Fixed: the exe sets its working directory to its own folder at start (`ChessForRealThisTime.cpp`).
3. **Assets and DLLs were copied by hand.** Added a post-build event that copies `images\`, `sounds\` and `sfml-bin\*.dll` next to the exe for Debug and Release (`ChessForRealThisTime.vcxproj`). `tools\get_sfml.ps1` fills `sfml-bin\` once.
4. **Sound buffers could be destroyed while in use** (fixed in the previous round, re-verified here).
5. **Missing assets failed silently** (fixed in the previous round, re-verified here).

## Limitations (not fixed)

- The Release exe is a console-subsystem app, so a console window opens behind the game when it is double-clicked. Changing it needs a WinMain entry point; this was not changed to keep the architecture.
- Only the x64 configurations were built and tested. The Win32 configurations exist in the project but were not built.
- The font is the system Arial (`C:\Windows\Fonts\arial.ttf`). If it is missing, the text is not drawn. No font file is bundled.
- The UI checks read the HUD with OCR and the banner and ship with pixel counts. They depend on the screen layout (the game window must be fully visible and in front). Another window covering the game will make them fail.
- The rotation check is indirect (pixel change in the ship area, with an idle control). It shows that Left/Right change the ship's appearance; it does not read the angle.
- Audible sound and a clean-PC test of the package were not verified (see the NOT TESTED rows).
- The ship has no lives or game-over screen (not in the course requirements).
- The packaged ZIP is not committed to Git; it is built by `tools\package.ps1` into `release\`.


## Gift (power-up) tests added

Gift tests check: falling and leaving the screen, pickup, shield absorbing one hit, spread shot (three bullets, 12 degrees apart), slow motion (asteroids only), and the HUD listing the active gift. The stress test also checks that gifts appear during random play. The on-screen look of gifts was not tested.

UI runs: the first run after this change had 2 failures (M-to-menu screenshot check and one OCR read 'Bpmbs' for 'Bombs'). A second run of the same scripts passed all checks. These checks depend on screen state, so a result from one run is not a guaranteed pass.
