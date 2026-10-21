/*
 * Combat choice, combat cadence, encounter awareness, physical movement,
 * and same-world encounter selftests.
 */

#include "game_internal.h"

enum combat_choice_index {
    COMBAT_CHOICE_CLOSE = 0,
    COMBAT_CHOICE_FIREARM = 1,
    COMBAT_CHOICE_AREA = 2,
    COMBAT_CHOICE_NONLETHAL = 3,
    COMBAT_CHOICE_COUNT = 4
};

typedef struct combat_choice_result {
    bool legal;
    int enemy_damage;
    int targets_affected;
    int captures;
    int action_points_spent;
    int rounds_spent;
    int charges_spent;
    int noise_added;
    int friendly_damage;
    int loyalty_lost;
} combat_choice_result;

static int combat_choice_enemy_hp(const game_state *game)
{
    int total = 0;
    int index;
    for (index = 0; index < game->enemy_count; ++index)
        total += maximum_int(0, game->enemies[index].hp);
    return total;
}

static int combat_choice_crew_hp(const game_state *game)
{
    int total = 0;
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        total += maximum_int(0, game->crew[index].hp);
    return total;
}

static int combat_choice_loyalty(const game_state *game)
{
    int total = 0;
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        total += game->crew[index].loyalty;
    return total;
}

static bool setup_combat_choice_fixture(game_state *game)
{
    const chum_enemy_archetype *archetype = game_content_enemy(0);
    int index;
    if (!game || !archetype) return false;
    game_init(game);
    game->facility_area = game->area_id;
    game->facility_alert = CHUM_ALERT_UNAWARE;
    game->facility_awareness = 0;
    game->facility_noise = 0;
    if (game_begin_encounter(game) != GAME_EVENT_ENCOUNTER)
        return false;
    game->active_crew = 0;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->target_enemy = 0;
    game->enemy_count = CHUM_ENEMY_MAX;
    game->rng = UINT32_C(1);
    game->player_x = 10;
    game->player_y = 5;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    clear_encounter_offsets(game);
    game->crew[0].battle_x = 10;
    game->crew[0].battle_y = 5;
    game->crew[0].hp = game->crew[0].max_hp;
    game->crew[0].attributes[CHUM_ATTRIBUTE_POWER] = CHUM_ATTRIBUTE_MAX;
    game->crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = CHUM_ATTRIBUTE_MAX;
    game->crew[0].skills[CHUM_SKILL_FIREARMS] = CHUM_SKILL_MAX;
    game->crew[0].skills[CHUM_SKILL_CLOSE_COMBAT] = CHUM_SKILL_MAX;
    game->crew[0].weapon_ammo[game->crew[0].weapon_id] = 3;
    game->crew[0].inventory[1] = 0;
    game->crew[1].battle_x = 7;
    game->crew[1].battle_y = 5;
    game->crew[2].battle_x = 7;
    game->crew[2].battle_y = 7;
    for (index = 0; index < game->enemy_count; ++index) {
        game->enemies[index] = (chum_enemy){
            0, archetype->hp, archetype->hp, archetype->armor,
            CHUM_STATUS_CLEAR,
            index == 0 ? 14 : 17,
            index == 0 ? 5 : (index == 1 ? 4 : 7),
            1, 3, 6, 80, 0
        };
    }
    return true;
}

static bool execute_combat_choice(
    const game_state *baseline, int choice,
    combat_choice_result *result)
{
    static const chum_action actions[COMBAT_CHOICE_COUNT] = {
        CHUM_ACTION_MELEE,
        CHUM_ACTION_FIRE,
        CHUM_ACTION_ITEM,
        CHUM_ACTION_NONLETHAL
    };
    game_state game;
    const chum_crew_member *actor;
    const chum_enemy *target;
    chum_shot_preview preview;
    int enemy_hp_before;
    int crew_hp_before;
    int loyalty_before;
    int action_points_before;
    int rounds_before;
    int charges_before;
    int noise_before;
    int captures_before;
    int index;
    game_event event;
    if (result) (void)memset(result, 0, sizeof *result);
    if (!baseline || !result || choice < COMBAT_CHOICE_CLOSE ||
        choice >= COMBAT_CHOICE_COUNT ||
        baseline->mode != GAME_MODE_ENCOUNTER ||
        baseline->active_crew < 0 ||
        baseline->active_crew >= CHUM_CREW_COUNT ||
        baseline->target_enemy < 0 ||
        baseline->target_enemy >= baseline->enemy_count)
        return false;
    game = *baseline;
    actor = &game.crew[game.active_crew];
    target = &game.enemies[game.target_enemy];
    if (choice == COMBAT_CHOICE_CLOSE)
        result->legal =
            battle_distance(
                actor->battle_x, actor->battle_y,
                target->x, target->y) == 1 &&
            game.action_points >= 1;
    else if (choice == COMBAT_CHOICE_FIREARM)
        result->legal =
            game_standard_attack_preview(
                &game, game.active_crew, game.target_enemy,
                &preview) &&
            preview.can_fire;
    else if (choice == COMBAT_CHOICE_AREA)
        result->legal =
            actor->hp == actor->max_hp &&
            actor->inventory[1] > 0;
    else
        result->legal =
            battle_distance(
                actor->battle_x, actor->battle_y,
                target->x, target->y) == 1 &&
            game.action_points >= 2;
    if (!result->legal) return true;

    enemy_hp_before = combat_choice_enemy_hp(&game);
    crew_hp_before = combat_choice_crew_hp(&game);
    loyalty_before = combat_choice_loyalty(&game);
    action_points_before = game.action_points;
    rounds_before =
        game.crew[game.active_crew].weapon_ammo[
            game.crew[game.active_crew].weapon_id];
    charges_before = game.crew[game.active_crew].inventory[1];
    noise_before = game.facility_noise;
    captures_before = game.captured_hostiles;
    if (choice == COMBAT_CHOICE_FIREARM &&
        !game_standard_attack_aim(
            &game, game.active_crew, game.target_enemy))
        return false;
    event = game_tactical_action(&game, actions[choice]);
    if (event == GAME_EVENT_NONE) return false;

    result->enemy_damage =
        enemy_hp_before - combat_choice_enemy_hp(&game);
    result->captures = game.captured_hostiles - captures_before;
    result->action_points_spent =
        action_points_before - game.action_points;
    result->rounds_spent =
        rounds_before -
        game.crew[baseline->active_crew].weapon_ammo[
            game.crew[baseline->active_crew].weapon_id];
    result->charges_spent =
        charges_before -
        game.crew[baseline->active_crew].inventory[1];
    result->noise_added = game.facility_noise - noise_before;
    result->friendly_damage =
        crew_hp_before - combat_choice_crew_hp(&game);
    result->loyalty_lost =
        loyalty_before - combat_choice_loyalty(&game);
    for (index = 0; index < baseline->enemy_count; ++index)
        if (game.enemies[index].hp < baseline->enemies[index].hp ||
            (!baseline->enemies[index].surrendered &&
             game.enemies[index].surrendered))
            result->targets_affected++;
    return true;
}

static bool execute_combat_choice_set(
    const game_state *baseline,
    combat_choice_result results[COMBAT_CHOICE_COUNT])
{
    int choice;
    for (choice = 0; choice < COMBAT_CHOICE_COUNT; ++choice)
        if (!execute_combat_choice(
                baseline, choice, &results[choice]))
            return false;
    return true;
}

bool game_combat_choice_selftest(
    char *error, size_t error_size,
    chum_combat_choice_report *report)
{
    chum_combat_choice_report result = {0};
    combat_choice_result choices[COMBAT_CHOICE_COUNT];
    game_state game;
    const chum_enemy_archetype *archetype = game_content_enemy(0);

    if (!archetype || archetype->armor <= 0)
        return fail_test(
            error, error_size,
            "combat-choice fixture requires ordinary armored opposition");
    result.categories = COMBAT_CHOICE_COUNT;

    if (!setup_combat_choice_fixture(&game))
        return fail_test(
            error, error_size,
            "close-combat choice fixture did not start");
    game.enemies[0].x = 11;
    game.enemies[0].y = 5;
    game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 0;
    game.crew[0].inventory[1] = 0;
    if (!execute_combat_choice_set(&game, choices) ||
        !choices[COMBAT_CHOICE_CLOSE].legal ||
        choices[COMBAT_CHOICE_CLOSE].enemy_damage <= 0 ||
        choices[COMBAT_CHOICE_FIREARM].legal ||
        choices[COMBAT_CHOICE_AREA].legal ||
        !choices[COMBAT_CHOICE_NONLETHAL].legal ||
        choices[COMBAT_CHOICE_CLOSE].enemy_damage <=
            choices[COMBAT_CHOICE_NONLETHAL].enemy_damage)
        return fail_test(
            error, error_size,
            "adjacent empty-magazine scenario did not favor close combat");
    result.scenarios++;
    result.comparisons += COMBAT_CHOICE_COUNT - 1;
    result.optimal_winners++;
    result.positioning_checks++;
    result.resource_checks++;
    result.ordinary_armor_checks++;

    if (!setup_combat_choice_fixture(&game))
        return fail_test(
            error, error_size,
            "firearm choice fixture did not start");
    game.enemies[0].x = 14;
    game.enemies[0].y = 5;
    game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 1;
    game.crew[0].inventory[1] = 0;
    if (!execute_combat_choice_set(&game, choices) ||
        choices[COMBAT_CHOICE_CLOSE].legal ||
        !choices[COMBAT_CHOICE_FIREARM].legal ||
        choices[COMBAT_CHOICE_FIREARM].enemy_damage <= 0 ||
        choices[COMBAT_CHOICE_FIREARM].rounds_spent != 1 ||
        choices[COMBAT_CHOICE_AREA].legal ||
        choices[COMBAT_CHOICE_NONLETHAL].legal)
        return fail_test(
            error, error_size,
            "optimal-range loaded-magazine scenario did not favor firearms");
    result.scenarios++;
    result.comparisons += COMBAT_CHOICE_COUNT - 1;
    result.optimal_winners++;
    result.positioning_checks++;
    result.resource_checks++;
    result.ordinary_armor_checks++;

    if (!setup_combat_choice_fixture(&game))
        return fail_test(
            error, error_size,
            "area-effect choice fixture did not start");
    game.enemies[0].x = 14;
    game.enemies[0].y = 5;
    game.enemies[1].x = 14;
    game.enemies[1].y = 4;
    game.enemies[2].x = 15;
    game.enemies[2].y = 5;
    game.crew[0].inventory[1] = 1;
    if (!execute_combat_choice_set(&game, choices) ||
        choices[COMBAT_CHOICE_CLOSE].legal ||
        !choices[COMBAT_CHOICE_FIREARM].legal ||
        !choices[COMBAT_CHOICE_AREA].legal ||
        choices[COMBAT_CHOICE_AREA].enemy_damage <=
            choices[COMBAT_CHOICE_FIREARM].enemy_damage ||
        choices[COMBAT_CHOICE_AREA].targets_affected != 3 ||
        choices[COMBAT_CHOICE_AREA].charges_spent != 1 ||
        choices[COMBAT_CHOICE_AREA].noise_added < 12 ||
        choices[COMBAT_CHOICE_AREA].friendly_damage != 0 ||
        choices[COMBAT_CHOICE_AREA].loyalty_lost != 0 ||
        choices[COMBAT_CHOICE_NONLETHAL].legal)
        return fail_test(
            error, error_size,
            "clustered-hostile scenario did not favor a clear area charge");
    result.scenarios++;
    result.comparisons += COMBAT_CHOICE_COUNT - 1;
    result.optimal_winners++;
    result.positioning_checks++;
    result.resource_checks++;
    result.collateral_checks++;
    result.ordinary_armor_checks++;
    game.crew[1].battle_x = 13;
    game.crew[1].battle_y = 5;
    if (!execute_combat_choice(
            &game, COMBAT_CHOICE_AREA,
            &choices[COMBAT_CHOICE_AREA]) ||
        !choices[COMBAT_CHOICE_AREA].legal ||
        choices[COMBAT_CHOICE_AREA].friendly_damage <= 0 ||
        choices[COMBAT_CHOICE_AREA].loyalty_lost <= 0)
        return fail_test(
            error, error_size,
            "area charge did not expose its friendly-harm tradeoff");
    result.collateral_checks++;

    if (!setup_combat_choice_fixture(&game))
        return fail_test(
            error, error_size,
            "nonlethal choice fixture did not start");
    game.enemies[0].x = 11;
    game.enemies[0].y = 5;
    game.enemies[0].morale = 39;
    game.crew[0].inventory[1] = 1;
    if (!execute_combat_choice_set(&game, choices) ||
        !choices[COMBAT_CHOICE_CLOSE].legal ||
        choices[COMBAT_CHOICE_CLOSE].enemy_damage <= 0 ||
        choices[COMBAT_CHOICE_CLOSE].captures != 0 ||
        !choices[COMBAT_CHOICE_FIREARM].legal ||
        choices[COMBAT_CHOICE_FIREARM].enemy_damage <= 0 ||
        choices[COMBAT_CHOICE_FIREARM].captures != 0 ||
        !choices[COMBAT_CHOICE_AREA].legal ||
        choices[COMBAT_CHOICE_AREA].enemy_damage <= 0 ||
        choices[COMBAT_CHOICE_AREA].captures != 0 ||
        !choices[COMBAT_CHOICE_NONLETHAL].legal ||
        choices[COMBAT_CHOICE_NONLETHAL].captures != 1 ||
        choices[COMBAT_CHOICE_NONLETHAL].enemy_damage != 0 ||
        choices[COMBAT_CHOICE_NONLETHAL].action_points_spent != 2)
        return fail_test(
            error, error_size,
            "capture-objective scenario did not favor nonlethal restraint");
    result.scenarios++;
    result.comparisons += COMBAT_CHOICE_COUNT - 1;
    result.optimal_winners++;
    result.positioning_checks++;
    result.resource_checks++;
    result.capture_checks += COMBAT_CHOICE_COUNT;
    result.ordinary_armor_checks++;

    if (result.categories != 4 ||
        result.scenarios != 4 ||
        result.comparisons != 12 ||
        result.optimal_winners != 4 ||
        result.positioning_checks != 4 ||
        result.resource_checks != 4 ||
        result.collateral_checks != 2 ||
        result.capture_checks != 4 ||
        result.ordinary_armor_checks != 4)
        return fail_test(
            error, error_size,
            "combat-choice acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool setup_combat_cadence_fixture(game_state *game)
{
    int index;
    if (!game) return false;
    game_init(game);
    if (game_begin_encounter(game) != GAME_EVENT_ENCOUNTER)
        return false;
    game->facility_area = -1;
    game->facility_alert = CHUM_ALERT_UNAWARE;
    game->facility_awareness = 0;
    game->facility_noise = 0;
    game->reinforcement_timer = 0;
    game->enemy_count = 1;
    game->target_enemy = 0;
    game->enemies[0].hp = 1000;
    game->enemies[0].max_hp = 1000;
    game->enemies[0].alert = 0;
    game->enemies[0].morale = 100;
    game->enemies[0].surrendered = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        game->crew_posture[index] = CHUM_POSTURE_HOLD;
        game->crew[index].weapon_ammo[
            game->crew[index].weapon_id] = 0;
    }
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    return game_validate(game, NULL, 0u);
}

static int combat_cadence_enemy_ai_id(chum_enemy_ai ai)
{
    int index;
    for (index = 0; index < CHUM_ENEMY_ARCHETYPE_COUNT; ++index) {
        const chum_enemy_archetype *archetype =
            game_content_enemy(index);
        if (archetype && archetype->ai == ai)
            return index;
    }
    return -1;
}

static bool setup_matrix_host_pressure_fixture(game_state *game)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {-1, 0}, {0, -1}
    };
    const chum_enemy_archetype *hunter;
    chum_crew_member *operator;
    int best_distance = -1;
    int best_x = -1;
    int best_y = -1;
    int hunter_id;
    int direction;
    int x;
    int y;
    if (!setup_combat_cadence_fixture(game))
        return false;
    x = game->crew[0].battle_x;
    y = game->crew[0].battle_y;
    if (!apply_starter_archetype(
            game, CHUM_ARCHETYPE_GHOST_WIRE))
        return false;
    game->crew[0].battle_x = x;
    game->crew[0].battle_y = y;
    hunter_id = combat_cadence_enemy_ai_id(CHUM_AI_HUNTER);
    hunter = game_content_enemy(hunter_id);
    if (!hunter) return false;
    operator = &game->crew[0];
    game->crew[CHUM_ROLE_DECKER].deck_condition = 0;
    game->active_crew = CHUM_ROLE_DECKER;
    game->cover = 3;
    for (y = 0; y < CHUM_ENCOUNTER_ROWS; ++y) {
        for (x = 0; x < CHUM_ENCOUNTER_COLUMNS; ++x) {
            int distance;
            if (!battle_tile_open(game, x, y) ||
                battle_occupied(
                    game, x, y, CHUM_ROLE_RIGGER, -1))
                continue;
            distance = battle_distance(
                x, y, operator->battle_x, operator->battle_y);
            if (distance > best_distance) {
                best_distance = distance;
                best_x = x;
                best_y = y;
            }
        }
    }
    if (best_distance <= 2) return false;
    game->crew[CHUM_ROLE_RIGGER].battle_x = best_x;
    game->crew[CHUM_ROLE_RIGGER].battle_y = best_y;
    for (direction = 0; direction < 4; ++direction) {
        int retreat_x;
        int retreat_y;
        x = operator->battle_x + directions[direction][0];
        y = operator->battle_y + directions[direction][1];
        retreat_x = x + directions[direction][0];
        retreat_y = y + directions[direction][1];
        if (battle_tile_open(game, x, y) &&
            !battle_occupied(game, x, y, -1, 0) &&
            battle_tile_open(game, retreat_x, retreat_y) &&
            !battle_occupied(
                game, retreat_x, retreat_y, -1, 0))
            break;
    }
    if (direction == 4) return false;
    game->enemies[0] = (chum_enemy){
        hunter_id, 1000, 1000, hunter->armor,
        CHUM_STATUS_CLEAR, x, y, 1, 3, 6, 100, 0
    };
    game->crew_posture[CHUM_ROLE_RIGGER] = CHUM_POSTURE_FOLLOW;
    game->crew_posture[CHUM_ROLE_DECKER] = CHUM_POSTURE_HOLD;
    game->crew_posture[0] = CHUM_POSTURE_AGGRESSIVE;
    operator->weapon_ammo[operator->weapon_id] = 1;
    operator->overwatch = 1;
    if (game_enter_matrix(game) != GAME_EVENT_MATRIX ||
        game->mode != GAME_MODE_MATRIX ||
        game->matrix_return_mode != GAME_MODE_ENCOUNTER ||
        game->matrix_operator != 0 || game->cover != 0 ||
        operator->overwatch != 0)
        return false;
    game->matrix_ap = 1;
    return game_validate(game, NULL, 0u);
}

static bool setup_matrix_host_completion_fixture(
    game_state *game, int *mission_id,
    chum_program *required_program)
{
    const chum_matrix_objective *objective;
    const chum_mission *mission = NULL;
    int selected_mission = -1;
    int x;
    int y;
    if (!game || !mission_id || !required_program ||
        !setup_matrix_host_pressure_fixture(game))
        return false;
    for (selected_mission = 0;
         selected_mission < CHUM_MISSION_COUNT;
         ++selected_mission) {
        mission = game_content_mission(selected_mission);
        if (mission &&
            mission->cinematic_trigger == CHUM_STORY_TRIGGER_ENCOUNTER)
            break;
    }
    if (selected_mission >= CHUM_MISSION_COUNT || !mission)
        return false;
    game->mission_stage = selected_mission;
    game->mission_id = selected_mission;
    game->mission_phase = 3;
    if (!game_contract_begin_story(game, selected_mission))
        return false;
    game_contract_story_objective(
        game, CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_COMBAT,
        CHUM_OUTCOME_LOUD);
    game->enemies[0].hp = 1;
    game->enemies[0].max_hp = 1;
    game->enemies[0].armor = 0;
    game->crew_posture[CHUM_ROLE_DECKER] = CHUM_POSTURE_AGGRESSIVE;
    game->crew_posture[CHUM_ROLE_RIGGER] = CHUM_POSTURE_HOLD;
    game->crew[CHUM_ROLE_DECKER].weapon_ammo[
        game->crew[CHUM_ROLE_DECKER].weapon_id] = 1;
    objective = game_content_matrix_objective(
        game->matrix_objective_id);
    if (!objective) return false;
    *required_program = (chum_program)objective->required_effect;
    game->crew[game->matrix_operator].active_program_mask =
        program_bit((int)*required_program);
    game->crew[game->matrix_operator].program_cooldown[
        (int)*required_program] = 0;
    game->matrix_program = *required_program;
    game->matrix_tier = 1;
    game->matrix_alert_posture = CHUM_ALERT_UNAWARE;
    game->matrix_ice_hp = 0;
    game->matrix_ice_id = -1;
    game->matrix_blocked = 0;
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y) {
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x) {
            if (game_matrix_node(game, x, y) != 'O')
                continue;
            game->matrix_x = x;
            game->matrix_y = y;
            game->matrix_progress = 1;
            game->matrix_ap = 1;
            *mission_id = selected_mission;
            return game_validate(game, NULL, 0u);
        }
    }
    return false;
}

bool game_combat_cadence_selftest(
    char *error, size_t error_size,
    chum_combat_cadence_report *report)
{
    static const game_battle_speed speeds[] = {
        GAME_BATTLE_SPEED_DELIBERATE,
        GAME_BATTLE_SPEED_NORMAL,
        GAME_BATTLE_SPEED_FAST
    };
    static const chum_program dumpshock_programs[] = {
        CHUM_PROGRAM_SPIKE,
        CHUM_PROGRAM_AEGIS,
        CHUM_PROGRAM_SLEAZE,
        CHUM_PROGRAM_PROBE,
        CHUM_PROGRAM_SIPHON
    };
    chum_combat_cadence_report result = {0};
    game_state first;
    game_state second;
    game_state restored;
    uint8_t first_payload[GAME_SAVE_BYTES];
    uint8_t second_payload[GAME_SAVE_BYTES];
    uint8_t speed_payloads[
        sizeof speeds / sizeof speeds[0]][GAME_SAVE_BYTES];
    uint32_t update;
    size_t program_index;
    size_t speed;

    result.update_hz = (int)CHUM_FIXED_UPDATE_HZ;
    result.phase_ticks = (int)CHUM_COMBAT_CADENCE_TICKS;

    if (!setup_combat_cadence_fixture(&first))
        return fail_test(
            error, error_size,
            "combat cadence idle fixture did not start");
    for (update = 0u;
         update + UINT32_C(1) < CHUM_COMBAT_CADENCE_TICKS;
         ++update)
        game_update(&first);
    if (first.combat_round != 1 ||
        first.combat_cadence_ticks !=
            CHUM_COMBAT_CADENCE_TICKS - UINT32_C(1))
        return fail_test(
            error, error_size,
            "hostile phase fired before the fixed deadline");
    game_update(&first);
    if (first.mode != GAME_MODE_ENCOUNTER ||
        first.combat_round != 2 ||
        first.combat_cadence_ticks != 0u ||
        first.action_points != CHUM_MAX_ACTION_POINTS)
        return fail_test(
            error, error_size,
            "idle combat did not advance on the fixed deadline");
    result.idle_phases++;

    if (!setup_combat_cadence_fixture(&first) ||
        !setup_combat_cadence_fixture(&second))
        return fail_test(
            error, error_size,
            "combat cadence deterministic fixtures did not start");
    for (update = 0u;
         update < CHUM_COMBAT_CADENCE_TICKS * UINT32_C(2);
         ++update) {
        game_update(&first);
        game_update(&second);
    }
    if (game_save_encode(&first, first_payload) != GAME_SAVE_BYTES ||
        game_save_encode(&second, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "fixed combat cadence replay diverged");
    result.deterministic_pairs++;

    if (!setup_combat_cadence_fixture(&first))
        return fail_test(
            error, error_size,
            "combat cadence pause fixture did not start");
    for (update = 0u; update < UINT32_C(7); ++update)
        game_update(&first);
    if (game_toggle_tactical_pause(&first) != GAME_EVENT_CONFIRM ||
        !first.combat_paused)
        return fail_test(
            error, error_size,
            "tactical command pause did not engage");
    for (update = 0u; update < UINT32_C(96); ++update)
        game_update(&first);
    if (first.mode != GAME_MODE_ENCOUNTER ||
        first.combat_round != 1 ||
        first.combat_cadence_ticks != UINT32_C(7) ||
        first.action_points != CHUM_MAX_ACTION_POINTS)
        return fail_test(
            error, error_size,
            "tactical command pause changed logical combat");
    result.pause_checks++;
    if (game_toggle_tactical_pause(&first) != GAME_EVENT_CONFIRM ||
        first.combat_paused)
        return fail_test(
            error, error_size,
            "tactical command pause did not release");
    for (update = UINT32_C(7);
         update < CHUM_COMBAT_CADENCE_TICKS;
         ++update)
        game_update(&first);
    if (first.combat_round != 2 ||
        first.combat_cadence_ticks != 0u)
        return fail_test(
            error, error_size,
            "resumed cadence did not preserve its partial window");
    result.resume_checks++;

    if (!setup_combat_cadence_fixture(&first))
        return fail_test(
            error, error_size,
            "live AP bridge fixture did not start");
    first.action_points = 1;
    if (game_tactical_action(
            &first, CHUM_ACTION_SWITCH) != GAME_EVENT_CONFIRM ||
        first.mode != GAME_MODE_ENCOUNTER ||
        first.combat_round != 2 ||
        first.action_points != CHUM_MAX_ACTION_POINTS ||
        first.combat_cadence_ticks != 0u)
        return fail_test(
            error, error_size,
            "live AP exhaustion did not bridge to the hostile phase");
    result.action_point_bridges++;

    if (!setup_combat_cadence_fixture(&first))
        return fail_test(
            error, error_size,
            "paused AP bridge fixture did not start");
    for (update = 0u; update < UINT32_C(5); ++update)
        game_update(&first);
    if (game_toggle_tactical_pause(&first) != GAME_EVENT_CONFIRM)
        return fail_test(
            error, error_size,
            "paused AP bridge could not engage");
    first.action_points = 1;
    if (game_tactical_action(
            &first, CHUM_ACTION_SWITCH) != GAME_EVENT_CONFIRM ||
        first.combat_paused ||
        first.combat_round != 1 ||
        first.action_points != 0 ||
        first.combat_cadence_ticks != UINT32_C(5))
        return fail_test(
            error, error_size,
            "paused AP exhaustion did not resume the shared cadence");
    for (update = UINT32_C(5);
         update < CHUM_COMBAT_CADENCE_TICKS;
         ++update)
        game_update(&first);
    if (first.combat_round != 2 ||
        first.action_points != CHUM_MAX_ACTION_POINTS ||
        first.combat_cadence_ticks != 0u)
        return fail_test(
            error, error_size,
            "paused AP bridge did not reach the shared hostile phase");
    result.action_point_bridges++;

    for (speed = 0u;
         speed < sizeof speeds / sizeof speeds[0];
         ++speed) {
        if (!setup_combat_cadence_fixture(&first))
            return fail_test(
                error, error_size,
                "battle-speed cadence fixture did not start");
        first.accessibility_battle_speed = speeds[speed];
        for (update = 0u;
             update < CHUM_COMBAT_CADENCE_TICKS * UINT32_C(2);
             ++update)
            game_update(&first);
        if (game_save_encode(
                &first, speed_payloads[speed]) != GAME_SAVE_BYTES)
            return fail_test(
                error, error_size,
                "battle-speed cadence fixture did not encode");
        result.speed_profiles++;
    }
    if (memcmp(
            speed_payloads[0], speed_payloads[1],
            GAME_SAVE_BYTES) != 0 ||
        memcmp(
            speed_payloads[1], speed_payloads[2],
            GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "battle-speed presentation changed combat outcomes");

    if (!setup_combat_cadence_fixture(&first))
        return fail_test(
            error, error_size,
            "combat cadence save fixture did not start");
    for (update = 0u; update < UINT32_C(7); ++update)
        game_update(&first);
    if (game_toggle_tactical_pause(&first) != GAME_EVENT_CONFIRM ||
        game_save_encode(&first, first_payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &restored, first_payload, sizeof first_payload) ||
        restored.mode != GAME_MODE_ENCOUNTER ||
        restored.combat_cadence_ticks != 0u ||
        restored.combat_paused ||
        game_save_encode(
            &restored, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "combat cadence restore did not grant a canonical fresh window");
    result.canonical_roundtrips++;

    {
        int decoy_hp;
        int defender_distance;
        int operator_ammo;
        int operator_hp;
        int operator_overwatch;
        int operator_x;
        int operator_y;
        int previous_active;
        int previous_round;
        if (!setup_matrix_host_pressure_fixture(&first))
            return fail_test(
                error, error_size,
                "combat-linked Matrix host fixture did not start");
        second = first;
        second.combat_paused = 1;
        second.cover = 3;
        previous_active = first.active_crew;
        previous_round = first.combat_round;
        decoy_hp = first.crew[CHUM_ROLE_DECKER].hp;
        operator_hp = first.crew[first.matrix_operator].hp;
        operator_x = first.crew[first.matrix_operator].battle_x;
        operator_y = first.crew[first.matrix_operator].battle_y;
        operator_ammo = first.crew[first.matrix_operator].weapon_ammo[
            first.crew[first.matrix_operator].weapon_id];
        operator_overwatch =
            first.crew[first.matrix_operator].overwatch;
        defender_distance = battle_distance(
            first.crew[CHUM_ROLE_RIGGER].battle_x,
            first.crew[CHUM_ROLE_RIGGER].battle_y,
            operator_x, operator_y);
        if (game_matrix_action(
                &first, CHUM_PROGRAM_SLEAZE) != GAME_EVENT_MATRIX ||
            game_matrix_action(
                &second, CHUM_PROGRAM_SLEAZE) != GAME_EVENT_MATRIX ||
            first.mode != GAME_MODE_MATRIX ||
            first.matrix_return_mode != GAME_MODE_ENCOUNTER ||
            first.matrix_operator != 0 ||
            first.combat_round != previous_round + 1 ||
            first.combat_cadence_ticks != 0u || first.combat_paused ||
            first.cover != 0 || first.active_crew != previous_active ||
            first.crew[first.matrix_operator].hp >= operator_hp ||
            first.crew[CHUM_ROLE_DECKER].hp != decoy_hp ||
            first.crew[first.matrix_operator].battle_x != operator_x ||
            first.crew[first.matrix_operator].battle_y != operator_y ||
            first.crew[first.matrix_operator].weapon_ammo[
                first.crew[first.matrix_operator].weapon_id] !=
                operator_ammo ||
            first.crew[first.matrix_operator].overwatch !=
                operator_overwatch ||
            battle_distance(
                first.crew[CHUM_ROLE_RIGGER].battle_x,
                first.crew[CHUM_ROLE_RIGGER].battle_y,
                operator_x, operator_y) >= defender_distance ||
            strncmp(first.message, "HOST PHASE //", 13u) != 0 ||
            game_save_encode(
                &first, first_payload) != GAME_SAVE_BYTES ||
            game_save_encode(
                &second, second_payload) != GAME_SAVE_BYTES ||
            memcmp(
                first_payload, second_payload,
                GAME_SAVE_BYTES) != 0 ||
            !game_validate(&first, NULL, 0u))
            return fail_test(
                error, error_size,
                "Matrix AP exhaustion did not expose an immobile host with active defenders");
        result.matrix_host_phases++;
        result.matrix_pause_checks++;
        result.matrix_operator_checks++;
    }

    if (!setup_matrix_host_pressure_fixture(&first))
        return fail_test(
            error, error_size,
            "Matrix overwatch fixture did not start");
    {
        const chum_enemy_archetype *ordinary = game_content_enemy(0);
        int enemy_hp;
        int enemy_x;
        int enemy_y;
        int operator_ammo;
        int operator_id = first.matrix_operator;
        if (!ordinary)
            return fail_test(
                error, error_size,
                "ordinary overwatch fixture did not start");
        second = first;
        first.crew[operator_id].overwatch = 1;
        first.crew[operator_id].weapon_ammo[
            first.crew[operator_id].weapon_id] = 1;
        first.enemies[0].morale = 12;
        enemy_hp = first.enemies[0].hp;
        enemy_x = first.enemies[0].x;
        enemy_y = first.enemies[0].y;
        operator_ammo = first.crew[operator_id].weapon_ammo[
            first.crew[operator_id].weapon_id];
        if (game_matrix_action(
                &first, CHUM_PROGRAM_SLEAZE) != GAME_EVENT_MATRIX ||
            (first.enemies[0].x == enemy_x &&
             first.enemies[0].y == enemy_y) ||
            first.enemies[0].hp != enemy_hp ||
            first.crew[operator_id].weapon_ammo[
                first.crew[operator_id].weapon_id] != operator_ammo ||
            first.crew[operator_id].overwatch != 1 ||
            battle_distance(
                first.crew[operator_id].battle_x,
                first.crew[operator_id].battle_y,
                first.enemies[0].x, first.enemies[0].y) >
                member_weapon_range(&first.crew[operator_id]) ||
            !battle_los(
                &first,
                first.crew[operator_id].battle_x,
                first.crew[operator_id].battle_y,
                first.enemies[0].x, first.enemies[0].y) ||
            !game_validate(&first, NULL, 0u))
            return fail_test(
                error, error_size,
                "Matrix operator fired physical overwatch while jacked in");
        result.overwatch_checks++;

        second.mode = GAME_MODE_ENCOUNTER;
        reset_matrix_session(&second);
        second.active_crew = operator_id;
        sync_player_to_active_encounter(&second);
        second.enemies[0].archetype = 0;
        second.enemies[0].armor = ordinary->armor;
        second.enemies[0].morale = 12;
        second.crew[operator_id].overwatch = 1;
        second.crew[operator_id].weapon_ammo[
            second.crew[operator_id].weapon_id] = 1;
        enemy_hp = second.enemies[0].hp;
        enemy_x = second.enemies[0].x;
        enemy_y = second.enemies[0].y;
        enemy_turn(&second);
        if ((second.enemies[0].x == enemy_x &&
             second.enemies[0].y == enemy_y) ||
            second.enemies[0].hp >= enemy_hp ||
            second.crew[operator_id].weapon_ammo[
                second.crew[operator_id].weapon_id] != 0 ||
            second.crew[operator_id].overwatch != 0 ||
            !game_validate(&second, NULL, 0u))
            return fail_test(
                error, error_size,
                "ordinary active-runner overwatch did not fire");
        result.overwatch_checks++;
    }

    if (!setup_matrix_host_pressure_fixture(&first))
        return fail_test(
            error, error_size,
            "Matrix spoof host fixture did not start");
    {
        int operator_hp = first.crew[first.matrix_operator].hp;
        int previous_round = first.combat_round;
        if (game_matrix_action(
                &first, CHUM_PROGRAM_SPOOF) == GAME_EVENT_NONE ||
            first.mode != GAME_MODE_MATRIX ||
            first.combat_round != previous_round + 1 ||
            first.crew[first.matrix_operator].hp != operator_hp ||
            first.enemy_disabled_turns != 0 ||
            strstr(first.message, "HOST PHASE //") == NULL ||
            strstr(first.message, "spoof") == NULL ||
            !game_validate(&first, NULL, 0u))
            return fail_test(
                error, error_size,
                "Matrix spoof did not suppress the linked physical phase");
        result.matrix_spoof_checks++;
    }

    for (program_index = 0u;
         program_index <
             sizeof dumpshock_programs / sizeof dumpshock_programs[0];
         ++program_index) {
        const chum_program_record *program = game_content_program(
            (int)dumpshock_programs[program_index]);
        int deck_condition;
        if (!setup_matrix_host_pressure_fixture(&first) || !program ||
            program->role != (chum_program_role)program_index)
            return fail_test(
                error, error_size,
                "Matrix program-role dumpshock fixture did not start");
        first.crew[first.matrix_operator].active_program_mask |=
            program_bit((int)dumpshock_programs[program_index]);
        first.crew[first.matrix_operator].program_cooldown[
            (int)dumpshock_programs[program_index]] = 0;
        first.matrix_ap = 1;
        deck_condition =
            first.crew[first.matrix_operator].deck_condition;
        first.crew[first.matrix_operator].hp = 1;
        if (game_matrix_action(
                &first, dumpshock_programs[program_index]) !=
                GAME_EVENT_TRACE ||
            first.mode != GAME_MODE_ENCOUNTER ||
            member_conscious(&first.crew[first.matrix_operator]) ||
            first.crew[first.matrix_operator].deck_condition >=
                deck_condition ||
            first.matrix_persona != 0 ||
            first.matrix_trace_consequence != 1 ||
            first.trace < 55 ||
            strstr(first.message, "dumpshock") == NULL ||
            !game_validate(&first, NULL, 0u))
            return fail_test(
                error, error_size,
                "program-role host loss did not return deterministic trace dumpshock");
        result.matrix_dumpshocks++;
    }

    if (!setup_matrix_host_pressure_fixture(&first))
        return fail_test(
            error, error_size,
            "Matrix movement dumpshock fixture did not start");
    {
        static const int directions[4][2] = {
            {1, 0}, {0, 1}, {-1, 0}, {0, -1}
        };
        int direction;
        first.crew[first.matrix_operator].hp = 1;
        for (direction = 0; direction < 4; ++direction) {
            int next_x = first.matrix_x + directions[direction][0];
            int next_y = first.matrix_y + directions[direction][1];
            if (matrix_open(&first, next_x, next_y) &&
                game_matrix_node(&first, next_x, next_y) != 'I')
                break;
        }
        if (direction == 4 ||
            move_matrix(
                &first, directions[direction][0],
                directions[direction][1]) != GAME_EVENT_TRACE ||
            first.mode != GAME_MODE_ENCOUNTER ||
            member_conscious(&first.crew[first.matrix_operator]) ||
            first.matrix_persona != 0 ||
            strstr(first.message, "dumpshock") == NULL ||
            !game_validate(&first, NULL, 0u))
            return fail_test(
                error, error_size,
                "Matrix movement host loss did not propagate dumpshock");
        result.matrix_dumpshocks++;
    }

    if (!setup_matrix_host_pressure_fixture(&first))
        return fail_test(
            error, error_size,
            "Matrix load dumpshock fixture did not start");
    first.crew[first.matrix_operator].active_program_mask &=
        ~program_bit(CHUM_PROGRAM_HUSH);
    first.crew[first.matrix_operator].program_library_mask |=
        program_bit(CHUM_PROGRAM_HUSH);
    first.crew[first.matrix_operator].hp = 1;
    first.matrix_ap = 1;
    if (game_matrix_load_program(
            &first, CHUM_PROGRAM_HUSH) != GAME_EVENT_TRACE ||
        first.mode != GAME_MODE_ENCOUNTER ||
        member_conscious(&first.crew[first.matrix_operator]) ||
        first.matrix_persona != 0 ||
        strstr(first.message, "dumpshock") == NULL ||
        !game_validate(&first, NULL, 0u))
        return fail_test(
            error, error_size,
            "Matrix hot-load host loss did not propagate dumpshock");
    result.matrix_dumpshocks++;

    {
        chum_program required_program;
        const chum_enemy_archetype *linked;
        const chum_mission *mission;
        bool linked_positioned = false;
        game_event event;
        int completed_mission;
        int index;
        int linked_id;
        int operator_hp;
        int x;
        int y;
        if (!setup_matrix_host_completion_fixture(
                &first, &completed_mission, &required_program))
            return fail_test(
                error, error_size,
                "Matrix host completion fixture did not start");
        mission = game_content_mission(completed_mission);
        event = game_matrix_action(&first, required_program);
        if (event != GAME_EVENT_MATRIX_SUCCESS || !mission ||
            first.mode != GAME_MODE_CINEMATIC ||
            first.cinematic_id != mission->cinematic_id ||
            first.matrix_return_mode != GAME_MODE_WORLD ||
            first.matrix_progress != 2 || first.enemy_count != 0 ||
            first.mission_phase != 4 || !first.extraction_ready ||
            (first.consequence_flags &
             (UINT32_C(1) <<
              (CHUM_CONSEQUENCE_MATRIX_SHIFT +
               (unsigned int)completed_mission))) == 0u ||
            first.matrix_blocked || first.matrix_map_visible ||
            first.matrix_shield != 0 ||
            first.matrix_ap != matrix_ap_max(&first) ||
            !game_validate(&first, NULL, 0u) ||
            game_save_encode(
                &first, first_payload) != GAME_SAVE_BYTES ||
            game_matrix_action(
                &first, required_program) != GAME_EVENT_NONE ||
            game_save_encode(
                &first, second_payload) != GAME_SAVE_BYTES ||
            memcmp(
                first_payload, second_payload,
                GAME_SAVE_BYTES) != 0)
            return fail_test(
                error, error_size,
                "physical victory discarded or repeated the final-AP Matrix objective");
        result.matrix_completion_checks++;

        if (!setup_matrix_host_completion_fixture(
                &first, &completed_mission, &required_program))
            return fail_test(
                error, error_size,
                "Matrix host completion fixture did not start");
        linked_id = combat_cadence_enemy_ai_id(
            CHUM_AI_MATRIX_LINKED);
        linked = game_content_enemy(linked_id);
        if (!linked || current_district_id(&first) < 0)
            return fail_test(
                error, error_size,
                "Matrix host completion fixture did not start");
        first.enemies[0].archetype = linked_id;
        first.enemies[0].hp = 1000;
        first.enemies[0].max_hp = 1000;
        first.enemies[0].armor = linked->armor;
        first.enemies[0].status = CHUM_STATUS_CLEAR;
        first.enemies[0].alert = 1;
        first.enemies[0].magazine = 3;
        first.enemies[0].reserve_ammo = 6;
        first.enemies[0].morale = 100;
        first.enemies[0].surrendered = 0;
        for (y = 0; y < CHUM_ENCOUNTER_ROWS && !linked_positioned; ++y) {
            for (x = 0; x < CHUM_ENCOUNTER_COLUMNS; ++x) {
                int distance = battle_distance(
                    x, y,
                    first.crew[first.matrix_operator].battle_x,
                    first.crew[first.matrix_operator].battle_y);
                if (!battle_tile_open(&first, x, y) ||
                    battle_tile(&first, x, y) == 'h' ||
                    battle_occupied(&first, x, y, -1, 0) ||
                    distance < linked->preferred_range ||
                    distance > linked->range ||
                    !battle_los(
                        &first, x, y,
                        first.crew[first.matrix_operator].battle_x,
                        first.crew[first.matrix_operator].battle_y))
                    continue;
                first.enemies[0].x = x;
                first.enemies[0].y = y;
                linked_positioned = true;
                break;
            }
        }
        if (!linked_positioned)
            return fail_test(
                error, error_size,
                "Matrix host completion fixture did not start");
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            first.crew_posture[index] = CHUM_POSTURE_HOLD;
        first.trace = 68;
        first.matrix_trace_stage = CHUM_TRACE_ESCALATED;
        first.matrix_trace_consequence = 0;
        first.facility_area = current_district_id(&first);
        first.facility_alert = CHUM_ALERT_UNAWARE;
        first.facility_awareness = 0;
        first.facility_noise = 0;
        first.sensors_disabled = 1;
        first.reinforcement_timer = 0;
        operator_hp = first.crew[first.matrix_operator].hp;
        event = game_matrix_action(&first, required_program);
        if (event != GAME_EVENT_MATRIX_SUCCESS ||
            first.mode != GAME_MODE_ENCOUNTER ||
            first.crew[first.matrix_operator].hp >= operator_hp ||
            first.trace < 75 ||
            first.matrix_trace_stage != CHUM_TRACE_LOCKED ||
            first.matrix_trace_consequence == 0 ||
            first.sensors_disabled ||
            first.reinforcement_timer != 1 ||
            first.facility_awareness < 75 ||
            first.facility_alert < CHUM_ALERT_ALARMED ||
            first.matrix_progress != 2 ||
            first.mission_phase != 4 ||
            !game_validate(&first, NULL, 0u))
            return fail_test(
                error, error_size,
                "final-AP host trace did not lock physical consequences");
        result.matrix_completion_checks++;
    }

    if (!setup_matrix_host_pressure_fixture(&first))
        return fail_test(
            error, error_size,
            "Matrix host save fixture did not start");
    first.combat_cadence_ticks = UINT32_C(7);
    first.combat_paused = 1;
    if (game_save_encode(&first, first_payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &restored, first_payload, sizeof first_payload) ||
        restored.mode != GAME_MODE_MATRIX ||
        restored.combat_cadence_ticks != 0u ||
        restored.combat_paused ||
        game_matrix_action(
            &first, CHUM_PROGRAM_SLEAZE) == GAME_EVENT_NONE ||
        game_matrix_action(
            &restored, CHUM_PROGRAM_SLEAZE) == GAME_EVENT_NONE ||
        game_save_encode(
            &first, first_payload) != GAME_SAVE_BYTES ||
        game_save_encode(
            &restored, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0 ||
        !game_validate(&first, NULL, 0u) ||
        !game_validate(&restored, NULL, 0u))
        return fail_test(
            error, error_size,
            "saved Matrix host phase diverged from uninterrupted play");
    result.matrix_roundtrips++;

    if (result.update_hz != 30 ||
        result.phase_ticks != 24 ||
        result.idle_phases != 1 ||
        result.deterministic_pairs != 1 ||
        result.pause_checks != 1 ||
        result.resume_checks != 1 ||
        result.action_point_bridges != 2 ||
        result.speed_profiles != 3 ||
        result.canonical_roundtrips != 1 ||
        result.matrix_host_phases != 1 ||
        result.matrix_pause_checks != 1 ||
        result.matrix_operator_checks != 1 ||
        result.overwatch_checks != 2 ||
        result.matrix_spoof_checks != 1 ||
        result.matrix_dumpshocks != 7 ||
        result.matrix_completion_checks != 2 ||
        result.matrix_roundtrips != 1)
        return fail_test(
            error, error_size,
            "combat cadence acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static int encounter_awareness_breacher(void)
{
    int index;
    for (index = 0; index < CHUM_ENEMY_ARCHETYPE_COUNT; ++index) {
        const chum_enemy_archetype *archetype =
            game_content_enemy(index);
        if (archetype && archetype->ai == CHUM_AI_BREACHER &&
            archetype->tactic == CHUM_ENEMY_PRESSURE)
            return index;
    }
    return -1;
}

static bool encounter_awareness_open_block(
    const game_state *game, int *block_x, int *block_y)
{
    int x;
    int y;
    int cell_x;
    int cell_y;
    for (y = 1; y + 3 < CHUM_ENCOUNTER_ROWS; ++y) {
        for (x = 1; x + 5 < CHUM_ENCOUNTER_COLUMNS; ++x) {
            bool open = true;
            for (cell_y = y; open && cell_y < y + 4; ++cell_y) {
                for (cell_x = x; cell_x < x + 6; ++cell_x) {
                    if (!battle_tile_open(game, cell_x, cell_y) ||
                        battle_tile(game, cell_x, cell_y) == 'h') {
                        open = false;
                        break;
                    }
                }
            }
            if (!open) continue;
            if (block_x) *block_x = x;
            if (block_y) *block_y = y;
            return true;
        }
    }
    return false;
}

static bool setup_encounter_awareness_fixture(
    game_state *game, int *block_x, int *block_y)
{
    const chum_enemy_archetype *archetype;
    int archetype_id = encounter_awareness_breacher();
    int origin_x;
    int origin_y;
    int index;
    if (!game || archetype_id < 0) return false;
    archetype = game_content_enemy(archetype_id);
    game_init(game);
    if (!archetype ||
        game_begin_encounter(game) != GAME_EVENT_ENCOUNTER ||
        !encounter_awareness_open_block(
            game, &origin_x, &origin_y))
        return false;
    game->facility_area = -1;
    game->facility_alert = CHUM_ALERT_UNAWARE;
    game->facility_awareness = 0;
    game->facility_noise = 0;
    game->reinforcement_timer = 0;
    game->reinforcement_waves = 0;
    game->escape_pressure = 0;
    game->active_crew = 0;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->target_enemy = 0;
    game->enemy_count = CHUM_ENEMY_MAX;
    game->cover = 0;
    clear_encounter_offsets(game);
    set_crew_encounter_cell(
        game, 0, origin_x, origin_y + 1, false);
    game->crew[0].status = CHUM_STATUS_CLEAR;
    game->crew[0].magic_barrier = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        game->crew_posture[index] = CHUM_POSTURE_HOLD;
        game->crew[index].overwatch = 0;
        game->crew[index].weapon_ammo[
            game->crew[index].weapon_id] = 0;
        if (index > 0)
            game->crew[index].runner_state = CHUM_RUNNER_AVAILABLE;
    }
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        game->enemies[index] = (chum_enemy){
            archetype_id, 200, 200, 0, CHUM_STATUS_CLEAR,
            origin_x + 2 + index, origin_y + 1,
            1, 3, 6, archetype->morale, 0
        };
    }
    game->standard_aim_actor = -1;
    game->standard_aim_target = -1;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    if (block_x) *block_x = origin_x;
    if (block_y) *block_y = origin_y;
    return game_validate(game, NULL, 0u);
}

static bool encounter_awareness_replay_first(game_state *game)
{
    int target_x;
    int target_y;
    if (!game || game->enemy_count != CHUM_ENEMY_MAX)
        return false;
    target_x = game->enemies[0].x;
    target_y = game->enemies[0].y;
    if (resolve_crew_attack_damage(
            game, 0, 12, false, 1))
        return false;
    return game->enemies[0].alert == 1 &&
           game->enemies[1].alert == 1 &&
           game->enemies[2].alert == 0 &&
           battle_distance(
               target_x, target_y,
               game->enemies[2].x, game->enemies[2].y) == 2;
}

static bool encounter_awareness_replay_finish(
    game_state *game, int block_x, int block_y)
{
    int start_x;
    int start_y;
    if (!game || resolve_crew_attack_damage(
            game, 0, 4, false, CHUM_ATTACK_NO_WEAPON_NOISE) ||
        game->enemies[2].alert != 1)
        return false;
    enemy_turn(game);
    if (game->mode != GAME_MODE_ENCOUNTER ||
        game->enemy_attack_actor != 2 ||
        game->enemy_attack_damage < 1)
        return false;
    game->enemies[0].hp = 0;
    game->enemies[0].status = CHUM_STATUS_CLEAR;
    game->enemies[0].x = block_x + 2;
    game->enemies[0].y = block_y;
    game->enemies[1].hp = 0;
    game->enemies[1].status = CHUM_STATUS_CLEAR;
    game->enemies[1].x = block_x + 2;
    game->enemies[1].y = block_y + 2;
    game->enemies[2].x = block_x + 1;
    game->enemies[2].y = block_y + 1;
    set_crew_encounter_cell(
        game, 0, block_x + 5, block_y + 1, false);
    game->target_enemy = 2;
    start_x = game->enemies[2].x;
    start_y = game->enemies[2].y;
    move_enemy_toward(game, 2, 0, -1);
    return game->enemies[2].x == start_x &&
           game->enemies[2].y == start_y &&
           game_validate(game, NULL, 0u);
}

bool game_encounter_awareness_selftest(
    char *error, size_t error_size,
    chum_encounter_awareness_report *report)
{
    chum_encounter_awareness_report result = {0};
    const chum_enemy_archetype *archetype;
    const chum_equipment *weapon;
    chum_derived_stats derived;
    chum_shot_preview preview;
    game_state game;
    game_state first;
    game_state second;
    game_state restored;
    uint8_t first_payload[GAME_SAVE_BYTES];
    uint8_t second_payload[GAME_SAVE_BYTES];
    uint8_t midpoint_payload[GAME_SAVE_BYTES];
    int archetype_id = encounter_awareness_breacher();
    int block_x;
    int block_y;
    int first_block_x;
    int first_block_y;
    int second_block_x;
    int second_block_y;
    int raw_min;
    int raw_max;
    int modifier;
    int expected;
    int hp_before;
    int current_distance;
    int morale;
    int raw_damage;
    int index;
    if (report) (void)memset(report, 0, sizeof *report);
    archetype = game_content_enemy(archetype_id);
    if (archetype_id < 0 || !archetype)
        return fail_test(
            error, error_size,
            "encounter awareness breacher fixture is unavailable");

    if (!setup_encounter_awareness_fixture(
            &game, &block_x, &block_y))
        return fail_test(
            error, error_size,
            "encounter awareness ambush fixture did not start");
    weapon = game_content_equipment(game.crew[0].weapon_id);
    if (!weapon || !game_derive_stats(&game.crew[0], &derived))
        return fail_test(
            error, error_size,
            "encounter awareness weapon fixture is unavailable");
    game.crew[0].battle_x = block_x;
    game.crew[0].battle_y = block_y + 1;
    game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 2;
    game.enemies[0].x = block_x + 5;
    game.enemies[0].y = block_y + 1;
    game.enemies[0].armor = 8;
    game.enemies[0].alert = 0;
    game.enemies[0].morale = 100;
    if (!game_standard_attack_preview(&game, 0, 0, &preview))
        return fail_test(
            error, error_size,
            "unaware shot preview was unavailable");
    raw_min = member_weapon_damage(&game.crew[0]) +
              derived.firearm_score / 8;
    raw_max = raw_min + 3;
    modifier = -game.enemies[0].armor -
               (battle_cover_at(
                    &game, game.enemies[0].x,
                    game.enemies[0].y) ? 2 : 0) +
               preview.range_modifier / 4;
    if (preview.damage_min != maximum_int(
            1, raw_min * CHUM_AMBUSH_DAMAGE_NUMERATOR /
                   CHUM_AMBUSH_DAMAGE_DENOMINATOR + modifier) ||
        preview.damage_max != maximum_int(
            1, raw_max * CHUM_AMBUSH_DAMAGE_NUMERATOR /
                   CHUM_AMBUSH_DAMAGE_DENOMINATOR + modifier))
        return fail_test(
            error, error_size,
            "unaware shot preview omitted the ambush multiplier");
    result.preview_checks++;
    hp_before = game.enemies[0].hp;
    expected = maximum_int(
        1, raw_min * CHUM_AMBUSH_DAMAGE_NUMERATOR /
               CHUM_AMBUSH_DAMAGE_DENOMINATOR -
           game.enemies[0].armor -
           (battle_cover_at(
                &game, game.enemies[0].x,
                game.enemies[0].y) ? 2 : 0));
    if (resolve_crew_attack_damage(
            &game, 0, raw_min, false, weapon->noise) ||
        hp_before - game.enemies[0].hp != expected ||
        expected < preview.damage_min || expected > preview.damage_max ||
        game.enemies[0].alert != 1)
        return fail_test(
            error, error_size,
            "ambush damage did not resolve once before armor");
    result.ambush_checks += 2;
    hp_before = game.enemies[0].hp;
    expected = maximum_int(
        1, raw_min - game.enemies[0].armor -
           (battle_cover_at(
                &game, game.enemies[0].x,
                game.enemies[0].y) ? 2 : 0));
    if (resolve_crew_attack_damage(
            &game, 0, raw_min, false, weapon->noise) ||
        hp_before - game.enemies[0].hp != expected)
        return fail_test(
            error, error_size,
            "alert hostile received a repeated ambush multiplier");
    result.ambush_checks++;
    game.enemies[0].hp = 200;
    game.enemies[0].morale = 100;
    game.enemies[0].alert = 0;
    hp_before = game.enemies[0].hp;
    if (damage_enemy(&game, 0, raw_min, false) ||
        hp_before - game.enemies[0].hp != expected ||
        game.enemies[0].alert != 0)
        return fail_test(
            error, error_size,
            "damage-over-time entered the crew ambush path");
    result.ambush_checks++;

    if (!setup_encounter_awareness_fixture(
            &game, &block_x, &block_y))
        return fail_test(
            error, error_size,
            "encounter awareness wake fixture did not start");
    game.enemies[0].x = block_x + 2;
    game.enemies[1].x = block_x + 3;
    game.enemies[2].x = block_x + 4;
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        game.enemies[index].y = block_y + 1;
        game.enemies[index].alert = 0;
    }
    if (resolve_crew_attack_damage(&game, 0, 1, true, 1) ||
        game.enemies[0].alert != 1 ||
        game.enemies[1].alert != 1 ||
        game.enemies[2].alert != 0)
        return fail_test(
            error, error_size,
            "quiet attack wake radius exceeded its neighborhood");
    result.wake_checks++;
    if (resolve_crew_attack_damage(
            &game, 0, 1, true,
            CHUM_ATTACK_NO_WEAPON_NOISE) ||
        game.enemies[2].alert != 1)
        return fail_test(
            error, error_size,
            "loud attack did not wake the full radius");
    result.wake_checks++;

    for (index = 0; index < 2; ++index) {
        if (!setup_encounter_awareness_fixture(
                &game, &block_x, &block_y))
            return fail_test(
                error, error_size,
                "encounter awareness panic fixture did not start");
        game.enemy_count = 1;
        game.target_enemy = 0;
        game.crew[0].battle_x = block_x + 2;
        game.crew[0].battle_y = block_y + 1;
        game.crew[0].status = CHUM_STATUS_CLEAR;
        game.enemies[0].x = block_x + 3;
        game.enemies[0].y = block_y + 1;
        game.enemies[0].alert = 1;
        morale = index == 0 ?
            archetype->morale : maximum_int(13, archetype->morale / 5);
        game.enemies[0].morale = morale;
        raw_damage = archetype->damage + 1 +
            (archetype->tactic == CHUM_ENEMY_PRESSURE ? 1 : 0);
        expected = raw_damage -
            raw_damage * (archetype->morale -
                clamp_int(morale, 0, archetype->morale)) /
            (CHUM_PANIC_DAMAGE_DIVISOR * archetype->morale);
        expected -= member_armor(&game.crew[0]);
        expected -= derived.defense / 8;
        if (battle_cover_at(
                &game, game.crew[0].battle_x,
                game.crew[0].battle_y))
            expected -= 2;
        expected = maximum_int(1, expected);
        hp_before = game.crew[0].hp;
        enemy_turn(&game);
        if (game.enemy_attack_damage != expected ||
            hp_before - game.crew[0].hp != expected ||
            (index == 0 && panic_fire_damage(
                archetype, &game.enemies[0], raw_damage) != raw_damage) ||
            (index == 1 && expected >= raw_damage))
            return fail_test(
                error, error_size,
                "hostile panic fire damage differed from its morale loss");
        result.panic_checks++;
    }

    if (!setup_encounter_awareness_fixture(
            &game, &block_x, &block_y))
        return fail_test(
            error, error_size,
            "encounter awareness killzone fixture did not start");
    game.enemies[0].hp = 0;
    game.enemies[0].x = block_x + 2;
    game.enemies[0].y = block_y;
    game.enemies[1].hp = 0;
    game.enemies[1].x = block_x + 2;
    game.enemies[1].y = block_y + 2;
    game.enemies[2].x = block_x + 1;
    game.enemies[2].y = block_y + 1;
    game.crew[0].battle_x = block_x + 5;
    game.crew[0].battle_y = block_y + 1;
    game.target_enemy = 2;
    if (!battle_cell_killzone(
            &game, block_x + 2, block_y + 1))
        return fail_test(
            error, error_size,
            "two defeats did not define the choke killzone");
    move_enemy_toward(&game, 2, 0, -1);
    if (game.enemies[2].x != block_x + 1 ||
        game.enemies[2].y != block_y + 1)
        return fail_test(
            error, error_size,
            "hostile entered an all-killzone approach");
    result.killzone_checks++;

    if (!setup_encounter_awareness_fixture(
            &game, &block_x, &block_y))
        return fail_test(
            error, error_size,
            "encounter awareness alternate route fixture did not start");
    game.enemies[0].hp = 0;
    game.enemies[0].x = block_x + 2;
    game.enemies[0].y = block_y;
    game.enemies[1].hp = 0;
    game.enemies[1].x = block_x + 3;
    game.enemies[1].y = block_y + 1;
    game.enemies[2].x = block_x + 1;
    game.enemies[2].y = block_y + 1;
    game.crew[0].battle_x = block_x + 4;
    game.crew[0].battle_y = block_y + 3;
    game.target_enemy = 2;
    current_distance = battle_distance(
        game.enemies[2].x, game.enemies[2].y,
        game.crew[0].battle_x, game.crew[0].battle_y);
    if (!battle_cell_killzone(
            &game, block_x + 2, block_y + 1) ||
        battle_cell_killzone(
            &game, block_x + 1, block_y + 2))
        return fail_test(
            error, error_size,
            "killzone alternate route fixture was malformed");
    move_enemy_toward(&game, 2, 0, -1);
    if (battle_distance(
            game.enemies[2].x, game.enemies[2].y,
            game.crew[0].battle_x, game.crew[0].battle_y) >=
            current_distance ||
        battle_cell_killzone(
            &game, game.enemies[2].x, game.enemies[2].y))
        return fail_test(
            error, error_size,
            "hostile did not take its clear improving route");
    result.killzone_checks++;

    if (!setup_encounter_awareness_fixture(
            &first, &first_block_x, &first_block_y) ||
        !setup_encounter_awareness_fixture(
            &second, &second_block_x, &second_block_y))
        return fail_test(
            error, error_size,
            "encounter awareness deterministic fixtures did not start");
    first.enemies[0].armor = 4;
    second.enemies[0].armor = 4;
    first.enemies[0].status = CHUM_STATUS_JAMMED;
    first.enemies[1].status = CHUM_STATUS_JAMMED;
    second.enemies[0].status = CHUM_STATUS_JAMMED;
    second.enemies[1].status = CHUM_STATUS_JAMMED;
    first.enemies[2].morale = maximum_int(
        13, archetype->morale / 5);
    second.enemies[2].morale = first.enemies[2].morale;
    set_crew_encounter_cell(
        &first, 0, first_block_x + 5, first_block_y + 1, false);
    set_crew_encounter_cell(
        &second, 0, second_block_x + 5, second_block_y + 1, false);
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        first.enemies[index].x = first_block_x + 2 + index;
        first.enemies[index].y = first_block_y + 1;
        first.enemies[index].alert = 0;
        second.enemies[index].x = second_block_x + 2 + index;
        second.enemies[index].y = second_block_y + 1;
        second.enemies[index].alert = 0;
    }
    if (!encounter_awareness_replay_first(&first) ||
        !encounter_awareness_replay_first(&second) ||
        !encounter_awareness_replay_finish(
            &first, first_block_x, first_block_y) ||
        !encounter_awareness_replay_finish(
            &second, second_block_x, second_block_y) ||
        game_save_encode(&first, first_payload) != GAME_SAVE_BYTES ||
        game_save_encode(&second, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "encounter awareness repeated replay diverged");
    result.deterministic_replays++;
    result.replay_hash = kilixstate_crc32(
        first_payload, sizeof first_payload);

    if (!setup_encounter_awareness_fixture(
            &first, &first_block_x, &first_block_y))
        return fail_test(
            error, error_size,
            "encounter awareness round-trip fixture did not start");
    first.enemies[0].armor = 4;
    first.enemies[0].status = CHUM_STATUS_JAMMED;
    first.enemies[1].status = CHUM_STATUS_JAMMED;
    first.enemies[2].morale = maximum_int(
        13, archetype->morale / 5);
    set_crew_encounter_cell(
        &first, 0, first_block_x + 5, first_block_y + 1, false);
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        first.enemies[index].x = first_block_x + 2 + index;
        first.enemies[index].y = first_block_y + 1;
        first.enemies[index].alert = 0;
    }
    if (!encounter_awareness_replay_first(&first))
        return fail_test(
            error, error_size,
            "encounter awareness midpoint action failed");
    if (game_save_encode(
            &first, midpoint_payload) != GAME_SAVE_BYTES)
        return fail_test(
            error, error_size,
            "encounter awareness midpoint did not encode");
    if (!game_save_decode(
            &restored, midpoint_payload, sizeof midpoint_payload))
        return fail_test(
            error, error_size,
            "encounter awareness midpoint did not decode");
    if (!encounter_awareness_replay_finish(
            &first, first_block_x, first_block_y) ||
        !encounter_awareness_replay_finish(
            &restored, first_block_x, first_block_y) ||
        game_save_encode(&first, first_payload) != GAME_SAVE_BYTES ||
        game_save_encode(&restored, second_payload) != GAME_SAVE_BYTES)
        return fail_test(
            error, error_size,
            "encounter awareness restored replay did not finish");
    if (memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0 ||
        kilixstate_crc32(first_payload, sizeof first_payload) !=
            result.replay_hash) {
        size_t difference = 0u;
        while (difference < GAME_SAVE_BYTES &&
               first_payload[difference] == second_payload[difference])
            difference++;
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "encounter awareness restore differs at byte %zu",
                difference);
        return false;
    }
    result.canonical_roundtrips++;

    if (result.ambush_checks != 4 ||
        result.preview_checks != 1 ||
        result.wake_checks != 2 ||
        result.panic_checks != 2 ||
        result.killzone_checks != 2 ||
        result.deterministic_replays != 1 ||
        result.canonical_roundtrips != 1)
        return fail_test(
            error, error_size,
            "encounter awareness acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static void setup_physical_movement_fixture(
    game_state *game, int x, int y)
{
    game_init(game);
    game->area_id = 0;
    game->player_x = x;
    game->player_y = y;
    game->mode = GAME_MODE_WORLD;
    game->steps = 0u;
    snap_player_position(game);
}

bool game_physical_movement_selftest(
    char *error, size_t error_size,
    chum_physical_movement_report *report)
{
    chum_physical_movement_report result = {0};
    game_state cardinal;
    game_state diagonal;
    game_state first;
    game_state second;
    game_state restored;
    uint8_t first_payload[GAME_SAVE_BYTES];
    uint8_t second_payload[GAME_SAVE_BYTES];
    int start_x;
    int start_y;
    int stopped_x;
    int update;
    int64_t cardinal_distance_squared;
    int64_t diagonal_distance_squared;

    result.update_hz = (int)CHUM_FIXED_UPDATE_HZ;
    result.cardinal_speed = CHUM_WORLD_MOVE_SPEED;
    result.diagonal_speed = CHUM_WORLD_DIAGONAL_SPEED;

    setup_physical_movement_fixture(&first, 10, 5);
    start_x = game_player_world_position_x(&first);
    if (!game_set_movement_input(&first, 1, 0, true) ||
        first.player_facing != GAME_PLAYER_RIGHT)
        return fail_test(
            error, error_size,
            "held movement did not update facing on the input edge");
    result.facing_checks++;
    for (update = 0; update < 8; ++update)
        game_update(&first);
    if (!game_set_movement_input(&first, 1, 0, false) ||
        game_player_world_position_x(&first) - start_x !=
            CHUM_WORLD_POSITION_SCALE ||
        first.player_x != 11 || first.player_offset_x != 0 ||
        first.player_y != 5 || first.player_offset_y != 0 ||
        first.steps != 1u || first.movement_held != 0)
        return fail_test(
            error, error_size,
            "held cardinal movement did not cross one cell continuously");
    result.held_input_checks += 2;
    result.cell_entry_checks++;

    setup_physical_movement_fixture(&first, 10, 5);
    start_x = game_player_world_position_x(&first);
    if (!game_set_movement_input(&first, -1, 0, true) ||
        !game_set_movement_input(&first, 1, 0, true) ||
        first.player_facing != GAME_PLAYER_RIGHT)
        return fail_test(
            error, error_size,
            "opposed input did not retain the most recent facing edge");
    game_update(&first);
    if (game_player_world_position_x(&first) != start_x)
        return fail_test(
            error, error_size,
            "opposite horizontal directions did not cancel");
    result.opposite_input_checks++;
    if (!game_set_movement_input(&first, 1, 0, false) ||
        first.player_facing != GAME_PLAYER_LEFT)
        return fail_test(
            error, error_size,
            "releasing an opposed direction did not restore facing");
    game_update(&first);
    if (game_player_world_position_x(&first) !=
        start_x - CHUM_WORLD_MOVE_SPEED)
        return fail_test(
            error, error_size,
            "remaining held direction did not resume movement");
    (void)game_set_movement_input(&first, -1, 0, false);
    result.opposite_input_checks++;
    result.facing_checks += 2;

    setup_physical_movement_fixture(&cardinal, 10, 5);
    setup_physical_movement_fixture(&diagonal, 10, 5);
    start_x = game_player_world_position_x(&cardinal);
    start_y = game_player_world_position_y(&cardinal);
    (void)game_set_movement_input(&cardinal, 1, 0, true);
    (void)game_set_movement_input(&diagonal, 1, 0, true);
    (void)game_set_movement_input(&diagonal, 0, 1, true);
    for (update = 0; update < 3; ++update) {
        game_update(&cardinal);
        game_update(&diagonal);
    }
    cardinal_distance_squared =
        (int64_t)(
            game_player_world_position_x(&cardinal) - start_x) *
        (int64_t)(
            game_player_world_position_x(&cardinal) - start_x);
    diagonal_distance_squared =
        (int64_t)(
            game_player_world_position_x(&diagonal) - start_x) *
        (int64_t)(
            game_player_world_position_x(&diagonal) - start_x) +
        (int64_t)(
            game_player_world_position_y(&diagonal) - start_y) *
        (int64_t)(
            game_player_world_position_y(&diagonal) - start_y);
    if (cardinal_distance_squared <= 0 ||
        absolute_int(
            (int)(cardinal_distance_squared -
                  diagonal_distance_squared)) >
            CHUM_WORLD_MOVE_SPEED)
        return fail_test(
            error, error_size,
            "fixed-point diagonal movement is not speed-normalized");
    result.held_input_checks += 3;

    setup_physical_movement_fixture(&first, 18, 1);
    start_x = game_player_world_position_x(&first);
    (void)game_set_movement_input(&first, 1, 0, true);
    for (update = 0; update < 16; ++update)
        game_update(&first);
    stopped_x = game_player_world_position_x(&first);
    if (first.player_x != 18 || stopped_x <= start_x ||
        stopped_x + CHUM_WORLD_FOOTPRINT_HALF_WIDTH >
            19 * CHUM_WORLD_POSITION_SCALE)
        return fail_test(
            error, error_size,
            "feet-based footprint crossed solid world terrain");
    result.footprint_checks++;

    setup_physical_movement_fixture(&first, 18, 1);
    start_x = game_player_world_position_x(&first);
    start_y = game_player_world_position_y(&first);
    (void)game_set_movement_input(&first, 1, 0, true);
    (void)game_set_movement_input(&first, 0, 1, true);
    for (update = 0; update < 6; ++update)
        game_update(&first);
    if (first.player_x != 18 || first.player_y != 2 ||
        game_player_world_position_x(&first) <= start_x ||
        game_player_world_position_y(&first) - start_y !=
            CHUM_WORLD_DIAGONAL_SPEED * 6)
        return fail_test(
            error, error_size,
            "footprint collision did not slide along the open axis");
    result.footprint_checks++;

    setup_physical_movement_fixture(&first, 2, 3);
    first.player_offset_x = 448;
    start_x = game_player_world_position_x(&first);
    start_y = game_player_world_position_y(&first);
    (void)game_set_movement_input(&first, 1, 0, true);
    game_update(&first);
    (void)game_set_movement_input(&first, 1, 0, false);
    if (game_player_world_position_x(&first) - start_x !=
            CHUM_WORLD_MOVE_SPEED / 2 ||
        game_player_world_position_y(&first) != start_y)
        return fail_test(
            error, error_size,
            "blocked full step did not use the half-step fallback");
    result.footprint_checks++;

    setup_physical_movement_fixture(&first, 2, 3);
    first.player_offset_x = 704;
    first.player_offset_y = 964;
    start_x = game_player_world_position_x(&first);
    start_y = game_player_world_position_y(&first);
    (void)game_set_movement_input(&first, 1, 0, true);
    game_update(&first);
    (void)game_set_movement_input(&first, 1, 0, false);
    if (game_player_world_position_x(&first) != start_x ||
        game_player_world_position_y(&first) - start_y !=
            CHUM_WORLD_MOVE_SPEED)
        return fail_test(
            error, error_size,
            "single-direction corner probe did not nudge around the wall");
    result.footprint_checks++;

    setup_physical_movement_fixture(&first, 3, 1);
    start_x =
        4 * CHUM_WORLD_POSITION_SCALE +
        CHUM_WORLD_POSITION_SCALE / 2 -
        CHUM_WORLD_FOOTPRINT_HALF_WIDTH * 2;
    start_y =
        CHUM_WORLD_POSITION_SCALE +
        CHUM_WORLD_POSITION_SCALE / 2 +
        CHUM_WORLD_CONTACT_FOOT_OFFSET_Y -
        CHUM_WORLD_ACTOR_FOOT_OFFSET_Y;
    if (!world_footprint_open(&first, start_x, start_y) ||
        world_footprint_open(&first, start_x + 1, start_y))
        return fail_test(
            error, error_size,
            "world contact did not expose the shared feet-box boundary");
    result.footprint_checks++;

    setup_physical_movement_fixture(&first, 10, 5);
    setup_physical_movement_fixture(&second, 10, 5);
    (void)game_set_movement_input(&first, 1, 0, true);
    (void)game_set_movement_input(&first, 0, 1, true);
    (void)game_set_movement_input(&second, 1, 0, true);
    (void)game_set_movement_input(&second, 0, 1, true);
    for (update = 0; update < 12; ++update) {
        game_update(&first);
        game_update(&second);
    }
    if (first.player_x != second.player_x ||
        first.player_y != second.player_y ||
        first.player_offset_x != second.player_offset_x ||
        first.player_offset_y != second.player_offset_y ||
        first.player_facing != second.player_facing ||
        first.steps != second.steps ||
        first.tick != second.tick ||
        game_save_encode(&first, first_payload) != GAME_SAVE_BYTES ||
        game_save_encode(&second, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "paired held-movement replay diverged");
    result.deterministic_pairs++;

    if (!game_save_decode(
            &restored, first_payload, sizeof first_payload) ||
        restored.player_x != first.player_x ||
        restored.player_y != first.player_y ||
        restored.player_offset_x != first.player_offset_x ||
        restored.player_offset_y != first.player_offset_y ||
        restored.player_facing != first.player_facing ||
        restored.movement_held != 0 ||
        game_save_encode(
            &restored, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "continuous position did not round-trip canonically");
    result.canonical_roundtrips++;

    put_u32(first_payload + 4u, GAME_V15_VERSION);
    (void)memset(
        first_payload + GAME_V15_STATE_BYTES, 0,
        GAME_SAVE_BYTES - GAME_V15_STATE_BYTES);
    if (!game_save_decode(
            &restored, first_payload, sizeof first_payload) ||
        restored.player_offset_x != 0 ||
        restored.player_offset_y != 0 ||
        restored.player_facing != GAME_PLAYER_DOWN ||
        restored.movement_held != 0)
        return fail_test(
            error, error_size,
            "version-15 position migration did not normalize to cell center");
    result.canonical_roundtrips++;

    if (result.update_hz != 30 ||
        result.cardinal_speed != 512 ||
        result.diagonal_speed != 362 ||
        result.held_input_checks != 5 ||
        result.opposite_input_checks != 2 ||
        result.facing_checks != 3 ||
        result.footprint_checks != 5 ||
        result.cell_entry_checks != 1 ||
        result.deterministic_pairs != 1 ||
        result.canonical_roundtrips != 2)
        return fail_test(
            error, error_size,
            "physical movement acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool setup_same_world_encounter_fixture(
    game_state *game, int x, int y, game_player_facing facing)
{
    if (!game) return false;
    game_init(game);
    game->area_id = 0;
    game->player_x = x;
    game->player_y = y;
    game->player_facing = facing;
    snap_player_position(game);
    return game_begin_encounter(game) == GAME_EVENT_ENCOUNTER &&
           game->mode == GAME_MODE_ENCOUNTER;
}

bool adjacent_encounter_cell(
    const game_state *game, int x, int y,
    int ignored_crew, int ignored_enemy,
    int *next_x, int *next_y)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {-1, 0}, {0, -1}
    };
    int direction;
    if (!game || !next_x || !next_y) return false;
    for (direction = 0; direction < 4; ++direction) {
        int candidate_x = x + directions[direction][0];
        int candidate_y = y + directions[direction][1];
        if (!battle_tile_open(game, candidate_x, candidate_y) ||
            battle_occupied(
                game, candidate_x, candidate_y,
                ignored_crew, ignored_enemy))
            continue;
        *next_x = candidate_x;
        *next_y = candidate_y;
        return true;
    }
    return false;
}

bool game_same_world_encounter_selftest(
    char *error, size_t error_size,
    chum_same_world_encounter_report *report)
{
    chum_same_world_encounter_report result = {0};
    game_state first;
    game_state second;
    game_state restored;
    game_state semantics;
    uint8_t first_payload[GAME_SAVE_BYTES];
    uint8_t second_payload[GAME_SAVE_BYTES];
    int active;
    int companion;
    int next_x;
    int next_y;
    int start_x;
    int start_y;
    int stopped_x;
    int before_offset;
    int after_offset;
    int update;
    int area_id;
    bool found_door = false;

    result.update_hz = (int)CHUM_FIXED_UPDATE_HZ;
    result.columns = CHUM_ENCOUNTER_COLUMNS;
    result.rows = CHUM_ENCOUNTER_ROWS;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT))
        return fail_test(
            error, error_size,
            "authored-world encounter fixture did not start");
    active = first.active_crew;
    start_x = game_player_world_position_x(&first);
    start_y = game_player_world_position_y(&first);
    if (game_crew_encounter_position_x(&first, active) != start_x ||
        game_crew_encounter_position_y(&first, active) != start_y ||
        first.crew[active].battle_x != first.player_x ||
        first.crew[active].battle_y != first.player_y)
        return fail_test(
            error, error_size,
            "encounter origin did not preserve the world-space actor");
    result.origin_checks += 2;

    if (!game_set_movement_input(&first, 1, 0, true))
        return fail_test(
            error, error_size,
            "live encounter did not accept held movement");
    for (update = 0; update < 8; ++update)
        game_update(&first);
    if (!game_set_movement_input(&first, 1, 0, false) ||
        game_crew_encounter_position_x(&first, active) - start_x !=
            CHUM_WORLD_POSITION_SCALE ||
        game_crew_encounter_position_y(&first, active) != start_y ||
        first.crew[active].battle_x != 11 ||
        first.crew[active].battle_y != 5 ||
        first.encounter_crew_offset_x[active] != 0 ||
        first.action_points != CHUM_MAX_ACTION_POINTS - 1 ||
        first.player_x != first.crew[active].battle_x ||
        first.player_y != first.crew[active].battle_y ||
        first.movement_held != 0)
        return fail_test(
            error, error_size,
            "held encounter movement did not cross one authored cell");
    result.held_input_checks += 2;

    if (battle_tile(&first, 0, 0) != '#' ||
        battle_tile(&first, 14, 2) != 'h' ||
        battle_tile(&first, 7, 2) != 'c' ||
        battle_tile(&first, 9, 4) != 'o' ||
        battle_tile(&first, 13, 9) != 't' ||
        battle_tile(&first, 10, 5) != '.')
        return fail_test(
            error, error_size,
            "encounter semantics did not derive from authored world tiles");
    result.world_semantic_checks += 6;
    game_init(&semantics);
    for (area_id = 0; area_id < CHUM_AREA_COUNT && !found_door; ++area_id) {
        int x;
        int y;
        semantics.area_id = area_id;
        for (y = 0; y < GAME_WORLD_ROWS && !found_door; ++y)
            for (x = 0; x < GAME_WORLD_COLUMNS; ++x)
                if (game_content_area(area_id)->world[y][x] == 'D') {
                    if (battle_tile(&semantics, x, y) != 'd' ||
                        battle_tile_open(&semantics, x, y))
                        return fail_test(
                            error, error_size,
                            "authored restricted door lost encounter collision");
                    semantics.facility_door_open = 1;
                    if (!battle_tile_open(&semantics, x, y))
                        return fail_test(
                            error, error_size,
                            "opened authored door stayed blocked in encounter");
                    found_door = true;
                    break;
                }
    }
    if (!found_door)
        return fail_test(
            error, error_size,
            "encounter semantic replay found no authored door");
    result.world_semantic_checks += 2;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT))
        return fail_test(
            error, error_size,
            "encounter footprint fixture did not start");
    active = first.active_crew;
    set_crew_encounter_cell(&first, active, 18, 1, false);
    sync_player_to_active_encounter(&first);
    start_x = game_crew_encounter_position_x(&first, active);
    (void)game_set_movement_input(&first, 1, 0, true);
    for (update = 0; update < 16; ++update)
        game_update(&first);
    (void)game_set_movement_input(&first, 1, 0, false);
    stopped_x = game_crew_encounter_position_x(&first, active);
    if (first.mode != GAME_MODE_ENCOUNTER ||
        first.crew[active].battle_x != 18 ||
        stopped_x <= start_x ||
        stopped_x + CHUM_WORLD_FOOTPRINT_HALF_WIDTH >
            19 * CHUM_WORLD_POSITION_SCALE)
        return fail_test(
            error, error_size,
            "encounter footprint crossed authored solid terrain");
    result.footprint_checks++;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT))
        return fail_test(
            error, error_size,
            "encounter corner-nudge fixture did not start");
    active = first.active_crew;
    first.enemy_count = 0;
    set_crew_encounter_cell(&first, active, 2, 3, false);
    first.encounter_crew_offset_x[active] = 704;
    first.encounter_crew_offset_y[active] = 964;
    sync_player_to_active_encounter(&first);
    start_x = game_crew_encounter_position_x(&first, active);
    start_y = game_crew_encounter_position_y(&first, active);
    if (!encounter_footprint_open(
            &first, active, start_x, start_y) ||
        !game_set_movement_input(&first, 1, 0, true))
        return fail_test(
            error, error_size,
            "encounter corner-nudge fixture was not open");
    game_update(&first);
    (void)game_set_movement_input(&first, 1, 0, false);
    if (game_crew_encounter_position_x(&first, active) != start_x ||
        game_crew_encounter_position_y(&first, active) - start_y !=
            CHUM_WORLD_MOVE_SPEED)
        return fail_test(
            error, error_size,
            "encounter movement did not share the corner nudge fallback");
    result.footprint_checks++;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT))
        return fail_test(
            error, error_size,
            "encounter interpolation fixture did not start");
    active = first.active_crew;
    companion = (active + 1) % CHUM_CREW_COUNT;
    if (!adjacent_encounter_cell(
            &first,
            first.crew[companion].battle_x,
            first.crew[companion].battle_y,
            companion, -1, &next_x, &next_y))
        return fail_test(
            error, error_size,
            "companion interpolation found no adjacent authored cell");
    set_crew_encounter_cell(
        &first, companion, next_x, next_y, true);
    before_offset =
        absolute_int(first.encounter_crew_offset_x[companion]) +
        absolute_int(first.encounter_crew_offset_y[companion]);
    update_encounter_motion_offsets(&first);
    after_offset =
        absolute_int(first.encounter_crew_offset_x[companion]) +
        absolute_int(first.encounter_crew_offset_y[companion]);
    if (before_offset != CHUM_WORLD_POSITION_SCALE ||
        after_offset !=
            CHUM_WORLD_POSITION_SCALE - CHUM_WORLD_MOVE_SPEED)
        return fail_test(
            error, error_size,
            "companion cell move did not interpolate at actor scale");
    result.interpolation_checks++;
    if (!adjacent_encounter_cell(
            &first, first.enemies[0].x, first.enemies[0].y,
            -1, 0, &next_x, &next_y))
        return fail_test(
            error, error_size,
            "hostile interpolation found no adjacent authored cell");
    set_enemy_encounter_cell(&first, 0, next_x, next_y, true);
    before_offset =
        absolute_int(first.encounter_enemy_offset_x[0]) +
        absolute_int(first.encounter_enemy_offset_y[0]);
    update_encounter_motion_offsets(&first);
    after_offset =
        absolute_int(first.encounter_enemy_offset_x[0]) +
        absolute_int(first.encounter_enemy_offset_y[0]);
    if (before_offset != CHUM_WORLD_POSITION_SCALE ||
        after_offset !=
            CHUM_WORLD_POSITION_SCALE - CHUM_WORLD_MOVE_SPEED)
        return fail_test(
            error, error_size,
            "hostile cell move did not interpolate at actor scale");
    result.interpolation_checks++;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT) ||
        game_back(&first) != GAME_EVENT_CONFIRM ||
        first.mode != GAME_MODE_ENCOUNTER ||
        first.movement_held != 0)
        return fail_test(
            error, error_size,
            "Escape bypassed physical retreat away from an exit");
    result.retreat_checks++;

    first.enemy_count = 0;
    first.target_enemy = -1;
    first.action_points = CHUM_MAX_ACTION_POINTS;
    active = first.active_crew;
    set_crew_encounter_cell(&first, active, 17, 10, false);
    sync_player_to_active_encounter(&first);
    if (!game_set_movement_input(&first, 1, 0, true))
        return fail_test(
            error, error_size,
            "physical retreat did not accept held exit movement");
    for (update = 0;
         update < 8 && first.mode == GAME_MODE_ENCOUNTER;
         ++update)
        game_update(&first);
    if (first.mode != GAME_MODE_WORLD ||
        first.player_x != 18 || first.player_y != 10 ||
        first.movement_held != 0 ||
        game_player_world_position_x(&first) <
            18 * CHUM_WORLD_POSITION_SCALE)
        return fail_test(
            error, error_size,
            "reaching a visible authored exit did not retreat physically");
    result.retreat_checks++;
    result.continuity_checks++;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT))
        return fail_test(
            error, error_size,
            "encounter victory-continuity fixture did not start");
    active = first.active_crew;
    (void)game_set_movement_input(&first, 1, 0, true);
    for (update = 0; update < 3; ++update)
        game_update(&first);
    (void)game_set_movement_input(&first, 1, 0, false);
    start_x = game_crew_encounter_position_x(&first, active);
    start_y = game_crew_encounter_position_y(&first, active);
    for (update = 0; update < first.enemy_count; ++update)
        first.enemies[update].hp = 0;
    finish_encounter(&first);
    if (first.mode != GAME_MODE_WORLD ||
        game_player_world_position_x(&first) != start_x ||
        game_player_world_position_y(&first) != start_y)
        return fail_test(
            error, error_size,
            "encounter resolution teleported the active runner");
    result.continuity_checks++;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT) ||
        !setup_same_world_encounter_fixture(
            &second, 10, 5, GAME_PLAYER_RIGHT))
        return fail_test(
            error, error_size,
            "paired encounter replay fixtures did not start");
    (void)game_set_movement_input(&first, 1, 0, true);
    (void)game_set_movement_input(&first, 0, 1, true);
    (void)game_set_movement_input(&second, 1, 0, true);
    (void)game_set_movement_input(&second, 0, 1, true);
    for (update = 0; update < 3; ++update) {
        game_update(&first);
        game_update(&second);
    }
    (void)game_set_movement_input(&first, 1, 0, false);
    (void)game_set_movement_input(&first, 0, 1, false);
    (void)game_set_movement_input(&second, 1, 0, false);
    (void)game_set_movement_input(&second, 0, 1, false);
    if (game_crew_encounter_position_x(
            &first, first.active_crew) !=
            game_crew_encounter_position_x(
                &second, second.active_crew) ||
        game_crew_encounter_position_y(
            &first, first.active_crew) !=
            game_crew_encounter_position_y(
                &second, second.active_crew) ||
        first.action_points != second.action_points ||
        first.combat_cadence_ticks != second.combat_cadence_ticks ||
        game_save_encode(&first, first_payload) != GAME_SAVE_BYTES ||
        game_save_encode(&second, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "paired same-world encounter replay diverged");
    result.deterministic_pairs++;

    start_x = game_crew_encounter_position_x(
        &first, first.active_crew);
    start_y = game_crew_encounter_position_y(
        &first, first.active_crew);
    if (!game_save_decode(
            &restored, first_payload, sizeof first_payload) ||
        restored.mode != GAME_MODE_ENCOUNTER ||
        game_crew_encounter_position_x(
            &restored, restored.active_crew) != start_x ||
        game_crew_encounter_position_y(
            &restored, restored.active_crew) != start_y ||
        restored.movement_held != 0 ||
        game_save_encode(
            &restored, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "current encounter position did not round-trip canonically");
    result.canonical_roundtrips++;

    if (!setup_same_world_encounter_fixture(
            &first, 10, 5, GAME_PLAYER_RIGHT))
        return fail_test(
            error, error_size,
            "version-16 encounter migration fixture did not start");
    active = first.active_crew;
    clear_encounter_offsets(&first);
    first.player_x = 10;
    first.player_y = 5;
    first.player_offset_x = 777;
    first.player_offset_y = -333;
    first.crew[active].battle_x = 2;
    first.crew[active].battle_y = 3;
    companion = (active + 1) % CHUM_CREW_COUNT;
    first.crew[companion].battle_x = 1;
    first.crew[companion].battle_y = 4;
    companion = (active + 2) % CHUM_CREW_COUNT;
    first.crew[companion].battle_x = 3;
    first.crew[companion].battle_y = 4;
    first.enemies[0].x = 7;
    first.enemies[0].y = 2;
    if (first.enemy_count > 1) {
        first.enemies[1].x = 8;
        first.enemies[1].y = 4;
    }
    if (game_save_encode(&first, first_payload) != GAME_SAVE_BYTES)
        return fail_test(
            error, error_size,
            "version-16 encounter migration fixture did not encode");
    put_u32(first_payload + 4u, GAME_V16_VERSION);
    if (!game_save_decode(
            &restored, first_payload, sizeof first_payload) ||
        restored.mode != GAME_MODE_ENCOUNTER ||
        restored.crew[restored.active_crew].battle_x != 10 ||
        restored.crew[restored.active_crew].battle_y != 5 ||
        restored.encounter_crew_offset_x[restored.active_crew] != 777 ||
        restored.encounter_crew_offset_y[restored.active_crew] != -333 ||
        !battle_tile_open(
            &restored,
            restored.crew[restored.active_crew].battle_x,
            restored.crew[restored.active_crew].battle_y) ||
        game_save_encode(
            &restored, first_payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &second, first_payload, sizeof first_payload) ||
        game_save_encode(
            &second, second_payload) != GAME_SAVE_BYTES ||
        memcmp(first_payload, second_payload, GAME_SAVE_BYTES) != 0)
        return fail_test(
            error, error_size,
            "version-16 local encounter positions did not migrate canonically");
    result.migration_checks++;
    result.canonical_roundtrips++;

    if (result.update_hz != 30 ||
        result.columns != GAME_WORLD_COLUMNS ||
        result.rows != GAME_WORLD_ROWS ||
        result.origin_checks != 2 ||
        result.held_input_checks != 2 ||
        result.footprint_checks != 2 ||
        result.world_semantic_checks != 8 ||
        result.interpolation_checks != 2 ||
        result.retreat_checks != 2 ||
        result.continuity_checks != 2 ||
        result.migration_checks != 1 ||
        result.deterministic_pairs != 1 ||
        result.canonical_roundtrips != 2)
        return fail_test(
            error, error_size,
            "same-world encounter acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}
