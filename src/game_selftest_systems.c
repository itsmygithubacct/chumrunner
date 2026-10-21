/*
 * Recovery economy, special capability, content breadth, special
 * feedback, and Matrix selftests.
 */

#include "game_internal.h"

bool game_recovery_economy_selftest(
    char *error, size_t error_size,
    chum_recovery_economy_report *report)
{
    enum {
        RECOVERY_SOAK_PROFILES = 3,
        RECOVERY_SOAK_CYCLES_PER_PROFILE = 256
    };
    chum_recovery_economy_report result = {0};
    game_state game;
    game_state restored;
    const chum_item *medpatch = game_content_item(0);
    const chum_spell *healing_spell = game_content_spell(2);
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    int profile;
    int cycle;
    int index;
    int hp_before;
    int stun_before;
    int credits_before;
    int hour_before;
    int armor_before;
    int armor_id_before;
    uint64_t owned_armor_before;

    if (!medpatch || strcmp(medpatch->id, "medpatch") != 0 ||
        medpatch->power != 30 || medpatch->price != 18 ||
        !healing_spell ||
        strcmp(healing_spell->id, "stitch-light") != 0 ||
        healing_spell->role != CHUM_SPELL_HEALING ||
        healing_spell->drain <= 0 || healing_spell->price != 80)
        return fail_test(
            error, error_size,
            "recovery fixture content differs from its priced healing routes");

    game_init(&game);
    game.crew[0].hp =
        maximum_int(1, game.crew[0].max_hp - medpatch->power - 5);
    game.crew[0].inventory[0] = 1;
    hp_before = game.crew[0].hp;
    if (game_inventory_use(&game, 0, 0) != GAME_EVENT_REWARD ||
        game.crew[0].inventory[0] != 0 ||
        game.crew[0].hp !=
            minimum_int(game.crew[0].max_hp, hp_before + medpatch->power))
        return fail_test(
            error, error_size,
            "finite medpatch healing did not consume its owned item");
    result.healing_routes++;
    result.resource_cost_checks++;

    game_init(&game);
    if (!apply_starter_archetype(
            &game, CHUM_ARCHETYPE_EMBER_SEER))
        return fail_test(
            error, error_size,
            "healing spell recovery fixture did not load");
    game.crew[0].known_spell_mask |= spell_bit(2);
    game.crew[0].active_spell = 2;
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size,
            "healing spell recovery fixture did not enter combat");
    game.active_crew = 0;
    game.crew[0].hp =
        maximum_int(1, game.crew[0].max_hp - healing_spell->potency);
    hp_before = game.crew[0].hp;
    stun_before = game.crew[0].stun;
    if (game_spell_cast(&game, 0) != GAME_EVENT_HIT ||
        game.crew[0].hp <= hp_before ||
        game.crew[0].stun <= stun_before)
        return fail_test(
            error, error_size,
            "healing spell did not exchange Stun drain for physical recovery");
    result.healing_routes++;
    result.resource_cost_checks++;

    game_init(&game);
    game.credits = CHUM_RECOVERY_REST_COST;
    game.crew[0].hp = 1;
    hp_before = game.crew[0].hp;
    hour_before = game.campaign_hour;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) == GAME_EVENT_NONE ||
        game.credits != 0 ||
        game.campaign_hour !=
            hour_before + CHUM_RECOVERY_REST_HOURS ||
        game.crew[0].hp <= hp_before)
        return fail_test(
            error, error_size,
            "safehouse rest did not charge credits and campaign time");
    result.healing_routes++;
    result.resource_cost_checks++;

    game_init(&game);
    game.credits = CHUM_RECOVERY_CLINIC_COST;
    game.crew[1].hp = 1;
    game.crew[1].stun = maximum_int(0, game.crew[1].max_stun - 1);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_CLINIC, 1) != GAME_EVENT_REWARD ||
        game.credits != 0 ||
        game.crew[1].hp != game.crew[1].max_hp ||
        game.crew[1].stun != 0 ||
        game.crew[1].runner_state != CHUM_RUNNER_ACTIVE)
        return fail_test(
            error, error_size,
            "trauma clinic did not charge for full single-runner recovery");
    result.healing_routes++;
    result.resource_cost_checks++;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size,
            "victory stabilization fixture did not enter combat");
    game.crew[1].hp = 0;
    game.crew[1].stun = game.crew[1].max_stun;
    game.crew[1].runner_state = CHUM_RUNNER_INCAPACITATED;
    game.crew[1].recovery_runs = 0;
    game.enemy_count = 0;
    finish_encounter(&game);
    if (game.crew[1].runner_state != CHUM_RUNNER_RECOVERING ||
        game.crew[1].hp != maximum_int(1, game.crew[1].max_hp / 4) ||
        game.crew[1].stun !=
            minimum_int(
                game.crew[1].max_stun - 1,
                game.crew[1].max_stun / 2) ||
        game.crew[1].recovery_runs != 1)
        return fail_test(
            error, error_size,
            "encounter victory did not stabilize a persistent wound");
    result.stabilization_paths++;
    result.persistent_wound_checks += 4;
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        restored.crew[1].runner_state != CHUM_RUNNER_RECOVERING ||
        restored.crew[1].hp != game.crew[1].hp ||
        restored.crew[1].stun != game.crew[1].stun ||
        restored.crew[1].recovery_runs != 1 ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "persistent recovery wound did not round-trip canonically");
    result.roundtrips++;

    game_init(&game);
    game.credits = 0;
    game.reputation = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        game.crew[index].hp = 0;
        game.crew[index].stun = game.crew[index].max_stun;
        game.crew[index].runner_state = CHUM_RUNNER_INCAPACITATED;
        game.crew[index].recovery_runs = 0;
    }
    hour_before = game.campaign_hour;
    restore_crew_after_failure(&game);
    if (!crew_alive(&game) || game.credits != 0 ||
        game.campaign_hour !=
            hour_before + CHUM_RECOVERY_WIPE_HOURS)
        return fail_test(
            error, error_size,
            "zero-credit crew loss did not reach its time-costed recovery");
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (game.crew[index].runner_state != CHUM_RUNNER_ACTIVE ||
            game.crew[index].hp !=
                maximum_int(1, game.crew[index].max_hp / 2) ||
            game.crew[index].stun != game.crew[index].max_stun / 2)
            return fail_test(
                error, error_size,
                "crew-loss recovery erased or failed to stabilize its wound");
    result.stabilization_paths++;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size,
            "static armor fixture did not enter combat");
    armor_before = member_armor(&game.crew[0]);
    armor_id_before = game.crew[0].armor_id;
    owned_armor_before = game.crew[0].owned_equipment_mask;
    hp_before = game.crew[0].hp;
    damage_crew(&game, 0, 0, armor_before + 5);
    if (game.crew[0].hp >= hp_before ||
        member_armor(&game.crew[0]) != armor_before ||
        game.crew[0].armor_id != armor_id_before ||
        game.crew[0].owned_equipment_mask != owned_armor_before)
        return fail_test(
            error, error_size,
            "static armor mitigation unexpectedly degraded after damage");
    result.static_armor_checks++;

    result.soak_profiles = RECOVERY_SOAK_PROFILES;
    for (profile = 0; profile < RECOVERY_SOAK_PROFILES; ++profile) {
        for (cycle = 0;
             cycle < RECOVERY_SOAK_CYCLES_PER_PROFILE; ++cycle) {
            game_init(&game);
            game.credits =
                profile == 0 ? 0 :
                (profile == 1 ?
                 CHUM_RECOVERY_REST_COST :
                 CHUM_RECOVERY_CLINIC_COST);
            game.reputation = 0;
            for (index = 0; index < CHUM_CREW_COUNT; ++index) {
                game.crew[index].hp = 0;
                game.crew[index].stun = game.crew[index].max_stun;
                game.crew[index].runner_state =
                    CHUM_RUNNER_INCAPACITATED;
                game.crew[index].recovery_runs = 0;
            }
            credits_before = game.credits;
            hour_before = game.campaign_hour;
            restore_crew_after_failure(&game);
            if (!crew_alive(&game) ||
                game.credits != credits_before ||
                game.campaign_hour !=
                    hour_before + CHUM_RECOVERY_WIPE_HOURS)
                return fail_test(
                    error, error_size,
                    "recovery soak found free healing or a crew-loss soft lock");
            result.soak_cycles++;
            result.costed_recoveries++;
            if (profile == 0) {
                if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
                    return fail_test(
                        error, error_size,
                        "zero-credit recovery could not resume playable work");
                result.zero_credit_recoveries++;
            } else if (game_open_services(&game) == GAME_EVENT_NONE) {
                return fail_test(
                    error, error_size,
                    "post-loss paid recovery services were unreachable");
            } else if (profile == 1) {
                if (game_service_purchase(
                        &game, CHUM_SERVICE_REST, 0) ==
                        GAME_EVENT_NONE ||
                    game.credits != 0 ||
                    game.campaign_hour !=
                        hour_before + CHUM_RECOVERY_WIPE_HOURS +
                        CHUM_RECOVERY_REST_HOURS)
                    return fail_test(
                        error, error_size,
                        "rest-profile recovery soak escaped its costs");
            } else if (game_service_purchase(
                           &game, CHUM_SERVICE_CLINIC, 0) !=
                           GAME_EVENT_REWARD ||
                       game.credits != 0 ||
                       game.crew[0].hp != game.crew[0].max_hp) {
                return fail_test(
                    error, error_size,
                    "clinic-profile recovery soak escaped its costs");
            }
        }
    }

    if (result.healing_routes != 4 ||
        result.stabilization_paths != 2 ||
        result.persistent_wound_checks != 4 ||
        result.resource_cost_checks != 4 ||
        result.soak_profiles != 3 ||
        result.soak_cycles != 768 ||
        result.zero_credit_recoveries != 256 ||
        result.costed_recoveries != 768 ||
        result.static_armor_checks != 1 ||
        result.roundtrips != 1)
        return fail_test(
            error, error_size,
            "recovery-economy acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_special_selftest(char *error, size_t error_size)
{
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    chum_derived_stats before;
    chum_derived_stats after;
    uint32_t all_spells =
        (UINT32_C(1) << CHUM_SPELL_COUNT) - UINT32_C(1);
    int move_x;
    int move_y;
    int base_armor;
    int base_magic;
    int credits;
    int hp;
    int rating;
    int index;
    int spell_role_counts[6] = {0, 0, 0, 0, 0, 0};

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        !game_derive_stats(&game.crew[0], &before))
        return fail_test(error, error_size, "cyberware fixture failed");
    game.credits = 9999;
    game.crew[0].owned_equipment_mask |=
        equipment_bit(5) | equipment_bit(6) |
        equipment_bit(9) | equipment_bit(11);
    base_armor = member_armor(&game.crew[0]);
    base_magic = game_magic_rating(&game.crew[0]);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_cyberware_install(&game, 0, 9) != GAME_EVENT_REWARD ||
        game_cyberware_install(&game, 0, 11) != GAME_EVENT_REWARD ||
        game_cyberware_install(&game, 0, 6) != GAME_EVENT_REWARD ||
        game_cyberware_capacity_used(&game.crew[0]) !=
            CHUM_CYBERWARE_CAPACITY ||
        !game_derive_stats(&game.crew[0], &after) ||
        member_armor(&game.crew[0]) <= base_armor ||
        after.initiative <= before.initiative ||
        after.security_score <= before.security_score ||
        game_magic_rating(&game.crew[0]) != base_magic - 12)
        return fail_test(
            error, error_size,
            "cyberware capacity, effects, or magic tradeoff failed");
    credits = game.credits;
    if (game_cyberware_install(&game, 0, 5) != GAME_EVENT_CONFIRM ||
        game.credits != credits ||
        (game.crew[0].installed_cyberware_mask &
         equipment_bit(5)) != 0u)
        return fail_test(
            error, error_size,
            "over-capacity cyberware was not rejected without charge");
    if (game_cyberware_remove(&game, 0, 6) != GAME_EVENT_REWARD ||
        game_cyberware_capacity_used(&game.crew[0]) != 3 ||
        game_magic_rating(&game.crew[0]) != base_magic - 12 ||
        (game.crew[0].integrated_cyberware_mask &
         equipment_bit(6)) == 0u)
        return fail_test(
            error, error_size,
            "cyberware removal erased lasting integration strain");
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        restored.crew[0].installed_cyberware_mask !=
            game.crew[0].installed_cyberware_mask ||
        restored.crew[0].integrated_cyberware_mask !=
            game.crew[0].integrated_cyberware_mask ||
        game_magic_rating(&restored.crew[0]) !=
            game_magic_rating(&game.crew[0]) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "cyberware clinic state did not round-trip canonically");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER))
        return fail_test(error, error_size, "spell fixture failed");
    game.credits = 9999;
    if (game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size, "spell training did not open");
    for (index = 0; index < CHUM_SPELL_COUNT; ++index) {
        const chum_spell *spell = game_content_spell(index);
        if (!spell ||
            spell->role < CHUM_SPELL_OFFENSIVE ||
            spell->role > CHUM_SPELL_MANIPULATION ||
            game_spell_learn(&game, 0, index) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "scaled spell content or training failed");
        spell_role_counts[(int)spell->role]++;
    }
    for (index = 0; index < 6; ++index)
        if (spell_role_counts[index] != 3)
            return fail_test(
                error, error_size,
                "spell catalog does not provide three per role");
    if (game.crew[0].known_spell_mask != all_spells ||
        game_back(&game) == GAME_EVENT_NONE ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size,
            "learned spell loadout did not enter an encounter");
    game.active_crew = 0;
    game.target_enemy = 0;
    game.crew[0].battle_x = 1;
    game.crew[0].battle_y = 1;
    game.enemies[0].x = 3;
    game.enemies[0].y = 1;

    hp = game.enemies[0].hp;
    game.crew[0].active_spell = 0;
    if (game_spell_cast(&game, 0) != GAME_EVENT_HIT ||
        game.enemies[0].hp >= hp)
        return fail_test(
            error, error_size,
            "offensive spell did not beat resistance and ignore armor");
    game.action_points = CHUM_MAX_ACTION_POINTS;
    rating = game_magic_rating(&game.crew[0]);
    game.crew[0].active_spell = 1;
    if (game_spell_cast(&game, 0) != GAME_EVENT_HIT ||
        game.crew[0].sustained_spell != 1 ||
        game.crew[0].magic_barrier <= 0 ||
        game_magic_rating(&game.crew[0]) != rating - 2 ||
        game_spell_release(&game, 0) == GAME_EVENT_NONE ||
        game_magic_rating(&game.crew[0]) != rating)
        return fail_test(
            error, error_size,
            "defensive sustaining or release failed");
    game.action_points = CHUM_MAX_ACTION_POINTS;
    game.crew[0].hp -= 15;
    hp = game.crew[0].hp;
    game.crew[0].active_spell = 2;
    if (game_spell_cast(&game, 0) != GAME_EVENT_HIT ||
        game.crew[0].hp <= hp)
        return fail_test(error, error_size, "healing spell failed");
    game.action_points = CHUM_MAX_ACTION_POINTS;
    game.enemies[0].status = CHUM_STATUS_CLEAR;
    game.crew[0].active_spell = 3;
    if (game_spell_cast(&game, 0) != GAME_EVENT_HIT ||
        game.enemies[0].status != CHUM_STATUS_MARKED ||
        game_spell_release(&game, 0) == GAME_EVENT_NONE)
        return fail_test(error, error_size, "detection spell failed");
    game.action_points = CHUM_MAX_ACTION_POINTS;
    game.crew[0].active_spell = 4;
    if (game_spell_cast(&game, 0) != GAME_EVENT_HIT ||
        game.crew[0].sustained_spell != 4 ||
        game_spell_release(&game, 0) == GAME_EVENT_NONE)
        return fail_test(error, error_size, "concealment spell failed");
    game.action_points = CHUM_MAX_ACTION_POINTS;
    game.enemies[0].status = CHUM_STATUS_CLEAR;
    game.crew[0].active_spell = 5;
    if (game_spell_cast(&game, 0) != GAME_EVENT_HIT ||
        game.enemies[0].status != CHUM_STATUS_JAMMED)
        return fail_test(error, error_size, "manipulation spell failed");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "spell resistance fixture failed");
    game.active_crew = 0;
    game.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 1;
    game.crew[0].skills[CHUM_SKILL_MAGIC] = 1;
    sync_member_derived(&game.crew[0], true);
    game.crew[0].active_spell = 0;
    game.target_enemy = 0;
    game.enemies[0].archetype = 4;
    game.enemies[0].x = 3;
    game.enemies[0].y = 1;
    hp = game.enemies[0].hp;
    if (game_spell_cast(&game, 0) != GAME_EVENT_ATTACK ||
        game.enemies[0].hp != hp || game.crew[0].stun == 0)
        return fail_test(
            error, error_size,
            "spell resistance did not preserve drain on failure");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "drain fixture failed");
    game.active_crew = 0;
    game.crew[0].known_spell_mask |= spell_bit(2);
    game.crew[0].active_spell = 2;
    game.crew[0].stun = game.crew[0].max_stun - 1;
    if (game_spell_cast(&game, 0) != GAME_EVENT_ATTACK ||
        game.crew[0].runner_state != CHUM_RUNNER_INCAPACITATED ||
        game.crew[0].sustained_spell != -1)
        return fail_test(
            error, error_size,
            "spell drain did not produce deterministic unconsciousness");
    restore_crew_after_failure(&game);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(&game, CHUM_SERVICE_REST, 0) ==
            GAME_EVENT_NONE ||
        game.crew[0].stun != 0 ||
        game.crew[0].runner_state != CHUM_RUNNER_ACTIVE)
        return fail_test(
            error, error_size,
            "safehouse recovery did not clear spell drain");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "combat route fixture failed");
    for (index = 0; index < game.enemy_count; ++index)
        (void)damage_enemy(&game, index, 999, true);
    if (!place_active_near_encounter_feature(
            &game, 'o', NULL, NULL) ||
        game_tactical_action(&game, CHUM_ACTION_INTERACT) ==
            GAME_EVENT_NONE ||
        game.facility_route != CHUM_FACILITY_TACTICAL ||
        !game.facility_objective_secured)
        return fail_test(error, error_size, "combat build route failed");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y))
        return fail_test(error, error_size, "technical route fixture failed");
    game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = 8;
    game.crew[0].skills[CHUM_SKILL_SECURITY] = 8;
    sync_member_derived(&game.crew[0], false);
    if (game_facility_technical(&game) != GAME_EVENT_REWARD ||
        game.facility_route != CHUM_FACILITY_TECHNICAL ||
        !game.facility_objective_secured || game.campaign_hour != 1)
        return fail_test(error, error_size, "technical build route failed");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y))
        return fail_test(error, error_size, "social route fixture failed");
    game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 8;
    game.crew[0].skills[CHUM_SKILL_SOCIAL] = 8;
    if (game_facility_negotiate(&game) == GAME_EVENT_NONE ||
        game_move(&game, move_x, move_y) == GAME_EVENT_NONE ||
        game.facility_route != CHUM_FACILITY_NEGOTIATED ||
        !game.facility_objective_secured)
        return fail_test(error, error_size, "social build route failed");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        !apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER))
        return fail_test(error, error_size, "magical route fixture failed");
    game.crew[0].known_spell_mask |= spell_bit(5);
    game.crew[0].active_spell = 5;
    if (game_facility_magic(&game) != GAME_EVENT_REWARD ||
        game.facility_route != CHUM_FACILITY_MAGICAL ||
        !game.facility_objective_secured ||
        game.crew[0].stun == 0 || game.campaign_hour != 1)
        return fail_test(error, error_size, "magical build route failed");

    if (error && error_size) error[0] = '\0';
    return true;
}

static uint32_t content_breadth_hash_u32(
    uint32_t hash, uint32_t value)
{
    int byte;
    for (byte = 0; byte < 4; ++byte) {
        hash ^= (value >> (unsigned int)(byte * 8)) & UINT32_C(0xff);
        hash *= UINT32_C(16777619);
    }
    return hash;
}

static uint32_t content_breadth_hash_text(
    uint32_t hash, const char *text)
{
    const unsigned char *cursor =
        (const unsigned char *)(text ? text : "");
    while (*cursor) {
        hash ^= (uint32_t)*cursor++;
        hash *= UINT32_C(16777619);
    }
    hash ^= 0u;
    hash *= UINT32_C(16777619);
    return hash;
}

static bool replay_site_kit_route(
    int site_id, chum_site_route route,
    game_state *result, char *error, size_t error_size)
{
    const chum_mission *mission = game_content_mission(site_id);
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    chum_facility_route expected_route;
    uint32_t expected_context;
    uint32_t pre_extraction;
    int move_x;
    int move_y;
    int objective_x;
    int objective_y;
    int cinematic_guard;
    if (!setup_site_kit_fixture(
            &game, site_id, &move_x, &move_y))
        return fail_test(
            error, error_size,
            "content-breadth site-kit fixture failed");
    game.dialogue_flags |=
        UINT32_C(1) << (unsigned int)site_id;
    record_dialogue_choice(&game, site_id, 0);
    switch (route) {
    case CHUM_SITE_ROUTE_QUIET:
        expected_route = CHUM_FACILITY_UNNOTICED;
        expected_context = CHUM_CONSEQUENCE_ROUTE_QUIET;
        if (game_toggle_stealth(&game) == GAME_EVENT_NONE ||
            game_move(&game, move_x, move_y) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "content-breadth quiet site route failed");
        break;
    case CHUM_SITE_ROUTE_LOUD:
        expected_route = CHUM_FACILITY_TACTICAL;
        expected_context = CHUM_CONSEQUENCE_ROUTE_LOUD;
        if (game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER ||
            !resolve_scripted_encounter(&game))
            return fail_test(
                error, error_size,
                "content-breadth loud site route failed");
        break;
    case CHUM_SITE_ROUTE_TECHNICAL:
        expected_route = CHUM_FACILITY_TECHNICAL;
        expected_context = CHUM_CONSEQUENCE_ROUTE_TECHNICAL;
        game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = 8;
        game.crew[0].skills[CHUM_SKILL_SECURITY] = 8;
        sync_member_derived(&game.crew[0], false);
        if (game_facility_technical(&game) != GAME_EVENT_REWARD)
            return fail_test(
                error, error_size,
                "content-breadth technical site route failed");
        break;
    case CHUM_SITE_ROUTE_MAGICAL:
        expected_route = CHUM_FACILITY_MAGICAL;
        expected_context = CHUM_CONSEQUENCE_ROUTE_MAGICAL;
        if (!apply_starter_archetype(
                &game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_test(
                error, error_size,
                "content-breadth magical site build failed");
        game.crew[0].known_spell_mask |= spell_bit(5);
        game.crew[0].active_spell = 5;
        if (game_facility_magic(&game) != GAME_EVENT_REWARD)
            return fail_test(
                error, error_size,
                "content-breadth magical site route failed");
        break;
    case CHUM_SITE_ROUTE_MATRIX:
    {
        const chum_matrix_system *system =
            mission ? game_content_matrix_system(
                mission->matrix_system_id) : NULL;
        const chum_matrix_objective *objective =
            system ? game_content_matrix_objective(
                system->objective_id) : NULL;
        int required_program =
            objective ? (int)objective->required_effect : -1;
        expected_route = CHUM_FACILITY_MATRIX_ASSISTED;
        expected_context = UINT32_C(1) <<
            (CHUM_CONSEQUENCE_MATRIX_SHIFT + (unsigned int)site_id);
        if (!apply_starter_archetype(
                &game, CHUM_ARCHETYPE_GHOST_WIRE) ||
            required_program < 0 ||
            required_program >= CHUM_PROGRAM_COUNT)
            return fail_test(
                error, error_size,
                "content-breadth Matrix site build failed");
        game.crew[0].program_library_mask |=
            program_bit(required_program);
        game.crew[0].active_program_mask =
            program_bit(required_program);
        if (!find_world_tile(
                &game, 'T', &game.player_x, &game.player_y))
            return fail_test(
                error, error_size,
                "content-breadth Matrix site terminal is missing");
        if (game_enter_matrix(&game) != GAME_EVENT_MATRIX)
            return fail_test(
                error, error_size,
                "content-breadth Matrix site entry failed");
        if (!find_matrix_objective(
                &game, &objective_x, &objective_y))
            return fail_test(
                error, error_size,
                "content-breadth Matrix site objective is missing");
        if (!complete_matrix_objective_script(&game))
            return fail_test(
                error, error_size,
                "content-breadth Matrix site objective failed");
        for (cinematic_guard = 0;
             game.mode == GAME_MODE_CINEMATIC &&
             cinematic_guard < CHUM_CINEMATIC_CAPTION_LINES + 2;
             ++cinematic_guard)
            (void)game_cinematic_advance(&game);
        if (game.mode != GAME_MODE_WORLD)
            return fail_test(
                error, error_size,
                "content-breadth Matrix site cinematic did not return");
        if (!place_world_adjacent_to(
                &game, 'J', &move_x, &move_y))
            return fail_test(
                error, error_size,
                "content-breadth Matrix physical objective is missing");
        if (game_move(&game, move_x, move_y) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "content-breadth Matrix physical objective failed");
        break;
    }
    default:
        return fail_test(
            error, error_size,
            "content-breadth site route is invalid");
    }
    for (cinematic_guard = 0;
         game.mode == GAME_MODE_CINEMATIC &&
         cinematic_guard < CHUM_CINEMATIC_CAPTION_LINES + 2;
         ++cinematic_guard)
        (void)game_cinematic_advance(&game);
    if (game.mode != GAME_MODE_WORLD ||
        ((game.story_contract.objective_mask &
          CHUM_OBJECTIVE_MATRIX) != 0u &&
         (game.story_contract.completed_mask &
          CHUM_OBJECTIVE_MATRIX) == 0u &&
         (!find_world_tile(
              &game, 'T', &game.player_x, &game.player_y) ||
          game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
          !complete_matrix_objective_script(&game))))
        return fail_test(
            error, error_size,
            "content-breadth route did not complete its Matrix objective");
    for (cinematic_guard = 0;
         game.mode == GAME_MODE_CINEMATIC &&
         cinematic_guard < CHUM_CINEMATIC_CAPTION_LINES + 2;
         ++cinematic_guard)
        (void)game_cinematic_advance(&game);
    if (game.mode != GAME_MODE_WORLD ||
        game.facility_route != expected_route ||
        (game.consequence_flags & expected_context) == 0u ||
        !game.facility_objective_secured ||
        game.mission_phase != 4 ||
        !game.extraction_ready) {
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "content-breadth site=%d route=%d state=%d/%d/%d/%d/%d",
                site_id, (int)route, (int)game.mode,
                (int)game.facility_route,
                game.facility_objective_secured,
                game.mission_phase, game.extraction_ready);
        return false;
    }
    pre_extraction = game.story_contract.objective_mask &
        ~((uint32_t)CHUM_OBJECTIVE_EXTRACT);
    if (!mission || mission->goal_count < 2u ||
        game.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        (game.story_contract.completed_mask & pre_extraction) !=
            pre_extraction ||
        game_story_goal_status(
            &game, site_id, (int)mission->goal_count - 1) !=
            CHUM_GOAL_STARTED)
        return fail_test(
            error, error_size,
            "content-breadth route did not complete pre-extraction goals");
    if (!game_validate(&game, error, error_size))
        return false;
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0 ||
        restored.mission_id != site_id ||
        restored.facility_route != expected_route ||
        (restored.consequence_flags & expected_context) == 0u ||
        !restored.facility_objective_secured)
        return fail_test(
            error, error_size,
            "content-breadth site route roundtrip is not canonical");
    if (area_extraction_action(&restored) != GAME_EVENT_REWARD ||
        restored.mission_stage != site_id + 1 ||
        restored.mission_id != -1 ||
        restored.story_contract.state != CHUM_CONTRACT_SETTLED ||
        (restored.mission_flags &
         (UINT32_C(1) << (unsigned int)site_id)) == 0u ||
        game_story_goal_status(
            &restored, site_id, (int)mission->goal_count - 1) !=
            CHUM_GOAL_SUCCESS ||
        !game_validate(&restored, error, error_size))
        return fail_test(
            error, error_size,
            "content-breadth site route did not settle at extraction");
    if (result) *result = restored;
    return true;
}

bool game_content_breadth_selftest(
    char *error, size_t error_size,
    chum_content_breadth_report *report)
{
    chum_content_breadth_report result = {0};
    int spell_counts[6] = {0, 0, 0, 0, 0, 0};
    int enemy_counts[CHUM_ENEMY_ROLE_COUNT] = {0};
    uint32_t enemy_tactics[CHUM_ENEMY_ROLE_COUNT] = {0u};
    int run_template_counts[CHUM_RUN_FAMILY_COUNT] = {0};
    int contact_role_counts[CHUM_CONTACT_ROLE_COUNT] = {0};
    int equipment_slot_counts[3] = {0, 0, 0};
    int cyberware_effect_counts[CHUM_CYBERWARE_SENSOR + 1] = {0};
    int visit_discovery_count = 0;
    uint32_t run_approaches[CHUM_RUN_FAMILY_COUNT] = {0u};
    uint32_t kind_mask = 0u;
    uint32_t tactic_mask = 0u;
    uint32_t weapon_role_mask = 0u;
    uint32_t site_route_mask = 0u;
    uint32_t site_security_mask = 0u;
    uint64_t stocked_equipment_mask = UINT64_C(0);
    uint32_t hash = UINT32_C(2166136261);
    int index;

    if (!game_content_validate(error, error_size) ||
        !game_special_selftest(error, error_size) ||
        !game_infiltration_selftest(error, error_size) ||
        !game_contract_world_selftest(error, error_size) ||
        !game_equipment_preview_selftest(
            error, error_size, NULL))
        return false;

    for (index = 0; index < CHUM_SITE_KIT_COUNT; ++index) {
        const chum_site_kit *site_kit = game_content_site_kit(index);
        const chum_battlefield *field;
        int route;
        int row;
        if (!site_kit || site_kit->mission_id != index ||
            site_kit->battlefield_id != index ||
            site_kit->route_mask !=
                (UINT32_C(1) << CHUM_SITE_ROUTE_COUNT) - UINT32_C(1) ||
            site_kit->security_tier < 1 ||
            site_kit->security_tier > 5)
            return fail_test(
                error, error_size,
                "content-breadth site-kit metadata is invalid");
        field = game_content_battlefield(site_kit->battlefield_id);
        if (!field)
            return fail_test(
                error, error_size,
                "content-breadth site-kit battlefield is missing");
        hash = content_breadth_hash_text(hash, site_kit->id);
        hash = content_breadth_hash_text(hash, site_kit->name);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)site_kit->mission_id);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)site_kit->battlefield_id);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)site_kit->security_tier);
        hash = content_breadth_hash_u32(hash, site_kit->route_mask);
        for (row = 0; row < CHUM_BATTLE_ROWS; ++row)
            hash = content_breadth_hash_text(hash, field->rows[row]);
        site_route_mask |= site_kit->route_mask;
        site_security_mask |=
            UINT32_C(1) << (unsigned int)site_kit->security_tier;
        result.site_kits++;
        for (route = CHUM_SITE_ROUTE_QUIET;
             route <= CHUM_SITE_ROUTE_MATRIX; ++route) {
            game_state route_result = {0};
            if (!replay_site_kit_route(
                    index, (chum_site_route)route, &route_result,
                    error, error_size))
                return false;
            hash = content_breadth_hash_u32(
                hash, (uint32_t)route_result.facility_route);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)route_result.facility_alert);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)route_result.facility_awareness);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)route_result.campaign_hour);
            result.site_route_replays++;
            result.site_roundtrips++;
        }
    }
    result.site_route_types = mask_count(site_route_mask);
    result.site_security_tiers = mask_count(site_security_mask);
    if (result.site_kits != CHUM_SITE_KIT_COUNT ||
        result.site_route_types != CHUM_SITE_ROUTE_COUNT ||
        result.site_route_replays !=
            CHUM_SITE_KIT_COUNT * CHUM_SITE_ROUTE_COUNT ||
        result.site_security_tiers != 4 ||
        result.site_roundtrips !=
            CHUM_SITE_KIT_COUNT * CHUM_SITE_ROUTE_COUNT)
        return fail_test(
            error, error_size,
            "content-breadth site-kit coverage is incomplete");

    for (index = 0; index < CHUM_SPELL_COUNT; ++index) {
        const chum_spell *spell = game_content_spell(index);
        if (!spell || spell->role < CHUM_SPELL_OFFENSIVE ||
            spell->role > CHUM_SPELL_MANIPULATION)
            return fail_test(
                error, error_size,
                "content-breadth spell metadata is invalid");
        spell_counts[(int)spell->role]++;
        hash = content_breadth_hash_text(hash, spell->id);
        hash = content_breadth_hash_u32(hash, (uint32_t)spell->role);
        hash = content_breadth_hash_u32(hash, (uint32_t)spell->potency);
        hash = content_breadth_hash_u32(hash, (uint32_t)spell->drain);
        hash = content_breadth_hash_u32(hash, (uint32_t)spell->range);
        hash = content_breadth_hash_u32(
            hash, spell->sustained ? UINT32_C(1) : 0u);
        hash = content_breadth_hash_u32(hash, (uint32_t)spell->price);
    }
    for (index = 0; index < 6; ++index) {
        if (spell_counts[index] != 3)
            return fail_test(
                error, error_size,
                "content-breadth spells are not three per role");
        result.spell_roles++;
    }

    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment =
            game_content_equipment(index);
        int prior;
        if (!equipment ||
            equipment->slot < CHUM_SLOT_WEAPON ||
            equipment->slot > CHUM_SLOT_CYBERWARE)
            return fail_test(
                error, error_size,
                "content-breadth equipment metadata is invalid");
        equipment_slot_counts[(int)equipment->slot]++;
        if (equipment->slot == CHUM_SLOT_WEAPON)
            weapon_role_mask |=
                UINT32_C(1) <<
                    (unsigned int)(equipment->weapon_role - 1);
        if (equipment->slot == CHUM_SLOT_ARMOR) {
            for (prior = 0; prior < index; ++prior) {
                const chum_equipment *other =
                    game_content_equipment(prior);
                if (other && other->slot == CHUM_SLOT_ARMOR &&
                    other->power == equipment->power &&
                    other->carry_bonus == equipment->carry_bonus &&
                    other->stealth_modifier ==
                        equipment->stealth_modifier)
                    return fail_test(
                        error, error_size,
                        "content-breadth armor tradeoff is duplicated");
            }
            result.armor_tradeoffs++;
        }
        if (equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->cyberware_effect != CHUM_CYBERWARE_NONE)
            cyberware_effect_counts[
                (int)equipment->cyberware_effect]++;
        hash = content_breadth_hash_text(hash, equipment->id);
        hash = content_breadth_hash_text(hash, equipment->name);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->slot);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->weapon_role);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->power);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->range);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->optimal_range);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->action_cost);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->price);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->accuracy);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->magazine);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->noise);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->ammo_id);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->carry_bonus);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->stealth_modifier);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->capacity_cost);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)equipment->cyberware_effect);
    }
    if (equipment_slot_counts[CHUM_SLOT_WEAPON] !=
            CHUM_WEAPON_COUNT ||
        equipment_slot_counts[CHUM_SLOT_ARMOR] !=
            CHUM_ARMOR_COUNT ||
        equipment_slot_counts[CHUM_SLOT_CYBERWARE] !=
            CHUM_CYBERWARE_RECORD_COUNT ||
        weapon_role_mask !=
            (UINT32_C(1) << CHUM_WEAPON_ROLE_COUNT) -
                UINT32_C(1))
        return fail_test(
            error, error_size,
            "content-breadth equipment family coverage is incomplete");
    result.weapon_roles = CHUM_WEAPON_ROLE_COUNT;
    for (index = CHUM_CYBERWARE_REFLEX;
         index <= CHUM_CYBERWARE_SENSOR; ++index) {
        if (cyberware_effect_counts[index] != 3)
            return fail_test(
                error, error_size,
                "content-breadth cyberware effects are incomplete");
        result.cyberware_effects++;
    }
    for (index = 0; index < CHUM_VENDOR_COUNT; ++index) {
        const chum_vendor *vendor = game_content_vendor(index);
        if (!vendor)
            return fail_test(
                error, error_size,
                "content-breadth supplier metadata is invalid");
        stocked_equipment_mask |= vendor->equipment_mask;
    }
    if (stocked_equipment_mask !=
        (UINT64_C(1) << CHUM_EQUIPMENT_COUNT) - UINT64_C(1))
        return fail_test(
            error, error_size,
            "content-breadth equipment lacks a supplier route");
    result.equipment_supplier_routes = CHUM_EQUIPMENT_COUNT;

    {
        game_state light;
        game_state heavy;
        int move_x;
        int move_y;
        int light_capacity;
        int heavy_capacity;
        if (!setup_infiltration_fixture(&light, &move_x, &move_y) ||
            !setup_infiltration_fixture(&heavy, &move_x, &move_y))
            return fail_test(
                error, error_size,
                "content-breadth armor behavior fixture failed");
        light.crew[0].owned_equipment_mask |= equipment_bit(25);
        heavy.crew[0].owned_equipment_mask |= equipment_bit(32);
        if (!game_equip(&light, 0, CHUM_SLOT_ARMOR, 25) ||
            !game_equip(&heavy, 0, CHUM_SLOT_ARMOR, 32))
            return fail_test(
                error, error_size,
                "content-breadth armor behavior equip failed");
        light_capacity = game_inventory_capacity(&light, 0);
        heavy_capacity = game_inventory_capacity(&heavy, 0);
        light.stealth_mode = 1;
        heavy.stealth_mode = 1;
        (void)observe_facility_step(&light, 'D');
        (void)observe_facility_step(&heavy, 'D');
        if (light_capacity != CHUM_PERSONAL_CAPACITY + 4 ||
            heavy_capacity != CHUM_PERSONAL_CAPACITY ||
            light.facility_awareness >= heavy.facility_awareness)
            return fail_test(
                error, error_size,
                "content-breadth armor tradeoffs have no live effect");
        result.equipment_behavior_routes += 2;
        hash = content_breadth_hash_u32(
            hash, (uint32_t)light_capacity);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)heavy_capacity);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)light.facility_awareness);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)heavy.facility_awareness);
    }
    {
        game_state melee;
        int hp_before;
        int ammo_before;
        game_init(&melee);
        melee.crew[0].owned_equipment_mask |= equipment_bit(12);
        if (!game_equip(&melee, 0, CHUM_SLOT_WEAPON, 12) ||
            game_begin_encounter(&melee) != GAME_EVENT_ENCOUNTER)
            return fail_test(
                error, error_size,
                "content-breadth melee behavior fixture failed");
        melee.active_crew = 0;
        melee.target_enemy = 0;
        melee.action_points = CHUM_MAX_ACTION_POINTS;
        melee.crew[0].battle_x = 1;
        melee.crew[0].battle_y = 1;
        melee.enemies[0].x = 2;
        melee.enemies[0].y = 1;
        melee.enemies[0].armor = 0;
        melee.crew[0].weapon_ammo[12] = 2;
        hp_before = melee.enemies[0].hp;
        ammo_before = melee.crew[0].weapon_ammo[12];
        if (game_tactical_action(&melee, CHUM_ACTION_MELEE) !=
                GAME_EVENT_MELEE_HIT ||
            melee.enemies[0].hp >= hp_before ||
            melee.crew[0].weapon_ammo[12] != ammo_before - 1)
            return fail_test(
                error, error_size,
                "content-breadth melee weapon behavior failed");
        result.equipment_behavior_routes++;
        hash = content_breadth_hash_u32(
            hash, (uint32_t)(hp_before - melee.enemies[0].hp));
    }
    {
        game_state area;
        int primary_hp;
        int splash_hp;
        game_init(&area);
        area.crew[0].owned_equipment_mask |= equipment_bit(23);
        if (!game_equip(&area, 0, CHUM_SLOT_WEAPON, 23) ||
            game_begin_encounter(&area) != GAME_EVENT_ENCOUNTER)
            return fail_test(
                error, error_size,
                "content-breadth area behavior fixture failed");
        area.active_crew = 0;
        area.target_enemy = 0;
        area.action_points = CHUM_MAX_ACTION_POINTS;
        area.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = 8;
        area.crew[0].skills[CHUM_SKILL_FIREARMS] = 8;
        sync_member_derived(&area.crew[0], false);
        area.crew[0].battle_x = 1;
        area.crew[0].battle_y = 1;
        area.enemies[0].x = 5;
        area.enemies[0].y = 1;
        area.enemies[1].x = 5;
        area.enemies[1].y = 2;
        area.enemies[0].armor = 0;
        area.enemies[1].armor = 0;
        area.enemies[0].hp = area.enemies[0].max_hp = 100;
        area.enemies[1].hp = area.enemies[1].max_hp = 100;
        area.enemies[0].morale = 100;
        area.enemies[1].morale = 100;
        area.crew[0].weapon_ammo[23] = 1;
        primary_hp = area.enemies[0].hp;
        splash_hp = area.enemies[1].hp;
        if (game_tactical_action(&area, CHUM_ACTION_AIM) ==
                GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "content-breadth area weapon could not aim");
        area.rng = UINT32_C(1);
        if (game_tactical_action(&area, CHUM_ACTION_FIRE) !=
                GAME_EVENT_HIT ||
            area.enemies[0].hp >= primary_hp ||
            area.enemies[1].hp >= splash_hp ||
            area.crew[0].weapon_ammo[23] != 0)
            return fail_test(
                error, error_size,
                "content-breadth area weapon behavior failed");
        result.equipment_behavior_routes++;
        hash = content_breadth_hash_u32(
            hash, (uint32_t)(primary_hp - area.enemies[0].hp));
        hash = content_breadth_hash_u32(
            hash, (uint32_t)(splash_hp - area.enemies[1].hp));
    }
    {
        game_state nonlethal;
        int hp_before;
        int morale_before;
        game_init(&nonlethal);
        nonlethal.crew[0].owned_equipment_mask |= equipment_bit(24);
        if (!game_equip(&nonlethal, 0, CHUM_SLOT_WEAPON, 24) ||
            game_begin_encounter(&nonlethal) != GAME_EVENT_ENCOUNTER)
            return fail_test(
                error, error_size,
                "content-breadth nonlethal behavior fixture failed");
        nonlethal.active_crew = 0;
        nonlethal.target_enemy = 0;
        nonlethal.action_points = CHUM_MAX_ACTION_POINTS;
        nonlethal.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = 8;
        nonlethal.crew[0].skills[CHUM_SKILL_FIREARMS] = 8;
        sync_member_derived(&nonlethal.crew[0], false);
        nonlethal.crew[0].battle_x = 1;
        nonlethal.crew[0].battle_y = 1;
        nonlethal.enemies[0].x = 3;
        nonlethal.enemies[0].y = 1;
        nonlethal.enemies[0].hp =
            nonlethal.enemies[0].max_hp = 100;
        nonlethal.enemies[0].morale = 100;
        nonlethal.crew[0].weapon_ammo[24] = 1;
        hp_before = nonlethal.enemies[0].hp;
        morale_before = nonlethal.enemies[0].morale;
        if (game_tactical_action(&nonlethal, CHUM_ACTION_AIM) ==
                GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "content-breadth nonlethal weapon could not aim");
        nonlethal.rng = UINT32_C(1);
        if (game_tactical_action(&nonlethal, CHUM_ACTION_FIRE) !=
                GAME_EVENT_HIT ||
            nonlethal.enemies[0].hp != hp_before ||
            nonlethal.enemies[0].morale >= morale_before ||
            nonlethal.enemies[0].status != CHUM_STATUS_SUPPRESSED ||
            nonlethal.crew[0].weapon_ammo[24] != 0)
            return fail_test(
                error, error_size,
                "content-breadth nonlethal weapon behavior failed");
        result.equipment_behavior_routes++;
        hash = content_breadth_hash_u32(
            hash, (uint32_t)(
                morale_before - nonlethal.enemies[0].morale));
    }
    {
        static const int cyberware_ids[6] = {
            39, 41, 43, 45, 47, 49
        };
        static const chum_cyberware_effect effects[6] = {
            CHUM_CYBERWARE_REFLEX,
            CHUM_CYBERWARE_MATRIX,
            CHUM_CYBERWARE_CONTROL,
            CHUM_CYBERWARE_ARMOR,
            CHUM_CYBERWARE_RESILIENCE,
            CHUM_CYBERWARE_SENSOR
        };
        for (index = 0; index < 6; ++index) {
            game_state clinic;
            const chum_equipment *equipment =
                game_content_equipment(cyberware_ids[index]);
            int effect_before;
            int capacity_before;
            game_init(&clinic);
            clinic.credits = 100;
            clinic.crew[0].owned_equipment_mask |=
                equipment_bit(cyberware_ids[index]);
            effect_before = member_cyberware_effect(
                &clinic.crew[0], effects[index]);
            capacity_before =
                game_cyberware_capacity_used(&clinic.crew[0]);
            if (!equipment ||
                game_open_services(&clinic) == GAME_EVENT_NONE ||
                game_cyberware_install(
                    &clinic, 0, cyberware_ids[index]) !=
                    GAME_EVENT_REWARD ||
                member_cyberware_effect(
                    &clinic.crew[0], effects[index]) !=
                    effect_before + equipment->power ||
                game_cyberware_capacity_used(&clinic.crew[0]) !=
                    capacity_before + equipment->capacity_cost)
                return fail_test(
                    error, error_size,
                    "content-breadth cyberware effect behavior failed");
            result.equipment_behavior_routes++;
            hash = content_breadth_hash_u32(
                hash, (uint32_t)member_cyberware_effect(
                    &clinic.crew[0], effects[index]));
        }
    }
    {
        game_state source;
        game_state restored;
        uint8_t first[GAME_SAVE_BYTES];
        uint8_t second[GAME_SAVE_BYTES];
        game_init(&source);
        source.crew[0].owned_equipment_mask |=
            equipment_bit(12) |
            equipment_bit(32) |
            equipment_bit(39);
        source.crew[0].weapon_ammo[12] = 5;
        source.crew[0].installed_cyberware_mask |= equipment_bit(39);
        source.crew[0].integrated_cyberware_mask |= equipment_bit(39);
        source.crew[0].cyberware_id = 39;
        source.stash_equipment_mask |= equipment_bit(38);
        if (!game_equip(&source, 0, CHUM_SLOT_WEAPON, 12) ||
            !game_equip(&source, 0, CHUM_SLOT_ARMOR, 32))
            return fail_test(
                error, error_size,
                "content-breadth save fixture could not equip records");
        sync_member_derived(&source.crew[0], false);
        if (game_save_encode(&source, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            restored.crew[0].owned_equipment_mask !=
                source.crew[0].owned_equipment_mask ||
            restored.crew[0].weapon_ammo[12] != 5 ||
            restored.crew[0].installed_cyberware_mask !=
                source.crew[0].installed_cyberware_mask ||
            restored.crew[0].integrated_cyberware_mask !=
                source.crew[0].integrated_cyberware_mask ||
            restored.stash_equipment_mask !=
                source.stash_equipment_mask ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0)
            return fail_test(
                error, error_size,
                "content-breadth equipment save roundtrip is not canonical");
        result.equipment_roundtrips++;
    }

    for (index = 0; index < CHUM_ENEMY_ARCHETYPE_COUNT; ++index) {
        const chum_enemy_archetype *enemy =
            game_content_enemy(index);
        if (!enemy || enemy->ai < CHUM_AI_ASSAULT ||
            enemy->ai > CHUM_AI_MATRIX_LINKED ||
            enemy->kind < CHUM_ENEMY_HUMAN ||
            enemy->kind > CHUM_ENEMY_MATRIX_LINKED ||
            enemy->tactic < CHUM_ENEMY_PRESSURE ||
            enemy->tactic > CHUM_ENEMY_OPPORTUNIST)
            return fail_test(
                error, error_size,
                "content-breadth hostile metadata is invalid");
        enemy_counts[(int)enemy->ai]++;
        enemy_tactics[(int)enemy->ai] |=
            UINT32_C(1) << (unsigned int)enemy->tactic;
        kind_mask |= UINT32_C(1) << (unsigned int)enemy->kind;
        tactic_mask |= UINT32_C(1) << (unsigned int)enemy->tactic;
        hash = content_breadth_hash_text(hash, enemy->id);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->ai);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->kind);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->tactic);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->hp);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->armor);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->damage);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->range);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)enemy->preferred_range);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)enemy->perception);
        hash = content_breadth_hash_u32(hash, (uint32_t)enemy->morale);
    }
    for (index = 0; index < CHUM_ENEMY_ROLE_COUNT; ++index) {
        if (enemy_counts[index] != 3 ||
            enemy_tactics[index] !=
                (UINT32_C(1) << CHUM_ENEMY_TACTIC_COUNT) -
                    UINT32_C(1))
            return fail_test(
                error, error_size,
                "content-breadth hostile variants are incomplete");
        result.enemy_roles++;
    }
    if (kind_mask !=
            (UINT32_C(1) << CHUM_ENEMY_KIND_COUNT) - UINT32_C(1) ||
        tactic_mask !=
            (UINT32_C(1) << CHUM_ENEMY_TACTIC_COUNT) - UINT32_C(1))
        return fail_test(
            error, error_size,
            "content-breadth hostile coverage is incomplete");

    for (index = 0; index < CHUM_RUN_TEMPLATE_COUNT; ++index) {
        const chum_run_template *template =
            game_content_run_template(index);
        if (!template || template->family_id < CHUM_RUN_BODYGUARD ||
            template->family_id > CHUM_RUN_EXTRACTION ||
            template->approach < CHUM_RUN_APPROACH_DISCREET ||
            template->approach > CHUM_RUN_APPROACH_CONTESTED)
            return fail_test(
                error, error_size,
                "content-breadth run-template metadata is invalid");
        run_template_counts[template->family_id]++;
        run_approaches[template->family_id] |=
            UINT32_C(1) << (unsigned int)template->approach;
        hash = content_breadth_hash_text(hash, template->id);
        hash = content_breadth_hash_text(hash, template->name);
        hash = content_breadth_hash_text(hash, template->objective);
        hash = content_breadth_hash_text(
            hash, template->optional_objective);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->family_id);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->approach);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->reward_delta);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->risk_delta);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->opposition_delta);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->deadline_delta);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->quiet_bonus_percent);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->collateral_pay_percent);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)template->optional_bonus_percent);
    }
    for (index = 0; index < CHUM_RUN_FAMILY_COUNT; ++index) {
        if (run_template_counts[index] != CHUM_RUN_TEMPLATE_VARIANTS ||
            run_approaches[index] !=
                (UINT32_C(1) << CHUM_RUN_TEMPLATE_VARIANTS) -
                    UINT32_C(1))
            return fail_test(
                error, error_size,
                "content-breadth run-template coverage is incomplete");
        result.run_families++;
    }

    for (index = 0; index < CHUM_CONTACT_COUNT; ++index) {
        const chum_contact *contact = game_content_contact(index);
        game_state threshold;
        if (!contact ||
            contact->role < CHUM_CONTACT_ROLE_BROKER ||
            contact->role > CHUM_CONTACT_ROLE_INFORMATION ||
            strcmp(
                game_contact_role_name(contact->role), "UNKNOWN") == 0)
            return fail_test(
                error, error_size,
                "content-breadth contact metadata is invalid");
        contact_role_counts[(int)contact->role]++;
        if (contact->discover_on_visit)
            visit_discovery_count++;
        hash = content_breadth_hash_text(hash, contact->id);
        hash = content_breadth_hash_text(hash, contact->name);
        hash = content_breadth_hash_u32(hash, (uint32_t)contact->kind);
        hash = content_breadth_hash_u32(hash, (uint32_t)contact->role);
        hash = content_breadth_hash_u32(
            hash, contact->discover_on_visit ? UINT32_C(1) : 0u);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)contact->faction_id);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)contact->area_id);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)contact->minimum_reputation);
        hash = content_breadth_hash_u32(hash, contact->family_mask);
        hash = content_breadth_hash_u32(
            hash, (uint32_t)contact->ai_profile_id);

        game_init(&threshold);
        threshold.contact_mask |=
            UINT32_C(1) << (unsigned int)index;
        threshold.faction_reputation[contact->faction_id] =
            contact->minimum_reputation;
        threshold.contact_reputation[index] =
            contact->minimum_reputation;
        if (!game_contact_available(&threshold, index))
            return fail_test(
                error, error_size,
                "content-breadth contact threshold rejected");
        result.contact_availability_routes++;
        threshold.contact_reputation[index]--;
        if (game_contact_available(&threshold, index))
            return fail_test(
                error, error_size,
                "content-breadth contact threshold bypassed");
        result.contact_availability_routes++;
    }
    for (index = 0; index < CHUM_CONTACT_ROLE_COUNT; ++index) {
        if (contact_role_counts[index] == 0)
            return fail_test(
                error, error_size,
                "content-breadth contact role coverage is incomplete");
        result.contact_roles++;
    }
    if (visit_discovery_count != 19)
        return fail_test(
            error, error_size,
            "content-breadth visit discovery coverage is incomplete");
    {
        game_state discovery;
        int district;
        game_init(&discovery);
        discovery.map_mask =
            (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
        for (district = 0;
             district < CHUM_DISTRICT_COUNT; ++district) {
            if ((district != 0 &&
                 !travel_to_area(&discovery, district)) ||
                current_district_id(&discovery) != district)
                return fail_test(
                    error, error_size,
                    "content-breadth contact discovery travel failed");
            for (index = 0; index < CHUM_CONTACT_COUNT; ++index) {
                const chum_contact *contact =
                    game_content_contact(index);
                if (!contact || !contact->discover_on_visit ||
                    contact->area_id != district)
                    continue;
                if ((discovery.contact_mask &
                     (UINT32_C(1) << (unsigned int)index)) == 0u)
                    return fail_test(
                        error, error_size,
                        "content-breadth visit contact was not discovered");
                result.contact_discovery_routes++;
            }
        }
        if (result.contact_discovery_routes != visit_discovery_count)
            return fail_test(
                error, error_size,
                "content-breadth contact discovery count differs");
    }
    {
        game_state source;
        game_state restored;
        uint8_t first[GAME_SAVE_BYTES];
        uint8_t second[GAME_SAVE_BYTES];
        game_init(&source);
        source.contact_mask =
            (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
        for (index = 0; index < CHUM_CONTACT_COUNT; ++index)
            source.contact_reputation[index] = (index % 21) - 10;
        if (game_save_encode(&source, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            memcmp(
                source.contact_reputation,
                restored.contact_reputation,
                sizeof source.contact_reputation) != 0 ||
            source.contact_mask != restored.contact_mask ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0)
            return fail_test(
                error, error_size,
                "content-breadth contact save roundtrip is not canonical");
        result.contact_roundtrips++;
    }
    {
        uint32_t route_mask = 0u;
        uint32_t contact_mask = 0u;
        for (index = 0;
             index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index) {
            const chum_recruitable_runner *runner =
                game_content_recruitable_runner(index);
            const chum_contact *contact =
                runner ? game_content_contact(runner->contact_id) : NULL;
            int value;
            uint32_t bit;
            if (!runner || !contact ||
                !runner->id || !runner->name ||
                !runner->specialty || !runner->summary ||
                !runner->preferred_tactics ||
                !runner->low_tide_callback ||
                runner->route < CHUM_RECRUIT_ROUTE_PHYSICAL ||
                runner->route >= CHUM_RECRUIT_ROUTE_COUNT ||
                contact->kind != CHUM_CONTACT_RUNNER ||
                contact->ai_profile_id != runner->ai_profile_id ||
                (index == 0) != runner->player_character)
                return fail_test(
                    error, error_size,
                    "content-breadth recruit metadata is invalid");
            bit = UINT32_C(1) <<
                (unsigned int)runner->contact_id;
            if ((contact_mask & bit) != 0u)
                return fail_test(
                    error, error_size,
                    "content-breadth recruit contact is duplicated");
            contact_mask |= bit;
            route_mask |=
                UINT32_C(1) << (unsigned int)runner->route;
            hash = content_breadth_hash_text(hash, runner->id);
            hash = content_breadth_hash_text(hash, runner->name);
            hash = content_breadth_hash_text(hash, runner->specialty);
            hash = content_breadth_hash_text(hash, runner->summary);
            hash = content_breadth_hash_text(
                hash, runner->preferred_tactics);
            hash = content_breadth_hash_text(
                hash, runner->low_tide_callback);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->route);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->contact_id);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->unlock_stage);
            for (value = 0; value < CHUM_ATTRIBUTE_COUNT; ++value)
                hash = content_breadth_hash_u32(
                    hash, (uint32_t)runner->attributes[value]);
            for (value = 0; value < CHUM_SKILL_COUNT; ++value)
                hash = content_breadth_hash_u32(
                    hash, (uint32_t)runner->skills[value]);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->weapon_id);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->armor_id);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->cyberware_id);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->loyalty);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->availability);
            hash = content_breadth_hash_u32(
                hash, (uint32_t)runner->fee);
            result.recruitable_runners++;
        }
        result.recruit_routes = mask_count(route_mask);
        if (result.recruitable_runners !=
                CHUM_RECRUITABLE_RUNNER_COUNT ||
            result.recruit_routes != CHUM_RECRUIT_ROUTE_COUNT)
            return fail_test(
                error, error_size,
                "content-breadth recruit route coverage is incomplete");
    }
    for (index = 1;
         index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index) {
        game_state source;
        game_state restored;
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(index);
        uint8_t first[GAME_SAVE_BYTES];
        uint8_t second[GAME_SAVE_BYTES];
        int owner = index == 1 ? 1 : 2;
        int active_count = 0;
        int slot;
        game_init(&source);
        source.credits = 5000;
        source.mission_stage = CHUM_MISSION_COUNT - 1;
        source.contact_mask |=
            UINT32_C(1) << (unsigned int)runner->contact_id;
        source.faction_reputation[
            game_content_contact(runner->contact_id)->faction_id] = 10;
        source.contact_reputation[runner->contact_id] = 10;
        if (game_open_services(&source) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "content-breadth recruit service did not open");
        source.service_cursor = CHUM_SERVICE_RUNNER_CONTRACT;
        source.service_option = index;
        if (index <= 2 &&
            game_service_purchase(
                &source, CHUM_SERVICE_RUNNER_CONTRACT, owner) !=
                GAME_EVENT_CONFIRM)
            return fail_test(
                error, error_size,
                "content-breadth core recruit did not dismiss");
        if (game_service_purchase(
                &source, CHUM_SERVICE_RUNNER_CONTRACT, owner) !=
                GAME_EVENT_REWARD ||
            source.crew_runner_ids[owner] != index ||
            strcmp(
                game_crew_member_name(&source, owner),
                runner->name) != 0 ||
            source.crew[owner].weapon_id != runner->weapon_id ||
            source.crew[owner].armor_id != runner->armor_id ||
            source.crew[owner].cyberware_id != runner->cyberware_id)
            return fail_test(
                error, error_size,
                "content-breadth recruit hire route failed");
        for (slot = 0; slot < CHUM_CREW_COUNT; ++slot)
            if (source.crew[slot].runner_state ==
                CHUM_RUNNER_ACTIVE)
                active_count++;
        if (active_count != CHUM_CREW_COUNT)
            return fail_test(
                error, error_size,
                "content-breadth recruit active cap differs");
        result.recruit_hires++;
        if (!game_validate(&source, error, error_size))
            return false;
        if (game_save_encode(&source, first) != GAME_SAVE_BYTES) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "content-breadth recruit %d save encode failed",
                    index);
            return false;
        }
        if (!game_save_decode(&restored, first, sizeof first)) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "content-breadth recruit %d save decode failed",
                    index);
            return false;
        }
        if (restored.crew_runner_ids[owner] != index ||
            strcmp(
                game_crew_member_name(&restored, owner),
                runner->name) != 0 ||
            restored.crew[owner].weapon_id != runner->weapon_id) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "content-breadth recruit %d identity restore failed",
                    index);
            return false;
        }
        if (game_save_encode(&restored, second) != GAME_SAVE_BYTES) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "content-breadth recruit %d restored encode failed",
                    index);
            return false;
        }
        if (memcmp(first, second, sizeof first) != 0) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "content-breadth recruit %d payload is not canonical",
                    index);
            return false;
        }
        result.recruit_roundtrips++;
    }
    if (result.recruit_hires !=
            CHUM_RECRUITABLE_RUNNER_COUNT - 1 ||
        result.recruit_roundtrips !=
            CHUM_RECRUITABLE_RUNNER_COUNT - 1)
        return fail_test(
            error, error_size,
            "content-breadth recruit runtime coverage is incomplete");

    result.hash = hash;
    result.spell_records = CHUM_SPELL_COUNT;
    result.spell_variants_per_role = 3;
    result.enemy_records = CHUM_ENEMY_ARCHETYPE_COUNT;
    result.enemy_kinds = CHUM_ENEMY_KIND_COUNT;
    result.enemy_tactics = CHUM_ENEMY_TACTIC_COUNT;
    result.enemy_variants_per_role = 3;
    result.run_templates = CHUM_RUN_TEMPLATE_COUNT;
    result.run_variants_per_family = CHUM_RUN_TEMPLATE_VARIANTS;
    result.run_approaches = CHUM_RUN_TEMPLATE_VARIANTS;
    result.run_routes = CHUM_RUN_TEMPLATE_COUNT;
    result.run_roundtrips = CHUM_RUN_TEMPLATE_COUNT;
    result.contact_records = CHUM_CONTACT_COUNT;
    result.equipment_records = CHUM_EQUIPMENT_COUNT;
    result.weapon_records = CHUM_WEAPON_COUNT;
    result.armor_records = CHUM_ARMOR_COUNT;
    result.cyberware_records = CHUM_INSTALLABLE_CYBERWARE_COUNT;
    result.seeded_turns = 1000;
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool matrix_test_enter(game_state *game)
{
    if (!game) return false;
    game_init(game);
    game->area_id = 1;
    game->player_x = 14;
    game->player_y = 7;
    game->map_mask |= UINT32_C(1) << 1;
    return game_enter_matrix(game) == GAME_EVENT_MATRIX;
}

bool game_special_feedback_selftest(
    char *error, size_t error_size,
    chum_special_feedback_report *report)
{
    chum_special_feedback_report result = {0};
    game_state game;
    game_event event;
    uint32_t audio_seen = 0u;
    uint32_t special_audio =
        audio_cue_bit(GAME_AUDIO_MAGIC_CAST) |
        audio_cue_bit(GAME_AUDIO_MAGIC_IMPACT) |
        audio_cue_bit(GAME_AUDIO_MAGIC_RESIST) |
        audio_cue_bit(GAME_AUDIO_MAGIC_DRAIN) |
        audio_cue_bit(GAME_AUDIO_CYBERWARE_ACTIVATE) |
        audio_cue_bit(GAME_AUDIO_COOLDOWN);
    int index;

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size, "spell feedback fixture failed");
    game.active_crew = 0;
    game.target_enemy = 0;
    game.crew[0].battle_x = 1;
    game.crew[0].battle_y = 1;
    game.enemies[0].x = 3;
    game.enemies[0].y = 1;
    game.crew[0].active_spell = 0;
    event = game_spell_cast(&game, 0);
    if (event != GAME_EVENT_HIT ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_SPELL ||
        game.special_feedback.outcome != CHUM_SPECIAL_APPLIED ||
        game.special_feedback.force <= game.special_feedback.resistance ||
        game.special_feedback.drain <= 0 ||
        game.special_feedback.source_id != 0 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "applied spell feedback omitted force, resistance, or drain");
    audio_seen |= game_audio_mask_for_event(&game, event);
    result.spell_states++;
    result.force_checks++;
    result.resistance_checks++;
    result.drain_checks++;

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size, "resisted feedback fixture failed");
    game.active_crew = 0;
    game.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 1;
    game.crew[0].skills[CHUM_SKILL_MAGIC] = 1;
    sync_member_derived(&game.crew[0], true);
    game.crew[0].active_spell = 0;
    game.target_enemy = 0;
    game.enemies[0].archetype = 4;
    game.enemies[0].x = 3;
    game.enemies[0].y = 1;
    event = game_spell_cast(&game, 0);
    if (event != GAME_EVENT_ATTACK ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_SPELL ||
        game.special_feedback.outcome != CHUM_SPECIAL_RESISTED ||
        game.special_feedback.resistance < game.special_feedback.force ||
        game.special_feedback.drain <= 0 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "resisted spell feedback omitted comparison or drain");
    audio_seen |= game_audio_mask_for_event(&game, event);
    result.spell_states++;
    result.force_checks++;
    result.resistance_checks++;
    result.drain_checks++;

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size, "reduced spell feedback fixture failed");
    game.active_crew = 0;
    game.crew[0].known_spell_mask |= spell_bit(2);
    game.crew[0].active_spell = 2;
    game.crew[0].hp = maximum_int(1, game.crew[0].max_hp - 10);
    game.cinematic_reduced_motion = 1;
    game.accessibility_reduced_flash = 1;
    event = game_spell_cast(&game, 0);
    if (event != GAME_EVENT_HIT ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_SPELL ||
        game.special_feedback.outcome != CHUM_SPECIAL_APPLIED ||
        game.special_feedback.resistance != 0 ||
        game.special_feedback.force <= 0 ||
        game.special_feedback.drain <= 0 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "reduced-effects spell feedback lost required semantics");
    audio_seen |= game_audio_mask_for_event(&game, event);
    result.spell_states++;
    result.force_checks++;
    result.drain_checks++;
    result.reduced_modes += 2;

    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_equipment *equipment;
        game_init(&game);
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_test(
                error, error_size, "cyberware feedback fixture failed");
        game.active_crew = index;
        game.target_enemy = 0;
        game.action_points = CHUM_MAX_ACTION_POINTS;
        game.crew[index].edge = game.crew[index].max_edge;
        game.crew[index].battle_x = 1;
        game.crew[index].battle_y = 1;
        game.enemies[0].x = 3;
        game.enemies[0].y = 1;
        equipment =
            game_content_equipment(game.crew[index].cyberware_id);
        event = game_tactical_action(&game, CHUM_ACTION_ROLE);
        if (event == GAME_EVENT_NONE || !equipment ||
            game.special_feedback.kind !=
                CHUM_SPECIAL_FEEDBACK_CYBERWARE ||
            game.special_feedback.outcome != CHUM_SPECIAL_APPLIED ||
            game.special_feedback.actor != index ||
            game.special_feedback.source_id !=
                game.crew[index].cyberware_id ||
            game.special_feedback.force != equipment->power ||
            !special_feedback_valid(&game))
            return fail_test(
                error, error_size,
                "cyberware role activation feedback is incomplete");
        audio_seen |= game_audio_mask_for_event(&game, event);
        result.cyberware_activations++;
    }

    if (!matrix_test_enter(&game))
        return fail_test(
            error, error_size, "cooldown feedback fixture failed");
    event = game_matrix_action(&game, CHUM_PROGRAM_SPOOF);
    if ((event != GAME_EVENT_MATRIX && event != GAME_EVENT_TRACE) ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_COOLDOWN ||
        game.special_feedback.outcome != CHUM_SPECIAL_APPLIED ||
        game.special_feedback.source_id != CHUM_PROGRAM_SPOOF ||
        game.special_feedback.cooldown <= 0 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "program execution did not arm visible cooldown feedback");
    audio_seen |= game_audio_mask_for_event(&game, event);
    result.cooldown_states++;
    event = game_matrix_action(&game, CHUM_PROGRAM_SPOOF);
    if (event != GAME_EVENT_CONFIRM ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_COOLDOWN ||
        game.special_feedback.outcome != CHUM_SPECIAL_BLOCKED ||
        game.special_feedback.cooldown <= 0 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "blocked program did not preserve visible cooldown feedback");
    audio_seen |= game_audio_mask_for_event(&game, event);
    result.cooldown_states++;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size, "reload feedback fixture failed");
    {
        chum_crew_member *member = &game.crew[0];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        if (!weapon || weapon->ammo_id < 0 ||
            weapon->ammo_id >= CHUM_AMMO_COUNT)
            return fail_test(
                error, error_size,
                "reload feedback fixture has no ranged weapon");
        game.active_crew = 0;
        game.action_points = CHUM_MAX_ACTION_POINTS;
        member->weapon_ammo[member->weapon_id] = 0;
        member->ammo[weapon->ammo_id] = 3;
        event = game_reload(&game, 0);
        if (event != GAME_EVENT_CONFIRM ||
            game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_RELOAD ||
            game.special_feedback.actor != 0 ||
            game.special_feedback.source_id != member->weapon_id ||
            game.special_feedback.force != 3 ||
            !special_feedback_valid(&game))
            return fail_test(
                error, error_size,
                "crew reload omitted actor-local feedback");
        result.action_states++;
    }

    start_reload_feedback(
        &game, special_feedback_enemy_actor(0),
        game.enemies[0].archetype, 3);
    if (game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_RELOAD ||
        game.special_feedback.actor != CHUM_CREW_COUNT ||
        game.special_feedback.force != 3 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "hostile reload omitted actor-local feedback");
    result.action_states++;

    game.enemy_count = 2;
    game.enemies[1] = game.enemies[0];
    game.enemies[1].hp =
        maximum_int(1, game.enemies[1].max_hp - 8);
    if (!support_heal(&game, 0) ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_SUPPORT ||
        game.special_feedback.actor != CHUM_CREW_COUNT ||
        game.special_feedback.target != 1 ||
        game.special_feedback.force != 8 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "hostile support omitted source, target, or restored value");
    result.action_states++;

    start_impact_feedback(&game, 0, 0, 11);
    if (game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_IMPACT ||
        game.special_feedback.actor != 0 ||
        game.special_feedback.target != 0 ||
        game.special_feedback.force != 11 ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "weapon impact omitted actor, target, or force");
    result.action_states++;

    if ((audio_seen & special_audio) != special_audio ||
        mask_count(audio_seen & special_audio) != 6)
        return fail_test(
            error, error_size,
            "special feedback audio routes are incomplete");
    result.audio_routes = 6;
    if (strcmp(
            game_special_feedback_kind_name(
                CHUM_SPECIAL_FEEDBACK_SPELL), "SPELL") != 0 ||
        strcmp(
            game_special_feedback_kind_name(
                CHUM_SPECIAL_FEEDBACK_CYBERWARE), "CYBERWARE") != 0 ||
        strcmp(
            game_special_feedback_kind_name(
                CHUM_SPECIAL_FEEDBACK_COOLDOWN), "COOLDOWN") != 0 ||
        strcmp(
            game_special_feedback_kind_name(
                CHUM_SPECIAL_FEEDBACK_IMPACT), "IMPACT") != 0 ||
        strcmp(
            game_special_feedback_kind_name(
                CHUM_SPECIAL_FEEDBACK_RELOAD), "RELOAD") != 0 ||
        strcmp(
            game_special_feedback_kind_name(
                CHUM_SPECIAL_FEEDBACK_SUPPORT), "SUPPORT") != 0 ||
        strcmp(
            game_special_feedback_outcome_name(
                CHUM_SPECIAL_RESISTED), "RESISTED") != 0 ||
        strcmp(
            game_special_feedback_outcome_name(
                CHUM_SPECIAL_BLOCKED), "BLOCKED") != 0)
        return fail_test(
            error, error_size,
            "color-independent semantic labels are incomplete");
    result.semantic_markers = 6;
    result.render_fixtures = 9;

    if (result.spell_states != 3 ||
        result.force_checks != 3 ||
        result.resistance_checks != 2 ||
        result.drain_checks != 3 ||
        result.cyberware_activations != 3 ||
        result.cooldown_states != 2 ||
        result.action_states != 4 ||
        result.audio_routes != 6 ||
        result.semantic_markers != 6 ||
        result.reduced_modes != 2 ||
        result.render_fixtures != 9)
        return fail_test(
            error, error_size,
            "special feedback coverage totals differ");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool matrix_find_node(const game_state *game, char wanted,
                             int *found_x, int *found_y)
{
    int x;
    int y;
    if (!game) return false;
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y)
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x)
            if (game_matrix_node(game, x, y) == wanted) {
                if (found_x) *found_x = x;
                if (found_y) *found_y = y;
                return true;
            }
    return false;
}

static bool matrix_rows_reachable(
    const chum_matrix_generated_map *generated, char wanted)
{
    static const int directions[4][2] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}
    };
    bool visited[CHUM_MATRIX_ROWS][CHUM_MATRIX_COLUMNS] = {{false}};
    int queue_x[CHUM_MATRIX_ROWS * CHUM_MATRIX_COLUMNS];
    int queue_y[CHUM_MATRIX_ROWS * CHUM_MATRIX_COLUMNS];
    int head = 0;
    int tail = 0;
    int direction;
    int start_x = -1;
    int start_y = -1;
    int x;
    int y;
    if (!generated) return false;
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y)
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x)
            if (generated->rows[y][x] == 'S') {
                start_x = x;
                start_y = y;
            }
    if (start_x < 0) return false;
    queue_x[tail] = start_x;
    queue_y[tail++] = start_y;
    visited[start_y][start_x] = true;
    while (head < tail) {
        x = queue_x[head];
        y = queue_y[head++];
        if (generated->rows[y][x] == wanted) return true;
        for (direction = 0; direction < 4; ++direction) {
            int next_x = x + directions[direction][0];
            int next_y = y + directions[direction][1];
            if (next_x < 0 || next_x >= CHUM_MATRIX_COLUMNS ||
                next_y < 0 || next_y >= CHUM_MATRIX_ROWS ||
                visited[next_y][next_x] ||
                generated->rows[next_y][next_x] == '#')
                continue;
            visited[next_y][next_x] = true;
            queue_x[tail] = next_x;
            queue_y[tail++] = next_y;
        }
    }
    return false;
}

bool game_matrix_selftest(char *error, size_t error_size)
{
    static const uint32_t role_bits[] = {
        UINT32_C(1) << CHUM_PROGRAM_ATTACK,
        UINT32_C(1) << CHUM_PROGRAM_DEFENSE,
        UINT32_C(1) << CHUM_PROGRAM_MASKING,
        UINT32_C(1) << CHUM_PROGRAM_SENSING,
        UINT32_C(1) << CHUM_PROGRAM_UTILITY
    };
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint32_t roles = 0u;
    int index;
    int x;
    int y;

    for (index = 0; index < CHUM_CYBERDECK_COUNT; ++index) {
        const chum_cyberdeck *deck = game_content_cyberdeck(index);
        if (!deck || deck->tier != index + 1 ||
            (index > 0 &&
             (deck->processing <=
                  game_content_cyberdeck(index - 1)->processing ||
              deck->attack <= game_content_cyberdeck(index - 1)->attack ||
              deck->memory <= game_content_cyberdeck(index - 1)->memory ||
              deck->storage <= game_content_cyberdeck(index - 1)->storage ||
              deck->load_speed <=
                  game_content_cyberdeck(index - 1)->load_speed ||
              deck->max_condition <=
                  game_content_cyberdeck(index - 1)->max_condition ||
              deck->upgrade_slots <=
                  game_content_cyberdeck(index - 1)->upgrade_slots)))
            return fail_test(
                error, error_size,
                "cyberdecks do not create distinct workload advantages");
    }
    for (index = 0; index < CHUM_PROGRAM_COUNT; ++index) {
        const chum_program_record *program = game_content_program(index);
        if (!program || (int)program->effect != index ||
            program->size < 1 || program->rating < 1 ||
            program->load_cost < 1 || program->refresh_cost < 0 ||
            program->minimum_tier < 1 ||
            program->minimum_tier > CHUM_CYBERDECK_COUNT)
            return fail_test(
                error, error_size,
                "program records are incomplete or unstable");
        roles |= UINT32_C(1) << (unsigned int)program->role;
    }
    for (index = 0;
         index < (int)(sizeof role_bits / sizeof role_bits[0]); ++index)
        if ((roles & role_bits[index]) == 0u)
            return fail_test(
                error, error_size,
                "program catalog does not cover all five roles");
    {
        uint32_t quiet =
            program_bit(CHUM_PROGRAM_SPOOF) |
            program_bit(CHUM_PROGRAM_SLEAZE) |
            program_bit(CHUM_PROGRAM_AEGIS) |
            program_bit(CHUM_PROGRAM_PROBE);
        uint32_t breach =
            program_bit(CHUM_PROGRAM_SPIKE) |
            program_bit(CHUM_PROGRAM_SHRED) |
            program_bit(CHUM_PROGRAM_MIRROR) |
            program_bit(CHUM_PROGRAM_HUSH);
        game_init(&game);
        game.crew[CHUM_ROLE_DECKER].active_program_mask = quiet;
        if (game_program_memory_used(&game.crew[CHUM_ROLE_DECKER]) >
                game_content_cyberdeck(2)->memory)
            return fail_test(error, error_size,
                             "quiet Matrix preparation exceeds memory");
        game.crew[CHUM_ROLE_DECKER].active_program_mask = breach;
        if (game_program_memory_used(&game.crew[CHUM_ROLE_DECKER]) >
                game_content_cyberdeck(2)->memory || quiet == breach)
            return fail_test(error, error_size,
                             "breach Matrix preparation is not viable");
    }

    if (!matrix_test_enter(&game))
        return fail_test(error, error_size, "mid-run load fixture failed");
    {
        chum_crew_member *operator = &game.crew[game.matrix_operator];
        int before_ap = game.matrix_ap;
        int before_trace = game.trace;
        if ((operator->active_program_mask &
             program_bit(CHUM_PROGRAM_SIPHON)) != 0u ||
            game_matrix_load_program(&game, CHUM_PROGRAM_SIPHON) !=
                GAME_EVENT_TRACE ||
            (operator->active_program_mask &
             program_bit(CHUM_PROGRAM_SIPHON)) == 0u ||
            game.matrix_ap >= before_ap || game.trace <= before_trace)
            return fail_test(
                error, error_size,
                "mid-run program load did not cost AP and trace");
    }

    if (!matrix_test_enter(&game))
        return fail_test(
            error, error_size, "Matrix travel animation fixture failed");
    {
        static const int directions[4][2] = {
            {0, -1}, {1, 0}, {0, 1}, {-1, 0}
        };
        bool moved = false;
        for (index = 0; index < 4 && !moved; ++index) {
            int dx = directions[index][0];
            int dy = directions[index][1];
            if (!matrix_open(
                    &game, game.matrix_x + dx, game.matrix_y + dy))
                continue;
            if (move_matrix(&game, dx, dy) == GAME_EVENT_NONE ||
                game.special_feedback.kind !=
                    CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL ||
                game.special_feedback.source_id !=
                    matrix_travel_direction(dx, dy) ||
                !special_feedback_valid(&game))
                return fail_test(
                    error, error_size,
                    "persona portal travel did not expose a valid state");
            moved = true;
        }
        if (!moved)
            return fail_test(
                error, error_size,
                "Matrix travel fixture has no open adjacent portal");
    }

    if (!matrix_test_enter(&game) ||
        !matrix_find_node(&game, 'I', &game.matrix_x, &game.matrix_y))
        return fail_test(
            error, error_size, "ICE entrance animation fixture failed");
    matrix_spawn_ice(&game);
    if (game.special_feedback.kind !=
            CHUM_SPECIAL_FEEDBACK_MATRIX_ICE ||
        game.special_feedback.source_id != game.matrix_ice_id ||
        game.special_feedback.force != CHUM_MATRIX_VISUAL_ENTRANCE ||
        !special_feedback_valid(&game))
        return fail_test(
            error, error_size,
            "ICE entrance did not expose a valid animation state");

    for (index = 0; index < CHUM_MATRIX_SYSTEM_COUNT; ++index) {
        const chum_matrix_system *system =
            game_content_matrix_system(index);
        uint32_t nodes = 0u;
        if (!system) return fail_test(
            error, error_size, "authored Matrix system is missing");
        for (y = 0; y < CHUM_MATRIX_ROWS; ++y)
            for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x) {
                const char *labels = "SCDGXUEOI";
                const char *match =
                    strchr(labels, system->map.rows[y][x]);
                if (match)
                    nodes |= UINT32_C(1) <<
                        (unsigned int)(match - labels);
            }
        if ((nodes & UINT32_C(0xff)) != UINT32_C(0xff) ||
            system->objective_id < 0 ||
            system->objective_id >= CHUM_MATRIX_OBJECTIVE_COUNT)
            return fail_test(
                error, error_size,
                "authored Matrix topology omits a functional role");
    }

    for (index = 0; index < CHUM_MATRIX_OBJECTIVE_COUNT * 2; ++index) {
        const int objective_id = index % CHUM_MATRIX_OBJECTIVE_COUNT;
        const bool procedural = index >= CHUM_MATRIX_OBJECTIVE_COUNT;
        const chum_matrix_objective *objective =
            game_content_matrix_objective(objective_id);
        chum_crew_member *operator;
        chum_program required;
        if (!matrix_test_enter(&game) || !objective)
            return fail_test(
                error, error_size, "Matrix objective fixture failed");
        game.matrix_procedural = procedural ? 1 : 0;
        game.matrix_system_id = objective_id;
        game.matrix_owner = objective_id % CHUM_FACTION_COUNT;
        game.matrix_tier = 1;
        game.matrix_alert_posture = CHUM_ALERT_UNAWARE;
        game.matrix_system_seed = (uint32_t)objective_id + UINT32_C(1);
        game.matrix_objective_id = objective_id;
        game.matrix_ice_hp = 0;
        game.matrix_ice_id = -1;
        game.matrix_blocked = 0;
        game.trace = 0;
        game.matrix_trace_stage = CHUM_TRACE_CLEAR;
        game.matrix_trace_consequence = 0;
        if (!matrix_find_node(&game, 'O', &game.matrix_x, &game.matrix_y))
            return fail_test(
                error, error_size,
                "Matrix objective is unreachable in test topology");
        operator = &game.crew[game.matrix_operator];
        required = (chum_program)objective->required_effect;
        operator->active_program_mask = program_bit((int)required);
        operator->program_cooldown[(int)required] = 0;
        game.matrix_program = required;
        if (game_matrix_action(&game, required) !=
                GAME_EVENT_MATRIX_SUCCESS)
            return fail_test(
                error, error_size,
                procedural ?
                "generated Matrix objective did not use common evaluator" :
                "authored Matrix objective did not use common evaluator");
    }

    game_init(&game);
    {
        int credits = game.credits;
        chum_crew_member *small = &game.crew[0];
        uint32_t mission_bit = matrix_file_bit(0);
        if (game_matrix_file_acquire(
                &game, CHUM_ROLE_DECKER, 6) != GAME_EVENT_REWARD ||
            game_matrix_file_transfer(
                &game, CHUM_ROLE_DECKER, 0, 6) != GAME_EVENT_CONFIRM ||
            game_matrix_file_sell(&game, 0, 6) != GAME_EVENT_REWARD ||
            game.credits <= credits ||
            game_matrix_file_acquire(&game, 0, 0) != GAME_EVENT_REWARD ||
            game_matrix_file_delete(&game, 0, 0) != GAME_EVENT_CONFIRM ||
            (small->matrix_file_mask & mission_bit) == 0u ||
            game_matrix_file_sell(&game, 0, 0) != GAME_EVENT_CONFIRM ||
            (small->matrix_file_mask & mission_bit) == 0u ||
            game_matrix_file_acquire(&game, 0, 7) != GAME_EVENT_REWARD ||
            game_matrix_file_acquire(&game, 0, 6) != GAME_EVENT_REWARD ||
            game_matrix_storage_used(small) !=
                game_content_cyberdeck(small->deck_id)->storage ||
            game_matrix_file_acquire(&game, 0, 1) != GAME_EVENT_CONFIRM ||
            (small->matrix_file_mask & matrix_file_bit(1)) != 0u ||
            game_matrix_file_delete(&game, 0, 7) != GAME_EVENT_CONFIRM ||
            (small->matrix_file_mask & matrix_file_bit(7)) != 0u)
            return fail_test(
                error, error_size,
                "Matrix file storage, trade, loss, or mission lock failed");
    }

    for (index = 0; index < CHUM_MATRIX_ICE_COUNT; ++index) {
        const chum_matrix_ice *ice = game_content_matrix_ice(index);
        int persona;
        int condition;
        int stun;
        int trace;
        if (!matrix_test_enter(&game) || !ice)
            return fail_test(error, error_size, "ICE fixture failed");
        game.matrix_ice_id = index;
        game.matrix_ice_hp = ice->integrity;
        game.matrix_blocked = 0;
        persona = game.matrix_persona;
        condition = game.crew[game.matrix_operator].deck_condition;
        stun = game.crew[game.matrix_operator].stun;
        trace = game.trace;
        matrix_turn(&game);
        if ((ice->family == CHUM_ICE_PROBE && game.trace <= trace) ||
            (ice->family == CHUM_ICE_BLOCKER && !game.matrix_blocked) ||
            (ice->family == CHUM_ICE_ATTACK &&
             game.matrix_persona >= persona) ||
            (ice->family == CHUM_ICE_SUPPRESSOR &&
             game.crew[game.matrix_operator].
                program_cooldown[(int)game.matrix_program] < 2) ||
            (ice->family == CHUM_ICE_BLACK &&
             (game.crew[game.matrix_operator].deck_condition >= condition ||
              game.crew[game.matrix_operator].stun <= stun ||
              game.matrix_persona >= persona)))
            return fail_test(
                error, error_size,
                "an ICE family did not expose its distinct behavior");
        if (game.special_feedback.kind !=
                CHUM_SPECIAL_FEEDBACK_MATRIX_ICE ||
            game.special_feedback.source_id != index ||
            game.special_feedback.force !=
                (ice->family == CHUM_ICE_BLOCKER ?
                 CHUM_MATRIX_VISUAL_BLOCK :
                 CHUM_MATRIX_VISUAL_ATTACK) ||
            !special_feedback_valid(&game))
            return fail_test(
                error, error_size,
                "an ICE family did not expose its action animation state");
    }

    if (!matrix_test_enter(&game))
        return fail_test(error, error_size, "functional-node fixture failed");
    if (!matrix_find_node(&game, 'C', &game.matrix_x, &game.matrix_y))
        return fail_test(error, error_size, "control node missing");
    game.crew[game.matrix_operator].active_program_mask =
        program_bit(CHUM_PROGRAM_SPOOF);
    if (game_matrix_action(&game, CHUM_PROGRAM_SPOOF) == GAME_EVENT_NONE ||
        !game.facility_door_open)
        return fail_test(error, error_size, "control node did not open access");
    game.matrix_ap = 3;
    game.crew[game.matrix_operator].
        program_cooldown[CHUM_PROGRAM_SIPHON] = 0;
    game.crew[game.matrix_operator].active_program_mask =
        program_bit(CHUM_PROGRAM_SIPHON);
    if (!matrix_find_node(&game, 'D', &game.matrix_x, &game.matrix_y) ||
        game_matrix_action(&game, CHUM_PROGRAM_SIPHON) == GAME_EVENT_NONE ||
        game.crew[game.matrix_operator].matrix_file_mask == 0u)
        return fail_test(error, error_size, "data node did not yield a file");
    game.matrix_ap = 3;
    game.crew[game.matrix_operator].
        program_cooldown[CHUM_PROGRAM_ATLAS] = 0;
    game.crew[game.matrix_operator].active_program_mask =
        program_bit(CHUM_PROGRAM_ATLAS);
    if (!matrix_find_node(&game, 'G', &game.matrix_x, &game.matrix_y) ||
        game_matrix_action(&game, CHUM_PROGRAM_ATLAS) == GAME_EVENT_NONE ||
        (game.matrix_mapped_high & CHUM_MATRIX_CORE_ACCESS) == 0u ||
        game_matrix_node(&game, 1, 1) == '#')
        return fail_test(
            error, error_size,
            "core access did not reveal topology and open shortcuts");
    game.matrix_ap = 3;
    game.matrix_alert_posture = CHUM_ALERT_LOCKDOWN;
    game.crew[game.matrix_operator].
        program_cooldown[CHUM_PROGRAM_FORGE] = 0;
    game.crew[game.matrix_operator].active_program_mask =
        program_bit(CHUM_PROGRAM_FORGE);
    if (!matrix_find_node(&game, 'U', &game.matrix_x, &game.matrix_y) ||
        game_matrix_action(&game, CHUM_PROGRAM_FORGE) == GAME_EVENT_NONE ||
        game.matrix_alert_posture != CHUM_ALERT_ALARMED)
        return fail_test(
            error, error_size, "I/O node did not lower alert posture");

    {
        int move_x;
        int move_y;
        int ice_x;
        int ice_y;
        int security_x;
        int security_y;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !find_world_tile(&game, 'T', &game.player_x, &game.player_y) ||
            game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
            !matrix_find_node(&game, 'I', &ice_x, &ice_y) ||
            !matrix_find_node(&game, 'X', &security_x, &security_y))
            return fail_test(
                error, error_size, "two-way Matrix fixture failed");
        game.sensors_disabled = 1;
        if (game_matrix_node(&game, ice_x, ice_y) != '.') return fail_test(
            error, error_size,
            "physical sensor shutdown did not alter Matrix topology");
        game.sensors_disabled = 0;
        game.facility_door_open = 1;
        if (game_matrix_node(&game, security_x, security_y) != 'C')
            return fail_test(
                error, error_size,
                "physical access control did not alter Matrix topology");
        game.facility_door_open = 0;
        game.matrix_x = security_x;
        game.matrix_y = security_y;
        game.crew[game.matrix_operator].active_program_mask =
            program_bit(CHUM_PROGRAM_PURGE);
        game.crew[game.matrix_operator].
            program_cooldown[CHUM_PROGRAM_PURGE] = 0;
        if (game_matrix_action(&game, CHUM_PROGRAM_PURGE) ==
                GAME_EVENT_NONE ||
            !game.sensors_disabled)
            return fail_test(
                error, error_size,
                "Matrix security action did not alter the physical facility");
    }

    if (!matrix_test_enter(&game))
        return fail_test(error, error_size, "damage-routing fixture failed");
    {
        int condition = game.crew[game.matrix_operator].deck_condition;
        int stun = game.crew[game.matrix_operator].stun;
        int persona = game.matrix_persona;
        game.matrix_ice_id = CHUM_ICE_BLACK;
        game.matrix_ice_hp =
            game_content_matrix_ice(CHUM_ICE_BLACK)->integrity;
        matrix_turn(&game);
        if (game.crew[game.matrix_operator].deck_condition >= condition ||
            game.crew[game.matrix_operator].stun <= stun ||
            game.matrix_persona >= persona)
            return fail_test(
                error, error_size,
                "persona, deck, and Stun damage were not distinct");
    }
    game_init(&game);
    game.crew[CHUM_ROLE_DECKER].deck_condition -= 12;
    {
        int credits = game.credits;
        const chum_cyberdeck *deck = game_content_cyberdeck(
            game.crew[CHUM_ROLE_DECKER].deck_id);
        if (game_open_services(&game) == GAME_EVENT_NONE ||
            game_service_purchase(
                &game, CHUM_SERVICE_DECK_REPAIR,
                CHUM_ROLE_DECKER) != GAME_EVENT_REWARD ||
            game.crew[CHUM_ROLE_DECKER].deck_condition !=
                deck->max_condition ||
            game.credits >= credits)
            return fail_test(
                error, error_size,
                "deck damage did not retain a distinct paid repair path");
    }

    {
        int move_x;
        int move_y;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !find_world_tile(&game, 'T', &game.player_x, &game.player_y) ||
            game_enter_matrix(&game) != GAME_EVENT_MATRIX)
            return fail_test(error, error_size, "clean trace fixture failed");
        game.trace = 20;
        game.matrix_trace_stage = CHUM_TRACE_ACQUIRING;
        if (game_matrix_disconnect(&game, false) != GAME_EVENT_MATRIX ||
            game.facility_alert != CHUM_ALERT_UNAWARE)
            return fail_test(
                error, error_size,
                "voluntary disconnect did not cancel acquisition");

        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !find_world_tile(&game, 'T', &game.player_x, &game.player_y) ||
            game_enter_matrix(&game) != GAME_EVENT_MATRIX)
            return fail_test(error, error_size, "locked trace fixture failed");
        game.trace = 80;
        game.matrix_trace_stage = CHUM_TRACE_LOCKED;
        game.matrix_trace_consequence = 1;
        if (game_matrix_disconnect(&game, false) != GAME_EVENT_TRACE ||
            game.facility_alert < CHUM_ALERT_ALARMED ||
            (game.consequence_flags &
             CHUM_CONSEQUENCE_ALARM_HISTORY) == 0u)
            return fail_test(
                error, error_size,
                "locked trace did not survive voluntary disconnect");

        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !find_world_tile(&game, 'T', &game.player_x, &game.player_y) ||
            game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
            !matrix_find_node(
                &game, 'O', &game.matrix_x, &game.matrix_y))
            return fail_test(
                error, error_size, "traced success fixture failed");
        game.trace = 80;
        game.matrix_trace_stage = CHUM_TRACE_LOCKED;
        game.matrix_trace_consequence = 1;
        {
            const chum_matrix_objective *objective =
                game_content_matrix_objective(game.matrix_objective_id);
            int matrix_mission = game.mission_id;
            uint32_t matrix_story_bit;
            chum_program required =
                (chum_program)objective->required_effect;
            if (matrix_mission < 0 ||
                matrix_mission >= CHUM_MISSION_COUNT)
                return fail_test(
                    error, error_size,
                    "traced success has no authored mission context");
            matrix_story_bit = UINT32_C(1) <<
                (CHUM_CONSEQUENCE_MATRIX_SHIFT +
                 (unsigned int)matrix_mission);
            game.crew[game.matrix_operator].active_program_mask =
                program_bit((int)required);
            game.crew[game.matrix_operator].
                program_cooldown[(int)required] = 0;
            if (game_matrix_action(&game, required) !=
                    GAME_EVENT_MATRIX_SUCCESS ||
                game.facility_alert < CHUM_ALERT_ALARMED ||
                (game.consequence_flags & matrix_story_bit) == 0u ||
                (game.consequence_flags &
                 CHUM_CONSEQUENCE_ALARM_HISTORY) == 0u)
                return fail_test(
                    error, error_size,
                    "traced success did not apply source consequences");
        }

        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !find_world_tile(&game, 'T', &game.player_x, &game.player_y) ||
            game_enter_matrix(&game) != GAME_EVENT_MATRIX)
            return fail_test(error, error_size, "forced trace fixture failed");
        game.trace = 99;
        if (game_matrix_action(&game, CHUM_PROGRAM_SPIKE) ==
                GAME_EVENT_NONE ||
            game.mode != GAME_MODE_ENCOUNTER ||
            game.facility_alert != CHUM_ALERT_LOCKDOWN)
            return fail_test(
                error, error_size,
                "forced dump did not resolve into physical security");
    }

    for (index = 1; index <= 10000; ++index) {
        chum_matrix_generated_map generated;
        int owner = index % CHUM_FACTION_COUNT;
        int tier = 1 + index % 4;
        chum_matrix_objective_kind objective =
            (chum_matrix_objective_kind)(
                index % CHUM_MATRIX_OBJECTIVE_COUNT);
        chum_alert_level alert =
            (chum_alert_level)(index % 4);
        int role_count[256] = {0};
        if (!game_matrix_generate(
                owner, tier, objective, alert, (uint32_t)index,
                &generated))
            return fail_test(
                error, error_size,
                "procedural Matrix generator rejected a legal seed");
        for (y = 0; y < CHUM_MATRIX_ROWS; ++y)
            for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x)
                role_count[(unsigned char)generated.rows[y][x]]++;
        if (role_count['S'] != 1 || role_count['O'] != 1 ||
            role_count['E'] != 1 || role_count['C'] != 1 ||
            role_count['D'] != 1 || role_count['G'] != 1 ||
            role_count['X'] != 1 || role_count['U'] != 1 ||
            role_count['I'] != generated.ice_count ||
            !matrix_rows_reachable(&generated, 'O') ||
            !matrix_rows_reachable(&generated, 'E') ||
            generated.difficulty < 13 || generated.difficulty > 70)
            return fail_test(
                error, error_size,
                "procedural Matrix topology or difficulty is invalid");
    }

    if (!matrix_test_enter(&game) ||
        game_matrix_load_program(&game, CHUM_PROGRAM_SIPHON) ==
            GAME_EVENT_NONE ||
        game_matrix_file_acquire(
            &game, game.matrix_operator, 6) != GAME_EVENT_REWARD)
        return fail_test(error, error_size, "v15 Matrix save fixture failed");
    game.matrix_mapped_high |= CHUM_MATRIX_CORE_ACCESS;
    game.crew[game.matrix_operator].
        program_cooldown[CHUM_PROGRAM_SPOOF] = 2;
    if (!game_validate(&game, error, error_size) ||
        game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        restored.matrix_system_seed != game.matrix_system_seed ||
        restored.matrix_mapped_high != game.matrix_mapped_high ||
        restored.crew[game.matrix_operator].matrix_file_mask !=
            game.crew[game.matrix_operator].matrix_file_mask ||
        restored.crew[game.matrix_operator].
            program_cooldown[CHUM_PROGRAM_SPOOF] != 2 ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "v15 Matrix state did not round-trip canonically");

    if (error && error_size) error[0] = '\0';
    return true;
}
