#ifndef BRINE_SIM_INTERNAL_H
#define BRINE_SIM_INTERNAL_H
#include "game.h"

// Shared simulation helpers. Client code uses game.h only.

static inline const Operation *currentOperation(const Game *game) {
    return &operations[game->operation];
}

static inline const EnemyTactics *enemyTactics(const Game *game) {
    return &currentOperation(game)->enemy;
}

static inline const Entity *getCitadel(const Game *game, Team team) {
    return &game->entities[team == TEAM_PLAYER ? PLAYER_CITADEL_SLOT : ENEMY_CITADEL_SLOT];
}

static inline bool isAlive(const Entity *entity) {
    return entity->hp > 0;
}

// Enemy flanking lanes run along these rows, north and south of the central approach.
enum { NORTH_LANE_ROW = 5, SOUTH_LANE_ROW = 15 };

static inline int laneRow(Lane lane) {
    return lane == LANE_NORTH ? NORTH_LANE_ROW : SOUTH_LANE_ROW;
}

static inline Lane oppositeLane(Lane lane) {
    return lane == LANE_NORTH ? LANE_SOUTH : LANE_NORTH;
}

bool inBounds(int x, int y);
int manhattanDistance(const Entity *entity, int x, int y);
int spawnNearby(Game *game, const Entity *producer, UnitKind kind);

// campaign.c
int wavePeriodSeconds(const Game *game);

// combat.c
void updateCombat(Game *game, Entity *entity);

// economy.c
void updateProduction(Game *game, Entity *entity);
void updateDrill(Game *game, Entity *entity);

// navigation.c
// Step toward a tile until within reach of it. Returns false when the unit cannot step.
bool stepToward(Game *game, Entity *unit, int x, int y, int reach);
bool isBesideCrystal(const Game *game, int x, int y);
// Step toward the nearest crystal. Returns false when already beside one or none is reachable.
bool stepTowardCrystal(Game *game, Entity *unit);

// ai.c
void spawnWave(Game *game);
void chooseEnemyTarget(Game *game, Entity *entity);
#endif
