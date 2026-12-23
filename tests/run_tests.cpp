// Standalone tests for the platform-independent core:
//   - spike tuning state machine (tuner.hpp)
//   - .slc v3 loading (slc_loader.hpp)
//
// Build (from the repo root, with the silicate-bot/slc headers available):
//   g++ -std=c++23 -O2 -I src -I <slc>/include tests/run_tests.cpp -o run_tests

#include "slc_loader.hpp"
#include "tuner.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>

using namespace micro_nudge;

struct Sim {
    Vec2 player{0.0f, 0.0f};
    float killRadius = 0.5f;

    bool kills(const Spike& s) const {
        float dx = s.pos.x - player.x;
        float dy = s.pos.y - player.y;
        return std::sqrt(dx * dx + dy * dy) < killRadius;
    }
};

static Spike makeSpike(SpikeDir dir) {
    Spike s;
    s.anchor = {0.0f, 0.0f}; // placed on the trail
    s.pos = s.anchor;
    s.dir = dir;
    s.scale = 0.1f;
    return s;
}

static void testTunerConverges(SpikeDir dir) {
    Sim sim;
    Spike s = makeSpike(dir);
    assert(s.scale == 0.1f);
    assert(sim.kills(s)); // starts on the trail -> death

    int guard = 0;
    while (!isDone(s) && guard++ < 10000) {
        if (sim.kills(s)) {
            onDeath(s);
        } else {
            onPass(s);
        }
    }
    assert(isDone(s));
    assert(!sim.kills(s)); // final position must be survivable

    float finalDist = std::fabs(s.pos.y - sim.player.y);
    assert(finalDist >= sim.killRadius);
    assert(finalDist <= sim.killRadius + 0.11f); // 0.1 toward-step + 0.01 fine-step

    float sign = dirSign(dir);
    assert(s.pos.y * sign > 0.0f); // moved to its own side (top or bottom)
}

static void testTwoSpikesOppositeDirections() {
    Spike a = makeSpike(SpikeDir::Up);
    Spike b = makeSpike(SpikeDir::Down);
    Sim sim;

    for (int i = 0; i < 200 && (!isDone(a) || !isDone(b)); i++) {
        if (sim.kills(a) && !isDone(a)) {
            onDeath(a);
        } else if (!isDone(a)) {
            onPass(a);
        }
        if (sim.kills(b) && !isDone(b)) {
            onDeath(b);
        } else if (!isDone(b)) {
            onPass(b);
        }
    }
    assert(isDone(a) && isDone(b));
    assert(a.pos.y > 0.0f && b.pos.y < 0.0f); // one top, one bottom
}

static void testSlcRoundTrip() {
    namespace v3 = slc::v3;
    using AT = v3::Action::ActionType;

    v3::ActionAtom actions;
    actions.addAction(400, AT::Jump, true, false);
    actions.addAction(500, AT::Jump, false, false);
    actions.addAction(700, AT::Jump, true, true);

    slc::Replay<> replay{};
    replay.m_meta.m_tps = 920.0;
    replay.m_meta.m_seed = 1;
    replay.m_meta.m_build = 0;
    replay.m_atoms.add(std::move(actions));

    const char* path = "/tmp/micro_nudge_test_bot.slc";
    {
        std::ofstream out(path, std::ios::binary);
        auto res = replay.write(out);
        assert(res.has_value());
    }

    BotReplay loaded;
    std::string error;
    assert(loadSlc(path, loaded, error));
    assert(loaded.tps == 920.0);
    assert(loaded.actions.size() == 3);
    assert(loaded.actions[0].frame == 400 && loaded.actions[0].holding &&
           !loaded.actions[0].player2);
    assert(loaded.actions[1].frame == 500 && !loaded.actions[1].holding);
    assert(loaded.actions[2].frame == 700 && loaded.actions[2].player2);

    BotReplay missing;
    assert(!loadSlc("/tmp/definitely-not-here.slc", missing, error));
}

int main() {
    testTunerConverges(SpikeDir::Up);
    testTunerConverges(SpikeDir::Down);
    testTwoSpikesOppositeDirections();
    testSlcRoundTrip();
    std::cout << "all micro-nudge core tests passed\n";
    return 0;
}
