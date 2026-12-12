#include "app.h"
#include <math.h>

enum {
    EDGE_PAN_MARGIN = 8, // Screen pixels at the battlefield edge that scroll the view.
    PAN_SPEED = 390,     // World pixels per second.
};

static const float LONGEST_PAN_STEP_SECONDS = .05f;

static bool pointerWithin(const App *app, int x, int y, int width, int height) {
    return app->mouseX >= x && app->mouseY >= y && app->mouseX < x + width &&
           app->mouseY < y + height;
}

bool pointerOnRadar(const App *app) {
    return pointerWithin(app, RADAR_X, RADAR_Y, MAP_WIDTH * RADAR_SCALE, MAP_HEIGHT * RADAR_SCALE);
}

bool pointerOnBattlefield(const App *app) {
    return pointerWithin(app, 0, MAP_TOP, VIEW_WIDTH, VIEW_HEIGHT);
}

static void dragPan(App *app) {
    float zoom = (float)app->view.zoom;
    panTo(&app->view, app->view.x + (app->panAnchorX - app->mouseX) / zoom,
          app->view.y + (app->panAnchorY - app->mouseY) / zoom);
    app->panAnchorX = app->mouseX;
    app->panAnchorY = app->mouseY;
}

// Arrow keys pan. Without them, a pointer resting at the battlefield edge pans that way.
static void scrollPan(App *app) {
    int dx = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT);
    int dy = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP);
    if (pointerOnBattlefield(app) && IsWindowFocused() && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        if (!dx) {
            dx = (app->mouseX >= VIEW_WIDTH - EDGE_PAN_MARGIN) - (app->mouseX < EDGE_PAN_MARGIN);
        }
        if (!dy) {
            dy = (app->mouseY >= MAP_TOP + VIEW_HEIGHT - EDGE_PAN_MARGIN) -
                 (app->mouseY < MAP_TOP + EDGE_PAN_MARGIN);
        }
    }
    float distance = PAN_SPEED * fminf(LONGEST_PAN_STEP_SECONDS, GetFrameTime());
    panTo(&app->view, app->view.x + dx * distance, app->view.y + dy * distance);
}

void updateCamera(App *app) {
    bool overMap = pointerOnBattlefield(app);
    if (!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
        app->panning = false;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        app->radarDragging = false;
    }
    if (app->selecting) {
        return;
    }
    if (overMap && IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)) {
        app->panAnchorX = app->mouseX;
        app->panAnchorY = app->mouseY;
        app->panning = true;
    }
    if (pointerOnRadar(app) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        app->radarDragging = true;
    }
    if (app->radarDragging) {
        centerOnRadar(&app->view, app->mouseX, app->mouseY);
        return;
    }
    if (app->panning) {
        dragPan(app);
        return;
    }
    float wheel = GetMouseWheelMove();
    if (overMap && wheel != 0) {
        zoomAt(&app->view, wheel > 0 ? CLOSE_ZOOM : OVERVIEW_ZOOM, app->mouseX, app->mouseY);
    }
    if (IsKeyPressed(KEY_TAB)) {
        int zoom = app->view.zoom == CLOSE_ZOOM ? OVERVIEW_ZOOM : CLOSE_ZOOM;
        int anchorX = overMap ? app->mouseX : VIEW_WIDTH / 2;
        int anchorY = overMap ? app->mouseY : MAP_TOP + VIEW_HEIGHT / 2;
        zoomAt(&app->view, zoom, anchorX, anchorY);
    }
    if (IsKeyPressed(KEY_SPACE)) {
        app->view = homeView(&app->game);
        return;
    }
    scrollPan(app);
}
