/*
 * Player settings: menu rows, stepping rules, persistence, and the
 * runtime difficulty policy.
 */

#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const SETTING_LABELS[CHUM_SETTING_COUNT] = {
    [CHUM_SETTING_DIFFICULTY] = "DIFFICULTY",
    [CHUM_SETTING_MASTER] = "MASTER VOLUME",
    [CHUM_SETTING_MUSIC] = "MUSIC",
    [CHUM_SETTING_SFX] = "EFFECTS",
    [CHUM_SETTING_UI] = "INTERFACE",
    [CHUM_SETTING_AMBIENCE] = "AMBIENCE",
    [CHUM_SETTING_MUTE] = "MUTE ALL",
    [CHUM_SETTING_TEXT_SPEED] = "TEXT SPEED",
    [CHUM_SETTING_BATTLE_SPEED] = "BATTLE SPEED",
    [CHUM_SETTING_TACTICAL_ASSIST] = "TACTICAL ASSIST",
    [CHUM_SETTING_HOLD_ACTIONS] = "HOLD ACTIONS",
    [CHUM_SETTING_REDUCED_MOTION] = "REDUCED MOTION",
    [CHUM_SETTING_REDUCED_FLASH] = "REDUCED FLASH",
    [CHUM_SETTING_TRANSPORT] = "FRAME TRANSPORT",
    [CHUM_SETTING_SCALE] = "MAX FRAME SCALE",
    [CHUM_SETTING_MOUSE] = "MOUSE",
    [CHUM_SETTING_ATTRACT] = "TITLE DEMO"
};

static const char *const SETTING_HELP[CHUM_SETTING_COUNT] = {
    [CHUM_SETTING_DIFFICULTY] =
        "Changes incoming damage, your damage, and Matrix trace gain.",
    [CHUM_SETTING_MASTER] = "Scales every sound bus.",
    [CHUM_SETTING_MUSIC] = "District, combat, Matrix, and story themes.",
    [CHUM_SETTING_SFX] = "Weapons, spells, hits, alarms, and Matrix cues.",
    [CHUM_SETTING_UI] = "Menu, dialogue, save, and reward cues.",
    [CHUM_SETTING_AMBIENCE] = "District rain, crowds, pumps, and machinery.",
    [CHUM_SETTING_MUTE] = "Silences every bus without losing levels.",
    [CHUM_SETTING_TEXT_SPEED] = "How fast dialogue and captions reveal.",
    [CHUM_SETTING_BATTLE_SPEED] = "Pace of hostile turns and effects.",
    [CHUM_SETTING_TACTICAL_ASSIST] =
        "PREVIEW confirms each shot; QUICK fires at once.",
    [CHUM_SETTING_HOLD_ACTIONS] = "Hold or tap to toggle held actions.",
    [CHUM_SETTING_REDUCED_MOTION] =
        "Stops camera pans, wipes, shake, and drifting effects.",
    [CHUM_SETTING_REDUCED_FLASH] = "Removes full-frame damage flashes.",
    [CHUM_SETTING_TRANSPORT] =
        "SHARED is fastest locally; INLINE works over SSH.",
    [CHUM_SETTING_SCALE] = "Largest integer zoom of the 320x240 frame.",
    [CHUM_SETTING_MOUSE] = "Point and click menus, wheel scrolls lists.",
    [CHUM_SETTING_ATTRACT] = "Play the demo reel when the title is idle."
};

static const kilix_game_audio_bus SETTING_BUS[CHUM_SETTING_COUNT] = {
    [CHUM_SETTING_MASTER] = KILIX_GAME_AUDIO_BUS_MASTER,
    [CHUM_SETTING_MUSIC] = KILIX_GAME_AUDIO_BUS_MUSIC,
    [CHUM_SETTING_SFX] = KILIX_GAME_AUDIO_BUS_SFX,
    [CHUM_SETTING_UI] = KILIX_GAME_AUDIO_BUS_UI,
    [CHUM_SETTING_AMBIENCE] = KILIX_GAME_AUDIO_BUS_AMBIENCE
};

static bool volume_row(chum_setting_id id)
{
    return id == CHUM_SETTING_MASTER || id == CHUM_SETTING_MUSIC ||
           id == CHUM_SETTING_SFX || id == CHUM_SETTING_UI ||
           id == CHUM_SETTING_AMBIENCE;
}

void chum_settings_init(chum_settings *settings)
{
    if (!settings) return;
    (void)memset(settings, 0, sizeof *settings);
    game_audio_settings_init(&settings->audio);
    game_accessibility_settings_init(&settings->accessibility);
    settings->difficulty = GAME_DIFFICULTY_STANDARD;
    settings->transport = CHUM_FRAME_TRANSPORT_AUTO;
    settings->scale = CHUM_FRAME_SCALE_AUTO;
    settings->mouse = true;
    settings->attract = true;
}

bool chum_settings_valid(const chum_settings *settings)
{
    return settings && game_audio_settings_valid(&settings->audio) &&
           game_accessibility_settings_valid(&settings->accessibility) &&
           (int)settings->difficulty >= 0 &&
           settings->difficulty < GAME_DIFFICULTY_COUNT &&
           (int)settings->transport >= 0 &&
           settings->transport < CHUM_FRAME_TRANSPORT_COUNT &&
           (int)settings->scale >= 0 &&
           settings->scale < CHUM_FRAME_SCALE_COUNT;
}

const char *chum_setting_label(chum_setting_id id)
{
    return (int)id >= 0 && id < CHUM_SETTING_COUNT ?
        SETTING_LABELS[id] : "";
}

const char *chum_setting_help(chum_setting_id id)
{
    return (int)id >= 0 && id < CHUM_SETTING_COUNT ?
        SETTING_HELP[id] : "";
}

const char *chum_difficulty_name(game_difficulty difficulty)
{
    switch (difficulty) {
    case GAME_DIFFICULTY_STORY: return "STORY";
    case GAME_DIFFICULTY_HARDBOILED: return "HARDBOILED";
    case GAME_DIFFICULTY_STANDARD:
    case GAME_DIFFICULTY_COUNT:
    default: return "STANDARD";
    }
}

const char *chum_difficulty_summary(game_difficulty difficulty)
{
    switch (difficulty) {
    case GAME_DIFFICULTY_STORY:
        return "Softer hits, harder shots, slower trace. For the plot.";
    case GAME_DIFFICULTY_HARDBOILED:
        return "Heavier hits and a hungrier trace. Plan every move.";
    case GAME_DIFFICULTY_STANDARD:
    case GAME_DIFFICULTY_COUNT:
    default:
        return "The authored balance. Mistakes hurt; recovery is fair.";
    }
}

static const char *transport_name(chum_frame_transport transport)
{
    switch (transport) {
    case CHUM_FRAME_TRANSPORT_SHARED: return "SHARED MEMORY";
    case CHUM_FRAME_TRANSPORT_INLINE: return "INLINE";
    case CHUM_FRAME_TRANSPORT_AUTO:
    case CHUM_FRAME_TRANSPORT_COUNT:
    default: return "AUTO";
    }
}

static const char *scale_name(chum_frame_scale scale)
{
    switch (scale) {
    case CHUM_FRAME_SCALE_2X: return "2X";
    case CHUM_FRAME_SCALE_3X: return "3X";
    case CHUM_FRAME_SCALE_4X: return "4X";
    case CHUM_FRAME_SCALE_AUTO:
    case CHUM_FRAME_SCALE_COUNT:
    default: return "AUTO";
    }
}

int chum_settings_scale_cap(const chum_settings *settings)
{
    if (!settings) return 6;
    switch (settings->scale) {
    case CHUM_FRAME_SCALE_2X: return 2;
    case CHUM_FRAME_SCALE_3X: return 3;
    case CHUM_FRAME_SCALE_4X: return 4;
    case CHUM_FRAME_SCALE_AUTO:
    case CHUM_FRAME_SCALE_COUNT:
    default: return 6;
    }
}

static const char *on_off(bool value)
{
    return value ? "ON" : "OFF";
}

void chum_setting_value(const chum_settings *settings, chum_setting_id id,
                        char *out, size_t out_size)
{
    const game_accessibility_settings *access;
    if (!out || out_size == 0u) return;
    out[0] = '\0';
    if (!settings) return;
    access = &settings->accessibility;
    if (volume_row(id)) {
        (void)snprintf(out, out_size, "%d%%",
                       settings->audio.volumes[SETTING_BUS[id]]);
        return;
    }
    switch (id) {
    case CHUM_SETTING_DIFFICULTY:
        (void)snprintf(out, out_size, "%s",
                       chum_difficulty_name(settings->difficulty));
        break;
    case CHUM_SETTING_MUTE:
        (void)snprintf(out, out_size, "%s", on_off(settings->audio.muted));
        break;
    case CHUM_SETTING_TEXT_SPEED:
        (void)snprintf(out, out_size, "%s",
                       game_accessibility_text_speed_name(access->text_speed));
        break;
    case CHUM_SETTING_BATTLE_SPEED:
        (void)snprintf(
            out, out_size, "%s",
            game_accessibility_battle_speed_name(access->battle_speed));
        break;
    case CHUM_SETTING_TACTICAL_ASSIST:
        (void)snprintf(
            out, out_size, "%s",
            game_accessibility_tactical_assist_name(
                access->tactical_assist));
        break;
    case CHUM_SETTING_HOLD_ACTIONS:
        (void)snprintf(
            out, out_size, "%s",
            game_accessibility_hold_mode_name(access->hold_actions));
        break;
    case CHUM_SETTING_REDUCED_MOTION:
        (void)snprintf(out, out_size, "%s", on_off(access->reduced_motion));
        break;
    case CHUM_SETTING_REDUCED_FLASH:
        (void)snprintf(out, out_size, "%s", on_off(access->reduced_flash));
        break;
    case CHUM_SETTING_TRANSPORT:
        (void)snprintf(out, out_size, "%s",
                       transport_name(settings->transport));
        break;
    case CHUM_SETTING_SCALE:
        (void)snprintf(out, out_size, "%s", scale_name(settings->scale));
        break;
    case CHUM_SETTING_MOUSE:
        (void)snprintf(out, out_size, "%s", on_off(settings->mouse));
        break;
    case CHUM_SETTING_ATTRACT:
        (void)snprintf(out, out_size, "%s", on_off(settings->attract));
        break;
    case CHUM_SETTING_MASTER:
    case CHUM_SETTING_MUSIC:
    case CHUM_SETTING_SFX:
    case CHUM_SETTING_UI:
    case CHUM_SETTING_AMBIENCE:
    case CHUM_SETTING_COUNT:
    default:
        break;
    }
    /* Accessibility names are lower-case config words; menus use caps. */
    for (char *cursor = out; *cursor; ++cursor)
        if (*cursor >= 'a' && *cursor <= 'z')
            *cursor = (char)(*cursor - 'a' + 'A');
        else if (*cursor == '-')
            *cursor = ' ';
}

int chum_setting_slider(const chum_settings *settings, chum_setting_id id)
{
    if (!settings || !volume_row(id)) return -1;
    return settings->audio.volumes[SETTING_BUS[id]];
}

static int cycle(int value, int count, int direction)
{
    return ((value + direction) % count + count) % count;
}

bool chum_setting_step(chum_settings *settings, chum_setting_id id,
                       int direction)
{
    game_accessibility_settings *access;
    chum_settings before;
    if (!settings || (direction != -1 && direction != 1)) return false;
    before = *settings;
    access = &settings->accessibility;
    if (volume_row(id)) {
        int *volume = &settings->audio.volumes[SETTING_BUS[id]];
        int next = *volume + direction * CHUM_SETTINGS_VOLUME_STEP;
        /* Snap to the step grid so a hand-edited 65 still reaches 0/100. */
        if (direction > 0)
            next = next / CHUM_SETTINGS_VOLUME_STEP *
                   CHUM_SETTINGS_VOLUME_STEP;
        else if (*volume % CHUM_SETTINGS_VOLUME_STEP != 0)
            next = *volume / CHUM_SETTINGS_VOLUME_STEP *
                   CHUM_SETTINGS_VOLUME_STEP;
        if (next < 0) next = 0;
        if (next > 100) next = 100;
        *volume = next;
    } else {
        switch (id) {
        case CHUM_SETTING_DIFFICULTY: {
            /* Display order runs STORY, STANDARD, HARDBOILED. */
            static const game_difficulty order[GAME_DIFFICULTY_COUNT] = {
                GAME_DIFFICULTY_STORY, GAME_DIFFICULTY_STANDARD,
                GAME_DIFFICULTY_HARDBOILED
            };
            int position = 0;
            int index;
            for (index = 0; index < GAME_DIFFICULTY_COUNT; ++index)
                if (order[index] == settings->difficulty) position = index;
            position += direction;
            if (position < 0) position = 0;
            if (position >= GAME_DIFFICULTY_COUNT)
                position = GAME_DIFFICULTY_COUNT - 1;
            settings->difficulty = order[position];
            break;
        }
        case CHUM_SETTING_MUTE:
            settings->audio.muted = !settings->audio.muted;
            break;
        case CHUM_SETTING_TEXT_SPEED: {
            int next = (int)access->text_speed + direction;
            if (next < (int)GAME_TEXT_SPEED_SLOW)
                next = (int)GAME_TEXT_SPEED_SLOW;
            if (next > (int)GAME_TEXT_SPEED_INSTANT)
                next = (int)GAME_TEXT_SPEED_INSTANT;
            access->text_speed = (game_text_speed)next;
            break;
        }
        case CHUM_SETTING_BATTLE_SPEED: {
            int next = (int)access->battle_speed + direction;
            if (next < (int)GAME_BATTLE_SPEED_DELIBERATE)
                next = (int)GAME_BATTLE_SPEED_DELIBERATE;
            if (next > (int)GAME_BATTLE_SPEED_FAST)
                next = (int)GAME_BATTLE_SPEED_FAST;
            access->battle_speed = (game_battle_speed)next;
            break;
        }
        case CHUM_SETTING_TACTICAL_ASSIST:
            access->tactical_assist =
                access->tactical_assist == GAME_TACTICAL_ASSIST_PREVIEW ?
                GAME_TACTICAL_ASSIST_QUICK : GAME_TACTICAL_ASSIST_PREVIEW;
            break;
        case CHUM_SETTING_HOLD_ACTIONS:
            access->hold_actions =
                access->hold_actions == GAME_HOLD_ACTIONS_HOLD ?
                GAME_HOLD_ACTIONS_TOGGLE : GAME_HOLD_ACTIONS_HOLD;
            break;
        case CHUM_SETTING_REDUCED_MOTION:
            access->reduced_motion = !access->reduced_motion;
            break;
        case CHUM_SETTING_REDUCED_FLASH:
            access->reduced_flash = !access->reduced_flash;
            break;
        case CHUM_SETTING_TRANSPORT:
            settings->transport = (chum_frame_transport)cycle(
                (int)settings->transport, CHUM_FRAME_TRANSPORT_COUNT,
                direction);
            break;
        case CHUM_SETTING_SCALE:
            settings->scale = (chum_frame_scale)cycle(
                (int)settings->scale, CHUM_FRAME_SCALE_COUNT, direction);
            break;
        case CHUM_SETTING_MOUSE:
            settings->mouse = !settings->mouse;
            break;
        case CHUM_SETTING_ATTRACT:
            settings->attract = !settings->attract;
            break;
        case CHUM_SETTING_MASTER:
        case CHUM_SETTING_MUSIC:
        case CHUM_SETTING_SFX:
        case CHUM_SETTING_UI:
        case CHUM_SETTING_AMBIENCE:
        case CHUM_SETTING_COUNT:
        default:
            return false;
        }
    }
    return memcmp(&before, settings, sizeof before) != 0;
}

bool chum_setting_restarts_frame(chum_setting_id id)
{
    return id == CHUM_SETTING_TRANSPORT || id == CHUM_SETTING_SCALE ||
           id == CHUM_SETTING_MOUSE;
}

/* ---- persistence ---------------------------------------------------- */

static const char *const BUS_KEYS[KILIX_GAME_AUDIO_BUS_COUNT] = {
    [KILIX_GAME_AUDIO_BUS_MASTER] = "master-volume",
    [KILIX_GAME_AUDIO_BUS_SFX] = "sfx-volume",
    [KILIX_GAME_AUDIO_BUS_UI] = "ui-volume",
    [KILIX_GAME_AUDIO_BUS_AMBIENCE] = "ambience-volume",
    [KILIX_GAME_AUDIO_BUS_MUSIC] = "music-volume"
};

size_t chum_settings_encode(const chum_settings *settings,
                            char *out, size_t out_size)
{
    const game_accessibility_settings *access;
    size_t used = 0u;
    int bus;
    int written;
    if (!chum_settings_valid(settings) || !out || out_size == 0u)
        return 0u;
    access = &settings->accessibility;
#define EMIT(...)                                                       \
    do {                                                                \
        written = snprintf(out + used, out_size - used, __VA_ARGS__);   \
        if (written < 0 || (size_t)written >= out_size - used)          \
            return 0u;                                                  \
        used += (size_t)written;                                        \
    } while (0)
    EMIT("version=%d\n", CHUM_SETTINGS_VERSION);
    for (bus = 0; bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus)
        EMIT("%s=%d\n", BUS_KEYS[bus], settings->audio.volumes[bus]);
    EMIT("mute=%d\n", settings->audio.muted ? 1 : 0);
    EMIT("difficulty=%d\n", (int)settings->difficulty);
    EMIT("text-speed=%d\n", (int)access->text_speed);
    EMIT("battle-speed=%d\n", (int)access->battle_speed);
    EMIT("tactical-assist=%d\n", (int)access->tactical_assist);
    EMIT("hold-actions=%d\n", (int)access->hold_actions);
    EMIT("reduced-motion=%d\n", access->reduced_motion ? 1 : 0);
    EMIT("reduced-flash=%d\n", access->reduced_flash ? 1 : 0);
    EMIT("transport=%d\n", (int)settings->transport);
    EMIT("scale=%d\n", (int)settings->scale);
    EMIT("mouse=%d\n", settings->mouse ? 1 : 0);
    EMIT("attract=%d\n", settings->attract ? 1 : 0);
#undef EMIT
    return used;
}

static bool parse_int(const char *text, int minimum, int maximum, int *out)
{
    char *end = NULL;
    long value;
    if (!text || !*text) return false;
    value = strtol(text, &end, 10);
    if (!end || *end != '\0' || value < minimum || value > maximum)
        return false;
    *out = (int)value;
    return true;
}

bool chum_settings_decode(chum_settings *settings,
                          const char *text, size_t length)
{
    chum_settings parsed;
    char line[96];
    size_t start = 0u;
    bool versioned = false;
    if (!settings || !text) return false;
    chum_settings_init(&parsed);
    while (start < length) {
        size_t end = start;
        size_t line_length;
        char *equals;
        const char *key;
        const char *value;
        int number;
        int bus;
        bool known = false;
        while (end < length && text[end] != '\n') ++end;
        line_length = end - start;
        if (line_length >= sizeof line) return false;
        (void)memcpy(line, text + start, line_length);
        line[line_length] = '\0';
        start = end + 1u;
        if (line_length == 0u) continue;
        equals = strchr(line, '=');
        if (!equals) return false;
        *equals = '\0';
        key = line;
        value = equals + 1;
        if (strcmp(key, "version") == 0) {
            if (!parse_int(value, CHUM_SETTINGS_VERSION,
                           CHUM_SETTINGS_VERSION, &number))
                return false;
            versioned = true;
            continue;
        }
        for (bus = 0; bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus)
            if (strcmp(key, BUS_KEYS[bus]) == 0) {
                if (!parse_int(value, 0, 100, &number)) return false;
                parsed.audio.volumes[bus] = number;
                known = true;
            }
        if (known) continue;
#define FIELD(name, lo, hi, assign)                                     \
        if (strcmp(key, name) == 0) {                                   \
            if (!parse_int(value, lo, hi, &number)) return false;       \
            assign;                                                     \
            continue;                                                   \
        }
        FIELD("mute", 0, 1, parsed.audio.muted = number != 0)
        FIELD("difficulty", 0, GAME_DIFFICULTY_COUNT - 1,
              parsed.difficulty = (game_difficulty)number)
        FIELD("text-speed", 0, (int)GAME_TEXT_SPEED_INSTANT,
              parsed.accessibility.text_speed = (game_text_speed)number)
        FIELD("battle-speed", 0, (int)GAME_BATTLE_SPEED_FAST,
              parsed.accessibility.battle_speed =
                  (game_battle_speed)number)
        FIELD("tactical-assist", 0, (int)GAME_TACTICAL_ASSIST_QUICK,
              parsed.accessibility.tactical_assist =
                  (game_tactical_assist)number)
        FIELD("hold-actions", 0, (int)GAME_HOLD_ACTIONS_TOGGLE,
              parsed.accessibility.hold_actions =
                  (game_hold_action_mode)number)
        FIELD("reduced-motion", 0, 1,
              parsed.accessibility.reduced_motion = number != 0)
        FIELD("reduced-flash", 0, 1,
              parsed.accessibility.reduced_flash = number != 0)
        FIELD("transport", 0, CHUM_FRAME_TRANSPORT_COUNT - 1,
              parsed.transport = (chum_frame_transport)number)
        FIELD("scale", 0, CHUM_FRAME_SCALE_COUNT - 1,
              parsed.scale = (chum_frame_scale)number)
        FIELD("mouse", 0, 1, parsed.mouse = number != 0)
        FIELD("attract", 0, 1, parsed.attract = number != 0)
#undef FIELD
        /* Unknown keys from a newer build are ignored, not fatal. */
    }
    if (!versioned || !chum_settings_valid(&parsed)) return false;
    *settings = parsed;
    return true;
}

bool chum_settings_store_init(kilixstate_store *store, const char *base)
{
    kilixstate_options options;
    if (!store) return false;
    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "settings.state";
    options.max_payload = CHUM_SETTINGS_BYTES;
    options.base_directory = base;
    return kilixstate_store_init(store, &options) == KILIXSTATE_OK;
}

kilixstate_result chum_settings_load(kilixstate_store *store,
                                     chum_settings *settings)
{
    char payload[CHUM_SETTINGS_BYTES];
    size_t size = 0u;
    kilixstate_result result;
    if (!store || !settings) return KILIXSTATE_INVALID;
    result = kilixstate_load(store, payload, sizeof payload, &size);
    if (result != KILIXSTATE_OK) return result;
    return chum_settings_decode(settings, payload, size) ?
        KILIXSTATE_OK : KILIXSTATE_CORRUPT;
}

kilixstate_result chum_settings_save(kilixstate_store *store,
                                     const chum_settings *settings)
{
    char payload[CHUM_SETTINGS_BYTES];
    size_t size;
    if (!store || !settings) return KILIXSTATE_INVALID;
    size = chum_settings_encode(settings, payload, sizeof payload);
    if (size == 0u) return KILIXSTATE_INVALID;
    return kilixstate_save(store, payload, size);
}

/* ---- difficulty policy ---------------------------------------------- */

int game_difficulty_incoming_damage(const game_state *game, int damage)
{
    if (!game || damage <= 0) return damage;
    switch (game->difficulty) {
    case GAME_DIFFICULTY_STORY:
        damage = damage * 3 / 5;
        return damage < 1 ? 1 : damage;
    case GAME_DIFFICULTY_HARDBOILED:
        return damage + (damage + 2) / 3;
    case GAME_DIFFICULTY_STANDARD:
    case GAME_DIFFICULTY_COUNT:
    default:
        return damage;
    }
}

int game_difficulty_outgoing_damage(const game_state *game, int damage)
{
    if (!game || damage <= 0) return damage;
    if (game->difficulty == GAME_DIFFICULTY_STORY) return damage + 2;
    return damage;
}

int game_difficulty_trace_gain(const game_state *game, int amount)
{
    if (!game || amount <= 0) return amount;
    switch (game->difficulty) {
    case GAME_DIFFICULTY_STORY:
        return (amount + 1) / 2;
    case GAME_DIFFICULTY_HARDBOILED:
        return amount + (amount + 1) / 2;
    case GAME_DIFFICULTY_STANDARD:
    case GAME_DIFFICULTY_COUNT:
    default:
        return amount;
    }
}
