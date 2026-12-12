#include "internal.h"
#include <stdlib.h>

const UnitStats unitStats[UNIT_KIND_COUNT] = {
    [UNIT_CITADEL] = {.name = "Citadel",
                      .description = "Trains drills and defends itself",
                      .hp = 900,
                      .range = 4,
                      .damage = 10,
                      .reloadTicks = 30,
                      .sightRadius = 8},
    [UNIT_FOUNDRY] = {.name = "Foundry",
                      .description = "Trains skimmers and crawlers",
                      .cost = 300,
                      .hp = 400,
                      .buildSeconds = 5,
                      .sightRadius = 6},
    [UNIT_SENTRY] = {.name = "Sentry",
                     .description = "Fires automatically at nearby enemies",
                     .cost = 220,
                     .hp = 300,
                     .buildSeconds = 4,
                     .range = 5,
                     .damage = 21,
                     .reloadTicks = 24,
                     .sightRadius = 7},
    [UNIT_DRILL] = {.name = "Drill",
                    .description = "Collects crystals and returns them to the citadel",
                    .cost = 160,
                    .hp = 140,
                    .buildSeconds = 4,
                    .ticksPerTile = 10,
                    .sightRadius = 6},
    [UNIT_SKIMMER] = {.name = "Skimmer",
                      .description = "Fast, light combat unit",
                      .cost = 100,
                      .hp = 95,
                      .buildSeconds = 3,
                      .ticksPerTile = 6,
                      .range = 4,
                      .damage = 10,
                      .reloadTicks = 18,
                      .sightRadius = 8},
    [UNIT_CRAWLER] = {.name = "Crawler",
                      .description = "Slow, heavily armored, long-range combat unit",
                      .cost = 240,
                      .hp = 260,
                      .buildSeconds = 7,
                      .ticksPerTile = 12,
                      .range = 5,
                      .damage = 28,
                      .reloadTicks = 30,
                      .sightRadius = 6},
};

// Fleet bonuses: Cinder hulls are 20% stronger and Tideline weapons reload a sixth faster.
enum { CINDER_HULL_BONUS_DIVISOR = 5 };

// A unit under construction only sees its own surroundings.
enum { CONSTRUCTION_SIGHT_RADIUS = 1 };

bool inBounds(int x, int y) {
    return x >= 0 && y >= 0 && x < MAP_WIDTH && y < MAP_HEIGHT;
}

int manhattanDistance(const Entity *entity, int x, int y) {
    return abs(entity->x - x) + abs(entity->y - y);
}

int entityAt(const Game *game, int x, int y) {
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        if (isAlive(entity) && entity->x == x && entity->y == y) {
            return i;
        }
    }
    return -1;
}

int spawn(Game *game, Team team, UnitKind kind, int x, int y) {
    int slot = 0;
    while (slot < MAX_ENTITIES && isAlive(&game->entities[slot])) {
        slot++;
    }
    if (slot == MAX_ENTITIES) {
        return -1;
    }
    // Clear references before recycling a destroyed entity's slot.
    for (int i = 0; i < MAX_ENTITIES; i++) {
        if (game->entities[i].targetIndex == slot) {
            game->entities[i].targetIndex = -1;
        }
    }
    int hp = unitStats[kind].hp;
    if (game->teamFleet[team] == FLEET_CINDER) {
        hp += hp / CINDER_HULL_BONUS_DIVISOR;
    }
    game->entities[slot] =
        (Entity){.x = x,
                 .previousX = x,
                 .y = y,
                 .previousY = y,
                 .goalX = x,
                 .goalY = y,
                 .team = team,
                 .kind = kind,
                 .hp = hp,
                 .maxHp = hp,
                 .trainingKind = UNIT_NONE,
                 .targetIndex = -1,
                 .facing = team == TEAM_PLAYER ? DIRECTION_RIGHT : DIRECTION_LEFT};
    return slot;
}

static void revealCircle(Game *game, int centerX, int centerY, int radius) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            int x = centerX + dx, y = centerY + dy;
            if (dx * dx + dy * dy <= radius * radius && inBounds(x, y)) {
                game->sight[y][x] = SIGHT_VISIBLE;
            }
        }
    }
}

void updateSight(Game *game) {
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (game->sight[y][x] == SIGHT_VISIBLE) {
                game->sight[y][x] = SIGHT_EXPLORED;
            }
        }
    }
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        if (entity->team != TEAM_PLAYER || !isAlive(entity)) {
            continue;
        }
        int radius = isUnderConstruction(entity) ? CONSTRUCTION_SIGHT_RADIUS
                                                 : unitStats[entity->kind].sightRadius;
        revealCircle(game, entity->x, entity->y, radius);
    }
}

// Player units may target any visible enemy, and the rival citadel even under fog.
static bool canTarget(const Game *game, const Entity *unit, int targetIndex) {
    if (targetIndex < 0 || unit->kind == UNIT_DRILL) {
        return false;
    }
    const Entity *target = &game->entities[targetIndex];
    bool known =
        targetIndex == ENEMY_CITADEL_SLOT || game->sight[target->y][target->x] == SIGHT_VISIBLE;
    return target->team == TEAM_ENEMY && known;
}

void order(Game *game, int unitIndex, int x, int y) {
    if (unitIndex < 0 || unitIndex >= MAX_ENTITIES || !inBounds(x, y)) {
        return;
    }
    bool knownObstacle =
        game->sight[y][x] != SIGHT_UNKNOWN && game->terrain[y][x] == TERRAIN_OBSTACLE;
    Entity *unit = &game->entities[unitIndex];
    if (knownObstacle || unit->team != TEAM_PLAYER || isStructure(unit->kind) || !isAlive(unit)) {
        return;
    }
    int occupantIndex = entityAt(game, x, y);
    unit->targetIndex = canTarget(game, unit, occupantIndex) ? occupantIndex : -1;
    unit->goalX = x;
    unit->goalY = y;
    unit->hasOrder = true;
}

static void countDown(int *ticks) {
    if (*ticks > 0) {
        (*ticks)--;
    }
}

static Direction directionToward(int dx, int dy) {
    if (abs(dx) > abs(dy)) {
        return dx > 0 ? DIRECTION_RIGHT : DIRECTION_LEFT;
    }
    return dy > 0 ? DIRECTION_DOWN : DIRECTION_UP;
}

// Face the current target while firing, otherwise the direction of travel.
static void updateFacing(Entity *entity) {
    bool moving = entity->movementTicks > 0 &&
                  (entity->x != entity->previousX || entity->y != entity->previousY);
    if (entity->flashTicks) {
        entity->facing = directionToward(entity->beamX - entity->x, entity->beamY - entity->y);
    } else if (moving) {
        entity->facing =
            directionToward(entity->x - entity->previousX, entity->y - entity->previousY);
    }
}

static void updateEntity(Game *game, Entity *entity) {
    updateProduction(game, entity);
    if (isUnderConstruction(entity)) {
        return;
    }
    countDown(&entity->reloadTicks);
    countDown(&entity->flashTicks);
    countDown(&entity->movementTicks);
    if (entity->kind == UNIT_DRILL) {
        if (!entity->movementTicks) {
            updateDrill(game, entity);
        }
    } else if (unitStats[entity->kind].damage) {
        updateCombat(game, entity);
    }
    updateFacing(entity);
}

static bool eitherCitadelDestroyed(const Game *game) {
    return !isAlive(citadel(game, TEAM_PLAYER)) || !isAlive(citadel(game, TEAM_ENEMY));
}

static Result evaluateResult(const Game *game) {
    const Operation *operation = currentOperation(game);
    if (!isAlive(citadel(game, TEAM_PLAYER))) {
        return RESULT_DEFEAT;
    }
    if (!isAlive(citadel(game, TEAM_ENEMY))) {
        return RESULT_VICTORY;
    }
    switch (operation->goal) {
    case GOAL_HARVEST:
        return game->harvestedCredits >= operation->targetAmount ? RESULT_VICTORY : RESULT_PLAYING;
    case GOAL_DEFEND:
        return game->elapsedTicks >= operation->targetAmount * TICKS_PER_SECOND ? RESULT_VICTORY
                                                                                : RESULT_PLAYING;
    case GOAL_ASSAULT:
        return RESULT_PLAYING;
    }
    return RESULT_PLAYING;
}

void tick(Game *game) {
    if (game->result != RESULT_PLAYING) {
        return;
    }
    game->movingKinds = game->firingKinds = 0;
    game->elapsedTicks++;
    if (game->elapsedTicks % (wavePeriodSeconds(game) * TICKS_PER_SECOND) == 0) {
        spawnWave(game);
    }
    for (int i = 0; i < MAX_ENTITIES && !eitherCitadelDestroyed(game); i++) {
        if (isAlive(&game->entities[i])) {
            updateEntity(game, &game->entities[i]);
        }
    }
    updateSight(game);
    game->result = evaluateResult(game);
}
