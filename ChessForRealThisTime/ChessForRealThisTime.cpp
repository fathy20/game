// Asteroids - entry point.
// Architecture and design patterns are documented in docs/Report.md.
#include "Game.h"

#include <cstdlib>
#include <ctime>

int main()
{
    std::srand(static_cast<unsigned>(std::time(nullptr)));

    RenderWindow app(VideoMode({ W, H }), "Asteroids!");
    app.setFramerateLimit(60);

    Game game(app);
    game.run();

    return 0;
}
