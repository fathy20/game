#pragma once
#include "SFML/Graphics.hpp"
#include "Config.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <vector>

using namespace sf;

// Sprite-sheet animation. Owns the Sprite; the Texture must outlive it.
class Animation
{
public:
    float Frame = 0.f, speed = 0.f;
    std::unique_ptr<Sprite> sprite;
    std::vector<IntRect> frames;

    Animation() = default;

    Animation(Texture& t, int x, int y, int w, int h, int count, float Speed)
        : speed(Speed)
    {
        for (int i = 0; i < count; i++)
            frames.push_back(IntRect({ x + i * w, y }, { w, h }));
        sprite = std::make_unique<Sprite>(t);
        sprite->setOrigin(Vector2f(w / 2.f, h / 2.f));
        sprite->setTextureRect(frames[0]);
    }

    void update()
    {
        Frame += speed;
        int n = static_cast<int>(frames.size());
        if (Frame >= n) Frame -= n;
        if (n > 0) sprite->setTextureRect(frames[static_cast<int>(Frame)]);
    }
};

enum class EntityKind { Asteroid, Bullet, Explosion, Player, Gift };

inline void wrapPosition(float& x, float& y)
{
    if (x > W) x = 0;
    if (x < 0) x = W;
    if (y > H) y = 0;
    if (y < 0) y = H;
}

// Base type for everything that lives in the game world.
class Entity
{
public:
    float x = 0, y = 0, dx = 0, dy = 0, R = 1, angle = 0;
    bool life = true;
    const EntityKind kind;
    Animation* anim = nullptr;

    explicit Entity(EntityKind k) : kind(k) {}
    virtual ~Entity() = default;

    void settings(Animation* a, float X, float Y, float Angle = 0, float radius = 1)
    {
        anim = a;
        x = X;
        y = Y;
        angle = Angle;
        R = radius;
    }

    float speedScale = 1.f;   // 1 = normal speed; the slow-motion gift lowers it

    virtual void update() {}

    virtual void draw(RenderWindow& app) const
    {
        anim->sprite->setPosition(Vector2f(x, y));
        anim->sprite->setRotation(degrees(angle + 90));
        app.draw(*anim->sprite);
    }
};

class Asteroid : public Entity
{
public:
    Asteroid() : Entity(EntityKind::Asteroid)
    {
        dx = static_cast<float>(std::rand() % 8 - 4);
        dy = static_cast<float>(std::rand() % 8 - 4);
    }

    void update() override
    {
        x += dx * speedScale;
        y += dy * speedScale;
        wrapPosition(x, y);
    }
};

// A gift (power-up) that falls straight down. It has no sprite sheet; it is drawn as a
// coloured disc. type: 0 = shield, 1 = spread shot, 2 = slow motion.
class GiftItem : public Entity
{
public:
    int type = 0;

    GiftItem() : Entity(EntityKind::Gift) {}

    void update() override
    {
        y += GIFT_FALL_SPEED;
        if (y > H) life = false;
    }

    void draw(RenderWindow& app) const override
    {
        CircleShape disc(R);
        disc.setOrigin(Vector2f(R, R));
        disc.setPosition(Vector2f(x, y));
        disc.setFillColor(type == 0 ? Color(80, 200, 255)
                        : type == 1 ? Color(255, 150, 40)
                                    : Color(190, 110, 255));
        app.draw(disc);
    }
};

class Bullet : public Entity
{
public:
    Bullet() : Entity(EntityKind::Bullet) {}

    void update() override
    {
        dx = std::cos(angle * DEGTORAD) * 6.f;
        dy = std::sin(angle * DEGTORAD) * 6.f;
        x += dx;
        y += dy;
        if (x > W || x < 0 || y > H || y < 0) life = false;
    }
};

// Explosion keeps its own timer so every blast plays independently,
// even though all explosions share one Animation object.
class Explosion : public Entity
{
public:
    float age = 0.f;

    Explosion() : Entity(EntityKind::Explosion) {}

    void update() override
    {
        age += anim->speed;
        if (age >= anim->frames.size()) life = false;
    }

    void draw(RenderWindow& app) const override
    {
        std::size_t idx = std::min(static_cast<std::size_t>(age), anim->frames.size() - 1);
        anim->sprite->setTextureRect(anim->frames[idx]);
        Entity::draw(app);
    }
};

class Player : public Entity
{
public:
    bool thrust = false;    // Up: push forward
    bool reverse = false;   // Down: push backward (reverse thrust)

    Player() : Entity(EntityKind::Player) {}

    void update() override
    {
        if (thrust)
        {
            dx += std::cos(angle * DEGTORAD) * 0.2f;
            dy += std::sin(angle * DEGTORAD) * 0.2f;
        }
        if (reverse)
        {
            // Reverse thrust is weaker than forward thrust and pushes opposite to the nose.
            dx -= std::cos(angle * DEGTORAD) * 0.12f;
            dy -= std::sin(angle * DEGTORAD) * 0.12f;
        }
        if (!thrust && !reverse)
        {
            dx *= 0.99f;
            dy *= 0.99f;
        }

        const float maxSpeed = 15.f;
        float speed = std::sqrt(dx * dx + dy * dy);
        if (speed > maxSpeed)
        {
            dx *= maxSpeed / speed;
            dy *= maxSpeed / speed;
        }

        x += dx;
        y += dy;
        wrapPosition(x, y);
    }
};

inline bool isCollide(const Entity& a, const Entity& b)
{
    return (b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) <
           (a.R + b.R) * (a.R + b.R);
}
