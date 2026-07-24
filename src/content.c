#include "game.h"

#include <stdio.h>
#include <string.h>

#include "content_generated.h"
#include "cinematics_generated.h"

#define ARRAY_COUNT(values) (sizeof(values) / sizeof((values)[0]))

const chum_area *game_content_area(int index)
{
    return index >= 0 && index < CHUM_AREA_COUNT ?
           &CHUM_GENERATED_AREAS[index] : NULL;
}

const chum_mission *game_content_mission(int index)
{
    return index >= 0 && index < CHUM_MISSION_COUNT ?
           &CHUM_GENERATED_MISSIONS[index] : NULL;
}

const chum_dialogue *game_content_dialogue(int index)
{
    return index >= 0 && index < CHUM_DIALOGUE_COUNT ?
           &CHUM_GENERATED_DIALOGUES[index] : NULL;
}

const chum_item *game_content_item(int index)
{
    return index >= 0 && index < CHUM_ITEM_COUNT ?
           &CHUM_GENERATED_ITEMS[index] : NULL;
}

const chum_equipment *game_content_equipment(int index)
{
    return index >= 0 && index < CHUM_EQUIPMENT_COUNT ?
           &CHUM_GENERATED_EQUIPMENT[index] : NULL;
}

const chum_enemy_archetype *game_content_enemy(int index)
{
    return index >= 0 && index < CHUM_ENEMY_ARCHETYPE_COUNT ?
           &CHUM_GENERATED_ENEMIES[index] : NULL;
}

const chum_battlefield *game_content_battlefield(int index)
{
    return index >= 0 && index < CHUM_BATTLEFIELD_COUNT ?
           &CHUM_GENERATED_BATTLEFIELDS[index] : NULL;
}

const chum_matrix_map *game_content_matrix(void)
{
    return &CHUM_GENERATED_MATRIX;
}

const chum_cinematic *game_content_cinematic(int index)
{
    return index >= 0 && index < CHUM_GENERATED_CINEMATIC_COUNT ?
           &CHUM_GENERATED_CINEMATICS[index] : NULL;
}

int game_content_cinematic_count(void)
{
    return CHUM_GENERATED_CINEMATIC_COUNT;
}

const chum_interlude *game_content_interlude(int index)
{
    return index >= 0 && index < CHUM_INTERLUDE_COUNT ?
           &CHUM_GENERATED_INTERLUDES[index] : NULL;
}

const chum_starter_archetype *game_content_starter_archetype(int index)
{
    return index >= 0 && index < CHUM_STARTER_ARCHETYPE_COUNT ?
           &CHUM_GENERATED_STARTER_ARCHETYPES[index] : NULL;
}

static bool content_fail(char *error, size_t error_size, const char *message)
{
    if (error && error_size) (void)snprintf(error, error_size, "%s", message);
    return false;
}

bool game_content_validate(char *error, size_t error_size)
{
    int index;
    int row;
    int start_count = 0;
    int objective_count = 0;
    if (ARRAY_COUNT(CHUM_GENERATED_AREAS) != CHUM_AREA_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_MISSIONS) != CHUM_MISSION_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_DIALOGUES) != CHUM_DIALOGUE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_INTERLUDES) != CHUM_INTERLUDE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_ITEMS) != CHUM_ITEM_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_EQUIPMENT) != CHUM_EQUIPMENT_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_STARTER_ARCHETYPES) !=
            CHUM_STARTER_ARCHETYPE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_ENEMIES) != CHUM_ENEMY_ARCHETYPE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_BATTLEFIELDS) != CHUM_BATTLEFIELD_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_CINEMATICS) !=
            CHUM_GENERATED_CINEMATIC_COUNT ||
        CHUM_GENERATED_CINEMATIC_COUNT < 1 ||
        CHUM_GENERATED_CINEMATIC_COUNT > CHUM_CINEMATIC_MAX)
        return content_fail(error, error_size, "compiled content count mismatch");
    for (index = 0; index < CHUM_STARTER_ARCHETYPE_COUNT; ++index) {
        const chum_starter_archetype *archetype =
            game_content_starter_archetype(index);
        int value;
        if (!archetype || !archetype->id || !archetype->name ||
            !archetype->specialty || !archetype->summary ||
            !game_content_equipment(archetype->weapon_id) ||
            game_content_equipment(archetype->weapon_id)->slot !=
                CHUM_SLOT_WEAPON ||
            !game_content_equipment(archetype->armor_id) ||
            game_content_equipment(archetype->armor_id)->slot !=
                CHUM_SLOT_ARMOR ||
            !game_content_equipment(archetype->cyberware_id) ||
            game_content_equipment(archetype->cyberware_id)->slot !=
                CHUM_SLOT_CYBERWARE)
            return content_fail(error, error_size,
                                "compiled starter archetype invalid");
        for (value = 0; value < CHUM_ATTRIBUTE_COUNT; ++value)
            if (archetype->attributes[value] < 1 ||
                archetype->attributes[value] > 8)
                return content_fail(error, error_size,
                                    "starter attribute out of range");
        for (value = 0; value < CHUM_SKILL_COUNT; ++value)
            if (archetype->skills[value] < 0 ||
                archetype->skills[value] > 8)
                return content_fail(error, error_size,
                                    "starter skill out of range");
    }
    for (index = 0; index < CHUM_INTERLUDE_COUNT; ++index) {
        const chum_interlude *interlude = game_content_interlude(index);
        size_t page;
        if (!interlude || !interlude->id || !interlude->title ||
            interlude->trigger_after_mission < 0 ||
            interlude->trigger_after_mission >= CHUM_MISSION_COUNT ||
            interlude->next_cinematic < -1 ||
            (interlude->next_cinematic >= 0 &&
             !game_content_cinematic(interlude->next_cinematic)) ||
            !interlude->pages || interlude->page_count < 1u ||
            interlude->page_count > 8u)
            return content_fail(error, error_size,
                                "compiled interlude metadata invalid");
        for (page = 0u; page < interlude->page_count; ++page) {
            const chum_cinematic_caption *caption = &interlude->pages[page];
            size_t line;
            if (!caption->speaker || caption->line_count < 1u ||
                caption->line_count > CHUM_CINEMATIC_CAPTION_LINES)
                return content_fail(error, error_size,
                                    "compiled interlude page invalid");
            for (line = 0u; line < caption->line_count; ++line)
                if (!caption->lines[line])
                    return content_fail(error, error_size,
                                        "compiled interlude line invalid");
        }
    }
    for (index = 0; index < CHUM_MISSION_COUNT; ++index) {
        const chum_mission *mission = game_content_mission(index);
        if (!mission || !mission->id || !mission->name || !mission->brief ||
            !mission->objective || !mission->matrix_success ||
            mission->target_area < 0 ||
            mission->target_area >= CHUM_AREA_COUNT ||
            mission->reward < 1 ||
            !game_content_cinematic(mission->cinematic_id) ||
            mission->cinematic_trigger < CHUM_STORY_TRIGGER_COMPLETION ||
            mission->cinematic_trigger > CHUM_STORY_TRIGGER_MATRIX)
            return content_fail(error, error_size,
                                "compiled mission metadata invalid");
    }
    for (index = 0; index < CHUM_AREA_COUNT; ++index) {
        const chum_area *area = game_content_area(index);
        if (!area || !area->id || !area->name || area->entry_x < 0 ||
            area->entry_x >= GAME_WORLD_COLUMNS || area->entry_y < 0 ||
            area->entry_y >= GAME_WORLD_ROWS)
            return content_fail(error, error_size, "compiled area metadata invalid");
        for (row = 0; row < GAME_WORLD_ROWS; ++row)
            if (!area->world[row] ||
                strlen(area->world[row]) != GAME_WORLD_COLUMNS)
                return content_fail(error, error_size, "compiled area dimensions invalid");
    }
    for (index = 0; index < CHUM_BATTLEFIELD_COUNT; ++index) {
        const chum_battlefield *field = game_content_battlefield(index);
        for (row = 0; row < CHUM_BATTLE_ROWS; ++row)
            if (!field || !field->rows[row] ||
                strlen(field->rows[row]) != CHUM_BATTLE_COLUMNS)
                return content_fail(error, error_size, "compiled battlefield invalid");
    }
    for (row = 0; row < CHUM_MATRIX_ROWS; ++row) {
        const char *tiles = game_content_matrix()->rows[row];
        int column;
        if (!tiles || strlen(tiles) != CHUM_MATRIX_COLUMNS)
            return content_fail(error, error_size, "compiled matrix dimensions invalid");
        for (column = 0; column < CHUM_MATRIX_COLUMNS; ++column) {
            if (tiles[column] == 'S') start_count++;
            if (tiles[column] == 'O') objective_count++;
        }
    }
    if (start_count != 1 || objective_count != 1)
        return content_fail(error, error_size, "compiled matrix nodes invalid");
    for (index = 0; index < CHUM_GENERATED_CINEMATIC_COUNT; ++index) {
        const chum_cinematic *cinematic = game_content_cinematic(index);
        size_t caption;
        if (!cinematic || !cinematic->id || !cinematic->image ||
            !cinematic->trigger_text_id || !cinematic->journal_replay_key ||
            !cinematic->title || !cinematic->chapter ||
            !cinematic->story_beat || !cinematic->alt_text ||
            !cinematic->captions || cinematic->caption_count < 1u ||
            cinematic->caption_count > 8u)
            return content_fail(error, error_size,
                                "compiled cinematic metadata invalid");
        for (caption = 0u; caption < cinematic->caption_count; ++caption) {
            const chum_cinematic_caption *page =
                &cinematic->captions[caption];
            size_t line;
            if (!page->speaker || page->line_count < 1u ||
                page->line_count > CHUM_CINEMATIC_CAPTION_LINES)
                return content_fail(error, error_size,
                                    "compiled cinematic caption invalid");
            for (line = 0u; line < page->line_count; ++line)
                if (!page->lines[line])
                    return content_fail(error, error_size,
                                        "compiled cinematic line invalid");
        }
    }
    if (error && error_size) error[0] = '\0';
    return true;
}
