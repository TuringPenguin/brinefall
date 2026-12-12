#include "selection.h"
#include <stdlib.h>

// Drags shorter than this in both directions count as a click.
enum { CLICK_THRESHOLD = 6 };

static bool selectable(const Entity *entity) {
    return entity->hp > 0 && entity->team == TEAM_PLAYER;
}

bool selectArmy(Game *game) {
    bool any = false;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *entity = &game->entities[i];
        entity->selected = selectable(entity) && isArmyUnit(entity->kind);
        any |= entity->selected;
    }
    return any;
}

bool selectRegion(Game *game, int startX, int startY, int endX, int endY, bool additive) {
    bool click = abs(endX - startX) < CLICK_THRESHOLD && abs(endY - startY) < CLICK_THRESHOLD;
    int left = startX < endX ? startX : endX, right = startX > endX ? startX : endX;
    int top = startY < endY ? startY : endY, bottom = startY > endY ? startY : endY;
    bool picked = false;
    // Reverse draw order gives a single click to the topmost friendly sprite.
    for (int i = MAX_ENTITIES - 1; i >= 0; i--) {
        Entity *entity = &game->entities[i];
        if (!additive) {
            entity->selected = false;
        }
        if (!selectable(entity)) {
            continue;
        }
        SpritePosition center = spritePosition(entity);
        bool inRectangle =
            center.x >= left && center.x <= right && center.y >= top && center.y <= bottom;
        bool hit = click ? !picked && containsPoint(center, endX, endY) : inRectangle;
        if (hit) {
            entity->selected = true;
            picked = true;
        }
    }
    return picked;
}
