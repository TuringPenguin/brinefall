#include "score.h"
#include <stdbool.h>

// One drum and bass anthem per operation. They share an arrangement and an
// instrument rack. Each table entry gives its own key, mode, chords, breakbeat,
// bass voice, sung hook, brass parts and string figure.
//
// Bars  0-7   intro: muffled drums, strings, a low choir and timpani.
// Bars  8-15  build: the drum filter opens and the hook enters, then a snare roll.
// Bars 16-31  drop: full breakbeat, bass, chopped vocal hook and brass stabs.
// Bars 32-39  break: no kit; strings, choir, timpani, brass and the hook sung legato.
// Bars 40-55  lift: the drop again with a brass counter-melody and string figure.
// Bars 56-63  outro: the drum filter closes again so the loop rejoins the intro.

typedef enum { BASS_REESE, BASS_WOBBLE, BASS_GROWL, BASS_SUB } BassVoice;

typedef enum {
    SECTION_INTRO,
    SECTION_BUILD,
    SECTION_DROP,
    SECTION_BREAK,
    SECTION_LIFT,
    SECTION_OUTRO
} Section;

enum { PATTERN_STEPS = 2 * STEPS_PER_BAR };

// Patterns span two bars of sixteenths unless noted. Kick and snare use 'x' for a
// strike and 'g' for a ghost note. Bass uses 'x' for the chord root, 'o' for its
// octave and 'f' for its fifth. Melodies use scale degrees '0' to '9' and 'a' to
// 'c' for ten to twelve. In every pattern '.' holds and '-' rests.
typedef struct {
    int bpm;
    int tonic;          // MIDI note of the bass tonic, from E1 (28) to D#2 (39).
    const int *scale;   // Semitones of the seven degrees above the tonic.
    int progression[8]; // Scale degree of each two-bar chord across sixteen bars.
    const char *kick, *snare, *bass;
    BassVoice bassVoice;
    int wobbleSteps; // Sixteenths per wobble or growl cycle.
    const char *hook, *vowels;
    const char *stabs, *answer; // Brass chords for the drop, a brass line for the lift.
    const char *figure;         // One bar of chord tones '0' to '3' for short strings.
    float brightness;
} Anthem;

static const int AEOLIAN[7] = {0, 2, 3, 5, 7, 8, 10};
static const int DORIAN[7] = {0, 2, 3, 5, 7, 9, 10};
static const int PHRYGIAN[7] = {0, 1, 3, 5, 7, 8, 10};
static const int HARMONIC[7] = {0, 2, 3, 5, 7, 8, 11};
static const int MIXOLYDIAN[7] = {0, 2, 4, 5, 7, 9, 10};

#define TWO_STEP_KICK                                                                              \
    "x.........x....."                                                                             \
    "..x.......x....."
#define TWO_STEP_SNARE                                                                             \
    "....x.......x..."                                                                             \
    "....x.......x..."
#define ROLLER_KICK                                                                                \
    "x.........x.x..."                                                                             \
    "x.....x...x....."
#define ROLLER_SNARE                                                                               \
    "....x..g....x..."                                                                             \
    "....x.......x.g."
#define AMEN_KICK                                                                                  \
    "x.x.......xx...."                                                                             \
    "..x.......x....."
#define AMEN_SNARE                                                                                 \
    "....x..g.g..x..g"                                                                             \
    ".g..x..g.g..x..."
#define JUMP_UP_KICK                                                                               \
    "x..x......x..x.."                                                                             \
    "x.....x...x....."
#define JUMP_UP_SNARE                                                                              \
    "....x.......x..."                                                                             \
    "....x.....g.x..."
#define HALF_TIME_KICK                                                                             \
    "x.........x....."                                                                             \
    "x.x.......x....."
#define HALF_TIME_SNARE                                                                            \
    "........x......."                                                                             \
    "........x.....g."
#define STEPPER_KICK                                                                               \
    "x.......x.x....."                                                                             \
    "x......x..x....."
#define STEPPER_SNARE                                                                              \
    "....x.......x..g"                                                                             \
    "....x..g....x..."

static const Anthem anthems[OPERATION_COUNT] = {
    // First yield, meadow: Green Signal.
    {172,
     33,
     AEOLIAN,
     {0, 5, 2, 6, 0, 5, 3, 4},
     TWO_STEP_KICK,
     TWO_STEP_SNARE,
     "x.......x.o.-.x."
     "x.......x...o.x.",
     BASS_REESE,
     8,
     "4.3.2.0.--2.4..."
     "7.6.4...2...0..-",
     "aoea",
     "x.........x....."
     "x.....x...x.....",
     "7.......6...4..."
     "2.......4...6.--",
     "0121312101213121",
     .6f},
    // Hold the pass, taiga: Pinewatch.
    {174,
     30,
     DORIAN,
     {0, 3, 0, 6, 5, 3, 4, 4},
     ROLLER_KICK,
     ROLLER_SNARE,
     "x.....x.x.....x."
     "x.....x...o.x...",
     BASS_WOBBLE,
     2,
     "0.2.3.--4...3.2."
     "0...--..7.5.4.3.",
     "oaeo",
     "x.....x.......x."
     "..x.....x.......",
     "4...5...7......."
     "9...7...5...4.--",
     "0-1-2-3-2-1-0-1-",
     .4f},
    // Breakwater, tidal flats: Undertow.
    {176,
     28,
     HARMONIC,
     {0, 0, 5, 5, 3, 3, 4, 4},
     AMEN_KICK,
     AMEN_SNARE,
     "x...x...x.x.x..."
     "x.......o.x.x.-.",
     BASS_REESE,
     16,
     "0.4.7.6.4...2.3."
     "4...2...0.6.0...",
     "aiao",
     "x...x.....x....."
     "x.....x.x.......",
     "7...........6..."
     "4.......3...2.--",
     "0120312031203120",
     .5f},
    // Split ridge, mesa: Red Strata.
    {170,
     35,
     PHRYGIAN,
     {0, 1, 0, 6, 0, 1, 5, 4},
     JUMP_UP_KICK,
     JUMP_UP_SNARE,
     "x..x......x..x.."
     "x.....o...x.x...",
     BASS_GROWL,
     4,
     "0.1.0.--3.2.1.0."
     "4...3.1.0...-...",
     "eaoa",
     "x..x......x..x.."
     "x.....x...x.....",
     "4.......5...4..."
     "3.......1...0.--",
     "0-0-1-2-0-0-3-2-",
     .55f},
    // Salt rush, salt pan: White Heat.
    {175,
     37,
     AEOLIAN,
     {0, 6, 5, 6, 0, 6, 5, 4},
     STEPPER_KICK,
     STEPPER_SNARE,
     "x.......x.x....."
     "x......x..x...o.",
     BASS_WOBBLE,
     3,
     "7...6.4.--4.6.7."
     "9...7...6.4.2...",
     "ieao",
     "x.......x.x....."
     "x......x..x.....",
     "2...4...6...4..."
     "2...0.......-...",
     "3210321032103210",
     .8f},
    // Crosswind, steppe: Open Sky.
    {173,
     31,
     MIXOLYDIAN,
     {0, 6, 3, 0, 0, 6, 3, 4},
     TWO_STEP_KICK,
     TWO_STEP_SNARE,
     "x.........x....."
     "x.....x...x...o.",
     BASS_SUB,
     8,
     "4.5.4.2.0...2.4."
     "5...4...2...----",
     "oaoe",
     "x.........x....."
     "......x...x.....",
     "7...9...7...5..."
     "4...5...4...2.--",
     "0213021302130213",
     .7f},
    // Gatehouse, jungle: Vine Gate.
    {172,
     34,
     DORIAN,
     {0, 0, 3, 3, 6, 6, 2, 4},
     AMEN_KICK,
     AMEN_SNARE,
     "x.x.......xx...."
     "..x.......x.o...",
     BASS_REESE,
     8,
     "0.0.2.3.--5.3.2."
     "0.......--3.2.0.",
     "aeoa",
     "x.x.......x....."
     "..x.......x.x...",
     "5...4...3......."
     "2...3...4...5.--",
     "0-2-1-3-0-2-1-3-",
     .45f},
    // Dry basin, scrubland: Dust Choir.
    {174,
     29,
     AEOLIAN,
     {0, 5, 3, 4, 0, 5, 6, 4},
     HALF_TIME_KICK,
     HALF_TIME_SNARE,
     "x.........x....."
     "x.x.......x...o.",
     BASS_GROWL,
     2,
     "0...2...3...4..."
     "3...2...0.......",
     "ouao",
     "x.........x....."
     "x.x.......x.....",
     "7.......8......."
     "7.......4.....--",
     "0--1--2--3--2--1",
     .35f},
    // Iron tide, glacier: Cold Iron.
    {176,
     36,
     HARMONIC,
     {0, 3, 4, 0, 5, 3, 4, 4},
     ROLLER_KICK,
     ROLLER_SNARE,
     "x.....x.x......."
     "x.....x...x.o.x.",
     BASS_REESE,
     4,
     "4.4.4.3.2.3.4..."
     "6...4...2...0...",
     "aeia",
     "x.....x.......x."
     "x.....x...x.....",
     "0...2...4...6..."
     "7.......6.....--",
     "0123012301232101",
     .75f},
    // Pincer, autumn woods: Ember Leaves.
    {171,
     39,
     DORIAN,
     {0, 3, 2, 3, 0, 3, 6, 4},
     STEPPER_KICK,
     STEPPER_SNARE,
     "x.......x.x....."
     "x......x..x.....",
     BASS_SUB,
     8,
     "2.3.4...2.0.--0."
     "6.5.4...3.2...--",
     "aoie",
     "x.......x.x....."
     "x......x..x.....",
     "4.......5...6..."
     "7.......5.....--",
     "1-2-3-2-1-2-3-0-",
     .6f},
    // Deep vein, fungal caverns: Spore Light.
    {174,
     32,
     PHRYGIAN,
     {0, 1, 6, 1, 0, 1, 5, 6},
     JUMP_UP_KICK,
     JUMP_UP_SNARE,
     "x..x......x..x.."
     "x.....x...x..o..",
     BASS_WOBBLE,
     2,
     "0.1.3.1.0...--4."
     "3.1.0...-...1.0.",
     "uoae",
     "x..x......x..x.."
     "x.....x...x.....",
     "4...3...1...0..."
     "1.......0.....--",
     "0-1-0-2-0-1-0-3-",
     .3f},
    // Black surge, volcanic: Magma Choir.
    {175,
     28,
     PHRYGIAN,
     {0, 1, 0, 1, 5, 6, 1, 0},
     HALF_TIME_KICK,
     HALF_TIME_SNARE,
     "x.x.......x....."
     "x.x.......x.x.o.",
     BASS_GROWL,
     4,
     "7.......8...7..."
     "5.......4...----",
     "aoua",
     "x.x.......x....."
     "x.........x.x...",
     "0...1...0...6..."
     "5.......4.....--",
     "0-0-1-0-2-0-1-0-",
     .5f},
    // Last light, lunar: Last Light. The chords and hook quote the battle theme.
    {174,
     38,
     AEOLIAN,
     {0, 0, 6, 2, 0, 3, 6, 4},
     AMEN_KICK,
     AMEN_SNARE,
     "x.....x.x..x...."
     "x..x....x.x....x",
     BASS_REESE,
     8,
     "7..b..8.9.7..4.6"
     "9.8.7...4...6...",
     "aoae",
     "x.........x....."
     "x.....x...x.....",
     "0.......4......."
     "2...1...0.....--",
     "0123210301232103",
     .65f},
};

int audioAnthemTempo(int anthem) {
    return anthems[anthem].bpm;
}

static Section sectionAt(int bar) {
    return bar < 8    ? SECTION_INTRO
           : bar < 16 ? SECTION_BUILD
           : bar < 32 ? SECTION_DROP
           : bar < 40 ? SECTION_BREAK
           : bar < 56 ? SECTION_LIFT
                      : SECTION_OUTRO;
}

static int degreeSemitones(const int *scale, int degree) {
    int octave = degree >= 0 ? degree / 7 : -((6 - degree) / 7);
    return 12 * octave + scale[degree - 7 * octave];
}

static int melodyDegree(char symbol) {
    return symbol >= 'a' ? 10 + symbol - 'a' : symbol - '0';
}

static bool isOnset(char symbol) {
    return symbol != '.' && symbol != '-' && symbol != '\0';
}

// The symbol sounding at `step` of a two-bar pattern, how many steps ago it began
// and how many notes came before it.
typedef struct {
    char symbol;
    int since, index;
    bool releasing; // The next step starts a new note or a rest.
} Held;

static Held heldAt(const char *pattern, int step) {
    int at = step % PATTERN_STEPS;
    Held held = {.symbol = '-'};
    for (int back = 0; back < PATTERN_STEPS; back++) {
        int i = (at - back + PATTERN_STEPS) % PATTERN_STEPS;
        if (pattern[i] != '.') {
            held.symbol = pattern[i] ? pattern[i] : '-';
            held.since = back;
            for (int j = 0; j < i; j++) {
                held.index += isOnset(pattern[j]);
            }
            break;
        }
    }
    held.releasing = pattern[(at + 1) % PATTERN_STEPS] != '.';
    return held;
}

static float barsInto(const Position *at, int startBar) {
    return at->bar - startBar + at->barSeconds / (STEPS_PER_BAR * at->stepDuration);
}

// Chord tones of the current two-bar chord, as scale degrees above the tonic.
static int chordDegree(const Anthem *song, const Position *at) {
    return song->progression[(at->bar / 2) % 8];
}

static float clampVoice(float note, float highest) {
    return note > highest ? note - 12 : note;
}

static void chordNotes(const Anthem *song, int degree, int base, float highest,
                       float notes[CHORD_NOTES]) {
    static const int stack[CHORD_NOTES] = {0, 2, 4, 7};
    for (int i = 0; i < CHORD_NOTES; i++) {
        notes[i] = clampVoice(base + degreeSemitones(song->scale, degree + stack[i]), highest);
    }
}

static int hookRoot(const Anthem *song) {
    int root = song->tonic + 24;
    return root < 57 ? root + 12 : root;
}

static float bassRoot(const Anthem *song, int degree) {
    int semitones = degreeSemitones(song->scale, degree);
    return song->tonic + (semitones > 7 ? semitones - 12 : semitones);
}

// --- Drums ---

static float drumCutoff(const Position *at, Section section) {
    if (section == SECTION_INTRO) {
        return 240;
    }
    if (section == SECTION_BUILD) {
        return 240 * exp2f(5.6f * barsInto(at, 8) / 8);
    }
    if (at->bar >= 60) {
        return 240 * exp2f(5.6f * (1 - barsInto(at, 60) / 4));
    }
    return 0; // Unfiltered.
}

static void strikeTimpani(Band *band, float note, float level) {
    band->timpaniAge = 0;
    band->timpaniNote = note;
    band->timpaniLevel = level;
}

static void strike(Band *band, const Anthem *song, const Position *at, Section section) {
    int step = (at->bar % 2) * STEPS_PER_BAR + at->stepInBar;
    bool rollBar = at->bar == 15 || at->bar == 39;
    bool kit = section != SECTION_BREAK;
    float timpaniNote = song->tonic + (song->tonic < 34 ? 12 : 0) +
                        clampVoice(degreeSemitones(song->scale, chordDegree(song, at)), 5);
    if (kit && song->kick[step] == 'x' && (!rollBar || at->stepInBar == 0)) {
        band->kickAge = 0;
    }
    if (kit && !rollBar && (song->snare[step] == 'x' || song->snare[step] == 'g')) {
        band->snareAge = 0;
        band->snareLevel = song->snare[step] == 'x' ? 1 : .3f;
    }
    if ((at->bar == 16 || at->bar == 40) && at->stepInBar == 0) {
        band->crashAge = 0;
    }
    if (section == SECTION_BREAK) {
        static const char pulse[] = "x.....x...x.....";
        if (pulse[at->stepInBar] == 'x' && !rollBar) {
            strikeTimpani(band, timpaniNote, at->stepInBar ? .55f : 1);
        }
    } else if (at->bar % 2 == 0 && at->stepInBar == 0) {
        strikeTimpani(band, timpaniNote, section == SECTION_INTRO ? .8f : .6f);
    }
}

// Rolls speed up from sixteenths to thirty-seconds through the last bar before each drop.
static void roll(Band *band, const Anthem *song, const Position *at) {
    int thirtySecond = at->samplesPerStep / 2;
    if (at->sampleIndex % thirtySecond) {
        return;
    }
    bool sixteenth = at->stepSeconds == 0;
    float crescendo = .25f + .75f * (at->stepInBar / 15.f);
    if ((at->bar == 15 || at->bar == 39) && (at->stepInBar >= 8 || sixteenth)) {
        band->snareAge = 0;
        band->snareLevel = crescendo;
    }
    if (at->bar == 7 && at->stepInBar >= 8) {
        strikeTimpani(band, song->tonic + (song->tonic < 34 ? 12 : 0), .3f + .5f * crescendo);
    }
}

static float kit(Band *band, const Position *at, Section section, float noise, float highNoise) {
    float kickSeconds = band->kickAge++ / (float)SAMPLE_RATE;
    float snareSeconds = band->snareAge++ / (float)SAMPLE_RATE;
    float kickPhase = 50 * kickSeconds + 2.7f * (1 - expf(-58 * kickSeconds));
    float kick = .95f * tanhf(2.2f * sineCycles(kickPhase)) * expf(-9 * kickSeconds) +
                 .22f * noise * expf(-420 * kickSeconds);
    float body = sineCycles(188 * snareSeconds + .8f * (1 - expf(-70 * snareSeconds)));
    float snare = band->snareLevel *
                  (.5f * body * expf(-17 * snareSeconds) + .62f * noise * expf(-15 * snareSeconds) +
                   .22f * highNoise * expf(-8 * snareSeconds));
    bool lifted = section == SECTION_DROP || section == SECTION_LIFT;
    bool openHat = lifted && at->stepInBar % 4 == 2;
    float hatLevel = openHat ? .13f : at->stepInBar % 2 ? .06f : .095f;
    float hat = hatLevel * highNoise * expf(-(openHat ? 30 : 150) * at->stepSeconds);
    return kick + snare + (section == SECTION_INTRO ? 0 : hat);
}

// A crash and a falling sub boom at each drop, and a filtered noise riser before it.
static float impact(Band *band, const Position *at, float noise, float highNoise) {
    float crashSeconds = band->crashAge++ / (float)SAMPLE_RATE;
    float crash = .15f * highNoise * expf(-2.2f * crashSeconds);
    float boom = .55f * sineCycles(30 * crashSeconds + 2.2f * (1 - expf(-6 * crashSeconds))) *
                 expf(-1.8f * crashSeconds) * fminf(1, crashSeconds / .003f);
    float riser = 0;
    if (at->bar == 14 || at->bar == 15 || at->bar == 38 || at->bar == 39) {
        float progress = barsInto(at, at->bar % 2 ? at->bar - 1 : at->bar) / 2;
        float cutoff = 300 * exp2f(4.6f * progress);
        riser = .34f * progress * audioFilterStep(&band->riser, noise, cutoff, .3f).band;
    }
    return crash + boom + riser;
}

// --- Bass ---

static float bassTone(Band *band, const Anthem *song, const Position *at, float note) {
    float hz = midiHz(note);
    float sub = audioSine(&band->bassPhase[2], hz);
    float cycle =
        (at->step % song->wobbleSteps + at->stepSeconds / at->stepDuration) / song->wobbleSteps;
    switch (song->bassVoice) {
    case BASS_REESE: {
        float pair = audioSaw(&band->bassPhase[0], hz * .9962f) +
                     audioSaw(&band->bassPhase[1], hz * 1.0041f);
        float sweep = .5f - .5f * sineCycles(barsInto(at, 0) / 4);
        float tone = audioFilterStep(&band->bassTone, pair, 200 + 900 * sweep, .7f).low;
        return .42f * tanhf(1.7f * tone) + .5f * sub;
    }
    case BASS_WOBBLE: {
        float buzz =
            audioSaw(&band->bassPhase[0], hz) + .5f * audioSaw(&band->bassPhase[1], 2.003f * hz);
        float lfo = .5f - .5f * sineCycles(cycle);
        float tone = audioFilterStep(&band->bassTone, buzz, 110 * exp2f(5 * lfo), .38f).low;
        return .45f * tanhf(1.9f * tone) + .45f * sub;
    }
    case BASS_GROWL: {
        float depth = 1.5f + 1.3f * sineCycles(cycle);
        float carrier = band->bassPhase[0];
        audioSine(&band->bassPhase[0], hz);
        float growl = sineCycles(carrier + .3f * depth * sineCycles(2 * carrier + .25f));
        float tone = audioFilterStep(&band->bassTone, tanhf(2.2f * growl), 1600, .9f).low;
        return .38f * tone + .48f * sub;
    }
    case BASS_SUB:
        return .62f * sub + .16f * audioSine(&band->bassPhase[0], 2 * hz);
    }
    return sub;
}

static float bass(Band *band, const Anthem *song, const Position *at, Section section) {
    float root = bassRoot(song, chordDegree(song, at));
    bool driving = section == SECTION_DROP || section == SECTION_LIFT ||
                   (section == SECTION_OUTRO && at->bar < 60);
    float note = root, gate = 1;
    if (driving) {
        Held held = heldAt(song->bass, at->step);
        note += held.symbol == 'o' ? 12 : held.symbol == 'f' ? 7 : 0;
        bool closing = held.releasing && at->stepSeconds > at->stepDuration - .014f;
        gate = held.symbol == '-' || closing ? 0 : 1;
    }
    band->bassLevel += .006f * (gate - band->bassLevel);
    if (driving) {
        return band->bassLevel * bassTone(band, song, at, note);
    }
    // Outside the drops a plain sub holds the chord root.
    float level = section == SECTION_BREAK ? .3f : .42f;
    return band->bassLevel * level * audioSine(&band->bassPhase[2], midiHz(root));
}

// --- Orchestra and voice ---

static void orchestra(Band *band, const Anthem *song, const Position *at, Section section,
                      float out[2]) {
    int degree = chordDegree(song, at);
    int base = song->tonic + 24 < 52 ? song->tonic + 36 : song->tonic + 24;
    float notes[CHORD_NOTES];
    chordNotes(song, degree, base, 76, notes);
    static const float stringLevels[] = {
        [SECTION_INTRO] = .85f, [SECTION_BUILD] = .75f, [SECTION_DROP] = .45f,
        [SECTION_BREAK] = 1,    [SECTION_LIFT] = .55f,  [SECTION_OUTRO] = .7f};
    audioBowStrings(&band->strings, notes, song->brightness * (section == SECTION_BREAK ? 1 : .7f),
                    .5f * stringLevels[section], out);

    static const float choirLevels[] = {
        [SECTION_INTRO] = .4f,  [SECTION_BUILD] = .38f, [SECTION_DROP] = 0,
        [SECTION_BREAK] = .55f, [SECTION_LIFT] = .3f,   [SECTION_OUTRO] = .36f};
    float choirGain = choirLevels[section];
    if (section == SECTION_DROP) {
        choirGain = barsInto(at, 16) < 1 ? .38f * (1 - barsInto(at, 16)) : 0;
    }
    if (choirGain > 0) {
        float voices[CHORD_NOTES] = {notes[1], notes[2], notes[3] - 12, -1};
        float vowel = section == SECTION_INTRO || section == SECTION_OUTRO ? VOWEL_U
                      : section == SECTION_BUILD                           ? VOWEL_O
                                                                           : VOWEL_A;
        audioSingChoir(&band->choir, voices, vowel, choirGain, out);
    }

    // Spiccato strings play the figure through the break and the lift.
    if (section == SECTION_BREAK || section == SECTION_LIFT) {
        char tone = song->figure[at->stepInBar];
        if (tone >= '0' && tone <= '3') {
            float note = notes[tone - '0'] + 12;
            float stroke =
                (section == SECTION_LIFT ? .11f : .08f) * audioSpiccato(note, at->stepSeconds);
            out[0] += stroke * (at->stepInBar % 2 ? .6f : 1);
            out[1] += stroke * (at->stepInBar % 2 ? 1 : .6f);
        }
    }

    // Brass: chord stabs in the drop, a sustained answering line in the lift.
    float brassNotes[3] = {-1, -1, -1}, blare = 0;
    if (section == SECTION_DROP) {
        int step = (at->bar % 2) * STEPS_PER_BAR + at->stepInBar;
        if (song->stabs[step] == 'x' && at->stepSeconds == 0) {
            band->stabAge = 0;
        }
        float age = band->stabAge++ / (float)SAMPLE_RATE;
        blare = expf(-6 * age) * fminf(1, age / .006f);
        int low = song->tonic + 12;
        brassNotes[0] = low + degreeSemitones(song->scale, degree);
        brassNotes[1] = low + degreeSemitones(song->scale, degree + 2);
        brassNotes[2] = low + degreeSemitones(song->scale, degree + 4);
    } else if (section == SECTION_LIFT || section == SECTION_BREAK) {
        Held held = heldAt(song->answer, at->step);
        if (isOnset(held.symbol)) {
            float age = held.since * at->stepDuration + at->stepSeconds;
            float note =
                hookRoot(song) - 12 + degreeSemitones(song->scale, melodyDegree(held.symbol));
            brassNotes[0] = note;
            brassNotes[1] = note - 12;
            blare = (.45f + .35f * expf(-3 * age)) * fminf(1, age / .05f) *
                    (section == SECTION_BREAK ? .7f : 1);
            if (held.releasing && at->stepSeconds > at->stepDuration - .03f) {
                blare *= (at->stepDuration - at->stepSeconds) / .03f;
            }
        }
    }
    if (blare > 0) {
        audioBlowBrass(&band->brass, brassNotes, .4f + .6f * blare, .2f * blare, out);
    }
}

// The hook, chopped in the drops and sung legato in the break.
static float voice(Band *band, const Anthem *song, const Position *at, Section section) {
    bool singing = (section == SECTION_BUILD && at->bar >= 12) || section == SECTION_DROP ||
                   section == SECTION_BREAK || section == SECTION_LIFT ||
                   (section == SECTION_OUTRO && at->bar < 60);
    Held held = heldAt(song->hook, at->step);
    bool legato = section == SECTION_BREAK;
    float gate = singing && isOnset(held.symbol) ? 1 : 0;
    float chop = legato ? 0 : .035f;
    if (held.releasing && at->stepSeconds > at->stepDuration - chop) {
        gate = 0;
    }
    // A thirty-second stutter ends every fourth bar of the lift.
    if (section == SECTION_LIFT && at->bar % 4 == 3 && at->stepInBar >= 12 &&
        (at->sampleIndex / (at->samplesPerStep / 2)) % 2) {
        gate = 0;
    }
    band->singerLevel += (gate > band->singerLevel ? .012f : .004f) * (gate - band->singerLevel);
    if (band->singerLevel < .0005f && !gate) {
        return 0;
    }
    float note, age = 0, vowel = VOWEL_A;
    if (isOnset(held.symbol)) {
        static const int vowelOf[] = {
            ['a'] = VOWEL_A, ['o'] = VOWEL_O, ['u'] = VOWEL_U, ['e'] = VOWEL_E, ['i'] = VOWEL_I};
        int vowels = 0;
        while (song->vowels[vowels]) {
            vowels++;
        }
        note = hookRoot(song) + degreeSemitones(song->scale, melodyDegree(held.symbol));
        // An anthem without vowels, or with a letter outside the table, sings A.
        if (vowels > 0) {
            unsigned char letter = (unsigned char)song->vowels[held.index % vowels];
            if (letter < sizeof vowelOf / sizeof *vowelOf) {
                vowel = vowelOf[letter];
            }
        }
        age = held.since * at->stepDuration + at->stepSeconds;
        band->noteAge = (int)(age * SAMPLE_RATE);
    } else {
        // Keep the last pitch while the note releases.
        note = band->singer.hz > 0 ? 12 * log2f(band->singer.hz / 440) + 69 : hookRoot(song);
    }
    float glide = legato ? .0016f : .006f;
    float vibrato = .002f + .007f * fminf(1, age / (legato ? .5f : .9f));
    float level = section == SECTION_BUILD ? .7f : 1;
    return 1.3f * level * band->singerLevel *
           audioSing(&band->singer, note, vowel, glide, vibrato, .1f);
}

void audioAnthemFrame(Band *band, int anthem, int sampleIndex, float out[2]) {
    const Anthem *song = &anthems[anthem];
    Position at = audioLocate(sampleIndex, song->bpm);
    Section section = sectionAt(at.bar);
    float noise = audioWhiteNoise(sampleIndex), highNoise = noise - band->previousNoise;
    band->previousNoise = noise;

    if (at.stepSeconds == 0) {
        strike(band, song, &at, section);
    }
    roll(band, song, &at);
    float drums = kit(band, &at, section, noise, highNoise);
    float cutoff = drumCutoff(&at, section);
    if (cutoff > 0) {
        drums = audioFilterStep(&band->drumTone, drums, cutoff, 1.2f).low;
    }
    float percussion = drums + impact(band, &at, noise, highNoise) +
                       .32f * band->timpaniLevel *
                           audioTimpani(band->timpaniNote, band->timpaniAge++ / (float)SAMPLE_RATE);

    float depth = section == SECTION_BREAK ? 0 : cutoff > 0 ? .35f : .75f;
    float duck = 1 - depth * (1 - sidechainGain(band->kickAge));
    float low = bass(band, song, &at, section);
    float sung = voice(band, song, &at, section);
    float ensemble[2] = {0, 0};
    orchestra(band, song, &at, section, ensemble);

    // The voice feeds a dotted-eighth echo that bounces between the channels.
    int echoSamples = 3 * at.samplesPerStep;
    int delayIndex = sampleIndex % echoSamples;
    float hall[2];
    audioReverberate(&band->hall,
                     .45f * (ensemble[0] + ensemble[1]) + .6f * sung + .1f * percussion, hall);
    for (int side = 0; side < 2; side++) {
        float echo = band->echo[side][delayIndex];
        band->echoFilter[side] += .35f * (echo - band->echoFilter[side]);
        out[side] += percussion + duck * (low + ensemble[side] + .85f * sung + .5f * hall[side] +
                                          .45f * band->echoFilter[side]);
    }
    for (int side = 0; side < 2; side++) {
        band->echo[side][delayIndex] =
            (side ? .2f : .7f) * sung + .42f * band->echoFilter[1 - side];
    }
}
