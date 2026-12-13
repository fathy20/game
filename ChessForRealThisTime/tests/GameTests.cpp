// Automated tests for Asteroids. They run without the keyboard and without
// the event loop: they call the same game methods that the loop calls.
// Run from the project folder (ChessForRealThisTime) so asset paths resolve.
// See tests/run_tests.ps1 for how this file is built and run.

#include "Game.h"
#include "ScoreBoard.h"
#include "SoundManager.h"
#include "Weapons.h"
#include "World.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <thread>
#ifdef _DEBUG
#include <crtdbg.h>   // heap checkpoints for leak checks (Debug CRT only)
#endif
#include <ctime>
#include <filesystem>
#include <functional>
#include <iostream>
#include <set>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// Test-only access to private state. The friend declarations are in World.h and Game.h.
struct WorldTestAccess
{
    static auto& entities(World& w) { return w.entities; }
    static auto& spawned(World& w) { return w.spawned; }
    static void setLevel(World& w, int l) { w.level = l; }
    static void setBombs(World& w, int b) { w.players[0].bombs = b; }
    static void setLives(World& w, int n) { w.players[0].lives = n; }
    static void setPlayerLives(World& w, int p, int n) { w.players[p].lives = n; }
    static void setGameOver(World& w, bool v) { w.gameOver = v; }
    static void startLevel(World& w) { w.startLevel(); }
};

struct GameTestAccess
{
    static GameState state(const Game& g) { return g.state; }
    static int menuIndex(const Game& g) { return g.menuIndex; }
    static int hintFrames(const Game& g) { return g.hintFrames; }
    static WeaponStrategy* weapon(const Game& g) { return g.weapon; }
    static const WeaponStrategy* blaster(const Game& g) { return &g.blaster; }
    static const WeaponStrategy* bomb(const Game& g) { return &g.bomb; }
    static World& world(Game& g) { return g.world; }
    static ScoreBoard& score(Game& g) { return g.scoreBoard; }
    static RenderWindow& window(Game& g) { return g.window; }
    static void menuKey(Game& g, Keyboard::Key k) { g.onMenuKey(k); }
    static void playKey(Game& g, Keyboard::Key k) { g.onPlayingKey(k); }
    static void pausedKey(Game& g, Keyboard::Key k) { g.onPausedKey(k); }
    static void update(Game& g) { g.update(); }
    static MpScreen mpScreen(const Game& g) { return g.mp; }
    static std::string mpMessage(const Game& g) { return g.mpMessage; }
    static void multiplayerKey(Game& g, Keyboard::Key k) { g.onMultiplayerKey(k, false); }
    static void setJoinCode(Game& g, const std::string& code) { g.joinCode = code; }
    static Game::HudText hud(const Game& g) { return g.buildHud(); }
    static int bannerFrames(const Game& g) { return g.bannerFrames; }
};

// ---------------------------------------------------------------- harness

struct Skip { std::string why; };   // thrown when a test cannot run here

static int g_checksFailed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            ++g_checksFailed;                                                    \
            std::cout << "      check failed (line " << __LINE__ << "): " #cond "\n"; \
        }                                                                        \
    } while (0)

#define REQUIRE_SOUND(name)                                                      \
    do {                                                                         \
        if (!SoundManager::instance().has(name))                                 \
            throw Skip{"sound '" name "' not loaded (no audio device or file missing)"}; \
    } while (0)

// ---------------------------------------------------------------- fixtures

struct Recorder : GameObserver
{
    std::vector<std::pair<GameEvent, int>> events;

    void onGameEvent(GameEvent e, int v) override { events.push_back({ e, v }); }

    int count(GameEvent e) const
    {
        int n = 0;
        for (auto& ev : events) if (ev.first == e) ++n;
        return n;
    }
};

// Textures, animations and the factory, built the same way Game builds them.
struct Assets
{
    Texture ship, background, explosion, rock, bullet, rockSmall, shipExplosion;
    std::unique_ptr<Animation> aExplosion, aRock, aRockSmall, aBullet, aShip, aShipThrust, aShipExplosion;
    std::unique_ptr<EntityFactory> factory;
    bool loaded = true;

    Assets()
    {
        loaded &= ship.loadFromFile("images/spaceship.png");
        loaded &= background.loadFromFile("images/background.jpg");
        loaded &= explosion.loadFromFile("images/explosions/type_C.png");
        loaded &= rock.loadFromFile("images/rock.png");
        loaded &= bullet.loadFromFile("images/fire_blue.png");
        loaded &= rockSmall.loadFromFile("images/rock_small.png");
        loaded &= shipExplosion.loadFromFile("images/explosions/type_B.png");

        aExplosion = std::make_unique<Animation>(explosion, 0, 0, 256, 256, 48, 0.5f);
        aRock = std::make_unique<Animation>(rock, 0, 0, 64, 64, 16, 0.2f);
        aRockSmall = std::make_unique<Animation>(rockSmall, 0, 0, 64, 64, 16, 0.2f);
        aBullet = std::make_unique<Animation>(bullet, 0, 0, 32, 64, 16, 0.8f);
        aShip = std::make_unique<Animation>(ship, 40, 0, 40, 40, 1, 0.f);
        aShipThrust = std::make_unique<Animation>(ship, 40, 40, 40, 40, 1, 0.f);
        aShipExplosion = std::make_unique<Animation>(shipExplosion, 0, 0, 192, 192, 64, 0.5f);

        factory = std::make_unique<EntityFactory>(SpriteSet{
            aRock.get(), aRockSmall.get(), aBullet.get(), aExplosion.get(),
            aShipExplosion.get(), aShip.get(), aShipThrust.get() });
    }
};

// A World wired to observers the same way Game wires them.
struct WorldFixture
{
    Assets assets;
    GameSubject subject;
    ScoreBoard board;
    Recorder rec;
    SoundEffectsObserver sfx;
    World world;

    WorldFixture() : world(*assets.factory, subject)
    {
        subject.registerObserver(&board);
        subject.registerObserver(&rec);
        subject.registerObserver(&sfx);
    }
};

static int countAlive(World& w, EntityKind k)
{
    int n = 0;
    for (auto& e : WorldTestAccess::entities(w))
        if (e->kind == k && e->life) ++n;
    return n;
}

static int countAliveRadius(World& w, EntityKind k, float radius)
{
    int n = 0;
    for (auto& e : WorldTestAccess::entities(w))
        if (e->kind == k && e->life && std::fabs(e->R - radius) < 0.01f) ++n;
    return n;
}

static void addEntity(World& w, std::unique_ptr<Entity> e)
{
    WorldTestAccess::entities(w).push_back(std::move(e));
}

static void clearWorld(World& w)
{
    WorldTestAccess::entities(w).clear();
    WorldTestAccess::spawned(w).clear();
}

// Runs updates until the level changes (a random spawn can delay a clear by a frame).
static void advanceUntilLevelChange(World& w, int from)
{
    for (int i = 0; i < 1000 && w.getLevel() == from; ++i) w.update();
}

struct GameFixture
{
    RenderWindow window{ VideoMode({ W, H }), "Asteroids tests" };
    Game game{ window };
    GameFixture() { window.setVisible(false); }
};

// ---------------------------------------------------------------- tests: resources

static void test_resources_exist_and_textures_load()
{
    const char* images[] = { "images/spaceship.png", "images/background.jpg", "images/rock.png",
                             "images/rock_small.png", "images/fire_blue.png",
                             "images/explosions/type_C.png", "images/explosions/type_B.png" };
    for (const char* p : images) CHECK(std::filesystem::exists(p));

    Assets a;
    CHECK(a.loaded);
}

static void test_resources_sounds_and_font()
{
    const char* sounds[] = { "sounds/shoot.wav", "sounds/hit.wav", "sounds/crash.wav",
                             "sounds/bomb.wav", "sounds/levelup.wav" };
    for (const char* p : sounds) CHECK(std::filesystem::exists(p));

    bool fontFound = std::filesystem::exists("C:/Windows/Fonts/arial.ttf") ||
                     std::filesystem::exists("fonts/arial.ttf");
    CHECK(fontFound);

    SoundBuffer probe;
    if (!probe.loadFromFile("sounds/shoot.wav"))
        throw Skip{"SoundBuffer could not load (no audio output device?)"};
}

// ---------------------------------------------------------------- tests: design patterns

static void test_singleton_single_instance()
{
    CHECK(&SoundManager::instance() == &SoundManager::instance());
    CHECK(!std::is_copy_constructible<SoundManager>::value);
    CHECK(!std::is_copy_assignable<SoundManager>::value);
}

static void test_observer_subject_notifies_and_unregisters()
{
    GameSubject subject;
    Recorder r1, r2;
    subject.registerObserver(&r1);
    subject.registerObserver(&r2);

    subject.notifyObservers(GameEvent::BulletFired);
    CHECK(r1.count(GameEvent::BulletFired) == 1);
    CHECK(r2.count(GameEvent::BulletFired) == 1);

    subject.removeObserver(&r1);
    subject.notifyObservers(GameEvent::ShipHit);
    CHECK(r1.events.size() == 1);
    CHECK(r2.count(GameEvent::ShipHit) == 1);
}

static void test_observer_scoreboard_counts_only_asteroid_kills()
{
    ScoreBoard b;
    b.onGameEvent(GameEvent::ShipHit, 999);
    b.onGameEvent(GameEvent::BulletFired, 5);
    b.onGameEvent(GameEvent::LevelUp, 50);
    CHECK(b.getScore() == 0);

    b.onGameEvent(GameEvent::AsteroidDestroyed, POINTS_BIG_ASTEROID);
    b.onGameEvent(GameEvent::AsteroidDestroyed, POINTS_SMALL_ASTEROID);
    CHECK(b.getScore() == POINTS_BIG_ASTEROID + POINTS_SMALL_ASTEROID);

    b.reset();
    CHECK(b.getScore() == 0);
}

static void test_factory_creates_configured_entities()
{
    Assets a;
    CHECK(a.loaded);
    EntityFactory& f = *a.factory;

    auto ship = f.createPlayer();
    CHECK(ship->kind == EntityKind::Player);
    CHECK(ship->x == W / 2.f - 60.f && ship->y == H / 2.f);   // player 1 starts left of centre
    CHECK(f.createPlayer(1)->x == W / 2.f + 60.f);            // player 2 starts right of centre
    CHECK(ship->R == SHIP_RADIUS);
    CHECK(ship->anim == a.aShip.get());

    auto big = f.createBigAsteroid(10.f, 20.f);
    CHECK(big->kind == EntityKind::Asteroid);
    CHECK(big->R == BIG_ASTEROID_RADIUS);
    CHECK(big->anim == a.aRock.get());

    auto smallRock = f.createSmallAsteroid(10.f, 20.f);   // not 'small': windows.h defines that as a macro
    CHECK(smallRock->R == SMALL_ASTEROID_RADIUS);
    CHECK(smallRock->anim == a.aRockSmall.get());

    ship->angle = 45.f;
    auto bullet = f.createBullet(*ship);
    CHECK(bullet->kind == EntityKind::Bullet);
    CHECK(bullet->x == ship->x && bullet->y == ship->y);
    CHECK(bullet->angle == 45.f);
    CHECK(bullet->anim == a.aBullet.get());

    CHECK(f.createExplosion(1, 2, true)->anim == a.aShipExplosion.get());
    CHECK(f.createExplosion(1, 2, false)->anim == a.aExplosion.get());
    CHECK(f.shipAnimation(true) == a.aShipThrust.get());
    CHECK(f.shipAnimation(false) == a.aShip.get());
}

static void test_strategy_weapons_fire_through_world()
{
    BlasterWeapon blasterName;
    BombWeapon bombName;
    const WeaponStrategy* strategies[] = { &blasterName, &bombName };
    CHECK(strategies[0]->name() == "Blaster");
    CHECK(strategies[1]->name() == "Bomb");

    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);

    BlasterWeapon blaster2;
    blaster2.fire(f.world);
    CHECK(WorldTestAccess::spawned(f.world).size() == 1);
    CHECK(f.rec.count(GameEvent::BulletFired) == 1);

    BombWeapon bomb2;
    bomb2.fire(f.world);   // bombs == START_BOMBS (1) after newGame
    CHECK(f.world.getBombs() == 0);
    CHECK(f.rec.count(GameEvent::BombDetonated) == 1);

    bomb2.fire(f.world);   // no bombs left: nothing happens
    CHECK(f.world.getBombs() == 0);
    CHECK(f.rec.count(GameEvent::BombDetonated) == 1);
}

// ---------------------------------------------------------------- tests: physics and collisions

static void test_physics_bullet_moves_along_angle_and_expires()
{
    Assets a;
    auto ship = a.factory->createPlayer();
    ship->x = 600.f;
    ship->y = 400.f;
    ship->angle = 0.f;

    auto b = a.factory->createBullet(*ship);
    b->update();
    CHECK(std::fabs(b->x - 606.f) < 1e-3f);
    CHECK(std::fabs(b->y - 400.f) < 1e-3f);
    CHECK(b->life);

    ship->x = W - 2.f;
    auto edge = a.factory->createBullet(*ship);
    edge->update();
    CHECK(!edge->life);
}

static void test_physics_asteroid_wraps_at_edge()
{
    Assets a;
    auto rock = a.factory->createBigAsteroid(W - 1.f, 100.f);
    rock->dx = 4.f;
    rock->dy = 0.f;
    rock->update();
    CHECK(rock->x == 0.f);
    CHECK(std::fabs(rock->y - 100.f) < 1e-3f);
}

static void test_physics_ship_thrust_drag_and_speed_cap()
{
    Assets a;
    auto ship = a.factory->createPlayer();
    ship->angle = 0.f;
    ship->thrust = true;
    ship->update();
    CHECK(std::fabs(ship->dx - 0.2f) < 1e-4f);

    ship->thrust = false;
    ship->dx = 10.f;
    ship->dy = 0.f;
    ship->update();
    CHECK(std::fabs(ship->dx - 9.9f) < 1e-3f);   // drag 0.99 per frame

    ship->dx = 100.f;
    ship->update();
    CHECK(std::fabs(ship->dx - 15.f) < 1e-3f);   // clamped to max speed 15
}

static void test_physics_reverse_thrust_moves_backward()
{
    Assets a;
    auto ship = a.factory->createPlayer();
    ship->angle = 0.f;            // nose points right
    ship->reverse = true;
    ship->update();
    CHECK(std::fabs(ship->dx + 0.12f) < 1e-4f);   // pushed left, opposite the nose
    CHECK(std::fabs(ship->dy) < 1e-4f);

    ship->reverse = false;
    ship->angle = 90.f;           // nose points down
    ship->dx = 0.f;
    ship->dy = 0.f;
    ship->reverse = true;
    ship->update();
    CHECK(ship->dy < 0.f);        // reverse from a downward nose pushes up
}

static void test_physics_collision_boundary()
{
    Assets a;
    auto rock = a.factory->createBigAsteroid(500.f, 500.f);  // R = 25
    auto shot = a.factory->createBullet(*a.factory->createPlayer());  // R = 10
    shot->x = 500.f + 34.f;   // 34 < 25 + 10
    shot->y = 500.f;
    CHECK(isCollide(*rock, *shot));
    shot->x = 500.f + 36.f;   // 36 > 35
    CHECK(!isCollide(*rock, *shot));
}

// ---------------------------------------------------------------- tests: world rules

static void test_world_new_game_setup()
{
    WorldFixture f;
    f.world.newGame();
    CHECK(f.world.getLevel() == 1);
    CHECK(f.world.getBombs() == START_BOMBS);
    CHECK(countAlive(f.world, EntityKind::Asteroid) == 5);   // 3 + 2 * level 1

    Player& ship = f.world.getShip();
    for (auto& e : WorldTestAccess::entities(f.world))
    {
        if (e->kind != EntityKind::Asteroid) continue;
        bool tooClose = std::fabs(e->x - ship.x) < 200.f && std::fabs(e->y - ship.y) < 200.f;
        CHECK(!tooClose);
    }
    CHECK(f.rec.count(GameEvent::LevelUp) == 0);   // level 1 is not announced
}

static void test_world_bullet_destroys_big_asteroid_scores_and_splits()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);

    addEntity(f.world, f.assets.factory->createBigAsteroid(300.f, 300.f));
    auto shot = f.assets.factory->createBullet(f.world.getShip());
    shot->x = 294.f;   // moves to 300 on the update, on top of the asteroid
    shot->y = 300.f;
    addEntity(f.world, std::move(shot));

    f.world.update();

    CHECK(f.board.getScore() == POINTS_BIG_ASTEROID);
    CHECK(f.rec.count(GameEvent::AsteroidDestroyed) == 1);
    CHECK(countAliveRadius(f.world, EntityKind::Asteroid, BIG_ASTEROID_RADIUS) == 0);
    CHECK(countAliveRadius(f.world, EntityKind::Asteroid, SMALL_ASTEROID_RADIUS) == 2);
    CHECK(countAlive(f.world, EntityKind::Bullet) == 0);
}

static void test_world_bomb_inventory_and_detonation()
{
    WorldFixture f;
    f.world.newGame();
    int asteroids = countAlive(f.world, EntityKind::Asteroid);
    int expectedPoints = 0;
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Asteroid)
            expectedPoints += (e->R > SMALL_ASTEROID_RADIUS) ? POINTS_BIG_ASTEROID : POINTS_SMALL_ASTEROID;

    CHECK(f.world.getBombs() == 1);
    CHECK(f.world.detonateBomb());
    CHECK(f.world.getBombs() == 0);
    CHECK(countAlive(f.world, EntityKind::Asteroid) == 0);
    CHECK(f.rec.count(GameEvent::BombDetonated) == 1);
    CHECK(f.rec.count(GameEvent::AsteroidDestroyed) == asteroids);
    CHECK(f.board.getScore() == expectedPoints);

    CHECK(!f.world.detonateBomb());   // empty inventory
    CHECK(f.rec.count(GameEvent::BombDetonated) == 1);
}

static void test_world_level_clear_grants_bomb_and_next_level()
{
    WorldFixture f;
    f.world.newGame();
    CHECK(f.world.detonateBomb());               // clears level 1, bombs 1 -> 0

    advanceUntilLevelChange(f.world, 1);
    CHECK(f.world.getLevel() == 2);
    CHECK(f.world.getBombs() == 1);              // reward for clearing the level
    CHECK(countAlive(f.world, EntityKind::Asteroid) == 7);   // 3 + 2 * level 2
    CHECK(f.rec.count(GameEvent::LevelUp) == 1);
    CHECK(f.rec.events.back().second == 2);
}

static void test_world_bomb_stock_capped_at_max()
{
    WorldFixture f;
    f.world.newGame();
    WorldTestAccess::setBombs(f.world, MAX_BOMBS);
    clearWorld(f.world);

    advanceUntilLevelChange(f.world, f.world.getLevel());
    CHECK(f.world.getBombs() == MAX_BOMBS);
}

static void test_world_asteroid_count_capped_at_twenty()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    WorldTestAccess::setLevel(f.world, 8);
    WorldTestAccess::startLevel(f.world);   // level 9: 3 + 18 = 21, capped at 20

    CHECK(f.world.getLevel() == 9);
    CHECK(countAlive(f.world, EntityKind::Asteroid) == 20);
}

static void test_world_ship_collision_resets_ship_and_reports_crash()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);

    f.world.getShip().x = 100.f;
    f.world.getShip().y = 100.f;
    addEntity(f.world, f.assets.factory->createBigAsteroid(100.f, 100.f));

    f.world.update();

    CHECK(f.world.getShip().x == W / 2.f);
    CHECK(f.world.getShip().y == H / 2.f);
    CHECK(f.rec.count(GameEvent::ShipHit) == 1);
    // The rock that hit the ship is gone. (A random edge spawn could add others, so check position.)
    int leftAtImpact = 0;
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Asteroid && e->life && std::fabs(e->x - 100.f) < 1.f && std::fabs(e->y - 100.f) < 1.f)
            ++leftAtImpact;
    CHECK(leftAtImpact == 0);
}

// ---------------------------------------------------------------- tests: sound triggers

static void test_sound_events_map_to_effects()
{
    REQUIRE_SOUND("shoot");
    REQUIRE_SOUND("hit");
    REQUIRE_SOUND("crash");
    REQUIRE_SOUND("bomb");
    REQUIRE_SOUND("levelup");

    WorldFixture f;
    SoundManager& audio = SoundManager::instance();

    f.world.newGame();
    clearWorld(f.world);

    f.world.fireBullet();
    CHECK(audio.lastPlayed == "shoot");

    f.subject.notifyObservers(GameEvent::AsteroidDestroyed, POINTS_BIG_ASTEROID);
    CHECK(audio.lastPlayed == "hit");

    f.subject.notifyObservers(GameEvent::ShipHit);
    CHECK(audio.lastPlayed == "crash");

    f.world.detonateBomb();   // newGame gives one bomb; the field is empty, so no 'hit' follows
    CHECK(audio.lastPlayed == "bomb");

    f.subject.notifyObservers(GameEvent::LevelUp, 2);
    CHECK(audio.lastPlayed == "levelup");
}

// Real audio: the device must report the sound as playing, then as finished after its length.
static void test_sound_playback_starts_and_ends()
{
    REQUIRE_SOUND("hit");
    SoundBuffer probe;
    if (!probe.loadFromFile("sounds/hit.wav")) throw Skip{"could not reopen sounds/hit.wav"};
    float seconds = probe.getDuration().asSeconds();

    SoundManager& audio = SoundManager::instance();
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));   // let earlier tests' sounds finish
    CHECK(audio.playingVoices() == 0);
    audio.play("hit");
    CHECK(audio.playingVoices() >= 1);   // device accepted the sound

    std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(seconds * 1000) + 400));
    CHECK(audio.playingVoices() == 0);   // it finished on its own
}

// ---------------------------------------------------------------- tests: Game (menu, pause, input)

static void test_game_starts_in_menu_and_navigates()
{
    GameFixture g;
    CHECK(GameTestAccess::state(g.game) == GameState::Menu);
    CHECK(GameTestAccess::menuIndex(g.game) == 0);

    // Six menu items: Single Player, Multiplayer, How to Play, About, Settings, Exit.
    GameTestAccess::menuKey(g.game, Keyboard::Key::Down);
    CHECK(GameTestAccess::menuIndex(g.game) == 1);
    for (int i = 0; i < 5; ++i) GameTestAccess::menuKey(g.game, Keyboard::Key::Down);   // wraps to the top
    CHECK(GameTestAccess::menuIndex(g.game) == 0);
    GameTestAccess::menuKey(g.game, Keyboard::Key::Up);     // wraps to the bottom
    CHECK(GameTestAccess::menuIndex(g.game) == 5);
    GameTestAccess::menuKey(g.game, Keyboard::Key::Up);
    CHECK(GameTestAccess::menuIndex(g.game) == 4);
    for (int i = 0; i < 4; ++i) GameTestAccess::menuKey(g.game, Keyboard::Key::Up);
    CHECK(GameTestAccess::menuIndex(g.game) == 0);
    CHECK(GameTestAccess::state(g.game) == GameState::Menu);
}

static void test_game_start_game_from_menu()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);

    CHECK(GameTestAccess::state(g.game) == GameState::Playing);
    CHECK(GameTestAccess::world(g.game).getLevel() == 1);
    CHECK(GameTestAccess::world(g.game).getBombs() == START_BOMBS);
    CHECK(GameTestAccess::score(g.game).getScore() == 0);
    CHECK(GameTestAccess::weapon(g.game) == GameTestAccess::blaster(g.game));
    CHECK(g.window.isOpen());
}

static void test_game_exit_from_menu_closes_window()
{
    GameFixture g;
    for (int i = 0; i < 5; ++i) GameTestAccess::menuKey(g.game, Keyboard::Key::Down);   // Exit is the 6th item
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    CHECK(!g.window.isOpen());
}

static void test_game_escape_in_menu_closes_window()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Escape);
    CHECK(!g.window.isOpen());
}

static void test_game_pause_resume_and_main_menu()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);

    GameTestAccess::playKey(g.game, Keyboard::Key::Escape);
    CHECK(GameTestAccess::state(g.game) == GameState::Paused);

    GameTestAccess::pausedKey(g.game, Keyboard::Key::Escape);
    CHECK(GameTestAccess::state(g.game) == GameState::Playing);

    GameTestAccess::playKey(g.game, Keyboard::Key::Escape);
    GameTestAccess::pausedKey(g.game, Keyboard::Key::M);
    CHECK(GameTestAccess::state(g.game) == GameState::Menu);
    CHECK(GameTestAccess::menuIndex(g.game) == 0);

    // M does nothing during play.
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    GameTestAccess::playKey(g.game, Keyboard::Key::M);
    CHECK(GameTestAccess::state(g.game) == GameState::Playing);
}

static void test_game_pause_freezes_world()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    Player& ship = GameTestAccess::world(g.game).getShip();

    ship.dx = 5.f;
    float x0 = ship.x;
    GameTestAccess::update(g.game);
    CHECK(ship.x != x0);                 // playing: the ship moves

    GameTestAccess::playKey(g.game, Keyboard::Key::Escape);
    ship.dx = 5.f;
    float x1 = ship.x;
    GameTestAccess::update(g.game);
    GameTestAccess::update(g.game);
    CHECK(ship.x == x1);                 // paused: nothing moves
}

static void test_game_weapon_keys_and_bomb_hint()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    World& world = GameTestAccess::world(g.game);

    GameTestAccess::playKey(g.game, Keyboard::Key::Num2);
    CHECK(GameTestAccess::weapon(g.game) == GameTestAccess::bomb(g.game));

    WorldTestAccess::setBombs(world, 0);
    GameTestAccess::playKey(g.game, Keyboard::Key::Space);
    CHECK(GameTestAccess::hintFrames(g.game) == HINT_FRAMES);
    CHECK(world.getBombs() == 0);
    CHECK(countAlive(world, EntityKind::Asteroid) == 5);   // nothing was detonated

    GameTestAccess::playKey(g.game, Keyboard::Key::Num1);
    CHECK(GameTestAccess::weapon(g.game) == GameTestAccess::blaster(g.game));
    GameTestAccess::playKey(g.game, Keyboard::Key::Space);
    CHECK(WorldTestAccess::spawned(world).size() == 1);   // one bullet queued
}

static void test_game_bomb_key_scores_and_clears_field()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    World& world = GameTestAccess::world(g.game);

    GameTestAccess::playKey(g.game, Keyboard::Key::Num2);
    GameTestAccess::playKey(g.game, Keyboard::Key::Space);

    CHECK(world.getBombs() == 0);
    CHECK(countAlive(world, EntityKind::Asteroid) == 0);
    CHECK(GameTestAccess::score(g.game).getScore() > 0);
}

static void test_game_shooting_plays_sound()
{
    REQUIRE_SOUND("shoot");
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    SoundManager::instance().lastPlayed.clear();

    GameTestAccess::playKey(g.game, Keyboard::Key::Space);   // blaster is the default
    CHECK(SoundManager::instance().lastPlayed == "shoot");
}

// ---------------------------------------------------------------- tests: HUD text

static void test_hud_text_values()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    auto h = GameTestAccess::hud(g.game);   // HudText is private to Game; auto keeps the test outside it

    CHECK(h.score == "Score: 0");
    CHECK(h.level == "Level: 1");
    CHECK(h.bombs == "Bombs: 1");
    CHECK(h.weapon == "Weapon: Blaster   (Esc = pause)");
    CHECK(h.banner == "Level 1");   // banner shows on start
    CHECK(h.hint.empty());

    // Bomb: score and bomb count follow the world.
    GameTestAccess::playKey(g.game, Keyboard::Key::Num2);
    GameTestAccess::playKey(g.game, Keyboard::Key::Space);
    h = GameTestAccess::hud(g.game);
    int score = GameTestAccess::score(g.game).getScore();
    CHECK(score > 0);
    CHECK(h.score == "Score: " + std::to_string(score));
    CHECK(h.bombs == "Bombs: 0");
    CHECK(h.weapon == "Weapon: Bomb   (Esc = pause)");

    // Space with no bombs shows the hint text.
    GameTestAccess::playKey(g.game, Keyboard::Key::Space);
    CHECK(GameTestAccess::hud(g.game).hint == "No bombs left!");
}

static void test_hud_banner_expires_and_returns_on_new_level()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    CHECK(GameTestAccess::bannerFrames(g.game) == BANNER_FRAMES);

    for (int i = 0; i < BANNER_FRAMES + 2; ++i) GameTestAccess::update(g.game);
    CHECK(GameTestAccess::bannerFrames(g.game) == 0);
    CHECK(GameTestAccess::hud(g.game).banner.empty());

    // Clearing the level with the bomb starts level 2 and shows the banner again.
    GameTestAccess::playKey(g.game, Keyboard::Key::Num2);
    GameTestAccess::playKey(g.game, Keyboard::Key::Space);
    for (int i = 0; i < 1000 && GameTestAccess::world(g.game).getLevel() == 1; ++i)
        GameTestAccess::update(g.game);
    CHECK(GameTestAccess::world(g.game).getLevel() == 2);
    CHECK(GameTestAccess::hud(g.game).banner == "Level 2");
    CHECK(GameTestAccess::hud(g.game).level == "Level: 2");
}

// ---------------------------------------------------------------- tests: stress

// Random play in the world: shooting, bombs, collisions, level changes, restarts.
// Checks invariants after every frame instead of only at the end.
static void test_stress_world_random_play()
{
    WorldFixture f;
    int checksBefore = g_checksFailed;
    int levelsSeen = 0;
    int bombsUsed = 0, shots = 0, shipHits = 0, giftFrames = 0;
    int lastScore = 0;

    for (int cycle = 0; cycle < 60; ++cycle)
    {
        f.world.newGame();
        f.board.reset();
        lastScore = 0;
        int lastLevel = f.world.getLevel();

        for (int frame = 0; frame < 3000; ++frame)
        {
            int roll = std::rand() % 100;
            Player& ship = f.world.getShip();
            ship.angle += static_cast<float>(std::rand() % 7 - 3);
            ship.thrust = (std::rand() % 3) == 0;

            if (roll < 12) { f.world.fireBullet(); ++shots; }
            else if (roll < 13) { if (f.world.detonateBomb()) ++bombsUsed; }

            f.world.update();

            CHECK(f.world.getBombs() >= 0 && f.world.getBombs() <= MAX_BOMBS);
            CHECK(std::isfinite(f.world.getShip().x) && std::isfinite(f.world.getShip().y));
            CHECK(f.world.getShip().x >= 0.f && f.world.getShip().x <= W);
            CHECK(f.world.getShip().y >= 0.f && f.world.getShip().y <= H);
            CHECK(f.board.getScore() >= lastScore);
            CHECK(f.world.getLevel() >= lastLevel);
            CHECK(WorldTestAccess::entities(f.world).size() < 1000);
            // Rocks from a level are capped at 20; splits add a few more, so allow headroom.
            CHECK(countAlive(f.world, EntityKind::Asteroid) < 200);

            if (countAlive(f.world, EntityKind::Gift) > 0) ++giftFrames;
            lastScore = f.board.getScore();
            if (f.world.getLevel() != lastLevel) { ++levelsSeen; lastLevel = f.world.getLevel(); }
        }
        shipHits += f.rec.count(GameEvent::ShipHit);
    }

    std::cout << "      stress: shots=" << shots << " bombs=" << bombsUsed
              << " levelChanges=" << levelsSeen << " shipHits=" << shipHits
              << " events=" << f.rec.events.size() << "\n";
    CHECK(levelsSeen > 0);
    CHECK(shots > 0);
    CHECK(bombsUsed > 0);
    CHECK(giftFrames > 0);   // gifts were dropped and were on screen during play
    CHECK(g_checksFailed == checksBefore);
}

// Repeated start/pause/menu/restart cycles through the Game input handlers.
static void test_stress_game_restarts()
{
    GameFixture g;
    int starts = 0;
    for (int cycle = 0; cycle < 200; ++cycle)
    {
        GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
        CHECK(GameTestAccess::state(g.game) == GameState::Playing);
        CHECK(GameTestAccess::world(g.game).getLevel() == 1);   // restart begins at level 1
        CHECK(GameTestAccess::score(g.game).getScore() == 0);
        ++starts;

        for (int i = 0; i < 120; ++i)
        {
            if (i % 10 == 0) GameTestAccess::playKey(g.game, Keyboard::Key::Space);
            if (i % 37 == 0) GameTestAccess::playKey(g.game, Keyboard::Key::Num2);
            if (i % 41 == 0) GameTestAccess::playKey(g.game, Keyboard::Key::Num1);
            if (i % 23 == 0) GameTestAccess::playKey(g.game, Keyboard::Key::Escape);
            if (i % 23 == 0 && GameTestAccess::state(g.game) == GameState::Paused)
                GameTestAccess::pausedKey(g.game, Keyboard::Key::Escape);
            if (GameTestAccess::state(g.game) == GameState::Playing) GameTestAccess::update(g.game);
        }

        GameTestAccess::playKey(g.game, Keyboard::Key::Escape);
        CHECK(GameTestAccess::state(g.game) == GameState::Paused);
        GameTestAccess::pausedKey(g.game, Keyboard::Key::M);
        CHECK(GameTestAccess::state(g.game) == GameState::Menu);
    }
    std::cout << "      restarts: " << starts << "\n";
    CHECK(g.window.isOpen());
}

// ---------------------------------------------------------------- tests: power-ups (gifts, Mystery Box)

static void placePowerUp(World& w, WorldFixture& f, float x, float y, PowerUpType type)
{
    auto gift = f.assets.factory->createGift(x, y, type);
    gift->x = x;
    gift->y = y;
    addEntity(w, std::move(gift));
}

static void placeOnShip(WorldFixture& f, PowerUpType type)
{
    placePowerUp(f.world, f, W / 2.f, H / 2.f, type);   // ship sits at the centre
    f.world.update();                                    // pickup happens during the update
}

static void test_powerup_falls_leaves_screen()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placePowerUp(f.world, f, 100.f, 100.f, PowerUpType::Shield);
    f.world.update();
    CHECK(countAlive(f.world, EntityKind::Gift) == 1);
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Gift) CHECK(std::fabs(e->y - (100.f + GIFT_FALL_SPEED)) < 1e-3f);

    clearWorld(f.world);
    placePowerUp(f.world, f, 100.f, H - 1.f, PowerUpType::Shield);
    f.world.update();
    CHECK(countAlive(f.world, EntityKind::Gift) == 0);
}

static void test_uncollected_powerup_expires_after_twelve_seconds()
{
    GiftItem g;
    CHECK(POWERUP_LIFETIME_FRAMES == 12 * 60);
    for (int i = 0; i < POWERUP_LIFETIME_FRAMES - 1; ++i) { g.y = 100.f; g.update(); }
    CHECK(g.life);
    g.y = 100.f;
    g.update();
    CHECK(!g.life);
}

static void test_powerup_flashes_before_expiry()
{
    GiftItem g;
    bool flashedEarly = false;
    for (int i = 0; i < POWERUP_LIFETIME_FRAMES - POWERUP_FLASH_FRAMES - 1; ++i) { g.y = 100.f; g.update(); }
    CHECK(!g.flashing());               // not yet in the warning window
    for (int i = 0; i < POWERUP_FLASH_FRAMES; ++i)
    {
        g.y = 100.f;
        g.update();
        if (g.flashing()) flashedEarly = true;
    }
    CHECK(flashedEarly);                // blinks during the last 3 seconds
}

static void test_timed_powerup_lasts_its_duration_then_ends()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::Shield);
    CHECK(f.world.isActive(PowerUpType::Shield));
    CHECK(f.world.timerOf(PowerUpType::Shield) == powerUpDurationFrames(PowerUpType::Shield) - 0);
    for (int i = 0; i < powerUpDurationFrames(PowerUpType::Shield) - 1; ++i) f.world.update();
    CHECK(f.world.isActive(PowerUpType::Shield));
    f.world.update();
    CHECK(!f.world.isActive(PowerUpType::Shield));
}

static void test_repick_refreshes_timer_without_stacking()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::Shield);
    for (int i = 0; i < 300; ++i) f.world.update();
    placeOnShip(f, PowerUpType::Shield);   // picked again half-way through
    CHECK(f.world.timerOf(PowerUpType::Shield) <= powerUpDurationFrames(PowerUpType::Shield));
    CHECK(f.world.timerOf(PowerUpType::Shield) >= powerUpDurationFrames(PowerUpType::Shield) - 1);
}

static void test_weapon_powerups_replace_each_other()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::DoubleShot);
    CHECK(f.world.isActive(PowerUpType::DoubleShot));
    placeOnShip(f, PowerUpType::Laser);
    CHECK(f.world.isActive(PowerUpType::Laser));
    CHECK(!f.world.isActive(PowerUpType::DoubleShot));   // only one weapon mode at a time
}

static void test_double_shot_fires_two_bullets()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::DoubleShot);
    f.world.fireBullet();
    CHECK(WorldTestAccess::spawned(f.world).size() == 2);
}

static void test_triple_shot_fires_three_bullets_in_fan()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::TripleShot);
    float base = f.world.getShip().angle;
    f.world.fireBullet();
    auto& queued = WorldTestAccess::spawned(f.world);
    CHECK(queued.size() == 3);
    if (queued.size() == 3)
    {
        CHECK(std::fabs(queued[0]->angle - (base - SPREAD_ANGLE)) < 1e-3f);
        CHECK(std::fabs(queued[1]->angle - base) < 1e-3f);
        CHECK(std::fabs(queued[2]->angle - (base + SPREAD_ANGLE)) < 1e-3f);
    }
}

static void test_extra_life_is_capped()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    CHECK(f.world.getLives() == START_LIVES);
    for (int i = 0; i < 5; ++i) placeOnShip(f, PowerUpType::ExtraLife);
    CHECK(f.world.getLives() == MAX_LIVES);
}

static void test_extra_bomb_is_capped()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    for (int i = 0; i < 8; ++i) placeOnShip(f, PowerUpType::ExtraBomb);
    CHECK(f.world.getBombs() == MAX_BOMBS);
}

static void test_ship_hit_costs_one_life_and_respawns()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    f.world.getShip().x = 100.f;
    f.world.getShip().y = 100.f;
    addEntity(f.world, f.assets.factory->createBigAsteroid(100.f, 100.f));
    f.world.update();
    CHECK(f.world.getLives() == START_LIVES - 1);
    CHECK(f.rec.count(GameEvent::ShipHit) == 1);
    CHECK(f.world.getShip().x == W / 2.f);
    CHECK(!f.world.isGameOver());
}

static void test_shield_blocks_hits_for_its_duration()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::Shield);
    f.world.getShip().x = 100.f;
    f.world.getShip().y = 100.f;
    addEntity(f.world, f.assets.factory->createBigAsteroid(100.f, 100.f));
    f.world.update();
    CHECK(f.world.getLives() == START_LIVES);   // no life lost while shielded
    CHECK(f.rec.count(GameEvent::ShipHit) == 0);
}

static void test_last_life_lost_is_game_over_and_stops_world()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    WorldTestAccess::setLives(f.world, 1);
    f.world.getShip().x = 100.f;
    f.world.getShip().y = 100.f;
    addEntity(f.world, f.assets.factory->createBigAsteroid(100.f, 100.f));
    f.world.update();
    CHECK(f.world.isGameOver());
    CHECK(f.world.getLives() == 0);

    float x = f.world.getShip().x;
    f.world.update();
    CHECK(f.world.getShip().x == x);   // a finished game does not advance
}

static void test_restart_clears_game_over_and_powerups()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::Shield);
    WorldTestAccess::setLives(f.world, 0);
    WorldTestAccess::setGameOver(f.world, true);
    f.world.newGame();
    CHECK(!f.world.isGameOver());
    CHECK(f.world.getLives() == START_LIVES);
    CHECK(!f.world.isActive(PowerUpType::Shield));
    CHECK(f.world.getLevel() == 1);
}

static void test_mystery_box_spawns_every_five_levels()
{
    WorldFixture f;
    f.world.newGame();               // level 1: no box
    int boxes = 0;
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Gift && static_cast<GiftItem&>(*e).mystery) ++boxes;
    CHECK(boxes == 0);

    for (int level : { 4, 9, 14 })
    {
        clearWorld(f.world);
        WorldTestAccess::setLevel(f.world, level);
        WorldTestAccess::startLevel(f.world);   // starts level+1
        int found = 0;
        for (auto& e : WorldTestAccess::entities(f.world))
            if (e->kind == EntityKind::Gift && static_cast<GiftItem&>(*e).mystery) ++found;
        CHECK(found == 1);
        CHECK(f.world.getLevel() == level + 1);
    }

    clearWorld(f.world);
    WorldTestAccess::setLevel(f.world, 5);   // level 6 has no box
    WorldTestAccess::startLevel(f.world);
    int extra = 0;
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Gift && static_cast<GiftItem&>(*e).mystery) ++extra;
    CHECK(extra == 0);
}

static void test_mystery_box_reveals_a_random_powerup()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    auto box = f.assets.factory->createMysteryBox(W / 2.f, H / 2.f);
    addEntity(f.world, std::move(box));
    f.world.update();
    CHECK(f.world.getLastPickedFrames() > 0);
    CHECK(f.world.getLastPicked() != PowerUpType::Count);
    CHECK(f.rec.count(GameEvent::GiftCollected) == 1);
    CHECK(f.rec.events.back().second >= 0 && f.rec.events.back().second < World::TYPES);
}

static void test_drop_chance_grows_and_is_capped()
{
    CHECK(powerUpDropPercent(1) == 12);
    CHECK(powerUpDropPercent(5) == 20);
    CHECK(powerUpDropPercent(50) == 30);
    for (int l = 1; l < 40; ++l) CHECK(powerUpDropPercent(l) >= powerUpDropPercent(l - 1));
}

static void test_unlock_levels_are_progressive()
{
    CHECK(powerUpUnlockLevel(PowerUpType::Shield) == 1);
    CHECK(powerUpUnlockLevel(PowerUpType::DoubleShot) == 2);
    CHECK(powerUpUnlockLevel(PowerUpType::TripleShot) == 3);
    CHECK(powerUpUnlockLevel(PowerUpType::Laser) == 4);
    for (int t = 0; t < World::TYPES; ++t)
        CHECK(!powerUpName(static_cast<PowerUpType>(t)).empty() && powerUpName(static_cast<PowerUpType>(t)) != "?");
}

static void test_double_score_doubles_points()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::DoubleScore);
    addEntity(f.world, f.assets.factory->createBigAsteroid(300.f, 300.f));
    auto shot = f.assets.factory->createBullet(f.world.getShip());
    shot->x = 294.f;
    shot->y = 300.f;
    addEntity(f.world, std::move(shot));
    f.world.update();
    CHECK(f.board.getScore() == 2 * POINTS_BIG_ASTEROID);
}

static void test_laser_destroys_asteroids_on_its_beam()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    f.world.getShip().angle = 0.f;
    addEntity(f.world, f.assets.factory->createBigAsteroid(W / 2.f + 200.f, H / 2.f));          // on the beam
    addEntity(f.world, f.assets.factory->createBigAsteroid(W / 2.f + 200.f, H / 2.f + 150.f));  // off the beam
    f.world.fireLaser();
    CHECK(countAliveRadius(f.world, EntityKind::Asteroid, BIG_ASTEROID_RADIUS) == 1);
    CHECK(f.board.getScore() == POINTS_BIG_ASTEROID);
}

static void test_speed_boost_raises_speed_cap()
{
    Player p;
    p.speedBoost = true;
    p.dx = 30.f;
    p.update();
    CHECK(std::fabs(p.dx - 22.f) < 1e-3f);
    p.speedBoost = false;
    p.dx = 30.f;
    p.update();
    CHECK(std::fabs(p.dx - 15.f) < 1e-3f);
}

static void test_slow_motion_slows_asteroids_only()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    placeOnShip(f, PowerUpType::SlowMotion);
    CHECK(f.world.isActive(PowerUpType::SlowMotion));
    auto rock = f.assets.factory->createBigAsteroid(300.f, 300.f);
    rock->dx = 4.f;
    rock->dy = 0.f;
    addEntity(f.world, std::move(rock));
    f.world.update();
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Asteroid && std::fabs(e->y - 300.f) < 1e-3f)
            CHECK(std::fabs(e->x - (300.f + 4.f * SLOW_SCALE)) < 1e-3f);
}

static void test_pause_freezes_powerup_timers()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    World& world = GameTestAccess::world(g.game);
    Assets a;
    addEntity(world, a.factory->createGift(W / 2.f, H / 2.f, PowerUpType::Shield));
    GameTestAccess::update(g.game);                       // the ship picks up the shield
    int before = world.timerOf(PowerUpType::Shield);
    CHECK(before > 0);

    GameTestAccess::playKey(g.game, Keyboard::Key::Escape);   // pause
    for (int i = 0; i < 120; ++i) GameTestAccess::update(g.game);
    CHECK(world.timerOf(PowerUpType::Shield) == before);       // paused: timer does not move

    GameTestAccess::pausedKey(g.game, Keyboard::Key::Escape);  // resume
    GameTestAccess::update(g.game);
    CHECK(world.timerOf(PowerUpType::Shield) == before - 1);   // running again: counts down
}

static void test_hud_lists_active_powerup_and_lives()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    auto h = GameTestAccess::hud(g.game);
    CHECK(h.lives == "Lives: " + std::to_string(START_LIVES));
    CHECK(h.effects.empty());

    Assets a;
    addEntity(GameTestAccess::world(g.game), a.factory->createGift(W / 2.f, H / 2.f, PowerUpType::Shield));
    GameTestAccess::update(g.game);
    CHECK(GameTestAccess::hud(g.game).effects.find("Shield") != std::string::npos);
    CHECK(GameTestAccess::hud(g.game).picked.find("Shield") != std::string::npos);
}

// ---------------------------------------------------------------- tests: multiplayer (world, commands, room codes)

static void makeTwoPlayerGame(WorldFixture& f)
{
    f.world.setPlayerCount(2);
    f.world.newGame();
    clearWorld(f.world);
}

static void test_mp_players_move_independently()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    f.world.getShip(0).thrust = true;     // only player 1 pushes forward
    f.world.getShip(1).thrust = false;
    float x0 = f.world.getShip(0).x, x1 = f.world.getShip(1).x;
    f.world.update();
    CHECK(f.world.getShip(0).x != x0);
    CHECK(std::fabs(f.world.getShip(1).x - x1) < 1e-3f);
    f.world.getShip(0).thrust = false;
    f.world.getShip(1).thrust = false;
    f.world.getShip(1).reverse = true;   // player 2 reverses: pushed backward (negative x at angle 0)
    f.world.getShip(0).dx = 0.f;
    f.world.update();
    CHECK(f.world.getShip(1).dx < 0.f);
    CHECK(std::fabs(f.world.getShip(0).dx) < 1e-3f);
}

static void test_mp_friendly_fire_is_disabled()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    // Player 1's bullet sits on player 2's ship: nothing happens to player 2.
    auto shot = f.assets.factory->createBullet(f.world.getShip(0));
    shot->x = f.world.getShip(1).x;
    shot->y = f.world.getShip(1).y;
    addEntity(f.world, std::move(shot));
    f.world.update();
    CHECK(f.world.getLives(1) == START_LIVES);
    CHECK(f.rec.count(GameEvent::ShipHit) == 0);
}

static void test_mp_kill_scores_for_the_shooter()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    addEntity(f.world, f.assets.factory->createBigAsteroid(300.f, 300.f));
    auto shot = f.assets.factory->createBullet(f.world.getShip(1));
    shot->x = 294.f;
    shot->y = 300.f;
    shot->owner = 1;
    addEntity(f.world, std::move(shot));
    f.world.update();
    CHECK(f.world.getScore(1) == POINTS_BIG_ASTEROID);
    CHECK(f.world.getScore(0) == 0);
    CHECK(f.world.getTeamScore() == POINTS_BIG_ASTEROID);
    CHECK(f.board.getScore() == POINTS_BIG_ASTEROID);   // the team scoreboard sees the same kill
}

static void test_mp_powerup_belongs_to_the_collector()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    addEntity(f.world, f.assets.factory->createGift(f.world.getShip(1).x, f.world.getShip(1).y, PowerUpType::Shield));
    f.world.update();
    CHECK(f.world.isActive(PowerUpType::Shield, 1));
    CHECK(!f.world.isActive(PowerUpType::Shield, 0));
}

static void test_mp_lives_are_separate_and_spectator_mode()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    WorldTestAccess::setLives(f.world, 1);          // player 1 has one life left
    f.world.getShip(0).x = 100.f;
    f.world.getShip(0).y = 100.f;
    addEntity(f.world, f.assets.factory->createBigAsteroid(100.f, 100.f));
    f.world.update();
    CHECK(f.world.getLives(0) == 0);
    CHECK(f.world.isSpectator(0));
    CHECK(f.world.getLives(1) == START_LIVES);       // player 2 untouched
    CHECK(!f.world.isGameOver());                     // the game goes on for player 2
    f.world.fireBullet(0);                            // a spectator cannot fire
    CHECK(WorldTestAccess::spawned(f.world).empty());
}

static void test_mp_game_over_when_both_players_are_out()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    WorldTestAccess::setLives(f.world, 1);
    f.world.getShip(0).x = 100.f;
    f.world.getShip(0).y = 100.f;
    addEntity(f.world, f.assets.factory->createBigAsteroid(100.f, 100.f));
    f.world.update();
    CHECK(f.world.isSpectator(0) && !f.world.isGameOver());

    // Player 2 loses the last life too.
    f.world.getShip(1).x = 500.f;
    f.world.getShip(1).y = 500.f;
    WorldTestAccess::setPlayerLives(f.world, 1, 1);
    addEntity(f.world, f.assets.factory->createBigAsteroid(500.f, 500.f));
    f.world.update();
    CHECK(f.world.isGameOver());
}

static void test_mp_level_progression_is_shared()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    clearWorld(f.world);
    WorldTestAccess::setLevel(f.world, 1);
    WorldTestAccess::startLevel(f.world);              // level 2 for both
    CHECK(f.world.getLevel() == 2);
    clearWorld(f.world);
    f.world.update();                                  // field empty -> next level for both
    CHECK(f.world.getLevel() == 3);
    CHECK(f.world.getBombs(0) == START_BOMBS + 1);
    CHECK(f.world.getBombs(1) == START_BOMBS + 1);
}

static void test_mp_mystery_box_once_per_milestone()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    clearWorld(f.world);
    WorldTestAccess::setLevel(f.world, 4);
    WorldTestAccess::startLevel(f.world);              // level 5: one box, shared
    int boxes = 0;
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Gift && static_cast<GiftItem&>(*e).mystery) ++boxes;
    CHECK(boxes == 1);
}

static void test_mp_snapshot_round_trip_matches_host()
{
    WorldFixture host;
    makeTwoPlayerGame(host);
    addEntity(host.world, host.assets.factory->createBigAsteroid(300.f, 300.f));
    addEntity(host.world, host.assets.factory->createGift(200.f, 200.f, PowerUpType::Laser));
    host.world.getShip(0).x = 333.f;
    host.world.getShip(1).y = 444.f;
    host.world.getShip(1).angle = 77.f;
    host.world.fireBullet(1);
    for (int i = 0; i < 3; ++i) host.world.update();
    sf::Packet packet;
    host.world.writeSnapshot(packet);

    WorldFixture client;
    client.world.setPlayerCount(1);
    CHECK(client.world.readSnapshot(packet));
    CHECK(client.world.getPlayerCount() == 2);
    CHECK(client.world.getLevel() == host.world.getLevel());
    CHECK(client.world.getLives(0) == host.world.getLives(0));
    CHECK(client.world.getScore(1) == host.world.getScore(1));
    CHECK(std::fabs(client.world.getShip(0).x - host.world.getShip(0).x) < 1e-3f);
    CHECK(std::fabs(client.world.getShip(1).angle - host.world.getShip(1).angle) < 1e-3f);
    CHECK(std::fabs(client.world.getShip(1).y - 444.f) < 1e-3f);
    CHECK(countAlive(client.world, EntityKind::Asteroid) == countAlive(host.world, EntityKind::Asteroid));
    CHECK(countAlive(client.world, EntityKind::Bullet) == countAlive(host.world, EntityKind::Bullet));
    CHECK(countAlive(client.world, EntityKind::Gift) == countAlive(host.world, EntityKind::Gift));
}

static void test_mp_command_round_trip_and_apply()
{
    WorldFixture f;
    makeTwoPlayerGame(f);
    std::vector<std::unique_ptr<PlayerCommand>> cmds;
    cmds.push_back(std::make_unique<RotateCommand>(1));
    cmds.push_back(std::make_unique<ThrustCommand>(true));
    cmds.push_back(std::make_unique<FireCommand>(false));
    sf::Packet packet;
    writeCommands(packet, cmds);

    std::vector<std::unique_ptr<PlayerCommand>> back;
    CHECK(readCommands(packet, back));
    CHECK(back.size() == 3);
    float angle = f.world.getShip(1).angle;
    for (auto& c : back) c->apply(f.world, 1);
    CHECK(std::fabs(f.world.getShip(1).angle - (angle + 3.f)) < 1e-3f);
    CHECK(f.world.getShip(1).thrust);
    CHECK(!f.world.getShip(0).thrust);
    CHECK(WorldTestAccess::spawned(f.world).size() == 1);
}

static void test_mp_rejects_oversized_command_packet()
{
    sf::Packet packet;
    packet << static_cast<std::uint32_t>(1000);   // claims 1000 commands
    std::vector<std::unique_ptr<PlayerCommand>> out;
    CHECK(!readCommands(packet, out));
}

static void test_mp_room_codes()
{
    std::string code = net::makeRoomCode();
    CHECK(code.size() == 6);
    CHECK(net::isValidRoomCode(code));
    CHECK(!net::isValidRoomCode("ABC"));
    CHECK(!net::isValidRoomCode("ABC0EF"));   // 0 is excluded
    CHECK(!net::isValidRoomCode("ABCIEF"));   // I is excluded
    std::set<std::string> seen;
    for (int i = 0; i < 300; ++i) seen.insert(net::makeRoomCode());
    CHECK(seen.size() > 295);                 // codes are random, almost never repeat
}

static void test_mp_menu_open_and_back()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Down);     // Multiplayer Co-op
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    CHECK(GameTestAccess::state(g.game) == GameState::Multiplayer);
    CHECK(GameTestAccess::mpScreen(g.game) == MpScreen::Menu);
    GameTestAccess::multiplayerKey(g.game, Keyboard::Key::Escape);
    CHECK(GameTestAccess::state(g.game) == GameState::Menu);
}

static void test_mp_join_rejects_bad_codes()
{
    GameFixture g;
    GameTestAccess::menuKey(g.game, Keyboard::Key::Down);
    GameTestAccess::menuKey(g.game, Keyboard::Key::Enter);
    GameTestAccess::multiplayerKey(g.game, Keyboard::Key::Down);   // Join Room
    GameTestAccess::multiplayerKey(g.game, Keyboard::Key::Enter);
    CHECK(GameTestAccess::mpScreen(g.game) == MpScreen::JoinForm);
    GameTestAccess::setJoinCode(g.game, "ABC");                     // too short
    GameTestAccess::multiplayerKey(g.game, Keyboard::Key::Enter);
    CHECK(GameTestAccess::mpScreen(g.game) == MpScreen::JoinForm);  // stays on the form
    CHECK(!GameTestAccess::mpMessage(g.game).empty());
}

// Real sockets on 127.0.0.1. Two sessions in one process stand in for two computers.
static bool waitFor(const std::function<bool()>& condition, int milliseconds)
{
    sf::Clock clock;
    while (clock.getElapsedTime().asMilliseconds() < milliseconds)
    {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return condition();
}

static void test_net_host_and_client_connect_and_exchange()
{
    NetworkSession host, client;
    CHECK(host.hostRoom(5601));
    CHECK(host.link() == NetworkSession::Link::Listening);
    CHECK(client.joinRoom("127.0.0.1", 5601, host.roomCode()));
    CHECK(waitFor([&] { return client.link() == NetworkSession::Link::Connected; }, 5000));
    CHECK(waitFor([&] { return host.otherPlayerConnected(); }, 5000));
    CHECK(client.playerIndex() == 1);
    CHECK(host.playerIndex() == 0);

    sf::Packet hello;
    hello << std::string("from client");
    client.send(hello);
    sf::Packet got;
    CHECK(waitFor([&] { return host.poll(got); }, 3000));
    std::string text;
    got >> text;
    CHECK(text == "from client");

    sf::Packet reply;
    reply << std::string("from host");
    host.send(reply);
    sf::Packet back;
    CHECK(waitFor([&] { return client.poll(back); }, 3000));
    back >> text;
    CHECK(text == "from host");
}

static void test_net_wrong_code_is_refused()
{
    NetworkSession host, client;
    CHECK(host.hostRoom(5602));
    std::string wrong = host.roomCode() == "AAAAAA" ? "BBBBBB" : "AAAAAA";
    CHECK(client.joinRoom("127.0.0.1", 5602, wrong));
    CHECK(waitFor([&] { return client.link() == NetworkSession::Link::Disconnected; }, 5000));
    CHECK(client.lastError().find("Wrong room code") != std::string::npos);
    CHECK(!host.otherPlayerConnected());
}

static void test_net_full_room_refuses_a_third_player()
{
    NetworkSession host, second, third;
    CHECK(host.hostRoom(5603));
    CHECK(second.joinRoom("127.0.0.1", 5603, host.roomCode()));
    CHECK(waitFor([&] { return host.otherPlayerConnected(); }, 5000));
    CHECK(third.joinRoom("127.0.0.1", 5603, host.roomCode()));
    CHECK(waitFor([&] { return third.link() == NetworkSession::Link::Disconnected; }, 5000));
    CHECK(third.lastError().find("full") != std::string::npos);
    CHECK(host.otherPlayerConnected());   // the first player is still there
}

static void test_net_invalid_address_and_code_fail_fast()
{
    NetworkSession client;
    CHECK(!client.joinRoom("127.0.0.1", 5604, "ABC"));     // bad code format
    CHECK(!client.lastError().empty());
    NetworkSession bad;
    CHECK(!bad.joinRoom("not an address!!", 5604, "ABCDEF"));
}

static void test_net_disconnect_is_seen_by_host()
{
    NetworkSession host, client;
    CHECK(host.hostRoom(5605));
    CHECK(client.joinRoom("127.0.0.1", 5605, host.roomCode()));
    CHECK(waitFor([&] { return host.otherPlayerConnected(); }, 5000));
    client.leave();
    CHECK(waitFor([&] { return !host.otherPlayerConnected(); }, 5000));
    CHECK(host.link() == NetworkSession::Link::Listening);   // the room stays open for a rejoin
}

static void test_net_latency_is_measured()
{
    NetworkSession host, client;
    CHECK(host.hostRoom(5606));
    CHECK(client.joinRoom("127.0.0.1", 5606, host.roomCode()));
    CHECK(waitFor([&] { return client.link() == NetworkSession::Link::Connected; }, 5000));
    std::this_thread::sleep_for(std::chrono::milliseconds(1300));   // one ping interval
    CHECK(client.latencyMs() >= 0);
    CHECK(client.link() == NetworkSession::Link::Connected);
}

// ---------------------------------------------------------------- tests: shot types (Medium, Bigger, Advanced)

static void test_shot_types_change_the_bullets()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);

    f.world.setShotMode(0, 1);                           // Medium: three bullets
    f.world.fireBullet();
    CHECK(WorldTestAccess::spawned(f.world).size() == 3);
    clearWorld(f.world);

    f.world.setShotMode(0, 2);                           // Bigger: larger hit radius
    f.world.fireBullet();
    auto& bigger = WorldTestAccess::spawned(f.world);
    CHECK(bigger.size() == 1 && bigger[0]->R > BULLET_RADIUS);
    clearWorld(f.world);

    f.world.setShotMode(0, 3);                           // Advanced: homing bullet
    f.world.fireBullet();
    auto& advanced = WorldTestAccess::spawned(f.world);
    CHECK(advanced.size() == 1 && static_cast<Bullet&>(*advanced[0]).homing);
    clearWorld(f.world);

    f.world.setShotMode(0, 0);                           // standard again
    f.world.fireBullet();
    auto& standard = WorldTestAccess::spawned(f.world);
    CHECK(standard.size() == 1 && !static_cast<Bullet&>(*standard[0]).homing && standard[0]->R == BULLET_RADIUS);
}

static void test_advanced_bullet_steers_toward_asteroid()
{
    WorldFixture f;
    f.world.newGame();
    clearWorld(f.world);
    auto shot = f.assets.factory->createBullet(f.world.getShip());
    static_cast<Bullet&>(*shot).homing = true;
    shot->x = 300.f; shot->y = 300.f; shot->angle = 0.f;          // flying right
    addEntity(f.world, f.assets.factory->createBigAsteroid(300.f, 400.f));   // target below
    addEntity(f.world, std::move(shot));
    f.world.update();
    float bulletAngle = 0.f;
    for (auto& e : WorldTestAccess::entities(f.world))
        if (e->kind == EntityKind::Bullet) bulletAngle = e->angle;
    CHECK(bulletAngle > 0.f && bulletAngle <= 5.f);                   // turned toward the target, at most 5 degrees
}

// ---------------------------------------------------------------- runner

struct TestCase
{
    const char* name;
    void (*fn)();
};

int main()
{
    std::srand(12345);   // fixed seed keeps the random spawns repeatable

#ifdef _DEBUG
    // Leak check: the CRT prints every heap block still allocated when the program exits
    // (after static objects are destroyed), to stdout. "Detected memory leaks!" = a leak.
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDOUT);
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

    if (!std::filesystem::exists("images") || !std::filesystem::exists("sounds"))
    {
        std::cout << "Run this from the ChessForRealThisTime folder (images/ and sounds/ not found).\n";
        return 2;
    }

    // Same sound set as Game, so sound tests can run without opening the game.
    SoundManager& audio = SoundManager::instance();
    audio.load("shoot", "sounds/shoot.wav");
    audio.load("hit", "sounds/hit.wav");
    audio.load("crash", "sounds/crash.wav");
    audio.load("bomb", "sounds/bomb.wav");
    audio.load("levelup", "sounds/levelup.wav");

    const TestCase tests[] = {
        { "Resources: images and textures load", test_resources_exist_and_textures_load },
        { "Resources: sounds and font present", test_resources_sounds_and_font },
        { "Pattern Singleton: one SoundManager", test_singleton_single_instance },
        { "Pattern Observer: subject notify/unregister", test_observer_subject_notifies_and_unregisters },
        { "Pattern Observer: ScoreBoard counts kills only", test_observer_scoreboard_counts_only_asteroid_kills },
        { "Pattern Factory: entities configured", test_factory_creates_configured_entities },
        { "Pattern Strategy: weapons fire via World", test_strategy_weapons_fire_through_world },
        { "Physics: bullet movement and expiry", test_physics_bullet_moves_along_angle_and_expires },
        { "Physics: asteroid edge wrap", test_physics_asteroid_wraps_at_edge },
        { "Physics: thrust, drag, speed cap", test_physics_ship_thrust_drag_and_speed_cap },
        { "Physics: reverse thrust moves backward", test_physics_reverse_thrust_moves_backward },
        { "Physics: collision boundary", test_physics_collision_boundary },
        { "World: new game setup", test_world_new_game_setup },
        { "World: bullet kill scores and splits", test_world_bullet_destroys_big_asteroid_scores_and_splits },
        { "Bomb: inventory and detonation", test_world_bomb_inventory_and_detonation },
        { "Level: clear grants bomb, next level", test_world_level_clear_grants_bomb_and_next_level },
        { "Bomb: stock capped at MAX_BOMBS", test_world_bomb_stock_capped_at_max },
        { "Level: asteroid count capped at 20", test_world_asteroid_count_capped_at_twenty },
        { "World: ship collision and crash event", test_world_ship_collision_resets_ship_and_reports_crash },
        { "Sound: events map to effects", test_sound_events_map_to_effects },
        { "Menu: navigation with wrap", test_game_starts_in_menu_and_navigates },
        { "Menu: Start Game begins play", test_game_start_game_from_menu },
        { "Menu: Esc closes the window", test_game_escape_in_menu_closes_window },
        { "Menu: Exit item closes the window", test_game_exit_from_menu_closes_window },
        { "Pause: Esc pause/resume, M to menu", test_game_pause_resume_and_main_menu },
        { "Pause: world frozen while paused", test_game_pause_freezes_world },
        { "Weapons: keys 1/2, bomb hint with 0 bombs", test_game_weapon_keys_and_bomb_hint },
        { "Bomb: Space detonates and scores", test_game_bomb_key_scores_and_clears_field },
        { "Shooting: Space plays shoot sound", test_game_shooting_plays_sound },
        { "Sound: real playback starts and ends", test_sound_playback_starts_and_ends },
        { "Shots: Medium, Bigger and Advanced change the bullets", test_shot_types_change_the_bullets },
        { "Shots: Advanced bullet steers toward an asteroid", test_advanced_bullet_steers_toward_asteroid },
        { "HUD: score, bombs, level, weapon text", test_hud_text_values },
        { "HUD: level banner expires and returns", test_hud_banner_expires_and_returns_on_new_level },
        { "Power-up: falls and leaves the screen", test_powerup_falls_leaves_screen },
        { "Power-up: expires after 12 s", test_uncollected_powerup_expires_after_twelve_seconds },
        { "Power-up: blinks in the last 3 s", test_powerup_flashes_before_expiry },
        { "Power-up: timed effect lasts its duration", test_timed_powerup_lasts_its_duration_then_ends },
        { "Power-up: re-pick refreshes, no stacking", test_repick_refreshes_timer_without_stacking },
        { "Power-up: weapon modes replace each other", test_weapon_powerups_replace_each_other },
        { "Power-up: Double Shot fires two", test_double_shot_fires_two_bullets },
        { "Power-up: Triple Shot fires three in a fan", test_triple_shot_fires_three_bullets_in_fan },
        { "Power-up: Extra Life is capped", test_extra_life_is_capped },
        { "Power-up: Extra Bomb is capped", test_extra_bomb_is_capped },
        { "Power-up: Double Score doubles points", test_double_score_doubles_points },
        { "Power-up: Laser destroys on its beam", test_laser_destroys_asteroids_on_its_beam },
        { "Power-up: Speed Boost raises the cap", test_speed_boost_raises_speed_cap },
        { "Power-up: Slow Motion slows asteroids", test_slow_motion_slows_asteroids_only },
        { "Power-up: pause freezes the timers", test_pause_freezes_powerup_timers },
        { "Power-up: drop chance grows and is capped", test_drop_chance_grows_and_is_capped },
        { "Power-up: unlock levels are progressive", test_unlock_levels_are_progressive },
        { "Lives: a hit costs one life and respawns", test_ship_hit_costs_one_life_and_respawns },
        { "Shield: blocks hits for its duration", test_shield_blocks_hits_for_its_duration },
        { "Game over: last life lost stops the world", test_last_life_lost_is_game_over_and_stops_world },
        { "Restart: clears game over and power-ups", test_restart_clears_game_over_and_powerups },
        { "Mystery Box: spawns every five levels", test_mystery_box_spawns_every_five_levels },
        { "Mystery Box: reveals a random power-up", test_mystery_box_reveals_a_random_powerup },
        { "HUD: lives and active power-up", test_hud_lists_active_powerup_and_lives },
        { "MP: players move independently", test_mp_players_move_independently },
        { "MP: friendly fire is disabled", test_mp_friendly_fire_is_disabled },
        { "MP: kills score for the shooter", test_mp_kill_scores_for_the_shooter },
        { "MP: power-up belongs to the collector", test_mp_powerup_belongs_to_the_collector },
        { "MP: separate lives, spectator mode", test_mp_lives_are_separate_and_spectator_mode },
        { "MP: game over when both are out", test_mp_game_over_when_both_players_are_out },
        { "MP: level progression is shared", test_mp_level_progression_is_shared },
        { "MP: Mystery Box once per milestone", test_mp_mystery_box_once_per_milestone },
        { "MP: snapshot round trip matches host", test_mp_snapshot_round_trip_matches_host },
        { "MP: command round trip and apply", test_mp_command_round_trip_and_apply },
        { "MP: oversized input packet rejected", test_mp_rejects_oversized_command_packet },
        { "MP: room codes are valid and random", test_mp_room_codes },
        { "MP: menu opens and goes back", test_mp_menu_open_and_back },
        { "MP: join form rejects a bad code", test_mp_join_rejects_bad_codes },
        { "Net: host and client connect and exchange", test_net_host_and_client_connect_and_exchange },
        { "Net: wrong room code is refused", test_net_wrong_code_is_refused },
        { "Net: full room refuses a third player", test_net_full_room_refuses_a_third_player },
        { "Net: bad address or code fails fast", test_net_invalid_address_and_code_fail_fast },
        { "Net: host sees a player leave", test_net_disconnect_is_seen_by_host },
        { "Net: latency is measured by ping", test_net_latency_is_measured },
        { "Stress: random play, invariants every frame", test_stress_world_random_play },
        { "Stress: 200 start/pause/menu restarts", test_stress_game_restarts },
    };

    int passed = 0, failed = 0, notTested = 0;
    for (const TestCase& t : tests)
    {
        g_checksFailed = 0;
        std::string status;
        std::string detail;
        try
        {
            t.fn();
            status = g_checksFailed ? "FAIL" : "PASS";
        }
        catch (const Skip& s)
        {
            status = "NOT TESTED";
            detail = s.why;
        }
        catch (const std::exception& e)
        {
            status = "FAIL";
            detail = std::string("exception: ") + e.what();
        }

        if (status == "PASS") ++passed;
        else if (status == "FAIL") ++failed;
        else ++notTested;

        std::cout << status << "\t" << t.name;
        if (!detail.empty()) std::cout << "\t(" << detail << ")";
        std::cout << "\n";
    }

    std::cout << "\nTotal " << (passed + failed + notTested) << ": PASS " << passed
              << ", FAIL " << failed << ", NOT TESTED " << notTested << "\n";
    return failed ? 1 : 0;
}
