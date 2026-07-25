#ifndef CHUMRUNNER_ACCESSIBILITY_H
#define CHUMRUNNER_ACCESSIBILITY_H

#include "game.h"

#include <stdbool.h>
#include <stddef.h>

#define GAME_ACCESSIBILITY_CONFIG_VERSION 1

typedef struct game_accessibility_settings {
    game_text_speed text_speed;
    game_battle_speed battle_speed;
    bool reduced_motion;
    bool reduced_flash;
    game_hold_action_mode hold_actions;
    game_tactical_assist tactical_assist;
} game_accessibility_settings;

void game_accessibility_settings_init(
    game_accessibility_settings *settings);
bool game_accessibility_settings_valid(
    const game_accessibility_settings *settings);
bool game_accessibility_load_config(
    game_accessibility_settings *settings, const char *path,
    bool required, char *error, size_t error_size);
void game_accessibility_apply(
    game_state *game, const game_accessibility_settings *settings);

size_t game_accessibility_visible_characters(
    const game_state *game, size_t total);
size_t game_accessibility_current_text_length(const game_state *game);
bool game_accessibility_current_text_complete(const game_state *game);
void game_accessibility_complete_current_text(game_state *game);
void game_accessibility_reset_text(game_state *game);

const char *game_accessibility_text_speed_name(game_text_speed speed);
const char *game_accessibility_battle_speed_name(game_battle_speed speed);
const char *game_accessibility_hold_mode_name(
    game_hold_action_mode mode);
const char *game_accessibility_tactical_assist_name(
    game_tactical_assist assist);

#endif
