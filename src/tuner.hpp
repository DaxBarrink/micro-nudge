#pragma once

#include <cmath>

namespace micro_nudge {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

enum class SpikeDir { Up, Down };

struct Spike {
    Vec2 anchor; // trail position where the spike was originally placed
    Vec2 pos;    // current position
    float scale = 0.1f;
    SpikeDir dir = SpikeDir::Up; // first spike -> top, second spike -> bottom
    float offset = 0.0f;         // distance moved along dir from anchor

    enum class Phase { Coarse, Toward, Fine, Done };
    Phase phase = Phase::Coarse;
};

inline float dirSign(SpikeDir d) {
    return d == SpikeDir::Up ? 1.0f : -1.0f;
}

inline void applyOffset(Spike& s) {
    s.pos = s.anchor;
    s.pos.y += dirSign(s.dir) * s.offset;
}

inline bool isDone(const Spike& s) {
    return s.phase == Spike::Phase::Done;
}

// Called when the bot dies to this spike.
inline void onDeath(Spike& s) {
    switch (s.phase) {
        case Spike::Phase::Coarse:
            s.offset += 1.0f; // first iteration: 1 unit away from the trail
            break;
        case Spike::Phase::Toward:
            s.offset += 0.01f; // died while closing in -> fine steps away
            s.phase = Spike::Phase::Fine;
            break;
        case Spike::Phase::Fine:
            s.offset += 0.01f;
            break;
        case Spike::Phase::Done:
            break;
    }
    applyOffset(s);
}

// Called when the bot survives this spike.
inline void onPass(Spike& s) {
    switch (s.phase) {
        case Spike::Phase::Coarse:
            s.phase = Spike::Phase::Toward;
            s.offset -= 0.1f; // survive -> nudge 0.1 toward the player
            break;
        case Spike::Phase::Toward:
            s.offset -= 0.1f;
            break;
        case Spike::Phase::Fine:
            s.phase = Spike::Phase::Done; // fine-tuned until pass, keep position
            break;
        case Spike::Phase::Done:
            break;
    }
    if (s.offset < 0.0f) {
        s.offset = 0.0f;
    }
    if (s.phase == Spike::Phase::Toward && s.offset == 0.0f) {
        s.phase = Spike::Phase::Done; // cannot get any closer without dying
    }
    applyOffset(s);
}

} // namespace micro_nudge
