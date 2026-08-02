#ifndef CHUMRUNNER_INPUT_H
#define CHUMRUNNER_INPUT_H

#include "game.h"
#include "kitty_input_posix.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GAME_INPUT_CONFIG_VERSION 1
#define GAME_INPUT_EVENT_CAPACITY 16u

typedef enum game_input_action {
    GAME_INPUT_UP = 0,
    GAME_INPUT_DOWN = 1,
    GAME_INPUT_LEFT = 2,
    GAME_INPUT_RIGHT = 3,
    GAME_INPUT_CONFIRM = 4,
    GAME_INPUT_CANCEL = 5,
    GAME_INPUT_COMMAND_EXECUTE = 6,
    GAME_INPUT_COMMAND_PREVIOUS = 7,
    GAME_INPUT_COMMAND_NEXT = 8,
    GAME_INPUT_SAVE = 9,
    GAME_INPUT_LOAD = 10,
    GAME_INPUT_QUIT = 11,
    GAME_INPUT_KEY_X = 12,
    GAME_INPUT_KEY_Z = 13,
    GAME_INPUT_KEY_C = 14,
    GAME_INPUT_KEY_U = 15,
    GAME_INPUT_KEY_T = 16,
    GAME_INPUT_KEY_R = 17,
    GAME_INPUT_KEY_G = 18,
    GAME_INPUT_KEY_V = 19,
    GAME_INPUT_KEY_P = 20,
    GAME_INPUT_KEY_M = 21,
    GAME_INPUT_KEY_F = 22,
    GAME_INPUT_KEY_H = 23,
    GAME_INPUT_KEY_L = 24,
    GAME_INPUT_KEY_B = 25,
    GAME_INPUT_KEY_J = 26,
    GAME_INPUT_KEY_K = 27,
    GAME_INPUT_KEY_E = 28,
    GAME_INPUT_KEY_Y = 29,
    GAME_INPUT_KEY_N = 30,
    GAME_INPUT_KEY_Q = 31,
    GAME_INPUT_KEY_I = 32,
    GAME_INPUT_DIGIT_0 = 33,
    GAME_INPUT_DIGIT_1 = 34,
    GAME_INPUT_DIGIT_2 = 35,
    GAME_INPUT_DIGIT_3 = 36,
    GAME_INPUT_DIGIT_4 = 37,
    GAME_INPUT_DIGIT_5 = 38,
    GAME_INPUT_DIGIT_6 = 39,
    GAME_INPUT_DIGIT_7 = 40,
    GAME_INPUT_DIGIT_8 = 41,
    GAME_INPUT_DIGIT_9 = 42,
    GAME_INPUT_ACTION_COUNT = 43
} game_input_action;

typedef struct game_input_mapper_report {
    int actions;
    int devices;
    int mode_commands;
    int hotplug_checks;
    int remap_checks;
    int dead_zone_checks;
    int repeat_checks;
    int modal_gate_checks;
} game_input_mapper_report;

typedef struct game_input {
    kittyin_action_map actions;
    kittyin_gamepads gamepads;
    uint32_t held_command_key[KITTYIN_GAMEPAD_CAPACITY];
    uint32_t held_command_modifiers[KITTYIN_GAMEPAD_CAPACITY];
    bool initialized;
} game_input;

bool game_input_init(game_input *input);
void game_input_shutdown(game_input *input);
bool game_input_load_config(game_input *input, const char *path,
                            bool required, char *error, size_t error_size);
size_t game_input_key(game_input *input, const kittykb_event *key,
                      kittyin_action_event *events, size_t capacity);
size_t game_input_poll(game_input *input, int64_t now_ms,
                       uint32_t elapsed_ms, kittyin_action_event *events,
                       size_t capacity);
size_t game_input_release_all(game_input *input,
                              kittyin_action_event *events,
                              size_t capacity);
game_prompt_device game_input_prompt_device(const game_input *input);
bool game_input_resolve(game_input *input, game_state *game,
                        const kittyin_action_event *action,
                        kittykb_event *key);
const char *game_input_action_name(game_input_action action);
size_t game_input_command_count(game_mode mode);
const char *game_input_command_label(const game_state *game);
bool game_input_mapper_selftest(char *error, size_t error_size,
                                game_input_mapper_report *report);

#endif
