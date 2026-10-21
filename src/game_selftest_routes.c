/*
 * Campaign route, run resolution, runner AI, and full campaign selftests.
 */

#include "game_internal.h"

static bool prepare_campaign_matrix_redundancy(game_state *game)
{
    const chum_mission *mission;
    const chum_matrix_system *system;
    const chum_matrix_objective *objective;
    const chum_program_record *program;
    uint32_t bit;
    int active_count = 0;
    int ready_count = 0;
    int target_count;
    int owner;

    if (!game || game->mode != GAME_MODE_SERVICES)
        return false;
    mission = game_content_mission(game->mission_stage);
    if (!mission) return true;
    system = game_content_matrix_system(mission->matrix_system_id);
    objective = system ?
        game_content_matrix_objective(system->objective_id) : NULL;
    program = objective ?
        game_content_program((int)objective->required_effect) : NULL;
    if (!system || !objective || !program)
        return false;
    bit = program_bit((int)objective->required_effect);
    if (bit == 0u) return false;

    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        const chum_crew_member *member = &game->crew[owner];
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        if (!member_on_active_roster(member)) continue;
        active_count++;
        if (deck && deck->tier >= program->minimum_tier &&
            member->deck_condition > 0 &&
            (member->program_library_mask & bit) != 0u)
            ready_count++;
    }
    target_count = minimum_int(2, active_count);
    while (ready_count < target_count) {
        int candidate = -1;
        int candidate_score = -1;
        chum_crew_member *member;
        const chum_cyberdeck *deck;
        const chum_cyberdeck *upgrade = NULL;
        int deck_id = -1;
        int preparation_cost = 0;

        for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
            const chum_crew_member *entry = &game->crew[owner];
            const chum_cyberdeck *entry_deck =
                game_content_cyberdeck(entry->deck_id);
            int score;
            if (!member_on_active_roster(entry) || !entry_deck ||
                (entry_deck->tier >= program->minimum_tier &&
                 entry->deck_condition > 0 &&
                 (entry->program_library_mask & bit) != 0u))
                continue;
            score = entry->skills[CHUM_SKILL_MATRIX] * 10 +
                    entry_deck->tier;
            if (score > candidate_score) {
                candidate = owner;
                candidate_score = score;
            }
        }
        if (candidate < 0) return false;
        member = &game->crew[candidate];
        deck = game_content_cyberdeck(member->deck_id);
        if (!deck) return false;
        if (deck->tier < program->minimum_tier) {
            for (deck_id = 0; deck_id < CHUM_CYBERDECK_COUNT; ++deck_id) {
                upgrade = game_content_cyberdeck(deck_id);
                if (upgrade &&
                    upgrade->tier >= program->minimum_tier)
                    break;
            }
            if (deck_id >= CHUM_CYBERDECK_COUNT || !upgrade)
                return false;
            preparation_cost += upgrade->price;
        } else if (member->deck_condition <= 0) {
            preparation_cost += 25;
        }
        if ((member->program_library_mask & bit) == 0u)
            preparation_cost += program->price;
        if (game->credits < preparation_cost)
            return ready_count > 0;
        if (deck->tier < program->minimum_tier) {
            if (game_deck_upgrade(game, candidate, deck_id) !=
                GAME_EVENT_REWARD)
                return false;
        } else if (member->deck_condition <= 0 &&
                   deck_repair_service(game, candidate) !=
                       GAME_EVENT_REWARD) {
            return false;
        }
        if ((member->program_library_mask & bit) == 0u &&
            game_program_toggle(
                game, candidate,
                (chum_program)objective->required_effect) ==
                GAME_EVENT_NONE)
            return false;
        deck = game_content_cyberdeck(member->deck_id);
        if (!deck || deck->tier < program->minimum_tier ||
            member->deck_condition <= 0 ||
            (member->program_library_mask & bit) == 0u)
            return false;
        ready_count++;
    }
    return true;
}

static bool prepare_campaign_crew(game_state *game)
{
    int ammo_id;
    int owner;
    if (!game || !travel_to_area(game, 0) ||
        !route_world_to(game, 'P') ||
        game_open_services(game) == GAME_EVENT_NONE)
        return false;
    if (game_safehouse_callback_pending_runner(game) >= 0 &&
        game_action(game) == GAME_EVENT_NONE)
        return false;
    for (owner = 1; owner < CHUM_CREW_COUNT; ++owner)
        if ((game->crew[owner].runner_state == CHUM_RUNNER_AVAILABLE ||
             game->crew[owner].runner_state == CHUM_RUNNER_CAPTURED) &&
            game_service_purchase(
                game, CHUM_SERVICE_RUNNER_CONTRACT,
                owner) == GAME_EVENT_NONE)
            return false;
    if (game_service_purchase(
            game, CHUM_SERVICE_REST,
            game->active_crew) == GAME_EVENT_NONE)
        return false;
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner)
        if (member_on_active_roster(&game->crew[owner]) &&
            game_service_purchase(
                game, CHUM_SERVICE_CLINIC,
                owner) == GAME_EVENT_NONE)
            return false;
    if (!prepare_campaign_matrix_redundancy(game))
        return false;
    if (game_service_purchase(
            game, CHUM_SERVICE_STASH,
            game->active_crew) == GAME_EVENT_NONE ||
        game->mode != GAME_MODE_INVENTORY)
        return false;

    for (ammo_id = 0; ammo_id < CHUM_AMMO_COUNT; ++ammo_id) {
        for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
            const chum_equipment *owner_weapon =
                game_content_equipment(game->crew[owner].weapon_id);
            int quantity = game->stash_ammo[ammo_id];
            if (!member_on_active_roster(&game->crew[owner]) ||
                !owner_weapon || owner_weapon->ammo_id != ammo_id ||
                quantity <= 0)
                continue;
            if (game_inventory_transfer(
                    game, -1, owner, CHUM_INVENTORY_AMMO,
                    ammo_id, quantity) == GAME_EVENT_NONE)
                return false;
            break;
        }
    }
    if (game_back(game) == GAME_EVENT_NONE)
        return false;

    if (!travel_to_area(game, 1) ||
        !route_world_to(game, 'N') ||
        game_open_vendor(game) == GAME_EVENT_NONE ||
        game->mode != GAME_MODE_VENDOR)
        return false;
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        chum_crew_member *member = &game->crew[owner];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        if (!member_on_active_roster(member)) continue;
        if (!weapon || weapon->ammo_id < 0) return false;
        while (member->ammo[weapon->ammo_id] < 50) {
            int before = member->ammo[weapon->ammo_id];
            if (game_vendor_buy(
                    game, owner, CHUM_INVENTORY_AMMO,
                    weapon->ammo_id) == GAME_EVENT_NONE ||
                member->ammo[weapon->ammo_id] <= before)
                return false;
        }
    }
    return game_back(game) != GAME_EVENT_NONE;
}

static bool prepare_campaign_route_crew(game_state *game)
{
    int owner;
    if (!prepare_campaign_crew(game) ||
        !travel_to_area(game, 0) ||
        !route_world_to(game, 'N') ||
        game_open_vendor(game) == GAME_EVENT_NONE ||
        game->mode != GAME_MODE_VENDOR)
        return false;
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        chum_crew_member *member = &game->crew[owner];
        if (!member_on_active_roster(member)) continue;
        while (member->inventory[0] < 2) {
            int before = member->inventory[0];
            if (game_vendor_buy(
                    game, owner, CHUM_INVENTORY_ITEMS, 0) ==
                    GAME_EVENT_NONE ||
                member->inventory[0] <= before)
                return false;
        }
    }
    if (game_back(game) == GAME_EVENT_NONE ||
        !route_world_to(game, 'P') ||
        game_open_services(game) == GAME_EVENT_NONE)
        return false;
    if (game_safehouse_callback_pending_runner(game) >= 0 &&
        game_action(game) == GAME_EVENT_NONE)
        return false;
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        if (member_on_active_roster(&game->crew[owner]) &&
            game->crew[owner].runner_state != CHUM_RUNNER_ACTIVE) {
            if (game_service_purchase(
                    game, CHUM_SERVICE_REST,
                    game->active_crew) == GAME_EVENT_NONE)
                return false;
            break;
        }
    }
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner)
        if (member_on_active_roster(&game->crew[owner]) &&
            game->crew[owner].runner_state != CHUM_RUNNER_ACTIVE)
            return false;
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner)
        if (member_on_active_roster(&game->crew[owner]) &&
            game_service_purchase(
                game, CHUM_SERVICE_DECK_REPAIR,
                owner) == GAME_EVENT_NONE)
            return false;
    return game_back(game) != GAME_EVENT_NONE &&
           game->mode == GAME_MODE_WORLD;
}

typedef struct campaign_route_profile {
    const char *id;
    int optional_cycles;
    uint32_t optional_seed;
    int finale_choice;
    int ending_cinematic;
} campaign_route_profile;

static const campaign_route_profile campaign_route_profiles[] = {
    {
        "low", 0, UINT32_C(0), 0,
        CHUM_CINEMATIC_BREAKWATER
    },
    {
        "median", 1, UINT32_C(7000), 2,
        CHUM_CINEMATIC_GLASS_HARBOR
    },
    {
        "high", 3, UINT32_C(14000), 3,
        CHUM_CINEMATIC_PRICE_OF_FRIENDS
    }
};

static bool fail_campaign_route_test(
    char *error, size_t error_size,
    const char *profile, const char *step,
    const game_state *game)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size,
            "%s route failed at %s "
            "(stage=%d mission=%d phase=%d mode=%d area=%d "
            "contract=%d family=%d objectives=%02x/%02x "
            "history=%d): %.24s",
            profile ? profile : "campaign", step ? step : "unknown",
            game ? game->mission_stage : -1,
            game ? game->mission_id : -1,
            game ? game->mission_phase : -1,
            game ? (int)game->mode : -1,
            game ? game->area_id : -1,
            game ? (int)game->generated_contract.state : -1,
            game ? (int)game->generated_contract.family : -1,
            game ?
                (unsigned int)game->generated_contract.completed_mask : 0u,
            game ?
                (unsigned int)game->generated_contract.objective_mask : 0u,
            game ? game->contract_history_count : -1,
            game ? game->message : "missing game");
    return false;
}

static bool run_campaign_optional_contract(
    game_state *game, uint32_t seed, int expected_family,
    const char *profile, uint32_t *family_mask,
    chum_campaign_route_report *report,
    char *error, size_t error_size)
{
    chum_contract contract;
    int history_before;
    int history_after;
    int mission_stage;
    int mission_id;
    int mission_phase;
    uint32_t mission_flags;
    int target_area;
    int adjacent_area;

    if (!game || game->mode != GAME_MODE_WORLD)
        return fail_campaign_route_test(
            error, error_size, profile, "optional setup", game);
    history_before = game->contract_history_count;
    mission_stage = game->mission_stage;
    mission_id = game->mission_id;
    mission_phase = game->mission_phase;
    mission_flags = game->mission_flags;
    if (!game_contract_generate(game, seed) ||
        (int)game->generated_contract.family != expected_family ||
        game_contract_negotiate(game, false) == GAME_EVENT_NONE ||
        game_contract_accept(game) == GAME_EVENT_NONE ||
        game_contract_activate(game) == GAME_EVENT_NONE)
        return fail_campaign_route_test(
            error, error_size, profile, "optional activation", game);

    contract = game->generated_contract;
    target_area = contract.target_area;
    if (!travel_to_area(game, target_area))
        return fail_campaign_route_test(
            error, error_size, profile, "optional travel", game);
    if ((contract.objective_mask & CHUM_OBJECTIVE_MATRIX) != 0u) {
        if (!route_world_to(game, 'T') ||
            game_enter_matrix(game) != GAME_EVENT_MATRIX ||
            !complete_matrix_objective_script(game))
            return fail_campaign_route_test(
                error, error_size, profile, "optional Matrix path", game);
    } else {
        if (!route_world_to(game, 'J') ||
            (game->mode == GAME_MODE_ENCOUNTER &&
             !resolve_scripted_encounter(game)))
            return fail_campaign_route_test(
                error, error_size, profile, "optional physical path", game);
    }
    if ((contract.objective_mask & CHUM_OBJECTIVE_EXTRACT) != 0u) {
        adjacent_area =
            target_area +
            (target_area + 1 < CHUM_DISTRICT_COUNT ? 1 : -1);
        if (!travel_to_area(game, adjacent_area))
            return fail_campaign_route_test(
                error, error_size, profile, "optional extraction", game);
    }
    if (game->generated_contract.state != CHUM_CONTRACT_SUCCESS)
        return fail_campaign_route_test(
            error, error_size, profile, "optional resolution", game);
    if (game_open_terminal(game) == GAME_EVENT_NONE ||
        game_terminal_move(game, 0, 1) == GAME_EVENT_NONE ||
        game_terminal_action(game) == GAME_EVENT_NONE ||
        game->generated_contract.state != CHUM_CONTRACT_SETTLED)
        return fail_campaign_route_test(
            error, error_size, profile, "optional settlement", game);

    history_after =
        history_before < CHUM_CONTRACT_HISTORY_COUNT ?
        history_before + 1 : CHUM_CONTRACT_HISTORY_COUNT;
    if (game->contract_history_count != history_after ||
        (int)game->contract_history[history_after - 1].family !=
            expected_family ||
        game->contract_history[history_after - 1].settled_reward <= 0 ||
        game->mission_stage != mission_stage ||
        game->mission_id != mission_id ||
        game->mission_phase != mission_phase ||
        game->mission_flags != mission_flags ||
        game_back(game) == GAME_EVENT_NONE ||
        game->mode != GAME_MODE_WORLD ||
        !game_validate(game, error, error_size))
        return fail_campaign_route_test(
            error, error_size, profile, "optional invariant", game);

    if (family_mask)
        *family_mask |=
            UINT32_C(1) << (unsigned int)expected_family;
    if (report) {
        report->optional_contracts++;
        if (expected_family == CHUM_RUN_MATRIX)
            report->matrix_optional_contracts++;
        else
            report->physical_optional_contracts++;
    }
    return true;
}

static bool run_campaign_optional_family(
    game_state *game, uint32_t first_seed, int expected_family,
    const char *profile, uint32_t *family_mask, uint32_t *template_mask,
    chum_campaign_route_report *report,
    char *error, size_t error_size)
{
    enum { CAMPAIGN_OPTIONAL_SEED_ATTEMPTS = 64 };
    char candidate_error[192];
    int attempt;
    for (attempt = 0;
         attempt < CAMPAIGN_OPTIONAL_SEED_ATTEMPTS; ++attempt) {
        game_state candidate = *game;
        uint32_t seed =
            first_seed +
            (uint32_t)(attempt * CHUM_RUN_TEMPLATE_COUNT);
        if (!run_campaign_optional_contract(
                &candidate, seed, expected_family, profile,
                NULL, NULL, candidate_error, sizeof candidate_error))
            continue;
        {
            int template_id =
                game_contract_template_index(
                    &candidate.generated_contract);
            if (template_id < 0) continue;
            if (template_mask)
                *template_mask |=
                    UINT32_C(1) << (unsigned int)template_id;
        }
        *game = candidate;
        if (family_mask)
            *family_mask |=
                UINT32_C(1) << (unsigned int)expected_family;
        if (report) {
            report->optional_contracts++;
            if (expected_family == CHUM_RUN_MATRIX)
                report->matrix_optional_contracts++;
            else
                report->physical_optional_contracts++;
        }
        return true;
    }
    if (error && error_size)
        (void)snprintf(
            error, error_size,
            "%s route found no playable seed for optional family %d "
            "from %u after %d attempts",
            profile ? profile : "campaign", expected_family,
            (unsigned int)first_seed,
            CAMPAIGN_OPTIONAL_SEED_ATTEMPTS);
    return false;
}

static bool run_campaign_mission_script(
    game_state *game, int mission_index, int choice_index)
{
    const chum_dialogue *dialogue =
        game_content_dialogue(mission_index);
    const chum_mission *mission;
    bool negotiated_site_route;
    int candidate;
    if (!dialogue) {
        set_message(game, "Campaign replay found no authored dialogue.");
        return false;
    }
    if (!travel_to_area(game, dialogue->area_id)) {
        (void)snprintf(
            game->message, sizeof game->message,
            "Campaign replay could not reach dialogue area %d.",
            dialogue->area_id);
        return false;
    }
    if (!route_world_to(game, 'N')) {
        set_message(game, "Campaign replay could not reach its contact.");
        return false;
    }
    if (game_action(game) == GAME_EVENT_NONE)
        return false;
    if (choice_index < 0 || choice_index >= (int)dialogue->choice_count ||
        !game_dialogue_choice_visible(
            game, &dialogue->choices[choice_index]) ||
        !game_dialogue_choice_available(
            game, &dialogue->choices[choice_index], NULL, 0u)) {
        choice_index = -1;
        for (candidate = 0;
             candidate < (int)dialogue->choice_count; ++candidate) {
            if (game_dialogue_choice_visible(
                    game, &dialogue->choices[candidate]) &&
                game_dialogue_choice_available(
                    game, &dialogue->choices[candidate], NULL, 0u)) {
                choice_index = candidate;
                break;
            }
        }
    }
    if (choice_index < 0 ||
        game_dialogue_choose(game, choice_index) == GAME_EVENT_NONE)
        return false;
    negotiated_site_route =
        mission_index == CHUM_MISSION_COUNT - 1 &&
        choice_index == 3;
    mission = game_content_mission(game->mission_id);
    if (!mission || !travel_to_area(game, mission->target_area))
        return false;
    if (negotiated_site_route) {
        int best_crew = -1;
        int best_social = -1;
        int crew_index;
        for (crew_index = 0;
             crew_index < CHUM_CREW_COUNT; ++crew_index) {
            chum_derived_stats derived;
            if (!member_conscious(&game->crew[crew_index]) ||
                !game_derive_stats(
                    &game->crew[crew_index], &derived))
                continue;
            if (derived.social_score > best_social) {
                best_crew = crew_index;
                best_social = derived.social_score;
            }
        }
        if (best_crew < 0)
            return false;
        game->active_crew = best_crew;
        if (game_facility_negotiate(game) == GAME_EVENT_NONE ||
            !game->facility_clearance ||
            !route_world_to(game, 'J') ||
            (game->mode == GAME_MODE_ENCOUNTER &&
             !resolve_scripted_encounter(game)))
            return false;
    } else {
        if (!route_world_to(game, 'J') ||
            game->mode != GAME_MODE_ENCOUNTER ||
            !resolve_scripted_encounter(game))
            return false;
    }
    if (mission->cinematic_trigger == CHUM_STORY_TRIGGER_ENCOUNTER &&
        !resolve_campaign_story(game, mission->cinematic_id))
        return false;
    if (game->mode != GAME_MODE_WORLD ||
        (game->mission_phase != 3 && game->mission_phase != 4))
        return false;
    if (game->mission_phase == 3 ||
        mission->cinematic_trigger == CHUM_STORY_TRIGGER_MATRIX ||
        ((game->story_contract.objective_mask &
          CHUM_OBJECTIVE_MATRIX) != 0u &&
         (game->story_contract.completed_mask &
          CHUM_OBJECTIVE_MATRIX) == 0u)) {
        if (!route_world_to(game, 'T') ||
            game_enter_matrix(game) != GAME_EVENT_MATRIX)
            return false;
        if (!complete_matrix_objective_script(game))
            return false;
        if (mission->cinematic_trigger == CHUM_STORY_TRIGGER_MATRIX &&
            !resolve_campaign_story(game, mission->cinematic_id))
            return false;
    }
    if (!route_world_to(game, game->area_id == 1 ? '<' : 'E'))
        return false;
    if ((game->mode == GAME_MODE_CINEMATIC ||
         game->mode == GAME_MODE_INTERLUDE) &&
        !resolve_campaign_story(game, mission->cinematic_id))
        return false;
    if (mission_index == 2 &&
        (game->cinematic_seen_mask & cinematic_bit(9)) == 0u)
        return false;
    return game->mission_stage == mission_index + 1 &&
           game->mission_id == -1;
}

static bool run_campaign_script(game_state *game)
{
    int mission_index;
    for (mission_index = 0; mission_index < CHUM_MISSION_COUNT;
         ++mission_index) {
        int choice_index = mission_index == 1 ? 1 : 0;
        if (!run_campaign_mission_script(
                game, mission_index, choice_index))
            return false;
        if (mission_index + 1 < CHUM_MISSION_COUNT &&
            !prepare_campaign_crew(game))
            return false;
    }
    return true;
}

static bool run_campaign_route_script(
    game_state *game, const campaign_route_profile *profile,
    uint32_t *family_mask, uint32_t *template_mask,
    chum_campaign_route_report *report,
    char *error, size_t error_size)
{
    int mission_index;
    if (!game || !profile) return false;
    for (mission_index = 0; mission_index < CHUM_MISSION_COUNT;
         ++mission_index) {
        int choice_index = mission_index == 1 ? 1 : 0;
        if (mission_index + 2 == CHUM_MISSION_COUNT &&
            profile->finale_choice == 3)
            choice_index = 1;
        if (mission_index + 1 == CHUM_MISSION_COUNT) {
            int cycle;
            for (cycle = 0; cycle < profile->optional_cycles; ++cycle) {
                int family;
                for (family = 0;
                     family < CHUM_RUN_FAMILY_COUNT; ++family) {
                    uint32_t seed =
                        profile->optional_seed +
                        (uint32_t)(cycle * 700 + family);
                    if (!run_campaign_optional_family(
                            game, seed, family, profile->id,
                            family_mask, template_mask, report,
                            error, error_size))
                        return false;
                    if (!prepare_campaign_route_crew(game))
                        return fail_campaign_route_test(
                            error, error_size, profile->id,
                            "optional recovery", game);
                }
            }
            choice_index = profile->finale_choice;
        }
        if (!run_campaign_mission_script(
                game, mission_index, choice_index))
            return fail_campaign_route_test(
                error, error_size, profile->id,
                "story mission", game);
        if (report) report->story_missions++;
        if (mission_index + 1 < CHUM_MISSION_COUNT &&
            !prepare_campaign_crew(game))
            return fail_campaign_route_test(
                error, error_size, profile->id,
                "story recovery", game);
    }
    if (game->mission_stage != CHUM_MISSION_COUNT ||
        game->mission_id != -1 ||
        game_dialogue_recorded_choice(
            game, CHUM_DIALOGUE_COUNT - 1) != profile->finale_choice ||
        finale_ending_cinematic(game) != profile->ending_cinematic ||
        (game->cinematic_seen_mask &
         cinematic_bit(profile->ending_cinematic)) == 0u ||
        game->mode != GAME_MODE_WORLD ||
        !game_validate(game, error, error_size))
        return fail_campaign_route_test(
            error, error_size, profile->id,
            "completed campaign invariant", game);
    return true;
}

static bool campaign_route_canonical_payload(
    const game_state *game, const char *profile,
    uint8_t payload[GAME_SAVE_BYTES],
    char *error, size_t error_size)
{
    game_state restored;
    uint8_t encoded[GAME_SAVE_BYTES];
    if (!game ||
        game_save_encode(game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, GAME_SAVE_BYTES) ||
        !game_validate(&restored, error, error_size) ||
        game_save_encode(&restored, encoded) != GAME_SAVE_BYTES ||
        memcmp(payload, encoded, GAME_SAVE_BYTES) != 0)
        return fail_campaign_route_test(
            error, error_size, profile,
            "canonical save round trip", game);
    return true;
}

bool game_campaign_route_selftest(
    char *error, size_t error_size,
    chum_campaign_route_report *report)
{
    enum { CAMPAIGN_ROUTE_SOAK_TICKS = 4096 };
    chum_campaign_route_report result = {0};
    uint8_t route_payloads[
        sizeof campaign_route_profiles /
        sizeof campaign_route_profiles[0]][GAME_SAVE_BYTES];
    uint32_t ending_mask = 0u;
    size_t profile_index;

    for (profile_index = 0u;
         profile_index <
             sizeof campaign_route_profiles /
             sizeof campaign_route_profiles[0];
         ++profile_index) {
        const campaign_route_profile *profile =
            &campaign_route_profiles[profile_index];
        game_state first;
        game_state second;
        uint8_t first_payload[GAME_SAVE_BYTES];
        uint8_t second_payload[GAME_SAVE_BYTES];
        uint32_t *family_mask = profile_index == 1u ?
            &result.median_family_mask :
            (profile_index == 2u ? &result.high_family_mask : NULL);
        uint32_t *template_mask = profile_index == 1u ?
            &result.median_template_mask :
            (profile_index == 2u ? &result.high_template_mask : NULL);
        int optional_before = result.optional_contracts;
        int tick;

        game_init(&first);
        game_init(&second);
        if (!run_campaign_route_script(
                &first, profile, family_mask, template_mask, &result,
                error, error_size) ||
            !run_campaign_route_script(
                &second, profile, NULL, NULL, NULL,
                error, error_size))
            return false;
        if (profile_index == 0u)
            result.low_optional_contracts =
                result.optional_contracts - optional_before;
        else if (profile_index == 1u)
            result.median_optional_contracts =
                result.optional_contracts - optional_before;
        else
            result.high_optional_contracts =
                result.optional_contracts - optional_before;

        for (tick = 0; tick < CAMPAIGN_ROUTE_SOAK_TICKS; ++tick) {
            game_update(&first);
            game_update(&second);
            if (tick % 256 == 0 &&
                (!game_validate(&first, error, error_size) ||
                 !game_validate(&second, error, error_size)))
                return false;
        }
        result.soak_ticks += CAMPAIGN_ROUTE_SOAK_TICKS;
        if (!campaign_route_canonical_payload(
                &first, profile->id, first_payload,
                error, error_size) ||
            !campaign_route_canonical_payload(
                &second, profile->id, second_payload,
                error, error_size))
            return false;
        result.canonical_roundtrips += 2;
        if (memcmp(
                first_payload, second_payload,
                GAME_SAVE_BYTES) != 0)
            return fail_campaign_route_test(
                error, error_size, profile->id,
                "deterministic replay comparison", &first);
        result.deterministic_pairs++;
        (void)memcpy(
            route_payloads[profile_index],
            first_payload, GAME_SAVE_BYTES);
        if ((ending_mask &
             cinematic_bit(profile->ending_cinematic)) == 0u) {
            ending_mask |= cinematic_bit(profile->ending_cinematic);
            result.ending_variants++;
        }
        result.routes++;
    }

    result.low_hash = kilixstate_crc32(
        route_payloads[0], GAME_SAVE_BYTES);
    result.median_hash = kilixstate_crc32(
        route_payloads[1], GAME_SAVE_BYTES);
    result.high_hash = kilixstate_crc32(
        route_payloads[2], GAME_SAVE_BYTES);
    result.aggregate_hash = kilixstate_crc32(
        route_payloads, sizeof route_payloads);

    if (result.routes != 3 ||
        result.story_missions != 3 * CHUM_MISSION_COUNT ||
        result.low_optional_contracts != 0 ||
        result.median_optional_contracts != CHUM_RUN_FAMILY_COUNT ||
        result.high_optional_contracts !=
            3 * CHUM_RUN_FAMILY_COUNT ||
        result.optional_contracts != 4 * CHUM_RUN_FAMILY_COUNT ||
        result.median_family_mask !=
            (UINT32_C(1) << CHUM_RUN_FAMILY_COUNT) - UINT32_C(1) ||
        result.high_family_mask !=
            (UINT32_C(1) << CHUM_RUN_FAMILY_COUNT) - UINT32_C(1) ||
        result.median_template_mask != UINT32_C(0x092492) ||
        result.high_template_mask !=
            (UINT32_C(1) << CHUM_RUN_TEMPLATE_COUNT) - UINT32_C(1) ||
        result.matrix_optional_contracts != 4 ||
        result.physical_optional_contracts != 24 ||
        result.ending_variants != 3 ||
        result.deterministic_pairs != 3 ||
        result.canonical_roundtrips != 6 ||
        result.soak_ticks !=
            3 * CAMPAIGN_ROUTE_SOAK_TICKS)
        return fail_test(
            error, error_size,
            "campaign route acceptance coverage is incomplete");
    if (result.low_hash == result.median_hash ||
        result.low_hash == result.high_hash ||
        result.median_hash == result.high_hash)
        return fail_test(
            error, error_size,
            "campaign route profiles produced indistinguishable saves");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool prepare_run_resolution_fixture(game_state *game)
{
    uint32_t seed;
    if (!game) return false;
    for (seed = UINT32_C(7); seed < UINT32_C(4096);
         seed += (uint32_t)CHUM_RUN_FAMILY_COUNT) {
        int crew;
        game_init(game);
        game->contact_mask =
            (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
        game->map_mask =
            (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
        game->mission_stage = CHUM_MISSION_COUNT;
        game->credits = 500;
        for (crew = 0; crew < CHUM_CREW_COUNT; ++crew) {
            game->crew[crew].hp = game->crew[crew].max_hp;
            game->crew[crew].stun = 0;
        }
        if (!game_contract_generate(game, seed) ||
            game->generated_contract.family != CHUM_RUN_BODYGUARD ||
            game->generated_contract.target_area != 2)
            continue;
        if (game_contract_negotiate(game, false) == GAME_EVENT_NONE ||
            game_contract_accept(game) == GAME_EVENT_NONE ||
            game_contract_activate(game) == GAME_EVENT_NONE ||
            !travel_to_area(game, game->generated_contract.target_area))
            return false;
        return game->mode == GAME_MODE_WORLD &&
               game->area_id == game->generated_contract.target_area &&
               game->generated_contract.state == CHUM_CONTRACT_ACTIVE;
    }
    return false;
}

static const chum_area_action *run_resolution_action(
    const game_state *game, chum_area_action_effect effect,
    bool opportunity)
{
    const chum_area *area = current_area(game);
    size_t index;
    if (!area) return NULL;
    for (index = 0u; index < area->action_count; ++index) {
        const chum_area_action *action = &area->actions[index];
        if (action->effect == effect &&
            action->contract_opportunity == opportunity)
            return action;
    }
    return NULL;
}

static bool record_run_resolution_required(
    game_state *game, chum_contract_outcome outcome)
{
    uint32_t objective;
    if (!game ||
        game->generated_contract.state != CHUM_CONTRACT_ACTIVE)
        return false;
    for (objective = (uint32_t)CHUM_OBJECTIVE_ARRIVE;
         objective <= (uint32_t)CHUM_OBJECTIVE_PROTECT;
         objective <<= 1u) {
        if ((game->generated_contract.objective_mask & objective) == 0u)
            continue;
        if (game_contract_record_objective(
                game, objective, outcome) == GAME_EVENT_NONE)
            return false;
    }
    return !game_contract_required_complete(
        &game->generated_contract);
}

static bool settle_run_resolution_variant(
    game_state *game, chum_contract_outcome outcome)
{
    return game &&
           game->generated_contract.state == CHUM_CONTRACT_SUCCESS &&
           game->generated_contract.outcome == outcome &&
           game_contract_settle(game) != GAME_EVENT_NONE &&
           game->generated_contract.state == CHUM_CONTRACT_SETTLED &&
           game->contract_history_count == 1 &&
           game->contract_history[0].outcome == outcome &&
           game->contract_history[0].settled_reward > 0;
}

static bool canonical_run_resolution_variant(
    const game_state *game, char *error, size_t error_size)
{
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    if (!game ||
        game_save_encode(game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        restored.contract_history_count != 1 ||
        restored.contract_history[0].outcome !=
            game->contract_history[0].outcome ||
        restored.contract_history[0].completed_mask !=
            game->contract_history[0].completed_mask ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "run-resolution record did not round-trip canonically");
    return true;
}

static bool run_resolution_rejection_unchanged(
    const game_state *before, const game_state *after)
{
    return before && after &&
           after->generated_contract.state ==
               before->generated_contract.state &&
           after->generated_contract.completed_mask ==
               before->generated_contract.completed_mask &&
           after->generated_contract.outcome ==
               before->generated_contract.outcome &&
           after->credits == before->credits &&
           after->campaign_hour == before->campaign_hour &&
           after->area_id == before->area_id;
}

bool game_run_resolution_selftest(
    char *error, size_t error_size,
    chum_run_resolution_report *report)
{
    static const chum_contract_outcome expected_outcomes[4] = {
        CHUM_OUTCOME_QUIET,
        CHUM_OUTCOME_LOUD,
        CHUM_OUTCOME_COLLATERAL,
        CHUM_OUTCOME_ALTERNATE
    };
    chum_run_resolution_report result = {0};
    game_state base;
    game_state variants[4];
    const chum_area_action *action;
    int family_id;
    int area_id;
    int index;

    if (report) (void)memset(report, 0, sizeof *report);
    for (family_id = 0;
         family_id < CHUM_RUN_FAMILY_COUNT; ++family_id) {
        const chum_run_family *family =
            game_content_run_family(family_id);
        if (!family || !family->optional_objective ||
            family->optional_objective_mask !=
                CHUM_OBJECTIVE_OPPORTUNITY)
            return fail_test(
                error, error_size,
                "run family optional-objective metadata differs");
        result.optional_families++;
    }
    for (area_id = 0; area_id < CHUM_AREA_COUNT; ++area_id) {
        const chum_area *area = game_content_area(area_id);
        size_t action_index;
        if (!area) return false;
        for (action_index = 0u;
             action_index < area->action_count; ++action_index)
            if (area->actions[action_index].contract_opportunity)
                result.opportunity_hotspots++;
    }
    if (!prepare_run_resolution_fixture(&base))
        return fail_test(
            error, error_size,
            "run-resolution fixture could not find a stable scenario");
    for (index = 0; index < 4; ++index)
        variants[index] = base;

    if (!record_run_resolution_required(
            &variants[0], CHUM_OUTCOME_QUIET) ||
        !travel_to_area(&variants[0], 3) ||
        !settle_run_resolution_variant(
            &variants[0], CHUM_OUTCOME_QUIET))
        return fail_test(
            error, error_size,
            "quiet district-link extraction did not settle");
    result.extraction_routes++;
    result.settlement_outcomes++;

    if (!record_run_resolution_required(
            &variants[1], CHUM_OUTCOME_LOUD) ||
        !route_world_to(&variants[1], 'E') ||
        !settle_run_resolution_variant(
            &variants[1], CHUM_OUTCOME_LOUD))
        return fail_test(
            error, error_size,
            "loud marked extraction did not settle");
    result.extraction_routes++;
    result.settlement_outcomes++;

    if (!record_run_resolution_required(
            &variants[2], CHUM_OUTCOME_COLLATERAL))
        return fail_test(
            error, error_size,
            "collateral transit extraction setup failed");
    action = run_resolution_action(
        &variants[2], CHUM_AREA_EFFECT_TRANSIT, false);
    if (!action) return false;
    variants[2].player_x = action->x;
    variants[2].player_y = action->y;
    if (game_open_services(&variants[2]) == GAME_EVENT_NONE ||
        game_service_purchase(
            &variants[2], CHUM_SERVICE_TRANSIT_FORWARD, 0) !=
            GAME_EVENT_REWARD ||
        !settle_run_resolution_variant(
            &variants[2], CHUM_OUTCOME_COLLATERAL))
        return fail_test(
            error, error_size,
            "collateral paid-transit extraction did not settle");
    result.extraction_routes++;
    result.settlement_outcomes++;

    action = run_resolution_action(
        &variants[3], CHUM_AREA_EFFECT_MESSAGE, true);
    if (!action) return false;
    variants[3].player_x = action->x;
    variants[3].player_y = action->y;
    if (game_action(&variants[3]) != GAME_EVENT_REWARD ||
        !game_contract_optional_complete(
            &variants[3].generated_contract) ||
        !record_run_resolution_required(
            &variants[3], CHUM_OUTCOME_QUIET) ||
        game_action(&variants[3]) != GAME_EVENT_REWARD ||
        variants[3].area_id != 0 ||
        !settle_run_resolution_variant(
            &variants[3], CHUM_OUTCOME_ALTERNATE))
        return fail_test(
            error, error_size,
            "optional safehouse extraction did not settle");
    result.optional_objectives++;
    result.extraction_routes++;
    result.settlement_outcomes++;

    for (index = 0; index < 4; ++index) {
        int other;
        const chum_contract *record = &variants[index].contract_history[0];
        if (record->seed != base.generated_contract.seed ||
            record->uid != base.generated_contract.uid ||
            record->family != base.generated_contract.family ||
            record->target_area != base.generated_contract.target_area ||
            record->outcome != expected_outcomes[index] ||
            !canonical_run_resolution_variant(
                &variants[index], error, error_size))
            return false;
        for (other = 0; other < index; ++other) {
            const chum_contract *prior =
                &variants[other].contract_history[0];
            if (prior->outcome == record->outcome ||
                prior->settled_reward == record->settled_reward)
                return fail_test(
                    error, error_size,
                    "run-resolution settlements are not distinct");
        }
        result.distinct_records++;
        result.canonical_roundtrips++;
    }

    {
        game_state rejected = base;
        game_state before;
        action = run_resolution_action(
            &rejected, CHUM_AREA_EFFECT_MESSAGE, true);
        if (!action) return false;
        rejected.player_x = action->x;
        rejected.player_y = action->y;
        if (game_action(&rejected) != GAME_EVENT_REWARD)
            return false;
        result.optional_objectives++;
        before = rejected;
        if (game_action(&rejected) != GAME_EVENT_CONFIRM ||
            !run_resolution_rejection_unchanged(&before, &rejected))
            return fail_test(
                error, error_size,
                "premature alternate extraction was not atomic");
        result.atomic_rejections++;
    }
    {
        game_state rejected = base;
        game_state before;
        action = run_resolution_action(
            &rejected, CHUM_AREA_EFFECT_MESSAGE, true);
        if (!action) return false;
        rejected.player_x = action->x;
        rejected.player_y = action->y;
        if (game_action(&rejected) != GAME_EVENT_REWARD ||
            !record_run_resolution_required(
                &rejected, CHUM_OUTCOME_QUIET))
            return false;
        result.optional_objectives++;
        rejected.credits = CHUM_ALTERNATE_EXTRACTION_COST - 1;
        before = rejected;
        if (game_action(&rejected) != GAME_EVENT_CONFIRM ||
            !run_resolution_rejection_unchanged(&before, &rejected))
            return fail_test(
                error, error_size,
                "unfunded alternate extraction was not atomic");
        result.atomic_rejections++;
    }
    {
        game_state rejected = base;
        game_state before;
        action = run_resolution_action(
            &rejected, CHUM_AREA_EFFECT_MESSAGE, true);
        if (!action) return false;
        rejected.player_x = action->x;
        rejected.player_y = action->y;
        if (game_action(&rejected) != GAME_EVENT_REWARD ||
            !record_run_resolution_required(
                &rejected, CHUM_OUTCOME_COLLATERAL))
            return false;
        result.optional_objectives++;
        before = rejected;
        if (game_action(&rejected) != GAME_EVENT_CONFIRM ||
            !run_resolution_rejection_unchanged(&before, &rejected))
            return fail_test(
                error, error_size,
                "collateral alternate-extraction rejection was not atomic");
        result.atomic_rejections++;
    }

    if (result.optional_families != 7 ||
        result.opportunity_hotspots != 8 ||
        result.optional_objectives != 4 ||
        result.extraction_routes != 4 ||
        result.settlement_outcomes != 4 ||
        result.distinct_records != 4 ||
        result.atomic_rejections != 3 ||
        result.canonical_roundtrips != 4)
        return fail_test(
            error, error_size,
            "run-resolution acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static void prepare_runner_ai_fixture(game_state *game)
{
    game_init(game);
    game->mode = GAME_MODE_ENCOUNTER;
    game->mission_id = -1;
    game->area_id = 0;
    game->active_crew = 0;
    game->facility_alert = CHUM_ALERT_ALARMED;
    game->enemy_count = CHUM_ENEMY_MAX;
    game->target_enemy = 0;
    game->crew[0].battle_x = 0;
    game->crew[0].battle_y = 0;
    game->crew[1].battle_x = 3;
    game->crew[1].battle_y = 3;
    game->crew[2].battle_x = 1;
    game->crew[2].battle_y = 5;
    game->crew[2].runner_state = CHUM_RUNNER_AVAILABLE;
    game->crew[1].hp = game->crew[1].max_hp;
    game->crew[1].stun = 0;
    game->crew[1].status = CHUM_STATUS_MARKED;
    game->crew[1].overwatch = 0;
    game->enemies[0] = (chum_enemy){
        0, 200, 200, 0, CHUM_STATUS_CLEAR,
        7, 3, 1, 3, 6, 100, 0
    };
    game->enemies[1] = (chum_enemy){
        0, 200, 200, 0, CHUM_STATUS_CLEAR,
        7, 5, 1, 3, 6, 100, 0
    };
    game->enemies[2] = (chum_enemy){
        0, 200, 200, 0, CHUM_STATUS_CLEAR,
        7, 1, 1, 3, 6, 100, 0
    };
}

static bool runner_ai_fixtures_match(
    const game_state *first, const game_state *second)
{
    return first->crew[1].battle_x == second->crew[1].battle_x &&
           first->crew[1].battle_y == second->crew[1].battle_y &&
           first->crew[1].overwatch == second->crew[1].overwatch &&
           memcmp(
               first->crew[1].weapon_ammo,
               second->crew[1].weapon_ammo,
               sizeof first->crew[1].weapon_ammo) == 0 &&
           first->enemies[0].hp == second->enemies[0].hp;
}

static void runner_ai_set_pressure(
    game_state *game, bool isolated)
{
    int index;
    static const int positions[CHUM_ENEMY_MAX][2] = {
        {7, 1}, {7, 3}, {7, 5}
    };
    game->facility_alert = CHUM_ALERT_ALARMED;
    game->enemy_count = CHUM_ENEMY_MAX;
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        game->enemies[index] = (chum_enemy){
            0, 200, 200, 0, CHUM_STATUS_CLEAR,
            positions[index][0], positions[index][1],
            1, 3, 6, 100, 0
        };
    }
    if (isolated) {
        game->crew[0].battle_x = 0;
        game->crew[0].battle_y = 0;
        game->crew[2].runner_state = CHUM_RUNNER_AVAILABLE;
    }
}

bool game_runner_ai_selftest(
    char *error, size_t error_size,
    chum_runner_ai_report *report)
{
    static const chum_runner_ai_action expected_actions[] = {
        CHUM_RUNNER_AI_OVERWATCH,
        CHUM_RUNNER_AI_REGROUP,
        CHUM_RUNNER_AI_WITHDRAW
    };
    static const bool expected_over_tolerance[] = {
        false, false, true
    };
    chum_runner_ai_report result = {0};
    uint32_t behavior_mask = 0u;
    int profile_index;
    int runner_id;
    if (report) (void)memset(report, 0, sizeof *report);
    if (!game_content_validate(error, error_size))
        return false;

    for (runner_id = 0;
         runner_id < CHUM_RECRUITABLE_RUNNER_COUNT;
         ++runner_id) {
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(runner_id);
        if (!runner ||
            game_authored_runner_ai_profile(runner_id) !=
                game_content_runner_ai_profile(runner->ai_profile_id))
            return fail_test(
                error, error_size,
                "authored runner AI roster binding differs");
        result.authored_runners++;
    }

    for (profile_index = 0;
         profile_index < CHUM_RUNNER_AI_PROFILE_COUNT;
         ++profile_index) {
        const chum_runner_ai_profile *authored =
            game_authored_runner_ai_profile(profile_index);
        const chum_runner_ai_profile *generated =
            game_generate_runner_ai_profile((uint32_t)profile_index);
        game_state authored_first;
        game_state authored_second;
        game_state generated_first;
        chum_runner_ai_action authored_action;
        chum_runner_ai_action repeated_action;
        chum_runner_ai_action generated_action;
        int pressure;
        if (!authored || !generated ||
            authored != game_content_runner_ai_profile(profile_index) ||
            generated != authored)
            return fail_test(
                error, error_size,
                "authored/generated runner AI profile binding differs");
        prepare_runner_ai_fixture(&authored_first);
        prepare_runner_ai_fixture(&authored_second);
        prepare_runner_ai_fixture(&generated_first);
        authored_action = companion_ai_step(
            &authored_first, 1, authored_first.active_crew, authored,
            authored->default_posture);
        repeated_action = companion_ai_step(
            &authored_second, 1, authored_second.active_crew, authored,
            authored->default_posture);
        generated_action = companion_ai_step(
            &generated_first, 1, generated_first.active_crew, generated,
            generated->default_posture);
        if (authored_action != expected_actions[profile_index] ||
            repeated_action != authored_action ||
            generated_action != authored_action ||
            !runner_ai_fixtures_match(
                &authored_first, &authored_second) ||
            !runner_ai_fixtures_match(
                &authored_first, &generated_first))
            return fail_test(
                error, error_size,
                "runner AI specialties are not reproducibly distinct");
        behavior_mask |=
            UINT32_C(1) << (unsigned int)authored_action;
        result.profiles++;
        result.generated_runners++;
        result.deterministic_replays += 2;

        prepare_runner_ai_fixture(&authored_first);
        runner_ai_set_pressure(&authored_first, false);
        pressure = runner_pressure_score(
            &authored_first, &authored_first.crew[1]);
        if ((pressure > authored->risk_tolerance) !=
            expected_over_tolerance[profile_index])
            return fail_test(
                error, error_size,
                "runner AI risk tolerance did not divide pressure");
        result.risk_checks++;
    }
    result.distinct_behaviors = 0;
    for (profile_index = 0;
         profile_index <= CHUM_RUNNER_AI_FIRE;
         ++profile_index)
        if ((behavior_mask &
             (UINT32_C(1) << (unsigned int)profile_index)) != 0u)
            result.distinct_behaviors++;

    for (profile_index = 0;
         profile_index < CHUM_RUNNER_AI_PROFILE_COUNT;
         ++profile_index) {
        const chum_runner_ai_profile *profile =
            game_content_runner_ai_profile(profile_index);
        game_state retreat;
        prepare_runner_ai_fixture(&retreat);
        if (profile_index == 0)
            retreat.crew[1].hp = 1;
        else {
            runner_ai_set_pressure(
                &retreat, profile_index == 2);
            retreat.crew[1].status = CHUM_STATUS_MARKED;
            if (profile_index == 1)
                retreat.crew[1].stun =
                    retreat.crew[1].max_stun / 2;
        }
        if (!profile ||
            !runner_should_retreat(&retreat, 1, profile) ||
            companion_ai_step(
                &retreat, 1, retreat.active_crew, profile,
                profile->default_posture) !=
                CHUM_RUNNER_AI_WITHDRAW)
            return fail_test(
                error, error_size,
                "runner AI retreat rule did not withdraw");
        result.retreat_checks++;
    }

    {
        game_state current;
        game_state restored;
        uint8_t first[GAME_SAVE_BYTES];
        uint8_t second[GAME_SAVE_BYTES];
        game_init(&current);
        if (current.crew_posture[0] != CHUM_POSTURE_HOLD ||
            current.crew_posture[1] != CHUM_POSTURE_FOLLOW ||
            current.crew_posture[2] != CHUM_POSTURE_FOLLOW ||
            game_save_encode(&current, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0)
            return fail_test(
                error, error_size,
                "runner AI posture defaults did not round-trip canonically");
        result.canonical_roundtrips++;
    }

    if (result.profiles != 3 ||
        result.authored_runners != CHUM_RECRUITABLE_RUNNER_COUNT ||
        result.generated_runners != 3 ||
        result.distinct_behaviors != 3 ||
        result.risk_checks != 3 ||
        result.retreat_checks != 3 ||
        result.deterministic_replays != 6 ||
        result.canonical_roundtrips != 1)
        return fail_test(
            error, error_size,
            "runner AI acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_campaign_selftest(char *error, size_t error_size, uint32_t *hash)
{
    game_state first;
    game_state second;
    uint8_t first_bytes[GAME_SAVE_BYTES];
    uint8_t second_bytes[GAME_SAVE_BYTES];
    int tick;
    game_init(&first);
    game_init(&second);
    if (!run_campaign_script(&first)) {
        if (error && error_size)
            (void)snprintf(error, error_size,
                           "campaign path failed stage=%d mission=%d phase=%d "
                           "mode=%d area=%d map=%08x clues=%08x "
                           "credits=%d hp=%d/%d/%d decks=%d/%d/%d: %.40s",
                           first.mission_stage, first.mission_id,
                           first.mission_phase, (int)first.mode,
                           first.area_id,
                           (unsigned int)first.map_mask,
                           (unsigned int)first.clue_mask,
                           first.credits,
                           first.crew[0].hp,
                           first.crew[1].hp, first.crew[2].hp,
                           first.crew[0].deck_condition,
                           first.crew[1].deck_condition,
                           first.crew[2].deck_condition,
                           first.message);
        return false;
    }
    if (!run_campaign_script(&second))
        return fail_test(error, error_size,
                         "second deterministic campaign path failed");
    for (tick = 0; tick < 50000; ++tick) {
        game_update(&first);
        game_update(&second);
        if (tick % 250 == 0 &&
            (!game_validate(&first, error, error_size) ||
             !game_validate(&second, error, error_size)))
            return false;
    }
    if (game_save_encode(&first, first_bytes) != GAME_SAVE_BYTES ||
        game_save_encode(&second, second_bytes) != GAME_SAVE_BYTES ||
        memcmp(first_bytes, second_bytes, GAME_SAVE_BYTES) != 0)
        return fail_test(error, error_size, "long campaign is nondeterministic");
    if (hash) *hash = kilixstate_crc32(first_bytes, sizeof first_bytes);
    if (error && error_size) error[0] = '\0';
    return true;
}
