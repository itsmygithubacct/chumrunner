#include "accessibility.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

enum accessibility_config_field {
    ACCESSIBILITY_FIELD_VERSION = 0,
    ACCESSIBILITY_FIELD_TEXT_SPEED = 1,
    ACCESSIBILITY_FIELD_BATTLE_SPEED = 2,
    ACCESSIBILITY_FIELD_REDUCED_MOTION = 3,
    ACCESSIBILITY_FIELD_REDUCED_FLASH = 4,
    ACCESSIBILITY_FIELD_HOLD_ACTIONS = 5,
    ACCESSIBILITY_FIELD_TACTICAL_ASSIST = 6,
    ACCESSIBILITY_FIELD_COUNT = 7
};

static void accessibility_error(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size > 0u)
        (void)snprintf(error, error_size, "%s", message);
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

static bool parse_bool(const char *value, bool *parsed)
{
    if (!value || !parsed) return false;
    if (strcmp(value, "true") == 0) {
        *parsed = true;
        return true;
    }
    if (strcmp(value, "false") == 0) {
        *parsed = false;
        return true;
    }
    return false;
}

const char *game_accessibility_text_speed_name(game_text_speed speed)
{
    static const char *const names[] = {
        "slow", "normal", "fast", "instant"
    };

    return speed >= GAME_TEXT_SPEED_SLOW &&
           speed <= GAME_TEXT_SPEED_INSTANT ?
           names[(int)speed] : "invalid";
}

const char *game_accessibility_battle_speed_name(game_battle_speed speed)
{
    static const char *const names[] = {
        "deliberate", "normal", "fast"
    };

    return speed >= GAME_BATTLE_SPEED_DELIBERATE &&
           speed <= GAME_BATTLE_SPEED_FAST ?
           names[(int)speed] : "invalid";
}

const char *game_accessibility_hold_mode_name(
    game_hold_action_mode mode)
{
    static const char *const names[] = {"hold", "toggle"};

    return mode >= GAME_HOLD_ACTIONS_HOLD &&
           mode <= GAME_HOLD_ACTIONS_TOGGLE ?
           names[(int)mode] : "invalid";
}

const char *game_accessibility_tactical_assist_name(
    game_tactical_assist assist)
{
    static const char *const names[] = {"preview", "quick"};

    return assist >= GAME_TACTICAL_ASSIST_PREVIEW &&
           assist <= GAME_TACTICAL_ASSIST_QUICK ?
           names[(int)assist] : "invalid";
}

void game_accessibility_settings_init(
    game_accessibility_settings *settings)
{
    if (!settings) return;
    *settings = (game_accessibility_settings){
        .text_speed = GAME_TEXT_SPEED_INSTANT,
        .battle_speed = GAME_BATTLE_SPEED_NORMAL,
        .reduced_motion = false,
        .reduced_flash = false,
        .hold_actions = GAME_HOLD_ACTIONS_HOLD,
        .tactical_assist = GAME_TACTICAL_ASSIST_PREVIEW
    };
}

bool game_accessibility_settings_valid(
    const game_accessibility_settings *settings)
{
    return settings &&
           settings->text_speed >= GAME_TEXT_SPEED_SLOW &&
           settings->text_speed <= GAME_TEXT_SPEED_INSTANT &&
           settings->battle_speed >= GAME_BATTLE_SPEED_DELIBERATE &&
           settings->battle_speed <= GAME_BATTLE_SPEED_FAST &&
           settings->hold_actions >= GAME_HOLD_ACTIONS_HOLD &&
           settings->hold_actions <= GAME_HOLD_ACTIONS_TOGGLE &&
           settings->tactical_assist >= GAME_TACTICAL_ASSIST_PREVIEW &&
           settings->tactical_assist <= GAME_TACTICAL_ASSIST_QUICK;
}

static int accessibility_field(const char *key)
{
    static const char *const keys[ACCESSIBILITY_FIELD_COUNT] = {
        "version",
        "text-speed",
        "battle-speed",
        "reduced-motion",
        "reduced-flash",
        "hold-actions",
        "tactical-assist"
    };
    int index;

    if (!key) return -1;
    for (index = 0; index < ACCESSIBILITY_FIELD_COUNT; ++index)
        if (strcmp(key, keys[index]) == 0) return index;
    return -1;
}

static bool parse_text_speed(
    const char *value, game_text_speed *speed)
{
    int candidate;

    if (!value || !speed) return false;
    for (candidate = GAME_TEXT_SPEED_SLOW;
         candidate <= GAME_TEXT_SPEED_INSTANT; ++candidate)
        if (strcmp(
                value,
                game_accessibility_text_speed_name(
                    (game_text_speed)candidate)) == 0) {
            *speed = (game_text_speed)candidate;
            return true;
        }
    return false;
}

static bool parse_battle_speed(
    const char *value, game_battle_speed *speed)
{
    int candidate;

    if (!value || !speed) return false;
    for (candidate = GAME_BATTLE_SPEED_DELIBERATE;
         candidate <= GAME_BATTLE_SPEED_FAST; ++candidate)
        if (strcmp(
                value,
                game_accessibility_battle_speed_name(
                    (game_battle_speed)candidate)) == 0) {
            *speed = (game_battle_speed)candidate;
            return true;
        }
    return false;
}

static bool parse_hold_mode(
    const char *value, game_hold_action_mode *mode)
{
    int candidate;

    if (!value || !mode) return false;
    for (candidate = GAME_HOLD_ACTIONS_HOLD;
         candidate <= GAME_HOLD_ACTIONS_TOGGLE; ++candidate)
        if (strcmp(
                value,
                game_accessibility_hold_mode_name(
                    (game_hold_action_mode)candidate)) == 0) {
            *mode = (game_hold_action_mode)candidate;
            return true;
        }
    return false;
}

static bool parse_tactical_assist(
    const char *value, game_tactical_assist *assist)
{
    int candidate;

    if (!value || !assist) return false;
    for (candidate = GAME_TACTICAL_ASSIST_PREVIEW;
         candidate <= GAME_TACTICAL_ASSIST_QUICK; ++candidate)
        if (strcmp(
                value,
                game_accessibility_tactical_assist_name(
                    (game_tactical_assist)candidate)) == 0) {
            *assist = (game_tactical_assist)candidate;
            return true;
        }
    return false;
}

static bool apply_config_value(
    game_accessibility_settings *settings, int field,
    const char *value)
{
    bool flag;

    if (!settings || !value) return false;
    switch (field) {
    case ACCESSIBILITY_FIELD_VERSION:
        return strcmp(value, "1") == 0;
    case ACCESSIBILITY_FIELD_TEXT_SPEED:
        return parse_text_speed(value, &settings->text_speed);
    case ACCESSIBILITY_FIELD_BATTLE_SPEED:
        return parse_battle_speed(value, &settings->battle_speed);
    case ACCESSIBILITY_FIELD_REDUCED_MOTION:
        if (!parse_bool(value, &flag)) return false;
        settings->reduced_motion = flag;
        return true;
    case ACCESSIBILITY_FIELD_REDUCED_FLASH:
        if (!parse_bool(value, &flag)) return false;
        settings->reduced_flash = flag;
        return true;
    case ACCESSIBILITY_FIELD_HOLD_ACTIONS:
        return parse_hold_mode(value, &settings->hold_actions);
    case ACCESSIBILITY_FIELD_TACTICAL_ASSIST:
        return parse_tactical_assist(value, &settings->tactical_assist);
    default:
        return false;
    }
}

bool game_accessibility_load_config(
    game_accessibility_settings *settings, const char *path,
    bool required, char *error, size_t error_size)
{
    game_accessibility_settings candidate;
    bool seen[ACCESSIBILITY_FIELD_COUNT] = {false};
    FILE *stream;
    char buffer[256];
    int line_number = 0;
    bool valid = true;

    if (!settings || !path || path[0] == '\0') {
        accessibility_error(error, error_size, "config path is required");
        return false;
    }
    stream = fopen(path, "r");
    if (!stream) {
        if (!required && errno == ENOENT) {
            if (error && error_size > 0u) error[0] = '\0';
            return true;
        }
        accessibility_error(
            error, error_size, "accessibility config could not be opened");
        return false;
    }
    game_accessibility_settings_init(&candidate);
    while (valid && fgets(buffer, sizeof buffer, stream)) {
        char *line;
        char *separator;
        char *key;
        char *value;
        int field;
        size_t length;

        line_number++;
        length = strlen(buffer);
        if (length == sizeof buffer - 1u &&
            buffer[length - 1u] != '\n' && !feof(stream)) {
            accessibility_error(
                error, error_size, "accessibility config line is too long");
            valid = false;
            break;
        }
        line = trim_text(buffer);
        if (line[0] == '\0' || line[0] == '#') continue;
        separator = strchr(line, '=');
        if (!separator || strchr(separator + 1, '=') != NULL) {
            accessibility_error(
                error, error_size,
                "accessibility config entries must be key=value");
            valid = false;
            break;
        }
        *separator = '\0';
        key = trim_text(line);
        value = trim_text(separator + 1);
        field = accessibility_field(key);
        if (field < 0) {
            accessibility_error(
                error, error_size,
                "accessibility config contains an unknown key");
            valid = false;
            break;
        }
        if (seen[field]) {
            accessibility_error(
                error, error_size,
                "accessibility config contains a duplicate key");
            valid = false;
            break;
        }
        if (!apply_config_value(&candidate, field, value)) {
            char message[128];
            (void)snprintf(
                message, sizeof message,
                "invalid accessibility value on line %d", line_number);
            accessibility_error(error, error_size, message);
            valid = false;
            break;
        }
        seen[field] = true;
    }
    if (valid && ferror(stream)) {
        accessibility_error(
            error, error_size, "accessibility config could not be read");
        valid = false;
    }
    if (fclose(stream) != 0 && valid) {
        accessibility_error(
            error, error_size, "accessibility config could not be closed");
        valid = false;
    }
    if (valid) {
        int field;
        for (field = 0; field < ACCESSIBILITY_FIELD_COUNT; ++field)
            if (!seen[field]) {
                accessibility_error(
                    error, error_size,
                    "accessibility config is missing a required key");
                valid = false;
                break;
            }
    }
    if (valid && !game_accessibility_settings_valid(&candidate)) {
        accessibility_error(
            error, error_size, "accessibility config is inconsistent");
        valid = false;
    }
    if (!valid) return false;
    *settings = candidate;
    if (error && error_size > 0u) error[0] = '\0';
    return true;
}

void game_accessibility_apply(
    game_state *game, const game_accessibility_settings *settings)
{
    if (!game || !game_accessibility_settings_valid(settings)) return;
    game->accessibility_text_speed = settings->text_speed;
    game->accessibility_battle_speed = settings->battle_speed;
    game->cinematic_reduced_motion = settings->reduced_motion ? 1 : 0;
    game->accessibility_reduced_flash =
        settings->reduced_flash ? 1 : 0;
    game->accessibility_hold_actions = settings->hold_actions;
    game->accessibility_tactical_assist = settings->tactical_assist;
    game_accessibility_reset_text(game);
}

size_t game_accessibility_visible_characters(
    const game_state *game, size_t total)
{
    uint64_t ticks;
    uint64_t visible;

    if (!game || total == 0u) return 0u;
    if (game->accessibility_text_speed == GAME_TEXT_SPEED_INSTANT ||
        game->accessibility_text_ticks == UINT32_MAX)
        return total;
    ticks = game->accessibility_text_ticks;
    if (game->accessibility_text_speed == GAME_TEXT_SPEED_SLOW)
        visible = ticks / UINT64_C(2);
    else if (game->accessibility_text_speed == GAME_TEXT_SPEED_NORMAL)
        visible = ticks * UINT64_C(2);
    else
        visible = ticks * UINT64_C(4);
    return visible >= (uint64_t)total ? total : (size_t)visible;
}

static size_t caption_length(const chum_cinematic_caption *caption)
{
    size_t total = 0u;
    size_t index;

    if (!caption) return 0u;
    for (index = 0u; index < caption->line_count; ++index) {
        total += strlen(caption->lines[index]);
        if (index + 1u < caption->line_count) total++;
    }
    return total;
}

size_t game_accessibility_current_text_length(const game_state *game)
{
    if (!game) return 0u;
    if (game->mode == GAME_MODE_DIALOGUE) {
        const chum_dialogue *dialogue =
            game_content_dialogue(game->dialogue_id);
        return dialogue ? strlen(dialogue->prompt) : 0u;
    }
    if (game->mode == GAME_MODE_CINEMATIC) {
        const chum_cinematic *cinematic =
            game_content_cinematic(game->cinematic_id);
        if (!cinematic || game->cinematic_page < 0 ||
            (size_t)game->cinematic_page >= cinematic->caption_count)
            return 0u;
        return caption_length(
            &cinematic->captions[game->cinematic_page]);
    }
    if (game->mode == GAME_MODE_INTERLUDE) {
        const chum_interlude *interlude =
            game_content_interlude(game->interlude_id);
        if (!interlude || game->interlude_page < 0 ||
            (size_t)game->interlude_page >= interlude->page_count)
            return 0u;
        return caption_length(
            &interlude->pages[game->interlude_page]);
    }
    return 0u;
}

bool game_accessibility_current_text_complete(const game_state *game)
{
    size_t total = game_accessibility_current_text_length(game);

    return total == 0u ||
           game_accessibility_visible_characters(game, total) == total;
}

void game_accessibility_complete_current_text(game_state *game)
{
    if (game) game->accessibility_text_ticks = UINT32_MAX;
}

void game_accessibility_reset_text(game_state *game)
{
    if (game) game->accessibility_text_ticks = 0u;
}
