#pragma once
// Command pattern: a player's action is an object. A client packs its keys into commands,
// sends them to the host, and the host applies them to the authoritative World.
// Each command knows how to write itself into a packet, read itself back, and apply itself.
#include "World.h"
#include <SFML/Network.hpp>
#include <cstdint>
#include <memory>
#include <vector>

class PlayerCommand
{
public:
    enum class Kind : std::uint8_t { Rotate = 1, Thrust = 2, Reverse = 3, Fire = 4, HoldFire = 5 };

    virtual ~PlayerCommand() = default;
    virtual Kind kind() const = 0;
    virtual std::int32_t argument() const = 0;
    virtual void apply(World& world, int player) const = 0;

    // Wire format: kind (1 byte) + argument (4 bytes).
    void write(sf::Packet& packet) const
    {
        packet << static_cast<std::uint8_t>(kind()) << argument();
    }

    static std::unique_ptr<PlayerCommand> read(sf::Packet& packet);
};

// Turns the ship. Argument: -1 (left), 0 (none), +1 (right).
class RotateCommand : public PlayerCommand
{
public:
    explicit RotateCommand(int direction) : direction_(direction) {}
    Kind kind() const override { return Kind::Rotate; }
    std::int32_t argument() const override { return direction_; }
    void apply(World& world, int player) const override
    {
        if (direction_ != 0 && !world.isSpectator(player))
            world.getShip(player).angle += 3.f * direction_;
    }
private:
    int direction_;
};

// Forward thrust on or off for this frame. Argument: 1 or 0.
class ThrustCommand : public PlayerCommand
{
public:
    explicit ThrustCommand(bool on) : on_(on) {}
    Kind kind() const override { return Kind::Thrust; }
    std::int32_t argument() const override { return on_ ? 1 : 0; }
    void apply(World& world, int player) const override { world.getShip(player).thrust = on_; }
private:
    bool on_;
};

// Reverse thrust on or off for this frame. Argument: 1 or 0.
class ReverseCommand : public PlayerCommand
{
public:
    explicit ReverseCommand(bool on) : on_(on) {}
    Kind kind() const override { return Kind::Reverse; }
    std::int32_t argument() const override { return on_ ? 1 : 0; }
    void apply(World& world, int player) const override { world.getShip(player).reverse = on_; }
private:
    bool on_;
};

// Fire key pressed. Argument: 0 = blaster (or laser while active), 1 = bomb.
class FireCommand : public PlayerCommand
{
public:
    explicit FireCommand(bool bomb) : bomb_(bomb) {}
    Kind kind() const override { return Kind::Fire; }
    std::int32_t argument() const override { return bomb_ ? 1 : 0; }
    void apply(World& world, int player) const override
    {
        if (bomb_)
        {
            world.detonateBomb(player);
        }
        else if (world.isActive(PowerUpType::Laser, player))
        {
            world.fireLaser(player);
        }
        else
        {
            world.fireBullet(player);
        }
    }
private:
    bool bomb_;
};

// Fire key held (Rapid Fire repeats while held). Argument: 1 held, 0 released.
class HoldFireCommand : public PlayerCommand
{
public:
    explicit HoldFireCommand(bool held) : held_(held) {}
    Kind kind() const override { return Kind::HoldFire; }
    std::int32_t argument() const override { return held_ ? 1 : 0; }
    void apply(World& world, int player) const override { world.holdFire(player, held_); }
private:
    bool held_;
};

inline std::unique_ptr<PlayerCommand> PlayerCommand::read(sf::Packet& packet)
{
    std::uint8_t kindValue = 0;
    std::int32_t arg = 0;
    if (!(packet >> kindValue >> arg)) return nullptr;
    switch (static_cast<Kind>(kindValue))
    {
    case Kind::Rotate:   return std::make_unique<RotateCommand>(arg);
    case Kind::Thrust:   return std::make_unique<ThrustCommand>(arg != 0);
    case Kind::Reverse:  return std::make_unique<ReverseCommand>(arg != 0);
    case Kind::Fire:     return std::make_unique<FireCommand>(arg != 0);
    case Kind::HoldFire: return std::make_unique<HoldFireCommand>(arg != 0);
    }
    return nullptr;   // unknown command: ignored by the host
}

// A frame of input: count (4 bytes) followed by the commands.
inline void writeCommands(sf::Packet& packet, const std::vector<std::unique_ptr<PlayerCommand>>& commands)
{
    packet << static_cast<std::uint32_t>(commands.size());
    for (const auto& c : commands) c->write(packet);
}

// Reads at most 64 commands (anything more is rejected, so a bad packet cannot flood the host).
inline bool readCommands(sf::Packet& packet, std::vector<std::unique_ptr<PlayerCommand>>& out)
{
    std::uint32_t count = 0;
    if (!(packet >> count) || count > 64) return false;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        auto c = PlayerCommand::read(packet);
        if (!c) return false;
        out.push_back(std::move(c));
    }
    return true;
}
