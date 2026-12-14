#include "game.h"
#include "suites.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Game game;

static void advanceSeconds(int seconds) {
    for (int i = 0; i < seconds * TICKS_PER_SECOND; i++) {
        tick(&game);
    }
}

static int manhattanDistanceForTest(const Entity *entity, int x, int y) {
    return abs(entity->x - x) + abs(entity->y - y);
}

static int countUnits(Team team, UnitKind kind) {
    int total = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game.entities[i];
        total += entity->hp > 0 && entity->team == team && entity->kind == kind;
    }
    return total;
}

static void orderArmyTo(int x, int y) {
    for (int i = 0; i < MAX_ENTITIES; i++) {
        if (isArmyUnit(game.entities[i].kind)) {
            order(&game, i, x, y);
        }
    }
}

static const Entity *enemyCitadel(void) {
    return &game.entities[ENEMY_CITADEL_SLOT];
}

static void assertEntitiesStartOnOpenGround(void) {
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game.entities[i];
        if (entity->hp) {
            assert(game.terrain[entity->y][entity->x] == TERRAIN_OPEN);
            assert(entityAt(&game, entity->x, entity->y) == i);
        }
    }
}

static void openingWavesAndHarvest(void) {
    for (int operation = 0; operation < 3; operation++) {
        for (Fleet fleet = 0; fleet < FLEET_COUNT; fleet++) {
            initGame(&game, operation, fleet);
            assert(game.result == RESULT_PLAYING);
            assert(game.teamFleet[TEAM_PLAYER] == fleet && game.operation == operation);
            assert(countUnits(TEAM_PLAYER, UNIT_CITADEL) == 1);
            assert(countUnits(TEAM_ENEMY, UNIT_CITADEL) == 1);
            assert(countUnits(TEAM_PLAYER, UNIT_DRILL) == 1);
            assertEntitiesStartOnOpenGround();
            int startingCredits = game.credits;
            int firstWave = operations[operation].waveIntervalSeconds;
            assert(secondsUntilNextWave(&game) == firstWave);
            advanceSeconds(firstWave);
            assert(secondsUntilNextWave(&game) == firstWave);
            assert(countUnits(TEAM_ENEMY, UNIT_SKIMMER) == 1);
            advanceSeconds(25 - firstWave);
            assert(game.credits > startingCredits);
            assert(game.harvestedCredits == game.credits - startingCredits);
            assert(game.wave >= 1);
        }
    }
}

static void cinderHullsAreStronger(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    int tidelineHull = game.entities[PLAYER_CITADEL_SLOT].hp;
    initGame(&game, 0, FLEET_CINDER);
    assert(game.entities[PLAYER_CITADEL_SLOT].hp > tidelineHull);
}

static void buildingAndTraining(void) {
    initGame(&game, 2, FLEET_TIDELINE);
    int startingCredits = game.credits;
    assert(productionStatus(&game).producer[UNIT_CRAWLER] < 0);
    assert(productionStatus(&game).producer[UNIT_DRILL] == PLAYER_CITADEL_SLOT);
    assert(!train(&game, UNIT_CRAWLER));
    assert(!build(&game, UNIT_FOUNDRY, 3, 10));  // Occupied by the citadel.
    assert(!build(&game, UNIT_FOUNDRY, 27, 10)); // Out of range and unexplored.
    assert(!build(&game, UNIT_FOUNDRY, -1, 0));
    assert(!build(&game, UNIT_CRAWLER, 2, 9)); // Units are trained, not placed.
    assert(game.credits == startingCredits);
    assert(build(&game, UNIT_FOUNDRY, 2, 9));
    assert(game.credits == startingCredits - unitStats[UNIT_FOUNDRY].cost);
    assert(!train(&game, UNIT_CRAWLER)); // Still under construction.
    advanceSeconds(7);
    assert(productionStatus(&game).producer[UNIT_CRAWLER] == entityAt(&game, 2, 9));
    assert(train(&game, UNIT_CRAWLER));
    assert(!train(&game, UNIT_SKIMMER)); // The only foundry is busy.
    assert(productionStatus(&game).producer[UNIT_SKIMMER] < 0);
    advanceSeconds(10);
    assert(countUnits(TEAM_PLAYER, UNIT_CRAWLER) == 1);
    game.credits = 0;
    assert(!train(&game, UNIT_DRILL));
    assert(!build(&game, UNIT_SENTRY, 2, 8));
}

static void navigationAvoidsObstacles(void) {
    initGame(&game, 2, FLEET_TIDELINE);
    int skimmer = entityAt(&game, 4, 9);
    assert(skimmer >= 0 && game.entities[skimmer].kind == UNIT_SKIMMER);
    game.terrain[9][6] = TERRAIN_OBSTACLE;
    order(&game, skimmer, 8, 9);
    advanceSeconds(5);
    assert(game.entities[skimmer].x == 8 && game.entities[skimmer].y == 9);
    order(&game, skimmer, 6, 9); // Visible obstacles reject orders.
    advanceSeconds(2);
    assert(game.entities[skimmer].x == 8 && game.entities[skimmer].y == 9);
}

static void victoryAndDefeatConditions(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    advanceSeconds(110);
    assert(game.result == RESULT_VICTORY && game.harvestedCredits >= 600);

    initGame(&game, 1, FLEET_CINDER);
    game.elapsedTicks = 150 * TICKS_PER_SECOND - 1;
    tick(&game);
    assert(game.result == RESULT_VICTORY);

    initGame(&game, 2, FLEET_TIDELINE);
    game.entities[ENEMY_CITADEL_SLOT].hp = 1;
    order(&game, entityAt(&game, 4, 9), enemyCitadel()->x, enemyCitadel()->y);
    advanceSeconds(25);
    assert(game.result == RESULT_VICTORY && enemyCitadel()->hp <= 0);

    initGame(&game, 2, FLEET_CINDER);
    advanceSeconds(500);
    assert(game.result == RESULT_DEFEAT && game.entities[PLAYER_CITADEL_SLOT].hp <= 0);
    int finalTicks = game.elapsedTicks;
    tick(&game);
    assert(game.elapsedTicks == finalTicks); // A finished game stops advancing.
}

static void scriptedPlayWinsEarlyOperations(void) {
    for (Fleet fleet = 0; fleet < FLEET_COUNT; fleet++) {
        initGame(&game, 1, fleet);
        assert(build(&game, UNIT_SENTRY, 7, 10));
        assert(build(&game, UNIT_SENTRY, 6, 9));
        assert(build(&game, UNIT_SENTRY, 6, 11));
        advanceSeconds(60);
        assert(build(&game, UNIT_SENTRY, 5, 12));
        assert(build(&game, UNIT_SENTRY, 5, 8));
        advanceSeconds(90);
        assert(game.result == RESULT_VICTORY);

        initGame(&game, 2, fleet);
        assert(build(&game, UNIT_FOUNDRY, 4, 8));
        advanceSeconds(6);
        for (int crawlers = 0; crawlers < 5; crawlers++) {
            for (int waited = 0; waited < 30 && game.credits < unitStats[UNIT_CRAWLER].cost;
                 waited++) {
                advanceSeconds(1);
            }
            assert(train(&game, UNIT_CRAWLER));
            advanceSeconds(8);
        }
        orderArmyTo(enemyCitadel()->x, enemyCitadel()->y);
        advanceSeconds(60);
        assert(game.result == RESULT_VICTORY);
    }
}

static void laterOperationsHaveDistinctMapsAndFasterWaves(void) {
    for (int operation = 3; operation < OPERATION_COUNT; operation++) {
        for (Fleet fleet = 0; fleet < FLEET_COUNT; fleet++) {
            initGame(&game, operation, fleet);
            for (int earlier = 0; earlier < operation; earlier++) {
                Game previous;
                initGame(&previous, earlier, fleet);
                assert(memcmp(game.terrain, previous.terrain, sizeof game.terrain));
            }
            int firstWave = secondsUntilNextWave(&game);
            assert(firstWave < operations[operation - 1].waveIntervalSeconds);
            assertEntitiesStartOnOpenGround();
            advanceSeconds(firstWave);
            assert(game.wave == 1);
            assert(countUnits(TEAM_ENEMY, UNIT_SKIMMER) >= 1);
            assert(game.harvestedCredits > 0);
            advanceSeconds(360);
            assert(game.result == RESULT_DEFEAT); // An idle player cannot hold out.
        }
    }
}

// Play using legal purchases and orders. Defend the crystal routes, then
// place forward foundries and send crawlers in groups on assault maps.
static void scriptedPlayWinsLaterOperations(void) {
    static const int sentrySites[][2] = {{6, 10}, {6, 8},  {6, 12}, {7, 7},  {7, 13},
                                         {5, 8},  {5, 12}, {5, 9},  {5, 11}, {8, 9},
                                         {8, 11}, {6, 7},  {6, 13}, {4, 7},  {4, 13}};
    const int siteCount = sizeof sentrySites / sizeof *sentrySites;
    for (int operation = 3; operation < OPERATION_COUNT; operation++) {
        for (Fleet fleet = 0; fleet < FLEET_COUNT; fleet++) {
            initGame(&game, operation, fleet);
            bool assault = operations[operation].goal == GOAL_ASSAULT;
            for (int second = 0; second < 300 && game.result == RESULT_PLAYING; second++) {
                if (countUnits(TEAM_PLAYER, UNIT_DRILL) < 6) {
                    train(&game, UNIT_DRILL);
                }
                if (countUnits(TEAM_PLAYER, UNIT_SENTRY) < (assault ? 4 : siteCount)) {
                    for (int site = 0; site < siteCount; site++) {
                        if (build(&game, UNIT_SENTRY, sentrySites[site][0], sentrySites[site][1])) {
                            break;
                        }
                    }
                } else if (assault) {
                    int foundries = countUnits(TEAM_PLAYER, UNIT_FOUNDRY);
                    if (foundries == 0) {
                        build(&game, UNIT_FOUNDRY, 8, 8);
                    }
                    if (foundries == 1) {
                        build(&game, UNIT_FOUNDRY, 8, 12);
                    }
                    train(&game, UNIT_CRAWLER);
                }
                if (countUnits(TEAM_PLAYER, UNIT_CRAWLER) >= 11) {
                    orderArmyTo(enemyCitadel()->x, enemyCitadel()->y);
                }
                advanceSeconds(1);
            }
            assert(game.result == RESULT_VICTORY);
        }
    }
}

static void raidersUseOppositeLanes(void) {
    initGame(&game, 9, FLEET_TIDELINE);
    assert(build(&game, UNIT_SENTRY, 5, 7)); // Northern cover sends the raider south.
    advanceSeconds(secondsUntilNextWave(&game));
    int lanes = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game.entities[i];
        if (entity->team == TEAM_ENEMY && entity->lane != LANE_NONE) {
            assert(entity->lane == (entity->isRaider ? LANE_SOUTH : LANE_NORTH));
            lanes++;
        }
    }
    assert(lanes == 2);
}

static void raidersTargetDrills(void) {
    initGame(&game, 4, FLEET_TIDELINE);
    int drill = entityAt(&game, 4, 11);
    advanceSeconds(secondsUntilNextWave(&game));
    int raiders = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        if (game.entities[i].isRaider) {
            assert(game.entities[i].targetIndex == drill);
            raiders++;
        }
    }
    assert(raiders == 1);
}

static void fogLimitsTargeting(void) {
    initGame(&game, 2, FLEET_TIDELINE);
    assert(game.sight[10][3] == SIGHT_VISIBLE && game.sight[10][28] == SIGHT_UNKNOWN);
    assert(!canBuild(&game, UNIT_FOUNDRY, 28, 10));
    int skimmer = entityAt(&game, 4, 9);
    game.entities[skimmer].x = 21;
    updateSight(&game);
    assert(game.sight[9][21] == SIGHT_VISIBLE && game.sight[8][25] == SIGHT_VISIBLE);
    order(&game, skimmer, 25, 8);
    assert(game.entities[skimmer].targetIndex == entityAt(&game, 25, 8));
    game.entities[skimmer].x = 4;
    updateSight(&game);
    assert(game.sight[8][25] == SIGHT_EXPLORED);
    order(&game, skimmer, 25, 8); // The sentry is no longer in sight.
    assert(game.entities[skimmer].targetIndex == -1);
    initGame(&game, 0, FLEET_TIDELINE);
    assert(game.sight[8][25] == SIGHT_UNKNOWN);
}

static void operationsHaveUniqueBiomesAndFleetIndependentMaps(void) {
    bool used[BIOME_COUNT] = {false};
    for (int i = 0; i < OPERATION_COUNT; i++) {
        Biome biome = operations[i].biome;
        assert(biome < BIOME_COUNT && !used[biome]);
        used[biome] = true;
        Game tideline, cinder;
        initGame(&tideline, i, FLEET_TIDELINE);
        initGame(&cinder, i, FLEET_CINDER);
        assert(!memcmp(tideline.terrain, cinder.terrain, sizeof tideline.terrain));
    }
}

static void constructionDuringTraining(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    assert(train(&game, UNIT_DRILL));
    assert(canBuild(&game, UNIT_FOUNDRY, 6, 10)); // A training citadel still extends the base.
    assert(build(&game, UNIT_FOUNDRY, 6, 10));
    game.credits = 1000;
    assert(!canBuild(&game, UNIT_SENTRY, 9, 10)); // Unfinished buildings do not.
    advanceSeconds(6);
    assert(train(&game, UNIT_CRAWLER));
    assert(canBuild(&game, UNIT_SENTRY, 9, 10));
    BuildArea area;
    findBuildArea(&game, UNIT_SENTRY, &area);
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            assert(area.allowed[y][x] == canBuild(&game, UNIT_SENTRY, x, y));
        }
    }
}

// A unit boxed in for a moment keeps its order and moves on once the way clears.
static void blockedUnitKeepsItsOrder(void) {
    initGame(&game, 2, FLEET_TIDELINE);
    int skimmer = entityAt(&game, 5, 10);
    int blockers[] = {spawn(&game, TEAM_PLAYER, UNIT_SENTRY, 6, 10),
                      spawn(&game, TEAM_PLAYER, UNIT_SENTRY, 5, 11),
                      spawn(&game, TEAM_PLAYER, UNIT_SENTRY, 5, 9),
                      spawn(&game, TEAM_PLAYER, UNIT_SENTRY, 4, 10)};
    order(&game, skimmer, 12, 10);
    tick(&game);
    assert(game.entities[skimmer].x == 5 && game.entities[skimmer].y == 10);
    for (int i = 0; i < 4; i++) {
        game.entities[blockers[i]].hp = 0;
    }
    advanceSeconds(10);
    assert(game.entities[skimmer].x == 12 && game.entities[skimmer].y == 10);
}

// A unit that can never get closer gives up, so drills return to harvesting.
static void unreachableOrderIsDropped(void) {
    initGame(&game, 2, FLEET_TIDELINE);
    int skimmer = entityAt(&game, 5, 10);
    game.terrain[10][6] = game.terrain[11][5] = game.terrain[9][5] = TERRAIN_OBSTACLE;
    game.entities[PLAYER_CITADEL_SLOT].x = 4;
    game.entities[PLAYER_CITADEL_SLOT].y = 10; // Seals the last exit.
    order(&game, skimmer, 12, 10);
    advanceSeconds(10);
    assert(!game.entities[skimmer].hasOrder);
}

static void hullNeverDropsBelowZero(void) {
    initGame(&game, 2, FLEET_CINDER);
    advanceSeconds(500);
    assert(game.result == RESULT_DEFEAT);
    for (int i = 0; i < MAX_ENTITIES; i++) {
        assert(game.entities[i].hp >= 0);
    }
}

// Drills and raiders use the citadel's position rather than fixed coordinates.
static void drillsDeliverToTheCitadel(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    Entity *home = &game.entities[PLAYER_CITADEL_SLOT];
    home->x = 10; // Well away from the starting position at (3, 10).
    home->y = 10;
    const Entity *drill = &game.entities[entityAt(&game, 4, 11)];
    game.entities[entityAt(&game, 4, 11)].cargo = 100;
    int credits = game.credits;
    for (int ticks = 0; ticks < 10 * TICKS_PER_SECOND && game.credits == credits; ticks++) {
        tick(&game);
    }
    assert(game.credits == credits + 100);
    assert(manhattanDistanceForTest(drill, home->x, home->y) == 1);
}

static void surroundCitadel(UnitKind kind) {
    Entity *home = &game.entities[PLAYER_CITADEL_SLOT];
    home->x = 10;
    home->y = 10;
    int besideX[] = {11, 9, 10, 10}, besideY[] = {10, 10, 9, 11};
    for (int i = 0; i < 4; i++) {
        assert(game.terrain[besideY[i]][besideX[i]] == TERRAIN_OPEN);
        assert(entityAt(&game, besideX[i], besideY[i]) < 0);
        assert(spawn(&game, TEAM_PLAYER, kind, besideX[i], besideY[i]) >= 0);
    }
}

static bool deliversWithin(int seconds) {
    int harvested = game.harvestedCredits;
    for (int ticks = 0; ticks < seconds * TICKS_PER_SECOND; ticks++) {
        tick(&game);
        if (game.harvestedCredits > harvested) {
            return true;
        }
    }
    return false;
}

// As with mining workers, harvesting drills pass through friendly units.
static void drillsPassThroughFriendlyUnits(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    surroundCitadel(UNIT_SKIMMER);
    game.entities[entityAt(&game, 4, 11)].cargo = 100;
    assert(deliversWithin(10));
}

// Buildings wall the citadel off completely until one is scrapped.
static void wallingTheCitadelStopsDeliveryUntilScrapped(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    surroundCitadel(UNIT_SENTRY);
    game.entities[entityAt(&game, 4, 11)].cargo = 100;
    assert(!deliversWithin(10));
    assert(scrap(&game, entityAt(&game, 11, 10)));
    assert(deliversWithin(10));
}

// An idle friendly unit steps aside, or swaps places in a corridor.
static void idleUnitsMakeWay(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    for (int y = 3; y <= 7; y++) {
        for (int x = 8; x <= 23; x++) {
            assert(entityAt(&game, x, y) < 0);
            game.terrain[y][x] = y == 5 || x < 10 || x > 21 ? TERRAIN_OPEN : TERRAIN_OBSTACLE;
        }
    }
    int mover = spawn(&game, TEAM_PLAYER, UNIT_SKIMMER, 9, 5);
    int blocker = spawn(&game, TEAM_PLAYER, UNIT_SKIMMER, 15, 5);
    order(&game, mover, 22, 5);
    advanceSeconds(10);
    assert(game.entities[mover].x == 22 && game.entities[mover].y == 5);
    assert(game.entities[blocker].y == 5 && game.entities[blocker].x < 15);
}

static bool findSite(UnitKind kind, int *siteX, int *siteY) {
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (canBuild(&game, kind, x, y)) {
                *siteX = x;
                *siteY = y;
                return true;
            }
        }
    }
    return false;
}

// Scrapping clears the tile and refunds credits: everything while under
// construction, half once finished, plus any unit still in training.
static void scrappingStructuresRefundsCredits(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    game.credits = 2000;
    assert(!scrap(&game, PLAYER_CITADEL_SLOT) && scrapRefund(&game, PLAYER_CITADEL_SLOT) == 0);
    assert(!scrap(&game, ENEMY_CITADEL_SLOT));
    assert(!scrap(&game, entityAt(&game, 4, 11))); // Units cannot be scrapped.

    int x, y;
    assert(findSite(UNIT_SENTRY, &x, &y) && build(&game, UNIT_SENTRY, x, y));
    int sentry = entityAt(&game, x, y);
    assert(scrapRefund(&game, sentry) == unitStats[UNIT_SENTRY].cost);
    assert(scrap(&game, sentry));
    assert(game.credits == 2000 && entityAt(&game, x, y) < 0);
    assert(!scrap(&game, sentry)); // Already gone.

    assert(build(&game, UNIT_SENTRY, x, y));
    sentry = entityAt(&game, x, y);
    game.entities[sentry].selected = true;
    advanceSeconds(unitStats[UNIT_SENTRY].buildSeconds + 1);
    int credits = game.credits;
    assert(scrapRefund(&game, sentry) == unitStats[UNIT_SENTRY].cost / 2);
    assert(scrap(&game, sentry));
    assert(game.credits == credits + unitStats[UNIT_SENTRY].cost / 2);
    assert(!game.entities[sentry].selected);

    int enemySentry = spawn(&game, TEAM_ENEMY, UNIT_SENTRY, 20, 3);
    assert(!scrap(&game, enemySentry));

    assert(findSite(UNIT_FOUNDRY, &x, &y) && build(&game, UNIT_FOUNDRY, x, y));
    int foundry = entityAt(&game, x, y);
    advanceSeconds(unitStats[UNIT_FOUNDRY].buildSeconds + 1);
    assert(train(&game, UNIT_CRAWLER));
    credits = game.credits;
    int refund = unitStats[UNIT_FOUNDRY].cost / 2 + unitStats[UNIT_CRAWLER].cost;
    assert(scrapRefund(&game, foundry) == refund);
    assert(scrap(&game, foundry));
    assert(game.credits == credits + refund);
    assert(productionStatus(&game).remainingTicks[UNIT_CRAWLER] == 0);
}

static void recycledSlotsFaceForward(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    int slot = spawn(&game, TEAM_ENEMY, UNIT_SKIMMER, 20, 10);
    game.entities[slot].facing = DIRECTION_UP;
    game.entities[slot].hp = 0;
    assert(spawn(&game, TEAM_PLAYER, UNIT_SKIMMER, 10, 10) == slot);
    assert(game.entities[slot].facing == DIRECTION_RIGHT);
}

static void unitsFaceTheirTarget(void) {
    initGame(&game, 2, FLEET_TIDELINE);
    int skimmer = entityAt(&game, 4, 9);
    game.entities[skimmer].x = 22; // Sentry at (25, 8) is in range to the east.
    game.entities[skimmer].y = 8;
    tick(&game);
    assert(game.entities[skimmer].flashTicks);
    assert(game.entities[skimmer].facing == DIRECTION_RIGHT);
}

static void productionStatusTracksQueues(void) {
    game = (Game){.credits = 10000};
    game.entities[0] = (Entity){.hp = 1, .kind = UNIT_CITADEL};
    game.entities[1] = (Entity){.hp = 1, .kind = UNIT_FOUNDRY, .team = TEAM_ENEMY};
    game.entities[2] = (Entity){.hp = 0, .kind = UNIT_FOUNDRY};
    Production status = productionStatus(&game);
    assert(!status.hasFoundry);
    assert(status.producer[UNIT_CRAWLER] < 0);
    assert(status.producer[UNIT_DRILL] == 0);

    game.entities[3] = (Entity){.hp = 1, .kind = UNIT_FOUNDRY, .constructionTicks = 10};
    status = productionStatus(&game);
    assert(status.hasFoundry);
    assert(status.remainingTicks[UNIT_FOUNDRY] == 10);
    assert(status.producer[UNIT_CRAWLER] < 0);

    game.entities[3].constructionTicks = 0;
    game.entities[4] = game.entities[3];
    assert(train(&game, UNIT_CRAWLER)); // Uses the first idle foundry, slot 3.
    game.entities[3].trainingTicks = 7;
    status = productionStatus(&game);
    assert(status.producer[UNIT_SKIMMER] == 4 && status.producer[UNIT_CRAWLER] == 4);
    assert(train(&game, UNIT_CRAWLER));
    status = productionStatus(&game);
    assert(status.remainingTicks[UNIT_CRAWLER] == 7);
    assert(status.producer[UNIT_SKIMMER] < 0);
}

void testSimulation(void) {
    productionStatusTracksQueues();
    constructionDuringTraining();
    operationsHaveUniqueBiomesAndFleetIndependentMaps();
    fogLimitsTargeting();
    scriptedPlayWinsLaterOperations();
    raidersUseOppositeLanes();
    raidersTargetDrills();
    laterOperationsHaveDistinctMapsAndFasterWaves();
    openingWavesAndHarvest();
    cinderHullsAreStronger();
    buildingAndTraining();
    navigationAvoidsObstacles();
    victoryAndDefeatConditions();
    scriptedPlayWinsEarlyOperations();
    blockedUnitKeepsItsOrder();
    unreachableOrderIsDropped();
    hullNeverDropsBelowZero();
    drillsDeliverToTheCitadel();
    drillsPassThroughFriendlyUnits();
    wallingTheCitadelStopsDeliveryUntilScrapped();
    idleUnitsMakeWay();
    scrappingStructuresRefundsCredits();
    recycledSlotsFaceForward();
    unitsFaceTheirTarget();
}

int main(void) {
    testSimulation();
    testView();
    testAudio();
    testTelemetry();
    puts("All simulation, camera, audio and telemetry tests passed.");
}
