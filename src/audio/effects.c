#include "effects.h"
#include "synth.h"

typedef enum { UNIT_NOISE, INTERFACE_TONE, RADIO_REPLY } CueCategory;

typedef struct {
    int durationMs;
    CueCategory category;
} CueInfo;

static const CueInfo cueInfo[CUE_COUNT] = {
    [CUE_HOVER] = {210, UNIT_NOISE},        [CUE_TREAD] = {320, UNIT_NOISE},
    [CUE_MOTOR] = {330, UNIT_NOISE},        [CUE_ZAP] = {140, UNIT_NOISE},
    [CUE_BOOM] = {350, UNIT_NOISE},         [CUE_BURST] = {180, UNIT_NOISE},
    [CUE_SELECT] = {95, INTERFACE_TONE},    [CUE_ACCEPT] = {150, INTERFACE_TONE},
    [CUE_DENIED] = {140, INTERFACE_TONE},   [CUE_ACK_CITADEL] = {240, RADIO_REPLY},
    [CUE_ACK_FOUNDRY] = {195, RADIO_REPLY}, [CUE_ACK_SENTRY] = {145, RADIO_REPLY},
    [CUE_ACK_DRILL] = {215, RADIO_REPLY},   [CUE_ACK_SKIMMER] = {125, RADIO_REPLY},
    [CUE_ACK_CRAWLER] = {250, RADIO_REPLY}, [CUE_ACK_ARMY] = {325, RADIO_REPLY},
};

static const Cue acknowledgementCue[UNIT_KIND_COUNT] = {
    [UNIT_CITADEL] = CUE_ACK_CITADEL, [UNIT_FOUNDRY] = CUE_ACK_FOUNDRY,
    [UNIT_SENTRY] = CUE_ACK_SENTRY,   [UNIT_DRILL] = CUE_ACK_DRILL,
    [UNIT_SKIMMER] = CUE_ACK_SKIMMER, [UNIT_CRAWLER] = CUE_ACK_CRAWLER,
};

// Each radio reply is a short motif of up to four notes in Hz. Zero ends a motif.
static const int radioMotifs[CUE_COUNT][4] = {
    [CUE_ACK_CITADEL] = {330, 495, 660},   [CUE_ACK_FOUNDRY] = {440, 554, 440},
    [CUE_ACK_SENTRY] = {880, 660},         [CUE_ACK_DRILL] = {262, 330, 392},
    [CUE_ACK_SKIMMER] = {988, 1318},       [CUE_ACK_CRAWLER] = {196, 147, 196},
    [CUE_ACK_ARMY] = {392, 523, 659, 784},
};

// Interface tones step from the first frequency to the second halfway through.
static const int interfaceNotes[CUE_COUNT][2] = {
    [CUE_SELECT] = {740, 988},
    [CUE_ACCEPT] = {660, 990},
    [CUE_DENIED] = {240, 173},
};

static int cueSampleCount(Cue cue) {
    return cueInfo[cue].durationMs * (SAMPLE_RATE / 1000);
}

void acknowledge(Effects *effects, const Game *game, bool command, bool wholeArmy) {
    int firstSelected = -1, armySize = 0, selectedArmyUnits = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *entity = &game->entities[i];
        if (entity->hp <= 0 || entity->team != TEAM_PLAYER) {
            continue;
        }
        if (isArmyUnit(entity->kind)) {
            armySize++;
        }
        if (!entity->selected || (command && isStructure(entity->kind))) {
            continue;
        }
        if (isArmyUnit(entity->kind)) {
            selectedArmyUnits++;
        }
        if (firstSelected < 0) {
            firstSelected = i;
        }
    }
    bool entireArmy = selectedArmyUnits == armySize && selectedArmyUnits > 0;
    if (entireArmy && (wholeArmy || selectedArmyUnits > 1)) {
        triggerCue(effects, CUE_ACK_ARMY);
        return;
    }
    if (firstSelected < 0) {
        return;
    }
    triggerCue(effects, acknowledgementCue[game->entities[firstSelected].kind]);
    // A stable, distinct pitch per entity slot, so neighboring recruits sound different.
    effects->radioPitch = .88f + .24f * ((firstSelected * 53) % MAX_ENTITIES) / (MAX_ENTITIES - 1);
}

void triggerCue(Effects *effects, Cue cue) {
    int sampleCount = cueSampleCount(cue);
    CueCategory category = cueInfo[cue].category;
    // Coalesce unit noises that are still in their first half.
    if (category == UNIT_NOISE && effects->samplesLeft[cue] > sampleCount / 2) {
        return;
    }
    // A new interface tone or radio reply cuts off the previous one.
    if (category != UNIT_NOISE) {
        for (int i = 0; i < CUE_COUNT; i++) {
            if (cueInfo[i].category != UNIT_NOISE) {
                effects->samplesLeft[i] = 0;
            }
        }
    }
    if (category == RADIO_REPLY) {
        effects->radioPitch = 1;
    }
    effects->samplesLeft[cue] = sampleCount;
}

static Cue movementCue(UnitKind kind) {
    switch (kind) {
    case UNIT_SKIMMER:
        return CUE_HOVER;
    case UNIT_CRAWLER:
        return CUE_TREAD;
    default:
        return CUE_MOTOR;
    }
}

static Cue weaponCue(UnitKind kind) {
    switch (kind) {
    case UNIT_SKIMMER:
        return CUE_ZAP;
    case UNIT_CRAWLER:
        return CUE_BOOM;
    default:
        return CUE_BURST;
    }
}

void triggerUnitSounds(Effects *effects, const Game *game) {
    for (UnitKind kind = 0; kind < UNIT_KIND_COUNT; kind++) {
        if (game->movingKinds & (1u << kind)) {
            triggerCue(effects, movementCue(kind));
        }
        if (game->firingKinds & (1u << kind)) {
            triggerCue(effects, weaponCue(kind));
        }
    }
}

// Progress runs from 0 to 1 over the cue. Seconds count from the start of the cue.
static float unitNoise(const Effects *effects, Cue cue, float progress, float seconds,
                       float noise) {
    float envelope = (1 - progress) * (1 - progress) * fminf(1, seconds * 800);
    switch (cue) {
    case CUE_HOVER:
        return 1450 * sineCycles(seconds * (210 - 84 * progress)) * sineCycles(progress * .5f);
    case CUE_TREAD:
        return (950 * sineCycles(68 * seconds) + 2400 * effects->rumble) *
               (.7f + .3f * sineCycles(23 * seconds));
    case CUE_MOTOR:
        return 1150 * sineCycles(93 * seconds + .21f * sineCycles(37 * seconds));
    case CUE_ZAP:
        return 6300 * sineCycles(seconds * (1270 - 560 * progress)) * envelope;
    case CUE_BOOM:
        return (9200 * sineCycles(56 * seconds + 1.6f * (1 - expf(-66 * seconds))) +
                12000 * effects->rumble) *
               envelope;
    case CUE_BURST:
        return (3900 * noise + 3900 * sineCycles(seconds * (390 - 170 * progress))) * envelope;
    default:
        return 0;
    }
}

static float interfaceTone(Cue cue, float progress, float seconds) {
    int half = progress >= .5f;
    return 5700 * sineCycles(interfaceNotes[cue][half] * seconds) * fabsf(sineCycles(progress));
}

// Plays the motif one note per step, with an octave overtone. The army adds a chord.
static float radioReply(const Effects *effects, Cue cue, float progress, float seconds) {
    const int *notes = radioMotifs[cue];
    int steps = notes[3] ? 4 : notes[2] ? 3 : 2;
    float phase = progress * steps;
    int step = (int)phase;
    float notePhase = notes[step] * seconds * effects->radioPitch;
    float voice = sineCycles(notePhase) + .25f * sineCycles(notePhase * 2);
    if (cue == CUE_ACK_ARMY) {
        voice += .52f * sineCycles(notePhase * 1.5f) + .34f * sineCycles(notePhase * .5f);
    }
    return 4750 * voice * sineCycles((phase - step) * .5f);
}

static float nextNoise(Effects *effects) {
    effects->noiseSeed = 1664525u * effects->noiseSeed + 1013904223u;
    return (effects->noiseSeed >> 8) / 8388608.f - 1;
}

void mixEffects(Effects *effects, short frame[2]) {
    float noise = nextNoise(effects);
    effects->rumble += .09f * (noise - effects->rumble);
    float signal = 0;
    for (Cue cue = 0; cue < CUE_COUNT; cue++) {
        if (!effects->samplesLeft[cue]) {
            continue;
        }
        int sampleCount = cueSampleCount(cue);
        float progress = 1 - effects->samplesLeft[cue]-- / (float)sampleCount,
              seconds = progress * sampleCount / SAMPLE_RATE;
        switch (cueInfo[cue].category) {
        case UNIT_NOISE:
            signal += unitNoise(effects, cue, progress, seconds, noise);
            break;
        case INTERFACE_TONE:
            signal += interfaceTone(cue, progress, seconds);
            break;
        case RADIO_REPLY:
            signal += radioReply(effects, cue, progress, seconds);
            break;
        }
    }
    if (signal == 0) {
        return;
    }
    for (int channel = 0; channel < 2; channel++) {
        float mixed = frame[channel] + signal;
        frame[channel] = (short)fmaxf(-SAMPLE_PEAK, fminf(SAMPLE_PEAK, mixed));
    }
}
