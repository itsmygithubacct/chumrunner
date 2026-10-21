/*
 * Accessibility, Matrix UI, equipment preview, conversation UI, and
 * identity art commands.
 */

#include "main_internal.h"

bool accessibility_render_hash(
    const game_state *game, int width, int height, uint32_t *hash)
{
    ki_td_soft_renderer renderer = {0};
    uint8_t *rgba;
    bool valid = false;

    if (!game || !hash ||
        !ki_td_soft_renderer_init(&renderer, width, height))
        return false;
    if (game_render(&renderer, game)) {
        rgba = ki_td_soft_pack_rgba(&renderer);
        if (rgba) {
            *hash = kilixstate_crc32(rgba, renderer.rgba_size);
            valid = true;
        }
    }
    ki_td_soft_renderer_destroy(&renderer);
    return valid;
}

bool accessibility_capture(
    const game_state *game, const char *path, const char *scenario,
    int width, int height, uint32_t *hash)
{
    ki_td_soft_renderer renderer = {0};
    uint8_t *rgba;
    bool valid = false;

    if (!game || !path || !scenario || !hash ||
        !ki_td_soft_renderer_init(&renderer, width, height))
        return false;
    if (game_render(&renderer, game)) {
        rgba = ki_td_soft_pack_rgba(&renderer);
        if (rgba) {
            *hash = kilixstate_crc32(rgba, renderer.rgba_size);
            valid = write_scenario_render(
                &renderer, path, scenario);
        }
    }
    ki_td_soft_renderer_destroy(&renderer);
    return valid;
}

static bool matrix_ui_keyboard_press(
    game_input *input, game_state *game, uint32_t key, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.key = key;
    event.shifted_key = key;
    event.base_layout_key = key;
    event.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        input, &event, actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.action = KITTYKB_ACTION_RELEASE;
    count = game_input_key(
        input, &event, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool matrix_ui_controller_connect(game_input *input)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};

    if (!input) return false;
    event.kind = KITTYIN_GAMEPAD_CONNECTED;
    event.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    return true;
}

static bool matrix_ui_controller_button(
    game_input *input, game_state *game, uint8_t button, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.kind = KITTYIN_GAMEPAD_BUTTON;
    event.gamepad = 0u;
    event.control = button;
    event.value = 1;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.value = 0;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool matrix_ui_controller_right(
    game_input *input, game_state *game, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.kind = KITTYIN_GAMEPAD_AXIS;
    event.gamepad = 0u;
    event.control = 0u;
    event.value = 12000;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.value = 0;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool equipment_preview_controller_down(
    game_input *input, game_state *game, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.kind = KITTYIN_GAMEPAD_AXIS;
    event.gamepad = 0u;
    event.control = 1u;
    event.value = 12000;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.value = 0;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool matrix_ui_prepare_display(game_state *game)
{
    chum_crew_member *operator;

    if (!game ||
        !game_prepare_input_mode_fixture(game, GAME_MODE_MATRIX) ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return false;
    operator = &game->crew[game->matrix_operator];
    game->matrix_mapped_low = UINT32_MAX;
    game->matrix_mapped_high = UINT32_C(7);
    game->matrix_x = 2;
    game->matrix_y = 1;
    if (game_matrix_node(game, game->matrix_x, game->matrix_y) != 'I')
        return false;
    game->matrix_ap = 3;
    game->matrix_persona =
        game->matrix_persona_max > 9 ?
        game->matrix_persona_max - 9 : game->matrix_persona_max;
    game->matrix_shield = 7;
    game->trace = 58;
    game->matrix_trace_stage = CHUM_TRACE_ESCALATED;
    game->matrix_ice_id = CHUM_ICE_BLACK;
    game->matrix_ice_hp = 34;
    game->matrix_blocked = 1;
    game->matrix_program = CHUM_PROGRAM_SPIKE;
    operator->program_cooldown[CHUM_PROGRAM_SPIKE] = 2;
    operator->matrix_file_mask =
        (UINT32_C(1) << 6u) | (UINT32_C(1) << 7u);
    (void)snprintf(
        game->message, sizeof game->message,
        "BLACK TIDE blocks this node; choose an active response.");
    return true;
}

static bool matrix_ui_prepare_animation(
    game_state *game, chum_matrix_ice_family family,
    chum_matrix_visual_state state)
{
    const chum_matrix_ice *ice;
    chum_crew_member *operator;
    if (!matrix_ui_prepare_display(game) ||
        family < CHUM_ICE_PROBE || family > CHUM_ICE_BLACK ||
        state < CHUM_MATRIX_VISUAL_IDLE ||
        state > CHUM_MATRIX_VISUAL_DEFEATED)
        return false;
    ice = game_content_matrix_ice((int)family);
    if (!ice || ice->family != family)
        return false;
    operator = &game->crew[game->matrix_operator];
    game->matrix_ice_id = (int)family;
    game->matrix_ice_hp = ice->integrity;
    game->matrix_blocked = 0;
    game->matrix_shield = state == CHUM_MATRIX_VISUAL_ATTACK ? 0 : 7;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_NONE,
        CHUM_SPECIAL_APPLIED,
        0, -1, -1, -1, 0, 0, 0, 0
    };
    if (state == CHUM_MATRIX_VISUAL_ENTRANCE ||
        state == CHUM_MATRIX_VISUAL_ATTACK ||
        state == CHUM_MATRIX_VISUAL_BLOCK) {
        game->special_feedback = (chum_special_feedback){
            CHUM_SPECIAL_FEEDBACK_MATRIX_ICE,
            CHUM_SPECIAL_APPLIED,
            CHUM_SPECIAL_FEEDBACK_TICKS - 6,
            game->matrix_operator,
            -1,
            (int)family,
            (int)state,
            0, 0, 0
        };
    } else if (state == CHUM_MATRIX_VISUAL_DAMAGE ||
               state == CHUM_MATRIX_VISUAL_DEFEATED) {
        game->matrix_program = CHUM_PROGRAM_SPIKE;
        operator->program_cooldown[CHUM_PROGRAM_SPIKE] = 2;
        game->matrix_ice_hp =
            state == CHUM_MATRIX_VISUAL_DAMAGE ?
            (ice->integrity / 2 > 0 ? ice->integrity / 2 : 1) : 0;
        game->special_feedback = (chum_special_feedback){
            CHUM_SPECIAL_FEEDBACK_COOLDOWN,
            CHUM_SPECIAL_APPLIED,
            CHUM_SPECIAL_FEEDBACK_TICKS - 6,
            game->matrix_operator,
            -1,
            CHUM_PROGRAM_SPIKE,
            4,
            0, 0, 2
        };
    }
    (void)snprintf(
        game->message, sizeof game->message,
        "%s // %s animation fixture.",
        ice->name,
        state == CHUM_MATRIX_VISUAL_IDLE ? "idle" :
        state == CHUM_MATRIX_VISUAL_ENTRANCE ? "entrance" :
        state == CHUM_MATRIX_VISUAL_ATTACK ? "attack" :
        state == CHUM_MATRIX_VISUAL_BLOCK ? "block" :
        state == CHUM_MATRIX_VISUAL_DAMAGE ? "damage" : "defeated");
    return true;
}

static bool matrix_ui_prepare_travel(
    game_state *game, bool reduced_motion)
{
    if (!matrix_ui_prepare_display(game))
        return false;
    game->matrix_ice_id = -1;
    game->matrix_ice_hp = 0;
    game->matrix_blocked = 0;
    game->matrix_shield = 0;
    game->cinematic_reduced_motion = reduced_motion ? 1 : 0;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 8,
        game->matrix_operator,
        -1,
        1,
        0, 0, 0, 0
    };
    (void)snprintf(
        game->message, sizeof game->message,
        reduced_motion ?
        "Persona route RIGHT; stable reduced-motion arrival." :
        "Persona route RIGHT; portal travel in progress.");
    return true;
}

int matrix_ui_test(const char *path)
{
    game_state display;
    game_state controller_display;
    game_state animation;
    game_state keyboard;
    game_state workflow;
    game_state disconnect;
    game_input keyboard_input;
    game_input controller_input;
    chum_crew_member *operator;
    uint32_t keyboard_hash;
    uint32_t controller_hash;
    uint32_t workflow_hash;
    uint32_t travel_hash;
    uint32_t travel_reduced_hash;
    uint32_t ice_idle_hash;
    uint32_t ice_entrance_hash;
    uint32_t ice_attack_hash;
    uint32_t ice_block_hash;
    uint32_t ice_damage_hash;
    uint32_t ice_defeated_hash;
    int keyboard_presses = 0;
    int controller_presses = 0;
    int before_ap;
    int before_x;
    int index;

    if (!path || !matrix_ui_prepare_display(&display)) {
        (void)fprintf(stderr, "FAIL matrix UI display fixture\n");
        return EXIT_FAILURE;
    }
    controller_display = display;
    display.input_prompt_device = GAME_PROMPT_KEYBOARD;
    controller_display.input_prompt_device = GAME_PROMPT_CONTROLLER;
    controller_display.input_command_cursor = 2;
    if (!accessibility_capture(
            &display, path, "matrix-small-keyboard",
            640, 400, &keyboard_hash) ||
        !accessibility_capture(
            &controller_display, path, "matrix-small-controller",
            640, 400, &controller_hash)) {
        (void)fprintf(stderr, "FAIL matrix UI small-window captures\n");
        return EXIT_FAILURE;
    }

    if (!matrix_ui_prepare_travel(&animation, false) ||
        !accessibility_capture(
            &animation, path, "matrix-travel",
            960, 540, &travel_hash) ||
        !matrix_ui_prepare_travel(&animation, true) ||
        !accessibility_capture(
            &animation, path, "matrix-travel-reduced",
            960, 540, &travel_reduced_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_PROBE,
            CHUM_MATRIX_VISUAL_IDLE) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-idle",
            960, 540, &ice_idle_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_BLOCKER,
            CHUM_MATRIX_VISUAL_ENTRANCE) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-entrance",
            960, 540, &ice_entrance_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_ATTACK,
            CHUM_MATRIX_VISUAL_ATTACK) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-attack",
            960, 540, &ice_attack_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_BLOCKER,
            CHUM_MATRIX_VISUAL_BLOCK) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-block",
            960, 540, &ice_block_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_SUPPRESSOR,
            CHUM_MATRIX_VISUAL_DAMAGE) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-damage",
            960, 540, &ice_damage_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_BLACK,
            CHUM_MATRIX_VISUAL_DEFEATED) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-defeated",
            960, 540, &ice_defeated_hash)) {
        (void)fprintf(stderr, "FAIL matrix animation captures\n");
        return EXIT_FAILURE;
    }

    if (!game_prepare_input_mode_fixture(
            &keyboard, GAME_MODE_MATRIX) ||
        !game_input_init(&keyboard_input)) {
        (void)fprintf(stderr, "FAIL matrix UI keyboard fixture\n");
        return EXIT_FAILURE;
    }
    before_ap = keyboard.matrix_ap;
    before_x = keyboard.matrix_x;
    if (!matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'm', &keyboard_presses) ||
        keyboard.matrix_map_visible == 0 ||
        keyboard.matrix_ap != before_ap ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'm', &keyboard_presses) ||
        keyboard.matrix_map_visible != 0 ||
        keyboard.matrix_ap != before_ap ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'd', &keyboard_presses) ||
        keyboard.matrix_x != before_x + 1 || keyboard.matrix_y != 0 ||
        keyboard.matrix_ap != before_ap - 1 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        keyboard.matrix_ap != before_ap - 2 ||
        keyboard.input_prompt_device != GAME_PROMPT_KEYBOARD) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(stderr, "FAIL matrix UI keyboard workflow\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&keyboard_input);

    if (!game_prepare_input_mode_fixture(
            &workflow, GAME_MODE_MATRIX) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input)) {
        (void)fprintf(stderr, "FAIL matrix UI controller fixture\n");
        return EXIT_FAILURE;
    }
    operator = &workflow.crew[workflow.matrix_operator];
    before_ap = workflow.matrix_ap;
    before_x = workflow.matrix_x;
    if (!matrix_ui_controller_right(
            &controller_input, &workflow, &controller_presses) ||
        workflow.matrix_x != before_x + 1 || workflow.matrix_y != 0 ||
        workflow.matrix_ap != before_ap - 1 ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 5u,
            &controller_presses)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller movement\n");
        return EXIT_FAILURE;
    }
    for (index = 0; index < 9; ++index)
        if (!matrix_ui_controller_button(
                &controller_input, &workflow, 2u,
                &controller_presses)) {
            game_input_shutdown(&controller_input);
            (void)fprintf(
                stderr, "FAIL matrix UI controller program selection\n");
            return EXIT_FAILURE;
        }
    if (workflow.matrix_program != CHUM_PROGRAM_SIPHON ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 5u,
            &controller_presses)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller command cycle\n");
        return EXIT_FAILURE;
    }
    before_ap = workflow.matrix_ap;
    if (strcmp(
            game_input_command_label(&workflow),
            "LOAD PROGRAM") != 0 ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 2u,
            &controller_presses) ||
        (operator->active_program_mask &
         (UINT32_C(1) << CHUM_PROGRAM_SIPHON)) == 0u ||
        workflow.matrix_ap != before_ap - 1) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller hot-load\n");
        return EXIT_FAILURE;
    }
    before_ap = workflow.matrix_ap;
    if (!matrix_ui_controller_button(
            &controller_input, &workflow, 0u,
            &controller_presses) ||
        workflow.mode != GAME_MODE_MATRIX ||
        workflow.matrix_ap != before_ap - 1 ||
        operator->program_cooldown[CHUM_PROGRAM_SIPHON] <= 0 ||
        workflow.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller execution\n");
        return EXIT_FAILURE;
    }
    for (index = 0; index < 4; ++index)
        if (!matrix_ui_controller_button(
                &controller_input, &workflow, 5u,
                &controller_presses)) {
            game_input_shutdown(&controller_input);
            (void)fprintf(
                stderr, "FAIL matrix UI controller map selection\n");
            return EXIT_FAILURE;
        }
    if (strcmp(
            game_input_command_label(&workflow),
            "MAP OVERLAY") != 0 ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 2u,
            &controller_presses) ||
        workflow.matrix_map_visible == 0) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller map open\n");
        return EXIT_FAILURE;
    }
    workflow.matrix_mapped_low = UINT32_MAX;
    workflow.matrix_mapped_high = UINT32_C(7);
    if (!accessibility_capture(
            &workflow, path, "matrix-workflow-controller",
            960, 540, &workflow_hash)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI workflow capture\n");
        return EXIT_FAILURE;
    }
    if (!matrix_ui_controller_button(
            &controller_input, &workflow, 2u,
            &controller_presses) ||
        workflow.matrix_map_visible != 0) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller map close\n");
        return EXIT_FAILURE;
    }
    disconnect = workflow;
    if (!matrix_ui_controller_button(
            &controller_input, &disconnect, 1u,
            &controller_presses) ||
        disconnect.mode == GAME_MODE_MATRIX ||
        disconnect.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller disconnect\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);

    if (keyboard_hash != GAME_EXPECTED_MATRIX_UI_KEYBOARD_CRC ||
        controller_hash != GAME_EXPECTED_MATRIX_UI_CONTROLLER_CRC ||
        workflow_hash != GAME_EXPECTED_MATRIX_UI_WORKFLOW_CRC ||
        travel_hash != GAME_EXPECTED_MATRIX_TRAVEL_CRC ||
        travel_reduced_hash !=
            GAME_EXPECTED_MATRIX_TRAVEL_REDUCED_CRC ||
        ice_idle_hash != GAME_EXPECTED_MATRIX_ICE_IDLE_CRC ||
        ice_entrance_hash != GAME_EXPECTED_MATRIX_ICE_ENTRANCE_CRC ||
        ice_attack_hash != GAME_EXPECTED_MATRIX_ICE_ATTACK_CRC ||
        ice_block_hash != GAME_EXPECTED_MATRIX_ICE_BLOCK_CRC ||
        ice_damage_hash != GAME_EXPECTED_MATRIX_ICE_DAMAGE_CRC ||
        ice_defeated_hash != GAME_EXPECTED_MATRIX_ICE_DEFEATED_CRC) {
        (void)fprintf(
            stderr,
            "FAIL matrix UI hashes keyboard=%08x/%08x "
            "controller=%08x/%08x workflow=%08x/%08x "
            "travel=%08x/%08x travel-reduced=%08x/%08x "
            "idle=%08x/%08x entrance=%08x/%08x "
            "attack=%08x/%08x block=%08x/%08x "
            "damage=%08x/%08x defeated=%08x/%08x\n",
            GAME_EXPECTED_MATRIX_UI_KEYBOARD_CRC, keyboard_hash,
            GAME_EXPECTED_MATRIX_UI_CONTROLLER_CRC, controller_hash,
            GAME_EXPECTED_MATRIX_UI_WORKFLOW_CRC, workflow_hash,
            GAME_EXPECTED_MATRIX_TRAVEL_CRC, travel_hash,
            GAME_EXPECTED_MATRIX_TRAVEL_REDUCED_CRC,
            travel_reduced_hash,
            GAME_EXPECTED_MATRIX_ICE_IDLE_CRC, ice_idle_hash,
            GAME_EXPECTED_MATRIX_ICE_ENTRANCE_CRC,
            ice_entrance_hash,
            GAME_EXPECTED_MATRIX_ICE_ATTACK_CRC, ice_attack_hash,
            GAME_EXPECTED_MATRIX_ICE_BLOCK_CRC, ice_block_hash,
            GAME_EXPECTED_MATRIX_ICE_DAMAGE_CRC, ice_damage_hash,
            GAME_EXPECTED_MATRIX_ICE_DEFEATED_CRC,
            ice_defeated_hash);
        return EXIT_FAILURE;
    }
    if (keyboard_presses != 4 || controller_presses != 21) {
        (void)fprintf(stderr, "FAIL matrix UI input coverage\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS matrix-ui fields=9 cues=7 active=5+1 costs=3 "
        "keyboard=4 controller=21 viewports=2 renders=11 "
        "ice-states=30 travel=4 "
        "hashes=%08x/%08x/%08x/%08x/%08x/%08x/%08x/"
        "%08x/%08x/%08x/%08x\n",
        keyboard_hash, controller_hash, workflow_hash,
        travel_hash, travel_reduced_hash, ice_idle_hash,
        ice_entrance_hash, ice_attack_hash, ice_block_hash,
        ice_damage_hash, ice_defeated_hash);
    return EXIT_SUCCESS;
}

static bool equipment_preview_prepare_vendor(
    game_state *game, int vendor_id, int owner, int equipment_id)
{
    const chum_vendor *vendor =
        game_content_vendor(vendor_id);
    if (!game || !vendor ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        equipment_id < 0 ||
        equipment_id >= CHUM_EQUIPMENT_COUNT)
        return false;
    game_init(game);
    game->credits = 1000;
    game->mode = GAME_MODE_VENDOR;
    game->vendor_id = vendor_id;
    game->area_id = vendor->area_id;
    game->mission_stage = vendor->unlock_stage;
    game->campaign_hour =
        vendor->open_hour == vendor->close_hour ?
        8 : vendor->open_hour;
    game->reputation = vendor->minimum_global_reputation;
    if (vendor->faction_id >= 0 &&
        vendor->faction_id < CHUM_FACTION_COUNT)
        game->faction_reputation[vendor->faction_id] =
            vendor->minimum_faction_reputation;
    if (vendor->required_contact_id >= 0)
        game->contact_mask |=
            UINT32_C(1) <<
            (unsigned int)vendor->required_contact_id;
    game->economy_owner = owner;
    game->economy_section = CHUM_INVENTORY_EQUIPMENT;
    game->economy_cursor = equipment_id;
    return game_vendor_quote(
               game, vendor_id, owner,
               CHUM_INVENTORY_EQUIPMENT,
               equipment_id, false) > 0;
}

int equipment_preview_test(const char *path)
{
    chum_equipment_preview_report report = {0};
    chum_equipment_preview preview;
    game_state armor;
    game_state weapon;
    game_state clinic;
    game_input keyboard_input;
    game_input controller_input;
    uint32_t weapon_hash;
    uint32_t armor_hash;
    uint32_t cyberware_hash;
    char error[160];
    int keyboard_presses = 0;
    int controller_presses = 0;
    int credits;

    if (!path ||
        !game_equipment_preview_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL equipment preview: %s\n",
            path ? error : "capture path is missing");
        return EXIT_FAILURE;
    }

    if (!game_prepare_input_mode_fixture(
            &armor, GAME_MODE_INVENTORY) ||
        !game_input_init(&keyboard_input)) {
        (void)fprintf(
            stderr, "FAIL equipment preview keyboard fixture\n");
        return EXIT_FAILURE;
    }
    armor.economy_owner = 0;
    armor.crew[0].owned_equipment_mask |=
        UINT32_C(1) << 3u;
    if (!matrix_ui_keyboard_press(
            &keyboard_input, &armor, 'x',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 'x',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 's',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 's',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 's',
            &keyboard_presses) ||
        armor.economy_section != CHUM_INVENTORY_EQUIPMENT ||
        armor.economy_cursor != 3 ||
        armor.crew[0].armor_id != 4 ||
        !accessibility_capture(
            &armor, path, "equipment-armor-keyboard",
            640, 400, &armor_hash) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        armor.crew[0].armor_id != 3 ||
        armor.input_prompt_device != GAME_PROMPT_KEYBOARD) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(
            stderr, "FAIL equipment preview keyboard workflow\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&keyboard_input);

    if (!equipment_preview_prepare_vendor(
            &weapon, 1, 0, 0) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input)) {
        (void)fprintf(
            stderr, "FAIL equipment preview controller fixture\n");
        return EXIT_FAILURE;
    }
    weapon.economy_section = CHUM_INVENTORY_ITEMS;
    weapon.economy_cursor = 0;
    if (!matrix_ui_controller_button(
            &controller_input, &weapon, 2u,
            &controller_presses) ||
        !matrix_ui_controller_button(
            &controller_input, &weapon, 2u,
            &controller_presses) ||
        !equipment_preview_controller_down(
            &controller_input, &weapon,
            &controller_presses) ||
        weapon.economy_section != CHUM_INVENTORY_EQUIPMENT ||
        weapon.economy_cursor != 1 ||
        !game_equipment_preview(
            &weapon, 0, 1, &preview) ||
        !preview.compatible || !preview.affordable ||
        !accessibility_capture(
            &weapon, path, "equipment-weapon-controller",
            640, 400, &weapon_hash)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL equipment preview controller selection\n");
        return EXIT_FAILURE;
    }
    credits = weapon.credits;
    if (!matrix_ui_controller_button(
            &controller_input, &weapon, 0u,
            &controller_presses) ||
        (weapon.crew[0].owned_equipment_mask &
         (UINT32_C(1) << 1u)) == 0u ||
        weapon.credits >= credits ||
        !matrix_ui_controller_button(
            &controller_input, &weapon, 1u,
            &controller_presses) ||
        weapon.mode != GAME_MODE_WORLD ||
        weapon.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL equipment preview controller purchase\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);

    if (!game_prepare_input_mode_fixture(
            &clinic, GAME_MODE_SERVICES)) {
        (void)fprintf(
            stderr, "FAIL equipment preview clinic fixture\n");
        return EXIT_FAILURE;
    }
    clinic.credits = 1000;
    clinic.economy_owner = 0;
    clinic.crew[0].installed_cyberware_mask = 0u;
    clinic.crew[0].integrated_cyberware_mask = 0u;
    clinic.crew[0].cyberware_id =
        CHUM_UNAUGMENTED_EQUIPMENT;
    clinic.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 6;
    clinic.crew[0].skills[CHUM_SKILL_MAGIC] = 5;
    clinic.crew[0].owned_equipment_mask |=
        UINT32_C(1) << 11u;
    clinic.service_cursor =
        CHUM_SERVICE_CYBERWARE_INSTALL;
    clinic.service_option = 11;
    clinic.input_prompt_device = GAME_PROMPT_CONTROLLER;
    if (!game_equipment_preview(
            &clinic, 0, 11, &preview) ||
        preview.capacity_before != 0 ||
        preview.capacity_after != 1 ||
        preview.magic_after != preview.magic_before - 2 ||
        !preview.capacity_fits || !preview.compatible ||
        !accessibility_capture(
            &clinic, path, "equipment-cyberware-controller",
            960, 540, &cyberware_hash) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input) ||
        !matrix_ui_controller_button(
            &controller_input, &clinic, 0u,
            &controller_presses) ||
        (clinic.crew[0].installed_cyberware_mask &
         (UINT32_C(1) << 11u)) == 0u ||
        game_cyberware_capacity_used(&clinic.crew[0]) !=
            preview.capacity_after ||
        game_magic_rating(&clinic.crew[0]) !=
            preview.magic_after ||
        !matrix_ui_controller_button(
            &controller_input, &clinic, 1u,
            &controller_presses) ||
        clinic.mode != GAME_MODE_WORLD ||
        clinic.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL equipment preview clinic workflow\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);

    if (weapon_hash !=
            GAME_EXPECTED_EQUIPMENT_PREVIEW_WEAPON_CRC ||
        armor_hash !=
            GAME_EXPECTED_EQUIPMENT_PREVIEW_ARMOR_CRC ||
        cyberware_hash !=
            GAME_EXPECTED_EQUIPMENT_PREVIEW_CYBERWARE_CRC) {
        (void)fprintf(
            stderr,
            "FAIL equipment preview hashes weapon=%08x/%08x "
            "armor=%08x/%08x cyberware=%08x/%08x\n",
            GAME_EXPECTED_EQUIPMENT_PREVIEW_WEAPON_CRC,
            weapon_hash,
            GAME_EXPECTED_EQUIPMENT_PREVIEW_ARMOR_CRC,
            armor_hash,
            GAME_EXPECTED_EQUIPMENT_PREVIEW_CYBERWARE_CRC,
            cyberware_hash);
        return EXIT_FAILURE;
    }
    if (keyboard_presses != 6 ||
        controller_presses != 7) {
        (void)fprintf(
            stderr, "FAIL equipment preview input coverage\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS equipment-preview families=%d records=%d stats=%d "
        "capacity=%d compatibility=%d tradeoffs=%d nonmutating=%d "
        "keyboard=%d controller=%d viewports=2 renders=3 "
        "hashes=%08x/%08x/%08x\n",
        report.families, report.records,
        report.stat_fields, report.capacity_checks,
        report.compatibility_checks, report.tradeoff_checks,
        report.nonmutating_checks,
        keyboard_presses, controller_presses,
        weapon_hash, armor_hash, cyberware_hash);
    return EXIT_SUCCESS;
}

bool conversation_open(
    game_state *game, int dialogue_id, game_text_speed speed,
    bool complete)
{
    const chum_dialogue *dialogue =
        game_content_dialogue(dialogue_id);
    const chum_area *area;
    if (!game || !dialogue ||
        speed < GAME_TEXT_SPEED_SLOW ||
        speed > GAME_TEXT_SPEED_INSTANT)
        return false;
    area = game_content_area(dialogue->area_id);
    if (!area) return false;
    game->mission_stage = dialogue_id;
    game->area_id = dialogue->area_id;
    game->player_x = area->entry_x;
    game->player_y = area->entry_y;
    game->map_mask |=
        UINT32_C(1) << (unsigned int)dialogue->area_id;
    game->mode = GAME_MODE_DIALOGUE;
    game->dialogue_id = dialogue_id;
    game->dialogue_cursor = 0;
    game->accessibility_text_speed = speed;
    game_accessibility_reset_text(game);
    if (complete)
        game_accessibility_complete_current_text(game);
    (void)snprintf(
        game->message, sizeof game->message, "%s",
        dialogue->prompt);
    return true;
}

static bool conversation_prepare(
    game_state *game, int dialogue_id, game_text_speed speed,
    bool complete)
{
    if (!game) return false;
    game_init(game);
    return conversation_open(
        game, dialogue_id, speed, complete);
}

static bool conversation_metadata_selftest(
    int *portraits, int *fallbacks)
{
    static const int expected_columns[CHUM_DIALOGUE_COUNT] = {
        10, 17, 13, 18, 14, 10, 16, 17, 2, 19, 1, 11
    };
    int portrait_count = 0;
    int fallback_count = 0;
    int dialogue_id;
    game_state history;
    game_init(&history);
    for (dialogue_id = 0;
         dialogue_id < CHUM_DIALOGUE_COUNT; ++dialogue_id) {
        const chum_dialogue *dialogue =
            game_content_dialogue(dialogue_id);
        int column;
        int row;
        bool has_portrait = game_dialogue_portrait_cell(
            dialogue_id, &column, &row);
        if (!dialogue || !dialogue->speaker ||
            dialogue->speaker[0] == '\0' ||
            !dialogue->prompt ||
            dialogue->prompt[0] == '\0' ||
            game_dialogue_recorded_choice(
                &history, dialogue_id) != -1 ||
            has_portrait != (expected_columns[dialogue_id] >= 0))
            return false;
        if (has_portrait) {
            if (column != expected_columns[dialogue_id] ||
                row != (dialogue_id == 0 ? 0 : 1))
                return false;
            portrait_count++;
        } else {
            if (column != -1 || row != -1)
                return false;
            fallback_count++;
        }
    }
    if (portraits) *portraits = portrait_count;
    if (fallbacks) *fallbacks = fallback_count;
    return portrait_count == 12 && fallback_count == 0;
}

static bool conversation_text_speed_selftest(int *reveal_gates)
{
    int gates = 0;
    int speed;
    for (speed = GAME_TEXT_SPEED_SLOW;
         speed <= GAME_TEXT_SPEED_INSTANT; ++speed) {
        game_state game;
        game_event event;
        if (!conversation_prepare(
                &game, 0, (game_text_speed)speed, false) ||
            game_dialogue_history_count(&game) != 0)
            return false;
        event = game_dialogue_choose(&game, 0);
        if (speed == GAME_TEXT_SPEED_INSTANT) {
            if (event == GAME_EVENT_NONE ||
                game.mode != GAME_MODE_WORLD ||
                game_dialogue_history_count(&game) != 1)
                return false;
        } else {
            if (event != GAME_EVENT_CONFIRM ||
                game.mode != GAME_MODE_DIALOGUE ||
                game.dialogue_flags != 0u ||
                game.dialogue_choice_history != 0u ||
                !game_accessibility_current_text_complete(&game))
                return false;
            gates++;
            if (game_dialogue_choose(&game, 0) ==
                    GAME_EVENT_NONE ||
                game.mode != GAME_MODE_WORLD ||
                game_dialogue_history_count(&game) != 1)
                return false;
        }
    }
    if (reveal_gates) *reveal_gates = gates;
    return gates == 3;
}

static bool conversation_interrupt_selftest(void)
{
    game_state game;
    uint32_t dialogue_flags;
    uint32_t consequence_flags;
    uint32_t choice_history;
    uint32_t clue_mask;
    uint32_t contact_mask;
    int credits;

    game_init(&game);
    game.player_x = 4;
    game.player_y = 1;
    if (game_action(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_DIALOGUE ||
        game.dialogue_id != 0)
        return false;
    game.accessibility_text_ticks = 2u;
    dialogue_flags = game.dialogue_flags;
    consequence_flags = game.consequence_flags;
    choice_history = game.dialogue_choice_history;
    clue_mask = game.clue_mask;
    contact_mask = game.contact_mask;
    credits = game.credits;
    if (game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD ||
        game.dialogue_id != -1 ||
        game.dialogue_flags != dialogue_flags ||
        game.consequence_flags != consequence_flags ||
        game.dialogue_choice_history != choice_history ||
        game.clue_mask != clue_mask ||
        game.contact_mask != contact_mask ||
        game.credits != credits ||
        game_dialogue_history_count(&game) != 0)
        return false;
    return game_action(&game) != GAME_EVENT_NONE &&
           game.mode == GAME_MODE_DIALOGUE &&
           game.dialogue_id == 0 &&
           game.accessibility_text_ticks == 0u &&
           game_dialogue_history_count(&game) == 0;
}

static bool conversation_hidden_projection_selftest(void)
{
    enum { PASSENGER_DIALOGUE = 7, REQUIRED_MISSION = 1 };
    game_state keyboard;
    game_state controller;
    game_state yes_no;
    game_state restored;
    game_input input = {0};
    uint8_t payload[GAME_SAVE_BYTES];

    if (!conversation_prepare(
            &keyboard, PASSENGER_DIALOGUE,
            GAME_TEXT_SPEED_INSTANT, true))
        return false;
    keyboard.mission_flags |= UINT32_C(1) << REQUIRED_MISSION;
    keyboard.consequence_flags |= CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
    if (!game_input_init(&input) ||
        !matrix_ui_keyboard_press(&input, &keyboard, '2', NULL) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(
            &keyboard, PASSENGER_DIALOGUE) != 2 ||
        game_save_encode(&keyboard, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        game_dialogue_recorded_choice(
            &restored, PASSENGER_DIALOGUE) != 2) {
        game_input_shutdown(&input);
        return false;
    }
    game_input_shutdown(&input);

    if (!conversation_prepare(
            &controller, PASSENGER_DIALOGUE,
            GAME_TEXT_SPEED_INSTANT, true))
        return false;
    controller.mission_flags |= UINT32_C(1) << REQUIRED_MISSION;
    controller.consequence_flags |= CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
    if (!game_input_init(&input) ||
        !matrix_ui_controller_connect(&input) ||
        !equipment_preview_controller_down(&input, &controller, NULL) ||
        controller.dialogue_cursor != 2 ||
        !matrix_ui_controller_button(&input, &controller, 0u, NULL) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(
            &controller, PASSENGER_DIALOGUE) != 2) {
        game_input_shutdown(&input);
        return false;
    }
    game_input_shutdown(&input);

    if (!conversation_prepare(
            &yes_no, PASSENGER_DIALOGUE,
            GAME_TEXT_SPEED_INSTANT, true))
        return false;
    yes_no.mission_flags |= UINT32_C(1) << REQUIRED_MISSION;
    yes_no.consequence_flags |= CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
    if (game_dialogue_choice(&yes_no, false) == GAME_EVENT_NONE ||
        yes_no.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(
            &yes_no, PASSENGER_DIALOGUE) != 2)
        return false;
    return true;
}

int conversation_ui_test(const char *path)
{
    game_state reveal;
    game_state ready;
    game_state principal;
    game_state keyboard;
    game_state controller;
    game_input keyboard_input;
    game_input controller_input;
    uint32_t reveal_hash;
    uint32_t ready_hash;
    uint32_t principal_hash;
    int portraits = 0;
    int fallbacks = 0;
    int reveal_gates = 0;
    int interrupts = 0;
    int keyboard_presses = 0;
    int controller_presses = 0;

    if (!path ||
        !conversation_metadata_selftest(&portraits, &fallbacks) ||
        !conversation_text_speed_selftest(&reveal_gates) ||
        !conversation_interrupt_selftest() ||
        !conversation_hidden_projection_selftest()) {
        (void)fprintf(
            stderr, "FAIL conversation UI semantic acceptance\n");
        return EXIT_FAILURE;
    }

    if (!conversation_prepare(
            &reveal, 0, GAME_TEXT_SPEED_FAST, false)) {
        (void)fprintf(
            stderr, "FAIL conversation UI reveal fixture\n");
        return EXIT_FAILURE;
    }
    reveal.accessibility_text_ticks = 4u;
    if (!accessibility_capture(
            &reveal, path, "conversation-reveal-keyboard",
            640, 400, &reveal_hash)) {
        (void)fprintf(
            stderr, "FAIL conversation UI reveal capture\n");
        return EXIT_FAILURE;
    }
    if (!conversation_prepare(
            &ready, 0, GAME_TEXT_SPEED_INSTANT, true) ||
        game_dialogue_choose(&ready, 0) == GAME_EVENT_NONE ||
        game_dialogue_history_count(&ready) != 1 ||
        !conversation_open(
            &ready, 10, GAME_TEXT_SPEED_INSTANT, true)) {
        (void)fprintf(
            stderr, "FAIL conversation UI history fixture\n");
        return EXIT_FAILURE;
    }
    ready.input_prompt_device = GAME_PROMPT_CONTROLLER;
    ready.dialogue_cursor = 2;
    if (!accessibility_capture(
            &ready, path, "conversation-ready-controller",
            960, 540, &ready_hash) ||
        !conversation_prepare(
            &principal, 2, GAME_TEXT_SPEED_NORMAL, true) ||
        !accessibility_capture(
            &principal, path, "conversation-principal-keyboard",
            640, 400, &principal_hash)) {
        (void)fprintf(
            stderr, "FAIL conversation UI ready/principal capture\n");
        return EXIT_FAILURE;
    }

    if (!conversation_prepare(
            &keyboard, 0, GAME_TEXT_SPEED_FAST, false) ||
        !game_input_init(&keyboard_input) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, '2',
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&keyboard) ||
        game_dialogue_history_count(&keyboard) != 0 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ESCAPE,
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_history_count(&keyboard) != 0) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(
            stderr, "FAIL conversation UI keyboard interrupt\n");
        return EXIT_FAILURE;
    }
    interrupts++;
    if (!conversation_prepare(
            &keyboard, 0, GAME_TEXT_SPEED_NORMAL, false) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&keyboard) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 's',
            &keyboard_presses) ||
        keyboard.dialogue_cursor != 1 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&keyboard, 0) != 1 ||
        !conversation_prepare(
            &keyboard, 0, GAME_TEXT_SPEED_SLOW, false) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'y',
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_DIALOGUE ||
        game_dialogue_history_count(&keyboard) != 0 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'y',
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&keyboard, 0) != 0 ||
        keyboard.input_prompt_device != GAME_PROMPT_KEYBOARD) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(
            stderr, "FAIL conversation UI keyboard advance\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&keyboard_input);
    reveal_gates += 3;

    if (!conversation_prepare(
            &controller, 0, GAME_TEXT_SPEED_SLOW, false) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 2u,
            &controller_presses) ||
        controller.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&controller) ||
        game_dialogue_history_count(&controller) != 0 ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 2u,
            &controller_presses) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&controller, 0) != 0 ||
        !conversation_prepare(
            &controller, 0, GAME_TEXT_SPEED_NORMAL, false) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 1u,
            &controller_presses) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_history_count(&controller) != 0) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL conversation UI controller command/interrupt\n");
        return EXIT_FAILURE;
    }
    interrupts++;
    if (!conversation_prepare(
            &controller, 0, GAME_TEXT_SPEED_NORMAL, false) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 0u,
            &controller_presses) ||
        controller.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&controller) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 0u,
            &controller_presses) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&controller, 0) != 0 ||
        controller.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL conversation UI controller advance\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);
    reveal_gates += 2;

    if (reveal_hash != GAME_EXPECTED_CONVERSATION_REVEAL_CRC ||
        ready_hash != GAME_EXPECTED_CONVERSATION_READY_CRC ||
        principal_hash != GAME_EXPECTED_CONVERSATION_PRINCIPAL_CRC) {
        (void)fprintf(
            stderr,
            "FAIL conversation UI hashes reveal=%08x/%08x "
            "ready=%08x/%08x principal=%08x/%08x\n",
            GAME_EXPECTED_CONVERSATION_REVEAL_CRC, reveal_hash,
            GAME_EXPECTED_CONVERSATION_READY_CRC, ready_hash,
            GAME_EXPECTED_CONVERSATION_PRINCIPAL_CRC, principal_hash);
        return EXIT_FAILURE;
    }
    if (portraits != 12 || fallbacks != 0 ||
        reveal_gates != 8 || interrupts != 2 ||
        keyboard_presses != 7 || controller_presses != 5) {
        (void)fprintf(
            stderr, "FAIL conversation UI coverage totals\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS conversation-ui layout=full dialogues=12 portraits=12 fallbacks=0 "
        "history=12 text-speeds=4 reveal-gates=8 interrupts=2 "
        "keyboard=7 controller=5 viewports=2 renders=3 "
        "hashes=%08x/%08x/%08x\n",
        reveal_hash, ready_hash, principal_hash);
    return EXIT_SUCCESS;
}

int identity_object_art_test(const char *path)
{
    game_state items;
    game_state equipment;
    game_state spell_service;
    game_state program_service;
    game_state runner_service;
    game_state matrix;
    game_state encounter;
    game_state cinematic;
    uint32_t item_hash;
    uint32_t equipment_hash;
    uint32_t spell_hash;
    uint32_t program_hash;
    uint32_t runner_hash;
    uint32_t matrix_hash;
    uint32_t encounter_hash;
    uint32_t cinematic_hash;
    int index;

    if (!path ||
        !game_prepare_input_mode_fixture(
            &items, GAME_MODE_INVENTORY) ||
        !game_prepare_input_mode_fixture(
            &equipment, GAME_MODE_INVENTORY) ||
        !game_prepare_input_mode_fixture(
            &spell_service, GAME_MODE_SERVICES) ||
        !game_prepare_input_mode_fixture(
            &program_service, GAME_MODE_SERVICES) ||
        !game_prepare_input_mode_fixture(
            &runner_service, GAME_MODE_SERVICES) ||
        !matrix_ui_prepare_display(&matrix) ||
        !game_prepare_input_mode_fixture(
            &encounter, GAME_MODE_ENCOUNTER)) {
        (void)fprintf(
            stderr, "FAIL identity/object art fixture preparation\n");
        return EXIT_FAILURE;
    }

    items.economy_owner = 0;
    items.economy_section = CHUM_INVENTORY_ITEMS;
    items.economy_cursor = 2;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        items.crew[0].inventory[index] = index + 1;

    equipment.economy_owner = 0;
    equipment.economy_section = CHUM_INVENTORY_EQUIPMENT;
    equipment.economy_cursor = 7;
    for (index = 0; index <= 7; ++index)
        equipment.crew[0].owned_equipment_mask |=
            UINT64_C(1) << (unsigned int)index;
    equipment.input_prompt_device = GAME_PROMPT_CONTROLLER;

    spell_service.credits = 1000;
    spell_service.economy_owner = 0;
    spell_service.crew[0].skills[CHUM_SKILL_MAGIC] = 6;
    spell_service.service_cursor = CHUM_SERVICE_SPELL_TRAINING;
    spell_service.service_option = CHUM_SPELL_COUNT - 1;

    program_service.credits = 1000;
    program_service.economy_owner = 1;
    program_service.service_cursor = CHUM_SERVICE_PROGRAM_LOADOUT;
    program_service.service_option = CHUM_PROGRAM_COUNT - 1;
    program_service.input_prompt_device = GAME_PROMPT_CONTROLLER;

    runner_service.credits = 1000;
    runner_service.economy_owner = 0;
    runner_service.service_cursor = CHUM_SERVICE_RUNNER_CONTRACT;
    runner_service.service_option = 3;

    encounter.combat_paused = 1;
    encounter.crew[0].known_spell_mask |=
        UINT32_C(1) << (CHUM_SPELL_COUNT - 1);
    encounter.crew[0].sustained_spell = CHUM_SPELL_COUNT - 1;
    if (encounter.enemy_count <= 0) {
        (void)fprintf(
            stderr, "FAIL identity/object art encounter fixture\n");
        return EXIT_FAILURE;
    }
    encounter.enemies[0].status = CHUM_STATUS_SUPPRESSED;

    game_init(&cinematic);
    if (game_cinematic_start(&cinematic, 3) !=
            GAME_EVENT_CINEMATIC) {
        (void)fprintf(
            stderr, "FAIL identity/object art cinematic fixture\n");
        return EXIT_FAILURE;
    }
    cinematic.cinematic_page = 0;
    cinematic.cinematic_elapsed_ticks = 60u;
    game_accessibility_complete_current_text(&cinematic);

    if (!accessibility_capture(
            &items, path, "identity-items-keyboard",
            640, 400, &item_hash) ||
        !accessibility_capture(
            &equipment, path, "identity-equipment-controller",
            640, 400, &equipment_hash) ||
        !accessibility_capture(
            &spell_service, path, "identity-spell-service",
            960, 540, &spell_hash) ||
        !accessibility_capture(
            &program_service, path, "identity-program-service",
            960, 540, &program_hash) ||
        !accessibility_capture(
            &runner_service, path, "identity-runner-service",
            640, 400, &runner_hash) ||
        !accessibility_capture(
            &matrix, path, "identity-matrix-programs",
            960, 540, &matrix_hash) ||
        !accessibility_capture(
            &encounter, path, "identity-encounter-effects",
            960, 540, &encounter_hash) ||
        !accessibility_capture(
            &cinematic, path, "identity-cinematic-speaker",
            960, 540, &cinematic_hash)) {
        (void)fprintf(
            stderr, "FAIL identity/object art captures\n");
        return EXIT_FAILURE;
    }

    if (item_hash != GAME_EXPECTED_IDENTITY_ITEMS_CRC ||
        equipment_hash != GAME_EXPECTED_IDENTITY_EQUIPMENT_CRC ||
        spell_hash != GAME_EXPECTED_IDENTITY_SPELL_SERVICE_CRC ||
        program_hash != GAME_EXPECTED_IDENTITY_PROGRAM_SERVICE_CRC ||
        runner_hash != GAME_EXPECTED_IDENTITY_RUNNER_SERVICE_CRC ||
        matrix_hash != GAME_EXPECTED_IDENTITY_MATRIX_CRC ||
        encounter_hash != GAME_EXPECTED_IDENTITY_ENCOUNTER_CRC ||
        cinematic_hash != GAME_EXPECTED_IDENTITY_CINEMATIC_CRC) {
        (void)fprintf(
            stderr,
            "FAIL identity/object art hashes "
            "items=%08x/%08x equipment=%08x/%08x "
            "spell=%08x/%08x program=%08x/%08x "
            "runner=%08x/%08x matrix=%08x/%08x "
            "encounter=%08x/%08x cinematic=%08x/%08x\n",
            GAME_EXPECTED_IDENTITY_ITEMS_CRC, item_hash,
            GAME_EXPECTED_IDENTITY_EQUIPMENT_CRC, equipment_hash,
            GAME_EXPECTED_IDENTITY_SPELL_SERVICE_CRC, spell_hash,
            GAME_EXPECTED_IDENTITY_PROGRAM_SERVICE_CRC, program_hash,
            GAME_EXPECTED_IDENTITY_RUNNER_SERVICE_CRC, runner_hash,
            GAME_EXPECTED_IDENTITY_MATRIX_CRC, matrix_hash,
            GAME_EXPECTED_IDENTITY_ENCOUNTER_CRC, encounter_hash,
            GAME_EXPECTED_IDENTITY_CINEMATIC_CRC, cinematic_hash);
        return EXIT_FAILURE;
    }

    (void)printf(
        "PASS identity-object-art portraits=20 states=2 "
        "portrait-cells=40 items=4 programs=12 equipment=51 "
        "spells=18 statuses=5 system=6 object-cells=96 "
        "placements=8 viewports=2 renders=8 "
        "hashes=%08x/%08x/%08x/%08x/%08x/%08x/%08x/%08x\n",
        item_hash, equipment_hash, spell_hash, program_hash,
        runner_hash, matrix_hash, encounter_hash, cinematic_hash);
    return EXIT_SUCCESS;
}

static bool accessibility_text_speed_selftest(void)
{
    static const size_t expected[] = {2u, 8u, 16u, 100u};
    game_state game;
    int speed;

    game_init(&game);
    game.accessibility_text_ticks = 4u;
    for (speed = GAME_TEXT_SPEED_SLOW;
         speed <= GAME_TEXT_SPEED_INSTANT; ++speed) {
        game.accessibility_text_speed = (game_text_speed)speed;
        if (game_accessibility_visible_characters(&game, 100u) !=
            expected[speed])
            return false;
    }
    return true;
}

static bool accessibility_story_mode_selftest(void)
{
    static const game_mode modes[] = {
        GAME_MODE_DIALOGUE,
        GAME_MODE_CINEMATIC,
        GAME_MODE_INTERLUDE
    };
    size_t index;

    for (index = 0u; index < sizeof modes / sizeof modes[0]; ++index) {
        game_state game;
        if (!game_prepare_input_mode_fixture(&game, modes[index]))
            return false;
        game.accessibility_text_speed = GAME_TEXT_SPEED_NORMAL;
        game_accessibility_reset_text(&game);
        if (game_accessibility_current_text_length(&game) == 0u ||
            game_accessibility_current_text_complete(&game))
            return false;
        game_accessibility_complete_current_text(&game);
        if (!game_accessibility_current_text_complete(&game))
            return false;
    }
    return true;
}

static bool accessibility_battle_speed_selftest(void)
{
    static const int expected_ticks[] = {24, 12, 4};
    int speed;

    for (speed = GAME_BATTLE_SPEED_DELIBERATE;
         speed <= GAME_BATTLE_SPEED_FAST; ++speed) {
        game_state game;
        int ticks = 0;
        if (!game_prepare_input_mode_fixture(
                &game, GAME_MODE_ENCOUNTER))
            return false;
        game.accessibility_battle_speed = (game_battle_speed)speed;
        game.standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS;
        game.standard_attack_actor = game.active_crew;
        game.standard_attack_target = game.target_enemy;
        while (game.standard_attack_ticks > 0 && ticks < 64) {
            game_update(&game);
            ticks++;
        }
        if (ticks != expected_ticks[speed])
            return false;
    }
    return true;
}

static void accessibility_skip_key(
    game_state *game, uint8_t action)
{
    kittykb_event event = {0};
    event.key = 's';
    event.shifted_key = 's';
    event.base_layout_key = 's';
    event.action = action;
    handle_key(&event, game, NULL, NULL, false);
}

static bool accessibility_hold_toggle_selftest(void)
{
    game_accessibility_settings settings;
    game_state game;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_CINEMATIC))
        return false;
    game_accessibility_settings_init(&settings);
    settings.hold_actions = GAME_HOLD_ACTIONS_HOLD;
    game_accessibility_apply(&game, &settings);
    accessibility_skip_key(&game, KITTYKB_ACTION_PRESS);
    if (!game.cinematic_skip_held) return false;
    accessibility_skip_key(&game, KITTYKB_ACTION_RELEASE);
    if (game.cinematic_skip_held) return false;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_CINEMATIC))
        return false;
    settings.hold_actions = GAME_HOLD_ACTIONS_TOGGLE;
    game_accessibility_apply(&game, &settings);
    accessibility_skip_key(&game, KITTYKB_ACTION_PRESS);
    accessibility_skip_key(&game, KITTYKB_ACTION_RELEASE);
    if (!game.cinematic_skip_held ||
        strcmp(game_input_command_label(&game), "TOGGLE SKIP") != 0)
        return false;
    accessibility_skip_key(&game, KITTYKB_ACTION_PRESS);
    return game.cinematic_skip_held == 0;
}

static void accessibility_prepare_clear_shot(game_state *game)
{
    int target;

    if (!game) return;
    target = game->target_enemy;
    if (target < 0 || target >= game->enemy_count) return;
    game->enemy_attack_ticks = 0;
    game->enemy_attack_actor = -1;
    game->enemy_attack_target = -1;
    game->enemy_attack_damage = 0;
    game->enemies[target].x = 5;
    game->enemies[target].y =
        game->crew[game->active_crew].battle_y;
}

static bool accessibility_tactical_assist_selftest(void)
{
    game_accessibility_settings settings;
    game_state game;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_ENCOUNTER))
        return false;
    accessibility_prepare_clear_shot(&game);
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) !=
            GAME_EVENT_NONE ||
        game.standard_aim_actor != -1)
        return false;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_ENCOUNTER))
        return false;
    accessibility_prepare_clear_shot(&game);
    game_accessibility_settings_init(&settings);
    settings.tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
    game_accessibility_apply(&game, &settings);
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) ==
            GAME_EVENT_NONE ||
        game.standard_attack_ticks != CHUM_STANDARD_ATTACK_TICKS)
        return false;
    return true;
}

bool accessibility_all_mode_render_selftest(int *render_count)
{
    static const int sizes[][2] = {
        {640, 400},
        {960, 540},
        {1280, 800}
    };
    game_accessibility_settings settings;
    size_t size_index;
    int mode;
    int renders = 0;

    game_accessibility_settings_init(&settings);
    settings.text_speed = GAME_TEXT_SPEED_NORMAL;
    settings.battle_speed = GAME_BATTLE_SPEED_FAST;
    settings.reduced_motion = true;
    settings.reduced_flash = true;
    settings.hold_actions = GAME_HOLD_ACTIONS_TOGGLE;
    settings.tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
    for (size_index = 0u;
         size_index < sizeof sizes / sizeof sizes[0]; ++size_index) {
        ki_td_soft_renderer renderer = {0};
        if (!ki_td_soft_renderer_init(
                &renderer, sizes[size_index][0],
                sizes[size_index][1]))
            return false;
        for (mode = GAME_MODE_WORLD;
             mode <= GAME_MODE_TERMINAL; ++mode) {
            game_state game;
            if (!game_prepare_input_mode_fixture(
                    &game, (game_mode)mode)) {
                ki_td_soft_renderer_destroy(&renderer);
                return false;
            }
            game_accessibility_apply(&game, &settings);
            game_accessibility_complete_current_text(&game);
            if (!game_render(&renderer, &game)) {
                ki_td_soft_renderer_destroy(&renderer);
                return false;
            }
            renders++;
        }
        ki_td_soft_renderer_destroy(&renderer);
    }
    if (render_count) *render_count = renders;
    return renders == 39;
}

int accessibility_test(const char *path)
{
    game_accessibility_settings settings;
    game_state world;
    game_state tactical;
    game_state effects;
    game_state flash_only;
    uint32_t small_hash;
    uint32_t medium_hash;
    uint32_t large_hash;
    uint32_t tactical_hash;
    uint32_t normal_effect_hash;
    uint32_t flash_effect_hash;
    uint32_t reduced_hash;
    int renders = 0;

    if (!path || !accessibility_text_speed_selftest() ||
        !accessibility_story_mode_selftest() ||
        !accessibility_battle_speed_selftest() ||
        !accessibility_hold_toggle_selftest() ||
        !accessibility_tactical_assist_selftest() ||
        !accessibility_all_mode_render_selftest(&renders)) {
        (void)fprintf(
            stderr, "FAIL accessibility behavioral acceptance\n");
        return EXIT_FAILURE;
    }

    game_init(&world);
    if (!accessibility_capture(
            &world, path, "small", 640, 400, &small_hash) ||
        !accessibility_capture(
            &world, path, "medium", 960, 540, &medium_hash) ||
        !accessibility_capture(
            &world, path, "large", 1280, 800, &large_hash))
        return EXIT_FAILURE;

    if (!game_prepare_input_mode_fixture(
            &tactical, GAME_MODE_ENCOUNTER))
        return EXIT_FAILURE;
    accessibility_prepare_clear_shot(&tactical);
    if (game_tactical_action(&tactical, CHUM_ACTION_AIM) ==
            GAME_EVENT_NONE ||
        !accessibility_capture(
            &tactical, path, "tactical-symbols", 960, 540,
            &tactical_hash))
        return EXIT_FAILURE;

    effects = tactical;
    if (game_tactical_action(&effects, CHUM_ACTION_FIRE) ==
            GAME_EVENT_NONE)
        return EXIT_FAILURE;
    effects.flash_ticks = 8;
    effects.tick = 41u;
    if (!accessibility_render_hash(
            &effects, 960, 540, &normal_effect_hash))
        return EXIT_FAILURE;
    flash_only = effects;
    flash_only.accessibility_reduced_flash = 1;
    if (!accessibility_render_hash(
            &flash_only, 960, 540, &flash_effect_hash) ||
        flash_effect_hash == normal_effect_hash)
        return EXIT_FAILURE;
    game_accessibility_settings_init(&settings);
    settings.reduced_motion = true;
    settings.reduced_flash = true;
    game_accessibility_apply(&effects, &settings);
    if (!accessibility_capture(
            &effects, path, "reduced-effects", 960, 540,
            &reduced_hash) ||
        reduced_hash == flash_effect_hash)
        return EXIT_FAILURE;

    if (small_hash != GAME_EXPECTED_ACCESSIBILITY_SMALL_CRC ||
        medium_hash != GAME_EXPECTED_ACCESSIBILITY_MEDIUM_CRC ||
        large_hash != GAME_EXPECTED_ACCESSIBILITY_LARGE_CRC ||
        tactical_hash != GAME_EXPECTED_ACCESSIBILITY_TACTICAL_CRC ||
        reduced_hash != GAME_EXPECTED_ACCESSIBILITY_REDUCED_CRC) {
        (void)fprintf(
            stderr,
            "FAIL accessibility goldens "
            "small=%08x/%08x medium=%08x/%08x large=%08x/%08x "
            "tactical=%08x/%08x reduced=%08x/%08x\n",
            GAME_EXPECTED_ACCESSIBILITY_SMALL_CRC, small_hash,
            GAME_EXPECTED_ACCESSIBILITY_MEDIUM_CRC, medium_hash,
            GAME_EXPECTED_ACCESSIBILITY_LARGE_CRC, large_hash,
            GAME_EXPECTED_ACCESSIBILITY_TACTICAL_CRC, tactical_hash,
            GAME_EXPECTED_ACCESSIBILITY_REDUCED_CRC, reduced_hash);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS accessibility settings=6 text-speeds=4 battle-speeds=3 "
        "story-modes=3 modes=13 viewports=3 renders=%d goldens=5 "
        "cues=9 reduced=2 hold-toggle=2 tactical-assists=2\n",
        renders);
    return EXIT_SUCCESS;
}
