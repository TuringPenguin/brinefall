#include "telemetry.h"
#include <stdio.h>

enum { WINDOW_SECONDS = 1 };

static const double MILLISECONDS = 1000;

void telemetryPhase(Telemetry *telemetry, Phase phase, double seconds) {
    telemetry->phaseSeconds[phase] += seconds;
}

void telemetryTick(Telemetry *telemetry, double seconds) {
    telemetry->ticks++;
    telemetry->tickSeconds += seconds;
    if (seconds > telemetry->worstTickSeconds) {
        telemetry->worstTickSeconds = seconds;
    }
    telemetryPhase(telemetry, PHASE_SIMULATION, seconds);
}

void telemetryDropped(Telemetry *telemetry, double seconds) {
    telemetry->droppedSeconds += seconds;
}

static void publishReport(Telemetry *telemetry) {
    TelemetryReport report = {.windowSeconds = telemetry->windowSeconds,
                              .frames = telemetry->frames,
                              .ticks = telemetry->ticks,
                              .averageFrameSeconds = telemetry->windowSeconds / telemetry->frames,
                              .worstFrameSeconds = telemetry->worstFrameSeconds,
                              .worstTickSeconds = telemetry->worstTickSeconds,
                              .droppedSeconds = telemetry->droppedSeconds};
    for (int phase = 0; phase < PHASE_COUNT; phase++) {
        report.phaseSeconds[phase] = telemetry->phaseSeconds[phase] / telemetry->frames;
    }
    if (telemetry->ticks) {
        report.averageTickSeconds = telemetry->tickSeconds / telemetry->ticks;
    }
    *telemetry = (Telemetry){.report = report, .hasReport = true};
}

bool telemetryFrame(Telemetry *telemetry, double frameSeconds) {
    telemetry->frames++;
    telemetry->windowSeconds += frameSeconds;
    if (frameSeconds > telemetry->worstFrameSeconds) {
        telemetry->worstFrameSeconds = frameSeconds;
    }
    if (telemetry->windowSeconds < WINDOW_SECONDS) {
        return false;
    }
    publishReport(telemetry);
    return true;
}

static const char *const phaseLabels[PHASE_COUNT] = {[PHASE_UPDATE] = "update",
                                                     [PHASE_SIMULATION] = "simulation",
                                                     [PHASE_AUDIO] = "audio",
                                                     [PHASE_RENDER] = "render",
                                                     [PHASE_IDLE] = "idle"};

static TelemetryRow *addRow(TelemetryRow **next, const char *label, bool indented) {
    TelemetryRow *row = (*next)++;
    *row = (TelemetryRow){.label = label, .indented = indented};
    return row;
}

void telemetryDescribe(const TelemetryReport *report, const Game *game,
                       TelemetryRow rows[TELEMETRY_ROWS]) {
    const int size = TELEMETRY_VALUE_LENGTH;
    const double *phase = report->phaseSeconds;
    double audioShare = phase[PHASE_AUDIO] * report->frames / report->windowSeconds;
    int counts[TEAM_COUNT] = {0};
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        counts[entity->team] += entity->hp > 0;
    }
    TelemetryRow *next = rows;
    snprintf(addRow(&next, "FPS", false)->value, size, "%.0f",
             report->frames / report->windowSeconds);
    snprintf(addRow(&next, "Frame time", false)->value, size, "%.2f ms avg, %.2f worst",
             report->averageFrameSeconds * MILLISECONDS, report->worstFrameSeconds * MILLISECONDS);
    for (int part = 0; part < PHASE_COUNT; part++) {
        snprintf(addRow(&next, phaseLabels[part], true)->value, size, "%.2f ms",
                 phase[part] * MILLISECONDS);
    }
    snprintf(addRow(&next, "Ticks", false)->value, size, "%.0f per second",
             report->ticks / report->windowSeconds);
    snprintf(addRow(&next, "Tick time", false)->value, size, "%.3f ms avg, %.3f worst",
             report->averageTickSeconds * MILLISECONDS, report->worstTickSeconds * MILLISECONDS);
    snprintf(addRow(&next, "Lost time", false)->value, size, "%.0f ms",
             report->droppedSeconds * MILLISECONDS);
    snprintf(addRow(&next, "Audio load", false)->value, size, "%.1f%% of real time",
             audioShare * 100);
    snprintf(addRow(&next, "Entities", false)->value, size, "%d/%d (%d player, %d enemy)",
             counts[TEAM_PLAYER] + counts[TEAM_ENEMY], MAX_ENTITIES, counts[TEAM_PLAYER],
             counts[TEAM_ENEMY]);
}
