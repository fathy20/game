# Design Patterns in the Asteroids Game – Explanation Guide

Team: Fathy Ahmed (192200211), Abdullah Reda (192200212), Ahmed Ragab (192200247), Mohamed Mohsen (192200233)

This guide explains every design pattern used in the project: what it is, where it is in the code, why it was chosen, and how it works in the game. The full report is in [Report.md](Report.md). The test results are in [TestReport.md](TestReport.md).

---

## 1. Summary

| Pattern | Type | Where | Purpose in the game |
|---|---|---|---|
| Observer | Behavioural | `Observer.h`, `ScoreBoard.h`, `SoundManager.h`, `World.h` | Score and sound react to game events without the world knowing about them |
| Strategy | Behavioural | `Weapons.h`, `Game.h`, `Game.cpp` | The ship's weapon (Blaster or Bomb) can be swapped at run time |
| Factory | Creational | `EntityFactory.h` | One place creates ships, asteroids, bullets, explosions and gifts |
| Singleton | Creational | `SoundManager.h` | One sound manager owns all loaded sounds |

Gift effects (shield, spread shot, slow motion) are not a separate pattern. They are timers inside `World`, which keeps each effect's state. Gifts reuse the Factory (to create them) and the Observer (their pickup is reported as a `GiftCollected` event).

---

## 2. Observer

**Idea:** one object (the *subject*) keeps a list of *observers*. When something happens, it tells every observer. The subject does not need to know what the observers do.

**Parts in this project**
- **Subject:** `GameSubject` in `Observer.h`. It has `registerObserver`, `removeObserver` and `notifyObservers(event, value)`.
- **Observer interface:** `GameObserver` in `Observer.h` with `onGameEvent(GameEvent, int)`.
- **Events:** `GameEvent` enum: `BulletFired`, `AsteroidDestroyed`, `ShipHit`, `BombDetonated`, `LevelUp`, `GiftCollected`.
- **Concrete observers:**
  - `ScoreBoard` (`ScoreBoard.h`): adds points only for `AsteroidDestroyed`.
  - `SoundEffectsObserver` (`SoundManager.h`): plays a sound for each event.

**How it works in the game**
1. `World` detects something (for example a bullet hits an asteroid).
2. `World` calls `subject.notifyObservers(AsteroidDestroyed, 20)`.
3. `ScoreBoard` adds 20 to the score.
4. `SoundEffectsObserver` plays the "hit" sound.

`World` never mentions `ScoreBoard` or the sound code. To add a new reaction (for example a particle effect), add a new observer; `World` does not change.

**Why it was chosen:** score and sound are separate concerns. Without Observer, `World` would have to call the score and sound code directly, and every new reaction would change `World`.

**Test coverage:** "Observer: subject notify/unregister", "Observer: ScoreBoard counts kills only", "Sound: events map to effects".

---

## 3. Strategy

**Idea:** define a family of algorithms behind one interface and let the caller choose one at run time.

**Parts in this project** (`Weapons.h`)
- **Strategy interface:** `WeaponStrategy` with `fire(World&) const` and `name() const`.
- **Concrete strategies:**
  - `BlasterWeapon`: calls `world.fireBullet()`.
  - `BombWeapon`: calls `world.detonateBomb()`.
- **Context:** `Game` holds a pointer `WeaponStrategy* weapon`.

**How it works in the game**
- Key `1` sets `weapon = &blaster`, key `2` sets `weapon = &bomb`.
- Space calls `weapon->fire(world)`. `Game` does not know which weapon is active.
- The HUD shows `weapon->name()` ("Blaster" or "Bomb").
- With no bombs, the Bomb strategy does nothing and the game shows "No bombs left!".

**Why it was chosen:** adding a weapon means adding a class. `Game` and `World` stay the same.

**Test coverage:** "Strategy: weapons fire via World", "Weapons: keys 1/2, bomb hint with 0 bombs", "Bomb: Space detonates and scores".

---

## 4. Factory

**Idea:** one class creates objects, so the rest of the code asks for an object by intent and never calls `new`.

**Parts in this project** (`EntityFactory.h`)
- `createPlayer()`: the ship, centred, with the ship radius.
- `createBigAsteroid(x, y)` and `createSmallAsteroid(x, y)`: asteroids with the right sprite and radius.
- `createBullet(const Player&)`: a bullet at the ship's position and angle.
- `createExplosion(x, y, shipBlast)`: normal or ship explosion.
- `createGift(x, y, type)`: a gift (power-up) with no sprite sheet.
- `shipAnimation(thrusting)`: normal or thrust ship sprite.

Sprites are stored in a `SpriteSet` struct that is passed into the factory once.

**Why it was chosen:** the sprite and radius settings live in one place. `World` only says "make a big asteroid at (x, y)".

**Test coverage:** "Factory: entities configured".

---

## 5. Singleton

**Idea:** a class has exactly one instance, reached through a single access point.

**Parts in this project** (`SoundManager.h`)
- `SoundManager::instance()` returns a static local object.
- The copy constructor and copy assignment are deleted, so no second instance can be made by copying.
- It owns every `SoundBuffer` (by name) and the sounds that are currently playing.
- `load(name, path)` loads a sound once. A second load of the same name keeps the first buffer, so a sound that is still playing is never left pointing at freed memory.

**Why it was chosen:** there is one audio device and one set of sound files. Many objects can ask for a sound by name without passing the manager around.

**Test coverage:** "Pattern Singleton: one SoundManager" (same instance; not copyable), "Sound: real playback starts and ends".

---

## 6. Gifts (power-ups) – how they use the patterns

When a big or small asteroid is destroyed, there is a 15 % chance (`GIFT_DROP_PERCENT`) that it drops a gift. The gift falls straight down and is one of three types:

| Gift | Colour | Effect | Duration |
|---|---|---|---|
| Shield | Blue | Absorbs one asteroid hit; the ship is not reset | until used, max 8 s |
| Spread shot | Orange | Each shot becomes three bullets, 12° apart | 8 s |
| Slow motion | Purple | Asteroids move at half speed | 5 s |

- **Factory:** `createGift` makes the gift.
- **Observer:** picking up a gift sends `GiftCollected`; the sound observer plays the level-up sound for it.
- **State as timers:** `World` keeps `shieldFrames`, `spreadFrames` and `slowFrames`. They count down every frame. The HUD shows the active gifts and their seconds left.

**Why no new pattern was added:** each effect is a single number that counts down. A full Decorator would wrap the ship in layers for each gift; that is more code for the same result in this game.

---

## 7. How the pieces fit together

```
Game (input, rendering, HUD)
  │ uses Strategy: WeaponStrategy* (Blaster / Bomb)
  ▼
World (rules: movement, collisions, levels, gifts)
  │ creates objects through EntityFactory (Factory)
  │ reports events through GameSubject (Observer)
  ▼
ScoreBoard ◄── Observer ──► SoundEffectsObserver ──► SoundManager (Singleton)
```

Each arrow is one direction only. `World` does not know the scoreboard or sound code; `Game` does not create asteroids.

---

## 8. Benefits

- **Change one part:** the score rule, the sound set or a weapon can change without touching the other parts.
- **Test each part:** the tests call `World`, the strategies and the observers directly, without opening a window (see [TestReport.md](TestReport.md)).
- **Clear code:** each class has one job. The game's rules are in `World`, the input is in `Game`.

## 9. Limits and honest notes

- The Decorator pattern is not used. It was considered for gifts and not needed.
- The shield, spread and slow-motion effects were tested in the logic suite. Their on-screen look was not tested.
- The gift pickup uses the level-up sound; there is no separate gift sound.
- Gifts are drawn as plain coloured discs, not sprites.

## 10. Where to look in the code

| File | Pattern |
|---|---|
| `Observer.h` | Observer (subject, interface, events) |
| `ScoreBoard.h` | Observer (score) |
| `SoundManager.h` | Singleton and Observer (sound) |
| `Weapons.h` | Strategy |
| `EntityFactory.h` | Factory |
| `World.h` | Uses Factory and Observer; gift effects |
| `Game.cpp` | Uses Strategy; HUD |
