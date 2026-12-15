#ifndef CHUMRUNNER_GAME_H
#define CHUMRUNNER_GAME_H

#include "kilix_game_kit.h"
#include "kilix_story.h"
#include "kilix_top_down.h"
#include "kilix_world.h"
#include "kilix_world_top_down.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GAME_LOGICAL_WIDTH 320
#define GAME_LOGICAL_HEIGHT 240
#define GAME_WORLD_COLUMNS 20
#define GAME_WORLD_ROWS 16
#define CHUM_WORLD_POSITION_SCALE 4096
#define CHUM_WORLD_MOVE_SPEED 512
#define CHUM_WORLD_DIAGONAL_SPEED 362
#define CHUM_WORLD_FOOTPRINT_HALF_WIDTH 1344
#define CHUM_WORLD_FOOTPRINT_HEIGHT 1024
#define CHUM_WORLD_ACTOR_FOOT_OFFSET_Y 1408
#define CHUM_WORLD_CONTACT_FOOT_OFFSET_Y 1792
#define CHUM_ENCOUNTER_COLUMNS GAME_WORLD_COLUMNS
#define CHUM_ENCOUNTER_ROWS GAME_WORLD_ROWS
#define GAME_SAVE_BYTES 4096u
#define GAME_AUDIO_CUE_COUNT 40u
#define GAME_AUDIO_EVENT_MASK_BITS 32u

#define CHUM_CREW_COUNT 3
#define CHUM_STARTER_ARCHETYPE_COUNT 3
#define CHUM_ATTRIBUTE_COUNT 6
#define CHUM_SKILL_COUNT 6
#define CHUM_DERIVED_STAT_COUNT 10
#define CHUM_DISTRICT_COUNT 8
#define CHUM_AREA_COUNT 30
#define CHUM_AREA_LINK_COUNT 58
#define CHUM_AREA_ACTION_COUNT 174
#define CHUM_AREA_VISIT_COUNT 6
#define CHUM_AREA_VISIT_MAX_PER_AREA 8
#define CHUM_AREA_VISIT_ACTION_MESSAGE_MAX 4
#define CHUM_AREA_VISIT_POPULATION_MAX UINT32_C(15)
#define CHUM_CONTRACT_OPPORTUNITY_COUNT 8
#define CHUM_MISSION_COUNT 12
#define CHUM_MISSION_GOAL_COUNT 52
#define CHUM_CONTRACT_GOAL_MAX 7
#define CHUM_DIALOGUE_COUNT 12
#define CHUM_DIALOGUE_CHOICE_MAX 4
#define CHUM_DIALOGUE_REQUIREMENT_SUMMARY_BYTES 192u
#define CHUM_INTERLUDE_COUNT 2
#define CHUM_ITEM_COUNT 4
#define CHUM_WEAPON_COUNT 16
#define CHUM_ARMOR_COUNT 16
#define CHUM_INSTALLABLE_CYBERWARE_COUNT 18
#define CHUM_CYBERWARE_RECORD_COUNT 19
#define CHUM_EQUIPMENT_COUNT 51
#define CHUM_UNAUGMENTED_EQUIPMENT 8
#define CHUM_SPELL_COUNT 18
#define CHUM_CYBERDECK_COUNT 3
#define CHUM_PROGRAM_COUNT 12
#define CHUM_MATRIX_FILE_COUNT 8
#define CHUM_MATRIX_ICE_COUNT 5
#define CHUM_MATRIX_OBJECTIVE_COUNT 8
#define CHUM_MATRIX_SYSTEM_COUNT 13
#define CHUM_AMMO_COUNT 3
#define CHUM_VENDOR_COUNT 5
#define CHUM_FACTION_COUNT 5
#define CHUM_RUNNER_AI_PROFILE_COUNT 3
#define CHUM_RECRUITABLE_RUNNER_COUNT 10
#define CHUM_CONTACT_COUNT 31
#define CHUM_CONTACT_ROLE_COUNT 7
#define CHUM_CLUE_COUNT 14
#define CHUM_RUN_FAMILY_COUNT 7
#define CHUM_RUN_TEMPLATE_VARIANTS 3
#define CHUM_RUN_TEMPLATE_COUNT 21
#define CHUM_KEY_ITEM_COUNT 12
#define CHUM_CONTRACT_HISTORY_COUNT 8
#define CHUM_PERSONAL_CAPACITY 12
#define CHUM_STASH_CAPACITY 96
#define CHUM_CYBERWARE_CAPACITY 6
#define CHUM_ENEMY_ARCHETYPE_COUNT 36
#define CHUM_ENEMY_ROLE_COUNT 12
#define CHUM_ENEMY_KIND_COUNT 6
#define CHUM_ENEMY_TACTIC_COUNT 3
#define CHUM_ENEMY_VISUAL_COUNT 4
#define CHUM_ENEMY_MAX 3
#define CHUM_SITE_KIT_COUNT 12
#define CHUM_SITE_ROUTE_COUNT 5
#define CHUM_BATTLEFIELD_COUNT 12
#define CHUM_BATTLE_COLUMNS 10
#define CHUM_BATTLE_ROWS 7
#define CHUM_FIXED_UPDATE_HZ UINT32_C(30)
#define CHUM_COMBAT_CADENCE_TICKS UINT32_C(24)
#define CHUM_STANDARD_ATTACK_TICKS 12
#define CHUM_FEEDBACK_LATENCY_TICKS 2
/*
 * During ordinary traversal a context message stays on the bar for two
 * seconds plus a reading allowance of fifteen characters a second, then
 * clears. Slow text speed doubles the hold.
 */
#define CHUM_MESSAGE_HOLD_TICKS UINT32_C(60)
#define CHUM_MESSAGE_HOLD_TICKS_PER_CHARACTER UINT32_C(2)
#define CHUM_MELEE_BASE_DAMAGE 5
#define CHUM_AMBUSH_DAMAGE_NUMERATOR 5
#define CHUM_AMBUSH_DAMAGE_DENOMINATOR 2
#define CHUM_WAKE_NOISE_DIVISOR 4
#define CHUM_ATTACK_NO_WEAPON_NOISE 8
#define CHUM_PANIC_DAMAGE_DIVISOR 4
#define CHUM_KILLZONE_DEFEAT_THRESHOLD 2
#define CHUM_KILLZONE_RADIUS 1
#define CHUM_ENEMY_ATTACK_TICKS 12
#define CHUM_SPECIAL_FEEDBACK_TICKS 18
#define CHUM_MATRIX_COLUMNS 7
#define CHUM_MATRIX_ROWS 5
#define CHUM_CINEMATIC_MAX 32
#define CHUM_CINEMATIC_CAPTION_LINES 2

/*
 * Version-17 dialogue storage is partitioned explicitly so a completed
 * LOW TIDE response and an in-flight response card survive save/load without
 * adding a second story-state field.  Keep the literal shifts stable: future
 * dialogue growth requires a save migration rather than reinterpretation.
 */
#define CHUM_DIALOGUE_COMPLETION_MASK UINT32_C(0x00000fff)
#define CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT 12u
#define CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK UINT32_C(0x003ff000)
#define CHUM_SAFEHOUSE_CALLBACK_PENDING_SHIFT 22u
#define CHUM_SAFEHOUSE_CALLBACK_PENDING_MASK UINT32_C(0xffc00000)

_Static_assert(
    CHUM_DIALOGUE_COUNT <= CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT,
    "dialogue completion bits overlap safehouse callback history");
_Static_assert(
    CHUM_SAFEHOUSE_CALLBACK_PENDING_SHIFT +
        CHUM_RECRUITABLE_RUNNER_COUNT == 32u,
    "safehouse callback bit layout no longer fills one uint32_t");

/*
 * Durable story-context facts reuse previously reserved consequence bits so
 * v17 saves remain wire-compatible. Dialogue outcome bits occupy 0..11 and
 * permanent roster loss occupies bit 31.
 */
#define CHUM_CONSEQUENCE_MATRIX_SHIFT 12u
#define CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE UINT32_C(0x01000000)
#define CHUM_CONSEQUENCE_ALARM_HISTORY UINT32_C(0x02000000)
#define CHUM_CONSEQUENCE_ROUTE_QUIET UINT32_C(0x04000000)
#define CHUM_CONSEQUENCE_ROUTE_LOUD UINT32_C(0x08000000)
#define CHUM_CONSEQUENCE_ROUTE_TECHNICAL UINT32_C(0x10000000)
#define CHUM_CONSEQUENCE_ROUTE_MAGICAL UINT32_C(0x20000000)
#define CHUM_CONSEQUENCE_ROUTE_ESCAPED UINT32_C(0x40000000)

/* Updated only after deterministic release-gate output is reviewed. */
#define GAME_EXPECTED_SELFTEST_CRC UINT32_C(0xda90be1e)
#define GAME_EXPECTED_ECONOMY_CRC UINT32_C(0x0c9af8d4)
#define GAME_EXPECTED_CONTRACT_CRC UINT32_C(0x1098c00a)
#define GAME_EXPECTED_RENDER_CRC UINT32_C(0x1cf0b864)
#define GAME_EXPECTED_RECOIL_RENDER_CRC UINT32_C(0xccc035ac)
#define GAME_EXPECTED_ENEMY_ATTACK_RENDER_CRC UINT32_C(0x96855a65)
#define GAME_EXPECTED_MELEE_RENDER_CRC UINT32_C(0xf1011a9a)
#define GAME_EXPECTED_SPELL_RENDER_CRC UINT32_C(0xfc994df6)
#define GAME_EXPECTED_SPELL_RESIST_RENDER_CRC UINT32_C(0xf51243ab)
#define GAME_EXPECTED_SPELL_REDUCED_RENDER_CRC UINT32_C(0x3367f703)
#define GAME_EXPECTED_CYBERWARE_RENDER_CRC UINT32_C(0x83d4de03)
#define GAME_EXPECTED_COOLDOWN_RENDER_CRC UINT32_C(0x0525a8f4)
#define GAME_EXPECTED_IMPACT_REACTION_RENDER_CRC UINT32_C(0x1d56bf5b)
#define GAME_EXPECTED_RELOAD_RENDER_CRC UINT32_C(0xb810c7cb)
#define GAME_EXPECTED_SUPPORT_RENDER_CRC UINT32_C(0x57bf7b92)
#define GAME_EXPECTED_ENEMY_DEFEATED_RENDER_CRC UINT32_C(0x9c84af93)
#define GAME_EXPECTED_ACTOR_DIRECTION_DOWN_CRC UINT32_C(0x3d6a3ea6)
#define GAME_EXPECTED_ACTOR_DIRECTION_LEFT_CRC UINT32_C(0x0fcdcf6f)
#define GAME_EXPECTED_ACTOR_DIRECTION_RIGHT_CRC UINT32_C(0xe52a6c54)
#define GAME_EXPECTED_ACTOR_DIRECTION_UP_CRC UINT32_C(0xa7768c70)
#define GAME_EXPECTED_RUNNER_CATALOG_A_CRC UINT32_C(0x825225f4)
#define GAME_EXPECTED_RUNNER_CATALOG_B_CRC UINT32_C(0xfeab7e8a)
#define GAME_EXPECTED_RUNNER_CATALOG_C_CRC UINT32_C(0x8b17aff8)
#define GAME_EXPECTED_RUNNER_CATALOG_D_CRC UINT32_C(0x3bd709eb)
#define GAME_EXPECTED_HOSTILE_CATALOG_A_CRC UINT32_C(0x713d8014)
#define GAME_EXPECTED_HOSTILE_CATALOG_B_CRC UINT32_C(0xecd5006c)
#define GAME_EXPECTED_HOSTILE_CATALOG_C_CRC UINT32_C(0xbfb17e22)
#define GAME_EXPECTED_HOSTILE_CATALOG_D_CRC UINT32_C(0x1cd4d442)
#define GAME_EXPECTED_MARA_ACTOR_CRC UINT32_C(0x1bac7eea)
#define GAME_EXPECTED_CAMPAIGN_CRC UINT32_C(0xeab42569)
#define GAME_EXPECTED_CAMPAIGN_ROUTE_LOW_CRC UINT32_C(0xba97abd3)
#define GAME_EXPECTED_CAMPAIGN_ROUTE_MEDIAN_CRC UINT32_C(0xe9149721)
#define GAME_EXPECTED_CAMPAIGN_ROUTE_HIGH_CRC UINT32_C(0xe6d7e92d)
#define GAME_EXPECTED_CAMPAIGN_ROUTE_AGGREGATE_CRC UINT32_C(0x7eaf7d2b)
#define GAME_EXPECTED_ENCOUNTER_AWARENESS_CRC UINT32_C(0x18ad78bb)
#define GAME_EXPECTED_WORLD_RENDER_CRC UINT32_C(0xe095fe3c)
#define GAME_EXPECTED_WORLD_AMBIENT_RENDER_CRC UINT32_C(0xa79da188)
#define GAME_EXPECTED_WORLD_OCCLUSION_RENDER_CRC UINT32_C(0xc83ad41d)
#define GAME_EXPECTED_DIALOGUE_RENDER_CRC UINT32_C(0x8959bd1e)
#define GAME_EXPECTED_MATRIX_RENDER_CRC UINT32_C(0xc4724239)
#define GAME_EXPECTED_MATRIX_UI_KEYBOARD_CRC UINT32_C(0x7a081eb0)
#define GAME_EXPECTED_MATRIX_UI_CONTROLLER_CRC UINT32_C(0x9ffe5fcb)
#define GAME_EXPECTED_MATRIX_UI_WORKFLOW_CRC UINT32_C(0x6c02d17e)
#define GAME_EXPECTED_MATRIX_TRAVEL_CRC UINT32_C(0xc489921b)
#define GAME_EXPECTED_MATRIX_TRAVEL_REDUCED_CRC UINT32_C(0x7371f806)
#define GAME_EXPECTED_MATRIX_ICE_IDLE_CRC UINT32_C(0x0e6eb5ee)
#define GAME_EXPECTED_MATRIX_ICE_ENTRANCE_CRC UINT32_C(0x36fabd8f)
#define GAME_EXPECTED_MATRIX_ICE_ATTACK_CRC UINT32_C(0xae68399f)
#define GAME_EXPECTED_MATRIX_ICE_BLOCK_CRC UINT32_C(0xc59c7473)
#define GAME_EXPECTED_MATRIX_ICE_DAMAGE_CRC UINT32_C(0x13990a24)
#define GAME_EXPECTED_MATRIX_ICE_DEFEATED_CRC UINT32_C(0xd0df3b6d)
#define GAME_EXPECTED_EQUIPMENT_PREVIEW_WEAPON_CRC UINT32_C(0x26c29785)
#define GAME_EXPECTED_EQUIPMENT_PREVIEW_ARMOR_CRC UINT32_C(0xa9fdc8fa)
#define GAME_EXPECTED_EQUIPMENT_PREVIEW_CYBERWARE_CRC UINT32_C(0x88bbf1fe)
#define GAME_EXPECTED_CONVERSATION_REVEAL_CRC UINT32_C(0x2957e5c8)
#define GAME_EXPECTED_CONVERSATION_READY_CRC UINT32_C(0x0490ac54)
#define GAME_EXPECTED_CONVERSATION_PRINCIPAL_CRC UINT32_C(0x8b4e41ee)
#define GAME_EXPECTED_IDENTITY_ITEMS_CRC UINT32_C(0x851d8656)
#define GAME_EXPECTED_IDENTITY_EQUIPMENT_CRC UINT32_C(0xe46430e0)
#define GAME_EXPECTED_IDENTITY_SPELL_SERVICE_CRC UINT32_C(0xda05c74c)
#define GAME_EXPECTED_IDENTITY_PROGRAM_SERVICE_CRC UINT32_C(0xf5b16679)
#define GAME_EXPECTED_IDENTITY_RUNNER_SERVICE_CRC UINT32_C(0x83a84ec4)
#define GAME_EXPECTED_IDENTITY_MATRIX_CRC UINT32_C(0x17b7ccaa)
#define GAME_EXPECTED_IDENTITY_ENCOUNTER_CRC UINT32_C(0x51795a01)
#define GAME_EXPECTED_IDENTITY_CINEMATIC_CRC UINT32_C(0xe5e0e56a)
#define GAME_EXPECTED_BRINE_RENDER_CRC UINT32_C(0x4782d245)
#define GAME_EXPECTED_AREA_REVISIT_BASELINE_CRC UINT32_C(0x1fe5b957)
#define GAME_EXPECTED_AREA_REVISIT_PATCH_CRC UINT32_C(0x898bc6f9)
#define GAME_EXPECTED_AREA_REVISIT_DESTROYED_CRC UINT32_C(0xd48adcd9)
#define GAME_EXPECTED_AREA_REVISIT_REWRITTEN_CRC UINT32_C(0x51fd4211)
#define GAME_EXPECTED_AREA_REVISIT_MANUAL_CRC UINT32_C(0xca616015)
#define GAME_EXPECTED_SUMP_RENDER_CRC UINT32_C(0xf31d8a39)
#define GAME_EXPECTED_CINDER_RENDER_CRC UINT32_C(0x18cff227)
#define GAME_EXPECTED_PALE_RENDER_CRC UINT32_C(0x22c29c01)
#define GAME_EXPECTED_GLASSBANK_RENDER_CRC UINT32_C(0x5e2c8ddf)
#define GAME_EXPECTED_CLINIC_RENDER_CRC UINT32_C(0x064884b3)
#define GAME_EXPECTED_IDENTITY_RENDER_CRC UINT32_C(0x11914051)
#define GAME_EXPECTED_NULL_MARKET_LANDMARKS_RENDER_CRC UINT32_C(0x17d83f2b)
#define GAME_EXPECTED_NULL_MARKET_LANDMARKS_ENCOUNTER_CRC UINT32_C(0x32c3d758)
#define GAME_EXPECTED_NULL_MARKET_FERRY_RENDER_CRC UINT32_C(0x4891ceb1)
#define GAME_EXPECTED_INTERLUDE_RENDER_CRC UINT32_C(0x6bce017c)
#define GAME_EXPECTED_ACT2_INTERLUDE_RENDER_CRC UINT32_C(0x1ef71c71)
#define GAME_EXPECTED_NEW_GAME_RENDER_CRC UINT32_C(0x8604ae9a)
#define GAME_EXPECTED_ONBOARDING_RENDER_CRC UINT32_C(0xfff52e7a)
#define GAME_EXPECTED_CHARACTER_RENDER_CRC UINT32_C(0x6bd95b0a)
#define GAME_EXPECTED_CHARACTER_DERIVED_RENDER_CRC UINT32_C(0x2663d618)
#define GAME_EXPECTED_INVENTORY_RENDER_CRC UINT32_C(0x24a2747e)
#define GAME_EXPECTED_VENDOR_RENDER_CRC UINT32_C(0x6ae72474)
#define GAME_EXPECTED_SERVICES_RENDER_CRC UINT32_C(0x7f6bc48e)
#define GAME_EXPECTED_SAFEHOUSE_CALLBACK_RENDER_CRC UINT32_C(0x8cb11a12)
#define GAME_EXPECTED_TERMINAL_RENDER_CRC UINT32_C(0x093841f1)
#define GAME_EXPECTED_CINEMATIC_FIRST_CRC UINT32_C(0x9bf3aa19)
#define GAME_EXPECTED_CINEMATIC_FINAL_CRC UINT32_C(0xbd826d9f)
#define GAME_EXPECTED_CINEMATIC_REDUCED_CRC UINT32_C(0x1eab462d)
#define GAME_EXPECTED_CINEMATIC_CHOIR_CRC UINT32_C(0x9831b2e8)
#define GAME_EXPECTED_CINEMATIC_NAMES_CRC UINT32_C(0xa28d0d78)
#define GAME_EXPECTED_CINEMATIC_EXTRACTION_CRC UINT32_C(0xeb6a575c)
#define GAME_EXPECTED_CINEMATIC_HOPEFUL_CRC UINT32_C(0xb1ce8d3e)
#define GAME_EXPECTED_CINEMATIC_PRICE_CRC UINT32_C(0xc443280e)
#define GAME_EXPECTED_CINEMATIC_BREAKWATER_CRC UINT32_C(0xfbc02381)
#define GAME_EXPECTED_CINEMATIC_GLASS_HARBOR_CRC UINT32_C(0xe01a6591)
#define GAME_EXPECTED_CINEMATIC_JOURNAL_CRC UINT32_C(0x46171066)
#define GAME_EXPECTED_CINEMATIC_MISSING_CRC UINT32_C(0xba3ba863)
#define GAME_EXPECTED_ACCESSIBILITY_SMALL_CRC UINT32_C(0x10659cd0)
#define GAME_EXPECTED_ACCESSIBILITY_MEDIUM_CRC UINT32_C(0xe095fe3c)
#define GAME_EXPECTED_ACCESSIBILITY_LARGE_CRC UINT32_C(0xbe85421c)
#define GAME_EXPECTED_ACCESSIBILITY_TACTICAL_CRC UINT32_C(0x84fe4959)
#define GAME_EXPECTED_ACCESSIBILITY_REDUCED_CRC UINT32_C(0x16da075c)
#define GAME_MIXED_SOAK_UPDATE_HZ UINT32_C(30)
#define GAME_MIXED_SOAK_QUARTER_UPDATES UINT32_C(27000)
#define GAME_MIXED_SOAK_QUARTERS UINT32_C(96)
#define GAME_MIXED_SOAK_BOUNDARY_UPDATES UINT32_C(120)

typedef enum game_mode {
    GAME_MODE_WORLD = 0,
    GAME_MODE_ENCOUNTER = 1,
    GAME_MODE_MATRIX = 2,
    GAME_MODE_DIALOGUE = 3,
    GAME_MODE_CINEMATIC = 4,
    GAME_MODE_JOURNAL = 5,
    GAME_MODE_INTERLUDE = 6,
    GAME_MODE_NEW_GAME = 7,
    GAME_MODE_CHARACTER = 8,
    GAME_MODE_INVENTORY = 9,
    GAME_MODE_VENDOR = 10,
    GAME_MODE_SERVICES = 11,
    GAME_MODE_TERMINAL = 12
} game_mode;

typedef enum game_prompt_device {
    GAME_PROMPT_KEYBOARD = 0,
    GAME_PROMPT_CONTROLLER = 1
} game_prompt_device;

typedef enum game_text_speed {
    GAME_TEXT_SPEED_SLOW = 0,
    GAME_TEXT_SPEED_NORMAL = 1,
    GAME_TEXT_SPEED_FAST = 2,
    GAME_TEXT_SPEED_INSTANT = 3
} game_text_speed;

typedef enum game_battle_speed {
    GAME_BATTLE_SPEED_DELIBERATE = 0,
    GAME_BATTLE_SPEED_NORMAL = 1,
    GAME_BATTLE_SPEED_FAST = 2
} game_battle_speed;

typedef enum game_hold_action_mode {
    GAME_HOLD_ACTIONS_HOLD = 0,
    GAME_HOLD_ACTIONS_TOGGLE = 1
} game_hold_action_mode;

typedef enum game_tactical_assist {
    GAME_TACTICAL_ASSIST_PREVIEW = 0,
    GAME_TACTICAL_ASSIST_QUICK = 1
} game_tactical_assist;

/* Runtime difficulty chosen in settings. It is not part of the campaign
   save: STANDARD is the authored balance and leaves every rule unchanged. */
typedef enum game_difficulty {
    GAME_DIFFICULTY_STANDARD = 0,
    GAME_DIFFICULTY_STORY = 1,
    GAME_DIFFICULTY_HARDBOILED = 2,
    GAME_DIFFICULTY_COUNT = 3
} game_difficulty;

typedef enum game_player_facing {
    GAME_PLAYER_DOWN = 0,
    GAME_PLAYER_LEFT = 1,
    GAME_PLAYER_RIGHT = 2,
    GAME_PLAYER_UP = 3
} game_player_facing;

typedef enum game_event {
    GAME_EVENT_NONE = 0,
    GAME_EVENT_CONFIRM = 1,
    GAME_EVENT_ENCOUNTER = 2,
    GAME_EVENT_SAVE = 3,
    GAME_EVENT_ATTACK = 4,
    GAME_EVENT_HIT = 5,
    GAME_EVENT_MATRIX = 6,
    GAME_EVENT_MATRIX_SUCCESS = 7,
    GAME_EVENT_TRACE = 8,
    GAME_EVENT_REWARD = 9,
    GAME_EVENT_CINEMATIC = 10,
    GAME_EVENT_MELEE = 11,
    GAME_EVENT_MELEE_HIT = 12
} game_event;

typedef enum game_audio_cue {
    GAME_AUDIO_CONFIRM = 0,
    GAME_AUDIO_ENCOUNTER = 1,
    GAME_AUDIO_SAVE = 2,
    GAME_AUDIO_ATTACK = 3,
    GAME_AUDIO_HIT = 4,
    GAME_AUDIO_MATRIX = 5,
    GAME_AUDIO_MATRIX_SUCCESS = 6,
    GAME_AUDIO_TRACE = 7,
    GAME_AUDIO_REWARD = 8,
    GAME_AUDIO_DIALOGUE = 9,
    GAME_AUDIO_ALARM_RAISE = 10,
    GAME_AUDIO_ALARM_CLEAR = 11,
    GAME_AUDIO_AMBIENCE_WORLD = 12,
    GAME_AUDIO_MUSIC_WORLD = 13,
    GAME_AUDIO_MUSIC_COMBAT = 14,
    GAME_AUDIO_MUSIC_MATRIX = 15,
    GAME_AUDIO_MELEE = 16,
    GAME_AUDIO_MAGIC_CAST = 17,
    GAME_AUDIO_MAGIC_IMPACT = 18,
    GAME_AUDIO_MAGIC_RESIST = 19,
    GAME_AUDIO_MAGIC_DRAIN = 20,
    GAME_AUDIO_CYBERWARE_ACTIVATE = 21,
    GAME_AUDIO_COOLDOWN = 22,
    GAME_AUDIO_AMBIENCE_NULL_MARKET = 23,
    GAME_AUDIO_AMBIENCE_AZURE_TRANSIT = 24,
    GAME_AUDIO_AMBIENCE_KESTREL_LAB = 25,
    GAME_AUDIO_AMBIENCE_BRINE_WARD = 26,
    GAME_AUDIO_AMBIENCE_SUMP_GARDENS = 27,
    GAME_AUDIO_AMBIENCE_CINDER_STEPS = 28,
    GAME_AUDIO_AMBIENCE_PALE_QUARTER = 29,
    GAME_AUDIO_AMBIENCE_GLASSBANK = 30,
    GAME_AUDIO_MUSIC_THEME = 31,
    GAME_AUDIO_MUSIC_MISSED_CALL = 32,
    GAME_AUDIO_MUSIC_LOW_TIDE = 33,
    GAME_AUDIO_MUSIC_BORROWED_NAMES = 34,
    GAME_AUDIO_MUSIC_TIDEGLASS = 35,
    GAME_AUDIO_MUSIC_RED_WATER = 36,
    GAME_AUDIO_MUSIC_CHOIR_OF_LOCKS = 37,
    GAME_AUDIO_MUSIC_NAMES_IN_GLASS = 38,
    GAME_AUDIO_MUSIC_BREAKWATER = 39
} game_audio_cue;

typedef enum chum_role {
    CHUM_ROLE_STREET_SAMURAI = 0,
    CHUM_ROLE_DECKER = 1,
    CHUM_ROLE_RIGGER = 2
} chum_role;

typedef enum chum_starter_archetype_id {
    CHUM_ARCHETYPE_IRON_JACKAL = 0,
    CHUM_ARCHETYPE_GHOST_WIRE = 1,
    CHUM_ARCHETYPE_EMBER_SEER = 2
} chum_starter_archetype_id;

typedef enum chum_recruit_route {
    CHUM_RECRUIT_ROUTE_PHYSICAL = 0,
    CHUM_RECRUIT_ROUTE_SOCIAL = 1,
    CHUM_RECRUIT_ROUTE_TECHNICAL = 2,
    CHUM_RECRUIT_ROUTE_MAGIC = 3,
    CHUM_RECRUIT_ROUTE_COUNT = 4
} chum_recruit_route;

typedef enum chum_attribute {
    CHUM_ATTRIBUTE_POWER = 0,
    CHUM_ATTRIBUTE_GRIT = 1,
    CHUM_ATTRIBUTE_REFLEX = 2,
    CHUM_ATTRIBUTE_LOGIC = 3,
    CHUM_ATTRIBUTE_WILL = 4,
    CHUM_ATTRIBUTE_PRESENCE = 5
} chum_attribute;

typedef enum chum_skill {
    CHUM_SKILL_FIREARMS = 0,
    CHUM_SKILL_CLOSE_COMBAT = 1,
    CHUM_SKILL_MATRIX = 2,
    CHUM_SKILL_SOCIAL = 3,
    CHUM_SKILL_SECURITY = 4,
    CHUM_SKILL_MAGIC = 5
} chum_skill;

typedef enum chum_character_section {
    CHUM_CHARACTER_ATTRIBUTES = 0,
    CHUM_CHARACTER_SKILLS = 1,
    CHUM_CHARACTER_DERIVED = 2,
    CHUM_CHARACTER_SECTION_COUNT = 3
} chum_character_section;

typedef enum chum_derived_stat {
    CHUM_DERIVED_PHYSICAL_MAX = 0,
    CHUM_DERIVED_STUN_MAX = 1,
    CHUM_DERIVED_INITIATIVE = 2,
    CHUM_DERIVED_DEFENSE = 3,
    CHUM_DERIVED_FIREARMS = 4,
    CHUM_DERIVED_CLOSE_COMBAT = 5,
    CHUM_DERIVED_MATRIX = 6,
    CHUM_DERIVED_SOCIAL = 7,
    CHUM_DERIVED_SECURITY = 8,
    CHUM_DERIVED_MAGIC = 9
} chum_derived_stat;

typedef enum chum_tutorial_route {
    CHUM_TUTORIAL_COMBAT = 0,
    CHUM_TUTORIAL_MATRIX = 1,
    CHUM_TUTORIAL_MAGIC = 2
} chum_tutorial_route;

typedef enum chum_runner_state {
    CHUM_RUNNER_ACTIVE = 0,
    CHUM_RUNNER_AVAILABLE = 1,
    CHUM_RUNNER_RECOVERING = 2,
    CHUM_RUNNER_INCAPACITATED = 3,
    CHUM_RUNNER_CAPTURED = 4,
    CHUM_RUNNER_LOST = 5
} chum_runner_state;

typedef enum chum_dialogue_runner_requirement {
    CHUM_RUNNER_REQUIRE_NONE = 0,
    CHUM_RUNNER_REQUIRE_ACTIVE = 1,
    CHUM_RUNNER_REQUIRE_SURVIVING = 2
} chum_dialogue_runner_requirement;

typedef enum chum_dialogue_mission_requirement {
    CHUM_MISSION_REQUIRE_NONE = 0,
    CHUM_MISSION_REQUIRE_COMPLETED = 1,
    CHUM_MISSION_REQUIRE_MATRIX = 2
} chum_dialogue_mission_requirement;

typedef enum chum_dialogue_route_requirement {
    CHUM_ROUTE_REQUIRE_NONE = 0,
    CHUM_ROUTE_REQUIRE_QUIET = 1,
    CHUM_ROUTE_REQUIRE_LOUD = 2,
    CHUM_ROUTE_REQUIRE_TECHNICAL = 3,
    CHUM_ROUTE_REQUIRE_MAGICAL = 4,
    CHUM_ROUTE_REQUIRE_MATRIX = 5,
    CHUM_ROUTE_REQUIRE_ESCAPED = 6
} chum_dialogue_route_requirement;

typedef enum chum_dialogue_requirement {
    CHUM_DIALOGUE_REQUIRE_SKILL = 1u << 0,
    CHUM_DIALOGUE_REQUIRE_ATTRIBUTE = 1u << 1,
    CHUM_DIALOGUE_REQUIRE_CREDITS = 1u << 2,
    CHUM_DIALOGUE_REQUIRE_CLUE = 1u << 3,
    CHUM_DIALOGUE_REQUIRE_KEY_ITEM = 1u << 4,
    CHUM_DIALOGUE_REQUIRE_PRIOR_CHOICE = 1u << 5,
    CHUM_DIALOGUE_REQUIRE_RUNNER = 1u << 6,
    CHUM_DIALOGUE_REQUIRE_MISSION = 1u << 7,
    CHUM_DIALOGUE_REQUIRE_ROUTE = 1u << 8,
    CHUM_DIALOGUE_REQUIRE_FACTION = 1u << 9,
    CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE = 1u << 10,
    CHUM_DIALOGUE_REQUIRE_ALARM_HISTORY = 1u << 11
} chum_dialogue_requirement;

typedef enum chum_roster_loss_mode {
    CHUM_ROSTER_LOSS_RECOVERY = 0,
    CHUM_ROSTER_LOSS_PERMANENT = 1
} chum_roster_loss_mode;

typedef enum chum_loyalty_event {
    CHUM_LOYALTY_PAY = 0,
    CHUM_LOYALTY_ABANDONMENT = 1,
    CHUM_LOYALTY_FRIENDLY_HARM = 2,
    CHUM_LOYALTY_MISSION_SUCCESS = 3,
    CHUM_LOYALTY_MISSION_PARTIAL = 4,
    CHUM_LOYALTY_MISSION_FAILURE = 5,
    CHUM_LOYALTY_DIALOGUE = 6,
    CHUM_LOYALTY_DISMISSAL = 7,
    CHUM_LOYALTY_EVENT_COUNT = 8
} chum_loyalty_event;

typedef enum chum_loyalty_band {
    CHUM_LOYALTY_STRAINED = 0,
    CHUM_LOYALTY_PROFESSIONAL = 1,
    CHUM_LOYALTY_TRUSTED = 2
} chum_loyalty_band;

typedef enum chum_action {
    CHUM_ACTION_AIM = 0,
    CHUM_ACTION_ROLE = 1,
    CHUM_ACTION_COVER = 2,
    CHUM_ACTION_SWITCH = 3,
    CHUM_ACTION_OVERWATCH = 4,
    CHUM_ACTION_TARGET = 5,
    CHUM_ACTION_ITEM = 6,
    CHUM_ACTION_FIRE = 7,
    CHUM_ACTION_RELOAD = 8,
    CHUM_ACTION_MELEE = 9,
    CHUM_ACTION_NONLETHAL = 10,
    CHUM_ACTION_INTERACT = 11,
    CHUM_ACTION_POSTURE = 12,
    CHUM_ACTION_SPELL = 13
} chum_action;

typedef enum chum_special_feedback_kind {
    CHUM_SPECIAL_FEEDBACK_NONE = 0,
    CHUM_SPECIAL_FEEDBACK_SPELL = 1,
    CHUM_SPECIAL_FEEDBACK_CYBERWARE = 2,
    CHUM_SPECIAL_FEEDBACK_COOLDOWN = 3,
    CHUM_SPECIAL_FEEDBACK_IMPACT = 4,
    CHUM_SPECIAL_FEEDBACK_RELOAD = 5,
    CHUM_SPECIAL_FEEDBACK_SUPPORT = 6,
    CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL = 7,
    CHUM_SPECIAL_FEEDBACK_MATRIX_ICE = 8
} chum_special_feedback_kind;

typedef enum chum_special_feedback_outcome {
    CHUM_SPECIAL_APPLIED = 0,
    CHUM_SPECIAL_RESISTED = 1,
    CHUM_SPECIAL_BLOCKED = 2
} chum_special_feedback_outcome;

typedef enum chum_matrix_visual_state {
    CHUM_MATRIX_VISUAL_IDLE = 0,
    CHUM_MATRIX_VISUAL_ENTRANCE = 1,
    CHUM_MATRIX_VISUAL_ATTACK = 2,
    CHUM_MATRIX_VISUAL_BLOCK = 3,
    CHUM_MATRIX_VISUAL_DAMAGE = 4,
    CHUM_MATRIX_VISUAL_DEFEATED = 5
} chum_matrix_visual_state;

typedef enum chum_quick_action {
    CHUM_QUICK_WEAPON_CYCLE = 0,
    CHUM_QUICK_ARMOR_CYCLE = 1,
    CHUM_QUICK_SPELL_CYCLE = 2,
    CHUM_QUICK_SPELL_CAST = 3,
    CHUM_QUICK_SPELL_RELEASE = 4,
    CHUM_QUICK_PROGRAM_SPOOF = 5,
    CHUM_QUICK_PROGRAM_SLEAZE = 6,
    CHUM_QUICK_PROGRAM_SPIKE = 7
} chum_quick_action;

typedef struct chum_shot_preview {
    bool valid_target;
    bool in_range;
    bool line_of_sight;
    bool target_in_cover;
    bool can_fire;
    int distance;
    int weapon_range;
    int optimal_range;
    int range_modifier;
    int action_cost;
    int noise;
    int hit_chance;
    int damage_min;
    int damage_max;
    int armor;
} chum_shot_preview;

typedef enum chum_program {
    CHUM_PROGRAM_SPOOF = 0,
    CHUM_PROGRAM_SLEAZE = 1,
    CHUM_PROGRAM_SPIKE = 2,
    CHUM_PROGRAM_SHRED = 3,
    CHUM_PROGRAM_AEGIS = 4,
    CHUM_PROGRAM_MIRROR = 5,
    CHUM_PROGRAM_HUSH = 6,
    CHUM_PROGRAM_PROBE = 7,
    CHUM_PROGRAM_ATLAS = 8,
    CHUM_PROGRAM_SIPHON = 9,
    CHUM_PROGRAM_FORGE = 10,
    CHUM_PROGRAM_PURGE = 11
} chum_program;

typedef enum chum_program_role {
    CHUM_PROGRAM_ATTACK = 0,
    CHUM_PROGRAM_DEFENSE = 1,
    CHUM_PROGRAM_MASKING = 2,
    CHUM_PROGRAM_SENSING = 3,
    CHUM_PROGRAM_UTILITY = 4
} chum_program_role;

typedef enum chum_program_effect {
    CHUM_EFFECT_SPOOF = 0,
    CHUM_EFFECT_SLEAZE = 1,
    CHUM_EFFECT_SPIKE = 2,
    CHUM_EFFECT_SHRED = 3,
    CHUM_EFFECT_AEGIS = 4,
    CHUM_EFFECT_MIRROR = 5,
    CHUM_EFFECT_HUSH = 6,
    CHUM_EFFECT_PROBE = 7,
    CHUM_EFFECT_ATLAS = 8,
    CHUM_EFFECT_SIPHON = 9,
    CHUM_EFFECT_FORGE = 10,
    CHUM_EFFECT_PURGE = 11
} chum_program_effect;

typedef enum chum_matrix_ice_family {
    CHUM_ICE_PROBE = 0,
    CHUM_ICE_BLOCKER = 1,
    CHUM_ICE_ATTACK = 2,
    CHUM_ICE_SUPPRESSOR = 3,
    CHUM_ICE_BLACK = 4
} chum_matrix_ice_family;

typedef enum chum_matrix_objective_kind {
    CHUM_MATRIX_RETRIEVE = 0,
    CHUM_MATRIX_UPLOAD = 1,
    CHUM_MATRIX_ALTER = 2,
    CHUM_MATRIX_UNLOCK = 3,
    CHUM_MATRIX_OPERATE = 4,
    CHUM_MATRIX_DISABLE = 5,
    CHUM_MATRIX_MAP = 6,
    CHUM_MATRIX_EVADE = 7
} chum_matrix_objective_kind;

typedef enum chum_matrix_trace_stage {
    CHUM_TRACE_CLEAR = 0,
    CHUM_TRACE_ACQUIRING = 1,
    CHUM_TRACE_ESCALATED = 2,
    CHUM_TRACE_LOCKED = 3,
    CHUM_TRACE_RESOLVED = 4
} chum_matrix_trace_stage;

typedef enum chum_equipment_slot {
    CHUM_SLOT_WEAPON = 0,
    CHUM_SLOT_ARMOR = 1,
    CHUM_SLOT_CYBERWARE = 2
} chum_equipment_slot;

typedef enum chum_weapon_role {
    CHUM_WEAPON_NONE = 0,
    CHUM_WEAPON_MELEE = 1,
    CHUM_WEAPON_SIDEARM = 2,
    CHUM_WEAPON_AUTOMATIC = 3,
    CHUM_WEAPON_LONG_RANGE = 4,
    CHUM_WEAPON_AREA = 5,
    CHUM_WEAPON_NONLETHAL = 6,
    CHUM_WEAPON_ROLE_COUNT = 6
} chum_weapon_role;

typedef enum chum_cyberware_effect {
    CHUM_CYBERWARE_NONE = 0,
    CHUM_CYBERWARE_REFLEX = 1,
    CHUM_CYBERWARE_MATRIX = 2,
    CHUM_CYBERWARE_CONTROL = 3,
    CHUM_CYBERWARE_ARMOR = 4,
    CHUM_CYBERWARE_RESILIENCE = 5,
    CHUM_CYBERWARE_SENSOR = 6
} chum_cyberware_effect;

typedef enum chum_spell_role {
    CHUM_SPELL_OFFENSIVE = 0,
    CHUM_SPELL_DEFENSIVE = 1,
    CHUM_SPELL_HEALING = 2,
    CHUM_SPELL_DETECTION = 3,
    CHUM_SPELL_CONCEALMENT = 4,
    CHUM_SPELL_MANIPULATION = 5
} chum_spell_role;

typedef enum chum_inventory_section {
    CHUM_INVENTORY_ITEMS = 0,
    CHUM_INVENTORY_AMMO = 1,
    CHUM_INVENTORY_EQUIPMENT = 2
} chum_inventory_section;

typedef enum chum_vendor_policy {
    CHUM_VENDOR_GENERAL = 0,
    CHUM_VENDOR_WEAPONS = 1,
    CHUM_VENDOR_TECHNICAL = 2,
    CHUM_VENDOR_MAGICAL = 3,
    CHUM_VENDOR_RESTRICTED = 4
} chum_vendor_policy;

typedef enum chum_campaign_phase {
    CHUM_CAMPAIGN_DAWN = 0,
    CHUM_CAMPAIGN_DAY = 1,
    CHUM_CAMPAIGN_DUSK = 2,
    CHUM_CAMPAIGN_NIGHT = 3,
    CHUM_CAMPAIGN_PHASE_COUNT = 4
} chum_campaign_phase;

typedef enum chum_service {
    CHUM_SERVICE_STASH = 0,
    CHUM_SERVICE_REST = 1,
    CHUM_SERVICE_CLINIC = 2,
    CHUM_SERVICE_DECK_REPAIR = 3,
    CHUM_SERVICE_TRANSIT_FORWARD = 4,
    CHUM_SERVICE_TRANSIT_BACK = 5,
    CHUM_SERVICE_RUNNER_CONTRACT = 6,
    CHUM_SERVICE_CYBERWARE_INSTALL = 7,
    CHUM_SERVICE_SPELL_TRAINING = 8,
    CHUM_SERVICE_PROGRAM_LOADOUT = 9,
    CHUM_SERVICE_DECK_UPGRADE = 10,
    CHUM_SERVICE_COUNT = 11
} chum_service;

enum {
    CHUM_CAMPAIGN_DAY_HOURS = 24,
    CHUM_CAMPAIGN_START_LOCAL_HOUR = 8,
    CHUM_TRANSIT_DUSK_SURCHARGE = 2,
    CHUM_TRANSIT_NIGHT_SURCHARGE = 4,
    CHUM_RECOVERY_REST_COST = 20,
    CHUM_RECOVERY_REST_HOURS = 8,
    CHUM_RECOVERY_CLINIC_COST = 45,
    CHUM_RECOVERY_WIPE_HOURS = 12,
    CHUM_RUNNER_PAYROLL_DIVISOR = 10,
    CHUM_RUNNER_PAYROLL_MINIMUM = 5,
    CHUM_OPTIONAL_OBJECTIVE_BONUS_DIVISOR = 10,
    CHUM_OPTIONAL_OBJECTIVE_BONUS_MINIMUM = 10,
    CHUM_ALTERNATE_EXTRACTION_COST = 15,
    CHUM_ALTERNATE_EXTRACTION_HOURS = 2
};

typedef enum chum_contact_kind {
    CHUM_CONTACT_BROKER = 0,
    CHUM_CONTACT_EMPLOYER = 1,
    CHUM_CONTACT_RUNNER = 2,
    CHUM_CONTACT_SERVICE = 3,
    CHUM_CONTACT_LEAD = 4
} chum_contact_kind;

typedef enum chum_contact_role {
    CHUM_CONTACT_ROLE_BROKER = 0,
    CHUM_CONTACT_ROLE_EMPLOYER = 1,
    CHUM_CONTACT_ROLE_RUNNER = 2,
    CHUM_CONTACT_ROLE_TRANSPORT = 3,
    CHUM_CONTACT_ROLE_MEDICINE = 4,
    CHUM_CONTACT_ROLE_GEAR = 5,
    CHUM_CONTACT_ROLE_INFORMATION = 6
} chum_contact_role;

typedef enum chum_run_family_id {
    CHUM_RUN_BODYGUARD = 0,
    CHUM_RUN_BOUNTY = 1,
    CHUM_RUN_COURIER = 2,
    CHUM_RUN_ENFORCEMENT = 3,
    CHUM_RUN_MATRIX = 4,
    CHUM_RUN_ACQUISITION = 5,
    CHUM_RUN_EXTRACTION = 6
} chum_run_family_id;

typedef enum chum_run_approach {
    CHUM_RUN_APPROACH_DISCREET = 0,
    CHUM_RUN_APPROACH_STANDARD = 1,
    CHUM_RUN_APPROACH_CONTESTED = 2
} chum_run_approach;

typedef enum chum_contract_source {
    CHUM_CONTRACT_STORY = 0,
    CHUM_CONTRACT_GENERATED = 1
} chum_contract_source;

typedef enum chum_contract_state {
    CHUM_CONTRACT_EMPTY = 0,
    CHUM_CONTRACT_NEGOTIATION = 1,
    CHUM_CONTRACT_ACCEPTED = 2,
    CHUM_CONTRACT_ACTIVE = 3,
    CHUM_CONTRACT_SUCCESS = 4,
    CHUM_CONTRACT_PARTIAL = 5,
    CHUM_CONTRACT_FAILURE = 6,
    CHUM_CONTRACT_EXPIRED = 7,
    CHUM_CONTRACT_SETTLED = 8
} chum_contract_state;

typedef enum chum_contract_outcome {
    CHUM_OUTCOME_NONE = 0,
    CHUM_OUTCOME_QUIET = 1,
    CHUM_OUTCOME_LOUD = 2,
    CHUM_OUTCOME_COLLATERAL = 3,
    CHUM_OUTCOME_ALTERNATE = 4
} chum_contract_outcome;

typedef enum chum_contract_objective {
    CHUM_OBJECTIVE_ARRIVE = 1 << 0,
    CHUM_OBJECTIVE_COMBAT = 1 << 1,
    CHUM_OBJECTIVE_MATRIX = 1 << 2,
    CHUM_OBJECTIVE_PACKAGE = 1 << 3,
    CHUM_OBJECTIVE_PROTECT = 1 << 4,
    CHUM_OBJECTIVE_EXTRACT = 1 << 5,
    CHUM_OBJECTIVE_OPPORTUNITY = 1 << 6
} chum_contract_objective;

typedef enum chum_goal_trigger {
    CHUM_GOAL_TRIGGER_BRIEFING = 0,
    CHUM_GOAL_TRIGGER_ARRIVE = 1,
    CHUM_GOAL_TRIGGER_COMBAT = 2,
    CHUM_GOAL_TRIGGER_MATRIX = 3,
    CHUM_GOAL_TRIGGER_PACKAGE = 4,
    CHUM_GOAL_TRIGGER_PROTECT = 5,
    CHUM_GOAL_TRIGGER_EXTRACT = 6,
    CHUM_GOAL_TRIGGER_OPPORTUNITY = 7,
    CHUM_GOAL_TRIGGER_COUNT = 8
} chum_goal_trigger;

typedef enum chum_goal_status {
    CHUM_GOAL_HIDDEN = 0,
    CHUM_GOAL_STARTED = 1,
    CHUM_GOAL_SUCCESS = 2,
    CHUM_GOAL_FAILURE = 3
} chum_goal_status;

typedef enum chum_terminal_section {
    CHUM_TERMINAL_ACTIVE = 0,
    CHUM_TERMINAL_COMPLETED = 1,
    CHUM_TERMINAL_DEADLINES = 2,
    CHUM_TERMINAL_CLUES = 3,
    CHUM_TERMINAL_CONTACTS = 4,
    CHUM_TERMINAL_MAPS = 5,
    CHUM_TERMINAL_KEY_ITEMS = 6,
    CHUM_TERMINAL_FILES = 7,
    CHUM_TERMINAL_SECTION_COUNT = 8
} chum_terminal_section;

typedef enum chum_enemy_ai {
    CHUM_AI_ASSAULT = 0,
    CHUM_AI_RANGED = 1,
    CHUM_AI_COVER = 2,
    CHUM_AI_HUNTER = 3,
    CHUM_AI_SENTRY = 4,
    CHUM_AI_SUPPORT = 5,
    CHUM_AI_BREACHER = 6,
    CHUM_AI_SUPPRESSOR = 7,
    CHUM_AI_CONTROLLER = 8,
    CHUM_AI_SABOTEUR = 9,
    CHUM_AI_ADEPT = 10,
    CHUM_AI_MATRIX_LINKED = 11
} chum_enemy_ai;

typedef enum chum_enemy_kind {
    CHUM_ENEMY_HUMAN = 0,
    CHUM_ENEMY_SECURITY = 1,
    CHUM_ENEMY_CREATURE = 2,
    CHUM_ENEMY_DRONE = 3,
    CHUM_ENEMY_MAGIC = 4,
    CHUM_ENEMY_MATRIX_LINKED = 5
} chum_enemy_kind;

typedef enum chum_enemy_tactic {
    CHUM_ENEMY_PRESSURE = 0,
    CHUM_ENEMY_GUARD = 1,
    CHUM_ENEMY_OPPORTUNIST = 2
} chum_enemy_tactic;

typedef enum chum_runner_posture {
    CHUM_POSTURE_HOLD = 0,
    CHUM_POSTURE_FOLLOW = 1,
    CHUM_POSTURE_AGGRESSIVE = 2
} chum_runner_posture;

typedef enum chum_runner_retreat_rule {
    CHUM_RETREAT_HEALTH = 0,
    CHUM_RETREAT_PRESSURE = 1,
    CHUM_RETREAT_ISOLATION = 2
} chum_runner_retreat_rule;

typedef enum chum_runner_ai_action {
    CHUM_RUNNER_AI_NONE = 0,
    CHUM_RUNNER_AI_OVERWATCH = 1,
    CHUM_RUNNER_AI_REGROUP = 2,
    CHUM_RUNNER_AI_ADVANCE = 3,
    CHUM_RUNNER_AI_WITHDRAW = 4,
    CHUM_RUNNER_AI_FIRE = 5
} chum_runner_ai_action;

typedef enum chum_alert_level {
    CHUM_ALERT_UNAWARE = 0,
    CHUM_ALERT_SUSPICIOUS = 1,
    CHUM_ALERT_ALARMED = 2,
    CHUM_ALERT_LOCKDOWN = 3
} chum_alert_level;

typedef enum chum_encounter_origin {
    CHUM_ENCOUNTER_WORLD = 0,
    CHUM_ENCOUNTER_REINFORCEMENT = 1,
    CHUM_ENCOUNTER_SOCIAL = 2,
    CHUM_ENCOUNTER_MATRIX = 3,
    CHUM_ENCOUNTER_TECHNICAL = 4,
    CHUM_ENCOUNTER_MAGICAL = 5
} chum_encounter_origin;

typedef enum chum_facility_route {
    CHUM_FACILITY_NONE = 0,
    CHUM_FACILITY_UNNOTICED = 1,
    CHUM_FACILITY_NEGOTIATED = 2,
    CHUM_FACILITY_MATRIX_ASSISTED = 3,
    CHUM_FACILITY_TACTICAL = 4,
    CHUM_FACILITY_ESCAPED = 5,
    CHUM_FACILITY_FAILED = 6,
    CHUM_FACILITY_TECHNICAL = 7,
    CHUM_FACILITY_MAGICAL = 8
} chum_facility_route;

typedef enum chum_site_route {
    CHUM_SITE_ROUTE_QUIET = 0,
    CHUM_SITE_ROUTE_LOUD = 1,
    CHUM_SITE_ROUTE_TECHNICAL = 2,
    CHUM_SITE_ROUTE_MAGICAL = 3,
    CHUM_SITE_ROUTE_MATRIX = 4
} chum_site_route;

typedef enum chum_story_trigger {
    CHUM_STORY_TRIGGER_COMPLETION = 0,
    CHUM_STORY_TRIGGER_ENCOUNTER = 1,
    CHUM_STORY_TRIGGER_MATRIX = 2
} chum_story_trigger;

typedef enum chum_area_kind {
    CHUM_AREA_EXTERIOR = 0,
    CHUM_AREA_PUBLIC_INTERIOR = 1,
    CHUM_AREA_RESTRICTED_INTERIOR = 2,
    CHUM_AREA_MISSION_INSTANCE = 3
} chum_area_kind;

typedef enum chum_area_gate {
    CHUM_AREA_GATE_OPEN = 0,
    CHUM_AREA_GATE_MAPPED = 1,
    CHUM_AREA_GATE_MISSION_STAGE = 2,
    CHUM_AREA_GATE_ACTIVE_MISSION = 3
} chum_area_gate;

typedef enum chum_area_action_verb {
    CHUM_AREA_VERB_INSPECT = 0,
    CHUM_AREA_VERB_CONVERSE = 1,
    CHUM_AREA_VERB_USE = 2,
    CHUM_AREA_VERB_ENTER = 3,
    CHUM_AREA_VERB_LEAVE = 4,
    CHUM_AREA_VERB_CONTEXT = 5
} chum_area_action_verb;

typedef enum chum_area_action_trigger {
    CHUM_AREA_TRIGGER_ACTION = 0,
    CHUM_AREA_TRIGGER_STEP = 1
} chum_area_action_trigger;

typedef enum chum_area_action_effect {
    CHUM_AREA_EFFECT_MESSAGE = 0,
    CHUM_AREA_EFFECT_DIALOGUE = 1,
    CHUM_AREA_EFFECT_SAFEHOUSE = 2,
    CHUM_AREA_EFFECT_TRANSIT = 3,
    CHUM_AREA_EFFECT_MATRIX = 4,
    CHUM_AREA_EFFECT_TRAVEL = 5,
    CHUM_AREA_EFFECT_OBJECTIVE = 6,
    CHUM_AREA_EFFECT_EXTRACTION = 7,
    CHUM_AREA_EFFECT_SERVICE = 8,
    CHUM_AREA_EFFECT_VENDOR = 9,
    CHUM_AREA_EFFECT_CONTACT = 10
} chum_area_action_effect;

typedef enum chum_area_visit_presentation {
    CHUM_AREA_VISIT_PRESENTATION_BASELINE = 0,
    CHUM_AREA_VISIT_PRESENTATION_ACTIVE = 1,
    CHUM_AREA_VISIT_PRESENTATION_DISRUPTED = 2,
    CHUM_AREA_VISIT_PRESENTATION_MONITORED = 3,
    CHUM_AREA_VISIT_PRESENTATION_MANUAL = 4,
    CHUM_AREA_VISIT_PRESENTATION_COUNT = 5
} chum_area_visit_presentation;

typedef enum chum_status {
    CHUM_STATUS_CLEAR = 0,
    CHUM_STATUS_MARKED = 1,
    CHUM_STATUS_JAMMED = 2,
    CHUM_STATUS_BURNING = 3,
    CHUM_STATUS_SUPPRESSED = 4
} chum_status;

typedef struct chum_area_link {
    int source_x;
    int source_y;
    int destination_area;
    int destination_x;
    int destination_y;
    chum_area_gate gate;
    int gate_value;
} chum_area_link;

typedef struct chum_area_action {
    const char *id;
    chum_area_action_verb verb;
    chum_area_action_trigger trigger;
    chum_area_action_effect effect;
    int x;
    int y;
    int range;
    int target_id;
    const char *message;
    bool contract_opportunity;
} chum_area_action;

typedef struct chum_area_visit_action_message {
    int action_index;
    const char *message;
} chum_area_visit_action_message;

typedef struct chum_area_visit {
    const char *id;
    int minimum_stage;
    int maximum_stage;
    int required_dialogue;
    int required_choice;
    chum_area_visit_presentation presentation;
    uint32_t population_mask;
    const chum_area_visit_action_message *action_messages;
    size_t action_message_count;
} chum_area_visit;

typedef struct chum_area {
    const char *id;
    const char *name;
    const char *world[GAME_WORLD_ROWS];
    int entry_x;
    int entry_y;
    chum_area_kind kind;
    int district_id;
    uint32_t service_mask;
    int vendor_id;
    int host_contact_id;
    const chum_area_action *actions;
    size_t action_count;
    const chum_area_link *links;
    size_t link_count;
    const chum_area_visit *visits;
    size_t visit_count;
} chum_area;

typedef struct chum_mission_goal {
    const char *id;
    const char *text;
    chum_goal_trigger trigger;
    int reveal_after;
} chum_mission_goal;

typedef struct chum_mission {
    const char *id;
    const char *name;
    const char *brief;
    const char *objective;
    const char *matrix_success;
    int target_area;
    int reward;
    int cinematic_id;
    chum_story_trigger cinematic_trigger;
    bool cinematic_requires_supportive;
    chum_run_family_id family;
    int employer_contact_id;
    int faction_id;
    int matrix_system_id;
    int risk;
    int deadline_hours;
    const chum_mission_goal *goals;
    size_t goal_count;
} chum_mission;

typedef struct chum_site_kit {
    const char *id;
    const char *name;
    int mission_id;
    int battlefield_id;
    int security_tier;
    uint32_t route_mask;
} chum_site_kit;

typedef struct chum_dialogue_choice {
    const char *label;
    const char *result;
    int skill;
    int difficulty;
    int credit_delta;
    int required_clue;
    int required_key_item;
    bool consume_key_item;
    int grant_key_item;
    int grant_clue;
    int grant_contact;
    int required_dialogue;
    int required_choice;
    int attribute;
    int attribute_difficulty;
    int required_runner;
    chum_dialogue_runner_requirement runner_requirement;
    int required_mission;
    chum_dialogue_mission_requirement mission_requirement;
    chum_dialogue_route_requirement route_requirement;
    int minimum_faction;
    int minimum_faction_reputation;
    bool requires_optional_objective;
    bool requires_alarm_history;
    bool hide_when_unavailable;
    int faction_id;
    int faction_reputation;
    int contact_id;
    int contact_reputation;
    int loyalty_crew;
    int loyalty_delta;
    chum_contract_outcome outcome;
    bool starts_contract;
} chum_dialogue_choice;

typedef struct chum_dialogue_requirement_report {
    uint32_t required_mask;
    uint32_t met_mask;
    int required_count;
    int met_count;
} chum_dialogue_requirement_report;

typedef struct chum_dialogue {
    const char *id;
    const char *speaker;
    const char *prompt;
    int area_id;
    const chum_dialogue_choice *choices;
    size_t choice_count;
} chum_dialogue;

typedef struct chum_item {
    const char *id;
    const char *name;
    int power;
    int price;
} chum_item;

typedef struct chum_equipment {
    const char *id;
    const char *name;
    chum_equipment_slot slot;
    chum_weapon_role weapon_role;
    int power;
    int range;
    int optimal_range;
    int action_cost;
    int price;
    int accuracy;
    int magazine;
    int noise;
    int ammo_id;
    int carry_bonus;
    int stealth_modifier;
    int capacity_cost;
    chum_cyberware_effect cyberware_effect;
} chum_equipment;

typedef struct chum_spell {
    const char *id;
    const char *name;
    chum_spell_role role;
    int potency;
    int drain;
    int range;
    bool sustained;
    int price;
} chum_spell;

typedef struct chum_cyberdeck {
    const char *id;
    const char *name;
    int tier;
    int processing;
    int attack;
    int memory;
    int storage;
    int load_speed;
    int max_condition;
    int upgrade_slots;
    int price;
} chum_cyberdeck;

typedef struct chum_program_record {
    const char *id;
    const char *name;
    chum_program_role role;
    chum_program_effect effect;
    int rating;
    int size;
    int load_cost;
    int refresh_cost;
    int minimum_tier;
    int price;
} chum_program_record;

typedef struct chum_matrix_file {
    const char *id;
    const char *name;
    int size;
    int value;
    bool mission_bound;
} chum_matrix_file;

typedef struct chum_matrix_ice {
    const char *id;
    const char *name;
    chum_matrix_ice_family family;
    int integrity;
    int trace;
    int deck_damage;
    int stun_damage;
    int persona_damage;
    bool blocking;
} chum_matrix_ice;

typedef struct chum_matrix_objective {
    const char *id;
    const char *name;
    chum_matrix_objective_kind kind;
    chum_program_effect required_effect;
    int file_id;
    bool quiet;
} chum_matrix_objective;

typedef struct chum_ammo {
    const char *id;
    const char *name;
    int price;
    int bundle;
} chum_ammo;

typedef struct chum_vendor {
    const char *id;
    const char *name;
    chum_vendor_policy policy;
    int area_id;
    int unlock_stage;
    int faction_id;
    int required_contact_id;
    int minimum_faction_reputation;
    int minimum_global_reputation;
    int markup;
    int fulfillment_hours;
    int faction_favor_cost;
    int open_hour;
    int close_hour;
    uint32_t item_mask;
    uint32_t ammo_mask;
    uint64_t equipment_mask;
} chum_vendor;

typedef struct chum_faction {
    const char *id;
    const char *name;
    int base_pay;
    int hostile_below;
    int allied_at;
} chum_faction;

typedef struct chum_runner_ai_profile {
    const char *id;
    const char *specialty;
    chum_runner_posture default_posture;
    int risk_tolerance;
    int preferred_range;
    chum_runner_retreat_rule retreat_rule;
    int retreat_hp_percent;
} chum_runner_ai_profile;

typedef struct chum_contact {
    const char *id;
    const char *name;
    chum_contact_kind kind;
    chum_contact_role role;
    bool discover_on_visit;
    int faction_id;
    int area_id;
    int minimum_reputation;
    uint32_t family_mask;
    int ai_profile_id;
} chum_contact;

typedef struct chum_clue {
    const char *id;
    const char *title;
    const char *summary;
    const char *use;
    int source_contact_id;
    int contact_id;
    int unlock_area;
} chum_clue;

typedef struct chum_run_family {
    const char *id;
    const char *name;
    const char *objective;
    const char *optional_objective;
    int base_reward;
    int base_risk;
    uint32_t objective_mask;
    uint32_t optional_objective_mask;
    bool quiet_outcome;
    bool alternate_outcome;
    const char *goal_texts[CHUM_GOAL_TRIGGER_COUNT];
} chum_run_family;

typedef struct chum_run_template {
    const char *id;
    const char *name;
    const char *objective;
    const char *optional_objective;
    int family_id;
    chum_run_approach approach;
    int reward_delta;
    int risk_delta;
    int opposition_delta;
    int deadline_delta;
    int quiet_bonus_percent;
    int collateral_pay_percent;
    int optional_bonus_percent;
} chum_run_template;

typedef struct chum_key_item {
    const char *id;
    const char *name;
    const char *summary;
} chum_key_item;

typedef struct chum_enemy_archetype {
    const char *id;
    const char *name;
    int hp;
    int armor;
    int damage;
    int range;
    int preferred_range;
    int perception;
    int morale;
    int visual_row;
    chum_enemy_ai ai;
    chum_enemy_kind kind;
    chum_enemy_tactic tactic;
} chum_enemy_archetype;

typedef struct chum_battlefield {
    const char *rows[CHUM_BATTLE_ROWS];
} chum_battlefield;

typedef struct chum_matrix_map {
    const char *rows[CHUM_MATRIX_ROWS];
} chum_matrix_map;

typedef struct chum_matrix_system {
    const char *id;
    const char *name;
    int owner_faction_id;
    int tier;
    int objective_id;
    chum_alert_level alert_posture;
    chum_matrix_map map;
} chum_matrix_system;

typedef struct chum_matrix_generated_map {
    char rows[CHUM_MATRIX_ROWS][CHUM_MATRIX_COLUMNS + 1];
    int ice_count;
    int difficulty;
} chum_matrix_generated_map;

typedef struct chum_cinematic_caption {
    const char *speaker;
    const char *lines[CHUM_CINEMATIC_CAPTION_LINES];
    size_t line_count;
} chum_cinematic_caption;

typedef struct chum_cinematic {
    const char *id;
    const char *image;
    const char *trigger_text_id;
    const char *journal_replay_key;
    const char *title;
    const char *chapter;
    const char *story_beat;
    const char *alt_text;
    const chum_cinematic_caption *captions;
    size_t caption_count;
    bool skippable;
} chum_cinematic;

typedef struct chum_interlude {
    const char *id;
    const char *title;
    int trigger_after_mission;
    int next_cinematic;
    const chum_cinematic_caption *pages;
    size_t page_count;
} chum_interlude;

typedef struct chum_starter_archetype {
    const char *id;
    const char *name;
    const char *specialty;
    const char *summary;
    int attributes[CHUM_ATTRIBUTE_COUNT];
    int skills[CHUM_SKILL_COUNT];
    int weapon_id;
    int armor_id;
    int cyberware_id;
    int ai_profile_id;
} chum_starter_archetype;

typedef struct chum_recruitable_runner {
    const char *id;
    const char *name;
    const char *specialty;
    const char *summary;
    const char *preferred_tactics;
    const char *low_tide_callback;
    bool player_character;
    chum_recruit_route route;
    int contact_id;
    int ai_profile_id;
    int unlock_stage;
    int attributes[CHUM_ATTRIBUTE_COUNT];
    int skills[CHUM_SKILL_COUNT];
    int weapon_id;
    int armor_id;
    int cyberware_id;
    int loyalty;
    int availability;
    int fee;
} chum_recruitable_runner;

typedef struct chum_derived_stats {
    int physical_max;
    int stun_max;
    int initiative;
    int defense;
    int firearm_score;
    int close_combat_score;
    int matrix_score;
    int social_score;
    int security_score;
    int magic_score;
} chum_derived_stats;

typedef struct chum_character_upgrade_preview {
    chum_character_section section;
    int selection;
    bool available;
    bool affordable;
    int cost;
    int current_rank;
    int next_rank;
    chum_derived_stats before;
    chum_derived_stats after;
    uint32_t changed_mask;
} chum_character_upgrade_preview;

typedef struct chum_equipment_preview {
    bool owned;
    bool equipped;
    bool installed;
    bool accessible;
    bool carry_fits;
    bool capacity_fits;
    bool compatible;
    bool affordable;
    int price;
    int current_equipment_id;
    int carry_before;
    int carry_capacity;
    int carry_capacity_after;
    int current_power;
    int candidate_power;
    int current_range;
    int candidate_range;
    int current_optimal_range;
    int candidate_optimal_range;
    int current_action_cost;
    int candidate_action_cost;
    int current_accuracy;
    int candidate_accuracy;
    int current_magazine;
    int candidate_magazine;
    int current_noise;
    int candidate_noise;
    int current_carry_bonus;
    int candidate_carry_bonus;
    int current_stealth_modifier;
    int candidate_stealth_modifier;
    int load_after;
    int capacity_before;
    int capacity_after;
    int capacity_limit;
    int magic_before;
    int magic_after;
    int armor_before;
    int armor_after;
    chum_derived_stats derived_before;
    chum_derived_stats derived_after;
    uint32_t derived_changed_mask;
} chum_equipment_preview;

typedef struct chum_equipment_preview_report {
    int families;
    int records;
    int stat_fields;
    int capacity_checks;
    int compatibility_checks;
    int tradeoff_checks;
    int nonmutating_checks;
} chum_equipment_preview_report;

typedef struct chum_economy_report {
    uint32_t hash;
    int simulations;
    int constrained_campaigns;
    int lowest_credits;
    int highest_credits;
    int income_routes;
    int expense_families;
    int payroll_settlements;
    int payroll_paid_runners;
    int payroll_lapses;
    int upgrade_sinks;
    int anti_profit_cycles;
    int bankruptcy_recoveries;
} chum_economy_report;

typedef struct chum_runner_payroll {
    int due;
    int paid;
    int paid_runners;
    int lapsed_runners;
} chum_runner_payroll;

typedef struct chum_store_availability_report {
    int stores;
    int classes;
    int admissions;
    int district_rejections;
    int progression_rejections;
    int qualification_rejections;
    int contact_rejections;
    int faction_rejections;
    int reputation_rejections;
    int schedule_rejections;
    int transaction_rechecks;
} chum_store_availability_report;

typedef struct chum_acquisition_route_report {
    int routes;
    int purchases;
    int price_points;
    int social_discounts;
    int availability_rejections;
    int atomic_rejections;
    int fulfillment_hours;
    int faction_favors;
    int route_closures;
    int roundtrips;
} chum_acquisition_route_report;

typedef struct chum_inventory_ownership_report {
    int runners;
    int ownership_families;
    int capacity_rejections;
    int transfer_checks;
    int equip_checks;
    int roundtrips;
} chum_inventory_ownership_report;

typedef struct chum_stash_lifecycle_report {
    int storage_domains;
    int lifecycle_states;
    int ownership_preservations;
    int accessible_states;
    int locked_states;
    int transfer_checks;
    int protected_checks;
    int migration_checks;
    int roundtrips;
} chum_stash_lifecycle_report;

typedef struct chum_contract {
    uint32_t uid;
    uint32_t seed;
    chum_contract_source source;
    chum_contract_state state;
    chum_run_family_id family;
    int employer_contact_id;
    int target_contact_id;
    int employer_faction_id;
    int opposition_faction_id;
    int target_area;
    int opposition;
    int risk;
    int deadline;
    int base_reward;
    int offered_reward;
    int settled_reward;
    uint32_t objective_mask;
    uint32_t completed_mask;
    chum_contract_outcome outcome;
    int settlement_code;
} chum_contract;

typedef struct chum_goal_view {
    const char *id;
    const char *text;
    chum_goal_trigger trigger;
    chum_goal_status status;
    bool optional;
} chum_goal_view;

typedef struct chum_contract_report {
    uint32_t hash;
    int generated;
    int playable_families;
    int playable_templates;
    int transitions;
    int lowest_reward;
    int highest_reward;
} chum_contract_report;

typedef struct chum_goal_lifecycle_report {
    uint32_t hash;
    int authored_goals;
    int generated_goals;
    int hidden_checks;
    int started_checks;
    int success_checks;
    int failure_checks;
    int dialogue_updates;
    int canonical_roundtrips;
} chum_goal_lifecycle_report;

typedef struct chum_campaign_route_report {
    uint32_t low_hash;
    uint32_t median_hash;
    uint32_t high_hash;
    uint32_t aggregate_hash;
    uint32_t median_family_mask;
    uint32_t high_family_mask;
    uint32_t median_template_mask;
    uint32_t high_template_mask;
    int routes;
    int story_missions;
    int low_optional_contracts;
    int median_optional_contracts;
    int high_optional_contracts;
    int optional_contracts;
    int matrix_optional_contracts;
    int physical_optional_contracts;
    int ending_variants;
    int deterministic_pairs;
    int canonical_roundtrips;
    int soak_ticks;
} chum_campaign_route_report;

typedef struct chum_campaign_cadence_report {
    int phases;
    int boundary_checks;
    int vendor_open_checks;
    int vendor_closed_checks;
    int encounter_comparisons;
    int transit_fare_checks;
    int transit_transactions;
    int transaction_rechecks;
    int canonical_roundtrips;
} chum_campaign_cadence_report;

typedef struct chum_mixed_mode_soak_report {
    uint32_t updates;
    uint32_t simulated_seconds;
    uint32_t invariant_samples;
    uint32_t world_updates;
    uint32_t encounter_updates;
    uint32_t matrix_updates;
    uint32_t mode_transitions;
    uint32_t physical_sessions;
    uint32_t matrix_sessions;
    uint32_t quarter_segments;
    uint32_t boundary_modes;
    uint32_t boundary_updates;
    uint32_t boundary_roundtrips;
    uint32_t phase_mask;
    uint32_t campaign_hours;
    uint32_t codec_roundtrips;
    uint32_t durable_saves;
    uint32_t hash;
} chum_mixed_mode_soak_report;

typedef struct chum_run_resolution_report {
    int optional_families;
    int opportunity_hotspots;
    int optional_objectives;
    int extraction_routes;
    int settlement_outcomes;
    int distinct_records;
    int atomic_rejections;
    int canonical_roundtrips;
} chum_run_resolution_report;

typedef struct chum_runner_ai_report {
    int profiles;
    int authored_runners;
    int generated_runners;
    int distinct_behaviors;
    int risk_checks;
    int retreat_checks;
    int deterministic_replays;
    int canonical_roundtrips;
} chum_runner_ai_report;

typedef struct chum_save_boundary_report {
    int modes;
    int mission_phases;
    int contract_states;
    int alert_levels;
    int matrix_trace_stages;
    int transient_fields;
} chum_save_boundary_report;

typedef struct chum_failure_report {
    int cases;
    int combat_losses;
    int run_failures;
    int travel_exhaustion;
    int zero_credit_routes;
    int roundtrips;
} chum_failure_report;

typedef struct chum_archetype_route_report {
    int archetypes;
    int tutorials;
    int shared_runs;
    int distinct_routes;
    int starter_driven_routes;
    int roundtrips;
} chum_archetype_route_report;

typedef struct chum_advancement_report {
    int earnings;
    int upgrade_paths;
    int purchases;
    int prerequisite_checks;
    int cap_checks;
    int refund_checks;
    int migrations;
    int roundtrips;
} chum_advancement_report;

typedef struct chum_character_sheet_report {
    int stats;
    int explanations;
    int attributes;
    int skills;
    int previews;
    int deltas;
    int locks;
    int sections;
    int roundtrips;
} chum_character_sheet_report;

typedef struct chum_special_feedback_report {
    int spell_states;
    int force_checks;
    int resistance_checks;
    int drain_checks;
    int cyberware_activations;
    int cooldown_states;
    int action_states;
    int audio_routes;
    int semantic_markers;
    int reduced_modes;
    int render_fixtures;
} chum_special_feedback_report;

typedef struct chum_world_topology_report {
    int areas;
    int exterior_districts;
    int public_interiors;
    int restricted_interiors;
    int mission_instances;
    int directed_links;
    int visited_nodes;
    int gate_rejections;
    int roundtrips;
} chum_world_topology_report;

typedef struct chum_area_action_report {
    int areas;
    int actions;
    int verbs;
    int action_triggers;
    int step_triggers;
    int fixture_executions;
} chum_area_action_report;

typedef struct chum_loyalty_report {
    int sources;
    int table_cases;
    int positive_cases;
    int negative_cases;
    int clamp_cases;
    int threshold_checks;
    int integration_paths;
    int roundtrips;
} chum_loyalty_report;

typedef struct chum_roster_consequence_report {
    int states;
    int loss_modes;
    int transitions;
    int zero_hp_cases;
    int recovery_paths;
    int access_locks;
    int roundtrips;
} chum_roster_consequence_report;

typedef struct chum_runner_loadout_report {
    int runners;
    int ownership_families;
    int transfer_paths;
    int loadout_paths;
    int quick_actions;
    int ownership_rejections;
    int roundtrips;
} chum_runner_loadout_report;

typedef struct chum_combat_choice_report {
    int categories;
    int scenarios;
    int comparisons;
    int optimal_winners;
    int positioning_checks;
    int resource_checks;
    int collateral_checks;
    int capture_checks;
    int ordinary_armor_checks;
} chum_combat_choice_report;

typedef struct chum_combat_cadence_report {
    int update_hz;
    int phase_ticks;
    int idle_phases;
    int deterministic_pairs;
    int pause_checks;
    int resume_checks;
    int action_point_bridges;
    int speed_profiles;
    int canonical_roundtrips;
    int matrix_host_phases;
    int matrix_pause_checks;
    int matrix_operator_checks;
    int overwatch_checks;
    int matrix_spoof_checks;
    int matrix_dumpshocks;
    int matrix_completion_checks;
    int matrix_roundtrips;
} chum_combat_cadence_report;

typedef struct chum_encounter_awareness_report {
    uint32_t replay_hash;
    int ambush_checks;
    int preview_checks;
    int wake_checks;
    int panic_checks;
    int killzone_checks;
    int deterministic_replays;
    int canonical_roundtrips;
} chum_encounter_awareness_report;

typedef struct chum_physical_movement_report {
    int update_hz;
    int cardinal_speed;
    int diagonal_speed;
    int held_input_checks;
    int opposite_input_checks;
    int facing_checks;
    int footprint_checks;
    int cell_entry_checks;
    int deterministic_pairs;
    int canonical_roundtrips;
    int keyboard_routes;
    int controller_routes;
} chum_physical_movement_report;

typedef struct chum_same_world_encounter_report {
    int update_hz;
    int columns;
    int rows;
    int origin_checks;
    int held_input_checks;
    int footprint_checks;
    int world_semantic_checks;
    int interpolation_checks;
    int retreat_checks;
    int continuity_checks;
    int migration_checks;
    int deterministic_pairs;
    int canonical_roundtrips;
    int keyboard_routes;
    int controller_routes;
} chum_same_world_encounter_report;

typedef struct chum_content_breadth_report {
    uint32_t hash;
    int spell_records;
    int spell_roles;
    int spell_variants_per_role;
    int enemy_records;
    int enemy_roles;
    int enemy_kinds;
    int enemy_tactics;
    int enemy_variants_per_role;
    int run_templates;
    int run_families;
    int run_variants_per_family;
    int run_approaches;
    int run_routes;
    int run_roundtrips;
    int contact_records;
    int contact_roles;
    int contact_discovery_routes;
    int contact_availability_routes;
    int contact_roundtrips;
    int recruitable_runners;
    int recruit_routes;
    int recruit_hires;
    int recruit_roundtrips;
    int equipment_records;
    int weapon_records;
    int weapon_roles;
    int armor_records;
    int armor_tradeoffs;
    int cyberware_records;
    int cyberware_effects;
    int equipment_supplier_routes;
    int equipment_behavior_routes;
    int equipment_roundtrips;
    int site_kits;
    int site_route_types;
    int site_route_replays;
    int site_security_tiers;
    int site_roundtrips;
    int seeded_turns;
} chum_content_breadth_report;

typedef struct chum_recovery_economy_report {
    int healing_routes;
    int stabilization_paths;
    int persistent_wound_checks;
    int resource_cost_checks;
    int soak_profiles;
    int soak_cycles;
    int zero_credit_recoveries;
    int costed_recoveries;
    int static_armor_checks;
    int roundtrips;
} chum_recovery_economy_report;

typedef struct game_profile {
    const char *id;
    const char *title;
    const char *tagline;
    const char *resource_label;
    const char *currency_label;
    const char *audio_paths[GAME_AUDIO_CUE_COUNT];
    int encounter_stride;
    uint32_t background;
    uint32_t panel;
    uint32_t ground;
    uint32_t wall;
    uint32_t hazard;
    uint32_t accent;
    uint32_t player;
    uint32_t enemy;
    uint32_t text;
    uint32_t muted_text;
} game_profile;

typedef struct chum_crew_member {
    int hp;
    int max_hp;
    int edge;
    int max_edge;
    int armor;
    int cyberware;
    int loyalty;
    int xp;
    int weapon_id;
    int armor_id;
    int cyberware_id;
    chum_status status;
    int battle_x;
    int battle_y;
    int overwatch;
    int stun;
    int max_stun;
    int advancement;
    int attributes[CHUM_ATTRIBUTE_COUNT];
    int skills[CHUM_SKILL_COUNT];
    uint64_t owned_equipment_mask;
    int availability;
    int fee;
    int recovery_runs;
    chum_runner_state runner_state;
    int inventory[CHUM_ITEM_COUNT];
    int ammo[CHUM_AMMO_COUNT];
    int weapon_ammo[CHUM_EQUIPMENT_COUNT];
    int deck_condition;
    int deck_id;
    uint32_t program_library_mask;
    uint32_t active_program_mask;
    uint32_t matrix_file_mask;
    int program_cooldown[CHUM_PROGRAM_COUNT];
    uint64_t installed_cyberware_mask;
    uint64_t integrated_cyberware_mask;
    uint32_t known_spell_mask;
    int active_spell;
    int sustained_spell;
    int magic_barrier;
} chum_crew_member;

typedef struct chum_enemy {
    int archetype;
    int hp;
    int max_hp;
    int armor;
    chum_status status;
    int x;
    int y;
    int alert;
    int magazine;
    int reserve_ammo;
    int morale;
    int surrendered;
} chum_enemy;

typedef struct chum_special_feedback {
    chum_special_feedback_kind kind;
    chum_special_feedback_outcome outcome;
    int ticks;
    int actor;
    int target;
    int source_id;
    int force;
    int resistance;
    int drain;
    int cooldown;
} chum_special_feedback;

typedef struct game_state {
    int player_x;
    int player_y;
    int player_offset_x;
    int player_offset_y;
    int credits;
    int reputation;
    int mission_stage;
    uint32_t contact_mask;
    uint32_t steps;
    uint32_t tick;
    game_player_facing player_facing;
    int movement_held;
    uint32_t walk_ticks;
    uint32_t walk_phase;
    uint32_t rng;
    game_mode mode;

    int area_id;
    int mission_id;
    int mission_phase;
    uint32_t mission_flags;
    uint32_t dialogue_flags;
    uint32_t consequence_flags;
    int dialogue_id;
    int dialogue_cursor;
    uint32_t dialogue_choice_history;
    /* Group-stash consumables retain the original field for migration. */
    int inventory[CHUM_ITEM_COUNT];
    int stash_ammo[CHUM_AMMO_COUNT];
    uint64_t stash_equipment_mask;

    chum_crew_member crew[CHUM_CREW_COUNT];
    int active_crew;
    int action_points;
    int target_enemy;
    int enemy_count;
    chum_enemy enemies[CHUM_ENEMY_MAX];
    int trace;
    int combat_round;
    int cover;
    int enemy_disabled_turns;
    uint32_t combat_cadence_ticks;
    int combat_paused;
    int encounter_crew_offset_x[CHUM_CREW_COUNT];
    int encounter_crew_offset_y[CHUM_CREW_COUNT];
    int encounter_enemy_offset_x[CHUM_ENEMY_MAX];
    int encounter_enemy_offset_y[CHUM_ENEMY_MAX];
    int flash_ticks;
    int standard_attack_ticks;
    int standard_attack_actor;
    int standard_attack_target;
    int standard_aim_actor;
    int standard_aim_target;
    int enemy_attack_ticks;
    int enemy_attack_actor;
    int enemy_attack_target;
    int enemy_attack_damage;
    chum_special_feedback special_feedback;

    int matrix_x;
    int matrix_y;
    int matrix_ice_hp;
    int matrix_progress;
    int matrix_ap;
    chum_program matrix_program;
    game_mode matrix_return_mode;
    int matrix_operator;
    int matrix_persona;
    int matrix_persona_max;
    int matrix_shield;
    int matrix_ice_id;
    int matrix_blocked;
    int matrix_system_id;
    int matrix_objective_id;
    int matrix_procedural;
    int matrix_owner;
    int matrix_tier;
    chum_alert_level matrix_alert_posture;
    uint32_t matrix_system_seed;
    uint32_t matrix_mapped_low;
    uint32_t matrix_mapped_high;
    chum_matrix_trace_stage matrix_trace_stage;
    int matrix_trace_consequence;
    int extraction_ready;

    int cinematic_id;
    int cinematic_page;
    game_mode cinematic_return_mode;
    int cinematic_journal_cursor;
    uint32_t cinematic_elapsed_ticks;
    uint32_t cinematic_seen_mask;
    int cinematic_reduced_motion;
    int cinematic_skip_held;
    int cinematic_skip_ticks;
    int interlude_id;
    int interlude_page;
    int starter_archetype;
    int onboarding_page;
    int tutorial_complete;
    int character_crew;
    int character_section;
    int character_cursor;
    int economy_owner;
    chum_inventory_section economy_section;
    int economy_cursor;
    int vendor_id;
    int service_cursor;
    int service_option;
    int campaign_hour;
    uint32_t clue_mask;
    uint32_t map_mask;
    uint32_t key_item_mask;
    int faction_reputation[CHUM_FACTION_COUNT];
    int contact_reputation[CHUM_CONTACT_COUNT];
    chum_contract story_contract;
    chum_contract generated_contract;
    chum_contract contract_history[CHUM_CONTRACT_HISTORY_COUNT];
    int contract_history_count;
    uint32_t contract_serial;
    chum_terminal_section terminal_section;
    int terminal_cursor;
    int facility_area;
    chum_alert_level facility_alert;
    int facility_awareness;
    int facility_noise;
    int stealth_mode;
    int sensors_disabled;
    int facility_clearance;
    int facility_door_open;
    int facility_objective_secured;
    chum_facility_route facility_route;
    chum_encounter_origin encounter_origin;
    int reinforcement_timer;
    int reinforcement_waves;
    int escape_pressure;
    int captured_hostiles;
    chum_runner_posture crew_posture[CHUM_CREW_COUNT];
    chum_crew_member runner_roster[CHUM_RECRUITABLE_RUNNER_COUNT];
    int crew_runner_ids[CHUM_CREW_COUNT];

    game_text_speed accessibility_text_speed;
    game_battle_speed accessibility_battle_speed;
    int accessibility_reduced_flash;
    game_hold_action_mode accessibility_hold_actions;
    game_tactical_assist accessibility_tactical_assist;
    game_difficulty difficulty;
    uint32_t accessibility_text_ticks;
    game_prompt_device input_prompt_device;
    int input_command_cursor;
    int matrix_map_visible;
    bool quit;
    uint32_t message_tick;
    uint32_t message_digest;
    char message[96];
} game_state;

extern const game_profile GAME_PROFILE;

/* Difficulty policy (settings.c). STANDARD returns every value unchanged. */
int game_difficulty_incoming_damage(const game_state *game, int damage);
int game_difficulty_outgoing_damage(const game_state *game, int damage);
int game_difficulty_trace_gain(const game_state *game, int amount);

const chum_area *game_content_area(int index);
const chum_area_visit *game_area_visit(const game_state *game, int area_id);
const char *game_area_action_message(
    const game_state *game, const chum_area_action *action);
bool game_area_actor_visible(
    const game_state *game, int area_id, int x, int y);
const chum_mission *game_content_mission(int index);
const chum_site_kit *game_content_site_kit(int index);
const chum_dialogue *game_content_dialogue(int index);
const chum_item *game_content_item(int index);
const chum_equipment *game_content_equipment(int index);
const chum_spell *game_content_spell(int index);
const chum_cyberdeck *game_content_cyberdeck(int index);
const chum_program_record *game_content_program(int index);
const chum_matrix_file *game_content_matrix_file(int index);
const chum_matrix_ice *game_content_matrix_ice(int index);
const chum_matrix_objective *game_content_matrix_objective(int index);
const chum_ammo *game_content_ammo(int index);
const chum_vendor *game_content_vendor(int index);
const chum_faction *game_content_faction(int index);
const chum_runner_ai_profile *game_content_runner_ai_profile(int index);
const chum_recruitable_runner *game_content_recruitable_runner(int index);
const chum_contact *game_content_contact(int index);
const chum_clue *game_content_clue(int index);
const chum_run_family *game_content_run_family(int index);
const chum_run_template *game_content_run_template(int index);
const chum_key_item *game_content_key_item(int index);
const chum_enemy_archetype *game_content_enemy(int index);
const chum_battlefield *game_content_battlefield(int index);
const chum_matrix_map *game_content_matrix(void);
const chum_matrix_system *game_content_matrix_system(int index);
const chum_cinematic *game_content_cinematic(int index);
int game_content_cinematic_count(void);
const chum_interlude *game_content_interlude(int index);
const chum_starter_archetype *game_content_starter_archetype(int index);
bool game_content_validate(char *error, size_t error_size);

const char *game_crew_name(int index);
const char *game_crew_member_name(const game_state *game, int index);
const char *game_crew_member_specialty(const game_state *game, int index);
const char *game_crew_role_name(int index);
const char *game_crew_role_action(int index);
const char *game_recruit_route_name(chum_recruit_route route);
const char *game_status_name(chum_status status);
const char *game_attribute_name(chum_attribute attribute);
const char *game_skill_name(chum_skill skill);
const char *game_runner_state_name(chum_runner_state state);
const char *game_roster_loss_mode_name(chum_roster_loss_mode mode);
const char *game_loyalty_band_name(chum_loyalty_band band);
const char *game_contact_kind_name(chum_contact_kind kind);
const char *game_contact_role_name(chum_contact_role role);
const char *game_posture_name(chum_runner_posture posture);
const char *game_runner_retreat_rule_name(chum_runner_retreat_rule rule);
const char *game_runner_ai_action_name(chum_runner_ai_action action);
const char *game_alert_name(chum_alert_level alert);
const char *game_facility_route_name(chum_facility_route route);
const char *game_weapon_role_name(chum_weapon_role role);
const char *game_spell_role_name(chum_spell_role role);
const char *game_program_role_name(chum_program_role role);
const char *game_matrix_objective_name(chum_matrix_objective_kind kind);
const char *game_matrix_trace_stage_name(chum_matrix_trace_stage stage);
const char *game_special_feedback_kind_name(
    chum_special_feedback_kind kind);
const char *game_special_feedback_outcome_name(
    chum_special_feedback_outcome outcome);
const char *game_contract_state_name(chum_contract_state state);
const char *game_contract_outcome_name(chum_contract_outcome outcome);
const char *game_goal_status_name(chum_goal_status status);
const char *game_goal_trigger_name(chum_goal_trigger trigger);
uint32_t game_goal_trigger_objective(chum_goal_trigger trigger);
chum_goal_status game_story_goal_status(
    const game_state *game, int mission_id, int goal_index);
int game_contract_goal_count(
    const game_state *game, const chum_contract *contract);
bool game_contract_goal_view(
    const game_state *game, const chum_contract *contract,
    int goal_index, chum_goal_view *view);
const char *game_run_approach_name(chum_run_approach approach);
const chum_runner_ai_profile *game_authored_runner_ai_profile(
    int runner_id);
const chum_runner_ai_profile *game_generate_runner_ai_profile(
    uint32_t seed);

void game_init(game_state *game);
uint32_t game_audio_mask_for_event(
    const game_state *game, game_event event);
void game_set_prompt_device(game_state *game, game_prompt_device device);
void game_begin_new_game(game_state *game);
game_event game_new_game_select(game_state *game, int direction);
game_event game_roster_loss_mode_select(
    game_state *game, chum_roster_loss_mode mode);
game_event game_new_game_confirm(game_state *game);
game_event game_tutorial_attempt(game_state *game,
                                 chum_tutorial_route route);
game_event game_open_character(game_state *game);
game_event game_character_toggle_section(game_state *game);
bool game_derive_stats(const chum_crew_member *member,
                       chum_derived_stats *derived);
const char *game_derived_stat_name(chum_derived_stat stat);
const char *game_derived_stat_abbreviation(chum_derived_stat stat);
const char *game_derived_stat_formula(chum_derived_stat stat);
const char *game_derived_stat_purpose(chum_derived_stat stat);
int game_derived_stat_value(const chum_derived_stats *derived,
                            chum_derived_stat stat);
bool game_character_upgrade_preview(
    const chum_crew_member *member,
    chum_character_section section, int selection,
    chum_character_upgrade_preview *preview);
bool game_validate_build(const chum_crew_member *member,
                         char *error, size_t error_size);
int game_attribute_upgrade_cost(const chum_crew_member *member,
                                chum_attribute attribute);
int game_skill_upgrade_cost(const chum_crew_member *member,
                            chum_skill skill);
bool game_advancement_refunds_allowed(void);
game_event game_buy_attribute(game_state *game, int crew_index,
                              chum_attribute attribute);
game_event game_buy_skill(game_state *game, int crew_index,
                          chum_skill skill);
void game_update(game_state *game);
bool game_message_visible(const game_state *game);
game_event game_toggle_tactical_pause(game_state *game);
bool game_set_movement_input(
    game_state *game, int dx, int dy, bool held);
int game_player_world_position_x(const game_state *game);
int game_player_world_position_y(const game_state *game);
int game_crew_encounter_position_x(
    const game_state *game, int crew_index);
int game_crew_encounter_position_y(
    const game_state *game, int crew_index);
int game_enemy_encounter_position_x(
    const game_state *game, int enemy_index);
int game_enemy_encounter_position_y(
    const game_state *game, int enemy_index);
game_event game_move(game_state *game, int dx, int dy);
game_event game_action(game_state *game);
game_event game_dialogue_choice(game_state *game, bool supportive);
game_event game_dialogue_select(game_state *game, int direction);
game_event game_dialogue_confirm(game_state *game);
game_event game_dialogue_choose(game_state *game, int choice_index);
int game_dialogue_recorded_choice(const game_state *game, int dialogue_id);
int game_dialogue_history_count(const game_state *game);
int game_clue_resolved_dialogue(const game_state *game, int clue_id);
bool game_speaker_portrait_cell(
    const char *speaker, bool high_stakes, int *column, int *row);
bool game_dialogue_portrait_cell(int dialogue_id, int *column, int *row);
int game_dialogue_choice_score(const game_state *game,
                               const chum_dialogue_choice *choice);
bool game_dialogue_choice_requirements(
    const game_state *game, const chum_dialogue_choice *choice,
    chum_dialogue_requirement_report *report);
bool game_dialogue_choice_requirement_summary(
    const game_state *game, const chum_dialogue_choice *choice,
    char *summary, size_t summary_size);
bool game_dialogue_choice_visible(
    const game_state *game, const chum_dialogue_choice *choice);
bool game_dialogue_choice_available(const game_state *game,
                                    const chum_dialogue_choice *choice,
                                    char *reason, size_t reason_size);
game_event game_dialogue_choose_visible(
    game_state *game, int visible_choice_index);
game_event game_tactical_action(game_state *game, chum_action action);
game_event game_quick_action(game_state *game, chum_quick_action action);
int game_standard_attack_raw_damage(game_state *game, int crew_index);
bool game_standard_attack_aim(game_state *game, int crew_index,
                              int enemy_index);
bool game_standard_attack_preview(const game_state *game, int crew_index,
                                  int enemy_index,
                                  chum_shot_preview *preview);
bool game_standard_attack_melee_target(const game_state *game,
                                       int *enemy_index);
void game_standard_attack_cancel(game_state *game);
game_event game_matrix_action(game_state *game, chum_program program);
game_event game_enter_matrix(game_state *game);
game_event game_matrix_program_select(game_state *game, int direction);
game_event game_matrix_load_program(game_state *game, chum_program program);
game_event game_matrix_toggle_map(game_state *game);
game_event game_matrix_disconnect(game_state *game, bool forced);
int game_program_memory_used(const chum_crew_member *member);
int game_matrix_storage_used(const chum_crew_member *member);
game_event game_program_toggle(game_state *game, int owner,
                               chum_program program);
game_event game_matrix_file_acquire(game_state *game, int owner, int file_id);
game_event game_matrix_file_transfer(game_state *game, int from_owner,
                                     int to_owner, int file_id);
game_event game_matrix_file_delete(game_state *game, int owner, int file_id);
game_event game_matrix_file_sell(game_state *game, int owner, int file_id);
bool game_matrix_generate(int owner, int tier,
                          chum_matrix_objective_kind objective,
                          chum_alert_level alert, uint32_t seed,
                          chum_matrix_generated_map *generated);
char game_matrix_node(const game_state *game, int x, int y);
bool game_matrix_node_mapped(const game_state *game, int x, int y);
game_event game_begin_encounter(game_state *game);
game_event game_back(game_state *game);
bool game_equip(game_state *game, int crew_index,
                chum_equipment_slot slot, int equipment_id);
game_event game_cycle_loadout(game_state *game, chum_equipment_slot slot);
int game_inventory_load(const game_state *game, int owner);
int game_inventory_capacity(const game_state *game, int owner);
bool game_service_available(const game_state *game, chum_service service);
game_event game_open_inventory(game_state *game);
game_event game_open_vendor(game_state *game);
game_event game_open_services(game_state *game);
game_event game_open_terminal(game_state *game);
game_event game_terminal_move(game_state *game, int dx, int dy);
game_event game_terminal_action(game_state *game);
game_event game_economy_move(game_state *game, int dx, int dy);
game_event game_economy_toggle_section(game_state *game);
game_event game_inventory_transfer(game_state *game, int from_owner,
                                   int to_owner,
                                   chum_inventory_section section,
                                   int record_id, int quantity);
game_event game_inventory_use(game_state *game, int owner, int item_id);
game_event game_inventory_drop(game_state *game, int owner,
                               chum_inventory_section section,
                               int record_id, int quantity);
bool game_equipment_preview(const game_state *game, int owner,
                            int equipment_id,
                            chum_equipment_preview *preview);
bool game_equipment_preview_selftest(
    char *error, size_t error_size,
    chum_equipment_preview_report *report);
int game_campaign_local_hour(const game_state *game);
int game_campaign_day(const game_state *game);
chum_campaign_phase game_campaign_phase_for(const game_state *game);
const char *game_campaign_phase_name(chum_campaign_phase phase);
int game_campaign_encounter_pressure(const game_state *game);
bool game_vendor_schedule_open(const game_state *game, int vendor_id);
int game_transit_fare(const game_state *game, int direction);
int game_vendor_quote(const game_state *game, int vendor_id, int owner,
                      chum_inventory_section section, int record_id,
                      bool selling);
game_event game_vendor_buy(game_state *game, int owner,
                           chum_inventory_section section, int record_id);
game_event game_vendor_sell(game_state *game, int owner,
                            chum_inventory_section section, int record_id);
const char *game_vendor_policy_name(chum_vendor_policy policy);
game_event game_service_purchase(game_state *game, chum_service service,
                                 int owner);
chum_loyalty_band game_loyalty_band_for(int loyalty);
int game_loyalty_change(game_state *game, int crew_index,
                        chum_loyalty_event event, int authored_delta);
int game_runner_contract_cost(const game_state *game, int crew_index);
int game_recruit_contract_cost(const game_state *game, int runner_id);
int game_runner_recovery_cost(const game_state *game, int crew_index);
const chum_crew_member *game_roster_member(
    const game_state *game, int runner_id);
bool game_recruit_available(const game_state *game, int runner_id);
int game_safehouse_callback_pending_runner(const game_state *game);
bool game_safehouse_callback_seen(const game_state *game, int runner_id);
int game_runner_payroll_quote(const game_state *game, int crew_index);
bool game_settle_runner_payroll(
    game_state *game, int gross_reward, chum_runner_payroll *payroll);
chum_roster_loss_mode game_roster_loss_mode_for(const game_state *game);
game_event game_service_option_move(game_state *game, int direction);
game_event game_deck_upgrade(game_state *game, int owner, int deck_id);
game_event game_cyberware_install(game_state *game, int owner,
                                  int equipment_id);
game_event game_cyberware_remove(game_state *game, int owner,
                                 int equipment_id);
int game_cyberware_capacity_used(const chum_crew_member *member);
int game_magic_rating(const chum_crew_member *member);
game_event game_spell_learn(game_state *game, int owner, int spell_id);
game_event game_spell_select(game_state *game, int crew_index,
                             int direction);
game_event game_spell_cast(game_state *game, int crew_index);
game_event game_spell_release(game_state *game, int crew_index);
game_event game_reload(game_state *game, int crew_index);
bool game_contact_available(const game_state *game, int contact_id);
bool game_faction_hostile(const game_state *game, int faction_id);
bool game_contract_valid(const chum_contract *contract);
int game_contract_template_index(const chum_contract *contract);
const chum_run_template *game_contract_template(
    const chum_contract *contract);
uint32_t game_contract_optional_mask(const chum_contract *contract);
bool game_contract_required_complete(const chum_contract *contract);
bool game_contract_optional_complete(const chum_contract *contract);
bool game_contract_generate(game_state *game, uint32_t seed);
bool game_contract_begin_story(game_state *game, int mission_id);
void game_contract_story_objective(
    game_state *game, uint32_t objective, chum_contract_outcome outcome);
int game_contract_complete_story(
    game_state *game, chum_contract_outcome outcome);
game_event game_contract_negotiate(game_state *game, bool press_for_more);
game_event game_contract_accept(game_state *game);
game_event game_contract_activate(game_state *game);
game_event game_contract_record_objective(
    game_state *game, uint32_t objective, chum_contract_outcome outcome);
game_event game_contract_resolve(
    game_state *game, chum_contract_state resolution,
    chum_contract_outcome outcome);
game_event game_contract_settle(game_state *game);
void game_advance_campaign_time(game_state *game, int hours);
game_event game_toggle_stealth(game_state *game);
game_event game_facility_negotiate(game_state *game);
game_event game_facility_technical(game_state *game);
game_event game_facility_magic(game_state *game);
game_event game_cinematic_start(game_state *game, int cinematic_id);
game_event game_cinematic_advance(game_state *game);
game_event game_cinematic_skip(game_state *game);
game_event game_cinematic_set_skip_held(game_state *game, bool held);
game_event game_cinematic_toggle_reduced_motion(game_state *game);
game_event game_interlude_advance(game_state *game);
game_event game_open_journal(game_state *game);
game_event game_journal_move(game_state *game, int direction);
game_event game_journal_replay(game_state *game);
void game_autopilot(game_state *game);
bool game_mixed_mode_soak_init(
    game_state *game, chum_mixed_mode_soak_report *report,
    char *error, size_t error_size);
bool game_mixed_mode_soak_quarter(
    game_state *game, uint32_t quarter,
    chum_mixed_mode_soak_report *report,
    char *error, size_t error_size);
bool game_validate(const game_state *game, char *error, size_t error_size);
bool game_genre_selftest(char *error, size_t error_size);
bool game_economy_selftest(char *error, size_t error_size,
                           chum_economy_report *report);
bool game_store_availability_selftest(
    char *error, size_t error_size,
    chum_store_availability_report *report);
bool game_acquisition_route_selftest(
    char *error, size_t error_size,
    chum_acquisition_route_report *report);
bool game_inventory_ownership_selftest(
    char *error, size_t error_size,
    chum_inventory_ownership_report *report);
bool game_stash_lifecycle_selftest(
    char *error, size_t error_size,
    chum_stash_lifecycle_report *report);
bool game_runner_loadout_selftest(
    char *error, size_t error_size,
    chum_runner_loadout_report *report);
bool game_combat_choice_selftest(
    char *error, size_t error_size,
    chum_combat_choice_report *report);
bool game_combat_cadence_selftest(
    char *error, size_t error_size,
    chum_combat_cadence_report *report);
bool game_encounter_awareness_selftest(
    char *error, size_t error_size,
    chum_encounter_awareness_report *report);
bool game_physical_movement_selftest(
    char *error, size_t error_size,
    chum_physical_movement_report *report);
bool game_same_world_encounter_selftest(
    char *error, size_t error_size,
    chum_same_world_encounter_report *report);
bool game_recovery_economy_selftest(
    char *error, size_t error_size,
    chum_recovery_economy_report *report);
bool game_contract_selftest(char *error, size_t error_size,
                            chum_contract_report *report);
bool game_goal_lifecycle_selftest(
    char *error, size_t error_size,
    chum_goal_lifecycle_report *report);
bool game_contract_world_selftest(char *error, size_t error_size);
bool game_campaign_route_selftest(
    char *error, size_t error_size,
    chum_campaign_route_report *report);
bool game_campaign_cadence_selftest(
    char *error, size_t error_size,
    chum_campaign_cadence_report *report);
bool game_run_resolution_selftest(
    char *error, size_t error_size,
    chum_run_resolution_report *report);
bool game_runner_ai_selftest(
    char *error, size_t error_size,
    chum_runner_ai_report *report);
bool game_infiltration_selftest(char *error, size_t error_size);
bool game_special_selftest(char *error, size_t error_size);
bool game_content_breadth_selftest(
    char *error, size_t error_size,
    chum_content_breadth_report *report);
bool game_matrix_selftest(char *error, size_t error_size);
bool game_dialogue_selftest(char *error, size_t error_size);
bool game_failure_selftest(char *error, size_t error_size,
                           chum_failure_report *report);
bool game_archetype_route_selftest(
    char *error, size_t error_size,
    chum_archetype_route_report *report);
bool game_advancement_selftest(
    char *error, size_t error_size,
    chum_advancement_report *report);
bool game_character_sheet_selftest(
    char *error, size_t error_size,
    chum_character_sheet_report *report);
bool game_special_feedback_selftest(
    char *error, size_t error_size,
    chum_special_feedback_report *report);
bool game_world_topology_selftest(
    char *error, size_t error_size,
    chum_world_topology_report *report);
bool game_area_action_selftest(
    char *error, size_t error_size,
    chum_area_action_report *report);
bool game_loyalty_selftest(
    char *error, size_t error_size,
    chum_loyalty_report *report);
bool game_roster_consequence_selftest(
    char *error, size_t error_size,
    chum_roster_consequence_report *report);
bool game_save_boundary_selftest(char *error, size_t error_size,
                                 chum_save_boundary_report *report);
bool game_prepare_input_mode_fixture(game_state *game, game_mode mode);
bool game_campaign_selftest(char *error, size_t error_size, uint32_t *hash);

size_t game_save_encode(const game_state *game,
                        uint8_t payload[GAME_SAVE_BYTES]);
bool game_save_decode(game_state *game, const uint8_t *payload,
                      size_t payload_size);
kilixstate_result game_save_store(kilixstate_store *store,
                                  const game_state *game);
kilixstate_result game_load_store(kilixstate_store *store,
                                  game_state *game);

bool game_graphics_init(void);
void game_graphics_shutdown(void);
bool game_render(ki_td_soft_renderer *renderer, const game_state *game);
/* Effect inventory fixtures only: hide the UI-font result tags. */
void game_render_hide_effect_tags(bool hidden);
/* Effect inventory fixtures only: screen pixels the grid primitives
 * blend other than exactly once at a fractional scale, or -1. */
int game_render_grid_seams(void);

/*
 * CR-PRESENT-002. One sample of the scrolling world camera the renderer
 * actually configures: the clamped whole-pixel logical origin, the same
 * value before the whole-pixel floor, and the world and viewport metrics
 * it was clamped against. Both origins stay floats so an instrument can
 * observe that the published origin really is the floor of a possibly
 * fractional camera rather than being handed a truncated integer.
 */
typedef struct game_world_camera {
    float origin_x;
    float origin_y;
    float clamped_x;
    float clamped_y;
    int world_width;
    int world_height;
    int view_width;
    int view_height;
    int max_x;
    int max_y;
} game_world_camera;

bool game_world_camera_sample(
    const game_state *game, game_world_camera *camera);

#endif
