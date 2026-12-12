#include "internal.h"
#include <stdlib.h>

// Operations, their maps and starting forces. Every difficulty setting lives in
// this table, so one entry describes everything that differs between operations.

const Operation operations[OPERATION_COUNT] = {
    {.name = "First yield",
     .goal = GOAL_HARVEST,
     .targetAmount = 600,
     .waveIntervalSeconds = 24,
     .biome = BIOME_MEADOW,
     .enemy = {.baseWaveSize = 1, .waveGrowthInterval = 5}},
    {.name = "Hold the pass",
     .goal = GOAL_DEFEND,
     .targetAmount = 150,
     .waveIntervalSeconds = 15,
     .biome = BIOME_TAIGA,
     .enemy = {.baseWaveSize = 1, .waveGrowthInterval = 3}},
    {.name = "Breakwater",
     .goal = GOAL_ASSAULT,
     .waveIntervalSeconds = 20,
     .biome = BIOME_TIDAL,
     .garrison = GARRISON_GATE_SENTRIES,
     .enemy = {.baseWaveSize = 1, .waveGrowthInterval = 5}},
    {.name = "Split ridge",
     .goal = GOAL_ASSAULT,
     .waveIntervalSeconds = 19,
     .biome = BIOME_MESA,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES,
     .enemy = {.baseWaveSize = 2, .secondReinforcementWave = 10, .focusDamagedTargets = true}},
    {.name = "Salt rush",
     .goal = GOAL_HARVEST,
     .targetAmount = 3800,
     .waveIntervalSeconds = 18,
     .biome = BIOME_SALTPAN,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES,
     .enemy = {.baseWaveSize = 2,
               .secondReinforcementWave = 10,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true}},
    {.name = "Crosswind",
     .goal = GOAL_DEFEND,
     .targetAmount = 155,
     .waveIntervalSeconds = 17,
     .biome = BIOME_STEPPE,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES,
     .enemy = {.baseWaveSize = 2,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true}},
    {.name = "Gatehouse",
     .goal = GOAL_ASSAULT,
     .waveIntervalSeconds = 16,
     .biome = BIOME_JUNGLE,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES | GARRISON_GATE_GUARD,
     .enemy = {.baseWaveSize = 2,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true}},
    {.name = "Dry basin",
     .goal = GOAL_HARVEST,
     .targetAmount = 6400,
     .waveIntervalSeconds = 15,
     .biome = BIOME_SCRUB,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES | GARRISON_GATE_GUARD,
     .enemy = {.baseWaveSize = 2,
               .firstReinforcementWave = 3,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true,
               .probesWeakerLane = true}},
    {.name = "Iron tide",
     .goal = GOAL_DEFEND,
     .targetAmount = 165,
     .waveIntervalSeconds = 14,
     .biome = BIOME_GLACIER,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES | GARRISON_GATE_GUARD,
     .enemy = {.baseWaveSize = 2,
               .firstReinforcementWave = 3,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .crawlersCounterSentries = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true,
               .probesWeakerLane = true}},
    {.name = "Pincer",
     .goal = GOAL_ASSAULT,
     .waveIntervalSeconds = 13,
     .biome = BIOME_AUTUMN,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES | GARRISON_GATE_GUARD | GARRISON_CENTER_SENTRY,
     .enemy = {.baseWaveSize = 2,
               .firstReinforcementWave = 3,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .crawlersCounterSentries = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true,
               .pincerLanes = true,
               .probesWeakerLane = true}},
    {.name = "Deep vein",
     .goal = GOAL_HARVEST,
     .targetAmount = 9400,
     .waveIntervalSeconds = 12,
     .biome = BIOME_FUNGAL,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES | GARRISON_GATE_GUARD | GARRISON_CENTER_SENTRY,
     .enemy = {.baseWaveSize = 2,
               .firstReinforcementWave = 3,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .crawlersCounterSentries = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true,
               .pincerLanes = true,
               .probesWeakerLane = true,
               .defendsBase = true}},
    {.name = "Black surge",
     .goal = GOAL_DEFEND,
     .targetAmount = 180,
     .waveIntervalSeconds = 11,
     .biome = BIOME_VOLCANIC,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES | GARRISON_GATE_GUARD | GARRISON_CENTER_SENTRY,
     .enemy = {.baseWaveSize = 2,
               .firstReinforcementWave = 3,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .crawlersCounterSentries = true,
               .lateSecondCrawler = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true,
               .pincerLanes = true,
               .probesWeakerLane = true,
               .defendsBase = true,
               .crawlersHuntSentries = true}},
    {.name = "Last light",
     .goal = GOAL_ASSAULT,
     .waveIntervalSeconds = 10,
     .biome = BIOME_LUNAR,
     .keepBaseOutskirtsOpen = true,
     .garrison = GARRISON_GATE_SENTRIES | GARRISON_GATE_GUARD | GARRISON_CENTER_SENTRY |
                 GARRISON_CITADEL_GUARD,
     .enemy = {.baseWaveSize = 2,
               .firstReinforcementWave = 3,
               .secondReinforcementWave = 10,
               .crawlerEveryOtherWave = true,
               .crawlersCounterSentries = true,
               .lateSecondCrawler = true,
               .focusDamagedTargets = true,
               .assignsTargets = true,
               .sendsRaiders = true,
               .raidersUseLanes = true,
               .pincerLanes = true,
               .probesWeakerLane = true,
               .defendsBase = true,
               .crawlersHuntSentries = true}},
};

enum {
    STARTING_CREDITS = 700,
    PLAYER_CITADEL_X = 3,
    ENEMY_CITADEL_X = 28,
    CITADEL_Y = 10,
    MAP_CENTER_X = 16,
    MAP_CENTER_Y = 10,
    // With keepBaseOutskirtsOpen, ridges stay inside this region.
    RIDGE_LEFT = 9,
    RIDGE_RIGHT = 22,
    RIDGE_TOP = 3,
    RIDGE_BOTTOM = 17,
    // Scattered rocks fill rows outside this band.
    ROCK_FREE_TOP = 3,
    ROCK_FREE_BOTTOM = 16
};

typedef struct {
    unsigned garrison; // The GARRISON_* group this placement belongs to.
    UnitKind kind;
    int x, y;
    bool isGuard;
} Placement;

// Spawned in this order, so entity slots stay stable between runs.
static const Placement garrisonPlacements[] = {
    {GARRISON_GATE_SENTRIES, UNIT_SENTRY, 25, 8, false},
    {GARRISON_GATE_SENTRIES, UNIT_SENTRY, 25, 12, false},
    {GARRISON_GATE_GUARD, UNIT_SKIMMER, 26, 10, true},
    {GARRISON_CENTER_SENTRY, UNIT_SENTRY, 23, 10, false},
    {GARRISON_CITADEL_GUARD, UNIT_CRAWLER, 27, 11, true},
    {GARRISON_CITADEL_GUARD, UNIT_SENTRY, 27, 7, false},
    {GARRISON_CITADEL_GUARD, UNIT_SENTRY, 27, 13, false},
};

static const Placement playerStartingUnits[] = {
    {0, UNIT_DRILL, 4, 11, false},
    {0, UNIT_SKIMMER, 4, 9, false},
    {0, UNIT_SKIMMER, 5, 10, false},
};

// Each operation has its own ridge layout, expressed as distances from the map center.
static bool isRidge(int operation, int x, int y) {
    bool outsideRidgeRegion =
        x < RIDGE_LEFT || x > RIDGE_RIGHT || y < RIDGE_TOP || y > RIDGE_BOTTOM;
    if (operations[operation].keepBaseOutskirtsOpen && outsideRidgeRegion) {
        return false;
    }
    int dx = abs(x - MAP_CENTER_X), dy = abs(y - MAP_CENTER_Y);
    switch (operation) {
    case 0:
        return dx == 4 && dy > 3 && dy < 9;
    case 1:
        return dy == 4 && x > 8 && x < 23 && dx > 1;
    case 2:
        return dx == 5 && dy < 8 && dy != 4;
    case 3:
        return (x == 12 && y < 12) || (x == 20 && y > 8);
    case 4:
        return dx + dy == 6 && dy != 2 && dx != 1;
    case 5:
        return (dy == 3 && dx < 6 && dx != 3) || (dx == 3 && dy <= 1);
    case 6:
        return (dx == 5 && dy < 7 && dy != 3) || (dy == 6 && dx < 4);
    case 7:
        return (dx + dy == 7 && dx > 1 && dy != 4) || dx + dy <= 2;
    case 8:
        return x % 4 == 2 && abs(y - (x % 8 == 2 ? 7 : 13)) < 5;
    case 9:
        return (dx == 4 && dy <= 4) || (dy == 5 && dx <= 2) || dx + dy == 1;
    case 10:
        return (dy == dx && dy > 1) || (dx == 6 && dy < 3);
    case 11:
        return (dx == 6 && dy != 5) || (dy == 3 && dx <= 4 && dx != 2);
    case 12:
        return (dx == 5 && dy != 4) || (dx == 2 && dy > 1 && dy < 6) || dx + dy <= 1;
    default:
        return false;
    }
}

// A deterministic scatter of rocks along the top and bottom edges.
static bool isEdgeRock(int operation, int x, int y) {
    bool edgeRow = y < ROCK_FREE_TOP || y > ROCK_FREE_BOTTOM;
    return edgeRow && (x * 7 + y * 3 + operation) % 13 < 4;
}

// Two L-shaped crystal fields on each side of the map.
static void placeCrystals(Game *game) {
    static const int fieldX[] = {7, 24}, fieldY[] = {5, 15};
    for (int column = 0; column < 2; column++) {
        for (int row = 0; row < 2; row++) {
            int x = fieldX[column], y = fieldY[row];
            game->terrain[y][x] = TERRAIN_CRYSTAL;
            game->terrain[y][x + 1] = TERRAIN_CRYSTAL;
            game->terrain[y + 1][x] = TERRAIN_CRYSTAL;
        }
    }
}

static void placeUnits(Game *game, Team team, const Placement *placements, int count,
                       unsigned groups) {
    for (int i = 0; i < count; i++) {
        const Placement *placement = &placements[i];
        if (placement->garrison && !(groups & placement->garrison)) {
            continue;
        }
        int slot = spawn(game, team, placement->kind, placement->x, placement->y);
        if (slot >= 0) {
            game->entities[slot].isGuard = placement->isGuard;
        }
    }
}

void initGame(Game *game, int operation, Fleet playerFleet) {
    *game = (Game){
        .operation = operation,
        .credits = STARTING_CREDITS,
        .teamFleet = {[TEAM_PLAYER] = playerFleet, [TEAM_ENEMY] = opposingFleet(playerFleet)}};
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (isRidge(operation, x, y) || isEdgeRock(operation, x, y)) {
                game->terrain[y][x] = TERRAIN_OBSTACLE;
            }
        }
    }
    placeCrystals(game);
    // The citadels occupy the reserved slots at the start of the entity table.
    spawn(game, TEAM_PLAYER, UNIT_CITADEL, PLAYER_CITADEL_X, CITADEL_Y);
    spawn(game, TEAM_ENEMY, UNIT_CITADEL, ENEMY_CITADEL_X, CITADEL_Y);
    placeUnits(game, TEAM_PLAYER, playerStartingUnits,
               sizeof playerStartingUnits / sizeof *playerStartingUnits, 0);
    placeUnits(game, TEAM_ENEMY, garrisonPlacements,
               sizeof garrisonPlacements / sizeof *garrisonPlacements,
               operations[operation].garrison);
    updateSight(game);
}

int wavePeriodSeconds(const Game *game) {
    return currentOperation(game)->waveIntervalSeconds;
}

int secondsUntilNextWave(const Game *game) {
    int elapsedSeconds = game->elapsedTicks / TICKS_PER_SECOND;
    return wavePeriodSeconds(game) - (elapsedSeconds % wavePeriodSeconds(game));
}
