#pragma once
#include "Config.h"
#include "Entities.h"
#include "EntityFactory.h"
#include "Observer.h"
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <vector>

// World owns the ship and every asteroid, bullet and explosion. It runs the
// physics and collisions, reports what happened to observers, and handles
// levels and bombs. It never draws HUD text or reads the keyboard.
class World
{
public:
    World(EntityFactory& f, GameSubject& s) : factory(f), subject(s) {}

    void newGame()
    {
        entities.clear();
        spawned.clear();
        ship = factory.createPlayer();
        level = 0;
        bombs = START_BOMBS;
        shieldFrames = spreadFrames = slowFrames = 0;
        startLevel();
    }

    void update()
    {
        // Slow motion lowers the speed of asteroids only.
        float asteroidSpeed = slowFrames > 0 ? SLOW_SCALE : 1.f;
        for (auto& e : entities)
        {
            if (e->kind == EntityKind::Asteroid) e->speedScale = asteroidSpeed;
            e->update();
            if (e->kind != EntityKind::Explosion && e->anim) e->anim->update();
        }

        ship->update();
        ship->anim = factory.shipAnimation(ship->thrust);
        ship->anim->update();

        if (shieldFrames > 0) --shieldFrames;
        if (spreadFrames > 0) --spreadFrames;
        if (slowFrames > 0) --slowFrames;

        resolveBulletHits();
        resolveShipCollisions();
        resolveGiftPickups();

        if (std::rand() % 150 == 0)
            spawned.push_back(factory.createBigAsteroid(0.f, static_cast<float>(std::rand() % H)));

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

    // Used by the Blaster strategy. With the spread gift active, fires three bullets in a fan.
    void fireBullet()
    {
        if (spreadFrames > 0)
        {
            for (float offset : { -SPREAD_ANGLE, 0.f, SPREAD_ANGLE })
            {
                auto b = factory.createBullet(*ship);
                b->angle += offset;
                spawned.push_back(std::move(b));
            }
        }
        else
        {
            spawned.push_back(factory.createBullet(*ship));
        }
        subject.notifyObservers(GameEvent::BulletFired);
    }

    int getShieldFrames() const { return shieldFrames; }
    int getSpreadFrames() const { return spreadFrames; }
    int getSlowFrames() const { return slowFrames; }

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

    friend struct WorldTestAccess;  // test-only access, see tests/GameTests.cpp

private:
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
        subject.notifyObservers(GameEvent::AsteroidDestroyed,
                                big ? POINTS_BIG_ASTEROID : POINTS_SMALL_ASTEROID);

        if (split && big)
            for (int i = 0; i < 2; i++)
                spawned.push_back(factory.createSmallAsteroid(a.x, a.y));

        if (std::rand() % 100 < GIFT_DROP_PERCENT)
            spawned.push_back(factory.createGift(a.x, a.y, std::rand() % 3));
    }

    // Picking up a gift is handled here: the gift disappears and its effect starts.
    void resolveGiftPickups()
    {
        for (auto& g : entities)
        {
            if (g->kind != EntityKind::Gift || !g->life || !isCollide(*ship, *g)) continue;
            g->life = false;
            applyGift(static_cast<GiftItem&>(*g).type);
            subject.notifyObservers(GameEvent::GiftCollected);
        }
    }

    void applyGift(int type)
    {
        if (type == 0) shieldFrames = GIFT_EFFECT_FRAMES;
        else if (type == 1) spreadFrames = GIFT_EFFECT_FRAMES;
        else slowFrames = SLOW_EFFECT_FRAMES;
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
                if (shieldFrames > 0)
                {
                    // The shield takes this hit and is used up. The ship is not reset.
                    shieldFrames = 0;
                    spawned.push_back(factory.createExplosion(a->x, a->y, false));
                    continue;
                }
                spawned.push_back(factory.createExplosion(ship->x, ship->y, true));
                ship->settings(factory.shipAnimation(false), W / 2.f, H / 2.f, 0.f, SHIP_RADIUS);
                ship->dx = ship->dy = 0.f;
                subject.notifyObservers(GameEvent::ShipHit);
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
    int shieldFrames = 0;
    int spreadFrames = 0;
    int slowFrames = 0;
};
