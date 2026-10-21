/*
 * Scripted world routing helpers, contract world, and infiltration
 * selftests.
 */

#include "game_internal.h"

bool find_scripted_fire_solution(
    const game_state *game, int *crew_index, int *enemy_index)
{
    int crew_offset;
    if (!game || game->mode != GAME_MODE_ENCOUNTER)
        return false;
    for (crew_offset = 0;
         crew_offset < CHUM_CREW_COUNT; ++crew_offset) {
        int crew =
            (game->active_crew + crew_offset) % CHUM_CREW_COUNT;
        const chum_crew_member *member = &game->crew[crew];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        int enemy;
        if (!member_conscious(member) || !weapon ||
            member->weapon_ammo[member->weapon_id] <= 0)
            continue;
        for (enemy = 0; enemy < game->enemy_count; ++enemy) {
            if (!enemy_active(&game->enemies[enemy]) ||
                !target_in_weapon_range(
                    game, member, &game->enemies[enemy], 0))
                continue;
            if (crew_index) *crew_index = crew;
            if (enemy_index) *enemy_index = enemy;
            return true;
        }
    }
    return false;
}

bool resolve_scripted_encounter(game_state *game)
{
    int guard = 0;
    while (game->mode == GAME_MODE_ENCOUNTER && guard++ < 1000) {
        chum_crew_member *actor = &game->crew[game->active_crew];
        chum_enemy *enemy = NULL;
        const chum_equipment *weapon =
            game_content_equipment(actor->weapon_id);
        if (!enemies_alive(game)) {
            int objective_x = -1;
            int objective_y = -1;
            int x;
            int y;
            for (y = 0; y < CHUM_ENCOUNTER_ROWS; ++y)
                for (x = 0; x < CHUM_ENCOUNTER_COLUMNS; ++x)
                    if (battle_tile(game, x, y) == 'o') {
                        objective_x = x;
                        objective_y = y;
                    }
            if (objective_x < 0) return false;
            if (battle_distance(
                    actor->battle_x, actor->battle_y,
                    objective_x, objective_y) <= 1)
                (void)tactical_interact(game);
            else if (!move_active_toward_cell(
                         game, objective_x, objective_y, 1))
                return false;
            continue;
        }
        if (game->target_enemy < 0 ||
            game->target_enemy >= game->enemy_count ||
            !enemy_active(&game->enemies[game->target_enemy]))
            game->target_enemy =
                next_living_enemy(game, game->target_enemy);
        if (game->target_enemy < 0) return false;
        enemy = &game->enemies[game->target_enemy];
        if (weapon && game->action_points < weapon->action_cost) {
            clear_standard_attack(game);
            (void)game_tactical_action(game, CHUM_ACTION_COVER);
        } else if (actor->hp * 2 < actor->max_hp &&
            (actor->inventory[0] > 0 || actor->inventory[1] > 0 ||
             actor->inventory[2] > 0)) {
            (void)game_tactical_action(game, CHUM_ACTION_ITEM);
        } else if (weapon &&
                   actor->weapon_ammo[actor->weapon_id] <= 0 &&
                   actor->ammo[weapon->ammo_id] > 0) {
            (void)game_tactical_action(game, CHUM_ACTION_RELOAD);
        } else if (weapon &&
                   actor->weapon_ammo[actor->weapon_id] <= 0) {
            int owner;
            bool armed_crew = false;
            for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
                const chum_crew_member *candidate = &game->crew[owner];
                const chum_equipment *candidate_weapon =
                    game_content_equipment(candidate->weapon_id);
                if (!member_conscious(candidate) || !candidate_weapon ||
                    (candidate->weapon_ammo[candidate->weapon_id] <= 0 &&
                     candidate->ammo[candidate_weapon->ammo_id] <= 0))
                    continue;
                armed_crew = true;
                break;
            }
            if (armed_crew) {
                if (game_tactical_action(
                        game, CHUM_ACTION_SWITCH) == GAME_EVENT_NONE)
                    return false;
            } else if (game->mission_phase != 2) {
                if (escape_encounter(game) == GAME_EVENT_NONE)
                    return false;
            } else {
                return false;
            }
        } else if (!target_in_weapon_range(game, actor, enemy, 0)) {
            int solution_crew = -1;
            int solution_enemy = -1;
            if (find_scripted_fire_solution(
                    game, &solution_crew, &solution_enemy)) {
                game->target_enemy = solution_enemy;
                if (solution_crew != game->active_crew &&
                    game_tactical_action(
                        game, CHUM_ACTION_SWITCH) == GAME_EVENT_NONE)
                    return false;
            } else if (!move_active_toward_target(game)) {
                return false;
            }
        } else if (actor->edge > 0 && game->action_points >= 2 &&
                   (game->active_crew != CHUM_ROLE_STREET_SAMURAI ||
                    game->starter_archetype != CHUM_ARCHETYPE_IRON_JACKAL ||
                    actor->weapon_ammo[actor->weapon_id] >= 3)) {
            (void)game_tactical_action(game, CHUM_ACTION_ROLE);
        } else {
            if (game->standard_aim_actor < 0)
                (void)game_tactical_action(game, CHUM_ACTION_AIM);
            else
                (void)game_tactical_action(game, CHUM_ACTION_FIRE);
        }
    }
    if (game->mode == GAME_MODE_WORLD) return true;
    if (game->mode == GAME_MODE_CINEMATIC) {
        const chum_mission *mission =
            game_content_mission(game->mission_id);
        return mission &&
               mission->cinematic_trigger == CHUM_STORY_TRIGGER_ENCOUNTER &&
               game->cinematic_id == mission->cinematic_id;
    }
    return false;
}

bool route_world_to(game_state *game, char wanted)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    int route_guard;
    for (route_guard = 0; route_guard < 2000; ++route_guard) {
        int queue_x[GAME_WORLD_COLUMNS * GAME_WORLD_ROWS];
        int queue_y[GAME_WORLD_COLUMNS * GAME_WORLD_ROWS];
        int previous_x[GAME_WORLD_ROWS][GAME_WORLD_COLUMNS];
        int previous_y[GAME_WORLD_ROWS][GAME_WORLD_COLUMNS];
        bool visited[GAME_WORLD_ROWS][GAME_WORLD_COLUMNS] = {{false}};
        int head = 0;
        int tail = 0;
        int goal_x = -1;
        int goal_y = -1;
        int index;
        int previous_area;

        if (game->mode == GAME_MODE_ENCOUNTER) {
            if (!resolve_scripted_encounter(game)) return false;
            continue;
        }
        if (game->mode != GAME_MODE_WORLD) return false;
        if (world_tile(game, game->player_x, game->player_y) == wanted)
            return true;
        queue_x[tail] = game->player_x;
        queue_y[tail] = game->player_y;
        tail++;
        visited[game->player_y][game->player_x] = true;
        previous_x[game->player_y][game->player_x] = game->player_x;
        previous_y[game->player_y][game->player_x] = game->player_y;
        while (head < tail) {
            int x = queue_x[head];
            int y = queue_y[head];
            head++;
            if (world_tile(game, x, y) == wanted) {
                goal_x = x;
                goal_y = y;
                break;
            }
            for (index = 0; index < 4; ++index) {
                int next_x = x + directions[index][0];
                int next_y = y + directions[index][1];
                const chum_area_link *link;
                if (next_x < 0 || next_x >= GAME_WORLD_COLUMNS ||
                    next_y < 0 || next_y >= GAME_WORLD_ROWS ||
                    visited[next_y][next_x] ||
                    !tile_walkable(game, next_x, next_y))
                    continue;
                link = area_link_at(
                    current_area(game), next_x, next_y);
                if (link &&
                    world_tile(game, next_x, next_y) != wanted)
                    continue;
                visited[next_y][next_x] = true;
                previous_x[next_y][next_x] = x;
                previous_y[next_y][next_x] = y;
                queue_x[tail] = next_x;
                queue_y[tail] = next_y;
                tail++;
            }
        }
        if (goal_x < 0) return false;
        while (previous_x[goal_y][goal_x] != game->player_x ||
               previous_y[goal_y][goal_x] != game->player_y) {
            int next_x = previous_x[goal_y][goal_x];
            int next_y = previous_y[goal_y][goal_x];
            goal_x = next_x;
            goal_y = next_y;
        }
        previous_area = game->area_id;
        (void)game_move(game, goal_x - game->player_x,
                        goal_y - game->player_y);
        if ((game->mode == GAME_MODE_CINEMATIC ||
             game->mode == GAME_MODE_INTERLUDE) &&
            world_tile(game, game->player_x, game->player_y) == wanted)
            return true;
        if (game->mode == GAME_MODE_ENCOUNTER && wanted == 'J' &&
            (facility_battle(game) ||
             game->mission_phase == 2 ||
             game->generated_contract.state == CHUM_CONTRACT_ACTIVE) &&
            world_tile(game, game->player_x, game->player_y) == 'J')
            return true;
        if (game->area_id != previous_area)
            return wanted == '<' || wanted == '>';
    }
    return false;
}

static bool route_world_via_link(game_state *game, int destination_id)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    const chum_area *source;
    int source_id;
    int target_x = -1;
    int target_y = -1;
    int route_guard;
    size_t link_index;
    if (!game) return false;
    source = current_area(game);
    source_id = game->area_id;
    if (!source) return false;
    for (link_index = 0u;
         link_index < source->link_count; ++link_index) {
        if (source->links[link_index].destination_area != destination_id)
            continue;
        target_x = source->links[link_index].source_x;
        target_y = source->links[link_index].source_y;
        break;
    }
    if (target_x < 0) return false;
    for (route_guard = 0; route_guard < 2000; ++route_guard) {
        int queue_x[GAME_WORLD_COLUMNS * GAME_WORLD_ROWS];
        int queue_y[GAME_WORLD_COLUMNS * GAME_WORLD_ROWS];
        int previous_x[GAME_WORLD_ROWS][GAME_WORLD_COLUMNS];
        int previous_y[GAME_WORLD_ROWS][GAME_WORLD_COLUMNS];
        bool visited[GAME_WORLD_ROWS][GAME_WORLD_COLUMNS] = {{false}};
        int head = 0;
        int tail = 0;
        int goal_x = -1;
        int goal_y = -1;
        int direction_index;
        int previous_area;

        if (game->area_id == destination_id) return true;
        if (game->area_id != source_id) return false;
        if (game->mode == GAME_MODE_ENCOUNTER) {
            if (!resolve_scripted_encounter(game)) return false;
            continue;
        }
        if (game->mode != GAME_MODE_WORLD) return false;
        queue_x[tail] = game->player_x;
        queue_y[tail] = game->player_y;
        tail++;
        visited[game->player_y][game->player_x] = true;
        previous_x[game->player_y][game->player_x] = game->player_x;
        previous_y[game->player_y][game->player_x] = game->player_y;
        while (head < tail) {
            int x = queue_x[head];
            int y = queue_y[head];
            head++;
            if (x == target_x && y == target_y) {
                goal_x = x;
                goal_y = y;
                break;
            }
            for (direction_index = 0;
                 direction_index < 4; ++direction_index) {
                int next_x = x + directions[direction_index][0];
                int next_y = y + directions[direction_index][1];
                const chum_area_link *other_link;
                if (next_x < 0 || next_x >= GAME_WORLD_COLUMNS ||
                    next_y < 0 || next_y >= GAME_WORLD_ROWS ||
                    visited[next_y][next_x] ||
                    !tile_walkable(game, next_x, next_y))
                    continue;
                other_link = area_link_at(source, next_x, next_y);
                if (other_link &&
                    (next_x != target_x || next_y != target_y))
                    continue;
                visited[next_y][next_x] = true;
                previous_x[next_y][next_x] = x;
                previous_y[next_y][next_x] = y;
                queue_x[tail] = next_x;
                queue_y[tail] = next_y;
                tail++;
            }
        }
        if (goal_x < 0) return false;
        while (previous_x[goal_y][goal_x] != game->player_x ||
               previous_y[goal_y][goal_x] != game->player_y) {
            int next_x = previous_x[goal_y][goal_x];
            int next_y = previous_y[goal_y][goal_x];
            goal_x = next_x;
            goal_y = next_y;
        }
        previous_area = game->area_id;
        (void)game_move(
            game, goal_x - game->player_x,
            goal_y - game->player_y);
        if (game->area_id == destination_id) return true;
        if (game->area_id != previous_area) return false;
    }
    return false;
}

bool travel_to_area(game_state *game, int target_area)
{
    int guard = 0;
    if (!game || target_area < 0 ||
        target_area >= CHUM_DISTRICT_COUNT)
        return false;
    while (current_area(game) &&
           current_area(game)->kind != CHUM_AREA_EXTERIOR &&
           guard++ < CHUM_AREA_COUNT) {
        const chum_area *area = current_area(game);
        int parent_id = -1;
        size_t link_index;
        for (link_index = 0u;
             link_index < area->link_count; ++link_index) {
            const chum_area *candidate = game_content_area(
                area->links[link_index].destination_area);
            if (!candidate || candidate->district_id != area->district_id ||
                candidate->kind >= area->kind)
                continue;
            parent_id = area->links[link_index].destination_area;
            break;
        }
        if (parent_id < 0 ||
            !route_world_via_link(game, parent_id))
            return false;
    }
    while (game->area_id != target_area &&
           guard++ < CHUM_DISTRICT_COUNT) {
        int previous_area = game->area_id;
        char portal = target_area > game->area_id ? '>' : '<';
        if (!route_world_to(game, portal) ||
            game->area_id == previous_area)
            return false;
    }
    return game->area_id == target_area;
}

bool route_matrix_objective(game_state *game)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    int route_guard;
    for (route_guard = 0; route_guard < 200; ++route_guard) {
        int queue_x[CHUM_MATRIX_COLUMNS * CHUM_MATRIX_ROWS];
        int queue_y[CHUM_MATRIX_COLUMNS * CHUM_MATRIX_ROWS];
        int previous_x[CHUM_MATRIX_ROWS][CHUM_MATRIX_COLUMNS];
        int previous_y[CHUM_MATRIX_ROWS][CHUM_MATRIX_COLUMNS];
        bool visited[CHUM_MATRIX_ROWS][CHUM_MATRIX_COLUMNS] = {{false}};
        int head = 0;
        int tail = 0;
        int goal_x = -1;
        int goal_y = -1;
        int index;

        if (game->mode != GAME_MODE_MATRIX) return false;
        if (game_matrix_node(
                game, game->matrix_x, game->matrix_y) == 'O')
            return true;
        if (game->matrix_blocked && game->matrix_ice_hp > 0) {
            const chum_crew_member *operator =
                &game->crew[game->matrix_operator];
            if ((operator->active_program_mask &
                 program_bit(CHUM_PROGRAM_SPIKE)) != 0u &&
                operator->program_cooldown[CHUM_PROGRAM_SPIKE] == 0)
                (void)game_matrix_action(game, CHUM_PROGRAM_SPIKE);
            else
                matrix_turn(game);
            continue;
        }
        if (game->trace >= 65) {
            const chum_crew_member *operator =
                &game->crew[game->matrix_operator];
            if ((operator->active_program_mask &
                 program_bit(CHUM_PROGRAM_SLEAZE)) != 0u &&
                operator->program_cooldown[CHUM_PROGRAM_SLEAZE] == 0) {
                (void)game_matrix_action(game, CHUM_PROGRAM_SLEAZE);
                continue;
            }
        }
        queue_x[tail] = game->matrix_x;
        queue_y[tail] = game->matrix_y;
        tail++;
        visited[game->matrix_y][game->matrix_x] = true;
        previous_x[game->matrix_y][game->matrix_x] = game->matrix_x;
        previous_y[game->matrix_y][game->matrix_x] = game->matrix_y;
        while (head < tail) {
            int x = queue_x[head];
            int y = queue_y[head];
            head++;
            if (game_matrix_node(game, x, y) == 'O') {
                goal_x = x;
                goal_y = y;
                break;
            }
            for (index = 0; index < 4; ++index) {
                int next_x = x + directions[index][0];
                int next_y = y + directions[index][1];
                if (next_x < 0 || next_x >= CHUM_MATRIX_COLUMNS ||
                    next_y < 0 || next_y >= CHUM_MATRIX_ROWS ||
                    visited[next_y][next_x] ||
                    !matrix_open(game, next_x, next_y))
                    continue;
                visited[next_y][next_x] = true;
                previous_x[next_y][next_x] = x;
                previous_y[next_y][next_x] = y;
                queue_x[tail] = next_x;
                queue_y[tail] = next_y;
                tail++;
            }
        }
        if (goal_x < 0) return false;
        while (previous_x[goal_y][goal_x] != game->matrix_x ||
               previous_y[goal_y][goal_x] != game->matrix_y) {
            int next_x = previous_x[goal_y][goal_x];
            int next_y = previous_y[goal_y][goal_x];
            goal_x = next_x;
            goal_y = next_y;
        }
        (void)game_move(game, goal_x - game->matrix_x,
                        goal_y - game->matrix_y);
    }
    return false;
}

bool complete_matrix_objective_script(game_state *game)
{
    static const chum_program support[] = {
        CHUM_PROGRAM_SPIKE, CHUM_PROGRAM_SLEAZE,
        CHUM_PROGRAM_AEGIS, CHUM_PROGRAM_PROBE
    };
    const chum_matrix_objective *objective;
    chum_crew_member *operator;
    const chum_cyberdeck *deck;
    chum_program required;
    uint32_t active;
    int memory;
    int index;
    int guard;
    if (!game || game->mode != GAME_MODE_MATRIX ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return false;
    objective = game_content_matrix_objective(game->matrix_objective_id);
    operator = &game->crew[game->matrix_operator];
    deck = game_content_cyberdeck(operator->deck_id);
    if (!objective || !deck) return false;
    required = (chum_program)objective->required_effect;
    if ((operator->program_library_mask & program_bit((int)required)) == 0u)
        return false;

    active = program_bit((int)required);
    memory = game_content_program((int)required)->size;
    for (index = 0;
         index < (int)(sizeof support / sizeof support[0]); ++index) {
        const chum_program_record *program =
            game_content_program((int)support[index]);
        uint32_t bit = program_bit((int)support[index]);
        if ((operator->program_library_mask & bit) == 0u ||
            (active & bit) != 0u || !program ||
            program->minimum_tier > deck->tier ||
            memory + program->size > deck->memory)
            continue;
        active |= bit;
        memory += program->size;
    }
    operator->active_program_mask = active;
    (void)memset(operator->program_cooldown, 0,
                 sizeof operator->program_cooldown);
    game->matrix_program = required;
    if (!route_matrix_objective(game)) return false;

    for (guard = 0; guard < 40 && game->mode == GAME_MODE_MATRIX; ++guard) {
        if (game->matrix_ice_hp > 0) {
            if ((active & program_bit(CHUM_PROGRAM_SPIKE)) != 0u &&
                operator->program_cooldown[CHUM_PROGRAM_SPIKE] == 0 &&
                game->matrix_ap > 0)
                (void)game_matrix_action(game, CHUM_PROGRAM_SPIKE);
            else
                matrix_turn(game);
            continue;
        }
        if (game->trace >= 65 &&
            (active & program_bit(CHUM_PROGRAM_SLEAZE)) != 0u &&
            operator->program_cooldown[CHUM_PROGRAM_SLEAZE] == 0 &&
            game->matrix_ap > 0) {
            if (game_matrix_action(game, CHUM_PROGRAM_SLEAZE) ==
                GAME_EVENT_MATRIX_SUCCESS)
                return true;
            continue;
        }
        if (operator->program_cooldown[(int)required] > 0 ||
            game->matrix_ap <= 0) {
            matrix_turn(game);
            continue;
        }
        if (game_matrix_action(game, required) == GAME_EVENT_MATRIX_SUCCESS)
            return true;
    }
    return false;
}

static bool fail_contract_world_test(char *error, size_t error_size,
                                     int template_id, const char *step,
                                     const game_state *game)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size,
            "world contract template=%d failed at %s "
            "(mode=%d area=%d state=%d objectives=%02x/%02x): %.40s",
            template_id, step, game ? (int)game->mode : -1,
            game ? game->area_id : -1,
            game ? (int)game->generated_contract.state : -1,
            game ? (unsigned int)game->generated_contract.completed_mask : 0u,
            game ? (unsigned int)game->generated_contract.objective_mask : 0u,
            game ? game->message : "missing game");
    return false;
}

static bool run_contract_world_template(
    int expected_template, uint32_t seed,
    char *error, size_t error_size)
{
    game_state game;
    game_state restored;
    chum_contract contract;
    uint8_t payload[GAME_SAVE_BYTES];
    int expected_family =
        expected_template / CHUM_RUN_TEMPLATE_VARIANTS;
    int target_area;
    int adjacent_area;
    int crew;
    game_init(&game);
    game.contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    game.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    for (crew = 0; crew < CHUM_CREW_COUNT; ++crew) {
        game.crew[crew].hp = game.crew[crew].max_hp;
        game.crew[crew].stun = 0;
    }
    if (!game_contract_generate(&game, seed) ||
        (int)game.generated_contract.family != expected_family ||
        game_contract_template_index(&game.generated_contract) !=
            expected_template)
        return fail_contract_world_test(
            error, error_size, expected_template, "generation", &game);
    if (game_contract_negotiate(&game, false) == GAME_EVENT_NONE ||
        game_contract_accept(&game) == GAME_EVENT_NONE ||
        game_contract_activate(&game) == GAME_EVENT_NONE)
        return fail_contract_world_test(
            error, error_size, expected_template, "activation", &game);
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        game_contract_template_index(&restored.generated_contract) !=
            expected_template)
        return fail_contract_world_test(
            error, error_size, expected_template,
            "canonical template round trip", &game);
    game = restored;
    contract = game.generated_contract;
    target_area = contract.target_area;
    if (!travel_to_area(&game, target_area))
        return fail_contract_world_test(
            error, error_size, expected_template, "travel", &game);
    if ((contract.objective_mask & CHUM_OBJECTIVE_MATRIX) != 0u) {
        if (!route_world_to(&game, 'T') ||
            game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
            !complete_matrix_objective_script(&game))
            return fail_contract_world_test(
                error, error_size, expected_template, "matrix", &game);
    } else {
        if (!route_world_to(&game, 'J'))
            return fail_contract_world_test(
                error, error_size, expected_template, "objective", &game);
        if (game.mode == GAME_MODE_ENCOUNTER &&
            !resolve_scripted_encounter(&game))
            return fail_contract_world_test(
                error, error_size, expected_template, "encounter", &game);
    }
    if ((contract.objective_mask & CHUM_OBJECTIVE_EXTRACT) != 0u) {
        adjacent_area =
            target_area +
            (target_area + 1 < CHUM_DISTRICT_COUNT ? 1 : -1);
        if (!travel_to_area(&game, adjacent_area))
            return fail_contract_world_test(
                error, error_size, expected_template, "extraction", &game);
    }
    if (game.generated_contract.state != CHUM_CONTRACT_SUCCESS)
        return fail_contract_world_test(
            error, error_size, expected_template, "resolution", &game);
    if (game_open_terminal(&game) == GAME_EVENT_NONE ||
        game_terminal_move(&game, 0, 1) == GAME_EVENT_NONE ||
        game_terminal_action(&game) == GAME_EVENT_NONE ||
        game.generated_contract.state != CHUM_CONTRACT_SETTLED ||
        game.contract_history_count != 1 ||
        (int)game.contract_history[0].family != expected_family ||
        game_contract_template_index(&game.contract_history[0]) !=
            expected_template ||
        game.contract_history[0].settled_reward <= 0)
        return fail_contract_world_test(
            error, error_size, expected_template, "terminal settlement",
            &game);
    return game_validate(&game, error, error_size);
}

bool game_contract_world_selftest(char *error, size_t error_size)
{
    enum { CONTRACT_TEMPLATE_SEED_ATTEMPTS = 64 };
    char candidate_error[160] = {0};
    int expected_template;
    for (expected_template = 0;
         expected_template < CHUM_RUN_TEMPLATE_COUNT; ++expected_template) {
        int expected_family =
            expected_template / CHUM_RUN_TEMPLATE_VARIANTS;
        int expected_variant =
            expected_template % CHUM_RUN_TEMPLATE_VARIANTS;
        int attempt;
        for (attempt = 0;
             attempt < CONTRACT_TEMPLATE_SEED_ATTEMPTS; ++attempt) {
            uint32_t seed =
                (uint32_t)expected_family +
                (uint32_t)CHUM_RUN_FAMILY_COUNT *
                    (uint32_t)(expected_variant +
                               CHUM_RUN_TEMPLATE_VARIANTS) +
                (uint32_t)attempt *
                    (uint32_t)CHUM_RUN_TEMPLATE_COUNT;
            if (run_contract_world_template(
                    expected_template, seed,
                    candidate_error, sizeof candidate_error))
                break;
        }
        if (attempt == CONTRACT_TEMPLATE_SEED_ATTEMPTS)
            return fail_test(
                error, error_size,
                candidate_error[0] != '\0' ?
                    candidate_error :
                    "run template has no playable seed");
    }
    if (error && error_size) error[0] = '\0';
    return true;
}

bool place_world_adjacent_to(game_state *game, char wanted,
                                    int *move_x, int *move_y)
{
    static const int directions[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };
    int target_x;
    int target_y;
    int index;
    if (!find_world_tile(game, wanted, &target_x, &target_y))
        return false;
    for (index = 0; index < 4; ++index) {
        int x = target_x + directions[index][0];
        int y = target_y + directions[index][1];
        if (!tile_walkable(game, x, y)) continue;
        game->player_x = x;
        game->player_y = y;
        if (move_x) *move_x = target_x - x;
        if (move_y) *move_y = target_y - y;
        return true;
    }
    return false;
}

bool setup_site_kit_fixture(
    game_state *game, int mission_id, int *move_x, int *move_y)
{
    const chum_mission *mission;
    const chum_site_kit *site_kit;
    int index;
    if (!game) return false;
    mission = game_content_mission(mission_id);
    site_kit = game_content_site_kit(mission_id);
    if (!mission || !site_kit || site_kit->mission_id != mission_id)
        return false;
    game_init(game);
    game->map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    game->mission_stage = mission_id;
    game->mission_id = mission_id;
    game->mission_phase = 1;
    game->area_id = mission->target_area;
    if (!game_contract_begin_story(game, game->mission_id))
        return false;
    prepare_facility(game, game->area_id);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        game->crew[index].hp = game->crew[index].max_hp;
        game->crew[index].stun = 0;
        game->crew[index].runner_state = CHUM_RUNNER_ACTIVE;
        game->crew[index].recovery_runs = 0;
    }
    return place_world_adjacent_to(game, 'J', move_x, move_y);
}

bool setup_infiltration_fixture(
    game_state *game, int *move_x, int *move_y)
{
    return setup_site_kit_fixture(
        game, CHUM_FACILITY_BATTLEFIELD, move_x, move_y);
}

bool find_matrix_objective(const game_state *game,
                                  int *objective_x, int *objective_y)
{
    int x;
    int y;
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y)
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x)
            if (game_matrix_node(game, x, y) == 'O') {
                if (objective_x) *objective_x = x;
                if (objective_y) *objective_y = y;
                return true;
            }
    return false;
}

bool place_active_near_encounter_feature(
    game_state *game, char feature, int *feature_x, int *feature_y)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {-1, 0}, {0, -1}
    };
    int active;
    int x;
    int y;
    int direction;
    if (!game || game->mode != GAME_MODE_ENCOUNTER)
        return false;
    active = game->active_crew;
    if (active < 0 || active >= CHUM_CREW_COUNT ||
        !member_conscious(&game->crew[active]))
        return false;
    for (y = 0; y < CHUM_ENCOUNTER_ROWS; ++y) {
        for (x = 0; x < CHUM_ENCOUNTER_COLUMNS; ++x) {
            if (battle_tile(game, x, y) != feature)
                continue;
            for (direction = 0; direction < 4; ++direction) {
                int candidate_x = x + directions[direction][0];
                int candidate_y = y + directions[direction][1];
                if (!battle_tile_open(
                        game, candidate_x, candidate_y) ||
                    battle_occupied(
                        game, candidate_x, candidate_y,
                        active, -1))
                    continue;
                set_crew_encounter_cell(
                    game, active, candidate_x, candidate_y, false);
                if (feature_x) *feature_x = x;
                if (feature_y) *feature_y = y;
                return true;
            }
        }
    }
    return false;
}

bool game_infiltration_selftest(char *error, size_t error_size)
{
    game_state game;
    game_state restored;
    game_state hold;
    game_state follow;
    game_state aggressive;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    chum_shot_preview near_shot;
    chum_shot_preview far_shot;
    const chum_equipment *weapon;
    int move_x;
    int move_y;
    int objective_x;
    int objective_y;
    int hp_before;
    int ammo_before;
    int credits_before;
    int low_security;
    int medium_security;
    int high_security;
    int seed;
    bool archetypes_seen[CHUM_ENEMY_ARCHETYPE_COUNT] = {false};
    uint32_t roles_seen = 0u;
    uint32_t tactics_seen = 0u;

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_toggle_stealth(&game) == GAME_EVENT_NONE ||
        game_move(&game, move_x, move_y) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD ||
        game.facility_route != CHUM_FACILITY_UNNOTICED ||
        !game.facility_objective_secured ||
        game.facility_alert != CHUM_ALERT_UNAWARE ||
        game.mission_phase != 4 || !game.extraction_ready)
        return fail_test(
            error, error_size,
            "unnoticed facility route did not secure the objective");

    if (!setup_site_kit_fixture(&game, 4, &move_x, &move_y))
        return fail_test(
            error, error_size,
            "ordered story extraction fixture failed");
    game.dialogue_flags |= UINT32_C(1) << 4;
    record_dialogue_choice(&game, 4, 0);
    game_contract_story_objective(
        &game,
        CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_PROTECT,
        CHUM_OUTCOME_QUIET);
    game.mission_phase = 4;
    game.extraction_ready = 1;
    credits_before = game.credits;
    if (area_extraction_action(&game) != GAME_EVENT_CONFIRM ||
        game.credits != credits_before || game.mission_stage != 4 ||
        game.mission_id != 4 ||
        game.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        game.story_contract.completed_mask !=
            (CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_PROTECT) ||
        game_story_goal_status(&game, 4, 2) != CHUM_GOAL_STARTED ||
        game_story_goal_status(&game, 4, 3) != CHUM_GOAL_HIDDEN ||
        game_story_goal_status(&game, 4, 4) != CHUM_GOAL_HIDDEN)
        return fail_test(
            error, error_size,
            "story extraction bypassed an unresolved predecessor");
    game_contract_story_objective(
        &game, CHUM_OBJECTIVE_COMBAT, CHUM_OUTCOME_QUIET);
    if (area_extraction_action(&game) != GAME_EVENT_REWARD ||
        game.mission_stage != 5 || game.mission_id != -1 ||
        game.story_contract.state != CHUM_CONTRACT_SETTLED ||
        (game.mission_flags & (UINT32_C(1) << 4)) == 0u ||
        game_story_goal_status(&game, 4, 4) != CHUM_GOAL_SUCCESS)
        return fail_test(
            error, error_size,
            "completed story chain did not settle at extraction");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y))
        return fail_test(error, error_size, "negotiation fixture failed");
    game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 8;
    game.crew[0].skills[CHUM_SKILL_SOCIAL] = 8;
    if (game_facility_negotiate(&game) == GAME_EVENT_NONE ||
        !game.facility_clearance ||
        game_move(&game, move_x, move_y) == GAME_EVENT_NONE ||
        game.facility_route != CHUM_FACILITY_NEGOTIATED ||
        !game.facility_objective_secured)
        return fail_test(
            error, error_size,
            "negotiated facility route did not preserve clearance");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        !find_world_tile(&game, 'T', &game.player_x, &game.player_y) ||
        game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        !find_matrix_objective(&game, &objective_x, &objective_y))
        return fail_test(error, error_size, "matrix-assisted fixture failed");
    game.matrix_x = objective_x;
    game.matrix_y = objective_y;
    if (!complete_matrix_objective_script(&game) ||
        game.mode != GAME_MODE_WORLD || !game.sensors_disabled ||
        !game.facility_door_open ||
        !place_world_adjacent_to(&game, 'J', &move_x, &move_y) ||
        game_move(&game, move_x, move_y) == GAME_EVENT_NONE ||
        game.facility_route != CHUM_FACILITY_MATRIX_ASSISTED ||
        !game.facility_objective_secured)
        return fail_test(
            error, error_size,
            "Matrix objective did not create a physical facility route");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER ||
        game.mode != GAME_MODE_ENCOUNTER ||
        game.encounter_origin != CHUM_ENCOUNTER_WORLD ||
        game.facility_alert < CHUM_ALERT_ALARMED ||
        (game.consequence_flags &
         CHUM_CONSEQUENCE_ALARM_HISTORY) == 0u ||
        game.reinforcement_timer <= 0)
        return fail_test(
            error, error_size,
            "tactical facility route did not raise a coherent alarm");
    game.active_crew = 0;
    game.target_enemy = 0;
    game.crew[0].battle_x = 1;
    game.crew[0].battle_y = 1;
    game.enemies[0].x = 3;
    game.enemies[0].y = 1;
    weapon = game_content_equipment(game.crew[0].weapon_id);
    if (!weapon ||
        !game_standard_attack_preview(&game, 0, 0, &near_shot) ||
        near_shot.optimal_range != weapon->optimal_range ||
        near_shot.action_cost != weapon->action_cost ||
        near_shot.noise != weapon->noise)
        return fail_test(
            error, error_size,
            "weapon forecast omitted range, rate, or noise");
    game.enemies[0].x = 6;
    game.enemies[0].armor += 5;
    if (!game_standard_attack_preview(&game, 0, 0, &far_shot) ||
        far_shot.range_modifier >= near_shot.range_modifier ||
        far_shot.damage_min >= near_shot.damage_min)
        return fail_test(
            error, error_size,
            "range bands and armor did not change the shot forecast");
    game.action_points = 3;
    hp_before = game.enemies[0].hp;
    if (game_tactical_action(&game, CHUM_ACTION_MELEE) !=
            GAME_EVENT_MELEE ||
        game.enemies[0].hp != hp_before ||
        game.standard_attack_ticks != CHUM_STANDARD_ATTACK_TICKS ||
        !game_standard_attack_melee_target(&game, NULL))
        return fail_test(
            error, error_size,
            "out-of-range pistol-butt input did not animate harmlessly");
    game_standard_attack_cancel(&game);
    game.enemies[0].x = 2;
    game.enemies[0].y = 1;
    game.enemies[0].armor = 2;
    game.action_points = 3;
    hp_before = game.enemies[0].hp;
    if (game_tactical_action(&game, CHUM_ACTION_MELEE) !=
            GAME_EVENT_MELEE_HIT ||
        game.enemies[0].hp >= hp_before ||
        game.standard_attack_ticks != CHUM_STANDARD_ATTACK_TICKS ||
        !game_standard_attack_melee_target(&game, NULL))
        return fail_test(
            error, error_size,
            "pistol butt did not create an adjacent positioning choice");
    game.action_points = 3;
    game.target_enemy = 0;
    game.enemies[0].morale = 1;
    if (game_tactical_action(&game, CHUM_ACTION_NONLETHAL) ==
            GAME_EVENT_NONE ||
        !game.enemies[0].surrendered ||
        game.captured_hostiles != 1)
        return fail_test(
            error, error_size,
            "nonlethal restraint did not produce a captured hostile");
    if (!damage_enemy(&game, 1, 999, true) ||
        game.mode != GAME_MODE_ENCOUNTER || game.target_enemy != -1)
        return fail_test(
            error, error_size,
            "neutralized facility did not preserve objective interaction");
    if (!place_active_near_encounter_feature(
            &game, 'o', NULL, NULL) ||
        game_tactical_action(&game, CHUM_ACTION_INTERACT) ==
            GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD ||
        game.facility_route != CHUM_FACILITY_TACTICAL ||
        !game.facility_objective_secured)
        return fail_test(
            error, error_size,
            "objective-zone interaction did not finish the tactical route");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "feature fixture failed");
    game.area_id = 3;
    game.facility_area = 3;
    if (!place_active_near_encounter_feature(
            &game, 'h', &objective_x, &objective_y))
        return fail_test(
            error, error_size,
            "authored battlefield hazard fixture was unreachable");
    hp_before = game.crew[game.active_crew].hp;
    if (game_move(
            &game,
            objective_x - game.crew[game.active_crew].battle_x,
            objective_y - game.crew[game.active_crew].battle_y) ==
            GAME_EVENT_NONE ||
        game.crew[game.active_crew].hp != hp_before - 8 ||
        game.crew[game.active_crew].status != CHUM_STATUS_BURNING)
        return fail_test(
            error, error_size,
            "battlefield hazard did not apply visible persistent damage");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER ||
        !place_active_near_encounter_feature(
            &game, 't', NULL, NULL))
        return fail_test(
            error, error_size,
            "failed tactical-terminal fixture was unreachable");
    game.consequence_flags &= ~CHUM_CONSEQUENCE_ALARM_HISTORY;
    game.facility_alert = CHUM_ALERT_SUSPICIOUS;
    game.facility_awareness = CHUM_AWARENESS_SUSPICIOUS;
    game.crew[game.active_crew].attributes[CHUM_ATTRIBUTE_REFLEX] = 1;
    game.crew[game.active_crew].skills[CHUM_SKILL_SECURITY] = 0;
    sync_member_derived(&game.crew[game.active_crew], false);
    game.action_points = 3;
    if (game_tactical_action(&game, CHUM_ACTION_INTERACT) ==
            GAME_EVENT_NONE ||
        game.facility_alert < CHUM_ALERT_ALARMED ||
        (game.consequence_flags &
         CHUM_CONSEQUENCE_ALARM_HISTORY) == 0u)
        return fail_test(
            error, error_size,
            "failed tactical terminal did not persist alarm history");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER ||
        !place_active_near_encounter_feature(
            &game, 't', NULL, NULL))
        return fail_test(
            error, error_size,
            "authored tactical-terminal fixture was unreachable");
    game.crew[game.active_crew].attributes[CHUM_ATTRIBUTE_REFLEX] = 8;
    game.crew[game.active_crew].skills[CHUM_SKILL_SECURITY] = 8;
    game.action_points = 3;
    if (game_tactical_action(&game, CHUM_ACTION_INTERACT) ==
            GAME_EVENT_NONE ||
        !game.sensors_disabled || !game.facility_door_open ||
        game.reinforcement_timer != 0 ||
        !place_active_near_encounter_feature(
            &game, 'd', NULL, NULL))
        return fail_test(
            error, error_size,
            "tactical terminal did not control sensors, door, and response");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "area-effect fixture failed");
    game.active_crew = 0;
    game.crew[0].battle_x = 1;
    game.crew[0].battle_y = 1;
    game.enemies[0].x = 3;
    game.enemies[0].y = 1;
    game.enemies[1].x = 3;
    game.enemies[1].y = 2;
    game.target_enemy = 0;
    hp_before = game.enemies[1].hp;
    if (game_tactical_action(&game, CHUM_ACTION_ITEM) == GAME_EVENT_NONE ||
        game.enemies[1].hp >= hp_before ||
        game.facility_noise < 12)
        return fail_test(
            error, error_size,
            "area charge did not trade inventory and noise for blast coverage");

    if (!setup_infiltration_fixture(&hold, &move_x, &move_y) ||
        game_move(&hold, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "posture fixture failed");
    hold.active_crew = 0;
    hold.enemy_count = 1;
    hold.target_enemy = 0;
    hold.crew[0].battle_x = 1;
    hold.crew[0].battle_y = 1;
    hold.crew[1].battle_x = 1;
    hold.crew[1].battle_y = 5;
    hold.enemies[0].x = 4;
    hold.enemies[0].y = 5;
    hold.crew_posture[1] = CHUM_POSTURE_HOLD;
    hold.crew_posture[2] = CHUM_POSTURE_HOLD;
    follow = hold;
    aggressive = hold;
    follow.crew_posture[1] = CHUM_POSTURE_FOLLOW;
    aggressive.crew_posture[1] = CHUM_POSTURE_AGGRESSIVE;
    ammo_before =
        aggressive.crew[1].weapon_ammo[aggressive.crew[1].weapon_id];
    companion_posture_phase(
        &hold, hold.active_crew, hold.active_crew);
    companion_posture_phase(
        &follow, follow.active_crew, follow.active_crew);
    companion_posture_phase(
        &aggressive, aggressive.active_crew,
        aggressive.active_crew);
    if (hold.crew[1].overwatch != 1 ||
        follow.crew[1].battle_y >= 5 ||
        aggressive.crew[1].weapon_ammo[
            aggressive.crew[1].weapon_id] >= ammo_before)
        return fail_test(
            error, error_size,
            "hold, follow, and aggressive postures did not diverge");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "reinforcement fixture failed");
    game.enemy_disabled_turns = 1;
    game.reinforcement_timer = 1;
    game.crew_posture[1] = CHUM_POSTURE_HOLD;
    game.crew_posture[2] = CHUM_POSTURE_HOLD;
    enemy_turn(&game);
    if (game.enemy_count != 3 || game.reinforcement_waves != 1 ||
        game.enemies[2].archetype != 5)
        return fail_test(
            error, error_size,
            "alarm timer did not deploy an archetype-driven reinforcement");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_facility_negotiate(&game) != GAME_EVENT_ENCOUNTER ||
        game.encounter_origin != CHUM_ENCOUNTER_SOCIAL ||
        game.facility_alert < CHUM_ALERT_ALARMED)
        return fail_test(
            error, error_size,
            "failed social access did not transition into combat");
    game.credits = 100;
    game.crew[2].hp = 0;
    game.crew[2].runner_state = CHUM_RUNNER_INCAPACITATED;
    if (escape_encounter(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD ||
        game.facility_route != CHUM_FACILITY_ESCAPED ||
        game.facility_alert < CHUM_ALERT_ALARMED ||
        game.escape_pressure != 1 || game.credits >= 100 ||
        game.crew[2].runner_state != CHUM_RUNNER_CAPTURED ||
        game.crew[2].hp != 0 ||
        game.crew[2].recovery_runs != 0)
        return fail_test(
            error, error_size,
            "escape did not preserve alarm, pursuit cost, and capture");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "secured escape fixture failed");
    secure_facility_objective(
        &game, CHUM_FACILITY_TACTICAL, CHUM_OUTCOME_LOUD);
    if (escape_encounter(&game) == GAME_EVENT_NONE ||
        game.facility_route != CHUM_FACILITY_ESCAPED ||
        !game.facility_objective_secured || !game.extraction_ready)
        return fail_test(
            error, error_size,
            "escape with the objective lost mission state");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "failure fixture failed");
    for (seed = 0; seed < CHUM_CREW_COUNT; ++seed) {
        game.crew[seed].hp = 0;
        game.crew[seed].stun = game.crew[seed].max_stun;
        game.crew[seed].runner_state = CHUM_RUNNER_INCAPACITATED;
    }
    restore_crew_after_failure(&game);
    if (game.mode != GAME_MODE_WORLD ||
        game.facility_route != CHUM_FACILITY_FAILED ||
        game.facility_alert != CHUM_ALERT_LOCKDOWN ||
        !crew_alive(&game))
        return fail_test(
            error, error_size,
            "full-loss recovery did not produce a defined failed route");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        !find_world_tile(&game, 'T', &game.player_x, &game.player_y) ||
        game_enter_matrix(&game) != GAME_EVENT_MATRIX)
        return fail_test(error, error_size, "Matrix alarm fixture failed");
    game.trace = 99;
    if (game_matrix_action(&game, CHUM_PROGRAM_SPIKE) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_ENCOUNTER ||
        game.encounter_origin != CHUM_ENCOUNTER_MATRIX ||
        game.facility_alert != CHUM_ALERT_LOCKDOWN)
        return fail_test(
            error, error_size,
            "Matrix trace did not persist into physical security");

    game_init(&game);
    low_security = district_security(&game, 0);
    medium_security = district_security(&game, 1);
    high_security = district_security(&game, 2);
    if (!(low_security < medium_security &&
          medium_security < high_security))
        return fail_test(
            error, error_size,
            "districts did not expose three distinct security profiles");
    game.faction_reputation[1] = -10;
    if (district_security(&game, 1) <= medium_security)
        return fail_test(
            error, error_size,
            "hostile campaign state did not raise district security");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER ||
        !game_contract_generate(&game, UINT32_C(7)) ||
        game_contract_negotiate(&game, false) == GAME_EVENT_NONE ||
        game_contract_accept(&game) == GAME_EVENT_NONE ||
        game_contract_activate(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size, "deadline escape fixture failed");
    prepare_facility(&game, game.area_id);
    game.facility_alert = CHUM_ALERT_ALARMED;
    game.facility_awareness = CHUM_AWARENESS_ALARMED;
    game.generated_contract.deadline = game.campaign_hour + 1;
    if (escape_encounter(&game) == GAME_EVENT_NONE ||
        game.facility_route != CHUM_FACILITY_ESCAPED ||
        game.generated_contract.state != CHUM_CONTRACT_EXPIRED)
        return fail_test(
            error, error_size,
            "deadline pressure did not survive a facility escape");

    for (seed = 0; seed < 1000; ++seed) {
        const chum_enemy_archetype *archetype;
        int role = seed % CHUM_ENEMY_ARCHETYPE_COUNT;
        game_init(&game);
        game.rng = (uint32_t)seed + UINT32_C(1);
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_test(error, error_size, "AI replay did not start");
        archetype = game_content_enemy(role);
        game.enemy_count = 1;
        game.target_enemy = 0;
        game.enemies[0].archetype = role;
        game.enemies[0].hp = archetype->hp;
        game.enemies[0].max_hp = archetype->hp;
        game.enemies[0].armor = archetype->armor;
        game.enemies[0].x = 10;
        game.enemies[0].y = 5;
        game.enemies[0].alert = 1;
        game.enemies[0].magazine = 3;
        game.enemies[0].reserve_ammo = 6;
        game.enemies[0].morale = archetype->morale;
        game.enemies[0].surrendered = 0;
        game.crew_posture[1] = CHUM_POSTURE_HOLD;
        game.crew_posture[2] = CHUM_POSTURE_HOLD;
        enemy_turn(&game);
        if (game.mode != GAME_MODE_ENCOUNTER ||
            game.enemies[0].x < 0 ||
            game.enemies[0].x >= CHUM_ENCOUNTER_COLUMNS ||
            game.enemies[0].y < 0 ||
            game.enemies[0].y >= CHUM_ENCOUNTER_ROWS ||
            !battle_tile_open(
                &game, game.enemies[0].x, game.enemies[0].y) ||
            game.enemies[0].magazine < 0 ||
            game.enemies[0].reserve_ammo < 0)
            return fail_test(
                error, error_size,
                "seeded enemy role selected an illegal action");
        archetypes_seen[role] = true;
        roles_seen |=
            UINT32_C(1) << (unsigned int)archetype->ai;
        tactics_seen |=
            UINT32_C(1) << (unsigned int)archetype->tactic;
    }
    if (roles_seen !=
            (UINT32_C(1) << CHUM_ENEMY_ROLE_COUNT) - UINT32_C(1) ||
        tactics_seen !=
            (UINT32_C(1) << CHUM_ENEMY_TACTIC_COUNT) - UINT32_C(1))
        return fail_test(
            error, error_size,
            "seeded AI replay did not cover every role and tactic");
    for (seed = 0; seed < CHUM_ENEMY_ARCHETYPE_COUNT; ++seed)
        if (!archetypes_seen[seed])
            return fail_test(
                error, error_size,
                "seeded AI replay did not cover every hostile variant");

    if (!setup_infiltration_fixture(&game, &move_x, &move_y))
        return fail_test(error, error_size, "save-boundary fixture failed");
    game.facility_awareness = CHUM_AWARENESS_SUSPICIOUS;
    game.facility_alert = CHUM_ALERT_UNAWARE;
    refresh_facility_alert(&game);
    if (game.facility_alert != CHUM_ALERT_SUSPICIOUS ||
        strcmp(game_alert_name(game.facility_alert), "SUSPICIOUS") != 0)
        return fail_test(
            error, error_size,
            "alert stages do not expose readable state");

    if (!game_validate(&game, error, error_size) ||
        game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        restored.facility_alert != game.facility_alert ||
        restored.enemies[0].morale != game.enemies[0].morale ||
        restored.crew_posture[1] != game.crew_posture[1] ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "v9 infiltration boundary did not round-trip canonically");
    if (error && error_size) error[0] = '\0';
    return true;
}
