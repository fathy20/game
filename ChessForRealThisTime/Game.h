#pragma once
#include "Commands.h"
#include "Config.h"
#include "Entities.h"
#include "EntityFactory.h"
#include "Network.h"
#include "Observer.h"
#include "PowerUps.h"
#include "ScoreBoard.h"
#include "SoundManager.h"
#include "Weapons.h"
#include "World.h"
#include <memory>
#include <string>
#include <vector>

// Top-level screens. Single-player uses Menu, Playing, Paused and GameOver.
enum class GameState { Menu, Playing, Paused, GameOver, Multiplayer, HowToPlay, About, Settings };

// Multiplayer screens. A small state machine: each value is one screen, and the handlers
// in Game.cpp decide which screen comes next (see docs/Report.md, "State").
enum class MpScreen
{
    Menu,          // Create Room / Join Room / Back
    HostLobby,     // room code, IP, player 1 and player 2 status, Start
    JoinForm,      // enter IP, port and room code
    ClientLobby,   // connecting / waiting for the host / Ready
    Playing,
    Paused,        // host paused (client sees "Paused by host")
    GameOver,
    Disconnected   // the other player left or the connection failed
};

// Game owns the window loop, input, rendering and the assets. Game logic is
// delegated to World; scoring and sound are Observers attached to World's events.
// Multiplayer uses NetworkSession (Facade) and PlayerCommand (Command) to exchange input and state.
class Game
{
public:
    explicit Game(RenderWindow& window);
    void run();

    // Command-line start (used by the two-instance multiplayer test, see tests/ui_multiplayer.ps1).
    // autoHost: open the multiplayer lobby, create a room, and write its code to codeFile.
    // autoJoin: open the join form with these values and connect.
    void autoHost(const std::string& codeFile);
    void autoJoin(const std::string& ip, unsigned short port, const std::string& code);

    friend struct GameTestAccess;  // test-only access, see tests/GameTests.cpp

private:
    // Input and menus
    void handleEvents();
    void onMenuKey(Keyboard::Key key);
    void onPlayingKey(Keyboard::Key key);
    void firePressed();                   // Space key or left mouse click (single-player)
    void chooseShot(int mode);            // single-player shot type: 1 Medium, 2 Bigger, 3 Advanced
    void onPausedKey(Keyboard::Key key);
    void onGameOverKey(Keyboard::Key key);
    void onTextInput(char32_t character);
    void onMultiplayerKey(Keyboard::Key key, bool ctrl);
    void onSimpleScreenKey(Keyboard::Key key);
    void startNewGame();

    // Multiplayer
    void startHost();
    void startJoin();
    void startRound();                    // host: resets the world and tells the client to start
    void updateMultiplayer();             // runs once per frame in MP play
    void applyRemoteInput();              // host: commands received from the client
    void sendLocalInput();                // client: send our keys to the host
    void sendSnapshot();                  // host: send the world to the client
    void readNetwork();                   // handles packets from the other side
    void leaveMultiplayer();
    void collectLocalCommands(std::vector<std::unique_ptr<PlayerCommand>>& out);
    void copyRoomCodeToClipboard();

    // The weapon that fires for the current key: the Laser replaces the Blaster while active.
    WeaponStrategy* activeWeapon();

    void update();
    void render();
    void drawMenu();
    void drawGameOver();
    void drawMultiplayerMenu();
    void drawMultiplayerScreen();
    void drawHostLobby();
    void drawJoinForm();
    void drawClientLobby();
    void drawHowToPlay();
    void drawAbout();
    void drawSettings();
    void drawConnectionStatus();
    void drawMultiplayerHud();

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
    int fireCooldown = 0;   // frames until the next Rapid Fire shot (single-player)
    bool mouseAim = false;  // true after the mouse moved; the ship then faces the pointer
    Vector2i mouseAt{ 0, 0 };

    // Multiplayer state
    NetworkSession net;
    MpScreen mp = MpScreen::Menu;
    int mpMenuIndex = 0;
    int joinField = 0;                 // 0 = IP, 1 = port, 2 = room code
    std::string joinIp = "127.0.0.1";
    std::string joinPort = std::to_string(net::DEFAULT_PORT);
    std::string joinCode;
    std::string codeFile;              // if set, the host writes its room code here
    bool clientReady = false;          // host: client pressed Ready
    bool hostPaused = false;
    bool opponentWasConnected = false;
    std::string mpMessage;             // last error or notice shown on the MP screens
    int copiedFrames = 0;              // "Copied!" feedback
    bool pendingBombEdge = false;      // client: fire keys pressed since the last send
    std::vector<bool> pendingFireEdges;   // true = bomb, false = blaster/laser
    bool spaceHeld = false;

    // Settings and simple pages
    bool soundOn = true;
    int settingsIndex = 0;
};
