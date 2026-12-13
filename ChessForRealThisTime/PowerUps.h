#pragma once
#include <string>

// Power-up catalogue. This header holds only data and small rules, so the tests can
// check them without a window. World applies the effects; Game draws the HUD.
enum class PowerUpType
{
    ExtraLife,
    Shield,
    DoubleShot,
    TripleShot,
    RapidFire,
    ExtraBomb,
    DoubleScore,
    SlowMotion,
    SpeedBoost,
    Laser,
    Count   // number of real power-up types
};

// Constants for the timed effects, in frames (60 per second).
constexpr int SECONDS_PER_FRAME_RATE = 60;
constexpr int POWERUP_LIFETIME_FRAMES = 12 * SECONDS_PER_FRAME_RATE;   // uncollected: gone after 12 s
constexpr int POWERUP_FLASH_FRAMES = 3 * SECONDS_PER_FRAME_RATE;       // last 3 s flash as a warning
constexpr int POWERUP_MIN_GAP_FRAMES = 2 * SECONDS_PER_FRAME_RATE;     // balanced spacing between drops
constexpr int START_LIVES = 3;
constexpr int MAX_LIVES = 5;
constexpr int MYSTERY_BOX_EVERY_LEVELS = 5;   // golden Mystery Box on levels 5, 10, 15, ...

inline bool isTimedPowerUp(PowerUpType t)
{
    return t != PowerUpType::ExtraLife && t != PowerUpType::ExtraBomb;   // the other eight last for a while
}

// Duration in frames of a timed effect. Zero for instant effects.
inline int powerUpDurationFrames(PowerUpType t)
{
    switch (t)
    {
    case PowerUpType::Shield:       return 10 * SECONDS_PER_FRAME_RATE;
    case PowerUpType::DoubleShot:   return 15 * SECONDS_PER_FRAME_RATE;
    case PowerUpType::TripleShot:   return 10 * SECONDS_PER_FRAME_RATE;
    case PowerUpType::RapidFire:    return 10 * SECONDS_PER_FRAME_RATE;
    case PowerUpType::DoubleScore:  return 15 * SECONDS_PER_FRAME_RATE;
    case PowerUpType::SlowMotion:   return 6 * SECONDS_PER_FRAME_RATE;
    case PowerUpType::SpeedBoost:   return 10 * SECONDS_PER_FRAME_RATE;
    case PowerUpType::Laser:        return 8 * SECONDS_PER_FRAME_RATE;
    default:                        return 0;
    }
}

// Weapon group. Double Shot, Triple Shot and Laser change how the ship fires, so only one
// of them can be active: picking one up replaces the others. Other effects do not conflict.
inline bool isWeaponGroup(PowerUpType t)
{
    return t == PowerUpType::DoubleShot || t == PowerUpType::TripleShot || t == PowerUpType::Laser;
}

// Earliest level where a type can drop. Later levels add more types.
inline int powerUpUnlockLevel(PowerUpType t)
{
    switch (t)
    {
    case PowerUpType::Shield:
    case PowerUpType::DoubleScore:
    case PowerUpType::ExtraBomb:      return 1;
    case PowerUpType::DoubleShot:
    case PowerUpType::RapidFire:
    case PowerUpType::SlowMotion:     return 2;
    case PowerUpType::ExtraLife:      return 1;   // hearts fall early so the player sees them
    case PowerUpType::TripleShot:
    case PowerUpType::SpeedBoost:     return 3;
    case PowerUpType::Laser:          return 4;
    default:                          return 1;
    }
}

// Chance (in percent) that a destroyed asteroid drops a power-up. It grows with the level,
// so harder levels give more help, and it is capped so help never floods the screen.
inline int powerUpDropPercent(int level)
{
    int p = 10 + 2 * level;
    return p > 30 ? 30 : p;
}

inline std::string powerUpName(PowerUpType t)
{
    switch (t)
    {
    case PowerUpType::ExtraLife:   return "Extra Life";
    case PowerUpType::Shield:      return "Shield";
    case PowerUpType::DoubleShot:  return "Double Shot";
    case PowerUpType::TripleShot:  return "Triple Shot";
    case PowerUpType::RapidFire:   return "Rapid Fire";
    case PowerUpType::ExtraBomb:   return "Extra Bomb";
    case PowerUpType::DoubleScore: return "Double Score";
    case PowerUpType::SlowMotion:  return "Slow Motion";
    case PowerUpType::SpeedBoost:  return "Speed Boost";
    case PowerUpType::Laser:       return "Laser";
    default:                       return "?";
    }
}
