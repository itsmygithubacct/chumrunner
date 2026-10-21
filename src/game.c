/*
 * Core simulation: shared names and tables, feedback state, utilities,
 * state initialization, the fixed-step update, and top-level controls.
 */

#include "game_internal.h"

static const char *const CREW_NAMES[CHUM_CREW_COUNT] = {
    "ROOK", "CIPHER", "PATCH"
};

static const char *const CREW_ROLES[CHUM_CREW_COUNT] = {
    "STREET SAMURAI", "DECKER", "RIGGER"
};

static const char *const CREW_ACTIONS[CHUM_CREW_COUNT] = {
    "RAZOR BURST", "GHOST HACK", "DRONE SWARM"
};

static const char *const ATTRIBUTE_NAMES[CHUM_ATTRIBUTE_COUNT] = {
    "POWER", "GRIT", "REFLEX", "LOGIC", "WILL", "PRESENCE"
};

static const char *const SKILL_NAMES[CHUM_SKILL_COUNT] = {
    "FIREARMS", "CLOSE COMBAT", "MATRIX", "SOCIAL", "SECURITY", "MAGIC"
};

const chum_attribute SKILL_ATTRIBUTES[CHUM_SKILL_COUNT] = {
    CHUM_ATTRIBUTE_REFLEX,
    CHUM_ATTRIBUTE_POWER,
    CHUM_ATTRIBUTE_LOGIC,
    CHUM_ATTRIBUTE_PRESENCE,
    CHUM_ATTRIBUTE_REFLEX,
    CHUM_ATTRIBUTE_WILL
};

static const char *const DERIVED_STAT_NAMES[CHUM_DERIVED_STAT_COUNT] = {
    "PHYSICAL MAX",
    "STUN MAX",
    "INITIATIVE",
    "DEFENSE",
    "FIREARMS",
    "CLOSE COMBAT",
    "MATRIX",
    "SOCIAL",
    "SECURITY",
    "MAGIC"
};

static const char *const
DERIVED_STAT_ABBREVIATIONS[CHUM_DERIVED_STAT_COUNT] = {
    "PHYS", "STUN", "INIT", "DEF", "FIRE",
    "CLOSE", "MATRIX", "SOCIAL", "SEC", "MAGIC"
};

static const char *const DERIVED_STAT_FORMULAS[CHUM_DERIVED_STAT_COUNT] = {
    "40 + GRT*8 + POW*4 + RESILIENCE*3",
    "8 + WIL*2 + RESILIENCE",
    "RFX*2 + LOG + REFLEX AUGMENT",
    "RFX + GRT + SECURITY + REFLEX/SENSOR AUG",
    "RFX + FIREARMS*2 + REFLEX AUGMENT",
    "POW + CLOSE*2 + REFLEX AUGMENT",
    "LOG + MATRIX*2 + MATRIX AUGMENT",
    "PRE + SOCIAL*2",
    "RFX + SECURITY*2 + CONTROL/SENSOR AUG",
    "MAX(0,WIL + MAGIC*2 - STRAIN*2 - SUSTAIN*2)"
};

static const char *const DERIVED_STAT_PURPOSES[CHUM_DERIVED_STAT_COUNT] = {
    "Sets maximum physical condition.",
    "Sets maximum Stun condition.",
    "Shows readiness for turn-order planning.",
    "Reduces incoming physical damage.",
    "Drives firearm accuracy, damage, and route checks.",
    "Drives melee damage, restraint, and route checks.",
    "Drives program success, attack, and feedback.",
    "Drives dialogue choices and contract leverage.",
    "Drives stealth, sensors, locks, and technical routes.",
    "Drives spell force and resistance; strain lowers it."
};

const char *game_crew_name(int index)
{
    return index >= 0 && index < CHUM_CREW_COUNT ? CREW_NAMES[index] : "?";
}

const char *game_crew_member_name(const game_state *game, int index)
{
    const chum_recruitable_runner *runner;
    int runner_id;
    if (!game || index < 0 || index >= CHUM_CREW_COUNT)
        return game_crew_name(index);
    runner_id = game->crew_runner_ids[index];
    runner = game_content_recruitable_runner(runner_id);
    return runner ? runner->name : game_crew_name(index);
}

const char *game_crew_member_specialty(const game_state *game, int index)
{
    const chum_recruitable_runner *runner;
    int runner_id;
    if (!game || index < 0 || index >= CHUM_CREW_COUNT)
        return game_crew_role_name(index);
    runner_id = game->crew_runner_ids[index];
    runner = game_content_recruitable_runner(runner_id);
    return runner ? runner->specialty : game_crew_role_name(index);
}

const char *game_crew_role_name(int index)
{
    return index >= 0 && index < CHUM_CREW_COUNT ? CREW_ROLES[index] : "?";
}

const char *game_crew_role_action(int index)
{
    return index >= 0 && index < CHUM_CREW_COUNT ? CREW_ACTIONS[index] : "?";
}

const char *game_recruit_route_name(chum_recruit_route route)
{
    static const char *const names[CHUM_RECRUIT_ROUTE_COUNT] = {
        "PHYSICAL", "SOCIAL", "TECHNICAL", "MAGIC"
    };
    return route >= CHUM_RECRUIT_ROUTE_PHYSICAL &&
           route < CHUM_RECRUIT_ROUTE_COUNT ?
           names[(int)route] : "?";
}

const char *game_status_name(chum_status status)
{
    static const char *const names[] = {
        "CLEAR", "MARKED", "JAMMED", "BURNING", "SUPPRESSED"
    };
    return status >= CHUM_STATUS_CLEAR && status <= CHUM_STATUS_SUPPRESSED ?
           names[(int)status] : "?";
}

const char *game_attribute_name(chum_attribute attribute)
{
    return attribute >= CHUM_ATTRIBUTE_POWER &&
           attribute <= CHUM_ATTRIBUTE_PRESENCE ?
           ATTRIBUTE_NAMES[(int)attribute] : "?";
}

const char *game_skill_name(chum_skill skill)
{
    return skill >= CHUM_SKILL_FIREARMS && skill <= CHUM_SKILL_MAGIC ?
           SKILL_NAMES[(int)skill] : "?";
}

const char *game_derived_stat_name(chum_derived_stat stat)
{
    return stat >= CHUM_DERIVED_PHYSICAL_MAX &&
           stat <= CHUM_DERIVED_MAGIC ?
           DERIVED_STAT_NAMES[(int)stat] : "?";
}

const char *game_derived_stat_abbreviation(chum_derived_stat stat)
{
    return stat >= CHUM_DERIVED_PHYSICAL_MAX &&
           stat <= CHUM_DERIVED_MAGIC ?
           DERIVED_STAT_ABBREVIATIONS[(int)stat] : "?";
}

const char *game_derived_stat_formula(chum_derived_stat stat)
{
    return stat >= CHUM_DERIVED_PHYSICAL_MAX &&
           stat <= CHUM_DERIVED_MAGIC ?
           DERIVED_STAT_FORMULAS[(int)stat] : "?";
}

const char *game_derived_stat_purpose(chum_derived_stat stat)
{
    return stat >= CHUM_DERIVED_PHYSICAL_MAX &&
           stat <= CHUM_DERIVED_MAGIC ?
           DERIVED_STAT_PURPOSES[(int)stat] : "?";
}

const char *game_runner_state_name(chum_runner_state state)
{
    static const char *const names[] = {
        "ACTIVE", "AVAILABLE", "RECOVERING", "INCAPACITATED",
        "CAPTURED", "LOST"
    };
    return state >= CHUM_RUNNER_ACTIVE &&
           state <= CHUM_RUNNER_LOST ?
           names[(int)state] : "?";
}

const char *game_roster_loss_mode_name(chum_roster_loss_mode mode)
{
    static const char *const names[] = {
        "RECOVERY", "PERMANENT"
    };
    return mode >= CHUM_ROSTER_LOSS_RECOVERY &&
           mode <= CHUM_ROSTER_LOSS_PERMANENT ?
           names[(int)mode] : "?";
}

const char *game_posture_name(chum_runner_posture posture)
{
    static const char *const names[] = {
        "HOLD", "FOLLOW", "AGGRESSIVE"
    };
    return posture >= CHUM_POSTURE_HOLD &&
           posture <= CHUM_POSTURE_AGGRESSIVE ?
           names[(int)posture] : "?";
}

const char *game_runner_retreat_rule_name(chum_runner_retreat_rule rule)
{
    static const char *const names[] = {
        "HEALTH", "PRESSURE", "ISOLATION"
    };
    return rule >= CHUM_RETREAT_HEALTH &&
           rule <= CHUM_RETREAT_ISOLATION ?
           names[(int)rule] : "?";
}

const char *game_runner_ai_action_name(chum_runner_ai_action action)
{
    static const char *const names[] = {
        "NONE", "OVERWATCH", "REGROUP", "ADVANCE", "WITHDRAW", "FIRE"
    };
    return action >= CHUM_RUNNER_AI_NONE &&
           action <= CHUM_RUNNER_AI_FIRE ?
           names[(int)action] : "?";
}

const chum_runner_ai_profile *game_authored_runner_ai_profile(
    int runner_id)
{
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    return runner ?
        game_content_runner_ai_profile(runner->ai_profile_id) : NULL;
}

const chum_runner_ai_profile *game_generate_runner_ai_profile(
    uint32_t seed)
{
    return game_content_runner_ai_profile(
        (int)(seed % CHUM_RUNNER_AI_PROFILE_COUNT));
}

const chum_runner_ai_profile *crew_runner_ai_profile(
    const game_state *game, int crew_index)
{
    const chum_recruitable_runner *runner;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return NULL;
    if (crew_index == 0) {
        const chum_starter_archetype *archetype =
            game_content_starter_archetype(game->starter_archetype);
        if (archetype)
            return game_content_runner_ai_profile(
                archetype->ai_profile_id);
    }
    runner = game_content_recruitable_runner(
        game->crew_runner_ids[crew_index]);
    return runner ?
        game_content_runner_ai_profile(runner->ai_profile_id) :
        game_authored_runner_ai_profile(
            game->crew_runner_ids[crew_index]);
}

void reset_runner_ai_postures(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_runner_ai_profile *profile =
            crew_runner_ai_profile(game, index);
        game->crew_posture[index] = profile ?
            profile->default_posture :
            (index == 0 ? CHUM_POSTURE_HOLD : CHUM_POSTURE_FOLLOW);
    }
}

const char *game_alert_name(chum_alert_level alert)
{
    static const char *const names[] = {
        "UNAWARE", "SUSPICIOUS", "ALARMED", "LOCKDOWN"
    };
    return alert >= CHUM_ALERT_UNAWARE && alert <= CHUM_ALERT_LOCKDOWN ?
           names[(int)alert] : "?";
}

const char *game_facility_route_name(chum_facility_route route)
{
    static const char *const names[] = {
        "NONE", "UNNOTICED", "NEGOTIATED", "MATRIX-ASSISTED",
        "TACTICAL", "ESCAPED", "FAILED", "TECHNICAL", "MAGICAL"
    };
    return route >= CHUM_FACILITY_NONE && route <= CHUM_FACILITY_MAGICAL ?
           names[(int)route] : "?";
}

const char *game_weapon_role_name(chum_weapon_role role)
{
    static const char *const names[] = {
        "MELEE", "SIDEARM", "AUTOMATIC", "LONG-RANGE", "AREA",
        "NONLETHAL"
    };
    return role >= CHUM_WEAPON_MELEE && role <= CHUM_WEAPON_NONLETHAL ?
           names[(int)role - 1] : "?";
}

const char *game_spell_role_name(chum_spell_role role)
{
    static const char *const names[] = {
        "OFFENSIVE", "DEFENSIVE", "HEALING",
        "DETECTION", "CONCEALMENT", "MANIPULATION"
    };
    return role >= CHUM_SPELL_OFFENSIVE &&
           role <= CHUM_SPELL_MANIPULATION ?
           names[(int)role] : "?";
}

const char *game_program_role_name(chum_program_role role)
{
    static const char *const names[] = {
        "ATTACK", "DEFENSE", "MASKING", "SENSING", "UTILITY"
    };
    return role >= CHUM_PROGRAM_ATTACK && role <= CHUM_PROGRAM_UTILITY ?
           names[(int)role] : "?";
}

const char *game_matrix_objective_name(chum_matrix_objective_kind kind)
{
    static const char *const names[] = {
        "RETRIEVE", "UPLOAD", "ALTER", "UNLOCK",
        "OPERATE", "DISABLE", "MAP", "EVADE"
    };
    return kind >= CHUM_MATRIX_RETRIEVE && kind <= CHUM_MATRIX_EVADE ?
           names[(int)kind] : "?";
}

const char *game_matrix_trace_stage_name(chum_matrix_trace_stage stage)
{
    static const char *const names[] = {
        "CLEAR", "ACQUIRING", "ESCALATED", "LOCKED", "RESOLVED"
    };
    return stage >= CHUM_TRACE_CLEAR && stage <= CHUM_TRACE_RESOLVED ?
           names[(int)stage] : "?";
}

const char *game_special_feedback_kind_name(
    chum_special_feedback_kind kind)
{
    static const char *const names[] = {
        "NONE", "SPELL", "CYBERWARE", "COOLDOWN",
        "IMPACT", "RELOAD", "SUPPORT", "MATRIX_TRAVEL", "MATRIX_ICE"
    };
    return kind >= CHUM_SPECIAL_FEEDBACK_NONE &&
           kind <= CHUM_SPECIAL_FEEDBACK_MATRIX_ICE ?
           names[(int)kind] : "?";
}

const char *game_special_feedback_outcome_name(
    chum_special_feedback_outcome outcome)
{
    static const char *const names[] = {
        "APPLIED", "RESISTED", "BLOCKED"
    };
    return outcome >= CHUM_SPECIAL_APPLIED &&
           outcome <= CHUM_SPECIAL_BLOCKED ?
           names[(int)outcome] : "?";
}

uint32_t audio_cue_bit(game_audio_cue cue)
{
    return cue >= GAME_AUDIO_CONFIRM &&
           (uint32_t)cue < GAME_AUDIO_CUE_COUNT &&
           (uint32_t)cue < GAME_AUDIO_EVENT_MASK_BITS ?
           UINT32_C(1) << (unsigned int)cue : 0u;
}

uint32_t game_audio_mask_for_event(
    const game_state *game, game_event event)
{
    uint32_t mask = 0u;
    if (event == GAME_EVENT_CONFIRM)
        mask = audio_cue_bit(GAME_AUDIO_CONFIRM);
    else if (event == GAME_EVENT_ENCOUNTER)
        mask = audio_cue_bit(GAME_AUDIO_ENCOUNTER);
    else if (event == GAME_EVENT_SAVE)
        mask = audio_cue_bit(GAME_AUDIO_SAVE);
    else if (event == GAME_EVENT_ATTACK)
        mask = audio_cue_bit(GAME_AUDIO_ATTACK);
    else if (event == GAME_EVENT_HIT)
        mask = audio_cue_bit(GAME_AUDIO_HIT);
    else if (event == GAME_EVENT_MATRIX)
        mask = audio_cue_bit(GAME_AUDIO_MATRIX);
    else if (event == GAME_EVENT_MATRIX_SUCCESS)
        mask = audio_cue_bit(GAME_AUDIO_MATRIX_SUCCESS);
    else if (event == GAME_EVENT_TRACE)
        mask = audio_cue_bit(GAME_AUDIO_TRACE);
    else if (event == GAME_EVENT_REWARD)
        mask = audio_cue_bit(GAME_AUDIO_REWARD);
    else if (event == GAME_EVENT_CINEMATIC)
        mask = audio_cue_bit(GAME_AUDIO_DIALOGUE);
    else if (event == GAME_EVENT_MELEE)
        mask = audio_cue_bit(GAME_AUDIO_MELEE);
    else if (event == GAME_EVENT_MELEE_HIT)
        mask = audio_cue_bit(GAME_AUDIO_MELEE) |
               audio_cue_bit(GAME_AUDIO_HIT);

    if (!game || game->special_feedback.ticks <= 0) return mask;
    if (game->special_feedback.kind == CHUM_SPECIAL_FEEDBACK_SPELL &&
        (event == GAME_EVENT_ATTACK || event == GAME_EVENT_HIT)) {
        mask = audio_cue_bit(GAME_AUDIO_MAGIC_CAST) |
               audio_cue_bit(GAME_AUDIO_MAGIC_DRAIN) |
               audio_cue_bit(
                   game->special_feedback.outcome ==
                           CHUM_SPECIAL_RESISTED ?
                   GAME_AUDIO_MAGIC_RESIST :
                   GAME_AUDIO_MAGIC_IMPACT);
    } else if (
        game->special_feedback.kind == CHUM_SPECIAL_FEEDBACK_CYBERWARE &&
        (event == GAME_EVENT_ATTACK || event == GAME_EVENT_HIT)) {
        mask |= audio_cue_bit(GAME_AUDIO_CYBERWARE_ACTIVATE);
    } else if (
        game->special_feedback.kind == CHUM_SPECIAL_FEEDBACK_COOLDOWN &&
        (event == GAME_EVENT_CONFIRM || event == GAME_EVENT_MATRIX ||
         event == GAME_EVENT_MATRIX_SUCCESS || event == GAME_EVENT_TRACE)) {
        if (game->special_feedback.outcome == CHUM_SPECIAL_BLOCKED)
            mask = audio_cue_bit(GAME_AUDIO_COOLDOWN);
        else
            mask |= audio_cue_bit(GAME_AUDIO_COOLDOWN);
    }
    return mask;
}

static uint32_t message_digest(const char *message)
{
    uint32_t hash = UINT32_C(2166136261);
    for (; *message != '\0'; ++message) {
        hash ^= (uint8_t)*message;
        hash *= UINT32_C(16777619);
    }
    return hash;
}

static void stamp_message(game_state *game)
{
    game->message_digest = message_digest(game->message);
    game->message_tick = game->tick;
}

void set_message(game_state *game, const char *message)
{
    if (!game) return;
    (void)snprintf(game->message, sizeof game->message, "%s", message);
    stamp_message(game);
}

bool game_message_visible(const game_state *game)
{
    uint32_t hold;
    if (!game || game->message[0] == '\0') return false;
    if (game->mode != GAME_MODE_WORLD ||
        message_digest(game->message) != game->message_digest)
        return true;
    hold = CHUM_MESSAGE_HOLD_TICKS +
        CHUM_MESSAGE_HOLD_TICKS_PER_CHARACTER *
        (uint32_t)strlen(game->message);
    if (game->accessibility_text_speed == GAME_TEXT_SPEED_SLOW)
        hold *= 2u;
    return game->tick - game->message_tick < hold;
}

void clear_special_feedback(game_state *game)
{
    if (!game) return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_NONE,
        CHUM_SPECIAL_APPLIED,
        0, -1, -1, -1, 0, 0, 0, 0
    };
}

bool special_feedback_valid(const game_state *game)
{
    const chum_special_feedback *feedback;
    if (!game) return false;
    feedback = &game->special_feedback;
    if (feedback->ticks < 0 ||
        feedback->ticks > CHUM_SPECIAL_FEEDBACK_TICKS)
        return false;
    if (feedback->ticks == 0)
        return feedback->kind == CHUM_SPECIAL_FEEDBACK_NONE &&
               feedback->outcome == CHUM_SPECIAL_APPLIED &&
               feedback->actor == -1 && feedback->target == -1 &&
               feedback->source_id == -1 && feedback->force == 0 &&
               feedback->resistance == 0 && feedback->drain == 0 &&
               feedback->cooldown == 0;
    if (feedback->kind < CHUM_SPECIAL_FEEDBACK_SPELL ||
        feedback->kind > CHUM_SPECIAL_FEEDBACK_MATRIX_ICE ||
        feedback->outcome < CHUM_SPECIAL_APPLIED ||
        feedback->outcome > CHUM_SPECIAL_BLOCKED ||
        feedback->actor < 0 ||
        feedback->actor >= CHUM_CREW_COUNT + CHUM_ENEMY_MAX ||
        feedback->target < -1 || feedback->target >= CHUM_ENEMY_MAX ||
        feedback->force < 0 || feedback->resistance < 0 ||
        feedback->drain < 0 || feedback->cooldown < 0 ||
        feedback->cooldown > 99)
        return false;
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_SPELL)
        return feedback->actor < CHUM_CREW_COUNT &&
               feedback->source_id >= 0 &&
               feedback->source_id < CHUM_SPELL_COUNT &&
               feedback->force > 0 && feedback->drain > 0 &&
               feedback->cooldown == 0 &&
               feedback->outcome != CHUM_SPECIAL_BLOCKED;
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_CYBERWARE) {
        const chum_equipment *equipment =
            game_content_equipment(feedback->source_id);
        return feedback->actor < CHUM_CREW_COUNT && equipment &&
               equipment->slot == CHUM_SLOT_CYBERWARE &&
               equipment->cyberware_effect != CHUM_CYBERWARE_NONE &&
               feedback->force == equipment->power &&
               feedback->resistance == 0 &&
               feedback->drain == 0 &&
               feedback->cooldown == 0 &&
               feedback->outcome == CHUM_SPECIAL_APPLIED;
    }
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_COOLDOWN)
        return feedback->actor < CHUM_CREW_COUNT &&
               feedback->source_id >= CHUM_PROGRAM_SPOOF &&
               feedback->source_id <= CHUM_PROGRAM_PURGE &&
               feedback->target == -1 && feedback->resistance == 0 &&
               feedback->drain == 0 && feedback->cooldown > 0 &&
               (feedback->outcome == CHUM_SPECIAL_APPLIED ||
                feedback->outcome == CHUM_SPECIAL_BLOCKED);
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_IMPACT) {
        const chum_equipment *weapon =
            game_content_equipment(feedback->source_id);
        return game->mode == GAME_MODE_ENCOUNTER &&
               feedback->actor < CHUM_CREW_COUNT &&
               feedback->target >= 0 &&
               feedback->target < game->enemy_count && weapon &&
               weapon->slot == CHUM_SLOT_WEAPON &&
               feedback->force > 0 && feedback->drain == 0 &&
               feedback->cooldown == 0 &&
               feedback->outcome == CHUM_SPECIAL_APPLIED;
    }
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_RELOAD) {
        bool source_valid;
        if (feedback->actor < CHUM_CREW_COUNT) {
            const chum_equipment *weapon =
                game_content_equipment(feedback->source_id);
            source_valid = weapon && weapon->slot == CHUM_SLOT_WEAPON;
        } else {
            source_valid =
                feedback->actor - CHUM_CREW_COUNT < game->enemy_count &&
                game_content_enemy(feedback->source_id) != NULL;
        }
        return game->mode == GAME_MODE_ENCOUNTER &&
               source_valid && feedback->target == -1 &&
               feedback->force > 0 && feedback->resistance == 0 &&
               feedback->drain == 0 && feedback->cooldown == 0 &&
               feedback->outcome == CHUM_SPECIAL_APPLIED;
    }
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL)
        return game->mode == GAME_MODE_MATRIX &&
               feedback->actor == game->matrix_operator &&
               feedback->actor < CHUM_CREW_COUNT &&
               feedback->target >= -1 &&
               feedback->target < CHUM_MATRIX_ICE_COUNT &&
               feedback->source_id >= 0 && feedback->source_id < 4 &&
               feedback->force == 0 && feedback->resistance == 0 &&
               feedback->drain == 0 && feedback->cooldown == 0 &&
               feedback->outcome == CHUM_SPECIAL_APPLIED;
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_MATRIX_ICE)
        return game->mode == GAME_MODE_MATRIX &&
               feedback->actor == game->matrix_operator &&
               feedback->actor < CHUM_CREW_COUNT &&
               feedback->target == -1 &&
               feedback->source_id >= 0 &&
               feedback->source_id < CHUM_MATRIX_ICE_COUNT &&
               feedback->force >= CHUM_MATRIX_VISUAL_ENTRANCE &&
               feedback->force <= CHUM_MATRIX_VISUAL_BLOCK &&
               feedback->resistance == 0 && feedback->drain == 0 &&
               feedback->cooldown == 0 &&
               feedback->outcome == CHUM_SPECIAL_APPLIED;
    return game->mode == GAME_MODE_ENCOUNTER &&
           feedback->actor >= CHUM_CREW_COUNT &&
           feedback->actor - CHUM_CREW_COUNT < game->enemy_count &&
           feedback->target >= 0 &&
           feedback->target < game->enemy_count &&
           feedback->source_id == -1 &&
           feedback->force > 0 && feedback->resistance == 0 &&
           feedback->drain == 0 && feedback->cooldown == 0 &&
           feedback->outcome == CHUM_SPECIAL_APPLIED;
}

int special_feedback_enemy_actor(int enemy_index)
{
    return CHUM_CREW_COUNT + enemy_index;
}

void start_impact_feedback(
    game_state *game, int crew_index, int enemy_index, int force)
{
    const chum_enemy *enemy;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        enemy_index < 0 || enemy_index >= game->enemy_count ||
        force <= 0)
        return;
    enemy = &game->enemies[enemy_index];
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_IMPACT,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        crew_index,
        enemy_index,
        game->crew[crew_index].weapon_id,
        force,
        enemy->armor,
        0,
        0
    };
}

void start_reload_feedback(
    game_state *game, int actor, int source_id, int loaded)
{
    if (!game || loaded <= 0) return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_RELOAD,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        actor,
        -1,
        source_id,
        loaded,
        0,
        0,
        0
    };
}

void start_support_feedback(
    game_state *game, int healer_index, int target_index, int restored)
{
    if (!game || healer_index < 0 ||
        healer_index >= game->enemy_count ||
        target_index < 0 || target_index >= game->enemy_count ||
        restored <= 0)
        return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SUPPORT,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        special_feedback_enemy_actor(healer_index),
        target_index,
        -1,
        restored,
        0,
        0,
        0
    };
}

void clear_standard_attack(game_state *game)
{
    if (!game) return;
    game->standard_attack_ticks = 0;
    game->standard_attack_actor = -1;
    game->standard_attack_target = -1;
    game->standard_aim_actor = -1;
    game->standard_aim_target = -1;
}

void clear_enemy_attack(game_state *game)
{
    if (!game) return;
    game->enemy_attack_ticks = 0;
    game->enemy_attack_actor = -1;
    game->enemy_attack_target = -1;
    game->enemy_attack_damage = 0;
}

void game_standard_attack_cancel(game_state *game)
{
    clear_standard_attack(game);
}

bool game_standard_attack_melee_target(const game_state *game,
                                       int *enemy_index)
{
    int decoded;
    if (!game ||
        game->standard_attack_target >= -1 ||
        game->standard_attack_target < -(CHUM_ENEMY_MAX + 1))
        return false;
    decoded = -(game->standard_attack_target + 2);
    if (decoded < 0 || decoded >= game->enemy_count) return false;
    if (enemy_index) *enemy_index = decoded;
    return true;
}

bool fail_test(char *error, size_t error_size, const char *message)
{
    if (error && error_size) (void)snprintf(error, error_size, "%s", message);
    return false;
}

int settle_completed_story_for_test(
    game_state *game, chum_contract_outcome outcome)
{
    if (!game || game->story_contract.state != CHUM_CONTRACT_ACTIVE)
        return -1;
    game_contract_story_objective(
        game,
        game->story_contract.objective_mask &
            ~((uint32_t)CHUM_OBJECTIVE_EXTRACT),
        CHUM_OUTCOME_NONE);
    return game_contract_complete_story(game, outcome);
}

int minimum_int(int left, int right)
{
    return left < right ? left : right;
}

int maximum_int(int left, int right)
{
    return left > right ? left : right;
}

int absolute_int(int value)
{
    return value < 0 ? -value : value;
}

uint32_t next_random(game_state *game)
{
    uint32_t value = game->rng;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->rng = value ? value : UINT32_C(0x6d2b79f5);
    return game->rng;
}

int clamp_int(int value, int minimum, int maximum)
{
    return minimum_int(maximum_int(value, minimum), maximum);
}

static const int LOYALTY_EVENT_DELTAS[CHUM_LOYALTY_EVENT_COUNT] = {
    1,  /* paid contract */
    -1, /* abandoned while down */
    -2, /* harmed by a teammate */
    1,  /* successful repeatable run */
    -1, /* partial repeatable run */
    -2, /* failed repeatable run */
    0,  /* authored dialogue delta */
    -1  /* dismissal */
};

int loyalty_event_delta(chum_loyalty_event event,
                               int authored_delta)
{
    if (event < CHUM_LOYALTY_PAY ||
        event >= CHUM_LOYALTY_EVENT_COUNT)
        return 0;
    if (event == CHUM_LOYALTY_DIALOGUE)
        return authored_delta >= -5 && authored_delta <= 5 ?
               authored_delta : 0;
    return authored_delta == 0 ? LOYALTY_EVENT_DELTAS[(int)event] : 0;
}

chum_loyalty_band game_loyalty_band_for(int loyalty)
{
    if (loyalty <= 2) return CHUM_LOYALTY_STRAINED;
    if (loyalty <= 6) return CHUM_LOYALTY_PROFESSIONAL;
    return CHUM_LOYALTY_TRUSTED;
}

const char *game_loyalty_band_name(chum_loyalty_band band)
{
    static const char *const names[] = {
        "STRAINED", "PROFESSIONAL", "TRUSTED"
    };
    return band >= CHUM_LOYALTY_STRAINED &&
           band <= CHUM_LOYALTY_TRUSTED ?
           names[(int)band] : "?";
}

int game_loyalty_change(game_state *game, int crew_index,
                        chum_loyalty_event event, int authored_delta)
{
    chum_crew_member *member;
    int before;
    int delta;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        event < CHUM_LOYALTY_PAY || event >= CHUM_LOYALTY_EVENT_COUNT)
        return 0;
    delta = loyalty_event_delta(event, authored_delta);
    member = &game->crew[crew_index];
    before = member->loyalty;
    member->loyalty = clamp_int(
        before + delta, 0, CHUM_MAX_LOYALTY);
    return member->loyalty - before;
}

int member_contract_cost(const chum_crew_member *member)
{
    int fee;
    if (!member) return -1;
    fee = maximum_int(0, member->fee);
    if (fee == 0) return 0;
    if (game_loyalty_band_for(member->loyalty) ==
            CHUM_LOYALTY_STRAINED)
        return fee + maximum_int(1, fee / 2);
    if (game_loyalty_band_for(member->loyalty) ==
            CHUM_LOYALTY_TRUSTED)
        return maximum_int(1, fee - maximum_int(1, fee / 5));
    return fee;
}

int game_runner_contract_cost(const game_state *game, int crew_index)
{
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return -1;
    return member_contract_cost(&game->crew[crew_index]);
}

int game_recruit_contract_cost(const game_state *game, int runner_id)
{
    return member_contract_cost(game_roster_member(game, runner_id));
}

int game_runner_recovery_cost(const game_state *game, int crew_index)
{
    const chum_crew_member *member;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return 0;
    member = &game->crew[crew_index];
    return maximum_int(40, member->fee / 2);
}

int game_runner_payroll_quote(const game_state *game, int crew_index)
{
    int contract_cost;
    if (!game || crew_index <= 0 || crew_index >= CHUM_CREW_COUNT ||
        game->crew[crew_index].runner_state != CHUM_RUNNER_ACTIVE)
        return 0;
    contract_cost = game_runner_contract_cost(game, crew_index);
    if (contract_cost <= 0) return 0;
    return maximum_int(
        CHUM_RUNNER_PAYROLL_MINIMUM,
        contract_cost / CHUM_RUNNER_PAYROLL_DIVISOR);
}

chum_roster_loss_mode game_roster_loss_mode_for(const game_state *game)
{
    return game &&
           (game->consequence_flags & CHUM_PERMANENT_LOSS_FLAG) != 0u ?
           CHUM_ROSTER_LOSS_PERMANENT : CHUM_ROSTER_LOSS_RECOVERY;
}

const chum_area *current_area(const game_state *game)
{
    return game_content_area(game ? game->area_id : -1);
}

const chum_area_visit *game_area_visit(
    const game_state *game, int area_id)
{
    const chum_area *area = game_content_area(area_id);
    size_t index;
    if (!game || !area) return NULL;
    for (index = 0u; index < area->visit_count; ++index) {
        const chum_area_visit *visit = &area->visits[index];
        if (game->mission_stage < visit->minimum_stage ||
            game->mission_stage > visit->maximum_stage)
            continue;
        if (visit->required_dialogue >= 0 &&
            game_dialogue_recorded_choice(
                game, visit->required_dialogue) !=
                visit->required_choice)
            continue;
        return visit;
    }
    return NULL;
}

const char *game_area_action_message(
    const game_state *game, const chum_area_action *action)
{
    const chum_area *area = current_area(game);
    const chum_area_visit *visit;
    size_t action_index;
    size_t message_index;
    if (!action) return NULL;
    if (!area) return action->message;
    visit = game_area_visit(game, game->area_id);
    if (!visit) return action->message;
    for (action_index = 0u;
         action_index < area->action_count; ++action_index)
        if (&area->actions[action_index] == action)
            break;
    if (action_index == area->action_count)
        return action->message;
    for (message_index = 0u;
         message_index < visit->action_message_count; ++message_index)
        if (visit->action_messages[message_index].action_index ==
            (int)action_index)
            return visit->action_messages[message_index].message;
    return action->message;
}

bool game_area_actor_visible(
    const game_state *game, int area_id, int x, int y)
{
    const chum_area *area = game_content_area(area_id);
    size_t index;
    if (!game || !area) return false;
    for (index = 0u; index < area->action_count; ++index) {
        const chum_area_action *action = &area->actions[index];
        if (action->x != x || action->y != y) continue;
        if (action->effect == CHUM_AREA_EFFECT_CONTACT)
            return true;
        if (action->effect == CHUM_AREA_EFFECT_DIALOGUE &&
            action->target_id == game->mission_stage)
            return true;
    }
    return false;
}

int game_player_world_position_x(const game_state *game)
{
    if (!game) return 0;
    return game->player_x * CHUM_WORLD_POSITION_SCALE +
           CHUM_WORLD_POSITION_SCALE / 2 + game->player_offset_x;
}

int game_player_world_position_y(const game_state *game)
{
    if (!game) return 0;
    return game->player_y * CHUM_WORLD_POSITION_SCALE +
           CHUM_WORLD_POSITION_SCALE / 2 + game->player_offset_y;
}

int encounter_actor_position(int cell, int offset)
{
    return cell * CHUM_WORLD_POSITION_SCALE +
           CHUM_WORLD_POSITION_SCALE / 2 + offset;
}

int game_crew_encounter_position_x(
    const game_state *game, int crew_index)
{
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return 0;
    return encounter_actor_position(
        game->crew[crew_index].battle_x,
        game->encounter_crew_offset_x[crew_index]);
}

int game_crew_encounter_position_y(
    const game_state *game, int crew_index)
{
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return 0;
    return encounter_actor_position(
        game->crew[crew_index].battle_y,
        game->encounter_crew_offset_y[crew_index]);
}

int game_enemy_encounter_position_x(
    const game_state *game, int enemy_index)
{
    if (!game || enemy_index < 0 || enemy_index >= CHUM_ENEMY_MAX)
        return 0;
    return encounter_actor_position(
        game->enemies[enemy_index].x,
        game->encounter_enemy_offset_x[enemy_index]);
}

int game_enemy_encounter_position_y(
    const game_state *game, int enemy_index)
{
    if (!game || enemy_index < 0 || enemy_index >= CHUM_ENEMY_MAX)
        return 0;
    return encounter_actor_position(
        game->enemies[enemy_index].y,
        game->encounter_enemy_offset_y[enemy_index]);
}

void clear_encounter_offsets(game_state *game)
{
    if (!game) return;
    (void)memset(
        game->encounter_crew_offset_x, 0,
        sizeof game->encounter_crew_offset_x);
    (void)memset(
        game->encounter_crew_offset_y, 0,
        sizeof game->encounter_crew_offset_y);
    (void)memset(
        game->encounter_enemy_offset_x, 0,
        sizeof game->encounter_enemy_offset_x);
    (void)memset(
        game->encounter_enemy_offset_y, 0,
        sizeof game->encounter_enemy_offset_y);
}

void sync_player_to_active_encounter(game_state *game)
{
    int crew_index;
    int position_x;
    int position_y;
    if (!game || game->mode != GAME_MODE_ENCOUNTER) return;
    crew_index = game->active_crew;
    if (crew_index < 0 || crew_index >= CHUM_CREW_COUNT) return;
    position_x = game_crew_encounter_position_x(game, crew_index);
    position_y = game_crew_encounter_position_y(game, crew_index);
    game->player_x = world_cell_for_position(position_x);
    game->player_y = world_cell_for_position(position_y);
    game->player_offset_x =
        position_x -
        game->player_x * CHUM_WORLD_POSITION_SCALE -
        CHUM_WORLD_POSITION_SCALE / 2;
    game->player_offset_y =
        position_y -
        game->player_y * CHUM_WORLD_POSITION_SCALE -
        CHUM_WORLD_POSITION_SCALE / 2;
}

void snap_player_position(game_state *game)
{
    if (!game) return;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    game->movement_held = 0;
}

int area_district_id(int area_id)
{
    const chum_area *area = game_content_area(area_id);
    return area ? area->district_id : -1;
}

int current_district_id(const game_state *game)
{
    return area_district_id(game ? game->area_id : -1);
}

void game_init(game_state *game)
{
    game_accessibility_settings accessibility;
    const chum_area *area;
    if (!game) return;
    (void)memset(game, 0, sizeof *game);
    game->area_id = 0;
    area = game_content_area(game->area_id);
    game->player_x = area ? area->entry_x : 2;
    game->player_y = area ? area->entry_y : 2;
    snap_player_position(game);
    game->credits = 75;
    game->rng = UINT32_C(0x0c11f00d);
    game->mode = GAME_MODE_WORLD;
    game->mission_id = -1;
    game->dialogue_id = -1;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->target_enemy = -1;
    game->matrix_program = CHUM_PROGRAM_SPOOF;
    game->matrix_return_mode = GAME_MODE_WORLD;
    game->matrix_operator = CHUM_ROLE_DECKER;
    clear_standard_attack(game);
    clear_enemy_attack(game);
    clear_special_feedback(game);
    game->cinematic_id = -1;
    game->cinematic_return_mode = GAME_MODE_WORLD;
    game->cinematic_journal_cursor = -1;
    game->interlude_id = -1;
    game->tutorial_complete = 1;
    game->character_crew = 0;
    game->economy_owner = 0;
    game->economy_section = CHUM_INVENTORY_ITEMS;
    game->vendor_id = -1;
    game->contact_mask =
        (UINT32_C(1) << 0) |
        (UINT32_C(1) << 8) |
        (UINT32_C(1) << 9) |
        (UINT32_C(1) << 10);
    (void)discover_district_contacts(game, game->area_id);
    game->map_mask = UINT32_C(1);
    game->terminal_section = CHUM_TERMINAL_ACTIVE;
    game->facility_area = -1;
    game->encounter_origin = CHUM_ENCOUNTER_WORLD;
    game_accessibility_settings_init(&accessibility);
    game_accessibility_apply(game, &accessibility);
    (void)apply_starter_archetype(game, CHUM_ARCHETYPE_IRON_JACKAL);
    initialize_recruitable_roster(game);
    reset_runner_ai_postures(game);
    game->inventory[0] = 1;
    game->inventory[2] = 1;
    game->stash_ammo[0] = game_content_ammo(0)->bundle;
    game->stash_ammo[1] = game_content_ammo(1)->bundle;
    game->stash_ammo[2] = game_content_ammo(2)->bundle;
    set_message(game, "Find Mara in Null Market. Every choice persists.");
}

void game_set_prompt_device(game_state *game, game_prompt_device device)
{
    if (!game ||
        device < GAME_PROMPT_KEYBOARD ||
        device > GAME_PROMPT_CONTROLLER)
        return;
    game->input_prompt_device = device;
}

void game_begin_new_game(game_state *game)
{
    if (!game) return;
    game_init(game);
    game->mode = GAME_MODE_NEW_GAME;
    game->tutorial_complete = 0;
    game->onboarding_page = 0;
    set_message(game,
                "Choose an archetype. Left/right changes the starting build.");
}

game_event game_new_game_select(game_state *game, int direction)
{
    int selected;
    const chum_starter_archetype *archetype;
    if (!game || game->mode != GAME_MODE_NEW_GAME ||
        game->onboarding_page != 0 || (direction != -1 && direction != 1))
        return GAME_EVENT_NONE;
    selected = (game->starter_archetype + direction +
                CHUM_STARTER_ARCHETYPE_COUNT) %
               CHUM_STARTER_ARCHETYPE_COUNT;
    if (!apply_starter_archetype(game, selected)) return GAME_EVENT_NONE;
    archetype = game_content_starter_archetype(selected);
    (void)snprintf(game->message, sizeof game->message,
                   "%s selected. Enter inspects the build.",
                   archetype ? archetype->name : "Archetype");
    return GAME_EVENT_CONFIRM;
}

game_event game_roster_loss_mode_select(
    game_state *game, chum_roster_loss_mode mode)
{
    if (!game || game->mode != GAME_MODE_NEW_GAME ||
        game->onboarding_page != 0 ||
        mode < CHUM_ROSTER_LOSS_RECOVERY ||
        mode > CHUM_ROSTER_LOSS_PERMANENT)
        return GAME_EVENT_NONE;
    if (mode == CHUM_ROSTER_LOSS_PERMANENT)
        game->consequence_flags |= CHUM_PERMANENT_LOSS_FLAG;
    else
        game->consequence_flags &= ~CHUM_PERMANENT_LOSS_FLAG;
    (void)snprintf(
        game->message, sizeof game->message,
        "Roster loss: %s. Downed companions %s on withdrawal.",
        game_roster_loss_mode_name(mode),
        mode == CHUM_ROSTER_LOSS_PERMANENT ?
        "can be lost permanently" : "leave a recovery lead");
    return GAME_EVENT_CONFIRM;
}

game_event game_new_game_confirm(game_state *game)
{
    if (!game || game->mode != GAME_MODE_NEW_GAME)
        return GAME_EVENT_NONE;
    if (game->onboarding_page < 2) {
        game->onboarding_page++;
        set_message(
            game,
            game->onboarding_page == 1 ?
            "Attributes feed every derived score; skills add focused leverage." :
            "Run the common drill with 1 Combat, 2 Matrix, or 3 Magic.");
        return GAME_EVENT_CONFIRM;
    }
    set_message(game,
                "Choose a tutorial route: 1 Combat, 2 Matrix, or 3 Magic.");
    return GAME_EVENT_CONFIRM;
}

game_event game_tutorial_attempt(game_state *game,
                                 chum_tutorial_route route)
{
    chum_derived_stats derived;
    int score;
    const char *route_name;
    if (!game || game->mode != GAME_MODE_NEW_GAME ||
        game->onboarding_page != 2 ||
        route < CHUM_TUTORIAL_COMBAT || route > CHUM_TUTORIAL_MAGIC ||
        !game_derive_stats(&game->crew[0], &derived))
        return GAME_EVENT_NONE;
    score = route == CHUM_TUTORIAL_COMBAT ? derived.firearm_score :
            (route == CHUM_TUTORIAL_MATRIX ? derived.matrix_score :
                                             derived.magic_score);
    route_name = route == CHUM_TUTORIAL_COMBAT ? "combat" :
                 (route == CHUM_TUTORIAL_MATRIX ? "Matrix" : "magic");
    if (score < 15) {
        (void)snprintf(game->message, sizeof game->message,
                       "The %s route needs score 15; this build has %d.",
                       route_name, score);
        return GAME_EVENT_CONFIRM;
    }
    game->tutorial_complete = 1;
    game->onboarding_page = 0;
    game->mode = GAME_MODE_WORLD;
    (void)snprintf(game->message, sizeof game->message,
                   "%s drill passed at score %d. The first call is waiting.",
                   route_name, score);
    return game_cinematic_start(game, 0);
}

void game_update(game_state *game)
{
    int presentation_step = 1;
    int index;
    if (!game) return;
    game->tick++;
    if (game->flash_ticks > 0) game->flash_ticks--;
    if (game->mode == GAME_MODE_ENCOUNTER) {
        if (game->accessibility_battle_speed ==
            GAME_BATTLE_SPEED_DELIBERATE)
            presentation_step =
                (game->tick % UINT32_C(2)) == 0u ? 1 : 0;
        else if (game->accessibility_battle_speed ==
                 GAME_BATTLE_SPEED_FAST)
            presentation_step = 3;
    }
    if (game->standard_attack_ticks > 0) {
        game->standard_attack_ticks = maximum_int(
            0, game->standard_attack_ticks - presentation_step);
        if (game->standard_attack_ticks == 0)
            clear_standard_attack(game);
    }
    if (game->enemy_attack_ticks > 0) {
        game->enemy_attack_ticks = maximum_int(
            0, game->enemy_attack_ticks - presentation_step);
        if (game->enemy_attack_ticks == 0)
            clear_enemy_attack(game);
    }
    if (game->special_feedback.ticks > 0) {
        game->special_feedback.ticks = maximum_int(
            0, game->special_feedback.ticks - presentation_step);
        if (game->special_feedback.ticks == 0)
            clear_special_feedback(game);
    }
    if (game->walk_ticks > 0u) {
        game->walk_ticks--;
        game->walk_phase++;
    }
    if (game->mode == GAME_MODE_WORLD)
        update_world_movement(game);
    else if (game->mode == GAME_MODE_ENCOUNTER) {
        update_encounter_motion_offsets(game);
        if (!game->combat_paused)
            update_encounter_movement(game);
        else
            game->movement_held = 0;
    } else
        game->movement_held = 0;
    if (game->mode == GAME_MODE_ENCOUNTER &&
        !game->combat_paused && enemies_alive(game)) {
        game->combat_cadence_ticks++;
        if (game->combat_cadence_ticks >=
            CHUM_COMBAT_CADENCE_TICKS)
            enemy_turn(game);
    }
    if (game->mode == GAME_MODE_CINEMATIC) {
        game->cinematic_elapsed_ticks++;
        if (game->cinematic_skip_held) {
            game->cinematic_skip_ticks++;
            if (game->cinematic_skip_ticks >= CHUM_CINEMATIC_SKIP_TICKS)
                (void)game_cinematic_skip(game);
        }
    }
    if ((game->mode == GAME_MODE_DIALOGUE ||
         game->mode == GAME_MODE_CINEMATIC ||
         game->mode == GAME_MODE_INTERLUDE) &&
        game->accessibility_text_ticks < UINT32_MAX)
        game->accessibility_text_ticks++;
    if (game->mode == GAME_MODE_WORLD && game->tick > 0u &&
        game->tick % UINT32_C(900) == 0u) {
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            if (member_conscious(&game->crew[index]))
                game->crew[index].edge = minimum_int(
                    game->crew[index].max_edge, game->crew[index].edge + 1);
    }
    /* The hold runs only in traversal and restarts on any new text,
     * including text written without set_message. */
    if (game->mode != GAME_MODE_WORLD ||
        message_digest(game->message) != game->message_digest)
        stamp_message(game);
}

game_event game_quick_action(game_state *game, chum_quick_action action)
{
    if (!game || action < CHUM_QUICK_WEAPON_CYCLE ||
        action > CHUM_QUICK_PROGRAM_SPIKE)
        return GAME_EVENT_NONE;
    if (action == CHUM_QUICK_WEAPON_CYCLE)
        return game->mode == GAME_MODE_WORLD ?
            game_cycle_loadout(game, CHUM_SLOT_WEAPON) :
            GAME_EVENT_NONE;
    if (action == CHUM_QUICK_ARMOR_CYCLE)
        return game->mode == GAME_MODE_WORLD ?
            game_cycle_loadout(game, CHUM_SLOT_ARMOR) :
            GAME_EVENT_NONE;
    if (action == CHUM_QUICK_SPELL_CYCLE)
        return game->mode == GAME_MODE_WORLD ||
               game->mode == GAME_MODE_ENCOUNTER ?
            game_spell_select(game, game->active_crew, 1) :
            GAME_EVENT_NONE;
    if (action == CHUM_QUICK_SPELL_CAST)
        return game->mode == GAME_MODE_ENCOUNTER ?
            game_spell_cast(game, game->active_crew) :
            GAME_EVENT_NONE;
    if (action == CHUM_QUICK_SPELL_RELEASE)
        return game->mode == GAME_MODE_WORLD ||
               game->mode == GAME_MODE_ENCOUNTER ?
            game_spell_release(game, game->active_crew) :
            GAME_EVENT_NONE;
    if (game->mode != GAME_MODE_MATRIX)
        return GAME_EVENT_NONE;
    if (action == CHUM_QUICK_PROGRAM_SPOOF)
        return game_matrix_action(game, CHUM_PROGRAM_SPOOF);
    if (action == CHUM_QUICK_PROGRAM_SLEAZE)
        return game_matrix_action(game, CHUM_PROGRAM_SLEAZE);
    return game_matrix_action(game, CHUM_PROGRAM_SPIKE);
}

game_event escape_encounter(game_state *game)
{
    int cost;
    int downed = 0;
    int index;
    bool secured;
    if (!game || game->mode != GAME_MODE_ENCOUNTER)
        return GAME_EVENT_NONE;
    secured = game->facility_objective_secured != 0;
    cost = 8 + (int)game->facility_alert * 4 +
           game->reinforcement_waves * 3 +
           game->escape_pressure * 2;
    if (game->encounter_origin == CHUM_ENCOUNTER_WORLD &&
        !facility_active(game) &&
        game->mission_id < 0 &&
        game->story_contract.state != CHUM_CONTRACT_ACTIVE &&
        game->generated_contract.state != CHUM_CONTRACT_ACTIVE)
        cost += game_campaign_encounter_pressure(game) * 4;
    game->credits = maximum_int(0, game->credits - cost);
    if (facility_active(game))
        game->escape_pressure++;
    game_advance_campaign_time(
        game, 1 + (game->facility_alert >= CHUM_ALERT_ALARMED ? 1 : 0));
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        if (member->runner_state != CHUM_RUNNER_INCAPACITATED)
            continue;
        downed++;
        (void)game_loyalty_change(
            game, index, CHUM_LOYALTY_ABANDONMENT, 0);
        member->hp = 0;
        member->stun = member->max_stun;
        member->recovery_runs = 0;
        if (index > 0 &&
            game_roster_loss_mode_for(game) ==
                CHUM_ROSTER_LOSS_PERMANENT) {
            member->runner_state = CHUM_RUNNER_LOST;
            member->availability = 0;
        } else {
            member->runner_state = CHUM_RUNNER_CAPTURED;
        }
        member->status = CHUM_STATUS_CLEAR;
        member->overwatch = 0;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
    }
    sync_player_to_active_encounter(game);
    game->movement_held = 0;
    game->mode = GAME_MODE_WORLD;
    clear_encounter_offsets(game);
    settle_player_on_walkable_world_cell(game);
    game->enemy_count = 0;
    game->target_enemy = -1;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->cover = 0;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    clear_standard_attack(game);
    clear_enemy_attack(game);
    if (facility_active(game)) {
        game->facility_route = CHUM_FACILITY_ESCAPED;
        game->facility_awareness = maximum_int(
            game->facility_awareness, CHUM_AWARENESS_ALARMED);
        game->facility_noise = maximum_int(game->facility_noise, 50);
        if (game->facility_alert < CHUM_ALERT_ALARMED)
            game->facility_alert = CHUM_ALERT_ALARMED;
        remember_facility_alert(game);
        remember_facility_route(game);
        game->stealth_mode = 0;
    }
    if (!secured && game->mission_phase == 2)
        game->mission_phase = 1;
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE) {
        if (secured &&
            (game->generated_contract.objective_mask &
             CHUM_OBJECTIVE_EXTRACT) != 0u)
            (void)game_contract_record_objective(
                game, CHUM_OBJECTIVE_EXTRACT, CHUM_OUTCOME_LOUD);
        if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
            game_contract_required_complete(
                &game->generated_contract))
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_SUCCESS, CHUM_OUTCOME_LOUD);
        else if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
                 (game->generated_contract.completed_mask &
                  game->generated_contract.objective_mask) != 0u)
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_PARTIAL, CHUM_OUTCOME_LOUD);
        else if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE)
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_FAILURE, CHUM_OUTCOME_LOUD);
    }
    (void)snprintf(
        game->message, sizeof game->message,
        "Escaped %s%s. Pursuit costs %d credits; alarm persists.",
        secured ? "with objective" : "empty-handed",
        downed > 0 ?
        (game_roster_loss_mode_for(game) ==
             CHUM_ROSTER_LOSS_PERMANENT ?
         ", leaving roster losses" : ", leaving a recovery lead") : "",
        cost);
    return GAME_EVENT_CONFIRM;
}

game_event game_back(game_state *game)
{
    if (!game) return GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_NEW_GAME) {
        if (game->onboarding_page > 0) {
            game->onboarding_page--;
            set_message(game, "Onboarding stepped back.");
            return GAME_EVENT_CONFIRM;
        }
        game->quit = true;
        return GAME_EVENT_NONE;
    }
    if (game->mode == GAME_MODE_CHARACTER) {
        game->mode = GAME_MODE_WORLD;
        set_message(game, "Character sheet closed; purchases remain final.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_SERVICES &&
        game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (game->mode == GAME_MODE_INVENTORY ||
        game->mode == GAME_MODE_VENDOR ||
        game->mode == GAME_MODE_SERVICES) {
        game->mode = GAME_MODE_WORLD;
        game->vendor_id = -1;
        set_message(game, "Preparation screen closed; all changes persist.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_TERMINAL) {
        game->mode = GAME_MODE_WORLD;
        set_message(game, "Pocket terminal closed; records remain current.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_CINEMATIC)
        return game_cinematic_skip(game);
    if (game->mode == GAME_MODE_INTERLUDE) {
        const chum_interlude *interlude =
            game_content_interlude(game->interlude_id);
        if (!interlude) return GAME_EVENT_NONE;
        game->interlude_page = (int)interlude->page_count - 1;
        return game_interlude_advance(game);
    }
    if (game->mode == GAME_MODE_JOURNAL) {
        game->mode = GAME_MODE_WORLD;
        set_message(game, "Cinematic journal closed.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_DIALOGUE) {
        game->dialogue_id = -1;
        game->dialogue_cursor = 0;
        game->mode = GAME_MODE_WORLD;
        set_message(game, "Conversation deferred; no choice was recorded.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_MATRIX) {
        return game_matrix_disconnect(game, false);
    }
    if (game->mode == GAME_MODE_ENCOUNTER) {
        const chum_crew_member *actor =
            game->active_crew >= 0 &&
            game->active_crew < CHUM_CREW_COUNT ?
            &game->crew[game->active_crew] : NULL;
        if (game->standard_aim_actor >= 0) {
            clear_standard_attack(game);
            set_message(game, "Fire targeting cancelled.");
            return GAME_EVENT_CONFIRM;
        }
        if (actor && encounter_retreat_cell(
                game, actor->battle_x, actor->battle_y)) {
            game->mission_flags |= UINT32_C(1) << 29;
            return escape_encounter(game);
        }
        game->movement_held = 0;
        game->mission_flags |= UINT32_C(1) << 29;
        set_message(
            game,
            "Retreat is physical: move to a visible district or interior exit.");
        return GAME_EVENT_CONFIRM;
    }
    game->quit = true;
    return GAME_EVENT_NONE;
}

void game_autopilot(game_state *game)
{
    static const int directions[][2] = {
        {1, 0}, {0, 1}, {-1, 0}, {0, -1}
    };
    unsigned int direction;
    unsigned int attempt;
    if (!game) return;
    if (game->mode == GAME_MODE_NEW_GAME) {
        if (game->onboarding_page < 2)
            (void)game_new_game_confirm(game);
        else
            (void)game_tutorial_attempt(
                game, (chum_tutorial_route)game->starter_archetype);
        return;
    }
    if (game->mode == GAME_MODE_CHARACTER) {
        (void)game_back(game);
        return;
    }
    if (game->mode == GAME_MODE_INVENTORY ||
        game->mode == GAME_MODE_VENDOR ||
        game->mode == GAME_MODE_SERVICES) {
        (void)game_back(game);
        return;
    }
    if (game->mode == GAME_MODE_CINEMATIC) {
        (void)game_cinematic_advance(game);
        return;
    }
    if (game->mode == GAME_MODE_JOURNAL) {
        (void)game_back(game);
        return;
    }
    if (game->mode == GAME_MODE_INTERLUDE) {
        (void)game_interlude_advance(game);
        return;
    }
    if (game->mode == GAME_MODE_DIALOGUE) {
        (void)game_dialogue_choice(game, true);
        return;
    }
    if (game->mode == GAME_MODE_MATRIX) {
        const chum_matrix_objective *objective =
            game_content_matrix_objective(game->matrix_objective_id);
        chum_program required = objective ?
            (chum_program)objective->required_effect : CHUM_PROGRAM_SPOOF;
        chum_crew_member *operator =
            &game->crew[game->matrix_operator];
        uint32_t required_bit = program_bit((int)required);
        if (game_matrix_node(game, game->matrix_x, game->matrix_y) == 'O') {
            if ((operator->active_program_mask & required_bit) != 0u)
                (void)game_matrix_action(game, required);
            else
                (void)game_matrix_load_program(game, required);
        } else {
            (void)route_matrix_objective(game);
        }
        return;
    }
    if (game->mode == GAME_MODE_ENCOUNTER) {
        chum_crew_member *actor = &game->crew[game->active_crew];
        const chum_equipment *weapon =
            game_content_equipment(actor->weapon_id);
        chum_enemy *enemy;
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
            if (objective_x < 0) {
                finish_encounter(game);
                return;
            }
            if (objective_x >= 0 &&
                battle_distance(
                    actor->battle_x, actor->battle_y,
                    objective_x, objective_y) > 1)
                (void)move_active_toward_cell(
                    game, objective_x, objective_y, 1);
            else
                (void)tactical_interact(game);
            return;
        }
        if (game->target_enemy < 0 ||
            game->target_enemy >= game->enemy_count ||
            !enemy_active(&game->enemies[game->target_enemy]))
            game->target_enemy =
                next_living_enemy(game, game->target_enemy);
        if (game->target_enemy < 0) return;
        enemy = &game->enemies[game->target_enemy];
        if (weapon && game->action_points < weapon->action_cost) {
            clear_standard_attack(game);
            (void)game_tactical_action(game, CHUM_ACTION_COVER);
        } else if (actor->hp * 2 < actor->max_hp &&
                   (actor->inventory[0] > 0 ||
                    actor->inventory[1] > 0 ||
                    actor->inventory[2] > 0)) {
            (void)game_tactical_action(game, CHUM_ACTION_ITEM);
        } else if (weapon &&
                   actor->weapon_ammo[actor->weapon_id] <= 0 &&
                   actor->ammo[weapon->ammo_id] > 0) {
            (void)game_tactical_action(game, CHUM_ACTION_RELOAD);
        } else if (weapon &&
                   actor->weapon_ammo[actor->weapon_id] <= 0) {
            int solution_crew = -1;
            int solution_enemy = -1;
            if (find_scripted_fire_solution(
                    game, &solution_crew, &solution_enemy)) {
                game->target_enemy = solution_enemy;
                if (solution_crew != game->active_crew)
                    (void)game_tactical_action(
                        game, CHUM_ACTION_SWITCH);
            } else if (battle_distance(
                           actor->battle_x, actor->battle_y,
                           enemy->x, enemy->y) <= 1) {
                (void)game_tactical_action(
                    game, CHUM_ACTION_MELEE);
            } else {
                (void)move_active_toward_target(game);
            }
        } else if (!target_in_weapon_range(game, actor, enemy, 0)) {
            int solution_crew = -1;
            int solution_enemy = -1;
            if (find_scripted_fire_solution(
                    game, &solution_crew, &solution_enemy)) {
                game->target_enemy = solution_enemy;
                if (solution_crew != game->active_crew)
                    (void)game_tactical_action(
                        game, CHUM_ACTION_SWITCH);
            } else {
                (void)move_active_toward_target(game);
            }
        } else if (game->action_points >= 2 && actor->edge > 0) {
            (void)game_tactical_action(game, CHUM_ACTION_ROLE);
        } else {
            if (game->standard_aim_actor < 0)
                (void)game_tactical_action(game, CHUM_ACTION_AIM);
            else
                (void)game_tactical_action(game, CHUM_ACTION_FIRE);
        }
        return;
    }
    direction = (unsigned int)((game->tick / UINT32_C(12)) % UINT32_C(4));
    for (attempt = 0u; attempt < 4u; ++attempt) {
        unsigned int selected = (direction + attempt) % UINT32_C(4);
        int old_x = game->player_x;
        int old_y = game->player_y;
        (void)game_move(game, directions[selected][0], directions[selected][1]);
        if (old_x != game->player_x || old_y != game->player_y) break;
    }
    if (game->tick > 0u && game->tick % UINT32_C(180) == 0u)
        (void)game_begin_encounter(game);
}
