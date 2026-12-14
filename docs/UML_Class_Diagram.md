# ASTEROIDS — Full UML Class Diagram

Team: Fathy Ahmed (192200211), Abdullah Reda (192200212), Ahmed Ragab (192200247), Mohamed Mohsen (192200233)
Course: SET412 — Software Design Patterns, Egyptian Chinese University

This page shows every game class in the source (`ChessForRealThisTime/*.h`, `*.cpp`) and how each class relates to the others. The relationship types follow standard UML notation. Test helpers (`tests/`) and the resource-loading helpers (`Assets.h`) are left out on purpose.

## Class diagram

Static image (for viewers that do not render Mermaid): ![Full UML class diagram](diagrams/v1.1/full-class-diagram.png)


```mermaid
classDiagram
    direction TB

    %% ---------- Entities (Entities.h) ----------
    class Animation {
        +float Frame
        +float speed
        +vector~IntRect~ frames
        +update()
    }
    class Entity {
        <<abstract>>
        +float x, y, dx, dy, R, angle
        +bool life
        +int owner
        +float speedScale
        +EntityKind kind
        +update()*
        +draw(RenderWindow&) const
    }
    class Asteroid {
        +update()
    }
    class GiftItem {
        +PowerUpType type
        +bool mystery
        +int age
        +update()
        +draw(RenderWindow&) const
    }
    class Bullet {
        +bool homing
        +float scale
        +update()
        +draw(RenderWindow&) const
    }
    class Explosion {
        +float age
        +bool shipBlast
        +update()
        +draw(RenderWindow&) const
    }
    class Player {
        +bool thrust
        +bool reverse
        +bool speedBoost
        +int index
        +bool active
        +update()
        +draw(RenderWindow&) const
    }

    %% ---------- Factory (EntityFactory.h) ----------
    class SpriteSet {
        <<struct>>
        +Animation* rock
        +Animation* ship
        +Animation* bullet
    }
    class EntityFactory {
        -SpriteSet sprites
        +createPlayer(int) unique_ptr~Player~
        +createBigAsteroid(x, y) unique_ptr~Entity~
        +createSmallAsteroid(x, y) unique_ptr~Entity~
        +createBullet(Player) unique_ptr~Entity~
        +createExplosion(x, y, shipBlast) unique_ptr~Entity~
        +createGift(x, y, PowerUpType) unique_ptr~Entity~
        +createMysteryBox(x, y) unique_ptr~Entity~
        +shipAnimation(bool) Animation*
    }

    %% ---------- World (World.h) ----------
    class PlayerState {
        <<struct>>
        +int lives
        +int bombs
        +int score
        +int timers[]
        +bool spectator
        +int shotMode
    }
    class World {
        -int playerCount
        -int level
        -bool gameOver
        +newGame()
        +update()
        +draw(RenderWindow&) const
        +fireBullet(int)
        +fireLaser(int)
        +detonateBomb(int) bool
        +holdFire(int, bool)
        +writeSnapshot(Packet&) const
        +readSnapshot(Packet&) bool
    }

    %% ---------- Strategy (Weapons.h) ----------
    class WeaponStrategy {
        <<interface>>
        +fire(World&) const*
        +name() const* string
    }
    class BlasterWeapon {
        +fire(World&) const
        +name() const
    }
    class BombWeapon {
        +fire(World&) const
        +name() const
    }
    class LaserWeapon {
        +fire(World&) const
        +name() const
    }

    %% ---------- Observer (Observer.h, ScoreBoard.h, SoundManager.h) ----------
    class GameObserver {
        <<interface>>
        +onGameEvent(GameEvent, int)*
    }
    class GameSubject {
        -vector~GameObserver*~ observers
        +registerObserver(GameObserver*)
        +removeObserver(GameObserver*)
        +notifyObservers(GameEvent, int)
    }
    class ScoreBoard {
        -int score
        +onGameEvent(GameEvent, int)
        +getScore() int
        +reset()
    }
    class SoundEffectsObserver {
        +onGameEvent(GameEvent, int)
    }

    %% ---------- Singleton (SoundManager.h) ----------
    class SoundManager {
        <<singleton>>
        -map buffers
        -vector playing
        +instance()$ SoundManager&
        +load(name, path) bool
        +play(name)
        +has(name) bool
        +playingVoices() int
        +enabled$ bool
    }
    class SoundBuffer {
        <<SFML>>
    }
    class Sound {
        <<SFML>>
    }

    %% ---------- Command (Commands.h) ----------
    class PlayerCommand {
        <<abstract>>
        +kind() Kind*
        +argument() int32*
        +apply(World&, int)*
        +write(Packet&) const
        +read(Packet&)$ unique_ptr
    }
    class RotateCommand {
        +apply(World&, int)
    }
    class ThrustCommand {
        +apply(World&, int)
    }
    class ReverseCommand {
        +apply(World&, int)
    }
    class FireCommand {
        +apply(World&, int)
    }
    class HoldFireCommand {
        +apply(World&, int)
    }

    %% ---------- Facade (Network.h) ----------
    class NetworkSession {
        +hostRoom(port) bool
        +joinRoom(ip, port, code) bool
        +send(Packet)
        +poll(Packet&) bool
        +leave()
        +link() Link
        +role() Role
        +latencyMs() int
        -workerLoop()
    }
    class TcpListener {
        <<SFML>>
    }
    class TcpSocket {
        <<SFML>>
    }
    class WorkerThread {
        <<std::thread>>
    }

    %% ---------- Presentation (Game.h) ----------
    class Game {
        -RenderWindow& window
        -EntityFactory factory
        -GameSubject subject
        -ScoreBoard scoreBoard
        -SoundEffectsObserver sfx
        -World world
        -WeaponStrategy* weapon
        -NetworkSession net
        +run()
        +autoHost(codeFile)
        +autoJoin(ip, port, code)
    }

    %% ===================== RELATIONSHIPS =====================

    %% Inheritance (is-a)
    Entity <|-- Asteroid
    Entity <|-- GiftItem
    Entity <|-- Bullet
    Entity <|-- Explosion
    Entity <|-- Player
    GameObserver <|-- ScoreBoard
    GameObserver <|-- SoundEffectsObserver
    PlayerCommand <|-- RotateCommand
    PlayerCommand <|-- ThrustCommand
    PlayerCommand <|-- ReverseCommand
    PlayerCommand <|-- FireCommand
    PlayerCommand <|-- HoldFireCommand

    %% Realization (class implements interface)
    BlasterWeapon ..|> WeaponStrategy
    BombWeapon ..|> WeaponStrategy
    LaserWeapon ..|> WeaponStrategy

    %% Composition (owns, lifetime tied to owner)
    Animation *-- "1" Sprite
    EntityFactory *-- "1" SpriteSet
    World *-- "0..*" Entity : entities
    World *-- "1..2" Player : ships
    World *-- "1..2" PlayerState : players
    SoundManager *-- "0..*" SoundBuffer : buffers
    SoundManager *-- "0..*" Sound : playing
    NetworkSession *-- "1" TcpListener
    NetworkSession *-- "1" TcpSocket
    NetworkSession *-- "1" WorkerThread
    Game *-- "1" World : world
    Game *-- "1" EntityFactory : factory
    Game *-- "1" GameSubject : subject
    Game *-- "1" ScoreBoard : scoreBoard
    Game *-- "1" SoundEffectsObserver : sfx
    Game *-- "1" NetworkSession : net
    Game *-- "1" BlasterWeapon : blaster
    Game *-- "1" BombWeapon : bomb
    Game *-- "1" LaserWeapon : laser

    %% Aggregation (has, lifetime independent)
    GameSubject o-- "0..*" GameObserver : observers
    SpriteSet o-- "*" Animation : pointers

    %% Association (uses / refers to, non-owning)
    Entity --> "0..1" Animation : anim
    EntityFactory --> "1" Animation : shared sprites
    World --> "1" EntityFactory : factory
    World --> "1" GameSubject : subject
    Game --> "1" WeaponStrategy : weapon (selected)

    %% Dependency (uses in a method, no member)
    EntityFactory ..> Asteroid : creates
    EntityFactory ..> Bullet : creates
    EntityFactory ..> Explosion : creates
    EntityFactory ..> GiftItem : creates
    EntityFactory ..> Player : creates
    WeaponStrategy ..> World : fire(World&)
    PlayerCommand ..> World : apply(World&)
    SoundEffectsObserver ..> SoundManager : instance()
    NetworkSession ..> PlayerCommand : carries (Packet)
    Game ..> PlayerCommand : builds
    Game ..> NetworkSession : calls
```

## Relationship legend

| Symbol | Name | Meaning | Example in the code |
|---|---|---|---|
| `<\|--` | Inheritance | "is a" | `Asteroid : public Entity` |
| `..\|>` | Realization | class implements an interface | `BlasterWeapon : public WeaponStrategy` |
| `*--` | Composition | part that cannot exist without its owner | `World` owns `entities` and `ships` (`unique_ptr`) |
| `o--` | Aggregation | group that does not own its members | `GameSubject` keeps `GameObserver*` pointers |
| `-->` | Association | one class keeps a reference or pointer to another | `Game::weapon` is a `WeaponStrategy*`; `World::factory` is `EntityFactory&` |
| `..>` | Dependency | a class uses another in a method only | `PlayerCommand::apply(World&, int)` |

## Relationship catalogue (where to look in the code)

| From | To | Type | Source |
|---|---|---|---|
| Asteroid, GiftItem, Bullet, Explosion, Player | Entity | inheritance | `Entities.h` |
| ScoreBoard, SoundEffectsObserver | GameObserver | inheritance (implements) | `ScoreBoard.h`, `SoundManager.h` |
| RotateCommand, ThrustCommand, ReverseCommand, FireCommand, HoldFireCommand | PlayerCommand | inheritance | `Commands.h` |
| BlasterWeapon, BombWeapon, LaserWeapon | WeaponStrategy | realization | `Weapons.h` |
| Entity | Animation | association (`Animation* anim`, not owned) | `Entities.h` |
| Animation | Sprite (SFML) | composition (`unique_ptr<Sprite>`) | `Entities.h` |
| EntityFactory | SpriteSet | composition | `EntityFactory.h` |
| EntityFactory | Asteroid, Bullet, Explosion, GiftItem, Player | dependency (creates them) | `EntityFactory.h` |
| World | Entity | composition (`entities`, `unique_ptr`) | `World.h` |
| World | Player | composition (`ships`, `unique_ptr`) | `World.h` |
| World | PlayerState | composition (`players`, `vector`) | `World.h` |
| World | EntityFactory, GameSubject | association (references) | `World.h` |
| GameSubject | GameObserver | aggregation (`vector<GameObserver*>`) | `Observer.h` |
| WeaponStrategy | World | dependency (`fire(World&)`) | `Weapons.h` |
| PlayerCommand | World | dependency (`apply(World&, int)`) | `Commands.h` |
| SoundManager | SoundBuffer, Sound (SFML) | composition | `SoundManager.h` |
| SoundEffectsObserver | SoundManager | dependency (`SoundManager::instance()`) | `SoundManager.h` |
| NetworkSession | TcpListener, TcpSocket, thread | composition | `Network.h` |
| NetworkSession | PlayerCommand | dependency (packets carry commands) | `Network.cpp`, `Commands.h` |
| Game | World, EntityFactory, GameSubject, ScoreBoard, SoundEffectsObserver, NetworkSession, Blaster/Bomb/LaserWeapon | composition (members) | `Game.h` |
| Game | WeaponStrategy | association (`weapon` pointer) | `Game.h` |
| Game | PlayerCommand | dependency (builds command lists) | `Game.cpp` |

## Design-pattern mapping

- **Singleton:** `SoundManager` (static `instance()`).
- **Factory:** `EntityFactory` (creates the entity classes).
- **Strategy:** `WeaponStrategy` with `BlasterWeapon`, `BombWeapon`, `LaserWeapon`.
- **Observer:** `GameSubject` with `GameObserver`, implemented by `ScoreBoard` and `SoundEffectsObserver`.
- **Command:** `PlayerCommand` with its five subclasses.
- **Facade:** `NetworkSession`.

The state machines (`GameState`, `MpScreen`) are enumerations with `switch` statements, not classes, so they do not appear in this diagram.

