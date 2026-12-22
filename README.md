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

## Quick build with the Geode CLI (recommended)

If the `geode` CLI is installed, this is the simplest way — it handles the
SDK and the Windows cross toolchain for you:

```bash
geode build
```

If asked for a target platform, choose **Windows (Win64)**.

## Build on Linux / Xubuntu (Docker alternative)

Plain CMake on Linux does **not** work for a Windows Geode mod: the SDK asks
for `GEODE_TARGET_PLATFORM`, and even setting `GEODE_TARGET_PLATFORM=Win64`
is not enough without the Windows cross toolchain (MSVC-compatible clang +
Windows libs). Use the official Geode Docker image instead — it contains the
Geode SDK, the Windows cross toolchain, and a `build` helper:

```bash
docker run --rm -it -v "$PWD":/code -w /code ghcr.io/geode-sdk/geode:windows-latest
```

The first run downloads a large image. If the `windows-latest` tag is not
found, try `ghcr.io/geode-sdk/geode:windows-6.1.0`.

Inside the container, configure and build with:

```bash
build
```

Or manually with the provided presets:

```bash
cmake --preset win --presets-file /docker/CMakePresets.json
cmake --build --preset win --presets-file /docker/CMakePresets.json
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

## Editor settings menu

In the **level editor**, press **Esc** to open the editor pause menu and click
the circular **spike + arrow** button to open the settings popup:

- **Import macro** opens a file picker so you can choose any `.slc` file.
- **TPS** sets the ticks-per-second value.
- **Duration** shows the macro length in seconds: last input frame / TPS.
- **Start** and **Stop** set a segment in seconds; **Segment** shows stop − start.
- **Calculate** recomputes the values after editing.
- **Place** pastes the 2 spikes into the current editor level and shows
  “X objects pasted” (or an error if the editor/objects can’t be loaded).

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
