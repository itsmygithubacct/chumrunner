#include "input.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct game_input_command {
    uint32_t key;
    uint32_t modifiers;
    const char *label;
} game_input_command;

static const char *const ACTION_NAMES[GAME_INPUT_ACTION_COUNT] = {
    "up", "down", "left", "right", "confirm", "cancel",
    "command-execute", "command-previous", "command-next",
    "save", "load", "quit", "key-x", "key-z", "key-c", "key-u",
    "key-t", "key-r", "key-g", "key-v", "key-p", "key-m", "key-f",
    "key-h", "key-l", "key-b", "key-j", "key-k", "key-e", "key-y",
    "key-n", "key-q", "key-i", "digit-0", "digit-1", "digit-2",
    "digit-3", "digit-4", "digit-5", "digit-6", "digit-7", "digit-8",
    "digit-9"
};

static const game_input_command WORLD_COMMANDS[] = {
    {'j', 0u, "JOURNAL"},
    {'k', 0u, "CHARACTER"},
    {'i', 0u, "INVENTORY"},
    {'v', 0u, "VENDOR"},
    {'p', 0u, "SERVICES"},
    {'t', 0u, "TERMINAL"},
    {'b', 0u, "ENCOUNTER"},
    {'m', 0u, "MATRIX"},
    {'f', 0u, "STEALTH"},
    {'h', 0u, "NEGOTIATE"},
    {'g', 0u, "TECHNICAL"},
    {'l', 0u, "MAGIC ROUTE"},
    {'c', 0u, "CYCLE SPELL"},
    {'u', 0u, "RELEASE SPELL"},
    {'z', 0u, "CYCLE WEAPON"},
    {'x', 0u, "CYCLE ARMOR"}
};

static const game_input_command ENCOUNTER_COMMANDS[] = {
    {'1', 0u, "AIM"},
    {'2', 0u, "ROLE"},
    {'3', 0u, "COVER"},
    {'4', 0u, "SWITCH"},
    {'5', 0u, "OVERWATCH"},
    {'6', 0u, "TARGET"},
    {'7', 0u, "ITEM"},
    {'8', 0u, "RELOAD"},
    {'9', 0u, "MELEE"},
    {'0', 0u, "NONLETHAL"},
    {'e', 0u, "INTERACT"},
    {'t', 0u, "TACTICAL PAUSE"},
    {'p', 0u, "POSTURE"},
    {'l', 0u, "CAST SPELL"},
    {'c', 0u, "CYCLE SPELL"},
    {'u', 0u, "RELEASE SPELL"}
};

static const game_input_command MATRIX_COMMANDS[] = {
    {'q', 0u, "PREVIOUS PROGRAM"},
    {'e', 0u, "NEXT PROGRAM"},
    {'l', 0u, "LOAD PROGRAM"},
    {'1', 0u, "SPOOF"},
    {'2', 0u, "SLEAZE"},
    {'3', 0u, "SPIKE"},
    {'m', 0u, "MAP OVERLAY"}
};

static const game_input_command DIALOGUE_COMMANDS[] = {
    {'1', 0u, "CHOICE 1"},
    {'2', 0u, "CHOICE 2"},
    {'3', 0u, "CHOICE 3"},
    {'4', 0u, "CHOICE 4"},
    {'y', 0u, "SUPPORTIVE"},
    {'n', 0u, "PRAGMATIC"}
};

static const game_input_command CINEMATIC_COMMANDS[] = {
    {'s', 0u, "HOLD SKIP"},
    {'m', 0u, "REDUCED MOTION"}
};

static const game_input_command JOURNAL_COMMANDS[] = {
    {'m', 0u, "REDUCED MOTION"}
};

static const game_input_command NEW_GAME_COMMANDS[] = {
    {'l', 0u, "LOSS MODE"},
    {'1', 0u, "COMBAT DRILL"},
    {'2', 0u, "MATRIX DRILL"},
    {'3', 0u, "MAGIC DRILL"}
};

static const game_input_command CHARACTER_COMMANDS[] = {
    {'x', 0u, "CHANGE SECTION"}
};

static const game_input_command INVENTORY_COMMANDS[] = {
    {'x', 0u, "CHANGE TYPE"},
    {'t', 0u, "MOVE ONE"},
    {'r', 0u, "MOVE BUNDLE"},
    {'g', 0u, "DROP"}
};

static const game_input_command VENDOR_COMMANDS[] = {
    {'x', 0u, "CHANGE TYPE"},
    {'z', 0u, "SELL"}
};

static const game_input_command SERVICES_COMMANDS[] = {
    {'x', 0u, "NEXT OPTION"},
    {'z', 0u, "PREVIOUS OPTION"}
};

static const game_input_command TERMINAL_COMMANDS[] = {
    {'h', 0u, "HARD BID"},
    {'t', 0u, "TRANSFER"},
    {'g', 0u, "DELETE"},
    {'z', 0u, "SELL"}
};

static const game_input_command SYSTEM_COMMANDS[] = {
    {KITTYKB_KEY_F5, 0u, "SAVE"},
    {KITTYKB_KEY_F9, 0u, "LOAD"},
    {'q', KITTYKB_MOD_CTRL, "QUIT"}
};

const char *game_input_action_name(game_input_action action)
{
    return action >= GAME_INPUT_UP && action < GAME_INPUT_ACTION_COUNT ?
           ACTION_NAMES[(int)action] : "unknown";
}

static bool bind_key(kittyin_action_map *map, game_input_action action,
                     uint32_t key, uint32_t modifiers)
{
    return kittyin_action_map_bind_key(
        map, (uint16_t)action, key, modifiers);
}

static bool bind_button(kittyin_action_map *map, game_input_action action,
                        uint8_t button)
{
    return kittyin_action_map_bind_gamepad_button(
        map, (uint16_t)action, KITTYIN_GAMEPAD_ANY, button);
}

static bool bind_axis(kittyin_action_map *map, game_input_action action,
                      uint8_t axis, int direction)
{
    return kittyin_action_map_bind_gamepad_axis(
        map, (uint16_t)action, KITTYIN_GAMEPAD_ANY, axis, direction);
}

static bool bind_default_actions(kittyin_action_map *map)
{
    static const struct {
        game_input_action action;
        uint32_t key;
        uint32_t modifiers;
    } keys[] = {
        {GAME_INPUT_UP, KITTYKB_KEY_UP, 0u},
        {GAME_INPUT_UP, 'w', 0u},
        {GAME_INPUT_DOWN, KITTYKB_KEY_DOWN, 0u},
        {GAME_INPUT_DOWN, 's', 0u},
        {GAME_INPUT_LEFT, KITTYKB_KEY_LEFT, 0u},
        {GAME_INPUT_LEFT, 'a', 0u},
        {GAME_INPUT_RIGHT, KITTYKB_KEY_RIGHT, 0u},
        {GAME_INPUT_RIGHT, 'd', 0u},
        {GAME_INPUT_CONFIRM, KITTYKB_KEY_ENTER, 0u},
        {GAME_INPUT_CONFIRM, ' ', 0u},
        {GAME_INPUT_CANCEL, KITTYKB_KEY_ESCAPE, 0u},
        {GAME_INPUT_SAVE, KITTYKB_KEY_F5, 0u},
        {GAME_INPUT_LOAD, KITTYKB_KEY_F9, 0u},
        {GAME_INPUT_QUIT, 'q', KITTYKB_MOD_CTRL},
        {GAME_INPUT_KEY_X, 'x', 0u},
        {GAME_INPUT_KEY_Z, 'z', 0u},
        {GAME_INPUT_KEY_C, 'c', 0u},
        {GAME_INPUT_KEY_U, 'u', 0u},
        {GAME_INPUT_KEY_T, 't', 0u},
        {GAME_INPUT_KEY_R, 'r', 0u},
        {GAME_INPUT_KEY_G, 'g', 0u},
        {GAME_INPUT_KEY_V, 'v', 0u},
        {GAME_INPUT_KEY_P, 'p', 0u},
        {GAME_INPUT_KEY_M, 'm', 0u},
        {GAME_INPUT_KEY_F, 'f', 0u},
        {GAME_INPUT_KEY_H, 'h', 0u},
        {GAME_INPUT_KEY_L, 'l', 0u},
        {GAME_INPUT_KEY_B, 'b', 0u},
        {GAME_INPUT_KEY_J, 'j', 0u},
        {GAME_INPUT_KEY_K, 'k', 0u},
        {GAME_INPUT_KEY_E, 'e', 0u},
        {GAME_INPUT_KEY_Y, 'y', 0u},
        {GAME_INPUT_KEY_N, 'n', 0u},
        {GAME_INPUT_KEY_Q, 'q', 0u},
        {GAME_INPUT_KEY_I, 'i', 0u},
        {GAME_INPUT_DIGIT_0, '0', 0u},
        {GAME_INPUT_DIGIT_1, '1', 0u},
        {GAME_INPUT_DIGIT_2, '2', 0u},
        {GAME_INPUT_DIGIT_3, '3', 0u},
        {GAME_INPUT_DIGIT_4, '4', 0u},
        {GAME_INPUT_DIGIT_5, '5', 0u},
        {GAME_INPUT_DIGIT_6, '6', 0u},
        {GAME_INPUT_DIGIT_7, '7', 0u},
        {GAME_INPUT_DIGIT_8, '8', 0u},
        {GAME_INPUT_DIGIT_9, '9', 0u}
    };
    size_t index;
    bool valid = true;

    for (index = 0u; index < sizeof keys / sizeof keys[0]; ++index)
        valid = bind_key(
            map, keys[index].action, keys[index].key,
            keys[index].modifiers) && valid;
    valid = bind_axis(map, GAME_INPUT_LEFT, 0u, -1) && valid;
    valid = bind_axis(map, GAME_INPUT_RIGHT, 0u, 1) && valid;
    valid = bind_axis(map, GAME_INPUT_UP, 1u, -1) && valid;
    valid = bind_axis(map, GAME_INPUT_DOWN, 1u, 1) && valid;
    valid = bind_axis(map, GAME_INPUT_LEFT, 6u, -1) && valid;
    valid = bind_axis(map, GAME_INPUT_RIGHT, 6u, 1) && valid;
    valid = bind_axis(map, GAME_INPUT_UP, 7u, -1) && valid;
    valid = bind_axis(map, GAME_INPUT_DOWN, 7u, 1) && valid;
    valid = bind_button(map, GAME_INPUT_CONFIRM, 0u) && valid;
    valid = bind_button(map, GAME_INPUT_CANCEL, 1u) && valid;
    valid = bind_button(map, GAME_INPUT_COMMAND_EXECUTE, 2u) && valid;
    valid = bind_button(map, GAME_INPUT_COMMAND_EXECUTE, 3u) && valid;
    valid = bind_button(map, GAME_INPUT_COMMAND_PREVIOUS, 4u) && valid;
    valid = bind_button(map, GAME_INPUT_COMMAND_NEXT, 5u) && valid;
    return valid;
}

bool game_input_init(game_input *input)
{
    if (!input) return false;
    (void)memset(input, 0, sizeof *input);
    kittyin_action_map_init(&input->actions);
    kittyin_gamepads_init(&input->gamepads);
    input->initialized = bind_default_actions(&input->actions);
    return input->initialized;
}

void game_input_shutdown(game_input *input)
{
    if (!input) return;
    kittyin_gamepads_close(&input->gamepads);
    input->initialized = false;
}

static char *trim_text(char *text)
{
    char *end;

    while (text && isspace((unsigned char)*text) != 0) ++text;
    if (!text || *text == '\0') return text;
    end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1]) != 0) --end;
    *end = '\0';
    return text;
}

static void uppercase_ascii(char *text)
{
    size_t index;

    if (!text) return;
    for (index = 0u; text[index] != '\0'; ++index)
        text[index] = (char)toupper((unsigned char)text[index]);
}

static bool parse_bounded_integer(const char *text, long minimum,
                                  long maximum, long *value)
{
    char *end = NULL;
    long parsed;

    if (!text || text[0] == '\0' || !value) return false;
    errno = 0;
    parsed = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        parsed < minimum || parsed > maximum)
        return false;
    *value = parsed;
    return true;
}

static bool parse_key_name(const char *name, uint32_t *key)
{
    static const struct {
        const char *name;
        uint32_t key;
    } named[] = {
        {"UP", KITTYKB_KEY_UP},
        {"DOWN", KITTYKB_KEY_DOWN},
        {"LEFT", KITTYKB_KEY_LEFT},
        {"RIGHT", KITTYKB_KEY_RIGHT},
        {"ENTER", KITTYKB_KEY_ENTER},
        {"ESCAPE", KITTYKB_KEY_ESCAPE},
        {"SPACE", ' '},
        {"TAB", KITTYKB_KEY_TAB},
        {"BACKSPACE", KITTYKB_KEY_BACKSPACE}
    };
    size_t index;

    if (!name || !key) return false;
    for (index = 0u; index < sizeof named / sizeof named[0]; ++index)
        if (strcmp(name, named[index].name) == 0) {
            *key = named[index].key;
            return true;
        }
    if (name[0] == 'F' && name[1] != '\0') {
        long function_key;

        if (parse_bounded_integer(name + 1, 1, 12, &function_key)) {
            *key = (uint32_t)KITTYKB_KEY_F1 +
                   (uint32_t)(function_key - 1);
            return true;
        }
    }
    if (name[0] != '\0' && name[1] == '\0') {
        unsigned char character = (unsigned char)name[0];

        if (character >= (unsigned char)'A' &&
            character <= (unsigned char)'Z')
            character = (unsigned char)tolower(character);
        *key = (uint32_t)character;
        return true;
    }
    return false;
}

static bool parse_key_binding(const char *token, uint32_t *key,
                              uint32_t *modifiers)
{
    char copy[80];
    char *cursor;
    char *separator;
    size_t length;

    if (!token || !key || !modifiers) return false;
    length = strlen(token);
    if (length == 0u || length >= sizeof copy) return false;
    (void)memcpy(copy, token, length + 1u);
    uppercase_ascii(copy);
    *modifiers = 0u;
    cursor = copy;
    while ((separator = strchr(cursor, '+')) != NULL) {
        *separator = '\0';
        if (strcmp(cursor, "CTRL") == 0)
            *modifiers |= KITTYKB_MOD_CTRL;
        else if (strcmp(cursor, "SHIFT") == 0)
            *modifiers |= KITTYKB_MOD_SHIFT;
        else if (strcmp(cursor, "ALT") == 0)
            *modifiers |= KITTYKB_MOD_ALT;
        else if (strcmp(cursor, "SUPER") == 0)
            *modifiers |= KITTYKB_MOD_SUPER;
        else
            return false;
        cursor = separator + 1;
    }
    return parse_key_name(cursor, key);
}

static bool parse_controller_binding(const char *token, uint8_t *control,
                                     int *direction, bool *axis)
{
    char copy[40];
    char *end = NULL;
    long parsed;
    size_t length;

    if (!token || !control || !direction || !axis) return false;
    length = strlen(token);
    if (length < 2u || length >= sizeof copy) return false;
    (void)memcpy(copy, token, length + 1u);
    uppercase_ascii(copy);
    errno = 0;
    parsed = strtol(copy + 1, &end, 10);
    if (errno != 0 || end == copy + 1 ||
        parsed < 0 || parsed > UINT8_MAX)
        return false;
    if (copy[0] == 'B' && *end == '\0') {
        *control = (uint8_t)parsed;
        *direction = 0;
        *axis = false;
        return true;
    }
    if (copy[0] == 'A' &&
        (end[0] == '-' || end[0] == '+') && end[1] == '\0') {
        *control = (uint8_t)parsed;
        *direction = end[0] == '-' ? -1 : 1;
        *axis = true;
        return true;
    }
    return false;
}

static int action_by_name(const char *name)
{
    int action;

    for (action = 0; action < GAME_INPUT_ACTION_COUNT; ++action)
        if (strcmp(name, ACTION_NAMES[action]) == 0) return action;
    return -1;
}

static bool bind_config_list(kittyin_action_map *map, int action,
                             kittyin_device_kind device, const char *value)
{
    char copy[224];
    char *cursor;
    size_t length;
    bool any = false;

    if (!map || action < 0 || action >= GAME_INPUT_ACTION_COUNT ||
        !value)
        return false;
    length = strlen(value);
    if (length == 0u || length >= sizeof copy) return false;
    (void)memcpy(copy, value, length + 1u);
    (void)kittyin_action_map_unbind(
        map, (uint16_t)action, device);
    cursor = copy;
    while (cursor) {
        char *separator = strchr(cursor, ',');
        char *token;

        if (separator) *separator = '\0';
        token = trim_text(cursor);
        if (!token || token[0] == '\0') return false;
        if (strcmp(token, "none") == 0 ||
            strcmp(token, "NONE") == 0) {
            if (any || separator) return false;
            return true;
        }
        if (device == KITTYIN_DEVICE_KEYBOARD) {
            uint32_t key;
            uint32_t modifiers;

            if (!parse_key_binding(token, &key, &modifiers) ||
                !kittyin_action_map_bind_key(
                    map, (uint16_t)action, key, modifiers))
                return false;
        } else {
            uint8_t control;
            int direction;
            bool axis;

            if (!parse_controller_binding(
                    token, &control, &direction, &axis))
                return false;
            if (axis) {
                if (!kittyin_action_map_bind_gamepad_axis(
                        map, (uint16_t)action, KITTYIN_GAMEPAD_ANY,
                        control, direction))
                    return false;
            } else if (!kittyin_action_map_bind_gamepad_button(
                           map, (uint16_t)action, KITTYIN_GAMEPAD_ANY,
                           control)) {
                return false;
            }
        }
        any = true;
        cursor = separator ? separator + 1 : NULL;
    }
    return any;
}

static bool config_required_bindings(const kittyin_action_map *map)
{
    static const game_input_action controller[] = {
        GAME_INPUT_UP,
        GAME_INPUT_DOWN,
        GAME_INPUT_LEFT,
        GAME_INPUT_RIGHT,
        GAME_INPUT_CONFIRM,
        GAME_INPUT_CANCEL,
        GAME_INPUT_COMMAND_EXECUTE,
        GAME_INPUT_COMMAND_PREVIOUS,
        GAME_INPUT_COMMAND_NEXT
    };
    int action;
    size_t index;

    for (action = 0; action < GAME_INPUT_ACTION_COUNT; ++action) {
        if (action == GAME_INPUT_COMMAND_EXECUTE ||
            action == GAME_INPUT_COMMAND_PREVIOUS ||
            action == GAME_INPUT_COMMAND_NEXT)
            continue;
        if (!kittyin_action_map_has_binding(
                map, (uint16_t)action, KITTYIN_DEVICE_KEYBOARD))
            return false;
    }
    for (index = 0u;
         index < sizeof controller / sizeof controller[0]; ++index)
        if (!kittyin_action_map_has_binding(
                map, (uint16_t)controller[index],
                KITTYIN_DEVICE_GAMEPAD))
            return false;
    return true;
}

static void set_config_error(char *error, size_t error_size,
                             size_t line, const char *message)
{
    if (!error || error_size == 0u) return;
    if (line > 0u)
        (void)snprintf(
            error, error_size, "controls line %zu: %s", line, message);
    else
        (void)snprintf(error, error_size, "%s", message);
}

static bool apply_config_entry(kittyin_action_map *map, const char *key,
                               const char *value, bool *saw_version)
{
    static const char keyboard_prefix[] = "keyboard.";
    static const char controller_prefix[] = "controller.";
    long parsed;

    if (strcmp(key, "version") == 0) {
        if (!parse_bounded_integer(
                value, GAME_INPUT_CONFIG_VERSION,
                GAME_INPUT_CONFIG_VERSION, &parsed))
            return false;
        *saw_version = true;
        return true;
    }
    if (strcmp(key, "repeat-delay-ms") == 0) {
        if (!parse_bounded_integer(value, 50, 5000, &parsed))
            return false;
        return kittyin_action_map_set_repeat(
            map, (uint32_t)parsed, map->repeat_interval_ms);
    }
    if (strcmp(key, "repeat-interval-ms") == 0) {
        if (!parse_bounded_integer(value, 16, 1000, &parsed))
            return false;
        return kittyin_action_map_set_repeat(
            map, map->repeat_delay_ms, (uint32_t)parsed);
    }
    if (strcmp(key, "dead-zone") == 0) {
        if (!parse_bounded_integer(value, 1, INT16_MAX, &parsed))
            return false;
        return kittyin_action_map_set_dead_zone(map, (int)parsed);
    }
    if (strncmp(
            key, keyboard_prefix, sizeof keyboard_prefix - 1u) == 0) {
        int action = action_by_name(
            key + sizeof keyboard_prefix - 1u);
        return bind_config_list(
            map, action, KITTYIN_DEVICE_KEYBOARD, value);
    }
    if (strncmp(
            key, controller_prefix, sizeof controller_prefix - 1u) == 0) {
        int action = action_by_name(
            key + sizeof controller_prefix - 1u);
        return bind_config_list(
            map, action, KITTYIN_DEVICE_GAMEPAD, value);
    }
    return false;
}

bool game_input_load_config(game_input *input, const char *path,
                            bool required, char *error, size_t error_size)
{
    kittyin_action_map candidate;
    FILE *stream;
    char line[256];
    size_t line_number = 0u;
    bool saw_version = false;
    bool valid = true;

    if (error && error_size > 0u) error[0] = '\0';
    if (!input || !input->initialized || !path || path[0] == '\0') {
        set_config_error(
            error, error_size, 0u, "controls path is invalid");
        return false;
    }
    stream = fopen(path, "r");
    if (!stream) {
        if (!required && errno == ENOENT) return true;
        set_config_error(
            error, error_size, 0u,
            "controls file could not be opened");
        return false;
    }
    candidate = input->actions;
    while (fgets(line, sizeof line, stream)) {
        char *key;
        char *value;
        char *separator;

        ++line_number;
        if (!strchr(line, '\n') && !feof(stream)) {
            set_config_error(
                error, error_size, line_number,
                "line exceeds 255 bytes");
            valid = false;
            break;
        }
        key = trim_text(line);
        if (!key || key[0] == '\0' || key[0] == '#') continue;
        separator = strchr(key, '=');
        if (!separator) {
            set_config_error(
                error, error_size, line_number,
                "expected key=value");
            valid = false;
            break;
        }
        *separator = '\0';
        value = trim_text(separator + 1);
        key = trim_text(key);
        if (!key || !value || key[0] == '\0' ||
            value[0] == '\0' ||
            !apply_config_entry(
                &candidate, key, value, &saw_version)) {
            set_config_error(
                error, error_size, line_number,
                "unknown or invalid control binding");
            valid = false;
            break;
        }
    }
    if (ferror(stream) != 0) {
        set_config_error(
            error, error_size, line_number,
            "controls file read failed");
        valid = false;
    }
    (void)fclose(stream);
    if (valid && !saw_version) {
        set_config_error(
            error, error_size, 0u,
            "controls version is required");
        valid = false;
    }
    if (valid && !config_required_bindings(&candidate)) {
        set_config_error(
            error, error_size, 0u,
            "controls must retain keyboard commands and controller navigation");
        valid = false;
    }
    /* Keep plain Escape available alongside a custom Back key. */
    if (valid && !bind_key(
            &candidate, GAME_INPUT_CANCEL, KITTYKB_KEY_ESCAPE, 0u)) {
        set_config_error(error, error_size, 0u,
                         "no room for the Escape menu binding");
        valid = false;
    }
    if (!valid) return false;
    input->actions = candidate;
    return true;
}

size_t game_input_key(game_input *input, const kittykb_event *key,
                      kittyin_action_event *events, size_t capacity)
{
    size_t count;
    bool escape;

    if (!input || !input->initialized || !key) return 0u;
    /* Older user controls files may still have Ctrl+C bound to Quit. */
    if (key->key == 3u ||
        ((key->modifiers & KITTYKB_MOD_CTRL) != 0u &&
         (kittykb_event_matches_key(key, 'c') ||
          kittykb_event_matches_key(key, 'C'))))
        return 0u;
    escape = key->key == KITTYKB_KEY_ESCAPE &&
        (key->modifiers & ~(uint32_t)(KITTYKB_MOD_CAPS_LOCK |
                                     KITTYKB_MOD_NUM_LOCK)) == 0u;
    if (escape && key->action == KITTYKB_ACTION_REPEAT) return 0u;
    count = kittyin_action_map_key(
        &input->actions, key, events, capacity);
    /* A conflicting binding must not also quit or act on the new menu. */
    if (escape && count != 0u) {
        events[0].action = GAME_INPUT_CANCEL;
        return 1u;
    }
    return count;
}

static size_t append_mapped_count(size_t count, size_t capacity,
                                  size_t added)
{
    return added > capacity - count ? capacity : count + added;
}

size_t game_input_poll(game_input *input, int64_t now_ms,
                       uint32_t elapsed_ms, kittyin_action_event *events,
                       size_t capacity)
{
    kittyin_gamepad_event gamepad;
    size_t count = 0u;

    if (!input || !input->initialized ||
        (!events && capacity != 0u))
        return 0u;
    kittyin_gamepads_poll(&input->gamepads, now_ms);
    while (kittyin_gamepads_next(&input->gamepads, &gamepad)) {
        const size_t room = capacity - count;
        size_t added = kittyin_action_map_gamepad(
            &input->actions, &gamepad,
            room > 0u ? events + count : NULL, room);

        count = append_mapped_count(count, capacity, added);
    }
    {
        const size_t room = capacity - count;
        size_t added = kittyin_action_map_advance(
            &input->actions, elapsed_ms,
            room > 0u ? events + count : NULL, room);

        count = append_mapped_count(count, capacity, added);
    }
    return count;
}

size_t game_input_release_all(game_input *input,
                              kittyin_action_event *events,
                              size_t capacity)
{
    if (!input || !input->initialized) return 0u;
    return kittyin_action_map_release_all(
        &input->actions, events, capacity);
}

game_prompt_device game_input_prompt_device(const game_input *input)
{
    return input &&
           kittyin_action_map_active_device(&input->actions) ==
               KITTYIN_DEVICE_GAMEPAD ?
           GAME_PROMPT_CONTROLLER : GAME_PROMPT_KEYBOARD;
}

static void context_commands(
    game_mode mode, const game_input_command **commands, size_t *count)
{
    *commands = NULL;
    *count = 0u;
    switch (mode) {
    case GAME_MODE_WORLD:
        *commands = WORLD_COMMANDS;
        *count = sizeof WORLD_COMMANDS / sizeof WORLD_COMMANDS[0];
        break;
    case GAME_MODE_ENCOUNTER:
        *commands = ENCOUNTER_COMMANDS;
        *count = sizeof ENCOUNTER_COMMANDS /
                 sizeof ENCOUNTER_COMMANDS[0];
        break;
    case GAME_MODE_MATRIX:
        *commands = MATRIX_COMMANDS;
        *count = sizeof MATRIX_COMMANDS / sizeof MATRIX_COMMANDS[0];
        break;
    case GAME_MODE_DIALOGUE:
        *commands = DIALOGUE_COMMANDS;
        *count = sizeof DIALOGUE_COMMANDS / sizeof DIALOGUE_COMMANDS[0];
        break;
    case GAME_MODE_CINEMATIC:
        *commands = CINEMATIC_COMMANDS;
        *count = sizeof CINEMATIC_COMMANDS /
                 sizeof CINEMATIC_COMMANDS[0];
        break;
    case GAME_MODE_JOURNAL:
        *commands = JOURNAL_COMMANDS;
        *count = sizeof JOURNAL_COMMANDS / sizeof JOURNAL_COMMANDS[0];
        break;
    case GAME_MODE_NEW_GAME:
        *commands = NEW_GAME_COMMANDS;
        *count = sizeof NEW_GAME_COMMANDS /
                 sizeof NEW_GAME_COMMANDS[0];
        break;
    case GAME_MODE_CHARACTER:
        *commands = CHARACTER_COMMANDS;
        *count = sizeof CHARACTER_COMMANDS /
                 sizeof CHARACTER_COMMANDS[0];
        break;
    case GAME_MODE_INVENTORY:
        *commands = INVENTORY_COMMANDS;
        *count = sizeof INVENTORY_COMMANDS /
                 sizeof INVENTORY_COMMANDS[0];
        break;
    case GAME_MODE_VENDOR:
        *commands = VENDOR_COMMANDS;
        *count = sizeof VENDOR_COMMANDS / sizeof VENDOR_COMMANDS[0];
        break;
    case GAME_MODE_SERVICES:
        *commands = SERVICES_COMMANDS;
        *count = sizeof SERVICES_COMMANDS / sizeof SERVICES_COMMANDS[0];
        break;
    case GAME_MODE_TERMINAL:
        *commands = TERMINAL_COMMANDS;
        *count = sizeof TERMINAL_COMMANDS / sizeof TERMINAL_COMMANDS[0];
        break;
    case GAME_MODE_INTERLUDE:
        break;
    }
}

size_t game_input_command_count(game_mode mode)
{
    const game_input_command *commands;
    size_t count;

    context_commands(mode, &commands, &count);
    (void)commands;
    return count + sizeof SYSTEM_COMMANDS / sizeof SYSTEM_COMMANDS[0];
}

static const game_input_command *selected_command(const game_state *game)
{
    const game_input_command *commands;
    size_t context_count;
    size_t total;
    size_t cursor;

    if (!game) return NULL;
    context_commands(game->mode, &commands, &context_count);
    total = context_count +
            sizeof SYSTEM_COMMANDS / sizeof SYSTEM_COMMANDS[0];
    if (total == 0u) return NULL;
    cursor = game->input_command_cursor >= 0 ?
             (size_t)game->input_command_cursor % total : 0u;
    if (cursor < context_count) return commands + cursor;
    return SYSTEM_COMMANDS + (cursor - context_count);
}

const char *game_input_command_label(const game_state *game)
{
    const game_input_command *command = selected_command(game);

    if (game && command == &CINEMATIC_COMMANDS[0] &&
        game->accessibility_hold_actions == GAME_HOLD_ACTIONS_TOGGLE)
        return "TOGGLE SKIP";
    return command ? command->label : "COMMAND";
}

static void move_command_cursor(game_state *game, int direction)
{
    size_t count;
    int cursor;

    if (!game || (direction != -1 && direction != 1)) return;
    count = game_input_command_count(game->mode);
    if (count == 0u) return;
    cursor = game->input_command_cursor;
    if (cursor < 0 || (size_t)cursor >= count) cursor = 0;
    cursor = (cursor + direction + (int)count) % (int)count;
    game->input_command_cursor = cursor;
    (void)snprintf(
        game->message, sizeof game->message,
        "Controller command: %s.", game_input_command_label(game));
}

static uint32_t direct_action_key(game_input_action action)
{
    static const uint32_t keys[GAME_INPUT_ACTION_COUNT] = {
        [GAME_INPUT_SAVE] = KITTYKB_KEY_F5,
        [GAME_INPUT_LOAD] = KITTYKB_KEY_F9,
        [GAME_INPUT_QUIT] = 'q',
        [GAME_INPUT_KEY_X] = 'x',
        [GAME_INPUT_KEY_Z] = 'z',
        [GAME_INPUT_KEY_C] = 'c',
        [GAME_INPUT_KEY_U] = 'u',
        [GAME_INPUT_KEY_T] = 't',
        [GAME_INPUT_KEY_R] = 'r',
        [GAME_INPUT_KEY_G] = 'g',
        [GAME_INPUT_KEY_V] = 'v',
        [GAME_INPUT_KEY_P] = 'p',
        [GAME_INPUT_KEY_M] = 'm',
        [GAME_INPUT_KEY_F] = 'f',
        [GAME_INPUT_KEY_H] = 'h',
        [GAME_INPUT_KEY_L] = 'l',
        [GAME_INPUT_KEY_B] = 'b',
        [GAME_INPUT_KEY_J] = 'j',
        [GAME_INPUT_KEY_K] = 'k',
        [GAME_INPUT_KEY_E] = 'e',
        [GAME_INPUT_KEY_Y] = 'y',
        [GAME_INPUT_KEY_N] = 'n',
        [GAME_INPUT_KEY_Q] = 'q',
        [GAME_INPUT_KEY_I] = 'i',
        [GAME_INPUT_DIGIT_0] = '0',
        [GAME_INPUT_DIGIT_1] = '1',
        [GAME_INPUT_DIGIT_2] = '2',
        [GAME_INPUT_DIGIT_3] = '3',
        [GAME_INPUT_DIGIT_4] = '4',
        [GAME_INPUT_DIGIT_5] = '5',
        [GAME_INPUT_DIGIT_6] = '6',
        [GAME_INPUT_DIGIT_7] = '7',
        [GAME_INPUT_DIGIT_8] = '8',
        [GAME_INPUT_DIGIT_9] = '9'
    };

    return action >= GAME_INPUT_UP && action < GAME_INPUT_ACTION_COUNT ?
           keys[(int)action] : 0u;
}

static uint8_t keyboard_action_phase(kittyin_action_phase phase)
{
    if (phase == KITTYIN_ACTION_PRESS)
        return (uint8_t)KITTYKB_ACTION_PRESS;
    if (phase == KITTYIN_ACTION_REPEAT)
        return (uint8_t)KITTYKB_ACTION_REPEAT;
    return (uint8_t)KITTYKB_ACTION_RELEASE;
}

bool game_input_resolve(game_input *input, game_state *game,
                        const kittyin_action_event *action,
                        kittykb_event *key)
{
    game_input_action action_id;
    uint32_t resolved = 0u;
    uint32_t modifiers = 0u;

    if (!input || !input->initialized || !game || !action || !key ||
        action->action >= GAME_INPUT_ACTION_COUNT)
        return false;
    action_id = (game_input_action)action->action;
    if (action->phase != KITTYIN_ACTION_RELEASE)
        game_set_prompt_device(
            game,
            action->device == KITTYIN_DEVICE_GAMEPAD ?
            GAME_PROMPT_CONTROLLER : GAME_PROMPT_KEYBOARD);
    if (action_id == GAME_INPUT_COMMAND_PREVIOUS ||
        action_id == GAME_INPUT_COMMAND_NEXT) {
        if (action->phase != KITTYIN_ACTION_RELEASE) {
            if (game_safehouse_callback_pending_runner(game) >= 0)
                (void)game_action(game);
            else
                move_command_cursor(
                    game,
                    action_id == GAME_INPUT_COMMAND_PREVIOUS ? -1 : 1);
        }
        return false;
    }
    if (action_id == GAME_INPUT_COMMAND_EXECUTE) {
        const game_input_command *command;
        uint8_t gamepad = action->gamepad;

        if (action->device == KITTYIN_DEVICE_GAMEPAD &&
            gamepad < KITTYIN_GAMEPAD_CAPACITY &&
            action->phase != KITTYIN_ACTION_PRESS) {
            resolved = input->held_command_key[gamepad];
            modifiers = input->held_command_modifiers[gamepad];
        }
        if (resolved == 0u) {
            command = selected_command(game);
            if (!command) return false;
            resolved = command->key;
            modifiers = command->modifiers;
            if (action->device == KITTYIN_DEVICE_GAMEPAD &&
                gamepad < KITTYIN_GAMEPAD_CAPACITY) {
                input->held_command_key[gamepad] = resolved;
                input->held_command_modifiers[gamepad] = modifiers;
            }
        }
        if (action->device == KITTYIN_DEVICE_GAMEPAD &&
            gamepad < KITTYIN_GAMEPAD_CAPACITY &&
            action->phase == KITTYIN_ACTION_RELEASE) {
            input->held_command_key[gamepad] = 0u;
            input->held_command_modifiers[gamepad] = 0u;
        }
    } else if (action_id == GAME_INPUT_UP) {
        resolved = action->device == KITTYIN_DEVICE_GAMEPAD ?
                   KITTYKB_KEY_UP : 'w';
    } else if (action_id == GAME_INPUT_DOWN) {
        resolved = action->device == KITTYIN_DEVICE_GAMEPAD ?
                   KITTYKB_KEY_DOWN : 's';
    } else if (action_id == GAME_INPUT_LEFT) {
        resolved = action->device == KITTYIN_DEVICE_GAMEPAD ?
                   KITTYKB_KEY_LEFT : 'a';
    } else if (action_id == GAME_INPUT_RIGHT) {
        resolved = action->device == KITTYIN_DEVICE_GAMEPAD ?
                   KITTYKB_KEY_RIGHT : 'd';
    } else if (action_id == GAME_INPUT_CONFIRM) {
        resolved = KITTYKB_KEY_ENTER;
    } else if (action_id == GAME_INPUT_CANCEL) {
        resolved = KITTYKB_KEY_ESCAPE;
    } else {
        resolved = direct_action_key(action_id);
        if (action_id == GAME_INPUT_QUIT)
            modifiers = KITTYKB_MOD_CTRL;
    }
    if (resolved == 0u) return false;
    *key = (kittykb_event){0};
    key->key = resolved;
    key->shifted_key = resolved;
    key->base_layout_key = resolved;
    key->modifiers = modifiers;
    key->action = keyboard_action_phase(action->phase);
    return true;
}

static bool fail_mapper_test(char *error, size_t error_size,
                             const char *message)
{
    if (error && error_size > 0u)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

bool game_input_mapper_selftest(char *error, size_t error_size,
                                game_input_mapper_report *report)
{
    game_input input;
    game_input_mapper_report result = {0};
    kittyin_action_event events[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event gamepad = {0};
    kittykb_event key = {0};
    size_t count;
    int mode;

    if (!game_input_init(&input))
        return fail_mapper_test(
            error, error_size,
            "default semantic input bindings did not fit");
    result.actions = GAME_INPUT_ACTION_COUNT;
    result.devices = 2;
    key.key = 'w';
    key.shifted_key = 'w';
    key.base_layout_key = 'w';
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, events, GAME_INPUT_EVENT_CAPACITY);
    if (count != 1u || events[0].action != GAME_INPUT_UP ||
        events[0].device != KITTYIN_DEVICE_KEYBOARD)
        return fail_mapper_test(
            error, error_size, "keyboard semantic mapping failed");

    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        events, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_AXIS;
    gamepad.control = 1u;
    gamepad.value = -11999;
    if (kittyin_action_map_gamepad(
            &input.actions, &gamepad,
            events, GAME_INPUT_EVENT_CAPACITY) != 0u)
        return fail_mapper_test(
            error, error_size,
            "analog value inside the dead zone produced movement");
    result.dead_zone_checks++;
    gamepad.value = -12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        events, GAME_INPUT_EVENT_CAPACITY);
    if (count != 1u || events[0].action != GAME_INPUT_UP ||
        events[0].device != KITTYIN_DEVICE_GAMEPAD ||
        game_input_prompt_device(&input) != GAME_PROMPT_CONTROLLER)
        return fail_mapper_test(
            error, error_size,
            "analog dead-zone boundary did not map to controller input");
    result.dead_zone_checks++;
    count = kittyin_action_map_advance(
        &input.actions, input.actions.repeat_delay_ms,
        events, GAME_INPUT_EVENT_CAPACITY);
    if (count != 1u || events[0].phase != KITTYIN_ACTION_REPEAT)
        return fail_mapper_test(
            error, error_size,
            "held controller direction did not repeat deterministically");
    result.repeat_checks++;
    gamepad.kind = KITTYIN_GAMEPAD_DISCONNECTED;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        events, GAME_INPUT_EVENT_CAPACITY);
    if (count != 1u || events[0].phase != KITTYIN_ACTION_RELEASE ||
        game_input_prompt_device(&input) != GAME_PROMPT_KEYBOARD)
        return fail_mapper_test(
            error, error_size,
            "controller disconnect did not release held input");
    result.hotplug_checks++;

    if (kittyin_action_map_unbind(
            &input.actions, GAME_INPUT_CONFIRM,
            KITTYIN_DEVICE_KEYBOARD) < 1u ||
        !kittyin_action_map_bind_key(
            &input.actions, GAME_INPUT_CONFIRM, 'k', 0u))
        return fail_mapper_test(
            error, error_size, "keyboard remap setup failed");
    key.key = KITTYKB_KEY_ENTER;
    key.shifted_key = KITTYKB_KEY_ENTER;
    key.base_layout_key = KITTYKB_KEY_ENTER;
    if (game_input_key(
            &input, &key, events, GAME_INPUT_EVENT_CAPACITY) != 0u)
        return fail_mapper_test(
            error, error_size,
            "removed keyboard binding remained active");
    key.key = 'k';
    key.shifted_key = 'k';
    key.base_layout_key = 'k';
    count = game_input_key(
        &input, &key, events, GAME_INPUT_EVENT_CAPACITY);
    {
        size_t index;
        bool found = false;

        for (index = 0u; index < count; ++index)
            if (events[index].action == GAME_INPUT_CONFIRM)
                found = true;
        if (!found)
            return fail_mapper_test(
                error, error_size,
                "replacement keyboard binding was inactive");
    }
    result.remap_checks++;

    if (kittyin_action_map_unbind(
            &input.actions, GAME_INPUT_CONFIRM,
            KITTYIN_DEVICE_GAMEPAD) < 1u ||
        !kittyin_action_map_bind_gamepad_button(
            &input.actions, GAME_INPUT_CONFIRM,
            KITTYIN_GAMEPAD_ANY, 11u))
        return fail_mapper_test(
            error, error_size, "controller remap setup failed");
    gamepad = (kittyin_gamepad_event){0};
    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        events, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_BUTTON;
    gamepad.control = 0u;
    gamepad.value = 1;
    if (kittyin_action_map_gamepad(
            &input.actions, &gamepad,
            events, GAME_INPUT_EVENT_CAPACITY) != 0u)
        return fail_mapper_test(
            error, error_size,
            "removed controller binding remained active");
    gamepad.control = 11u;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        events, GAME_INPUT_EVENT_CAPACITY);
    if (count != 1u || events[0].action != GAME_INPUT_CONFIRM)
        return fail_mapper_test(
            error, error_size,
            "replacement controller binding was inactive");
    result.remap_checks++;

    {
        int direction;
        for (direction = 0; direction < 2; ++direction) {
            game_state game;
            kittyin_action_event command = {0};
            kittykb_event resolved_key = {0};
            int command_cursor = 1;

            game_init(&game);
            game.mission_stage = 3;
            game.cinematic_seen_mask |= UINT32_C(1) << 9u;
            if (game_open_services(&game) == GAME_EVENT_NONE ||
                game_safehouse_callback_pending_runner(&game) != 0)
                return fail_mapper_test(
                    error, error_size,
                    "safehouse callback command gate fixture failed");
            game.input_command_cursor = command_cursor;
            command.action = (uint16_t)(direction == 0 ?
                GAME_INPUT_COMMAND_PREVIOUS : GAME_INPUT_COMMAND_NEXT);
            command.phase = KITTYIN_ACTION_PRESS;
            command.device = KITTYIN_DEVICE_GAMEPAD;
            if (game_input_resolve(
                    &input, &game, &command, &resolved_key) ||
                game.input_command_cursor != command_cursor ||
                game_safehouse_callback_pending_runner(&game) >= 0 ||
                !game_safehouse_callback_seen(&game, 0))
                return fail_mapper_test(
                    error, error_size,
                    "controller command navigation bypassed callback modal");
            result.modal_gate_checks++;
        }
    }

    for (mode = GAME_MODE_WORLD; mode <= GAME_MODE_TERMINAL; ++mode) {
        game_state game;

        game_init(&game);
        game.mode = (game_mode)mode;
        if (game_input_command_count(game.mode) < 3u ||
            strcmp(game_input_command_label(&game), "COMMAND") == 0)
            return fail_mapper_test(
                error, error_size,
                "a game mode lacks controller command coverage");
        result.mode_commands++;
    }
    if (result.actions != 43 || result.devices != 2 ||
        result.mode_commands != 13 || result.hotplug_checks != 1 ||
        result.remap_checks != 2 || result.dead_zone_checks != 2 ||
        result.repeat_checks != 1 || result.modal_gate_checks != 2)
        return fail_mapper_test(
            error, error_size,
            "semantic input acceptance coverage is incomplete");
    game_input_shutdown(&input);
    if (report) *report = result;
    if (error && error_size > 0u) error[0] = '\0';
    return true;
}
