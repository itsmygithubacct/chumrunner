/*
 * Matrix presentation: nodes, portals, programs, ICE, persona, rail, and
 * the perspective stage.
 */

#include "render_internal.h"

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

void draw_matrix_rail(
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

void draw_matrix(ki_td_soft_renderer *renderer,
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
