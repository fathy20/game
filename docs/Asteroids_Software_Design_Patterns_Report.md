# ASTEROIDS — Software Design Patterns Project Report

**Course:** Software Design Patterns
**Project:** ASTEROIDS, a space arcade game in C++ and SFML 3.0.2
**Repository:** https://github.com/fathy20/game

**Team members**

| Name | Student ID |
|---|---|
| Fathy Ahmed | 192200211 |
| Abdullah Reda | 192200212 |
| Ahmed Ragab | 192200247 |
| Mohamed Mohsen | 192200233 |

---

## 1. Abstract

ASTEROIDS is a two-dimensional arcade game. The player flies a spaceship, shoots asteroids, collects power-ups, and survives levels of increasing difficulty. The game can be played alone or by two players on the same local network (LAN) who share one world and play cooperatively. The project was built to demonstrate object-oriented design and six software design patterns: Singleton, Factory, Strategy, Observer, Command and Facade. Each pattern is implemented in the source code and is described in this report with the classes and methods that realise it, UML class and sequence diagrams, a gameplay example, its advantages, and its limits.

The report also covers the requirements, the architecture, the networking design, the gameplay rules, the testing method and the actual test results, the installation and connection instructions, and the known limitations. Internet play through a relay server was **not** deployed. Section 14 explains why and what is needed.

## 2. Project objectives

1. Build a playable arcade game that uses the course's design patterns in real code, not as diagrams only.
2. Keep single-player play stable while adding a two-player cooperative mode.
3. Make every feature testable, with automated tests for the rules, the patterns and the networking.
4. Deliver a portable Windows x64 package and a complete academic report.

## 3. Functional requirements

| ID | Requirement | Status |
|---|---|---|
| FR1 | Main menu with Single Player, Multiplayer Co-op, How to Play, About Project, Settings and Exit | Implemented |
| FR2 | Ship movement: turn left and right, forward thrust, reverse thrust | Implemented |
| FR3 | Shooting with the Blaster; the Bomb weapon destroys every asteroid on screen | Implemented |
| FR4 | Score for destroyed asteroids: 20 points for a large one, 50 for a small one | Implemented |
| FR5 | Lives (3 at the start, up to 5), game over, restart | Implemented |
| FR6 | Levels of increasing difficulty; a level ends when the field is clear | Implemented |
| FR7 | Ten power-ups that fall from destroyed asteroids and last for a set time | Implemented |
| FR8 | Golden Mystery Box every fifth level, which gives a random power-up | Implemented |
| FR9 | Pause and resume | Implemented |
| FR10 | Sound effects for shots, hits, crashes, bombs, level-ups and power-ups | Implemented (audibility not tested, see §13) |
| FR11 | Two players share one world; each has their own ship, lives, bombs, score and power-ups | Implemented (LAN) |
| FR12 | Multiplayer lobby: create a room, join a room, room code, ready status, start | Implemented (LAN) |
| FR13 | Online play through a relay server with a room code and no IP address | **Not implemented as a deployed service** (see §14) |

## 4. Non-functional requirements

| ID | Requirement | How it is met |
|---|---|---|
| NFR1 | Responsive rendering during network activity | Sockets run on a worker thread; the game thread only exchanges packets through a mutex-protected queue |
| NFR2 | Stability | Automated logic tests, stress tests of 60 random games and 200 restarts, debug CRT leak check |
| NFR3 | Portability | Release x64 package with the required SFML and Visual C++ runtime DLLs; runs from any working directory |
| NFR4 | Maintainability | Patterns separate rules (World), presentation (Game), creation (Factory), behaviour (Strategy), events (Observer) and networking (Facade, Command) |
| NFR5 | Security of input | The host limits incoming commands to 64 per packet and rejects unknown command types |
| NFR6 | Honesty of results | Each test is marked PASS, FAIL or NOT TESTED; skipped tests are reported |

## 5. Technologies

- **Language:** C++17 (MSVC v143 toolset).
- **Graphics, audio, window, network:** SFML 3.0.2 (`sf::RenderWindow`, `sf::Sprite`, `sf::Sound`, `sf::TcpSocket`, `sf::TcpListener`, `sf::SocketSelector`, `sf::Packet`).
- **Build:** Visual Studio 2026 solution `ChessForRealThisTime.sln` with MSBuild; Debug and Release configurations for x64.
- **Tests:** a small test harness (`tests/GameTests.cpp`) plus PowerShell scripts for UI tests. The UI tests use the Windows OCR engine (`Windows.Media.Ocr`) to read the screen.
- **Documents:** Markdown sources, converted to this Word document by `tools/build_report_docx.py` (python-docx).

## 6. Software architecture

### 6.1 Layers and files

```
Game.cpp / Game.h          presentation and input: menus, HUD, key handling, multiplayer screens
World.h                    rules: ships, asteroids, bullets, power-ups, levels, lives, snapshots
Entities.h                 entity classes: Player, Asteroid, Bullet, Explosion, GiftItem
EntityFactory.h            Factory: creates every entity with the right sprite and radius
Weapons.h                  Strategy: BlasterWeapon, BombWeapon, LaserWeapon
Observer.h / ScoreBoard.h  Observer: GameSubject, GameObserver, ScoreBoard
SoundManager.h             Singleton: SoundManager; Observer: SoundEffectsObserver
Commands.h                 Command: PlayerCommand and its subclasses
Network.h / Network.cpp    Facade: NetworkSession (sockets, worker thread, handshake, ping)
PowerUps.h                 data: power-up types, durations, unlock levels, drop rules
Config.h                   constants: window size, radii, points, limits
ChessForRealThisTime.cpp   entry point; sets the working folder; optional start arguments
```

### 6.2 Component diagram

```
          +------------------+             +------------------+
          |      Game        |  uses       |   NetworkSession |   (Facade)
          | (state, screens) |-----------> |  worker thread   |
          +--------+---------+             +---------+--------+
                   | owns                            | packets
                   v                                 v
          +------------------+  commands   +------------------+
          |      World       |<------------|  PlayerCommand   |   (Command)
          | rules, snapshot  |  applies    |  Rotate/Thrust/..|
          +--------+---------+             +------------------+
                   | creates (Factory)     | notifies (Observer)
                   v                       v
          +------------------+      +------------------+
          |  EntityFactory   |      |  GameSubject     |
          +------------------+      +----+--------+----+
                                         |        |
                                  +------v--+ +---v-----------------+
                                  |ScoreBoard| |SoundEffectsObserver |
                                  +----------+ +----------+----------+
                                                          |
                                                 +--------v--------+
                                                 |  SoundManager   | (Singleton)
                                                 +-----------------+
```

### 6.3 Game loop

Each frame the game runs three steps: handle events (keyboard, text, window), update (world rules or multiplayer exchange), and render. The window is limited to 60 frames per second.

## 7. The six design patterns

The four patterns required by the course and the two multiplayer patterns are described below. Each description states what the code does. Section 7.7 gives the summary table.

### 7.1 Singleton — centralised sound management

**Definition.** A class that has exactly one instance, reached through one global access point.

**Purpose and problem.** Every sound effect needs one audio system and one set of loaded sound buffers. Loading the same file several times would waste memory, and sounds that are still playing must not lose their buffer.

**Implementation** (`SoundManager.h`).
- `SoundManager::instance()` returns a function-local `static` object (created on first use).
- The copy constructor and the copy assignment operator are deleted.
- `load(name, path)` loads a buffer once. A second load of the same name keeps the first buffer, so a playing `sf::Sound` never points at a freed buffer.
- `play(name)` creates a `sf::Sound`, starts it, and keeps it in `playing` until it has finished. `playingVoices()` counts the sounds the device is playing.
- `inline static bool enabled` is switched by the Settings screen; `play` does nothing when it is false.

**Code example.**
```cpp
static SoundManager& instance()
{
    static SoundManager inst;      // created once, on first use
    return inst;
}
SoundManager(const SoundManager&) = delete;
SoundManager& operator=(const SoundManager&) = delete;
```

**UML.** One class, `SoundManager`, with a private constructor and a private `buffers` map. `SoundEffectsObserver` depends on it.

**Sequence (sound for a shot).** `World::fireBullet` → `GameSubject::notifyObservers(BulletFired)` → `SoundEffectsObserver::onGameEvent` → `SoundManager::instance()` → `SoundManager::play("shoot")`.

**Gameplay example.** When the player shoots, the shot sound plays. Two players shooting at the same time both use the same loaded buffer.

**Advantages.** One audio system; no duplicate buffers; simple access from any class.
**Limitations.** A global object makes tests share state; the tests therefore check the sound name that was started (`lastPlayed`) and use `playingVoices()`.
**Why chosen.** The course requires it, and one sound system fits the problem.

### 7.2 Factory — entity creation

**Definition.** A class (or method) that creates objects, so the rest of the code asks for an object by intent and does not use `new` or know the sprite details.

**Purpose and problem.** Asteroids, bullets, explosions, power-ups and ships need different sprites, radii and settings. Without a factory each place that creates them would repeat those details.

**Implementation** (`EntityFactory.h`). The factory holds a `SpriteSet` with pointers to the shared `Animation` objects and offers these methods:
- `createPlayer(int index)` — a ship; index 0 starts left of centre, index 1 right of centre.
- `createBigAsteroid(x, y)` and `createSmallAsteroid(x, y)` — asteroids with random velocity.
- `createBullet(const Player&)` — a bullet at the ship's nose and angle.
- `createExplosion(x, y, shipBlast)` — a normal or ship explosion.
- `createGift(x, y, PowerUpType)` — a power-up with its type.
- `createMysteryBox(x, y)` — the golden box.
- `shipAnimation(bool thrusting)` — the normal or thrust ship sprite.

**Code example.**
```cpp
std::unique_ptr<Entity> createBigAsteroid(float x, float y) const
{
    auto a = std::make_unique<Asteroid>();
    a->settings(sprites.rock, x, y, static_cast<float>(std::rand() % 360), BIG_ASTEROID_RADIUS);
    return a;
}
```

**UML.** `EntityFactory` depends on the entity classes and holds the `SpriteSet`. `World` depends on `EntityFactory` (a reference).

**Sequence (level start).** `World::startLevel` → `EntityFactory::createBigAsteroid` (repeated) → `World::flushSpawned` moves the new entities into the list.

**Gameplay example.** When level 5 starts, the factory creates the asteroids and one `GiftItem` created by `createMysteryBox`.

**Advantages.** Creation is in one place; new entity kinds need no change in `World`'s rules.
**Limitations.** The factory knows all the concrete classes, so adding a kind of entity means editing the factory.
**Why chosen.** The course requires it, and the sprite and radius details belong together.

### 7.3 Strategy — interchangeable weapons

**Definition.** A family of algorithms behind one interface, so one can be chosen and changed at run time without changing the code that uses it.

**Purpose and problem.** The ship can fire a Blaster, drop a Bomb, or fire a Laser. Adding a weapon should not change `Game` or `World`.

**Implementation** (`Weapons.h`).
- Interface `WeaponStrategy` with `virtual void fire(World&) const = 0;` and `virtual std::string name() const = 0;`.
- `BlasterWeapon::fire` calls `world.fireBullet()`.
- `BombWeapon::fire` calls `world.detonateBomb()`.
- `LaserWeapon::fire` calls `world.fireLaser()`.
- `Game` holds `WeaponStrategy* weapon`. Keys 1 and 2 set it. `Game::activeWeapon()` returns `&laser` when the Laser power-up is active and the Blaster is selected.

**Code example.**
```cpp
class WeaponStrategy {
public:
    virtual ~WeaponStrategy() = default;
    virtual void fire(World& world) const = 0;
    virtual std::string name() const = 0;
};
```

**UML.** `WeaponStrategy` is the interface; the three weapons inherit from it; `Game` aggregates one `WeaponStrategy*`.

**Sequence (Space key).** `Game::onPlayingKey(Space)` → `Game::activeWeapon()` → `WeaponStrategy::fire(world)` → `World::fireBullet()` or `World::detonateBomb()`.

**Gameplay example.** The player presses 2 to select the Bomb, then Space. The strategy changes from `BlasterWeapon` to `BombWeapon`, and the HUD shows "Weapon: Bomb".

**Advantages.** Weapons are interchangeable and new weapons are new classes.
**Limitations.** Each weapon is stateless, so the rules that depend on power-ups stay in `World`.
**Why chosen.** The course requires it, and it makes the weapon choice visible in the code.

### 7.4 Observer — event-driven scoring and sound

**Definition.** One object (the subject) keeps a list of observers and tells them about each event. The subject does not know what the observers do.

**Purpose and problem.** When an asteroid is destroyed, the score must change and a sound must play. `World` should not contain the score and sound code.

**Implementation.**
- `Observer.h`: `enum class GameEvent { BulletFired, AsteroidDestroyed, ShipHit, BombDetonated, LevelUp, GiftCollected };`
- `GameObserver` interface with `virtual void onGameEvent(GameEvent, int value) = 0;`.
- `GameSubject` with `registerObserver`, `removeObserver` and `notifyObservers(event, value)`.
- `ScoreBoard` (`ScoreBoard.h`) adds `value` on `AsteroidDestroyed` and keeps the team total.
- `SoundEffectsObserver` (`SoundManager.h`) maps each event to a sound name.
- `World` calls `subject.notifyObservers(...)`; it has no reference to `ScoreBoard` or to sound.

**Code example.**
```cpp
void notifyObservers(GameEvent event, int value = 0)
{
    for (GameObserver* o : observers) o->onGameEvent(event, value);
}
```

**UML.** `GameSubject` aggregates `GameObserver*`; `ScoreBoard` and `SoundEffectsObserver` implement `GameObserver`.

**Sequence (asteroid destroyed).** `World::destroyAsteroid` → `notifyObservers(AsteroidDestroyed, 20)` → `ScoreBoard::onGameEvent` adds 20 → `SoundEffectsObserver::onGameEvent` plays "hit".

**Gameplay example.** The player destroys a large asteroid. The score rises by 20 and the hit sound plays, although `World` only sends one event.

**Advantages.** New reactions (for example a particle effect) need only a new observer.
**Limitations.** The event value is an `int`, so the event does not say which player scored; the player's own score is stored in `World` (see §7.6).
**Why chosen.** The course requires it, and it keeps score and sound apart from the rules.

### 7.5 Command — networked player input

**Definition.** A request is encapsulated as an object. The object can be stored, sent and executed later.

**Purpose and problem.** In multiplayer the second player's keys are on another computer. Each key action must be sent as a message and executed by the host, in the same way for the host's own keys.

**Implementation** (`Commands.h`).
- `PlayerCommand` is the abstract command with `virtual Kind kind()`, `virtual std::int32_t argument()` and `virtual void apply(World&, int player) const`.
- Concrete commands: `RotateCommand(int direction)`, `ThrustCommand(bool)`, `ReverseCommand(bool)`, `FireCommand(bool bomb)` and `HoldFireCommand(bool held)`.
- Each command writes itself with `write(sf::Packet&)` (one byte for the kind, four bytes for the argument).
- `PlayerCommand::read(sf::Packet&)` builds the right object from the bytes; unknown kinds return `nullptr` and are ignored.
- `writeCommands` and `readCommands` send a frame of commands. `readCommands` rejects a frame with more than 64 commands.
- `Game::collectLocalCommands` builds the list from the keys held and the fire presses. The host applies the list to player 1; the client sends it to the host, which applies it to player 2.

**Code example.**
```cpp
void apply(World& world, int player) const override
{
    if (direction_ != 0 && !world.isSpectator(player))
        world.getShip(player).angle += 3.f * direction_;
}
```

**UML.** `PlayerCommand` is the base; five subclasses inherit from it; `Game` and the packet functions use the base type.

**Sequence (client turns right).** Client `Game::sendLocalInput` → `collectLocalCommands` → `RotateCommand(+1)` → `writeCommands` → `NetworkSession::send` → network → host `NetworkSession::poll` → `readCommands` → `RotateCommand::apply(world, 1)`.

**Gameplay example.** Player 2 holds Right. Each frame a `RotateCommand(+1)` is sent. The host turns the orange ship, and both screens show the new angle.

**Advantages.** One code path for local and remote input; commands can be checked before they are applied; the host stays authoritative.
**Limitations.** There is no client-side prediction, so the ship responds only after one round trip (see §13).
**Why chosen.** The course's multiplayer requirement asks for serialised inputs, and the pattern gives that directly.

### 7.6 Facade — simplified networking

**Definition.** One class that gives a simple interface to a complicated subsystem.

**Purpose and problem.** Networking needs listeners, sockets, a selector, a worker thread, a handshake, pings, timeouts, and a queue. `Game` should only call "host a room", "join a room", "send" and "poll".

**Implementation** (`Network.h`, `Network.cpp`). `NetworkSession` exposes:
- `bool hostRoom(unsigned short port)` — opens the listener and creates a six-character code.
- `bool joinRoom(ip, port, code)` — checks the code format and starts a worker that connects.
- `void send(sf::Packet)` and `bool poll(sf::Packet&)` — the queues.
- `Role role()`, `Link link()`, `int playerIndex()`, `std::string roomCode()`, `int latencyMs()`, `bool otherPlayerConnected()`, `std::string lastError()`.
- `void leave()`.

Behind the facade a worker thread (`workerLoop`) does the blocking handshake (`Hello`, `Welcome`, `Reject`), selects with `sf::SocketSelector` (10 ms wait), sends queued packets, sends a ping every second, closes the connection after 5 seconds without data, and forwards game packets to the inbox. The room is limited to two players: a third connection receives "The room is full (2 players)." and is closed. A wrong code receives "Wrong room code." The host keeps the room open after the client leaves, so the client can join again with the same code.

**Code example.**
```cpp
bool NetworkSession::hostRoom(unsigned short port)
{
    leave();
    if (listener_.listen(port) != Status::Done) { setError("Could not open port ..."); return false; }
    listener_.setBlocking(false);
    role_ = Role::Host;
    roomCode_ = net::makeRoomCode();
    link_ = Link::Listening;
    startWorker();
    return true;
}
```

**UML.** `NetworkSession` owns a `std::thread`, a `sf::TcpListener`, a `sf::TcpSocket`, two queues and a mutex. `Game` depends only on `NetworkSession`.

**Sequence (join).** `Game::startJoin` → `NetworkSession::joinRoom` → worker `connect` → `send(Hello, code)` → host `accept` and check code → host `send(Welcome, 1)` → client `link() == Connected`.

**Gameplay example.** The host opens a room and sees code `4Y2MB7`. The client types the host's IP, port 5555 and the code, and the lobby on both screens shows "connected".

**Advantages.** The game code does not change when the transport changes; the threading is in one place.
**Limitations.** The handshake is blocking for up to three seconds on the worker thread; the code is only a LAN access token, not a secure password.
**Why chosen.** The course's multiplayer requirement asks for a simple, reliable interface.

### 7.7 Summary of patterns

| Pattern | Kind | Main classes | Problem solved | Used by |
|---|---|---|---|---|
| Singleton | Creational | `SoundManager` | One sound system and buffers | `SoundEffectsObserver`, `Game` |
| Factory | Creational | `EntityFactory` | Creating entities with correct settings | `World`, `Game` |
| Strategy | Behavioural | `WeaponStrategy`, `BlasterWeapon`, `BombWeapon`, `LaserWeapon` | Swappable weapons | `Game` |
| Observer | Behavioural | `GameSubject`, `GameObserver`, `ScoreBoard`, `SoundEffectsObserver` | Score and sound react to events | `World` |
| Command | Behavioural | `PlayerCommand` and 5 subclasses | Player input as messages | `Game`, `NetworkSession` users |
| Facade | Structural | `NetworkSession` | Simple networking API | `Game` |

The State idea appears as the `GameState` enum (single-player and top-level screens) and the `MpScreen` enum (multiplayer screens). These are a state machine implemented with enumerations and `switch` statements. They are not the class-based GoF State pattern, and this report does not count them as that pattern.

## 8. UML diagrams

### 8.1 Class diagram (core model)

```mermaid
classDiagram
    class World {
      -EntityFactory& factory
      -GameSubject& subject
      -vector~unique_ptr~Entity~~ entities
      -vector~unique_ptr~Player~~ ships
      -vector~PlayerState~ players
      +newGame()
      +update()
      +fireBullet(int p)
      +fireLaser(int p)
      +detonateBomb(int p)
      +holdFire(int p, bool held)
      +writeSnapshot(Packet&)
      +readSnapshot(Packet&)
    }
    class PlayerState {
      +int lives
      +int bombs
      +int score
      +int timers[]
      +bool spectator
    }
    class Entity {
      <<abstract>>
      +float x, y, dx, dy, R, angle
      +int owner
      +update()
      +draw(RenderWindow&)
    }
    class Player
    class Asteroid
    class Bullet
    class Explosion
    class GiftItem {
      +PowerUpType type
      +bool mystery
    }
    class EntityFactory {
      +createPlayer(int)
      +createBigAsteroid(x,y)
      +createBullet(Player&)
      +createGift(x,y,type)
      +createMysteryBox(x,y)
    }
    class WeaponStrategy {
      <<interface>>
      +fire(World&)
      +name()
    }
    class BlasterWeapon
    class BombWeapon
    class LaserWeapon
    class GameSubject {
      +registerObserver(GameObserver*)
      +notifyObservers(GameEvent, int)
    }
    class GameObserver {
      <<interface>>
      +onGameEvent(GameEvent, int)
    }
    class ScoreBoard
    class SoundEffectsObserver
    class SoundManager {
      +instance()$
      +load(name, path)
      +play(name)
    }
    class PlayerCommand {
      <<abstract>>
      +apply(World&, int)
      +write(Packet&)
    }
    class NetworkSession {
      +hostRoom(port)
      +joinRoom(ip, port, code)
      +send(Packet)
      +poll(Packet&)
      +leave()
    }
    World *-- Player
    World *-- PlayerState
    World *-- Entity
    Entity <|-- Player
    Entity <|-- Asteroid
    Entity <|-- Bullet
    Entity <|-- Explosion
    Entity <|-- GiftItem
    World ..> EntityFactory : creates via
    WeaponStrategy <|.. BlasterWeapon
    WeaponStrategy <|.. BombWeapon
    WeaponStrategy <|.. LaserWeapon
    GameSubject o--> GameObserver
    GameObserver <|.. ScoreBoard
    GameObserver <|.. SoundEffectsObserver
    SoundEffectsObserver ..> SoundManager
    PlayerCommand <|-- RotateCommand
    PlayerCommand <|-- ThrustCommand
    PlayerCommand <|-- ReverseCommand
    PlayerCommand <|-- FireCommand
    PlayerCommand <|-- HoldFireCommand
    PlayerCommand ..> World : applies to
    NetworkSession ..> PlayerCommand : carries
```

### 8.2 Sequence diagram (multiplayer: host and client)

```mermaid
sequenceDiagram
    participant C as Client Game
    participant CN as Client NetworkSession
    participant HN as Host NetworkSession
    participant H as Host Game + World
    C->>CN: joinRoom(ip, 5555, code)
    CN->>HN: TCP connect, Hello(code)
    HN-->>CN: Welcome(player 2)
    C->>CN: send Ready
    CN->>HN: Ready
    H->>HN: send Start (host presses Enter)
    HN-->>CN: Start
    loop every frame
        C->>CN: Input(commands from keys)
        CN->>HN: Input
        HN->>H: poll -> readCommands -> apply to player 2
        H->>H: world.update()
        H->>HN: Snapshot(world.writeSnapshot)
        HN-->>CN: Snapshot
        CN->>C: poll -> world.readSnapshot
    end
    C->>CN: leave()
    CN->>HN: connection closed
    HN->>H: otherPlayerConnected = false -> Disconnected screen
```

### 8.3 Sequence diagram (single-player shot)

```mermaid
sequenceDiagram
    participant K as Keyboard
    participant G as Game
    participant S as WeaponStrategy
    participant W as World
    participant O as GameSubject
    participant SB as ScoreBoard
    participant SE as SoundEffectsObserver
    K->>G: Space pressed
    G->>S: activeWeapon()->fire(world)
    S->>W: fireBullet(0)
    W->>O: notifyObservers(BulletFired)
    O->>SE: onGameEvent(BulletFired)
    SE->>SE: SoundManager::play("shoot")
    Note over W: bullet hits asteroid later
    W->>O: notifyObservers(AsteroidDestroyed, 20)
    O->>SB: onGameEvent -> score += 20
```

## 9. Gameplay mechanics

### 9.1 Controls

| Key | Action |
|---|---|
| Left / Right | Turn the ship |
| Up | Forward thrust |
| Down | Reverse thrust (move backward, weaker than forward) |
| Space | Fire the current weapon; hold it with Rapid Fire |
| 1 / 2 | Blaster / Bomb (with Space, the bomb uses one bomb) |
| Esc | Pause (in multiplayer only the host can pause; the client's Esc leaves the match) |
| M (paused) | Main menu |
| Enter / Esc | Menus, lobbies, game over |

### 9.2 Levels and difficulty

A level starts with `min(3 + 2 × level, 20)` large asteroids placed away from the ships. A level ends when no asteroid is left; the team then receives one bomb (up to five per player). Every fifth level (5, 10, 15, …) starts with one golden Mystery Box. From level 3, a random power-up may fall from the top of the screen.

### 9.3 Scoring

| Event | Points |
|---|---|
| Large asteroid destroyed | 20 |
| Small asteroid destroyed | 50 |
| Double Score active | points doubled for the player who holds it |

The team score is the sum of both players' scores. In single-player the team score is the player's score.

### 9.4 Power-ups

Power-ups fall from destroyed asteroids. Each one is visible as a coloured icon with a different shape and a pulsing ring. An uncollected power-up disappears after 12 seconds and blinks during its last 3 seconds. A minimum of 2 seconds separates two drops, and at most 3 power-ups are on screen at once. The drop chance is `10 + 2 × level` percent, capped at 30 percent.

| Power-up | Effect | Duration | Unlock level |
|---|---|---|---|
| Extra Life | +1 life (max 5) | instant | 3 |
| Shield | Hits do not cost a life | 10 s | 1 |
| Double Shot | Two bullets side by side | 15 s | 2 |
| Triple Shot | Three bullets in a fan | 10 s | 3 |
| Rapid Fire | Holding Space repeats shots | 10 s | 2 |
| Extra Bomb | +1 bomb (max 5) | instant | 1 |
| Double Score | Points doubled | 15 s | 1 |
| Slow Motion | Asteroids move at half speed | 6 s | 2 |
| Speed Boost | Higher speed limit (22 instead of 15) | 10 s | 3 |
| Laser | Instant beam that destroys asteroids on its line | 8 s | 4 |

Rules that prevent game-breaking combinations: picking a timed power-up again only refreshes its timer to the full duration (no stacking beyond that); Double Shot, Triple Shot and Laser replace each other; lives and bombs are capped.

### 9.5 Mystery Box

The Mystery Box is a gold square with a white border. It appears at the start of levels 5, 10, 15 and so on, and falls like a power-up. When a ship touches it, the game chooses one of the ten power-ups at random and applies it to that player. The HUD shows the result for two seconds.

### 9.6 Lives, game over and restart

A player starts with 3 lives. A collision with an asteroid costs one life, and the ship respawns at its start position. When a player has no lives left, that player becomes a spectator: the ship stops playing and cannot fire. The game ends when every player is a spectator. Game over shows the score and the level reached. Enter starts a new game (single-player: back to the menu; host: a new round for both players).

## 10. Multiplayer networking

### 10.1 Roles

- **Host** (player 1, cyan ship): creates the room, runs the authoritative simulation (`World`), applies its own and the client's commands, and sends a snapshot every frame.
- **Client** (player 2, orange ship): sends its keys as commands every frame and draws the snapshots it receives. It does not simulate the world.

### 10.2 Protocol

Every packet is an `sf::Packet`. The first byte is the message type (`net::MsgType`):

| Type | Value | Direction | Content |
|---|---|---|---|
| Hello | 1 | client → host | room code |
| Welcome | 2 | host → client | player index (1) |
| Reject | 3 | host → client | reason text (wrong code, room full, invalid request) |
| Ready | 4 | client → host | ready flag |
| Start | 5 | host → client | round starts |
| Input | 6 | client → host | count and commands |
| Snapshot | 7 | host → client | full world state (`World::writeSnapshot`) |
| Ping / Pong | 8 / 9 | both | latency measurement |
| Leave | 10 | either | leaving the room |
| Pause | 11 | host → client | paused flag |

Timeouts: a ping every 1 second; if no packet arrives for 5 seconds the connection is treated as lost. Packets are always sent completely (blocking send on the worker thread), which avoids partial packets.

### 10.3 Room codes

A room code has six characters from the alphabet `ABCDEFGHJKLMNPQRSTUVWXYZ23456789`, which excludes 0, O, 1 and I to avoid confusion when reading the code aloud. It is generated with a random number generator seeded from `std::random_device`. For LAN play the code is a handshake check, not a security feature. An internet room code, which needs a relay server, is not implemented (§14).

### 10.4 Synchronisation

- The snapshot contains: the level, the game-over flag, the players (lives, bombs, score, spectator flag, power-up timers and last pick-up), the ships (position, angle, velocity, thrust and reverse flags), and every live entity (kind, position, angle, velocity, radius, owner, subtype, age).
- The client rebuilds its entities from the snapshot with `EntityFactory`, so the sprites are the same as on the host.
- Shooting, scoring, collisions, power-ups and the Mystery Box are decided only by the host. The client therefore cannot cause a duplicate reward or a duplicate hit.
- Friendly fire is disabled: bullets only collide with asteroids, and ships never collide with each other.

### 10.5 Connection failures

| Situation | Behaviour |
|---|---|
| Wrong room code | Host sends "Wrong room code."; client shows it on the join form |
| Room full | Third connection receives "The room is full (2 players)." |
| Invalid code format or IP address | Refused on the client before any connection |
| Host not reachable | Client shows "Could not reach the host at ip:port..." |
| Client leaves | Host shows "Player 2 disconnected" and waits; the room stays open |
| No data for 5 s | Connection closed, "Connection timed out" shown |
| Latency | Shown on the connection status line, in milliseconds |

### 10.6 Internet play (not deployed)

The planned internet design uses a small relay server. The host and client both connect outward to the relay, which pairs them by room code and forwards the bytes between them. The host would then need no open port. The relay has **not** been written as a deployed service, and no hosting account was available to deploy it, so internet play is not available in this release. §14 lists what is needed.

## 11. Testing methodology and results

The tests are grouped in four levels, and each result is recorded as PASS, FAIL or NOT TESTED.

| Level | Tool | What it covers |
|---|---|---|
| Logic tests | `tests/GameTests.cpp` through `tests/run_tests.ps1` | rules, physics, patterns, sound mapping, Game menus and pause, power-ups, Mystery Box, lives, game over, restart, stress, multiplayer rules, commands, room codes, real sockets on 127.0.0.1 |
| UI smoke test | `tests/ui_smoke.ps1` | real window: menu, start, pause freeze, resume, M to menu, Exit |
| Gameplay UI test | `tests/ui_gameplay.ps1` | real window: HUD text read by OCR, level banner pixels, rotation pixels, bomb and level change |
| Two-instance multiplayer test | `tests/ui_multiplayer.ps1` | two real game windows on one PC: connect, ready, start, shared team score, shooting, pause on client, disconnect |

### 11.1 Results (final run before this report)

| Suite | Build | Result |
|---|---|---|
| Logic tests (78 cases) | Debug x64, branch `multiplayer-mvp` | **78 PASS, 0 FAIL** |
| UI smoke (7 checks) | Debug x64 | **7 PASS, 0 FAIL** |
| UI smoke (7 checks) | Release x64 package, started from `C:\` | **7 PASS, 0 FAIL** |
| Gameplay UI (8 checks) | Debug x64 | **8 PASS, 0 FAIL** |
| Two-instance multiplayer (7 checks) | Debug x64, 127.0.0.1 | **7 PASS, 0 FAIL** (one earlier run failed because of a stale process; see TestReport) |
| Two-instance multiplayer | Release x64 package | **Not run to a pass**: Windows Firewall shows a prompt for the new exe path and blocks the host; a firewall rule for that path is needed |

The 78 logic cases cover resources, the four course patterns, physics, world rules, bombs and levels, sound, Game menus, pause and input, the HUD, the power-ups, the Mystery Box, multiplayer rules and commands, real-socket networking, and two stress tests. Stress results in the final run: 60 random games of 3000 frames each (21,822 shots, 396 bombs, 392 level changes, 5,567 ship hits), with invariants checked every frame, and 200 start, pause and restart cycles. The Debug CRT leak check at exit reported no leaked blocks. Detailed results are in [TestReport.md](TestReport.md).

## 12. Installation and running

### 12.1 Players (portable package)

1. Download `Asteroids-FinalProject-Release-x64.zip` from the GitHub Release.
2. Extract the whole folder. Keep the DLL files next to the exe.
3. Double-click `ChessForRealThisTime.exe`. Windows 10 or 11, 64-bit. No Visual Studio is needed.

### 12.2 Two players on one network (LAN)

1. Both computers must be on the same network (for example the same Wi-Fi).
2. The **host** chooses *Multiplayer Co-op → Create Room*. The screen shows the room code, the host's IP address and port 5555.
3. The host allows the Windows Firewall prompt for the game the first time (private network).
4. The **player 2** chooses *Multiplayer Co-op → Join Room*, types the host's IP, the port 5555 and the room code, and presses Enter.
5. Player 2 presses Enter to be Ready. The host presses Enter to start.

### 12.3 Build from source

1. Run `powershell -ExecutionPolicy Bypass -File tools\get_sfml.ps1` once (downloads the SFML 3.0.2 DLLs into `sfml-bin\`).
2. Open `ChessForRealThisTime.sln` in Visual Studio 2022 or later, select Debug or Release | x64, and build.
3. To create the portable package: `powershell -ExecutionPolicy Bypass -File tools\package.ps1`.

## 13. Known limitations

1. **No internet play.** The relay server is not deployed. Online rooms without an IP address are not available. LAN and direct-IP play are the supported modes.
2. **Windows only.** The game uses Windows APIs (clipboard, folder handling) and MSVC. Only the x64 configurations were built and tested; the Win32 configurations were not.
3. **Firewall.** The first time the host listens, Windows asks whether to allow the program. Each new exe path needs its own allow decision.
4. **Latency.** The client has no prediction, so its ship responds after one round trip. On a LAN this is small; over the internet it would be noticeable.
5. **Snapshot size.** Every frame sends the full world. This is fine for a LAN and 20 asteroids, but it does not scale to many players.
6. **Security.** The room code is a handshake check, not a password. Traffic is not encrypted.
7. **Audio.** The tests show that the device accepts and plays the sounds. Nobody has listened to the output to confirm what is heard.
8. **OCR tests.** The UI tests read the screen with OCR. OCR can misread characters, so a few checks use pixel counts or tolerant patterns. A failing run should be repeated before it is treated as a bug.
9. **Visual check.** Screenshots are included, but the final art has not been reviewed by a designer.
10. **Team credits.** The names appear on the menu, About screen, README and this report. Older Git commits still contain the author trailer that the earlier attribution rules added; these were kept to preserve the Git history.

## 14. Internet deployment — status and requirements

Investigation in this project found: no deployment command-line tool (Cloudflare Wrangler, Fly.io, Railway, Heroku or Vercel) is installed, and no hosting credentials are configured on the development computer. Without a hosting account the relay cannot be deployed or tested across two real internet connections, so internet multiplayer is **not claimed** in this release.

To finish internet play, the following are required:
1. A hosting account with a public address (for example a small cloud VM or a platform such as Fly.io).
2. The relay program (a short server that pairs two connections by room code and forwards bytes between them). The design is described in §10.6.
3. A client option to connect to the relay address, and a host option to register its room with it.
4. A test with two computers on different networks (for example home Wi-Fi and a phone hotspot) that is recorded in the test report.

## 15. Conclusion

The project meets the course requirements. It uses all six design patterns in the source code, the game is playable alone and as a two-player LAN co-op, the rules and the networking are covered by automated tests, and the release package includes the required runtime files. The main limitation is that internet play is not deployed; the LAN mode is the verified multiplayer mode. The team learned how design patterns support a game whose parts grow over time: the power-ups, the weapons, the score and the sound all changed during development, and most of the change was local to one class.

## 16. References

1. Gamma, E., Helm, R., Johnson, R., Vlissides, J. *Design Patterns: Elements of Reusable Object-Oriented Software*. Addison-Wesley, 1994.
2. SFML Development Team. *SFML 3.0 documentation*. https://www.sfml-dev.org/documentation/3.0.2/
3. Microsoft. *MSBuild and Visual Studio C++ documentation*. https://learn.microsoft.com/cpp/
4. Microsoft. *Windows.Media.Ocr (OCR engine) API*. https://learn.microsoft.com/uwp/api/windows.media.ocr
5. Course material: Software Design Patterns lectures (Factory, Singleton, Strategy, Observer, Decorator).

## 17. Expected discussion questions and answers

1. **What problem does the Singleton solve here?** One audio system must own every loaded buffer; a second instance would load the files twice and could free a buffer that a playing sound uses.
2. **How is the Singleton implemented?** `SoundManager::instance()` returns a function-local static. The copy constructor and assignment are deleted.
3. **Is a Singleton a global variable?** It is a controlled global: one instance, created on first use, with a single access point. Tests can still reach it.
4. **What is a Factory and why use one?** A class or method that creates objects by intent, hiding sprites and radii.
5. **Which classes are created by the factory?** Players, big and small asteroids, bullets, explosions, power-ups, the Mystery Box, and the sprite choices for ships.
6. **Why does `World` not call `new`?** So creation details stay in `EntityFactory`; `World` only decides when to create.
7. **What is the Strategy pattern in this game?** The weapon is a `WeaponStrategy` pointer; Blaster, Bomb and Laser implement `fire`.
8. **How does the weapon change at run time?** Keys 1 and 2 change the pointer; `activeWeapon()` returns the Laser while its power-up is active.
9. **Why is Strategy better than a switch on the weapon type?** A new weapon is a new class; `Game` does not change.
10. **What is the Observer pattern here?** `GameSubject` notifies `ScoreBoard` and `SoundEffectsObserver` of game events.
11. **Why does `World` not update the score directly?** It would mix rules with presentation. The score is updated by an observer, although the per-player score is also stored in `World` for multiplayer.
12. **What is the weakness of the Observer's `int` value?** It cannot say which player scored; the owner is stored in the entity and in `PlayerState`.
13. **How can a new observer be added?** Create a class that implements `GameObserver` and register it with `registerObserver`.
14. **What is the Command pattern?** A player action as an object, which can be serialised, sent and applied later.
15. **Which commands exist?** Rotate, Thrust, Reverse, Fire and HoldFire.
16. **Why send commands instead of the ship's position?** The host decides the movement; the client only states what its keys are doing, which prevents cheating by the client.
17. **How does the host handle bad input?** `readCommands` rejects more than 64 commands and unknown kinds.
18. **What is the Facade pattern here?** `NetworkSession`, which hides the listener, sockets, worker thread, handshake and queues.
19. **Why use a worker thread?** So that rendering never waits for the network.
20. **How does the room code work?** Six characters from a 32-character alphabet; the host generates it and the client must send it correctly.
21. **How many players can join a room?** Two; a third connection is refused with a message.
22. **What happens when the client leaves?** The host shows "Player 2 disconnected" and keeps the room open.
23. **How is a lost connection detected?** Socket status Disconnected, or no packet for 5 seconds.
24. **How is latency measured?** A ping every second; the pong time is the latency.
25. **What does the snapshot contain?** The level, the players, the ships and the live entities.
26. **Why is the client not a simulation?** One authority avoids two different game states; the host decides all rewards.
27. **Can a player score twice from one asteroid?** No: the asteroid's life flag is cleared on the first hit, and only the host decides.
28. **Is there friendly fire?** No; bullets only hit asteroids and ships never collide.
29. **What is a spectator?** A player with no lives left; the ship stops and the other player continues.
30. **When does the game end in multiplayer?** When both players are spectators.
31. **How is the Mystery Box made to appear once per milestone?** `startLevel` adds one box when the level is a multiple of 5.
32. **Why do power-ups belong to the collector?** `World` stores timers per player and applies the pick-up to the ship that touched the item.
33. **What stops a player from stacking power-ups?** Timers refresh to their full duration; weapon modes replace each other; lives and bombs are capped.
34. **How does the drop rate depend on the level?** It is `10 + 2 × level` percent, capped at 30.
35. **Why is there a minimum gap between drops?** So power-ups are spaced out and the screen is not flooded.
36. **What is the difference between Singleton and a static class?** A Singleton is an object that can have state, be passed around and later replaced; a static class has only static members.
37. **Which pattern would you add next for more power-ups?** A Decorator could wrap the ship with effects; the course's Decorator material is the reference. It was not used because timers were simpler.
38. **How did you test the patterns?** Tests check the observer lists, the factory output, the weapon names and actions, and the sound names started.
39. **How did you test the network without two computers?** Two `NetworkSession` objects on 127.0.0.1 in the test program, plus the two-instance UI test.
40. **What is not finished?** Internet play through a relay, and audible verification of the sound. Both are listed as limitations.

---

## Appendix A. Screenshots

![Main menu](screenshots/01-main-menu.png)

*Figure 1. Main menu.*

![Single-player HUD](screenshots/02-single-player-hud.png)

*Figure 2. Single-player game: score, level, bombs, lives and current weapon.*

![Pause](screenshots/03-pause.png)

*Figure 3. Pause screen.*

![How to Play](screenshots/04-how-to-play.png)

*Figure 4. How to Play screen.*

![About Project](screenshots/05-about.png)

*Figure 5. About Project screen with the team credits.*

## Appendix B. Source file map

See §6.1. The complete test list is in [TestReport.md](TestReport.md).
