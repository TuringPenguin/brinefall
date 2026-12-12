#ifndef BRINE_SELECTION_H
#define BRINE_SELECTION_H
#include "view.h"

// Coordinates are world pixels. Each returns true when a live friendly was selected.
bool selectRegion(Game *game, int startX, int startY, int endX, int endY, bool additive);
bool selectArmy(Game *game);
#endif
