#include "score.h"
#include <stdbool.h>

// The menu overture: 84 BPM in D minor. Strings, a choir and a driving cello
// ostinato open the piece. A harp joins at bar 4, horns state the melody at
// bar 8 and a soprano takes it over at bar 16 above taiko drums and timpani.

enum {
    OVERTURE_STEP_SAMPLES = (SAMPLE_RATE * 60 + 2 * OVERTURE_BPM) / (4 * OVERTURE_BPM),
    HARP_ECHO_SAMPLES = 2 * OVERTURE_STEP_SAMPLES,
    D2 = 38,  // MIDI note.
    HOLD = 99 // Continues the previous melody note.
};

_Static_assert(HARP_ECHO_SAMPLES <= MAX_ECHO_SAMPLES, "The echo must fit its buffer");

// Each chord lasts two bars: Dm, Bb, F, C, Dm, Gm, Bb, A.
static const int roots[8] = {0, -4, 3, -2, 0, 5, -4, -5};
static const int thirds[8] = {3, 4, 4, 4, 3, 3, 4, 4};

// One note per half bar, in semitones above D4, over sixteen bars.
static const int melody[32] = {0,    7, HOLD, 5,    3,    HOLD, 2, 0,    -2,   3,   7,
                               HOLD, 5, HOLD, 2,    HOLD, 0,    7, 12,   HOLD, 10,  8,
                               7,    5, 3,    HOLD, 5,    3,    2, HOLD, 1,    HOLD};

static float barProgress(const Position *at) {
    return at->bar + at->barSeconds / (STEPS_PER_BAR * at->stepDuration);
}

// Rises from 0 to 1 over the bars [start, end).
static float rise(const Position *at, float start, float end) {
    return fminf(1, fmaxf(0, (barProgress(at) - start) / (end - start)));
}

static void strings(Band *band, const Position *at, int chord, float out[2]) {
    int root = roots[chord], third = thirds[chord];
    float top = D2 + 24 + root + third;
    float notes[CHORD_NOTES] = {D2 + 12 + root, D2 + 19 + root, top > 72 ? top - 12 : top,
                                D2 + 24 + root};
    float level = .55f + .45f * rise(at, 8, 16) - .2f * rise(at, 30, 32);
    audioBowStrings(&band->strings, notes, .25f + .5f * rise(at, 4, 20), .42f * level, out);
}

// "Oo" for the first half, opening to "ah" when the soprano enters.
static void choir(Band *band, const Position *at, int chord, float out[2]) {
    int root = roots[chord], third = thirds[chord];
    float top = D2 + 24 + root + third;
    float notes[CHORD_NOTES] = {D2 + 19 + root, D2 + 24 + root, top > 72 ? top - 12 : top, -1};
    float open = rise(at, 14, 17);
    audioSingChoir(&band->choir, notes, VOWEL_U * (1 - open), .42f + .25f * open, out);
}

// Eighth notes alternating between octaves, bowed short.
static float cello(const Position *at, int chord) {
    static const int offsets[8] = {0, 12, 0, 12, 7, 12, 0, 12};
    float age = (at->stepInBar % 2) * at->stepDuration + at->stepSeconds;
    float note = D2 - 12 + roots[chord] + (roots[chord] < -2 ? 12 : 0) + offsets[at->stepInBar / 2];
    float accent = at->stepInBar % 4 == 0 ? 1 : .7f;
    return .2f * accent * audioSpiccato(note, age);
}

// Sixteenth-note arpeggios climbing through the chord from bar 4.
static float harp(const Position *at, int chord) {
    if (at->bar < 4) {
        return 0;
    }
    int third = thirds[chord];
    const int shape[16] = {0,  7,  12, 12 + third, 19, 24, 24 + third, 19,
                           12, 19, 24, 24 + third, 31, 24, 19,         12 + third};
    float note = D2 + 12 + roots[chord] + shape[at->stepInBar];
    float phase = midiHz(note) * at->stepSeconds;
    float pluck = sineCycles(phase + .15f * sineCycles(2 * phase) * expf(-30 * at->stepSeconds));
    return (.045f + .035f * rise(at, 4, 12)) * pluck * fminf(1, at->stepSeconds / .002f) *
           expf(-7 * at->stepSeconds);
}

// The melody note for this half bar, and how long ago it began.
static int melodyNote(const Position *at, float *age) {
    int slot = ((at->bar - 8) % 16) * 2 + at->stepInBar / 8;
    float halfBar = 8 * at->stepDuration;
    *age = (at->stepInBar % 8) * at->stepDuration + at->stepSeconds;
    while (melody[slot] == HOLD) {
        slot--;
        *age += halfBar;
    }
    return melody[slot];
}

static void soloists(Band *band, const Position *at, float out[2], float *send) {
    if (at->bar < 8) {
        return;
    }
    float age;
    int note = melodyNote(at, &age);
    bool hornsPlay = at->bar < 16 || at->bar >= 24;
    if (hornsPlay) {
        float blare = (.5f + .35f * expf(-2.5f * age)) * fminf(1, age / .09f);
        float notes[3] = {D2 + 12 + note, D2 + 24 + note, -1};
        float level = at->bar < 16 ? .2f : .13f;
        audioBlowBrass(&band->brass, notes, blare, level * blare, out);
    }
    if (at->bar >= 16) {
        static const int vowels[4] = {VOWEL_A, VOWEL_O, VOWEL_A, VOWEL_E};
        int slot = ((at->bar - 8) % 16) * 2 + at->stepInBar / 8;
        float gate = at->bar == 31 && at->stepInBar >= 12 ? 0 : 1;
        band->singerLevel += .0015f * (gate - band->singerLevel);
        float vibrato = .0035f + .006f * fminf(1, age / 1.2f);
        float voice =
            audioSing(&band->singer, D2 + 36 + note, vowels[slot % 4], .0012f, vibrato, .08f);
        float sung = 1.1f * band->singerLevel * voice;
        out[0] += .8f * sung;
        out[1] += .8f * sung;
        *send += sung;
    }
}

// Taiko on a dotted pulse in the second half, timpani on every fourth downbeat and a
// roll into bars 16 and 0.
static float percussion(Band *band, const Position *at, int chord) {
    static const char taiko[] = "x.....x...x.....";
    bool downbeat = at->stepSeconds == 0;
    if (downbeat && at->bar >= 16 && taiko[at->stepInBar] == 'x') {
        band->kickAge = 0;
    }
    int quarterStep = at->samplesPerStep / 2;
    bool roll = (at->bar == 15 || at->bar == 31) && at->stepInBar >= 4 &&
                at->sampleIndex % quarterStep == 0;
    bool stroke = downbeat && at->stepInBar == 0 && at->bar % 4 == 0 && at->bar >= 4;
    if (roll || stroke) {
        band->timpaniAge = 0;
        band->timpaniLevel = stroke ? 1 : .2f + .06f * (at->stepInBar - 4);
        band->timpaniNote = D2 + roots[chord] + (roots[chord] > 2 ? -12 : 0);
    }
    float kickSeconds = band->kickAge++ / (float)SAMPLE_RATE;
    float boom = sineCycles(52 * kickSeconds + 2.4f * (1 - expf(-40 * kickSeconds)));
    float drum = .55f * boom * expf(-6 * kickSeconds) * fminf(1, kickSeconds / .002f);
    return drum + .42f * band->timpaniLevel *
                      audioTimpani(band->timpaniNote, band->timpaniAge++ / (float)SAMPLE_RATE);
}

void audioOvertureFrame(Band *band, int sampleIndex, float out[2]) {
    Position at = audioLocate(sampleIndex, OVERTURE_BPM);
    int chord = (at.bar / 2) % 8;

    float orchestra[2] = {0, 0}, solo[2] = {0, 0}, soloSend = 0;
    strings(band, &at, chord, orchestra);
    choir(band, &at, chord, orchestra);
    soloists(band, &at, solo, &soloSend);
    float low = cello(&at, chord) + percussion(band, &at, chord);
    float plucked = harp(&at, chord);

    float hall[2];
    audioReverberate(&band->hall,
                     .5f * (orchestra[0] + orchestra[1] + solo[0] + solo[1]) + soloSend + plucked +
                         .3f * low,
                     hall);

    int delayIndex = at.sampleIndex % HARP_ECHO_SAMPLES;
    int harpSide = (at.step / 4) % 2;
    for (int side = 0; side < 2; side++) {
        float echo = band->echo[side][delayIndex];
        band->echoFilter[side] += .3f * (echo - band->echoFilter[side]);
        out[side] += low + orchestra[side] + solo[side] + .55f * hall[side] +
                     plucked * (harpSide == side ? 1 : .5f) + .5f * band->echoFilter[side];
    }
    for (int side = 0; side < 2; side++) {
        band->echo[side][delayIndex] =
            plucked * (harpSide == side ? .3f : .8f) + .45f * band->echoFilter[1 - side];
    }
}
