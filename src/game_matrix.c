/*
 * Matrix hosts, persona movement, ICE, programs, and trace.
 */

#include "game_internal.h"

bool game_matrix_generate(int owner, int tier,
                          chum_matrix_objective_kind objective,
                          chum_alert_level alert, uint32_t seed,
                          chum_matrix_generated_map *generated)
{
    static const char *const base[CHUM_MATRIX_ROWS] = {
        ".......", ".#.#.#.", ".......", ".#.#.#.", "......."
    };
    static const int candidates[17][2] = {
        {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0},
        {0, 2}, {1, 2}, {2, 2}, {3, 2}, {4, 2}, {5, 2},
        {0, 4}, {1, 4}, {2, 4}, {3, 4}, {4, 4}, {5, 4}
    };
    static const char roles[5] = {'C', 'D', 'G', 'X', 'U'};
    int order[17];
    uint32_t random_state;
    int ice_count;
    int index;
    if (!generated || owner < 0 || owner >= CHUM_FACTION_COUNT ||
        tier < 1 || tier > 4 ||
        objective < CHUM_MATRIX_RETRIEVE ||
        objective > CHUM_MATRIX_EVADE ||
        alert < CHUM_ALERT_UNAWARE || alert > CHUM_ALERT_LOCKDOWN ||
        seed == 0u)
        return false;
    for (index = 0; index < CHUM_MATRIX_ROWS; ++index)
        (void)snprintf(
            generated->rows[index], sizeof generated->rows[index],
            "%s", base[index]);
    generated->rows[0][0] = 'S';
    generated->rows[2][6] = 'O';
    generated->rows[4][6] = 'E';
    random_state = seed ^
        ((uint32_t)owner * UINT32_C(0x9e3779b9)) ^
        ((uint32_t)tier << 24) ^
        ((uint32_t)objective << 16) ^
        ((uint32_t)alert << 8);
    if (random_state == 0u) random_state = UINT32_C(0x6d2b79f5);
    for (index = 0; index < 17; ++index) order[index] = index;
    for (index = 16; index > 0; --index) {
        int replacement;
        int temporary;
        random_state ^= random_state << 13;
        random_state ^= random_state >> 17;
        random_state ^= random_state << 5;
        replacement =
            (int)(random_state % (uint32_t)(index + 1));
        temporary = order[index];
        order[index] = order[replacement];
        order[replacement] = temporary;
    }
    for (index = 0; index < 5; ++index) {
        int candidate = order[index];
        generated->rows[candidates[candidate][1]]
                       [candidates[candidate][0]] = roles[index];
    }
    ice_count = clamp_int(tier + (int)alert, 1, 5);
    for (index = 0; index < ice_count; ++index) {
        int candidate = order[index + 5];
        generated->rows[candidates[candidate][1]]
                       [candidates[candidate][0]] = 'I';
    }
    generated->ice_count = ice_count;
    generated->difficulty = tier * 10 + (int)alert * 5 + ice_count * 3;
    return true;
}

char game_matrix_node(const game_state *game, int x, int y)
{
    const chum_matrix_map *map = NULL;
    char node;
    if (!game || x < 0 || x >= CHUM_MATRIX_COLUMNS ||
        y < 0 || y >= CHUM_MATRIX_ROWS)
        return '#';
    if (game->matrix_procedural) {
        chum_matrix_generated_map generated;
        if (!game_matrix_generate(
                game->matrix_owner, game->matrix_tier,
                (chum_matrix_objective_kind)game->matrix_objective_id,
                game->matrix_alert_posture, game->matrix_system_seed,
                &generated))
            return '#';
        node = generated.rows[y][x];
    } else {
        const chum_matrix_system *system =
            game_content_matrix_system(game->matrix_system_id);
        map = system ? &system->map : game_content_matrix();
        node = map->rows[y][x];
    }
    if (facility_active(game) && game->sensors_disabled && node == 'I')
        node = '.';
    if (facility_active(game) && game->facility_door_open && node == 'X')
        node = 'C';
    if ((game->matrix_mapped_high & CHUM_MATRIX_CORE_ACCESS) != 0u &&
        node == '#')
        node = '.';
    return node;
}

bool matrix_open(const game_state *game, int x, int y)
{
    return game && x >= 0 && x < CHUM_MATRIX_COLUMNS &&
           y >= 0 && y < CHUM_MATRIX_ROWS &&
           game_matrix_node(game, x, y) != '#';
}

int matrix_ap_max(const game_state *game)
{
    const chum_cyberdeck *deck;
    if (!game || game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return CHUM_MATRIX_MAX_AP;
    deck = game_content_cyberdeck(
        game->crew[game->matrix_operator].deck_id);
    return CHUM_MATRIX_MAX_AP + (deck && deck->processing >= 7 ? 1 : 0);
}

bool game_matrix_node_mapped(const game_state *game, int x, int y)
{
    int offset = y * CHUM_MATRIX_COLUMNS + x;
    if (!game || offset < 0 ||
        offset >= CHUM_MATRIX_COLUMNS * CHUM_MATRIX_ROWS)
        return false;
    if (offset < 32)
        return (game->matrix_mapped_low &
                (UINT32_C(1) << (unsigned int)offset)) != 0u;
    return (game->matrix_mapped_high &
            (UINT32_C(1) << (unsigned int)(offset - 32))) != 0u;
}

void matrix_mark_node(game_state *game, int x, int y)
{
    int offset = y * CHUM_MATRIX_COLUMNS + x;
    if (!game || offset < 0 ||
        offset >= CHUM_MATRIX_COLUMNS * CHUM_MATRIX_ROWS)
        return;
    if (offset < 32)
        game->matrix_mapped_low |=
            UINT32_C(1) << (unsigned int)offset;
    else
        game->matrix_mapped_high |=
            UINT32_C(1) << (unsigned int)(offset - 32);
}

void matrix_update_trace_stage(game_state *game)
{
    if (!game) return;
    if (game->trace <= 0)
        game->matrix_trace_stage = CHUM_TRACE_CLEAR;
    else if (game->trace < 40)
        game->matrix_trace_stage = CHUM_TRACE_ACQUIRING;
    else if (game->trace < 75)
        game->matrix_trace_stage = CHUM_TRACE_ESCALATED;
    else {
        game->matrix_trace_stage = CHUM_TRACE_LOCKED;
        game->matrix_trace_consequence = 1;
    }
}

static void matrix_change_trace(game_state *game, int amount)
{
    if (!game) return;
    amount = game_difficulty_trace_gain(game, amount);
    game->trace = clamp_int(game->trace + amount, 0, 100);
    matrix_update_trace_stage(game);
}

void reset_matrix_session(game_state *game)
{
    if (!game) return;
    if (game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL ||
        game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_MATRIX_ICE)
        clear_special_feedback(game);
    game->matrix_ap = matrix_ap_max(game);
    game->matrix_blocked = 0;
    game->matrix_map_visible = 0;
    game->matrix_shield = 0;
}

static void leave_matrix(game_state *game, const char *message)
{
    if (!game) return;
    reset_matrix_session(game);
    game->mode = game->matrix_return_mode == GAME_MODE_ENCOUNTER ?
                 GAME_MODE_ENCOUNTER : GAME_MODE_WORLD;
    set_message(game, message);
}

static void matrix_apply_physical_trace(game_state *game, bool forced)
{
    if (!game || !facility_active(game)) return;
    game->facility_awareness = forced ? 100 :
        maximum_int(game->facility_awareness, 75);
    game->facility_alert = forced ? CHUM_ALERT_LOCKDOWN :
        (chum_alert_level)maximum_int(
            (int)game->facility_alert, (int)CHUM_ALERT_ALARMED);
    game->facility_noise = maximum_int(
        game->facility_noise, forced ? 60 : 35);
    game->sensors_disabled = 0;
    game->encounter_origin = CHUM_ENCOUNTER_MATRIX;
    remember_facility_alert(game);
    if (!forced) return;
    if (game->mode == GAME_MODE_WORLD)
        (void)trigger_facility_encounter(
            game, CHUM_ENCOUNTER_MATRIX,
            "Matrix trace hands the crew to physical security.");
    else
        game->reinforcement_timer = 1;
}

game_event game_matrix_disconnect(game_state *game, bool forced)
{
    chum_crew_member *operator;
    const chum_cyberdeck *deck;
    bool traced;
    if (!game || game->mode != GAME_MODE_MATRIX ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    operator = &game->crew[game->matrix_operator];
    deck = game_content_cyberdeck(operator->deck_id);
    if (!deck) return GAME_EVENT_NONE;
    traced = game->matrix_trace_stage == CHUM_TRACE_LOCKED ||
             game->trace >= 75 || game->matrix_trace_consequence != 0;
    if (forced) {
        operator->deck_condition = maximum_int(
            0, operator->deck_condition - maximum_int(4, game->matrix_tier * 2));
        (void)add_stun(
            game, game->matrix_operator, 3 + game->matrix_tier);
        game->matrix_persona = 0;
        game->trace = maximum_int(55, game->trace);
        game->matrix_trace_consequence = 1;
        matrix_update_trace_stage(game);
        leave_matrix(
            game,
            member_conscious(operator) ?
            "Forced dumpshock routes damage to persona, deck, and Stun." :
            "Forced dumpshock incapacitates the Matrix operator.");
        if (!crew_alive(game)) {
            restore_crew_after_failure(game);
            set_message(
                game,
                "Dumpshock drops the last runner. The crew wakes at the safehouse.");
            return GAME_EVENT_TRACE;
        }
        matrix_apply_physical_trace(game, true);
        return GAME_EVENT_TRACE;
    }
    if (traced) {
        game->trace = maximum_int(45, game->trace - deck->processing);
        leave_matrix(
            game,
            "The operator disconnects, but the locked source trace persists.");
        matrix_apply_physical_trace(game, false);
        return GAME_EVENT_TRACE;
    }
    game->trace = maximum_int(
        0, game->trace - (15 + deck->processing * 2));
    game->matrix_trace_stage = CHUM_TRACE_RESOLVED;
    game->matrix_trace_consequence = 0;
    leave_matrix(game, "The operator cancels acquisition and disconnects cleanly.");
    return GAME_EVENT_MATRIX;
}

static int best_matrix_operator(
    const game_state *game, int required_program)
{
    int best = -1;
    int best_score = -1;
    int offset;
    if (!game) return -1;
    for (offset = 0; offset < CHUM_CREW_COUNT; ++offset) {
        int index = (game->active_crew + offset) % CHUM_CREW_COUNT;
        const chum_crew_member *member = &game->crew[index];
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        chum_derived_stats derived;
        if (!deck || !member_conscious(member) ||
            member->deck_condition <= 0 ||
            member->active_program_mask == 0u ||
            (required_program >= 0 &&
             (member->program_library_mask &
              program_bit(required_program)) == 0u) ||
            !game_derive_stats(member, &derived))
            continue;
        if (derived.matrix_score + deck->processing > best_score) {
            best = index;
            best_score = derived.matrix_score + deck->processing;
        }
    }
    return best;
}

int matrix_travel_direction(int dx, int dy)
{
    if (dy < 0) return 0;
    if (dx > 0) return 1;
    if (dy > 0) return 2;
    return 3;
}

static void start_matrix_travel_feedback(
    game_state *game, int dx, int dy)
{
    if (!game) return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        game->matrix_operator,
        -1,
        matrix_travel_direction(dx, dy),
        0, 0, 0, 0
    };
}

static void start_matrix_ice_feedback(
    game_state *game, chum_matrix_visual_state state)
{
    if (!game || game->matrix_ice_id < 0 ||
        game->matrix_ice_id >= CHUM_MATRIX_ICE_COUNT)
        return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_MATRIX_ICE,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        game->matrix_operator,
        -1,
        game->matrix_ice_id,
        (int)state,
        0, 0, 0
    };
}

void matrix_spawn_ice(game_state *game)
{
    const chum_matrix_ice *ice;
    uint32_t selector;
    if (!game || game_matrix_node(
            game, game->matrix_x, game->matrix_y) != 'I')
        return;
    selector = game->matrix_system_seed +
        (uint32_t)(game->matrix_x * 7 + game->matrix_y * 13 +
                   game->matrix_tier + (int)game->matrix_alert_posture);
    game->matrix_ice_id =
        (int)(selector % (uint32_t)CHUM_MATRIX_ICE_COUNT);
    ice = game_content_matrix_ice(game->matrix_ice_id);
    if (!ice) return;
    game->matrix_ice_hp = ice->integrity + game->matrix_tier * 2;
    game->matrix_blocked = ice->blocking ? 1 : 0;
    if (game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL &&
        game->special_feedback.ticks > 0)
        game->special_feedback.target = game->matrix_ice_id;
    else
        start_matrix_ice_feedback(
            game, CHUM_MATRIX_VISUAL_ENTRANCE);
    matrix_change_trace(game, ice->trace);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s engages // integrity %d // %s.",
        ice->name, game->matrix_ice_hp,
        ice->blocking ? "route blocked" : "countermeasure active");
}

static game_event matrix_host_pressure(game_state *game)
{
    char previous_message[sizeof game->message];
    char phase_message[sizeof game->message];
    game_event phase_event = GAME_EVENT_NONE;
    game_mode phase_mode;
    int previous_active;
    int operator_id;
    if (!game || game->mode != GAME_MODE_MATRIX)
        return GAME_EVENT_NONE;
    if (game->matrix_return_mode != GAME_MODE_ENCOUNTER)
        return GAME_EVENT_NONE;
    operator_id = game->matrix_operator;
    if (operator_id < 0 || operator_id >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    if (!member_conscious(&game->crew[operator_id]))
        return game_matrix_disconnect(game, true);
    previous_active = game->active_crew;
    (void)snprintf(
        previous_message, sizeof previous_message,
        "%s", game->message);
    game->combat_paused = 0;
    game->movement_held = 0;
    game->cover = 0;
    game->mode = GAME_MODE_ENCOUNTER;
    if (!physical_combat_phase(
            game, operator_id, operator_id, true, &phase_event)) {
        if (previous_active >= 0 &&
            previous_active < CHUM_CREW_COUNT &&
            member_conscious(&game->crew[previous_active]))
            game->active_crew = previous_active;
        game->cover = 0;
        return phase_event != GAME_EVENT_NONE ?
            phase_event : GAME_EVENT_TRACE;
    }
    if (previous_active >= 0 &&
        previous_active < CHUM_CREW_COUNT &&
        member_conscious(&game->crew[previous_active])) {
        game->active_crew = previous_active;
    } else if (!member_conscious(
                   &game->crew[game->active_crew])) {
        game->active_crew = next_living_crew(game, previous_active);
    }
    matrix_update_trace_stage(game);
    phase_mode = game->mode;
    if (phase_mode == GAME_MODE_WORLD ||
        phase_mode == GAME_MODE_CINEMATIC)
        game->matrix_return_mode = GAME_MODE_WORLD;
    clear_encounter_offsets(game);
    clear_standard_attack(game);
    clear_enemy_attack(game);
    if (phase_mode == GAME_MODE_CINEMATIC) {
        reset_matrix_session(game);
        return GAME_EVENT_CINEMATIC;
    }
    if (phase_mode != GAME_MODE_ENCOUNTER &&
        phase_mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    game->mode = GAME_MODE_MATRIX;
    if (!special_feedback_valid(game))
        clear_special_feedback(game);
    if (strcmp(previous_message, game->message) != 0) {
        (void)snprintf(
            phase_message, sizeof phase_message,
            "%s", game->message);
        (void)snprintf(
            game->message, sizeof game->message,
            "HOST PHASE // %.80s", phase_message);
    } else {
        const chum_crew_member *operator =
            &game->crew[operator_id];
        (void)snprintf(
            game->message, sizeof game->message,
            "HOST PHASE // %.24s remains exposed at %d/%d HP.",
            game_crew_member_name(game, operator_id),
            operator->hp, operator->max_hp);
    }
    return GAME_EVENT_NONE;
}

game_event matrix_turn(game_state *game)
{
    chum_crew_member *operator;
    const chum_cyberdeck *deck;
    const chum_matrix_ice *ice;
    game_event host_event;
    int program_id;
    int persona_damage = 0;
    if (!game || game->mode != GAME_MODE_MATRIX ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    host_event = matrix_host_pressure(game);
    if (host_event != GAME_EVENT_NONE) return host_event;
    operator = &game->crew[game->matrix_operator];
    deck = game_content_cyberdeck(operator->deck_id);
    if (!deck) return GAME_EVENT_NONE;
    for (program_id = 0; program_id < CHUM_PROGRAM_COUNT; ++program_id)
        if (operator->program_cooldown[program_id] > 0)
            operator->program_cooldown[program_id]--;
    ice = game->matrix_ice_hp > 0 ?
        game_content_matrix_ice(game->matrix_ice_id) : NULL;
    if (ice) {
        if (ice->family == CHUM_ICE_PROBE) {
            matrix_change_trace(game, ice->trace);
        } else if (ice->family == CHUM_ICE_BLOCKER) {
            game->matrix_blocked = 1;
            matrix_change_trace(game, maximum_int(2, ice->trace / 2));
        } else if (ice->family == CHUM_ICE_ATTACK) {
            persona_damage = ice->persona_damage + game->matrix_tier;
            matrix_change_trace(game, ice->trace);
        } else if (ice->family == CHUM_ICE_SUPPRESSOR) {
            operator->program_cooldown[(int)game->matrix_program] += 2;
            persona_damage = ice->persona_damage;
            matrix_change_trace(game, ice->trace);
        } else {
            operator->deck_condition = maximum_int(
                0, operator->deck_condition - ice->deck_damage);
            (void)add_stun(
                game, game->matrix_operator, ice->stun_damage);
            persona_damage = ice->persona_damage + game->matrix_tier;
            matrix_change_trace(game, ice->trace);
        }
    }
    if (persona_damage > 0 && game->matrix_shield > 0) {
        int absorbed = minimum_int(game->matrix_shield, persona_damage);
        game->matrix_shield -= absorbed;
        persona_damage -= absorbed;
    }
    game->matrix_persona = maximum_int(
        0, game->matrix_persona - persona_damage);
    matrix_change_trace(
        game, 4 + (int)game->matrix_alert_posture * 2);
    if (game->matrix_persona <= 0 || operator->deck_condition <= 0 ||
        !member_conscious(operator) || game->trace >= 100) {
        return game_matrix_disconnect(game, true);
    }
    if (ice)
        start_matrix_ice_feedback(
            game,
            ice->family == CHUM_ICE_BLOCKER ?
            CHUM_MATRIX_VISUAL_BLOCK :
            CHUM_MATRIX_VISUAL_ATTACK);
    game->matrix_ap = matrix_ap_max(game);
    return GAME_EVENT_NONE;
}

game_event game_enter_matrix(game_state *game)
{
    const chum_matrix_objective *objective;
    const chum_matrix_system *system;
    const chum_cyberdeck *deck;
    chum_crew_member *operator;
    int x;
    int y;
    int operator_id;
    if (!game || (game->mode != GAME_MODE_WORLD &&
                  game->mode != GAME_MODE_ENCOUNTER))
        return GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_WORLD &&
        game_in_district(game, active_target_area(game)) &&
        game->facility_area != current_district_id(game))
        prepare_facility(game, current_district_id(game));
    if (game->mode == GAME_MODE_WORLD &&
        game_in_district(game, active_target_area(game)) &&
        !site_route_available(game, CHUM_SITE_ROUTE_MATRIX)) {
        set_message(game, "This site has no viable Matrix approach.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_WORLD &&
        !nearby_area_effect(game, CHUM_AREA_EFFECT_MATRIX)) {
        set_message(game, "A physical terminal is required to enter the Matrix.");
        return GAME_EVENT_NONE;
    }
    game->matrix_procedural =
        game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->generated_contract.target_area) &&
        (game->generated_contract.objective_mask &
         CHUM_OBJECTIVE_MATRIX) != 0u;
    if (game->matrix_procedural) {
        game->matrix_system_id = 0;
        game->matrix_owner =
            game->generated_contract.opposition_faction_id;
        game->matrix_tier = clamp_int(
            1 + game->generated_contract.risk / 2, 1, 4);
        game->matrix_objective_id =
            (int)(game->generated_contract.seed %
                  (uint32_t)CHUM_MATRIX_OBJECTIVE_COUNT);
        game->matrix_alert_posture = (chum_alert_level)clamp_int(
            game->generated_contract.opposition / 30, 0, 3);
        game->matrix_system_seed = game->generated_contract.seed;
    } else {
        const chum_mission *mission =
            game_content_mission(game->mission_id);
        game->matrix_system_id = mission ? mission->matrix_system_id : 0;
        system = game_content_matrix_system(game->matrix_system_id);
        if (!system) system = game_content_matrix_system(0);
        game->matrix_owner = system->owner_faction_id;
        game->matrix_tier = system->tier;
        game->matrix_objective_id = system->objective_id;
        game->matrix_alert_posture = system->alert_posture;
        game->matrix_system_seed =
            UINT32_C(0x4d415452) ^
            (uint32_t)(game->matrix_system_id + 1);
    }
    objective =
        game_content_matrix_objective(game->matrix_objective_id);
    operator_id = best_matrix_operator(
        game, objective ? (int)objective->required_effect : -1);
    if (operator_id < 0) {
        set_message(
            game,
            "No conscious runner has a working deck with the required program.");
        return GAME_EVENT_CONFIRM;
    }
    operator = &game->crew[operator_id];
    deck = game_content_cyberdeck(operator->deck_id);
    game->matrix_return_mode = game->mode;
    if (game->mode == GAME_MODE_ENCOUNTER) {
        sync_player_to_active_encounter(game);
        clear_encounter_offsets(game);
        game->combat_paused = 0;
        game->movement_held = 0;
        game->cover = 0;
    }
    game->matrix_operator = operator_id;
    operator->overwatch = 0;
    clear_standard_attack(game);
    clear_enemy_attack(game);
    game->mode = GAME_MODE_MATRIX;
    if (!special_feedback_valid(game))
        clear_special_feedback(game);
    if (facility_active(game) &&
        game->facility_alert > game->matrix_alert_posture)
        game->matrix_alert_posture = game->facility_alert;
    if (game->matrix_trace_stage == CHUM_TRACE_RESOLVED)
        game->matrix_trace_stage = CHUM_TRACE_CLEAR;
    if (facility_active(game) &&
        game->facility_alert >= CHUM_ALERT_ALARMED)
        matrix_change_trace(game, 15);
    else
        matrix_update_trace_stage(game);
    game->matrix_progress = 0;
    game->matrix_ap = matrix_ap_max(game);
    game->matrix_program =
        (operator->active_program_mask &
         program_bit(CHUM_PROGRAM_SPOOF)) != 0u ?
        CHUM_PROGRAM_SPOOF : CHUM_PROGRAM_PROBE;
    game->matrix_x = 0;
    game->matrix_y = 0;
    game->matrix_ice_hp = 0;
    game->matrix_ice_id = -1;
    game->matrix_blocked = 0;
    game->matrix_map_visible = 0;
    game->matrix_shield = 0;
    game->matrix_mapped_low = 0u;
    game->matrix_mapped_high = 0u;
    game->matrix_persona_max =
        40 + deck->processing * 8 + deck->upgrade_slots * 4;
    game->matrix_persona = game->matrix_persona_max;
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y)
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x)
            if (game_matrix_node(game, x, y) == 'S') {
                game->matrix_x = x;
                game->matrix_y = y;
            }
    matrix_mark_node(game, game->matrix_x, game->matrix_y);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s enters via %s // %s // memory %d/%d.",
        game_crew_member_name(game, operator_id), deck->name,
        game_content_matrix_objective(game->matrix_objective_id)->name,
        game_program_memory_used(operator), deck->memory);
    return GAME_EVENT_MATRIX;
}

game_event move_matrix(game_state *game, int dx, int dy)
{
    game_event cycle_event;
    int next_x;
    int next_y;
    char node;
    bool visited;
    if (!game || game->matrix_ap <= 0) return GAME_EVENT_NONE;
    if (game->matrix_blocked && game->matrix_ice_hp > 0) {
        set_message(game, "Blocking ICE must be crashed or evaded before movement.");
        return GAME_EVENT_CONFIRM;
    }
    next_x = game->matrix_x + dx;
    next_y = game->matrix_y + dy;
    if (!matrix_open(game, next_x, next_y)) {
        set_message(game, "That route is blocked by hardened architecture.");
        return GAME_EVENT_NONE;
    }
    visited = game_matrix_node_mapped(game, next_x, next_y);
    game->matrix_x = next_x;
    game->matrix_y = next_y;
    game->matrix_ap--;
    start_matrix_travel_feedback(game, dx, dy);
    matrix_change_trace(game, 2 + game->matrix_tier / 2);
    node = game_matrix_node(game, next_x, next_y);
    matrix_mark_node(game, next_x, next_y);
    if (node == 'I' && !visited) {
        matrix_spawn_ice(game);
    } else if (node == 'O') {
        const chum_matrix_objective *objective =
            game_content_matrix_objective(game->matrix_objective_id);
        const chum_program_record *required = objective ?
            game_content_program((int)objective->required_effect) : NULL;
        game->matrix_progress = maximum_int(game->matrix_progress, 1);
        (void)snprintf(
            game->message, sizeof game->message,
            "Objective reached // run %s.",
            required ? required->name : "the required program");
    } else if (node == 'E') {
        set_message(game, "Exit node reached. Backspace disconnects. Esc pauses.");
    } else {
        (void)snprintf(
            game->message, sizeof game->message,
            "Node %c %d,%d // AP %d // trace %d%%.",
            node, next_x, next_y, game->matrix_ap, game->trace);
    }
    if (game->mode == GAME_MODE_MATRIX &&
        (game->matrix_ap <= 0 || game->trace >= 100)) {
        cycle_event = matrix_turn(game);
        if (cycle_event != GAME_EVENT_NONE)
            return cycle_event;
    }
    return node == 'I' ? GAME_EVENT_TRACE : GAME_EVENT_MATRIX;
}

game_event game_matrix_program_select(game_state *game, int direction)
{
    const chum_crew_member *operator;
    int candidate;
    int step;
    if (!game || game->mode != GAME_MODE_MATRIX ||
        (direction != -1 && direction != 1) ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    operator = &game->crew[game->matrix_operator];
    candidate = (int)game->matrix_program;
    for (step = 0; step < CHUM_PROGRAM_COUNT; ++step) {
        const chum_program_record *program;
        candidate =
            (candidate + direction + CHUM_PROGRAM_COUNT) %
            CHUM_PROGRAM_COUNT;
        if ((operator->program_library_mask & program_bit(candidate)) == 0u)
            continue;
        game->matrix_program = (chum_program)candidate;
        program = game_content_program(candidate);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s selected // %s // cooldown %d.",
            program->name,
            (operator->active_program_mask & program_bit(candidate)) != 0u ?
            "ACTIVE" : "STORED",
            operator->program_cooldown[candidate]);
        return GAME_EVENT_CONFIRM;
    }
    return GAME_EVENT_NONE;
}

game_event game_matrix_toggle_map(game_state *game)
{
    if (!game || game->mode != GAME_MODE_MATRIX)
        return GAME_EVENT_NONE;
    game->matrix_map_visible = game->matrix_map_visible == 0 ? 1 : 0;
    set_message(
        game,
        game->matrix_map_visible != 0 ?
        "Topology overlay opened; movement and programs remain live." :
        "Topology overlay closed; perspective link view restored.");
    return GAME_EVENT_CONFIRM;
}

game_event game_matrix_load_program(game_state *game, chum_program program_id)
{
    chum_crew_member *operator;
    const chum_cyberdeck *deck;
    const chum_program_record *program;
    uint32_t bit;
    int cost;
    if (!game || game->mode != GAME_MODE_MATRIX ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT ||
        program_id < CHUM_PROGRAM_SPOOF ||
        program_id > CHUM_PROGRAM_PURGE)
        return GAME_EVENT_NONE;
    operator = &game->crew[game->matrix_operator];
    deck = game_content_cyberdeck(operator->deck_id);
    program = game_content_program((int)program_id);
    bit = program_bit((int)program_id);
    if (!deck || !program || bit == 0u ||
        (operator->program_library_mask & bit) == 0u)
        return GAME_EVENT_NONE;
    game->matrix_program = program_id;
    if ((operator->active_program_mask & bit) != 0u) {
        set_message(game, "That program is already active.");
        return GAME_EVENT_CONFIRM;
    }
    if (program->minimum_tier > deck->tier) {
        set_message(game, "This deck is incompatible with the selected program.");
        return GAME_EVENT_CONFIRM;
    }
    if (game_program_memory_used(operator) + program->size > deck->memory) {
        set_message(game, "Mid-run load rejected: active memory is full.");
        return GAME_EVENT_CONFIRM;
    }
    cost = maximum_int(1, program->load_cost - deck->load_speed);
    if (cost > game->matrix_ap) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s needs %d AP to load; only %d remains.",
            program->name, cost, game->matrix_ap);
        return GAME_EVENT_CONFIRM;
    }
    operator->active_program_mask |= bit;
    game->matrix_ap -= cost;
    matrix_change_trace(game, cost * 4);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s hot-loads %s for %d AP // memory %d/%d.",
        game_crew_member_name(game, game->matrix_operator),
        program->name, cost,
        game_program_memory_used(operator), deck->memory);
    if (game->mode == GAME_MODE_MATRIX && game->matrix_ap <= 0) {
        game_event cycle_event = matrix_turn(game);
        if (cycle_event != GAME_EVENT_NONE)
            return cycle_event;
    }
    return GAME_EVENT_TRACE;
}

static bool matrix_program_succeeds(game_state *game,
                                    const chum_derived_stats *derived,
                                    const chum_cyberdeck *deck,
                                    const chum_program_record *program)
{
    int score = derived->matrix_score + deck->processing +
        program->rating +
        member_cyberware(&game->crew[game->matrix_operator]);
    int resistance = game->matrix_tier * 3 +
        (int)game->matrix_alert_posture * 2 +
        (game->matrix_ice_hp > 0 ? 3 : 0);
    int roll = (int)(next_random(game) % UINT32_C(8));
    return score + roll >= resistance;
}

static game_event matrix_complete_objective(game_state *game)
{
    int recovered_mission = game->mission_id;
    const chum_mission *mission =
        game_content_mission(recovered_mission);
    const chum_matrix_objective *objective =
        game_content_matrix_objective(game->matrix_objective_id);
    chum_contract_outcome outcome =
        objective && objective->quiet ?
        CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD;
    bool physical_cinematic = game->mode == GAME_MODE_CINEMATIC;
    bool traced = game->matrix_trace_stage == CHUM_TRACE_LOCKED ||
                  game->trace >= 75 ||
                  game->matrix_trace_consequence != 0;
    game->matrix_progress = 2;
    if (recovered_mission >= 0 &&
        recovered_mission < CHUM_MISSION_COUNT)
        game->consequence_flags |=
            UINT32_C(1) <<
            (CHUM_CONSEQUENCE_MATRIX_SHIFT +
             (unsigned int)recovered_mission);
    if (facility_active(game)) {
        game->sensors_disabled = traced ? 0 : 1;
        game->facility_door_open = 1;
        game->reinforcement_timer = traced ? 1 : 0;
        game->facility_awareness = traced ?
            maximum_int(game->facility_awareness, 75) :
            maximum_int(0, game->facility_awareness - 25);
        if (!game->facility_objective_secured)
            game->facility_route = CHUM_FACILITY_MATRIX_ASSISTED;
    }
    if (game->mission_id >= 0 && game->mission_phase >= 3) {
        game->mission_phase = 4;
        game->extraction_ready = 1;
        game_contract_story_objective(
            game, CHUM_OBJECTIVE_MATRIX, outcome);
    }
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->generated_contract.target_area) &&
        (game->generated_contract.objective_mask &
         CHUM_OBJECTIVE_MATRIX) != 0u) {
        (void)game_contract_record_objective(
            game,
            (CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_MATRIX) &
                game->generated_contract.objective_mask,
            outcome);
        if (game_contract_required_complete(
                &game->generated_contract))
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_SUCCESS, outcome);
    }
    if (physical_cinematic) {
        reset_matrix_session(game);
        if (traced) matrix_apply_physical_trace(game, false);
        remember_facility_alert(game);
        return GAME_EVENT_MATRIX_SUCCESS;
    }
    leave_matrix(
        game, mission ? mission->matrix_success :
        "Matrix objective secured. Physical extraction is now live.");
    if (traced) matrix_apply_physical_trace(game, false);
    remember_facility_alert(game);
    (void)start_mission_cinematic(
        game, recovered_mission, CHUM_STORY_TRIGGER_MATRIX);
    return GAME_EVENT_MATRIX_SUCCESS;
}

game_event game_matrix_action(game_state *game, chum_program program_id)
{
    chum_derived_stats derived;
    chum_crew_member *operator;
    const chum_cyberdeck *deck;
    const chum_program_record *program;
    const chum_matrix_objective *objective;
    char node;
    uint32_t bit;
    bool objective_ready;
    bool objective_success = false;
    bool file_ready = true;
    int amount;
    if (!game || game->mode != GAME_MODE_MATRIX || game->matrix_ap <= 0 ||
        program_id < CHUM_PROGRAM_SPOOF ||
        program_id > CHUM_PROGRAM_PURGE ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    operator = &game->crew[game->matrix_operator];
    deck = game_content_cyberdeck(operator->deck_id);
    program = game_content_program((int)program_id);
    bit = program_bit((int)program_id);
    if (!deck || !program || !member_conscious(operator) ||
        !game_derive_stats(operator, &derived))
        return GAME_EVENT_NONE;
    game->matrix_program = program_id;
    if ((operator->active_program_mask & bit) == 0u) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s is stored, not active; load it before execution.",
            program->name);
        return GAME_EVENT_CONFIRM;
    }
    if (operator->program_cooldown[(int)program_id] > 0) {
        game->special_feedback = (chum_special_feedback){
            CHUM_SPECIAL_FEEDBACK_COOLDOWN,
            CHUM_SPECIAL_BLOCKED,
            CHUM_SPECIAL_FEEDBACK_TICKS,
            game->matrix_operator,
            -1,
            (int)program_id,
            program->rating,
            0,
            0,
            operator->program_cooldown[(int)program_id]
        };
        (void)snprintf(
            game->message, sizeof game->message,
            "%s refreshes in %d turn%s.",
            program->name, operator->program_cooldown[(int)program_id],
            operator->program_cooldown[(int)program_id] == 1 ? "" : "s");
        return GAME_EVENT_CONFIRM;
    }
    node = game_matrix_node(game, game->matrix_x, game->matrix_y);
    objective = game_content_matrix_objective(game->matrix_objective_id);
    objective_ready = node == 'O' && objective &&
        objective->required_effect == program->effect;
    if (objective_ready)
        objective_success =
            matrix_program_succeeds(game, &derived, deck, program);
    if (program->effect == CHUM_EFFECT_SPOOF) {
        game->enemy_disabled_turns = 1;
        matrix_change_trace(game, 6);
        if (node == 'C') {
            game->facility_door_open = 1;
            set_message(game, "Spoof opens the linked physical access controls.");
        } else {
            set_message(game, "Spoof suppresses a linked hostile phase.");
        }
    } else if (program->effect == CHUM_EFFECT_SLEAZE) {
        amount = 6 + derived.matrix_score / 2 +
            deck->processing + program->rating;
        matrix_change_trace(game, -amount);
        (void)snprintf(
            game->message, sizeof game->message,
            "Sleaze scrubs %d trace from the route.", amount);
    } else if (program->effect == CHUM_EFFECT_SPIKE ||
               program->effect == CHUM_EFFECT_SHRED) {
        amount = deck->attack + program->rating +
            derived.matrix_score / 2 + member_cyberware(operator);
        if (program->effect == CHUM_EFFECT_SHRED &&
            game->matrix_ice_id >= 0 &&
            game_content_matrix_ice(game->matrix_ice_id)->blocking)
            amount += program->rating;
        game->matrix_ice_hp = maximum_int(
            0, game->matrix_ice_hp - amount);
        matrix_change_trace(
            game, program->effect == CHUM_EFFECT_SPIKE ? 10 : 7);
        if (game->matrix_ice_hp == 0) game->matrix_blocked = 0;
        (void)snprintf(
            game->message, sizeof game->message,
            "%s deals %d integrity // ICE %d.",
            program->name, amount, game->matrix_ice_hp);
    } else if (program->effect == CHUM_EFFECT_AEGIS) {
        game->matrix_shield = minimum_int(
            game->matrix_persona_max,
            game->matrix_shield + program->rating + deck->processing);
        set_message(game, "Aegis raises a persona damage buffer.");
    } else if (program->effect == CHUM_EFFECT_MIRROR) {
        game->matrix_shield = minimum_int(
            game->matrix_persona_max,
            game->matrix_shield + program->rating);
        matrix_change_trace(game, -program->rating);
        set_message(game, "Mirror bends hostile feedback into trace noise.");
    } else if (program->effect == CHUM_EFFECT_HUSH) {
        matrix_change_trace(
            game, -(program->rating + deck->processing));
        set_message(game, "Hush masks acquisition and lowers trace pressure.");
    } else if (program->effect == CHUM_EFFECT_PROBE) {
        int dx;
        int dy;
        for (dy = -1; dy <= 1; ++dy)
            for (dx = -1; dx <= 1; ++dx)
                matrix_mark_node(
                    game, game->matrix_x + dx, game->matrix_y + dy);
        set_message(game, "Probe reveals adjacent roles and countermeasures.");
    } else if (program->effect == CHUM_EFFECT_ATLAS) {
        int x;
        int y;
        for (y = 0; y < CHUM_MATRIX_ROWS; ++y)
            for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x)
                matrix_mark_node(game, x, y);
        if (node == 'G') {
            game->matrix_mapped_high |= CHUM_MATRIX_CORE_ACCESS;
            set_message(
                game,
                "Atlas indexes the core and opens architecture shortcuts.");
        } else {
            set_message(game, "Atlas maps the full system topology.");
        }
    } else if (program->effect == CHUM_EFFECT_SIPHON) {
        if (objective_ready && objective_success && objective->file_id >= 0) {
            uint32_t file_bit = matrix_file_bit(objective->file_id);
            game_event acquired = game_matrix_file_acquire(
                game, game->matrix_operator, objective->file_id);
            file_ready = acquired == GAME_EVENT_REWARD ||
                (file_bit != 0u &&
                 (operator->matrix_file_mask & file_bit) != 0u);
        } else if (node == 'D') {
            int file_id = 6 +
                (int)(game->matrix_system_seed % UINT32_C(2));
            (void)game_matrix_file_acquire(
                game, game->matrix_operator, file_id);
        } else {
            set_message(game, "Siphon finds no mission-bound transfer here.");
        }
    } else if (program->effect == CHUM_EFFECT_FORGE) {
        if (node == 'U') {
            game->matrix_alert_posture = (chum_alert_level)maximum_int(
                (int)CHUM_ALERT_UNAWARE,
                (int)game->matrix_alert_posture - 1);
            matrix_change_trace(game, -6);
            set_message(
                game,
                "Forge signs a trusted I/O route and lowers system posture.");
        } else {
            matrix_change_trace(game, 4);
            set_message(
                game, "Forge prepares a signed upload or data alteration.");
        }
    } else {
        game->matrix_ice_hp = 0;
        game->matrix_blocked = 0;
        game->sensors_disabled = 1;
        game->reinforcement_timer = 0;
        matrix_change_trace(game, 8);
        set_message(game, "Purge disables Matrix and physical security hooks.");
    }
    if (node == 'O' && objective && !objective_ready) {
        const chum_program_record *required =
            game_content_program((int)objective->required_effect);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s does not satisfy %s; run %s.",
            program->name, objective->name,
            required ? required->name : "the required program");
    } else if (objective_ready && !objective_success) {
        matrix_change_trace(game, 8 + game->matrix_tier);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s resists %s; trace escalates.",
            objective->name, program->name);
    }
    operator->program_cooldown[(int)program_id] =
        program->refresh_cost;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_COOLDOWN,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        game->matrix_operator,
        -1,
        (int)program_id,
        program->rating,
        0,
        0,
        program->refresh_cost
    };
    game->matrix_ap--;
    if (objective_ready && objective_success && file_ready) {
        if (game->matrix_ap <= 0 &&
            game->matrix_return_mode == GAME_MODE_ENCOUNTER) {
            game_event host_event = matrix_host_pressure(game);
            if (host_event != GAME_EVENT_NONE &&
                host_event != GAME_EVENT_CINEMATIC)
                return host_event;
        }
        return matrix_complete_objective(game);
    }
    if (game->mode == GAME_MODE_MATRIX &&
        (game->matrix_ap <= 0 || game->trace >= 100)) {
        game_event cycle_event = matrix_turn(game);
        if (cycle_event != GAME_EVENT_NONE)
            return cycle_event;
    }
    return program->role == CHUM_PROGRAM_ATTACK ||
           program->role == CHUM_PROGRAM_UTILITY ?
           GAME_EVENT_TRACE : GAME_EVENT_MATRIX;
}
