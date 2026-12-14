/*
 * Shell rendering: title, attract overlay, pause, settings, controls,
 * Dossier, credits, confirmations, mode-change wipes, and toasts.
 *
 * Everything is laid out on the same 320x240 logical frame as the game.
 * Text is drawn at screen resolution with a font scale chosen from the
 * view scale so a glyph never exceeds four logical pixels in width.
 */

#include "shell.h"
#include "telemetry.h"
#include "render_internal.h"

#include "kilix_assets.h"

#define TITLE_ART_WIDTH 1280
#define TITLE_ART_HEIGHT 720
#define TITLE_CROP_WIDTH 960
#define EMBLEM_CELL 96

static kilix_asset_cache shell_cache;
static bool shell_cache_ready;
static const kilix_asset_image *title_art;
static const kilix_asset_image *mast_art;
static const kilix_asset_image *wordmark_art;
static const kilix_asset_image *emblem_art;

/* ---- assets ------------------------------------------------------------ */

static const kilix_asset_image *load_shell_art(const kilix_asset_locator *locator,
                                              const kilix_asset_limits *limits,
                                              const char *asset, unsigned width,
                                              unsigned height)
{
    char path[512];
    const kilix_asset_image *image = NULL;
    if (kilix_asset_resolve(locator, asset, path, sizeof path) != KILIX_ASSET_OK ||
        kilix_asset_cache_load_png(&shell_cache, path, limits, &image) != KILIX_ASSET_OK ||
        !image || image->width != width || image->height != height)
        return NULL;
    return image;
}

bool chum_shell_graphics_init(void)
{
    kilix_asset_locator locator;
    kilix_asset_limits limits;
    chum_shell_graphics_shutdown();
    kilix_asset_locator_init(&locator);
    locator.environment_variable = "CHUMRUNNER_ASSET_ROOT";
    locator.source_root = ".";
    kilix_asset_limits_init(&limits);
    limits.max_file_bytes = 8u * 1024u * 1024u;
    limits.max_image_bytes = 8u * 1024u * 1024u;
    limits.max_dimension = 2048u;
    if (!kilix_asset_cache_init(&shell_cache, 4u, 16u * 1024u * 1024u))
        return false;
    shell_cache_ready = true;
    title_art = load_shell_art(&locator, &limits, "assets/graphics/title/title-keyart.png",
                               TITLE_ART_WIDTH, TITLE_ART_HEIGHT);
    emblem_art = load_shell_art(&locator, &limits, "assets/graphics/title/ending-emblems.png",
                                EMBLEM_CELL * 4u, EMBLEM_CELL);
    wordmark_art = load_shell_art(&locator, &limits, "assets/graphics/title/wordmark.png", 192, 32);
    mast_art = load_shell_art(&locator, &limits, "assets/graphics/title/mast.png", 24, 150);
    return title_art != NULL;
}

void chum_shell_graphics_shutdown(void)
{
    mast_art = NULL;
    title_art = NULL;
    wordmark_art = NULL;
    emblem_art = NULL;
    if (shell_cache_ready) kilix_asset_cache_clear(&shell_cache);
    shell_cache_ready = false;
}

bool chum_shell_title_art_ready(void)
{
    return title_art != NULL;
}

/* ---- primitives -------------------------------------------------------- */

bool chum_shell_view(const ki_td_soft_renderer *renderer, ki_td_view *view)
{
    ki_td_fit_spec spec;
    if (!renderer || !view ||
        !ki_td_fit_spec_init(&spec, GAME_LOGICAL_WIDTH, GAME_LOGICAL_HEIGHT,
                             ki_td_soft_width(renderer),
                             ki_td_soft_height(renderer)))
        return false;
    spec.scale_policy = KI_TD_SCALE_PIXEL_ART;
    spec.integer_scale_threshold = 2.0f;
    spec.minimum_scale = 0.5f;
    return ki_td_view_fit(view, &spec);
}

static int font_scale(const ki_td_view *view)
{
    int scale = (int)(view->scale / 2.0f);
    return scale < 1 ? 1 : scale;
}

/*
 * Shell text goes through the locale pipeline like the game's HUD text:
 * stext and its centered/right variants localize their argument. Lines
 * that wrap_lines produced are already localized and use the *_line
 * variants, so a wrapped fragment is never pseudolocalized twice.
 */
static float raw_width(const ki_td_view *view, const char *localized)
{
    return (float)sr_text_width(localized, font_scale(view)) / view->scale;
}

static float text_width(const ki_td_view *view, const char *text)
{
    return raw_width(view, game_l10n_source(text));
}

static void stext_line(ki_td_soft_renderer *renderer, const ki_td_view *view,
                       float x, float y, const char *localized,
                       uint32_t color, float alpha)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    int screen_x;
    int screen_y;
    if (!localized || !*localized) return;
    screen_x = ki_td_screen_x(view, x);
    screen_y = ki_td_screen_y(view, y);
    game_l10n_note_draw(localized, screen_x, screen_y,
                        canvas ? canvas->w : 0, canvas ? canvas->h : 0,
                        font_scale(view));
    sr_text_shadow(canvas, (float)screen_x, (float)screen_y, localized,
                   color, alpha, font_scale(view));
}

static void stext_line_center(ki_td_soft_renderer *renderer,
                              const ki_td_view *view, float cx, float y,
                              const char *localized, uint32_t color,
                              float alpha)
{
    if (!localized) return;
    stext_line(renderer, view, cx - raw_width(view, localized) * 0.5f, y,
               localized, color, alpha);
}

static void stext(ki_td_soft_renderer *renderer, const ki_td_view *view,
                  float x, float y, const char *text, uint32_t color,
                  float alpha)
{
    if (!text || !*text) return;
    stext_line(renderer, view, x, y, game_l10n_source(text), color, alpha);
}

static void stext_center(ki_td_soft_renderer *renderer,
                         const ki_td_view *view, float cx, float y,
                         const char *text, uint32_t color, float alpha)
{
    if (!text || !*text) return;
    stext_line_center(renderer, view, cx, y, game_l10n_source(text), color,
                      alpha);
}

static void stext_right(ki_td_soft_renderer *renderer,
                        const ki_td_view *view, float right, float y,
                        const char *text, uint32_t color, float alpha)
{
    const char *localized;
    if (!text || !*text) return;
    localized = game_l10n_source(text);
    stext_line(renderer, view, right - raw_width(view, localized), y,
               localized, color, alpha);
}

/* Greedy word wrap of the localized `source` into at most `max_lines`
   lines of `columns` chars. Draw the lines with stext_line*. */
static int wrap_lines(const char *source, size_t columns,
                      char lines[][96], int max_lines)
{
    int count = 0;
    const char *cursor;
    if (!source || columns == 0u || columns >= 96u) return 0;
    source = game_l10n_source(source);
    cursor = source;
    while (*cursor && count < max_lines) {
        size_t length = strlen(cursor);
        size_t take = length;
        while (*cursor == ' ') ++cursor;
        length = strlen(cursor);
        take = length;
        if (take > columns) {
            take = columns;
            while (take > 0u && cursor[take] != ' ') --take;
            if (take == 0u) take = columns;
        }
        (void)memcpy(lines[count], cursor, take);
        lines[count][take] = '\0';
        ++count;
        cursor += take;
    }
    return count;
}

static size_t wrap_columns(const ki_td_view *view, float width)
{
    float glyph = (float)(8 * font_scale(view)) / view->scale;
    size_t columns = (size_t)(width / glyph);
    return columns < 8u ? 8u : (columns > 95u ? 95u : columns);
}

static void fill(ki_td_soft_renderer *renderer, const ki_td_view *view,
                 float x, float y, float w, float h, uint32_t rgb,
                 float alpha)
{
    ki_td_soft_fill_rect(renderer, view, x, y, w, h, rgb, alpha);
}

static void frame_rect(ki_td_soft_renderer *renderer,
                       const ki_td_view *view, float x, float y, float w,
                       float h, uint32_t rgb, float alpha)
{
    fill(renderer, view, x, y, w, 1.0f, rgb, alpha);
    fill(renderer, view, x, y + h - 1.0f, w, 1.0f, rgb, alpha);
    fill(renderer, view, x, y, 1.0f, h, rgb, alpha);
    fill(renderer, view, x + w - 1.0f, y, 1.0f, h, rgb, alpha);
}

/* A panel in the house style: dark glass, amber rule, corner ticks. */
static void panel(ki_td_soft_renderer *renderer, const ki_td_view *view,
                  float x, float y, float w, float h, uint32_t edge)
{
    if (draw_panel_art(renderer, view, x, y, (int)w, (int)h)) return;
    fill(renderer, view, x, y, w, h, 0x0a0d12u, 0.94f);
    frame_rect(renderer, view, x, y, w, h, 0x26313cu, 1.0f);
    fill(renderer, view, x, y, w, 2.0f, edge, 1.0f);
    fill(renderer, view, x, y + h - 1.0f, 10.0f, 1.0f, edge, 1.0f);
    fill(renderer, view, x + w - 10.0f, y + h - 1.0f, 10.0f, 1.0f, edge,
         1.0f);
    fill(renderer, view, x + w - 3.0f, y + 4.0f, 2.0f, 2.0f, edge, 0.8f);
}

static void dim(ki_td_soft_renderer *renderer, const ki_td_view *view,
                float alpha)
{
    fill(renderer, view, 0.0f, 0.0f, (float)GAME_LOGICAL_WIDTH,
         (float)GAME_LOGICAL_HEIGHT, 0x03050au, alpha);
}

static uint32_t hash32(uint32_t value)
{
    value ^= value >> 16;
    value *= UINT32_C(0x7feb352d);
    value ^= value >> 15;
    value *= UINT32_C(0x846ca68b);
    value ^= value >> 16;
    return value;
}

static bool motion_reduced(const chum_settings *settings)
{
    return settings && settings->accessibility.reduced_motion;
}

/* ---- title backdrop ------------------------------------------------------ */

static void draw_fallback_sky(ki_td_soft_renderer *renderer,
                              const ki_td_view *view)
{
    int band;
    int tower;
    for (band = 0; band < 24; ++band) {
        uint32_t shade = (uint32_t)(8 + band) |
                         ((uint32_t)(12 + band) << 8) |
                         ((uint32_t)(20 + band * 2) << 16);
        uint32_t rgb = ((shade & 0xffu) << 16) | (shade & 0xff00u) |
                       ((shade >> 16) & 0xffu);
        fill(renderer, view, 0.0f, (float)band * 10.0f, 320.0f, 10.0f,
             rgb, 1.0f);
    }
    for (tower = 0; tower < 26; ++tower) {
        uint32_t noise = hash32((uint32_t)tower * 977u + 13u);
        float w = 8.0f + (float)(noise % 14u);
        float h = 40.0f + (float)((noise >> 8) % 90u);
        float x = (float)tower * 13.0f - 6.0f;
        int light;
        fill(renderer, view, x, 200.0f - h, w, h, 0x0b1320u, 1.0f);
        for (light = 0; light < 6; ++light) {
            uint32_t bits = hash32(noise + (uint32_t)light);
            fill(renderer, view, x + 2.0f + (float)(bits % (uint32_t)w) *
                 0.6f, 200.0f - h + 6.0f + (float)((bits >> 7) %
                 (uint32_t)h) * 0.8f, 1.0f, 1.0f,
                 (bits & 1u) ? 0xffb347u : 0x4fd6ffu, 0.9f);
        }
    }
    fill(renderer, view, 0.0f, 200.0f, 320.0f, 40.0f, 0x060a10u, 1.0f);
}

static void draw_title_backdrop(ki_td_soft_renderer *renderer,
                                const ki_td_view *view,
                                const chum_shell *shell,
                                const chum_settings *settings)
{
    if (title_art) {
        ki_td_rgba8 crop;
        float phase = 0.5f;
        int crop_x;
        if (!motion_reduced(settings))
            phase = 0.5f + 0.5f * sinf((float)shell->ticks * 0.0035f);
        crop_x = 250 + (int)(phase * 60.0f);
        crop = ki_td_rgba8_make(
            title_art->pixels + (size_t)crop_x * 4u, TITLE_CROP_WIDTH,
            TITLE_ART_HEIGHT);
        crop.stride = title_art->stride;
        ki_td_soft_rgba_backdrop(renderer, view, &crop, 1.0f);
        if (mast_art) {
            ki_td_rgba8 mast = ki_td_rgba8_make(mast_art->pixels, 24, 150);
            mast.stride = mast_art->stride;
            ki_td_soft_rgba_resized(renderer, view, 318.0f - phase * 32.0f, 91.0f,
                                    &mast, 24, 150, 1.0f);
        }
    } else {
        draw_fallback_sky(renderer, view);
    }
}

static void draw_rain(ki_td_soft_renderer *renderer, const ki_td_view *view,
                      uint32_t ticks, int count, float alpha)
{
    int index;
    for (index = 0; index < count; ++index) {
        uint32_t seed = hash32((uint32_t)index * 2654435761u);
        float speed = 5.0f + (float)(seed % 5u);
        float length = 5.0f + (float)((seed >> 4) % 6u);
        float x = (float)((seed >> 8) % 340u) - 10.0f;
        float y = fmodf((float)((seed >> 16) % 260u) +
                        (float)ticks * speed, 260.0f) - 20.0f;
        x -= (float)ticks * 0.8f * (speed / 7.0f);
        x = fmodf(x + 3400.0f, 340.0f) - 10.0f;
        ki_td_soft_line(renderer, view, x, y, x - length * 0.25f,
                        y + length, 1.0f, 0x9cc4e4u, alpha);
    }
}

/* Left-side shade so menu text stays readable over the plate. */
static void draw_menu_shade(ki_td_soft_renderer *renderer,
                            const ki_td_view *view)
{
    int band;
    for (band = 0; band < 18; ++band) {
        float alpha = 0.62f * (1.0f - (float)band / 18.0f);
        fill(renderer, view, (float)band * 9.0f, 0.0f, 9.0f, 240.0f,
             0x03050au, alpha);
    }
    fill(renderer, view, 0.0f, 0.0f, 320.0f, 18.0f, 0x03050au, 0.35f);
    fill(renderer, view, 0.0f, 222.0f, 320.0f, 18.0f, 0x03050au, 0.55f);
}

/* ---- logo -------------------------------------------------------------- */

/* 5x7 logo letters, one string per row, so every glyph is checkably
   rectangular. */
#define LOGO_ROWS(a, b, c, d, e, f, g) a b c d e f g
static const char *logo_glyph(char letter)
{
    switch (letter) {
    case 'C': return LOGO_ROWS(".###.", "#...#", "#....", "#....", "#....",
                               "#...#", ".###.");
    case 'H': return LOGO_ROWS("#...#", "#...#", "#...#", "#####", "#...#",
                               "#...#", "#...#");
    case 'U': return LOGO_ROWS("#...#", "#...#", "#...#", "#...#", "#...#",
                               "#...#", ".###.");
    case 'M': return LOGO_ROWS("#...#", "##.##", "#.#.#", "#.#.#", "#...#",
                               "#...#", "#...#");
    case 'R': return LOGO_ROWS("####.", "#...#", "#...#", "####.", "#.#..",
                               "#..#.", "#...#");
    case 'N': return LOGO_ROWS("#...#", "##..#", "#.#.#", "#..##", "#...#",
                               "#...#", "#...#");
    case 'E': return LOGO_ROWS("#####", "#....", "#....", "####.", "#....",
                               "#....", "#####");
    default: return NULL;
    }
}
#undef LOGO_ROWS

static void draw_logo(ki_td_soft_renderer *renderer, const ki_td_view *view,
                      float x, float y, float cell, uint32_t ticks,
                      bool reduced)
{
    if (wordmark_art) {
        ki_td_rgba8 image = ki_td_rgba8_make(wordmark_art->pixels, 192, 32);
        image.stride = wordmark_art->stride;
        ki_td_soft_rgba_resized(renderer, view, x, y - 3.0f, &image, 192, 32, 1.0f);
        return;
    }
    static const char word[] = "CHUMRUNNER";
    const float advance = cell * 6.0f;
    float sweep = reduced ? -1000.0f :
        fmodf((float)ticks * 1.6f, 520.0f) - 120.0f;
    int pass;
    for (pass = 0; pass < 3; ++pass) {
        size_t letter;
        for (letter = 0u; letter < sizeof word - 1u; ++letter) {
            const char *glyph = logo_glyph(word[letter]);
            int row;
            if (!glyph) continue;
            for (row = 0; row < 7; ++row) {
                int column;
                for (column = 0; column < 5; ++column) {
                    float px;
                    float py;
                    uint32_t rgb;
                    float alpha = 1.0f;
                    if (glyph[row * 5 + column] != '#') continue;
                    px = x + (float)letter * advance + (float)column * cell;
                    py = y + (float)row * cell;
                    if (pass == 0) {
                        fill(renderer, view, px + 2.0f, py + 2.0f, cell,
                             cell, 0x000000u, 0.7f);
                        continue;
                    }
                    if (pass == 1) {
                        fill(renderer, view, px - 1.0f, py - 1.0f,
                             cell + 2.0f, cell + 2.0f, 0x2ad4ffu, 0.22f);
                        continue;
                    }
                    rgb = row < 2 ? 0xffd27au : (row < 5 ? 0xf2a53cu :
                                                 0xd9772bu);
                    if (fabsf(px - sweep) < 10.0f) rgb = 0xfff4d6u;
                    fill(renderer, view, px, py, cell, cell - 1.0f, rgb,
                         alpha);
                    fill(renderer, view, px, py + cell - 1.0f, cell, 1.0f,
                         0x8a4a1cu, 1.0f);
                }
            }
        }
    }
    /* Cyan underline with a moving glint. */
    fill(renderer, view, x, y + cell * 7.0f + 4.0f,
         advance * 10.0f - cell, 1.0f, 0x2ad4ffu, 0.85f);
    if (!reduced) {
        float glint = fmodf((float)ticks * 2.2f, advance * 10.0f);
        fill(renderer, view, x + glint, y + cell * 7.0f + 3.0f, 14.0f,
             3.0f, 0xbff4ffu, 0.6f);
    }
}

/* ---- menus ------------------------------------------------------------- */

static void draw_menu_item(ki_td_soft_renderer *renderer,
                           const ki_td_view *view, const chum_shell *shell,
                           int index, bool selected, bool reduced)
{
    chum_shell_rect rect;
    const char *label = chum_shell_menu_label(shell, index);
    bool enabled = chum_shell_menu_enabled(shell, index);
    float text_y;
    if (!chum_shell_item_rect(shell, index, &rect)) return;
    text_y = rect.y + (rect.h - 16.0f * (float)font_scale(view) /
                                    view->scale) * 0.5f;
    if (selected) {
        float pulse = reduced ? 0.0f :
            0.5f + 0.5f * sinf((float)shell->ticks * 0.18f);
        fill(renderer, view, rect.x, rect.y, rect.w, rect.h, 0xf2a53cu,
             0.16f + pulse * 0.06f);
        fill(renderer, view, rect.x, rect.y, 2.0f, rect.h, 0xffd166u, 1.0f);
        fill(renderer, view, rect.x + 2.0f, rect.y + rect.h - 1.0f,
             rect.w - 2.0f, 1.0f, 0xf2a53cu, 0.55f);
        stext(renderer, view, rect.x + 8.0f + pulse, text_y, label,
              0xffd166u, 1.0f);
    } else {
        stext(renderer, view, rect.x + 6.0f, text_y, label,
              enabled ? 0xd8d2c4u : 0x4d5560u, 1.0f);
    }
}

static const char *district_name(const game_state *game)
{
    const chum_area *area;
    if (!game) return "";
    area = game_content_area(game->area_id);
    return area && area->name ? area->name : "";
}

static void draw_title(ki_td_soft_renderer *renderer, const ki_td_view *view,
                       const chum_shell *shell,
                       const chum_settings *settings,
                       const chum_records *records,
                       const game_state *game)
{
    bool reduced = motion_reduced(settings);
    int index;
    char line[128];
    float intro = shell->screen_ticks >= 20u || reduced ? 1.0f :
        (float)shell->screen_ticks / 20.0f;
    draw_title_backdrop(renderer, view, shell, settings);
    if (!reduced) draw_rain(renderer, view, shell->ticks, 70, 0.22f);
    draw_menu_shade(renderer, view);
    draw_logo(renderer, view, 18.0f, 26.0f - (1.0f - intro) * 12.0f, 3.0f,
              shell->ticks, reduced);
    stext(renderer, view, 19.0f, 59.0f,
          "A CREW-DRIVEN CYBERPUNK RPG // TIDELOCK", 0x6fd8ffu, intro);
    stext(renderer, view, 19.0f, 70.0f,
          "TWELVE CONTRACTS. FOUR ENDINGS. NO RESETS.", 0x8b96a3u,
          intro * 0.9f);
    for (index = 0; index < chum_shell_menu_count(shell); ++index)
        draw_menu_item(renderer, view, shell, index,
                       index == shell->title_cursor, reduced);
    if (shell->has_save && game && game->mode != GAME_MODE_NEW_GAME) {
        (void)snprintf(line, sizeof line, "LAST RUN: %s  //  JOB %d/%d",
                       district_name(game),
                       game->mission_stage < CHUM_MISSION_COUNT ?
                           game->mission_stage + 1 : CHUM_MISSION_COUNT,
                       CHUM_MISSION_COUNT);
        stext(renderer, view, 19.0f, 98.0f, line, 0xa9b4bfu, 1.0f);
    } else {
        stext(renderer, view, 19.0f, 98.0f, "NO SAVED RUN  //  START FRESH",
              0x6b7582u, 1.0f);
    }
    if (records && records->campaigns_started > 0u) {
        (void)snprintf(line, sizeof line, "DOSSIER: %d/%d ENDINGS",
                       chum_records_endings_found(records),
                       CHUM_ENDING_COUNT);
        stext(renderer, view, 19.0f, 218.0f, line, 0x6fd8ffu, 0.9f);
    }
    stext(renderer, view, 19.0f, 228.0f,
          "ENTER SELECT   ESC QUIT   F1 CONTROLS", 0x8b96a3u, 0.9f);
    /* The version is an identifier, not prose: it is never localized. */
    stext_line(renderer, view,
               312.0f - raw_width(view, "V" GAME_TELEMETRY_BUILD_VERSION),
               228.0f, "V" GAME_TELEMETRY_BUILD_VERSION, 0x4d5560u, 1.0f);
}

static void draw_pause(ki_td_soft_renderer *renderer, const ki_td_view *view,
                       const chum_shell *shell,
                       const chum_settings *settings,
                       const game_state *game)
{
    int index;
    char line[96];
    bool reduced = motion_reduced(settings);
    dim(renderer, view, 0.62f);
    panel(renderer, view, 88.0f, 24.0f, 144.0f, 196.0f, 0xf2a53cu);
    stext_center(renderer, view, 160.0f, 32.0f, "PAUSED", 0xffd166u, 1.0f);
    if (game) {
        (void)snprintf(line, sizeof line, "%.30s", district_name(game));
        stext_center(renderer, view, 160.0f, 44.0f, line, 0x6fd8ffu, 1.0f);
        (void)snprintf(line, sizeof line, "HOUR %d  //  C%d  //  %s",
                       game->campaign_hour, game->credits,
                       chum_difficulty_name(game->difficulty));
        stext_center(renderer, view, 160.0f, 53.0f, line, 0x8b96a3u, 1.0f);
    }
    for (index = 0; index < chum_shell_menu_count(shell); ++index)
        draw_menu_item(renderer, view, shell, index,
                       index == shell->pause_cursor, reduced);
    stext_center(renderer, view, 160.0f, 204.0f, "ESC RESUME   F1 CONTROLS",
                 0x6b7582u, 1.0f);
}

static void draw_slider(ki_td_soft_renderer *renderer,
                        const ki_td_view *view, float x, float y,
                        int value, bool selected)
{
    int step;
    for (step = 0; step < 10; ++step) {
        bool lit = value >= (step + 1) * 10;
        fill(renderer, view, x + (float)step * 6.0f, y, 5.0f, 6.0f,
             lit ? (selected ? 0xffd166u : 0xf2a53cu) : 0x26313cu,
             lit ? 1.0f : 0.9f);
    }
}

static void draw_settings(ki_td_soft_renderer *renderer,
                          const ki_td_view *view, const chum_shell *shell,
                          const chum_settings *settings)
{
    int index;
    char value[48];
    char lines[3][96];
    int count;
    int line;
    bool reduced = motion_reduced(settings);
    panel(renderer, view, 8.0f, 8.0f, 304.0f, 224.0f, 0xf2a53cu);
    stext(renderer, view, 16.0f, 15.0f, "SETTINGS", 0xffd166u, 1.0f);
    stext_right(renderer, view, 304.0f, 15.0f,
                "SAVED AUTOMATICALLY", 0x6b7582u, 1.0f);
    fill(renderer, view, 14.0f, 31.0f, 292.0f, 1.0f, 0x26313cu, 1.0f);
    for (index = shell->settings_scroll;
         index < chum_shell_menu_count(shell) &&
         index < shell->settings_scroll + CHUM_SHELL_SETTINGS_VISIBLE;
         ++index) {
        chum_shell_rect rect;
        bool selected = index == shell->settings_cursor;
        float text_y;
        int slider;
        if (!chum_shell_item_rect(shell, index, &rect)) continue;
        text_y = rect.y + (rect.h - 16.0f * (float)font_scale(view) /
                                        view->scale) * 0.5f;
        if (selected) {
            float pulse = reduced ? 0.0f :
                0.5f + 0.5f * sinf((float)shell->ticks * 0.18f);
            fill(renderer, view, rect.x, rect.y, rect.w, rect.h, 0xf2a53cu,
                 0.14f + 0.05f * pulse);
            fill(renderer, view, rect.x, rect.y, 2.0f, rect.h, 0xffd166u,
                 1.0f);
        }
        if (index >= CHUM_SETTING_COUNT) {
            stext(renderer, view, rect.x + 8.0f, text_y, "DONE",
                  selected ? 0xffd166u : 0xd8d2c4u, 1.0f);
            continue;
        }
        stext(renderer, view, rect.x + 8.0f, text_y,
              chum_setting_label((chum_setting_id)index),
              selected ? 0xffd166u : 0xd8d2c4u, 1.0f);
        chum_setting_value(settings, (chum_setting_id)index, value,
                           sizeof value);
        slider = chum_setting_slider(settings, (chum_setting_id)index);
        if (slider >= 0) {
            draw_slider(renderer, view, 214.0f, rect.y + 4.0f, slider,
                        selected);
            stext_right(renderer, view, 300.0f, text_y, value,
                        selected ? 0xffd166u : 0xa9b4bfu, 1.0f);
        } else {
            char framed[64];
            (void)snprintf(framed, sizeof framed,
                           selected ? "< %s >" : "%s", value);
            stext_right(renderer, view, 300.0f, text_y, framed,
                        selected ? 0xffd166u : 0x6fd8ffu, 1.0f);
        }
    }
    if (shell->settings_scroll > 0)
        stext_center(renderer, view, 160.0f, 31.0f, "^", 0x6fd8ffu, 1.0f);
    if (shell->settings_scroll + CHUM_SHELL_SETTINGS_VISIBLE <
        chum_shell_menu_count(shell))
        stext_center(renderer, view, 160.0f, 175.0f, "v", 0x6fd8ffu, 1.0f);
    fill(renderer, view, 14.0f, 184.0f, 292.0f, 1.0f, 0x26313cu, 1.0f);
    if (shell->settings_cursor < CHUM_SETTING_COUNT) {
        const char *help =
            shell->settings_cursor == CHUM_SETTING_DIFFICULTY ?
            chum_difficulty_summary(settings->difficulty) :
            chum_setting_help((chum_setting_id)shell->settings_cursor);
        count = wrap_lines(help, wrap_columns(view, 284.0f), lines, 2);
        for (line = 0; line < count; ++line)
            stext_line(renderer, view, 18.0f, 190.0f + (float)line * 10.0f,
                       lines[line], 0xa9b4bfu, 1.0f);
        if (chum_setting_restarts_frame(
                (chum_setting_id)shell->settings_cursor))
            stext(renderer, view, 18.0f, 210.0f,
                  "Applies at once; the frame is re-created.", 0x6b7582u,
                  1.0f);
    }
    stext(renderer, view, 18.0f, 221.0f,
          "W/S ROW  A/D CHANGE  ENTER CYCLE  ESC BACK", 0x6b7582u, 1.0f);
}

static void draw_controls(ki_td_soft_renderer *renderer,
                          const ki_td_view *view, const chum_shell *shell,
                          const chum_settings *settings)
{
    int index;
    int rows;
    bool reduced = motion_reduced(settings);
    panel(renderer, view, 8.0f, 8.0f, 304.0f, 224.0f, 0x2ad4ffu);
    stext(renderer, view, 16.0f, 14.0f, "CONTROLS", 0x6fd8ffu, 1.0f);
    stext_right(renderer, view, 304.0f, 14.0f, "KEYS ARE REBINDABLE",
                0x6b7582u, 1.0f);
    for (index = 0; index < CHUM_SHELL_CONTROLS_PAGES; ++index) {
        chum_shell_rect rect;
        bool selected = index == shell->controls_page;
        if (!chum_shell_item_rect(shell, index, &rect)) continue;
        fill(renderer, view, rect.x, rect.y, rect.w, rect.h,
             selected ? 0x2ad4ffu : 0x141b24u, selected ? 0.22f : 1.0f);
        if (selected)
            fill(renderer, view, rect.x, rect.y + rect.h - 2.0f, rect.w,
                 2.0f, 0x6fd8ffu, 1.0f);
        stext_center(renderer, view, rect.x + rect.w * 0.5f,
                     rect.y + 3.0f, chum_shell_controls_title(index),
                     selected ? 0xe8fbffu : 0x8b96a3u, 1.0f);
    }
    (void)reduced;
    rows = chum_shell_controls_rows(shell->controls_page);
    for (index = 0; index < rows; ++index) {
        const char *keys;
        const char *action;
        float y = 50.0f + (float)index * 14.0f;
        if (!chum_shell_controls_row(shell->controls_page, index, &keys,
                                     &action))
            continue;
        if (index % 2 == 0)
            fill(renderer, view, 14.0f, y - 2.0f, 292.0f, 13.0f, 0x111821u,
                 1.0f);
        stext(renderer, view, 20.0f, y, keys, 0xffd166u, 1.0f);
        stext(renderer, view, 96.0f, y, action, 0xd8d2c4u, 1.0f);
    }
    stext(renderer, view, 18.0f, 221.0f,
          "A/D PAGE   ESC OR ENTER BACK", 0x6b7582u, 1.0f);
}

static void format_duration(uint32_t seconds, char *out, size_t size)
{
    (void)snprintf(out, size, "%luh %02lum",
                   (unsigned long)(seconds / 3600u),
                   (unsigned long)((seconds / 60u) % 60u));
}

static void draw_emblem(ki_td_soft_renderer *renderer,
                        const ki_td_view *view, int ending, float x,
                        float y, float size, bool found, uint32_t ticks,
                        bool reduced)
{
    if (emblem_art) {
        ki_td_rgba8 cell = ki_td_rgba8_make(
            emblem_art->pixels + (size_t)ending * EMBLEM_CELL * 4u,
            EMBLEM_CELL, EMBLEM_CELL);
        cell.stride = emblem_art->stride;
        if (found)
            ki_td_soft_rgba_resized(renderer, view, x, y, &cell,
                                    (int)size, (int)size, 1.0f);
        else
            ki_td_soft_rgba_tinted(renderer, view, x, y, &cell, (int)size,
                                   (int)size, 0x1c2632u, 0.95f);
    } else {
        float cx = x + size * 0.5f;
        float cy = y + size * 0.5f;
        ki_td_soft_fill_circle(renderer, view, cx, cy, size * 0.45f,
                               found ? 0x2b1d10u : 0x111821u, 1.0f);
        ki_td_soft_fill_circle(renderer, view, cx, cy, size * 0.3f,
                               found ? 0xf2a53cu : 0x1c2632u, 1.0f);
    }
    if (found && !reduced) {
        float shine = fmodf((float)ticks * 0.9f + (float)ending * 30.0f,
                            160.0f);
        if (shine < size)
            fill(renderer, view, x + shine, y + 2.0f, 2.0f, size - 4.0f,
                 0xfff4d6u, 0.18f);
    }
}

static void draw_dossier(ki_td_soft_renderer *renderer,
                         const ki_td_view *view, const chum_shell *shell,
                         const chum_settings *settings,
                         const chum_records *records)
{
    chum_records empty;
    char value[48];
    int index;
    bool reduced = motion_reduced(settings);
    struct {
        const char *label;
        char value[32];
    } rows[8];
    if (!records) {
        chum_records_init(&empty);
        records = &empty;
    }
    panel(renderer, view, 8.0f, 8.0f, 304.0f, 224.0f, 0x2ad4ffu);
    stext(renderer, view, 16.0f, 14.0f, "DOSSIER", 0x6fd8ffu, 1.0f);
    stext_right(renderer, view, 304.0f, 14.0f, "LIFETIME RECORDS",
                0x6b7582u, 1.0f);
    rows[0].label = "CAMPAIGNS STARTED";
    (void)snprintf(rows[0].value, sizeof rows[0].value, "%lu",
                   (unsigned long)records->campaigns_started);
    rows[1].label = "CAMPAIGNS FINISHED";
    (void)snprintf(rows[1].value, sizeof rows[1].value, "%lu",
                   (unsigned long)records->campaigns_finished);
    rows[2].label = "CONTRACTS CLOSED";
    (void)snprintf(rows[2].value, sizeof rows[2].value, "%lu",
                   (unsigned long)records->contracts_settled);
    rows[3].label = "DEEPEST JOB";
    (void)snprintf(rows[3].value, sizeof rows[3].value, "%lu/%d",
                   (unsigned long)records->best_contract_stage,
                   CHUM_MISSION_COUNT);
    rows[4].label = "FIGHTS WON";
    (void)snprintf(rows[4].value, sizeof rows[4].value, "%lu",
                   (unsigned long)records->encounters_won);
    rows[5].label = "MATRIX RUNS";
    (void)snprintf(rows[5].value, sizeof rows[5].value, "%lu",
                   (unsigned long)records->matrix_runs);
    rows[6].label = "PEAK CREDITS";
    (void)snprintf(rows[6].value, sizeof rows[6].value, "C%lu",
                   (unsigned long)records->peak_credits);
    rows[7].label = "FASTEST FINALE";
    if (records->fastest_finale_hours > 0u)
        (void)snprintf(rows[7].value, sizeof rows[7].value, "%lu HOURS",
                       (unsigned long)records->fastest_finale_hours);
    else
        (void)snprintf(rows[7].value, sizeof rows[7].value, "--");
    for (index = 0; index < 8; ++index) {
        float x = index < 4 ? 18.0f : 164.0f;
        float y = 34.0f + (float)(index % 4) * 14.0f;
        stext(renderer, view, x, y, rows[index].label, 0x8b96a3u, 1.0f);
        stext_right(renderer, view, x + 138.0f, y, rows[index].value,
                    0xffd166u, 1.0f);
    }
    format_duration(records->play_seconds, value, sizeof value);
    stext(renderer, view, 18.0f, 92.0f, "TIME ON THE STREETS", 0x8b96a3u,
          1.0f);
    stext_right(renderer, view, 156.0f, 92.0f, value, 0xffd166u, 1.0f);
    (void)snprintf(value, sizeof value, "%lu",
                   (unsigned long)records->hardboiled_finishes);
    stext(renderer, view, 164.0f, 92.0f, "HARDBOILED CLEARS", 0x8b96a3u,
          1.0f);
    stext_right(renderer, view, 302.0f, 92.0f, value, 0xff7a9cu, 1.0f);
    fill(renderer, view, 14.0f, 108.0f, 292.0f, 1.0f, 0x26313cu, 1.0f);
    (void)snprintf(value, sizeof value, "ENDINGS  %d/%d",
                   chum_records_endings_found(records), CHUM_ENDING_COUNT);
    stext(renderer, view, 18.0f, 113.0f, value, 0x6fd8ffu, 1.0f);
    for (index = 0; index < CHUM_ENDING_COUNT; ++index) {
        bool found = (records->endings_mask & (UINT32_C(1) << index)) != 0u;
        float x = 18.0f + (float)index * 73.0f;
        fill(renderer, view, x, 126.0f, 68.0f, 80.0f, 0x0f141bu, 1.0f);
        frame_rect(renderer, view, x, 126.0f, 68.0f, 80.0f,
                   found ? 0xf2a53cu : 0x26313cu, 1.0f);
        draw_emblem(renderer, view, index, x + 10.0f, 130.0f, 48.0f, found,
                    shell->ticks, reduced);
        if (found) {
            char lines[2][96];
            int count = wrap_lines(chum_ending_name(index), 12u, lines, 2);
            int line;
            for (line = 0; line < count; ++line)
                stext_line_center(renderer, view, x + 34.0f,
                                  182.0f + (float)line * 9.0f, lines[line],
                                  0xffd166u, 1.0f);
        } else {
            stext_center(renderer, view, x + 34.0f, 186.0f, "UNWRITTEN",
                         0x4d5560u, 1.0f);
        }
    }
    {
        chum_shell_rect rect;
        if (chum_shell_item_rect(shell, 0, &rect)) {
            fill(renderer, view, rect.x, rect.y, rect.w, rect.h, 0x2ad4ffu,
                 0.18f);
            stext_center(renderer, view, rect.x + rect.w * 0.5f,
                         rect.y + 3.0f, "BACK", 0xe8fbffu, 1.0f);
        }
    }
}

static void draw_credits(ki_td_soft_renderer *renderer,
                         const ki_td_view *view, const chum_shell *shell,
                         const chum_settings *settings)
{
    static const char *const lines[] = {
        "CHUMRUNNER",
        "",
        "An original crew-driven cyberpunk RPG for",
        "Kitty-graphics terminals.",
        "",
        "DESIGN, CODE, WRITING",
        "The Chumrunner project",
        "",
        "ENGINE",
        "Kilix game SDK: top-down engine, world,",
        "story, UI, assets, state, and audio kits",
        "",
        "ART AND AUDIO",
        "Original generated and project-drawn assets;",
        "see assets/PROVENANCE.md for every source.",
        "",
        "Every name, place, and face in Tidelock is",
        "invented. Any resemblance is coincidence."
    };
    size_t index;
    float scroll = 0.0f;
    (void)settings;
    draw_title_backdrop(renderer, view, shell, settings);
    dim(renderer, view, 0.7f);
    panel(renderer, view, 40.0f, 12.0f, 240.0f, 216.0f, 0xf2a53cu);
    for (index = 0u; index < sizeof lines / sizeof lines[0]; ++index) {
        uint32_t color = 0xd8d2c4u;
        if (index == 0u) color = 0xffd166u;
        else if (strcmp(lines[index], "DESIGN, CODE, WRITING") == 0 ||
                 strcmp(lines[index], "ENGINE") == 0 ||
                 strcmp(lines[index], "ART AND AUDIO") == 0)
            color = 0x6fd8ffu;
        stext_center(renderer, view, 160.0f,
                     22.0f + (float)index * 10.0f - scroll, lines[index],
                     color, 1.0f);
    }
    {
        chum_shell_rect rect;
        if (chum_shell_item_rect(shell, 0, &rect)) {
            fill(renderer, view, rect.x, rect.y, rect.w, rect.h, 0xf2a53cu,
                 0.2f);
            stext_center(renderer, view, rect.x + rect.w * 0.5f,
                         rect.y + 3.0f, "BACK", 0xffd166u, 1.0f);
        }
    }
}

static void draw_confirm(ki_td_soft_renderer *renderer,
                         const ki_td_view *view, const chum_shell *shell,
                         const chum_settings *settings)
{
    char lines[4][96];
    int count;
    int index;
    bool reduced = motion_reduced(settings);
    dim(renderer, view, 0.55f);
    panel(renderer, view, 70.0f, 82.0f, 180.0f, 84.0f, 0xff477eu);
    count = wrap_lines(chum_shell_confirm_text(shell),
                       wrap_columns(view, 164.0f), lines, 4);
    for (index = 0; index < count; ++index)
        stext_line_center(renderer, view, 160.0f,
                          92.0f + (float)index * 10.0f, lines[index],
                          0xf0e8d8u, 1.0f);
    for (index = 0; index < 2; ++index) {
        chum_shell_rect rect;
        bool selected = index == shell->confirm_cursor;
        if (!chum_shell_item_rect(shell, index, &rect)) continue;
        fill(renderer, view, rect.x, rect.y, rect.w, rect.h,
             selected ? (index == 0 ? 0xff477eu : 0xf2a53cu) : 0x141b24u,
             selected ? 0.3f + (reduced ? 0.0f :
                0.06f * sinf((float)shell->ticks * 0.2f)) : 1.0f);
        frame_rect(renderer, view, rect.x, rect.y, rect.w, rect.h,
                   selected ? 0xffd166u : 0x26313cu, 1.0f);
        stext_center(renderer, view, rect.x + rect.w * 0.5f, rect.y + 4.0f,
                     chum_shell_menu_label(shell, index),
                     selected ? 0xffffffu : 0x8b96a3u, 1.0f);
    }
}

static void draw_attract_overlay(ki_td_soft_renderer *renderer,
                                 const ki_td_view *view,
                                 const chum_shell *shell,
                                 const chum_settings *settings)
{
    bool reduced = motion_reduced(settings);
    bool blink = reduced || (shell->ticks / 20u) % 2u == 0u;
    float fade = shell->attract_ticks < 12u && !reduced ?
        1.0f - (float)shell->attract_ticks / 12.0f : 0.0f;
    float out = shell->attract_ticks + 12u > CHUM_SHELL_ATTRACT_SCENE_TICKS &&
                    !reduced ?
        (float)(shell->attract_ticks + 12u -
                CHUM_SHELL_ATTRACT_SCENE_TICKS) / 12.0f : 0.0f;
    fill(renderer, view, 0.0f, 0.0f, 320.0f, 14.0f, 0x05070au, 1.0f);
    fill(renderer, view, 0.0f, 212.0f, 320.0f, 28.0f, 0x05070au, 1.0f);
    fill(renderer, view, 0.0f, 212.0f, 320.0f, 1.0f, 0xf2a53cu, 0.8f);
    stext(renderer, view, 6.0f, 3.0f, "CHUMRUNNER", 0xf2a53cu, 1.0f);
    if (blink)
        stext_right(renderer, view, 314.0f, 3.0f, "DEMO", 0xff477eu, 1.0f);
    stext_center(renderer, view, 160.0f, 216.0f,
                 chum_shell_attract_caption(shell->attract_scene),
                 0xf0e8d8u, 1.0f);
    if (blink)
        stext_center(renderer, view, 160.0f, 228.0f, "PRESS ANY KEY",
                     0x6fd8ffu, 1.0f);
    if (fade + out > 0.0f) dim(renderer, view, fade + out > 1.0f ? 1.0f :
                                                fade + out);
}

static void draw_wipe(ki_td_soft_renderer *renderer, const ki_td_view *view,
                      const chum_shell *shell)
{
    float progress = (float)shell->wipe_ticks /
                     (float)CHUM_SHELL_WIPE_TICKS;
    int band;
    for (band = 0; band < 8; ++band) {
        float local = progress * 1.35f - (float)band * 0.045f;
        float height;
        if (local <= 0.0f) continue;
        if (local > 1.0f) local = 1.0f;
        height = 30.0f * local;
        fill(renderer, view, 0.0f, (float)band * 30.0f, 320.0f, height,
             0x05070au, 1.0f);
        fill(renderer, view, 0.0f, (float)band * 30.0f + height, 320.0f,
             1.0f, 0x2ad4ffu, 0.6f * local);
    }
}

static void draw_toast(ki_td_soft_renderer *renderer, const ki_td_view *view,
                       const chum_shell *shell, const chum_settings *settings)
{
    float width;
    float y = 6.0f;
    float alpha = 1.0f;
    if (shell->toast_ticks == 0u || !shell->toast[0]) return;
    if (!motion_reduced(settings)) {
        uint32_t age = CHUM_SHELL_TOAST_TICKS - shell->toast_ticks;
        if (age < 6u) y = -10.0f + (float)age * 16.0f / 6.0f;
    }
    if (shell->toast_ticks < 10u) alpha = (float)shell->toast_ticks / 10.0f;
    width = text_width(view, shell->toast) + 16.0f;
    fill(renderer, view, 160.0f - width * 0.5f, y, width, 13.0f, 0x0a0d12u,
         0.92f * alpha);
    fill(renderer, view, 160.0f - width * 0.5f, y + 12.0f, width, 1.0f,
         0x2ad4ffu, alpha);
    stext_center(renderer, view, 160.0f, y + 2.0f, shell->toast, 0xe8fbffu,
                 alpha);
}

bool chum_shell_render(ki_td_soft_renderer *renderer,
                       const chum_shell *shell,
                       const chum_settings *settings,
                       const chum_records *records,
                       const game_state *game)
{
    ki_td_view view;
    if (!renderer || !shell || !settings) return false;
    if (!chum_shell_view(renderer, &view)) return false;
    switch (shell->screen) {
    case CHUM_SHELL_NONE:
        if (shell->wipe_ticks > 0u) draw_wipe(renderer, &view, shell);
        break;
    case CHUM_SHELL_TITLE:
        ki_td_soft_clear(renderer, GAME_PROFILE.background);
        draw_title(renderer, &view, shell, settings, records, game);
        break;
    case CHUM_SHELL_ATTRACT:
        if (shell->demo) {
            if (!game_render(renderer, shell->demo)) return false;
        } else {
            ki_td_soft_clear(renderer, GAME_PROFILE.background);
        }
        draw_attract_overlay(renderer, &view, shell, settings);
        break;
    case CHUM_SHELL_PAUSE:
        draw_pause(renderer, &view, shell, settings, game);
        break;
    case CHUM_SHELL_SETTINGS:
    case CHUM_SHELL_CONTROLS:
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CONFIRM:
        if (!shell->campaign_live) {
            ki_td_soft_clear(renderer, GAME_PROFILE.background);
            draw_title_backdrop(renderer, &view, shell, settings);
            dim(renderer, &view, 0.55f);
        } else {
            dim(renderer, &view, 0.6f);
        }
        if (shell->screen == CHUM_SHELL_SETTINGS)
            draw_settings(renderer, &view, shell, settings);
        else if (shell->screen == CHUM_SHELL_CONTROLS)
            draw_controls(renderer, &view, shell, settings);
        else if (shell->screen == CHUM_SHELL_DOSSIER)
            draw_dossier(renderer, &view, shell, settings, records);
        else
            draw_confirm(renderer, &view, shell, settings);
        break;
    case CHUM_SHELL_CREDITS:
        ki_td_soft_clear(renderer, GAME_PROFILE.background);
        draw_credits(renderer, &view, shell, settings);
        break;
    case CHUM_SHELL_SCREEN_COUNT:
    default:
        break;
    }
    draw_toast(renderer, &view, shell, settings);
    mask_outside_logical_frame(renderer, &view);
    return ki_td_soft_pack_rgba(renderer) != NULL;
}
