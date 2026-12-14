#include "ensemble.h"
#include <stdint.h>

static const float PI = 3.14159265f;

FilterOutput audioFilterStep(Filter *filter, float input, float cutoffHz, float damping) {
    float g = tanf(PI * fminf(cutoffHz, .45f * SAMPLE_RATE) / SAMPLE_RATE);
    float a1 = 1 / (1 + g * (g + damping)), a2 = g * a1, a3 = g * a2;
    float v3 = input - filter->ic2;
    float v1 = a1 * filter->ic1 + a2 * v3;
    float v2 = filter->ic2 + a2 * filter->ic1 + a3 * v3;
    filter->ic1 = 2 * v1 - filter->ic1;
    filter->ic2 = 2 * v2 - filter->ic2;
    return (FilterOutput){.low = v2, .band = v1, .high = input - damping * v1 - v2};
}

float audioSaw(float *phase, float hz) {
    float step = hz / SAMPLE_RATE, t = *phase, value = 2 * t - 1;
    if (t < step) {
        t /= step;
        value -= t + t - t * t - 1;
    } else if (t > 1 - step) {
        t = (t - 1) / step;
        value -= t * t + t + t + 1;
    }
    *phase += step;
    if (*phase >= 1) {
        *phase -= 1;
    }
    return value;
}

float audioSine(float *phase, float hz) {
    float value = sineCycles(*phase);
    *phase += hz / SAMPLE_RATE;
    if (*phase >= 1) {
        *phase -= 1;
    }
    return value;
}

// Moves a voice's pitch toward the note, starting there if the voice was silent.
static float glideTo(float *hz, float note, float rate) {
    float target = midiHz(note);
    *hz = *hz <= 0 ? target : *hz + rate * (target - *hz);
    return *hz;
}

static float advanceVibrato(float *phase, float rateHz) {
    *phase += rateHz / SAMPLE_RATE;
    if (*phase >= 1) {
        *phase -= 1;
    }
    return *phase;
}

// Soprano formant centres and levels, ordered so that open vowels sit together.
static const float vowelFormants[5][3] = {[VOWEL_A] = {800, 1150, 2900},
                                          [VOWEL_O] = {450, 800, 2830},
                                          [VOWEL_U] = {325, 700, 2530},
                                          [VOWEL_E] = {400, 1700, 2600},
                                          [VOWEL_I] = {280, 2100, 2900}};
static const float vowelLevels[5][3] = {[VOWEL_A] = {1, .5f, .14f},
                                        [VOWEL_O] = {1, .42f, .09f},
                                        [VOWEL_U] = {1, .27f, .06f},
                                        [VOWEL_E] = {1, .36f, .22f},
                                        [VOWEL_I] = {1, .26f, .14f}};
static const float formantWidthHz[3] = {90, 110, 140};

float audioShapeVowel(Throat *throat, float source, float vowel) {
    vowel = fminf(fmaxf(vowel, 0), 4);
    int lower = (int)vowel, upper = lower < 4 ? lower + 1 : 4;
    float blend = vowel - lower, sung = 0;
    for (int i = 0; i < 3; i++) {
        float centre =
            vowelFormants[lower][i] + blend * (vowelFormants[upper][i] - vowelFormants[lower][i]);
        float level =
            vowelLevels[lower][i] + blend * (vowelLevels[upper][i] - vowelLevels[lower][i]);
        float damping = formantWidthHz[i] / centre;
        sung +=
            level * damping * audioFilterStep(&throat->formant[i], source, centre, damping).band;
    }
    return sung;
}

void audioBowStrings(Strings *strings, const float notes[CHORD_NOTES], float brightness, float gain,
                     float out[2]) {
    static const float detune[3] = {-.0058f, 0, .0067f};
    static const float pan[3][2] = {{.85f, .3f}, {.6f, .6f}, {.3f, .85f}};
    float wobble = advanceVibrato(&strings->vibrato, 5.3f), sum[2] = {0, 0};
    for (int part = 0; part < CHORD_NOTES; part++) {
        if (notes[part] < 0) {
            continue;
        }
        float hz = glideTo(&strings->hz[part], notes[part], .0016f);
        for (int player = 0; player < 3; player++) {
            float vibrato = .0038f * sineCycles(wobble + player / 3.f + part / 7.f);
            float bowed =
                audioSaw(&strings->phase[part][player], hz * (1 + detune[player] + vibrato));
            sum[0] += pan[player][0] * bowed;
            sum[1] += pan[player][1] * bowed;
        }
    }
    float cutoff = 700 + 3600 * brightness;
    for (int side = 0; side < 2; side++) {
        out[side] +=
            gain * .2f * audioFilterStep(&strings->tone[side], sum[side], cutoff, 1.1f).low;
    }
}

void audioSingChoir(Choir *choir, const float notes[CHORD_NOTES], float vowel, float gain,
                    float out[2]) {
    float wobble = advanceVibrato(&choir->vibrato, 4.7f);
    float source[2] = {0, 0};
    for (int part = 0; part < CHORD_NOTES; part++) {
        if (notes[part] < 0) {
            continue;
        }
        float hz = glideTo(&choir->hz[part], notes[part], .0011f);
        for (int side = 0; side < 2; side++) {
            float drift = (side ? .0045f : -.0045f) + .005f * sineCycles(wobble + .4f * side);
            source[side] += audioSaw(&choir->phase[part][side], hz * (1 + drift));
        }
    }
    for (int side = 0; side < 2; side++) {
        // The second channel sings a slightly more open vowel for width.
        out[side] +=
            gain * audioShapeVowel(&choir->throat[side], source[side], vowel + .15f * side);
    }
}

float audioSing(Singer *singer, float note, float vowel, float glide, float vibratoDepth,
                float breath) {
    float wobble = advanceVibrato(&singer->vibrato, 5.6f);
    float hz = glideTo(&singer->hz, note, glide) * (1 + vibratoDepth * sineCycles(wobble));
    // Cheap noise from the phase keeps the voice deterministic without extra state.
    uint32_t bits = (uint32_t)(singer->phase * 16777216.f) * 0x9e3779b9u + (uint32_t)(hz * 97);
    bits = (bits ^ (bits >> 15)) * 0x85ebca6bu;
    float noise = (bits >> 8) / 8388608.f - 1;
    float source = audioSaw(&singer->phase, hz) + breath * noise;
    return audioShapeVowel(&singer->throat, source, vowel);
}

void audioBlowBrass(Brass *brass, const float notes[3], float blare, float gain, float out[2]) {
    float sum[2] = {0, 0};
    for (int part = 0; part < 3; part++) {
        if (notes[part] < 0) {
            continue;
        }
        float hz = glideTo(&brass->hz[part], notes[part], .004f);
        sum[0] += audioSaw(&brass->phase[part][0], hz * .9974f);
        sum[1] += audioSaw(&brass->phase[part][1], hz * 1.0031f);
    }
    float cutoff = 260 + 5200 * blare * blare;
    for (int side = 0; side < 2; side++) {
        float tone = audioFilterStep(&brass->tone[side], sum[side], cutoff, .85f).low;
        out[side] += gain * tanhf(.55f * tone);
    }
}

float audioTimpani(float note, float seconds) {
    float hz = midiHz(note);
    float phase = hz * (seconds + .07f * (1 - expf(-26 * seconds)) / 26);
    float body = sineCycles(phase) + .5f * sineCycles(1.5f * phase) * expf(-5 * seconds) +
                 .28f * sineCycles(1.99f * phase) * expf(-8 * seconds);
    return body * fminf(1, seconds / .0025f) * expf(-2.7f * seconds);
}

float audioSpiccato(float note, float seconds) {
    float phase = midiHz(note) * seconds, sum = 0;
    for (int harmonic = 1; harmonic <= 5; harmonic++) {
        sum += sineCycles(harmonic * phase) * expf(-4.f * harmonic * seconds) / harmonic;
    }
    return sum * fminf(1, seconds / .004f) * expf(-9 * seconds);
}

void audioReverberate(Hall *hall, float send, float out[2]) {
    static const int combLengths[HALL_COMBS] = {617, 677, 733, 787};
    static const int allpassLengths[HALL_ALLPASSES] = {307, 233};
    const int spread = 23;
    const float feedback = .83f, damping = .34f;
    for (int side = 0; side < 2; side++) {
        float wet = 0;
        for (int i = 0; i < HALL_COMBS; i++) {
            int *at = &hall->combAt[side][i];
            float *line = hall->comb[side][i], echoed = line[*at];
            float *filtered = &hall->combFilter[side][i];
            *filtered = echoed * (1 - damping) + *filtered * damping;
            line[*at] = send + feedback * *filtered;
            *at = (*at + 1) % (combLengths[i] + side * spread);
            wet += echoed;
        }
        for (int i = 0; i < HALL_ALLPASSES; i++) {
            int *at = &hall->allpassAt[side][i];
            float *line = hall->allpass[side][i], held = line[*at];
            line[*at] = wet + .5f * held;
            wet = held - wet;
            *at = (*at + 1) % (allpassLengths[i] + side * spread);
        }
        out[side] = .25f * wet;
    }
}

void audioScatterPhases(float *phases, int count, unsigned seed) {
    for (int i = 0; i < count; i++) {
        uint32_t bits = ((uint32_t)i + seed * 7919u) * 0x9e3779b9u;
        bits = (bits ^ (bits >> 16)) * 0x85ebca6bu;
        phases[i] = (bits >> 8) / 16777216.f;
    }
}
