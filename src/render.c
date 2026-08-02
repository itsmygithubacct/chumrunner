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
#define WORLD_VIEW_WIDTH 256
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

static const world_palette WORLD_PALETTES[CHUM_DISTRICT_COUNT] = {
    {
        UINT32_C(0x0e161b), UINT32_C(0x17232a),
        UINT32_C(0x38464b), UINT32_C(0x566a6d),
        UINT32_C(0x141d21), UINT32_C(0x0c303e),
        UINT32_C(0x35e8d2), UINT32_C(0xf0a63c)
    },
    {
        UINT32_C(0x0e1520), UINT32_C(0x172232),
        UINT32_C(0x35465c), UINT32_C(0x53687f),
        UINT32_C(0x141c29), UINT32_C(0x0d3252),
        UINT32_C(0x3ec9f5), UINT32_C(0xf2ae44)
    },
    {
        UINT32_C(0x121a17), UINT32_C(0x1c2823),
        UINT32_C(0x40514a), UINT32_C(0x5f736a),
        UINT32_C(0x18231f), UINT32_C(0x123a40),
        UINT32_C(0x54e8a8), UINT32_C(0xe45543)
    },
    {
        UINT32_C(0x16141a), UINT32_C(0x221e26),
        UINT32_C(0x4c4149), UINT32_C(0x685a60),
        UINT32_C(0x201b22), UINT32_C(0x143550),
        UINT32_C(0xcf62f0), UINT32_C(0xdf9448)
    },
    {
        UINT32_C(0x121a12), UINT32_C(0x1c291d),
        UINT32_C(0x3b4a34), UINT32_C(0x57684b),
        UINT32_C(0x19241a), UINT32_C(0x104039),
        UINT32_C(0x93e841), UINT32_C(0xe8a844)
    },
    {
        UINT32_C(0x1a120e), UINT32_C(0x281b14),
        UINT32_C(0x543a2e), UINT32_C(0x745442),
        UINT32_C(0x241610), UINT32_C(0x1e3540),
        UINT32_C(0xff7136), UINT32_C(0xf0a63c)
    },
    {
        UINT32_C(0x14131b), UINT32_C(0x201d29),
        UINT32_C(0x453f50), UINT32_C(0x615a6e),
        UINT32_C(0x1c1a25), UINT32_C(0x17323f),
        UINT32_C(0xbfa2f8), UINT32_C(0xd9993f)
    },
    {
        UINT32_C(0x0d141d), UINT32_C(0x16202c),
        UINT32_C(0x3a4f63), UINT32_C(0x587188),
        UINT32_C(0x15202b), UINT32_C(0x0d3348),
        UINT32_C(0x84e6ff), UINT32_C(0xe2b055)
    }
};

static const native_area_landmark_profile
NATIVE_AREA_LANDMARKS[CHUM_AREA_COUNT] = {
    {96, 69, -1, 0, 0},
    {96, 37, -1, 0, 0},
    {96, 37, -1, 0, 0},
    {96, 37, -1, 0, 0},
    {96, 37, -1, 0, 0},
    {96, 37, -1, 0, 0},
    {96, 37, -1, 0, 0},
    {352, 37, -1, 0, 0},
    {96, 69, 52, 192, 165},
    {96, 37, 53, 224, 133},
    {96, 37, 54, 224, 133},
    {64, 37, 54, 352, 133},
    {96, 37, 55, 416, 133},
    {128, 37, 52, 352, 133},
    {160, 37, 53, 416, 133},
    {192, 37, 54, 352, 133},
    {64, 37, 54, 416, 133},
    {96, 37, 52, 352, 133},
    {128, 37, 53, 416, 133},
    {160, 37, 55, 352, 133},
    {192, 37, 54, 416, 133},
    {64, 37, 53, 352, 133},
    {96, 37, 53, 416, 133},
    {128, 37, 52, 352, 133},
    {160, 37, 54, 416, 133},
    {192, 37, 53, 352, 133},
    {64, 37, 54, 416, 133},
    {96, 37, 54, 352, 133},
    {128, 37, 54, 416, 133},
    {160, 37, 55, 352, 133}
};

static const native_district_landmark_profile
NATIVE_DISTRICT_LANDMARKS[CHUM_DISTRICT_COUNT] = {
    {0, -1, -1, -1, -1, 186, 265},
    {1, 288, 133, 224, 229, 346, 233},
    {2, 96, 101, 352, 229, 154, 169},
    {3, 416, 37, 224, 133, 250, 201},
    {4, 416, 37, 256, 101, 90, 201},
    {5, 352, 37, 224, 133, 442, 201},
    {6, 352, 37, 224, 133, 442, 201},
    {7, 96, 37, 224, 133, 442, 201}
};

static const native_mission_site_profile
NATIVE_MISSION_SITES[CHUM_MISSION_COUNT] = {
    {2, 432, 240, 272, 64, 560, 0},
    {1, 432, 240, 432, 176, 560, 272},
    {2, 528, 240, 304, 128, 560, 0},
    {3, 496, 208, 176, 128, 560, 240},
    {4, 496, 208, 176, 128, 560, 240},
    {5, 496, 208, 176, 128, 560, 240},
    {6, 464, 208, 176, 128, 560, 144},
    {1, 496, 240, 432, 176, 560, 272},
    {3, 464, 208, 528, 64, 560, 240},
    {7, 464, 208, 176, 128, 560, 144},
    {7, 528, 208, 464, 64, 560, 144},
    {7, 464, 208, 176, 128, 560, 144}
};

static const native_mission_site_profile
NATIVE_MERCY_INSTANCE_SITE = {
    10, 336, 160, 272, 64, 496, 208
};

static kilix_asset_cache game_graphics_cache;
static kilix_asset_manifest game_graphics_manifest;
static const kilix_asset_image *game_backdrops[GAME_BACKDROP_COUNT];
static const kilix_asset_image *game_cinematics[CHUM_CINEMATIC_MAX];
static uint8_t *game_cinematic_runtime_pixels[CHUM_CINEMATIC_MAX];
static ki_td_rgba8 game_cinematic_runtime[CHUM_CINEMATIC_MAX];
static const kilix_asset_image *game_characters;
static kilix_asset_atlas game_character_atlas;
static const kilix_asset_image *game_environment;
static kilix_asset_atlas game_environment_atlas;
static const kilix_asset_image *game_enemies;
static kilix_asset_atlas game_enemy_atlas;
static const kilix_asset_image *game_landmarks;
static kilix_asset_atlas game_landmark_atlas;
static const kilix_asset_image *game_mission_sites;
static kilix_asset_atlas game_mission_site_atlas;
static const kilix_asset_image *game_matrix_art;
static kilix_asset_atlas game_matrix_art_atlas;
static const kilix_asset_image *game_portraits;
static kilix_asset_atlas game_portrait_atlas;
static const kilix_asset_image *game_objects;
static kilix_asset_atlas game_object_atlas;
static bool game_graphics_cache_ready;

static const uint32_t CINEMATIC_RUNTIME_PALETTE[] = {
    UINT32_C(0x02070d), UINT32_C(0x07131e),
    UINT32_C(0x0e202c), UINT32_C(0x172629),
    UINT32_C(0x243445), UINT32_C(0x315b69),
    UINT32_C(0x4c6072), UINT32_C(0x71879a),
    UINT32_C(0xa0afb1), UINT32_C(0xe8e6d6),
    UINT32_C(0x13394f), UINT32_C(0x1f6572),
    UINT32_C(0x49bcd3), UINT32_C(0x4fc1bd),
    UINT32_C(0x8ed9d4), UINT32_C(0xb8e4e8),
    UINT32_C(0x5b3a2f), UINT32_C(0x8b6d5d),
    UINT32_C(0xc78c52), UINT32_C(0xd29b4b),
    UINT32_C(0xe0ad53), UINT32_C(0xf2c35b),
    UINT32_C(0x5b1632), UINT32_C(0x9a465d),
    UINT32_C(0xd25c4f), UINT32_C(0xff6075),
    UINT32_C(0x4a386d), UINT32_C(0x8d7fe8),
    UINT32_C(0xb877d6), UINT32_C(0x2f5a45),
    UINT32_C(0x72c9a1), UINT32_C(0x86b85f)
};

static bool controller_prompts(const game_state *game)
{
    return game &&
           game->input_prompt_device == GAME_PROMPT_CONTROLLER;
}

static bool physical_actor_cell(
    const kilix_asset_atlas *atlas, int rows, int row,
    game_player_facing direction, physical_actor_state state,
    ki_td_rgba8 *image)
{
    kilix_asset_region region;
    int column;
    if (image) *image = (ki_td_rgba8){0};
    if (!atlas || !image || rows <= 0 || row < 0 || row >= rows ||
        direction < GAME_PLAYER_DOWN || direction > GAME_PLAYER_UP ||
        state < PHYSICAL_ACTOR_IDLE || state > PHYSICAL_ACTOR_DOWN)
        return false;
    column = (int)direction * PHYSICAL_ACTOR_STATES + (int)state;
    region = kilix_asset_atlas_cell(
        atlas, (uint32_t)column, (uint32_t)row);
    if (!kilix_asset_region_is_valid(&region) ||
        region.width > (uint32_t)INT_MAX ||
        region.height > (uint32_t)INT_MAX)
        return false;
    *image = ki_td_rgba8_make(region.pixels, (int)region.width,
                              (int)region.height);
    image->stride = region.stride;
    return ki_td_rgba8_is_valid(image);
}

static bool actor_cell(
    int row, game_player_facing direction, physical_actor_state state,
    ki_td_rgba8 *image)
{
    return physical_actor_cell(
        &game_character_atlas, PHYSICAL_RUNNER_ROWS,
        row, direction, state, image);
}

static bool hostile_cell(
    int row, game_player_facing direction, physical_actor_state state,
    ki_td_rgba8 *image)
{
    return physical_actor_cell(
        &game_enemy_atlas, PHYSICAL_HOSTILE_ROWS,
        row, direction, state, image);
}

static bool environment_cell(int column, int row, ki_td_rgba8 *image)
{
    kilix_asset_region region;
    if (image) *image = (ki_td_rgba8){0};
    if (!image || column < 0 || column >= 8 ||
        row < 0 || row >= CHUM_DISTRICT_COUNT)
        return false;
    region = kilix_asset_atlas_cell(
        &game_environment_atlas, (uint32_t)column, (uint32_t)row);
    if (!kilix_asset_region_is_valid(&region) ||
        region.width > (uint32_t)INT_MAX ||
        region.height > (uint32_t)INT_MAX)
        return false;
    *image = ki_td_rgba8_make(region.pixels, (int)region.width,
                              (int)region.height);
    image->stride = region.stride;
    return ki_td_rgba8_is_valid(image);
}

static bool landmark_art_cell(int index, ki_td_rgba8 *image)
{
    kilix_asset_region region;
    int column;
    int row;
    if (image) *image = (ki_td_rgba8){0};
    if (!image || index < 0 || index >= LANDMARK_ART_CELL_COUNT)
        return false;
    column = index % LANDMARK_ART_COLUMNS;
    row = index / LANDMARK_ART_COLUMNS;
    region = kilix_asset_atlas_cell(
        &game_landmark_atlas, (uint32_t)column, (uint32_t)row);
    if (!kilix_asset_region_is_valid(&region) ||
        region.width > (uint32_t)INT_MAX ||
        region.height > (uint32_t)INT_MAX)
        return false;
    *image = ki_td_rgba8_make(
        region.pixels, (int)region.width, (int)region.height);
    image->stride = region.stride;
    return ki_td_rgba8_is_valid(image);
}

static bool mission_site_art_cell(int index, ki_td_rgba8 *image)
{
    kilix_asset_region region;
    int column;
    int row;
    if (image) *image = (ki_td_rgba8){0};
    if (!image || index < 0 ||
        index >= MISSION_SITE_ART_CELL_COUNT)
        return false;
    column = index % MISSION_SITE_ART_COLUMNS;
    row = index / MISSION_SITE_ART_COLUMNS;
    region = kilix_asset_atlas_cell(
        &game_mission_site_atlas,
        (uint32_t)column, (uint32_t)row);
    if (!kilix_asset_region_is_valid(&region) ||
        region.width > (uint32_t)INT_MAX ||
        region.height > (uint32_t)INT_MAX)
        return false;
    *image = ki_td_rgba8_make(
        region.pixels, (int)region.width, (int)region.height);
    image->stride = region.stride;
    return ki_td_rgba8_is_valid(image);
}

static bool matrix_art_cell(int column, int row, ki_td_rgba8 *image)
{
    kilix_asset_region region;
    if (image) *image = (ki_td_rgba8){0};
    if (!image || column < 0 || column >= MATRIX_ART_COLUMNS ||
        row < 0 || row >= MATRIX_ART_ROWS)
        return false;
    region = kilix_asset_atlas_cell(
        &game_matrix_art_atlas, (uint32_t)column, (uint32_t)row);
    if (!kilix_asset_region_is_valid(&region) ||
        region.width > (uint32_t)INT_MAX ||
        region.height > (uint32_t)INT_MAX)
        return false;
    *image = ki_td_rgba8_make(
        region.pixels, (int)region.width, (int)region.height);
    image->stride = region.stride;
    return ki_td_rgba8_is_valid(image);
}

static bool portrait_cell(int column, int row, ki_td_rgba8 *image)
{
    kilix_asset_region region;
    if (image) *image = (ki_td_rgba8){0};
    if (!image || column < 0 || column >= PORTRAIT_COLUMNS ||
        row < 0 || row >= PORTRAIT_ROWS)
        return false;
    region = kilix_asset_atlas_cell(
        &game_portrait_atlas, (uint32_t)column, (uint32_t)row);
    if (!kilix_asset_region_is_valid(&region) ||
        region.width > (uint32_t)INT_MAX ||
        region.height > (uint32_t)INT_MAX)
        return false;
    *image = ki_td_rgba8_make(region.pixels, (int)region.width,
                              (int)region.height);
    image->stride = region.stride;
    return ki_td_rgba8_is_valid(image);
}

static bool object_art_cell(int index, ki_td_rgba8 *image)
{
    kilix_asset_region region;
    int column;
    int row;
    if (image) *image = (ki_td_rgba8){0};
    if (!image || index < 0 || index >= OBJECT_ART_CELL_COUNT)
        return false;
    column = index % OBJECT_ART_COLUMNS;
    row = index / OBJECT_ART_COLUMNS;
    region = kilix_asset_atlas_cell(
        &game_object_atlas, (uint32_t)column, (uint32_t)row);
    if (!kilix_asset_region_is_valid(&region) ||
        region.width > (uint32_t)INT_MAX ||
        region.height > (uint32_t)INT_MAX)
        return false;
    *image = ki_td_rgba8_make(
        region.pixels, (int)region.width, (int)region.height);
    image->stride = region.stride;
    return ki_td_rgba8_is_valid(image);
}

static int item_art_index(int item_id)
{
    return item_id >= 0 && item_id < CHUM_ITEM_COUNT ?
        OBJECT_ITEM_START + item_id : -1;
}

static int program_art_index(int program_id)
{
    return program_id >= 0 && program_id < CHUM_PROGRAM_COUNT ?
        OBJECT_PROGRAM_START + program_id : -1;
}

static int equipment_art_index(int equipment_id)
{
    return equipment_id >= 0 && equipment_id < CHUM_EQUIPMENT_COUNT ?
        OBJECT_EQUIPMENT_START + equipment_id : -1;
}

static int spell_art_index(int spell_id)
{
    return spell_id >= 0 && spell_id < CHUM_SPELL_COUNT ?
        OBJECT_SPELL_START + spell_id : -1;
}

static int status_art_index(chum_status status)
{
    return status >= CHUM_STATUS_CLEAR &&
           status <= CHUM_STATUS_SUPPRESSED ?
        OBJECT_STATUS_START + (int)status : -1;
}

static void draw_object_art(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int index, float x, float y, int width, int height, float alpha)
{
    ki_td_rgba8 image;
    if (!renderer || !view || width <= 0 || height <= 0 ||
        !object_art_cell(index, &image))
        return;
    ki_td_soft_rgba_resized(
        renderer, view, x, y, &image, width, height, alpha);
}

static int cinematic_runtime_channel(int value)
{
    if (value < 0) return 0;
    if (value > 255) return 255;
    return value;
}

static uint32_t cinematic_runtime_color(
    uint8_t red, uint8_t green, uint8_t blue)
{
    uint32_t best_color = CINEMATIC_RUNTIME_PALETTE[0];
    uint32_t best_distance = UINT32_MAX;
    size_t index;
    for (index = 0u;
         index < sizeof CINEMATIC_RUNTIME_PALETTE /
                     sizeof CINEMATIC_RUNTIME_PALETTE[0];
         ++index) {
        uint32_t color = CINEMATIC_RUNTIME_PALETTE[index];
        int palette_red = (int)((color >> 16) & UINT32_C(0xff));
        int palette_green = (int)((color >> 8) & UINT32_C(0xff));
        int palette_blue = (int)(color & UINT32_C(0xff));
        int red_delta = (int)red - palette_red;
        int green_delta = (int)green - palette_green;
        int blue_delta = (int)blue - palette_blue;
        uint32_t distance = (uint32_t)(
            red_delta * red_delta +
            green_delta * green_delta +
            blue_delta * blue_delta);
        if (distance < best_distance) {
            best_color = color;
            best_distance = distance;
        }
    }
    return best_color;
}

static bool build_cinematic_runtime_image(
    int index, const kilix_asset_image *source)
{
    static const int ordered_dither[4][4] = {
        {-7, 1, -5, 3},
        {5, -3, 7, -1},
        {-4, 4, -6, 2},
        {8, 0, 6, -2}
    };
    const size_t pixel_count =
        (size_t)CINEMATIC_RUNTIME_WIDTH *
        (size_t)CINEMATIC_RUNTIME_HEIGHT;
    uint8_t *pixels;
    int y;
    if (index < 0 || index >= CHUM_CINEMATIC_MAX ||
        !kilix_asset_image_is_valid(source) ||
        source->width != 1280u || source->height != 720u)
        return false;
    pixels = malloc(pixel_count * 4u);
    if (!pixels) return false;
    for (y = 0; y < CINEMATIC_RUNTIME_HEIGHT; ++y) {
        int x;
        for (x = 0; x < CINEMATIC_RUNTIME_WIDTH; ++x) {
            unsigned int red_sum = 0u;
            unsigned int green_sum = 0u;
            unsigned int blue_sum = 0u;
            int sample_y;
            uint32_t color;
            size_t output_offset;
            int adjustment;
            for (sample_y = 1; sample_y <= 2; ++sample_y) {
                int sample_x;
                const uint8_t *row =
                    source->pixels +
                    (size_t)(y * 4 + sample_y) * source->stride;
                for (sample_x = 1; sample_x <= 2; ++sample_x) {
                    const uint8_t *pixel =
                        row + (size_t)(x * 4 + sample_x) * 4u;
                    red_sum += pixel[0];
                    green_sum += pixel[1];
                    blue_sum += pixel[2];
                }
            }
            adjustment = ordered_dither[y & 3][x & 3] * 2;
            color = cinematic_runtime_color(
                (uint8_t)cinematic_runtime_channel(
                    (int)(red_sum / 4u) + adjustment),
                (uint8_t)cinematic_runtime_channel(
                    (int)(green_sum / 4u) + adjustment),
                (uint8_t)cinematic_runtime_channel(
                    (int)(blue_sum / 4u) + adjustment));
            output_offset =
                ((size_t)y * (size_t)CINEMATIC_RUNTIME_WIDTH +
                 (size_t)x) * 4u;
            pixels[output_offset] =
                (uint8_t)((color >> 16) & UINT32_C(0xff));
            pixels[output_offset + 1u] =
                (uint8_t)((color >> 8) & UINT32_C(0xff));
            pixels[output_offset + 2u] =
                (uint8_t)(color & UINT32_C(0xff));
            pixels[output_offset + 3u] = 255u;
        }
    }
    game_cinematic_runtime_pixels[index] = pixels;
    game_cinematic_runtime[index] = ki_td_rgba8_make(
        pixels, CINEMATIC_RUNTIME_WIDTH, CINEMATIC_RUNTIME_HEIGHT);
    return ki_td_rgba8_is_valid(&game_cinematic_runtime[index]);
}

bool game_graphics_init(void)
{
    static const char *const ids[GAME_BACKDROP_COUNT] = {
        "null-market",
        "azure-transit",
        "kestrel-lab",
        "hostile-matrix"
    };
    kilix_asset_locator locator;
    kilix_asset_limits limits;
    char path[512];
    const kilix_asset_manifest_atlas *characters;
    const kilix_asset_manifest_atlas *environment;
    const kilix_asset_manifest_atlas *enemies;
    const kilix_asset_manifest_atlas *landmarks;
    const kilix_asset_manifest_atlas *mission_sites;
    const kilix_asset_manifest_atlas *matrix_art;
    const kilix_asset_manifest_atlas *portraits;
    const kilix_asset_manifest_atlas *objects;
    int index;

    game_graphics_shutdown();
    kilix_asset_locator_init(&locator);
    locator.environment_variable = "CHUMRUNNER_ASSET_ROOT";
    locator.source_root = ".";
    kilix_asset_limits_init(&limits);
    limits.max_file_bytes = 8u * 1024u * 1024u;
    limits.max_image_bytes = 16u * 1024u * 1024u;
    limits.max_dimension = 2048u;
    if (!kilix_asset_cache_init(
            &game_graphics_cache,
            (size_t)GAME_BACKDROP_COUNT + CHUM_CINEMATIC_MAX + 8u,
            GAME_GRAPHICS_CACHE_BYTES))
        return false;
    game_graphics_cache_ready = true;
    if (kilix_asset_resolve(&locator, "assets/graphics/manifest.json",
                            path, sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_manifest_load_json(&game_graphics_manifest, path,
                                       1024u * 1024u) != KILIX_ASSET_OK ||
        !game_graphics_manifest.game ||
        strcmp(game_graphics_manifest.game, "chumrunner") != 0) {
        game_graphics_shutdown();
        return false;
    }
    enemies = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "hostiles-native");
    if (!enemies ||
        enemies->columns != (uint32_t)PHYSICAL_ACTOR_COLUMNS ||
        enemies->rows != (uint32_t)PHYSICAL_HOSTILE_ROWS ||
        enemies->width !=
            (uint32_t)PHYSICAL_ACTOR_COLUMNS *
                PHYSICAL_ACTOR_CELL_WIDTH ||
        enemies->height !=
            (uint32_t)PHYSICAL_HOSTILE_ROWS *
                PHYSICAL_ACTOR_CELL_HEIGHT ||
        enemies->cell_width != PHYSICAL_ACTOR_CELL_WIDTH ||
        enemies->cell_height != PHYSICAL_ACTOR_CELL_HEIGHT ||
        kilix_asset_resolve(&locator, enemies->path, path,
                            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(&game_graphics_cache, path, &limits,
                                   &game_enemies) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(&game_enemy_atlas,
                                     game_enemies,
                                     (uint32_t)PHYSICAL_ACTOR_COLUMNS,
                                     (uint32_t)PHYSICAL_HOSTILE_ROWS)) {
        game_graphics_shutdown();
        return false;
    }
    for (index = 0; index < GAME_BACKDROP_COUNT; ++index) {
        const kilix_asset_manifest_bitmap *bitmap =
            kilix_asset_manifest_find_bitmap(&game_graphics_manifest,
                                             ids[index]);
        if (!bitmap || bitmap->width != 320u || bitmap->height != 180u ||
            kilix_asset_resolve(&locator, bitmap->path, path,
                                sizeof path) != KILIX_ASSET_OK ||
            kilix_asset_cache_load_png(&game_graphics_cache, path, &limits,
                                       &game_backdrops[index]) !=
                KILIX_ASSET_OK) {
            game_graphics_shutdown();
            return false;
        }
    }
    environment = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "district-native");
    if (!environment || environment->columns != 8u ||
        environment->rows != CHUM_DISTRICT_COUNT ||
        environment->width != 256u ||
        environment->height !=
            (uint32_t)(CHUM_DISTRICT_COUNT * WORLD_TILE_SIZE) ||
        environment->cell_width != WORLD_TILE_SIZE ||
        environment->cell_height != WORLD_TILE_SIZE ||
        kilix_asset_resolve(&locator, environment->path, path,
                            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(
            &game_graphics_cache, path, &limits,
            &game_environment) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(
            &game_environment_atlas, game_environment, 8u,
            CHUM_DISTRICT_COUNT)) {
        game_graphics_shutdown();
        return false;
    }
    landmarks = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "landmarks-native");
    if (!landmarks ||
        landmarks->columns != (uint32_t)LANDMARK_ART_COLUMNS ||
        landmarks->rows != (uint32_t)LANDMARK_ART_ROWS ||
        landmarks->width !=
            (uint32_t)LANDMARK_ART_COLUMNS *
                LANDMARK_ART_CELL_WIDTH ||
        landmarks->height !=
            (uint32_t)LANDMARK_ART_ROWS *
                LANDMARK_ART_CELL_HEIGHT ||
        landmarks->cell_width != LANDMARK_ART_CELL_WIDTH ||
        landmarks->cell_height != LANDMARK_ART_CELL_HEIGHT ||
        kilix_asset_resolve(
            &locator, landmarks->path, path,
            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(
            &game_graphics_cache, path, &limits,
            &game_landmarks) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(
            &game_landmark_atlas, game_landmarks,
            (uint32_t)LANDMARK_ART_COLUMNS,
            (uint32_t)LANDMARK_ART_ROWS)) {
        game_graphics_shutdown();
        return false;
    }
    mission_sites = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "mission-sites-native");
    if (!mission_sites ||
        mission_sites->columns !=
            (uint32_t)MISSION_SITE_ART_COLUMNS ||
        mission_sites->rows !=
            (uint32_t)MISSION_SITE_ART_ROWS ||
        mission_sites->width !=
            (uint32_t)MISSION_SITE_ART_COLUMNS *
                MISSION_SITE_ART_CELL_WIDTH ||
        mission_sites->height !=
            (uint32_t)MISSION_SITE_ART_ROWS *
                MISSION_SITE_ART_CELL_HEIGHT ||
        mission_sites->cell_width !=
            MISSION_SITE_ART_CELL_WIDTH ||
        mission_sites->cell_height !=
            MISSION_SITE_ART_CELL_HEIGHT ||
        kilix_asset_resolve(
            &locator, mission_sites->path, path,
            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(
            &game_graphics_cache, path, &limits,
            &game_mission_sites) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(
            &game_mission_site_atlas, game_mission_sites,
            (uint32_t)MISSION_SITE_ART_COLUMNS,
            (uint32_t)MISSION_SITE_ART_ROWS)) {
        game_graphics_shutdown();
        return false;
    }
    matrix_art = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "matrix-native");
    if (!matrix_art ||
        matrix_art->columns != (uint32_t)MATRIX_ART_COLUMNS ||
        matrix_art->rows != (uint32_t)MATRIX_ART_ROWS ||
        matrix_art->width !=
            (uint32_t)MATRIX_ART_COLUMNS * MATRIX_ART_CELL_WIDTH ||
        matrix_art->height !=
            (uint32_t)MATRIX_ART_ROWS * MATRIX_ART_CELL_HEIGHT ||
        matrix_art->cell_width != MATRIX_ART_CELL_WIDTH ||
        matrix_art->cell_height != MATRIX_ART_CELL_HEIGHT ||
        kilix_asset_resolve(
            &locator, matrix_art->path, path,
            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(
            &game_graphics_cache, path, &limits,
            &game_matrix_art) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(
            &game_matrix_art_atlas, game_matrix_art,
            (uint32_t)MATRIX_ART_COLUMNS,
            (uint32_t)MATRIX_ART_ROWS)) {
        game_graphics_shutdown();
        return false;
    }
    characters = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "actors-native");
    if (!characters ||
        characters->columns != (uint32_t)PHYSICAL_ACTOR_COLUMNS ||
        characters->rows != (uint32_t)PHYSICAL_RUNNER_ROWS ||
        characters->width !=
            (uint32_t)PHYSICAL_ACTOR_COLUMNS *
                PHYSICAL_ACTOR_CELL_WIDTH ||
        characters->height !=
            (uint32_t)PHYSICAL_RUNNER_ROWS *
                PHYSICAL_ACTOR_CELL_HEIGHT ||
        characters->cell_width != PHYSICAL_ACTOR_CELL_WIDTH ||
        characters->cell_height != PHYSICAL_ACTOR_CELL_HEIGHT ||
        kilix_asset_resolve(&locator, characters->path, path,
                            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(&game_graphics_cache, path, &limits,
                                   &game_characters) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(&game_character_atlas,
                                     game_characters,
                                     (uint32_t)PHYSICAL_ACTOR_COLUMNS,
                                     (uint32_t)PHYSICAL_RUNNER_ROWS)) {
        game_graphics_shutdown();
        return false;
    }
    portraits = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "portraits-native");
    if (!portraits ||
        portraits->columns != (uint32_t)PORTRAIT_COLUMNS ||
        portraits->rows != (uint32_t)PORTRAIT_ROWS ||
        portraits->width !=
            (uint32_t)PORTRAIT_COLUMNS * PORTRAIT_CELL_WIDTH ||
        portraits->height !=
            (uint32_t)PORTRAIT_ROWS * PORTRAIT_CELL_HEIGHT ||
        portraits->cell_width != PORTRAIT_CELL_WIDTH ||
        portraits->cell_height != PORTRAIT_CELL_HEIGHT ||
        kilix_asset_resolve(&locator, portraits->path, path,
                            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(&game_graphics_cache, path, &limits,
                                   &game_portraits) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(
            &game_portrait_atlas, game_portraits,
            (uint32_t)PORTRAIT_COLUMNS,
            (uint32_t)PORTRAIT_ROWS)) {
        game_graphics_shutdown();
        return false;
    }
    objects = kilix_asset_manifest_find_atlas(
        &game_graphics_manifest, "objects-native");
    if (!objects ||
        objects->columns != (uint32_t)OBJECT_ART_COLUMNS ||
        objects->rows != (uint32_t)OBJECT_ART_ROWS ||
        objects->width !=
            (uint32_t)OBJECT_ART_COLUMNS * OBJECT_ART_CELL_WIDTH ||
        objects->height !=
            (uint32_t)OBJECT_ART_ROWS * OBJECT_ART_CELL_HEIGHT ||
        objects->cell_width != OBJECT_ART_CELL_WIDTH ||
        objects->cell_height != OBJECT_ART_CELL_HEIGHT ||
        kilix_asset_resolve(&locator, objects->path, path,
                            sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(&game_graphics_cache, path, &limits,
                                   &game_objects) != KILIX_ASSET_OK ||
        !kilix_asset_atlas_init_grid(
            &game_object_atlas, game_objects,
            (uint32_t)OBJECT_ART_COLUMNS,
            (uint32_t)OBJECT_ART_ROWS)) {
        game_graphics_shutdown();
        return false;
    }
    limits.max_file_bytes = 16u * 1024u * 1024u;
    limits.max_image_bytes = 8u * 1024u * 1024u;
    for (index = 0; index < game_content_cinematic_count() &&
                    index < CHUM_CINEMATIC_MAX; ++index) {
        const chum_cinematic *cinematic = game_content_cinematic(index);
        const kilix_asset_image *image = NULL;
        if (!cinematic ||
            kilix_asset_resolve(&locator, cinematic->image, path,
                                sizeof path) != KILIX_ASSET_OK ||
            kilix_asset_cache_load_png(&game_graphics_cache, path, &limits,
                                       &image) != KILIX_ASSET_OK ||
            !image || image->width != 1280u || image->height != 720u)
            continue;
        game_cinematics[index] = image;
        if (!build_cinematic_runtime_image(index, image)) {
            game_graphics_shutdown();
            return false;
        }
    }
    return true;
}

void game_graphics_shutdown(void)
{
    int index;
    for (index = 0; index < CHUM_CINEMATIC_MAX; ++index) {
        free(game_cinematic_runtime_pixels[index]);
        game_cinematic_runtime_pixels[index] = NULL;
        game_cinematic_runtime[index] = (ki_td_rgba8){0};
    }
    game_characters = NULL;
    (void)memset(&game_character_atlas, 0, sizeof game_character_atlas);
    game_environment = NULL;
    (void)memset(&game_environment_atlas, 0,
                 sizeof game_environment_atlas);
    game_enemies = NULL;
    (void)memset(&game_enemy_atlas, 0, sizeof game_enemy_atlas);
    game_landmarks = NULL;
    (void)memset(
        &game_landmark_atlas, 0, sizeof game_landmark_atlas);
    game_mission_sites = NULL;
    (void)memset(
        &game_mission_site_atlas, 0,
        sizeof game_mission_site_atlas);
    game_matrix_art = NULL;
    (void)memset(
        &game_matrix_art_atlas, 0, sizeof game_matrix_art_atlas);
    game_portraits = NULL;
    (void)memset(&game_portrait_atlas, 0, sizeof game_portrait_atlas);
    game_objects = NULL;
    (void)memset(&game_object_atlas, 0, sizeof game_object_atlas);
    (void)memset(game_backdrops, 0, sizeof game_backdrops);
    (void)memset(game_cinematics, 0, sizeof game_cinematics);
    kilix_asset_manifest_clear(&game_graphics_manifest);
    if (game_graphics_cache_ready)
        kilix_asset_cache_clear(&game_graphics_cache);
    (void)memset(&game_graphics_cache, 0, sizeof game_graphics_cache);
    game_graphics_cache_ready = false;
}

static void draw_backdrop(ki_td_soft_renderer *renderer,
                          const ki_td_view *view, const game_state *game)
{
    const kilix_asset_image *backdrop;
    const ki_td_rgba8 *runtime = NULL;
    const chum_area *area;
    ki_td_rgba8 image;
    int district_id;
    if (!renderer || !view || !game) return;
    area = game_content_area(game->area_id);
    district_id = area ? area->district_id : -1;
    if (game->mode == GAME_MODE_MATRIX)
        backdrop = game_backdrops[3];
    else if (district_id >= 0 && district_id < 3)
        backdrop = game_backdrops[district_id];
    else if (district_id == 3) {
        backdrop = game_cinematics[4];
        runtime = &game_cinematic_runtime[4];
    } else if (district_id == 4) {
        backdrop = game_cinematics[5];
        runtime = &game_cinematic_runtime[5];
    } else if (district_id == 5) {
        backdrop = game_cinematics[6];
        runtime = &game_cinematic_runtime[6];
    } else if (district_id == 6) {
        backdrop = game_cinematics[7];
        runtime = &game_cinematic_runtime[7];
    } else
        backdrop = NULL;
    if (ki_td_rgba8_is_valid(runtime))
        image = *runtime;
    else {
        if (!kilix_asset_image_is_valid(backdrop) ||
            backdrop->width > (uint32_t)INT_MAX ||
            backdrop->height > (uint32_t)INT_MAX)
            return;
        image = ki_td_rgba8_make(
            backdrop->pixels, (int)backdrop->width,
            (int)backdrop->height);
        image.stride = backdrop->stride;
    }
    ki_td_soft_rgba_resized(renderer, view, 12.0f, 30.0f, &image,
                            296, 166, 1.0f);
}

static uint32_t tile_color(char tile)
{
    switch (tile) {
    case '#': return GAME_PROFILE.wall;
    case '~': return GAME_PROFILE.hazard;
    case 'N':
    case 'J':
    case 'T':
    case 'S':
    case 'V':
    case 'E': return GAME_PROFILE.accent;
    case 'D': return UINT32_C(0xa66cff);
    case 'c': return UINT32_C(0x275c69);
    case 'I':
    case '<':
    case '>': return GAME_PROFILE.player;
    default: return GAME_PROFILE.ground;
    }
}

static int title_scale(const ki_td_view *view)
{
    return view->scale >= 2.0f ? 2 : 1;
}

static bool contract_opportunity_at(
    const game_state *game, const chum_area *area, int x, int y)
{
    size_t index;
    if (!game || !area ||
        game->story_contract.state == CHUM_CONTRACT_ACTIVE ||
        game->generated_contract.state != CHUM_CONTRACT_ACTIVE ||
        area->district_id != game->generated_contract.target_area)
        return false;
    for (index = 0u; index < area->action_count; ++index) {
        const chum_area_action *action = &area->actions[index];
        if (action->contract_opportunity &&
            action->x == x && action->y == y)
            return true;
    }
    return false;
}

static void localized_text_at(
    sr_canvas *canvas, const ki_td_view *view,
    float x, float y, const char *localized,
    uint32_t color, int scale)
{
    int screen_x = ki_td_screen_x(view, x);
    int screen_y = ki_td_screen_y(view, y);
    game_l10n_note_draw(
        localized, screen_x, screen_y, canvas ? canvas->w : 0,
        canvas ? canvas->h : 0, scale);
    sr_text_shadow(canvas, (float)screen_x, (float)screen_y,
                   localized, color, 1.0f, scale);
}

static void text_at(sr_canvas *canvas, const ki_td_view *view,
                    float x, float y, const char *text,
                    uint32_t color, int scale)
{
    localized_text_at(
        canvas, view, x, y, game_l10n_source(text), color, scale);
}

static void revealed_lines(
    const game_state *game, const char *const *source, size_t count,
    char output[CHUM_CINEMATIC_CAPTION_LINES][256],
    const char *visible_lines[CHUM_CINEMATIC_CAPTION_LINES])
{
    size_t total = 0u;
    size_t visible;
    size_t index;

    if (!game || !source || !output || !visible_lines ||
        count > CHUM_CINEMATIC_CAPTION_LINES)
        return;
    for (index = 0u; index < count; ++index) {
        const char *localized = game_l10n_source(source[index]);
        total += strlen(localized);
        if (index + 1u < count) total++;
    }
    visible = game_accessibility_visible_characters(game, total);
    for (index = 0u; index < count; ++index) {
        const char *localized = game_l10n_source(source[index]);
        size_t length = strlen(localized);
        size_t copy = visible < length ? visible : length;
        if (copy >= 256u) copy = 255u;
        (void)memcpy(output[index], localized, copy);
        output[index][copy] = '\0';
        visible_lines[index] = output[index];
        if (visible >= length)
            visible -= length;
        else
            visible = 0u;
        if (index + 1u < count && visible > 0u) visible--;
    }
}

static kilix_ui_style game_ui_style(uint32_t panel, uint32_t border)
{
    kilix_ui_style style;
    kilix_ui_style_init(&style);
    style.panel_color = panel;
    style.border_color = border;
    style.text_color = GAME_PROFILE.text;
    style.muted_color = GAME_PROFILE.wall;
    style.accent_color = GAME_PROFILE.accent;
    style.meter_color = GAME_PROFILE.player;
    style.panel_alpha = 0.98f;
    return style;
}

static bool sprite_anchor(const ki_td_rgba8 *image, float *anchor_x,
                          float *anchor_y)
{
    uint64_t head_x_total = 0u;
    uint64_t head_pixels = 0u;
    int top;
    int bottom;
    int y;
    if (!ki_td_rgba8_is_valid(image) || !anchor_x || !anchor_y)
        return false;
    top = image->height;
    bottom = -1;
    for (y = 0; y < image->height; ++y) {
        const uint8_t *row =
            image->pixels + (size_t)y * image->stride;
        int x;
        for (x = 0; x < image->width; ++x) {
            if (row[(size_t)x * 4u + 3u] < UINT8_C(8)) continue;
            if (y < top) top = y;
            if (y > bottom) bottom = y;
        }
    }
    if (bottom < top) return false;
    {
        int head_bottom = top + (bottom - top + 1) * 2 / 5;
        for (y = top; y <= head_bottom; ++y) {
            const uint8_t *row =
                image->pixels + (size_t)y * image->stride;
            int x;
            for (x = 0; x < image->width; ++x) {
                if (row[(size_t)x * 4u + 3u] < UINT8_C(8)) continue;
                head_x_total += (uint64_t)(unsigned int)x;
                ++head_pixels;
            }
        }
    }
    *anchor_x = head_pixels > 0u ?
        (float)((double)head_x_total / (double)head_pixels) :
        (float)image->width * 0.5f;
    *anchor_y = (float)bottom;
    return true;
}

static bool draw_foot_anchored(ki_td_soft_renderer *renderer,
                               const ki_td_view *view,
                               const ki_td_rgba8 *image,
                               float foot_x, float foot_y,
                               int width, int height, float alpha)
{
    float anchor_x;
    float anchor_y;
    if (!sprite_anchor(image, &anchor_x, &anchor_y)) return false;
    ki_td_soft_rgba_resized(
        renderer, view,
        foot_x - anchor_x * (float)width / (float)image->width,
        foot_y - anchor_y * (float)height / (float)image->height,
        image, width, height, alpha);
    return true;
}

static float world_cell_center(int cell)
{
    return (float)(cell * WORLD_TILE_SIZE) +
           (float)WORLD_TILE_SIZE * 0.5f;
}

static float encounter_position_pixel(int position)
{
    return (float)position * (float)WORLD_TILE_SIZE /
           (float)CHUM_WORLD_POSITION_SCALE;
}

static float crew_encounter_center_x(
    const game_state *game, int crew_index)
{
    return encounter_position_pixel(
        game_crew_encounter_position_x(game, crew_index));
}

static float crew_encounter_center_y(
    const game_state *game, int crew_index)
{
    return encounter_position_pixel(
        game_crew_encounter_position_y(game, crew_index));
}

static float crew_encounter_foot_y(
    const game_state *game, int crew_index)
{
    return encounter_position_pixel(
        game_crew_encounter_position_y(game, crew_index) +
        CHUM_WORLD_ACTOR_FOOT_OFFSET_Y);
}

static float enemy_encounter_center_x(
    const game_state *game, int enemy_index)
{
    return encounter_position_pixel(
        game_enemy_encounter_position_x(game, enemy_index));
}

static float enemy_encounter_center_y(
    const game_state *game, int enemy_index)
{
    return encounter_position_pixel(
        game_enemy_encounter_position_y(game, enemy_index));
}

static float enemy_encounter_foot_y(
    const game_state *game, int enemy_index)
{
    return encounter_position_pixel(
        game_enemy_encounter_position_y(game, enemy_index) +
        CHUM_WORLD_ACTOR_FOOT_OFFSET_Y);
}

static float matrix_node_center_x(int column)
{
    return 24.0f + (float)column * 33.0f;
}

static float matrix_node_center_y(int row)
{
    return 52.0f + (float)row * 19.0f;
}

static void matrix_fill_quad(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float x0, float y0, float x1, float y1,
    float x2, float y2, float x3, float y3,
    uint32_t color, float alpha)
{
    sr_canvas *canvas;
    float xs[4];
    float ys[4];
    if (!renderer || !view) return;
    canvas = ki_td_soft_canvas(renderer);
    if (!canvas) return;
    xs[0] = (float)ki_td_screen_x(view, x0);
    xs[1] = (float)ki_td_screen_x(view, x1);
    xs[2] = (float)ki_td_screen_x(view, x2);
    xs[3] = (float)ki_td_screen_x(view, x3);
    ys[0] = (float)ki_td_screen_y(view, y0);
    ys[1] = (float)ki_td_screen_y(view, y1);
    ys[2] = (float)ki_td_screen_y(view, y2);
    ys[3] = (float)ki_td_screen_y(view, y3);
    sr_fill_convex(canvas, xs, ys, 4u, color, alpha);
}

static void standard_attack_recoil_offset(const game_state *game, int actor,
                                          float *offset_x, float *offset_y)
{
    float direction_x;
    float direction_y;
    float length;
    float strength;
    int elapsed;
    int target_index;
    bool melee;
    *offset_x = 0.0f;
    *offset_y = 0.0f;
    if (game->cinematic_reduced_motion ||
        game->standard_attack_ticks <= 0 ||
        game->standard_attack_actor != actor ||
        actor < 0 || actor >= CHUM_CREW_COUNT)
        return;
    melee = game_standard_attack_melee_target(game, &target_index);
    if (!melee) {
        target_index = game->standard_attack_target;
        if (target_index < 0 || target_index >= game->enemy_count)
            return;
    }
    elapsed = CHUM_STANDARD_ATTACK_TICKS - game->standard_attack_ticks;
    if (melee && elapsed < 3)
        strength = (float)(elapsed + 1) * 0.9f;
    else if (melee && elapsed < 7)
        strength = 3.6f;
    else if (melee && elapsed < 10)
        strength = (float)(10 - elapsed) * 0.9f;
    else if (melee)
        return;
    else if (elapsed < 2)
        strength = 2.2f;
    else if (elapsed < 4)
        strength = 1.2f;
    else if (elapsed == 4)
        strength = 0.5f;
    else if (elapsed == 5)
        strength = -0.35f;
    else
        return;
    direction_x =
        enemy_encounter_center_x(game, target_index) -
        crew_encounter_center_x(game, actor);
    direction_y =
        enemy_encounter_center_y(game, target_index) -
        crew_encounter_center_y(game, actor);
    length = sqrtf(direction_x * direction_x +
                   direction_y * direction_y);
    if (length < 0.001f) return;
    *offset_x = direction_x / length * strength * (melee ? 1.0f : -1.0f);
    *offset_y = direction_y / length * strength * (melee ? 1.0f : -1.0f);
}

static physical_actor_state physical_walk_state(
    const game_state *game, bool moving)
{
    if (!game || !moving || game->cinematic_reduced_motion)
        return PHYSICAL_ACTOR_IDLE;
    return ((game->walk_phase / UINT32_C(3)) & UINT32_C(1)) != 0u ?
        PHYSICAL_ACTOR_WALK_B : PHYSICAL_ACTOR_WALK_A;
}

static game_player_facing physical_direction_from_delta(
    float delta_x, float delta_y, game_player_facing fallback)
{
    if (fabsf(delta_x) > fabsf(delta_y))
        return delta_x < 0.0f ?
            GAME_PLAYER_LEFT : GAME_PLAYER_RIGHT;
    if (fabsf(delta_y) > 0.001f)
        return delta_y < 0.0f ?
            GAME_PLAYER_UP : GAME_PLAYER_DOWN;
    return fallback;
}

static const world_palette *palette_for_area(const chum_area *area)
{
    int district = area ? area->district_id : 0;
    if (district < 0 || district >= CHUM_DISTRICT_COUNT) district = 0;
    return &WORLD_PALETTES[district];
}

static char visual_world_tile(const chum_area *area, int x, int y)
{
    if (!area || x < 0 || x >= GAME_WORLD_COLUMNS ||
        y < 0 || y >= GAME_WORLD_ROWS)
        return '#';
    return area->world[y][x];
}

static bool visual_wall_at(const chum_area *area, int x, int y)
{
    char tile = visual_world_tile(area, x, y);
    return tile == '#' || tile == 'D';
}

static uint32_t world_visual_noise(int x, int y, int district)
{
    uint32_t value =
        (uint32_t)(unsigned int)x * UINT32_C(0x9e3779b1) ^
        (uint32_t)(unsigned int)y * UINT32_C(0x85ebca77) ^
        (uint32_t)(unsigned int)district * UINT32_C(0xc2b2ae3d);
    value ^= value >> 16;
    value *= UINT32_C(0x7feb352d);
    value ^= value >> 15;
    return value;
}

static uint32_t text_visual_seed(const char *text)
{
    uint32_t value = UINT32_C(2166136261);
    if (!text) return value;
    while (*text) {
        value ^= (uint32_t)(unsigned char)*text++;
        value *= UINT32_C(16777619);
    }
    return value;
}

static int area_actor_identity(
    const game_state *game, const chum_area *area, int x, int y)
{
    size_t index;
    if (!area) return 0;
    for (index = 0u; index < area->action_count; ++index) {
        const chum_area_action *action = &area->actions[index];
        if (action->x != x || action->y != y) continue;
        if (action->effect == CHUM_AREA_EFFECT_DIALOGUE && game &&
            action->target_id == game->mission_stage)
            return 64 + action->target_id;
        if (action->effect == CHUM_AREA_EFFECT_CONTACT)
            return area->host_contact_id >= 0 ?
                   area->host_contact_id : (int)index;
    }
    if (area->host_contact_id >= 0) return area->host_contact_id;
    return (int)(text_visual_seed(area->id) & UINT32_C(63));
}

static void draw_contact_actor(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, float cx, float cy, int identity)
{
    static const uint32_t skin_tones[] = {
        UINT32_C(0xe2b18c), UINT32_C(0xb98368),
        UINT32_C(0x8c5d4c), UINT32_C(0x68463f),
        UINT32_C(0xd09a72)
    };
    uint32_t seed =
        world_visual_noise(identity + 11, identity * 3 + 5,
                           identity & 7);
    uint32_t skin =
        skin_tones[seed %
                   (sizeof skin_tones / sizeof skin_tones[0])];
    uint32_t coat =
        (seed & UINT32_C(1)) != 0u ?
        palette->accent : palette->warm;
    int hair = (int)((seed >> 3) % UINT32_C(6));
    int gear = (int)((seed >> 7) % UINT32_C(7));
    float foot = cy + 14.0f;

    if (identity == 0) {
        ki_td_rgba8 mara;
        ki_td_soft_fill_ellipse(
            renderer, view, cx, foot, 8.0f, 2.5f,
            UINT32_C(0x030609), 0.62f);
        if (actor_cell(
                CHUM_RECRUITABLE_RUNNER_COUNT,
                GAME_PLAYER_DOWN, PHYSICAL_ACTOR_IDLE, &mara) &&
            draw_foot_anchored(
                renderer, view, &mara, cx, foot,
                WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT, 1.0f))
            return;
    }

    ki_td_soft_fill_ellipse(
        renderer, view, cx, foot, 8.0f, 2.5f,
        UINT32_C(0x030609), 0.62f);
    ki_td_soft_fill_rect(
        renderer, view, cx - 5.0f, cy - 7.0f,
        10.0f, 15.0f, coat, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, cx - 6.0f, cy - 4.0f,
        2.0f, 9.0f, palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, cx + 4.0f, cy - 4.0f,
        2.0f, 9.0f, palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, cx - 4.5f, cy + 8.0f,
        3.0f, 6.0f, palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, cx + 1.5f, cy + 8.0f,
        3.0f, 6.0f, palette->wall_shadow, 1.0f);
    ki_td_soft_fill_circle(
        renderer, view, cx, cy - 11.0f, 5.0f, skin, 1.0f);

    if (hair == 0) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 16.0f,
            10.0f, 3.0f, palette->wall_shadow, 1.0f);
    } else if (hair == 1) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 6.0f, cy - 16.0f,
            5.0f, 8.0f, palette->wall_shadow, 1.0f);
    } else if (hair == 2) {
        ki_td_soft_line(
            renderer, view, cx - 6.0f, cy - 15.0f,
            cx + 5.0f, cy - 13.0f, 3.0f,
            palette->wall_shadow, 1.0f);
    } else if (hair == 3) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 6.0f, cy - 17.0f,
            12.0f, 3.0f, palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.0f, cy - 19.0f,
            6.0f, 3.0f, palette->wall_shadow, 1.0f);
    } else if (hair == 4) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 16.0f,
            3.0f, 10.0f, palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx + 2.0f, cy - 16.0f,
            3.0f, 10.0f, palette->wall_shadow, 1.0f);
    } else {
        ki_td_soft_line(
            renderer, view, cx, cy - 18.0f,
            cx + 5.0f, cy - 14.0f, 3.0f,
            palette->wall_shadow, 1.0f);
    }

    if (gear == 0) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 12.0f,
            10.0f, 2.0f, palette->accent, 1.0f);
    } else if (gear == 1) {
        ki_td_soft_line(
            renderer, view, cx + 4.0f, cy - 8.0f,
            cx + 10.0f, cy + 6.0f, 2.0f,
            palette->warm, 1.0f);
    } else if (gear == 2) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 8.0f, cy - 5.0f,
            4.0f, 10.0f, palette->wall_light, 1.0f);
    } else if (gear == 3) {
        ki_td_soft_line(
            renderer, view, cx - 5.0f, cy - 6.0f,
            cx + 5.0f, cy + 5.0f, 2.0f,
            palette->wall_light, 1.0f);
    } else if (gear == 4) {
        ki_td_soft_fill_rect(
            renderer, view, cx + 5.0f, cy - 4.0f,
            5.0f, 8.0f, palette->wall_light, 1.0f);
    } else if (gear == 5) {
        ki_td_soft_line(
            renderer, view, cx - 7.0f, cy - 4.0f,
            cx - 10.0f, cy + 7.0f, 2.0f,
            palette->accent, 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, cx - 7.0f, cy - 8.0f,
            14.0f, 3.0f, palette->wall_light, 1.0f);
    }
}

static bool null_market_visual_area(const chum_area *area)
{
    return area && area->id &&
           strcmp(area->id, "null-market") == 0;
}

static int district_environment_column(
    const chum_area *area, int x, int y, char tile)
{
    int district = area ? area->district_id : 0;
    uint32_t noise;
    if (district < 0 || district >= CHUM_DISTRICT_COUNT) district = 0;
    noise = world_visual_noise(x, y, district);
    if (tile == '#') {
        if (!visual_wall_at(area, x, y + 1) &&
            (noise % UINT32_C(5)) == 0u)
            return 2;
        return 6;
    }
    if (tile == 'D' || tile == 'I' || tile == '<' ||
        tile == '>' || tile == 'E')
        return 7;
    if (tile == 'V') return 2;
    if (tile == 'T' || tile == 'S' || tile == 'J') return 3;
    if (tile == 'c') return 4;
    if (tile == '~') return 5;
    if (tile == 'P') return 1;
    return (noise & UINT32_C(3)) == 0u ? 1 : 0;
}

static bool draw_district_environment_tile(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, int x, int y, char tile)
{
    ki_td_rgba8 image;
    int district;
    int column;
    if (!area) return false;
    district = area->district_id;
    if (district < 0 || district >= CHUM_DISTRICT_COUNT) district = 0;
    column = district_environment_column(area, x, y, tile);
    if (!environment_cell(column, district, &image)) return false;
    ki_td_soft_rgba_resized(
        renderer, view,
        (float)(x * WORLD_TILE_SIZE),
        (float)(y * WORLD_TILE_SIZE),
        &image, WORLD_TILE_SIZE, WORLD_TILE_SIZE, 1.0f);
    return true;
}

static uint32_t district_ambient_phase(const game_state *game)
{
    if (!game || game->cinematic_reduced_motion) return 0u;
    return (game->tick / UINT32_C(4)) % UINT32_C(12);
}

static void draw_district_ambient_layer(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const game_state *game)
{
    const world_palette *palette;
    int district;
    uint32_t phase;
    int x;
    int y;
    if (!area || !game) return;
    district = area->district_id;
    if (district < 0 || district >= CHUM_DISTRICT_COUNT) district = 0;
    palette = palette_for_area(area);
    phase = district_ambient_phase(game);

    if (null_market_visual_area(area)) {
        ki_td_soft_line(
            renderer, view, 34.0f, 17.0f, 218.0f, 12.0f,
            1.0f, UINT32_C(0x090d12), 0.96f);
        ki_td_soft_line(
            renderer, view, 68.0f, 7.0f, 68.0f, 22.0f,
            1.0f, UINT32_C(0x171d22), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 99.0f, 6.0f, 21.0f, 6.0f,
            UINT32_C(0x071317), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 102.0f, 8.0f, 15.0f, 2.0f,
            (phase & UINT32_C(1)) != 0u ?
                UINT32_C(0x3aaea8) : UINT32_C(0xd49a43),
            0.92f);
    }

    for (y = 0; y < GAME_WORLD_ROWS; ++y) {
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
            char tile = visual_world_tile(area, x, y);
            float px;
            float py;
            if (tile != '~') continue;
            px = (float)(x * WORLD_TILE_SIZE);
            py = (float)(y * WORLD_TILE_SIZE);
            ki_td_soft_fill_rect(
                renderer, view,
                px + 4.0f + (float)(phase % UINT32_C(7)),
                py + 10.0f, 9.0f, 1.0f,
                palette->accent, 0.66f);
            ki_td_soft_fill_rect(
                renderer, view,
                px + 18.0f - (float)(phase % UINT32_C(5)),
                py + 23.0f, 7.0f, 1.0f,
                palette->wall_light, 0.42f);
        }
    }

    if (area->kind == CHUM_AREA_EXTERIOR) {
        for (x = 0; x < 16; ++x) {
            uint32_t noise = world_visual_noise(
                x, district + 17, district);
            float rain_x =
                (float)((noise + phase * UINT32_C(7)) %
                        (uint32_t)(
                            GAME_WORLD_COLUMNS * WORLD_TILE_SIZE));
            float rain_y =
                (float)(((noise >> 9) + phase * UINT32_C(13)) %
                        (uint32_t)(
                            GAME_WORLD_ROWS * WORLD_TILE_SIZE));
            ki_td_soft_line(
                renderer, view,
                rain_x, rain_y, rain_x - 3.0f, rain_y + 7.0f,
                1.0f, palette->wall_light, 0.18f);
        }
    }

    if (district == 1) {
        float pulse = (float)(phase % UINT32_C(6));
        ki_td_soft_fill_rect(
            renderer, view, 50.0f + pulse, 30.0f,
            52.0f, 2.0f, palette->warm, 0.74f);
        ki_td_soft_fill_rect(
            renderer, view, 214.0f - pulse, 254.0f,
            42.0f, 2.0f, palette->accent, 0.62f);
    } else if (district == 2) {
        ki_td_soft_fill_ellipse(
            renderer, view, 319.0f, 143.0f,
            34.0f + (float)(phase % UINT32_C(4)), 13.0f,
            palette->accent, 0.08f);
    } else if (district == 3) {
        for (y = 0; y < 3; ++y) {
            float rise = (float)((phase + (uint32_t)(y * 4)) %
                                 UINT32_C(12));
            ki_td_soft_fill_ellipse(
                renderer, view,
                235.0f + (float)y * 2.0f, 72.0f - rise,
                2.0f + (float)y, 1.0f + (float)y * 0.4f,
                palette->wall_light, 0.18f + 0.09f * (float)y);
        }
    } else if (district == 4) {
        for (y = 0; y < 4; ++y)
            ki_td_soft_fill_circle(
                renderer, view,
                83.0f + (float)(y * 11),
                91.0f + (float)((phase + (uint32_t)y) %
                                UINT32_C(3)),
                2.0f, palette->accent, 0.35f);
    } else if (district == 5) {
        ki_td_soft_fill_ellipse(
            renderer, view, 225.0f, 118.0f,
            18.0f + (float)(phase % UINT32_C(5)), 6.0f,
            palette->warm, 0.11f);
    } else if (district == 6) {
        ki_td_soft_line(
            renderer, view, 72.0f, 54.0f,
            72.0f, 66.0f + (float)(phase % UINT32_C(4)),
            1.0f, palette->accent, 0.62f);
    } else if (district == 7) {
        float sweep = (float)(phase * UINT32_C(3));
        ki_td_soft_line(
            renderer, view, 278.0f + sweep, 32.0f,
            236.0f + sweep, 186.0f,
            1.0f, palette->accent, 0.16f);
    }
}

static const native_area_landmark_profile *
native_area_landmark_profile_for(
    const chum_area *area, int area_index)
{
    if (!area ||
        area_index < 0 || area_index >= CHUM_AREA_COUNT)
        return NULL;
    return area == game_content_area(area_index) ?
        &NATIVE_AREA_LANDMARKS[area_index] : NULL;
}

static void draw_native_landmark_cell(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int cell, int x, int y)
{
    ki_td_rgba8 image;
    if (!landmark_art_cell(cell, &image)) return;
    ki_td_soft_rgba_resized(
        renderer, view, (float)x, (float)y, &image,
        (int)LANDMARK_ART_CELL_WIDTH,
        (int)LANDMARK_ART_CELL_HEIGHT, 1.0f);
}

static const native_mission_site_profile *
native_mission_site_profile_for(
    const chum_area *area, const game_state *game)
{
    const chum_mission *mission;
    const chum_site_kit *site_kit;
    const native_mission_site_profile *profile;
    int mission_id;
    if (!area || !game ||
        game->story_contract.state != CHUM_CONTRACT_ACTIVE ||
        game->mission_id < 0 ||
        game->mission_id >= CHUM_MISSION_COUNT ||
        game->mission_phase < 1 ||
        game->mission_phase > 4)
        return NULL;
    mission_id = game->mission_id;
    mission = game_content_mission(mission_id);
    site_kit = game_content_site_kit(mission_id);
    profile = &NATIVE_MISSION_SITES[mission_id];
    if (!mission || !site_kit ||
        site_kit->mission_id != mission_id ||
        profile->area_index != mission->target_area ||
        game->story_contract.target_area != mission->target_area)
        return NULL;
    if (game->area_id == profile->area_index &&
        area == game_content_area(profile->area_index))
        return profile;
    if (mission_id == 2 &&
        game->area_id == NATIVE_MERCY_INSTANCE_SITE.area_index &&
        area == game_content_area(
            NATIVE_MERCY_INSTANCE_SITE.area_index) &&
        area->kind == CHUM_AREA_MISSION_INSTANCE)
        return &NATIVE_MERCY_INSTANCE_SITE;
    return NULL;
}

static void draw_native_mission_site_cell(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int mission_id, int part, int x, int y)
{
    ki_td_rgba8 image;
    int cell = mission_id * MISSION_SITE_ART_PARTS + part;
    if (!mission_site_art_cell(cell, &image)) return;
    ki_td_soft_rgba_resized(
        renderer, view, (float)x, (float)y, &image,
        (int)MISSION_SITE_ART_CELL_WIDTH,
        (int)MISSION_SITE_ART_CELL_HEIGHT, 1.0f);
}


static int native_resident_bob(const game_state *game)
{
    uint32_t phase;
    if (!game || game->cinematic_reduced_motion) return 0;
    phase = district_ambient_phase(game);
    return phase >= UINT32_C(3) && phase < UINT32_C(9) ? -1 : 0;
}


static void draw_null_market_resident(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, float foot_x, float foot_y,
    int activity, uint32_t phase)
{
    float motion =
        phase < UINT32_C(6) ? (float)phase :
                              (float)(UINT32_C(11) - phase);
    float sway = (motion - 2.5f) * 0.24f;
    uint32_t skin = activity == 1 ? UINT32_C(0xb98368) :
                    (activity == 3 ? UINT32_C(0x8c5d4c) :
                                     UINT32_C(0xd09a72));
    uint32_t coat = activity == 0 ? palette->wall_light :
                    (activity == 1 ? palette->warm :
                     (activity == 2 ? palette->ground_detail :
                                      palette->wall));

    ki_td_soft_fill_ellipse(
        renderer, view, foot_x, foot_y + 1.0f,
        6.0f, 2.0f, UINT32_C(0x030609), 0.48f);

    if (activity == 2) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 4.0f, foot_y - 18.0f,
            8.0f, 11.0f, coat, 0.84f);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 3.0f, foot_y - 7.0f,
            3.0f, 7.0f, palette->wall_shadow, 0.9f);
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 1.0f, foot_y - 6.0f,
            6.0f, 3.0f, palette->wall_shadow, 0.9f);
        ki_td_soft_fill_circle(
            renderer, view, foot_x, foot_y - 21.0f,
            3.5f, skin, 0.9f);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 4.0f, foot_y - 25.0f,
            8.0f, 2.0f, palette->wall_shadow, 0.92f);
        ki_td_soft_line(
            renderer, view, foot_x + 3.0f, foot_y - 15.0f,
            foot_x + 8.0f + sway, foot_y - 3.0f,
            1.5f, palette->wall_light, 0.82f);
        ki_td_soft_fill_circle(
            renderer, view, foot_x + 10.0f, foot_y - 2.0f,
            1.5f, phase % UINT32_C(4) == 0u ?
                  palette->accent : palette->warm, 0.78f);
        return;
    }

    ki_td_soft_fill_rect(
        renderer, view, foot_x - 4.0f + sway, foot_y - 15.0f,
        8.0f, 11.0f, coat, 0.82f);
    ki_td_soft_fill_rect(
        renderer, view, foot_x - 3.5f, foot_y - 4.0f,
        3.0f, 4.0f, palette->wall_shadow, 0.9f);
    ki_td_soft_fill_rect(
        renderer, view, foot_x + 0.5f, foot_y - 4.0f,
        3.0f, 4.0f, palette->wall_shadow, 0.9f);
    ki_td_soft_fill_circle(
        renderer, view, foot_x + sway, foot_y - 18.0f,
        3.5f, skin, 0.9f);

    if (activity == 0) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 3.0f + sway,
            foot_y - 13.0f, 6.0f, 7.0f,
            palette->ground_detail, 0.96f);
        ki_td_soft_line(
            renderer, view, foot_x + 3.0f + sway,
            foot_y - 12.0f, foot_x + 8.0f,
            foot_y - 7.0f - sway, 1.5f,
            palette->wall_light, 0.8f);
    } else if (activity == 1) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 7.0f + sway,
            foot_y - 14.0f, 4.0f, 9.0f,
            palette->wall_shadow, 0.98f);
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 4.0f + sway,
            foot_y - 12.0f, 6.0f, 6.0f,
            palette->warm, 0.94f);
        ki_td_soft_line(
            renderer, view, foot_x + 4.0f + sway,
            foot_y - 9.0f, foot_x + 10.0f + sway,
            foot_y - 9.0f, 1.0f,
            palette->wall_shadow, 0.9f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 4.0f + sway,
            foot_y - 22.0f, 9.0f, 2.0f,
            palette->warm, 0.92f);
        ki_td_soft_line(
            renderer, view, foot_x + 3.0f + sway,
            foot_y - 12.0f, foot_x + 9.0f,
            foot_y - 4.0f + sway, 1.5f,
            palette->wall_light, 0.8f);
        ki_td_soft_line(
            renderer, view, foot_x + 9.0f,
            foot_y - 4.0f + sway, foot_x + 13.0f,
            foot_y + 1.0f, 1.0f,
            palette->wall_shadow, 0.72f);
    }
}

static void draw_null_market_safehouse_landmark(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, uint32_t phase)
{
    uint32_t lantern =
        (phase & UINT32_C(1)) != 0u ? palette->warm :
                                      UINT32_C(0xf0c36a);

    ki_td_soft_fill_rect(
        renderer, view, 49.0f, 56.0f, 59.0f, 39.0f,
        UINT32_C(0x070d0f), 0.58f);
    ki_td_soft_fill_rect(
        renderer, view, 53.0f, 61.0f, 3.0f, 34.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 101.0f, 61.0f, 3.0f, 34.0f,
        palette->wall_shadow, 1.0f);
    matrix_fill_quad(
        renderer, view,
        46.0f, 44.0f, 112.0f, 44.0f,
        103.0f, 66.0f, 54.0f, 66.0f,
        palette->wall_shadow, 1.0f);
    matrix_fill_quad(
        renderer, view,
        51.0f, 47.0f, 107.0f, 47.0f,
        100.0f, 61.0f, 57.0f, 61.0f,
        palette->warm, 0.88f);
    ki_td_soft_line(
        renderer, view, 62.0f, 48.0f, 58.0f, 61.0f,
        2.0f, palette->wall_shadow, 0.86f);
    ki_td_soft_line(
        renderer, view, 79.0f, 47.0f, 78.0f, 61.0f,
        2.0f, palette->wall_shadow, 0.86f);
    ki_td_soft_line(
        renderer, view, 96.0f, 48.0f, 98.0f, 61.0f,
        2.0f, palette->wall_shadow, 0.86f);

    ki_td_soft_line(
        renderer, view, 79.0f, 61.0f, 79.0f, 69.0f,
        1.0f, palette->wall_light, 0.9f);
    ki_td_soft_fill_rect(
        renderer, view, 75.0f, 68.0f, 8.0f, 6.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_circle(
        renderer, view, 79.0f, 71.0f, 2.5f,
        lantern, 0.98f);

    ki_td_soft_fill_rect(
        renderer, view, 59.0f, 81.0f, 15.0f, 7.0f,
        palette->wall, 0.96f);
    ki_td_soft_fill_rect(
        renderer, view, 61.0f, 79.0f, 11.0f, 3.0f,
        palette->accent, 0.78f);
    ki_td_soft_fill_rect(
        renderer, view, 88.0f, 77.0f, 9.0f, 13.0f,
        palette->ground_detail, 0.96f);
    ki_td_soft_fill_rect(
        renderer, view, 90.0f, 79.0f, 5.0f, 3.0f,
        palette->warm, 0.82f);
    ki_td_soft_line(
        renderer, view, 87.0f, 90.0f, 98.0f, 90.0f,
        2.0f, palette->wall_light, 0.58f);
}

static void draw_null_market_courier_landmark(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, uint32_t phase)
{
    float pulse = (float)(phase % UINT32_C(3));
    int parcel;

    ki_td_soft_fill_rect(
        renderer, view, 207.0f, 39.0f, 5.0f, 77.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 323.0f, 39.0f, 5.0f, 108.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 208.0f, 40.0f, 120.0f, 6.0f,
        UINT32_C(0x090f12), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 212.0f, 42.0f, 112.0f, 2.0f,
        palette->wall_light, 0.66f);
    ki_td_soft_line(
        renderer, view, 215.0f, 48.0f, 319.0f, 54.0f,
        1.0f, palette->accent, 0.68f);

    for (parcel = 0; parcel < 4; ++parcel) {
        float x = 225.0f + (float)(parcel * 24);
        float hang = (float)((parcel + (int)phase) % 3);
        ki_td_soft_line(
            renderer, view, x, 44.0f, x, 53.0f + hang,
            1.0f, palette->wall_light, 0.84f);
        ki_td_soft_fill_rect(
            renderer, view, x - 5.0f, 53.0f + hang,
            10.0f, 7.0f, parcel % 2 == 0 ?
            palette->warm : palette->wall, 0.96f);
        ki_td_soft_line(
            renderer, view, x - 4.0f, 56.0f + hang,
            x + 4.0f, 56.0f + hang,
            1.0f, palette->wall_shadow, 0.92f);
    }

    ki_td_soft_fill_rect(
        renderer, view, 272.0f, 65.0f, 31.0f, 28.0f,
        UINT32_C(0x081114), 0.96f);
    ki_td_soft_line(
        renderer, view, 287.0f, 68.0f,
        299.0f, 79.0f, 3.0f,
        palette->warm, 1.0f);
    ki_td_soft_line(
        renderer, view, 299.0f, 79.0f,
        287.0f, 90.0f, 3.0f,
        palette->warm, 1.0f);
    ki_td_soft_line(
        renderer, view, 287.0f, 90.0f,
        275.0f, 79.0f, 3.0f,
        palette->warm, 1.0f);
    ki_td_soft_line(
        renderer, view, 275.0f, 79.0f,
        287.0f, 68.0f, 3.0f,
        palette->warm, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 282.0f + pulse, 77.0f,
        11.0f - pulse, 4.0f, palette->accent, 0.94f);

    ki_td_soft_fill_rect(
        renderer, view, 280.0f, 119.0f, 49.0f, 36.0f,
        UINT32_C(0x081013), 0.82f);
    ki_td_soft_fill_rect(
        renderer, view, 284.0f, 123.0f, 41.0f, 5.0f,
        palette->wall, 1.0f);
    ki_td_soft_line(
        renderer, view, 287.0f, 131.0f,
        321.0f, 131.0f, 2.0f,
        palette->wall_light, 0.7f);
    ki_td_soft_fill_rect(
        renderer, view, 285.0f, 136.0f, 12.0f, 10.0f,
        palette->warm, 0.92f);
    ki_td_soft_fill_rect(
        renderer, view, 312.0f, 136.0f, 12.0f, 10.0f,
        palette->ground_detail, 0.96f);
    ki_td_soft_line(
        renderer, view, 304.0f, 128.0f,
        304.0f, 154.0f, 2.0f,
        palette->accent, 0.74f);
}

static void draw_null_market_exchange_badge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, float cx, int kind,
    uint32_t phase)
{
    float y = 284.0f;
    ki_td_soft_fill_rect(
        renderer, view, cx - 15.0f, y - 10.0f,
        30.0f, 18.0f, UINT32_C(0x071013), 0.96f);
    if (kind == 0) {
        ki_td_soft_fill_circle(
            renderer, view, cx - 5.0f, y - 1.0f,
            5.0f, palette->warm, 0.94f);
        ki_td_soft_fill_circle(
            renderer, view, cx + 5.0f, y - 1.0f,
            5.0f, palette->warm, 0.94f);
        ki_td_soft_fill_circle(
            renderer, view, cx - 5.0f, y - 1.0f,
            2.5f, UINT32_C(0x071013), 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx + 5.0f, y - 1.0f,
            2.5f, UINT32_C(0x071013), 1.0f);
    } else if (kind == 1) {
        float wave = (float)(phase % UINT32_C(3));
        ki_td_soft_line(
            renderer, view, cx - 11.0f, y + 3.0f,
            cx - 4.0f, y + 1.0f - wave,
            2.0f, palette->accent, 0.96f);
        ki_td_soft_line(
            renderer, view, cx - 4.0f, y + 1.0f - wave,
            cx + 3.0f, y + 3.0f,
            2.0f, palette->accent, 0.96f);
        ki_td_soft_line(
            renderer, view, cx + 3.0f, y + 3.0f,
            cx + 11.0f, y + 1.0f - wave,
            2.0f, palette->accent, 0.96f);
        ki_td_soft_line(
            renderer, view, cx - 7.0f, y - 3.0f,
            cx + 6.0f, y - 3.0f,
            2.0f, palette->warm, 0.94f);
        ki_td_soft_line(
            renderer, view, cx + 6.0f, y - 3.0f,
            cx + 2.0f, y + 1.0f,
            2.0f, palette->warm, 0.94f);
    } else {
        ki_td_soft_line(
            renderer, view, cx, y - 8.0f,
            cx + 9.0f, y - 2.0f,
            2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 9.0f, y - 2.0f,
            cx + 6.0f, y + 6.0f,
            2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 6.0f, y + 6.0f,
            cx - 6.0f, y + 6.0f,
            2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 6.0f, y + 6.0f,
            cx - 9.0f, y - 2.0f,
            2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 9.0f, y - 2.0f,
            cx, y - 8.0f,
            2.0f, palette->warm, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 1.5f, y - 4.0f,
            3.0f, 7.0f, palette->accent, 0.98f);
    }
}

static void draw_null_market_ferry_landmark(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, uint32_t phase)
{
    static const float centers[] = {432.0f, 496.0f, 592.0f};
    int stall;

    ki_td_soft_fill_rect(
        renderer, view, 411.0f, 267.0f, 202.0f, 7.0f,
        UINT32_C(0x070d10), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 416.0f, 270.0f, 192.0f, 2.0f,
        palette->wall_light, 0.7f);
    ki_td_soft_line(
        renderer, view, 421.0f, 264.0f,
        604.0f, 257.0f, 2.0f,
        palette->wall_shadow, 0.96f);
    ki_td_soft_line(
        renderer, view, 447.0f, 263.0f,
        447.0f, 273.0f, 2.0f,
        palette->warm, 0.82f);
    ki_td_soft_line(
        renderer, view, 528.0f, 260.0f,
        528.0f, 273.0f, 2.0f,
        palette->accent, 0.82f);

    for (stall = 0; stall < 3; ++stall) {
        float cx = centers[stall];
        ki_td_soft_fill_rect(
            renderer, view, cx - 17.0f, 291.0f,
            34.0f, 37.0f, palette->wall_shadow, 0.98f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 12.0f, 296.0f,
            24.0f, 32.0f, UINT32_C(0x0b181a), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 8.0f, 300.0f,
            16.0f, 4.0f, stall == 1 ?
            palette->accent : palette->warm, 0.82f);
        draw_null_market_exchange_badge(
            renderer, view, palette, cx, stall, phase);
    }

    ki_td_soft_fill_rect(
        renderer, view, 535.0f, 240.0f, 6.0f, 31.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_line(
        renderer, view, 538.0f, 241.0f,
        565.0f, 252.0f, 3.0f,
        palette->wall_light, 0.86f);
    ki_td_soft_line(
        renderer, view, 564.0f, 252.0f,
        564.0f, 267.0f, 2.0f,
        palette->wall_shadow, 0.96f);
    ki_td_soft_fill_rect(
        renderer, view, 559.0f, 264.0f, 10.0f, 5.0f,
        palette->warm, 0.9f);
}

static void draw_null_market_story_prop(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, uint32_t phase, int prop)
{
    if (prop == 0) {
        int coil;
        for (coil = 0; coil < 3; ++coil)
            ki_td_soft_fill_ellipse(
                renderer, view, 161.0f + (float)(coil * 4),
                180.0f - (float)coil * 1.5f,
                8.0f - (float)coil * 1.5f,
                4.0f - (float)coil * 0.7f,
                palette->wall_shadow, 0.76f);
        ki_td_soft_fill_rect(
            renderer, view, 180.0f, 174.0f, 13.0f, 9.0f,
            palette->wall, 0.88f);
        ki_td_soft_line(
            renderer, view, 183.0f, 174.0f,
            189.0f, 168.0f, 2.0f,
            palette->wall_light, 0.66f);
    } else if (prop == 1) {
        ki_td_soft_fill_rect(
            renderer, view, 367.0f, 155.0f, 18.0f, 7.0f,
            palette->wall_shadow, 0.96f);
        ki_td_soft_fill_rect(
            renderer, view, 370.0f, 151.0f, 12.0f, 5.0f,
            palette->ground_detail, 0.96f);
        if (phase < UINT32_C(9)) {
            float rise = (float)(phase % UINT32_C(5));
            ki_td_soft_fill_ellipse(
                renderer, view, 376.0f, 149.0f - rise,
                3.5f + rise * 0.4f, 1.5f + rise * 0.2f,
                palette->wall_light, 0.18f);
        }
    } else if (prop == 2) {
        ki_td_soft_fill_rect(
            renderer, view, 448.0f, 247.0f, 22.0f, 7.0f,
            palette->wall_shadow, 0.92f);
        ki_td_soft_line(
            renderer, view, 451.0f, 247.0f,
            458.0f, 239.0f, 2.0f,
            palette->wall_light, 0.64f);
    } else if (prop == 3) {
        ki_td_soft_fill_rect(
            renderer, view, 579.0f, 339.0f, 22.0f, 8.0f,
            palette->wall, 0.94f);
        ki_td_soft_fill_rect(
            renderer, view, 582.0f, 341.0f, 6.0f, 4.0f,
            palette->warm, 0.84f);
    }
}

static bool brine_ward_visual_area(const chum_area *area)
{
    return area && area == game_content_area(3);
}

static void draw_brine_visit_layer(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const world_palette *palette,
    const game_state *game)
{
    static const int resident_cells[4][2] = {
        {5, 3}, {7, 6}, {5, 6}, {9, 6}
    };
    const chum_area_visit *visit;
    size_t index;
    float pump_x = 9.5f * (float)WORLD_TILE_SIZE;
    float pump_y = 4.5f * (float)WORLD_TILE_SIZE;
    if (!brine_ward_visual_area(area) || !game) return;
    visit = game_area_visit(game, game->area_id);
    if (!visit) return;

    for (index = 0u; index < 4u; ++index) {
        if ((visit->population_mask &
             (UINT32_C(1) << (unsigned int)index)) == 0u)
            continue;
        draw_contact_actor(
            renderer, view, palette,
            ((float)resident_cells[index][0] + 0.5f) *
                (float)WORLD_TILE_SIZE,
            ((float)resident_cells[index][1] + 0.5f) *
                (float)WORLD_TILE_SIZE,
            192 + (int)visit->presentation * 8 + (int)index);
    }

    if (visit->presentation ==
        CHUM_AREA_VISIT_PRESENTATION_DISRUPTED) {
        ki_td_soft_fill_rect(
            renderer, view, pump_x - 27.0f, pump_y - 12.0f,
            54.0f, 24.0f, UINT32_C(0x101518), 0.96f);
        ki_td_soft_line(
            renderer, view, pump_x - 25.0f, pump_y + 13.0f,
            pump_x + 25.0f, pump_y - 13.0f, 4.0f,
            palette->warm, 0.86f);
        ki_td_soft_line(
            renderer, view, pump_x - 25.0f, pump_y - 13.0f,
            pump_x + 25.0f, pump_y + 13.0f, 4.0f,
            palette->warm, 0.86f);
    } else if (visit->presentation ==
               CHUM_AREA_VISIT_PRESENTATION_MONITORED) {
        int lamp;
        ki_td_soft_fill_rect(
            renderer, view, pump_x - 30.0f, pump_y - 10.0f,
            60.0f, 20.0f, palette->wall_shadow, 0.94f);
        for (lamp = 0; lamp < 3; ++lamp) {
            float lamp_x = pump_x - 20.0f + (float)lamp * 20.0f;
            ki_td_soft_fill_circle(
                renderer, view, lamp_x, pump_y,
                5.0f, lamp == 1 ? palette->warm : palette->accent,
                1.0f);
        }
        ki_td_soft_line(
            renderer, view, pump_x - 28.0f, pump_y + 13.0f,
            pump_x + 28.0f, pump_y + 13.0f, 2.0f,
            palette->accent, 0.9f);
    } else if (visit->presentation ==
               CHUM_AREA_VISIT_PRESENTATION_MANUAL) {
        int lever;
        ki_td_soft_fill_rect(
            renderer, view, pump_x - 31.0f, pump_y - 15.0f,
            62.0f, 30.0f, palette->wall, 0.98f);
        ki_td_soft_fill_rect(
            renderer, view, pump_x - 27.0f, pump_y - 11.0f,
            54.0f, 8.0f, palette->wall_shadow, 1.0f);
        for (lever = 0; lever < 3; ++lever) {
            float lever_x = pump_x - 18.0f + (float)lever * 18.0f;
            ki_td_soft_line(
                renderer, view, lever_x, pump_y + 9.0f,
                lever_x + (lever == 1 ? 4.0f : -4.0f),
                pump_y - 1.0f, 3.0f, palette->warm, 1.0f);
        }
    }
}

static void draw_null_market_semantic_prop(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const world_palette *palette,
    const game_state *game, char tile, int x, int y,
    float cx, float cy)
{
    if (tile == 'N') {
        if (!game ||
            !game_area_actor_visible(game, game->area_id, x, y))
            return;
        draw_contact_actor(
            renderer, view, palette, cx, cy,
            area_actor_identity(game, area, x, y));
        return;
    }
    if (tile == 'P') {
        ki_td_soft_line(
            renderer, view, cx - 10.0f, cy - 8.0f,
            cx, cy - 13.0f, 2.0f, palette->warm, 0.94f);
        ki_td_soft_line(
            renderer, view, cx, cy - 13.0f,
            cx + 10.0f, cy - 8.0f, 2.0f, palette->warm, 0.94f);
        ki_td_soft_line(
            renderer, view, cx - 8.0f, cy - 8.0f,
            cx - 8.0f, cy + 8.0f, 2.0f, palette->warm, 0.94f);
        ki_td_soft_line(
            renderer, view, cx + 8.0f, cy - 8.0f,
            cx + 8.0f, cy + 8.0f, 2.0f, palette->warm, 0.94f);
        return;
    }
    if (tile == 'J') {
        ki_td_soft_line(
            renderer, view, cx, cy - 11.0f,
            cx + 7.0f, cy, 2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 7.0f, cy,
            cx, cy + 11.0f, 2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 11.0f,
            cx - 7.0f, cy, 2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 7.0f, cy,
            cx, cy - 11.0f, 2.0f, palette->warm, 1.0f);
        return;
    }
    if (tile == 'I' || tile == '<' || tile == '>' || tile == 'E') {
        float direction = tile == '<' ? -1.0f : 1.0f;
        ki_td_soft_line(
            renderer, view, cx - direction * 7.0f, cy - 6.0f,
            cx + direction * 3.0f, cy, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + direction * 3.0f, cy,
            cx - direction * 7.0f, cy + 6.0f, 2.0f,
            palette->accent, 1.0f);
    }
}

static void draw_world_ground_cell(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, int district, int x, int y)
{
    uint32_t noise = world_visual_noise(x, y, district);
    float px = (float)(x * WORLD_TILE_SIZE);
    float py = (float)(y * WORLD_TILE_SIZE);
    float detail_x = px + 4.0f + (float)(noise % UINT32_C(21));
    float detail_y =
        py + 5.0f + (float)((noise >> 8) % UINT32_C(19));
    ki_td_soft_fill_rect(
        renderer, view, px, py,
        (float)WORLD_TILE_SIZE, (float)WORLD_TILE_SIZE,
        palette->ground, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, detail_x, detail_y,
        4.0f + (float)((noise >> 16) & UINT32_C(3)), 2.0f,
        palette->ground_detail, 0.58f);
    if ((noise & UINT32_C(4)) != 0u)
        ki_td_soft_fill_rect(
            renderer, view, px + 2.0f,
            py + 22.0f + (float)((noise >> 20) & UINT32_C(3)),
            9.0f, 1.0f, palette->wall_shadow, 0.44f);
}

static void draw_world_wall_cell(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const world_palette *palette, int x, int y)
{
    float px = (float)(x * WORLD_TILE_SIZE);
    float py = (float)(y * WORLD_TILE_SIZE);
    bool open_above = !visual_wall_at(area, x, y - 1);
    bool open_below = !visual_wall_at(area, x, y + 1);
    bool open_left = !visual_wall_at(area, x - 1, y);
    bool open_right = !visual_wall_at(area, x + 1, y);
    ki_td_soft_fill_rect(
        renderer, view, px + 3.0f, py + 4.0f,
        (float)WORLD_TILE_SIZE, (float)WORLD_TILE_SIZE,
        UINT32_C(0x080d10), 0.62f);
    ki_td_soft_fill_rect(
        renderer, view, px, py,
        (float)WORLD_TILE_SIZE, (float)WORLD_TILE_SIZE,
        palette->wall, 1.0f);
    if (open_above)
        ki_td_soft_fill_rect(
            renderer, view, px, py,
            (float)WORLD_TILE_SIZE, 3.0f,
            palette->wall_light, 1.0f);
    if (open_below) {
        ki_td_soft_fill_rect(
            renderer, view, px, py + 23.0f,
            (float)WORLD_TILE_SIZE, 9.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, px + 3.0f, py + 25.0f,
            7.0f, 2.0f, palette->wall, 0.72f);
        ki_td_soft_fill_rect(
            renderer, view, px + 18.0f, py + 28.0f,
            9.0f, 1.0f, palette->wall, 0.72f);
    }
    if (open_left)
        ki_td_soft_fill_rect(
            renderer, view, px, py, 2.0f,
            (float)WORLD_TILE_SIZE, palette->wall_light, 0.72f);
    if (open_right)
        ki_td_soft_fill_rect(
            renderer, view, px + 30.0f, py, 2.0f,
            (float)WORLD_TILE_SIZE, palette->wall_shadow, 1.0f);
}

static void draw_world_water_cell(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, const game_state *game, int x, int y)
{
    float px = (float)(x * WORLD_TILE_SIZE);
    float py = (float)(y * WORLD_TILE_SIZE);
    float phase = (float)((game->tick / UINT32_C(6) +
                           (uint32_t)(unsigned int)x * UINT32_C(3) +
                           (uint32_t)(unsigned int)y) % UINT32_C(8));
    ki_td_soft_fill_rect(
        renderer, view, px, py,
        (float)WORLD_TILE_SIZE, (float)WORLD_TILE_SIZE,
        palette->water, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, px + phase, py + 8.0f,
        14.0f, 2.0f, palette->accent, 0.46f);
    ki_td_soft_fill_rect(
        renderer, view, px + 17.0f - phase * 0.5f, py + 20.0f,
        11.0f, 1.0f, palette->wall_light, 0.36f);
}

static void draw_world_door(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, int x, int y)
{
    float px = (float)(x * WORLD_TILE_SIZE);
    float py = (float)(y * WORLD_TILE_SIZE);
    ki_td_soft_fill_rect(
        renderer, view, px + 7.0f, py + 3.0f, 18.0f, 29.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, px + 10.0f, py + 6.0f, 12.0f, 26.0f,
        palette->ground_detail, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, px + 12.0f, py + 9.0f, 8.0f, 3.0f,
        palette->warm, 0.86f);
    ki_td_soft_fill_circle(
        renderer, view, px + 19.0f, py + 21.0f, 1.5f,
        palette->accent, 1.0f);
}

static void draw_service_badge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const world_palette *palette,
    float cx, float cy)
{
    uint32_t services = area ? area->service_mask : 0u;
    if ((services & (UINT32_C(1) << CHUM_SERVICE_CLINIC)) != 0u) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 7.0f,
            10.0f, 3.0f, palette->accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 1.5f, cy - 10.5f,
            3.0f, 10.0f, palette->accent, 1.0f);
    } else if ((services &
                ((UINT32_C(1) << CHUM_SERVICE_TRANSIT_FORWARD) |
                 (UINT32_C(1) << CHUM_SERVICE_TRANSIT_BACK))) != 0u) {
        ki_td_soft_line(
            renderer, view, cx - 7.0f, cy - 9.0f,
            cx - 1.0f, cy - 5.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 1.0f, cy - 5.0f,
            cx - 7.0f, cy - 1.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 1.0f, cy - 9.0f,
            cx + 7.0f, cy - 5.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 7.0f, cy - 5.0f,
            cx + 1.0f, cy - 1.0f, 2.0f,
            palette->accent, 1.0f);
    } else if ((services &
                (UINT32_C(1) << CHUM_SERVICE_CYBERWARE_INSTALL)) != 0u) {
        ki_td_soft_fill_circle(
            renderer, view, cx, cy - 5.0f, 5.5f,
            palette->accent, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx, cy - 5.0f, 2.5f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 5.0f, cy - 5.0f,
            cx + 9.0f, cy - 9.0f, 2.0f,
            palette->accent, 1.0f);
    } else if ((services &
                (UINT32_C(1) << CHUM_SERVICE_SPELL_TRAINING)) != 0u) {
        ki_td_soft_line(
            renderer, view, cx, cy - 11.0f,
            cx + 6.0f, cy - 5.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 6.0f, cy - 5.0f,
            cx, cy + 1.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 1.0f,
            cx - 6.0f, cy - 5.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 6.0f, cy - 5.0f,
            cx, cy - 11.0f, 2.0f,
            palette->accent, 1.0f);
    } else if ((services &
                ((UINT32_C(1) << CHUM_SERVICE_DECK_REPAIR) |
                 (UINT32_C(1) << CHUM_SERVICE_PROGRAM_LOADOUT) |
                 (UINT32_C(1) << CHUM_SERVICE_DECK_UPGRADE))) != 0u) {
        ki_td_soft_line(
            renderer, view, cx - 7.0f, cy - 8.0f,
            cx, cy - 8.0f, 2.0f, palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy - 8.0f,
            cx, cy - 2.0f, 2.0f, palette->accent, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx - 7.0f, cy - 8.0f,
            2.0f, palette->accent, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx, cy - 2.0f,
            2.0f, palette->accent, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx + 7.0f, cy - 8.0f,
            2.0f, palette->accent, 1.0f);
    } else {
        ki_td_soft_line(
            renderer, view, cx - 5.0f, cy - 8.0f,
            cx, cy - 3.0f, 2.0f, palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy - 3.0f,
            cx + 5.0f, cy - 8.0f, 2.0f,
            palette->accent, 1.0f);
    }
}

static void draw_vendor_badge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const world_palette *palette,
    float cx, float cy)
{
    const chum_vendor *vendor =
        area && area->vendor_id >= 0 ?
        game_content_vendor(area->vendor_id) : NULL;
    chum_vendor_policy policy =
        vendor ? vendor->policy : CHUM_VENDOR_GENERAL;
    if (policy == CHUM_VENDOR_WEAPONS ||
        policy == CHUM_VENDOR_RESTRICTED) {
        ki_td_soft_line(
            renderer, view, cx - 6.0f, cy - 7.0f,
            cx + 7.0f, cy - 7.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 2.0f, cy - 7.0f,
            cx + 6.0f, cy - 3.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 8.0f, cy - 9.0f,
            4.0f, 4.0f, palette->accent, 1.0f);
    } else if (policy == CHUM_VENDOR_TECHNICAL) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 6.0f, cy - 10.0f,
            12.0f, 7.0f, palette->accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.0f, cy - 8.0f,
            6.0f, 3.0f, palette->wall_shadow, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy - 10.0f,
            cx + 5.0f, cy - 14.0f, 1.5f,
            palette->accent, 1.0f);
    } else if (policy == CHUM_VENDOR_MAGICAL) {
        ki_td_soft_line(
            renderer, view, cx, cy - 13.0f,
            cx + 6.0f, cy - 6.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 6.0f, cy - 6.0f,
            cx, cy, 2.0f, palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy,
            cx - 6.0f, cy - 6.0f, 2.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 6.0f, cy - 6.0f,
            cx, cy - 13.0f, 2.0f,
            palette->accent, 1.0f);
    } else {
        ki_td_soft_fill_circle(
            renderer, view, cx, cy - 7.0f, 5.0f,
            palette->accent, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx, cy - 7.0f, 2.0f,
            palette->wall_shadow, 1.0f);
    }
}

static void draw_world_prop(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const world_palette *palette,
    const game_state *game, char tile, int x, int y,
    float cx, float cy)
{
    switch (tile) {
    case 'N':
        if (!game ||
            !game_area_actor_visible(game, game->area_id, x, y))
            break;
        draw_contact_actor(
            renderer, view, palette, cx, cy,
            area_actor_identity(game, area, x, y));
        break;
    case 'T':
        ki_td_soft_fill_rect(
            renderer, view, cx - 10.0f, cy - 11.0f, 20.0f, 22.0f,
            palette->wall, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 7.0f, cy - 8.0f, 14.0f, 8.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 5.0f, cy + 6.0f,
            cx, cy + 10.0f, 2.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 10.0f,
            cx + 5.0f, cy + 6.0f, 2.0f, palette->warm, 1.0f);
        break;
    case 'S':
        ki_td_soft_fill_rect(
            renderer, view, cx - 12.0f, cy - 14.0f, 24.0f, 28.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 8.0f, cy - 10.0f, 16.0f, 24.0f,
            palette->warm, 0.88f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.0f, cy - 6.0f, 6.0f, 2.0f,
            palette->accent, 1.0f);
        draw_service_badge(
            renderer, view, area, palette, cx, cy);
        break;
    case 'V':
        ki_td_soft_fill_rect(
            renderer, view, cx - 13.0f, cy - 11.0f, 26.0f, 7.0f,
            palette->warm, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 13.0f, cy - 4.0f, 5.0f, 5.0f,
            palette->accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.0f, cy - 4.0f, 6.0f, 5.0f,
            palette->wall_light, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx + 8.0f, cy - 4.0f, 5.0f, 5.0f,
            palette->accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 11.0f, cy + 4.0f, 22.0f, 8.0f,
            palette->wall, 1.0f);
        draw_vendor_badge(
            renderer, view, area, palette, cx, cy);
        break;
    case 'J':
        ki_td_soft_fill_ellipse(
            renderer, view, cx, cy + 9.0f, 11.0f, 3.0f,
            UINT32_C(0x05080a), 0.62f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 7.0f, cy - 8.0f, 14.0f, 18.0f,
            palette->wall, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx, cy - 3.0f, 4.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 5.0f, cy + 4.0f,
            cx + 12.0f, cy + 12.0f, 2.0f,
            palette->accent, 0.82f);
        break;
    case 'E':
        ki_td_soft_fill_rect(
            renderer, view, cx - 13.0f, cy - 13.0f, 26.0f, 26.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 7.0f, cy, cx + 7.0f, cy,
            3.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 2.0f, cy - 5.0f,
            cx + 7.0f, cy, 3.0f, palette->warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 7.0f, cy,
            cx + 2.0f, cy + 5.0f, 3.0f, palette->warm, 1.0f);
        break;
    case 'I':
        ki_td_soft_fill_rect(
            renderer, view, cx - 10.0f, cy - 9.0f, 20.0f, 18.0f,
            palette->wall, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 7.0f, cy - 6.0f, 14.0f, 9.0f,
            palette->accent, 0.86f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.0f, cy + 5.0f, 8.0f, 3.0f,
            palette->warm, 1.0f);
        break;
    case 'c':
        ki_td_soft_fill_rect(
            renderer, view, cx - 12.0f, cy - 8.0f, 24.0f, 16.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 10.0f, cy - 6.0f, 20.0f, 4.0f,
            palette->wall_light, 0.82f);
        break;
    case '<':
    case '>': {
        float direction = tile == '<' ? -1.0f : 1.0f;
        ki_td_soft_line(
            renderer, view, cx - direction * 8.0f, cy - 7.0f,
            cx + direction * 2.0f, cy, 3.0f,
            palette->accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + direction * 2.0f, cy,
            cx - direction * 8.0f, cy + 7.0f, 3.0f,
            palette->accent, 1.0f);
        break;
    }
    default:
        break;
    }
}

static int crew_runner_identity(
    const game_state *game, int crew_index)
{
    int runner_id;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return 0;
    runner_id = game->crew_runner_ids[crew_index];
    if (runner_id < 0 || runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT)
        return crew_index;
    return runner_id;
}

static uint32_t runner_identity_color(int runner_id)
{
    static const uint32_t colors[CHUM_RECRUITABLE_RUNNER_COUNT] = {
        UINT32_C(0xe56b4f), UINT32_C(0x58d7e8),
        UINT32_C(0xf0b44d), UINT32_C(0xa786ef),
        UINT32_C(0x61d0a5), UINT32_C(0xe8e2cc),
        UINT32_C(0xd65d44), UINT32_C(0xe58ac8),
        UINT32_C(0x8fb8ff), UINT32_C(0xd7c663)
    };
    if (runner_id < 0 || runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT)
        return GAME_PROFILE.accent;
    return colors[runner_id];
}

static void draw_runner_identity_overlay(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int runner_id, float foot_x, float foot_y, float alpha)
{
    uint32_t color = runner_identity_color(runner_id);
    int identity =
        runner_id >= 0 && runner_id < CHUM_RECRUITABLE_RUNNER_COUNT ?
        runner_id : 0;
    if (identity == 0) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 8.0f, foot_y - 18.0f,
            5.0f, 3.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 3.0f, foot_y - 18.0f,
            5.0f, 3.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x - 2.0f, foot_y - 15.0f,
            foot_x + 3.0f, foot_y - 10.0f,
            1.5f, color, alpha);
    } else if (identity == 1) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 5.0f, foot_y - 22.0f,
            10.0f, 2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 5.0f, foot_y - 21.0f,
            foot_x + 9.0f, foot_y - 11.0f,
            1.5f, color, alpha);
        ki_td_soft_fill_circle(
            renderer, view, foot_x + 9.0f, foot_y - 10.0f,
            1.5f, color, alpha);
    } else if (identity == 2) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 5.0f, foot_y - 17.0f,
            5.0f, 10.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 7.0f, foot_y - 17.0f,
            foot_x + 9.0f, foot_y - 23.0f,
            1.5f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x - 6.0f, foot_y - 13.0f,
            foot_x + 4.0f, foot_y - 9.0f,
            2.0f, color, alpha);
    } else if (identity == 3) {
        ki_td_soft_line(
            renderer, view, foot_x, foot_y - 27.0f,
            foot_x - 7.0f, foot_y - 18.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x, foot_y - 27.0f,
            foot_x + 7.0f, foot_y - 18.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x - 7.0f, foot_y - 10.0f,
            foot_x - 9.0f, foot_y - 3.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 7.0f, foot_y - 10.0f,
            foot_x + 9.0f, foot_y - 3.0f,
            2.0f, color, alpha);
    } else if (identity == 4) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 5.0f, foot_y - 22.0f,
            7.0f, 2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 5.0f, foot_y - 14.0f,
            foot_x + 10.0f, foot_y - 7.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 8.0f, foot_y - 8.0f,
            foot_x + 10.0f, foot_y - 12.0f,
            1.0f, color, alpha);
    } else if (identity == 5) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 5.0f, foot_y - 15.0f,
            10.0f, 3.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 1.5f, foot_y - 18.5f,
            3.0f, 10.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 6.0f, foot_y - 12.0f,
            4.0f, 7.0f, color, alpha);
    } else if (identity == 6) {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 10.0f, foot_y - 19.0f,
            7.0f, 6.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 3.0f, foot_y - 19.0f,
            7.0f, 6.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 8.0f, foot_y - 10.0f,
            16.0f, 3.0f, color, alpha);
    } else if (identity == 7) {
        ki_td_soft_line(
            renderer, view, foot_x - 6.0f, foot_y - 21.0f,
            foot_x, foot_y - 14.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 6.0f, foot_y - 21.0f,
            foot_x, foot_y - 14.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x, foot_y - 14.0f,
            foot_x + 7.0f, foot_y - 7.0f,
            2.0f, color, alpha);
    } else if (identity == 8) {
        ki_td_soft_fill_circle(
            renderer, view, foot_x, foot_y - 13.0f,
            8.5f, color, alpha * 0.42f);
        ki_td_soft_fill_circle(
            renderer, view, foot_x, foot_y - 13.0f,
            6.0f, UINT32_C(0x081016), alpha);
        ki_td_soft_fill_circle(
            renderer, view, foot_x, foot_y - 13.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x - 5.0f, foot_y - 23.0f,
            foot_x + 5.0f, foot_y - 23.0f,
            1.5f, color, alpha);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 10.0f, foot_y - 18.0f,
            6.0f, 15.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 8.0f, foot_y - 15.0f,
            2.0f, 9.0f, UINT32_C(0x081016), alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 5.0f, foot_y - 17.0f,
            foot_x + 9.0f, foot_y - 4.0f,
            2.0f, color, alpha);
        ki_td_soft_fill_circle(
            renderer, view, foot_x + 9.0f, foot_y - 3.0f,
            2.0f, color, alpha);
    }
}

static bool crew_world_cell(
    const game_state *game, int crew_index, ki_td_rgba8 *image)
{
    bool moving =
        game->walk_ticks > 0u && !game->cinematic_reduced_motion;
    int runner_id;
    if (crew_index < 0 || crew_index >= CHUM_CREW_COUNT) return false;
    runner_id = crew_runner_identity(game, crew_index);
    return actor_cell(
        runner_id, game->player_facing,
        physical_walk_state(game, moving), image);
}

typedef struct world_actor_draw {
    int crew_index;
    int ground_y;
    float foot_x;
    float foot_y;
} world_actor_draw;

static int collect_scrolling_party(
    const game_state *game,
    world_actor_draw actors[CHUM_CREW_COUNT])
{
    float base_x = encounter_position_pixel(
        game_player_world_position_x(game));
    int base_ground_y =
        game_player_world_position_y(game) +
        CHUM_WORLD_ACTOR_FOOT_OFFSET_Y;
    float base_y = encounter_position_pixel(base_ground_y);
    float follower_dx[2] = {-17.0f, 17.0f};
    float follower_dy[2] = {-14.0f, -14.0f};
    int follower = 0;
    int count = 0;
    int index;
    if (game->mode == GAME_MODE_ENCOUNTER) {
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            actors[count++] = (world_actor_draw){
                index,
                game_crew_encounter_position_y(game, index) +
                    CHUM_WORLD_ACTOR_FOOT_OFFSET_Y,
                crew_encounter_center_x(game, index),
                crew_encounter_foot_y(game, index)
            };
    } else {
        if (game->player_facing == GAME_PLAYER_UP) {
            follower_dy[0] = 15.0f;
            follower_dy[1] = 15.0f;
        } else if (game->player_facing == GAME_PLAYER_LEFT) {
            follower_dx[0] = 20.0f;
            follower_dx[1] = 20.0f;
            follower_dy[0] = -11.0f;
            follower_dy[1] = 12.0f;
        } else if (game->player_facing == GAME_PLAYER_RIGHT) {
            follower_dx[0] = -20.0f;
            follower_dx[1] = -20.0f;
            follower_dy[0] = -11.0f;
            follower_dy[1] = 12.0f;
        }
        actors[count++] = (world_actor_draw){
            game->active_crew, base_ground_y, base_x, base_y
        };
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            if (index == game->active_crew) continue;
            actors[count++] = (world_actor_draw){
                index,
                base_ground_y +
                    (int)(follower_dy[follower] *
                          (float)CHUM_WORLD_POSITION_SCALE /
                          (float)WORLD_TILE_SIZE),
                base_x + follower_dx[follower],
                base_y + follower_dy[follower]
            };
            follower++;
        }
    }
    return count;
}

static void draw_scrolling_party_actor(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const world_actor_draw *actor)
{
    int crew_index;
    int runner_id;
    const chum_crew_member *member;
    bool down;
    ki_td_rgba8 sprite;
    if (!game || !actor || actor->crew_index < 0 ||
        actor->crew_index >= CHUM_CREW_COUNT)
        return;
    crew_index = actor->crew_index;
    runner_id = crew_runner_identity(game, crew_index);
    member = &game->crew[crew_index];
    down = member->hp <= 0 || member->stun >= member->max_stun ||
           member->runner_state == CHUM_RUNNER_INCAPACITATED;
    ki_td_soft_fill_ellipse(
        renderer, view, actor->foot_x,
        actor->foot_y + 1.0f, 8.0f, 3.0f,
        UINT32_C(0x030609), 0.66f);
    if (crew_index == game->active_crew)
        ki_td_soft_fill_ellipse(
            renderer, view, actor->foot_x,
            actor->foot_y, 10.0f, 4.0f,
            GAME_PROFILE.player, 0.34f);
    if (down ? actor_cell(
                   runner_id, game->player_facing,
                   PHYSICAL_ACTOR_DOWN, &sprite) :
               crew_world_cell(game, crew_index, &sprite)) {
        (void)draw_foot_anchored(
            renderer, view, &sprite,
            actor->foot_x, actor->foot_y,
            WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT,
            down ? 0.64f : 1.0f);
        draw_runner_identity_overlay(
            renderer, view, runner_id,
            actor->foot_x, actor->foot_y,
            down ? 0.48f : 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, actor->foot_x - 5.0f,
            actor->foot_y - 17.0f, 10.0f, 17.0f,
            crew_index == game->active_crew ?
                GAME_PROFILE.player : GAME_PROFILE.accent,
            down ? 0.64f : 1.0f);
        draw_runner_identity_overlay(
            renderer, view, runner_id,
            actor->foot_x, actor->foot_y,
            down ? 0.48f : 1.0f);
    }
}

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

_Static_assert(
    CHUM_WORLD_POSITION_SCALE % WORLD_TILE_SIZE == 0,
    "world depth keys require an integral fixed-unit pixel");

static int world_depth_key_for_pixel(int y)
{
    return y * (CHUM_WORLD_POSITION_SCALE / WORLD_TILE_SIZE);
}

static void push_world_depth_item(
    world_depth_item items[WORLD_DEPTH_ITEM_MAX], int *count,
    world_depth_item item)
{
    if (!items || !count || *count < 0 ||
        *count >= WORLD_DEPTH_ITEM_MAX)
        return;
    items[*count] = item;
    (*count)++;
}

static bool world_depth_item_before(
    const world_depth_item *first, const world_depth_item *second)
{
    if (first->ground_y != second->ground_y)
        return first->ground_y < second->ground_y;
    if (first->kind != second->kind)
        return first->kind < second->kind;
    return first->stable_key < second->stable_key;
}

static void sort_world_depth_items(
    world_depth_item items[WORLD_DEPTH_ITEM_MAX], int count)
{
    int index;
    for (index = 1; index < count; ++index) {
        world_depth_item item = items[index];
        int before = index;
        while (before > 0 &&
               world_depth_item_before(&item, &items[before - 1])) {
            items[before] = items[before - 1];
            before--;
        }
        items[before] = item;
    }
}

static int world_prop_ground_pixel(char tile, int y, bool null_market)
{
    int top = y * WORLD_TILE_SIZE;
    switch (tile) {
    case 'N': return top + 30;
    case 'T': return top + 27;
    case 'S': return top + 30;
    case 'V': return top + 28;
    case 'J': return top + 28;
    case 'E': return top + 29;
    case 'I': return top + 25;
    case 'P': return null_market ? top + 24 : -1;
    case 'c': return top + (null_market ? 30 : 24);
    default: return -1;
    }
}

static void collect_native_area_depth_items(
    const game_state *game, const chum_area *area,
    world_depth_item items[WORLD_DEPTH_ITEM_MAX], int *count)
{
    const native_area_landmark_profile *profile;
    int area_index;
    if (!game || !area) return;
    area_index = game->area_id;
    profile = native_area_landmark_profile_for(area, area_index);
    if (!profile) return;
    push_world_depth_item(
        items, count, (world_depth_item){
            world_depth_key_for_pixel(
                profile->signature_y +
                (int)LANDMARK_ART_CELL_HEIGHT - 4),
            WORLD_DEPTH_NATIVE_AREA, (uint32_t)(unsigned int)area_index,
            area_index, 0, profile->signature_x, profile->signature_y,
            0.0f, 0.0f, '\0'
        });
    if (area->kind == CHUM_AREA_EXTERIOR) {
        const native_district_landmark_profile *district_profile;
        int district = area->district_id;
        int resident_y;
        if (district < 0 || district >= CHUM_DISTRICT_COUNT) return;
        district_profile = &NATIVE_DISTRICT_LANDMARKS[district];
        if (district_profile->area_index != area_index) return;
        if (district > 0) {
            int first_cell =
                LANDMARK_EXTERIOR_CELL_START + (district - 1) * 2;
            push_world_depth_item(
                items, count, (world_depth_item){
                    world_depth_key_for_pixel(
                        district_profile->first_y +
                        (int)LANDMARK_ART_CELL_HEIGHT - 4),
                    WORLD_DEPTH_NATIVE_AREA,
                    (uint32_t)(unsigned int)first_cell,
                    first_cell, 0, district_profile->first_x,
                    district_profile->first_y, 0.0f, 0.0f, '\0'
                });
            push_world_depth_item(
                items, count, (world_depth_item){
                    world_depth_key_for_pixel(
                        district_profile->second_y +
                        (int)LANDMARK_ART_CELL_HEIGHT - 4),
                    WORLD_DEPTH_NATIVE_AREA,
                    (uint32_t)(unsigned int)(first_cell + 1),
                    first_cell + 1, 0, district_profile->second_x,
                    district_profile->second_y, 0.0f, 0.0f, '\0'
                });
        }
        resident_y =
            district_profile->resident_y + native_resident_bob(game);
        push_world_depth_item(
            items, count, (world_depth_item){
                world_depth_key_for_pixel(
                    resident_y + (int)LANDMARK_ART_CELL_HEIGHT - 4),
                WORLD_DEPTH_NATIVE_AREA,
                (uint32_t)(unsigned int)(
                    LANDMARK_RESIDENT_CELL_START + district),
                LANDMARK_RESIDENT_CELL_START + district, 0,
                district_profile->resident_x, resident_y,
                0.0f, 0.0f, '\0'
            });
    } else if (profile->story_cell >= LANDMARK_STORY_CELL_START) {
        push_world_depth_item(
            items, count, (world_depth_item){
                world_depth_key_for_pixel(
                    profile->story_y +
                    (int)LANDMARK_ART_CELL_HEIGHT - 4),
                WORLD_DEPTH_NATIVE_AREA,
                (uint32_t)(unsigned int)profile->story_cell,
                profile->story_cell, 0,
                profile->story_x, profile->story_y,
                0.0f, 0.0f, '\0'
            });
    }
}

static void collect_native_mission_depth_items(
    const game_state *game, const chum_area *area,
    world_depth_item items[WORLD_DEPTH_ITEM_MAX], int *count)
{
    const native_mission_site_profile *profile =
        native_mission_site_profile_for(area, game);
    int x[MISSION_SITE_ART_PARTS];
    int y[MISSION_SITE_ART_PARTS];
    int part;
    if (!profile) return;
    x[0] = profile->objective_x;
    y[0] = profile->objective_y;
    x[1] = profile->security_x;
    y[1] = profile->security_y;
    x[2] = profile->extraction_x;
    y[2] = profile->extraction_y;
    for (part = 0; part < MISSION_SITE_ART_PARTS; ++part)
        push_world_depth_item(
            items, count, (world_depth_item){
                world_depth_key_for_pixel(
                    y[part] + (int)MISSION_SITE_ART_CELL_HEIGHT - 4),
                WORLD_DEPTH_NATIVE_MISSION,
                (uint32_t)(unsigned int)(game->mission_id *
                                         MISSION_SITE_ART_PARTS + part),
                game->mission_id, part, x[part], y[part],
                0.0f, 0.0f, '\0'
            });
}

static void collect_null_market_depth_items(
    const game_state *game, const chum_area *area,
    world_depth_item items[WORLD_DEPTH_ITEM_MAX], int *count)
{
    static const int landmark_ground_y[] = {95, 155, 328};
    static const int story_ground_y[] = {184, 162, 254, 347};
    static const int resident_x[] = {176, 363, 464, 552};
    static const int resident_y[] = {184, 139, 279, 286};
    static const int resident_activity[] = {2, 1, 0, 3};
    int index;
    if (!game || !null_market_visual_area(area)) return;
    for (index = 0; index < 3; ++index)
        push_world_depth_item(
            items, count, (world_depth_item){
                world_depth_key_for_pixel(landmark_ground_y[index]),
                WORLD_DEPTH_NULL_LANDMARK,
                (uint32_t)(unsigned int)index,
                index, 0, 0, 0, 0.0f, 0.0f, '\0'
            });
    for (index = 0; index < 4; ++index) {
        push_world_depth_item(
            items, count, (world_depth_item){
                world_depth_key_for_pixel(story_ground_y[index]),
                WORLD_DEPTH_NULL_STORY_PROP,
                (uint32_t)(unsigned int)index,
                index, 0, 0, 0, 0.0f, 0.0f, '\0'
            });
        push_world_depth_item(
            items, count, (world_depth_item){
                world_depth_key_for_pixel(resident_y[index]),
                WORLD_DEPTH_NULL_RESIDENT,
                (uint32_t)(unsigned int)index,
                index, resident_activity[index], 0, 0,
                (float)resident_x[index], (float)resident_y[index], '\0'
            });
    }
}

static void collect_world_prop_depth_items(
    const chum_area *area,
    world_depth_item items[WORLD_DEPTH_ITEM_MAX], int *count)
{
    bool null_market = null_market_visual_area(area);
    int x;
    int y;
    for (y = 0; y < GAME_WORLD_ROWS; ++y) {
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
            char tile = visual_world_tile(area, x, y);
            int ground = world_prop_ground_pixel(tile, y, null_market);
            world_depth_kind kind = tile == 'N' ?
                WORLD_DEPTH_CONTACT : WORLD_DEPTH_PROP;
            if (ground < 0) continue;
            push_world_depth_item(
                items, count, (world_depth_item){
                    world_depth_key_for_pixel(ground), kind,
                    (uint32_t)(unsigned int)(y * GAME_WORLD_COLUMNS + x),
                    0, 0, x, y,
                    world_cell_center(x), (float)ground, tile
                });
        }
    }
}

static int collect_world_depth_items(
    const game_state *game, const chum_area *area,
    world_depth_item items[WORLD_DEPTH_ITEM_MAX])
{
    world_actor_draw actors[CHUM_CREW_COUNT];
    int actor_count;
    int count = 0;
    int index;
    if (!game || !area || !items) return 0;
    collect_native_area_depth_items(game, area, items, &count);
    collect_native_mission_depth_items(game, area, items, &count);
    collect_null_market_depth_items(game, area, items, &count);
    collect_world_prop_depth_items(area, items, &count);
    actor_count = collect_scrolling_party(game, actors);
    for (index = 0; index < actor_count; ++index)
        push_world_depth_item(
            items, &count, (world_depth_item){
                actors[index].ground_y, WORLD_DEPTH_CREW,
                (uint32_t)(unsigned int)actors[index].crew_index,
                actors[index].crew_index, 0, 0, 0,
                actors[index].foot_x, actors[index].foot_y, '\0'
            });
    if (game->mode == GAME_MODE_ENCOUNTER)
        for (index = 0; index < game->enemy_count; ++index)
            push_world_depth_item(
                items, &count, (world_depth_item){
                    game_enemy_encounter_position_y(game, index) +
                        CHUM_WORLD_ACTOR_FOOT_OFFSET_Y,
                    WORLD_DEPTH_ENEMY,
                    (uint32_t)(unsigned int)index,
                    index, 0, 0, 0,
                    enemy_encounter_center_x(game, index),
                    enemy_encounter_foot_y(game, index), '\0'
                });
    sort_world_depth_items(items, count);
    return count;
}

static void draw_null_market_container(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, int x, int y)
{
    float px = (float)(x * WORLD_TILE_SIZE);
    float py = (float)(y * WORLD_TILE_SIZE);
    ki_td_soft_fill_rect(
        renderer, view, px + 3.0f, py + 19.0f,
        26.0f, 11.0f, palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, px + 3.0f, py + 19.0f,
        26.0f, 2.0f, palette->wall_light, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, px + 7.0f, py + 22.0f,
        2.0f, 6.0f, palette->wall, 0.92f);
    ki_td_soft_fill_rect(
        renderer, view, px + 17.0f, py + 22.0f,
        2.0f, 6.0f, palette->wall, 0.92f);
    ki_td_soft_fill_rect(
        renderer, view, px + 25.0f, py + 22.0f,
        2.0f, 6.0f, palette->warm, 0.82f);
}

static void draw_static_world_depth_item(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const chum_area *area,
    const world_palette *palette, const world_depth_item *item)
{
    uint32_t phase = district_ambient_phase(game);
    if (!item) return;
    switch (item->kind) {
    case WORLD_DEPTH_NATIVE_AREA:
        draw_native_landmark_cell(
            renderer, view, item->index, item->x, item->y);
        break;
    case WORLD_DEPTH_NATIVE_MISSION:
        draw_native_mission_site_cell(
            renderer, view, item->index, item->detail,
            item->x, item->y);
        if (item->detail == 2 &&
            (game->extraction_ready || game->mission_phase >= 4)) {
            float left = (float)item->x;
            float top = (float)item->y;
            ki_td_soft_line(
                renderer, view,
                left + 20.0f, top + 6.0f,
                left + 32.0f, top + 12.0f,
                2.0f, GAME_PROFILE.accent, 1.0f);
            ki_td_soft_line(
                renderer, view,
                left + 32.0f, top + 12.0f,
                left + 44.0f, top + 6.0f,
                2.0f, GAME_PROFILE.accent, 1.0f);
        }
        break;
    case WORLD_DEPTH_NULL_LANDMARK:
        if (item->index == 0)
            draw_null_market_safehouse_landmark(
                renderer, view, palette, phase);
        else if (item->index == 1)
            draw_null_market_courier_landmark(
                renderer, view, palette, phase);
        else
            draw_null_market_ferry_landmark(
                renderer, view, palette, phase);
        break;
    case WORLD_DEPTH_NULL_STORY_PROP:
        draw_null_market_story_prop(
            renderer, view, palette, phase, item->index);
        break;
    case WORLD_DEPTH_PROP: {
        float cx = world_cell_center(item->x);
        float cy = world_cell_center(item->y);
        if (null_market_visual_area(area)) {
            if (item->tile == 'c')
                draw_null_market_container(
                    renderer, view, palette, item->x, item->y);
            else
                draw_null_market_semantic_prop(
                    renderer, view, area, palette, game,
                    item->tile, item->x, item->y, cx, cy);
        } else {
            draw_world_prop(
                renderer, view, area, palette, game,
                item->tile, item->x, item->y, cx, cy);
        }
        break;
    }
    case WORLD_DEPTH_NULL_RESIDENT:
        draw_null_market_resident(
            renderer, view, palette,
            item->foot_x, item->foot_y, item->detail, phase);
        break;
    case WORLD_DEPTH_CONTACT:
        draw_contact_actor(
            renderer, view, palette,
            item->foot_x, item->foot_y - 14.0f,
            area_actor_identity(game, area, item->x, item->y));
        break;
    case WORLD_DEPTH_CREW:
    case WORLD_DEPTH_ENEMY:
        break;
    }
}

static void draw_scrolling_world_depth_layer(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const chum_area *area,
    const world_palette *palette)
{
    world_depth_item items[WORLD_DEPTH_ITEM_MAX];
    int count = collect_world_depth_items(game, area, items);
    int index;
    for (index = 0; index < count; ++index) {
        const world_depth_item *item = &items[index];
        if (item->kind == WORLD_DEPTH_CREW) {
            world_actor_draw actor = {
                item->index, item->ground_y,
                item->foot_x, item->foot_y
            };
            draw_scrolling_party_actor(
                renderer, view, game, &actor);
        } else {
            draw_static_world_depth_item(
                renderer, view, game, area, palette, item);
        }
    }
}

static bool visual_open_floor(char tile)
{
    return tile != '#' && tile != 'D' && tile != '~';
}

static void draw_area_identity_layer(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const chum_area *area, const world_palette *palette)
{
    uint32_t area_seed;
    int district;
    int x;
    int y;
    if (!area) return;
    area_seed = text_visual_seed(area->id);
    district = area->district_id;
    if (district < 0 || district >= CHUM_DISTRICT_COUNT) district = 0;

    for (y = 0; y < GAME_WORLD_ROWS; ++y) {
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
            char tile = visual_world_tile(area, x, y);
            uint32_t noise;
            float px;
            float py;
            if (!visual_open_floor(tile)) continue;
            noise = world_visual_noise(
                x + (int)(area_seed & UINT32_C(31)),
                y + (int)((area_seed >> 5) & UINT32_C(31)),
                district);
            px = (float)(x * WORLD_TILE_SIZE);
            py = (float)(y * WORLD_TILE_SIZE);

            if (district == 0 &&
                noise % UINT32_C(9) == 0u) {
                ki_td_soft_fill_rect(
                    renderer, view, px + 6.0f, py + 8.0f,
                    9.0f, 4.0f, palette->warm, 0.42f);
                ki_td_soft_line(
                    renderer, view, px + 7.0f, py + 10.0f,
                    px + 13.0f, py + 10.0f, 1.0f,
                    palette->wall_shadow, 0.76f);
            } else if (district == 1 &&
                       noise % UINT32_C(6) == 0u) {
                ki_td_soft_line(
                    renderer, view, px + 2.0f, py + 24.0f,
                    px + 30.0f, py + 24.0f, 2.0f,
                    palette->accent, 0.42f);
                ki_td_soft_fill_rect(
                    renderer, view, px + 7.0f, py + 20.0f,
                    2.0f, 8.0f, palette->warm, 0.52f);
            } else if (district == 2 &&
                       noise % UINT32_C(7) == 0u) {
                ki_td_soft_fill_rect(
                    renderer, view, px + 5.0f, py + 5.0f,
                    8.0f, 8.0f, palette->wall_light, 0.32f);
                ki_td_soft_fill_rect(
                    renderer, view, px + 7.0f, py + 7.0f,
                    4.0f, 4.0f, palette->accent, 0.68f);
            } else if (district == 3 &&
                       noise % UINT32_C(6) == 0u) {
                ki_td_soft_fill_rect(
                    renderer, view, px + 7.0f, py + 9.0f,
                    18.0f, 10.0f, palette->wall_shadow, 0.82f);
                for (int slot = 0; slot < 4; ++slot)
                    ki_td_soft_line(
                        renderer, view,
                        px + 10.0f + (float)(slot * 4), py + 11.0f,
                        px + 10.0f + (float)(slot * 4), py + 17.0f,
                        1.0f, palette->wall_light, 0.62f);
            } else if (district == 4 &&
                       noise % UINT32_C(8) == 0u) {
                ki_td_soft_line(
                    renderer, view, px + 10.0f, py + 20.0f,
                    px + 16.0f, py + 12.0f, 2.0f,
                    palette->accent, 0.56f);
                ki_td_soft_line(
                    renderer, view, px + 16.0f, py + 12.0f,
                    px + 22.0f, py + 20.0f, 2.0f,
                    palette->accent, 0.56f);
            } else if (district == 5 &&
                       noise % UINT32_C(7) == 0u) {
                ki_td_soft_line(
                    renderer, view, px + 5.0f, py + 7.0f,
                    px + 14.0f, py + 14.0f, 1.0f,
                    palette->wall_shadow, 0.9f);
                ki_td_soft_line(
                    renderer, view, px + 14.0f, py + 14.0f,
                    px + 10.0f, py + 24.0f, 1.0f,
                    palette->wall_shadow, 0.9f);
                ki_td_soft_line(
                    renderer, view, px + 14.0f, py + 14.0f,
                    px + 23.0f, py + 17.0f, 1.0f,
                    palette->wall_shadow, 0.9f);
            } else if (district == 6 &&
                       noise % UINT32_C(8) == 0u) {
                ki_td_soft_line(
                    renderer, view, px + 7.0f, py + 8.0f,
                    px + 24.0f, py + 8.0f, 2.0f,
                    palette->warm, 0.48f);
                ki_td_soft_line(
                    renderer, view, px + 7.0f, py + 8.0f,
                    px + 7.0f, py + 15.0f, 2.0f,
                    palette->warm, 0.48f);
            } else if (district == 7 &&
                       noise % UINT32_C(5) == 0u) {
                ki_td_soft_line(
                    renderer, view, px + 5.0f, py + 25.0f,
                    px + 24.0f, py + 6.0f, 1.0f,
                    palette->accent, 0.34f);
                ki_td_soft_line(
                    renderer, view, px + 11.0f, py + 27.0f,
                    px + 28.0f, py + 10.0f, 1.0f,
                    palette->wall_light, 0.24f);
            }

            if (area->kind != CHUM_AREA_EXTERIOR) {
                if (visual_wall_at(area, x, y - 1)) {
                    ki_td_soft_fill_rect(
                        renderer, view, px + 3.0f, py + 2.0f,
                        26.0f, 2.0f, palette->wall_light, 0.5f);
                    ki_td_soft_fill_rect(
                        renderer, view,
                        px + 5.0f +
                            (float)((noise >> 12) % UINT32_C(18)),
                        py + 2.0f, 4.0f, 2.0f,
                        palette->accent, 0.86f);
                }
                if ((noise & UINT32_C(15)) == 0u) {
                    ki_td_soft_fill_circle(
                        renderer, view,
                        px + 6.0f +
                            (float)((noise >> 8) % UINT32_C(20)),
                        py + 7.0f +
                            (float)((noise >> 16) % UINT32_C(18)),
                        1.5f, palette->warm, 0.72f);
                }
            }
        }
    }

    if (area->entry_x >= 0 &&
        area->entry_x < GAME_WORLD_COLUMNS &&
        area->entry_y >= 0 &&
        area->entry_y < GAME_WORLD_ROWS) {
        float cx = world_cell_center(area->entry_x);
        float cy = world_cell_center(area->entry_y);
        ki_td_soft_line(
            renderer, view, cx - 8.0f, cy + 8.0f,
            cx, cy + 2.0f, 2.0f, palette->accent, 0.72f);
        ki_td_soft_line(
            renderer, view, cx, cy + 2.0f,
            cx + 8.0f, cy + 8.0f, 2.0f,
            palette->accent, 0.72f);
    }

    if (area->kind == CHUM_AREA_RESTRICTED_INTERIOR ||
        area->kind == CHUM_AREA_MISSION_INSTANCE) {
        for (y = 0; y < GAME_WORLD_ROWS; ++y)
            for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
                char tile = visual_world_tile(area, x, y);
                float px;
                float py;
                int stripe;
                if (tile != 'I' && tile != 'E' && tile != 'D')
                    continue;
                px = (float)(x * WORLD_TILE_SIZE);
                py = (float)(y * WORLD_TILE_SIZE);
                for (stripe = 0; stripe < 4; ++stripe)
                    ki_td_soft_line(
                        renderer, view,
                        px + 4.0f + (float)(stripe * 7),
                        py + 28.0f,
                        px + 9.0f + (float)(stripe * 7),
                        py + 23.0f, 2.0f,
                        stripe % 2 == 0 ?
                            palette->warm : palette->wall_shadow,
                        0.92f);
            }
    }
}

/*
 * CR-PRESENT-002 owns the scrolling camera. The origin is derived once,
 * here, so the interactive frame and the --world-scroll-test replay read
 * the same clamped whole-pixel value instead of two copies of the same
 * arithmetic; a duplicated route instrument could not observe a
 * regression in this function.
 */
static void scrolling_world_camera(
    const game_state *game, game_world_camera *camera)
{
    float world_width =
        (float)(GAME_WORLD_COLUMNS * WORLD_TILE_SIZE);
    float world_height =
        (float)(GAME_WORLD_ROWS * WORLD_TILE_SIZE);
    float focus_x =
        (float)game_player_world_position_x(game) *
        (float)WORLD_TILE_SIZE /
        (float)CHUM_WORLD_POSITION_SCALE;
    float focus_y =
        (float)game_player_world_position_y(game) *
        (float)WORLD_TILE_SIZE /
        (float)CHUM_WORLD_POSITION_SCALE;
    float camera_x = focus_x - (float)WORLD_VIEW_WIDTH * 0.5f;
    float camera_y = focus_y - (float)WORLD_VIEW_HEIGHT * 0.5f;
    float max_x = world_width - (float)WORLD_VIEW_WIDTH;
    float max_y = world_height - (float)WORLD_VIEW_HEIGHT;
    if (max_x < 0.0f) max_x = 0.0f;
    if (max_y < 0.0f) max_y = 0.0f;
    if (camera_x < 0.0f) camera_x = 0.0f;
    if (camera_y < 0.0f) camera_y = 0.0f;
    if (camera_x > max_x) camera_x = max_x;
    if (camera_y > max_y) camera_y = max_y;
    /* CR-PRESENT-002 requires clamped integer camera tracking. Subcell
       actor motion stays smooth, but the camera itself lands on whole
       logical pixels so scaled output can never sit on a half pixel.
       The clamped pre-floor value is published too, so an instrument can
       prove the floor is doing work instead of assuming it. */
    camera->clamped_x = camera_x;
    camera->clamped_y = camera_y;
    camera_x = floorf(camera_x);
    camera_y = floorf(camera_y);
    camera->origin_x = camera_x;
    camera->origin_y = camera_y;
    camera->world_width = GAME_WORLD_COLUMNS * WORLD_TILE_SIZE;
    camera->world_height = GAME_WORLD_ROWS * WORLD_TILE_SIZE;
    camera->view_width = WORLD_VIEW_WIDTH;
    camera->view_height = WORLD_VIEW_HEIGHT;
    camera->max_x = (int)max_x;
    camera->max_y = (int)max_y;
}

bool game_world_camera_sample(
    const game_state *game, game_world_camera *camera)
{
    if (!game || !camera) return false;
    memset(camera, 0, sizeof *camera);
    scrolling_world_camera(game, camera);
    return true;
}

static void configure_scrolling_world_view(
    ki_td_view *view, const game_state *game, int shake_x, int shake_y)
{
    game_world_camera camera;
    int offset_x;
    int offset_y;
    scrolling_world_camera(game, &camera);
    offset_x =
        -(int)floorf(camera.origin_x * view->scale + 0.5f) + shake_x;
    offset_y =
        -(int)floorf(camera.origin_y * view->scale + 0.5f) + shake_y;
    ki_td_view_set_offset(view, offset_x, offset_y);
}

static void draw_scrolling_world_environment(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    const chum_area *area = game_content_area(game->area_id);
    const world_palette *palette = palette_for_area(area);
    int district = area ? area->district_id : 0;
    int x;
    int y;
    for (y = 0; y < GAME_WORLD_ROWS; ++y) {
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
            char tile = visual_world_tile(area, x, y);
            if (!draw_district_environment_tile(
                    renderer, view, area, x, y, tile)) {
                draw_world_ground_cell(
                    renderer, view, palette, district, x, y);
                if (tile == '~')
                    draw_world_water_cell(
                        renderer, view, palette, game, x, y);
                if (tile == '#' || tile == 'D') {
                    draw_world_wall_cell(
                        renderer, view, area, palette, x, y);
                    if (tile == 'D')
                        draw_world_door(renderer, view, palette, x, y);
                }
            }
        }
    }
    draw_area_identity_layer(
        renderer, view, area, palette);
    draw_district_ambient_layer(
        renderer, view, area, game);
    draw_brine_visit_layer(
        renderer, view, area, palette, game);
    for (y = 0; y < GAME_WORLD_ROWS; ++y) {
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
            char tile = visual_world_tile(area, x, y);
            bool opportunity =
                contract_opportunity_at(game, area, x, y);
            float cx =
                (float)(x * WORLD_TILE_SIZE) +
                (float)WORLD_TILE_SIZE * 0.5f;
            float cy =
                (float)(y * WORLD_TILE_SIZE) +
                (float)WORLD_TILE_SIZE * 0.5f;
            if (world_prop_ground_pixel(
                    tile, y, null_market_visual_area(area)) < 0) {
                if (null_market_visual_area(area))
                    draw_null_market_semantic_prop(
                        renderer, view, area, palette, game,
                        tile, x, y, cx, cy);
                else
                    draw_world_prop(
                        renderer, view, area, palette, game,
                        tile, x, y, cx, cy);
            }
            if (opportunity) {
                if (game_contract_optional_complete(
                        &game->generated_contract)) {
                    ki_td_soft_fill_rect(
                        renderer, view, cx - 5.0f, cy - 16.0f,
                        10.0f, 10.0f, palette->wall_shadow, 1.0f);
                    ki_td_soft_line(
                        renderer, view, cx - 3.0f, cy - 11.0f,
                        cx - 1.0f, cy - 8.0f, 2.0f,
                        palette->accent, 1.0f);
                    ki_td_soft_line(
                        renderer, view, cx - 1.0f, cy - 8.0f,
                        cx + 4.0f, cy - 14.0f, 2.0f,
                        palette->accent, 1.0f);
                } else {
                    ki_td_soft_line(
                        renderer, view, cx, cy - 15.0f,
                        cx + 4.0f, cy - 11.0f, 2.0f,
                        palette->warm, 1.0f);
                    ki_td_soft_line(
                        renderer, view, cx + 4.0f, cy - 11.0f,
                        cx, cy - 7.0f, 2.0f,
                        palette->warm, 1.0f);
                    ki_td_soft_line(
                        renderer, view, cx, cy - 7.0f,
                        cx - 4.0f, cy - 11.0f, 2.0f,
                        palette->warm, 1.0f);
                    ki_td_soft_line(
                        renderer, view, cx - 4.0f, cy - 11.0f,
                        cx, cy - 15.0f, 2.0f,
                        palette->warm, 1.0f);
                }
            }
        }
    }
}

static void draw_noir_scene_grade(
    ki_td_soft_renderer *renderer, const ki_td_view *view)
{
    ki_td_soft_fill_rect(
        renderer, view, -2048.0f, -2048.0f,
        4096.0f, 4096.0f,
        UINT32_C(0x0b0e26), 0.34f);
}

static void draw_scrolling_world(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    const chum_area *area = game_content_area(game->area_id);
    const world_palette *palette = palette_for_area(area);
    draw_scrolling_world_environment(renderer, view, game);
    draw_scrolling_world_depth_layer(
        renderer, view, game, area, palette);
    draw_noir_scene_grade(renderer, view);
}

static void draw_compact_meter(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float x, float y, float width, int value, int maximum,
    uint32_t color)
{
    float ratio = maximum > 0 ? (float)value / (float)maximum : 0.0f;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    ki_td_soft_fill_rect(
        renderer, view, x, y, width, 4.0f,
        UINT32_C(0x0a0807), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, x + 1.0f, y + 1.0f,
        (width - 2.0f) * ratio, 2.0f, color, 1.0f);
}

static void draw_workstation_wrapped(
    sr_canvas *canvas, const ki_td_view *view,
    float x, float y, const char *source,
    size_t maximum_characters, int maximum_lines,
    float line_step, uint32_t color);

static void draw_bottom_message_bar(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char message[48];
    size_t length = strlen(game->message);
    size_t copy = length <= 36u ? length : 33u;
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 224.0f, 320.0f, 16.0f,
        UINT32_C(0x0e0b09), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 224.0f, 320.0f, 1.0f,
        GAME_PROFILE.wall, 1.0f);
    (void)memcpy(message, game->message, copy);
    if (length > 36u) {
        message[copy++] = '.';
        message[copy++] = '.';
        message[copy++] = '.';
    }
    message[copy] = '\0';
    text_at(
        canvas, view, 4.0f, 228.0f,
        message, GAME_PROFILE.text, 1);
    text_at(
        canvas, view, 262.0f, 228.0f,
        game->mode == GAME_MODE_MATRIX ?
        (controller_prompts(game) ? "PAD X CMD" : "KEY M MAP") :
        (controller_prompts(game) ? "PAD A ACT" : "KEY ENTER"),
        GAME_PROFILE.accent, 1);
}

static bool contract_needs_goal_hud(const chum_contract *contract)
{
    return contract &&
           (contract->state == CHUM_CONTRACT_ACTIVE ||
            contract->state == CHUM_CONTRACT_SUCCESS ||
            contract->state == CHUM_CONTRACT_PARTIAL ||
            contract->state == CHUM_CONTRACT_FAILURE ||
            contract->state == CHUM_CONTRACT_EXPIRED);
}

static void draw_active_goal_bar(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    const chum_contract *contract;
    const chum_run_family *family;
    const chum_run_template *template;
    const chum_mission *mission = NULL;
    const char *active_text = NULL;
    const char *name;
    const char *kind;
    const char *state;
    sr_canvas *canvas;
    char header[64];
    int goal_count;
    int completed = 0;
    int goal_index;
    bool story;
    if (!renderer || !view || !game) return;
    story = contract_needs_goal_hud(&game->story_contract);
    contract = story ? &game->story_contract : &game->generated_contract;
    if (!story && !contract_needs_goal_hud(contract)) return;
    family = game_content_run_family((int)contract->family);
    template = game_contract_template(contract);
    if (story) mission = game_content_mission(game->mission_id);
    name = story && mission ? mission->name :
        (template ? template->name : (family ? family->name : "UNKNOWN"));
    goal_count = game_contract_goal_count(game, contract);
    for (goal_index = 0; goal_index < goal_count; ++goal_index) {
        chum_goal_view goal;
        if (!game_contract_goal_view(
                game, contract, goal_index, &goal))
            continue;
        if (goal.status == CHUM_GOAL_SUCCESS)
            completed++;
        else if (!active_text && goal.status == CHUM_GOAL_STARTED)
            active_text = goal.text;
    }
    if (contract->state != CHUM_CONTRACT_ACTIVE)
        active_text = "Return to the terminal for settlement.";
    else if (!active_text)
        active_text = "Complete the remaining route objective.";
    kind = story ? "JOB" : "RUN";
    state = contract->state == CHUM_CONTRACT_ACTIVE ? "ACTIVE" : "SETTLE";
    (void)snprintf(
        header, sizeof header, "%s %.16s %-6s %d/%d",
        kind, name, state, completed, goal_count);
    canvas = ki_td_soft_canvas(renderer);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 187.0f, 256.0f, 37.0f,
        UINT32_C(0x071015), 0.96f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 187.0f, 256.0f, 1.0f,
        GAME_PROFILE.accent, 1.0f);
    text_at(
        canvas, view, 4.0f, 190.0f,
        header, GAME_PROFILE.accent, 1);
    draw_workstation_wrapped(
        canvas, view, 4.0f, 200.0f, active_text,
        60u, 2, 9.0f, GAME_PROFILE.text);
}

static void draw_world_party_rail(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    int index;
    ki_td_soft_fill_rect(
        renderer, view, 256.0f, 0.0f, 64.0f, 224.0f,
        UINT32_C(0x0d0b0a), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 256.0f, 0.0f, 2.0f, 224.0f,
        GAME_PROFILE.accent, 1.0f);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int runner_id = crew_runner_identity(game, index);
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        float top = (float)(index * 70);
        char name[12];
        char detail[24];
        int reserve = weapon && weapon->ammo_id >= 0 ?
            member->ammo[weapon->ammo_id] : 0;
        ki_td_rgba8 portrait;
        uint32_t border =
            index == game->active_crew ?
            GAME_PROFILE.player : UINT32_C(0x263640);
        ki_td_soft_fill_rect(
            renderer, view, 258.0f, top + 2.0f, 60.0f, 66.0f,
            UINT32_C(0x101b22), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 258.0f, top + 2.0f, 60.0f, 1.0f,
            border, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 258.0f, top + 67.0f, 60.0f, 1.0f,
            border, 1.0f);
        if (index == game->active_crew) {
            ki_td_soft_line(
                renderer, view, 312.0f, top + 6.0f,
                316.0f, top + 10.0f, 2.0f,
                GAME_PROFILE.text, 1.0f);
            ki_td_soft_line(
                renderer, view, 316.0f, top + 10.0f,
                312.0f, top + 14.0f, 2.0f,
                GAME_PROFILE.text, 1.0f);
        }
        (void)snprintf(
            name, sizeof name, "%.9s",
            game_crew_member_name(game, index));
        text_at(
            canvas, view, 260.0f, top + 5.0f,
            name, index == game->active_crew ?
            GAME_PROFILE.player : GAME_PROFILE.text, 1);
        if (portrait_cell(runner_id, 0, &portrait)) {
            ki_td_soft_rgba_resized(
                renderer, view, 260.0f, top + 16.0f,
                &portrait, 24, 24,
                member->runner_state == CHUM_RUNNER_INCAPACITATED ?
                    0.52f : 1.0f);
        }
        text_at(
            canvas, view, 286.0f, top + 15.0f,
            "H", GAME_PROFILE.text, 1);
        draw_compact_meter(
            renderer, view, 292.0f, top + 17.0f, 23.0f,
            member->hp, member->max_hp, UINT32_C(0xc44f52));
        text_at(
            canvas, view, 286.0f, top + 22.0f,
            "S", GAME_PROFILE.text, 1);
        draw_compact_meter(
            renderer, view, 292.0f, top + 24.0f, 23.0f,
            member->max_stun - member->stun, member->max_stun,
            UINT32_C(0x4aa8c4));
        (void)snprintf(
            detail, sizeof detail, "A%02d R%02d",
            member->weapon_ammo[member->weapon_id], reserve);
        text_at(
            canvas, view, 286.0f, top + 32.0f,
            detail, GAME_PROFILE.accent, 1);
        (void)snprintf(
            detail, sizeof detail, "E%d L%+d",
            member->edge, member->loyalty);
        draw_object_art(
            renderer, view, equipment_art_index(member->weapon_id),
            260.0f, top + 42.0f, 12, 12,
            member->runner_state == CHUM_RUNNER_INCAPACITATED ?
                0.42f : 0.92f);
        text_at(
            canvas, view, 274.0f, top + 45.0f,
            detail, GAME_PROFILE.wall, 1);
    }
    {
        char footer[24];
        if (game->mode == GAME_MODE_ENCOUNTER) {
            (void)snprintf(
                footer, sizeof footer, "%s R%02d A%d N%d",
                game->combat_paused ? "PAUSE" : "LIVE",
                game->combat_round, game->action_points,
                game->facility_noise);
            draw_compact_meter(
                renderer, view, 260.0f, 220.0f, 56.0f,
                (int)game->combat_cadence_ticks,
                (int)CHUM_COMBAT_CADENCE_TICKS,
                game->combat_paused ?
                    UINT32_C(0xe0ad53) : GAME_PROFILE.accent);
        } else {
            (void)snprintf(
                footer, sizeof footer, "C%04d D%02d",
                game->credits, game_campaign_day(game));
        }
        text_at(
            canvas, view, 260.0f, 213.0f,
            footer, GAME_PROFILE.accent, 1);
    }
    draw_active_goal_bar(renderer, view, game);
    draw_bottom_message_bar(renderer, view, game);
}

static void mask_outside_logical_frame(
    ki_td_soft_renderer *renderer, const ki_td_view *view)
{
    int left = view->origin_x;
    int top = view->origin_y;
    int right =
        left + (int)floorf(
            (float)view->logical_width * view->scale + 0.5f);
    int bottom =
        top + (int)floorf(
            (float)view->logical_height * view->scale + 0.5f);
    int width = ki_td_soft_width(renderer);
    int height = ki_td_soft_height(renderer);
    if (left > 0)
        ki_td_soft_fill_rect_px(
            renderer, 0.0f, 0.0f, (float)left, (float)height,
            GAME_PROFILE.background, 1.0f);
    if (right < width)
        ki_td_soft_fill_rect_px(
            renderer, (float)right, 0.0f,
            (float)(width - right), (float)height,
            GAME_PROFILE.background, 1.0f);
    if (top > 0)
        ki_td_soft_fill_rect_px(
            renderer, (float)left, 0.0f,
            (float)(right - left), (float)top,
            GAME_PROFILE.background, 1.0f);
    if (bottom < height)
        ki_td_soft_fill_rect_px(
            renderer, (float)left, (float)bottom,
            (float)(right - left), (float)(height - bottom),
            GAME_PROFILE.background, 1.0f);
}

static void draw_legacy_world_prop(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    char tile, bool opportunity, bool opportunity_complete,
    float px, float py)
{
    float cx = px + TILE_W * 0.5f;
    float cy = py + TILE_H * 0.5f;
    uint32_t ink = GAME_PROFILE.text;
    uint32_t accent = GAME_PROFILE.accent;
    switch (tile) {
    case 'N':
        ki_td_soft_fill_circle(
            renderer, view, cx, cy - 2.5f, 1.6f, ink, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 2.0f, cy - 0.5f,
            4.0f, 4.5f, accent, 1.0f);
        break;
    case 'T':
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.5f, cy - 3.5f,
            9.0f, 7.0f, ink, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.0f, cy - 2.0f,
            6.0f, 2.5f, accent, 1.0f);
        break;
    case 'S':
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.5f, cy - 4.0f,
            7.0f, 8.0f, ink, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx + 1.5f, cy, 0.8f, accent, 1.0f);
        break;
    case 'V':
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 3.0f,
            10.0f, 2.5f, accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.0f, cy,
            8.0f, 3.5f, ink, 1.0f);
        break;
    case 'J':
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.5f, cy - 3.0f,
            7.0f, 6.0f, ink, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 1.3f, accent, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 2.5f, cy + 1.5f,
            cx + 5.0f, cy + 4.0f, 1.0f, accent, 1.0f);
        break;
    case 'E':
        ki_td_soft_line(
            renderer, view, cx - 4.0f, cy,
            cx + 3.0f, cy, 1.5f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy - 3.0f,
            cx + 3.0f, cy, 1.5f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 3.0f, cy,
            cx, cy + 3.0f, 1.5f, ink, 1.0f);
        break;
    case 'I':
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.5f, cy - 3.0f,
            9.0f, 6.0f, ink, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.0f, cy - 1.5f,
            6.0f, 2.0f, accent, 1.0f);
        break;
    default:
        break;
    }
    if (!opportunity) return;
    if (opportunity_complete) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.0f, cy - 4.0f,
            8.0f, 8.0f, GAME_PROFILE.background, 0.94f);
        ki_td_soft_line(
            renderer, view, cx - 2.5f, cy,
            cx - 0.5f, cy + 2.0f, 1.3f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 0.5f, cy + 2.0f,
            cx + 3.0f, cy - 2.5f, 1.3f, ink, 1.0f);
    } else {
        ki_td_soft_line(
            renderer, view, cx, cy - 4.0f,
            cx + 4.0f, cy, 1.3f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 4.0f, cy,
            cx, cy + 4.0f, 1.3f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 4.0f,
            cx - 4.0f, cy, 1.3f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 4.0f, cy,
            cx, cy - 4.0f, 1.3f, ink, 1.0f);
    }
}

static void draw_legacy_world(ki_td_soft_renderer *renderer,
                              const ki_td_view *view,
                              const game_state *game)
{
    const chum_area *area = game_content_area(game->area_id);
    ki_td_cell_bounds visible = {
        0, 0, GAME_WORLD_COLUMNS, GAME_WORLD_ROWS
    };
    kilix_world_grid grid;
    kilix_world_td_layout layout;
    kilix_world_td_rect player_rect;
    bool have_player_rect;
    int x;
    int y;
    (void)ki_td_view_visible_cells(
        view, (ki_td_rect){0, 0, renderer->width, renderer->height},
        MAP_X, MAP_Y, (int)TILE_W, (int)TILE_H,
        GAME_WORLD_COLUMNS, GAME_WORLD_ROWS, 1, &visible);
    have_player_rect =
        kilix_world_grid_init(
            &grid, GAME_WORLD_COLUMNS, GAME_WORLD_ROWS, NULL,
            NULL, NULL, NULL) == KILIX_WORLD_OK &&
        kilix_world_td_layout_init(
            &layout, MAP_X, MAP_Y, TILE_W, TILE_H) &&
        kilix_world_td_cell_rect(
            &grid, &layout,
            (kilix_world_cell){
                (int32_t)game->player_x, (int32_t)game->player_y
            },
            0.0f, &player_rect) == KILIX_WORLD_OK;
    for (y = visible.first_row;
         y < visible.first_row + visible.row_count; ++y) {
        for (x = visible.first_column;
             x < visible.first_column + visible.column_count; ++x) {
            char tile = area->world[y][x];
            bool opportunity =
                contract_opportunity_at(game, area, x, y);
            uint32_t color = tile_color(tile);
            float alpha = tile == '.' ? 0.48f :
                          (tile == '#' ? 0.80f : 0.68f);
            float px = MAP_X + (float)x * TILE_W;
            float py = MAP_Y + (float)y * TILE_H;
            if (tile == 'N' &&
                ((game->dialogue_flags &
                  CHUM_DIALOGUE_COMPLETION_MASK) &
                 (UINT32_C(1) << (unsigned int)game->area_id)) != 0u)
                color = GAME_PROFILE.ground;
            if (tile == 'J' && game->mission_phase != 1)
                color = GAME_PROFILE.ground;
            if (tile == 'E' && !game->extraction_ready)
                color = GAME_PROFILE.wall;
            if (opportunity)
                color = game_contract_optional_complete(
                            &game->generated_contract) ?
                        GAME_PROFILE.player : GAME_PROFILE.accent;
            ki_td_soft_fill_rect(renderer, view, px, py,
                                 TILE_W - 1.0f, TILE_H - 1.0f,
                                 color, alpha);
            if (tile == 'N' || tile == 'T' || tile == 'S' ||
                tile == 'V' || tile == 'J' ||
                tile == 'E' || tile == 'I' || opportunity) {
                draw_legacy_world_prop(
                    renderer, view, tile, opportunity,
                    game_contract_optional_complete(
                        &game->generated_contract),
                    px, py);
            }
        }
    }
    {
        float px = have_player_rect ?
            player_rect.x + player_rect.width * 0.5f +
                (float)game->player_offset_x * TILE_W /
                (float)CHUM_WORLD_POSITION_SCALE :
            MAP_X + (float)game->player_x * TILE_W + TILE_W * 0.5f +
                (float)game->player_offset_x * TILE_W /
                (float)CHUM_WORLD_POSITION_SCALE;
        float py = have_player_rect ?
            player_rect.y + player_rect.height * 0.5f +
                (float)game->player_offset_y * TILE_H /
                (float)CHUM_WORLD_POSITION_SCALE :
            MAP_Y + (float)game->player_y * TILE_H + TILE_H * 0.5f +
                (float)game->player_offset_y * TILE_H /
                (float)CHUM_WORLD_POSITION_SCALE;
        ki_td_rgba8 rook;
        ki_td_soft_fill_ellipse(renderer, view, px, py + 5.0f,
                                7.0f, 2.5f, UINT32_C(0x05070c), 0.65f);
        if (!actor_cell(
                0, game->player_facing,
                physical_walk_state(
                    game,
                    game->walk_ticks > 0u &&
                        !game->cinematic_reduced_motion),
                &rook) ||
            !draw_foot_anchored(renderer, view, &rook, px, py + 5.0f,
                                22, 22, 1.0f))
            ki_td_soft_fill_circle(renderer, view, px, py,
                                   4.2f, GAME_PROFILE.player, 1.0f);
    }
}

static void draw_enemy_attack(ki_td_soft_renderer *renderer,
                              const ki_td_view *view,
                              const game_state *game)
{
    float source_x;
    float source_y;
    float target_x;
    float target_y;
    float progress;
    int elapsed;
    if (game->enemy_attack_ticks <= 0 ||
        game->cinematic_reduced_motion ||
        game->enemy_attack_actor < 0 ||
        game->enemy_attack_actor >= game->enemy_count ||
        game->enemy_attack_target < 0 ||
        game->enemy_attack_target >= CHUM_CREW_COUNT)
        return;
    source_x = enemy_encounter_center_x(
        game, game->enemy_attack_actor);
    source_y = enemy_encounter_center_y(
        game, game->enemy_attack_actor);
    target_x = crew_encounter_center_x(
        game, game->enemy_attack_target);
    target_y = crew_encounter_center_y(
        game, game->enemy_attack_target);
    elapsed = CHUM_ENEMY_ATTACK_TICKS - game->enemy_attack_ticks;
    progress = (float)(elapsed + 2) / 8.0f;
    if (progress > 1.0f) progress = 1.0f;
    ki_td_soft_line(renderer, view, source_x, source_y,
                    target_x, target_y, 3.0f,
                    UINT32_C(0x120711), 0.78f);
    ki_td_soft_line(renderer, view, source_x, source_y,
                    target_x, target_y, 1.5f,
                    UINT32_C(0xff6075), 0.94f);
    ki_td_soft_fill_circle(
        renderer, view,
        source_x + (target_x - source_x) * progress,
        source_y + (target_y - source_y) * progress,
        2.5f, UINT32_C(0xffd36a), 1.0f);
    ki_td_soft_fill_circle(renderer, view, target_x, target_y,
                           5.0f + (float)(elapsed % 3),
                           UINT32_C(0xff6075), 0.24f);
}

static void draw_target_anchored_tag(
    ki_td_soft_renderer *renderer, const ki_td_view *ui_view,
    const game_state *game, float world_x, float world_y,
    const char *label, uint32_t color)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    game_world_camera camera;
    char compact[40];
    size_t length;
    size_t copy;
    float anchor_x = world_x;
    float anchor_y = world_y;
    float width;
    float left;
    float top;
    if (!renderer || !ui_view || !game || !label) return;
    if (game->mode == GAME_MODE_WORLD ||
        game->mode == GAME_MODE_ENCOUNTER) {
        scrolling_world_camera(game, &camera);
        anchor_x -= camera.origin_x;
        anchor_y -= camera.origin_y;
    }
    length = strlen(label);
    copy = length <= 36u ? length : 33u;
    (void)memcpy(compact, label, copy);
    if (length > 36u) {
        compact[copy++] = '.';
        compact[copy++] = '.';
        compact[copy++] = '.';
    }
    compact[copy] = '\0';
    width = 6.0f + (float)copy * 6.0f;
    left = anchor_x - width * 0.5f;
    top = anchor_y - 34.0f;
    if (top < 2.0f) top = anchor_y + 8.0f;
    if (left < 2.0f) left = 2.0f;
    if (left + width > (float)WORLD_VIEW_WIDTH - 2.0f)
        left = (float)WORLD_VIEW_WIDTH - 2.0f - width;
    if (top > (float)WORLD_VIEW_HEIGHT - 13.0f)
        top = (float)WORLD_VIEW_HEIGHT - 13.0f;
    ki_td_soft_fill_rect(
        renderer, ui_view, left, top, width, 11.0f,
        GAME_PROFILE.background, 0.92f);
    ki_td_soft_fill_rect(
        renderer, ui_view, left, top, 2.0f, 11.0f,
        color, 1.0f);
    text_at(
        canvas, ui_view, left + 4.0f, top + 2.0f,
        compact, GAME_PROFILE.text, 1);
}

static void draw_special_feedback(
    ki_td_soft_renderer *renderer,
    const ki_td_view *world_view,
    const ki_td_view *ui_view,
    const game_state *game)
{
    const chum_special_feedback *feedback;
    sr_canvas *canvas;
    char label[64];
    float source_x = 0.0f;
    float source_y = 0.0f;
    float target_x = 0.0f;
    float target_y = 0.0f;
    bool have_source = false;
    bool have_target = false;
    bool reduced;
    int elapsed;
    if (!renderer || !world_view || !ui_view || !game ||
        game->special_feedback.ticks <= 0)
        return;
    feedback = &game->special_feedback;
    canvas = ki_td_soft_canvas(renderer);
    reduced = game->cinematic_reduced_motion != 0;
    elapsed = CHUM_SPECIAL_FEEDBACK_TICKS - feedback->ticks;

    if (game->mode == GAME_MODE_ENCOUNTER &&
        feedback->actor >= 0) {
        if (feedback->actor < CHUM_CREW_COUNT) {
            source_x = crew_encounter_center_x(game, feedback->actor);
            source_y = crew_encounter_center_y(game, feedback->actor);
            have_source = true;
        } else {
            int enemy_actor = feedback->actor - CHUM_CREW_COUNT;
            if (enemy_actor >= 0 && enemy_actor < game->enemy_count) {
                source_x = enemy_encounter_center_x(game, enemy_actor);
                source_y = enemy_encounter_center_y(game, enemy_actor);
                have_source = true;
            }
        }
        if (feedback->target >= 0 &&
            feedback->target < game->enemy_count) {
            target_x = enemy_encounter_center_x(
                game, feedback->target);
            target_y = enemy_encounter_center_y(
                game, feedback->target);
            have_target = true;
        }
    } else if (game->mode == GAME_MODE_MATRIX) {
        source_x = game->matrix_map_visible != 0 ?
            matrix_node_center_x(game->matrix_x) : 107.0f;
        source_y = game->matrix_map_visible != 0 ?
            matrix_node_center_y(game->matrix_y) : 116.0f;
        have_source = true;
    }

    if (feedback->kind == CHUM_SPECIAL_FEEDBACK_SPELL) {
        const char *comparison =
            feedback->outcome == CHUM_SPECIAL_RESISTED ? "<" : ">";
        const char *result =
            feedback->outcome == CHUM_SPECIAL_RESISTED ?
            "RESIST" : "APPLY";
        if (feedback->resistance > 0)
            (void)snprintf(
                label, sizeof label, "* F%d %s R%d D%d %s",
                feedback->force, comparison, feedback->resistance,
                feedback->drain, result);
        else
            (void)snprintf(
                label, sizeof label, "* F%d R-- D%d %s",
                feedback->force, feedback->drain, result);
        if (have_source) {
            ki_td_soft_fill_circle(
                renderer, world_view, source_x, source_y,
                6.5f, UINT32_C(0xa87dff), 0.28f);
            text_at(canvas, world_view, source_x - 2.0f, source_y - 4.0f,
                    "*", GAME_PROFILE.text, 1);
        }
        if (have_target &&
            feedback->outcome == CHUM_SPECIAL_RESISTED) {
            ki_td_soft_line(
                renderer, world_view,
                target_x - 4.0f, target_y - 4.0f,
                target_x + 4.0f, target_y + 4.0f,
                1.5f, GAME_PROFILE.text, 1.0f);
            ki_td_soft_line(
                renderer, world_view,
                target_x + 4.0f, target_y - 4.0f,
                target_x - 4.0f, target_y + 4.0f,
                1.5f, GAME_PROFILE.text, 1.0f);
        }
        if (!reduced && have_source) {
            float pulse = 8.0f + (float)(elapsed % 6);
            ki_td_soft_fill_circle(
                renderer, world_view, source_x, source_y,
                pulse, UINT32_C(0x8f6cff), 0.12f);
            if (have_target)
                ki_td_soft_line(
                    renderer, world_view,
                    source_x, source_y, target_x, target_y,
                    1.5f,
                    feedback->outcome == CHUM_SPECIAL_RESISTED ?
                    UINT32_C(0xf0d36b) : UINT32_C(0xb58cff),
                    0.84f);
        }
    } else if (
        feedback->kind == CHUM_SPECIAL_FEEDBACK_CYBERWARE) {
        const chum_equipment *equipment =
            game_content_equipment(feedback->source_id);
        (void)snprintf(
            label, sizeof label, "# %.12s +%d ACTIVE",
            equipment ? equipment->name : "AUGMENT",
            feedback->force);
        if (have_source) {
            ki_td_soft_fill_rect(
                renderer, world_view,
                source_x - 6.0f, source_y - 6.0f,
                12.0f, 12.0f, UINT32_C(0x37e4cf), 0.22f);
            text_at(canvas, world_view, source_x - 2.0f, source_y - 4.0f,
                    "#", GAME_PROFILE.text, 1);
            if (!reduced) {
                float pulse = 7.0f + (float)(elapsed % 5);
                ki_td_soft_fill_circle(
                    renderer, world_view, source_x, source_y,
                    pulse, UINT32_C(0x37e4cf), 0.13f);
            }
        }
    } else if (
        feedback->kind == CHUM_SPECIAL_FEEDBACK_COOLDOWN) {
        const chum_program_record *program =
            game_content_program(feedback->source_id);
        (void)snprintf(
            label, sizeof label, "@ %.10s CD%d %s",
            program ? program->name : "PROGRAM",
            feedback->cooldown,
            feedback->outcome == CHUM_SPECIAL_BLOCKED ?
            "WAIT" : "ARMED");
        if (have_source) {
            ki_td_soft_fill_rect(
                renderer, world_view,
                source_x - 7.0f, source_y - 7.0f,
                14.0f, 14.0f, UINT32_C(0xf0d36b), 0.18f);
            text_at(canvas, world_view, source_x - 2.0f, source_y - 4.0f,
                    "@", GAME_PROFILE.text, 1);
            if (!reduced)
                ki_td_soft_fill_circle(
                    renderer, world_view, source_x, source_y,
                    8.0f + (float)(elapsed % 4),
                    UINT32_C(0xf0d36b), 0.10f);
        }
    } else if (
        feedback->kind == CHUM_SPECIAL_FEEDBACK_IMPACT) {
        (void)snprintf(
            label, sizeof label, "! IMPACT %d VS A%d",
            feedback->force, feedback->resistance);
        if (have_source)
            ki_td_soft_fill_circle(
                renderer, world_view, source_x, source_y,
                5.0f, UINT32_C(0xffb14a), 0.18f);
        if (have_target) {
            float reach =
                reduced ? 6.0f : 6.0f + (float)(elapsed % 3);
            ki_td_soft_fill_circle(
                renderer, world_view, target_x, target_y,
                reach, UINT32_C(0xff5f6d), 0.20f);
            ki_td_soft_line(
                renderer, world_view,
                target_x - reach, target_y,
                target_x - 2.0f, target_y,
                1.5f, UINT32_C(0xffd36a), 1.0f);
            ki_td_soft_line(
                renderer, world_view,
                target_x + 2.0f, target_y,
                target_x + reach, target_y,
                1.5f, UINT32_C(0xffd36a), 1.0f);
            ki_td_soft_line(
                renderer, world_view,
                target_x, target_y - reach,
                target_x, target_y - 2.0f,
                1.5f, UINT32_C(0xffd36a), 1.0f);
            ki_td_soft_line(
                renderer, world_view,
                target_x, target_y + 2.0f,
                target_x, target_y + reach,
                1.5f, UINT32_C(0xffd36a), 1.0f);
            text_at(
                canvas, world_view,
                target_x - 2.0f, target_y - 4.0f,
                "!", GAME_PROFILE.text, 1);
        }
    } else if (
        feedback->kind == CHUM_SPECIAL_FEEDBACK_RELOAD) {
        (void)snprintf(
            label, sizeof label, "= RELOAD +%d READY",
            feedback->force);
        if (have_source) {
            int round;
            float shift =
                reduced ? 0.0f : (float)(elapsed % 4) * 0.5f;
            ki_td_soft_fill_rect(
                renderer, world_view,
                source_x - 8.0f, source_y - 12.0f,
                16.0f, 8.0f, UINT32_C(0x132029), 0.92f);
            for (round = 0; round < 3; ++round)
                ki_td_soft_fill_rect(
                    renderer, world_view,
                    source_x - 5.5f + (float)round * 4.0f,
                    source_y - 10.0f + shift,
                    2.0f, 4.0f, UINT32_C(0xf0d36b), 1.0f);
            text_at(
                canvas, world_view,
                source_x - 2.0f, source_y - 20.0f,
                "=", GAME_PROFILE.text, 1);
        }
    } else if (
        feedback->kind == CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL) {
        static const char *const directions[4] = {
            "UP", "RIGHT", "DOWN", "LEFT"
        };
        int direction = feedback->source_id;
        if (direction < 0 || direction >= 4) direction = 0;
        (void)snprintf(
            label, sizeof label, "> ROUTE %s",
            directions[direction]);
        if (have_source)
            text_at(
                canvas, world_view,
                source_x - 2.0f, source_y - 4.0f,
                ">", GAME_PROFILE.text, 1);
    } else if (
        feedback->kind == CHUM_SPECIAL_FEEDBACK_MATRIX_ICE) {
        static const char *const states[] = {
            "IDLE", "ENTRANCE", "ATTACK", "BLOCK"
        };
        int state = feedback->force;
        if (state < CHUM_MATRIX_VISUAL_IDLE ||
            state > CHUM_MATRIX_VISUAL_BLOCK)
            state = CHUM_MATRIX_VISUAL_IDLE;
        (void)snprintf(
            label, sizeof label, "! ICE %s",
            states[state]);
        text_at(
            canvas, world_view, 171.0f, 61.0f,
            "!", GAME_PROFILE.text, 1);
    } else {
        (void)snprintf(
            label, sizeof label, "+ SUPPORT %d RESTORE",
            feedback->force);
        if (have_source) {
            ki_td_soft_fill_circle(
                renderer, world_view, source_x, source_y,
                7.0f, UINT32_C(0x69f7b2), 0.18f);
            text_at(
                canvas, world_view,
                source_x - 2.0f, source_y - 4.0f,
                "+", GAME_PROFILE.text, 1);
        }
        if (have_target) {
            float radius =
                reduced ? 8.0f : 8.0f + (float)(elapsed % 4);
            ki_td_soft_fill_circle(
                renderer, world_view, target_x, target_y,
                radius, UINT32_C(0x69f7b2), 0.16f);
            ki_td_soft_line(
                renderer, world_view,
                target_x - 5.0f, target_y,
                target_x + 5.0f, target_y,
                2.0f, UINT32_C(0x69f7b2), 1.0f);
            ki_td_soft_line(
                renderer, world_view,
                target_x, target_y - 5.0f,
                target_x, target_y + 5.0f,
                2.0f, UINT32_C(0x69f7b2), 1.0f);
            if (!reduced && have_source)
                ki_td_soft_line(
                    renderer, world_view,
                    source_x, source_y, target_x, target_y,
                    1.5f, UINT32_C(0x69f7b2), 0.78f);
        }
    }
    if (game->mode != GAME_MODE_MATRIX ||
        game->matrix_map_visible == 0)
        draw_target_anchored_tag(
            renderer, ui_view, game,
            have_target ? target_x : source_x,
            have_target ? target_y : source_y,
            label, GAME_PROFILE.accent);
}

static bool feedback_crew_is_acting(
    const game_state *game, int crew_index)
{
    chum_special_feedback_kind kind;
    if (!game || game->special_feedback.ticks <= 0 ||
        game->special_feedback.actor != crew_index)
        return false;
    kind = game->special_feedback.kind;
    return kind == CHUM_SPECIAL_FEEDBACK_SPELL ||
           kind == CHUM_SPECIAL_FEEDBACK_CYBERWARE ||
           kind == CHUM_SPECIAL_FEEDBACK_IMPACT ||
           kind == CHUM_SPECIAL_FEEDBACK_RELOAD;
}

static bool feedback_enemy_is_acting(
    const game_state *game, int enemy_index)
{
    chum_special_feedback_kind kind;
    if (!game || game->special_feedback.ticks <= 0 ||
        game->special_feedback.actor != CHUM_CREW_COUNT + enemy_index)
        return false;
    kind = game->special_feedback.kind;
    return kind == CHUM_SPECIAL_FEEDBACK_RELOAD ||
           kind == CHUM_SPECIAL_FEEDBACK_SUPPORT;
}

static bool feedback_enemy_is_reacting(
    const game_state *game, int enemy_index)
{
    chum_special_feedback_kind kind;
    if (!game || game->special_feedback.ticks <= 0 ||
        game->special_feedback.target != enemy_index)
        return false;
    kind = game->special_feedback.kind;
    return kind == CHUM_SPECIAL_FEEDBACK_SPELL ||
           kind == CHUM_SPECIAL_FEEDBACK_CYBERWARE ||
           kind == CHUM_SPECIAL_FEEDBACK_IMPACT;
}

static void draw_encounter_retreat_marker(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, int x, int y)
{
    float cx = world_cell_center(x);
    float cy = world_cell_center(y);
    float pulse =
        game->cinematic_reduced_motion ?
        0.0f : (float)((game->tick / UINT32_C(4)) % UINT32_C(4));
    uint32_t color = UINT32_C(0x69f7b2);
    ki_td_soft_fill_ellipse(
        renderer, view, cx, cy + 9.0f,
        10.0f + pulse, 4.0f + pulse * 0.25f,
        color, 0.17f);
    ki_td_soft_line(
        renderer, view, cx - 8.0f - pulse, cy - 4.0f,
        cx - 3.0f, cy, 2.0f, color, 0.94f);
    ki_td_soft_line(
        renderer, view, cx - 3.0f, cy,
        cx - 8.0f - pulse, cy + 4.0f,
        2.0f, color, 0.94f);
    ki_td_soft_line(
        renderer, view, cx + 8.0f + pulse, cy - 4.0f,
        cx + 3.0f, cy, 2.0f, color, 0.94f);
    ki_td_soft_line(
        renderer, view, cx + 3.0f, cy,
        cx + 8.0f + pulse, cy + 4.0f,
        2.0f, color, 0.94f);
}

static void draw_encounter_retreat_routes(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const chum_area *area)
{
    bool marked[GAME_WORLD_ROWS][GAME_WORLD_COLUMNS] = {{false}};
    size_t action_index;
    int x;
    int y;
    if (!renderer || !view || !game || !area) return;
    for (action_index = 0u;
         action_index < area->action_count; ++action_index) {
        const chum_area_action *action = &area->actions[action_index];
        if (action->trigger != CHUM_AREA_TRIGGER_STEP ||
            action->effect != CHUM_AREA_EFFECT_TRAVEL ||
            action->x < 0 || action->x >= GAME_WORLD_COLUMNS ||
            action->y < 0 || action->y >= GAME_WORLD_ROWS)
            continue;
        marked[action->y][action->x] = true;
    }
    for (y = 0; y < GAME_WORLD_ROWS; ++y)
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
            char tile = area->world[y][x];
            if (!marked[y][x] && tile != '<' && tile != '>')
                continue;
            draw_encounter_retreat_marker(
                renderer, view, game, x, y);
        }
}

static void draw_actor_vital_bar(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float center_x, float top_y, int current, int maximum,
    uint32_t color)
{
    float fill;
    if (maximum <= 0) return;
    if (current < 0) current = 0;
    if (current > maximum) current = maximum;
    fill = 16.0f * (float)current / (float)maximum;
    ki_td_soft_fill_rect(
        renderer, view, center_x - 9.0f, top_y - 1.0f,
        18.0f, 4.0f, UINT32_C(0x05080b), 0.9f);
    ki_td_soft_fill_rect(
        renderer, view, center_x - 8.0f, top_y,
        16.0f, 2.0f, UINT32_C(0x263039), 1.0f);
    if (fill > 0.0f)
        ki_td_soft_fill_rect(
            renderer, view, center_x - 8.0f, top_y,
            fill, 2.0f, color, 1.0f);
}

static game_player_facing encounter_crew_direction(
    const game_state *game, int crew_index)
{
    int offset_x = game->encounter_crew_offset_x[crew_index];
    int offset_y = game->encounter_crew_offset_y[crew_index];
    game_player_facing fallback = game->player_facing;
    int target = game->target_enemy;
    if (crew_index == game->active_crew && game->walk_ticks > 0u)
        return game->player_facing;
    if (offset_x != 0 || offset_y != 0)
        return physical_direction_from_delta(
            (float)-offset_x, (float)-offset_y, fallback);
    if (game->standard_attack_actor == crew_index &&
        game->standard_attack_target >= 0 &&
        game->standard_attack_target < game->enemy_count)
        target = game->standard_attack_target;
    if (game->standard_aim_actor == crew_index &&
        game->standard_aim_target >= 0 &&
        game->standard_aim_target < game->enemy_count)
        target = game->standard_aim_target;
    if (game->special_feedback.ticks > 0 &&
        game->special_feedback.actor == crew_index &&
        game->special_feedback.target >= 0 &&
        game->special_feedback.target < game->enemy_count)
        target = game->special_feedback.target;
    if (game->enemy_attack_ticks > 0 &&
        game->enemy_attack_target == crew_index &&
        game->enemy_attack_actor >= 0 &&
        game->enemy_attack_actor < game->enemy_count)
        target = game->enemy_attack_actor;
    if (target >= 0 && target < game->enemy_count)
        return physical_direction_from_delta(
            enemy_encounter_center_x(game, target) -
                crew_encounter_center_x(game, crew_index),
            enemy_encounter_center_y(game, target) -
                crew_encounter_center_y(game, crew_index),
            fallback);
    return fallback;
}

static physical_actor_state encounter_crew_state(
    const game_state *game, int crew_index, bool down, bool hurt)
{
    bool moving =
        game->encounter_crew_offset_x[crew_index] != 0 ||
        game->encounter_crew_offset_y[crew_index] != 0 ||
        (crew_index == game->active_crew && game->walk_ticks > 0u);
    if (down) return PHYSICAL_ACTOR_DOWN;
    if (hurt) return PHYSICAL_ACTOR_HIT;
    if (game->special_feedback.ticks > 0 &&
        game->special_feedback.actor == crew_index) {
        if (game->special_feedback.kind ==
                CHUM_SPECIAL_FEEDBACK_RELOAD)
            return PHYSICAL_ACTOR_RELOAD;
        if (game->special_feedback.kind ==
                CHUM_SPECIAL_FEEDBACK_SUPPORT ||
            (game->special_feedback.kind ==
                 CHUM_SPECIAL_FEEDBACK_SPELL &&
             game->special_feedback.target < 0))
            return PHYSICAL_ACTOR_SUPPORT;
        if (feedback_crew_is_acting(game, crew_index))
            return PHYSICAL_ACTOR_ACTION;
    }
    if (game->standard_attack_ticks > 0 &&
        game->standard_attack_actor == crew_index)
        return PHYSICAL_ACTOR_ACTION;
    if (game->standard_aim_actor == crew_index)
        return PHYSICAL_ACTOR_AIM;
    return physical_walk_state(game, moving);
}

static game_player_facing encounter_enemy_direction(
    const game_state *game, int enemy_index)
{
    int offset_x = game->encounter_enemy_offset_x[enemy_index];
    int offset_y = game->encounter_enemy_offset_y[enemy_index];
    int target = game->active_crew;
    if (offset_x != 0 || offset_y != 0)
        return physical_direction_from_delta(
            (float)-offset_x, (float)-offset_y, GAME_PLAYER_LEFT);
    if (game->enemy_attack_ticks > 0 &&
        game->enemy_attack_actor == enemy_index &&
        game->enemy_attack_target >= 0 &&
        game->enemy_attack_target < CHUM_CREW_COUNT)
        target = game->enemy_attack_target;
    if (game->special_feedback.ticks > 0 &&
        game->special_feedback.actor ==
            CHUM_CREW_COUNT + enemy_index &&
        game->special_feedback.target >= 0 &&
        game->special_feedback.target < game->enemy_count &&
        game->special_feedback.target != enemy_index)
        return physical_direction_from_delta(
            enemy_encounter_center_x(
                game, game->special_feedback.target) -
                enemy_encounter_center_x(game, enemy_index),
            enemy_encounter_center_y(
                game, game->special_feedback.target) -
                enemy_encounter_center_y(game, enemy_index),
            GAME_PLAYER_LEFT);
    if (game->special_feedback.ticks > 0 &&
        game->special_feedback.target == enemy_index &&
        game->special_feedback.actor >= 0 &&
        game->special_feedback.actor < CHUM_CREW_COUNT)
        target = game->special_feedback.actor;
    if (target >= 0 && target < CHUM_CREW_COUNT)
        return physical_direction_from_delta(
            crew_encounter_center_x(game, target) -
                enemy_encounter_center_x(game, enemy_index),
            crew_encounter_center_y(game, target) -
                enemy_encounter_center_y(game, enemy_index),
            GAME_PLAYER_LEFT);
    return GAME_PLAYER_LEFT;
}

static physical_actor_state encounter_enemy_state(
    const game_state *game, int enemy_index,
    bool down, bool surrendered)
{
    bool moving =
        game->encounter_enemy_offset_x[enemy_index] != 0 ||
        game->encounter_enemy_offset_y[enemy_index] != 0;
    if (down || surrendered) return PHYSICAL_ACTOR_DOWN;
    if (feedback_enemy_is_reacting(game, enemy_index))
        return PHYSICAL_ACTOR_HIT;
    if (feedback_enemy_is_acting(game, enemy_index)) {
        if (game->special_feedback.kind ==
                CHUM_SPECIAL_FEEDBACK_RELOAD)
            return PHYSICAL_ACTOR_RELOAD;
        return PHYSICAL_ACTOR_SUPPORT;
    }
    if (!game->cinematic_reduced_motion &&
        game->enemy_attack_ticks > 0 &&
        game->enemy_attack_actor == enemy_index) {
        int elapsed =
            CHUM_ENEMY_ATTACK_TICKS - game->enemy_attack_ticks;
        return elapsed < CHUM_ENEMY_ATTACK_TICKS / 2 ?
            PHYSICAL_ACTOR_ACTION : PHYSICAL_ACTOR_AIM;
    }
    if (game->enemies[enemy_index].status == CHUM_STATUS_JAMMED)
        return PHYSICAL_ACTOR_RELOAD;
    return physical_walk_state(game, moving);
}

static void draw_enemy_role_overlay(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    chum_enemy_ai ai, const world_palette *palette,
    float foot_x, float foot_y, float alpha)
{
    uint32_t color =
        ai == CHUM_AI_ADEPT ? UINT32_C(0xbd84ff) :
        (ai == CHUM_AI_MATRIX_LINKED ?
         UINT32_C(0x55d8e6) : GAME_PROFILE.enemy);
    switch (ai) {
    case CHUM_AI_ASSAULT:
        ki_td_soft_line(
            renderer, view, foot_x - 8.0f, foot_y - 18.0f,
            foot_x - 2.0f, foot_y - 13.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 8.0f, foot_y - 18.0f,
            foot_x + 2.0f, foot_y - 13.0f,
            2.0f, color, alpha);
        break;
    case CHUM_AI_RANGED:
        ki_td_soft_line(
            renderer, view, foot_x - 5.0f, foot_y - 13.0f,
            foot_x + 12.0f, foot_y - 17.0f,
            2.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 9.0f, foot_y - 19.0f,
            5.0f, 3.0f, color, alpha);
        break;
    case CHUM_AI_COVER:
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 11.0f, foot_y - 19.0f,
            7.0f, 16.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 9.0f, foot_y - 16.0f,
            3.0f, 10.0f, palette->wall_shadow, alpha);
        break;
    case CHUM_AI_HUNTER:
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 6.0f, foot_y - 23.0f,
            12.0f, 2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x - 5.0f, foot_y - 24.0f,
            foot_x - 8.0f, foot_y - 28.0f,
            1.5f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 5.0f, foot_y - 24.0f,
            foot_x + 8.0f, foot_y - 28.0f,
            1.5f, color, alpha);
        break;
    case CHUM_AI_SENTRY:
        ki_td_soft_line(
            renderer, view, foot_x, foot_y - 24.0f,
            foot_x, foot_y - 31.0f,
            1.5f, color, alpha);
        ki_td_soft_fill_circle(
            renderer, view, foot_x, foot_y - 32.0f,
            2.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 7.0f, foot_y - 12.0f,
            14.0f, 2.0f, color, alpha);
        break;
    case CHUM_AI_SUPPORT:
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 5.0f, foot_y - 16.0f,
            10.0f, 3.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 1.5f, foot_y - 19.5f,
            3.0f, 10.0f, color, alpha);
        break;
    case CHUM_AI_BREACHER:
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 11.0f, foot_y - 21.0f,
            8.0f, 7.0f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 3.0f, foot_y - 21.0f,
            8.0f, 7.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 6.0f, foot_y - 12.0f,
            foot_x + 11.0f, foot_y - 3.0f,
            3.0f, color, alpha);
        break;
    case CHUM_AI_SUPPRESSOR:
        ki_td_soft_line(
            renderer, view, foot_x - 6.0f, foot_y - 14.0f,
            foot_x + 14.0f, foot_y - 14.0f,
            3.0f, color, alpha);
        ki_td_soft_fill_circle(
            renderer, view, foot_x + 14.0f, foot_y - 14.0f,
            2.5f, color, alpha);
        ki_td_soft_fill_rect(
            renderer, view, foot_x - 7.0f, foot_y - 9.0f,
            14.0f, 2.0f, color, alpha);
        break;
    case CHUM_AI_CONTROLLER:
        ki_td_soft_fill_circle(
            renderer, view, foot_x, foot_y - 24.0f,
            8.0f, color, alpha * 0.36f);
        ki_td_soft_line(
            renderer, view, foot_x - 5.0f, foot_y - 25.0f,
            foot_x - 8.0f, foot_y - 31.0f,
            1.5f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 5.0f, foot_y - 25.0f,
            foot_x + 8.0f, foot_y - 31.0f,
            1.5f, color, alpha);
        break;
    case CHUM_AI_SABOTEUR:
        ki_td_soft_fill_rect(
            renderer, view, foot_x + 4.0f, foot_y - 15.0f,
            7.0f, 9.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 7.0f, foot_y - 7.0f,
            foot_x + 12.0f, foot_y - 2.0f,
            1.5f, color, alpha);
        ki_td_soft_fill_circle(
            renderer, view, foot_x + 13.0f, foot_y - 1.0f,
            2.0f, color, alpha);
        break;
    case CHUM_AI_ADEPT:
        ki_td_soft_fill_ellipse(
            renderer, view, foot_x, foot_y - 13.0f,
            10.0f, 16.0f, color, alpha * 0.22f);
        ki_td_soft_fill_circle(
            renderer, view, foot_x - 9.0f, foot_y - 11.0f,
            2.0f, color, alpha);
        ki_td_soft_fill_circle(
            renderer, view, foot_x + 9.0f, foot_y - 11.0f,
            2.0f, color, alpha);
        break;
    case CHUM_AI_MATRIX_LINKED:
        ki_td_soft_line(
            renderer, view, foot_x, foot_y - 29.0f,
            foot_x + 5.0f, foot_y - 24.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x + 5.0f, foot_y - 24.0f,
            foot_x, foot_y - 19.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x, foot_y - 19.0f,
            foot_x - 5.0f, foot_y - 24.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x - 5.0f, foot_y - 24.0f,
            foot_x, foot_y - 29.0f,
            2.0f, color, alpha);
        ki_td_soft_line(
            renderer, view, foot_x, foot_y - 19.0f,
            foot_x, foot_y - 8.0f,
            1.5f, color, alpha);
        break;
    }
}

static void draw_tactical_crew_actor(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, int index)
{
    const chum_crew_member *member;
    int runner_id;
    float px;
    float py;
    float recoil_x;
    float recoil_y;
    ki_td_rgba8 operative;
    game_player_facing direction;
    physical_actor_state state;
    bool hurt;
    bool down;
    if (!game || index < 0 || index >= CHUM_CREW_COUNT) return;
    member = &game->crew[index];
    runner_id = crew_runner_identity(game, index);
    hurt = !game->cinematic_reduced_motion &&
           game->enemy_attack_ticks > 0 &&
           game->enemy_attack_target == index;
    down = member->hp <= 0 || member->stun >= member->max_stun ||
           member->runner_state == CHUM_RUNNER_INCAPACITATED;
    direction = encounter_crew_direction(game, index);
    state = encounter_crew_state(game, index, down, hurt);
    px = crew_encounter_center_x(game, index);
    py = crew_encounter_foot_y(game, index);
    standard_attack_recoil_offset(
        game, index, &recoil_x, &recoil_y);
    ki_td_soft_fill_ellipse(
        renderer, view, px, py + 1.0f,
        7.5f, 2.5f, UINT32_C(0x030609), 0.62f);
    if (index == game->active_crew) {
        ki_td_soft_line(
            renderer, view, px - 4.0f, py - 27.0f,
            px, py - 23.0f, 2.0f, GAME_PROFILE.text, 1.0f);
        ki_td_soft_line(
            renderer, view, px, py - 23.0f,
            px + 4.0f, py - 27.0f, 2.0f,
            GAME_PROFILE.text, 1.0f);
    }
    if (down) {
        if (actor_cell(
                runner_id, direction,
                PHYSICAL_ACTOR_DOWN, &operative)) {
            (void)draw_foot_anchored(
                renderer, view, &operative, px, py + 3.0f,
                WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT, 0.72f);
            draw_runner_identity_overlay(
                renderer, view, runner_id, px, py + 3.0f, 0.52f);
        }
        return;
    }
    if (member->sustained_spell >= 0)
        ki_td_soft_fill_ellipse(
            renderer, view, px, py - 7.0f,
            8.5f, 13.0f, UINT32_C(0x8f6cff), 0.24f);
    if (member->sustained_spell >= 0)
        draw_object_art(
            renderer, view,
            spell_art_index(member->sustained_spell),
            px - 5.0f, py - 43.0f, 10, 10, 0.96f);
    (void)actor_cell(runner_id, direction, state, &operative);
    if (ki_td_rgba8_is_valid(&operative)) {
        (void)draw_foot_anchored(
            renderer, view, &operative,
            px + recoil_x, py + recoil_y,
            WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT, 1.0f);
        draw_runner_identity_overlay(
            renderer, view, runner_id,
            px + recoil_x, py + recoil_y, 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view,
            px - 5.0f + recoil_x, py - 18.0f + recoil_y,
            10.0f, 18.0f,
            index == game->active_crew ?
            GAME_PROFILE.player : GAME_PROFILE.accent, 1.0f);
        draw_runner_identity_overlay(
            renderer, view, runner_id,
            px + recoil_x, py + recoil_y, 1.0f);
    }
    if (index == game->active_crew || hurt ||
        member->hp < member->max_hp)
        draw_actor_vital_bar(
            renderer, view, px, py - 31.0f,
            member->hp, member->max_hp,
            runner_identity_color(runner_id));
}

static void draw_tactical_enemy_actor(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const world_palette *palette, int index)
{
    const chum_enemy *enemy;
    float px;
    float py;
    float actor_alpha;
    game_player_facing direction;
    physical_actor_state state;
    bool down;
    bool surrendered;
    ki_td_rgba8 hostile;
    const chum_enemy_archetype *archetype;
    int visual_row;
    if (!game || index < 0 || index >= game->enemy_count) return;
    enemy = &game->enemies[index];
    px = enemy_encounter_center_x(game, index);
    py = enemy_encounter_foot_y(game, index);
    down = enemy->hp <= 0;
    surrendered = enemy->surrendered != 0;
    direction = encounter_enemy_direction(game, index);
    state = encounter_enemy_state(game, index, down, surrendered);
    actor_alpha = down ? 0.68f : (surrendered ? 0.58f : 1.0f);
    ki_td_soft_fill_ellipse(
        renderer, view, px, py + 1.0f,
        down ? 9.0f : 7.5f, down ? 3.0f : 2.5f,
        UINT32_C(0x030609), down ? 0.78f : 0.62f);
    if (index == game->target_enemy && !down) {
        ki_td_soft_line(
            renderer, view, px - 8.0f, py - 20.0f,
            px - 3.0f, py - 20.0f, 1.5f,
            GAME_PROFILE.enemy, 1.0f);
        ki_td_soft_line(
            renderer, view, px - 8.0f, py - 20.0f,
            px - 8.0f, py - 15.0f, 1.5f,
            GAME_PROFILE.enemy, 1.0f);
        ki_td_soft_line(
            renderer, view, px + 8.0f, py - 20.0f,
            px + 3.0f, py - 20.0f, 1.5f,
            GAME_PROFILE.enemy, 1.0f);
        ki_td_soft_line(
            renderer, view, px + 8.0f, py - 20.0f,
            px + 8.0f, py - 15.0f, 1.5f,
            GAME_PROFILE.enemy, 1.0f);
    }
    archetype = game_content_enemy(enemy->archetype);
    visual_row = archetype ? (int)archetype->ai : 0;
    if (hostile_cell(visual_row, direction, state, &hostile)) {
        (void)draw_foot_anchored(
            renderer, view, &hostile,
            px, down ? py + 2.0f : py,
            WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT, actor_alpha);
        if (archetype && !down)
            draw_enemy_role_overlay(
                renderer, view, archetype->ai,
                palette, px, py, surrendered ? 0.48f : 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, px - 4.0f, py - 18.0f,
            index == game->target_enemy ? 9.0f : 7.0f, 18.0f,
            index == game->target_enemy ? GAME_PROFILE.enemy :
                                          UINT32_C(0xa82d5b),
            actor_alpha);
    }
    if (index == game->target_enemy || enemy->hp < enemy->max_hp)
        draw_actor_vital_bar(
            renderer, view, px, py - 31.0f,
            enemy->hp, enemy->max_hp, GAME_PROFILE.enemy);
    if (!down && enemy->status != CHUM_STATUS_CLEAR)
        draw_object_art(
            renderer, view, status_art_index(enemy->status),
            px - 5.0f, py - 43.0f, 10, 10,
            surrendered ? 0.48f : 0.96f);
}

static void draw_tactical_world_depth_layer(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const chum_area *area,
    const world_palette *palette)
{
    world_depth_item items[WORLD_DEPTH_ITEM_MAX];
    int count = collect_world_depth_items(game, area, items);
    int index;
    for (index = 0; index < count; ++index) {
        const world_depth_item *item = &items[index];
        if (item->kind == WORLD_DEPTH_CREW)
            draw_tactical_crew_actor(
                renderer, view, game, item->index);
        else if (item->kind == WORLD_DEPTH_ENEMY)
            draw_tactical_enemy_actor(
                renderer, view, game, palette, item->index);
        else
            draw_static_world_depth_item(
                renderer, view, game, area, palette, item);
    }
}

static void draw_tactical(ki_td_soft_renderer *renderer,
                          const ki_td_view *world_view,
                          const ki_td_view *ui_view,
                          const game_state *game)
{
    const chum_area *area = game_content_area(game->area_id);
    const world_palette *palette = palette_for_area(area);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    chum_shot_preview aim_preview = {0};
    char label[96];
    bool has_aim_preview = false;
    draw_scrolling_world_environment(renderer, world_view, game);
    draw_encounter_retreat_routes(
        renderer, world_view, game, area);
    if (game->standard_aim_actor >= 0 &&
        game->standard_aim_actor < CHUM_CREW_COUNT &&
        game->standard_aim_target >= 0 &&
        game->standard_aim_target < game->enemy_count) {
        float aim_x = crew_encounter_center_x(
            game, game->standard_aim_actor);
        float aim_y = crew_encounter_center_y(
            game, game->standard_aim_actor);
        float target_x = enemy_encounter_center_x(
            game, game->standard_aim_target);
        float target_y = enemy_encounter_center_y(
            game, game->standard_aim_target);
        uint32_t aim_color;
        has_aim_preview = game_standard_attack_preview(
            game, game->standard_aim_actor,
            game->standard_aim_target, &aim_preview);
        aim_color = has_aim_preview && aim_preview.can_fire ?
                    UINT32_C(0x69f7b2) :
                    (has_aim_preview && aim_preview.line_of_sight ?
                     UINT32_C(0xffc85b) : UINT32_C(0xff6f6f));
        ki_td_soft_line(renderer, world_view, aim_x, aim_y,
                        target_x, target_y, 1.0f,
                        aim_color, 0.78f);
        ki_td_soft_fill_circle(renderer, world_view, target_x, target_y,
                               7.0f, aim_color, 0.22f);
        ki_td_soft_line(renderer, world_view,
                        target_x - 7.0f, target_y,
                        target_x + 7.0f, target_y,
                        1.0f, aim_color, 1.0f);
        ki_td_soft_line(renderer, world_view,
                        target_x, target_y - 7.0f,
                        target_x, target_y + 7.0f,
                        1.0f, aim_color, 1.0f);
    }
    if (!game->cinematic_reduced_motion &&
        game->standard_attack_ticks > 0 &&
        game->standard_attack_actor >= 0 &&
        game->standard_attack_actor < CHUM_CREW_COUNT) {
        int target_index;
        bool melee =
            game_standard_attack_melee_target(game, &target_index);
        const chum_enemy *target;
        int elapsed =
            CHUM_STANDARD_ATTACK_TICKS - game->standard_attack_ticks;
        if (!melee) target_index = game->standard_attack_target;
        target = target_index >= 0 && target_index < game->enemy_count ?
                 &game->enemies[target_index] : NULL;
        if (target && melee && elapsed < 10) {
            float source_x =
                crew_encounter_center_x(
                    game, game->standard_attack_actor);
            float source_y =
                crew_encounter_center_y(
                    game, game->standard_attack_actor);
            float direction_x =
                enemy_encounter_center_x(game, target_index) - source_x;
            float direction_y =
                enemy_encounter_center_y(game, target_index) - source_y;
            float length =
                sqrtf(direction_x * direction_x +
                      direction_y * direction_y);
            float sweep = (float)elapsed / 9.0f;
            if (length > 0.001f) {
                float normal_x = direction_x / length;
                float normal_y = direction_y / length;
                float side_x = -normal_y;
                float side_y = normal_x;
                float tip_x =
                    source_x + normal_x * 11.0f +
                    side_x * (4.5f - sweep * 9.0f);
                float tip_y =
                    source_y + normal_y * 11.0f +
                    side_y * (4.5f - sweep * 9.0f);
                ki_td_soft_line(
                    renderer, world_view,
                    source_x + normal_x * 2.0f,
                    source_y + normal_y * 2.0f,
                    tip_x, tip_y, 2.0f,
                    UINT32_C(0xffb14a), 0.92f);
                ki_td_soft_fill_circle(
                    renderer, world_view, tip_x, tip_y,
                    1.8f, UINT32_C(0xffe0a1), 1.0f);
            }
        } else if (target && elapsed < 6) {
            float recoil_x;
            float recoil_y;
            float start_x =
                crew_encounter_center_x(
                    game, game->standard_attack_actor);
            float start_y =
                crew_encounter_center_y(
                    game, game->standard_attack_actor);
            float target_x =
                enemy_encounter_center_x(game, target_index);
            float target_y =
                enemy_encounter_center_y(game, target_index);
            float alpha = 0.92f - (float)elapsed * 0.12f;
            standard_attack_recoil_offset(
                game, game->standard_attack_actor,
                &recoil_x, &recoil_y);
            start_x += recoil_x;
            start_y += recoil_y;
            ki_td_soft_line(renderer, world_view,
                            start_x, start_y, target_x, target_y,
                            1.5f, UINT32_C(0xffd36a), alpha);
            ki_td_soft_fill_circle(renderer, world_view,
                                   start_x, start_y, 2.5f,
                                   UINT32_C(0xffa43a), alpha);
        }
    }
    draw_tactical_world_depth_layer(
        renderer, world_view, game, area, palette);
    draw_enemy_attack(renderer, world_view, game);
    draw_noir_scene_grade(renderer, world_view);
    ki_td_soft_fill_rect(
        renderer, ui_view, 0.0f, 190.0f,
        256.0f, 34.0f, UINT32_C(0x0e0b09), 0.96f);
    ki_td_soft_fill_rect(
        renderer, ui_view, 0.0f, 190.0f,
        256.0f, 2.0f, palette->wall_shadow, 1.0f);
    if (game->combat_paused) {
        ki_td_soft_fill_rect(
            renderer, ui_view, 0.0f, 190.0f,
            256.0f, 2.0f, palette->warm, 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, ui_view, 0.0f, 190.0f,
            256.0f *
                (float)game->combat_cadence_ticks /
                (float)CHUM_COMBAT_CADENCE_TICKS,
            2.0f, palette->accent, 1.0f);
    }
    if (game->target_enemy >= 0 &&
        game->target_enemy < game->enemy_count) {
        const chum_enemy *enemy = &game->enemies[game->target_enemy];
        (void)snprintf(
            label, sizeof label,
            "%s R%d AP%d  T%d %s HP%d/%d  H%d",
            game->combat_paused ? "PAUSE" : "LIVE",
            game->combat_round, game->action_points,
            game->target_enemy + 1,
            enemy->surrendered ? "CAP" :
            game_status_name(enemy->status),
            enemy->hp, enemy->max_hp, game->enemy_count);
    } else {
        (void)snprintf(
            label, sizeof label, "%s R%d AP%d  ALERT %s N%d H%d",
            game->combat_paused ? "PAUSE" : "LIVE",
            game->combat_round, game->action_points,
            game_alert_name(game->facility_alert),
            game->facility_noise, game->enemy_count);
    }
    text_at(canvas, ui_view, 4.0f, 194.0f,
            label, game->combat_paused ?
            palette->warm : GAME_PROFILE.accent, 1);
    (void)snprintf(
        label, sizeof label, "COVER %d %s  ALERT %s N%d",
        game->cover,
        game_posture_name(game->crew_posture[game->active_crew]),
        game_alert_name(game->facility_alert),
        game->facility_noise);
    text_at(canvas, ui_view, 4.0f, 205.0f,
            label, GAME_PROFILE.accent, 1);
    (void)snprintf(
        label, sizeof label, "%s",
        controller_prompts(game) ?
        "DPAD MOVE/EXIT  A FIRE  Y PAUSE" :
        "WASD MOVE/EXIT  ENTER FIRE  T PAUSE");
    text_at(canvas, ui_view, 4.0f, 216.0f,
            label, GAME_PROFILE.text, 1);
    if (has_aim_preview) {
        uint32_t preview_color = aim_preview.can_fire ?
            UINT32_C(0x69f7b2) :
            (aim_preview.line_of_sight ?
             UINT32_C(0xffc85b) : UINT32_C(0xff6f6f));
        (void)snprintf(
            label, sizeof label, "HIT %d%% D%d-%d AP%d",
            aim_preview.hit_chance,
            aim_preview.damage_min, aim_preview.damage_max,
            aim_preview.action_cost);
        draw_target_anchored_tag(
            renderer, ui_view, game,
            enemy_encounter_center_x(game, game->standard_aim_target),
            enemy_encounter_foot_y(game, game->standard_aim_target),
            label, preview_color);
    }
}

static const char *matrix_node_name(char node)
{
    switch (node) {
    case 'S': return "ENTRY";
    case 'C': return "CONTROL";
    case 'D': return "DATA";
    case 'E': return "EXIT";
    case 'G': return "GATE";
    case 'U': return "UTILITY";
    case 'O': return "OBJECTIVE";
    case 'I': return "ICE";
    case 'X': return "BLACK ICE";
    case '.': return "TRANSIT";
    default: return "UNKNOWN";
    }
}

static void draw_matrix_node_shape(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    char node, bool mapped, bool current, float cx, float cy)
{
    uint32_t base = UINT32_C(0x123448);
    uint32_t ink = UINT32_C(0x4fd9d2);
    uint32_t hostile = UINT32_C(0xeb5372);
    uint32_t warm = UINT32_C(0xf2c35b);
    if (!mapped) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 5.0f,
            10.0f, 10.0f, UINT32_C(0x13232f), 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 4.0f, cy - 4.0f,
            cx + 4.0f, cy + 4.0f, 1.0f,
            UINT32_C(0x315269), 0.58f);
        return;
    }
    ki_td_soft_fill_circle(
        renderer, view, cx, cy, 10.0f, base, 0.74f);
    switch (node) {
    case 'S':
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 6.0f, ink, 0.34f);
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 2.5f, warm, 1.0f);
        break;
    case 'C':
        ki_td_soft_fill_rect(
            renderer, view, cx - 7.0f, cy - 7.0f,
            14.0f, 14.0f, ink, 0.82f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.0f, cy - 3.0f,
            8.0f, 2.0f, base, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.0f, cy + 2.0f,
            8.0f, 2.0f, base, 1.0f);
        break;
    case 'D':
        ki_td_soft_fill_rect(
            renderer, view, cx - 7.0f, cy - 6.0f,
            14.0f, 5.0f, ink, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy + 1.0f,
            10.0f, 5.0f, ink, 0.72f);
        break;
    case 'E':
        ki_td_soft_line(
            renderer, view, cx - 7.0f, cy,
            cx + 5.0f, cy, 2.5f, warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy - 6.0f,
            cx + 6.0f, cy, 2.5f, warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 6.0f, cy,
            cx, cy + 6.0f, 2.5f, warm, 1.0f);
        break;
    case 'G':
        ki_td_soft_line(
            renderer, view, cx, cy - 8.0f,
            cx + 8.0f, cy, 2.0f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 8.0f, cy,
            cx, cy + 8.0f, 2.0f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 8.0f,
            cx - 8.0f, cy, 2.0f, ink, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 8.0f, cy,
            cx, cy - 8.0f, 2.0f, ink, 1.0f);
        break;
    case 'U':
        ki_td_soft_fill_rect(
            renderer, view, cx - 2.0f, cy - 8.0f,
            4.0f, 16.0f, ink, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 8.0f, cy - 2.0f,
            16.0f, 4.0f, ink, 1.0f);
        break;
    case 'O':
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 8.0f, ink, 0.34f);
        ki_td_soft_line(
            renderer, view, cx, cy - 5.0f,
            cx + 5.0f, cy, 1.5f, warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 5.0f, cy,
            cx, cy + 5.0f, 1.5f, warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 5.0f,
            cx - 5.0f, cy, 1.5f, warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 5.0f, cy,
            cx, cy - 5.0f, 1.5f, warm, 1.0f);
        break;
    case 'I':
    case 'X':
        ki_td_soft_fill_rect(
            renderer, view, cx - 6.0f, cy - 6.0f,
            12.0f, 12.0f, hostile, 0.74f);
        ki_td_soft_line(
            renderer, view, cx - 8.0f, cy - 8.0f,
            cx + 8.0f, cy + 8.0f,
            node == 'X' ? 2.5f : 1.5f, hostile, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 8.0f, cy - 8.0f,
            cx - 8.0f, cy + 8.0f,
            node == 'X' ? 2.5f : 1.5f, hostile, 1.0f);
        break;
    default:
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 4.0f, ink, 1.0f);
        break;
    }
    if (current) {
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 3.0f, warm, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 4.0f, cy - 13.0f,
            cx, cy - 9.0f, 2.0f,
            GAME_PROFILE.text, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy - 9.0f,
            cx + 4.0f, cy - 13.0f, 2.0f,
            GAME_PROFILE.text, 1.0f);
    }
}

static uint32_t matrix_node_accent(char node)
{
    switch (node) {
    case 'S': return UINT32_C(0xf2c35b);
    case 'C': return UINT32_C(0x4fd9d2);
    case 'D': return UINT32_C(0x4f9fd9);
    case 'E': return UINT32_C(0xffd36a);
    case 'G': return UINT32_C(0xa87dff);
    case 'U': return UINT32_C(0x72d49b);
    case 'O': return UINT32_C(0xf0ab50);
    case 'I':
    case 'X': return UINT32_C(0xeb5372);
    default: return UINT32_C(0x4fd9d2);
    }
}

static void draw_matrix_portal_glyph(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    char node, bool mapped, float cx, float cy)
{
    uint32_t color = mapped ?
        matrix_node_accent(node) : UINT32_C(0x5a7280);
    if (!mapped) {
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.0f, cy - 4.0f,
            8.0f, 8.0f, UINT32_C(0x142531), 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 3.0f, cy - 3.0f,
            cx + 3.0f, cy + 3.0f, 1.0f, color, 1.0f);
        return;
    }
    switch (node) {
    case 'E':
        ki_td_soft_line(
            renderer, view, cx - 4.0f, cy,
            cx + 4.0f, cy, 1.5f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy - 4.0f,
            cx + 4.0f, cy, 1.5f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 4.0f, cy,
            cx, cy + 4.0f, 1.5f, color, 1.0f);
        break;
    case 'O':
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 5.0f, color, 0.34f);
        ki_td_soft_line(
            renderer, view, cx, cy - 4.0f,
            cx + 4.0f, cy, 1.0f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 4.0f, cy,
            cx, cy + 4.0f, 1.0f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 4.0f,
            cx - 4.0f, cy, 1.0f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 4.0f, cy,
            cx, cy - 4.0f, 1.0f, color, 1.0f);
        break;
    case 'I':
    case 'X':
        ki_td_soft_line(
            renderer, view, cx - 4.0f, cy - 4.0f,
            cx + 4.0f, cy + 4.0f,
            node == 'X' ? 2.0f : 1.0f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 4.0f, cy - 4.0f,
            cx - 4.0f, cy + 4.0f,
            node == 'X' ? 2.0f : 1.0f, color, 1.0f);
        break;
    case 'C':
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 4.0f,
            10.0f, 8.0f, color, 0.82f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 3.0f, cy - 1.0f,
            6.0f, 2.0f, UINT32_C(0x071722), 1.0f);
        break;
    case 'D':
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 4.0f,
            10.0f, 3.0f, color, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 4.0f, cy + 1.0f,
            8.0f, 3.0f, color, 0.72f);
        break;
    case 'G':
        ki_td_soft_line(
            renderer, view, cx, cy - 5.0f,
            cx + 5.0f, cy, 1.5f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx + 5.0f, cy,
            cx, cy + 5.0f, 1.5f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx, cy + 5.0f,
            cx - 5.0f, cy, 1.5f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, cx - 5.0f, cy,
            cx, cy - 5.0f, 1.5f, color, 1.0f);
        break;
    case 'U':
        ki_td_soft_fill_rect(
            renderer, view, cx - 1.0f, cy - 5.0f,
            2.0f, 10.0f, color, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, cx - 5.0f, cy - 1.0f,
            10.0f, 2.0f, color, 1.0f);
        break;
    case 'S':
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 4.0f, color, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 1.5f,
            UINT32_C(0x071722), 1.0f);
        break;
    default:
        ki_td_soft_fill_circle(
            renderer, view, cx, cy, 3.0f, color, 1.0f);
        break;
    }
}

static uint32_t matrix_program_color(const chum_program_record *program)
{
    if (!program) return UINT32_C(0x4fd9d2);
    switch (program->role) {
    case CHUM_PROGRAM_ATTACK: return UINT32_C(0xff6075);
    case CHUM_PROGRAM_DEFENSE: return UINT32_C(0x8d7fe8);
    case CHUM_PROGRAM_MASKING: return UINT32_C(0x72d49b);
    case CHUM_PROGRAM_SENSING: return UINT32_C(0xf2c35b);
    case CHUM_PROGRAM_UTILITY: return UINT32_C(0x4fd9d2);
    }
    return UINT32_C(0x4fd9d2);
}

static void draw_matrix_program_icon(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    chum_program_role role, float x, float y, uint32_t color)
{
    switch (role) {
    case CHUM_PROGRAM_ATTACK:
        ki_td_soft_line(
            renderer, view, x - 2.0f, y + 3.0f,
            x + 2.0f, y - 3.0f, 1.5f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, x, y - 3.0f,
            x + 3.0f, y - 2.0f, 1.0f, color, 1.0f);
        break;
    case CHUM_PROGRAM_DEFENSE:
        ki_td_soft_line(
            renderer, view, x, y - 3.0f,
            x + 3.0f, y, 1.0f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, x + 3.0f, y,
            x, y + 3.0f, 1.0f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, x, y + 3.0f,
            x - 3.0f, y, 1.0f, color, 1.0f);
        ki_td_soft_line(
            renderer, view, x - 3.0f, y,
            x, y - 3.0f, 1.0f, color, 1.0f);
        break;
    case CHUM_PROGRAM_MASKING:
        ki_td_soft_fill_circle(
            renderer, view, x, y, 3.0f, color, 0.32f);
        ki_td_soft_line(
            renderer, view, x - 3.0f, y + 2.0f,
            x + 3.0f, y - 2.0f, 1.0f, color, 1.0f);
        break;
    case CHUM_PROGRAM_SENSING:
        ki_td_soft_fill_circle(
            renderer, view, x, y, 3.5f, color, 0.28f);
        ki_td_soft_fill_circle(
            renderer, view, x, y, 1.0f, color, 1.0f);
        break;
    case CHUM_PROGRAM_UTILITY:
        ki_td_soft_fill_rect(
            renderer, view, x - 1.0f, y - 3.0f,
            2.0f, 6.0f, color, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, x - 3.0f, y - 1.0f,
            6.0f, 2.0f, color, 1.0f);
        break;
    }
}

static int matrix_node_art_column(char node)
{
    switch (node) {
    case 'S': return 1;
    case 'C': return 2;
    case 'D': return 3;
    case 'E': return 4;
    case 'G':
    case 'I':
    case 'X': return 5;
    case 'U': return 6;
    case 'O': return 7;
    default: return 0;
    }
}

static void draw_matrix_node_architecture(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    char node, uint32_t accent)
{
    ki_td_rgba8 architecture;
    int column = matrix_node_art_column(node);
    ki_td_soft_fill_rect(
        renderer, view, 51.0f, 121.0f,
        50.0f, 5.0f, UINT32_C(0x02070d), 0.82f);
    if (matrix_art_cell(column, 0, &architecture))
        ki_td_soft_rgba_pixel_art(
            renderer, view, 52.0f, 61.0f,
            &architecture, 1.0f);
    else {
        ki_td_soft_fill_rect(
            renderer, view, 60.0f, 72.0f,
            34.0f, 48.0f, UINT32_C(0x102b36), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 64.0f, 76.0f,
            26.0f, 4.0f, accent, 1.0f);
    }
    ki_td_soft_fill_rect(
        renderer, view, 55.0f, 124.0f,
        42.0f, 2.0f, accent, 0.72f);
    ki_td_soft_fill_rect(
        renderer, view, 58.0f, 128.0f,
        3.0f, 3.0f, accent, 0.50f);
    ki_td_soft_fill_rect(
        renderer, view, 91.0f, 128.0f,
        3.0f, 3.0f, accent, 0.50f);
}

static void draw_matrix_ice_actor(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const chum_matrix_ice *ice)
{
    ki_td_rgba8 actor;
    const chum_program_record *feedback_program = NULL;
    float bob;
    float x = 174.0f;
    float y;
    int column;
    int maximum;
    int row = (int)CHUM_MATRIX_VISUAL_IDLE + 1;
    bool visible;
    if (!ice) return;
    visible = game->matrix_ice_hp > 0;
    if (game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL &&
        game->special_feedback.ticks > 0 &&
        game->special_feedback.target == game->matrix_ice_id) {
        row = (int)CHUM_MATRIX_VISUAL_ENTRANCE + 1;
        visible = true;
    } else if (
        game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_MATRIX_ICE &&
        game->special_feedback.ticks > 0 &&
        game->special_feedback.source_id == game->matrix_ice_id) {
        row = game->special_feedback.force + 1;
        visible = true;
    } else if (
        game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_COOLDOWN &&
        game->special_feedback.outcome == CHUM_SPECIAL_APPLIED &&
        game->special_feedback.ticks > 0) {
        feedback_program = game_content_program(
            game->special_feedback.source_id);
        if (feedback_program &&
            (feedback_program->effect == CHUM_EFFECT_SPIKE ||
             feedback_program->effect == CHUM_EFFECT_SHRED ||
             feedback_program->effect == CHUM_EFFECT_PURGE)) {
            row = game->matrix_ice_hp > 0 ?
                (int)CHUM_MATRIX_VISUAL_DAMAGE + 1 :
                (int)CHUM_MATRIX_VISUAL_DEFEATED + 1;
            visible = true;
        }
    } else if (game->matrix_blocked != 0) {
        row = (int)CHUM_MATRIX_VISUAL_BLOCK + 1;
    }
    if (!visible) return;
    bob = game->cinematic_reduced_motion != 0 ||
          row != (int)CHUM_MATRIX_VISUAL_IDLE + 1 ?
        0.0f : (float)((game->tick / UINT32_C(6)) % UINT32_C(3)) - 1.0f;
    y = 69.0f + bob;
    ki_td_soft_fill_ellipse(
        renderer, view, x, 133.0f, 22.0f, 5.0f,
        UINT32_C(0x020507), 0.82f);
    switch (ice->family) {
    case CHUM_ICE_PROBE:
        column = 0;
        break;
    case CHUM_ICE_BLOCKER:
        column = 1;
        break;
    case CHUM_ICE_ATTACK:
        column = 2;
        break;
    case CHUM_ICE_SUPPRESSOR:
        column = 3;
        break;
    case CHUM_ICE_BLACK:
        column = 4;
        break;
    default:
        column = 0;
        break;
    }
    if (matrix_art_cell(column, row, &actor))
        ki_td_soft_rgba_pixel_art(
            renderer, view, x - 24.0f, y, &actor, 1.0f);
    if (game->matrix_ice_hp > 0) {
        maximum = ice->integrity > 0 ? ice->integrity : 1;
        draw_compact_meter(
            renderer, view, x - 18.0f, 137.0f, 36.0f,
            game->matrix_ice_hp, maximum, UINT32_C(0xff6075));
    }
}

static void draw_matrix_persona(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, const chum_program_record *program)
{
    ki_td_rgba8 actor;
    float bob;
    float x = 107.0f;
    float sprite_y;
    float center_y;
    float shadow_y;
    uint32_t program_color = matrix_program_color(program);
    bool active = program &&
        (game->crew[game->matrix_operator].active_program_mask &
         (UINT32_C(1) << (unsigned int)game->matrix_program)) != 0u;
    bool action =
        game->special_feedback.kind == CHUM_SPECIAL_FEEDBACK_COOLDOWN &&
        game->special_feedback.outcome == CHUM_SPECIAL_APPLIED &&
        game->special_feedback.ticks > 0;
    bool travel =
        game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL &&
        game->special_feedback.ticks > 0;
    bool ice_attack =
        game->special_feedback.kind ==
            CHUM_SPECIAL_FEEDBACK_MATRIX_ICE &&
        game->special_feedback.force == CHUM_MATRIX_VISUAL_ATTACK &&
        game->special_feedback.ticks > 0;
    int art_column = 5;
    int art_row = 1;
    bob = game->cinematic_reduced_motion != 0 ||
          action || travel || ice_attack ?
        0.0f : (float)((game->tick / UINT32_C(8)) % UINT32_C(2));
    sprite_y = 79.0f - bob;
    if (travel) {
        static const float start_x[4] = {
            128.0f, 31.0f, 128.0f, 225.0f
        };
        static const float start_y[4] = {
            112.0f, 70.0f, 31.0f, 70.0f
        };
        int direction = game->special_feedback.source_id;
        int elapsed =
            CHUM_SPECIAL_FEEDBACK_TICKS -
            game->special_feedback.ticks;
        float progress = game->cinematic_reduced_motion != 0 ?
            1.0f :
            (float)elapsed /
            (float)(CHUM_SPECIAL_FEEDBACK_TICKS - 1);
        if (direction < 0 || direction >= 4) direction = 0;
        if (progress < 0.0f) progress = 0.0f;
        if (progress > 1.0f) progress = 1.0f;
        x = start_x[direction] +
            (107.0f - start_x[direction]) * progress;
        sprite_y = start_y[direction] +
            (79.0f - start_y[direction]) * progress;
        art_column = 7;
        if (game->cinematic_reduced_motion == 0) {
            ki_td_soft_line(
                renderer, view, start_x[direction],
                start_y[direction] + 44.0f,
                x, sprite_y + 44.0f, 3.0f,
                UINT32_C(0x1f6572), 0.52f);
            ki_td_soft_line(
                renderer, view, start_x[direction],
                start_y[direction] + 44.0f,
                x, sprite_y + 44.0f, 1.0f,
                UINT32_C(0x8ed9d4), 0.88f);
        }
    } else if (ice_attack) {
        art_column = game->matrix_shield > 0 ? 6 : 5;
        art_row = 2;
    } else if (action) {
        art_column = 6;
    }
    center_y = sprite_y + 40.0f;
    shadow_y = sprite_y + 65.0f;
    ki_td_soft_fill_ellipse(
        renderer, view, x, shadow_y, 18.0f, 4.0f,
        UINT32_C(0x020507), 0.88f);
    if (game->matrix_shield > 0) {
        ki_td_soft_fill_circle(
            renderer, view, x, center_y, 23.0f,
            UINT32_C(0x8d7fe8), 0.10f);
        ki_td_soft_fill_circle(
            renderer, view, x, center_y, 20.0f,
            UINT32_C(0x071722), 0.30f);
    }
    if (matrix_art_cell(art_column, art_row, &actor))
        ki_td_soft_rgba_pixel_art(
            renderer, view, x - 24.0f, sprite_y, &actor, 1.0f);
    else {
        ki_td_soft_fill_rect(
            renderer, view, x - 7.0f, sprite_y + 15.0f,
            14.0f, 25.0f, UINT32_C(0x315b69), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, x - 4.0f, sprite_y + 6.0f,
            8.0f, 8.0f, UINT32_C(0x8ed9d4), 1.0f);
    }
    ki_td_soft_fill_rect(
        renderer, view, x - 2.0f, sprite_y + 20.0f,
        4.0f, 8.0f, program_color, active ? 1.0f : 0.42f);
    if (program) {
        draw_matrix_program_icon(
            renderer, view, program->role,
            x + 19.0f, sprite_y + 45.0f, program_color);
    }
    if (action) {
        float target_x = game->matrix_ice_hp > 0 ? 174.0f : 128.0f;
        float target_y = game->matrix_ice_hp > 0 ? 91.0f : 56.0f;
        ki_td_soft_line(
            renderer, view, x + 17.0f, sprite_y + 45.0f,
            target_x, target_y, 4.0f,
            UINT32_C(0x041015), 0.92f);
        ki_td_soft_line(
            renderer, view, x + 17.0f, sprite_y + 45.0f,
            target_x, target_y, 1.5f, program_color, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, target_x, target_y, 5.0f,
            program_color, 0.34f);
    }
}

static void draw_matrix_topology_overlay(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    int x;
    int y;
    ki_td_soft_fill_rect(
        renderer, view, 7.0f, 19.0f, 242.0f, 128.0f,
        UINT32_C(0x03090e), 0.96f);
    ki_td_soft_fill_rect(
        renderer, view, 7.0f, 19.0f, 242.0f, 2.0f,
        UINT32_C(0xf2c35b), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 7.0f, 145.0f, 242.0f, 2.0f,
        UINT32_C(0xf2c35b), 1.0f);
    text_at(
        canvas, view, 13.0f, 22.0f,
        "TOPOLOGY 7x5 // M CLOSE",
        UINT32_C(0xf2c35b), 1);
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y) {
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x) {
            static const int dx[2] = {1, 0};
            static const int dy[2] = {0, 1};
            char node = game_matrix_node(game, x, y);
            bool mapped =
                game_matrix_node_mapped(game, x, y) ||
                (x == game->matrix_x && y == game->matrix_y);
            int direction;
            if (node == '#') continue;
            for (direction = 0; direction < 2; ++direction) {
                int next_x = x + dx[direction];
                int next_y = y + dy[direction];
                char next = game_matrix_node(game, next_x, next_y);
                bool next_mapped =
                    game_matrix_node_mapped(game, next_x, next_y) ||
                    (next_x == game->matrix_x &&
                     next_y == game->matrix_y);
                bool current_edge =
                    (x == game->matrix_x && y == game->matrix_y) ||
                    (next_x == game->matrix_x &&
                     next_y == game->matrix_y);
                if (next == '#' ||
                    (!current_edge && (!mapped || !next_mapped)))
                    continue;
                ki_td_soft_line(
                    renderer, view,
                    matrix_node_center_x(x),
                    matrix_node_center_y(y),
                    matrix_node_center_x(next_x),
                    matrix_node_center_y(next_y),
                    3.0f, UINT32_C(0x02080d), 0.92f);
                ki_td_soft_line(
                    renderer, view,
                    matrix_node_center_x(x),
                    matrix_node_center_y(y),
                    matrix_node_center_x(next_x),
                    matrix_node_center_y(next_y),
                    1.0f,
                    current_edge ? UINT32_C(0xf2c35b) :
                                   UINT32_C(0x397f96),
                    current_edge ? 1.0f : 0.72f);
            }
        }
    }
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y) {
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x) {
            char node = game_matrix_node(game, x, y);
            bool mapped =
                game_matrix_node_mapped(game, x, y) ||
                (x == game->matrix_x && y == game->matrix_y);
            if (node != '#')
                draw_matrix_node_shape(
                    renderer, view, node, mapped,
                    x == game->matrix_x &&
                    y == game->matrix_y,
                    matrix_node_center_x(x),
                    matrix_node_center_y(y));
        }
    }
}

static void draw_matrix_rail(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    const chum_crew_member *operator =
        &game->crew[game->matrix_operator];
    const chum_cyberdeck *deck =
        game_content_cyberdeck(operator->deck_id);
    const chum_matrix_objective *objective =
        game_content_matrix_objective(game->matrix_objective_id);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_rgba8 portrait;
    char label[24];
    int active_row = 0;
    int program_id;
    ki_td_soft_fill_rect(
        renderer, view, 256.0f, 0.0f, 64.0f, 224.0f,
        UINT32_C(0x071722), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 256.0f, 0.0f, 2.0f, 224.0f,
        UINT32_C(0x4fd9d2), 1.0f);
    text_at(
        canvas, view, 260.0f, 4.0f,
        "OPERATOR", UINT32_C(0x4fd9d2), 1);
    (void)snprintf(
        label, sizeof label, "%.9s",
        game_crew_member_name(game, game->matrix_operator));
    text_at(canvas, view, 260.0f, 14.0f,
            label, GAME_PROFILE.text, 1);
    if (portrait_cell(
            crew_runner_identity(game, game->matrix_operator),
            0, &portrait)) {
        ki_td_soft_rgba_resized(
            renderer, view, 260.0f, 25.0f,
            &portrait, 24, 24, 1.0f);
    }
    text_at(canvas, view, 286.0f, 25.0f,
            "P", GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 292.0f, 27.0f, 23.0f,
        game->matrix_persona, game->matrix_persona_max,
        UINT32_C(0x4fd9d2));
    text_at(canvas, view, 286.0f, 33.0f,
            "S", GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 292.0f, 35.0f, 23.0f,
        game->matrix_shield, game->matrix_persona_max,
        UINT32_C(0x8d7fe8));
    text_at(canvas, view, 286.0f, 41.0f,
            "D", GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 292.0f, 43.0f, 23.0f,
        operator->deck_condition, deck ? deck->max_condition : 0,
        UINT32_C(0xf2c35b));
    (void)snprintf(
        label, sizeof label, "TRACE %03d",
        game->trace);
    text_at(canvas, view, 260.0f, 53.0f,
            label, GAME_PROFILE.enemy, 1);
    text_at(canvas, view, 260.0f, 64.0f,
            "PROGRAMS", UINT32_C(0x4fd9d2), 1);
    for (program_id = 0; program_id < CHUM_PROGRAM_COUNT; ++program_id) {
        const chum_program_record *active_program;
        if ((operator->active_program_mask &
             (UINT32_C(1) << (unsigned int)program_id)) == 0u ||
            active_row >= 8)
            continue;
        active_program = game_content_program(program_id);
        (void)snprintf(
            label, sizeof label, "%.5s C%d",
            active_program ? active_program->name : "?",
            operator->program_cooldown[program_id]);
        draw_object_art(
            renderer, view, program_art_index(program_id),
            258.0f, 75.0f + (float)active_row * 11.0f,
            9, 9, program_id == (int)game->matrix_program ?
            1.0f : 0.84f);
        if (program_id == (int)game->matrix_program)
            ki_td_soft_fill_rect(
                renderer, view, 258.0f,
                75.0f + (float)active_row * 11.0f,
                1.0f, 9.0f, GAME_PROFILE.player, 1.0f);
        text_at(
            canvas, view, 267.0f,
            75.0f + (float)active_row * 11.0f,
            label,
            program_id == (int)game->matrix_program ?
            GAME_PROFILE.player : GAME_PROFILE.text, 1);
        active_row++;
    }
    (void)snprintf(
        label, sizeof label, "MEM %02d/%02d",
        game_program_memory_used(operator),
        deck ? deck->memory : 0);
    text_at(canvas, view, 260.0f, 166.0f,
            label, GAME_PROFILE.accent, 1);
    (void)snprintf(
        label, sizeof label, "STORE%02d/%02d",
        game_matrix_storage_used(operator),
        deck ? deck->storage : 0);
    text_at(canvas, view, 260.0f, 177.0f,
            label, GAME_PROFILE.accent, 1);
    (void)snprintf(
        label, sizeof label, "OBJ %.6s",
        objective ?
        game_matrix_objective_name(objective->kind) : "NONE");
    text_at(canvas, view, 260.0f, 188.0f,
            label, GAME_PROFILE.text, 1);
    text_at(
        canvas, view, 260.0f, 200.0f,
        game->matrix_map_visible != 0 ?
        "VIEW MAP" : "VIEW STAGE",
        game->matrix_map_visible != 0 ?
        UINT32_C(0xf2c35b) : UINT32_C(0x4fd9d2), 1);
    (void)snprintf(
        label, sizeof label, "AP%d TR%03d",
        game->matrix_ap, game->trace);
    text_at(canvas, view, 260.0f, 213.0f,
            label, UINT32_C(0x4fd9d2), 1);
    draw_bottom_message_bar(renderer, view, game);
}

static void draw_matrix_pixel_strata(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, uint32_t accent)
{
    static const int tower_heights[7] = {19, 31, 14, 38, 24, 34, 17};
    int phase = game->cinematic_reduced_motion != 0 ?
        0 : (int)((game->tick / UINT32_C(8)) % UINT32_C(4));
    int index;
    for (index = 0; index < 7; ++index) {
        float height = (float)tower_heights[index];
        float left_x = (float)(index * 12);
        float right_x = 248.0f - (float)(index * 12);
        uint32_t face = (index & 1) != 0 ?
            UINT32_C(0x102c39) : UINT32_C(0x0b222f);
        ki_td_soft_fill_rect(
            renderer, view, left_x, 47.0f - height,
            8.0f, height, face, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, right_x, 47.0f - height,
            8.0f, height, face, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, left_x + 2.0f, 50.0f - height,
            4.0f, 2.0f, accent, index == phase ? 0.92f : 0.34f);
        ki_td_soft_fill_rect(
            renderer, view, right_x + 2.0f, 50.0f - height,
            4.0f, 2.0f, accent,
            (6 - index) == phase ? 0.92f : 0.34f);
    }
    for (index = 0; index < 9; ++index) {
        float y = 78.0f + (float)(index * 7);
        float spread = 8.0f + (float)(index * 11);
        float width = index < 4 ? 2.0f : 4.0f;
        ki_td_soft_fill_rect(
            renderer, view, 128.0f - spread, y,
            width, 2.0f, accent,
            ((index + phase) & 3) == 0 ? 0.82f : 0.28f);
        ki_td_soft_fill_rect(
            renderer, view, 128.0f + spread - width, y,
            width, 2.0f, accent,
            ((index + phase + 2) & 3) == 0 ? 0.82f : 0.28f);
    }
}

static void draw_matrix_perspective_stage(
    ki_td_soft_renderer *renderer, const ki_td_view *world_view,
    const ki_td_view *ui_view, const game_state *game,
    const chum_matrix_system *system,
    const chum_program_record *program,
    const chum_matrix_ice *ice, char current_node)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char label[80];
    char up_node =
        game_matrix_node(game, game->matrix_x, game->matrix_y - 1);
    char right_node =
        game_matrix_node(game, game->matrix_x + 1, game->matrix_y);
    char down_node =
        game_matrix_node(game, game->matrix_x, game->matrix_y + 1);
    char left_node =
        game_matrix_node(game, game->matrix_x - 1, game->matrix_y);
    bool up_mapped = game_matrix_node_mapped(
        game, game->matrix_x, game->matrix_y - 1);
    bool right_mapped = game_matrix_node_mapped(
        game, game->matrix_x + 1, game->matrix_y);
    bool down_mapped = game_matrix_node_mapped(
        game, game->matrix_x, game->matrix_y + 1);
    bool left_mapped = game_matrix_node_mapped(
        game, game->matrix_x - 1, game->matrix_y);
    uint32_t accent = matrix_node_accent(current_node);
    uint32_t trace_color = game->matrix_trace_stage >= CHUM_TRACE_ESCALATED ?
        UINT32_C(0xff6075) : UINT32_C(0x9a465d);
    float scan_y;
    int depth;

    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 0.0f,
        256.0f, 224.0f, UINT32_C(0x050b12), 1.0f);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 18.0f,
        256.0f, 130.0f, UINT32_C(0x07131e), 1.0f);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 18.0f,
        256.0f, 25.0f, UINT32_C(0x0a1b28), 1.0f);

    matrix_fill_quad(
        renderer, world_view, 0.0f, 18.0f, 94.0f, 47.0f,
        94.0f, 73.0f, 0.0f, 143.0f,
        UINT32_C(0x0e202c), 1.0f);
    matrix_fill_quad(
        renderer, world_view, 162.0f, 47.0f, 256.0f, 18.0f,
        256.0f, 143.0f, 162.0f, 73.0f,
        UINT32_C(0x101e2a), 1.0f);
    matrix_fill_quad(
        renderer, world_view, 0.0f, 148.0f, 94.0f, 68.0f,
        162.0f, 68.0f, 256.0f, 148.0f,
        UINT32_C(0x0b2530), 1.0f);
    matrix_fill_quad(
        renderer, world_view, 0.0f, 18.0f, 94.0f, 47.0f,
        162.0f, 47.0f, 256.0f, 18.0f,
        UINT32_C(0x09141f), 1.0f);

    draw_matrix_pixel_strata(
        renderer, world_view, game, accent);

    for (depth = -3; depth <= 3; ++depth)
        ki_td_soft_line(
            renderer, world_view, 128.0f, 67.0f,
            128.0f + (float)depth * 42.0f, 148.0f,
            depth == 0 ? 1.5f : 1.0f,
            depth == 0 ? accent : UINT32_C(0x235064),
            depth == 0 ? 0.64f : 0.42f);
    for (depth = 0; depth < 5; ++depth) {
        static const float line_y[5] = {
            75.0f, 85.0f, 99.0f, 118.0f, 143.0f
        };
        float spread = (line_y[depth] - 67.0f) * 1.58f;
        ki_td_soft_line(
            renderer, world_view,
            128.0f - spread, line_y[depth],
            128.0f + spread, line_y[depth],
            1.0f, UINT32_C(0x397f96), 0.42f);
    }
    ki_td_soft_line(
        renderer, world_view, 94.0f, 47.0f,
        0.0f, 18.0f, 1.0f, accent, 0.28f);
    ki_td_soft_line(
        renderer, world_view, 162.0f, 47.0f,
        256.0f, 18.0f, 1.0f, accent, 0.28f);
    ki_td_soft_line(
        renderer, world_view, 94.0f, 73.0f,
        0.0f, 143.0f, 1.0f, accent, 0.42f);
    ki_td_soft_line(
        renderer, world_view, 162.0f, 73.0f,
        256.0f, 143.0f, 1.0f, accent, 0.42f);

    if (up_node != '#') {
        ki_td_soft_fill_rect(
            renderer, world_view, 102.0f, 32.0f,
            52.0f, 43.0f, UINT32_C(0x030a10), 1.0f);
        ki_td_soft_fill_rect(
            renderer, world_view, 106.0f, 36.0f,
            44.0f, 35.0f,
            up_mapped ? UINT32_C(0x123448) :
                        UINT32_C(0x101d27), 1.0f);
        ki_td_soft_fill_rect(
            renderer, world_view, 102.0f, 32.0f,
            52.0f, 2.0f, matrix_node_accent(up_node), 1.0f);
        ki_td_soft_fill_rect(
            renderer, world_view, 102.0f, 32.0f,
            2.0f, 43.0f, matrix_node_accent(up_node), 0.86f);
        ki_td_soft_fill_rect(
            renderer, world_view, 152.0f, 32.0f,
            2.0f, 43.0f, matrix_node_accent(up_node), 0.86f);
        draw_matrix_portal_glyph(
            renderer, world_view, up_node, up_mapped,
            128.0f, 53.0f);
        text_at(
            canvas, ui_view, 119.0f, 76.0f,
            "^ U", GAME_PROFILE.text, 1);
    } else {
        ki_td_soft_fill_rect(
            renderer, world_view, 105.0f, 37.0f,
            46.0f, 35.0f, UINT32_C(0x12232d), 1.0f);
        ki_td_soft_line(
            renderer, world_view, 105.0f, 37.0f,
            151.0f, 72.0f, 2.0f,
            UINT32_C(0x243e4d), 0.72f);
    }

    if (left_node != '#') {
        matrix_fill_quad(
            renderer, world_view, 7.0f, 58.0f, 54.0f, 69.0f,
            54.0f, 116.0f, 7.0f, 137.0f,
            UINT32_C(0x03090e), 1.0f);
        matrix_fill_quad(
            renderer, world_view, 12.0f, 65.0f, 48.0f, 74.0f,
            48.0f, 111.0f, 12.0f, 127.0f,
            left_mapped ? UINT32_C(0x123448) :
                          UINT32_C(0x101d27), 1.0f);
        ki_td_soft_line(
            renderer, world_view, 7.0f, 58.0f,
            54.0f, 69.0f, 2.0f,
            matrix_node_accent(left_node), 0.86f);
        ki_td_soft_line(
            renderer, world_view, 54.0f, 69.0f,
            54.0f, 116.0f, 2.0f,
            matrix_node_accent(left_node), 0.86f);
        draw_matrix_portal_glyph(
            renderer, world_view, left_node, left_mapped,
            31.0f, 94.0f);
        text_at(
            canvas, ui_view, 7.0f, 129.0f,
            "< L", GAME_PROFILE.text, 1);
    } else {
        ki_td_soft_line(
            renderer, world_view, 12.0f, 60.0f,
            49.0f, 75.0f, 2.0f,
            UINT32_C(0x25404f), 0.48f);
        ki_td_soft_line(
            renderer, world_view, 49.0f, 75.0f,
            49.0f, 117.0f, 2.0f,
            UINT32_C(0x25404f), 0.48f);
    }

    if (right_node != '#') {
        matrix_fill_quad(
            renderer, world_view, 202.0f, 69.0f, 249.0f, 58.0f,
            249.0f, 137.0f, 202.0f, 116.0f,
            UINT32_C(0x03090e), 1.0f);
        matrix_fill_quad(
            renderer, world_view, 208.0f, 74.0f, 244.0f, 65.0f,
            244.0f, 127.0f, 208.0f, 111.0f,
            right_mapped ? UINT32_C(0x123448) :
                           UINT32_C(0x101d27), 1.0f);
        ki_td_soft_line(
            renderer, world_view, 202.0f, 69.0f,
            249.0f, 58.0f, 2.0f,
            matrix_node_accent(right_node), 0.86f);
        ki_td_soft_line(
            renderer, world_view, 202.0f, 69.0f,
            202.0f, 116.0f, 2.0f,
            matrix_node_accent(right_node), 0.86f);
        draw_matrix_portal_glyph(
            renderer, world_view, right_node, right_mapped,
            225.0f, 94.0f);
        text_at(
            canvas, ui_view, 226.0f, 129.0f,
            "R >", GAME_PROFILE.text, 1);
    } else {
        ki_td_soft_line(
            renderer, world_view, 207.0f, 75.0f,
            244.0f, 60.0f, 2.0f,
            UINT32_C(0x25404f), 0.48f);
        ki_td_soft_line(
            renderer, world_view, 207.0f, 75.0f,
            207.0f, 117.0f, 2.0f,
            UINT32_C(0x25404f), 0.48f);
    }

    if (down_node != '#') {
        matrix_fill_quad(
            renderer, world_view, 69.0f, 132.0f,
            187.0f, 132.0f, 211.0f, 147.0f,
            45.0f, 147.0f, UINT32_C(0x03090e), 1.0f);
        matrix_fill_quad(
            renderer, world_view, 81.0f, 135.0f,
            175.0f, 135.0f, 190.0f, 144.0f,
            66.0f, 144.0f,
            down_mapped ? UINT32_C(0x123448) :
                          UINT32_C(0x101d27), 1.0f);
        ki_td_soft_line(
            renderer, world_view, 69.0f, 132.0f,
            187.0f, 132.0f, 2.0f,
            matrix_node_accent(down_node), 0.88f);
        draw_matrix_portal_glyph(
            renderer, world_view, down_node, down_mapped,
            139.0f, 139.0f);
        text_at(
            canvas, ui_view, 149.0f, 135.0f,
            "v D", GAME_PROFILE.text, 1);
    }

    draw_matrix_node_architecture(
        renderer, world_view, current_node, accent);
    draw_matrix_ice_actor(renderer, world_view, game, ice);

    if (game->matrix_blocked != 0 && game->matrix_ice_hp > 0) {
        ki_td_soft_line(
            renderer, world_view, 98.0f, 40.0f,
            158.0f, 68.0f, 2.0f,
            UINT32_C(0xff6075), 0.76f);
        ki_td_soft_line(
            renderer, world_view, 158.0f, 40.0f,
            98.0f, 68.0f, 2.0f,
            UINT32_C(0xff6075), 0.76f);
        ki_td_soft_fill_rect(
            renderer, world_view, 96.0f, 61.0f,
            64.0f, 3.0f, UINT32_C(0xff6075), 0.56f);
    }

    if (game->trace > 0) {
        scan_y = game->cinematic_reduced_motion != 0 ?
            88.0f :
            27.0f + (float)((game->tick / UINT32_C(2)) %
                            UINT32_C(108));
        ki_td_soft_line(
            renderer, world_view, 0.0f, scan_y,
            256.0f, scan_y, 1.0f, trace_color,
            game->matrix_trace_stage >= CHUM_TRACE_ESCALATED ?
            0.42f : 0.22f);
        ki_td_soft_fill_rect(
            renderer, world_view, 0.0f, 18.0f,
            2.0f + 2.52f * (float)game->trace, 2.0f,
            trace_color, 0.86f);
    }

    draw_matrix_persona(
        renderer, world_view, game, program);

    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 0.0f,
        256.0f, 18.0f, UINT32_C(0x071722), 0.96f);
    (void)snprintf(
        label, sizeof label, "%.12s %.8s T%d %.5s",
        system ? system->name :
        (game->matrix_procedural ? "GENERATED" : "SYSTEM"),
        matrix_node_name(current_node), game->matrix_tier,
        game_alert_name(game->matrix_alert_posture));
    text_at(
        canvas, ui_view, 4.0f, 4.0f,
        label, accent, 1);
}

static void draw_matrix(ki_td_soft_renderer *renderer,
                        const ki_td_view *world_view,
                        const ki_td_view *ui_view,
                        const game_state *game)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const chum_crew_member *operator =
        &game->crew[game->matrix_operator];
    const chum_cyberdeck *deck =
        game_content_cyberdeck(operator->deck_id);
    const chum_program_record *program =
        game_content_program((int)game->matrix_program);
    const chum_matrix_objective *objective =
        game_content_matrix_objective(game->matrix_objective_id);
    const chum_matrix_system *system =
        game_content_matrix_system(game->matrix_system_id);
    const chum_matrix_ice *ice =
        game->matrix_ice_id >= 0 &&
        game->matrix_ice_id < CHUM_MATRIX_ICE_COUNT ?
        game_content_matrix_ice(game->matrix_ice_id) : NULL;
    char label[176];
    char links[5];
    char current_node;
    int exit_x = -1;
    int exit_y = -1;
    int link_count = 0;
    int load_cost = program && deck ?
        (program->load_cost - deck->load_speed > 1 ?
         program->load_cost - deck->load_speed : 1) : 0;
    int x;
    int y;
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y) {
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x) {
            char node = game_matrix_node(game, x, y);
            if (node == 'E') {
                exit_x = x;
                exit_y = y;
            }
        }
    }
    current_node =
        game_matrix_node(game, game->matrix_x, game->matrix_y);
    if (game_matrix_node(
            game, game->matrix_x, game->matrix_y - 1) != '#')
        links[link_count++] = 'U';
    if (game_matrix_node(
            game, game->matrix_x + 1, game->matrix_y) != '#')
        links[link_count++] = 'R';
    if (game_matrix_node(
            game, game->matrix_x, game->matrix_y + 1) != '#')
        links[link_count++] = 'D';
    if (game_matrix_node(
            game, game->matrix_x - 1, game->matrix_y) != '#')
        links[link_count++] = 'L';
    if (link_count == 0) links[link_count++] = '-';
    links[link_count] = '\0';
    draw_matrix_perspective_stage(
        renderer, world_view, ui_view, game,
        system, program, ice, current_node);
    if (game->matrix_map_visible != 0)
        draw_matrix_topology_overlay(
            renderer, world_view, game);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 148.0f,
        256.0f, 76.0f, UINT32_C(0x071018), 0.97f);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 148.0f,
        256.0f, 2.0f, UINT32_C(0x4fd9d2), 1.0f);
    (void)snprintf(
        label, sizeof label,
        "NODE %.9s %d,%d LINKS %s EXIT %d,%d",
        matrix_node_name(current_node),
        game->matrix_x, game->matrix_y, links,
        exit_x, exit_y);
    text_at(canvas, ui_view, 4.0f, 153.0f, label,
            GAME_PROFILE.text, 1);
    (void)snprintf(
        label, sizeof label,
        "AP%d/%d P%d/%d+%d D%d/%d",
        game->matrix_ap, deck && deck->processing >= 7 ? 4 : 3,
        game->matrix_persona, game->matrix_persona_max,
        game->matrix_shield, operator->deck_condition,
        deck ? deck->max_condition : 0);
    text_at(canvas, ui_view, 4.0f, 164.0f, label,
            UINT32_C(0x4fd9d2), 1);
    if (game->matrix_return_mode == GAME_MODE_ENCOUNTER) {
        (void)snprintf(
            label, sizeof label,
            "HOST EXPOSED %.8s %d/%d TRACE %d%%",
            game_crew_member_name(game, game->matrix_operator),
            operator->hp, operator->max_hp, game->trace);
    } else {
        (void)snprintf(
            label, sizeof label,
            "TRACE %.9s %d%% MOVE 1AP",
            game_matrix_trace_stage_name(game->matrix_trace_stage),
            game->trace);
    }
    text_at(canvas, ui_view, 4.0f, 175.0f,
            label, GAME_PROFILE.enemy, 1);
    (void)snprintf(
        label, sizeof label, ">%.8s %.5s R%d CD%d %s",
        program ? program->name : "NONE",
        program ? game_program_role_name(program->role) : "NONE",
        program ? program->rating : 0,
        program ? operator->program_cooldown[
            (int)game->matrix_program] : 0,
        program &&
        (operator->active_program_mask &
         (UINT32_C(1) << (unsigned int)game->matrix_program)) != 0u ?
        "ACTIVE" : "STORED");
    text_at(canvas, ui_view, 4.0f, 186.0f, label,
            GAME_PROFILE.player, 1);
    (void)snprintf(
        label, sizeof label,
        "RUN1AP LOAD%dAP MEM%d/%d STORE%d/%d",
        load_cost, game_program_memory_used(operator),
        deck ? deck->memory : 0,
        game_matrix_storage_used(operator),
        deck ? deck->storage : 0);
    text_at(canvas, ui_view, 4.0f, 197.0f,
            label, GAME_PROFILE.accent, 1);
    (void)snprintf(
        label, sizeof label,
        "OBJ %.8s>%.6s ICE %.6s:%d B%d",
        objective ? game_matrix_objective_name(objective->kind) : "NONE",
        objective ?
        game_content_program((int)objective->required_effect)->name : "NONE",
        ice ? ice->name : "CLEAR", game->matrix_ice_hp,
        game->matrix_blocked != 0 ? 1 : 0);
    text_at(canvas, ui_view, 4.0f, 208.0f, label,
            GAME_PROFILE.text, 1);
}

static size_t wrap_dialogue_prompt(
    const char *prompt, char wrapped[2][37], const char *lines[2])
{
    size_t length;
    size_t minimum_split;
    size_t split;
    size_t second;
    if (!prompt || !wrapped || !lines) return 0u;
    length = strlen(prompt);
    if (length <= 36u) {
        (void)snprintf(wrapped[0], sizeof wrapped[0], "%s", prompt);
        lines[0] = wrapped[0];
        return 1u;
    }
    minimum_split = length > 36u ? length - 36u : 0u;
    split = 36u;
    while (split > minimum_split && prompt[split] != ' ') split--;
    if (split == minimum_split && prompt[split] != ' ') split = 36u;
    (void)memcpy(wrapped[0], prompt, split);
    wrapped[0][split] = '\0';
    second = split;
    while (prompt[second] == ' ') second++;
    (void)snprintf(
        wrapped[1], sizeof wrapped[1], "%.36s", prompt + second);
    lines[0] = wrapped[0];
    lines[1] = wrapped[1];
    return 2u;
}

static size_t wrap_dialogue_summary(
    const char *summary, char wrapped[3][58], const char *lines[3])
{
    const char *cursor = summary;
    size_t line_count = 0u;
    if (!summary || !wrapped || !lines) return 0u;
    while (*cursor != '\0' && line_count < 3u) {
        size_t remaining = strlen(cursor);
        size_t take = remaining < 57u ? remaining : 57u;
        size_t next = take;
        if (remaining > take) {
            size_t split = take;
            while (split > 0u && cursor[split] != ' ' &&
                   cursor[split] != '+' && cursor[split] != '/')
                split--;
            if (split > 0u) {
                take = split;
                next = split;
                while (cursor[next] == ' ' || cursor[next] == '+' ||
                       cursor[next] == '/')
                    next++;
            }
        }
        (void)memcpy(wrapped[line_count], cursor, take);
        wrapped[line_count][take] = '\0';
        lines[line_count] = wrapped[line_count];
        line_count++;
        cursor += next;
    }
    return line_count;
}

#if defined(__GNUC__) || defined(__clang__)
#define CHUM_RENDER_NOINLINE __attribute__((noinline))
#else
#define CHUM_RENDER_NOINLINE
#endif

static CHUM_RENDER_NOINLINE void draw_dialogue_summary_wrapped(
    sr_canvas *canvas, const ki_td_view *view,
    const char *summary, uint32_t color)
{
    char wrapped[3][58] = {{0}};
    const char *lines[3] = {NULL, NULL, NULL};
    size_t line_count = wrap_dialogue_summary(summary, wrapped, lines);
    size_t index;
    for (index = 0u; index < line_count; ++index)
        text_at(
            canvas, view, 12.0f,
            211.0f - (float)(line_count - 1u - index) * 8.0f,
            lines[index], color, 1);
}

#undef CHUM_RENDER_NOINLINE

static const char *dialogue_text_speed_label(game_text_speed speed)
{
    static const char *const labels[] = {
        "SLOW", "NORMAL", "FAST", "INSTANT"
    };
    return speed >= GAME_TEXT_SPEED_SLOW &&
           speed <= GAME_TEXT_SPEED_INSTANT ?
           labels[(int)speed] : "TEXT";
}

static void draw_dialogue_identity_card(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const world_palette *palette, const ki_td_rgba8 *portrait,
    const char *identity)
{
    static const uint32_t skin_tones[] = {
        UINT32_C(0xe4b791), UINT32_C(0xc88e70),
        UINT32_C(0x9b6858), UINT32_C(0x704940),
        UINT32_C(0xd6a37d), UINT32_C(0x8a5949)
    };
    uint32_t seed = text_visual_seed(identity);
    uint32_t skin =
        skin_tones[seed %
                   (sizeof skin_tones / sizeof skin_tones[0])];
    uint32_t coat =
        (seed & UINT32_C(1)) != 0u ?
        GAME_PROFILE.accent : palette->warm;
    int hair = (int)((seed >> 5) % UINT32_C(7));
    int gear = (int)((seed >> 11) % UINT32_C(8));
    int scan;
    ki_td_soft_fill_rect(
        renderer, view, 8.0f, 26.0f, 88.0f, 88.0f,
        GAME_PROFILE.accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 10.0f, 28.0f, 84.0f, 84.0f,
        UINT32_C(0x0a1218), 1.0f);
    if (portrait && ki_td_rgba8_is_valid(portrait)) {
        ki_td_soft_rgba_resized(
            renderer, view, 12.0f, 30.0f,
            portrait, 80, 80, 1.0f);
        return;
    }

    for (scan = 0; scan < 6; ++scan)
        ki_td_soft_line(
            renderer, view, 13.0f, 34.0f + (float)(scan * 13),
            91.0f, 34.0f + (float)(scan * 13),
            1.0f, palette->wall_shadow, 0.38f);
    ki_td_soft_fill_ellipse(
        renderer, view, 52.0f, 100.0f, 34.0f, 24.0f,
        coat, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 45.0f, 70.0f, 14.0f, 18.0f,
        skin, 1.0f);
    ki_td_soft_fill_ellipse(
        renderer, view, 52.0f, 58.0f, 18.0f, 22.0f,
        skin, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 32.0f, 55.0f, 4.0f, 9.0f,
        skin, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 68.0f, 55.0f, 4.0f, 9.0f,
        skin, 1.0f);

    if (hair == 0) {
        ki_td_soft_fill_rect(
            renderer, view, 34.0f, 38.0f, 36.0f, 9.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 34.0f, 45.0f, 7.0f, 18.0f,
            palette->wall_shadow, 1.0f);
    } else if (hair == 1) {
        ki_td_soft_fill_rect(
            renderer, view, 34.0f, 38.0f, 36.0f, 7.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_line(
            renderer, view, 38.0f, 42.0f,
            31.0f, 70.0f, 6.0f,
            palette->wall_shadow, 1.0f);
    } else if (hair == 2) {
        ki_td_soft_line(
            renderer, view, 35.0f, 46.0f,
            47.0f, 34.0f, 8.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_line(
            renderer, view, 47.0f, 34.0f,
            70.0f, 45.0f, 8.0f,
            palette->wall_shadow, 1.0f);
    } else if (hair == 3) {
        ki_td_soft_fill_rect(
            renderer, view, 31.0f, 39.0f, 42.0f, 7.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 39.0f, 33.0f, 26.0f, 7.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 32.0f, 46.0f, 5.0f, 18.0f,
            palette->wall_shadow, 1.0f);
    } else if (hair == 4) {
        ki_td_soft_fill_rect(
            renderer, view, 33.0f, 39.0f, 8.0f, 31.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 63.0f, 39.0f, 8.0f, 31.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 38.0f, 35.0f, 28.0f, 8.0f,
            palette->wall_shadow, 1.0f);
    } else if (hair == 5) {
        ki_td_soft_line(
            renderer, view, 36.0f, 44.0f,
            49.0f, 32.0f, 7.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_line(
            renderer, view, 49.0f, 32.0f,
            55.0f, 43.0f, 7.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 56.0f, 38.0f, 14.0f, 7.0f,
            palette->wall_shadow, 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, 36.0f, 39.0f, 32.0f, 5.0f,
            palette->wall_shadow, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 42.0f, 35.0f, 20.0f, 4.0f,
            palette->wall_shadow, 1.0f);
    }

    ki_td_soft_fill_rect(
        renderer, view, 39.0f, 53.0f, 9.0f, 3.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 56.0f, 53.0f, 9.0f, 3.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 43.0f, 54.0f, 3.0f, 2.0f,
        GAME_PROFILE.accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 58.0f, 54.0f, 3.0f, 2.0f,
        GAME_PROFILE.accent, 1.0f);
    ki_td_soft_line(
        renderer, view, 47.0f, 68.0f,
        57.0f, 68.0f, 2.0f,
        palette->wall_shadow, 0.9f);

    if (gear == 0) {
        ki_td_soft_fill_rect(
            renderer, view, 37.0f, 51.0f, 30.0f, 7.0f,
            GAME_PROFILE.accent, 0.82f);
        ki_td_soft_fill_rect(
            renderer, view, 42.0f, 53.0f, 20.0f, 3.0f,
            UINT32_C(0x091018), 1.0f);
    } else if (gear == 1) {
        ki_td_soft_line(
            renderer, view, 65.0f, 58.0f,
            78.0f, 74.0f, 3.0f,
            GAME_PROFILE.accent, 1.0f);
        ki_td_soft_fill_circle(
            renderer, view, 79.0f, 75.0f,
            3.0f, GAME_PROFILE.accent, 1.0f);
    } else if (gear == 2) {
        ki_td_soft_fill_rect(
            renderer, view, 30.0f, 77.0f, 15.0f, 22.0f,
            palette->wall_light, 0.9f);
        ki_td_soft_line(
            renderer, view, 33.0f, 81.0f,
            42.0f, 96.0f, 2.0f,
            GAME_PROFILE.accent, 1.0f);
    } else if (gear == 3) {
        ki_td_soft_line(
            renderer, view, 38.0f, 79.0f,
            65.0f, 104.0f, 5.0f,
            GAME_PROFILE.accent, 0.88f);
    } else if (gear == 4) {
        ki_td_soft_fill_rect(
            renderer, view, 66.0f, 48.0f, 8.0f, 24.0f,
            palette->wall_light, 0.92f);
        ki_td_soft_fill_rect(
            renderer, view, 68.0f, 53.0f, 4.0f, 4.0f,
            GAME_PROFILE.accent, 1.0f);
    } else if (gear == 5) {
        ki_td_soft_line(
            renderer, view, 34.0f, 80.0f,
            52.0f, 91.0f, 4.0f,
            GAME_PROFILE.accent, 1.0f);
        ki_td_soft_line(
            renderer, view, 70.0f, 80.0f,
            52.0f, 91.0f, 4.0f,
            GAME_PROFILE.accent, 1.0f);
    } else if (gear == 6) {
        ki_td_soft_fill_rect(
            renderer, view, 33.0f, 81.0f, 38.0f, 5.0f,
            palette->wall_light, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 43.0f, 80.0f, 18.0f, 13.0f,
            coat, 1.0f);
    } else {
        ki_td_soft_fill_circle(
            renderer, view, 52.0f, 88.0f, 10.0f,
            GAME_PROFILE.accent, 0.58f);
        ki_td_soft_fill_circle(
            renderer, view, 52.0f, 88.0f, 6.0f,
            UINT32_C(0x091018), 1.0f);
    }

    for (scan = 0; scan < 4; ++scan)
        if ((seed & (UINT32_C(1) << (scan + 17))) != 0u)
            ki_td_soft_fill_rect(
                renderer, view, 17.0f + (float)(scan * 7),
                106.0f, 4.0f, 2.0f,
                GAME_PROFILE.accent, 0.84f);
}

static void draw_dialogue(ki_td_soft_renderer *renderer,
                          const ki_td_view *world_view,
                          const ki_td_view *ui_view,
                          const game_state *game)
{
    const chum_dialogue *dialogue = game_content_dialogue(game->dialogue_id);
    const chum_area *area = game_content_area(game->area_id);
    const world_palette *palette = palette_for_area(area);
    const char *localized_prompt;
    const char *localized_speaker;
    char wrapped[2][37];
    const char *lines[2];
    char revealed[CHUM_CINEMATIC_CAPTION_LINES][256] = {{0}};
    const char *visible_lines[CHUM_CINEMATIC_CAPTION_LINES] = {NULL};
    ki_td_rgba8 portrait;
    const ki_td_rgba8 *selected_portrait = NULL;
    size_t line_count;
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char header[48];
    char controls[80];
    char selected_summary[CHUM_DIALOGUE_REQUIREMENT_SUMMARY_BYTES] =
        "WAIT FOR PROMPT";
    int portrait_column;
    int portrait_row;
    int visible_index = 0;
    bool text_complete;
    size_t index;
    if (!dialogue) return;
    localized_prompt = game_l10n_source(dialogue->prompt);
    localized_speaker = game_l10n_source(dialogue->speaker);
    text_complete =
        game_accessibility_current_text_complete(game);
    line_count = wrap_dialogue_prompt(localized_prompt, wrapped, lines);
    revealed_lines(
        game, lines, line_count, revealed, visible_lines);
    if (game_dialogue_portrait_cell(
            game->dialogue_id, &portrait_column, &portrait_row) &&
        portrait_cell(portrait_column, portrait_row, &portrait))
        selected_portrait = &portrait;
    (void)snprintf(
        controls, sizeof controls,
        controller_prompts(game) ?
        "A %s  B BACK  %s  H%d/%d" :
        "ENTER %s  ESC BACK  %s  H%d/%d",
        text_complete ? "PICK" : "REVEAL",
        dialogue_text_speed_label(game->accessibility_text_speed),
        game_dialogue_history_count(game), CHUM_DIALOGUE_COUNT);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 0.0f, 320.0f, 240.0f,
        UINT32_C(0x070b0f), 1.0f);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 0.0f, 320.0f, 24.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 23.0f, 320.0f, 2.0f,
        GAME_PROFILE.accent, 1.0f);
    text_at(
        canvas, ui_view, 8.0f, 7.0f,
        "CONVERSATION", GAME_PROFILE.accent, 1);
    (void)snprintf(
        header, sizeof header, "DECISION %02d/%02d",
        game->dialogue_id + 1, CHUM_DIALOGUE_COUNT);
    text_at(
        canvas, ui_view, 200.0f, 7.0f,
        header, GAME_PROFILE.text, 1);
    draw_dialogue_identity_card(
        renderer, world_view, palette,
        selected_portrait, localized_speaker);
    text_at(
        canvas, ui_view, 104.0f, 33.0f,
        localized_speaker, palette->warm,
        strlen(localized_speaker) <= 12u ? 2 : 1);
    text_at(
        canvas, ui_view, 104.0f, 58.0f,
        "PORTRAIT VERIFIED",
        GAME_PROFILE.accent, 1);
    (void)snprintf(
        header, sizeof header, "AREA %.20s",
        area ? game_l10n_source(area->name) : "UNKNOWN");
    text_at(
        canvas, ui_view, 104.0f, 72.0f,
        header, GAME_PROFILE.text, 1);
    text_at(
        canvas, ui_view, 104.0f, 91.0f,
        text_complete ? "CHOOSE A RESPONSE" : "LISTENING...",
        text_complete ? palette->warm : GAME_PROFILE.text, 1);
    ki_td_soft_fill_rect(
        renderer, world_view, 8.0f, 116.0f, 304.0f, 38.0f,
        GAME_PROFILE.accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, world_view, 10.0f, 118.0f, 300.0f, 34.0f,
        UINT32_C(0x0b1217), 1.0f);
    for (index = 0u; index < line_count; ++index)
        text_at(
            canvas, ui_view, 16.0f,
            121.0f + (float)index * 13.0f,
            visible_lines[index] ? visible_lines[index] : "",
            GAME_PROFILE.text, 1);
    for (index = 0u; index < dialogue->choice_count; ++index) {
        const chum_dialogue_choice *choice = &dialogue->choices[index];
        chum_dialogue_requirement_report report;
        char reason[40];
        char label[48];
        char gate[24];
        float row_y;
        bool selected = (int)index == game->dialogue_cursor;
        bool available;
        if (!game_dialogue_choice_visible(game, choice)) continue;
        row_y = 156.0f + (float)visible_index * 13.0f;
        available = game_dialogue_choice_available(
            game, choice, reason, sizeof reason);
        (void)game_dialogue_choice_requirements(game, choice, &report);
        ki_td_soft_fill_rect(
            renderer, world_view, 10.0f, row_y,
            300.0f, 12.0f,
            selected ? palette->wall : UINT32_C(0x0c1419),
            selected ? 1.0f : 0.94f);
        if (selected) {
            ki_td_soft_fill_rect(
                renderer, world_view, 10.0f, row_y,
                3.0f, 12.0f,
                available ? palette->warm : GAME_PROFILE.hazard,
                1.0f);
            ki_td_soft_line(
                renderer, world_view, 306.0f, row_y + 2.0f,
                306.0f, row_y + 10.0f, 1.0f,
                available ? palette->warm : GAME_PROFILE.hazard,
                1.0f);
        }
        (void)snprintf(
            label, sizeof label, "%c%d %.22s",
            selected ? '>' : ' ', visible_index + 1,
            game_l10n_source(choice->label));
        if (!text_complete)
            (void)snprintf(gate, sizeof gate, "WAIT");
        else if (report.required_count > 1)
            (void)snprintf(
                gate, sizeof gate, "%d/%d %s",
                report.met_count, report.required_count,
                available ? "READY" : "MET");
        else if (choice->skill >= 0 &&
            (available || strcmp(reason, "SKILL TOO LOW") == 0))
            (void)snprintf(
                gate, sizeof gate, "%.5s %d/%d",
                game_skill_name((chum_skill)choice->skill),
                game_dialogue_choice_score(game, choice),
                choice->difficulty);
        else
            (void)snprintf(
                gate, sizeof gate, "%.10s",
                game_l10n_source(reason));
        text_at(
            canvas, ui_view, 16.0f, row_y + 2.0f,
            label,
            selected ? (available ? GAME_PROFILE.accent :
                                    GAME_PROFILE.hazard) :
                       (available ? GAME_PROFILE.text : GAME_PROFILE.wall),
            1);
        text_at(
            canvas, ui_view, 222.0f, row_y + 2.0f,
            gate,
            available ? palette->warm : GAME_PROFILE.hazard,
            1);
        if (selected && text_complete)
            (void)game_dialogue_choice_requirement_summary(
                game, choice, selected_summary,
                sizeof selected_summary);
        visible_index++;
    }
    if (text_complete && strlen(selected_summary) > 57u)
        draw_dialogue_summary_wrapped(
            canvas, ui_view, selected_summary, GAME_PROFILE.text);
    else
        text_at(
            canvas, ui_view, 12.0f, 210.0f,
            selected_summary,
            text_complete ? GAME_PROFILE.text : GAME_PROFILE.wall, 1);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 220.0f, 320.0f, 20.0f,
        palette->wall_shadow, 1.0f);
    ki_td_soft_fill_rect(
        renderer, world_view, 0.0f, 220.0f, 320.0f, 1.0f,
        GAME_PROFILE.accent, 1.0f);
    text_at(
        canvas, ui_view, 8.0f, 226.0f,
        controls, GAME_PROFILE.text, 1);
}

static void draw_cinematic_gameplay_bridge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    ki_td_view bridge_view;
    uint32_t elapsed;
    int shift;
    int shutter;
    if (!renderer || !view || !game ||
        game->cinematic_reduced_motion != 0)
        return;
    elapsed = game->cinematic_elapsed_ticks;
    if (elapsed >= CINEMATIC_BRIDGE_TICKS) return;
    shift = (int)(
        (elapsed * UINT32_C(8) / CINEMATIC_BRIDGE_TICKS) *
        UINT32_C(8));
    shutter = 24 - (int)(
        elapsed * UINT32_C(24) / CINEMATIC_BRIDGE_TICKS);
    bridge_view = *view;
    ki_td_view_set_offset(&bridge_view, shift, 0);
    draw_world_party_rail(renderer, &bridge_view, game);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 28.0f,
        (float)shutter, 28.0f, UINT32_C(0x07131e), 0.94f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 59.0f,
        (float)(shutter / 2), 44.0f,
        UINT32_C(0x0e202c), 0.88f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 106.0f,
        (float)shutter, 31.0f, UINT32_C(0x07131e), 0.94f);
    ki_td_soft_fill_rect(
        renderer, view, (float)shutter - 2.0f, 28.0f,
        2.0f, 109.0f, GAME_PROFILE.accent, 0.82f);
}

static void draw_story_speaker_chip(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const ki_td_rgba8 *portrait)
{
    if (!renderer || !view || !portrait ||
        !ki_td_rgba8_is_valid(portrait))
        return;
    ki_td_soft_fill_rect(
        renderer, view, 272.0f, 28.0f, 40.0f, 42.0f,
        GAME_PROFILE.background, 0.94f);
    ki_td_soft_fill_rect(
        renderer, view, 274.0f, 30.0f, 36.0f, 36.0f,
        GAME_PROFILE.accent, 1.0f);
    ki_td_soft_rgba_resized(
        renderer, view, 276.0f, 32.0f, portrait, 32, 32, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 274.0f, 68.0f, 36.0f, 2.0f,
        GAME_PROFILE.player, 1.0f);
}

static void draw_cinematic(ki_td_soft_renderer *renderer,
                           const ki_td_view *view,
                           const game_state *game)
{
    const chum_cinematic *cinematic =
        game_content_cinematic(game->cinematic_id);
    const kilix_asset_image *asset = NULL;
    const chum_cinematic_caption *caption;
    ki_td_rgba8 image;
    ki_td_rgba8 crop;
    kilix_ui_style style =
        game_ui_style(GAME_PROFILE.background, GAME_PROFILE.accent);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char chapter[96];
    char prompt[96];
    char revealed[CHUM_CINEMATIC_CAPTION_LINES][256] = {{0}};
    const char *visible_lines[CHUM_CINEMATIC_CAPTION_LINES] = {NULL};
    ki_td_rgba8 speaker_portrait;
    const ki_td_rgba8 *selected_portrait = NULL;
    int portrait_column;
    int portrait_row;
    int crop_x = 0;
    int crop_y = 0;
    int crop_width;
    int crop_height;
    uint32_t progress;
    bool runtime_ready = false;
    if (!cinematic || game->cinematic_page < 0 ||
        (size_t)game->cinematic_page >= cinematic->caption_count)
        return;
    if (game->cinematic_id >= 0 &&
        game->cinematic_id < CHUM_CINEMATIC_MAX) {
        asset = game_cinematics[game->cinematic_id];
        runtime_ready = ki_td_rgba8_is_valid(
            &game_cinematic_runtime[game->cinematic_id]);
    }
    if (runtime_ready ||
        (kilix_asset_image_is_valid(asset) &&
         asset->width <= (uint32_t)INT_MAX &&
         asset->height <= (uint32_t)INT_MAX)) {
        if (runtime_ready)
            image = game_cinematic_runtime[game->cinematic_id];
        else {
            image = ki_td_rgba8_make(
                asset->pixels, (int)asset->width, (int)asset->height);
            image.stride = asset->stride;
        }
        crop_width = image.width;
        crop_height = image.height;
        if (!game->cinematic_reduced_motion) {
            progress = game->cinematic_elapsed_ticks;
            if (progress > CINEMATIC_MOTION_TICKS)
                progress = CINEMATIC_MOTION_TICKS;
            crop_x = (int)(
                (runtime_ready ? UINT32_C(12) : UINT32_C(48)) *
                progress / CINEMATIC_MOTION_TICKS);
            crop_y = (int)(
                (runtime_ready ? UINT32_C(7) : UINT32_C(27)) *
                progress / CINEMATIC_MOTION_TICKS);
            crop_width -= crop_x * 2;
            crop_height -= crop_y * 2;
        }
        crop = ki_td_rgba8_subimage(&image, crop_x, crop_y,
                                    crop_width, crop_height);
        ki_td_soft_rgba_resized(renderer, view, 0.0f, 0.0f, &crop,
                                GAME_LOGICAL_WIDTH, 180, 1.0f);
    } else {
        ki_td_soft_fill_rect(renderer, view, 0.0f, 0.0f,
                             GAME_LOGICAL_WIDTH, 180.0f,
                             GAME_PROFILE.panel, 1.0f);
        draw_backdrop(renderer, view, game);
        text_at(canvas, view, 87.0f, 82.0f, "ILLUSTRATION UNAVAILABLE",
                GAME_PROFILE.text, 1);
    }
    draw_cinematic_gameplay_bridge(renderer, view, game);
    ki_td_soft_fill_rect(renderer, view, 0.0f, 0.0f,
                         GAME_LOGICAL_WIDTH, 25.0f,
                         GAME_PROFILE.background, 0.82f);
    (void)snprintf(chapter, sizeof chapter, "%s // %s",
                   game_l10n_source(cinematic->title),
                   game_l10n_source(cinematic->chapter));
    text_at(canvas, view, 8.0f, 7.0f, chapter, GAME_PROFILE.accent, 1);

    caption = &cinematic->captions[game->cinematic_page];
    if (game_speaker_portrait_cell(
            caption->speaker, true,
            &portrait_column, &portrait_row) &&
        portrait_cell(
            portrait_column, portrait_row, &speaker_portrait))
        selected_portrait = &speaker_portrait;
    revealed_lines(
        game, caption->lines, caption->line_count,
        revealed, visible_lines);
    style.row_height = 16;
    style.padding = 6;
    style.panel_alpha = 0.94f;
    if (controller_prompts(game)) {
        (void)snprintf(
            prompt, sizeof prompt,
            (size_t)(game->cinematic_page + 1) <
                cinematic->caption_count ?
            "A %d/%zu  LB/RB CMD  X %.24s" :
            "A CLOSE %d/%zu  LB/RB CMD  X %.24s",
            game->cinematic_page + 1, cinematic->caption_count,
            game_input_command_label(game));
    } else if ((size_t)(game->cinematic_page + 1) <
               cinematic->caption_count) {
        (void)snprintf(
            prompt, sizeof prompt, "ENTER %d/%zu  %s S SKIP  M",
            game->cinematic_page + 1, cinematic->caption_count,
            game->accessibility_hold_actions ==
                GAME_HOLD_ACTIONS_TOGGLE ? "TOGGLE" : "HOLD");
    } else {
        (void)snprintf(
            prompt, sizeof prompt,
            "ENTER CLOSE %d/%zu  %s S SKIP  M",
            game->cinematic_page + 1, cinematic->caption_count,
            game->accessibility_hold_actions ==
                GAME_HOLD_ACTIONS_TOGGLE ? "TOGGLE" : "HOLD");
    }
    draw_story_speaker_chip(
        renderer, view, selected_portrait);
    kilix_ui_draw_dialogue(
        renderer, view, (ki_td_rect){8, 142, 304, 90}, &style, NULL,
        NULL,
        game_l10n_source(caption->speaker),
        visible_lines, caption->line_count, game_l10n_source(prompt));
}

static void draw_interlude(ki_td_soft_renderer *renderer,
                           const ki_td_view *view,
                           const game_state *game)
{
    const chum_interlude *interlude =
        game_content_interlude(game->interlude_id);
    const chum_cinematic_caption *page;
    const kilix_asset_image *asset = game_cinematics[0];
    kilix_ui_style style =
        game_ui_style(GAME_PROFILE.background, GAME_PROFILE.accent);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_rgba8 image;
    char prompt[96];
    char revealed[CHUM_CINEMATIC_CAPTION_LINES][256] = {{0}};
    const char *visible_lines[CHUM_CINEMATIC_CAPTION_LINES] = {NULL};
    ki_td_rgba8 speaker_portrait;
    const ki_td_rgba8 *selected_portrait = NULL;
    int portrait_column;
    int portrait_row;
    if (!interlude || game->interlude_page < 0 ||
        (size_t)game->interlude_page >= interlude->page_count)
        return;
    if (ki_td_rgba8_is_valid(&game_cinematic_runtime[0])) {
        image = game_cinematic_runtime[0];
        ki_td_soft_rgba_resized(renderer, view, 0.0f, 0.0f, &image,
                                GAME_LOGICAL_WIDTH, 180, 0.72f);
    } else if (kilix_asset_image_is_valid(asset) &&
        asset->width <= (uint32_t)INT_MAX &&
        asset->height <= (uint32_t)INT_MAX) {
        image = ki_td_rgba8_make(asset->pixels, (int)asset->width,
                                 (int)asset->height);
        image.stride = asset->stride;
        ki_td_soft_rgba_resized(renderer, view, 0.0f, 0.0f, &image,
                                GAME_LOGICAL_WIDTH, 180, 0.72f);
    } else {
        ki_td_soft_fill_rect(renderer, view, 0.0f, 0.0f,
                             GAME_LOGICAL_WIDTH, 180.0f,
                             GAME_PROFILE.panel, 1.0f);
    }
    ki_td_soft_fill_rect(renderer, view, 0.0f, 0.0f,
                         GAME_LOGICAL_WIDTH, 25.0f,
                         GAME_PROFILE.background, 0.88f);
    text_at(canvas, view, 8.0f, 7.0f, interlude->title,
            GAME_PROFILE.accent, 1);
    page = &interlude->pages[game->interlude_page];
    if (game_speaker_portrait_cell(
            page->speaker, true,
            &portrait_column, &portrait_row) &&
        portrait_cell(
            portrait_column, portrait_row, &speaker_portrait))
        selected_portrait = &speaker_portrait;
    revealed_lines(
        game, page->lines, page->line_count, revealed, visible_lines);
    style.row_height = 16;
    style.padding = 6;
    style.panel_alpha = 0.96f;
    if (controller_prompts(game))
        (void)snprintf(
            prompt, sizeof prompt,
            "A %d/%zu  B SKIP  LB/RB CMD  X %.20s",
            game->interlude_page + 1, interlude->page_count,
            game_input_command_label(game));
    else
        (void)snprintf(
            prompt, sizeof prompt,
            (size_t)(game->interlude_page + 1) < interlude->page_count ?
            "ENTER %d/%zu  ESC SKIP" : "ENTER CONNECT %d/%zu",
            game->interlude_page + 1, interlude->page_count);
    draw_story_speaker_chip(
        renderer, view, selected_portrait);
    kilix_ui_draw_dialogue(
        renderer, view, (ki_td_rect){8, 142, 304, 90}, &style, NULL,
        NULL,
        game_l10n_source(page->speaker),
        visible_lines, page->line_count, game_l10n_source(prompt));
}

static void draw_journal(ki_td_soft_renderer *renderer,
                         const ki_td_view *view,
                         const game_state *game)
{
    const char *items[CHUM_CINEMATIC_MAX];
    bool enabled[CHUM_CINEMATIC_MAX];
    kilix_ui_focus focus;
    kilix_ui_style style =
        game_ui_style(GAME_PROFILE.panel, GAME_PROFILE.accent);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const chum_cinematic *selected;
    char detail[128];
    int count = game_content_cinematic_count();
    int index;
    if (count < 1 || count > CHUM_CINEMATIC_MAX) return;
    for (index = 0; index < count; ++index) {
        const chum_cinematic *cinematic = game_content_cinematic(index);
        items[index] = game_l10n_source(
            cinematic ? cinematic->title : "UNKNOWN");
        enabled[index] =
            (game->cinematic_seen_mask &
             (UINT32_C(1) << (unsigned int)index)) != 0u;
    }
    style.row_height = 16;
    style.padding = 5;
    style.panel_alpha = 0.96f;
    kilix_ui_focus_init(&focus, (size_t)count,
                        count < 8 ? (size_t)count : 8u);
    focus.selected = (size_t)game->cinematic_journal_cursor;
    if (focus.selected >= focus.page_size)
        focus.first_visible = focus.selected - focus.page_size + 1u;
    kilix_ui_draw_panel(renderer, view, (ki_td_rect){8, 7, 304, 226},
                        &style, NULL);
    text_at(canvas, view, 18.0f, 16.0f, "CINEMATIC JOURNAL",
            GAME_PROFILE.accent, 2);
    kilix_ui_draw_list(renderer, view, (ki_td_rect){18, 43, 284, 148},
                       &style, NULL, &focus, items, enabled, (size_t)count);
    selected = game_content_cinematic(game->cinematic_journal_cursor);
    if (selected) {
        (void)snprintf(detail, sizeof detail, "%.46s", selected->chapter);
        text_at(canvas, view, 20.0f, 196.0f, detail, GAME_PROFILE.text, 1);
        (void)snprintf(detail, sizeof detail, "%.46s",
                       selected->story_beat);
        text_at(canvas, view, 20.0f, 207.0f, detail, GAME_PROFILE.text, 1);
    }
    if (controller_prompts(game)) {
        (void)snprintf(
            detail, sizeof detail,
            "D-PAD SELECT A REPLAY B CLOSE LB/RB CMD X %.18s",
            game_input_command_label(game));
        text_at(canvas, view, 20.0f, 220.0f, detail,
                GAME_PROFILE.accent, 1);
    } else {
        text_at(canvas, view, 20.0f, 220.0f,
                "UP/DOWN SELECT   ENTER REPLAY   ESC CLOSE",
                GAME_PROFILE.accent, 1);
    }
}

static void draw_two_lines(sr_canvas *canvas, const ki_td_view *view,
                           float x, float y, const char *text,
                           uint32_t color)
{
    char first[48];
    char second[48];
    size_t length;
    size_t split;
    if (!canvas || !view || !text) return;
    length = strlen(text);
    split = length < 45u ? length : 45u;
    while (split > 0u && split < length && text[split] != ' ') split--;
    if (split == 0u) split = length < 45u ? length : 45u;
    (void)snprintf(first, sizeof first, "%.*s", (int)split, text);
    while (split < length && text[split] == ' ') split++;
    (void)snprintf(second, sizeof second, "%.45s", text + split);
    text_at(canvas, view, x, y, first, color, 1);
    if (second[0] != '\0')
        text_at(canvas, view, x, y + 12.0f, second, color, 1);
}

static void draw_new_game(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game)
{
    static const char *const attribute_help[CHUM_ATTRIBUTE_COUNT] = {
        "POWER: physical force and maximum condition",
        "GRIT: durability, armor base, physical condition",
        "REFLEX: initiative, defense, firearms, security",
        "LOGIC: initiative and Matrix work",
        "WILL: Stun capacity and magic",
        "PRESENCE: social work and team influence"
    };
    const chum_starter_archetype *archetype =
        game_content_starter_archetype(game->starter_archetype);
    const chum_crew_member *member = &game->crew[0];
    chum_derived_stats derived;
    kilix_ui_style style =
        game_ui_style(GAME_PROFILE.panel, GAME_PROFILE.accent);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char line[160];
    int index;
    if (!archetype || !game_derive_stats(member, &derived)) return;
    kilix_ui_draw_panel(renderer, view, (ki_td_rect){8, 7, 304, 226},
                        &style, NULL);
    text_at(canvas, view, 18.0f, 16.0f, "BUILD YOUR RUNNER",
            GAME_PROFILE.accent, 2);
    if (game->onboarding_page == 0) {
        (void)snprintf(line, sizeof line, "<  %s // %s  >",
                       archetype->name, archetype->specialty);
        text_at(canvas, view, 22.0f, 47.0f, line,
                GAME_PROFILE.player, 1);
        draw_two_lines(canvas, view, 22.0f, 65.0f,
                       archetype->summary, GAME_PROFILE.text);
        (void)snprintf(
            line, sizeof line,
            "POW %d  GRT %d  RFX %d  LOG %d  WIL %d  PRE %d",
            member->attributes[0], member->attributes[1],
            member->attributes[2], member->attributes[3],
            member->attributes[4], member->attributes[5]);
        text_at(canvas, view, 22.0f, 96.0f, line,
                GAME_PROFILE.accent, 1);
        (void)snprintf(
            line, sizeof line,
            "FIRE %d CLOSE %d MATRIX %d SOCIAL %d",
            member->skills[0], member->skills[1],
            member->skills[2], member->skills[3]);
        text_at(canvas, view, 22.0f, 112.0f, line,
                GAME_PROFILE.text, 1);
        (void)snprintf(line, sizeof line, "SECURITY %d  MAGIC %d",
                       member->skills[4], member->skills[5]);
        text_at(canvas, view, 22.0f, 126.0f, line,
                GAME_PROFILE.text, 1);
        (void)snprintf(
            line, sizeof line, "LOADOUT: %s / %s / %s",
            game_content_equipment(member->weapon_id)->name,
            game_content_equipment(member->armor_id)->name,
            game_content_equipment(member->cyberware_id)->name);
        text_at(canvas, view, 22.0f, 146.0f, line,
                GAME_PROFILE.player, 1);
        (void)snprintf(
            line, sizeof line,
            "PHYS %d  STUN %d  INIT %d  DEF %d  ADV %d",
            derived.physical_max, derived.stun_max,
            derived.initiative, derived.defense, member->advancement);
        text_at(canvas, view, 22.0f, 162.0f, line,
                GAME_PROFILE.accent, 1);
        (void)snprintf(
            line, sizeof line, "ROSTER LOSS: %s  [L TOGGLE]",
            game_roster_loss_mode_name(
                game_roster_loss_mode_for(game)));
        text_at(canvas, view, 22.0f, 183.0f, line,
                GAME_PROFILE.player, 1);
        if (controller_prompts(game)) {
            (void)snprintf(
                line, sizeof line,
                "D-PAD CHOOSE A EXPLAIN LB/RB CMD X %.24s",
                game_input_command_label(game));
            text_at(canvas, view, 22.0f, 205.0f, line,
                    GAME_PROFILE.text, 1);
        } else {
            text_at(canvas, view, 22.0f, 205.0f,
                    "LEFT/RIGHT CHOOSE  L LOSS MODE  ENTER EXPLAIN",
                    GAME_PROFILE.text, 1);
        }
    } else if (game->onboarding_page == 1) {
        text_at(canvas, view, 22.0f, 47.0f,
                "ATTRIBUTES // EVERY POINT HAS A VISIBLE EFFECT",
                GAME_PROFILE.player, 1);
        for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
            text_at(canvas, view, 22.0f, 67.0f + (float)index * 17.0f,
                    attribute_help[index],
                    index == game->starter_archetype ?
                    GAME_PROFILE.accent : GAME_PROFILE.text, 1);
        text_at(canvas, view, 22.0f, 185.0f,
                "SKILLS ADD 2 TO THEIR FOCUSED SCORE PER RANK.",
                GAME_PROFILE.accent, 1);
        text_at(
            canvas, view, 22.0f, 205.0f,
            controller_prompts(game) ?
            "A COMMON DRILL  B BACK  LB/RB COMMAND" :
            "ENTER COMMON DRILL   ESC BACK",
            GAME_PROFILE.text, 1);
    } else {
        text_at(canvas, view, 22.0f, 47.0f,
                "COMMON DRILL // THREE ROUTES, ONE OBJECTIVE",
                GAME_PROFILE.player, 1);
        (void)snprintf(line, sizeof line,
                       "1 COMBAT  FIREARMS SCORE %d%s",
                       derived.firearm_score,
                       derived.firearm_score >= 15 ? "  READY" : "");
        text_at(canvas, view, 32.0f, 77.0f, line,
                derived.firearm_score >= 15 ?
                GAME_PROFILE.accent : GAME_PROFILE.text, 1);
        (void)snprintf(line, sizeof line,
                       "2 MATRIX  SYSTEM SCORE %d%s",
                       derived.matrix_score,
                       derived.matrix_score >= 15 ? "  READY" : "");
        text_at(canvas, view, 32.0f, 105.0f, line,
                derived.matrix_score >= 15 ?
                GAME_PROFILE.accent : GAME_PROFILE.text, 1);
        (void)snprintf(line, sizeof line,
                       "3 MAGIC   CHANNEL SCORE %d%s",
                       derived.magic_score,
                       derived.magic_score >= 15 ? "  READY" : "");
        text_at(canvas, view, 32.0f, 133.0f, line,
                derived.magic_score >= 15 ?
                GAME_PROFILE.accent : GAME_PROFILE.text, 1);
        text_at(canvas, view, 22.0f, 164.0f,
                "A SCORE OF 15 PASSES. YOUR SPECIALTY OPENS ITS ROUTE.",
                GAME_PROFILE.text, 1);
        if (controller_prompts(game)) {
            (void)snprintf(
                line, sizeof line,
                "LB/RB COMMAND X %.28s  B BACK",
                game_input_command_label(game));
            text_at(canvas, view, 22.0f, 205.0f, line,
                    GAME_PROFILE.accent, 1);
        } else {
            text_at(canvas, view, 22.0f, 205.0f,
                    "PRESS 1/2/3 TO RUN ROUTE   ESC BACK",
                    GAME_PROFILE.accent, 1);
        }
    }
    (void)snprintf(line, sizeof line, "%.70s", game->message);
    text_at(canvas, view, 22.0f, 219.0f, line, GAME_PROFILE.wall, 1);
}

static void format_character_preview_deltas(
    const chum_character_upgrade_preview *preview,
    char *line, size_t line_size)
{
    size_t used = 0u;
    int stat;
    if (!preview || !line || line_size == 0u) return;
    line[0] = '\0';
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat) {
        int written;
        size_t remaining;
        if ((preview->changed_mask &
             (UINT32_C(1) << (unsigned int)stat)) == 0u)
            continue;
        remaining = line_size - used;
        written = snprintf(
            line + used, remaining, "%s%s %d>%d",
            used == 0u ? "EFFECT " : "  ",
            game_derived_stat_abbreviation((chum_derived_stat)stat),
            game_derived_stat_value(
                &preview->before, (chum_derived_stat)stat),
            game_derived_stat_value(
                &preview->after, (chum_derived_stat)stat));
        if (written < 0) {
            line[0] = '\0';
            return;
        }
        if ((size_t)written >= remaining) {
            line[line_size - 1u] = '\0';
            return;
        }
        used += (size_t)written;
    }
    if (used == 0u)
        (void)snprintf(line, line_size, "EFFECT NO DERIVED CHANGE");
}

typedef enum workstation_emblem {
    WORKSTATION_EMBLEM_LOADOUT = 0,
    WORKSTATION_EMBLEM_VENDOR = 1,
    WORKSTATION_EMBLEM_SERVICE = 2,
    WORKSTATION_EMBLEM_TERMINAL = 3
} workstation_emblem;

static void draw_workstation_shell(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const char *title, const char *status, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    int y;
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 240.0f,
        UINT32_C(0x070b0f), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 24.0f,
        UINT32_C(0x182128), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 23.0f, 320.0f, 2.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 25.0f, 76.0f, 133.0f,
        UINT32_C(0x0c151b), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 74.0f, 25.0f, 2.0f, 133.0f,
        accent, 0.88f);
    ki_td_soft_fill_rect(
        renderer, view, 76.0f, 25.0f, 244.0f, 133.0f,
        UINT32_C(0x091116), 1.0f);
    for (y = 38; y < 158; y += 16)
        ki_td_soft_fill_rect(
            renderer, view, 78.0f, (float)y, 240.0f, 1.0f,
            UINT32_C(0x142229), 0.42f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 158.0f, 320.0f, 60.0f,
        UINT32_C(0x101920), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 158.0f, 320.0f, 2.0f,
        accent, 0.9f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 218.0f, 320.0f, 22.0f,
        UINT32_C(0x182128), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 218.0f, 320.0f, 1.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 4.0f, 4.0f, 2.0f, 2.0f,
        accent, 0.72f);
    ki_td_soft_fill_rect(
        renderer, view, 314.0f, 4.0f, 2.0f, 2.0f,
        accent, 0.72f);
    text_at(canvas, view, 9.0f, 7.0f, title, accent, 1);
    text_at(canvas, view, 188.0f, 7.0f, status,
            GAME_PROFILE.text, 1);
}

static void draw_workstation_footer(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const char *primary, const char *secondary, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    (void)accent;
    text_at(canvas, view, 7.0f, 220.0f, primary,
            GAME_PROFILE.text, 1);
    if (secondary && secondary[0] != '\0')
        text_at(canvas, view, 7.0f, 229.0f, secondary,
                GAME_PROFILE.wall, 1);
}

static void draw_workstation_wrapped(
    sr_canvas *canvas, const ki_td_view *view,
    float x, float y, const char *source,
    size_t maximum_characters, int maximum_lines,
    float line_step, uint32_t color)
{
    const char *text = game_l10n_source(source);
    int line_index;
    if (!canvas || !view || !text || maximum_characters == 0u ||
        maximum_characters > 60u || maximum_lines <= 0)
        return;
    for (line_index = 0;
         line_index < maximum_lines && text[0] != '\0';
         ++line_index) {
        char line[64];
        size_t future_capacity;
        size_t minimum_take;
        size_t remaining;
        size_t take;
        while (*text == ' ') text++;
        remaining = strlen(text);
        future_capacity = maximum_characters *
            (size_t)(maximum_lines - line_index - 1);
        minimum_take = maximum_lines >= 3 &&
            remaining > future_capacity ?
            remaining - future_capacity : 0u;
        take = remaining < maximum_characters ?
            remaining : maximum_characters;
        if (take < remaining) {
            size_t split = take;
            while (split > 0u && text[split] != ' ') split--;
            if (split > maximum_characters / 2u &&
                split + 1u >= minimum_take)
                take = split;
        }
        if (line_index + 1 == maximum_lines && take < remaining &&
            take >= 3u) {
            (void)memcpy(line, text, take - 3u);
            line[take - 3u] = '.';
            line[take - 2u] = '.';
            line[take - 1u] = '.';
            line[take] = '\0';
        } else {
            (void)memcpy(line, text, take);
            line[take] = '\0';
        }
        localized_text_at(
            canvas, view, x, y + (float)line_index * line_step,
            line, color, 1);
        text += take;
    }
}

static void draw_workstation_tab(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float y, const char *label, bool selected, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_soft_fill_rect(
        renderer, view, 6.0f, y, 62.0f, 12.0f,
        selected ? UINT32_C(0x24343a) : UINT32_C(0x0f1a20),
        1.0f);
    if (selected)
        ki_td_soft_fill_rect(
            renderer, view, 6.0f, y, 3.0f, 12.0f,
            accent, 1.0f);
    text_at(canvas, view, 12.0f, y + 2.0f, label,
            selected ? accent : GAME_PROFILE.text, 1);
}

static void draw_workstation_compact_tab(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float y, const char *label, bool selected, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_soft_fill_rect(
        renderer, view, 6.0f, y, 62.0f, 9.0f,
        selected ? UINT32_C(0x24343a) : UINT32_C(0x0f1a20),
        1.0f);
    if (selected)
        ki_td_soft_fill_rect(
            renderer, view, 6.0f, y, 3.0f, 9.0f,
            accent, 1.0f);
    text_at(canvas, view, 12.0f, y + 1.0f, label,
            selected ? accent : GAME_PROFILE.text, 1);
}

static void draw_workstation_row(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float y, bool selected, bool available, uint32_t accent)
{
    ki_td_soft_fill_rect(
        renderer, view, 80.0f, y - 2.0f, 234.0f, 12.0f,
        selected ? UINT32_C(0x203039) : UINT32_C(0x0b1419),
        selected ? 1.0f : 0.76f);
    if (selected) {
        ki_td_soft_fill_rect(
            renderer, view, 80.0f, y - 2.0f, 3.0f, 12.0f,
            available ? accent : GAME_PROFILE.hazard, 1.0f);
        ki_td_soft_line(
            renderer, view, 310.0f, y,
            310.0f, y + 6.0f, 1.0f,
            available ? accent : GAME_PROFILE.hazard, 1.0f);
    }
}

static void draw_workstation_half_row(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float x, float y, bool selected, uint32_t accent)
{
    ki_td_soft_fill_rect(
        renderer, view, x, y - 2.0f, 116.0f, 12.0f,
        selected ? UINT32_C(0x203039) : UINT32_C(0x0b1419),
        selected ? 1.0f : 0.76f);
    if (selected) {
        ki_td_soft_fill_rect(
            renderer, view, x, y - 2.0f, 3.0f, 12.0f,
            accent, 1.0f);
        ki_td_soft_line(
            renderer, view, x + 112.0f, y,
            x + 112.0f, y + 6.0f, 1.0f,
            accent, 1.0f);
    }
}

static void draw_workstation_portrait(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, int crew_index, uint32_t accent)
{
    ki_td_rgba8 portrait;
    int runner_id = crew_runner_identity(game, crew_index);
    ki_td_soft_fill_rect(
        renderer, view, 8.0f, 30.0f, 60.0f, 58.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 10.0f, 32.0f, 56.0f, 54.0f,
        UINT32_C(0x091116), 1.0f);
    if (portrait_cell(runner_id, 0, &portrait)) {
        ki_td_soft_rgba_resized(
            renderer, view, 11.0f, 33.0f,
            &portrait, 54, 52, 1.0f);
        return;
    }
    ki_td_soft_fill_circle(
        renderer, view, 38.0f, 48.0f, 11.0f,
        GAME_PROFILE.wall, 1.0f);
    ki_td_soft_fill_ellipse(
        renderer, view, 38.0f, 75.0f, 22.0f, 15.0f,
        GAME_PROFILE.ground, 1.0f);
}

static void draw_workstation_emblem(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    workstation_emblem emblem, uint32_t accent)
{
    int index;
    ki_td_soft_fill_rect(
        renderer, view, 9.0f, 31.0f, 58.0f, 47.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 11.0f, 33.0f, 54.0f, 43.0f,
        UINT32_C(0x091116), 1.0f);
    if (emblem == WORKSTATION_EMBLEM_LOADOUT) {
        ki_td_soft_fill_rect(
            renderer, view, 20.0f, 45.0f, 36.0f, 23.0f,
            UINT32_C(0x34434a), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 30.0f, 40.0f, 16.0f, 6.0f,
            UINT32_C(0x34434a), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 35.0f, 53.0f, 6.0f, 7.0f,
            accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 22.0f, 48.0f, 32.0f, 2.0f,
            GAME_PROFILE.wall, 1.0f);
    } else if (emblem == WORKSTATION_EMBLEM_VENDOR) {
        for (index = 0; index < 5; ++index)
            ki_td_soft_fill_rect(
                renderer, view, 17.0f + (float)index * 9.0f, 40.0f,
                8.0f, 10.0f,
                (index & 1) == 0 ? accent : UINT32_C(0x773e2e),
                1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 19.0f, 51.0f, 38.0f, 17.0f,
            UINT32_C(0x3a302a), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 15.0f, 67.0f, 46.0f, 3.0f,
            accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 25.0f, 55.0f, 7.0f, 7.0f,
            GAME_PROFILE.text, 0.8f);
    } else if (emblem == WORKSTATION_EMBLEM_SERVICE) {
        ki_td_soft_line(
            renderer, view, 17.0f, 53.0f,
            38.0f, 38.0f, 4.0f, accent, 1.0f);
        ki_td_soft_line(
            renderer, view, 38.0f, 38.0f,
            59.0f, 53.0f, 4.0f, accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 20.0f, 51.0f, 36.0f, 19.0f,
            UINT32_C(0x314047), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 35.0f, 54.0f, 6.0f, 14.0f,
            GAME_PROFILE.player, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 31.0f, 58.0f, 14.0f, 6.0f,
            GAME_PROFILE.player, 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, 17.0f, 38.0f, 42.0f, 29.0f,
            UINT32_C(0x334650), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 20.0f, 41.0f, 36.0f, 21.0f,
            UINT32_C(0x071116), 1.0f);
        for (index = 0; index < 3; ++index)
            ki_td_soft_fill_rect(
                renderer, view, 23.0f,
                45.0f + (float)index * 5.0f,
                22.0f + (float)index * 3.0f, 1.0f,
                accent, 0.78f);
        ki_td_soft_fill_rect(
            renderer, view, 29.0f, 69.0f, 18.0f, 3.0f,
            accent, 1.0f);
    }
}

static void draw_workstation_object_badge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int art_index, uint32_t accent)
{
    ki_td_rgba8 image;
    if (!object_art_cell(art_index, &image)) return;
    ki_td_soft_fill_rect(
        renderer, view, 11.0f, 33.0f, 54.0f, 43.0f,
        UINT32_C(0x091116), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 13.0f, 35.0f, 50.0f, 2.0f,
        accent, 0.72f);
    ki_td_soft_rgba_resized(
        renderer, view, 23.0f, 38.0f, &image, 32, 32, 1.0f);
}

static void draw_workstation_runner_badge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int runner_id, uint32_t accent)
{
    ki_td_rgba8 portrait;
    if (!portrait_cell(runner_id, 0, &portrait)) return;
    ki_td_soft_fill_rect(
        renderer, view, 11.0f, 33.0f, 54.0f, 43.0f,
        UINT32_C(0x091116), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 13.0f, 35.0f, 50.0f, 2.0f,
        accent, 0.72f);
    ki_td_soft_rgba_resized(
        renderer, view, 17.0f, 35.0f, &portrait, 42, 42, 1.0f);
}

static void draw_character_sheet(ki_td_soft_renderer *renderer,
                                 const ki_td_view *view,
                                 const game_state *game)
{
    const chum_crew_member *member = &game->crew[game->character_crew];
    const chum_starter_archetype *archetype =
        game_content_starter_archetype(game->starter_archetype);
    chum_derived_stats derived;
    chum_character_section section =
        (chum_character_section)game->character_section;
    const uint32_t accent = UINT32_C(0xd2a451);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char line[160];
    char status[64];
    int index;
    if (!game_derive_stats(member, &derived)) return;
    (void)snprintf(
        status, sizeof status, "%.10s // %.8s",
        game_crew_member_name(game, game->character_crew),
        game_runner_state_name(member->runner_state));
    draw_workstation_shell(
        renderer, view, "RUNNER RECORD", status, accent);
    draw_workstation_portrait(
        renderer, view, game, game->character_crew, accent);
    text_at(
        canvas, view, 8.0f, 92.0f,
        game_crew_member_name(game, game->character_crew),
        accent, 1);
    text_at(
        canvas, view, 8.0f, 103.0f,
        game->character_crew == 0 && archetype ?
        archetype->name :
        game_crew_member_specialty(game, game->character_crew),
        GAME_PROFILE.text, 1);
    draw_workstation_tab(
        renderer, view, 114.0f, "ATTR",
        section == CHUM_CHARACTER_ATTRIBUTES, accent);
    draw_workstation_tab(
        renderer, view, 129.0f, "SKILLS",
        section == CHUM_CHARACTER_SKILLS, accent);
    draw_workstation_tab(
        renderer, view, 144.0f, "DERIVED",
        section == CHUM_CHARACTER_DERIVED, accent);
    (void)snprintf(line, sizeof line,
                   "ADV %d  HP %d/%d  STUN %d/%d  EDGE %d/%d",
                   member->advancement, member->hp, member->max_hp,
                   member->stun, member->max_stun,
                   member->edge, member->max_edge);
    text_at(canvas, view, 84.0f, 31.0f, line,
            GAME_PROFILE.player, 1);
    text_at(
        canvas, view, 84.0f, 44.0f,
        section == CHUM_CHARACTER_ATTRIBUTES ?
        "> ATTRIBUTES" : "ATTRIBUTES",
        section == CHUM_CHARACTER_ATTRIBUTES ?
        accent : GAME_PROFILE.text, 1);
    text_at(
        canvas, view, 165.0f, 44.0f,
        section == CHUM_CHARACTER_SKILLS ? "> SKILLS" : "SKILLS",
        section == CHUM_CHARACTER_SKILLS ?
        accent : GAME_PROFILE.text, 1);
    text_at(
        canvas, view, 231.0f, 44.0f,
        section == CHUM_CHARACTER_DERIVED ? "> DERIVED" : "DERIVED",
        section == CHUM_CHARACTER_DERIVED ?
        accent : GAME_PROFILE.text, 1);

    if (section == CHUM_CHARACTER_ATTRIBUTES ||
        section == CHUM_CHARACTER_SKILLS) {
        chum_character_upgrade_preview preview;
        int count = section == CHUM_CHARACTER_ATTRIBUTES ?
                    CHUM_ATTRIBUTE_COUNT : CHUM_SKILL_COUNT;
        for (index = 0; index < count; ++index) {
            int cost = section == CHUM_CHARACTER_ATTRIBUTES ?
                       game_attribute_upgrade_cost(
                           member, (chum_attribute)index) :
                       game_skill_upgrade_cost(
                           member, (chum_skill)index);
            const char *name =
                section == CHUM_CHARACTER_ATTRIBUTES ?
                game_attribute_name((chum_attribute)index) :
                game_skill_name((chum_skill)index);
            int rank = section == CHUM_CHARACTER_ATTRIBUTES ?
                       member->attributes[index] :
                       member->skills[index];
            if (cost < 0)
                (void)snprintf(
                    line, sizeof line, "%c %-14s RANK %d  LOCKED",
                    game->character_cursor == index ? '>' : ' ',
                    name, rank);
            else
                (void)snprintf(
                    line, sizeof line,
                    "%c %-14s RANK %d>%d  COST %d",
                    game->character_cursor == index ? '>' : ' ',
                    name, rank, rank + 1, cost);
            draw_workstation_row(
                renderer, view, 59.0f + (float)index * 15.0f,
                game->character_cursor == index, cost >= 0, accent);
            text_at(
                canvas, view, 85.0f,
                59.0f + (float)index * 15.0f, line,
                game->character_cursor == index ?
                accent : GAME_PROFILE.text, 1);
        }
        if (!game_character_upgrade_preview(
                member, section, game->character_cursor, &preview))
            return;
        if (preview.available)
            (void)snprintf(
                line, sizeof line,
                "PREVIEW %d>%d  COST %d  %s",
                preview.current_rank, preview.next_rank,
                preview.cost,
                preview.affordable ? "READY" : "INSUFFICIENT ADV");
        else
            (void)snprintf(
                line, sizeof line,
                "PREVIEW RANK %d  LOCKED BY CAP OR PREREQUISITE",
                preview.current_rank);
        text_at(canvas, view, 9.0f, 166.0f, line,
                preview.available ?
                GAME_PROFILE.player : GAME_PROFILE.wall, 1);
        format_character_preview_deltas(
            &preview, line, sizeof line);
        text_at(canvas, view, 9.0f, 181.0f, line,
                GAME_PROFILE.player, 1);
    } else {
        chum_derived_stat selected =
            (chum_derived_stat)game->character_cursor;
        for (index = 0; index < CHUM_DERIVED_STAT_COUNT; ++index) {
            chum_derived_stat stat = (chum_derived_stat)index;
            int column = index / 5;
            int row = index % 5;
            float row_y = 60.0f + (float)row * 17.0f;
            (void)snprintf(
                line, sizeof line, "%c %-13s %3d",
                game->character_cursor == index ? '>' : ' ',
                game_derived_stat_name(stat),
                game_derived_stat_value(&derived, stat));
            draw_workstation_half_row(
                renderer, view,
                column == 0 ? 80.0f : 198.0f,
                row_y, game->character_cursor == index, accent);
            text_at(
                canvas, view, column == 0 ? 84.0f : 202.0f,
                row_y, line,
                game->character_cursor == index ?
                accent : GAME_PROFILE.text, 1);
        }
        (void)snprintf(
            line, sizeof line, "FORMULA %s",
            game_derived_stat_formula(selected));
        text_at(canvas, view, 9.0f, 166.0f, line,
                GAME_PROFILE.player, 1);
        (void)snprintf(
            line, sizeof line, "USE %s",
            game_derived_stat_purpose(selected));
        text_at(canvas, view, 9.0f, 183.0f, line,
                GAME_PROFILE.player, 1);
    }
    if (controller_prompts(game)) {
        (void)snprintf(
            line, sizeof line,
            "D-PAD SELECT A %s B CLOSE X NEXT PAGE",
            section == CHUM_CHARACTER_DERIVED ? "EXPLAIN" : "BUY");
    } else {
        (void)snprintf(
            line, sizeof line,
            "A/D RUNNER W/S SELECT X PAGE ENTER %s ESC CLOSE",
            section == CHUM_CHARACTER_DERIVED ? "EXPLAIN" : "BUY");
    }
    draw_workstation_wrapped(
        canvas, view, 9.0f, 204.0f, game->message,
        50u, 1, 11.0f, GAME_PROFILE.wall);
    draw_workstation_footer(
        renderer, view, line, "", accent);
}

static const char *economy_owner_name(const game_state *game, int owner)
{
    return owner < 0 ?
        "GROUP STASH" : game_crew_member_name(game, owner);
}

static const char *inventory_section_name(chum_inventory_section section)
{
    if (section == CHUM_INVENTORY_ITEMS) return "ITEMS";
    if (section == CHUM_INVENTORY_AMMO) return "AMMO";
    return "EQUIPMENT";
}

static int economy_art_index(
    chum_inventory_section section, int catalog_index)
{
    if (section == CHUM_INVENTORY_ITEMS)
        return item_art_index(catalog_index);
    if (section == CHUM_INVENTORY_EQUIPMENT)
        return equipment_art_index(catalog_index);
    return -1;
}

static const char *cyberware_effect_name(chum_cyberware_effect effect)
{
    static const char *const names[] = {
        "NONE", "REFLEX", "MATRIX", "CONTROL",
        "ARMOR", "RESILIENCE", "SENSOR"
    };
    return effect >= CHUM_CYBERWARE_NONE &&
           effect <= CHUM_CYBERWARE_SENSOR ?
           names[(int)effect] : "?";
}

static bool render_equipped(const chum_crew_member *member, int equipment_id)
{
    const chum_equipment *equipment =
        game_content_equipment(equipment_id);
    if (!member || !equipment) return false;
    if (equipment->slot == CHUM_SLOT_WEAPON)
        return member->weapon_id == equipment_id;
    if (equipment->slot == CHUM_SLOT_ARMOR)
        return member->armor_id == equipment_id;
    return (member->installed_cyberware_mask &
            (UINT32_C(1) << (unsigned int)equipment_id)) != 0u;
}

static const char *equipment_slot_name(chum_equipment_slot slot)
{
    static const char *const names[] = {
        "WEAPON", "ARMOR", "CYBER"
    };
    return slot >= CHUM_SLOT_WEAPON && slot <= CHUM_SLOT_CYBERWARE ?
           names[(int)slot] : "?";
}

static void append_equipment_stat_change(
    char *line, size_t line_size, const char *label,
    int before, int after)
{
    size_t used;
    if (!line || line_size == 0u || !label) return;
    used = strlen(line);
    if (used >= line_size - 1u) return;
    (void)snprintf(
        line + used, line_size - used,
        "%s%s %d>%d", used ? " " : "", label, before, after);
}

static void equipment_derived_change_line(
    const chum_equipment_preview *preview,
    char *line, size_t line_size)
{
    int stat;
    if (!preview || !line || line_size == 0u) return;
    line[0] = '\0';
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat) {
        chum_derived_stat derived = (chum_derived_stat)stat;
        if (derived == CHUM_DERIVED_MAGIC ||
            (preview->derived_changed_mask &
             (UINT32_C(1) << (unsigned int)stat)) == 0u)
            continue;
        append_equipment_stat_change(
            line, line_size,
            game_derived_stat_abbreviation(derived),
            game_derived_stat_value(
                &preview->derived_before, derived),
            game_derived_stat_value(
                &preview->derived_after, derived));
    }
    if (preview->armor_before != preview->armor_after)
        append_equipment_stat_change(
            line, line_size, "ARM",
            preview->armor_before, preview->armor_after);
    if (line[0] == '\0')
        (void)snprintf(
            line, line_size, "NO LIVE STAT CHANGE");
}

static void draw_equipment_preview(
    sr_canvas *canvas, const ki_td_view *view,
    const game_state *game, int owner, int equipment_id,
    float y)
{
    chum_equipment_preview preview;
    const chum_equipment *equipment =
        game_content_equipment(equipment_id);
    const chum_equipment *current;
    const char *ownership;
    char line[176];
    if (!canvas || !view || !game || !equipment ||
        !game_equipment_preview(
            game, owner, equipment_id, &preview))
        return;
    current = game_content_equipment(
        preview.current_equipment_id);
    ownership = preview.installed ? "INSTALLED" :
        (preview.equipped ? "EQUIPPED" :
         (preview.owned ? "OWNED" : "NEW"));
    if (equipment->slot == CHUM_SLOT_CYBERWARE)
        (void)snprintf(
            line, sizeof line,
            "CYBER %.16s C%d %s %s // LOAD %d>%d/%d %s",
            equipment->name, preview.price,
            preview.affordable ? "AFFORD" : "SHORT",
            ownership, preview.carry_before, preview.load_after,
            preview.carry_capacity,
            preview.carry_fits ? "FIT" : "FULL");
    else
        (void)snprintf(
            line, sizeof line,
            "%s %.12s>%.12s C%d %s // %s",
            equipment_slot_name(equipment->slot),
            current ? current->name : "NONE",
            equipment->name, preview.price,
            preview.affordable ? "AFFORD" : "SHORT",
            ownership);
    text_at(canvas, view, 18.0f, y, line, GAME_PROFILE.player, 1);

    if (equipment->slot == CHUM_SLOT_WEAPON) {
        (void)snprintf(
            line, sizeof line,
            "%s // PWR %d>%d RNG %d>%d OPT %d>%d AP %d>%d",
            game_weapon_role_name(equipment->weapon_role),
            preview.current_power, preview.candidate_power,
            preview.current_range, preview.candidate_range,
            preview.current_optimal_range,
            preview.candidate_optimal_range,
            preview.current_action_cost,
            preview.candidate_action_cost);
    } else if (equipment->slot == CHUM_SLOT_ARMOR) {
        (void)snprintf(
            line, sizeof line,
            "ARM %d>%d (%+d) // CARRY %+d>%+d // STEALTH %+d>%+d",
            preview.armor_before, preview.armor_after,
            preview.armor_after - preview.armor_before,
            preview.current_carry_bonus,
            preview.candidate_carry_bonus,
            preview.current_stealth_modifier,
            preview.candidate_stealth_modifier);
    } else {
        (void)snprintf(
            line, sizeof line,
            "%s +%d // CAP %d>%d/%d %s // MAGIC %d>%d",
            cyberware_effect_name(equipment->cyberware_effect),
            equipment->power,
            preview.capacity_before, preview.capacity_after,
            preview.capacity_limit,
            preview.capacity_fits ? "FIT" : "FULL",
            preview.magic_before, preview.magic_after);
    }
    text_at(canvas, view, 18.0f, y + 12.0f, line,
            GAME_PROFILE.text, 1);

    if (equipment->slot == CHUM_SLOT_WEAPON)
        (void)snprintf(
            line, sizeof line,
            "ACC %+d>%+d MAG %d>%d N %d>%d // LOAD %d>%d/%d %s",
            preview.current_accuracy, preview.candidate_accuracy,
            preview.current_magazine, preview.candidate_magazine,
            preview.current_noise, preview.candidate_noise,
            preview.carry_before, preview.load_after,
            preview.carry_capacity,
            preview.compatible ? "READY" : "BLOCKED");
    else if (equipment->slot == CHUM_SLOT_ARMOR)
        (void)snprintf(
            line, sizeof line,
            "LOAD %d>%d // CAP %d>%d %s // %s",
            preview.carry_before, preview.load_after,
            preview.carry_capacity, preview.carry_capacity_after,
            preview.compatible ? "READY" : "BLOCKED",
            preview.equipped ? "CURRENT SLOT" : "FIELD EQUIP");
    else
        equipment_derived_change_line(
            &preview, line, sizeof line);
    text_at(canvas, view, 18.0f, y + 24.0f, line,
            GAME_PROFILE.wall, 1);
}

static void draw_inventory(ki_td_soft_renderer *renderer,
                           const ki_td_view *view,
                           const game_state *game)
{
    const uint32_t accent = UINT32_C(0x4fc1bd);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const int owner = game->economy_owner;
    char line[160];
    char status[64];
    char controls[96];
    char secondary[96];
    int index;
    int count = game->economy_section == CHUM_INVENTORY_ITEMS ?
        CHUM_ITEM_COUNT :
        (game->economy_section == CHUM_INVENTORY_AMMO ?
         CHUM_AMMO_COUNT : CHUM_EQUIPMENT_COUNT);
    int visible = count < 8 ? count : 8;
    int first_visible =
        game->economy_cursor < visible ?
        0 : game->economy_cursor - visible + 1;
    (void)snprintf(
        status, sizeof status, "%.12s // %d/%d",
        economy_owner_name(game, owner),
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner));
    draw_workstation_shell(
        renderer, view, "FIELD LOADOUT", status, accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_LOADOUT, accent);
    draw_workstation_object_badge(
        renderer, view,
        economy_art_index(
            (chum_inventory_section)game->economy_section,
            game->economy_cursor),
        accent);
    text_at(
        canvas, view, 9.0f, 82.0f,
        economy_owner_name(game, owner), accent, 1);
    (void)snprintf(
        line, sizeof line, "LOAD %d/%d",
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner));
    text_at(canvas, view, 9.0f, 94.0f, line,
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 9.0f, 105.0f, 57.0f,
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner), accent);
    draw_workstation_tab(
        renderer, view, 113.0f, "ITEMS",
        game->economy_section == CHUM_INVENTORY_ITEMS, accent);
    draw_workstation_tab(
        renderer, view, 128.0f, "AMMO",
        game->economy_section == CHUM_INVENTORY_AMMO, accent);
    draw_workstation_tab(
        renderer, view, 143.0f, "EQUIP",
        game->economy_section == CHUM_INVENTORY_EQUIPMENT, accent);
    (void)snprintf(line, sizeof line,
                   "%s%s  %s%s  %s%s  // %d-%d/%d",
                   game->economy_section == CHUM_INVENTORY_ITEMS ? ">" : "",
                   inventory_section_name(CHUM_INVENTORY_ITEMS),
                   game->economy_section == CHUM_INVENTORY_AMMO ? ">" : "",
                   inventory_section_name(CHUM_INVENTORY_AMMO),
                   game->economy_section == CHUM_INVENTORY_EQUIPMENT ? ">" : "",
                   inventory_section_name(CHUM_INVENTORY_EQUIPMENT),
                   first_visible + 1, first_visible + visible, count);
    text_at(canvas, view, 84.0f, 31.0f, line,
            GAME_PROFILE.player, 1);
    for (index = first_visible;
         index < first_visible + visible; ++index) {
        bool selected = index == game->economy_cursor;
        if (game->economy_section == CHUM_INVENTORY_ITEMS) {
            const chum_item *item = game_content_item(index);
            int quantity = owner < 0 ? game->inventory[index] :
                                       game->crew[owner].inventory[index];
            (void)snprintf(line, sizeof line, "%c %-22s x%02d",
                           selected ? '>' : ' ', item->name, quantity);
        } else if (game->economy_section == CHUM_INVENTORY_AMMO) {
            const chum_ammo *ammo = game_content_ammo(index);
            int quantity = owner < 0 ? game->stash_ammo[index] :
                                       game->crew[owner].ammo[index];
            (void)snprintf(line, sizeof line, "%c %-22s %03d",
                           selected ? '>' : ' ', ammo->name, quantity);
        } else {
            const chum_equipment *equipment =
                game_content_equipment(index);
            uint64_t mask = owner < 0 ? game->stash_equipment_mask :
                game->crew[owner].owned_equipment_mask;
            bool owned =
                (mask & (UINT64_C(1) << (unsigned int)index)) != 0u;
            bool equipped = owner >= 0 &&
                render_equipped(&game->crew[owner], index);
            (void)snprintf(line, sizeof line, "%c %-19s %s",
                           selected ? '>' : ' ', equipment->name,
                           equipped ? "EQUIPPED" :
                           (owned ? "OWNED" : "--"));
        }
        draw_workstation_row(
            renderer, view,
            45.0f + (float)(index - first_visible) * 14.0f,
            selected, true, accent);
        draw_object_art(
            renderer, view,
            economy_art_index(
                (chum_inventory_section)game->economy_section,
                index),
            84.0f,
            43.0f + (float)(index - first_visible) * 14.0f,
            10, 10, selected ? 1.0f : 0.76f);
        text_at(
            canvas, view, 97.0f,
            45.0f + (float)(index - first_visible) * 14.0f,
            line, selected ? accent : GAME_PROFILE.text, 1);
    }
    if (game->economy_section == CHUM_INVENTORY_EQUIPMENT) {
        draw_equipment_preview(
            canvas, view, game, owner,
            game->economy_cursor, 164.0f);
    } else if (game->economy_section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo =
            game_content_ammo(game->economy_cursor);
        (void)snprintf(line, sizeof line,
                       "BUNDLE %d // BASE PRICE %d // RELOADS MATCHED WEAPONS",
                       ammo->bundle, ammo->price);
    } else {
        const chum_item *item =
            game_content_item(game->economy_cursor);
        (void)snprintf(line, sizeof line,
                       "POWER %d // BASE PRICE %d // USE IS CONTEXT-SAFE",
                       item->power, item->price);
    }
    if (game->economy_section != CHUM_INVENTORY_EQUIPMENT)
        text_at(canvas, view, 9.0f, 176.0f, line,
                GAME_PROFILE.player, 1);
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD OWNER/SELECT  A USE/EQUIP  B CLOSE");
        (void)snprintf(
            secondary, sizeof secondary, "LB/RB COMMAND  X %.36s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls,
            "A/D OWNER W/S SELECT X TYPE ENTER USE/EQUIP");
        (void)snprintf(
            secondary, sizeof secondary,
            "T MOVE 1  R MOVE AMMO BUNDLE  G DROP  I/ESC CLOSE");
    }
    draw_workstation_wrapped(
        canvas, view, 9.0f, 204.0f, game->message,
        50u, 1, 11.0f, GAME_PROFILE.wall);
    draw_workstation_footer(
        renderer, view, controls, secondary, accent);
}

static void draw_vendor(ki_td_soft_renderer *renderer,
                        const ki_td_view *view,
                        const game_state *game)
{
    const uint32_t accent = UINT32_C(0xe0a24b);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const chum_vendor *vendor = game_content_vendor(game->vendor_id);
    const int owner = game->economy_owner;
    char line[176];
    char status[64];
    char controls[96];
    int index;
    int count = game->economy_section == CHUM_INVENTORY_ITEMS ?
        CHUM_ITEM_COUNT :
        (game->economy_section == CHUM_INVENTORY_AMMO ?
         CHUM_AMMO_COUNT : CHUM_EQUIPMENT_COUNT);
    int visible = count < 8 ? count : 8;
    int first_visible =
        game->economy_cursor < visible ?
        0 : game->economy_cursor - visible + 1;
    (void)snprintf(line, sizeof line,
                   "%.16s", vendor->name);
    (void)snprintf(
        status, sizeof status, "C%d // %02d:00",
        game->credits, game_campaign_local_hour(game));
    draw_workstation_shell(
        renderer, view, line, status, accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_VENDOR, accent);
    draw_workstation_object_badge(
        renderer, view,
        economy_art_index(
            (chum_inventory_section)game->economy_section,
            game->economy_cursor),
        accent);
    text_at(
        canvas, view, 9.0f, 82.0f,
        game_crew_member_name(game, owner), accent, 1);
    (void)snprintf(
        line, sizeof line, "LOAD %d/%d",
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner));
    text_at(canvas, view, 9.0f, 94.0f, line,
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 9.0f, 105.0f, 57.0f,
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner), accent);
    draw_workstation_tab(
        renderer, view, 113.0f, "ITEMS",
        game->economy_section == CHUM_INVENTORY_ITEMS, accent);
    draw_workstation_tab(
        renderer, view, 128.0f, "AMMO",
        game->economy_section == CHUM_INVENTORY_AMMO, accent);
    draw_workstation_tab(
        renderer, view, 143.0f, "EQUIP",
        game->economy_section == CHUM_INVENTORY_EQUIPMENT, accent);
    (void)snprintf(
        line, sizeof line,
        "%s // %s // H%02d-%02d // M%d%% // %d-%d/%d",
                   inventory_section_name(game->economy_section),
                   game_vendor_policy_name(vendor->policy),
                   vendor->open_hour, vendor->close_hour,
                   vendor->markup,
                   first_visible + 1, first_visible + visible, count);
    text_at(canvas, view, 84.0f, 31.0f, line,
            GAME_PROFILE.player, 1);
    for (index = first_visible;
         index < first_visible + visible; ++index) {
        uint64_t bit = UINT64_C(1) << (unsigned int)index;
        bool stocked;
        bool selected = index == game->economy_cursor;
        int price;
        const char *name;
        if (game->economy_section == CHUM_INVENTORY_ITEMS) {
            const chum_item *item = game_content_item(index);
            stocked = (vendor->item_mask & bit) != 0u;
            name = item->name;
        } else if (game->economy_section == CHUM_INVENTORY_AMMO) {
            const chum_ammo *ammo = game_content_ammo(index);
            stocked = (vendor->ammo_mask & bit) != 0u;
            name = ammo->name;
        } else {
            const chum_equipment *equipment =
                game_content_equipment(index);
            stocked = (vendor->equipment_mask & bit) != 0u;
            name = equipment->name;
        }
        price = stocked ?
            game_vendor_quote(
                game, game->vendor_id, owner,
                game->economy_section, index, false) : 0;
        (void)snprintf(line, sizeof line, "%c %-22s %s%4d",
                       selected ? '>' : ' ', name,
                       stocked ? "C " : "LOCK ",
                       price);
        draw_workstation_row(
            renderer, view,
            45.0f + (float)(index - first_visible) * 14.0f,
            selected, stocked, accent);
        draw_object_art(
            renderer, view,
            economy_art_index(
                (chum_inventory_section)game->economy_section,
                index),
            84.0f,
            43.0f + (float)(index - first_visible) * 14.0f,
            10, 10, stocked ? (selected ? 1.0f : 0.76f) : 0.30f);
        text_at(
            canvas, view, 97.0f,
            45.0f + (float)(index - first_visible) * 14.0f,
                line, selected ? accent :
                (stocked ? GAME_PROFILE.text : GAME_PROFILE.wall), 1);
    }
    if (game->economy_section == CHUM_INVENTORY_EQUIPMENT) {
        draw_equipment_preview(
            canvas, view, game, owner,
            game->economy_cursor, 164.0f);
    } else {
        (void)snprintf(
            line, sizeof line,
            "SOCIAL DISCOUNT APPLIED // ROUTE %dH / F%d BEFORE BUY.",
            vendor->fulfillment_hours, vendor->faction_favor_cost);
        text_at(canvas, view, 9.0f, 176.0f, line,
                GAME_PROFILE.player, 1);
    }
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD BUYER/SELECT A BUY B CLOSE LB/RB CMD X %.22s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls,
            "A/D BUYER W/S SELECT X TYPE ENTER/B BUY Z SELL");
    }
    (void)snprintf(
        line, sizeof line,
        "ROUTE %dH F%d // COSTS APPLY ONLY AFTER A VALID BUY.",
        vendor->fulfillment_hours, vendor->faction_favor_cost);
    text_at(canvas, view, 9.0f, 204.0f, line,
            GAME_PROFILE.wall, 1);
    draw_workstation_footer(
        renderer, view, controls, "", accent);
}

static void draw_safehouse_callback(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, uint32_t accent)
{
    int runner_id = game_safehouse_callback_pending_runner(game);
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_rgba8 portrait;
    char status[48];
    const char *controls;
    int archived = 0;
    int index;
    if (!runner || !canvas) return;
    for (index = 0; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
        if (game_safehouse_callback_seen(game, index)) archived++;
    (void)snprintf(
        status, sizeof status, "ACT I // %d/%d ARCHIVED",
        archived, CHUM_RECRUITABLE_RUNNER_COUNT);
    controls = controller_prompts(game) ?
        "A/B/D-PAD CONTINUE // SERVICES REMAIN OPEN" :
        "ENTER/ESC/ARROWS CONTINUE // SERVICES REMAIN OPEN";

    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 240.0f,
        UINT32_C(0x060b0f), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 24.0f,
        UINT32_C(0x101c22), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 23.0f, 320.0f, 2.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 8.0f, 31.0f, 304.0f, 176.0f,
        UINT32_C(0x0c151b), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 8.0f, 31.0f, 304.0f, 2.0f,
        accent, 0.9f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 216.0f, 320.0f, 24.0f,
        UINT32_C(0x182128), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 216.0f, 320.0f, 1.0f,
        accent, 1.0f);
    text_at(canvas, view, 8.0f, 7.0f,
            "SAFEHOUSE DEBRIEF", accent, 1);
    text_at(canvas, view, 183.0f, 7.0f,
            status, GAME_PROFILE.text, 1);

    ki_td_soft_fill_rect(
        renderer, view, 17.0f, 42.0f, 56.0f, 56.0f,
        UINT32_C(0x071015), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 19.0f, 44.0f, 52.0f, 2.0f,
        accent, 0.75f);
    if (portrait_cell(runner_id, 1, &portrait))
        ki_td_soft_rgba_resized(
            renderer, view, 21.0f, 44.0f,
            &portrait, 48, 48, 1.0f);
    text_at(canvas, view, 82.0f, 44.0f,
            runner->name, accent, 1);
    text_at(canvas, view, 82.0f, 58.0f,
            runner->specialty, GAME_PROFILE.text, 1);
    text_at(canvas, view, 82.0f, 80.0f,
            "CREW CHANNEL // LOW TIDE RESPONSE",
            GAME_PROFILE.player, 1);
    draw_workstation_wrapped(
        canvas, view, 17.0f, 110.0f,
        runner->low_tide_callback, 35u, 3, 14.0f,
        GAME_PROFILE.text);
    text_at(canvas, view, 17.0f, 166.0f,
            "ACKNOWLEDGEMENT ARCHIVES THIS RESPONSE.",
            GAME_PROFILE.player, 1);
    text_at(canvas, view, 17.0f, 183.0f,
            "NO COST // NO CLOCK // NO CONTRACT MUTATION",
            GAME_PROFILE.wall, 1);
    text_at(canvas, view, 7.0f, 221.0f,
            controls, GAME_PROFILE.text, 1);
}

static void draw_services(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game)
{
    static const char *const names[CHUM_SERVICE_COUNT] = {
        "STASH PREPARATION", "BUNK REST", "TRAUMA CLINIC",
        "DECK BENCH", "OUTBOUND FERRY", "INBOUND TRAM",
        "RUNNER CONTRACT", "CYBERWARE CLINIC", "SPELL TRAINING",
        "PROGRAM LOADOUT", "DECK UPGRADE"
    };
    static const int prices[CHUM_SERVICE_COUNT] =
        {0, CHUM_RECOVERY_REST_COST, CHUM_RECOVERY_CLINIC_COST,
         25, 12, 8, -1, 20, -1, -1, -1};
    const uint32_t accent = UINT32_C(0x72c9a1);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const chum_crew_member *member = &game->crew[game->economy_owner];
    const chum_area *area = game_content_area(game->area_id);
    bool safehouse = game_service_available(game, CHUM_SERVICE_REST);
    char line[176];
    char title[48];
    char status[64];
    char controls[96];
    char secondary[96];
    int index;
    (void)snprintf(
        title, sizeof title, "%s",
        safehouse ? "SAFEHOUSE SERVICES" :
        (area && area->kind == CHUM_AREA_EXTERIOR ?
         "TRANSIT SERVICES" : "LOCAL SERVICES"));
    (void)snprintf(
        status, sizeof status, "C%d // D%d %02d %s",
        game->credits, game_campaign_day(game),
        game_campaign_local_hour(game),
        game_campaign_phase_name(game_campaign_phase_for(game)));
    draw_workstation_shell(
        renderer, view, title, status, accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_SERVICE, accent);
    if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT) {
        int runner_id =
            game->service_option >= 0 &&
            game->service_option < CHUM_RECRUITABLE_RUNNER_COUNT ?
            game->service_option :
            game->crew_runner_ids[game->economy_owner];
        draw_workstation_runner_badge(
            renderer, view, runner_id, accent);
    } else if (
        game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL) {
        draw_workstation_object_badge(
            renderer, view,
            equipment_art_index(game->service_option), accent);
    } else if (
        game->service_cursor == CHUM_SERVICE_SPELL_TRAINING) {
        draw_workstation_object_badge(
            renderer, view,
            spell_art_index(game->service_option), accent);
    } else if (
        game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT) {
        draw_workstation_object_badge(
            renderer, view,
            program_art_index(game->service_option), accent);
    }
    text_at(
        canvas, view, 9.0f, 82.0f,
        game_crew_member_name(game, game->economy_owner),
        accent, 1);
    text_at(canvas, view, 9.0f, 94.0f, "H",
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 17.0f, 96.0f, 49.0f,
        member->hp, member->max_hp, UINT32_C(0xc44f52));
    text_at(canvas, view, 9.0f, 105.0f, "S",
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 17.0f, 107.0f, 49.0f,
        member->max_stun - member->stun, member->max_stun,
        UINT32_C(0x4aa8c4));
    (void)snprintf(
        line, sizeof line, "CYB %d/%d",
        game_cyberware_capacity_used(member),
        CHUM_CYBERWARE_CAPACITY);
    text_at(canvas, view, 9.0f, 116.0f, line,
            GAME_PROFILE.text, 1);
    (void)snprintf(
        line, sizeof line, "MAG %d  L%+d",
        game_magic_rating(member), member->loyalty);
    text_at(canvas, view, 9.0f, 128.0f, line,
            GAME_PROFILE.player, 1);
    text_at(
        canvas, view, 9.0f, 143.0f,
        game_runner_state_name(member->runner_state),
        GAME_PROFILE.wall, 1);
    (void)snprintf(line, sizeof line,
                   "HP %d/%d STUN %d/%d CYBER %d/%d MAGIC %d // %s // L%d %s",
                   member->hp, member->max_hp, member->stun,
                   member->max_stun,
                   game_cyberware_capacity_used(member),
                   CHUM_CYBERWARE_CAPACITY, game_magic_rating(member),
                   game_runner_state_name(member->runner_state),
                   member->loyalty,
                   game_loyalty_band_name(
                       game_loyalty_band_for(member->loyalty)));
    for (index = 0; index < CHUM_SERVICE_COUNT; ++index) {
        bool selected = index == game->service_cursor;
        bool available =
            game_service_available(game, (chum_service)index);
        int price = prices[index];
        if (index == CHUM_SERVICE_TRANSIT_FORWARD)
            price = game_transit_fare(game, 1);
        else if (index == CHUM_SERVICE_TRANSIT_BACK)
            price = game_transit_fare(game, -1);
        else if (index == CHUM_SERVICE_RUNNER_CONTRACT)
            price = game->service_option == 0 ? 0 :
                    member->runner_state == CHUM_RUNNER_CAPTURED ?
                    game_runner_recovery_cost(
                        game, game->economy_owner) :
                    game_recruit_contract_cost(
                        game,
                        game->service_option > 0 &&
                        game->service_option <
                            CHUM_RECRUITABLE_RUNNER_COUNT ?
                        game->service_option :
                        game->crew_runner_ids[game->economy_owner]);
        else if (index == CHUM_SERVICE_CYBERWARE_INSTALL &&
                 (member->installed_cyberware_mask &
                  (UINT32_C(1) <<
                   (unsigned int)game->service_option)) != 0u)
            price = 10;
        else if (index == CHUM_SERVICE_SPELL_TRAINING) {
            const chum_spell *spell =
                game_content_spell(game->service_option);
            price = spell &&
                (member->known_spell_mask &
                 (UINT32_C(1) <<
                  (unsigned int)game->service_option)) == 0u ?
                spell->price : 0;
        } else if (index == CHUM_SERVICE_PROGRAM_LOADOUT) {
            const chum_program_record *program =
                game_content_program(game->service_option);
            price = program &&
                (member->program_library_mask &
                 (UINT32_C(1) <<
                  (unsigned int)game->service_option)) == 0u ?
                program->price : 0;
        } else if (index == CHUM_SERVICE_DECK_UPGRADE) {
            const chum_cyberdeck *current =
                game_content_cyberdeck(member->deck_id);
            const chum_cyberdeck *candidate =
                game_content_cyberdeck(game->service_option);
            price = current && candidate &&
                    candidate->tier > current->tier ?
                    candidate->price : 0;
        }
        (void)snprintf(line, sizeof line, "%c %-24s %s%s%d",
                       selected ? '>' : ' ', names[index],
                       !available ? "LOCK " : "",
                       price > 0 ? "C " : "", price > 0 ? price : 0);
        draw_workstation_row(
            renderer, view, 31.0f + (float)index * 11.0f,
            selected, available, accent);
        text_at(canvas, view, 85.0f, 31.0f + (float)index * 11.0f,
                line, selected ? accent :
                (available ? GAME_PROFILE.text : GAME_PROFILE.wall), 1);
    }
    if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT) {
        int runner_id =
            game->service_option >= 0 &&
            game->service_option < CHUM_RECRUITABLE_RUNNER_COUNT ?
            game->service_option :
            game->crew_runner_ids[game->economy_owner];
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(runner_id);
        const chum_crew_member *candidate =
            game_roster_member(game, runner_id);
        bool assigned =
            runner_id ==
            game->crew_runner_ids[game->economy_owner];
        bool unlocked = game_recruit_available(game, runner_id);
        (void)snprintf(
            line, sizeof line,
            "%s // %s // %s // L%d %s // C%d",
            runner ? runner->name : "NO RUNNER",
            runner ? runner->specialty : "?",
            runner ? game_recruit_route_name(runner->route) : "?",
            candidate ? candidate->loyalty : 0,
            assigned ? game_runner_state_name(member->runner_state) :
            (unlocked ? "AVAILABLE" : "LOCKED"),
            candidate ? game_recruit_contract_cost(game, runner_id) : 0);
        text_at(canvas, view, 9.0f, 165.0f, line,
                GAME_PROFILE.player, 1);
        if (runner && game_safehouse_callback_seen(game, runner_id)) {
            text_at(canvas, view, 9.0f, 175.0f,
                    "ACT I ARCHIVE // LOW TIDE RESPONSE",
                    GAME_PROFILE.wall, 1);
            draw_workstation_wrapped(
                canvas, view, 9.0f, 186.0f,
                runner->low_tide_callback, 35u, 3, 10.0f,
                GAME_PROFILE.text);
        } else {
            (void)snprintf(
                line, sizeof line, "%.118s",
                runner ? runner->preferred_tactics :
                "Select a runner with X/Z.");
            text_at(canvas, view, 9.0f, 181.0f, line,
                    GAME_PROFILE.wall, 1);
        }
    } else if (game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL) {
        const chum_equipment *equipment =
            game_content_equipment(game->service_option);
        chum_equipment_preview preview = {0};
        bool valid = equipment &&
            equipment->slot == CHUM_SLOT_CYBERWARE &&
            game_equipment_preview(
                game, game->economy_owner,
                game->service_option, &preview);
        (void)snprintf(
            line, sizeof line,
            "%s %s+%d // CAP %d>%d/%d %s MAGIC %d>%d // %s C%d",
            valid ?
            equipment->name : "SELECT OWNED CYBERWARE",
            valid ?
            cyberware_effect_name(equipment->cyberware_effect) : "?",
            valid ? equipment->power : 0,
            valid ? preview.capacity_before : 0,
            valid ? preview.capacity_after : 0,
            CHUM_CYBERWARE_CAPACITY,
            valid && preview.capacity_fits ? "FIT" : "FULL",
            valid ? preview.magic_before : 0,
            valid ? preview.magic_after : 0,
            valid && preview.installed ? "REMOVE" : "INSTALL",
            valid && preview.installed ? 10 : 20);
        text_at(canvas, view, 9.0f, 165.0f, line,
                GAME_PROFILE.player, 1);
        if (valid) {
            equipment_derived_change_line(
                &preview, line, sizeof line);
            text_at(canvas, view, 9.0f, 181.0f, line,
                    GAME_PROFILE.wall, 1);
        }
    } else if (game->service_cursor == CHUM_SERVICE_SPELL_TRAINING) {
        const chum_spell *spell =
            game_content_spell(game->service_option);
        bool known = spell &&
            (member->known_spell_mask &
             (UINT32_C(1) << (unsigned int)game->service_option)) != 0u;
        (void)snprintf(
            line, sizeof line, "%s // %s P%d D%d C%d // %s",
            spell ? spell->name : "NO SPELL",
            spell ? game_spell_role_name(spell->role) : "?",
            spell ? spell->potency : 0, spell ? spell->drain : 0,
            spell ? spell->price : 0,
            known ? "KNOWN/PREPARE" : "TRAIN");
        text_at(canvas, view, 9.0f, 171.0f, line,
                GAME_PROFILE.player, 1);
    } else if (game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT) {
        const chum_program_record *program =
            game_content_program(game->service_option);
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        uint32_t bit =
            UINT32_C(1) << (unsigned int)game->service_option;
        bool licensed = (member->program_library_mask & bit) != 0u;
        (void)snprintf(
            line, sizeof line,
            "%s %s R%d S%d // %s // MEM %d/%d // %s C%d",
            program ? program->name : "NO PROGRAM",
            program ? game_program_role_name(program->role) : "?",
            program ? program->rating : 0, program ? program->size : 0,
            program && deck && program->minimum_tier <= deck->tier ?
            "COMPATIBLE" : "TIER LOCK",
            game_program_memory_used(member), deck ? deck->memory : 0,
            (member->active_program_mask & bit) != 0u ? "UNLOAD" :
            (licensed ? "LOAD" : "LICENSE"),
            program && !licensed ? program->price : 0);
        text_at(canvas, view, 9.0f, 171.0f, line,
                GAME_PROFILE.player, 1);
    } else if (game->service_cursor == CHUM_SERVICE_DECK_UPGRADE) {
        const chum_cyberdeck *current =
            game_content_cyberdeck(member->deck_id);
        const chum_cyberdeck *candidate =
            game_content_cyberdeck(game->service_option);
        (void)snprintf(
            line, sizeof line,
            "%s T%d MEM%d STORE%d COND%d // %s // FULL C%d",
            candidate ? candidate->name : "NO DECK",
            candidate ? candidate->tier : 0,
            candidate ? candidate->memory : 0,
            candidate ? candidate->storage : 0,
            candidate ? candidate->max_condition : 0,
            current && candidate && candidate->tier > current->tier ?
            "UPGRADE" : "SELECT HIGHER TIER",
            candidate ? candidate->price : 0);
        text_at(canvas, view, 9.0f, 171.0f, line,
                GAME_PROFILE.player, 1);
    }
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD RUNNER/SERVICE A CONFIRM B CLOSE");
        (void)snprintf(
            secondary, sizeof secondary, "LB/RB COMMAND X %.34s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls,
            "A/D RUNNER W/S SERVICE X/Z OPTION ENTER CONFIRM");
        (void)snprintf(
            secondary, sizeof secondary,
            "P/ESC CLOSE // PREPARED LOADOUTS PERSIST INTO MATRIX RUNS.");
    }
    draw_workstation_footer(
        renderer, view, controls, secondary, accent);
    if (game_safehouse_callback_pending_runner(game) >= 0)
        draw_safehouse_callback(renderer, view, game, accent);
}

static int terminal_mask_count(uint32_t mask, int limit)
{
    int count = 0;
    int index;
    for (index = 0; index < limit; ++index)
        if ((mask & (UINT32_C(1) << (unsigned int)index)) != 0u)
            count++;
    return count;
}

static int terminal_record_count(const game_state *game)
{
    int index;
    int count = 0;
    if (!game) return 0;
    switch (game->terminal_section) {
    case CHUM_TERMINAL_ACTIVE:
        return (game->story_contract.state != CHUM_CONTRACT_EMPTY ? 1 : 0) +
               (game->generated_contract.state != CHUM_CONTRACT_EMPTY ? 1 : 0);
    case CHUM_TERMINAL_COMPLETED:
        return game->contract_history_count;
    case CHUM_TERMINAL_DEADLINES:
        if (game->story_contract.state == CHUM_CONTRACT_ACTIVE)
            count++;
        if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE ||
            game->generated_contract.state == CHUM_CONTRACT_ACCEPTED)
            count++;
        return count;
    case CHUM_TERMINAL_CLUES:
        return terminal_mask_count(game->clue_mask, CHUM_CLUE_COUNT);
    case CHUM_TERMINAL_CONTACTS:
        return terminal_mask_count(game->contact_mask, CHUM_CONTACT_COUNT);
    case CHUM_TERMINAL_MAPS:
        return terminal_mask_count(game->map_mask, CHUM_AREA_COUNT);
    case CHUM_TERMINAL_KEY_ITEMS:
        return terminal_mask_count(game->key_item_mask, CHUM_KEY_ITEM_COUNT);
    case CHUM_TERMINAL_FILES:
        if (game->active_crew < 0 || game->active_crew >= CHUM_CREW_COUNT)
            return 0;
        for (index = 0; index < CHUM_MATRIX_FILE_COUNT; ++index)
            if ((game->crew[game->active_crew].matrix_file_mask &
                 (UINT32_C(1) << (unsigned int)index)) != 0u)
                count++;
        return count;
    default:
        return 0;
    }
}

static void draw_terminal(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game)
{
    static const char *const section_names[CHUM_TERMINAL_SECTION_COUNT] = {
        "WORK", "DONE", "DUE", "CLUES", "CONTACTS", "MAPS", "KEY ITEMS",
        "FILES"
    };
    const uint32_t accent = UINT32_C(0x49bcd3);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char line[176];
    char detail[176] = "NO INDEXED RECORDS IN THIS CATEGORY.";
    char record_label[32];
    char record_detail[176];
    char controls[96];
    char secondary[96];
    bool active_goal_rows = false;
    int index;
    int row = 0;
    (void)game_l10n_snprintf_id(
        line, sizeof line, "ui.terminal.header",
        "POCKET TERMINAL // D%d %02d:00 %s // REP %d",
        game_campaign_day(game), game_campaign_local_hour(game),
        game_campaign_phase_name(game_campaign_phase_for(game)),
        game->reputation);
    draw_workstation_shell(
        renderer, view, line, "", accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_TERMINAL, accent);
    for (index = 0; index < (int)CHUM_TERMINAL_SECTION_COUNT; ++index) {
        draw_workstation_compact_tab(
            renderer, view, 79.0f + (float)index * 10.0f,
            section_names[index],
            game->terminal_section == (chum_terminal_section)index,
            accent);
    }
    if (game->terminal_section == CHUM_TERMINAL_ACTIVE) {
        const chum_contract *contracts[2] = {
            &game->story_contract, &game->generated_contract
        };
        const char *sources[2] = {"STORY", "REPEAT"};
        for (index = 0; index < 2; ++index) {
            const chum_contract *contract = contracts[index];
            const chum_run_family *family =
                game_content_run_family((int)contract->family);
            const chum_run_template *template =
                game_contract_template(contract);
            const char *contract_name =
                template ? template->name :
                (family ? family->name : "UNKNOWN");
            bool selected = index == game->terminal_cursor;
            float row_y = 35.0f + (float)row * 16.0f;
            (void)snprintf(
                line, sizeof line, "%c %-6s %-12.12s %-11s C%03d",
                selected ? '>' : ' ', sources[index],
                contract->state == CHUM_CONTRACT_EMPTY ?
                "--" : contract_name,
                game_contract_state_name(contract->state),
                contract->offered_reward);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected) {
                int goal_count = game_contract_goal_count(game, contract);
                int visible_goals = 0;
                int completed_goals = 0;
                int failed_goals = 0;
                int goal_index;
                for (goal_index = 0; goal_index < goal_count; ++goal_index) {
                    chum_goal_view goal;
                    if (!game_contract_goal_view(
                            game, contract, goal_index, &goal) ||
                        goal.status == CHUM_GOAL_HIDDEN)
                        continue;
                    visible_goals++;
                    completed_goals += goal.status == CHUM_GOAL_SUCCESS;
                    failed_goals += goal.status == CHUM_GOAL_FAILURE;
                }
                if (contract->state == CHUM_CONTRACT_EMPTY)
                    (void)snprintf(
                        detail, sizeof detail,
                        "%s",
                        index == 1 ?
                        "ENTER REQUESTS A SEEDED OFFER FROM A KNOWN CONTACT." :
                        "NO AUTHORED STORY CONTRACT IS ACTIVE.");
                else if (contract->state == CHUM_CONTRACT_SETTLED)
                    (void)snprintf(
                        detail, sizeof detail,
                        "SETTLED // ENTER REQUESTS THE NEXT SEEDED OFFER.");
                else
                    (void)snprintf(
                        detail, sizeof detail,
                        "%s // %s R%d D%d // GOALS %d SHOWN %d DONE %d FAILED",
                        template ?
                            game_run_approach_name(template->approach) :
                            "AUTHORED",
                        game_content_area(contract->target_area) ?
                        game_content_area(contract->target_area)->name : "--",
                        contract->risk, contract->deadline,
                        visible_goals, completed_goals, failed_goals);
            }
        }
        {
            const chum_contract *selected_contract =
                contracts[game->terminal_cursor == 1 ? 1 : 0];
            int goal_count = game_contract_goal_count(
                game, selected_contract);
            int visible_row = 0;
            int goal_index;
            for (goal_index = 0; goal_index < goal_count; ++goal_index) {
                chum_goal_view goal;
                uint32_t color;
                float row_y;
                if (!game_contract_goal_view(
                        game, selected_contract, goal_index, &goal) ||
                    goal.status == CHUM_GOAL_HIDDEN)
                    continue;
                row_y = 64.0f + (float)visible_row * 25.0f;
                color = goal.status == CHUM_GOAL_SUCCESS ?
                    GAME_PROFILE.player :
                    (goal.status == CHUM_GOAL_FAILURE ?
                     GAME_PROFILE.wall : accent);
                (void)snprintf(
                    line, sizeof line, "%s %-7s",
                    goal.optional ? "SIDE" : "GOAL",
                    game_goal_status_name(goal.status));
                text_at(canvas, view, 87.0f, row_y, line, color, 1);
                draw_workstation_wrapped(
                    canvas, view, 87.0f, row_y + 8.0f,
                    goal.text, 56u, 2, 8.0f, color);
                active_goal_rows = true;
                visible_row++;
            }
        }
    } else if (game->terminal_section == CHUM_TERMINAL_COMPLETED) {
        for (index = 0; index < game->contract_history_count; ++index) {
            const chum_contract *contract =
                &game->contract_history[
                    game->contract_history_count - 1 - index];
            const chum_run_family *family =
                game_content_run_family((int)contract->family);
            const chum_run_template *template =
                game_contract_template(contract);
            const char *contract_name =
                template ? template->name :
                (family ? family->name : "UNKNOWN");
            bool selected = index == game->terminal_cursor;
            float row_y = 35.0f + (float)row * 14.0f;
            (void)snprintf(
                line, sizeof line, "%c %-12.12s %-10s GROSS C%03d",
                selected ? '>' : ' ', contract_name,
                game_contract_outcome_name(contract->outcome),
                contract->settled_reward);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "SETTLEMENT %s // EMPLOYER %s // OPTIONAL %s // CODE %d",
                    game_contract_state_name(
                        (chum_contract_state)contract->settlement_code),
                    game_content_contact(contract->employer_contact_id)->name,
                    game_contract_optional_complete(contract) ?
                        "DONE" : "SKIPPED",
                    contract->settlement_code);
        }
    } else if (game->terminal_section == CHUM_TERMINAL_DEADLINES) {
        const chum_contract *contracts[2] = {
            &game->story_contract, &game->generated_contract
        };
        int ordinal = 0;
        for (index = 0; index < 2; ++index) {
            const chum_contract *contract = contracts[index];
            const chum_run_family *family;
            const chum_run_template *template;
            const char *contract_name;
            bool relevant =
                contract->state == CHUM_CONTRACT_ACTIVE ||
                (index == 1 &&
                 contract->state == CHUM_CONTRACT_ACCEPTED);
            bool selected;
            float row_y;
            if (!relevant) continue;
            family = game_content_run_family((int)contract->family);
            template = game_contract_template(contract);
            contract_name = template ? template->name :
                (family ? family->name : "UNKNOWN");
            selected = ordinal == game->terminal_cursor;
            row_y = 35.0f + (float)row * 16.0f;
            (void)snprintf(
                line, sizeof line, "%c %-12.12s DUE %04d  %d HOURS",
                selected ? '>' : ' ', contract_name,
                contract->deadline,
                contract->deadline - game->campaign_hour);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "TARGET %s // RISK %d // STATE %s",
                    game_content_area(contract->target_area)->name,
                    contract->risk, game_contract_state_name(contract->state));
            ordinal++;
        }
    } else if (game->terminal_section == CHUM_TERMINAL_CLUES) {
        int count = 0;
        int known = terminal_mask_count(
            game->clue_mask, CHUM_CLUE_COUNT);
        int first = game->terminal_cursor > 3 ?
                    game->terminal_cursor - 3 : 0;
        if (first + 8 > known) first = known > 8 ? known - 8 : 0;
        for (index = 0; index < CHUM_CLUE_COUNT; ++index) {
            const chum_clue *clue;
            const chum_contact *source;
            const chum_contact *related;
            const chum_area *area;
            bool selected;
            int ordinal;
            int resolved_dialogue;
            float row_y;
            if ((game->clue_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            clue = game_content_clue(index);
            source = game_content_contact(clue->source_contact_id);
            related = game_content_contact(clue->contact_id);
            area = game_content_area(clue->unlock_area);
            resolved_dialogue = game_clue_resolved_dialogue(game, index);
            ordinal = count++;
            selected = ordinal == game->terminal_cursor;
            if (ordinal < first || ordinal >= first + 8) {
                if (selected)
                    (void)snprintf(
                        detail, sizeof detail,
                        "SRC %.14s > %.14s / %.14s // %s // %.42s",
                        source ? source->name : "UNKNOWN",
                        related ? related->name : "UNKNOWN",
                        area ? area->name : "UNKNOWN",
                        resolved_dialogue >= 0 ? "USED" : "OPEN",
                        clue->use);
                continue;
            }
            row_y = 35.0f + (float)row * 14.0f;
            (void)snprintf(
                line, sizeof line, "%c %-21.21s %s",
                selected ? '>' : ' ', clue->title,
                resolved_dialogue >= 0 ? "USED" : "OPEN");
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "SRC %.14s > %.14s / %.14s // %s // %.42s",
                    source ? source->name : "UNKNOWN",
                    related ? related->name : "UNKNOWN",
                    area ? area->name : "UNKNOWN",
                    resolved_dialogue >= 0 ? "USED" : "OPEN",
                    clue->use);
        }
    } else if (game->terminal_section == CHUM_TERMINAL_CONTACTS) {
        int count = 0;
        int known = 0;
        int first;
        for (index = 0; index < CHUM_CONTACT_COUNT; ++index)
            if ((game->contact_mask &
                 (UINT32_C(1) << (unsigned int)index)) != 0u)
                known++;
        first = game->terminal_cursor > 3 ?
                game->terminal_cursor - 3 : 0;
        if (first + 8 > known) first = known > 8 ? known - 8 : 0;
        for (index = 0; index < CHUM_CONTACT_COUNT; ++index) {
            const chum_contact *contact;
            const chum_faction *faction;
            bool selected;
            int ordinal;
            float row_y;
            if ((game->contact_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            contact = game_content_contact(index);
            faction = game_content_faction(contact->faction_id);
            ordinal = count++;
            selected = ordinal == game->terminal_cursor;
            if (ordinal < first || ordinal >= first + 8) {
                if (selected)
                    (void)snprintf(
                        detail, sizeof detail, "%s // FACTION REP %+d // %s",
                        faction->name,
                        game->faction_reputation[contact->faction_id],
                        game_contact_available(game, index) ?
                        "AVAILABLE" : "UNWILLING");
                continue;
            }
            (void)snprintf(
                line, sizeof line, "%c %-18s %-9s R%+d",
                selected ? '>' : ' ', contact->name,
                game_contact_role_name(contact->role),
                game->contact_reputation[index]);
            row_y = 35.0f + (float)row * 12.0f;
            draw_workstation_row(
                renderer, view, row_y, selected,
                game_contact_available(game, index), accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail, "%s // FACTION REP %+d // %s",
                    faction->name,
                    game->faction_reputation[contact->faction_id],
                    game_contact_available(game, index) ?
                    "AVAILABLE" : "UNWILLING");
        }
    } else if (game->terminal_section == CHUM_TERMINAL_MAPS) {
        int count = 0;
        for (index = 0; index < CHUM_AREA_COUNT; ++index) {
            const chum_area *area;
            bool selected;
            float row_y;
            if ((game->map_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            area = game_content_area(index);
            selected = count++ == game->terminal_cursor;
            row_y = 35.0f + (float)row * 15.0f;
            (void)snprintf(line, sizeof line, "%c %02d // %s",
                           selected ? '>' : ' ', index, area->name);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "ENTRY %d,%d // ROUTE INDEXED AND SAVE-PERSISTENT",
                    area->entry_x, area->entry_y);
        }
    } else if (game->terminal_section == CHUM_TERMINAL_KEY_ITEMS) {
        int count = 0;
        for (index = 0; index < CHUM_KEY_ITEM_COUNT; ++index) {
            const chum_key_item *key_item;
            bool selected;
            float row_y;
            if ((game->key_item_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            key_item = game_content_key_item(index);
            selected = count++ == game->terminal_cursor;
            row_y = 35.0f + (float)row * 15.0f;
            (void)snprintf(line, sizeof line, "%c %s",
                           selected ? '>' : ' ', key_item->name);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail, "%.70s", key_item->summary);
        }
    } else {
        const chum_crew_member *member =
            &game->crew[game->active_crew];
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        int count = 0;
        for (index = 0; index < CHUM_MATRIX_FILE_COUNT; ++index) {
            const chum_matrix_file *file;
            bool selected;
            float row_y;
            if ((member->matrix_file_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            file = game_content_matrix_file(index);
            selected = count++ == game->terminal_cursor;
            row_y = 35.0f + (float)row * 14.0f;
            (void)snprintf(
                line, sizeof line, "%c %-20s S%d %s",
                selected ? '>' : ' ', file->name, file->size,
                file->mission_bound ? "MISSION" : "TRADE");
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "VALUE C%d // STORAGE %d/%d // T TRANSFER G DELETE Z SELL",
                    file->value, game_matrix_storage_used(member),
                    deck ? deck->storage : 0);
        }
    }
    if (!active_goal_rows) {
        (void)game_l10n_plural(
            record_label, sizeof record_label, "ui.terminal.record-count",
            terminal_record_count(game), "%d RECORD", "%d RECORDS");
        (void)snprintf(
            record_detail, sizeof record_detail, "%s // %.140s",
            record_label, detail);
        draw_workstation_wrapped(
            canvas, view, 9.0f, 164.0f, record_detail,
            50u, 2, 11.0f, GAME_PROFILE.player);
    }
    (void)snprintf(line, sizeof line, "%.70s", game->message);
    draw_workstation_wrapped(
        canvas, view, 9.0f, active_goal_rows ? 194.0f : 190.0f, line,
        50u, 2, 11.0f, GAME_PROFILE.wall);
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD CATEGORY/RECORD A ACT B CLOSE");
        (void)snprintf(
            secondary, sizeof secondary, "LB/RB COMMAND X %.34s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls, "%s",
            game->terminal_section == CHUM_TERMINAL_FILES ?
            "A/D CATEGORY W/S FILE ENTER INSPECT T MOVE G DELETE Z SELL" :
            "A/D CATEGORY W/S RECORD ENTER ACT H HARD BID");
        (void)snprintf(
            secondary, sizeof secondary,
            "T/ESC CLOSE // > MARKS SELECTION // ALL STATUS HAS TEXT");
    }
    draw_workstation_footer(
        renderer, view, controls, secondary, accent);
}

bool game_render(ki_td_soft_renderer *renderer, const game_state *game)
{
    ki_td_fit_spec spec;
    ki_td_view ui_view;
    ki_td_view world_view;
    sr_canvas *canvas;
    const chum_crew_member *active;
    const chum_mission *mission;
    char status[160];
    char message[80];
    char mission_line[96];
    kilix_ui_style frame_style;
    kilix_ui_style header_style;
    kilix_ui_style status_style;
    if (!renderer || !game ||
        !ki_td_fit_spec_init(&spec, GAME_LOGICAL_WIDTH,
                             GAME_LOGICAL_HEIGHT,
                             ki_td_soft_width(renderer),
                             ki_td_soft_height(renderer)))
        return false;
    spec.scale_policy = KI_TD_SCALE_PIXEL_ART;
    spec.integer_scale_threshold = 2.0f;
    spec.minimum_scale = 0.5f;
    if (!ki_td_view_fit(&ui_view, &spec)) return false;
    world_view = ui_view;
    ki_td_soft_clear(renderer, GAME_PROFILE.background);
    if (game->mode == GAME_MODE_NEW_GAME) {
        draw_new_game(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_CHARACTER) {
        draw_character_sheet(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_INVENTORY) {
        draw_inventory(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_VENDOR) {
        draw_vendor(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_SERVICES) {
        draw_services(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_TERMINAL) {
        draw_terminal(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_CINEMATIC) {
        draw_cinematic(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_JOURNAL) {
        draw_journal(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_INTERLUDE) {
        draw_interlude(renderer, &ui_view, game);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_WORLD) {
        int shake_x = 0;
        int shake_y = 0;
        if (game->flash_ticks > 0 &&
            !game->accessibility_reduced_flash &&
            !game->cinematic_reduced_motion) {
            shake_x =
                ki_td_shake_axis(game->tick, 5.0f, UINT32_C(0x43));
            shake_y =
                ki_td_shake_axis(game->tick, 4.0f, UINT32_C(0xa7));
        }
        configure_scrolling_world_view(
            &world_view, game, shake_x, shake_y);
        draw_scrolling_world(renderer, &world_view, game);
        draw_world_party_rail(renderer, &ui_view, game);
        mask_outside_logical_frame(renderer, &ui_view);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_ENCOUNTER) {
        int shake_x = 0;
        int shake_y = 0;
        if (game->flash_ticks > 0 &&
            !game->accessibility_reduced_flash &&
            !game->cinematic_reduced_motion) {
            shake_x = ki_td_shake_axis(
                game->tick, 5.0f, UINT32_C(0x43));
            shake_y = ki_td_shake_axis(
                game->tick, 4.0f, UINT32_C(0xa7));
        }
        configure_scrolling_world_view(
            &world_view, game, shake_x, shake_y);
        draw_tactical(renderer, &world_view, &ui_view, game);
        draw_special_feedback(
            renderer, &world_view, &ui_view, game);
        draw_world_party_rail(renderer, &ui_view, game);
        mask_outside_logical_frame(renderer, &ui_view);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_MATRIX) {
        draw_matrix(renderer, &world_view, &ui_view, game);
        draw_special_feedback(
            renderer, &world_view, &ui_view, game);
        draw_matrix_rail(renderer, &ui_view, game);
        mask_outside_logical_frame(renderer, &ui_view);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->mode == GAME_MODE_DIALOGUE) {
        draw_dialogue(renderer, &world_view, &ui_view, game);
        mask_outside_logical_frame(renderer, &ui_view);
        return ki_td_soft_pack_rgba(renderer) != NULL;
    }
    if (game->flash_ticks > 0 &&
        !game->accessibility_reduced_flash &&
        !game->cinematic_reduced_motion) {
        int x = ki_td_shake_axis(game->tick, 5.0f, UINT32_C(0x43));
        int y = ki_td_shake_axis(game->tick, 4.0f, UINT32_C(0xa7));
        ki_td_view_set_offset(&world_view, x, y);
    }
    frame_style = game_ui_style(GAME_PROFILE.panel, GAME_PROFILE.wall);
    header_style = game_ui_style(GAME_PROFILE.background,
                                 GAME_PROFILE.accent);
    status_style = game_ui_style(GAME_PROFILE.background,
                                 GAME_PROFILE.wall);
    kilix_ui_draw_panel(renderer, &ui_view, (ki_td_rect){8, 6, 304, 226},
                        &frame_style, NULL);
    kilix_ui_draw_panel(renderer, &ui_view, (ki_td_rect){12, 10, 296, 20},
                        &header_style, NULL);
    draw_backdrop(renderer, &world_view, game);
    draw_legacy_world(renderer, &world_view, game);

    kilix_ui_draw_panel(renderer, &ui_view, (ki_td_rect){16, 166, 288, 60},
                        &status_style, NULL);
    canvas = ki_td_soft_canvas(renderer);
    text_at(canvas, &ui_view, 18.0f, 10.0f, GAME_PROFILE.title,
            GAME_PROFILE.accent, title_scale(&ui_view));
    text_at(canvas, &ui_view, 133.0f, 14.0f, GAME_PROFILE.tagline,
            GAME_PROFILE.text, 1);
    (void)snprintf(message, sizeof message, "%.70s", game->message);
    text_at(canvas, &ui_view, 22.0f, 169.0f, message,
            GAME_PROFILE.text, 1);
    active = &game->crew[game->active_crew];
    {
        const chum_equipment *weapon =
            game_content_equipment(active->weapon_id);
        int reserve = weapon && weapon->ammo_id >= 0 ?
            active->ammo[weapon->ammo_id] : 0;
        (void)snprintf(status, sizeof status,
                       "%s HP%d/%d S%d/%d E%d ADV%d MAG%d/%d R%d C%d "
                       "D%d %02d %s",
                       game_crew_member_name(game, game->active_crew),
                       active->hp,
                       active->max_hp, active->stun, active->max_stun,
                       active->edge, active->advancement,
                       active->weapon_ammo[active->weapon_id],
                       weapon ? weapon->magazine : 0, reserve, game->credits,
                       game_campaign_day(game),
                       game_campaign_local_hour(game),
                       game_campaign_phase_name(
                           game_campaign_phase_for(game)));
    }
    text_at(canvas, &ui_view, 22.0f, 183.0f, status,
            GAME_PROFILE.accent, 1);
    mission = game_content_mission(game->mission_id);
    (void)snprintf(mission_line, sizeof mission_line,
                   "JOB: %s  PHASE %d  ITEMS %d/%d/%d/%d",
                   mission ? mission->name :
                   (game->mission_stage == CHUM_MISSION_COUNT ?
                    "CAMPAIGN COMPLETE" : "FIND CONTACT"),
                   game->mission_phase, active->inventory[0],
                   active->inventory[1], active->inventory[2],
                   active->inventory[3]);
    text_at(canvas, &ui_view, 22.0f, 195.0f, mission_line,
            GAME_PROFILE.player, 1);
    if (controller_prompts(game)) {
        (void)snprintf(
            status, sizeof status,
            "D-PAD MOVE/SELECT A ACT B BACK LB/RB CMD X %.24s",
            game_input_command_label(game));
        text_at(canvas, &ui_view, 22.0f, 212.0f, status,
                GAME_PROFILE.text, 1);
    } else if (game->mode == GAME_MODE_WORLD)
        text_at(canvas, &ui_view, 22.0f, 212.0f,
                "WASD MOVE Z/X GEAR C SPELL U RELEASE F STEALTH H/G/L ROUTES",
                GAME_PROFILE.text, 1);
    else if (game->mode == GAME_MODE_ENCOUNTER)
        text_at(
            canvas, &ui_view, 22.0f, 212.0f,
            game->standard_aim_actor >= 0 ?
            "6 TARGET  ENTER/Z FIRE  ESC CANCEL" :
            "Z/9 BUTT 1AIM 2ROLE 3CVR 4SW 5OW 6TGT 7ITEM 8RLD 0TAKE EINT CSEL LCAST UREL",
            GAME_PROFILE.text, 1);
    else if (game->mode == GAME_MODE_MATRIX)
        text_at(canvas, &ui_view, 22.0f, 212.0f,
                "WASD ROUTE M MAP Q/E SELECT ENTER RUN L LOAD 1/2/3 QUICK ESC OUT",
                GAME_PROFILE.text, 1);
    else
        text_at(canvas, &ui_view, 22.0f, 212.0f,
                "W/S CHOICE ENTER CONFIRM 1-4 DIRECT ESC BACK",
                GAME_PROFILE.text, 1);
    return ki_td_soft_pack_rgba(renderer) != NULL;
}
