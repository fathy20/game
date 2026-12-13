#pragma once
#include "SFML/Graphics.hpp"
#include "Config.h"
#include "PowerUps.h"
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
    int owner = 0;            // index of the player who fired / owns this entity (0 or 1)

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

inline Color powerUpColor(PowerUpType t)
{
    switch (t)
    {
    case PowerUpType::ExtraLife:   return Color(255, 80, 80);
    case PowerUpType::Shield:      return Color(80, 220, 255);
    case PowerUpType::DoubleShot:  return Color(255, 230, 60);
    case PowerUpType::TripleShot:  return Color(255, 150, 40);
    case PowerUpType::RapidFire:   return Color(245, 245, 245);
    case PowerUpType::ExtraBomb:   return Color(90, 220, 90);
    case PowerUpType::DoubleScore: return Color(255, 215, 0);
    case PowerUpType::SlowMotion:  return Color(190, 110, 255);
    case PowerUpType::SpeedBoost:  return Color(60, 140, 255);
    case PowerUpType::Laser:       return Color(255, 60, 220);
    default:                       return Color::White;
    }
}

// A power-up that falls straight down, or the golden Mystery Box. It has no sprite sheet.
// Each type has its own colour and icon shape (circle, triangle, square or diamond), a
// pulsing ring, and it blinks for the last 3 seconds before it disappears after 12 s.
class GiftItem : public Entity
{
public:
    PowerUpType type = PowerUpType::Shield;
    bool mystery = false;   // true = the golden Mystery Box (type is chosen when it is picked up)
    int age = 0;            // frames since it dropped

    GiftItem() : Entity(EntityKind::Gift) {}

    void update() override
    {
        y += GIFT_FALL_SPEED;
        ++age;
        if (y > H || age >= POWERUP_LIFETIME_FRAMES) life = false;
    }

    bool flashing() const
    {
        return age >= POWERUP_LIFETIME_FRAMES - POWERUP_FLASH_FRAMES && (age / 8) % 2 == 0;
    }

    void draw(RenderWindow& app) const override
    {
        if (flashing()) return;   // blink warning: hidden on alternate 8-frame blocks

        float s = R * (1.f + 0.12f * std::sin(age * 0.1f));   // gentle pulse
        Color c = mystery ? Color(255, 200, 0) : powerUpColor(type);

        CircleShape ring(s + 5.f);
        ring.setOrigin(Vector2f(s + 5.f, s + 5.f));
        ring.setPosition(Vector2f(x, y));
        ring.setFillColor(Color::Transparent);
        ring.setOutlineColor(c);
        ring.setOutlineThickness(2.f);
        app.draw(ring);

        if (mystery)
        {
            RectangleShape box(Vector2f(s * 2.f, s * 2.f));
            box.setOrigin(Vector2f(s, s));
            box.setPosition(Vector2f(x, y));
            box.setFillColor(c);
            box.setOutlineColor(Color::White);
            box.setOutlineThickness(2.f);
            app.draw(box);
            return;
        }

        switch (static_cast<int>(type) % 4)   // unique icon shape per type
        {
        case 0:
        {
            CircleShape d(s);
            d.setOrigin(Vector2f(s, s));
            d.setPosition(Vector2f(x, y));
            d.setFillColor(c);
            app.draw(d);
            break;
        }
        case 1:
        {
            ConvexShape t(3);
            t.setPoint(0, Vector2f(0.f, -s));
            t.setPoint(1, Vector2f(s, s));
            t.setPoint(2, Vector2f(-s, s));
            t.setPosition(Vector2f(x, y));
            t.setFillColor(c);
            app.draw(t);
            break;
        }
        case 2:
        {
            RectangleShape q(Vector2f(s * 2.f, s * 2.f));
            q.setOrigin(Vector2f(s, s));
            q.setPosition(Vector2f(x, y));
            q.setFillColor(c);
            app.draw(q);
            break;
        }
        default:
        {
            ConvexShape d(4);
            d.setPoint(0, Vector2f(0.f, -s));
            d.setPoint(1, Vector2f(s, 0.f));
            d.setPoint(2, Vector2f(0.f, s));
            d.setPoint(3, Vector2f(-s, 0.f));
            d.setPosition(Vector2f(x, y));
            d.setFillColor(c);
            app.draw(d);
        }
        }
    }
};

class Bullet : public Entity
{
public:
    bool homing = false;   // Advanced shot: steers toward the nearest asteroid (set by World)
    float scale = 1.f;     // Bigger shot is drawn larger (its hit radius is also larger)

    Bullet() : Entity(EntityKind::Bullet) {}

    void update() override
    {
        dx = std::cos(angle * DEGTORAD) * 6.f;
        dy = std::sin(angle * DEGTORAD) * 6.f;
        x += dx;
        y += dy;
        if (x > W || x < 0 || y > H || y < 0) life = false;
    }

    void draw(RenderWindow& app) const override
    {
        anim->sprite->setScale(Vector2f(scale, scale));
        Entity::draw(app);
    }
};

// Explosion keeps its own timer so every blast plays independently,
// even though all explosions share one Animation object.
class Explosion : public Entity
{
public:
    float age = 0.f;
    bool shipBlast = false;   // true for the big explosion when a ship is destroyed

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
    bool speedBoost = false;   // set by World while the Speed Boost power-up is active
    int index = 0;             // 0 = Player 1 (cyan), 1 = Player 2 (orange)
    bool active = true;        // false while the player is a spectator (out of lives)

    // Tint the shared ship sprite per player before drawing.
    void draw(RenderWindow& app) const override
    {
        if (!active) return;
        anim->sprite->setColor(index == 0 ? Color(90, 230, 255) : Color(255, 150, 40));
        Entity::draw(app);
    }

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

        const float maxSpeed = speedBoost ? 22.f : 15.f;   // Speed Boost raises the cap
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
