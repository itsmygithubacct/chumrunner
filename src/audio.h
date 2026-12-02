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
    GAME_AUDIO_CONTEXT_CINEMATIC = 3,
    GAME_AUDIO_CONTEXT_MENU = 4,
    GAME_AUDIO_CONTEXT_COUNT = 5
} game_audio_context;

typedef enum game_audio_scene {
    GAME_AUDIO_SCENE_NONE = -1,
    GAME_AUDIO_SCENE_MENU = 0,
    GAME_AUDIO_SCENE_WORLD_ACT_ONE = 1,
    GAME_AUDIO_SCENE_WORLD_ACT_TWO = 2,
    GAME_AUDIO_SCENE_WORLD_ACT_THREE = 3,
    GAME_AUDIO_SCENE_WORLD_ACT_FOUR = 4,
    GAME_AUDIO_SCENE_COMBAT = 5,
    GAME_AUDIO_SCENE_MATRIX = 6,
    GAME_AUDIO_SCENE_CINEMATIC = 7,
    GAME_AUDIO_SCENE_FINALE = 8,
    GAME_AUDIO_SCENE_COUNT = 9
} game_audio_scene;

typedef struct game_audio_settings {
    int volumes[KILIX_GAME_AUDIO_BUS_COUNT];
    bool muted;
} game_audio_settings;

typedef struct game_audio_trace {
    int context_entries;
    int context_exits;
    int music_transitions;
    int scene_visits[GAME_AUDIO_SCENE_COUNT];
    int ambience_starts;
    int ambience_stops;
    int district_transitions;
    int district_visits[CHUM_DISTRICT_COUNT];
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
    game_audio_scene scene;
    chum_alert_level last_alert;
    int ambience_voice;
    int ambience_cue;
    int district;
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
/* Replace the live bus volumes and mute state. */
void game_audio_apply_settings(
    game_audio *audio, const game_audio_settings *settings);
void game_audio_play(game_audio *audio, game_audio_cue cue);
void game_audio_sync(game_audio *audio, const game_state *game);
void game_audio_update(game_audio *audio, float seconds);
void game_audio_shutdown(game_audio *audio);

bool game_audio_selftest(void);
bool game_audio_assets_selftest(size_t *loaded_cues);
bool game_audio_state_selftest(
    const game_audio_settings *settings, game_audio_trace *report);

#endif
