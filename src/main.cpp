#include <Geode/Geode.hpp>

#include "slc_loader.hpp"
#include "tuner.hpp"

using namespace geode::prelude;

// micro-nudge
//
// Loads a .slc bot replay and iteratively tunes 2 spikes (scale 0.1) around
// the recorded player trail:
//   - spike A moves toward the top, spike B toward the bottom
//   - on death the killing spike moves 1 unit in its direction
//   - on survive it moves 0.1 toward the player
//   - on death again it moves 0.01 at a time until the bot passes
//
// The platform-independent tuning logic lives in tuner.hpp and is covered by
// tests/run_tests.cpp. The in-game runner (PlayLayer hooks for .slc playback,
// trail recording and spike placement) is built on top of this core.

$on_mod(Loaded) {
    log::info("micro-nudge loaded");
}
