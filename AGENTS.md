# Working on Brinefall

Brinefall is a single-player C11 RTS. The client uses raylib for graphics, input
and audio output. The game generates its art and sound locally. See
[README.md](README.md) for setup, controls and the campaign walkthrough.

## Follow a frame

1. [main.c](src/client/main.c) owns the window and frame loop.
   [App](src/client/app.h) holds the current screen, camera, textures, audio
   state and one [Game](src/sim/game.h). `startOperation` calls `initGame`
   and renders the static terrain into a texture.
2. Each frame runs the update function for the screen shown at the start of
   the frame, then draws the current screen. During battle,
   [input.c](src/client/input.c) translates player actions into selection
   changes and simulation calls such as `order`, `build` and `train`, and
   `updateHud` handles sidebar buttons. Draw functions take a `const App *`
   and never change state.
3. The client accumulates elapsed seconds and calls [tick](src/sim/game.c) at
   **30 Hz**. A frame may run zero or several ticks. Each tick processes waves,
   production, movement and combat, then updates sight and checks the outcome.
   Keep gameplay timers in simulation ticks. The **120 FPS** render target is
   independent of game speed.
4. [battlefield.c](src/client/battlefield.c) draws the terrain, crystal glow,
   fog and entities. [hud.c](src/client/hud.c) draws the sidebar and radar.
   [menu.c](src/client/menu.c) handles operation selection and overlays.
5. [sound.c](src/client/sound.c) feeds the raylib stream from
   [music.c](src/audio/music.c) and [effects.c](src/audio/effects.c).
   Read movement and firing flags after each tick. The next tick clears them.

## Where to change behavior

| Task | Start here | Check alongside it |
| --- | --- | --- |
| Operations and difficulty | The `operations` table in [campaign.c](src/sim/campaign.c) holds each operation's goal, biome, garrison and `EnemyTactics`. Its ridge layouts and starting forces are in the same file. [ai.c](src/sim/ai.c) applies the tactics to waves and targeting. | Operation indices are zero-based. Add behavior as a named `EnemyTactics` flag rather than testing the operation number. Check `OPERATION_COUNT`, both fleets, preview geometry and scripted wins. |
| Units and buildings | [game.c](src/sim/game.c) defines `unitStats`, including descriptions and sight radii, and slot allocation. [economy.c](src/sim/economy.c) handles placement, training and harvesting. | Check `shopItems` hotkeys in [input.c](src/client/input.c), sprite dispatch in [art.c](src/client/art.c) and the cue tables in [effects.c](src/audio/effects.c). |
| Movement and targeting | [navigation.c](src/sim/navigation.c) uses breadth-first search. [combat.c](src/sim/combat.c) resolves targeting and attacks. | Test blocked destinations, occupied tiles, briefly blocked units and targets lost under fog. |
| Camera and selection | [camera.c](src/client/camera.c) reads input. [view.h](src/client/view.h) maps coordinates and interpolates sprites. [selection.c](src/client/selection.c) performs hit testing. | Keep clicks aligned with moving sprites at both zoom levels. Test radar edges and overlapping units. |
| Soundtrack | [music.c](src/audio/music.c) selects, loops and fades songs. Each operation's anthem is one row of the `anthems` table in [anthems.c](src/audio/anthems.c). [ensemble.c](src/audio/ensemble.c) holds the shared instruments. | Keep one anthem per operation. Pattern strings span exactly two bars. Check song levels in `make test` output and listen to a render. |
| Artwork | [terrain.c](src/client/terrain.c) draws biomes, [crystals.c](src/client/crystals.c) draws deposits and glow, and [vista.c](src/client/vista.c) paints the menu. | Keep static terrain separate from animated effects. Check the radar, briefing and fog as well as the battlefield. |

## Conventions that affect correctness

- Use [game.h](src/sim/game.h) for the simulation API. Keep
  [internal.h](src/sim/internal.h) private to the simulation. Keep raylib
  dependencies out of the simulation, audio synthesis and headless tests.
- Maps are 32 × 20 tiles. Index grids as `[y][x]`. Entities use tile coordinates.
  The camera uses world pixels. Screen coordinates include the HUD offset.
  Use `spritePosition` for both drawing and picking because the simulation
  updates a unit's tile at the **start** of its movement.
- `TEAM_PLAYER` is the player whichever fleet they chose. `game->teamFleet`
  maps each team to Tideline or Cinder for bonuses, colors and sprites.
  `PLAYER_CITADEL_SLOT` and `ENEMY_CITADEL_SLOT` identify entity slots. Read
  citadel positions from those entities rather than hard-coding coordinates.
  Dead slots are reused, so preserve the stale-target cleanup in `spawn`.
  The rival citadel is a known objective even under fog.
- Classify unit kinds with `isStructure` and `isArmyUnit`. Never compare kind
  values. Tables indexed by kind, cue or direction use designated initializers.
  `Sight` is the one enum whose order is used: fog compares visibility levels.
- `constructionTicks` counts down a new building. `trainingTicks` and
  `trainingKind` track a unit in production. A completed building training a
  unit still extends the base. Keep `findBuildArea` consistent with
  `canBuild` and use `productionStatus` for shared HUD and training decisions.
- A unit that cannot step keeps its order for about two seconds before giving
  up (`blockedSteps`). The simulation sets `facing` so the renderer has no
  per-slot state.

## Development and verification

Write a failing regression test before changing behavior, then implement the
change and rerun the relevant checks. [test/tests.c](test/tests.c) covers the
simulation and owns the entry point. [test/view.c](test/view.c) covers camera
and selection. [test/audio.c](test/audio.c) covers synthesis and cues. Each
file exposes one suite declared in [test/suites.h](test/suites.h). Name tests
for the behavior they check, and wire new ones into their file's suite. The [Makefile](Makefile) discovers test sources
automatically and explicitly includes `src/client/selection.c` and `src/client/telemetry.c` in
`CORE` so the tests can run without raylib.

| Command | Purpose |
| --- | --- |
| `make test` | Run the headless suite with a C11 compiler and Make. |
| `make sanitize` | Run the headless suite with AddressSanitizer and UndefinedBehaviorSanitizer. |
| `make analyze` | Run the Clang Static Analyzer over every source file and print its findings. |
| `make run ARGS=--telemetry` | Play with a performance overlay (F3 toggles it) and print a one-line report each second. |
| `make check-format` | Check C sources and headers against [.clang-format](.clang-format). `make format` rewrites them. |
| `make` or `make run` | Build or launch the game with raylib and pkg-config. |
| `make smoke` | Run a muted hidden window on a desktop, measure 360 frames and export `/tmp/brinefall-*.png`. |

For rendering changes, inspect the captures from [smoke.c](src/client/smoke.c).
The smoke run reports timing and writes images without comparing them.
Live FPS text and animation phases can differ between runs. Treat `build/`
and `brinefall` as generated output.
