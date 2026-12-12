#ifndef BRINE_EFFECTS_H
#define BRINE_EFFECTS_H
#include "game.h"

typedef enum {
    // Unit noises. Repeats are coalesced so volleys and engine starts do not stack.
    CUE_HOVER,
    CUE_TREAD,
    CUE_MOTOR,
    CUE_ZAP,
    CUE_BOOM,
    CUE_BURST,
    // Interface tones.
    CUE_SELECT,
    CUE_ACCEPT,
    CUE_DENIED,
    // Radio acknowledgements, one per unit kind plus a chord for the whole army.
    CUE_ACK_CITADEL,
    CUE_ACK_FOUNDRY,
    CUE_ACK_SENTRY,
    CUE_ACK_DRILL,
    CUE_ACK_SKIMMER,
    CUE_ACK_CRAWLER,
    CUE_ACK_ARMY,
    CUE_COUNT
} Cue;

typedef struct {
    int samplesLeft[CUE_COUNT];
    unsigned noiseSeed;
    float rumble;     // Low-passed noise shared by heavy unit sounds.
    float radioPitch; // Pitch multiplier for the current acknowledgement.
} Effects;

// Plays the radio reply for the selected units. A command skips selected structures.
void acknowledge(Effects *effects, const Game *game, bool command, bool wholeArmy);
void triggerCue(Effects *effects, Cue cue);
// Triggers engine and weapon sounds for the movement and firing flags of the last tick.
void triggerUnitSounds(Effects *effects, const Game *game);
// Adds the active cues to one stereo frame.
void mixEffects(Effects *effects, short frame[2]);
#endif
