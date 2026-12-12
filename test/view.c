#include "selection.h"
#include "suites.h"

static void cameraStaysOnMap(void) {
    View view = {.zoom = CLOSE_ZOOM};
    panTo(&view, -80, 2000);
    assert(view.x == 0 && view.y == 320);
    panTo(&view, 2000, 160);
    assert(worldX(view, 1023) == 1023 && worldY(view, MAP_TOP) == 160);
    zoomAt(&view, OVERVIEW_ZOOM, 200, 300);
    assert(view.x == 0 && view.y == 0);
    zoomAt(&view, CLOSE_ZOOM, 500, 368);
    assert(worldX(view, 500) == 500 && worldY(view, 368) == 320); // The pointer stays put.
}

static void homeViewCentersOnCitadel(void) {
    Game game;
    initGame(&game, 0, FLEET_TIDELINE);
    View view = homeView(&game);
    assert(view.zoom == CLOSE_ZOOM && view.x == 0 && view.y == 176);
    game.entities[PLAYER_CITADEL_SLOT].x = 16;
    game.entities[PLAYER_CITADEL_SLOT].y = 4;
    view = homeView(&game);
    assert(view.x == 16 * TILE_SIZE + TILE_SIZE / 2 - VIEW_WIDTH / 4);
    assert(view.y == 0); // Clamped at the top edge.
}

static void spritePickingFollowsMovement(void) {
    Entity skimmer = {
        .kind = UNIT_SKIMMER, .x = 5, .previousX = 4, .y = 6, .previousY = 6, .movementTicks = 5};
    SpritePosition center = spritePosition(&skimmer);
    assert(containsPoint(center, 4 * TILE_SIZE + 16, 6 * TILE_SIZE + 16));
    assert(!containsPoint(center, 5 * TILE_SIZE + 16, 6 * TILE_SIZE + 16));
    skimmer.movementTicks = 0;
    assert(containsPoint(spritePosition(&skimmer), 5 * TILE_SIZE + 16, 6 * TILE_SIZE + 16));
}

static void radarCentersCamera(void) {
    View view = {.zoom = OVERVIEW_ZOOM};
    centerOnRadar(&view, RADAR_X + MAP_WIDTH * RADAR_SCALE / 2,
                  RADAR_Y + MAP_HEIGHT * RADAR_SCALE / 2);
    assert(view.zoom == CLOSE_ZOOM && view.x == 256 && view.y == 160);
    centerOnRadar(&view, RADAR_X - 20, RADAR_Y + 400);
    assert(view.x == 0 && view.y == 320);
}

static void selectionPicksFriendlies(void) {
    Game game = {0};
    Entity *units = game.entities;
    units[0] = (Entity){.kind = UNIT_CITADEL, .hp = 10};
    units[1] = (Entity){.kind = UNIT_SKIMMER, .hp = 10, .x = 1};
    units[2] = (Entity){.kind = UNIT_DRILL, .hp = 10, .x = 1};
    units[3] = (Entity){.kind = UNIT_CRAWLER, .team = TEAM_ENEMY, .hp = 10, .x = 1};
    units[4] = (Entity){.kind = UNIT_CRAWLER, .x = 1}; // Destroyed.

    assert(selectRegion(&game, 48, 16, 49, 16, false));
    assert(units[2].selected && !units[1].selected); // The topmost sprite wins a click.
    assert(selectRegion(&game, 16, 16, 16, 16, true));
    assert(units[0].selected && units[2].selected);
    assert(selectRegion(&game, 63, 30, 33, 1, false));
    assert(!units[0].selected && units[1].selected && units[2].selected);
    assert(!units[3].selected && !units[4].selected);
    assert(selectArmy(&game));
    assert(units[1].selected && !units[2].selected);
    assert(!units[3].selected && !units[4].selected);
    assert(!selectRegion(&game, 90, 16, 90, 16, false));
    assert(!units[1].selected);
}

void testView(void) {
    cameraStaysOnMap();
    homeViewCentersOnCitadel();
    radarCentersCamera();
    spritePickingFollowsMovement();
    selectionPicksFriendlies();
}
