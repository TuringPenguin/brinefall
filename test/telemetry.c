#include "telemetry.h"
#include "suites.h"
#include <math.h>
#include <string.h>

static bool near(double actual, double expected) {
    return fabs(actual - expected) < 1e-9;
}

// Quarter-second frames are exact in binary, so four of them make exactly one second.
static void reportPublishesAfterOneSecond(void) {
    Telemetry telemetry = {0};
    for (int frame = 0; frame < 3; frame++) {
        assert(!telemetryFrame(&telemetry, .25));
    }
    assert(!telemetry.hasReport);
    assert(telemetryFrame(&telemetry, .25));
    assert(telemetry.hasReport);
    assert(telemetry.report.frames == 4);
    assert(near(telemetry.report.windowSeconds, 1));
    assert(near(telemetry.report.averageFrameSeconds, .25));
}

static void phasesAverageOverFramesAndWorstFrameIsKept(void) {
    Telemetry telemetry = {0};
    const double frames[] = {.125, .375, .25, .25};
    for (int i = 0; i < 4; i++) {
        telemetryPhase(&telemetry, PHASE_RENDER, .1);
        telemetryPhase(&telemetry, PHASE_AUDIO, i == 0 ? .2 : 0);
        telemetryFrame(&telemetry, frames[i]);
    }
    const TelemetryReport *report = &telemetry.report;
    assert(near(report->worstFrameSeconds, .375));
    assert(near(report->phaseSeconds[PHASE_RENDER], .1));
    assert(near(report->phaseSeconds[PHASE_AUDIO], .05));
    assert(near(report->phaseSeconds[PHASE_IDLE], 0));
}

static void ticksCountTowardSimulation(void) {
    Telemetry telemetry = {0};
    for (int i = 0; i < 59; i++) {
        telemetryTick(&telemetry, .001);
    }
    telemetryTick(&telemetry, .005);
    telemetryDropped(&telemetry, .1);
    telemetryDropped(&telemetry, .05);
    for (int frame = 0; frame < 4; frame++) {
        telemetryFrame(&telemetry, .25);
    }
    const TelemetryReport *report = &telemetry.report;
    assert(report->ticks == 60);
    assert(near(report->worstTickSeconds, .005));
    assert(near(report->averageTickSeconds, .064 / 60));
    assert(near(report->phaseSeconds[PHASE_SIMULATION], .064 / 4));
    assert(near(report->droppedSeconds, .15));
}

static void eachSecondStartsFromZero(void) {
    Telemetry telemetry = {0};
    telemetryTick(&telemetry, .5);
    telemetryFrame(&telemetry, 1);
    telemetryTick(&telemetry, .001);
    telemetryFrame(&telemetry, .5);
    assert(telemetryFrame(&telemetry, .5));
    const TelemetryReport *report = &telemetry.report;
    assert(report->frames == 2 && report->ticks == 1);
    assert(near(report->worstTickSeconds, .001));
    assert(near(report->worstFrameSeconds, .5));
    assert(near(report->droppedSeconds, 0));
}

static const TelemetryRow *rowLabeled(const TelemetryRow rows[TELEMETRY_ROWS], const char *label) {
    for (int i = 0; i < TELEMETRY_ROWS; i++) {
        if (!strcmp(rows[i].label, label)) {
            return &rows[i];
        }
    }
    return NULL;
}

static void descriptionShowsRatesAndEntities(void) {
    Telemetry telemetry = {0};
    for (int frame = 0; frame < 4; frame++) {
        telemetryPhase(&telemetry, PHASE_AUDIO, .025);
        telemetryFrame(&telemetry, .25);
    }
    // The first operation opens with a citadel, a drill and two skimmers against a lone citadel.
    static Game game;
    initGame(&game, 0, FLEET_TIDELINE);
    TelemetryRow rows[TELEMETRY_ROWS];
    telemetryDescribe(&telemetry.report, &game, rows);
    assert(!strcmp(rowLabeled(rows, "FPS")->value, "4"));
    assert(!strcmp(rowLabeled(rows, "Audio load")->value, "10.0% of real time"));
    assert(!strcmp(rowLabeled(rows, "Entities")->value, "5/128 (4 player, 1 enemy)"));
    // Each part of the frame sits indented under the frame time.
    const TelemetryRow *audio = rowLabeled(rows, "audio");
    assert(audio && audio->indented && !strcmp(audio->value, "25.00 ms"));
    assert(!rowLabeled(rows, "Frame time")->indented);
}

void testTelemetry(void) {
    reportPublishesAfterOneSecond();
    phasesAverageOverFramesAndWorstFrameIsKept();
    ticksCountTowardSimulation();
    eachSecondStartsFromZero();
    descriptionShowsRatesAndEntities();
}
