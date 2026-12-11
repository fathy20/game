#pragma once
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

    bool load(const std::string& name, const std::string& path)
    {
        auto buffer = std::make_unique<SoundBuffer>();
        if (!buffer->loadFromFile(path)) return false;
        buffers[name] = std::move(buffer);
        return true;
    }

    void play(const std::string& name)
    {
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
        }
    }
};
