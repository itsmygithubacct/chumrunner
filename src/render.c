#include "game.h"

#include "kilix_assets.h"
#include "kilix_ui.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#define MAP_X 20.0f
#define MAP_Y 38.0f
#define TILE_W 14.0f
#define TILE_H 10.0f
#define BATTLE_X 24.0f
#define BATTLE_Y 48.0f
#define BATTLE_TILE_W 14.0f
#define BATTLE_TILE_H 13.0f
#define GAME_BACKDROP_COUNT 4

static kilix_asset_cache game_graphics_cache;
static kilix_asset_manifest game_graphics_manifest;
static const kilix_asset_image *game_backdrops[GAME_BACKDROP_COUNT];
static bool game_graphics_cache_ready;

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
    int index;

    game_graphics_shutdown();
    kilix_asset_locator_init(&locator);
    locator.environment_variable = "CHUMRUNNER_ASSET_ROOT";
    locator.source_root = ".";
    kilix_asset_limits_init(&limits);
    limits.max_file_bytes = 8u * 1024u * 1024u;
    limits.max_image_bytes = 16u * 1024u * 1024u;
    limits.max_dimension = 1024u;
    if (!kilix_asset_cache_init(&game_graphics_cache, GAME_BACKDROP_COUNT,
                                4u * 1024u * 1024u))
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
    return true;
}

void game_graphics_shutdown(void)
{
    (void)memset(game_backdrops, 0, sizeof game_backdrops);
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
    ki_td_rgba8 image;
    int index;
    if (!renderer || !view || !game) return;
    index = game->mode == GAME_MODE_MATRIX ? 3 : game->area_id;
    if (index < 0 || index >= GAME_BACKDROP_COUNT) return;
    backdrop = game_backdrops[index];
    if (!kilix_asset_image_is_valid(backdrop) ||
        backdrop->width > (uint32_t)INT_MAX ||
        backdrop->height > (uint32_t)INT_MAX)
        return;
    image = ki_td_rgba8_make(backdrop->pixels, (int)backdrop->width,
                             (int)backdrop->height);
    image.stride = backdrop->stride;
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
    case 'E': return GAME_PROFILE.accent;
    case 'D': return UINT32_C(0xa66cff);
    case 'c': return UINT32_C(0x275c69);
    case '<':
    case '>': return GAME_PROFILE.player;
    default: return GAME_PROFILE.ground;
    }
}

static int title_scale(const ki_td_view *view)
{
    return view->scale >= 2.0f ? 2 : 1;
}

static void text_at(sr_canvas *canvas, const ki_td_view *view,
                    float x, float y, const char *text,
                    uint32_t color, int scale)
{
    sr_text_shadow(canvas, (float)ki_td_screen_x(view, x),
                   (float)ki_td_screen_y(view, y), text, color, 1.0f, scale);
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

static void draw_world(ki_td_soft_renderer *renderer,
                       const ki_td_view *view, const game_state *game)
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
            uint32_t color = tile_color(tile);
            float alpha = tile == '.' ? 0.48f :
                          (tile == '#' ? 0.80f : 0.68f);
            float px = MAP_X + (float)x * TILE_W;
            float py = MAP_Y + (float)y * TILE_H;
            if (tile == 'N' &&
                (game->dialogue_flags &
                 (UINT32_C(1) << (unsigned int)game->area_id)) != 0u)
                color = GAME_PROFILE.ground;
            if (tile == 'J' && game->mission_phase != 1)
                color = GAME_PROFILE.ground;
            if (tile == 'E' && !game->extraction_ready)
                color = GAME_PROFILE.wall;
            ki_td_soft_fill_rect(renderer, view, px, py,
                                 TILE_W - 1.0f, TILE_H - 1.0f,
                                 color, alpha);
            if (tile == 'N' || tile == 'T' || tile == 'J' || tile == 'E')
                ki_td_soft_fill_circle(renderer, view,
                                       px + TILE_W * 0.5f,
                                       py + TILE_H * 0.5f, 2.1f,
                                       GAME_PROFILE.background, 1.0f);
        }
    }
    ki_td_soft_fill_circle(renderer, view,
                           have_player_rect ?
                               player_rect.x + player_rect.width * 0.5f :
                               MAP_X + (float)game->player_x * TILE_W +
                                   TILE_W * 0.5f,
                           have_player_rect ?
                               player_rect.y + player_rect.height * 0.5f :
                               MAP_Y + (float)game->player_y * TILE_H +
                                   TILE_H * 0.5f,
                           4.2f, GAME_PROFILE.player, 1.0f);
}

static void draw_tactical(ki_td_soft_renderer *renderer,
                          const ki_td_view *world_view,
                          const ki_td_view *ui_view,
                          const game_state *game)
{
    const chum_battlefield *field = game_content_battlefield(
        game->mission_id >= 0 ? game->mission_id : game->area_id);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    kilix_ui_focus party_focus;
    kilix_ui_party_member party[CHUM_CREW_COUNT];
    kilix_ui_style party_style =
        game_ui_style(GAME_PROFILE.panel, GAME_PROFILE.accent);
    char loyalty[CHUM_CREW_COUNT][16];
    char label[96];
    int x;
    int y;
    int index;
    ki_td_soft_fill_rect(renderer, world_view, 16.0f, 34.0f,
                         288.0f, 130.0f, GAME_PROFILE.panel, 0.58f);
    for (y = 0; y < CHUM_BATTLE_ROWS; ++y) {
        for (x = 0; x < CHUM_BATTLE_COLUMNS; ++x) {
            uint32_t color = field->rows[y][x] == '#' ? GAME_PROFILE.wall :
                             (field->rows[y][x] == 'c' ?
                              UINT32_C(0x32707a) : GAME_PROFILE.ground);
            float alpha = field->rows[y][x] == '#' ? 0.88f :
                          (field->rows[y][x] == 'c' ? 0.72f : 0.58f);
            ki_td_soft_fill_rect(renderer, world_view,
                                 BATTLE_X + (float)x * BATTLE_TILE_W,
                                 BATTLE_Y + (float)y * BATTLE_TILE_H,
                                 BATTLE_TILE_W - 1.0f,
                                 BATTLE_TILE_H - 1.0f, color, alpha);
        }
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        if (member->hp <= 0) continue;
        ki_td_soft_fill_circle(renderer, world_view,
            BATTLE_X + (float)member->battle_x * BATTLE_TILE_W + 6.0f,
            BATTLE_Y + (float)member->battle_y * BATTLE_TILE_H + 6.0f,
            index == game->active_crew ? 4.8f : 3.5f,
            index == game->active_crew ? GAME_PROFILE.player :
                                         GAME_PROFILE.accent, 1.0f);
    }
    for (index = 0; index < game->enemy_count; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        if (enemy->hp <= 0) continue;
        ki_td_soft_fill_rect(renderer, world_view,
            BATTLE_X + (float)enemy->x * BATTLE_TILE_W + 2.0f,
            BATTLE_Y + (float)enemy->y * BATTLE_TILE_H + 2.0f,
            index == game->target_enemy ? 9.0f : 7.0f,
            index == game->target_enemy ? 9.0f : 7.0f,
            index == game->target_enemy ? GAME_PROFILE.enemy :
                                          UINT32_C(0xa82d5b), 1.0f);
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        (void)snprintf(loyalty[index], sizeof loyalty[index], "L%d",
                       member->loyalty);
        party[index] = (kilix_ui_party_member){
            game_crew_name(index), loyalty[index],
            member->status == CHUM_STATUS_CLEAR ? "OK" :
                game_status_name(member->status), "H",
            (float)member->hp, (float)member->max_hp, "E",
            (float)member->edge, (float)member->max_edge, member->hp > 0
        };
    }
    party_style.row_height = 11;
    party_style.padding = 2;
    party_style.panel_alpha = 0.82f;
    kilix_ui_focus_init(&party_focus, CHUM_CREW_COUNT, CHUM_CREW_COUNT);
    party_focus.selected = (size_t)game->active_crew;
    kilix_ui_draw_party(renderer, ui_view, (ki_td_rect){164, 36, 140, 72},
                        &party_style, NULL, &party_focus,
                        party, CHUM_CREW_COUNT);
    text_at(canvas, ui_view, 171.0f, 111.0f, "HOSTILES", GAME_PROFILE.enemy, 1);
    for (index = 0; index < game->enemy_count; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        (void)snprintf(label, sizeof label, "%d:%s %d/%d", index + 1,
                       game_status_name(enemy->status), enemy->hp,
                       enemy->max_hp);
        text_at(canvas, ui_view, 171.0f, 122.0f + (float)index * 10.0f,
                label, index == game->target_enemy ? GAME_PROFILE.enemy :
                                                     GAME_PROFILE.text, 1);
    }
    (void)snprintf(label, sizeof label, "ROUND %d AP %d COVER %d TRACE %d%%",
                   game->combat_round, game->action_points,
                   game->cover, game->trace);
    text_at(canvas, ui_view, 25.0f, 151.0f, label, GAME_PROFILE.accent, 1);
}

static void draw_matrix(ki_td_soft_renderer *renderer,
                        const ki_td_view *world_view,
                        const ki_td_view *ui_view,
                        const game_state *game)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char label[96];
    int x;
    int y;
    ki_td_soft_fill_rect(renderer, world_view, 26.0f, 36.0f,
                         268.0f, 126.0f, UINT32_C(0x071b28), 0.58f);
    for (y = 0; y < CHUM_MATRIX_ROWS; ++y) {
        for (x = 0; x < CHUM_MATRIX_COLUMNS; ++x) {
            char node = game_content_matrix()->rows[y][x];
            uint32_t color = node == '#' ? GAME_PROFILE.wall :
                             (node == 'O' ? GAME_PROFILE.accent :
                              (node == 'I' ? GAME_PROFILE.enemy :
                               GAME_PROFILE.ground));
            float px = 45.0f + (float)x * 32.0f;
            float py = 48.0f + (float)y * 19.0f;
            ki_td_soft_fill_rect(renderer, world_view, px, py,
                                 27.0f, 14.0f, color, 0.78f);
            if (node != '#')
                ki_td_soft_fill_circle(renderer, world_view,
                                       px + 13.0f, py + 7.0f, 2.0f,
                                       GAME_PROFILE.background, 1.0f);
        }
    }
    ki_td_soft_fill_circle(renderer, world_view,
                           45.0f + (float)game->matrix_x * 32.0f + 13.0f,
                           48.0f + (float)game->matrix_y * 19.0f + 7.0f,
                           5.0f, GAME_PROFILE.player, 1.0f);
    (void)snprintf(label, sizeof label,
                   "MATRIX AP %d/3  ICE %d  TRACE %d%%  OBJECTIVE %d/2",
                   game->matrix_ap, game->matrix_ice_hp, game->trace,
                   game->matrix_progress);
    text_at(canvas, ui_view, 42.0f, 146.0f, label, GAME_PROFILE.accent, 1);
}

static void draw_dialogue(ki_td_soft_renderer *renderer,
                          const ki_td_view *world_view,
                          const ki_td_view *ui_view,
                          const game_state *game)
{
    const chum_dialogue *dialogue = game_content_dialogue(game->dialogue_id);
    const char *lines[1];
    kilix_ui_style style =
        game_ui_style(GAME_PROFILE.background, GAME_PROFILE.accent);
    (void)world_view;
    if (!dialogue) return;
    style.row_height = 22;
    lines[0] = dialogue->prompt;
    kilix_ui_draw_dialogue(
        renderer, ui_view, (ki_td_rect){28, 54, 264, 90}, &style, NULL,
        NULL, dialogue->speaker, lines, 1u,
        "[Y] SUPPORTIVE   [N] PRAGMATIC");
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
    if (game->flash_ticks > 0) {
        int x = ki_td_shake_axis(game->tick, 5.0f, UINT32_C(0x43));
        int y = ki_td_shake_axis(game->tick, 4.0f, UINT32_C(0xa7));
        ki_td_view_set_offset(&world_view, x, y);
    }
    ki_td_soft_clear(renderer, GAME_PROFILE.background);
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
    draw_world(renderer, &world_view, game);
    if (game->mode == GAME_MODE_ENCOUNTER)
        draw_tactical(renderer, &world_view, &ui_view, game);
    else if (game->mode == GAME_MODE_MATRIX)
        draw_matrix(renderer, &world_view, &ui_view, game);
    else if (game->mode == GAME_MODE_DIALOGUE)
        draw_dialogue(renderer, &world_view, &ui_view, game);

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
    (void)snprintf(status, sizeof status,
                   "%s HP%d/%d E%d L%d  CRED%d REP%d  %s",
                   game_crew_name(game->active_crew), active->hp,
                   active->max_hp, active->edge, active->loyalty,
                   game->credits, game->reputation,
                   game_content_area(game->area_id)->name);
    text_at(canvas, &ui_view, 22.0f, 183.0f, status,
            GAME_PROFILE.accent, 1);
    mission = game_content_mission(game->mission_id);
    (void)snprintf(mission_line, sizeof mission_line,
                   "JOB: %s  PHASE %d  ITEMS %d/%d/%d/%d",
                   mission ? mission->name :
                   (game->mission_stage == CHUM_MISSION_COUNT ?
                    "CAMPAIGN COMPLETE" : "FIND CONTACT"),
                   game->mission_phase, game->inventory[0], game->inventory[1],
                   game->inventory[2], game->inventory[3]);
    text_at(canvas, &ui_view, 22.0f, 195.0f, mission_line,
            GAME_PROFILE.player, 1);
    if (game->mode == GAME_MODE_WORLD)
        text_at(canvas, &ui_view, 22.0f, 212.0f,
                "WASD MOVE ENTER TALK M JACK Z/X/C LOADOUT F5/F9 SAVE/LOAD Q QUIT",
                GAME_PROFILE.text, 1);
    else if (game->mode == GAME_MODE_ENCOUNTER)
        text_at(canvas, &ui_view, 22.0f, 212.0f,
                "WASD MOVE 1 FIRE 2 ROLE 3 COVER 4 SWAP 5 OW 6 TARGET 7 ITEM M JACK",
                GAME_PROFILE.text, 1);
    else if (game->mode == GAME_MODE_MATRIX)
        text_at(canvas, &ui_view, 22.0f, 212.0f,
                "WASD ROUTE 1 SPOOF 2 SLEAZE 3 SPIKE ESC JACK OUT",
                GAME_PROFILE.text, 1);
    else
        text_at(canvas, &ui_view, 22.0f, 212.0f,
                "Y SUPPORTIVE  N PRAGMATIC  ESC DEFER",
                GAME_PROFILE.text, 1);
    return ki_td_soft_pack_rgba(renderer) != NULL;
}
