#ifndef BRINE_ART_H
#define BRINE_ART_H
#include "game.h"
#include "raylib.h"
#include "view.h"

// Shared interface and artwork colors.
typedef struct {
    Color ink, panel, line, paper, dim, gold, deep, steel, warning;
} Palette;

extern const Palette palette;
extern const Color fleetColor[FLEET_COUNT];

static inline Color teamColor(const Game *game, Team team) {
    return fleetColor[game->teamFleet[team]];
}

// Four shades of one material, lit from the upper left.
typedef struct {
    Color light, top, edge, wall;
} PaintRamp;

extern const PaintRamp ironRamp, amberRamp;

enum { SPRITE_SIZE = 32 };

static inline unsigned artNoise(unsigned x) {
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return x ^ (x >> 16);
}

void drawBox(int x, int y, int width, int height, Color color);
void drawOval(int x, int y, int radiusX, int radiusY, Color color);

// art.c: unit sprites, baked once into an atlas with one row per fleet.
void loadAtlas(void);
void unloadAtlas(void);
void drawSprite(UnitKind kind, Fleet fleet, int centerX, int centerY, int scale);
void drawHull(UnitKind kind, Fleet fleet, int centerX, int centerY, Direction facing);
void drawLayer(RenderTexture2D layer, int x, int y);

// terrain.c
const char *biomeName(Biome biome);
Color mapColor(Biome biome, Terrain terrain);
void drawTerrain(const Game *game);

// crystals.c
void loadCrystalLight(void);
void unloadCrystalLight(void);
void drawDeposit(int left, int top, unsigned seed);
void drawCrystalGlow(const Game *game, int top);

// vista.c
void drawVista(void);
#endif
