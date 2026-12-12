#include "app.h"
#include "art.h"
#include <math.h>
#include <stdlib.h>

// Draws the battlefield in world pixels offset by MAP_TOP, under a 2D camera.

static const Color fogColor = {12, 23, 36, 255}, fogGridColor = {17, 32, 46, 255};

// Unit vectors for each Direction.
static const int forwardX[] = {
    [DIRECTION_UP] = 0, [DIRECTION_RIGHT] = 1, [DIRECTION_DOWN] = 0, [DIRECTION_LEFT] = -1};
static const int forwardY[] = {
    [DIRECTION_UP] = -1, [DIRECTION_RIGHT] = 0, [DIRECTION_DOWN] = 1, [DIRECTION_LEFT] = 0};

enum { CITADEL_BEACON_PERIOD_TICKS = 45, CITADEL_BEACON_ON_TICKS = 12 };

static int tileCenterX(int tileX) {
    return tileX * TILE_SIZE + TILE_SIZE / 2;
}

static int tileCenterY(int tileY) {
    return MAP_TOP + tileY * TILE_SIZE + TILE_SIZE / 2;
}

static int pointerWorldX(const App *app) {
    return worldX(app->view, app->mouseX);
}

static int pointerWorldY(const App *app) {
    return worldY(app->view, app->mouseY);
}

// Foundations under buildings, with a row of gold hazard marks.
static void drawFoundation(int x, int y) {
    drawBox(x - 14, y - 10, 29, 26, ironRamp.wall);
    drawBox(x - 12, y - 12, 25, 29, ironRamp.top);
    for (int mark = 0; mark < 4; mark++) {
        drawBox(x - 10 + mark * 6, y + 15, 3, 2, palette.gold);
    }
}

// Dust kicked up behind a moving unit, alternating between its two sides.
static void drawTrail(const Entity *entity, int x, int y, int elapsedTicks) {
    int backX = -forwardX[entity->facing], backY = -forwardY[entity->facing];
    Color dust = entity->kind == UNIT_SKIMMER ? palette.gold : palette.paper;
    for (int puff = 0; puff < 6; puff++) {
        int distance = 12 + (elapsedTicks + puff * 5) % 13, side = puff % 2 ? 9 : -9;
        int puffX = x + distance * backX - side * backY;
        int puffY = y + distance * backY + side * backX;
        drawBox(puffX - 2, puffY - 1, 4, 3, Fade(dust, (26 - distance) / 20.f));
    }
}

static void drawCargo(const Entity *entity, int x, int y) {
    int cargoX = x - 5 * forwardX[entity->facing], cargoY = y - 5 * forwardY[entity->facing];
    drawBox(cargoX - 3, cargoY - 3, 6, 6, VIOLET);
    drawBox(cargoX - 2, cargoY - 2, 3, 2, palette.paper);
}

static void drawSelectionBrackets(int x, int y) {
    for (int sideX = -1; sideX <= 1; sideX += 2) {
        for (int sideY = -1; sideY <= 1; sideY += 2) {
            int left = x + (sideX < 0 ? -16 : 14), top = y + (sideY < 0 ? -16 : 14);
            drawBox(left, top - (sideY > 0 ? 5 : 0), 2, 7, palette.paper);
            drawBox(left - (sideX > 0 ? 5 : 0), top, 7, 2, palette.paper);
        }
    }
}

static void drawUnit(const App *app, const Entity *entity, int x, int y, float stepRemaining) {
    const Game *game = &app->game;
    UnitKind kind = entity->kind;
    bool moving =
        stepRemaining > 0 && (entity->previousX != entity->x || entity->previousY != entity->y);
    // Citadels and foundries are drawn upright. Sentries turn their guns.
    bool fixed = kind == UNIT_CITADEL || kind == UNIT_FOUNDRY;
    if (isStructure(kind)) {
        drawFoundation(x, y);
    }
    drawBox(x - 10, y + 6, 26, 9, Fade(palette.ink, .29f)); // Shadow.
    drawBox(x - 7, y + 15, 19, 2, Fade(palette.ink, .23f));
    if (moving) {
        drawTrail(entity, x, y, game->elapsedTicks);
    }
    drawHull(kind, game->teamFleet[entity->team], x, y, fixed ? DIRECTION_UP : entity->facing);
    if (entity->cargo) {
        drawCargo(entity, x, y);
    }
    if (kind == UNIT_CITADEL &&
        game->elapsedTicks % CITADEL_BEACON_PERIOD_TICKS < CITADEL_BEACON_ON_TICKS) {
        drawBox(x - 12, y - 14, 2, 2, palette.paper);
    }
    if (entity->selected) {
        drawSelectionBrackets(x, y);
    }
}

static bool showHealthBar(const App *app, const Entity *entity, SpritePosition center) {
    bool hovered =
        pointerOnBattlefield(app) && containsPoint(center, pointerWorldX(app), pointerWorldY(app));
    return entity->selected || entity->hp < entity->maxHp || entity->constructionTicks ||
           entity->trainingTicks || hovered;
}

static void drawStatusBars(const App *app, const Entity *entity, int x, int y) {
    drawBox(x - 15, y - 18, 30, 5, palette.ink);
    drawBox(x - 14, y - 17, 28 * entity->hp / entity->maxHp, 3,
            teamColor(&app->game, entity->team));
    int remainingTicks =
        entity->constructionTicks ? entity->constructionTicks : entity->trainingTicks;
    if (remainingTicks) {
        UnitKind product = entity->constructionTicks ? entity->kind : entity->trainingKind;
        int totalTicks = unitStats[product].buildSeconds * TICKS_PER_SECOND;
        drawBox(x - 15, y + 10, 30, 5, palette.ink);
        drawBox(x - 14, y + 11, 28 * (totalTicks - remainingTicks) / totalTicks, 3, palette.gold);
    }
}

static void drawEntities(const App *app) {
    const Game *game = &app->game;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        bool hiddenEnemy =
            entity->team == TEAM_ENEMY && game->sight[entity->y][entity->x] != SIGHT_VISIBLE;
        if (entity->hp <= 0 || hiddenEnemy) {
            continue;
        }
        SpritePosition center = spritePosition(entity);
        int x = center.x, y = center.y + MAP_TOP;
        drawUnit(app, entity, x, y, center.stepRemaining);
        if (showHealthBar(app, entity, center)) {
            drawStatusBars(app, entity, x, y);
        }
        if (entity->flashTicks) {
            DrawLineEx((Vector2){x, y},
                       (Vector2){tileCenterX(entity->beamX), tileCenterY(entity->beamY)}, 3,
                       palette.gold);
        }
    }
}

// Darkens the side of a cell that borders less visible cells, in four soft steps.
static void drawFogEdges(const Game *game, int x, int y, int left, int top) {
    Sight sight = game->sight[y][x];
    const int half = TILE_SIZE / 2;
    for (int step = 0; step < 4; step++) {
        Color shade = Fade(fogColor, .32f - .08f * step);
        int depth = half - 4 * step;
        if (x > 0 && game->sight[y][x - 1] < sight) {
            drawBox(left, top, depth, TILE_SIZE, shade);
        }
        if (x < MAP_WIDTH - 1 && game->sight[y][x + 1] < sight) {
            drawBox(left + TILE_SIZE - depth, top, depth, TILE_SIZE, shade);
        }
        if (y > 0 && game->sight[y - 1][x] < sight) {
            drawBox(left, top, TILE_SIZE, depth, shade);
        }
        if (y < MAP_HEIGHT - 1 && game->sight[y + 1][x] < sight) {
            drawBox(left, top + TILE_SIZE - depth, TILE_SIZE, depth, shade);
        }
    }
}

// The rival citadel stays marked with a gold diamond while out of sight.
static void drawHiddenCitadelMarker(const Game *game) {
    const Entity *base = &game->entities[ENEMY_CITADEL_SLOT];
    if (base->hp <= 0 || game->sight[base->y][base->x] == SIGHT_VISIBLE) {
        return;
    }
    int x = tileCenterX(base->x), y = tileCenterY(base->y);
    for (int row = -8; row <= 8; row += 2) {
        int halfWidth = 8 - abs(row);
        drawBox(x - halfWidth - 1, y + row, 2, 2, palette.gold);
        drawBox(x + halfWidth - 1, y + row, 2, 2, palette.gold);
    }
    drawBox(x - 1, y - 1, 2, 2, palette.gold);
}

// Unknown cells are covered with a dark grid. Explored cells are dimmed.
static void drawFog(const Game *game) {
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            int left = x * TILE_SIZE, top = MAP_TOP + y * TILE_SIZE;
            Sight sight = game->sight[y][x];
            if (sight == SIGHT_UNKNOWN) {
                drawBox(left, top, TILE_SIZE, TILE_SIZE, fogColor);
                drawBox(left, top, TILE_SIZE, 1, fogGridColor);
                drawBox(left, top, 1, TILE_SIZE, fogGridColor);
                drawBox(left, top, 2, 2, palette.line);
                continue;
            }
            if (sight == SIGHT_EXPLORED) {
                drawBox(left, top, TILE_SIZE, TILE_SIZE, Fade(fogColor, .68f));
            }
            drawFogEdges(game, x, y, left, top);
        }
    }
    drawHiddenCitadelMarker(game);
}

// Highlights valid sites and previews the building under the pointer.
static void drawPlacement(const App *app) {
    BuildArea area;
    findBuildArea(&app->game, app->placingKind, &area);
    Color highlight = Fade(fleetColor[app->playerFleet], .36f);
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (area.allowed[y][x]) {
                drawBox(x * TILE_SIZE + 1, MAP_TOP + y * TILE_SIZE + 1, TILE_SIZE - 2,
                        TILE_SIZE - 2, highlight);
            }
        }
    }
    if (!pointerOnBattlefield(app)) {
        return;
    }
    int tileX = pointerWorldX(app) / TILE_SIZE, tileY = pointerWorldY(app) / TILE_SIZE;
    drawSprite(app->placingKind, app->playerFleet, tileCenterX(tileX), tileCenterY(tileY), 2);
    if (!area.allowed[tileY][tileX]) {
        drawBox(tileX * TILE_SIZE, MAP_TOP + tileY * TILE_SIZE, TILE_SIZE, TILE_SIZE,
                Fade(RED, .6f));
    }
}

static void drawSelectionRectangle(const App *app) {
    int pointerX = pointerWorldX(app), pointerY = pointerWorldY(app);
    DrawRectangleLines(fminf(app->dragStartX, pointerX), MAP_TOP + fminf(app->dragStartY, pointerY),
                       abs(pointerX - app->dragStartX), abs(pointerY - app->dragStartY),
                       palette.paper);
}

void drawBattlefield(const App *app) {
    BeginScissorMode(0, MAP_TOP, VIEW_WIDTH, VIEW_HEIGHT);
    BeginMode2D((Camera2D){.offset = {0, MAP_TOP},
                           .target = {(int)app->view.x, MAP_TOP + (int)app->view.y},
                           .zoom = app->view.zoom});
    drawLayer(app->terrainLayer, 0, MAP_TOP);
    drawCrystalGlow(&app->game, MAP_TOP);
    drawFog(&app->game);
    if (app->placingKind != UNIT_NONE) {
        drawPlacement(app);
    }
    drawEntities(app);
    if (app->markerSeconds > 0) {
        DrawCircleLines(tileCenterX(app->markerTileX), tileCenterY(app->markerTileY),
                        7 + app->markerSeconds * 16, palette.paper);
    }
    if (app->selecting) {
        drawSelectionRectangle(app);
    }
    EndMode2D();
    EndScissorMode();
}
