/*
 * Save boundary, mixed-mode soak, archetype route, advancement,
 * character sheet, equipment preview, world topology, and area action
 * selftests.
 */

#include "game_internal.h"

static void normalize_save_boundary_transients(game_state *game)
{
    int index;
    if (!game) return;
    game->movement_held = 0;
    game->walk_ticks = 0u;
    game->walk_phase = 0u;
    game->standard_attack_ticks = 0;
    game->standard_attack_actor = -1;
    game->standard_attack_target = -1;
    game->enemy_attack_ticks = 0;
    game->enemy_attack_actor = -1;
    game->enemy_attack_target = -1;
    game->enemy_attack_damage = 0;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    clear_special_feedback(game);
    game->cinematic_skip_held = 0;
    game->cinematic_skip_ticks = 0;
    game->accessibility_text_speed = GAME_TEXT_SPEED_INSTANT;
    game->accessibility_battle_speed = GAME_BATTLE_SPEED_NORMAL;
    game->accessibility_reduced_flash = 0;
    game->accessibility_hold_actions = GAME_HOLD_ACTIONS_HOLD;
    game->accessibility_tactical_assist =
        GAME_TACTICAL_ASSIST_PREVIEW;
    game->accessibility_text_ticks = 0u;
    game->input_prompt_device = GAME_PROMPT_KEYBOARD;
    game->input_command_cursor = 0;
    game->matrix_map_visible = 0;
    clear_encounter_offsets(game);
    if (game->mode == GAME_MODE_ENCOUNTER &&
        game->active_crew >= 0 &&
        game->active_crew < CHUM_CREW_COUNT) {
        int active = game->active_crew;
        game->encounter_crew_offset_x[active] =
            game_player_world_position_x(game) -
            encounter_actor_position(
                game->crew[active].battle_x, 0);
        game->encounter_crew_offset_y[active] =
            game_player_world_position_y(game) -
            encounter_actor_position(
                game->crew[active].battle_y, 0);
        sync_player_to_active_encounter(game);
    }
    game->quit = false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        int runner_id = game->crew_runner_ids[index];
        if (runner_id >= 0 &&
            runner_id < CHUM_RECRUITABLE_RUNNER_COUNT)
            game->runner_roster[runner_id] = game->crew[index];
    }
    (void)memset(game->message, 0, sizeof game->message);
    set_message(
        game,
        "Version-17 authored-world encounter positions restored.");
}

static bool fail_save_boundary(char *error, size_t error_size,
                               const char *family, int boundary,
                               const char *reason)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s boundary %d: %s",
            family, boundary, reason);
    return false;
}

static bool save_boundary_round_trip(const game_state *source,
                                     game_mode expected_mode,
                                     const char *family, int boundary,
                                     char *error, size_t error_size)
{
    game_state expected;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    if (!source || !game_validate(source, NULL, 0u))
        return fail_save_boundary(
            error, error_size, family, boundary,
            "source state is invalid");
    if (game_save_encode(source, first) != GAME_SAVE_BYTES)
        return fail_save_boundary(
            error, error_size, family, boundary,
            "source state did not encode");
    if (!game_save_decode(&restored, first, sizeof first) ||
        !game_validate(&restored, NULL, 0u))
        return fail_save_boundary(
            error, error_size, family, boundary,
            "encoded state did not restore");
    if (restored.mode != expected_mode)
        return fail_save_boundary(
            error, error_size, family, boundary,
            "restored mode differs");
    if (game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_save_boundary(
            error, error_size, family, boundary,
            "canonical payload differs after restore");
    (void)memset(&expected, 0, sizeof expected);
    expected = *source;
    normalize_save_boundary_transients(&expected);
    if (memcmp(&expected, &restored, sizeof expected) != 0) {
        const uint8_t *expected_bytes = (const uint8_t *)&expected;
        const uint8_t *restored_bytes = (const uint8_t *)&restored;
        char reason[96];
        size_t difference = 0u;
        while (difference < sizeof expected &&
               expected_bytes[difference] == restored_bytes[difference])
            difference++;
        (void)snprintf(
            reason, sizeof reason,
            "durable state differs at byte %zu", difference);
        return fail_save_boundary(
            error, error_size, family, boundary,
            reason);
    }
    return true;
}

static void stamp_save_boundary_state(game_state *game)
{
    if (!game) return;
    game->credits = 314;
    game->reputation = 3;
    game->steps = 42u;
    game->tick = 77u;
    game->rng = UINT32_C(0x13579bdf);
    game->campaign_hour = 19;
    game->mission_flags |= UINT32_C(1);
    game->consequence_flags |= UINT32_C(1);
    game->contact_mask |= UINT32_C(1) << 1u;
    game->clue_mask |= UINT32_C(1);
    game->map_mask |= UINT32_C(1) << 1u;
    game->key_item_mask |= UINT32_C(1);
    game->inventory[1] = 1;
    game->stash_ammo[0]++;
    game->crew[0].loyalty = 6;
    game->crew[0].edge =
        maximum_int(0, game->crew[0].max_edge - 1);
    game->faction_reputation[0] = 1;
    game->contact_reputation[0] = 2;
    game->contract_serial = 17u;
    game->trace = 17;
    game->matrix_trace_stage = CHUM_TRACE_ACQUIRING;
    game->matrix_trace_consequence = 1;
    game->matrix_mapped_low |= UINT32_C(1);
    game->cinematic_reduced_motion = 1;
    game->facility_area = game->area_id;
    game->facility_alert = CHUM_ALERT_SUSPICIOUS;
    game->facility_awareness = 35;
    game->facility_noise = 7;
    game->stealth_mode = 1;
    game->facility_door_open = 1;
    game->crew_posture[1] = CHUM_POSTURE_AGGRESSIVE;
}

static bool prepare_save_boundary_mode(game_state *game, game_mode mode)
{
    const chum_vendor *vendor;
    if (!game) return false;
    game_init(game);
    switch (mode) {
    case GAME_MODE_WORLD:
        return true;
    case GAME_MODE_ENCOUNTER:
        return game_begin_encounter(game) == GAME_EVENT_ENCOUNTER;
    case GAME_MODE_MATRIX:
        return matrix_test_enter(game);
    case GAME_MODE_DIALOGUE:
        return prepare_dialogue_test_fixture(
            game, 0, false, false, false);
    case GAME_MODE_CINEMATIC:
        return game_cinematic_start(game, 0) == GAME_EVENT_CINEMATIC;
    case GAME_MODE_JOURNAL:
        game->cinematic_seen_mask |= cinematic_bit(0);
        return game_open_journal(game) == GAME_EVENT_CONFIRM &&
               game->mode == GAME_MODE_JOURNAL;
    case GAME_MODE_INTERLUDE:
        return start_interlude(game, 0) == GAME_EVENT_CONFIRM;
    case GAME_MODE_NEW_GAME:
        game_begin_new_game(game);
        return game->mode == GAME_MODE_NEW_GAME;
    case GAME_MODE_CHARACTER:
        return game_open_character(game) == GAME_EVENT_CONFIRM;
    case GAME_MODE_INVENTORY:
        return game_open_inventory(game) == GAME_EVENT_CONFIRM;
    case GAME_MODE_VENDOR:
        vendor = game_content_vendor(0);
        if (!vendor) return false;
        game->mission_stage = vendor->unlock_stage;
        game->map_mask |=
            UINT32_C(1) << (unsigned int)vendor->area_id;
        return economy_place_at_contact(game, vendor->area_id) &&
               game_open_vendor(game) == GAME_EVENT_CONFIRM &&
               game->mode == GAME_MODE_VENDOR;
    case GAME_MODE_SERVICES:
        return game_open_services(game) == GAME_EVENT_CONFIRM;
    case GAME_MODE_TERMINAL:
        return game_open_terminal(game) == GAME_EVENT_CONFIRM;
    }
    return false;
}

bool game_prepare_input_mode_fixture(game_state *game, game_mode mode)
{
    return mode >= GAME_MODE_WORLD && mode <= GAME_MODE_TERMINAL &&
           prepare_save_boundary_mode(game, mode);
}

static bool fail_mixed_mode_soak(
    char *error, size_t error_size, uint32_t quarter,
    const char *step, const game_state *game)
{
    if (error && error_size > 0u)
        (void)snprintf(
            error, error_size,
            "mixed-mode soak quarter=%u failed at %s "
            "(mode=%d tick=%u hour=%d): %.48s",
            (unsigned int)quarter, step ? step : "unknown",
            game ? (int)game->mode : -1,
            game ? (unsigned int)game->tick : 0u,
            game ? game->campaign_hour : -1,
            game ? game->message : "missing game");
    return false;
}

bool game_mixed_mode_soak_init(
    game_state *game, chum_mixed_mode_soak_report *report,
    char *error, size_t error_size)
{
    uint32_t mode;

    if (!game || !report)
        return fail_mixed_mode_soak(
            error, error_size, 0u, "initial arguments", game);
    (void)memset(report, 0, sizeof *report);
    game_init(game);
    for (mode = (uint32_t)GAME_MODE_WORLD;
         mode <= (uint32_t)GAME_MODE_TERMINAL; ++mode) {
        game_state probe = {0};
        uint32_t update;

        if (!game_prepare_input_mode_fixture(
                &probe, (game_mode)mode))
            return fail_mixed_mode_soak(
                error, error_size, 0u,
                "boundary setup", &probe);
        if (probe.mode == GAME_MODE_ENCOUNTER)
            probe.combat_paused = 1;
        for (update = 0u;
             update < GAME_MIXED_SOAK_BOUNDARY_UPDATES;
             ++update) {
            char detail[96] = {0};

            game_update(&probe);
            if (!game_validate(&probe, detail, sizeof detail)) {
                if (error && error_size > 0u)
                    (void)snprintf(
                        error, error_size,
                        "mixed-mode boundary mode=%u update=%u: %.80s",
                        (unsigned int)mode,
                        (unsigned int)(update + UINT32_C(1)),
                        detail);
                return false;
            }
            report->boundary_updates++;
        }
        if (!save_boundary_round_trip(
                &probe, (game_mode)mode,
                "mixed-mode boundary", (int)mode,
                error, error_size))
            return false;
        report->boundary_modes++;
        report->boundary_roundtrips++;
    }
    game->map_mask |= UINT32_C(1) << 1u;
    if (!travel_to_area(game, 1))
        return fail_mixed_mode_soak(
            error, error_size, 0u,
            "campaign staging", game);
    report->phase_mask |=
        UINT32_C(1) <<
        (unsigned int)game_campaign_phase_for(game);
    if (!game_validate(game, error, error_size))
        return fail_mixed_mode_soak(
            error, error_size, 0u,
            "initial state validation", game);
    if (error && error_size > 0u) error[0] = '\0';
    return true;
}

bool game_mixed_mode_soak_quarter(
    game_state *game, uint32_t quarter,
    chum_mixed_mode_soak_report *report,
    char *error, size_t error_size)
{
    game_mode expected_mode = GAME_MODE_WORLD;
    uint32_t phase = quarter % UINT32_C(4);
    uint32_t update;
    int hour_before;

    if (!game || !report || quarter >= GAME_MIXED_SOAK_QUARTERS ||
        report->quarter_segments != quarter ||
        game->mode != GAME_MODE_WORLD)
        return fail_mixed_mode_soak(
            error, error_size, quarter, "quarter arguments", game);
    hour_before = game->campaign_hour;
    if (phase == UINT32_C(2)) {
        if (game_begin_encounter(game) == GAME_EVENT_NONE ||
            game->mode != GAME_MODE_ENCOUNTER)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "physical entry", game);
        game->combat_paused = 1;
        expected_mode = GAME_MODE_ENCOUNTER;
        report->physical_sessions++;
        report->mode_transitions++;
    } else if (phase == UINT32_C(3)) {
        int terminal_x;
        int terminal_y;

        if (!find_world_tile(
                game, 'T', &terminal_x, &terminal_y) ||
            !tile_walkable(game, terminal_x, terminal_y))
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "Matrix terminal placement", game);
        game->player_x = terminal_x;
        game->player_y = terminal_y;
        if (game_enter_matrix(game) != GAME_EVENT_MATRIX ||
            game->mode != GAME_MODE_MATRIX)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "Matrix entry", game);
        expected_mode = GAME_MODE_MATRIX;
        report->matrix_sessions++;
        report->mode_transitions++;
    }

    for (update = 0u;
         update < GAME_MIXED_SOAK_QUARTER_UPDATES;
         ++update) {
        if (game->mode != expected_mode)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "unexpected mode transition", game);
        game_update(game);
        if (expected_mode == GAME_MODE_WORLD)
            report->world_updates++;
        else if (expected_mode == GAME_MODE_ENCOUNTER)
            report->encounter_updates++;
        else
            report->matrix_updates++;
        report->updates++;
        if (report->updates % GAME_MIXED_SOAK_UPDATE_HZ == 0u) {
            char detail[96] = {0};

            if (!game_validate(game, detail, sizeof detail)) {
                if (error && error_size > 0u)
                    (void)snprintf(
                        error, error_size,
                        "mixed-mode soak quarter=%u sample=%u: %.80s",
                        (unsigned int)quarter,
                        (unsigned int)(
                            report->updates /
                            GAME_MIXED_SOAK_UPDATE_HZ),
                        detail);
                return false;
            }
            report->invariant_samples++;
        }
    }

    if (phase == UINT32_C(2)) {
        if (escape_encounter(game) == GAME_EVENT_NONE ||
            game->mode != GAME_MODE_WORLD ||
            game->campaign_hour != hour_before + 1)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "physical recovery", game);
        report->campaign_hours++;
        report->phase_mask |=
            UINT32_C(1) <<
            (unsigned int)game_campaign_phase_for(game);
        report->mode_transitions++;
    } else if (phase == UINT32_C(3)) {
        if (game_back(game) == GAME_EVENT_NONE ||
            game->mode != GAME_MODE_WORLD ||
            game->campaign_hour != hour_before)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "Matrix disconnect", game);
        report->mode_transitions++;
    } else if (game->campaign_hour != hour_before) {
        return fail_mixed_mode_soak(
            error, error_size, quarter,
            "world clock drift", game);
    }
    report->quarter_segments++;
    report->simulated_seconds =
        report->updates / GAME_MIXED_SOAK_UPDATE_HZ;
    if (!game_validate(game, error, error_size))
        return fail_mixed_mode_soak(
            error, error_size, quarter,
            "quarter recovery validation", game);
    if (error && error_size > 0u) error[0] = '\0';
    return true;
}

bool game_save_boundary_selftest(char *error, size_t error_size,
                                 chum_save_boundary_report *report)
{
    chum_save_boundary_report result = {0};
    game_state game;
    int boundary;
    for (boundary = GAME_MODE_WORLD;
         boundary <= GAME_MODE_TERMINAL; ++boundary) {
        game_mode mode = (game_mode)boundary;
        if (!prepare_save_boundary_mode(&game, mode))
            return fail_save_boundary(
                error, error_size, "mode", boundary,
                "state setup failed");
        stamp_save_boundary_state(&game);
        game.accessibility_text_speed = GAME_TEXT_SPEED_SLOW;
        game.accessibility_battle_speed = GAME_BATTLE_SPEED_FAST;
        game.accessibility_reduced_flash = 1;
        game.accessibility_hold_actions = GAME_HOLD_ACTIONS_TOGGLE;
        game.accessibility_tactical_assist =
            GAME_TACTICAL_ASSIST_QUICK;
        game.accessibility_text_ticks = 17u;
        game.quit = true;
        set_message(&game, "Transient save-boundary marker.");
        if (mode == GAME_MODE_WORLD) {
            game.player_facing = GAME_PLAYER_RIGHT;
            game.walk_ticks = 5u;
            game.walk_phase = 9u;
        } else if (mode == GAME_MODE_ENCOUNTER) {
            const chum_equipment *equipment = game_content_equipment(
                game.crew[game.active_crew].cyberware_id);
            game.standard_attack_ticks = 5;
            game.standard_attack_actor = game.active_crew;
            game.standard_attack_target = game.target_enemy;
            game.enemy_attack_ticks = 4;
            game.enemy_attack_actor = 0;
            game.enemy_attack_target = game.active_crew;
            game.enemy_attack_damage = 3;
            game.special_feedback = (chum_special_feedback){
                CHUM_SPECIAL_FEEDBACK_CYBERWARE,
                CHUM_SPECIAL_APPLIED,
                7,
                game.active_crew,
                game.target_enemy,
                game.crew[game.active_crew].cyberware_id,
                equipment ? equipment->power : 0,
                0,
                0,
                0
            };
        } else if (mode == GAME_MODE_CINEMATIC) {
            game.cinematic_skip_held = 1;
            game.cinematic_skip_ticks = 3;
        } else if (mode == GAME_MODE_MATRIX) {
            game.matrix_map_visible = 1;
        }
        if (!save_boundary_round_trip(
                &game, mode, "mode", boundary,
                error, error_size))
            return false;
        result.modes++;
    }

    for (boundary = 0; boundary <= 4; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        if (boundary > 0) {
            game.mission_id = 0;
            game.mission_phase = boundary;
            game.extraction_ready = boundary == 4;
        }
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "mission phase", boundary,
                error, error_size))
            return false;
        result.mission_phases++;
    }

    for (boundary = CHUM_CONTRACT_EMPTY;
         boundary <= CHUM_CONTRACT_SETTLED; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        if (boundary != CHUM_CONTRACT_EMPTY) {
            game.contact_mask =
                (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
            game.map_mask =
                (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
            if (!game_contract_generate(
                    &game, UINT32_C(100) + (uint32_t)boundary))
                return fail_save_boundary(
                    error, error_size, "contract state", boundary,
                    "state setup failed");
            game.generated_contract.state =
                (chum_contract_state)boundary;
        }
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "contract state", boundary,
                error, error_size))
            return false;
        result.contract_states++;
    }

    for (boundary = CHUM_ALERT_UNAWARE;
         boundary <= CHUM_ALERT_LOCKDOWN; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        game.facility_alert = (chum_alert_level)boundary;
        game.facility_awareness = boundary * 30;
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "alert level", boundary,
                error, error_size))
            return false;
        result.alert_levels++;
    }

    for (boundary = CHUM_TRACE_CLEAR;
         boundary <= CHUM_TRACE_RESOLVED; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        game.matrix_trace_stage =
            (chum_matrix_trace_stage)boundary;
        game.trace = boundary * 20;
        game.matrix_trace_consequence =
            boundary == CHUM_TRACE_RESOLVED;
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "Matrix trace stage", boundary,
                error, error_size))
            return false;
        result.matrix_trace_stages++;
    }

    result.transient_fields = 33;
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool resolve_campaign_story(game_state *game, int expected_cinematic)
{
    if (!game ||
        (game->mode != GAME_MODE_INTERLUDE &&
         (game->mode != GAME_MODE_CINEMATIC ||
          game->cinematic_id != expected_cinematic)))
        return false;
    while (game->mode == GAME_MODE_CINEMATIC ||
           game->mode == GAME_MODE_INTERLUDE) {
        if (game->mode == GAME_MODE_CINEMATIC)
            (void)game_cinematic_advance(game);
        else
            (void)game_interlude_advance(game);
    }
    return game->mode == GAME_MODE_WORLD &&
           (game->cinematic_seen_mask &
           cinematic_bit(expected_cinematic)) != 0u;
}

static bool begin_archetype_story_run(
    game_state *game, int archetype_id,
    char *error, size_t error_size)
{
    const chum_area *area;
    int selection;
    if (!game || archetype_id < 0 ||
        archetype_id >= CHUM_STARTER_ARCHETYPE_COUNT)
        return fail_test(
            error, error_size, "archetype route fixture is invalid");
    game_begin_new_game(game);
    for (selection = 0; selection < archetype_id; ++selection)
        if (game_new_game_select(game, 1) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "archetype route selection did not advance");
    if (game_new_game_confirm(game) == GAME_EVENT_NONE ||
        game_new_game_confirm(game) == GAME_EVENT_NONE ||
        game_tutorial_attempt(
            game, (chum_tutorial_route)archetype_id) !=
            GAME_EVENT_CINEMATIC ||
        !resolve_campaign_story(game, 0))
        return fail_test(
            error, error_size,
            "archetype route tutorial did not reach the campaign");

    game->mission_stage = CHUM_FACILITY_BATTLEFIELD;
    game->mission_flags =
        (UINT32_C(1) << 0) | (UINT32_C(1) << 1);
    game->key_item_mask =
        (UINT32_C(1) << 0) | (UINT32_C(1) << 1);
    game->contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    game->map_mask =
        (UINT32_C(1) << (CHUM_FACILITY_BATTLEFIELD + 1)) -
        UINT32_C(1);
    game->area_id = CHUM_FACILITY_BATTLEFIELD;
    area = game_content_area(game->area_id);
    if (!area)
        return fail_test(
            error, error_size,
            "shared story-run area is missing");
    game->player_x = area->entry_x;
    game->player_y = area->entry_y;
    game->active_crew = 0;
    if (!route_world_to(game, 'N') ||
        game_action(game) == GAME_EVENT_NONE ||
        game_dialogue_choice(game, true) == GAME_EVENT_NONE ||
        game->mission_id != CHUM_FACILITY_BATTLEFIELD ||
        game->mission_phase != 1 ||
        game->story_contract.state != CHUM_CONTRACT_ACTIVE)
        return fail_test(
            error, error_size,
            "shared story contract did not become active");
    game->active_crew = 0;
    return true;
}

static bool finish_archetype_story_run(
    game_state *game, chum_facility_route expected_route,
    chum_contract_outcome expected_outcome,
    char *error, size_t error_size)
{
    const chum_mission *mission =
        game_content_mission(CHUM_FACILITY_BATTLEFIELD);
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    game_state restored;
    if (!game || !mission ||
        game->facility_route != expected_route ||
        !game->facility_objective_secured ||
        game->mission_phase != 4 || !game->extraction_ready)
        return fail_test(
            error, error_size,
            "shared story objective did not reach extraction");
    if (!route_world_to(game, 'E') ||
        (game->mode == GAME_MODE_CINEMATIC &&
         !resolve_campaign_story(game, mission->cinematic_id)) ||
        game->mission_stage != CHUM_FACILITY_BATTLEFIELD + 1 ||
        game->mission_id != -1 ||
        game->story_contract.state != CHUM_CONTRACT_SETTLED ||
        game->story_contract.outcome != expected_outcome ||
        game->story_contract.settled_reward <= 0 ||
        game->facility_route != expected_route)
        return fail_test(
            error, error_size,
            "shared story run did not extract and settle");
    if (game_save_encode(game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0 ||
        restored.starter_archetype != game->starter_archetype ||
        restored.facility_route != expected_route ||
        restored.story_contract.state != CHUM_CONTRACT_SETTLED ||
        restored.story_contract.outcome != expected_outcome)
        return fail_test(
            error, error_size,
            "shared story route did not round-trip canonically");
    return true;
}

bool game_archetype_route_selftest(
    char *error, size_t error_size,
    chum_archetype_route_report *report)
{
    static const chum_facility_route expected_routes[] = {
        CHUM_FACILITY_TACTICAL,
        CHUM_FACILITY_MATRIX_ASSISTED,
        CHUM_FACILITY_MAGICAL
    };
    static const chum_contract_outcome expected_outcomes[] = {
        CHUM_OUTCOME_QUIET,
        CHUM_OUTCOME_QUIET,
        CHUM_OUTCOME_QUIET
    };
    chum_archetype_route_report result = {0};
    uint32_t route_mask = 0u;
    int archetype_id;
    for (archetype_id = 0;
         archetype_id < CHUM_STARTER_ARCHETYPE_COUNT;
         ++archetype_id) {
        bool starter_drove = false;
        game_state game;
        if (!begin_archetype_story_run(
                &game, archetype_id, error, error_size))
            return false;
        result.archetypes++;
        result.tutorials++;
        if (archetype_id == CHUM_ARCHETYPE_IRON_JACKAL) {
            int edge_before;
            int approach_guard = 0;
            if (!route_world_to(&game, 'J') ||
                game.mode != GAME_MODE_ENCOUNTER)
                return fail_test(
                    error, error_size,
                    "Iron Jackal did not drive the tactical story route");
            game.active_crew = 0;
            game.target_enemy =
                next_living_enemy(&game, game.target_enemy);
            while (game.target_enemy >= 0 &&
                   !target_in_weapon_range(
                       &game, &game.crew[0],
                       &game.enemies[game.target_enemy], 1) &&
                   approach_guard++ < 100) {
                game.action_points = CHUM_MAX_ACTION_POINTS;
                if (!move_active_toward_target(&game))
                    break;
            }
            edge_before = game.crew[0].edge;
            if (game.target_enemy < 0 ||
                !target_in_weapon_range(
                    &game, &game.crew[0],
                    &game.enemies[game.target_enemy], 1) ||
                game_tactical_action(
                    &game, CHUM_ACTION_ROLE) == GAME_EVENT_NONE ||
                game.crew[0].edge != edge_before - 1)
                return fail_test(
                    error, error_size,
                    "Iron Jackal signature action did not drive the tactical route");
            starter_drove = true;
            if (!resolve_scripted_encounter(&game))
                return fail_test(
                    error, error_size,
                    "Iron Jackal did not finish the tactical story route");
        } else if (archetype_id == CHUM_ARCHETYPE_GHOST_WIRE) {
            if (!route_world_to(&game, 'T') ||
                game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
                game.matrix_operator != 0 ||
                !complete_matrix_objective_script(&game) ||
                game.mode != GAME_MODE_WORLD ||
                !route_world_to(&game, 'J'))
                return fail_test(
                    error, error_size,
                    "Ghost Wire did not drive the Matrix story route");
            starter_drove = game.matrix_operator == 0;
        } else if (archetype_id == CHUM_ARCHETYPE_EMBER_SEER) {
            if (game_spell_select(&game, 0, 1) == GAME_EVENT_NONE ||
                game.crew[0].active_spell != 4 ||
                game_facility_magic(&game) != GAME_EVENT_REWARD)
                return fail_test(
                    error, error_size,
                    "Ember Seer did not drive the magical story route");
            starter_drove = game.active_crew == 0;
        } else {
            return fail_test(
                error, error_size,
                "shared story route found an unknown starter archetype");
        }
        if (starter_drove) result.starter_driven_routes++;
        if (!finish_archetype_story_run(
                &game, expected_routes[archetype_id],
                expected_outcomes[archetype_id],
                error, error_size))
            return false;
        route_mask |=
            UINT32_C(1) <<
            (unsigned int)expected_routes[archetype_id];
        result.shared_runs++;
        result.roundtrips++;
    }
    for (archetype_id = CHUM_FACILITY_NONE;
         archetype_id <= CHUM_FACILITY_MAGICAL;
         ++archetype_id)
        if ((route_mask &
             (UINT32_C(1) << (unsigned int)archetype_id)) != 0u)
            result.distinct_routes++;
    if (result.archetypes != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.tutorials != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.shared_runs != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.distinct_routes != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.starter_driven_routes != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.roundtrips != CHUM_STARTER_ARCHETYPE_COUNT)
        return fail_test(
            error, error_size,
            "archetype route coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_advancement_selftest(
    char *error, size_t error_size,
    chum_advancement_report *report)
{
    chum_advancement_report result = {0};
    chum_derived_stats before;
    chum_derived_stats after;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint8_t v5[GAME_V5_BYTES];
    uint8_t v6[GAME_V6_BYTES];
    game_state game;
    game_state restored;
    int advancement;
    int baseline_advancement;
    int cost;
    int rank;

    game_init(&game);
    advancement = game.crew[0].advancement;
    game.crew[0].xp = 83;
    advance_member(&game.crew[0]);
    if (game.crew[0].xp != 3 ||
        game.crew[0].advancement != advancement + 8)
        return fail_test(
            error, error_size,
            "earned advancement did not consume complete XP thresholds");
    result.earnings = 1;

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "advancement character sheet did not open");
    game.crew[0].advancement = CHUM_ADVANCEMENT_MAX;
    advancement = game.crew[0].advancement;
    rank = game.crew[0].skills[CHUM_SKILL_FIREARMS];
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_FIREARMS) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_CONFIRM ||
        game.crew[0].advancement != advancement ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != rank)
        return fail_test(
            error, error_size,
            "linked-attribute prerequisite was not atomic");
    result.prerequisite_checks++;

    rank = game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX];
    cost = game_attribute_upgrade_cost(
        &game.crew[0], CHUM_ATTRIBUTE_REFLEX);
    advancement = game.crew[0].advancement;
    if (cost != rank + 2 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_attribute(
            &game, 0, CHUM_ATTRIBUTE_REFLEX) != GAME_EVENT_REWARD ||
        game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] != rank + 1 ||
        game.crew[0].advancement != advancement - cost ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.initiative <= before.initiative)
        return fail_test(
            error, error_size,
            "attribute cost or derived upgrade path failed");
    result.upgrade_paths++;
    result.purchases++;

    rank = game.crew[0].skills[CHUM_SKILL_FIREARMS];
    cost = game_skill_upgrade_cost(
        &game.crew[0], CHUM_SKILL_FIREARMS);
    advancement = game.crew[0].advancement;
    if (cost != rank + 1 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_REWARD ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != rank + 1 ||
        game.crew[0].advancement != advancement - cost ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.firearm_score != before.firearm_score + 2)
        return fail_test(
            error, error_size,
            "skill cost or focused upgrade path failed");
    result.upgrade_paths++;
    result.purchases++;

    game.crew[0].attributes[CHUM_ATTRIBUTE_POWER] = CHUM_ATTRIBUTE_MAX;
    sync_member_derived(&game.crew[0], false);
    advancement = game.crew[0].advancement;
    if (game_attribute_upgrade_cost(
            &game.crew[0], CHUM_ATTRIBUTE_POWER) != -1 ||
        game_buy_attribute(
            &game, 0, CHUM_ATTRIBUTE_POWER) != GAME_EVENT_CONFIRM ||
        game.crew[0].attributes[CHUM_ATTRIBUTE_POWER] !=
            CHUM_ATTRIBUTE_MAX ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "attribute hard cap did not reject atomically");
    result.cap_checks++;

    game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = CHUM_ATTRIBUTE_MAX;
    game.crew[0].skills[CHUM_SKILL_FIREARMS] = CHUM_SKILL_MAX;
    sync_member_derived(&game.crew[0], false);
    advancement = game.crew[0].advancement;
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_FIREARMS) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_CONFIRM ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != CHUM_SKILL_MAX ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "skill hard cap did not reject atomically");
    result.cap_checks++;

    rank = game.crew[0].skills[CHUM_SKILL_FIREARMS];
    advancement = game.crew[0].advancement;
    if (game_advancement_refunds_allowed() ||
        game_back(&game) == GAME_EVENT_NONE ||
        game_open_character(&game) == GAME_EVENT_NONE ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != rank ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "final-purchase policy did not preserve advancement state");
    result.refund_checks = 1;

    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0 ||
        restored.crew[0].advancement != game.crew[0].advancement ||
        restored.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] !=
            game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] ||
        restored.crew[0].skills[CHUM_SKILL_FIREARMS] !=
            game.crew[0].skills[CHUM_SKILL_FIREARMS])
        return fail_test(
            error, error_size,
            "advanced build did not round-trip canonically");
    result.roundtrips = 1;

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_GHOST_WIRE) ||
        game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "Matrix expertise fixture did not initialize");
    game.crew[0].advancement = CHUM_ADVANCEMENT_MAX;
    game.crew[0].attributes[CHUM_ATTRIBUTE_LOGIC] = 6;
    rank = game.crew[0].skills[CHUM_SKILL_MATRIX];
    advancement = game.crew[0].advancement;
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_MATRIX) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MATRIX) != GAME_EVENT_CONFIRM ||
        game.crew[0].skills[CHUM_SKILL_MATRIX] != rank ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "Matrix expertise ignored its Logic prerequisite");
    result.prerequisite_checks++;
    game.crew[0].attributes[CHUM_ATTRIBUTE_LOGIC] = 7;
    cost = game_skill_upgrade_cost(&game.crew[0], CHUM_SKILL_MATRIX);
    if (cost != rank + 1 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MATRIX) != GAME_EVENT_REWARD ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.matrix_score != before.matrix_score + 2)
        return fail_test(
            error, error_size,
            "Matrix expertise did not improve program performance");
    result.upgrade_paths++;
    result.purchases++;

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "magic expertise fixture did not initialize");
    game.crew[0].advancement = CHUM_ADVANCEMENT_MAX;
    game.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 6;
    sync_member_derived(&game.crew[0], false);
    rank = game.crew[0].skills[CHUM_SKILL_MAGIC];
    advancement = game.crew[0].advancement;
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_MAGIC) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MAGIC) != GAME_EVENT_CONFIRM ||
        game.crew[0].skills[CHUM_SKILL_MAGIC] != rank ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "magic expertise ignored its Will prerequisite");
    result.prerequisite_checks++;
    game.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 7;
    sync_member_derived(&game.crew[0], false);
    cost = game_skill_upgrade_cost(&game.crew[0], CHUM_SKILL_MAGIC);
    if (cost != rank + 1 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MAGIC) != GAME_EVENT_REWARD ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.magic_score != before.magic_score + 2)
        return fail_test(
            error, error_size,
            "magic expertise did not improve spell performance");
    result.upgrade_paths++;
    result.purchases++;

    game_init(&game);
    baseline_advancement = game.crew[0].advancement;
    game.crew[0].xp = 39;
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES)
        return fail_test(
            error, error_size,
            "v5 advancement migration fixture did not encode");
    (void)memcpy(v5, first, sizeof v5);
    put_u32(v5 + 4u, GAME_V5_VERSION);
    (void)memset(v5 + GAME_V5_STATE_BYTES, 0,
                 sizeof v5 - GAME_V5_STATE_BYTES);
    if (!game_save_decode(&restored, v5, sizeof v5) ||
        restored.crew[0].advancement != baseline_advancement ||
        restored.crew[0].xp != 39)
        return fail_test(
            error, error_size,
            "v5 migration double-credited partial XP");
    result.migrations++;

    game_init(&game);
    game.crew[0].advancement = 27;
    game.crew[0].xp = 17;
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES)
        return fail_test(
            error, error_size,
            "v6 advancement migration fixture did not encode");
    (void)memcpy(v6, first, sizeof v6);
    put_u32(v6 + 4u, GAME_V6_VERSION);
    (void)memset(v6 + GAME_V6_STATE_BYTES, 0,
                 sizeof v6 - GAME_V6_STATE_BYTES);
    if (!game_save_decode(&restored, v6, sizeof v6) ||
        restored.crew[0].advancement != 27 ||
        restored.crew[0].xp != 17)
        return fail_test(
            error, error_size,
            "v6 migration did not preserve advancement and XP");
    result.migrations++;

    if (result.earnings != 1 || result.upgrade_paths != 4 ||
        result.purchases != 4 || result.prerequisite_checks != 3 ||
        result.cap_checks != 2 || result.refund_checks != 1 ||
        result.migrations != 2 || result.roundtrips != 1)
        return fail_test(
            error, error_size,
            "advancement acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool character_derived_stats_match(
    const chum_derived_stats *first,
    const chum_derived_stats *second)
{
    int stat;
    if (!first || !second) return false;
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat)
        if (game_derived_stat_value(
                first, (chum_derived_stat)stat) !=
            game_derived_stat_value(
                second, (chum_derived_stat)stat))
            return false;
    return true;
}

bool game_character_sheet_selftest(
    char *error, size_t error_size,
    chum_character_sheet_report *report)
{
    chum_character_sheet_report result = {0};
    chum_crew_member baseline;
    chum_derived_stats baseline_stats;
    game_state game;
    int index;
    if (report) (void)memset(report, 0, sizeof *report);

    game_init(&game);
    baseline = game.crew[0];
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        baseline.attributes[index] = 5;
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        baseline.skills[index] = 2;
    baseline.advancement = CHUM_ADVANCEMENT_MAX;
    sync_member_derived(&baseline, false);
    if (!game_derive_stats(&baseline, &baseline_stats))
        return fail_test(
            error, error_size,
            "character-sheet baseline derivation failed");

    for (index = 0; index < CHUM_DERIVED_STAT_COUNT; ++index) {
        chum_derived_stat stat = (chum_derived_stat)index;
        const char *name = game_derived_stat_name(stat);
        const char *abbreviation =
            game_derived_stat_abbreviation(stat);
        const char *formula = game_derived_stat_formula(stat);
        const char *purpose = game_derived_stat_purpose(stat);
        if (!name || !abbreviation || !formula || !purpose ||
            name[0] == '\0' || abbreviation[0] == '\0' ||
            formula[0] == '\0' || purpose[0] == '\0' ||
            strcmp(name, "?") == 0 ||
            strcmp(abbreviation, "?") == 0 ||
            strcmp(formula, "?") == 0 ||
            strcmp(purpose, "?") == 0 ||
            game_derived_stat_value(&baseline_stats, stat) < 0)
            return fail_test(
                error, error_size,
                "a derived statistic lacks an explanation");
        result.stats++;
        result.explanations++;
    }

    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index) {
        chum_character_upgrade_preview preview;
        chum_crew_member unchanged = baseline;
        chum_derived_stats purchased;
        game_state purchase;
        int cost = game_attribute_upgrade_cost(
            &baseline, (chum_attribute)index);
        if (!game_character_upgrade_preview(
                &baseline, CHUM_CHARACTER_ATTRIBUTES,
                index, &preview) ||
            memcmp(&baseline, &unchanged, sizeof baseline) != 0 ||
            !preview.available || !preview.affordable ||
            preview.cost != cost ||
            preview.current_rank != baseline.attributes[index] ||
            preview.next_rank != baseline.attributes[index] + 1 ||
            preview.changed_mask == 0u ||
            !character_derived_stats_match(
                &preview.before, &baseline_stats))
            return fail_test(
                error, error_size,
                "attribute preview is incomplete or mutates its source");
        game_init(&purchase);
        purchase.mode = GAME_MODE_CHARACTER;
        purchase.character_crew = 0;
        purchase.character_section = CHUM_CHARACTER_ATTRIBUTES;
        purchase.character_cursor = index;
        purchase.crew[0] = baseline;
        if (game_buy_attribute(
                &purchase, 0, (chum_attribute)index) !=
                GAME_EVENT_REWARD ||
            purchase.crew[0].attributes[index] !=
                preview.next_rank ||
            purchase.crew[0].advancement !=
                baseline.advancement - preview.cost ||
            !game_derive_stats(&purchase.crew[0], &purchased) ||
            !character_derived_stats_match(
                &preview.after, &purchased))
            return fail_test(
                error, error_size,
                "attribute preview differs from its purchase");
        result.attributes++;
        result.previews++;
        result.deltas++;
    }

    for (index = 0; index < CHUM_SKILL_COUNT; ++index) {
        chum_character_upgrade_preview preview;
        chum_crew_member unchanged = baseline;
        chum_derived_stats purchased;
        game_state purchase;
        int cost = game_skill_upgrade_cost(
            &baseline, (chum_skill)index);
        if (!game_character_upgrade_preview(
                &baseline, CHUM_CHARACTER_SKILLS,
                index, &preview) ||
            memcmp(&baseline, &unchanged, sizeof baseline) != 0 ||
            !preview.available || !preview.affordable ||
            preview.cost != cost ||
            preview.current_rank != baseline.skills[index] ||
            preview.next_rank != baseline.skills[index] + 1 ||
            preview.changed_mask == 0u ||
            !character_derived_stats_match(
                &preview.before, &baseline_stats))
            return fail_test(
                error, error_size,
                "skill preview is incomplete or mutates its source");
        game_init(&purchase);
        purchase.mode = GAME_MODE_CHARACTER;
        purchase.character_crew = 0;
        purchase.character_section = CHUM_CHARACTER_SKILLS;
        purchase.character_cursor = index;
        purchase.crew[0] = baseline;
        if (game_buy_skill(
                &purchase, 0, (chum_skill)index) !=
                GAME_EVENT_REWARD ||
            purchase.crew[0].skills[index] != preview.next_rank ||
            purchase.crew[0].advancement !=
                baseline.advancement - preview.cost ||
            !game_derive_stats(&purchase.crew[0], &purchased) ||
            !character_derived_stats_match(
                &preview.after, &purchased))
            return fail_test(
                error, error_size,
                "skill preview differs from its purchase");
        result.skills++;
        result.previews++;
        result.deltas++;
    }

    {
        chum_character_upgrade_preview preview;
        chum_crew_member capped = baseline;
        capped.attributes[CHUM_ATTRIBUTE_POWER] =
            CHUM_ATTRIBUTE_MAX;
        if (!game_character_upgrade_preview(
                &capped, CHUM_CHARACTER_ATTRIBUTES,
                CHUM_ATTRIBUTE_POWER, &preview) ||
            preview.available || preview.affordable ||
            preview.cost != -1 || preview.changed_mask != 0u ||
            preview.current_rank != CHUM_ATTRIBUTE_MAX ||
            preview.next_rank != CHUM_ATTRIBUTE_MAX ||
            !character_derived_stats_match(
                &preview.before, &preview.after))
            return fail_test(
                error, error_size,
                "attribute cap preview is not atomic");
        result.locks++;

        capped = baseline;
        capped.attributes[CHUM_ATTRIBUTE_REFLEX] = 1;
        capped.skills[CHUM_SKILL_FIREARMS] = 2;
        if (!game_character_upgrade_preview(
                &capped, CHUM_CHARACTER_SKILLS,
                CHUM_SKILL_FIREARMS, &preview) ||
            preview.available || preview.affordable ||
            preview.cost != -1 || preview.changed_mask != 0u ||
            preview.current_rank != 2 || preview.next_rank != 2 ||
            !character_derived_stats_match(
                &preview.before, &preview.after))
            return fail_test(
                error, error_size,
                "skill prerequisite preview is not atomic");
        result.locks++;

        capped = baseline;
        capped.advancement = 0;
        if (!game_character_upgrade_preview(
                &capped, CHUM_CHARACTER_SKILLS,
                CHUM_SKILL_SOCIAL, &preview) ||
            !preview.available || preview.affordable ||
            preview.cost < 0 || preview.changed_mask == 0u)
            return fail_test(
                error, error_size,
                "preview does not distinguish cost from affordability");
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_ATTRIBUTES ||
        game.character_cursor != 0)
        return fail_test(
            error, error_size,
            "character-sheet attribute page did not open");
    result.sections++;
    if (game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_SKILLS ||
        game.character_cursor != 0)
        return fail_test(
            error, error_size,
            "character-sheet skill page did not open");
    result.sections++;
    if (game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_DERIVED ||
        game.character_cursor != 0)
        return fail_test(
            error, error_size,
            "character-sheet derived page did not open");
    result.sections++;
    {
        chum_crew_member unchanged = game.crew[game.character_crew];
        game.character_cursor = CHUM_DERIVED_DEFENSE;
        if (game_action(&game) != GAME_EVENT_CONFIRM ||
            memcmp(
                &unchanged, &game.crew[game.character_crew],
                sizeof unchanged) != 0 ||
            strstr(game.message, "DEFENSE") == NULL ||
            strstr(game.message, "physical damage") == NULL)
            return fail_test(
                error, error_size,
                "derived-stat explanation action changed the build");
    }
    if (game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_ATTRIBUTES)
        return fail_test(
            error, error_size,
            "character-sheet page cycle did not wrap");

    for (index = CHUM_CHARACTER_ATTRIBUTES;
         index < CHUM_CHARACTER_SECTION_COUNT; ++index) {
        uint8_t first[GAME_SAVE_BYTES];
        uint8_t second[GAME_SAVE_BYTES];
        game_state restored;
        game_init(&game);
        if (game_open_character(&game) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "character-sheet round-trip fixture did not open");
        game.character_section = index;
        game.character_cursor = character_section_size(index) - 1;
        if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0 ||
            restored.character_section != index ||
            restored.character_cursor !=
                character_section_size(index) - 1)
            return fail_test(
                error, error_size,
                "character-sheet page did not round-trip canonically");
        result.roundtrips++;
    }

    if (result.stats != CHUM_DERIVED_STAT_COUNT ||
        result.explanations != CHUM_DERIVED_STAT_COUNT ||
        result.attributes != CHUM_ATTRIBUTE_COUNT ||
        result.skills != CHUM_SKILL_COUNT ||
        result.previews !=
            CHUM_ATTRIBUTE_COUNT + CHUM_SKILL_COUNT ||
        result.deltas !=
            CHUM_ATTRIBUTE_COUNT + CHUM_SKILL_COUNT ||
        result.locks != 2 ||
        result.sections != CHUM_CHARACTER_SECTION_COUNT ||
        result.roundtrips != CHUM_CHARACTER_SECTION_COUNT)
        return fail_test(
            error, error_size,
            "character-sheet acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_equipment_preview_selftest(
    char *error, size_t error_size,
    chum_equipment_preview_report *report)
{
    chum_equipment_preview_report result = {0};
    game_state game;
    game_state unchanged;
    chum_equipment_preview preview;
    chum_derived_stats actual;
    uint32_t family_mask = 0u;
    int index;
    if (report) (void)memset(report, 0, sizeof *report);

    game_init(&game);
    game.credits = 1000;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment =
            game_content_equipment(index);
        unchanged = game;
        if (!equipment ||
            !game_equipment_preview(&game, 0, index, &preview) ||
            memcmp(&game, &unchanged, sizeof game) != 0 ||
            preview.current_equipment_id < 0 ||
            preview.price != equipment->price ||
            !preview.affordable ||
            preview.candidate_power != equipment->power ||
            preview.candidate_range != equipment->range ||
            preview.candidate_optimal_range !=
                equipment->optimal_range ||
            preview.candidate_action_cost !=
                equipment->action_cost ||
            preview.candidate_accuracy != equipment->accuracy ||
            preview.candidate_magazine != equipment->magazine ||
            preview.candidate_noise != equipment->noise ||
            preview.candidate_carry_bonus != equipment->carry_bonus ||
            preview.candidate_stealth_modifier !=
                equipment->stealth_modifier ||
            preview.carry_before != game_inventory_load(&game, 0) ||
            preview.carry_capacity !=
                game_inventory_capacity(&game, 0) ||
            preview.carry_capacity_after <
                CHUM_PERSONAL_CAPACITY ||
            preview.load_after <
                preview.carry_before ||
            preview.capacity_limit != CHUM_CYBERWARE_CAPACITY)
            return fail_test(
                error, error_size,
                "equipment record preview is incomplete or mutating");
        family_mask |=
            UINT32_C(1) << (unsigned int)equipment->slot;
        result.records++;
        result.nonmutating_checks++;
    }
    if (family_mask != UINT32_C(7))
        return fail_test(
            error, error_size,
            "equipment preview omits a slot family");
    result.families = 3;
    result.stat_fields = 9;

    game_init(&game);
    game.credits = 1000;
    game.mode = GAME_MODE_VENDOR;
    game.vendor_id = 1;
    game.area_id = 1;
    game.mission_stage = 1;
    game.economy_owner = 0;
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 1;
    if (!game_equipment_preview(&game, 0, 1, &preview) ||
        preview.current_equipment_id != 0 ||
        preview.current_power != 13 ||
        preview.candidate_power != 10 ||
        preview.current_range != 6 ||
        preview.candidate_range != 5 ||
        preview.current_optimal_range != 4 ||
        preview.candidate_optimal_range != 3 ||
        preview.current_action_cost != 1 ||
        preview.candidate_action_cost != 1 ||
        preview.current_accuracy != 2 ||
        preview.candidate_accuracy != 1 ||
        preview.current_magazine != 12 ||
        preview.candidate_magazine != 24 ||
        preview.current_noise != 6 ||
        preview.candidate_noise != 4 ||
        !preview.carry_fits || !preview.capacity_fits ||
        !preview.compatible || preview.derived_changed_mask != 0u ||
        game_vendor_buy(
            &game, 0, CHUM_INVENTORY_EQUIPMENT, 1) !=
            GAME_EVENT_REWARD ||
        !game_equip(&game, 0, CHUM_SLOT_WEAPON, 1) ||
        game.crew[0].weapon_id != 1)
        return fail_test(
            error, error_size,
            "weapon comparison differs from purchase or equip");
    result.compatibility_checks++;
    result.tradeoff_checks++;

    game_init(&game);
    game.credits = 1000;
    game.mode = GAME_MODE_VENDOR;
    game.vendor_id = 1;
    game.area_id = 1;
    game.mission_stage = 1;
    game.economy_owner = 0;
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 3;
    if (!game_equipment_preview(&game, 0, 3, &preview) ||
        preview.current_equipment_id != 4 ||
        preview.armor_after != preview.armor_before - 1 ||
        preview.current_carry_bonus != 0 ||
        preview.candidate_carry_bonus != 2 ||
        preview.current_stealth_modifier != -1 ||
        preview.candidate_stealth_modifier != 2 ||
        preview.carry_capacity_after !=
            CHUM_PERSONAL_CAPACITY + 2 ||
        !preview.carry_fits || !preview.compatible ||
        game_vendor_buy(
            &game, 0, CHUM_INVENTORY_EQUIPMENT, 3) !=
            GAME_EVENT_REWARD ||
        !game_equip(&game, 0, CHUM_SLOT_ARMOR, 3) ||
        member_armor(&game.crew[0]) != preview.armor_after)
        return fail_test(
            error, error_size,
            "armor comparison differs from purchase or equip");
    result.compatibility_checks++;
    result.tradeoff_checks++;

    game_init(&game);
    if (!apply_starter_archetype(
            &game, CHUM_ARCHETYPE_EMBER_SEER))
        return fail_test(
            error, error_size,
            "cyberware comparison fixture failed");
    game.credits = 1000;
    game.crew[0].owned_equipment_mask |= equipment_bit(6);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        !game_equipment_preview(&game, 0, 6, &preview) ||
        preview.installed || preview.capacity_before != 0 ||
        preview.capacity_after != 3 ||
        !preview.capacity_fits || !preview.compatible ||
        preview.magic_after != preview.magic_before - 6 ||
        preview.armor_after != preview.armor_before ||
        preview.derived_changed_mask !=
            ((UINT32_C(1) << CHUM_DERIVED_INITIATIVE) |
             (UINT32_C(1) << CHUM_DERIVED_DEFENSE) |
             (UINT32_C(1) << CHUM_DERIVED_FIREARMS) |
             (UINT32_C(1) << CHUM_DERIVED_CLOSE_COMBAT) |
             (UINT32_C(1) << CHUM_DERIVED_MAGIC)) ||
        game_cyberware_install(&game, 0, 6) !=
            GAME_EVENT_REWARD ||
        game_cyberware_capacity_used(&game.crew[0]) !=
            preview.capacity_after ||
        game_magic_rating(&game.crew[0]) != preview.magic_after ||
        !game_derive_stats(&game.crew[0], &actual) ||
        !character_derived_stats_match(
            &actual, &preview.derived_after))
        return fail_test(
            error, error_size,
            "cyberware preview differs from clinic installation");
    result.capacity_checks++;
    result.compatibility_checks++;
    result.tradeoff_checks++;

    if (!game_equipment_preview(&game, 0, 6, &preview) ||
        !preview.installed ||
        preview.capacity_before != 3 ||
        preview.capacity_after != 0 ||
        preview.magic_after != preview.magic_before ||
        game_cyberware_remove(&game, 0, 6) !=
            GAME_EVENT_REWARD ||
        game_cyberware_capacity_used(&game.crew[0]) !=
            preview.capacity_after ||
        game_magic_rating(&game.crew[0]) != preview.magic_after ||
        !game_derive_stats(&game.crew[0], &actual) ||
        !character_derived_stats_match(
            &actual, &preview.derived_after))
        return fail_test(
            error, error_size,
            "cyberware removal preview recovered lasting strain");
    result.capacity_checks++;
    result.tradeoff_checks++;

    game_init(&game);
    game.credits = 1000;
    game.crew[0].owned_equipment_mask |=
        equipment_bit(9) | equipment_bit(10);
    game.crew[0].installed_cyberware_mask =
        equipment_bit(6) | equipment_bit(9);
    game.crew[0].integrated_cyberware_mask =
        game.crew[0].installed_cyberware_mask;
    game.crew[0].cyberware_id = 9;
    sync_member_derived(&game.crew[0], false);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        !game_equipment_preview(&game, 0, 10, &preview) ||
        preview.capacity_before != 5 ||
        preview.capacity_after != 7 ||
        preview.capacity_fits || preview.compatible)
        return fail_test(
            error, error_size,
            "over-capacity cyberware preview is not blocked");
    {
        int credits = game.credits;
        uint64_t installed =
            game.crew[0].installed_cyberware_mask;
        if (game_cyberware_install(&game, 0, 10) !=
                GAME_EVENT_CONFIRM ||
            game.credits != credits ||
            game.crew[0].installed_cyberware_mask != installed)
            return fail_test(
                error, error_size,
                "over-capacity preview differs from clinic rejection");
    }
    result.capacity_checks++;
    result.compatibility_checks++;

    game_init(&game);
    game.crew[0].runner_state = CHUM_RUNNER_CAPTURED;
    if (!game_equipment_preview(&game, 0, 1, &preview) ||
        preview.accessible || preview.compatible)
        return fail_test(
            error, error_size,
            "absent-runner compatibility is not disclosed");
    result.compatibility_checks++;

    game_init(&game);
    game.crew[0].inventory[0] = CHUM_PERSONAL_CAPACITY;
    if (!game_equipment_preview(&game, 0, 1, &preview) ||
        preview.carry_before < CHUM_PERSONAL_CAPACITY ||
        preview.carry_fits || preview.compatible)
        return fail_test(
            error, error_size,
            "full-carry compatibility is not disclosed");
    result.compatibility_checks++;

    if (result.families != 3 ||
        result.records != CHUM_EQUIPMENT_COUNT ||
        result.stat_fields != 9 ||
        result.capacity_checks != 3 ||
        result.compatibility_checks != 6 ||
        result.tradeoff_checks != 4 ||
        result.nonmutating_checks != CHUM_EQUIPMENT_COUNT)
        return fail_test(
            error, error_size,
            "equipment-preview acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static const chum_area_link *area_link_to_destination(
    const game_state *game, int destination_id)
{
    const chum_area *area = current_area(game);
    size_t index;
    if (!area) return NULL;
    for (index = 0u; index < area->link_count; ++index)
        if (area->links[index].destination_area == destination_id)
            return &area->links[index];
    return NULL;
}

static bool place_adjacent_to_area_link(
    game_state *game, const chum_area_link *link,
    int *move_x, int *move_y)
{
    static const int directions[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };
    const chum_area *area = current_area(game);
    int direction_index;
    if (!game || !area || !link) return false;
    for (direction_index = 0;
         direction_index < 4; ++direction_index) {
        int x = link->source_x + directions[direction_index][0];
        int y = link->source_y + directions[direction_index][1];
        if (!tile_walkable(game, x, y) ||
            area_link_at(area, x, y))
            continue;
        game->player_x = x;
        game->player_y = y;
        if (move_x) *move_x = link->source_x - x;
        if (move_y) *move_y = link->source_y - y;
        return true;
    }
    return false;
}

static bool traverse_area_link_for_test(
    game_state *game, int destination_id,
    bool checked[CHUM_AREA_COUNT][CHUM_AREA_COUNT],
    int *checked_count, uint32_t *visited_mask)
{
    const chum_area_link *link =
        area_link_to_destination(game, destination_id);
    int source_id;
    int move_x;
    int move_y;
    if (!game || !checked || !checked_count || !visited_mask ||
        !link)
        return false;
    source_id = game->area_id;
    if (!place_adjacent_to_area_link(
            game, link, &move_x, &move_y) ||
        game_move(game, move_x, move_y) == GAME_EVENT_NONE ||
        game->area_id != destination_id)
        return false;
    if (!checked[source_id][destination_id]) {
        checked[source_id][destination_id] = true;
        (*checked_count)++;
    }
    *visited_mask |=
        UINT32_C(1) << (unsigned int)destination_id;
    return true;
}

static bool reject_area_link_for_test(
    game_state *game, int destination_id)
{
    const chum_area_link *link =
        area_link_to_destination(game, destination_id);
    uint32_t map_mask;
    uint32_t steps;
    int area_id;
    int campaign_hour;
    int player_x;
    int player_y;
    int move_x;
    int move_y;
    if (!game || !link ||
        !place_adjacent_to_area_link(
            game, link, &move_x, &move_y))
        return false;
    area_id = game->area_id;
    player_x = game->player_x;
    player_y = game->player_y;
    steps = game->steps;
    map_mask = game->map_mask;
    campaign_hour = game->campaign_hour;
    return game_move(game, move_x, move_y) == GAME_EVENT_CONFIRM &&
           game->area_id == area_id &&
           game->player_x == player_x &&
           game->player_y == player_y &&
           game->steps == steps &&
           game->map_mask == map_mask &&
           game->campaign_hour == campaign_hour &&
           (game->map_mask &
            (UINT32_C(1) <<
             (unsigned int)destination_id)) == 0u;
}

bool game_world_topology_selftest(
    char *error, size_t error_size,
    chum_world_topology_report *report)
{
    bool checked[CHUM_AREA_COUNT][CHUM_AREA_COUNT] = {{false}};
    chum_world_topology_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint32_t visited_mask = UINT32_C(1);
    int checked_count = 0;
    int area_id;
    if (!game_content_validate(error, error_size))
        return false;
    for (area_id = 0; area_id < CHUM_AREA_COUNT; ++area_id) {
        const chum_area *area = game_content_area(area_id);
        if (!area)
            return fail_test(
                error, error_size,
                "world topology area record is missing");
        result.areas++;
        result.directed_links += (int)area->link_count;
        if (area->kind == CHUM_AREA_EXTERIOR)
            result.exterior_districts++;
        else if (area->kind == CHUM_AREA_PUBLIC_INTERIOR)
            result.public_interiors++;
        else if (area->kind == CHUM_AREA_RESTRICTED_INTERIOR)
            result.restricted_interiors++;
        else if (area->kind == CHUM_AREA_MISSION_INSTANCE)
            result.mission_instances++;
    }

    game_init(&game);
    if (!reject_area_link_for_test(&game, 1))
        return fail_test(
            error, error_size,
            "mapped district admitted the crew before discovery");
    result.gate_rejections++;
    game.map_mask =
        (UINT32_C(1) << CHUM_DISTRICT_COUNT) - UINT32_C(1);
    if (!traverse_area_link_for_test(
            &game, CHUM_PUBLIC_INTERIOR_AREA,
            checked, &checked_count, &visited_mask) ||
        !traverse_area_link_for_test(
            &game, 0, checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "public interior did not traverse through normal movement");
    for (area_id = 0; area_id < CHUM_DISTRICT_COUNT - 1; ++area_id) {
        if (!traverse_area_link_for_test(
                &game, area_id + 1,
                checked, &checked_count, &visited_mask) ||
            !traverse_area_link_for_test(
                &game, area_id,
                checked, &checked_count, &visited_mask) ||
            !traverse_area_link_for_test(
                &game, area_id + 1,
                checked, &checked_count, &visited_mask))
            return fail_test(
                error, error_size,
                "district chain did not traverse both directions");
    }
    for (area_id = CHUM_MISSION_INSTANCE_AREA + 1;
         area_id < CHUM_AREA_COUNT; ++area_id) {
        const chum_area *interior = game_content_area(area_id);
        const chum_area *district;
        if (!interior ||
            interior->kind != CHUM_AREA_PUBLIC_INTERIOR)
            return fail_test(
                error, error_size,
                "appended public interior metadata is invalid");
        district = game_content_area(interior->district_id);
        if (!district)
            return fail_test(
                error, error_size,
                "public interior district is missing");
        game.area_id = interior->district_id;
        game.player_x = district->entry_x;
        game.player_y = district->entry_y;
        if (!traverse_area_link_for_test(
                &game, area_id,
                checked, &checked_count, &visited_mask) ||
            !traverse_area_link_for_test(
                &game, interior->district_id,
                checked, &checked_count, &visited_mask))
            return fail_test(
                error, error_size,
                "public service interior did not traverse both directions");
    }

    game_init(&game);
    game.area_id = CHUM_FACILITY_BATTLEFIELD;
    game.player_x =
        game_content_area(game.area_id)->entry_x;
    game.player_y =
        game_content_area(game.area_id)->entry_y;
    game.map_mask =
        (UINT32_C(1) << CHUM_DISTRICT_COUNT) - UINT32_C(1);
    if (!reject_area_link_for_test(
            &game, CHUM_RESTRICTED_INTERIOR_AREA))
        return fail_test(
            error, error_size,
            "restricted interior admitted the crew before clearance");
    result.gate_rejections++;
    game.mission_stage = CHUM_FACILITY_BATTLEFIELD;
    if (!traverse_area_link_for_test(
            &game, CHUM_RESTRICTED_INTERIOR_AREA,
            checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "cleared crew could not enter the restricted interior");
    if (!reject_area_link_for_test(
            &game, CHUM_MISSION_INSTANCE_AREA))
        return fail_test(
            error, error_size,
            "mission instance admitted the crew without an active mission");
    result.gate_rejections++;
    game.mission_id = CHUM_FACILITY_BATTLEFIELD;
    game.mission_phase = 1;
    if (!game_contract_begin_story(
            &game, game.mission_id))
        return fail_test(
            error, error_size,
            "mission-instance story contract did not initialize");
    prepare_facility(&game, CHUM_FACILITY_BATTLEFIELD);
    if (!traverse_area_link_for_test(
            &game, CHUM_MISSION_INSTANCE_AREA,
            checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "active mission could not enter its authored instance");
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        restored.area_id != CHUM_MISSION_INSTANCE_AREA ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "mission-instance position did not round-trip canonically");
    result.roundtrips++;
    game = restored;
    if (!traverse_area_link_for_test(
            &game, CHUM_RESTRICTED_INTERIOR_AREA,
            checked, &checked_count, &visited_mask) ||
        !traverse_area_link_for_test(
            &game, CHUM_FACILITY_BATTLEFIELD,
            checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "mission-instance return route did not remain open");

    result.visited_nodes = mask_count(visited_mask);
    if (result.areas != CHUM_AREA_COUNT ||
        result.exterior_districts != CHUM_DISTRICT_COUNT ||
        result.public_interiors != 20 ||
        result.restricted_interiors != 1 ||
        result.mission_instances != 1 ||
        result.directed_links != CHUM_AREA_LINK_COUNT ||
        checked_count != CHUM_AREA_LINK_COUNT ||
        result.visited_nodes != CHUM_AREA_COUNT ||
        result.gate_rejections != 3 ||
        result.roundtrips != 1 ||
        !game_validate(&game, error, error_size))
        return fail_test(
            error, error_size,
            "world topology acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

const chum_area_action *area_action_by_id(
    int area_id, const char *identifier)
{
    const chum_area *area = game_content_area(area_id);
    size_t index;
    if (!area || !identifier) return NULL;
    for (index = 0u; index < area->action_count; ++index)
        if (strcmp(area->actions[index].id, identifier) == 0)
            return &area->actions[index];
    return NULL;
}

static bool place_adjacent_to_area_action(
    game_state *game, const chum_area_action *action,
    int *move_x, int *move_y)
{
    static const int directions[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };
    const chum_area *area = current_area(game);
    int direction_index;
    if (!game || !area || !action) return false;
    for (direction_index = 0;
         direction_index < 4; ++direction_index) {
        int x = action->x + directions[direction_index][0];
        int y = action->y + directions[direction_index][1];
        if (!tile_walkable(game, x, y) ||
            area_action_at(
                area, x, y, CHUM_AREA_TRIGGER_STEP))
            continue;
        game->player_x = x;
        game->player_y = y;
        if (move_x) *move_x = action->x - x;
        if (move_y) *move_y = action->y - y;
        return true;
    }
    return false;
}

bool game_area_action_selftest(
    char *error, size_t error_size,
    chum_area_action_report *report)
{
    chum_area_action_report result = {0};
    const chum_area_action *action;
    const chum_area_link *link;
    uint32_t verb_mask = 0u;
    game_state game;
    int area_id;
    int move_x;
    int move_y;
    if (!game_content_validate(error, error_size))
        return false;
    for (area_id = 0; area_id < CHUM_AREA_COUNT; ++area_id) {
        const chum_area *area = game_content_area(area_id);
        size_t action_index;
        if (!area)
            return fail_test(
                error, error_size,
                "area-action fixture omits an area record");
        result.areas++;
        for (action_index = 0u;
             action_index < area->action_count; ++action_index) {
            action = &area->actions[action_index];
            result.actions++;
            verb_mask |=
                UINT32_C(1) << (unsigned int)action->verb;
            if (action->trigger == CHUM_AREA_TRIGGER_ACTION)
                result.action_triggers++;
            else if (action->trigger == CHUM_AREA_TRIGGER_STEP)
                result.step_triggers++;
        }
    }
    result.verbs = mask_count(verb_mask);

    game_init(&game);
    action = area_action_by_id(0, "null-market-inspect");
    if (!action) return fail_test(
        error, error_size, "inspect fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_WORLD ||
        strcmp(game.message, action->message) != 0)
        return fail_test(
            error, error_size,
            "inspect fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    action = area_action_by_id(0, "mara-velle-converse");
    if (!action) return fail_test(
        error, error_size, "converse fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_DIALOGUE ||
        game.dialogue_id != action->target_id)
        return fail_test(
            error, error_size,
            "converse fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    action = area_action_by_id(0, "null-market-safehouse");
    if (!action) return fail_test(
        error, error_size, "use fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_SERVICES)
        return fail_test(
            error, error_size,
            "use fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    game.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    action = area_action_by_id(
        0, "null-market-to-mara-back-room");
    link = action ? area_link_at(
        current_area(&game), action->x, action->y) : NULL;
    if (!action || !link ||
        !place_adjacent_to_area_link(
            &game, link, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_CONFIRM ||
        game.area_id != CHUM_PUBLIC_INTERIOR_AREA)
        return fail_test(
            error, error_size,
            "enter fixture did not execute through the generic action path");
    result.fixture_executions++;

    action = area_action_by_id(
        CHUM_PUBLIC_INTERIOR_AREA,
        "mara-back-room-to-null-market");
    link = action ? area_link_at(
        current_area(&game), action->x, action->y) : NULL;
    if (!action || !link ||
        !place_adjacent_to_area_link(
            &game, link, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_CONFIRM ||
        game.area_id != 0)
        return fail_test(
            error, error_size,
            "leave fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = CHUM_PUBLIC_INTERIOR_AREA;
    action = area_action_by_id(
        CHUM_PUBLIC_INTERIOR_AREA, "mara-back-room-contact");
    if (!action)
        return fail_test(
            error, error_size,
            "public contact fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_TERMINAL ||
        game.terminal_section != CHUM_TERMINAL_CONTACTS ||
        (game.contact_mask & UINT32_C(1)) == 0u)
        return fail_test(
            error, error_size,
            "public contact did not open its persistent dossier");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = 11;
    action = area_action_by_id(11, "purl-exchange-vendor");
    if (!action)
        return fail_test(
            error, error_size,
            "public vendor fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_VENDOR ||
        game.vendor_id != 0)
        return fail_test(
            error, error_size,
            "public vendor did not open its district supplier");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = 12;
    action = area_action_by_id(12, "ro-ferry-office-service");
    if (!action)
        return fail_test(
            error, error_size,
            "public service fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_SERVICES ||
        game.service_cursor != CHUM_SERVICE_TRANSIT_FORWARD ||
        !game_service_available(
            &game, CHUM_SERVICE_TRANSIT_BACK) ||
        game_service_available(&game, CHUM_SERVICE_CLINIC))
        return fail_test(
            error, error_size,
            "public service did not enforce its authored menu");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = CHUM_FACILITY_BATTLEFIELD;
    game.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    action = area_action_by_id(
        CHUM_FACILITY_BATTLEFIELD,
        "kestrel-lab-extraction");
    if (!action ||
        !place_adjacent_to_area_action(
            &game, action, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_CONFIRM ||
        game.area_id != CHUM_FACILITY_BATTLEFIELD ||
        strcmp(
            game.message,
            "Extraction is cold until the mission objective is secured.") != 0)
        return fail_test(
            error, error_size,
            "context fixture did not execute through the generic action path");
    result.fixture_executions++;

    if (result.areas != CHUM_AREA_COUNT ||
        result.actions != CHUM_AREA_ACTION_COUNT ||
        result.verbs != CHUM_AREA_VERB_CONTEXT + 1 ||
        result.action_triggers != 100 ||
        result.step_triggers != 74 ||
        result.fixture_executions != 9 ||
        !game_validate(&game, error, error_size))
        return fail_test(
            error, error_size,
            "area-action acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}
