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
#define GAME_WORLD_ROWS 12
#define GAME_SAVE_BYTES 768u
#define GAME_AUDIO_CUE_COUNT 10u

#define CHUM_CREW_COUNT 3
#define CHUM_STARTER_ARCHETYPE_COUNT 3
#define CHUM_ATTRIBUTE_COUNT 6
#define CHUM_SKILL_COUNT 6
#define CHUM_AREA_COUNT 6
#define CHUM_MISSION_COUNT 6
#define CHUM_DIALOGUE_COUNT 6
#define CHUM_INTERLUDE_COUNT 2
#define CHUM_ITEM_COUNT 4
#define CHUM_EQUIPMENT_COUNT 9
#define CHUM_ENEMY_ARCHETYPE_COUNT 4
#define CHUM_ENEMY_MAX 3
#define CHUM_BATTLEFIELD_COUNT 6
#define CHUM_BATTLE_COLUMNS 10
#define CHUM_BATTLE_ROWS 7
#define CHUM_STANDARD_ATTACK_TICKS 12
#define CHUM_ENEMY_ATTACK_TICKS 12
#define CHUM_MATRIX_COLUMNS 7
#define CHUM_MATRIX_ROWS 5
#define CHUM_CINEMATIC_MAX 32
#define CHUM_CINEMATIC_CAPTION_LINES 2

/* Updated only after deterministic release-gate output is reviewed. */
#define GAME_EXPECTED_SELFTEST_CRC UINT32_C(0x1099b68a)
#define GAME_EXPECTED_RENDER_CRC UINT32_C(0xc30c6fee)
#define GAME_EXPECTED_RECOIL_RENDER_CRC UINT32_C(0x7715715c)
#define GAME_EXPECTED_ENEMY_ATTACK_RENDER_CRC UINT32_C(0x391d5965)
#define GAME_EXPECTED_CAMPAIGN_CRC UINT32_C(0xf6db6d72)
#define GAME_EXPECTED_WORLD_RENDER_CRC UINT32_C(0x5fe60e57)
#define GAME_EXPECTED_DIALOGUE_RENDER_CRC UINT32_C(0x81ec1c77)
#define GAME_EXPECTED_MATRIX_RENDER_CRC UINT32_C(0x9db59764)
#define GAME_EXPECTED_BRINE_RENDER_CRC UINT32_C(0x789442c8)
#define GAME_EXPECTED_SUMP_RENDER_CRC UINT32_C(0x4118b5bf)
#define GAME_EXPECTED_CINDER_RENDER_CRC UINT32_C(0xf19b0134)
#define GAME_EXPECTED_INTERLUDE_RENDER_CRC UINT32_C(0xaa6cc460)
#define GAME_EXPECTED_ACT2_INTERLUDE_RENDER_CRC UINT32_C(0x1bcb55d0)
#define GAME_EXPECTED_NEW_GAME_RENDER_CRC UINT32_C(0xc8054857)
#define GAME_EXPECTED_ONBOARDING_RENDER_CRC UINT32_C(0xee2d8b31)
#define GAME_EXPECTED_CHARACTER_RENDER_CRC UINT32_C(0x0e50e83f)
#define GAME_EXPECTED_CINEMATIC_FIRST_CRC UINT32_C(0x4396dc4d)
#define GAME_EXPECTED_CINEMATIC_FINAL_CRC UINT32_C(0x7078d9a6)
#define GAME_EXPECTED_CINEMATIC_REDUCED_CRC UINT32_C(0x5969d086)
#define GAME_EXPECTED_CINEMATIC_JOURNAL_CRC UINT32_C(0xca0138f7)
#define GAME_EXPECTED_CINEMATIC_MISSING_CRC UINT32_C(0x36dec5cf)

typedef enum game_mode {
    GAME_MODE_WORLD = 0,
    GAME_MODE_ENCOUNTER = 1,
    GAME_MODE_MATRIX = 2,
    GAME_MODE_DIALOGUE = 3,
    GAME_MODE_CINEMATIC = 4,
    GAME_MODE_JOURNAL = 5,
    GAME_MODE_INTERLUDE = 6,
    GAME_MODE_NEW_GAME = 7,
    GAME_MODE_CHARACTER = 8
} game_mode;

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
    GAME_EVENT_CINEMATIC = 10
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
    GAME_AUDIO_DIALOGUE = 9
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

typedef enum chum_tutorial_route {
    CHUM_TUTORIAL_COMBAT = 0,
    CHUM_TUTORIAL_MATRIX = 1,
    CHUM_TUTORIAL_MAGIC = 2
} chum_tutorial_route;

typedef enum chum_runner_state {
    CHUM_RUNNER_ACTIVE = 0,
    CHUM_RUNNER_AVAILABLE = 1,
    CHUM_RUNNER_RECOVERING = 2,
    CHUM_RUNNER_INCAPACITATED = 3
} chum_runner_state;

typedef enum chum_action {
    CHUM_ACTION_AIM = 0,
    CHUM_ACTION_ROLE = 1,
    CHUM_ACTION_COVER = 2,
    CHUM_ACTION_SWITCH = 3,
    CHUM_ACTION_OVERWATCH = 4,
    CHUM_ACTION_TARGET = 5,
    CHUM_ACTION_ITEM = 6,
    CHUM_ACTION_FIRE = 7
} chum_action;

typedef struct chum_shot_preview {
    bool valid_target;
    bool in_range;
    bool line_of_sight;
    bool target_in_cover;
    bool can_fire;
    int distance;
    int weapon_range;
    int hit_chance;
    int damage_min;
    int damage_max;
    int armor;
} chum_shot_preview;

typedef enum chum_program {
    CHUM_PROGRAM_SPOOF = 0,
    CHUM_PROGRAM_SLEAZE = 1,
    CHUM_PROGRAM_SPIKE = 2
} chum_program;

typedef enum chum_equipment_slot {
    CHUM_SLOT_WEAPON = 0,
    CHUM_SLOT_ARMOR = 1,
    CHUM_SLOT_CYBERWARE = 2
} chum_equipment_slot;

typedef enum chum_enemy_ai {
    CHUM_AI_ASSAULT = 0,
    CHUM_AI_RANGED = 1,
    CHUM_AI_COVER = 2,
    CHUM_AI_HUNTER = 3
} chum_enemy_ai;

typedef enum chum_story_trigger {
    CHUM_STORY_TRIGGER_COMPLETION = 0,
    CHUM_STORY_TRIGGER_ENCOUNTER = 1,
    CHUM_STORY_TRIGGER_MATRIX = 2
} chum_story_trigger;

typedef enum chum_status {
    CHUM_STATUS_CLEAR = 0,
    CHUM_STATUS_MARKED = 1,
    CHUM_STATUS_JAMMED = 2,
    CHUM_STATUS_BURNING = 3,
    CHUM_STATUS_SUPPRESSED = 4
} chum_status;

typedef struct chum_area {
    const char *id;
    const char *name;
    const char *world[GAME_WORLD_ROWS];
    int entry_x;
    int entry_y;
} chum_area;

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
} chum_mission;

typedef struct chum_dialogue {
    const char *id;
    const char *speaker;
    const char *prompt;
    const char *accept;
    const char *refuse;
    int loyalty_crew;
    int loyalty_gain;
    uint32_t consequence_bit;
} chum_dialogue;

typedef struct chum_item {
    const char *id;
    const char *name;
    int power;
} chum_item;

typedef struct chum_equipment {
    const char *id;
    const char *name;
    chum_equipment_slot slot;
    int power;
    int range;
} chum_equipment;

typedef struct chum_enemy_archetype {
    const char *id;
    const char *name;
    int hp;
    int armor;
    int damage;
    int range;
    chum_enemy_ai ai;
} chum_enemy_archetype;

typedef struct chum_battlefield {
    const char *rows[CHUM_BATTLE_ROWS];
} chum_battlefield;

typedef struct chum_matrix_map {
    const char *rows[CHUM_MATRIX_ROWS];
} chum_matrix_map;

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
} chum_starter_archetype;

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
    uint32_t owned_equipment_mask;
    int availability;
    int fee;
    int recovery_runs;
    chum_runner_state runner_state;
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
} chum_enemy;

typedef struct game_state {
    int player_x;
    int player_y;
    int credits;
    int reputation;
    int mission_stage;
    uint32_t contact_mask;
    uint32_t steps;
    uint32_t tick;
    game_player_facing player_facing;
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
    int inventory[CHUM_ITEM_COUNT];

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

    int matrix_x;
    int matrix_y;
    int matrix_ice_hp;
    int matrix_progress;
    int matrix_ap;
    chum_program matrix_program;
    game_mode matrix_return_mode;
    int matrix_operator;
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

    bool quit;
    char message[96];
} game_state;

typedef struct game_audio {
    kilix_game_audio runtime;
} game_audio;

extern const game_profile GAME_PROFILE;

const chum_area *game_content_area(int index);
const chum_mission *game_content_mission(int index);
const chum_dialogue *game_content_dialogue(int index);
const chum_item *game_content_item(int index);
const chum_equipment *game_content_equipment(int index);
const chum_enemy_archetype *game_content_enemy(int index);
const chum_battlefield *game_content_battlefield(int index);
const chum_matrix_map *game_content_matrix(void);
const chum_cinematic *game_content_cinematic(int index);
int game_content_cinematic_count(void);
const chum_interlude *game_content_interlude(int index);
const chum_starter_archetype *game_content_starter_archetype(int index);
bool game_content_validate(char *error, size_t error_size);

const char *game_crew_name(int index);
const char *game_crew_role_name(int index);
const char *game_crew_role_action(int index);
const char *game_status_name(chum_status status);
const char *game_attribute_name(chum_attribute attribute);
const char *game_skill_name(chum_skill skill);
const char *game_runner_state_name(chum_runner_state state);

void game_init(game_state *game);
void game_begin_new_game(game_state *game);
game_event game_new_game_select(game_state *game, int direction);
game_event game_new_game_confirm(game_state *game);
game_event game_tutorial_attempt(game_state *game,
                                 chum_tutorial_route route);
game_event game_open_character(game_state *game);
game_event game_character_toggle_section(game_state *game);
bool game_derive_stats(const chum_crew_member *member,
                       chum_derived_stats *derived);
bool game_validate_build(const chum_crew_member *member,
                         char *error, size_t error_size);
int game_attribute_upgrade_cost(const chum_crew_member *member,
                                chum_attribute attribute);
int game_skill_upgrade_cost(const chum_crew_member *member,
                            chum_skill skill);
game_event game_buy_attribute(game_state *game, int crew_index,
                              chum_attribute attribute);
game_event game_buy_skill(game_state *game, int crew_index,
                          chum_skill skill);
void game_update(game_state *game);
game_event game_move(game_state *game, int dx, int dy);
game_event game_action(game_state *game);
game_event game_dialogue_choice(game_state *game, bool supportive);
game_event game_tactical_action(game_state *game, chum_action action);
int game_standard_attack_raw_damage(game_state *game, int crew_index);
bool game_standard_attack_aim(game_state *game, int crew_index,
                              int enemy_index);
bool game_standard_attack_preview(const game_state *game, int crew_index,
                                  int enemy_index,
                                  chum_shot_preview *preview);
void game_standard_attack_cancel(game_state *game);
game_event game_matrix_action(game_state *game, chum_program program);
game_event game_enter_matrix(game_state *game);
game_event game_begin_encounter(game_state *game);
game_event game_back(game_state *game);
bool game_equip(game_state *game, int crew_index,
                chum_equipment_slot slot, int equipment_id);
game_event game_cycle_loadout(game_state *game, chum_equipment_slot slot);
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
bool game_validate(const game_state *game, char *error, size_t error_size);
bool game_genre_selftest(char *error, size_t error_size);
bool game_campaign_selftest(char *error, size_t error_size, uint32_t *hash);

size_t game_save_encode(const game_state *game,
                        uint8_t payload[GAME_SAVE_BYTES]);
bool game_save_decode(game_state *game, const uint8_t *payload,
                      size_t payload_size);
kilixstate_result game_save_store(kilixstate_store *store,
                                  const game_state *game);
kilixstate_result game_load_store(kilixstate_store *store,
                                  game_state *game);

bool game_audio_init(game_audio *audio, bool live);
void game_audio_play(game_audio *audio, game_audio_cue cue);
void game_audio_update(game_audio *audio, float seconds);
void game_audio_shutdown(game_audio *audio);
bool game_audio_selftest(void);
bool game_audio_assets_selftest(size_t *loaded_cues);

bool game_graphics_init(void);
void game_graphics_shutdown(void);
bool game_render(ki_td_soft_renderer *renderer, const game_state *game);

#endif
