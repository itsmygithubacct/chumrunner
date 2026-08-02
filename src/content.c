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

const chum_site_kit *game_content_site_kit(int index)
{
    return index >= 0 && index < CHUM_SITE_KIT_COUNT ?
           &CHUM_GENERATED_SITE_KITS[index] : NULL;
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

const chum_spell *game_content_spell(int index)
{
    return index >= 0 && index < CHUM_SPELL_COUNT ?
           &CHUM_GENERATED_SPELLS[index] : NULL;
}

const chum_cyberdeck *game_content_cyberdeck(int index)
{
    return index >= 0 && index < CHUM_CYBERDECK_COUNT ?
           &CHUM_GENERATED_CYBERDECKS[index] : NULL;
}

const chum_program_record *game_content_program(int index)
{
    return index >= 0 && index < CHUM_PROGRAM_COUNT ?
           &CHUM_GENERATED_PROGRAMS[index] : NULL;
}

const chum_matrix_file *game_content_matrix_file(int index)
{
    return index >= 0 && index < CHUM_MATRIX_FILE_COUNT ?
           &CHUM_GENERATED_MATRIX_FILES[index] : NULL;
}

const chum_matrix_ice *game_content_matrix_ice(int index)
{
    return index >= 0 && index < CHUM_MATRIX_ICE_COUNT ?
           &CHUM_GENERATED_MATRIX_ICE[index] : NULL;
}

const chum_matrix_objective *game_content_matrix_objective(int index)
{
    return index >= 0 && index < CHUM_MATRIX_OBJECTIVE_COUNT ?
           &CHUM_GENERATED_MATRIX_OBJECTIVES[index] : NULL;
}

const chum_ammo *game_content_ammo(int index)
{
    return index >= 0 && index < CHUM_AMMO_COUNT ?
           &CHUM_GENERATED_AMMO[index] : NULL;
}

const chum_vendor *game_content_vendor(int index)
{
    return index >= 0 && index < CHUM_VENDOR_COUNT ?
           &CHUM_GENERATED_VENDORS[index] : NULL;
}

const chum_faction *game_content_faction(int index)
{
    return index >= 0 && index < CHUM_FACTION_COUNT ?
           &CHUM_GENERATED_FACTIONS[index] : NULL;
}

const chum_runner_ai_profile *game_content_runner_ai_profile(int index)
{
    return index >= 0 && index < CHUM_RUNNER_AI_PROFILE_COUNT ?
           &CHUM_GENERATED_RUNNER_AI_PROFILES[index] : NULL;
}

const chum_recruitable_runner *game_content_recruitable_runner(int index)
{
    return index >= 0 && index < CHUM_RECRUITABLE_RUNNER_COUNT ?
           &CHUM_GENERATED_RECRUITABLE_RUNNERS[index] : NULL;
}

const chum_contact *game_content_contact(int index)
{
    return index >= 0 && index < CHUM_CONTACT_COUNT ?
           &CHUM_GENERATED_CONTACTS[index] : NULL;
}

const chum_clue *game_content_clue(int index)
{
    return index >= 0 && index < CHUM_CLUE_COUNT ?
           &CHUM_GENERATED_CLUES[index] : NULL;
}

const chum_run_family *game_content_run_family(int index)
{
    return index >= 0 && index < CHUM_RUN_FAMILY_COUNT ?
           &CHUM_GENERATED_RUN_FAMILIES[index] : NULL;
}

const chum_run_template *game_content_run_template(int index)
{
    return index >= 0 && index < CHUM_RUN_TEMPLATE_COUNT ?
           &CHUM_GENERATED_RUN_TEMPLATES[index] : NULL;
}

const chum_key_item *game_content_key_item(int index)
{
    return index >= 0 && index < CHUM_KEY_ITEM_COUNT ?
           &CHUM_GENERATED_KEY_ITEMS[index] : NULL;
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

const chum_matrix_system *game_content_matrix_system(int index)
{
    return index >= 0 && index < CHUM_MATRIX_SYSTEM_COUNT ?
           &CHUM_GENERATED_MATRIX_SYSTEMS[index] : NULL;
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
    int area_kind_counts[4] = {0, 0, 0, 0};
    int spell_role_counts[6] = {0, 0, 0, 0, 0, 0};
    int enemy_role_counts[CHUM_ENEMY_ROLE_COUNT] = {0};
    int contact_role_counts[CHUM_CONTACT_ROLE_COUNT] = {0};
    int public_interiors_by_district[CHUM_DISTRICT_COUNT] = {0};
    int hosted_contact_count = 0;
    int contact_visit_discoveries = 0;
    int recruit_player_characters = 0;
    uint32_t enemy_role_tactics[CHUM_ENEMY_ROLE_COUNT] = {0u};
    size_t area_link_count = 0u;
    size_t area_action_count = 0u;
    size_t area_visit_count = 0u;
    size_t contract_opportunity_count = 0u;
    size_t mission_goal_count = 0u;
    uint32_t area_action_verb_mask = 0u;
    uint32_t program_role_mask = 0u;
    uint32_t ice_family_mask = 0u;
    uint32_t objective_kind_mask = 0u;
    uint32_t enemy_kind_mask = 0u;
    uint32_t hosted_contact_mask = 0u;
    uint32_t hosted_role_mask = 0u;
    uint32_t public_service_mask = 0u;
    uint32_t public_vendor_mask = 0u;
    uint32_t site_security_mask = 0u;
    uint32_t recruit_route_mask = 0u;
    uint32_t recruit_contact_mask = 0u;
    if (ARRAY_COUNT(CHUM_GENERATED_AREAS) != CHUM_AREA_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_MISSIONS) != CHUM_MISSION_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_SITE_KITS) != CHUM_SITE_KIT_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_DIALOGUES) != CHUM_DIALOGUE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_INTERLUDES) != CHUM_INTERLUDE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_ITEMS) != CHUM_ITEM_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_EQUIPMENT) != CHUM_EQUIPMENT_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_SPELLS) != CHUM_SPELL_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_CYBERDECKS) != CHUM_CYBERDECK_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_PROGRAMS) != CHUM_PROGRAM_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_MATRIX_FILES) !=
            CHUM_MATRIX_FILE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_MATRIX_ICE) != CHUM_MATRIX_ICE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_MATRIX_OBJECTIVES) !=
            CHUM_MATRIX_OBJECTIVE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_MATRIX_SYSTEMS) !=
            CHUM_MATRIX_SYSTEM_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_AMMO) != CHUM_AMMO_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_VENDORS) != CHUM_VENDOR_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_FACTIONS) != CHUM_FACTION_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_RUNNER_AI_PROFILES) !=
            CHUM_RUNNER_AI_PROFILE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_RECRUITABLE_RUNNERS) !=
            CHUM_RECRUITABLE_RUNNER_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_CONTACTS) != CHUM_CONTACT_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_CLUES) != CHUM_CLUE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_RUN_FAMILIES) != CHUM_RUN_FAMILY_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_RUN_TEMPLATES) !=
            CHUM_RUN_TEMPLATE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_KEY_ITEMS) != CHUM_KEY_ITEM_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_STARTER_ARCHETYPES) !=
            CHUM_STARTER_ARCHETYPE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_ENEMIES) != CHUM_ENEMY_ARCHETYPE_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_BATTLEFIELDS) != CHUM_BATTLEFIELD_COUNT ||
        ARRAY_COUNT(CHUM_GENERATED_CINEMATICS) !=
            CHUM_GENERATED_CINEMATIC_COUNT ||
        CHUM_GENERATED_CINEMATIC_COUNT < 1 ||
        CHUM_GENERATED_CINEMATIC_COUNT > CHUM_CINEMATIC_MAX)
        return content_fail(error, error_size, "compiled content count mismatch");
    for (index = 0; index < CHUM_ITEM_COUNT; ++index) {
        const chum_item *item = game_content_item(index);
        if (!item || !item->id || !item->name ||
            item->power < 1 || item->power > 99 ||
            item->price < 1 || item->price > 9999)
            return content_fail(error, error_size,
                                "compiled item metadata invalid");
    }
    for (index = 0; index < CHUM_AMMO_COUNT; ++index) {
        const chum_ammo *ammo = game_content_ammo(index);
        if (!ammo || !ammo->id || !ammo->name ||
            ammo->price < 1 || ammo->price > 9999 ||
            ammo->bundle < 1 || ammo->bundle > 99)
            return content_fail(error, error_size,
                                "compiled ammunition metadata invalid");
    }
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (!equipment || !equipment->id || !equipment->name ||
            equipment->slot < CHUM_SLOT_WEAPON ||
            equipment->slot > CHUM_SLOT_CYBERWARE ||
            equipment->weapon_role < CHUM_WEAPON_NONE ||
            equipment->weapon_role > CHUM_WEAPON_NONLETHAL ||
            equipment->power < 0 || equipment->power > 99 ||
            equipment->price < 0 || equipment->price > 9999 ||
            equipment->carry_bonus < 0 ||
            equipment->carry_bonus > 4 ||
            equipment->stealth_modifier < -3 ||
            equipment->stealth_modifier > 3)
            return content_fail(error, error_size,
                                "compiled equipment metadata invalid");
        if (equipment->slot == CHUM_SLOT_WEAPON) {
            if (equipment->weapon_role < CHUM_WEAPON_MELEE ||
                equipment->weapon_role > CHUM_WEAPON_NONLETHAL ||
                !game_content_ammo(equipment->ammo_id) ||
                equipment->range < 1 || equipment->range > 20 ||
                equipment->optimal_range < 1 ||
                equipment->optimal_range > equipment->range ||
                equipment->action_cost < 1 ||
                equipment->action_cost > 3 ||
                equipment->accuracy < -9 || equipment->accuracy > 9 ||
                equipment->magazine < 1 || equipment->magazine > 99 ||
                equipment->noise < 0 || equipment->noise > 20)
                return content_fail(error, error_size,
                                    "compiled weapon metadata invalid");
        } else if (equipment->range != 0 ||
                   equipment->weapon_role != CHUM_WEAPON_NONE ||
                   equipment->optimal_range != 0 ||
                   equipment->action_cost != 0 ||
                   equipment->accuracy != 0 ||
                   equipment->magazine != 0 || equipment->noise != 0 ||
                   equipment->ammo_id != -1)
            return content_fail(error, error_size,
                                "compiled non-weapon metadata invalid");
        if (equipment->slot != CHUM_SLOT_ARMOR &&
            (equipment->carry_bonus != 0 ||
             equipment->stealth_modifier != 0))
            return content_fail(error, error_size,
                                "compiled non-armor metadata invalid");
        if (equipment->capacity_cost < 0 ||
            equipment->capacity_cost > 4 ||
            equipment->cyberware_effect < CHUM_CYBERWARE_NONE ||
            equipment->cyberware_effect > CHUM_CYBERWARE_SENSOR ||
            (equipment->slot != CHUM_SLOT_CYBERWARE &&
             (equipment->capacity_cost != 0 ||
              equipment->cyberware_effect != CHUM_CYBERWARE_NONE)) ||
            (equipment->slot == CHUM_SLOT_CYBERWARE &&
             ((equipment->capacity_cost == 0) !=
              (equipment->cyberware_effect == CHUM_CYBERWARE_NONE))))
            return content_fail(error, error_size,
                                "compiled cyberware metadata invalid");
    }
    for (index = 0; index < CHUM_SPELL_COUNT; ++index) {
        const chum_spell *spell = game_content_spell(index);
        if (!spell || !spell->id || !spell->name ||
            spell->role < CHUM_SPELL_OFFENSIVE ||
            spell->role > CHUM_SPELL_MANIPULATION ||
            spell->potency < 1 || spell->potency > 30 ||
            spell->drain < 1 || spell->drain > 12 ||
            spell->range < 0 || spell->range > 12 ||
            ((spell->role == CHUM_SPELL_OFFENSIVE ||
              spell->role == CHUM_SPELL_MANIPULATION) !=
             (spell->range > 0)) ||
            spell->price < 1 || spell->price > 999)
            return content_fail(error, error_size,
                                "compiled spell metadata invalid");
        spell_role_counts[(int)spell->role]++;
    }
    for (index = 0; index < 6; ++index)
        if (spell_role_counts[index] != 3)
            return content_fail(
                error, error_size,
                "compiled spells do not provide three per role");
    for (index = 0; index < CHUM_CYBERDECK_COUNT; ++index) {
        const chum_cyberdeck *deck = game_content_cyberdeck(index);
        if (!deck || !deck->id || !deck->name ||
            deck->tier < 1 || deck->tier > 3 ||
            deck->processing < 1 || deck->processing > 12 ||
            deck->attack < 1 || deck->attack > 12 ||
            deck->memory < 4 || deck->memory > 24 ||
            deck->storage < 4 || deck->storage > 32 ||
            deck->load_speed < 1 || deck->load_speed > 6 ||
            deck->max_condition < 50 || deck->max_condition > 150 ||
            deck->upgrade_slots < 1 || deck->upgrade_slots > 6 ||
            deck->price < 1 || deck->price > 9999)
            return content_fail(error, error_size,
                                "compiled cyberdeck metadata invalid");
    }
    for (index = 0; index < CHUM_PROGRAM_COUNT; ++index) {
        const chum_program_record *program = game_content_program(index);
        if (!program || !program->id || !program->name ||
            program->role < CHUM_PROGRAM_ATTACK ||
            program->role > CHUM_PROGRAM_UTILITY ||
            program->effect != (chum_program_effect)index ||
            program->rating < 1 || program->rating > 12 ||
            program->size < 1 || program->size > 6 ||
            program->load_cost < 1 || program->load_cost > 8 ||
            program->refresh_cost < 1 || program->refresh_cost > 5 ||
            program->minimum_tier < 1 || program->minimum_tier > 3 ||
            program->price < 1 || program->price > 999)
            return content_fail(error, error_size,
                                "compiled program metadata invalid");
        program_role_mask |=
            UINT32_C(1) << (unsigned int)program->role;
    }
    if (program_role_mask !=
        ((UINT32_C(1) << (CHUM_PROGRAM_UTILITY + 1)) - UINT32_C(1)))
        return content_fail(error, error_size,
                            "compiled program roles incomplete");
    for (index = 0; index < CHUM_MATRIX_FILE_COUNT; ++index) {
        const chum_matrix_file *file = game_content_matrix_file(index);
        if (!file || !file->id || !file->name ||
            file->size < 1 || file->size > 8 ||
            file->value < 0 || file->value > 999)
            return content_fail(error, error_size,
                                "compiled matrix-file metadata invalid");
    }
    for (index = 0; index < CHUM_MATRIX_ICE_COUNT; ++index) {
        const chum_matrix_ice *ice = game_content_matrix_ice(index);
        if (!ice || !ice->id || !ice->name ||
            ice->family < CHUM_ICE_PROBE ||
            ice->family > CHUM_ICE_BLACK ||
            ice->integrity < 1 || ice->integrity > 99 ||
            ice->trace < 0 || ice->trace > 30 ||
            ice->deck_damage < 0 || ice->deck_damage > 30 ||
            ice->stun_damage < 0 || ice->stun_damage > 20 ||
            ice->persona_damage < 0 || ice->persona_damage > 30)
            return content_fail(error, error_size,
                                "compiled matrix-ICE metadata invalid");
        ice_family_mask |= UINT32_C(1) << (unsigned int)ice->family;
    }
    if (ice_family_mask !=
        ((UINT32_C(1) << (CHUM_ICE_BLACK + 1)) - UINT32_C(1)))
        return content_fail(error, error_size,
                            "compiled matrix-ICE families incomplete");
    for (index = 0; index < CHUM_MATRIX_OBJECTIVE_COUNT; ++index) {
        const chum_matrix_objective *objective =
            game_content_matrix_objective(index);
        if (!objective || !objective->id || !objective->name ||
            objective->kind < CHUM_MATRIX_RETRIEVE ||
            objective->kind > CHUM_MATRIX_EVADE ||
            objective->required_effect < CHUM_EFFECT_SPOOF ||
            objective->required_effect > CHUM_EFFECT_PURGE ||
            objective->file_id < -1 ||
            objective->file_id >= CHUM_MATRIX_FILE_COUNT ||
            ((objective->kind == CHUM_MATRIX_RETRIEVE) !=
             (objective->file_id >= 0)))
            return content_fail(error, error_size,
                                "compiled matrix-objective metadata invalid");
        objective_kind_mask |=
            UINT32_C(1) << (unsigned int)objective->kind;
    }
    if (objective_kind_mask !=
        ((UINT32_C(1) << (CHUM_MATRIX_EVADE + 1)) - UINT32_C(1)))
        return content_fail(error, error_size,
                            "compiled matrix objectives incomplete");
    for (index = 0; index < CHUM_MATRIX_SYSTEM_COUNT; ++index) {
        const chum_matrix_system *system =
            game_content_matrix_system(index);
        int system_start = 0;
        int system_objective = 0;
        int system_exit = 0;
        if (!system || !system->id || !system->name ||
            !game_content_faction(system->owner_faction_id) ||
            system->tier < 1 || system->tier > 4 ||
            !game_content_matrix_objective(system->objective_id) ||
            system->alert_posture < CHUM_ALERT_UNAWARE ||
            system->alert_posture > CHUM_ALERT_LOCKDOWN)
            return content_fail(error, error_size,
                                "compiled matrix-system metadata invalid");
        for (row = 0; row < CHUM_MATRIX_ROWS; ++row) {
            int column;
            const char *tiles = system->map.rows[row];
            if (!tiles || strlen(tiles) != CHUM_MATRIX_COLUMNS)
                return content_fail(error, error_size,
                                    "compiled matrix-system dimensions invalid");
            for (column = 0; column < CHUM_MATRIX_COLUMNS; ++column) {
                if (!strchr(".#SIOCDGXUE", tiles[column]))
                    return content_fail(error, error_size,
                                        "compiled matrix-system tile invalid");
                if (tiles[column] == 'S') system_start++;
                if (tiles[column] == 'O') system_objective++;
                if (tiles[column] == 'E') system_exit++;
            }
        }
        if (system_start != 1 || system_objective != 1 ||
            system_exit != 1)
            return content_fail(error, error_size,
                                "compiled matrix-system nodes invalid");
    }
    for (index = 0; index < CHUM_VENDOR_COUNT; ++index) {
        const chum_vendor *vendor = game_content_vendor(index);
        uint32_t valid_items =
            (UINT32_C(1) << CHUM_ITEM_COUNT) - UINT32_C(1);
        uint32_t valid_ammo =
            (UINT32_C(1) << CHUM_AMMO_COUNT) - UINT32_C(1);
        uint64_t valid_equipment =
            (UINT64_C(1) << CHUM_EQUIPMENT_COUNT) - UINT64_C(1);
        if (!vendor || !vendor->id || !vendor->name ||
            vendor->policy < CHUM_VENDOR_GENERAL ||
            vendor->policy > CHUM_VENDOR_RESTRICTED ||
            vendor->area_id < 0 ||
            vendor->area_id >= CHUM_DISTRICT_COUNT ||
            vendor->unlock_stage < 0 ||
            vendor->unlock_stage > CHUM_MISSION_COUNT ||
            vendor->markup < 50 || vendor->markup > 200 ||
            vendor->open_hour < 0 || vendor->open_hour >= 24 ||
            vendor->close_hour < 0 || vendor->close_hour >= 24 ||
            ((vendor->policy == CHUM_VENDOR_GENERAL ||
              vendor->policy == CHUM_VENDOR_WEAPONS) &&
             vendor->open_hour != vendor->close_hour) ||
            ((vendor->policy == CHUM_VENDOR_TECHNICAL ||
              vendor->policy == CHUM_VENDOR_MAGICAL ||
              vendor->policy == CHUM_VENDOR_RESTRICTED) &&
             vendor->open_hour == vendor->close_hour) ||
            (vendor->item_mask & ~valid_items) != 0u ||
            (vendor->ammo_mask & ~valid_ammo) != 0u ||
            (vendor->equipment_mask & ~valid_equipment) != 0u)
            return content_fail(error, error_size,
                                "compiled vendor metadata invalid");
    }
    for (index = 0; index < CHUM_FACTION_COUNT; ++index) {
        const chum_faction *faction = game_content_faction(index);
        if (!faction || !faction->id || !faction->name ||
            faction->base_pay < 20 || faction->base_pay > 200 ||
            faction->hostile_below < -10 || faction->hostile_below > -1 ||
            faction->allied_at < 1 || faction->allied_at > 10 ||
            faction->hostile_below >= faction->allied_at)
            return content_fail(error, error_size,
                                "compiled faction metadata invalid");
    }
    for (index = 0; index < CHUM_RUNNER_AI_PROFILE_COUNT; ++index) {
        const chum_runner_ai_profile *profile =
            game_content_runner_ai_profile(index);
        if (!profile || !profile->id || !profile->specialty ||
            profile->default_posture < CHUM_POSTURE_HOLD ||
            profile->default_posture > CHUM_POSTURE_AGGRESSIVE ||
            profile->risk_tolerance < 0 ||
            profile->risk_tolerance > 100 ||
            profile->preferred_range < 1 ||
            profile->preferred_range > 12 ||
            profile->retreat_rule < CHUM_RETREAT_HEALTH ||
            profile->retreat_rule > CHUM_RETREAT_ISOLATION ||
            profile->retreat_hp_percent < 1 ||
            profile->retreat_hp_percent > 90)
            return content_fail(
                error, error_size,
                "compiled runner AI profile metadata invalid");
    }
    for (index = 0; index < CHUM_RUN_FAMILY_COUNT; ++index) {
        const chum_run_family *family = game_content_run_family(index);
        int trigger;
        uint32_t valid_objectives =
            CHUM_OBJECTIVE_ARRIVE | CHUM_OBJECTIVE_COMBAT |
            CHUM_OBJECTIVE_MATRIX | CHUM_OBJECTIVE_PACKAGE |
            CHUM_OBJECTIVE_PROTECT | CHUM_OBJECTIVE_EXTRACT;
        if (!family || !family->id || !family->name || !family->objective ||
            !family->optional_objective ||
            family->base_reward < 20 || family->base_reward > 500 ||
            family->base_risk < 1 || family->base_risk > 8 ||
            (family->objective_mask & CHUM_OBJECTIVE_ARRIVE) == 0u ||
            (family->objective_mask & ~valid_objectives) != 0u ||
            family->optional_objective_mask !=
                CHUM_OBJECTIVE_OPPORTUNITY ||
            (family->objective_mask &
             family->optional_objective_mask) != 0u)
            return content_fail(error, error_size,
                                "compiled run-family metadata invalid");
        if (family->goal_texts[CHUM_GOAL_TRIGGER_BRIEFING] != NULL)
            return content_fail(error, error_size,
                                "compiled run-family briefing goal invalid");
        for (trigger = (int)CHUM_GOAL_TRIGGER_ARRIVE;
             trigger < (int)CHUM_GOAL_TRIGGER_COUNT; ++trigger) {
            uint32_t objective = game_goal_trigger_objective(
                (chum_goal_trigger)trigger);
            bool expected =
                ((family->objective_mask |
                  family->optional_objective_mask) & objective) != 0u;
            if ((family->goal_texts[trigger] != NULL) != expected)
                return content_fail(
                    error, error_size,
                    "compiled run-family goal coverage invalid");
        }
    }
    {
        int family_counts[CHUM_RUN_FAMILY_COUNT] = {0};
        uint32_t approach_masks[CHUM_RUN_FAMILY_COUNT] = {0u};
        for (index = 0; index < CHUM_RUN_TEMPLATE_COUNT; ++index) {
            const chum_run_template *template =
                game_content_run_template(index);
            if (!template || !template->id || !template->name ||
                !template->objective || !template->optional_objective ||
                !game_content_run_family(template->family_id) ||
                template->family_id !=
                    index / CHUM_RUN_TEMPLATE_VARIANTS ||
                template->approach < CHUM_RUN_APPROACH_DISCREET ||
                template->approach > CHUM_RUN_APPROACH_CONTESTED ||
                template->reward_delta < -50 ||
                template->reward_delta > 100 ||
                template->risk_delta < -2 ||
                template->risk_delta > 3 ||
                template->opposition_delta < -1 ||
                template->opposition_delta > 2 ||
                template->deadline_delta < -8 ||
                template->deadline_delta > 12 ||
                template->quiet_bonus_percent < 0 ||
                template->quiet_bonus_percent > 25 ||
                template->collateral_pay_percent < 25 ||
                template->collateral_pay_percent > 75 ||
                template->optional_bonus_percent < 5 ||
                template->optional_bonus_percent > 25)
                return content_fail(
                    error, error_size,
                    "compiled run-template metadata invalid");
            family_counts[template->family_id]++;
            approach_masks[template->family_id] |=
                UINT32_C(1) << (unsigned int)template->approach;
        }
        for (index = 0; index < CHUM_RUN_FAMILY_COUNT; ++index)
            if (family_counts[index] != CHUM_RUN_TEMPLATE_VARIANTS ||
                approach_masks[index] !=
                    (UINT32_C(1) << CHUM_RUN_TEMPLATE_VARIANTS) -
                        UINT32_C(1))
                return content_fail(
                    error, error_size,
                    "compiled run-template coverage is incomplete");
    }
    for (index = 0; index < CHUM_CONTACT_COUNT; ++index) {
        const chum_contact *contact = game_content_contact(index);
        uint32_t valid_families =
            (UINT32_C(1) << CHUM_RUN_FAMILY_COUNT) - UINT32_C(1);
        if (!contact || !contact->id || !contact->name ||
            contact->kind < CHUM_CONTACT_BROKER ||
            contact->kind > CHUM_CONTACT_LEAD ||
            contact->role < CHUM_CONTACT_ROLE_BROKER ||
            contact->role > CHUM_CONTACT_ROLE_INFORMATION ||
            ((contact->kind == CHUM_CONTACT_RUNNER) !=
             (contact->role == CHUM_CONTACT_ROLE_RUNNER)) ||
            !game_content_faction(contact->faction_id) ||
            !game_content_area(contact->area_id) ||
            contact->minimum_reputation < -10 ||
            contact->minimum_reputation > 10 ||
            (contact->family_mask & ~valid_families) != 0u ||
            (contact->kind == CHUM_CONTACT_RUNNER &&
             !game_content_runner_ai_profile(contact->ai_profile_id)) ||
            (contact->kind != CHUM_CONTACT_RUNNER &&
             contact->ai_profile_id != -1))
            return content_fail(error, error_size,
                                "compiled contact metadata invalid");
        contact_role_counts[(int)contact->role]++;
        if (contact->discover_on_visit)
            contact_visit_discoveries++;
    }
    for (index = 0; index < CHUM_CONTACT_ROLE_COUNT; ++index)
        if (contact_role_counts[index] == 0)
            return content_fail(
                error, error_size,
                "compiled contact role coverage is incomplete");
    if (contact_visit_discoveries != 19)
        return content_fail(
            error, error_size,
            "compiled contact discovery coverage is incomplete");
    for (index = 0; index < CHUM_CLUE_COUNT; ++index) {
        const chum_clue *clue = game_content_clue(index);
        if (!clue || !clue->id || !clue->title || !clue->summary ||
            !clue->use ||
            !game_content_contact(clue->source_contact_id) ||
            !game_content_contact(clue->contact_id) ||
            !game_content_area(clue->unlock_area))
            return content_fail(error, error_size,
                                "compiled clue metadata invalid");
    }
    for (index = 0; index < CHUM_KEY_ITEM_COUNT; ++index) {
        const chum_key_item *key_item = game_content_key_item(index);
        if (!key_item || !key_item->id || !key_item->name ||
            !key_item->summary)
            return content_fail(error, error_size,
                                "compiled key-item metadata invalid");
    }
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
                CHUM_SLOT_CYBERWARE ||
            !game_content_runner_ai_profile(archetype->ai_profile_id))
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
    for (index = 0; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index) {
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(index);
        const chum_contact *contact;
        int value;
        uint32_t contact_bit;
        if (!runner || !runner->id || !runner->name ||
            !runner->specialty || !runner->summary ||
            !runner->preferred_tactics || !runner->low_tide_callback ||
            runner->route < CHUM_RECRUIT_ROUTE_PHYSICAL ||
            runner->route >= CHUM_RECRUIT_ROUTE_COUNT ||
            !(contact = game_content_contact(runner->contact_id)) ||
            contact->kind != CHUM_CONTACT_RUNNER ||
            contact->ai_profile_id != runner->ai_profile_id ||
            !game_content_runner_ai_profile(runner->ai_profile_id) ||
            runner->unlock_stage < 0 ||
            runner->unlock_stage >= CHUM_MISSION_COUNT ||
            !game_content_equipment(runner->weapon_id) ||
            game_content_equipment(runner->weapon_id)->slot !=
                CHUM_SLOT_WEAPON ||
            !game_content_equipment(runner->armor_id) ||
            game_content_equipment(runner->armor_id)->slot !=
                CHUM_SLOT_ARMOR ||
            !game_content_equipment(runner->cyberware_id) ||
            game_content_equipment(runner->cyberware_id)->slot !=
                CHUM_SLOT_CYBERWARE ||
            runner->loyalty < 1 || runner->loyalty > 10 ||
            runner->availability < 1 || runner->availability > 100 ||
            runner->fee < 0 || runner->fee > 999)
            return content_fail(error, error_size,
                                "compiled recruitable runner invalid");
        contact_bit = UINT32_C(1) << (unsigned int)runner->contact_id;
        if ((recruit_contact_mask & contact_bit) != 0u)
            return content_fail(error, error_size,
                                "recruitable runner contact is duplicated");
        recruit_contact_mask |= contact_bit;
        recruit_route_mask |=
            UINT32_C(1) << (unsigned int)runner->route;
        recruit_player_characters += (int)runner->player_character;
        for (value = 0; value < CHUM_ATTRIBUTE_COUNT; ++value)
            if (runner->attributes[value] < 1 ||
                runner->attributes[value] > 8)
                return content_fail(error, error_size,
                                    "recruit attribute out of range");
        for (value = 0; value < CHUM_SKILL_COUNT; ++value)
            if (runner->skills[value] < 0 ||
                runner->skills[value] > 8)
                return content_fail(error, error_size,
                                    "recruit skill out of range");
    }
    if (recruit_player_characters != 1 ||
        !game_content_recruitable_runner(0)->player_character ||
        recruit_route_mask !=
            (UINT32_C(1) << CHUM_RECRUIT_ROUTE_COUNT) - UINT32_C(1))
        return content_fail(
            error, error_size,
            "recruitable runner coverage is incomplete");
    for (index = 0; index < CHUM_ENEMY_ARCHETYPE_COUNT; ++index) {
        const chum_enemy_archetype *enemy = game_content_enemy(index);
        if (!enemy || !enemy->id || !enemy->name ||
            enemy->hp < 1 || enemy->hp > 999 ||
            enemy->armor < 0 || enemy->armor > 99 ||
            enemy->damage < 1 || enemy->damage > 99 ||
            enemy->range < 1 || enemy->range > 20 ||
            enemy->preferred_range < 1 ||
            enemy->preferred_range > enemy->range ||
            enemy->perception < 1 || enemy->perception > 30 ||
            enemy->morale < 1 || enemy->morale > 100 ||
            enemy->visual_row < 0 ||
            enemy->visual_row >= CHUM_ENEMY_VISUAL_COUNT ||
            enemy->ai < CHUM_AI_ASSAULT ||
            enemy->ai > CHUM_AI_MATRIX_LINKED ||
            enemy->kind < CHUM_ENEMY_HUMAN ||
            enemy->kind > CHUM_ENEMY_MATRIX_LINKED ||
            enemy->tactic < CHUM_ENEMY_PRESSURE ||
            enemy->tactic > CHUM_ENEMY_OPPORTUNIST)
            return content_fail(error, error_size,
                                "compiled enemy metadata invalid");
        enemy_role_counts[(int)enemy->ai]++;
        enemy_role_tactics[(int)enemy->ai] |=
            UINT32_C(1) << (unsigned int)enemy->tactic;
        enemy_kind_mask |=
            UINT32_C(1) << (unsigned int)enemy->kind;
    }
    for (index = 0; index < CHUM_ENEMY_ROLE_COUNT; ++index)
        if (enemy_role_counts[index] != 3 ||
            enemy_role_tactics[index] !=
                (UINT32_C(1) << CHUM_ENEMY_TACTIC_COUNT) - UINT32_C(1))
            return content_fail(
                error, error_size,
                "compiled enemy role variants are incomplete");
    if (enemy_kind_mask !=
        (UINT32_C(1) << CHUM_ENEMY_KIND_COUNT) - UINT32_C(1))
        return content_fail(
            error, error_size,
            "compiled enemy setting-kind coverage is incomplete");
    for (index = 0; index < CHUM_DIALOGUE_COUNT; ++index) {
        const chum_dialogue *dialogue = game_content_dialogue(index);
        const chum_mission *mission = game_content_mission(index);
        const chum_run_family *mission_family =
            mission ? game_content_run_family((int)mission->family) : NULL;
        size_t choice_index;
        bool unconditional_visible = false;
        if (!dialogue || !mission_family ||
            !dialogue->id || !dialogue->speaker ||
            !dialogue->prompt || strlen(dialogue->prompt) > 64u ||
            dialogue->area_id < 0 ||
            dialogue->area_id >= CHUM_DISTRICT_COUNT ||
            !dialogue->choices ||
            dialogue->choice_count < 2u ||
            dialogue->choice_count > CHUM_DIALOGUE_CHOICE_MAX ||
            (dialogue->choice_count == CHUM_DIALOGUE_CHOICE_MAX &&
             index != CHUM_DIALOGUE_COUNT - 1))
            return content_fail(error, error_size,
                                "compiled dialogue metadata invalid");
        for (choice_index = 0u;
             choice_index < dialogue->choice_count; ++choice_index) {
            const chum_dialogue_choice *choice =
                &dialogue->choices[choice_index];
            if (!choice->label || !choice->result ||
                choice->skill < -1 || choice->skill >= CHUM_SKILL_COUNT ||
                choice->difficulty < 0 || choice->difficulty > 30 ||
                ((choice->skill < 0) != (choice->difficulty == 0)) ||
                choice->credit_delta < -999 ||
                choice->credit_delta > 999 ||
                (choice->required_clue >= 0 &&
                 !game_content_clue(choice->required_clue)) ||
                (choice->required_key_item >= 0 &&
                 !game_content_key_item(choice->required_key_item)) ||
                (choice->consume_key_item &&
                 choice->required_key_item < 0) ||
                (choice->grant_key_item >= 0 &&
                 !game_content_key_item(choice->grant_key_item)) ||
                (choice->grant_clue >= 0 &&
                 !game_content_clue(choice->grant_clue)) ||
                (choice->grant_contact >= 0 &&
                 !game_content_contact(choice->grant_contact)) ||
                choice->required_dialogue >= index ||
                (choice->required_dialogue >= 0 &&
                 (!game_content_dialogue(choice->required_dialogue) ||
                  choice->required_choice < 0 ||
                  (size_t)choice->required_choice >=
                      game_content_dialogue(
                          choice->required_dialogue)->choice_count)) ||
                (choice->required_dialogue < 0 &&
                 choice->required_choice != -1) ||
                choice->attribute < -1 ||
                choice->attribute >= CHUM_ATTRIBUTE_COUNT ||
                choice->attribute_difficulty < 0 ||
                choice->attribute_difficulty > 8 ||
                ((choice->attribute < 0) !=
                 (choice->attribute_difficulty == 0)) ||
                choice->required_runner < -1 ||
                choice->required_runner >=
                    CHUM_RECRUITABLE_RUNNER_COUNT ||
                choice->runner_requirement < CHUM_RUNNER_REQUIRE_NONE ||
                choice->runner_requirement >
                    CHUM_RUNNER_REQUIRE_SURVIVING ||
                ((choice->required_runner < 0) !=
                 (choice->runner_requirement ==
                  CHUM_RUNNER_REQUIRE_NONE)) ||
                choice->required_mission < -1 ||
                choice->required_mission >= CHUM_MISSION_COUNT ||
                choice->mission_requirement <
                    CHUM_MISSION_REQUIRE_NONE ||
                choice->mission_requirement >
                    CHUM_MISSION_REQUIRE_MATRIX ||
                ((choice->required_mission < 0) !=
                 (choice->mission_requirement ==
                  CHUM_MISSION_REQUIRE_NONE)) ||
                choice->route_requirement < CHUM_ROUTE_REQUIRE_NONE ||
                choice->route_requirement > CHUM_ROUTE_REQUIRE_ESCAPED ||
                choice->minimum_faction < -1 ||
                choice->minimum_faction >= CHUM_FACTION_COUNT ||
                choice->minimum_faction_reputation < -10 ||
                choice->minimum_faction_reputation > 10 ||
                (choice->minimum_faction < 0 &&
                 choice->minimum_faction_reputation != 0) ||
                (choice->hide_when_unavailable &&
                 choice->skill < 0 && choice->attribute < 0 &&
                 choice->credit_delta >= 0 &&
                 choice->required_clue < 0 &&
                 choice->required_key_item < 0 &&
                 choice->required_dialogue < 0 &&
                 choice->required_runner < 0 &&
                 choice->required_mission < 0 &&
                 choice->route_requirement == CHUM_ROUTE_REQUIRE_NONE &&
                 choice->minimum_faction < 0 &&
                 !choice->requires_optional_objective &&
                 !choice->requires_alarm_history) ||
                (choice->faction_id >= 0 &&
                 !game_content_faction(choice->faction_id)) ||
                choice->faction_reputation < -5 ||
                choice->faction_reputation > 5 ||
                ((choice->faction_id < 0) !=
                 (choice->faction_reputation == 0)) ||
                (choice->contact_id >= 0 &&
                 !game_content_contact(choice->contact_id)) ||
                choice->contact_reputation < -5 ||
                choice->contact_reputation > 5 ||
                ((choice->contact_id < 0) !=
                 (choice->contact_reputation == 0)) ||
                choice->loyalty_crew < -1 ||
                choice->loyalty_crew >= CHUM_CREW_COUNT ||
                choice->loyalty_delta < -5 ||
                choice->loyalty_delta > 5 ||
                ((choice->loyalty_crew < 0) !=
                 (choice->loyalty_delta == 0)) ||
                (choice->outcome != CHUM_OUTCOME_QUIET &&
                 choice->outcome != CHUM_OUTCOME_LOUD &&
                 choice->outcome != CHUM_OUTCOME_ALTERNATE) ||
                (choice->outcome == CHUM_OUTCOME_QUIET &&
                 !mission_family->quiet_outcome) ||
                (choice->outcome == CHUM_OUTCOME_ALTERNATE &&
                 !mission_family->alternate_outcome))
                return content_fail(
                    error, error_size,
                    "compiled dialogue choice metadata invalid");
            if (choice->skill < 0 && choice->attribute < 0 &&
                choice->credit_delta >= 0 &&
                choice->required_clue < 0 &&
                choice->required_key_item < 0 &&
                choice->required_dialogue < 0 &&
                choice->required_runner < 0 &&
                choice->required_mission < 0 &&
                choice->route_requirement == CHUM_ROUTE_REQUIRE_NONE &&
                choice->minimum_faction < 0 &&
                !choice->requires_optional_objective &&
                !choice->requires_alarm_history &&
                !choice->hide_when_unavailable)
                unconditional_visible = true;
        }
        if (!unconditional_visible)
            return content_fail(
                error, error_size,
                "compiled dialogue has no visible fallback");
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
        const chum_run_family *family;
        uint32_t goal_objectives = 0u;
        uint32_t expected_goal_objectives;
        size_t goal_index;
        if (!mission || !mission->id || !mission->name || !mission->brief ||
            !mission->objective || !mission->matrix_success ||
            mission->target_area < 0 ||
            mission->target_area >= CHUM_DISTRICT_COUNT ||
            mission->reward < 1 ||
            !game_content_cinematic(mission->cinematic_id) ||
            mission->cinematic_trigger < CHUM_STORY_TRIGGER_COMPLETION ||
            mission->cinematic_trigger > CHUM_STORY_TRIGGER_MATRIX ||
            !game_content_run_family((int)mission->family) ||
            !game_content_contact(mission->employer_contact_id) ||
            !game_content_faction(mission->faction_id) ||
            !game_content_matrix_system(mission->matrix_system_id) ||
            mission->risk < 1 || mission->risk > 10 ||
            mission->deadline_hours < 1 || mission->deadline_hours > 96)
            return content_fail(error, error_size,
                                "compiled mission metadata invalid");
        family = game_content_run_family((int)mission->family);
        expected_goal_objectives =
            family->objective_mask | CHUM_OBJECTIVE_EXTRACT;
        if (!mission->goals || mission->goal_count < 2u ||
            mission->goal_count > CHUM_CONTRACT_GOAL_MAX)
            return content_fail(error, error_size,
                                "compiled mission goal count invalid");
        for (goal_index = 0u; goal_index < mission->goal_count;
             ++goal_index) {
            const chum_mission_goal *goal = &mission->goals[goal_index];
            uint32_t objective;
            int earlier_mission;
            size_t earlier_goal;
            if (!goal->id || !goal->text ||
                goal->trigger < CHUM_GOAL_TRIGGER_BRIEFING ||
                goal->trigger >= CHUM_GOAL_TRIGGER_COUNT ||
                (goal_index == 0u &&
                 (goal->trigger != CHUM_GOAL_TRIGGER_BRIEFING ||
                  goal->reveal_after != -1)) ||
                (goal_index > 0u &&
                 (goal->trigger == CHUM_GOAL_TRIGGER_BRIEFING ||
                  goal->reveal_after != (int)goal_index - 1)))
                return content_fail(error, error_size,
                                    "compiled mission goal metadata invalid");
            objective = game_goal_trigger_objective(goal->trigger);
            if (goal_index > 0u &&
                (objective == 0u ||
                 (expected_goal_objectives & objective) == 0u ||
                 (goal_objectives & objective) != 0u))
                return content_fail(error, error_size,
                                    "compiled mission goal trigger invalid");
            goal_objectives |= objective;
            for (earlier_mission = 0; earlier_mission <= index;
                 ++earlier_mission) {
                const chum_mission *other =
                    game_content_mission(earlier_mission);
                size_t limit = earlier_mission == index ?
                    goal_index : other->goal_count;
                for (earlier_goal = 0u; earlier_goal < limit;
                     ++earlier_goal)
                    if (strcmp(
                            goal->id,
                            other->goals[earlier_goal].id) == 0)
                        return content_fail(
                            error, error_size,
                            "compiled mission goal ids are not unique");
            }
        }
        if (goal_objectives != expected_goal_objectives)
            return content_fail(error, error_size,
                                "compiled mission goal coverage invalid");
        mission_goal_count += mission->goal_count;
    }
    if (mission_goal_count != CHUM_MISSION_GOAL_COUNT)
        return content_fail(error, error_size,
                            "compiled mission goal total invalid");
    for (index = 0; index < CHUM_AREA_COUNT; ++index) {
        const chum_area *area = game_content_area(index);
        if (!area || !area->id || !area->name || area->entry_x < 0 ||
            area->entry_x >= GAME_WORLD_COLUMNS || area->entry_y < 0 ||
            area->entry_y >= GAME_WORLD_ROWS ||
            area->kind < CHUM_AREA_EXTERIOR ||
            area->kind > CHUM_AREA_MISSION_INSTANCE ||
            area->district_id < 0 ||
            area->district_id >= CHUM_DISTRICT_COUNT ||
            !area->actions || area->action_count == 0u ||
            !area->links || area->link_count == 0u ||
            ((area->kind == CHUM_AREA_EXTERIOR) !=
             (area->district_id == index)))
            return content_fail(error, error_size, "compiled area metadata invalid");
        if ((area->service_mask &
             ~((UINT32_C(1) << CHUM_SERVICE_COUNT) - UINT32_C(1))) != 0u)
            return content_fail(
                error, error_size,
                "compiled public service mask invalid");
        if (area->kind == CHUM_AREA_PUBLIC_INTERIOR) {
            const chum_contact *host =
                game_content_contact(area->host_contact_id);
            const chum_vendor *vendor =
                game_content_vendor(area->vendor_id);
            uint32_t host_bit;
            if (!host || host->area_id != area->district_id ||
                (area->vendor_id >= 0 &&
                 (!vendor || vendor->area_id != area->district_id)))
                return content_fail(
                    error, error_size,
                    "compiled public interior metadata invalid");
            host_bit =
                UINT32_C(1) << (unsigned int)area->host_contact_id;
            if ((hosted_contact_mask & host_bit) != 0u)
                return content_fail(
                    error, error_size,
                    "compiled public interior host duplicated");
            hosted_contact_mask |= host_bit;
            hosted_contact_count++;
            hosted_role_mask |=
                UINT32_C(1) << (unsigned int)host->role;
            public_service_mask |= area->service_mask;
            if (vendor)
                public_vendor_mask |=
                    UINT32_C(1) << (unsigned int)area->vendor_id;
            public_interiors_by_district[area->district_id]++;
        } else if (area->service_mask != 0u ||
                   area->vendor_id != -1 ||
                   area->host_contact_id != -1) {
            return content_fail(
                error, error_size,
                "compiled non-public interior metadata invalid");
        }
        area_kind_counts[(int)area->kind]++;
        area_link_count += area->link_count;
        area_action_count += area->action_count;
        for (row = 0; row < GAME_WORLD_ROWS; ++row)
            if (!area->world[row] ||
                strlen(area->world[row]) != GAME_WORLD_COLUMNS)
                return content_fail(error, error_size, "compiled area dimensions invalid");
        {
            size_t action_index;
            size_t area_opportunity_count = 0u;
            size_t contact_action_count = 0u;
            size_t service_action_count = 0u;
            size_t vendor_action_count = 0u;
            size_t operational_action_count = 0u;
            for (action_index = 0u;
                 action_index < area->action_count; ++action_index) {
                const chum_area_action *action =
                    &area->actions[action_index];
                char tile;
                bool compatible = false;
                if (!action->id || !action->message ||
                    action->verb < CHUM_AREA_VERB_INSPECT ||
                    action->verb > CHUM_AREA_VERB_CONTEXT ||
                    action->trigger < CHUM_AREA_TRIGGER_ACTION ||
                    action->trigger > CHUM_AREA_TRIGGER_STEP ||
                    action->effect < CHUM_AREA_EFFECT_MESSAGE ||
                    action->effect > CHUM_AREA_EFFECT_CONTACT ||
                    action->x < 0 ||
                    action->x >= GAME_WORLD_COLUMNS ||
                    action->y < 0 ||
                    action->y >= GAME_WORLD_ROWS ||
                    action->range < 0 || action->range > 1)
                    return content_fail(
                        error, error_size,
                        "compiled area action metadata invalid");
                if (action->verb == CHUM_AREA_VERB_INSPECT)
                    compatible =
                        action->effect == CHUM_AREA_EFFECT_MESSAGE;
                else if (action->verb == CHUM_AREA_VERB_CONVERSE)
                    compatible =
                        action->effect == CHUM_AREA_EFFECT_DIALOGUE ||
                        action->effect == CHUM_AREA_EFFECT_CONTACT;
                else if (action->verb == CHUM_AREA_VERB_USE)
                    compatible =
                        action->effect == CHUM_AREA_EFFECT_SAFEHOUSE ||
                        action->effect == CHUM_AREA_EFFECT_TRANSIT ||
                        action->effect == CHUM_AREA_EFFECT_MATRIX ||
                        action->effect == CHUM_AREA_EFFECT_SERVICE ||
                        action->effect == CHUM_AREA_EFFECT_VENDOR;
                else if (action->verb == CHUM_AREA_VERB_ENTER ||
                         action->verb == CHUM_AREA_VERB_LEAVE)
                    compatible =
                        action->effect == CHUM_AREA_EFFECT_TRAVEL;
                else if (action->verb == CHUM_AREA_VERB_CONTEXT)
                    compatible =
                        action->effect == CHUM_AREA_EFFECT_OBJECTIVE ||
                        action->effect == CHUM_AREA_EFFECT_EXTRACTION;
                if (!compatible ||
                    action->trigger !=
                        (action->verb <= CHUM_AREA_VERB_USE ?
                         CHUM_AREA_TRIGGER_ACTION :
                         CHUM_AREA_TRIGGER_STEP) ||
                    action->range !=
                        (action->verb == CHUM_AREA_VERB_CONVERSE ? 1 : 0))
                    return content_fail(
                        error, error_size,
                        "compiled area action contract invalid");
                if (action->contract_opportunity) {
                    if (area->kind != CHUM_AREA_EXTERIOR ||
                        action->verb != CHUM_AREA_VERB_INSPECT ||
                        action->effect != CHUM_AREA_EFFECT_MESSAGE ||
                        action->trigger != CHUM_AREA_TRIGGER_ACTION)
                        return content_fail(
                            error, error_size,
                            "compiled contract opportunity invalid");
                    area_opportunity_count++;
                    contract_opportunity_count++;
                }
                if (action->effect == CHUM_AREA_EFFECT_CONTACT)
                    contact_action_count++;
                if (action->effect == CHUM_AREA_EFFECT_SERVICE)
                    service_action_count++;
                if (action->effect == CHUM_AREA_EFFECT_VENDOR)
                    vendor_action_count++;
                if (action->effect == CHUM_AREA_EFFECT_SAFEHOUSE ||
                    action->effect == CHUM_AREA_EFFECT_SERVICE ||
                    action->effect == CHUM_AREA_EFFECT_VENDOR ||
                    action->effect == CHUM_AREA_EFFECT_MATRIX)
                    operational_action_count++;
                if (action->effect == CHUM_AREA_EFFECT_DIALOGUE) {
                    const chum_dialogue *dialogue =
                        game_content_dialogue(action->target_id);
                    if (!dialogue || dialogue->area_id != index)
                        return content_fail(
                            error, error_size,
                            "compiled area dialogue action invalid");
                } else if (action->effect == CHUM_AREA_EFFECT_TRAVEL) {
                    if (!game_content_area(action->target_id))
                        return content_fail(
                            error, error_size,
                            "compiled area travel action invalid");
                } else if (action->target_id != -1) {
                    return content_fail(
                        error, error_size,
                        "compiled area action target invalid");
                }
                tile = area->world[action->y][action->x];
                if ((action->effect == CHUM_AREA_EFFECT_MESSAGE &&
                     tile != 'c') ||
                    (action->effect == CHUM_AREA_EFFECT_DIALOGUE &&
                     tile != 'N') ||
                    (action->effect == CHUM_AREA_EFFECT_CONTACT &&
                     tile != 'N') ||
                    (action->effect == CHUM_AREA_EFFECT_SAFEHOUSE &&
                     tile != 'P') ||
                    (action->effect == CHUM_AREA_EFFECT_MATRIX &&
                     tile != 'T') ||
                    (action->effect == CHUM_AREA_EFFECT_SERVICE &&
                     tile != 'S') ||
                    (action->effect == CHUM_AREA_EFFECT_VENDOR &&
                     tile != 'V') ||
                    (action->effect == CHUM_AREA_EFFECT_TRAVEL &&
                     !strchr("<>I", tile)) ||
                    (action->effect == CHUM_AREA_EFFECT_OBJECTIVE &&
                     tile != 'J') ||
                    (action->effect == CHUM_AREA_EFFECT_EXTRACTION &&
                     tile != 'E') ||
                    (action->effect == CHUM_AREA_EFFECT_TRANSIT &&
                     (area->kind != CHUM_AREA_EXTERIOR ||
                      action->x != area->entry_x ||
                      action->y != area->entry_y)) ||
                    (action->effect == CHUM_AREA_EFFECT_SAFEHOUSE &&
                     area->district_id != 0) ||
                    (action->effect == CHUM_AREA_EFFECT_CONTACT &&
                     area->kind != CHUM_AREA_PUBLIC_INTERIOR) ||
                    (action->effect == CHUM_AREA_EFFECT_SERVICE &&
                     (area->kind != CHUM_AREA_PUBLIC_INTERIOR ||
                      area->service_mask == 0u)) ||
                    (action->effect == CHUM_AREA_EFFECT_VENDOR &&
                     (area->kind != CHUM_AREA_PUBLIC_INTERIOR ||
                      area->vendor_id < 0)))
                    return content_fail(
                        error, error_size,
                        "compiled area action position invalid");
                area_action_verb_mask |=
                    UINT32_C(1) << (unsigned int)action->verb;
            }
            if (area_opportunity_count !=
                (area->kind == CHUM_AREA_EXTERIOR ? 1u : 0u))
                return content_fail(
                    error, error_size,
                    "compiled contract opportunity coverage invalid");
            if (area->kind == CHUM_AREA_PUBLIC_INTERIOR) {
                if (contact_action_count != 1u ||
                    service_action_count !=
                        (area->service_mask != 0u ? 1u : 0u) ||
                    vendor_action_count !=
                        (area->vendor_id >= 0 ? 1u : 0u) ||
                    operational_action_count == 0u)
                    return content_fail(
                        error, error_size,
                        "compiled public interior action coverage invalid");
                for (action_index = 0u;
                     action_index < area->action_count; ++action_index)
                    if (area->actions[action_index].effect ==
                        CHUM_AREA_EFFECT_SAFEHOUSE)
                        public_service_mask |=
                            ((UINT32_C(1) << CHUM_SERVICE_COUNT) -
                             UINT32_C(1)) &
                            ~((UINT32_C(1) <<
                               CHUM_SERVICE_TRANSIT_FORWARD) |
                              (UINT32_C(1) <<
                               CHUM_SERVICE_TRANSIT_BACK));
            }
        }
        {
            size_t visit_index;
            if ((area->visit_count == 0u) != (area->visits == NULL) ||
                area->visit_count > CHUM_AREA_VISIT_MAX_PER_AREA)
                return content_fail(
                    error, error_size,
                    "compiled area visit collection invalid");
            for (visit_index = 0u;
                 visit_index < area->visit_count; ++visit_index) {
                const chum_area_visit *visit =
                    &area->visits[visit_index];
                size_t earlier_visit;
                size_t message_index;
                if (!visit->id || visit->id[0] == '\0' ||
                    visit->minimum_stage < 0 ||
                    visit->minimum_stage > visit->maximum_stage ||
                    visit->maximum_stage > CHUM_MISSION_COUNT ||
                    visit->presentation <
                        CHUM_AREA_VISIT_PRESENTATION_BASELINE ||
                    visit->presentation >=
                        CHUM_AREA_VISIT_PRESENTATION_COUNT ||
                    (visit->population_mask &
                     ~CHUM_AREA_VISIT_POPULATION_MAX) != 0u ||
                    ((visit->action_message_count == 0u) !=
                     (visit->action_messages == NULL)) ||
                    visit->action_message_count >
                        CHUM_AREA_VISIT_ACTION_MESSAGE_MAX ||
                    visit->action_message_count > area->action_count)
                    return content_fail(
                        error, error_size,
                        "compiled area visit metadata invalid");
                if (visit->required_dialogue < 0) {
                    if (visit->required_dialogue != -1 ||
                        visit->required_choice != -1)
                        return content_fail(
                            error, error_size,
                            "compiled area visit condition invalid");
                } else {
                    const chum_dialogue *dialogue =
                        game_content_dialogue(
                            visit->required_dialogue);
                    if (!dialogue ||
                        visit->required_choice < 0 ||
                        (size_t)visit->required_choice >=
                            dialogue->choice_count)
                        return content_fail(
                            error, error_size,
                            "compiled area visit condition invalid");
                }
                for (earlier_visit = 0u;
                     earlier_visit < visit_index; ++earlier_visit) {
                    const chum_area_visit *earlier =
                        &area->visits[earlier_visit];
                    if (strcmp(visit->id, earlier->id) == 0 ||
                        (visit->minimum_stage ==
                             earlier->minimum_stage &&
                         visit->maximum_stage ==
                             earlier->maximum_stage &&
                         visit->required_dialogue ==
                             earlier->required_dialogue &&
                         visit->required_choice ==
                             earlier->required_choice))
                        return content_fail(
                            error, error_size,
                            "compiled area visit records overlap");
                }
                for (message_index = 0u;
                     message_index < visit->action_message_count;
                     ++message_index) {
                    const chum_area_visit_action_message *message =
                        &visit->action_messages[message_index];
                    size_t earlier_message;
                    if (message->action_index < 0 ||
                        (size_t)message->action_index >=
                            area->action_count ||
                        !message->message ||
                        message->message[0] == '\0' ||
                        strlen(message->message) > 95u)
                        return content_fail(
                            error, error_size,
                            "compiled area visit action message invalid");
                    for (earlier_message = 0u;
                         earlier_message < message_index;
                         ++earlier_message)
                        if (visit->action_messages[earlier_message]
                                .action_index ==
                            message->action_index)
                            return content_fail(
                                error, error_size,
                                "compiled area visit action duplicated");
                }
            }
            if (area->visit_count > 0u) {
                const chum_area_visit *fallback =
                    &area->visits[area->visit_count - 1u];
                if (fallback->minimum_stage != 0 ||
                    fallback->maximum_stage != CHUM_MISSION_COUNT ||
                    fallback->required_dialogue != -1 ||
                    fallback->required_choice != -1 ||
                    fallback->presentation !=
                        CHUM_AREA_VISIT_PRESENTATION_BASELINE)
                    return content_fail(
                        error, error_size,
                        "compiled area visit fallback invalid");
            }
            area_visit_count += area->visit_count;
        }
        {
            size_t link_index;
            for (link_index = 0u;
                 link_index < area->link_count; ++link_index) {
                const chum_area_link *link = &area->links[link_index];
                const chum_area *destination =
                    game_content_area(link->destination_area);
                char source_tile;
                char arrival_tile;
                if (link->source_x < 0 ||
                    link->source_x >= GAME_WORLD_COLUMNS ||
                    link->source_y < 0 ||
                    link->source_y >= GAME_WORLD_ROWS ||
                    !destination ||
                    link->destination_x < 0 ||
                    link->destination_x >= GAME_WORLD_COLUMNS ||
                    link->destination_y < 0 ||
                    link->destination_y >= GAME_WORLD_ROWS ||
                    link->gate < CHUM_AREA_GATE_OPEN ||
                    link->gate > CHUM_AREA_GATE_ACTIVE_MISSION ||
                    link->gate_value < 0 ||
                    link->gate_value > CHUM_MISSION_COUNT ||
                    ((link->gate == CHUM_AREA_GATE_OPEN ||
                      link->gate == CHUM_AREA_GATE_MAPPED) &&
                     link->gate_value != 0) ||
                    (link->gate == CHUM_AREA_GATE_MISSION_STAGE &&
                     link->gate_value == 0) ||
                    (link->gate == CHUM_AREA_GATE_ACTIVE_MISSION &&
                     link->gate_value >= CHUM_MISSION_COUNT))
                    return content_fail(
                        error, error_size,
                        "compiled area link metadata invalid");
                source_tile =
                    area->world[link->source_y][link->source_x];
                arrival_tile =
                    destination->world[
                        link->destination_y][link->destination_x];
                if (!strchr("<>I", source_tile) ||
                    strchr("#~D<>I", arrival_tile))
                    return content_fail(
                        error, error_size,
                        "compiled area link position invalid");
            }
        }
    }
    for (index = 0; index < CHUM_DISTRICT_COUNT; ++index)
        if (public_interiors_by_district[index] < 2)
            return content_fail(
                error, error_size,
                "compiled public interior district coverage invalid");
    if (area_link_count != (size_t)CHUM_AREA_LINK_COUNT ||
        area_action_count != (size_t)CHUM_AREA_ACTION_COUNT ||
        area_visit_count != (size_t)CHUM_AREA_VISIT_COUNT ||
        contract_opportunity_count !=
            (size_t)CHUM_CONTRACT_OPPORTUNITY_COUNT ||
        area_action_verb_mask !=
            ((UINT32_C(1) << (CHUM_AREA_VERB_CONTEXT + 1)) -
             UINT32_C(1)) ||
        area_kind_counts[CHUM_AREA_EXTERIOR] != CHUM_DISTRICT_COUNT ||
        area_kind_counts[CHUM_AREA_PUBLIC_INTERIOR] != 20 ||
        area_kind_counts[CHUM_AREA_RESTRICTED_INTERIOR] != 1 ||
        area_kind_counts[CHUM_AREA_MISSION_INSTANCE] != 1 ||
        hosted_contact_count != 20 ||
        hosted_role_mask !=
            (UINT32_C(1) << CHUM_CONTACT_ROLE_COUNT) - UINT32_C(1) ||
        public_service_mask !=
            (UINT32_C(1) << CHUM_SERVICE_COUNT) - UINT32_C(1) ||
        public_vendor_mask !=
            (UINT32_C(1) << CHUM_VENDOR_COUNT) - UINT32_C(1))
        return content_fail(
            error, error_size, "compiled area topology count mismatch");
    for (index = 0; index < CHUM_SITE_KIT_COUNT; ++index) {
        const chum_site_kit *site_kit = game_content_site_kit(index);
        if (!site_kit || !site_kit->id || !site_kit->name ||
            site_kit->mission_id != index ||
            site_kit->battlefield_id != index ||
            !game_content_mission(site_kit->mission_id) ||
            !game_content_battlefield(site_kit->battlefield_id) ||
            site_kit->security_tier < 1 ||
            site_kit->security_tier > 5 ||
            site_kit->route_mask !=
                (UINT32_C(1) << CHUM_SITE_ROUTE_COUNT) - UINT32_C(1))
            return content_fail(
                error, error_size,
                "compiled site-kit metadata invalid");
        site_security_mask |=
            UINT32_C(1) << (unsigned int)site_kit->security_tier;
    }
    if (site_security_mask !=
        ((UINT32_C(1) << 2) | (UINT32_C(1) << 3) |
         (UINT32_C(1) << 4) | (UINT32_C(1) << 5)))
        return content_fail(
            error, error_size,
            "compiled site-kit security coverage is incomplete");
    for (index = 0; index < CHUM_BATTLEFIELD_COUNT; ++index) {
        const chum_battlefield *field = game_content_battlefield(index);
        int feature_counts[4] = {0, 0, 0, 0};
        for (row = 0; row < CHUM_BATTLE_ROWS; ++row) {
            int column;
            if (!field || !field->rows[row] ||
                strlen(field->rows[row]) != CHUM_BATTLE_COLUMNS)
                return content_fail(error, error_size, "compiled battlefield invalid");
            for (column = 0; column < CHUM_BATTLE_COLUMNS; ++column)
                if (!strchr(".#cdhot", field->rows[row][column]))
                    return content_fail(
                        error, error_size,
                        "compiled battlefield tile invalid");
                else if (field->rows[row][column] == 'd')
                    feature_counts[0]++;
                else if (field->rows[row][column] == 'h')
                    feature_counts[1]++;
                else if (field->rows[row][column] == 'o')
                    feature_counts[2]++;
                else if (field->rows[row][column] == 't')
                    feature_counts[3]++;
        }
        if (feature_counts[0] != 1 || feature_counts[1] != 1 ||
            feature_counts[2] != 1 || feature_counts[3] != 1)
            return content_fail(
                error, error_size,
                "compiled site-kit battlefield features invalid");
    }
    for (row = 0; row < CHUM_MATRIX_ROWS; ++row) {
        const char *tiles = game_content_matrix()->rows[row];
        int column;
        if (!tiles || strlen(tiles) != CHUM_MATRIX_COLUMNS)
            return content_fail(error, error_size, "compiled matrix dimensions invalid");
        for (column = 0; column < CHUM_MATRIX_COLUMNS; ++column) {
            if (!strchr(".#SIOCDGXUE", tiles[column]))
                return content_fail(error, error_size,
                                    "compiled matrix tile invalid");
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
