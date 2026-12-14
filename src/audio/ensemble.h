#ifndef BRINE_ENSEMBLE_H
#define BRINE_ENSEMBLE_H
#include "synth.h"

// The soundtrack's instruments. Sustained voices keep running phases so chord
// changes glide instead of clicking. Everything here is private to src/audio,
// but MusicState embeds it, so the layout is public.

enum {
    CHORD_NOTES = 4,
    MAX_ECHO_SAMPLES = SAMPLE_RATE / 2,
    HALL_COMBS = 4,
    HALL_COMB_MAX = 820,
    HALL_ALLPASSES = 2,
    HALL_ALLPASS_MAX = 340
};

// Oscillators that advance a phase in cycles. The sawtooth is band-limited: a
// polynomial correction softens the jump each cycle.
float audioSaw(float *phase, float hz);
float audioSine(float *phase, float hz);

// A topology-preserving state variable filter.
typedef struct {
    float ic1, ic2;
} Filter;

typedef struct {
    float low, band, high;
} FilterOutput;

// Damping is the reciprocal of resonance: 2 is gentle, .1 rings.
FilterOutput audioFilterStep(Filter *filter, float input, float cutoffHz, float damping);

// Three formant resonators that turn a buzzing source into a sung vowel.
typedef struct {
    Filter formant[3];
} Throat;

// Vowel positions. Fractions blend neighbouring vowels, so A to O to U is a smooth darkening.
enum { VOWEL_A, VOWEL_O, VOWEL_U, VOWEL_E, VOWEL_I };

float audioShapeVowel(Throat *throat, float source, float vowel);

// A section of CHORD_NOTES parts, each played by three slightly detuned players.
typedef struct {
    float hz[CHORD_NOTES], phase[CHORD_NOTES][3], vibrato;
    Filter tone[2];
} Strings;

// Adds the section to out. Notes are MIDI numbers; a negative note rests that part.
void audioBowStrings(Strings *strings, const float notes[CHORD_NOTES], float brightness, float gain,
                     float out[2]);

typedef struct {
    float hz[CHORD_NOTES], phase[CHORD_NOTES][2], vibrato;
    Throat throat[2];
} Choir;

void audioSingChoir(Choir *choir, const float notes[CHORD_NOTES], float vowel, float gain,
                    float out[2]);

// A solo voice that glides between notes. Glide is the fraction of the way to the
// new pitch covered each sample.
typedef struct {
    float hz, phase, vibrato;
    Throat throat;
} Singer;

float audioSing(Singer *singer, float note, float vowel, float glide, float vibratoDepth,
                float breath);

// Paired saws per note through a filter that opens as the players blow harder.
typedef struct {
    float hz[3], phase[3][2];
    Filter tone[2];
} Brass;

void audioBlowBrass(Brass *brass, const float notes[3], float blare, float gain, float out[2]);

// A tuned drum struck `seconds` ago.
float audioTimpani(float note, float seconds);
// A short bowed or plucked string note, struck `seconds` ago.
float audioSpiccato(float note, float seconds);

// A small stereo hall reverb fed by a mono send.
typedef struct {
    float comb[2][HALL_COMBS][HALL_COMB_MAX], combFilter[2][HALL_COMBS];
    float allpass[2][HALL_ALLPASSES][HALL_ALLPASS_MAX];
    int combAt[2][HALL_COMBS], allpassAt[2][HALL_ALLPASSES];
} Hall;

void audioReverberate(Hall *hall, float send, float out[2]);

// Starts every sustained voice at a different phase so unison parts do not flange.
void audioScatterPhases(float *phases, int count, unsigned seed);
#endif
