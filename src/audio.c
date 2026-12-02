#include "audio.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum audio_config_field {
    AUDIO_FIELD_VERSION = 0,
    AUDIO_FIELD_MASTER_VOLUME = 1,
    AUDIO_FIELD_SFX_VOLUME = 2,
    AUDIO_FIELD_UI_VOLUME = 3,
    AUDIO_FIELD_AMBIENCE_VOLUME = 4,
    AUDIO_FIELD_MUSIC_VOLUME = 5,
    AUDIO_FIELD_MUTE = 6,
    AUDIO_FIELD_COUNT = 7
};

static const kilix_game_music_scene_spec AUDIO_SCENES[] = {
    {
        GAME_AUDIO_SCENE_MENU, GAME_AUDIO_MUSIC_THEME,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_WORLD_ACT_ONE, GAME_AUDIO_MUSIC_MISSED_CALL,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_WORLD_ACT_TWO, GAME_AUDIO_MUSIC_LOW_TIDE,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_WORLD_ACT_THREE,
        GAME_AUDIO_MUSIC_BORROWED_NAMES,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_WORLD_ACT_FOUR, GAME_AUDIO_MUSIC_TIDEGLASS,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_COMBAT, GAME_AUDIO_MUSIC_RED_WATER,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_MATRIX, GAME_AUDIO_MUSIC_CHOIR_OF_LOCKS,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_CINEMATIC, GAME_AUDIO_MUSIC_NAMES_IN_GLASS,
        0u, 1.0f, true
    },
    {
        GAME_AUDIO_SCENE_FINALE, GAME_AUDIO_MUSIC_BREAKWATER,
        0u, 1.0f, true
    }
};

static void audio_error(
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

static bool parse_volume(const char *value, int *volume)
{
    char *end = NULL;
    long parsed;

    if (!value || !volume || value[0] == '\0') return false;
    errno = 0;
    parsed = strtol(value, &end, 10);
    if (errno != 0 || !end || end[0] != '\0' ||
        parsed < 0L || parsed > 100L)
        return false;
    *volume = (int)parsed;
    return true;
}

void game_audio_settings_init(game_audio_settings *settings)
{
    if (!settings) return;
    *settings = (game_audio_settings){
        .volumes = {
            [KILIX_GAME_AUDIO_BUS_MASTER] = 100,
            [KILIX_GAME_AUDIO_BUS_SFX] = 90,
            [KILIX_GAME_AUDIO_BUS_UI] = 90,
            [KILIX_GAME_AUDIO_BUS_AMBIENCE] = 65,
            [KILIX_GAME_AUDIO_BUS_MUSIC] = 70
        },
        .muted = false
    };
}

bool game_audio_settings_valid(const game_audio_settings *settings)
{
    int bus;

    if (!settings) return false;
    for (bus = KILIX_GAME_AUDIO_BUS_MASTER;
         bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus)
        if (settings->volumes[bus] < 0 ||
            settings->volumes[bus] > 100)
            return false;
    return true;
}

static int audio_field(const char *key)
{
    static const char *const keys[AUDIO_FIELD_COUNT] = {
        "version",
        "master-volume",
        "sfx-volume",
        "ui-volume",
        "ambience-volume",
        "music-volume",
        "mute"
    };
    int field;

    if (!key) return -1;
    for (field = 0; field < AUDIO_FIELD_COUNT; ++field)
        if (strcmp(key, keys[field]) == 0) return field;
    return -1;
}

static bool apply_config_value(
    game_audio_settings *settings, int field, const char *value)
{
    bool flag;

    if (!settings || !value) return false;
    switch (field) {
    case AUDIO_FIELD_VERSION:
        return strcmp(value, "1") == 0;
    case AUDIO_FIELD_MASTER_VOLUME:
        return parse_volume(
            value,
            &settings->volumes[KILIX_GAME_AUDIO_BUS_MASTER]);
    case AUDIO_FIELD_SFX_VOLUME:
        return parse_volume(
            value, &settings->volumes[KILIX_GAME_AUDIO_BUS_SFX]);
    case AUDIO_FIELD_UI_VOLUME:
        return parse_volume(
            value, &settings->volumes[KILIX_GAME_AUDIO_BUS_UI]);
    case AUDIO_FIELD_AMBIENCE_VOLUME:
        return parse_volume(
            value,
            &settings->volumes[KILIX_GAME_AUDIO_BUS_AMBIENCE]);
    case AUDIO_FIELD_MUSIC_VOLUME:
        return parse_volume(
            value, &settings->volumes[KILIX_GAME_AUDIO_BUS_MUSIC]);
    case AUDIO_FIELD_MUTE:
        if (!parse_bool(value, &flag)) return false;
        settings->muted = flag;
        return true;
    default:
        return false;
    }
}

bool game_audio_load_config(
    game_audio_settings *settings, const char *path,
    bool required, char *error, size_t error_size)
{
    game_audio_settings candidate;
    bool seen[AUDIO_FIELD_COUNT] = {false};
    FILE *stream;
    char buffer[256];
    int line_number = 0;
    bool valid = true;

    if (!settings || !path || path[0] == '\0') {
        audio_error(error, error_size, "config path is required");
        return false;
    }
    stream = fopen(path, "r");
    if (!stream) {
        if (!required && errno == ENOENT) {
            if (error && error_size > 0u) error[0] = '\0';
            return true;
        }
        audio_error(error, error_size, "audio config could not be opened");
        return false;
    }
    game_audio_settings_init(&candidate);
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
            audio_error(
                error, error_size, "audio config line is too long");
            valid = false;
            break;
        }
        line = trim_text(buffer);
        if (line[0] == '\0' || line[0] == '#') continue;
        separator = strchr(line, '=');
        if (!separator || strchr(separator + 1, '=') != NULL) {
            audio_error(
                error, error_size,
                "audio config entries must be key=value");
            valid = false;
            break;
        }
        *separator = '\0';
        key = trim_text(line);
        value = trim_text(separator + 1);
        field = audio_field(key);
        if (field < 0) {
            audio_error(
                error, error_size,
                "audio config contains an unknown key");
            valid = false;
            break;
        }
        if (seen[field]) {
            audio_error(
                error, error_size,
                "audio config contains a duplicate key");
            valid = false;
            break;
        }
        if (!apply_config_value(&candidate, field, value)) {
            char message[128];
            (void)snprintf(
                message, sizeof message,
                "invalid audio value on line %d", line_number);
            audio_error(error, error_size, message);
            valid = false;
            break;
        }
        seen[field] = true;
    }
    if (valid && ferror(stream)) {
        audio_error(error, error_size, "audio config could not be read");
        valid = false;
    }
    if (fclose(stream) != 0 && valid) {
        audio_error(error, error_size, "audio config could not be closed");
        valid = false;
    }
    if (valid) {
        int field;
        for (field = 0; field < AUDIO_FIELD_COUNT; ++field)
            if (!seen[field]) {
                audio_error(
                    error, error_size,
                    "audio config is missing a required key");
                valid = false;
                break;
            }
    }
    if (valid && !game_audio_settings_valid(&candidate)) {
        audio_error(error, error_size, "audio config is inconsistent");
        valid = false;
    }
    if (!valid) return false;
    *settings = candidate;
    if (error && error_size > 0u) error[0] = '\0';
    return true;
}

static kilix_game_audio_bus cue_bus(game_audio_cue cue)
{
    if (cue == GAME_AUDIO_CONFIRM || cue == GAME_AUDIO_DIALOGUE)
        return KILIX_GAME_AUDIO_BUS_UI;
    if (cue == GAME_AUDIO_AMBIENCE_WORLD ||
        (cue >= GAME_AUDIO_AMBIENCE_NULL_MARKET &&
         cue <= GAME_AUDIO_AMBIENCE_GLASSBANK))
        return KILIX_GAME_AUDIO_BUS_AMBIENCE;
    if (cue == GAME_AUDIO_MUSIC_WORLD ||
        cue == GAME_AUDIO_MUSIC_COMBAT ||
        cue == GAME_AUDIO_MUSIC_MATRIX ||
        (cue >= GAME_AUDIO_MUSIC_THEME &&
         cue <= GAME_AUDIO_MUSIC_BREAKWATER))
        return KILIX_GAME_AUDIO_BUS_MUSIC;
    return KILIX_GAME_AUDIO_BUS_SFX;
}

static float configured_gain(
    const game_audio *audio, kilix_game_audio_bus bus)
{
    return audio ?
        (float)audio->settings.volumes[bus] / 100.0f : 0.0f;
}

static void refresh_ambience_gain(game_audio *audio)
{
    float gain;

    if (!audio || audio->ambience_voice <= 0) return;
    gain =
        kilix_game_audio_bus_gain(
            &audio->runtime, KILIX_GAME_AUDIO_BUS_MASTER) *
        kilix_game_audio_bus_gain(
            &audio->runtime, KILIX_GAME_AUDIO_BUS_AMBIENCE) *
        0.72f;
    if (!pcmmix_voice_set(
            &audio->runtime.mixer, audio->ambience_voice, gain, 1.0f))
        audio->ambience_voice = -1;
}

static void apply_settings(game_audio *audio)
{
    int bus;
    bool alarmed;

    if (!audio) return;
    kilix_game_audio_set_bus(
        &audio->runtime, KILIX_GAME_AUDIO_BUS_MASTER,
        audio->settings.muted ? 0.0f :
            configured_gain(audio, KILIX_GAME_AUDIO_BUS_MASTER));
    alarmed = audio->synchronized &&
              audio->last_alert >= CHUM_ALERT_ALARMED;
    for (bus = KILIX_GAME_AUDIO_BUS_SFX;
         bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus) {
        float gain = configured_gain(
            audio, (kilix_game_audio_bus)bus);
        if (alarmed && bus == KILIX_GAME_AUDIO_BUS_AMBIENCE)
            gain *= 0.35f;
        else if (alarmed && bus == KILIX_GAME_AUDIO_BUS_MUSIC)
            gain *= 0.45f;
        kilix_game_audio_set_bus(
            &audio->runtime, (kilix_game_audio_bus)bus, gain);
    }
    refresh_ambience_gain(audio);
}

void game_audio_apply_settings(
    game_audio *audio, const game_audio_settings *settings)
{
    if (!audio || !game_audio_settings_valid(settings)) return;
    audio->settings = *settings;
    if (audio->runtime.ready) apply_settings(audio);
}

bool game_audio_init(
    game_audio *audio, bool live, const game_audio_settings *settings)
{
    kilix_game_audio_cue_spec cues[GAME_AUDIO_CUE_COUNT];
    kilix_game_audio_options options;
    game_audio_settings defaults;
    const game_audio_settings *selected = settings;
    char error[160];
    uint32_t cue;

    if (!audio) return false;
    if (!selected) {
        game_audio_settings_init(&defaults);
        selected = &defaults;
    }
    if (!game_audio_settings_valid(selected)) return false;
    (void)memset(audio, 0, sizeof *audio);
    audio->context = GAME_AUDIO_CONTEXT_NONE;
    audio->scene = GAME_AUDIO_SCENE_NONE;
    audio->ambience_voice = -1;
    audio->ambience_cue = -1;
    audio->district = -1;
    for (cue = 0u; cue < GAME_AUDIO_CUE_COUNT; ++cue) {
        cues[cue] = (kilix_game_audio_cue_spec){
            cue, 0u, GAME_PROFILE.audio_paths[cue], 1.0f, 1.0f,
            cue >= (uint32_t)GAME_AUDIO_ALARM_RAISE
        };
    }
    kilix_game_audio_options_init(&options);
    options.data.environment_variable = "CHUMRUNNER_ASSET_ROOT";
    options.cue_count = GAME_AUDIO_CUE_COUNT;
    options.random_seed = UINT32_C(0xa710);
    options.cues = cues;
    options.cue_spec_count = GAME_AUDIO_CUE_COUNT;
    options.scenes = AUDIO_SCENES;
    options.scene_count = sizeof AUDIO_SCENES / sizeof AUDIO_SCENES[0];
    options.mixer.offline = !live;
    options.require_mixer = !live;
    if (!kilix_game_audio_init(
            &audio->runtime, &options, error, sizeof error))
        return false;
    audio->settings = *selected;
    apply_settings(audio);
    return true;
}

void game_audio_play(game_audio *audio, game_audio_cue cue)
{
    kilix_game_audio_bus bus;

    if (!audio || cue < GAME_AUDIO_CONFIRM ||
        (uint32_t)cue >= GAME_AUDIO_CUE_COUNT)
        return;
    bus = cue_bus(cue);
    audio->trace.bus_events[bus]++;
    (void)kilix_game_audio_play(
        &audio->runtime, (uint32_t)cue, bus, 1.0f, 1.0f);
}

static game_audio_context context_for_game(const game_state *game)
{
    if (game && game->mode == GAME_MODE_ENCOUNTER)
        return GAME_AUDIO_CONTEXT_COMBAT;
    if (game && game->mode == GAME_MODE_MATRIX)
        return GAME_AUDIO_CONTEXT_MATRIX;
    if (game && (game->mode == GAME_MODE_CINEMATIC ||
                 game->mode == GAME_MODE_INTERLUDE))
        return GAME_AUDIO_CONTEXT_CINEMATIC;
    if (game && game->mode == GAME_MODE_NEW_GAME)
        return GAME_AUDIO_CONTEXT_MENU;
    return GAME_AUDIO_CONTEXT_WORLD;
}

static bool finale_for_game(const game_state *game)
{
    return game &&
           (game->mission_stage >= CHUM_MISSION_COUNT - 1 ||
            game->mission_id == CHUM_MISSION_COUNT - 1);
}

static game_audio_scene scene_for_game(
    const game_state *game, game_audio_context context)
{
    int act;

    if (context == GAME_AUDIO_CONTEXT_MENU)
        return GAME_AUDIO_SCENE_MENU;
    if (context == GAME_AUDIO_CONTEXT_WORLD) {
        act = game ? game->mission_stage / 3 : 0;
        if (act < 0) act = 0;
        if (act > 3) act = 3;
        return (game_audio_scene)(
            GAME_AUDIO_SCENE_WORLD_ACT_ONE + act);
    }
    if (finale_for_game(game))
        return GAME_AUDIO_SCENE_FINALE;
    if (context == GAME_AUDIO_CONTEXT_COMBAT)
        return GAME_AUDIO_SCENE_COMBAT;
    if (context == GAME_AUDIO_CONTEXT_MATRIX)
        return GAME_AUDIO_SCENE_MATRIX;
    return GAME_AUDIO_SCENE_CINEMATIC;
}

static int district_for_game(const game_state *game)
{
    const chum_area *area;

    if (!game) return 0;
    area = game_content_area(game->area_id);
    if (!area || area->district_id < 0 ||
        area->district_id >= CHUM_DISTRICT_COUNT)
        return 0;
    return area->district_id;
}

static void stop_ambience(game_audio *audio)
{
    if (!audio || audio->ambience_voice <= 0) return;
    (void)pcmmix_voice_stop(
        &audio->runtime.mixer, audio->ambience_voice);
    audio->ambience_voice = -1;
    audio->trace.ambience_stops++;
}

static void start_ambience(
    game_audio *audio, game_audio_cue cue, int district)
{
    if (!audio || cue < GAME_AUDIO_AMBIENCE_NULL_MARKET ||
        cue > GAME_AUDIO_AMBIENCE_GLASSBANK ||
        district < 0 || district >= CHUM_DISTRICT_COUNT)
        return;
    audio->ambience_voice = kilix_game_audio_loop(
        &audio->runtime, (uint32_t)cue,
        KILIX_GAME_AUDIO_BUS_AMBIENCE, 0.72f, 1.0f);
    if (audio->ambience_voice > 0) {
        audio->ambience_cue = (int)cue;
        audio->district = district;
        audio->trace.ambience_starts++;
        audio->trace.district_transitions++;
        audio->trace.district_visits[district]++;
        refresh_ambience_gain(audio);
    }
}

static void sync_ambience(game_audio *audio, const game_state *game)
{
    int district;
    game_audio_cue cue;

    if (!audio || audio->context != GAME_AUDIO_CONTEXT_WORLD)
        return;
    district = district_for_game(game);
    cue = (game_audio_cue)(
        GAME_AUDIO_AMBIENCE_NULL_MARKET + district);
    if (audio->ambience_voice > 0 &&
        audio->ambience_cue == (int)cue)
        return;
    stop_ambience(audio);
    start_ambience(audio, cue, district);
}

static void set_context(
    game_audio *audio, game_audio_context context)
{
    if (!audio || context < GAME_AUDIO_CONTEXT_WORLD ||
        context >= GAME_AUDIO_CONTEXT_COUNT)
        return;
    if (audio->synchronized) {
        audio->trace.context_exits++;
        if (audio->context == GAME_AUDIO_CONTEXT_WORLD)
            stop_ambience(audio);
    }
    audio->context = context;
    audio->trace.context_entries++;
    audio->synchronized = true;
}

static void set_scene(game_audio *audio, game_audio_scene scene)
{
    if (!audio || scene < GAME_AUDIO_SCENE_MENU ||
        scene >= GAME_AUDIO_SCENE_COUNT ||
        audio->scene == scene)
        return;
    if (!kilix_game_audio_set_scene(
            &audio->runtime, (uint32_t)scene))
        return;
    audio->scene = scene;
    audio->trace.music_transitions++;
    audio->trace.scene_visits[scene]++;
}

static void fade_alarm_buses(game_audio *audio, bool alarmed)
{
    float ambience;
    float music;

    if (!audio) return;
    ambience = configured_gain(
        audio, KILIX_GAME_AUDIO_BUS_AMBIENCE);
    music = configured_gain(audio, KILIX_GAME_AUDIO_BUS_MUSIC);
    if (alarmed) {
        ambience *= 0.35f;
        music *= 0.45f;
        audio->trace.ducks++;
    }
    kilix_game_audio_fade_bus(
        &audio->runtime, KILIX_GAME_AUDIO_BUS_AMBIENCE,
        ambience, 0.5f);
    kilix_game_audio_fade_bus(
        &audio->runtime, KILIX_GAME_AUDIO_BUS_MUSIC,
        music, 0.5f);
    audio->trace.fades += 2;
}

void game_audio_sync(game_audio *audio, const game_state *game)
{
    game_audio_context next_context;
    game_audio_scene next_scene;
    bool was_alarmed;
    bool now_alarmed;
    bool had_state;

    if (!audio || !game || !audio->runtime.ready) return;
    next_context = context_for_game(game);
    had_state = audio->synchronized;
    was_alarmed =
        had_state && audio->last_alert >= CHUM_ALERT_ALARMED;
    if (!had_state || audio->context != next_context)
        set_context(audio, next_context);
    next_scene = scene_for_game(game, next_context);
    set_scene(audio, next_scene);
    sync_ambience(audio, game);
    now_alarmed = game->facility_alert >= CHUM_ALERT_ALARMED;
    if (now_alarmed && !was_alarmed) {
        game_audio_play(audio, GAME_AUDIO_ALARM_RAISE);
        fade_alarm_buses(audio, true);
        audio->trace.alarm_entries++;
    } else if (!now_alarmed && was_alarmed) {
        game_audio_play(audio, GAME_AUDIO_ALARM_CLEAR);
        fade_alarm_buses(audio, false);
        audio->trace.alarm_exits++;
    }
    audio->last_alert = game->facility_alert;
}

void game_audio_update(game_audio *audio, float seconds)
{
    if (!audio) return;
    kilix_game_audio_update(&audio->runtime, seconds);
    refresh_ambience_gain(audio);
}

void game_audio_shutdown(game_audio *audio)
{
    if (!audio) return;
    kilix_game_audio_shutdown(&audio->runtime);
    (void)memset(audio, 0, sizeof *audio);
}

bool game_audio_selftest(void)
{
    static const int16_t impulse[] = {
        12000, 7000, 2000, -3000, -5000, -2500, 0, 0
    };
    const pcmmix_sample sample = {
        impulse, sizeof impulse / sizeof impulse[0]
    };
    kilix_game_audio_options options;
    game_audio audio;
    char error[160];
    int16_t output[64];
    bool nonzero = false;
    size_t index;

    (void)memset(&audio, 0, sizeof audio);
    kilix_game_audio_options_init(&options);
    options.cue_count = GAME_AUDIO_CUE_COUNT;
    options.mixer.offline = true;
    options.require_mixer = true;
    if (!kilix_game_audio_init(
            &audio.runtime, &options, error, sizeof error))
        return false;
    if (!pcmmix_bank_set_borrowed(
            &audio.runtime.bank, GAME_AUDIO_CONFIRM, 0u,
            &sample, 1.0f, 1.0f)) {
        game_audio_shutdown(&audio);
        return false;
    }
    if (kilix_game_audio_play(
            &audio.runtime, GAME_AUDIO_CONFIRM,
            KILIX_GAME_AUDIO_BUS_UI, 1.0f, 1.0f) <= 0) {
        game_audio_shutdown(&audio);
        return false;
    }
    (void)memset(output, 0, sizeof output);
    pcmmix_mix_block(
        &audio.runtime.mixer, output,
        sizeof output / sizeof output[0]);
    for (index = 0u; index < sizeof output / sizeof output[0]; ++index)
        if (output[index] != 0) nonzero = true;
    game_audio_shutdown(&audio);
    return nonzero;
}

bool game_audio_assets_selftest(size_t *loaded_cues)
{
    game_audio_settings settings;
    game_audio audio;
    int16_t output[8192];
    size_t index;
    uint32_t cue;
    bool nonzero = false;

    if (loaded_cues) *loaded_cues = 0u;
    game_audio_settings_init(&settings);
    if (!game_audio_init(&audio, false, &settings)) return false;
    if (audio.runtime.loaded_cues != GAME_AUDIO_CUE_COUNT) {
        game_audio_shutdown(&audio);
        return false;
    }
    for (cue = 0u; cue < GAME_AUDIO_CUE_COUNT; ++cue)
        game_audio_play(&audio, (game_audio_cue)cue);
    (void)memset(output, 0, sizeof output);
    pcmmix_mix_block(
        &audio.runtime.mixer, output,
        sizeof output / sizeof output[0]);
    for (index = 0u; index < sizeof output / sizeof output[0]; ++index)
        if (output[index] != 0) nonzero = true;
    if (loaded_cues) *loaded_cues = audio.runtime.loaded_cues;
    game_audio_shutdown(&audio);
    return nonzero;
}

static bool gain_matches(float left, float right)
{
    return fabsf(left - right) <= 0.0001f;
}

static bool settings_applied(
    const game_audio *audio, const game_audio_settings *settings)
{
    int bus;

    if (!audio || !settings) return false;
    for (bus = KILIX_GAME_AUDIO_BUS_MASTER;
         bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus) {
        float expected =
            (float)settings->volumes[bus] / 100.0f;
        if (bus == KILIX_GAME_AUDIO_BUS_MASTER && settings->muted)
            expected = 0.0f;
        if (!gain_matches(
                kilix_game_audio_bus_gain(
                    &audio->runtime, (kilix_game_audio_bus)bus),
                expected))
            return false;
    }
    return true;
}

bool game_audio_state_selftest(
    const game_audio_settings *settings, game_audio_trace *report)
{
    static const int expected_scene_visits[GAME_AUDIO_SCENE_COUNT] = {
        1, 1, 1, 1, 2, 1, 1, 1, 1
    };
    game_audio first;
    game_audio second;
    game_audio_trace trace;
    game_state game;
    float expected_ambience;
    float expected_music;
    int district;
    int scene;

    if (report) *report = (game_audio_trace){0};
    if (!game_audio_settings_valid(settings) ||
        !game_audio_init(&first, false, settings) ||
        first.runtime.loaded_cues != GAME_AUDIO_CUE_COUNT ||
        !settings_applied(&first, settings))
        return false;

    game_init(&game);
    game.mode = GAME_MODE_NEW_GAME;
    game.facility_alert = CHUM_ALERT_UNAWARE;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_MENU ||
        first.scene != GAME_AUDIO_SCENE_MENU ||
        first.runtime.current_scene !=
            (uint32_t)GAME_AUDIO_SCENE_MENU ||
        first.ambience_voice > 0)
        goto done;
    game_audio_play(&first, GAME_AUDIO_CONFIRM);
    game_audio_play(&first, GAME_AUDIO_ATTACK);

    for (district = 0; district < CHUM_DISTRICT_COUNT; ++district) {
        int area_index;
        const game_audio_scene expected_scene =
            (game_audio_scene)(
                GAME_AUDIO_SCENE_WORLD_ACT_ONE +
                (district < 4 ? district : 3));

        for (area_index = 0; area_index < CHUM_AREA_COUNT; ++area_index) {
            const chum_area *area = game_content_area(area_index);
            if (area && area->district_id == district) break;
        }
        if (area_index >= CHUM_AREA_COUNT) goto done;
        game.mode = GAME_MODE_WORLD;
        game.area_id = area_index;
        game.mission_stage = (district < 4 ? district : 3) * 3;
        game_audio_sync(&first, &game);
        if (first.context != GAME_AUDIO_CONTEXT_WORLD ||
            first.scene != expected_scene ||
            first.runtime.current_scene != (uint32_t)expected_scene ||
            first.district != district ||
            first.ambience_cue !=
                GAME_AUDIO_AMBIENCE_NULL_MARKET + district ||
            first.ambience_voice <= 0 ||
            !pcmmix_voice_active(
                &first.runtime.mixer, first.ambience_voice))
            goto done;
    }

    game.mission_stage = 0;
    game.mission_id = 0;
    game.mode = GAME_MODE_ENCOUNTER;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_COMBAT ||
        first.scene != GAME_AUDIO_SCENE_COMBAT ||
        first.runtime.current_scene !=
            (uint32_t)GAME_AUDIO_SCENE_COMBAT ||
        first.ambience_voice > 0)
        goto done;

    game.facility_alert = CHUM_ALERT_ALARMED;
    game_audio_sync(&first, &game);
    game_audio_update(&first, 0.5f);
    expected_ambience =
        (float)settings->volumes[KILIX_GAME_AUDIO_BUS_AMBIENCE] /
        100.0f * 0.35f;
    expected_music =
        (float)settings->volumes[KILIX_GAME_AUDIO_BUS_MUSIC] /
        100.0f * 0.45f;
    if (!gain_matches(
            kilix_game_audio_bus_gain(
                &first.runtime, KILIX_GAME_AUDIO_BUS_AMBIENCE),
            expected_ambience) ||
        !gain_matches(
            kilix_game_audio_bus_gain(
                &first.runtime, KILIX_GAME_AUDIO_BUS_MUSIC),
            expected_music))
        goto done;

    game.mode = GAME_MODE_MATRIX;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_MATRIX ||
        first.scene != GAME_AUDIO_SCENE_MATRIX ||
        first.runtime.current_scene !=
            (uint32_t)GAME_AUDIO_SCENE_MATRIX)
        goto done;

    game.facility_alert = CHUM_ALERT_UNAWARE;
    game_audio_sync(&first, &game);
    game_audio_update(&first, 0.5f);
    if (!gain_matches(
            kilix_game_audio_bus_gain(
                &first.runtime, KILIX_GAME_AUDIO_BUS_AMBIENCE),
            (float)settings->volumes[
                KILIX_GAME_AUDIO_BUS_AMBIENCE] / 100.0f) ||
        !gain_matches(
            kilix_game_audio_bus_gain(
                &first.runtime, KILIX_GAME_AUDIO_BUS_MUSIC),
            (float)settings->volumes[
                KILIX_GAME_AUDIO_BUS_MUSIC] / 100.0f))
        goto done;

    game.mode = GAME_MODE_CINEMATIC;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_CINEMATIC ||
        first.scene != GAME_AUDIO_SCENE_CINEMATIC ||
        first.runtime.current_scene !=
            (uint32_t)GAME_AUDIO_SCENE_CINEMATIC ||
        first.ambience_voice > 0)
        goto done;

    game.mission_stage = CHUM_MISSION_COUNT - 1;
    game.mission_id = CHUM_MISSION_COUNT - 1;
    game.mode = GAME_MODE_ENCOUNTER;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_COMBAT ||
        first.scene != GAME_AUDIO_SCENE_FINALE ||
        first.runtime.current_scene !=
            (uint32_t)GAME_AUDIO_SCENE_FINALE)
        goto done;
    game.mode = GAME_MODE_MATRIX;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_MATRIX ||
        first.scene != GAME_AUDIO_SCENE_FINALE)
        goto done;
    game.mode = GAME_MODE_INTERLUDE;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_CINEMATIC ||
        first.scene != GAME_AUDIO_SCENE_FINALE)
        goto done;

    game.mode = GAME_MODE_WORLD;
    game.area_id = 0;
    game_audio_sync(&first, &game);
    if (first.context != GAME_AUDIO_CONTEXT_WORLD ||
        first.scene != GAME_AUDIO_SCENE_WORLD_ACT_FOUR ||
        first.runtime.current_scene !=
            (uint32_t)GAME_AUDIO_SCENE_WORLD_ACT_FOUR ||
        first.district != 0 ||
        first.ambience_voice <= 0 ||
        first.trace.context_entries != 9 ||
        first.trace.context_exits != 8 ||
        first.trace.music_transitions != 10 ||
        first.trace.ambience_starts != 9 ||
        first.trace.ambience_stops != 8 ||
        first.trace.district_transitions != 9 ||
        first.trace.alarm_entries != 1 ||
        first.trace.alarm_exits != 1 ||
        first.trace.ducks != 1 ||
        first.trace.fades != 4 ||
        first.trace.bus_events[KILIX_GAME_AUDIO_BUS_UI] != 1 ||
        first.trace.bus_events[KILIX_GAME_AUDIO_BUS_SFX] < 3)
        goto done;
    for (district = 0; district < CHUM_DISTRICT_COUNT; ++district)
        if (first.trace.district_visits[district] !=
            (district == 0 ? 2 : 1))
            goto done;
    for (scene = 0; scene < GAME_AUDIO_SCENE_COUNT; ++scene)
        if (first.trace.scene_visits[scene] !=
            expected_scene_visits[scene])
            goto done;

    trace = first.trace;
    game_audio_shutdown(&first);
    if (!game_audio_init(&second, false, settings) ||
        !settings_applied(&second, settings)) {
        game_audio_shutdown(&second);
        return false;
    }
    trace.persistence_roundtrips = 1;
    if (report) *report = trace;
    game_audio_shutdown(&second);
    return true;

done:
    game_audio_shutdown(&first);
    return false;
}
