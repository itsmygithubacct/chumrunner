#ifndef CHUMRUNNER_MAIN_INTERNAL_H
#define CHUMRUNNER_MAIN_INTERNAL_H

/*
 * Private declarations shared by the executable's entry point and its
 * command-line test commands.
 */

#include "game.h"
#include "accessibility.h"
#include "audio.h"
#include "input.h"
#include "localization.h"
#include "release.h"
#include "save_corruption.h"
#include "telemetry.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Cross-module declarations, grouped by defining module. */

/* main.c */
uint32_t game_pointer_key(game_mode mode, const kittyin_mouse_event *mouse,
                          float x, float y);
bool init_state_store(kilixstate_store *store, const char *base);
void handle_key(const kittykb_event *event, game_state *game,
                       game_audio *audio, kilixstate_store *store,
                       bool store_ready);
void handle_input_actions(
    game_input *input, const kittyin_action_event *actions,
    size_t count, game_state *game, game_audio *audio,
    kilixstate_store *store, bool store_ready);

/* main_tests.c */
int selftest(void);
int campaign_test(void);
int campaign_routes_test(void);
int campaign_cadence_test(void);
int combat_cadence_test(void);
int encounter_awareness_test(void);
int physical_movement_test(void);
int same_world_encounter_test(void);
int run_resolution_test(void);
int runner_ai_test(void);
int character_sheet_test(void);
int economy_test(void);
int store_availability_test(void);
int acquisition_route_test(void);
int contract_test(void);
int goal_lifecycle_test(void);
int infiltration_test(void);
int combat_choice_test(void);
int recovery_economy_test(void);
int special_test(void);
int content_breadth_test(void);
int special_feedback_test(void);
int matrix_test(void);
int dialogue_test(void);
int save_boundary_test(void);
int failure_test(void);
int archetype_route_test(void);
int advancement_test(void);
int world_topology_test(void);
int area_action_test(void);
int loyalty_test(void);
int roster_consequence_test(void);
int inventory_ownership_test(void);
int stash_lifecycle_test(void);
int fixture_test(const char *directory);
int fixture_export(const char *path);
int save_test(const char *base_directory);
int save_corruption_test(const char *base_directory);
int audio_test(void);
int telemetry_report(const char *path);
int audio_config_check(const char *path);
int audio_state_test(const char *path);

/* main_capture.c */
int capture_replay(const char *script_path, const char *output_dir);

/* main_effect_tests.c */
int effect_inventory_test(void);

/* main_render_tests.c */
bool write_scenario_render(ki_td_soft_renderer *renderer,
                                  const char *base_path,
                                  const char *scenario);
bool capture_indexed_cinematic(
    ki_td_soft_renderer *renderer, const char *base_path,
    int cinematic_id, const char *expected_id, int page,
    const char *scenario, uint32_t *hash);
int render_test(const char *path);

/* main_art_tests.c */
int physical_actor_test(const char *path);
int district_landmarks_test(const char *path);
int mission_sites_test(const char *path);
int cinematic_test(const char *path);

/* main_input_tests.c */
bool physical_movement_input_selftest(
    int *keyboard_routes, int *controller_routes);
bool same_world_encounter_input_selftest(
    int *keyboard_routes, int *controller_routes);
int feedback_latency_test(void);
int world_scroll_test(void);
int runner_loadout_test(void);
int inventory_verbs_test(void);
int controller_input_test(void);
int controls_check(const char *path);
int accessibility_check(const char *path);

/* main_ui_tests.c */
bool accessibility_render_hash(
    const game_state *game, int width, int height, uint32_t *hash);
bool accessibility_capture(
    const game_state *game, const char *path, const char *scenario,
    int width, int height, uint32_t *hash);
int matrix_ui_test(const char *path);
int equipment_preview_test(const char *path);
bool conversation_open(
    game_state *game, int dialogue_id, game_text_speed speed,
    bool complete);
int conversation_ui_test(const char *path);
int identity_object_art_test(const char *path);
bool accessibility_all_mode_render_selftest(int *render_count);
int accessibility_test(const char *path);

/* main_release_tests.c */
int localization_test(const char *path);
int area_revisit_test(const char *path);
int release_readiness_test(const char *base_directory);
int mixed_mode_soak_test(const char *base_directory);

#endif
