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

int main()
{
    if (!useExeFolderAsWorkingDirectory())
        std::cerr << "Asteroids: could not set the working directory to the exe folder.\n";

    std::srand(static_cast<unsigned>(std::time(nullptr)));

    RenderWindow app(VideoMode({ W, H }), "Asteroids!");
    app.setFramerateLimit(60);

    Game game(app);
    game.run();

    return 0;
}
