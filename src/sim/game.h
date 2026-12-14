#ifndef BRINE_GAME_H
#define BRINE_GAME_H
#include <stdbool.h>

// Public simulation API. The client and tests use this header only.

enum {
    MAP_WIDTH = 32,  // width in tiles
    MAP_HEIGHT = 20, // height in tiles
    TICKS_PER_SECOND = 30,
    MAX_ENTITIES = 128,  // ???
    OPERATION_COUNT = 13 // ???
};

// Teams enum
typedef enum { TEAM_PLAYER, TEAM_ENEMY, TEAM_COUNT } Team;

// Fleet enum
// the two teams Tideline or Cinder
typedef enum { FLEET_TIDELINE, FLEET_CINDER, FLEET_COUNT } Fleet;

// The opponent always flies the other fleet.
static inline Fleet opposingFleet(Fleet fleet) {
    return fleet == FLEET_TIDELINE ? FLEET_CINDER : FLEET_TIDELINE;
}

// Ordered from least to most visible, so fog rendering can compare levels.
typedef enum { SIGHT_UNKNOWN, SIGHT_EXPLORED, SIGHT_VISIBLE } Sight;

typedef enum { TERRAIN_OPEN, TERRAIN_OBSTACLE, TERRAIN_CRYSTAL } Terrain;

// different types of units
typedef enum {
    UNIT_NONE = -1,
    UNIT_CITADEL,
    UNIT_FOUNDRY,
    UNIT_SENTRY,
    UNIT_DRILL,
    UNIT_SKIMMER,
    UNIT_CRAWLER,
    UNIT_KIND_COUNT
} UnitKind;

// Use these predicates rather than comparing kind values.
static inline bool isStructure(UnitKind kind) {
    return kind == UNIT_CITADEL || kind == UNIT_FOUNDRY || kind == UNIT_SENTRY;
}

static inline bool isArmyUnit(UnitKind kind) {
    return kind == UNIT_SKIMMER || kind == UNIT_CRAWLER;
}

typedef enum { DIRECTION_UP, DIRECTION_RIGHT, DIRECTION_DOWN, DIRECTION_LEFT } Direction;

typedef enum { LANE_NONE, LANE_NORTH, LANE_SOUTH } Lane;

typedef enum { GOAL_HARVEST, GOAL_DEFEND, GOAL_ASSAULT } Goal;

typedef enum { RESULT_PLAYING, RESULT_VICTORY, RESULT_DEFEAT } Result;

typedef enum {
    BIOME_MEADOW,
    BIOME_TAIGA,
    BIOME_TIDAL,
    BIOME_MESA,
    BIOME_SALTPAN,
    BIOME_STEPPE,
    BIOME_JUNGLE,
    BIOME_SCRUB,
    BIOME_GLACIER,
    BIOME_AUTUMN,
    BIOME_FUNGAL,
    BIOME_VOLCANIC,
    BIOME_LUNAR,
    BIOME_COUNT
} Biome;

// Enemy units that hold positions at the rival base from the start of an operation.
enum {
    GARRISON_GATE_SENTRIES = 1 << 0, // Two sentries in front of the rival citadel.
    GARRISON_GATE_GUARD = 1 << 1,    // A skimmer that defends the gate.
    GARRISON_CENTER_SENTRY = 1 << 2, // A sentry on the central approach.
    GARRISON_CITADEL_GUARD = 1 << 3  // A guard crawler and two sentries beside the citadel.
};

// How the opponent fights. Each operation switches on more of these.
typedef struct {
    // Wave size = baseWaveSize + wave / waveGrowthInterval (when nonzero),
    // plus one unit once each nonzero reinforcement wave number is reached.
    int baseWaveSize, waveGrowthInterval, firstReinforcementWave, secondReinforcementWave;
    bool crawlerEveryOtherWave;   // Lead every even wave with a crawler.
    bool crawlersCounterSentries; // Lead with a crawler once the player has three sentries.
    bool lateSecondCrawler;       // Late waves add a second crawler.
    bool focusDamagedTargets;     // Prefer weakened targets in range over the nearest.
    bool assignsTargets;          // Army units pick targets beyond their weapon range.
    bool sendsRaiders;            // The last unit of each wave hunts drills.
    bool raidersUseLanes;         // Raiders approach along a northern or southern lane.
    bool pincerLanes;             // A second unit takes the opposite lane.
    bool probesWeakerLane;        // Raiders choose the lane with less player cover.
    bool defendsBase;             // Units near the rival base turn on attacking units.
    bool crawlersHuntSentries;    // Crawlers prefer nearby sentries.
} EnemyTactics;

typedef struct {
    const char *name;
    Goal goal;
    int targetAmount; // Credits to harvest or seconds to survive. Unused for assaults.
    int waveIntervalSeconds;
    Biome biome;
    bool keepBaseOutskirtsOpen; // Ridges stay inside the central region.
    unsigned garrison;          // GARRISON_* flags.
    EnemyTactics enemy;
} Operation;

extern const Operation operations[OPERATION_COUNT];

// Fixed entity slots for the two citadels.
enum { PLAYER_CITADEL_SLOT = 0, ENEMY_CITADEL_SLOT = 1 };

typedef struct {
    const char *name, *description;
    int cost, hp, buildSeconds, ticksPerTile, range, damage, reloadTicks, sightRadius;
} UnitStats;

extern const UnitStats unitStats[UNIT_KIND_COUNT];

typedef struct {
    int x, y, previousX, previousY; // Current and previous tile for movement interpolation.
    Team team;
    UnitKind kind;
    int hp, maxHp;
    // Remaining simulation ticks for each activity. Zero when inactive.
    int movementTicks, reloadTicks, constructionTicks, trainingTicks;
    UnitKind trainingKind;         // Meaningful only while trainingTicks is positive.
    int goalX, goalY, targetIndex; // Destination and optional target slot (-1 for none).
    int blockedSteps;              // Consecutive failed attempts to step toward the goal.
    int cargo;
    int flashTicks, beamX, beamY; // Remaining weapon flash ticks and the beam's end tile.
    Direction facing;
    Lane lane; // Enemy lane assignment, LANE_NONE once the unit has arrived.
    bool hasOrder, selected, isRaider, isGuard;
} Entity;

typedef struct {
    int operation, credits, harvestedCredits, elapsedTicks, wave;
    Result result;
    Fleet teamFleet[TEAM_COUNT];
    // Bit masks indexed by unit kind, cleared at the start of each tick.
    unsigned movingKinds, firingKinds;
    unsigned char sight[MAP_HEIGHT][MAP_WIDTH];   // Sight values.
    unsigned char terrain[MAP_HEIGHT][MAP_WIDTH]; // Terrain values.
    Entity entities[MAX_ENTITIES];
} Game;

void initGame(Game *game, int operation, Fleet playerFleet);
void tick(Game *game);
void updateSight(Game *game);
int entityAt(const Game *game, int x, int y);
// Places a new entity in the first free slot. Returns the slot, or -1 when full.
int spawn(Game *game, Team team, UnitKind kind, int x, int y);

static inline bool isUnderConstruction(const Entity *entity) {
    return entity->constructionTicks > 0;
}

typedef struct {
    bool allowed[MAP_HEIGHT][MAP_WIDTH];
} BuildArea;

void findBuildArea(const Game *game, UnitKind kind, BuildArea *area);
bool canBuild(const Game *game, UnitKind kind, int x, int y);
bool build(Game *game, UnitKind kind, int x, int y);
int secondsUntilNextWave(const Game *game);

typedef struct {
    // Earliest completion of each kind being built or trained, zero if none.
    int remainingTicks[UNIT_KIND_COUNT];
    // First idle producer for each trainable kind, -1 if unavailable.
    int producer[UNIT_KIND_COUNT];
    bool hasFoundry; // Includes foundries still under construction.
} Production;

Production productionStatus(const Game *game);
bool train(Game *game, UnitKind kind);
// Credits returned for scrapping a player foundry or sentry, or zero if the slot cannot be
// scrapped. Covers the full cost while under construction, otherwise half, plus any training.
int scrapRefund(const Game *game, int index);
// Removes a scrappable structure, refunding its credits. Returns false if nothing was scrapped.
bool scrap(Game *game, int index);
void order(Game *game, int unitIndex, int x, int y);
#endif
