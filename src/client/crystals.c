#include "art.h"
#include <math.h>
#include <stdlib.h>

static void drawShard(int x, int y, int radius, int height, int lean) {
    for (int j = 0; j < height; j++) {
        int halfWidth = 1 + (radius - 1) * (j < radius ? j : radius) / radius;
        int detailX = x + (height - j) * lean / height;
        drawBox(detailX - halfWidth - 1, y - height + j, halfWidth * 2 + 2, 1,
                (Color){63, 39, 101, 255});
        drawBox(detailX - halfWidth, y - height + j, halfWidth, 1,
                j < height * 2 / 3 ? (Color){207, 174, 255, 255} : (Color){153, 98, 232, 255});
        drawBox(detailX, y - height + j, halfWidth, 1,
                j < radius ? (Color){251, 214, 255, 255} : (Color){105, 62, 199, 255});
        if (j < height * 2 / 3) {
            drawBox(detailX - 1, y - height + j, 1, 1, palette.paper);
        }
    }
}

void drawDeposit(int left, int top, unsigned seed) {
    for (int j = 0; j < 25; j++) {
        int detailX = left + artNoise(seed + j) % 29,
            detailY = top + 15 + artNoise(seed + j + 38) % 15;
        drawBox(detailX, detailY, 5, 3, (Color){100, 62, 107, 255});
        drawBox(detailX, detailY, 3, 1, VIOLET);
    }
    drawShard(left + 8, top + 24, 4, 13 + seed % 6, -5);
    drawShard(left + 16, top + 25, 6, 21 + seed % 5, 2);
    drawShard(left + 24, top + 27, 4, 12 + seed % 7, 4);
    drawShard(left + 11, top + 29, 3, 10, -2);
}

// One small, point-filtered light mask for all deposits. Quantization keeps
// the halo stepped like the terrain, even in the close camera view.
static Texture2D crystalLight;

void loadCrystalLight(void) {
    Image mask = GenImageColor(40, 40, BLANK);
    for (int y = 0; y < 40; y++) {
        for (int x = 0; x < 40; x++) {
            float dx = (x - 19.5f) / 20, dy = (y - 19.5f) / 18;
            float falloff = fmaxf(0, 1 - dx * dx - dy * dy);
            float strength = floorf(16 * falloff * falloff) / 16;
            ImageDrawPixel(&mask, x, y, Fade(WHITE, strength));
        }
    }
    crystalLight = LoadTextureFromImage(mask);
    UnloadImage(mask);
}

void drawCrystalGlow(const Game *game, int top) {
    float seconds = game->elapsedTicks / (float)TICKS_PER_SECOND;
    for (int row = 0; row < MAP_HEIGHT; row++) {
        for (int column = 0; column < MAP_WIDTH; column++) {
            if (game->terrain[row][column] != TERRAIN_CRYSTAL ||
                game->sight[row][column] != SIGHT_VISIBLE) {
                continue;
            }
            int centerX = column * TILE_SIZE + TILE_SIZE / 2;
            int centerY = top + row * TILE_SIZE + TILE_SIZE / 2;
            float pulse = .5f + .5f * sinf(seconds * 2.6f + column * .75f + row * .4f);
            Vector2 origin = {centerX - 40, centerY - 40};
            DrawTextureEx(crystalLight, origin, 0, 2,
                          Fade((Color){170, 62, 255, 255}, .31f + .21f * pulse));
            DrawTextureEx(crystalLight, (Vector2){centerX - 20, centerY - 23}, 0, 1,
                          Fade((Color){244, 181, 255, 255}, .23f + .18f * pulse));
            // Offset glints so neighboring crystals do not flash in unison.
            int phase = (game->elapsedTicks % 90 + column * 31 + row * 19) % 90;
            if (phase < 15) {
                int arm = 1 + (7 - abs(phase - 7)) / 2;
                int x = centerX + 5, y = centerY - 10;
                drawBox(x - arm, y, arm * 2 + 1, 1, WHITE);
                drawBox(x, y - arm - 1, 1, arm * 2 + 3, WHITE);
            }
        }
    }
}

void unloadCrystalLight(void) {
    UnloadTexture(crystalLight);
}
