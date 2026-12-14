# ASTEROIDS — a space arcade game in C++ and SFML

A classic Asteroids game with power-ups, Mystery Boxes, levels, and a two-player co-op mode over the local network. Built as a Software Design Patterns project.

**Design patterns (all implemented in the source):** Singleton, Factory, Strategy, Observer, Command, Facade.

![Main menu](docs/screenshots/01-main-menu.png)
![Gameplay](docs/screenshots/02-single-player-hud.png)

## Team

| Name | Student ID |
|---|---|
| Fathy Ahmed | 192200211 |
| Abdullah Reda | 192200212 |
| Ahmed Ragab | 192200247 |
| Mohamed Mohsen | 192200233 |

## Features

- Single-player and two-player co-op (LAN): shared asteroids and levels; each player has their own ship, lives, bombs, score and power-ups; no friendly fire.
- Forward thrust, reverse thrust and turning; Blaster, Bomb and Laser weapons.
- Ten power-ups: Extra Life, Shield, Double Shot, Triple Shot, Rapid Fire, Extra Bomb, Double Score, Slow Motion, Speed Boost, Laser.
- A golden Mystery Box every fifth level, which gives a random power-up.
- Levels of increasing difficulty; lives; game over; restart; pause.
- Main menu, How to Play, About Project, Settings (sound on/off), and Exit.
- Sound effects for shots, hits, crashes, bombs, level-ups and power-ups.

## Controls

| Key | Action |
|---|---|
| Left / Right | Turn |
| Up | Forward thrust |
| Down | Reverse thrust |
| Space | Fire (hold for Rapid Fire) |
| 1 / 2 | Blaster / Bomb |
| Esc | Pause (in multiplayer: the host pauses; the client's Esc leaves the match) |
| M (paused) | Main menu |
| Enter / Esc | Menus, lobby, game over |

## Install and play (Windows 10/11, 64-bit)

1. Download `Asteroids-FinalProject-Release-x64.zip` from the GitHub Releases page.
2. Extract the whole folder (keep the DLL files next to the exe).
3. Double-click `ChessForRealThisTime.exe`. No Visual Studio is needed.

## Two players on one network (LAN)

1. Both computers must be on the same network.
2. **Host:** *Multiplayer Co-op → Create Room*. Note the 6-character room code and the IP shown on the screen. Allow the Windows Firewall prompt (private network).
3. **Player 2:** *Multiplayer Co-op → Join Room*. Enter the host's IP, port `5555`, and the room code. Press Enter.
4. Player 2 presses Enter to be Ready; the host presses Enter to start.

Internet play through a relay server is **not available** in this release: the relay has not been deployed. See the full report, §14.

## Build from source

1. Run `powershell -ExecutionPolicy Bypass -File tools\get_sfml.ps1` once (downloads the SFML 3.0.2 DLLs).
2. Open `ChessForRealThisTime.sln` in Visual Studio 2022 or later and build Debug or Release | x64.
3. Create the portable package: `powershell -ExecutionPolicy Bypass -File tools\package.ps1`.
4. Build the Word report: `python tools\build_report_docx.py` (needs `python-docx` and, for diagrams, the Mermaid CLI).

## Tests

| Script | What it does |
|---|---|
| `ChessForRealThisTime\tests\run_tests.ps1` | 78 logic and network tests (no window needed) |
| `ChessForRealThisTime\tests\ui_smoke.ps1` | Starts the real game and checks menu, pause and exit |
| `ChessForRealThisTime\tests\ui_gameplay.ps1` | HUD, banner, rotation and level change, read from the screen |
| `ChessForRealThisTime\tests\ui_multiplayer.ps1` | Two game windows: connect, play, pause, disconnect |

Results and the list of what is not tested: [docs/TestReport.md](docs/TestReport.md).

## Documents

- [Full report (Word)](docs/Asteroids_Software_Design_Patterns_Report.docx) — architecture, the six patterns, UML, multiplayer design, tests, limitations, viva questions.
- [Full report (Markdown)](docs/Asteroids_Software_Design_Patterns_Report.md) — same content, with Mermaid UML sources.
- [Report summary](docs/Report.md), [Pattern guide](docs/Patterns_Guide.md), [Test report](docs/TestReport.md).
- UML diagrams: `docs/diagrams/`.

## Known limitations

- No internet multiplayer yet (relay not deployed).
- Windows only; x64 build.
- The first LAN hosting asks the Windows Firewall for permission.
- Multiplayer has no client-side prediction, so input responds after one network round trip.
- Sound was checked for playback on the device, not for what is heard.

