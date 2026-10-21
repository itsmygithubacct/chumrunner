/*
 * Deterministic scripted gameplay capture. A replay script feeds key events
 * through the same input mapper, action handler, fixed update and renderer
 * as an interactive session, and each capture writes a frame plus a manifest
 * line, so gameplay footage can be reproduced from a revision.
 */

#include "main_internal.h"

#include <sys/stat.h>

#define CAPTURE_EVENT_CAPACITY 4096u
#define CAPTURE_FRAME_CAPACITY 4096u
#define CAPTURE_TICK_LIMIT UINT32_C(108000)
#define CAPTURE_LINE_CAPACITY 256u
#define CAPTURE_SCRIPT_CAPACITY 65536u
#define CAPTURE_TOKEN_COUNT 4

typedef struct capture_event {
    uint32_t tick;
    uint32_t key;
    kittykb_action action;
} capture_event;

typedef struct capture_script {
    int width;
    int height;
    uint32_t ticks;
    uint32_t every;
    uint32_t from;
    bool new_game;
    size_t count;
    capture_event events[CAPTURE_EVENT_CAPACITY];
} capture_script;

static const struct {
    const char *name;
    uint32_t key;
} CAPTURE_KEYS[] = {
    {"enter", KITTYKB_KEY_ENTER},
    {"escape", KITTYKB_KEY_ESCAPE},
    {"tab", KITTYKB_KEY_TAB},
    {"up", KITTYKB_KEY_UP},
    {"down", KITTYKB_KEY_DOWN},
    {"left", KITTYKB_KEY_LEFT},
    {"right", KITTYKB_KEY_RIGHT},
    {"space", ' '}
};

static const char *const CAPTURE_MODE_NAMES[] = {
    "world", "encounter", "matrix", "dialogue", "cinematic", "journal",
    "interlude", "new-game", "character", "inventory", "vendor",
    "services", "terminal"
};

static bool capture_key(const char *name, uint32_t *key)
{
    size_t index;
    for (index = 0u;
         index < sizeof CAPTURE_KEYS / sizeof CAPTURE_KEYS[0];
         ++index) {
        if (strcmp(name, CAPTURE_KEYS[index].name) == 0) {
            *key = CAPTURE_KEYS[index].key;
            return true;
        }
    }
    if (name[0] != '\0' && name[1] == '\0' &&
        ((name[0] >= 'a' && name[0] <= 'z') ||
         (name[0] >= '0' && name[0] <= '9'))) {
        *key = (uint32_t)(unsigned char)name[0];
        return true;
    }
    return false;
}

static bool capture_number(const char *text, uint32_t limit,
                           uint32_t *value)
{
    char *end = NULL;
    unsigned long parsed;
    if (!text || text[0] < '0' || text[0] > '9') return false;
    errno = 0;
    parsed = strtoul(text, &end, 10);
    if (errno != 0 || !end || *end != '\0' || parsed > limit) return false;
    *value = (uint32_t)parsed;
    return true;
}

static bool capture_add_event(capture_script *script, uint32_t tick,
                              uint32_t key, kittykb_action action)
{
    if (script->count >= CAPTURE_EVENT_CAPACITY) return false;
    script->events[script->count].tick = tick;
    script->events[script->count].key = key;
    script->events[script->count].action = action;
    script->count++;
    return true;
}

static bool capture_fail(const char *path, unsigned line,
                         const char *reason)
{
    (void)fprintf(stderr, "FAIL capture-replay %s:%u: %s\n",
                  path, line, reason);
    return false;
}

/* The first capture follows update `from`, or update `every` by default. */
static uint32_t capture_first_tick(const capture_script *script)
{
    return script->from != 0u ? script->from : script->every;
}

/*
 * Script lines, '#' starting a comment:
 *   size WIDTH HEIGHT    canvas in pixels (default 960 540)
 *   ticks N              fixed updates to run (required)
 *   every N              capture after every Nth update (required)
 *   from N               first update to capture after (default: every)
 *   start new-game|world new session (default) or the bare world state
 *   TICK press KEY       key down before update TICK
 *   TICK release KEY     key up before update TICK
 *   TICK tap KEY         press and release before update TICK
 * KEY is a lowercase letter, a digit, or enter, escape, tab, space, up,
 * down, left or right. Event ticks never decrease.
 */
static bool load_capture_script(const char *path, capture_script *script,
                                uint32_t *checksum)
{
    static char text[CAPTURE_SCRIPT_CAPACITY + 1u];
    char *line;
    char *line_end;
    unsigned number = 0u;
    uint32_t previous = 0u;
    size_t size;
    FILE *file;

    (void)memset(script, 0, sizeof *script);
    script->width = 960;
    script->height = 540;
    script->new_game = true;
    file = fopen(path, "rb");
    if (!file) return capture_fail(path, 0u, "script cannot be opened");
    size = fread(text, 1u, CAPTURE_SCRIPT_CAPACITY + 1u, file);
    if (ferror(file)) {
        (void)fclose(file);
        return capture_fail(path, 0u, "script cannot be read");
    }
    (void)fclose(file);
    if (size > CAPTURE_SCRIPT_CAPACITY)
        return capture_fail(path, 0u, "script is too large");
    if (memchr(text, '\0', size))
        return capture_fail(path, 0u, "script contains a NUL byte");
    text[size] = '\0';
    *checksum = kilixstate_crc32(text, size);
    for (line = text; *line != '\0'; line = line_end) {
        char *tokens[CAPTURE_TOKEN_COUNT + 1] = {0};
        char *saved = NULL;
        char *cursor;
        int count = 0;
        uint32_t first;
        uint32_t second;
        uint32_t key;

        number++;
        line_end = strchr(line, '\n');
        if (line_end)
            *line_end++ = '\0';
        else
            line_end = line + strlen(line);
        if (strlen(line) >= CAPTURE_LINE_CAPACITY)
            return capture_fail(path, number, "line is too long");
        cursor = strchr(line, '#');
        if (cursor) *cursor = '\0';
        for (cursor = strtok_r(line, " \t\r", &saved);
             cursor && count <= CAPTURE_TOKEN_COUNT;
             cursor = strtok_r(NULL, " \t\r", &saved))
            tokens[count++] = cursor;
        if (count == 0) continue;
        if (count > CAPTURE_TOKEN_COUNT)
            return capture_fail(path, number, "too many fields");
        if (strcmp(tokens[0], "size") == 0 && count == 3 &&
            capture_number(tokens[1], 3840u, &first) &&
            capture_number(tokens[2], 2160u, &second) &&
            first >= 320u && second >= 240u) {
            script->width = (int)first;
            script->height = (int)second;
        } else if (strcmp(tokens[0], "ticks") == 0 && count == 2 &&
                   capture_number(tokens[1], CAPTURE_TICK_LIMIT, &first) &&
                   first > 0u) {
            script->ticks = first;
        } else if (strcmp(tokens[0], "every") == 0 && count == 2 &&
                   capture_number(tokens[1], CAPTURE_TICK_LIMIT, &first) &&
                   first > 0u) {
            script->every = first;
        } else if (strcmp(tokens[0], "from") == 0 && count == 2 &&
                   capture_number(tokens[1], CAPTURE_TICK_LIMIT, &first) &&
                   first > 0u) {
            script->from = first;
        } else if (strcmp(tokens[0], "start") == 0 && count == 2 &&
                   (strcmp(tokens[1], "new-game") == 0 ||
                    strcmp(tokens[1], "world") == 0)) {
            script->new_game = strcmp(tokens[1], "new-game") == 0;
        } else if (count == 3 &&
                   capture_number(tokens[0], CAPTURE_TICK_LIMIT, &first) &&
                   capture_key(tokens[2], &key)) {
            bool added;
            if (first < previous)
                return capture_fail(path, number, "event ticks decrease");
            previous = first;
            if (strcmp(tokens[1], "press") == 0)
                added = capture_add_event(
                    script, first, key, KITTYKB_ACTION_PRESS);
            else if (strcmp(tokens[1], "release") == 0)
                added = capture_add_event(
                    script, first, key, KITTYKB_ACTION_RELEASE);
            else if (strcmp(tokens[1], "tap") == 0)
                added = capture_add_event(
                            script, first, key, KITTYKB_ACTION_PRESS) &&
                        capture_add_event(
                            script, first, key, KITTYKB_ACTION_RELEASE);
            else
                return capture_fail(path, number, "unknown key action");
            if (!added)
                return capture_fail(path, number, "too many events");
        } else {
            return capture_fail(path, number, "unrecognized line");
        }
    }
    if (script->ticks == 0u || script->every == 0u)
        return capture_fail(path, number, "ticks and every are required");
    if (capture_first_tick(script) > script->ticks)
        return capture_fail(path, number,
                            "first capture falls after the last tick");
    if ((script->ticks - capture_first_tick(script)) / script->every >=
        CAPTURE_FRAME_CAPACITY)
        return capture_fail(path, number, "too many captures");
    if (script->count > 0u &&
        script->events[script->count - 1u].tick >= script->ticks)
        return capture_fail(path, number, "event falls after the last tick");
    return true;
}

static void capture_feed(game_input *input, game_state *game,
                         const kittyin_action_event *actions, size_t count)
{
    handle_input_actions(input, actions, count, game, NULL, NULL, false);
}

int capture_replay(const char *script_path, const char *output_dir)
{
    static capture_script script;
    static uint8_t frame_checksums[CAPTURE_FRAME_CAPACITY * 4u];
    ki_td_soft_renderer renderer = {0};
    game_input input = {0};
    game_state game;
    game_accessibility_settings accessibility;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    unsigned mode_frames[sizeof CAPTURE_MODE_NAMES /
                         sizeof CAPTURE_MODE_NAMES[0]] = {0};
    char path[1024];
    FILE *manifest;
    uint32_t script_checksum;
    uint32_t digest;
    uint32_t tick;
    uint32_t frames = 0u;
    size_t next = 0u;
    size_t index;
    int64_t last_ms = 0;
    int written;
    bool ok = true;

    if (!script_path || !output_dir ||
        !load_capture_script(script_path, &script, &script_checksum))
        return EXIT_FAILURE;
    if (mkdir(output_dir, 0700) != 0 && errno != EEXIST) {
        (void)fprintf(stderr, "FAIL capture-replay output %s: %s\n",
                      output_dir, strerror(errno));
        return EXIT_FAILURE;
    }
    written = snprintf(path, sizeof path, "%s/manifest.txt", output_dir);
    if (written < 0 || (size_t)written >= sizeof path) return EXIT_FAILURE;
    if (!game_input_init(&input)) return EXIT_FAILURE;
    if (!ki_td_soft_renderer_init(&renderer, script.width, script.height)) {
        game_input_shutdown(&input);
        return EXIT_FAILURE;
    }
    manifest = fopen(path, "w");
    if (!manifest) {
        ki_td_soft_renderer_destroy(&renderer);
        game_input_shutdown(&input);
        return EXIT_FAILURE;
    }
    game_init(&game);
    if (script.new_game) game_begin_new_game(&game);
    game_accessibility_settings_init(&accessibility);
    game_accessibility_apply(&game, &accessibility);
    (void)fprintf(manifest,
                  "chumrunner capture-replay 1\n"
                  "script %08" PRIx32 "\n"
                  "size %dx%d\n"
                  "ticks %" PRIu32 " every %" PRIu32,
                  script_checksum, script.width, script.height,
                  script.ticks, script.every);
    if (script.from != 0u)
        (void)fprintf(manifest, " from %" PRIu32, script.from);
    (void)fputc('\n', manifest);

    for (tick = 0u; ok && tick < script.ticks && !game.quit; ++tick) {
        int64_t now_ms = (int64_t)tick * INT64_C(1000) /
                         (int64_t)CHUM_FIXED_UPDATE_HZ;
        size_t count;
        for (; next < script.count && script.events[next].tick == tick;
             ++next) {
            kittykb_event key = {0};
            key.key = script.events[next].key;
            key.shifted_key = script.events[next].key;
            key.base_layout_key = script.events[next].key;
            key.action = script.events[next].action;
            count = game_input_key(
                &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
            capture_feed(&input, &game, actions, count);
        }
        count = game_input_poll(
            &input, now_ms, (uint32_t)(now_ms - last_ms),
            actions, GAME_INPUT_EVENT_CAPACITY);
        capture_feed(&input, &game, actions, count);
        game_set_prompt_device(&game, game_input_prompt_device(&input));
        last_ms = now_ms;
        game_update(&game);
        if (tick + 1u >= capture_first_tick(&script) &&
            (tick + 1u - capture_first_tick(&script)) % script.every == 0u) {
            const uint8_t *rgba;
            uint32_t checksum;
            size_t offset = (size_t)frames * 4u;
            const char *mode =
                (size_t)game.mode < sizeof CAPTURE_MODE_NAMES /
                                    sizeof CAPTURE_MODE_NAMES[0] ?
                CAPTURE_MODE_NAMES[game.mode] : "unknown";
            if (!game_render(&renderer, &game)) {
                ok = false;
                break;
            }
            rgba = ki_td_soft_pack_rgba(&renderer);
            checksum = kilixstate_crc32(rgba, renderer.rgba_size);
            frame_checksums[offset] = (uint8_t)(checksum & 0xffu);
            frame_checksums[offset + 1u] = (uint8_t)((checksum >> 8) & 0xffu);
            frame_checksums[offset + 2u] =
                (uint8_t)((checksum >> 16) & 0xffu);
            frame_checksums[offset + 3u] =
                (uint8_t)((checksum >> 24) & 0xffu);
            if ((size_t)game.mode < sizeof mode_frames / sizeof mode_frames[0])
                mode_frames[game.mode]++;
            written = snprintf(path, sizeof path, "%s/capture-%06" PRIu32
                               ".ppm", output_dir, tick + 1u);
            if (written < 0 || (size_t)written >= sizeof path ||
                !sr_write_ppm(ki_td_soft_canvas(&renderer), path)) {
                ok = false;
                break;
            }
            (void)fprintf(manifest,
                          "%06" PRIu32 " %08" PRIx32
                          " capture-%06" PRIu32 ".ppm %s\n",
                          tick + 1u, checksum, tick + 1u, mode);
            frames++;
        }
    }
    digest = kilixstate_crc32(frame_checksums, (size_t)frames * 4u);
    (void)fprintf(manifest, "frames %" PRIu32 " digest %08" PRIx32 "\n",
                  frames, digest);
    if (fclose(manifest) != 0) ok = false;
    ki_td_soft_renderer_destroy(&renderer);
    game_input_shutdown(&input);
    if (!ok || frames == 0u) {
        (void)fprintf(stderr, "FAIL capture-replay %s: no complete capture\n",
                      script_path);
        return EXIT_FAILURE;
    }
    (void)printf("PASS capture-replay script=%08" PRIx32 " ticks=%" PRIu32
                 " frames=%" PRIu32 " digest=%08" PRIx32 " modes=",
                 script_checksum, tick, frames, digest);
    written = 0;
    for (index = 0u; index < sizeof mode_frames / sizeof mode_frames[0];
         ++index) {
        if (mode_frames[index] == 0u) continue;
        (void)printf("%s%s:%u", written ? "," : "",
                     CAPTURE_MODE_NAMES[index], mode_frames[index]);
        written = 1;
    }
    (void)printf("\n");
    return EXIT_SUCCESS;
}
