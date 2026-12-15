/*
 * Dialogue, cinematics, interludes, journal, and new-game screens.
 */

#include "render_internal.h"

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

void draw_dialogue(ki_td_soft_renderer *renderer,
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
                       (available ? GAME_PROFILE.text : GAME_PROFILE.muted_text),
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
            text_complete ? GAME_PROFILE.text : GAME_PROFILE.muted_text, 1);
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

void draw_cinematic(ki_td_soft_renderer *renderer,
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

void draw_interlude(ki_td_soft_renderer *renderer,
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

void draw_journal(ki_td_soft_renderer *renderer,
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

void draw_new_game(ki_td_soft_renderer *renderer,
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
                    "1/2/3 RUN ROUTE  ENTER BEST  ESC BACK",
                    GAME_PROFILE.accent, 1);
        }
    }
    (void)snprintf(line, sizeof line, "%.70s", game->message);
    text_at(canvas, view, 22.0f, 219.0f, line, GAME_PROFILE.muted_text, 1);
}

void format_character_preview_deltas(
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
