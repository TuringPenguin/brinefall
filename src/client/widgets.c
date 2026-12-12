#include "widgets.h"
#include "raymath.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

const char *const fleetNames[FLEET_COUNT] = {
    [FLEET_TIDELINE] = "TIDELINE", [FLEET_CINDER] = "CINDER"};

enum { GLYPH_WIDTH = 5, GLYPH_HEIGHT = 7, GLYPH_ADVANCE = 6, FIRST_DIGIT_GLYPH = 26 };

// Display lettering: A-Z then 0-9. Each row uses five bits, most significant on the left.
static const unsigned char glyphs[][GLYPH_HEIGHT] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {15, 16, 16, 16, 16, 16, 15},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {15, 16, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 31},
    {7, 2, 2, 2, 2, 18, 12},      {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 25, 21, 19, 19, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
    {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},     {14, 17, 19, 21, 25, 17, 14},
    {4, 12, 4, 4, 4, 4, 14},      {30, 1, 1, 14, 16, 16, 31},   {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14}};

bool pointerIn(const App *app, Rectangle area) {
    return app->mouseX >= area.x && app->mouseY >= area.y && app->mouseX < area.x + area.width &&
           app->mouseY < area.y + area.height;
}

bool buttonClicked(const App *app, Rectangle area, bool enabled) {
    return enabled && pointerIn(app, area) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void drawLabel(const char *text, int x, int y, int size, Color color) {
    DrawText(text, x, y, size, color);
}

// Other characters leave a space.
void drawTitle(const char *text, int x, int y, int pixelSize, Color color) {
    for (; *text; text++, x += GLYPH_ADVANCE * pixelSize) {
        int ch = toupper((unsigned char)*text);
        if (!isalnum(ch)) {
            continue;
        }
        const unsigned char *rows = glyphs[isdigit(ch) ? FIRST_DIGIT_GLYPH + ch - '0' : ch - 'A'];
        for (int row = 0; row < GLYPH_HEIGHT; row++) {
            for (int column = 0; column < GLYPH_WIDTH; column++) {
                if (rows[row] & (16 >> column)) {
                    drawBox(x + column * pixelSize, y + row * pixelSize, pixelSize + pixelSize / 3,
                            pixelSize, color);
                }
            }
        }
    }
}

int titleWidth(const char *text, int pixelSize) {
    return GLYPH_ADVANCE * pixelSize * (int)strlen(text);
}

// A rectangle with its corners cut off.
void drawBevel(int x, int y, int width, int height, Color color) {
    drawBox(x + 4, y, width - 8, height, color);
    drawBox(x, y + 4, 4, height - 8, color);
    drawBox(x + width - 4, y + 4, 4, height - 8, color);
}

void drawConsolePanel(int x, int y, int width, int height, Color accent) {
    drawBevel(x + 6, y + 8, width, height, Fade(palette.deep, .65f)); // Drop shadow.
    drawBevel(x, y, width, height, palette.steel);
    drawBevel(x + 2, y + 2, width - 4, height - 4, palette.deep);
    drawBevel(x + 6, y + 6, width - 12, height - 12, palette.ink);
    drawBox(x + 26, y, width / 3, 4, accent);
    for (int i = 0; i < 5; i++) {
        drawBox(x + width - 36 - i * 10, y + height - 6, 6, 4, palette.steel);
    }
    for (int corner = 0; corner < 4; corner++) {
        int boltX = x + ((corner & 1) ? width - 17 : 11);
        int boltY = y + ((corner & 2) ? height - 17 : 11);
        drawBox(boltX, boltY, 6, 6, palette.line);
        drawBox(boltX, boltY + 2, 6, 2, palette.deep);
    }
}

void drawButton(const App *app, Rectangle area, Color accent, bool active, bool enabled) {
    int x = (int)area.x, y = (int)area.y, width = (int)area.width, height = (int)area.height;
    bool hot = enabled && pointerIn(app, area);
    drawBevel(x, y, width, height, active || hot ? accent : palette.line);
    Color face = active ? ColorLerp(palette.panel, accent, .14f)
                 : hot  ? palette.line
                        : palette.panel;
    drawBevel(x + 2, y + 2, width - 4, height - 4, face);
    if (active) {
        drawBox(x, y + 5, 5, height - 10, accent);
    }
}

// Primary buttons are filled with the fleet color and carry two arrows.
void drawActionButton(const App *app, Rectangle area, const char *text, bool primary) {
    int x = (int)area.x, y = (int)area.y, width = (int)area.width, height = (int)area.height;
    Color accent = fleetColor[app->playerFleet];
    if (primary) {
        bool hot = pointerIn(app, area);
        drawBevel(x, y, width, height, ColorLerp(accent, palette.deep, .46f));
        drawBevel(x, y, width, height - 4, hot ? ColorLerp(accent, palette.paper, .32f) : accent);
        drawBox(x + 6, y, width - 12, 2, ColorLerp(accent, palette.paper, .56f));
        drawArrow(x + width - 34, y + height / 2 - 2, palette.ink);
        drawArrow(x + width - 24, y + height / 2 - 2, palette.ink);
    } else {
        drawButton(app, area, accent, false, true);
    }
    drawTitle(text, x + (width - titleWidth(text, 2)) / 2, y + height / 2 - 8, 2,
              primary ? palette.deep : palette.paper);
}

// A right-pointing chevron.
void drawArrow(int x, int y, Color color) {
    for (int row = -3; row <= 3; row++) {
        drawBox(x - 2 * abs(row), y + 2 * row, 5, 2, color);
    }
}

void drawKeycap(int x, int y, const char *key, Color color) {
    int width = MeasureText(key, 20) + 14;
    drawBevel(x, y, width, 26, palette.line);
    drawBevel(x + 1, y + 1, width - 2, 23, palette.deep);
    drawLabel(key, x + 7, y + 3, 20, color);
}

void drawSectionRule(const char *text, int x, int y, int width) {
    drawTitle(text, x, y, 2, palette.dim);
    int offset = titleWidth(text, 2) + 10;
    drawBox(x + offset, y + 6, width - offset, 2, palette.line);
}

void drawMeter(int x, int y, int width, int height, float ratio, Color color) {
    drawBox(x, y, width, height, palette.line);
    drawBox(x, y, (int)(Clamp(ratio, 0, 1) * width), height, color);
    for (int tick = 1; tick < 10; tick++) {
        drawBox(x + tick * width / 10, y, 2, height, palette.ink);
    }
}

// Tideline chevrons point up, Cinder chevrons point down.
void drawFleetBadge(Fleet fleet, int x, int y, Color color) {
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 7; column++) {
            int bend = abs(column - 3);
            int offset = fleet == FLEET_CINDER ? bend : 3 - bend;
            drawBox(x + 4 * column, y + row * 8 + offset * 2, 4, 4, color);
        }
    }
}

const char *goalText(int operation) {
    const Operation *briefing = &operations[operation];
    switch (briefing->goal) {
    case GOAL_HARVEST:
        return TextFormat("Harvest %d credits", briefing->targetAmount);
    case GOAL_DEFEND:
        return TextFormat("Defend for %d seconds", briefing->targetAmount);
    case GOAL_ASSAULT:
        break;
    }
    return "Destroy the rival citadel";
}
