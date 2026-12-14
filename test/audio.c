#include "effects.h"
#include "music.h"
#include "suites.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static Game game;

static MusicState track;

// Renders frames from the current position, checking that no beat falls silent.
typedef struct {
    double energy, stereoWidth;
    int peak, frames;
    unsigned hash;
} Listening;

static void listen(MusicState *music, int frames, Listening *heard) {
    const int samplesPerBeat = SAMPLE_RATE * 60 / songTempo(playingSong(music));
    double beatEnergy = 0;
    for (int i = 0; i < frames; i++) {
        short frame[2];
        musicFrame(music, frame);
        heard->stereoWidth += abs(frame[0] - frame[1]);
        heard->hash = heard->hash * 31u + (unsigned short)frame[0];
        for (int channel = 0; channel < 2; channel++) {
            int magnitude = abs(frame[channel]);
            if (magnitude > heard->peak) {
                heard->peak = magnitude;
            }
            beatEnergy += .5 * magnitude * magnitude;
        }
        if ((i + 1) % samplesPerBeat == 0) {
            assert(sqrt(beatEnergy / samplesPerBeat) > 3000); // No silent beats.
            heard->energy += beatEnergy;
            beatEnergy = 0;
        }
    }
    heard->frames += frames;
}

static void startSong(Song song) {
    track = (MusicState){0};
    playMusic(&track, song, song); // Before the first frame, a request starts without a fade.
    short frame[2];
    while (track.fadeLeft) {
        musicFrame(&track, frame);
    }
    assert(track.position == 0);
}

// The theme is checked end to end. Other songs are sampled at the start of every
// eight bars, which covers each section of their arrangement.
static void everySongKeepsASteadyLevel(void) {
    for (Song song = 0; song < SONG_COUNT; song++) {
        startSong(song);
        int samples = songSamples(song);
        assert(samples > 60 * SAMPLE_RATE && samples < 130 * SAMPLE_RATE);
        int barSamples = samples / songBars(song);
        Listening heard = {0};
        if (song == SONG_THEME) {
            listen(&track, samples, &heard);
            assert(track.position == 0);
        } else {
            for (int bar = 0; bar < songBars(song); bar += 8) {
                track.position = bar * barSamples;
                listen(&track, 2 * barSamples, &heard);
            }
        }
        double rms = sqrt(heard.energy / heard.frames);
        printf("Song %2d: %3d BPM, peak %5d, RMS %5.0f\n", song, songTempo(song), heard.peak, rms);
        assert(heard.stereoWidth / heard.frames > 200);
        assert(heard.peak < 31000);
        assert(rms > 3500 && rms < 12500);
    }
}

static void anthemsRunAtDrumAndBassTempo(void) {
    assert(songTempo(SONG_THEME) == 130);
    assert(songTempo(SONG_MENU) < songTempo(SONG_THEME));
    for (int operation = 0; operation < OPERATION_COUNT; operation++) {
        Song anthem = operationAnthem(operation);
        assert(anthem >= SONG_FIRST_ANTHEM && anthem < SONG_COUNT);
        assert(songTempo(anthem) >= 168 && songTempo(anthem) <= 178);
    }
}

// Two bars from the first drop of each anthem must differ from every other anthem.
static void everyOperationHasItsOwnAnthem(void) {
    unsigned hashes[OPERATION_COUNT];
    for (int operation = 0; operation < OPERATION_COUNT; operation++) {
        Song anthem = operationAnthem(operation);
        startSong(anthem);
        int barSamples = songSamples(anthem) / songBars(anthem);
        track.position = 16 * barSamples;
        Listening heard = {0};
        listen(&track, 2 * barSamples, &heard);
        hashes[operation] = heard.hash;
        for (int earlier = 0; earlier < operation; earlier++) {
            assert(hashes[earlier] != hashes[operation]);
        }
    }
}

// A battle plays the operation's anthem, then the theme, then the anthem again.
static void battleAlternatesAnthemAndTheme(void) {
    Song anthem = operationAnthem(4);
    startSong(SONG_MENU);
    playMusic(&track, anthem, SONG_THEME);
    short frame[2];
    musicFrame(&track, frame);
    while (track.fadeLeft) {
        musicFrame(&track, frame);
    }
    assert(playingSong(&track) == anthem);
    const Song order[] = {SONG_THEME, anthem, SONG_THEME};
    Song previous = anthem;
    for (int i = 0; i < 3; i++) {
        track.position = songSamples(previous) - 2;
        musicFrame(&track, frame);
        musicFrame(&track, frame);
        assert(playingSong(&track) == order[i] && track.position == 0);
        previous = order[i];
    }
    track.position = songSamples(SONG_THEME) - 1;
    musicFrame(&track, frame);
    assert(playingSong(&track) == anthem);
    // Asking for the same pair again does not restart or fade the music.
    track.position = 1234;
    playMusic(&track, anthem, SONG_THEME);
    assert(!track.fadeLeft && track.position == 1234);
}

// Changing screens fades the old song out completely before the next one starts.
static void songChangesFadeOut(void) {
    startSong(SONG_MENU);
    track.position = 9 * songSamples(SONG_MENU) / songBars(SONG_MENU);
    short frame[2];
    for (int i = 0; i < SAMPLE_RATE; i++) {
        musicFrame(&track, frame);
    }
    playMusic(&track, operationAnthem(0), SONG_THEME);
    int fadeFrames = 0, lastLevel = 0;
    while (playingSong(&track) == SONG_MENU) {
        musicFrame(&track, frame);
        lastLevel = abs(frame[0]) + abs(frame[1]);
        fadeFrames++;
        assert(fadeFrames < SAMPLE_RATE * 2);
    }
    assert(fadeFrames > SAMPLE_RATE / 4);
    assert(lastLevel < 200);
}

static void simulationFlagsMovementAndFiring(void) {
    initGame(&game, 3, FLEET_TIDELINE);
    tick(&game);
    assert(game.movingKinds & (1u << UNIT_DRILL));
    game.entities[4].x = 26; // Put a skimmer in range of the rival gate.
    tick(&game);
    assert(game.firingKinds & (1u << UNIT_SKIMMER));
    tick(&game);
    assert(!game.firingKinds); // Flags reset every tick.
}

static void everyCueIsAudibleAndEnds(void) {
    for (Cue cue = 0; cue < CUE_COUNT; cue++) {
        Effects effects = {0};
        triggerCue(&effects, cue);
        int peak = 0;
        for (int i = 0; i < SAMPLE_RATE; i++) {
            short frame[2] = {0};
            mixEffects(&effects, frame);
            if (abs(frame[0]) > peak) {
                peak = abs(frame[0]);
            }
            if (i > SAMPLE_RATE / 2) {
                assert(!frame[0] && !frame[1]);
            }
        }
        assert(peak > 300);
    }
}

static void acknowledgementsMatchSelection(void) {
    initGame(&game, 0, FLEET_TIDELINE);
    Entity *firstSkimmer = &game.entities[3], *secondSkimmer = &game.entities[4];
    assert(firstSkimmer->kind == UNIT_SKIMMER && secondSkimmer->kind == UNIT_SKIMMER);
    firstSkimmer->selected = true;
    Effects radio = {0};
    acknowledge(&radio, &game, false, false);
    assert(radio.samplesLeft[CUE_ACK_SKIMMER] > 0);

    float firstPitch = radio.radioPitch;
    firstSkimmer->selected = false;
    secondSkimmer->selected = true;
    acknowledge(&radio, &game, true, false);
    assert(radio.radioPitch != firstPitch); // Each unit has its own voice.
    assert(radio.samplesLeft[CUE_ACK_SKIMMER] > 0);

    // A new recruit isn't selected just because the previous order used Select Army.
    acknowledge(&radio, &game, true, true);
    assert(radio.samplesLeft[CUE_ACK_SKIMMER] && !radio.samplesLeft[CUE_ACK_ARMY]);

    firstSkimmer->selected = secondSkimmer->selected = true;
    acknowledge(&radio, &game, true, false);
    assert(radio.samplesLeft[CUE_ACK_ARMY] > 0 && !radio.samplesLeft[CUE_ACK_SKIMMER]);

    firstSkimmer->selected = secondSkimmer->selected = false;
    game.entities[2].selected = true;
    acknowledge(&radio, &game, true, false);
    assert(radio.samplesLeft[CUE_ACK_DRILL] > 0);
}

static void radioRepliesSoundDistinct(void) {
    unsigned hashes[CUE_COUNT] = {0};
    for (Cue cue = CUE_ACK_CITADEL; cue <= CUE_ACK_ARMY; cue++) {
        Effects effects = {0};
        triggerCue(&effects, cue);
        for (int i = 0; i < SAMPLE_RATE / 2; i++) {
            short frame[2] = {0};
            mixEffects(&effects, frame);
            hashes[cue] = hashes[cue] * 31u + frame[0];
        }
        for (Cue earlier = CUE_ACK_CITADEL; earlier < cue; earlier++) {
            assert(hashes[earlier] != hashes[cue]);
        }
    }
}

// The duck after each kick should recover smoothly rather than in steps.
static void sidechainRecoversSmoothly(void) {
    for (int age = 1; age < SAMPLE_RATE / 4; age++) {
        assert(sidechainGain(age) > sidechainGain(age - 1));
    }
}

void testAudio(void) {
    sidechainRecoversSmoothly();
    anthemsRunAtDrumAndBassTempo();
    battleAlternatesAnthemAndTheme();
    songChangesFadeOut();
    everyOperationHasItsOwnAnthem();
    acknowledgementsMatchSelection();
    radioRepliesSoundDistinct();
    simulationFlagsMovementAndFiring();
    everyCueIsAudibleAndEnds();
    everySongKeepsASteadyLevel();
}
