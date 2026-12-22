# micro-nudge

Geode mod for Geometry Dash **2.2091**.

Loads a **`.slc` bot replay** (slc v3, e.g. from the Silicate mod) and
iteratively tunes **2 spikes scaled to 0.1** around the recorded player trail
to make the level as hard as possible while still beatable:

- spike A moves toward the **top**, spike B toward the **bottom**
- on death the killing spike moves **1 unit** in its direction
- on survive it moves **0.1 toward the player**
- on death again it moves **0.01 at a time until the bot passes**

## Layout

- `src/tuner.hpp` — platform-independent spike-tuning state machine
- `src/slc_loader.hpp` — slc v3 replay loading (via `silicate-bot/slc`)
- `src/main.cpp` — Geode mod entry point / in-game integration
- `tests/run_tests.cpp` — standalone tests for the core logic

## Build (Geode SDK)

```bash
export GEODE_SDK=/path/to/geode-sdk
git submodule update --init --recursive # if using the SDK as a submodule
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Or use the official cross-compilation toolchain on Linux:

```bash
docker run --rm -v "$PWD":/code -w /code ghcr.io/geode-sdk/geode:windows-latest /bin/bash
# inside the container:
export GEODE_SDK=/opt/geode-sdk # see image README
cmake -B build && cmake --build build --config Release
```

## Tests (no Geode SDK needed)

```bash
g++ -std=c++23 -O2 -I src -I /path/to/slc/include tests/run_tests.cpp -o run_tests
./run_tests
```

## Usage

1. Build and install the mod.
2. Put your bot replay at `bot.slc` in the mod's save directory
   (`daxbarrink.micro-nudge`).
3. Start a level that the bot can beat, pause the game, and click **Nudge**
   in the pause menu.

The mod records the player trail while playing the bot, places 2 spikes
(scale 0.1) on the trail, and iteratively tunes them with fast retries:
spike A moves up, spike B moves down; on death the killing spike moves
1 unit away, on survive it moves 0.1 toward the player, and on death again
it moves 0.01 at a time until the bot passes.

## Status

The core tuning logic and `.slc` loading are covered by standalone tests.
The in-game runner in `src/main.cpp` (bot playback, trail recording,
death/pass detection, iterative spike tuning) is implemented but has **not
been compile-tested against the Geode SDK** in this environment — build it
and report any API errors.
