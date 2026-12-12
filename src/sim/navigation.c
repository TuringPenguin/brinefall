#include "internal.h"
#include <limits.h>
#include <stdlib.h>

// Breadth-first search over open ground. Each visited cell remembers the first
// step taken from the start, so the unit can move one tile toward the best cell.
// Occupied cells are treated as walls. Groups ordered to an occupied tile
// therefore spread around it by taking the nearest reachable cell.

enum { CELL_COUNT = MAP_WIDTH * MAP_HEIGHT, UNVISITED = 0, BLOCKED = -1 };

enum {
    WAIT_TICKS = 5,           // Ticks a unit waits before trying again when it cannot step.
    MAX_BLOCKED_ATTEMPTS = 12 // About two seconds of retries before an order is dropped.
};

typedef struct {
    // UNVISITED, BLOCKED or the one-based cell index of the first step from the start.
    int firstStep[CELL_COUNT];
    int queue[CELL_COUNT];
    int head, tail, start;
} Search;

// Right, down, left, up. The order decides ties between equally short routes.
static const int stepX[] = {1, 0, -1, 0}, stepY[] = {0, 1, 0, -1};

static int cellIndex(int x, int y) {
    return y * MAP_WIDTH + x;
}

static void beginSearch(Search *search, const Game *game, const Entity *unit) {
    for (int i = 0; i < CELL_COUNT; i++) {
        search->firstStep[i] = UNVISITED;
    }
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *occupant = &game->entities[i];
        if (isAlive(occupant)) {
            search->firstStep[cellIndex(occupant->x, occupant->y)] = BLOCKED;
        }
    }
    search->start = cellIndex(unit->x, unit->y);
    search->queue[0] = search->start;
    search->head = 0;
    search->tail = 1;
}

static void enqueueNeighbors(Search *search, const Game *game, int cell) {
    int x = cell % MAP_WIDTH, y = cell / MAP_WIDTH;
    for (int direction = 0; direction < 4; direction++) {
        int nextX = x + stepX[direction], nextY = y + stepY[direction];
        if (!inBounds(nextX, nextY)) {
            continue;
        }
        int neighbor = cellIndex(nextX, nextY);
        if (search->firstStep[neighbor] != UNVISITED ||
            game->terrain[nextY][nextX] != TERRAIN_OPEN) {
            continue;
        }
        search->firstStep[neighbor] =
            cell == search->start ? neighbor + 1 : search->firstStep[cell];
        search->queue[search->tail++] = neighbor;
    }
}

// Returns the reachable cell nearest to (x, y), stopping at the first within reach.
static int findApproach(Search *search, const Game *game, int x, int y, int reach) {
    int best = search->start, bestDistance = INT_MAX;
    while (search->head < search->tail) {
        int cell = search->queue[search->head++];
        int distance = abs(cell % MAP_WIDTH - x) + abs(cell / MAP_WIDTH - y);
        if (distance < bestDistance) {
            best = cell;
            bestDistance = distance;
        }
        if (distance <= reach) {
            break;
        }
        enqueueNeighbors(search, game, cell);
    }
    return best;
}

bool isBesideCrystal(const Game *game, int x, int y) {
    for (int direction = 0; direction < 4; direction++) {
        int nextX = x + stepX[direction], nextY = y + stepY[direction];
        if (inBounds(nextX, nextY) && game->terrain[nextY][nextX] == TERRAIN_CRYSTAL) {
            return true;
        }
    }
    return false;
}

// Returns the nearest reachable cell beside a crystal, or the start if there is none.
static int findCrystal(Search *search, const Game *game) {
    while (search->head < search->tail) {
        int cell = search->queue[search->head++];
        if (isBesideCrystal(game, cell % MAP_WIDTH, cell / MAP_WIDTH)) {
            return cell;
        }
        enqueueNeighbors(search, game, cell);
    }
    return search->start;
}

static void waitInPlace(Entity *unit) {
    unit->movementTicks = WAIT_TICKS;
    unit->previousX = unit->x;
    unit->previousY = unit->y;
}

static void takeFirstStep(Game *game, Entity *unit, const Search *search, int destination) {
    int next = search->firstStep[destination] - 1;
    unit->previousX = unit->x;
    unit->previousY = unit->y;
    unit->x = next % MAP_WIDTH;
    unit->y = next / MAP_WIDTH;
    unit->movementTicks = unitStats[unit->kind].ticksPerTile;
    unit->blockedSteps = 0;
    bool audible = unit->team == TEAM_PLAYER || game->sight[unit->y][unit->x] == SIGHT_VISIBLE;
    if (audible) {
        game->movingKinds |= 1u << unit->kind;
    }
}

bool stepToward(Game *game, Entity *unit, int x, int y, int reach) {
    Search search;
    beginSearch(&search, game, unit);
    int destination = findApproach(&search, game, x, y, reach);
    if (destination != search.start) {
        takeFirstStep(game, unit, &search, destination);
        return true;
    }
    // Other units may be in the way only briefly, so keep the order for a while
    // before concluding that no reachable cell is closer.
    bool arrived = manhattanDistance(unit, x, y) <= reach;
    if (arrived || ++unit->blockedSteps >= MAX_BLOCKED_ATTEMPTS) {
        unit->hasOrder = false;
        unit->blockedSteps = 0;
    }
    waitInPlace(unit);
    return false;
}

bool stepTowardCrystal(Game *game, Entity *unit) {
    Search search;
    beginSearch(&search, game, unit);
    int destination = findCrystal(&search, game);
    if (destination == search.start) {
        waitInPlace(unit);
        return false;
    }
    takeFirstStep(game, unit, &search, destination);
    return true;
}
