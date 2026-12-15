/*
 * Workstation screens: character sheet, equipment preview, inventory,
 * vendor, safehouse callback, services, and pocket terminal.
 */

#include "render_internal.h"

typedef enum workstation_emblem {
    WORKSTATION_EMBLEM_LOADOUT = 0,
    WORKSTATION_EMBLEM_VENDOR = 1,
    WORKSTATION_EMBLEM_SERVICE = 2,
    WORKSTATION_EMBLEM_TERMINAL = 3
} workstation_emblem;

static void draw_workstation_shell(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const char *title, const char *status, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    int y;
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 240.0f,
        UINT32_C(0x070b0f), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 24.0f,
        UINT32_C(0x182128), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 23.0f, 320.0f, 2.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 25.0f, 76.0f, 133.0f,
        UINT32_C(0x0c151b), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 74.0f, 25.0f, 2.0f, 133.0f,
        accent, 0.88f);
    ki_td_soft_fill_rect(
        renderer, view, 76.0f, 25.0f, 244.0f, 133.0f,
        UINT32_C(0x091116), 1.0f);
    for (y = 38; y < 158; y += 16)
        ki_td_soft_fill_rect(
            renderer, view, 78.0f, (float)y, 240.0f, 1.0f,
            UINT32_C(0x142229), 0.42f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 158.0f, 320.0f, 60.0f,
        UINT32_C(0x101920), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 158.0f, 320.0f, 2.0f,
        accent, 0.9f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 218.0f, 320.0f, 22.0f,
        UINT32_C(0x182128), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 218.0f, 320.0f, 1.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 4.0f, 4.0f, 2.0f, 2.0f,
        accent, 0.72f);
    ki_td_soft_fill_rect(
        renderer, view, 314.0f, 4.0f, 2.0f, 2.0f,
        accent, 0.72f);
    text_at(canvas, view, 9.0f, 7.0f, title, accent, 1);
    text_at(canvas, view, 188.0f, 7.0f, status,
            GAME_PROFILE.text, 1);
}

static void draw_workstation_footer(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const char *primary, const char *secondary, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    (void)accent;
    text_at(canvas, view, 7.0f, 220.0f, primary,
            GAME_PROFILE.text, 1);
    if (secondary && secondary[0] != '\0')
        text_at(canvas, view, 7.0f, 229.0f, secondary,
                GAME_PROFILE.muted_text, 1);
}

void draw_workstation_wrapped(
    sr_canvas *canvas, const ki_td_view *view,
    float x, float y, const char *source,
    size_t maximum_characters, int maximum_lines,
    float line_step, uint32_t color)
{
    const char *text = game_l10n_source(source);
    int line_index;
    if (!canvas || !view || !text || maximum_characters == 0u ||
        maximum_characters > 60u || maximum_lines <= 0)
        return;
    for (line_index = 0;
         line_index < maximum_lines && text[0] != '\0';
         ++line_index) {
        char line[64];
        size_t future_capacity;
        size_t minimum_take;
        size_t remaining;
        size_t take;
        while (*text == ' ') text++;
        remaining = strlen(text);
        future_capacity = maximum_characters *
            (size_t)(maximum_lines - line_index - 1);
        minimum_take = maximum_lines >= 3 &&
            remaining > future_capacity ?
            remaining - future_capacity : 0u;
        take = remaining < maximum_characters ?
            remaining : maximum_characters;
        if (take < remaining) {
            size_t split = take;
            while (split > 0u && text[split] != ' ') split--;
            if (split > maximum_characters / 2u &&
                split + 1u >= minimum_take)
                take = split;
        }
        if (line_index + 1 == maximum_lines && take < remaining &&
            take >= 3u) {
            (void)memcpy(line, text, take - 3u);
            line[take - 3u] = '.';
            line[take - 2u] = '.';
            line[take - 1u] = '.';
            line[take] = '\0';
        } else {
            (void)memcpy(line, text, take);
            line[take] = '\0';
        }
        localized_text_at(
            canvas, view, x, y + (float)line_index * line_step,
            line, color, 1);
        text += take;
    }
}

static void draw_workstation_tab(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float y, const char *label, bool selected, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_soft_fill_rect(
        renderer, view, 6.0f, y, 62.0f, 12.0f,
        selected ? UINT32_C(0x24343a) : UINT32_C(0x0f1a20),
        1.0f);
    if (selected)
        ki_td_soft_fill_rect(
            renderer, view, 6.0f, y, 3.0f, 12.0f,
            accent, 1.0f);
    text_at(canvas, view, 12.0f, y + 2.0f, label,
            selected ? accent : GAME_PROFILE.text, 1);
}

static void draw_workstation_compact_tab(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float y, const char *label, bool selected, uint32_t accent)
{
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_soft_fill_rect(
        renderer, view, 6.0f, y, 62.0f, 9.0f,
        selected ? UINT32_C(0x24343a) : UINT32_C(0x0f1a20),
        1.0f);
    if (selected)
        ki_td_soft_fill_rect(
            renderer, view, 6.0f, y, 3.0f, 9.0f,
            accent, 1.0f);
    text_at(canvas, view, 12.0f, y + 1.0f, label,
            selected ? accent : GAME_PROFILE.text, 1);
}

static void draw_workstation_row(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float y, bool selected, bool available, uint32_t accent)
{
    ki_td_soft_fill_rect(
        renderer, view, 80.0f, y - 2.0f, 234.0f, 12.0f,
        selected ? UINT32_C(0x203039) : UINT32_C(0x0b1419),
        selected ? 1.0f : 0.76f);
    if (selected) {
        ki_td_soft_fill_rect(
            renderer, view, 80.0f, y - 2.0f, 3.0f, 12.0f,
            available ? accent : GAME_PROFILE.hazard, 1.0f);
        ki_td_soft_line(
            renderer, view, 310.0f, y,
            310.0f, y + 6.0f, 1.0f,
            available ? accent : GAME_PROFILE.hazard, 1.0f);
    }
}

static void draw_workstation_half_row(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    float x, float y, bool selected, uint32_t accent)
{
    ki_td_soft_fill_rect(
        renderer, view, x, y - 2.0f, 116.0f, 12.0f,
        selected ? UINT32_C(0x203039) : UINT32_C(0x0b1419),
        selected ? 1.0f : 0.76f);
    if (selected) {
        ki_td_soft_fill_rect(
            renderer, view, x, y - 2.0f, 3.0f, 12.0f,
            accent, 1.0f);
        ki_td_soft_line(
            renderer, view, x + 112.0f, y,
            x + 112.0f, y + 6.0f, 1.0f,
            accent, 1.0f);
    }
}

static void draw_workstation_portrait(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, int crew_index, uint32_t accent)
{
    ki_td_rgba8 portrait;
    int runner_id = crew_runner_identity(game, crew_index);
    ki_td_soft_fill_rect(
        renderer, view, 8.0f, 30.0f, 60.0f, 58.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 10.0f, 32.0f, 56.0f, 54.0f,
        UINT32_C(0x091116), 1.0f);
    if (portrait_cell(runner_id, 0, &portrait)) {
        ki_td_soft_rgba_resized(
            renderer, view, 11.0f, 33.0f,
            &portrait, 54, 52, 1.0f);
        return;
    }
    ki_td_soft_fill_circle(
        renderer, view, 38.0f, 48.0f, 11.0f,
        GAME_PROFILE.wall, 1.0f);
    ki_td_soft_fill_ellipse(
        renderer, view, 38.0f, 75.0f, 22.0f, 15.0f,
        GAME_PROFILE.ground, 1.0f);
}

static void draw_workstation_emblem(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    workstation_emblem emblem, uint32_t accent)
{
    int index;
    ki_td_soft_fill_rect(
        renderer, view, 9.0f, 31.0f, 58.0f, 47.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 11.0f, 33.0f, 54.0f, 43.0f,
        UINT32_C(0x091116), 1.0f);
    if (emblem == WORKSTATION_EMBLEM_LOADOUT) {
        ki_td_soft_fill_rect(
            renderer, view, 20.0f, 45.0f, 36.0f, 23.0f,
            UINT32_C(0x34434a), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 30.0f, 40.0f, 16.0f, 6.0f,
            UINT32_C(0x34434a), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 35.0f, 53.0f, 6.0f, 7.0f,
            accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 22.0f, 48.0f, 32.0f, 2.0f,
            GAME_PROFILE.wall, 1.0f);
    } else if (emblem == WORKSTATION_EMBLEM_VENDOR) {
        for (index = 0; index < 5; ++index)
            ki_td_soft_fill_rect(
                renderer, view, 17.0f + (float)index * 9.0f, 40.0f,
                8.0f, 10.0f,
                (index & 1) == 0 ? accent : UINT32_C(0x773e2e),
                1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 19.0f, 51.0f, 38.0f, 17.0f,
            UINT32_C(0x3a302a), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 15.0f, 67.0f, 46.0f, 3.0f,
            accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 25.0f, 55.0f, 7.0f, 7.0f,
            GAME_PROFILE.text, 0.8f);
    } else if (emblem == WORKSTATION_EMBLEM_SERVICE) {
        ki_td_soft_line(
            renderer, view, 17.0f, 53.0f,
            38.0f, 38.0f, 4.0f, accent, 1.0f);
        ki_td_soft_line(
            renderer, view, 38.0f, 38.0f,
            59.0f, 53.0f, 4.0f, accent, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 20.0f, 51.0f, 36.0f, 19.0f,
            UINT32_C(0x314047), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 35.0f, 54.0f, 6.0f, 14.0f,
            GAME_PROFILE.player, 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 31.0f, 58.0f, 14.0f, 6.0f,
            GAME_PROFILE.player, 1.0f);
    } else {
        ki_td_soft_fill_rect(
            renderer, view, 17.0f, 38.0f, 42.0f, 29.0f,
            UINT32_C(0x334650), 1.0f);
        ki_td_soft_fill_rect(
            renderer, view, 20.0f, 41.0f, 36.0f, 21.0f,
            UINT32_C(0x071116), 1.0f);
        for (index = 0; index < 3; ++index)
            ki_td_soft_fill_rect(
                renderer, view, 23.0f,
                45.0f + (float)index * 5.0f,
                22.0f + (float)index * 3.0f, 1.0f,
                accent, 0.78f);
        ki_td_soft_fill_rect(
            renderer, view, 29.0f, 69.0f, 18.0f, 3.0f,
            accent, 1.0f);
    }
}

static void draw_workstation_object_badge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int art_index, uint32_t accent)
{
    ki_td_rgba8 image;
    if (!object_art_cell(art_index, &image)) return;
    ki_td_soft_fill_rect(
        renderer, view, 11.0f, 33.0f, 54.0f, 43.0f,
        UINT32_C(0x091116), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 13.0f, 35.0f, 50.0f, 2.0f,
        accent, 0.72f);
    ki_td_soft_rgba_resized(
        renderer, view, 23.0f, 38.0f, &image, 32, 32, 1.0f);
}

static void draw_workstation_runner_badge(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    int runner_id, uint32_t accent)
{
    ki_td_rgba8 portrait;
    if (!portrait_cell(runner_id, 0, &portrait)) return;
    ki_td_soft_fill_rect(
        renderer, view, 11.0f, 33.0f, 54.0f, 43.0f,
        UINT32_C(0x091116), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 13.0f, 35.0f, 50.0f, 2.0f,
        accent, 0.72f);
    ki_td_soft_rgba_resized(
        renderer, view, 17.0f, 35.0f, &portrait, 42, 42, 1.0f);
}

void draw_character_sheet(ki_td_soft_renderer *renderer,
                                 const ki_td_view *view,
                                 const game_state *game)
{
    const chum_crew_member *member = &game->crew[game->character_crew];
    const chum_starter_archetype *archetype =
        game_content_starter_archetype(game->starter_archetype);
    chum_derived_stats derived;
    chum_character_section section =
        (chum_character_section)game->character_section;
    const uint32_t accent = UINT32_C(0xd2a451);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char line[160];
    char status[64];
    int index;
    if (!game_derive_stats(member, &derived)) return;
    (void)snprintf(
        status, sizeof status, "%.10s // %.8s",
        game_crew_member_name(game, game->character_crew),
        game_runner_state_name(member->runner_state));
    draw_workstation_shell(
        renderer, view, "RUNNER RECORD", status, accent);
    draw_workstation_portrait(
        renderer, view, game, game->character_crew, accent);
    text_at(
        canvas, view, 8.0f, 92.0f,
        game_crew_member_name(game, game->character_crew),
        accent, 1);
    text_at(
        canvas, view, 8.0f, 103.0f,
        game->character_crew == 0 && archetype ?
        archetype->name :
        game_crew_member_specialty(game, game->character_crew),
        GAME_PROFILE.text, 1);
    draw_workstation_tab(
        renderer, view, 114.0f, "ATTR",
        section == CHUM_CHARACTER_ATTRIBUTES, accent);
    draw_workstation_tab(
        renderer, view, 129.0f, "SKILLS",
        section == CHUM_CHARACTER_SKILLS, accent);
    draw_workstation_tab(
        renderer, view, 144.0f, "DERIVED",
        section == CHUM_CHARACTER_DERIVED, accent);
    (void)snprintf(line, sizeof line,
                   "ADV %d  HP %d/%d  STUN %d/%d  EDGE %d/%d",
                   member->advancement, member->hp, member->max_hp,
                   member->stun, member->max_stun,
                   member->edge, member->max_edge);
    text_at(canvas, view, 84.0f, 31.0f, line,
            GAME_PROFILE.player, 1);
    text_at(
        canvas, view, 84.0f, 44.0f,
        section == CHUM_CHARACTER_ATTRIBUTES ?
        "> ATTRIBUTES" : "ATTRIBUTES",
        section == CHUM_CHARACTER_ATTRIBUTES ?
        accent : GAME_PROFILE.text, 1);
    text_at(
        canvas, view, 165.0f, 44.0f,
        section == CHUM_CHARACTER_SKILLS ? "> SKILLS" : "SKILLS",
        section == CHUM_CHARACTER_SKILLS ?
        accent : GAME_PROFILE.text, 1);
    text_at(
        canvas, view, 231.0f, 44.0f,
        section == CHUM_CHARACTER_DERIVED ? "> DERIVED" : "DERIVED",
        section == CHUM_CHARACTER_DERIVED ?
        accent : GAME_PROFILE.text, 1);

    if (section == CHUM_CHARACTER_ATTRIBUTES ||
        section == CHUM_CHARACTER_SKILLS) {
        chum_character_upgrade_preview preview;
        int count = section == CHUM_CHARACTER_ATTRIBUTES ?
                    CHUM_ATTRIBUTE_COUNT : CHUM_SKILL_COUNT;
        for (index = 0; index < count; ++index) {
            int cost = section == CHUM_CHARACTER_ATTRIBUTES ?
                       game_attribute_upgrade_cost(
                           member, (chum_attribute)index) :
                       game_skill_upgrade_cost(
                           member, (chum_skill)index);
            const char *name =
                section == CHUM_CHARACTER_ATTRIBUTES ?
                game_attribute_name((chum_attribute)index) :
                game_skill_name((chum_skill)index);
            int rank = section == CHUM_CHARACTER_ATTRIBUTES ?
                       member->attributes[index] :
                       member->skills[index];
            if (cost < 0)
                (void)snprintf(
                    line, sizeof line, "%c %-14s RANK %d  LOCKED",
                    game->character_cursor == index ? '>' : ' ',
                    name, rank);
            else
                (void)snprintf(
                    line, sizeof line,
                    "%c %-14s RANK %d>%d  COST %d",
                    game->character_cursor == index ? '>' : ' ',
                    name, rank, rank + 1, cost);
            draw_workstation_row(
                renderer, view, 59.0f + (float)index * 15.0f,
                game->character_cursor == index, cost >= 0, accent);
            text_at(
                canvas, view, 85.0f,
                59.0f + (float)index * 15.0f, line,
                game->character_cursor == index ?
                accent : GAME_PROFILE.text, 1);
        }
        if (!game_character_upgrade_preview(
                member, section, game->character_cursor, &preview))
            return;
        if (preview.available)
            (void)snprintf(
                line, sizeof line,
                "PREVIEW %d>%d  COST %d  %s",
                preview.current_rank, preview.next_rank,
                preview.cost,
                preview.affordable ? "READY" : "INSUFFICIENT ADV");
        else
            (void)snprintf(
                line, sizeof line,
                "PREVIEW RANK %d  LOCKED BY CAP OR PREREQUISITE",
                preview.current_rank);
        text_at(canvas, view, 9.0f, 166.0f, line,
                preview.available ?
                GAME_PROFILE.player : GAME_PROFILE.muted_text, 1);
        format_character_preview_deltas(
            &preview, line, sizeof line);
        text_at(canvas, view, 9.0f, 181.0f, line,
                GAME_PROFILE.player, 1);
    } else {
        chum_derived_stat selected =
            (chum_derived_stat)game->character_cursor;
        for (index = 0; index < CHUM_DERIVED_STAT_COUNT; ++index) {
            chum_derived_stat stat = (chum_derived_stat)index;
            int column = index / 5;
            int row = index % 5;
            float row_y = 60.0f + (float)row * 17.0f;
            (void)snprintf(
                line, sizeof line, "%c %-13s %3d",
                game->character_cursor == index ? '>' : ' ',
                game_derived_stat_name(stat),
                game_derived_stat_value(&derived, stat));
            draw_workstation_half_row(
                renderer, view,
                column == 0 ? 80.0f : 198.0f,
                row_y, game->character_cursor == index, accent);
            text_at(
                canvas, view, column == 0 ? 84.0f : 202.0f,
                row_y, line,
                game->character_cursor == index ?
                accent : GAME_PROFILE.text, 1);
        }
        (void)snprintf(
            line, sizeof line, "FORMULA %s",
            game_derived_stat_formula(selected));
        text_at(canvas, view, 9.0f, 166.0f, line,
                GAME_PROFILE.player, 1);
        (void)snprintf(
            line, sizeof line, "USE %s",
            game_derived_stat_purpose(selected));
        text_at(canvas, view, 9.0f, 183.0f, line,
                GAME_PROFILE.player, 1);
    }
    if (controller_prompts(game)) {
        (void)snprintf(
            line, sizeof line,
            "D-PAD SELECT A %s B CLOSE X NEXT PAGE",
            section == CHUM_CHARACTER_DERIVED ? "EXPLAIN" : "BUY");
    } else {
        (void)snprintf(
            line, sizeof line,
            "A/D RUNNER W/S SELECT X PAGE ENTER %s ESC CLOSE",
            section == CHUM_CHARACTER_DERIVED ? "EXPLAIN" : "BUY");
    }
    draw_workstation_wrapped(
        canvas, view, 9.0f, 204.0f, game->message,
        50u, 1, 11.0f, GAME_PROFILE.muted_text);
    draw_workstation_footer(
        renderer, view, line, "", accent);
}

static const char *economy_owner_name(const game_state *game, int owner)
{
    return owner < 0 ?
        "GROUP STASH" : game_crew_member_name(game, owner);
}

static const char *inventory_section_name(chum_inventory_section section)
{
    if (section == CHUM_INVENTORY_ITEMS) return "ITEMS";
    if (section == CHUM_INVENTORY_AMMO) return "AMMO";
    return "EQUIPMENT";
}

static int economy_art_index(
    chum_inventory_section section, int catalog_index)
{
    if (section == CHUM_INVENTORY_ITEMS)
        return item_art_index(catalog_index);
    if (section == CHUM_INVENTORY_EQUIPMENT)
        return equipment_art_index(catalog_index);
    return -1;
}

static const char *cyberware_effect_name(chum_cyberware_effect effect)
{
    static const char *const names[] = {
        "NONE", "REFLEX", "MATRIX", "CONTROL",
        "ARMOR", "RESILIENCE", "SENSOR"
    };
    return effect >= CHUM_CYBERWARE_NONE &&
           effect <= CHUM_CYBERWARE_SENSOR ?
           names[(int)effect] : "?";
}

static bool render_equipped(const chum_crew_member *member, int equipment_id)
{
    const chum_equipment *equipment =
        game_content_equipment(equipment_id);
    if (!member || !equipment) return false;
    if (equipment->slot == CHUM_SLOT_WEAPON)
        return member->weapon_id == equipment_id;
    if (equipment->slot == CHUM_SLOT_ARMOR)
        return member->armor_id == equipment_id;
    return (member->installed_cyberware_mask &
            (UINT32_C(1) << (unsigned int)equipment_id)) != 0u;
}

static const char *equipment_slot_name(chum_equipment_slot slot)
{
    static const char *const names[] = {
        "WEAPON", "ARMOR", "CYBER"
    };
    return slot >= CHUM_SLOT_WEAPON && slot <= CHUM_SLOT_CYBERWARE ?
           names[(int)slot] : "?";
}

static void append_equipment_stat_change(
    char *line, size_t line_size, const char *label,
    int before, int after)
{
    size_t used;
    if (!line || line_size == 0u || !label) return;
    used = strlen(line);
    if (used >= line_size - 1u) return;
    (void)snprintf(
        line + used, line_size - used,
        "%s%s %d>%d", used ? " " : "", label, before, after);
}

static void equipment_derived_change_line(
    const chum_equipment_preview *preview,
    char *line, size_t line_size)
{
    int stat;
    if (!preview || !line || line_size == 0u) return;
    line[0] = '\0';
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat) {
        chum_derived_stat derived = (chum_derived_stat)stat;
        if (derived == CHUM_DERIVED_MAGIC ||
            (preview->derived_changed_mask &
             (UINT32_C(1) << (unsigned int)stat)) == 0u)
            continue;
        append_equipment_stat_change(
            line, line_size,
            game_derived_stat_abbreviation(derived),
            game_derived_stat_value(
                &preview->derived_before, derived),
            game_derived_stat_value(
                &preview->derived_after, derived));
    }
    if (preview->armor_before != preview->armor_after)
        append_equipment_stat_change(
            line, line_size, "ARM",
            preview->armor_before, preview->armor_after);
    if (line[0] == '\0')
        (void)snprintf(
            line, line_size, "NO LIVE STAT CHANGE");
}

static void draw_equipment_preview(
    sr_canvas *canvas, const ki_td_view *view,
    const game_state *game, int owner, int equipment_id,
    float y)
{
    chum_equipment_preview preview;
    const chum_equipment *equipment =
        game_content_equipment(equipment_id);
    const chum_equipment *current;
    const char *ownership;
    char line[176];
    if (!canvas || !view || !game || !equipment ||
        !game_equipment_preview(
            game, owner, equipment_id, &preview))
        return;
    current = game_content_equipment(
        preview.current_equipment_id);
    ownership = preview.installed ? "INSTALLED" :
        (preview.equipped ? "EQUIPPED" :
         (preview.owned ? "OWNED" : "NEW"));
    if (equipment->slot == CHUM_SLOT_CYBERWARE)
        (void)snprintf(
            line, sizeof line,
            "CYBER %.16s C%d %s %s // LOAD %d>%d/%d %s",
            equipment->name, preview.price,
            preview.affordable ? "AFFORD" : "SHORT",
            ownership, preview.carry_before, preview.load_after,
            preview.carry_capacity,
            preview.carry_fits ? "FIT" : "FULL");
    else
        (void)snprintf(
            line, sizeof line,
            "%s %.12s>%.12s C%d %s // %s",
            equipment_slot_name(equipment->slot),
            current ? current->name : "NONE",
            equipment->name, preview.price,
            preview.affordable ? "AFFORD" : "SHORT",
            ownership);
    text_at(canvas, view, 18.0f, y, line, GAME_PROFILE.player, 1);

    if (equipment->slot == CHUM_SLOT_WEAPON) {
        (void)snprintf(
            line, sizeof line,
            "%s // PWR %d>%d RNG %d>%d OPT %d>%d AP %d>%d",
            game_weapon_role_name(equipment->weapon_role),
            preview.current_power, preview.candidate_power,
            preview.current_range, preview.candidate_range,
            preview.current_optimal_range,
            preview.candidate_optimal_range,
            preview.current_action_cost,
            preview.candidate_action_cost);
    } else if (equipment->slot == CHUM_SLOT_ARMOR) {
        (void)snprintf(
            line, sizeof line,
            "ARM %d>%d (%+d) // CARRY %+d>%+d // STEALTH %+d>%+d",
            preview.armor_before, preview.armor_after,
            preview.armor_after - preview.armor_before,
            preview.current_carry_bonus,
            preview.candidate_carry_bonus,
            preview.current_stealth_modifier,
            preview.candidate_stealth_modifier);
    } else {
        (void)snprintf(
            line, sizeof line,
            "%s +%d // CAP %d>%d/%d %s // MAGIC %d>%d",
            cyberware_effect_name(equipment->cyberware_effect),
            equipment->power,
            preview.capacity_before, preview.capacity_after,
            preview.capacity_limit,
            preview.capacity_fits ? "FIT" : "FULL",
            preview.magic_before, preview.magic_after);
    }
    text_at(canvas, view, 18.0f, y + 12.0f, line,
            GAME_PROFILE.text, 1);

    if (equipment->slot == CHUM_SLOT_WEAPON)
        (void)snprintf(
            line, sizeof line,
            "ACC %+d>%+d MAG %d>%d N %d>%d // LOAD %d>%d/%d %s",
            preview.current_accuracy, preview.candidate_accuracy,
            preview.current_magazine, preview.candidate_magazine,
            preview.current_noise, preview.candidate_noise,
            preview.carry_before, preview.load_after,
            preview.carry_capacity,
            preview.compatible ? "READY" : "BLOCKED");
    else if (equipment->slot == CHUM_SLOT_ARMOR)
        (void)snprintf(
            line, sizeof line,
            "LOAD %d>%d // CAP %d>%d %s // %s",
            preview.carry_before, preview.load_after,
            preview.carry_capacity, preview.carry_capacity_after,
            preview.compatible ? "READY" : "BLOCKED",
            preview.equipped ? "CURRENT SLOT" : "FIELD EQUIP");
    else
        equipment_derived_change_line(
            &preview, line, sizeof line);
    text_at(canvas, view, 18.0f, y + 24.0f, line,
            GAME_PROFILE.muted_text, 1);
}

void draw_inventory(ki_td_soft_renderer *renderer,
                           const ki_td_view *view,
                           const game_state *game)
{
    const uint32_t accent = UINT32_C(0x4fc1bd);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const int owner = game->economy_owner;
    char line[160];
    char status[64];
    char controls[96];
    char secondary[96];
    int index;
    int count = game->economy_section == CHUM_INVENTORY_ITEMS ?
        CHUM_ITEM_COUNT :
        (game->economy_section == CHUM_INVENTORY_AMMO ?
         CHUM_AMMO_COUNT : CHUM_EQUIPMENT_COUNT);
    int visible = count < 8 ? count : 8;
    int first_visible =
        game->economy_cursor < visible ?
        0 : game->economy_cursor - visible + 1;
    (void)snprintf(
        status, sizeof status, "%.12s // %d/%d",
        economy_owner_name(game, owner),
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner));
    draw_workstation_shell(
        renderer, view, "FIELD LOADOUT", status, accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_LOADOUT, accent);
    draw_workstation_object_badge(
        renderer, view,
        economy_art_index(
            (chum_inventory_section)game->economy_section,
            game->economy_cursor),
        accent);
    text_at(
        canvas, view, 9.0f, 82.0f,
        economy_owner_name(game, owner), accent, 1);
    (void)snprintf(
        line, sizeof line, "LOAD %d/%d",
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner));
    text_at(canvas, view, 9.0f, 94.0f, line,
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 9.0f, 105.0f, 57.0f,
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner), accent);
    draw_workstation_tab(
        renderer, view, 113.0f, "ITEMS",
        game->economy_section == CHUM_INVENTORY_ITEMS, accent);
    draw_workstation_tab(
        renderer, view, 128.0f, "AMMO",
        game->economy_section == CHUM_INVENTORY_AMMO, accent);
    draw_workstation_tab(
        renderer, view, 143.0f, "EQUIP",
        game->economy_section == CHUM_INVENTORY_EQUIPMENT, accent);
    (void)snprintf(line, sizeof line,
                   "%s%s  %s%s  %s%s  // %d-%d/%d",
                   game->economy_section == CHUM_INVENTORY_ITEMS ? ">" : "",
                   inventory_section_name(CHUM_INVENTORY_ITEMS),
                   game->economy_section == CHUM_INVENTORY_AMMO ? ">" : "",
                   inventory_section_name(CHUM_INVENTORY_AMMO),
                   game->economy_section == CHUM_INVENTORY_EQUIPMENT ? ">" : "",
                   inventory_section_name(CHUM_INVENTORY_EQUIPMENT),
                   first_visible + 1, first_visible + visible, count);
    text_at(canvas, view, 84.0f, 31.0f, line,
            GAME_PROFILE.player, 1);
    for (index = first_visible;
         index < first_visible + visible; ++index) {
        bool selected = index == game->economy_cursor;
        if (game->economy_section == CHUM_INVENTORY_ITEMS) {
            const chum_item *item = game_content_item(index);
            int quantity = owner < 0 ? game->inventory[index] :
                                       game->crew[owner].inventory[index];
            (void)snprintf(line, sizeof line, "%c %-22s x%02d",
                           selected ? '>' : ' ', item->name, quantity);
        } else if (game->economy_section == CHUM_INVENTORY_AMMO) {
            const chum_ammo *ammo = game_content_ammo(index);
            int quantity = owner < 0 ? game->stash_ammo[index] :
                                       game->crew[owner].ammo[index];
            (void)snprintf(line, sizeof line, "%c %-22s %03d",
                           selected ? '>' : ' ', ammo->name, quantity);
        } else {
            const chum_equipment *equipment =
                game_content_equipment(index);
            uint64_t mask = owner < 0 ? game->stash_equipment_mask :
                game->crew[owner].owned_equipment_mask;
            bool owned =
                (mask & (UINT64_C(1) << (unsigned int)index)) != 0u;
            bool equipped = owner >= 0 &&
                render_equipped(&game->crew[owner], index);
            (void)snprintf(line, sizeof line, "%c %-19s %s",
                           selected ? '>' : ' ', equipment->name,
                           equipped ? "EQUIPPED" :
                           (owned ? "OWNED" : "--"));
        }
        draw_workstation_row(
            renderer, view,
            45.0f + (float)(index - first_visible) * 14.0f,
            selected, true, accent);
        draw_object_art(
            renderer, view,
            economy_art_index(
                (chum_inventory_section)game->economy_section,
                index),
            84.0f,
            43.0f + (float)(index - first_visible) * 14.0f,
            10, 10, selected ? 1.0f : 0.76f);
        text_at(
            canvas, view, 97.0f,
            45.0f + (float)(index - first_visible) * 14.0f,
            line, selected ? accent : GAME_PROFILE.text, 1);
    }
    if (game->economy_section == CHUM_INVENTORY_EQUIPMENT) {
        draw_equipment_preview(
            canvas, view, game, owner,
            game->economy_cursor, 164.0f);
    } else if (game->economy_section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo =
            game_content_ammo(game->economy_cursor);
        (void)snprintf(line, sizeof line,
                       "BUNDLE %d // BASE PRICE %d // RELOADS MATCHED WEAPONS",
                       ammo->bundle, ammo->price);
    } else {
        const chum_item *item =
            game_content_item(game->economy_cursor);
        (void)snprintf(line, sizeof line,
                       "POWER %d // BASE PRICE %d // USE IS CONTEXT-SAFE",
                       item->power, item->price);
    }
    if (game->economy_section != CHUM_INVENTORY_EQUIPMENT)
        text_at(canvas, view, 9.0f, 176.0f, line,
                GAME_PROFILE.player, 1);
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD OWNER/SELECT  A USE/EQUIP  B CLOSE");
        (void)snprintf(
            secondary, sizeof secondary, "LB/RB COMMAND  X %.36s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls,
            "A/D OWNER W/S SELECT X TYPE ENTER USE/EQUIP");
        (void)snprintf(
            secondary, sizeof secondary,
            "T MOVE 1  R MOVE AMMO BUNDLE  G DROP  I/ESC CLOSE");
    }
    draw_workstation_wrapped(
        canvas, view, 9.0f, 204.0f, game->message,
        50u, 1, 11.0f, GAME_PROFILE.muted_text);
    draw_workstation_footer(
        renderer, view, controls, secondary, accent);
}

void draw_vendor(ki_td_soft_renderer *renderer,
                        const ki_td_view *view,
                        const game_state *game)
{
    const uint32_t accent = UINT32_C(0xe0a24b);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const chum_vendor *vendor = game_content_vendor(game->vendor_id);
    const int owner = game->economy_owner;
    char line[176];
    char status[64];
    char controls[96];
    int index;
    int count = game->economy_section == CHUM_INVENTORY_ITEMS ?
        CHUM_ITEM_COUNT :
        (game->economy_section == CHUM_INVENTORY_AMMO ?
         CHUM_AMMO_COUNT : CHUM_EQUIPMENT_COUNT);
    int visible = count < 8 ? count : 8;
    int first_visible =
        game->economy_cursor < visible ?
        0 : game->economy_cursor - visible + 1;
    (void)snprintf(line, sizeof line,
                   "%.16s", vendor->name);
    (void)snprintf(
        status, sizeof status, "C%d // %02d:00",
        game->credits, game_campaign_local_hour(game));
    draw_workstation_shell(
        renderer, view, line, status, accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_VENDOR, accent);
    draw_workstation_object_badge(
        renderer, view,
        economy_art_index(
            (chum_inventory_section)game->economy_section,
            game->economy_cursor),
        accent);
    text_at(
        canvas, view, 9.0f, 82.0f,
        game_crew_member_name(game, owner), accent, 1);
    (void)snprintf(
        line, sizeof line, "LOAD %d/%d",
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner));
    text_at(canvas, view, 9.0f, 94.0f, line,
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 9.0f, 105.0f, 57.0f,
        game_inventory_load(game, owner),
        game_inventory_capacity(game, owner), accent);
    draw_workstation_tab(
        renderer, view, 113.0f, "ITEMS",
        game->economy_section == CHUM_INVENTORY_ITEMS, accent);
    draw_workstation_tab(
        renderer, view, 128.0f, "AMMO",
        game->economy_section == CHUM_INVENTORY_AMMO, accent);
    draw_workstation_tab(
        renderer, view, 143.0f, "EQUIP",
        game->economy_section == CHUM_INVENTORY_EQUIPMENT, accent);
    (void)snprintf(
        line, sizeof line,
        "%s // %s // H%02d-%02d // M%d%% // %d-%d/%d",
                   inventory_section_name(game->economy_section),
                   game_vendor_policy_name(vendor->policy),
                   vendor->open_hour, vendor->close_hour,
                   vendor->markup,
                   first_visible + 1, first_visible + visible, count);
    text_at(canvas, view, 84.0f, 31.0f, line,
            GAME_PROFILE.player, 1);
    for (index = first_visible;
         index < first_visible + visible; ++index) {
        uint64_t bit = UINT64_C(1) << (unsigned int)index;
        bool stocked;
        bool selected = index == game->economy_cursor;
        int price;
        const char *name;
        if (game->economy_section == CHUM_INVENTORY_ITEMS) {
            const chum_item *item = game_content_item(index);
            stocked = (vendor->item_mask & bit) != 0u;
            name = item->name;
        } else if (game->economy_section == CHUM_INVENTORY_AMMO) {
            const chum_ammo *ammo = game_content_ammo(index);
            stocked = (vendor->ammo_mask & bit) != 0u;
            name = ammo->name;
        } else {
            const chum_equipment *equipment =
                game_content_equipment(index);
            stocked = (vendor->equipment_mask & bit) != 0u;
            name = equipment->name;
        }
        price = stocked ?
            game_vendor_quote(
                game, game->vendor_id, owner,
                game->economy_section, index, false) : 0;
        (void)snprintf(line, sizeof line, "%c %-22s %s%4d",
                       selected ? '>' : ' ', name,
                       stocked ? "C " : "LOCK ",
                       price);
        draw_workstation_row(
            renderer, view,
            45.0f + (float)(index - first_visible) * 14.0f,
            selected, stocked, accent);
        draw_object_art(
            renderer, view,
            economy_art_index(
                (chum_inventory_section)game->economy_section,
                index),
            84.0f,
            43.0f + (float)(index - first_visible) * 14.0f,
            10, 10, stocked ? (selected ? 1.0f : 0.76f) : 0.30f);
        text_at(
            canvas, view, 97.0f,
            45.0f + (float)(index - first_visible) * 14.0f,
                line, selected ? accent :
                (stocked ? GAME_PROFILE.text : GAME_PROFILE.muted_text), 1);
    }
    if (game->economy_section == CHUM_INVENTORY_EQUIPMENT) {
        draw_equipment_preview(
            canvas, view, game, owner,
            game->economy_cursor, 164.0f);
    } else {
        (void)snprintf(
            line, sizeof line,
            "SOCIAL DISCOUNT APPLIED // ROUTE %dH / F%d BEFORE BUY.",
            vendor->fulfillment_hours, vendor->faction_favor_cost);
        text_at(canvas, view, 9.0f, 176.0f, line,
                GAME_PROFILE.player, 1);
    }
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD BUYER/SELECT A BUY B CLOSE LB/RB CMD X %.22s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls,
            "A/D BUYER W/S SELECT X TYPE ENTER/B BUY Z SELL");
    }
    (void)snprintf(
        line, sizeof line,
        "ROUTE %dH F%d // COSTS APPLY ONLY AFTER A VALID BUY.",
        vendor->fulfillment_hours, vendor->faction_favor_cost);
    text_at(canvas, view, 9.0f, 204.0f, line,
            GAME_PROFILE.muted_text, 1);
    draw_workstation_footer(
        renderer, view, controls, "", accent);
}

static void draw_safehouse_callback(
    ki_td_soft_renderer *renderer, const ki_td_view *view,
    const game_state *game, uint32_t accent)
{
    int runner_id = game_safehouse_callback_pending_runner(game);
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    ki_td_rgba8 portrait;
    char status[48];
    const char *controls;
    int archived = 0;
    int index;
    if (!runner || !canvas) return;
    for (index = 0; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
        if (game_safehouse_callback_seen(game, index)) archived++;
    (void)snprintf(
        status, sizeof status, "ACT I // %d/%d ARCHIVED",
        archived, CHUM_RECRUITABLE_RUNNER_COUNT);
    controls = controller_prompts(game) ?
        "A/B/D-PAD CONTINUE // SERVICES REMAIN OPEN" :
        "ENTER/ESC/ARROWS CONTINUE // SERVICES REMAIN OPEN";

    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 240.0f,
        UINT32_C(0x060b0f), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 0.0f, 320.0f, 24.0f,
        UINT32_C(0x101c22), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 23.0f, 320.0f, 2.0f,
        accent, 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 8.0f, 31.0f, 304.0f, 176.0f,
        UINT32_C(0x0c151b), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 8.0f, 31.0f, 304.0f, 2.0f,
        accent, 0.9f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 216.0f, 320.0f, 24.0f,
        UINT32_C(0x182128), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 0.0f, 216.0f, 320.0f, 1.0f,
        accent, 1.0f);
    text_at(canvas, view, 8.0f, 7.0f,
            "SAFEHOUSE DEBRIEF", accent, 1);
    text_at(canvas, view, 183.0f, 7.0f,
            status, GAME_PROFILE.text, 1);

    ki_td_soft_fill_rect(
        renderer, view, 17.0f, 42.0f, 56.0f, 56.0f,
        UINT32_C(0x071015), 1.0f);
    ki_td_soft_fill_rect(
        renderer, view, 19.0f, 44.0f, 52.0f, 2.0f,
        accent, 0.75f);
    if (portrait_cell(runner_id, 1, &portrait))
        ki_td_soft_rgba_resized(
            renderer, view, 21.0f, 44.0f,
            &portrait, 48, 48, 1.0f);
    text_at(canvas, view, 82.0f, 44.0f,
            runner->name, accent, 1);
    text_at(canvas, view, 82.0f, 58.0f,
            runner->specialty, GAME_PROFILE.text, 1);
    text_at(canvas, view, 82.0f, 80.0f,
            "CREW CHANNEL // LOW TIDE RESPONSE",
            GAME_PROFILE.player, 1);
    draw_workstation_wrapped(
        canvas, view, 17.0f, 110.0f,
        runner->low_tide_callback, 35u, 3, 14.0f,
        GAME_PROFILE.text);
    text_at(canvas, view, 17.0f, 166.0f,
            "ACKNOWLEDGEMENT ARCHIVES THIS RESPONSE.",
            GAME_PROFILE.player, 1);
    text_at(canvas, view, 17.0f, 183.0f,
            "NO COST // NO CLOCK // NO CONTRACT MUTATION",
            GAME_PROFILE.muted_text, 1);
    text_at(canvas, view, 7.0f, 221.0f,
            controls, GAME_PROFILE.text, 1);
}

void draw_services(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game)
{
    static const char *const names[CHUM_SERVICE_COUNT] = {
        "STASH PREPARATION", "BUNK REST", "TRAUMA CLINIC",
        "DECK BENCH", "OUTBOUND FERRY", "INBOUND TRAM",
        "RUNNER CONTRACT", "CYBERWARE CLINIC", "SPELL TRAINING",
        "PROGRAM LOADOUT", "DECK UPGRADE"
    };
    static const int prices[CHUM_SERVICE_COUNT] =
        {0, CHUM_RECOVERY_REST_COST, CHUM_RECOVERY_CLINIC_COST,
         25, 12, 8, -1, 20, -1, -1, -1};
    const uint32_t accent = UINT32_C(0x72c9a1);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    const chum_crew_member *member = &game->crew[game->economy_owner];
    const chum_area *area = game_content_area(game->area_id);
    bool safehouse = game_service_available(game, CHUM_SERVICE_REST);
    char line[176];
    char title[48];
    char status[64];
    char controls[96];
    char secondary[96];
    int index;
    (void)snprintf(
        title, sizeof title, "%s",
        safehouse ? "SAFEHOUSE SERVICES" :
        (area && area->kind == CHUM_AREA_EXTERIOR ?
         "TRANSIT SERVICES" : "LOCAL SERVICES"));
    (void)snprintf(
        status, sizeof status, "C%d // D%d %02d %s",
        game->credits, game_campaign_day(game),
        game_campaign_local_hour(game),
        game_campaign_phase_name(game_campaign_phase_for(game)));
    draw_workstation_shell(
        renderer, view, title, status, accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_SERVICE, accent);
    if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT) {
        int runner_id =
            game->service_option >= 0 &&
            game->service_option < CHUM_RECRUITABLE_RUNNER_COUNT ?
            game->service_option :
            game->crew_runner_ids[game->economy_owner];
        draw_workstation_runner_badge(
            renderer, view, runner_id, accent);
    } else if (
        game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL) {
        draw_workstation_object_badge(
            renderer, view,
            equipment_art_index(game->service_option), accent);
    } else if (
        game->service_cursor == CHUM_SERVICE_SPELL_TRAINING) {
        draw_workstation_object_badge(
            renderer, view,
            spell_art_index(game->service_option), accent);
    } else if (
        game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT) {
        draw_workstation_object_badge(
            renderer, view,
            program_art_index(game->service_option), accent);
    }
    text_at(
        canvas, view, 9.0f, 82.0f,
        game_crew_member_name(game, game->economy_owner),
        accent, 1);
    text_at(canvas, view, 9.0f, 94.0f, "H",
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 17.0f, 96.0f, 49.0f,
        member->hp, member->max_hp, UINT32_C(0xc44f52));
    text_at(canvas, view, 9.0f, 105.0f, "S",
            GAME_PROFILE.text, 1);
    draw_compact_meter(
        renderer, view, 17.0f, 107.0f, 49.0f,
        member->max_stun - member->stun, member->max_stun,
        UINT32_C(0x4aa8c4));
    (void)snprintf(
        line, sizeof line, "CYB %d/%d",
        game_cyberware_capacity_used(member),
        CHUM_CYBERWARE_CAPACITY);
    text_at(canvas, view, 9.0f, 116.0f, line,
            GAME_PROFILE.text, 1);
    (void)snprintf(
        line, sizeof line, "MAG %d  L%+d",
        game_magic_rating(member), member->loyalty);
    text_at(canvas, view, 9.0f, 128.0f, line,
            GAME_PROFILE.player, 1);
    text_at(
        canvas, view, 9.0f, 143.0f,
        game_runner_state_name(member->runner_state),
        GAME_PROFILE.muted_text, 1);
    (void)snprintf(line, sizeof line,
                   "HP %d/%d STUN %d/%d CYBER %d/%d MAGIC %d // %s // L%d %s",
                   member->hp, member->max_hp, member->stun,
                   member->max_stun,
                   game_cyberware_capacity_used(member),
                   CHUM_CYBERWARE_CAPACITY, game_magic_rating(member),
                   game_runner_state_name(member->runner_state),
                   member->loyalty,
                   game_loyalty_band_name(
                       game_loyalty_band_for(member->loyalty)));
    for (index = 0; index < CHUM_SERVICE_COUNT; ++index) {
        bool selected = index == game->service_cursor;
        bool available =
            game_service_available(game, (chum_service)index);
        int price = prices[index];
        if (index == CHUM_SERVICE_TRANSIT_FORWARD)
            price = game_transit_fare(game, 1);
        else if (index == CHUM_SERVICE_TRANSIT_BACK)
            price = game_transit_fare(game, -1);
        else if (index == CHUM_SERVICE_RUNNER_CONTRACT)
            price = game->service_option == 0 ? 0 :
                    member->runner_state == CHUM_RUNNER_CAPTURED ?
                    game_runner_recovery_cost(
                        game, game->economy_owner) :
                    game_recruit_contract_cost(
                        game,
                        game->service_option > 0 &&
                        game->service_option <
                            CHUM_RECRUITABLE_RUNNER_COUNT ?
                        game->service_option :
                        game->crew_runner_ids[game->economy_owner]);
        else if (index == CHUM_SERVICE_CYBERWARE_INSTALL &&
                 (member->installed_cyberware_mask &
                  (UINT32_C(1) <<
                   (unsigned int)game->service_option)) != 0u)
            price = 10;
        else if (index == CHUM_SERVICE_SPELL_TRAINING) {
            const chum_spell *spell =
                game_content_spell(game->service_option);
            price = spell &&
                (member->known_spell_mask &
                 (UINT32_C(1) <<
                  (unsigned int)game->service_option)) == 0u ?
                spell->price : 0;
        } else if (index == CHUM_SERVICE_PROGRAM_LOADOUT) {
            const chum_program_record *program =
                game_content_program(game->service_option);
            price = program &&
                (member->program_library_mask &
                 (UINT32_C(1) <<
                  (unsigned int)game->service_option)) == 0u ?
                program->price : 0;
        } else if (index == CHUM_SERVICE_DECK_UPGRADE) {
            const chum_cyberdeck *current =
                game_content_cyberdeck(member->deck_id);
            const chum_cyberdeck *candidate =
                game_content_cyberdeck(game->service_option);
            price = current && candidate &&
                    candidate->tier > current->tier ?
                    candidate->price : 0;
        }
        (void)snprintf(line, sizeof line, "%c %-24s %s%s%d",
                       selected ? '>' : ' ', names[index],
                       !available ? "LOCK " : "",
                       price > 0 ? "C " : "", price > 0 ? price : 0);
        draw_workstation_row(
            renderer, view, 31.0f + (float)index * 11.0f,
            selected, available, accent);
        text_at(canvas, view, 85.0f, 31.0f + (float)index * 11.0f,
                line, selected ? accent :
                (available ? GAME_PROFILE.text : GAME_PROFILE.muted_text), 1);
    }
    if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT) {
        int runner_id =
            game->service_option >= 0 &&
            game->service_option < CHUM_RECRUITABLE_RUNNER_COUNT ?
            game->service_option :
            game->crew_runner_ids[game->economy_owner];
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(runner_id);
        const chum_crew_member *candidate =
            game_roster_member(game, runner_id);
        bool assigned =
            runner_id ==
            game->crew_runner_ids[game->economy_owner];
        bool unlocked = game_recruit_available(game, runner_id);
        (void)snprintf(
            line, sizeof line,
            "%s // %s // %s // L%d %s // C%d",
            runner ? runner->name : "NO RUNNER",
            runner ? runner->specialty : "?",
            runner ? game_recruit_route_name(runner->route) : "?",
            candidate ? candidate->loyalty : 0,
            assigned ? game_runner_state_name(member->runner_state) :
            (unlocked ? "AVAILABLE" : "LOCKED"),
            candidate ? game_recruit_contract_cost(game, runner_id) : 0);
        text_at(canvas, view, 9.0f, 165.0f, line,
                GAME_PROFILE.player, 1);
        if (runner && game_safehouse_callback_seen(game, runner_id)) {
            text_at(canvas, view, 9.0f, 175.0f,
                    "ACT I ARCHIVE // LOW TIDE RESPONSE",
                    GAME_PROFILE.muted_text, 1);
            draw_workstation_wrapped(
                canvas, view, 9.0f, 186.0f,
                runner->low_tide_callback, 35u, 3, 10.0f,
                GAME_PROFILE.text);
        } else {
            (void)snprintf(
                line, sizeof line, "%.118s",
                runner ? runner->preferred_tactics :
                "Select a runner with X/Z.");
            text_at(canvas, view, 9.0f, 181.0f, line,
                    GAME_PROFILE.muted_text, 1);
        }
    } else if (game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL) {
        const chum_equipment *equipment =
            game_content_equipment(game->service_option);
        chum_equipment_preview preview = {0};
        bool valid = equipment &&
            equipment->slot == CHUM_SLOT_CYBERWARE &&
            game_equipment_preview(
                game, game->economy_owner,
                game->service_option, &preview);
        (void)snprintf(
            line, sizeof line,
            "%s %s+%d // CAP %d>%d/%d %s MAGIC %d>%d // %s C%d",
            valid ?
            equipment->name : "SELECT OWNED CYBERWARE",
            valid ?
            cyberware_effect_name(equipment->cyberware_effect) : "?",
            valid ? equipment->power : 0,
            valid ? preview.capacity_before : 0,
            valid ? preview.capacity_after : 0,
            CHUM_CYBERWARE_CAPACITY,
            valid && preview.capacity_fits ? "FIT" : "FULL",
            valid ? preview.magic_before : 0,
            valid ? preview.magic_after : 0,
            valid && preview.installed ? "REMOVE" : "INSTALL",
            valid && preview.installed ? 10 : 20);
        text_at(canvas, view, 9.0f, 165.0f, line,
                GAME_PROFILE.player, 1);
        if (valid) {
            equipment_derived_change_line(
                &preview, line, sizeof line);
            text_at(canvas, view, 9.0f, 181.0f, line,
                    GAME_PROFILE.muted_text, 1);
        }
    } else if (game->service_cursor == CHUM_SERVICE_SPELL_TRAINING) {
        const chum_spell *spell =
            game_content_spell(game->service_option);
        bool known = spell &&
            (member->known_spell_mask &
             (UINT32_C(1) << (unsigned int)game->service_option)) != 0u;
        (void)snprintf(
            line, sizeof line, "%s // %s P%d D%d C%d // %s",
            spell ? spell->name : "NO SPELL",
            spell ? game_spell_role_name(spell->role) : "?",
            spell ? spell->potency : 0, spell ? spell->drain : 0,
            spell ? spell->price : 0,
            known ? "KNOWN/PREPARE" : "TRAIN");
        text_at(canvas, view, 9.0f, 171.0f, line,
                GAME_PROFILE.player, 1);
    } else if (game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT) {
        const chum_program_record *program =
            game_content_program(game->service_option);
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        uint32_t bit =
            UINT32_C(1) << (unsigned int)game->service_option;
        bool licensed = (member->program_library_mask & bit) != 0u;
        (void)snprintf(
            line, sizeof line,
            "%s %s R%d S%d // %s // MEM %d/%d // %s C%d",
            program ? program->name : "NO PROGRAM",
            program ? game_program_role_name(program->role) : "?",
            program ? program->rating : 0, program ? program->size : 0,
            program && deck && program->minimum_tier <= deck->tier ?
            "COMPATIBLE" : "TIER LOCK",
            game_program_memory_used(member), deck ? deck->memory : 0,
            (member->active_program_mask & bit) != 0u ? "UNLOAD" :
            (licensed ? "LOAD" : "LICENSE"),
            program && !licensed ? program->price : 0);
        text_at(canvas, view, 9.0f, 171.0f, line,
                GAME_PROFILE.player, 1);
    } else if (game->service_cursor == CHUM_SERVICE_DECK_UPGRADE) {
        const chum_cyberdeck *current =
            game_content_cyberdeck(member->deck_id);
        const chum_cyberdeck *candidate =
            game_content_cyberdeck(game->service_option);
        (void)snprintf(
            line, sizeof line,
            "%s T%d MEM%d STORE%d COND%d // %s // FULL C%d",
            candidate ? candidate->name : "NO DECK",
            candidate ? candidate->tier : 0,
            candidate ? candidate->memory : 0,
            candidate ? candidate->storage : 0,
            candidate ? candidate->max_condition : 0,
            current && candidate && candidate->tier > current->tier ?
            "UPGRADE" : "SELECT HIGHER TIER",
            candidate ? candidate->price : 0);
        text_at(canvas, view, 9.0f, 171.0f, line,
                GAME_PROFILE.player, 1);
    }
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD RUNNER/SERVICE A CONFIRM B CLOSE");
        (void)snprintf(
            secondary, sizeof secondary, "LB/RB COMMAND X %.34s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls,
            "A/D RUNNER W/S SERVICE X/Z OPTION ENTER CONFIRM");
        (void)snprintf(
            secondary, sizeof secondary,
            "P/ESC CLOSE // PREPARED LOADOUTS PERSIST INTO MATRIX RUNS.");
    }
    draw_workstation_footer(
        renderer, view, controls, secondary, accent);
    if (game_safehouse_callback_pending_runner(game) >= 0)
        draw_safehouse_callback(renderer, view, game, accent);
}

static int terminal_mask_count(uint32_t mask, int limit)
{
    int count = 0;
    int index;
    for (index = 0; index < limit; ++index)
        if ((mask & (UINT32_C(1) << (unsigned int)index)) != 0u)
            count++;
    return count;
}

static int terminal_record_count(const game_state *game)
{
    int index;
    int count = 0;
    if (!game) return 0;
    switch (game->terminal_section) {
    case CHUM_TERMINAL_ACTIVE:
        return (game->story_contract.state != CHUM_CONTRACT_EMPTY ? 1 : 0) +
               (game->generated_contract.state != CHUM_CONTRACT_EMPTY ? 1 : 0);
    case CHUM_TERMINAL_COMPLETED:
        return game->contract_history_count;
    case CHUM_TERMINAL_DEADLINES:
        if (game->story_contract.state == CHUM_CONTRACT_ACTIVE)
            count++;
        if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE ||
            game->generated_contract.state == CHUM_CONTRACT_ACCEPTED)
            count++;
        return count;
    case CHUM_TERMINAL_CLUES:
        return terminal_mask_count(game->clue_mask, CHUM_CLUE_COUNT);
    case CHUM_TERMINAL_CONTACTS:
        return terminal_mask_count(game->contact_mask, CHUM_CONTACT_COUNT);
    case CHUM_TERMINAL_MAPS:
        return terminal_mask_count(game->map_mask, CHUM_AREA_COUNT);
    case CHUM_TERMINAL_KEY_ITEMS:
        return terminal_mask_count(game->key_item_mask, CHUM_KEY_ITEM_COUNT);
    case CHUM_TERMINAL_FILES:
        if (game->active_crew < 0 || game->active_crew >= CHUM_CREW_COUNT)
            return 0;
        for (index = 0; index < CHUM_MATRIX_FILE_COUNT; ++index)
            if ((game->crew[game->active_crew].matrix_file_mask &
                 (UINT32_C(1) << (unsigned int)index)) != 0u)
                count++;
        return count;
    default:
        return 0;
    }
}

void draw_terminal(ki_td_soft_renderer *renderer,
                          const ki_td_view *view,
                          const game_state *game)
{
    static const char *const section_names[CHUM_TERMINAL_SECTION_COUNT] = {
        "WORK", "DONE", "DUE", "CLUES", "CONTACTS", "MAPS", "KEY ITEMS",
        "FILES"
    };
    const uint32_t accent = UINT32_C(0x49bcd3);
    sr_canvas *canvas = ki_td_soft_canvas(renderer);
    char line[176];
    char detail[176] = "NO INDEXED RECORDS IN THIS CATEGORY.";
    char record_label[32];
    char record_detail[176];
    char controls[96];
    char secondary[96];
    bool active_goal_rows = false;
    int index;
    int row = 0;
    (void)game_l10n_snprintf_id(
        line, sizeof line, "ui.terminal.header",
        "POCKET TERMINAL // D%d %02d:00 %s // REP %d",
        game_campaign_day(game), game_campaign_local_hour(game),
        game_campaign_phase_name(game_campaign_phase_for(game)),
        game->reputation);
    draw_workstation_shell(
        renderer, view, line, "", accent);
    draw_workstation_emblem(
        renderer, view, WORKSTATION_EMBLEM_TERMINAL, accent);
    for (index = 0; index < (int)CHUM_TERMINAL_SECTION_COUNT; ++index) {
        draw_workstation_compact_tab(
            renderer, view, 79.0f + (float)index * 10.0f,
            section_names[index],
            game->terminal_section == (chum_terminal_section)index,
            accent);
    }
    if (game->terminal_section == CHUM_TERMINAL_ACTIVE) {
        const chum_contract *contracts[2] = {
            &game->story_contract, &game->generated_contract
        };
        const char *sources[2] = {"STORY", "REPEAT"};
        for (index = 0; index < 2; ++index) {
            const chum_contract *contract = contracts[index];
            const chum_run_family *family =
                game_content_run_family((int)contract->family);
            const chum_run_template *template =
                game_contract_template(contract);
            const char *contract_name =
                template ? template->name :
                (family ? family->name : "UNKNOWN");
            bool selected = index == game->terminal_cursor;
            float row_y = 35.0f + (float)row * 16.0f;
            (void)snprintf(
                line, sizeof line, "%c %-6s %-12.12s %-11s C%03d",
                selected ? '>' : ' ', sources[index],
                contract->state == CHUM_CONTRACT_EMPTY ?
                "--" : contract_name,
                game_contract_state_name(contract->state),
                contract->offered_reward);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected) {
                int goal_count = game_contract_goal_count(game, contract);
                int visible_goals = 0;
                int completed_goals = 0;
                int failed_goals = 0;
                int goal_index;
                for (goal_index = 0; goal_index < goal_count; ++goal_index) {
                    chum_goal_view goal;
                    if (!game_contract_goal_view(
                            game, contract, goal_index, &goal) ||
                        goal.status == CHUM_GOAL_HIDDEN)
                        continue;
                    visible_goals++;
                    completed_goals += goal.status == CHUM_GOAL_SUCCESS;
                    failed_goals += goal.status == CHUM_GOAL_FAILURE;
                }
                if (contract->state == CHUM_CONTRACT_EMPTY)
                    (void)snprintf(
                        detail, sizeof detail,
                        "%s",
                        index == 1 ?
                        "ENTER REQUESTS A SEEDED OFFER FROM A KNOWN CONTACT." :
                        "NO AUTHORED STORY CONTRACT IS ACTIVE.");
                else if (contract->state == CHUM_CONTRACT_SETTLED)
                    (void)snprintf(
                        detail, sizeof detail,
                        "SETTLED // ENTER REQUESTS THE NEXT SEEDED OFFER.");
                else
                    (void)snprintf(
                        detail, sizeof detail,
                        "%s // %s R%d D%d // GOALS %d SHOWN %d DONE %d FAILED",
                        template ?
                            game_run_approach_name(template->approach) :
                            "AUTHORED",
                        game_content_area(contract->target_area) ?
                        game_content_area(contract->target_area)->name : "--",
                        contract->risk, contract->deadline,
                        visible_goals, completed_goals, failed_goals);
            }
        }
        {
            const chum_contract *selected_contract =
                contracts[game->terminal_cursor == 1 ? 1 : 0];
            int goal_count = game_contract_goal_count(
                game, selected_contract);
            int visible_row = 0;
            int goal_index;
            for (goal_index = 0; goal_index < goal_count; ++goal_index) {
                chum_goal_view goal;
                uint32_t color;
                float row_y;
                if (!game_contract_goal_view(
                        game, selected_contract, goal_index, &goal) ||
                    goal.status == CHUM_GOAL_HIDDEN)
                    continue;
                row_y = 64.0f + (float)visible_row * 25.0f;
                color = goal.status == CHUM_GOAL_SUCCESS ?
                    GAME_PROFILE.player :
                    (goal.status == CHUM_GOAL_FAILURE ?
                     GAME_PROFILE.muted_text : accent);
                (void)snprintf(
                    line, sizeof line, "%s %-7s",
                    goal.optional ? "SIDE" : "GOAL",
                    game_goal_status_name(goal.status));
                text_at(canvas, view, 87.0f, row_y, line, color, 1);
                draw_workstation_wrapped(
                    canvas, view, 87.0f, row_y + 8.0f,
                    goal.text, 56u, 2, 8.0f, color);
                active_goal_rows = true;
                visible_row++;
            }
        }
    } else if (game->terminal_section == CHUM_TERMINAL_COMPLETED) {
        for (index = 0; index < game->contract_history_count; ++index) {
            const chum_contract *contract =
                &game->contract_history[
                    game->contract_history_count - 1 - index];
            const chum_run_family *family =
                game_content_run_family((int)contract->family);
            const chum_run_template *template =
                game_contract_template(contract);
            const char *contract_name =
                template ? template->name :
                (family ? family->name : "UNKNOWN");
            bool selected = index == game->terminal_cursor;
            float row_y = 35.0f + (float)row * 14.0f;
            (void)snprintf(
                line, sizeof line, "%c %-12.12s %-10s GROSS C%03d",
                selected ? '>' : ' ', contract_name,
                game_contract_outcome_name(contract->outcome),
                contract->settled_reward);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "SETTLEMENT %s // EMPLOYER %s // OPTIONAL %s // CODE %d",
                    game_contract_state_name(
                        (chum_contract_state)contract->settlement_code),
                    game_content_contact(contract->employer_contact_id)->name,
                    game_contract_optional_complete(contract) ?
                        "DONE" : "SKIPPED",
                    contract->settlement_code);
        }
    } else if (game->terminal_section == CHUM_TERMINAL_DEADLINES) {
        const chum_contract *contracts[2] = {
            &game->story_contract, &game->generated_contract
        };
        int ordinal = 0;
        for (index = 0; index < 2; ++index) {
            const chum_contract *contract = contracts[index];
            const chum_run_family *family;
            const chum_run_template *template;
            const char *contract_name;
            bool relevant =
                contract->state == CHUM_CONTRACT_ACTIVE ||
                (index == 1 &&
                 contract->state == CHUM_CONTRACT_ACCEPTED);
            bool selected;
            float row_y;
            if (!relevant) continue;
            family = game_content_run_family((int)contract->family);
            template = game_contract_template(contract);
            contract_name = template ? template->name :
                (family ? family->name : "UNKNOWN");
            selected = ordinal == game->terminal_cursor;
            row_y = 35.0f + (float)row * 16.0f;
            (void)snprintf(
                line, sizeof line, "%c %-12.12s DUE %04d  %d HOURS",
                selected ? '>' : ' ', contract_name,
                contract->deadline,
                contract->deadline - game->campaign_hour);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "TARGET %s // RISK %d // STATE %s",
                    game_content_area(contract->target_area)->name,
                    contract->risk, game_contract_state_name(contract->state));
            ordinal++;
        }
    } else if (game->terminal_section == CHUM_TERMINAL_CLUES) {
        int count = 0;
        int known = terminal_mask_count(
            game->clue_mask, CHUM_CLUE_COUNT);
        int first = game->terminal_cursor > 3 ?
                    game->terminal_cursor - 3 : 0;
        if (first + 8 > known) first = known > 8 ? known - 8 : 0;
        for (index = 0; index < CHUM_CLUE_COUNT; ++index) {
            const chum_clue *clue;
            const chum_contact *source;
            const chum_contact *related;
            const chum_area *area;
            bool selected;
            int ordinal;
            int resolved_dialogue;
            float row_y;
            if ((game->clue_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            clue = game_content_clue(index);
            source = game_content_contact(clue->source_contact_id);
            related = game_content_contact(clue->contact_id);
            area = game_content_area(clue->unlock_area);
            resolved_dialogue = game_clue_resolved_dialogue(game, index);
            ordinal = count++;
            selected = ordinal == game->terminal_cursor;
            if (ordinal < first || ordinal >= first + 8) {
                if (selected)
                    (void)snprintf(
                        detail, sizeof detail,
                        "SRC %.14s > %.14s / %.14s // %s // %.42s",
                        source ? source->name : "UNKNOWN",
                        related ? related->name : "UNKNOWN",
                        area ? area->name : "UNKNOWN",
                        resolved_dialogue >= 0 ? "USED" : "OPEN",
                        clue->use);
                continue;
            }
            row_y = 35.0f + (float)row * 14.0f;
            (void)snprintf(
                line, sizeof line, "%c %-21.21s %s",
                selected ? '>' : ' ', clue->title,
                resolved_dialogue >= 0 ? "USED" : "OPEN");
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "SRC %.14s > %.14s / %.14s // %s // %.42s",
                    source ? source->name : "UNKNOWN",
                    related ? related->name : "UNKNOWN",
                    area ? area->name : "UNKNOWN",
                    resolved_dialogue >= 0 ? "USED" : "OPEN",
                    clue->use);
        }
    } else if (game->terminal_section == CHUM_TERMINAL_CONTACTS) {
        int count = 0;
        int known = 0;
        int first;
        for (index = 0; index < CHUM_CONTACT_COUNT; ++index)
            if ((game->contact_mask &
                 (UINT32_C(1) << (unsigned int)index)) != 0u)
                known++;
        first = game->terminal_cursor > 3 ?
                game->terminal_cursor - 3 : 0;
        if (first + 8 > known) first = known > 8 ? known - 8 : 0;
        for (index = 0; index < CHUM_CONTACT_COUNT; ++index) {
            const chum_contact *contact;
            const chum_faction *faction;
            bool selected;
            int ordinal;
            float row_y;
            if ((game->contact_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            contact = game_content_contact(index);
            faction = game_content_faction(contact->faction_id);
            ordinal = count++;
            selected = ordinal == game->terminal_cursor;
            if (ordinal < first || ordinal >= first + 8) {
                if (selected)
                    (void)snprintf(
                        detail, sizeof detail, "%s // FACTION REP %+d // %s",
                        faction->name,
                        game->faction_reputation[contact->faction_id],
                        game_contact_available(game, index) ?
                        "AVAILABLE" : "UNWILLING");
                continue;
            }
            (void)snprintf(
                line, sizeof line, "%c %-18s %-9s R%+d",
                selected ? '>' : ' ', contact->name,
                game_contact_role_name(contact->role),
                game->contact_reputation[index]);
            row_y = 35.0f + (float)row * 12.0f;
            draw_workstation_row(
                renderer, view, row_y, selected,
                game_contact_available(game, index), accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail, "%s // FACTION REP %+d // %s",
                    faction->name,
                    game->faction_reputation[contact->faction_id],
                    game_contact_available(game, index) ?
                    "AVAILABLE" : "UNWILLING");
        }
    } else if (game->terminal_section == CHUM_TERMINAL_MAPS) {
        int count = 0;
        for (index = 0; index < CHUM_AREA_COUNT; ++index) {
            const chum_area *area;
            bool selected;
            float row_y;
            if ((game->map_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            area = game_content_area(index);
            selected = count++ == game->terminal_cursor;
            row_y = 35.0f + (float)row * 15.0f;
            (void)snprintf(line, sizeof line, "%c %02d // %s",
                           selected ? '>' : ' ', index, area->name);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "ENTRY %d,%d // ROUTE INDEXED AND SAVE-PERSISTENT",
                    area->entry_x, area->entry_y);
        }
    } else if (game->terminal_section == CHUM_TERMINAL_KEY_ITEMS) {
        int count = 0;
        for (index = 0; index < CHUM_KEY_ITEM_COUNT; ++index) {
            const chum_key_item *key_item;
            bool selected;
            float row_y;
            if ((game->key_item_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            key_item = game_content_key_item(index);
            selected = count++ == game->terminal_cursor;
            row_y = 35.0f + (float)row * 15.0f;
            (void)snprintf(line, sizeof line, "%c %s",
                           selected ? '>' : ' ', key_item->name);
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail, "%.70s", key_item->summary);
        }
    } else {
        const chum_crew_member *member =
            &game->crew[game->active_crew];
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        int count = 0;
        for (index = 0; index < CHUM_MATRIX_FILE_COUNT; ++index) {
            const chum_matrix_file *file;
            bool selected;
            float row_y;
            if ((member->matrix_file_mask &
                 (UINT32_C(1) << (unsigned int)index)) == 0u)
                continue;
            file = game_content_matrix_file(index);
            selected = count++ == game->terminal_cursor;
            row_y = 35.0f + (float)row * 14.0f;
            (void)snprintf(
                line, sizeof line, "%c %-20s S%d %s",
                selected ? '>' : ' ', file->name, file->size,
                file->mission_bound ? "MISSION" : "TRADE");
            draw_workstation_row(
                renderer, view, row_y, selected, true, accent);
            text_at(canvas, view, 85.0f, row_y,
                    line, selected ? accent :
                                     GAME_PROFILE.text, 1);
            row++;
            if (selected)
                (void)snprintf(
                    detail, sizeof detail,
                    "VALUE C%d // STORAGE %d/%d // T TRANSFER G DELETE Z SELL",
                    file->value, game_matrix_storage_used(member),
                    deck ? deck->storage : 0);
        }
    }
    if (!active_goal_rows) {
        (void)game_l10n_plural(
            record_label, sizeof record_label, "ui.terminal.record-count",
            terminal_record_count(game), "%d RECORD", "%d RECORDS");
        (void)snprintf(
            record_detail, sizeof record_detail, "%s // %.140s",
            record_label, detail);
        draw_workstation_wrapped(
            canvas, view, 9.0f, 164.0f, record_detail,
            50u, 2, 11.0f, GAME_PROFILE.player);
    }
    (void)snprintf(line, sizeof line, "%.70s", game->message);
    draw_workstation_wrapped(
        canvas, view, 9.0f, active_goal_rows ? 194.0f : 190.0f, line,
        50u, 2, 11.0f, GAME_PROFILE.muted_text);
    if (controller_prompts(game)) {
        (void)snprintf(
            controls, sizeof controls,
            "D-PAD CATEGORY/RECORD A ACT B CLOSE");
        (void)snprintf(
            secondary, sizeof secondary, "LB/RB COMMAND X %.34s",
            game_input_command_label(game));
    } else {
        (void)snprintf(
            controls, sizeof controls, "%s",
            game->terminal_section == CHUM_TERMINAL_FILES ?
            "A/D CATEGORY W/S FILE ENTER INSPECT T MOVE G DELETE Z SELL" :
            "A/D CATEGORY W/S RECORD ENTER ACT H HARD BID");
        (void)snprintf(
            secondary, sizeof secondary,
            "T/ESC CLOSE // > MARKS SELECTION // ALL STATUS HAS TEXT");
    }
    draw_workstation_footer(
        renderer, view, controls, secondary, accent);
}
