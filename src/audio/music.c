#include "music.h"
#include <stdbool.h>
#include <stdint.h>

// A 130 BPM breakbeat in D: drums, a pedal bass, a plucked lead through a
// stereo echo, a slow pad and a second melody in the middle of the loop.

static const float D1_HZ = 36.7081f;

static float noteFrequency(int semitonesAboveD1) {
    return D1_HZ * exp2f(semitonesAboveD1 / 12.f);
}

// Linear attack and release, clipped to full volume in between.
static float envelope(float elapsed, float duration, float attack, float release) {
    return fminf(1, fminf(elapsed / attack, (duration - elapsed) / release));
}

// Where the current sample falls in the arrangement.
typedef struct {
    int sampleIndex, step, stepInBar, bar;
    float stepDuration, stepSeconds, barSeconds, phraseSeconds; // A phrase is two bars.
} Position;

static Position locate(int sampleIndex) {
    Position at = {.sampleIndex = sampleIndex, .step = sampleIndex / SAMPLES_PER_STEP};
    at.stepInBar = at.step % STEPS_PER_BAR;
    at.bar = at.step / STEPS_PER_BAR;
    at.stepDuration = SAMPLES_PER_STEP / (float)SAMPLE_RATE;
    at.stepSeconds = (sampleIndex % SAMPLES_PER_STEP) / (float)SAMPLE_RATE;
    at.barSeconds = at.stepInBar * at.stepDuration + at.stepSeconds;
    at.phraseSeconds = (at.bar % 2) * STEPS_PER_BAR * at.stepDuration + at.barSeconds;
    return at;
}

// Deterministic white noise per sample.
static float whiteNoise(int sampleIndex) {
    uint32_t bits = (uint32_t)sampleIndex * 0x9e3779b9u;
    bits = (bits ^ (bits >> 16)) * 0x85ebca6bu;
    return (bits >> 8) / 8388608.f - 1;
}

static void strikeDrums(MusicState *track, const Position *at) {
    // The backbeat stays put while the kick anticipates alternate beats.
    static const char *kickPatterns[] = {"x.....x.x..x....", "x..x....x.x....x", "x....x.x..x...x.",
                                         "x..x..x.x..x..x."};
    int bar = at->bar, step = at->stepInBar;
    int pattern = bar % 8 == 7 ? 3 : bar % 16 >= 8 ? 2 : bar % 2;
    if (kickPatterns[pattern][step] == 'x') {
        track->kickAge = 0;
    }
    bool backbeat = step == 4 || step == 12;
    bool ghostNote = (step == 15 && bar % 4 == 3) || (step == 9 && bar % 2);
    if (backbeat || ghostNote) {
        track->snareAge = 0;
        track->snareLevel = backbeat ? 1 : .31f;
    }
}

static float drums(MusicState *track, const Position *at, float noise, float highNoise) {
    if (at->stepSeconds == 0) {
        strikeDrums(track, at);
    }
    float kickSeconds = track->kickAge++ / (float)SAMPLE_RATE,
          snareSeconds = track->snareAge++ / (float)SAMPLE_RATE;
    float kickPhase = 49 * kickSeconds + 3.1f * (1 - expf(-72 * kickSeconds));
    float kick = 1.04f * tanhf(1.9f * sineCycles(kickPhase)) * expf(-10 * kickSeconds) +
                 .18f * noise * expf(-370 * kickSeconds);
    float snap = .63f * noise +
                 .53f * sineCycles(178 * snareSeconds + .64f * (1 - expf(-90 * snareSeconds))) *
                     expf(-12 * snareSeconds);
    float snare = track->snareLevel *
                  (snap * expf(-19 * snareSeconds) + .09f * highNoise * expf(-8 * snareSeconds));
    bool openHat = at->stepInBar % 4 == 2;
    float hatLevel = openHat ? .15f : at->stepInBar % 2 ? .054f : .086f;
    float hat = hatLevel * highNoise * expf(-(openHat ? 37 : 128) * at->stepSeconds);
    return kick + snare + hat;
}

float sidechainGain(int samplesSinceKick) {
    return 1 - .94f * expf(-18.f * samplesSinceKick / SAMPLE_RATE);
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
                envelope(at->barSeconds, STEPS_PER_BAR * at->stepDuration, .012f, .038f);
    float phase = noteFrequency(12 + root + pulseNotes[at->stepInBar]) * at->stepSeconds;
    float grit = sineCycles(phase + .12f * sineCycles(2 * phase) * expf(-18 * at->stepSeconds)) +
                 .35f * sineCycles(2 * phase) + .21f * sineCycles(3 * phase);
    float pulse = tanhf(grit * 1.5f) * envelope(at->stepSeconds, at->stepDuration, .003f, .017f) *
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
           envelope(at->stepSeconds, at->stepDuration, .002f, .018f) * expf(-21 * at->stepSeconds) *
           (.085f + .105f * swell);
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
           envelope(age, 2 * at->stepDuration, .012f, .055f) * expf(-7 * age);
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

void musicFrame(MusicState *track, short out[2]) {
    Position at = locate(track->position);
    track->position = (track->position + 1) % TRACK_SAMPLES;
    float noise = whiteNoise(at.sampleIndex), highNoise = noise - track->previousNoise;
    track->previousNoise = noise;

    float rhythm = drums(track, &at, noise, highNoise);
    float duck = sidechainGain(track->kickAge);
    float swell =
        .5f - .5f * sineCycles(at.step / 128.f + at.stepSeconds / (128 * at.stepDuration) + .25f);
    int root = chordRoot(&at);
    float pluck = pluckedLead(&at, swell);
    float padGain = (.037f + .036f * swell) *
                    envelope(at.phraseSeconds, 2 * STEPS_PER_BAR * at.stepDuration, .52f, .48f);
    float center = rhythm + duck * (bass(&at, root) + answerMelody(&at)) + cymbal(&at, highNoise);

    // The lead alternates sides every two steps and feeds a cross-coupled echo.
    int delayIndex = at.sampleIndex % ECHO_SAMPLES;
    int leadSide = (at.step / 2) % 2;
    for (int side = 0; side < 2; side++) {
        float direct = pluck * (leadSide == side ? 1 : .48f);
        float echo = track->echo[side][delayIndex];
        track->echoFilter[side] += .48f * (echo - track->echoFilter[side]);
        float mix = center + duck * (padGain * pad(&at, root, side) + direct +
                                     .64f * track->echoFilter[side]);
        out[side] = (short)(24800 * tanhf(1.02f * mix));
    }
    for (int side = 0; side < 2; side++) {
        track->echo[side][delayIndex] =
            pluck * (leadSide == side ? .38f : 1) + .51f * track->echoFilter[1 - side];
    }
}
