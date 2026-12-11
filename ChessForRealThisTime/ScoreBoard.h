#pragma once
#include "Observer.h"

// Observer that keeps the player's score. It only reacts to events; it does
// not know about asteroids, bullets or the bomb.
class ScoreBoard : public GameObserver
{
public:
    void onGameEvent(GameEvent event, int value) override
    {
        if (event == GameEvent::AsteroidDestroyed) score += value;
    }

    int getScore() const { return score; }
    void reset() { score = 0; }

private:
    int score = 0;
};
