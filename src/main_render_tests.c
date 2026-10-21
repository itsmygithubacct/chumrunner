/*
 * Deterministic render capture command.
 */

#include "main_internal.h"

bool write_scenario_render(ki_td_soft_renderer *renderer,
                                  const char *base_path,
                                  const char *scenario)
{
    char path[1024];
    int written;
    if (!renderer || !base_path || !scenario) return false;
    written = snprintf(path, sizeof path, "%s.%s.ppm", base_path, scenario);
    if (written < 0 || (size_t)written >= sizeof path) return false;
    return sr_write_ppm(ki_td_soft_canvas(renderer), path);
}

bool capture_indexed_cinematic(
    ki_td_soft_renderer *renderer, const char *base_path,
    int cinematic_id, const char *expected_id, int page,
    const char *scenario, uint32_t *hash)
{
    game_state game;
    const chum_cinematic *cinematic;
    uint8_t *rgba;
    if (!renderer || !base_path || !expected_id || !scenario || !hash)
        return false;
    game_init(&game);
    if (game_cinematic_start(&game, cinematic_id) !=
            GAME_EVENT_CINEMATIC)
        return false;
    cinematic = game_content_cinematic(game.cinematic_id);
    if (!cinematic || strcmp(cinematic->id, expected_id) != 0 ||
        page < 0 || (size_t)page >= cinematic->caption_count)
        return false;
    game.cinematic_page = page;
    game.cinematic_elapsed_ticks = 60u;
    if (!game_render(renderer, &game)) return false;
    rgba = ki_td_soft_pack_rgba(renderer);
    *hash = kilixstate_crc32(rgba, renderer->rgba_size);
    return write_scenario_render(renderer, base_path, scenario);
}

int render_test(const char *path)
{
    ki_td_soft_renderer renderer = {0};
    game_state game;
    uint8_t *rgba;
    uint32_t hash;
    uint32_t recoil_hash;
    uint32_t enemy_attack_hash;
    uint32_t melee_hash;
    uint32_t spell_hash;
    uint32_t spell_resist_hash;
    uint32_t spell_reduced_hash;
    uint32_t cyberware_hash;
    uint32_t cooldown_hash;
    uint32_t impact_reaction_hash;
    uint32_t reload_hash;
    uint32_t support_hash;
    uint32_t enemy_defeated_hash;
    uint32_t downed_hash;
    uint32_t world_hash;
    uint32_t world_ambient_hash;
    uint32_t world_occlusion_hash;
    uint32_t world_reduced_hash;
    uint32_t dialogue_hash;
    uint32_t matrix_hash;
    uint32_t brine_hash;
    uint32_t sump_hash;
    uint32_t cinder_hash;
    uint32_t pale_hash;
    uint32_t glassbank_hash;
    uint32_t clinic_hash;
    uint32_t identity_hash;
    uint32_t null_market_landmarks_hash;
    uint32_t null_market_landmarks_encounter_hash;
    uint32_t null_market_ferry_hash;
    uint32_t interlude_hash;
    uint32_t act2_interlude_hash;
    uint32_t new_game_hash;
    uint32_t onboarding_hash;
    uint32_t character_hash;
    uint32_t character_derived_hash;
    uint32_t inventory_hash;
    uint32_t vendor_hash;
    uint32_t services_hash;
    uint32_t safehouse_callback_hash;
    uint32_t terminal_hash;
    if (!path || !ki_td_soft_renderer_init(&renderer, 960, 540))
        return EXIT_FAILURE;
    game_init(&game);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    world_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "world")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    {
        game_state world_variant = game;
        world_variant.tick = 44u;
        if (!game_render(&renderer, &world_variant)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        world_ambient_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "world-ambient")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        world_variant.cinematic_reduced_motion = 1;
        if (!game_render(&renderer, &world_variant)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        world_reduced_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (world_reduced_hash != world_hash) {
            (void)fprintf(
                stderr,
                "FAIL world ambient reduced-motion freeze "
                "%08x/%08x\n",
                world_hash, world_reduced_hash);
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        world_variant = game;
        world_variant.player_x = 7;
        world_variant.player_y = 2;
        world_variant.player_facing = GAME_PLAYER_DOWN;
        if (!game_render(&renderer, &world_variant)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        world_occlusion_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "world-occlusion")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    {
        game_state landmark = game;
        game_state landmark_encounter;
        landmark.player_x = 9;
        landmark.player_y = 4;
        landmark.player_facing = GAME_PLAYER_RIGHT;
        landmark.tick = 0u;
        (void)snprintf(
            landmark.message, sizeof landmark.message,
            "The courier spine marks Null Market's parcel exchange.");
        if (!game_render(&renderer, &landmark)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        null_market_landmarks_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "null-market-landmarks")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }

        landmark_encounter = landmark;
        if (game_begin_encounter(&landmark_encounter) !=
                GAME_EVENT_ENCOUNTER) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        landmark_encounter.active_crew = 0;
        landmark_encounter.target_enemy = 0;
        landmark_encounter.player_x = 9;
        landmark_encounter.player_y = 4;
        landmark_encounter.player_offset_x = 0;
        landmark_encounter.player_offset_y = 0;
        landmark_encounter.crew[0].battle_x = 9;
        landmark_encounter.crew[0].battle_y = 4;
        landmark_encounter.crew[1].battle_x = 7;
        landmark_encounter.crew[1].battle_y = 5;
        landmark_encounter.crew[2].battle_x = 7;
        landmark_encounter.crew[2].battle_y = 7;
        landmark_encounter.enemies[0].x = 12;
        landmark_encounter.enemies[0].y = 4;
        if (landmark_encounter.enemy_count > 1) {
            landmark_encounter.enemies[1].x = 11;
            landmark_encounter.enemies[1].y = 6;
        }
        (void)memset(
            landmark_encounter.encounter_crew_offset_x, 0,
            sizeof landmark_encounter.encounter_crew_offset_x);
        (void)memset(
            landmark_encounter.encounter_crew_offset_y, 0,
            sizeof landmark_encounter.encounter_crew_offset_y);
        (void)memset(
            landmark_encounter.encounter_enemy_offset_x, 0,
            sizeof landmark_encounter.encounter_enemy_offset_x);
        (void)memset(
            landmark_encounter.encounter_enemy_offset_y, 0,
            sizeof landmark_encounter.encounter_enemy_offset_y);
        if (!game_render(&renderer, &landmark_encounter)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        null_market_landmarks_encounter_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path,
                "null-market-landmarks-encounter")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }

        landmark = game;
        landmark.player_x = 16;
        landmark.player_y = 9;
        landmark.player_facing = GAME_PLAYER_UP;
        landmark.tick = 0u;
        (void)snprintf(
            landmark.message, sizeof landmark.message,
            "Exchange rings, ferry waves, and a ready-room shield.");
        if (!game_render(&renderer, &landmark)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        null_market_ferry_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "null-market-ferry")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    game_begin_new_game(&game);
    (void)game_new_game_select(&game, 1);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    new_game_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "new-game")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    (void)game_new_game_confirm(&game);
    (void)game_new_game_confirm(&game);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    onboarding_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "onboarding")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    character_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "character")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_open_inventory(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.economy_owner = 0;
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 11;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    inventory_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "inventory")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 1;
    game.player_x = 5;
    game.player_y = 1;
    game.mission_stage = 1;
    game.credits = 240;
    if (game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_VENDOR) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 1;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    vendor_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "vendor")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.crew[0].hp = 55;
    game.credits = 400;
    if (game_open_services(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.economy_owner = 0;
    game.service_cursor = CHUM_SERVICE_DECK_UPGRADE;
    game.service_option = 1;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    services_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "services")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.mission_stage = 3;
    game.cinematic_seen_mask |= UINT32_C(1) << 9u;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&game) != 0 ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    safehouse_callback_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "safehouse-callback")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_matrix_file_acquire(&game, game.active_crew, 6) ==
            GAME_EVENT_NONE ||
        game_open_terminal(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.terminal_section = CHUM_TERMINAL_FILES;
    game.terminal_cursor = 0;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    terminal_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "terminal")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.dialogue_id = CHUM_DIALOGUE_COUNT - 1;
    game.area_id =
        game_content_dialogue(game.dialogue_id)->area_id;
    game.player_x = game_content_area(game.area_id)->entry_x;
    game.player_y = game_content_area(game.area_id)->entry_y;
    game.mission_stage = CHUM_MISSION_COUNT - 1;
    game.mode = GAME_MODE_DIALOGUE;
    game.dialogue_cursor = 3;
    (void)snprintf(
        game.message, sizeof game.message, "%s",
        game_content_dialogue(game.dialogue_id)->prompt);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    dialogue_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "dialogue")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 1;
    game.player_x = 14;
    game.player_y = 7;
    game.mission_id = 1;
    game.mission_phase = 3;
    (void)game_enter_matrix(&game);
    (void)game_move(&game, 1, 0);
    (void)game_move(&game, 1, 0);
    (void)game_move(&game, 1, 0);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    matrix_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "matrix")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 3;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 3;
    game.mission_id = 3;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Nix waits at Relay Six. Recover the suppressed messages.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    brine_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "brine")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 4;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 4;
    game.mission_id = 4;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Edda keeps the cooperative vote open under threat.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    sump_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "sump")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 5;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 5;
    game.mission_id = 5;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Curfew lights climb Cinder Steps behind Finch.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    cinder_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "cinder")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 6;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 6;
    game.mission_id = 6;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Field Order 71 waits behind the Pale Quarter gate.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    pale_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "pale")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 7;
    game.player_x = 17;
    game.player_y = 10;
    game.mission_stage = CHUM_MISSION_COUNT;
    (void)snprintf(game.message, sizeof game.message,
                   "Three outer-vault locks wait across Glassbank.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    glassbank_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "glassbank")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 16;
    game.player_x = 10;
    game.player_y = 6;
    game.mission_stage = 6;
    (void)snprintf(
        game.message, sizeof game.message,
        "Pale Clinic keeps a staffed clean room behind the night window.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    clinic_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "clinic-interior")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    {
        static const int runner_ids[CHUM_CREW_COUNT] = {6, 8, 4};
        static const int archetypes[3] = {18, 30, 33};
        int actor;
        for (actor = 0; actor < CHUM_CREW_COUNT; ++actor) {
            game.crew_runner_ids[actor] = runner_ids[actor];
            game.crew[actor] = game.runner_roster[runner_ids[actor]];
            game.crew[actor].runner_state = CHUM_RUNNER_ACTIVE;
            game.crew[actor].hp = game.crew[actor].max_hp;
            game.crew[actor].battle_x = 8 + actor;
            game.crew[actor].battle_y = 4 + actor;
        }
        game.enemy_count = 3;
        for (actor = 0; actor < game.enemy_count; ++actor) {
            const chum_enemy_archetype *archetype =
                game_content_enemy(archetypes[actor]);
            game.enemies[actor].archetype = archetypes[actor];
            game.enemies[actor].hp = archetype ? archetype->hp : 40;
            game.enemies[actor].max_hp = game.enemies[actor].hp;
            game.enemies[actor].status = CHUM_STATUS_CLEAR;
            game.enemies[actor].surrendered = 0;
            game.enemies[actor].x = 13 + actor;
            game.enemies[actor].y = 4 + actor;
        }
    }
    game.active_crew = 0;
    game.target_enemy = 1;
    game.player_x = game.crew[0].battle_x;
    game.player_y = game.crew[0].battle_y;
    game.encounter_crew_offset_x[1] = 96;
    game.encounter_enemy_offset_y[2] = -96;
    (void)snprintf(
        game.message, sizeof game.message,
        "Runner and hostile silhouettes remain readable in motion.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    identity_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "identity-families")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.mission_stage = 3;
    if (game_cinematic_start(&game, 3) != GAME_EVENT_CINEMATIC) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.cinematic_page =
        (int)game_content_cinematic(3)->caption_count - 1;
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INTERLUDE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    interlude_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "interlude")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.mission_stage = 6;
    if (game_cinematic_start(&game, 6) != GAME_EVENT_CINEMATIC) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.cinematic_page =
        (int)game_content_cinematic(6)->caption_count - 1;
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INTERLUDE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    act2_interlude_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "act2-interlude")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = 0;
    game.enemy_attack_actor = -1;
    game.enemy_attack_target = -1;
    game.enemy_attack_damage = 0;
    game.enemies[game.target_enemy].x = 5;
    game.enemies[game.target_enemy].y =
        game.crew[game.active_crew].battle_y;
    if (!game_standard_attack_aim(&game, game.active_crew,
                                  game.target_enemy)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = CHUM_ENEMY_ATTACK_TICKS;
    game.enemy_attack_actor = 0;
    game.enemy_attack_target = game.active_crew;
    game.enemy_attack_damage = 5;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!sr_write_ppm(ki_td_soft_canvas(&renderer), path)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = 0;
    game.enemy_attack_actor = -1;
    game.enemy_attack_target = -1;
    game.enemy_attack_damage = 0;
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) == GAME_EVENT_NONE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    recoil_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "recoil")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.action_points = 1;
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 10;
    game.crew[0].battle_y = 5;
    game.crew[1].battle_x = 8;
    game.crew[1].battle_y = 5;
    game.crew[2].battle_x = 7;
    game.crew[2].battle_y = 5;
    game.crew_posture[1] = CHUM_POSTURE_HOLD;
    game.crew_posture[2] = CHUM_POSTURE_HOLD;
    game.enemies[0].archetype = 0;
    game.enemies[0].x = 14;
    game.enemies[0].y = 5;
    if (game_tactical_action(&game, CHUM_ACTION_COVER) == GAME_EVENT_NONE ||
        game.enemy_attack_ticks != CHUM_ENEMY_ATTACK_TICKS ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    enemy_attack_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "enemy-attack")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = 0;
    game.enemy_attack_actor = -1;
    game.enemy_attack_target = -1;
    game.crew[0].hp = 0;
    game.crew[0].runner_state = CHUM_RUNNER_INCAPACITATED;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    downed_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "downed")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    if (downed_hash == hash || downed_hash == enemy_attack_hash) {
        (void)fprintf(stderr,
                      "FAIL downed crew pose was not visually distinct\n");
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.action_points = 2;
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 10;
    game.crew[0].battle_y = 5;
    game.enemies[0].x = 11;
    game.enemies[0].y = 5;
    game.enemies[0].hp = 200;
    game.enemies[0].max_hp = 200;
    if (game_tactical_action(&game, CHUM_ACTION_MELEE) !=
            GAME_EVENT_MELEE_HIT ||
        !game_standard_attack_melee_target(&game, NULL)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS - 5;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    melee_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "melee")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 10;
    game.crew[0].battle_y = 5;
    game.enemies[0].x = 13;
    game.enemies[0].y = 5;
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0, 0, 0, 31, 12, 3, 0
    };
    game.flash_ticks = 4;
    (void)snprintf(
        game.message, sizeof game.message,
        "EMBER LANCE: force 31 beats resistance 12; drain 3.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    spell_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "spell")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        CHUM_SPECIAL_RESISTED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0, 0, 0, 14, 21, 3, 0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "EMBER LANCE: resistance 21 holds against force 14; drain 3.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    spell_resist_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "spell-resisted")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0, -1, 2, 27, 0, 2, 0
    };
    game.cinematic_reduced_motion = 1;
    game.accessibility_reduced_flash = 1;
    (void)snprintf(
        game.message, sizeof game.message,
        "MENDER THREAD: force 27 restores condition; drain 2.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    spell_reduced_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "spell-reduced")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_CYBERWARE,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 4,
        0,
        game.target_enemy,
        game.crew[0].cyberware_id,
        game_content_equipment(game.crew[0].cyberware_id)->power,
        0, 0, 0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "REFLEX RIG overclock active; role action augmented.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    cyberware_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "cyberware")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 1;
    game.player_x = 14;
    game.player_y = 7;
    game.map_mask |= UINT32_C(1) << 1u;
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.crew[game.matrix_operator].
        program_cooldown[CHUM_PROGRAM_SPOOF] = 2;
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_COOLDOWN,
        CHUM_SPECIAL_BLOCKED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 4,
        game.matrix_operator,
        -1,
        CHUM_PROGRAM_SPOOF,
        game_content_program(CHUM_PROGRAM_SPOOF)->rating,
        0, 0, 2
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "SPOOF refreshes in 2 turns; choose another active program.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    cooldown_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "cooldown")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.player_x = 9;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 9;
    game.crew[0].battle_y = 5;
    (void)memset(
        game.encounter_crew_offset_x, 0,
        sizeof game.encounter_crew_offset_x);
    (void)memset(
        game.encounter_crew_offset_y, 0,
        sizeof game.encounter_crew_offset_y);
    (void)memset(
        game.encounter_enemy_offset_x, 0,
        sizeof game.encounter_enemy_offset_x);
    (void)memset(
        game.encounter_enemy_offset_y, 0,
        sizeof game.encounter_enemy_offset_y);
    game.crew[1].battle_x = 7;
    game.crew[1].battle_y = 6;
    game.crew[2].battle_x = 7;
    game.crew[2].battle_y = 4;
    game.enemies[0].x = 13;
    game.enemies[0].y = 5;
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_IMPACT,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0,
        0,
        game.crew[0].weapon_id,
        11,
        game.enemies[0].armor,
        0,
        0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "Weapon impact forces a readable hostile reaction.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    impact_reaction_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "impact-reaction")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.active_crew = 0;
    game.action_points = 3;
    game.player_x = 9;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 9;
    game.crew[0].battle_y = 5;
    (void)memset(
        game.encounter_crew_offset_x, 0,
        sizeof game.encounter_crew_offset_x);
    (void)memset(
        game.encounter_crew_offset_y, 0,
        sizeof game.encounter_crew_offset_y);
    (void)memset(
        game.encounter_enemy_offset_x, 0,
        sizeof game.encounter_enemy_offset_x);
    (void)memset(
        game.encounter_enemy_offset_y, 0,
        sizeof game.encounter_enemy_offset_y);
    {
        const chum_equipment *weapon =
            game_content_equipment(game.crew[0].weapon_id);
        if (!weapon || weapon->ammo_id < 0 ||
            weapon->ammo_id >= CHUM_AMMO_COUNT) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 0;
        game.crew[0].ammo[weapon->ammo_id] = 3;
    }
    if (game_reload(&game, 0) != GAME_EVENT_CONFIRM ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_RELOAD ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    reload_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "reload")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 2;
    game.target_enemy = -1;
    game.player_x = 8;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 8;
    game.crew[0].battle_y = 5;
    game.crew[1].battle_x = 7;
    game.crew[1].battle_y = 7;
    game.crew[2].battle_x = 6;
    game.crew[2].battle_y = 4;
    game.enemies[0].archetype = 5;
    game.enemies[0].x = 9;
    game.enemies[0].y = 3;
    game.enemies[0].hp = game_content_enemy(5)->hp;
    game.enemies[0].max_hp = game_content_enemy(5)->hp;
    game.enemies[1].archetype = 2;
    game.enemies[1].x = 11;
    game.enemies[1].y = 6;
    game.enemies[1].hp = game_content_enemy(2)->hp - 8;
    game.enemies[1].max_hp = game_content_enemy(2)->hp;
    (void)memset(
        game.encounter_crew_offset_x, 0,
        sizeof game.encounter_crew_offset_x);
    (void)memset(
        game.encounter_crew_offset_y, 0,
        sizeof game.encounter_crew_offset_y);
    (void)memset(
        game.encounter_enemy_offset_x, 0,
        sizeof game.encounter_enemy_offset_x);
    (void)memset(
        game.encounter_enemy_offset_y, 0,
        sizeof game.encounter_enemy_offset_y);
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SUPPORT,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        CHUM_CREW_COUNT,
        1,
        -1,
        8,
        0,
        0,
        0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "Field support restores the wounded guard.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    support_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "support")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_NONE,
        CHUM_SPECIAL_APPLIED,
        0, -1, -1, -1, 0, 0, 0, 0
    };
    game.enemies[0].hp = 0;
    game.target_enemy = 1;
    (void)snprintf(
        game.message, sizeof game.message,
        "The defeated medic remains spatially readable.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    enemy_defeated_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "enemy-defeated")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE ||
        game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game_character_toggle_section(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.character_cursor = CHUM_DERIVED_SECURITY;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    character_derived_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "character-derived")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    if (hash != GAME_EXPECTED_RENDER_CRC ||
        recoil_hash != GAME_EXPECTED_RECOIL_RENDER_CRC ||
        enemy_attack_hash != GAME_EXPECTED_ENEMY_ATTACK_RENDER_CRC ||
        melee_hash != GAME_EXPECTED_MELEE_RENDER_CRC ||
        spell_hash != GAME_EXPECTED_SPELL_RENDER_CRC ||
        spell_resist_hash != GAME_EXPECTED_SPELL_RESIST_RENDER_CRC ||
        spell_reduced_hash != GAME_EXPECTED_SPELL_REDUCED_RENDER_CRC ||
        cyberware_hash != GAME_EXPECTED_CYBERWARE_RENDER_CRC ||
        cooldown_hash != GAME_EXPECTED_COOLDOWN_RENDER_CRC ||
        impact_reaction_hash !=
            GAME_EXPECTED_IMPACT_REACTION_RENDER_CRC ||
        reload_hash != GAME_EXPECTED_RELOAD_RENDER_CRC ||
        support_hash != GAME_EXPECTED_SUPPORT_RENDER_CRC ||
        enemy_defeated_hash !=
            GAME_EXPECTED_ENEMY_DEFEATED_RENDER_CRC ||
        world_hash != GAME_EXPECTED_WORLD_RENDER_CRC ||
        world_ambient_hash !=
            GAME_EXPECTED_WORLD_AMBIENT_RENDER_CRC ||
        world_occlusion_hash !=
            GAME_EXPECTED_WORLD_OCCLUSION_RENDER_CRC ||
        dialogue_hash != GAME_EXPECTED_DIALOGUE_RENDER_CRC ||
        matrix_hash != GAME_EXPECTED_MATRIX_RENDER_CRC ||
        brine_hash != GAME_EXPECTED_BRINE_RENDER_CRC ||
        sump_hash != GAME_EXPECTED_SUMP_RENDER_CRC ||
        cinder_hash != GAME_EXPECTED_CINDER_RENDER_CRC ||
        pale_hash != GAME_EXPECTED_PALE_RENDER_CRC ||
        glassbank_hash != GAME_EXPECTED_GLASSBANK_RENDER_CRC ||
        clinic_hash != GAME_EXPECTED_CLINIC_RENDER_CRC ||
        identity_hash != GAME_EXPECTED_IDENTITY_RENDER_CRC ||
        null_market_landmarks_hash !=
            GAME_EXPECTED_NULL_MARKET_LANDMARKS_RENDER_CRC ||
        null_market_landmarks_encounter_hash !=
            GAME_EXPECTED_NULL_MARKET_LANDMARKS_ENCOUNTER_CRC ||
        null_market_ferry_hash !=
            GAME_EXPECTED_NULL_MARKET_FERRY_RENDER_CRC ||
        interlude_hash != GAME_EXPECTED_INTERLUDE_RENDER_CRC ||
        act2_interlude_hash != GAME_EXPECTED_ACT2_INTERLUDE_RENDER_CRC ||
        new_game_hash != GAME_EXPECTED_NEW_GAME_RENDER_CRC ||
        onboarding_hash != GAME_EXPECTED_ONBOARDING_RENDER_CRC ||
        character_hash != GAME_EXPECTED_CHARACTER_RENDER_CRC ||
        character_derived_hash !=
            GAME_EXPECTED_CHARACTER_DERIVED_RENDER_CRC ||
        inventory_hash != GAME_EXPECTED_INVENTORY_RENDER_CRC ||
        vendor_hash != GAME_EXPECTED_VENDOR_RENDER_CRC ||
        services_hash != GAME_EXPECTED_SERVICES_RENDER_CRC ||
        safehouse_callback_hash !=
            GAME_EXPECTED_SAFEHOUSE_CALLBACK_RENDER_CRC ||
        terminal_hash != GAME_EXPECTED_TERMINAL_RENDER_CRC) {
        (void)fprintf(stderr,
                      "FAIL render hashes game=%s tactical=%08x/%08x "
                      "recoil=%08x/%08x "
                      "enemy-attack=%08x/%08x "
                      "melee=%08x/%08x "
                      "spell=%08x/%08x resist=%08x/%08x "
                      "spell-reduced=%08x/%08x "
                      "cyberware=%08x/%08x cooldown=%08x/%08x "
                      "impact=%08x/%08x reload=%08x/%08x "
                      "support=%08x/%08x defeated=%08x/%08x "
                      "world=%08x/%08x ambient=%08x/%08x "
                      "occlusion=%08x/%08x "
                      "dialogue=%08x/%08x matrix=%08x/%08x "
                      "brine=%08x/%08x sump=%08x/%08x cinder=%08x/%08x "
                      "pale=%08x/%08x glassbank=%08x/%08x "
                      "clinic=%08x/%08x identity=%08x/%08x "
                      "landmarks=%08x/%08x "
                      "landmark-encounter=%08x/%08x "
                      "ferry=%08x/%08x "
                      "interlude=%08x/%08x act2=%08x/%08x "
                      "new-game=%08x/%08x onboarding=%08x/%08x "
                      "character=%08x/%08x derived=%08x/%08x "
                      "inventory=%08x/%08x "
                      "vendor=%08x/%08x services=%08x/%08x "
                      "safehouse-callback=%08x/%08x "
                      "terminal=%08x/%08x\n",
                      GAME_PROFILE.id, GAME_EXPECTED_RENDER_CRC, hash,
                      GAME_EXPECTED_RECOIL_RENDER_CRC, recoil_hash,
                      GAME_EXPECTED_ENEMY_ATTACK_RENDER_CRC,
                      enemy_attack_hash,
                      GAME_EXPECTED_MELEE_RENDER_CRC, melee_hash,
                      GAME_EXPECTED_SPELL_RENDER_CRC, spell_hash,
                      GAME_EXPECTED_SPELL_RESIST_RENDER_CRC,
                      spell_resist_hash,
                      GAME_EXPECTED_SPELL_REDUCED_RENDER_CRC,
                      spell_reduced_hash,
                      GAME_EXPECTED_CYBERWARE_RENDER_CRC,
                      cyberware_hash,
                      GAME_EXPECTED_COOLDOWN_RENDER_CRC,
                      cooldown_hash,
                      GAME_EXPECTED_IMPACT_REACTION_RENDER_CRC,
                      impact_reaction_hash,
                      GAME_EXPECTED_RELOAD_RENDER_CRC, reload_hash,
                      GAME_EXPECTED_SUPPORT_RENDER_CRC, support_hash,
                      GAME_EXPECTED_ENEMY_DEFEATED_RENDER_CRC,
                      enemy_defeated_hash,
                      GAME_EXPECTED_WORLD_RENDER_CRC, world_hash,
                      GAME_EXPECTED_WORLD_AMBIENT_RENDER_CRC,
                      world_ambient_hash,
                      GAME_EXPECTED_WORLD_OCCLUSION_RENDER_CRC,
                      world_occlusion_hash,
                      GAME_EXPECTED_DIALOGUE_RENDER_CRC, dialogue_hash,
                      GAME_EXPECTED_MATRIX_RENDER_CRC, matrix_hash,
                      GAME_EXPECTED_BRINE_RENDER_CRC, brine_hash,
                      GAME_EXPECTED_SUMP_RENDER_CRC, sump_hash,
                      GAME_EXPECTED_CINDER_RENDER_CRC, cinder_hash,
                      GAME_EXPECTED_PALE_RENDER_CRC, pale_hash,
                      GAME_EXPECTED_GLASSBANK_RENDER_CRC, glassbank_hash,
                      GAME_EXPECTED_CLINIC_RENDER_CRC, clinic_hash,
                      GAME_EXPECTED_IDENTITY_RENDER_CRC, identity_hash,
                      GAME_EXPECTED_NULL_MARKET_LANDMARKS_RENDER_CRC,
                      null_market_landmarks_hash,
                      GAME_EXPECTED_NULL_MARKET_LANDMARKS_ENCOUNTER_CRC,
                      null_market_landmarks_encounter_hash,
                      GAME_EXPECTED_NULL_MARKET_FERRY_RENDER_CRC,
                      null_market_ferry_hash,
                      GAME_EXPECTED_INTERLUDE_RENDER_CRC, interlude_hash,
                      GAME_EXPECTED_ACT2_INTERLUDE_RENDER_CRC,
                      act2_interlude_hash,
                      GAME_EXPECTED_NEW_GAME_RENDER_CRC, new_game_hash,
                      GAME_EXPECTED_ONBOARDING_RENDER_CRC, onboarding_hash,
                      GAME_EXPECTED_CHARACTER_RENDER_CRC, character_hash,
                      GAME_EXPECTED_CHARACTER_DERIVED_RENDER_CRC,
                      character_derived_hash,
                      GAME_EXPECTED_INVENTORY_RENDER_CRC, inventory_hash,
                      GAME_EXPECTED_VENDOR_RENDER_CRC, vendor_hash,
                      GAME_EXPECTED_SERVICES_RENDER_CRC, services_hash,
                      GAME_EXPECTED_SAFEHOUSE_CALLBACK_RENDER_CRC,
                      safehouse_callback_hash,
                      GAME_EXPECTED_TERMINAL_RENDER_CRC, terminal_hash);
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    (void)printf("PASS render game=%s size=%dx%d tactical=%08x "
                 "recoil=%08x enemy-attack=%08x downed=%08x "
                 "melee=%08x "
                 "spell=%08x resist=%08x spell-reduced=%08x "
                 "cyberware=%08x cooldown=%08x "
                 "impact=%08x reload=%08x support=%08x defeated=%08x "
                 "world=%08x ambient=%08x occlusion=%08x "
                 "dialogue=%08x matrix=%08x "
                 "brine=%08x sump=%08x cinder=%08x pale=%08x "
                 "glassbank=%08x "
                 "clinic=%08x identity=%08x "
                 "landmarks=%08x landmark-encounter=%08x ferry=%08x "
                 "interlude=%08x act2=%08x new-game=%08x "
                 "onboarding=%08x character=%08x derived=%08x "
                 "inventory=%08x "
                 "vendor=%08x services=%08x safehouse-callback=%08x "
                 "terminal=%08x file=%s\n",
                 GAME_PROFILE.id, renderer.width, renderer.height, hash,
                 recoil_hash, enemy_attack_hash, downed_hash,
                 melee_hash,
                 spell_hash, spell_resist_hash, spell_reduced_hash,
                 cyberware_hash, cooldown_hash,
                 impact_reaction_hash, reload_hash, support_hash,
                 enemy_defeated_hash,
                 world_hash, world_ambient_hash, world_occlusion_hash,
                 dialogue_hash, matrix_hash,
                 brine_hash,
                 sump_hash, cinder_hash, pale_hash, glassbank_hash,
                 clinic_hash, identity_hash,
                 null_market_landmarks_hash,
                 null_market_landmarks_encounter_hash,
                 null_market_ferry_hash,
                 interlude_hash,
                 act2_interlude_hash, new_game_hash,
                 onboarding_hash, character_hash,
                 character_derived_hash, inventory_hash,
                 vendor_hash, services_hash, safehouse_callback_hash,
                 terminal_hash, path);
    ki_td_soft_renderer_destroy(&renderer);
    return EXIT_SUCCESS;
}
