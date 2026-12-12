# Asteroids – Software Design Patterns Project Report

**Team members**

| Name | ID |
|---|---|
| Fathy Ahmed | 192200211 |
| Abdullah Reda | 192200212 |
| Ahmed Ragab | 192200247 |
| Mohamed Mohsen | 192200233 |

**Language / libraries:** C++17, SFML 3.0.2
**Build:** open `ChessForRealThisTime.sln` in Visual Studio (Debug | x64) and press F5.

---

## 1. Problem Description

Arcade games grow quickly: every new feature (score, sound, menus, pause, power-ups)
touches the same main loop. In a first version of this project all logic lived in one
`main()` function: movement, collisions, drawing, input, and the random spawning of
asteroids were mixed together. That makes the code hard to change safely. Adding a
bomb or a sound effect meant editing the collision code; changing the score rule meant
searching through the loop; a second weapon would have needed more `if` statements
inside the loop.

The application is a playable Asteroids game that solves this maintenance problem. It
keeps the game rules, input, presentation, scoring and sound in separate modules, so each
part can be changed or extended without touching the others.

## 2. Application Overview

**Main features**

- **Main menu** (Start Game / Exit), navigated with the arrow keys and Enter.
- **Gameplay:** rotate with Left/Right, thrust with Up, fire with Space.
- **Pause:** press **Esc** during play to open the pause overlay. Esc resumes; **M** returns to the menu.
- **Score:** 20 points per big asteroid, 50 per small asteroid (AsteroidDestroyed events).
- **Bomb:** each game starts with 1 bomb. Clearing a level adds one bomb (max 5). Select the
  bomb with **2** and fire with **Space** to destroy every asteroid on screen (no splitting, all points awarded).
- **Weapons:** **1** = Blaster (bullets), **2** = Bomb.
- **Levels:** clearing all asteroids starts the next level with more asteroids (3 + 2×level, max 20).
- **Sound effects:** shot, small-asteroid hit, ship crash, bomb, level-up.
- **HUD:** score, level, bombs, current weapon, level banner.

## 3. Selected Design Pattern(s)

| Pattern | Used for | Course lecture |
|---|---|---|
| **Observer** | Score and sound react to game events without World knowing them | Observer lab / Strategy-Observer practice |
| **Strategy** | Interchangeable firing behaviour (Blaster / Bomb), swapped at runtime | Strategy lab / practice (Music player scenario) |
| **Factory** (Simple Factory) | Single place that creates and configures all entities | Factory lab |
| **Singleton** | One SoundManager that owns every loaded sound buffer | Singleton lab |

## 4. Design Problems Each Pattern Solves

- **Observer.** *Problem:* the collision code would have to call the score code and the sound code directly
  (tight coupling). Adding a new reaction (e.g. achievements) would mean editing World.
  *Solution:* World only publishes `GameEvent`s through `GameSubject`; `ScoreBoard` and
  `SoundEffectsObserver` subscribe. New observers need no change to World.
- **Strategy.** *Problem:* firing behaviour would be an `if (weapon == BOMB) … else …` chain
  (the same problem as the Music Player scenario in the practice sheet). *Solution:* a
  `WeaponStrategy` interface with `BlasterWeapon` and `BombWeapon`; Game stores a pointer and
  swaps it when the player presses 1 or 2.
- **Factory.** *Problem:* creating asteroids, bullets, explosions and the ship needs the right
  sprite, radius and initial velocity in many places. *Solution:* `EntityFactory` owns those
  details; World and weapons only ask for an entity.
- **Singleton.** *Problem:* sound buffers should be loaded once and shared; several objects
  must not each load their own copy. *Solution:* `SoundManager::instance()` returns the one
  shared manager.

## 5. Pattern Components and Roles

**Observer**

| Class | Role | Responsibility |
|---|---|---|
| `GameObserver` | Observer (interface) | `onGameEvent(GameEvent, int)` |
| `GameSubject` | Subject | `registerObserver`, `removeObserver`, `notifyObservers` |
| `ScoreBoard` | Concrete observer | Adds points on `AsteroidDestroyed` |
| `SoundEffectsObserver` | Concrete observer | Plays a sound for each event |
| `World` | Event publisher (uses the subject) | Publishes `BulletFired`, `AsteroidDestroyed`, `ShipHit`, `BombDetonated`, `LevelUp` |

**Strategy**

| Class | Role | Responsibility |
|---|---|---|
| `WeaponStrategy` | Strategy (interface) | `fire(World&)`, `name()` |
| `BlasterWeapon` | Concrete strategy | Fires a bullet |
| `BombWeapon` | Concrete strategy | Detonates the bomb (if any left) |
| `Game` | Context | Holds `WeaponStrategy* weapon`, switches it on keys 1/2, calls `weapon->fire(world)` on Space |

**Factory**

| Class | Role | Responsibility |
|---|---|---|
| `EntityFactory` | Factory | Creates `Player`, big/small `Asteroid`, `Bullet`, `Explosion` with sprite, radius, angle |
| `SpriteSet` | Configuration | Groups the shared `Animation` objects handed to the factory |

**Singleton**

| Class | Role | Responsibility |
|---|---|---|
| `SoundManager` | Singleton | Loads sound buffers by name and plays voices (`play(name)`) |

**Supporting classes (not patterns)**

| Class | Responsibility |
|---|---|
| `Entity`, `Asteroid`, `Bullet`, `Explosion`, `Player` | Game objects with position, movement and drawing |
| `Animation` | Sprite-sheet animation |
| `World` | Owns the entities; runs movement, collisions, levels and bombs |
| `Game` | Window loop, state (Menu / Playing / Paused), input, HUD |
| `Config.h` | Shared constants |

## 6. UML Class Diagram

```mermaid
classDiagram
    direction LR

    class GameObserver {
        <<interface>>
        +onGameEvent(event, value)
    }
    class GameSubject {
        -observers: vector~GameObserver*~
        +registerObserver(o)
        +removeObserver(o)
        +notifyObservers(event, value)
    }
    class ScoreBoard {
        -score: int
        +onGameEvent(event, value)
        +getScore()
        +reset()
    }
    class SoundEffectsObserver {
        +onGameEvent(event, value)
    }
    class SoundManager {
        <<singleton>>
        -buffers: map
        -playing: vector
        +instance()
        +load(name, path)
        +play(name)
    }

    class WeaponStrategy {
        <<interface>>
        +fire(World&)
        +name()
    }
    class BlasterWeapon {
        +fire(World&)
        +name()
    }
    class BombWeapon {
        +fire(World&)
        +name()
    }

    class EntityFactory {
        -sprites: SpriteSet
        +createPlayer()
        +createBigAsteroid(x, y)
        +createSmallAsteroid(x, y)
        +createBullet(ship)
        +createExplosion(x, y, shipBlast)
        +shipAnimation(thrust)
    }

    class World {
        -entities: vector~Entity~
        -spawned: vector~Entity~
        -ship: Player
        -level: int
        -bombs: int
        +newGame()
        +update()
        +draw(window)
        +fireBullet()
        +detonateBomb()
    }

    class Game {
        -state: GameState
        -weapon: WeaponStrategy*
        +run()
    }

    class Entity {
        <<abstract>>
        +x, y, dx, dy, R, angle
        +life: bool
        +update()
        +draw(window)
    }
    class Asteroid
    class Bullet
    class Explosion
    class Player {
        +thrust: bool
    }

    GameObserver <|.. ScoreBoard
    GameObserver <|.. SoundEffectsObserver
    GameSubject o--> GameObserver : observers
    SoundEffectsObserver ..> SoundManager : uses
    World *-- GameSubject : uses
    World o--> EntityFactory
    World *-- Entity : owns
    World *-- Player : owns
    WeaponStrategy <|.. BlasterWeapon
    WeaponStrategy <|.. BombWeapon
    WeaponStrategy ..> World : acts on
    Game *-- World
    Game *-- ScoreBoard
    Game *-- SoundEffectsObserver
    Game o--> WeaponStrategy : current
    Entity <|-- Asteroid
    Entity <|-- Bullet
    Entity <|-- Explosion
    Entity <|-- Player
```

## 7. Implementation

Source layout (`ChessForRealThisTime/`):

| File | Content |
|---|---|
| `Config.h` | Constants |
| `Entities.h` | `Animation`, `Entity` and subclasses, `isCollide` |
| `Observer.h` | `GameEvent`, `GameObserver`, `GameSubject` |
| `SoundManager.h` | Singleton `SoundManager` and `SoundEffectsObserver` |
| `ScoreBoard.h` | Score observer |
| `EntityFactory.h` | Factory for all entities |
| `World.h` | Game world: physics, collisions, levels, bombs |
| `Weapons.h` | Strategy interface and two concrete weapons |
| `Game.h`, `Game.cpp` | Window loop, menu/pause states, input, HUD |
| `ChessForRealThisTime.cpp` | `main()` |
| `sounds/*.wav` | Sound effects (generated locally, 22 kHz mono) |

**Observer – publishing and subscribing**

```cpp
// World.h – publishing an event, without knowing who listens
void fireBullet()
{
    spawned.push_back(factory.createBullet(*ship));
    subject.notifyObservers(GameEvent::BulletFired);
}

// Game.cpp – subscribing the observers once
subject.registerObserver(&scoreBoard);
subject.registerObserver(&sfx);
```

**Strategy – swapping the weapon at runtime**

```cpp
// Game.cpp
void Game::onPlayingKey(Keyboard::Key key)
{
    if (key == Keyboard::Key::Space)      weapon->fire(world);
    else if (key == Keyboard::Key::Num1)  weapon = &blaster;
    else if (key == Keyboard::Key::Num2)  weapon = &bomb;
}
```

**Factory – one place that configures entities**

```cpp
std::unique_ptr<Entity> createBigAsteroid(float x, float y) const
{
    auto a = std::make_unique<Asteroid>();
    a->settings(sprites.rock, x, y, float(std::rand() % 360), BIG_ASTEROID_RADIUS);
    return a;
}
```

**Singleton – one sound manager**

```cpp
static SoundManager& instance() { static SoundManager inst; return inst; }
```

## 8. Component Interaction

1. The player presses **Space**. `Game` calls `weapon->fire(world)` on the current strategy.
2. `BlasterWeapon` calls `World::fireBullet()`. World asks `EntityFactory` for a bullet and publishes **BulletFired**.
3. `SoundEffectsObserver` receives the event and asks `SoundManager` to play `shoot`.
4. Each frame, `Game::update()` reads the keys and calls `World::update()`. World moves entities and resolves collisions.
5. When a bullet hits an asteroid, World publishes **AsteroidDestroyed** with the points value.
   `ScoreBoard` adds the points; `SoundEffectsObserver` plays `hit`. World also creates an explosion and, for big asteroids, two small ones.
6. When the ship hits an asteroid, World publishes **ShipHit** (sound `crash`).
7. When **2** and **Space** are used, `BombWeapon` calls `World::detonateBomb()`, which publishes **BombDetonated** (sound `bomb`) and destroys every asteroid.
8. When no asteroids remain, World adds a bomb and starts the next level, publishing **LevelUp** (sound `levelup`).
9. `Game` draws the world and the HUD. Esc switches to the pause state; M returns to the menu.

## 9. Benefits of Using the Patterns

- **Low coupling.** World does not know about score or sound. `Game` does not know how a
  bomb works, only the `WeaponStrategy` interface.
- **High cohesion.** Each class has one job: `ScoreBoard` scores, `SoundManager` plays sounds,
  `EntityFactory` creates, `World` simulates, `Game` handles input and drawing.
- **Extensibility.** A new weapon is one new class implementing `WeaponStrategy`. A new
  reaction (e.g. a particle effect on explosions) is one new `GameObserver` registered in `Game`.
  Neither needs changes in World.
- **Maintainability.** The `if/else` firing logic and the hard-coded score/sound calls of the
  original `main()` are gone; each rule lives in one class.
- **Safety.** Entities are owned by `std::unique_ptr`, so there are no manual `new`/`delete`
  leaks. Newly created entities are queued in `spawned` and merged after iteration, which avoids
  invalidating the list being iterated.

## 10. Conclusion

The project turns a single-file Asteroids prototype into a structured game. Observer keeps
scoring and sound independent of the game rules. Strategy makes the weapon a runtime-swappable
behaviour. Factory centralises entity creation. Singleton shares the sound resources. Together,
they reduce duplication, keep the code easy to extend, and make each class's responsibility
clear for the presentation.

---

*Build note:* the SFML runtime DLLs (`sfml-*-d-3.dll`) must sit next to the exe in `x64\Debug`.
They are not stored in the repository because they are binary build outputs.
