/*
 * Genre contract selftest.
 */

#include "game_internal.h"

static void advance_ticks(game_state *game, uint32_t ticks)
{
    uint32_t tick;
    for (tick = 0u; tick < ticks; ++tick) game_update(game);
}

static bool message_hold_selftest(char *error, size_t error_size)
{
    static const char routine[] = "The courier spine marks Null Market.";
    game_state game;
    uint32_t hold = CHUM_MESSAGE_HOLD_TICKS +
        CHUM_MESSAGE_HOLD_TICKS_PER_CHARACTER *
        (uint32_t)(sizeof routine - 1u);
    bool fresh;
    bool held;

    game_init(&game);
    game.mode = GAME_MODE_WORLD;
    game.accessibility_text_speed = GAME_TEXT_SPEED_NORMAL;
    set_message(&game, routine);
    fresh = game_message_visible(&game);
    advance_ticks(&game, hold - 1u);
    held = game_message_visible(&game);
    advance_ticks(&game, 1u);
    if (!fresh || !held || game_message_visible(&game))
        return fail_test(error, error_size,
                         "traversal message does not clear after its hold");
    if (game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game_message_visible(&game))
        return fail_test(error, error_size,
                         "an ordinary step writes routine prose");
    set_message(&game, routine);
    if (!game_message_visible(&game))
        return fail_test(error, error_size,
                         "repeated traversal message is not shown again");
    (void)snprintf(game.message, sizeof game.message, "%s", "Door sealed.");
    fresh = game_message_visible(&game);
    advance_ticks(&game, 1u);
    if (!fresh || !game_message_visible(&game))
        return fail_test(error, error_size,
                         "directly written message is not shown");
    set_message(&game, routine);
    game.accessibility_text_speed = GAME_TEXT_SPEED_SLOW;
    advance_ticks(&game, hold);
    held = game_message_visible(&game);
    advance_ticks(&game, hold);
    if (!held || game_message_visible(&game))
        return fail_test(error, error_size,
                         "slow text speed does not double the hold");
    game.mode = GAME_MODE_ENCOUNTER;
    advance_ticks(&game, 4u * hold);
    if (!game_message_visible(&game))
        return fail_test(error, error_size,
                         "message clears outside ordinary traversal");
    game.mode = GAME_MODE_WORLD;
    if (!game_message_visible(&game))
        return fail_test(error, error_size,
                         "returning to traversal hides the last message");
    set_message(&game, "");
    if (game_message_visible(&game))
        return fail_test(error, error_size, "empty message is visible");
    return true;
}

bool game_genre_selftest(char *error, size_t error_size)
{
    game_state game;
    game_state restored;
    uint8_t payload[GAME_SAVE_BYTES];
    uint8_t v13[GAME_SAVE_BYTES];
    uint8_t v11[GAME_SAVE_BYTES];
    uint8_t v10[GAME_SAVE_BYTES];
    uint8_t v6[GAME_V6_BYTES];
    uint8_t v5[GAME_V5_BYTES];
    uint8_t v4[GAME_V5_BYTES];
    uint8_t v3[GAME_V5_BYTES];
    uint8_t v2[GAME_V2_BYTES];
    uint8_t legacy[GAME_LEGACY_BYTES] = {0};
    chum_shot_preview shot;
    int loyalty;
    int old_x;
    int enemy_hp;
    int attacker_index;
    int attacked_enemy;
    int tick;
    if (!game_content_validate(error, error_size)) return false;
    if (!message_hold_selftest(error, error_size)) return false;

    {
        int archetype_index;
        int physical_maxima[CHUM_STARTER_ARCHETYPE_COUNT] = {0};
        for (archetype_index = 0;
             archetype_index < CHUM_STARTER_ARCHETYPE_COUNT;
             ++archetype_index) {
            const chum_starter_archetype *archetype;
            chum_derived_stats derived;
            int step;
            game_begin_new_game(&game);
            for (step = 0; step < archetype_index; ++step)
                if (game_new_game_select(&game, 1) == GAME_EVENT_NONE)
                    return fail_test(
                        error, error_size,
                        "starter archetype selection did not move");
            archetype =
                game_content_starter_archetype(archetype_index);
            if (!archetype ||
                game.starter_archetype != archetype_index ||
                game.crew[0].weapon_id != archetype->weapon_id ||
                !game_derive_stats(&game.crew[0], &derived) ||
                game_new_game_confirm(&game) == GAME_EVENT_NONE ||
                game_new_game_confirm(&game) == GAME_EVENT_NONE ||
                game.onboarding_page != 2)
                return fail_test(
                    error, error_size,
                    "starter archetype onboarding is incomplete");
            physical_maxima[archetype_index] = derived.physical_max;
            if (game_tutorial_attempt(
                    &game,
                    (chum_tutorial_route)((archetype_index + 1) %
                                          CHUM_STARTER_ARCHETYPE_COUNT)) ==
                    GAME_EVENT_CINEMATIC ||
                game.mode != GAME_MODE_NEW_GAME)
                return fail_test(
                    error, error_size,
                    "off-specialty tutorial route passed unexpectedly");
            if (game_tutorial_attempt(
                    &game, (chum_tutorial_route)archetype_index) !=
                    GAME_EVENT_CINEMATIC ||
                game.mode != GAME_MODE_CINEMATIC ||
                !game.tutorial_complete ||
                !game_validate(&game, NULL, 0u))
                return fail_test(
                    error, error_size,
                    "starter archetype did not pass its tutorial route");
        }
        if (physical_maxima[0] == physical_maxima[1] ||
            physical_maxima[0] == physical_maxima[2] ||
            physical_maxima[1] == physical_maxima[2])
            return fail_test(
                error, error_size,
                "starter archetypes do not produce distinct derived builds");
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "character sheet did not open");
    game.crew[1].runner_state = CHUM_RUNNER_RECOVERING;
    game.crew[1].recovery_runs = 1;
    if (game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game.character_crew != 1 || game.active_crew != 0 ||
        game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game.character_crew != 2 || game.active_crew != 2)
        return fail_test(
            error, error_size,
            "character sheet selected an unavailable field leader");
    game.crew[0].advancement = 30;
    {
        int old_max = game.crew[0].max_hp;
        int old_firearms = game.crew[0].skills[CHUM_SKILL_FIREARMS];
        if (game_buy_attribute(
                &game, 0, CHUM_ATTRIBUTE_POWER) != GAME_EVENT_REWARD ||
            game.crew[0].max_hp <= old_max ||
            game_skill_upgrade_cost(
                &game.crew[0], CHUM_SKILL_FIREARMS) != -1 ||
            game_buy_skill(
                &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_CONFIRM ||
            game.crew[0].skills[CHUM_SKILL_FIREARMS] != old_firearms ||
            game_buy_attribute(
                &game, 0, CHUM_ATTRIBUTE_REFLEX) != GAME_EVENT_REWARD ||
            game_buy_skill(
                &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_REWARD ||
            game.crew[0].skills[CHUM_SKILL_FIREARMS] != old_firearms + 1 ||
            !game_validate_build(&game.crew[0], NULL, 0u))
            return fail_test(
                error, error_size,
                "advancement costs, cap, or prerequisite behavior failed");
    }
    if (game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "character sheet did not close");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_GHOST_WIRE))
        return fail_test(error, error_size,
                         "Ghost Wire starter build did not apply");
    game.active_crew = 0;
    game.area_id = 1;
    game.player_x = 14;
    game.player_y = 7;
    old_x = game.crew[0].hp;
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.matrix_operator != 0) {
        return fail_test(error, error_size,
                         "active Matrix specialist was not selected");
    }
    game.matrix_ice_id = CHUM_ICE_BLACK;
    game.matrix_ice_hp =
        game_content_matrix_ice(CHUM_ICE_BLACK)->integrity;
    matrix_turn(&game);
    if (game.crew[0].stun <= 0 || game.crew[0].hp != old_x)
        return fail_test(error, error_size,
                         "Matrix feedback did not use the Stun track");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_begin_encounter(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "Ember Seer combat setup failed");
    game.active_crew = 0;
    if (game_tactical_action(&game, CHUM_ACTION_ROLE) == GAME_EVENT_NONE ||
        game.crew[0].stun != 3)
        return fail_test(error, error_size,
                         "magic channeling did not apply deterministic drain");

    game_init(&game);
    game.crew[0].hp = 20;
    game.crew[1].edge = 0;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) == GAME_EVENT_NONE ||
        game.credits != 55 || game.crew[0].hp <= 20 ||
        game.crew[1].edge != 1)
        return fail_test(error, error_size,
                         "safehouse recovery service failed");

    game_init(&game);
    for (tick = 0; tick < 8; ++tick) {
        int damage = game_standard_attack_raw_damage(
            &game, CHUM_ROLE_STREET_SAMURAI);
        if (damage < 15 || damage > 18)
            return fail_test(error, error_size,
                             "Predator standard-attack range drifted");
    }

    game_init(&game);
    if (game_cinematic_start(&game, 0) != GAME_EVENT_CINEMATIC ||
        game.mode != GAME_MODE_CINEMATIC || game.cinematic_id != 0 ||
        game.cinematic_page != 0)
        return fail_test(error, error_size,
                         "new-campaign cinematic did not start");
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.cinematic_page != 1 ||
        game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.cinematic_page != 2 ||
        game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD ||
        (game.cinematic_seen_mask & cinematic_bit(0)) == 0u)
        return fail_test(error, error_size,
                         "cinematic manual advance did not complete");
    if (game_open_journal(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_JOURNAL ||
        game_journal_replay(&game) != GAME_EVENT_CINEMATIC ||
        game.cinematic_return_mode != GAME_MODE_JOURNAL ||
        game_cinematic_toggle_reduced_motion(&game) == GAME_EVENT_NONE ||
        !game.cinematic_reduced_motion)
        return fail_test(error, error_size,
                         "cinematic journal replay or reduced motion failed");
    game.cinematic_page = 1;
    game.cinematic_elapsed_ticks = 17u;
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        restored.mode != GAME_MODE_CINEMATIC ||
        restored.cinematic_id != 0 || restored.cinematic_page != 1 ||
        restored.cinematic_elapsed_ticks != 17u ||
        !restored.cinematic_reduced_motion ||
        restored.cinematic_return_mode != GAME_MODE_JOURNAL)
        return fail_test(error, error_size,
                         "cinematic save-safe page state failed");
    if (game_cinematic_skip(&restored) == GAME_EVENT_NONE ||
        restored.mode != GAME_MODE_JOURNAL ||
        game_back(&restored) == GAME_EVENT_NONE ||
        restored.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "cinematic replay did not return through journal");

    game_init(&game);
    if (game_cinematic_start(&game, 1) != GAME_EVENT_CINEMATIC ||
        game_cinematic_set_skip_held(&game, true) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "cinematic hold-to-skip did not arm");
    for (tick = 0; tick < CHUM_CINEMATIC_SKIP_TICKS; ++tick)
        game_update(&game);
    if (game.mode != GAME_MODE_WORLD ||
        (game.cinematic_seen_mask & cinematic_bit(1)) == 0u)
        return fail_test(error, error_size,
                         "cinematic hold-to-skip did not complete");

    game_init(&game);
    game.area_id = 1; game.player_x = 5; game.player_y = 1;
    if (game_action(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD || game.dialogue_flags != 0u)
        return fail_test(error, error_size,
                         "out-of-sequence fixer was not gated");

    game_init(&game);
    game.player_x = 4; game.player_y = 1;
    if (game_action(&game) == GAME_EVENT_NONE || game.mode != GAME_MODE_DIALOGUE)
        return fail_test(error, error_size, "dialogue did not open");
    loyalty = game.crew[CHUM_ROLE_DECKER].loyalty;
    if (game_dialogue_choice(&game, true) == GAME_EVENT_NONE ||
        game.mission_id != 0 || game.mission_phase != 1 ||
        game.crew[CHUM_ROLE_DECKER].loyalty <= loyalty ||
        game_dialogue_recorded_choice(&game, 0) != 0 ||
        (game.clue_mask & UINT32_C(1)) == 0u ||
        (game.contact_mask & (UINT32_C(1) << 1)) == 0u ||
        (game.map_mask & (UINT32_C(1) << 2)) == 0u ||
        game.story_contract.state != CHUM_CONTRACT_ACTIVE)
        return fail_test(error, error_size, "loyalty/mission choice failed");
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        (restored.clue_mask & UINT32_C(1)) == 0u ||
        (restored.contact_mask & (UINT32_C(1) << 1)) == 0u ||
        (restored.map_mask & (UINT32_C(1) << 2)) == 0u ||
        game_dialogue_recorded_choice(&restored, 0) != 0 ||
        !game_contact_available(&restored, 1))
        return fail_test(
            error, error_size,
            "dialogue contact, destination, or run source did not persist");
    if (game_equip(&game, 0, CHUM_SLOT_WEAPON, 2))
        return fail_test(error, error_size,
                         "runner equipped gear owned by another member");
    game.crew[0].owned_equipment_mask |= equipment_bit(2);
    game.crew[0].weapon_ammo[2] =
        game_content_equipment(2)->magazine;
    game.crew[0].ammo[game_content_equipment(2)->ammo_id] =
        game_content_ammo(game_content_equipment(2)->ammo_id)->bundle;
    if (!game_equip(&game, 0, CHUM_SLOT_WEAPON, 2) ||
        game.crew[0].weapon_id != 2 ||
        game_equip(&game, 0, CHUM_SLOT_ARMOR, 2))
        return fail_test(error, error_size, "loadout validation failed");

    game.mission_phase = 2;
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "encounter did not start");
    old_x = game.crew[game.active_crew].battle_x;
    if (game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game.crew[game.active_crew].battle_x != old_x + 1 ||
        game.action_points != 2)
        return fail_test(error, error_size, "spatial AP movement failed");
    game.enemies[game.target_enemy].x = 5;
    game.enemies[game.target_enemy].y = 1;
    enemy_hp = game.enemies[game.target_enemy].hp;
    if (game_tactical_action(&game, CHUM_ACTION_AIM) == GAME_EVENT_NONE ||
        game.enemies[game.target_enemy].hp != enemy_hp ||
        game.standard_aim_actor != game.active_crew ||
        game.standard_aim_target != game.target_enemy ||
        game.action_points != 2 ||
        !game_standard_attack_preview(
            &game, game.active_crew, game.target_enemy, &shot) ||
        !shot.can_fire || shot.hit_chance <= 0 ||
        shot.damage_min > shot.damage_max)
        return fail_test(error, error_size, "ranged aim did not lock");
    old_x = game.crew[game.active_crew].battle_x;
    if (game_move(&game, 1, 0) != GAME_EVENT_NONE ||
        game.crew[game.active_crew].battle_x != old_x ||
        game.action_points != 2 ||
        game.standard_aim_actor != game.active_crew)
        return fail_test(error, error_size,
                         "aim mode allowed accidental tactical movement");
    attacker_index = game.active_crew;
    attacked_enemy = game.target_enemy;
    game.rng = UINT32_C(1);
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) == GAME_EVENT_NONE ||
        game.enemies[attacked_enemy].hp >= enemy_hp ||
        game.standard_attack_ticks != 12 ||
        game.standard_attack_actor != attacker_index)
        return fail_test(error, error_size, "ranged/LOS attack failed");
    game_update(&game);
    if (game.standard_attack_ticks != 11)
        return fail_test(error, error_size,
                         "standard-attack pose did not advance");
    if (game_tactical_action(&game, CHUM_ACTION_TARGET) == GAME_EVENT_NONE ||
        game.target_enemy != 1)
        return fail_test(error, error_size, "target cycling failed");
    if (game_tactical_action(&game, CHUM_ACTION_AIM) == GAME_EVENT_NONE ||
        game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_ENCOUNTER ||
        game.standard_aim_actor != -1)
        return fail_test(error, error_size,
                         "Escape did not cancel targeting before withdrawal");

    game_init(&game);
    (void)game_begin_encounter(&game);
    game.active_crew = CHUM_ROLE_DECKER;
    enemy_hp = game.enemies[0].hp;
    if (game_tactical_action(&game, CHUM_ACTION_ROLE) == GAME_EVENT_NONE ||
        game.trace == 0 || game.enemy_disabled_turns != 1 ||
        game.enemies[0].status != CHUM_STATUS_JAMMED ||
        game.enemies[0].hp >= enemy_hp)
        return fail_test(error, error_size, "physical/matrix coordination failed");

    game_init(&game);
    (void)game_begin_encounter(&game);
    if (game_tactical_action(&game, CHUM_ACTION_OVERWATCH) == GAME_EVENT_NONE ||
        game.crew[0].overwatch != 1 || game.action_points != 1)
        return fail_test(error, error_size, "overwatch failed");
    game.crew[0].hp -= 20;
    if (game_tactical_action(&game, CHUM_ACTION_ITEM) == GAME_EVENT_NONE ||
        game.inventory[0] != 1)
        return fail_test(error, error_size, "inventory use failed");

    game_init(&game);
    game.mission_id = 0;
    (void)game_begin_encounter(&game);
    game.crew_posture[1] = CHUM_POSTURE_HOLD;
    game.crew_posture[2] = CHUM_POSTURE_HOLD;
    game.enemy_count = 1;
    game.enemies[0].archetype = 0;
    game.enemies[0].morale = game_content_enemy(0)->morale;
    game.enemies[0].x = 4;
    game.enemies[0].y = 6;
    game.crew[0].battle_x = 4;
    game.crew[0].battle_y = 2;
    old_x = game.enemies[0].x;
    move_enemy_toward(&game, 0, 0, -1);
    if (game.enemies[0].x == old_x && game.enemies[0].y == 6)
        return fail_test(error, error_size,
                         "hostile pathfinding stalled behind cover");
    game.enemies[0].x = 4;
    game.enemies[0].y = 2;
    game.crew[0].battle_x = game.player_x;
    game.crew[0].battle_y = game.player_y;
    game.enemies[0].status = CHUM_STATUS_SUPPRESSED;
    enemy_hp = game.crew[0].hp;
    enemy_turn(&game);
    if (game.crew[0].hp != enemy_hp ||
        game.enemies[0].status != CHUM_STATUS_CLEAR)
        return fail_test(error, error_size,
                         "suppression did not cancel the hostile action");
    game.enemies[0].status = CHUM_STATUS_CLEAR;
    enemy_turn(&game);
    if (game.enemy_attack_ticks != CHUM_ENEMY_ATTACK_TICKS ||
        game.enemy_attack_actor != 0 ||
        game.enemy_attack_target < 0 ||
        game.enemy_attack_target >= CHUM_CREW_COUNT ||
        game.enemy_attack_damage < 1)
        return fail_test(error, error_size,
                         "hostile damage did not expose its attack pose");
    if (!game_validate(&game, NULL, 0u))
        return fail_test(error, error_size,
                         "hostile attack presentation invalidated combat");
    (void)game_standard_attack_aim(&game, game.active_crew,
                                   game.target_enemy);
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.standard_aim_actor != -1 || game.enemy_attack_ticks != 0 ||
        !game_validate(&game, NULL, 0u) ||
        game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_ENCOUNTER)
        return fail_test(error, error_size,
                         "combat-linked matrix entry retained attack poses");

    game_init(&game);
    game.mission_id = 0;
    game.mission_phase = 2;
    (void)game_begin_encounter(&game);
    if (escape_encounter(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD || game.mission_phase != 1)
        return fail_test(error, error_size,
                         "withdrawal left the contract encounter unrestartable");
    game.mission_phase = 2;
    restore_crew_after_failure(&game);
    if (game.mission_phase != 1)
        return fail_test(error, error_size,
                         "crew wipe left the contract encounter unrestartable");

    game_init(&game);
    (void)game_begin_encounter(&game);
    game.crew[CHUM_ROLE_DECKER].hp = 0;
    finish_encounter(&game);
    if (game.crew[CHUM_ROLE_DECKER].hp !=
            game.crew[CHUM_ROLE_DECKER].max_hp / 4 ||
        game.crew[CHUM_ROLE_DECKER].runner_state !=
            CHUM_RUNNER_RECOVERING ||
        game.crew[CHUM_ROLE_DECKER].recovery_runs != 1)
        return fail_test(error, error_size,
                         "victory did not stabilize a downed decker");

    game_init(&game);
    game.area_id = 1; game.player_x = 14; game.player_y = 7;
    game.map_mask |= UINT32_C(1) << 1;
    game.mission_id = 1; game.mission_phase = 3;
    (void)game_contract_begin_story(&game, game.mission_id);
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX)
        return fail_test(error, error_size, "matrix entry failed");
    if (!complete_matrix_objective_script(&game) ||
        game.mission_phase != 4 || !game.extraction_ready)
        return fail_test(error, error_size, "matrix objective failed");

    game.stash_ammo[2] = 17;
    game.crew[1].ammo[1] = 19;
    game.crew[1].deck_condition = 77;
    game.crew[1].owned_equipment_mask |=
        equipment_bit(12) | equipment_bit(32) | equipment_bit(50);
    game.crew[1].weapon_ammo[12] = 5;
    game.crew[1].installed_cyberware_mask |= equipment_bit(50);
    game.crew[1].integrated_cyberware_mask |= equipment_bit(50);
    game.crew[1].cyberware_id = 50;
    game.stash_equipment_mask |= equipment_bit(38);
    sync_member_derived(&game.crew[1], false);
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        restored.mission_phase != game.mission_phase ||
        restored.inventory[0] != game.inventory[0] ||
        restored.stash_ammo[2] != 17 ||
        restored.crew[1].ammo[1] != 19 ||
        restored.crew[1].deck_condition != 77 ||
        restored.crew[1].deck_id != game.crew[1].deck_id ||
        restored.crew[1].program_library_mask !=
            game.crew[1].program_library_mask ||
        restored.matrix_system_id != game.matrix_system_id ||
        restored.crew[1].owned_equipment_mask !=
            game.crew[1].owned_equipment_mask ||
        restored.crew[1].weapon_ammo[12] != 5 ||
        restored.crew[1].installed_cyberware_mask !=
            game.crew[1].installed_cyberware_mask ||
        restored.crew[1].integrated_cyberware_mask !=
            game.crew[1].integrated_cyberware_mask ||
        restored.stash_equipment_mask != game.stash_equipment_mask)
        return fail_test(error, error_size, "v16 save round-trip failed");
    (void)memcpy(v13, payload, sizeof v13);
    put_u32(v13 + 4u, GAME_V13_VERSION);
    (void)memset(v13 + GAME_V13_STATE_BYTES, 0,
                 GAME_SAVE_BYTES - GAME_V13_STATE_BYTES);
    if (!game_save_decode(&restored, v13, sizeof v13) ||
        (restored.crew[1].owned_equipment_mask &
         ~((UINT64_C(1) << GAME_V13_EQUIPMENT_COUNT) -
           UINT64_C(1))) != 0u ||
        restored.crew[1].weapon_ammo[12] != 0 ||
        (restored.stash_equipment_mask &
         equipment_bit(38)) != 0u)
        return fail_test(error, error_size, "v13 migration failed");
    (void)memcpy(v11, payload, sizeof v11);
    collapse_current_contact_reputation(v11);
    put_u32(v11 + 4u, GAME_V11_VERSION);
    (void)memset(v11 + GAME_V11_STATE_BYTES, 0,
                 GAME_SAVE_BYTES - GAME_V11_STATE_BYTES);
    if (!game_save_decode(&restored, v11, sizeof v11) ||
        restored.crew[CHUM_ROLE_DECKER].deck_id !=
            game.crew[CHUM_ROLE_DECKER].deck_id ||
        restored.matrix_system_id != game.matrix_system_id ||
        restored.dialogue_choice_history != 0u)
        return fail_test(error, error_size, "v11 migration failed");
    (void)memcpy(v10, payload, sizeof v10);
    collapse_current_contact_reputation(v10);
    put_u32(v10 + 4u, GAME_V10_VERSION);
    (void)memset(v10 + GAME_V10_STATE_BYTES, 0,
                 GAME_SAVE_BYTES - GAME_V10_STATE_BYTES);
    if (!game_save_decode(&restored, v10, sizeof v10) ||
        restored.crew[CHUM_ROLE_DECKER].deck_id != 2 ||
        restored.crew[CHUM_ROLE_DECKER].active_program_mask == 0u)
        return fail_test(error, error_size, "v10 migration failed");
    (void)memcpy(v6, payload, sizeof v6);
    put_u32(v6 + 4u, GAME_V6_VERSION);
    (void)memset(v6 + GAME_V6_STATE_BYTES, 0,
                 GAME_V6_BYTES - GAME_V6_STATE_BYTES);
    if (!game_save_decode(&restored, v6, sizeof v6) ||
        restored.mission_phase != game.mission_phase ||
        restored.stash_ammo[0] != game_content_ammo(0)->bundle ||
        restored.crew[0].weapon_ammo[restored.crew[0].weapon_id] <= 0 ||
        restored.crew[0].deck_condition !=
            game_content_cyberdeck(0)->max_condition)
        return fail_test(error, error_size, "v6 migration failed");
    (void)memcpy(v5, payload, sizeof v5);
    put_u32(v5 + 4u, GAME_V5_VERSION);
    (void)memset(v5 + GAME_V5_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V5_STATE_BYTES);
    if (!game_save_decode(&restored, v5, sizeof v5) ||
        restored.mission_phase != game.mission_phase ||
        restored.starter_archetype != CHUM_ARCHETYPE_IRON_JACKAL ||
        restored.crew[0].max_stun < 1)
        return fail_test(error, error_size, "v5 migration failed");
    (void)memcpy(v4, payload, sizeof v4);
    put_u32(v4 + 4u, GAME_V4_VERSION);
    (void)memset(v4 + GAME_V4_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V4_STATE_BYTES);
    if (!game_save_decode(&restored, v4, sizeof v4) ||
        restored.mission_phase != game.mission_phase ||
        restored.interlude_id != -1)
        return fail_test(error, error_size, "v4 migration failed");
    (void)memcpy(v3, payload, sizeof v3);
    put_u32(v3 + 4u, GAME_V3_VERSION);
    (void)memset(v3 + GAME_V3_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V3_STATE_BYTES);
    if (!game_save_decode(&restored, v3, sizeof v3) ||
        restored.cinematic_seen_mask != 0u ||
        restored.cinematic_id != -1)
        return fail_test(error, error_size, "v3 migration failed");

    game_init(&game);
    game.mission_stage = 3;
    game.cinematic_seen_mask = cinematic_bit(3);
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES)
        return fail_test(error, error_size,
                         "act-break migration fixture did not encode");
    (void)memcpy(v4, payload, sizeof v4);
    put_u32(v4 + 4u, GAME_V4_VERSION);
    (void)memset(v4 + GAME_V4_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V4_STATE_BYTES);
    if (!game_save_decode(&game, v4, sizeof v4) ||
        game.mode != GAME_MODE_INTERLUDE || game.interlude_id != 0 ||
        game.interlude_page != 0 ||
        game_interlude_advance(&game) == GAME_EVENT_NONE ||
        game.interlude_page != 1 ||
        game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        restored.mode != GAME_MODE_INTERLUDE ||
        restored.interlude_page != 1)
        return fail_test(error, error_size,
                         "v4 act-break migration or v7 interlude resume failed");
    while (restored.mode == GAME_MODE_INTERLUDE)
        (void)game_interlude_advance(&restored);
    if (restored.mode != GAME_MODE_CINEMATIC ||
        restored.cinematic_id != 9)
        return fail_test(error, error_size,
                         "LOW TIDE interlude did not trigger Voss Calls");

    game_init(&game);
    game.mission_stage = 6;
    if (game_cinematic_start(&game, 6) != GAME_EVENT_CINEMATIC)
        return fail_test(error, error_size,
                         "Act II settlement cinematic did not start");
    game.cinematic_page =
        (int)game_content_cinematic(6)->caption_count - 1;
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INTERLUDE || game.interlude_id != 1)
        return fail_test(error, error_size,
                         "Act II break interlude did not start");
    game.interlude_page =
        (int)game_content_interlude(1)->page_count - 1;
    if (game_interlude_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD || game.interlude_id != -1)
        return fail_test(error, error_size,
                         "terminal Act II interlude did not return to the world");

    game_init(&game);
    game.area_id = 4;
    game.mission_stage = 4;
    game.mission_id = 4;
    game.mission_phase = 4;
    game.extraction_ready = 1;
    game.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    game.consequence_flags = UINT32_C(1) << 4;
    if (!game_contract_begin_story(&game, game.mission_id))
        return fail_test(error, error_size,
                         "evacuated Sump vote contract did not start");
    game_contract_story_objective(
        &game,
        game.story_contract.objective_mask &
            ~((uint32_t)CHUM_OBJECTIVE_EXTRACT),
        CHUM_OUTCOME_NONE);
    if (!complete_mission(&game) || game.mission_stage != 5 ||
        game.mission_id != -1 || game.mode != GAME_MODE_WORLD ||
        (game.cinematic_seen_mask &
         cinematic_bit(game_content_mission(4)->cinematic_id)) != 0u ||
        !game_validate(&game, error, error_size))
        return fail_test(error, error_size,
                         "evacuated Sump vote fired the held-vote cinematic");

    payload[4] = UINT8_C(99);
    if (game_save_decode(&restored, payload, sizeof payload))
        return fail_test(error, error_size, "unknown save version accepted");
    if (game_save_decode(&restored, payload, sizeof payload - 4u))
        return fail_test(error, error_size, "truncated v7 save accepted");
    payload[4] = (uint8_t)GAME_SAVE_VERSION;
    payload[GAME_SAVE_BYTES - 1u] = UINT8_C(1);
    if (game_save_decode(&restored, payload, sizeof payload))
        return fail_test(error, error_size, "nonzero v7 reserved data accepted");
    create_v2_fixture(v2);
    if (!game_save_decode(&restored, v2, sizeof v2) ||
        restored.credits != 123 || restored.reputation != 2 ||
        restored.crew[1].weapon_id != 1)
        return fail_test(error, error_size, "v2 migration failed");
    put_u32(legacy, GAME_LEGACY_MAGIC);
    put_u32(legacy + 4u, UINT32_C(1));
    put_u32(legacy + 8u, UINT32_C(2));
    put_u32(legacy + 12u, UINT32_C(2));
    put_u32(legacy + 16u, UINT32_C(80));
    put_u32(legacy + 20u, UINT32_C(3));
    put_u32(legacy + 24u, UINT32_C(99));
    put_u32(legacy + 28u, UINT32_C(2));
    put_u32(legacy + 32u, UINT32_C(12));
    put_u32(legacy + 36u, UINT32_C(7));
    if (!game_save_decode(&restored, legacy, sizeof legacy) ||
        restored.credits != 99 || restored.reputation != 2)
        return fail_test(error, error_size, "v1 migration failed");
    if (error && error_size) error[0] = '\0';
    return true;
}
