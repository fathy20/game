#pragma once
#include "Config.h"
#include "Entities.h"
#include "EntityFactory.h"
#include "Observer.h"
#include "PowerUps.h"
#include <SFML/Network.hpp>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <vector>

// Everything one player owns: lives, bombs, score and active power-ups.
struct PlayerState
{
    int lives = START_LIVES;
    int bombs = START_BOMBS;
    int score = 0;
    int timers[static_cast<int>(PowerUpType::Count)] = {};
    bool spectator = false;                       // true after the last life is lost
    PowerUpType lastPicked = PowerUpType::Count;
    int lastPickedFrames = 0;
    int fireCooldown = 0;                         // frames until the next Rapid Fire shot
    int shotMode = 0;                             // 0 standard, 1 Medium, 2 Bigger, 3 Advanced (single-player keys 3-5)
};

// World owns the ships and every asteroid, bullet, explosion and power-up. It runs the
// physics and collisions, reports events to observers, and handles levels, bombs, lives and
// power-ups for one or two players. It never draws HUD text or reads the keyboard.
//
// Two players share one world: they share asteroids and levels, but each has their own
// ship, lives, bombs, score and power-ups. Friendly fire is disabled: bullets only hit
// asteroids, and ships never damage each other.
//
// In multiplayer the host runs the simulation and sends snapshots (writeSnapshot). The client
// never simulates; it calls readSnapshot to rebuild the same entities for drawing.
class World
{
public:
    static constexpr int TYPES = static_cast<int>(PowerUpType::Count);
    static constexpr int MAX_PLAYERS = 2;

    World(EntityFactory& f, GameSubject& s, int players = 1) : factory(f), subject(s)
    {
        setPlayerCount(players);
    }

    void setPlayerCount(int n)
    {
        playerCount = std::max(1, std::min(n, MAX_PLAYERS));
        players.assign(playerCount, PlayerState());
        ships.clear();
        for (int i = 0; i < playerCount; ++i) ships.push_back(factory.createPlayer(i));
    }

    int getPlayerCount() const { return playerCount; }

    void newGame()
    {
        entities.clear();
        spawned.clear();
        level = 0;
        gameOver = false;
        framesSinceDrop = POWERUP_MIN_GAP_FRAMES;
        for (int i = 0; i < playerCount; ++i)
        {
            players[i] = PlayerState();
            ships[i] = factory.createPlayer(i);
            if (playerCount == 1) ships[i]->settings(ships[i]->anim, W / 2.f, H / 2.f, 0.f, SHIP_RADIUS);
        }
        startLevel();
    }

    void update()
    {
        if (gameOver) return;

        // Slow motion lowers the speed of asteroids for everyone; the player who collected it owns it.
        float asteroidSpeed = anyActive(PowerUpType::SlowMotion) ? SLOW_SCALE : 1.f;

        // Advanced shots turn a few degrees per frame toward the nearest asteroid within 400 px.
        for (auto& b : entities)
        {
            if (b->kind != EntityKind::Bullet || !b->life) continue;
            Bullet& shot = static_cast<Bullet&>(*b);
            if (!shot.homing) continue;
            Entity* target = nullptr;
            float best = 400.f * 400.f;
            for (auto& a : entities)
            {
                if (a->kind != EntityKind::Asteroid || !a->life) continue;
                float ddx = a->x - shot.x, ddy = a->y - shot.y, d2 = ddx * ddx + ddy * ddy;
                if (d2 < best) { best = d2; target = a.get(); }
            }
            if (!target) continue;
            float wanted = std::atan2(target->y - shot.y, target->x - shot.x) / DEGTORAD;
            float diff = std::fmod(wanted - shot.angle + 540.f, 360.f) - 180.f;
            shot.angle += std::max(-5.f, std::min(5.f, diff));
        }
        for (auto& e : entities)
        {
            if (e->kind == EntityKind::Asteroid) e->speedScale = asteroidSpeed;
            e->update();
            if (e->kind != EntityKind::Explosion && e->anim) e->anim->update();
        }

        for (int i = 0; i < playerCount; ++i)
        {
            if (players[i].spectator) continue;
            Player& ship = *ships[i];
            ship.speedBoost = timerOf(PowerUpType::SpeedBoost, i) > 0;
            ship.update();
            ship.anim = factory.shipAnimation(ship.thrust);
            ship.anim->update();
        }

        for (int i = 0; i < playerCount; ++i)
        {
            tickTimers(players[i]);
            if (players[i].fireCooldown > 0) --players[i].fireCooldown;
        }
        for (int i = 0; i < playerCount; ++i)
            if (players[i].lastPickedFrames > 0) --players[i].lastPickedFrames;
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

        // Players who have run out of lives become spectators. The game ends when all of them are.
        bool everyoneOut = true;
        for (int i = 0; i < playerCount; ++i)
        {
            if (players[i].lives <= 0)
            {
                players[i].spectator = true;
                ships[i]->active = false;
            }
            if (!players[i].spectator) everyoneOut = false;
        }
        if (everyoneOut) gameOver = true;

        if (!gameOver && countAsteroids() == 0)
        {
            for (auto& p : players) if (!p.spectator) p.bombs = std::min(p.bombs + 1, MAX_BOMBS);   // shared reward
            startLevel();
        }
    }

    void draw(RenderWindow& window) const
    {
        for (const auto& e : entities) e->draw(window);
        for (int i = 0; i < playerCount; ++i)
            if (!players[i].spectator) ships[i]->draw(window);
    }

    // Fires for one player. Double Shot fires two bullets side by side; Triple Shot a fan of three.
    // Bullets carry the owner's index, so the owner gets the points.
    void fireBullet(int p = 0)
    {
        if (!canAct(p)) return;
        const Player& ship = *ships[p];
        const int mode = players[p].shotMode;
        if (timerOf(PowerUpType::TripleShot, p) > 0 || mode == 1)   // Medium shot is a 3-bullet fan
        {
            for (float offset : { -SPREAD_ANGLE, 0.f, SPREAD_ANGLE })
                queueBullet(ship, ship.angle + offset, 0.f, p);
        }
        else if (timerOf(PowerUpType::DoubleShot, p) > 0)
        {
            const float rad = ship.angle * DEGTORAD;
            for (float side : { -1.f, 1.f })
                queueBullet(ship, ship.angle, 8.f * side, p, -std::sin(rad), std::cos(rad));
        }
        else
        {
            auto b = factory.createBullet(ship);
            b->owner = p;
            if (mode == 2)                       // Bigger: larger bullet with a larger hit radius
            {
                b->R = BULLET_RADIUS * 2.4f;
                static_cast<Bullet&>(*b).scale = 1.6f;
            }
            if (mode == 3) static_cast<Bullet&>(*b).homing = true;   // Advanced: steers to asteroids
            spawned.push_back(std::move(b));
        }
        subject.notifyObservers(GameEvent::BulletFired);
    }

    // Single-player shot choice: 0 standard, 1 Medium, 2 Bigger, 3 Advanced.
    void setShotMode(int p, int mode) { if (canAct(p)) players[p].shotMode = mode; }
    int getShotMode(int p = 0) const { return players[p].shotMode; }

    // Rapid Fire: while the fire key is held, shots repeat with a short gap (only if the power-up is active).
    void holdFire(int p, bool held)
    {
        if (!canAct(p) || !held || !isActive(PowerUpType::RapidFire, p) || players[p].fireCooldown > 0) return;
        fireBullet(p);
        players[p].fireCooldown = RAPID_FIRE_COOLDOWN_FRAMES;
    }

    // Laser: an instant beam from the ship that destroys every asteroid it touches.
    void fireLaser(int p = 0)
    {
        if (!canAct(p)) return;
        const Player& ship = *ships[p];
        const float rad = ship.angle * DEGTORAD;
        const float dirX = std::cos(rad), dirY = std::sin(rad);
        for (auto& a : entities)
        {
            if (a->kind != EntityKind::Asteroid || !a->life) continue;
            float px = a->x - ship.x, py = a->y - ship.y;
            float along = px * dirX + py * dirY;
            float across = std::fabs(-px * dirY + py * dirX);
            if (along > 0.f && across < a->R) destroyAsteroid(*a, true, p);
        }
        flushSpawned();
        removeDead();
        subject.notifyObservers(GameEvent::BulletFired);
    }

    // Returns false when this player has no bombs left (or is a spectator).
    bool detonateBomb(int p = 0)
    {
        if (!canAct(p) || players[p].bombs <= 0) return false;
        --players[p].bombs;
        subject.notifyObservers(GameEvent::BombDetonated);
        for (auto& e : entities)
            if (e->kind == EntityKind::Asteroid && e->life) destroyAsteroid(*e, false, p);
        flushSpawned();
        removeDead();
        return true;
    }

    Player& getShip(int p = 0) { return *ships[p]; }
    const Player& getShip(int p = 0) const { return *ships[p]; }
    int getLevel() const { return level; }
    int getBombs(int p = 0) const { return players[p].bombs; }
    int getLives(int p = 0) const { return players[p].lives; }
    int getScore(int p = 0) const { return players[p].score; }
    int getTeamScore() const
    {
        int total = 0;
        for (const auto& pl : players) total += pl.score;
        return total;
    }
    bool isSpectator(int p = 0) const { return players[p].spectator; }
    bool isGameOver() const { return gameOver; }

    // Frames left on a timed power-up (0 = not active).
    int timerOf(PowerUpType t, int p = 0) const { return players[p].timers[static_cast<int>(t)]; }
    bool isActive(PowerUpType t, int p = 0) const { return timerOf(t, p) > 0; }

    // The power-up picked up most recently by a player, shown on the HUD for a short time.
    PowerUpType getLastPicked(int p = 0) const { return players[p].lastPicked; }
    int getLastPickedFrames(int p = 0) const { return players[p].lastPickedFrames; }

    // ------------------------------------------------------------- snapshot (host -> client)
    // Writes everything a client needs to draw the current state.
    void writeSnapshot(sf::Packet& out) const
    {
        out << static_cast<std::int32_t>(level) << gameOver << static_cast<std::int32_t>(playerCount);
        for (const auto& pl : players)
        {
            out << static_cast<std::int32_t>(pl.lives) << static_cast<std::int32_t>(pl.bombs)
                << static_cast<std::int32_t>(pl.score) << pl.spectator
                << static_cast<std::int32_t>(pl.lastPicked) << static_cast<std::int32_t>(pl.lastPickedFrames);
            for (int t : pl.timers) out << static_cast<std::int32_t>(t);
        }
        for (const auto& s : ships)
            out << s->x << s->y << s->angle << s->dx << s->dy << s->thrust << s->reverse << s->active << s->speedBoost;

        std::uint32_t count = 0;
        for (const auto& e : entities) if (e->life) ++count;
        out << count;
        for (const auto& e : entities)
        {
            if (!e->life) continue;
            std::int32_t sub = 0;
            float extra = 0.f;
            if (e->kind == EntityKind::Gift)
            {
                const auto& g = static_cast<const GiftItem&>(*e);
                sub = static_cast<std::int32_t>(g.type) | (g.mystery ? 256 : 0);
                extra = static_cast<float>(g.age);
            }
            else if (e->kind == EntityKind::Explosion)
            {
                const auto& ex = static_cast<const Explosion&>(*e);
                extra = ex.age;
                sub = ex.shipBlast ? 1 : 0;
            }
            out << static_cast<std::uint8_t>(e->kind) << e->x << e->y << e->angle << e->dx << e->dy << e->R
                << static_cast<std::int32_t>(e->owner) << sub << extra;
        }
    }

    // Rebuilds the state from a snapshot. Used by the client; the client never simulates.
    bool readSnapshot(sf::Packet& in)
    {
        std::int32_t lvl = 0, count = 0;
        bool over = false;
        if (!(in >> lvl >> over >> count)) return false;
        if (count < 1 || count > MAX_PLAYERS) return false;
        if (count != playerCount) setPlayerCount(count);
        level = lvl;
        gameOver = over;
        for (auto& pl : players)
        {
            std::int32_t lives, bombs, score, lastPicked, lastFrames;
            bool spectator;
            if (!(in >> lives >> bombs >> score >> spectator >> lastPicked >> lastFrames)) return false;
            pl.lives = lives; pl.bombs = bombs; pl.score = score; pl.spectator = spectator;
            pl.lastPicked = static_cast<PowerUpType>(lastPicked); pl.lastPickedFrames = lastFrames;
            for (int& t : pl.timers) { std::int32_t v; if (!(in >> v)) return false; t = v; }
        }
        for (int i = 0; i < playerCount; ++i)
        {
            Player& s = *ships[i];
            if (!(in >> s.x >> s.y >> s.angle >> s.dx >> s.dy >> s.thrust >> s.reverse >> s.active >> s.speedBoost))
                return false;
            s.index = i;
        }

        std::uint32_t n = 0;
        if (!(in >> n) || n > 2000) return false;
        entities.clear();
        for (std::uint32_t k = 0; k < n; ++k)
        {
            std::uint8_t kind = 0;
            float x, y, angle, dx, dy, R, extra;
            std::int32_t owner, sub;
            if (!(in >> kind >> x >> y >> angle >> dx >> dy >> R >> owner >> sub >> extra)) return false;
            std::unique_ptr<Entity> e;
            switch (static_cast<EntityKind>(kind))
            {
            case EntityKind::Asteroid:
                e = (R > SMALL_ASTEROID_RADIUS) ? factory.createBigAsteroid(x, y) : factory.createSmallAsteroid(x, y);
                break;
            case EntityKind::Bullet:
                e = factory.createBullet(*ships[std::clamp(owner, 0, playerCount - 1)]);
                break;
            case EntityKind::Gift:
            {
                if (sub & 256)
                    e = factory.createMysteryBox(x, y);
                else
                    e = factory.createGift(x, y, static_cast<PowerUpType>(sub & 255));
                static_cast<GiftItem&>(*e).age = static_cast<int>(extra);
                break;
            }
            case EntityKind::Explosion:
            {
                e = factory.createExplosion(x, y, sub == 1);
                static_cast<Explosion&>(*e).age = extra;
                break;
            }
            default:
                continue;   // players are not stored as entities
            }
            e->x = x; e->y = y; e->angle = angle; e->dx = dx; e->dy = dy; e->R = R; e->owner = owner;
            entities.push_back(std::move(e));
        }
        return true;
    }

    friend struct WorldTestAccess;  // test-only access, see tests/GameTests.cpp

private:
    static constexpr int MAX_GIFTS_ON_SCREEN = 3;
    static constexpr int RAPID_FIRE_COOLDOWN_FRAMES = 6;
    static constexpr int PICKED_BANNER_FRAMES = 2 * SECONDS_PER_FRAME_RATE;

    bool canAct(int p) const { return p >= 0 && p < playerCount && !players[p].spectator; }
    bool anyActive(PowerUpType t) const
    {
        for (int i = 0; i < playerCount; ++i) if (isActive(t, i)) return true;
        return false;
    }

    void queueBullet(const Player& ship, float angle, float sideOffset, int owner,
                     float sideX = 0.f, float sideY = 0.f)
    {
        auto b = factory.createBullet(ship);
        b->angle = angle;
        b->x += sideX * sideOffset;
        b->y += sideY * sideOffset;
        b->owner = owner;
        spawned.push_back(std::move(b));
    }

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
            } while (nearAnyShip(x, y, 200.f));
            spawned.push_back(factory.createBigAsteroid(x, y));
        }
        // Every fifth level starts with a golden Mystery Box falling from the top (one per milestone).
        if (level % MYSTERY_BOX_EVERY_LEVELS == 0)
            spawned.push_back(factory.createMysteryBox(static_cast<float>(std::rand() % W), 0.f));
        flushSpawned();
        if (level > 1) subject.notifyObservers(GameEvent::LevelUp, level);
    }

    bool nearAnyShip(float x, float y, float range) const
    {
        for (int i = 0; i < playerCount; ++i)
            if (std::abs(x - ships[i]->x) < range && std::abs(y - ships[i]->y) < range) return true;
        return false;
    }

    // Asteroids are destroyed here; new entities go to `spawned` so `entities` is never modified
    // while it is being iterated. The owner's score is increased.
    void destroyAsteroid(Entity& a, bool split, int owner)
    {
        a.life = false;
        spawned.push_back(factory.createExplosion(a.x, a.y, false));

        bool big = a.R > SMALL_ASTEROID_RADIUS;
        int points = big ? POINTS_BIG_ASTEROID : POINTS_SMALL_ASTEROID;
        if (canAct(owner) && timerOf(PowerUpType::DoubleScore, owner) > 0) points *= 2;
        if (canAct(owner)) players[owner].score += points;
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

    // A ship that touches a power-up takes it; the power-up belongs to that player.
    void resolveGiftPickups()
    {
        for (auto& g : entities)
        {
            if (g->kind != EntityKind::Gift || !g->life) continue;
            for (int i = 0; i < playerCount; ++i)
            {
                if (players[i].spectator || !isCollide(*ships[i], *g)) continue;
                g->life = false;
                const GiftItem& item = static_cast<const GiftItem&>(*g);
                PowerUpType type = item.mystery ? static_cast<PowerUpType>(std::rand() % TYPES) : item.type;
                applyPowerUp(type, i);
                players[i].lastPicked = type;
                players[i].lastPickedFrames = PICKED_BANNER_FRAMES;
                subject.notifyObservers(GameEvent::GiftCollected, static_cast<int>(type));
                break;
            }
        }
    }

    // Applies one power-up to one player. Lives and bombs are capped; a timed effect that is
    // picked again only refreshes to its full duration; weapon modes replace each other.
    void applyPowerUp(PowerUpType t, int p)
    {
        PlayerState& pl = players[p];
        if (t == PowerUpType::ExtraLife) { pl.lives = std::min(pl.lives + 1, MAX_LIVES); return; }
        if (t == PowerUpType::ExtraBomb) { pl.bombs = std::min(pl.bombs + 1, MAX_BOMBS); return; }

        if (isWeaponGroup(t))
            for (PowerUpType other : { PowerUpType::DoubleShot, PowerUpType::TripleShot, PowerUpType::Laser })
                if (other != t) pl.timers[static_cast<int>(other)] = 0;

        pl.timers[static_cast<int>(t)] = powerUpDurationFrames(t);
    }

    static void tickTimers(PlayerState& pl)
    {
        for (int& frames : pl.timers)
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
                    destroyAsteroid(*a, true, b->owner);
                    break;
                }
            }
        }
    }

    // Each ship is checked separately. A shield protects only the ship that holds it.
    void resolveShipCollisions()
    {
        for (auto& a : entities)
        {
            if (a->kind != EntityKind::Asteroid || !a->life) continue;
            for (int i = 0; i < playerCount; ++i)
            {
                if (players[i].spectator || !isCollide(*ships[i], *a)) continue;
                a->life = false;
                if (timerOf(PowerUpType::Shield, i) > 0)
                {
                    spawned.push_back(factory.createExplosion(a->x, a->y, false));
                    break;
                }
                Player& ship = *ships[i];
                spawned.push_back(factory.createExplosion(ship.x, ship.y, true));
                players[i].lives -= 1;
                subject.notifyObservers(GameEvent::ShipHit);
                if (players[i].lives > 0)
                {
                    float spawnX = playerCount == 1 ? W / 2.f : (i == 0 ? W / 2.f - 60.f : W / 2.f + 60.f);
                    ship.settings(factory.shipAnimation(false), spawnX, H / 2.f, 0.f, SHIP_RADIUS);
                    ship.dx = ship.dy = 0.f;
                }
                break;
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
    int playerCount = 1;
    std::vector<std::unique_ptr<Player>> ships;
    std::vector<PlayerState> players;
    int level = 0;
    bool gameOver = false;
    int framesSinceDrop = POWERUP_MIN_GAP_FRAMES;
};
