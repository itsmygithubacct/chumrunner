#include "game.h"
#include "accessibility.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#define GAME_SAVE_MAGIC UINT32_C(0x4d554843)
#define GAME_SAVE_VERSION UINT32_C(16)
#define GAME_V15_VERSION UINT32_C(15)
#define GAME_V14_VERSION UINT32_C(14)
#define GAME_V13_VERSION UINT32_C(13)
#define GAME_V12_VERSION UINT32_C(12)
#define GAME_V11_VERSION UINT32_C(11)
#define GAME_V10_VERSION UINT32_C(10)
#define GAME_V9_VERSION UINT32_C(9)
#define GAME_V8_VERSION UINT32_C(8)
#define GAME_V7_VERSION UINT32_C(7)
#define GAME_V6_VERSION UINT32_C(6)
#define GAME_V5_VERSION UINT32_C(5)
#define GAME_V4_VERSION UINT32_C(4)
#define GAME_V3_VERSION UINT32_C(3)
#define GAME_V5_BYTES 512u
#define GAME_V6_BYTES 768u
#define GAME_V7_BYTES 1024u
#define GAME_V8_BYTES 2048u
#define GAME_V9_BYTES 2048u
#define GAME_V9_EQUIPMENT_COUNT 9
#define GAME_V3_STATE_BYTES 436u
#define GAME_V4_STATE_BYTES 464u
#define GAME_V5_STATE_BYTES 480u
#define GAME_V6_STATE_BYTES 748u
#define GAME_V7_STATE_BYTES 1012u
#define GAME_V8_STATE_BYTES 1912u
#define GAME_V9_STATE_BYTES 2008u
#define GAME_V10_STATE_BYTES 2120u
#define GAME_V11_STATE_BYTES 2376u
#define GAME_V12_STATE_BYTES 2384u
#define GAME_V13_STATE_BYTES 2432u
#define GAME_V14_STATE_BYTES 2940u
#define GAME_V15_STATE_BYTES 3860u
#define GAME_V16_STATE_BYTES 3872u
#define GAME_V13_EQUIPMENT_COUNT 12
#define GAME_V12_CONTACT_COUNT 12
#define GAME_V13_CONTACT_COUNT 24
#define GAME_CONTACT_REPUTATION_OFFSET 1084u
#define GAME_V2_BYTES 160u
#define GAME_V2_VERSION UINT32_C(2)
#define GAME_LEGACY_MAGIC UINT32_C(0x3147524b)
#define GAME_LEGACY_BYTES 40u
#define CHUM_MAX_ACTION_POINTS 3
#define CHUM_MAX_LOYALTY 10
#define CHUM_MATRIX_MAX_AP 3
#define CHUM_CINEMATIC_SKIP_TICKS 45
#define CHUM_ATTRIBUTE_MIN 1
#define CHUM_ATTRIBUTE_MAX 8
#define CHUM_SKILL_MAX 8
#define CHUM_ADVANCEMENT_MAX 99
#define CHUM_FACILITY_BATTLEFIELD 2
#define CHUM_PUBLIC_INTERIOR_AREA 8
#define CHUM_RESTRICTED_INTERIOR_AREA 9
#define CHUM_MISSION_INSTANCE_AREA 10
#define CHUM_AWARENESS_SUSPICIOUS 30
#define CHUM_AWARENESS_ALARMED 60
#define CHUM_AWARENESS_LOCKDOWN 90
#define CHUM_MATRIX_CORE_ACCESS UINT32_C(0x80000000)
#define CHUM_PERMANENT_LOSS_FLAG UINT32_C(0x80000000)
#define CHUM_CINEMATIC_EXTRACTION 8
#define CHUM_CINEMATIC_NO_ONE_IS_BAIT 13
#define CHUM_CINEMATIC_PRICE_OF_FRIENDS 14
#define CHUM_CINEMATIC_BREAKWATER 16
#define CHUM_CINEMATIC_GLASS_HARBOR 17
#define CHUM_MOVEMENT_UP (1 << 0)
#define CHUM_MOVEMENT_DOWN (1 << 1)
#define CHUM_MOVEMENT_LEFT (1 << 2)
#define CHUM_MOVEMENT_RIGHT (1 << 3)
#define CHUM_MOVEMENT_MASK (CHUM_MOVEMENT_UP | CHUM_MOVEMENT_DOWN | \
                            CHUM_MOVEMENT_LEFT | CHUM_MOVEMENT_RIGHT)

static uint32_t cinematic_bit(int cinematic_id);
static uint64_t equipment_bit(int equipment_id);
static uint32_t spell_bit(int spell_id);
static uint32_t program_bit(int program_id);
static uint32_t matrix_file_bit(int file_id);
static bool safehouse_access(const game_state *game);
static int member_armor_carry_bonus(const chum_crew_member *member);
static int member_armor_stealth_modifier(const chum_crew_member *member);
static int vendor_price(const game_state *game, const chum_vendor *vendor,
                        int owner, int base, bool selling);
static void normalize_migrated_member(chum_crew_member *member);
static void normalize_migrated_economy(game_state *game);
static void normalize_migrated_contracts(game_state *game);
static void normalize_migrated_infiltration(game_state *game);
static void normalize_migrated_specials(game_state *game);
static void normalize_migrated_matrix(game_state *game);
static void normalize_migrated_dialogue_choices(game_state *game);
static void initialize_recruitable_roster(game_state *game);
static void normalize_migrated_roster(game_state *game);
static void collapse_current_contact_reputation(
    uint8_t payload[GAME_SAVE_BYTES]);
static bool add_stun(game_state *game, int target_index, int amount);
static bool member_conscious(const chum_crew_member *member);
static bool crew_alive(const game_state *game);
static void restore_crew_after_failure(game_state *game);
static game_event rest_at_safehouse(game_state *game);
static game_event start_mission_cinematic(
    game_state *game, int mission_id, chum_story_trigger trigger);
static bool route_matrix_objective(game_state *game);
static bool complete_matrix_objective_script(game_state *game);
static void prepare_facility(game_state *game, int area_id);
static void facility_add_noise(game_state *game, int amount);
static void secure_facility_objective(
    game_state *game, chum_facility_route route,
    chum_contract_outcome outcome);
static void snap_player_position(game_state *game);
static void update_world_movement(game_state *game);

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

static const chum_attribute SKILL_ATTRIBUTES[CHUM_SKILL_COUNT] = {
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

static const chum_runner_ai_profile *crew_runner_ai_profile(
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

static void reset_runner_ai_postures(game_state *game)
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
        "NONE", "SPELL", "CYBERWARE", "COOLDOWN"
    };
    return kind >= CHUM_SPECIAL_FEEDBACK_NONE &&
           kind <= CHUM_SPECIAL_FEEDBACK_COOLDOWN ?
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

static uint32_t audio_cue_bit(game_audio_cue cue)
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

static void set_message(game_state *game, const char *message)
{
    if (game) (void)snprintf(game->message, sizeof game->message, "%s", message);
}

static void clear_special_feedback(game_state *game)
{
    if (!game) return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_NONE,
        CHUM_SPECIAL_APPLIED,
        0, -1, -1, -1, 0, 0, 0, 0
    };
}

static bool special_feedback_valid(const game_state *game)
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
        feedback->kind > CHUM_SPECIAL_FEEDBACK_COOLDOWN ||
        feedback->outcome < CHUM_SPECIAL_APPLIED ||
        feedback->outcome > CHUM_SPECIAL_BLOCKED ||
        feedback->actor < 0 || feedback->actor >= CHUM_CREW_COUNT ||
        feedback->target < -1 || feedback->target >= CHUM_ENEMY_MAX ||
        feedback->force < 0 || feedback->resistance < 0 ||
        feedback->drain < 0 || feedback->cooldown < 0 ||
        feedback->cooldown > 99)
        return false;
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_SPELL)
        return feedback->source_id >= 0 &&
               feedback->source_id < CHUM_SPELL_COUNT &&
               feedback->force > 0 && feedback->drain > 0 &&
               feedback->cooldown == 0 &&
               feedback->outcome != CHUM_SPECIAL_BLOCKED;
    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_CYBERWARE) {
        const chum_equipment *equipment =
            game_content_equipment(feedback->source_id);
        return equipment &&
               equipment->slot == CHUM_SLOT_CYBERWARE &&
               equipment->cyberware_effect != CHUM_CYBERWARE_NONE &&
               feedback->force == equipment->power &&
               feedback->resistance == 0 &&
               feedback->drain == 0 &&
               feedback->cooldown == 0 &&
               feedback->outcome == CHUM_SPECIAL_APPLIED;
    }
    return feedback->source_id >= CHUM_PROGRAM_SPOOF &&
           feedback->source_id <= CHUM_PROGRAM_PURGE &&
           feedback->target == -1 && feedback->resistance == 0 &&
           feedback->drain == 0 && feedback->cooldown > 0 &&
           (feedback->outcome == CHUM_SPECIAL_APPLIED ||
            feedback->outcome == CHUM_SPECIAL_BLOCKED);
}

static void clear_standard_attack(game_state *game)
{
    if (!game) return;
    game->standard_attack_ticks = 0;
    game->standard_attack_actor = -1;
    game->standard_attack_target = -1;
    game->standard_aim_actor = -1;
    game->standard_aim_target = -1;
}

static void clear_enemy_attack(game_state *game)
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

static bool fail_test(char *error, size_t error_size, const char *message)
{
    if (error && error_size) (void)snprintf(error, error_size, "%s", message);
    return false;
}

static int minimum_int(int left, int right)
{
    return left < right ? left : right;
}

static int maximum_int(int left, int right)
{
    return left > right ? left : right;
}

static int absolute_int(int value)
{
    return value < 0 ? -value : value;
}

static uint32_t next_random(game_state *game)
{
    uint32_t value = game->rng;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->rng = value ? value : UINT32_C(0x6d2b79f5);
    return game->rng;
}

static int clamp_int(int value, int minimum, int maximum)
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

static int loyalty_event_delta(chum_loyalty_event event,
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

static int member_contract_cost(const chum_crew_member *member)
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

static const chum_area *current_area(const game_state *game)
{
    return game_content_area(game ? game->area_id : -1);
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

static void snap_player_position(game_state *game)
{
    if (!game) return;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    game->movement_held = 0;
}

static int area_district_id(int area_id)
{
    const chum_area *area = game_content_area(area_id);
    return area ? area->district_id : -1;
}

static int current_district_id(const game_state *game)
{
    return area_district_id(game ? game->area_id : -1);
}

static int discover_district_contacts(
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

static bool game_in_district(const game_state *game, int district_id)
{
    return game && district_id >= 0 &&
           current_district_id(game) == district_id;
}

static int active_target_area(const game_state *game)
{
    if (!game) return -1;
    if (game->story_contract.state == CHUM_CONTRACT_ACTIVE)
        return game->story_contract.target_area;
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE)
        return game->generated_contract.target_area;
    return -1;
}

static const chum_site_kit *active_site_kit(const game_state *game)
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

static bool site_route_available(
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

static int district_security(const game_state *game, int area_id)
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

static bool facility_active(const game_state *game)
{
    return game && game->facility_area >= 0 &&
           game->facility_area < CHUM_DISTRICT_COUNT &&
           game_in_district(game, game->facility_area);
}

static void prepare_facility(game_state *game, int area_id)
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

static void refresh_facility_alert(game_state *game)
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
}

static void facility_add_noise(game_state *game, int amount)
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

static game_event trigger_facility_encounter(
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

static game_event observe_facility_step(game_state *game, char tile)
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

static char world_tile(const game_state *game, int x, int y)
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

static bool tile_walkable(const game_state *game, int x, int y)
{
    kilix_world_grid grid;
    return game_world_grid_init(game, &grid) &&
           kilix_world_cell_walkable(
               &grid, (kilix_world_cell){(int32_t)x, (int32_t)y});
}

static int world_cell_for_position(int position)
{
    return position >= 0 ?
           position / CHUM_WORLD_POSITION_SCALE : -1;
}

static bool world_footprint_open(
    const game_state *game, int position_x, int position_y)
{
    int first_x = world_cell_for_position(
        position_x - CHUM_WORLD_FOOTPRINT_HALF_WIDTH);
    int last_x = world_cell_for_position(
        position_x + CHUM_WORLD_FOOTPRINT_HALF_WIDTH - 1);
    int first_y = world_cell_for_position(
        position_y - CHUM_WORLD_FOOTPRINT_HALF_HEIGHT);
    int last_y = world_cell_for_position(
        position_y + CHUM_WORLD_FOOTPRINT_HALF_HEIGHT - 1);
    int x;
    int y;
    for (y = first_y; y <= last_y; ++y)
        for (x = first_x; x <= last_x; ++x)
            if (!tile_walkable(game, x, y))
                return false;
    return true;
}

static bool find_world_tile(const game_state *game, char wanted,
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

static const chum_area_action *nearby_area_action(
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

static bool nearby_area_effect(
    const game_state *game, chum_area_action_effect effect)
{
    return nearby_area_action(
               game, CHUM_AREA_TRIGGER_ACTION, (int)effect, false) !=
           NULL;
}

static int next_living_crew(const game_state *game, int after)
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

static bool member_conscious(const chum_crew_member *member)
{
    return member && member->runner_state == CHUM_RUNNER_ACTIVE &&
           member->hp > 0 && member->stun < member->max_stun;
}

static bool member_on_active_roster(const chum_crew_member *member)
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

static bool member_inventory_accessible(const chum_crew_member *member)
{
    return member &&
           member->runner_state != CHUM_RUNNER_CAPTURED &&
           member->runner_state != CHUM_RUNNER_LOST;
}

static bool crew_alive(const game_state *game)
{
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (member_conscious(&game->crew[index])) return true;
    return false;
}

static bool enemy_active(const chum_enemy *enemy)
{
    return enemy && enemy->hp > 0 && !enemy->surrendered;
}

static bool enemies_alive(const game_state *game)
{
    int index;
    for (index = 0; index < game->enemy_count; ++index)
        if (enemy_active(&game->enemies[index])) return true;
    return false;
}

static int next_living_enemy(const game_state *game, int after)
{
    int offset;
    if (game->enemy_count <= 0) return -1;
    for (offset = 1; offset <= game->enemy_count; ++offset) {
        int index = (after + offset) % game->enemy_count;
        if (enemy_active(&game->enemies[index])) return index;
    }
    return -1;
}

static int equipment_power(int id, chum_equipment_slot slot)
{
    const chum_equipment *item = game_content_equipment(id);
    return item && item->slot == slot ? item->power : 0;
}

static int member_armor_carry_bonus(const chum_crew_member *member)
{
    const chum_equipment *armor =
        member ? game_content_equipment(member->armor_id) : NULL;
    return armor && armor->slot == CHUM_SLOT_ARMOR ?
           armor->carry_bonus : 0;
}

static int member_armor_stealth_modifier(const chum_crew_member *member)
{
    const chum_equipment *armor =
        member ? game_content_equipment(member->armor_id) : NULL;
    return armor && armor->slot == CHUM_SLOT_ARMOR ?
           armor->stealth_modifier : 0;
}

static int member_armor(const chum_crew_member *member)
{
    int index;
    int augmentation = 0;
    if (!member) return 0;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment &&
            equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->cyberware_effect == CHUM_CYBERWARE_ARMOR &&
            (member->installed_cyberware_mask &
             equipment_bit(index)) != 0u)
            augmentation += equipment->power;
    }
    return member->armor +
           equipment_power(member->armor_id, CHUM_SLOT_ARMOR) +
           augmentation;
}

static int member_cyberware_effect(
    const chum_crew_member *member, chum_cyberware_effect effect)
{
    int index;
    int power = 0;
    if (!member) return 0;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment &&
            equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->cyberware_effect == effect &&
            (member->installed_cyberware_mask &
             equipment_bit(index)) != 0u)
            power += equipment->power;
    }
    return power;
}

static int member_cyberware(const chum_crew_member *member)
{
    int effect;
    int power = member ? member->cyberware : 0;
    for (effect = CHUM_CYBERWARE_REFLEX;
         effect <= CHUM_CYBERWARE_SENSOR; ++effect)
        power += member_cyberware_effect(
            member, (chum_cyberware_effect)effect);
    return power;
}

int game_cyberware_capacity_used(const chum_crew_member *member)
{
    int index;
    int used = 0;
    if (!member) return -1;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            (member->installed_cyberware_mask &
             equipment_bit(index)) != 0u)
            used += equipment->capacity_cost;
    }
    return used;
}

static int member_cyberware_strain(const chum_crew_member *member)
{
    int index;
    int strain = 0;
    if (!member) return 0;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            (member->integrated_cyberware_mask &
             equipment_bit(index)) != 0u)
            strain += equipment->capacity_cost;
    }
    return strain;
}

int game_magic_rating(const chum_crew_member *member)
{
    int rating;
    if (!member) return 0;
    rating =
        member->attributes[CHUM_ATTRIBUTE_WILL] +
        member->skills[CHUM_SKILL_MAGIC] * 2 -
        member_cyberware_strain(member) * 2;
    if (member->sustained_spell >= 0) rating -= 2;
    return maximum_int(0, rating);
}

static int member_weapon_damage(const chum_crew_member *member)
{
    return equipment_power(member->weapon_id, CHUM_SLOT_WEAPON);
}

int game_standard_attack_raw_damage(game_state *game, int crew_index)
{
    const chum_crew_member *member;
    chum_derived_stats derived;
    int damage;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return 0;
    member = &game->crew[crew_index];
    damage = member_weapon_damage(member) +
             (game_derive_stats(member, &derived) ?
              derived.firearm_score / 8 : 0) +
             (int)(next_random(game) % UINT32_C(4));
    if (member->status == CHUM_STATUS_SUPPRESSED) damage -= 2;
    return damage;
}

static int member_weapon_range(const chum_crew_member *member)
{
    const chum_equipment *weapon = game_content_equipment(member->weapon_id);
    return weapon && weapon->slot == CHUM_SLOT_WEAPON ? weapon->range : 4;
}

static void advance_member(chum_crew_member *member)
{
    while (member->xp >= 40) {
        member->xp -= 40;
        member->advancement =
            minimum_int(CHUM_ADVANCEMENT_MAX, member->advancement + 4);
    }
}

bool game_equip(game_state *game, int crew_index,
                chum_equipment_slot slot, int equipment_id)
{
    chum_crew_member *member;
    const chum_equipment *equipment;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        slot < CHUM_SLOT_WEAPON || slot > CHUM_SLOT_CYBERWARE)
        return false;
    equipment = game_content_equipment(equipment_id);
    if (!equipment || equipment->slot != slot) return false;
    if (slot == CHUM_SLOT_CYBERWARE) return false;
    member = &game->crew[crew_index];
    if (!member_inventory_accessible(member)) return false;
    if ((member->owned_equipment_mask & equipment_bit(equipment_id)) == 0u)
        return false;
    if (slot == CHUM_SLOT_ARMOR &&
        game_inventory_load(game, crew_index) >
            CHUM_PERSONAL_CAPACITY + equipment->carry_bonus) {
        set_message(game, "That armor cannot carry the current load.");
        return false;
    }
    if (slot == CHUM_SLOT_WEAPON) member->weapon_id = equipment_id;
    else member->armor_id = equipment_id;
    (void)snprintf(game->message, sizeof game->message,
                   "%s equips %s.",
                   game_crew_member_name(game, crew_index),
                   equipment->name);
    return true;
}

game_event game_cycle_loadout(game_state *game, chum_equipment_slot slot)
{
    chum_crew_member *member;
    int current;
    int offset;
    if (!game || game->mode != GAME_MODE_WORLD ||
        slot < CHUM_SLOT_WEAPON || slot > CHUM_SLOT_CYBERWARE)
        return GAME_EVENT_NONE;
    if (slot == CHUM_SLOT_CYBERWARE) {
        set_message(game,
                    "Cyberware changes require the safehouse clinic.");
        return GAME_EVENT_CONFIRM;
    }
    member = &game->crew[game->active_crew];
    current = slot == CHUM_SLOT_WEAPON ? member->weapon_id :
              (slot == CHUM_SLOT_ARMOR ? member->armor_id :
                                         member->cyberware_id);
    for (offset = 1; offset <= CHUM_EQUIPMENT_COUNT; ++offset) {
        int candidate = (current + offset) % CHUM_EQUIPMENT_COUNT;
        const chum_equipment *equipment = game_content_equipment(candidate);
        if (equipment && equipment->slot == slot &&
            (member->owned_equipment_mask & equipment_bit(candidate)) != 0u &&
            game_equip(game, game->active_crew, slot, candidate))
            return GAME_EVENT_CONFIRM;
    }
    return GAME_EVENT_NONE;
}

static int section_count(chum_inventory_section section)
{
    if (section == CHUM_INVENTORY_ITEMS) return CHUM_ITEM_COUNT;
    if (section == CHUM_INVENTORY_AMMO) return CHUM_AMMO_COUNT;
    if (section == CHUM_INVENTORY_EQUIPMENT) return CHUM_EQUIPMENT_COUNT;
    return 0;
}

int game_inventory_capacity(const game_state *game, int owner)
{
    if (!game || owner < -1 || owner >= CHUM_CREW_COUNT) return 0;
    return owner < 0 ?
           CHUM_STASH_CAPACITY :
           CHUM_PERSONAL_CAPACITY +
               member_armor_carry_bonus(&game->crew[owner]);
}

static int *owner_items(game_state *game, int owner)
{
    return owner < 0 ? game->inventory : game->crew[owner].inventory;
}

static int *owner_ammo(game_state *game, int owner)
{
    return owner < 0 ? game->stash_ammo : game->crew[owner].ammo;
}

static uint64_t *owner_equipment(game_state *game, int owner)
{
    return owner < 0 ? &game->stash_equipment_mask :
                       &game->crew[owner].owned_equipment_mask;
}

static bool equipment_is_equipped(const chum_crew_member *member,
                                  int equipment_id)
{
    const chum_equipment *equipment = game_content_equipment(equipment_id);
    if (!member || !equipment) return false;
    if (equipment->slot == CHUM_SLOT_WEAPON)
        return member->weapon_id == equipment_id;
    if (equipment->slot == CHUM_SLOT_ARMOR)
        return member->armor_id == equipment_id;
    return (member->installed_cyberware_mask &
            equipment_bit(equipment_id)) != 0u;
}

static bool owner_has_capacity(const game_state *game, int owner,
                               chum_inventory_section section,
                               int record_id, int quantity)
{
    int extra = 0;
    int current;
    if (!game || owner < -1 || owner >= CHUM_CREW_COUNT || quantity < 1)
        return false;
    current = game_inventory_load(game, owner);
    if (section == CHUM_INVENTORY_ITEMS) {
        if (record_id < 0 || record_id >= CHUM_ITEM_COUNT) return false;
        extra = quantity;
    } else if (section == CHUM_INVENTORY_AMMO) {
        const int *ammo = owner < 0 ?
            game->stash_ammo : game->crew[owner].ammo;
        const chum_ammo *ammunition = game_content_ammo(record_id);
        int before;
        int after;
        if (!ammunition) return false;
        before = (ammo[record_id] + ammunition->bundle - 1) /
                 ammunition->bundle;
        after = (ammo[record_id] + quantity + ammunition->bundle - 1) /
                ammunition->bundle;
        extra = after - before;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        uint64_t mask;
        if (record_id < 0 || record_id >= CHUM_EQUIPMENT_COUNT ||
            quantity != 1)
            return false;
        mask = owner < 0 ? game->stash_equipment_mask :
                           game->crew[owner].owned_equipment_mask;
        extra = record_id == CHUM_UNAUGMENTED_EQUIPMENT ? 0 :
                ((mask & equipment_bit(record_id)) == 0u ? 1 : 0);
    } else {
        return false;
    }
    return current + extra <= game_inventory_capacity(game, owner);
}

game_event game_inventory_transfer(game_state *game, int from_owner,
                                   int to_owner,
                                   chum_inventory_section section,
                                   int record_id, int quantity)
{
    if (!game || game->mode != GAME_MODE_INVENTORY ||
        from_owner < -1 || from_owner >= CHUM_CREW_COUNT ||
        to_owner < -1 || to_owner >= CHUM_CREW_COUNT ||
        from_owner == to_owner || quantity < 1 ||
        ((from_owner < 0 || to_owner < 0) &&
         !game_service_available(game, CHUM_SERVICE_STASH)))
        return GAME_EVENT_NONE;
    if ((from_owner >= 0 &&
         !member_inventory_accessible(&game->crew[from_owner])) ||
        (to_owner >= 0 &&
         !member_inventory_accessible(&game->crew[to_owner]))) {
        set_message(game, "Captured or lost runner inventory is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (!owner_has_capacity(game, to_owner, section, record_id, quantity)) {
        set_message(game, "Destination capacity cannot hold that transfer.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        int *source = owner_items(game, from_owner);
        int *destination = owner_items(game, to_owner);
        if (record_id < 0 || record_id >= CHUM_ITEM_COUNT ||
            source[record_id] < quantity)
            return GAME_EVENT_NONE;
        source[record_id] -= quantity;
        destination[record_id] += quantity;
    } else if (section == CHUM_INVENTORY_AMMO) {
        int *source = owner_ammo(game, from_owner);
        int *destination = owner_ammo(game, to_owner);
        if (record_id < 0 || record_id >= CHUM_AMMO_COUNT ||
            source[record_id] < quantity)
            return GAME_EVENT_NONE;
        source[record_id] -= quantity;
        destination[record_id] += quantity;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        uint64_t *source;
        uint64_t *destination;
        uint64_t bit;
        if (record_id < 0 || record_id >= CHUM_EQUIPMENT_COUNT ||
            quantity != 1)
            return GAME_EVENT_NONE;
        if (record_id == CHUM_UNAUGMENTED_EQUIPMENT) {
            set_message(game, "Unmodified is a body state, not transferable gear.");
            return GAME_EVENT_CONFIRM;
        }
        bit = equipment_bit(record_id);
        source = owner_equipment(game, from_owner);
        destination = owner_equipment(game, to_owner);
        if ((*source & bit) == 0u || (*destination & bit) != 0u ||
            (from_owner >= 0 &&
             equipment_is_equipped(&game->crew[from_owner], record_id))) {
            set_message(game,
                        "Equipped or duplicate gear cannot be transferred.");
            return GAME_EVENT_CONFIRM;
        }
        *source &= ~bit;
        *destination |= bit;
        {
            const chum_equipment *equipment =
                game_content_equipment(record_id);
            if (equipment && equipment->slot == CHUM_SLOT_WEAPON) {
                int loaded = from_owner >= 0 ?
                    game->crew[from_owner].weapon_ammo[record_id] : 0;
                if (from_owner >= 0)
                    game->crew[from_owner].weapon_ammo[record_id] = 0;
                if (to_owner >= 0)
                    game->crew[to_owner].weapon_ammo[record_id] = loaded;
                else if (from_owner >= 0)
                    game->crew[from_owner].ammo[equipment->ammo_id] += loaded;
            }
        }
    } else {
        return GAME_EVENT_NONE;
    }
    (void)snprintf(
        game->message, sizeof game->message,
        "Transferred %d unit%s from %s to %s.",
        quantity, quantity == 1 ? "" : "s",
        from_owner < 0 ? "STASH" :
        game_crew_member_name(game, from_owner),
        to_owner < 0 ? "STASH" :
        game_crew_member_name(game, to_owner));
    return GAME_EVENT_CONFIRM;
}

game_event game_inventory_use(game_state *game, int owner, int item_id)
{
    chum_crew_member *member;
    if (!game ||
        (game->mode != GAME_MODE_INVENTORY &&
         game->mode != GAME_MODE_WORLD) ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        item_id < 0 || item_id >= CHUM_ITEM_COUNT ||
        game->crew[owner].inventory[item_id] < 1)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runners cannot use inventory.");
        return GAME_EVENT_CONFIRM;
    }
    if (item_id == 0 && member->hp < member->max_hp) {
        member->inventory[item_id]--;
        member->hp = minimum_int(
            member->max_hp, member->hp + game_content_item(item_id)->power);
        set_message(game, "Medpatch restores physical condition.");
    } else if (item_id == 3 && member->edge < member->max_edge) {
        member->inventory[item_id]--;
        member->edge = minimum_int(
            member->max_edge,
            member->edge + game_content_item(item_id)->power);
        set_message(game, "Edge stim restores personal reserves.");
    } else {
        set_message(game, "That item has no safe use in this context.");
        return GAME_EVENT_CONFIRM;
    }
    return GAME_EVENT_REWARD;
}

game_event game_inventory_drop(game_state *game, int owner,
                               chum_inventory_section section,
                               int record_id, int quantity)
{
    if (!game || game->mode != GAME_MODE_INVENTORY ||
        owner < -1 || owner >= CHUM_CREW_COUNT || quantity < 1 ||
        (owner < 0 &&
         !game_service_available(game, CHUM_SERVICE_STASH)))
        return GAME_EVENT_NONE;
    if (owner >= 0 &&
        !member_inventory_accessible(&game->crew[owner])) {
        set_message(game, "Captured or lost runner inventory is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        int *items = owner_items(game, owner);
        if (record_id < 0 || record_id >= CHUM_ITEM_COUNT ||
            items[record_id] < quantity)
            return GAME_EVENT_NONE;
        items[record_id] -= quantity;
    } else if (section == CHUM_INVENTORY_AMMO) {
        int *ammo = owner_ammo(game, owner);
        if (record_id < 0 || record_id >= CHUM_AMMO_COUNT ||
            ammo[record_id] < quantity)
            return GAME_EVENT_NONE;
        ammo[record_id] -= quantity;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        uint64_t *mask;
        uint64_t bit;
        if (record_id < 0 || record_id >= CHUM_EQUIPMENT_COUNT ||
            quantity != 1 ||
            (owner >= 0 &&
             equipment_is_equipped(&game->crew[owner], record_id)))
            return GAME_EVENT_NONE;
        if (record_id == CHUM_UNAUGMENTED_EQUIPMENT) {
            set_message(game, "Unmodified cannot be dropped.");
            return GAME_EVENT_CONFIRM;
        }
        mask = owner_equipment(game, owner);
        bit = equipment_bit(record_id);
        if ((*mask & bit) == 0u) return GAME_EVENT_NONE;
        *mask &= ~bit;
        if (owner >= 0) {
            const chum_equipment *equipment =
                game_content_equipment(record_id);
            if (equipment && equipment->slot == CHUM_SLOT_WEAPON) {
                game->crew[owner].ammo[equipment->ammo_id] +=
                    game->crew[owner].weapon_ammo[record_id];
                game->crew[owner].weapon_ammo[record_id] = 0;
            }
        }
    } else {
        return GAME_EVENT_NONE;
    }
    set_message(game, "Selected inventory was dropped permanently.");
    return GAME_EVENT_CONFIRM;
}

bool game_equipment_preview(const game_state *game, int owner,
                            int equipment_id,
                            chum_equipment_preview *preview)
{
    const chum_crew_member *member;
    const chum_equipment *candidate;
    const chum_equipment *current;
    chum_crew_member projected;
    int current_id;
    int stat;
    if (preview) (void)memset(preview, 0, sizeof *preview);
    if (!game || !preview || owner < -1 || owner >= CHUM_CREW_COUNT ||
        !(candidate = game_content_equipment(equipment_id)))
        return false;
    preview->current_equipment_id = -1;
    member = owner >= 0 ? &game->crew[owner] : NULL;
    current_id = !member ? -1 :
                 (candidate->slot == CHUM_SLOT_WEAPON ? member->weapon_id :
                  (candidate->slot == CHUM_SLOT_ARMOR ? member->armor_id :
                                                        member->cyberware_id));
    current = game_content_equipment(current_id);
    preview->current_equipment_id = current ? current_id : -1;
    preview->owned =
        (((member ? member->owned_equipment_mask :
                    game->stash_equipment_mask) &
          equipment_bit(equipment_id)) != 0u);
    preview->equipped =
        member && equipment_is_equipped(member, equipment_id);
    preview->installed =
        member && candidate->slot == CHUM_SLOT_CYBERWARE &&
        (member->installed_cyberware_mask &
         equipment_bit(equipment_id)) != 0u;
    preview->accessible =
        !member || member_inventory_accessible(member);
    preview->carry_before = game_inventory_load(game, owner);
    preview->carry_capacity = game_inventory_capacity(game, owner);
    preview->carry_capacity_after = preview->carry_capacity;
    if (member && candidate->slot == CHUM_SLOT_ARMOR)
        preview->carry_capacity_after =
            CHUM_PERSONAL_CAPACITY + candidate->carry_bonus;
    preview->load_after = preview->carry_before +
        (preview->owned ||
         equipment_id == CHUM_UNAUGMENTED_EQUIPMENT ? 0 : 1);
    preview->carry_fits =
        preview->load_after <= preview->carry_capacity_after;
    preview->capacity_limit = CHUM_CYBERWARE_CAPACITY;
    preview->capacity_before =
        member ? game_cyberware_capacity_used(member) : 0;
    preview->capacity_after = preview->capacity_before;
    preview->capacity_fits = true;
    if (member && candidate->slot == CHUM_SLOT_CYBERWARE &&
        candidate->capacity_cost > 0)
        preview->capacity_after += preview->installed ?
            -candidate->capacity_cost : candidate->capacity_cost;
    if (candidate->slot == CHUM_SLOT_CYBERWARE)
        preview->capacity_fits =
            preview->capacity_after <= preview->capacity_limit;
    preview->compatible =
        preview->accessible && preview->carry_fits &&
        preview->capacity_fits;
    preview->price =
        game->mode == GAME_MODE_VENDOR && game->vendor_id >= 0 ?
        game_vendor_quote(
            game, game->vendor_id, owner,
            CHUM_INVENTORY_EQUIPMENT, equipment_id, false) :
        candidate->price;
    preview->affordable = game->credits >= preview->price;
    preview->current_power = current ? current->power : 0;
    preview->candidate_power = candidate->power;
    preview->current_range = current ? current->range : 0;
    preview->candidate_range = candidate->range;
    preview->current_optimal_range =
        current ? current->optimal_range : 0;
    preview->candidate_optimal_range = candidate->optimal_range;
    preview->current_action_cost =
        current ? current->action_cost : 0;
    preview->candidate_action_cost = candidate->action_cost;
    preview->current_accuracy = current ? current->accuracy : 0;
    preview->candidate_accuracy = candidate->accuracy;
    preview->current_magazine = current ? current->magazine : 0;
    preview->candidate_magazine = candidate->magazine;
    preview->current_noise = current ? current->noise : 0;
    preview->candidate_noise = candidate->noise;
    preview->current_carry_bonus = current ? current->carry_bonus : 0;
    preview->candidate_carry_bonus = candidate->carry_bonus;
    preview->current_stealth_modifier =
        current ? current->stealth_modifier : 0;
    preview->candidate_stealth_modifier =
        candidate->stealth_modifier;
    if (!member) return true;

    projected = *member;
    preview->armor_before = member_armor(member);
    preview->magic_before = game_magic_rating(member);
    (void)game_derive_stats(member, &preview->derived_before);
    if (candidate->slot == CHUM_SLOT_WEAPON) {
        projected.weapon_id = equipment_id;
    } else if (candidate->slot == CHUM_SLOT_ARMOR) {
        projected.armor_id = equipment_id;
    } else if (candidate->capacity_cost > 0) {
        uint64_t bit = equipment_bit(equipment_id);
        if (preview->installed) {
            int index;
            projected.installed_cyberware_mask &= ~bit;
            projected.cyberware_id = CHUM_UNAUGMENTED_EQUIPMENT;
            for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index)
                if ((projected.installed_cyberware_mask &
                     equipment_bit(index)) != 0u) {
                    projected.cyberware_id = index;
                    break;
                }
        } else {
            projected.installed_cyberware_mask |= bit;
            projected.integrated_cyberware_mask |= bit;
            projected.cyberware_id = equipment_id;
        }
    }
    preview->armor_after = member_armor(&projected);
    preview->magic_after = game_magic_rating(&projected);
    (void)game_derive_stats(&projected, &preview->derived_after);
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat)
        if (game_derived_stat_value(
                &preview->derived_before,
                (chum_derived_stat)stat) !=
            game_derived_stat_value(
                &preview->derived_after,
                (chum_derived_stat)stat))
            preview->derived_changed_mask |=
                UINT32_C(1) << (unsigned int)stat;
    return true;
}

const char *game_vendor_policy_name(chum_vendor_policy policy)
{
    static const char *const names[CHUM_VENDOR_RESTRICTED + 1] = {
        "LEGAL/GENERAL",
        "WEAPONS/ARMOR",
        "TECHNICAL/DECK",
        "MAGIC",
        "RESTRICTED/UNDERGROUND"
    };
    return policy >= CHUM_VENDOR_GENERAL &&
           policy <= CHUM_VENDOR_RESTRICTED ?
           names[(int)policy] : "INVALID";
}

int game_campaign_local_hour(const game_state *game)
{
    int campaign_hour = game ? game->campaign_hour : 0;
    return (
        campaign_hour % CHUM_CAMPAIGN_DAY_HOURS +
        CHUM_CAMPAIGN_START_LOCAL_HOUR
    ) % CHUM_CAMPAIGN_DAY_HOURS;
}

int game_campaign_day(const game_state *game)
{
    return game ? game->campaign_hour / CHUM_CAMPAIGN_DAY_HOURS + 1 : 1;
}

static int campaign_hour_from_local(int local_hour)
{
    return (
        local_hour - CHUM_CAMPAIGN_START_LOCAL_HOUR +
        CHUM_CAMPAIGN_DAY_HOURS
    ) % CHUM_CAMPAIGN_DAY_HOURS;
}

chum_campaign_phase game_campaign_phase_for(const game_state *game)
{
    int hour = game_campaign_local_hour(game);
    if (hour >= 5 && hour < 8) return CHUM_CAMPAIGN_DAWN;
    if (hour >= 8 && hour < 18) return CHUM_CAMPAIGN_DAY;
    if (hour >= 18 && hour < 21) return CHUM_CAMPAIGN_DUSK;
    return CHUM_CAMPAIGN_NIGHT;
}

const char *game_campaign_phase_name(chum_campaign_phase phase)
{
    static const char *const names[CHUM_CAMPAIGN_PHASE_COUNT] = {
        "DAWN", "DAY", "DUSK", "NIGHT"
    };
    return phase >= CHUM_CAMPAIGN_DAWN &&
           phase < CHUM_CAMPAIGN_PHASE_COUNT ?
           names[(int)phase] : "INVALID";
}

int game_campaign_encounter_pressure(const game_state *game)
{
    return game_campaign_phase_for(game) == CHUM_CAMPAIGN_NIGHT ? 1 : 0;
}

static bool local_hour_in_window(int hour, int open_hour, int close_hour)
{
    if (open_hour == close_hour) return true;
    if (open_hour < close_hour)
        return hour >= open_hour && hour < close_hour;
    return hour >= open_hour || hour < close_hour;
}

bool game_vendor_schedule_open(const game_state *game, int vendor_id)
{
    const chum_vendor *vendor = game_content_vendor(vendor_id);
    return game && vendor &&
           local_hour_in_window(
               game_campaign_local_hour(game),
               vendor->open_hour, vendor->close_hour);
}

int game_transit_fare(const game_state *game, int direction)
{
    int fare;
    chum_campaign_phase phase;
    if (!game || (direction != -1 && direction != 1)) return -1;
    fare = direction > 0 ? 12 : 8;
    phase = game_campaign_phase_for(game);
    if (phase == CHUM_CAMPAIGN_DUSK)
        fare += CHUM_TRANSIT_DUSK_SURCHARGE;
    else if (phase == CHUM_CAMPAIGN_NIGHT)
        fare += CHUM_TRANSIT_NIGHT_SURCHARGE;
    return fare;
}

static bool vendor_policy_accessible(const game_state *game,
                                     const chum_vendor *vendor)
{
    int index;
    if (!game || !vendor ||
        current_district_id(game) != vendor->area_id ||
        !local_hour_in_window(
            game_campaign_local_hour(game),
            vendor->open_hour, vendor->close_hour) ||
        game->mission_stage < vendor->unlock_stage ||
        vendor->faction_id < 0 ||
        vendor->faction_id >= CHUM_FACTION_COUNT ||
        game->faction_reputation[vendor->faction_id] <
            vendor->minimum_faction_reputation ||
        game->reputation < vendor->minimum_global_reputation ||
        (vendor->required_contact_id >= 0 &&
         !game_contact_available(game, vendor->required_contact_id)))
        return false;
    if (vendor->policy == CHUM_VENDOR_GENERAL ||
        vendor->policy == CHUM_VENDOR_WEAPONS)
        return true;
    if (vendor->policy == CHUM_VENDOR_RESTRICTED)
        return true;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_derived_stats derived;
        if (!member_conscious(&game->crew[index]) ||
            game->crew[index].deck_condition <= 0 ||
            !game_derive_stats(&game->crew[index], &derived))
            continue;
        if (vendor->policy == CHUM_VENDOR_TECHNICAL &&
            (derived.matrix_score >= 12 || derived.security_score >= 12))
            return true;
        if (vendor->policy == CHUM_VENDOR_MAGICAL &&
            derived.magic_score >= 12)
            return true;
    }
    return false;
}

static int vendor_price(const game_state *game, const chum_vendor *vendor,
                        int owner, int base, bool selling)
{
    chum_derived_stats derived;
    int social = 0;
    int value;
    if (owner >= 0 && owner < CHUM_CREW_COUNT &&
        game_derive_stats(&game->crew[owner], &derived))
        social = derived.social_score;
    value = (base * vendor->markup + 99) / 100;
    value = maximum_int(1, value - social / 3);
    if (selling) value = maximum_int(1, value * 45 / 100);
    return value;
}

static bool vendor_stocked(const chum_vendor *vendor,
                           chum_inventory_section section, int record_id)
{
    uint32_t bit;
    if (!vendor || record_id < 0 || record_id >= section_count(section))
        return false;
    if (section == CHUM_INVENTORY_EQUIPMENT)
        return (vendor->equipment_mask & equipment_bit(record_id)) != 0u;
    bit = UINT32_C(1) << (unsigned int)record_id;
    if (section == CHUM_INVENTORY_ITEMS)
        return (vendor->item_mask & bit) != 0u;
    return (vendor->ammo_mask & bit) != 0u;
}

int game_vendor_quote(const game_state *game, int vendor_id, int owner,
                      chum_inventory_section section, int record_id,
                      bool selling)
{
    const chum_vendor *vendor = game_content_vendor(vendor_id);
    int base;
    if (!game || !vendor || owner < 0 || owner >= CHUM_CREW_COUNT ||
        !vendor_policy_accessible(game, vendor) ||
        !vendor_stocked(vendor, section, record_id))
        return 0;
    if (section == CHUM_INVENTORY_ITEMS) {
        const chum_item *item = game_content_item(record_id);
        if (!item) return 0;
        base = item->price;
    } else if (section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo = game_content_ammo(record_id);
        if (!ammo) return 0;
        base = ammo->price;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        const chum_equipment *equipment =
            game_content_equipment(record_id);
        if (!equipment) return 0;
        base = equipment->price;
    } else {
        return 0;
    }
    return vendor_price(game, vendor, owner, base, selling);
}

game_event game_open_inventory(game_state *game)
{
    bool stash;
    if (!game ||
        (game->mode != GAME_MODE_WORLD &&
         game->mode != GAME_MODE_SERVICES))
        return GAME_EVENT_NONE;
    stash = game_service_available(game, CHUM_SERVICE_STASH);
    game->mode = GAME_MODE_INVENTORY;
    game->economy_owner = stash ? -1 : game->active_crew;
    game->economy_section = CHUM_INVENTORY_ITEMS;
    game->economy_cursor = 0;
    set_message(game, stash ?
                "Safehouse stash open; transfer preparation is persistent." :
                "Field inventory open; the shared stash is out of reach.");
    return GAME_EVENT_CONFIRM;
}

game_event game_open_vendor(game_state *game)
{
    const chum_area *area;
    const chum_area_action *vendor_action;
    int preferred_vendor = -1;
    int index;
    if (!game || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    area = current_area(game);
    vendor_action = nearby_area_action(
        game, CHUM_AREA_TRIGGER_ACTION,
        CHUM_AREA_EFFECT_VENDOR, true);
    if (vendor_action && area)
        preferred_vendor = area->vendor_id;
    else if (!nearby_area_effect(game, CHUM_AREA_EFFECT_DIALOGUE))
        return GAME_EVENT_NONE;
    for (index = 0; index < CHUM_VENDOR_COUNT; ++index) {
        const chum_vendor *vendor = game_content_vendor(index);
        if (!vendor ||
            (preferred_vendor >= 0 && index != preferred_vendor) ||
            vendor->area_id != current_district_id(game))
            continue;
        if (!game_vendor_schedule_open(game, index)) {
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is closed at %02d:00; hours %02d:00-%02d:00.",
                vendor->name, game_campaign_local_hour(game),
                vendor->open_hour, vendor->close_hour);
            return GAME_EVENT_CONFIRM;
        }
        if (!vendor_policy_accessible(game, vendor)) {
            set_message(game,
                        "This supplier requires more progress, skill, or trust.");
            return GAME_EVENT_CONFIRM;
        }
        game->mode = GAME_MODE_VENDOR;
        game->vendor_id = index;
        game->economy_owner = game->active_crew;
        game->economy_section = CHUM_INVENTORY_ITEMS;
        game->economy_cursor = 0;
        (void)snprintf(game->message, sizeof game->message,
                       "%s opens a priced, policy-filtered catalog.",
                       vendor->name);
        return GAME_EVENT_CONFIRM;
    }
    set_message(game, "No supplier works from this contact point.");
    return GAME_EVENT_CONFIRM;
}

game_event game_economy_move(game_state *game, int dx, int dy)
{
    int count;
    int step;
    if (!game || absolute_int(dx) + absolute_int(dy) != 1 ||
        (game->mode != GAME_MODE_INVENTORY &&
         game->mode != GAME_MODE_VENDOR &&
         game->mode != GAME_MODE_SERVICES))
        return GAME_EVENT_NONE;
    if (dx != 0) {
        if (game->mode == GAME_MODE_INVENTORY &&
            game_service_available(game, CHUM_SERVICE_STASH)) {
            int encoded = game->economy_owner + 1;
            encoded = (encoded + dx + CHUM_CREW_COUNT + 1) %
                      (CHUM_CREW_COUNT + 1);
            game->economy_owner = encoded - 1;
        } else {
            int owner = game->economy_owner < 0 ?
                game->active_crew : game->economy_owner;
            game->economy_owner =
                (owner + dx + CHUM_CREW_COUNT) % CHUM_CREW_COUNT;
        }
        if (game->mode == GAME_MODE_SERVICES &&
            game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL)
            (void)game_service_option_move(game, 1);
        if (game->mode == GAME_MODE_SERVICES &&
            game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT)
            game->service_option =
                maximum_int(1,
                    game->crew_runner_ids[game->economy_owner]);
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_SERVICES) {
        for (step = 0; step < CHUM_SERVICE_COUNT; ++step) {
            game->service_cursor =
                (game->service_cursor + dy + CHUM_SERVICE_COUNT) %
                CHUM_SERVICE_COUNT;
            if (game_service_available(
                    game, (chum_service)game->service_cursor))
                break;
        }
        if (game->service_cursor == CHUM_SERVICE_SPELL_TRAINING &&
            game->service_option >= CHUM_SPELL_COUNT)
            game->service_option = 0;
        if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT)
            game->service_option =
                maximum_int(1,
                    game->crew_runner_ids[game->economy_owner]);
        if (game->service_cursor == CHUM_SERVICE_DECK_UPGRADE &&
            game->service_option >= CHUM_CYBERDECK_COUNT)
            game->service_option = 0;
        if (game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL) {
            const chum_equipment *equipment =
                game_content_equipment(game->service_option);
            const chum_crew_member *member =
                &game->crew[game->economy_owner];
            if (!equipment ||
                equipment->slot != CHUM_SLOT_CYBERWARE ||
                equipment->capacity_cost <= 0 ||
                (member->owned_equipment_mask &
                 equipment_bit(game->service_option)) == 0u)
                (void)game_service_option_move(game, 1);
        }
        return GAME_EVENT_CONFIRM;
    }
    count = section_count(game->economy_section);
    game->economy_cursor =
        (game->economy_cursor + dy + count) % count;
    return GAME_EVENT_CONFIRM;
}

game_event game_economy_toggle_section(game_state *game)
{
    if (!game ||
        (game->mode != GAME_MODE_INVENTORY &&
         game->mode != GAME_MODE_VENDOR))
        return GAME_EVENT_NONE;
    game->economy_section =
        (chum_inventory_section)(((int)game->economy_section + 1) % 3);
    game->economy_cursor = 0;
    return GAME_EVENT_CONFIRM;
}

game_event game_vendor_buy(game_state *game, int owner,
                           chum_inventory_section section, int record_id)
{
    const chum_vendor *vendor;
    bool route_closed;
    int price;
    int quantity = 1;
    if (!game || game->mode != GAME_MODE_VENDOR ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        !(vendor = game_content_vendor(game->vendor_id)) ||
        !vendor_policy_accessible(game, vendor) ||
        !vendor_stocked(vendor, section, record_id))
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(&game->crew[owner])) {
        set_message(game, "This runner is absent from the vendor.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        const chum_item *item = game_content_item(record_id);
        if (!item) return GAME_EVENT_NONE;
        price = vendor_price(game, vendor, owner, item->price, false);
    } else if (section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo = game_content_ammo(record_id);
        if (!ammo) return GAME_EVENT_NONE;
        price = vendor_price(game, vendor, owner, ammo->price, false);
        quantity = ammo->bundle;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        const chum_equipment *equipment =
            game_content_equipment(record_id);
        if (!equipment ||
            (game->crew[owner].owned_equipment_mask &
             equipment_bit(record_id)) != 0u)
            return GAME_EVENT_NONE;
        price = vendor_price(
            game, vendor, owner, equipment->price, false);
    } else {
        return GAME_EVENT_NONE;
    }
    if (!owner_has_capacity(game, owner, section, record_id, quantity)) {
        set_message(game, "Purchase rejected: personal carry is full.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < price) {
        (void)snprintf(game->message, sizeof game->message,
                       "Purchase costs %d credits; only %d remain.",
                       price, game->credits);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= price;
    if (section == CHUM_INVENTORY_ITEMS)
        game->crew[owner].inventory[record_id]++;
    else if (section == CHUM_INVENTORY_AMMO)
        game->crew[owner].ammo[record_id] += quantity;
    else
        game->crew[owner].owned_equipment_mask |=
            equipment_bit(record_id);
    game_advance_campaign_time(game, vendor->fulfillment_hours);
    if (vendor->faction_favor_cost > 0) {
        int *faction_reputation =
            &game->faction_reputation[vendor->faction_id];
        *faction_reputation = maximum_int(
            -10, *faction_reputation - vendor->faction_favor_cost);
    }
    route_closed = !vendor_policy_accessible(game, vendor);
    if (route_closed) {
        game->mode = GAME_MODE_WORLD;
        game->vendor_id = -1;
    }
    (void)snprintf(game->message, sizeof game->message,
                   "%s buys %d unit%s for C%d // route %dH F%d%s.",
                   game_crew_member_name(game, owner), quantity,
                   quantity == 1 ? "" : "s", price,
                   vendor->fulfillment_hours,
                   vendor->faction_favor_cost,
                   route_closed ? " // CACHE CLOSED" : "");
    return GAME_EVENT_REWARD;
}

game_event game_vendor_sell(game_state *game, int owner,
                            chum_inventory_section section, int record_id)
{
    const chum_vendor *vendor;
    int price;
    if (!game || game->mode != GAME_MODE_VENDOR ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        !(vendor = game_content_vendor(game->vendor_id)) ||
        !vendor_policy_accessible(game, vendor) ||
        !vendor_stocked(vendor, section, record_id))
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(&game->crew[owner])) {
        set_message(game, "This runner is absent from the vendor.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        const chum_item *item = game_content_item(record_id);
        if (!item || game->crew[owner].inventory[record_id] < 1)
            return GAME_EVENT_NONE;
        price = vendor_price(game, vendor, owner, item->price, true);
        game->crew[owner].inventory[record_id]--;
    } else if (section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo = game_content_ammo(record_id);
        int quantity;
        if (!ammo || game->crew[owner].ammo[record_id] < 1)
            return GAME_EVENT_NONE;
        quantity = minimum_int(
            ammo->bundle, game->crew[owner].ammo[record_id]);
        price = vendor_price(game, vendor, owner, ammo->price, true);
        price = maximum_int(1, price * quantity / ammo->bundle);
        game->crew[owner].ammo[record_id] -= quantity;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        const chum_equipment *equipment =
            game_content_equipment(record_id);
        uint64_t bit = equipment_bit(record_id);
        if (!equipment || equipment->price < 1 ||
            (game->crew[owner].owned_equipment_mask & bit) == 0u ||
            equipment_is_equipped(&game->crew[owner], record_id))
            return GAME_EVENT_NONE;
        price = vendor_price(
            game, vendor, owner, equipment->price, true);
        game->crew[owner].owned_equipment_mask &= ~bit;
        if (equipment->slot == CHUM_SLOT_WEAPON) {
            game->crew[owner].ammo[equipment->ammo_id] +=
                game->crew[owner].weapon_ammo[record_id];
            game->crew[owner].weapon_ammo[record_id] = 0;
        }
    } else {
        return GAME_EVENT_NONE;
    }
    game->credits += price;
    (void)snprintf(game->message, sizeof game->message,
                   "%s sells selected stock for %d credits.",
                   game_crew_member_name(game, owner), price);
    return GAME_EVENT_REWARD;
}

static int current_battlefield_id(const game_state *game)
{
    if (!game) return -1;
    return game->mission_id >= 0 ? game->mission_id : game->area_id;
}

static char battle_tile(const game_state *game, int x, int y)
{
    const chum_battlefield *field;
    if (!game || x < 0 || x >= CHUM_BATTLE_COLUMNS ||
        y < 0 || y >= CHUM_BATTLE_ROWS)
        return '#';
    field = game_content_battlefield(current_battlefield_id(game));
    return field ? field->rows[y][x] : '#';
}

static bool battle_tile_open(const game_state *game, int x, int y)
{
    char tile = battle_tile(game, x, y);
    return tile != '#' &&
           (tile != 'd' || game->facility_door_open ||
            game->sensors_disabled);
}

static bool battle_occupied(const game_state *game, int x, int y,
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

static bool battle_cover_at(const game_state *game, int x, int y)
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

static bool battle_los(const game_state *game, int x0, int y0, int x1, int y1)
{
    kilix_world_grid grid;
    bool visible = false;
    if (!game ||
        kilix_world_grid_init(
            &grid, CHUM_BATTLE_COLUMNS, CHUM_BATTLE_ROWS, (void *)game,
            battle_cell_walkable, NULL, battle_cell_opaque) != KILIX_WORLD_OK)
        return false;
    return kilix_world_line_of_sight(
               &grid, (kilix_world_cell){(int32_t)x0, (int32_t)y0},
               (kilix_world_cell){(int32_t)x1, (int32_t)y1},
               false, &visible) == KILIX_WORLD_OK && visible;
}

static int battle_distance(int x0, int y0, int x1, int y1)
{
    return absolute_int(x1 - x0) + absolute_int(y1 - y0);
}

static bool facility_battle(const game_state *game)
{
    const chum_site_kit *site_kit = active_site_kit(game);
    char entry_tile;
    if (!facility_active(game)) return false;
    entry_tile =
        world_tile(game, game->player_x, game->player_y);
    if (entry_tile != 'J' && entry_tile != 'D')
        return false;
    if (site_kit)
        return current_battlefield_id(game) ==
               site_kit->battlefield_id;
    return current_battlefield_id(game) == CHUM_FACILITY_BATTLEFIELD;
}

static void secure_facility_objective(
    game_state *game, chum_facility_route route,
    chum_contract_outcome outcome)
{
    uint32_t objectives = CHUM_OBJECTIVE_ARRIVE |
                          CHUM_OBJECTIVE_PACKAGE |
                          CHUM_OBJECTIVE_PROTECT;
    if (!game || !facility_active(game)) return;
    game->facility_objective_secured = 1;
    game->facility_route = route;
    game->stealth_mode = 0;
    if (route == CHUM_FACILITY_TACTICAL)
        objectives |= CHUM_OBJECTIVE_COMBAT;
    if (game->story_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->story_contract.target_area)) {
        game->mission_phase = 4;
        game->extraction_ready = 1;
        game_contract_story_objective(game, objectives, outcome);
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

static void restore_crew_after_failure(game_state *game)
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
    if (game->mission_phase == 2) game->mission_phase = 1;
    game->mission_flags |= UINT32_C(1) << 30;
    if (failed_facility) {
        game->facility_route = CHUM_FACILITY_FAILED;
        game->facility_alert = CHUM_ALERT_LOCKDOWN;
        game->facility_awareness = 100;
        game->facility_noise = 100;
        game->escape_pressure++;
        game->stealth_mode = 0;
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

static void finish_encounter(game_state *game)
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
        set_message(
            game,
            "Hostiles neutralized. Reach the marked objective and interact.");
        return;
    }
    game_advance_campaign_time(game, 1);
    game->mode = GAME_MODE_WORLD;
    game->credits += reward;
    game->action_points = CHUM_MAX_ACTION_POINTS;
    game->cover = 0;
    game->enemy_disabled_turns = 0;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    clear_standard_attack(game);
    clear_enemy_attack(game);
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

static bool damage_enemy(game_state *game, int enemy_index, int raw_damage,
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

static bool trigger_overwatch(game_state *game, int enemy_index)
{
    chum_enemy *enemy = &game->enemies[enemy_index];
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        if (!member_conscious(member) || member->overwatch <= 0) continue;
        if (!enemy_active(enemy)) return false;
        if (battle_distance(member->battle_x, member->battle_y,
                            enemy->x, enemy->y) <= member_weapon_range(member) &&
            battle_los(game, member->battle_x, member->battle_y,
                       enemy->x, enemy->y)) {
            if (!weapon || member->weapon_ammo[member->weapon_id] <= 0) {
                member->overwatch = 0;
                continue;
            }
            member->weapon_ammo[member->weapon_id]--;
            member->overwatch = 0;
            facility_add_noise(game, weapon->noise);
            if (damage_enemy(game, enemy_index,
                             member_weapon_damage(member) + 3, false))
                return true;
            enemy->status = CHUM_STATUS_SUPPRESSED;
            return false;
        }
    }
    return false;
}

static void move_enemy_toward(game_state *game, int enemy_index, int target)
{
    int queue_x[CHUM_BATTLE_COLUMNS * CHUM_BATTLE_ROWS];
    int queue_y[CHUM_BATTLE_COLUMNS * CHUM_BATTLE_ROWS];
    int previous_x[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS];
    int previous_y[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS];
    bool visited[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS] = {{false}};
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
    int index;

    if (!archetype) return;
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
            if (next_x < 0 || next_x >= CHUM_BATTLE_COLUMNS ||
                next_y < 0 || next_y >= CHUM_BATTLE_ROWS ||
                visited[next_y][next_x] ||
                !battle_tile_open(game, next_x, next_y) ||
                battle_occupied(game, next_x, next_y, -1, enemy_index))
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
    enemy->x = goal_x;
    enemy->y = goal_y;
    (void)trigger_overwatch(game, enemy_index);
}

static bool move_enemy_to_adjacent_cover(game_state *game, int enemy_index)
{
    static const int directions[4][2] = {
        {1, 0}, {0, 1}, {0, -1}, {-1, 0}
    };
    chum_enemy *enemy = &game->enemies[enemy_index];
    int index;
    for (index = 0; index < 4; ++index) {
        int next_x = enemy->x + directions[index][0];
        int next_y = enemy->y + directions[index][1];
        if (battle_tile_open(game, next_x, next_y) &&
            battle_cover_at(game, next_x, next_y) &&
            !battle_occupied(game, next_x, next_y, -1, enemy_index)) {
            enemy->x = next_x;
            enemy->y = next_y;
            (void)trigger_overwatch(game, enemy_index);
            return true;
        }
    }
    return false;
}

static bool move_enemy_away(game_state *game, int enemy_index, int target)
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
    enemy->x = best_x;
    enemy->y = best_y;
    (void)trigger_overwatch(game, enemy_index);
    return true;
}

static void damage_crew(game_state *game, int enemy_index,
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

static bool add_stun(game_state *game, int target_index, int amount)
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
    member->battle_x = best_x;
    member->battle_y = best_y;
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
    member->battle_x = best_x;
    member->battle_y = best_y;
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
    (void)damage_enemy(
        game, enemy_index, member_weapon_damage(member) + 1, false);
    return true;
}

static int runner_pressure_score(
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

static bool runner_should_retreat(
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

static chum_runner_ai_action companion_ai_step(
    game_state *game, int crew_index,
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
            &game->crew[game->active_crew];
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

static void companion_posture_phase(game_state *game)
{
    int index;
    for (index = 0;
         index < CHUM_CREW_COUNT && game->mode == GAME_MODE_ENCOUNTER;
         ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_runner_ai_profile *profile;
        if (index == game->active_crew || !member_conscious(member))
            continue;
        profile = crew_runner_ai_profile(game, index);
        (void)companion_ai_step(
            game, index, profile, game->crew_posture[index]);
    }
}

static bool support_heal(game_state *game, int healer_index)
{
    int best = -1;
    int missing = 0;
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
    game->enemies[best].hp = minimum_int(
        game->enemies[best].max_hp, game->enemies[best].hp + 8);
    game->enemies[best].morale =
        minimum_int(100, game->enemies[best].morale + 5);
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

static void enemy_turn(game_state *game)
{
    int index;
    bool disabled = game->enemy_disabled_turns > 0;
    game->combat_cadence_ticks = 0u;
    game->standard_aim_actor = -1;
    game->standard_aim_target = -1;
    if (disabled) game->enemy_disabled_turns--;
    companion_posture_phase(game);
    if (game->mode != GAME_MODE_ENCOUNTER) return;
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
            member_conscious(&game->crew[CHUM_ROLE_DECKER]))
            target = CHUM_ROLE_DECKER;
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
                (void)snprintf(
                    game->message, sizeof game->message,
                    "%s reloads %d round%s instead of attacking.",
                    archetype->name, loaded, loaded == 1 ? "" : "s");
            } else {
                enemy->morale = maximum_int(0, enemy->morale - 15);
                if (enemy->morale == 0)
                    surrender_enemy(game, index);
                else
                    (void)move_enemy_away(game, index, target);
            }
            continue;
        }
        if (enemy->morale <= 12 ||
            (archetype->tactic == CHUM_ENEMY_PRESSURE ?
             enemy->hp * 6 <= enemy->max_hp :
             (archetype->tactic == CHUM_ENEMY_GUARD ?
              enemy->hp * 3 <= enemy->max_hp :
              enemy->hp * 4 <= enemy->max_hp))) {
            if (!move_enemy_away(game, index, target))
                surrender_enemy(game, index);
            continue;
        }
        if ((archetype->ai == CHUM_AI_COVER ||
             archetype->tactic == CHUM_ENEMY_GUARD) &&
            !battle_cover_at(game, enemy->x, enemy->y) &&
            move_enemy_to_adjacent_cover(game, index))
            continue;
        if (archetype->ai == CHUM_AI_BREACHER) {
            if (distance > 1) {
                move_enemy_toward(game, index, target);
            } else {
                enemy->magazine--;
                damage_crew(
                    game, index, target,
                    archetype->damage + 1 +
                    (archetype->tactic == CHUM_ENEMY_PRESSURE ? 1 : 0));
            }
            if (!crew_alive(game)) {
                restore_crew_after_failure(game);
                return;
            }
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
            move_enemy_away(game, index, target))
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
                target == CHUM_ROLE_DECKER)
                damage += 3;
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
                    damage_crew(game, index, target, damage + 1);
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
            move_enemy_toward(game, index, target);
        }
        if (!crew_alive(game)) {
            restore_crew_after_failure(game);
            return;
        }
    }
    if (game->mode != GAME_MODE_ENCOUNTER) return;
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
}

static void spend_action_points(game_state *game, int cost)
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

game_event game_toggle_tactical_pause(game_state *game)
{
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        !enemies_alive(game))
        return GAME_EVENT_NONE;
    game->combat_paused = !game->combat_paused;
    set_message(
        game,
        game->combat_paused ?
        "Tactical command pause: issue orders; the action clock is held." :
        "Live cadence resumed; hostiles and companions act continuously.");
    return GAME_EVENT_CONFIRM;
}

game_event game_spell_select(game_state *game, int crew_index,
                             int direction)
{
    chum_crew_member *member;
    int spell_id;
    int step;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        (direction != -1 && direction != 1) ||
        (game->mode != GAME_MODE_WORLD &&
         game->mode != GAME_MODE_ENCOUNTER &&
         game->mode != GAME_MODE_SERVICES))
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    if (member->known_spell_mask == 0u) {
        set_message(game, "This runner has no learned spells.");
        return GAME_EVENT_CONFIRM;
    }
    spell_id = member->active_spell;
    if (spell_id < 0 || spell_id >= CHUM_SPELL_COUNT)
        spell_id = direction > 0 ? CHUM_SPELL_COUNT - 1 : 0;
    for (step = 0; step < CHUM_SPELL_COUNT; ++step) {
        const chum_spell *spell;
        spell_id =
            (spell_id + direction + CHUM_SPELL_COUNT) % CHUM_SPELL_COUNT;
        if ((member->known_spell_mask & spell_bit(spell_id)) == 0u)
            continue;
        member->active_spell = spell_id;
        spell = game_content_spell(spell_id);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s prepares %s // %s // potency %d // drain %d.",
            game_crew_member_name(game, crew_index), spell->name,
            game_spell_role_name(spell->role), spell->potency,
            spell->drain);
        return GAME_EVENT_CONFIRM;
    }
    return GAME_EVENT_NONE;
}

game_event game_spell_release(game_state *game, int crew_index)
{
    chum_crew_member *member;
    const chum_spell *spell;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    spell = game_content_spell(member->sustained_spell);
    if (!spell) {
        set_message(game, "No sustained spell is active.");
        return GAME_EVENT_CONFIRM;
    }
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    if (spell->role == CHUM_SPELL_CONCEALMENT)
        game->stealth_mode = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "%s releases %s; full magic rating returns.",
                   game_crew_member_name(game, crew_index), spell->name);
    return GAME_EVENT_CONFIRM;
}

static int spell_drain(const chum_crew_member *member,
                       const chum_spell *spell)
{
    return maximum_int(
        1, spell->drain -
           member->attributes[CHUM_ATTRIBUTE_WILL] / 3);
}

static void start_spell_feedback(
    game_state *game, int crew_index, int spell_id,
    int target, int force, int resistance, int drain, bool resisted)
{
    if (!game) return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        resisted ? CHUM_SPECIAL_RESISTED : CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        crew_index,
        target,
        spell_id,
        force,
        resistance,
        drain,
        0
    };
    game->flash_ticks = maximum_int(game->flash_ticks, 4);
}

game_event game_spell_cast(game_state *game, int crew_index)
{
    chum_crew_member *member;
    const chum_spell *spell;
    const chum_enemy_archetype *archetype = NULL;
    chum_enemy *enemy = NULL;
    int rating;
    int drain;
    int attack = 0;
    int resistance = 0;
    int index;
    bool resisted = false;
    bool incapacitated;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        game->action_points < 2)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    spell = game_content_spell(member->active_spell);
    if (!member_conscious(member) || !spell ||
        (member->known_spell_mask &
         spell_bit(member->active_spell)) == 0u)
        return GAME_EVENT_NONE;
    rating = game_magic_rating(member);
    if (rating <= 0) {
        set_message(game, "Integration strain leaves no magic to channel.");
        return GAME_EVENT_CONFIRM;
    }
    attack = rating + spell->potency;
    if (spell->role == CHUM_SPELL_OFFENSIVE ||
        spell->role == CHUM_SPELL_MANIPULATION) {
        int distance;
        if (game->target_enemy < 0 ||
            game->target_enemy >= game->enemy_count ||
            !enemy_active(&game->enemies[game->target_enemy]))
            game->target_enemy =
                next_living_enemy(game, game->target_enemy);
        if (game->target_enemy < 0) return GAME_EVENT_NONE;
        enemy = &game->enemies[game->target_enemy];
        archetype = game_content_enemy(enemy->archetype);
        distance = battle_distance(
            member->battle_x, member->battle_y, enemy->x, enemy->y);
        if (!archetype || distance > spell->range ||
            !battle_los(game, member->battle_x, member->battle_y,
                        enemy->x, enemy->y)) {
            (void)snprintf(
                game->message, sizeof game->message,
                "%s requires line of sight within range %d.",
                spell->name, spell->range);
            return GAME_EVENT_CONFIRM;
        }
        attack = rating + spell->potency +
                 (int)(next_random(game) % UINT32_C(6));
        resistance = archetype->perception + enemy->alert * 2 +
                     (int)(next_random(game) % UINT32_C(6));
        resisted = attack <= resistance;
    }
    drain = spell_drain(member, spell);
    start_spell_feedback(
        game, crew_index, member->active_spell,
        enemy ? game->target_enemy : -1,
        attack, resistance, drain, resisted);
    incapacitated = add_stun(game, crew_index, drain);
    facility_add_noise(game, maximum_int(1, spell->drain - 1));
    if (incapacitated && !crew_alive(game)) {
        restore_crew_after_failure(game);
        set_message(
            game,
            "Spell drain drops the last runner. The crew wakes at the safehouse.");
        return GAME_EVENT_ATTACK;
    }
    if (spell->sustained && !incapacitated) {
        member->sustained_spell = member->active_spell;
        member->magic_barrier = 0;
    }
    if (spell->role == CHUM_SPELL_OFFENSIVE) {
        if (!resisted) {
            int target_index = game->target_enemy;
            bool ended = damage_enemy(
                game, target_index, spell->potency + rating / 2, true);
            if (ended) return GAME_EVENT_HIT;
            (void)snprintf(
                game->message, sizeof game->message,
                "%s pierces armor: force %d beats resistance %d; drain %d.",
                spell->name, attack, resistance, drain);
        } else {
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is resisted %d/%d; the caster still takes %d Stun.",
                spell->name, resistance, attack, drain);
        }
    } else if (spell->role == CHUM_SPELL_DEFENSIVE) {
        member->magic_barrier = spell->potency + rating / 2;
            (void)snprintf(
                game->message, sizeof game->message,
                "%s force %d raises barrier %d; sustain -2; drain %d.",
                spell->name, attack, member->magic_barrier, drain);
    } else if (spell->role == CHUM_SPELL_HEALING) {
        int restored = minimum_int(
            member->max_hp - member->hp,
            spell->potency + rating / 3);
        member->hp += maximum_int(0, restored);
            (void)snprintf(
                game->message, sizeof game->message,
                "%s force %d restores %d physical condition; drain %d.",
                spell->name, attack, maximum_int(0, restored), drain);
    } else if (spell->role == CHUM_SPELL_DETECTION) {
        for (index = 0; index < game->enemy_count; ++index)
            if (enemy_active(&game->enemies[index]))
                game->enemies[index].status = CHUM_STATUS_MARKED;
        game->facility_awareness =
            maximum_int(0, game->facility_awareness - spell->potency);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s force %d marks hostiles and reads intent; drain %d.",
            spell->name, attack, drain);
    } else if (spell->role == CHUM_SPELL_CONCEALMENT) {
        game->stealth_mode = facility_active(game) ? 1 : game->stealth_mode;
        game->facility_awareness =
            maximum_int(0, game->facility_awareness - spell->potency);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s force %d blurs the crew; sustain -2; drain %d.",
            spell->name, attack, drain);
    } else if (!resisted) {
        enemy->status = CHUM_STATUS_JAMMED;
        enemy->morale = maximum_int(0, enemy->morale - spell->potency);
        game->enemy_disabled_turns = 1;
        (void)snprintf(
            game->message, sizeof game->message,
            "%s bends motion: force %d beats resistance %d; drain %d.",
            spell->name, attack, resistance, drain);
    } else {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s is resisted %d/%d; the caster still takes %d Stun.",
            spell->name, resistance, attack, drain);
    }
    spend_action_points(game, 2);
    return incapacitated ? GAME_EVENT_ATTACK :
           (resisted ? GAME_EVENT_ATTACK : GAME_EVENT_HIT);
}

bool game_derive_stats(const chum_crew_member *member,
                       chum_derived_stats *derived)
{
    if (!member || !derived) return false;
    derived->physical_max =
        40 + member->attributes[CHUM_ATTRIBUTE_GRIT] * 8 +
        member->attributes[CHUM_ATTRIBUTE_POWER] * 4 +
        member_cyberware_effect(
            member, CHUM_CYBERWARE_RESILIENCE) * 3;
    derived->stun_max =
        8 + member->attributes[CHUM_ATTRIBUTE_WILL] * 2 +
        member_cyberware_effect(
            member, CHUM_CYBERWARE_RESILIENCE);
    derived->initiative =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] * 2 +
        member->attributes[CHUM_ATTRIBUTE_LOGIC] +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX);
    derived->defense =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] +
        member->attributes[CHUM_ATTRIBUTE_GRIT] +
        member->skills[CHUM_SKILL_SECURITY] +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX) +
        member_cyberware_effect(member, CHUM_CYBERWARE_SENSOR);
    derived->firearm_score =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] +
        member->skills[CHUM_SKILL_FIREARMS] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX);
    derived->close_combat_score =
        member->attributes[CHUM_ATTRIBUTE_POWER] +
        member->skills[CHUM_SKILL_CLOSE_COMBAT] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX);
    derived->matrix_score =
        member->attributes[CHUM_ATTRIBUTE_LOGIC] +
        member->skills[CHUM_SKILL_MATRIX] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_MATRIX);
    derived->social_score =
        member->attributes[CHUM_ATTRIBUTE_PRESENCE] +
        member->skills[CHUM_SKILL_SOCIAL] * 2;
    derived->security_score =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] +
        member->skills[CHUM_SKILL_SECURITY] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_CONTROL) +
        member_cyberware_effect(member, CHUM_CYBERWARE_SENSOR);
    derived->magic_score = game_magic_rating(member);
    return true;
}

int game_derived_stat_value(const chum_derived_stats *derived,
                            chum_derived_stat stat)
{
    if (!derived) return -1;
    switch (stat) {
    case CHUM_DERIVED_PHYSICAL_MAX:
        return derived->physical_max;
    case CHUM_DERIVED_STUN_MAX:
        return derived->stun_max;
    case CHUM_DERIVED_INITIATIVE:
        return derived->initiative;
    case CHUM_DERIVED_DEFENSE:
        return derived->defense;
    case CHUM_DERIVED_FIREARMS:
        return derived->firearm_score;
    case CHUM_DERIVED_CLOSE_COMBAT:
        return derived->close_combat_score;
    case CHUM_DERIVED_MATRIX:
        return derived->matrix_score;
    case CHUM_DERIVED_SOCIAL:
        return derived->social_score;
    case CHUM_DERIVED_SECURITY:
        return derived->security_score;
    case CHUM_DERIVED_MAGIC:
        return derived->magic_score;
    }
    return -1;
}

bool game_validate_build(const chum_crew_member *member,
                         char *error, size_t error_size)
{
    const char *message = NULL;
    int index;
    if (!member) message = "runner build is null";
    for (index = 0; !message && index < CHUM_ATTRIBUTE_COUNT; ++index)
        if (member->attributes[index] < CHUM_ATTRIBUTE_MIN ||
            member->attributes[index] > CHUM_ATTRIBUTE_MAX)
            message = "runner attribute is outside the 1-8 cap";
    for (index = 0; !message && index < CHUM_SKILL_COUNT; ++index)
        if (member->skills[index] < 0 ||
            member->skills[index] > CHUM_SKILL_MAX)
            message = "runner skill is outside the 0-8 cap";
        else if (member->skills[index] >
                 member->attributes[SKILL_ATTRIBUTES[index]] + 1)
            message = "runner skill exceeds its linked attribute prerequisite";
    if (message && error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    else if (!message && error && error_size)
        error[0] = '\0';
    return message == NULL;
}

static uint64_t equipment_bit(int equipment_id)
{
    return equipment_id >= 0 && equipment_id < 64 ?
           UINT64_C(1) << (unsigned int)equipment_id : UINT64_C(0);
}

static uint32_t spell_bit(int spell_id)
{
    return spell_id >= 0 && spell_id < 32 ?
           UINT32_C(1) << (unsigned int)spell_id : 0u;
}

static uint32_t program_bit(int program_id)
{
    return program_id >= 0 && program_id < 32 ?
           UINT32_C(1) << (unsigned int)program_id : 0u;
}

static uint32_t matrix_file_bit(int file_id)
{
    return file_id >= 0 && file_id < 32 ?
           UINT32_C(1) << (unsigned int)file_id : 0u;
}

static int mask_count(uint32_t mask)
{
    int count = 0;
    while (mask != 0u) {
        count += (int)(mask & UINT32_C(1));
        mask >>= 1;
    }
    return count;
}

static int equipment_mask_count(uint64_t mask)
{
    int count = 0;
    while (mask != UINT64_C(0)) {
        count += (int)(mask & UINT64_C(1));
        mask >>= 1;
    }
    return count;
}

int game_program_memory_used(const chum_crew_member *member)
{
    int program_id;
    int used = 0;
    if (!member) return 0;
    for (program_id = 0; program_id < CHUM_PROGRAM_COUNT; ++program_id) {
        const chum_program_record *program;
        if ((member->active_program_mask & program_bit(program_id)) == 0u)
            continue;
        program = game_content_program(program_id);
        if (program) used += program->size;
    }
    return used;
}

int game_matrix_storage_used(const chum_crew_member *member)
{
    int file_id;
    int used = 0;
    if (!member) return 0;
    for (file_id = 0; file_id < CHUM_MATRIX_FILE_COUNT; ++file_id) {
        const chum_matrix_file *file;
        if ((member->matrix_file_mask & matrix_file_bit(file_id)) == 0u)
            continue;
        file = game_content_matrix_file(file_id);
        if (file) used += file->size;
    }
    return used;
}

static int carried_load(const int items[CHUM_ITEM_COUNT],
                        const int ammo[CHUM_AMMO_COUNT],
                        uint64_t equipment_mask)
{
    int load = equipment_mask_count(
        equipment_mask & ~equipment_bit(CHUM_UNAUGMENTED_EQUIPMENT));
    int index;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        load += items[index];
    for (index = 0; index < CHUM_AMMO_COUNT; ++index) {
        const chum_ammo *ammunition = game_content_ammo(index);
        if (ammunition)
            load += (ammo[index] + ammunition->bundle - 1) /
                    ammunition->bundle;
    }
    return load;
}

int game_inventory_load(const game_state *game, int owner)
{
    if (!game || owner < -1 || owner >= CHUM_CREW_COUNT) return -1;
    if (owner < 0)
        return carried_load(
            game->inventory, game->stash_ammo, game->stash_equipment_mask);
    return carried_load(
        game->crew[owner].inventory, game->crew[owner].ammo,
        game->crew[owner].owned_equipment_mask);
}

static bool safehouse_access(const game_state *game)
{
    return nearby_area_effect(game, CHUM_AREA_EFFECT_SAFEHOUSE);
}

static bool transit_stop_access(const game_state *game)
{
    return nearby_area_effect(game, CHUM_AREA_EFFECT_TRANSIT);
}

bool game_service_available(const game_state *game, chum_service service)
{
    const chum_area *area;
    if (!game || service < CHUM_SERVICE_STASH ||
        service >= CHUM_SERVICE_COUNT)
        return false;
    if (safehouse_access(game))
        return true;
    if (transit_stop_access(game))
        return service == CHUM_SERVICE_TRANSIT_FORWARD ||
               service == CHUM_SERVICE_TRANSIT_BACK;
    area = current_area(game);
    return area &&
           nearby_area_effect(game, CHUM_AREA_EFFECT_SERVICE) &&
           (area->service_mask &
            (UINT32_C(1) << (unsigned int)service)) != 0u;
}

static bool service_access(const game_state *game)
{
    int service;
    for (service = CHUM_SERVICE_STASH;
         service < CHUM_SERVICE_COUNT; ++service)
        if (game_service_available(game, (chum_service)service))
            return true;
    return false;
}

static void load_owned_weapons(chum_crew_member *member)
{
    int index;
    if (!member) return;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_WEAPON &&
            (member->owned_equipment_mask & equipment_bit(index)) != 0u)
            member->weapon_ammo[index] = equipment->magazine;
    }
}

static void sync_member_derived(chum_crew_member *member, bool refill)
{
    chum_derived_stats derived;
    int old_hp_max;
    int old_stun_max;
    if (!member || !game_derive_stats(member, &derived)) return;
    old_hp_max = member->max_hp;
    old_stun_max = member->max_stun;
    member->max_hp = derived.physical_max;
    member->max_stun = derived.stun_max;
    member->armor = member->attributes[CHUM_ATTRIBUTE_GRIT] / 2;
    if (refill || old_hp_max < 1)
        member->hp = member->max_hp;
    else
        member->hp = minimum_int(
            member->max_hp,
            member->hp + maximum_int(0, member->max_hp - old_hp_max));
    if (refill || old_stun_max < 1)
        member->stun = 0;
    else
        member->stun = minimum_int(member->stun, member->max_stun);
}

static void initialize_member(
    chum_crew_member *member, const int attributes[CHUM_ATTRIBUTE_COUNT],
    const int skills[CHUM_SKILL_COUNT], int weapon_id, int armor_id,
    int cyberware_id, int loyalty, int advancement, int availability,
    int fee, int battle_y)
{
    int index;
    if (!member) return;
    (void)memset(member, 0, sizeof *member);
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        member->attributes[index] = attributes[index];
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        member->skills[index] = skills[index];
    member->weapon_id = weapon_id;
    member->armor_id = armor_id;
    member->cyberware_id = cyberware_id;
    member->owned_equipment_mask =
        equipment_bit(weapon_id) | equipment_bit(armor_id) |
        equipment_bit(cyberware_id) |
        equipment_bit(CHUM_UNAUGMENTED_EQUIPMENT);
    if (game_content_equipment(cyberware_id) &&
        game_content_equipment(cyberware_id)->capacity_cost > 0) {
        member->installed_cyberware_mask = equipment_bit(cyberware_id);
        member->integrated_cyberware_mask = equipment_bit(cyberware_id);
    }
    member->known_spell_mask =
        skills[CHUM_SKILL_MAGIC] >= 5 ?
        spell_bit(0) | spell_bit(4) : 0u;
    member->active_spell =
        member->known_spell_mask != 0u ? 0 : -1;
    member->sustained_spell = -1;
    member->loyalty = loyalty;
    member->advancement = advancement;
    member->availability = availability;
    member->fee = fee;
    member->runner_state = CHUM_RUNNER_ACTIVE;
    member->deck_id = skills[CHUM_SKILL_MATRIX] >= 7 ? 2 :
                      (skills[CHUM_SKILL_MATRIX] >= 5 ? 1 : 0);
    if (member->deck_id == 2)
        member->active_program_mask =
            program_bit(CHUM_PROGRAM_SPOOF) |
            program_bit(CHUM_PROGRAM_SLEAZE) |
            program_bit(CHUM_PROGRAM_SPIKE) |
            program_bit(CHUM_PROGRAM_AEGIS) |
            program_bit(CHUM_PROGRAM_PROBE);
    else if (member->deck_id == 1)
        member->active_program_mask =
            program_bit(CHUM_PROGRAM_SPOOF) |
            program_bit(CHUM_PROGRAM_SLEAZE) |
            program_bit(CHUM_PROGRAM_AEGIS) |
            program_bit(CHUM_PROGRAM_PROBE);
    else
        member->active_program_mask =
            program_bit(CHUM_PROGRAM_SPOOF) |
            program_bit(CHUM_PROGRAM_AEGIS) |
            program_bit(CHUM_PROGRAM_PROBE);
    member->program_library_mask = member->active_program_mask;
    if (member->deck_id == 2)
        member->program_library_mask =
            (UINT32_C(1) << CHUM_PROGRAM_COUNT) - UINT32_C(1);
    else if (member->deck_id == 1)
        member->program_library_mask |=
            program_bit(CHUM_PROGRAM_SIPHON);
    member->deck_condition =
        game_content_cyberdeck(member->deck_id)->max_condition;
    member->max_edge = 2 +
        (attributes[CHUM_ATTRIBUTE_WILL] +
         attributes[CHUM_ATTRIBUTE_PRESENCE]) / 4;
    member->edge = member->max_edge;
    member->status = CHUM_STATUS_CLEAR;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    member->battle_x = 1;
    member->battle_y = battle_y;
    member->inventory[0] = 1;
    if (game_content_equipment(weapon_id) &&
        game_content_equipment(weapon_id)->ammo_id >= 0) {
        int ammo_id = game_content_equipment(weapon_id)->ammo_id;
        member->ammo[ammo_id] = game_content_ammo(ammo_id)->bundle * 2;
    }
    load_owned_weapons(member);
    sync_member_derived(member, true);
}

static bool apply_starter_archetype(game_state *game, int archetype_id)
{
    const chum_starter_archetype *archetype =
        game_content_starter_archetype(archetype_id);
    if (!game || !archetype) return false;
    initialize_member(
        &game->crew[0], archetype->attributes, archetype->skills,
        archetype->weapon_id, archetype->armor_id,
        archetype->cyberware_id, 5, 6, 100, 0, 1);
    game->crew[0].inventory[1] = 1;
    game->crew[0].inventory[3] = 1;
    game->starter_archetype = archetype_id;
    game->crew_posture[0] =
        game_content_runner_ai_profile(archetype->ai_profile_id) ?
        game_content_runner_ai_profile(
            archetype->ai_profile_id)->default_posture :
        CHUM_POSTURE_HOLD;
    game->crew_runner_ids[0] = 0;
    game->runner_roster[0] = game->crew[0];
    return true;
}

static bool initialize_recruit_record(chum_crew_member *member,
                                      int runner_id)
{
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    if (!member || !runner) return false;
    initialize_member(
        member, runner->attributes, runner->skills,
        runner->weapon_id, runner->armor_id, runner->cyberware_id,
        runner->loyalty, 4, runner->availability, runner->fee,
        1 + (runner_id % CHUM_CREW_COUNT) * 2);
    member->runner_state = runner->player_character ?
        CHUM_RUNNER_ACTIVE : CHUM_RUNNER_AVAILABLE;
    if (runner_id == 1) member->inventory[2] = 1;
    return true;
}

static void initialize_recruitable_roster(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
        (void)initialize_recruit_record(
            &game->runner_roster[index], index);
    game->crew_runner_ids[0] = 0;
    game->crew_runner_ids[1] = 1;
    game->crew_runner_ids[2] = 2;
    game->runner_roster[0] = game->crew[0];
    for (index = 1; index < CHUM_CREW_COUNT; ++index) {
        game->crew[index] = game->runner_roster[index];
        game->crew[index].runner_state = CHUM_RUNNER_ACTIVE;
        game->crew[index].battle_x = 1;
        game->crew[index].battle_y = 1 + index * 2;
        game->runner_roster[index] = game->crew[index];
    }
}

static void normalize_migrated_roster(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
        (void)initialize_recruit_record(
            &game->runner_roster[index], index);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        game->crew_runner_ids[index] = index;
        game->runner_roster[index] = game->crew[index];
    }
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

static int character_section_size(int section)
{
    if (section == CHUM_CHARACTER_ATTRIBUTES)
        return CHUM_ATTRIBUTE_COUNT;
    if (section == CHUM_CHARACTER_SKILLS)
        return CHUM_SKILL_COUNT;
    if (section == CHUM_CHARACTER_DERIVED)
        return CHUM_DERIVED_STAT_COUNT;
    return 0;
}

game_event game_open_character(game_state *game)
{
    if (!game || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    game->mode = GAME_MODE_CHARACTER;
    game->character_crew = game->active_crew;
    game->character_section = CHUM_CHARACTER_ATTRIBUTES;
    game->character_cursor = 0;
    set_message(game, "Character sheet opened. Purchases are final.");
    return GAME_EVENT_CONFIRM;
}

game_event game_character_toggle_section(game_state *game)
{
    if (!game || game->mode != GAME_MODE_CHARACTER)
        return GAME_EVENT_NONE;
    game->character_section =
        (game->character_section + 1) % CHUM_CHARACTER_SECTION_COUNT;
    game->character_cursor = 0;
    if (game->character_section == CHUM_CHARACTER_ATTRIBUTES)
        set_message(
            game, "Attributes improve several derived scores at once.");
    else if (game->character_section == CHUM_CHARACTER_SKILLS)
        set_message(
            game,
            "Skill upgrades use linked attributes as prerequisites.");
    else
        set_message(
            game,
            "Derived scores show their formula and gameplay effect.");
    return GAME_EVENT_CONFIRM;
}

int game_attribute_upgrade_cost(const chum_crew_member *member,
                                chum_attribute attribute)
{
    if (!member || attribute < CHUM_ATTRIBUTE_POWER ||
        attribute > CHUM_ATTRIBUTE_PRESENCE ||
        member->attributes[(int)attribute] >= CHUM_ATTRIBUTE_MAX)
        return -1;
    return member->attributes[(int)attribute] + 2;
}

int game_skill_upgrade_cost(const chum_crew_member *member,
                            chum_skill skill)
{
    int current;
    if (!member || skill < CHUM_SKILL_FIREARMS ||
        skill > CHUM_SKILL_MAGIC)
        return -1;
    current = member->skills[(int)skill];
    if (current >= CHUM_SKILL_MAX ||
        current + 1 >
            member->attributes[SKILL_ATTRIBUTES[(int)skill]] + 1)
        return -1;
    return current + 1;
}

bool game_character_upgrade_preview(
    const chum_crew_member *member,
    chum_character_section section, int selection,
    chum_character_upgrade_preview *preview)
{
    chum_character_upgrade_preview result = {0};
    chum_crew_member upgraded;
    int stat;
    if (!member || !preview ||
        (section != CHUM_CHARACTER_ATTRIBUTES &&
         section != CHUM_CHARACTER_SKILLS) ||
        selection < 0 ||
        (section == CHUM_CHARACTER_ATTRIBUTES &&
         selection >= CHUM_ATTRIBUTE_COUNT) ||
        (section == CHUM_CHARACTER_SKILLS &&
         selection >= CHUM_SKILL_COUNT) ||
        !game_derive_stats(member, &result.before))
        return false;
    result.section = section;
    result.selection = selection;
    upgraded = *member;
    if (section == CHUM_CHARACTER_ATTRIBUTES) {
        result.current_rank = member->attributes[selection];
        result.cost = game_attribute_upgrade_cost(
            member, (chum_attribute)selection);
        if (result.cost >= 0)
            upgraded.attributes[selection]++;
    } else {
        result.current_rank = member->skills[selection];
        result.cost = game_skill_upgrade_cost(
            member, (chum_skill)selection);
        if (result.cost >= 0)
            upgraded.skills[selection]++;
    }
    result.available = result.cost >= 0;
    result.affordable =
        result.available && member->advancement >= result.cost;
    result.next_rank =
        result.current_rank + (result.available ? 1 : 0);
    if (result.available) {
        if (!game_derive_stats(&upgraded, &result.after))
            return false;
    } else {
        result.after = result.before;
    }
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat)
        if (game_derived_stat_value(
                &result.before, (chum_derived_stat)stat) !=
            game_derived_stat_value(
                &result.after, (chum_derived_stat)stat))
            result.changed_mask |=
                UINT32_C(1) << (unsigned int)stat;
    *preview = result;
    return true;
}

bool game_advancement_refunds_allowed(void)
{
    return false;
}

game_event game_buy_attribute(game_state *game, int crew_index,
                              chum_attribute attribute)
{
    chum_crew_member *member;
    int cost;
    if (!game || game->mode != GAME_MODE_CHARACTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    cost = game_attribute_upgrade_cost(member, attribute);
    if (cost < 0) {
        set_message(game, "That attribute is already at its hard cap.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->advancement < cost) {
        (void)snprintf(game->message, sizeof game->message,
                       "%s needs %d advancement; %d is available.",
                       game_attribute_name(attribute), cost,
                       member->advancement);
        return GAME_EVENT_CONFIRM;
    }
    member->advancement -= cost;
    member->attributes[(int)attribute]++;
    sync_member_derived(member, false);
    (void)snprintf(game->message, sizeof game->message,
                   "%s raises %s to %d for %d advancement.",
                   game_crew_member_name(game, crew_index),
                   game_attribute_name(attribute),
                   member->attributes[(int)attribute], cost);
    return GAME_EVENT_REWARD;
}

game_event game_buy_skill(game_state *game, int crew_index,
                          chum_skill skill)
{
    chum_crew_member *member;
    int cost;
    if (!game || game->mode != GAME_MODE_CHARACTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    cost = game_skill_upgrade_cost(member, skill);
    if (cost < 0) {
        set_message(
            game,
            "Skill cap or linked-attribute prerequisite blocks that upgrade.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->advancement < cost) {
        (void)snprintf(game->message, sizeof game->message,
                       "%s needs %d advancement; %d is available.",
                       game_skill_name(skill), cost, member->advancement);
        return GAME_EVENT_CONFIRM;
    }
    member->advancement -= cost;
    member->skills[(int)skill]++;
    (void)snprintf(game->message, sizeof game->message,
                   "%s raises %s to %d for %d advancement.",
                   game_crew_member_name(game, crew_index),
                   game_skill_name(skill),
                   member->skills[(int)skill], cost);
    return GAME_EVENT_REWARD;
}

static uint32_t cinematic_bit(int cinematic_id)
{
    return cinematic_id >= 0 && cinematic_id < 32 ?
           UINT32_C(1) << (unsigned int)cinematic_id : 0u;
}

static game_event start_mission_cinematic(
    game_state *game, int mission_id, chum_story_trigger trigger)
{
    const chum_mission *mission = game_content_mission(mission_id);
    if (!game || !mission || mission->cinematic_trigger != trigger ||
        (mission->cinematic_requires_supportive &&
         (game->consequence_flags &
          (UINT32_C(1) << (unsigned int)mission_id)) != 0u) ||
        (game->cinematic_seen_mask &
         cinematic_bit(mission->cinematic_id)) != 0u)
        return GAME_EVENT_NONE;
    return game_cinematic_start(game, mission->cinematic_id);
}

static int latest_seen_cinematic(const game_state *game)
{
    int index;
    if (!game) return -1;
    for (index = game_content_cinematic_count() - 1; index >= 0; --index)
        if ((game->cinematic_seen_mask & cinematic_bit(index)) != 0u)
            return index;
    return -1;
}

static int pending_interlude_after_cinematic(const game_state *game,
                                             int cinematic_id)
{
    int index;
    if (!game) return -1;
    for (index = 0; index < CHUM_INTERLUDE_COUNT; ++index) {
        const chum_interlude *interlude = game_content_interlude(index);
        const chum_mission *mission = interlude ?
            game_content_mission(interlude->trigger_after_mission) : NULL;
        if (interlude && mission &&
            cinematic_id == mission->cinematic_id &&
            game->mission_stage > interlude->trigger_after_mission &&
            (game->cinematic_seen_mask &
             cinematic_bit(interlude->next_cinematic)) == 0u)
            return index;
    }
    return -1;
}

static int finale_ending_cinematic(const game_state *game)
{
    int choice;
    bool high_trust;
    if (!game || game->mission_stage != CHUM_MISSION_COUNT ||
        (game->mission_flags &
         (UINT32_C(1) << (CHUM_MISSION_COUNT - 1))) == 0u)
        return -1;
    choice = game_dialogue_recorded_choice(
        game, CHUM_DIALOGUE_COUNT - 1);
    if (choice == 0) return CHUM_CINEMATIC_BREAKWATER;
    if (choice == 2) return CHUM_CINEMATIC_GLASS_HARBOR;
    if (choice == 3) return CHUM_CINEMATIC_PRICE_OF_FRIENDS;
    if (choice != 1) return -1;
    high_trust =
        member_on_active_roster(&game->crew[0]) &&
        member_on_active_roster(&game->crew[1]) &&
        member_on_active_roster(&game->crew[2]) &&
        game_loyalty_band_for(game->crew[0].loyalty) ==
            CHUM_LOYALTY_TRUSTED &&
        game_loyalty_band_for(game->crew[1].loyalty) ==
            CHUM_LOYALTY_TRUSTED &&
        game_loyalty_band_for(game->crew[2].loyalty) ==
            CHUM_LOYALTY_TRUSTED;
    return high_trust &&
           game_dialogue_recorded_choice(game, 10) == 2 ?
           CHUM_CINEMATIC_NO_ONE_IS_BAIT :
           CHUM_CINEMATIC_GLASS_HARBOR;
}

static game_event start_pending_finale_ending(game_state *game,
                                              int finished_cinematic)
{
    int ending_id;
    if (!game || finished_cinematic != CHUM_CINEMATIC_EXTRACTION)
        return GAME_EVENT_NONE;
    ending_id = finale_ending_cinematic(game);
    if (ending_id < 0 ||
        (game->cinematic_seen_mask & cinematic_bit(ending_id)) != 0u)
        return GAME_EVENT_NONE;
    return game_cinematic_start(game, ending_id);
}

static game_event start_interlude(game_state *game, int interlude_id)
{
    const chum_interlude *interlude =
        game_content_interlude(interlude_id);
    if (!game || !interlude || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    game->mode = GAME_MODE_INTERLUDE;
    game->interlude_id = interlude_id;
    game->interlude_page = 0;
    game_accessibility_reset_text(game);
    (void)snprintf(game->message, sizeof game->message,
                   "Story: %.76s", interlude->title);
    return GAME_EVENT_CONFIRM;
}

static game_event finish_cinematic(game_state *game, bool skipped)
{
    const chum_cinematic *cinematic;
    game_mode destination;
    int finished_id;
    int interlude_id;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    finished_id = game->cinematic_id;
    cinematic = game_content_cinematic(game->cinematic_id);
    destination = game->cinematic_return_mode;
    if (cinematic)
        game->cinematic_seen_mask |= cinematic_bit(game->cinematic_id);
    if (destination != GAME_MODE_WORLD && destination != GAME_MODE_JOURNAL)
        destination = GAME_MODE_WORLD;
    game->mode = destination;
    game->cinematic_id = -1;
    game->cinematic_page = 0;
    game->cinematic_elapsed_ticks = 0u;
    game->cinematic_skip_held = 0;
    game->cinematic_skip_ticks = 0;
    game_accessibility_reset_text(game);
    set_message(game, skipped ?
                "Cinematic skipped. Replay remains available in the journal." :
                "Cinematic complete. Replay added to the journal.");
    interlude_id = destination == GAME_MODE_WORLD ?
        pending_interlude_after_cinematic(game, finished_id) : -1;
    if (interlude_id >= 0)
        return start_interlude(game, interlude_id);
    if (destination == GAME_MODE_WORLD &&
        start_pending_finale_ending(game, finished_id) ==
            GAME_EVENT_CINEMATIC)
        return GAME_EVENT_CINEMATIC;
    return GAME_EVENT_CONFIRM;
}

game_event game_cinematic_start(game_state *game, int cinematic_id)
{
    const chum_cinematic *cinematic = game_content_cinematic(cinematic_id);
    game_mode return_mode;
    if (!game || !cinematic ||
        (game->mode != GAME_MODE_WORLD && game->mode != GAME_MODE_JOURNAL))
        return GAME_EVENT_NONE;
    return_mode = game->mode;
    game->mode = GAME_MODE_CINEMATIC;
    game->cinematic_id = cinematic_id;
    game->cinematic_page = 0;
    game->cinematic_return_mode = return_mode;
    game->cinematic_elapsed_ticks = 0u;
    game->cinematic_skip_held = 0;
    game->cinematic_skip_ticks = 0;
    game_accessibility_reset_text(game);
    (void)snprintf(game->message, sizeof game->message,
                   "Cinematic: %.70s", cinematic->title);
    return GAME_EVENT_CINEMATIC;
}

game_event game_cinematic_advance(game_state *game)
{
    const chum_cinematic *cinematic;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    cinematic = game_content_cinematic(game->cinematic_id);
    if (!cinematic) return finish_cinematic(game, false);
    if ((size_t)(game->cinematic_page + 1) < cinematic->caption_count) {
        game->cinematic_page++;
        game->cinematic_elapsed_ticks = 0u;
        game->cinematic_skip_held = 0;
        game->cinematic_skip_ticks = 0;
        game_accessibility_reset_text(game);
        return GAME_EVENT_CONFIRM;
    }
    return finish_cinematic(game, false);
}

game_event game_cinematic_skip(game_state *game)
{
    const chum_cinematic *cinematic;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    cinematic = game_content_cinematic(game->cinematic_id);
    if (cinematic && !cinematic->skippable) {
        set_message(game, "This story scene must be advanced one page at a time.");
        return GAME_EVENT_NONE;
    }
    return finish_cinematic(game, true);
}

game_event game_cinematic_set_skip_held(game_state *game, bool held)
{
    const chum_cinematic *cinematic;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    cinematic = game_content_cinematic(game->cinematic_id);
    if (held && cinematic && !cinematic->skippable) {
        game->cinematic_skip_held = 0;
        game->cinematic_skip_ticks = 0;
        set_message(game, "This story scene must be advanced one page at a time.");
        return GAME_EVENT_NONE;
    }
    game->cinematic_skip_held = held ? 1 : 0;
    if (!held) game->cinematic_skip_ticks = 0;
    return GAME_EVENT_CONFIRM;
}

game_event game_cinematic_toggle_reduced_motion(game_state *game)
{
    if (!game || (game->mode != GAME_MODE_CINEMATIC &&
                  game->mode != GAME_MODE_JOURNAL))
        return GAME_EVENT_NONE;
    game->cinematic_reduced_motion =
        game->cinematic_reduced_motion ? 0 : 1;
    set_message(game, game->cinematic_reduced_motion ?
                "Reduced motion enabled across gameplay." :
                "Gameplay motion enabled.");
    return GAME_EVENT_CONFIRM;
}

game_event game_interlude_advance(game_state *game)
{
    const chum_interlude *interlude;
    int next_cinematic;
    if (!game || game->mode != GAME_MODE_INTERLUDE)
        return GAME_EVENT_NONE;
    interlude = game_content_interlude(game->interlude_id);
    if (!interlude) return GAME_EVENT_NONE;
    if ((size_t)(game->interlude_page + 1) < interlude->page_count) {
        game->interlude_page++;
        game_accessibility_reset_text(game);
        return GAME_EVENT_CONFIRM;
    }
    next_cinematic = interlude->next_cinematic;
    game->mode = GAME_MODE_WORLD;
    game->interlude_id = -1;
    game->interlude_page = 0;
    if (next_cinematic < 0) {
        set_message(game,
                    "The crew rejects Voss's offer and keeps running.");
        return GAME_EVENT_CONFIRM;
    }
    if (game_cinematic_start(game, next_cinematic) == GAME_EVENT_CINEMATIC)
        return GAME_EVENT_CINEMATIC;
    set_message(game, "The safehouse screens go dark before the call connects.");
    return GAME_EVENT_CONFIRM;
}

game_event game_open_journal(game_state *game)
{
    int latest;
    if (!game || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    latest = latest_seen_cinematic(game);
    if (latest < 0) {
        set_message(game, "No cinematic memories have been recorded yet.");
        return GAME_EVENT_CONFIRM;
    }
    game->cinematic_journal_cursor = latest;
    game->mode = GAME_MODE_JOURNAL;
    set_message(game, "Cinematic journal opened.");
    return GAME_EVENT_CONFIRM;
}

game_event game_journal_move(game_state *game, int direction)
{
    int count;
    int offset;
    int start;
    if (!game || game->mode != GAME_MODE_JOURNAL ||
        (direction != -1 && direction != 1))
        return GAME_EVENT_NONE;
    count = game_content_cinematic_count();
    start = game->cinematic_journal_cursor;
    for (offset = 1; offset <= count; ++offset) {
        int candidate = (start + direction * offset) % count;
        if (candidate < 0) candidate += count;
        if ((game->cinematic_seen_mask & cinematic_bit(candidate)) != 0u) {
            game->cinematic_journal_cursor = candidate;
            return GAME_EVENT_CONFIRM;
        }
    }
    return GAME_EVENT_NONE;
}

game_event game_journal_replay(game_state *game)
{
    if (!game || game->mode != GAME_MODE_JOURNAL ||
        (game->cinematic_seen_mask &
         cinematic_bit(game->cinematic_journal_cursor)) == 0u)
        return GAME_EVENT_NONE;
    return game_cinematic_start(game, game->cinematic_journal_cursor);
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
    else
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
}

static bool find_encounter_spawn(
    const game_state *game, int preferred_x, int preferred_y,
    bool occupied[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS],
    int *spawn_x, int *spawn_y)
{
    int distance;
    int x;
    int y;
    if (!game || !occupied || !spawn_x || !spawn_y)
        return false;
    for (distance = 0;
         distance < CHUM_BATTLE_COLUMNS + CHUM_BATTLE_ROWS;
         ++distance) {
        for (y = 0; y < CHUM_BATTLE_ROWS; ++y) {
            for (x = 0; x < CHUM_BATTLE_COLUMNS; ++x) {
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

game_event game_begin_encounter(game_state *game)
{
    static const int enemy_positions[CHUM_ENEMY_MAX][2] = {
        {8, 1}, {8, 5}, {6, 3}
    };
    bool occupied[
        CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS] = {{false}};
    int crew_positions[CHUM_CREW_COUNT][2];
    int placed_enemy_positions[CHUM_ENEMY_MAX][2];
    int index;
    int preferred;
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
            CHUM_STATUS_CLEAR, enemy_positions[index][0],
            enemy_positions[index][1],
            restricted && game->facility_alert < CHUM_ALERT_ALARMED ? 0 : 1,
            3, 6,
            archetype->morale,
            0
        };
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        if (!find_encounter_spawn(
                game, 1, index * 2 + 1, occupied,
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
                game, enemy_positions[index][0],
                enemy_positions[index][1], occupied,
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
    preferred = game->reputation % CHUM_CREW_COUNT;
    game->active_crew = member_conscious(&game->crew[preferred]) ? preferred :
                        next_living_crew(game, preferred);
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

static void complete_mission(game_state *game)
{
    const chum_mission *mission = game_content_mission(game->mission_id);
    int completed_mission = game->mission_id;
    int recorded_choice;
    int index;
    int reward;
    chum_contract_outcome outcome;
    if (!mission || game->mission_phase < 4 || !game->extraction_ready) return;
    reward = mission->reward;
    if ((game->consequence_flags & (UINT32_C(1) << (unsigned int)game->mission_id)) != 0u)
        reward += 25;
    if (game->story_contract.state != CHUM_CONTRACT_ACTIVE)
        (void)game_contract_begin_story(game, game->mission_id);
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
        reward = mission->reward;
        game->credits += reward;
        game->reputation += 2;
    }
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
}

static const chum_area_link *area_link_at(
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

static const chum_area_action *area_action_at(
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
    if (district_crossing && game->extraction_ready)
        complete_mission(game);
    if (count_step) {
        game->steps++;
        game->walk_ticks = 12u;
    }
    game->area_id = link->destination_area;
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

static game_event transition_area(game_state *game, int direction)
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
        set_message(game, action->message);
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

static game_event area_extraction_action(game_state *game)
{
    if (!game) return GAME_EVENT_NONE;
    if (game->extraction_ready) {
        complete_mission(game);
        return GAME_EVENT_REWARD;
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

static game_event execute_area_action(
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
        set_message(game, action->message);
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
        set_message(game, action->message);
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

static game_event move_matrix(game_state *game, int dx, int dy);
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
        set_message(game, step_action->message);
    } else {
        prompt_action = nearby_area_action(
            game, CHUM_AREA_TRIGGER_ACTION, -1, true);
        if (!prompt_action)
            prompt_action = nearby_area_action(
                game, CHUM_AREA_TRIGGER_ACTION, -1, false);
        if (prompt_action)
            set_message(game, prompt_action->message);
        else
            (void)snprintf(
                game->message, sizeof game->message,
                "%s // step %u // heat %d%%",
                current_area(game)->name, game->steps, game->trace);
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
    if (!game || absolute_int(dx) + absolute_int(dy) != 1)
        return false;
    bit = movement_bit(dx, dy);
    if (held)
        game->movement_held |= bit;
    else
        game->movement_held &= ~bit;
    game->movement_held &= CHUM_MOVEMENT_MASK;
    if (game->mode != GAME_MODE_WORLD) {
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

static void update_world_movement(game_state *game)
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
    candidate_x = position_x + intent_x * speed;
    candidate_y = position_y;
    if (!world_footprint_open(game, candidate_x, candidate_y))
        candidate_x = position_x;
    candidate_y = position_y + intent_y * speed;
    if (!world_footprint_open(game, candidate_x, candidate_y))
        candidate_y = position_y;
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

static game_event move_tactical(game_state *game, int dx, int dy)
{
    chum_crew_member *actor;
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
        battle_occupied(game, next_x, next_y, game->active_crew, -1)) {
        set_message(
            game, battle_tile(game, next_x, next_y) == 'd' ?
            "The security door is closed. Interact from an adjacent cell." :
            "Tactical movement blocked by terrain or an occupied cell.");
        return GAME_EVENT_NONE;
    }
    clear_standard_attack(game);
    actor->battle_x = next_x;
    actor->battle_y = next_y;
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

static game_event rest_at_safehouse(game_state *game)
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

game_event game_open_services(game_state *game)
{
    int service;
    if (!game || game->mode != GAME_MODE_WORLD ||
        !service_access(game))
        return GAME_EVENT_NONE;
    game->mode = GAME_MODE_SERVICES;
    game->economy_owner = game->active_crew;
    game->service_cursor = 0;
    for (service = CHUM_SERVICE_STASH;
         service < CHUM_SERVICE_COUNT; ++service)
        if (game_service_available(game, (chum_service)service)) {
            game->service_cursor = service;
            break;
        }
    game->service_option = 0;
    set_message(
        game, safehouse_access(game) ?
        "Safehouse services price every preparation and recovery." :
        transit_stop_access(game) ?
        "Transit kiosk open; only paid district routes are available." :
        "Service counter open; only its authored options are available.");
    return GAME_EVENT_CONFIRM;
}

static int conscious_runner_count(const game_state *game)
{
    int count = 0;
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (member_conscious(&game->crew[index]))
            count++;
    return count;
}

static int roster_slot_for_runner(const game_state *game, int runner_id)
{
    int slot;
    if (!game || runner_id < 0 ||
        runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT)
        return -1;
    for (slot = 0; slot < CHUM_CREW_COUNT; ++slot)
        if (game->crew_runner_ids[slot] == runner_id)
            return slot;
    return -1;
}

const chum_crew_member *game_roster_member(
    const game_state *game, int runner_id)
{
    int slot = roster_slot_for_runner(game, runner_id);
    if (!game || runner_id < 0 ||
        runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT)
        return NULL;
    return slot >= 0 ?
        &game->crew[slot] : &game->runner_roster[runner_id];
}

bool game_recruit_available(const game_state *game, int runner_id)
{
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    return game && runner && !runner->player_character &&
           game->mission_stage >= runner->unlock_stage &&
           game_contact_available(game, runner->contact_id);
}

static void capture_slot_runner(game_state *game, int slot)
{
    int runner_id;
    if (!game || slot < 0 || slot >= CHUM_CREW_COUNT) return;
    runner_id = game->crew_runner_ids[slot];
    if (runner_id >= 0 && runner_id < CHUM_RECRUITABLE_RUNNER_COUNT)
        game->runner_roster[runner_id] = game->crew[slot];
}

static void activate_roster_runner(game_state *game, int slot,
                                   int runner_id)
{
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    const chum_runner_ai_profile *profile;
    if (!game || !runner || slot <= 0 || slot >= CHUM_CREW_COUNT)
        return;
    game->crew[slot] = game->runner_roster[runner_id];
    game->crew[slot].runner_state = CHUM_RUNNER_ACTIVE;
    game->crew[slot].recovery_runs = 0;
    game->crew[slot].hp = game->crew[slot].max_hp;
    game->crew[slot].stun = 0;
    game->crew[slot].status = CHUM_STATUS_CLEAR;
    game->crew[slot].overwatch = 0;
    game->crew[slot].sustained_spell = -1;
    game->crew[slot].magic_barrier = 0;
    game->crew[slot].battle_x = 1;
    game->crew[slot].battle_y = 1 + slot * 2;
    game->crew_runner_ids[slot] = runner_id;
    (void)game_loyalty_change(game, slot, CHUM_LOYALTY_PAY, 0);
    game->runner_roster[runner_id] = game->crew[slot];
    profile = game_content_runner_ai_profile(runner->ai_profile_id);
    game->crew_posture[slot] = profile ?
        profile->default_posture : CHUM_POSTURE_FOLLOW;
}

static game_event clinic_service(game_state *game, int owner)
{
    chum_crew_member *member;
    const int cost = CHUM_RECOVERY_CLINIC_COST;
    if (owner < 0 || owner >= CHUM_CREW_COUNT) return GAME_EVENT_NONE;
    member = &game->crew[owner];
    if (member->runner_state == CHUM_RUNNER_AVAILABLE) {
        set_message(game, "That runner is not under an active crew contract.");
        return GAME_EVENT_CONFIRM;
    }
    if (!member_on_active_roster(member)) {
        set_message(
            game,
            member->runner_state == CHUM_RUNNER_CAPTURED ?
            "A captured runner must be recovered through the contract desk." :
            "A permanently lost runner cannot receive clinic treatment.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->hp == member->max_hp && member->stun == 0 &&
        member->sustained_spell < 0 &&
        member->runner_state == CHUM_RUNNER_ACTIVE) {
        set_message(game, "The selected runner needs no clinic treatment.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Clinic treatment costs 45 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->hp = member->max_hp;
    member->stun = 0;
    member->edge = member->max_edge;
    member->status = CHUM_STATUS_CLEAR;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    member->runner_state = CHUM_RUNNER_ACTIVE;
    member->recovery_runs = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "%s receives full clinic treatment for %d credits.",
                   game_crew_member_name(game, owner), cost);
    return GAME_EVENT_REWARD;
}

static game_event deck_repair_service(game_state *game, int owner)
{
    chum_crew_member *member;
    const chum_cyberdeck *deck;
    const int cost = 25;
    if (owner < 0 || owner >= CHUM_CREW_COUNT) return GAME_EVENT_NONE;
    member = &game->crew[owner];
    deck = game_content_cyberdeck(member->deck_id);
    if (!deck) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "That runner is absent from the deck bench.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->deck_condition >= deck->max_condition) {
        set_message(game, "The selected runner's deck is already fully repaired.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Deck bench repair costs 25 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->deck_condition = deck->max_condition;
    (void)snprintf(game->message, sizeof game->message,
                   "%s's deck is restored for %d credits.",
                   game_crew_member_name(game, owner), cost);
    return GAME_EVENT_REWARD;
}

game_event game_deck_upgrade(game_state *game, int owner, int deck_id)
{
    chum_crew_member *member;
    const chum_cyberdeck *current;
    const chum_cyberdeck *candidate;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        !game_service_available(game, CHUM_SERVICE_DECK_UPGRADE) ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    current = game_content_cyberdeck(member->deck_id);
    candidate = game_content_cyberdeck(deck_id);
    if (!current || !candidate) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "Deck upgrades require a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (candidate->tier <= current->tier) {
        set_message(game, "Select a higher-tier deck for a permanent upgrade.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < candidate->price) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s costs %d credits; no deck trade-in is available.",
            candidate->name, candidate->price);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= candidate->price;
    member->deck_id = deck_id;
    member->deck_condition = candidate->max_condition;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s upgrades to %s for %d credits // tier %d // memory %d.",
        game_crew_member_name(game, owner), candidate->name,
        candidate->price,
        candidate->tier, candidate->memory);
    return GAME_EVENT_REWARD;
}

static game_event transit_service(game_state *game, int direction)
{
    const chum_area *source = current_area(game);
    const chum_area *destination;
    int source_district = current_district_id(game);
    int destination_id = source_district + direction;
    int maximum_unlocked =
        minimum_int(CHUM_DISTRICT_COUNT - 1, game->mission_stage + 1);
    int cost = game_transit_fare(game, direction);
    chum_campaign_phase departure_phase =
        game_campaign_phase_for(game);
    if (!source ||
        (source->kind != CHUM_AREA_EXTERIOR &&
         source->kind != CHUM_AREA_PUBLIC_INTERIOR) ||
        destination_id < 0 ||
        destination_id >= CHUM_DISTRICT_COUNT ||
        destination_id > maximum_unlocked ||
        (game->map_mask &
         (UINT32_C(1) << (unsigned int)destination_id)) == 0u) {
        set_message(game,
                    "Transit has no unlocked destination in that direction.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Transit fare cannot be paid without stranding.");
        return GAME_EVENT_CONFIRM;
    }
    destination = game_content_area(destination_id);
    if (!destination) return GAME_EVENT_NONE;
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->generated_contract.target_area) &&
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
    game->credits -= cost;
    game->area_id = destination_id;
    game->player_x = destination->entry_x;
    game->player_y = destination->entry_y;
    snap_player_position(game);
    game->mode = GAME_MODE_WORLD;
    game->vendor_id = -1;
    game_advance_campaign_time(game, 1);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s transit costs %d credits at %s; return routes remain open.",
        direction > 0 ? "Outbound" : "Inbound", cost,
        game_campaign_phase_name(departure_phase));
    return GAME_EVENT_REWARD;
}

static game_event runner_contract_service(game_state *game, int owner)
{
    chum_crew_member *member;
    const chum_recruitable_runner *candidate_record;
    const chum_crew_member *candidate_member;
    chum_crew_member candidate;
    int current_runner;
    int selected_runner;
    int assigned_slot;
    int contract_cost;
    if (owner < 0 || owner >= CHUM_CREW_COUNT) return GAME_EVENT_NONE;
    member = &game->crew[owner];
    current_runner = game->crew_runner_ids[owner];
    selected_runner = game->service_option;
    if (selected_runner <= 0 ||
        selected_runner >= CHUM_RECRUITABLE_RUNNER_COUNT)
        selected_runner = current_runner > 0 ? current_runner : 1;
    if (member->runner_state == CHUM_RUNNER_CAPTURED) {
        bool debt;
        int recovery_cost = game_runner_recovery_cost(game, owner);
        debt = game->credits < recovery_cost;
        if (debt) {
            game->credits = 0;
            game->reputation = maximum_int(0, game->reputation - 1);
        } else {
            game->credits -= recovery_cost;
        }
        member->hp = maximum_int(1, member->max_hp / 4);
        member->stun = minimum_int(
            member->max_stun - 1, member->max_stun / 2);
        member->runner_state = CHUM_RUNNER_RECOVERING;
        member->recovery_runs = 2;
        member->status = CHUM_STATUS_CLEAR;
        member->overwatch = 0;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        if (debt)
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is recovered on debt; all credits and up to 1 reputation are spent.",
                game_crew_member_name(game, owner));
        else
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is recovered for %d credits and needs two recovery rests.",
                game_crew_member_name(game, owner), recovery_cost);
        capture_slot_runner(game, owner);
        return GAME_EVENT_REWARD;
    }
    if (member->runner_state == CHUM_RUNNER_LOST &&
        selected_runner == current_runner) {
        set_message(game, "Permanent roster loss cannot be reversed.");
        return GAME_EVENT_CONFIRM;
    }
    if (owner == 0) {
        set_message(game, "Rook cannot dismiss the player character.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->runner_state == CHUM_RUNNER_RECOVERING ||
        member->runner_state == CHUM_RUNNER_INCAPACITATED) {
        set_message(game, "Recovering runners cannot renegotiate contracts.");
        return GAME_EVENT_CONFIRM;
    }
    if (selected_runner == current_runner &&
        member->runner_state == CHUM_RUNNER_AVAILABLE) {
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(current_runner);
        if (!runner ||
            !game_contact_available(game, runner->contact_id)) {
            (void)snprintf(
                game->message, sizeof game->message,
                "%s declines while their network reputation is hostile.",
                game_crew_member_name(game, owner));
            return GAME_EVENT_CONFIRM;
        }
        contract_cost = game_runner_contract_cost(game, owner);
        if (game->credits < contract_cost) {
            (void)snprintf(game->message, sizeof game->message,
                           "%s requires a %d-credit contract.",
                           game_crew_member_name(game, owner), contract_cost);
            return GAME_EVENT_CONFIRM;
        }
        game->credits -= contract_cost;
        member->runner_state = CHUM_RUNNER_ACTIVE;
        member->recovery_runs = 0;
        member->hp = member->max_hp;
        member->stun = 0;
        (void)game_loyalty_change(
            game, owner, CHUM_LOYALTY_PAY, 0);
        (void)snprintf(game->message, sizeof game->message,
                       "%s rejoins for %d credits; paid terms restore trust.",
                       game_crew_member_name(game, owner), contract_cost);
        capture_slot_runner(game, owner);
        return GAME_EVENT_REWARD;
    }
    if (selected_runner == current_runner) {
        if (member->runner_state != CHUM_RUNNER_ACTIVE) {
            set_message(game, "That runner is not available for a contract.");
            return GAME_EVENT_CONFIRM;
        }
        if (conscious_runner_count(game) <= 1) {
            set_message(game, "The final active runner cannot be dismissed.");
            return GAME_EVENT_CONFIRM;
        }
        member->runner_state = CHUM_RUNNER_AVAILABLE;
        (void)game_loyalty_change(
            game, owner, CHUM_LOYALTY_DISMISSAL, 0);
        member->availability = maximum_int(0, member->availability - 5);
        member->status = CHUM_STATUS_CLEAR;
        member->overwatch = 0;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        if (game->active_crew == owner)
            game->active_crew = next_living_crew(game, owner);
        capture_slot_runner(game, owner);
        (void)snprintf(game->message, sizeof game->message,
                       "%s is dismissed; loyalty and availability fall.",
                       game_crew_member_name(game, owner));
        return GAME_EVENT_CONFIRM;
    }
    candidate_record =
        game_content_recruitable_runner(selected_runner);
    assigned_slot = roster_slot_for_runner(game, selected_runner);
    if (!candidate_record || candidate_record->player_character) {
        set_message(game, "Select a recruitable companion.");
        return GAME_EVENT_CONFIRM;
    }
    if (assigned_slot >= 0 && assigned_slot != owner) {
        set_message(game, "That runner is already assigned to another slot.");
        return GAME_EVENT_CONFIRM;
    }
    if (!game_recruit_available(game, selected_runner)) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s is locked until stage %d and a trusted contact.",
            candidate_record->name, candidate_record->unlock_stage);
        return GAME_EVENT_CONFIRM;
    }
    candidate_member =
        game_roster_member(game, selected_runner);
    if (!candidate_member ||
        candidate_member->runner_state != CHUM_RUNNER_AVAILABLE) {
        set_message(game, "That runner is not available for a contract.");
        return GAME_EVENT_CONFIRM;
    }
    candidate = *candidate_member;
    contract_cost = member_contract_cost(&candidate);
    if (game->credits < contract_cost) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s requires a %d-credit contract.",
            candidate_record->name, contract_cost);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= contract_cost;
    if (member->runner_state == CHUM_RUNNER_ACTIVE) {
        member->runner_state = CHUM_RUNNER_AVAILABLE;
        (void)game_loyalty_change(
            game, owner, CHUM_LOYALTY_DISMISSAL, 0);
        member->availability = maximum_int(0, member->availability - 5);
    }
    member->status = CHUM_STATUS_CLEAR;
    member->overwatch = 0;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    capture_slot_runner(game, owner);
    game->runner_roster[selected_runner] = candidate;
    activate_roster_runner(game, owner, selected_runner);
    if (game->active_crew < 0 ||
        !member_conscious(&game->crew[game->active_crew]))
        game->active_crew = owner;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s joins for %d credits // %s route // active cap %d.",
        candidate_record->name, contract_cost,
        game_recruit_route_name(candidate_record->route),
        CHUM_CREW_COUNT);
    return GAME_EVENT_REWARD;
}

game_event game_cyberware_install(game_state *game, int owner,
                                  int equipment_id)
{
    chum_crew_member *member;
    const chum_equipment *equipment;
    uint64_t bit;
    int capacity;
    const int cost = 20;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        !game_service_available(game, CHUM_SERVICE_CYBERWARE_INSTALL) ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    equipment = game_content_equipment(equipment_id);
    bit = equipment_bit(equipment_id);
    if (!equipment || equipment->slot != CHUM_SLOT_CYBERWARE ||
        equipment->capacity_cost <= 0 ||
        (member->owned_equipment_mask & bit) == 0u) {
        set_message(game, "Select owned clinic-grade cyberware to install.");
        return GAME_EVENT_CONFIRM;
    }
    if (!member_on_active_roster(member)) {
        set_message(game, "Cyberware service requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if ((member->installed_cyberware_mask & bit) != 0u) {
        set_message(game, "That augmentation is already installed.");
        return GAME_EVENT_CONFIRM;
    }
    capacity = game_cyberware_capacity_used(member);
    if (capacity + equipment->capacity_cost > CHUM_CYBERWARE_CAPACITY) {
        (void)snprintf(
            game->message, sizeof game->message,
            "Capacity rejected: %d + %d exceeds the %d-point limit.",
            capacity, equipment->capacity_cost, CHUM_CYBERWARE_CAPACITY);
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Cyberware installation costs 20 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->installed_cyberware_mask |= bit;
    member->integrated_cyberware_mask |= bit;
    member->cyberware_id = equipment_id;
    sync_member_derived(member, false);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s installs %s for %d credits // capacity %d/%d // magic %d.",
        game_crew_member_name(game, owner), equipment->name, cost,
        game_cyberware_capacity_used(member), CHUM_CYBERWARE_CAPACITY,
        game_magic_rating(member));
    return GAME_EVENT_REWARD;
}

game_event game_cyberware_remove(game_state *game, int owner,
                                 int equipment_id)
{
    chum_crew_member *member;
    const chum_equipment *equipment;
    uint64_t bit;
    int index;
    const int cost = 10;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        !game_service_available(game, CHUM_SERVICE_CYBERWARE_INSTALL) ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    equipment = game_content_equipment(equipment_id);
    bit = equipment_bit(equipment_id);
    if (!equipment || equipment->slot != CHUM_SLOT_CYBERWARE ||
        equipment->capacity_cost <= 0 ||
        (member->installed_cyberware_mask & bit) == 0u) {
        set_message(game, "Select an installed augmentation to remove.");
        return GAME_EVENT_CONFIRM;
    }
    if (!member_on_active_roster(member)) {
        set_message(game, "Cyberware service requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Cyberware removal costs 10 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->installed_cyberware_mask &= ~bit;
    member->cyberware_id = CHUM_UNAUGMENTED_EQUIPMENT;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index)
        if ((member->installed_cyberware_mask & equipment_bit(index)) != 0u) {
            member->cyberware_id = index;
            break;
        }
    sync_member_derived(member, false);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s removes %s for %d credits // capacity %d/%d; integration strain remains.",
        game_crew_member_name(game, owner), equipment->name, cost,
        game_cyberware_capacity_used(member), CHUM_CYBERWARE_CAPACITY);
    return GAME_EVENT_REWARD;
}

game_event game_spell_learn(game_state *game, int owner, int spell_id)
{
    chum_crew_member *member;
    const chum_spell *spell;
    uint32_t bit;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        !game_service_available(game, CHUM_SERVICE_SPELL_TRAINING) ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    spell = game_content_spell(spell_id);
    bit = spell_bit(spell_id);
    if (!spell || bit == 0u) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "Spell training requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->skills[CHUM_SKILL_MAGIC] < 1 ||
        game_magic_rating(member) < 3) {
        set_message(
            game,
            "Spell training requires Magic skill and at least rating 3.");
        return GAME_EVENT_CONFIRM;
    }
    if ((member->known_spell_mask & bit) != 0u) {
        member->active_spell = spell_id;
        (void)snprintf(game->message, sizeof game->message,
                       "%s prepares %s.",
                       game_crew_member_name(game, owner),
                       spell->name);
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < spell->price) {
        (void)snprintf(game->message, sizeof game->message,
                       "%s training costs %d credits.",
                       spell->name, spell->price);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= spell->price;
    member->known_spell_mask |= bit;
    member->active_spell = spell_id;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s learns %s (%s, potency %d, drain %d) for %d credits.",
        game_crew_member_name(game, owner), spell->name,
        game_spell_role_name(spell->role), spell->potency,
        spell->drain, spell->price);
    return GAME_EVENT_REWARD;
}

game_event game_program_toggle(game_state *game, int owner,
                               chum_program program_id)
{
    chum_crew_member *member;
    const chum_cyberdeck *deck;
    const chum_program_record *program;
    uint32_t bit;
    bool owned;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        !game_service_available(game, CHUM_SERVICE_PROGRAM_LOADOUT) ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        program_id < CHUM_PROGRAM_SPOOF ||
        program_id > CHUM_PROGRAM_PURGE)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    deck = game_content_cyberdeck(member->deck_id);
    program = game_content_program((int)program_id);
    bit = program_bit((int)program_id);
    if (!deck || !program || bit == 0u) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "Program preparation requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (program->minimum_tier > deck->tier) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s requires a tier-%d deck; %s is tier %d.",
            program->name, program->minimum_tier, deck->name, deck->tier);
        return GAME_EVENT_CONFIRM;
    }
    owned = (member->program_library_mask & bit) != 0u;
    if (!owned) {
        if (game->credits < program->price) {
            (void)snprintf(game->message, sizeof game->message,
                           "%s costs %d credits.", program->name,
                           program->price);
            return GAME_EVENT_CONFIRM;
        }
        game->credits -= program->price;
        member->program_library_mask |= bit;
    }
    if ((member->active_program_mask & bit) != 0u) {
        if (mask_count(member->active_program_mask) <= 1) {
            set_message(game, "A deck must keep at least one active program.");
            return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
        }
        member->active_program_mask &= ~bit;
        member->program_cooldown[(int)program_id] = 0;
        (void)snprintf(
            game->message, sizeof game->message,
            "%s unloads %s // memory %d/%d.",
            game_crew_member_name(game, owner), program->name,
            game_program_memory_used(member), deck->memory);
        return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
    }
    if (game_program_memory_used(member) + program->size > deck->memory) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s is licensed but needs %d memory; %d/%d is active.",
            program->name, program->size,
            game_program_memory_used(member), deck->memory);
        return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
    }
    member->active_program_mask |= bit;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s loads %s // memory %d/%d%s.",
        game_crew_member_name(game, owner), program->name,
        game_program_memory_used(member), deck->memory,
        owned ? "" : " // license purchased");
    return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
}

game_event game_matrix_file_acquire(game_state *game, int owner, int file_id)
{
    chum_crew_member *member;
    const chum_cyberdeck *deck;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    deck = game_content_cyberdeck(member->deck_id);
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!deck || !file || bit == 0u) return GAME_EVENT_NONE;
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if ((member->matrix_file_mask & bit) != 0u) {
        set_message(game, "That file is already stored on this deck.");
        return GAME_EVENT_CONFIRM;
    }
    if (game_matrix_storage_used(member) + file->size > deck->storage) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s needs %d storage; %s has %d/%d occupied.",
            file->name, file->size, deck->name,
            game_matrix_storage_used(member), deck->storage);
        return GAME_EVENT_CONFIRM;
    }
    member->matrix_file_mask |= bit;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s stores %s // storage %d/%d.",
        game_crew_member_name(game, owner), file->name,
        game_matrix_storage_used(member), deck->storage);
    return GAME_EVENT_REWARD;
}

game_event game_matrix_file_transfer(game_state *game, int from_owner,
                                     int to_owner, int file_id)
{
    chum_crew_member *source;
    chum_crew_member *destination;
    const chum_cyberdeck *deck;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || from_owner < 0 || from_owner >= CHUM_CREW_COUNT ||
        to_owner < 0 || to_owner >= CHUM_CREW_COUNT ||
        from_owner == to_owner)
        return GAME_EVENT_NONE;
    source = &game->crew[from_owner];
    destination = &game->crew[to_owner];
    deck = game_content_cyberdeck(destination->deck_id);
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!deck || !file || bit == 0u ||
        (source->matrix_file_mask & bit) == 0u)
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(source) ||
        !member_inventory_accessible(destination)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if ((destination->matrix_file_mask & bit) != 0u) {
        set_message(game, "The destination deck already holds that file.");
        return GAME_EVENT_CONFIRM;
    }
    if (game_matrix_storage_used(destination) + file->size > deck->storage) {
        set_message(game, "The destination deck has insufficient storage.");
        return GAME_EVENT_CONFIRM;
    }
    source->matrix_file_mask &= ~bit;
    destination->matrix_file_mask |= bit;
    if (game->mode == GAME_MODE_TERMINAL &&
        game->terminal_section == CHUM_TERMINAL_FILES)
        game->terminal_cursor = 0;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s transfers %s to %s.",
        game_crew_member_name(game, from_owner), file->name,
        game_crew_member_name(game, to_owner));
    return GAME_EVENT_CONFIRM;
}

game_event game_matrix_file_delete(game_state *game, int owner, int file_id)
{
    chum_crew_member *member;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!file || bit == 0u || (member->matrix_file_mask & bit) == 0u)
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (file->mission_bound) {
        set_message(game, "Mission-bound data cannot be deleted.");
        return GAME_EVENT_CONFIRM;
    }
    member->matrix_file_mask &= ~bit;
    if (game->mode == GAME_MODE_TERMINAL &&
        game->terminal_section == CHUM_TERMINAL_FILES)
        game->terminal_cursor = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "%s deletes %s.",
                   game_crew_member_name(game, owner), file->name);
    return GAME_EVENT_CONFIRM;
}

game_event game_matrix_file_sell(game_state *game, int owner, int file_id)
{
    chum_crew_member *member;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!file || bit == 0u || (member->matrix_file_mask & bit) == 0u)
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (file->mission_bound) {
        set_message(game, "Mission-bound data cannot be sold.");
        return GAME_EVENT_CONFIRM;
    }
    member->matrix_file_mask &= ~bit;
    game->credits += file->value;
    if (game->mode == GAME_MODE_TERMINAL &&
        game->terminal_section == CHUM_TERMINAL_FILES)
        game->terminal_cursor = 0;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s sells %s for %d credits.",
        game_crew_member_name(game, owner), file->name, file->value);
    return GAME_EVENT_REWARD;
}

game_event game_service_option_move(game_state *game, int direction)
{
    int count;
    int step;
    int index;
    const chum_crew_member *member;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        (direction != -1 && direction != 1))
        return GAME_EVENT_NONE;
    member = &game->crew[game->economy_owner];
    if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT) {
        int selected = game->service_option;
        if (selected <= 0 ||
            selected >= CHUM_RECRUITABLE_RUNNER_COUNT)
            selected = maximum_int(
                1, game->crew_runner_ids[game->economy_owner]);
        selected =
            (selected - 1 + direction +
             (CHUM_RECRUITABLE_RUNNER_COUNT - 1)) %
            (CHUM_RECRUITABLE_RUNNER_COUNT - 1) + 1;
        game->service_option = selected;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor == CHUM_SERVICE_SPELL_TRAINING) {
        game->service_option =
            (game->service_option + direction + CHUM_SPELL_COUNT) %
            CHUM_SPELL_COUNT;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT) {
        game->service_option =
            (game->service_option + direction + CHUM_PROGRAM_COUNT) %
            CHUM_PROGRAM_COUNT;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor == CHUM_SERVICE_DECK_UPGRADE) {
        game->service_option =
            (game->service_option + direction + CHUM_CYBERDECK_COUNT) %
            CHUM_CYBERDECK_COUNT;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor != CHUM_SERVICE_CYBERWARE_INSTALL)
        return GAME_EVENT_NONE;
    count = CHUM_EQUIPMENT_COUNT;
    index = game->service_option;
    for (step = 0; step < count; ++step) {
        const chum_equipment *equipment;
        index = (index + direction + count) % count;
        equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->capacity_cost > 0 &&
            (member->owned_equipment_mask & equipment_bit(index)) != 0u) {
            game->service_option = index;
            return GAME_EVENT_CONFIRM;
        }
    }
    set_message(game, "This runner owns no clinic-grade augmentation.");
    return GAME_EVENT_CONFIRM;
}

static game_event cyberware_service(game_state *game, int owner)
{
    uint64_t bit = equipment_bit(game->service_option);
    if ((game->crew[owner].installed_cyberware_mask & bit) != 0u)
        return game_cyberware_remove(game, owner, game->service_option);
    return game_cyberware_install(game, owner, game->service_option);
}

game_event game_service_purchase(game_state *game, chum_service service,
                                 int owner)
{
    if (!game || game->mode != GAME_MODE_SERVICES ||
        !service_access(game) ||
        service < CHUM_SERVICE_STASH || service >= CHUM_SERVICE_COUNT)
        return GAME_EVENT_NONE;
    if (!game_service_available(game, service)) {
        set_message(game,
                    "This site cannot provide the selected service.");
        return GAME_EVENT_CONFIRM;
    }
    if (service == CHUM_SERVICE_STASH)
        return game_open_inventory(game);
    if (service == CHUM_SERVICE_REST)
        return rest_at_safehouse(game);
    if (service == CHUM_SERVICE_CLINIC)
        return clinic_service(game, owner);
    if (service == CHUM_SERVICE_DECK_REPAIR)
        return deck_repair_service(game, owner);
    if (service == CHUM_SERVICE_TRANSIT_FORWARD)
        return transit_service(game, 1);
    if (service == CHUM_SERVICE_TRANSIT_BACK)
        return transit_service(game, -1);
    if (service == CHUM_SERVICE_RUNNER_CONTRACT)
        return runner_contract_service(game, owner);
    if (service == CHUM_SERVICE_CYBERWARE_INSTALL)
        return cyberware_service(game, owner);
    if (service == CHUM_SERVICE_SPELL_TRAINING)
        return game_spell_learn(game, owner, game->service_option);
    if (service == CHUM_SERVICE_DECK_UPGRADE)
        return game_deck_upgrade(game, owner, game->service_option);
    return game_program_toggle(
        game, owner, (chum_program)game->service_option);
}

int game_dialogue_recorded_choice(const game_state *game, int dialogue_id)
{
    uint32_t encoded;
    unsigned int shift;
    if (!game || dialogue_id < 0 || dialogue_id >= CHUM_DIALOGUE_COUNT)
        return -1;
    shift = (unsigned int)dialogue_id * 2u;
    encoded = (game->dialogue_choice_history >> shift) & UINT32_C(3);
    /*
     * The finale is the only four-route dialogue. Its loud fourth route uses
     * the existing dialogue/consequence flags while the first three retain
     * the stable two-bit history encoding used by v12 and later saves.
     */
    if (dialogue_id == CHUM_DIALOGUE_COUNT - 1 && encoded == 0u &&
        (game->dialogue_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u &&
        (game->consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u)
        return 3;
    return encoded == 0u ? -1 : (int)encoded - 1;
}

int game_dialogue_history_count(const game_state *game)
{
    int count = 0;
    int dialogue_id;
    if (!game) return 0;
    for (dialogue_id = 0;
         dialogue_id < CHUM_DIALOGUE_COUNT; ++dialogue_id)
        if (game_dialogue_recorded_choice(game, dialogue_id) >= 0)
            count++;
    return count;
}

bool game_dialogue_portrait_cell(int dialogue_id, int *column, int *row)
{
    const chum_dialogue *dialogue =
        game_content_dialogue(dialogue_id);
    int selected = -1;
    if (column) *column = -1;
    if (row) *row = -1;
    if (!dialogue || !column || !row) return false;
    if (strcmp(dialogue->speaker, "ROOK") == 0)
        selected = 0;
    else if (strcmp(dialogue->speaker, "CIPHER") == 0)
        selected = 1;
    else if (strcmp(dialogue->speaker, "PATCH") == 0)
        selected = 2;
    else if (strcmp(dialogue->speaker, "MARA VELLE") == 0)
        selected = 3;
    if (selected < 0) return false;
    *column = selected;
    *row = dialogue_id == 0 ? 0 : 1;
    return true;
}

static void record_dialogue_choice(game_state *game, int dialogue_id,
                                   int choice_index)
{
    unsigned int shift = (unsigned int)dialogue_id * 2u;
    uint32_t mask = UINT32_C(3) << shift;
    if (dialogue_id == CHUM_DIALOGUE_COUNT - 1 && choice_index == 3) {
        game->dialogue_choice_history &= ~mask;
        return;
    }
    game->dialogue_choice_history =
        (game->dialogue_choice_history & ~mask) |
        ((uint32_t)(choice_index + 1) << shift);
}

int game_dialogue_choice_score(const game_state *game,
                               const chum_dialogue_choice *choice)
{
    chum_derived_stats derived;
    if (!game || !choice || choice->skill < 0 ||
        choice->skill >= CHUM_SKILL_COUNT ||
        !game_derive_stats(&game->crew[game->active_crew], &derived))
        return 0;
    if (choice->skill == CHUM_SKILL_FIREARMS)
        return derived.firearm_score;
    if (choice->skill == CHUM_SKILL_CLOSE_COMBAT)
        return derived.close_combat_score;
    if (choice->skill == CHUM_SKILL_MATRIX)
        return derived.matrix_score;
    if (choice->skill == CHUM_SKILL_SOCIAL)
        return derived.social_score;
    if (choice->skill == CHUM_SKILL_SECURITY)
        return derived.security_score;
    return derived.magic_score;
}

bool game_dialogue_choice_available(const game_state *game,
                                    const chum_dialogue_choice *choice,
                                    char *reason, size_t reason_size)
{
    const char *message = "READY";
    if (!game || !choice) {
        message = "INVALID";
    } else if (choice->skill >= 0 &&
               game_dialogue_choice_score(game, choice) <
                   choice->difficulty) {
        message = "SKILL TOO LOW";
    } else if (choice->credit_delta < 0 &&
               game->credits < -choice->credit_delta) {
        message = "CREDITS TOO LOW";
    } else if (choice->required_key_item >= 0 &&
               (game->key_item_mask &
                (UINT32_C(1) <<
                 (unsigned int)choice->required_key_item)) == 0u) {
        message = "KEY ITEM MISSING";
    } else if (choice->required_dialogue >= 0 &&
               game_dialogue_recorded_choice(
                   game, choice->required_dialogue) !=
                   choice->required_choice) {
        message = "PRIOR CHOICE LOCKED";
    }
    if (reason && reason_size)
        (void)snprintf(reason, reason_size, "%s", message);
    return strcmp(message, "READY") == 0;
}

game_event game_dialogue_select(game_state *game, int direction)
{
    const chum_dialogue *dialogue;
    const chum_dialogue_choice *choice;
    char reason[32];
    if (!game || game->mode != GAME_MODE_DIALOGUE ||
        !(dialogue = game_content_dialogue(game->dialogue_id)) ||
        dialogue->choice_count == 0u)
        return GAME_EVENT_NONE;
    game->dialogue_cursor =
        (game->dialogue_cursor + direction +
         (int)dialogue->choice_count) % (int)dialogue->choice_count;
    choice = &dialogue->choices[game->dialogue_cursor];
    (void)game_dialogue_choice_available(
        game, choice, reason, sizeof reason);
    (void)snprintf(game->message, sizeof game->message,
                   "%s // %s", choice->label, reason);
    return GAME_EVENT_CONFIRM;
}

game_event game_dialogue_choose(game_state *game, int choice_index)
{
    const chum_dialogue *dialogue;
    const chum_dialogue_choice *choice;
    const chum_clue *clue;
    kilix_story_action actions[4];
    kilix_story_state story;
    game_state snapshot;
    uint64_t flags[2];
    int32_t loyalty;
    size_t action_count = 0u;
    int dialogue_id;
    int area;
    if (!game || game->mode != GAME_MODE_DIALOGUE ||
        game->dialogue_id < 0 || game->dialogue_id >= CHUM_DIALOGUE_COUNT)
        return GAME_EVENT_NONE;
    dialogue_id = game->dialogue_id;
    dialogue = game_content_dialogue(dialogue_id);
    if (!dialogue || choice_index < 0 ||
        (size_t)choice_index >= dialogue->choice_count)
        return GAME_EVENT_NONE;
    if (!game_accessibility_current_text_complete(game)) {
        game_accessibility_complete_current_text(game);
        return GAME_EVENT_CONFIRM;
    }
    choice = &dialogue->choices[choice_index];
    if (!game_dialogue_choice_available(game, choice, NULL, 0u)) {
        char reason[32];
        (void)game_dialogue_choice_available(
            game, choice, reason, sizeof reason);
        (void)snprintf(game->message, sizeof game->message,
                       "%s unavailable: %s.", choice->label, reason);
        return GAME_EVENT_CONFIRM;
    }
    snapshot = *game;

    flags[0] = (uint64_t)game->dialogue_flags |
               (uint64_t)game->contact_mask << 32;
    flags[1] = game->consequence_flags;
    loyalty = choice->loyalty_crew >= 0 ?
        game->crew[choice->loyalty_crew].loyalty : 0;
    if (kilix_story_state_bind(&story, flags, 2u, &loyalty, 1u) !=
        KILIX_STORY_OK)
        return GAME_EVENT_NONE;
    actions[action_count++] = (kilix_story_action){
        KILIX_STORY_ACTION_SET_FLAG, (uint32_t)dialogue_id, 0
    };
    if (choice->grant_contact >= 0)
        actions[action_count++] = (kilix_story_action){
            KILIX_STORY_ACTION_SET_FLAG,
            UINT32_C(32) + (uint32_t)choice->grant_contact, 0
        };
    if (choice->outcome == CHUM_OUTCOME_LOUD)
        actions[action_count++] = (kilix_story_action){
            KILIX_STORY_ACTION_SET_FLAG,
            UINT32_C(64) + (uint32_t)dialogue_id, 0
        };
    if (choice->loyalty_crew >= 0) {
        loyalty = clamp_int(
            loyalty + loyalty_event_delta(
                CHUM_LOYALTY_DIALOGUE, choice->loyalty_delta),
            0, CHUM_MAX_LOYALTY);
        actions[action_count++] = (kilix_story_action){
            KILIX_STORY_ACTION_SET_COUNTER, 0u, loyalty
        };
    }
    if (kilix_story_apply_actions(&story, actions, action_count) !=
        KILIX_STORY_OK)
        return GAME_EVENT_NONE;
    game->dialogue_flags = (uint32_t)flags[0];
    game->contact_mask = (uint32_t)(flags[0] >> 32);
    game->consequence_flags = (uint32_t)flags[1];
    if (choice->loyalty_crew >= 0)
        (void)game_loyalty_change(
            game, choice->loyalty_crew,
            CHUM_LOYALTY_DIALOGUE, choice->loyalty_delta);
    record_dialogue_choice(game, dialogue_id, choice_index);

    game->credits += choice->credit_delta;
    if (choice->consume_key_item)
        game->key_item_mask &=
            ~(UINT32_C(1) <<
              (unsigned int)choice->required_key_item);
    if (choice->grant_key_item >= 0)
        game->key_item_mask |=
            UINT32_C(1) << (unsigned int)choice->grant_key_item;
    if (choice->faction_id >= 0)
        game->faction_reputation[choice->faction_id] =
            clamp_int(
                game->faction_reputation[choice->faction_id] +
                    choice->faction_reputation,
                -10, 10);
    if (choice->contact_id >= 0)
        game->contact_reputation[choice->contact_id] =
            clamp_int(
                game->contact_reputation[choice->contact_id] +
                    choice->contact_reputation,
                -10, 10);
    clue = game_content_clue(choice->grant_clue);
    if (clue) {
        game->clue_mask |=
            UINT32_C(1) << (unsigned int)choice->grant_clue;
        game->contact_mask |=
            UINT32_C(1) << (unsigned int)clue->contact_id;
        for (area = 0; area <= clue->unlock_area; ++area)
            game->map_mask |= UINT32_C(1) << (unsigned int)area;
    }

    if (choice->starts_contract && game->mission_id < 0 &&
        game->mission_stage < CHUM_MISSION_COUNT) {
        int mission_id = game->mission_stage;
        if (!game_contract_begin_story(game, mission_id)) {
            *game = snapshot;
            set_message(
                game, "The contract could not be opened. Terms remain active.");
            return GAME_EVENT_CONFIRM;
        }
        game->mission_id = mission_id;
        game->mission_phase = 1;
        prepare_facility(
            game, game_content_mission(game->mission_id)->target_area);
    }
    set_message(game, choice->result);
    game->dialogue_id = -1;
    game->dialogue_cursor = 0;
    game->mode = GAME_MODE_WORLD;
    return choice->credit_delta > 0 ?
           GAME_EVENT_REWARD : GAME_EVENT_CONFIRM;
}

game_event game_dialogue_confirm(game_state *game)
{
    return game ? game_dialogue_choose(game, game->dialogue_cursor) :
           GAME_EVENT_NONE;
}

game_event game_dialogue_choice(game_state *game, bool supportive)
{
    return game_dialogue_choose(game, supportive ? 0 : 1);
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

static bool target_in_weapon_range(const game_state *game,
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
                       "%s: line of sight blocked. 6 target; Esc cancel.",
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

static bool move_active_toward_target(game_state *game)
{
    int queue_x[CHUM_BATTLE_COLUMNS * CHUM_BATTLE_ROWS];
    int queue_y[CHUM_BATTLE_COLUMNS * CHUM_BATTLE_ROWS];
    int previous_x[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS];
    int previous_y[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS];
    bool visited[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS] = {{false}};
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
            if (next_x < 0 || next_x >= CHUM_BATTLE_COLUMNS ||
                next_y < 0 || next_y >= CHUM_BATTLE_ROWS ||
                visited[next_y][next_x] ||
                !battle_tile_open(game, next_x, next_y) ||
                battle_occupied(game, next_x, next_y,
                                game->active_crew, -1))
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

static bool move_active_toward_cell(
    game_state *game, int target_x, int target_y, int stop_distance)
{
    int queue_x[CHUM_BATTLE_COLUMNS * CHUM_BATTLE_ROWS];
    int queue_y[CHUM_BATTLE_COLUMNS * CHUM_BATTLE_ROWS];
    int previous_x[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS];
    int previous_y[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS];
    bool visited[CHUM_BATTLE_ROWS][CHUM_BATTLE_COLUMNS] = {{false}};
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
        target_x < 0 || target_x >= CHUM_BATTLE_COLUMNS ||
        target_y < 0 || target_y >= CHUM_BATTLE_ROWS)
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
            if (next_x < 0 || next_x >= CHUM_BATTLE_COLUMNS ||
                next_y < 0 || next_y >= CHUM_BATTLE_ROWS ||
                visited[next_y][next_x] ||
                !battle_tile_open(game, next_x, next_y) ||
                battle_occupied(game, next_x, next_y,
                                game->active_crew, -1))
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
            if (damage_enemy(
                    game, index, game_content_item(1)->power, true))
                break;
            game->enemies[index].status = CHUM_STATUS_BURNING;
        }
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
        int target = game->target_enemy;
        actor->inventory[2]--;
        if (damage_enemy(game, target,
                         member_weapon_damage(actor) +
                         game_content_item(2)->power, true))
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
    for (y = 0; y < CHUM_BATTLE_ROWS; ++y)
        for (x = 0; x < CHUM_BATTLE_COLUMNS; ++x)
            if (battle_tile(game, x, y) == feature &&
                battle_distance(
                    actor->battle_x, actor->battle_y, x, y) <= 1) {
                if (feature_x) *feature_x = x;
                if (feature_y) *feature_y = y;
                return true;
            }
    return false;
}

static game_event tactical_interact(game_state *game)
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
                    "Confirm the aimed shot or press Escape to cancel it.");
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
        int score;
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
            actor->weapon_ammo[actor->weapon_id]--;
            facility_add_noise(
                game, maximum_int(1, close_weapon->noise));
            damage = close_weapon->power + score + target->armor / 2;
        } else {
            facility_add_noise(game, 1);
            damage = CHUM_MELEE_BASE_DAMAGE + score + target->armor / 2;
        }
        if (damage_enemy(game, game->target_enemy, damage, false))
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
        clear_standard_attack(game);
        game->standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS;
        game->standard_attack_actor = aimed_actor;
        game->standard_attack_target = aimed_target;
        game->crew[aimed_actor].weapon_ammo[
            game->crew[aimed_actor].weapon_id]--;
        facility_add_noise(game, preview.noise);
        if (roll > preview.hit_chance) {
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
                (void)damage_enemy(
                    game, splash, maximum_int(1, damage / 2), false);
            }
        }
        if (damage_enemy(game, aimed_target, damage, false))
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
                if (damage_enemy(game, game->target_enemy, damage, true))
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
                if (damage_enemy(game, game->target_enemy, damage, true))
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
                if (damage_enemy(game, game->target_enemy, damage, true))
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
            if (damage_enemy(game, game->target_enemy, damage, true))
                return GAME_EVENT_HIT;
            target->status = CHUM_STATUS_JAMMED;
            game->enemy_disabled_turns = 1;
            set_message(game, "Ghost Hack jams the target and spoofs hostile telemetry.");
        } else {
            int index;
            start_cyberware_feedback(game, game->active_crew);
            facility_add_noise(game, 7);
            for (index = 0; index < game->enemy_count; ++index) {
                if (game->enemies[index].hp <= 0) continue;
                if (damage_enemy(game, index,
                                 9 + member_cyberware(actor) +
                                 actor->loyalty / 3, false))
                    return GAME_EVENT_HIT;
            }
            game->cover = 2;
            set_message(game, "Drone Swarm suppresses the formation and screens the crew.");
        }
    }
    spend_action_points(game, cost);
    return GAME_EVENT_HIT;
}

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

static bool matrix_open(const game_state *game, int x, int y)
{
    return game && x >= 0 && x < CHUM_MATRIX_COLUMNS &&
           y >= 0 && y < CHUM_MATRIX_ROWS &&
           game_matrix_node(game, x, y) != '#';
}

static int matrix_ap_max(const game_state *game)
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

static void matrix_mark_node(game_state *game, int x, int y)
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

static void matrix_update_trace_stage(game_state *game)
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
    game->trace = clamp_int(game->trace + amount, 0, 100);
    matrix_update_trace_stage(game);
}

static void leave_matrix(game_state *game, const char *message)
{
    game->mode = game->matrix_return_mode == GAME_MODE_ENCOUNTER ?
                 GAME_MODE_ENCOUNTER : GAME_MODE_WORLD;
    game->matrix_ap = matrix_ap_max(game);
    game->matrix_blocked = 0;
    game->matrix_map_visible = 0;
    game->matrix_shield = 0;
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

static void matrix_spawn_ice(game_state *game)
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
    matrix_change_trace(game, ice->trace);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s engages // integrity %d // %s.",
        ice->name, game->matrix_ice_hp,
        ice->blocking ? "route blocked" : "countermeasure active");
}

static void matrix_turn(game_state *game)
{
    chum_crew_member *operator;
    const chum_cyberdeck *deck;
    const chum_matrix_ice *ice;
    int program_id;
    int persona_damage = 0;
    if (!game || game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return;
    operator = &game->crew[game->matrix_operator];
    deck = game_content_cyberdeck(operator->deck_id);
    if (!deck) return;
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
        (void)game_matrix_disconnect(game, true);
        return;
    }
    game->matrix_ap = matrix_ap_max(game);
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
    game->matrix_operator = operator_id;
    clear_standard_attack(game);
    clear_enemy_attack(game);
    game->mode = GAME_MODE_MATRIX;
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

static game_event move_matrix(game_state *game, int dx, int dy)
{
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
        set_message(game, "Exit node reached; Escape disconnects voluntarily.");
    } else {
        (void)snprintf(
            game->message, sizeof game->message,
            "Node %c %d,%d // AP %d // trace %d%%.",
            node, next_x, next_y, game->matrix_ap, game->trace);
    }
    if (game->mode == GAME_MODE_MATRIX &&
        (game->matrix_ap <= 0 || game->trace >= 100))
        matrix_turn(game);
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
    if (game->mode == GAME_MODE_MATRIX && game->matrix_ap <= 0)
        matrix_turn(game);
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
    bool traced = game->matrix_trace_stage == CHUM_TRACE_LOCKED;
    game->matrix_progress = 2;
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
        game->mission_flags |= UINT32_C(1) <<
            (unsigned int)(game->mission_id + 8);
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
    leave_matrix(
        game, mission ? mission->matrix_success :
        "Matrix objective secured. Physical extraction is now live.");
    if (traced) matrix_apply_physical_trace(game, false);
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
    if (objective_ready && objective_success && file_ready)
        return matrix_complete_objective(game);
    if (game->mode == GAME_MODE_MATRIX &&
        (game->matrix_ap <= 0 || game->trace >= 100))
        matrix_turn(game);
    return program->role == CHUM_PROGRAM_ATTACK ||
           program->role == CHUM_PROGRAM_UTILITY ?
           GAME_EVENT_TRACE : GAME_EVENT_MATRIX;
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

static game_event escape_encounter(game_state *game)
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
    game->mode = GAME_MODE_WORLD;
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
        if (game->standard_aim_actor >= 0) {
            clear_standard_attack(game);
            set_message(game, "Fire targeting cancelled.");
            return GAME_EVENT_CONFIRM;
        }
        game->mission_flags |= UINT32_C(1) << 29;
        return escape_encounter(game);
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
        chum_enemy *enemy = game->target_enemy >= 0 ?
                            &game->enemies[game->target_enemy] : NULL;
        if (!enemies_alive(game)) {
            int objective_x = -1;
            int objective_y = -1;
            int x;
            int y;
            for (y = 0; y < CHUM_BATTLE_ROWS; ++y)
                for (x = 0; x < CHUM_BATTLE_COLUMNS; ++x)
                    if (battle_tile(game, x, y) == 'o') {
                        objective_x = x;
                        objective_y = y;
                    }
            if (objective_x >= 0 &&
                battle_distance(
                    actor->battle_x, actor->battle_y,
                    objective_x, objective_y) > 1)
                (void)move_active_toward_cell(
                    game, objective_x, objective_y, 1);
            else
                (void)tactical_interact(game);
        } else if (weapon && game->action_points < weapon->action_cost) {
            clear_standard_attack(game);
            (void)game_tactical_action(game, CHUM_ACTION_COVER);
        } else if (enemy && !target_in_weapon_range(game, actor, enemy, 0))
            (void)move_active_toward_target(game);
        else if (game->action_points >= 2 && actor->edge > 0)
            (void)game_tactical_action(game, CHUM_ACTION_ROLE);
        else {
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

static const char *tactical_positions_error(const game_state *game)
{
    int first;
    int second;
    for (first = 0; first < CHUM_CREW_COUNT; ++first) {
        const chum_crew_member *member = &game->crew[first];
        if (!member_conscious(member)) continue;
        if (!battle_tile_open(game, member->battle_x, member->battle_y))
            return "active crew occupies blocked tactical terrain";
        for (second = first + 1; second < CHUM_CREW_COUNT; ++second)
            if (member_conscious(&game->crew[second]) &&
                game->crew[second].battle_x == member->battle_x &&
                game->crew[second].battle_y == member->battle_y)
                return "active crew tactical positions overlap";
        for (second = 0; second < game->enemy_count; ++second)
            if (game->enemies[second].hp > 0 &&
                game->enemies[second].x == member->battle_x &&
                game->enemies[second].y == member->battle_y)
                return "crew and hostile tactical positions overlap";
    }
    for (first = 0; first < game->enemy_count; ++first) {
        const chum_enemy *enemy = &game->enemies[first];
        if (enemy->hp <= 0) continue;
        if (!battle_tile_open(game, enemy->x, enemy->y))
            return "hostile occupies blocked tactical terrain";
        for (second = first + 1; second < game->enemy_count; ++second)
            if (game->enemies[second].hp > 0 &&
                game->enemies[second].x == enemy->x &&
                game->enemies[second].y == enemy->y)
                return "hostile tactical positions overlap";
    }
    return NULL;
}

bool game_validate(const game_state *game, char *error, size_t error_size)
{
    const char *message = NULL;
    const chum_cinematic *cinematic = NULL;
    const chum_interlude *interlude = NULL;
    const char *tactical_error = NULL;
    uint32_t valid_cinematic_mask;
    int cinematic_count = game_content_cinematic_count();
    int index;
    bool living = false;
    uint64_t valid_equipment_mask =
        (UINT64_C(1) << CHUM_EQUIPMENT_COUNT) - UINT64_C(1);
    uint32_t valid_spell_mask =
        (UINT32_C(1) << CHUM_SPELL_COUNT) - UINT32_C(1);
    uint32_t valid_program_mask =
        (UINT32_C(1) << CHUM_PROGRAM_COUNT) - UINT32_C(1);
    uint32_t valid_matrix_file_mask =
        (UINT32_C(1) << CHUM_MATRIX_FILE_COUNT) - UINT32_C(1);
    uint32_t active_runner_mask = 0u;
    uint64_t valid_cyberware_mask = UINT64_C(0);
    uint32_t valid_contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    uint32_t valid_clue_mask =
        (UINT32_C(1) << CHUM_CLUE_COUNT) - UINT32_C(1);
    uint32_t valid_map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    uint32_t valid_key_item_mask =
        (UINT32_C(1) << CHUM_KEY_ITEM_COUNT) - UINT32_C(1);
    valid_cinematic_mask =
        cinematic_count >= 32 ? UINT32_MAX :
        (UINT32_C(1) << (unsigned int)cinematic_count) - UINT32_C(1);
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->capacity_cost > 0)
            valid_cyberware_mask |= equipment_bit(index);
    }
    if (!game) message = "state pointer is null";
    if (!message &&
        (game->input_prompt_device < GAME_PROMPT_KEYBOARD ||
         game->input_prompt_device > GAME_PROMPT_CONTROLLER ||
         game->input_command_cursor < 0 ||
         game->input_command_cursor > 63 ||
         game->matrix_map_visible < 0 ||
         game->matrix_map_visible > 1))
        message = "transient input state is invalid";
    if (!message && !game_content_validate(NULL, 0u))
        message = "compiled content is invalid";
    if (!message && (game->area_id < 0 || game->area_id >= CHUM_AREA_COUNT ||
                     !tile_walkable(game, game->player_x, game->player_y)))
        message = "world position or area is invalid";
    if (!message &&
        ((game->contact_mask & ~valid_contact_mask) != 0u ||
         (game->clue_mask & ~valid_clue_mask) != 0u ||
         (game->map_mask & ~valid_map_mask) != 0u ||
         (game->key_item_mask & ~valid_key_item_mask) != 0u ||
         (game->contact_mask & UINT32_C(1)) == 0u ||
         (game->map_mask & UINT32_C(1)) == 0u ||
         (game->map_mask &
          (UINT32_C(1) << (unsigned int)game->area_id)) == 0u))
        message = "terminal knowledge masks are invalid";
    if (!message && (game->credits < 0 || game->reputation < 0 ||
                     game->mission_stage < 0 ||
                     game->mission_stage > CHUM_MISSION_COUNT))
        message = "career counters are invalid";
    if (!message && (game->mission_id < -1 ||
                     game->mission_id >= CHUM_MISSION_COUNT ||
                     game->mission_phase < 0 || game->mission_phase > 4 ||
                     (game->mission_id < 0 && game->mission_phase != 0)))
        message = "mission state is invalid";
    if (!message && (game->dialogue_id < -1 ||
                     game->dialogue_id >= CHUM_DIALOGUE_COUNT))
        message = "dialogue state is invalid";
    if (!message &&
        (game->dialogue_cursor < 0 ||
         game->dialogue_cursor >= CHUM_DIALOGUE_CHOICE_MAX ||
         (game->mode != GAME_MODE_DIALOGUE &&
          game->dialogue_cursor != 0) ||
         (game->mode == GAME_MODE_DIALOGUE &&
          (size_t)game->dialogue_cursor >=
              game_content_dialogue(game->dialogue_id)->choice_count) ||
         (game->dialogue_choice_history &
          ~((UINT32_C(1) << (CHUM_DIALOGUE_COUNT * 2)) -
            UINT32_C(1))) != 0u))
        message = "dialogue choice state is invalid";
    for (index = 0; !message && index < CHUM_DIALOGUE_COUNT; ++index) {
        int recorded = game_dialogue_recorded_choice(game, index);
        bool settled =
            (game->dialogue_flags &
             (UINT32_C(1) << (unsigned int)index)) != 0u;
        if ((recorded >= 0) != settled ||
            (recorded >= 0 &&
             (size_t)recorded >=
                 game_content_dialogue(index)->choice_count))
            message = "dialogue choice history is inconsistent";
    }
    for (index = 0; !message && index < CHUM_ITEM_COUNT; ++index)
        if (game->inventory[index] < 0 || game->inventory[index] > 99)
            message = "inventory quantity is invalid";
    for (index = 0; !message && index < CHUM_AMMO_COUNT; ++index)
        if (game->stash_ammo[index] < 0 ||
            game->stash_ammo[index] > 999)
            message = "stash ammunition is invalid";
    if (!message &&
        ((game->stash_equipment_mask & ~valid_equipment_mask) != 0u ||
         game_inventory_load(game, -1) > CHUM_STASH_CAPACITY))
        message = "group stash capacity or ownership is invalid";
    if (!message && (game->active_crew < 0 ||
                     game->active_crew >= CHUM_CREW_COUNT ||
                     game->action_points < 0 ||
                     game->action_points > CHUM_MAX_ACTION_POINTS))
        message = "active crew or action points are invalid";
    for (index = 0; !message && index < CHUM_CREW_COUNT; ++index) {
        int runner_id = game->crew_runner_ids[index];
        uint32_t bit;
        if (runner_id < 0 ||
            runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT ||
            (index == 0 && runner_id != 0)) {
            message = "active runner mapping is invalid";
            continue;
        }
        bit = UINT32_C(1) << (unsigned int)runner_id;
        if ((active_runner_mask & bit) != 0u)
            message = "active runner mapping is duplicated";
        active_runner_mask |= bit;
    }
    if (!message &&
        !member_conscious(&game->crew[game->active_crew]))
        message = "selected active crew member is not conscious";
    for (index = 0; !message && index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        const chum_equipment *weapon = game_content_equipment(member->weapon_id);
        const chum_equipment *armor = game_content_equipment(member->armor_id);
        const chum_equipment *cyber = game_content_equipment(member->cyberware_id);
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        chum_derived_stats derived;
        int record;
        if (member->max_hp < 1 || member->hp < 0 || member->hp > member->max_hp)
            message = "crew HP is invalid";
        else if (member->max_edge < 1 || member->edge < 0 ||
                 member->edge > member->max_edge)
            message = "crew Edge is invalid";
        else if (member->armor < 0 || member->armor > 12 ||
                 member->cyberware < 0 || member->cyberware > 12 ||
                 member->loyalty < 0 || member->loyalty > CHUM_MAX_LOYALTY ||
                 member->xp < 0 || member->xp >= 40 ||
                 member->advancement < 0 ||
                 member->advancement > CHUM_ADVANCEMENT_MAX ||
                 member->deck_condition < 0 ||
                 !deck ||
                 member->deck_condition > deck->max_condition)
            message = "crew advancement is invalid";
        else if (!game_validate_build(member, NULL, 0u) ||
                 !game_derive_stats(member, &derived) ||
                 member->max_hp != derived.physical_max ||
                 member->max_stun != derived.stun_max ||
                 member->stun < 0 || member->stun > member->max_stun)
            message = "crew build or derived statistics are invalid";
        else if (!weapon || weapon->slot != CHUM_SLOT_WEAPON ||
                 !armor || armor->slot != CHUM_SLOT_ARMOR ||
                 !cyber || cyber->slot != CHUM_SLOT_CYBERWARE)
            message = "crew loadout is invalid";
        else if ((member->owned_equipment_mask & ~valid_equipment_mask) != 0u ||
                 (member->owned_equipment_mask &
                  equipment_bit(member->weapon_id)) == 0u ||
                 (member->owned_equipment_mask &
                  equipment_bit(member->armor_id)) == 0u ||
                 (member->owned_equipment_mask &
                  equipment_bit(member->cyberware_id)) == 0u)
            message = "crew loadout ownership is invalid";
        else if ((member->installed_cyberware_mask &
                  ~valid_cyberware_mask) != 0u ||
                 (member->integrated_cyberware_mask &
                  ~valid_cyberware_mask) != 0u ||
                 (member->installed_cyberware_mask &
                  ~member->owned_equipment_mask) != 0u ||
                 (member->installed_cyberware_mask &
                  ~member->integrated_cyberware_mask) != 0u ||
                 game_cyberware_capacity_used(member) < 0 ||
                 game_cyberware_capacity_used(member) >
                    CHUM_CYBERWARE_CAPACITY ||
                 (member->installed_cyberware_mask == 0u &&
                  member->cyberware_id != CHUM_UNAUGMENTED_EQUIPMENT) ||
                 (member->installed_cyberware_mask != 0u &&
                  (member->installed_cyberware_mask &
                   equipment_bit(member->cyberware_id)) == 0u))
            message = "crew cyberware capacity or integration is invalid";
        else if ((member->known_spell_mask & ~valid_spell_mask) != 0u ||
                 (member->active_spell < -1 ||
                  member->active_spell >= CHUM_SPELL_COUNT) ||
                 (member->known_spell_mask == 0u &&
                  member->active_spell != -1) ||
                 (member->active_spell >= 0 &&
                  (member->known_spell_mask &
                   spell_bit(member->active_spell)) == 0u) ||
                 member->sustained_spell < -1 ||
                 member->sustained_spell >= CHUM_SPELL_COUNT ||
                 (member->sustained_spell >= 0 &&
                  ((member->known_spell_mask &
                    spell_bit(member->sustained_spell)) == 0u ||
                   !game_content_spell(member->sustained_spell) ||
                   !game_content_spell(member->sustained_spell)->sustained)) ||
                 member->magic_barrier < 0 ||
                 member->magic_barrier > 100 ||
                 (member->magic_barrier > 0 &&
                  (member->sustained_spell < 0 ||
                   game_content_spell(member->sustained_spell)->role !=
                    CHUM_SPELL_DEFENSIVE)) ||
                 (!member_conscious(member) &&
                  (member->sustained_spell >= 0 ||
                   member->magic_barrier > 0)))
            message = "crew spell loadout or sustained effect is invalid";
        else if ((member->program_library_mask & ~valid_program_mask) != 0u ||
                 (member->active_program_mask &
                  ~member->program_library_mask) != 0u ||
                 member->active_program_mask == 0u ||
                 (member->matrix_file_mask & ~valid_matrix_file_mask) != 0u ||
                 game_program_memory_used(member) > deck->memory ||
                 game_matrix_storage_used(member) > deck->storage)
            message = "crew deck memory, library, or storage is invalid";
        else if (member->availability < 0 || member->availability > 100 ||
                 member->fee < 0 || member->fee > 9999 ||
                 member->recovery_runs < 0 || member->recovery_runs > 99 ||
                 member->runner_state < CHUM_RUNNER_ACTIVE ||
                 member->runner_state > CHUM_RUNNER_LOST ||
                 ((member->runner_state == CHUM_RUNNER_ACTIVE ||
                   member->runner_state == CHUM_RUNNER_AVAILABLE ||
                   member->runner_state == CHUM_RUNNER_RECOVERING) &&
                  (member->hp <= 0 ||
                   member->stun >= member->max_stun)) ||
                 ((member->runner_state == CHUM_RUNNER_ACTIVE ||
                   member->runner_state == CHUM_RUNNER_AVAILABLE ||
                   member->runner_state == CHUM_RUNNER_INCAPACITATED ||
                   member->runner_state == CHUM_RUNNER_CAPTURED ||
                   member->runner_state == CHUM_RUNNER_LOST) &&
                  member->recovery_runs != 0) ||
                 (member->runner_state == CHUM_RUNNER_RECOVERING &&
                  member->recovery_runs == 0) ||
                 (member->runner_state == CHUM_RUNNER_INCAPACITATED &&
                  member->hp > 0 &&
                  member->stun < member->max_stun) ||
                 ((member->runner_state == CHUM_RUNNER_CAPTURED ||
                   member->runner_state == CHUM_RUNNER_LOST) &&
                  (member->hp != 0 ||
                   member->stun != member->max_stun)) ||
                 (member->runner_state == CHUM_RUNNER_LOST &&
                  member->availability != 0))
            message = "crew roster state is invalid";
        else if (member->status < CHUM_STATUS_CLEAR ||
                 member->status > CHUM_STATUS_SUPPRESSED ||
                 member->overwatch < 0 || member->overwatch > 1)
            message = "crew tactical state is invalid";
        else if (member->battle_x < 0 || member->battle_x >= CHUM_BATTLE_COLUMNS ||
                 member->battle_y < 0 || member->battle_y >= CHUM_BATTLE_ROWS)
            message = "crew battle position is invalid";
        for (record = 0;
             !message && record < CHUM_PROGRAM_COUNT; ++record) {
            const chum_program_record *program =
                game_content_program(record);
            if (member->program_cooldown[record] < 0 ||
                member->program_cooldown[record] > 99 ||
                ((member->program_library_mask & program_bit(record)) != 0u &&
                 (!program || program->minimum_tier > deck->tier)))
                message = "crew program compatibility or cooldown is invalid";
        }
        for (record = 0; !message && record < CHUM_ITEM_COUNT; ++record)
            if (member->inventory[record] < 0 ||
                member->inventory[record] > 99)
                message = "personal item quantity is invalid";
        for (record = 0; !message && record < CHUM_AMMO_COUNT; ++record)
            if (member->ammo[record] < 0 || member->ammo[record] > 999)
                message = "personal ammunition is invalid";
        for (record = 0;
             !message && record < CHUM_EQUIPMENT_COUNT; ++record) {
            const chum_equipment *equipment =
                game_content_equipment(record);
            if (!equipment) {
                message = "personal weapon record is invalid";
            } else if (equipment->slot == CHUM_SLOT_WEAPON) {
                bool owned =
                    (member->owned_equipment_mask &
                     equipment_bit(record)) != 0u;
                if (member->weapon_ammo[record] < 0 ||
                    member->weapon_ammo[record] > equipment->magazine ||
                    (!owned && member->weapon_ammo[record] != 0))
                    message = "personal magazine state is invalid";
            } else if (member->weapon_ammo[record] != 0) {
                message = "non-weapon magazine state is invalid";
            }
        }
        if (!message &&
            game_inventory_load(game, index) >
                game_inventory_capacity(game, index))
            message = "personal inventory capacity is exceeded";
        if (!message &&
            (game->crew_posture[index] < CHUM_POSTURE_HOLD ||
             game->crew_posture[index] > CHUM_POSTURE_AGGRESSIVE))
            message = "runner posture is invalid";
        if (member_conscious(member)) living = true;
    }
    if (!message && !living) message = "the entire crew is down";
    if (!message && (game->mode < GAME_MODE_WORLD ||
                     game->mode > GAME_MODE_TERMINAL))
        message = "game mode is invalid";
    if (!message &&
        (game->starter_archetype < 0 ||
         game->starter_archetype >= CHUM_STARTER_ARCHETYPE_COUNT ||
         game->onboarding_page < 0 || game->onboarding_page > 2 ||
         game->tutorial_complete < 0 || game->tutorial_complete > 1 ||
         (game->mode == GAME_MODE_NEW_GAME &&
          game->tutorial_complete != 0) ||
         (game->mode != GAME_MODE_NEW_GAME &&
          (game->tutorial_complete != 1 || game->onboarding_page != 0))))
        message = "new-game onboarding state is invalid";
    if (!message &&
        (game->character_crew < 0 ||
         game->character_crew >= CHUM_CREW_COUNT ||
         game->character_section < CHUM_CHARACTER_ATTRIBUTES ||
         game->character_section >= CHUM_CHARACTER_SECTION_COUNT ||
         game->character_cursor < 0 ||
         game->character_cursor >=
            character_section_size(game->character_section)))
        message = "character sheet state is invalid";
    if (!message &&
        (game->economy_owner < -1 ||
         game->economy_owner >= CHUM_CREW_COUNT ||
         game->economy_section < CHUM_INVENTORY_ITEMS ||
         game->economy_section > CHUM_INVENTORY_EQUIPMENT ||
         game->economy_cursor < 0 ||
         game->economy_cursor >= section_count(game->economy_section) ||
         game->service_cursor < 0 ||
         game->service_cursor >= CHUM_SERVICE_COUNT ||
         game->service_option < 0 ||
         game->service_option >=
            (game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT ?
             CHUM_PROGRAM_COUNT : CHUM_EQUIPMENT_COUNT) ||
         game->vendor_id < -1 || game->vendor_id >= CHUM_VENDOR_COUNT))
        message = "economy menu state is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT &&
        game->service_option >= CHUM_RECRUITABLE_RUNNER_COUNT)
        message = "runner-contract selection is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_SPELL_TRAINING &&
        game->service_option >= CHUM_SPELL_COUNT)
        message = "spell-training selection is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT &&
        game->service_option >= CHUM_PROGRAM_COUNT)
        message = "program-loadout selection is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_DECK_UPGRADE &&
        game->service_option >= CHUM_CYBERDECK_COUNT)
        message = "deck-upgrade selection is invalid";
    if (!message &&
        ((game->mode == GAME_MODE_VENDOR) != (game->vendor_id >= 0)))
        message = "vendor mode is inconsistent";
    if (!message &&
        ((game->mode == GAME_MODE_VENDOR ||
          game->mode == GAME_MODE_SERVICES) &&
         game->economy_owner < 0))
        message = "economy menu has no selected runner";
    if (!message && game->mode == GAME_MODE_VENDOR &&
        !vendor_policy_accessible(
            game, game_content_vendor(game->vendor_id)))
        message = "active vendor policy is invalid";
    if (!message &&
        ((game->mode == GAME_MODE_SERVICES &&
          !service_access(game)) ||
         (game->mode == GAME_MODE_INVENTORY &&
          game->economy_owner < 0 &&
          !game_service_available(game, CHUM_SERVICE_STASH))))
        message = "safehouse economy access is invalid";
    if (!message &&
        (game->campaign_hour < 0 || game->campaign_hour > 999999 ||
         game->contract_history_count < 0 ||
         game->contract_history_count > CHUM_CONTRACT_HISTORY_COUNT ||
         game->terminal_section < CHUM_TERMINAL_ACTIVE ||
         game->terminal_section >= CHUM_TERMINAL_SECTION_COUNT ||
         game->terminal_cursor < 0 ||
         game->terminal_cursor > CHUM_CONTACT_COUNT ||
         !game_contract_valid(&game->story_contract) ||
         !game_contract_valid(&game->generated_contract)))
        message = "contract or terminal state is invalid";
    for (index = 0; !message && index < CHUM_FACTION_COUNT; ++index)
        if (game->faction_reputation[index] < -10 ||
            game->faction_reputation[index] > 10)
            message = "faction reputation is invalid";
    for (index = 0; !message && index < CHUM_CONTACT_COUNT; ++index)
        if (game->contact_reputation[index] < -10 ||
            game->contact_reputation[index] > 10)
            message = "contact reputation is invalid";
    for (index = 0;
         !message && index < CHUM_CONTRACT_HISTORY_COUNT; ++index) {
        if (index < game->contract_history_count) {
            if (!game_contract_valid(&game->contract_history[index]) ||
                game->contract_history[index].state !=
                    CHUM_CONTRACT_SETTLED)
                message = "contract history is invalid";
        } else if (game->contract_history[index].state !=
                   CHUM_CONTRACT_EMPTY) {
            message = "unused contract history is not empty";
        }
    }
    if (!message &&
        (game->player_facing < GAME_PLAYER_DOWN ||
         game->player_facing > GAME_PLAYER_UP ||
         game->player_offset_x < -CHUM_WORLD_POSITION_SCALE / 2 ||
         game->player_offset_x >= CHUM_WORLD_POSITION_SCALE / 2 ||
         game->player_offset_y < -CHUM_WORLD_POSITION_SCALE / 2 ||
         game->player_offset_y >= CHUM_WORLD_POSITION_SCALE / 2 ||
         game->movement_held < 0 ||
         (game->movement_held & ~CHUM_MOVEMENT_MASK) != 0 ||
         game->walk_ticks > 12u))
        message = "player fixed-step movement state is invalid";
    if (!message && ((game->mode == GAME_MODE_DIALOGUE) !=
                     (game->dialogue_id >= 0)))
        message = "dialogue mode is inconsistent";
    if (!message && (game->cinematic_seen_mask & ~valid_cinematic_mask) != 0u)
        message = "cinematic history contains unknown scenes";
    if (!message && (game->cinematic_reduced_motion < 0 ||
                     game->cinematic_reduced_motion > 1 ||
                     game->cinematic_skip_held < 0 ||
                     game->cinematic_skip_held > 1 ||
                     game->cinematic_skip_ticks < 0 ||
                     game->cinematic_skip_ticks > CHUM_CINEMATIC_SKIP_TICKS))
        message = "cinematic accessibility state is invalid";
    if (!message &&
        (game->accessibility_text_speed < GAME_TEXT_SPEED_SLOW ||
         game->accessibility_text_speed > GAME_TEXT_SPEED_INSTANT ||
         game->accessibility_battle_speed <
             GAME_BATTLE_SPEED_DELIBERATE ||
         game->accessibility_battle_speed > GAME_BATTLE_SPEED_FAST ||
         game->accessibility_reduced_flash < 0 ||
         game->accessibility_reduced_flash > 1 ||
         game->accessibility_hold_actions < GAME_HOLD_ACTIONS_HOLD ||
         game->accessibility_hold_actions > GAME_HOLD_ACTIONS_TOGGLE ||
         game->accessibility_tactical_assist <
             GAME_TACTICAL_ASSIST_PREVIEW ||
         game->accessibility_tactical_assist >
             GAME_TACTICAL_ASSIST_QUICK))
        message = "session accessibility state is invalid";
    if (!message && game->mode == GAME_MODE_CINEMATIC) {
        cinematic = game_content_cinematic(game->cinematic_id);
        if (!cinematic || game->cinematic_page < 0 ||
            (size_t)game->cinematic_page >= cinematic->caption_count ||
            (game->cinematic_return_mode != GAME_MODE_WORLD &&
             game->cinematic_return_mode != GAME_MODE_JOURNAL))
            message = "active cinematic state is invalid";
    }
    if (!message && game->mode != GAME_MODE_CINEMATIC &&
        (game->cinematic_id != -1 || game->cinematic_page != 0 ||
         game->cinematic_elapsed_ticks != 0u ||
         game->cinematic_skip_held != 0 ||
         game->cinematic_skip_ticks != 0))
        message = "inactive cinematic state is inconsistent";
    if (!message && game->cinematic_journal_cursor != -1 &&
        (game->cinematic_journal_cursor < 0 ||
         game->cinematic_journal_cursor >= cinematic_count ||
         (game->cinematic_seen_mask &
          cinematic_bit(game->cinematic_journal_cursor)) == 0u))
        message = "cinematic journal cursor is invalid";
    if (!message && game->mode == GAME_MODE_JOURNAL &&
        game->cinematic_journal_cursor < 0)
        message = "cinematic journal has no selected scene";
    if (!message && game->mode == GAME_MODE_CINEMATIC &&
        game->cinematic_return_mode == GAME_MODE_JOURNAL &&
        game->cinematic_journal_cursor < 0)
        message = "cinematic replay return state is invalid";
    if (!message && game->mode == GAME_MODE_INTERLUDE) {
        interlude = game_content_interlude(game->interlude_id);
        if (!interlude || game->interlude_page < 0 ||
            (size_t)game->interlude_page >= interlude->page_count)
            message = "active interlude state is invalid";
    }
    if (!message && game->mode != GAME_MODE_INTERLUDE &&
        (game->interlude_id != -1 || game->interlude_page != 0))
        message = "inactive interlude state is inconsistent";
    if (!message && (game->trace < 0 || game->trace > 100 ||
                     game->cover < 0 || game->cover > 3 ||
                     game->enemy_disabled_turns < 0 ||
                     game->enemy_disabled_turns > 1 ||
                     game->combat_cadence_ticks >=
                         CHUM_COMBAT_CADENCE_TICKS ||
                     game->combat_paused < 0 ||
                     game->combat_paused > 1 ||
                     game->enemy_count < 0 || game->enemy_count > CHUM_ENEMY_MAX ||
                     game->combat_round < 0 || game->flash_ticks < 0 ||
                     game->flash_ticks > 8))
        message = "tactical counters are invalid";
    if (!message && !special_feedback_valid(game))
        message = "special feedback presentation is invalid";
    if (!message &&
        (game->standard_attack_ticks < 0 ||
         game->standard_attack_ticks > CHUM_STANDARD_ATTACK_TICKS ||
         (game->standard_attack_ticks == 0 &&
          (game->standard_attack_actor != -1 ||
           game->standard_attack_target != -1)) ||
         (game->standard_attack_ticks > 0 &&
          (game->mode != GAME_MODE_ENCOUNTER ||
           game->standard_attack_actor < 0 ||
           game->standard_attack_actor >= CHUM_CREW_COUNT ||
           (game->standard_attack_target >= 0 ?
            game->standard_attack_target >= game->enemy_count :
            !game_standard_attack_melee_target(game, NULL))))))
        message = "standard attack presentation is invalid";
    if (!message &&
        (game->enemy_attack_ticks < 0 ||
         game->enemy_attack_ticks > CHUM_ENEMY_ATTACK_TICKS ||
         (game->enemy_attack_ticks == 0 &&
          (game->enemy_attack_actor != -1 ||
           game->enemy_attack_target != -1 ||
           game->enemy_attack_damage != 0)) ||
         (game->enemy_attack_ticks > 0 &&
          (game->mode != GAME_MODE_ENCOUNTER ||
           game->enemy_attack_actor < 0 ||
           game->enemy_attack_actor >= game->enemy_count ||
           game->enemy_attack_target < 0 ||
           game->enemy_attack_target >= CHUM_CREW_COUNT ||
           game->enemy_attack_damage < 1))))
        message = "enemy attack presentation is invalid";
    if (!message &&
        ((game->standard_aim_actor == -1) !=
         (game->standard_aim_target == -1) ||
         (game->standard_aim_actor >= 0 &&
          (game->mode != GAME_MODE_ENCOUNTER ||
           game->standard_aim_actor >= CHUM_CREW_COUNT ||
           game->standard_aim_target < 0 ||
           game->standard_aim_target >= game->enemy_count ||
           !member_conscious(
               &game->crew[game->standard_aim_actor]) ||
           !enemy_active(
               &game->enemies[game->standard_aim_target])))))
        message = "standard attack aim is invalid";
    for (index = 0; !message && index < game->enemy_count; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        if (!game_content_enemy(enemy->archetype) || enemy->max_hp < 1 ||
            enemy->hp < 0 || enemy->hp > enemy->max_hp || enemy->armor < 0 ||
            enemy->status < CHUM_STATUS_CLEAR ||
            enemy->status > CHUM_STATUS_SUPPRESSED ||
            enemy->x < 0 || enemy->x >= CHUM_BATTLE_COLUMNS ||
            enemy->y < 0 || enemy->y >= CHUM_BATTLE_ROWS ||
            enemy->alert < 0 || enemy->alert > 1 ||
            enemy->magazine < 0 || enemy->magazine > 3 ||
            enemy->reserve_ammo < 0 || enemy->reserve_ammo > 99 ||
            enemy->morale < 0 || enemy->morale > 100 ||
            enemy->surrendered < 0 || enemy->surrendered > 1 ||
            (enemy->surrendered && enemy->morale != 0))
            message = "enemy tactical state is invalid";
    }
    if (!message &&
        (game->facility_area < -1 ||
         game->facility_area >= CHUM_DISTRICT_COUNT ||
         game->facility_alert < CHUM_ALERT_UNAWARE ||
         game->facility_alert > CHUM_ALERT_LOCKDOWN ||
         game->facility_awareness < 0 || game->facility_awareness > 100 ||
         game->facility_noise < 0 || game->facility_noise > 100 ||
         game->stealth_mode < 0 || game->stealth_mode > 1 ||
         game->sensors_disabled < 0 || game->sensors_disabled > 1 ||
         game->facility_clearance < 0 || game->facility_clearance > 1 ||
         game->facility_door_open < 0 || game->facility_door_open > 1 ||
         game->facility_objective_secured < 0 ||
         game->facility_objective_secured > 1 ||
         game->facility_route < CHUM_FACILITY_NONE ||
         game->facility_route > CHUM_FACILITY_MAGICAL ||
         game->encounter_origin < CHUM_ENCOUNTER_WORLD ||
         game->encounter_origin > CHUM_ENCOUNTER_MAGICAL ||
         game->reinforcement_timer < 0 ||
         game->reinforcement_timer > 12 ||
         game->reinforcement_waves < 0 ||
         game->reinforcement_waves > 99 ||
         game->escape_pressure < 0 || game->escape_pressure > 99 ||
         game->captured_hostiles < 0 ||
         game->captured_hostiles > 99 ||
         (game->facility_area < 0 &&
          (game->facility_alert != CHUM_ALERT_UNAWARE ||
           game->facility_awareness != 0 ||
           game->facility_noise != 0 ||
           game->stealth_mode != 0 ||
           game->sensors_disabled != 0 ||
           game->facility_clearance != 0 ||
           game->facility_door_open != 0 ||
           game->facility_objective_secured != 0 ||
           game->facility_route != CHUM_FACILITY_NONE ||
           game->reinforcement_timer != 0 ||
           game->reinforcement_waves != 0 ||
           game->escape_pressure != 0))))
        message = "facility security state is invalid";
    if (!message && (game->matrix_return_mode != GAME_MODE_WORLD &&
                     game->matrix_return_mode != GAME_MODE_ENCOUNTER))
        message = "matrix return mode is invalid";
    if (!message &&
        (game->matrix_operator < 0 ||
         game->matrix_operator >= CHUM_CREW_COUNT ||
         (game->mode == GAME_MODE_MATRIX &&
          (!member_conscious(&game->crew[game->matrix_operator]) ||
           game->crew[game->matrix_operator].deck_condition <= 0))))
        message = "matrix operator is invalid";
    if (!message && (game->extraction_ready < 0 ||
                     game->extraction_ready > 1 ||
                     (game->extraction_ready != 0 &&
                      (game->mission_id < 0 || game->mission_phase != 4))))
        message = "extraction state is invalid";
    if (!message &&
        (game->mode == GAME_MODE_ENCOUNTER ||
         (game->mode == GAME_MODE_MATRIX &&
          game->matrix_return_mode == GAME_MODE_ENCOUNTER))) {
        if (game->enemy_count < 1)
            message = "active encounter has no hostile records";
        else if (enemies_alive(game) &&
                 (game->target_enemy < 0 ||
                  game->target_enemy >= game->enemy_count ||
                  !enemy_active(
                      &game->enemies[game->target_enemy])))
            message = "active encounter target is invalid";
        else if (!enemies_alive(game) &&
                 (!facility_battle(game) ||
                  game->facility_objective_secured ||
                  game->target_enemy != -1))
            message = "cleared facility encounter state is invalid";
        else if ((tactical_error =
                      tactical_positions_error(game)) != NULL)
            message = tactical_error;
    }
    if (!message && (game->matrix_x < 0 ||
                     game->matrix_x >= CHUM_MATRIX_COLUMNS ||
                     game->matrix_y < 0 ||
                     game->matrix_y >= CHUM_MATRIX_ROWS ||
                     game->matrix_ice_hp < 0 || game->matrix_progress < 0 ||
                     game->matrix_progress > 2 || game->matrix_ap < 0 ||
                     game->matrix_ap > CHUM_MATRIX_MAX_AP + 1 ||
                     game->matrix_program < CHUM_PROGRAM_SPOOF ||
                     game->matrix_program > CHUM_PROGRAM_PURGE ||
                     game->matrix_ice_id < -1 ||
                     game->matrix_ice_id >= CHUM_MATRIX_ICE_COUNT ||
                     (game->matrix_ice_hp > 0 &&
                      game->matrix_ice_id < 0) ||
                     game->matrix_blocked < 0 ||
                     game->matrix_blocked > 1 ||
                     game->matrix_system_id < 0 ||
                     game->matrix_system_id >= CHUM_MATRIX_SYSTEM_COUNT ||
                     game->matrix_objective_id < 0 ||
                     game->matrix_objective_id >=
                        CHUM_MATRIX_OBJECTIVE_COUNT ||
                     game->matrix_procedural < 0 ||
                     game->matrix_procedural > 1 ||
                     game->matrix_owner < 0 ||
                     game->matrix_owner >= CHUM_FACTION_COUNT ||
                     game->matrix_tier < 0 || game->matrix_tier > 4 ||
                     game->matrix_alert_posture < CHUM_ALERT_UNAWARE ||
                     game->matrix_alert_posture > CHUM_ALERT_LOCKDOWN ||
                     game->matrix_persona < 0 ||
                     game->matrix_persona > game->matrix_persona_max ||
                     game->matrix_persona_max < 0 ||
                     game->matrix_persona_max > 200 ||
                     game->matrix_shield < 0 ||
                     game->matrix_shield > game->matrix_persona_max ||
                     game->matrix_trace_stage < CHUM_TRACE_CLEAR ||
                     game->matrix_trace_stage > CHUM_TRACE_RESOLVED ||
                     game->matrix_trace_consequence < 0 ||
                     game->matrix_trace_consequence > 1 ||
                     (game->matrix_mapped_high &
                      ~UINT32_C(0x80000007)) != 0u ||
                     (game->mode == GAME_MODE_MATRIX &&
                      (game->matrix_tier < 1 ||
                       game->matrix_system_seed == 0u ||
                       game->matrix_persona_max < 1 ||
                       game->matrix_persona < 1)) ||
                     (game->mode == GAME_MODE_MATRIX &&
                      !matrix_open(game, game->matrix_x, game->matrix_y))))
        message = "matrix state is invalid";
    if (message && error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    else if (!message && error && error_size)
        error[0] = '\0';
    return message == NULL;
}

static void put_u32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static uint32_t get_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           (uint32_t)bytes[1] << 8 |
           (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

static void write_u32(uint8_t *payload, size_t *offset, uint32_t value)
{
    put_u32(payload + *offset, value);
    *offset += 4u;
}

static void write_int(uint8_t *payload, size_t *offset, int value)
{
    put_u32(payload + *offset, (uint32_t)(int32_t)value);
    *offset += 4u;
}

static void write_u8(uint8_t *payload, size_t *offset, unsigned int value)
{
    payload[*offset] = (uint8_t)value;
    *offset += 1u;
}

static void write_u16(uint8_t *payload, size_t *offset, unsigned int value)
{
    payload[*offset] = (uint8_t)value;
    payload[*offset + 1u] = (uint8_t)(value >> 8);
    *offset += 2u;
}

static void write_u64(uint8_t *payload, size_t *offset, uint64_t value)
{
    write_u32(payload, offset, (uint32_t)(value & UINT32_MAX));
    write_u32(payload, offset, (uint32_t)(value >> 32));
}

static bool read_int(const uint8_t *payload, size_t size,
                     size_t *offset, int *value)
{
    int32_t decoded;
    if (*offset > size || size - *offset < 4u) return false;
    decoded = (int32_t)get_u32(payload + *offset);
    *offset += 4u;
    *value = (int)decoded;
    return true;
}

static bool read_u32(const uint8_t *payload, size_t size,
                     size_t *offset, uint32_t *value)
{
    if (*offset > size || size - *offset < 4u) return false;
    *value = get_u32(payload + *offset);
    *offset += 4u;
    return true;
}

static bool read_u8(const uint8_t *payload, size_t size,
                    size_t *offset, uint8_t *value)
{
    if (!value || *offset >= size) return false;
    *value = payload[*offset];
    *offset += 1u;
    return true;
}

static bool read_u16(const uint8_t *payload, size_t size,
                     size_t *offset, uint16_t *value)
{
    if (!value || *offset > size || size - *offset < 2u)
        return false;
    *value = (uint16_t)payload[*offset] |
             (uint16_t)((uint16_t)payload[*offset + 1u] << 8);
    *offset += 2u;
    return true;
}

static bool read_u64(const uint8_t *payload, size_t size,
                     size_t *offset, uint64_t *value)
{
    uint32_t low;
    uint32_t high;
    if (!value ||
        !read_u32(payload, size, offset, &low) ||
        !read_u32(payload, size, offset, &high))
        return false;
    *value = (uint64_t)low | (uint64_t)high << 32;
    return true;
}

static bool read_mask_low(const uint8_t *payload, size_t size,
                          size_t *offset, uint64_t *value)
{
    uint32_t low;
    if (!value || !read_u32(payload, size, offset, &low)) return false;
    *value = (uint64_t)low;
    return true;
}

static bool read_mask_high(const uint8_t *payload, size_t size,
                           size_t *offset, uint64_t *value)
{
    uint32_t high;
    if (!value || !read_u32(payload, size, offset, &high)) return false;
    *value |= (uint64_t)high << 32;
    return true;
}

static void write_contract(uint8_t *payload, size_t *offset,
                           const chum_contract *contract)
{
    write_u32(payload, offset, contract->uid);
    write_u32(payload, offset, contract->seed);
    write_int(payload, offset, (int)contract->source);
    write_int(payload, offset, (int)contract->state);
    write_int(payload, offset, (int)contract->family);
    write_int(payload, offset, contract->employer_contact_id);
    write_int(payload, offset, contract->target_contact_id);
    write_int(payload, offset, contract->employer_faction_id);
    write_int(payload, offset, contract->opposition_faction_id);
    write_int(payload, offset, contract->target_area);
    write_int(payload, offset, contract->opposition);
    write_int(payload, offset, contract->risk);
    write_int(payload, offset, contract->deadline);
    write_int(payload, offset, contract->base_reward);
    write_int(payload, offset, contract->offered_reward);
    write_int(payload, offset, contract->settled_reward);
    write_u32(payload, offset, contract->objective_mask);
    write_u32(payload, offset, contract->completed_mask);
    write_int(payload, offset, (int)contract->outcome);
    write_int(payload, offset, contract->settlement_code);
}

static bool read_contract(const uint8_t *payload, size_t size,
                          size_t *offset, chum_contract *contract)
{
    int source;
    int state;
    int family;
    int outcome;
    if (!contract) return false;
    return read_u32(payload, size, offset, &contract->uid) &&
           read_u32(payload, size, offset, &contract->seed) &&
           read_int(payload, size, offset, &source) &&
           read_int(payload, size, offset, &state) &&
           read_int(payload, size, offset, &family) &&
           read_int(payload, size, offset,
                    &contract->employer_contact_id) &&
           read_int(payload, size, offset, &contract->target_contact_id) &&
           read_int(payload, size, offset,
                    &contract->employer_faction_id) &&
           read_int(payload, size, offset,
                    &contract->opposition_faction_id) &&
           read_int(payload, size, offset, &contract->target_area) &&
           read_int(payload, size, offset, &contract->opposition) &&
           read_int(payload, size, offset, &contract->risk) &&
           read_int(payload, size, offset, &contract->deadline) &&
           read_int(payload, size, offset, &contract->base_reward) &&
           read_int(payload, size, offset, &contract->offered_reward) &&
           read_int(payload, size, offset, &contract->settled_reward) &&
           read_u32(payload, size, offset, &contract->objective_mask) &&
           read_u32(payload, size, offset, &contract->completed_mask) &&
           read_int(payload, size, offset, &outcome) &&
           read_int(payload, size, offset, &contract->settlement_code) &&
           ((contract->source = (chum_contract_source)source),
            (contract->state = (chum_contract_state)state),
            (contract->family = (chum_run_family_id)family),
            (contract->outcome = (chum_contract_outcome)outcome), true);
}

static void write_roster_member(uint8_t *payload, size_t *offset,
                                const chum_crew_member *member)
{
    int index;
    if (!payload || !offset || !member) return;
    write_u8(payload, offset, (unsigned int)member->runner_state);
    write_u8(payload, offset, (unsigned int)member->loyalty);
    write_u8(payload, offset, (unsigned int)member->availability);
    write_u8(payload, offset, (unsigned int)member->recovery_runs);
    write_u8(payload, offset, (unsigned int)member->hp);
    write_u8(payload, offset, (unsigned int)member->stun);
    write_u8(payload, offset, (unsigned int)member->edge);
    write_u8(payload, offset, (unsigned int)member->advancement);
    write_u8(payload, offset, (unsigned int)member->xp);
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        write_u8(payload, offset, (unsigned int)member->attributes[index]);
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        write_u8(payload, offset, (unsigned int)member->skills[index]);
    write_u8(payload, offset, (unsigned int)member->weapon_id);
    write_u8(payload, offset, (unsigned int)member->armor_id);
    write_u8(payload, offset, (unsigned int)member->cyberware_id);
    write_u8(payload, offset, (unsigned int)member->status);
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        write_u8(payload, offset, (unsigned int)member->inventory[index]);
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        write_u16(payload, offset, (unsigned int)member->ammo[index]);
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_WEAPON)
            write_u8(
                payload, offset,
                (unsigned int)member->weapon_ammo[index]);
    }
    write_u8(payload, offset, (unsigned int)member->deck_condition);
    write_u8(payload, offset, (unsigned int)member->deck_id);
    write_u16(payload, offset, member->program_library_mask);
    write_u16(payload, offset, member->active_program_mask);
    write_u8(payload, offset, member->matrix_file_mask);
    for (index = 0; index < CHUM_PROGRAM_COUNT; ++index)
        write_u8(
            payload, offset,
            (unsigned int)member->program_cooldown[index]);
    write_u64(payload, offset, member->owned_equipment_mask);
    write_u64(payload, offset, member->installed_cyberware_mask);
    write_u64(payload, offset, member->integrated_cyberware_mask);
    write_u32(payload, offset, member->known_spell_mask);
    write_u8(payload, offset, (unsigned int)(uint8_t)member->active_spell);
    write_u8(
        payload, offset,
        (unsigned int)(uint8_t)member->sustained_spell);
    write_u8(payload, offset, (unsigned int)member->magic_barrier);
}

static bool read_roster_member(const uint8_t *payload, size_t size,
                               size_t *offset, int runner_id,
                               chum_crew_member *member)
{
    chum_derived_stats derived;
    uint8_t value8;
    uint16_t value16;
    int index;
    int weapon_records = 0;
    if (!payload || !offset || !member ||
        !initialize_recruit_record(member, runner_id))
        return false;
#define READ_MEMBER_U8(field) \
    (read_u8(payload, size, offset, &value8) && \
     ((member->field = (int)value8), true))
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->runner_state = (chum_runner_state)value8;
    if (!READ_MEMBER_U8(loyalty) ||
        !READ_MEMBER_U8(availability) ||
        !READ_MEMBER_U8(recovery_runs) ||
        !READ_MEMBER_U8(hp) ||
        !READ_MEMBER_U8(stun) ||
        !READ_MEMBER_U8(edge) ||
        !READ_MEMBER_U8(advancement) ||
        !READ_MEMBER_U8(xp))
        return false;
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->attributes[index] = (int)value8;
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->skills[index] = (int)value8;
    if (!READ_MEMBER_U8(weapon_id) ||
        !READ_MEMBER_U8(armor_id) ||
        !READ_MEMBER_U8(cyberware_id))
        return false;
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->status = (chum_status)value8;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->inventory[index] = (int)value8;
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        if (!read_u16(payload, size, offset, &value16))
            return false;
        else
            member->ammo[index] = (int)value16;
    (void)memset(member->weapon_ammo, 0, sizeof member->weapon_ammo);
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (!equipment || equipment->slot != CHUM_SLOT_WEAPON)
            continue;
        if (!read_u8(payload, size, offset, &value8))
            return false;
        member->weapon_ammo[index] = (int)value8;
        weapon_records++;
    }
    if (weapon_records != CHUM_WEAPON_COUNT ||
        !READ_MEMBER_U8(deck_condition) ||
        !READ_MEMBER_U8(deck_id) ||
        !read_u16(payload, size, offset, &value16))
        return false;
    member->program_library_mask = (uint32_t)value16;
    if (!read_u16(payload, size, offset, &value16))
        return false;
    member->active_program_mask = (uint32_t)value16;
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->matrix_file_mask = (uint32_t)value8;
    for (index = 0; index < CHUM_PROGRAM_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->program_cooldown[index] = (int)value8;
    if (!read_u64(
            payload, size, offset, &member->owned_equipment_mask) ||
        !read_u64(
            payload, size, offset, &member->installed_cyberware_mask) ||
        !read_u64(
            payload, size, offset, &member->integrated_cyberware_mask) ||
        !read_u32(payload, size, offset, &member->known_spell_mask) ||
        !read_u8(payload, size, offset, &value8))
        return false;
    member->active_spell = (int)(int8_t)value8;
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->sustained_spell = (int)(int8_t)value8;
    if (!READ_MEMBER_U8(magic_barrier) ||
        !game_derive_stats(member, &derived))
        return false;
#undef READ_MEMBER_U8
    member->max_hp = derived.physical_max;
    member->max_stun = derived.stun_max;
    member->armor = member->attributes[CHUM_ATTRIBUTE_GRIT] / 2;
    member->max_edge = 2 +
        (member->attributes[CHUM_ATTRIBUTE_WILL] +
         member->attributes[CHUM_ATTRIBUTE_PRESENCE]) / 4;
    member->battle_x = 1;
    member->battle_y = 1 + (runner_id % CHUM_CREW_COUNT) * 2;
    member->overwatch = 0;
    return true;
}

static void collapse_current_contact_reputation(
    uint8_t payload[GAME_SAVE_BYTES])
{
    size_t extension =
        (size_t)(GAME_V13_CONTACT_COUNT - GAME_V12_CONTACT_COUNT) * 4u;
    size_t old_tail =
        GAME_CONTACT_REPUTATION_OFFSET +
        (size_t)GAME_V12_CONTACT_COUNT * 4u;
    size_t current_tail = old_tail + extension;
    if (!payload || extension == 0u) return;
    (void)memmove(
        payload + old_tail, payload + current_tail,
        GAME_SAVE_BYTES - current_tail);
    (void)memset(payload + GAME_SAVE_BYTES - extension, 0, extension);
}

size_t game_save_encode(const game_state *game,
                        uint8_t payload[GAME_SAVE_BYTES])
{
    size_t offset = 0u;
    int index;
    if (!game || !payload || !game_validate(game, NULL, 0u)) return 0u;
    (void)memset(payload, 0, GAME_SAVE_BYTES);
    write_u32(payload, &offset, GAME_SAVE_MAGIC);
    write_u32(payload, &offset, GAME_SAVE_VERSION);
#define WRITE_STATE_INT(field) write_int(payload, &offset, game->field)
    WRITE_STATE_INT(player_x); WRITE_STATE_INT(player_y);
    WRITE_STATE_INT(credits); WRITE_STATE_INT(reputation);
    WRITE_STATE_INT(mission_stage);
    write_u32(payload, &offset, game->contact_mask);
    write_u32(payload, &offset, game->steps);
    write_u32(payload, &offset, game->tick);
    write_u32(payload, &offset, game->rng);
    write_int(payload, &offset, (int)game->mode);
    WRITE_STATE_INT(area_id); WRITE_STATE_INT(mission_id);
    WRITE_STATE_INT(mission_phase);
    write_u32(payload, &offset, game->mission_flags);
    write_u32(payload, &offset, game->dialogue_flags);
    write_u32(payload, &offset, game->consequence_flags);
    WRITE_STATE_INT(dialogue_id);
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        write_int(payload, &offset, game->inventory[index]);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        write_int(payload, &offset, member->hp);
        write_int(payload, &offset, member->max_hp);
        write_int(payload, &offset, member->edge);
        write_int(payload, &offset, member->max_edge);
        write_int(payload, &offset, member->armor);
        write_int(payload, &offset, member->cyberware);
        write_int(payload, &offset, member->loyalty);
        write_int(payload, &offset, member->xp);
        write_int(payload, &offset, member->weapon_id);
        write_int(payload, &offset, member->armor_id);
        write_int(payload, &offset, member->cyberware_id);
        write_int(payload, &offset, (int)member->status);
        write_int(payload, &offset, member->battle_x);
        write_int(payload, &offset, member->battle_y);
        write_int(payload, &offset, member->overwatch);
    }
    WRITE_STATE_INT(active_crew); WRITE_STATE_INT(action_points);
    WRITE_STATE_INT(target_enemy); WRITE_STATE_INT(enemy_count);
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        write_int(payload, &offset, enemy->archetype);
        write_int(payload, &offset, enemy->hp);
        write_int(payload, &offset, enemy->max_hp);
        write_int(payload, &offset, enemy->armor);
        write_int(payload, &offset, (int)enemy->status);
        write_int(payload, &offset, enemy->x);
        write_int(payload, &offset, enemy->y);
        write_int(payload, &offset, enemy->alert);
    }
    WRITE_STATE_INT(trace); WRITE_STATE_INT(combat_round);
    WRITE_STATE_INT(cover); WRITE_STATE_INT(enemy_disabled_turns);
    WRITE_STATE_INT(flash_ticks); WRITE_STATE_INT(matrix_x);
    WRITE_STATE_INT(matrix_y); WRITE_STATE_INT(matrix_ice_hp);
    WRITE_STATE_INT(matrix_progress); WRITE_STATE_INT(matrix_ap);
    write_int(payload, &offset, (int)game->matrix_program);
    write_int(payload, &offset, (int)game->matrix_return_mode);
    WRITE_STATE_INT(extraction_ready);
    WRITE_STATE_INT(cinematic_id); WRITE_STATE_INT(cinematic_page);
    write_int(payload, &offset, (int)game->cinematic_return_mode);
    WRITE_STATE_INT(cinematic_journal_cursor);
    write_u32(payload, &offset, game->cinematic_elapsed_ticks);
    write_u32(payload, &offset, game->cinematic_seen_mask);
    WRITE_STATE_INT(cinematic_reduced_motion);
    WRITE_STATE_INT(interlude_id); WRITE_STATE_INT(interlude_page);
    WRITE_STATE_INT(standard_aim_actor);
    WRITE_STATE_INT(standard_aim_target);
    WRITE_STATE_INT(starter_archetype);
    WRITE_STATE_INT(onboarding_page);
    WRITE_STATE_INT(tutorial_complete);
    WRITE_STATE_INT(character_crew);
    WRITE_STATE_INT(character_section);
    WRITE_STATE_INT(character_cursor);
    WRITE_STATE_INT(matrix_operator);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int value;
        write_int(payload, &offset, member->stun);
        write_int(payload, &offset, member->max_stun);
        write_int(payload, &offset, member->advancement);
        for (value = 0; value < CHUM_ATTRIBUTE_COUNT; ++value)
            write_int(payload, &offset, member->attributes[value]);
        for (value = 0; value < CHUM_SKILL_COUNT; ++value)
            write_int(payload, &offset, member->skills[value]);
        write_u32(
            payload, &offset,
            (uint32_t)(member->owned_equipment_mask & UINT32_MAX));
        write_int(payload, &offset, member->availability);
        write_int(payload, &offset, member->fee);
        write_int(payload, &offset, member->recovery_runs);
        write_int(payload, &offset, (int)member->runner_state);
    }
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        write_int(payload, &offset, game->stash_ammo[index]);
    write_u32(
        payload, &offset,
        (uint32_t)(game->stash_equipment_mask & UINT32_MAX));
    WRITE_STATE_INT(economy_owner);
    write_int(payload, &offset, (int)game->economy_section);
    WRITE_STATE_INT(economy_cursor);
    WRITE_STATE_INT(vendor_id);
    WRITE_STATE_INT(service_cursor);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int record;
        for (record = 0; record < CHUM_ITEM_COUNT; ++record)
            write_int(payload, &offset, member->inventory[record]);
        for (record = 0; record < CHUM_AMMO_COUNT; ++record)
            write_int(payload, &offset, member->ammo[record]);
        for (record = 0;
             record < GAME_V13_EQUIPMENT_COUNT; ++record)
            write_int(payload, &offset, member->weapon_ammo[record]);
        write_int(payload, &offset, member->deck_condition);
    }
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        write_int(payload, &offset, game->enemies[index].magazine);
        write_int(payload, &offset, game->enemies[index].reserve_ammo);
    }
    WRITE_STATE_INT(campaign_hour);
    write_u32(payload, &offset, game->clue_mask);
    write_u32(payload, &offset, game->map_mask);
    write_u32(payload, &offset, game->key_item_mask);
    for (index = 0; index < CHUM_FACTION_COUNT; ++index)
        write_int(payload, &offset, game->faction_reputation[index]);
    for (index = 0; index < GAME_V13_CONTACT_COUNT; ++index)
        write_int(payload, &offset, game->contact_reputation[index]);
    write_contract(payload, &offset, &game->story_contract);
    write_contract(payload, &offset, &game->generated_contract);
    for (index = 0; index < CHUM_CONTRACT_HISTORY_COUNT; ++index)
        write_contract(payload, &offset, &game->contract_history[index]);
    WRITE_STATE_INT(contract_history_count);
    write_u32(payload, &offset, game->contract_serial);
    write_int(payload, &offset, (int)game->terminal_section);
    WRITE_STATE_INT(terminal_cursor);
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        write_int(payload, &offset, game->enemies[index].morale);
        write_int(payload, &offset, game->enemies[index].surrendered);
    }
    WRITE_STATE_INT(facility_area);
    write_int(payload, &offset, (int)game->facility_alert);
    WRITE_STATE_INT(facility_awareness);
    WRITE_STATE_INT(facility_noise);
    WRITE_STATE_INT(stealth_mode);
    WRITE_STATE_INT(sensors_disabled);
    WRITE_STATE_INT(facility_clearance);
    WRITE_STATE_INT(facility_door_open);
    WRITE_STATE_INT(facility_objective_secured);
    write_int(payload, &offset, (int)game->facility_route);
    write_int(payload, &offset, (int)game->encounter_origin);
    WRITE_STATE_INT(reinforcement_timer);
    WRITE_STATE_INT(reinforcement_waves);
    WRITE_STATE_INT(escape_pressure);
    WRITE_STATE_INT(captured_hostiles);
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        write_int(payload, &offset, (int)game->crew_posture[index]);
    WRITE_STATE_INT(service_option);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        write_u32(
            payload, &offset,
            (uint32_t)(member->installed_cyberware_mask & UINT32_MAX));
        write_u32(
            payload, &offset,
            (uint32_t)(member->integrated_cyberware_mask & UINT32_MAX));
        write_u32(payload, &offset, member->known_spell_mask);
        write_int(payload, &offset, member->active_spell);
        write_int(payload, &offset, member->sustained_spell);
        write_int(payload, &offset, member->magic_barrier);
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int program_id;
        write_int(payload, &offset, member->deck_id);
        write_u32(payload, &offset, member->program_library_mask);
        write_u32(payload, &offset, member->active_program_mask);
        write_u32(payload, &offset, member->matrix_file_mask);
        for (program_id = 0; program_id < CHUM_PROGRAM_COUNT; ++program_id)
            write_int(payload, &offset,
                      member->program_cooldown[program_id]);
    }
    WRITE_STATE_INT(matrix_persona);
    WRITE_STATE_INT(matrix_persona_max);
    WRITE_STATE_INT(matrix_shield);
    WRITE_STATE_INT(matrix_ice_id);
    WRITE_STATE_INT(matrix_blocked);
    WRITE_STATE_INT(matrix_system_id);
    WRITE_STATE_INT(matrix_objective_id);
    WRITE_STATE_INT(matrix_procedural);
    WRITE_STATE_INT(matrix_owner);
    WRITE_STATE_INT(matrix_tier);
    write_int(payload, &offset, (int)game->matrix_alert_posture);
    write_u32(payload, &offset, game->matrix_system_seed);
    write_u32(payload, &offset, game->matrix_mapped_low);
    write_u32(payload, &offset, game->matrix_mapped_high);
    write_int(payload, &offset, (int)game->matrix_trace_stage);
    WRITE_STATE_INT(matrix_trace_consequence);
    write_u32(payload, &offset, game->dialogue_choice_history);
    WRITE_STATE_INT(dialogue_cursor);
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        write_u32(
            payload, &offset,
            (uint32_t)(game->crew[index].owned_equipment_mask >> 32));
    write_u32(
        payload, &offset,
        (uint32_t)(game->stash_equipment_mask >> 32));
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        int record;
        for (record = GAME_V13_EQUIPMENT_COUNT;
             record < CHUM_EQUIPMENT_COUNT; ++record)
            write_int(
                payload, &offset,
                game->crew[index].weapon_ammo[record]);
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        write_u32(
            payload, &offset,
            (uint32_t)(
                game->crew[index].installed_cyberware_mask >> 32));
        write_u32(
            payload, &offset,
            (uint32_t)(
                game->crew[index].integrated_cyberware_mask >> 32));
    }
    if (offset != GAME_V14_STATE_BYTES) return 0u;
    for (index = 1; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index) {
        const chum_crew_member *member =
            game_roster_member(game, index);
        if (!member) return 0u;
        write_roster_member(payload, &offset, member);
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        write_u8(
            payload, &offset,
            (unsigned int)game->crew_runner_ids[index]);
    for (index = GAME_V13_CONTACT_COUNT;
         index < CHUM_CONTACT_COUNT; ++index)
        write_u8(
            payload, &offset,
            (unsigned int)(uint8_t)(int8_t)
                game->contact_reputation[index]);
    write_u8(payload, &offset, 0u);
    if (offset != GAME_V15_STATE_BYTES) return 0u;
    write_int(payload, &offset, (int)game->player_facing);
    WRITE_STATE_INT(player_offset_x);
    WRITE_STATE_INT(player_offset_y);
#undef WRITE_STATE_INT
    return offset == GAME_V16_STATE_BYTES ? GAME_SAVE_BYTES : 0u;
}

static bool decode_legacy(game_state *game, const uint8_t *payload,
                          size_t payload_size)
{
    game_state restored;
    if (payload_size != GAME_LEGACY_BYTES ||
        get_u32(payload) != GAME_LEGACY_MAGIC ||
        get_u32(payload + 4u) != UINT32_C(1) ||
        get_u32(payload + 8u) > (uint32_t)INT_MAX ||
        get_u32(payload + 12u) > (uint32_t)INT_MAX ||
        get_u32(payload + 16u) > (uint32_t)INT_MAX ||
        get_u32(payload + 20u) > (uint32_t)INT_MAX ||
        get_u32(payload + 24u) > (uint32_t)INT_MAX ||
        get_u32(payload + 28u) > (uint32_t)INT_MAX)
        return false;
    game_init(&restored);
    restored.player_x = (int)get_u32(payload + 8u);
    restored.player_y = (int)get_u32(payload + 12u);
    restored.crew[0].hp = minimum_int((int)get_u32(payload + 16u),
                                      restored.crew[0].max_hp);
    restored.crew[0].edge = minimum_int((int)get_u32(payload + 20u),
                                        restored.crew[0].max_edge);
    restored.credits = (int)get_u32(payload + 24u);
    restored.reputation = (int)get_u32(payload + 28u);
    restored.mission_stage = minimum_int(CHUM_MISSION_COUNT,
                                         restored.reputation);
    restored.steps = get_u32(payload + 32u);
    restored.rng = get_u32(payload + 36u);
    set_message(&restored, "Version-1 save migrated to the production campaign.");
    normalize_migrated_economy(&restored);
    normalize_migrated_contracts(&restored);
    normalize_migrated_infiltration(&restored);
    normalize_migrated_specials(&restored);
    normalize_migrated_matrix(&restored);
    if (!game_validate(&restored, NULL, 0u)) return false;
    *game = restored;
    return true;
}

static bool decode_v2(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    game_state restored;
    size_t offset = 8u;
    int mode;
    int old_enemy_hp;
    int old_enemy_max;
    int old_enemy_armor;
    int index;
    if (payload_size != GAME_V2_BYTES ||
        get_u32(payload) != GAME_SAVE_MAGIC ||
        get_u32(payload + 4u) != GAME_V2_VERSION)
        return false;
    game_init(&restored);
    if (!read_int(payload, payload_size, &offset, &restored.player_x) ||
        !read_int(payload, payload_size, &offset, &restored.player_y) ||
        !read_int(payload, payload_size, &offset, &restored.credits) ||
        !read_int(payload, payload_size, &offset, &restored.reputation) ||
        !read_int(payload, payload_size, &offset, &restored.mission_stage) ||
        !read_u32(payload, payload_size, &offset, &restored.contact_mask) ||
        !read_u32(payload, payload_size, &offset, &restored.steps) ||
        !read_u32(payload, payload_size, &offset, &restored.tick) ||
        !read_u32(payload, payload_size, &offset, &restored.rng) ||
        !read_int(payload, payload_size, &offset, &mode) ||
        !read_int(payload, payload_size, &offset, &restored.active_crew) ||
        !read_int(payload, payload_size, &offset, &restored.action_points) ||
        !read_int(payload, payload_size, &offset, &old_enemy_hp) ||
        !read_int(payload, payload_size, &offset, &old_enemy_max) ||
        !read_int(payload, payload_size, &offset, &old_enemy_armor) ||
        !read_int(payload, payload_size, &offset, &restored.trace) ||
        !read_int(payload, payload_size, &offset, &restored.combat_round) ||
        !read_int(payload, payload_size, &offset, &restored.cover) ||
        !read_int(payload, payload_size, &offset, &restored.enemy_disabled_turns) ||
        !read_int(payload, payload_size, &offset, &restored.flash_ticks))
        return false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &restored.crew[index];
        if (!read_int(payload, payload_size, &offset, &member->hp) ||
            !read_int(payload, payload_size, &offset, &member->max_hp) ||
            !read_int(payload, payload_size, &offset, &member->edge) ||
            !read_int(payload, payload_size, &offset, &member->max_edge) ||
            !read_int(payload, payload_size, &offset, &member->armor) ||
            !read_int(payload, payload_size, &offset, &member->cyberware))
            return false;
    }
    if (offset != GAME_V2_BYTES) return false;
    restored.mission_stage = minimum_int(restored.mission_stage,
                                         CHUM_MISSION_COUNT);
    if (mode == (int)GAME_MODE_ENCOUNTER && old_enemy_hp > 0 &&
        old_enemy_max >= old_enemy_hp) {
        restored.mode = GAME_MODE_ENCOUNTER;
        restored.enemy_count = 1;
        restored.target_enemy = 0;
        restored.enemies[0] = (chum_enemy){
            0, old_enemy_hp, old_enemy_max, old_enemy_armor,
            CHUM_STATUS_CLEAR, 8, 3, 1, 3, 6,
            game_content_enemy(0)->morale, 0
        };
    } else {
        restored.mode = GAME_MODE_WORLD;
        restored.action_points = CHUM_MAX_ACTION_POINTS;
        restored.enemy_count = 0;
        restored.target_enemy = -1;
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        normalize_migrated_member(&restored.crew[index]);
    normalize_migrated_economy(&restored);
    normalize_migrated_contracts(&restored);
    normalize_migrated_infiltration(&restored);
    normalize_migrated_specials(&restored);
    normalize_migrated_matrix(&restored);
    set_message(&restored, "Version-2 crew save migrated with loadouts and campaign state.");
    if (!game_validate(&restored, NULL, 0u)) return false;
    *game = restored;
    return true;
}

static void normalize_migrated_member(chum_crew_member *member)
{
    chum_derived_stats derived;
    int converted_advancement;
    int physical_damage;
    if (!member || !game_derive_stats(member, &derived)) return;
    physical_damage = maximum_int(0, member->max_hp - member->hp);
    member->max_hp = derived.physical_max;
    member->hp = maximum_int(
        0, member->max_hp - minimum_int(member->max_hp, physical_damage));
    member->max_stun = derived.stun_max;
    member->stun = 0;
    member->armor = member->attributes[CHUM_ATTRIBUTE_GRIT] / 2;
    converted_advancement = (member->xp / 40) * 4;
    member->xp %= 40;
    member->advancement = minimum_int(
        CHUM_ADVANCEMENT_MAX,
        member->advancement + converted_advancement);
    member->owned_equipment_mask |=
        equipment_bit(member->weapon_id) |
        equipment_bit(member->armor_id) |
        equipment_bit(member->cyberware_id);
    member->runner_state =
        member->hp > 0 ? CHUM_RUNNER_ACTIVE :
                         CHUM_RUNNER_INCAPACITATED;
    member->recovery_runs = 0;
}

static void normalize_migrated_economy(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        game->stash_ammo[index] = game_content_ammo(index)->bundle;
    game->stash_equipment_mask = 0u;
    game->economy_owner = game->active_crew;
    game->economy_section = CHUM_INVENTORY_ITEMS;
    game->economy_cursor = 0;
    game->vendor_id = -1;
    game->service_cursor = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        (void)memset(member->inventory, 0, sizeof member->inventory);
        (void)memset(member->ammo, 0, sizeof member->ammo);
        (void)memset(member->weapon_ammo, 0, sizeof member->weapon_ammo);
        member->deck_condition = 100;
        if (weapon && weapon->slot == CHUM_SLOT_WEAPON) {
            member->weapon_ammo[member->weapon_id] = weapon->magazine;
            member->ammo[weapon->ammo_id] =
                game_content_ammo(weapon->ammo_id)->bundle;
        }
    }
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        game->enemies[index].magazine = index < game->enemy_count ? 3 : 0;
        game->enemies[index].reserve_ammo = index < game->enemy_count ? 6 : 0;
    }
}

static void normalize_migrated_contracts(game_state *game)
{
    int index;
    if (!game) return;
    game->contact_mask |=
        (UINT32_C(1) << 0) |
        (UINT32_C(1) << 8) |
        (UINT32_C(1) << 9) |
        (UINT32_C(1) << 10);
    game->map_mask |= UINT32_C(1);
    for (index = 0; index <= game->area_id; ++index)
        game->map_mask |= UINT32_C(1) << (unsigned int)index;
    game->campaign_hour = game->mission_stage * 4;
    game->terminal_section = CHUM_TERMINAL_ACTIVE;
    game->terminal_cursor = 0;
    for (index = 0; index < CHUM_DIALOGUE_COUNT; ++index) {
        const chum_clue *clue = game_content_clue(index);
        int area;
        if ((game->dialogue_flags &
             (UINT32_C(1) << (unsigned int)index)) == 0u || !clue)
            continue;
        game->clue_mask |= UINT32_C(1) << (unsigned int)index;
        game->contact_mask |=
            UINT32_C(1) << (unsigned int)clue->contact_id;
        game->contact_reputation[index] =
            (game->consequence_flags &
             (UINT32_C(1) << (unsigned int)index)) != 0u ? -1 : 1;
        for (area = 0; area <= clue->unlock_area; ++area)
            game->map_mask |= UINT32_C(1) << (unsigned int)area;
    }
    for (index = 0; index < CHUM_MISSION_COUNT; ++index) {
        const chum_mission *mission = game_content_mission(index);
        if ((game->mission_flags &
             (UINT32_C(1) << (unsigned int)index)) == 0u || !mission)
            continue;
        game->key_item_mask |= UINT32_C(1) << (unsigned int)index;
        game->faction_reputation[mission->faction_id] =
            minimum_int(
                10, game->faction_reputation[mission->faction_id] + 2);
    }
    if (game->mission_id >= 0 &&
        game->mission_id < CHUM_MISSION_COUNT &&
        game_contract_begin_story(game, game->mission_id)) {
        uint32_t completed = 0u;
        if (game->mission_phase >= 2) completed |= CHUM_OBJECTIVE_ARRIVE;
        if (game->mission_phase >= 3)
            completed |= CHUM_OBJECTIVE_COMBAT |
                         CHUM_OBJECTIVE_PACKAGE |
                         CHUM_OBJECTIVE_PROTECT;
        if (game->mission_phase >= 4)
            completed |= CHUM_OBJECTIVE_MATRIX;
        game->story_contract.completed_mask =
            completed & game->story_contract.objective_mask;
    }
}

static void normalize_migrated_infiltration(game_state *game)
{
    int index;
    if (!game) return;
    game->facility_area = -1;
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
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        const chum_enemy_archetype *archetype =
            game_content_enemy(game->enemies[index].archetype);
        game->enemies[index].morale =
            index < game->enemy_count && archetype ?
            archetype->morale : 0;
        game->enemies[index].surrendered = 0;
    }
}

static void normalize_migrated_specials(game_state *game)
{
    int index;
    if (!game) return;
    game->service_option = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_equipment *cyber =
            game_content_equipment(member->cyberware_id);
        uint64_t cyber_bit = equipment_bit(member->cyberware_id);
        member->owned_equipment_mask |=
            equipment_bit(CHUM_UNAUGMENTED_EQUIPMENT);
        member->installed_cyberware_mask = 0u;
        member->integrated_cyberware_mask = 0u;
        if (cyber && cyber->slot == CHUM_SLOT_CYBERWARE &&
            cyber->capacity_cost > 0) {
            member->installed_cyberware_mask = cyber_bit;
            member->integrated_cyberware_mask = cyber_bit;
        } else {
            member->cyberware_id = CHUM_UNAUGMENTED_EQUIPMENT;
        }
        member->known_spell_mask =
            member->skills[CHUM_SKILL_MAGIC] >= 5 ?
            spell_bit(0) | spell_bit(4) : 0u;
        member->active_spell =
            member->known_spell_mask != 0u ? 0 : -1;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        sync_member_derived(member, false);
    }
}

static void normalize_migrated_matrix(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_cyberdeck *deck;
        member->deck_id =
            member->skills[CHUM_SKILL_MATRIX] >= 7 ? 2 :
            (member->skills[CHUM_SKILL_MATRIX] >= 5 ? 1 : 0);
        if (member->deck_id == 2)
            member->active_program_mask =
                program_bit(CHUM_PROGRAM_SPOOF) |
                program_bit(CHUM_PROGRAM_SLEAZE) |
                program_bit(CHUM_PROGRAM_SPIKE) |
                program_bit(CHUM_PROGRAM_AEGIS) |
                program_bit(CHUM_PROGRAM_PROBE);
        else if (member->deck_id == 1)
            member->active_program_mask =
                program_bit(CHUM_PROGRAM_SPOOF) |
                program_bit(CHUM_PROGRAM_SLEAZE) |
                program_bit(CHUM_PROGRAM_AEGIS) |
                program_bit(CHUM_PROGRAM_PROBE);
        else
            member->active_program_mask =
                program_bit(CHUM_PROGRAM_SPOOF) |
                program_bit(CHUM_PROGRAM_AEGIS) |
                program_bit(CHUM_PROGRAM_PROBE);
        member->program_library_mask = member->active_program_mask;
        if (member->deck_id == 2)
            member->program_library_mask =
                (UINT32_C(1) << CHUM_PROGRAM_COUNT) - UINT32_C(1);
        else if (member->deck_id == 1)
            member->program_library_mask |=
                program_bit(CHUM_PROGRAM_SIPHON);
        member->matrix_file_mask = 0u;
        (void)memset(member->program_cooldown, 0,
                     sizeof member->program_cooldown);
        deck = game_content_cyberdeck(member->deck_id);
        if (deck)
            member->deck_condition =
                clamp_int(member->deck_condition, 0, deck->max_condition);
    }
    game->matrix_ice_id = game->matrix_ice_hp > 0 ? CHUM_ICE_ATTACK : -1;
    game->matrix_blocked = 0;
    game->matrix_system_id = 0;
    game->matrix_objective_id = 0;
    game->matrix_procedural = 0;
    game->matrix_owner = 0;
    game->matrix_tier = 0;
    game->matrix_alert_posture = CHUM_ALERT_UNAWARE;
    game->matrix_system_seed = 0u;
    game->matrix_mapped_low = 0u;
    game->matrix_mapped_high = 0u;
    game->matrix_persona = 0;
    game->matrix_persona_max = 0;
    game->matrix_shield = 0;
    game->matrix_trace_consequence = 0;
    matrix_update_trace_stage(game);
    if (game->mode == GAME_MODE_MATRIX) {
        const chum_mission *mission =
            game_content_mission(game->mission_id);
        const chum_matrix_system *system;
        const chum_cyberdeck *deck;
        if (game->matrix_operator < 0 ||
            game->matrix_operator >= CHUM_CREW_COUNT)
            return;
        deck = game_content_cyberdeck(
            game->crew[game->matrix_operator].deck_id);
        if (!deck) return;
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
        game->matrix_persona_max =
            40 + deck->processing * 8 + deck->upgrade_slots * 4;
        game->matrix_persona = game->matrix_persona_max;
        matrix_mark_node(game, game->matrix_x, game->matrix_y);
    }
}

static void normalize_migrated_dialogue_choices(game_state *game)
{
    int index;
    if (!game) return;
    game->dialogue_cursor = 0;
    game->dialogue_choice_history = 0u;
    for (index = 0; index < CHUM_DIALOGUE_COUNT; ++index) {
        const chum_dialogue *dialogue = game_content_dialogue(index);
        int choice_index;
        if ((game->dialogue_flags &
             (UINT32_C(1) << (unsigned int)index)) == 0u ||
            !dialogue || dialogue->choice_count == 0u)
            continue;
        choice_index =
            (game->consequence_flags &
             (UINT32_C(1) << (unsigned int)index)) != 0u ? 1 : 0;
        if ((size_t)choice_index >= dialogue->choice_count)
            choice_index = 0;
        record_dialogue_choice(game, index, choice_index);
    }
}

static bool decode_production(game_state *game, const uint8_t *payload,
                              size_t payload_size, uint32_t version,
                              bool has_cinematics,
                              bool has_interlude_state,
                              bool has_character_state,
                              bool has_economy_state,
                              bool has_contract_state,
                              bool has_infiltration_state,
                              bool has_special_state,
                              bool has_matrix_state,
                              bool has_dialogue_choice_state,
                              bool has_equipment_breadth,
                              bool has_recruitable_roster)
{
    game_state restored;
    size_t wire_size =
        has_special_state ? GAME_SAVE_BYTES :
        (has_infiltration_state ? GAME_V9_BYTES :
         (has_contract_state ? GAME_V8_BYTES :
        (has_economy_state ? GAME_V7_BYTES :
         (has_character_state ? GAME_V6_BYTES : GAME_V5_BYTES))));
    int equipment_count =
        has_special_state ?
        GAME_V13_EQUIPMENT_COUNT : GAME_V9_EQUIPMENT_COUNT;
    size_t equipment_extension =
        (size_t)(equipment_count - GAME_V9_EQUIPMENT_COUNT) *
        CHUM_CREW_COUNT * 4u;
    int contact_count =
        version >= GAME_V13_VERSION ?
        GAME_V13_CONTACT_COUNT : GAME_V12_CONTACT_COUNT;
    size_t contact_extension =
        (size_t)(contact_count - GAME_V12_CONTACT_COUNT) * 4u;
    size_t offset = 8u;
    int mode;
    int index;
    uint32_t unused;
    if (!game || !payload) return false;
    if (payload_size != wire_size ||
        get_u32(payload) != GAME_SAVE_MAGIC ||
        get_u32(payload + 4u) != version)
        return false;
    game_init(&restored);
#define READ_STATE_INT(field) read_int(payload, payload_size, &offset, &restored.field)
    if (!READ_STATE_INT(player_x) || !READ_STATE_INT(player_y) ||
        !READ_STATE_INT(credits) || !READ_STATE_INT(reputation) ||
        !READ_STATE_INT(mission_stage) ||
        !read_u32(payload, payload_size, &offset, &restored.contact_mask) ||
        !read_u32(payload, payload_size, &offset, &restored.steps) ||
        !read_u32(payload, payload_size, &offset, &restored.tick) ||
        !read_u32(payload, payload_size, &offset, &restored.rng) ||
        !read_int(payload, payload_size, &offset, &mode) ||
        !READ_STATE_INT(area_id) || !READ_STATE_INT(mission_id) ||
        !READ_STATE_INT(mission_phase) ||
        !read_u32(payload, payload_size, &offset, &restored.mission_flags) ||
        !read_u32(payload, payload_size, &offset, &restored.dialogue_flags) ||
        !read_u32(payload, payload_size, &offset, &restored.consequence_flags) ||
        !READ_STATE_INT(dialogue_id))
        return false;
    restored.mode = (game_mode)mode;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        if (!read_int(payload, payload_size, &offset,
                      &restored.inventory[index])) return false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &restored.crew[index];
        int status;
        if (!read_int(payload, payload_size, &offset, &member->hp) ||
            !read_int(payload, payload_size, &offset, &member->max_hp) ||
            !read_int(payload, payload_size, &offset, &member->edge) ||
            !read_int(payload, payload_size, &offset, &member->max_edge) ||
            !read_int(payload, payload_size, &offset, &member->armor) ||
            !read_int(payload, payload_size, &offset, &member->cyberware) ||
            !read_int(payload, payload_size, &offset, &member->loyalty) ||
            !read_int(payload, payload_size, &offset, &member->xp) ||
            !read_int(payload, payload_size, &offset, &member->weapon_id) ||
            !read_int(payload, payload_size, &offset, &member->armor_id) ||
            !read_int(payload, payload_size, &offset, &member->cyberware_id) ||
            !read_int(payload, payload_size, &offset, &status) ||
            !read_int(payload, payload_size, &offset, &member->battle_x) ||
            !read_int(payload, payload_size, &offset, &member->battle_y) ||
            !read_int(payload, payload_size, &offset, &member->overwatch))
            return false;
        member->status = (chum_status)status;
    }
    if (!READ_STATE_INT(active_crew) || !READ_STATE_INT(action_points) ||
        !READ_STATE_INT(target_enemy) || !READ_STATE_INT(enemy_count))
        return false;
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        chum_enemy *enemy = &restored.enemies[index];
        int status;
        if (!read_int(payload, payload_size, &offset, &enemy->archetype) ||
            !read_int(payload, payload_size, &offset, &enemy->hp) ||
            !read_int(payload, payload_size, &offset, &enemy->max_hp) ||
            !read_int(payload, payload_size, &offset, &enemy->armor) ||
            !read_int(payload, payload_size, &offset, &status) ||
            !read_int(payload, payload_size, &offset, &enemy->x) ||
            !read_int(payload, payload_size, &offset, &enemy->y) ||
            !read_int(payload, payload_size, &offset, &enemy->alert))
            return false;
        enemy->status = (chum_status)status;
    }
    if (!READ_STATE_INT(trace) || !READ_STATE_INT(combat_round) ||
        !READ_STATE_INT(cover) || !READ_STATE_INT(enemy_disabled_turns) ||
        !READ_STATE_INT(flash_ticks) || !READ_STATE_INT(matrix_x) ||
        !READ_STATE_INT(matrix_y) || !READ_STATE_INT(matrix_ice_hp) ||
        !READ_STATE_INT(matrix_progress) || !READ_STATE_INT(matrix_ap) ||
        !read_int(payload, payload_size, &offset, &mode))
        return false;
    restored.matrix_program = (chum_program)mode;
    if (!read_int(payload, payload_size, &offset, &mode) ||
        !READ_STATE_INT(extraction_ready))
        return false;
    restored.matrix_return_mode = (game_mode)mode;
    if (offset != GAME_V3_STATE_BYTES) return false;
    if (has_cinematics) {
        if (!READ_STATE_INT(cinematic_id) ||
            !READ_STATE_INT(cinematic_page) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(cinematic_journal_cursor) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.cinematic_elapsed_ticks) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.cinematic_seen_mask) ||
            !READ_STATE_INT(cinematic_reduced_motion))
            return false;
        restored.cinematic_return_mode = (game_mode)mode;
        if (offset != GAME_V4_STATE_BYTES) return false;
    }
    if (has_interlude_state) {
        if (!READ_STATE_INT(interlude_id) ||
            !READ_STATE_INT(interlude_page) ||
            !READ_STATE_INT(standard_aim_actor) ||
            !READ_STATE_INT(standard_aim_target) ||
            offset != GAME_V5_STATE_BYTES)
            return false;
    }
    if (has_character_state) {
        if (!READ_STATE_INT(starter_archetype) ||
            !READ_STATE_INT(onboarding_page) ||
            !READ_STATE_INT(tutorial_complete) ||
            !READ_STATE_INT(character_crew) ||
            !READ_STATE_INT(character_section) ||
            !READ_STATE_INT(character_cursor) ||
            !READ_STATE_INT(matrix_operator))
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            int value;
            int runner_state;
            if (!read_int(payload, payload_size, &offset, &member->stun) ||
                !read_int(payload, payload_size, &offset,
                          &member->max_stun) ||
                !read_int(payload, payload_size, &offset,
                          &member->advancement))
                return false;
            for (value = 0; value < CHUM_ATTRIBUTE_COUNT; ++value)
                if (!read_int(payload, payload_size, &offset,
                              &member->attributes[value]))
                    return false;
            for (value = 0; value < CHUM_SKILL_COUNT; ++value)
                if (!read_int(payload, payload_size, &offset,
                              &member->skills[value]))
                    return false;
            if (!read_mask_low(
                    payload, payload_size, &offset,
                    &member->owned_equipment_mask) ||
                !read_int(payload, payload_size, &offset,
                          &member->availability) ||
                !read_int(payload, payload_size, &offset, &member->fee) ||
                !read_int(payload, payload_size, &offset,
                          &member->recovery_runs) ||
                !read_int(payload, payload_size, &offset, &runner_state))
                return false;
            member->runner_state = (chum_runner_state)runner_state;
        }
        if (offset != GAME_V6_STATE_BYTES) return false;
    } else {
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            normalize_migrated_member(&restored.crew[index]);
    }
    if (has_economy_state) {
        for (index = 0; index < CHUM_AMMO_COUNT; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.stash_ammo[index]))
                return false;
        if (!read_mask_low(
                payload, payload_size, &offset,
                &restored.stash_equipment_mask) ||
            !READ_STATE_INT(economy_owner) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(economy_cursor) ||
            !READ_STATE_INT(vendor_id) ||
            !READ_STATE_INT(service_cursor))
            return false;
        restored.economy_section = (chum_inventory_section)mode;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            int record;
            for (record = 0; record < CHUM_ITEM_COUNT; ++record)
                if (!read_int(payload, payload_size, &offset,
                              &member->inventory[record]))
                    return false;
            for (record = 0; record < CHUM_AMMO_COUNT; ++record)
                if (!read_int(payload, payload_size, &offset,
                              &member->ammo[record]))
                    return false;
            for (record = 0; record < equipment_count; ++record)
                if (!read_int(payload, payload_size, &offset,
                              &member->weapon_ammo[record]))
                    return false;
            if (!read_int(payload, payload_size, &offset,
                          &member->deck_condition))
                return false;
        }
        for (index = 0; index < CHUM_ENEMY_MAX; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.enemies[index].magazine) ||
                !read_int(payload, payload_size, &offset,
                          &restored.enemies[index].reserve_ammo))
                return false;
        if (offset != GAME_V7_STATE_BYTES + equipment_extension)
            return false;
    } else {
        normalize_migrated_economy(&restored);
    }
    if (has_contract_state) {
        if (!READ_STATE_INT(campaign_hour) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.clue_mask) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.map_mask) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.key_item_mask))
            return false;
        for (index = 0; index < CHUM_FACTION_COUNT; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.faction_reputation[index]))
                return false;
        for (index = 0; index < contact_count; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.contact_reputation[index]))
                return false;
        if (!read_contract(payload, payload_size, &offset,
                           &restored.story_contract) ||
            !read_contract(payload, payload_size, &offset,
                           &restored.generated_contract))
            return false;
        for (index = 0; index < CHUM_CONTRACT_HISTORY_COUNT; ++index)
            if (!read_contract(payload, payload_size, &offset,
                               &restored.contract_history[index]))
                return false;
        if (!READ_STATE_INT(contract_history_count) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.contract_serial) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(terminal_cursor))
            return false;
        restored.terminal_section = (chum_terminal_section)mode;
        if (offset != GAME_V8_STATE_BYTES + equipment_extension +
                      contact_extension)
            return false;
    } else {
        normalize_migrated_contracts(&restored);
    }
    if (has_infiltration_state) {
        for (index = 0; index < CHUM_ENEMY_MAX; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.enemies[index].morale) ||
                !read_int(payload, payload_size, &offset,
                          &restored.enemies[index].surrendered))
                return false;
        if (!READ_STATE_INT(facility_area) ||
            !read_int(payload, payload_size, &offset, &mode))
            return false;
        restored.facility_alert = (chum_alert_level)mode;
        if (!READ_STATE_INT(facility_awareness) ||
            !READ_STATE_INT(facility_noise) ||
            !READ_STATE_INT(stealth_mode) ||
            !READ_STATE_INT(sensors_disabled) ||
            !READ_STATE_INT(facility_clearance) ||
            !READ_STATE_INT(facility_door_open) ||
            !READ_STATE_INT(facility_objective_secured) ||
            !read_int(payload, payload_size, &offset, &mode))
            return false;
        restored.facility_route = (chum_facility_route)mode;
        if (!read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(reinforcement_timer) ||
            !READ_STATE_INT(reinforcement_waves) ||
            !READ_STATE_INT(escape_pressure) ||
            !READ_STATE_INT(captured_hostiles))
            return false;
        restored.encounter_origin = (chum_encounter_origin)mode;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            if (!read_int(payload, payload_size, &offset, &mode))
                return false;
            restored.crew_posture[index] =
                (chum_runner_posture)mode;
        }
        if (offset != GAME_V9_STATE_BYTES + equipment_extension +
                      contact_extension)
            return false;
    } else {
        normalize_migrated_infiltration(&restored);
    }
    if (has_special_state) {
        if (!READ_STATE_INT(service_option))
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            if (!read_mask_low(
                    payload, payload_size, &offset,
                    &member->installed_cyberware_mask) ||
                !read_mask_low(
                    payload, payload_size, &offset,
                    &member->integrated_cyberware_mask) ||
                !read_u32(payload, payload_size, &offset,
                          &member->known_spell_mask) ||
                !read_int(payload, payload_size, &offset,
                          &member->active_spell) ||
                !read_int(payload, payload_size, &offset,
                          &member->sustained_spell) ||
                !read_int(payload, payload_size, &offset,
                          &member->magic_barrier))
                return false;
        }
        if (offset != GAME_V10_STATE_BYTES + contact_extension)
            return false;
    } else {
        normalize_migrated_specials(&restored);
    }
    if (has_matrix_state) {
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            int program_id;
            if (!read_int(payload, payload_size, &offset,
                          &member->deck_id) ||
                !read_u32(payload, payload_size, &offset,
                          &member->program_library_mask) ||
                !read_u32(payload, payload_size, &offset,
                          &member->active_program_mask) ||
                !read_u32(payload, payload_size, &offset,
                          &member->matrix_file_mask))
                return false;
            for (program_id = 0;
                 program_id < CHUM_PROGRAM_COUNT; ++program_id)
                if (!read_int(
                        payload, payload_size, &offset,
                        &member->program_cooldown[program_id]))
                    return false;
        }
        if (!READ_STATE_INT(matrix_persona) ||
            !READ_STATE_INT(matrix_persona_max) ||
            !READ_STATE_INT(matrix_shield) ||
            !READ_STATE_INT(matrix_ice_id) ||
            !READ_STATE_INT(matrix_blocked) ||
            !READ_STATE_INT(matrix_system_id) ||
            !READ_STATE_INT(matrix_objective_id) ||
            !READ_STATE_INT(matrix_procedural) ||
            !READ_STATE_INT(matrix_owner) ||
            !READ_STATE_INT(matrix_tier) ||
            !read_int(payload, payload_size, &offset, &mode))
            return false;
        restored.matrix_alert_posture = (chum_alert_level)mode;
        if (!read_u32(payload, payload_size, &offset,
                      &restored.matrix_system_seed) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.matrix_mapped_low) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.matrix_mapped_high) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(matrix_trace_consequence))
            return false;
        restored.matrix_trace_stage = (chum_matrix_trace_stage)mode;
        if (offset != GAME_V11_STATE_BYTES + contact_extension)
            return false;
    } else {
        normalize_migrated_matrix(&restored);
    }
    if (has_dialogue_choice_state) {
        if (!read_u32(payload, payload_size, &offset,
                      &restored.dialogue_choice_history) ||
            !READ_STATE_INT(dialogue_cursor) ||
            offset != GAME_V12_STATE_BYTES + contact_extension)
            return false;
    } else {
        normalize_migrated_dialogue_choices(&restored);
    }
    if (has_equipment_breadth) {
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            if (!read_mask_high(
                    payload, payload_size, &offset,
                    &restored.crew[index].owned_equipment_mask))
                return false;
        if (!read_mask_high(
                payload, payload_size, &offset,
                &restored.stash_equipment_mask))
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            int record;
            for (record = GAME_V13_EQUIPMENT_COUNT;
                 record < CHUM_EQUIPMENT_COUNT; ++record)
                if (!read_int(
                        payload, payload_size, &offset,
                        &restored.crew[index].weapon_ammo[record]))
                    return false;
        }
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            if (!read_mask_high(
                    payload, payload_size, &offset,
                    &restored.crew[index].installed_cyberware_mask) ||
                !read_mask_high(
                    payload, payload_size, &offset,
                    &restored.crew[index].integrated_cyberware_mask))
                return false;
        if (offset != GAME_V14_STATE_BYTES) return false;
    } else {
        uint64_t released_equipment_mask =
            (UINT64_C(1) << equipment_count) - UINT64_C(1);
        restored.stash_equipment_mask &= released_equipment_mask;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            int installed;
            restored.crew[index].owned_equipment_mask &=
                released_equipment_mask;
            restored.crew[index].installed_cyberware_mask &=
                released_equipment_mask;
            restored.crew[index].integrated_cyberware_mask &=
                released_equipment_mask;
            if ((restored.crew[index].installed_cyberware_mask &
                 equipment_bit(restored.crew[index].cyberware_id)) == 0u) {
                restored.crew[index].cyberware_id =
                    CHUM_UNAUGMENTED_EQUIPMENT;
                for (installed = 0;
                     installed < equipment_count; ++installed)
                    if ((restored.crew[index].installed_cyberware_mask &
                         equipment_bit(installed)) != 0u) {
                        restored.crew[index].cyberware_id = installed;
                        break;
                    }
            }
            sync_member_derived(&restored.crew[index], false);
        }
    }
    if (has_recruitable_roster) {
        uint8_t value;
        for (index = 1;
             index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
            if (!read_roster_member(
                    payload, payload_size, &offset, index,
                    &restored.runner_roster[index]))
                return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            if (!read_u8(payload, payload_size, &offset, &value))
                return false;
            restored.crew_runner_ids[index] = (int)value;
        }
        for (index = GAME_V13_CONTACT_COUNT;
             index < CHUM_CONTACT_COUNT; ++index) {
            if (!read_u8(payload, payload_size, &offset, &value))
                return false;
            restored.contact_reputation[index] = (int)(int8_t)value;
        }
        if (!read_u8(payload, payload_size, &offset, &value) ||
            value != 0u || offset != GAME_V15_STATE_BYTES)
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            int runner_id = restored.crew_runner_ids[index];
            if (runner_id >= 0 &&
                runner_id < CHUM_RECRUITABLE_RUNNER_COUNT)
                restored.runner_roster[runner_id] =
                    restored.crew[index];
        }
    } else {
        normalize_migrated_roster(&restored);
    }
    if (version >= GAME_SAVE_VERSION) {
        if (!read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(player_offset_x) ||
            !READ_STATE_INT(player_offset_y) ||
            offset != GAME_V16_STATE_BYTES)
            return false;
        restored.player_facing = (game_player_facing)mode;
    } else {
        snap_player_position(&restored);
    }
#undef READ_STATE_INT
    while (offset < wire_size) {
        if (!read_u32(payload, payload_size, &offset, &unused) || unused != 0u)
            return false;
    }
    restored.quit = false;
    set_message(
        &restored,
        version >= GAME_SAVE_VERSION ?
        "Version-16 continuous position and facing restored." :
        (version >= GAME_V15_VERSION ?
        "Version-15 recruitable roster and companion state restored." :
        (version >= GAME_V14_VERSION ?
        "Version-14 expanded equipment and loadout state restored." :
        (version >= GAME_V13_VERSION ?
        "Version-13 contact roles and reputation roster restored." :
        (has_dialogue_choice_state ?
        "Version-12 authored choices and campaign callbacks restored." :
        (has_matrix_state ?
        "Version-11 decks, programs, files, and Matrix state restored." :
        (has_special_state ?
        "Version-10 save migrated with prepared Matrix loadouts." :
        (has_infiltration_state ?
        "Version-9 infiltration, morale, alarms, and escape restored." :
        (has_contract_state ?
        "Version-8 contacts, contracts, reputation, and deadlines restored." :
        (has_economy_state ?
        "Version-7 inventory, ammunition, services, and campaign migrated." :
        (has_character_state ?
        "Version-6 campaign migrated with prepared magazines and stash." :
        (has_interlude_state ?
        "Version-5 campaign migrated with deterministic runner builds." :
        (has_cinematics ?
         "Version-4 campaign migrated with story transitions enabled." :
         "Version-3 campaign migrated with an empty cinematic journal.")))))))))))));
    if (!game_validate(&restored, NULL, 0u)) return false;
    *game = restored;
    return true;
}

static bool decode_v3(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V3_VERSION,
        false, false, false, false, false, false, false, false, false,
        false, false);
}

static bool decode_v4(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    int index;
        if (!decode_production(
            game, payload, payload_size, GAME_V4_VERSION,
            true, false, false, false, false, false, false, false, false,
            false, false))
        return false;
    if (game->mode == GAME_MODE_WORLD) {
        for (index = 0; index < CHUM_INTERLUDE_COUNT; ++index) {
            const chum_interlude *interlude = game_content_interlude(index);
            const chum_mission *mission;
            int completed_cinematic;
            if (!interlude) continue;
            mission = game_content_mission(
                interlude->trigger_after_mission);
            if (!mission) continue;
            completed_cinematic = mission->cinematic_id;
            if (game->mission_stage > interlude->trigger_after_mission &&
                (game->cinematic_seen_mask &
                 cinematic_bit(completed_cinematic)) != 0u &&
                (game->cinematic_seen_mask &
                 cinematic_bit(interlude->next_cinematic)) == 0u) {
                (void)start_interlude(game, index);
                break;
            }
        }
    }
    return game_validate(game, NULL, 0u);
}

static bool decode_v5(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V5_VERSION,
        true, true, false, false, false, false, false, false, false,
        false, false);
}

static bool decode_v6(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V6_VERSION,
        true, true, true, false, false, false, false, false, false,
        false, false);
}

static bool decode_v7(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V7_VERSION,
        true, true, true, true, false, false, false, false, false,
        false, false);
}

static bool decode_v8(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V8_VERSION,
        true, true, true, true, true, false, false, false, false,
        false, false);
}

static bool decode_v9(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V9_VERSION,
        true, true, true, true, true, true, false, false, false,
        false, false);
}

static bool decode_v10(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V10_VERSION,
        true, true, true, true, true, true, true, false, false,
        false, false);
}

static bool decode_v11(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V11_VERSION,
        true, true, true, true, true, true, true, true, false,
        false, false);
}

static bool decode_v12(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V12_VERSION,
        true, true, true, true, true, true, true, true, true,
        false, false);
}

static bool decode_v13(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V13_VERSION,
        true, true, true, true, true, true, true, true, true,
        false, false);
}

static bool decode_v14(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V14_VERSION,
        true, true, true, true, true, true, true, true, true,
        true, false);
}

static bool decode_v15(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V15_VERSION,
        true, true, true, true, true, true, true, true, true,
        true, true);
}

static bool decode_v16(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_SAVE_VERSION,
        true, true, true, true, true, true, true, true, true,
        true, true);
}

typedef struct save_decode_context {
    game_state *game;
    const uint8_t *payload;
    size_t payload_size;
} save_decode_context;

static bool finish_migration(kilixstate_reader *reader, bool decoded)
{
    return decoded &&
           kilixstate_skip(reader, kilixstate_reader_remaining(reader));
}

static bool migrate_v1(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_legacy(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v2(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v2(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v3(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v3(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v4(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v4(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v5(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v5(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v6(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v6(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v7(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v7(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v8(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v8(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v9(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v9(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v10(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v10(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v11(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v11(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v12(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v12(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v13(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v13(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v14(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v14(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v15(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v15(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v16(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v16(decode->game, decode->payload, decode->payload_size));
}

bool game_save_decode(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    static const kilixstate_migration migrations[] = {
        {UINT32_C(1), GAME_LEGACY_BYTES - 4u, false, migrate_v1},
        {UINT32_C(2), GAME_V2_BYTES - 4u, false, migrate_v2},
        {GAME_V3_VERSION, GAME_V5_BYTES - 4u, false, migrate_v3},
        {GAME_V4_VERSION, GAME_V5_BYTES - 4u, false, migrate_v4},
        {GAME_V5_VERSION, GAME_V5_BYTES - 4u, false, migrate_v5},
        {GAME_V6_VERSION, GAME_V6_BYTES - 4u, false, migrate_v6},
        {GAME_V7_VERSION, GAME_V7_BYTES - 4u, false, migrate_v7},
        {GAME_V8_VERSION, GAME_V8_BYTES - 4u, false, migrate_v8},
        {GAME_V9_VERSION, GAME_V9_BYTES - 4u, false, migrate_v9},
        {GAME_V10_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v10},
        {GAME_V11_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v11},
        {GAME_V12_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v12},
        {GAME_V13_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v13},
        {GAME_V14_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v14},
        {GAME_V15_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v15},
        {GAME_SAVE_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v16}
    };
    save_decode_context context = {game, payload, payload_size};
    if (!game || !payload || payload_size < 8u) return false;
    return kilixstate_migrate(
               payload + 4u, payload_size - 4u,
               migrations, sizeof migrations / sizeof migrations[0],
               &context, NULL) == KILIXSTATE_CODEC_OK;
}

kilixstate_result game_save_store(kilixstate_store *store,
                                  const game_state *game)
{
    uint8_t payload[GAME_SAVE_BYTES];
    size_t size = game_save_encode(game, payload);
    if (size != GAME_SAVE_BYTES) return KILIXSTATE_INVALID;
    return kilixstate_save(store, payload, size);
}

kilixstate_result game_load_store(kilixstate_store *store,
                                  game_state *game)
{
    uint8_t payload[GAME_SAVE_BYTES];
    size_t size = 0u;
    game_text_speed text_speed;
    game_battle_speed battle_speed;
    int reduced_flash;
    game_hold_action_mode hold_actions;
    game_tactical_assist tactical_assist;
    kilixstate_result result = kilixstate_load(store, payload,
                                               sizeof payload, &size);
    if (!game) return KILIXSTATE_INVALID;
    if (result != KILIXSTATE_OK) return result;
    text_speed = game->accessibility_text_speed;
    battle_speed = game->accessibility_battle_speed;
    reduced_flash = game->accessibility_reduced_flash;
    hold_actions = game->accessibility_hold_actions;
    tactical_assist = game->accessibility_tactical_assist;
    if (!game_save_decode(game, payload, size))
        return KILIXSTATE_CORRUPT;
    game->accessibility_text_speed = text_speed;
    game->accessibility_battle_speed = battle_speed;
    game->accessibility_reduced_flash = reduced_flash;
    game->accessibility_hold_actions = hold_actions;
    game->accessibility_tactical_assist = tactical_assist;
    game_accessibility_reset_text(game);
    return KILIXSTATE_OK;
}

static void create_v2_fixture(uint8_t payload[GAME_V2_BYTES])
{
    size_t offset = 0u;
    int index;
    game_state game;
    game_init(&game);
    (void)memset(payload, 0, GAME_V2_BYTES);
    write_u32(payload, &offset, GAME_SAVE_MAGIC);
    write_u32(payload, &offset, GAME_V2_VERSION);
    write_int(payload, &offset, 2); write_int(payload, &offset, 2);
    write_int(payload, &offset, 123); write_int(payload, &offset, 2);
    write_int(payload, &offset, 1); write_u32(payload, &offset, 1u);
    write_u32(payload, &offset, 42u); write_u32(payload, &offset, 77u);
    write_u32(payload, &offset, UINT32_C(0x12345678));
    write_int(payload, &offset, (int)GAME_MODE_WORLD);
    write_int(payload, &offset, 1); write_int(payload, &offset, 3);
    write_int(payload, &offset, 0); write_int(payload, &offset, 0);
    write_int(payload, &offset, 0); write_int(payload, &offset, 12);
    write_int(payload, &offset, 3); write_int(payload, &offset, 0);
    write_int(payload, &offset, 0); write_int(payload, &offset, 0);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game.crew[index];
        write_int(payload, &offset, member->hp);
        write_int(payload, &offset, member->max_hp);
        write_int(payload, &offset, member->edge);
        write_int(payload, &offset, member->max_edge);
        write_int(payload, &offset, member->armor);
        write_int(payload, &offset, member->cyberware);
    }
}

bool game_genre_selftest(char *error, size_t error_size)
{
    game_state game;
    game_state restored;
    uint8_t payload[GAME_SAVE_BYTES];
    uint8_t v13[GAME_SAVE_BYTES];
    uint8_t v11[GAME_SAVE_BYTES];
    uint8_t v10[GAME_SAVE_BYTES];
    uint8_t v6[GAME_V6_BYTES];
    uint8_t v5[GAME_V5_BYTES];
    uint8_t v4[GAME_V5_BYTES];
    uint8_t v3[GAME_V5_BYTES];
    uint8_t v2[GAME_V2_BYTES];
    uint8_t legacy[GAME_LEGACY_BYTES] = {0};
    chum_shot_preview shot;
    int loyalty;
    int old_x;
    int enemy_hp;
    int tick;
    if (!game_content_validate(error, error_size)) return false;

    {
        int archetype_index;
        int physical_maxima[CHUM_STARTER_ARCHETYPE_COUNT] = {0};
        for (archetype_index = 0;
             archetype_index < CHUM_STARTER_ARCHETYPE_COUNT;
             ++archetype_index) {
            const chum_starter_archetype *archetype;
            chum_derived_stats derived;
            int step;
            game_begin_new_game(&game);
            for (step = 0; step < archetype_index; ++step)
                if (game_new_game_select(&game, 1) == GAME_EVENT_NONE)
                    return fail_test(
                        error, error_size,
                        "starter archetype selection did not move");
            archetype =
                game_content_starter_archetype(archetype_index);
            if (!archetype ||
                game.starter_archetype != archetype_index ||
                game.crew[0].weapon_id != archetype->weapon_id ||
                !game_derive_stats(&game.crew[0], &derived) ||
                game_new_game_confirm(&game) == GAME_EVENT_NONE ||
                game_new_game_confirm(&game) == GAME_EVENT_NONE ||
                game.onboarding_page != 2)
                return fail_test(
                    error, error_size,
                    "starter archetype onboarding is incomplete");
            physical_maxima[archetype_index] = derived.physical_max;
            if (game_tutorial_attempt(
                    &game,
                    (chum_tutorial_route)((archetype_index + 1) %
                                          CHUM_STARTER_ARCHETYPE_COUNT)) ==
                    GAME_EVENT_CINEMATIC ||
                game.mode != GAME_MODE_NEW_GAME)
                return fail_test(
                    error, error_size,
                    "off-specialty tutorial route passed unexpectedly");
            if (game_tutorial_attempt(
                    &game, (chum_tutorial_route)archetype_index) !=
                    GAME_EVENT_CINEMATIC ||
                game.mode != GAME_MODE_CINEMATIC ||
                !game.tutorial_complete ||
                !game_validate(&game, NULL, 0u))
                return fail_test(
                    error, error_size,
                    "starter archetype did not pass its tutorial route");
        }
        if (physical_maxima[0] == physical_maxima[1] ||
            physical_maxima[0] == physical_maxima[2] ||
            physical_maxima[1] == physical_maxima[2])
            return fail_test(
                error, error_size,
                "starter archetypes do not produce distinct derived builds");
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "character sheet did not open");
    game.crew[1].runner_state = CHUM_RUNNER_RECOVERING;
    game.crew[1].recovery_runs = 1;
    if (game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game.character_crew != 1 || game.active_crew != 0 ||
        game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game.character_crew != 2 || game.active_crew != 2)
        return fail_test(
            error, error_size,
            "character sheet selected an unavailable field leader");
    game.crew[0].advancement = 30;
    {
        int old_max = game.crew[0].max_hp;
        int old_firearms = game.crew[0].skills[CHUM_SKILL_FIREARMS];
        if (game_buy_attribute(
                &game, 0, CHUM_ATTRIBUTE_POWER) != GAME_EVENT_REWARD ||
            game.crew[0].max_hp <= old_max ||
            game_skill_upgrade_cost(
                &game.crew[0], CHUM_SKILL_FIREARMS) != -1 ||
            game_buy_skill(
                &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_CONFIRM ||
            game.crew[0].skills[CHUM_SKILL_FIREARMS] != old_firearms ||
            game_buy_attribute(
                &game, 0, CHUM_ATTRIBUTE_REFLEX) != GAME_EVENT_REWARD ||
            game_buy_skill(
                &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_REWARD ||
            game.crew[0].skills[CHUM_SKILL_FIREARMS] != old_firearms + 1 ||
            !game_validate_build(&game.crew[0], NULL, 0u))
            return fail_test(
                error, error_size,
                "advancement costs, cap, or prerequisite behavior failed");
    }
    if (game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "character sheet did not close");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_GHOST_WIRE))
        return fail_test(error, error_size,
                         "Ghost Wire starter build did not apply");
    game.active_crew = 0;
    game.area_id = 1;
    game.player_x = 14;
    game.player_y = 7;
    old_x = game.crew[0].hp;
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.matrix_operator != 0) {
        return fail_test(error, error_size,
                         "active Matrix specialist was not selected");
    }
    game.matrix_ice_id = CHUM_ICE_BLACK;
    game.matrix_ice_hp =
        game_content_matrix_ice(CHUM_ICE_BLACK)->integrity;
    matrix_turn(&game);
    if (game.crew[0].stun <= 0 || game.crew[0].hp != old_x)
        return fail_test(error, error_size,
                         "Matrix feedback did not use the Stun track");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_begin_encounter(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "Ember Seer combat setup failed");
    game.active_crew = 0;
    if (game_tactical_action(&game, CHUM_ACTION_ROLE) == GAME_EVENT_NONE ||
        game.crew[0].stun != 3)
        return fail_test(error, error_size,
                         "magic channeling did not apply deterministic drain");

    game_init(&game);
    game.crew[0].hp = 20;
    game.crew[1].edge = 0;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) == GAME_EVENT_NONE ||
        game.credits != 55 || game.crew[0].hp <= 20 ||
        game.crew[1].edge != 1)
        return fail_test(error, error_size,
                         "safehouse recovery service failed");

    game_init(&game);
    for (tick = 0; tick < 8; ++tick) {
        int damage = game_standard_attack_raw_damage(
            &game, CHUM_ROLE_STREET_SAMURAI);
        if (damage < 15 || damage > 18)
            return fail_test(error, error_size,
                             "Predator standard-attack range drifted");
    }

    game_init(&game);
    if (game_cinematic_start(&game, 0) != GAME_EVENT_CINEMATIC ||
        game.mode != GAME_MODE_CINEMATIC || game.cinematic_id != 0 ||
        game.cinematic_page != 0)
        return fail_test(error, error_size,
                         "new-campaign cinematic did not start");
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.cinematic_page != 1 ||
        game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.cinematic_page != 2 ||
        game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD ||
        (game.cinematic_seen_mask & cinematic_bit(0)) == 0u)
        return fail_test(error, error_size,
                         "cinematic manual advance did not complete");
    if (game_open_journal(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_JOURNAL ||
        game_journal_replay(&game) != GAME_EVENT_CINEMATIC ||
        game.cinematic_return_mode != GAME_MODE_JOURNAL ||
        game_cinematic_toggle_reduced_motion(&game) == GAME_EVENT_NONE ||
        !game.cinematic_reduced_motion)
        return fail_test(error, error_size,
                         "cinematic journal replay or reduced motion failed");
    game.cinematic_page = 1;
    game.cinematic_elapsed_ticks = 17u;
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        restored.mode != GAME_MODE_CINEMATIC ||
        restored.cinematic_id != 0 || restored.cinematic_page != 1 ||
        restored.cinematic_elapsed_ticks != 17u ||
        !restored.cinematic_reduced_motion ||
        restored.cinematic_return_mode != GAME_MODE_JOURNAL)
        return fail_test(error, error_size,
                         "cinematic save-safe page state failed");
    if (game_cinematic_skip(&restored) == GAME_EVENT_NONE ||
        restored.mode != GAME_MODE_JOURNAL ||
        game_back(&restored) == GAME_EVENT_NONE ||
        restored.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "cinematic replay did not return through journal");

    game_init(&game);
    if (game_cinematic_start(&game, 1) != GAME_EVENT_CINEMATIC ||
        game_cinematic_set_skip_held(&game, true) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "cinematic hold-to-skip did not arm");
    for (tick = 0; tick < CHUM_CINEMATIC_SKIP_TICKS; ++tick)
        game_update(&game);
    if (game.mode != GAME_MODE_WORLD ||
        (game.cinematic_seen_mask & cinematic_bit(1)) == 0u)
        return fail_test(error, error_size,
                         "cinematic hold-to-skip did not complete");

    game_init(&game);
    game.area_id = 1; game.player_x = 5; game.player_y = 1;
    if (game_action(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD || game.dialogue_flags != 0u)
        return fail_test(error, error_size,
                         "out-of-sequence fixer was not gated");

    game_init(&game);
    game.player_x = 4; game.player_y = 1;
    if (game_action(&game) == GAME_EVENT_NONE || game.mode != GAME_MODE_DIALOGUE)
        return fail_test(error, error_size, "dialogue did not open");
    loyalty = game.crew[CHUM_ROLE_DECKER].loyalty;
    if (game_dialogue_choice(&game, true) == GAME_EVENT_NONE ||
        game.mission_id != 0 || game.mission_phase != 1 ||
        game.crew[CHUM_ROLE_DECKER].loyalty <= loyalty ||
        game_dialogue_recorded_choice(&game, 0) != 0 ||
        (game.clue_mask & UINT32_C(1)) == 0u ||
        (game.contact_mask & (UINT32_C(1) << 1)) == 0u ||
        (game.map_mask & (UINT32_C(1) << 2)) == 0u ||
        game.story_contract.state != CHUM_CONTRACT_ACTIVE)
        return fail_test(error, error_size, "loyalty/mission choice failed");
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        (restored.clue_mask & UINT32_C(1)) == 0u ||
        (restored.contact_mask & (UINT32_C(1) << 1)) == 0u ||
        (restored.map_mask & (UINT32_C(1) << 2)) == 0u ||
        game_dialogue_recorded_choice(&restored, 0) != 0 ||
        !game_contact_available(&restored, 1))
        return fail_test(
            error, error_size,
            "dialogue contact, destination, or run source did not persist");
    if (game_equip(&game, 0, CHUM_SLOT_WEAPON, 2))
        return fail_test(error, error_size,
                         "runner equipped gear owned by another member");
    game.crew[0].owned_equipment_mask |= equipment_bit(2);
    game.crew[0].weapon_ammo[2] =
        game_content_equipment(2)->magazine;
    game.crew[0].ammo[game_content_equipment(2)->ammo_id] =
        game_content_ammo(game_content_equipment(2)->ammo_id)->bundle;
    if (!game_equip(&game, 0, CHUM_SLOT_WEAPON, 2) ||
        game.crew[0].weapon_id != 2 ||
        game_equip(&game, 0, CHUM_SLOT_ARMOR, 2))
        return fail_test(error, error_size, "loadout validation failed");

    game.mission_phase = 2;
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size, "encounter did not start");
    old_x = game.crew[game.active_crew].battle_x;
    if (game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game.crew[game.active_crew].battle_x != old_x + 1 ||
        game.action_points != 2)
        return fail_test(error, error_size, "spatial AP movement failed");
    game.enemies[game.target_enemy].x = 5;
    game.enemies[game.target_enemy].y = 1;
    enemy_hp = game.enemies[game.target_enemy].hp;
    if (game_tactical_action(&game, CHUM_ACTION_AIM) == GAME_EVENT_NONE ||
        game.enemies[game.target_enemy].hp != enemy_hp ||
        game.standard_aim_actor != game.active_crew ||
        game.standard_aim_target != game.target_enemy ||
        game.action_points != 2 ||
        !game_standard_attack_preview(
            &game, game.active_crew, game.target_enemy, &shot) ||
        !shot.can_fire || shot.hit_chance <= 0 ||
        shot.damage_min > shot.damage_max)
        return fail_test(error, error_size, "ranged aim did not lock");
    old_x = game.crew[game.active_crew].battle_x;
    if (game_move(&game, 1, 0) != GAME_EVENT_NONE ||
        game.crew[game.active_crew].battle_x != old_x ||
        game.action_points != 2 ||
        game.standard_aim_actor != game.active_crew)
        return fail_test(error, error_size,
                         "aim mode allowed accidental tactical movement");
    game.rng = UINT32_C(1);
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) == GAME_EVENT_NONE ||
        game.enemies[game.target_enemy].hp >= enemy_hp ||
        game.standard_attack_ticks != 12 ||
        game.standard_attack_actor != game.active_crew)
        return fail_test(error, error_size, "ranged/LOS attack failed");
    game_update(&game);
    if (game.standard_attack_ticks != 11)
        return fail_test(error, error_size,
                         "standard-attack pose did not advance");
    if (game_tactical_action(&game, CHUM_ACTION_TARGET) == GAME_EVENT_NONE ||
        game.target_enemy != 1)
        return fail_test(error, error_size, "target cycling failed");
    if (game_tactical_action(&game, CHUM_ACTION_AIM) == GAME_EVENT_NONE ||
        game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_ENCOUNTER ||
        game.standard_aim_actor != -1)
        return fail_test(error, error_size,
                         "Escape did not cancel targeting before withdrawal");

    game_init(&game);
    (void)game_begin_encounter(&game);
    game.active_crew = CHUM_ROLE_DECKER;
    enemy_hp = game.enemies[0].hp;
    if (game_tactical_action(&game, CHUM_ACTION_ROLE) == GAME_EVENT_NONE ||
        game.trace == 0 || game.enemy_disabled_turns != 1 ||
        game.enemies[0].status != CHUM_STATUS_JAMMED ||
        game.enemies[0].hp >= enemy_hp)
        return fail_test(error, error_size, "physical/matrix coordination failed");

    game_init(&game);
    (void)game_begin_encounter(&game);
    if (game_tactical_action(&game, CHUM_ACTION_OVERWATCH) == GAME_EVENT_NONE ||
        game.crew[0].overwatch != 1 || game.action_points != 1)
        return fail_test(error, error_size, "overwatch failed");
    game.crew[0].hp -= 20;
    if (game_tactical_action(&game, CHUM_ACTION_ITEM) == GAME_EVENT_NONE ||
        game.inventory[0] != 1)
        return fail_test(error, error_size, "inventory use failed");

    game_init(&game);
    game.mission_id = 0;
    (void)game_begin_encounter(&game);
    game.crew_posture[1] = CHUM_POSTURE_HOLD;
    game.crew_posture[2] = CHUM_POSTURE_HOLD;
    game.enemy_count = 1;
    game.enemies[0].archetype = 0;
    game.enemies[0].morale = game_content_enemy(0)->morale;
    game.enemies[0].x = 4;
    game.enemies[0].y = 6;
    game.crew[0].battle_x = 4;
    game.crew[0].battle_y = 2;
    old_x = game.enemies[0].x;
    move_enemy_toward(&game, 0, 0);
    if (game.enemies[0].x == old_x && game.enemies[0].y == 6)
        return fail_test(error, error_size,
                         "hostile pathfinding stalled behind cover");
    game.enemies[0].x = 4;
    game.enemies[0].y = 2;
    game.crew[0].battle_x = 1;
    game.crew[0].battle_y = 1;
    game.enemies[0].status = CHUM_STATUS_SUPPRESSED;
    enemy_hp = game.crew[0].hp;
    enemy_turn(&game);
    if (game.crew[0].hp != enemy_hp ||
        game.enemies[0].status != CHUM_STATUS_CLEAR)
        return fail_test(error, error_size,
                         "suppression did not cancel the hostile action");
    game.enemies[0].status = CHUM_STATUS_CLEAR;
    enemy_turn(&game);
    if (game.enemy_attack_ticks != CHUM_ENEMY_ATTACK_TICKS ||
        game.enemy_attack_actor != 0 ||
        game.enemy_attack_target < 0 ||
        game.enemy_attack_target >= CHUM_CREW_COUNT ||
        game.enemy_attack_damage < 1)
        return fail_test(error, error_size,
                         "hostile damage did not expose its attack pose");
    if (!game_validate(&game, NULL, 0u))
        return fail_test(error, error_size,
                         "hostile attack presentation invalidated combat");
    (void)game_standard_attack_aim(&game, game.active_crew,
                                   game.target_enemy);
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.standard_aim_actor != -1 || game.enemy_attack_ticks != 0 ||
        !game_validate(&game, NULL, 0u) ||
        game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_ENCOUNTER)
        return fail_test(error, error_size,
                         "combat-linked matrix entry retained attack poses");

    game_init(&game);
    game.mission_id = 0;
    game.mission_phase = 2;
    (void)game_begin_encounter(&game);
    if (game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD || game.mission_phase != 1)
        return fail_test(error, error_size,
                         "withdrawal left the contract encounter unrestartable");
    game.mission_phase = 2;
    restore_crew_after_failure(&game);
    if (game.mission_phase != 1)
        return fail_test(error, error_size,
                         "crew wipe left the contract encounter unrestartable");

    game_init(&game);
    (void)game_begin_encounter(&game);
    game.crew[CHUM_ROLE_DECKER].hp = 0;
    finish_encounter(&game);
    if (game.crew[CHUM_ROLE_DECKER].hp !=
            game.crew[CHUM_ROLE_DECKER].max_hp / 4 ||
        game.crew[CHUM_ROLE_DECKER].runner_state !=
            CHUM_RUNNER_RECOVERING ||
        game.crew[CHUM_ROLE_DECKER].recovery_runs != 1)
        return fail_test(error, error_size,
                         "victory did not stabilize a downed decker");

    game_init(&game);
    game.area_id = 1; game.player_x = 14; game.player_y = 7;
    game.map_mask |= UINT32_C(1) << 1;
    game.mission_id = 1; game.mission_phase = 3;
    (void)game_contract_begin_story(&game, game.mission_id);
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX)
        return fail_test(error, error_size, "matrix entry failed");
    if (!complete_matrix_objective_script(&game) ||
        game.mission_phase != 4 || !game.extraction_ready)
        return fail_test(error, error_size, "matrix objective failed");

    game.stash_ammo[2] = 17;
    game.crew[1].ammo[1] = 19;
    game.crew[1].deck_condition = 77;
    game.crew[1].owned_equipment_mask |=
        equipment_bit(12) | equipment_bit(32) | equipment_bit(50);
    game.crew[1].weapon_ammo[12] = 5;
    game.crew[1].installed_cyberware_mask |= equipment_bit(50);
    game.crew[1].integrated_cyberware_mask |= equipment_bit(50);
    game.crew[1].cyberware_id = 50;
    game.stash_equipment_mask |= equipment_bit(38);
    sync_member_derived(&game.crew[1], false);
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        restored.mission_phase != game.mission_phase ||
        restored.inventory[0] != game.inventory[0] ||
        restored.stash_ammo[2] != 17 ||
        restored.crew[1].ammo[1] != 19 ||
        restored.crew[1].deck_condition != 77 ||
        restored.crew[1].deck_id != game.crew[1].deck_id ||
        restored.crew[1].program_library_mask !=
            game.crew[1].program_library_mask ||
        restored.matrix_system_id != game.matrix_system_id ||
        restored.crew[1].owned_equipment_mask !=
            game.crew[1].owned_equipment_mask ||
        restored.crew[1].weapon_ammo[12] != 5 ||
        restored.crew[1].installed_cyberware_mask !=
            game.crew[1].installed_cyberware_mask ||
        restored.crew[1].integrated_cyberware_mask !=
            game.crew[1].integrated_cyberware_mask ||
        restored.stash_equipment_mask != game.stash_equipment_mask)
        return fail_test(error, error_size, "v16 save round-trip failed");
    (void)memcpy(v13, payload, sizeof v13);
    put_u32(v13 + 4u, GAME_V13_VERSION);
    (void)memset(v13 + GAME_V13_STATE_BYTES, 0,
                 GAME_SAVE_BYTES - GAME_V13_STATE_BYTES);
    if (!game_save_decode(&restored, v13, sizeof v13) ||
        (restored.crew[1].owned_equipment_mask &
         ~((UINT64_C(1) << GAME_V13_EQUIPMENT_COUNT) -
           UINT64_C(1))) != 0u ||
        restored.crew[1].weapon_ammo[12] != 0 ||
        (restored.stash_equipment_mask &
         equipment_bit(38)) != 0u)
        return fail_test(error, error_size, "v13 migration failed");
    (void)memcpy(v11, payload, sizeof v11);
    collapse_current_contact_reputation(v11);
    put_u32(v11 + 4u, GAME_V11_VERSION);
    (void)memset(v11 + GAME_V11_STATE_BYTES, 0,
                 GAME_SAVE_BYTES - GAME_V11_STATE_BYTES);
    if (!game_save_decode(&restored, v11, sizeof v11) ||
        restored.crew[CHUM_ROLE_DECKER].deck_id !=
            game.crew[CHUM_ROLE_DECKER].deck_id ||
        restored.matrix_system_id != game.matrix_system_id ||
        restored.dialogue_choice_history != 0u)
        return fail_test(error, error_size, "v11 migration failed");
    (void)memcpy(v10, payload, sizeof v10);
    collapse_current_contact_reputation(v10);
    put_u32(v10 + 4u, GAME_V10_VERSION);
    (void)memset(v10 + GAME_V10_STATE_BYTES, 0,
                 GAME_SAVE_BYTES - GAME_V10_STATE_BYTES);
    if (!game_save_decode(&restored, v10, sizeof v10) ||
        restored.crew[CHUM_ROLE_DECKER].deck_id != 2 ||
        restored.crew[CHUM_ROLE_DECKER].active_program_mask == 0u)
        return fail_test(error, error_size, "v10 migration failed");
    (void)memcpy(v6, payload, sizeof v6);
    put_u32(v6 + 4u, GAME_V6_VERSION);
    (void)memset(v6 + GAME_V6_STATE_BYTES, 0,
                 GAME_V6_BYTES - GAME_V6_STATE_BYTES);
    if (!game_save_decode(&restored, v6, sizeof v6) ||
        restored.mission_phase != game.mission_phase ||
        restored.stash_ammo[0] != game_content_ammo(0)->bundle ||
        restored.crew[0].weapon_ammo[restored.crew[0].weapon_id] <= 0 ||
        restored.crew[0].deck_condition !=
            game_content_cyberdeck(0)->max_condition)
        return fail_test(error, error_size, "v6 migration failed");
    (void)memcpy(v5, payload, sizeof v5);
    put_u32(v5 + 4u, GAME_V5_VERSION);
    (void)memset(v5 + GAME_V5_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V5_STATE_BYTES);
    if (!game_save_decode(&restored, v5, sizeof v5) ||
        restored.mission_phase != game.mission_phase ||
        restored.starter_archetype != CHUM_ARCHETYPE_IRON_JACKAL ||
        restored.crew[0].max_stun < 1)
        return fail_test(error, error_size, "v5 migration failed");
    (void)memcpy(v4, payload, sizeof v4);
    put_u32(v4 + 4u, GAME_V4_VERSION);
    (void)memset(v4 + GAME_V4_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V4_STATE_BYTES);
    if (!game_save_decode(&restored, v4, sizeof v4) ||
        restored.mission_phase != game.mission_phase ||
        restored.interlude_id != -1)
        return fail_test(error, error_size, "v4 migration failed");
    (void)memcpy(v3, payload, sizeof v3);
    put_u32(v3 + 4u, GAME_V3_VERSION);
    (void)memset(v3 + GAME_V3_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V3_STATE_BYTES);
    if (!game_save_decode(&restored, v3, sizeof v3) ||
        restored.cinematic_seen_mask != 0u ||
        restored.cinematic_id != -1)
        return fail_test(error, error_size, "v3 migration failed");

    game_init(&game);
    game.mission_stage = 3;
    game.cinematic_seen_mask = cinematic_bit(3);
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES)
        return fail_test(error, error_size,
                         "act-break migration fixture did not encode");
    (void)memcpy(v4, payload, sizeof v4);
    put_u32(v4 + 4u, GAME_V4_VERSION);
    (void)memset(v4 + GAME_V4_STATE_BYTES, 0,
                 GAME_V5_BYTES - GAME_V4_STATE_BYTES);
    if (!game_save_decode(&game, v4, sizeof v4) ||
        game.mode != GAME_MODE_INTERLUDE || game.interlude_id != 0 ||
        game.interlude_page != 0 ||
        game_interlude_advance(&game) == GAME_EVENT_NONE ||
        game.interlude_page != 1 ||
        game_save_encode(&game, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        restored.mode != GAME_MODE_INTERLUDE ||
        restored.interlude_page != 1)
        return fail_test(error, error_size,
                         "v4 act-break migration or v7 interlude resume failed");
    while (restored.mode == GAME_MODE_INTERLUDE)
        (void)game_interlude_advance(&restored);
    if (restored.mode != GAME_MODE_CINEMATIC ||
        restored.cinematic_id != 9)
        return fail_test(error, error_size,
                         "LOW TIDE interlude did not trigger Voss Calls");

    game_init(&game);
    game.mission_stage = 6;
    if (game_cinematic_start(&game, 6) != GAME_EVENT_CINEMATIC)
        return fail_test(error, error_size,
                         "Act II settlement cinematic did not start");
    game.cinematic_page =
        (int)game_content_cinematic(6)->caption_count - 1;
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INTERLUDE || game.interlude_id != 1)
        return fail_test(error, error_size,
                         "Act II break interlude did not start");
    game.interlude_page =
        (int)game_content_interlude(1)->page_count - 1;
    if (game_interlude_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD || game.interlude_id != -1)
        return fail_test(error, error_size,
                         "terminal Act II interlude did not return to the world");

    game_init(&game);
    game.area_id = 4;
    game.mission_stage = 4;
    game.mission_id = 4;
    game.mission_phase = 4;
    game.extraction_ready = 1;
    game.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    game.consequence_flags = UINT32_C(1) << 4;
    complete_mission(&game);
    if (game.mission_stage != 5 ||
        game.mission_id != -1 || game.mode != GAME_MODE_WORLD ||
        (game.cinematic_seen_mask &
         cinematic_bit(game_content_mission(4)->cinematic_id)) != 0u ||
        !game_validate(&game, error, error_size))
        return fail_test(error, error_size,
                         "evacuated Sump vote fired the held-vote cinematic");

    payload[4] = UINT8_C(99);
    if (game_save_decode(&restored, payload, sizeof payload))
        return fail_test(error, error_size, "unknown save version accepted");
    if (game_save_decode(&restored, payload, sizeof payload - 4u))
        return fail_test(error, error_size, "truncated v7 save accepted");
    payload[4] = (uint8_t)GAME_SAVE_VERSION;
    payload[GAME_SAVE_BYTES - 1u] = UINT8_C(1);
    if (game_save_decode(&restored, payload, sizeof payload))
        return fail_test(error, error_size, "nonzero v7 reserved data accepted");
    create_v2_fixture(v2);
    if (!game_save_decode(&restored, v2, sizeof v2) ||
        restored.credits != 123 || restored.reputation != 2 ||
        restored.crew[1].weapon_id != 1)
        return fail_test(error, error_size, "v2 migration failed");
    put_u32(legacy, GAME_LEGACY_MAGIC);
    put_u32(legacy + 4u, UINT32_C(1));
    put_u32(legacy + 8u, UINT32_C(2));
    put_u32(legacy + 12u, UINT32_C(2));
    put_u32(legacy + 16u, UINT32_C(80));
    put_u32(legacy + 20u, UINT32_C(3));
    put_u32(legacy + 24u, UINT32_C(99));
    put_u32(legacy + 28u, UINT32_C(2));
    put_u32(legacy + 32u, UINT32_C(12));
    put_u32(legacy + 36u, UINT32_C(7));
    if (!game_save_decode(&restored, legacy, sizeof legacy) ||
        restored.credits != 99 || restored.reputation != 2)
        return fail_test(error, error_size, "v1 migration failed");
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool economy_place_at_contact(game_state *game, int area_id)
{
    int contact_x;
    int contact_y;
    if (!game || !game_content_area(area_id)) return false;
    game->area_id = area_id;
    if (!find_world_tile(game, 'N', &contact_x, &contact_y)) return false;
    game->player_x = contact_x;
    game->player_y = contact_y;
    game->mode = GAME_MODE_WORLD;
    game->vendor_id = -1;
    return true;
}

static uint32_t economy_random(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value ? value : UINT32_C(0x9e3779b9);
    return *state;
}

static uint32_t economy_hash_u32(uint32_t hash, uint32_t value)
{
    int byte_index;
    for (byte_index = 0; byte_index < 4; ++byte_index) {
        hash ^= value & UINT32_C(0xff);
        hash *= UINT32_C(16777619);
        value >>= 8;
    }
    return hash;
}

bool game_economy_selftest(char *error, size_t error_size,
                           chum_economy_report *report)
{
    enum { CAMPAIGNS_PER_PROFILE = 2048 };
    game_state game;
    chum_equipment_preview preview;
    chum_shot_preview shot_preview;
    chum_economy_report result = {
        .hash = UINT32_C(2166136261),
        .lowest_credits = INT_MAX,
        .highest_credits = INT_MIN,
        .income_routes = 2,
        .expense_families = 11,
        .upgrade_sinks = 5
    };
    int vendor_id;
    int credits_before;
    int hp_before;

    game_init(&game);
    if (game_open_inventory(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INVENTORY || game.economy_owner != -1 ||
        game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_AMMO, 1, 5) ==
            GAME_EVENT_NONE ||
        game.stash_ammo[1] != 7 || game.crew[0].ammo[1] != 5 ||
        game_inventory_transfer(
            &game, 0, 2, CHUM_INVENTORY_AMMO, 1, 2) ==
            GAME_EVENT_NONE ||
        game.crew[0].ammo[1] != 3 || game.crew[2].ammo[1] != 2)
        return fail_test(
            error, error_size,
            "inventory ammunition split or stash transfer failed");
    game.stash_equipment_mask |= equipment_bit(1);
    if (game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_EQUIPMENT, 1, 1) ==
            GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, 0, 2, CHUM_INVENTORY_EQUIPMENT, 1, 1) ==
            GAME_EVENT_NONE ||
        !game_equip(&game, 2, CHUM_SLOT_WEAPON, 1) ||
        game_inventory_drop(
            &game, 2, CHUM_INVENTORY_EQUIPMENT, 1, 1) !=
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "equipment ownership, trade, or equipped-item protection failed");
    game.crew[0].hp -= 10;
    hp_before = game.crew[0].hp;
    if (game_inventory_use(&game, 0, 0) != GAME_EVENT_REWARD ||
        game.crew[0].hp <= hp_before ||
        game_inventory_load(&game, 0) >
            game_inventory_capacity(&game, 0) ||
        game_inventory_load(&game, -1) > CHUM_STASH_CAPACITY)
        return fail_test(
            error, error_size,
            "inventory use or bounded capacity behavior failed");
    if (game_back(&game) == GAME_EVENT_NONE ||
        !economy_place_at_contact(&game, 1) ||
        game_open_inventory(&game) == GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_ITEMS, 0, 1) !=
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "field inventory reached the safehouse stash");

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size,
                         "reload scenario did not enter combat");
    game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 7;
    game.crew[0].ammo[0] = 2;
    if (game_reload(&game, 0) == GAME_EVENT_NONE ||
        game.crew[0].weapon_ammo[game.crew[0].weapon_id] != 9 ||
        game.crew[0].ammo[0] != 0 || game.action_points != 2)
        return fail_test(error, error_size,
                         "partial reload did not spend reserve ammo and AP");
    game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 0;
    if (game_standard_attack_aim(&game, 0, 0) ||
        !game_standard_attack_preview(&game, 0, 0, &shot_preview) ||
        shot_preview.can_fire)
        return fail_test(error, error_size,
                         "empty weapon still produced a valid attack");
    game.enemy_count = 1;
    game.enemies[0].x = 2;
    game.enemies[0].y = 1;
    game.enemies[0].magazine = 0;
    game.enemies[0].reserve_ammo = 2;
    hp_before = game.crew[0].hp;
    enemy_turn(&game);
    if (game.enemies[0].magazine != 2 ||
        game.enemies[0].reserve_ammo != 0 ||
        game.crew[0].hp != hp_before)
        return fail_test(error, error_size,
                         "enemy reload did not replace its attack");

    game_init(&game);
    game.mission_stage = 2;
    game.campaign_hour = campaign_hour_from_local(16);
    if (!economy_place_at_contact(&game, 3) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "magical vendor admitted an unqualified crew");
    game_init(&game);
    game.mission_stage = 4;
    game.reputation = 4;
    game.campaign_hour = campaign_hour_from_local(18);
    if (!economy_place_at_contact(&game, 4) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "restricted vendor ignored its contact gate");

    for (vendor_id = 0; vendor_id < CHUM_VENDOR_COUNT; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        game_init(&game);
        game.mission_stage = vendor->unlock_stage;
        if (vendor->open_hour != vendor->close_hour)
            game.campaign_hour =
                campaign_hour_from_local(vendor->open_hour);
        if (vendor->policy == CHUM_VENDOR_MAGICAL &&
            !apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_test(error, error_size,
                             "magical vendor test build failed");
        if (vendor->policy == CHUM_VENDOR_RESTRICTED) {
            game.reputation = 4;
            game.contact_mask |= UINT32_C(1) << 4;
        }
        if (!economy_place_at_contact(&game, vendor->area_id) ||
            game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id ||
            game_back(&game) == GAME_EVENT_NONE)
            return fail_test(error, error_size,
                             "vendor policy did not admit a valid crew");
    }

    game_init(&game);
    game.credits = 1000;
    game.mission_stage = 1;
    if (!economy_place_at_contact(&game, 1) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        !game_equipment_preview(&game, 0, 1, &preview) ||
        !preview.compatible || !preview.affordable ||
        preview.load_after > preview.carry_capacity_after)
        return fail_test(error, error_size,
                         "equipment purchase preview was incomplete");
    {
        int cycle;
        for (cycle = 0; cycle < 256; ++cycle) {
            game.credits = 1000;
            credits_before = game.credits;
            if (game_vendor_buy(
                    &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                    GAME_EVENT_REWARD ||
                game_vendor_sell(
                    &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                    GAME_EVENT_REWARD ||
                game.credits >= credits_before)
                return fail_test(
                    error, error_size,
                    "consumable round trip yielded a profit");
            result.anti_profit_cycles++;

            game.credits = 1000;
            credits_before = game.credits;
            if (game_vendor_buy(
                    &game, 0, CHUM_INVENTORY_AMMO, 0) !=
                    GAME_EVENT_REWARD ||
                game_vendor_sell(
                    &game, 0, CHUM_INVENTORY_AMMO, 0) !=
                    GAME_EVENT_REWARD ||
                game.credits >= credits_before)
                return fail_test(
                    error, error_size,
                    "ammunition round trip yielded a profit");
            result.anti_profit_cycles++;

            game.credits = 1000;
            credits_before = game.credits;
            if (game_vendor_buy(
                    &game, 0, CHUM_INVENTORY_EQUIPMENT, 1) !=
                    GAME_EVENT_REWARD ||
                (game.crew[0].owned_equipment_mask &
                 equipment_bit(1)) == 0u ||
                game_vendor_sell(
                    &game, 0, CHUM_INVENTORY_EQUIPMENT, 1) !=
                    GAME_EVENT_REWARD ||
                game.credits >= credits_before)
                return fail_test(
                    error, error_size,
                    "equipment round trip yielded profit or lost ownership");
            result.anti_profit_cycles++;
        }
    }

    game_init(&game);
    game.credits = 1000;
    game.crew[0].hp -= 30;
    game.crew[1].hp = 10;
    game.crew[1].deck_condition = 40;
    game.crew[0].owned_equipment_mask |= equipment_bit(5);
    if (game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "safehouse services did not open");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) == GAME_EVENT_NONE ||
        game.credits != credits_before - 20)
        return fail_test(error, error_size,
                         "rest service charged the wrong amount");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_CLINIC, 1) != GAME_EVENT_REWARD ||
        game.credits != credits_before - 45 ||
        game.crew[1].hp != game.crew[1].max_hp)
        return fail_test(error, error_size,
                         "clinic service failed to restore its runner");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_DECK_REPAIR, 1) != GAME_EVENT_REWARD ||
        game.credits != credits_before - 25 ||
        game.crew[1].deck_condition !=
            game_content_cyberdeck(game.crew[1].deck_id)->max_condition)
        return fail_test(error, error_size,
                         "deck repair service failed");
    if (game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) ==
            GAME_EVENT_NONE ||
        game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE)
        return fail_test(error, error_size,
                         "runner dismissal service failed");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) !=
            GAME_EVENT_REWARD ||
        game.crew[2].runner_state != CHUM_RUNNER_ACTIVE ||
        game.credits != credits_before - game.crew[2].fee)
        return fail_test(error, error_size,
                         "runner hiring service failed");
    credits_before = game.credits;
    game.service_option = 5;
    if (game_service_purchase(
            &game, CHUM_SERVICE_CYBERWARE_INSTALL, 0) !=
            GAME_EVENT_REWARD ||
        game.crew[0].cyberware_id != 5 ||
        game.credits != credits_before - 20)
        return fail_test(error, error_size,
                         "cyberware installation service failed");
    {
        uint32_t library_before = game.crew[0].program_library_mask;
        uint32_t active_before = game.crew[0].active_program_mask;
        uint32_t files_before = matrix_file_bit(6);
        game.crew[0].matrix_file_mask = files_before;
        credits_before = game.credits;
        game.service_option = 0;
        if (game_service_purchase(
                &game, CHUM_SERVICE_DECK_UPGRADE, 0) ==
                GAME_EVENT_NONE ||
            game.credits != credits_before ||
            game.crew[0].deck_id != 0)
            return fail_test(error, error_size,
                             "cyberdeck sidegrade mutated the runner");
        game.service_option = 1;
        if (game_service_purchase(
                &game, CHUM_SERVICE_DECK_UPGRADE, 0) !=
                GAME_EVENT_REWARD ||
            game.crew[0].deck_id != 1 ||
            game.crew[0].deck_condition !=
                game_content_cyberdeck(1)->max_condition ||
            game.crew[0].program_library_mask != library_before ||
            game.crew[0].active_program_mask != active_before ||
            game.crew[0].matrix_file_mask != files_before ||
            game.credits !=
                credits_before - game_content_cyberdeck(1)->price)
            return fail_test(error, error_size,
                             "cyberdeck upgrade service failed");
    }
    credits_before = game.credits;
    game.service_option = 3;
    if (game_service_purchase(
            &game, CHUM_SERVICE_PROGRAM_LOADOUT, 0) !=
            GAME_EVENT_REWARD ||
        (game.crew[0].program_library_mask & program_bit(3)) == 0u ||
        game.credits !=
            credits_before - game_content_program(3)->price)
        return fail_test(error, error_size,
                         "program licensing sink failed");
    game.map_mask |= UINT32_C(1) << 1;
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_TRANSIT_FORWARD, 0) !=
            GAME_EVENT_REWARD ||
        game.mode != GAME_MODE_WORLD || game.area_id != 1 ||
        game.credits != credits_before - 12 ||
        game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "outbound transit service failed");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) == GAME_EVENT_NONE ||
        game.credits != credits_before ||
        game_service_purchase(
            &game, CHUM_SERVICE_TRANSIT_BACK, 0) !=
            GAME_EVENT_REWARD ||
        game.area_id != 0 || game.mode != GAME_MODE_WORLD ||
        game.credits != credits_before - 8)
        return fail_test(error, error_size,
                         "transit kiosk gate or inbound route failed");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "spell-training sink setup failed");
    game.credits = 1000;
    game.service_option = 2;
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_SPELL_TRAINING, 0) !=
            GAME_EVENT_REWARD ||
        (game.crew[0].known_spell_mask & spell_bit(2)) == 0u ||
        game.credits !=
            credits_before - game_content_spell(2)->price)
        return fail_test(error, error_size,
                         "spell-training sink failed");

    {
        int gross;
        int net;
        int cipher_quote;
        int patch_quote;

        game_init(&game);
        game.credits = 0;
        cipher_quote = game_runner_payroll_quote(&game, 1);
        patch_quote = game_runner_payroll_quote(&game, 2);
        if (cipher_quote != 12 || patch_quote != 10 ||
            !game_contract_begin_story(&game, 0))
            return fail_test(error, error_size,
                             "runner-share quote setup failed");
        net = game_contract_complete_story(
            &game, CHUM_OUTCOME_QUIET);
        gross = game.story_contract.settled_reward;
        if (gross != 154 ||
            net != gross - cipher_quote - patch_quote ||
            game.credits != net ||
            game.crew[0].loyalty != 5 ||
            game.crew[1].loyalty != 5 ||
            game.crew[2].loyalty != 5)
            return fail_test(error, error_size,
                             "paid settlement missed recurring runner shares");
        result.payroll_settlements++;
        result.payroll_paid_runners += 2;

        game_init(&game);
        game.credits = 0;
        game.crew[2].runner_state = CHUM_RUNNER_AVAILABLE;
        cipher_quote = game_runner_payroll_quote(&game, 1);
        if (!game_contract_begin_story(&game, 0))
            return fail_test(error, error_size,
                             "reduced-roster payroll setup failed");
        net = game_contract_complete_story(
            &game, CHUM_OUTCOME_QUIET);
        gross = game.story_contract.settled_reward;
        if (net != gross - cipher_quote ||
            game.credits != net ||
            game.crew[1].loyalty != 5 ||
            game.crew[2].loyalty != 5 ||
            game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE)
            return fail_test(error, error_size,
                             "payroll charged an unsigned runner");
        result.payroll_settlements++;
        result.payroll_paid_runners++;

        game_init(&game);
        game.credits = 0;
        game.crew[1].fee = 9999;
        game.crew[2].fee = 9999;
        if (!game_contract_begin_story(&game, 0) ||
            game_contract_complete_story(
                &game, CHUM_OUTCOME_QUIET) != 0 ||
            game.credits != 0 ||
            game.crew[1].runner_state != CHUM_RUNNER_AVAILABLE ||
            game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE ||
            game.crew[1].loyalty != 4 ||
            game.crew[2].loyalty != 4 ||
            !game_validate(&game, NULL, 0u))
            return fail_test(error, error_size,
                             "unpaid runner contracts did not lapse safely");
        result.payroll_settlements++;
        result.payroll_lapses += 2;

        game.map_mask =
            (UINT32_C(1) << CHUM_DISTRICT_COUNT) - UINT32_C(1);
        if (!game_contract_generate(&game, UINT32_C(0x45434f35)) ||
            game_contract_negotiate(&game, false) ==
                GAME_EVENT_NONE ||
            game_contract_accept(&game) == GAME_EVENT_NONE ||
            game_contract_activate(&game) == GAME_EVENT_NONE ||
            game_contract_record_objective(
                &game, game.generated_contract.objective_mask,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
            game_contract_resolve(
                &game, CHUM_CONTRACT_SUCCESS,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
            game_contract_settle(&game) == GAME_EVENT_NONE ||
            game.credits <= 0)
            return fail_test(error, error_size,
                             "zero-credit solo recovery work did not pay");
        result.bankruptcy_recoveries++;
    }

    {
        int profile;
        for (profile = 0; profile < 3; ++profile) {
            int simulation;
            for (simulation = 0;
                 simulation < CAMPAIGNS_PER_PROFILE; ++simulation) {
                uint32_t random_state =
                    UINT32_C(0x6a09e667) ^
                    (uint32_t)(profile * CAMPAIGNS_PER_PROFILE + simulation);
                int credits = 75;
                bool constrained = false;
                int mission_id;
                for (mission_id = 0; mission_id < CHUM_MISSION_COUNT;
                     ++mission_id) {
                    const chum_ammo *ammo = game_content_ammo(
                        (int)(economy_random(&random_state) %
                              (uint32_t)CHUM_AMMO_COUNT));
                    const chum_vendor *weapons = game_content_vendor(1);
                    int social = profile == 0 ? 14 :
                                 (profile == 1 ? 9 : 5);
                    int bundle_price =
                        (ammo->price * weapons->markup + 99) / 100 -
                        social / 3;
                    int bundle_count =
                        2 + profile +
                        (int)(economy_random(&random_state) %
                              (uint32_t)(2 + profile));
                    int mandatory = mission_id == 0 ? 20 :
                        40 + maximum_int(1, bundle_price) * bundle_count;
                    int recovery = 0;
                    int risk = 25 + profile * 20;
                    int reward = game_content_mission(mission_id)->reward;
                    int payroll =
                        profile == 0 ? 8 :
                        (profile == 1 ? 22 : 33);
                    bool bankrupt_before_reward;
                    if ((int)(economy_random(&random_state) %
                              UINT32_C(100)) < risk)
                        recovery += 45 *
                            (1 + (int)(economy_random(&random_state) %
                                      UINT32_C(2)));
                    if ((int)(economy_random(&random_state) %
                              UINT32_C(100)) < 20 + profile * 15)
                        recovery += 25;
                    if (mandatory > credits) {
                        constrained = true;
                        credits = 0;
                    } else {
                        credits -= mandatory;
                    }
                    if (credits < result.lowest_credits)
                        result.lowest_credits = credits;
                    if ((economy_random(&random_state) &
                         UINT32_C(3)) == 0u)
                        reward += 25;
                    bankrupt_before_reward = credits == 0;
                    credits += reward;
                    if (payroll > credits) {
                        constrained = true;
                        credits = 0;
                    } else {
                        credits -= payroll;
                    }
                    if (bankrupt_before_reward && credits > 0)
                        result.bankruptcy_recoveries++;
                    if (recovery > credits) {
                        constrained = true;
                        credits = 0;
                    } else {
                        credits -= recovery;
                    }
                    if ((int)(economy_random(&random_state) %
                              UINT32_C(100)) < 35) {
                        const chum_equipment *upgrade =
                            game_content_equipment(
                                3 + (int)(economy_random(&random_state) %
                                          UINT32_C(6)));
                        if (upgrade->price > 0 &&
                            credits > upgrade->price + 50)
                            credits -= upgrade->price;
                    }
                    if (mission_id == 4 &&
                        credits > game_content_cyberdeck(1)->price + 100)
                        credits -= game_content_cyberdeck(1)->price;
                    if (mission_id == 8 &&
                        credits > game_content_cyberdeck(2)->price + 100)
                        credits -= game_content_cyberdeck(2)->price;
                }
                result.simulations++;
                if (constrained) result.constrained_campaigns++;
                if (credits < result.lowest_credits)
                    result.lowest_credits = credits;
                if (credits > result.highest_credits)
                    result.highest_credits = credits;
                result.hash = economy_hash_u32(
                    result.hash, (uint32_t)credits);
                result.hash = economy_hash_u32(
                    result.hash,
                    (uint32_t)(constrained ? profile + 1 : 0));
            }
        }
    }
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.simulations);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.constrained_campaigns);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.lowest_credits);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.highest_credits);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.bankruptcy_recoveries);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.anti_profit_cycles);
    if (result.simulations != CAMPAIGNS_PER_PROFILE * 3 ||
        result.constrained_campaigns <= 0 ||
        result.constrained_campaigns >= result.simulations ||
        result.lowest_credits < 0 || result.highest_credits > 2500 ||
        result.income_routes != 2 ||
        result.expense_families != 11 ||
        result.payroll_settlements != 3 ||
        result.payroll_paid_runners != 3 ||
        result.payroll_lapses != 2 ||
        result.upgrade_sinks != 5 ||
        result.anti_profit_cycles != 768 ||
        result.bankruptcy_recoveries <= 1 ||
        result.bankruptcy_recoveries >
            result.simulations * CHUM_MISSION_COUNT + 1)
        return fail_test(error, error_size,
                         "economy soak escaped its campaign bounds");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool store_prepare_vendor_access(
    game_state *game, int vendor_id)
{
    const chum_vendor *vendor = game_content_vendor(vendor_id);
    const chum_contact *contact = NULL;
    int faction_reputation;
    if (!game || !vendor ||
        vendor->faction_id < 0 ||
        vendor->faction_id >= CHUM_FACTION_COUNT)
        return false;
    game_init(game);
    if (vendor->policy == CHUM_VENDOR_TECHNICAL &&
        !apply_starter_archetype(game, CHUM_ARCHETYPE_GHOST_WIRE))
        return false;
    if (vendor->policy == CHUM_VENDOR_MAGICAL &&
        !apply_starter_archetype(game, CHUM_ARCHETYPE_EMBER_SEER))
        return false;
    game->mission_stage = vendor->unlock_stage;
    game->reputation = vendor->minimum_global_reputation;
    faction_reputation =
        maximum_int(0, vendor->minimum_faction_reputation);
    if (vendor->required_contact_id >= 0) {
        contact = game_content_contact(vendor->required_contact_id);
        if (!contact || contact->faction_id != vendor->faction_id)
            return false;
        game->contact_mask |=
            UINT32_C(1) <<
            (unsigned int)vendor->required_contact_id;
        game->contact_reputation[vendor->required_contact_id] =
            maximum_int(0, contact->minimum_reputation);
        faction_reputation = maximum_int(
            faction_reputation, contact->minimum_reputation);
    }
    game->faction_reputation[vendor->faction_id] =
        faction_reputation;
    if (vendor->open_hour != vendor->close_hour)
        game->campaign_hour =
            campaign_hour_from_local(vendor->open_hour);
    game->map_mask |=
        UINT32_C(1) << (unsigned int)vendor->area_id;
    return economy_place_at_contact(game, vendor->area_id);
}

bool game_store_availability_selftest(
    char *error, size_t error_size,
    chum_store_availability_report *report)
{
    static const char *const policy_names[CHUM_VENDOR_COUNT] = {
        "LEGAL/GENERAL",
        "WEAPONS/ARMOR",
        "TECHNICAL/DECK",
        "MAGIC",
        "RESTRICTED/UNDERGROUND"
    };
    chum_store_availability_report result = {0};
    game_state game;
    uint32_t class_mask = 0u;
    int vendor_id;
    int index;

    for (vendor_id = 0; vendor_id < CHUM_VENDOR_COUNT; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        uint32_t class_bit;
        if (!vendor ||
            vendor->policy < CHUM_VENDOR_GENERAL ||
            vendor->policy > CHUM_VENDOR_RESTRICTED ||
            strcmp(
                game_vendor_policy_name(vendor->policy),
                policy_names[vendor_id]) != 0)
            return fail_test(
                error, error_size,
                "store class name or authored policy differs");
        class_bit =
            UINT32_C(1) << (unsigned int)vendor->policy;
        if ((class_mask & class_bit) != 0u)
            return fail_test(
                error, error_size,
                "store policy classes are not unique");
        class_mask |= class_bit;
        result.classes++;
        result.stores++;

        if (!store_prepare_vendor_access(&game, vendor_id) ||
            !vendor_policy_accessible(&game, vendor) ||
            game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id ||
            game_back(&game) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "valid authored store access was rejected");
        result.admissions++;

        if (vendor->open_hour != vendor->close_hour) {
            game.campaign_hour =
                campaign_hour_from_local(vendor->close_hour);
            if (vendor_policy_accessible(&game, vendor))
                return fail_test(
                    error, error_size,
                    "store availability ignored its authored hours");
            result.schedule_rejections++;
        }

        if (!store_prepare_vendor_access(&game, vendor_id))
            return fail_test(
                error, error_size,
                "store district rejection setup failed");
        game.area_id =
            (vendor->area_id + 1) % CHUM_DISTRICT_COUNT;
        if (vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "store availability ignored its district");
        result.district_rejections++;

        if (vendor->unlock_stage > 0) {
            if (!store_prepare_vendor_access(&game, vendor_id))
                return fail_test(
                    error, error_size,
                    "store progression rejection setup failed");
            game.mission_stage = vendor->unlock_stage - 1;
            if (vendor_policy_accessible(&game, vendor))
                return fail_test(
                    error, error_size,
                    "store availability ignored campaign progression");
            result.progression_rejections++;
        }
    }

    for (vendor_id = 2; vendor_id <= 3; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        if (!store_prepare_vendor_access(&game, vendor_id))
            return fail_test(
                error, error_size,
                "qualified-store rejection setup failed");
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            game.crew[index].hp = 0;
        if (vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "specialist store admitted an unqualified crew");
        result.qualification_rejections++;
    }

    {
        const chum_vendor *restricted = game_content_vendor(4);
        const chum_contact *contact;
        int contact_id;
        int credits;
        int inventory;
        if (!restricted ||
            restricted->policy != CHUM_VENDOR_RESTRICTED ||
            restricted->required_contact_id < 0)
            return fail_test(
                error, error_size,
                "restricted store has no authored trust gate");
        contact_id = restricted->required_contact_id;
        contact = game_content_contact(contact_id);
        if (!contact)
            return fail_test(
                error, error_size,
                "restricted store contact is missing");

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted contact-mask rejection setup failed");
        game.contact_mask &=
            ~(UINT32_C(1) << (unsigned int)contact_id);
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored its required contact");
        result.contact_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted contact-trust rejection setup failed");
        game.contact_reputation[contact_id] =
            contact->minimum_reputation - 1;
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored contact reputation");
        result.contact_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted faction rejection setup failed");
        game.faction_reputation[restricted->faction_id] =
            restricted->minimum_faction_reputation - 1;
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored faction reputation");
        result.faction_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted reputation rejection setup failed");
        game.reputation =
            restricted->minimum_global_reputation - 1;
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored global reputation");
        result.reputation_rejections++;

        if (!store_prepare_vendor_access(&game, 4) ||
            game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR)
            return fail_test(
                error, error_size,
                "transaction availability recheck setup failed");
        game.faction_reputation[restricted->faction_id] =
            restricted->minimum_faction_reputation - 1;
        credits = game.credits;
        inventory = game.crew[0].inventory[1];
        if (game_vendor_buy(
                &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                GAME_EVENT_NONE ||
            game.credits != credits ||
            game.crew[0].inventory[1] != inventory)
            return fail_test(
                error, error_size,
                "store transaction did not recheck availability");
        result.transaction_rechecks++;
    }

    if (class_mask !=
            ((UINT32_C(1) << CHUM_VENDOR_COUNT) - UINT32_C(1)) ||
        result.stores != 5 ||
        result.classes != 5 ||
        result.admissions != 5 ||
        result.district_rejections != 5 ||
        result.progression_rejections != 4 ||
        result.qualification_rejections != 2 ||
        result.contact_rejections != 2 ||
        result.faction_rejections != 1 ||
        result.reputation_rejections != 1 ||
        result.schedule_rejections != 3 ||
        result.transaction_rechecks != 1)
        return fail_test(
            error, error_size,
            "store availability coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_campaign_cadence_selftest(
    char *error, size_t error_size,
    chum_campaign_cadence_report *report)
{
    static const int boundary_hours[8] =
        {4, 5, 7, 8, 17, 18, 20, 21};
    static const chum_campaign_phase boundary_phases[8] = {
        CHUM_CAMPAIGN_NIGHT,
        CHUM_CAMPAIGN_DAWN,
        CHUM_CAMPAIGN_DAWN,
        CHUM_CAMPAIGN_DAY,
        CHUM_CAMPAIGN_DAY,
        CHUM_CAMPAIGN_DUSK,
        CHUM_CAMPAIGN_DUSK,
        CHUM_CAMPAIGN_NIGHT
    };
    static const int phase_hours[CHUM_CAMPAIGN_PHASE_COUNT] =
        {6, 8, 18, 21};
    static const int outbound_fares[CHUM_CAMPAIGN_PHASE_COUNT] =
        {12, 12, 14, 16};
    static const int inbound_fares[CHUM_CAMPAIGN_PHASE_COUNT] =
        {8, 8, 10, 12};
    static const char *const phase_names[CHUM_CAMPAIGN_PHASE_COUNT] = {
        "DAWN", "DAY", "DUSK", "NIGHT"
    };
    chum_campaign_cadence_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    int day_withdrawal_cost;
    int night_withdrawal_cost;
    int index;

    result.phases = CHUM_CAMPAIGN_PHASE_COUNT;
    for (index = 0; index < 8; ++index) {
        game_init(&game);
        game.campaign_hour =
            campaign_hour_from_local(boundary_hours[index]);
        if (game_campaign_local_hour(&game) != boundary_hours[index] ||
            game_campaign_phase_for(&game) != boundary_phases[index] ||
            strcmp(
                game_campaign_phase_name(boundary_phases[index]),
                phase_names[(int)boundary_phases[index]]) != 0)
            return fail_test(
                error, error_size,
                "campaign cadence boundary classification differs");
        result.boundary_checks++;
    }

    for (index = 0; index < CHUM_VENDOR_COUNT; ++index) {
        const chum_vendor *vendor = game_content_vendor(index);
        if (!vendor || !store_prepare_vendor_access(&game, index) ||
            !game_vendor_schedule_open(&game, index) ||
            !vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "campaign cadence rejected an open supplier window");
        result.vendor_open_checks++;
        if (vendor->open_hour == vendor->close_hour) continue;
        game.campaign_hour =
            campaign_hour_from_local(vendor->close_hour);
        if (game_vendor_schedule_open(&game, index) ||
            vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "campaign cadence admitted a closed supplier window");
        result.vendor_closed_checks++;
    }

    game_init(&game);
    game.campaign_hour = campaign_hour_from_local(8);
    game.credits = 100;
    if (game_campaign_encounter_pressure(&game) != 0 ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        game_back(&game) != GAME_EVENT_CONFIRM)
        return fail_test(
            error, error_size,
            "day encounter-pressure fixture failed");
    day_withdrawal_cost = 100 - game.credits;
    game_init(&game);
    game.campaign_hour = campaign_hour_from_local(21);
    game.credits = 100;
    if (game_campaign_encounter_pressure(&game) != 1 ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        game_back(&game) != GAME_EVENT_CONFIRM)
        return fail_test(
            error, error_size,
            "night encounter-pressure fixture failed");
    night_withdrawal_cost = 100 - game.credits;
    if (night_withdrawal_cost != day_withdrawal_cost + 4)
        return fail_test(
            error, error_size,
            "night cadence did not increase ambient withdrawal pressure");
    result.encounter_comparisons++;

    for (index = 0; index < CHUM_CAMPAIGN_PHASE_COUNT; ++index) {
        game_init(&game);
        game.campaign_hour =
            campaign_hour_from_local(phase_hours[index]);
        if (game_campaign_phase_for(&game) !=
                (chum_campaign_phase)index ||
            game_transit_fare(&game, 1) != outbound_fares[index] ||
            game_transit_fare(&game, -1) != inbound_fares[index])
            return fail_test(
                error, error_size,
                "campaign cadence transit fare profile differs");
        result.transit_fare_checks += 2;
    }

    game_init(&game);
    game.campaign_hour = campaign_hour_from_local(21);
    game.credits = 100;
    game.map_mask |= UINT32_C(1) << 1u;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_TRANSIT_FORWARD, 0) !=
            GAME_EVENT_REWARD ||
        game.credits != 84 ||
        game.campaign_hour != campaign_hour_from_local(21) + 1 ||
        game.area_id != 1 || game.mode != GAME_MODE_WORLD)
        return fail_test(
            error, error_size,
            "night transit did not apply its cadence fare atomically");
    result.transit_transactions++;

    if (!store_prepare_vendor_access(&game, 4) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_VENDOR)
        return fail_test(
            error, error_size,
            "cadence transaction-recheck setup failed");
    {
        const chum_vendor *vendor = game_content_vendor(4);
        int credits = game.credits;
        int inventory = game.crew[0].inventory[1];
        if (!vendor) return false;
        game.campaign_hour =
            campaign_hour_from_local(vendor->close_hour);
        if (game_vendor_buy(
                &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                GAME_EVENT_NONE ||
            game.credits != credits ||
            game.crew[0].inventory[1] != inventory)
            return fail_test(
                error, error_size,
                "closed supplier transaction was not rejected atomically");
    }
    result.transaction_rechecks++;

    for (index = 0; index < CHUM_CAMPAIGN_PHASE_COUNT; ++index) {
        game_init(&game);
        game.campaign_hour =
            CHUM_CAMPAIGN_DAY_HOURS * 2 +
            campaign_hour_from_local(phase_hours[index]);
        if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            game_campaign_day(&restored) != 3 ||
            game_campaign_local_hour(&restored) != phase_hours[index] ||
            game_campaign_phase_for(&restored) !=
                (chum_campaign_phase)index ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0)
            return fail_test(
                error, error_size,
                "campaign cadence did not round-trip canonically");
        result.canonical_roundtrips++;
    }

    if (result.phases != 4 ||
        result.boundary_checks != 8 ||
        result.vendor_open_checks != 5 ||
        result.vendor_closed_checks != 3 ||
        result.encounter_comparisons != 1 ||
        result.transit_fare_checks != 8 ||
        result.transit_transactions != 1 ||
        result.transaction_rechecks != 1 ||
        result.canonical_roundtrips != 4)
        return fail_test(
            error, error_size,
            "campaign cadence acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_acquisition_route_selftest(
    char *error, size_t error_size,
    chum_acquisition_route_report *report)
{
    static const int route_vendor_ids[3] = {1, 2, 4};
    static const int route_low_prices[3] = {25, 24, 28};
    static const int route_high_prices[3] = {17, 16, 20};
    static const int route_hours[3] = {0, 1, 2};
    static const int route_favors[3] = {0, 0, 1};
    enum { ACQUISITION_ITEM_ID = 2 };
    chum_acquisition_route_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint32_t stocked_routes = 0u;
    int route;
    int vendor_id;

    {
        const chum_item *target =
            game_content_item(ACQUISITION_ITEM_ID);
        if (!target || strcmp(target->id, "ap-ammo") != 0 ||
            target->price != 22)
            return fail_test(
                error, error_size,
                "acquisition target identity or base price differs");
    }
    for (vendor_id = 0; vendor_id < CHUM_VENDOR_COUNT; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        if (!vendor) {
            return fail_test(
                error, error_size,
                "acquisition route vendor is missing");
        }
        if (vendor_stocked(
                vendor, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID))
            stocked_routes |=
                UINT32_C(1) << (unsigned int)vendor_id;
    }
    if (stocked_routes !=
            ((UINT32_C(1) << 1u) |
             (UINT32_C(1) << 2u) |
             (UINT32_C(1) << 4u)))
        return fail_test(
            error, error_size,
            "AP ammunition must retain exactly three supplier routes");

    for (route = 0; route < 3; ++route) {
        const chum_vendor *vendor;
        int credits_before;
        int faction_before;
        int inventory_before;
        int low_quote;
        int high_quote;
        int hour_before;
        game_event purchase_event;
        char validation_error[96];
        bool valid_state;

        vendor_id = route_vendor_ids[route];
        vendor = game_content_vendor(vendor_id);
        if (!vendor ||
            vendor->fulfillment_hours != route_hours[route] ||
            vendor->faction_favor_cost != route_favors[route] ||
            !store_prepare_vendor_access(&game, vendor_id))
            return fail_test(
                error, error_size,
                "authored acquisition cost profile differs");
        game.credits = 1000;
        game.campaign_hour = 10;
        game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 1;
        game.crew[0].skills[CHUM_SKILL_SOCIAL] = 0;
        low_quote = game_vendor_quote(
            &game, vendor_id, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false);
        game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 8;
        game.crew[0].skills[CHUM_SKILL_SOCIAL] = 8;
        high_quote = game_vendor_quote(
            &game, vendor_id, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false);
        if (low_quote != route_low_prices[route] ||
            high_quote != route_high_prices[route] ||
            high_quote >= low_quote ||
            low_quote - high_quote != 8)
            return fail_test(
                error, error_size,
                "social acquisition quote differs");
        result.social_discounts++;
        result.price_points++;

        game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 1;
        game.crew[0].skills[CHUM_SKILL_SOCIAL] = 0;
        if (game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id)
            return fail_test(
                error, error_size,
                "valid acquisition route did not open");
        credits_before = low_quote - 1;
        game.credits = credits_before;
        hour_before = game.campaign_hour;
        faction_before =
            game.faction_reputation[vendor->faction_id];
        inventory_before =
            game.crew[0].inventory[ACQUISITION_ITEM_ID];
        if (game_vendor_buy(
                &game, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID) != GAME_EVENT_CONFIRM ||
            game.credits != credits_before ||
            game.campaign_hour != hour_before ||
            game.faction_reputation[vendor->faction_id] !=
                faction_before ||
            game.crew[0].inventory[ACQUISITION_ITEM_ID] !=
                inventory_before ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id)
            return fail_test(
                error, error_size,
                "rejected acquisition route spent resources");
        result.atomic_rejections++;

        game.credits = 1000;
        credits_before = game.credits;
        hour_before = game.campaign_hour;
        faction_before =
            game.faction_reputation[vendor->faction_id];
        inventory_before =
            game.crew[0].inventory[ACQUISITION_ITEM_ID];
        purchase_event = game_vendor_buy(
            &game, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID);
        valid_state = game_validate(
            &game, validation_error, sizeof validation_error);
        if (purchase_event != GAME_EVENT_REWARD ||
            game.credits != credits_before - low_quote ||
            game.campaign_hour !=
                hour_before + vendor->fulfillment_hours ||
            game.faction_reputation[vendor->faction_id] !=
                faction_before - vendor->faction_favor_cost ||
            game.crew[0].inventory[ACQUISITION_ITEM_ID] !=
                inventory_before + 1 ||
            !valid_state) {
            if (error && error_size > 0u) {
                (void)snprintf(
                    error, error_size,
                    "acquisition route %d not atomic event=%d "
                    "credits=%d/%d hour=%d/%d faction=%d/%d "
                    "inventory=%d/%d valid=%d %.36s",
                    route, (int)purchase_event,
                    game.credits, credits_before - low_quote,
                    game.campaign_hour,
                    hour_before + vendor->fulfillment_hours,
                    game.faction_reputation[vendor->faction_id],
                    faction_before - vendor->faction_favor_cost,
                    game.crew[0].inventory[ACQUISITION_ITEM_ID],
                    inventory_before + 1,
                    valid_state ? 1 : 0, validation_error);
            }
            return false;
        }
        if (vendor->faction_favor_cost > 0) {
            if (game.mode != GAME_MODE_WORLD ||
                game.vendor_id != -1)
                return fail_test(
                    error, error_size,
                    "spent underground favor did not close access");
            result.route_closures++;
        } else if (game.mode != GAME_MODE_VENDOR ||
                   game.vendor_id != vendor_id) {
            return fail_test(
                error, error_size,
                "safe acquisition route closed unexpectedly");
        }
        if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0)
            return fail_test(
                error, error_size,
                "acquisition route did not round-trip canonically");
        result.routes++;
        result.purchases++;
        result.fulfillment_hours += vendor->fulfillment_hours;
        result.faction_favors += vendor->faction_favor_cost;
        result.roundtrips++;
    }

    if (!store_prepare_vendor_access(&game, 1))
        return fail_test(
            error, error_size,
            "district acquisition rejection setup failed");
    game.area_id = 2;
    if (game_vendor_quote(
            &game, 1, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false) != 0)
        return fail_test(
            error, error_size,
            "acquisition route ignored its district");
    result.availability_rejections++;

    if (!store_prepare_vendor_access(&game, 1))
        return fail_test(
            error, error_size,
            "progression acquisition rejection setup failed");
    game.mission_stage = 0;
    if (game_vendor_quote(
            &game, 1, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false) != 0)
        return fail_test(
            error, error_size,
            "acquisition route ignored progression");
    result.availability_rejections++;

    if (!store_prepare_vendor_access(&game, 2))
        return fail_test(
            error, error_size,
            "qualification acquisition rejection setup failed");
    for (route = 0; route < CHUM_CREW_COUNT; ++route)
        game.crew[route].hp = 0;
    if (game_vendor_quote(
            &game, 2, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false) != 0)
        return fail_test(
            error, error_size,
            "acquisition route ignored specialist qualification");
    result.availability_rejections++;

    {
        const chum_vendor *restricted = game_content_vendor(4);
        if (!restricted || restricted->required_contact_id < 0)
            return fail_test(
                error, error_size,
                "restricted acquisition route has no contact");
        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "contact acquisition rejection setup failed");
        game.contact_mask &=
            ~(UINT32_C(1) <<
              (unsigned int)restricted->required_contact_id);
        if (game_vendor_quote(
                &game, 4, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID, false) != 0)
            return fail_test(
                error, error_size,
                "acquisition route ignored contact access");
        result.availability_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "faction acquisition rejection setup failed");
        game.faction_reputation[restricted->faction_id] =
            restricted->minimum_faction_reputation - 1;
        if (game_vendor_quote(
                &game, 4, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID, false) != 0)
            return fail_test(
                error, error_size,
                "acquisition route ignored faction reputation");
        result.availability_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "global acquisition rejection setup failed");
        game.reputation =
            restricted->minimum_global_reputation - 1;
        if (game_vendor_quote(
                &game, 4, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID, false) != 0)
            return fail_test(
                error, error_size,
                "acquisition route ignored global reputation");
        result.availability_rejections++;
    }

    if (result.routes != 3 ||
        result.purchases != 3 ||
        result.price_points != 3 ||
        result.social_discounts != 3 ||
        result.availability_rejections != 6 ||
        result.atomic_rejections != 3 ||
        result.fulfillment_hours != 3 ||
        result.faction_favors != 1 ||
        result.route_closures != 1 ||
        result.roundtrips != 3)
        return fail_test(
            error, error_size,
            "acquisition route coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_inventory_ownership_selftest(
    char *error, size_t error_size,
    chum_inventory_ownership_report *report)
{
    chum_inventory_ownership_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    int owner;

    game_init(&game);
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        const chum_crew_member *member = &game.crew[owner];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        const chum_equipment *armor =
            game_content_equipment(member->armor_id);
        const chum_equipment *cyberware =
            game_content_equipment(member->cyberware_id);
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        if (!weapon || weapon->slot != CHUM_SLOT_WEAPON ||
            !armor || armor->slot != CHUM_SLOT_ARMOR ||
            !cyberware || cyberware->slot != CHUM_SLOT_CYBERWARE ||
            !deck ||
            (member->owned_equipment_mask &
             equipment_bit(member->weapon_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->armor_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->cyberware_id)) == 0u ||
            (member->installed_cyberware_mask &
             ~member->owned_equipment_mask) != 0u ||
            member->program_library_mask == 0u ||
            member->active_program_mask == 0u ||
            (member->active_program_mask &
             ~member->program_library_mask) != 0u ||
            game_program_memory_used(member) > deck->memory ||
            game_inventory_load(&game, owner) >
                game_inventory_capacity(&game, owner))
            return fail_test(
                error, error_size,
                "runner ownership family is incomplete or invalid");
        result.runners++;
    }
    result.ownership_families = 7;

    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        int capacity;
        int destination_before;
        int room;
        int source_before;
        game_init(&game);
        if (game_open_inventory(&game) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "capacity replay could not open inventory");
        capacity = game_inventory_capacity(&game, owner);
        room = capacity -
               game_inventory_load(&game, owner);
        if (room < 1)
            return fail_test(
                error, error_size,
                "starter inventory leaves no capacity boundary");
        game.inventory[0] = room + 1;
        if (game_inventory_transfer(
                &game, -1, owner, CHUM_INVENTORY_ITEMS,
                0, room) == GAME_EVENT_NONE ||
            game_inventory_load(&game, owner) != capacity)
            return fail_test(
                error, error_size,
                "exact personal capacity transfer failed");
        source_before = game.inventory[0];
        destination_before = game.crew[owner].inventory[0];
        if (game_inventory_transfer(
                &game, -1, owner, CHUM_INVENTORY_ITEMS,
                0, 1) != GAME_EVENT_CONFIRM ||
            game.inventory[0] != source_before ||
            game.crew[owner].inventory[0] != destination_before ||
            game_inventory_load(&game, owner) != capacity)
            return fail_test(
                error, error_size,
                "full personal capacity did not reject atomically");
        result.capacity_rejections++;
    }

    game_init(&game);
    {
        const int expanded_armor_id = 3;
        const int lower_capacity_armor_id = game.crew[0].armor_id;
        int room;

        game.crew[0].owned_equipment_mask |=
            equipment_bit(expanded_armor_id);
        if (lower_capacity_armor_id == expanded_armor_id ||
            !game_equip(
                &game, 0, CHUM_SLOT_ARMOR, expanded_armor_id))
            return fail_test(
                error, error_size,
                "expanded-capacity armor fixture failed");
        room = game_inventory_capacity(&game, 0) -
               game_inventory_load(&game, 0);
        if (room < 1)
            return fail_test(
                error, error_size,
                "expanded-capacity armor left no boundary");
        game.crew[0].inventory[0] += room;
        if (game_equip(
                &game, 0, CHUM_SLOT_ARMOR,
                lower_capacity_armor_id) ||
            game.crew[0].armor_id != expanded_armor_id ||
            game_inventory_load(&game, 0) !=
                game_inventory_capacity(&game, 0) ||
            !game_validate(&game, error, error_size))
            return fail_test(
                error, error_size,
                "lower-capacity armor did not reject atomically");
        result.equip_checks++;
    }

    game_init(&game);
    game.inventory[1] = 1;
    game.stash_ammo[1]++;
    game.stash_equipment_mask |= equipment_bit(1);
    if (game_open_inventory(&game) == GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_ITEMS,
            1, 1) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "consumable ownership transfer failed");
    result.transfer_checks++;
    if (game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_AMMO,
            1, 1) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "single-round ammunition distribution failed");
    result.transfer_checks++;
    if (game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_AMMO, 1,
            game_content_ammo(1)->bundle) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "authored ammunition bundle distribution failed");
    result.transfer_checks++;
    if (game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_EQUIPMENT,
            1, 1) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "unequipped weapon ownership transfer failed");
    result.transfer_checks++;

    if (!game_equip(&game, 0, CHUM_SLOT_WEAPON, 1) ||
        game.crew[0].weapon_id != 1)
        return fail_test(
            error, error_size,
            "owned weapon could not be equipped");
    result.equip_checks++;
    {
        uint64_t source_before =
            game.crew[0].owned_equipment_mask;
        uint64_t destination_before =
            game.crew[2].owned_equipment_mask;
        if (game_inventory_transfer(
                &game, 0, 2, CHUM_INVENTORY_EQUIPMENT,
                1, 1) != GAME_EVENT_CONFIRM ||
            game.crew[0].owned_equipment_mask != source_before ||
            game.crew[2].owned_equipment_mask != destination_before)
            return fail_test(
                error, error_size,
                "equipped weapon transfer was not rejected atomically");
    }
    if (!game_equip(
            &game, 0, CHUM_SLOT_ARMOR,
            game.crew[0].armor_id))
        return fail_test(
            error, error_size,
            "owned armor could not be equipped");
    result.equip_checks++;

    if (game_back(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "ownership replay could not leave inventory");
    game.credits = 1000;
    game.crew[2].owned_equipment_mask |= equipment_bit(11);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_cyberware_install(
            &game, 2, 11) != GAME_EVENT_REWARD ||
        (game.crew[2].installed_cyberware_mask &
         equipment_bit(11)) == 0u)
        return fail_test(
            error, error_size,
            "owned cyberware could not be installed");
    result.equip_checks++;

    if (!game_content_cyberdeck(game.crew[0].deck_id) ||
        game.crew[0].deck_condition !=
            game_content_cyberdeck(
                game.crew[0].deck_id)->max_condition)
        return fail_test(
            error, error_size,
            "equipped cyberdeck ownership is invalid");
    result.equip_checks++;

    if (game_program_toggle(
            &game, 0, CHUM_PROGRAM_AEGIS) == GAME_EVENT_NONE ||
        game_program_toggle(
            &game, 0, CHUM_PROGRAM_PROBE) == GAME_EVENT_NONE ||
        game_program_toggle(
            &game, 0, CHUM_PROGRAM_SPIKE) != GAME_EVENT_REWARD ||
        (game.crew[0].program_library_mask &
         program_bit(CHUM_PROGRAM_SPIKE)) == 0u ||
        (game.crew[0].active_program_mask &
         program_bit(CHUM_PROGRAM_SPIKE)) == 0u)
        return fail_test(
            error, error_size,
            "licensed program could not join the active deck loadout");
    result.equip_checks++;

    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "inventory ownership did not round-trip canonically");
    result.roundtrips++;

    if (result.runners != CHUM_CREW_COUNT ||
        result.ownership_families != 7 ||
        result.capacity_rejections != CHUM_CREW_COUNT ||
        result.transfer_checks != 4 ||
        result.equip_checks != 6 ||
        result.roundtrips != 1)
        return fail_test(
            error, error_size,
            "inventory ownership acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_runner_loadout_selftest(
    char *error, size_t error_size,
    chum_runner_loadout_report *report)
{
    chum_runner_loadout_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    int owner;

    game_init(&game);
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        const chum_crew_member *member = &game.crew[owner];
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        if (!deck ||
            (member->owned_equipment_mask &
             equipment_bit(member->weapon_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->armor_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->cyberware_id)) == 0u ||
            member->active_program_mask == 0u ||
            (member->active_program_mask &
             ~member->program_library_mask) != 0u ||
            game_program_memory_used(member) > deck->memory ||
            (member->known_spell_mask == 0u &&
             member->active_spell != -1) ||
            (member->active_spell >= 0 &&
             (member->known_spell_mask &
              spell_bit(member->active_spell)) == 0u))
            return fail_test(
                error, error_size,
                "runner loadout ownership is incomplete or inconsistent");
        result.runners++;
    }
    result.ownership_families = 8;

    game_init(&game);
    game.inventory[1] = 1;
    game.stash_ammo[1] = 1;
    game.stash_equipment_mask |= equipment_bit(0);
    if (game_open_inventory(&game) == GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_ITEMS, 1, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner loadout consumable transfer failed");
    result.transfer_paths++;
    if (game_inventory_transfer(
            &game, -1, 1, CHUM_INVENTORY_AMMO, 1, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner loadout ammunition transfer failed");
    result.transfer_paths++;
    if (game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_EQUIPMENT, 0, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner loadout stash equipment transfer failed");
    result.transfer_paths++;
    if (game_inventory_transfer(
            &game, 2, 1, CHUM_INVENTORY_EQUIPMENT, 0, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner-to-runner equipment trade failed");
    result.transfer_paths++;
    if (!game_equip(&game, 1, CHUM_SLOT_WEAPON, 0) ||
        game.crew[1].weapon_id != 0 ||
        game.crew[0].weapon_id != 0 ||
        (game.crew[0].owned_equipment_mask &
         equipment_bit(0)) == 0u)
        return fail_test(
            error, error_size,
            "traded weapon did not remain with its selected owner");
    result.loadout_paths++;
    {
        uint64_t source = game.crew[1].owned_equipment_mask;
        uint64_t destination = game.crew[2].owned_equipment_mask;
        if (game_inventory_transfer(
                &game, 1, 2, CHUM_INVENTORY_EQUIPMENT, 0, 1) !=
                GAME_EVENT_CONFIRM ||
            game.crew[1].owned_equipment_mask != source ||
            game.crew[2].owned_equipment_mask != destination)
            return fail_test(
                error, error_size,
                "equipped runner loadout transferred between owners");
    }
    result.ownership_rejections++;
    if (game_equip(&game, 1, CHUM_SLOT_ARMOR, 4))
        return fail_test(
            error, error_size,
            "runner equipped armor they do not own");
    result.ownership_rejections++;

    game_init(&game);
    game.credits = 1000;
    game.crew[0].skills[CHUM_SKILL_MAGIC] = 5;
    if (game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "spell ownership fixture could not open services");
    {
        uint32_t cipher_spells = game.crew[1].known_spell_mask;
        uint32_t patch_spells = game.crew[2].known_spell_mask;
        if (game_spell_learn(&game, 0, 1) != GAME_EVENT_REWARD ||
            (game.crew[0].known_spell_mask & spell_bit(1)) == 0u ||
            game.crew[0].active_spell != 1 ||
            game.crew[1].known_spell_mask != cipher_spells ||
            game.crew[2].known_spell_mask != patch_spells)
            return fail_test(
                error, error_size,
                "learned spell crossed runner ownership");
        result.loadout_paths++;
        if (game_spell_learn(&game, 0, 2) != GAME_EVENT_REWARD ||
            (game.crew[0].known_spell_mask & spell_bit(2)) == 0u ||
            game.crew[0].active_spell != 2 ||
            game.crew[1].known_spell_mask != cipher_spells ||
            game.crew[2].known_spell_mask != patch_spells)
            return fail_test(
                error, error_size,
                "second learned spell crossed runner ownership");
        result.loadout_paths++;
    }
    if (game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(
            error, error_size,
            "spell ownership fixture could not leave services");
    game.active_crew = 0;
    if (game_quick_action(
            &game, CHUM_QUICK_SPELL_CYCLE) != GAME_EVENT_CONFIRM ||
        game.crew[0].active_spell != 1)
        return fail_test(
            error, error_size,
            "spell-cycle quick action ignored runner ownership");
    result.quick_actions++;
    result.loadout_paths++;
    game.active_crew = 1;
    {
        uint32_t known = game.crew[1].known_spell_mask;
        int active = game.crew[1].active_spell;
        if (game_quick_action(
                &game, CHUM_QUICK_SPELL_CYCLE) !=
                GAME_EVENT_CONFIRM ||
            game.crew[1].known_spell_mask != known ||
            game.crew[1].active_spell != active)
            return fail_test(
                error, error_size,
                "runner selected a quick spell they do not own");
    }
    result.ownership_rejections++;
    game.active_crew = 0;
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size,
            "spell quick-action encounter did not start");
    game.active_crew = 0;
    game.crew[0].active_spell = 1;
    {
        int action_points = game.action_points;
        if (game_quick_action(
                &game, CHUM_QUICK_SPELL_CAST) == GAME_EVENT_NONE ||
            game.action_points != action_points - 2 ||
            game.crew[0].sustained_spell != 1)
            return fail_test(
                error, error_size,
                "spell-cast quick action did not use the selected loadout");
    }
    result.quick_actions++;
    if (game_quick_action(
            &game, CHUM_QUICK_SPELL_RELEASE) != GAME_EVENT_CONFIRM ||
        game.crew[0].sustained_spell != -1 ||
        game.crew[0].magic_barrier != 0)
        return fail_test(
            error, error_size,
            "spell-release quick action left a sustained loadout active");
    result.quick_actions++;

    game_init(&game);
    game.credits = 1000;
    if (game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "program ownership fixture could not open services");
    {
        uint32_t cipher_programs = game.crew[1].program_library_mask;
        uint32_t patch_programs = game.crew[2].program_library_mask;
        if (game_program_toggle(
                &game, 0, CHUM_PROGRAM_AEGIS) != GAME_EVENT_CONFIRM ||
            (game.crew[0].active_program_mask &
             program_bit(CHUM_PROGRAM_AEGIS)) != 0u)
            return fail_test(
                error, error_size,
                "owned program did not unload from the runner deck");
        result.loadout_paths++;
        if (game_program_toggle(
                &game, 0, CHUM_PROGRAM_PROBE) != GAME_EVENT_CONFIRM ||
            (game.crew[0].active_program_mask &
             program_bit(CHUM_PROGRAM_PROBE)) != 0u)
            return fail_test(
                error, error_size,
                "second owned program did not unload from the runner deck");
        result.loadout_paths++;
        if (game_program_toggle(
                &game, 0, CHUM_PROGRAM_SPIKE) != GAME_EVENT_REWARD ||
            (game.crew[0].program_library_mask &
             program_bit(CHUM_PROGRAM_SPIKE)) == 0u ||
            (game.crew[0].active_program_mask &
             program_bit(CHUM_PROGRAM_SPIKE)) == 0u ||
            game.crew[1].program_library_mask != cipher_programs ||
            game.crew[2].program_library_mask != patch_programs)
            return fail_test(
                error, error_size,
                "program license crossed runner ownership");
        result.loadout_paths++;
    }

    game_init(&game);
    game.active_crew = 0;
    game.crew[0].owned_equipment_mask |=
        equipment_bit(1) | equipment_bit(3);
    if (game_quick_action(
            &game, CHUM_QUICK_WEAPON_CYCLE) != GAME_EVENT_CONFIRM ||
        game.crew[0].weapon_id != 1)
        return fail_test(
            error, error_size,
            "weapon-cycle quick action ignored owned equipment");
    result.quick_actions++;
    result.loadout_paths++;
    if (game_quick_action(
            &game, CHUM_QUICK_ARMOR_CYCLE) != GAME_EVENT_CONFIRM ||
        game.crew[0].armor_id != 3)
        return fail_test(
            error, error_size,
            "armor-cycle quick action ignored owned equipment");
    result.quick_actions++;
    result.loadout_paths++;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.matrix_operator != 1)
        return fail_test(
            error, error_size,
            "program quick-action Matrix fixture did not start");
    game.crew[1].active_program_mask &=
        ~program_bit(CHUM_PROGRAM_SLEAZE);
    {
        int action_points = game.matrix_ap;
        uint32_t library = game.crew[1].program_library_mask;
        if (game_quick_action(
                &game, CHUM_QUICK_PROGRAM_SLEAZE) !=
                GAME_EVENT_CONFIRM ||
            game.matrix_ap != action_points ||
            game.crew[1].program_library_mask != library)
            return fail_test(
                error, error_size,
                "inactive program quick action bypassed runner loadout");
    }
    result.ownership_rejections++;
    game.crew[1].active_program_mask |=
        program_bit(CHUM_PROGRAM_SLEAZE);
    game.trace = 20;
    if (game_quick_action(
            &game, CHUM_QUICK_PROGRAM_SPOOF) == GAME_EVENT_NONE ||
        game.matrix_program != CHUM_PROGRAM_SPOOF ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPOOF] <= 0)
        return fail_test(
            error, error_size,
            "Spoof quick action did not execute the operator loadout");
    result.quick_actions++;
    if (game_quick_action(
            &game, CHUM_QUICK_PROGRAM_SLEAZE) == GAME_EVENT_NONE ||
        game.matrix_program != CHUM_PROGRAM_SLEAZE ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SLEAZE] <= 0)
        return fail_test(
            error, error_size,
            "Sleaze quick action did not execute the operator loadout");
    result.quick_actions++;
    game.matrix_ice_id = CHUM_ICE_BLACK;
    game.matrix_ice_hp = 100;
    if (game_quick_action(
            &game, CHUM_QUICK_PROGRAM_SPIKE) == GAME_EVENT_NONE ||
        game.matrix_program != CHUM_PROGRAM_SPIKE ||
        game.matrix_ice_hp >= 100 ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPIKE] <= 0)
        return fail_test(
            error, error_size,
            "Spike quick action did not execute the operator loadout");
    result.quick_actions++;

    game_init(&game);
    game.crew[0].inventory[1] = 3;
    game.crew[0].ammo[1] = 5;
    game.crew[0].owned_equipment_mask |= equipment_bit(1);
    game.crew[0].known_spell_mask = spell_bit(1) | spell_bit(2);
    game.crew[0].active_spell = 2;
    game.crew[0].program_library_mask |= program_bit(CHUM_PROGRAM_SPIKE);
    game.crew[0].active_program_mask =
        program_bit(CHUM_PROGRAM_SPOOF) |
        program_bit(CHUM_PROGRAM_SPIKE);
    game.crew[1].known_spell_mask = spell_bit(3);
    game.crew[1].active_spell = 3;
    game.crew[1].active_program_mask =
        program_bit(CHUM_PROGRAM_SLEAZE) |
        program_bit(CHUM_PROGRAM_AEGIS);
    game.crew[2].known_spell_mask = spell_bit(0) | spell_bit(4);
    game.crew[2].active_spell = 4;
    if (!game_validate(&game, error, error_size) ||
        game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "runner loadouts did not round-trip canonically");
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        const chum_crew_member *expected = &game.crew[owner];
        const chum_crew_member *actual = &restored.crew[owner];
        if (memcmp(
                expected->inventory, actual->inventory,
                sizeof expected->inventory) != 0 ||
            memcmp(
                expected->ammo, actual->ammo,
                sizeof expected->ammo) != 0 ||
            memcmp(
                expected->weapon_ammo, actual->weapon_ammo,
                sizeof expected->weapon_ammo) != 0 ||
            expected->owned_equipment_mask !=
                actual->owned_equipment_mask ||
            expected->weapon_id != actual->weapon_id ||
            expected->armor_id != actual->armor_id ||
            expected->cyberware_id != actual->cyberware_id ||
            expected->deck_id != actual->deck_id ||
            expected->known_spell_mask != actual->known_spell_mask ||
            expected->active_spell != actual->active_spell ||
            expected->program_library_mask !=
                actual->program_library_mask ||
            expected->active_program_mask !=
                actual->active_program_mask)
            return fail_test(
                error, error_size,
                "save reassigned a runner-owned loadout");
    }
    result.roundtrips++;

    if (result.runners != CHUM_CREW_COUNT ||
        result.ownership_families != 8 ||
        result.transfer_paths != 4 ||
        result.loadout_paths != 9 ||
        result.quick_actions != 8 ||
        result.ownership_rejections != 4 ||
        result.roundtrips != 1)
        return fail_test(
            error, error_size,
            "runner loadout acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool resolve_scripted_encounter(game_state *game)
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
            for (y = 0; y < CHUM_BATTLE_ROWS; ++y)
                for (x = 0; x < CHUM_BATTLE_COLUMNS; ++x)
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
                if (game_back(game) == GAME_EVENT_NONE)
                    return false;
            } else {
                return false;
            }
        } else if (!target_in_weapon_range(game, actor, enemy, 0)) {
            if (!move_active_toward_target(game)) return false;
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

static bool route_world_to(game_state *game, char wanted)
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

static bool travel_to_area(game_state *game, int target_area)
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

static bool route_matrix_objective(game_state *game)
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

static bool complete_matrix_objective_script(game_state *game)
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

static bool place_world_adjacent_to(game_state *game, char wanted,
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

static bool setup_site_kit_fixture(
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

static bool setup_infiltration_fixture(
    game_state *game, int *move_x, int *move_y)
{
    return setup_site_kit_fixture(
        game, CHUM_FACILITY_BATTLEFIELD, move_x, move_y);
}

static bool find_matrix_objective(const game_state *game,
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
    game.crew[game.active_crew].battle_x = 6;
    game.crew[game.active_crew].battle_y = 2;
    if (game_tactical_action(&game, CHUM_ACTION_INTERACT) ==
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
    game.crew[game.active_crew].battle_x = 5;
    game.crew[game.active_crew].battle_y = 0;
    hp_before = game.crew[game.active_crew].hp;
    if (game_move(&game, 1, 0) == GAME_EVENT_NONE ||
        game.crew[game.active_crew].hp != hp_before - 8 ||
        game.crew[game.active_crew].status != CHUM_STATUS_BURNING)
        return fail_test(
            error, error_size,
            "battlefield hazard did not apply visible persistent damage");
    game.crew[game.active_crew].battle_x = 4;
    game.crew[game.active_crew].battle_y = 1;
    game.crew[game.active_crew].attributes[CHUM_ATTRIBUTE_REFLEX] = 8;
    game.crew[game.active_crew].skills[CHUM_SKILL_SECURITY] = 8;
    game.action_points = 3;
    if (game_tactical_action(&game, CHUM_ACTION_INTERACT) ==
            GAME_EVENT_NONE ||
        !game.sensors_disabled || !game.facility_door_open ||
        game.reinforcement_timer != 0 ||
        !battle_tile_open(&game, 7, 1))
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
    companion_posture_phase(&hold);
    companion_posture_phase(&follow);
    companion_posture_phase(&aggressive);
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
    if (game_back(&game) == GAME_EVENT_NONE ||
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
    if (game_back(&game) == GAME_EVENT_NONE ||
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
    if (game_back(&game) == GAME_EVENT_NONE ||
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
        game.enemies[0].x = 4;
        game.enemies[0].y = 3;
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
            game.enemies[0].x >= CHUM_BATTLE_COLUMNS ||
            game.enemies[0].y < 0 ||
            game.enemies[0].y >= CHUM_BATTLE_ROWS ||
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
    game->crew[0].battle_x = 1;
    game->crew[0].battle_y = 3;
    game->crew[0].hp = game->crew[0].max_hp;
    game->crew[0].attributes[CHUM_ATTRIBUTE_POWER] = CHUM_ATTRIBUTE_MAX;
    game->crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = CHUM_ATTRIBUTE_MAX;
    game->crew[0].skills[CHUM_SKILL_FIREARMS] = CHUM_SKILL_MAX;
    game->crew[0].skills[CHUM_SKILL_CLOSE_COMBAT] = CHUM_SKILL_MAX;
    game->crew[0].weapon_ammo[game->crew[0].weapon_id] = 3;
    game->crew[0].inventory[1] = 0;
    game->crew[1].battle_x = 0;
    game->crew[1].battle_y = 0;
    game->crew[2].battle_x = 0;
    game->crew[2].battle_y = 6;
    for (index = 0; index < game->enemy_count; ++index) {
        game->enemies[index] = (chum_enemy){
            0, archetype->hp, archetype->hp, archetype->armor,
            CHUM_STATUS_CLEAR,
            index == 0 ? 5 : 8,
            index == 0 ? 3 : (index == 1 ? 1 : 5),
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
    game.enemies[0].x = 2;
    game.enemies[0].y = 3;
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
    game.enemies[0].x = 5;
    game.enemies[0].y = 3;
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
    game.enemies[0].x = 5;
    game.enemies[0].y = 3;
    game.enemies[1].x = 5;
    game.enemies[1].y = 2;
    game.enemies[2].x = 6;
    game.enemies[2].y = 3;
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
    game.crew[1].battle_x = 4;
    game.crew[1].battle_y = 3;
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
    game.enemies[0].x = 2;
    game.enemies[0].y = 3;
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

bool game_combat_cadence_selftest(
    char *error, size_t error_size,
    chum_combat_cadence_report *report)
{
    static const game_battle_speed speeds[] = {
        GAME_BATTLE_SPEED_DELIBERATE,
        GAME_BATTLE_SPEED_NORMAL,
        GAME_BATTLE_SPEED_FAST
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

    if (result.update_hz != 30 ||
        result.phase_ticks != 24 ||
        result.idle_phases != 1 ||
        result.deterministic_pairs != 1 ||
        result.pause_checks != 1 ||
        result.resume_checks != 1 ||
        result.action_point_bridges != 2 ||
        result.speed_profiles != 3 ||
        result.canonical_roundtrips != 1)
        return fail_test(
            error, error_size,
            "combat cadence acceptance coverage is incomplete");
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
        result.footprint_checks != 2 ||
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
    game.crew[game.active_crew].battle_x = 6;
    game.crew[game.active_crew].battle_y = 2;
    if (game_tactical_action(&game, CHUM_ACTION_INTERACT) ==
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
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    chum_facility_route expected_route;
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
    switch (route) {
    case CHUM_SITE_ROUTE_QUIET:
        expected_route = CHUM_FACILITY_UNNOTICED;
        if (game_toggle_stealth(&game) == GAME_EVENT_NONE ||
            game_move(&game, move_x, move_y) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "content-breadth quiet site route failed");
        break;
    case CHUM_SITE_ROUTE_LOUD:
        expected_route = CHUM_FACILITY_TACTICAL;
        if (game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER ||
            !resolve_scripted_encounter(&game))
            return fail_test(
                error, error_size,
                "content-breadth loud site route failed");
        break;
    case CHUM_SITE_ROUTE_TECHNICAL:
        expected_route = CHUM_FACILITY_TECHNICAL;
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
        const chum_mission *mission = game_content_mission(site_id);
        const chum_matrix_system *system =
            mission ? game_content_matrix_system(
                mission->matrix_system_id) : NULL;
        const chum_matrix_objective *objective =
            system ? game_content_matrix_objective(
                system->objective_id) : NULL;
        int required_program =
            objective ? (int)objective->required_effect : -1;
        expected_route = CHUM_FACILITY_MATRIX_ASSISTED;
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
        game.facility_route != expected_route ||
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
    if (!game_validate(&game, error, error_size))
        return false;
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0 ||
        restored.mission_id != site_id ||
        restored.facility_route != expected_route ||
        !restored.facility_objective_secured)
        return fail_test(
            error, error_size,
            "content-breadth site route roundtrip is not canonical");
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

static bool matrix_test_enter(game_state *game)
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
            game_special_feedback_outcome_name(
                CHUM_SPECIAL_RESISTED), "RESISTED") != 0 ||
        strcmp(
            game_special_feedback_outcome_name(
                CHUM_SPECIAL_BLOCKED), "BLOCKED") != 0)
        return fail_test(
            error, error_size,
            "color-independent semantic labels are incomplete");
    result.semantic_markers = 3;
    result.render_fixtures = 5;

    if (result.spell_states != 3 ||
        result.force_checks != 3 ||
        result.resistance_checks != 2 ||
        result.drain_checks != 3 ||
        result.cyberware_activations != 3 ||
        result.cooldown_states != 2 ||
        result.audio_routes != 6 ||
        result.semantic_markers != 3 ||
        result.reduced_modes != 2 ||
        result.render_fixtures != 5)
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
            game.facility_alert < CHUM_ALERT_ALARMED)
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
            chum_program required =
                (chum_program)objective->required_effect;
            game.crew[game.matrix_operator].active_program_mask =
                program_bit((int)required);
            game.crew[game.matrix_operator].
                program_cooldown[(int)required] = 0;
            if (game_matrix_action(&game, required) !=
                    GAME_EVENT_MATRIX_SUCCESS ||
                game.facility_alert < CHUM_ALERT_ALARMED)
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

static bool prepare_dialogue_test_fixture(
    game_state *game, int dialogue_id, bool high_social,
    bool has_callback, bool has_escrow)
{
    const chum_area *area;
    const chum_dialogue *dialogue;
    if (!game) return false;
    game_init(game);
    dialogue = game_content_dialogue(dialogue_id);
    if (!dialogue) return false;
    game->mission_stage = dialogue_id;
    game->area_id = dialogue->area_id;
    area = game_content_area(game->area_id);
    if (!area) return false;
    game->player_x = area->entry_x;
    game->player_y = area->entry_y;
    game->map_mask =
        UINT32_C(1) |
        (UINT32_C(1) << (unsigned int)game->area_id);
    game->mode = GAME_MODE_DIALOGUE;
    game->dialogue_id = dialogue_id;
    game->dialogue_cursor = 0;
    game->crew[game->active_crew].skills[CHUM_SKILL_SOCIAL] =
        high_social ?
        minimum_int(
            CHUM_SKILL_MAX,
            game->crew[game->active_crew].
                attributes[CHUM_ATTRIBUTE_PRESENCE] + 1) : 0;
    if (has_escrow)
        game->key_item_mask |=
            UINT32_C(1) << 5u;
    if (has_callback) {
        int prior_dialogue = dialogue_id - 1;
        game->dialogue_flags |=
            UINT32_C(1) << (unsigned int)prior_dialogue;
        record_dialogue_choice(game, prior_dialogue, 0);
    }
    return game_validate(game, NULL, 0u);
}

bool game_dialogue_selftest(char *error, size_t error_size)
{
    const int dialogue_id = 6;
    const int prior_dialogue = 5;
    const int passenger_dialogue_id = 7;
    const int passenger_prior_dialogue = 1;
    const int repair_dialogue_id = 8;
    const int repair_prior_dialogue = 3;
    const int choir_dialogue_id = 9;
    const int names_dialogue_id = 10;
    const int finale_dialogue_id = 11;
    const int escrow_id = 5;
    const int order_id = 6;
    const int clue_id = 8;
    const int passenger_clue_id = 9;
    const int repair_clue_id = 10;
    const int choir_clue_id = 11;
    const int names_clue_id = 12;
    const int finale_clue_id = 13;
    const int tones_id = 9;
    const int free_runners = CHUM_FACTION_COUNT - 1;
    const int kestrel = 1;
    const int signal_union = 2;
    const chum_dialogue *dialogue = game_content_dialogue(dialogue_id);
    const chum_dialogue *passenger_dialogue =
        game_content_dialogue(passenger_dialogue_id);
    const chum_dialogue *repair_dialogue =
        game_content_dialogue(repair_dialogue_id);
    const chum_dialogue *choir_dialogue =
        game_content_dialogue(choir_dialogue_id);
    const chum_dialogue *names_dialogue =
        game_content_dialogue(names_dialogue_id);
    const chum_dialogue *finale_dialogue =
        game_content_dialogue(finale_dialogue_id);
    const chum_dialogue_choice *publish;
    const chum_dialogue_choice *leverage;
    const chum_dialogue_choice *break_order;
    chum_dialogue_choice paid_fixture;
    game_state low;
    game_state gated;
    game_state published;
    game_state broken;
    game_state conflict;
    game_state legacy;
    game_state migrated;
    game_state callback;
    game_state knowledge;
    game_state knowledge_restored;
    game_state passenger;
    game_state repair;
    game_state choir;
    game_state names;
    game_state sold;
    game_state sold_restored;
    game_state ending;
    chum_contract contract_before;
    uint8_t payload[GAME_SAVE_BYTES];
    uint8_t legacy_payload[GAME_SAVE_BYTES];
    char reason[32];
    int faction_before[CHUM_FACTION_COUNT];
    int contact_before[CHUM_CONTACT_COUNT];
    int loyalty_before[CHUM_CREW_COUNT];
    int credits_before;
    int publish_score;
    uint32_t dialogue_flags_before;
    uint32_t consequence_flags_before;
    uint32_t choice_history_before;
    uint32_t clue_mask_before;
    uint32_t contact_mask_before;
    uint32_t key_item_mask_before;
    uint32_t contract_serial_before;
    int index;

    if (!dialogue || dialogue->choice_count != 3u ||
        !passenger_dialogue ||
        passenger_dialogue->choice_count != 3u ||
        passenger_dialogue->area_id != 1 ||
        !repair_dialogue ||
        repair_dialogue->choice_count != 3u ||
        repair_dialogue->area_id != 3 ||
        !choir_dialogue ||
        choir_dialogue->choice_count != 3u ||
        choir_dialogue->area_id != 7 ||
        !names_dialogue ||
        names_dialogue->choice_count != 3u ||
        names_dialogue->area_id != 7 ||
        !finale_dialogue ||
        finale_dialogue->choice_count != 4u ||
        finale_dialogue->area_id != 7)
        return fail_test(
            error, error_size,
            "authored three-route dialogue fixture is missing");
    publish = &dialogue->choices[0];
    leverage = &dialogue->choices[1];
    break_order = &dialogue->choices[2];

    if (!prepare_dialogue_test_fixture(
            &low, dialogue_id, false, false, true))
        return fail_test(error, error_size,
                         "low-social dialogue fixture is invalid");
    publish_score = game_dialogue_choice_score(&low, publish);
    if (publish_score >= publish->difficulty ||
        game_dialogue_choice_available(
            &low, publish, reason, sizeof reason) ||
        strcmp(reason, "SKILL TOO LOW") != 0 ||
        game_dialogue_select(&low, 0) == GAME_EVENT_NONE ||
        strstr(low.message, "SKILL TOO LOW") == NULL)
        return fail_test(
            error, error_size,
            "social gate did not expose score and readable failure");

    credits_before = low.credits;
    dialogue_flags_before = low.dialogue_flags;
    consequence_flags_before = low.consequence_flags;
    choice_history_before = low.dialogue_choice_history;
    clue_mask_before = low.clue_mask;
    contact_mask_before = low.contact_mask;
    key_item_mask_before = low.key_item_mask;
    contract_serial_before = low.contract_serial;
    contract_before = low.story_contract;
    (void)memcpy(faction_before, low.faction_reputation,
                 sizeof faction_before);
    (void)memcpy(contact_before, low.contact_reputation,
                 sizeof contact_before);
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        loyalty_before[index] = low.crew[index].loyalty;
    if (game_dialogue_choose(&low, 0) != GAME_EVENT_CONFIRM ||
        low.credits != credits_before ||
        low.dialogue_flags != dialogue_flags_before ||
        low.consequence_flags != consequence_flags_before ||
        low.dialogue_choice_history != choice_history_before ||
        low.clue_mask != clue_mask_before ||
        low.contact_mask != contact_mask_before ||
        low.key_item_mask != key_item_mask_before ||
        low.contract_serial != contract_serial_before ||
        memcmp(&low.story_contract, &contract_before,
               sizeof contract_before) != 0 ||
        memcmp(low.faction_reputation, faction_before,
               sizeof faction_before) != 0 ||
        memcmp(low.contact_reputation, contact_before,
               sizeof contact_before) != 0)
        return fail_test(
            error, error_size,
            "unavailable dialogue route mutated campaign state");
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (low.crew[index].loyalty != loyalty_before[index])
            return fail_test(
                error, error_size,
                "unavailable dialogue route mutated loyalty");

    if (!prepare_dialogue_test_fixture(
            &gated, dialogue_id, true, false, false) ||
        game_dialogue_choice_available(
            &gated, publish, reason, sizeof reason) ||
        strcmp(reason, "KEY ITEM MISSING") != 0)
        return fail_test(error, error_size,
                         "key-item dialogue condition did not gate");
    gated.key_item_mask |=
        UINT32_C(1) << (unsigned int)escrow_id;
    if (game_dialogue_choice_available(
            &gated, leverage, reason, sizeof reason) ||
        strcmp(reason, "PRIOR CHOICE LOCKED") != 0)
        return fail_test(error, error_size,
                         "prior-choice callback did not gate");
    paid_fixture = *break_order;
    paid_fixture.credit_delta = -100;
    if (game_dialogue_choice_available(
            &gated, &paid_fixture, reason, sizeof reason) ||
        strcmp(reason, "CREDITS TOO LOW") != 0)
        return fail_test(error, error_size,
                         "payment affordability condition did not gate");

    if (!prepare_dialogue_test_fixture(
            &published, dialogue_id, true, false, true))
        return fail_test(error, error_size,
                         "publish-route fixture is invalid");
    credits_before = published.credits;
    loyalty_before[0] = published.crew[0].loyalty;
    if (!game_dialogue_choice_available(
            &published, publish, reason, sizeof reason) ||
        game_dialogue_choice_score(&published, publish) <= publish_score ||
        game_dialogue_choose(&published, 0) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(&published, dialogue_id) != 0 ||
        published.mission_id != dialogue_id ||
        published.mission_phase != 1 ||
        published.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        published.story_contract.target_area !=
            game_content_mission(dialogue_id)->target_area ||
        published.credits != credits_before ||
        (published.key_item_mask &
         (UINT32_C(1) << (unsigned int)escrow_id)) != 0u ||
        (published.key_item_mask &
         (UINT32_C(1) << (unsigned int)order_id)) == 0u ||
        (published.clue_mask &
         (UINT32_C(1) << (unsigned int)clue_id)) == 0u ||
        published.faction_reputation[free_runners] != 2 ||
        published.contact_reputation[0] != 1 ||
        published.crew[0].loyalty != loyalty_before[0] + 3 ||
        (published.consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u ||
        game_contract_complete_story(
            &published, publish->outcome) < 0 ||
        published.story_contract.state != CHUM_CONTRACT_SETTLED ||
        published.story_contract.outcome != CHUM_OUTCOME_ALTERNATE)
        return fail_test(
            error, error_size,
            "social/item/contact/contract dialogue route failed");

    if (!prepare_dialogue_test_fixture(
            &broken, dialogue_id, false, false, false) ||
        !game_dialogue_choice_available(
            &broken, break_order, reason, sizeof reason))
        return fail_test(error, error_size,
                         "unconditional dialogue route is unavailable");
    loyalty_before[0] = broken.crew[0].loyalty;
    if (game_dialogue_choose(&broken, 2) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(&broken, dialogue_id) != 2 ||
        broken.faction_reputation[kestrel] != -2 ||
        broken.crew[0].loyalty != loyalty_before[0] + 1 ||
        (broken.consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) == 0u ||
        game_contract_complete_story(
            &broken, break_order->outcome) < 0 ||
        broken.story_contract.outcome != CHUM_OUTCOME_LOUD)
        return fail_test(error, error_size,
                         "unconditional consequence route failed");

    if (!prepare_dialogue_test_fixture(
            &conflict, dialogue_id, false, false, false) ||
        !game_contract_begin_story(&conflict, 0) ||
        game_save_encode(&conflict, payload) != GAME_SAVE_BYTES ||
        game_dialogue_choose(&conflict, 2) != GAME_EVENT_CONFIRM ||
        game_save_encode(&conflict, legacy_payload) != GAME_SAVE_BYTES ||
        memcmp(payload, legacy_payload, sizeof payload) != 0 ||
        conflict.mode != GAME_MODE_DIALOGUE ||
        conflict.dialogue_id != dialogue_id)
        return fail_test(
            error, error_size,
            "contract conflict did not roll dialogue effects back");

    game_init(&legacy);
    legacy.mission_stage = dialogue_id;
    legacy.dialogue_flags |=
        UINT32_C(1) << (unsigned int)prior_dialogue;
    record_dialogue_choice(&legacy, prior_dialogue, 0);
    legacy.cinematic_seen_mask = UINT32_C(1);
    legacy.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    if (game_save_encode(&legacy, legacy_payload) != GAME_SAVE_BYTES)
        return fail_test(error, error_size,
                         "callback migration fixture did not encode");
    collapse_current_contact_reputation(legacy_payload);
    put_u32(legacy_payload + 4u, GAME_V11_VERSION);
    (void)memset(
        legacy_payload + GAME_V11_STATE_BYTES, 0,
        GAME_SAVE_BYTES - GAME_V11_STATE_BYTES);
    if (!game_save_decode(
            &migrated, legacy_payload, sizeof legacy_payload) ||
        game_dialogue_recorded_choice(&migrated, prior_dialogue) != 0 ||
        game_open_terminal(&migrated) == GAME_EVENT_NONE ||
        game_back(&migrated) == GAME_EVENT_NONE ||
        game_open_journal(&migrated) == GAME_EVENT_NONE ||
        game_back(&migrated) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "legacy choice callback did not survive mode transitions");
    game_advance_campaign_time(&migrated, 3);
    if (game_save_encode(&migrated, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&callback, payload, sizeof payload) ||
        game_dialogue_recorded_choice(&callback, prior_dialogue) != 0)
        return fail_test(
            error, error_size,
            "migrated choice callback did not survive v15 round trip");
    callback.area_id = dialogue->area_id;
    callback.player_x =
        game_content_area(callback.area_id)->entry_x;
    callback.player_y =
        game_content_area(callback.area_id)->entry_y;
    callback.map_mask |=
        UINT32_C(1) << (unsigned int)callback.area_id;
    callback.key_item_mask |=
        UINT32_C(1) << (unsigned int)escrow_id;
    callback.mode = GAME_MODE_DIALOGUE;
    callback.dialogue_id = dialogue_id;
    callback.dialogue_cursor = 1;
    credits_before = callback.credits;
    loyalty_before[0] = callback.crew[0].loyalty;
    if (!game_dialogue_choice_available(
            &callback, leverage, reason, sizeof reason) ||
        game_dialogue_confirm(&callback) != GAME_EVENT_REWARD ||
        game_dialogue_recorded_choice(&callback, dialogue_id) != 1 ||
        callback.credits != credits_before + 25 ||
        callback.faction_reputation[kestrel] != 1 ||
        callback.crew[0].loyalty != loyalty_before[0] - 2 ||
        (callback.key_item_mask &
         (UINT32_C(1) << (unsigned int)escrow_id)) == 0u ||
        (callback.key_item_mask &
         (UINT32_C(1) << (unsigned int)order_id)) == 0u ||
        (callback.consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u ||
        game_contract_complete_story(
            &callback, leverage->outcome) < 0 ||
        callback.story_contract.outcome != CHUM_OUTCOME_QUIET)
        return fail_test(
            error, error_size,
            "payment/callback dialogue route failed after migration");

    game_init(&knowledge);
    knowledge.player_x = 4;
    knowledge.player_y = 1;
    if (game_action(&knowledge) == GAME_EVENT_NONE ||
        knowledge.mode != GAME_MODE_DIALOGUE ||
        game_dialogue_choose(&knowledge, 0) == GAME_EVENT_NONE ||
        game_save_encode(&knowledge, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &knowledge_restored, payload, sizeof payload) ||
        (knowledge_restored.clue_mask & UINT32_C(1)) == 0u ||
        (knowledge_restored.contact_mask & UINT32_C(2)) == 0u ||
        (knowledge_restored.map_mask & UINT32_C(4)) == 0u ||
        !game_contact_available(&knowledge_restored, 1))
        return fail_test(
            error, error_size,
            "clue did not persist its contact and destination unlocks");

    game_init(&passenger);
    passenger.mission_stage = passenger_dialogue_id;
    passenger.area_id = passenger_dialogue->area_id;
    passenger.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    passenger.player_x =
        game_content_area(passenger.area_id)->entry_x;
    passenger.player_y =
        game_content_area(passenger.area_id)->entry_y;
    passenger.active_crew = 1;
    passenger.crew[1].attributes[CHUM_ATTRIBUTE_LOGIC] =
        CHUM_ATTRIBUTE_MAX;
    passenger.crew[1].skills[CHUM_SKILL_MATRIX] = CHUM_SKILL_MAX;
    if (!route_world_to(&passenger, 'N') ||
        game_action(&passenger) == GAME_EVENT_NONE ||
        passenger.mode != GAME_MODE_DIALOGUE ||
        passenger.dialogue_id != passenger_dialogue_id ||
        game_dialogue_choice_available(
            &passenger, &passenger_dialogue->choices[1],
            reason, sizeof reason) ||
        strcmp(reason, "PRIOR CHOICE LOCKED") != 0)
        return fail_test(
            error, error_size,
            "revisited district did not expose its authored contact gate");
    passenger.dialogue_flags |=
        UINT32_C(1) << (unsigned int)passenger_prior_dialogue;
    record_dialogue_choice(
        &passenger, passenger_prior_dialogue, 0);
    loyalty_before[1] = passenger.crew[1].loyalty;
    if (!game_dialogue_choice_available(
            &passenger, &passenger_dialogue->choices[1],
            reason, sizeof reason) ||
        game_dialogue_choose(&passenger, 1) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(
            &passenger, passenger_dialogue_id) != 1 ||
        passenger.mission_id != passenger_dialogue_id ||
        passenger.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        passenger.story_contract.target_area != 1 ||
        passenger.faction_reputation[signal_union] != 2 ||
        passenger.contact_reputation[1] != 2 ||
        passenger.crew[1].loyalty != loyalty_before[1] + 3 ||
        (passenger.clue_mask &
         (UINT32_C(1) << (unsigned int)passenger_clue_id)) == 0u)
        return fail_test(
            error, error_size,
            "selective passenger restoration route failed");

    game_init(&repair);
    repair.mission_stage = repair_dialogue_id;
    repair.area_id = repair_dialogue->area_id;
    repair.player_x = game_content_area(repair.area_id)->entry_x;
    repair.player_y = game_content_area(repair.area_id)->entry_y;
    repair.map_mask =
        (UINT32_C(1) << (CHUM_DISTRICT_COUNT - 1)) - UINT32_C(1);
    repair.active_crew = 2;
    repair.credits = 100;
    repair.crew[2].attributes[CHUM_ATTRIBUTE_REFLEX] =
        CHUM_ATTRIBUTE_MAX;
    repair.crew[2].skills[CHUM_SKILL_SECURITY] = CHUM_SKILL_MAX;
    sync_member_derived(&repair.crew[2], true);
    repair.dialogue_flags |=
        UINT32_C(1) << (unsigned int)repair_prior_dialogue;
    record_dialogue_choice(&repair, repair_prior_dialogue, 0);
    repair.mode = GAME_MODE_DIALOGUE;
    repair.dialogue_id = repair_dialogue_id;
    repair.dialogue_cursor = 2;
    credits_before = repair.credits;
    loyalty_before[2] = repair.crew[2].loyalty;
    if (!game_dialogue_choice_available(
            &repair, &repair_dialogue->choices[2],
            reason, sizeof reason) ||
        game_dialogue_confirm(&repair) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(
            &repair, repair_dialogue_id) != 2 ||
        repair.credits != credits_before - 60 ||
        repair.mission_id != repair_dialogue_id ||
        repair.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        repair.story_contract.target_area != 3 ||
        repair.faction_reputation[0] != 2 ||
        repair.contact_reputation[3] != 2 ||
        repair.crew[2].loyalty != loyalty_before[2] + 3 ||
        (repair.clue_mask &
         (UINT32_C(1) << (unsigned int)repair_clue_id)) == 0u ||
        (repair.map_mask &
         (UINT32_C(1) << (CHUM_DISTRICT_COUNT - 1))) == 0u)
        return fail_test(
            error, error_size,
            "allied manual-controller route failed");

    game_init(&choir);
    choir.mission_stage = choir_dialogue_id;
    choir.area_id = choir_dialogue->area_id;
    choir.player_x = game_content_area(choir.area_id)->entry_x;
    choir.player_y = game_content_area(choir.area_id)->entry_y;
    choir.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    choir.active_crew = 1;
    choir.mode = GAME_MODE_DIALOGUE;
    choir.dialogue_id = choir_dialogue_id;
    choir.dialogue_cursor = 2;
    if (game_dialogue_choice_available(
            &choir, &choir_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "KEY ITEM MISSING") != 0)
        return fail_test(
            error, error_size,
            "Kestrel vault access did not require Field Order 71");
    choir.key_item_mask |=
        UINT32_C(1) << (unsigned int)order_id;
    credits_before = choir.credits;
    loyalty_before[1] = choir.crew[1].loyalty;
    if (!game_dialogue_choice_available(
            &choir, &choir_dialogue->choices[2],
            reason, sizeof reason) ||
        game_dialogue_confirm(&choir) != GAME_EVENT_REWARD ||
        game_dialogue_recorded_choice(
            &choir, choir_dialogue_id) != 2 ||
        choir.credits != credits_before + 80 ||
        choir.mission_id != choir_dialogue_id ||
        choir.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        choir.story_contract.target_area != 7 ||
        choir.faction_reputation[kestrel] != 2 ||
        choir.contact_reputation[7] != -2 ||
        choir.crew[1].loyalty != loyalty_before[1] - 3 ||
        (choir.clue_mask &
         (UINT32_C(1) << (unsigned int)choir_clue_id)) == 0u ||
        (choir.consequence_flags &
         (UINT32_C(1) << (unsigned int)choir_dialogue_id)) == 0u)
        return fail_test(
            error, error_size,
            "Kestrel outer-vault route failed");

    game_init(&names);
    names.mission_stage = names_dialogue_id;
    names.area_id = names_dialogue->area_id;
    names.player_x = game_content_area(names.area_id)->entry_x;
    names.player_y = game_content_area(names.area_id)->entry_y;
    names.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    names.active_crew = 1;
    names.crew[1].attributes[CHUM_ATTRIBUTE_LOGIC] =
        CHUM_ATTRIBUTE_MAX;
    names.crew[1].skills[CHUM_SKILL_MATRIX] = CHUM_SKILL_MAX;
    sync_member_derived(&names.crew[1], true);
    names.mode = GAME_MODE_DIALOGUE;
    names.dialogue_id = names_dialogue_id;
    names.dialogue_cursor = 2;
    names.credits = 80;
    if (game_dialogue_choice_available(
            &names, &names_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "CREDITS TOO LOW") != 0)
        return fail_test(
            error, error_size,
            "redacted release did not require technical funding");
    names.credits = 100;
    if (game_dialogue_choice_available(
            &names, &names_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "KEY ITEM MISSING") != 0)
        return fail_test(
            error, error_size,
            "redacted release did not require Crown access tones");
    names.key_item_mask |=
        UINT32_C(1) << (unsigned int)tones_id;
    credits_before = names.credits;
    loyalty_before[1] = names.crew[1].loyalty;
    if (!game_dialogue_choice_available(
            &names, &names_dialogue->choices[2],
            reason, sizeof reason) ||
        game_dialogue_confirm(&names) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(
            &names, names_dialogue_id) != 2 ||
        names.credits != credits_before - 90 ||
        names.mission_id != names_dialogue_id ||
        names.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        names.story_contract.target_area != 7 ||
        names.faction_reputation[signal_union] != 3 ||
        names.contact_reputation[7] != 3 ||
        names.crew[1].loyalty != loyalty_before[1] + 3 ||
        (names.clue_mask &
         (UINT32_C(1) << (unsigned int)names_clue_id)) == 0u ||
        (names.consequence_flags &
         (UINT32_C(1) << (unsigned int)names_dialogue_id)) != 0u)
        return fail_test(
            error, error_size,
            "redacted evidence release route failed");

    game_init(&sold);
    sold.mission_stage = finale_dialogue_id;
    sold.area_id = finale_dialogue->area_id;
    sold.player_x = game_content_area(sold.area_id)->entry_x;
    sold.player_y = game_content_area(sold.area_id)->entry_y;
    sold.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    sold.mode = GAME_MODE_DIALOGUE;
    sold.dialogue_id = finale_dialogue_id;
    sold.dialogue_cursor = 3;
    credits_before = sold.credits;
    loyalty_before[0] = sold.crew[0].loyalty;
    if (!game_dialogue_choice_available(
            &sold, &finale_dialogue->choices[3],
            reason, sizeof reason) ||
        game_dialogue_confirm(&sold) != GAME_EVENT_REWARD ||
        game_dialogue_recorded_choice(
            &sold, finale_dialogue_id) != 3 ||
        sold.credits != credits_before + 500 ||
        sold.mission_id != finale_dialogue_id ||
        sold.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        sold.story_contract.target_area != 7 ||
        sold.faction_reputation[kestrel] != 5 ||
        sold.contact_reputation[7] != -5 ||
        sold.crew[0].loyalty !=
            maximum_int(0, loyalty_before[0] - 5) ||
        (sold.clue_mask &
         (UINT32_C(1) << (unsigned int)finale_clue_id)) == 0u ||
        (sold.dialogue_flags &
         (UINT32_C(1) << (unsigned int)finale_dialogue_id)) == 0u ||
        (sold.consequence_flags &
         (UINT32_C(1) << (unsigned int)finale_dialogue_id)) == 0u ||
        game_save_encode(&sold, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&sold_restored, payload, sizeof payload) ||
        game_dialogue_recorded_choice(
            &sold_restored, finale_dialogue_id) != 3)
        return fail_test(
            error, error_size,
            "fourth finale route or its save encoding failed");
    sold_restored.mission_stage = CHUM_MISSION_COUNT;
    sold_restored.mission_flags |=
        UINT32_C(1) << (CHUM_MISSION_COUNT - 1);
    if (finale_ending_cinematic(&sold_restored) !=
            CHUM_CINEMATIC_PRICE_OF_FRIENDS)
        return fail_test(
            error, error_size,
            "Kestrel settlement did not select its ending");

    game_init(&ending);
    ending.mission_stage = CHUM_MISSION_COUNT;
    ending.mission_flags |=
        UINT32_C(1) << (CHUM_MISSION_COUNT - 1);
    ending.crew[0].loyalty = 7;
    ending.crew[1].loyalty = 7;
    ending.crew[2].loyalty = 7;
    record_dialogue_choice(&ending, names_dialogue_id, 2);
    record_dialogue_choice(&ending, finale_dialogue_id, 1);
    if (finale_ending_cinematic(&ending) !=
            CHUM_CINEMATIC_NO_ONE_IS_BAIT)
        return fail_test(
            error, error_size,
            "redacted high-trust settlement did not select hopeful ending");
    ending.crew[2].loyalty = 6;
    if (finale_ending_cinematic(&ending) !=
            CHUM_CINEMATIC_GLASS_HARBOR)
        return fail_test(
            error, error_size,
            "low-trust rebuild did not select audited ending");
    record_dialogue_choice(&ending, finale_dialogue_id, 0);
    if (finale_ending_cinematic(&ending) != CHUM_CINEMATIC_BREAKWATER)
        return fail_test(
            error, error_size,
            "core destruction did not select Breakwater ending");
    record_dialogue_choice(&ending, finale_dialogue_id, 2);
    if (finale_ending_cinematic(&ending) !=
            CHUM_CINEMATIC_GLASS_HARBOR)
        return fail_test(
            error, error_size,
            "public transfer did not select Glass Harbor ending");

    if (!game_validate(&published, error, error_size) ||
        !game_validate(&broken, error, error_size) ||
        !game_validate(&callback, error, error_size) ||
        !game_validate(&knowledge_restored, error, error_size) ||
        !game_validate(&passenger, error, error_size) ||
        !game_validate(&repair, error, error_size) ||
        !game_validate(&choir, error, error_size) ||
        !game_validate(&names, error, error_size) ||
        !game_validate(&sold, error, error_size))
        return false;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool fail_failure_test(char *error, size_t error_size,
                              const char *case_id, const char *reason)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s: %s",
            case_id ? case_id : "unknown", reason ? reason : "failed");
    return false;
}

static bool failure_round_trip(const game_state *game, const char *case_id,
                               char *error, size_t error_size)
{
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    char validation[128];
    if (!game ||
        !game_validate(game, validation, sizeof validation))
        return fail_failure_test(
            error, error_size, case_id,
            game ? validation : "state pointer is null");
    if (game_save_encode(game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        !game_validate(&restored, validation, sizeof validation))
        return fail_failure_test(
            error, error_size, case_id,
            "terminal recovery state did not round-trip");
    if (game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_failure_test(
            error, error_size, case_id,
            "terminal recovery payload was not canonical");
    return true;
}

static void failure_down_member(chum_crew_member *member)
{
    if (!member) return;
    member->hp = 0;
    member->stun = member->max_stun;
    member->status = CHUM_STATUS_CLEAR;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    member->overwatch = 0;
    member->runner_state = CHUM_RUNNER_INCAPACITATED;
    member->recovery_runs = 0;
}

static bool failure_at_safehouse(const game_state *game)
{
    return game && game->mode == GAME_MODE_WORLD &&
           game->area_id == 0 &&
           safehouse_access(game) &&
           game->enemy_count == 0 && game->target_enemy == -1 &&
           crew_alive(game);
}

static bool prepare_failure_contract(game_state *game, uint32_t seed)
{
    if (!game) return false;
    game_init(game);
    game->contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    game->map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    game->credits = 100;
    game->reputation = 5;
    return game_contract_generate(game, seed) &&
           game_contract_negotiate(game, false) != GAME_EVENT_NONE &&
           game_contract_accept(game) != GAME_EVENT_NONE &&
           game_contract_activate(game) != GAME_EVENT_NONE;
}

static bool generate_recovery_contract(game_state *game,
                                       uint32_t first_seed)
{
    uint32_t offset;
    for (offset = 0u; offset < UINT32_C(1024); ++offset)
        if (game_contract_generate(game, first_seed + offset))
            return true;
    return false;
}

bool game_failure_selftest(char *error, size_t error_size,
                           chum_failure_report *report)
{
    chum_failure_report result = {0};
    game_state game;
    int credits;
    int hour;
    int reputation;
    int index;

    {
        const char *case_id = "enemy-crew-wipe";
        game_init(&game);
        game.map_mask |= UINT32_C(1) << 1u;
        game.area_id = 1;
        game.player_x = game_content_area(1)->entry_x;
        game.player_y = game_content_area(1)->entry_y;
        game.reputation = 5;
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "encounter did not start");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.crew[0].hp = 1;
        game.crew[0].stun = 0;
        game.enemy_count = 1;
        game.target_enemy = 0;
        game.enemies[0].x = 2;
        game.enemies[0].y = 1;
        game.enemies[0].alert = 1;
        game.enemies[0].magazine = 3;
        credits = game.credits;
        hour = game.campaign_hour;
        reputation = game.reputation;
        enemy_turn(&game);
        if (!failure_at_safehouse(&game) ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != reputation - 1)
            return fail_failure_test(
                error, error_size, case_id,
                "enemy loss missed safehouse recovery or its costs");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "battlefield-hazard-wipe";
        int move_x;
        int move_y;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "facility encounter did not start");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.crew[0].hp = 8;
        game.crew[0].stun = 0;
        game.crew[0].battle_x = 5;
        game.crew[0].battle_y = 0;
        game.reputation = 5;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_move(&game, 1, 0) == GAME_EVENT_NONE ||
            !failure_at_safehouse(&game) ||
            game.facility_route != CHUM_FACILITY_FAILED ||
            game.facility_alert != CHUM_ALERT_LOCKDOWN ||
            game.mission_phase != 1 ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "hazard loss missed failed-route recovery or its costs");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "spell-drain-wipe";
        game_init(&game);
        if (!apply_starter_archetype(
                &game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_failure_test(
                error, error_size, case_id, "caster build did not load");
        game.map_mask |= UINT32_C(1) << 1u;
        game.area_id = 1;
        game.player_x = game_content_area(1)->entry_x;
        game.player_y = game_content_area(1)->entry_y;
        game.reputation = 5;
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "encounter did not start");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.target_enemy = 0;
        game.enemies[0].x = 3;
        game.enemies[0].y = 1;
        game.crew[0].active_spell = 0;
        game.crew[0].stun = game.crew[0].max_stun - 1;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_spell_cast(&game, 0) != GAME_EVENT_ATTACK ||
            !failure_at_safehouse(&game) ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "spell drain left the crew down or charged the wrong cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "role-channel-wipe";
        game_init(&game);
        if (!apply_starter_archetype(
                &game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_failure_test(
                error, error_size, case_id, "channel build did not load");
        game.map_mask |= UINT32_C(1) << 1u;
        game.area_id = 1;
        game.player_x = game_content_area(1)->entry_x;
        game.player_y = game_content_area(1)->entry_y;
        game.reputation = 5;
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "encounter did not start");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.target_enemy = 0;
        game.crew[0].stun = game.crew[0].max_stun - 1;
        game.crew[0].edge = game.crew[0].max_edge;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_tactical_action(&game, CHUM_ACTION_ROLE) !=
                GAME_EVENT_ATTACK ||
            !failure_at_safehouse(&game) ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "channel drain left the crew down or charged the wrong cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "facility-magic-drain-wipe";
        int move_x;
        int move_y;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !apply_starter_archetype(
                &game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_failure_test(
                error, error_size, case_id,
                "facility caster fixture did not load");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.crew[0].active_spell = 4;
        game.crew[0].stun = game.crew[0].max_stun - 1;
        game.reputation = 5;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_facility_magic(&game) != GAME_EVENT_HIT ||
            !failure_at_safehouse(&game) ||
            game.facility_route != CHUM_FACILITY_FAILED ||
            game.credits != credits ||
            game.campaign_hour !=
                hour + 1 + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "facility drain missed recovery or its time cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "matrix-dumpshock-wipe";
        int move_x;
        int move_y;
        int deck_condition;
        int deck_cost;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !find_world_tile(
                &game, 'T', &game.player_x, &game.player_y))
            return fail_failure_test(
                error, error_size, case_id,
                "facility Matrix fixture did not load");
        failure_down_member(&game.crew[0]);
        failure_down_member(&game.crew[2]);
        game.active_crew = CHUM_ROLE_DECKER;
        game.crew[CHUM_ROLE_DECKER].stun =
            game.crew[CHUM_ROLE_DECKER].max_stun - 1;
        game.reputation = 5;
        if (game_enter_matrix(&game) != GAME_EVENT_MATRIX)
            return fail_failure_test(
                error, error_size, case_id, "Matrix entry failed");
        deck_condition =
            game.crew[CHUM_ROLE_DECKER].deck_condition;
        deck_cost = maximum_int(4, game.matrix_tier * 2);
        credits = game.credits;
        hour = game.campaign_hour;
        game.trace = 99;
        if (game_matrix_disconnect(&game, true) != GAME_EVENT_TRACE ||
            !failure_at_safehouse(&game) ||
            game.facility_route != CHUM_FACILITY_FAILED ||
            game.crew[CHUM_ROLE_DECKER].deck_condition !=
                deck_condition - deck_cost ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "dumpshock missed recovery or deck-condition cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "tactical-withdrawal";
        int move_x;
        int move_y;
        int loyalty;
        const int expected_cost =
            8 + (int)CHUM_ALERT_ALARMED * 4 + 2 * 3 + 1 * 2;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "facility encounter did not start");
        game.facility_alert = CHUM_ALERT_ALARMED;
        game.facility_awareness = CHUM_AWARENESS_ALARMED;
        game.reinforcement_waves = 2;
        game.escape_pressure = 1;
        game.credits = 100;
        game.reputation = 5;
        failure_down_member(&game.crew[2]);
        loyalty = game.crew[2].loyalty;
        hour = game.campaign_hour;
        if (game_back(&game) != GAME_EVENT_CONFIRM ||
            game.mode != GAME_MODE_WORLD ||
            game.facility_route != CHUM_FACILITY_ESCAPED ||
            game.facility_alert < CHUM_ALERT_ALARMED ||
            game.escape_pressure != 2 ||
            game.credits != 100 - expected_cost ||
            game.campaign_hour != hour + 2 ||
            game.reputation != 5 ||
            game.mission_phase != 1 ||
            game.story_contract.state != CHUM_CONTRACT_ACTIVE ||
            game.crew[2].runner_state != CHUM_RUNNER_CAPTURED ||
            game.crew[2].hp != 0 ||
            game.crew[2].recovery_runs != 0 ||
            game.crew[2].loyalty != loyalty - 1 ||
            !crew_alive(&game))
            return fail_failure_test(
                error, error_size, case_id,
                "withdrawal missed retry, pursuit, or captured-runner costs");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.run_failures++;
        result.roundtrips++;
    }

    {
        const char *case_id = "contract-failure-settlement";
        int employer;
        int contact;
        int employer_reputation;
        int contact_reputation;
        int loyalty;
        if (!prepare_failure_contract(&game, UINT32_C(41)))
            return fail_failure_test(
                error, error_size, case_id, "contract did not activate");
        employer = game.generated_contract.employer_faction_id;
        contact = game.generated_contract.employer_contact_id;
        employer_reputation = game.faction_reputation[employer];
        contact_reputation = game.contact_reputation[contact];
        credits = game.credits;
        reputation = game.reputation;
        loyalty = game.crew[2].loyalty;
        if (game_contract_resolve(
                &game, CHUM_CONTRACT_FAILURE,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
            game_contract_settle(&game) == GAME_EVENT_NONE ||
            game.generated_contract.state != CHUM_CONTRACT_SETTLED ||
            game.generated_contract.settled_reward != 0 ||
            game.credits != credits ||
            game.reputation != reputation - 1 ||
            game.crew[2].loyalty != loyalty - 2 ||
            game.faction_reputation[employer] !=
                employer_reputation - 2 ||
            game.contact_reputation[contact] !=
                contact_reputation - 2 ||
            game.contract_history_count != 1 ||
            !generate_recovery_contract(&game, UINT32_C(42)) ||
            game.generated_contract.state != CHUM_CONTRACT_NEGOTIATION)
            return fail_failure_test(
                error, error_size, case_id,
                "failed settlement missed costs or did not reopen work");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.run_failures++;
        result.roundtrips++;
    }

    {
        const char *case_id = "contract-expiry-settlement";
        int deadline;
        int loyalty;
        if (!prepare_failure_contract(&game, UINT32_C(43)))
            return fail_failure_test(
                error, error_size, case_id, "contract did not activate");
        deadline = game.generated_contract.deadline;
        credits = game.credits;
        reputation = game.reputation;
        loyalty = game.crew[2].loyalty;
        game_advance_campaign_time(&game, deadline + 1);
        if (game.generated_contract.state != CHUM_CONTRACT_EXPIRED ||
            game_contract_settle(&game) == GAME_EVENT_NONE ||
            game.generated_contract.state != CHUM_CONTRACT_SETTLED ||
            game.generated_contract.settled_reward != 0 ||
            game.credits != credits ||
            game.reputation != reputation - 1 ||
            game.crew[2].loyalty != loyalty - 1 ||
            game.campaign_hour != deadline + 1 ||
            !generate_recovery_contract(&game, UINT32_C(44)) ||
            game.generated_contract.state != CHUM_CONTRACT_NEGOTIATION)
            return fail_failure_test(
                error, error_size, case_id,
                "expired settlement missed costs or did not reopen work");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.run_failures++;
        result.roundtrips++;
    }

    {
        const char *case_id = "zero-credit-return-routes";
        for (index = 1; index < CHUM_DISTRICT_COUNT; ++index) {
            const chum_area *area;
            game_init(&game);
            game.map_mask =
                (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
            game.mission_stage = CHUM_MISSION_COUNT;
            game.area_id = index;
            area = game_content_area(index);
            if (!area)
                return fail_failure_test(
                    error, error_size, case_id, "area record is missing");
            game.player_x = area->entry_x;
            game.player_y = area->entry_y;
            game.credits = 0;
            hour = game.campaign_hour;
            if (game_open_services(&game) == GAME_EVENT_NONE ||
                game_service_purchase(
                    &game, CHUM_SERVICE_TRANSIT_BACK, 0) !=
                    GAME_EVENT_CONFIRM ||
                game.area_id != index ||
                game.credits != 0 ||
                game.campaign_hour != hour ||
                game_back(&game) == GAME_EVENT_NONE ||
                transition_area(&game, -1) == GAME_EVENT_NONE ||
                game.area_id != index - 1 ||
                game.credits != 0 ||
                game.campaign_hour != hour + 1)
                return fail_failure_test(
                    error, error_size, case_id,
                    "unpaid kiosk or physical return route charged incorrectly");
            if (!failure_round_trip(
                    &game, case_id, error, error_size))
                return false;
            result.zero_credit_routes++;
            result.roundtrips++;
        }
        result.cases++;
        result.travel_exhaustion++;
    }

    if (result.cases != 10 ||
        result.combat_losses != 6 ||
        result.run_failures != 3 ||
        result.travel_exhaustion != 1 ||
        result.zero_credit_routes != CHUM_DISTRICT_COUNT - 1 ||
        result.roundtrips != 16)
        return fail_failure_test(
            error, error_size, "failure-matrix",
            "coverage totals differ from the declared matrix");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static void normalize_save_boundary_transients(game_state *game)
{
    int index;
    if (!game) return;
    game->movement_held = 0;
    game->walk_ticks = 0u;
    game->walk_phase = 0u;
    game->standard_attack_ticks = 0;
    game->standard_attack_actor = -1;
    game->standard_attack_target = -1;
    game->enemy_attack_ticks = 0;
    game->enemy_attack_actor = -1;
    game->enemy_attack_target = -1;
    game->enemy_attack_damage = 0;
    game->combat_cadence_ticks = 0u;
    game->combat_paused = 0;
    clear_special_feedback(game);
    game->cinematic_skip_held = 0;
    game->cinematic_skip_ticks = 0;
    game->accessibility_text_speed = GAME_TEXT_SPEED_INSTANT;
    game->accessibility_battle_speed = GAME_BATTLE_SPEED_NORMAL;
    game->accessibility_reduced_flash = 0;
    game->accessibility_hold_actions = GAME_HOLD_ACTIONS_HOLD;
    game->accessibility_tactical_assist =
        GAME_TACTICAL_ASSIST_PREVIEW;
    game->accessibility_text_ticks = 0u;
    game->input_prompt_device = GAME_PROMPT_KEYBOARD;
    game->input_command_cursor = 0;
    game->matrix_map_visible = 0;
    game->quit = false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        int runner_id = game->crew_runner_ids[index];
        if (runner_id >= 0 &&
            runner_id < CHUM_RECRUITABLE_RUNNER_COUNT)
            game->runner_roster[runner_id] = game->crew[index];
    }
    (void)memset(game->message, 0, sizeof game->message);
    set_message(
        game,
        "Version-16 continuous position and facing restored.");
}

static bool fail_save_boundary(char *error, size_t error_size,
                               const char *family, int boundary,
                               const char *reason)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s boundary %d: %s",
            family, boundary, reason);
    return false;
}

static bool save_boundary_round_trip(const game_state *source,
                                     game_mode expected_mode,
                                     const char *family, int boundary,
                                     char *error, size_t error_size)
{
    game_state expected;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    if (!source || !game_validate(source, NULL, 0u))
        return fail_save_boundary(
            error, error_size, family, boundary,
            "source state is invalid");
    if (game_save_encode(source, first) != GAME_SAVE_BYTES)
        return fail_save_boundary(
            error, error_size, family, boundary,
            "source state did not encode");
    if (!game_save_decode(&restored, first, sizeof first) ||
        !game_validate(&restored, NULL, 0u))
        return fail_save_boundary(
            error, error_size, family, boundary,
            "encoded state did not restore");
    if (restored.mode != expected_mode)
        return fail_save_boundary(
            error, error_size, family, boundary,
            "restored mode differs");
    if (game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_save_boundary(
            error, error_size, family, boundary,
            "canonical payload differs after restore");
    (void)memset(&expected, 0, sizeof expected);
    expected = *source;
    normalize_save_boundary_transients(&expected);
    if (memcmp(&expected, &restored, sizeof expected) != 0) {
        const uint8_t *expected_bytes = (const uint8_t *)&expected;
        const uint8_t *restored_bytes = (const uint8_t *)&restored;
        char reason[96];
        size_t difference = 0u;
        while (difference < sizeof expected &&
               expected_bytes[difference] == restored_bytes[difference])
            difference++;
        (void)snprintf(
            reason, sizeof reason,
            "durable state differs at byte %zu", difference);
        return fail_save_boundary(
            error, error_size, family, boundary,
            reason);
    }
    return true;
}

static void stamp_save_boundary_state(game_state *game)
{
    if (!game) return;
    game->credits = 314;
    game->reputation = 3;
    game->steps = 42u;
    game->tick = 77u;
    game->rng = UINT32_C(0x13579bdf);
    game->campaign_hour = 19;
    game->mission_flags |= UINT32_C(1);
    game->consequence_flags |= UINT32_C(1);
    game->contact_mask |= UINT32_C(1) << 1u;
    game->clue_mask |= UINT32_C(1);
    game->map_mask |= UINT32_C(1) << 1u;
    game->key_item_mask |= UINT32_C(1);
    game->inventory[1] = 1;
    game->stash_ammo[0]++;
    game->crew[0].loyalty = 6;
    game->crew[0].edge =
        maximum_int(0, game->crew[0].max_edge - 1);
    game->faction_reputation[0] = 1;
    game->contact_reputation[0] = 2;
    game->contract_serial = 17u;
    game->trace = 17;
    game->matrix_trace_stage = CHUM_TRACE_ACQUIRING;
    game->matrix_trace_consequence = 1;
    game->matrix_mapped_low |= UINT32_C(1);
    game->cinematic_reduced_motion = 1;
    game->facility_area = game->area_id;
    game->facility_alert = CHUM_ALERT_SUSPICIOUS;
    game->facility_awareness = 35;
    game->facility_noise = 7;
    game->stealth_mode = 1;
    game->facility_door_open = 1;
    game->crew_posture[1] = CHUM_POSTURE_AGGRESSIVE;
}

static bool prepare_save_boundary_mode(game_state *game, game_mode mode)
{
    const chum_vendor *vendor;
    if (!game) return false;
    game_init(game);
    switch (mode) {
    case GAME_MODE_WORLD:
        return true;
    case GAME_MODE_ENCOUNTER:
        return game_begin_encounter(game) == GAME_EVENT_ENCOUNTER;
    case GAME_MODE_MATRIX:
        return matrix_test_enter(game);
    case GAME_MODE_DIALOGUE:
        return prepare_dialogue_test_fixture(
            game, 0, false, false, false);
    case GAME_MODE_CINEMATIC:
        return game_cinematic_start(game, 0) == GAME_EVENT_CINEMATIC;
    case GAME_MODE_JOURNAL:
        game->cinematic_seen_mask |= cinematic_bit(0);
        return game_open_journal(game) == GAME_EVENT_CONFIRM &&
               game->mode == GAME_MODE_JOURNAL;
    case GAME_MODE_INTERLUDE:
        return start_interlude(game, 0) == GAME_EVENT_CONFIRM;
    case GAME_MODE_NEW_GAME:
        game_begin_new_game(game);
        return game->mode == GAME_MODE_NEW_GAME;
    case GAME_MODE_CHARACTER:
        return game_open_character(game) == GAME_EVENT_CONFIRM;
    case GAME_MODE_INVENTORY:
        return game_open_inventory(game) == GAME_EVENT_CONFIRM;
    case GAME_MODE_VENDOR:
        vendor = game_content_vendor(0);
        if (!vendor) return false;
        game->mission_stage = vendor->unlock_stage;
        game->map_mask |=
            UINT32_C(1) << (unsigned int)vendor->area_id;
        return economy_place_at_contact(game, vendor->area_id) &&
               game_open_vendor(game) == GAME_EVENT_CONFIRM &&
               game->mode == GAME_MODE_VENDOR;
    case GAME_MODE_SERVICES:
        return game_open_services(game) == GAME_EVENT_CONFIRM;
    case GAME_MODE_TERMINAL:
        return game_open_terminal(game) == GAME_EVENT_CONFIRM;
    }
    return false;
}

bool game_prepare_input_mode_fixture(game_state *game, game_mode mode)
{
    return mode >= GAME_MODE_WORLD && mode <= GAME_MODE_TERMINAL &&
           prepare_save_boundary_mode(game, mode);
}

static bool fail_mixed_mode_soak(
    char *error, size_t error_size, uint32_t quarter,
    const char *step, const game_state *game)
{
    if (error && error_size > 0u)
        (void)snprintf(
            error, error_size,
            "mixed-mode soak quarter=%u failed at %s "
            "(mode=%d tick=%u hour=%d): %.48s",
            (unsigned int)quarter, step ? step : "unknown",
            game ? (int)game->mode : -1,
            game ? (unsigned int)game->tick : 0u,
            game ? game->campaign_hour : -1,
            game ? game->message : "missing game");
    return false;
}

bool game_mixed_mode_soak_init(
    game_state *game, chum_mixed_mode_soak_report *report,
    char *error, size_t error_size)
{
    uint32_t mode;

    if (!game || !report)
        return fail_mixed_mode_soak(
            error, error_size, 0u, "initial arguments", game);
    (void)memset(report, 0, sizeof *report);
    game_init(game);
    for (mode = (uint32_t)GAME_MODE_WORLD;
         mode <= (uint32_t)GAME_MODE_TERMINAL; ++mode) {
        game_state probe = {0};
        uint32_t update;

        if (!game_prepare_input_mode_fixture(
                &probe, (game_mode)mode))
            return fail_mixed_mode_soak(
                error, error_size, 0u,
                "boundary setup", &probe);
        if (probe.mode == GAME_MODE_ENCOUNTER)
            probe.combat_paused = 1;
        for (update = 0u;
             update < GAME_MIXED_SOAK_BOUNDARY_UPDATES;
             ++update) {
            char detail[96] = {0};

            game_update(&probe);
            if (!game_validate(&probe, detail, sizeof detail)) {
                if (error && error_size > 0u)
                    (void)snprintf(
                        error, error_size,
                        "mixed-mode boundary mode=%u update=%u: %.80s",
                        (unsigned int)mode,
                        (unsigned int)(update + UINT32_C(1)),
                        detail);
                return false;
            }
            report->boundary_updates++;
        }
        if (!save_boundary_round_trip(
                &probe, (game_mode)mode,
                "mixed-mode boundary", (int)mode,
                error, error_size))
            return false;
        report->boundary_modes++;
        report->boundary_roundtrips++;
    }
    game->map_mask |= UINT32_C(1) << 1u;
    if (!travel_to_area(game, 1))
        return fail_mixed_mode_soak(
            error, error_size, 0u,
            "campaign staging", game);
    report->phase_mask |=
        UINT32_C(1) <<
        (unsigned int)game_campaign_phase_for(game);
    if (!game_validate(game, error, error_size))
        return fail_mixed_mode_soak(
            error, error_size, 0u,
            "initial state validation", game);
    if (error && error_size > 0u) error[0] = '\0';
    return true;
}

bool game_mixed_mode_soak_quarter(
    game_state *game, uint32_t quarter,
    chum_mixed_mode_soak_report *report,
    char *error, size_t error_size)
{
    game_mode expected_mode = GAME_MODE_WORLD;
    uint32_t phase = quarter % UINT32_C(4);
    uint32_t update;
    int hour_before;

    if (!game || !report || quarter >= GAME_MIXED_SOAK_QUARTERS ||
        report->quarter_segments != quarter ||
        game->mode != GAME_MODE_WORLD)
        return fail_mixed_mode_soak(
            error, error_size, quarter, "quarter arguments", game);
    hour_before = game->campaign_hour;
    if (phase == UINT32_C(2)) {
        if (game_begin_encounter(game) == GAME_EVENT_NONE ||
            game->mode != GAME_MODE_ENCOUNTER)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "physical entry", game);
        game->combat_paused = 1;
        expected_mode = GAME_MODE_ENCOUNTER;
        report->physical_sessions++;
        report->mode_transitions++;
    } else if (phase == UINT32_C(3)) {
        int terminal_x;
        int terminal_y;

        if (!find_world_tile(
                game, 'T', &terminal_x, &terminal_y) ||
            !tile_walkable(game, terminal_x, terminal_y))
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "Matrix terminal placement", game);
        game->player_x = terminal_x;
        game->player_y = terminal_y;
        if (game_enter_matrix(game) != GAME_EVENT_MATRIX ||
            game->mode != GAME_MODE_MATRIX)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "Matrix entry", game);
        expected_mode = GAME_MODE_MATRIX;
        report->matrix_sessions++;
        report->mode_transitions++;
    }

    for (update = 0u;
         update < GAME_MIXED_SOAK_QUARTER_UPDATES;
         ++update) {
        if (game->mode != expected_mode)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "unexpected mode transition", game);
        game_update(game);
        if (expected_mode == GAME_MODE_WORLD)
            report->world_updates++;
        else if (expected_mode == GAME_MODE_ENCOUNTER)
            report->encounter_updates++;
        else
            report->matrix_updates++;
        report->updates++;
        if (report->updates % GAME_MIXED_SOAK_UPDATE_HZ == 0u) {
            char detail[96] = {0};

            if (!game_validate(game, detail, sizeof detail)) {
                if (error && error_size > 0u)
                    (void)snprintf(
                        error, error_size,
                        "mixed-mode soak quarter=%u sample=%u: %.80s",
                        (unsigned int)quarter,
                        (unsigned int)(
                            report->updates /
                            GAME_MIXED_SOAK_UPDATE_HZ),
                        detail);
                return false;
            }
            report->invariant_samples++;
        }
    }

    if (phase == UINT32_C(2)) {
        if (game_back(game) == GAME_EVENT_NONE ||
            game->mode != GAME_MODE_WORLD ||
            game->campaign_hour != hour_before + 1)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "physical recovery", game);
        report->campaign_hours++;
        report->phase_mask |=
            UINT32_C(1) <<
            (unsigned int)game_campaign_phase_for(game);
        report->mode_transitions++;
    } else if (phase == UINT32_C(3)) {
        if (game_back(game) == GAME_EVENT_NONE ||
            game->mode != GAME_MODE_WORLD ||
            game->campaign_hour != hour_before)
            return fail_mixed_mode_soak(
                error, error_size, quarter,
                "Matrix disconnect", game);
        report->mode_transitions++;
    } else if (game->campaign_hour != hour_before) {
        return fail_mixed_mode_soak(
            error, error_size, quarter,
            "world clock drift", game);
    }
    report->quarter_segments++;
    report->simulated_seconds =
        report->updates / GAME_MIXED_SOAK_UPDATE_HZ;
    if (!game_validate(game, error, error_size))
        return fail_mixed_mode_soak(
            error, error_size, quarter,
            "quarter recovery validation", game);
    if (error && error_size > 0u) error[0] = '\0';
    return true;
}

bool game_save_boundary_selftest(char *error, size_t error_size,
                                 chum_save_boundary_report *report)
{
    chum_save_boundary_report result = {0};
    game_state game;
    int boundary;
    for (boundary = GAME_MODE_WORLD;
         boundary <= GAME_MODE_TERMINAL; ++boundary) {
        game_mode mode = (game_mode)boundary;
        if (!prepare_save_boundary_mode(&game, mode))
            return fail_save_boundary(
                error, error_size, "mode", boundary,
                "state setup failed");
        stamp_save_boundary_state(&game);
        game.accessibility_text_speed = GAME_TEXT_SPEED_SLOW;
        game.accessibility_battle_speed = GAME_BATTLE_SPEED_FAST;
        game.accessibility_reduced_flash = 1;
        game.accessibility_hold_actions = GAME_HOLD_ACTIONS_TOGGLE;
        game.accessibility_tactical_assist =
            GAME_TACTICAL_ASSIST_QUICK;
        game.accessibility_text_ticks = 17u;
        game.quit = true;
        set_message(&game, "Transient save-boundary marker.");
        if (mode == GAME_MODE_WORLD) {
            game.player_facing = GAME_PLAYER_RIGHT;
            game.walk_ticks = 5u;
            game.walk_phase = 9u;
        } else if (mode == GAME_MODE_ENCOUNTER) {
            const chum_equipment *equipment = game_content_equipment(
                game.crew[game.active_crew].cyberware_id);
            game.standard_attack_ticks = 5;
            game.standard_attack_actor = game.active_crew;
            game.standard_attack_target = game.target_enemy;
            game.enemy_attack_ticks = 4;
            game.enemy_attack_actor = 0;
            game.enemy_attack_target = game.active_crew;
            game.enemy_attack_damage = 3;
            game.special_feedback = (chum_special_feedback){
                CHUM_SPECIAL_FEEDBACK_CYBERWARE,
                CHUM_SPECIAL_APPLIED,
                7,
                game.active_crew,
                game.target_enemy,
                game.crew[game.active_crew].cyberware_id,
                equipment ? equipment->power : 0,
                0,
                0,
                0
            };
        } else if (mode == GAME_MODE_CINEMATIC) {
            game.cinematic_skip_held = 1;
            game.cinematic_skip_ticks = 3;
        } else if (mode == GAME_MODE_MATRIX) {
            game.matrix_map_visible = 1;
        }
        if (!save_boundary_round_trip(
                &game, mode, "mode", boundary,
                error, error_size))
            return false;
        result.modes++;
    }

    for (boundary = 0; boundary <= 4; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        if (boundary > 0) {
            game.mission_id = 0;
            game.mission_phase = boundary;
            game.extraction_ready = boundary == 4;
        }
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "mission phase", boundary,
                error, error_size))
            return false;
        result.mission_phases++;
    }

    for (boundary = CHUM_CONTRACT_EMPTY;
         boundary <= CHUM_CONTRACT_SETTLED; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        if (boundary != CHUM_CONTRACT_EMPTY) {
            game.contact_mask =
                (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
            game.map_mask =
                (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
            if (!game_contract_generate(
                    &game, UINT32_C(100) + (uint32_t)boundary))
                return fail_save_boundary(
                    error, error_size, "contract state", boundary,
                    "state setup failed");
            game.generated_contract.state =
                (chum_contract_state)boundary;
        }
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "contract state", boundary,
                error, error_size))
            return false;
        result.contract_states++;
    }

    for (boundary = CHUM_ALERT_UNAWARE;
         boundary <= CHUM_ALERT_LOCKDOWN; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        game.facility_alert = (chum_alert_level)boundary;
        game.facility_awareness = boundary * 30;
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "alert level", boundary,
                error, error_size))
            return false;
        result.alert_levels++;
    }

    for (boundary = CHUM_TRACE_CLEAR;
         boundary <= CHUM_TRACE_RESOLVED; ++boundary) {
        game_init(&game);
        stamp_save_boundary_state(&game);
        game.matrix_trace_stage =
            (chum_matrix_trace_stage)boundary;
        game.trace = boundary * 20;
        game.matrix_trace_consequence =
            boundary == CHUM_TRACE_RESOLVED;
        if (!save_boundary_round_trip(
                &game, GAME_MODE_WORLD, "Matrix trace stage", boundary,
                error, error_size))
            return false;
        result.matrix_trace_stages++;
    }

    result.transient_fields = 33;
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool resolve_campaign_story(game_state *game, int expected_cinematic)
{
    if (!game ||
        (game->mode != GAME_MODE_INTERLUDE &&
         (game->mode != GAME_MODE_CINEMATIC ||
          game->cinematic_id != expected_cinematic)))
        return false;
    while (game->mode == GAME_MODE_CINEMATIC ||
           game->mode == GAME_MODE_INTERLUDE) {
        if (game->mode == GAME_MODE_CINEMATIC)
            (void)game_cinematic_advance(game);
        else
            (void)game_interlude_advance(game);
    }
    return game->mode == GAME_MODE_WORLD &&
           (game->cinematic_seen_mask &
           cinematic_bit(expected_cinematic)) != 0u;
}

static bool begin_archetype_story_run(
    game_state *game, int archetype_id,
    char *error, size_t error_size)
{
    const chum_area *area;
    int selection;
    if (!game || archetype_id < 0 ||
        archetype_id >= CHUM_STARTER_ARCHETYPE_COUNT)
        return fail_test(
            error, error_size, "archetype route fixture is invalid");
    game_begin_new_game(game);
    for (selection = 0; selection < archetype_id; ++selection)
        if (game_new_game_select(game, 1) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "archetype route selection did not advance");
    if (game_new_game_confirm(game) == GAME_EVENT_NONE ||
        game_new_game_confirm(game) == GAME_EVENT_NONE ||
        game_tutorial_attempt(
            game, (chum_tutorial_route)archetype_id) !=
            GAME_EVENT_CINEMATIC ||
        !resolve_campaign_story(game, 0))
        return fail_test(
            error, error_size,
            "archetype route tutorial did not reach the campaign");

    game->mission_stage = CHUM_FACILITY_BATTLEFIELD;
    game->mission_flags =
        (UINT32_C(1) << 0) | (UINT32_C(1) << 1);
    game->key_item_mask =
        (UINT32_C(1) << 0) | (UINT32_C(1) << 1);
    game->contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    game->map_mask =
        (UINT32_C(1) << (CHUM_FACILITY_BATTLEFIELD + 1)) -
        UINT32_C(1);
    game->area_id = CHUM_FACILITY_BATTLEFIELD;
    area = game_content_area(game->area_id);
    if (!area)
        return fail_test(
            error, error_size,
            "shared story-run area is missing");
    game->player_x = area->entry_x;
    game->player_y = area->entry_y;
    game->active_crew = 0;
    if (!route_world_to(game, 'N') ||
        game_action(game) == GAME_EVENT_NONE ||
        game_dialogue_choice(game, true) == GAME_EVENT_NONE ||
        game->mission_id != CHUM_FACILITY_BATTLEFIELD ||
        game->mission_phase != 1 ||
        game->story_contract.state != CHUM_CONTRACT_ACTIVE)
        return fail_test(
            error, error_size,
            "shared story contract did not become active");
    game->active_crew = 0;
    return true;
}

static bool finish_archetype_story_run(
    game_state *game, chum_facility_route expected_route,
    chum_contract_outcome expected_outcome,
    char *error, size_t error_size)
{
    const chum_mission *mission =
        game_content_mission(CHUM_FACILITY_BATTLEFIELD);
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    game_state restored;
    if (!game || !mission ||
        game->facility_route != expected_route ||
        !game->facility_objective_secured ||
        game->mission_phase != 4 || !game->extraction_ready)
        return fail_test(
            error, error_size,
            "shared story objective did not reach extraction");
    if (!route_world_to(game, 'E') ||
        (game->mode == GAME_MODE_CINEMATIC &&
         !resolve_campaign_story(game, mission->cinematic_id)) ||
        game->mission_stage != CHUM_FACILITY_BATTLEFIELD + 1 ||
        game->mission_id != -1 ||
        game->story_contract.state != CHUM_CONTRACT_SETTLED ||
        game->story_contract.outcome != expected_outcome ||
        game->story_contract.settled_reward <= 0 ||
        game->facility_route != expected_route)
        return fail_test(
            error, error_size,
            "shared story run did not extract and settle");
    if (game_save_encode(game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0 ||
        restored.starter_archetype != game->starter_archetype ||
        restored.facility_route != expected_route ||
        restored.story_contract.state != CHUM_CONTRACT_SETTLED ||
        restored.story_contract.outcome != expected_outcome)
        return fail_test(
            error, error_size,
            "shared story route did not round-trip canonically");
    return true;
}

bool game_archetype_route_selftest(
    char *error, size_t error_size,
    chum_archetype_route_report *report)
{
    static const chum_facility_route expected_routes[] = {
        CHUM_FACILITY_TACTICAL,
        CHUM_FACILITY_MATRIX_ASSISTED,
        CHUM_FACILITY_MAGICAL
    };
    static const chum_contract_outcome expected_outcomes[] = {
        CHUM_OUTCOME_QUIET,
        CHUM_OUTCOME_QUIET,
        CHUM_OUTCOME_QUIET
    };
    chum_archetype_route_report result = {0};
    uint32_t route_mask = 0u;
    int archetype_id;
    for (archetype_id = 0;
         archetype_id < CHUM_STARTER_ARCHETYPE_COUNT;
         ++archetype_id) {
        bool starter_drove = false;
        game_state game;
        if (!begin_archetype_story_run(
                &game, archetype_id, error, error_size))
            return false;
        result.archetypes++;
        result.tutorials++;
        if (archetype_id == CHUM_ARCHETYPE_IRON_JACKAL) {
            int edge_before = game.crew[0].edge;
            if (!route_world_to(&game, 'J') ||
                game.mode != GAME_MODE_ENCOUNTER ||
                !resolve_scripted_encounter(&game) ||
                game.crew[0].edge >= edge_before)
                return fail_test(
                    error, error_size,
                    "Iron Jackal did not drive the tactical story route");
            starter_drove = true;
        } else if (archetype_id == CHUM_ARCHETYPE_GHOST_WIRE) {
            if (!route_world_to(&game, 'T') ||
                game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
                game.matrix_operator != 0 ||
                !complete_matrix_objective_script(&game) ||
                game.mode != GAME_MODE_WORLD ||
                !route_world_to(&game, 'J'))
                return fail_test(
                    error, error_size,
                    "Ghost Wire did not drive the Matrix story route");
            starter_drove = game.matrix_operator == 0;
        } else if (archetype_id == CHUM_ARCHETYPE_EMBER_SEER) {
            if (game_spell_select(&game, 0, 1) == GAME_EVENT_NONE ||
                game.crew[0].active_spell != 4 ||
                game_facility_magic(&game) != GAME_EVENT_REWARD)
                return fail_test(
                    error, error_size,
                    "Ember Seer did not drive the magical story route");
            starter_drove = game.active_crew == 0;
        } else {
            return fail_test(
                error, error_size,
                "shared story route found an unknown starter archetype");
        }
        if (starter_drove) result.starter_driven_routes++;
        if (!finish_archetype_story_run(
                &game, expected_routes[archetype_id],
                expected_outcomes[archetype_id],
                error, error_size))
            return false;
        route_mask |=
            UINT32_C(1) <<
            (unsigned int)expected_routes[archetype_id];
        result.shared_runs++;
        result.roundtrips++;
    }
    for (archetype_id = CHUM_FACILITY_NONE;
         archetype_id <= CHUM_FACILITY_MAGICAL;
         ++archetype_id)
        if ((route_mask &
             (UINT32_C(1) << (unsigned int)archetype_id)) != 0u)
            result.distinct_routes++;
    if (result.archetypes != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.tutorials != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.shared_runs != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.distinct_routes != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.starter_driven_routes != CHUM_STARTER_ARCHETYPE_COUNT ||
        result.roundtrips != CHUM_STARTER_ARCHETYPE_COUNT)
        return fail_test(
            error, error_size,
            "archetype route coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_advancement_selftest(
    char *error, size_t error_size,
    chum_advancement_report *report)
{
    chum_advancement_report result = {0};
    chum_derived_stats before;
    chum_derived_stats after;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint8_t v5[GAME_V5_BYTES];
    uint8_t v6[GAME_V6_BYTES];
    game_state game;
    game_state restored;
    int advancement;
    int baseline_advancement;
    int cost;
    int rank;

    game_init(&game);
    advancement = game.crew[0].advancement;
    game.crew[0].xp = 83;
    advance_member(&game.crew[0]);
    if (game.crew[0].xp != 3 ||
        game.crew[0].advancement != advancement + 8)
        return fail_test(
            error, error_size,
            "earned advancement did not consume complete XP thresholds");
    result.earnings = 1;

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "advancement character sheet did not open");
    game.crew[0].advancement = CHUM_ADVANCEMENT_MAX;
    advancement = game.crew[0].advancement;
    rank = game.crew[0].skills[CHUM_SKILL_FIREARMS];
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_FIREARMS) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_CONFIRM ||
        game.crew[0].advancement != advancement ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != rank)
        return fail_test(
            error, error_size,
            "linked-attribute prerequisite was not atomic");
    result.prerequisite_checks++;

    rank = game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX];
    cost = game_attribute_upgrade_cost(
        &game.crew[0], CHUM_ATTRIBUTE_REFLEX);
    advancement = game.crew[0].advancement;
    if (cost != rank + 2 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_attribute(
            &game, 0, CHUM_ATTRIBUTE_REFLEX) != GAME_EVENT_REWARD ||
        game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] != rank + 1 ||
        game.crew[0].advancement != advancement - cost ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.initiative <= before.initiative)
        return fail_test(
            error, error_size,
            "attribute cost or derived upgrade path failed");
    result.upgrade_paths++;
    result.purchases++;

    rank = game.crew[0].skills[CHUM_SKILL_FIREARMS];
    cost = game_skill_upgrade_cost(
        &game.crew[0], CHUM_SKILL_FIREARMS);
    advancement = game.crew[0].advancement;
    if (cost != rank + 1 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_REWARD ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != rank + 1 ||
        game.crew[0].advancement != advancement - cost ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.firearm_score != before.firearm_score + 2)
        return fail_test(
            error, error_size,
            "skill cost or focused upgrade path failed");
    result.upgrade_paths++;
    result.purchases++;

    game.crew[0].attributes[CHUM_ATTRIBUTE_POWER] = CHUM_ATTRIBUTE_MAX;
    sync_member_derived(&game.crew[0], false);
    advancement = game.crew[0].advancement;
    if (game_attribute_upgrade_cost(
            &game.crew[0], CHUM_ATTRIBUTE_POWER) != -1 ||
        game_buy_attribute(
            &game, 0, CHUM_ATTRIBUTE_POWER) != GAME_EVENT_CONFIRM ||
        game.crew[0].attributes[CHUM_ATTRIBUTE_POWER] !=
            CHUM_ATTRIBUTE_MAX ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "attribute hard cap did not reject atomically");
    result.cap_checks++;

    game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] = CHUM_ATTRIBUTE_MAX;
    game.crew[0].skills[CHUM_SKILL_FIREARMS] = CHUM_SKILL_MAX;
    sync_member_derived(&game.crew[0], false);
    advancement = game.crew[0].advancement;
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_FIREARMS) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_FIREARMS) != GAME_EVENT_CONFIRM ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != CHUM_SKILL_MAX ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "skill hard cap did not reject atomically");
    result.cap_checks++;

    rank = game.crew[0].skills[CHUM_SKILL_FIREARMS];
    advancement = game.crew[0].advancement;
    if (game_advancement_refunds_allowed() ||
        game_back(&game) == GAME_EVENT_NONE ||
        game_open_character(&game) == GAME_EVENT_NONE ||
        game.crew[0].skills[CHUM_SKILL_FIREARMS] != rank ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "final-purchase policy did not preserve advancement state");
    result.refund_checks = 1;

    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0 ||
        restored.crew[0].advancement != game.crew[0].advancement ||
        restored.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] !=
            game.crew[0].attributes[CHUM_ATTRIBUTE_REFLEX] ||
        restored.crew[0].skills[CHUM_SKILL_FIREARMS] !=
            game.crew[0].skills[CHUM_SKILL_FIREARMS])
        return fail_test(
            error, error_size,
            "advanced build did not round-trip canonically");
    result.roundtrips = 1;

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_GHOST_WIRE) ||
        game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "Matrix expertise fixture did not initialize");
    game.crew[0].advancement = CHUM_ADVANCEMENT_MAX;
    game.crew[0].attributes[CHUM_ATTRIBUTE_LOGIC] = 6;
    rank = game.crew[0].skills[CHUM_SKILL_MATRIX];
    advancement = game.crew[0].advancement;
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_MATRIX) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MATRIX) != GAME_EVENT_CONFIRM ||
        game.crew[0].skills[CHUM_SKILL_MATRIX] != rank ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "Matrix expertise ignored its Logic prerequisite");
    result.prerequisite_checks++;
    game.crew[0].attributes[CHUM_ATTRIBUTE_LOGIC] = 7;
    cost = game_skill_upgrade_cost(&game.crew[0], CHUM_SKILL_MATRIX);
    if (cost != rank + 1 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MATRIX) != GAME_EVENT_REWARD ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.matrix_score != before.matrix_score + 2)
        return fail_test(
            error, error_size,
            "Matrix expertise did not improve program performance");
    result.upgrade_paths++;
    result.purchases++;

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_open_character(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "magic expertise fixture did not initialize");
    game.crew[0].advancement = CHUM_ADVANCEMENT_MAX;
    game.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 6;
    sync_member_derived(&game.crew[0], false);
    rank = game.crew[0].skills[CHUM_SKILL_MAGIC];
    advancement = game.crew[0].advancement;
    if (game_skill_upgrade_cost(
            &game.crew[0], CHUM_SKILL_MAGIC) != -1 ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MAGIC) != GAME_EVENT_CONFIRM ||
        game.crew[0].skills[CHUM_SKILL_MAGIC] != rank ||
        game.crew[0].advancement != advancement)
        return fail_test(
            error, error_size,
            "magic expertise ignored its Will prerequisite");
    result.prerequisite_checks++;
    game.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 7;
    sync_member_derived(&game.crew[0], false);
    cost = game_skill_upgrade_cost(&game.crew[0], CHUM_SKILL_MAGIC);
    if (cost != rank + 1 ||
        !game_derive_stats(&game.crew[0], &before) ||
        game_buy_skill(
            &game, 0, CHUM_SKILL_MAGIC) != GAME_EVENT_REWARD ||
        !game_derive_stats(&game.crew[0], &after) ||
        after.magic_score != before.magic_score + 2)
        return fail_test(
            error, error_size,
            "magic expertise did not improve spell performance");
    result.upgrade_paths++;
    result.purchases++;

    game_init(&game);
    baseline_advancement = game.crew[0].advancement;
    game.crew[0].xp = 39;
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES)
        return fail_test(
            error, error_size,
            "v5 advancement migration fixture did not encode");
    (void)memcpy(v5, first, sizeof v5);
    put_u32(v5 + 4u, GAME_V5_VERSION);
    (void)memset(v5 + GAME_V5_STATE_BYTES, 0,
                 sizeof v5 - GAME_V5_STATE_BYTES);
    if (!game_save_decode(&restored, v5, sizeof v5) ||
        restored.crew[0].advancement != baseline_advancement ||
        restored.crew[0].xp != 39)
        return fail_test(
            error, error_size,
            "v5 migration double-credited partial XP");
    result.migrations++;

    game_init(&game);
    game.crew[0].advancement = 27;
    game.crew[0].xp = 17;
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES)
        return fail_test(
            error, error_size,
            "v6 advancement migration fixture did not encode");
    (void)memcpy(v6, first, sizeof v6);
    put_u32(v6 + 4u, GAME_V6_VERSION);
    (void)memset(v6 + GAME_V6_STATE_BYTES, 0,
                 sizeof v6 - GAME_V6_STATE_BYTES);
    if (!game_save_decode(&restored, v6, sizeof v6) ||
        restored.crew[0].advancement != 27 ||
        restored.crew[0].xp != 17)
        return fail_test(
            error, error_size,
            "v6 migration did not preserve advancement and XP");
    result.migrations++;

    if (result.earnings != 1 || result.upgrade_paths != 4 ||
        result.purchases != 4 || result.prerequisite_checks != 3 ||
        result.cap_checks != 2 || result.refund_checks != 1 ||
        result.migrations != 2 || result.roundtrips != 1)
        return fail_test(
            error, error_size,
            "advancement acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool character_derived_stats_match(
    const chum_derived_stats *first,
    const chum_derived_stats *second)
{
    int stat;
    if (!first || !second) return false;
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat)
        if (game_derived_stat_value(
                first, (chum_derived_stat)stat) !=
            game_derived_stat_value(
                second, (chum_derived_stat)stat))
            return false;
    return true;
}

bool game_character_sheet_selftest(
    char *error, size_t error_size,
    chum_character_sheet_report *report)
{
    chum_character_sheet_report result = {0};
    chum_crew_member baseline;
    chum_derived_stats baseline_stats;
    game_state game;
    int index;
    if (report) (void)memset(report, 0, sizeof *report);

    game_init(&game);
    baseline = game.crew[0];
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        baseline.attributes[index] = 5;
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        baseline.skills[index] = 2;
    baseline.advancement = CHUM_ADVANCEMENT_MAX;
    sync_member_derived(&baseline, false);
    if (!game_derive_stats(&baseline, &baseline_stats))
        return fail_test(
            error, error_size,
            "character-sheet baseline derivation failed");

    for (index = 0; index < CHUM_DERIVED_STAT_COUNT; ++index) {
        chum_derived_stat stat = (chum_derived_stat)index;
        const char *name = game_derived_stat_name(stat);
        const char *abbreviation =
            game_derived_stat_abbreviation(stat);
        const char *formula = game_derived_stat_formula(stat);
        const char *purpose = game_derived_stat_purpose(stat);
        if (!name || !abbreviation || !formula || !purpose ||
            name[0] == '\0' || abbreviation[0] == '\0' ||
            formula[0] == '\0' || purpose[0] == '\0' ||
            strcmp(name, "?") == 0 ||
            strcmp(abbreviation, "?") == 0 ||
            strcmp(formula, "?") == 0 ||
            strcmp(purpose, "?") == 0 ||
            game_derived_stat_value(&baseline_stats, stat) < 0)
            return fail_test(
                error, error_size,
                "a derived statistic lacks an explanation");
        result.stats++;
        result.explanations++;
    }

    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index) {
        chum_character_upgrade_preview preview;
        chum_crew_member unchanged = baseline;
        chum_derived_stats purchased;
        game_state purchase;
        int cost = game_attribute_upgrade_cost(
            &baseline, (chum_attribute)index);
        if (!game_character_upgrade_preview(
                &baseline, CHUM_CHARACTER_ATTRIBUTES,
                index, &preview) ||
            memcmp(&baseline, &unchanged, sizeof baseline) != 0 ||
            !preview.available || !preview.affordable ||
            preview.cost != cost ||
            preview.current_rank != baseline.attributes[index] ||
            preview.next_rank != baseline.attributes[index] + 1 ||
            preview.changed_mask == 0u ||
            !character_derived_stats_match(
                &preview.before, &baseline_stats))
            return fail_test(
                error, error_size,
                "attribute preview is incomplete or mutates its source");
        game_init(&purchase);
        purchase.mode = GAME_MODE_CHARACTER;
        purchase.character_crew = 0;
        purchase.character_section = CHUM_CHARACTER_ATTRIBUTES;
        purchase.character_cursor = index;
        purchase.crew[0] = baseline;
        if (game_buy_attribute(
                &purchase, 0, (chum_attribute)index) !=
                GAME_EVENT_REWARD ||
            purchase.crew[0].attributes[index] !=
                preview.next_rank ||
            purchase.crew[0].advancement !=
                baseline.advancement - preview.cost ||
            !game_derive_stats(&purchase.crew[0], &purchased) ||
            !character_derived_stats_match(
                &preview.after, &purchased))
            return fail_test(
                error, error_size,
                "attribute preview differs from its purchase");
        result.attributes++;
        result.previews++;
        result.deltas++;
    }

    for (index = 0; index < CHUM_SKILL_COUNT; ++index) {
        chum_character_upgrade_preview preview;
        chum_crew_member unchanged = baseline;
        chum_derived_stats purchased;
        game_state purchase;
        int cost = game_skill_upgrade_cost(
            &baseline, (chum_skill)index);
        if (!game_character_upgrade_preview(
                &baseline, CHUM_CHARACTER_SKILLS,
                index, &preview) ||
            memcmp(&baseline, &unchanged, sizeof baseline) != 0 ||
            !preview.available || !preview.affordable ||
            preview.cost != cost ||
            preview.current_rank != baseline.skills[index] ||
            preview.next_rank != baseline.skills[index] + 1 ||
            preview.changed_mask == 0u ||
            !character_derived_stats_match(
                &preview.before, &baseline_stats))
            return fail_test(
                error, error_size,
                "skill preview is incomplete or mutates its source");
        game_init(&purchase);
        purchase.mode = GAME_MODE_CHARACTER;
        purchase.character_crew = 0;
        purchase.character_section = CHUM_CHARACTER_SKILLS;
        purchase.character_cursor = index;
        purchase.crew[0] = baseline;
        if (game_buy_skill(
                &purchase, 0, (chum_skill)index) !=
                GAME_EVENT_REWARD ||
            purchase.crew[0].skills[index] != preview.next_rank ||
            purchase.crew[0].advancement !=
                baseline.advancement - preview.cost ||
            !game_derive_stats(&purchase.crew[0], &purchased) ||
            !character_derived_stats_match(
                &preview.after, &purchased))
            return fail_test(
                error, error_size,
                "skill preview differs from its purchase");
        result.skills++;
        result.previews++;
        result.deltas++;
    }

    {
        chum_character_upgrade_preview preview;
        chum_crew_member capped = baseline;
        capped.attributes[CHUM_ATTRIBUTE_POWER] =
            CHUM_ATTRIBUTE_MAX;
        if (!game_character_upgrade_preview(
                &capped, CHUM_CHARACTER_ATTRIBUTES,
                CHUM_ATTRIBUTE_POWER, &preview) ||
            preview.available || preview.affordable ||
            preview.cost != -1 || preview.changed_mask != 0u ||
            preview.current_rank != CHUM_ATTRIBUTE_MAX ||
            preview.next_rank != CHUM_ATTRIBUTE_MAX ||
            !character_derived_stats_match(
                &preview.before, &preview.after))
            return fail_test(
                error, error_size,
                "attribute cap preview is not atomic");
        result.locks++;

        capped = baseline;
        capped.attributes[CHUM_ATTRIBUTE_REFLEX] = 1;
        capped.skills[CHUM_SKILL_FIREARMS] = 2;
        if (!game_character_upgrade_preview(
                &capped, CHUM_CHARACTER_SKILLS,
                CHUM_SKILL_FIREARMS, &preview) ||
            preview.available || preview.affordable ||
            preview.cost != -1 || preview.changed_mask != 0u ||
            preview.current_rank != 2 || preview.next_rank != 2 ||
            !character_derived_stats_match(
                &preview.before, &preview.after))
            return fail_test(
                error, error_size,
                "skill prerequisite preview is not atomic");
        result.locks++;

        capped = baseline;
        capped.advancement = 0;
        if (!game_character_upgrade_preview(
                &capped, CHUM_CHARACTER_SKILLS,
                CHUM_SKILL_SOCIAL, &preview) ||
            !preview.available || preview.affordable ||
            preview.cost < 0 || preview.changed_mask == 0u)
            return fail_test(
                error, error_size,
                "preview does not distinguish cost from affordability");
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_ATTRIBUTES ||
        game.character_cursor != 0)
        return fail_test(
            error, error_size,
            "character-sheet attribute page did not open");
    result.sections++;
    if (game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_SKILLS ||
        game.character_cursor != 0)
        return fail_test(
            error, error_size,
            "character-sheet skill page did not open");
    result.sections++;
    if (game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_DERIVED ||
        game.character_cursor != 0)
        return fail_test(
            error, error_size,
            "character-sheet derived page did not open");
    result.sections++;
    {
        chum_crew_member unchanged = game.crew[game.character_crew];
        game.character_cursor = CHUM_DERIVED_DEFENSE;
        if (game_action(&game) != GAME_EVENT_CONFIRM ||
            memcmp(
                &unchanged, &game.crew[game.character_crew],
                sizeof unchanged) != 0 ||
            strstr(game.message, "DEFENSE") == NULL ||
            strstr(game.message, "physical damage") == NULL)
            return fail_test(
                error, error_size,
                "derived-stat explanation action changed the build");
    }
    if (game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game.character_section != CHUM_CHARACTER_ATTRIBUTES)
        return fail_test(
            error, error_size,
            "character-sheet page cycle did not wrap");

    for (index = CHUM_CHARACTER_ATTRIBUTES;
         index < CHUM_CHARACTER_SECTION_COUNT; ++index) {
        uint8_t first[GAME_SAVE_BYTES];
        uint8_t second[GAME_SAVE_BYTES];
        game_state restored;
        game_init(&game);
        if (game_open_character(&game) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "character-sheet round-trip fixture did not open");
        game.character_section = index;
        game.character_cursor = character_section_size(index) - 1;
        if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0 ||
            restored.character_section != index ||
            restored.character_cursor !=
                character_section_size(index) - 1)
            return fail_test(
                error, error_size,
                "character-sheet page did not round-trip canonically");
        result.roundtrips++;
    }

    if (result.stats != CHUM_DERIVED_STAT_COUNT ||
        result.explanations != CHUM_DERIVED_STAT_COUNT ||
        result.attributes != CHUM_ATTRIBUTE_COUNT ||
        result.skills != CHUM_SKILL_COUNT ||
        result.previews !=
            CHUM_ATTRIBUTE_COUNT + CHUM_SKILL_COUNT ||
        result.deltas !=
            CHUM_ATTRIBUTE_COUNT + CHUM_SKILL_COUNT ||
        result.locks != 2 ||
        result.sections != CHUM_CHARACTER_SECTION_COUNT ||
        result.roundtrips != CHUM_CHARACTER_SECTION_COUNT)
        return fail_test(
            error, error_size,
            "character-sheet acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_equipment_preview_selftest(
    char *error, size_t error_size,
    chum_equipment_preview_report *report)
{
    chum_equipment_preview_report result = {0};
    game_state game;
    game_state unchanged;
    chum_equipment_preview preview;
    chum_derived_stats actual;
    uint32_t family_mask = 0u;
    int index;
    if (report) (void)memset(report, 0, sizeof *report);

    game_init(&game);
    game.credits = 1000;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment =
            game_content_equipment(index);
        unchanged = game;
        if (!equipment ||
            !game_equipment_preview(&game, 0, index, &preview) ||
            memcmp(&game, &unchanged, sizeof game) != 0 ||
            preview.current_equipment_id < 0 ||
            preview.price != equipment->price ||
            !preview.affordable ||
            preview.candidate_power != equipment->power ||
            preview.candidate_range != equipment->range ||
            preview.candidate_optimal_range !=
                equipment->optimal_range ||
            preview.candidate_action_cost !=
                equipment->action_cost ||
            preview.candidate_accuracy != equipment->accuracy ||
            preview.candidate_magazine != equipment->magazine ||
            preview.candidate_noise != equipment->noise ||
            preview.candidate_carry_bonus != equipment->carry_bonus ||
            preview.candidate_stealth_modifier !=
                equipment->stealth_modifier ||
            preview.carry_before != game_inventory_load(&game, 0) ||
            preview.carry_capacity !=
                game_inventory_capacity(&game, 0) ||
            preview.carry_capacity_after <
                CHUM_PERSONAL_CAPACITY ||
            preview.load_after <
                preview.carry_before ||
            preview.capacity_limit != CHUM_CYBERWARE_CAPACITY)
            return fail_test(
                error, error_size,
                "equipment record preview is incomplete or mutating");
        family_mask |=
            UINT32_C(1) << (unsigned int)equipment->slot;
        result.records++;
        result.nonmutating_checks++;
    }
    if (family_mask != UINT32_C(7))
        return fail_test(
            error, error_size,
            "equipment preview omits a slot family");
    result.families = 3;
    result.stat_fields = 9;

    game_init(&game);
    game.credits = 1000;
    game.mode = GAME_MODE_VENDOR;
    game.vendor_id = 1;
    game.area_id = 1;
    game.mission_stage = 1;
    game.economy_owner = 0;
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 1;
    if (!game_equipment_preview(&game, 0, 1, &preview) ||
        preview.current_equipment_id != 0 ||
        preview.current_power != 13 ||
        preview.candidate_power != 10 ||
        preview.current_range != 6 ||
        preview.candidate_range != 5 ||
        preview.current_optimal_range != 4 ||
        preview.candidate_optimal_range != 3 ||
        preview.current_action_cost != 1 ||
        preview.candidate_action_cost != 1 ||
        preview.current_accuracy != 2 ||
        preview.candidate_accuracy != 1 ||
        preview.current_magazine != 12 ||
        preview.candidate_magazine != 24 ||
        preview.current_noise != 6 ||
        preview.candidate_noise != 4 ||
        !preview.carry_fits || !preview.capacity_fits ||
        !preview.compatible || preview.derived_changed_mask != 0u ||
        game_vendor_buy(
            &game, 0, CHUM_INVENTORY_EQUIPMENT, 1) !=
            GAME_EVENT_REWARD ||
        !game_equip(&game, 0, CHUM_SLOT_WEAPON, 1) ||
        game.crew[0].weapon_id != 1)
        return fail_test(
            error, error_size,
            "weapon comparison differs from purchase or equip");
    result.compatibility_checks++;
    result.tradeoff_checks++;

    game_init(&game);
    game.credits = 1000;
    game.mode = GAME_MODE_VENDOR;
    game.vendor_id = 1;
    game.area_id = 1;
    game.mission_stage = 1;
    game.economy_owner = 0;
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 3;
    if (!game_equipment_preview(&game, 0, 3, &preview) ||
        preview.current_equipment_id != 4 ||
        preview.armor_after != preview.armor_before - 1 ||
        preview.current_carry_bonus != 0 ||
        preview.candidate_carry_bonus != 2 ||
        preview.current_stealth_modifier != -1 ||
        preview.candidate_stealth_modifier != 2 ||
        preview.carry_capacity_after !=
            CHUM_PERSONAL_CAPACITY + 2 ||
        !preview.carry_fits || !preview.compatible ||
        game_vendor_buy(
            &game, 0, CHUM_INVENTORY_EQUIPMENT, 3) !=
            GAME_EVENT_REWARD ||
        !game_equip(&game, 0, CHUM_SLOT_ARMOR, 3) ||
        member_armor(&game.crew[0]) != preview.armor_after)
        return fail_test(
            error, error_size,
            "armor comparison differs from purchase or equip");
    result.compatibility_checks++;
    result.tradeoff_checks++;

    game_init(&game);
    if (!apply_starter_archetype(
            &game, CHUM_ARCHETYPE_EMBER_SEER))
        return fail_test(
            error, error_size,
            "cyberware comparison fixture failed");
    game.credits = 1000;
    game.crew[0].owned_equipment_mask |= equipment_bit(6);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        !game_equipment_preview(&game, 0, 6, &preview) ||
        preview.installed || preview.capacity_before != 0 ||
        preview.capacity_after != 3 ||
        !preview.capacity_fits || !preview.compatible ||
        preview.magic_after != preview.magic_before - 6 ||
        preview.armor_after != preview.armor_before ||
        preview.derived_changed_mask !=
            ((UINT32_C(1) << CHUM_DERIVED_INITIATIVE) |
             (UINT32_C(1) << CHUM_DERIVED_DEFENSE) |
             (UINT32_C(1) << CHUM_DERIVED_FIREARMS) |
             (UINT32_C(1) << CHUM_DERIVED_CLOSE_COMBAT) |
             (UINT32_C(1) << CHUM_DERIVED_MAGIC)) ||
        game_cyberware_install(&game, 0, 6) !=
            GAME_EVENT_REWARD ||
        game_cyberware_capacity_used(&game.crew[0]) !=
            preview.capacity_after ||
        game_magic_rating(&game.crew[0]) != preview.magic_after ||
        !game_derive_stats(&game.crew[0], &actual) ||
        !character_derived_stats_match(
            &actual, &preview.derived_after))
        return fail_test(
            error, error_size,
            "cyberware preview differs from clinic installation");
    result.capacity_checks++;
    result.compatibility_checks++;
    result.tradeoff_checks++;

    if (!game_equipment_preview(&game, 0, 6, &preview) ||
        !preview.installed ||
        preview.capacity_before != 3 ||
        preview.capacity_after != 0 ||
        preview.magic_after != preview.magic_before ||
        game_cyberware_remove(&game, 0, 6) !=
            GAME_EVENT_REWARD ||
        game_cyberware_capacity_used(&game.crew[0]) !=
            preview.capacity_after ||
        game_magic_rating(&game.crew[0]) != preview.magic_after ||
        !game_derive_stats(&game.crew[0], &actual) ||
        !character_derived_stats_match(
            &actual, &preview.derived_after))
        return fail_test(
            error, error_size,
            "cyberware removal preview recovered lasting strain");
    result.capacity_checks++;
    result.tradeoff_checks++;

    game_init(&game);
    game.credits = 1000;
    game.crew[0].owned_equipment_mask |=
        equipment_bit(9) | equipment_bit(10);
    game.crew[0].installed_cyberware_mask =
        equipment_bit(6) | equipment_bit(9);
    game.crew[0].integrated_cyberware_mask =
        game.crew[0].installed_cyberware_mask;
    game.crew[0].cyberware_id = 9;
    sync_member_derived(&game.crew[0], false);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        !game_equipment_preview(&game, 0, 10, &preview) ||
        preview.capacity_before != 5 ||
        preview.capacity_after != 7 ||
        preview.capacity_fits || preview.compatible)
        return fail_test(
            error, error_size,
            "over-capacity cyberware preview is not blocked");
    {
        int credits = game.credits;
        uint64_t installed =
            game.crew[0].installed_cyberware_mask;
        if (game_cyberware_install(&game, 0, 10) !=
                GAME_EVENT_CONFIRM ||
            game.credits != credits ||
            game.crew[0].installed_cyberware_mask != installed)
            return fail_test(
                error, error_size,
                "over-capacity preview differs from clinic rejection");
    }
    result.capacity_checks++;
    result.compatibility_checks++;

    game_init(&game);
    game.crew[0].runner_state = CHUM_RUNNER_CAPTURED;
    if (!game_equipment_preview(&game, 0, 1, &preview) ||
        preview.accessible || preview.compatible)
        return fail_test(
            error, error_size,
            "absent-runner compatibility is not disclosed");
    result.compatibility_checks++;

    game_init(&game);
    game.crew[0].inventory[0] = CHUM_PERSONAL_CAPACITY;
    if (!game_equipment_preview(&game, 0, 1, &preview) ||
        preview.carry_before < CHUM_PERSONAL_CAPACITY ||
        preview.carry_fits || preview.compatible)
        return fail_test(
            error, error_size,
            "full-carry compatibility is not disclosed");
    result.compatibility_checks++;

    if (result.families != 3 ||
        result.records != CHUM_EQUIPMENT_COUNT ||
        result.stat_fields != 9 ||
        result.capacity_checks != 3 ||
        result.compatibility_checks != 6 ||
        result.tradeoff_checks != 4 ||
        result.nonmutating_checks != CHUM_EQUIPMENT_COUNT)
        return fail_test(
            error, error_size,
            "equipment-preview acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static const chum_area_link *area_link_to_destination(
    const game_state *game, int destination_id)
{
    const chum_area *area = current_area(game);
    size_t index;
    if (!area) return NULL;
    for (index = 0u; index < area->link_count; ++index)
        if (area->links[index].destination_area == destination_id)
            return &area->links[index];
    return NULL;
}

static bool place_adjacent_to_area_link(
    game_state *game, const chum_area_link *link,
    int *move_x, int *move_y)
{
    static const int directions[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };
    const chum_area *area = current_area(game);
    int direction_index;
    if (!game || !area || !link) return false;
    for (direction_index = 0;
         direction_index < 4; ++direction_index) {
        int x = link->source_x + directions[direction_index][0];
        int y = link->source_y + directions[direction_index][1];
        if (!tile_walkable(game, x, y) ||
            area_link_at(area, x, y))
            continue;
        game->player_x = x;
        game->player_y = y;
        if (move_x) *move_x = link->source_x - x;
        if (move_y) *move_y = link->source_y - y;
        return true;
    }
    return false;
}

static bool traverse_area_link_for_test(
    game_state *game, int destination_id,
    bool checked[CHUM_AREA_COUNT][CHUM_AREA_COUNT],
    int *checked_count, uint32_t *visited_mask)
{
    const chum_area_link *link =
        area_link_to_destination(game, destination_id);
    int source_id;
    int move_x;
    int move_y;
    if (!game || !checked || !checked_count || !visited_mask ||
        !link)
        return false;
    source_id = game->area_id;
    if (!place_adjacent_to_area_link(
            game, link, &move_x, &move_y) ||
        game_move(game, move_x, move_y) == GAME_EVENT_NONE ||
        game->area_id != destination_id)
        return false;
    if (!checked[source_id][destination_id]) {
        checked[source_id][destination_id] = true;
        (*checked_count)++;
    }
    *visited_mask |=
        UINT32_C(1) << (unsigned int)destination_id;
    return true;
}

static bool reject_area_link_for_test(
    game_state *game, int destination_id)
{
    const chum_area_link *link =
        area_link_to_destination(game, destination_id);
    uint32_t map_mask;
    uint32_t steps;
    int area_id;
    int campaign_hour;
    int player_x;
    int player_y;
    int move_x;
    int move_y;
    if (!game || !link ||
        !place_adjacent_to_area_link(
            game, link, &move_x, &move_y))
        return false;
    area_id = game->area_id;
    player_x = game->player_x;
    player_y = game->player_y;
    steps = game->steps;
    map_mask = game->map_mask;
    campaign_hour = game->campaign_hour;
    return game_move(game, move_x, move_y) == GAME_EVENT_CONFIRM &&
           game->area_id == area_id &&
           game->player_x == player_x &&
           game->player_y == player_y &&
           game->steps == steps &&
           game->map_mask == map_mask &&
           game->campaign_hour == campaign_hour &&
           (game->map_mask &
            (UINT32_C(1) <<
             (unsigned int)destination_id)) == 0u;
}

bool game_world_topology_selftest(
    char *error, size_t error_size,
    chum_world_topology_report *report)
{
    bool checked[CHUM_AREA_COUNT][CHUM_AREA_COUNT] = {{false}};
    chum_world_topology_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint32_t visited_mask = UINT32_C(1);
    int checked_count = 0;
    int area_id;
    if (!game_content_validate(error, error_size))
        return false;
    for (area_id = 0; area_id < CHUM_AREA_COUNT; ++area_id) {
        const chum_area *area = game_content_area(area_id);
        if (!area)
            return fail_test(
                error, error_size,
                "world topology area record is missing");
        result.areas++;
        result.directed_links += (int)area->link_count;
        if (area->kind == CHUM_AREA_EXTERIOR)
            result.exterior_districts++;
        else if (area->kind == CHUM_AREA_PUBLIC_INTERIOR)
            result.public_interiors++;
        else if (area->kind == CHUM_AREA_RESTRICTED_INTERIOR)
            result.restricted_interiors++;
        else if (area->kind == CHUM_AREA_MISSION_INSTANCE)
            result.mission_instances++;
    }

    game_init(&game);
    if (!reject_area_link_for_test(&game, 1))
        return fail_test(
            error, error_size,
            "mapped district admitted the crew before discovery");
    result.gate_rejections++;
    game.map_mask =
        (UINT32_C(1) << CHUM_DISTRICT_COUNT) - UINT32_C(1);
    if (!traverse_area_link_for_test(
            &game, CHUM_PUBLIC_INTERIOR_AREA,
            checked, &checked_count, &visited_mask) ||
        !traverse_area_link_for_test(
            &game, 0, checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "public interior did not traverse through normal movement");
    for (area_id = 0; area_id < CHUM_DISTRICT_COUNT - 1; ++area_id) {
        if (!traverse_area_link_for_test(
                &game, area_id + 1,
                checked, &checked_count, &visited_mask) ||
            !traverse_area_link_for_test(
                &game, area_id,
                checked, &checked_count, &visited_mask) ||
            !traverse_area_link_for_test(
                &game, area_id + 1,
                checked, &checked_count, &visited_mask))
            return fail_test(
                error, error_size,
                "district chain did not traverse both directions");
    }
    for (area_id = CHUM_MISSION_INSTANCE_AREA + 1;
         area_id < CHUM_AREA_COUNT; ++area_id) {
        const chum_area *interior = game_content_area(area_id);
        const chum_area *district;
        if (!interior ||
            interior->kind != CHUM_AREA_PUBLIC_INTERIOR)
            return fail_test(
                error, error_size,
                "appended public interior metadata is invalid");
        district = game_content_area(interior->district_id);
        if (!district)
            return fail_test(
                error, error_size,
                "public interior district is missing");
        game.area_id = interior->district_id;
        game.player_x = district->entry_x;
        game.player_y = district->entry_y;
        if (!traverse_area_link_for_test(
                &game, area_id,
                checked, &checked_count, &visited_mask) ||
            !traverse_area_link_for_test(
                &game, interior->district_id,
                checked, &checked_count, &visited_mask))
            return fail_test(
                error, error_size,
                "public service interior did not traverse both directions");
    }

    game_init(&game);
    game.area_id = CHUM_FACILITY_BATTLEFIELD;
    game.player_x =
        game_content_area(game.area_id)->entry_x;
    game.player_y =
        game_content_area(game.area_id)->entry_y;
    game.map_mask =
        (UINT32_C(1) << CHUM_DISTRICT_COUNT) - UINT32_C(1);
    if (!reject_area_link_for_test(
            &game, CHUM_RESTRICTED_INTERIOR_AREA))
        return fail_test(
            error, error_size,
            "restricted interior admitted the crew before clearance");
    result.gate_rejections++;
    game.mission_stage = CHUM_FACILITY_BATTLEFIELD;
    if (!traverse_area_link_for_test(
            &game, CHUM_RESTRICTED_INTERIOR_AREA,
            checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "cleared crew could not enter the restricted interior");
    if (!reject_area_link_for_test(
            &game, CHUM_MISSION_INSTANCE_AREA))
        return fail_test(
            error, error_size,
            "mission instance admitted the crew without an active mission");
    result.gate_rejections++;
    game.mission_id = CHUM_FACILITY_BATTLEFIELD;
    game.mission_phase = 1;
    if (!game_contract_begin_story(
            &game, game.mission_id))
        return fail_test(
            error, error_size,
            "mission-instance story contract did not initialize");
    prepare_facility(&game, CHUM_FACILITY_BATTLEFIELD);
    if (!traverse_area_link_for_test(
            &game, CHUM_MISSION_INSTANCE_AREA,
            checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "active mission could not enter its authored instance");
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        restored.area_id != CHUM_MISSION_INSTANCE_AREA ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "mission-instance position did not round-trip canonically");
    result.roundtrips++;
    game = restored;
    if (!traverse_area_link_for_test(
            &game, CHUM_RESTRICTED_INTERIOR_AREA,
            checked, &checked_count, &visited_mask) ||
        !traverse_area_link_for_test(
            &game, CHUM_FACILITY_BATTLEFIELD,
            checked, &checked_count, &visited_mask))
        return fail_test(
            error, error_size,
            "mission-instance return route did not remain open");

    result.visited_nodes = mask_count(visited_mask);
    if (result.areas != CHUM_AREA_COUNT ||
        result.exterior_districts != CHUM_DISTRICT_COUNT ||
        result.public_interiors != 20 ||
        result.restricted_interiors != 1 ||
        result.mission_instances != 1 ||
        result.directed_links != CHUM_AREA_LINK_COUNT ||
        checked_count != CHUM_AREA_LINK_COUNT ||
        result.visited_nodes != CHUM_AREA_COUNT ||
        result.gate_rejections != 3 ||
        result.roundtrips != 1 ||
        !game_validate(&game, error, error_size))
        return fail_test(
            error, error_size,
            "world topology acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static const chum_area_action *area_action_by_id(
    int area_id, const char *identifier)
{
    const chum_area *area = game_content_area(area_id);
    size_t index;
    if (!area || !identifier) return NULL;
    for (index = 0u; index < area->action_count; ++index)
        if (strcmp(area->actions[index].id, identifier) == 0)
            return &area->actions[index];
    return NULL;
}

static bool place_adjacent_to_area_action(
    game_state *game, const chum_area_action *action,
    int *move_x, int *move_y)
{
    static const int directions[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };
    const chum_area *area = current_area(game);
    int direction_index;
    if (!game || !area || !action) return false;
    for (direction_index = 0;
         direction_index < 4; ++direction_index) {
        int x = action->x + directions[direction_index][0];
        int y = action->y + directions[direction_index][1];
        if (!tile_walkable(game, x, y) ||
            area_action_at(
                area, x, y, CHUM_AREA_TRIGGER_STEP))
            continue;
        game->player_x = x;
        game->player_y = y;
        if (move_x) *move_x = action->x - x;
        if (move_y) *move_y = action->y - y;
        return true;
    }
    return false;
}

bool game_area_action_selftest(
    char *error, size_t error_size,
    chum_area_action_report *report)
{
    chum_area_action_report result = {0};
    const chum_area_action *action;
    const chum_area_link *link;
    uint32_t verb_mask = 0u;
    game_state game;
    int area_id;
    int move_x;
    int move_y;
    if (!game_content_validate(error, error_size))
        return false;
    for (area_id = 0; area_id < CHUM_AREA_COUNT; ++area_id) {
        const chum_area *area = game_content_area(area_id);
        size_t action_index;
        if (!area)
            return fail_test(
                error, error_size,
                "area-action fixture omits an area record");
        result.areas++;
        for (action_index = 0u;
             action_index < area->action_count; ++action_index) {
            action = &area->actions[action_index];
            result.actions++;
            verb_mask |=
                UINT32_C(1) << (unsigned int)action->verb;
            if (action->trigger == CHUM_AREA_TRIGGER_ACTION)
                result.action_triggers++;
            else if (action->trigger == CHUM_AREA_TRIGGER_STEP)
                result.step_triggers++;
        }
    }
    result.verbs = mask_count(verb_mask);

    game_init(&game);
    action = area_action_by_id(0, "null-market-inspect");
    if (!action) return fail_test(
        error, error_size, "inspect fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_WORLD ||
        strcmp(game.message, action->message) != 0)
        return fail_test(
            error, error_size,
            "inspect fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    action = area_action_by_id(0, "mara-velle-converse");
    if (!action) return fail_test(
        error, error_size, "converse fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_DIALOGUE ||
        game.dialogue_id != action->target_id)
        return fail_test(
            error, error_size,
            "converse fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    action = area_action_by_id(0, "null-market-safehouse");
    if (!action) return fail_test(
        error, error_size, "use fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_SERVICES)
        return fail_test(
            error, error_size,
            "use fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    game.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    action = area_action_by_id(
        0, "null-market-to-mara-back-room");
    link = action ? area_link_at(
        current_area(&game), action->x, action->y) : NULL;
    if (!action || !link ||
        !place_adjacent_to_area_link(
            &game, link, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_CONFIRM ||
        game.area_id != CHUM_PUBLIC_INTERIOR_AREA)
        return fail_test(
            error, error_size,
            "enter fixture did not execute through the generic action path");
    result.fixture_executions++;

    action = area_action_by_id(
        CHUM_PUBLIC_INTERIOR_AREA,
        "mara-back-room-to-null-market");
    link = action ? area_link_at(
        current_area(&game), action->x, action->y) : NULL;
    if (!action || !link ||
        !place_adjacent_to_area_link(
            &game, link, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_CONFIRM ||
        game.area_id != 0)
        return fail_test(
            error, error_size,
            "leave fixture did not execute through the generic action path");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = CHUM_PUBLIC_INTERIOR_AREA;
    action = area_action_by_id(
        CHUM_PUBLIC_INTERIOR_AREA, "mara-back-room-contact");
    if (!action)
        return fail_test(
            error, error_size,
            "public contact fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_TERMINAL ||
        game.terminal_section != CHUM_TERMINAL_CONTACTS ||
        (game.contact_mask & UINT32_C(1)) == 0u)
        return fail_test(
            error, error_size,
            "public contact did not open its persistent dossier");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = 11;
    action = area_action_by_id(11, "purl-exchange-vendor");
    if (!action)
        return fail_test(
            error, error_size,
            "public vendor fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_VENDOR ||
        game.vendor_id != 0)
        return fail_test(
            error, error_size,
            "public vendor did not open its district supplier");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = 12;
    action = area_action_by_id(12, "ro-ferry-office-service");
    if (!action)
        return fail_test(
            error, error_size,
            "public service fixture action is missing");
    game.player_x = action->x;
    game.player_y = action->y;
    if (game_action(&game) != GAME_EVENT_CONFIRM ||
        game.mode != GAME_MODE_SERVICES ||
        game.service_cursor != CHUM_SERVICE_TRANSIT_FORWARD ||
        !game_service_available(
            &game, CHUM_SERVICE_TRANSIT_BACK) ||
        game_service_available(&game, CHUM_SERVICE_CLINIC))
        return fail_test(
            error, error_size,
            "public service did not enforce its authored menu");
    result.fixture_executions++;

    game_init(&game);
    game.area_id = CHUM_FACILITY_BATTLEFIELD;
    game.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    action = area_action_by_id(
        CHUM_FACILITY_BATTLEFIELD,
        "kestrel-lab-extraction");
    if (!action ||
        !place_adjacent_to_area_action(
            &game, action, &move_x, &move_y) ||
        game_move(&game, move_x, move_y) != GAME_EVENT_CONFIRM ||
        game.area_id != CHUM_FACILITY_BATTLEFIELD ||
        strcmp(
            game.message,
            "Extraction is cold until the mission objective is secured.") != 0)
        return fail_test(
            error, error_size,
            "context fixture did not execute through the generic action path");
    result.fixture_executions++;

    if (result.areas != CHUM_AREA_COUNT ||
        result.actions != CHUM_AREA_ACTION_COUNT ||
        result.verbs != CHUM_AREA_VERB_CONTEXT + 1 ||
        result.action_triggers != 100 ||
        result.step_triggers != 74 ||
        result.fixture_executions != 9 ||
        !game_validate(&game, error, error_size))
        return fail_test(
            error, error_size,
            "area-action acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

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
        if (game_back(&game) != GAME_EVENT_CONFIRM ||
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
    return game_back(game) == GAME_EVENT_CONFIRM;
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
        if (game_back(game) != GAME_EVENT_CONFIRM)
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
        !route_world_to(game, 'P') ||
        game_open_services(game) == GAME_EVENT_NONE)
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
    bool negotiated_site_route =
        mission_index == CHUM_MISSION_COUNT - 1 &&
        choice_index == 3;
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
    if (game_action(game) == GAME_EVENT_NONE ||
        game_dialogue_choose(game, choice_index) == GAME_EVENT_NONE)
        return false;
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
            &authored_first, 1, authored,
            authored->default_posture);
        repeated_action = companion_ai_step(
            &authored_second, 1, authored,
            authored->default_posture);
        generated_action = companion_ai_step(
            &generated_first, 1, generated,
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
                &retreat, 1, profile,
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
