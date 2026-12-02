#ifndef CHUMRUNNER_SETTINGS_H
#define CHUMRUNNER_SETTINGS_H

/*
 * Player-facing settings edited from the in-game settings screen and kept
 * in the user data directory beside the campaign save. They gather the
 * audio buses, accessibility options, difficulty, and frame presentation
 * into one record so the menu, the runtime, and tests share one policy.
 */

#include "accessibility.h"
#include "audio.h"
#include "game.h"

#include "kilix_state.h"

#include <stdbool.h>
#include <stddef.h>

#define CHUM_SETTINGS_VERSION 1
#define CHUM_SETTINGS_BYTES 1024u
#define CHUM_SETTINGS_VOLUME_STEP 10

typedef enum chum_frame_transport {
    CHUM_FRAME_TRANSPORT_AUTO = 0,
    CHUM_FRAME_TRANSPORT_SHARED = 1,
    CHUM_FRAME_TRANSPORT_INLINE = 2,
    CHUM_FRAME_TRANSPORT_COUNT = 3
} chum_frame_transport;

typedef enum chum_frame_scale {
    CHUM_FRAME_SCALE_AUTO = 0,
    CHUM_FRAME_SCALE_2X = 1,
    CHUM_FRAME_SCALE_3X = 2,
    CHUM_FRAME_SCALE_4X = 3,
    CHUM_FRAME_SCALE_COUNT = 4
} chum_frame_scale;

typedef struct chum_settings {
    game_audio_settings audio;
    game_accessibility_settings accessibility;
    game_difficulty difficulty;
    chum_frame_transport transport;
    chum_frame_scale scale;
    bool mouse;
    bool attract;
} chum_settings;

typedef enum chum_setting_id {
    CHUM_SETTING_DIFFICULTY = 0,
    CHUM_SETTING_MASTER,
    CHUM_SETTING_MUSIC,
    CHUM_SETTING_SFX,
    CHUM_SETTING_UI,
    CHUM_SETTING_AMBIENCE,
    CHUM_SETTING_MUTE,
    CHUM_SETTING_TEXT_SPEED,
    CHUM_SETTING_BATTLE_SPEED,
    CHUM_SETTING_TACTICAL_ASSIST,
    CHUM_SETTING_HOLD_ACTIONS,
    CHUM_SETTING_REDUCED_MOTION,
    CHUM_SETTING_REDUCED_FLASH,
    CHUM_SETTING_TRANSPORT,
    CHUM_SETTING_SCALE,
    CHUM_SETTING_MOUSE,
    CHUM_SETTING_ATTRACT,
    CHUM_SETTING_COUNT
} chum_setting_id;

void chum_settings_init(chum_settings *settings);
bool chum_settings_valid(const chum_settings *settings);

/* Settings rows shown by the menu, in display order. */
const char *chum_setting_label(chum_setting_id id);
const char *chum_setting_help(chum_setting_id id);
/* Writes the current value for a row, e.g. "70%" or "HARDBOILED". */
void chum_setting_value(const chum_settings *settings, chum_setting_id id,
                        char *out, size_t out_size);
/* Steps a row left (-1) or right (+1); returns true when it changed. */
bool chum_setting_step(chum_settings *settings, chum_setting_id id,
                       int direction);
/* Rows whose change needs the terminal session restarted. */
bool chum_setting_restarts_frame(chum_setting_id id);
/* 0..100 position of a row's slider, or -1 when the row is not a slider. */
int chum_setting_slider(const chum_settings *settings, chum_setting_id id);

const char *chum_difficulty_name(game_difficulty difficulty);
const char *chum_difficulty_summary(game_difficulty difficulty);

/* Compact text form ("key=value" lines) used for persistence. */
size_t chum_settings_encode(const chum_settings *settings,
                            char *out, size_t out_size);
bool chum_settings_decode(chum_settings *settings,
                          const char *text, size_t length);

bool chum_settings_store_init(kilixstate_store *store, const char *base);
kilixstate_result chum_settings_load(kilixstate_store *store,
                                     chum_settings *settings);
kilixstate_result chum_settings_save(kilixstate_store *store,
                                     const chum_settings *settings);

/* Integer frame-scale cap, or 6 for automatic. */
int chum_settings_scale_cap(const chum_settings *settings);

#endif
