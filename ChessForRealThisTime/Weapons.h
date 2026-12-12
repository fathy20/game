#pragma once
#include "World.h"
#include <string>

// Strategy pattern: the way the ship fires is an interchangeable algorithm.
// Game holds a pointer to the current strategy and can swap it at runtime
// (keys 1 and 2) without changing the ship or the world.
class WeaponStrategy
{
public:
    virtual ~WeaponStrategy() = default;
    virtual void fire(World& world) const = 0;
    virtual std::string name() const = 0;
};

class BlasterWeapon : public WeaponStrategy
{
public:
    void fire(World& world) const override { world.fireBullet(); }
    std::string name() const override { return "Blaster"; }
};

class BombWeapon : public WeaponStrategy
{
public:
    void fire(World& world) const override { world.detonateBomb(); }
    std::string name() const override { return "Bomb"; }
};

// Used instead of the Blaster while the Laser power-up is active.
class LaserWeapon : public WeaponStrategy
{
public:
    void fire(World& world) const override { world.fireLaser(); }
    std::string name() const override { return "Laser"; }
};
