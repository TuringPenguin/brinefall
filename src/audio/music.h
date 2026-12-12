#ifndef BRINE_MUSIC_H
#define BRINE_MUSIC_H
#include "synth.h"

enum {
    BPM = 130,
    STEPS_PER_BAR = 16, // Sixteenth notes.
    TRACK_BARS = 64,
    // Samples per sixteenth note, rounded to the nearest sample.
    SAMPLES_PER_STEP = (SAMPLE_RATE * 60 + 2 * BPM) / (4 * BPM),
    TRACK_SAMPLES = TRACK_BARS * STEPS_PER_BAR * SAMPLES_PER_STEP,
    ECHO_SAMPLES = 3 * SAMPLES_PER_STEP
};

typedef struct {
    int position;          // Sample index within the looping track.
    int kickAge, snareAge; // Samples since each drum last struck.
    float previousNoise, snareLevel;
    float echo[2][ECHO_SAMPLES], echoFilter[2];
} MusicState;

// Gain applied to everything but the drums, which dips right after each kick.
float sidechainGain(int samplesSinceKick);
// Renders the next stereo frame of the looping soundtrack.
void musicFrame(MusicState *track, short out[2]);
#endif
