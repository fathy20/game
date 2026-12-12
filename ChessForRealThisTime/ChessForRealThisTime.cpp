// Asteroids - entry point.
// Architecture and design patterns are documented in docs/Report.md.
#include "Game.h"

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>

#define NOMINMAX
#include <windows.h>

// Assets (images/, sounds/) are loaded by relative path, so the working
// directory must be the folder that holds the exe. This makes double-click,
// shortcuts and launches from any folder work the same way.
static bool useExeFolderAsWorkingDirectory()
{
    wchar_t buffer[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;

    std::error_code ec;
    std::filesystem::current_path(std::filesystem::path(buffer).parent_path(), ec);
    return !ec;
}

// Optional start arguments (used by the two-instance multiplayer test; players normally use the menu):
//   --host <code-file>          open a multiplayer room and write its code to <code-file>
//   --join <ip> <room-code>     join a room on port 5555 with this IP and code
int main(int argc, char* argv[])
{
    if (!useExeFolderAsWorkingDirectory())
        std::cerr << "Asteroids: could not set the working directory to the exe folder.\n";

    std::srand(static_cast<unsigned>(std::time(nullptr)));

    RenderWindow app(VideoMode({ W, H }), "Asteroids!");
    app.setFramerateLimit(60);

    Game game(app);
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--host" && i + 1 < argc) game.autoHost(argv[++i]);
        else if (arg == "--join" && i + 2 < argc)
        {
            game.autoJoin(argv[i + 1], net::DEFAULT_PORT, argv[i + 2]);
            i += 2;
        }
    }
    game.run();

    return 0;
}
