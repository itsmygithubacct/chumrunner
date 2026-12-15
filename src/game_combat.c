/*
 * Encounter grid, combat resolution, hostile and companion AI, and
 * tactical actions.
 */

#include "game_internal.h"

static int current_battlefield_id(const game_state *game)
{
    if (!game) return -1;
    return game->mission_id >= 0 ? game->mission_id : game->area_id;
}

char battle_tile(const game_state *game, int x, int y)
{
    char tile;
    if (!game || x < 0 || x >= CHUM_ENCOUNTER_COLUMNS ||
        y < 0 || y >= CHUM_ENCOUNTER_ROWS)
        return '#';
    tile = world_tile(game, x, y);
    if (tile == '#') return '#';
    if (tile == '~') return 'h';
    if (tile == 'D') return 'd';
    if (tile == 'c') return 'c';
    if (tile == 'J') return 'o';
    if (tile == 'T' || tile == 'I') return 't';
    return '.';
}

bool battle_tile_open(const game_state *game, int x, int y)
{
    char tile = battle_tile(game, x, y);
    return tile != '#' &&
           (tile != 'd' || game->facility_door_open ||
            game->sensors_disabled);
}

bool battle_occupied(const game_state *game, int x, int y,
                            int ignored_crew, int ignored_enemy)
{
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (index != ignored_crew && member_conscious(&game->crew[index]) &&
            game->crew[index].battle_x == x && game->crew[index].battle_y == y)
            return true;
    for (index = 0; index < game->enemy_count; ++index)
        if (index != ignored_enemy && game->enemies[index].hp > 0 &&
            game->enemies[index].x == x && game->enemies[index].y == y)
            return true;
    return false;
}

int battle_crew_at(
    const game_state *game, int x, int y, int ignored_crew)
{
    int index;
    if (!game) return -1;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (index != ignored_crew &&
            member_conscious(&game->crew[index]) &&
            game->crew[index].battle_x == x &&
            game->crew[index].battle_y == y)
            return index;
    return -1;
}

bool battle_enemy_occupied(
    const game_state *game, int x, int y, int ignored_enemy)
{
    int index;
    if (!game) return false;
    for (index = 0; index < game->enemy_count; ++index)
        if (index != ignored_enemy &&
            game->enemies[index].hp > 0 &&
            game->enemies[index].x == x &&
            game->enemies[index].y == y)
            return true;
    return false;
}

bool battle_cover_at(const game_state *game, int x, int y)
{
    return battle_tile(game, x, y) == 'c';
}

static bool battle_cell_walkable(void *context, kilix_world_cell cell)
{
    return battle_tile_open(context, (int)cell.x, (int)cell.y);
}

static bool battle_cell_opaque(void *context, kilix_world_cell cell)
{
    return !battle_cell_walkable(context, cell);
}

bool battle_los(const game_state *game, int x0, int y0, int x1, int y1)
{
    kilix_world_grid grid;
    bool visible = false;
    if (!game ||
        kilix_world_grid_init(
            &grid, CHUM_ENCOUNTER_COLUMNS, CHUM_ENCOUNTER_ROWS, (void *)game,
            battle_cell_walkable, NULL, battle_cell_opaque) != KILIX_WORLD_OK)
        return false;
    return kilix_world_line_of_sight(
               &grid, (kilix_world_cell){(int32_t)x0, (int32_t)y0},
               (kilix_world_cell){(int32_t)x1, (int32_t)y1},
               false, &visible) == KILIX_WORLD_OK && visible;
}

int battle_distance(int x0, int y0, int x1, int y1)
{
    return absolute_int(x1 - x0) + absolute_int(y1 - y0);
}

bool battle_cell_killzone(
    const game_state *game, int x, int y)
{
    int defeated = 0;
    int index;
    if (!game) return false;
    for (index = 0; index < game->enemy_count; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        if (enemy->hp != 0 || enemy->surrendered ||
            battle_distance(x, y, enemy->x, enemy->y) >
                CHUM_KILLZONE_RADIUS)
            continue;
        defeated++;
        if (defeated >= CHUM_KILLZONE_DEFEAT_THRESHOLD)
            return true;
    }
    return false;
}

void set_crew_encounter_cell(
    game_state *game, int crew_index, int x, int y, bool animate)
{
    chum_crew_member *member;
    bool interpolate;
    int position_x;
    int position_y;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return;
    member = &game->crew[crew_index];
    position_x = game_crew_encounter_position_x(game, crew_index);
    position_y = game_crew_encounter_position_y(game, crew_index);
    interpolate = animate && crew_index != game->active_crew;
    member->battle_x = x;
    member->battle_y = y;
    game->encounter_crew_offset_x[crew_index] = interpolate ?
        clamp_int(
            position_x - encounter_actor_position(x, 0),
            -CHUM_WORLD_POSITION_SCALE,
            CHUM_WORLD_POSITION_SCALE) : 0;
    game->encounter_crew_offset_y[crew_index] = interpolate ?
        clamp_int(
            position_y - encounter_actor_position(y, 0),
            -CHUM_WORLD_POSITION_SCALE,
            CHUM_WORLD_POSITION_SCALE) : 0;
    if (crew_index == game->active_crew)
        sync_player_to_active_encounter(game);
}

void set_enemy_encounter_cell(
    game_state *game, int enemy_index, int x, int y, bool animate)
{
    chum_enemy *enemy;
    int position_x;
    int position_y;
    if (!game || enemy_index < 0 || enemy_index >= CHUM_ENEMY_MAX)
        return;
    enemy = &game->enemies[enemy_index];
    position_x = game_enemy_encounter_position_x(game, enemy_index);
    position_y = game_enemy_encounter_position_y(game, enemy_index);
    enemy->x = x;
    enemy->y = y;
    game->encounter_enemy_offset_x[enemy_index] = animate ?
        clamp_int(
            position_x - encounter_actor_position(x, 0),
            -CHUM_WORLD_POSITION_SCALE,
            CHUM_WORLD_POSITION_SCALE) : 0;
    game->encounter_enemy_offset_y[enemy_index] = animate ?
        clamp_int(
            position_y - encounter_actor_position(y, 0),
            -CHUM_WORLD_POSITION_SCALE,
            CHUM_WORLD_POSITION_SCALE) : 0;
}

static void settle_encounter_offset(int *offset)
{
    if (!offset || *offset == 0) return;
    if (*offset > 0)
        *offset = maximum_int(0, *offset - CHUM_WORLD_MOVE_SPEED);
    else
        *offset = minimum_int(0, *offset + CHUM_WORLD_MOVE_SPEED);
}

void update_encounter_motion_offsets(game_state *game)
{
    int index;
    if (!game || game->mode != GAME_MODE_ENCOUNTER) return;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        if (index == game->active_crew) continue;
        settle_encounter_offset(&game->encounter_crew_offset_x[index]);
        settle_encounter_offset(&game->encounter_crew_offset_y[index]);
    }
    for (index = 0; index < game->enemy_count; ++index) {
        settle_encounter_offset(&game->encounter_enemy_offset_x[index]);
        settle_encounter_offset(&game->encounter_enemy_offset_y[index]);
    }
    sync_player_to_active_encounter(game);
}

bool facility_battle(const game_state *game)
{
    const chum_site_kit *site_kit = active_site_kit(game);
    if (!facility_active(game)) return false;
    if (site_kit)
        return current_battlefield_id(game) ==
               site_kit->battlefield_id;
    return current_battlefield_id(game) == CHUM_FACILITY_BATTLEFIELD;
}

void secure_facility_objective(
    game_state *game, chum_facility_route route,
    chum_contract_outcome outcome)
{
    uint32_t objectives = CHUM_OBJECTIVE_ARRIVE |
                          CHUM_OBJECTIVE_PACKAGE |
                          CHUM_OBJECTIVE_PROTECT;
    if (!game || !facility_active(game)) return;
    game->facility_objective_secured = 1;
    game->facility_route = route;
    remember_facility_route(game);
    game->stealth_mode = 0;
    if (route == CHUM_FACILITY_TACTICAL)
        objectives |= CHUM_OBJECTIVE_COMBAT;
    if (game->story_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->story_contract.target_area)) {
        uint32_t story_objectives =
            (objectives | CHUM_OBJECTIVE_COMBAT) &
            game->story_contract.objective_mask;
        game_contract_story_objective(
            game, story_objectives, outcome);
        game->mission_phase = 4;
        game->extraction_ready = 1;
    }
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->generated_contract.target_area)) {
        (void)game_contract_record_objective(
            game,
            objectives & game->generated_contract.objective_mask,
            outcome);
        if (game_contract_required_complete(
                &game->generated_contract))
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_SUCCESS, outcome);
    }
}

void restore_crew_after_failure(game_state *game)
{
    const chum_area *safehouse;
    bool failed_facility = facility_active(game);
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        if (!member_on_active_roster(member)) continue;
        member->hp = maximum_int(1, member->max_hp / 2);
        member->stun = member->max_stun / 2;
        member->edge = minimum_int(member->max_edge, member->edge + 1);
        member->status = CHUM_STATUS_CLEAR;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        member->overwatch = 0;
        member->runner_state = CHUM_RUNNER_ACTIVE;
        member->recovery_runs = 0;
    }
    game->area_id = 0;
    safehouse = game_content_area(game->area_id);
    game->player_x = safehouse ? safehouse->entry_x : 2;
    game->player_y = safehouse ? safehouse->entry_y : 2;
    snap_player_position(game);
    clear_encounter_offsets(game);
    game->active_crew =
        member_conscious(&game->crew[0]) ?
        0 : next_living_crew(game, 0);
    game->mode = GAME_MODE_WORLD;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->enemy_count = 0;
    game->target_enemy = -1;
    game->cover = 0;
    game->enemy_disabled_turns = 0;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    clear_standard_attack(game);
    clear_enemy_attack(game);
    clear_special_feedback(game);
    if (game->mission_phase == 2) game->mission_phase = 1;
    game->mission_flags |= UINT32_C(1) << 30;
    if (failed_facility) {
        game->facility_route = CHUM_FACILITY_FAILED;
        game->facility_alert = CHUM_ALERT_LOCKDOWN;
        game->facility_awareness = 100;
        game->facility_noise = 100;
        game->escape_pressure++;
        game->stealth_mode = 0;
        remember_facility_alert(game);
        remember_facility_route(game);
    }
    if (game->reputation > 0) game->reputation--;
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE)
        (void)game_contract_resolve(
            game, CHUM_CONTRACT_FAILURE, CHUM_OUTCOME_LOUD);
    game_advance_campaign_time(game, CHUM_RECOVERY_WIPE_HOURS);
    set_message(
        game,
        "The crew wakes wounded after 12 recovery hours. The failed run persists.");
}

void finish_encounter(game_state *game)
{
    int index;
    int reward = 20 + game->reputation * 2;
    if (facility_battle(game) && !game->facility_objective_secured) {
        game->action_points = CHUM_MAX_ACTION_POINTS;
        game->target_enemy = -1;
        game->cover = 0;
        game->combat_cadence_ticks = 0u;
        game->combat_paused = 0;
        clear_standard_attack(game);
        clear_enemy_attack(game);
        clear_special_feedback(game);
        set_message(
            game,
            "Hostiles neutralized. Reach the marked objective and interact.");
        return;
    }
    game_advance_campaign_time(game, 1);
    sync_player_to_active_encounter(game);
    game->movement_held = 0;
    game->mode = GAME_MODE_WORLD;
    clear_encounter_offsets(game);
    settle_player_on_walkable_world_cell(game);
    game->credits += reward;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->cover = 0;
    game->enemy_disabled_turns = 0;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    clear_standard_attack(game);
    clear_enemy_attack(game);
    clear_special_feedback(game);
    if (game_inventory_load(game, -1) < CHUM_STASH_CAPACITY)
        game->inventory[
            (game->mission_stage + game->area_id) % CHUM_ITEM_COUNT]++;
    if (game->mission_id >= 0 &&
        game_in_district(
            game, game_content_mission(game->mission_id)->target_area) &&
        game->mission_phase == 2) {
        game->mission_phase = 3;
        game_contract_story_objective(
            game, CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_COMBAT,
            CHUM_OUTCOME_LOUD);
    }
    if (facility_active(game) && game->facility_objective_secured &&
        game->facility_route == CHUM_FACILITY_NONE)
        game->facility_route = CHUM_FACILITY_TACTICAL;
    if (game->trace > 8) game->trace -= 8;
    else game->trace = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        if (!member_on_active_roster(member)) {
            member->status = CHUM_STATUS_CLEAR;
            member->overwatch = 0;
            continue;
        }
        if (member_conscious(member)) {
            const chum_equipment *weapon =
                game_content_equipment(member->weapon_id);
            member->edge = minimum_int(member->max_edge, member->edge + 1);
            member->xp += 6;
            advance_member(member);
            if (weapon && weapon->slot == CHUM_SLOT_WEAPON) {
                const chum_ammo *ammo =
                    game_content_ammo(weapon->ammo_id);
                int salvage = ammo ? maximum_int(1, ammo->bundle / 2) : 0;
                if (salvage > 0 &&
                    owner_has_capacity(
                        game, index, CHUM_INVENTORY_AMMO,
                        weapon->ammo_id, salvage))
                    member->ammo[weapon->ammo_id] += salvage;
            }
        } else {
            member->hp = maximum_int(1, member->max_hp / 4);
            member->stun = minimum_int(member->max_stun - 1,
                                       member->max_stun / 2);
            member->runner_state = CHUM_RUNNER_RECOVERING;
            member->recovery_runs = 1;
        }
        member->status = CHUM_STATUS_CLEAR;
        member->overwatch = 0;
    }
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->generated_contract.target_area) &&
        (game->generated_contract.objective_mask &
         CHUM_OBJECTIVE_COMBAT) != 0u) {
        uint32_t objectives =
            CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_COMBAT;
        if ((game->generated_contract.objective_mask &
             CHUM_OBJECTIVE_PROTECT) != 0u)
            objectives |= CHUM_OBJECTIVE_PROTECT;
        (void)game_contract_record_objective(
            game, objectives & game->generated_contract.objective_mask,
            CHUM_OUTCOME_LOUD);
        if (game_contract_required_complete(
                &game->generated_contract))
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_SUCCESS, CHUM_OUTCOME_LOUD);
    }
    game->enemy_count = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "Site secured. %d credits and field salvage recovered.", reward);
    if (game->mission_phase == 3 ||
        (game->mission_phase == 4 &&
         game->facility_objective_secured))
        (void)start_mission_cinematic(
            game, game->mission_id, CHUM_STORY_TRIGGER_ENCOUNTER);
}

bool damage_enemy(game_state *game, int enemy_index, int raw_damage,
                         bool armor_piercing)
{
    chum_enemy *enemy;
    int damage;
    if (enemy_index < 0 || enemy_index >= game->enemy_count ||
        !enemy_active(&game->enemies[enemy_index]))
        return false;
    enemy = &game->enemies[enemy_index];
    damage = raw_damage;
    if (!armor_piercing) damage -= enemy->armor;
    if (battle_cover_at(game, enemy->x, enemy->y)) damage -= 2;
    if (enemy->status == CHUM_STATUS_MARKED) damage += 3;
    if (damage < 1) damage = 1;
    enemy->hp -= damage;
    enemy->morale = maximum_int(0, enemy->morale - maximum_int(1, damage / 2));
    game->flash_ticks = 5;
    if (enemy->hp <= 0) {
        int index;
        enemy->hp = 0;
        for (index = 0; index < game->enemy_count; ++index)
            if (enemy_active(&game->enemies[index]))
                game->enemies[index].morale =
                    maximum_int(0, game->enemies[index].morale - 10);
    } else if (enemy->morale <= 0) {
        enemy->surrendered = 1;
        enemy->status = CHUM_STATUS_CLEAR;
        game->captured_hostiles++;
    }
    if (!enemies_alive(game)) {
        finish_encounter(game);
        return true;
    }
    if (!enemy_active(enemy)) {
        game->target_enemy = next_living_enemy(game, enemy_index);
    }
    return false;
}

void wake_hostiles_near(
    game_state *game, int target_x, int target_y, int noise)
{
    int radius = maximum_int(1, noise / CHUM_WAKE_NOISE_DIVISOR);
    int index;
    if (!game) return;
    for (index = 0; index < game->enemy_count; ++index) {
        chum_enemy *enemy = &game->enemies[index];
        if (enemy_active(enemy) &&
            battle_distance(
                target_x, target_y, enemy->x, enemy->y) <= radius)
            enemy->alert = 1;
    }
}

static bool damage_enemy_from_crew(
    game_state *game, int enemy_index, int raw_damage,
    bool armor_piercing)
{
    bool unaware;
    bool ended;
    if (!game || enemy_index < 0 || enemy_index >= game->enemy_count ||
        !enemy_active(&game->enemies[enemy_index]))
        return false;
    unaware = game->enemies[enemy_index].alert == 0;
    raw_damage = game_difficulty_outgoing_damage(game, raw_damage);
    if (unaware)
        raw_damage = raw_damage * CHUM_AMBUSH_DAMAGE_NUMERATOR /
                     CHUM_AMBUSH_DAMAGE_DENOMINATOR;
    ended = damage_enemy(
        game, enemy_index, raw_damage, armor_piercing);
    if (enemy_index < game->enemy_count &&
        game->enemies[enemy_index].hp > 0)
        game->enemies[enemy_index].alert = 1;
    return ended;
}

bool resolve_crew_attack_damage(
    game_state *game, int enemy_index, int raw_damage,
    bool armor_piercing, int noise)
{
    int target_x;
    int target_y;
    bool ended;
    if (!game || enemy_index < 0 || enemy_index >= game->enemy_count ||
        !enemy_active(&game->enemies[enemy_index]))
        return false;
    target_x = game->enemies[enemy_index].x;
    target_y = game->enemies[enemy_index].y;
    ended = damage_enemy_from_crew(
        game, enemy_index, raw_damage, armor_piercing);
    wake_hostiles_near(game, target_x, target_y, noise);
    return ended;
}

static int nearest_living_crew(const game_state *game, int x, int y)
{
    int best = -1;
    int best_distance = INT_MAX;
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int distance;
        if (!member_conscious(member)) continue;
        distance = battle_distance(x, y, member->battle_x, member->battle_y);
        if (distance < best_distance) {
            best = index;
            best_distance = distance;
        }
    }
    return best;
}

static int most_vulnerable_living_crew(
    const game_state *game, int x, int y)
{
    int best = -1;
    int best_distance = INT_MAX;
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int distance;
        if (!member_conscious(member)) continue;
        distance = battle_distance(x, y, member->battle_x, member->battle_y);
        if (best < 0 ||
            member->hp * game->crew[best].max_hp <
                game->crew[best].hp * member->max_hp ||
            (member->hp * game->crew[best].max_hp ==
                 game->crew[best].hp * member->max_hp &&
             distance < best_distance)) {
            best = index;
            best_distance = distance;
        }
    }
    return best;
}

static bool trigger_overwatch(
    game_state *game, int enemy_index, int unavailable_crew)
{
    chum_enemy *enemy = &game->enemies[enemy_index];
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        if (index == unavailable_crew ||
            !member_conscious(member) || member->overwatch <= 0)
            continue;
        if (!enemy_active(enemy)) return false;
        if (battle_distance(member->battle_x, member->battle_y,
                            enemy->x, enemy->y) <= member_weapon_range(member) &&
            battle_los(game, member->battle_x, member->battle_y,
                       enemy->x, enemy->y)) {
            int damage;
            if (!weapon || member->weapon_ammo[member->weapon_id] <= 0) {
                member->overwatch = 0;
                continue;
            }
            member->weapon_ammo[member->weapon_id]--;
            member->overwatch = 0;
            facility_add_noise(game, weapon->noise);
            damage = member_weapon_damage(member) + 3;
            start_impact_feedback(game, index, enemy_index, damage);
            if (resolve_crew_attack_damage(
                    game, enemy_index, damage, false, weapon->noise))
                return true;
            enemy->status = CHUM_STATUS_SUPPRESSED;
            return false;
        }
    }
    return false;
}

void move_enemy_toward(
    game_state *game, int enemy_index, int target,
    int unavailable_crew)
{
    int queue_x[CHUM_ENCOUNTER_COLUMNS * CHUM_ENCOUNTER_ROWS];
    int queue_y[CHUM_ENCOUNTER_COLUMNS * CHUM_ENCOUNTER_ROWS];
    int previous_x[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS];
    int previous_y[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS];
    bool visited[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS] = {{false}};
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    chum_enemy *enemy = &game->enemies[enemy_index];
    const chum_crew_member *member = &game->crew[target];
    const chum_enemy_archetype *archetype =
        game_content_enemy(enemy->archetype);
    int head = 0;
    int tail = 0;
    int goal_x = -1;
    int goal_y = -1;
    int current_distance;
    int improving_candidates = 0;
    int improving_killzones = 0;
    int index;

    if (!archetype) return;
    current_distance = battle_distance(
        enemy->x, enemy->y, member->battle_x, member->battle_y);
    for (index = 0; index < 4; ++index) {
        int next_x = enemy->x + directions[index][0];
        int next_y = enemy->y + directions[index][1];
        if (!battle_tile_open(game, next_x, next_y) ||
            battle_occupied(game, next_x, next_y, -1, enemy_index) ||
            battle_distance(
                next_x, next_y,
                member->battle_x, member->battle_y) >= current_distance)
            continue;
        improving_candidates++;
        if (battle_cell_killzone(game, next_x, next_y))
            improving_killzones++;
    }
    if (improving_candidates > 0 &&
        improving_candidates == improving_killzones)
        return;
    queue_x[tail] = enemy->x;
    queue_y[tail] = enemy->y;
    tail++;
    visited[enemy->y][enemy->x] = true;
    previous_x[enemy->y][enemy->x] = enemy->x;
    previous_y[enemy->y][enemy->x] = enemy->y;
    while (head < tail) {
        int x = queue_x[head];
        int y = queue_y[head];
        head++;
        if ((x != enemy->x || y != enemy->y) &&
            battle_distance(x, y, member->battle_x, member->battle_y) <=
                archetype->range &&
            battle_los(game, x, y, member->battle_x, member->battle_y)) {
            goal_x = x;
            goal_y = y;
            break;
        }
        for (index = 0; index < 4; ++index) {
            int next_x = x + directions[index][0];
            int next_y = y + directions[index][1];
            if (next_x < 0 || next_x >= CHUM_ENCOUNTER_COLUMNS ||
                next_y < 0 || next_y >= CHUM_ENCOUNTER_ROWS ||
                visited[next_y][next_x] ||
                !battle_tile_open(game, next_x, next_y) ||
                battle_occupied(game, next_x, next_y, -1, enemy_index) ||
                battle_cell_killzone(game, next_x, next_y))
                continue;
            visited[next_y][next_x] = true;
            previous_x[next_y][next_x] = x;
            previous_y[next_y][next_x] = y;
            queue_x[tail] = next_x;
            queue_y[tail] = next_y;
            tail++;
        }
    }
    if (goal_x < 0) return;
    while (previous_x[goal_y][goal_x] != enemy->x ||
           previous_y[goal_y][goal_x] != enemy->y) {
        int next_x = previous_x[goal_y][goal_x];
        int next_y = previous_y[goal_y][goal_x];
        goal_x = next_x;
        goal_y = next_y;
    }
    set_enemy_encounter_cell(
        game, enemy_index, goal_x, goal_y, true);
    (void)trigger_overwatch(game, enemy_index, unavailable_crew);
}

static bool move_enemy_to_adjacent_cover(
    game_state *game, int enemy_index, int target,
    int unavailable_crew)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    chum_enemy *enemy = &game->enemies[enemy_index];
    const chum_enemy_archetype *archetype =
        game_content_enemy(enemy->archetype);
    const chum_crew_member *member;
    int index;
    if (!archetype || target < 0 || target >= CHUM_CREW_COUNT ||
        !member_conscious(&game->crew[target]))
        return false;
    member = &game->crew[target];
    for (index = 0; index < 4; ++index) {
        int next_x = enemy->x + directions[index][0];
        int next_y = enemy->y + directions[index][1];
        if (battle_tile_open(game, next_x, next_y) &&
            battle_cover_at(game, next_x, next_y) &&
            battle_distance(
                next_x, next_y,
                member->battle_x, member->battle_y) <=
                archetype->range &&
            battle_los(
                game, next_x, next_y,
                member->battle_x, member->battle_y) &&
            !battle_occupied(game, next_x, next_y, -1, enemy_index)) {
            set_enemy_encounter_cell(
                game, enemy_index, next_x, next_y, true);
            (void)trigger_overwatch(
                game, enemy_index, unavailable_crew);
            return true;
        }
    }
    return false;
}

static bool move_enemy_away(
    game_state *game, int enemy_index, int target,
    int unavailable_crew)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    chum_enemy *enemy = &game->enemies[enemy_index];
    const chum_crew_member *member = &game->crew[target];
    int current = battle_distance(enemy->x, enemy->y,
                                  member->battle_x, member->battle_y);
    int best = current;
    int best_x = enemy->x;
    int best_y = enemy->y;
    int index;
    for (index = 0; index < 4; ++index) {
        int next_x = enemy->x + directions[index][0];
        int next_y = enemy->y + directions[index][1];
        int distance;
        if (!battle_tile_open(game, next_x, next_y) ||
            battle_occupied(game, next_x, next_y, -1, enemy_index))
            continue;
        distance = battle_distance(next_x, next_y,
                                   member->battle_x, member->battle_y);
        if (distance > best) {
            best = distance;
            best_x = next_x;
            best_y = next_y;
        }
    }
    if (best == current) return false;
    set_enemy_encounter_cell(
        game, enemy_index, best_x, best_y, true);
    (void)trigger_overwatch(game, enemy_index, unavailable_crew);
    return true;
}

void damage_crew(game_state *game, int enemy_index,
                        int target_index, int raw_damage)
{
    chum_crew_member *target = &game->crew[target_index];
    chum_derived_stats derived;
    int damage = raw_damage - member_armor(target);
    if (game_derive_stats(target, &derived)) damage -= derived.defense / 8;
    if (battle_cover_at(game, target->battle_x, target->battle_y)) damage -= 2;
    if (target_index == game->active_crew) damage -= game->cover * 2;
    if (target->status == CHUM_STATUS_SUPPRESSED) damage += 1;
    if (target->magic_barrier > 0) {
        int absorbed = minimum_int(target->magic_barrier,
                                   maximum_int(1, damage));
        target->magic_barrier -= absorbed;
        damage -= absorbed;
    }
    if (damage < 1) damage = 1;
    damage = game_difficulty_incoming_damage(game, damage);
    target->hp -= damage;
    game->flash_ticks = 7;
    game->enemy_attack_ticks = CHUM_ENEMY_ATTACK_TICKS;
    game->enemy_attack_actor = enemy_index;
    game->enemy_attack_target = target_index;
    game->enemy_attack_damage = damage;
    if (target->hp <= 0) {
        int next;
        target->hp = 0;
        target->runner_state = CHUM_RUNNER_INCAPACITATED;
        target->overwatch = 0;
        target->sustained_spell = -1;
        target->magic_barrier = 0;
        next = next_living_crew(game, target_index);
        if (next >= 0) game->active_crew = next;
        (void)snprintf(game->message, sizeof game->message,
                       "%s is down. %s takes point.",
                       game_crew_member_name(game, target_index),
                       next >= 0 ?
                       game_crew_member_name(game, next) : "Nobody");
    } else {
        target->status = CHUM_STATUS_SUPPRESSED;
        (void)snprintf(game->message, sizeof game->message,
                       "%s takes %d damage and is suppressed.",
                       game_crew_member_name(game, target_index), damage);
    }
}

bool add_stun(game_state *game, int target_index, int amount)
{
    chum_crew_member *target;
    int next;
    if (!game || target_index < 0 || target_index >= CHUM_CREW_COUNT ||
        amount < 0)
        return false;
    target = &game->crew[target_index];
    target->stun = minimum_int(target->max_stun, target->stun + amount);
    if (target->stun < target->max_stun) return false;
    target->runner_state = CHUM_RUNNER_INCAPACITATED;
    target->overwatch = 0;
    target->sustained_spell = -1;
    target->magic_barrier = 0;
    next = next_living_crew(game, target_index);
    if (next >= 0) game->active_crew = next;
    return true;
}

static int nearest_active_enemy(const game_state *game, int x, int y)
{
    int best = -1;
    int best_distance = INT_MAX;
    int index;
    for (index = 0; index < game->enemy_count; ++index) {
        int distance;
        if (!enemy_active(&game->enemies[index])) continue;
        distance = battle_distance(
            x, y, game->enemies[index].x, game->enemies[index].y);
        if (distance < best_distance) {
            best = index;
            best_distance = distance;
        }
    }
    return best;
}

static bool move_crew_one_step(
    game_state *game, int crew_index, int target_x, int target_y)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    chum_crew_member *member = &game->crew[crew_index];
    int current = battle_distance(
        member->battle_x, member->battle_y, target_x, target_y);
    int best = current;
    int best_x = member->battle_x;
    int best_y = member->battle_y;
    int index;
    for (index = 0; index < 4; ++index) {
        int next_x = member->battle_x + directions[index][0];
        int next_y = member->battle_y + directions[index][1];
        int distance;
        if (!battle_tile_open(game, next_x, next_y) ||
            battle_occupied(game, next_x, next_y, crew_index, -1))
            continue;
        distance = battle_distance(next_x, next_y, target_x, target_y);
        if (distance < best) {
            best = distance;
            best_x = next_x;
            best_y = next_y;
        }
    }
    if (best == current) return false;
    set_crew_encounter_cell(
        game, crew_index, best_x, best_y, true);
    return true;
}

static bool move_crew_away_one_step(
    game_state *game, int crew_index, int threat_x, int threat_y)
{
    static const int directions[4][2] = {
        {-1, 0}, {0, -1}, {0, 1}, {1, 0}
    };
    chum_crew_member *member = &game->crew[crew_index];
    int current = battle_distance(
        member->battle_x, member->battle_y, threat_x, threat_y);
    int best = current;
    int best_x = member->battle_x;
    int best_y = member->battle_y;
    int index;
    for (index = 0; index < 4; ++index) {
        int next_x = member->battle_x + directions[index][0];
        int next_y = member->battle_y + directions[index][1];
        int distance;
        if (!battle_tile_open(game, next_x, next_y) ||
            battle_occupied(game, next_x, next_y, crew_index, -1))
            continue;
        distance = battle_distance(next_x, next_y, threat_x, threat_y);
        if (distance > best) {
            best = distance;
            best_x = next_x;
            best_y = next_y;
        }
    }
    if (best == current) return false;
    set_crew_encounter_cell(
        game, crew_index, best_x, best_y, true);
    return true;
}

static bool companion_fire(game_state *game, int crew_index, int enemy_index)
{
    chum_crew_member *member = &game->crew[crew_index];
    chum_enemy *enemy = &game->enemies[enemy_index];
    const chum_equipment *weapon =
        game_content_equipment(member->weapon_id);
    if (!weapon || weapon->slot != CHUM_SLOT_WEAPON ||
        member->weapon_ammo[member->weapon_id] <= 0 ||
        battle_distance(member->battle_x, member->battle_y,
                        enemy->x, enemy->y) > weapon->range ||
        !battle_los(game, member->battle_x, member->battle_y,
                    enemy->x, enemy->y))
        return false;
    member->weapon_ammo[member->weapon_id]--;
    facility_add_noise(game, weapon->noise);
    {
        int damage = member_weapon_damage(member) + 1;
        start_impact_feedback(game, crew_index, enemy_index, damage);
        (void)resolve_crew_attack_damage(
            game, enemy_index, damage, false, weapon->noise);
    }
    return true;
}

int runner_pressure_score(
    const game_state *game, const chum_crew_member *member)
{
    int active_enemies = 0;
    int score;
    int index;
    for (index = 0; index < game->enemy_count; ++index)
        if (enemy_active(&game->enemies[index])) active_enemies++;
    score = active_enemies * 20 +
            (int)game->facility_alert * 10;
    if (member->status != CHUM_STATUS_CLEAR) score += 15;
    if (member->max_stun > 0)
        score += member->stun * 20 / member->max_stun;
    return clamp_int(score, 0, 100);
}

static bool runner_is_isolated(
    const game_state *game, int crew_index)
{
    int index;
    const chum_crew_member *member = &game->crew[crew_index];
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *ally;
        if (index == crew_index) continue;
        ally = &game->crew[index];
        if (member_conscious(ally) &&
            battle_distance(
                member->battle_x, member->battle_y,
                ally->battle_x, ally->battle_y) <= 3)
            return false;
    }
    return true;
}

bool runner_should_retreat(
    const game_state *game, int crew_index,
    const chum_runner_ai_profile *profile)
{
    const chum_crew_member *member = &game->crew[crew_index];
    int pressure;
    if (profile->retreat_rule == CHUM_RETREAT_HEALTH &&
        member->max_hp > 0 &&
        member->hp * 100 <=
            member->max_hp * profile->retreat_hp_percent)
        return true;
    pressure = runner_pressure_score(game, member);
    if (profile->retreat_rule == CHUM_RETREAT_PRESSURE)
        return pressure > profile->risk_tolerance;
    if (profile->retreat_rule == CHUM_RETREAT_ISOLATION)
        return pressure > profile->risk_tolerance &&
               runner_is_isolated(game, crew_index);
    return false;
}

chum_runner_ai_action companion_ai_step(
    game_state *game, int crew_index, int leader_index,
    const chum_runner_ai_profile *profile,
    chum_runner_posture posture)
{
    chum_crew_member *member;
    const chum_enemy *enemy;
    const chum_equipment *weapon;
    int enemy_index;
    int distance;
    int pressure;
    if (!game || !profile || crew_index < 0 ||
        crew_index >= CHUM_CREW_COUNT ||
        leader_index < 0 || leader_index >= CHUM_CREW_COUNT ||
        posture < CHUM_POSTURE_HOLD ||
        posture > CHUM_POSTURE_AGGRESSIVE)
        return CHUM_RUNNER_AI_NONE;
    member = &game->crew[crew_index];
    if (!member_conscious(member)) return CHUM_RUNNER_AI_NONE;
    enemy_index = nearest_active_enemy(
        game, member->battle_x, member->battle_y);
    if (enemy_index < 0) return CHUM_RUNNER_AI_NONE;
    enemy = &game->enemies[enemy_index];
    weapon = game_content_equipment(member->weapon_id);
    distance = battle_distance(
        member->battle_x, member->battle_y, enemy->x, enemy->y);
    pressure = runner_pressure_score(game, member);

    if (runner_should_retreat(game, crew_index, profile)) {
        if (move_crew_away_one_step(
                game, crew_index, enemy->x, enemy->y))
            return CHUM_RUNNER_AI_WITHDRAW;
        member->overwatch =
            weapon && member->weapon_ammo[member->weapon_id] > 0;
        return member->overwatch ?
               CHUM_RUNNER_AI_OVERWATCH : CHUM_RUNNER_AI_NONE;
    }
    if (pressure > profile->risk_tolerance) {
        if (distance < profile->preferred_range &&
            move_crew_away_one_step(
                game, crew_index, enemy->x, enemy->y))
            return CHUM_RUNNER_AI_WITHDRAW;
        member->overwatch =
            weapon && member->weapon_ammo[member->weapon_id] > 0;
        return member->overwatch ?
               CHUM_RUNNER_AI_OVERWATCH : CHUM_RUNNER_AI_NONE;
    }
    if (posture == CHUM_POSTURE_HOLD) {
        member->overwatch =
            weapon && member->weapon_ammo[member->weapon_id] > 0;
        return member->overwatch ?
               CHUM_RUNNER_AI_OVERWATCH : CHUM_RUNNER_AI_NONE;
    }
    if (posture == CHUM_POSTURE_FOLLOW) {
        const chum_crew_member *leader =
            &game->crew[leader_index];
        if (battle_distance(
                member->battle_x, member->battle_y,
                leader->battle_x, leader->battle_y) > 2 &&
            move_crew_one_step(
                game, crew_index,
                leader->battle_x, leader->battle_y))
            return CHUM_RUNNER_AI_REGROUP;
        if (companion_fire(game, crew_index, enemy_index))
            return CHUM_RUNNER_AI_FIRE;
        return CHUM_RUNNER_AI_NONE;
    }
    if (distance > profile->preferred_range &&
        move_crew_one_step(game, crew_index, enemy->x, enemy->y))
        return CHUM_RUNNER_AI_ADVANCE;
    if (companion_fire(game, crew_index, enemy_index))
        return CHUM_RUNNER_AI_FIRE;
    if (move_crew_one_step(game, crew_index, enemy->x, enemy->y))
        return CHUM_RUNNER_AI_ADVANCE;
    return CHUM_RUNNER_AI_NONE;
}

void companion_posture_phase(
    game_state *game, int unavailable_crew, int leader_index)
{
    int index;
    for (index = 0;
         index < CHUM_CREW_COUNT && game->mode == GAME_MODE_ENCOUNTER;
         ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_runner_ai_profile *profile;
        if (index == unavailable_crew || !member_conscious(member))
            continue;
        profile = crew_runner_ai_profile(game, index);
        (void)companion_ai_step(
            game, index, leader_index, profile,
            game->crew_posture[index]);
    }
}

bool support_heal(game_state *game, int healer_index)
{
    int best = -1;
    int missing = 0;
    int restored;
    int index;
    for (index = 0; index < game->enemy_count; ++index) {
        const chum_enemy *ally = &game->enemies[index];
        int ally_missing;
        if (index == healer_index || !enemy_active(ally)) continue;
        ally_missing = ally->max_hp - ally->hp;
        if (ally_missing > missing) {
            missing = ally_missing;
            best = index;
        }
    }
    if (best < 0 || missing < 4) return false;
    restored = minimum_int(8, missing);
    game->enemies[best].hp = minimum_int(
        game->enemies[best].max_hp,
        game->enemies[best].hp + restored);
    game->enemies[best].morale =
        minimum_int(100, game->enemies[best].morale + 5);
    start_support_feedback(game, healer_index, best, restored);
    set_message(game, "Field support restores a wounded hostile.");
    return true;
}

static int suppress_nearby_crew(
    game_state *game, int target_index)
{
    const chum_crew_member *target = &game->crew[target_index];
    int suppressed = 0;
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        if (index == target_index || !member_conscious(member) ||
            battle_distance(
                member->battle_x, member->battle_y,
                target->battle_x, target->battle_y) > 2)
            continue;
        member->status = CHUM_STATUS_SUPPRESSED;
        suppressed++;
    }
    return suppressed;
}

static void surrender_enemy(game_state *game, int enemy_index)
{
    chum_enemy *enemy;
    if (!game || enemy_index < 0 || enemy_index >= game->enemy_count)
        return;
    enemy = &game->enemies[enemy_index];
    if (!enemy_active(enemy)) return;
    enemy->surrendered = 1;
    enemy->morale = 0;
    enemy->status = CHUM_STATUS_CLEAR;
    game->captured_hostiles++;
    if (!enemies_alive(game)) {
        finish_encounter(game);
    } else if (game->target_enemy == enemy_index ||
               game->target_enemy < 0 ||
               game->target_enemy >= game->enemy_count ||
               !enemy_active(
                   &game->enemies[game->target_enemy])) {
        game->target_enemy =
            next_living_enemy(game, enemy_index);
    }
}

static void add_reinforcement(game_state *game)
{
    static const int positions[][2] = {
        {9, 3}, {9, 1}, {9, 5}, {7, 3}
    };
    const chum_enemy_archetype *archetype;
    int archetype_id;
    int position;
    int hp;
    if (!facility_battle(game) ||
        game->facility_alert < CHUM_ALERT_ALARMED ||
        game->enemy_count >= CHUM_ENEMY_MAX)
        return;
    archetype_id = game->reinforcement_waves % 2 == 0 ? 5 : 4;
    archetype = game_content_enemy(archetype_id);
    if (!archetype) return;
    for (position = 0;
         position < (int)(sizeof positions / sizeof positions[0]);
         ++position)
        if (battle_tile_open(
                game, positions[position][0], positions[position][1]) &&
            !battle_occupied(
                game, positions[position][0], positions[position][1],
                -1, -1))
            break;
    if (position == (int)(sizeof positions / sizeof positions[0]))
        return;
    hp = archetype->hp + game->reputation * 3;
    game->enemies[game->enemy_count] = (chum_enemy){
        archetype_id, hp, hp,
        archetype->armor + game->reputation / 5,
        CHUM_STATUS_CLEAR,
        positions[position][0], positions[position][1],
        1, 3, 6, archetype->morale, 0
    };
    game->enemy_count++;
    game->reinforcement_waves++;
    game->target_enemy = next_living_enemy(game, game->target_enemy);
    set_message(game, "Alarm response deploys a signal sentry.");
}

int panic_fire_damage(
    const chum_enemy_archetype *archetype,
    const chum_enemy *enemy, int raw_damage)
{
    int morale;
    if (!archetype || !enemy || archetype->morale <= 0)
        return raw_damage;
    morale = clamp_int(enemy->morale, 0, archetype->morale);
    raw_damage -=
        raw_damage * (archetype->morale - morale) /
        (CHUM_PANIC_DAMAGE_DIVISOR * archetype->morale);
    return raw_damage;
}

static bool physical_phase_crew_ready(
    game_state *game, bool matrix_host_phase,
    game_event *phase_event)
{
    if (phase_event) *phase_event = GAME_EVENT_NONE;
    if (!crew_alive(game)) {
        if (matrix_host_phase) {
            game->mode = GAME_MODE_MATRIX;
            if (phase_event)
                *phase_event = game_matrix_disconnect(game, true);
            else
                (void)game_matrix_disconnect(game, true);
        } else {
            restore_crew_after_failure(game);
        }
        return false;
    }
    if (matrix_host_phase &&
        !member_conscious(&game->crew[game->matrix_operator])) {
        game->mode = GAME_MODE_MATRIX;
        if (phase_event)
            *phase_event = game_matrix_disconnect(game, true);
        else
            (void)game_matrix_disconnect(game, true);
        return false;
    }
    return true;
}

bool physical_combat_phase(
    game_state *game, int unavailable_crew,
    int follow_leader, bool matrix_host_phase,
    game_event *phase_event)
{
    int index;
    int matrix_target = matrix_host_phase ?
        game->matrix_operator : CHUM_ROLE_DECKER;
    int overwatch_unavailable = matrix_host_phase ?
        unavailable_crew : -1;
    bool disabled = game->enemy_disabled_turns > 0;
    if (phase_event) *phase_event = GAME_EVENT_NONE;
    game->combat_cadence_ticks = 0u;
    game->standard_aim_actor = -1;
    game->standard_aim_target = -1;
    if (disabled) game->enemy_disabled_turns--;
    companion_posture_phase(game, unavailable_crew, follow_leader);
    if (game->mode != GAME_MODE_ENCOUNTER) return true;
    for (index = 0; index < game->enemy_count && game->mode == GAME_MODE_ENCOUNTER;
         ++index) {
        chum_enemy *enemy = &game->enemies[index];
        const chum_enemy_archetype *archetype;
        int target;
        int distance;
        if (!enemy_active(enemy)) continue;
        if (battle_tile(game, enemy->x, enemy->y) == 'h') {
            enemy->status = CHUM_STATUS_BURNING;
            if (damage_enemy(game, index, 6, true)) break;
        }
        if (!enemy_active(enemy)) continue;
        if (enemy->status == CHUM_STATUS_BURNING) {
            if (damage_enemy(game, index, 5, true)) break;
            enemy->status = CHUM_STATUS_MARKED;
        }
        if (disabled || enemy->status == CHUM_STATUS_JAMMED ||
            enemy->status == CHUM_STATUS_SUPPRESSED) {
            enemy->status = CHUM_STATUS_CLEAR;
            continue;
        }
        archetype = game_content_enemy(enemy->archetype);
        target = nearest_living_crew(game, enemy->x, enemy->y);
        if (!archetype || target < 0) break;
        if (archetype->tactic == CHUM_ENEMY_OPPORTUNIST)
            target = most_vulnerable_living_crew(
                game, enemy->x, enemy->y);
        if (target < 0) break;
        if (enemy->alert == 0) {
            int detection_distance =
                maximum_int(1, archetype->perception / 4);
            if (game->facility_noise < 8 &&
                battle_distance(
                    enemy->x, enemy->y,
                    game->crew[target].battle_x,
                    game->crew[target].battle_y) > detection_distance) {
                if (archetype->ai == CHUM_AI_SENTRY)
                    game->facility_awareness = clamp_int(
                        game->facility_awareness +
                        archetype->perception, 0, 100);
                refresh_facility_alert(game);
                continue;
            }
            enemy->alert = 1;
            facility_add_noise(game, archetype->perception / 4);
        }
        if (archetype->ai == CHUM_AI_SUPPORT &&
            support_heal(game, index))
            continue;
        if ((archetype->ai == CHUM_AI_HUNTER ||
             archetype->ai == CHUM_AI_MATRIX_LINKED) &&
            matrix_target >= 0 && matrix_target < CHUM_CREW_COUNT &&
            member_conscious(&game->crew[matrix_target]))
            target = matrix_target;
        distance = battle_distance(enemy->x, enemy->y,
                                   game->crew[target].battle_x,
                                   game->crew[target].battle_y);
        if (archetype->ai == CHUM_AI_SABOTEUR &&
            (game->facility_awareness < 100 ||
             (facility_battle(game) &&
              game->reinforcement_timer == 0))) {
            game->facility_awareness = clamp_int(
                game->facility_awareness + 12, 0, 100);
            facility_add_noise(game, 6);
            refresh_facility_alert(game);
            if (facility_battle(game) &&
                game->facility_alert >= CHUM_ALERT_ALARMED &&
                game->reinforcement_timer == 0)
                game->reinforcement_timer = 2;
            set_message(
                game,
                "A hostile saboteur cuts the grid and advances the alarm.");
            continue;
        }
        if (enemy->magazine <= 0) {
            int loaded = minimum_int(3, enemy->reserve_ammo);
            if (loaded > 0) {
                enemy->magazine = loaded;
                enemy->reserve_ammo -= loaded;
                start_reload_feedback(
                    game, special_feedback_enemy_actor(index),
                    enemy->archetype, loaded);
                (void)snprintf(
                    game->message, sizeof game->message,
                    "%s reloads %d round%s instead of attacking.",
                    archetype->name, loaded, loaded == 1 ? "" : "s");
            } else {
                enemy->morale = maximum_int(0, enemy->morale - 15);
                if (enemy->morale == 0)
                    surrender_enemy(game, index);
                else
                    (void)move_enemy_away(
                        game, index, target, overwatch_unavailable);
            }
            continue;
        }
        if (enemy->morale <= 12 ||
            (archetype->tactic == CHUM_ENEMY_PRESSURE ?
             enemy->hp * 6 <= enemy->max_hp :
             (archetype->tactic == CHUM_ENEMY_GUARD ?
              enemy->hp * 3 <= enemy->max_hp :
              enemy->hp * 4 <= enemy->max_hp))) {
            if (!move_enemy_away(
                    game, index, target, overwatch_unavailable))
                surrender_enemy(game, index);
            continue;
        }
        if ((archetype->ai == CHUM_AI_COVER ||
             archetype->tactic == CHUM_ENEMY_GUARD) &&
            !battle_cover_at(game, enemy->x, enemy->y) &&
            move_enemy_to_adjacent_cover(
                game, index, target, overwatch_unavailable))
            continue;
        if (archetype->ai == CHUM_AI_BREACHER) {
            if (distance > 1) {
                move_enemy_toward(
                    game, index, target, overwatch_unavailable);
            } else {
                int damage = archetype->damage + 1 +
                    (archetype->tactic == CHUM_ENEMY_PRESSURE ? 1 : 0);
                enemy->magazine--;
                damage = panic_fire_damage(
                    archetype, enemy, damage);
                damage_crew(game, index, target, damage);
            }
            if (!physical_phase_crew_ready(
                    game, matrix_host_phase, phase_event))
                return false;
            continue;
        }
        if ((archetype->ai == CHUM_AI_RANGED ||
             archetype->ai == CHUM_AI_SENTRY ||
             archetype->ai == CHUM_AI_SUPPORT ||
             archetype->ai == CHUM_AI_SUPPRESSOR ||
             archetype->ai == CHUM_AI_CONTROLLER ||
             archetype->ai == CHUM_AI_ADEPT ||
             archetype->ai == CHUM_AI_MATRIX_LINKED) &&
            distance < archetype->preferred_range &&
            battle_los(
                game, enemy->x, enemy->y,
                game->crew[target].battle_x,
                game->crew[target].battle_y) &&
            move_enemy_away(
                game, index, target, overwatch_unavailable))
            continue;
        if (distance <= archetype->range &&
            battle_los(game, enemy->x, enemy->y,
                       game->crew[target].battle_x,
                       game->crew[target].battle_y)) {
            int damage = archetype->damage +
                         (int)(next_random(game) % UINT32_C(4));
            enemy->magazine--;
            if (archetype->tactic == CHUM_ENEMY_PRESSURE)
                damage += 1;
            else if (archetype->tactic == CHUM_ENEMY_OPPORTUNIST &&
                     game->crew[target].hp * 2 <=
                         game->crew[target].max_hp)
                damage += 2;
            if (game->trace >= 80) damage += 2;
            if (archetype->ai == CHUM_AI_HUNTER &&
                target == matrix_target)
                damage += 3;
            if (archetype->ai == CHUM_AI_ADEPT)
                damage += 1;
            damage = panic_fire_damage(
                archetype, enemy, damage);
            if (archetype->ai == CHUM_AI_CONTROLLER) {
                int stun = 2;
                bool down = add_stun(game, target, stun);
                if (!down)
                    game->crew[target].status = CHUM_STATUS_JAMMED;
                (void)snprintf(
                    game->message, sizeof game->message,
                    "%s tangles %s for %d Stun.",
                    archetype->name,
                    game_crew_member_name(game, target), stun);
            } else if (archetype->ai == CHUM_AI_ADEPT) {
                bool down = add_stun(game, target, 1);
                if (!down)
                    damage_crew(game, index, target, damage);
            } else {
                damage_crew(game, index, target, damage);
                if (archetype->ai == CHUM_AI_SUPPRESSOR) {
                    int nearby = suppress_nearby_crew(game, target);
                    if (nearby > 0)
                        (void)snprintf(
                            game->message, sizeof game->message,
                            "%s pins %s and %d nearby runner%s.",
                            archetype->name,
                            game_crew_member_name(game, target),
                            nearby, nearby == 1 ? "" : "s");
                }
                if (archetype->ai == CHUM_AI_MATRIX_LINKED) {
                    game->trace = minimum_int(99, game->trace + 8);
                    (void)snprintf(
                        game->message, sizeof game->message,
                        "%s hits %s and raises physical trace to %d.",
                        archetype->name,
                        game_crew_member_name(game, target),
                        game->trace);
                }
            }
        } else {
            move_enemy_toward(
                game, index, target, overwatch_unavailable);
        }
        if (!physical_phase_crew_ready(
                game, matrix_host_phase, phase_event))
            return false;
    }
    if (game->mode != GAME_MODE_ENCOUNTER) return true;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->combat_round++;
    game->cover = 0;
    if (game->reinforcement_timer > 0) {
        game->reinforcement_timer--;
        if (game->reinforcement_timer == 0)
            add_reinforcement(game);
    }
    if (game->trace > 0) game->trace--;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (game->crew[index].status == CHUM_STATUS_SUPPRESSED)
            game->crew[index].status = CHUM_STATUS_CLEAR;
    if (disabled)
        set_message(game, "Cipher's spoof costs every hostile its action.");
    return true;
}

void enemy_turn(game_state *game)
{
    (void)physical_combat_phase(
        game, game->active_crew, game->active_crew, false, NULL);
}

void spend_action_points(game_state *game, int cost)
{
    game->action_points -= cost;
    if (game->action_points <= 0 && game->mode == GAME_MODE_ENCOUNTER) {
        if (game->combat_paused) {
            game->action_points = 0;
            game->combat_paused = 0;
            set_message(
                game,
                "Tactical command budget spent. Live cadence resumes.");
        } else {
            enemy_turn(game);
        }
    }
}

game_event game_action(game_state *game)
{
    const chum_area_action *action;
    if (!game) return GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_NEW_GAME)
        return game_new_game_confirm(game);
    if (game->mode == GAME_MODE_CHARACTER) {
        if (game->character_section == CHUM_CHARACTER_ATTRIBUTES)
            return game_buy_attribute(
                game, game->character_crew,
                (chum_attribute)game->character_cursor);
        else if (game->character_section == CHUM_CHARACTER_SKILLS)
            return game_buy_skill(
                game, game->character_crew,
                (chum_skill)game->character_cursor);
        else {
            chum_derived_stat stat =
                (chum_derived_stat)game->character_cursor;
            (void)snprintf(
                game->message, sizeof game->message,
                "%s: %s",
                game_derived_stat_name(stat),
                game_derived_stat_purpose(stat));
            return GAME_EVENT_CONFIRM;
        }
    }
    if (game->mode == GAME_MODE_INVENTORY) {
        if (game->economy_owner < 0) return GAME_EVENT_NONE;
        if (game->economy_section == CHUM_INVENTORY_ITEMS)
            return game_inventory_use(
                game, game->economy_owner, game->economy_cursor);
        if (game->economy_section == CHUM_INVENTORY_EQUIPMENT) {
            const chum_equipment *equipment =
                game_content_equipment(game->economy_cursor);
            if (!equipment) return GAME_EVENT_NONE;
            if (equipment->slot == CHUM_SLOT_CYBERWARE) {
                set_message(game, "Use clinic services to install cyberware.");
                return GAME_EVENT_CONFIRM;
            }
            return game_equip(
                       game, game->economy_owner, equipment->slot,
                       game->economy_cursor) ?
                   GAME_EVENT_CONFIRM : GAME_EVENT_NONE;
        }
        return GAME_EVENT_NONE;
    }
    if (game->mode == GAME_MODE_VENDOR)
        return game_vendor_buy(
            game, game->economy_owner, game->economy_section,
            game->economy_cursor);
    if (game->mode == GAME_MODE_SERVICES)
        return game_service_purchase(
            game, (chum_service)game->service_cursor,
            game->economy_owner);
    if (game->mode == GAME_MODE_TERMINAL)
        return game_terminal_action(game);
    if (game->mode == GAME_MODE_CINEMATIC)
        return game_cinematic_advance(game);
    if (game->mode == GAME_MODE_JOURNAL)
        return game_journal_replay(game);
    if (game->mode == GAME_MODE_INTERLUDE)
        return game_interlude_advance(game);
    if (game->mode == GAME_MODE_ENCOUNTER)
        return game_tactical_action(game, CHUM_ACTION_FIRE);
    if (game->mode == GAME_MODE_MATRIX)
        return game_matrix_action(game, game->matrix_program);
    if (game->mode == GAME_MODE_DIALOGUE) return GAME_EVENT_NONE;
    action = nearby_area_action(
        game, CHUM_AREA_TRIGGER_ACTION, -1, true);
    if (action) return execute_area_action(game, action, false);
    if (nearby_area_effect(game, CHUM_AREA_EFFECT_DIALOGUE))
        set_message(
            game,
            "This fixer stays dark until the current contract chain advances.");
    else
        set_message(game, "No authored area action is within reach.");
    return GAME_EVENT_CONFIRM;
}

bool target_in_weapon_range(const game_state *game,
                                   const chum_crew_member *actor,
                                   const chum_enemy *enemy, int bonus)
{
    return battle_distance(actor->battle_x, actor->battle_y,
                           enemy->x, enemy->y) <=
               member_weapon_range(actor) + bonus &&
           battle_los(game, actor->battle_x, actor->battle_y,
                      enemy->x, enemy->y);
}

bool game_standard_attack_aim(game_state *game, int crew_index,
                              int enemy_index)
{
    chum_shot_preview preview;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        enemy_index < 0 || enemy_index >= game->enemy_count ||
        !member_conscious(&game->crew[crew_index]) ||
        !enemy_active(&game->enemies[enemy_index]))
        return false;
    game->standard_aim_actor = crew_index;
    game->standard_aim_target = enemy_index;
    game->movement_held = 0;
    (void)game_standard_attack_preview(
        game, crew_index, enemy_index, &preview);
    return preview.can_fire;
}

bool game_standard_attack_preview(const game_state *game, int crew_index,
                                  int enemy_index,
                                  chum_shot_preview *preview)
{
    const chum_crew_member *actor;
    const chum_enemy *target;
    const chum_equipment *weapon;
    chum_derived_stats derived;
    int raw_min;
    int raw_max;
    int modifier;
    int chance;
    if (preview) (void)memset(preview, 0, sizeof *preview);
    if (!game || !preview || game->mode != GAME_MODE_ENCOUNTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        enemy_index < 0 || enemy_index >= game->enemy_count ||
        !member_conscious(&game->crew[crew_index]) ||
        !enemy_active(&game->enemies[enemy_index]))
        return false;
    actor = &game->crew[crew_index];
    target = &game->enemies[enemy_index];
    weapon = game_content_equipment(actor->weapon_id);
    if (!game_derive_stats(actor, &derived)) return false;
    preview->valid_target = true;
    preview->distance = battle_distance(
        actor->battle_x, actor->battle_y, target->x, target->y);
    preview->weapon_range = member_weapon_range(actor);
    preview->optimal_range = weapon ? weapon->optimal_range : 0;
    preview->action_cost = weapon ? weapon->action_cost : 0;
    preview->noise = weapon ? weapon->noise : 0;
    preview->in_range = preview->distance <= preview->weapon_range;
    preview->line_of_sight = battle_los(
        game, actor->battle_x, actor->battle_y, target->x, target->y);
    preview->target_in_cover =
        battle_cover_at(game, target->x, target->y);
    preview->armor = target->armor;
    preview->can_fire =
        preview->in_range && preview->line_of_sight && weapon &&
        actor->weapon_ammo[actor->weapon_id] > 0 &&
        game->action_points >= preview->action_cost;
    preview->range_modifier =
        preview->distance <= preview->optimal_range ?
        6 : -(preview->distance - preview->optimal_range) * 8;

    raw_min = member_weapon_damage(actor) + derived.firearm_score / 8;
    raw_max = raw_min + 3;
    if (actor->status == CHUM_STATUS_SUPPRESSED) {
        raw_min -= 2;
        raw_max -= 2;
    }
    if (target->alert == 0) {
        raw_min = raw_min * CHUM_AMBUSH_DAMAGE_NUMERATOR /
                  CHUM_AMBUSH_DAMAGE_DENOMINATOR;
        raw_max = raw_max * CHUM_AMBUSH_DAMAGE_NUMERATOR /
                  CHUM_AMBUSH_DAMAGE_DENOMINATOR;
    }
    modifier = -target->armor -
               (preview->target_in_cover ? 2 : 0) +
               (target->status == CHUM_STATUS_MARKED ? 3 : 0) +
               preview->range_modifier / 4;
    preview->damage_min = maximum_int(1, raw_min + modifier);
    preview->damage_max = maximum_int(1, raw_max + modifier);

    if (!preview->can_fire) {
        preview->hit_chance = 0;
        return true;
    }
    chance = 45 + derived.firearm_score * 2 +
             member_cyberware(actor) * 2 + actor->loyalty -
             maximum_int(0, preview->distance - 1) * 3;
    chance += preview->range_modifier;
    if (weapon) chance += weapon->accuracy * 4;
    if (preview->target_in_cover) chance -= 18;
    if (actor->status == CHUM_STATUS_SUPPRESSED) chance -= 16;
    if (target->status == CHUM_STATUS_MARKED) chance += 12;
    if (target->status == CHUM_STATUS_JAMMED) chance += 8;
    if (chance < 15) chance = 15;
    if (chance > 95) chance = 95;
    preview->hit_chance = chance;
    return true;
}

static void set_standard_aim_message(game_state *game)
{
    chum_shot_preview preview;
    const chum_enemy *target;
    const chum_enemy_archetype *archetype;
    if (!game || game->standard_aim_actor < 0 ||
        game->standard_aim_target < 0 ||
        !game_standard_attack_preview(
            game, game->standard_aim_actor,
            game->standard_aim_target, &preview))
        return;
    target = &game->enemies[game->standard_aim_target];
    archetype = game_content_enemy(target->archetype);
    if (!preview.line_of_sight)
        (void)snprintf(game->message, sizeof game->message,
                       "%s: line of sight blocked. 6 target. Backspace cancels.",
                       archetype->name);
    else if (!preview.in_range)
        (void)snprintf(game->message, sizeof game->message,
                       "%s: range %d/%d. Move closer or press 6.",
                       archetype->name, preview.distance,
                       preview.weapon_range);
    else if (game->crew[game->standard_aim_actor].weapon_ammo[
                 game->crew[game->standard_aim_actor].weapon_id] <= 0)
        set_message(game, "Weapon empty. Press 8 to reload compatible ammo.");
    else if (game->action_points < preview.action_cost)
        (void)snprintf(
            game->message, sizeof game->message,
            "Shot needs %d AP; %d remain. End or switch tactics.",
            preview.action_cost, game->action_points);
    else
        (void)snprintf(
            game->message, sizeof game->message,
            "%s: HIT %d%% DMG %d-%d AP%d N%d. Enter/Z fire.",
            archetype->name, preview.hit_chance,
            preview.damage_min, preview.damage_max,
            preview.action_cost, preview.noise);
}

bool move_active_toward_target(game_state *game)
{
    int queue_x[CHUM_ENCOUNTER_COLUMNS * CHUM_ENCOUNTER_ROWS];
    int queue_y[CHUM_ENCOUNTER_COLUMNS * CHUM_ENCOUNTER_ROWS];
    int previous_x[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS];
    int previous_y[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS];
    bool visited[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS] = {{false}};
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    chum_crew_member *actor;
    chum_enemy *target;
    int head = 0;
    int tail = 0;
    int goal_x = -1;
    int goal_y = -1;
    int index;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        game->target_enemy < 0 || game->target_enemy >= game->enemy_count)
        return false;
    actor = &game->crew[game->active_crew];
    target = &game->enemies[game->target_enemy];
    queue_x[tail] = actor->battle_x;
    queue_y[tail] = actor->battle_y;
    tail++;
    visited[actor->battle_y][actor->battle_x] = true;
    previous_x[actor->battle_y][actor->battle_x] = actor->battle_x;
    previous_y[actor->battle_y][actor->battle_x] = actor->battle_y;
    while (head < tail) {
        int x = queue_x[head];
        int y = queue_y[head];
        head++;
        if ((x != actor->battle_x || y != actor->battle_y) &&
            battle_distance(x, y, target->x, target->y) <=
                member_weapon_range(actor) &&
            battle_los(game, x, y, target->x, target->y)) {
            goal_x = x;
            goal_y = y;
            break;
        }
        for (index = 0; index < 4; ++index) {
            int next_x = x + directions[index][0];
            int next_y = y + directions[index][1];
            if (next_x < 0 || next_x >= CHUM_ENCOUNTER_COLUMNS ||
                next_y < 0 || next_y >= CHUM_ENCOUNTER_ROWS ||
                visited[next_y][next_x] ||
                !battle_tile_open(game, next_x, next_y) ||
                encounter_retreat_cell(game, next_x, next_y) ||
                    battle_enemy_occupied(game, next_x, next_y, -1))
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
    while (previous_x[goal_y][goal_x] != actor->battle_x ||
           previous_y[goal_y][goal_x] != actor->battle_y) {
        int next_x = previous_x[goal_y][goal_x];
        int next_y = previous_y[goal_y][goal_x];
        goal_x = next_x;
        goal_y = next_y;
    }
    return game_move(game, goal_x - actor->battle_x,
                     goal_y - actor->battle_y) != GAME_EVENT_NONE;
}

bool move_active_toward_cell(
    game_state *game, int target_x, int target_y, int stop_distance)
{
    int queue_x[CHUM_ENCOUNTER_COLUMNS * CHUM_ENCOUNTER_ROWS];
    int queue_y[CHUM_ENCOUNTER_COLUMNS * CHUM_ENCOUNTER_ROWS];
    int previous_x[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS];
    int previous_y[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS];
    bool visited[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS] = {{false}};
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    chum_crew_member *actor;
    int head = 0;
    int tail = 0;
    int goal_x = -1;
    int goal_y = -1;
    int index;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        target_x < 0 || target_x >= CHUM_ENCOUNTER_COLUMNS ||
        target_y < 0 || target_y >= CHUM_ENCOUNTER_ROWS)
        return false;
    actor = &game->crew[game->active_crew];
    if (battle_distance(
            actor->battle_x, actor->battle_y,
            target_x, target_y) <= stop_distance)
        return true;
    queue_x[tail] = actor->battle_x;
    queue_y[tail] = actor->battle_y;
    tail++;
    visited[actor->battle_y][actor->battle_x] = true;
    previous_x[actor->battle_y][actor->battle_x] = actor->battle_x;
    previous_y[actor->battle_y][actor->battle_x] = actor->battle_y;
    while (head < tail) {
        int x = queue_x[head];
        int y = queue_y[head];
        head++;
        if ((x != actor->battle_x || y != actor->battle_y) &&
            battle_distance(x, y, target_x, target_y) <= stop_distance) {
            goal_x = x;
            goal_y = y;
            break;
        }
        for (index = 0; index < 4; ++index) {
            int next_x = x + directions[index][0];
            int next_y = y + directions[index][1];
            if (next_x < 0 || next_x >= CHUM_ENCOUNTER_COLUMNS ||
                next_y < 0 || next_y >= CHUM_ENCOUNTER_ROWS ||
                visited[next_y][next_x] ||
                !battle_tile_open(game, next_x, next_y) ||
                encounter_retreat_cell(game, next_x, next_y) ||
                battle_enemy_occupied(game, next_x, next_y, -1))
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
    while (previous_x[goal_y][goal_x] != actor->battle_x ||
           previous_y[goal_y][goal_x] != actor->battle_y) {
        int next_x = previous_x[goal_y][goal_x];
        int next_y = previous_y[goal_y][goal_x];
        goal_x = next_x;
        goal_y = next_y;
    }
    return game_move(
               game, goal_x - actor->battle_x,
               goal_y - actor->battle_y) != GAME_EVENT_NONE;
}

static game_event use_tactical_item(game_state *game)
{
    chum_crew_member *actor = &game->crew[game->active_crew];
    if (actor->hp < actor->max_hp && actor->inventory[0] > 0) {
        actor->inventory[0]--;
        actor->hp = minimum_int(actor->max_hp,
                                actor->hp + game_content_item(0)->power);
        set_message(game, "Medpatch seals trauma and restores 30 HP.");
    } else if (actor->inventory[1] > 0 &&
               game->target_enemy >= 0 &&
               game->target_enemy < game->enemy_count) {
        int target = game->target_enemy;
        int target_x = game->enemies[target].x;
        int target_y = game->enemies[target].y;
        int friendly_hits = 0;
        int index;
        actor->inventory[1]--;
        facility_add_noise(game, 12);
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *friendly = &game->crew[index];
            int friendly_damage;
            if (index == game->active_crew ||
                !member_conscious(friendly) ||
                battle_distance(
                    target_x, target_y,
                    friendly->battle_x, friendly->battle_y) > 1)
                continue;
            friendly_damage = maximum_int(
                1, game_content_item(1)->power / 2 -
                   member_armor(friendly));
            friendly->hp = maximum_int(
                0, friendly->hp - friendly_damage);
            friendly->status = CHUM_STATUS_BURNING;
            (void)game_loyalty_change(
                game, index, CHUM_LOYALTY_FRIENDLY_HARM, 0);
            if (friendly->hp == 0) {
                friendly->runner_state = CHUM_RUNNER_INCAPACITATED;
                friendly->overwatch = 0;
                friendly->sustained_spell = -1;
                friendly->magic_barrier = 0;
            }
            friendly_hits++;
        }
        for (index = 0;
             index < game->enemy_count &&
             game->mode == GAME_MODE_ENCOUNTER;
             ++index) {
            if (!enemy_active(&game->enemies[index]) ||
                battle_distance(
                    target_x, target_y,
                    game->enemies[index].x,
                    game->enemies[index].y) > 1)
                continue;
            if (damage_enemy_from_crew(
                    game, index, game_content_item(1)->power, true))
                break;
            game->enemies[index].status = CHUM_STATUS_BURNING;
        }
        wake_hostiles_near(
            game, target_x, target_y, CHUM_ATTACK_NO_WEAPON_NOISE);
        if (friendly_hits > 0)
            (void)snprintf(
                game->message, sizeof game->message,
                "Frag charge catches %d teammate%s; injury and lost trust persist.",
                friendly_hits, friendly_hits == 1 ? "" : "s");
        else
            set_message(
                game,
                "Frag charge saturates the target zone; blast noise reaches security.");
    } else if (actor->inventory[2] > 0 && game->target_enemy >= 0) {
        const chum_equipment *weapon =
            game_content_equipment(actor->weapon_id);
        int target = game->target_enemy;
        int noise = weapon ?
            weapon->noise : CHUM_ATTACK_NO_WEAPON_NOISE;
        actor->inventory[2]--;
        if (resolve_crew_attack_damage(
                game, target,
                member_weapon_damage(actor) +
                game_content_item(2)->power, true, noise))
            return GAME_EVENT_HIT;
        set_message(game, "AP magazine punches through hostile armor.");
    } else if (actor->inventory[3] > 0) {
        actor->inventory[3]--;
        actor->edge = minimum_int(actor->max_edge,
                                  actor->edge + game_content_item(3)->power);
        set_message(game, "Edge stim restores the operative's reserves.");
    } else {
        set_message(game, "No useful field item is available.");
        return GAME_EVENT_NONE;
    }
    spend_action_points(game, 1);
    return GAME_EVENT_CONFIRM;
}

game_event game_reload(game_state *game, int crew_index)
{
    chum_crew_member *member;
    const chum_equipment *weapon;
    int ammo_id;
    int needed;
    int loaded;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        !member_conscious(&game->crew[crew_index]) ||
        game->action_points < 1)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    weapon = game_content_equipment(member->weapon_id);
    if (!weapon || weapon->slot != CHUM_SLOT_WEAPON ||
        weapon->ammo_id < 0 || weapon->ammo_id >= CHUM_AMMO_COUNT)
        return GAME_EVENT_NONE;
    ammo_id = weapon->ammo_id;
    needed = weapon->magazine - member->weapon_ammo[member->weapon_id];
    if (needed <= 0) {
        set_message(game, "Magazine is already full.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->ammo[ammo_id] <= 0) {
        set_message(game, "No compatible reserve ammunition remains.");
        return GAME_EVENT_CONFIRM;
    }
    loaded = minimum_int(needed, member->ammo[ammo_id]);
    member->ammo[ammo_id] -= loaded;
    member->weapon_ammo[member->weapon_id] += loaded;
    clear_standard_attack(game);
    start_reload_feedback(game, crew_index, member->weapon_id, loaded);
    (void)snprintf(game->message, sizeof game->message,
                   "%s reloads %d round%s; %d remain in reserve.",
                   game_crew_member_name(game, crew_index), loaded,
                   loaded == 1 ? "" : "s", member->ammo[ammo_id]);
    spend_action_points(game, 1);
    return GAME_EVENT_CONFIRM;
}

static bool actor_near_feature(
    const game_state *game, const chum_crew_member *actor,
    char feature, int *feature_x, int *feature_y)
{
    int x;
    int y;
    for (y = 0; y < CHUM_ENCOUNTER_ROWS; ++y)
        for (x = 0; x < CHUM_ENCOUNTER_COLUMNS; ++x)
            if (battle_tile(game, x, y) == feature &&
                battle_distance(
                    actor->battle_x, actor->battle_y, x, y) <= 1) {
                if (feature_x) *feature_x = x;
                if (feature_y) *feature_y = y;
                return true;
            }
    return false;
}

game_event tactical_interact(game_state *game)
{
    chum_crew_member *actor = &game->crew[game->active_crew];
    chum_derived_stats derived;
    if (actor_near_feature(game, actor, 'd', NULL, NULL) &&
        !game->facility_door_open) {
        int score = game_derive_stats(actor, &derived) ?
                    derived.security_score : 0;
        if (score >= 10 || game->sensors_disabled) {
            game->facility_door_open = 1;
            facility_add_noise(game, game->sensors_disabled ? 1 : 3);
            (void)snprintf(
                game->message, sizeof game->message,
                "Security %d opens the facility door.", score);
        } else {
            facility_add_noise(game, 8);
            set_message(
                game,
                "The door rejects the bypass; alarm awareness rises.");
        }
        spend_action_points(game, 1);
        return GAME_EVENT_CONFIRM;
    }
    if (actor_near_feature(game, actor, 't', NULL, NULL)) {
        int score = game_derive_stats(actor, &derived) ?
                    derived.security_score : 0;
        if (score >= 12) {
            game->sensors_disabled = 1;
            game->facility_door_open = 1;
            game->reinforcement_timer = 0;
            game->facility_awareness = maximum_int(
                0, game->facility_awareness - 20);
            set_message(
                game,
                "Tactical terminal blinds sensors and cancels reinforcements.");
        } else {
            facility_add_noise(game, 10);
            if (game->facility_alert < CHUM_ALERT_ALARMED)
                game->facility_alert = CHUM_ALERT_ALARMED;
            remember_facility_alert(game);
            set_message(
                game,
                "Terminal bypass fails; security confirms the intrusion.");
        }
        spend_action_points(game, 1);
        return GAME_EVENT_CONFIRM;
    }
    if (actor_near_feature(game, actor, 'o', NULL, NULL)) {
        if (game->facility_objective_secured) {
            set_message(game, "The protected objective is already secured.");
            return GAME_EVENT_CONFIRM;
        }
        secure_facility_objective(
            game, CHUM_FACILITY_TACTICAL, CHUM_OUTCOME_LOUD);
        if (!enemies_alive(game)) {
            finish_encounter(game);
            return GAME_EVENT_REWARD;
        }
        set_message(
            game,
            "Objective secured under fire. Escape or neutralize the response.");
        spend_action_points(game, 1);
        return GAME_EVENT_REWARD;
    }
    set_message(
        game,
        "No adjacent door, terminal, or objective can be interacted with.");
    return GAME_EVENT_CONFIRM;
}

static void start_cyberware_feedback(game_state *game, int crew_index)
{
    const chum_crew_member *member;
    const chum_equipment *equipment;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return;
    member = &game->crew[crew_index];
    equipment = game_content_equipment(member->cyberware_id);
    if (!equipment || equipment->slot != CHUM_SLOT_CYBERWARE ||
        equipment->cyberware_effect == CHUM_CYBERWARE_NONE ||
        (member->installed_cyberware_mask &
         equipment_bit(member->cyberware_id)) == 0u)
        return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_CYBERWARE,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        crew_index,
        game->target_enemy,
        member->cyberware_id,
        equipment->power,
        0,
        0,
        0
    };
    game->flash_ticks = maximum_int(game->flash_ticks, 2);
}

game_event game_tactical_action(game_state *game, chum_action action)
{
    chum_crew_member *actor;
    chum_enemy *target;
    int cost = 1;
    int damage;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        game->active_crew < 0 || game->active_crew >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    actor = &game->crew[game->active_crew];
    if (!member_conscious(actor) || game->action_points <= 0)
        return GAME_EVENT_NONE;

    if (action == CHUM_ACTION_TARGET) {
        bool was_aiming = game->standard_aim_actor >= 0;
        int next = next_living_enemy(game, game->target_enemy);
        if (next < 0) return GAME_EVENT_NONE;
        game->target_enemy = next;
        clear_standard_attack(game);
        if (was_aiming) {
            (void)game_standard_attack_aim(game, game->active_crew, next);
            set_standard_aim_message(game);
        }
        else
            (void)snprintf(
                game->message, sizeof game->message,
                "Target %d selected: %s. Press 1 to preview a shot.",
                next + 1,
                game_content_enemy(game->enemies[next].archetype)->name);
        return GAME_EVENT_CONFIRM;
    }
    if (game->standard_aim_actor >= 0 &&
        action != CHUM_ACTION_AIM &&
        action != CHUM_ACTION_FIRE &&
        action != CHUM_ACTION_RELOAD) {
        set_message(game,
                    "Confirm the aimed shot or press Backspace to cancel it.");
        return GAME_EVENT_NONE;
    }
    if (action == CHUM_ACTION_RELOAD)
        return game_reload(game, game->active_crew);
    if (action == CHUM_ACTION_ITEM) return use_tactical_item(game);
    if (action == CHUM_ACTION_POSTURE) {
        game->crew_posture[game->active_crew] =
            (chum_runner_posture)(
                ((int)game->crew_posture[game->active_crew] + 1) % 3);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s posture: %s. Companion phases use its explicit rules.",
            game_crew_member_name(game, game->active_crew),
            game_posture_name(game->crew_posture[game->active_crew]));
        spend_action_points(game, 1);
        return GAME_EVENT_CONFIRM;
    }
    if (action == CHUM_ACTION_INTERACT)
        return tactical_interact(game);
    if (action == CHUM_ACTION_SPELL)
        return game_spell_cast(game, game->active_crew);
    if (action == CHUM_ACTION_SWITCH) {
        int next = next_living_crew(game, game->active_crew);
        if (next < 0 || next == game->active_crew) return GAME_EVENT_NONE;
        clear_standard_attack(game);
        game->active_crew = next;
        sync_player_to_active_encounter(game);
        game->cover = battle_cover_at(game, game->crew[next].battle_x,
                                      game->crew[next].battle_y) ? 1 : 0;
        (void)snprintf(game->message, sizeof game->message,
                       "%s rotates in at %d,%d.",
                       game_crew_member_name(game, next),
                       game->crew[next].battle_x, game->crew[next].battle_y);
        spend_action_points(game, 1);
        return GAME_EVENT_CONFIRM;
    }
    if (action == CHUM_ACTION_COVER) {
        game->cover = battle_cover_at(game, actor->battle_x,
                                      actor->battle_y) ? 3 : 2;
        set_message(game, "The active operative braces in available cover.");
        spend_action_points(game, 1);
        return GAME_EVENT_CONFIRM;
    }
    if (action == CHUM_ACTION_OVERWATCH) {
        if (actor->weapon_ammo[actor->weapon_id] <= 0) {
            set_message(game, "Overwatch cannot arm with an empty weapon.");
            return GAME_EVENT_CONFIRM;
        }
        if (game->action_points < 2) {
            set_message(game, "Overwatch requires two AP.");
            return GAME_EVENT_NONE;
        }
        actor->overwatch = 1;
        set_message(game, "Overwatch armed; the next hostile move draws fire.");
        spend_action_points(game, 2);
        return GAME_EVENT_CONFIRM;
    }
    if (game->target_enemy < 0 || game->target_enemy >= game->enemy_count ||
        !enemy_active(&game->enemies[game->target_enemy]))
        game->target_enemy = next_living_enemy(game, game->target_enemy);
    if (game->target_enemy < 0) return GAME_EVENT_NONE;
    target = &game->enemies[game->target_enemy];

    if (action == CHUM_ACTION_MELEE ||
        action == CHUM_ACTION_NONLETHAL) {
        chum_derived_stats derived;
        const chum_equipment *close_weapon =
            game_content_equipment(actor->weapon_id);
        int distance = battle_distance(
            actor->battle_x, actor->battle_y, target->x, target->y);
        int attack_noise = CHUM_ATTACK_NO_WEAPON_NOISE;
        int score;
        clear_special_feedback(game);
        if (action == CHUM_ACTION_MELEE) {
            clear_standard_attack(game);
            game->standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS;
            game->standard_attack_actor = game->active_crew;
            game->standard_attack_target = -game->target_enemy - 2;
        }
        if (distance != 1) {
            set_message(
                game,
                action == CHUM_ACTION_MELEE ?
                "Pistol-butt swing falls short; move adjacent to connect." :
                "Close actions require an adjacent active hostile.");
            return action == CHUM_ACTION_MELEE ?
                   GAME_EVENT_MELEE : GAME_EVENT_CONFIRM;
        }
        if (!game_derive_stats(actor, &derived))
            return GAME_EVENT_NONE;
        score = derived.close_combat_score;
        if (action == CHUM_ACTION_NONLETHAL) {
            clear_standard_attack(game);
            int pressure = 12 + score;
            if (game->action_points < 2) {
                set_message(game, "Nonlethal restraint requires two AP.");
                return GAME_EVENT_CONFIRM;
            }
            target->morale = maximum_int(0, target->morale - pressure);
            target->status = CHUM_STATUS_SUPPRESSED;
            start_impact_feedback(
                game, game->active_crew, game->target_enemy, pressure);
            wake_hostiles_near(
                game, target->x, target->y,
                CHUM_ATTACK_NO_WEAPON_NOISE);
            if (target->morale == 0) {
                surrender_enemy(game, game->target_enemy);
                if (game->mode != GAME_MODE_ENCOUNTER)
                    return GAME_EVENT_REWARD;
                set_message(
                    game,
                    "Nonlethal restraint forces a surrender; the target is captured.");
            } else {
                (void)snprintf(
                    game->message, sizeof game->message,
                    "Restraint pressure %d; hostile morale falls to %d.",
                    pressure, target->morale);
            }
            spend_action_points(game, 2);
            return GAME_EVENT_HIT;
        }
        if (close_weapon &&
            close_weapon->weapon_role == CHUM_WEAPON_MELEE &&
            actor->weapon_ammo[actor->weapon_id] > 0) {
            attack_noise = close_weapon->noise;
            actor->weapon_ammo[actor->weapon_id]--;
            facility_add_noise(
                game, maximum_int(1, close_weapon->noise));
            damage = close_weapon->power + score + target->armor / 2;
        } else {
            facility_add_noise(game, 1);
            damage = CHUM_MELEE_BASE_DAMAGE + score + target->armor / 2;
        }
        start_impact_feedback(
            game, game->active_crew, game->target_enemy, damage);
        if (resolve_crew_attack_damage(
                game, game->target_enemy, damage, false, attack_noise))
            return GAME_EVENT_MELEE_HIT;
        (void)snprintf(
            game->message, sizeof game->message,
            "%s uses skill %d for %d raw damage.",
            close_weapon &&
            close_weapon->weapon_role == CHUM_WEAPON_MELEE ?
                close_weapon->name : "Pistol butt",
            score, damage);
        spend_action_points(game, 1);
        return GAME_EVENT_MELEE_HIT;
    }
    if (action == CHUM_ACTION_AIM) {
        clear_standard_attack(game);
        (void)game_standard_attack_aim(
            game, game->active_crew, game->target_enemy);
        set_standard_aim_message(game);
        return GAME_EVENT_CONFIRM;
    }
    if (action == CHUM_ACTION_FIRE) {
        chum_shot_preview preview;
        const chum_equipment *fired_weapon;
        int aimed_actor = game->standard_aim_actor;
        int aimed_target = game->standard_aim_target;
        int roll;
        if ((aimed_actor != game->active_crew || aimed_target < 0 ||
             aimed_target >= game->enemy_count) &&
            game->accessibility_tactical_assist ==
                GAME_TACTICAL_ASSIST_QUICK) {
            (void)game_standard_attack_aim(
                game, game->active_crew, game->target_enemy);
            aimed_actor = game->standard_aim_actor;
            aimed_target = game->standard_aim_target;
        }
        if (aimed_actor != game->active_crew || aimed_target < 0 ||
            aimed_target >= game->enemy_count) {
            set_message(game, "Choose Fire with 1 before confirming the shot.");
            return GAME_EVENT_NONE;
        }
        if (!game_standard_attack_preview(
                game, aimed_actor, aimed_target, &preview) ||
            !preview.can_fire) {
            set_standard_aim_message(game);
            return GAME_EVENT_NONE;
        }
        game->target_enemy = aimed_target;
        target = &game->enemies[aimed_target];
        fired_weapon = game_content_equipment(
            game->crew[aimed_actor].weapon_id);
        roll = (int)(next_random(game) % UINT32_C(100)) + 1;
        clear_special_feedback(game);
        clear_standard_attack(game);
        game->standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS;
        game->standard_attack_actor = aimed_actor;
        game->standard_attack_target = aimed_target;
        game->crew[aimed_actor].weapon_ammo[
            game->crew[aimed_actor].weapon_id]--;
        facility_add_noise(game, preview.noise);
        if (roll > preview.hit_chance) {
            wake_hostiles_near(
                game, target->x, target->y, preview.noise);
            (void)snprintf(
                game->message, sizeof game->message,
                "%s misses %s: roll %d exceeds %d%%; noise %d.",
                game_crew_member_name(game, aimed_actor),
                game_content_enemy(target->archetype)->name,
                roll, preview.hit_chance, preview.noise);
            spend_action_points(game, preview.action_cost);
            return GAME_EVENT_ATTACK;
        }
        damage = game_standard_attack_raw_damage(game, aimed_actor);
        if (fired_weapon &&
            fired_weapon->weapon_role == CHUM_WEAPON_NONLETHAL) {
            int pressure = maximum_int(1, damage);
            target->morale = maximum_int(0, target->morale - pressure);
            target->status = CHUM_STATUS_SUPPRESSED;
            start_impact_feedback(
                game, aimed_actor, aimed_target, pressure);
            wake_hostiles_near(
                game, target->x, target->y, preview.noise);
            if (target->morale == 0) {
                surrender_enemy(game, aimed_target);
                if (game->mode != GAME_MODE_ENCOUNTER)
                    return GAME_EVENT_REWARD;
            }
            (void)snprintf(
                game->message, sizeof game->message,
                "%s lands nonlethal pressure %d; hostile morale %d.",
                fired_weapon->name, pressure, target->morale);
            spend_action_points(game, preview.action_cost);
            return GAME_EVENT_HIT;
        }
        if (fired_weapon &&
            fired_weapon->weapon_role == CHUM_WEAPON_AREA) {
            int splash;
            for (splash = 0; splash < game->enemy_count; ++splash) {
                chum_enemy *other = &game->enemies[splash];
                if (splash == aimed_target || !enemy_active(other) ||
                    battle_distance(
                        target->x, target->y,
                        other->x, other->y) > 1)
                    continue;
                (void)damage_enemy_from_crew(
                    game, splash, maximum_int(1, damage / 2), false);
            }
        }
        start_impact_feedback(game, aimed_actor, aimed_target, damage);
        if (resolve_crew_attack_damage(
                game, aimed_target, damage, false, preview.noise))
            return GAME_EVENT_HIT;
        (void)snprintf(game->message, sizeof game->message,
                       "%s hits: roll %d/%d, raw %d, armor %d, noise %d.",
                       game_crew_member_name(game, aimed_actor), roll,
                       preview.hit_chance, damage,
                       preview.armor, preview.noise);
        spend_action_points(game, preview.action_cost);
        return GAME_EVENT_HIT;
    }
    if (action == CHUM_ACTION_ROLE) {
        chum_derived_stats derived;
        cost = 2;
        if (game->action_points < cost || actor->edge <= 0) {
            set_message(game, "Role actions require two AP and one Edge.");
            return GAME_EVENT_NONE;
        }
        actor->edge--;
        clear_special_feedback(game);
        if (game->active_crew == CHUM_ROLE_STREET_SAMURAI) {
            if (!game_derive_stats(actor, &derived)) return GAME_EVENT_NONE;
            if (game->starter_archetype == CHUM_ARCHETYPE_IRON_JACKAL) {
                if (actor->weapon_ammo[actor->weapon_id] < 3) {
                    actor->edge++;
                    set_message(
                        game,
                        "Jackal Burst requires three loaded rounds.");
                    return GAME_EVENT_CONFIRM;
                }
                if (!target_in_weapon_range(game, actor, target, 1)) {
                    actor->edge++;
                    set_message(
                        game,
                        "Jackal Burst has no line of sight or range.");
                    return GAME_EVENT_NONE;
                }
                start_cyberware_feedback(game, game->active_crew);
                actor->weapon_ammo[actor->weapon_id] -= 3;
                facility_add_noise(
                    game,
                    game_content_equipment(actor->weapon_id)->noise + 3);
                damage = 11 + derived.firearm_score / 2 +
                         member_cyberware(actor) + actor->loyalty / 3;
                if (resolve_crew_attack_damage(
                        game, game->target_enemy, damage, true,
                        game_content_equipment(
                            actor->weapon_id)->noise))
                    return GAME_EVENT_HIT;
                target->status = CHUM_STATUS_MARKED;
                set_message(
                    game,
                    "Jackal Burst pierces armor and marks the target.");
            } else if (game->starter_archetype ==
                       CHUM_ARCHETYPE_GHOST_WIRE) {
                start_cyberware_feedback(game, game->active_crew);
                game->trace = minimum_int(100, game->trace + 12);
                facility_add_noise(game, 4);
                damage = 6 + derived.matrix_score +
                         member_cyberware(actor);
                if (resolve_crew_attack_damage(
                        game, game->target_enemy, damage, true,
                        CHUM_ATTACK_NO_WEAPON_NOISE))
                    return GAME_EVENT_HIT;
                target->status = CHUM_STATUS_JAMMED;
                game->enemy_disabled_turns = 1;
                set_message(
                    game,
                    "Ghost Wire forks hostile telemetry and jams the target.");
            } else {
                damage = 5 + derived.magic_score;
                facility_add_noise(game, 2);
                (void)add_stun(game, game->active_crew, 3);
                if (!crew_alive(game)) {
                    restore_crew_after_failure(game);
                    set_message(
                        game,
                        "Channeling drops the last runner. The crew wakes at the safehouse.");
                    return GAME_EVENT_ATTACK;
                }
                if (resolve_crew_attack_damage(
                        game, game->target_enemy, damage, true,
                        CHUM_ATTACK_NO_WEAPON_NOISE))
                    return GAME_EVENT_HIT;
                target->status = CHUM_STATUS_SUPPRESSED;
                set_message(
                    game,
                    "Ember Veil ignores armor; channeling adds three Stun.");
            }
        } else if (game->active_crew == CHUM_ROLE_DECKER) {
            start_cyberware_feedback(game, game->active_crew);
            game->trace = minimum_int(100, game->trace + 20);
            facility_add_noise(game, 4);
            damage = 8 + member_cyberware(actor) * 2 + actor->loyalty / 3;
            if (resolve_crew_attack_damage(
                    game, game->target_enemy, damage, true,
                    CHUM_ATTACK_NO_WEAPON_NOISE))
                return GAME_EVENT_HIT;
            target->status = CHUM_STATUS_JAMMED;
            game->enemy_disabled_turns = 1;
            set_message(game, "Ghost Hack jams the target and spoofs hostile telemetry.");
        } else {
            int index;
            int target_x = target->x;
            int target_y = target->y;
            start_cyberware_feedback(game, game->active_crew);
            facility_add_noise(game, 7);
            for (index = 0; index < game->enemy_count; ++index) {
                if (game->enemies[index].hp <= 0) continue;
                if (damage_enemy_from_crew(
                        game, index,
                        9 + member_cyberware(actor) +
                        actor->loyalty / 3, false))
                    return GAME_EVENT_HIT;
            }
            wake_hostiles_near(
                game, target_x, target_y,
                CHUM_ATTACK_NO_WEAPON_NOISE);
            game->cover = 2;
            set_message(game, "Drone Swarm suppresses the formation and screens the crew.");
        }
    }
    spend_action_points(game, cost);
    return GAME_EVENT_HIT;
}
