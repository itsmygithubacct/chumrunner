/*
 * Art loading, palettes, atlas cell lookup, and cinematic runtime images.
 */

#include "render_internal.h"

const world_palette WORLD_PALETTES[CHUM_DISTRICT_COUNT] = {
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

const native_area_landmark_profile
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

const native_district_landmark_profile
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

const native_mission_site_profile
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

const native_mission_site_profile
NATIVE_MERCY_INSTANCE_SITE = {
    10, 336, 160, 272, 64, 496, 208
};

static kilix_asset_cache game_graphics_cache;
static kilix_asset_manifest game_graphics_manifest;
const kilix_asset_image *game_backdrops[GAME_BACKDROP_COUNT];
const kilix_asset_image *game_cinematics[CHUM_CINEMATIC_MAX];
static uint8_t *game_cinematic_runtime_pixels[CHUM_CINEMATIC_MAX];
ki_td_rgba8 game_cinematic_runtime[CHUM_CINEMATIC_MAX];
static const kilix_asset_image *panel_art;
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

bool controller_prompts(const game_state *game)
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

bool actor_cell(
    int row, game_player_facing direction, physical_actor_state state,
    ki_td_rgba8 *image)
{
    return physical_actor_cell(
        &game_character_atlas, PHYSICAL_RUNNER_ROWS,
        row, direction, state, image);
}

bool hostile_cell(
    int row, game_player_facing direction, physical_actor_state state,
    ki_td_rgba8 *image)
{
    return physical_actor_cell(
        &game_enemy_atlas, PHYSICAL_HOSTILE_ROWS,
        row, direction, state, image);
}

bool environment_cell(int column, int row, ki_td_rgba8 *image)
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

bool landmark_art_cell(int index, ki_td_rgba8 *image)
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

bool mission_site_art_cell(int index, ki_td_rgba8 *image)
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

bool matrix_art_cell(int column, int row, ki_td_rgba8 *image)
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

bool portrait_cell(int column, int row, ki_td_rgba8 *image)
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

bool object_art_cell(int index, ki_td_rgba8 *image)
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

int item_art_index(int item_id)
{
    return item_id >= 0 && item_id < CHUM_ITEM_COUNT ?
        OBJECT_ITEM_START + item_id : -1;
}

int program_art_index(int program_id)
{
    return program_id >= 0 && program_id < CHUM_PROGRAM_COUNT ?
        OBJECT_PROGRAM_START + program_id : -1;
}

int equipment_art_index(int equipment_id)
{
    return equipment_id >= 0 && equipment_id < CHUM_EQUIPMENT_COUNT ?
        OBJECT_EQUIPMENT_START + equipment_id : -1;
}

int spell_art_index(int spell_id)
{
    return spell_id >= 0 && spell_id < CHUM_SPELL_COUNT ?
        OBJECT_SPELL_START + spell_id : -1;
}

int status_art_index(chum_status status)
{
    return status >= CHUM_STATUS_CLEAR &&
           status <= CHUM_STATUS_SUPPRESSED ?
        OBJECT_STATUS_START + (int)status : -1;
}

bool draw_panel_art(ki_td_soft_renderer *renderer, const ki_td_view *view,
                    float x, float y, int width, int height)
{
    if (!panel_art) return false;
    ki_td_rgba8 image = ki_td_rgba8_make(panel_art->pixels, 128, 128);
    image.stride = panel_art->stride;
    ki_td_soft_rgba_resized(renderer, view, x, y, &image, width, height, 1.0f);
    return true;
}

void draw_object_art(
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
            (size_t)GAME_BACKDROP_COUNT + CHUM_CINEMATIC_MAX + 9u,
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
    if (kilix_asset_resolve(&locator, "assets/graphics/title/panel.png",
                            path, sizeof path) == KILIX_ASSET_OK &&
        kilix_asset_cache_load_png(&game_graphics_cache, path, &limits,
                                   &panel_art) == KILIX_ASSET_OK &&
        (panel_art->width != 128u || panel_art->height != 128u))
        panel_art = NULL;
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
    panel_art = NULL;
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
