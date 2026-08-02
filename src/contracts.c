#include "game.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#define CHUM_REPUTATION_MIN (-10)
#define CHUM_REPUTATION_MAX 10
#define CHUM_CAMPAIGN_HOUR_MAX 999999

static int contract_minimum(int left, int right)
{
    return left < right ? left : right;
}

static int contract_maximum(int left, int right)
{
    return left > right ? left : right;
}

static int contract_clamp(int value, int minimum, int maximum)
{
    return contract_minimum(maximum, contract_maximum(minimum, value));
}

static int contract_absolute(int value)
{
    return value < 0 ? -value : value;
}

static uint32_t contract_bit(int index)
{
    return index >= 0 && index < 32 ?
           UINT32_C(1) << (unsigned int)index : 0u;
}

int game_contract_template_index(const chum_contract *contract)
{
    int variant;
    int index;
    const chum_run_template *template;
    if (!contract || contract->source != CHUM_CONTRACT_GENERATED ||
        contract->seed == 0u || contract->family < CHUM_RUN_BODYGUARD ||
        contract->family > CHUM_RUN_EXTRACTION)
        return -1;
    variant =
        (int)((contract->seed / (uint32_t)CHUM_RUN_FAMILY_COUNT) %
              (uint32_t)CHUM_RUN_TEMPLATE_VARIANTS);
    index = (int)contract->family * CHUM_RUN_TEMPLATE_VARIANTS + variant;
    template = game_content_run_template(index);
    return template && template->family_id == (int)contract->family ?
           index : -1;
}

const chum_run_template *game_contract_template(
    const chum_contract *contract)
{
    int index = game_contract_template_index(contract);
    return index >= 0 ? game_content_run_template(index) : NULL;
}

static void contract_message(game_state *game, const char *message)
{
    if (!game) return;
    (void)snprintf(game->message, sizeof game->message, "%s",
                   message ? message : "");
}

static uint32_t contract_random(uint32_t *state)
{
    uint32_t value;
    if (!state) return 0u;
    value = *state ? *state : UINT32_C(0x6d2b79f5);
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static bool contract_transition(chum_contract *contract,
                                chum_contract_state next)
{
    bool legal = false;
    if (!contract || next < CHUM_CONTRACT_EMPTY ||
        next > CHUM_CONTRACT_SETTLED)
        return false;
    switch (contract->state) {
    case CHUM_CONTRACT_EMPTY:
        legal = next == CHUM_CONTRACT_NEGOTIATION;
        break;
    case CHUM_CONTRACT_NEGOTIATION:
        legal = next == CHUM_CONTRACT_ACCEPTED ||
                next == CHUM_CONTRACT_FAILURE;
        break;
    case CHUM_CONTRACT_ACCEPTED:
        legal = next == CHUM_CONTRACT_ACTIVE ||
                next == CHUM_CONTRACT_EXPIRED;
        break;
    case CHUM_CONTRACT_ACTIVE:
        legal = next == CHUM_CONTRACT_SUCCESS ||
                next == CHUM_CONTRACT_PARTIAL ||
                next == CHUM_CONTRACT_FAILURE ||
                next == CHUM_CONTRACT_EXPIRED;
        break;
    case CHUM_CONTRACT_SUCCESS:
    case CHUM_CONTRACT_PARTIAL:
    case CHUM_CONTRACT_FAILURE:
    case CHUM_CONTRACT_EXPIRED:
        legal = next == CHUM_CONTRACT_SETTLED;
        break;
    case CHUM_CONTRACT_SETTLED:
        legal = false;
        break;
    }
    if (legal) contract->state = next;
    return legal;
}

static bool contract_outcome_supported(const chum_contract *contract,
                                       chum_contract_outcome outcome)
{
    const chum_run_family *family;
    if (!contract || outcome < CHUM_OUTCOME_NONE ||
        outcome > CHUM_OUTCOME_ALTERNATE)
        return false;
    family = game_content_run_family((int)contract->family);
    if (!family) return false;
    if (outcome == CHUM_OUTCOME_QUIET) return family->quiet_outcome;
    if (outcome == CHUM_OUTCOME_ALTERNATE)
        return family->alternate_outcome;
    return true;
}

uint32_t game_contract_optional_mask(const chum_contract *contract)
{
    const chum_run_family *family;
    if (!contract || contract->source != CHUM_CONTRACT_GENERATED)
        return 0u;
    family = game_content_run_family((int)contract->family);
    return family ? family->optional_objective_mask : 0u;
}

static bool contract_objective_order_valid(
    const chum_contract *contract, uint32_t completed)
{
    uint32_t allowed;
    uint32_t required_before_extraction;
    if (!contract) return false;
    allowed = contract->objective_mask |
              game_contract_optional_mask(contract);
    if ((completed & ~allowed) != 0u)
        return false;
    if ((contract->objective_mask & CHUM_OBJECTIVE_ARRIVE) != 0u &&
        (completed & CHUM_OBJECTIVE_ARRIVE) == 0u &&
        (completed & ~((uint32_t)CHUM_OBJECTIVE_ARRIVE)) != 0u)
        return false;
    if ((completed & CHUM_OBJECTIVE_EXTRACT) == 0u)
        return true;
    required_before_extraction =
        contract->objective_mask &
        ~((uint32_t)CHUM_OBJECTIVE_EXTRACT);
    return (completed & required_before_extraction) ==
           required_before_extraction;
}

static uint32_t contract_normalized_completed_mask(
    const chum_contract *contract)
{
    uint32_t completed;
    uint32_t required_before_extraction;
    if (!contract) return 0u;
    completed = contract->completed_mask &
        (contract->objective_mask |
         game_contract_optional_mask(contract));
    if ((contract->objective_mask & CHUM_OBJECTIVE_ARRIVE) != 0u &&
        (completed & CHUM_OBJECTIVE_ARRIVE) == 0u)
        completed = 0u;
    required_before_extraction =
        contract->objective_mask &
        ~((uint32_t)CHUM_OBJECTIVE_EXTRACT);
    if ((completed & CHUM_OBJECTIVE_EXTRACT) != 0u &&
        (completed & required_before_extraction) !=
            required_before_extraction)
        completed &= ~((uint32_t)CHUM_OBJECTIVE_EXTRACT);
    return completed;
}

bool game_contract_required_complete(const chum_contract *contract)
{
    return contract && contract->objective_mask != 0u &&
           contract_objective_order_valid(
               contract, contract->completed_mask) &&
           (contract->completed_mask & contract->objective_mask) ==
               contract->objective_mask;
}

bool game_contract_optional_complete(const chum_contract *contract)
{
    uint32_t optional = game_contract_optional_mask(contract);
    return optional != 0u &&
           contract_objective_order_valid(
               contract, contract->completed_mask) &&
           (contract->completed_mask & optional) == optional;
}

static bool contract_record_objective(chum_contract *contract,
                                      uint32_t objective,
                                      chum_contract_outcome outcome)
{
    uint32_t allowed;
    uint32_t candidate;
    uint32_t normalized;
    if (!contract) return false;
    allowed = contract->objective_mask |
              game_contract_optional_mask(contract);
    if (contract->state != CHUM_CONTRACT_ACTIVE ||
        objective == 0u ||
        (objective & ~allowed) != 0u ||
        !contract_outcome_supported(contract, outcome))
        return false;
    normalized = contract_normalized_completed_mask(contract);
    candidate = normalized | objective;
    if (!contract_objective_order_valid(contract, candidate))
        return false;
    contract->completed_mask = candidate;
    if (outcome != CHUM_OUTCOME_NONE) {
        if (contract->outcome == CHUM_OUTCOME_NONE ||
            outcome == CHUM_OUTCOME_COLLATERAL)
            contract->outcome = outcome;
    }
    return true;
}

static bool contract_record_valid(const chum_contract *contract)
{
    const chum_run_family *family;
    uint32_t allowed;
    if (!contract || contract->state < CHUM_CONTRACT_EMPTY ||
        contract->state > CHUM_CONTRACT_SETTLED)
        return false;
    if (contract->state == CHUM_CONTRACT_EMPTY) return true;
    family = game_content_run_family((int)contract->family);
    allowed = contract->objective_mask |
              game_contract_optional_mask(contract);
    return contract->source >= CHUM_CONTRACT_STORY &&
           contract->source <= CHUM_CONTRACT_GENERATED &&
           contract->uid != 0u && contract->seed != 0u && family &&
           game_content_contact(contract->employer_contact_id) &&
           game_content_contact(contract->target_contact_id) &&
           game_content_faction(contract->employer_faction_id) &&
           game_content_faction(contract->opposition_faction_id) &&
           game_content_area(contract->target_area) &&
           contract->opposition >= 1 && contract->opposition <= 5 &&
           contract->risk >= 1 && contract->risk <= 10 &&
           contract->deadline >= 0 &&
           contract->base_reward >= 1 && contract->base_reward <= 9999 &&
           contract->offered_reward >= 1 &&
           contract->offered_reward <= 9999 &&
           contract->settled_reward >= 0 &&
           contract->settled_reward <= 9999 &&
           contract->objective_mask == family->objective_mask &&
           (contract->completed_mask & ~allowed) == 0u &&
           contract_outcome_supported(contract, contract->outcome);
}

static bool story_contract_matches_mission(
    const chum_contract *contract, int mission_id)
{
    return contract && mission_id >= 0 &&
           mission_id < CHUM_MISSION_COUNT &&
           contract->source == CHUM_CONTRACT_STORY &&
           contract->seed ==
               (UINT32_C(0x53544f52) ^ (uint32_t)(mission_id + 1));
}

bool game_contract_valid(const chum_contract *contract)
{
    return contract_record_valid(contract);
}

static bool area_supports_objectives(
    int area_id, uint32_t objective_mask)
{
    const chum_area *area = game_content_area(area_id);
    bool has_job = false;
    bool has_terminal = false;
    bool has_exit = false;
    int row;
    if (!area || area->kind != CHUM_AREA_EXTERIOR) return false;
    for (row = 0; row < GAME_WORLD_ROWS; ++row) {
        const char *tiles = area->world[row];
        if (!tiles) return false;
        has_job |= strchr(tiles, 'J') != NULL;
        has_terminal |= strchr(tiles, 'T') != NULL;
        has_exit |= strchr(tiles, 'E') != NULL ||
                    strchr(tiles, '<') != NULL ||
                    strchr(tiles, '>') != NULL;
    }
    if ((objective_mask & CHUM_OBJECTIVE_MATRIX) != 0u &&
        !has_terminal)
        return false;
    if ((objective_mask &
         (CHUM_OBJECTIVE_COMBAT | CHUM_OBJECTIVE_PACKAGE |
          CHUM_OBJECTIVE_PROTECT)) != 0u && !has_job)
        return false;
    if ((objective_mask & CHUM_OBJECTIVE_EXTRACT) != 0u && !has_exit)
        return false;
    return true;
}

static int known_area_count(
    const game_state *game, uint32_t objective_mask)
{
    int area;
    int count = 0;
    if (!game) return 0;
    for (area = 0; area < CHUM_DISTRICT_COUNT; ++area)
        if ((game->map_mask & contract_bit(area)) != 0u &&
            area_supports_objectives(area, objective_mask))
            count++;
    return count;
}

static int known_area_at(
    const game_state *game, uint32_t objective_mask, int ordinal)
{
    int area;
    if (!game || ordinal < 0) return -1;
    for (area = 0; area < CHUM_DISTRICT_COUNT; ++area) {
        if ((game->map_mask & contract_bit(area)) == 0u ||
            !area_supports_objectives(area, objective_mask))
            continue;
        if (ordinal-- == 0) return area;
    }
    return -1;
}

static int contact_in_area(int area_id, uint32_t selector)
{
    int contact;
    int count = 0;
    for (contact = 0; contact < CHUM_CONTACT_COUNT; ++contact) {
        const chum_contact *record = game_content_contact(contact);
        if (record && record->area_id == area_id) count++;
    }
    if (count == 0)
        return (int)(selector % (uint32_t)CHUM_CONTACT_COUNT);
    selector %= (uint32_t)count;
    for (contact = 0; contact < CHUM_CONTACT_COUNT; ++contact) {
        const chum_contact *record = game_content_contact(contact);
        if (!record || record->area_id != area_id) continue;
        if (selector-- == 0u) return contact;
    }
    return 0;
}

static void history_push(game_state *game, const chum_contract *contract)
{
    if (!game || !contract) return;
    if (game->contract_history_count < CHUM_CONTRACT_HISTORY_COUNT) {
        game->contract_history[game->contract_history_count++] = *contract;
        return;
    }
    (void)memmove(
        &game->contract_history[0], &game->contract_history[1],
        (size_t)(CHUM_CONTRACT_HISTORY_COUNT - 1) *
            sizeof game->contract_history[0]);
    game->contract_history[CHUM_CONTRACT_HISTORY_COUNT - 1] = *contract;
}

static void apply_generated_contract_loyalty(
    game_state *game, const chum_contract *contract,
    chum_contract_state resolution)
{
    chum_loyalty_event event;
    int index;
    if (!game || !contract ||
        contract->source != CHUM_CONTRACT_GENERATED)
        return;
    if (resolution == CHUM_CONTRACT_SUCCESS)
        event = CHUM_LOYALTY_MISSION_SUCCESS;
    else if (resolution == CHUM_CONTRACT_PARTIAL)
        event = CHUM_LOYALTY_MISSION_PARTIAL;
    else if (resolution == CHUM_CONTRACT_FAILURE)
        event = CHUM_LOYALTY_MISSION_FAILURE;
    else
        event = CHUM_LOYALTY_ABANDONMENT;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (game->crew[index].runner_state == CHUM_RUNNER_ACTIVE ||
            game->crew[index].runner_state == CHUM_RUNNER_RECOVERING ||
            game->crew[index].runner_state == CHUM_RUNNER_INCAPACITATED)
            (void)game_loyalty_change(game, index, event, 0);
}

static int settle_contract(game_state *game, chum_contract *contract)
{
    chum_runner_payroll payroll = {0};
    const chum_run_template *template =
        game_contract_template(contract);
    chum_contract_state resolution;
    int employer_delta = 0;
    int contact_delta = 0;
    int global_delta = 0;
    int reward = 0;
    if (!game || !contract ||
        (contract->state != CHUM_CONTRACT_SUCCESS &&
         contract->state != CHUM_CONTRACT_PARTIAL &&
         contract->state != CHUM_CONTRACT_FAILURE &&
         contract->state != CHUM_CONTRACT_EXPIRED))
        return -1;
    resolution = contract->state;
    if (resolution == CHUM_CONTRACT_SUCCESS) {
        reward = contract->offered_reward;
        employer_delta = 2;
        contact_delta = 2;
        global_delta = 1;
    } else if (resolution == CHUM_CONTRACT_PARTIAL) {
        reward = contract->offered_reward / 2;
        contact_delta = -1;
    } else {
        employer_delta = -2;
        contact_delta = -2;
        global_delta = -1;
    }
    if (contract->outcome == CHUM_OUTCOME_QUIET) {
        reward += contract_maximum(
            1,
            template ?
                reward * template->quiet_bonus_percent / 100 :
                reward / 10);
        employer_delta++;
    } else if (contract->outcome == CHUM_OUTCOME_COLLATERAL) {
        reward = template ?
            reward * template->collateral_pay_percent / 100 :
            reward / 2;
        employer_delta -= 2;
        contact_delta--;
    } else if (contract->outcome == CHUM_OUTCOME_ALTERNATE) {
        reward = reward * 85 / 100;
        if (contract->opposition_faction_id !=
            contract->employer_faction_id) {
            int *opposition =
                &game->faction_reputation[contract->opposition_faction_id];
            *opposition = contract_clamp(
                *opposition + 1, CHUM_REPUTATION_MIN, CHUM_REPUTATION_MAX);
        }
    } else if (contract->outcome == CHUM_OUTCOME_LOUD &&
               contract->opposition_faction_id !=
                   contract->employer_faction_id) {
        int *opposition =
            &game->faction_reputation[contract->opposition_faction_id];
        *opposition = contract_clamp(
            *opposition - 1, CHUM_REPUTATION_MIN, CHUM_REPUTATION_MAX);
    }
    if (resolution == CHUM_CONTRACT_SUCCESS &&
        game_contract_optional_complete(contract)) {
        game->consequence_flags |=
            CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
        reward += contract_maximum(
            CHUM_OPTIONAL_OBJECTIVE_BONUS_MINIMUM,
            template ?
                contract->offered_reward *
                    template->optional_bonus_percent / 100 :
                contract->offered_reward /
                    CHUM_OPTIONAL_OBJECTIVE_BONUS_DIVISOR);
        contact_delta++;
    }
    reward = contract_clamp(reward, 0, 9999);
    game->credits = contract_clamp(game->credits + reward, 0, INT_MAX);
    if (!game_settle_runner_payroll(game, reward, &payroll))
        return -1;
    game->reputation = contract_maximum(0, game->reputation + global_delta);
    game->faction_reputation[contract->employer_faction_id] = contract_clamp(
        game->faction_reputation[contract->employer_faction_id] +
            employer_delta,
        CHUM_REPUTATION_MIN, CHUM_REPUTATION_MAX);
    game->contact_reputation[contract->employer_contact_id] = contract_clamp(
        game->contact_reputation[contract->employer_contact_id] +
            contact_delta,
        CHUM_REPUTATION_MIN, CHUM_REPUTATION_MAX);
    contract->settled_reward = reward;
    contract->settlement_code = (int)resolution;
    if (!contract_transition(contract, CHUM_CONTRACT_SETTLED)) return -1;
    apply_generated_contract_loyalty(game, contract, resolution);
    history_push(game, contract);
    return contract_maximum(
        0, reward - contract_minimum(reward, payroll.paid));
}

const char *game_contact_kind_name(chum_contact_kind kind)
{
    static const char *const names[] = {
        "BROKER", "EMPLOYER", "RUNNER", "SERVICE", "LEAD"
    };
    return kind >= CHUM_CONTACT_BROKER && kind <= CHUM_CONTACT_LEAD ?
           names[(int)kind] : "UNKNOWN";
}

const char *game_contact_role_name(chum_contact_role role)
{
    static const char *const names[] = {
        "BROKER", "EMPLOYER", "RUNNER", "TRANSPORT",
        "MEDICINE", "GEAR", "INFO"
    };
    return role >= CHUM_CONTACT_ROLE_BROKER &&
           role <= CHUM_CONTACT_ROLE_INFORMATION ?
           names[(int)role] : "UNKNOWN";
}

const char *game_contract_state_name(chum_contract_state state)
{
    static const char *const names[] = {
        "EMPTY", "NEGOTIATION", "ACCEPTED", "ACTIVE", "SUCCESS",
        "PARTIAL", "FAILURE", "EXPIRED", "SETTLED"
    };
    return state >= CHUM_CONTRACT_EMPTY && state <= CHUM_CONTRACT_SETTLED ?
           names[(int)state] : "INVALID";
}

const char *game_contract_outcome_name(chum_contract_outcome outcome)
{
    static const char *const names[] = {
        "PENDING", "QUIET", "LOUD", "COLLATERAL", "ALTERNATE"
    };
    return outcome >= CHUM_OUTCOME_NONE && outcome <= CHUM_OUTCOME_ALTERNATE ?
           names[(int)outcome] : "INVALID";
}

const char *game_goal_status_name(chum_goal_status status)
{
    static const char *const names[] = {
        "HIDDEN", "ACTIVE", "DONE", "FAILED"
    };
    return status >= CHUM_GOAL_HIDDEN && status <= CHUM_GOAL_FAILURE ?
           names[(int)status] : "INVALID";
}

const char *game_goal_trigger_name(chum_goal_trigger trigger)
{
    static const char *const names[] = {
        "BRIEFING", "ARRIVE", "COMBAT", "MATRIX",
        "PACKAGE", "PROTECT", "EXTRACT", "OPPORTUNITY"
    };
    return trigger >= CHUM_GOAL_TRIGGER_BRIEFING &&
           trigger < CHUM_GOAL_TRIGGER_COUNT ?
           names[(int)trigger] : "INVALID";
}

uint32_t game_goal_trigger_objective(chum_goal_trigger trigger)
{
    static const uint32_t objectives[CHUM_GOAL_TRIGGER_COUNT] = {
        0u,
        CHUM_OBJECTIVE_ARRIVE,
        CHUM_OBJECTIVE_COMBAT,
        CHUM_OBJECTIVE_MATRIX,
        CHUM_OBJECTIVE_PACKAGE,
        CHUM_OBJECTIVE_PROTECT,
        CHUM_OBJECTIVE_EXTRACT,
        CHUM_OBJECTIVE_OPPORTUNITY
    };
    return trigger >= CHUM_GOAL_TRIGGER_BRIEFING &&
           trigger < CHUM_GOAL_TRIGGER_COUNT ?
           objectives[(int)trigger] : 0u;
}

static int story_contract_mission_id(const chum_contract *contract)
{
    int mission_id;
    if (!contract || contract->source != CHUM_CONTRACT_STORY ||
        contract->state == CHUM_CONTRACT_EMPTY)
        return -1;
    for (mission_id = 0; mission_id < CHUM_MISSION_COUNT; ++mission_id)
        if (story_contract_matches_mission(contract, mission_id))
            return mission_id;
    return -1;
}

static bool contract_has_failed_goals(const chum_contract *contract)
{
    if (!contract) return false;
    if (contract->state == CHUM_CONTRACT_PARTIAL ||
        contract->state == CHUM_CONTRACT_FAILURE ||
        contract->state == CHUM_CONTRACT_EXPIRED)
        return true;
    return contract->state == CHUM_CONTRACT_SETTLED &&
           contract->settlement_code != (int)CHUM_CONTRACT_SUCCESS;
}

chum_goal_status game_story_goal_status(
    const game_state *game, int mission_id, int goal_index)
{
    const chum_mission *mission = game_content_mission(mission_id);
    const chum_mission_goal *goal;
    uint32_t mission_bit;
    uint32_t objective;
    bool matching_contract;
    if (!game || !mission || goal_index < 0 ||
        (size_t)goal_index >= mission->goal_count)
        return CHUM_GOAL_HIDDEN;
    goal = &mission->goals[goal_index];
    mission_bit = contract_bit(mission_id);
    if (goal->trigger == CHUM_GOAL_TRIGGER_BRIEFING) {
        if ((game->dialogue_flags & mission_bit) != 0u ||
            (game->mission_flags & mission_bit) != 0u)
            return CHUM_GOAL_SUCCESS;
        return game->mission_stage == mission_id ?
               CHUM_GOAL_STARTED : CHUM_GOAL_HIDDEN;
    }
    objective = game_goal_trigger_objective(goal->trigger);
    matching_contract = story_contract_matches_mission(
        &game->story_contract, mission_id);
    if ((game->mission_flags & mission_bit) != 0u)
        return CHUM_GOAL_SUCCESS;
    if (goal->reveal_after >= 0 &&
        game_story_goal_status(
            game, mission_id, goal->reveal_after) != CHUM_GOAL_SUCCESS)
        return matching_contract &&
               contract_has_failed_goals(&game->story_contract) ?
               CHUM_GOAL_FAILURE : CHUM_GOAL_HIDDEN;
    if (matching_contract &&
        (game->story_contract.completed_mask & objective) == objective)
        return CHUM_GOAL_SUCCESS;
    if (matching_contract &&
        contract_has_failed_goals(&game->story_contract))
        return CHUM_GOAL_FAILURE;
    return matching_contract &&
           game->story_contract.state == CHUM_CONTRACT_ACTIVE ?
           CHUM_GOAL_STARTED : CHUM_GOAL_HIDDEN;
}

static chum_goal_status generated_goal_status(
    const chum_contract *contract, chum_goal_trigger trigger)
{
    uint32_t objective = game_goal_trigger_objective(trigger);
    uint32_t required_before_extraction;
    bool finished;
    if (!contract || objective == 0u) return CHUM_GOAL_HIDDEN;
    finished = contract_has_failed_goals(contract) ||
               contract->state == CHUM_CONTRACT_SUCCESS ||
               (contract->state == CHUM_CONTRACT_SETTLED &&
                contract->settlement_code ==
                    (int)CHUM_CONTRACT_SUCCESS);
    if (trigger != CHUM_GOAL_TRIGGER_ARRIVE &&
        (contract->completed_mask & CHUM_OBJECTIVE_ARRIVE) == 0u)
        return finished ? CHUM_GOAL_FAILURE : CHUM_GOAL_HIDDEN;
    if (trigger == CHUM_GOAL_TRIGGER_EXTRACT) {
        required_before_extraction =
            contract->objective_mask &
            ~((uint32_t)CHUM_OBJECTIVE_EXTRACT);
        if ((contract->completed_mask & required_before_extraction) !=
            required_before_extraction)
            return finished ? CHUM_GOAL_FAILURE : CHUM_GOAL_HIDDEN;
    }
    if ((contract->completed_mask & objective) == objective)
        return CHUM_GOAL_SUCCESS;
    if (finished) return CHUM_GOAL_FAILURE;
    if (contract->state != CHUM_CONTRACT_ACCEPTED &&
        contract->state != CHUM_CONTRACT_ACTIVE)
        return CHUM_GOAL_HIDDEN;
    if (trigger == CHUM_GOAL_TRIGGER_ARRIVE)
        return CHUM_GOAL_STARTED;
    return CHUM_GOAL_STARTED;
}

int game_contract_goal_count(
    const game_state *game, const chum_contract *contract)
{
    int trigger;
    int count = 0;
    int mission_id;
    (void)game;
    if (!contract || contract->state == CHUM_CONTRACT_EMPTY) return 0;
    if (contract->source == CHUM_CONTRACT_STORY) {
        const chum_mission *mission;
        mission_id = story_contract_mission_id(contract);
        mission = game_content_mission(mission_id);
        return mission ? (int)mission->goal_count : 0;
    }
    for (trigger = (int)CHUM_GOAL_TRIGGER_ARRIVE;
         trigger < (int)CHUM_GOAL_TRIGGER_COUNT; ++trigger) {
        uint32_t objective = game_goal_trigger_objective(
            (chum_goal_trigger)trigger);
        if ((contract->objective_mask & objective) != 0u ||
            (game_contract_optional_mask(contract) & objective) != 0u)
            count++;
    }
    return count;
}

bool game_contract_goal_view(
    const game_state *game, const chum_contract *contract,
    int goal_index, chum_goal_view *view)
{
    const chum_run_family *family;
    int mission_id;
    int trigger;
    int ordinal = 0;
    if (!game || !contract || !view || goal_index < 0 ||
        contract->state == CHUM_CONTRACT_EMPTY)
        return false;
    (void)memset(view, 0, sizeof *view);
    if (contract->source == CHUM_CONTRACT_STORY) {
        const chum_mission *mission;
        const chum_mission_goal *goal;
        mission_id = story_contract_mission_id(contract);
        mission = game_content_mission(mission_id);
        if (!mission || (size_t)goal_index >= mission->goal_count)
            return false;
        goal = &mission->goals[goal_index];
        view->id = goal->id;
        view->text = goal->text;
        view->trigger = goal->trigger;
        view->status = game_story_goal_status(
            game, mission_id, goal_index);
        view->optional = false;
        return true;
    }
    family = game_content_run_family((int)contract->family);
    if (!family) return false;
    for (trigger = (int)CHUM_GOAL_TRIGGER_ARRIVE;
         trigger < (int)CHUM_GOAL_TRIGGER_COUNT; ++trigger) {
        chum_goal_trigger candidate = (chum_goal_trigger)trigger;
        uint32_t objective = game_goal_trigger_objective(candidate);
        bool optional =
            (game_contract_optional_mask(contract) & objective) != 0u;
        if ((contract->objective_mask & objective) == 0u && !optional)
            continue;
        if (ordinal++ != goal_index) continue;
        view->id = game_goal_trigger_name(candidate);
        view->text = family->goal_texts[trigger];
        view->trigger = candidate;
        view->status = generated_goal_status(contract, candidate);
        view->optional = optional;
        return view->text != NULL;
    }
    return false;
}

const char *game_run_approach_name(chum_run_approach approach)
{
    static const char *const names[] = {
        "DISCREET", "STANDARD", "CONTESTED"
    };
    return approach >= CHUM_RUN_APPROACH_DISCREET &&
           approach <= CHUM_RUN_APPROACH_CONTESTED ?
           names[(int)approach] : "INVALID";
}

bool game_contact_available(const game_state *game, int contact_id)
{
    const chum_contact *contact = game_content_contact(contact_id);
    if (!game || !contact ||
        (game->contact_mask & contract_bit(contact_id)) == 0u)
        return false;
    return game->faction_reputation[contact->faction_id] >=
               contact->minimum_reputation &&
           game->contact_reputation[contact_id] >=
               contact->minimum_reputation;
}

bool game_faction_hostile(const game_state *game, int faction_id)
{
    const chum_faction *faction = game_content_faction(faction_id);
    return game && faction &&
           game->faction_reputation[faction_id] <= faction->hostile_below;
}

bool game_contract_generate(game_state *game, uint32_t seed)
{
    chum_contract generated;
    const chum_run_family *family;
    const chum_run_template *template;
    const chum_contact *employer;
    const chum_faction *faction;
    int family_id;
    int eligible[CHUM_CONTACT_COUNT];
    int eligible_count = 0;
    int contact;
    int area_count;
    int distance;
    int pressure;
    uint32_t random_state = seed;
    if (!game || seed == 0u ||
        (game->generated_contract.state != CHUM_CONTRACT_EMPTY &&
         game->generated_contract.state != CHUM_CONTRACT_SETTLED))
        return false;
    (void)memset(&generated, 0, sizeof generated);
    family_id = (int)(seed % (uint32_t)CHUM_RUN_FAMILY_COUNT);
    family = game_content_run_family(family_id);
    generated.seed = seed;
    generated.source = CHUM_CONTRACT_GENERATED;
    generated.family = (chum_run_family_id)family_id;
    template = game_contract_template(&generated);
    if (!family || !template) return false;
    for (contact = 0; contact < CHUM_CONTACT_COUNT; ++contact) {
        const chum_contact *candidate = game_content_contact(contact);
        if (!candidate || !game_contact_available(game, contact) ||
            (candidate->kind != CHUM_CONTACT_BROKER &&
             candidate->kind != CHUM_CONTACT_EMPLOYER &&
             candidate->kind != CHUM_CONTACT_LEAD) ||
            (candidate->family_mask & contract_bit(family_id)) == 0u)
            continue;
        eligible[eligible_count++] = contact;
    }
    if (eligible_count == 0) return false;
    generated.employer_contact_id =
        eligible[(int)(contract_random(&random_state) %
                       (uint32_t)eligible_count)];
    employer = game_content_contact(generated.employer_contact_id);
    if (!employer) return false;
    generated.employer_faction_id = employer->faction_id;
    faction = game_content_faction(generated.employer_faction_id);
    area_count = known_area_count(game, family->objective_mask);
    if (!faction || area_count < 1) return false;
    generated.target_area = known_area_at(
        game, family->objective_mask,
        (int)(contract_random(&random_state) % (uint32_t)area_count));
    if (generated.target_area < 0) return false;
    generated.target_contact_id = contact_in_area(
        generated.target_area, contract_random(&random_state));
    generated.opposition_faction_id =
        (generated.employer_faction_id + 1 +
         (int)(contract_random(&random_state) %
               (uint32_t)(CHUM_FACTION_COUNT - 1))) %
        CHUM_FACTION_COUNT;
    generated.opposition = contract_clamp(
        1 + (int)(contract_random(&random_state) % UINT32_C(3)) +
            template->opposition_delta,
        1, 5);
    pressure = (int)(contract_random(&random_state) % UINT32_C(4));
    distance = contract_absolute(employer->area_id - generated.target_area);
    generated.risk = contract_clamp(
        family->base_risk + generated.target_area % 3 +
        generated.opposition + pressure / 2 + template->risk_delta,
        1, 10);
    generated.base_reward = contract_clamp(
        faction->base_pay + family->base_reward + template->reward_delta +
        generated.risk * 12 + distance * 6 +
        generated.opposition * 8, 25, 9999);
    generated.offered_reward = contract_clamp(
        generated.base_reward +
        game->faction_reputation[generated.employer_faction_id] * 3 +
        game->contact_reputation[generated.employer_contact_id] * 2,
        20, 9999);
    generated.deadline = game->campaign_hour +
        contract_maximum(
            6,
            24 - generated.risk + distance * 2 - pressure +
                template->deadline_delta);
    generated.uid = ++game->contract_serial;
    if (generated.uid == 0u) generated.uid = ++game->contract_serial;
    generated.state = CHUM_CONTRACT_EMPTY;
    generated.objective_mask = family->objective_mask;
    generated.outcome = CHUM_OUTCOME_NONE;
    if (!contract_transition(&generated, CHUM_CONTRACT_NEGOTIATION) ||
        !contract_record_valid(&generated))
        return false;
    game->generated_contract = generated;
    (void)snprintf(
        game->message, sizeof game->message,
        "%.12s: %.9s %.20s // C%d D%d",
        employer->name, game_run_approach_name(template->approach),
        template->name, generated.offered_reward, generated.deadline);
    return true;
}

bool game_contract_begin_story(game_state *game, int mission_id)
{
    const chum_mission *mission = game_content_mission(mission_id);
    const chum_run_family *family;
    chum_contract contract;
    if (!game || !mission) return false;
    if (game->story_contract.state == CHUM_CONTRACT_ACTIVE)
        return story_contract_matches_mission(
            &game->story_contract, mission_id);
    family = game_content_run_family((int)mission->family);
    if (!family) return false;
    (void)memset(&contract, 0, sizeof contract);
    contract.uid = ++game->contract_serial;
    if (contract.uid == 0u) contract.uid = ++game->contract_serial;
    contract.seed = UINT32_C(0x53544f52) ^ (uint32_t)(mission_id + 1);
    contract.source = CHUM_CONTRACT_STORY;
    contract.state = CHUM_CONTRACT_EMPTY;
    contract.family = mission->family;
    contract.employer_contact_id = mission->employer_contact_id;
    contract.target_contact_id = mission->employer_contact_id;
    contract.employer_faction_id = mission->faction_id;
    contract.opposition_faction_id =
        (mission->faction_id + 1) % CHUM_FACTION_COUNT;
    contract.target_area = mission->target_area;
    contract.opposition = contract_clamp(1 + mission->risk / 3, 1, 5);
    contract.risk = mission->risk;
    contract.deadline = game->campaign_hour + mission->deadline_hours;
    contract.base_reward = mission->reward;
    contract.offered_reward = mission->reward;
    contract.objective_mask = family->objective_mask;
    contract.outcome = CHUM_OUTCOME_NONE;
    if (!contract_transition(&contract, CHUM_CONTRACT_NEGOTIATION) ||
        !contract_transition(&contract, CHUM_CONTRACT_ACCEPTED) ||
        !contract_transition(&contract, CHUM_CONTRACT_ACTIVE) ||
        !contract_record_valid(&contract))
        return false;
    game->story_contract = contract;
    return true;
}

void game_contract_story_objective(game_state *game, uint32_t objective,
                                   chum_contract_outcome outcome)
{
    uint32_t masked;
    if (!game) return;
    masked = objective & game->story_contract.objective_mask;
    if (!contract_record_objective(
            &game->story_contract, masked, outcome) &&
        outcome != CHUM_OUTCOME_NONE)
        (void)contract_record_objective(
            &game->story_contract, masked, CHUM_OUTCOME_NONE);
}

int game_contract_complete_story(game_state *game,
                                 chum_contract_outcome outcome)
{
    chum_contract *contract;
    int reward;
    if (!game) return -1;
    contract = &game->story_contract;
    if (contract->state != CHUM_CONTRACT_ACTIVE ||
        !contract_outcome_supported(contract, outcome))
        return -1;
    if ((contract->objective_mask & CHUM_OBJECTIVE_EXTRACT) != 0u &&
        !contract_record_objective(
            contract, CHUM_OBJECTIVE_EXTRACT, outcome))
        return -1;
    if (!game_contract_required_complete(contract)) return -1;
    contract->outcome = outcome;
    if (!contract_transition(contract, CHUM_CONTRACT_SUCCESS)) return -1;
    reward = settle_contract(game, contract);
    if (reward >= 0 && game->mission_id >= 0 &&
        game->mission_id < CHUM_KEY_ITEM_COUNT)
        game->key_item_mask |= contract_bit(game->mission_id);
    return reward;
}

game_event game_contract_negotiate(game_state *game, bool press_for_more)
{
    chum_contract *contract;
    chum_derived_stats derived;
    int leverage = 0;
    int increase;
    if (!game) return GAME_EVENT_NONE;
    contract = &game->generated_contract;
    if (contract->state != CHUM_CONTRACT_NEGOTIATION ||
        contract->settlement_code != 0)
        return GAME_EVENT_NONE;
    if (game_derive_stats(&game->crew[game->active_crew], &derived))
        leverage = derived.social_score;
    leverage +=
        game->faction_reputation[contract->employer_faction_id] +
        game->contact_reputation[contract->employer_contact_id];
    if (!press_for_more) {
        contract->settlement_code = 1;
        game->contact_reputation[contract->employer_contact_id] =
            contract_clamp(
                game->contact_reputation[contract->employer_contact_id] + 1,
                CHUM_REPUTATION_MIN, CHUM_REPUTATION_MAX);
        contract_message(game,
                         "Terms reviewed. Confirm again to accept the offer.");
        return GAME_EVENT_CONFIRM;
    }
    increase = contract_maximum(5, contract->base_reward / 10);
    if (leverage >= 14) {
        contract->offered_reward =
            contract_clamp(contract->offered_reward + increase, 20, 9999);
        contract->settlement_code = 2;
        contract_message(
            game, "The employer accepts the higher bid. Confirm to sign.");
    } else {
        contract->offered_reward = contract_maximum(
            20, contract->offered_reward - contract_maximum(2, increase / 2));
        game->contact_reputation[contract->employer_contact_id] =
            contract_clamp(
                game->contact_reputation[contract->employer_contact_id] - 1,
                CHUM_REPUTATION_MIN, CHUM_REPUTATION_MAX);
        contract->settlement_code = -1;
        contract_message(
            game, "The hard bid fails; the reduced offer remains open.");
    }
    return GAME_EVENT_CONFIRM;
}

game_event game_contract_accept(game_state *game)
{
    chum_contract *contract;
    if (!game) return GAME_EVENT_NONE;
    contract = &game->generated_contract;
    if (contract->settlement_code == 0 ||
        !game_contact_available(game, contract->employer_contact_id) ||
        !contract_transition(contract, CHUM_CONTRACT_ACCEPTED))
        return GAME_EVENT_NONE;
    contract_message(game,
                     "Contract accepted. Confirm once more to make it active.");
    return GAME_EVENT_CONFIRM;
}

game_event game_contract_activate(game_state *game)
{
    chum_contract *contract;
    const chum_area *area;
    if (!game) return GAME_EVENT_NONE;
    contract = &game->generated_contract;
    if (!contract_transition(contract, CHUM_CONTRACT_ACTIVE))
        return GAME_EVENT_NONE;
    contract->settlement_code = 0;
    game->facility_area = -1;
    game->facility_route = CHUM_FACILITY_NONE;
    area = game_content_area(game->area_id);
    if (area && contract->target_area == area->district_id &&
        (contract->objective_mask & CHUM_OBJECTIVE_ARRIVE) != 0u)
        (void)contract_record_objective(
            contract, CHUM_OBJECTIVE_ARRIVE, CHUM_OUTCOME_NONE);
    contract_message(game,
                     "Contract active. The target and deadline are on the terminal.");
    return GAME_EVENT_CONFIRM;
}

game_event game_contract_record_objective(
    game_state *game, uint32_t objective, chum_contract_outcome outcome)
{
    if (!game || !contract_record_objective(
            &game->generated_contract, objective, outcome))
        return GAME_EVENT_NONE;
    if (game_contract_required_complete(
            &game->generated_contract))
        contract_message(
            game,
            game_contract_optional_complete(
                &game->generated_contract) ?
            "Required and optional objectives complete; settle through the terminal." :
            "Required objectives complete; optional opportunity was skipped.");
    else
        contract_message(game, "Contract objective recorded.");
    return GAME_EVENT_CONFIRM;
}

game_event game_contract_resolve(game_state *game,
                                 chum_contract_state resolution,
                                 chum_contract_outcome outcome)
{
    chum_contract *contract;
    if (!game || (resolution != CHUM_CONTRACT_SUCCESS &&
                  resolution != CHUM_CONTRACT_PARTIAL &&
                  resolution != CHUM_CONTRACT_FAILURE))
        return GAME_EVENT_NONE;
    contract = &game->generated_contract;
    if (!contract_outcome_supported(contract, outcome))
        return GAME_EVENT_NONE;
    if (resolution == CHUM_CONTRACT_SUCCESS &&
        !game_contract_required_complete(contract))
        return GAME_EVENT_NONE;
    if (resolution == CHUM_CONTRACT_PARTIAL &&
        (!contract_objective_order_valid(
             contract, contract->completed_mask) ||
         (contract->completed_mask & contract->objective_mask) == 0u))
        return GAME_EVENT_NONE;
    if (!contract_transition(contract, resolution))
        return GAME_EVENT_NONE;
    contract->outcome = outcome;
    contract_message(
        game, resolution == CHUM_CONTRACT_SUCCESS ?
        "Run complete. Settlement is ready." :
        (resolution == CHUM_CONTRACT_PARTIAL ?
         "Partial result recorded. Settlement is ready." :
         "Run failed. Close it out to recover and take new work."));
    return resolution == CHUM_CONTRACT_SUCCESS ?
           GAME_EVENT_REWARD : GAME_EVENT_CONFIRM;
}

game_event game_contract_settle(game_state *game)
{
    int reward;
    int clue_id;
    const chum_clue *clue;
    if (!game) return GAME_EVENT_NONE;
    reward = settle_contract(game, &game->generated_contract);
    if (reward < 0) return GAME_EVENT_NONE;
    clue_id = game->generated_contract.family == CHUM_RUN_MATRIX ? 7 : 6;
    clue = game_content_clue(clue_id);
    if (game->generated_contract.settlement_code ==
            (int)CHUM_CONTRACT_SUCCESS && clue) {
        int area;
        game->clue_mask |= contract_bit(clue_id);
        game->contact_mask |= contract_bit(clue->contact_id);
        for (area = 0; area <= clue->unlock_area; ++area)
            game->map_mask |= contract_bit(area);
    }
    game->contact_mask |= contract_bit(0);
    game->map_mask |= contract_bit(0);
    if (game->generated_contract.settled_reward > 0)
        (void)snprintf(
            game->message, sizeof game->message,
            "Settlement nets %d credits after runner shares; reputation and leads updated.",
            reward);
    else
        contract_message(
            game,
            "Settlement closed unpaid; the broker network still offers recovery work.");
    return reward > 0 ? GAME_EVENT_REWARD : GAME_EVENT_CONFIRM;
}

void game_advance_campaign_time(game_state *game, int hours)
{
    chum_contract *contract;
    if (!game || hours <= 0) return;
    game->campaign_hour = contract_clamp(
        game->campaign_hour + hours, 0, CHUM_CAMPAIGN_HOUR_MAX);
    contract = &game->generated_contract;
    if ((contract->state == CHUM_CONTRACT_ACCEPTED ||
         contract->state == CHUM_CONTRACT_ACTIVE) &&
        contract->deadline > 0 && game->campaign_hour > contract->deadline &&
        contract_transition(contract, CHUM_CONTRACT_EXPIRED)) {
        contract->outcome = CHUM_OUTCOME_NONE;
        contract_message(
            game, "The repeatable contract expired; settle it to reopen work.");
    }
}

static int terminal_known_count(uint32_t mask, int limit)
{
    int index;
    int count = 0;
    for (index = 0; index < limit; ++index)
        if ((mask & contract_bit(index)) != 0u) count++;
    return count;
}

static int terminal_section_count(const game_state *game)
{
    if (!game) return 0;
    switch (game->terminal_section) {
    case CHUM_TERMINAL_ACTIVE:
        return 2;
    case CHUM_TERMINAL_COMPLETED:
        return game->contract_history_count;
    case CHUM_TERMINAL_DEADLINES:
        return (game->story_contract.state == CHUM_CONTRACT_ACTIVE ? 1 : 0) +
               (game->generated_contract.state == CHUM_CONTRACT_ACCEPTED ||
                game->generated_contract.state == CHUM_CONTRACT_ACTIVE ? 1 : 0);
    case CHUM_TERMINAL_CLUES:
        return terminal_known_count(game->clue_mask, CHUM_CLUE_COUNT);
    case CHUM_TERMINAL_CONTACTS:
        return terminal_known_count(game->contact_mask, CHUM_CONTACT_COUNT);
    case CHUM_TERMINAL_MAPS:
        return terminal_known_count(game->map_mask, CHUM_AREA_COUNT);
    case CHUM_TERMINAL_KEY_ITEMS:
        return terminal_known_count(game->key_item_mask, CHUM_KEY_ITEM_COUNT);
    case CHUM_TERMINAL_FILES:
        return terminal_known_count(
            game->crew[game->active_crew].matrix_file_mask,
            CHUM_MATRIX_FILE_COUNT);
    case CHUM_TERMINAL_SECTION_COUNT:
        break;
    }
    return 0;
}

game_event game_open_terminal(game_state *game)
{
    if (!game || game->mode != GAME_MODE_WORLD) return GAME_EVENT_NONE;
    game->mode = GAME_MODE_TERMINAL;
    game->terminal_section = CHUM_TERMINAL_ACTIVE;
    game->terminal_cursor = 0;
    contract_message(
        game, "Pocket terminal open: work, leads, maps, key items, and deck files.");
    return GAME_EVENT_CONFIRM;
}

game_event game_terminal_move(game_state *game, int dx, int dy)
{
    int count;
    if (!game || game->mode != GAME_MODE_TERMINAL ||
        contract_absolute(dx) + contract_absolute(dy) != 1)
        return GAME_EVENT_NONE;
    if (dx != 0) {
        game->terminal_section = (chum_terminal_section)(
            ((int)game->terminal_section + dx +
             (int)CHUM_TERMINAL_SECTION_COUNT) %
            (int)CHUM_TERMINAL_SECTION_COUNT);
        game->terminal_cursor = 0;
    } else {
        count = terminal_section_count(game);
        if (count > 0)
            game->terminal_cursor =
                (game->terminal_cursor + dy + count) % count;
        else
            game->terminal_cursor = 0;
    }
    return GAME_EVENT_CONFIRM;
}

game_event game_terminal_action(game_state *game)
{
    chum_contract *contract;
    if (!game || game->mode != GAME_MODE_TERMINAL)
        return GAME_EVENT_NONE;
    if (game->terminal_section == CHUM_TERMINAL_FILES) {
        const chum_crew_member *member =
            &game->crew[game->active_crew];
        int file_id;
        int ordinal = 0;
        for (file_id = 0; file_id < CHUM_MATRIX_FILE_COUNT; ++file_id) {
            const chum_matrix_file *file;
            if ((member->matrix_file_mask &
                 (UINT32_C(1) << (unsigned int)file_id)) == 0u)
                continue;
            if (ordinal++ != game->terminal_cursor) continue;
            file = game_content_matrix_file(file_id);
            (void)snprintf(
                game->message, sizeof game->message,
                "%s // size %d // value %d // %s.",
                file->name, file->size, file->value,
                file->mission_bound ? "MISSION LOCK" : "TRANSFERABLE");
            return GAME_EVENT_CONFIRM;
        }
        contract_message(game, "No deck file is selected.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->terminal_section == CHUM_TERMINAL_CLUES) {
        int clue_id;
        int ordinal = 0;
        for (clue_id = 0; clue_id < CHUM_CLUE_COUNT; ++clue_id) {
            const chum_clue *clue;
            if ((game->clue_mask & contract_bit(clue_id)) == 0u)
                continue;
            if (ordinal++ != game->terminal_cursor) continue;
            clue = game_content_clue(clue_id);
            (void)snprintf(
                game->message, sizeof game->message,
                "%s // %s // %s.", clue->title,
                game_clue_resolved_dialogue(game, clue_id) >= 0 ?
                "USED" : "OPEN LEAD", clue->summary);
            return GAME_EVENT_CONFIRM;
        }
        contract_message(game, "No clue is selected.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->terminal_section != CHUM_TERMINAL_ACTIVE) {
        contract_message(game,
                         "Terminal record inspected; directional input changes entries.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->terminal_cursor == 0) {
        contract = &game->story_contract;
        contract_message(
            game, contract->state == CHUM_CONTRACT_ACTIVE ?
            "The authored story contract remains active in the shared ledger." :
            "No authored story contract is currently active.");
        return GAME_EVENT_CONFIRM;
    }
    contract = &game->generated_contract;
    if (contract->state == CHUM_CONTRACT_EMPTY ||
        contract->state == CHUM_CONTRACT_SETTLED) {
        uint32_t seed = contract_random(&game->rng) ^
                        (game->contract_serial + UINT32_C(0x9e3779b9));
        if (seed == 0u) seed = UINT32_C(1);
        return game_contract_generate(game, seed) ?
               GAME_EVENT_CONFIRM : GAME_EVENT_NONE;
    }
    if (contract->state == CHUM_CONTRACT_NEGOTIATION)
        return contract->settlement_code == 0 ?
               game_contract_negotiate(game, false) :
               game_contract_accept(game);
    if (contract->state == CHUM_CONTRACT_ACCEPTED)
        return game_contract_activate(game);
    if (contract->state == CHUM_CONTRACT_SUCCESS ||
        contract->state == CHUM_CONTRACT_PARTIAL ||
        contract->state == CHUM_CONTRACT_FAILURE ||
        contract->state == CHUM_CONTRACT_EXPIRED)
        return game_contract_settle(game);
    contract_message(
        game, "The generated contract is active; travel to its marked district.");
    return GAME_EVENT_CONFIRM;
}

static uint32_t contract_hash_u32(uint32_t hash, uint32_t value)
{
    int byte;
    for (byte = 0; byte < 4; ++byte) {
        hash ^= (value >> (unsigned int)(byte * 8)) & UINT32_C(0xff);
        hash *= UINT32_C(16777619);
    }
    return hash;
}

static uint32_t contract_hash_text(uint32_t hash, const char *text)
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

static bool contract_test_fail(char *error, size_t error_size,
                               const char *message)
{
    if (error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

static bool prepare_contract_test_game(game_state *game)
{
    int index;
    if (!game) return false;
    game_init(game);
    game->contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    game->map_mask = (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    for (index = 0; index < CHUM_FACTION_COUNT; ++index)
        game->faction_reputation[index] = 0;
    for (index = 0; index < CHUM_CONTACT_COUNT; ++index)
        game->contact_reputation[index] = 0;
    return true;
}

static bool contract_transition_expected(chum_contract_state from,
                                         chum_contract_state to)
{
    if (from == CHUM_CONTRACT_EMPTY)
        return to == CHUM_CONTRACT_NEGOTIATION;
    if (from == CHUM_CONTRACT_NEGOTIATION)
        return to == CHUM_CONTRACT_ACCEPTED ||
               to == CHUM_CONTRACT_FAILURE;
    if (from == CHUM_CONTRACT_ACCEPTED)
        return to == CHUM_CONTRACT_ACTIVE ||
               to == CHUM_CONTRACT_EXPIRED;
    if (from == CHUM_CONTRACT_ACTIVE)
        return to == CHUM_CONTRACT_SUCCESS ||
               to == CHUM_CONTRACT_PARTIAL ||
               to == CHUM_CONTRACT_FAILURE ||
               to == CHUM_CONTRACT_EXPIRED;
    if (from == CHUM_CONTRACT_SUCCESS ||
        from == CHUM_CONTRACT_PARTIAL ||
        from == CHUM_CONTRACT_FAILURE ||
        from == CHUM_CONTRACT_EXPIRED)
        return to == CHUM_CONTRACT_SETTLED;
    return false;
}

bool game_contract_selftest(char *error, size_t error_size,
                            chum_contract_report *report)
{
    game_state game;
    uint32_t hash = UINT32_C(2166136261);
    uint32_t family_mask = 0u;
    uint32_t template_mask = 0u;
    int lowest = INT_MAX;
    int highest = 0;
    int transitions = 0;
    int simulation;
    if (report) (void)memset(report, 0, sizeof *report);
    if (!prepare_contract_test_game(&game))
        return contract_test_fail(error, error_size,
                                  "contract test initialization failed");
    {
        int from;
        int to;
        for (from = CHUM_CONTRACT_EMPTY;
             from <= CHUM_CONTRACT_SETTLED; ++from) {
            for (to = CHUM_CONTRACT_EMPTY;
                 to <= CHUM_CONTRACT_SETTLED; ++to) {
                chum_contract transition = {0};
                bool expected = contract_transition_expected(
                    (chum_contract_state)from, (chum_contract_state)to);
                transition.state = (chum_contract_state)from;
                if (contract_transition(
                        &transition, (chum_contract_state)to) != expected ||
                    transition.state !=
                        (expected ? (chum_contract_state)to :
                                    (chum_contract_state)from))
                    return contract_test_fail(
                        error, error_size,
                        "legal/illegal lifecycle transition matrix failed");
            }
        }
    }
    for (simulation = 1; simulation <= 10000; ++simulation) {
        chum_contract snapshot;
        uint32_t objective;
        chum_contract_outcome outcome;
        game.credits = 100;
        if (!game_contract_generate(&game, (uint32_t)simulation))
            return contract_test_fail(error, error_size,
                                      "seeded contract generation failed");
        snapshot = game.generated_contract;
        if (!contract_record_valid(&snapshot) ||
            snapshot.deadline <= game.campaign_hour ||
            snapshot.offered_reward < snapshot.risk * 10 ||
            snapshot.offered_reward > snapshot.risk * 100 + 300)
            return contract_test_fail(error, error_size,
                                      "generated contract invariant failed");
        family_mask |= contract_bit((int)snapshot.family);
        template_mask |= contract_bit(
            game_contract_template_index(&snapshot));
        lowest = contract_minimum(lowest, snapshot.offered_reward);
        highest = contract_maximum(highest, snapshot.offered_reward);
        hash = contract_hash_u32(hash, snapshot.seed);
        hash = contract_hash_u32(hash, (uint32_t)snapshot.family);
        hash = contract_hash_u32(
            hash, (uint32_t)game_contract_template_index(&snapshot));
        hash = contract_hash_u32(hash, (uint32_t)snapshot.target_area);
        hash = contract_hash_u32(hash, (uint32_t)snapshot.risk);
        hash = contract_hash_u32(hash, (uint32_t)snapshot.offered_reward);
        hash = contract_hash_u32(hash, (uint32_t)snapshot.deadline);
        if (game_contract_negotiate(&game, false) == GAME_EVENT_NONE ||
            game_contract_accept(&game) == GAME_EVENT_NONE ||
            game_contract_activate(&game) == GAME_EVENT_NONE)
            return contract_test_fail(error, error_size,
                                      "contract activation lifecycle failed");
        transitions += 3;
        outcome = game_content_run_family(
                      (int)snapshot.family)->quiet_outcome ?
                  CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD;
        for (objective = CHUM_OBJECTIVE_ARRIVE;
             objective <= CHUM_OBJECTIVE_EXTRACT; objective <<= 1) {
            if ((game.generated_contract.objective_mask & objective) == 0u)
                continue;
            if (game_contract_record_objective(
                    &game, objective, outcome) == GAME_EVENT_NONE)
                return contract_test_fail(
                    error, error_size, "playable contract objective failed");
        }
        if (game_contract_resolve(
                &game, CHUM_CONTRACT_SUCCESS, outcome) == GAME_EVENT_NONE ||
            game_contract_settle(&game) == GAME_EVENT_NONE ||
            game.generated_contract.state != CHUM_CONTRACT_SETTLED)
            return contract_test_fail(error, error_size,
                                      "contract settlement lifecycle failed");
        transitions += 2;
    }
    if (family_mask !=
        (UINT32_C(1) << CHUM_RUN_FAMILY_COUNT) - UINT32_C(1))
        return contract_test_fail(error, error_size,
                                  "not every run family was playable");
    if (template_mask !=
        (UINT32_C(1) << CHUM_RUN_TEMPLATE_COUNT) - UINT32_C(1))
        return contract_test_fail(error, error_size,
                                  "not every run template was playable");
    {
        game_state quiet;
        game_state loud;
        game_state collateral;
        int quiet_reward;
        int loud_reward;
        int collateral_reward;
        game_state *variants[3] = {&quiet, &loud, &collateral};
        const chum_contract_outcome outcomes[3] = {
            CHUM_OUTCOME_QUIET, CHUM_OUTCOME_LOUD,
            CHUM_OUTCOME_COLLATERAL
        };
        int variant;
        for (variant = 0; variant < 3; ++variant) {
            uint32_t objective;
            if (!prepare_contract_test_game(variants[variant]) ||
                !game_contract_generate(variants[variant], UINT32_C(7)) ||
                game_contract_negotiate(
                    variants[variant], false) == GAME_EVENT_NONE ||
                game_contract_accept(variants[variant]) == GAME_EVENT_NONE ||
                game_contract_activate(variants[variant]) == GAME_EVENT_NONE)
                return contract_test_fail(
                    error, error_size, "alternate outcome setup failed");
            for (objective = CHUM_OBJECTIVE_ARRIVE;
                 objective <= CHUM_OBJECTIVE_EXTRACT; objective <<= 1)
                if ((variants[variant]->generated_contract.objective_mask &
                     objective) != 0u &&
                    game_contract_record_objective(
                        variants[variant], objective,
                        outcomes[variant]) == GAME_EVENT_NONE)
                    return contract_test_fail(
                        error, error_size, "alternate objective failed");
            if (game_contract_record_objective(
                    variants[variant],
                    game_contract_optional_mask(
                        &variants[variant]->generated_contract),
                    outcomes[variant]) == GAME_EVENT_NONE)
                return contract_test_fail(
                    error, error_size,
                    "alternate optional objective failed");
            if (game_contract_resolve(
                    variants[variant], CHUM_CONTRACT_SUCCESS,
                    outcomes[variant]) == GAME_EVENT_NONE ||
                game_contract_settle(variants[variant]) == GAME_EVENT_NONE ||
                (variants[variant]->consequence_flags &
                 CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE) == 0u)
                return contract_test_fail(
                    error, error_size,
                    "alternate optional settlement did not persist context");
        }
        quiet_reward = quiet.generated_contract.settled_reward;
        loud_reward = loud.generated_contract.settled_reward;
        collateral_reward = collateral.generated_contract.settled_reward;
        if (!(quiet_reward > loud_reward &&
              loud_reward > collateral_reward))
            return contract_test_fail(
                error, error_size, "alternate settlements are not distinct");
    }
    {
        game_state expiry;
        int deadline;
        if (!prepare_contract_test_game(&expiry) ||
            !game_contract_generate(&expiry, UINT32_C(8)) ||
            game_contract_negotiate(&expiry, false) == GAME_EVENT_NONE ||
            game_contract_accept(&expiry) == GAME_EVENT_NONE ||
            game_contract_activate(&expiry) == GAME_EVENT_NONE)
            return contract_test_fail(error, error_size,
                                      "expiry setup failed");
        deadline = expiry.generated_contract.deadline;
        game_advance_campaign_time(&expiry, deadline + 1);
        if (expiry.generated_contract.state != CHUM_CONTRACT_EXPIRED ||
            game_contract_settle(&expiry) == GAME_EVENT_NONE ||
            !game_contract_generate(&expiry, UINT32_C(9)))
            return contract_test_fail(error, error_size,
                                      "expiry recovery path failed");
    }
    {
        game_state thresholds;
        game_state neutral_pay;
        game_state strong_pay;
        game_state willingness;
        const chum_contact *contact;
        const chum_contact *runner_contact;
        int faction;
        int index;
        int credits_before;
        if (!prepare_contract_test_game(&thresholds))
            return contract_test_fail(error, error_size,
                                      "reputation setup failed");
        contact = game_content_contact(1);
        if (!contact)
            return contract_test_fail(error, error_size,
                                      "reputation contact missing");
        faction = contact->faction_id;
        thresholds.faction_reputation[faction] =
            contact->minimum_reputation - 1;
        if (game_contact_available(&thresholds, 1))
            return contract_test_fail(error, error_size,
                                      "contact ignored reputation threshold");
        thresholds.faction_reputation[faction] = 0;
        thresholds.contact_reputation[1] = 0;
        if (!game_contact_available(&thresholds, 1))
            return contract_test_fail(error, error_size,
                                      "contact failed valid threshold");
        thresholds.faction_reputation[faction] =
            game_content_faction(faction)->hostile_below;
        if (!game_faction_hostile(&thresholds, faction))
            return contract_test_fail(error, error_size,
                                      "faction hostility threshold failed");
        if (!prepare_contract_test_game(&neutral_pay) ||
            !prepare_contract_test_game(&strong_pay))
            return contract_test_fail(error, error_size,
                                      "reputation pay setup failed");
        for (index = 0; index < CHUM_FACTION_COUNT; ++index)
            strong_pay.faction_reputation[index] = 3;
        for (index = 0; index < CHUM_CONTACT_COUNT; ++index)
            strong_pay.contact_reputation[index] = 3;
        if (!game_contract_generate(&neutral_pay, UINT32_C(77)) ||
            !game_contract_generate(&strong_pay, UINT32_C(77)) ||
            neutral_pay.generated_contract.employer_contact_id !=
                strong_pay.generated_contract.employer_contact_id ||
            neutral_pay.generated_contract.target_area !=
                strong_pay.generated_contract.target_area ||
            strong_pay.generated_contract.offered_reward <=
                neutral_pay.generated_contract.offered_reward)
            return contract_test_fail(error, error_size,
                                      "reputation did not affect contract pay");
        if (!prepare_contract_test_game(&willingness)) {
            return contract_test_fail(error, error_size,
                                      "runner willingness setup failed");
        }
        willingness.credits = 1000;
        if (game_open_services(&willingness) == GAME_EVENT_NONE ||
            game_service_purchase(
                &willingness, CHUM_SERVICE_RUNNER_CONTRACT, 2) ==
                GAME_EVENT_NONE ||
            willingness.crew[2].runner_state != CHUM_RUNNER_AVAILABLE)
            return contract_test_fail(error, error_size,
                                      "runner willingness dismissal failed");
        runner_contact = game_content_contact(10);
        if (!runner_contact)
            return contract_test_fail(error, error_size,
                                      "runner willingness contact missing");
        willingness.faction_reputation[runner_contact->faction_id] = -10;
        credits_before = willingness.credits;
        if (game_service_purchase(
                &willingness, CHUM_SERVICE_RUNNER_CONTRACT, 2) ==
                GAME_EVENT_NONE ||
            willingness.crew[2].runner_state != CHUM_RUNNER_AVAILABLE ||
            willingness.credits != credits_before)
            return contract_test_fail(error, error_size,
                                      "hostile runner accepted a contract");
        willingness.faction_reputation[runner_contact->faction_id] = 0;
        willingness.contact_reputation[10] = 0;
        if (game_service_purchase(
                &willingness, CHUM_SERVICE_RUNNER_CONTRACT, 2) !=
                GAME_EVENT_REWARD ||
            willingness.crew[2].runner_state != CHUM_RUNNER_ACTIVE)
            return contract_test_fail(error, error_size,
                                      "willing runner declined a contract");
    }
    {
        game_state terminal;
        int section;
        if (!prepare_contract_test_game(&terminal))
            return contract_test_fail(error, error_size,
                                      "terminal setup failed");
        terminal.clue_mask =
            (UINT32_C(1) << CHUM_CLUE_COUNT) - UINT32_C(1);
        terminal.key_item_mask =
            (UINT32_C(1) << CHUM_KEY_ITEM_COUNT) - UINT32_C(1);
        if (game_open_terminal(&terminal) == GAME_EVENT_NONE)
            return contract_test_fail(error, error_size,
                                      "terminal did not open");
        for (section = 0; section < (int)CHUM_TERMINAL_SECTION_COUNT;
             ++section) {
            if ((int)terminal.terminal_section != section ||
                game_terminal_action(&terminal) == GAME_EVENT_NONE)
                return contract_test_fail(
                    error, error_size,
                    "controller terminal category was unreachable");
            if (section + 1 < (int)CHUM_TERMINAL_SECTION_COUNT &&
                game_terminal_move(&terminal, 1, 0) == GAME_EVENT_NONE)
                return contract_test_fail(
                    error, error_size,
                    "controller terminal category movement failed");
        }
    }
    if (report) {
        report->hash = hash;
        report->generated = 10000;
        report->playable_families = CHUM_RUN_FAMILY_COUNT;
        report->playable_templates = CHUM_RUN_TEMPLATE_COUNT;
        report->transitions = transitions;
        report->lowest_reward = lowest;
        report->highest_reward = highest;
    }
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool goal_lifecycle_roundtrip(const game_state *game)
{
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    if (!game ||
        game_save_encode(game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, GAME_SAVE_BYTES) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES)
        return false;
    return memcmp(first, second, GAME_SAVE_BYTES) == 0;
}

bool game_goal_lifecycle_selftest(
    char *error, size_t error_size,
    chum_goal_lifecycle_report *report)
{
    chum_goal_lifecycle_report result = {0};
    uint32_t hash = UINT32_C(2166136261);
    uint32_t family_mask = 0u;
    int mission_id;
    uint32_t seed;
    if (report) (void)memset(report, 0, sizeof *report);
    for (mission_id = 0; mission_id < CHUM_MISSION_COUNT; ++mission_id) {
        game_state game;
        const chum_mission *mission = game_content_mission(mission_id);
        const chum_run_family *mission_family;
        chum_contract_outcome goal_outcome;
        int choice_index = -1;
        int goal_index;
        if (!mission || !prepare_contract_test_game(&game))
            return contract_test_fail(
                error, error_size, "authored goal setup failed");
        hash = contract_hash_text(hash, mission->id);
        hash = contract_hash_text(hash, mission->goals[0].id);
        hash = contract_hash_text(hash, mission->goals[0].text);
        mission_family = game_content_run_family((int)mission->family);
        goal_outcome = mission_family && mission_family->quiet_outcome ?
            CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD;
        game.mission_stage = mission_id;
        if (game_story_goal_status(&game, mission_id, 0) !=
                CHUM_GOAL_STARTED ||
            game_story_goal_status(&game, mission_id, 1) !=
                CHUM_GOAL_HIDDEN)
            return contract_test_fail(
                error, error_size,
                "authored briefing disclosure state failed");
        result.started_checks++;
        result.hidden_checks++;
        game.mode = GAME_MODE_DIALOGUE;
        game.dialogue_id = mission_id;
        for (goal_index = 0;
             (size_t)goal_index <
                 game_content_dialogue(mission_id)->choice_count;
             ++goal_index) {
            const chum_dialogue_choice *choice =
                &game_content_dialogue(mission_id)->choices[goal_index];
            if (choice->starts_contract &&
                game_dialogue_choice_visible(&game, choice) &&
                game_dialogue_choice_available(
                    &game, choice, NULL, 0u)) {
                choice_index = goal_index;
                break;
            }
        }
        if (choice_index < 0 ||
            game_dialogue_choose(&game, choice_index) == GAME_EVENT_NONE ||
            game_story_goal_status(&game, mission_id, 0) !=
                CHUM_GOAL_SUCCESS ||
            game_story_goal_status(&game, mission_id, 1) !=
                CHUM_GOAL_STARTED)
            return contract_test_fail(
                error, error_size,
                "dialogue did not update the authored goal chain");
        result.dialogue_updates++;
        result.success_checks++;
        result.started_checks++;
        for (goal_index = 1;
             (size_t)goal_index < mission->goal_count; ++goal_index) {
            const chum_mission_goal *goal = &mission->goals[goal_index];
            uint32_t objective = game_goal_trigger_objective(goal->trigger);
            hash = contract_hash_text(hash, goal->id);
            hash = contract_hash_text(hash, goal->text);
            if (game_story_goal_status(
                    &game, mission_id, goal_index) != CHUM_GOAL_STARTED)
                return contract_test_fail(
                    error, error_size,
                    "authored goal did not reveal after its dependency");
            if ((game.story_contract.objective_mask & objective) != 0u)
                game_contract_story_objective(
                    &game, objective, goal_outcome);
            else if (goal->trigger == CHUM_GOAL_TRIGGER_EXTRACT)
                game.mission_flags |= contract_bit(mission_id);
            else
                return contract_test_fail(
                    error, error_size,
                    "authored goal has no durable completion source");
            if (game_story_goal_status(
                    &game, mission_id, goal_index) != CHUM_GOAL_SUCCESS)
                return contract_test_fail(
                    error, error_size,
                    "authored objective did not resolve its goal");
            result.started_checks++;
            result.success_checks++;
            hash = contract_hash_u32(hash, (uint32_t)mission_id);
            hash = contract_hash_u32(hash, (uint32_t)goal->trigger);
            hash = contract_hash_u32(hash, (uint32_t)CHUM_GOAL_SUCCESS);
            if (goal_index == 1) {
                if (!goal_lifecycle_roundtrip(&game))
                    return contract_test_fail(
                        error, error_size,
                        "authored mid-goal save was not canonical");
                result.canonical_roundtrips++;
            }
        }
        result.authored_goals += (int)mission->goal_count;
    }
    for (seed = UINT32_C(1);
         seed <= UINT32_C(2000) &&
         family_mask !=
             (UINT32_C(1) << CHUM_RUN_FAMILY_COUNT) - UINT32_C(1);
         ++seed) {
        game_state game;
        chum_contract *contract;
        uint32_t family_bit;
        int goal_count;
        int goal_index;
        chum_contract_outcome goal_outcome;
        if (!prepare_contract_test_game(&game) ||
            !game_contract_generate(&game, seed))
            return contract_test_fail(
                error, error_size, "generated goal setup failed");
        contract = &game.generated_contract;
        family_bit = contract_bit((int)contract->family);
        if ((family_mask & family_bit) != 0u) continue;
        family_mask |= family_bit;
        goal_outcome =
            game_content_run_family((int)contract->family)->quiet_outcome ?
            CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD;
        game.area_id = (contract->target_area + 1) % CHUM_DISTRICT_COUNT;
        if (game_contract_negotiate(&game, false) == GAME_EVENT_NONE ||
            game_contract_accept(&game) == GAME_EVENT_NONE ||
            game_contract_activate(&game) == GAME_EVENT_NONE)
            return contract_test_fail(
                error, error_size, "generated goal activation failed");
        goal_count = game_contract_goal_count(&game, contract);
        for (goal_index = 0; goal_index < goal_count; ++goal_index) {
            chum_goal_view view;
            if (!game_contract_goal_view(
                    &game, contract, goal_index, &view))
                return contract_test_fail(
                    error, error_size, "generated goal view failed");
            if (view.trigger == CHUM_GOAL_TRIGGER_ARRIVE) {
                if (view.status != CHUM_GOAL_STARTED)
                    return contract_test_fail(
                        error, error_size,
                        "generated arrival goal was not active");
                result.started_checks++;
            } else {
                if (view.status != CHUM_GOAL_HIDDEN)
                    return contract_test_fail(
                        error, error_size,
                        "generated dependent goal leaked early");
                result.hidden_checks++;
            }
        }
        if (game_contract_record_objective(
                &game, CHUM_OBJECTIVE_ARRIVE,
                CHUM_OUTCOME_NONE) == GAME_EVENT_NONE ||
            !goal_lifecycle_roundtrip(&game))
            return contract_test_fail(
                error, error_size,
                "generated arrival update did not round-trip");
        result.canonical_roundtrips++;
        for (goal_index = 0; goal_index < goal_count; ++goal_index) {
            chum_goal_view view;
            uint32_t objective;
            if (!game_contract_goal_view(
                    &game, contract, goal_index, &view))
                return contract_test_fail(
                    error, error_size, "generated goal progression failed");
            objective = game_goal_trigger_objective(view.trigger);
            if (view.optional || view.trigger == CHUM_GOAL_TRIGGER_ARRIVE)
                continue;
            if (game_contract_record_objective(
                    &game, objective, goal_outcome) ==
                    GAME_EVENT_NONE)
                return contract_test_fail(
                    error, error_size,
                    "generated required goal update failed");
        }
        if (!game_contract_required_complete(contract) ||
            game_contract_resolve(
                &game, CHUM_CONTRACT_SUCCESS,
                goal_outcome) == GAME_EVENT_NONE)
            return contract_test_fail(
                error, error_size,
                "generated goal chain did not reach success");
        for (goal_index = 0; goal_index < goal_count; ++goal_index) {
            chum_goal_view view;
            if (!game_contract_goal_view(
                    &game, contract, goal_index, &view))
                return contract_test_fail(
                    error, error_size,
                    "resolved generated goal view failed");
            if (view.optional) {
                if (view.status != CHUM_GOAL_FAILURE)
                    return contract_test_fail(
                        error, error_size,
                        "skipped optional goal did not fail explicitly");
                result.failure_checks++;
            } else {
                if (view.status != CHUM_GOAL_SUCCESS)
                    return contract_test_fail(
                        error, error_size,
                        "required generated goal did not remain successful");
                result.success_checks++;
            }
            hash = contract_hash_u32(hash, (uint32_t)contract->family);
            hash = contract_hash_u32(hash, (uint32_t)view.trigger);
            hash = contract_hash_u32(hash, (uint32_t)view.status);
            hash = contract_hash_text(hash, view.text);
        }
        result.generated_goals += goal_count;
    }
    if (family_mask !=
            (UINT32_C(1) << CHUM_RUN_FAMILY_COUNT) - UINT32_C(1) ||
        result.authored_goals != CHUM_MISSION_GOAL_COUNT ||
        result.generated_goals != 28)
        return contract_test_fail(
            error, error_size, "goal lifecycle coverage is incomplete");
    {
        enum { TARGET_DISTRICT = 0, TARGET_INTERIOR = 8 };
        game_state interior;
        chum_contract *contract;
        if (!prepare_contract_test_game(&interior))
            return contract_test_fail(
                error, error_size,
                "interior activation setup failed");
        interior.map_mask =
            contract_bit(TARGET_DISTRICT) |
            contract_bit(TARGET_INTERIOR);
        if (!game_contract_generate(&interior, UINT32_C(2)))
            return contract_test_fail(
                error, error_size,
                "interior activation generation failed");
        contract = &interior.generated_contract;
        interior.area_id = TARGET_INTERIOR;
        if (contract->target_area != TARGET_DISTRICT ||
            game_contract_negotiate(&interior, false) ==
                GAME_EVENT_NONE ||
            game_contract_accept(&interior) == GAME_EVENT_NONE ||
            game_contract_activate(&interior) == GAME_EVENT_NONE ||
            contract->completed_mask != CHUM_OBJECTIVE_ARRIVE ||
            generated_goal_status(
                contract, CHUM_GOAL_TRIGGER_ARRIVE) !=
                CHUM_GOAL_SUCCESS)
            return contract_test_fail(
                error, error_size,
                "target-district interior did not record arrival");
    }
    {
        game_state ordered;
        chum_contract *contract;
        uint32_t expected_mask;
        if (!prepare_contract_test_game(&ordered) ||
            !game_contract_generate(&ordered, UINT32_C(2)))
            return contract_test_fail(
                error, error_size, "ordered generated-goal setup failed");
        contract = &ordered.generated_contract;
        if (contract->family != CHUM_RUN_COURIER ||
            contract->objective_mask !=
                (CHUM_OBJECTIVE_ARRIVE |
                 CHUM_OBJECTIVE_PACKAGE |
                 CHUM_OBJECTIVE_EXTRACT))
            return contract_test_fail(
                error, error_size,
                "ordered generated-goal fixture drifted");
        ordered.area_id =
            (contract->target_area + 1) % CHUM_DISTRICT_COUNT;
        if (game_contract_negotiate(&ordered, false) == GAME_EVENT_NONE ||
            game_contract_accept(&ordered) == GAME_EVENT_NONE ||
            game_contract_activate(&ordered) == GAME_EVENT_NONE)
            return contract_test_fail(
                error, error_size,
                "ordered generated-goal activation failed");
        if (game_contract_record_objective(
                &ordered, CHUM_OBJECTIVE_EXTRACT,
                CHUM_OUTCOME_QUIET) != GAME_EVENT_NONE ||
            game_contract_record_objective(
                &ordered, CHUM_OBJECTIVE_OPPORTUNITY,
                CHUM_OUTCOME_NONE) != GAME_EVENT_NONE ||
            contract->completed_mask != 0u ||
            generated_goal_status(
                contract, CHUM_GOAL_TRIGGER_EXTRACT) !=
                CHUM_GOAL_HIDDEN ||
            generated_goal_status(
                contract, CHUM_GOAL_TRIGGER_OPPORTUNITY) !=
                CHUM_GOAL_HIDDEN)
            return contract_test_fail(
                error, error_size,
                "out-of-order generated extraction was accepted");
        contract->completed_mask = CHUM_OBJECTIVE_EXTRACT;
        if (game_contract_required_complete(contract) ||
            game_contract_resolve(
                &ordered, CHUM_CONTRACT_PARTIAL,
                CHUM_OUTCOME_QUIET) != GAME_EVENT_NONE ||
            contract->state != CHUM_CONTRACT_ACTIVE ||
            contract->completed_mask != CHUM_OBJECTIVE_EXTRACT ||
            generated_goal_status(
                contract, CHUM_GOAL_TRIGGER_EXTRACT) !=
                CHUM_GOAL_HIDDEN)
            return contract_test_fail(
                error, error_size,
                "legacy generated extraction bypassed resolution ordering");
        if (game_contract_record_objective(
                &ordered, CHUM_OBJECTIVE_ARRIVE,
                CHUM_OUTCOME_NONE) == GAME_EVENT_NONE ||
            contract->completed_mask != CHUM_OBJECTIVE_ARRIVE)
            return contract_test_fail(
                error, error_size,
                "legacy generated extraction was not normalized");
        if (game_contract_record_objective(
                &ordered, CHUM_OBJECTIVE_EXTRACT,
                CHUM_OUTCOME_QUIET) != GAME_EVENT_NONE ||
            contract->completed_mask != CHUM_OBJECTIVE_ARRIVE)
            return contract_test_fail(
                error, error_size,
                "generated extraction ignored an incomplete payload");
        if (game_contract_record_objective(
                &ordered, CHUM_OBJECTIVE_PACKAGE,
                CHUM_OUTCOME_QUIET) == GAME_EVENT_NONE ||
            generated_goal_status(
                contract, CHUM_GOAL_TRIGGER_EXTRACT) !=
                CHUM_GOAL_STARTED)
            return contract_test_fail(
                error, error_size,
                "generated extraction did not reveal after its payload");
        expected_mask = CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_PACKAGE;
        if (contract->completed_mask != expected_mask ||
            !goal_lifecycle_roundtrip(&ordered))
            return contract_test_fail(
                error, error_size,
                "ordered generated goals did not survive save v17");
        result.canonical_roundtrips++;
    }
    {
        enum { DEPENDENCY_MISSION = 4 };
        game_state dependency;
        const chum_dialogue *dialogue;
        int choice_index = -1;
        int choice;
        if (!prepare_contract_test_game(&dependency))
            return contract_test_fail(
                error, error_size,
                "authored dependency setup failed");
        dependency.mission_stage = DEPENDENCY_MISSION;
        dependency.mode = GAME_MODE_DIALOGUE;
        dependency.dialogue_id = DEPENDENCY_MISSION;
        dialogue = game_content_dialogue(DEPENDENCY_MISSION);
        for (choice = 0;
             dialogue && (size_t)choice < dialogue->choice_count;
             ++choice) {
            const chum_dialogue_choice *candidate =
                &dialogue->choices[choice];
            if (candidate->starts_contract &&
                game_dialogue_choice_visible(&dependency, candidate) &&
                game_dialogue_choice_available(
                    &dependency, candidate, NULL, 0u)) {
                choice_index = choice;
                break;
            }
        }
        if (choice_index < 0 ||
            game_dialogue_choose(&dependency, choice_index) ==
                GAME_EVENT_NONE)
            return contract_test_fail(
                error, error_size,
                "authored dependency contract did not start");
        game_contract_story_objective(
            &dependency,
            CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_PROTECT,
            CHUM_OUTCOME_QUIET);
        if (game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 1) !=
                CHUM_GOAL_SUCCESS ||
            game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 2) !=
                CHUM_GOAL_STARTED ||
            game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 3) !=
                CHUM_GOAL_HIDDEN ||
            game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 4) !=
                CHUM_GOAL_HIDDEN)
            return contract_test_fail(
                error, error_size,
                "authored completed goal bypassed its dependency");
        if (game_contract_complete_story(
                &dependency, CHUM_OUTCOME_QUIET) >= 0 ||
            dependency.story_contract.state != CHUM_CONTRACT_ACTIVE ||
            dependency.story_contract.completed_mask !=
                (CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_PROTECT))
            return contract_test_fail(
                error, error_size,
                "authored settlement bypassed an unresolved predecessor");
        if (!goal_lifecycle_roundtrip(&dependency))
            return contract_test_fail(
                error, error_size,
                "authored dependency state did not survive save v17");
        result.canonical_roundtrips++;
        game_contract_story_objective(
            &dependency, CHUM_OBJECTIVE_COMBAT, CHUM_OUTCOME_QUIET);
        if (game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 2) !=
                CHUM_GOAL_SUCCESS ||
            game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 3) !=
                CHUM_GOAL_SUCCESS ||
            game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 4) !=
                CHUM_GOAL_STARTED)
            return contract_test_fail(
                error, error_size,
                "authored dependency did not reveal in chain order");
        if (game_contract_complete_story(
                &dependency, CHUM_OUTCOME_QUIET) < 0 ||
            dependency.story_contract.state != CHUM_CONTRACT_SETTLED ||
            game_story_goal_status(
                &dependency, DEPENDENCY_MISSION, 4) !=
                CHUM_GOAL_SUCCESS)
            return contract_test_fail(
                error, error_size,
                "authored extraction did not settle the completed chain");
    }
    {
        game_state failed;
        chum_contract *contract;
        int goal_count;
        int goal_index;
        if (!prepare_contract_test_game(&failed) ||
            !game_contract_generate(&failed, UINT32_C(19)))
            return contract_test_fail(
                error, error_size, "failed-goal setup failed");
        contract = &failed.generated_contract;
        failed.area_id =
            (contract->target_area + 1) % CHUM_DISTRICT_COUNT;
        if (game_contract_negotiate(&failed, false) == GAME_EVENT_NONE ||
            game_contract_accept(&failed) == GAME_EVENT_NONE ||
            game_contract_activate(&failed) == GAME_EVENT_NONE ||
            game_contract_record_objective(
                &failed, CHUM_OBJECTIVE_ARRIVE,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
            game_contract_resolve(
                &failed, CHUM_CONTRACT_PARTIAL,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE)
            return contract_test_fail(
                error, error_size, "partial-goal transition failed");
        goal_count = game_contract_goal_count(&failed, contract);
        for (goal_index = 0; goal_index < goal_count; ++goal_index) {
            chum_goal_view view;
            if (!game_contract_goal_view(
                    &failed, contract, goal_index, &view))
                return contract_test_fail(
                    error, error_size, "partial-goal view failed");
            if (view.trigger == CHUM_GOAL_TRIGGER_ARRIVE) {
                if (view.status != CHUM_GOAL_SUCCESS)
                    return contract_test_fail(
                        error, error_size,
                        "completed goal regressed after partial result");
            } else if (view.status != CHUM_GOAL_FAILURE) {
                return contract_test_fail(
                    error, error_size,
                    "unresolved partial goal did not fail explicitly");
            } else {
                result.failure_checks++;
            }
        }
    }
    result.hash = hash;
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}
