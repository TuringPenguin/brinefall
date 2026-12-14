#ifndef BRINE_APP_H
#define BRINE_APP_H
#include "effects.h"
#include "music.h"
#include "raylib.h"
#include "telemetry.h"
#include "view.h"

// Each frame runs the update function for the screen shown at the start of the
// frame, then draws the current screen. A screen opened during an update is
// therefore first updated on the next frame, so the key that opens an overlay
// cannot also close it.
typedef enum { SCREEN_MENU, SCREEN_BATTLE, SCREEN_PAUSE, SCREEN_END } Screen;

// Briefing map geometry. It does not depend on the chosen fleet.
typedef struct {
    unsigned char terrain[MAP_HEIGHT][MAP_WIDTH];
    int citadelX[TEAM_COUNT], citadelY[TEAM_COUNT];
} OperationPreview;

typedef struct {
    Game game;
    OperationPreview previews[OPERATION_COUNT];
    Screen screen;
    int operation;
    Fleet playerFleet;
    bool quit;

    View view;
    int mouseX, mouseY;         // Pointer in screen pixels.
    int panAnchorX, panAnchorY; // Pointer at the last middle-drag update, in screen pixels.
    int dragStartX, dragStartY; // Selection rectangle origin, in world pixels.
    bool panning, radarDragging, selecting;
    bool armySelected;    // The selection came from Select army, so replies use the chord.
    UnitKind placingKind; // Building waiting for a site, or UNIT_NONE.
    int markerTileX, markerTileY;
    float tickAccumulatorSeconds, noticeSeconds, markerSeconds;
    const char *notice;
    RenderTexture2D terrainLayer, menuBackdrop, frame;

    Effects effects;
    MusicState music;
    bool musicEnabled, effectsEnabled;

    Telemetry telemetry; // Always collected. Shown and printed only with --telemetry.
    bool telemetryEnabled, telemetryVisible; // F3 toggles visibility when enabled.
} App;

// The sidebar items in hotkey order. Item i is bought with key i + 1.
enum { SHOP_ITEM_COUNT = 5 };

extern const UnitKind shopItems[SHOP_ITEM_COUNT];

// main.c
void startOperation(App *app);

// camera.c
void updateCamera(App *app);
bool pointerOnRadar(const App *app);
bool pointerOnBattlefield(const App *app);

// input.c
void showNotice(App *app, const char *message);
void selectUnits(App *app, bool entireArmy);
void purchase(App *app, UnitKind kind);
// Scraps every selected sentry and foundry for credits.
void scrapSelection(App *app);
void pauseBattle(App *app);
void updateBattleInput(App *app);

// battlefield.c
void drawBattlefield(const App *app);

// menu.c
void prepareOperationPreviews(App *app);
void updateMenu(App *app);
void drawMenu(const App *app);
void updateOverlay(App *app);
void drawOverlay(const App *app);

// hud.c
void updateHud(App *app);
void drawHud(const App *app);

// sound.c
void playCue(App *app, Cue cue);
void toggleMusic(App *app);
void toggleEffects(App *app);
void streamAudio(App *app, AudioStream stream);
AudioStream openAudio(bool muted);
void closeAudio(AudioStream audio);

// smoke.c
void runSmokeStep(App *app, int frame, double *benchmarkStart);
#endif
