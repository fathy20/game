#pragma once
#include "Config.h"
#include "Entities.h"
#include "EntityFactory.h"
#include "Observer.h"
#include "PowerUps.h"
#include "ScoreBoard.h"
#include "SoundManager.h"
#include "Weapons.h"
#include "World.h"
#include <string>

enum class GameState { Menu, Playing, Paused, GameOver };

// Game owns the window loop, input, rendering and the assets. Game logic is
// delegated to World; scoring and sound are Observers attached to World's events.
class Game
{
public:
    explicit Game(RenderWindow& window);
    void run();

    friend struct GameTestAccess;  // test-only access, see tests/GameTests.cpp

private:
    void handleEvents();
    void onMenuKey(Keyboard::Key key);
    void onPlayingKey(Keyboard::Key key);
    void onPausedKey(Keyboard::Key key);
    void onGameOverKey(Keyboard::Key key);
    void startNewGame();

    // The weapon that fires for the current key: the Laser replaces the Blaster while active.
    WeaponStrategy* activeWeapon();

    void update();
    void render();
    void drawMenu();
    void drawGameOver();
    // The text shown on screen, built separately from drawing so tests can check it.
    struct HudText { std::string score, level, bombs, weapon, banner, hint, effects, lives, picked; };
    HudText buildHud() const;
    void drawHud();
    void drawPauseOverlay();
    void drawText(const std::string& text, unsigned size, Vector2f pos, Color color, bool centered = false);

    // Member order matters: textures are declared before the sprites and
    // animations that reference them, and those before the factory.
    RenderWindow& window;

    Texture texShip, texBackground, texExplosion, texRock, texBullet, texRockSmall, texShipExplosion;
    Sprite background;
    Animation animExplosion, animRock, animRockSmall, animBullet, animShip, animShipThrust, animShipExplosion;

    Font font;
    bool fontLoaded = false;

    EntityFactory factory;
    GameSubject subject;
    ScoreBoard scoreBoard;
    SoundEffectsObserver sfx;
    World world;

    BlasterWeapon blaster;
    BombWeapon bomb;
    LaserWeapon laser;
    WeaponStrategy* weapon;

    GameState state = GameState::Menu;
    int menuIndex = 0;
    int bannerFrames = 0;
    int hintFrames = 0;
    int lastLevel = 0;
    int fireCooldown = 0;   // frames until the next Rapid Fire shot
};
