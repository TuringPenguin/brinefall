#ifndef BRINE_SCORE_H
#define BRINE_SCORE_H
#include "music.h"

// Timing shared by the songs, and each song's renderer. Private to src/audio.

enum {
    STEPS_PER_BAR = 16, // Sixteenth notes.
    THEME_BPM = 130,
    THEME_BARS = 64,
    OVERTURE_BPM = 84,
    OVERTURE_BARS = 32,
    ANTHEM_BARS = 64
};

// Where a sample falls in the arrangement.
typedef struct {
    int sampleIndex, step, stepInBar, bar, samplesPerStep;
    float stepDuration, stepSeconds, barSeconds, phraseSeconds; // A phrase is two bars.
} Position;

// Samples per sixteenth note, rounded to the nearest sample.
int audioSamplesPerStep(int bpm);
Position audioLocate(int sampleIndex, int bpm);
// Linear attack and release, clipped to full volume in between.
float audioEnvelope(float elapsed, float duration, float attack, float release);
// Deterministic white noise per sample.
float audioWhiteNoise(int sampleIndex);

int audioAnthemTempo(int anthem);

// Each adds one stereo frame, before the shared saturation, to out.
void audioThemeFrame(Band *band, int sampleIndex, float out[2]);
void audioOvertureFrame(Band *band, int sampleIndex, float out[2]);
void audioAnthemFrame(Band *band, int anthem, int sampleIndex, float out[2]);
#endif
