/*
 * City exploration: district materials, landmarks, residents, props,
 * identity overlays, depth sorting, and the scrolling camera.
 */

#include "render_internal.h"

static bool draw_world_fixture(ki_td_soft_renderer *renderer, const ki_td_view *view,
                               int cell, float foot_x, float foot_y, int width, int height)
{
    ki_td_rgba8 image;
    return landmark_art_cell(cell, &image) &&
           draw_foot_anchored(renderer, view, &image, foot_x, foot_y, width, height, 1.0f);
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

    if (identity != 0 && draw_world_fixture(renderer, view, 44 + (identity & 7),
                                            cx, foot, 60, 60))
        return;
    if (identity == 0) {
        ki_td_rgba8 mara;
        grid_ellipse(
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

    grid_ellipse(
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
    if (draw_world_fixture(renderer, view, 44 + activity, foot_x, foot_y, 54, 54)) return;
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

    grid_ellipse(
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
    if (draw_world_fixture(renderer, view, 8, 77.0f, 95.0f, 60, 47)) return;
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
    if (draw_world_fixture(renderer, view, 53, 267.0f, 155.0f, 99, 64)) return;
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
    if (draw_world_fixture(renderer, view, 12, 514.0f, 328.0f, 116, 66)) return;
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
    static const float anchors[][2] = {{174,184}, {376,162}, {459,254}, {590,347}};
    if (prop >= 0 && prop < 4 &&
        draw_world_fixture(renderer, view, 52 + prop, anchors[prop][0], anchors[prop][1], 32, 23))
        return;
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
    ki_td_rgba8 material;
    if (tile != 'N' && environment_cell(0, area ? area->district_id : 0, &material)) {
        /* Solid fixtures and doorways are already present in the district tile. */
        if (tile == 'S') draw_service_badge(renderer, view, area, palette, cx, cy);
        if (tile == 'V') draw_vendor_badge(renderer, view, area, palette, cx, cy);
        if (tile == 'E' || tile == 'J')
            draw_object_art(renderer, view, OBJECT_SYSTEM_START + 5, cx + 3, cy - 13, 9, 9, 1.0f);
        if (tile != '<' && tile != '>') return;
    }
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

int crew_runner_identity(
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

uint32_t runner_identity_color(int runner_id)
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

void draw_runner_identity_overlay(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int runner_id, float foot_x, float foot_y, float alpha)
{
    uint32_t color = runner_identity_color(runner_id);
    int identity =
        runner_id >= 0 && runner_id < CHUM_RECRUITABLE_RUNNER_COUNT ?
        runner_id : 0;
    if (identity == 0) {
        grid_rect(
            renderer, view, foot_x - 8.0f, foot_y - 18.0f,
            5.0f, 3.0f, color, alpha);
        grid_rect(
            renderer, view, foot_x + 3.0f, foot_y - 18.0f,
            5.0f, 3.0f, color, alpha);
        grid_line(
            renderer, view, foot_x - 2.0f, foot_y - 15.0f,
            foot_x + 3.0f, foot_y - 10.0f,
            1.5f, color, alpha);
    } else if (identity == 1) {
        grid_rect(
            renderer, view, foot_x - 5.0f, foot_y - 22.0f,
            10.0f, 2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x + 5.0f, foot_y - 21.0f,
            foot_x + 9.0f, foot_y - 11.0f,
            1.5f, color, alpha);
        grid_circle(
            renderer, view, foot_x + 9.0f, foot_y - 10.0f,
            1.5f, color, alpha);
    } else if (identity == 2) {
        grid_rect(
            renderer, view, foot_x + 5.0f, foot_y - 17.0f,
            5.0f, 10.0f, color, alpha);
        grid_line(
            renderer, view, foot_x + 7.0f, foot_y - 17.0f,
            foot_x + 9.0f, foot_y - 23.0f,
            1.5f, color, alpha);
        grid_line(
            renderer, view, foot_x - 6.0f, foot_y - 13.0f,
            foot_x + 4.0f, foot_y - 9.0f,
            2.0f, color, alpha);
    } else if (identity == 3) {
        grid_line(
            renderer, view, foot_x, foot_y - 27.0f,
            foot_x - 7.0f, foot_y - 18.0f,
            2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x, foot_y - 27.0f,
            foot_x + 7.0f, foot_y - 18.0f,
            2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x - 7.0f, foot_y - 10.0f,
            foot_x - 9.0f, foot_y - 3.0f,
            2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x + 7.0f, foot_y - 10.0f,
            foot_x + 9.0f, foot_y - 3.0f,
            2.0f, color, alpha);
    } else if (identity == 4) {
        grid_rect(
            renderer, view, foot_x - 5.0f, foot_y - 22.0f,
            7.0f, 2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x + 5.0f, foot_y - 14.0f,
            foot_x + 10.0f, foot_y - 7.0f,
            2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x + 8.0f, foot_y - 8.0f,
            foot_x + 10.0f, foot_y - 12.0f,
            1.0f, color, alpha);
    } else if (identity == 5) {
        grid_rect(
            renderer, view, foot_x - 5.0f, foot_y - 15.0f,
            10.0f, 3.0f, color, alpha);
        grid_rect(
            renderer, view, foot_x - 1.5f, foot_y - 18.5f,
            3.0f, 10.0f, color, alpha);
        grid_rect(
            renderer, view, foot_x + 6.0f, foot_y - 12.0f,
            4.0f, 7.0f, color, alpha);
    } else if (identity == 6) {
        grid_rect(
            renderer, view, foot_x - 10.0f, foot_y - 19.0f,
            7.0f, 6.0f, color, alpha);
        grid_rect(
            renderer, view, foot_x + 3.0f, foot_y - 19.0f,
            7.0f, 6.0f, color, alpha);
        grid_rect(
            renderer, view, foot_x - 8.0f, foot_y - 10.0f,
            16.0f, 3.0f, color, alpha);
    } else if (identity == 7) {
        grid_line(
            renderer, view, foot_x - 6.0f, foot_y - 21.0f,
            foot_x, foot_y - 14.0f,
            2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x + 6.0f, foot_y - 21.0f,
            foot_x, foot_y - 14.0f,
            2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x, foot_y - 14.0f,
            foot_x + 7.0f, foot_y - 7.0f,
            2.0f, color, alpha);
    } else if (identity == 8) {
        grid_circle(
            renderer, view, foot_x, foot_y - 13.0f,
            8.5f, color, alpha * 0.42f);
        grid_circle(
            renderer, view, foot_x, foot_y - 13.0f,
            6.0f, UINT32_C(0x081016), alpha);
        grid_circle(
            renderer, view, foot_x, foot_y - 13.0f,
            2.0f, color, alpha);
        grid_line(
            renderer, view, foot_x - 5.0f, foot_y - 23.0f,
            foot_x + 5.0f, foot_y - 23.0f,
            1.5f, color, alpha);
    } else {
        grid_rect(
            renderer, view, foot_x - 10.0f, foot_y - 18.0f,
            6.0f, 15.0f, color, alpha);
        grid_rect(
            renderer, view, foot_x - 8.0f, foot_y - 15.0f,
            2.0f, 9.0f, UINT32_C(0x081016), alpha);
        grid_line(
            renderer, view, foot_x + 5.0f, foot_y - 17.0f,
            foot_x + 9.0f, foot_y - 4.0f,
            2.0f, color, alpha);
        grid_circle(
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
    grid_ellipse(
        renderer, view, actor->foot_x,
        actor->foot_y + 1.0f, 8.0f, 3.0f,
        UINT32_C(0x030609), 0.66f);
    if (crew_index == game->active_crew)
        grid_ellipse(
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

int collect_world_depth_items(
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
    if (draw_world_fixture(renderer, view, 52, (float)(x * WORLD_TILE_SIZE + 16),
                           (float)((y + 1) * WORLD_TILE_SIZE), 28, 22)) return;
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

void draw_static_world_depth_item(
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
void scrolling_world_camera(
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

void configure_scrolling_world_view(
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

void draw_scrolling_world_environment(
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

void draw_noir_scene_grade(
    ki_td_soft_renderer *renderer, const ki_td_view *view)
{
    ki_td_soft_fill_rect(
        renderer, view, -2048.0f, -2048.0f,
        4096.0f, 4096.0f,
        UINT32_C(0x0b0e26), 0.34f);
}

void draw_scrolling_world(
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
