#include "art.h"
#include "raymath.h"
#include <math.h>
#include <stdlib.h>

static Color tint(Color color, int delta) {
    return (Color){Clamp(color.r + delta, 0, 255), Clamp(color.g + delta, 0, 255),
                   Clamp(color.b + delta, 0, 255), 255};
}

// A dusk gradient with a banded setting sun.
static void drawSky(void) {
    for (int y = 0; y < SCREEN_HEIGHT; y += 4) {
        Color sky =
            ColorLerp((Color){40, 44, 82, 255}, (Color){255, 145, 88, 255}, fminf(1, y / 420.f));
        drawBox(0, y, SCREEN_WIDTH, 4, sky);
        int sunOffset = y - 260;
        if (abs(sunOffset) < 134 && (y < 285 || y % 20 > 4)) {
            int halfSpan = 4 * (int)(sqrt(134 * 134 - sunOffset * sunOffset) / 4);
            drawBox(340 - halfSpan, y, 2 * halfSpan, 4, palette.paper);
        }
    }
    for (int i = 1; i < 85; i++) {
        drawBox(artNoise(i) % SCREEN_WIDTH, artNoise(i + 100) % 174, 2, 2, palette.dim);
    }
}

// Windswept clouds.
static void drawClouds(void) {
    for (int i = 1; i <= 32; i++) {
        int x = artNoise(i) % 800, y = 124 + artNoise(2 * i) % 210;
        for (int j = 0; j < 6; j++) {
            int width = artNoise(i * 9 + j) % 104;
            drawBox(x - j * 6, y + j * 3, width + 12, 3, (Color){255, 175, 138, 74});
        }
    }
}

// Three ridges of mesas, fading with distance.
static void drawRidges(void) {
    for (int layer = 0; layer < 3; layer++) {
        Color ridge = ((Color[]){{177, 92, 94, 255}, {115, 67, 88, 255}, {56, 47, 72, 255}})[layer];
        for (int x = 0; x < SCREEN_WIDTH; x += 3) {
            int y = 354 + layer * 67 +
                    3 * (int)(10 * sin(x * .012 + layer * 4) + 5 * sin(x * .034) +
                              artNoise(x + layer) % 3);
            int spire = (int)(42 * cos(x * .028 + layer * 3));
            if (spire > 20) {
                y -= spire + artNoise(x / 12) % 17;
            }
            drawBox(x, y, 3, SCREEN_HEIGHT - y, ridge);
            drawBox(x, y, 3, 3, tint(ridge, 26));
            if (spire > 20) {
                drawBox(x, y + 3, 3, artNoise(x / 9) % 55, tint(ridge, x % 21 < 9 ? 13 : -12));
            }
        }
    }
}

// A skyline of low buildings with lit windows.
static void drawSkyline(void) {
    for (int i = 1; i < 78; i++) {
        int x = artNoise(i) % 690, height = 12 + artNoise(i + 6) % 46;
        drawBox(x, 546 - height, 18, height, palette.ink);
        drawBox(x + 3, 542 - height, 8, 4, palette.panel);
        for (int j = 0; j < 4; j++) {
            drawBox(x + 3 + j * 3, 549 - height, 2, 2, j % 2 ? palette.gold : palette.line);
        }
    }
}

// Relay pylons and hanging cable.
static void drawPylons(void) {
    for (int i = 0; i < 3; i++) {
        int x = 74 + i * 260, y = 344 + i * 27;
        for (int j = 0; j < 552 - y; j += 3) {
            int width = 2 + j / 24;
            drawBox(x - width, y + j, 2 * width, 3, palette.ink);
            if (j % 12 == 0) {
                drawBox(x - width - 4, y + j, 2 * width + 8, 3, palette.line);
            }
        }
        drawBox(x - 2, y - 12, 4, 16, palette.ink);
        drawBox(x - 2, y - 15, 4, 4, palette.warning);
        drawBox(x - 16, y + 24, 32, 4, palette.ink);
        for (int j = 0; j < 260; j += 2) {
            int sag = j * (260 - j) / 300 + j * 27 / 260;
            drawBox(x + j, y + 24 + sag, 2, 2, palette.ink);
            drawBox(x + j, y + 30 + sag, 2, 2, palette.ink);
        }
    }
}

// The foreground deck: staggered plates with hazard edging.
static void drawDeck(void) {
    drawBox(0, 546, SCREEN_WIDTH, 174, palette.ink);
    for (int j = 0; j < 5; j++) {
        for (int i = 0; i < 9; i++) {
            int x = i * 106 - (j % 2) * 52, y = 550 + j * 34;
            drawBox(x, y, 102, 30, j < 2 ? palette.panel : (Color){22, 33, 48, 255});
            drawBox(x, y, 102, 2, palette.line);
            drawBox(x + 4, y + 4, 3, 3, palette.line);
            for (int stripe = 0; stripe < 5; stripe++) {
                drawBox(x + artNoise(i + j + stripe) % 72, y + 8 + stripe * 4,
                        artNoise(i * stripe + j) % 32, 2, palette.ink);
            }
        }
    }
    for (int i = 0; i < 34; i++) {
        drawBox(i * 20, 546, 14, 4, i % 4 ? palette.line : palette.gold);
        drawBox(i * 20, 683, 12, 5, i % 2 ? amberRamp.edge : palette.gold);
    }
}

// Paints the menu backdrop from the sky forward, then a Tideline squad on the deck.
void drawVista(void) {
    drawSky();
    drawClouds();
    drawRidges();
    drawSkyline();
    drawPylons();
    drawDeck();
    drawSprite(UNIT_CITADEL, FLEET_TIDELINE, 165, 476, 12);
    drawSprite(UNIT_SENTRY, FLEET_TIDELINE, 301, 517, 8);
    drawSprite(UNIT_CRAWLER, FLEET_TIDELINE, 417, 575, 8);
    drawSprite(UNIT_SKIMMER, FLEET_TIDELINE, 550, 610, 6);
}
