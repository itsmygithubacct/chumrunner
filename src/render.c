/*
 * Frame composition entry point and shared drawing helpers.
 */

#include "render_internal.h"

void draw_backdrop(ki_td_soft_renderer *renderer,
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

uint32_t tile_color(char tile)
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

bool contract_opportunity_at(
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

void localized_text_at(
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

void text_at(sr_canvas *canvas, const ki_td_view *view,
                    float x, float y, const char *text,
                    uint32_t color, int scale)
{
    localized_text_at(
        canvas, view, x, y, game_l10n_source(text), color, scale);
}

void revealed_lines(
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

kilix_ui_style game_ui_style(uint32_t panel, uint32_t border)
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

bool draw_foot_anchored(ki_td_soft_renderer *renderer,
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

float world_cell_center(int cell)
{
    return (float)(cell * WORLD_TILE_SIZE) +
           (float)WORLD_TILE_SIZE * 0.5f;
}

float encounter_position_pixel(int position)
{
    return (float)position * (float)WORLD_TILE_SIZE /
           (float)CHUM_WORLD_POSITION_SCALE;
}

float crew_encounter_center_x(
    const game_state *game, int crew_index)
{
    return encounter_position_pixel(
        game_crew_encounter_position_x(game, crew_index));
}

float crew_encounter_center_y(
    const game_state *game, int crew_index)
{
    return encounter_position_pixel(
        game_crew_encounter_position_y(game, crew_index));
}

float crew_encounter_foot_y(
    const game_state *game, int crew_index)
{
    return encounter_position_pixel(
        game_crew_encounter_position_y(game, crew_index) +
        CHUM_WORLD_ACTOR_FOOT_OFFSET_Y);
}

float enemy_encounter_center_x(
    const game_state *game, int enemy_index)
{
    return encounter_position_pixel(
        game_enemy_encounter_position_x(game, enemy_index));
}

float enemy_encounter_center_y(
    const game_state *game, int enemy_index)
{
    return encounter_position_pixel(
        game_enemy_encounter_position_y(game, enemy_index));
}

float enemy_encounter_foot_y(
    const game_state *game, int enemy_index)
{
    return encounter_position_pixel(
        game_enemy_encounter_position_y(game, enemy_index) +
        CHUM_WORLD_ACTOR_FOOT_OFFSET_Y);
}

float matrix_node_center_x(int column)
{
    return 24.0f + (float)column * 33.0f;
}

float matrix_node_center_y(int row)
{
    return 52.0f + (float)row * 19.0f;
}

void matrix_fill_quad(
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

void standard_attack_recoil_offset(const game_state *game, int actor,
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

physical_actor_state physical_walk_state(
    const game_state *game, bool moving)
{
    if (!game || !moving || game->cinematic_reduced_motion)
        return PHYSICAL_ACTOR_IDLE;
    return ((game->walk_phase / UINT32_C(3)) & UINT32_C(1)) != 0u ?
        PHYSICAL_ACTOR_WALK_B : PHYSICAL_ACTOR_WALK_A;
}

game_player_facing physical_direction_from_delta(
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

const world_palette *palette_for_area(const chum_area *area)
{
    int district = area ? area->district_id : 0;
    if (district < 0 || district >= CHUM_DISTRICT_COUNT) district = 0;
    return &WORLD_PALETTES[district];
}

char visual_world_tile(const chum_area *area, int x, int y)
{
    if (!area || x < 0 || x >= GAME_WORLD_COLUMNS ||
        y < 0 || y >= GAME_WORLD_ROWS)
        return '#';
    return area->world[y][x];
}

bool visual_wall_at(const chum_area *area, int x, int y)
{
    char tile = visual_world_tile(area, x, y);
    return tile == '#' || tile == 'D';
}

uint32_t world_visual_noise(int x, int y, int district)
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

uint32_t text_visual_seed(const char *text)
{
    uint32_t value = UINT32_C(2166136261);
    if (!text) return value;
    while (*text) {
        value ^= (uint32_t)(unsigned char)*text++;
        value *= UINT32_C(16777619);
    }
    return value;
}

int area_actor_identity(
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
