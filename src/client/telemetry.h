#ifndef BRINE_TELEMETRY_H
#define BRINE_TELEMETRY_H
#include "game.h"
#include <stdbool.h>

// Developer performance counters, shown with --telemetry. The client times each
// part of a frame and records it here. Once a second of frames has passed, the
// totals become a report and the counting starts again. No raylib, so the tests
// can feed in made-up timings.

typedef enum {
    PHASE_UPDATE,     // Input, HUD and menus.
    PHASE_SIMULATION, // Every tick() call.
    PHASE_AUDIO,      // Synthesizing music and effects.
    PHASE_RENDER,     // Drawing and presenting the frame.
    PHASE_IDLE,       // Waiting for the next frame deadline.
    PHASE_COUNT
} Phase;

typedef struct {
    double windowSeconds; // Frame time covered by the report, about one second.
    int frames, ticks;
    double averageFrameSeconds, worstFrameSeconds;
    double phaseSeconds[PHASE_COUNT]; // Average per frame.
    double averageTickSeconds, worstTickSeconds;
    double droppedSeconds; // Game time lost because long frames are cut short.
} TelemetryReport;

typedef struct {
    TelemetryReport report; // The last complete second.
    bool hasReport;
    // Totals for the second in progress.
    double windowSeconds, worstFrameSeconds, phaseSeconds[PHASE_COUNT];
    double tickSeconds, worstTickSeconds, droppedSeconds;
    int frames, ticks;
} Telemetry;

void telemetryPhase(Telemetry *telemetry, Phase phase, double seconds);
// Records one tick() call. Its time also counts toward PHASE_SIMULATION.
void telemetryTick(Telemetry *telemetry, double seconds);
void telemetryDropped(Telemetry *telemetry, double seconds);
// Ends a frame. Returns true when the frame completes a second and publishes a new report.
bool telemetryFrame(Telemetry *telemetry, double frameSeconds);

// One labelled measurement. Indented rows break down the row above them.
enum { TELEMETRY_ROWS = 12, TELEMETRY_VALUE_LENGTH = 40 };

typedef struct {
    const char *label;
    char value[TELEMETRY_VALUE_LENGTH];
    bool indented;
} TelemetryRow;

// Writes the report as rows for the overlay and log. Entity counts come from the game.
void telemetryDescribe(const TelemetryReport *report, const Game *game,
                       TelemetryRow rows[TELEMETRY_ROWS]);
#endif
