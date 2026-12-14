#include "internal.h"
#include <limits.h>
#include <stdlib.h>

// Which units each wave contains, and where enemy units choose to go.

enum {
    PLAYER_HALF_LAST_COLUMN = MAP_WIDTH / 2 - 1, // Player cover is measured west of here.
    SENTRIES_THAT_DRAW_CRAWLERS = 3,
    CRAWLER_COUNTER_FIRST_WAVE = 4,
    SECOND_CRAWLER_FIRST_WAVE = 7,
    SECOND_CRAWLER_INTERVAL = 4,
    // Enemy units east of this column defend their base against army units near it.
    BASE_DEFENSE_COLUMN = 17,
    BASE_DEFENSE_RADIUS = 8,
    GUARD_RADIUS = 7,       // Guards engage only units this close to their citadel.
    HUNT_SENTRY_RADIUS = 10 // Crawlers divert to sentries this close.
};

// Score bonuses for preferred targets. Lower scores win.
enum { BASE_DEFENSE_PRIORITY = 80, RAIDER_DRILL_PRIORITY = 60, SENTRY_HUNT_PRIORITY = 40 };

enum { NOT_A_TARGET = INT_MAX };

static int coverWeight(UnitKind kind) {
    switch (kind) {
    case UNIT_SENTRY:
        return 3;
    case UNIT_CRAWLER:
        return 2;
    default:
        return 1;
    }
}

// Reassess the two approaches at wave launch.
static Lane chooseRaidLane(const Game *game) {
    int cover[2] = {0}; // North, south.
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *candidate = &game->entities[i];
        if (candidate->team != TEAM_PLAYER || !isAlive(candidate) ||
            candidate->x > PLAYER_HALF_LAST_COLUMN || candidate->kind == UNIT_DRILL) {
            continue;
        }
        bool south = candidate->y >= MAP_HEIGHT / 2;
        cover[south] += coverWeight(candidate->kind);
    }
    if (!enemyTactics(game)->probesWeakerLane || cover[0] == cover[1]) {
        return game->wave % 2 ? LANE_NORTH : LANE_SOUTH;
    }
    return cover[0] < cover[1] ? LANE_NORTH : LANE_SOUTH;
}

static int waveSize(const Game *game) {
    const EnemyTactics *tactics = enemyTactics(game);
    int size = tactics->baseWaveSize;
    if (tactics->waveGrowthInterval) {
        size += game->wave / tactics->waveGrowthInterval;
    }
    if (tactics->firstReinforcementWave && game->wave >= tactics->firstReinforcementWave) {
        size++;
    }
    if (tactics->secondReinforcementWave && game->wave >= tactics->secondReinforcementWave) {
        size++;
    }
    return size;
}

static int countPlayerUnits(const Game *game, UnitKind kind) {
    int count = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        count += isAlive(entity) && entity->team == TEAM_PLAYER && entity->kind == kind;
    }
    return count;
}

// The first unit of a wave may be a crawler, and late waves can add a second one.
static bool sendCrawler(const Game *game, int position, int sentryCount) {
    const EnemyTactics *tactics = enemyTactics(game);
    int wave = game->wave;
    if (position == 0) {
        return wave % 3 == 0 || (tactics->crawlerEveryOtherWave && wave % 2 == 0) ||
               (tactics->crawlersCounterSentries && wave >= CRAWLER_COUNTER_FIRST_WAVE &&
                sentryCount >= SENTRIES_THAT_DRAW_CRAWLERS);
    }
    return position == 1 && tactics->lateSecondCrawler && wave >= SECOND_CRAWLER_FIRST_WAVE &&
           wave % SECOND_CRAWLER_INTERVAL == 0;
}

void spawnWave(Game *game) {
    const EnemyTactics *tactics = enemyTactics(game);
    game->wave++;
    int size = waveSize(game);
    Lane raidLane = chooseRaidLane(game);
    int sentryCount = countPlayerUnits(game, UNIT_SENTRY);
    for (int position = 0; position < size; position++) {
        UnitKind kind = sendCrawler(game, position, sentryCount) ? UNIT_CRAWLER : UNIT_SKIMMER;
        int slot = spawnNearby(game, getCitadel(game, TEAM_ENEMY), kind);
        if (slot < 0) {
            break;
        }
        Entity *unit = &game->entities[slot];
        unit->isRaider = tactics->sendsRaiders && position == size - 1;
        bool pincer = tactics->pincerLanes && position == size - 2;
        if (tactics->raidersUseLanes && (unit->isRaider || pincer)) {
            unit->lane = unit->isRaider ? raidLane : oppositeLane(raidLane);
        }
    }
}

static int targetScore(const Game *game, const Entity *unit, const Entity *candidate) {
    const EnemyTactics *tactics = enemyTactics(game);
    const Entity *base = getCitadel(game, TEAM_ENEMY);
    int distance = manhattanDistance(unit, candidate->x, candidate->y);
    int distanceFromBase = manhattanDistance(candidate, base->x, base->y);
    if (tactics->defendsBase && isArmyUnit(candidate->kind) &&
        distanceFromBase <= BASE_DEFENSE_RADIUS && unit->x >= BASE_DEFENSE_COLUMN) {
        return distance - BASE_DEFENSE_PRIORITY;
    }
    if (unit->isGuard) {
        return distanceFromBase <= GUARD_RADIUS ? distance : NOT_A_TARGET;
    }
    if (unit->lane != LANE_NONE) {
        return NOT_A_TARGET;
    }
    if (unit->isRaider && candidate->kind == UNIT_DRILL) {
        return distance - RAIDER_DRILL_PRIORITY;
    }
    if (tactics->crawlersHuntSentries && unit->kind == UNIT_CRAWLER &&
        candidate->kind == UNIT_SENTRY && distance <= HUNT_SENTRY_RADIUS) {
        return distance - SENTRY_HUNT_PRIORITY;
    }
    return NOT_A_TARGET;
}

// Units divert to a preferred target when one exists, otherwise resume their assignment.
void chooseEnemyTarget(Game *game, Entity *unit) {
    int bestIndex = -1, bestScore = NOT_A_TARGET;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *candidate = &game->entities[i];
        if (!isAlive(candidate) || candidate->team != TEAM_PLAYER) {
            continue;
        }
        int score = targetScore(game, unit, candidate);
        if (score < bestScore) {
            bestIndex = i;
            bestScore = score;
        }
    }
    unit->targetIndex = bestIndex;
}
