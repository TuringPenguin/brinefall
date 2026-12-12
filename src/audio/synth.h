#ifndef BRINE_SYNTH_H
#define BRINE_SYNTH_H
#include <math.h>

// Shared by music and effect synthesis. Output is 16-bit stereo.
enum { SAMPLE_RATE = 24000, SAMPLE_PEAK = 32767 };

// A sine wave with a period of one cycle, so callers can work in cycles rather than radians.
static inline float sineCycles(float cycles) {
    return sinf(6.2831853f * cycles);
}
#endif
