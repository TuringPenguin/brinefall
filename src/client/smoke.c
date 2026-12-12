#include "app.h"
#include "art.h"
#include <stdio.h>

// `brinefall --smoke` drives a hidden window through a fixed script, exporting
// screenshots to /tmp for visual checks and reporting frame timing.

enum {
    BENCHMARK_START_FRAME = 60,
    BENCHMARK_FRAMES = 360,
    BIOME_COLUMNS = 3,
    BIOME_CELL_WIDTH = 352,
    BIOME_CELL_HEIGHT = 160,
    BIOME_CROP_HEIGHT = 128,
    BIOME_LABEL_HEIGHT = 28
};

static void exportRenderTexture(RenderTexture2D texture, const char *path) {
    Image image = LoadImageFromTexture(texture.texture);
    ImageFlipVertical(&image);
    ExportImage(image, path);
    UnloadImage(image);
}

// Draws a native-resolution crop of each operation's terrain into a contact sheet.
static void captureBiomes(App *app) {
    int rows = (OPERATION_COUNT + BIOME_COLUMNS - 1) / BIOME_COLUMNS;
    RenderTexture2D sheet =
        LoadRenderTexture(BIOME_COLUMNS * BIOME_CELL_WIDTH, rows * BIOME_CELL_HEIGHT);
    BeginTextureMode(sheet);
    ClearBackground(palette.ink);
    EndTextureMode();
    for (int operation = 0; operation < OPERATION_COUNT; operation++) {
        Game map;
        initGame(&map, operation, FLEET_TIDELINE);
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                map.sight[y][x] = SIGHT_VISIBLE;
            }
        }
        BeginTextureMode(app->terrainLayer);
        drawTerrain(&map);
        drawCrystalGlow(&map, 0);
        EndTextureMode();

        int cellX = operation % BIOME_COLUMNS * BIOME_CELL_WIDTH;
        int cellY = operation / BIOME_COLUMNS * BIOME_CELL_HEIGHT;
        // The steppe's columns stand taller, so crop it higher. Show the final map in full width.
        bool last = operation == OPERATION_COUNT - 1;
        int cropBottom = operations[operation].biome == BIOME_STEPPE ? 160 : 96;
        Rectangle crop = {last ? 0 : 176, WORLD_HEIGHT - cropBottom - BIOME_CROP_HEIGHT,
                          last ? WORLD_WIDTH : BIOME_CELL_WIDTH - 4, -BIOME_CROP_HEIGHT};
        BeginTextureMode(sheet);
        DrawTextureRec(app->terrainLayer.texture, crop,
                       (Vector2){cellX, cellY + BIOME_LABEL_HEIGHT}, WHITE);
        DrawText(TextFormat("%02d   %s", operation + 1, biomeName(operations[operation].biome)),
                 cellX + 6, cellY + 4, 20, palette.paper);
        EndTextureMode();
    }
    exportRenderTexture(sheet, "/tmp/brinefall-biomes.png");
    UnloadRenderTexture(sheet);
}

// Puts two formations within a few steps of contact for the frame benchmark.
static void stageBenchmarkBattle(App *app) {
    Game *game = &app->game;
    for (Team team = 0; team < TEAM_COUNT; team++) {
        for (int y = 2; y < MAP_HEIGHT - 2; y++) {
            for (int column = 0; column < 2; column++) {
                int x = (team == TEAM_PLAYER ? 12 : 19) + column;
                UnitKind kind = column ? UNIT_CRAWLER : UNIT_SKIMMER;
                if (game->terrain[y][x] != TERRAIN_OPEN || entityAt(game, x, y) >= 0) {
                    continue;
                }
                int slot = spawn(game, team, kind, x, y);
                if (slot >= 0 && team == TEAM_PLAYER) {
                    const Entity *target = &game->entities[ENEMY_CITADEL_SLOT];
                    order(game, slot, target->x, target->y);
                }
            }
        }
    }
}

void runSmokeStep(App *app, int frame, double *benchmarkStart) {
    switch (frame) {
    case 1:
        exportRenderTexture(app->frame, "/tmp/brinefall-menu.png");
        app->operation = OPERATION_COUNT - 1;
        break;
    case 2:
        exportRenderTexture(app->frame, "/tmp/brinefall-final.png");
        startOperation(app);
        break;
    case 3:
        build(&app->game, UNIT_FOUNDRY, 3, 8);
        selectUnits(app, true);
        break;
    case 30:
        exportRenderTexture(app->frame, "/tmp/brinefall-fog.png");
        panTo(&app->view, 0, 48);
        break;
    case 33:
        exportRenderTexture(app->frame, "/tmp/brinefall-crystals.png");
        panTo(&app->view, 512, 160);
        break;
    case 35:
        exportRenderTexture(app->frame, "/tmp/brinefall-east.png");
        zoomAt(&app->view, OVERVIEW_ZOOM, 512, 368);
        break;
    case BENCHMARK_START_FRAME:
        stageBenchmarkBattle(app);
        *benchmarkStart = GetTime();
        break;
    case BENCHMARK_START_FRAME + BENCHMARK_FRAMES:
        printf("%d-frame average: %.2f FPS\n", BENCHMARK_FRAMES,
               BENCHMARK_FRAMES / (GetTime() - *benchmarkStart));
        exportRenderTexture(app->frame, "/tmp/brinefall-game.png");
        printf("Frame rate: %d FPS\n", GetFPS());
        app->screen = SCREEN_PAUSE;
        break;
    case BENCHMARK_START_FRAME + BENCHMARK_FRAMES + 1:
        exportRenderTexture(app->frame, "/tmp/brinefall-pause.png");
        app->screen = SCREEN_END;
        app->game.result = RESULT_VICTORY;
        break;
    case BENCHMARK_START_FRAME + BENCHMARK_FRAMES + 2:
        exportRenderTexture(app->frame, "/tmp/brinefall-victory.png");
        app->game.result = RESULT_DEFEAT;
        break;
    case BENCHMARK_START_FRAME + BENCHMARK_FRAMES + 3:
        exportRenderTexture(app->frame, "/tmp/brinefall-defeat.png");
        captureBiomes(app);
        app->quit = true;
        break;
    default:
        break;
    }
}
