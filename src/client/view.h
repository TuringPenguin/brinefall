#ifndef BRINE_VIEW_H
#define BRINE_VIEW_H
#include "game.h"

// Coordinate spaces:
// - Screen pixels cover the whole 1280 x 720 frame, including the HUD.
// - World pixels cover the map at native size, TILE_SIZE per tile.
// - Tiles are simulation coordinates.
// The battlefield viewport starts MAP_TOP pixels down the screen.

enum {
    SCREEN_WIDTH = 1280,
    SCREEN_HEIGHT = 720,
    TILE_SIZE = 32,
    WORLD_WIDTH = MAP_WIDTH * TILE_SIZE,
    WORLD_HEIGHT = MAP_HEIGHT * TILE_SIZE,
    MAP_TOP = 48,
    VIEW_WIDTH = 1024,
    VIEW_HEIGHT = 640,
    CLOSE_ZOOM = 2, // The close view doubles world pixels. The overview shows them 1:1.
    OVERVIEW_ZOOM = 1
};

// Camera origin in world pixels.
typedef struct {
    float x, y;
    int zoom;
} View;

static inline int worldX(View view, int screenX) {
    return (int)view.x + screenX / view.zoom;
}

static inline int worldY(View view, int screenY) {
    return (int)view.y + (screenY - MAP_TOP) / view.zoom;
}

static inline void panTo(View *view, float x, float y) {
    int right = WORLD_WIDTH - VIEW_WIDTH / view->zoom,
        bottom = WORLD_HEIGHT - VIEW_HEIGHT / view->zoom;
    view->x = x < 0 ? 0 : x > right ? right : x;
    view->y = y < 0 ? 0 : y > bottom ? bottom : y;
}

// Centers the close view on a world pixel, clamped to the map.
static inline void centerOn(View *view, int worldPixelX, int worldPixelY) {
    view->zoom = CLOSE_ZOOM;
    panTo(view, worldPixelX - VIEW_WIDTH / (2 * view->zoom),
          worldPixelY - VIEW_HEIGHT / (2 * view->zoom));
}

// The close view, centered on the player's citadel.
static inline View homeView(const Game *game) {
    const Entity *home = &game->entities[PLAYER_CITADEL_SLOT];
    View view = {0};
    centerOn(&view, home->x * TILE_SIZE + TILE_SIZE / 2, home->y * TILE_SIZE + TILE_SIZE / 2);
    return view;
}

// Changes zoom while keeping the world pixel under the pointer in place.
static inline void zoomAt(View *view, int zoom, int screenX, int screenY) {
    int anchorX = worldX(*view, screenX), anchorY = worldY(*view, screenY);
    view->zoom = zoom;
    panTo(view, anchorX - screenX / zoom, anchorY - (screenY - MAP_TOP) / zoom);
}

// The radar draws each tile as a RADAR_SCALE square at (RADAR_X, RADAR_Y).
enum { RADAR_X = 1040, RADAR_Y = 468, RADAR_SCALE = 4 };

enum { WORLD_PER_RADAR_PIXEL = TILE_SIZE / RADAR_SCALE };

static inline void centerOnRadar(View *view, int screenX, int screenY) {
    centerOn(view, (screenX - RADAR_X) * WORLD_PER_RADAR_PIXEL,
             (screenY - RADAR_Y) * WORLD_PER_RADAR_PIXEL);
}

// Simulation tiles change at the start of a step. Draw and pick at the
// same interpolated center, in world pixels.
typedef struct {
    int x, y;
    float stepRemaining; // Fraction of the current step left, 0 when stationary.
} SpritePosition;

static inline SpritePosition spritePosition(const Entity *entity) {
    int duration = unitStats[entity->kind].ticksPerTile;
    float remaining = duration ? entity->movementTicks / (float)duration : 0;
    if (remaining > 1) {
        remaining = 1;
    }
    float x = entity->x + (entity->previousX - entity->x) * remaining;
    float y = entity->y + (entity->previousY - entity->y) * remaining;
    return (SpritePosition){TILE_SIZE / 2 + TILE_SIZE * x, TILE_SIZE / 2 + TILE_SIZE * y,
                            remaining};
}

static inline bool containsPoint(SpritePosition center, int worldPixelX, int worldPixelY) {
    return worldPixelX >= center.x - TILE_SIZE / 2 && worldPixelX < center.x + TILE_SIZE / 2 &&
           worldPixelY >= center.y - TILE_SIZE / 2 && worldPixelY < center.y + TILE_SIZE / 2;
}
#endif
