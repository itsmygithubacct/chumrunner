/*
 * Loyalty, roster consequence, and stash lifecycle selftests.
 */

#include "game_internal.h"

static bool fail_loyalty_test(char *error, size_t error_size,
                              const char *message)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s",
            message ? message : "loyalty test failed");
    return false;
}

bool game_loyalty_selftest(
    char *error, size_t error_size,
    chum_loyalty_report *report)
{
    typedef struct loyalty_case {
        chum_loyalty_event event;
        int starting;
        int authored_delta;
        int expected;
        int category;
    } loyalty_case;
    typedef struct threshold_case {
        int loyalty;
        chum_loyalty_band expected;
    } threshold_case;
    static const loyalty_case cases[] = {
        {CHUM_LOYALTY_PAY, 5, 0, 6, 1},
        {CHUM_LOYALTY_ABANDONMENT, 5, 0, 4, -1},
        {CHUM_LOYALTY_FRIENDLY_HARM, 5, 0, 3, -1},
        {CHUM_LOYALTY_MISSION_SUCCESS, 5, 0, 6, 1},
        {CHUM_LOYALTY_MISSION_PARTIAL, 5, 0, 4, -1},
        {CHUM_LOYALTY_MISSION_FAILURE, 5, 0, 3, -1},
        {CHUM_LOYALTY_DIALOGUE, 5, 3, 8, 1},
        {CHUM_LOYALTY_DIALOGUE, 5, -3, 2, -1},
        {CHUM_LOYALTY_DISMISSAL, 5, 0, 4, -1},
        {CHUM_LOYALTY_PAY, 10, 0, 10, 0},
        {CHUM_LOYALTY_FRIENDLY_HARM, 0, 0, 0, 0},
        {CHUM_LOYALTY_DIALOGUE, 9, 5, 10, 0}
    };
    static const threshold_case thresholds[] = {
        {0, CHUM_LOYALTY_STRAINED},
        {2, CHUM_LOYALTY_STRAINED},
        {3, CHUM_LOYALTY_PROFESSIONAL},
        {6, CHUM_LOYALTY_PROFESSIONAL},
        {7, CHUM_LOYALTY_TRUSTED},
        {10, CHUM_LOYALTY_TRUSTED}
    };
    static const int quote_loyalty[] = {2, 3, 7};
    static const int quote_costs[] = {150, 100, 80};
    chum_loyalty_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    size_t index;
    int crew_index;

    result.sources = 6;
    for (index = 0u; index < sizeof cases / sizeof cases[0]; ++index) {
        int applied;
        game_init(&game);
        game.crew[1].loyalty = cases[index].starting;
        applied = game_loyalty_change(
            &game, 1, cases[index].event,
            cases[index].authored_delta);
        if (game.crew[1].loyalty != cases[index].expected ||
            applied != cases[index].expected - cases[index].starting)
            return fail_loyalty_test(
                error, error_size,
                "table-driven loyalty delta or clamp failed");
        result.table_cases++;
        if (cases[index].category > 0)
            result.positive_cases++;
        else if (cases[index].category < 0)
            result.negative_cases++;
        else
            result.clamp_cases++;
    }
    for (index = 0u;
         index < sizeof thresholds / sizeof thresholds[0];
         ++index) {
        if (game_loyalty_band_for(thresholds[index].loyalty) !=
            thresholds[index].expected)
            return fail_loyalty_test(
                error, error_size,
                "loyalty band boundary failed");
        result.threshold_checks++;
    }
    for (index = 0u;
         index < sizeof quote_loyalty / sizeof quote_loyalty[0];
         ++index) {
        game_init(&game);
        game.crew[2].fee = 100;
        game.crew[2].loyalty = quote_loyalty[index];
        if (game_runner_contract_cost(&game, 2) != quote_costs[index])
            return fail_loyalty_test(
                error, error_size,
                "loyalty contract quote threshold failed");
        result.threshold_checks++;
    }

    game_init(&game);
    game.credits = 1000;
    game.crew[2].loyalty = 5;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) ==
            GAME_EVENT_NONE ||
        game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE ||
        game.crew[2].loyalty != 4)
        return fail_loyalty_test(
            error, error_size,
            "dismissal did not apply its loyalty event");
    result.integration_paths++;
    {
        int credits = game.credits;
        int quote = game_runner_contract_cost(&game, 2);
        if (game_service_purchase(
                &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) !=
                GAME_EVENT_REWARD ||
            game.crew[2].runner_state != CHUM_RUNNER_ACTIVE ||
            game.crew[2].loyalty != 5 ||
            game.credits != credits - quote)
            return fail_loyalty_test(
                error, error_size,
                "paid rehiring did not apply its loyalty event");
    }
    result.integration_paths++;

    {
        int move_x;
        int move_y;
        int loyalty;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
            return fail_loyalty_test(
                error, error_size,
                "abandonment fixture did not start");
        failure_down_member(&game.crew[2]);
        loyalty = game.crew[2].loyalty;
        if (escape_encounter(&game) != GAME_EVENT_CONFIRM ||
            game.crew[2].loyalty != loyalty - 1)
            return fail_loyalty_test(
                error, error_size,
                "withdrawal did not apply abandonment loyalty");
    }
    result.integration_paths++;

    {
        int move_x;
        int move_y;
        int hp;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
            return fail_loyalty_test(
                error, error_size,
                "friendly-harm fixture did not start");
        game.active_crew = 0;
        game.action_points = CHUM_MAX_ACTION_POINTS;
        game.target_enemy = 0;
        game.enemies[0].x = 3;
        game.enemies[0].y = 1;
        game.enemies[0].hp = maximum_int(game.enemies[0].hp, 100);
        game.enemies[0].max_hp =
            maximum_int(game.enemies[0].max_hp, 100);
        game.crew[0].battle_x = 1;
        game.crew[0].battle_y = 1;
        game.crew[0].inventory[1] = 1;
        game.crew[1].battle_x = 3;
        game.crew[1].battle_y = 2;
        game.crew[1].loyalty = 5;
        hp = game.crew[1].hp;
        if (game_tactical_action(
                &game, CHUM_ACTION_ITEM) == GAME_EVENT_NONE ||
            game.crew[1].hp >= hp ||
            game.crew[1].loyalty != 3 ||
            game.crew[1].status != CHUM_STATUS_BURNING)
            return fail_loyalty_test(
                error, error_size,
                "frag blast did not apply friendly harm and lost trust");
    }
    result.integration_paths++;

    if (!prepare_failure_contract(&game, UINT32_C(47)))
        return fail_loyalty_test(
            error, error_size,
            "mission-outcome fixture did not activate");
    for (crew_index = 0; crew_index < CHUM_CREW_COUNT; ++crew_index)
        game.crew[crew_index].loyalty = 5;
    if (game_contract_resolve(
            &game, CHUM_CONTRACT_FAILURE,
            CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
        game_contract_settle(&game) == GAME_EVENT_NONE)
        return fail_loyalty_test(
            error, error_size,
            "mission-outcome fixture did not settle");
    for (crew_index = 0; crew_index < CHUM_CREW_COUNT; ++crew_index)
        if (game.crew[crew_index].loyalty != 3)
            return fail_loyalty_test(
                error, error_size,
                "failed mission did not lower contracted crew loyalty");
    result.integration_paths++;

    if (!prepare_dialogue_test_fixture(
            &game, 0, false, false, false))
        return fail_loyalty_test(
            error, error_size,
            "dialogue loyalty fixture did not load");
    {
        const chum_dialogue_choice *choice =
            &game_content_dialogue(0)->choices[0];
        int loyalty = game.crew[choice->loyalty_crew].loyalty;
        if (game_dialogue_choose(&game, 0) == GAME_EVENT_NONE ||
            game.crew[choice->loyalty_crew].loyalty !=
                clamp_int(
                    loyalty + choice->loyalty_delta,
                    0, CHUM_MAX_LOYALTY))
            return fail_loyalty_test(
                error, error_size,
                "authored dialogue did not use the loyalty policy");
    }
    result.integration_paths++;

    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_loyalty_test(
            error, error_size,
            "loyalty result did not round-trip canonically");
    result.roundtrips++;

    if (result.sources != 6 ||
        result.table_cases != 12 ||
        result.positive_cases != 3 ||
        result.negative_cases != 6 ||
        result.clamp_cases != 3 ||
        result.threshold_checks != 9 ||
        result.integration_paths != 6 ||
        result.roundtrips != 1)
        return fail_loyalty_test(
            error, error_size,
            "loyalty acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool fail_roster_consequence_test(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s",
            message ? message : "roster consequence test failed");
    return false;
}

static bool roster_consequence_round_trip(
    const game_state *game, const char *label,
    char *error, size_t error_size)
{
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    char validation[96];
    const char *reason = "did not round-trip canonically";
    bool failed = false;
    if (!game ||
        !game_validate(game, validation, sizeof validation)) {
        reason = game ? validation : "state pointer is null";
        failed = true;
    } else if (game_save_encode(game, first) != GAME_SAVE_BYTES) {
        reason = "did not encode";
        failed = true;
    } else if (!game_save_decode(&restored, first, sizeof first)) {
        reason = "did not decode";
        failed = true;
    } else if (game_save_encode(&restored, second) != GAME_SAVE_BYTES) {
        reason = "did not re-encode";
        failed = true;
    } else if (memcmp(first, second, sizeof first) != 0) {
        failed = true;
    }
    if (failed) {
        char message[96];
        (void)snprintf(
            message, sizeof message, "%.24s: %.64s",
            label ? label : "roster state", reason);
        return fail_roster_consequence_test(
            error, error_size, message);
    }
    return true;
}

static bool prepare_roster_withdrawal(
    game_state *game, chum_roster_loss_mode mode, int downed)
{
    int move_x;
    int move_y;
    int next;
    if (!game || downed < 0 || downed >= CHUM_CREW_COUNT)
        return false;
    game_begin_new_game(game);
    if (game_roster_loss_mode_select(game, mode) == GAME_EVENT_NONE)
        return false;
    if (!setup_infiltration_fixture(game, &move_x, &move_y))
        return false;
    if (mode == CHUM_ROSTER_LOSS_PERMANENT)
        game->consequence_flags |= CHUM_PERMANENT_LOSS_FLAG;
    if (game_move(game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return false;
    failure_down_member(&game->crew[downed]);
    if (game->active_crew == downed) {
        next = next_living_crew(game, downed);
        if (next < 0) return false;
        game->active_crew = next;
    }
    return escape_encounter(game) == GAME_EVENT_CONFIRM;
}

static bool roster_open_safehouse_services(game_state *game)
{
    int next;
    if (!game) return false;
    game->area_id = 0;
    game->map_mask |= UINT32_C(1);
    game->mode = GAME_MODE_WORLD;
    game->enemy_count = 0;
    game->target_enemy = -1;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    if (!member_conscious(&game->crew[game->active_crew])) {
        next = next_living_crew(game, game->active_crew);
        if (next < 0) return false;
        game->active_crew = next;
    }
    if (!find_world_tile(
            game, 'P', &game->player_x, &game->player_y))
        return false;
    return game_open_services(game) == GAME_EVENT_CONFIRM;
}

bool game_roster_consequence_selftest(
    char *error, size_t error_size,
    chum_roster_consequence_report *report)
{
    static const chum_runner_state states[] = {
        CHUM_RUNNER_ACTIVE,
        CHUM_RUNNER_AVAILABLE,
        CHUM_RUNNER_RECOVERING,
        CHUM_RUNNER_INCAPACITATED,
        CHUM_RUNNER_CAPTURED,
        CHUM_RUNNER_LOST
    };
    chum_roster_consequence_report result = {0};
    game_state game;
    game_state invalid;
    size_t index;

    for (index = 0u; index < sizeof states / sizeof states[0]; ++index) {
        chum_crew_member *member;
        game_init(&game);
        member = &game.crew[2];
        member->runner_state = states[index];
        member->recovery_runs =
            states[index] == CHUM_RUNNER_RECOVERING ? 1 : 0;
        if (states[index] == CHUM_RUNNER_INCAPACITATED ||
            states[index] == CHUM_RUNNER_CAPTURED ||
            states[index] == CHUM_RUNNER_LOST) {
            member->hp = 0;
            member->stun = member->max_stun;
        }
        if (states[index] == CHUM_RUNNER_LOST)
            member->availability = 0;
        if (strcmp(
                game_runner_state_name(states[index]), "?") == 0 ||
            !game_validate(&game, NULL, 0u))
            return fail_roster_consequence_test(
                error, error_size,
                "a declared roster state is invalid or unnamed");
        result.states++;
    }

    game_init(&game);
    invalid = game;
    invalid.crew[2].hp = 0;
    if (game_validate(&invalid, NULL, 0u))
        return fail_roster_consequence_test(
            error, error_size, "ACTIVE accepted zero HP");
    result.zero_hp_cases++;

    invalid = game;
    invalid.crew[2].runner_state = CHUM_RUNNER_AVAILABLE;
    invalid.crew[2].hp = 0;
    if (game_validate(&invalid, NULL, 0u))
        return fail_roster_consequence_test(
            error, error_size, "AVAILABLE accepted zero HP");
    result.zero_hp_cases++;

    invalid = game;
    invalid.crew[2].runner_state = CHUM_RUNNER_RECOVERING;
    invalid.crew[2].recovery_runs = 1;
    invalid.crew[2].hp = 0;
    if (game_validate(&invalid, NULL, 0u))
        return fail_roster_consequence_test(
            error, error_size, "RECOVERING accepted zero HP");
    result.zero_hp_cases++;

    invalid = game;
    invalid.crew[2].runner_state = CHUM_RUNNER_INCAPACITATED;
    if (game_validate(&invalid, NULL, 0u))
        return fail_roster_consequence_test(
            error, error_size,
            "INCAPACITATED accepted a conscious condition");
    result.zero_hp_cases++;

    invalid = game;
    invalid.crew[2].runner_state = CHUM_RUNNER_CAPTURED;
    invalid.crew[2].stun = invalid.crew[2].max_stun;
    if (game_validate(&invalid, NULL, 0u))
        return fail_roster_consequence_test(
            error, error_size, "CAPTURED accepted positive HP");
    result.zero_hp_cases++;

    invalid = game;
    invalid.crew[2].runner_state = CHUM_RUNNER_LOST;
    invalid.crew[2].availability = 0;
    invalid.crew[2].stun = invalid.crew[2].max_stun;
    if (game_validate(&invalid, NULL, 0u))
        return fail_roster_consequence_test(
            error, error_size, "LOST accepted positive HP");
    result.zero_hp_cases++;

    game_begin_new_game(&game);
    if (game_roster_loss_mode_for(&game) !=
            CHUM_ROSTER_LOSS_RECOVERY ||
        game_roster_loss_mode_select(
            &game, CHUM_ROSTER_LOSS_PERMANENT) ==
            GAME_EVENT_NONE ||
        game_roster_loss_mode_for(&game) !=
            CHUM_ROSTER_LOSS_PERMANENT)
        return fail_roster_consequence_test(
            error, error_size,
            "new-game loss-mode configuration failed");
    result.loss_modes = 2;
    if (game_new_game_confirm(&game) == GAME_EVENT_NONE ||
        game_roster_loss_mode_select(
            &game, CHUM_ROSTER_LOSS_RECOVERY) !=
            GAME_EVENT_NONE ||
        game_roster_loss_mode_for(&game) !=
            CHUM_ROSTER_LOSS_PERMANENT)
        return fail_roster_consequence_test(
            error, error_size,
            "loss mode changed after onboarding was locked");

    if (!prepare_roster_withdrawal(
            &game, CHUM_ROSTER_LOSS_RECOVERY, 2) ||
        game.crew[2].runner_state != CHUM_RUNNER_CAPTURED ||
        game.crew[2].hp != 0 ||
        game.crew[2].stun != game.crew[2].max_stun)
        return fail_roster_consequence_test(
            error, error_size,
            "recoverable withdrawal did not capture the downed runner");
    result.transitions += 2;
    if (!roster_consequence_round_trip(
            &game, "captured runner", error, error_size))
        return false;
    result.roundtrips++;
    if (!roster_open_safehouse_services(&game))
        return fail_roster_consequence_test(
            error, error_size,
            "captured-runner recovery desk was unreachable");
    {
        int credits = 200;
        int recovery_cost = game_runner_recovery_cost(&game, 2);
        game.credits = credits;
        if (game_service_purchase(
                &game, CHUM_SERVICE_CLINIC, 2) !=
                GAME_EVENT_CONFIRM ||
            game.crew[2].runner_state != CHUM_RUNNER_CAPTURED ||
            game.credits != credits)
            return fail_roster_consequence_test(
                error, error_size,
                "clinic bypassed captured-runner recovery");
        result.access_locks++;
        if (game_service_purchase(
                &game, CHUM_SERVICE_REST, 0) !=
                GAME_EVENT_CONFIRM ||
            game.crew[2].runner_state != CHUM_RUNNER_CAPTURED ||
            game.credits != credits)
            return fail_roster_consequence_test(
                error, error_size,
                "safehouse rest bypassed captured-runner recovery");
        result.access_locks++;
        if (game_service_purchase(
                &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) !=
                GAME_EVENT_REWARD ||
            game.crew[2].runner_state != CHUM_RUNNER_RECOVERING ||
            game.crew[2].recovery_runs != 2 ||
            game.credits != credits - recovery_cost)
            return fail_roster_consequence_test(
                error, error_size,
                "paid recovery lead did not return the runner");
    }
    result.transitions++;
    result.recovery_paths++;
    if (game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) !=
            GAME_EVENT_CONFIRM ||
        game.crew[2].runner_state != CHUM_RUNNER_RECOVERING ||
        game.crew[2].recovery_runs != 1 ||
        game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) !=
            GAME_EVENT_CONFIRM ||
        game.crew[2].runner_state != CHUM_RUNNER_ACTIVE)
        return fail_roster_consequence_test(
            error, error_size,
            "recovered runner did not complete staged rest");
    result.transitions++;

    if (!prepare_roster_withdrawal(
            &game, CHUM_ROSTER_LOSS_PERMANENT, 2) ||
        game_roster_loss_mode_for(&game) !=
            CHUM_ROSTER_LOSS_PERMANENT ||
        game.crew[2].runner_state != CHUM_RUNNER_LOST ||
        game.crew[2].availability != 0)
        return fail_roster_consequence_test(
            error, error_size,
            "permanent mode did not apply companion roster loss");
    result.transitions += 2;
    if (!roster_consequence_round_trip(
            &game, "permanent roster loss", error, error_size))
        return false;
    result.roundtrips++;
    if (!roster_open_safehouse_services(&game))
        return fail_roster_consequence_test(
            error, error_size,
            "permanent-loss services fixture was unreachable");
    {
        int credits = game.credits;
        if (game_service_purchase(
                &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) !=
                GAME_EVENT_CONFIRM ||
            game.crew[2].runner_state != CHUM_RUNNER_LOST ||
            game.credits != credits)
            return fail_roster_consequence_test(
                error, error_size,
                "contract desk reversed permanent roster loss");
        result.access_locks++;
        if (game_service_purchase(
                &game, CHUM_SERVICE_CLINIC, 2) !=
                GAME_EVENT_CONFIRM ||
            game.crew[2].runner_state != CHUM_RUNNER_LOST ||
            game.credits != credits)
            return fail_roster_consequence_test(
                error, error_size,
                "clinic reversed permanent roster loss");
        result.access_locks++;
        if (game_service_purchase(
                &game, CHUM_SERVICE_STASH, 0) !=
                GAME_EVENT_CONFIRM ||
            game.mode != GAME_MODE_INVENTORY)
            return fail_roster_consequence_test(
                error, error_size,
                "permanent-loss inventory fixture did not open");
        {
            int personal = game.crew[2].inventory[0];
            int stash = game.inventory[0];
            if (game_inventory_transfer(
                    &game, 2, -1, CHUM_INVENTORY_ITEMS,
                    0, 1) != GAME_EVENT_CONFIRM ||
                game.crew[2].inventory[0] != personal ||
                game.inventory[0] != stash)
                return fail_roster_consequence_test(
                    error, error_size,
                    "lost-runner inventory remained accessible");
        }
        result.access_locks++;
    }

    if (!prepare_roster_withdrawal(
            &game, CHUM_ROSTER_LOSS_PERMANENT, 0) ||
        game.crew[0].runner_state != CHUM_RUNNER_CAPTURED ||
        game.crew[0].runner_state == CHUM_RUNNER_LOST ||
        !roster_open_safehouse_services(&game))
        return fail_roster_consequence_test(
            error, error_size,
            "permanent mode did not preserve a player recovery path");
    game.credits = 0;
    game.reputation = 3;
    if (game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 0) !=
            GAME_EVENT_REWARD ||
        game.crew[0].runner_state != CHUM_RUNNER_RECOVERING ||
        game.crew[0].recovery_runs != 2 ||
        game.credits != 0 || game.reputation != 2)
        return fail_roster_consequence_test(
            error, error_size,
            "debt-backed player recovery path failed");
    result.transitions += 2;
    result.recovery_paths++;

    game_init(&game);
    game.credits = 1000;
    if (!roster_open_safehouse_services(&game) ||
        game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) ==
            GAME_EVENT_NONE ||
        game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE ||
        game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) !=
            GAME_EVENT_REWARD ||
        game.crew[2].runner_state != CHUM_RUNNER_ACTIVE)
        return fail_roster_consequence_test(
            error, error_size,
            "dismissal and paid rehiring transitions failed");
    result.transitions += 2;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_roster_consequence_test(
            error, error_size,
            "victory recovery fixture did not start");
    failure_down_member(&game.crew[2]);
    finish_encounter(&game);
    if (game.crew[2].runner_state != CHUM_RUNNER_RECOVERING ||
        game.crew[2].recovery_runs != 1)
        return fail_roster_consequence_test(
            error, error_size,
            "encounter victory did not stabilize incapacitation");
    result.transitions++;

    game_init(&game);
    game.crew[0].runner_state = CHUM_RUNNER_CAPTURED;
    game.crew[0].hp = 0;
    game.crew[0].stun = game.crew[0].max_stun;
    failure_down_member(&game.crew[1]);
    failure_down_member(&game.crew[2]);
    restore_crew_after_failure(&game);
    if (!crew_alive(&game) || game.active_crew == 0 ||
        game.crew[0].runner_state != CHUM_RUNNER_CAPTURED ||
        !member_conscious(&game.crew[game.active_crew]))
        return fail_roster_consequence_test(
            error, error_size,
            "crew wipe erased capture or selected an absent runner");
    result.transitions++;

    if (result.states != 6 ||
        result.loss_modes != 2 ||
        result.transitions != 12 ||
        result.zero_hp_cases != 6 ||
        result.recovery_paths != 2 ||
        result.access_locks != 5 ||
        result.roundtrips != 2)
        return fail_roster_consequence_test(
            error, error_size,
            "roster consequence acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

typedef struct stash_lifecycle_snapshot {
    int shared_items[CHUM_ITEM_COUNT];
    int shared_ammo[CHUM_AMMO_COUNT];
    uint64_t shared_equipment;
    int personal_items[CHUM_ITEM_COUNT];
    int personal_ammo[CHUM_AMMO_COUNT];
    int weapon_ammo[CHUM_EQUIPMENT_COUNT];
    uint64_t owned_equipment;
    int weapon_id;
    int armor_id;
    int cyberware_id;
    int deck_id;
    int deck_condition;
    uint32_t program_library;
    uint32_t active_programs;
    uint32_t matrix_files;
    uint64_t installed_cyberware;
    uint64_t integrated_cyberware;
    uint32_t known_spells;
    int active_spell;
    uint32_t key_items;
} stash_lifecycle_snapshot;

static bool fail_stash_lifecycle_test(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s",
            message ? message : "stash lifecycle test failed");
    return false;
}

static void stash_lifecycle_snapshot_take(
    const game_state *game, int owner,
    stash_lifecycle_snapshot *snapshot)
{
    const chum_crew_member *member;
    if (!game || !snapshot ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return;
    member = &game->crew[owner];
    (void)memset(snapshot, 0, sizeof *snapshot);
    (void)memcpy(
        snapshot->shared_items, game->inventory,
        sizeof snapshot->shared_items);
    (void)memcpy(
        snapshot->shared_ammo, game->stash_ammo,
        sizeof snapshot->shared_ammo);
    snapshot->shared_equipment = game->stash_equipment_mask;
    (void)memcpy(
        snapshot->personal_items, member->inventory,
        sizeof snapshot->personal_items);
    (void)memcpy(
        snapshot->personal_ammo, member->ammo,
        sizeof snapshot->personal_ammo);
    (void)memcpy(
        snapshot->weapon_ammo, member->weapon_ammo,
        sizeof snapshot->weapon_ammo);
    snapshot->owned_equipment = member->owned_equipment_mask;
    snapshot->weapon_id = member->weapon_id;
    snapshot->armor_id = member->armor_id;
    snapshot->cyberware_id = member->cyberware_id;
    snapshot->deck_id = member->deck_id;
    snapshot->deck_condition = member->deck_condition;
    snapshot->program_library = member->program_library_mask;
    snapshot->active_programs = member->active_program_mask;
    snapshot->matrix_files = member->matrix_file_mask;
    snapshot->installed_cyberware = member->installed_cyberware_mask;
    snapshot->integrated_cyberware = member->integrated_cyberware_mask;
    snapshot->known_spells = member->known_spell_mask;
    snapshot->active_spell = member->active_spell;
    snapshot->key_items = game->key_item_mask;
}

static bool stash_lifecycle_snapshot_matches(
    const game_state *game, int owner,
    const stash_lifecycle_snapshot *snapshot)
{
    const chum_crew_member *member;
    if (!game || !snapshot ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return false;
    member = &game->crew[owner];
    return memcmp(
               snapshot->shared_items, game->inventory,
               sizeof snapshot->shared_items) == 0 &&
           memcmp(
               snapshot->shared_ammo, game->stash_ammo,
               sizeof snapshot->shared_ammo) == 0 &&
           snapshot->shared_equipment == game->stash_equipment_mask &&
           memcmp(
               snapshot->personal_items, member->inventory,
               sizeof snapshot->personal_items) == 0 &&
           memcmp(
               snapshot->personal_ammo, member->ammo,
               sizeof snapshot->personal_ammo) == 0 &&
           memcmp(
               snapshot->weapon_ammo, member->weapon_ammo,
               sizeof snapshot->weapon_ammo) == 0 &&
           snapshot->owned_equipment == member->owned_equipment_mask &&
           snapshot->weapon_id == member->weapon_id &&
           snapshot->armor_id == member->armor_id &&
           snapshot->cyberware_id == member->cyberware_id &&
           snapshot->deck_id == member->deck_id &&
           snapshot->deck_condition == member->deck_condition &&
           snapshot->program_library == member->program_library_mask &&
           snapshot->active_programs == member->active_program_mask &&
           snapshot->matrix_files == member->matrix_file_mask &&
           snapshot->installed_cyberware ==
               member->installed_cyberware_mask &&
           snapshot->integrated_cyberware ==
               member->integrated_cyberware_mask &&
           snapshot->known_spells == member->known_spell_mask &&
           snapshot->active_spell == member->active_spell &&
           snapshot->key_items == game->key_item_mask;
}

static bool stash_lifecycle_seed(game_state *game, int owner)
{
    chum_crew_member *member;
    if (!game || owner < 0 || owner >= CHUM_CREW_COUNT)
        return false;
    member = &game->crew[owner];
    game->inventory[1] += 2;
    game->stash_ammo[1] += 2;
    game->stash_equipment_mask |= equipment_bit(1);
    member->inventory[0] += 2;
    member->ammo[0] += 2;
    member->owned_equipment_mask |= equipment_bit(39);
    member->integrated_cyberware_mask |= equipment_bit(39);
    member->matrix_file_mask |= matrix_file_bit(0);
    game->key_item_mask |= UINT32_C(1);
    return game_validate(game, NULL, 0u);
}

static bool stash_lifecycle_round_trip(
    const game_state *game, const char *label,
    char *error, size_t error_size)
{
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    if (!game_validate(game, NULL, 0u) ||
        game_save_encode(game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0) {
        char message[96];
        (void)snprintf(
            message, sizeof message,
            "%.32s did not round-trip canonically",
            label ? label : "stash state");
        return fail_stash_lifecycle_test(
            error, error_size, message);
    }
    return true;
}

static bool stash_lifecycle_prepare_state(
    game_state *game, chum_runner_state state, int owner,
    stash_lifecycle_snapshot *snapshot)
{
    int move_x;
    int move_y;
    if (!game || !snapshot ||
        owner <= 0 || owner >= CHUM_CREW_COUNT)
        return false;
    if (state == CHUM_RUNNER_CAPTURED ||
        state == CHUM_RUNNER_LOST) {
        if (!setup_infiltration_fixture(game, &move_x, &move_y))
            return false;
        if (state == CHUM_RUNNER_LOST)
            game->consequence_flags |= CHUM_PERMANENT_LOSS_FLAG;
        if (game_move(game, move_x, move_y) != GAME_EVENT_ENCOUNTER ||
            !stash_lifecycle_seed(game, owner))
            return false;
        stash_lifecycle_snapshot_take(game, owner, snapshot);
        failure_down_member(&game->crew[owner]);
        if (escape_encounter(game) != GAME_EVENT_CONFIRM)
            return false;
    } else {
        game_init(game);
        game->credits = 1000;
        if (!stash_lifecycle_seed(game, owner))
            return false;
        stash_lifecycle_snapshot_take(game, owner, snapshot);
        if (state == CHUM_RUNNER_ACTIVE) {
            if (game_open_services(game) == GAME_EVENT_NONE ||
                game_service_purchase(
                    game, CHUM_SERVICE_RUNNER_CONTRACT, owner) ==
                    GAME_EVENT_NONE ||
                game_service_purchase(
                    game, CHUM_SERVICE_RUNNER_CONTRACT, owner) !=
                    GAME_EVENT_REWARD)
                return false;
        } else if (state == CHUM_RUNNER_AVAILABLE) {
            if (game_open_services(game) == GAME_EVENT_NONE ||
                game_service_purchase(
                    game, CHUM_SERVICE_RUNNER_CONTRACT, owner) ==
                    GAME_EVENT_NONE)
                return false;
        } else if (state == CHUM_RUNNER_RECOVERING) {
            failure_down_member(&game->crew[owner]);
            if (game_open_services(game) == GAME_EVENT_NONE ||
                game_service_purchase(
                    game, CHUM_SERVICE_REST, 0) ==
                    GAME_EVENT_NONE)
                return false;
        } else if (state == CHUM_RUNNER_INCAPACITATED) {
            failure_down_member(&game->crew[owner]);
        } else {
            return false;
        }
    }
    return game->crew[owner].runner_state == state &&
           stash_lifecycle_snapshot_matches(
               game, owner, snapshot);
}

static bool stash_lifecycle_open_inventory(game_state *game)
{
    if (!game) return false;
    if (game->mode == GAME_MODE_SERVICES)
        return game_service_purchase(
                   game, CHUM_SERVICE_STASH,
                   game->active_crew) == GAME_EVENT_CONFIRM &&
               game->mode == GAME_MODE_INVENTORY;
    if (game->mode != GAME_MODE_WORLD) return false;
    if (game->area_id != 0 || !safehouse_access(game)) {
        if (!roster_open_safehouse_services(game))
            return false;
        return game_service_purchase(
                   game, CHUM_SERVICE_STASH,
                   game->active_crew) == GAME_EVENT_CONFIRM &&
               game->mode == GAME_MODE_INVENTORY;
    }
    return game_open_inventory(game) == GAME_EVENT_CONFIRM &&
           game->mode == GAME_MODE_INVENTORY;
}

bool game_stash_lifecycle_selftest(
    char *error, size_t error_size,
    chum_stash_lifecycle_report *report)
{
    static const chum_runner_state states[] = {
        CHUM_RUNNER_ACTIVE,
        CHUM_RUNNER_AVAILABLE,
        CHUM_RUNNER_RECOVERING,
        CHUM_RUNNER_INCAPACITATED,
        CHUM_RUNNER_CAPTURED,
        CHUM_RUNNER_LOST
    };
    static const bool accessible[] = {
        true, true, true, true, false, false
    };
    const int owner = 2;
    chum_stash_lifecycle_report result = {0};
    game_state game;
    game_state restored;
    stash_lifecycle_snapshot snapshot;
    uint8_t current[GAME_SAVE_BYTES];
    uint8_t v6[GAME_V6_BYTES];
    size_t index;

    result.storage_domains = 6;
    for (index = 0u; index < sizeof states / sizeof states[0]; ++index) {
        int personal_before;
        int shared_before;
        game_event transfer;
        if (!stash_lifecycle_prepare_state(
                &game, states[index], owner, &snapshot))
            return fail_stash_lifecycle_test(
                error, error_size,
                "roster transition changed shared or personal ownership");
        result.lifecycle_states++;
        result.ownership_preservations++;
        if (member_inventory_accessible(&game.crew[owner]) !=
                accessible[index])
            return fail_stash_lifecycle_test(
                error, error_size,
                "runner-state inventory access differs from policy");
        if (accessible[index])
            result.accessible_states++;
        else
            result.locked_states++;
        if (!stash_lifecycle_round_trip(
                &game, game_runner_state_name(states[index]),
                error, error_size))
            return false;
        result.roundtrips++;
        if (!stash_lifecycle_open_inventory(&game))
            return fail_stash_lifecycle_test(
                error, error_size,
                "safehouse stash was unreachable for lifecycle replay");
        personal_before = game.crew[owner].inventory[0];
        shared_before = game.inventory[0];
        transfer = game_inventory_transfer(
            &game, owner, -1, CHUM_INVENTORY_ITEMS, 0, 1);
        if (accessible[index]) {
            if (transfer != GAME_EVENT_CONFIRM ||
                game.crew[owner].inventory[0] != personal_before - 1 ||
                game.inventory[0] != shared_before + 1)
                return fail_stash_lifecycle_test(
                    error, error_size,
                    "accessible runner could not transfer to the stash");
        } else if (transfer != GAME_EVENT_CONFIRM ||
                   game.crew[owner].inventory[0] != personal_before ||
                   game.inventory[0] != shared_before) {
            return fail_stash_lifecycle_test(
                error, error_size,
                "absent-runner stash rejection was not atomic");
        }
        result.transfer_checks++;
    }
    result.protected_checks += 2;

    game_init(&game);
    game.credits = 100;
    if (!stash_lifecycle_seed(&game, owner))
        return fail_stash_lifecycle_test(
            error, error_size,
            "protected-record fixture is invalid");
    {
        uint32_t files = game.crew[owner].matrix_file_mask;
        int credits = game.credits;
        if (game_matrix_file_delete(
                &game, owner, 0) != GAME_EVENT_CONFIRM ||
            game.crew[owner].matrix_file_mask != files)
            return fail_stash_lifecycle_test(
                error, error_size,
                "mission-bound data was deleted");
        result.protected_checks++;
        if (game_matrix_file_sell(
                &game, owner, 0) != GAME_EVENT_CONFIRM ||
            game.crew[owner].matrix_file_mask != files ||
            game.credits != credits)
            return fail_stash_lifecycle_test(
                error, error_size,
                "mission-bound data was sold");
        result.protected_checks++;
    }

    game_init(&game);
    game.credits = 1000;
    game.inventory[1] = 5;
    game.mission_flags |= UINT32_C(1);
    game.key_item_mask |= UINT32_C(1);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, owner) ==
            GAME_EVENT_NONE ||
        game.crew[owner].runner_state != CHUM_RUNNER_AVAILABLE ||
        game_save_encode(&game, current) != GAME_SAVE_BYTES)
        return fail_stash_lifecycle_test(
            error, error_size,
            "v6 lifecycle migration fixture did not encode");
    (void)memcpy(v6, current, sizeof v6);
    put_u32(v6 + 4u, GAME_V6_VERSION);
    (void)memset(
        v6 + GAME_V6_STATE_BYTES, 0,
        sizeof v6 - GAME_V6_STATE_BYTES);
    if (!game_save_decode(&restored, v6, sizeof v6))
        return fail_stash_lifecycle_test(
            error, error_size,
            "v6 lifecycle migration did not decode");
    if (restored.inventory[1] != 5)
        return fail_stash_lifecycle_test(
            error, error_size,
            "v6 shared consumables did not migrate");
    result.migration_checks++;
    if (restored.crew[owner].owned_equipment_mask !=
            game.crew[owner].owned_equipment_mask)
        return fail_stash_lifecycle_test(
            error, error_size,
            "v6 personal equipment ownership did not migrate");
    result.migration_checks++;
    if (restored.crew[owner].runner_state != CHUM_RUNNER_AVAILABLE)
        return fail_stash_lifecycle_test(
            error, error_size,
            "v6 dismissed-runner state did not migrate");
    result.migration_checks++;
    if (restored.stash_ammo[0] != game_content_ammo(0)->bundle)
        return fail_stash_lifecycle_test(
            error, error_size,
            "v6 shared ammunition was not normalized");
    result.migration_checks++;
    {
        const chum_equipment *weapon =
            game_content_equipment(restored.crew[owner].weapon_id);
        if (!weapon ||
            restored.crew[owner].weapon_ammo[
                restored.crew[owner].weapon_id] <= 0 ||
            restored.crew[owner].ammo[weapon->ammo_id] !=
                game_content_ammo(weapon->ammo_id)->bundle)
            return fail_stash_lifecycle_test(
                error, error_size,
                "v6 personal ammunition was not normalized");
    }
    result.migration_checks++;
    if ((restored.key_item_mask & UINT32_C(1)) == 0u)
        return fail_stash_lifecycle_test(
            error, error_size,
            "v6 protected key item was not reconstructed");
    result.migration_checks++;

    if (result.storage_domains != 6 ||
        result.lifecycle_states != 6 ||
        result.ownership_preservations != 6 ||
        result.accessible_states != 4 ||
        result.locked_states != 2 ||
        result.transfer_checks != 6 ||
        result.protected_checks != 4 ||
        result.migration_checks != 6 ||
        result.roundtrips != 6)
        return fail_stash_lifecycle_test(
            error, error_size,
            "stash lifecycle acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}
