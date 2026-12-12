#include "raylib.h"
#include "raymath.h"
#include "widgets.h"
#include <stdlib.h>

// The fleet and operation menu, and the pause, victory and defeat overlays.

enum {
    VISIBLE_OPERATIONS = 3, // Operations listed at once. The list scrolls with the selection.
    MENU_X = 710,
    MENU_WIDTH = 500,
    OPERATION_LIST_Y = 258,
    OPERATION_ROW_SPACING = 86,
    PREVIEW_PIXELS_PER_TILE = 2
};

static const Color titleShadowColor = {189, 100, 69, 255};

static const Rectangle previousOperationButton = {1104, 212, 48, 36};
static const Rectangle nextOperationButton = {1162, 212, 48, 36};
static const Rectangle deployButton = {MENU_X, 534, MENU_WIDTH, 62};
static const Rectangle menuMusicButton = {MENU_X, 610, 178, 42};
static const Rectangle menuEffectsButton = {896, 610, 170, 42};
static const Rectangle quitButton = {1074, 610, 136, 42};

static const Rectangle primaryOverlayButton = {444, 308, 392, 60};
static const Rectangle restartButton = {444, 382, 392, 54};
static const Rectangle fleetMenuButtonBelowRestart = {444, 450, 392, 54};

static Rectangle fleetButton(Fleet fleet) {
    return (Rectangle){MENU_X + fleet * 256, 100, 244, 92};
}

static int firstVisibleOperation(int selected) {
    return (int)Clamp(selected - 1, 0, OPERATION_COUNT - VISIBLE_OPERATIONS);
}

static Rectangle operationRow(int operation, int selected) {
    int row = operation - firstVisibleOperation(selected);
    return (Rectangle){MENU_X, OPERATION_LIST_Y + row * OPERATION_ROW_SPACING, MENU_WIDTH, 78};
}

void prepareOperationPreviews(App *app) {
    for (int operation = 0; operation < OPERATION_COUNT; operation++) {
        OperationPreview *preview = &app->previews[operation];
        Game map;
        initGame(&map, operation, app->playerFleet);
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                preview->terrain[y][x] = map.terrain[y][x];
            }
        }
        for (Team team = 0; team < TEAM_COUNT; team++) {
            const Entity *citadel =
                &map.entities[team == TEAM_PLAYER ? PLAYER_CITADEL_SLOT : ENEMY_CITADEL_SLOT];
            preview->citadelX[team] = citadel->x;
            preview->citadelY[team] = citadel->y;
        }
    }
}

static int selectedOperationAfterInput(const App *app) {
    int operation = app->operation;
    if (IsKeyPressed(KEY_DOWN) || GetMouseWheelMove() < 0) {
        operation++;
    }
    if (IsKeyPressed(KEY_UP) || GetMouseWheelMove() > 0) {
        operation--;
    }
    if (buttonClicked(app, previousOperationButton, app->operation > 0) || IsKeyPressed(KEY_LEFT)) {
        operation--;
    }
    if (buttonClicked(app, nextOperationButton, app->operation < OPERATION_COUNT - 1) ||
        IsKeyPressed(KEY_RIGHT)) {
        operation++;
    }
    operation = (int)Clamp(operation, 0, OPERATION_COUNT - 1);
    int first = firstVisibleOperation(app->operation);
    for (int listed = first; listed < first + VISIBLE_OPERATIONS; listed++) {
        if (buttonClicked(app, operationRow(listed, app->operation), true)) {
            operation = listed;
        }
    }
    return operation;
}

void updateMenu(App *app) {
    for (Fleet fleet = 0; fleet < FLEET_COUNT; fleet++) {
        if (buttonClicked(app, fleetButton(fleet), true)) {
            app->playerFleet = fleet;
        }
    }
    int operation = selectedOperationAfterInput(app);
    if (operation != app->operation) {
        app->operation = operation;
        playCue(app, CUE_SELECT);
    }
    if (buttonClicked(app, deployButton, true) || IsKeyPressed(KEY_ENTER)) {
        startOperation(app);
        return;
    }
    if (buttonClicked(app, menuMusicButton, true)) {
        toggleMusic(app);
    }
    if (buttonClicked(app, menuEffectsButton, true)) {
        toggleEffects(app);
    }
    if (buttonClicked(app, quitButton, true) || IsKeyPressed(KEY_ESCAPE)) {
        app->quit = true;
    }
}

// A thumbnail of the operation's terrain with both citadels marked.
static void drawPreview(const App *app, int operation, int x, int y) {
    const OperationPreview *preview = &app->previews[operation];
    const int scale = PREVIEW_PIXELS_PER_TILE;
    Biome biome = operations[operation].biome;
    drawBox(x - 2, y - 2, MAP_WIDTH * scale + 4, MAP_HEIGHT * scale + 4, palette.deep);
    drawBox(x, y, MAP_WIDTH * scale, MAP_HEIGHT * scale, mapColor(biome, TERRAIN_OPEN));
    for (int row = 0; row < MAP_HEIGHT; row++) {
        for (int column = 0; column < MAP_WIDTH; column++) {
            Terrain terrain = preview->terrain[row][column];
            if (terrain != TERRAIN_OPEN) {
                drawBox(x + scale * column, y + scale * row, scale, scale,
                        mapColor(biome, terrain));
            }
        }
    }
    for (Team team = 0; team < TEAM_COUNT; team++) {
        Fleet fleet = team == TEAM_PLAYER ? app->playerFleet : opposingFleet(app->playerFleet);
        int markerX = x + scale * preview->citadelX[team] - 2;
        int markerY = y + scale * preview->citadelY[team] - 2;
        drawBox(markerX - 2, markerY - 2, 10, 10, palette.deep);
        drawBox(markerX, markerY, 6, 6, fleetColor[fleet]);
    }
}

static void drawFleetChoices(const App *app) {
    drawSectionRule("FLEET", MENU_X, 68, MENU_WIDTH);
    for (Fleet fleet = 0; fleet < FLEET_COUNT; fleet++) {
        Rectangle area = fleetButton(fleet);
        int x = (int)area.x;
        Color color = fleetColor[fleet];
        bool chosen = fleet == app->playerFleet;
        drawButton(app, area, color, chosen, true);
        drawFleetBadge(fleet, x + 20, 132, color);
        drawTitle(fleetNames[fleet], x + 64, 122, 2, color);
        drawLabel(fleet == FLEET_CINDER ? "+20% hull" : "Faster fire", x + 64, 150, 20,
                  palette.paper);
        if (chosen) {
            drawBox(x + 224, 112, 8, 8, color);
        }
    }
}

// A left-pointing chevron, the mirror of drawArrow.
static void drawBackArrow(int x, int y, Color color) {
    for (int row = -3; row <= 3; row++) {
        drawBox(x + 2 * abs(row), y + 2 * row, 5, 2, color);
    }
}

static void drawOperationList(const App *app, Color accent) {
    drawButton(app, previousOperationButton, accent, false, app->operation > 0);
    drawButton(app, nextOperationButton, accent, false, app->operation < OPERATION_COUNT - 1);
    drawBackArrow(1124, 229, app->operation > 0 ? palette.paper : palette.line);
    drawArrow(1190, 229, app->operation < OPERATION_COUNT - 1 ? palette.paper : palette.line);
    drawTitle(TextFormat("OPERATION  %02d OF %02d", app->operation + 1, OPERATION_COUNT), MENU_X,
              224, 2, palette.dim);
    int first = firstVisibleOperation(app->operation);
    for (int operation = first; operation < first + VISIBLE_OPERATIONS; operation++) {
        Rectangle area = operationRow(operation, app->operation);
        int y = (int)area.y;
        bool selected = operation == app->operation;
        drawButton(app, area, accent, selected, true);
        drawPreview(app, operation, 728, y + 19);
        drawTitle(TextFormat("%02d  %s", operation + 1, operations[operation].name), 814, y + 15, 2,
                  selected ? accent : palette.paper);
        const char *biome = biomeName(operations[operation].biome);
        drawLabel(biome, 1162 - MeasureText(biome, 20), y + 12, 20, palette.dim);
        drawLabel(goalText(operation), 814, y + 42, 20, palette.dim);
        if (selected) {
            drawArrow(1186, y + 38, accent);
        }
    }
}

void drawMenu(const App *app) {
    drawLayer(app->menuBackdrop, 0, 0);
    drawTitle("BRINEFALL", 47, 46, 11, palette.deep);
    drawTitle("BRINEFALL", 43, 40, 11, titleShadowColor);
    drawTitle("BRINEFALL", 43, 34, 11, palette.paper);
    Color accent = fleetColor[app->playerFleet];
    drawConsolePanel(676, 32, 568, 648, accent);
    drawFleetChoices(app);
    drawOperationList(app, accent);
    drawActionButton(app, deployButton, "DEPLOY", true);
    drawKeycap((int)deployButton.x + 20, (int)deployButton.y + 17, "Enter", palette.paper);
    drawActionButton(app, menuMusicButton, app->musicEnabled ? "M MUSIC ON" : "M MUSIC OFF", false);
    drawActionButton(app, menuEffectsButton, app->effectsEnabled ? "S SFX ON" : "S SFX OFF", false);
    drawActionButton(app, quitButton, "QUIT", false);
}

static bool nextOperationAvailable(const App *app) {
    return app->game.result == RESULT_VICTORY && app->operation < OPERATION_COUNT - 1;
}

// Pausing and winning offer a restart. Defeat and the final victory offer a replay instead.
static bool restartOffered(const App *app) {
    return app->screen == SCREEN_PAUSE || nextOperationAvailable(app);
}

static Rectangle fleetMenuButton(const App *app) {
    return restartOffered(app) ? fleetMenuButtonBelowRestart : restartButton;
}

void updateOverlay(App *app) {
    bool paused = app->screen == SCREEN_PAUSE;
    bool resumeKey = paused && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P));
    if (buttonClicked(app, primaryOverlayButton, true) || IsKeyPressed(KEY_ENTER) || resumeKey) {
        if (paused) {
            app->screen = SCREEN_BATTLE;
            return;
        }
        if (nextOperationAvailable(app)) {
            app->operation++;
        }
        startOperation(app);
        return;
    }
    if (restartOffered(app) && buttonClicked(app, restartButton, true)) {
        startOperation(app);
        return;
    }
    if (buttonClicked(app, fleetMenuButton(app), true)) {
        app->screen = SCREEN_MENU;
    }
}

void drawOverlay(const App *app) {
    bool paused = app->screen == SCREEN_PAUSE, won = app->game.result == RESULT_VICTORY;
    Color accent = paused || won ? fleetColor[app->playerFleet] : palette.warning;
    drawBox(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(palette.deep, .76f));
    drawConsolePanel(402, 160, 476, 400, accent);
    drawFleetBadge(app->playerFleet, 444, 205, accent);
    drawTitle(paused ? "PAUSED" : won ? "VICTORY" : "CITADEL LOST", 490, 208, 3, accent);
    int seconds = app->game.elapsedTicks / TICKS_PER_SECOND;
    drawLabel(TextFormat("%s   /   %02d:%02d", operations[app->operation].name, seconds / 60,
                         seconds % 60),
              444, 256, 20, palette.paper);
    const char *primary = paused                        ? "RESUME"
                          : nextOperationAvailable(app) ? "NEXT OPERATION"
                                                        : "REPLAY";
    drawActionButton(app, primaryOverlayButton, primary, true);
    if (restartOffered(app)) {
        drawActionButton(app, restartButton, "RESTART", false);
    }
    drawActionButton(app, fleetMenuButton(app), "FLEET MENU", false);
}
