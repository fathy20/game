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
        startLevel();
    }

    void update()
    {
        for (auto& e : entities)
        {
            e->update();
            if (e->kind != EntityKind::Explosion) e->anim->update();
        }

        ship->update();
        ship->anim = factory.shipAnimation(ship->thrust);
        ship->anim->update();

        resolveBulletHits();
        resolveShipCollisions();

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

    // Used by the Blaster strategy.
    void fireBullet()
    {
        spawned.push_back(factory.createBullet(*ship));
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
};
