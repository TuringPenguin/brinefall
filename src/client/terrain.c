#include "art.h"
#include "raymath.h"
#include <math.h>
#include <stdlib.h>

// Each environment uses its own range of ground tones and obstacle materials.
// Colors are packed as 0xRRGGBB. The radar and briefing use the same palette.
typedef struct {
    const char *name;
    unsigned low, high, shadow, surface, highlight;
} Landscape;

static const Landscape landscapes[BIOME_COUNT] = {
    [BIOME_MEADOW] = {"Meadow", 0x638547, 0x9fb65c, 0x243f39, 0x37734a, 0x88bd54},
    [BIOME_TAIGA] = {"Taiga", 0x7298a2, 0xc3d4d5, 0x213a50, 0x36645e, 0xe4f8ee},
    [BIOME_TIDAL] = {"Tide pools", 0x34788a, 0x74bba9, 0x203653, 0x985058, 0xff9568},
    [BIOME_MESA] = {"Red mesa", 0xb3684b, 0xe5a469, 0x492f3b, 0x985144, 0xf79457},
    [BIOME_SALTPAN] = {"Salt flats", 0x94afae, 0xece1c5, 0x44576e, 0x98bbcf, 0xfffce0},
    [BIOME_STEPPE] = {"Steppe", 0x988041, 0xd2b55d, 0x4b3e34, 0x75624c, 0xb7a269},
    [BIOME_JUNGLE] = {"Rainforest", 0x316154, 0x6e9860, 0x152c38, 0x21624a, 0x7dc746},
    [BIOME_SCRUB] = {"Scrubland", 0x9f6254, 0xcd9260, 0x3c3731, 0x448062, 0xa2bd68},
    [BIOME_GLACIER] = {"Glacier", 0x6099c3, 0xb9e3ec, 0x243e6e, 0x488dc1, 0xe2ffff},
    [BIOME_AUTUMN] = {"Woodland", 0x886041, 0xbc9950, 0x502d39, 0xaf4932, 0xffb033},
    [BIOME_FUNGAL] = {"Sporewood", 0x3b3b60, 0x65567e, 0x231f41, 0xb54b79, 0xffb692},
    [BIOME_VOLCANIC] = {"Lava field", 0x393343, 0x655461, 0x191727, 0x443b4a, 0xff782e},
    [BIOME_LUNAR] = {"Moonscape", 0x59617d, 0x9695a6, 0x26283e, 0x545270, 0xb8b2c6},
};

static const Color crystalColor = {201, 132, 255, 255};
static const Color barkColor = {150, 98, 60, 255};

static Color rgb(unsigned value) {
    return GetColor((value << 8) | 255u);
}

const char *biomeName(Biome biome) {
    return landscapes[biome].name;
}

Color mapColor(Biome biome, Terrain terrain) {
    const Landscape *land = &landscapes[biome];
    if (terrain == TERRAIN_CRYSTAL) {
        return crystalColor;
    }
    if (terrain == TERRAIN_OBSTACLE) {
        return rgb(land->shadow);
    }
    return ColorLerp(rgb(land->low), rgb(land->high), .55f);
}

static void drawGroundBands(Biome biome) {
    const Landscape *land = &landscapes[biome];
    Color bandColors[8];
    for (int i = 0; i < 8; i++) {
        bandColors[i] = ColorLerp(rgb(land->low), rgb(land->high), i / 7.f);
    }
    // Stretch the same continuous noise field into waves, drifting snow or grassy patches.
    float stretch = biome == BIOME_TIDAL     ? 2.8f
                    : biome == BIOME_STEPPE  ? 1.8f
                    : biome == BIOME_GLACIER ? .55f
                                             : 1;
    int width = WORLD_WIDTH;
    for (int y = 0; y < WORLD_HEIGHT; y += 2) {
        int start = 0, last = -1;
        for (int x = 0; x <= width; x += 2) {
            float sampleX = x / stretch + biome * 147, sampleY = y * stretch;
            float elevation =
                4 + 1.3f * sinf(sampleX * .016f + sampleY * .036f + sinf(sampleY * .052f)) +
                cosf(sampleX * .032f - sampleY * .018f) +
                .8f * sinf(sampleX * .007f + sampleY * .014f) +
                .32f * cosf(.094f * sampleX + .19f * sampleY);
            int band = x == width ? -1 : (int)Clamp(elevation, 0, 7);
            if (band != last) {
                if (x > start) {
                    drawBox(start, y, x - start, 2, bandColors[last]);
                }
                last = band;
                start = x;
            }
        }
    }
}

static void drawFissure(int x, int y, unsigned seed, Color rim, Color core) {
    for (int i = 0; i < 10; i++) {
        int dx = 2 * ((int)(artNoise(seed + i) % 3) - 1);
        drawBox(x - 1, y, 5, 3, rim);
        drawBox(x, y, 2, 2, core);
        x += dx;
        y += 2;
    }
}

static void drawGroundDetail(Biome biome, int x, int y, unsigned seedValue) {
    const Landscape *land = &landscapes[biome];
    Color shadow = Fade(rgb(land->shadow), .4f), bright = Fade(rgb(land->highlight), .74f);
    switch (biome) {
    case BIOME_MEADOW:
    case BIOME_STEPPE:
    case BIOME_JUNGLE:
    case BIOME_AUTUMN:
        for (int j = 0; j < 4; j++) {
            int length = 2 + artNoise(seedValue + j) % 5;
            int lean = biome == BIOME_STEPPE ? length : 0;
            drawBox(x + 3 * j, y, 3, 1, shadow);
            drawBox(x + 3 * j, y - length, 2, length, shadow);
            drawBox(x + 3 * j + lean / 2, y - length, 2 + lean / 2, 2, bright);
        }
        if (biome == BIOME_MEADOW && seedValue % 4 == 0) {
            drawBox(x + 2, y - 6, 3, 3, palette.paper);
            drawBox(x + 7, y - 4, 3, 2, palette.gold);
        }
        if (biome == BIOME_AUTUMN) {
            drawBox(x + 6, y + 3, 5, 2, seedValue % 2 ? palette.gold : rgb(land->surface));
        }
        break;
    case BIOME_TIDAL:
        drawBox(x, y, 13 + seedValue % 17, 2, Fade(palette.paper, .46f));
        drawBox(x + 10, y + 3, 9, 1, Fade(palette.paper, .32f));
        break;
    case BIOME_SALTPAN:
        drawOval(x, y, 7 + seedValue % 7, 3, Fade(palette.paper, .32f));
        drawBox(x - 3, y - 1, 7, 2, Fade(rgb(land->low), .5f));
        break;
    case BIOME_GLACIER:
        if (seedValue % 3 != 0) {
            drawBox(x, y, 12, 1, Fade(palette.paper, .65f));
            break;
        }
        drawFissure(x, y, seedValue, Fade(palette.paper, .25f), shadow);
        break;
    case BIOME_VOLCANIC:
        if (seedValue % 3 == 0) {
            drawFissure(x, y, seedValue, rgb(land->shadow), bright);
        } else {
            drawBox(x, y, 3, 2, bright);
        }
        break;
    case BIOME_LUNAR: {
        int radius = 4 + seedValue % 11;
        drawOval(x, y, radius, radius / 2, Fade(palette.paper, .23f));
        drawOval(x, y - 2, radius, radius / 2, shadow);
        drawOval(x + 1, y, radius - 2, radius / 2 - 1, Fade(rgb(land->high), .6f));
        break;
    }
    case BIOME_FUNGAL:
        drawOval(x, y, 6, 4, shadow);
        for (int j = 0; j < 3; j++) {
            drawBox(x - 4 + 3 * j, y - artNoise(seedValue + j) % 4, 2, 2, bright);
        }
        break;
    case BIOME_TAIGA:
        drawBox(x, y, 12, 2, bright);
        drawBox(x + 4, y - 2, 6, 2, bright);
        break;
    case BIOME_MESA:
    case BIOME_SCRUB:
    case BIOME_COUNT:
        // Short curved cracks.
        for (int j = 0; j < 5; j++) {
            drawBox(x + j * 5, y + j * j / 3, 5, 1, shadow);
        }
        break;
    }
}

static void drawForest(int x, int y, Biome biome, unsigned seedValue) {
    const Landscape *land = &landscapes[biome];
    Color shade = rgb(land->shadow), leaf = rgb(land->surface), tip = rgb(land->highlight);
    drawBox(x + 12, y + 17, 7, 13, shade);
    drawBox(x + 13, y + 20, 2, 9, barkColor);
    // Dark outer crowns are followed by smaller, offset sunlit clusters.
    for (int i = 0; i < 8; i++) {
        int detailX = x + 6 + i % 4 * 6, detailY = y + 16 - i / 4 * 8 + artNoise(seedValue + i) % 4;
        int radius = 6 + artNoise(seedValue + i + 80) % 3;
        drawOval(detailX, detailY, radius, radius - 1, shade);
        drawOval(detailX - 1, detailY - 2, radius - 1, radius - 2, leaf);
        drawOval(detailX - 2, detailY - 4, radius - 3, 2, ColorLerp(leaf, tip, .63f));
        drawBox(detailX - 4, detailY - 6, 4, 2, tip);
        if (biome == BIOME_JUNGLE) {
            drawBox(detailX + 1, detailY + 3, 2, 4 + artNoise(seedValue + i) % 6, shade);
        }
    }
}

static void drawPine(int x, int y, int size) {
    const Landscape *land = &landscapes[BIOME_TAIGA];
    drawBox(x - 2, y - size * 2, 4, size * 2, rgb(land->shadow));
    for (int layer = 0; layer < 3; layer++) {
        int radius = size - layer * 2;
        for (int i = 0; i < radius; i++) {
            int detailY = y - 4 - layer * size / 2 - i;
            drawBox(x - radius + i, detailY, 2 * (radius - i), 1, rgb(land->shadow));
            if (i > 1) {
                drawBox(x - radius + i, detailY, radius - i, 1, rgb(land->surface));
            }
            if (i > radius / 3) {
                drawBox(x - radius + i, detailY, 2 * (radius - i) - 1, 1, rgb(land->highlight));
            }
        }
    }
}

static void drawRockColumn(int x, int y, int width, int height, const Landscape *land) {
    int radius = width / 2;
    Color dark = rgb(land->shadow), face = rgb(land->surface), top = rgb(land->highlight);
    drawBox(x - radius, y - height, width, height, dark);
    drawBox(x - radius + 1, y - height, width - 3, height - 3, face);
    drawBox(x - radius + 1, y - height, 2, height - 4, ColorLerp(face, top, .5f));
    drawBox(x + 1, y - height, radius - 2, height - 2, ColorLerp(face, dark, .56f));
    drawOval(x, y - height, radius, radius / 2, dark);
    drawOval(x, y - height - 1, radius - 1, radius / 2 - 1, top);
}

// Four rock columns, the taller pair at the back.
static void drawRockCluster(int x, int y, const Landscape *land, unsigned seedValue) {
    for (int i = 0; i < 4; i++) {
        int height = 9 + artNoise(seedValue + i) % 9 + (i < 2 ? 3 : 0);
        drawRockColumn(x + 8 + i % 2 * 15, y + 19 + i / 2 * 11, 14, height, land);
    }
}

// Reef heads with wet highlights.
static void drawReef(int x, int y, const Landscape *land, unsigned seedValue) {
    Color dark = rgb(land->shadow), body = rgb(land->surface), rim = rgb(land->highlight);
    drawOval(x + 16, y + 19, 16, 10, dark);
    for (int j = 0; j < 9; j++) {
        int detailX = x + 6 + j % 3 * 10, detailY = y + 7 + j / 3 * 7 + artNoise(seedValue + j) % 5;
        drawOval(detailX, detailY, 6, 5, body);
        drawOval(detailX, detailY - 2, 5, 3, rim);
        drawOval(detailX, detailY - 2, 3, 2, body);
        drawBox(detailX - 3, detailY - 4, 3, 1, palette.paper);
    }
}

// Two weathered columns beside a clump of dry grass.
static void drawOutcrop(int x, int y, const Landscape *land) {
    Color dark = rgb(land->shadow);
    drawRockColumn(x + 14, y + 26, 18, 21, land);
    drawRockColumn(x + 24, y + 30, 10, 12, land);
    for (int j = 0; j < 5; j++) {
        drawBox(x + 3 + j * 3, y + 20 + j % 3, 2, 8, dark);
        drawBox(x + 4 + j * 3, y + 18 + j % 3, 3, 6, palette.gold);
    }
}

// Three leaning ice spires, the middle one tallest.
static void drawIceSpires(int x, int y, const Landscape *land, unsigned seedValue) {
    Color dark = rgb(land->shadow), body = rgb(land->surface), rim = rgb(land->highlight);
    for (int j = 0; j < 3; j++) {
        int height = j == 1 ? 27 : 14 + artNoise(seedValue + j) % 8;
        int detailX = x + 7 + j * 9;
        for (int row = 0; row < height; row++) {
            int width = 2 + row * 5 / height;
            int center = detailX + (height - row) / 5;
            drawBox(center - width, y + 29 - height + row, width * 2, 1, dark);
            drawBox(center - width + 1, y + 29 - height + row, width, 1, body);
            drawBox(center - width + 1, y + 29 - height + row, 2, 1, rim);
        }
    }
}

// Three flowering cacti with alternating arms.
static void drawCacti(int x, int y, const Landscape *land, unsigned seedValue) {
    Color dark = rgb(land->shadow), body = rgb(land->surface), rim = rgb(land->highlight);
    drawOval(x + 15, y + 24, 15, 6, dark);
    for (int j = 0; j < 3; j++) {
        int detailX = x + 5 + 10 * j, detailY = y + 26 - j % 2 * 4,
            height = 10 + artNoise(seedValue + j) % 12;
        drawBox(detailX - 3, detailY - height, 7, height, dark);
        drawBox(detailX - 2, detailY - height, 4, height - 1, body);
        drawBox(detailX - 2, detailY - height, 2, height - 3, rim);
        int dir = j % 2 ? 1 : -1;
        drawBox(detailX + (dir < 0 ? -6 : 0), detailY - height / 2, 7, 4, dark);
        drawBox(detailX + 5 * dir - 1, detailY - height / 2 - 5, 4, 8, body);
        drawBox(detailX + 5 * dir - 1, detailY - height / 2 - 5, 3, 2, rim);
        drawBox(detailX - 2, detailY - height - 1, 4, 3, palette.gold);
    }
}

// A large spotted mushroom with two smaller ones in front.
static void drawMushrooms(int x, int y, const Landscape *land) {
    Color dark = rgb(land->shadow), body = rgb(land->surface), rim = rgb(land->highlight);
    for (int i = 0; i < 3; i++) {
        int detailX = x + (i == 0   ? 16
                           : i == 1 ? 6
                                    : 24),
            detailY = y + (i ? 19 : 8), radius = i ? 7 : 12;
        drawBox(detailX - 3, detailY, 7, 12, dark);
        drawBox(detailX - 2, detailY, 3, 11, rim);
        drawOval(detailX, detailY + 2, radius, 6, dark);
        drawOval(detailX, detailY, radius, 6, body);
        drawOval(detailX - 2, detailY - 3, radius - 3, 3, rim);
        drawBox(detailX - 4, detailY - 5, 3, 2, palette.paper);
        drawBox(detailX + 3, detailY - 1, 2, 2, palette.paper);
    }
}

// A raised crater rim around a dark bowl.
static void drawCrater(int x, int y, const Landscape *land) {
    Color dark = rgb(land->shadow), body = rgb(land->surface), rim = rgb(land->highlight);
    drawOval(x + 16, y + 17, 16, 13, dark);
    drawOval(x + 15, y + 14, 15, 12, rim);
    drawOval(x + 16, y + 15, 13, 10, body);
    drawOval(x + 16, y + 12, 11, 8, dark);
    drawOval(x + 18, y + 15, 8, 5, ColorLerp(body, dark, .52f));
    drawBox(x + 5, y + 6, 6, 3, palette.paper);
    drawBox(x + 17, y + 22, 4, 5, dark);
}

// Three banded flat-topped mesas.
static void drawMesas(int x, int y, const Landscape *land) {
    Color dark = rgb(land->shadow), body = rgb(land->surface), rim = rgb(land->highlight);
    for (int i = 0; i < 3; i++) {
        int detailX = x + 14 +
                      (i == 0   ? 0
                       : i == 1 ? 9
                                : -6),
            detailY = y + 8 + i * 7, radius = i ? 9 : 14;
        for (int j = 10; j >= 0; j--) {
            drawOval(detailX, detailY + j, radius, 5,
                     j > 7   ? dark
                     : j % 4 ? ColorLerp(body, dark, .45f)
                             : body);
        }
        drawOval(detailX - 1, detailY - 1, radius - 1, 5, rim);
        drawOval(detailX, detailY, radius - 2, 4, body);
        drawBox(detailX - 5, detailY - 2, 6, 2, rim);
    }
}

// A ground shadow, then the biome's own obstacle.
static void drawObstacle(int x, int y, Biome biome, unsigned seedValue) {
    const Landscape *land = &landscapes[biome];
    drawOval(x + 18, y + 23, 17, 9, Fade(palette.ink, .38f));
    switch (biome) {
    case BIOME_MEADOW:
    case BIOME_AUTUMN:
    case BIOME_JUNGLE:
        drawForest(x, y, biome, seedValue);
        break;
    case BIOME_TAIGA:
        drawPine(x + 17, y + 24, 12);
        drawPine(x + 7, y + 31, 8);
        drawPine(x + 24, y + 32, 9);
        break;
    case BIOME_TIDAL:
        drawReef(x, y, land, seedValue);
        break;
    case BIOME_STEPPE:
        drawOutcrop(x, y, land);
        break;
    case BIOME_GLACIER:
        drawIceSpires(x, y, land, seedValue);
        break;
    case BIOME_SCRUB:
        drawCacti(x, y, land, seedValue);
        break;
    case BIOME_FUNGAL:
        drawMushrooms(x, y, land);
        break;
    case BIOME_LUNAR:
        drawCrater(x, y, land);
        break;
    case BIOME_MESA:
        drawMesas(x, y, land);
        break;
    case BIOME_VOLCANIC:
        drawOval(x + 16, y + 18, 16, 13, rgb(land->highlight)); // Glowing lava rim under the rocks.
        drawRockCluster(x, y, land, seedValue);
        break;
    case BIOME_SALTPAN:
    case BIOME_COUNT:
        drawRockCluster(x, y, land, seedValue);
        break;
    }
}

enum { SPECKLE_COUNT = 3600, SPECKLES_PER_DETAIL = 9 };

// Paints the static terrain layer: ground bands, speckles and details, then obstacles and crystals.
void drawTerrain(const Game *game) {
    Biome biome = operations[game->operation].biome;
    unsigned biomeSeed = (biome + 1) * 8191;
    drawGroundBands(biome);
    for (unsigned i = 1; i < SPECKLE_COUNT; i++) {
        unsigned seedValue = artNoise(biomeSeed + i);
        int x = seedValue % WORLD_WIDTH, y = (seedValue >> 10) % WORLD_HEIGHT;
        Color speckle = Fade(seedValue & 1024 ? palette.paper : palette.ink, .14f);
        drawBox(x, y, 2 + seedValue % 6, 1 + seedValue % 2, speckle);
        if (i % SPECKLES_PER_DETAIL == 0) {
            drawGroundDetail(biome, x, y, seedValue);
        }
    }
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            unsigned seedValue = artNoise(biomeSeed + x + y * MAP_WIDTH);
            if (game->terrain[y][x] == TERRAIN_OBSTACLE) {
                drawObstacle(x * TILE_SIZE, y * TILE_SIZE, biome, seedValue);
            }
            if (game->terrain[y][x] == TERRAIN_CRYSTAL) {
                drawDeposit(x * TILE_SIZE, y * TILE_SIZE, seedValue);
            }
        }
    }
}
