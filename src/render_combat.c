/*
 * Encounter presentation: attacks, special feedback, actor states, and
 * the tactical view.
 */

#include "render_internal.h"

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

void draw_special_feedback(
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

void draw_tactical(ki_td_soft_renderer *renderer,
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
