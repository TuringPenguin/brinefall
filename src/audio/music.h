#ifndef BRINE_MUSIC_H
#define BRINE_MUSIC_H
#include "ensemble.h"
#include "game.h"
#include <stdbool.h>

// The soundtrack: an orchestral menu overture, the 130 BPM battle theme and one
// drum and bass anthem per operation. Every song loops and is rendered on demand.
typedef enum {
    SONG_MENU,
    SONG_THEME,
    SONG_FIRST_ANTHEM,
    SONG_COUNT = SONG_FIRST_ANTHEM + OPERATION_COUNT
} Song;

enum { FADE_SAMPLES = SAMPLE_RATE * 3 / 4 };

// Instrument state for whichever song is playing. It resets between songs.
typedef struct {
    int kickAge, snareAge, crashAge, timpaniAge, stabAge, noteAge;
    float previousNoise, snareLevel, timpaniLevel, timpaniNote;
    float echo[2][MAX_ECHO_SAMPLES], echoFilter[2];
    float bassPhase[3], bassLevel, singerLevel;
    Filter bassTone, drumTone, riser;
    Strings strings;
    Choir choir;
    Brass brass;
    Singer singer;
    Hall hall;
} Band;

typedef struct {
    // The requested pair: `first` plays, then `second`, alternating at the end of each loop.
    Song first, second;
    bool started, playingSecond; // A zeroed state starts on the menu song.
    // A new request waits for the current song to fade out over FADE_SAMPLES.
    Song nextFirst, nextSecond;
    int fadeLeft;
    int position; // Sample index within the playing song.
    Band band;
} MusicState;

// Plays `first`, then `second`, and so on. Pass the same song twice to loop one song.
// A new pair fades out the current song first; repeating the current pair changes nothing.
void playMusic(MusicState *track, Song first, Song second);
Song playingSong(const MusicState *track);
Song operationAnthem(int operation);
int songTempo(Song song);
int songBars(Song song);
int songSamples(Song song);

// Gain applied to everything but the drums, which dips right after each kick.
float sidechainGain(int samplesSinceKick);
// Renders the next stereo frame of the soundtrack.
void musicFrame(MusicState *track, short out[2]);
#endif
