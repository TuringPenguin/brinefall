#include "score.h"
#include <stdbool.h>

// The battle theme: a 130 BPM breakbeat in D. Drums, a pedal bass, a plucked
// lead through a stereo echo, a slow pad and a second melody in the middle of
// the loop. A string section doubles the pad, horns mark each eight bars and
// swell under the second half, timpani roll into every fill bar and a wordless
// choir carries the middle of the loop.

enum {
    THEME_STEP_SAMPLES = (SAMPLE_RATE * 60 + 2 * THEME_BPM) / (4 * THEME_BPM),
    THEME_ECHO_SAMPLES = 3 * THEME_STEP_SAMPLES,
    D1 = 26 // MIDI note.
};

_Static_assert(THEME_ECHO_SAMPLES <= MAX_ECHO_SAMPLES, "The echo must fit its buffer");

static float noteFrequency(int semitonesAboveD1) {
    return midiHz(D1 + semitonesAboveD1);
}

static void strikeDrums(Band *band, const Position *at) {
    // The backbeat stays put while the kick anticipates alternate beats.
    static const char *kickPatterns[] = {"x.....x.x..x....", "x..x....x.x....x", "x....x.x..x...x.",
                                         "x..x..x.x..x..x."};
    int bar = at->bar, step = at->stepInBar;
    int pattern = bar % 8 == 7 ? 3 : bar % 16 >= 8 ? 2 : bar % 2;
    if (kickPatterns[pattern][step] == 'x') {
        band->kickAge = 0;
    }
    bool backbeat = step == 4 || step == 12;
    bool ghostNote = (step == 15 && bar % 4 == 3) || (step == 9 && bar % 2);
    if (backbeat || ghostNote) {
        band->snareAge = 0;
        band->snareLevel = backbeat ? 1 : .31f;
    }
}

static float drums(Band *band, const Position *at, float noise, float highNoise) {
    if (at->stepSeconds == 0) {
        strikeDrums(band, at);
    }
    float kickSeconds = band->kickAge++ / (float)SAMPLE_RATE,
          snareSeconds = band->snareAge++ / (float)SAMPLE_RATE;
    float kickPhase = 49 * kickSeconds + 3.1f * (1 - expf(-72 * kickSeconds));
    float kick = 1.04f * tanhf(1.9f * sineCycles(kickPhase)) * expf(-10 * kickSeconds) +
                 .18f * noise * expf(-370 * kickSeconds);
    float snap = .63f * noise +
                 .53f * sineCycles(178 * snareSeconds + .64f * (1 - expf(-90 * snareSeconds))) *
                     expf(-12 * snareSeconds);
    float snare = band->snareLevel *
                  (snap * expf(-19 * snareSeconds) + .09f * highNoise * expf(-8 * snareSeconds));
    bool openHat = at->stepInBar % 4 == 2;
    float hatLevel = openHat ? .15f : at->stepInBar % 2 ? .054f : .086f;
    float hat = hatLevel * highNoise * expf(-(openHat ? 37 : 128) * at->stepSeconds);
    return kick + snare + hat;
}

// Bass roots change every two bars, in semitones above D1.
static int chordRoot(const Position *at) {
    static const int roots[] = {0, 0, -2, 3, 0, 5, -2, -5};
    return roots[(at->bar / 2) % 8];
}

// A sustained sub note under a gritty sixteenth-note pulse.
static float bass(const Position *at, int root) {
    static const int pulseNotes[] = {0, 0, 12, 0, 0, 7, 0, 12, 0, 0, 10, 0, 0, 12, 7, 0};
    float subPhase = noteFrequency(root < 0 ? root + 12 : root) * at->barSeconds;
    float sub = .38f * sineCycles(subPhase) *
                audioEnvelope(at->barSeconds, STEPS_PER_BAR * at->stepDuration, .012f, .038f);
    float phase = noteFrequency(12 + root + pulseNotes[at->stepInBar]) * at->stepSeconds;
    float grit = sineCycles(phase + .12f * sineCycles(2 * phase) * expf(-18 * at->stepSeconds)) +
                 .35f * sineCycles(2 * phase) + .21f * sineCycles(3 * phase);
    float pulse = tanhf(grit * 1.5f) *
                  audioEnvelope(at->stepSeconds, at->stepDuration, .003f, .017f) *
                  expf(-6 * at->stepSeconds);
    int step = at->stepInBar;
    return sub + pulse * (step % 4 == 2 ? .57f : step % 2 ? .37f : .26f);
}

// Short glassy notes that leave holes for the drums. Swell slowly raises their level.
static float pluckedLead(const Position *at, float swell) {
    static const int notes[] = {12, -1, -1, 19, -1, -1, 14, -1, 15, -1, 12, -1, -1, 7, -1, 10};
    int note = notes[(at->stepInBar + (at->bar % 4 == 3 ? 8 : 0)) % STEPS_PER_BAR];
    if (note < 0) {
        return 0;
    }
    float phase = noteFrequency(24 + note + (at->bar % 16 >= 12 ? 12 : 0)) * at->stepSeconds;
    return (sineCycles(phase + .18f * sineCycles(3 * phase) * expf(-44 * at->stepSeconds)) +
            .24f * sineCycles(2 * phase)) *
           audioEnvelope(at->stepSeconds, at->stepDuration, .002f, .018f) *
           expf(-21 * at->stepSeconds) * (.085f + .105f * swell);
}

// A lower ostinato that enters in the middle of the loop and recedes before the end.
static float answerMelody(const Position *at) {
    static const int degrees[] = {7, 10, 12, 14, 12, 7, 5, 3};
    if (at->bar < 16 || at->bar >= 60) {
        return 0;
    }
    float age = (at->stepInBar % 2) * at->stepDuration + at->stepSeconds;
    int degree = degrees[(at->stepInBar / 2 + (at->bar / 4) % 8) % 8];
    float phase = noteFrequency(19 + degree) * age;
    float gain = at->bar < 32 ? .072f : at->bar < 48 ? .13f : .094f;
    return gain *
           (sineCycles(phase) + .42f * sineCycles(phase * 1.005f) + .22f * sineCycles(phase * 3)) *
           audioEnvelope(age, 2 * at->stepDuration, .012f, .055f) * expf(-7 * age);
}

// A crash at the start of every eight bars.
static float cymbal(const Position *at, float highNoise) {
    float sinceCrash = (at->bar % 8) * STEPS_PER_BAR * at->stepDuration + at->barSeconds;
    return .105f * highNoise * expf(-4 * sinceCrash);
}

// A three-note pad, detuned slightly differently in each channel.
static float pad(const Position *at, int root, int side) {
    float drift = side ? 1.003f : .997f;
    return sineCycles(noteFrequency(24 + root) * at->phraseSeconds * drift) +
           sineCycles(noteFrequency(31 + root) * at->phraseSeconds) +
           sineCycles(noteFrequency(38) * at->phraseSeconds / drift);
}

// Rises from `from` to 1 over the bars [start, end), then holds.
static float ramp(const Position *at, int start, int end, float from) {
    float bars = (at->bar - start) + at->barSeconds / (STEPS_PER_BAR * at->stepDuration);
    return from + (1 - from) * fminf(1, fmaxf(0, bars / (end - start)));
}

// Strings double the pad's open fifths an octave apart, under the E pedal.
static void strings(Band *band, const Position *at, int root, float swell, float out[2]) {
    float notes[CHORD_NOTES] = {D1 + 24 + root, D1 + 31 + root, D1 + 36 + root, D1 + 38};
    float section = at->bar < 32 ? ramp(at, 0, 32, .45f) : at->bar < 56 ? 1 : .7f;
    audioBowStrings(&band->strings, notes, .2f + .4f * swell, (.32f + .2f * swell) * section, out);
}

// A wordless choir from bar 16, drifting between "ah" and "oh" over eight bars.
static void choir(Band *band, const Position *at, int root, float out[2]) {
    if (at->bar < 16 || at->bar >= 62) {
        return;
    }
    float notes[CHORD_NOTES] = {D1 + 31 + root, D1 + 36 + root, D1 + 38, -1};
    float level = fminf(ramp(at, 16, 18, 0), at->bar < 58 ? 1 : 1 - ramp(at, 58, 62, 0));
    float cycle = (at->bar % 8) / 8.f + at->barSeconds / (8 * STEPS_PER_BAR * at->stepDuration);
    float vowel = VOWEL_O * (.5f - .5f * sineCycles(cycle + .25f));
    audioSingChoir(&band->choir, notes, vowel, .5f * level, out);
}

// Horns stab with each crash and swell through every chord of the second half.
static void horns(Band *band, const Position *at, int root, float out[2]) {
    float sinceCrash = (at->bar % 8) * STEPS_PER_BAR * at->stepDuration + at->barSeconds;
    float stab = expf(-2.4f * sinceCrash) * fminf(1, sinceCrash / .01f);
    float phraseLength = 2 * STEPS_PER_BAR * at->stepDuration;
    float hold = at->bar >= 32 && at->bar < 56
                     ? .75f * audioEnvelope(at->phraseSeconds, phraseLength, .9f, .35f)
                     : 0;
    float blare = fmaxf(stab, hold);
    if (blare <= 0) {
        return;
    }
    float notes[3] = {D1 + 12 + root, D1 + 19 + root, D1 + 24 + root};
    audioBlowBrass(&band->brass, notes, blare, .24f * blare, out);
}

// A single stroke on each crash and a crescendo roll through the second half of every fill bar.
static float drumRoll(Band *band, const Position *at, int root) {
    int halfStep = at->samplesPerStep / 2;
    bool onHalfStep = at->sampleIndex % halfStep == 0;
    bool crash = at->bar % 8 == 0 && at->step % STEPS_PER_BAR == 0 && at->stepSeconds == 0;
    bool roll = at->bar % 8 == 7 && at->stepInBar >= 8 && onHalfStep;
    if (crash || roll) {
        band->timpaniAge = 0;
        band->timpaniLevel = crash ? 1 : .25f + .055f * (at->stepInBar - 8);
        band->timpaniNote = D1 + 12 + (root > 4 ? root - 12 : root);
    }
    return .42f * band->timpaniLevel *
           audioTimpani(band->timpaniNote, band->timpaniAge++ / (float)SAMPLE_RATE);
}

void audioThemeFrame(Band *band, int sampleIndex, float out[2]) {
    Position at = audioLocate(sampleIndex, THEME_BPM);
    float noise = audioWhiteNoise(at.sampleIndex), highNoise = noise - band->previousNoise;
    band->previousNoise = noise;

    float rhythm = drums(band, &at, noise, highNoise);
    float duck = sidechainGain(band->kickAge);
    float swell =
        .5f - .5f * sineCycles(at.step / 128.f + at.stepSeconds / (128 * at.stepDuration) + .25f);
    int root = chordRoot(&at);
    float pluck = pluckedLead(&at, swell);
    float padGain =
        (.037f + .036f * swell) *
        audioEnvelope(at.phraseSeconds, 2 * STEPS_PER_BAR * at.stepDuration, .52f, .48f);
    float center = rhythm + duck * (bass(&at, root) + answerMelody(&at)) + cymbal(&at, highNoise) +
                   drumRoll(band, &at, root);

    float orchestra[2] = {0, 0};
    strings(band, &at, root, swell, orchestra);
    choir(band, &at, root, orchestra);
    horns(band, &at, root, orchestra);
    float hall[2];
    audioReverberate(&band->hall, .5f * (orchestra[0] + orchestra[1]) + .4f * pluck, hall);

    // The lead alternates sides every two steps and feeds a cross-coupled echo.
    int delayIndex = at.sampleIndex % THEME_ECHO_SAMPLES;
    int leadSide = (at.step / 2) % 2;
    for (int side = 0; side < 2; side++) {
        float direct = pluck * (leadSide == side ? 1 : .48f);
        float echo = band->echo[side][delayIndex];
        band->echoFilter[side] += .48f * (echo - band->echoFilter[side]);
        float mix =
            center + duck * (padGain * pad(&at, root, side) + direct +
                             .64f * band->echoFilter[side] + orchestra[side] + .45f * hall[side]);
        out[side] += 1.02f * mix;
    }
    for (int side = 0; side < 2; side++) {
        band->echo[side][delayIndex] =
            pluck * (leadSide == side ? .38f : 1) + .51f * band->echoFilter[1 - side];
    }
}
