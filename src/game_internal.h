#ifndef CHUMRUNNER_GAME_INTERNAL_H
#define CHUMRUNNER_GAME_INTERNAL_H

/*
 * Private declarations shared by the game simulation modules. Public
 * simulation API stays in game.h; nothing outside the game_*.c modules
 * includes this header.
 */

#include "game.h"
#include "accessibility.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#define GAME_SAVE_MAGIC UINT32_C(0x4d554843)
#define GAME_SAVE_VERSION UINT32_C(17)
#define GAME_V16_VERSION UINT32_C(16)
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
#define GAME_V17_STATE_BYTES 3872u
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
#define CHUM_LOW_TIDE_INTERLUDE 0
#define CHUM_MOVEMENT_UP (1 << 0)
#define CHUM_MOVEMENT_DOWN (1 << 1)
#define CHUM_MOVEMENT_LEFT (1 << 2)
#define CHUM_MOVEMENT_RIGHT (1 << 3)
#define CHUM_MOVEMENT_MASK (CHUM_MOVEMENT_UP | CHUM_MOVEMENT_DOWN | \
                            CHUM_MOVEMENT_LEFT | CHUM_MOVEMENT_RIGHT)

/* Cross-module declarations, grouped by defining module. */

/* game.c */
extern const chum_attribute SKILL_ATTRIBUTES[CHUM_SKILL_COUNT];
const chum_runner_ai_profile *crew_runner_ai_profile(
    const game_state *game, int crew_index);
void reset_runner_ai_postures(game_state *game);
uint32_t audio_cue_bit(game_audio_cue cue);
void set_message(game_state *game, const char *message);
void clear_special_feedback(game_state *game);
bool special_feedback_valid(const game_state *game);
int special_feedback_enemy_actor(int enemy_index);
void start_impact_feedback(
    game_state *game, int crew_index, int enemy_index, int force);
void start_reload_feedback(
    game_state *game, int actor, int source_id, int loaded);
void start_support_feedback(
    game_state *game, int healer_index, int target_index, int restored);
void clear_standard_attack(game_state *game);
void clear_enemy_attack(game_state *game);
bool fail_test(char *error, size_t error_size, const char *message);
int settle_completed_story_for_test(
    game_state *game, chum_contract_outcome outcome);
int minimum_int(int left, int right);
int maximum_int(int left, int right);
int absolute_int(int value);
uint32_t next_random(game_state *game);
int clamp_int(int value, int minimum, int maximum);
int loyalty_event_delta(chum_loyalty_event event,
                               int authored_delta);
int member_contract_cost(const chum_crew_member *member);
const chum_area *current_area(const game_state *game);
int encounter_actor_position(int cell, int offset);
void clear_encounter_offsets(game_state *game);
void sync_player_to_active_encounter(game_state *game);
void snap_player_position(game_state *game);
int area_district_id(int area_id);
int current_district_id(const game_state *game);
game_event escape_encounter(game_state *game);

/* game_world.c */
int discover_district_contacts(
    game_state *game, int district_id);
bool game_in_district(const game_state *game, int district_id);
int active_target_area(const game_state *game);
const chum_site_kit *active_site_kit(const game_state *game);
bool site_route_available(
    const game_state *game, chum_site_route route);
int district_security(const game_state *game, int area_id);
bool facility_active(const game_state *game);
void remember_facility_alert(game_state *game);
void remember_facility_route(game_state *game);
void prepare_facility(game_state *game, int area_id);
void refresh_facility_alert(game_state *game);
void facility_add_noise(game_state *game, int amount);
game_event trigger_facility_encounter(
    game_state *game, chum_encounter_origin origin, const char *reason);
game_event observe_facility_step(game_state *game, char tile);
char world_tile(const game_state *game, int x, int y);
bool tile_walkable(const game_state *game, int x, int y);
void settle_player_on_walkable_world_cell(game_state *game);
int world_cell_for_position(int position);
bool world_footprint_open(
    const game_state *game, int position_x, int position_y);
bool find_world_tile(const game_state *game, char wanted,
                            int *found_x, int *found_y);
const chum_area_action *nearby_area_action(
    const game_state *game, chum_area_action_trigger trigger,
    int effect, bool require_available);
bool nearby_area_effect(
    const game_state *game, chum_area_action_effect effect);
int next_living_crew(const game_state *game, int after);
bool member_conscious(const chum_crew_member *member);
bool member_on_active_roster(const chum_crew_member *member);
bool member_inventory_accessible(const chum_crew_member *member);
bool crew_alive(const game_state *game);
bool enemy_active(const chum_enemy *enemy);
bool enemies_alive(const game_state *game);
int next_living_enemy(const game_state *game, int after);
bool migrate_encounter_to_authored_world(game_state *game);
bool complete_mission(game_state *game);
const chum_area_link *area_link_at(
    const chum_area *area, int x, int y);
const chum_area_action *area_action_at(
    const chum_area *area, int x, int y,
    chum_area_action_trigger trigger);
void record_generated_arrival(
    game_state *game, int destination_district);
game_event transition_area(game_state *game, int direction);
game_event area_extraction_action(game_state *game);
game_event execute_area_action(
    game_state *game, const chum_area_action *action,
    bool count_step);
void update_world_movement(game_state *game);
bool encounter_footprint_open(
    const game_state *game, int crew_index,
    int position_x, int position_y);
void update_encounter_movement(game_state *game);
bool encounter_retreat_cell(
    const game_state *game, int x, int y);
game_event rest_at_safehouse(game_state *game);

/* game_crew.c */
int member_armor_stealth_modifier(const chum_crew_member *member);
int member_armor(const chum_crew_member *member);
int member_cyberware_effect(
    const chum_crew_member *member, chum_cyberware_effect effect);
int member_cyberware(const chum_crew_member *member);
int member_weapon_damage(const chum_crew_member *member);
int member_weapon_range(const chum_crew_member *member);
void advance_member(chum_crew_member *member);
int section_count(chum_inventory_section section);
bool equipment_is_equipped(const chum_crew_member *member,
                                  int equipment_id);
bool owner_has_capacity(const game_state *game, int owner,
                               chum_inventory_section section,
                               int record_id, int quantity);
uint64_t equipment_bit(int equipment_id);
uint32_t spell_bit(int spell_id);
uint32_t program_bit(int program_id);
uint32_t matrix_file_bit(int file_id);
int mask_count(uint32_t mask);
bool safehouse_access(const game_state *game);
uint32_t safehouse_callback_bit(int runner_id, unsigned int shift);
bool safehouse_callback_reveal_seen(const game_state *game);
void queue_safehouse_callback(game_state *game);
game_event acknowledge_safehouse_callback(game_state *game);
bool transit_stop_access(const game_state *game);
bool service_access(const game_state *game);
void sync_member_derived(chum_crew_member *member, bool refill);
bool apply_starter_archetype(game_state *game, int archetype_id);
bool initialize_recruit_record(chum_crew_member *member,
                                      int runner_id);
void initialize_recruitable_roster(game_state *game);
void normalize_migrated_roster(game_state *game);
int character_section_size(int section);

/* game_economy.c */
int campaign_hour_from_local(int local_hour);
bool vendor_policy_accessible(const game_state *game,
                                     const chum_vendor *vendor);
bool vendor_stocked(const chum_vendor *vendor,
                           chum_inventory_section section, int record_id);
int roster_slot_for_runner(const game_state *game, int runner_id);
void capture_slot_runner(game_state *game, int slot);
void activate_roster_runner(game_state *game, int slot,
                                   int runner_id);
game_event deck_repair_service(game_state *game, int owner);

/* game_combat.c */
char battle_tile(const game_state *game, int x, int y);
bool battle_tile_open(const game_state *game, int x, int y);
bool battle_occupied(const game_state *game, int x, int y,
                            int ignored_crew, int ignored_enemy);
int battle_crew_at(
    const game_state *game, int x, int y, int ignored_crew);
bool battle_enemy_occupied(
    const game_state *game, int x, int y, int ignored_enemy);
bool battle_cover_at(const game_state *game, int x, int y);
bool battle_los(const game_state *game, int x0, int y0, int x1, int y1);
int battle_distance(int x0, int y0, int x1, int y1);
bool battle_cell_killzone(
    const game_state *game, int x, int y);
void set_crew_encounter_cell(
    game_state *game, int crew_index, int x, int y, bool animate);
void set_enemy_encounter_cell(
    game_state *game, int enemy_index, int x, int y, bool animate);
void update_encounter_motion_offsets(game_state *game);
bool facility_battle(const game_state *game);
void secure_facility_objective(
    game_state *game, chum_facility_route route,
    chum_contract_outcome outcome);
void restore_crew_after_failure(game_state *game);
void finish_encounter(game_state *game);
bool damage_enemy(game_state *game, int enemy_index, int raw_damage,
                         bool armor_piercing);
void wake_hostiles_near(
    game_state *game, int target_x, int target_y, int noise);
bool resolve_crew_attack_damage(
    game_state *game, int enemy_index, int raw_damage,
    bool armor_piercing, int noise);
void move_enemy_toward(
    game_state *game, int enemy_index, int target,
    int unavailable_crew);
void damage_crew(game_state *game, int enemy_index,
                        int target_index, int raw_damage);
bool add_stun(game_state *game, int target_index, int amount);
int runner_pressure_score(
    const game_state *game, const chum_crew_member *member);
bool runner_should_retreat(
    const game_state *game, int crew_index,
    const chum_runner_ai_profile *profile);
chum_runner_ai_action companion_ai_step(
    game_state *game, int crew_index, int leader_index,
    const chum_runner_ai_profile *profile,
    chum_runner_posture posture);
void companion_posture_phase(
    game_state *game, int unavailable_crew, int leader_index);
bool support_heal(game_state *game, int healer_index);
int panic_fire_damage(
    const chum_enemy_archetype *archetype,
    const chum_enemy *enemy, int raw_damage);
bool physical_combat_phase(
    game_state *game, int unavailable_crew,
    int follow_leader, bool matrix_host_phase,
    game_event *phase_event);
void enemy_turn(game_state *game);
void spend_action_points(game_state *game, int cost);
bool target_in_weapon_range(const game_state *game,
                                   const chum_crew_member *actor,
                                   const chum_enemy *enemy, int bonus);
bool move_active_toward_target(game_state *game);
bool move_active_toward_cell(
    game_state *game, int target_x, int target_y, int stop_distance);
game_event tactical_interact(game_state *game);

/* game_story.c */
uint32_t cinematic_bit(int cinematic_id);
game_event start_mission_cinematic(
    game_state *game, int mission_id, chum_story_trigger trigger);
int pending_interlude_after_cinematic(const game_state *game,
                                             int cinematic_id);
int finale_ending_cinematic(const game_state *game);
game_event start_pending_finale_ending(game_state *game,
                                              int finished_cinematic);
game_event start_interlude(game_state *game, int interlude_id);
void record_dialogue_choice(game_state *game, int dialogue_id,
                                   int choice_index);
bool dialogue_mission_requirement_met(
    const game_state *game, const chum_dialogue_choice *choice);
int dialogue_raw_choice_for_visible(
    const game_state *game, const chum_dialogue *dialogue,
    int visible_choice_index);

/* game_matrix.c */
bool matrix_open(const game_state *game, int x, int y);
int matrix_ap_max(const game_state *game);
void matrix_mark_node(game_state *game, int x, int y);
void matrix_update_trace_stage(game_state *game);
void reset_matrix_session(game_state *game);
int matrix_travel_direction(int dx, int dy);
void matrix_spawn_ice(game_state *game);
game_event matrix_turn(game_state *game);
game_event move_matrix(game_state *game, int dx, int dy);

/* game_save.c */
void put_u32(uint8_t *bytes, uint32_t value);
void collapse_current_contact_reputation(
    uint8_t payload[GAME_SAVE_BYTES]);
void create_v2_fixture(uint8_t payload[GAME_V2_BYTES]);

/* game_selftest_economy.c */
bool economy_place_at_contact(game_state *game, int area_id);

/* game_selftest_campaign.c */
bool find_scripted_fire_solution(
    const game_state *game, int *crew_index, int *enemy_index);
bool resolve_scripted_encounter(game_state *game);
bool route_world_to(game_state *game, char wanted);
bool travel_to_area(game_state *game, int target_area);
bool route_matrix_objective(game_state *game);
bool complete_matrix_objective_script(game_state *game);
bool place_world_adjacent_to(game_state *game, char wanted,
                                    int *move_x, int *move_y);
bool setup_site_kit_fixture(
    game_state *game, int mission_id, int *move_x, int *move_y);
bool setup_infiltration_fixture(
    game_state *game, int *move_x, int *move_y);
bool find_matrix_objective(const game_state *game,
                                  int *objective_x, int *objective_y);
bool place_active_near_encounter_feature(
    game_state *game, char feature, int *feature_x, int *feature_y);

/* game_selftest_combat.c */
bool adjacent_encounter_cell(
    const game_state *game, int x, int y,
    int ignored_crew, int ignored_enemy,
    int *next_x, int *next_y);

/* game_selftest_systems.c */
bool matrix_test_enter(game_state *game);

/* game_selftest_story.c */
bool prepare_dialogue_test_fixture(
    game_state *game, int dialogue_id, bool high_social,
    bool has_callback, bool has_escrow);
void failure_down_member(chum_crew_member *member);
bool prepare_failure_contract(game_state *game, uint32_t seed);

/* game_selftest_state.c */
bool resolve_campaign_story(game_state *game, int expected_cinematic);
const chum_area_action *area_action_by_id(
    int area_id, const char *identifier);

#endif
