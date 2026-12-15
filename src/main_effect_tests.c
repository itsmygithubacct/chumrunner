/*
 * Effect-family inventory: every combat and Matrix effect is rendered
 * with and without its effect state, in normal and reduced motion, and
 * the pixels it owns are measured on the logical 320x240 grid. The art
 * is measured with the UI-font result tags hidden; the tags are counted
 * on their own.
 */

#include "main_internal.h"

#define EFFECT_CANVAS_WIDTH 960
#define EFFECT_CANVAS_HEIGHT 540
#define EFFECT_WORLD_WIDTH 258
#define EFFECT_MATRIX_WIDTH 256
#define EFFECT_WORLD_HEIGHT 224
#define EFFECT_COLOR_SLOTS 8192u
#define EFFECT_COLOR_EMPTY UINT32_MAX

typedef bool (*effect_setup_fn)(game_state *effect, game_state *baseline);

typedef struct effect_family {
    const char *id;
    effect_setup_fn setup;
} effect_family;

typedef struct effect_measure {
    int world_cells;
    int hud_cells;
    int split_cells;
    int colors;
    int text_cells;
    int left;
    int top;
    int right;
    int bottom;
} effect_measure;

static void effect_clear_feedback(game_state *game)
{
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_NONE,
        CHUM_SPECIAL_APPLIED,
        0, -1, -1, -1, 0, 0, 0, 0
    };
}

static void effect_clear_offsets(game_state *game)
{
    (void)memset(game->encounter_crew_offset_x, 0,
                 sizeof game->encounter_crew_offset_x);
    (void)memset(game->encounter_crew_offset_y, 0,
                 sizeof game->encounter_crew_offset_y);
    (void)memset(game->encounter_enemy_offset_x, 0,
                 sizeof game->encounter_enemy_offset_x);
    (void)memset(game->encounter_enemy_offset_y, 0,
                 sizeof game->encounter_enemy_offset_y);
}

/* One runner faces one hostile across open floor. */
static bool effect_duel(game_state *game, int enemy_x)
{
    game_init(game);
    if (game_begin_encounter(game) != GAME_EVENT_ENCOUNTER)
        return false;
    game->enemy_count = 1;
    game->target_enemy = 0;
    game->active_crew = 0;
    game->action_points = 3;
    game->player_x = 10;
    game->player_y = 5;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    game->crew[0].battle_x = 10;
    game->crew[0].battle_y = 5;
    game->crew[1].battle_x = 8;
    game->crew[1].battle_y = 7;
    game->crew[2].battle_x = 8;
    game->crew[2].battle_y = 3;
    game->enemies[0].x = enemy_x;
    game->enemies[0].y = 5;
    game->enemies[0].hp = 200;
    game->enemies[0].max_hp = 200;
    effect_clear_offsets(game);
    effect_clear_feedback(game);
    game->flash_ticks = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "Effect inventory fixture.");
    return true;
}

static bool effect_matrix(game_state *game)
{
    game_init(game);
    game->area_id = 1;
    game->player_x = 14;
    game->player_y = 7;
    game->map_mask |= UINT32_C(1) << 1u;
    if (game_enter_matrix(game) != GAME_EVENT_MATRIX)
        return false;
    effect_clear_feedback(game);
    game->flash_ticks = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "Effect inventory fixture.");
    return true;
}

static bool setup_ranged_attack(game_state *effect, game_state *baseline)
{
    if (!effect_duel(effect, 14) ||
        !game_standard_attack_aim(effect, 0, 0) ||
        game_tactical_action(effect, CHUM_ACTION_FIRE) ==
            GAME_EVENT_NONE ||
        effect->standard_attack_ticks <= 0 ||
        game_standard_attack_melee_target(effect, NULL))
        return false;
    effect_clear_feedback(effect);
    effect->flash_ticks = 0;
    effect->enemy_attack_ticks = 0;
    (void)snprintf(effect->message, sizeof effect->message,
                   "Effect inventory fixture.");
    *baseline = *effect;
    baseline->standard_attack_ticks = 0;
    return true;
}

static bool setup_melee_attack(game_state *effect, game_state *baseline)
{
    if (!effect_duel(effect, 11) ||
        game_tactical_action(effect, CHUM_ACTION_MELEE) !=
            GAME_EVENT_MELEE_HIT ||
        !game_standard_attack_melee_target(effect, NULL))
        return false;
    effect->standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS - 5;
    effect_clear_feedback(effect);
    effect->flash_ticks = 0;
    effect->enemy_attack_ticks = 0;
    (void)snprintf(effect->message, sizeof effect->message,
                   "Effect inventory fixture.");
    *baseline = *effect;
    baseline->standard_attack_ticks = 0;
    return true;
}

static bool setup_enemy_attack(game_state *effect, game_state *baseline)
{
    if (!effect_duel(effect, 14))
        return false;
    effect->enemy_attack_ticks = CHUM_ENEMY_ATTACK_TICKS - 2;
    effect->enemy_attack_actor = 0;
    effect->enemy_attack_target = 0;
    effect->enemy_attack_damage = 5;
    *baseline = *effect;
    baseline->enemy_attack_ticks = 0;
    baseline->enemy_attack_actor = -1;
    baseline->enemy_attack_target = -1;
    baseline->enemy_attack_damage = 0;
    return true;
}

static bool effect_feedback(game_state *effect, game_state *baseline,
                            chum_special_feedback feedback)
{
    effect->special_feedback = feedback;
    *baseline = *effect;
    effect_clear_feedback(baseline);
    return true;
}

static bool setup_spell(game_state *effect, game_state *baseline)
{
    return effect_duel(effect, 13) &&
           effect_feedback(effect, baseline, (chum_special_feedback){
               CHUM_SPECIAL_FEEDBACK_SPELL, CHUM_SPECIAL_APPLIED,
               CHUM_SPECIAL_FEEDBACK_TICKS - 5,
               0, 0, 0, 31, 12, 3, 0
           });
}

static bool setup_cyberware(game_state *effect, game_state *baseline)
{
    const chum_equipment *equipment;
    if (!effect_duel(effect, 13)) return false;
    equipment = game_content_equipment(effect->crew[0].cyberware_id);
    if (!equipment) return false;
    return effect_feedback(effect, baseline, (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_CYBERWARE, CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 4,
        0, 0, effect->crew[0].cyberware_id, equipment->power, 0, 0, 0
    });
}

static bool setup_cooldown(game_state *effect, game_state *baseline)
{
    const chum_program_record *program =
        game_content_program(CHUM_PROGRAM_SPOOF);
    if (!program || !effect_matrix(effect)) return false;
    effect->crew[effect->matrix_operator]
        .program_cooldown[CHUM_PROGRAM_SPOOF] = 2;
    return effect_feedback(effect, baseline, (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_COOLDOWN, CHUM_SPECIAL_BLOCKED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 4,
        effect->matrix_operator, -1, CHUM_PROGRAM_SPOOF,
        program->rating, 0, 0, 2
    });
}

static bool setup_impact(game_state *effect, game_state *baseline)
{
    return effect_duel(effect, 13) &&
           effect_feedback(effect, baseline, (chum_special_feedback){
               CHUM_SPECIAL_FEEDBACK_IMPACT, CHUM_SPECIAL_APPLIED,
               CHUM_SPECIAL_FEEDBACK_TICKS - 5,
               0, 0, effect->crew[0].weapon_id, 11,
               effect->enemies[0].armor, 0, 0
           });
}

static bool setup_reload(game_state *effect, game_state *baseline)
{
    return effect_duel(effect, 13) &&
           effect_feedback(effect, baseline, (chum_special_feedback){
               CHUM_SPECIAL_FEEDBACK_RELOAD, CHUM_SPECIAL_APPLIED,
               CHUM_SPECIAL_FEEDBACK_TICKS - 5,
               0, -1, effect->crew[0].weapon_id, 3, 0, 0, 0
           });
}

static bool setup_support(game_state *effect, game_state *baseline)
{
    if (!effect_duel(effect, 13)) return false;
    effect->enemy_count = 2;
    effect->enemies[1] = effect->enemies[0];
    effect->enemies[1].x = 13;
    effect->enemies[1].y = 3;
    effect->enemies[0].hp = effect->enemies[0].max_hp - 8;
    return effect_feedback(effect, baseline, (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SUPPORT, CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        CHUM_CREW_COUNT + 1, 0, -1, 8, 0, 0, 0
    });
}

static bool setup_matrix_travel(game_state *effect, game_state *baseline)
{
    return effect_matrix(effect) &&
           effect_feedback(effect, baseline, (chum_special_feedback){
               CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL, CHUM_SPECIAL_APPLIED,
               CHUM_SPECIAL_FEEDBACK_TICKS - 8,
               effect->matrix_operator, -1, 1, 0, 0, 0, 0
           });
}

static bool setup_matrix_ice(game_state *effect, game_state *baseline)
{
    const chum_matrix_ice *ice = game_content_matrix_ice(CHUM_ICE_ATTACK);
    if (!ice || !effect_matrix(effect)) return false;
    effect->matrix_ice_id = CHUM_ICE_ATTACK;
    effect->matrix_ice_hp = ice->integrity;
    effect->matrix_shield = 0;
    return effect_feedback(effect, baseline, (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_MATRIX_ICE, CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 6,
        effect->matrix_operator, -1, CHUM_ICE_ATTACK,
        CHUM_MATRIX_VISUAL_ATTACK, 0, 0, 0
    });
}

static bool setup_downed(game_state *effect, game_state *baseline)
{
    if (!effect_duel(effect, 14)) return false;
    *baseline = *effect;
    effect->crew[1].hp = 0;
    effect->crew[1].runner_state = CHUM_RUNNER_INCAPACITATED;
    return true;
}

static bool setup_defeated(game_state *effect, game_state *baseline)
{
    if (!effect_duel(effect, 13)) return false;
    effect->enemy_count = 2;
    effect->enemies[1] = effect->enemies[0];
    effect->enemies[1].x = 13;
    effect->enemies[1].y = 3;
    effect->target_enemy = 1;
    *baseline = *effect;
    effect->enemies[0].hp = 0;
    return true;
}

static const effect_family EFFECT_FAMILIES[] = {
    {"ranged-attack", setup_ranged_attack},
    {"melee-attack", setup_melee_attack},
    {"enemy-attack", setup_enemy_attack},
    {"spell", setup_spell},
    {"cyberware", setup_cyberware},
    {"cooldown", setup_cooldown},
    {"impact", setup_impact},
    {"reload", setup_reload},
    {"support", setup_support},
    {"matrix-travel", setup_matrix_travel},
    {"matrix-ice", setup_matrix_ice},
    {"downed", setup_downed},
    {"defeated", setup_defeated},
};

/* Count a 24-bit colour once; false when the table would overfill. */
static bool effect_add_color(uint32_t *slots, int *unique, uint32_t color)
{
    size_t slot = (size_t)((color * UINT32_C(2654435761)) %
                           EFFECT_COLOR_SLOTS);
    while (slots[slot] != EFFECT_COLOR_EMPTY) {
        if (slots[slot] == color) return true;
        slot = (slot + 1u) % EFFECT_COLOR_SLOTS;
    }
    if ((size_t)*unique >= EFFECT_COLOR_SLOTS / 2u) return false;
    slots[slot] = color;
    (*unique)++;
    return true;
}

/*
 * Compare two frames block by block. Each logical pixel covers a
 * scale x scale block of screen pixels; it belongs to the effect when
 * any of those pixels differs, and it is split when the effect frame
 * does not fill the block with one colour.
 */
static bool effect_measure_frames(
    const uint8_t *effect, const uint8_t *baseline,
    const ki_td_view *view, game_mode mode, effect_measure *measure)
{
    static uint32_t colors[EFFECT_COLOR_SLOTS];
    int width = mode == GAME_MODE_MATRIX ?
        EFFECT_MATRIX_WIDTH : EFFECT_WORLD_WIDTH;
    int scale = (int)ki_td_screen_scale(view, 1.0f);
    int origin_x = ki_td_screen_x(view, 0.0f);
    int origin_y = ki_td_screen_y(view, 0.0f);
    int lx;
    int ly;
    size_t slot;

    *measure = (effect_measure){0, 0, 0, 0, 0, GAME_LOGICAL_WIDTH,
                                GAME_LOGICAL_HEIGHT, -1, -1};
    for (slot = 0; slot < EFFECT_COLOR_SLOTS; ++slot)
        colors[slot] = EFFECT_COLOR_EMPTY;
    if (scale < 1 ||
        ki_td_screen_scale(view, 1.0f) != (float)scale ||
        origin_x < 0 || origin_y < 0 ||
        origin_x + GAME_LOGICAL_WIDTH * scale > EFFECT_CANVAS_WIDTH ||
        origin_y + GAME_LOGICAL_HEIGHT * scale > EFFECT_CANVAS_HEIGHT)
        return false;
    for (ly = 0; ly < GAME_LOGICAL_HEIGHT; ++ly) {
        for (lx = 0; lx < GAME_LOGICAL_WIDTH; ++lx) {
            bool changed = false;
            bool split = false;
            uint32_t first = 0;
            int dx;
            int dy;
            for (dy = 0; dy < scale; ++dy) {
                for (dx = 0; dx < scale; ++dx) {
                    size_t offset =
                        ((size_t)(origin_y + ly * scale + dy) *
                             EFFECT_CANVAS_WIDTH +
                         (size_t)(origin_x + lx * scale + dx)) * 4u;
                    uint32_t color =
                        ((uint32_t)effect[offset] << 16) |
                        ((uint32_t)effect[offset + 1u] << 8) |
                        (uint32_t)effect[offset + 2u];
                    if (dx == 0 && dy == 0) first = color;
                    else if (color != first) split = true;
                    if (memcmp(effect + offset, baseline + offset, 4u) != 0) {
                        changed = true;
                        if (!effect_add_color(colors, &measure->colors,
                                              color))
                            return false;
                    }
                }
            }
            if (!changed) continue;
            if (split) measure->split_cells++;
            if (lx < width && ly < EFFECT_WORLD_HEIGHT) {
                measure->world_cells++;
                if (lx < measure->left) measure->left = lx;
                if (ly < measure->top) measure->top = ly;
                if (lx > measure->right) measure->right = lx;
                if (ly > measure->bottom) measure->bottom = ly;
            } else {
                measure->hud_cells++;
            }
        }
    }
    if (measure->world_cells == 0)
        measure->left = measure->top = measure->right =
            measure->bottom = -1;
    return true;
}

/* Logical pixels whose screen block differs at all between two frames. */
static int effect_changed_cells(
    const uint8_t *first, const uint8_t *second, const ki_td_view *view)
{
    int scale = (int)ki_td_screen_scale(view, 1.0f);
    int origin_x = ki_td_screen_x(view, 0.0f);
    int origin_y = ki_td_screen_y(view, 0.0f);
    int cells = 0;
    int lx;
    int ly;
    for (ly = 0; ly < GAME_LOGICAL_HEIGHT; ++ly) {
        for (lx = 0; lx < GAME_LOGICAL_WIDTH; ++lx) {
            bool changed = false;
            int dy;
            for (dy = 0; dy < scale && !changed; ++dy) {
                size_t offset =
                    ((size_t)(origin_y + ly * scale + dy) *
                         EFFECT_CANVAS_WIDTH +
                     (size_t)(origin_x + lx * scale)) * 4u;
                changed = memcmp(first + offset, second + offset,
                                 (size_t)scale * 4u) != 0;
            }
            if (changed) cells++;
        }
    }
    return cells;
}

static bool effect_render(ki_td_soft_renderer *renderer,
                          const game_state *game, bool tags,
                          uint8_t *copy)
{
    const uint8_t *rgba;
    bool drawn;
    game_render_hide_effect_tags(!tags);
    drawn = game_render(renderer, game);
    game_render_hide_effect_tags(false);
    if (!drawn) return false;
    rgba = ki_td_soft_pack_rgba(renderer);
    if (!rgba) return false;
    (void)memcpy(copy, rgba, renderer->rgba_size);
    return true;
}

static bool effect_view(ki_td_view *view)
{
    ki_td_fit_spec spec;
    if (!ki_td_fit_spec_init(&spec, GAME_LOGICAL_WIDTH,
                             GAME_LOGICAL_HEIGHT,
                             EFFECT_CANVAS_WIDTH, EFFECT_CANVAS_HEIGHT))
        return false;
    spec.scale_policy = KI_TD_SCALE_PIXEL_ART;
    spec.integer_scale_threshold = 2.0f;
    spec.minimum_scale = 0.5f;
    return ki_td_view_fit(view, &spec);
}

int effect_inventory_test(void)
{
    ki_td_soft_renderer renderer = {0};
    ki_td_view view;
    game_state effect;
    game_state baseline;
    uint8_t *effect_rgba = NULL;
    uint8_t *baseline_rgba = NULL;
    uint8_t *tagged_rgba = NULL;
    size_t family;
    int on_grid = 0;
    int reduced_cues = 0;
    int seams;
    int status = EXIT_FAILURE;

    if (!effect_view(&view) ||
        !ki_td_soft_renderer_init(&renderer, EFFECT_CANVAS_WIDTH,
                                  EFFECT_CANVAS_HEIGHT)) {
        (void)fprintf(stderr, "FAIL effect inventory renderer\n");
        return EXIT_FAILURE;
    }
    effect_rgba = malloc(renderer.rgba_size);
    baseline_rgba = malloc(renderer.rgba_size);
    tagged_rgba = malloc(renderer.rgba_size);
    if (!effect_rgba || !baseline_rgba || !tagged_rgba) {
        (void)fprintf(stderr, "FAIL effect inventory buffers\n");
        goto done;
    }
    for (family = 0;
         family < sizeof EFFECT_FAMILIES / sizeof EFFECT_FAMILIES[0];
         ++family) {
        effect_measure normal;
        effect_measure reduced;
        int motion;
        for (motion = 0; motion < 2; ++motion) {
            effect_measure *measure = motion == 0 ? &normal : &reduced;
            if (!EFFECT_FAMILIES[family].setup(&effect, &baseline)) {
                (void)fprintf(stderr, "FAIL effect fixture %s\n",
                              EFFECT_FAMILIES[family].id);
                goto done;
            }
            effect.cinematic_reduced_motion = motion;
            baseline.cinematic_reduced_motion = motion;
            if (!effect_render(&renderer, &effect, false, effect_rgba) ||
                !effect_render(&renderer, &baseline, false,
                               baseline_rgba) ||
                !effect_render(&renderer, &effect, true, tagged_rgba) ||
                !effect_measure_frames(effect_rgba, baseline_rgba,
                                       &view, effect.mode, measure)) {
                (void)fprintf(stderr, "FAIL effect measurement %s\n",
                              EFFECT_FAMILIES[family].id);
                goto done;
            }
            measure->text_cells =
                effect_changed_cells(tagged_rgba, effect_rgba, &view);
        }
        if (normal.world_cells == 0) {
            (void)fprintf(stderr, "FAIL effect %s is not drawn in the "
                          "world\n", EFFECT_FAMILIES[family].id);
            goto done;
        }
        if (normal.split_cells == 0 && reduced.split_cells == 0)
            on_grid++;
        if (reduced.world_cells + reduced.hud_cells > 0) reduced_cues++;
        (void)printf(
            "effect %s world=%d hud=%d split=%d colors=%d text=%d "
            "box=%d,%d,%d,%d reduced-world=%d reduced-hud=%d "
            "reduced-split=%d reduced-text=%d\n",
            EFFECT_FAMILIES[family].id, normal.world_cells,
            normal.hud_cells, normal.split_cells, normal.colors,
            normal.text_cells,
            normal.left, normal.top, normal.right, normal.bottom,
            reduced.world_cells, reduced.hud_cells, reduced.split_cells,
            reduced.text_cells);
    }
    seams = game_render_grid_seams();
    if (seams != 0) {
        (void)fprintf(stderr, "FAIL effect grid seams=%d at 1.25x\n",
                      seams);
        goto done;
    }
    (void)printf(
        "PASS effect-inventory families=%zu on-grid=%d reduced-cues=%d "
        "fractional-seams=%d\n",
        sizeof EFFECT_FAMILIES / sizeof EFFECT_FAMILIES[0], on_grid,
        reduced_cues, seams);
    status = EXIT_SUCCESS;
done:
    free(effect_rgba);
    free(baseline_rgba);
    free(tagged_rgba);
    ki_td_soft_renderer_destroy(&renderer);
    return status;
}
