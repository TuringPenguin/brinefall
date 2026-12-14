#include "app.h"

enum { AUDIO_FRAMES = 512 };

// Music plays quieter when effects are enabled, leaving room for them.
static const float MUSIC_LEVEL_WITH_EFFECTS = .66f;

void playCue(App *app, Cue cue) {
    if (app->effectsEnabled) {
        triggerCue(&app->effects, cue);
    }
}

void toggleMusic(App *app) {
    app->musicEnabled = !app->musicEnabled;
}

void toggleEffects(App *app) {
    app->effectsEnabled = !app->effectsEnabled;
    app->effects = (Effects){0};
    playCue(app, CUE_SELECT);
}

// The menu loops the overture. A battle alternates the operation's anthem with the theme.
static void chooseSoundtrack(App *app) {
    if (app->screen == SCREEN_MENU) {
        playMusic(&app->music, SONG_MENU, SONG_MENU);
    } else {
        playMusic(&app->music, operationAnthem(app->operation), SONG_THEME);
    }
}

// Refills every buffer raylib has finished playing. The music keeps its place while muted.
void streamAudio(App *app, AudioStream stream) {
    short frames[AUDIO_FRAMES][2];
    chooseSoundtrack(app);
    float musicLevel = !app->musicEnabled ? 0 : app->effectsEnabled ? MUSIC_LEVEL_WITH_EFFECTS : 1;
    while (IsAudioStreamProcessed(stream)) {
        for (int i = 0; i < AUDIO_FRAMES; i++) {
            musicFrame(&app->music, frames[i]);
            for (int channel = 0; channel < 2; channel++) {
                frames[i][channel] = (short)(frames[i][channel] * musicLevel);
            }
            if (app->effectsEnabled) {
                mixEffects(&app->effects, frames[i]);
            }
        }
        UpdateAudioStream(stream, frames, AUDIO_FRAMES);
    }
}

AudioStream openAudio(bool muted) {
    AudioStream audio = {0};
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        return audio;
    }
    SetAudioStreamBufferSizeDefault(AUDIO_FRAMES);
    audio = LoadAudioStream(SAMPLE_RATE, 16, 2);
    if (IsAudioStreamValid(audio)) {
        if (muted) {
            SetAudioStreamVolume(audio, 0);
        }
        PlayAudioStream(audio);
    }
    return audio;
}

void closeAudio(AudioStream audio) {
    if (IsAudioStreamValid(audio)) {
        UnloadAudioStream(audio);
    }
    if (IsAudioDeviceReady()) {
        CloseAudioDevice();
    }
}
