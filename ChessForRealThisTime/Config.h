#pragma once

// Global game constants shared by all modules.
constexpr int W = 1200;
constexpr int H = 800;
constexpr float DEGTORAD = 0.017453f;

constexpr float BIG_ASTEROID_RADIUS = 25.f;
constexpr float SMALL_ASTEROID_RADIUS = 15.f;
constexpr float SHIP_RADIUS = 20.f;
constexpr float BULLET_RADIUS = 10.f;

constexpr int POINTS_BIG_ASTEROID = 20;
constexpr int POINTS_SMALL_ASTEROID = 50;

constexpr int MAX_BOMBS = 5;        // bombs a player can stockpile
constexpr int START_BOMBS = 1;      // bombs given at the start of a game
constexpr int BANNER_FRAMES = 120;  // ~2 s at 60 FPS
constexpr int HINT_FRAMES = 90;

// Gifts (power-ups)
constexpr int GIFT_DROP_PERCENT = 15;   // chance that a destroyed asteroid drops a gift
constexpr float GIFT_RADIUS = 14.f;
constexpr float GIFT_FALL_SPEED = 2.f;  // pixels per frame
constexpr int GIFT_EFFECT_FRAMES = 480; // 8 s at 60 FPS (shield, spread shot)
constexpr int SLOW_EFFECT_FRAMES = 300; // 5 s at 60 FPS
constexpr float SLOW_SCALE = 0.5f;      // asteroid speed while slow motion is active
constexpr float SPREAD_ANGLE = 12.f;    // degrees between the three spread bullets
