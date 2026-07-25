#ifndef CHUMRUNNER_AUDIO_H
#define CHUMRUNNER_AUDIO_H

#include "game.h"

#include <stdbool.h>
#include <stddef.h>

#define GAME_AUDIO_CONFIG_VERSION 1

typedef enum game_audio_context {
    GAME_AUDIO_CONTEXT_NONE = -1,
    GAME_AUDIO_CONTEXT_WORLD = 0,
    GAME_AUDIO_CONTEXT_COMBAT = 1,
    GAME_AUDIO_CONTEXT_MATRIX = 2,
    GAME_AUDIO_CONTEXT_COUNT = 3
} game_audio_context;

typedef struct game_audio_settings {
    int volumes[KILIX_GAME_AUDIO_BUS_COUNT];
    bool muted;
} game_audio_settings;

typedef struct game_audio_trace {
    int context_entries;
    int context_exits;
    int music_transitions;
    int ambience_starts;
    int ambience_stops;
    int alarm_entries;
    int alarm_exits;
    int ducks;
    int fades;
    int bus_events[KILIX_GAME_AUDIO_BUS_COUNT];
    int persistence_roundtrips;
} game_audio_trace;

typedef struct game_audio {
    kilix_game_audio runtime;
    game_audio_settings settings;
    game_audio_context context;
    chum_alert_level last_alert;
    int ambience_voice;
    bool synchronized;
    game_audio_trace trace;
} game_audio;

void game_audio_settings_init(game_audio_settings *settings);
bool game_audio_settings_valid(const game_audio_settings *settings);
bool game_audio_load_config(
    game_audio_settings *settings, const char *path,
    bool required, char *error, size_t error_size);

bool game_audio_init(
    game_audio *audio, bool live, const game_audio_settings *settings);
void game_audio_play(game_audio *audio, game_audio_cue cue);
void game_audio_sync(game_audio *audio, const game_state *game);
void game_audio_update(game_audio *audio, float seconds);
void game_audio_shutdown(game_audio *audio);

bool game_audio_selftest(void);
bool game_audio_assets_selftest(size_t *loaded_cues);
bool game_audio_state_selftest(
    const game_audio_settings *settings, game_audio_trace *report);

#endif
