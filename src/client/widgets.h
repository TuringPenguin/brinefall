#ifndef BRINE_WIDGETS_H
#define BRINE_WIDGETS_H
#include "app.h"
#include "art.h"

// Immediate-mode widgets. Drawing functions never change state. Pair each
// button with buttonClicked in the matching update function.

extern const char *const fleetNames[FLEET_COUNT];

bool pointerIn(const App *app, Rectangle area);
bool buttonClicked(const App *app, Rectangle area, bool enabled);

void drawLabel(const char *text, int x, int y, int size, Color color);
// Draws text in the blocky display font. Letters are 6 * pixelSize wide.
void drawTitle(const char *text, int x, int y, int pixelSize, Color color);
int titleWidth(const char *text, int pixelSize);
void drawBevel(int x, int y, int width, int height, Color color);
void drawConsolePanel(int x, int y, int width, int height, Color accent);
void drawButton(const App *app, Rectangle area, Color accent, bool active, bool enabled);
void drawActionButton(const App *app, Rectangle area, const char *text, bool primary);
void drawArrow(int x, int y, Color color);
void drawKeycap(int x, int y, const char *key, Color color);
void drawSectionRule(const char *text, int x, int y, int width);
void drawMeter(int x, int y, int width, int height, float ratio, Color color);
void drawFleetBadge(Fleet fleet, int x, int y, Color color);
const char *goalText(int operation);
#endif
