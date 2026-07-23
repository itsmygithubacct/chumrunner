#include "game.h"

#include <stdio.h>

#define MAP_X 20.0f
#define MAP_Y 38.0f
#define TILE_W 14.0f
#define TILE_H 10.0f
#define BATTLE_X 24.0f
#define BATTLE_Y 48.0f
#define BATTLE_TILE_W 14.0f
#define BATTLE_TILE_H 13.0f
#define GAME_BACKDROP_COUNT 4

static sr_canvas game_backdrops[GAME_BACKDROP_COUNT];

bool game_graphics_init(void)
{
    static const char *const paths[GAME_BACKDROP_COUNT] = {
        "assets/graphics/bitmaps/backdrops/null-market.ppm",
        "assets/graphics/bitmaps/backdrops/azure-transit.ppm",
        "assets/graphics/bitmaps/backdrops/kestrel-lab.ppm",
        "assets/graphics/bitmaps/backdrops/hostile-matrix.ppm"
    };
    int index;
    game_graphics_shutdown();
    for (index = 0; index < GAME_BACKDROP_COUNT; ++index) {
        if (!sr_load_ppm(&game_backdrops[index], paths[index]) ||
            game_backdrops[index].w != 320 ||
            game_backdrops[index].h != 180) {
            game_graphics_shutdown();
            return false;
        }
    }
    return true;
}

void game_graphics_shutdown(void)
{
    int index;
    for (index = 0; index < GAME_BACKDROP_COUNT; ++index)
        sr_canvas_free(&game_backdrops[index]);
}

static void draw_backdrop(ki_td_soft_renderer *renderer,
                          const ki_td_view *view, const game_state *game)
{
    const sr_canvas *backdrop;
    int index;
    int x;
    int y;
    int right;
    int bottom;
    if (!renderer || !view || !game) return;
    index = game->mode == GAME_MODE_MATRIX ? 3 : game->area_id;
    if (index < 0 || index >= GAME_BACKDROP_COUNT) return;
    backdrop = &game_backdrops[index];
    if (!backdrop->px) return;
    x = ki_td_screen_x(view, 12.0f);
    y = ki_td_screen_y(view, 30.0f);
    right = ki_td_screen_x(view, 308.0f);
    bottom = ki_td_screen_y(view, 196.0f);
    if (right <= x || bottom <= y) return;
    sr_blit_scaled(ki_td_soft_canvas(renderer), backdrop, x, y,
                   right - x, bottom - y, 1.0f);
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

static void draw_world(ki_td_soft_renderer *renderer,
                       const ki_td_view *view, const game_state *game)
{
    const chum_area *area = game_content_area(game->area_id);
    int x;
    int y;
    for (y = 0; y < GAME_WORLD_ROWS; ++y) {
        for (x = 0; x < GAME_WORLD_COLUMNS; ++x) {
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
                           MAP_X + (float)game->player_x * TILE_W + TILE_W * 0.5f,
                           MAP_Y + (float)game->player_y * TILE_H + TILE_H * 0.5f,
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
    text_at(canvas, ui_view, 171.0f, 43.0f, "CREW", GAME_PROFILE.accent, 1);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        (void)snprintf(label, sizeof label, "%s %d/%d E%d L%d %s",
                       game_crew_name(index), member->hp, member->max_hp,
                       member->edge, member->loyalty,
                       game_status_name(member->status));
        text_at(canvas, ui_view, 171.0f, 55.0f + (float)index * 15.0f,
                label, index == game->active_crew ? GAME_PROFILE.player :
                                                   GAME_PROFILE.text, 1);
    }
    text_at(canvas, ui_view, 171.0f, 103.0f, "HOSTILES", GAME_PROFILE.enemy, 1);
    for (index = 0; index < game->enemy_count; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        (void)snprintf(label, sizeof label, "%d:%s %d/%d", index + 1,
                       game_status_name(enemy->status), enemy->hp,
                       enemy->max_hp);
        text_at(canvas, ui_view, 171.0f, 115.0f + (float)index * 11.0f,
                label, index == game->target_enemy ? GAME_PROFILE.enemy :
                                                     GAME_PROFILE.text, 1);
    }
    (void)snprintf(label, sizeof label, "ROUND %d AP %d COVER %d TRACE %d%%",
                   game->combat_round, game->action_points,
                   game->cover, game->trace);
    text_at(canvas, ui_view, 25.0f, 145.0f, label, GAME_PROFILE.accent, 1);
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
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    if (!dialogue) return;
    ki_td_soft_fill_rect(renderer, world_view, 28.0f, 54.0f,
                         264.0f, 90.0f, GAME_PROFILE.panel, 1.0f);
    ki_td_soft_fill_rect(renderer, world_view, 34.0f, 60.0f,
                         252.0f, 78.0f, GAME_PROFILE.background, 1.0f);
    text_at(canvas, ui_view, 43.0f, 68.0f, dialogue->speaker,
            GAME_PROFILE.accent, 2);
    text_at(canvas, ui_view, 43.0f, 91.0f, dialogue->prompt,
            GAME_PROFILE.text, 1);
    text_at(canvas, ui_view, 43.0f, 116.0f,
            "Y SUPPORTIVE: LOYALTY   N PRAGMATIC: PAY + CONSEQUENCE",
            GAME_PROFILE.player, 1);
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
    ki_td_soft_fill_rect(renderer, &ui_view, 8.0f, 6.0f, 304.0f, 226.0f,
                         GAME_PROFILE.panel, 1.0f);
    ki_td_soft_fill_rect(renderer, &ui_view, 12.0f, 10.0f, 296.0f, 20.0f,
                         GAME_PROFILE.background, 1.0f);
    draw_backdrop(renderer, &world_view, game);
    draw_world(renderer, &world_view, game);
    if (game->mode == GAME_MODE_ENCOUNTER)
        draw_tactical(renderer, &world_view, &ui_view, game);
    else if (game->mode == GAME_MODE_MATRIX)
        draw_matrix(renderer, &world_view, &ui_view, game);
    else if (game->mode == GAME_MODE_DIALOGUE)
        draw_dialogue(renderer, &world_view, &ui_view, game);

    ki_td_soft_fill_rect(renderer, &ui_view, 16.0f, 166.0f,
                         288.0f, 60.0f, GAME_PROFILE.background, 0.98f);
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
