#include "app.h"
#include "selection.h"

// Battle input: selection, orders, purchases and building placement.

#define HINT_SEPARATOR "    /    "

enum { NOTICE_SECONDS = 2 };

static const float ORDER_MARKER_SECONDS = .6f;

const UnitKind shopItems[SHOP_ITEM_COUNT] = {UNIT_FOUNDRY, UNIT_SENTRY, UNIT_DRILL, UNIT_SKIMMER,
                                             UNIT_CRAWLER};

void showNotice(App *app, const char *message) {
    app->notice = message;
    app->noticeSeconds = NOTICE_SECONDS;
}

void selectUnits(App *app, bool entireArmy) {
    app->armySelected = entireArmy;
    bool pickedAny;
    if (entireArmy) {
        pickedAny = selectArmy(&app->game);
    } else {
        pickedAny = selectRegion(&app->game, app->dragStartX, app->dragStartY,
                                 worldX(app->view, app->mouseX), worldY(app->view, app->mouseY),
                                 IsKeyDown(KEY_LEFT_SHIFT));
    }
    if (pickedAny && app->effectsEnabled) {
        acknowledge(&app->effects, &app->game, false, entireArmy);
    }
}

// Buildings wait for a site. Units start training at once.
void purchase(App *app, UnitKind kind) {
    app->placingKind = UNIT_NONE;
    app->selecting = false;
    if (app->game.credits < unitStats[kind].cost) {
        showNotice(app, "Insufficient credits");
        playCue(app, CUE_DENIED);
        return;
    }
    if (isStructure(kind)) {
        app->placingKind = kind;
    } else if (train(&app->game, kind)) {
        showNotice(app, "Production started");
    } else {
        showNotice(app, kind == UNIT_DRILL ? "Citadel busy" : "Requires an idle foundry");
        playCue(app, CUE_DENIED);
        return;
    }
    playCue(app, CUE_ACCEPT);
}

void scrapSelection(App *app) {
    bool scrapped = false;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        if (app->game.entities[i].selected) {
            scrapped |= scrap(&app->game, i);
        }
    }
    if (!scrapped) {
        showNotice(app, "Select a sentry or foundry to scrap");
        playCue(app, CUE_DENIED);
        return;
    }
    showNotice(app, "Structure scrapped");
    playCue(app, CUE_ACCEPT);
}

void pauseBattle(App *app) {
    app->screen = SCREEN_PAUSE;
    app->selecting = false;
}

static void orderSelectedUnits(App *app, int tileX, int tileY) {
    bool knownObstacle = app->game.sight[tileY][tileX] != SIGHT_UNKNOWN &&
                         app->game.terrain[tileY][tileX] == TERRAIN_OBSTACLE;
    if (knownObstacle) {
        showNotice(app, "Terrain blocks movement");
        playCue(app, CUE_DENIED);
        return;
    }
    int orderCount = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &app->game.entities[i];
        if (entity->selected && entity->hp > 0 && !isStructure(entity->kind)) {
            order(&app->game, i, tileX, tileY);
            orderCount++;
        }
    }
    if (!orderCount) {
        showNotice(app, "Select units first" HINT_SEPARATOR "A selects all combat units");
        playCue(app, CUE_DENIED);
        return;
    }
    if (app->effectsEnabled) {
        acknowledge(&app->effects, &app->game, true, app->armySelected);
    }
    app->markerTileX = tileX;
    app->markerTileY = tileY;
    app->markerSeconds = ORDER_MARKER_SECONDS;
}

// The tile under the pointer, on either the battlefield or the radar.
static bool tileUnderPointer(const App *app, int *tileX, int *tileY) {
    if (pointerOnRadar(app)) {
        *tileX = (app->mouseX - RADAR_X) / RADAR_SCALE;
        *tileY = (app->mouseY - RADAR_Y) / RADAR_SCALE;
        return true;
    }
    *tileX = worldX(app->view, app->mouseX) / TILE_SIZE;
    *tileY = worldY(app->view, app->mouseY) / TILE_SIZE;
    return pointerOnBattlefield(app);
}

static void handleKeys(App *app) {
    if (IsKeyPressed(KEY_A)) {
        selectUnits(app, true);
    }
    if (IsKeyPressed(KEY_X) || IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE)) {
        scrapSelection(app);
    }
    for (int item = 0; item < SHOP_ITEM_COUNT; item++) {
        if (IsKeyPressed(KEY_ONE + item)) {
            purchase(app, shopItems[item]);
        }
    }
}

static void placeBuilding(App *app, int tileX, int tileY) {
    if (build(&app->game, app->placingKind, tileX, tileY)) {
        app->placingKind = UNIT_NONE;
        showNotice(app, "Construction started");
        playCue(app, CUE_ACCEPT);
    } else {
        showNotice(app, "Choose open ground near a completed building");
        playCue(app, CUE_DENIED);
    }
}

static void handleLeftButton(App *app, int tileX, int tileY) {
    if (pointerOnBattlefield(app) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (app->placingKind != UNIT_NONE) {
            placeBuilding(app, tileX, tileY);
        } else {
            app->dragStartX = worldX(app->view, app->mouseX);
            app->dragStartY = worldY(app->view, app->mouseY);
            app->selecting = true;
        }
    }
    if (app->selecting && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        selectUnits(app, false);
        app->selecting = false;
    }
}

static void handleRightButton(App *app, int tileX, int tileY, bool onMap) {
    if (!IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        return;
    }
    if (app->placingKind != UNIT_NONE) {
        app->placingKind = UNIT_NONE;
    } else if (onMap) {
        orderSelectedUnits(app, tileX, tileY);
    }
}

void updateBattleInput(App *app) {
    // Escape and P cancel placement first, then pause.
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
        if (app->placingKind != UNIT_NONE) {
            app->placingKind = UNIT_NONE;
        } else {
            pauseBattle(app);
        }
        return;
    }
    updateCamera(app);
    handleKeys(app);
    int tileX, tileY;
    bool onMap = tileUnderPointer(app, &tileX, &tileY);
    handleLeftButton(app, tileX, tileY);
    handleRightButton(app, tileX, tileY, onMap);
}
