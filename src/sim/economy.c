#include "internal.h"
#include <stdlib.h>

enum {
    BUILD_RADIUS = 5,      // Manhattan reach of construction from a finished building.
    SPAWN_RADIUS = 4,      // How far from its producer a new unit may appear.
    DRILL_CARGO = 100,     // Credits delivered per trip.
    MINING_SECONDS = 2,    // Time a drill spends filling up beside a crystal.
    UNLOADING_SECONDS = 1, // Time a drill spends unloading at the citadel.
    SCRAP_DIVISOR = 2      // Finished buildings return this fraction of their cost.
};

static bool isPlaceableBuilding(UnitKind kind) {
    return kind == UNIT_FOUNDRY || kind == UNIT_SENTRY;
}

static bool extendsBase(const Entity *entity) {
    return isAlive(entity) && entity->team == TEAM_PLAYER && isStructure(entity->kind) &&
           !isUnderConstruction(entity);
}

static bool validSite(const Game *game, int x, int y) {
    return inBounds(x, y) && game->sight[y][x] == SIGHT_VISIBLE &&
           game->terrain[y][x] == TERRAIN_OPEN;
}

static bool canAffordBuilding(const Game *game, UnitKind kind) {
    return isPlaceableBuilding(kind) && game->credits >= unitStats[kind].cost;
}

// For the placement overlay, visit only tiles in range of completed buildings.
// A second pass removes occupied sites regardless of entity ordering.
void findBuildArea(const Game *game, UnitKind kind, BuildArea *area) {
    *area = (BuildArea){0};
    if (!canAffordBuilding(game, kind)) {
        return;
    }
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *building = &game->entities[i];
        if (!extendsBase(building)) {
            continue;
        }
        for (int dy = -BUILD_RADIUS; dy <= BUILD_RADIUS; dy++) {
            int span = BUILD_RADIUS - abs(dy);
            for (int dx = -span; dx <= span; dx++) {
                int x = building->x + dx, y = building->y + dy;
                if (validSite(game, x, y)) {
                    area->allowed[y][x] = true;
                }
            }
        }
    }
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *occupant = &game->entities[i];
        if (isAlive(occupant)) {
            area->allowed[occupant->y][occupant->x] = false;
        }
    }
}

bool canBuild(const Game *game, UnitKind kind, int x, int y) {
    if (!canAffordBuilding(game, kind) || !validSite(game, x, y) || entityAt(game, x, y) >= 0) {
        return false;
    }
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *building = &game->entities[i];
        if (extendsBase(building) && manhattanDistance(building, x, y) <= BUILD_RADIUS) {
            return true;
        }
    }
    return false;
}

bool build(Game *game, UnitKind kind, int x, int y) {
    if (!canBuild(game, kind, x, y)) {
        return false;
    }
    int buildingIndex = spawn(game, TEAM_PLAYER, kind, x, y);
    if (buildingIndex < 0) {
        return false;
    }
    game->credits -= unitStats[kind].cost;
    game->entities[buildingIndex].constructionTicks =
        unitStats[kind].buildSeconds * TICKS_PER_SECOND;
    return true;
}

static void recordEarliest(int *remainingTicks, int ticks) {
    if (!*remainingTicks || ticks < *remainingTicks) {
        *remainingTicks = ticks;
    }
}

Production productionStatus(const Game *game) {
    Production status = {0};
    for (int kind = 0; kind < UNIT_KIND_COUNT; kind++) {
        status.producer[kind] = -1;
    }
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *building = &game->entities[i];
        if (!isAlive(building) || building->team != TEAM_PLAYER || !isStructure(building->kind)) {
            continue;
        }
        if (building->kind == UNIT_FOUNDRY) {
            status.hasFoundry = true;
        }
        if (isUnderConstruction(building)) {
            recordEarliest(&status.remainingTicks[building->kind], building->constructionTicks);
        } else if (building->trainingTicks) {
            recordEarliest(&status.remainingTicks[building->trainingKind], building->trainingTicks);
        } else if (building->kind == UNIT_CITADEL && status.producer[UNIT_DRILL] < 0) {
            status.producer[UNIT_DRILL] = i;
        } else if (building->kind == UNIT_FOUNDRY && status.producer[UNIT_SKIMMER] < 0) {
            status.producer[UNIT_SKIMMER] = status.producer[UNIT_CRAWLER] = i;
        }
    }
    return status;
}

bool train(Game *game, UnitKind kind) {
    if (kind < 0 || kind >= UNIT_KIND_COUNT || isStructure(kind)) {
        return false;
    }
    int producerIndex = productionStatus(game).producer[kind];
    if (producerIndex < 0 || game->credits < unitStats[kind].cost) {
        return false;
    }
    Entity *producer = &game->entities[producerIndex];
    producer->trainingTicks = unitStats[kind].buildSeconds * TICKS_PER_SECOND;
    producer->trainingKind = kind;
    game->credits -= unitStats[kind].cost;
    return true;
}

int scrapRefund(const Game *game, int index) {
    if (index < 0 || index >= MAX_ENTITIES) {
        return 0;
    }
    const Entity *building = &game->entities[index];
    if (!isAlive(building) || building->team != TEAM_PLAYER ||
        !isPlaceableBuilding(building->kind)) {
        return 0;
    }
    int cost = unitStats[building->kind].cost;
    int refund = isUnderConstruction(building) ? cost : cost / SCRAP_DIVISOR;
    if (building->trainingTicks) {
        refund += unitStats[building->trainingKind].cost;
    }
    return refund;
}

bool scrap(Game *game, int index) {
    int refund = scrapRefund(game, index);
    if (!refund) {
        return false;
    }
    game->credits += refund;
    Entity *building = &game->entities[index];
    building->hp = 0;
    building->selected = false;
    building->trainingTicks = 0;
    return true;
}

// Scans rings of increasing Manhattan distance for the first open, empty tile.
int spawnNearby(Game *game, const Entity *producer, UnitKind kind) {
    for (int radius = 1; radius <= SPAWN_RADIUS; radius++) {
        for (int y = producer->y - radius; y <= producer->y + radius; y++) {
            for (int x = producer->x - radius; x <= producer->x + radius; x++) {
                if (inBounds(x, y) && manhattanDistance(producer, x, y) == radius &&
                    game->terrain[y][x] == TERRAIN_OPEN && entityAt(game, x, y) < 0) {
                    return spawn(game, producer->team, kind, x, y);
                }
            }
        }
    }
    return -1;
}

static void deliverCargo(Game *game, Entity *drill) {
    game->credits += drill->cargo;
    game->harvestedCredits += drill->cargo;
    drill->cargo = 0;
    drill->movementTicks = UNLOADING_SECONDS * TICKS_PER_SECOND;
    drill->previousX = drill->x;
    drill->previousY = drill->y;
}

// Drills follow explicit orders, otherwise shuttle between crystals and the citadel.
void updateDrill(Game *game, Entity *drill) {
    if (drill->hasOrder) {
        stepToward(game, drill, drill->goalX, drill->goalY, 0);
        return;
    }
    if (drill->cargo) {
        // Drills pass through friendly units, but buildings can wall the citadel off.
        const Entity *home = getCitadel(game, TEAM_PLAYER);
        if (manhattanDistance(drill, home->x, home->y) == 1) {
            deliverCargo(game, drill);
        } else {
            stepToward(game, drill, home->x, home->y, 1);
        }
        return;
    }
    if (!stepTowardCrystal(game, drill) && isBesideCrystal(game, drill->x, drill->y)) {
        drill->cargo = DRILL_CARGO;
        drill->movementTicks = MINING_SECONDS * TICKS_PER_SECOND;
    }
}

void updateProduction(Game *game, Entity *building) {
    if (building->constructionTicks) {
        building->constructionTicks--;
        return;
    }
    if (!building->trainingTicks) {
        return;
    }
    building->trainingTicks--;
    if (building->trainingTicks) {
        return;
    }
    // A blocked exit delays delivery without charging the player again.
    if (spawnNearby(game, building, building->trainingKind) < 0) {
        building->trainingTicks = 1;
    }
}
