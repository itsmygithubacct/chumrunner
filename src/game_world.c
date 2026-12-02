/*
 * City areas, facility security, collision, movement, area links, and
 * area actions.
 */

#include "game_internal.h"

int discover_district_contacts(
    game_state *game, int district_id)
{
    int discovered = 0;
    int index;
    if (!game || district_id < 0 ||
        district_id >= CHUM_DISTRICT_COUNT)
        return 0;
    for (index = 0; index < CHUM_CONTACT_COUNT; ++index) {
        const chum_contact *contact = game_content_contact(index);
        uint32_t bit = UINT32_C(1) << (unsigned int)index;
        if (!contact || !contact->discover_on_visit ||
            contact->area_id != district_id ||
            (game->contact_mask & bit) != 0u)
            continue;
        game->contact_mask |= bit;
        discovered++;
    }
    return discovered;
}

bool game_in_district(const game_state *game, int district_id)
{
    return game && district_id >= 0 &&
           current_district_id(game) == district_id;
}

int active_target_area(const game_state *game)
{
    if (!game) return -1;
    if (game->story_contract.state == CHUM_CONTRACT_ACTIVE)
        return game->story_contract.target_area;
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE)
        return game->generated_contract.target_area;
    return -1;
}

const chum_site_kit *active_site_kit(const game_state *game)
{
    const chum_site_kit *site_kit;
    if (!game ||
        game->story_contract.state != CHUM_CONTRACT_ACTIVE ||
        game->mission_id < 0 ||
        game->mission_id >= CHUM_SITE_KIT_COUNT)
        return NULL;
    site_kit = game_content_site_kit(game->mission_id);
    return site_kit && site_kit->mission_id == game->mission_id ?
           site_kit : NULL;
}

bool site_route_available(
    const game_state *game, chum_site_route route)
{
    const chum_site_kit *site_kit = active_site_kit(game);
    if (!game || route < CHUM_SITE_ROUTE_QUIET ||
        route > CHUM_SITE_ROUTE_MATRIX)
        return false;
    if (!site_kit)
        return game->story_contract.state != CHUM_CONTRACT_ACTIVE;
    return (site_kit->route_mask &
            (UINT32_C(1) << (unsigned int)route)) != 0u;
}

int district_security(const game_state *game, int area_id)
{
    static const int base_security[CHUM_DISTRICT_COUNT] =
        {1, 2, 4, 3, 2, 4, 5, 5};
    const chum_site_kit *site_kit;
    int district_id = area_district_id(area_id);
    int security;
    int faction_id;
    if (!game || district_id < 0 ||
        district_id >= CHUM_DISTRICT_COUNT)
        return 1;
    site_kit = active_site_kit(game);
    security = (
        site_kit &&
        active_target_area(game) == district_id ?
        site_kit->security_tier :
        base_security[district_id]
    ) + game->mission_stage / 3;
    faction_id = district_id % CHUM_FACTION_COUNT;
    if (game_faction_hostile(game, faction_id)) security++;
    else if (game->faction_reputation[faction_id] >= 4) security--;
    return clamp_int(security, 1, 5);
}

bool facility_active(const game_state *game)
{
    return game && game->facility_area >= 0 &&
           game->facility_area < CHUM_DISTRICT_COUNT &&
           game_in_district(game, game->facility_area);
}

void remember_facility_alert(game_state *game)
{
    if (game && game->facility_alert >= CHUM_ALERT_ALARMED)
        game->consequence_flags |= CHUM_CONSEQUENCE_ALARM_HISTORY;
}

void remember_facility_route(game_state *game)
{
    if (!game) return;
    if (game->facility_route == CHUM_FACILITY_UNNOTICED ||
        game->facility_route == CHUM_FACILITY_NEGOTIATED)
        game->consequence_flags |= CHUM_CONSEQUENCE_ROUTE_QUIET;
    else if (game->facility_route == CHUM_FACILITY_TACTICAL)
        game->consequence_flags |= CHUM_CONSEQUENCE_ROUTE_LOUD;
    else if (game->facility_route == CHUM_FACILITY_TECHNICAL)
        game->consequence_flags |= CHUM_CONSEQUENCE_ROUTE_TECHNICAL;
    else if (game->facility_route == CHUM_FACILITY_MAGICAL)
        game->consequence_flags |= CHUM_CONSEQUENCE_ROUTE_MAGICAL;
    else if (game->facility_route == CHUM_FACILITY_ESCAPED ||
             game->facility_route == CHUM_FACILITY_FAILED)
        game->consequence_flags |= CHUM_CONSEQUENCE_ROUTE_ESCAPED;
}

void prepare_facility(game_state *game, int area_id)
{
    if (!game || area_id < 0 || area_id >= CHUM_DISTRICT_COUNT) return;
    game->facility_area = area_id;
    game->facility_alert = CHUM_ALERT_UNAWARE;
    game->facility_awareness = 0;
    game->facility_noise = 0;
    game->stealth_mode = 0;
    game->sensors_disabled = 0;
    game->facility_clearance = 0;
    game->facility_door_open = 0;
    game->facility_objective_secured = 0;
    game->facility_route = CHUM_FACILITY_NONE;
    game->encounter_origin = CHUM_ENCOUNTER_WORLD;
    game->reinforcement_timer = 0;
    game->reinforcement_waves = 0;
    game->escape_pressure = 0;
    game->captured_hostiles = 0;
    reset_runner_ai_postures(game);
}

void refresh_facility_alert(game_state *game)
{
    chum_alert_level next;
    if (!game) return;
    next = game->facility_awareness >= CHUM_AWARENESS_LOCKDOWN ?
           CHUM_ALERT_LOCKDOWN :
           (game->facility_awareness >= CHUM_AWARENESS_ALARMED ?
            CHUM_ALERT_ALARMED :
            (game->facility_awareness >= CHUM_AWARENESS_SUSPICIOUS ?
             CHUM_ALERT_SUSPICIOUS : CHUM_ALERT_UNAWARE));
    if (next > game->facility_alert) game->facility_alert = next;
    remember_facility_alert(game);
}

void facility_add_noise(game_state *game, int amount)
{
    int amplification;
    if (!facility_active(game) || amount <= 0) return;
    amplification = game->sensors_disabled ? 1 :
                    district_security(game, game->area_id);
    game->facility_noise = clamp_int(
        game->facility_noise + amount, 0, 100);
    game->facility_awareness = clamp_int(
        game->facility_awareness + amount * amplification, 0, 100);
    refresh_facility_alert(game);
}

game_event trigger_facility_encounter(
    game_state *game, chum_encounter_origin origin, const char *reason)
{
    game_event event;
    if (!game || game->mode != GAME_MODE_WORLD) return GAME_EVENT_NONE;
    game->facility_awareness = maximum_int(
        game->facility_awareness, CHUM_AWARENESS_ALARMED);
    refresh_facility_alert(game);
    game->encounter_origin = origin;
    event = game_begin_encounter(game);
    if (event != GAME_EVENT_NONE && reason)
        set_message(game, reason);
    return event;
}

game_event observe_facility_step(game_state *game, char tile)
{
    chum_derived_stats derived;
    int exposure;
    int security_score = 0;
    if ((tile != 'J' && tile != 'D') ||
        !facility_active(game) ||
        active_target_area(game) != game->facility_area ||
        game->facility_objective_secured ||
        game->facility_clearance)
        return GAME_EVENT_NONE;
    if (game_derive_stats(&game->crew[game->active_crew], &derived))
        security_score = derived.security_score;
    exposure = game->stealth_mode ?
        maximum_int(1, district_security(game, game->area_id) * 3 -
                       security_score / 3) :
        8 + district_security(game, game->area_id) * 2;
    exposure = maximum_int(
        0, exposure -
           member_armor_stealth_modifier(
               &game->crew[game->active_crew]));
    if (game->sensors_disabled) exposure = maximum_int(0, exposure - 7);
    game->facility_awareness = clamp_int(
        game->facility_awareness + exposure, 0, 100);
    if (!game->stealth_mode) facility_add_noise(game, 2);
    refresh_facility_alert(game);
    if (game->facility_alert >= CHUM_ALERT_ALARMED) {
        if (tile == 'J' && game->mission_phase == 1 &&
            game->story_contract.state == CHUM_CONTRACT_ACTIVE) {
            game->mission_phase = 2;
            game_contract_story_objective(
                game, CHUM_OBJECTIVE_ARRIVE, CHUM_OUTCOME_LOUD);
        }
        if (tile == 'J' &&
            game->generated_contract.state == CHUM_CONTRACT_ACTIVE)
            (void)game_contract_record_objective(
                game, CHUM_OBJECTIVE_ARRIVE, CHUM_OUTCOME_LOUD);
        return trigger_facility_encounter(
            game, CHUM_ENCOUNTER_REINFORCEMENT,
            "Security triangulates the crew; response teams close in.");
    }
    return GAME_EVENT_NONE;
}

game_event game_toggle_stealth(game_state *game)
{
    int target_area;
    if (!game || game->mode != GAME_MODE_WORLD) return GAME_EVENT_NONE;
    target_area = active_target_area(game);
    if (target_area < 0 || !game_in_district(game, target_area)) {
        set_message(game, "Stealth routing is only available at an active job site.");
        return GAME_EVENT_CONFIRM;
    }
    if (!site_route_available(game, CHUM_SITE_ROUTE_QUIET)) {
        set_message(game, "This site has no viable quiet approach.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->facility_area != target_area)
        prepare_facility(game, target_area);
    if (game->facility_alert >= CHUM_ALERT_ALARMED) {
        set_message(game, "The alarm already has the crew; concealment cannot reset it.");
        return GAME_EVENT_CONFIRM;
    }
    game->stealth_mode = !game->stealth_mode;
    (void)snprintf(
        game->message, sizeof game->message,
        "Stealth %s // awareness %d%% // sensors %s.",
        game->stealth_mode ? "engaged" : "released",
        game->facility_awareness,
        game->sensors_disabled ? "offline" : "active");
    return GAME_EVENT_CONFIRM;
}

game_event game_facility_negotiate(game_state *game)
{
    chum_derived_stats derived;
    int target_area;
    int score;
    int threshold;
    if (!game || game->mode != GAME_MODE_WORLD) return GAME_EVENT_NONE;
    target_area = active_target_area(game);
    if (target_area < 0 || !game_in_district(game, target_area)) {
        set_message(game, "There is no active restricted-site access to negotiate.");
        return GAME_EVENT_CONFIRM;
    }
    if (!site_route_available(game, CHUM_SITE_ROUTE_QUIET)) {
        set_message(game, "This site has no quiet access route to negotiate.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->facility_area != target_area)
        prepare_facility(game, target_area);
    if (!game_derive_stats(&game->crew[game->active_crew], &derived))
        return GAME_EVENT_NONE;
    score = derived.social_score +
            game->contact_reputation[
                game->story_contract.state == CHUM_CONTRACT_ACTIVE ?
                game->story_contract.employer_contact_id :
                game->generated_contract.employer_contact_id];
    threshold = 10 + district_security(game, target_area) * 2;
    if (score >= threshold) {
        game->facility_clearance = 1;
        game->facility_route = CHUM_FACILITY_NEGOTIATED;
        game->facility_awareness = maximum_int(
            game->facility_awareness, CHUM_AWARENESS_SUSPICIOUS);
        refresh_facility_alert(game);
        (void)snprintf(
            game->message, sizeof game->message,
            "Access granted: social %d meets %d. The checkpoint expects the crew.",
            score, threshold);
        return GAME_EVENT_CONFIRM;
    }
    game->facility_clearance = 0;
    game->facility_awareness = CHUM_AWARENESS_ALARMED;
    refresh_facility_alert(game);
    return trigger_facility_encounter(
        game, CHUM_ENCOUNTER_SOCIAL,
        "Access denied: the failed cover story starts a tactical response.");
}

game_event game_facility_technical(game_state *game)
{
    chum_derived_stats derived;
    int target_area;
    int score;
    int threshold;
    if (!game || game->mode != GAME_MODE_WORLD) return GAME_EVENT_NONE;
    target_area = active_target_area(game);
    if (target_area < 0 || !game_in_district(game, target_area)) {
        set_message(game, "There is no active facility system to bypass.");
        return GAME_EVENT_CONFIRM;
    }
    if (!site_route_available(game, CHUM_SITE_ROUTE_TECHNICAL)) {
        set_message(game, "This site has no viable technical bypass.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->facility_area != target_area)
        prepare_facility(game, target_area);
    if (!game_derive_stats(&game->crew[game->active_crew], &derived))
        return GAME_EVENT_NONE;
    score = derived.security_score;
    threshold = 11 + district_security(game, target_area) * 2;
    game_advance_campaign_time(game, 1);
    if (score >= threshold) {
        game->sensors_disabled = 1;
        game->facility_door_open = 1;
        game->facility_awareness = maximum_int(
            game->facility_awareness, CHUM_AWARENESS_SUSPICIOUS);
        refresh_facility_alert(game);
        secure_facility_objective(
            game, CHUM_FACILITY_TECHNICAL, CHUM_OUTCOME_QUIET);
        (void)snprintf(
            game->message, sizeof game->message,
            "Route succeeds %d/%d: sensors looped, lock bypassed, objective secured.",
            score, threshold);
        return GAME_EVENT_REWARD;
    }
    game->facility_awareness = CHUM_AWARENESS_ALARMED;
    refresh_facility_alert(game);
    return trigger_facility_encounter(
        game, CHUM_ENCOUNTER_TECHNICAL,
        "Technical bypass fails; tamper monitors call a response team.");
}

game_event game_facility_magic(game_state *game)
{
    chum_crew_member *member;
    const chum_spell *spell;
    int target_area;
    int score;
    int threshold;
    int drain;
    if (!game || game->mode != GAME_MODE_WORLD) return GAME_EVENT_NONE;
    target_area = active_target_area(game);
    if (target_area < 0 || !game_in_district(game, target_area)) {
        set_message(game, "There is no active facility threshold to reshape.");
        return GAME_EVENT_CONFIRM;
    }
    if (!site_route_available(game, CHUM_SITE_ROUTE_MAGICAL)) {
        set_message(game, "This site has no magical threshold to reshape.");
        return GAME_EVENT_CONFIRM;
    }
    member = &game->crew[game->active_crew];
    spell = game_content_spell(member->active_spell);
    if (!member_conscious(member) || !spell ||
        (member->known_spell_mask & spell_bit(member->active_spell)) == 0u ||
        (spell->role != CHUM_SPELL_MANIPULATION &&
         spell->role != CHUM_SPELL_CONCEALMENT)) {
        set_message(
            game,
            "Prepare a learned manipulation or concealment spell for this route.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->facility_area != target_area)
        prepare_facility(game, target_area);
    score = game_magic_rating(member) + spell->potency;
    threshold = 13 + district_security(game, target_area) * 2;
    drain = maximum_int(
        1, spell->drain -
           member->attributes[CHUM_ATTRIBUTE_WILL] / 3);
    game_advance_campaign_time(game, 1);
    if (add_stun(game, game->active_crew, drain)) {
        game->facility_awareness = CHUM_AWARENESS_ALARMED;
        refresh_facility_alert(game);
        if (!crew_alive(game)) {
            restore_crew_after_failure(game);
            set_message(
                game,
                "The ward's drain drops the crew. They wake at the safehouse.");
            return GAME_EVENT_HIT;
        }
        return trigger_facility_encounter(
            game, CHUM_ENCOUNTER_MAGICAL,
            "The spell takes the caster down; security converges on the flare.");
    }
    if (score >= threshold) {
        if (spell->sustained)
            member->sustained_spell = member->active_spell;
        game->stealth_mode =
            spell->role == CHUM_SPELL_CONCEALMENT ? 1 : game->stealth_mode;
        game->facility_door_open = 1;
        game->facility_awareness = maximum_int(
            0, game->facility_awareness - spell->potency);
        refresh_facility_alert(game);
        secure_facility_objective(
            game, CHUM_FACILITY_MAGICAL, CHUM_OUTCOME_ALTERNATE);
        (void)snprintf(
            game->message, sizeof game->message,
            "Magical route succeeds %d/%d with %s; objective secured, drain %d.",
            score, threshold, spell->name, drain);
        return GAME_EVENT_REWARD;
    }
    game->facility_awareness = CHUM_AWARENESS_ALARMED;
    refresh_facility_alert(game);
    return trigger_facility_encounter(
        game, CHUM_ENCOUNTER_MAGICAL,
        "The ward resists the spell; its flare starts a tactical response.");
}

char world_tile(const game_state *game, int x, int y)
{
    const chum_area *area = current_area(game);
    if (!area || x < 0 || x >= GAME_WORLD_COLUMNS ||
        y < 0 || y >= GAME_WORLD_ROWS)
        return '#';
    return area->world[y][x];
}

static bool world_cell_walkable(void *context, kilix_world_cell cell)
{
    const game_state *game = context;
    char tile = world_tile(game, (int)cell.x, (int)cell.y);
    if (tile == '#' || tile == '~') return false;
    return tile != 'D' || game->mission_phase >= 4 ||
           game->facility_door_open || game->facility_clearance ||
           game->sensors_disabled;
}

static bool game_world_grid_init(const game_state *game,
                                 kilix_world_grid *grid)
{
    return game && grid &&
           kilix_world_grid_init(
               grid, GAME_WORLD_COLUMNS, GAME_WORLD_ROWS, (void *)game,
               world_cell_walkable, NULL, NULL) == KILIX_WORLD_OK;
}

bool tile_walkable(const game_state *game, int x, int y)
{
    kilix_world_grid grid;
    return game_world_grid_init(game, &grid) &&
           kilix_world_cell_walkable(
               &grid, (kilix_world_cell){(int32_t)x, (int32_t)y});
}

void settle_player_on_walkable_world_cell(game_state *game)
{
    int distance;
    int x;
    int y;
    if (!game ||
        (tile_walkable(game, game->player_x, game->player_y) &&
         world_tile(game, game->player_x, game->player_y) != 'N'))
        return;
    for (distance = 1;
         distance < GAME_WORLD_COLUMNS + GAME_WORLD_ROWS;
         ++distance) {
        for (y = 0; y < GAME_WORLD_ROWS; ++y) {
            for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
                if (absolute_int(x - game->player_x) +
                        absolute_int(y - game->player_y) != distance ||
                    !tile_walkable(game, x, y) ||
                    world_tile(game, x, y) == 'N')
                    continue;
                game->player_x = x;
                game->player_y = y;
                snap_player_position(game);
                return;
            }
        }
    }
}

int world_cell_for_position(int position)
{
    return position >= 0 ?
           position / CHUM_WORLD_POSITION_SCALE : -1;
}

typedef struct chum_collision_box {
    int left;
    int top;
    int right;
    int bottom;
} chum_collision_box;

static chum_collision_box collision_box_at_foot(
    int position_x, int foot_y)
{
    return (chum_collision_box){
        position_x - CHUM_WORLD_FOOTPRINT_HALF_WIDTH,
        foot_y - CHUM_WORLD_FOOTPRINT_HEIGHT,
        position_x + CHUM_WORLD_FOOTPRINT_HALF_WIDTH,
        foot_y
    };
}

static chum_collision_box actor_collision_box(
    int position_x, int position_y)
{
    return collision_box_at_foot(
        position_x, position_y + CHUM_WORLD_ACTOR_FOOT_OFFSET_Y);
}

static bool collision_boxes_intersect(
    chum_collision_box first, chum_collision_box second)
{
    return first.left < second.right && first.right > second.left &&
           first.top < second.bottom && first.bottom > second.top;
}

static bool world_box_open(
    const game_state *game, chum_collision_box box)
{
    int first_x = world_cell_for_position(box.left);
    int last_x = world_cell_for_position(box.right - 1);
    int first_y = world_cell_for_position(box.top);
    int last_y = world_cell_for_position(box.bottom - 1);
    int x;
    int y;
    if (!game || box.left >= box.right || box.top >= box.bottom)
        return false;
    for (y = first_y; y <= last_y; ++y) {
        for (x = first_x; x <= last_x; ++x) {
            chum_collision_box contact;
            int contact_x;
            int contact_y;
            if (!tile_walkable(game, x, y)) return false;
            if (world_tile(game, x, y) != 'N') continue;
            contact_x =
                x * CHUM_WORLD_POSITION_SCALE +
                CHUM_WORLD_POSITION_SCALE / 2;
            contact_y =
                y * CHUM_WORLD_POSITION_SCALE +
                CHUM_WORLD_POSITION_SCALE / 2 +
                CHUM_WORLD_CONTACT_FOOT_OFFSET_Y;
            contact = collision_box_at_foot(contact_x, contact_y);
            if (collision_boxes_intersect(box, contact)) return false;
        }
    }
    return true;
}

bool world_footprint_open(
    const game_state *game, int position_x, int position_y)
{
    return world_box_open(
        game, actor_collision_box(position_x, position_y));
}

bool find_world_tile(const game_state *game, char wanted,
                            int *found_x, int *found_y)
{
    int x;
    int y;
    for (y = 0; y < GAME_WORLD_ROWS; ++y) {
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
            if (world_tile(game, x, y) != wanted) continue;
            if (found_x) *found_x = x;
            if (found_y) *found_y = y;
            return true;
        }
    }
    return false;
}

static bool area_action_available(
    const game_state *game, const chum_area_action *action)
{
    if (!game || !action) return false;
    return action->effect != CHUM_AREA_EFFECT_DIALOGUE ||
           action->target_id == game->mission_stage;
}

const chum_area_action *nearby_area_action(
    const game_state *game, chum_area_action_trigger trigger,
    int effect, bool require_available)
{
    const chum_area *area = current_area(game);
    const chum_area_action *best = NULL;
    int best_distance = INT_MAX;
    size_t index;
    if (!game || !area) return NULL;
    for (index = 0u; index < area->action_count; ++index) {
        const chum_area_action *action = &area->actions[index];
        int distance;
        if (action->trigger != trigger ||
            (effect >= 0 && (int)action->effect != effect) ||
            (require_available &&
             !area_action_available(game, action)))
            continue;
        distance =
            absolute_int(action->x - game->player_x) +
            absolute_int(action->y - game->player_y);
        if (distance > action->range || distance >= best_distance)
            continue;
        best = action;
        best_distance = distance;
    }
    return best;
}

bool nearby_area_effect(
    const game_state *game, chum_area_action_effect effect)
{
    return nearby_area_action(
               game, CHUM_AREA_TRIGGER_ACTION, (int)effect, false) !=
           NULL;
}

int next_living_crew(const game_state *game, int after)
{
    int offset;
    for (offset = 1; offset <= CHUM_CREW_COUNT; ++offset) {
        int index = (after + offset) % CHUM_CREW_COUNT;
        const chum_crew_member *member = &game->crew[index];
        if (member->runner_state == CHUM_RUNNER_ACTIVE &&
            member->hp > 0 && member->stun < member->max_stun)
            return index;
    }
    return -1;
}

bool member_conscious(const chum_crew_member *member)
{
    return member && member->runner_state == CHUM_RUNNER_ACTIVE &&
           member->hp > 0 && member->stun < member->max_stun;
}

bool member_on_active_roster(const chum_crew_member *member)
{
    return member &&
           (member->runner_state == CHUM_RUNNER_ACTIVE ||
            member->runner_state == CHUM_RUNNER_RECOVERING ||
            member->runner_state == CHUM_RUNNER_INCAPACITATED);
}

bool game_settle_runner_payroll(
    game_state *game, int gross_reward, chum_runner_payroll *payroll)
{
    chum_runner_payroll result = {0};
    int index;
    if (!game || gross_reward < 0) return false;
    if (gross_reward == 0) {
        if (payroll) *payroll = result;
        return true;
    }
    for (index = 1; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        int quote = game_runner_payroll_quote(game, index);
        if (quote <= 0) continue;
        result.due += quote;
        if (game->credits >= quote) {
            game->credits -= quote;
            result.paid += quote;
            result.paid_runners++;
            continue;
        }
        result.paid += game->credits;
        game->credits = 0;
        result.lapsed_runners++;
        (void)game_loyalty_change(
            game, index, CHUM_LOYALTY_ABANDONMENT, 0);
        member->runner_state = CHUM_RUNNER_AVAILABLE;
        member->availability = maximum_int(0, member->availability - 5);
        member->recovery_runs = 0;
        member->status = CHUM_STATUS_CLEAR;
        member->overwatch = 0;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        if (game->active_crew == index) {
            int next = next_living_crew(game, index);
            if (next >= 0) game->active_crew = next;
        }
    }
    if (payroll) *payroll = result;
    return true;
}

bool member_inventory_accessible(const chum_crew_member *member)
{
    return member &&
           member->runner_state != CHUM_RUNNER_CAPTURED &&
           member->runner_state != CHUM_RUNNER_LOST;
}

bool crew_alive(const game_state *game)
{
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (member_conscious(&game->crew[index])) return true;
    return false;
}

bool enemy_active(const chum_enemy *enemy)
{
    return enemy && enemy->hp > 0 && !enemy->surrendered;
}

bool enemies_alive(const game_state *game)
{
    int index;
    for (index = 0; index < game->enemy_count; ++index)
        if (enemy_active(&game->enemies[index])) return true;
    return false;
}

int next_living_enemy(const game_state *game, int after)
{
    int offset;
    if (game->enemy_count <= 0) return -1;
    for (offset = 1; offset <= game->enemy_count; ++offset) {
        int index = (after + offset) % game->enemy_count;
        if (enemy_active(&game->enemies[index])) return index;
    }
    return -1;
}

static bool find_encounter_spawn(
    const game_state *game, int preferred_x, int preferred_y,
    bool occupied[CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS],
    int *spawn_x, int *spawn_y)
{
    int distance;
    int x;
    int y;
    if (!game || !occupied || !spawn_x || !spawn_y)
        return false;
    for (distance = 0;
         distance < CHUM_ENCOUNTER_COLUMNS + CHUM_ENCOUNTER_ROWS;
         ++distance) {
        for (y = 0; y < CHUM_ENCOUNTER_ROWS; ++y) {
            for (x = 0; x < CHUM_ENCOUNTER_COLUMNS; ++x) {
                if (absolute_int(x - preferred_x) +
                        absolute_int(y - preferred_y) != distance ||
                    occupied[y][x] ||
                    !battle_tile_open(game, x, y))
                    continue;
                occupied[y][x] = true;
                *spawn_x = x;
                *spawn_y = y;
                return true;
            }
        }
    }
    return false;
}

bool migrate_encounter_to_authored_world(game_state *game)
{
    bool occupied[
        CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS] = {{false}};
    int old_crew_x[CHUM_CREW_COUNT];
    int old_crew_y[CHUM_CREW_COUNT];
    int old_enemy_x[CHUM_ENEMY_MAX];
    int old_enemy_y[CHUM_ENEMY_MAX];
    int anchor_x;
    int anchor_y;
    int anchor_offset_x;
    int anchor_offset_y;
    int index;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        game->active_crew < 0 ||
        game->active_crew >= CHUM_CREW_COUNT)
        return false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        old_crew_x[index] = game->crew[index].battle_x;
        old_crew_y[index] = game->crew[index].battle_y;
    }
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        old_enemy_x[index] = game->enemies[index].x;
        old_enemy_y[index] = game->enemies[index].y;
    }
    anchor_x = old_crew_x[game->active_crew];
    anchor_y = old_crew_y[game->active_crew];
    anchor_offset_x = game->player_offset_x;
    anchor_offset_y = game->player_offset_y;
    clear_encounter_offsets(game);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        int spawn_x;
        int spawn_y;
        int preferred_x =
            game->player_x + old_crew_x[index] - anchor_x;
        int preferred_y =
            game->player_y + old_crew_y[index] - anchor_y;
        if (index == game->active_crew) {
            preferred_x = game->player_x;
            preferred_y = game->player_y;
        }
        if (!find_encounter_spawn(
                game, preferred_x, preferred_y, occupied,
                &spawn_x, &spawn_y))
            return false;
        game->crew[index].battle_x = spawn_x;
        game->crew[index].battle_y = spawn_y;
    }
    for (index = 0; index < game->enemy_count; ++index) {
        int spawn_x;
        int spawn_y;
        int preferred_x =
            game->player_x + old_enemy_x[index] - anchor_x;
        int preferred_y =
            game->player_y + old_enemy_y[index] - anchor_y;
        if (!find_encounter_spawn(
                game, preferred_x, preferred_y, occupied,
                &spawn_x, &spawn_y))
            return false;
        game->enemies[index].x = spawn_x;
        game->enemies[index].y = spawn_y;
    }
    game->encounter_crew_offset_x[game->active_crew] =
        anchor_offset_x;
    game->encounter_crew_offset_y[game->active_crew] =
        anchor_offset_y;
    sync_player_to_active_encounter(game);
    return true;
}

game_event game_begin_encounter(game_state *game)
{
    bool occupied[
        CHUM_ENCOUNTER_ROWS][CHUM_ENCOUNTER_COLUMNS] = {{false}};
    int crew_preferred[CHUM_CREW_COUNT][2];
    int enemy_preferred[CHUM_ENEMY_MAX][2];
    int crew_positions[CHUM_CREW_COUNT][2];
    int placed_enemy_positions[CHUM_ENEMY_MAX][2];
    int index;
    int preferred;
    int forward_x = 0;
    int forward_y = 1;
    int side_x;
    int side_y;
    int contract_pressure = 0;
    int security;
    bool restricted;
    if (!game || game->mode != GAME_MODE_WORLD || !crew_alive(game))
        return GAME_EVENT_NONE;
    restricted = facility_active(game) &&
                 active_target_area(game) == game->facility_area;
    if (!restricted) game->encounter_origin = CHUM_ENCOUNTER_WORLD;
    if (restricted &&
        !site_route_available(game, CHUM_SITE_ROUTE_LOUD)) {
        set_message(game, "This site has no viable loud breach route.");
        return GAME_EVENT_CONFIRM;
    }
    security = district_security(game, game->area_id);
    if (restricted && game->facility_alert < CHUM_ALERT_ALARMED &&
        game->encounter_origin != CHUM_ENCOUNTER_REINFORCEMENT) {
        game->facility_awareness = CHUM_AWARENESS_ALARMED;
        refresh_facility_alert(game);
    }
    if (game->player_facing == GAME_PLAYER_UP) {
        forward_y = -1;
    } else if (game->player_facing == GAME_PLAYER_LEFT) {
        forward_x = -1;
        forward_y = 0;
    } else if (game->player_facing == GAME_PLAYER_RIGHT) {
        forward_x = 1;
        forward_y = 0;
    }
    side_x = -forward_y;
    side_y = forward_x;
    preferred = game->reputation % CHUM_CREW_COUNT;
    game->active_crew = member_conscious(&game->crew[preferred]) ? preferred :
                        next_living_crew(game, preferred);
    if (game->active_crew < 0) return GAME_EVENT_NONE;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        int formation = index - game->active_crew;
        crew_preferred[index][0] =
            game->player_x - forward_x +
            side_x * formation;
        crew_preferred[index][1] =
            game->player_y - forward_y +
            side_y * formation;
    }
    crew_preferred[game->active_crew][0] = game->player_x;
    crew_preferred[game->active_crew][1] = game->player_y;
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        int lane = index - 1;
        int depth = 4 + (index == 2 ? 1 : 0);
        enemy_preferred[index][0] =
            game->player_x + forward_x * depth + side_x * lane * 2;
        enemy_preferred[index][1] =
            game->player_y + forward_y * depth + side_y * lane * 2;
    }
    game->mode = GAME_MODE_ENCOUNTER;
    clear_standard_attack(game);
    clear_enemy_attack(game);
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->generated_contract.target_area)) {
        if (game->generated_contract.risk >= 7) contract_pressure++;
        if (game_faction_hostile(
                game, game->generated_contract.opposition_faction_id))
            contract_pressure++;
    }
    game->enemy_count = restricted ? 2 : minimum_int(
        CHUM_ENEMY_MAX,
        2 + (security >= 4 ? 1 : 0) +
        game->reputation / 4 + contract_pressure);
    for (index = 0; index < game->enemy_count; ++index) {
        int archetype_id = restricted ?
            (index == 0 ? 2 : 4) :
            (current_district_id(game) + game->mission_stage +
             security + index) %
                CHUM_ENEMY_ARCHETYPE_COUNT;
        const chum_enemy_archetype *archetype = game_content_enemy(archetype_id);
        int hp = archetype->hp + game->reputation * 3;
        game->enemies[index] = (chum_enemy){
            archetype_id, hp, hp, archetype->armor + game->reputation / 5,
            CHUM_STATUS_CLEAR, enemy_preferred[index][0],
            enemy_preferred[index][1],
            restricted && game->facility_alert < CHUM_ALERT_ALARMED ? 0 : 1,
            3, 6,
            archetype->morale,
            0
        };
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        if (!find_encounter_spawn(
                game, crew_preferred[index][0],
                crew_preferred[index][1], occupied,
                &crew_positions[index][0],
                &crew_positions[index][1])) {
            game->mode = GAME_MODE_WORLD;
            game->enemy_count = 0;
            game->target_enemy = -1;
            set_message(
                game,
                "This battlefield has no safe deployment route.");
            return GAME_EVENT_CONFIRM;
        }
    }
    for (index = 0; index < game->enemy_count; ++index) {
        if (!find_encounter_spawn(
                game, enemy_preferred[index][0],
                enemy_preferred[index][1], occupied,
                &placed_enemy_positions[index][0],
                &placed_enemy_positions[index][1])) {
            game->mode = GAME_MODE_WORLD;
            game->enemy_count = 0;
            game->target_enemy = -1;
            set_message(
                game,
                "This battlefield has no hostile deployment route.");
            return GAME_EVENT_CONFIRM;
        }
    }
    clear_encounter_offsets(game);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        game->crew[index].battle_x = crew_positions[index][0];
        game->crew[index].battle_y = crew_positions[index][1];
        game->crew[index].overwatch = 0;
        game->crew[index].status = CHUM_STATUS_CLEAR;
    }
    for (index = 0; index < game->enemy_count; ++index) {
        game->enemies[index].x =
            placed_enemy_positions[index][0];
        game->enemies[index].y =
            placed_enemy_positions[index][1];
    }
    if (game->crew[game->active_crew].battle_x == game->player_x &&
        game->crew[game->active_crew].battle_y == game->player_y) {
        game->encounter_crew_offset_x[game->active_crew] =
            game->player_offset_x;
        game->encounter_crew_offset_y[game->active_crew] =
            game->player_offset_y;
    } else {
        game->player_offset_x = 0;
        game->player_offset_y = 0;
    }
    sync_player_to_active_encounter(game);
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->target_enemy = 0;
    game->combat_round = 1;
    game->cover = 0;
    game->enemy_disabled_turns = 0;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    game->reinforcement_timer =
        restricted && !game->sensors_disabled &&
        game->facility_alert >= CHUM_ALERT_ALARMED ? 2 : 0;
    game->flash_ticks = 8;
    (void)snprintf(game->message, sizeof game->message,
                   "%d hostiles // %s origin // %s alert // %s // %d AP.",
                   game->enemy_count,
                   game->encounter_origin == CHUM_ENCOUNTER_SOCIAL ? "SOCIAL" :
                   (game->encounter_origin == CHUM_ENCOUNTER_MATRIX ? "MATRIX" :
                    (game->encounter_origin == CHUM_ENCOUNTER_REINFORCEMENT ?
                     "RESPONSE" : "WORLD")),
                   game_alert_name(game->facility_alert),
                   game_campaign_phase_name(
                       game_campaign_phase_for(game)),
                   CHUM_MAX_ACTION_POINTS);
    return GAME_EVENT_ENCOUNTER;
}

bool complete_mission(game_state *game)
{
    const chum_mission *mission = game_content_mission(game->mission_id);
    int completed_mission = game->mission_id;
    int recorded_choice;
    int index;
    int reward;
    chum_contract_outcome outcome;
    if (!mission || game->mission_phase < 4 || !game->extraction_ready)
        return false;
    reward = mission->reward;
    if ((game->consequence_flags & (UINT32_C(1) << (unsigned int)game->mission_id)) != 0u)
        reward += 25;
    if (game->story_contract.state != CHUM_CONTRACT_ACTIVE &&
        !game_contract_begin_story(game, game->mission_id))
        return false;
    game->story_contract.offered_reward = reward;
    recorded_choice =
        game_dialogue_recorded_choice(game, game->mission_id);
    if (recorded_choice >= 0 &&
        (size_t)recorded_choice <
            game_content_dialogue(game->mission_id)->choice_count)
        outcome =
            game_content_dialogue(game->mission_id)->
                choices[recorded_choice].outcome;
    else
        outcome =
            (game->consequence_flags &
             (UINT32_C(1) << (unsigned int)game->mission_id)) != 0u ||
            !game_content_run_family((int)mission->family)->quiet_outcome ?
            CHUM_OUTCOME_LOUD : CHUM_OUTCOME_QUIET;
    reward = game_contract_complete_story(game, outcome);
    if (reward < 0) {
        set_message(
            game,
            "Extraction remains blocked until every required goal is complete.");
        return false;
    }
    remember_facility_alert(game);
    remember_facility_route(game);
    game->mission_flags |= UINT32_C(1) << (unsigned int)game->mission_id;
    if (completed_mission >= 0 &&
        completed_mission < CHUM_KEY_ITEM_COUNT)
        game->key_item_mask |=
            UINT32_C(1) << (unsigned int)completed_mission;
    game->mission_stage++;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        if (!member_on_active_roster(&game->crew[index]))
            continue;
        game->crew[index].xp += 20;
        advance_member(&game->crew[index]);
    }
    game->mission_id = -1;
    game->mission_phase = 0;
    game->extraction_ready = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "Extraction clean. %d credits remain after runner shares.",
                   reward);
    if (start_mission_cinematic(
            game, completed_mission, CHUM_STORY_TRIGGER_COMPLETION) !=
            GAME_EVENT_CINEMATIC &&
        (game->cinematic_seen_mask &
         cinematic_bit(mission->cinematic_id)) != 0u) {
        int interlude_id = pending_interlude_after_cinematic(
            game, mission->cinematic_id);
        if (interlude_id >= 0)
            (void)start_interlude(game, interlude_id);
        else
            (void)start_pending_finale_ending(
                game, mission->cinematic_id);
    }
    return true;
}

const chum_area_link *area_link_at(
    const chum_area *area, int x, int y)
{
    size_t index;
    if (!area) return NULL;
    for (index = 0u; index < area->link_count; ++index)
        if (area->links[index].source_x == x &&
            area->links[index].source_y == y)
            return &area->links[index];
    return NULL;
}

const chum_area_action *area_action_at(
    const chum_area *area, int x, int y,
    chum_area_action_trigger trigger)
{
    size_t index;
    if (!area) return NULL;
    for (index = 0u; index < area->action_count; ++index)
        if (area->actions[index].x == x &&
            area->actions[index].y == y &&
            area->actions[index].trigger == trigger)
            return &area->actions[index];
    return NULL;
}

static bool area_link_allowed(
    const game_state *game, const chum_area_link *link)
{
    if (!game || !link) return false;
    switch (link->gate) {
    case CHUM_AREA_GATE_OPEN:
        return true;
    case CHUM_AREA_GATE_MAPPED:
        return (game->map_mask &
                (UINT32_C(1) <<
                 (unsigned int)link->destination_area)) != 0u;
    case CHUM_AREA_GATE_MISSION_STAGE:
        return game->mission_stage >= link->gate_value;
    case CHUM_AREA_GATE_ACTIVE_MISSION:
        return game->mission_id == link->gate_value &&
               game->story_contract.state == CHUM_CONTRACT_ACTIVE &&
               game_in_district(
                   game, game->story_contract.target_area);
    }
    return false;
}

static void describe_blocked_area_link(
    game_state *game, const chum_area_link *link)
{
    if (!game || !link) return;
    switch (link->gate) {
    case CHUM_AREA_GATE_MAPPED:
        set_message(
            game,
            "That destination is not yet indexed in the pocket terminal.");
        break;
    case CHUM_AREA_GATE_MISSION_STAGE:
        set_message(
            game,
            "Kestrel quarantine remains sealed until the crew earns clearance.");
        break;
    case CHUM_AREA_GATE_ACTIVE_MISSION:
        set_message(
            game,
            "The ward instance exists only while Mercy Protocol is active.");
        break;
    case CHUM_AREA_GATE_OPEN:
        set_message(game, "That authored route is temporarily unavailable.");
        break;
    }
}

void record_generated_arrival(
    game_state *game, int destination_district)
{
    chum_contract *contract;
    if (!game) return;
    contract = &game->generated_contract;
    if (contract->state == CHUM_CONTRACT_ACTIVE &&
        contract->target_area == destination_district &&
        (contract->objective_mask & CHUM_OBJECTIVE_ARRIVE) != 0u &&
        (contract->completed_mask & CHUM_OBJECTIVE_ARRIVE) == 0u)
        (void)game_contract_record_objective(
            game, CHUM_OBJECTIVE_ARRIVE, CHUM_OUTCOME_NONE);
}

static game_event transition_area_link(
    game_state *game, const chum_area_link *link, bool count_step)
{
    const chum_area *source;
    const chum_area *destination;
    int source_district;
    int destination_district;
    int discovered_contacts;
    bool district_crossing;
    if (!game || !link) return GAME_EVENT_NONE;
    destination = game_content_area(link->destination_area);
    source = current_area(game);
    if (!source || !destination) return GAME_EVENT_NONE;
    if (!area_link_allowed(game, link)) {
        describe_blocked_area_link(game, link);
        return GAME_EVENT_CONFIRM;
    }
    source_district = source->district_id;
    destination_district = destination->district_id;
    district_crossing = source_district != destination_district;
    if (district_crossing &&
        game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game->generated_contract.target_area == source_district &&
        (game->generated_contract.objective_mask &
         CHUM_OBJECTIVE_EXTRACT) != 0u) {
        const chum_run_family *family =
            game_content_run_family(
                (int)game->generated_contract.family);
        chum_contract_outcome outcome =
            game->generated_contract.outcome != CHUM_OUTCOME_NONE ?
            game->generated_contract.outcome :
            (family && family->quiet_outcome ?
             CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD);
        (void)game_contract_record_objective(
            game, CHUM_OBJECTIVE_EXTRACT, outcome);
        if (game_contract_required_complete(
                &game->generated_contract))
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_SUCCESS, outcome);
    }
    if (district_crossing && game->extraction_ready &&
        !complete_mission(game))
        return GAME_EVENT_CONFIRM;
    if (count_step) {
        game->steps++;
        game->walk_ticks = 12u;
    }
    game->area_id = link->destination_area;
    record_generated_arrival(game, destination_district);
    game->map_mask |=
        UINT32_C(1) << (unsigned int)link->destination_area;
    discovered_contacts =
        discover_district_contacts(game, destination_district);
    game->player_x = link->destination_x;
    game->player_y = link->destination_y;
    snap_player_position(game);
    if (district_crossing) game_advance_campaign_time(game, 1);
    if (active_target_area(game) == destination_district &&
        game->facility_area != destination_district)
        prepare_facility(game, destination_district);
    if (discovered_contacts > 0) {
        (void)snprintf(
            game->message, sizeof game->message,
            "Entered %.40s. %d local contact%s added.",
            destination->name,
            discovered_contacts,
            discovered_contacts == 1 ? "" : "s");
    } else {
        (void)snprintf(
            game->message, sizeof game->message,
            "Entered %.36s. %s",
            destination->name,
            district_crossing ?
            "Routes, time, and heat carry across districts." :
            "The local interior shares its district state.");
    }
    return GAME_EVENT_CONFIRM;
}

game_event transition_area(game_state *game, int direction)
{
    const chum_area *area;
    int destination_id;
    size_t index;
    if (!game || (direction != -1 && direction != 1))
        return GAME_EVENT_NONE;
    area = current_area(game);
    destination_id = game->area_id + direction;
    if (!area || area->kind != CHUM_AREA_EXTERIOR ||
        destination_id < 0 ||
        destination_id >= CHUM_DISTRICT_COUNT) {
        set_message(game, "The district perimeter is sealed tonight.");
        return GAME_EVENT_CONFIRM;
    }
    for (index = 0u; index < area->link_count; ++index)
        if (area->links[index].destination_area == destination_id)
            return transition_area_link(
                game, &area->links[index], false);
    set_message(game, "No authored district link exists in that direction.");
    return GAME_EVENT_CONFIRM;
}

static game_event area_contract_opportunity_action(
    game_state *game, const chum_area_action *action)
{
    chum_contract *contract;
    const chum_run_family *family;
    const chum_run_template *template;
    const chum_area *safehouse;
    uint32_t required_before_extraction;
    if (!game || !action || !action->contract_opportunity)
        return GAME_EVENT_NONE;
    contract = &game->generated_contract;
    family = game_content_run_family((int)contract->family);
    template = game_contract_template(contract);
    if (game->story_contract.state == CHUM_CONTRACT_ACTIVE ||
        contract->state != CHUM_CONTRACT_ACTIVE || !family ||
        !game_in_district(game, contract->target_area) ||
        (game_contract_optional_mask(contract) &
         CHUM_OBJECTIVE_OPPORTUNITY) == 0u) {
        set_message(game, game_area_action_message(game, action));
        return GAME_EVENT_CONFIRM;
    }
    if (!game_contract_optional_complete(contract)) {
        if (game_contract_record_objective(
                game, CHUM_OBJECTIVE_OPPORTUNITY,
                CHUM_OUTCOME_NONE) == GAME_EVENT_NONE)
            return GAME_EVENT_NONE;
        (void)snprintf(
            game->message, sizeof game->message,
            "OPTIONAL: %.46s // bonus and route banked.",
            template ? template->optional_objective :
                       family->optional_objective);
        return GAME_EVENT_REWARD;
    }
    if ((contract->objective_mask & CHUM_OBJECTIVE_EXTRACT) == 0u ||
        !family->alternate_outcome) {
        (void)snprintf(
            game->message, sizeof game->message,
            "Optional objective banked: %.58s",
            template ? template->optional_objective :
                       family->optional_objective);
        return GAME_EVENT_CONFIRM;
    }
    required_before_extraction =
        contract->objective_mask & ~((uint32_t)CHUM_OBJECTIVE_EXTRACT);
    if ((contract->completed_mask & required_before_extraction) !=
        required_before_extraction) {
        set_message(
            game,
            "Safehouse handoff is mapped; secure every required objective first.");
        return GAME_EVENT_CONFIRM;
    }
    if (contract->outcome == CHUM_OUTCOME_COLLATERAL) {
        set_message(
            game,
            "Collateral burned the safehouse handoff; use a standard extraction.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < CHUM_ALTERNATE_EXTRACTION_COST) {
        (void)snprintf(
            game->message, sizeof game->message,
            "Safehouse handoff needs %d credits; contract state is unchanged.",
            CHUM_ALTERNATE_EXTRACTION_COST);
        return GAME_EVENT_CONFIRM;
    }
    safehouse = game_content_area(0);
    if (!safehouse) return GAME_EVENT_NONE;
    if (game_contract_record_objective(
            game, CHUM_OBJECTIVE_EXTRACT,
            CHUM_OUTCOME_ALTERNATE) == GAME_EVENT_NONE ||
        !game_contract_required_complete(contract) ||
        game_contract_resolve(
            game, CHUM_CONTRACT_SUCCESS,
            CHUM_OUTCOME_ALTERNATE) == GAME_EVENT_NONE)
        return GAME_EVENT_NONE;
    game->credits -= CHUM_ALTERNATE_EXTRACTION_COST;
    game_advance_campaign_time(game, CHUM_ALTERNATE_EXTRACTION_HOURS);
    game->area_id = 0;
    game->map_mask |= UINT32_C(1);
    game->player_x = safehouse->entry_x;
    game->player_y = safehouse->entry_y;
    snap_player_position(game);
    game->mode = GAME_MODE_WORLD;
    game->vendor_id = -1;
    game->facility_area = -1;
    game->facility_route = CHUM_FACILITY_NONE;
    game->facility_objective_secured = 0;
    game->stealth_mode = 0;
    game->sensors_disabled = 0;
    game->facility_clearance = 0;
    game->facility_door_open = 0;
    game->reinforcement_timer = 0;
    (void)snprintf(
        game->message, sizeof game->message,
        "Safehouse handoff costs %d credits and %d hours; alternate settlement is ready.",
        CHUM_ALTERNATE_EXTRACTION_COST,
        CHUM_ALTERNATE_EXTRACTION_HOURS);
    return GAME_EVENT_REWARD;
}

game_event area_extraction_action(game_state *game)
{
    if (!game) return GAME_EVENT_NONE;
    if (game->extraction_ready) {
        return complete_mission(game) ?
               GAME_EVENT_REWARD : GAME_EVENT_CONFIRM;
    }
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(
            game, game->generated_contract.target_area) &&
        (game->generated_contract.objective_mask &
         CHUM_OBJECTIVE_EXTRACT) != 0u) {
        const chum_run_family *family =
            game_content_run_family(
                (int)game->generated_contract.family);
        chum_contract_outcome outcome =
            game->generated_contract.outcome != CHUM_OUTCOME_NONE ?
            game->generated_contract.outcome :
            (family && family->quiet_outcome ?
             CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD);
        (void)game_contract_record_objective(
            game, CHUM_OBJECTIVE_EXTRACT, outcome);
        if (game_contract_required_complete(
                &game->generated_contract))
            return game_contract_resolve(
                game, CHUM_CONTRACT_SUCCESS, outcome);
        return GAME_EVENT_CONFIRM;
    }
    set_message(
        game, "Extraction is cold until the mission objective is secured.");
    return GAME_EVENT_CONFIRM;
}

static game_event area_objective_action(game_state *game)
{
    const chum_mission *mission;
    int district_id;
    if (!game ||
        !game_in_district(game, active_target_area(game)))
        return GAME_EVENT_NONE;
    mission = game_content_mission(game->mission_id);
    district_id = current_district_id(game);
    if (game->facility_area != district_id)
        prepare_facility(game, district_id);
    if (mission && game->mission_phase == 1)
        game_contract_story_objective(
            game, CHUM_OBJECTIVE_ARRIVE, CHUM_OUTCOME_NONE);
    if (game->story_contract.state != CHUM_CONTRACT_ACTIVE &&
        game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        (game->generated_contract.objective_mask &
         CHUM_OBJECTIVE_COMBAT) == 0u) {
        const chum_run_family *family =
            game_content_run_family(
                (int)game->generated_contract.family);
        chum_contract_outcome outcome =
            family && family->quiet_outcome ?
            CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD;
        secure_facility_objective(
            game, CHUM_FACILITY_NEGOTIATED, outcome);
        set_message(
            game,
            (game->generated_contract.objective_mask &
             CHUM_OBJECTIVE_MATRIX) != 0u ?
            "Target access is secured. Complete the marked Matrix objective." :
            "Broker access holds. Carry the objective to extraction.");
        return GAME_EVENT_REWARD;
    }
    if (game->facility_clearance) {
        secure_facility_objective(
            game, CHUM_FACILITY_NEGOTIATED, CHUM_OUTCOME_QUIET);
        set_message(
            game,
            "Checkpoint clearance holds. The protected objective is secured.");
        return GAME_EVENT_REWARD;
    }
    if (game->sensors_disabled) {
        secure_facility_objective(
            game, CHUM_FACILITY_MATRIX_ASSISTED, CHUM_OUTCOME_QUIET);
        set_message(
            game,
            "Blind sensors admit the crew; the objective leaves no alarm trail.");
        return GAME_EVENT_REWARD;
    }
    if (game->stealth_mode &&
        game->facility_alert == CHUM_ALERT_UNAWARE) {
        secure_facility_objective(
            game, CHUM_FACILITY_UNNOTICED, CHUM_OUTCOME_QUIET);
        set_message(
            game,
            "The crew crosses unseen and secures the protected objective.");
        return GAME_EVENT_REWARD;
    }
    if (mission && game->mission_phase == 1)
        game->mission_phase = 2;
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE) {
        uint32_t objectives = CHUM_OBJECTIVE_ARRIVE;
        if ((game->generated_contract.objective_mask &
             CHUM_OBJECTIVE_PACKAGE) != 0u)
            objectives |= CHUM_OBJECTIVE_PACKAGE;
        (void)game_contract_record_objective(
            game,
            objectives & game->generated_contract.objective_mask,
            CHUM_OUTCOME_LOUD);
    }
    game->encounter_origin = CHUM_ENCOUNTER_WORLD;
    return game_begin_encounter(game);
}

game_event execute_area_action(
    game_state *game, const chum_area_action *action,
    bool count_step)
{
    const chum_dialogue *dialogue;
    const chum_area_link *link;
    uint64_t bit;
    if (!game || !action || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    switch (action->effect) {
    case CHUM_AREA_EFFECT_MESSAGE:
        if (action->contract_opportunity)
            return area_contract_opportunity_action(game, action);
        set_message(game, game_area_action_message(game, action));
        return GAME_EVENT_CONFIRM;
    case CHUM_AREA_EFFECT_DIALOGUE:
        if (action->target_id != game->mission_stage) {
            set_message(
                game,
                "This fixer stays dark until the current contract chain advances.");
            return GAME_EVENT_CONFIRM;
        }
        dialogue = game_content_dialogue(action->target_id);
        if (!dialogue || dialogue->area_id != game->area_id)
            return GAME_EVENT_NONE;
        bit = UINT32_C(1) << (unsigned int)action->target_id;
        if ((game->dialogue_flags & bit) != 0u) {
            set_message(
                game,
                "That conversation is settled; its consequences remain.");
            return GAME_EVENT_CONFIRM;
        }
        game->dialogue_id = action->target_id;
        game->dialogue_cursor = 0;
        if (!game_dialogue_choice_visible(
                game, &dialogue->choices[game->dialogue_cursor])) {
            int first = dialogue_raw_choice_for_visible(game, dialogue, 0);
            if (first < 0) return GAME_EVENT_NONE;
            game->dialogue_cursor = first;
        }
        game->mode = GAME_MODE_DIALOGUE;
        game_accessibility_reset_text(game);
        set_message(game, dialogue->prompt);
        return GAME_EVENT_CONFIRM;
    case CHUM_AREA_EFFECT_SAFEHOUSE:
    case CHUM_AREA_EFFECT_TRANSIT:
        return game_open_services(game);
    case CHUM_AREA_EFFECT_MATRIX:
        return game_enter_matrix(game);
    case CHUM_AREA_EFFECT_SERVICE:
        return game_open_services(game);
    case CHUM_AREA_EFFECT_VENDOR:
        return game_open_vendor(game);
    case CHUM_AREA_EFFECT_CONTACT: {
        const chum_area *area = current_area(game);
        const chum_contact *contact =
            area ? game_content_contact(area->host_contact_id) : NULL;
        int index;
        int ordinal = 0;
        if (!area || !contact ||
            area->kind != CHUM_AREA_PUBLIC_INTERIOR)
            return GAME_EVENT_NONE;
        game->contact_mask |=
            UINT32_C(1) << (unsigned int)area->host_contact_id;
        for (index = 0; index < area->host_contact_id; ++index)
            if ((game->contact_mask &
                 (UINT32_C(1) << (unsigned int)index)) != 0u)
                ordinal++;
        game->mode = GAME_MODE_TERMINAL;
        game->terminal_section = CHUM_TERMINAL_CONTACTS;
        game->terminal_cursor = ordinal;
        set_message(game, game_area_action_message(game, action));
        return GAME_EVENT_CONFIRM;
    }
    case CHUM_AREA_EFFECT_TRAVEL:
        link = area_link_at(
            current_area(game), action->x, action->y);
        if (!link || link->destination_area != action->target_id)
            return GAME_EVENT_NONE;
        return transition_area_link(game, link, count_step);
    case CHUM_AREA_EFFECT_OBJECTIVE:
        return area_objective_action(game);
    case CHUM_AREA_EFFECT_EXTRACTION:
        return area_extraction_action(game);
    }
    return GAME_EVENT_NONE;
}
static game_event move_tactical(game_state *game, int dx, int dy);

static void face_movement(game_state *game, int dx, int dy)
{
    game_player_facing facing = game->player_facing;
    if (dx < 0) facing = GAME_PLAYER_LEFT;
    else if (dx > 0) facing = GAME_PLAYER_RIGHT;
    else if (dy < 0) facing = GAME_PLAYER_UP;
    else if (dy > 0) facing = GAME_PLAYER_DOWN;
    if (facing != game->player_facing) {
        game->player_facing = facing;
        game->walk_ticks = 0u;
        game->walk_phase = 0u;
    }
}

static game_event enter_world_cell(
    game_state *game, int next_x, int next_y,
    int offset_x, int offset_y, uint32_t walk_ticks)
{
    char tile;
    const chum_area_action *step_action;
    const chum_area_action *prompt_action;
    game_event action_event;
    step_action = area_action_at(
        current_area(game), next_x, next_y,
        CHUM_AREA_TRIGGER_STEP);
    if (step_action &&
        step_action->effect == CHUM_AREA_EFFECT_TRAVEL)
        return execute_area_action(game, step_action, true);
    game->player_x = next_x;
    game->player_y = next_y;
    game->player_offset_x = offset_x;
    game->player_offset_y = offset_y;
    game->steps++;
    game->walk_ticks = walk_ticks;
    tile = world_tile(game, next_x, next_y);
    {
        game_event observed = observe_facility_step(game, tile);
        if (observed != GAME_EVENT_NONE) return observed;
    }
    if (step_action) {
        action_event = execute_area_action(game, step_action, false);
        if (action_event != GAME_EVENT_NONE) return action_event;
        set_message(
            game, game_area_action_message(game, step_action));
    } else {
        prompt_action = nearby_area_action(
            game, CHUM_AREA_TRIGGER_ACTION, -1, true);
        if (!prompt_action)
            prompt_action = nearby_area_action(
                game, CHUM_AREA_TRIGGER_ACTION, -1, false);
        if (prompt_action)
            set_message(
                game, game_area_action_message(game, prompt_action));
    }
    if (GAME_PROFILE.encounter_stride > 0 && game->steps > 0u &&
        game->steps % (uint32_t)GAME_PROFILE.encounter_stride == 0u)
        return game_begin_encounter(game);
    return GAME_EVENT_CONFIRM;
}

static int movement_bit(int dx, int dy)
{
    if (dx < 0) return CHUM_MOVEMENT_LEFT;
    if (dx > 0) return CHUM_MOVEMENT_RIGHT;
    if (dy < 0) return CHUM_MOVEMENT_UP;
    if (dy > 0) return CHUM_MOVEMENT_DOWN;
    return 0;
}

static void movement_intent(
    const game_state *game, int *dx, int *dy)
{
    int horizontal = 0;
    int vertical = 0;
    if (game) {
        horizontal =
            ((game->movement_held & CHUM_MOVEMENT_RIGHT) != 0) -
            ((game->movement_held & CHUM_MOVEMENT_LEFT) != 0);
        vertical =
            ((game->movement_held & CHUM_MOVEMENT_DOWN) != 0) -
            ((game->movement_held & CHUM_MOVEMENT_UP) != 0);
    }
    if (dx) *dx = horizontal;
    if (dy) *dy = vertical;
}

bool game_set_movement_input(
    game_state *game, int dx, int dy, bool held)
{
    int bit;
    int intent_x;
    int intent_y;
    bool live_encounter;
    if (!game || absolute_int(dx) + absolute_int(dy) != 1)
        return false;
    bit = movement_bit(dx, dy);
    if (held)
        game->movement_held |= bit;
    else
        game->movement_held &= ~bit;
    game->movement_held &= CHUM_MOVEMENT_MASK;
    live_encounter =
        game->mode == GAME_MODE_ENCOUNTER &&
        !game->combat_paused &&
        game->standard_aim_actor < 0 &&
        game->action_points > 0;
    if (game->mode != GAME_MODE_WORLD && !live_encounter) {
        if (held) game->movement_held &= ~bit;
        return !held;
    }
    if (held)
        face_movement(game, dx, dy);
    else {
        movement_intent(game, &intent_x, &intent_y);
        if (intent_x != 0 || intent_y != 0)
            face_movement(game, intent_x, intent_y);
    }
    return true;
}

typedef bool (*movement_box_open_fn)(
    const game_state *game, int actor_index, chum_collision_box box);

static bool world_movement_box_open(
    const game_state *game, int actor_index, chum_collision_box box)
{
    (void)actor_index;
    return world_box_open(game, box);
}

static bool movement_position_open(
    const game_state *game, int actor_index,
    int position_x, int position_y,
    movement_box_open_fn box_open)
{
    if (!box_open ||
        !box_open(game, actor_index,
                  actor_collision_box(position_x, position_y)))
        return false;
    /* The footprint sits below the actor's anchor, so a clear footprint
       alone could let the anchor cell (the durable player_x/player_y)
       slide into a north wall, which the save codec rightly rejects. */
    return box_open != world_movement_box_open ||
           tile_walkable(game, world_cell_for_position(position_x),
                         world_cell_for_position(position_y));
}

static bool movement_corner_nudge(
    const game_state *game, int actor_index,
    int direction_x, int direction_y, int speed,
    int *position_x, int *position_y,
    movement_box_open_fn box_open)
{
    chum_collision_box current;
    chum_collision_box proposed;
    chum_collision_box first_probe;
    chum_collision_box second_probe;
    int next_x;
    int next_y;
    bool first_blocked;
    bool second_blocked;
    if (!game || !position_x || !position_y || !box_open || speed <= 0 ||
        absolute_int(direction_x) + absolute_int(direction_y) != 1)
        return false;
    current = actor_collision_box(*position_x, *position_y);
    proposed = actor_collision_box(
        *position_x + direction_x * speed,
        *position_y + direction_y * speed);
    if (direction_x != 0) {
        int quarter = (current.bottom - current.top) / 4;
        first_probe = (chum_collision_box){
            direction_x > 0 ? current.right : proposed.left,
            proposed.top,
            direction_x > 0 ? proposed.right : current.left,
            proposed.top + quarter
        };
        second_probe = (chum_collision_box){
            first_probe.left,
            proposed.bottom - quarter,
            first_probe.right,
            proposed.bottom
        };
    } else {
        int quarter = (current.right - current.left) / 4;
        first_probe = (chum_collision_box){
            proposed.left,
            direction_y > 0 ? current.bottom : proposed.top,
            proposed.left + quarter,
            direction_y > 0 ? proposed.bottom : current.top
        };
        second_probe = (chum_collision_box){
            proposed.right - quarter,
            first_probe.top,
            proposed.right,
            first_probe.bottom
        };
    }
    first_blocked = !box_open(game, actor_index, first_probe);
    second_blocked = !box_open(game, actor_index, second_probe);
    if (first_blocked == second_blocked) return false;
    next_x = *position_x;
    next_y = *position_y;
    if (direction_x != 0)
        next_y += first_blocked ? speed : -speed;
    else
        next_x += first_blocked ? speed : -speed;
    if (!movement_position_open(
            game, actor_index, next_x, next_y, box_open))
        return false;
    *position_x = next_x;
    *position_y = next_y;
    return true;
}

static bool resolve_movement_axis(
    const game_state *game, int actor_index,
    int direction_x, int direction_y, int speed,
    bool allow_corner_nudge,
    int *position_x, int *position_y,
    movement_box_open_fn box_open)
{
    int next_x;
    int next_y;
    int half_speed;
    if (!game || !position_x || !position_y || !box_open || speed <= 0 ||
        absolute_int(direction_x) + absolute_int(direction_y) != 1)
        return false;
    next_x = *position_x + direction_x * speed;
    next_y = *position_y + direction_y * speed;
    if (movement_position_open(
            game, actor_index, next_x, next_y, box_open)) {
        *position_x = next_x;
        *position_y = next_y;
        return true;
    }
    half_speed = speed / 2;
    next_x = *position_x + direction_x * half_speed;
    next_y = *position_y + direction_y * half_speed;
    if (half_speed > 0 && movement_position_open(
            game, actor_index, next_x, next_y, box_open)) {
        *position_x = next_x;
        *position_y = next_y;
        return true;
    }
    return allow_corner_nudge && movement_corner_nudge(
        game, actor_index, direction_x, direction_y, speed,
        position_x, position_y, box_open);
}

void update_world_movement(game_state *game)
{
    int intent_x;
    int intent_y;
    int speed;
    int position_x;
    int position_y;
    int candidate_x;
    int candidate_y;
    int next_x;
    int next_y;
    int offset_x;
    int offset_y;
    if (!game || game->mode != GAME_MODE_WORLD) return;
    movement_intent(game, &intent_x, &intent_y);
    if (intent_x == 0 && intent_y == 0) return;
    speed = intent_x != 0 && intent_y != 0 ?
            CHUM_WORLD_DIAGONAL_SPEED : CHUM_WORLD_MOVE_SPEED;
    position_x = game_player_world_position_x(game);
    position_y = game_player_world_position_y(game);
    candidate_x = position_x;
    candidate_y = position_y;
    if (intent_x != 0)
        (void)resolve_movement_axis(
            game, -1, intent_x, 0, speed,
            intent_y == 0, &candidate_x, &candidate_y,
            world_movement_box_open);
    if (intent_y != 0)
        (void)resolve_movement_axis(
            game, -1, 0, intent_y, speed,
            intent_x == 0, &candidate_x, &candidate_y,
            world_movement_box_open);
    if (candidate_x == position_x && candidate_y == position_y)
        return;
    next_x = world_cell_for_position(candidate_x);
    next_y = world_cell_for_position(candidate_y);
    offset_x =
        candidate_x -
        next_x * CHUM_WORLD_POSITION_SCALE -
        CHUM_WORLD_POSITION_SCALE / 2;
    offset_y =
        candidate_y -
        next_y * CHUM_WORLD_POSITION_SCALE -
        CHUM_WORLD_POSITION_SCALE / 2;
    if (next_x != game->player_x || next_y != game->player_y) {
        (void)enter_world_cell(
            game, next_x, next_y, offset_x, offset_y, 2u);
        return;
    }
    game->player_offset_x = offset_x;
    game->player_offset_y = offset_y;
    game->walk_ticks = 2u;
}

static bool encounter_box_open(
    const game_state *game, int crew_index,
    chum_collision_box box)
{
    int first_x = world_cell_for_position(box.left);
    int last_x = world_cell_for_position(box.right - 1);
    int first_y = world_cell_for_position(box.top);
    int last_y = world_cell_for_position(box.bottom - 1);
    int index;
    int x;
    int y;
    (void)crew_index;
    if (!game || box.left >= box.right || box.top >= box.bottom)
        return false;
    for (y = first_y; y <= last_y; ++y)
        for (x = first_x; x <= last_x; ++x)
            if (!battle_tile_open(game, x, y))
                return false;
    for (index = 0; index < game->enemy_count; ++index) {
        chum_collision_box enemy_box;
        if (!enemy_active(&game->enemies[index])) continue;
        enemy_box = actor_collision_box(
            game_enemy_encounter_position_x(game, index),
            game_enemy_encounter_position_y(game, index));
        if (collision_boxes_intersect(box, enemy_box))
            return false;
    }
    return true;
}

bool encounter_footprint_open(
    const game_state *game, int crew_index,
    int position_x, int position_y)
{
    return encounter_box_open(
        game, crew_index,
        actor_collision_box(position_x, position_y));
}

static bool encounter_movement_box_open(
    const game_state *game, int crew_index, chum_collision_box box)
{
    return encounter_box_open(game, crew_index, box);
}

void update_encounter_movement(game_state *game)
{
    chum_crew_member *actor;
    int intent_x;
    int intent_y;
    int speed;
    int position_x;
    int position_y;
    int candidate_x;
    int candidate_y;
    int next_x;
    int next_y;
    int offset_x;
    int offset_y;
    int previous_x;
    int previous_y;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        game->combat_paused || game->standard_aim_actor >= 0 ||
        game->action_points <= 0 ||
        game->active_crew < 0 ||
        game->active_crew >= CHUM_CREW_COUNT)
        return;
    actor = &game->crew[game->active_crew];
    if (!member_conscious(actor)) return;
    movement_intent(game, &intent_x, &intent_y);
    if (intent_x == 0 && intent_y == 0) return;
    speed = intent_x != 0 && intent_y != 0 ?
            CHUM_WORLD_DIAGONAL_SPEED : CHUM_WORLD_MOVE_SPEED;
    position_x =
        game_crew_encounter_position_x(game, game->active_crew);
    position_y =
        game_crew_encounter_position_y(game, game->active_crew);
    candidate_x = position_x;
    candidate_y = position_y;
    if (intent_x != 0)
        (void)resolve_movement_axis(
            game, game->active_crew, intent_x, 0, speed,
            intent_y == 0, &candidate_x, &candidate_y,
            encounter_movement_box_open);
    if (intent_y != 0)
        (void)resolve_movement_axis(
            game, game->active_crew, 0, intent_y, speed,
            intent_x == 0, &candidate_x, &candidate_y,
            encounter_movement_box_open);
    if (candidate_x == position_x && candidate_y == position_y)
        return;
    next_x = world_cell_for_position(candidate_x);
    next_y = world_cell_for_position(candidate_y);
    offset_x =
        candidate_x -
        next_x * CHUM_WORLD_POSITION_SCALE -
        CHUM_WORLD_POSITION_SCALE / 2;
    offset_y =
        candidate_y -
        next_y * CHUM_WORLD_POSITION_SCALE -
        CHUM_WORLD_POSITION_SCALE / 2;
    previous_x = actor->battle_x;
    previous_y = actor->battle_y;
    if ((next_x != previous_x || next_y != previous_y)) {
        int yielding_crew = battle_crew_at(
            game, next_x, next_y, game->active_crew);
        if (yielding_crew >= 0)
            set_crew_encounter_cell(
                game, yielding_crew,
                previous_x, previous_y, true);
    }
    actor->battle_x = next_x;
    actor->battle_y = next_y;
    game->encounter_crew_offset_x[game->active_crew] = offset_x;
    game->encounter_crew_offset_y[game->active_crew] = offset_y;
    sync_player_to_active_encounter(game);
    game->walk_ticks = 2u;
    if (next_x == previous_x && next_y == previous_y)
        return;
    game->cover = battle_cover_at(game, next_x, next_y) ? 1 : 0;
    facility_add_noise(game, game->stealth_mode ? 1 : 2);
    if (encounter_retreat_cell(game, next_x, next_y)) {
        (void)escape_encounter(game);
        return;
    }
    if (battle_tile(game, next_x, next_y) == 'h') {
        int next;
        actor->hp = maximum_int(0, actor->hp - 8);
        actor->status = CHUM_STATUS_BURNING;
        game->flash_ticks = 6;
        facility_add_noise(game, 4);
        if (actor->hp == 0) {
            actor->runner_state = CHUM_RUNNER_INCAPACITATED;
            actor->sustained_spell = -1;
            actor->magic_barrier = 0;
            next = next_living_crew(game, game->active_crew);
            if (next >= 0) game->active_crew = next;
            if (!crew_alive(game)) {
                restore_crew_after_failure(game);
                return;
            }
            sync_player_to_active_encounter(game);
        }
        set_message(
            game,
            "Electrified floodwater deals 8 damage and ignites the runner.");
    } else {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s advances through %s%s.",
            game_crew_member_name(game, game->active_crew),
            current_area(game)->name,
            game->cover ? " under cover" : "");
    }
    spend_action_points(game, 1);
}

game_event game_move(game_state *game, int dx, int dy)
{
    int next_x;
    int next_y;
    if (!game || absolute_int(dx) + absolute_int(dy) != 1)
        return GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_NEW_GAME)
        return game->onboarding_page == 0 ?
               game_new_game_select(game, dx != 0 ? dx : dy) :
               GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_CHARACTER) {
        if (dx != 0) {
            game->character_crew =
                (game->character_crew + dx + CHUM_CREW_COUNT) %
                CHUM_CREW_COUNT;
            if (member_conscious(&game->crew[game->character_crew])) {
                game->active_crew = game->character_crew;
                (void)snprintf(game->message, sizeof game->message,
                               "%s is now the active field leader.",
                               game_crew_member_name(
                                   game, game->character_crew));
            } else {
                (void)snprintf(
                    game->message, sizeof game->message,
                    "%s can be inspected but is unavailable for field lead.",
                    game_crew_member_name(game, game->character_crew));
            }
        } else {
            int section_size =
                character_section_size(game->character_section);
            if (section_size <= 0) return GAME_EVENT_NONE;
            game->character_cursor =
                (game->character_cursor + dy + section_size) %
                section_size;
        }
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_INVENTORY ||
        game->mode == GAME_MODE_VENDOR ||
        game->mode == GAME_MODE_SERVICES)
        return game_economy_move(game, dx, dy);
    if (game->mode == GAME_MODE_TERMINAL)
        return game_terminal_move(game, dx, dy);
    if (game->mode == GAME_MODE_ENCOUNTER)
        return move_tactical(game, dx, dy);
    if (game->mode == GAME_MODE_MATRIX)
        return move_matrix(game, dx, dy);
    if (game->mode == GAME_MODE_JOURNAL)
        return dy != 0 ? game_journal_move(game, dy) : GAME_EVENT_NONE;
    if (game->mode != GAME_MODE_WORLD) return GAME_EVENT_NONE;
    face_movement(game, dx, dy);
    snap_player_position(game);
    next_x = game->player_x + dx;
    next_y = game->player_y + dy;
    if (!tile_walkable(game, next_x, next_y)) {
        if (world_tile(game, next_x, next_y) == 'D')
            set_message(game,
                        "The restricted door needs the matrix objective unlocked.");
        else
            set_message(game, "That route is blocked by authored collision data.");
        return GAME_EVENT_NONE;
    }
    return enter_world_cell(game, next_x, next_y, 0, 0, 12u);
}

bool encounter_retreat_cell(
    const game_state *game, int x, int y)
{
    const chum_area_action *action;
    char tile;
    if (!game) return false;
    action = area_action_at(
        current_area(game), x, y, CHUM_AREA_TRIGGER_STEP);
    if (action && action->effect == CHUM_AREA_EFFECT_TRAVEL)
        return true;
    tile = world_tile(game, x, y);
    return tile == '<' || tile == '>';
}

static game_event move_tactical(game_state *game, int dx, int dy)
{
    chum_crew_member *actor;
    int yielding_crew;
    int next_x;
    int next_y;
    if (game->active_crew < 0 || game->active_crew >= CHUM_CREW_COUNT ||
        game->action_points <= 0)
        return GAME_EVENT_NONE;
    if (game->standard_aim_actor >= 0) {
        set_message(game,
                    "Fire targeting active. Enter/Z confirms; Escape cancels.");
        return GAME_EVENT_NONE;
    }
    actor = &game->crew[game->active_crew];
    next_x = actor->battle_x + dx;
    next_y = actor->battle_y + dy;
    if (!battle_tile_open(game, next_x, next_y) ||
        battle_enemy_occupied(game, next_x, next_y, -1)) {
        set_message(
            game, battle_tile(game, next_x, next_y) == 'd' ?
            "The security door is closed. Interact from an adjacent cell." :
            "Tactical movement blocked by terrain or an occupied cell.");
        return GAME_EVENT_NONE;
    }
    yielding_crew = battle_crew_at(
        game, next_x, next_y, game->active_crew);
    if (yielding_crew >= 0)
        set_crew_encounter_cell(
            game, yielding_crew,
            actor->battle_x, actor->battle_y, true);
    clear_standard_attack(game);
    set_crew_encounter_cell(
        game, game->active_crew, next_x, next_y, true);
    if (encounter_retreat_cell(game, next_x, next_y))
        return escape_encounter(game);
    game->cover = battle_cover_at(game, next_x, next_y) ? 1 : 0;
    facility_add_noise(game, game->stealth_mode ? 1 : 2);
    if (battle_tile(game, next_x, next_y) == 'h') {
        int next;
        actor->hp = maximum_int(0, actor->hp - 8);
        actor->status = CHUM_STATUS_BURNING;
        facility_add_noise(game, 4);
        if (actor->hp == 0) {
            actor->runner_state = CHUM_RUNNER_INCAPACITATED;
            actor->sustained_spell = -1;
            actor->magic_barrier = 0;
            next = next_living_crew(game, game->active_crew);
            if (next >= 0) game->active_crew = next;
            if (!crew_alive(game)) {
                restore_crew_after_failure(game);
                return GAME_EVENT_HIT;
            }
        }
        set_message(
            game,
            "Live conduit hazard deals 8 damage and ignites the runner.");
        spend_action_points(game, 1);
        return GAME_EVENT_HIT;
    }
    (void)snprintf(game->message, sizeof game->message,
                   "%s moves to %d,%d%s.",
                   game_crew_member_name(game, game->active_crew),
                   next_x, next_y, game->cover ? " in cover" : "");
    spend_action_points(game, 1);
    return GAME_EVENT_CONFIRM;
}

game_event rest_at_safehouse(game_state *game)
{
    const int cost = CHUM_RECOVERY_REST_COST;
    int index;
    bool needs_recovery = false;
    if (!game ||
        (game->mode != GAME_MODE_WORLD &&
         game->mode != GAME_MODE_SERVICES) ||
        !game_service_available(game, CHUM_SERVICE_REST))
        return GAME_EVENT_NONE;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (member_on_active_roster(&game->crew[index]) &&
            (game->crew[index].hp < game->crew[index].max_hp ||
            game->crew[index].edge < game->crew[index].max_edge ||
            game->crew[index].stun > 0 ||
            game->crew[index].sustained_spell >= 0 ||
            game->crew[index].runner_state != CHUM_RUNNER_ACTIVE))
            needs_recovery = true;
    if (!needs_recovery) {
        set_message(game, "The crew is already rested and field-ready.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Safehouse recovery needs 20 credits for supplies.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    game_advance_campaign_time(game, CHUM_RECOVERY_REST_HOURS);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        if (!member_on_active_roster(member)) continue;
        member->hp = minimum_int(
            member->max_hp, member->hp + maximum_int(20, member->max_hp / 2));
        member->stun = member->runner_state == CHUM_RUNNER_ACTIVE ?
                       0 :
                       maximum_int(
                           0, member->stun -
                              maximum_int(4, member->max_stun / 2));
        member->edge = minimum_int(member->max_edge, member->edge + 1);
        member->status = CHUM_STATUS_CLEAR;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        if (member->runner_state == CHUM_RUNNER_INCAPACITATED) {
            member->runner_state = CHUM_RUNNER_RECOVERING;
            member->recovery_runs = 1;
        } else if (member->runner_state == CHUM_RUNNER_RECOVERING) {
            if (member->recovery_runs > 0) member->recovery_runs--;
            if (member->recovery_runs == 0)
                member->runner_state = CHUM_RUNNER_ACTIVE;
        }
    }
    set_message(game,
                "Safehouse rest costs 20 credits; HP, Stun, and recovery advance.");
    return GAME_EVENT_CONFIRM;
}
