#include "app.h"
#include "art.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// The window, the frame loop and the fixed-rate simulation clock.

enum { TARGET_FPS = 120, MIN_WINDOW_WIDTH = 800, MIN_WINDOW_HEIGHT = 450 };

// Longer frames are cut short so a stall does not trigger a burst of ticks.
static const float LONGEST_FRAME_SECONDS = .25f;

void startOperation(App *app) {
    initGame(&app->game, app->operation, app->playerFleet);
    app->view = homeView(&app->game);
    app->armySelected = false;
    app->selecting = false;
    app->placingKind = UNIT_NONE;
    app->tickAccumulatorSeconds = app->noticeSeconds = app->markerSeconds = 0;
    BeginTextureMode(app->terrainLayer);
    drawTerrain(&app->game);
    EndTextureMode();
    app->screen = SCREEN_BATTLE;
    app->effects = (Effects){0};
    playCue(app, CUE_ACCEPT);
}

static void advanceSimulation(App *app) {
    float elapsedSeconds = GetFrameTime();
    float frameSeconds = fminf(LONGEST_FRAME_SECONDS, elapsedSeconds);
    telemetryDropped(&app->telemetry, elapsedSeconds - frameSeconds);
    app->tickAccumulatorSeconds += frameSeconds;
    app->noticeSeconds -= frameSeconds;
    app->markerSeconds -= frameSeconds;
    const float tickSeconds = 1.f / TICKS_PER_SECOND;
    while (app->screen == SCREEN_BATTLE && app->tickAccumulatorSeconds >= tickSeconds) {
        double tickStart = GetTime();
        tick(&app->game);
        telemetryTick(&app->telemetry, GetTime() - tickStart);
        app->tickAccumulatorSeconds -= tickSeconds;
        if (app->effectsEnabled) {
            triggerUnitSounds(&app->effects, &app->game);
        }
        if (app->game.result != RESULT_PLAYING) {
            app->screen = SCREEN_END;
        }
    }
}

// Runs the update for the screen shown at the start of the frame. See Screen in app.h.
static void updateFrame(App *app, AudioStream audio) {
    Screen shown = app->screen;
    if (IsKeyPressed(KEY_M)) {
        toggleMusic(app);
    }
    if (IsKeyPressed(KEY_S)) {
        toggleEffects(app);
    }
    if (app->telemetryEnabled && IsKeyPressed(KEY_F3)) {
        app->telemetryVisible = !app->telemetryVisible;
    }
    if (IsAudioStreamValid(audio)) {
        double audioStart = GetTime();
        streamAudio(app, audio);
        telemetryPhase(&app->telemetry, PHASE_AUDIO, GetTime() - audioStart);
    }
    double updateStart = GetTime();
    switch (shown) {
    case SCREEN_MENU:
        updateMenu(app);
        break;
    case SCREEN_BATTLE:
        updateBattleInput(app);
        updateHud(app);
        break;
    case SCREEN_PAUSE:
    case SCREEN_END:
        updateOverlay(app);
        break;
    }
    telemetryPhase(&app->telemetry, PHASE_UPDATE, GetTime() - updateStart);
    // Timed separately from input. Its ticks stop on their own if input paused the battle.
    if (shown == SCREEN_BATTLE) {
        advanceSimulation(app);
    }
}

static int widerOf(int width, const char *text, int fontSize) {
    int textWidth = MeasureText(text, fontSize);
    return textWidth > width ? textWidth : width;
}

// The developer overlay: labels in one column, values in the next. F3 hides it.
static void drawTelemetry(const App *app) {
    if (!app->telemetryVisible || !app->telemetry.hasReport) {
        return;
    }

    enum {
        LEFT = 10,
        TOP = MAP_TOP + 10,
        PADDING = 12,
        FONT_SIZE = 20,
        LINE_HEIGHT = 26,
        INDENT = 20, // Breakdown rows sit under the row they belong to.
        COLUMN_GAP = 24
    };

    static const char title[] = "Telemetry   (F3 hides)";
    TelemetryRow rows[TELEMETRY_ROWS];
    telemetryDescribe(&app->telemetry.report, &app->game, rows);
    int labelWidth = 0, valueWidth = 0;
    for (int i = 0; i < TELEMETRY_ROWS; i++) {
        // Where this label ends, counting its indent.
        int labelEnd = (rows[i].indented ? INDENT : 0) + MeasureText(rows[i].label, FONT_SIZE);
        labelWidth = labelEnd > labelWidth ? labelEnd : labelWidth;
        valueWidth = widerOf(valueWidth, rows[i].value, FONT_SIZE);
    }
    int width = widerOf(labelWidth + COLUMN_GAP + valueWidth, title, FONT_SIZE) + 2 * PADDING;
    int height = (TELEMETRY_ROWS + 1) * LINE_HEIGHT + 2 * PADDING;
    drawBox(LEFT, TOP, width, height, Fade(palette.deep, .9f));
    DrawRectangleLines(LEFT, TOP, width, height, palette.line);
    int textX = LEFT + PADDING, y = TOP + PADDING;
    DrawText(title, textX, y, FONT_SIZE, palette.gold);
    for (int i = 0; i < TELEMETRY_ROWS; i++) {
        y += LINE_HEIGHT;
        const TelemetryRow *row = &rows[i];
        DrawText(row->label, textX + (row->indented ? INDENT : 0), y, FONT_SIZE, palette.dim);
        DrawText(row->value, textX + labelWidth + COLUMN_GAP, y, FONT_SIZE, palette.paper);
    }
}

// The same report as one line on standard output, so a session can be logged.
static void printTelemetry(const App *app) {
    TelemetryRow rows[TELEMETRY_ROWS];
    telemetryDescribe(&app->telemetry.report, &app->game, rows);
    printf("telemetry:");
    for (int i = 0; i < TELEMETRY_ROWS; i++) {
        printf(" %s %s%s", rows[i].label, rows[i].value, i + 1 < TELEMETRY_ROWS ? " |" : "\n");
    }
    fflush(stdout);
}

// Renders at native resolution, then scales the frame to fit the window with letterboxing.
static void renderFrame(const App *app, Rectangle destination) {
    BeginTextureMode(app->frame);
    ClearBackground(palette.ink);
    if (app->screen == SCREEN_MENU) {
        drawMenu(app);
    } else {
        drawBattlefield(app);
        drawHud(app);
        if (app->screen == SCREEN_PAUSE || app->screen == SCREEN_END) {
            drawOverlay(app);
        }
    }
    drawTelemetry(app);
    EndTextureMode();
    BeginDrawing();
    ClearBackground(BLACK);
    DrawTexturePro(app->frame.texture, (Rectangle){0, 0, SCREEN_WIDTH, -SCREEN_HEIGHT}, destination,
                   (Vector2){0}, 0, WHITE);
    EndDrawing();
}

static void loadGraphics(App *app) {
    loadAtlas();
    loadCrystalLight();
    app->menuBackdrop = LoadRenderTexture(SCREEN_WIDTH, SCREEN_HEIGHT);
    app->terrainLayer = LoadRenderTexture(WORLD_WIDTH, WORLD_HEIGHT);
    app->frame = LoadRenderTexture(SCREEN_WIDTH, SCREEN_HEIGHT);
    BeginTextureMode(app->menuBackdrop);
    drawVista();
    EndTextureMode();
}

static void unloadGraphics(App *app) {
    unloadCrystalLight();
    unloadAtlas();
    UnloadRenderTexture(app->frame);
    UnloadRenderTexture(app->terrainLayer);
    UnloadRenderTexture(app->menuBackdrop);
}

static bool hasFlag(int argc, char **argv, const char *flag) {
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], flag)) {
            return true;
        }
    }
    return false;
}

int main(int argc, char **argv) {
    bool smoke = hasFlag(argc, argv, "--smoke");
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | (smoke ? FLAG_WINDOW_HIDDEN : 0));
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Brinefall");
    SetWindowMinSize(MIN_WINDOW_WIDTH, MIN_WINDOW_HEIGHT);
    SetExitKey(KEY_NULL);
    SetTargetFPS(0); // The loop below paces itself against absolute deadlines.
    static App state = {.musicEnabled = true, .effectsEnabled = true, .placingKind = UNIT_NONE};
    App *app = &state;
    app->telemetryEnabled = app->telemetryVisible = hasFlag(argc, argv, "--telemetry");
    prepareOperationPreviews(app);
    AudioStream audio = openAudio(smoke);
    loadGraphics(app);

    int frameCount = 0;
    const double framePeriod = 1.0 / TARGET_FPS;
    double deadline = GetTime(), benchmarkStart = 0;
    while (!app->quit && !WindowShouldClose()) {
        double frameStart = GetTime();
        float scale =
            fminf(GetScreenWidth() / (float)SCREEN_WIDTH, GetScreenHeight() / (float)SCREEN_HEIGHT);
        if (scale <= 0) {
            // EndDrawing normally pumps window events. Keep polling while minimized.
            PollInputEvents();
            WaitTime(framePeriod);
            deadline = GetTime();
            continue;
        }
        Rectangle destination = {(GetScreenWidth() - SCREEN_WIDTH * scale) / 2,
                                 (GetScreenHeight() - SCREEN_HEIGHT * scale) / 2,
                                 SCREEN_WIDTH * scale, SCREEN_HEIGHT * scale};
        app->mouseX = (int)floorf((GetMouseX() - destination.x) / scale);
        app->mouseY = (int)floorf((GetMouseY() - destination.y) / scale);
        updateFrame(app, audio);
        double renderStart = GetTime();
        renderFrame(app, destination);
        double idleStart = GetTime();
        telemetryPhase(&app->telemetry, PHASE_RENDER, idleStart - renderStart);
        // An absolute schedule prevents small OS sleep overruns from accumulating.
        deadline += framePeriod;
        double remaining = deadline - GetTime();
        if (remaining > 0) {
            WaitTime(remaining);
        } else if (remaining < -framePeriod) {
            deadline = GetTime();
        }
        telemetryPhase(&app->telemetry, PHASE_IDLE, GetTime() - idleStart);
        if (smoke) {
            runSmokeStep(app, ++frameCount, &benchmarkStart);
        }
        // Measured last, so every part of the frame counts toward it and the game clock agrees.
        if (telemetryFrame(&app->telemetry, GetTime() - frameStart) && app->telemetryEnabled) {
            printTelemetry(app);
        }
    }
    unloadGraphics(app);
    closeAudio(audio);
    CloseWindow();
    return 0;
}
