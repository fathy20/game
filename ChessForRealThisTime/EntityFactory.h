#pragma once
#include "Config.h"
#include "Entities.h"
#include <cstdlib>
#include <memory>

// Animations shared by all entities of a given kind.
struct SpriteSet
{
    Animation* rock;
    Animation* rockSmall;
    Animation* bullet;
    Animation* explosion;
    Animation* shipExplosion;
    Animation* ship;
    Animation* shipThrust;
};

// Factory: the only place that knows how each entity is created and configured.
// World and the weapons ask for entities by intent and never call `new` themselves.
class EntityFactory
{
public:
    explicit EntityFactory(SpriteSet s) : sprites(s) {}

    // Player 0 starts left of centre, player 1 right of centre (one player: centre).
    std::unique_ptr<Player> createPlayer(int index = 0) const
    {
        auto p = std::make_unique<Player>();
        float x = W / 2.f + (index == 0 ? -60.f : 60.f);
        p->settings(sprites.ship, x, H / 2.f, 0.f, SHIP_RADIUS);
        p->index = index;
        return p;
    }

    std::unique_ptr<Entity> createBigAsteroid(float x, float y) const
    {
        auto a = std::make_unique<Asteroid>();
        a->settings(sprites.rock, x, y, static_cast<float>(std::rand() % 360), BIG_ASTEROID_RADIUS);
        return a;
    }

    std::unique_ptr<Entity> createSmallAsteroid(float x, float y) const
    {
        auto a = std::make_unique<Asteroid>();
        a->settings(sprites.rockSmall, x, y, static_cast<float>(std::rand() % 360), SMALL_ASTEROID_RADIUS);
        return a;
    }

    std::unique_ptr<Entity> createBullet(const Player& ship) const
    {
        auto b = std::make_unique<Bullet>();
        b->settings(sprites.bullet, ship.x, ship.y, ship.angle, BULLET_RADIUS);
        return b;
    }

    // A power-up drop of a known type.
    std::unique_ptr<Entity> createGift(float x, float y, PowerUpType type) const
    {
        auto g = std::make_unique<GiftItem>();
        g->settings(nullptr, x, y, 0.f, GIFT_RADIUS);   // power-ups have no sprite sheet
        g->type = type;
        return g;
    }

    // The golden Mystery Box. Its content is chosen when it is picked up.
    std::unique_ptr<Entity> createMysteryBox(float x, float y) const
    {
        auto g = std::make_unique<GiftItem>();
        g->settings(nullptr, x, y, 0.f, GIFT_RADIUS + 4.f);
        g->mystery = true;
        return g;
    }

    std::unique_ptr<Entity> createExplosion(float x, float y, bool shipBlast) const
    {
        auto e = std::make_unique<Explosion>();
        e->settings(shipBlast ? sprites.shipExplosion : sprites.explosion, x, y);
        e->shipBlast = shipBlast;
        return e;
    }

    Animation* shipAnimation(bool thrusting) const
    {
        return thrusting ? sprites.shipThrust : sprites.ship;
    }

private:
    SpriteSet sprites;
};
