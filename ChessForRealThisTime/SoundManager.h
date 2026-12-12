#pragma once
#include "Assets.h"
#include "Observer.h"
#include "SFML/Audio.hpp"
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

// Singleton: one place that owns every loaded sound buffer.
class SoundManager
{
public:
    static SoundManager& instance()
    {
        static SoundManager inst;
        return inst;
    }

    SoundManager(const SoundManager&) = delete;
    SoundManager& operator=(const SoundManager&) = delete;

    // Loading a name twice keeps the first buffer: replacing it would destroy
    // a buffer that a playing Sound still refers to.
    bool load(const std::string& name, const std::string& path)
    {
        if (buffers.count(name)) return true;
        auto buffer = std::make_unique<SoundBuffer>();
        std::vector<unsigned char> data;
        bool ok = loadEmbeddedAsset(path, data)
            ? buffer->loadFromMemory(data.data(), data.size())   // built into Asteroids.exe
            : buffer->loadFromFile(path);                         // next to the exe (Debug/tests)
        if (!ok) return false;
        buffers[name] = std::move(buffer);
        return true;
    }

    bool has(const std::string& name) const { return buffers.count(name) > 0; }

    // Number of sounds the audio device is playing right now (used by tests).
    int playingVoices() const
    {
        return static_cast<int>(std::count_if(playing.begin(), playing.end(),
            [](const std::unique_ptr<Sound>& s) { return s->getStatus() == SoundSource::Status::Playing; }));
    }

    // Recorded for tests: the last sound started and how many were started.
    std::string lastPlayed;
    int playCount = 0;

    // Settings screen: sound on/off. When off, play() does nothing.
    inline static bool enabled = true;

    void play(const std::string& name)
    {
        if (!enabled) return;
        // Drop sounds that already finished, then start a new voice.
        playing.erase(std::remove_if(playing.begin(), playing.end(),
                          [](const std::unique_ptr<Sound>& s) {
                              return s->getStatus() != SoundSource::Status::Playing;
                          }),
                      playing.end());

        auto it = buffers.find(name);
        if (it == buffers.end()) return;

        auto sound = std::make_unique<Sound>(*it->second);
        sound->play();
        lastPlayed = name;
        ++playCount;
        playing.push_back(std::move(sound));
    }

private:
    SoundManager() = default;

    std::map<std::string, std::unique_ptr<SoundBuffer>> buffers;
    std::vector<std::unique_ptr<Sound>> playing;
};

// Observer that turns game events into sound effects.
class SoundEffectsObserver : public GameObserver
{
public:
    void onGameEvent(GameEvent event, int) override
    {
        SoundManager& audio = SoundManager::instance();
        switch (event)
        {
        case GameEvent::BulletFired:       audio.play("shoot"); break;
        case GameEvent::AsteroidDestroyed: audio.play("hit");   break;
        case GameEvent::ShipHit:           audio.play("crash"); break;
        case GameEvent::BombDetonated:     audio.play("bomb");  break;
        case GameEvent::LevelUp:           audio.play("levelup"); break;
        case GameEvent::GiftCollected:     audio.play("powerup"); break;
        }
    }
};
