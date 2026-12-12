#pragma once
#include "Config.h"
#include "Entities.h"
#include "EntityFactory.h"
#include "Observer.h"
#include "PowerUps.h"
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <vector>

// World owns the ship and every asteroid, bullet, explosion and power-up. It runs the
// physics and collisions, reports what happened to observers, and handles levels,
// bombs, lives and power-up effects. It never draws HUD text or reads the keyboard.
class World
{
public:
    static constexpr int TYPES = static_cast<int>(PowerUpType::Count);

    World(EntityFactory& f, GameSubject& s) : factory(f), subject(s) {}

    void newGame()
    {
        entities.clear();
        spawned.clear();
        ship = factory.createPlayer();
        level = 0;
        bombs = START_BOMBS;
        lives = START_LIVES;
        gameOver = false;
        std::fill(std::begin(timers), std::end(timers), 0);
        framesSinceDrop = POWERUP_MIN_GAP_FRAMES;
        lastPicked = PowerUpType::Count;
        lastPickedFrames = 0;
        startLevel();
    }

    void update()
    {
        if (gameOver) return;

        // Slow motion lowers the speed of asteroids only.
        float asteroidSpeed = timerOf(PowerUpType::SlowMotion) > 0 ? SLOW_SCALE : 1.f;
        for (auto& e : entities)
        {
            if (e->kind == EntityKind::Asteroid) e->speedScale = asteroidSpeed;
            e->update();
            if (e->kind != EntityKind::Explosion && e->anim) e->anim->update();
        }

        ship->speedBoost = timerOf(PowerUpType::SpeedBoost) > 0;
        ship->update();
        ship->anim = factory.shipAnimation(ship->thrust);
        ship->anim->update();

        tickTimers();
        if (lastPickedFrames > 0) --lastPickedFrames;
        if (framesSinceDrop < POWERUP_MIN_GAP_FRAMES) ++framesSinceDrop;

        resolveBulletHits();
        resolveShipCollisions();
        resolveGiftPickups();

        if (std::rand() % 150 == 0)
            spawned.push_back(factory.createBigAsteroid(0.f, static_cast<float>(std::rand() % H)));

        // Advanced levels also drop power-ups from the top of the screen now and then.
        if (level >= 3 && std::rand() % 900 == 0 && giftsOnScreen() < MAX_GIFTS_ON_SCREEN)
            trySpawnGift(static_cast<float>(std::rand() % W), 0.f);

        flushSpawned();
        removeDead();

        if (countAsteroids() == 0)
        {
            bombs = std::min(bombs + 1, MAX_BOMBS);   // reward for clearing a level
            startLevel();
        }
    }

    void draw(RenderWindow& window) const
    {
        for (const auto& e : entities) e->draw(window);
        if (ship) ship->draw(window);
    }

    // Used by the Blaster strategy. Double Shot fires two bullets side by side; Triple Shot
    // fires three in a fan.
    void fireBullet()
    {
        if (timerOf(PowerUpType::TripleShot) > 0)
        {
            for (float offset : { -SPREAD_ANGLE, 0.f, SPREAD_ANGLE })
            {
                auto b = factory.createBullet(*ship);
                b->angle += offset;
                spawned.push_back(std::move(b));
            }
        }
        else if (timerOf(PowerUpType::DoubleShot) > 0)
        {
            const float rad = ship->angle * DEGTORAD;
            for (float side : { -1.f, 1.f })
            {
                auto b = factory.createBullet(*ship);
                b->x += -std::sin(rad) * 8.f * side;   // 8 px to each side of the nose
                b->y += std::cos(rad) * 8.f * side;
                spawned.push_back(std::move(b));
            }
        }
        else
        {
            spawned.push_back(factory.createBullet(*ship));
        }
        subject.notifyObservers(GameEvent::BulletFired);
    }

    // Used by the Laser strategy: an instant beam from the ship that destroys every asteroid
    // it touches along its path.
    void fireLaser()
    {
        const float rad = ship->angle * DEGTORAD;
        const float dirX = std::cos(rad), dirY = std::sin(rad);
        for (auto& a : entities)
        {
            if (a->kind != EntityKind::Asteroid || !a->life) continue;
            float px = a->x - ship->x, py = a->y - ship->y;
            float along = px * dirX + py * dirY;                 // distance in front of the ship
            float across = std::fabs(-px * dirY + py * dirX);    // distance from the beam centre line
            if (along > 0.f && across < a->R) destroyAsteroid(*a, true);
        }
        flushSpawned();
        removeDead();
        subject.notifyObservers(GameEvent::BulletFired);
    }

    // Used by the Bomb strategy. Returns false when no bombs are left.
    bool detonateBomb()
    {
        if (bombs <= 0) return false;
        --bombs;
        subject.notifyObservers(GameEvent::BombDetonated);
        for (auto& e : entities)
            if (e->kind == EntityKind::Asteroid && e->life) destroyAsteroid(*e, false);
        flushSpawned();
        removeDead();
        return true;
    }

    Player& getShip() { return *ship; }
    int getLevel() const { return level; }
    int getBombs() const { return bombs; }
    int getLives() const { return lives; }
    bool isGameOver() const { return gameOver; }

    // Frames left on a timed power-up (0 = not active).
    int timerOf(PowerUpType t) const { return timers[static_cast<int>(t)]; }
    bool isActive(PowerUpType t) const { return timerOf(t) > 0; }

    // The power-up picked up most recently, shown on the HUD for a short time.
    PowerUpType getLastPicked() const { return lastPicked; }
    int getLastPickedFrames() const { return lastPickedFrames; }

    friend struct WorldTestAccess;  // test-only access, see tests/GameTests.cpp

private:
    static constexpr int MAX_GIFTS_ON_SCREEN = 3;
    static constexpr int PICKED_BANNER_FRAMES = 2 * SECONDS_PER_FRAME_RATE;

    void startLevel()
    {
        ++level;
        int count = std::min(3 + level * 2, 20);
        for (int i = 0; i < count; i++)
        {
            float x = 0.f, y = 0.f;
            do
            {
                x = static_cast<float>(std::rand() % W);
                y = static_cast<float>(std::rand() % H);
            } while (std::abs(x - ship->x) < 200.f && std::abs(y - ship->y) < 200.f);
            spawned.push_back(factory.createBigAsteroid(x, y));
        }
        // Every fifth level starts with a golden Mystery Box falling from the top.
        if (level % MYSTERY_BOX_EVERY_LEVELS == 0)
            spawned.push_back(factory.createMysteryBox(static_cast<float>(std::rand() % W), 0.f));
        flushSpawned();
        if (level > 1) subject.notifyObservers(GameEvent::LevelUp, level);
    }

    // Asteroids are destroyed here; new explosions/asteroids go to `spawned`
    // so `entities` is never modified while it is being iterated.
    void destroyAsteroid(Entity& a, bool split)
    {
        a.life = false;
        spawned.push_back(factory.createExplosion(a.x, a.y, false));

        bool big = a.R > SMALL_ASTEROID_RADIUS;
        int points = big ? POINTS_BIG_ASTEROID : POINTS_SMALL_ASTEROID;
        if (timerOf(PowerUpType::DoubleScore) > 0) points *= 2;
        subject.notifyObservers(GameEvent::AsteroidDestroyed, points);

        if (split && big)
            for (int i = 0; i < 2; i++)
                spawned.push_back(factory.createSmallAsteroid(a.x, a.y));

        // Drop chance grows with the level (see powerUpDropPercent), with a minimum gap between drops.
        if (framesSinceDrop >= POWERUP_MIN_GAP_FRAMES && std::rand() % 100 < powerUpDropPercent(level)
            && giftsOnScreen() < MAX_GIFTS_ON_SCREEN)
            trySpawnGift(a.x, a.y);
    }

    void trySpawnGift(float x, float y)
    {
        // Only types whose unlock level has been reached can drop.
        std::vector<PowerUpType> eligible;
        for (int t = 0; t < TYPES; ++t)
            if (powerUpUnlockLevel(static_cast<PowerUpType>(t)) <= level)
                eligible.push_back(static_cast<PowerUpType>(t));
        if (eligible.empty()) return;

        PowerUpType pick = eligible[static_cast<std::size_t>(std::rand()) % eligible.size()];
        spawned.push_back(factory.createGift(x, y, pick));
        framesSinceDrop = 0;
    }

    int giftsOnScreen() const
    {
        return static_cast<int>(std::count_if(entities.begin(), entities.end(),
            [](const std::unique_ptr<Entity>& e) { return e->kind == EntityKind::Gift && e->life; }));
    }

    // Picking up a power-up: it disappears and its effect starts. The Mystery Box picks a random type.
    void resolveGiftPickups()
    {
        for (auto& g : entities)
        {
            if (g->kind != EntityKind::Gift || !g->life || !isCollide(*ship, *g)) continue;
            g->life = false;
            const GiftItem& item = static_cast<const GiftItem&>(*g);
            PowerUpType type = item.mystery
                ? static_cast<PowerUpType>(std::rand() % TYPES)
                : item.type;
            applyPowerUp(type);
            lastPicked = type;
            lastPickedFrames = PICKED_BANNER_FRAMES;
            subject.notifyObservers(GameEvent::GiftCollected, static_cast<int>(type));
        }
    }

    // Applies one power-up. Limits: lives and bombs are capped; a timed effect that is
    // picked again only refreshes to its full duration (it never stacks beyond that); weapon
    // effects replace each other.
    void applyPowerUp(PowerUpType t)
    {
        if (t == PowerUpType::ExtraLife) { lives = std::min(lives + 1, MAX_LIVES); return; }
        if (t == PowerUpType::ExtraBomb) { bombs = std::min(bombs + 1, MAX_BOMBS); return; }

        if (isWeaponGroup(t))
            for (PowerUpType other : { PowerUpType::DoubleShot, PowerUpType::TripleShot, PowerUpType::Laser })
                if (other != t) timers[static_cast<int>(other)] = 0;

        timers[static_cast<int>(t)] = powerUpDurationFrames(t);
    }

    void tickTimers()
    {
        for (int& frames : timers)
            if (frames > 0) --frames;
    }

    void resolveBulletHits()
    {
        for (auto& b : entities)
        {
            if (b->kind != EntityKind::Bullet || !b->life) continue;
            for (auto& a : entities)
            {
                if (a->kind == EntityKind::Asteroid && a->life && isCollide(*a, *b))
                {
                    b->life = false;
                    destroyAsteroid(*a, true);
                    break;
                }
            }
        }
    }

    void resolveShipCollisions()
    {
        for (auto& a : entities)
        {
            if (a->kind == EntityKind::Asteroid && a->life && isCollide(*ship, *a))
            {
                a->life = false;
                if (timerOf(PowerUpType::Shield) > 0)
                {
                    // The shield protects the ship for its whole duration: no life is lost.
                    spawned.push_back(factory.createExplosion(a->x, a->y, false));
                    continue;
                }

                spawned.push_back(factory.createExplosion(ship->x, ship->y, true));
                --lives;
                subject.notifyObservers(GameEvent::ShipHit);
                if (lives <= 0)
                {
                    lives = 0;
                    gameOver = true;
                    return;
                }
                ship->settings(factory.shipAnimation(false), W / 2.f, H / 2.f, 0.f, SHIP_RADIUS);
                ship->dx = ship->dy = 0.f;
            }
        }
    }

    int countAsteroids() const
    {
        return static_cast<int>(std::count_if(entities.begin(), entities.end(),
            [](const std::unique_ptr<Entity>& e) {
                return e->kind == EntityKind::Asteroid && e->life;
            }));
    }

    void flushSpawned()
    {
        for (auto& e : spawned) entities.push_back(std::move(e));
        spawned.clear();
    }

    void removeDead()
    {
        entities.erase(std::remove_if(entities.begin(), entities.end(),
                           [](const std::unique_ptr<Entity>& e) { return !e->life; }),
                       entities.end());
    }

    EntityFactory& factory;
    GameSubject& subject;
    std::vector<std::unique_ptr<Entity>> entities;
    std::vector<std::unique_ptr<Entity>> spawned;
    std::unique_ptr<Player> ship;
    int level = 0;
    int bombs = 0;
    int lives = START_LIVES;
    bool gameOver = false;
    int timers[TYPES] = {};
    int framesSinceDrop = POWERUP_MIN_GAP_FRAMES;
    PowerUpType lastPicked = PowerUpType::Count;
    int lastPickedFrames = 0;
};
