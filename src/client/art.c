#include "art.h"
#include "raymath.h"

// Pixel art drawn on an integer grid. Unit sprites are painted once per fleet
// into an atlas, then drawn and rotated from it.

const Palette palette = {.ink = {14, 24, 35, 255},
                         .panel = {24, 40, 53, 255},
                         .line = {51, 73, 84, 255},
                         .paper = {248, 240, 208, 255},
                         .dim = {159, 183, 184, 255},
                         .gold = {255, 198, 87, 255},
                         .deep = {8, 16, 26, 255},
                         .steel = {76, 99, 110, 255},
                         .warning = {255, 112, 83, 255}};

const Color fleetColor[FLEET_COUNT] = {
    [FLEET_TIDELINE] = {78, 235, 201, 255}, [FLEET_CINDER] = {255, 112, 83, 255}};

static const PaintRamp alloyRamp = {
    {225, 225, 201, 255}, {144, 161, 161, 255}, {83, 102, 116, 255}, {43, 53, 73, 255}};
const PaintRamp ironRamp = {
    {148, 169, 174, 255}, {77, 97, 112, 255}, {44, 58, 78, 255}, {29, 34, 49, 255}};
const PaintRamp amberRamp = {
    {255, 246, 177, 255}, {255, 184, 56, 255}, {199, 92, 31, 255}, {104, 51, 45, 255}};

static const Color canopyGlass = {59, 137, 181, 255};

static Texture2D atlas;

void drawBox(int x, int y, int width, int height, Color color) {
    DrawRectangle(x, y, width, height, color);
}

// Small, stepped ovals keep foliage, pools and rims crisp.
void drawOval(int x, int y, int radiusX, int radiusY, Color color) {
    for (int row = -radiusY; row <= radiusY; row++) {
        int halfWidth = radiusX * sqrtf(1 - row * row / (float)(radiusY * radiusY + 1));
        drawBox(x - halfWidth, y + row, halfWidth * 2 + 1, 1, color);
    }
}

static void paintRect(Image *canvas, int x, int y, int width, int height, Color color) {
    ImageDrawRectangle(canvas, x, y, width, height, color);
}

// An armor plate with chamfered corners, a lit top row and a shadowed base.
static void paintPlate(Image *canvas, int x, int y, int width, int height, int chamfer,
                       PaintRamp material) {
    for (int row = 0; row < height; row++) {
        int distanceFromEdge = row < height / 2 ? row : height - 1 - row;
        int inset = chamfer - distanceFromEdge;
        if (inset < 0) {
            inset = 0;
        }
        Color shade = row == 0            ? material.light
                      : row >= height - 2 ? material.wall
                      : row == height - 3 ? material.edge
                                          : material.top;
        paintRect(canvas, x + inset, y + row, width - 2 * inset, 1, shade);
        if (row > 0 && row < height - 2) {
            paintRect(canvas, x + inset, y + row, 1, 1, material.light);
            paintRect(canvas, x + width - inset - 1, y + row, 1, 1, material.edge);
        }
    }
}

static void paintVent(Image *canvas, int x, int y, int width, int slats) {
    paintRect(canvas, x, y, width, slats * 2 + 1, palette.ink);
    for (int i = 0; i < slats; i++) {
        paintRect(canvas, x + 1, y + 1 + i * 2, width - 2, 1, ironRamp.top);
    }
}

static void paintLamp(Image *canvas, int x, int y) {
    paintRect(canvas, x, y, 3, 2, amberRamp.edge);
    paintRect(canvas, x, y, 2, 1, amberRamp.light);
}

static void paintCockpit(Image *canvas, int x, int y, int width) {
    paintPlate(canvas, x, y, width, 7, 2, ironRamp);
    paintRect(canvas, x + 1, y + 2, width - 2, 3, palette.ink);
    paintRect(canvas, x + 2, y + 2, width - 4, 2, canopyGlass);
    paintRect(canvas, x + 2, y + 2, 2, 1, palette.paper);
    paintRect(canvas, x + 4, y + 3, 2, 1, SKYBLUE);
}

// Citadels, foundries and sentries stand on a shared platform with two side pods.
static void paintPlatform(Image *canvas, UnitKind kind, PaintRamp paint) {
    int margin = kind == UNIT_SENTRY ? 5 : 1;
    paintPlate(canvas, margin, 8, SPRITE_SIZE - 2 * margin, 22, 5, ironRamp);
    paintPlate(canvas, margin + 2, 10, SPRITE_SIZE - 4 - 2 * margin, 17, 4, alloyRamp);
    for (int side = 0; side < 2; side++) {
        int x = side ? 25 - margin : margin + 1;
        paintPlate(canvas, x, 19, 6, 10, 1, paint);
        paintRect(canvas, x + 1, 23, 4, 2, palette.ink);
        paintLamp(canvas, x + 2, 23);
    }
}

static void paintCitadel(Image *canvas, PaintRamp paint, Fleet fleet) {
    paintPlate(canvas, 6, 6, 20, 19, 4, ironRamp);
    for (int side = 0; side < 2; side++) {
        int x = 2 + 22 * side;
        paintPlate(canvas, x, 5, 6, 16, 2, paint);
        paintVent(canvas, x + 1, 10, 4, 3);
        paintRect(canvas, x + 2, 2 + side, 2, 5, palette.ink);
        paintLamp(canvas, x + 2, 2 + side);
    }
    paintPlate(canvas, 8, 3, 16, 18, 5, paint);
    paintPlate(canvas, 10, 5, 12, 12, 4, ironRamp);
    paintPlate(canvas, 12, 7, 8, 8, 2, alloyRamp);
    paintRect(canvas, 14, 8, 4, 4, paint.wall);
    paintRect(canvas, 15, 8, 2, 4, paint.light);
    if (fleet == FLEET_CINDER) {
        paintRect(canvas, 14, 9, 4, 2, palette.paper);
    }
    paintCockpit(canvas, 9, 16, 14);
    paintPlate(canvas, 9, 23, 14, 7, 1, paint);
    paintVent(canvas, 12, 24, 8, 3);
    for (int i = 0; i < 3; i++) {
        paintRect(canvas, 13, 25 + i * 2, 6, 1, alloyRamp.top);
    }
}

static void paintFoundry(Image *canvas, PaintRamp paint) {
    for (int i = 0; i < 2; i++) {
        int x = 4 + 8 * i;
        paintPlate(canvas, x, 2, 6, 13, 1, ironRamp); // Chimneys.
        paintRect(canvas, x, 5, 6, 3, paint.top);
        paintRect(canvas, x + 1, 3, 4, 1, palette.ink);
    }
    paintPlate(canvas, 19, 5, 10, 15, 2, paint);
    paintVent(canvas, 21, 7, 6, 4);
    paintPlate(canvas, 3, 10, 16, 12, 2, paint);
    for (int i = 0; i < 3; i++) {
        paintPlate(canvas, 4 + i * 5, 11, 4, 9, 1, alloyRamp);
    }
    paintPlate(canvas, 7, 18, 18, 11, 2, ironRamp);
    paintRect(canvas, 9, 21, 14, 8, palette.ink); // Bay door.
    for (int i = 0; i < 4; i++) {
        paintRect(canvas, 10 + i * 3, 19, 2, 2, i % 2 ? palette.ink : palette.gold);
    }
    paintRect(canvas, 10, 22, 12, 1, amberRamp.edge);
    paintRect(canvas, 11, 23, 10, 1, palette.gold);
    paintRect(canvas, 10, 27, 12, 2, ironRamp.top);
}

static void paintSentry(Image *canvas, PaintRamp paint) {
    paintPlate(canvas, 10, 18, 12, 10, 2, ironRamp);
    paintVent(canvas, 13, 21, 6, 2);
    paintPlate(canvas, 6, 9, 20, 14, 5, paint);
    paintPlate(canvas, 9, 10, 14, 10, 3, alloyRamp);
    for (int i = 0; i < 2; i++) {
        int x = 13 + i * 5;
        paintPlate(canvas, x, 3, 3, 12, 0, ironRamp); // Twin barrels.
        paintRect(canvas, x - 1, 3, 5, 3, palette.ink);
        paintRect(canvas, x, 4, 3, 1, alloyRamp.top);
    }
    paintPlate(canvas, 11, 12, 10, 8, 2, paint);
    paintLamp(canvas, 14, 16);
}

// Swept fins and exposed drives.
static void paintSkimmer(Image *canvas, PaintRamp paint, Fleet fleet) {
    for (int side = 0; side < 2; side++) {
        for (int row = 0; row < 11; row++) {
            int x = side ? 17 : 13 - row;
            paintRect(canvas, x, 12 + row, row + 2, 1, row < 8 ? paint.edge : ironRamp.wall);
        }
        int x = 3 + side * 20;
        paintPlate(canvas, x, 14, 6, 12, 2, paint);
        paintRect(canvas, x + 2, 16, 1, 5, paint.light);
        paintRect(canvas, x + 1, 24, 4, 3, amberRamp.edge);
        paintLamp(canvas, x + 1, 25);
    }
    for (int row = 0; row < 6; row++) {
        paintRect(canvas, 15 - row, 4 + row * 2, 2 + row * 2, 3, paint.top);
    }
    paintPlate(canvas, 10, 14, 12, 10, 3, paint);
    paintCockpit(canvas, 11, 11, 10);
    paintVent(canvas, 13, 19, 6, 2);
    paintRect(canvas, 15, 5, 2, 6, fleet == FLEET_CINDER ? palette.ink : palette.paper);
}

// Drills and crawlers share a tracked chassis.
static void paintTrackedVehicle(Image *canvas, PaintRamp paint, Fleet fleet, UnitKind kind) {
    paintPlate(canvas, 6, 7, 20, 20, 2, ironRamp);
    for (int side = 0; side < 2; side++) {
        int x = 3 + 20 * side;
        paintPlate(canvas, x, 6, 6, 22, 2, ironRamp);
        for (int link = 0; link < 7; link++) {
            paintRect(canvas, x, 7 + link * 3, 6, 2, palette.ink);
            paintRect(canvas, x, 7 + link * 3, 5, 1, alloyRamp.edge);
        }
        paintPlate(canvas, x, 11, 6, 10, 1, paint);
        paintRect(canvas, x + 1, 15, 4, 1, paint.wall);
    }
    if (kind == UNIT_DRILL) {
        for (int bit = 0; bit < 4; bit++) {
            paintPlate(canvas, 7 + bit * 5, 3, 3, 7, 1, alloyRamp);
            paintRect(canvas, 7 + bit * 5, 5, 3, 2, amberRamp.top);
        }
        paintPlate(canvas, 6, 8, 20, 9, 2, paint);
        paintCockpit(canvas, 10, 8, 12);
        paintPlate(canvas, 8, 16, 16, 12, 2, amberRamp); // Ore hopper.
        paintVent(canvas, 10, 17, 12, 4);
        paintRect(canvas, 15, 17, 2, 9, alloyRamp.top);
    } else {
        paintPlate(canvas, 8, 7, 16, 19, 3, paint);
        paintVent(canvas, 10, 20, 12, 2);
        paintPlate(canvas, 8, 10, 16, 11, 3, ironRamp);
        paintPlate(canvas, 10, 10, 12, 9, 2, paint);
        paintPlate(canvas, 14, 2, 4, 12, 0, alloyRamp); // Cannon.
        paintRect(canvas, 13, 2, 6, 3, palette.ink);
        paintRect(canvas, 14, 3, 4, 1, alloyRamp.light);
        paintRect(canvas, 11, 15, 4, 2, fleet == FLEET_CINDER ? palette.ink : palette.paper);
        paintLamp(canvas, 18, 14);
    }
}

static void paintHull(Image *canvas, UnitKind kind, Fleet fleet) {
    Color color = fleetColor[fleet];
    PaintRamp paint = {ColorLerp(color, palette.paper, .62f), color,
                       ColorLerp(color, palette.ink, .36f), ColorLerp(color, palette.ink, .68f)};
    if (isStructure(kind)) {
        paintPlatform(canvas, kind, paint);
    }
    switch (kind) {
    case UNIT_CITADEL:
        paintCitadel(canvas, paint, fleet);
        break;
    case UNIT_FOUNDRY:
        paintFoundry(canvas, paint);
        break;
    case UNIT_SENTRY:
        paintSentry(canvas, paint);
        break;
    case UNIT_SKIMMER:
        paintSkimmer(canvas, paint, fleet);
        break;
    case UNIT_DRILL:
    case UNIT_CRAWLER:
        paintTrackedVehicle(canvas, paint, fleet, kind);
        break;
    case UNIT_NONE:
    case UNIT_KIND_COUNT:
        break;
    }
}

static bool opaqueAt(Image image, int x, int y) {
    return x >= 0 && x < image.width && y >= 0 && y < image.height && GetImageColor(image, x, y).a;
}

// Transparent pixels touching the sprite, including diagonally, become a dark outline.
static bool touchesSprite(Image image, int x, int y) {
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (opaqueAt(image, x + dx, y + dy)) {
                return true;
            }
        }
    }
    return false;
}

static void copyWithOutline(Image *sheet, Image sprite, int left, int top) {
    for (int y = 0; y < SPRITE_SIZE; y++) {
        for (int x = 0; x < SPRITE_SIZE; x++) {
            Color pixel = GetImageColor(sprite, x, y);
            if (!pixel.a && touchesSprite(sprite, x, y)) {
                pixel = palette.ink;
            }
            ImageDrawPixel(sheet, left + x, top + y, pixel);
        }
    }
}

// The atlas has one column per unit kind and one row per fleet.
void loadAtlas(void) {
    Image sheet = GenImageColor(SPRITE_SIZE * UNIT_KIND_COUNT, SPRITE_SIZE * FLEET_COUNT, BLANK);
    for (Fleet fleet = 0; fleet < FLEET_COUNT; fleet++) {
        for (UnitKind kind = 0; kind < UNIT_KIND_COUNT; kind++) {
            Image sprite = GenImageColor(SPRITE_SIZE, SPRITE_SIZE, BLANK);
            paintHull(&sprite, kind, fleet);
            copyWithOutline(&sheet, sprite, SPRITE_SIZE * kind, SPRITE_SIZE * fleet);
            UnloadImage(sprite);
        }
    }
    atlas = LoadTextureFromImage(sheet);
    UnloadImage(sheet);
}

void unloadAtlas(void) {
    UnloadTexture(atlas);
}

static Rectangle atlasCell(UnitKind kind, Fleet fleet) {
    return (Rectangle){SPRITE_SIZE * kind, SPRITE_SIZE * fleet, SPRITE_SIZE, SPRITE_SIZE};
}

// Scale 2 draws at native size. Each step adds half a sprite.
void drawSprite(UnitKind kind, Fleet fleet, int centerX, int centerY, int scale) {
    int size = SPRITE_SIZE / 2 * scale;
    DrawTexturePro(atlas, atlasCell(kind, fleet),
                   (Rectangle){centerX - size / 2, centerY - size / 2, size, size}, (Vector2){0}, 0,
                   WHITE);
}

// Sprites are painted facing up.
void drawHull(UnitKind kind, Fleet fleet, int centerX, int centerY, Direction facing) {
    DrawTexturePro(atlas, atlasCell(kind, fleet),
                   (Rectangle){centerX, centerY, SPRITE_SIZE, SPRITE_SIZE},
                   (Vector2){SPRITE_SIZE / 2, SPRITE_SIZE / 2}, facing * 90, WHITE);
}

// Render textures are stored upside down, so flip them while drawing.
void drawLayer(RenderTexture2D layer, int x, int y) {
    DrawTextureRec(layer.texture, (Rectangle){0, 0, layer.texture.width, -layer.texture.height},
                   (Vector2){x, y}, WHITE);
}
