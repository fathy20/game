#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS   // getenv is used by the temporary multiplayer trace
#include "Game.h"

#include "Assets.h"
#include <windows.h>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>

// Asset paths are relative to the working directory. The exe sets it to its own folder at start.
// A missing file is reported on stderr instead of failing silently.
static void reportIfMissing(bool loaded, const char* path)
{
    if (!loaded) std::cerr << "Asteroids: could not load asset: " << path << "\n";
}

static constexpr int RAPID_FIRE_COOLDOWN = 6;   // frames between shots while Rapid Fire is active
static constexpr int SHOT_REPEAT_FRAMES = 8;    // frames between shots while holding Space with a special shot
static constexpr int MENU_ITEMS = 6;            // Single Player, Multiplayer, How to Play, About, Settings, Exit
static constexpr int MP_MENU_ITEMS = 3;         // Create Room, Join Room, Back

Game::Game(RenderWindow& w)
    : window(w),
      background(texBackground),
      animExplosion(texExplosion, 0, 0, 256, 256, 48, 0.5f),
      animRock(texRock, 0, 0, 64, 64, 16, 0.2f),
      animRockSmall(texRockSmall, 0, 0, 64, 64, 16, 0.2f),
      animBullet(texBullet, 0, 0, 32, 64, 16, 0.8f),
      animShip(texShip, 40, 0, 40, 40, 1, 0.f),
      animShipThrust(texShip, 40, 40, 40, 40, 1, 0.f),
      animShipExplosion(texShipExplosion, 0, 0, 192, 192, 64, 0.5f),
      factory(SpriteSet{ &animRock, &animRockSmall, &animBullet, &animExplosion,
                         &animShipExplosion, &animShip, &animShipThrust }),
      world(factory, subject),
      weapon(&blaster)
{
    reportIfMissing(loadTextureAsset(texShip, "images/spaceship.png"), "images/spaceship.png");
    reportIfMissing(loadTextureAsset(texBackground, "images/background.jpg"), "images/background.jpg");
    reportIfMissing(loadTextureAsset(texExplosion, "images/explosions/type_C.png"), "images/explosions/type_C.png");
    reportIfMissing(loadTextureAsset(texRock, "images/rock.png"), "images/rock.png");
    reportIfMissing(loadTextureAsset(texBullet, "images/fire_blue.png"), "images/fire_blue.png");
    reportIfMissing(loadTextureAsset(texRockSmall, "images/rock_small.png"), "images/rock_small.png");
    reportIfMissing(loadTextureAsset(texShipExplosion, "images/explosions/type_B.png"), "images/explosions/type_B.png");

    texShip.setSmooth(true);
    texBackground.setSmooth(true);
    background.setTexture(texBackground, true);

    fontLoaded = font.openFromFile("C:/Windows/Fonts/arial.ttf") || font.openFromFile("fonts/arial.ttf");
    reportIfMissing(fontLoaded, "C:/Windows/Fonts/arial.ttf or fonts/arial.ttf");

    SoundManager& audio = SoundManager::instance();
    reportIfMissing(audio.load("shoot", "sounds/shoot.wav"), "sounds/shoot.wav");
    reportIfMissing(audio.load("hit", "sounds/hit.wav"), "sounds/hit.wav");
    reportIfMissing(audio.load("crash", "sounds/crash.wav"), "sounds/crash.wav");
    reportIfMissing(audio.load("bomb", "sounds/bomb.wav"), "sounds/bomb.wav");
    reportIfMissing(audio.load("levelup", "sounds/levelup.wav"), "sounds/levelup.wav");
    reportIfMissing(audio.load("powerup", "sounds/powerup.wav"), "sounds/powerup.wav");

    subject.registerObserver(&scoreBoard);
    subject.registerObserver(&sfx);
}

void Game::run()
{
    while (window.isOpen())
    {
        handleEvents();
        update();
        render();
    }
}

void Game::handleEvents()
{
    while (auto event = window.pollEvent())
    {
        if (event->is<Event::Closed>())
        {
            leaveMultiplayer();
            window.close();
            return;
        }

        if (const auto* text = event->getIf<Event::TextEntered>())
        {
            if (state == GameState::Multiplayer && mp == MpScreen::JoinForm) onTextInput(text->unicode);
            continue;
        }

        // Mouse: the ship turns toward the pointer while it moves; left click fires.
        if (const auto* moved = event->getIf<Event::MouseMoved>())
        {
            if (state == GameState::Playing) { mouseAim = true; mouseAt = moved->position; }
            continue;
        }
        if (const auto* click = event->getIf<Event::MouseButtonPressed>())
        {
            if (state == GameState::Playing && click->button == Mouse::Button::Left) firePressed();
            continue;
        }

        const auto* key = event->getIf<Event::KeyPressed>();
        if (!key) continue;

        switch (state)
        {
        case GameState::Menu:       onMenuKey(key->code);     break;
        case GameState::Playing:    onPlayingKey(key->code);  break;
        case GameState::Paused:     onPausedKey(key->code);   break;
        case GameState::GameOver:   onGameOverKey(key->code); break;
        case GameState::Multiplayer: onMultiplayerKey(key->code, key->control); break;
        case GameState::HowToPlay:
        case GameState::About:
        case GameState::Settings:   onSimpleScreenKey(key->code); break;
        }
    }
}

// ---------------------------------------------------------------- main menu

void Game::onMenuKey(Keyboard::Key key)
{
    if (key == Keyboard::Key::Up)        menuIndex = (menuIndex + MENU_ITEMS - 1) % MENU_ITEMS;
    else if (key == Keyboard::Key::Down) menuIndex = (menuIndex + 1) % MENU_ITEMS;
    else if (key == Keyboard::Key::Escape) window.close();
    else if (key == Keyboard::Key::Enter)
    {
        switch (menuIndex)
        {
        case 0: startNewGame(); break;                                 // Single Player
        case 1: state = GameState::Multiplayer; mp = MpScreen::Menu; mpMenuIndex = 0; mpMessage.clear(); break;
        case 2: state = GameState::HowToPlay; break;
        case 3: state = GameState::About; break;
        case 4: state = GameState::Settings; settingsIndex = 0; break;
        case 5: leaveMultiplayer(); window.close(); break;             // Exit
        }
    }
}

void Game::onSimpleScreenKey(Keyboard::Key key)
{
    if (state == GameState::Settings)
    {
        if (key == Keyboard::Key::Enter && settingsIndex == 0)
        {
            soundOn = !soundOn;
            SoundManager::enabled = soundOn;
        }
        else if (key == Keyboard::Key::Up || key == Keyboard::Key::Down)
            settingsIndex = 0;   // only one setting for now
    }
    if (key == Keyboard::Key::Escape || key == Keyboard::Key::Backspace || key == Keyboard::Key::Enter)
    {
        if (state == GameState::Settings && key == Keyboard::Key::Enter) return;
        state = GameState::Menu;
    }
}

// ---------------------------------------------------------------- single-player input

void Game::onPlayingKey(Keyboard::Key key)
{
    if (key == Keyboard::Key::Escape)     state = GameState::Paused;
    else if (key == Keyboard::Key::Space) firePressed();
    else if (key == Keyboard::Key::Num1) weapon = &blaster;
    else if (key == Keyboard::Key::Num2) weapon = &bomb;
    // Shot types: press again to go back to the standard shot.
    else if (key == Keyboard::Key::Num3) chooseShot(1);
    else if (key == Keyboard::Key::Num4) chooseShot(2);
    else if (key == Keyboard::Key::Num5) chooseShot(3);
}

void Game::chooseShot(int mode)
{
    weapon = &blaster;
    world.setShotMode(0, world.getShotMode() == mode ? 0 : mode);
}

// One fire action: Space key or left mouse click (single-player).
void Game::firePressed()
{
    if (weapon == &bomb && world.getBombs() == 0) hintFrames = HINT_FRAMES;
    else activeWeapon()->fire(world);
}

void Game::onPausedKey(Keyboard::Key key)
{
    if (key == Keyboard::Key::Escape) state = GameState::Playing;
    else if (key == Keyboard::Key::M)
    {
        state = GameState::Menu;
        menuIndex = 0;
    }
}

void Game::onGameOverKey(Keyboard::Key key)
{
    if (key == Keyboard::Key::Enter || key == Keyboard::Key::Escape)
    {
        state = GameState::Menu;
        menuIndex = 0;
    }
}

WeaponStrategy* Game::activeWeapon()
{
    if (weapon == &blaster && world.isActive(PowerUpType::Laser)) return &laser;
    return weapon;
}

void Game::startNewGame()
{
    scoreBoard.reset();
    world.setPlayerCount(1);
    world.newGame();
    weapon = &blaster;
    lastLevel = world.getLevel();
    bannerFrames = BANNER_FRAMES;
    hintFrames = 0;
    fireCooldown = 0;
    state = GameState::Playing;
}

// ---------------------------------------------------------------- multiplayer screens

void Game::onMultiplayerKey(Keyboard::Key key, bool ctrl)
{
    switch (mp)
    {
    case MpScreen::Menu:
        if (key == Keyboard::Key::Up)        mpMenuIndex = (mpMenuIndex + MP_MENU_ITEMS - 1) % MP_MENU_ITEMS;
        else if (key == Keyboard::Key::Down) mpMenuIndex = (mpMenuIndex + 1) % MP_MENU_ITEMS;
        else if (key == Keyboard::Key::Escape) { state = GameState::Menu; menuIndex = 1; }
        else if (key == Keyboard::Key::Enter)
        {
            if (mpMenuIndex == 0) startHost();
            else if (mpMenuIndex == 1) { mp = MpScreen::JoinForm; joinField = 0; mpMessage.clear(); }
            else { state = GameState::Menu; menuIndex = 1; }
        }
        break;

    case MpScreen::HostLobby:
        if (key == Keyboard::Key::C && ctrl) copyRoomCodeToClipboard();
        else if (key == Keyboard::Key::Escape) leaveMultiplayer();
        else if (key == Keyboard::Key::Enter)
        {
            if (net.otherPlayerConnected() && clientReady) startRound();
            else mpMessage = "Player 2 must join and press Ready before you can start.";
        }
        break;

    case MpScreen::JoinForm:
        if (key == Keyboard::Key::Escape) { mp = MpScreen::Menu; mpMessage.clear(); }
        else if (key == Keyboard::Key::Tab) joinField = (joinField + 1) % 3;
        else if (key == Keyboard::Key::Backspace)
        {
            std::string& field = joinField == 0 ? joinIp : joinField == 1 ? joinPort : joinCode;
            if (!field.empty()) field.pop_back();
        }
        else if (key == Keyboard::Key::Enter) startJoin();
        break;

    case MpScreen::ClientLobby:
        if (key == Keyboard::Key::Escape) leaveMultiplayer();
        else if (key == Keyboard::Key::Enter)
        {
            clientReady = !clientReady;
            sf::Packet p;
            p << static_cast<std::uint8_t>(net::MsgType::Ready) << clientReady;
            net.send(std::move(p));
        }
        break;

    case MpScreen::Playing:
        if (key == Keyboard::Key::Escape)
        {
            if (net.role() == NetworkSession::Role::Host)
            {
                hostPaused = true;
                mp = MpScreen::Paused;
                sf::Packet p;
                p << static_cast<std::uint8_t>(net::MsgType::Pause) << true;
                net.send(std::move(p));
            }
            else
            {
                leaveMultiplayer();   // the client cannot pause the shared game: Esc leaves the match
            }
        }
        else if (key == Keyboard::Key::Space)
        {
            pendingFireEdges.push_back(weapon == &bomb);
        }
        else if (key == Keyboard::Key::Num1) weapon = &blaster;
        else if (key == Keyboard::Key::Num2) weapon = &bomb;
        break;

    case MpScreen::Paused:
        if (net.role() == NetworkSession::Role::Host && key == Keyboard::Key::Escape)
        {
            hostPaused = false;
            mp = MpScreen::Playing;
            sf::Packet p;
            p << static_cast<std::uint8_t>(net::MsgType::Pause) << false;
            net.send(std::move(p));
        }
        else if (key == Keyboard::Key::M) leaveMultiplayer();
        break;

    case MpScreen::GameOver:
        if (key == Keyboard::Key::Enter && net.role() == NetworkSession::Role::Host) startRound();
        else if (key == Keyboard::Key::Escape) leaveMultiplayer();
        break;

    case MpScreen::Disconnected:
        if (key == Keyboard::Key::Escape || key == Keyboard::Key::Enter) leaveMultiplayer();
        break;
    }
}

void Game::onTextInput(char32_t c)
{
    // Only characters that make sense for each field are accepted.
    auto accept = [&](char ch) -> bool {
        if (joinField == 0) return (ch >= '0' && ch <= '9') || ch == '.';
        if (joinField == 1) return ch >= '0' && ch <= '9';
        return (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
    };
    if (c < 32 || c > 126) return;
    char ch = static_cast<char>(c);
    if (!accept(ch)) return;
    if (joinField == 2) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    std::string& field = joinField == 0 ? joinIp : joinField == 1 ? joinPort : joinCode;
    size_t maxLength = joinField == 0 ? 15 : joinField == 1 ? 5 : static_cast<size_t>(net::ROOM_CODE_LENGTH);
    if (field.size() < maxLength) field += ch;
}

void Game::autoHost(const std::string& path)
{
    codeFile = path;
    state = GameState::Multiplayer;
    mp = MpScreen::Menu;
    startHost();
}

void Game::autoJoin(const std::string& ip, unsigned short port, const std::string& code)
{
    joinIp = ip;
    joinPort = std::to_string(port);
    joinCode = code;
    state = GameState::Multiplayer;
    mp = MpScreen::JoinForm;
    startJoin();
}

void Game::startHost()
{
    if (!net.hostRoom(net::DEFAULT_PORT))
    {
        mpMessage = net.lastError();
        return;
    }
    clientReady = false;
    opponentWasConnected = false;
    mp = MpScreen::HostLobby;
    mpMessage.clear();
    if (!codeFile.empty())
    {
        std::ofstream out(codeFile, std::ios::trunc);
        out << net.roomCode() << "\n";
    }
}

void Game::startJoin()
{
    unsigned long port = 0;
    try { port = std::stoul(joinPort); } catch (...) { port = 0; }
    if (port == 0 || port > 65535)
    {
        mpMessage = "Port must be a number from 1 to 65535.";
        return;
    }
    if (!net.joinRoom(joinIp, static_cast<unsigned short>(port), joinCode))
    {
        mpMessage = net.lastError();
        return;
    }
    clientReady = false;
    mp = MpScreen::ClientLobby;
    mpMessage = "Connecting...";
}

void Game::startRound()
{
    scoreBoard.reset();
    world.setPlayerCount(2);
    world.newGame();
    lastLevel = world.getLevel();
    bannerFrames = BANNER_FRAMES;
    hostPaused = false;
    mp = MpScreen::Playing;
    sf::Packet p;
    p << static_cast<std::uint8_t>(net::MsgType::Start);
    net.send(std::move(p));
}

void Game::leaveMultiplayer()
{
    net.leave();
    clientReady = false;
    hostPaused = false;
    opponentWasConnected = false;
    pendingFireEdges.clear();
    if (state == GameState::Multiplayer || mp == MpScreen::Playing || mp == MpScreen::Paused)
    {
        mp = MpScreen::Menu;
        mpMessage.clear();
    }
    if (state == GameState::Playing) state = GameState::Menu;
}

void Game::copyRoomCodeToClipboard()
{
    std::string text = net.roomCode();
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (memory)
    {
        char* target = static_cast<char*>(GlobalLock(memory));
        std::memcpy(target, text.c_str(), text.size() + 1);
        GlobalUnlock(memory);
        SetClipboardData(CF_TEXT, memory);   // the system owns the memory now
    }
    CloseClipboard();
    copiedFrames = 2 * 60;
}

// ---------------------------------------------------------------- per-frame update

void Game::update()
{
    if (state == GameState::Multiplayer && (mp == MpScreen::Playing || mp == MpScreen::Paused ||
                                            mp == MpScreen::GameOver || mp == MpScreen::HostLobby ||
                                            mp == MpScreen::ClientLobby || mp == MpScreen::Disconnected))
    {
        updateMultiplayer();
        return;
    }
    if (state == GameState::Playing) { /* single-player below */ }
    else return;

    Player& ship = world.getShip();
    const bool turnKey = Keyboard::isKeyPressed(Keyboard::Key::Right) || Keyboard::isKeyPressed(Keyboard::Key::Left);
    if (turnKey) mouseAim = false;               // keyboard turning takes over from the mouse
    if (mouseAim)
    {
        float dx = static_cast<float>(mouseAt.x) - ship.x;
        float dy = static_cast<float>(mouseAt.y) - ship.y;
        if (dx != 0.f || dy != 0.f) ship.angle = std::atan2(dy, dx) / DEGTORAD;
    }
    if (Keyboard::isKeyPressed(Keyboard::Key::Right)) ship.angle += 3;
    if (Keyboard::isKeyPressed(Keyboard::Key::Left))  ship.angle -= 3;
    ship.thrust = Keyboard::isKeyPressed(Keyboard::Key::Up);
    ship.reverse = Keyboard::isKeyPressed(Keyboard::Key::Down);

    world.update();

    if (world.isGameOver())
    {
        state = GameState::GameOver;
        return;
    }

    // Rapid Fire: holding Space keeps shooting, with a short gap between shots.
    if (fireCooldown > 0) --fireCooldown;
    if (world.isActive(PowerUpType::RapidFire) && weapon == &blaster &&
        Keyboard::isKeyPressed(Keyboard::Key::Space) && fireCooldown == 0)
    {
        activeWeapon()->fire(world);
        fireCooldown = RAPID_FIRE_COOLDOWN;
    }
    // Chicken Invaders style: with a special shot selected, holding Space keeps firing.
    if (world.getShotMode() != 0 && weapon == &blaster &&
        Keyboard::isKeyPressed(Keyboard::Key::Space) && fireCooldown == 0)
    {
        activeWeapon()->fire(world);
        fireCooldown = SHOT_REPEAT_FRAMES;
    }

    if (world.getLevel() != lastLevel)
    {
        lastLevel = world.getLevel();
        bannerFrames = BANNER_FRAMES;
    }
    if (bannerFrames > 0) --bannerFrames;
    if (hintFrames > 0) --hintFrames;
}

// Keys held right now, as commands for this player. Fire presses come from pendingFireEdges.
void Game::collectLocalCommands(std::vector<std::unique_ptr<PlayerCommand>>& out)
{
    int turn = (Keyboard::isKeyPressed(Keyboard::Key::Right) ? 1 : 0) -
               (Keyboard::isKeyPressed(Keyboard::Key::Left) ? 1 : 0);
    if (turn != 0) out.push_back(std::make_unique<RotateCommand>(turn));
    out.push_back(std::make_unique<ThrustCommand>(Keyboard::isKeyPressed(Keyboard::Key::Up)));
    out.push_back(std::make_unique<ReverseCommand>(Keyboard::isKeyPressed(Keyboard::Key::Down)));
    out.push_back(std::make_unique<HoldFireCommand>(Keyboard::isKeyPressed(Keyboard::Key::Space)));
    for (bool bombEdge : pendingFireEdges) out.push_back(std::make_unique<FireCommand>(bombEdge));
    pendingFireEdges.clear();
}

void Game::updateMultiplayer()
{
    if (copiedFrames > 0) --copiedFrames;
    readNetwork();

    NetworkSession::Role role = net.role();
    if (role == NetworkSession::Role::Host)
    {
        // Connection changes while the room is open.
        if (opponentWasConnected && !net.otherPlayerConnected() && mp != MpScreen::Disconnected)
        {
            hostPaused = true;
            clientReady = false;
            mpMessage = "Player 2 disconnected. Waiting for them to rejoin with the room code.";
            mp = MpScreen::Disconnected;
        }
        if (net.otherPlayerConnected()) opponentWasConnected = true;
        if (!net.otherPlayerConnected() && mp == MpScreen::HostLobby) clientReady = false;

        if (mp == MpScreen::Playing)
        {
            std::vector<std::unique_ptr<PlayerCommand>> mine;
            collectLocalCommands(mine);
            for (auto& c : mine) c->apply(world, 0);
            world.update();
            if (world.getLevel() != lastLevel) { lastLevel = world.getLevel(); bannerFrames = BANNER_FRAMES; }
            if (bannerFrames > 0) --bannerFrames;
            if (world.isGameOver()) mp = MpScreen::GameOver;
        }
        if (net.otherPlayerConnected() && mp != MpScreen::HostLobby) sendSnapshot();
    }
    else if (role == NetworkSession::Role::Client)
    {
        if (net.link() == NetworkSession::Link::Disconnected && mp != MpScreen::Disconnected)
        {
            mpMessage = net.lastError().empty() ? "Disconnected from the host." : net.lastError();
            mp = MpScreen::Disconnected;
        }
        if (mp == MpScreen::Playing) sendLocalInput();
        if (mp == MpScreen::ClientLobby && net.link() == NetworkSession::Link::Connected)
            mpMessage = "Connected. Press Enter when you are ready.";
    }
}

void Game::readNetwork()
{
    sf::Packet p;
    while (net.poll(p))
    {
        std::uint8_t type = 0;
        if (!(p >> type)) continue;
        switch (static_cast<net::MsgType>(type))
        {
        case net::MsgType::Input:
        {
            std::vector<std::unique_ptr<PlayerCommand>> commands;
            if (readCommands(p, commands) && mp == MpScreen::Playing)
                for (auto& c : commands) c->apply(world, 1);   // the client is player 2
            break;
        }
        case net::MsgType::Ready:
        {
            bool ready = false;
            if (p >> ready) clientReady = ready;
            break;
        }
        case net::MsgType::Start:
            if (net.role() == NetworkSession::Role::Client)
            {
                scoreBoard.reset();
                world.setPlayerCount(2);
                hostPaused = false;
                lastLevel = 0;
                mp = MpScreen::Playing;
                mpMessage.clear();
            }
            break;
        case net::MsgType::Snapshot:
            if (net.role() == NetworkSession::Role::Client && world.readSnapshot(p))
            {
                if (mp == MpScreen::ClientLobby) mp = MpScreen::Playing;
                if (world.isGameOver()) mp = MpScreen::GameOver;
                if (world.getLevel() != lastLevel)
                {
                    lastLevel = world.getLevel();
                    bannerFrames = BANNER_FRAMES;
                }
                if (bannerFrames > 0) --bannerFrames;
            }
            break;
        case net::MsgType::Pause:
        {
            bool paused = false;
            if (p >> paused && net.role() == NetworkSession::Role::Client)
            {
                if (paused && mp == MpScreen::Playing) mp = MpScreen::Paused;
                if (!paused && mp == MpScreen::Paused) mp = MpScreen::Playing;
            }
            break;
        }
        default:
            break;
        }
    }
}

void Game::sendLocalInput()
{
    std::vector<std::unique_ptr<PlayerCommand>> mine;
    collectLocalCommands(mine);
    sf::Packet p;
    p << static_cast<std::uint8_t>(net::MsgType::Input);
    writeCommands(p, mine);
    net.send(std::move(p));
}

void Game::sendSnapshot()
{
    sf::Packet p;
    p << static_cast<std::uint8_t>(net::MsgType::Snapshot);
    world.writeSnapshot(p);
    net.send(std::move(p));
}

// ---------------------------------------------------------------- rendering

void Game::render()
{
    window.draw(background);

    switch (state)
    {
    case GameState::Menu:
        drawMenu();
        break;
    case GameState::Playing:
        world.draw(window);
        drawHud();
        break;
    case GameState::Paused:
        world.draw(window);
        drawHud();
        drawPauseOverlay();
        break;
    case GameState::GameOver:
        world.draw(window);
        drawGameOver();
        break;
    case GameState::Multiplayer:
        drawMultiplayerScreen();
        break;
    case GameState::HowToPlay:
        drawHowToPlay();
        break;
    case GameState::About:
        drawAbout();
        break;
    case GameState::Settings:
        drawSettings();
        break;
    }

    window.display();
}

void Game::drawMenu()
{
    drawText("ASTEROIDS", 84, Vector2f(W / 2.f, 170.f), Color::White, true);

    const char* items[] = { "Single Player", "Multiplayer Co-op", "How to Play", "About Project",
                            "Settings", "Exit" };
    for (int i = 0; i < MENU_ITEMS; i++)
    {
        std::string label = std::string(i == menuIndex ? "> " : "  ") + items[i];
        drawText(label, 36, Vector2f(W / 2.f, 300.f + i * 62.f),
                 i == menuIndex ? Color::Yellow : Color(180, 180, 180), true);
    }

    drawText("Up/Down: select    Enter: confirm", 20, Vector2f(W / 2.f, H - 150.f),
             Color(160, 160, 160), true);
    drawText("Multiplayer: two players on the same network (LAN) or by IP address.",
             18, Vector2f(W / 2.f, H - 115.f), Color(160, 160, 160), true);
    drawText("Made by: Fathy Ahmed, Abdullah Reda, Ahmed Ragab, Mohamed Mohsen",
             18, Vector2f(W / 2.f, H - 50.f), Color(120, 120, 120), true);
}

void Game::drawMultiplayerScreen()
{
    switch (mp)
    {
    case MpScreen::Menu:        drawMultiplayerMenu(); break;
    case MpScreen::HostLobby:   drawHostLobby(); break;
    case MpScreen::JoinForm:    drawJoinForm(); break;
    case MpScreen::ClientLobby: drawClientLobby(); break;
    case MpScreen::Playing:
        world.draw(window);
        drawMultiplayerHud();
        drawConnectionStatus();
        break;
    case MpScreen::Paused:
        world.draw(window);
        drawMultiplayerHud();
        drawConnectionStatus();
        if (net.role() == NetworkSession::Role::Host)
        {
            drawPauseOverlay();
        }
        else
        {
            RectangleShape shade(Vector2f(static_cast<float>(W), static_cast<float>(H)));
            shade.setFillColor(Color(0, 0, 0, 160));
            window.draw(shade);
            drawText("PAUSED BY THE HOST", 64, Vector2f(W / 2.f, H / 2.f - 40.f), Color::Yellow, true);
            drawText("M - leave the match", 30, Vector2f(W / 2.f, H / 2.f + 40.f), Color::White, true);
        }
        break;
    case MpScreen::GameOver:
        world.draw(window);
        drawMultiplayerHud();
        drawGameOver();
        break;
    case MpScreen::Disconnected:
        drawText("CONNECTION LOST", 60, Vector2f(W / 2.f, H / 2.f - 120.f), Color(255, 90, 90), true);
        drawText(mpMessage, 24, Vector2f(W / 2.f, H / 2.f - 20.f), Color::White, true);
        drawText("Esc / Enter - back to the multiplayer menu", 24, Vector2f(W / 2.f, H / 2.f + 60.f),
                 Color(180, 180, 180), true);
        break;
    }
}

void Game::drawMultiplayerMenu()
{
    drawText("MULTIPLAYER CO-OP", 64, Vector2f(W / 2.f, 180.f), Color::White, true);
    const char* items[] = { "Create Room (host)", "Join Room", "Back" };
    for (int i = 0; i < MP_MENU_ITEMS; i++)
    {
        std::string label = std::string(i == mpMenuIndex ? "> " : "  ") + items[i];
        drawText(label, 36, Vector2f(W / 2.f, 330.f + i * 70.f),
                 i == mpMenuIndex ? Color::Yellow : Color(180, 180, 180), true);
    }
    drawText("The host creates a room and gets a 6-character code.", 20, Vector2f(W / 2.f, H - 150.f),
             Color(160, 160, 160), true);
    drawText("The second player joins with the host's IP, the port (5555) and the code.", 20,
             Vector2f(W / 2.f, H - 120.f), Color(160, 160, 160), true);
    if (!mpMessage.empty())
        drawText(mpMessage, 22, Vector2f(W / 2.f, H - 80.f), Color(255, 120, 120), true);
}

void Game::drawHostLobby()
{
    drawText("CREATE ROOM", 60, Vector2f(W / 2.f, 120.f), Color::White, true);
    drawText("Room code", 26, Vector2f(W / 2.f, 230.f), Color(180, 180, 180), true);
    drawText(net.roomCode(), 80, Vector2f(W / 2.f, 290.f), Color::Yellow, true);
    drawText("Ctrl+C copies the code", 20, Vector2f(W / 2.f, 360.f), Color(160, 160, 160), true);
    if (copiedFrames > 0) drawText("Copied!", 22, Vector2f(W / 2.f, 390.f), Color(120, 255, 120), true);

    drawText("Your IP: " + net.localAddress() + "   Port: " + std::to_string(net::DEFAULT_PORT), 24,
             Vector2f(W / 2.f, 440.f), Color::White, true);

    drawText(std::string("Player 1 (you, cyan): connected"), 24, Vector2f(W / 2.f, 510.f),
             Color(90, 230, 255), true);
    bool p2 = net.otherPlayerConnected();
    drawText(std::string("Player 2 (orange): ") + (p2 ? (clientReady ? "connected, READY" : "connected, not ready")
                                                      : "waiting for a player"),
             24, Vector2f(W / 2.f, 550.f), Color(255, 150, 40), true);

    drawText("Enter - Start Game (when player 2 is ready)     Esc - leave room", 22,
             Vector2f(W / 2.f, 630.f), Color(200, 200, 200), true);
    if (!mpMessage.empty()) drawText(mpMessage, 22, Vector2f(W / 2.f, 690.f), Color(255, 120, 120), true);
    drawConnectionStatus();
}

void Game::drawJoinForm()
{
    drawText("JOIN ROOM", 60, Vector2f(W / 2.f, 140.f), Color::White, true);
    const char* labels[] = { "Host IP address", "Port", "Room code (6 characters)" };
    const std::string* values[] = { &joinIp, &joinPort, &joinCode };
    for (int i = 0; i < 3; i++)
    {
        float y = 260.f + i * 110.f;
        drawText(labels[i], 22, Vector2f(W / 2.f, y - 40.f), Color(180, 180, 180), true);
        std::string shown = *values[i] + (i == joinField ? "_" : "");
        drawText(shown, 40, Vector2f(W / 2.f, y), i == joinField ? Color::Yellow : Color::White, true);
    }
    drawText("Tab - next field    Enter - join    Esc - back", 22, Vector2f(W / 2.f, 620.f),
             Color(200, 200, 200), true);
    drawText("LAN: use the host's local IP. Internet play needs the relay server (not part of this build).",
             18, Vector2f(W / 2.f, 660.f), Color(160, 160, 160), true);
    if (!mpMessage.empty()) drawText(mpMessage, 22, Vector2f(W / 2.f, 710.f), Color(255, 120, 120), true);
}

void Game::drawClientLobby()
{
    drawText("JOINING ROOM", 60, Vector2f(W / 2.f, 160.f), Color::White, true);
    drawText("Room " + net.roomCode() + "   host " + joinIp + ":" + joinPort, 26,
             Vector2f(W / 2.f, 260.f), Color(180, 180, 180), true);
    drawText(std::string("You are player 2 (orange): ") + (clientReady ? "READY" : "not ready"), 30,
             Vector2f(W / 2.f, 360.f), Color(255, 150, 40), true);
    drawText("Enter - toggle Ready     Esc - leave", 22, Vector2f(W / 2.f, 450.f), Color(200, 200, 200), true);
    if (!mpMessage.empty()) drawText(mpMessage, 24, Vector2f(W / 2.f, 540.f), Color::White, true);
    drawConnectionStatus();
}

void Game::drawHowToPlay()
{
    drawText("HOW TO PLAY", 60, Vector2f(W / 2.f, 80.f), Color::White, true);
    const char* lines[] = {
        "Left / Right   turn the ship",
        "Up             forward thrust",
        "Down           reverse thrust (move backward)",
        "Space          fire (hold for Rapid Fire)",
        "1 / 2          Blaster / Bomb (Space uses the bomb when selected)",
        "Esc            pause      M  main menu (while paused)",
        "",
        "Destroy asteroids to score. Power-ups fall from broken asteroids:",
        "Extra Life, Shield, Double Shot, Triple Shot, Rapid Fire, Extra Bomb,",
        "Double Score, Slow Motion, Speed Boost and Laser.",
        "Every fifth level has a golden Mystery Box with a random power-up.",
        "Clear the field to start the next level. You have 3 lives.",
        "",
        "Multiplayer: one host, one friend. Both ships share the asteroids;",
        "lives, bombs, scores and power-ups are separate. No friendly fire.",
    };
    float y = 150.f;
    for (const char* line : lines)
    {
        drawText(line, 22, Vector2f(W / 2.f, y), Color(220, 220, 220), true);
        y += 34.f;
    }
    drawText("Esc / Backspace - back", 22, Vector2f(W / 2.f, H - 80.f), Color(160, 160, 160), true);
}

void Game::drawAbout()
{
    drawText("ABOUT PROJECT", 60, Vector2f(W / 2.f, 80.f), Color::White, true);
    const char* lines[] = {
        "ASTEROIDS is a space arcade game developed using C++ and SFML,",
        "demonstrating object-oriented programming and software design patterns.",
        "",
        "Design patterns:",
        "  Singleton - SoundManager::instance() owns every loaded sound",
        "  Factory   - EntityFactory creates ships, asteroids, bullets, power-ups",
        "  Strategy  - WeaponStrategy: Blaster, Bomb and Laser are swappable",
        "  Observer  - GameSubject notifies ScoreBoard and sound effects",
        "  Command   - PlayerCommand: player input sent to the multiplayer host",
        "  Facade    - NetworkSession hides sockets, threads and packets",
        "",
        "Features: single-player and two-player co-op over LAN,",
        "progressive levels, bombs, lives, 10 power-ups, Mystery Boxes.",
        "",
        "Development team:",
        "Fathy Ahmed (192200211)     Abdullah Reda (192200212)",
        "Ahmed Ragab (192200247)     Mohamed Mohsen (192200233)",
        "",
        "Developed as an academic project for the Software Design Patterns course.",
    };
    float y = 150.f;
    for (const char* line : lines)
    {
        drawText(line, 21, Vector2f(W / 2.f, y), Color(220, 220, 220), true);
        y += 30.f;
    }
    drawText("Esc / Backspace - back", 22, Vector2f(W / 2.f, H - 80.f), Color(160, 160, 160), true);
}

void Game::drawSettings()
{
    drawText("SETTINGS", 60, Vector2f(W / 2.f, 180.f), Color::White, true);
    std::string label = std::string("> Sound effects: ") + (soundOn ? "ON" : "OFF");
    drawText(label, 36, Vector2f(W / 2.f, 320.f), Color::Yellow, true);
    drawText("Enter - toggle      Esc - back", 22, Vector2f(W / 2.f, 400.f), Color(200, 200, 200), true);
}

void Game::drawConnectionStatus()
{
    std::string status;
    if (net.role() == NetworkSession::Role::None) status = "Offline";
    else if (net.link() == NetworkSession::Link::Connected) status = "Connected";
    else if (net.link() == NetworkSession::Link::Listening) status = "Waiting for player 2";
    else if (net.link() == NetworkSession::Link::Connecting) status = "Connecting";
    else status = "Disconnected";
    if (net.role() != NetworkSession::Role::None && net.link() == NetworkSession::Link::Connected)
        status += "   ping " + std::to_string(net.latencyMs()) + " ms";
    drawText("Connection: " + status, 18, Vector2f(W - 20.f, H - 35.f), Color(150, 230, 150), false);
}

void Game::drawMultiplayerHud()
{
    // Player 1 (cyan) on the left, player 2 (orange) on the right, team in the middle.
    std::string p1 = "P1  Score " + std::to_string(world.getScore(0)) + "   Lives " +
                     std::to_string(world.getLives(0)) + "   Bombs " + std::to_string(world.getBombs(0));
    std::string p2 = world.getPlayerCount() > 1
        ? "P2  Score " + std::to_string(world.getScore(1)) + "   Lives " + std::to_string(world.getLives(1)) +
          "   Bombs " + std::to_string(world.getBombs(1))
        : std::string("P2  waiting");
    drawText(p1, 22, Vector2f(20.f, 15.f), Color(90, 230, 255));
    drawText(p2, 22, Vector2f(20.f, 45.f), Color(255, 150, 40));
    drawText("Level " + std::to_string(world.getLevel()) + "     Team score " +
             std::to_string(world.getTeamScore()), 24, Vector2f(W / 2.f, 20.f), Color::White, true);

    std::string effects;
    for (int p = 0; p < world.getPlayerCount(); ++p)
    {
        for (int t = 0; t < World::TYPES; ++t)
        {
            PowerUpType type = static_cast<PowerUpType>(t);
            if (!isTimedPowerUp(type) || !world.isActive(type, p)) continue;
            effects += std::string(p == 0 ? "P1 " : "P2 ") + powerUpName(type) + " " +
                       std::to_string((world.timerOf(type, p) + 59) / 60) + "s   ";
        }
    }
    if (!effects.empty()) drawText(effects, 18, Vector2f(20.f, 85.f), Color(200, 230, 255));

    for (int p = 0; p < world.getPlayerCount(); ++p)
        if (world.isSpectator(p))
            drawText(std::string(p == 0 ? "Player 1" : "Player 2") + " is out of lives - spectating",
                     22, Vector2f(W / 2.f, H - 80.f + 0.f * p), Color(255, 200, 120), true);

    if (world.getLastPickedFrames(0) > 0 && world.getLastPicked(0) != PowerUpType::Count)
        drawText("P1 got " + powerUpName(world.getLastPicked(0)), 22, Vector2f(W / 2.f, 120.f),
                 Color(90, 230, 255), true);
    if (world.getLastPickedFrames(1) > 0 && world.getLastPicked(1) != PowerUpType::Count)
        drawText("P2 got " + powerUpName(world.getLastPicked(1)), 22, Vector2f(W / 2.f, 150.f),
                 Color(255, 150, 40), true);
    if (bannerFrames > 0)
        drawText("Level " + std::to_string(world.getLevel()), 60, Vector2f(W / 2.f, H / 3.f), Color::Yellow, true);
}

Game::HudText Game::buildHud() const
{
    HudText hud;
    hud.score = "Score: " + std::to_string(scoreBoard.getScore());
    hud.level = "Level: " + std::to_string(world.getLevel());
    hud.bombs = "Bombs: " + std::to_string(world.getBombs());
    hud.lives = "Lives: " + std::to_string(world.getLives());
    static const char* shotNames[] = { "Standard", "Medium", "Bigger", "Advanced" };
    std::string shot = world.getShotMode() == 0 ? "" : std::string(" / ") + shotNames[world.getShotMode()];
    hud.weapon = "Weapon: " + weapon->name() + shot + "   (Esc = pause)";
    if (bannerFrames > 0) hud.banner = "Level " + std::to_string(world.getLevel());
    if (hintFrames > 0) hud.hint = "No bombs left!";

    if (world.getLastPickedFrames() > 0 && world.getLastPicked() != PowerUpType::Count)
        hud.picked = "Got: " + powerUpName(world.getLastPicked());

    // Timed effects that are active now, with seconds left.
    for (int t = 0; t < World::TYPES; ++t)
    {
        PowerUpType type = static_cast<PowerUpType>(t);
        if (!isTimedPowerUp(type) || !world.isActive(type)) continue;
        int frames = world.timerOf(type);
        hud.effects += powerUpName(type) + " " + std::to_string((frames + 59) / 60) + "s   ";
    }
    return hud;
}

void Game::drawHud()
{
    HudText hud = buildHud();
    drawText(hud.score, 24, Vector2f(20.f, 15.f), Color::White);
    drawText(hud.level, 24, Vector2f(20.f, 45.f), Color::White);
    drawText(hud.bombs, 24, Vector2f(20.f, 75.f), Color::White);
    drawText(hud.lives, 24, Vector2f(20.f, 105.f), Color(255, 120, 120));
    drawText(hud.weapon, 18, Vector2f(20.f, H - 35.f), Color(200, 200, 200));
    if (!hud.effects.empty())
        drawText(hud.effects, 20, Vector2f(20.f, 140.f), Color(120, 220, 255));
    if (!hud.picked.empty())
        drawText(hud.picked, 26, Vector2f(W / 2.f, 60.f), Color::White, true);

    if (!hud.banner.empty())
        drawText(hud.banner, 60, Vector2f(W / 2.f, H / 3.f), Color::Yellow, true);

    if (!hud.hint.empty())
        drawText(hud.hint, 28, Vector2f(W / 2.f, H - 120.f), Color::Red, true);
}

void Game::drawPauseOverlay()
{
    RectangleShape shade(Vector2f(static_cast<float>(W), static_cast<float>(H)));
    shade.setFillColor(Color(0, 0, 0, 160));
    window.draw(shade);

    drawText("PAUSED", 72, Vector2f(W / 2.f, H / 2.f - 80.f), Color::White, true);
    drawText("Esc - Resume", 32, Vector2f(W / 2.f, H / 2.f), Color::White, true);
    drawText("M - Main menu", 32, Vector2f(W / 2.f, H / 2.f + 50.f), Color::White, true);
}

void Game::drawGameOver()
{
    RectangleShape shade(Vector2f(static_cast<float>(W), static_cast<float>(H)));
    shade.setFillColor(Color(0, 0, 0, 190));
    window.draw(shade);

    drawText("GAME OVER", 80, Vector2f(W / 2.f, H / 2.f - 120.f), Color(255, 80, 80), true);
    int score = net.role() == NetworkSession::Role::None ? scoreBoard.getScore() : world.getTeamScore();
    drawText("Score: " + std::to_string(score), 40, Vector2f(W / 2.f, H / 2.f - 20.f), Color::White, true);
    drawText("Level reached: " + std::to_string(world.getLevel()), 32,
             Vector2f(W / 2.f, H / 2.f + 40.f), Color::White, true);
    if (net.role() == NetworkSession::Role::Host)
        drawText("Enter - new round      Esc - leave", 28, Vector2f(W / 2.f, H / 2.f + 110.f), Color(180, 180, 180), true);
    else if (net.role() == NetworkSession::Role::Client)
        drawText("Waiting for the host to start a new round      Esc - leave", 26,
                 Vector2f(W / 2.f, H / 2.f + 110.f), Color(180, 180, 180), true);
    else
        drawText("Enter - Main menu", 28, Vector2f(W / 2.f, H / 2.f + 110.f), Color(180, 180, 180), true);
}

void Game::drawText(const std::string& text, unsigned size, Vector2f pos, Color color, bool centered)
{
    if (!fontLoaded) return;

    Text t(font, text, size);
    t.setFillColor(color);
    if (centered)
    {
        FloatRect b = t.getLocalBounds();
        t.setOrigin(Vector2f(b.position.x + b.size.x / 2.f, b.position.y + b.size.y / 2.f));
    }
    t.setPosition(pos);
    window.draw(t);
}
