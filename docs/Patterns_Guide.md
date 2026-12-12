# Design Patterns in the Asteroids Game — Guide

Team: Fathy Ahmed (192200211), Abdullah Reda (192200212), Ahmed Ragab (192200247), Mohamed Mohsen (192200233)

This guide lists the six design patterns that are implemented in the source code. The full explanation of each (definition, classes, methods, UML, sequence diagram, gameplay example, advantages, limitations) is in [Asteroids_Software_Design_Patterns_Report.md](Asteroids_Software_Design_Patterns_Report.md), §7 — the same content is in the Word report.

| # | Pattern | Kind | Source | Key classes and methods | Gameplay use |
|---|---|---|---|---|---|
| 1 | Singleton | Creational | `SoundManager.h` | `SoundManager::instance()`, `load`, `play`, `playingVoices` | Every shot, hit, crash and power-up sound |
| 2 | Factory | Creational | `EntityFactory.h` | `createPlayer`, `createBigAsteroid`, `createSmallAsteroid`, `createBullet`, `createExplosion`, `createGift`, `createMysteryBox`, `shipAnimation` | Creates asteroids at level start, bullets at the nose, power-ups from broken asteroids |
| 3 | Strategy | Behavioural | `Weapons.h` | `WeaponStrategy::fire`, `name`; `BlasterWeapon`, `BombWeapon`, `LaserWeapon` | Keys 1 and 2 select Blaster or Bomb; the Laser replaces the Blaster while active |
| 4 | Observer | Behavioural | `Observer.h`, `ScoreBoard.h`, `SoundManager.h` | `GameSubject::registerObserver`, `removeObserver`, `notifyObservers`; `GameObserver::onGameEvent`; `ScoreBoard`; `SoundEffectsObserver` | Destroying an asteroid adds the score and plays the hit sound |
| 5 | Command | Behavioural | `Commands.h` | `PlayerCommand::apply`, `write`, `read`; `RotateCommand`, `ThrustCommand`, `ReverseCommand`, `FireCommand`, `HoldFireCommand`; `writeCommands`, `readCommands` | A client's keys are sent to the host, which applies them to player 2 |
| 6 | Facade | Structural | `Network.h`, `Network.cpp` | `NetworkSession::hostRoom`, `joinRoom`, `send`, `poll`, `leave`, `link`, `role`, `latencyMs` | Create Room, Join Room, ping, disconnect detection |

Notes:
- The `GameState` and `MpScreen` enumerations implement a state machine with `switch` statements. They are not the class-based GoF State pattern and are not counted as one of the six.
- The Decorator pattern is **not** used in the code. Power-up effects are timers in `World`.
