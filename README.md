# Brinefall

A single-player, overhead strategy game written in C11 with raylib. Each operation opens at 2× zoom with a scrollable battlefield and a full-map overview. All art and music are generated locally.

## Play

Install a C compiler, Make, pkg-config and raylib. Tested on macOS with raylib 6.2. With Homebrew, use `brew install raylib pkgconf` if needed.

```sh
make run
```

Choose Tideline for faster fire or Cinder for 20% more hull. Your opponent uses the other fleet. Browse all 13 operations with the arrow keys, mouse wheel or on-screen arrows. Press Enter to deploy. After a victory, Next operation continues with your chosen fleet. Destroying the rival citadel wins any operation. Losing yours ends the game.

| Operation | Objective | Opening move |
| --- | --- | --- |
| First yield | Bring home 600 credits | Guard the drill between the violet crystals and your citadel. Spending credits keeps your harvest progress. |
| Hold the pass | Survive 150 seconds | Build sentries east of the citadel. Reinforce both flanks as waves grow. |
| Breakwater | Destroy the enemy citadel | Build a foundry and gather crawlers before crossing the ridges. |
| Split ridge | Destroy the enemy citadel | Pull damaged units back when enemies focus their fire. |
| Salt rush | Harvest 3,800 credits | Add drills and cover them against raids. |
| Crosswind | Survive 155 seconds | Watch for alternate approaches from the north and south. |
| Gatehouse | Destroy the enemy citadel | Draw out the guard before pushing forward. |
| Dry basin | Harvest 6,400 credits | Cover both crystal fields. Raiders prefer the weaker side. |
| Iron tide | Survive 165 seconds | Support your sentries with mobile units as the enemy adds crawlers. |
| Pincer | Destroy the enemy citadel | Leave defenders on both flanks during the assault. |
| Deep vein | Harvest 9,400 credits | Secure the crystal fields and replace lost drills. Expect interceptors near the rival base. |
| Black surge | Survive 180 seconds | Cover sentries against crawler attacks. |
| Last light | Destroy the enemy citadel | Use forward foundries and assemble a large force to break the guard line. |

Each operation has a fixed biome shared by both fleets. The briefing and radar use the same terrain colors. Shallow water, snow, grass and flat lava seams are passable. Violet crystals remain the resource on every map. Biomes are visual and leave movement costs, income and wave timing unchanged.

## Scouting and camera

- Pan with the arrow keys, middle-button dragging or the battlefield edges. Space returns to the citadel.
- Use Tab or the mouse wheel to switch between the close view and the full map. Zoom follows the pointer.
- Click or drag on the minimap to move the camera. Right-click there to order selected units. The white border shows the viewport.
- The dark grid hides unexplored terrain. Scouted ground stays dimly visible after units leave. Enemy units and current base health require sight. The gold diamond marks the rival citadel from the briefing and remains targetable.
- Units and structures reveal nearby tiles in a circle. Dense trees, reefs, cliffs and other raised obstacles block movement but do not block vision.

## Controls

- Click or drag to select. Hold Shift to add units. A or the Select army button selects all combat units. The sidebar health bar covers the group, or the citadel when nothing is selected. Hover over the portrait for exact health.
- Right-click terrain to move or an enemy to focus fire. Combat units fire automatically in range. Drills resume automatic harvesting after a move.
- Use the sidebar or keys 1–5. Hover over a dimmed choice to see what it needs. Click a highlighted tile to place a building. Right-click or Esc cancels placement.
- Select your own sentries or foundries and press X, Delete or the sidebar Scrap button to remove them. A building under construction returns its full cost. A finished one returns half, plus the cost of any unit it is still training. Use this to reopen a path you walled off.
- P or Esc pauses. M toggles the soundtrack: an orchestral overture on the menu, then in battle the operation's own drum and bass anthem alternating with the 130 BPM breakbeat theme, which carries strings, horns, timpani and a choir. S independently toggles engines, firing sounds and radio-style command tones. Each unit and building type has a distinct acknowledgement, with individual pitch variations. Selecting or commanding the whole army plays a chord. The pause menu offers restart and fleet selection.

| Key | Item | Credits | Function |
| --- | --- | ---: | --- |
| 1 | Foundry | 300 | Trains one combat unit at a time |
| 2 | Sentry | 220 | Defends nearby tiles |
| 3 | Drill | 160 | Built at the citadel, delivers 100 credits per trip |
| 4 | Skimmer | 100 | Fast, lightly armored combat unit |
| 5 | Crawler | 240 | Slow, long-range combat unit |

Drills unload beside the citadel. Harvesting drills pass through friendly units, and idle units step aside for friendly traffic, but buildings block. Leave a gap beside the citadel, or scrap a building to reopen one. Construction extends up to five horizontal or vertical steps from any finished friendly building. Crystals are renewable. The opponent sends timed reinforcements and has no simulated economy. Wave spacing falls from 19 seconds in operation 4 to 10 in operation 13.

## Code layout

Start in [main.c](src/client/main.c) for the frame loop and [game.c](src/sim/game.c) for the simulation tick. The game advances 30 ticks per second. The renderer targets 120 FPS and interpolates movement between tiles. Maps have 32 × 20 tiles and a 128-entity limit. There are no saves or network services.

| Where | What belongs here |
| --- | --- |
| [src/sim](src/sim) | Game rules and state. Use [game.h](src/sim/game.h) from the client. The simulation shares private helpers through [internal.h](src/sim/internal.h). |
| [src/sim/campaign.c](src/sim/campaign.c) | The operations table: objectives, biomes, wave intervals, garrisons and enemy tactics. Also terrain and starting forces. [ai.c](src/sim/ai.c) applies the tactics to wave composition and enemy assignments. |
| [src/sim/combat.c](src/sim/combat.c) | Target selection, combat and movement orders. [navigation.c](src/sim/navigation.c) finds a route and [economy.c](src/sim/economy.c) handles drills, placement and production. |
| [src/client](src/client) | Raylib window, input, camera, menus, HUD and rendering. [App](src/client/app.h) owns the running session. Each screen has an update function for input and a draw function that only draws. |
| [input.c](src/client/input.c) | Dispatches orders and purchases. [camera.c](src/client/camera.c) handles panning and zoom. [selection.c](src/client/selection.c) and [view.h](src/client/view.h) are tested without raylib. |
| [art.c](src/client/art.c) | Builds the sprite atlas. [vista.c](src/client/vista.c) paints the menu background, [terrain.c](src/client/terrain.c) draws biome tiles, and [crystals.c](src/client/crystals.c) draws deposits and their glow. |
| [src/audio](src/audio) | Music and effect synthesis, sharing [synth.h](src/audio/synth.h). [music.c](src/audio/music.c) picks, loops and fades songs. [theme.c](src/audio/theme.c), [overture.c](src/audio/overture.c) and [anthems.c](src/audio/anthems.c) compose them from the instruments in [ensemble.c](src/audio/ensemble.c). The raylib stream lives in [client/sound.c](src/client/sound.c). |
| [test](test) | Headless simulation, camera, selection and audio tests, including scripted campaign wins. |

## Development

- `make` builds the game. Object files and header dependencies go in `build/`.
- `make test` runs the headless tests without raylib or a window.
- `make sanitize` runs the same tests under AddressSanitizer and UndefinedBehaviorSanitizer.
- `make analyze` runs the Clang Static Analyzer over every source file and prints any findings. It needs clang.
- `make run ARGS=--telemetry` (or `./brinefall --telemetry`) adds a developer overlay with frame rate, time per frame phase, tick cost, audio synthesis load and entity counts, and prints the same report to the terminal once a second. F3 hides and shows the overlay.
- `make smoke` runs a muted hidden window, reports frame timing and exports `/tmp/brinefall-*.png` for visual checks, including a gallery of all 13 biomes at `/tmp/brinefall-biomes.png`. It requires a desktop session.
- `make format` applies [.clang-format](.clang-format). Use `make check-format` to check without editing. Both use clang-format on PATH or the macOS Command Line Tools version.
- `make clean` removes generated binaries, object files and dependency files.
