#include "effects.h"
#include "music.h"
#include "suites.h"
#include <stdio.h>
#include <stdlib.h>

static Game game;

static void soundtrackLoopsWithSteadyLevel(void) {
    static MusicState track;
    assert(TRACK_SAMPLES > 110 * SAMPLE_RATE && TRACK_SAMPLES < 120 * SAMPLE_RATE);
    const int samplesPerBeat = 4 * SAMPLES_PER_STEP;
    double energy = 0, beatEnergy = 0, stereoWidth = 0;
    int peak = 0;
    for (int i = 0; i < TRACK_SAMPLES; i++) {
        short frame[2];
        musicFrame(&track, frame);
        stereoWidth += abs(frame[0] - frame[1]);
        for (int channel = 0; channel < 2; channel++) {
            int magnitude = abs(frame[channel]);
            if (magnitude > peak) {
                peak = magnitude;
            }
            beatEnergy += .5 * magnitude * magnitude;
        }
        if ((i + 1) % samplesPerBeat == 0) {
            assert(sqrt(beatEnergy / samplesPerBeat) > 3000); // No silent beats.
            energy += beatEnergy;
            beatEnergy = 0;
        }
    }
    assert(stereoWidth / TRACK_SAMPLES > 200);
    double rms = sqrt(energy / TRACK_SAMPLES);
    printf("Music peak %d, RMS %.0f\n", peak, rms);
    assert(track.position == 0);
    assert(peak < 31000);
    assert(rms > 3500 && rms < 12500);
}

static void simulationFlagsMovementAndFiring(void) {
    initGame(&game, 3, FLEET_TIDELINE);
    tick(&game);
    assert(game.movingKinds & (1u << UNIT_DRILL));
    game.entities[4].x = 26; // Put a skimmer in range of the rival gate.
    tick(&game);
    assert(game.firingKinds & (1u << UNIT_SKIMMER));
    tick(&game);
    assert(!game.firingKinds); // Flags reset every tick.
}

static void everyCueIsAudibleAndEnds(void) {
    for (Cue cue = 0; cue < CUE_COUNT; cue++) {
        Effects effects = {0};
        triggerCue(&effects, cue);
        int peak = 0;
        for (int i = 0; i < SAMPLE_RATE; i++) {
            short frame[2] = {0};
            mixEffects(&effects, frame);
            if (abs(frame[0]) > peak) {
                peak = abs(frame[0]);
            }
            if (i > SAMPLE_RATE / 2) {
                assert(!frame[0] && !frame[1]);
            }
        }
        assert(peak > 300);
    }
}

static void acknowledgementsMatchSelection(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    Entity *firstSkimmer = &game.entities[3], *secondSkimmer = &game.entities[4];
    assert(firstSkimmer->kind == UNIT_SKIMMER && secondSkimmer->kind == UNIT_SKIMMER);
    firstSkimmer->selected = true;
    Effects radio = {0};
    acknowledge(&radio, &game, false, false);
    assert(radio.samplesLeft[CUE_ACK_SKIMMER] > 0);

    float firstPitch = radio.radioPitch;
    firstSkimmer->selected = false;
    secondSkimmer->selected = true;
    acknowledge(&radio, &game, true, false);
    assert(radio.radioPitch != firstPitch); // Each unit has its own voice.
    assert(radio.samplesLeft[CUE_ACK_SKIMMER] > 0);

    // A new recruit isn't selected just because the previous order used Select Army.
    acknowledge(&radio, &game, true, true);
    assert(radio.samplesLeft[CUE_ACK_SKIMMER] && !radio.samplesLeft[CUE_ACK_ARMY]);

    firstSkimmer->selected = secondSkimmer->selected = true;
    acknowledge(&radio, &game, true, false);
    assert(radio.samplesLeft[CUE_ACK_ARMY] > 0 && !radio.samplesLeft[CUE_ACK_SKIMMER]);

    firstSkimmer->selected = secondSkimmer->selected = false;
    game.entities[2].selected = true;
    acknowledge(&radio, &game, true, false);
    assert(radio.samplesLeft[CUE_ACK_DRILL] > 0);
}

static void radioRepliesSoundDistinct(void) {
    unsigned hashes[CUE_COUNT] = {0};
    for (Cue cue = CUE_ACK_CITADEL; cue <= CUE_ACK_ARMY; cue++) {
        Effects effects = {0};
        triggerCue(&effects, cue);
        for (int i = 0; i < SAMPLE_RATE / 2; i++) {
            short frame[2] = {0};
            mixEffects(&effects, frame);
            hashes[cue] = hashes[cue] * 31u + frame[0];
        }
        for (Cue earlier = CUE_ACK_CITADEL; earlier < cue; earlier++) {
            assert(hashes[earlier] != hashes[cue]);
        }
    }
}

// The duck after each kick should recover smoothly rather than in steps.
static void sidechainRecoversSmoothly(void) {
    for (int age = 1; age < SAMPLE_RATE / 4; age++) {
        assert(sidechainGain(age) > sidechainGain(age - 1));
    }
}

void testAudio(void) {
    sidechainRecoversSmoothly();
    acknowledgementsMatchSelection();
    radioRepliesSoundDistinct();
    simulationFlagsMovementAndFiring();
    everyCueIsAudibleAndEnds();
    soundtrackLoopsWithSteadyLevel();
}
