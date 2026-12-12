# Asteroids — Project Report (summary)

The full report is in two formats, with the same content:

- [Asteroids_Software_Design_Patterns_Report.docx](Asteroids_Software_Design_Patterns_Report.docx) — the Word report for submission (cover page, UML diagrams, screenshots, test results, viva questions).
- [Asteroids_Software_Design_Patterns_Report.md](Asteroids_Software_Design_Patterns_Report.md) — the same report as Markdown, with the Mermaid UML sources.

Test results are in [TestReport.md](TestReport.md). The pattern-by-pattern guide is in [Patterns_Guide.md](Patterns_Guide.md).

## Team

| Name | Student ID |
|---|---|
| Fathy Ahmed | 192200211 |
| Abdullah Reda | 192200212 |
| Ahmed Ragab | 192200247 |
| Mohamed Mohsen | 192200233 |

## Design patterns (six, all implemented in the source)

| Pattern | Where in the code | Purpose |
|---|---|---|
| Singleton | `SoundManager.h` — `SoundManager::instance()` | One sound system with loaded buffers |
| Factory | `EntityFactory.h` — `createPlayer`, `createBigAsteroid`, `createBullet`, `createGift`, `createMysteryBox`, … | Creates every game entity with the right sprite and settings |
| Strategy | `Weapons.h` — `WeaponStrategy`, `BlasterWeapon`, `BombWeapon`, `LaserWeapon` | Interchangeable weapons chosen at run time |
| Observer | `Observer.h` — `GameSubject`, `GameObserver`; `ScoreBoard.h`; `SoundManager.h` — `SoundEffectsObserver` | Score and sound react to game events |
| Command | `Commands.h` — `PlayerCommand`, `RotateCommand`, `ThrustCommand`, `ReverseCommand`, `FireCommand`, `HoldFireCommand` | Player input sent to and applied by the multiplayer host |
| Facade | `Network.h` / `Network.cpp` — `NetworkSession` | Simple networking API over sockets, a worker thread and packets |

## Main components

- `World.h` — game rules for one or two players: ships, asteroids, bullets, power-ups, Mystery Box, levels, lives, snapshots.
- `Game.cpp` — menus (single-player, multiplayer lobby, how to play, about, settings), HUD, input.
- `Entities.h` — entity classes and drawing.
- `PowerUps.h` — power-up data (durations, unlock levels, drop chances).
- `tests/` — logic tests and UI scripts (see TestReport).

## Status

- Single-player: complete, all power-ups, Mystery Box, pause, game over, restart.
- Two-player co-op over LAN: implemented and tested on one PC with two windows.
- Internet play through a relay: **not deployed**. See the full report, §14.
