# micro-nudge

Geode mod for Geometry Dash **2.2091**.

Loads a **`.slc` bot replay** (slc v3, e.g. from the Silicate mod) and uses it
to place spikes around the player trail, then auto-playtests and tunes them.

## Editor pause menu

In the **level editor**, press **Esc** to open the editor pause menu:

- **Circular spike + arrow button** — opens the settings popup.
- **Auto** — picks a `.slc` file and starts an automatic playtest:
  1. Records the player trail while playing the bot.
  2. Places **2 spikes per input event** (press or release) at the player’s
     position at that moment.
  3. Plays the level again with the spikes.
  4. On death, moves the spike that killed the player and shows a popup
     **“Moved spike X units”** (1 unit first, then 0.01 fine steps), then retries.
  5. On passing, shows **“Level passed”**.

## Settings popup

- **Import macro** — file picker to choose any `.slc` file.
- **TPS** — ticks-per-second value (auto-filled from the file).
- **Duration** — macro length in seconds: last input frame / TPS.
- **Start** / **Stop** — segment in seconds; **Segment** shows stop − start.
- **Calculate** — recomputes after editing.
- **Place** — pastes all current spikes into the editor level and shows
  **“X objects pasted”** (or an error if they can’t be loaded).

## Gameplay pause menu

- **Nudge** — loads `bot.slc` from the mod save directory and runs the same
  record → place spikes → playtest → tune-on-death flow.

## Layout

- `src/tuner.hpp` — platform-independent spike-tuning state machine
- `src/slc_loader.hpp` — slc v3 replay loading (via `silicate-bot/slc`)
- `src/editor_menu.hpp` — settings popup and shared spike state
- `src/main.cpp` — Geode hooks: playback, trail recording, spike placement,
  auto playtest, death/pass handling
- `tests/run_tests.cpp` — standalone tests for the core logic

## Quick build with the Geode CLI (recommended)

```bash
geode build
```

If asked for a target platform, choose **Windows (Win64)**.

## Build on Linux / Xubuntu (Docker alternative)

Plain CMake on Linux does **not** work for a Windows Geode mod. Use the
official Geode Docker image instead:

```bash
docker run --rm -it -v "$PWD":/code -w /code ghcr.io/geode-sdk/geode:windows-latest
```

Inside the container:

```bash
build
```

## Build on Windows (native)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Tests (no Geode SDK needed)

```bash
g++ -std=c++23 -O2 -I src -I /path/to/slc/include tests/run_tests.cpp -o run_tests
./run_tests
```

## Status

The core tuning logic and `.slc` loading are covered by standalone tests.
The Geode integration is implemented but has **not been compile-tested
against the Geode SDK** in this environment — build it and report any API
errors. Note that placing 2 spikes per input event creates many objects for
long macros, which may affect performance.
