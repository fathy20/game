#include "Game.h"

#include <iostream>

// Asset paths are relative to the working directory. The exe sets it to its own folder at start.
// A missing file is reported on stderr instead of failing silently.
static void reportIfMissing(bool loaded, const char* path)
{
    if (!loaded) std::cerr << "Asteroids: could not load asset: " << path << "\n";
}

static constexpr int RAPID_FIRE_COOLDOWN = 6;   // frames between shots while Rapid Fire is active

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
    reportIfMissing(texShip.loadFromFile("images/spaceship.png"), "images/spaceship.png");
    reportIfMissing(texBackground.loadFromFile("images/background.jpg"), "images/background.jpg");
    reportIfMissing(texExplosion.loadFromFile("images/explosions/type_C.png"), "images/explosions/type_C.png");
    reportIfMissing(texRock.loadFromFile("images/rock.png"), "images/rock.png");
    reportIfMissing(texBullet.loadFromFile("images/fire_blue.png"), "images/fire_blue.png");
    reportIfMissing(texRockSmall.loadFromFile("images/rock_small.png"), "images/rock_small.png");
    reportIfMissing(texShipExplosion.loadFromFile("images/explosions/type_B.png"), "images/explosions/type_B.png");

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
            window.close();
            return;
        }

        const auto* key = event->getIf<Event::KeyPressed>();
        if (!key) continue;

        switch (state)
        {
        case GameState::Menu:     onMenuKey(key->code);     break;
        case GameState::Playing:  onPlayingKey(key->code);  break;
        case GameState::Paused:   onPausedKey(key->code);   break;
        case GameState::GameOver: onGameOverKey(key->code); break;
        }
    }
}

void Game::onMenuKey(Keyboard::Key key)
{
    const int items = 2;
    if (key == Keyboard::Key::Up)        menuIndex = (menuIndex + items - 1) % items;
    else if (key == Keyboard::Key::Down) menuIndex = (menuIndex + 1) % items;
    else if (key == Keyboard::Key::Enter)
    {
        if (menuIndex == 0) startNewGame();
        else window.close();
    }
    else if (key == Keyboard::Key::Escape) window.close();
}

void Game::onPlayingKey(Keyboard::Key key)
{
    if (key == Keyboard::Key::Escape)     state = GameState::Paused;
    else if (key == Keyboard::Key::Space)
    {
        if (weapon == &bomb && world.getBombs() == 0) hintFrames = HINT_FRAMES;
        else activeWeapon()->fire(world);
    }
    else if (key == Keyboard::Key::Num1) weapon = &blaster;
    else if (key == Keyboard::Key::Num2) weapon = &bomb;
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
    world.newGame();
    weapon = &blaster;
    lastLevel = world.getLevel();
    bannerFrames = BANNER_FRAMES;
    hintFrames = 0;
    fireCooldown = 0;
    state = GameState::Playing;
}

void Game::update()
{
    if (state != GameState::Playing) return;

    Player& ship = world.getShip();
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

    if (world.getLevel() != lastLevel)
    {
        lastLevel = world.getLevel();
        bannerFrames = BANNER_FRAMES;
    }
    if (bannerFrames > 0) --bannerFrames;
    if (hintFrames > 0) --hintFrames;
}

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
    }

    window.display();
}

void Game::drawMenu()
{
    drawText("ASTEROIDS", 84, Vector2f(W / 2.f, 220.f), Color::White, true);

    const char* items[] = { "Start Game", "Exit" };
    for (int i = 0; i < 2; i++)
    {
        std::string label = std::string(i == menuIndex ? "> " : "  ") + items[i];
        drawText(label, 40, Vector2f(W / 2.f, 400.f + i * 70.f),
                 i == menuIndex ? Color::Yellow : Color(180, 180, 180), true);
    }

    drawText("Up/Down: select    Enter: confirm", 20, Vector2f(W / 2.f, H - 150.f),
             Color(160, 160, 160), true);
    drawText("In game: Left/Right turn, Up thrust, Down reverse, Space fire, 1 Blaster, 2 Bomb, Esc pause",
             18, Vector2f(W / 2.f, H - 115.f), Color(160, 160, 160), true);
    drawText("Power-ups fall from destroyed asteroids. Every 5th level has a golden Mystery Box.",
             18, Vector2f(W / 2.f, H - 90.f), Color(160, 160, 160), true);
    drawText("Made by: Fathy Ahmed, Abdullah Reda, Ahmed Ragab, Mohamed Mohsen",
             18, Vector2f(W / 2.f, H - 50.f), Color(120, 120, 120), true);
}

Game::HudText Game::buildHud() const
{
    HudText hud;
    hud.score = "Score: " + std::to_string(scoreBoard.getScore());
    hud.level = "Level: " + std::to_string(world.getLevel());
    hud.bombs = "Bombs: " + std::to_string(world.getBombs());
    hud.lives = "Lives: " + std::to_string(world.getLives());
    hud.weapon = "Weapon: " + weapon->name() + "   (Esc = pause)";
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
    drawText("Score: " + std::to_string(scoreBoard.getScore()), 40,
             Vector2f(W / 2.f, H / 2.f - 20.f), Color::White, true);
    drawText("Level reached: " + std::to_string(world.getLevel()), 32,
             Vector2f(W / 2.f, H / 2.f + 40.f), Color::White, true);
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
