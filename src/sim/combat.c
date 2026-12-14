#include "internal.h"
#include <limits.h>
#include <stdlib.h>

enum {
    FLASH_TICKS = 4,
    TIDELINE_RELOAD_DIVISOR = 6, // Tideline weapons reload a sixth faster.
    // Units ordered along a lane head for this column, then release their lane.
    LANE_EXIT_COLUMN = 8,
    LANE_ROW_TOLERANCE = 2
};

static bool targetLost(const Game *game, const Entity *unit) {
    return unit->targetIndex >= 0 && !isAlive(&game->entities[unit->targetIndex]);
}

static void refreshTarget(Game *game, Entity *unit) {
    bool reassess = !unit->movementTicks || game->elapsedTicks % TICKS_PER_SECOND == 0;
    if (unit->team == TEAM_ENEMY && isArmyUnit(unit->kind) && enemyTactics(game)->assignsTargets &&
        reassess) {
        chooseEnemyTarget(game, unit);
    }
    if (targetLost(game, unit)) {
        unit->targetIndex = -1;
        unit->hasOrder = false;
    }
    // Player units chase visible mobile targets and lose them under fog. Citadels never move.
    bool chasing = unit->team == TEAM_PLAYER && unit->targetIndex >= 0 &&
                   unit->targetIndex != ENEMY_CITADEL_SLOT &&
                   unit->targetIndex != PLAYER_CITADEL_SLOT;
    if (chasing) {
        const Entity *target = &game->entities[unit->targetIndex];
        if (game->sight[target->y][target->x] != SIGHT_VISIBLE) {
            unit->targetIndex = -1;
        } else {
            unit->goalX = target->x;
            unit->goalY = target->y;
        }
    }
}

// Lower scores are attacked first.
static int victimScore(const Game *game, const Entity *unit, const Entity *candidate) {
    int distance = manhattanDistance(unit, candidate->x, candidate->y);
    if (unit->team == TEAM_ENEMY && enemyTactics(game)->focusDamagedTargets) {
        return 100 * candidate->hp / candidate->maxHp + distance;
    }
    return distance;
}

// An explicit target in range wins. Otherwise pick the best-scoring enemy in range.
static int chooseVictim(const Game *game, const Entity *unit, int range) {
    int victim = -1, bestScore = INT_MAX;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *candidate = &game->entities[i];
        if (!isAlive(candidate) || unit->team == candidate->team ||
            manhattanDistance(unit, candidate->x, candidate->y) > range) {
            continue;
        }
        if (i == unit->targetIndex) {
            return i;
        }
        int score = victimScore(game, unit, candidate);
        if (score < bestScore) {
            victim = i;
            bestScore = score;
        }
    }
    return victim;
}

static void fireAt(Game *game, Entity *unit, Entity *victim) {
    const UnitStats *stats = &unitStats[unit->kind];
    game->firingKinds |= 1u << unit->kind;
    victim->hp = victim->hp > stats->damage ? victim->hp - stats->damage : 0;
    unit->reloadTicks = stats->reloadTicks;
    if (game->teamFleet[unit->team] == FLEET_TIDELINE) {
        unit->reloadTicks -= stats->reloadTicks / TIDELINE_RELOAD_DIVISOR;
    }
    unit->flashTicks = FLASH_TICKS;
    unit->beamX = victim->x;
    unit->beamY = victim->y;
}

static bool laneComplete(const Entity *unit) {
    bool nearExit =
        unit->x <= LANE_EXIT_COLUMN + 1 && abs(unit->y - laneRow(unit->lane)) <= LANE_ROW_TOLERANCE;
    return nearExit || unit->x < LANE_EXIT_COLUMN;
}

static void advanceUnit(Game *game, Entity *unit, int range, bool engaged) {
    if (isStructure(unit->kind) || unit->movementTicks) {
        return;
    }
    if (unit->targetIndex >= 0) {
        const Entity *target = &game->entities[unit->targetIndex];
        if (manhattanDistance(unit, target->x, target->y) > range) {
            stepToward(game, unit, target->x, target->y, range);
        }
    } else if (unit->hasOrder) {
        stepToward(game, unit, unit->goalX, unit->goalY, 0);
    } else if (unit->isGuard) {
        if (manhattanDistance(unit, unit->goalX, unit->goalY) > 1) {
            stepToward(game, unit, unit->goalX, unit->goalY, 1);
        }
    } else if (unit->lane != LANE_NONE) {
        if (laneComplete(unit)) {
            unit->lane = LANE_NONE;
        } else {
            stepToward(game, unit, LANE_EXIT_COLUMN, laneRow(unit->lane), 1);
        }
    } else if (unit->team == TEAM_ENEMY && !engaged) {
        const Entity *objective = getCitadel(game, TEAM_PLAYER);
        stepToward(game, unit, objective->x, objective->y, range);
    }
}

void updateCombat(Game *game, Entity *unit) {
    int range = unitStats[unit->kind].range;
    refreshTarget(game, unit);
    int victim = chooseVictim(game, unit, range);
    if (victim >= 0 && !unit->reloadTicks) {
        fireAt(game, unit, &game->entities[victim]);
    }
    advanceUnit(game, unit, range, victim >= 0);
}
