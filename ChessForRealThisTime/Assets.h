#pragma once
// Loads game assets from the executable when they are embedded (app.rc, ids in AssetTable.h),
// and from the folder next to the exe otherwise. Embedding makes Asteroids.exe work on its own.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "AssetTable.h"
#include "SFML/Graphics.hpp"

// Copies an embedded resource (named by its relative path, e.g. "images/rock.png") into `out`.
// Returns false when the path is not embedded (for example in tests that run from the source tree).
inline bool loadEmbeddedAsset(const std::string& path, std::vector<unsigned char>& out)
{
    for (const EmbeddedAsset& asset : kEmbeddedAssets)
    {
        if (path != asset.path) continue;
        HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(asset.id), MAKEINTRESOURCEW(10));   // 10 = RT_RCDATA
        if (!res) return false;
        HGLOBAL handle = LoadResource(nullptr, res);
        if (!handle) return false;
        const void* data = LockResource(handle);
        DWORD size = SizeofResource(nullptr, res);
        if (!data || size == 0) return false;
        const unsigned char* bytes = static_cast<const unsigned char*>(data);
        out.assign(bytes, bytes + size);
        return true;
    }
    return false;
}

// Loads a texture from the embedded resource, or from the file if it is not embedded.
inline bool loadTextureAsset(sf::Texture& texture, const std::string& path)
{
    std::vector<unsigned char> data;
    if (loadEmbeddedAsset(path, data))
        return texture.loadFromMemory(data.data(), data.size());
    return texture.loadFromFile(path);
}
