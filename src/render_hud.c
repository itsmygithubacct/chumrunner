/*
 * Persistent HUD: meters, message bar, goal bar, party rail, and the
 * legacy grid world.
 */

#include "render_internal.h"

void draw_compact_meter(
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

void draw_bottom_message_bar(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 224.0f, 320.0f, 16.0f,
        UINT32_C(0x0e0b09), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 224.0f, 320.0f, 1.0f,
        GAME_PROFILE.wall, 1.0f);
    if (game_message_visible(game)) {
        /* The context line spends the canvas width left of the control
         * legend, and wraps onto a second line when the bar is tall
         * enough to hold two. */
        int bar_pixels = ki_td_screen_y(view, 240.0f) -
            ki_td_screen_y(view, 224.0f);
        int columns = (ki_td_screen_x(view, 258.0f) -
            ki_td_screen_x(view, 4.0f)) / SR_FONT_W;
        int lines = bar_pixels >= 2 * SR_FONT_H ? 2 : 1;
        float step = bar_pixels > 0 ?
            16.0f * (float)SR_FONT_H / (float)bar_pixels : 16.0f;
        if (columns < 8) columns = 8;
        if (strlen(game_l10n_source(game->message)) <= (size_t)columns)
            text_at(
                canvas, view, 4.0f, 228.0f,
                game->message, GAME_PROFILE.text, 1);
        else
            draw_workstation_wrapped(
                canvas, view, 4.0f,
                224.0f + (16.0f - (float)lines * step) / 2.0f,
                game->message, columns < 60 ? (size_t)columns : 60u,
                lines, step, GAME_PROFILE.text);
    }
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
        renderer, view, 0.0f, 187.0f, (float)WORLD_VIEW_WIDTH, 37.0f,
        UINT32_C(0x071015), 0.96f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 187.0f, (float)WORLD_VIEW_WIDTH, 1.0f,
        GAME_PROFILE.accent, 1.0f);
    text_at(
        canvas, view, 4.0f, 190.0f,
        header, GAME_PROFILE.accent, 1);
    draw_workstation_wrapped(
        canvas, view, 4.0f, 200.0f, active_text,
        60u, 2, 9.0f, GAME_PROFILE.text);
}

void draw_world_party_rail(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const float panel_x = (float)WORLD_VIEW_WIDTH + 1.0f;
    int index;
    ki_td_soft_fill_rect(
        renderer, view, 258.0f, 0.0f, 62.0f, 224.0f,
        UINT32_C(0x0d0b0a), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, (float)WORLD_VIEW_WIDTH, 0.0f, 1.0f, 224.0f,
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
            renderer, view, panel_x, top + 2.0f, 60.0f, 66.0f,
            UINT32_C(0x101b22), 1.0f);
        (void)draw_panel_art(renderer, view, panel_x, top + 2.0f, 60, 66);
        ki_td_soft_fill_rect(
            renderer, view, panel_x, top + 2.0f, 60.0f, 1.0f,
            border, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, panel_x, top + 67.0f, 60.0f, 1.0f,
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
            detail, GAME_PROFILE.muted_text, 1);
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

void mask_outside_logical_frame(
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

void draw_legacy_world(ki_td_soft_renderer *renderer,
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
