#include "widgets.h"
#include <stddef.h>

// The objective bar across the top, the sidebar on the right and the footer.
// updateHud handles clicks and drawHud draws, both from the layout below.

#define HINT_SEPARATOR "    /    "

enum {
    SIDEBAR_X = VIEW_WIDTH,
    SIDEBAR_WIDTH = SCREEN_WIDTH - VIEW_WIDTH,
    PANEL_X = 1038, // Left edge of sidebar controls.
    PANEL_WIDTH = 228,
    SHOP_ITEM_HEIGHT = 58,
    SHOP_ITEM_SPACING = 64,
    BUILD_SECTION_Y = 64,
    TRAIN_SECTION_Y = 232,
    SECTION_TO_FIRST_ITEM = 26,
    FOOTER_Y = 688,
    FOOTER_HEIGHT = SCREEN_HEIGHT - FOOTER_Y,
    WAVE_WARNING_SECONDS = 5
};

static const Rectangle portraitArea = {1176, 466, 90, 84};
static const Rectangle selectArmyButton = {PANEL_X, 560, PANEL_WIDTH, 38};
static const Rectangle musicButton = {PANEL_X, 644, 112, 38};
static const Rectangle pauseButton = {1156, 644, 110, 38};
static const Rectangle effectsButton = {986, 690, 142, 28};

static Color accentColor(const App *app) {
    return fleetColor[app->playerFleet];
}

static bool battleActive(const App *app) {
    return app->screen == SCREEN_BATTLE;
}

// Buildings fill the BUILD section in shop order. Units fill the TRAIN section.
static Rectangle shopItemArea(int item) {
    int row = 0;
    for (int earlier = 0; earlier < item; earlier++) {
        row += isStructure(shopItems[earlier]) == isStructure(shopItems[item]);
    }
    int sectionY = isStructure(shopItems[item]) ? BUILD_SECTION_Y : TRAIN_SECTION_Y;
    return (Rectangle){PANEL_X, sectionY + SECTION_TO_FIRST_ITEM + row * SHOP_ITEM_SPACING,
                       PANEL_WIDTH, SHOP_ITEM_HEIGHT};
}

typedef struct {
    bool producerIdle, funded;
} ShopItemState;

static ShopItemState shopItemState(const App *app, const Production *status, UnitKind kind) {
    return (ShopItemState){
        .producerIdle = isStructure(kind) || status->producer[kind] >= 0,
        .funded = app->game.credits >= unitStats[kind].cost,
    };
}

static bool shopItemAvailable(ShopItemState state) {
    return state.producerIdle && state.funded;
}

// How far the objective has come, from 0 to 1, and the status shown beside its meter.
typedef struct {
    float progress;
    const char *status;
} ObjectiveProgress;

static ObjectiveProgress objectiveProgress(const Game *game, const Operation *operation,
                                           int seconds) {
    int target = operation->targetAmount;
    const Entity *rival = &game->entities[ENEMY_CITADEL_SLOT];
    switch (operation->goal) {
    case GOAL_HARVEST:
        return (ObjectiveProgress){(float)game->harvestedCredits / target,
                                   TextFormat("%d/%d", game->harvestedCredits, target)};
    case GOAL_DEFEND:
        return (ObjectiveProgress){(float)seconds / target,
                                   TextFormat("%ds left", target - seconds)};
    case GOAL_ASSAULT:
        if (rival->hp > 0 && game->sight[rival->y][rival->x] != SIGHT_VISIBLE) {
            return (ObjectiveProgress){0, "Out of sight"};
        }
        return (ObjectiveProgress){(float)(rival->maxHp - rival->hp) / rival->maxHp,
                                   TextFormat("%d HP", rival->hp)};
    }
    return (ObjectiveProgress){0, ""};
}

static void drawObjective(const App *app, Color accent) {
    const Game *game = &app->game;
    const Operation *operation = &operations[app->operation];
    int seconds = game->elapsedTicks / TICKS_PER_SECOND;
    drawBox(0, 0, VIEW_WIDTH, MAP_TOP, palette.ink);
    drawBox(0, MAP_TOP - 2, VIEW_WIDTH, 2, palette.line);
    drawFleetBadge(app->playerFleet, 14, 11, accent);
    drawTitle(fleetNames[app->playerFleet], 54, 16, 2, accent);
    drawBox(170, 10, 2, 28, palette.line);
    drawTitle(TextFormat("%02d  %s", app->operation + 1, operation->name), 192, 16, 2,
              palette.paper);

    ObjectiveProgress objective = objectiveProgress(game, operation, seconds);
    drawLabel(goalText(app->operation), 438, 7, 20, palette.dim);
    drawMeter(438, 32, 280, 6, objective.progress, accent);
    drawLabel(objective.status, 742, 14, 20, palette.gold);
    drawBox(900, 10, 2, 28, palette.line);
    drawLabel(TextFormat("%02d:%02d", seconds / 60, seconds % 60), 930, 14, 20, palette.paper);
}

static void drawRadar(const App *app) {
    const Game *game = &app->game;
    const int scale = RADAR_SCALE;
    drawBox(RADAR_X - 2, RADAR_Y - 2, MAP_WIDTH * scale + 4, MAP_HEIGHT * scale + 4, palette.steel);
    drawBox(RADAR_X, RADAR_Y, MAP_WIDTH * scale, MAP_HEIGHT * scale, palette.deep);
    Biome biome = operations[app->operation].biome;
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            Sight sight = game->sight[y][x];
            if (sight == SIGHT_UNKNOWN) {
                continue;
            }
            Color color = mapColor(biome, game->terrain[y][x]);
            if (sight == SIGHT_EXPLORED) {
                color = ColorLerp(color, palette.deep, .60f);
            }
            drawBox(RADAR_X + x * scale, RADAR_Y + y * scale, scale, scale, color);
        }
    }
    // Hidden units stay off the radar, except the rival citadel in gold.
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        if (entity->hp <= 0) {
            continue;
        }
        bool hidden = game->sight[entity->y][entity->x] != SIGHT_VISIBLE;
        if (hidden && i != ENEMY_CITADEL_SLOT) {
            continue;
        }
        int markerX = RADAR_X + scale * entity->x, markerY = RADAR_Y + scale * entity->y;
        if (entity->kind == UNIT_CITADEL) {
            drawBox(markerX - 2, markerY - 2, 8, 8, palette.ink);
        }
        drawBox(markerX, markerY, 4, 4, hidden ? palette.gold : teamColor(game, entity->team));
    }
    DrawRectangleLines(RADAR_X + (int)app->view.x / WORLD_PER_RADAR_PIXEL,
                       RADAR_Y + (int)app->view.y / WORLD_PER_RADAR_PIXEL,
                       VIEW_WIDTH / (WORLD_PER_RADAR_PIXEL * app->view.zoom),
                       VIEW_HEIGHT / (WORLD_PER_RADAR_PIXEL * app->view.zoom), palette.paper);
}

// The portrait shows the selection, or the citadel when nothing is selected.
typedef struct {
    int count, firstIndex, hp, maxHp, armySize;
    int scrapRefund; // Credits for scrapping the selected structures. Zero swaps in Select army.
} SelectionSummary;

static SelectionSummary summarizeSelection(const Game *game) {
    SelectionSummary summary = {.firstIndex = PLAYER_CITADEL_SLOT};
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        if (entity->hp <= 0 || entity->team != TEAM_PLAYER) {
            continue;
        }
        if (isArmyUnit(entity->kind)) {
            summary.armySize++;
        }
        if (entity->selected) {
            summary.count++;
            summary.firstIndex = i;
            summary.hp += entity->hp;
            summary.maxHp += entity->maxHp;
            summary.scrapRefund += scrapRefund(game, i);
        }
    }
    if (!summary.count) {
        const Entity *home = &game->entities[PLAYER_CITADEL_SLOT];
        summary.hp = home->hp;
        summary.maxHp = home->maxHp;
    }
    return summary;
}

void updateHud(App *app) {
    Production status = productionStatus(&app->game);
    for (int item = 0; item < SHOP_ITEM_COUNT; item++) {
        Rectangle area = shopItemArea(item);
        bool available = shopItemAvailable(shopItemState(app, &status, shopItems[item]));
        if (buttonClicked(app, area, true)) {
            if (available) {
                purchase(app, shopItems[item]);
            } else {
                playCue(app, CUE_DENIED);
            }
        }
    }
    if (buttonClicked(app, selectArmyButton, true)) {
        if (summarizeSelection(&app->game).scrapRefund) {
            scrapSelection(app);
        } else {
            selectUnits(app, true);
        }
    }
    if (buttonClicked(app, musicButton, true)) {
        toggleMusic(app);
    }
    if (buttonClicked(app, pauseButton, true)) {
        pauseBattle(app);
    }
    if (buttonClicked(app, effectsButton, true)) {
        toggleEffects(app);
    }
}

static void drawSelectionPanel(const App *app, const SelectionSummary *summary, Color accent) {
    const Entity *shown = &app->game.entities[summary->firstIndex];
    int x = (int)portraitArea.x, y = (int)portraitArea.y;
    drawBevel(x, y, (int)portraitArea.width, (int)portraitArea.height, palette.deep);
    drawSprite(shown->kind, app->playerFleet, x + 44, y + 20, 2);
    const char *amount = summary->count > 1
                             ? TextFormat("x%d", summary->count)
                             : TextFormat("%d%%", 100 * summary->hp / summary->maxHp);
    drawLabel(amount, x + 18, y + 41, 20, palette.paper);
    drawMeter(x + 8, y + 68, 74, 6, (float)summary->hp / summary->maxHp, accent);
    drawButton(app, selectArmyButton, accent, false, battleActive(app));
    bool scrappable = summary->scrapRefund > 0;
    drawKeycap((int)selectArmyButton.x + 8, (int)selectArmyButton.y + 6, scrappable ? "X" : "A",
               accent);
    const char *label = scrappable ? TextFormat("Scrap  +%d CR", summary->scrapRefund)
                                   : TextFormat("Select army (%d)", summary->armySize);
    drawLabel(label, (int)selectArmyButton.x + 46, (int)selectArmyButton.y + 9, 20,
              scrappable ? palette.gold : palette.paper);
}

static void drawShopItem(const App *app, int item, const Production *status, Color accent) {
    UnitKind kind = shopItems[item];
    const UnitStats *stats = &unitStats[kind];
    Rectangle area = shopItemArea(item);
    int x = (int)area.x, y = (int)area.y;
    ShopItemState state = shopItemState(app, status, kind);
    bool available = shopItemAvailable(state);
    drawButton(app, area, accent, app->placingKind == kind, battleActive(app) && available);
    drawBox(x + 8, y + 7, 44, 44, palette.deep);
    drawSprite(kind, app->playerFleet, x + 30, y + 29, 2);
    drawTitle(stats->name, x + 62, y + 9, 2, available ? palette.paper : palette.dim);
    drawKeycap(x + 192, y + 7, TextFormat("%d", item + 1), available ? accent : palette.dim);
    int remainingTicks = status->remainingTicks[kind];
    if (remainingTicks) {
        int totalTicks = TICKS_PER_SECOND * stats->buildSeconds;
        int remainingSeconds = (remainingTicks + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND;
        drawLabel(TextFormat("Building  %ds", remainingSeconds), x + 62, y + 30, 20, accent);
        drawMeter(x + 6, y + 54, PANEL_WIDTH - 12, 4, 1 - remainingTicks / (float)totalTicks,
                  accent);
    } else {
        drawLabel(TextFormat("%d CR", stats->cost), x + 62, y + 30, 20,
                  state.funded ? palette.gold : palette.warning);
        drawLabel(TextFormat("%ds", stats->buildSeconds), x + 154, y + 30, 20, palette.dim);
    }
}

static void drawShop(const App *app, const Production *status, Color accent) {
    drawSectionRule("BUILD", PANEL_X, BUILD_SECTION_Y, PANEL_WIDTH);
    drawSectionRule("TRAIN", PANEL_X, TRAIN_SECTION_Y, PANEL_WIDTH);
    for (int item = 0; item < SHOP_ITEM_COUNT; item++) {
        drawShopItem(app, item, status, accent);
    }
}

static const char *shopItemTip(const App *app, const Production *status, UnitKind kind) {
    ShopItemState state = shopItemState(app, status, kind);
    if (!state.producerIdle) {
        if (kind == UNIT_DRILL) {
            return "Citadel busy";
        }
        return status->hasFoundry ? "Waiting for an idle foundry" : "Build a foundry first";
    }
    if (!state.funded) {
        return "Insufficient credits";
    }
    return unitStats[kind].description;
}

// The footer explains whatever the pointer is over, or NULL for nothing in particular.
static const char *hoverTip(const App *app, const Production *status,
                            const SelectionSummary *selection) {
    for (int item = 0; item < SHOP_ITEM_COUNT; item++) {
        if (pointerIn(app, shopItemArea(item))) {
            return shopItemTip(app, status, shopItems[item]);
        }
    }
    if (pointerIn(app, portraitArea)) {
        const char *name = selection->count > 1
                               ? "Group"
                               : unitStats[app->game.entities[selection->firstIndex].kind].name;
        return TextFormat("%s    %d / %d HP", name, selection->hp, selection->maxHp);
    }
    if (pointerOnRadar(app)) {
        return "Click or drag to pan" HINT_SEPARATOR "Right-click to order" HINT_SEPARATOR
               "Gold marks the enemy base";
    }
    if (pointerIn(app, musicButton)) {
        return app->musicEnabled ? "Mute music" : "Play music";
    }
    return NULL;
}

static void drawFooter(const App *app, const char *tip, Color accent) {
    drawBox(0, FOOTER_Y, SCREEN_WIDTH, FOOTER_HEIGHT, palette.deep);
    drawArrow(22, FOOTER_Y + 16, accent);
    bool noticeActive = app->noticeSeconds > 0;
    const char *message = noticeActive ? app->notice
                          : tip        ? tip
                          : app->placingKind != UNIT_NONE
                              ? "Click a highlighted tile to build" HINT_SEPARATOR
                                "Right-click cancels"
                              : "Arrows pan" HINT_SEPARATOR "Tab zooms" HINT_SEPARATOR
                                "Space returns to base" HINT_SEPARATOR "Right-click orders";
    drawLabel(message, 40, FOOTER_Y + 6, 20, noticeActive ? palette.gold : palette.paper);
    drawButton(app, effectsButton, accent, false, battleActive(app));
    drawLabel(app->effectsEnabled ? "S  SFX on" : "S  SFX off", (int)effectsButton.x + 14,
              FOOTER_Y + 6, 20, app->effectsEnabled ? accent : palette.dim);
    drawLabel(TextFormat("%d FPS", GetFPS()), 1156, FOOTER_Y + 6, 20, palette.dim);
}

static void drawMusicNote(int x, int y, Color color) {
    drawBox(x + 5, y, 3, 15, color);
    drawBox(x, y + 11, 8, 5, color);
    drawBox(x + 8, y, 5, 4, color);
}

static void drawControls(const App *app, Color accent) {
    int secondsUntilWave = secondsUntilNextWave(&app->game);
    Color warning = secondsUntilWave <= WAVE_WARNING_SECONDS ? palette.warning : palette.gold;
    drawTitle(TextFormat("WAVE %d", app->game.wave + 1), 1044, 615, 2, warning);
    drawLabel(TextFormat("in %ds", secondsUntilWave), 1184, 612, 20, warning);

    int musicX = (int)musicButton.x, musicY = (int)musicButton.y;
    drawButton(app, musicButton, accent, false, battleActive(app));
    drawKeycap(musicX + 6, musicY + 6, "M", accent);
    drawMusicNote(musicX + 39, musicY + 10, app->musicEnabled ? accent : palette.dim);
    drawLabel(app->musicEnabled ? "On" : "Off", musicX + 62, musicY + 9, 20, palette.paper);

    int pauseX = (int)pauseButton.x, pauseY = (int)pauseButton.y;
    drawButton(app, pauseButton, accent, false, battleActive(app));
    drawKeycap(pauseX + 6, pauseY + 6, "P", accent);
    drawLabel("Pause", pauseX + 40, pauseY + 9, 20, palette.paper);
}

static void drawCredits(const App *app) {
    drawBox(SIDEBAR_X + 2, 0, SIDEBAR_WIDTH - 2, MAP_TOP, palette.deep);
    for (int bar = 0; bar < 3; bar++) {
        drawBox(1044 + bar * 3, 28 - 7 * bar, 19, 5, palette.gold); // A stack of ingots.
    }
    drawTitle(TextFormat("%d CR", app->game.credits), 1088, 13, 3, palette.gold);
}

void drawHud(const App *app) {
    Color accent = accentColor(app);
    Production status = productionStatus(&app->game);
    SelectionSummary selection = summarizeSelection(&app->game);
    drawObjective(app, accent);
    drawBox(SIDEBAR_X, 0, SIDEBAR_WIDTH, SCREEN_HEIGHT, palette.ink);
    drawBox(SIDEBAR_X, 0, 2, SCREEN_HEIGHT, palette.steel);
    drawCredits(app);
    drawShop(app, &status, accent);
    drawRadar(app);
    drawSelectionPanel(app, &selection, accent);
    drawControls(app, accent);
    drawFooter(app, hoverTip(app, &status, &selection), accent);
}
