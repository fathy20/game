# ASTEROIDS — Technical Discussion Guide (six design patterns)

Team: Fathy Ahmed (192200211), Abdullah Reda (192200212), Ahmed Ragab (192200247), Mohamed Mohsen (192200233)
Course: SET412 — Software Design Patterns, Egyptian Chinese University

Every class and method below exists in the repository at commit `f314b55`.

## 1. Singleton — `SoundManager` (`ChessForRealThisTime/SoundManager.h`)
- **Purpose:** one audio service that owns every loaded sound buffer.
- **Implementation:** `static SoundManager& instance()` returns a function-local `static` object. Copy operations are deleted.
- **Key methods:** `load(name, path)` (loads once; keeps the first buffer if the name repeats), `play(name)`, `has(name)`, `playingVoices()`. `inline static bool enabled` is switched by the Settings screen.
- **Used by:** `SoundEffectsObserver::onGameEvent`.
- **Tested by:** "Pattern Singleton: one SoundManager", "Sound: events map to effects" (both passed).
- **Trade-off:** it is a global; tests read the last sound name instead of sharing state.

## 2. Factory — `EntityFactory` (`ChessForRealThisTime/EntityFactory.h`)
- **Variant:** a *simple factory* class (not the GoF Factory Method, which uses subclasses).
- **Purpose:** create every entity with the right sprite and radius.
- **Key methods:** `createPlayer(int index)`, `createBigAsteroid(x, y)`, `createSmallAsteroid(x, y)`, `createBullet(const Player&)`, `createExplosion(x, y, shipBlast)`, `createGift(x, y, PowerUpType)`, `createMysteryBox(x, y)`, `shipAnimation(bool)`.
- **Used by:** `World` (through a reference) and the multiplayer snapshot reader.
- **Tested by:** "Pattern Factory: entities configured" (passed).
- **Trade-off:** a new entity type means changing the factory.

## 3. Strategy — weapons (`ChessForRealThisTime/Weapons.h`)
- **Interface:** `WeaponStrategy` with `fire(World&) const` and `name() const`.
- **Concrete strategies:** `BlasterWeapon` (→ `fireBullet`), `BombWeapon` (→ `detonateBomb`), `LaserWeapon` (→ `fireLaser`).
- **Context:** `Game` holds `WeaponStrategy* weapon`; `Game::activeWeapon()` returns the Laser while its power-up is active.
- **Tested by:** "Pattern Strategy: weapons fire through World", "Weapons: keys 1/2, bomb hint with 0 bombs" (passed).

## 4. Observer — events (`ChessForRealThisTime/Observer.h`, `ScoreBoard.h`, `SoundManager.h`)
- **Subject:** `GameSubject` with `registerObserver`, `removeObserver`, `notifyObservers(GameEvent, int)`.
- **Observer interface:** `GameObserver::onGameEvent(GameEvent, int)`.
- **Observers:** `ScoreBoard` (adds points on `AsteroidDestroyed`), `SoundEffectsObserver` (plays a sound per event).
- **Events:** `BulletFired`, `AsteroidDestroyed`, `ShipHit`, `BombDetonated`, `LevelUp`, `GiftCollected`.
- **Tested by:** "Pattern Observer: subject notify/unregister", "Pattern Observer: ScoreBoard counts kills only" (passed).
- **Trade-off:** the event value is an `int`; the owner of a kill is stored in `World`.

## 5. Command — player input (`ChessForRealThisTime/Commands.h`)
- **Base:** `PlayerCommand` with `kind()`, `argument()`, `apply(World&, int player)`, `write(sf::Packet&)`, `static read(sf::Packet&)`.
- **Concrete commands:** `RotateCommand`, `ThrustCommand`, `ReverseCommand`, `FireCommand`, `HoldFireCommand`.
- **Packet helpers:** `writeCommands`, `readCommands` (rejects more than 64 commands per frame).
- **Used by:** `Game::collectLocalCommands` (keys → commands), `Game::sendLocalInput`, `Game::readNetwork` (host applies client commands to player 2).
- **Tested by:** "MP: command round trip and apply", "MP: oversized input packet rejected" (passed).
- **Trade-off:** no client prediction; the client's ship responds after one round trip.

## 6. Facade — networking (`ChessForRealThisTime/Network.h`, `Network.cpp`)
- **Facade:** `NetworkSession` with `hostRoom(port)`, `joinRoom(ip, port, code)`, `send(Packet)`, `poll(Packet&)`, `leave()`, `link()`, `role()`, `latencyMs()`.
- **Hidden behind it:** `sf::TcpListener`, `sf::TcpSocket`, `sf::SocketSelector`, the worker thread (`workerLoop`), the Hello/Welcome/Reject handshake, ping/pong, and the 5-second timeout.
- **Tested by:** six real-socket tests on 127.0.0.1 (connect and exchange, wrong code, full room, bad address, leave, latency) — passed.
- **Trade-off:** the handshake blocks the worker for up to 3 seconds; the room code is not a password.

## Not claimed
Decorator, Adapter and the GoF State pattern are not used. Power-up effects are timers inside `World`; the menus use the `GameState` and `MpScreen` enumerations.

## Likely questions (short answers)
- **Why Singleton for audio?** One buffer per file and no double loads; a playing sound keeps its buffer.
- **Why a simple factory?** Creation details (sprite, radius) stay in one class; `World` only decides when.
- **How do you add a weapon?** Write a new `WeaponStrategy` subclass; `Game` does not change.
- **Why Observer?** Score and sound react to events without `World` knowing them.
- **Why Command for multiplayer?** The host applies every player's input through one path, and it can reject bad packets.
- **What does Facade hide?** Sockets, the selector, the worker thread, and the handshake.
- **Is internet play working?** No. There is no relay server. LAN play was tested on one PC and is not yet reliable on the standalone exe.
