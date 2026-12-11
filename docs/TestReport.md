# Asteroids – Test Report

Team: Fathy Ahmed (192200211), Abdullah Reda (192200212)

This report lists what was tested, how, and the result. A feature is marked **PASS** only when a test ran and passed. **NOT TESTED** means no test covered it in this run.

## How the tests run

| Suite | File | What it covers | How to run |
|---|---|---|---|
| Logic tests (28 cases) | `ChessForRealThisTime/tests/GameTests.cpp` | Game rules, physics, patterns, sound mapping, Game menu/pause/input handlers. No window input and no OS keyboard. | `powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1` (from the project folder) |
| UI smoke test (7 checks) | `ChessForRealThisTime/tests/ui_smoke.ps1` | Starts the real game exe, sends keys as hardware scan codes, and compares screenshots of the game window. | `powershell -ExecutionPolicy Bypass -File tests\ui_smoke.ps1` (needs an interactive desktop, do not type during the run) |

The logic tests use a fixed random seed (`srand(12345)`), so runs repeat.

## Results of the last run

- Logic tests: **28 PASS, 0 FAIL, 0 NOT TESTED**
- UI smoke test: **7 PASS, 0 FAIL**

## Feature results

| Feature | Result | Evidence |
|---|---|---|
| Main menu: Up/Down wrap-around | PASS | Logic test "Menu: navigation with wrap" |
| Main menu: Start Game begins play | PASS | Logic test "Menu: Start Game begins play"; UI test "Menu: Enter starts the game" (screen changes) |
| Main menu: Exit item and Esc close the game | PASS | Logic tests "Exit item", "Esc closes the window"; UI test "Menu: Exit item closes the game" |
| Pause with Esc | PASS | Logic test "Pause: Esc pause/resume, M to menu"; UI test "Pause: Esc shows pause screen" |
| Pause freezes the world | PASS | Logic test "Pause: world frozen while paused"; UI test "Pause: screen frozen while paused" (two screenshots 0.8 s apart are identical) |
| Resume with Esc | PASS | Logic test; UI test "Resume: Esc resumes (screen moving again)" |
| Return to menu with M while paused | PASS | Logic test; UI test "Pause: M returns to main menu" (screen matches the first menu screenshot) |
| Movement: thrust and drag | PASS | Logic tests "Physics: thrust, drag, speed cap" |
| Movement: speed cap | PASS | Logic test (speed capped at 15) |
| Movement: rotate with Left/Right | NOT TESTED | Input read via `Keyboard::isKeyPressed`; not driven by any test |
| Movement: edge wrap (asteroids) | PASS | Logic test "Physics: asteroid edge wrap" |
| Shooting: bullet travels and expires | PASS | Logic test "Physics: bullet movement and expiry" |
| Shooting: Space fires the blaster | PASS | Logic tests "Weapons: keys 1/2" and "Strategy: weapons fire via World" |
| Shooting: bullet hit scores and splits asteroid | PASS | Logic test "World: bullet kill scores and splits" |
| Score: 20 for big asteroid, 50 for small | PASS | Logic tests "Observer: ScoreBoard counts kills only", "Bomb: inventory and detonation" |
| Score shown on the HUD | NOT TESTED | Text drawing is not checked; the value is checked through ScoreBoard only |
| Bomb inventory: starts with 1, +1 per cleared level, max 5 | PASS | Logic tests "Bomb: inventory and detonation", "Bomb: stock capped at MAX_BOMBS", "Level: clear grants bomb, next level" |
| Bomb with 0 bombs does nothing and shows hint | PASS | Logic test "Weapons: keys 1/2, bomb hint with 0 bombs" |
| Bomb detonation destroys all asteroids (no splitting) | PASS | Logic tests "Bomb: inventory and detonation", "Bomb: Space detonates and scores" |
| Bomb key (2) and Space trigger the bomb | PASS | Logic test "Weapons: keys 1/2 ..." and "Bomb: Space detonates and scores" |
| Level progression: asteroids 3 + 2×level, capped at 20 | PASS | Logic tests "Level: clear grants bomb, next level", "Level: asteroid count capped at 20" |
| Level-up banner | NOT TESTED | Banner is drawn text; only the LevelUp event is checked |
| Ship collision: ship resets, asteroid removed | PASS | Logic test "World: ship collision and crash event" |
| Sound: each event maps to its sound (shoot, hit, crash, bomb, levelup) | PASS | Logic test "Sound: events map to effects" (checks which sound was started) |
| Sound: Space plays the shoot sound through the Game | PASS | Logic test "Shooting: Space plays shoot sound" |
| Sound: audible playback | NOT TESTED | No test listens to the output device; the tests check which sound was started, not what was heard |
| Pattern – Observer | PASS | Logic tests "Observer: subject notify/unregister", "ScoreBoard counts kills only" |
| Pattern – Strategy | PASS | Logic tests "Strategy: weapons fire via World", "Weapons: keys 1/2" |
| Pattern – Factory | PASS | Logic test "Factory: entities configured" |
| Pattern – Singleton | PASS | Logic test "Singleton: one SoundManager" |
| Resource paths: images, sounds, font | PASS | Logic tests "Resources: images and textures load", "Resources: sounds and font present" |
| Runtime stability: about 15 s of play, pause, menu, exit | PASS | UI smoke test ran the game through every step without a crash |
| Runtime stability: long sessions, many levels in real time | NOT TESTED | Levels were tested in logic only; no long real-time run |

## Bugs found and fixed in this round

1. **Sound buffers could be destroyed while in use.** `SoundManager::load` replaced the buffer when the same name was loaded again. A `Sound` that was still playing refers to its buffer, so it could be left pointing at freed memory. Fixed: loading an existing name keeps the first buffer (`SoundManager.h`).
2. **Missing assets failed silently.** `Game` ignored the result of every `loadFromFile` call, so a wrong path showed an empty screen with no message. Fixed: each missing file is reported on stderr (`Game.cpp`).

## Known limitations (not bugs in normal use)

- Asset paths are relative to the working directory. The game works from Visual Studio (F5) and from the project folder. Running `x64\Debug\ChessForRealThisTime.exe` by double-click shows no images or sounds, because those folders are not next to the exe.
- The ship has no lives or game-over screen. This was not in the course requirements.

## Test-only changes

To test private state without changing gameplay, the headers have friend declarations: `WorldTestAccess` in `World.h` and `GameTestAccess` in `Game.h`. `SoundManager` records the last sound it started (`lastPlayed`, `playCount`) and has `has(name)`. None of these change how the game plays.

## Notes on test runs

- One logic test first failed because it counted every asteroid on the field, and a random edge spawn added one in that frame. The test was changed to check the position of the asteroid that hit the ship. The game logic was not changed.
- The UI smoke test first failed because the key presses were not delivered (missing scan-code flag in `keybd_event`). It was fixed in the script and then passed.
- Keys are sent as scan codes, because the normal `SendKeys` method cannot type letters such as M when the keyboard is on an Arabic layout.
