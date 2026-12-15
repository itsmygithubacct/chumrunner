/*
 * Input routing, feedback latency, world scroll, inventory verb, loadout,
 * and controller commands.
 */

#include "main_internal.h"

bool physical_movement_input_selftest(
    int *keyboard_routes, int *controller_routes)
{
    game_input input = {0};
    game_state game;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    kittyin_gamepad_event gamepad = {0};
    size_t count;
    int start_x;
    int stopped_x;
    int keyboard = 0;
    int controller = 0;

    if (!game_input_init(&input)) return false;
    game_init(&game);
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    start_x = game_player_world_position_x(&game);
    key.key = 'd';
    key.shifted_key = 'd';
    key.base_layout_key = 'd';
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u ||
        game.player_facing != GAME_PLAYER_RIGHT ||
        game.movement_held == 0)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    key.action = KITTYKB_ACTION_RELEASE;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_player_world_position_x(&game);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_player_world_position_x(&game) != stopped_x ||
        game.movement_held != 0 ||
        game.input_prompt_device != GAME_PROMPT_KEYBOARD)
        goto failure;
    keyboard++;

    game_init(&game);
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    start_x = game_player_world_position_x(&game);
    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_AXIS;
    gamepad.control = 0u;
    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u || game.movement_held == 0 ||
        game.input_prompt_device != GAME_PROMPT_CONTROLLER)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    gamepad.value = 0;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_player_world_position_x(&game);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_player_world_position_x(&game) != stopped_x ||
        game.movement_held != 0)
        goto failure;
    controller++;

    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    count = game_input_release_all(
        &input, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (game.movement_held != 0) goto failure;
    controller++;

    game_input_shutdown(&input);
    if (keyboard_routes) *keyboard_routes = keyboard;
    if (controller_routes) *controller_routes = controller;
    return keyboard == 1 && controller == 2;

failure:
    game_input_shutdown(&input);
    return false;
}

static bool setup_input_encounter(game_state *game)
{
    if (!game) return false;
    game_init(game);
    game->area_id = 0;
    game->player_x = 10;
    game->player_y = 5;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    game->player_facing = GAME_PLAYER_RIGHT;
    return game_begin_encounter(game) == GAME_EVENT_ENCOUNTER;
}

bool same_world_encounter_input_selftest(
    int *keyboard_routes, int *controller_routes)
{
    game_input input;
    game_state game;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    kittyin_gamepad_event gamepad = {0};
    size_t count;
    int active;
    int start_x;
    int stopped_x;
    int keyboard = 0;
    int controller = 0;

    if (!game_input_init(&input)) return false;
    if (!setup_input_encounter(&game)) goto failure;
    active = game.active_crew;
    start_x = game_crew_encounter_position_x(&game, active);
    key.key = 'd';
    key.shifted_key = 'd';
    key.base_layout_key = 'd';
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u || game.movement_held == 0 ||
        game.input_prompt_device != GAME_PROMPT_KEYBOARD)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    key.action = KITTYKB_ACTION_RELEASE;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_crew_encounter_position_x(&game, active);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_crew_encounter_position_x(&game, active) != stopped_x ||
        game.movement_held != 0 ||
        game.mode != GAME_MODE_ENCOUNTER)
        goto failure;
    keyboard++;

    if (!setup_input_encounter(&game)) goto failure;
    active = game.active_crew;
    start_x = game_crew_encounter_position_x(&game, active);
    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_AXIS;
    gamepad.control = 0u;
    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u || game.movement_held == 0 ||
        game.input_prompt_device != GAME_PROMPT_CONTROLLER)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    gamepad.value = 0;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_crew_encounter_position_x(&game, active);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_crew_encounter_position_x(&game, active) != stopped_x ||
        game.movement_held != 0 ||
        game.mode != GAME_MODE_ENCOUNTER)
        goto failure;
    controller++;

    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    count = game_input_release_all(
        &input, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (game.movement_held != 0) goto failure;
    controller++;

    game_input_shutdown(&input);
    if (keyboard_routes) *keyboard_routes = keyboard;
    if (controller_routes) *controller_routes = controller;
    return keyboard == 1 && controller == 2;

failure:
    game_input_shutdown(&input);
    return false;
}

typedef struct feedback_latency_report {
    int cases;
    int devices;
    int battle_speeds;
    int visible_worst;
    int audible_worst;
    int budget;
    int controls;
} feedback_latency_report;

static bool feedback_latency_visible(const game_state *game)
{
    return game->standard_attack_ticks > 0 || game->flash_ticks > 0 ||
           game->special_feedback.ticks > 0;
}

/*
 * Encounter entry arms its own presentation state. Every measurement must
 * start from a quiet frame, otherwise a zero-tick reading would prove
 * nothing about the action under test. The drain stays inside the first
 * 24-update hostile window so no hostile phase can re-arm feedback.
 */
static bool feedback_latency_drain(game_state *game)
{
    int tick;

    for (tick = 0; tick < 23; ++tick) {
        if (!feedback_latency_visible(game)) return true;
        game_update(game);
    }
    return !feedback_latency_visible(game);
}

static int feedback_latency_audio_events(const game_audio *audio)
{
    int total = 0;
    int bus;

    for (bus = 0; bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus)
        total += audio->trace.bus_events[bus];
    return total;
}

/*
 * CR-FEEL-004 instrument. Drives one committed attack through the real
 * semantic input boundary and measures how many fixed 30 Hz updates pass
 * before the renderer-visible state and the audio bus both carry the
 * response. The audio runtime is intentionally left zero-initialised so
 * the enqueue path is observed without a WAV bank; game_audio_play still
 * records the bus event before the mixer call.
 */
static bool feedback_latency_case(
    bool controller, game_battle_speed speed,
    int *visible_ticks, int *audible_ticks)
{
    game_input input;
    game_state game;
    game_audio audio;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    kittyin_gamepad_event gamepad = {0};
    size_t count;
    int baseline;
    int tick;
    int visible = -1;
    int audible = -1;

    memset(&audio, 0, sizeof audio);
    if (!game_input_init(&input)) return false;
    if (!setup_input_encounter(&game)) goto failure;
    game.accessibility_tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
    game.accessibility_battle_speed = speed;
    /* game_begin_encounter restores the full AP budget, so the measured
       action is never confounded by an AP-exhaustion hostile phase. */
    if (!feedback_latency_drain(&game)) goto failure;
    baseline = feedback_latency_audio_events(&audio);
    game.input_prompt_device =
        controller ? GAME_PROMPT_KEYBOARD : GAME_PROMPT_CONTROLLER;
    if (controller) {
        gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
        gamepad.gamepad = 0u;
        (void)kittyin_action_map_gamepad(
            &input.actions, &gamepad,
            actions, GAME_INPUT_EVENT_CAPACITY);
        gamepad.kind = KITTYIN_GAMEPAD_BUTTON;
        gamepad.control = 0u;
        gamepad.value = 1;
        count = kittyin_action_map_gamepad(
            &input.actions, &gamepad,
            actions, GAME_INPUT_EVENT_CAPACITY);
    } else {
        key.key = KITTYKB_KEY_ENTER;
        key.shifted_key = KITTYKB_KEY_ENTER;
        key.base_layout_key = KITTYKB_KEY_ENTER;
        key.action = KITTYKB_ACTION_PRESS;
        count = game_input_key(
            &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    }
    if (count != 1u) goto failure;
    handle_input_actions(
        &input, actions, count, &game, &audio, NULL, false);
    if (game.input_prompt_device !=
        (controller ? GAME_PROMPT_CONTROLLER : GAME_PROMPT_KEYBOARD))
        goto failure;
    for (tick = 0;
         tick <= CHUM_FEEDBACK_LATENCY_TICKS + 4; ++tick) {
        if (visible < 0 && feedback_latency_visible(&game))
            visible = tick;
        if (audible < 0 &&
            feedback_latency_audio_events(&audio) > baseline)
            audible = tick;
        if (visible >= 0 && audible >= 0) break;
        game_update(&game);
    }
    game_input_shutdown(&input);
    if (visible < 0 || audible < 0) return false;
    if (visible_ticks) *visible_ticks = visible;
    if (audible_ticks) *audible_ticks = audible;
    return true;

failure:
    game_input_shutdown(&input);
    return false;
}

/*
 * Negative control. Without the quick tactical assist an unaimed confirm
 * is rejected by game_tactical_action, so neither the renderer-visible
 * state nor the audio bus may move. This proves the instrument above can
 * observe the absence of feedback and is not vacuously passing.
 */
static bool feedback_latency_absent_case(void)
{
    game_input input;
    game_state game;
    game_audio audio;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    size_t count;
    int tick;
    bool quiet = true;

    memset(&audio, 0, sizeof audio);
    if (!game_input_init(&input)) return false;
    if (!setup_input_encounter(&game)) {
        game_input_shutdown(&input);
        return false;
    }
    game.accessibility_tactical_assist = GAME_TACTICAL_ASSIST_PREVIEW;
    if (!feedback_latency_drain(&game)) {
        game_input_shutdown(&input);
        return false;
    }
    key.key = KITTYKB_KEY_ENTER;
    key.shifted_key = KITTYKB_KEY_ENTER;
    key.base_layout_key = KITTYKB_KEY_ENTER;
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    if (count != 1u) {
        game_input_shutdown(&input);
        return false;
    }
    handle_input_actions(
        &input, actions, count, &game, &audio, NULL, false);
    for (tick = 0; tick <= CHUM_FEEDBACK_LATENCY_TICKS; ++tick) {
        if (feedback_latency_visible(&game) ||
            feedback_latency_audio_events(&audio) != 0)
            quiet = false;
        game_update(&game);
    }
    game_input_shutdown(&input);
    return quiet;
}

static bool feedback_latency_selftest(
    char *error, size_t error_size, feedback_latency_report *report)
{
    static const game_battle_speed speeds[3] = {
        GAME_BATTLE_SPEED_DELIBERATE,
        GAME_BATTLE_SPEED_NORMAL,
        GAME_BATTLE_SPEED_FAST
    };
    int device;
    int speed;

    if (!report) return false;
    memset(report, 0, sizeof *report);
    report->budget = CHUM_FEEDBACK_LATENCY_TICKS;
    report->devices = 2;
    report->battle_speeds = 3;
    for (device = 0; device < 2; ++device)
        for (speed = 0; speed < 3; ++speed) {
            int visible = 0;
            int audible = 0;
            if (!feedback_latency_case(
                    device == 1, speeds[speed], &visible, &audible)) {
                if (error && error_size)
                    (void)snprintf(
                        error, error_size,
                        "%s device at battle speed %d produced no "
                        "committed feedback within %d ticks",
                        device == 1 ? "controller" : "keyboard",
                        speed, CHUM_FEEDBACK_LATENCY_TICKS);
                return false;
            }
            if (visible > CHUM_FEEDBACK_LATENCY_TICKS ||
                audible > CHUM_FEEDBACK_LATENCY_TICKS) {
                if (error && error_size)
                    (void)snprintf(
                        error, error_size,
                        "feedback exceeded the %d tick budget: "
                        "visible=%d audible=%d",
                        CHUM_FEEDBACK_LATENCY_TICKS, visible, audible);
                return false;
            }
            if (visible > report->visible_worst)
                report->visible_worst = visible;
            if (audible > report->audible_worst)
                report->audible_worst = audible;
            report->cases++;
        }
    if (report->cases != 6) {
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "expected 6 measured cases, observed %d",
                report->cases);
        return false;
    }
    if (!feedback_latency_absent_case()) {
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "negative control observed feedback for a rejected "
                "action");
        return false;
    }
    report->controls = 1;
    return true;
}

int feedback_latency_test(void)
{
    char error[160];
    feedback_latency_report report = {0};

    if (!feedback_latency_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL feedback-latency: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS feedback-latency budget=%d cases=%d devices=%d "
        "speeds=%d visible-worst=%d audible-worst=%d controls=%d\n",
        report.budget, report.cases, report.devices,
        report.battle_speeds, report.visible_worst,
        report.audible_worst, report.controls);
    return EXIT_SUCCESS;
}

#define WORLD_SCROLL_STOPS 5
#define WORLD_SCROLL_WALK_UPDATES 512
#define WORLD_SCROLL_CENTRE_ROW 5
#define WORLD_SCROLL_CENTRE_COLUMN 10
#define WORLD_SCROLL_DIAGONAL_UPDATES 3

typedef struct world_scroll_stop {
    const char *name;
    game_world_camera camera;
} world_scroll_stop;

typedef struct world_scroll_report {
    int world_width;
    int world_height;
    int view_width;
    int view_height;
    int extent_x_centi;
    int extent_y_centi;
    int clamp_x;
    int clamp_y;
    int stops;
    int camera_min_x;
    int camera_max_x;
    int camera_min_y;
    int camera_max_y;
    int travel_x;
    int travel_y;
    int travel_x_centi;
    int travel_y_centi;
    int integer_samples;
    int clamped_samples;
    int subcell_samples;
} world_scroll_report;

static bool world_scroll_fail(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

/*
 * CR-PRESENT-002 route primitive. Walks with the real held-movement
 * pipeline, so every sampled camera origin belongs to a position the
 * authored collision data actually allows. A negative target cell means
 * "hold until authored collision stops the walker"; otherwise the hold
 * releases once the player's cell on the moving axis reaches the target.
 */
static bool world_scroll_walk(
    game_state *game, int dx, int dy, int target_cell)
{
    int update;

    if (!game_set_movement_input(game, dx, dy, true)) return false;
    for (update = 0; update < WORLD_SCROLL_WALK_UPDATES; ++update) {
        int before_x = game_player_world_position_x(game);
        int before_y = game_player_world_position_y(game);
        int cell = dx != 0 ? game->player_x : game->player_y;
        if (target_cell >= 0 &&
            (dx + dy > 0 ? cell >= target_cell : cell <= target_cell))
            break;
        game_update(game);
        if (game->mode != GAME_MODE_WORLD) break;
        if (game_player_world_position_x(game) == before_x &&
            game_player_world_position_y(game) == before_y)
            break;
    }
    (void)game_set_movement_input(game, dx, dy, false);
    /* A collision is a valid end for an open walk. A targeted walk
       must actually reach its cell before the next leg starts. */
    if (target_cell >= 0 &&
        (dx != 0 ? game->player_x : game->player_y) != target_cell)
        return false;
    return game->mode == GAME_MODE_WORLD && game->area_id == 0;
}

/*
 * Diagonal traversal advances CHUM_WORLD_DIAGONAL_SPEED units per axis
 * per update, and that stride does not divide a logical pixel. Holding
 * both axes therefore parks the walker on a subcell position whose raw
 * camera is fractional, which is the only way the whole-pixel floor can
 * be observed doing work rather than assumed.
 */
static bool world_scroll_walk_diagonal(
    game_state *game, int dx, int dy, int updates)
{
    int update;

    if (!game_set_movement_input(game, dx, 0, true) ||
        !game_set_movement_input(game, 0, dy, true))
        return false;
    for (update = 0; update < updates; ++update) {
        game_update(game);
        if (game->mode != GAME_MODE_WORLD) break;
    }
    (void)game_set_movement_input(game, dx, 0, false);
    (void)game_set_movement_input(game, 0, dy, false);
    return game->mode == GAME_MODE_WORLD && game->area_id == 0;
}

static bool world_scroll_stop_valid(
    const world_scroll_stop *stop, const game_world_camera *metrics)
{
    const game_world_camera *camera = &stop->camera;

    return camera->world_width == metrics->world_width &&
           camera->world_height == metrics->world_height &&
           camera->view_width == metrics->view_width &&
           camera->view_height == metrics->view_height &&
           camera->max_x == metrics->max_x &&
           camera->max_y == metrics->max_y;
}

static bool world_scroll_record(
    const game_state *game, world_scroll_stop *stop, const char *name)
{
    stop->name = name;
    return game_world_camera_sample(game, &stop->camera);
}

/*
 * CR-PRESENT-002 instrument. Measures the authored scroll extent against
 * the renderer's own viewport, then walks a fixed five-stop route to the
 * four world extremes and the centre, sampling the camera the renderer
 * configures at every stop. The route proves the declared extent is
 * camera-reachable rather than merely declared, and every sample must be
 * clamped inside the world and land on a whole logical pixel.
 */
static bool world_scroll_selftest(
    char *error, size_t error_size, world_scroll_report *report)
{
    world_scroll_stop stops[WORLD_SCROLL_STOPS];
    game_world_camera metrics;
    game_state game;
    int index;

    if (!report) return false;
    memset(report, 0, sizeof *report);
    memset(stops, 0, sizeof stops);
    memset(&metrics, 0, sizeof metrics);
    game_init(&game);
    if (game.mode != GAME_MODE_WORLD)
        return world_scroll_fail(
            error, error_size, "route did not start in the world");
    if (!game_world_camera_sample(&game, &metrics))
        return world_scroll_fail(
            error, error_size, "renderer camera sample is unavailable");
    if (metrics.view_width <= 0 || metrics.view_height <= 0)
        return world_scroll_fail(
            error, error_size, "renderer viewport is degenerate");
    report->world_width = metrics.world_width;
    report->world_height = metrics.world_height;
    report->view_width = metrics.view_width;
    report->view_height = metrics.view_height;
    report->clamp_x = metrics.max_x;
    report->clamp_y = metrics.max_y;
    /* The threshold is strict on both axes: a world exactly two
       viewports wide or tall does not satisfy CR-PRESENT-002. */
    if (metrics.world_width <= 2 * metrics.view_width ||
        metrics.world_height <= 2 * metrics.view_height)
        return world_scroll_fail(
            error, error_size,
            "world does not exceed two viewports on both axes");
    if (metrics.max_x != metrics.world_width - metrics.view_width ||
        metrics.max_y != metrics.world_height - metrics.view_height)
        return world_scroll_fail(
            error, error_size, "camera clamp is not the world bound");
    report->extent_x_centi =
        metrics.world_width * 100 / metrics.view_width;
    report->extent_y_centi =
        metrics.world_height * 100 / metrics.view_height;

    if (!world_scroll_walk(&game, -1, 0, -1) ||
        !world_scroll_record(&game, &stops[0], "west"))
        return world_scroll_fail(
            error, error_size, "west leg left the authored world");
    if (!world_scroll_walk(&game, 0, -1, -1) ||
        !world_scroll_record(&game, &stops[1], "north"))
        return world_scroll_fail(
            error, error_size, "north leg left the authored world");
    if (!world_scroll_walk(&game, 1, 0, -1) ||
        !world_scroll_record(&game, &stops[2], "east"))
        return world_scroll_fail(
            error, error_size, "east leg left the authored world");
    if (!world_scroll_walk(&game, -1, 0, -1) ||
        !world_scroll_walk(&game, 0, 1, -1) ||
        !world_scroll_record(&game, &stops[3], "south"))
        return world_scroll_fail(
            error, error_size, "south leg left the authored world");
    /* Approach along the north lane. Walking east from the west
       wall on row five can stop at column two, outside the centre. */
    if (!world_scroll_walk(&game, 0, -1, -1) ||
        !world_scroll_walk(
            &game, 1, 0, WORLD_SCROLL_CENTRE_COLUMN) ||
        !world_scroll_walk(
            &game, 0, 1, WORLD_SCROLL_CENTRE_ROW) ||
        !world_scroll_walk_diagonal(
            &game, 1, 1, WORLD_SCROLL_DIAGONAL_UPDATES) ||
        game.player_x != WORLD_SCROLL_CENTRE_COLUMN ||
        game.player_y != WORLD_SCROLL_CENTRE_ROW ||
        !world_scroll_record(&game, &stops[4], "centre"))
        return world_scroll_fail(
            error, error_size, "centre leg did not reach its target cell");

    for (index = 0; index < WORLD_SCROLL_STOPS; ++index) {
        const game_world_camera *camera = &stops[index].camera;
        int origin_x;
        int origin_y;
        if (!stops[index].name ||
            !world_scroll_stop_valid(&stops[index], &metrics))
            return world_scroll_fail(
                error, error_size, "camera metrics drifted mid-route");
        /* Clamped: never negative, never past world minus viewport. */
        if (camera->origin_x < 0.0f || camera->origin_y < 0.0f ||
            camera->origin_x > (float)camera->max_x ||
            camera->origin_y > (float)camera->max_y) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "camera escaped the clamp at the %s stop",
                    stops[index].name);
            return false;
        }
        if (camera->clamped_x < 0.0f || camera->clamped_y < 0.0f ||
            camera->clamped_x > (float)camera->max_x ||
            camera->clamped_y > (float)camera->max_y) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "camera clamp ran after the floor at the %s stop",
                    stops[index].name);
            return false;
        }
        report->clamped_samples++;
        /* Integer: the published origin is a whole pixel and is exactly
           the floor of the clamped camera, so a camera that stopped
           flooring cannot report an already-integral value. */
        if (camera->origin_x != floorf(camera->origin_x) ||
            camera->origin_y != floorf(camera->origin_y) ||
            camera->origin_x != floorf(camera->clamped_x) ||
            camera->origin_y != floorf(camera->clamped_y)) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "camera origin is not a whole pixel at the %s stop",
                    stops[index].name);
            return false;
        }
        report->integer_samples++;
        /* Subcell evidence: at least one stop must sit on a fractional
           raw camera, otherwise the whole-pixel proof above is vacuous. */
        if (camera->clamped_x != camera->origin_x ||
            camera->clamped_y != camera->origin_y)
            report->subcell_samples++;
        origin_x = (int)camera->origin_x;
        origin_y = (int)camera->origin_y;
        if (report->stops == 0) {
            report->camera_min_x = origin_x;
            report->camera_max_x = origin_x;
            report->camera_min_y = origin_y;
            report->camera_max_y = origin_y;
        } else {
            if (origin_x < report->camera_min_x)
                report->camera_min_x = origin_x;
            if (origin_x > report->camera_max_x)
                report->camera_max_x = origin_x;
            if (origin_y < report->camera_min_y)
                report->camera_min_y = origin_y;
            if (origin_y > report->camera_max_y)
                report->camera_max_y = origin_y;
        }
        report->stops++;
    }
    if (report->stops != WORLD_SCROLL_STOPS)
        return world_scroll_fail(
            error, error_size, "route did not record every stop");
    report->travel_x = report->camera_max_x - report->camera_min_x;
    report->travel_y = report->camera_max_y - report->camera_min_y;
    report->travel_x_centi =
        report->travel_x * 100 / metrics.view_width;
    report->travel_y_centi =
        report->travel_y * 100 / metrics.view_height;
    /* Reachability: the camera itself must cross more than one whole
       viewport on each axis, otherwise the extent would be declared by
       the map data and never observed by the camera. */
    if (report->travel_x <= metrics.view_width ||
        report->travel_y <= metrics.view_height)
        return world_scroll_fail(
            error, error_size,
            "camera travel did not exceed one viewport on both axes");
    if (report->camera_min_x != 0 || report->camera_min_y != 0)
        return world_scroll_fail(
            error, error_size,
            "camera never reached the north-west clamp");
    if (report->camera_max_x != metrics.max_x)
        return world_scroll_fail(
            error, error_size, "camera never reached the east clamp");
    if (report->subcell_samples < 1)
        return world_scroll_fail(
            error, error_size,
            "route never sampled a subcell camera position");
    return true;
}

int world_scroll_test(void)
{
    char error[160];
    world_scroll_report report = {0};

    if (!world_scroll_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL world-scroll: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS world-scroll world=%dx%d view=%dx%d "
        "extent=%d.%02dx%d.%02d "
        "clamp=%dx%d stops=%d camera-x=%d..%d camera-y=%d..%d "
        "travel=%dx%d views=%d.%02dx%d.%02d integer=%d clamped=%d "
        "subcell=%d\n",
        report.world_width, report.world_height,
        report.view_width, report.view_height,
        report.extent_x_centi / 100, report.extent_x_centi % 100,
        report.extent_y_centi / 100, report.extent_y_centi % 100,
        report.clamp_x, report.clamp_y, report.stops,
        report.camera_min_x, report.camera_max_x,
        report.camera_min_y, report.camera_max_y,
        report.travel_x, report.travel_y,
        report.travel_x_centi / 100, report.travel_x_centi % 100,
        report.travel_y_centi / 100, report.travel_y_centi % 100,
        report.integer_samples, report.clamped_samples,
        report.subcell_samples);
    return EXIT_SUCCESS;
}

typedef struct inventory_verbs_report {
    int verbs;
    int invalid_cases;
    int protected_rejections;
    int controller_events;
} inventory_verbs_report;

static bool inventory_verbs_fail(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

static void controller_press(
    game_state *game, uint32_t key, int *event_count)
{
    kittykb_event event = {0};
    event.key = key;
    event.shifted_key = key;
    event.base_layout_key = key;
    event.action = KITTYKB_ACTION_PRESS;
    handle_key(&event, game, NULL, NULL, false);
    if (event_count) (*event_count)++;
}

typedef struct runner_loadout_controller_report {
    int quick_actions;
    int ownership_rejections;
    int controller_events;
} runner_loadout_controller_report;

static bool runner_loadout_controller_selftest(
    char *error, size_t error_size,
    runner_loadout_controller_report *report)
{
    runner_loadout_controller_report result = {0};
    game_state game;
    uint64_t other_equipment;
    int action_points;

    game_init(&game);
    game.crew[0].owned_equipment_mask |=
        (UINT64_C(1) << 1) | (UINT64_C(1) << 3);
    other_equipment = game.crew[1].owned_equipment_mask;
    controller_press(&game, 'z', &result.controller_events);
    if (game.crew[0].weapon_id != 1 ||
        game.crew[1].owned_equipment_mask != other_equipment)
        return inventory_verbs_fail(
            error, error_size,
            "weapon quick key crossed runner ownership");
    result.quick_actions++;
    controller_press(&game, 'x', &result.controller_events);
    if (game.crew[0].armor_id != 3 ||
        game.crew[1].owned_equipment_mask != other_equipment)
        return inventory_verbs_fail(
            error, error_size,
            "armor quick key crossed runner ownership");
    result.quick_actions++;

    game_init(&game);
    controller_press(&game, 'c', &result.controller_events);
    if (game.crew[0].known_spell_mask != 0u ||
        game.crew[0].active_spell != -1)
        return inventory_verbs_fail(
            error, error_size,
            "spell quick key prepared an unowned spell");
    result.ownership_rejections++;
    game.crew[2].known_spell_mask =
        (UINT32_C(1) << 0) | (UINT32_C(1) << 4);
    game.crew[2].active_spell = 0;
    game.crew[2].skills[CHUM_SKILL_MAGIC] = 6;
    game.active_crew = 2;
    controller_press(&game, 'c', &result.controller_events);
    if (game.crew[2].active_spell != 4 ||
        game.crew[0].active_spell != -1)
        return inventory_verbs_fail(
            error, error_size,
            "spell-cycle key did not stay on the selected runner");
    result.quick_actions++;
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return inventory_verbs_fail(
            error, error_size,
            "spell quick-key encounter did not start");
    game.active_crew = 2;
    game.crew[2].active_spell = 4;
    action_points = game.action_points;
    controller_press(&game, 'l', &result.controller_events);
    if (game.action_points != action_points - 2 ||
        game.crew[2].sustained_spell != 4)
        return inventory_verbs_fail(
            error, error_size,
            "spell-cast key did not execute the selected spell");
    result.quick_actions++;
    controller_press(&game, 'u', &result.controller_events);
    if (game.crew[2].sustained_spell != -1 ||
        game.crew[2].magic_barrier != 0)
        return inventory_verbs_fail(
            error, error_size,
            "spell-release key left the runner loadout sustained");
    result.quick_actions++;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.matrix_operator != 1)
        return inventory_verbs_fail(
            error, error_size,
            "program quick-key Matrix fixture did not start");
    game.crew[1].active_program_mask &=
        ~(UINT32_C(1) << CHUM_PROGRAM_SLEAZE);
    action_points = game.matrix_ap;
    controller_press(&game, '2', &result.controller_events);
    if (game.matrix_ap != action_points ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SLEAZE] != 0)
        return inventory_verbs_fail(
            error, error_size,
            "program quick key executed an inactive program");
    result.ownership_rejections++;
    game.crew[1].active_program_mask |=
        UINT32_C(1) << CHUM_PROGRAM_SLEAZE;
    game.trace = 20;
    controller_press(&game, '1', &result.controller_events);
    if (game.matrix_program != CHUM_PROGRAM_SPOOF ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPOOF] <= 0)
        return inventory_verbs_fail(
            error, error_size,
            "Spoof quick key did not execute the operator loadout");
    result.quick_actions++;
    controller_press(&game, '2', &result.controller_events);
    if (game.matrix_program != CHUM_PROGRAM_SLEAZE ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SLEAZE] <= 0)
        return inventory_verbs_fail(
            error, error_size,
            "Sleaze quick key did not execute the operator loadout");
    result.quick_actions++;
    game.matrix_ice_id = CHUM_ICE_BLACK;
    game.matrix_ice_hp = 100;
    controller_press(&game, '3', &result.controller_events);
    if (game.matrix_program != CHUM_PROGRAM_SPIKE ||
        game.matrix_ice_hp >= 100 ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPIKE] <= 0)
        return inventory_verbs_fail(
            error, error_size,
            "Spike quick key did not execute the operator loadout");
    result.quick_actions++;

    if (result.quick_actions != 8 ||
        result.ownership_rejections != 2 ||
        result.controller_events != 10)
        return inventory_verbs_fail(
            error, error_size,
            "controller runner-loadout coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

int runner_loadout_test(void)
{
    char error[160];
    chum_runner_loadout_report native = {0};
    runner_loadout_controller_report controller = {0};
    if (!game_runner_loadout_selftest(
            error, sizeof error, &native)) {
        (void)fprintf(
            stderr, "FAIL runner loadouts: %s\n", error);
        return EXIT_FAILURE;
    }
    if (!runner_loadout_controller_selftest(
            error, sizeof error, &controller)) {
        (void)fprintf(
            stderr, "FAIL runner loadout controls: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS runner-loadouts runners=%d families=%d transfers=%d "
        "loadouts=%d quick=%d rejected=%d controller=%d "
        "controller-rejected=%d roundtrips=%d\n",
        native.runners, native.ownership_families,
        native.transfer_paths, native.loadout_paths,
        native.quick_actions, native.ownership_rejections,
        controller.quick_actions, controller.ownership_rejections,
        native.roundtrips);
    return EXIT_SUCCESS;
}

static bool inventory_verbs_controller_selftest(
    char *error, size_t error_size, inventory_verbs_report *report)
{
    inventory_verbs_report result = {0};
    game_state game;
    int before;
    int index;

    game_init(&game);
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 'd', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    controller_press(&game, 'w', &result.controller_events);
    if (game.mode != GAME_MODE_INVENTORY ||
        game.economy_owner != 0 ||
        game.economy_section != CHUM_INVENTORY_ITEMS ||
        game.economy_cursor != 0)
        return inventory_verbs_fail(
            error, error_size,
            "controller inspection did not select a personal item");
    result.verbs++;

    game.crew[0].hp -= 10;
    before = game.crew[0].inventory[0];
    controller_press(&game, 'u', &result.controller_events);
    if (game.crew[0].inventory[0] != before - 1 ||
        game.crew[0].hp != game.crew[0].max_hp)
        return inventory_verbs_fail(
            error, error_size,
            "controller use did not consume and apply the item");
    result.verbs++;
    game.crew[0].inventory[0] = 1;
    before = game.crew[0].hp;
    controller_press(&game, 'u', &result.controller_events);
    if (game.crew[0].inventory[0] != 1 ||
        game.crew[0].hp != before)
        return inventory_verbs_fail(
            error, error_size,
            "invalid controller use mutated a full-health runner");
    result.invalid_cases++;

    game.crew[0].owned_equipment_mask |= UINT64_C(1) << 1;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    controller_press(
        &game, KITTYKB_KEY_ENTER, &result.controller_events);
    if (game.economy_section != CHUM_INVENTORY_EQUIPMENT ||
        game.economy_cursor != 1 ||
        game.crew[0].weapon_id != 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller equip did not select the owned weapon");
    result.verbs++;
    controller_press(&game, 's', &result.controller_events);
    controller_press(
        &game, KITTYKB_KEY_ENTER, &result.controller_events);
    if (game.economy_cursor != 2 ||
        game.crew[0].weapon_id != 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller equip accepted an unowned weapon");
    result.invalid_cases++;
    controller_press(&game, 'i', &result.controller_events);

    game.area_id = 1;
    game.player_x = game_content_area(1)->entry_x;
    game.player_y = game_content_area(1)->entry_y;
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    before = game.crew[1].inventory[1];
    controller_press(&game, 't', &result.controller_events);
    if (game.crew[0].inventory[1] != 0 ||
        game.crew[1].inventory[1] != before + 1)
        return inventory_verbs_fail(
            error, error_size,
            "field controller trade did not reach the next runner");
    result.verbs++;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    {
        uint64_t source = game.crew[0].owned_equipment_mask;
        uint64_t destination = game.crew[1].owned_equipment_mask;
        controller_press(&game, 't', &result.controller_events);
        if (game.crew[0].owned_equipment_mask != source ||
            game.crew[1].owned_equipment_mask != destination)
            return inventory_verbs_fail(
                error, error_size,
                "controller trade moved an equipped weapon");
    }
    result.invalid_cases++;

    game_init(&game);
    game.stash_ammo[0] = game_content_ammo(0)->bundle + 1;
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    before = game.crew[0].ammo[0];
    controller_press(&game, 't', &result.controller_events);
    if (game.stash_ammo[0] != game_content_ammo(0)->bundle ||
        game.crew[0].ammo[0] != before + 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller ammunition split did not move one round");
    result.verbs++;
    controller_press(&game, 'r', &result.controller_events);
    if (game.stash_ammo[0] != 0 ||
        game.crew[0].ammo[0] !=
            before + 1 + game_content_ammo(0)->bundle)
        return inventory_verbs_fail(
            error, error_size,
            "controller ammunition distribution missed its bundle");
    result.verbs++;
    game.stash_ammo[0] = 0;
    before = game.crew[0].ammo[0];
    controller_press(&game, 't', &result.controller_events);
    if (game.stash_ammo[0] != 0 ||
        game.crew[0].ammo[0] != before)
        return inventory_verbs_fail(
            error, error_size,
            "empty controller split mutated ammunition");
    result.invalid_cases++;
    game.stash_ammo[0] = game_content_ammo(0)->bundle - 1;
    controller_press(&game, 'r', &result.controller_events);
    if (game.stash_ammo[0] != game_content_ammo(0)->bundle - 1 ||
        game.crew[0].ammo[0] != before)
        return inventory_verbs_fail(
            error, error_size,
            "short controller bundle mutated ammunition");
    result.invalid_cases++;

    game_init(&game);
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 'd', &result.controller_events);
    before = game.crew[0].inventory[0];
    controller_press(&game, 'g', &result.controller_events);
    if (game.crew[0].inventory[0] != before - 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller drop did not remove the selected item");
    result.verbs++;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    {
        uint64_t owned = game.crew[0].owned_equipment_mask;
        controller_press(&game, 'g', &result.controller_events);
        if (game.crew[0].owned_equipment_mask != owned)
            return inventory_verbs_fail(
                error, error_size,
                "controller drop removed equipped gear");
    }
    result.invalid_cases++;

    game_init(&game);
    game.crew[0].owned_equipment_mask |= UINT64_C(1) << 3;
    game.crew[0].armor_id = 3;
    game.player_x = 4;
    game.player_y = 2;
    controller_press(&game, 'v', &result.controller_events);
    before = game.credits;
    controller_press(&game, 'z', &result.controller_events);
    if (game.mode != GAME_MODE_VENDOR ||
        game.crew[0].inventory[0] != 0 ||
        game.credits <= before)
        return inventory_verbs_fail(
            error, error_size,
            "controller sale did not exchange the selected item");
    result.verbs++;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    for (index = 0; index < 3; ++index)
        controller_press(&game, 's', &result.controller_events);
    before = game.credits;
    controller_press(&game, 'z', &result.controller_events);
    if ((game.crew[0].owned_equipment_mask &
         (UINT32_C(1) << 3)) == 0u ||
        game.credits != before)
        return inventory_verbs_fail(
            error, error_size,
            "controller sale accepted equipped armor");
    result.invalid_cases++;

    game_init(&game);
    game.key_item_mask = UINT32_C(1);
    game.crew[0].matrix_file_mask = UINT32_C(1);
    controller_press(&game, 't', &result.controller_events);
    for (index = 0; index < 6; ++index)
        controller_press(&game, 'd', &result.controller_events);
    controller_press(&game, 'g', &result.controller_events);
    if (game.key_item_mask != UINT32_C(1))
        return inventory_verbs_fail(
            error, error_size,
            "controller drop removed a protected key item");
    result.invalid_cases++;
    result.protected_rejections++;
    controller_press(&game, 'z', &result.controller_events);
    if (game.key_item_mask != UINT32_C(1))
        return inventory_verbs_fail(
            error, error_size,
            "controller sale removed a protected key item");
    result.invalid_cases++;
    result.protected_rejections++;
    controller_press(&game, 'd', &result.controller_events);
    before = game.credits;
    controller_press(&game, 'g', &result.controller_events);
    if (game.crew[0].matrix_file_mask != UINT32_C(1))
        return inventory_verbs_fail(
            error, error_size,
            "controller delete removed mission-bound data");
    result.invalid_cases++;
    result.protected_rejections++;
    controller_press(&game, 'z', &result.controller_events);
    if (game.crew[0].matrix_file_mask != UINT32_C(1) ||
        game.credits != before)
        return inventory_verbs_fail(
            error, error_size,
            "controller sale removed mission-bound data");
    result.invalid_cases++;
    result.protected_rejections++;

    if (result.verbs != 8 ||
        result.invalid_cases != 11 ||
        result.protected_rejections != 4 ||
        result.controller_events != 52)
        return inventory_verbs_fail(
            error, error_size,
            "controller inventory verb coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

int inventory_verbs_test(void)
{
    char error[160];
    inventory_verbs_report report = {0};
    if (!inventory_verbs_controller_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL inventory verbs: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS inventory-verbs verbs=%d invalid=%d protected=%d "
        "controller-events=%d\n",
        report.verbs, report.invalid_cases,
        report.protected_rejections, report.controller_events);
    return EXIT_SUCCESS;
}

static bool input_walk_keyboard_cancel(game_state *game)
{
    game_input input;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    size_t count;

    if (!game || !game_input_init(&input)) return false;
    key.key = KITTYKB_KEY_ESCAPE;
    key.shifted_key = KITTYKB_KEY_ESCAPE;
    key.base_layout_key = KITTYKB_KEY_ESCAPE;
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, game, NULL, NULL, false);
    game_input_shutdown(&input);
    return count == 1u &&
           game->input_prompt_device == GAME_PROMPT_KEYBOARD;
}

static bool input_walk_controller_cancel(game_state *game)
{
    game_input input;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event gamepad = {0};
    size_t count;

    if (!game || !game_input_init(&input)) return false;
    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_BUTTON;
    gamepad.control = 1u;
    gamepad.value = 1;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, game, NULL, NULL, false);
    game_input_shutdown(&input);
    return count == 1u &&
           game->input_prompt_device == GAME_PROMPT_CONTROLLER;
}

static bool input_walk_prompts_differ(
    const game_state *keyboard, const game_state *controller)
{
    ki_td_soft_renderer renderer = {0};
    uint8_t *keyboard_pixels;
    size_t pixel_bytes;
    bool differs = false;

    if (!keyboard || !controller ||
        !ki_td_soft_renderer_init(
            &renderer, GAME_LOGICAL_WIDTH, GAME_LOGICAL_HEIGHT))
        return false;
    pixel_bytes = (size_t)renderer.width *
                  (size_t)renderer.height * 4u;
    keyboard_pixels = malloc(pixel_bytes);
    if (keyboard_pixels &&
        game_render(&renderer, keyboard)) {
        (void)memcpy(
            keyboard_pixels, renderer.rgba, pixel_bytes);
        if (game_render(&renderer, controller))
            differs = memcmp(
                keyboard_pixels, renderer.rgba, pixel_bytes) != 0;
    }
    free(keyboard_pixels);
    ki_td_soft_renderer_destroy(&renderer);
    return differs;
}

static bool check_escape_shortcut(game_input *input)
{
    kittyin_action_event events[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};

    key.key = KITTYKB_KEY_ESCAPE;
    key.action = KITTYKB_ACTION_PRESS;
    if (game_input_key(input, &key, events,
                       GAME_INPUT_EVENT_CAPACITY) != 1u ||
        events[0].action != GAME_INPUT_CANCEL)
        return false;
    key.action = KITTYKB_ACTION_REPEAT;
    if (game_input_key(input, &key, events,
                       GAME_INPUT_EVENT_CAPACITY) != 0u)
        return false;
    key.action = KITTYKB_ACTION_RELEASE;
    if (game_input_key(input, &key, events,
                       GAME_INPUT_EVENT_CAPACITY) != 1u ||
        events[0].phase != KITTYIN_ACTION_RELEASE)
        return false;
    if (!kittyin_action_map_bind_key(
            &input->actions, GAME_INPUT_QUIT, KITTYKB_KEY_ESCAPE, 0u))
        return false;
    key.action = KITTYKB_ACTION_PRESS;
    return game_input_key(input, &key, events, GAME_INPUT_EVENT_CAPACITY) ==
               1u && events[0].action == GAME_INPUT_CANCEL;
}

static bool check_quit_shortcuts(game_input *input)
{
    kittyin_action_event events[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    static const uint32_t letters[] = {3u, 'c', 'C', 0x0441u};
    size_t letter;

    key.action = KITTYKB_ACTION_PRESS;
    for (letter = 0u; letter < sizeof letters / sizeof letters[0]; ++letter) {
        key.key = letters[letter];
        key.modifiers = letter == 0u ? 0u : KITTYKB_MOD_CTRL;
        key.base_layout_key = letter == 3u ? 'c' : KITTYKB_KEY_NONE;
        if (game_input_key(input, &key, events,
                           GAME_INPUT_EVENT_CAPACITY) != 0u)
            return false;
    }
    key.key = 'q';
    key.base_layout_key = KITTYKB_KEY_NONE;
    return game_input_key(input, &key, events, GAME_INPUT_EVENT_CAPACITY) ==
               1u && events[0].action == GAME_INPUT_QUIT;
}

int controller_input_test(void)
{
    game_input_mapper_report mapper = {0};
    char error[160];
    int walks = 0;
    int prompts = 0;
    int mode;

    game_input input = {0};
    if (!game_input_init(&input)) return EXIT_FAILURE;
    if (!check_escape_shortcut(&input)) {
        (void)fprintf(stderr, "FAIL controller input: Escape must open the "
                              "menu once per press\n");
        game_input_shutdown(&input);
        return EXIT_FAILURE;
    }
    if (!check_quit_shortcuts(&input)) {
        (void)fprintf(stderr, "FAIL controller input: Ctrl+C must stay in "
                              "the game and Ctrl+Q must quit\n");
        game_input_shutdown(&input);
        return EXIT_FAILURE;
    }
    game_input_shutdown(&input);
    if (!game_input_mapper_selftest(
            error, sizeof error, &mapper)) {
        (void)fprintf(
            stderr, "FAIL controller input: %s\n", error);
        return EXIT_FAILURE;
    }
    for (mode = GAME_MODE_WORLD; mode <= GAME_MODE_TERMINAL; ++mode) {
        game_state before;
        game_state keyboard;
        game_state controller;

        if (!game_prepare_input_mode_fixture(
                &before, (game_mode)mode)) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d fixture failed\n",
                mode);
            return EXIT_FAILURE;
        }
        keyboard = before;
        controller = before;
        if (!input_walk_keyboard_cancel(&keyboard) ||
            !input_walk_controller_cancel(&controller)) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d action walk failed\n",
                mode);
            return EXIT_FAILURE;
        }
        walks += 2;
        if (memcmp(&before, &keyboard, sizeof before) == 0 ||
            memcmp(&before, &controller, sizeof before) == 0) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d did not respond\n",
                mode);
            return EXIT_FAILURE;
        }
        if (!input_walk_prompts_differ(&keyboard, &controller)) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d prompt did not switch\n",
                mode);
            return EXIT_FAILURE;
        }
        prompts++;
        controller.input_prompt_device = GAME_PROMPT_KEYBOARD;
        if (memcmp(&keyboard, &controller, sizeof keyboard) != 0) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d devices diverged\n",
                mode);
            return EXIT_FAILURE;
        }
    }
    (void)printf(
        "PASS controller-input actions=%d modes=%d devices=%d "
        "walks=%d prompts=%d hotplug=%d remaps=%d deadzone=%d "
        "repeats=%d modal-gates=%d\n",
        mapper.actions, mapper.mode_commands, mapper.devices,
        walks, prompts, mapper.hotplug_checks, mapper.remap_checks,
        mapper.dead_zone_checks, mapper.repeat_checks,
        mapper.modal_gate_checks);
    return EXIT_SUCCESS;
}

int controls_check(const char *path)
{
    game_input input;
    char error[160];
    size_t bindings;

    if (!game_input_init(&input)) {
        (void)fprintf(
            stderr, "FAIL controls: default bindings are invalid\n");
        return EXIT_FAILURE;
    }
    if (!game_input_load_config(
            &input, path, true, error, sizeof error)) {
        (void)fprintf(stderr, "FAIL controls: %s\n", error);
        game_input_shutdown(&input);
        return EXIT_FAILURE;
    }
    bindings = input.actions.binding_count;
    game_input_shutdown(&input);
    (void)printf(
        "PASS controls game=%s schema=%d bindings=%zu\n",
        GAME_PROFILE.id, GAME_INPUT_CONFIG_VERSION, bindings);
    return EXIT_SUCCESS;
}

int accessibility_check(const char *path)
{
    game_accessibility_settings settings;
    char error[160];

    game_accessibility_settings_init(&settings);
    if (!game_accessibility_load_config(
            &settings, path, true, error, sizeof error)) {
        (void)fprintf(stderr, "FAIL accessibility: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS accessibility-config game=%s schema=%d "
        "text=%s battle=%s motion=%s flash=%s hold=%s tactical=%s\n",
        GAME_PROFILE.id, GAME_ACCESSIBILITY_CONFIG_VERSION,
        game_accessibility_text_speed_name(settings.text_speed),
        game_accessibility_battle_speed_name(settings.battle_speed),
        settings.reduced_motion ? "reduced" : "full",
        settings.reduced_flash ? "reduced" : "full",
        game_accessibility_hold_mode_name(settings.hold_actions),
        game_accessibility_tactical_assist_name(
            settings.tactical_assist));
    return EXIT_SUCCESS;
}
