#include "score.h"
#include <stdint.h>
#include <string.h>

// Song selection, looping and fades. The songs themselves live in theme.c,
// overture.c and anthems.c.

int audioSamplesPerStep(int bpm) {
    return (SAMPLE_RATE * 60 + 2 * bpm) / (4 * bpm);
}

Position audioLocate(int sampleIndex, int bpm) {
    int stepSamples = audioSamplesPerStep(bpm);
    Position at = {.sampleIndex = sampleIndex,
                   .step = sampleIndex / stepSamples,
                   .samplesPerStep = stepSamples};
    at.stepInBar = at.step % STEPS_PER_BAR;
    at.bar = at.step / STEPS_PER_BAR;
    at.stepDuration = stepSamples / (float)SAMPLE_RATE;
    at.stepSeconds = (sampleIndex % stepSamples) / (float)SAMPLE_RATE;
    at.barSeconds = at.stepInBar * at.stepDuration + at.stepSeconds;
    at.phraseSeconds = (at.bar % 2) * STEPS_PER_BAR * at.stepDuration + at.barSeconds;
    return at;
}

float audioEnvelope(float elapsed, float duration, float attack, float release) {
    return fminf(1, fminf(elapsed / attack, (duration - elapsed) / release));
}

float audioWhiteNoise(int sampleIndex) {
    uint32_t bits = (uint32_t)sampleIndex * 0x9e3779b9u;
    bits = (bits ^ (bits >> 16)) * 0x85ebca6bu;
    return (bits >> 8) / 8388608.f - 1;
}

float sidechainGain(int samplesSinceKick) {
    return 1 - .94f * expf(-18.f * samplesSinceKick / SAMPLE_RATE);
}

Song operationAnthem(int operation) {
    return (Song)(SONG_FIRST_ANTHEM + operation);
}

int songTempo(Song song) {
    switch (song) {
    case SONG_MENU:
        return OVERTURE_BPM;
    case SONG_THEME:
        return THEME_BPM;
    default:
        return audioAnthemTempo(song - SONG_FIRST_ANTHEM);
    }
}

int songBars(Song song) {
    return song == SONG_MENU ? OVERTURE_BARS : song == SONG_THEME ? THEME_BARS : ANTHEM_BARS;
}

int songSamples(Song song) {
    return songBars(song) * STEPS_PER_BAR * audioSamplesPerStep(songTempo(song));
}

Song playingSong(const MusicState *track) {
    return track->playingSecond ? track->second : track->first;
}

// Silences every instrument and spreads the unison voices for a new song.
static void tuneBand(Band *band, Song song) {
    memset(band, 0, sizeof *band);
    unsigned seed = (unsigned)song * 4u;
    audioScatterPhases(&band->strings.phase[0][0], CHORD_NOTES * 3, seed);
    audioScatterPhases(&band->choir.phase[0][0], CHORD_NOTES * 2, seed + 1);
    audioScatterPhases(&band->brass.phase[0][0], 6, seed + 2);
    audioScatterPhases(band->bassPhase, 3, seed + 3);
    band->kickAge = band->snareAge = band->crashAge = band->timpaniAge = band->stabAge =
        band->noteAge = 4 * SAMPLE_RATE;
}

void playMusic(MusicState *track, Song first, Song second) {
    if (!track->started) {
        track->first = first;
        track->second = second;
        track->playingSecond = false;
        track->position = 0;
        return;
    }
    bool fading = track->fadeLeft > 0;
    Song wantedFirst = fading ? track->nextFirst : track->first;
    Song wantedSecond = fading ? track->nextSecond : track->second;
    if (first == wantedFirst && second == wantedSecond) {
        return;
    }
    track->nextFirst = first;
    track->nextSecond = second;
    if (!fading) {
        track->fadeLeft = FADE_SAMPLES;
    }
}

static void renderSong(Band *band, Song song, int position, float mix[2]) {
    switch (song) {
    case SONG_MENU:
        audioOvertureFrame(band, position, mix);
        break;
    case SONG_THEME:
        audioThemeFrame(band, position, mix);
        break;
    default:
        audioAnthemFrame(band, song - SONG_FIRST_ANTHEM, position, mix);
        break;
    }
}

void musicFrame(MusicState *track, short out[2]) {
    if (!track->started) {
        tuneBand(&track->band, playingSong(track));
        track->started = true;
    }
    Song song = playingSong(track);
    float mix[2] = {0, 0}, gain = 1;
    renderSong(&track->band, song, track->position, mix);
    if (track->fadeLeft) {
        gain = (float)track->fadeLeft / FADE_SAMPLES;
        gain *= gain;
        if (--track->fadeLeft == 0) {
            track->first = track->nextFirst;
            track->second = track->nextSecond;
            track->playingSecond = false;
            track->position = 0;
            tuneBand(&track->band, track->first);
        } else {
            track->position = (track->position + 1) % songSamples(song);
        }
    } else if (++track->position == songSamples(song)) {
        track->position = 0;
        if (track->first != track->second) {
            track->playingSecond = !track->playingSecond;
            tuneBand(&track->band, playingSong(track));
        }
    }
    for (int side = 0; side < 2; side++) {
        out[side] = (short)(24800 * gain * tanhf(mix[side]));
    }
}
