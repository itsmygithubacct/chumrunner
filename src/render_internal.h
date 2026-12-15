#ifndef CHUMRUNNER_RENDER_INTERNAL_H
#define CHUMRUNNER_RENDER_INTERNAL_H

/*
 * Private declarations shared by the renderer modules: logical layout,
 * atlas geometry, loaded art, and drawing helpers.
 */

#include "game.h"
#include "accessibility.h"
#include "input.h"
#include "localization.h"

#include "kilix_assets.h"
#include "kilix_ui.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_X 20.0f
#define MAP_Y 38.0f
#define TILE_W 14.0f
#define TILE_H 10.0f
#define WORLD_VIEW_WIDTH 258
#define WORLD_VIEW_HEIGHT 224
#define WORLD_TILE_SIZE 32
#define WORLD_ACTOR_WIDTH 28
#define WORLD_ACTOR_HEIGHT 32
#define GAME_BACKDROP_COUNT 4
#define PHYSICAL_ACTOR_DIRECTIONS 4
#define PHYSICAL_ACTOR_STATES 9
#define PHYSICAL_ACTOR_COLUMNS \
    (PHYSICAL_ACTOR_DIRECTIONS * PHYSICAL_ACTOR_STATES)
#define PHYSICAL_RUNNER_ROWS 11
#define PHYSICAL_HOSTILE_ROWS CHUM_ENEMY_ROLE_COUNT
#define PHYSICAL_ACTOR_CELL_WIDTH 28u
#define PHYSICAL_ACTOR_CELL_HEIGHT 32u
#define PORTRAIT_COLUMNS 20
#define PORTRAIT_ROWS 2
#define PORTRAIT_CELL_WIDTH 80u
#define PORTRAIT_CELL_HEIGHT 80u
#define OBJECT_ART_COLUMNS 16
#define OBJECT_ART_ROWS 6
#define OBJECT_ART_CELL_WIDTH 24u
#define OBJECT_ART_CELL_HEIGHT 24u
#define OBJECT_ITEM_START 0
#define OBJECT_PROGRAM_START (OBJECT_ITEM_START + CHUM_ITEM_COUNT)
#define OBJECT_EQUIPMENT_START \
    (OBJECT_PROGRAM_START + CHUM_PROGRAM_COUNT)
#define OBJECT_SPELL_START \
    (OBJECT_EQUIPMENT_START + CHUM_EQUIPMENT_COUNT)
#define OBJECT_STATUS_START (OBJECT_SPELL_START + CHUM_SPELL_COUNT)
#define OBJECT_STATUS_COUNT 5
#define OBJECT_SYSTEM_START \
    (OBJECT_STATUS_START + OBJECT_STATUS_COUNT)
#define OBJECT_SYSTEM_COUNT 6
#define OBJECT_ART_CELL_COUNT \
    (OBJECT_SYSTEM_START + OBJECT_SYSTEM_COUNT)
#define MATRIX_ART_COLUMNS 8
#define MATRIX_ART_ROWS 7
#define MATRIX_ART_CELL_WIDTH 48u
#define MATRIX_ART_CELL_HEIGHT 64u
#define LANDMARK_ART_COLUMNS 8
#define LANDMARK_ART_ROWS 7
#define LANDMARK_ART_CELL_WIDTH 64u
#define LANDMARK_ART_CELL_HEIGHT 64u
#define LANDMARK_AREA_CELL_COUNT CHUM_AREA_COUNT
#define LANDMARK_EXTERIOR_CELL_START 30
#define LANDMARK_RESIDENT_CELL_START 44
#define LANDMARK_STORY_CELL_START 52
#define LANDMARK_ART_CELL_COUNT 56
#define MISSION_SITE_ART_COLUMNS 6
#define MISSION_SITE_ART_ROWS 6
#define MISSION_SITE_ART_CELL_WIDTH 64u
#define MISSION_SITE_ART_CELL_HEIGHT 64u
#define MISSION_SITE_ART_PARTS 3
#define MISSION_SITE_ART_CELL_COUNT \
    (CHUM_MISSION_COUNT * MISSION_SITE_ART_PARTS)
#define GAME_GRAPHICS_CACHE_BYTES (128u * 1024u * 1024u)
#define CINEMATIC_MOTION_TICKS 180u
#define CINEMATIC_BRIDGE_TICKS 18u
#define CINEMATIC_RUNTIME_WIDTH 320
#define CINEMATIC_RUNTIME_HEIGHT 180

typedef enum physical_actor_state {
    PHYSICAL_ACTOR_IDLE = 0,
    PHYSICAL_ACTOR_WALK_A = 1,
    PHYSICAL_ACTOR_WALK_B = 2,
    PHYSICAL_ACTOR_AIM = 3,
    PHYSICAL_ACTOR_ACTION = 4,
    PHYSICAL_ACTOR_SUPPORT = 5,
    PHYSICAL_ACTOR_HIT = 6,
    PHYSICAL_ACTOR_RELOAD = 7,
    PHYSICAL_ACTOR_DOWN = 8
} physical_actor_state;

_Static_assert(
    OBJECT_ART_CELL_COUNT == OBJECT_ART_COLUMNS * OBJECT_ART_ROWS,
    "native object atlas dimensions must cover every catalog cell");

typedef struct world_palette {
    uint32_t ground;
    uint32_t ground_detail;
    uint32_t wall;
    uint32_t wall_light;
    uint32_t wall_shadow;
    uint32_t water;
    uint32_t accent;
    uint32_t warm;
} world_palette;

typedef struct native_area_landmark_profile {
    int signature_x;
    int signature_y;
    int story_cell;
    int story_x;
    int story_y;
} native_area_landmark_profile;

typedef struct native_district_landmark_profile {
    int area_index;
    int first_x;
    int first_y;
    int second_x;
    int second_y;
    int resident_x;
    int resident_y;
} native_district_landmark_profile;

typedef struct native_mission_site_profile {
    int area_index;
    int objective_x;
    int objective_y;
    int security_x;
    int security_y;
    int extraction_x;
    int extraction_y;
} native_mission_site_profile;

enum { WORLD_DEPTH_ITEM_MAX = 384 };

typedef enum world_depth_kind {
    WORLD_DEPTH_NATIVE_AREA = 0,
    WORLD_DEPTH_NATIVE_MISSION = 1,
    WORLD_DEPTH_NULL_LANDMARK = 2,
    WORLD_DEPTH_NULL_STORY_PROP = 3,
    WORLD_DEPTH_PROP = 4,
    WORLD_DEPTH_NULL_RESIDENT = 5,
    WORLD_DEPTH_CONTACT = 6,
    WORLD_DEPTH_CREW = 7,
    WORLD_DEPTH_ENEMY = 8
} world_depth_kind;

typedef struct world_depth_item {
    int ground_y;
    world_depth_kind kind;
    uint32_t stable_key;
    int index;
    int detail;
    int x;
    int y;
    float foot_x;
    float foot_y;
    char tile;
} world_depth_item;

/* Cross-module declarations, grouped by defining module. */

/* render.c */
void draw_backdrop(ki_td_soft_renderer *renderer,
                          const ki_td_view *view, const game_state *game);
uint32_t tile_color(char tile);
bool contract_opportunity_at(
    const game_state *game, const chum_area *area, int x, int y);
void localized_text_at(
    sr_canvas *canvas, const ki_td_view *view,
    float x, float y, const char *localized,
    uint32_t color, int scale);
void text_at(sr_canvas *canvas, const ki_td_view *view,
                    float x, float y, const char *text,
                    uint32_t color, int scale);
void revealed_lines(
    const game_state *game, const char *const *source, size_t count,
    char output[CHUM_CINEMATIC_CAPTION_LINES][256],
    const char *visible_lines[CHUM_CINEMATIC_CAPTION_LINES]);
kilix_ui_style game_ui_style(uint32_t panel, uint32_t border);
bool draw_foot_anchored(ki_td_soft_renderer *renderer,
                               const ki_td_view *view,
                               const ki_td_rgba8 *image,
                               float foot_x, float foot_y,
                               int width, int height, float alpha);
void grid_rect(ki_td_soft_renderer *renderer, const ki_td_view *view,
               float x, float y, float width, float height,
               uint32_t rgb, float alpha);
void grid_line(ki_td_soft_renderer *renderer, const ki_td_view *view,
               float x0, float y0, float x1, float y1, float width,
               uint32_t rgb, float alpha);
void grid_ellipse(ki_td_soft_renderer *renderer, const ki_td_view *view,
                  float x, float y, float radius_x, float radius_y,
                  uint32_t rgb, float alpha);
void grid_circle(ki_td_soft_renderer *renderer, const ki_td_view *view,
                 float x, float y, float radius, uint32_t rgb, float alpha);
void grid_icon(ki_td_soft_renderer *renderer, const ki_td_view *view,
               float x, float y, char glyph, uint32_t rgb);
float world_cell_center(int cell);
float encounter_position_pixel(int position);
float crew_encounter_center_x(
    const game_state *game, int crew_index);
float crew_encounter_center_y(
    const game_state *game, int crew_index);
float crew_encounter_foot_y(
    const game_state *game, int crew_index);
float enemy_encounter_center_x(
    const game_state *game, int enemy_index);
float enemy_encounter_center_y(
    const game_state *game, int enemy_index);
float enemy_encounter_foot_y(
    const game_state *game, int enemy_index);
float matrix_node_center_x(int column);
float matrix_node_center_y(int row);
void matrix_fill_quad(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float x0, float y0, float x1, float y1,
    float x2, float y2, float x3, float y3,
    uint32_t color, float alpha);
void standard_attack_recoil_offset(const game_state *game, int actor,
                                          float *offset_x, float *offset_y);
physical_actor_state physical_walk_state(
    const game_state *game, bool moving);
game_player_facing physical_direction_from_delta(
    float delta_x, float delta_y, game_player_facing fallback);
const world_palette *palette_for_area(const chum_area *area);
char visual_world_tile(const chum_area *area, int x, int y);
bool visual_wall_at(const chum_area *area, int x, int y);
uint32_t world_visual_noise(int x, int y, int district);
uint32_t text_visual_seed(const char *text);
int area_actor_identity(
    const game_state *game, const chum_area *area, int x, int y);

/* render_assets.c */
extern const world_palette WORLD_PALETTES[CHUM_DISTRICT_COUNT];
extern const native_area_landmark_profile
NATIVE_AREA_LANDMARKS[CHUM_AREA_COUNT];
extern const native_district_landmark_profile
NATIVE_DISTRICT_LANDMARKS[CHUM_DISTRICT_COUNT];
extern const native_mission_site_profile
NATIVE_MISSION_SITES[CHUM_MISSION_COUNT];
extern const native_mission_site_profile
NATIVE_MERCY_INSTANCE_SITE;
extern const kilix_asset_image *game_backdrops[GAME_BACKDROP_COUNT];
extern const kilix_asset_image *game_cinematics[CHUM_CINEMATIC_MAX];
extern ki_td_rgba8 game_cinematic_runtime[CHUM_CINEMATIC_MAX];
bool controller_prompts(const game_state *game);
bool actor_cell(
    int row, game_player_facing direction, physical_actor_state state,
    ki_td_rgba8 *image);
bool hostile_cell(
    int row, game_player_facing direction, physical_actor_state state,
    ki_td_rgba8 *image);
bool environment_cell(int column, int row, ki_td_rgba8 *image);
bool landmark_art_cell(int index, ki_td_rgba8 *image);
bool mission_site_art_cell(int index, ki_td_rgba8 *image);
bool matrix_art_cell(int column, int row, ki_td_rgba8 *image);
bool portrait_cell(int column, int row, ki_td_rgba8 *image);
bool object_art_cell(int index, ki_td_rgba8 *image);
int item_art_index(int item_id);
int program_art_index(int program_id);
int equipment_art_index(int equipment_id);
int spell_art_index(int spell_id);
int status_art_index(chum_status status);
bool draw_panel_art(ki_td_soft_renderer *renderer, const ki_td_view *view,
                    float x, float y, int width, int height);
void draw_object_art(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int index, float x, float y, int width, int height, float alpha);

/* render_world.c */
int crew_runner_identity(
    const game_state *game, int crew_index);
uint32_t runner_identity_color(int runner_id);
void draw_runner_identity_overlay(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int runner_id, float foot_x, float foot_y, float alpha);
int collect_world_depth_items(
    const game_state *game, const chum_area *area,
    world_depth_item items[WORLD_DEPTH_ITEM_MAX]);
void draw_static_world_depth_item(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const chum_area *area,
    const world_palette *palette, const world_depth_item *item);
void scrolling_world_camera(
    const game_state *game, game_world_camera *camera);
void configure_scrolling_world_view(
    ki_td_view *view, const game_state *game, int shake_x, int shake_y);
void draw_scrolling_world_environment(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game);
void draw_noir_scene_grade(
    ki_td_soft_renderer *renderer, const ki_td_view *view);
void draw_scrolling_world(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game);

/* render_hud.c */
void draw_compact_meter(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float x, float y, float width, int value, int maximum,
    uint32_t color);
void draw_bottom_message_bar(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game);
void draw_world_party_rail(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game);
void mask_outside_logical_frame(
    ki_td_soft_renderer *renderer, const ki_td_view *view);
void draw_legacy_world(ki_td_soft_renderer *renderer,
                              const ki_td_view *view,
                              const game_state *game);

/* render_combat.c */
void draw_special_feedback(
    ki_td_soft_renderer *renderer,
    const ki_td_view *world_view,
    const ki_td_view *ui_view,
    const game_state *game);
void draw_tactical(ki_td_soft_renderer *renderer,
                          const ki_td_view *world_view,
                          const ki_td_view *ui_view,
                          const game_state *game);

/* render_matrix.c */
void draw_matrix_rail(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game);
void draw_matrix(ki_td_soft_renderer *renderer,
                        const ki_td_view *world_view,
                        const ki_td_view *ui_view,
                        const game_state *game);

/* render_story.c */
void draw_dialogue(ki_td_soft_renderer *renderer,
                          const ki_td_view *world_view,
                          const ki_td_view *ui_view,
                          const game_state *game);
void draw_cinematic(ki_td_soft_renderer *renderer,
                           const ki_td_view *view,
                           const game_state *game);
void draw_interlude(ki_td_soft_renderer *renderer,
                           const ki_td_view *view,
                           const game_state *game);
void draw_journal(ki_td_soft_renderer *renderer,
                         const ki_td_view *view,
                         const game_state *game);
void draw_new_game(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game);
void format_character_preview_deltas(
    const chum_character_upgrade_preview *preview,
    char *line, size_t line_size);

/* render_workstation.c */
void draw_workstation_wrapped(
    sr_canvas *canvas, const ki_td_view *view,
    float x, float y, const char *source,
    size_t maximum_characters, int maximum_lines,
    float line_step, uint32_t color);
void draw_character_sheet(ki_td_soft_renderer *renderer,
                                 const ki_td_view *view,
                                 const game_state *game);
void draw_inventory(ki_td_soft_renderer *renderer,
                           const ki_td_view *view,
                           const game_state *game);
void draw_vendor(ki_td_soft_renderer *renderer,
                        const ki_td_view *view,
                        const game_state *game);
void draw_services(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game);
void draw_terminal(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game);

#endif
