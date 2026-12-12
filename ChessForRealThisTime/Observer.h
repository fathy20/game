#pragma once
#include <algorithm>
#include <vector>

// Observer pattern: the game world publishes events, and any number of
// observers (score, sound, ...) react without the world knowing them.
enum class GameEvent { BulletFired, AsteroidDestroyed, ShipHit, BombDetonated, LevelUp, GiftCollected };

class GameObserver
{
public:
    virtual ~GameObserver() = default;
    virtual void onGameEvent(GameEvent event, int value) = 0;
};

class GameSubject
{
public:
    void registerObserver(GameObserver* observer) { observers.push_back(observer); }

    void removeObserver(GameObserver* observer)
    {
        observers.erase(std::remove(observers.begin(), observers.end(), observer), observers.end());
    }

    void notifyObservers(GameEvent event, int value = 0)
    {
        for (GameObserver* o : observers) o->onGameEvent(event, value);
    }

private:
    std::vector<GameObserver*> observers;
};
