/*
 * Save encoding, decoding, and migration from every prior version.
 */

#include "game_internal.h"

static void normalize_migrated_member(chum_crew_member *member);
static void normalize_migrated_economy(game_state *game);
static void normalize_migrated_contracts(game_state *game);
static void normalize_migrated_infiltration(game_state *game);
static void normalize_migrated_specials(game_state *game);
static void normalize_migrated_matrix(game_state *game);
static void normalize_migrated_dialogue_choices(game_state *game);

void put_u32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static uint32_t get_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           (uint32_t)bytes[1] << 8 |
           (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

static void write_u32(uint8_t *payload, size_t *offset, uint32_t value)
{
    put_u32(payload + *offset, value);
    *offset += 4u;
}

static void write_int(uint8_t *payload, size_t *offset, int value)
{
    put_u32(payload + *offset, (uint32_t)(int32_t)value);
    *offset += 4u;
}

static void write_u8(uint8_t *payload, size_t *offset, unsigned int value)
{
    payload[*offset] = (uint8_t)value;
    *offset += 1u;
}

static void write_u16(uint8_t *payload, size_t *offset, unsigned int value)
{
    payload[*offset] = (uint8_t)value;
    payload[*offset + 1u] = (uint8_t)(value >> 8);
    *offset += 2u;
}

static void write_u64(uint8_t *payload, size_t *offset, uint64_t value)
{
    write_u32(payload, offset, (uint32_t)(value & UINT32_MAX));
    write_u32(payload, offset, (uint32_t)(value >> 32));
}

static bool read_int(const uint8_t *payload, size_t size,
                     size_t *offset, int *value)
{
    int32_t decoded;
    if (*offset > size || size - *offset < 4u) return false;
    decoded = (int32_t)get_u32(payload + *offset);
    *offset += 4u;
    *value = (int)decoded;
    return true;
}

static bool read_u32(const uint8_t *payload, size_t size,
                     size_t *offset, uint32_t *value)
{
    if (*offset > size || size - *offset < 4u) return false;
    *value = get_u32(payload + *offset);
    *offset += 4u;
    return true;
}

static bool read_u8(const uint8_t *payload, size_t size,
                    size_t *offset, uint8_t *value)
{
    if (!value || *offset >= size) return false;
    *value = payload[*offset];
    *offset += 1u;
    return true;
}

static bool read_u16(const uint8_t *payload, size_t size,
                     size_t *offset, uint16_t *value)
{
    if (!value || *offset > size || size - *offset < 2u)
        return false;
    *value = (uint16_t)payload[*offset] |
             (uint16_t)((uint16_t)payload[*offset + 1u] << 8);
    *offset += 2u;
    return true;
}

static bool read_u64(const uint8_t *payload, size_t size,
                     size_t *offset, uint64_t *value)
{
    uint32_t low;
    uint32_t high;
    if (!value ||
        !read_u32(payload, size, offset, &low) ||
        !read_u32(payload, size, offset, &high))
        return false;
    *value = (uint64_t)low | (uint64_t)high << 32;
    return true;
}

static bool read_mask_low(const uint8_t *payload, size_t size,
                          size_t *offset, uint64_t *value)
{
    uint32_t low;
    if (!value || !read_u32(payload, size, offset, &low)) return false;
    *value = (uint64_t)low;
    return true;
}

static bool read_mask_high(const uint8_t *payload, size_t size,
                           size_t *offset, uint64_t *value)
{
    uint32_t high;
    if (!value || !read_u32(payload, size, offset, &high)) return false;
    *value |= (uint64_t)high << 32;
    return true;
}

static void write_contract(uint8_t *payload, size_t *offset,
                           const chum_contract *contract)
{
    write_u32(payload, offset, contract->uid);
    write_u32(payload, offset, contract->seed);
    write_int(payload, offset, (int)contract->source);
    write_int(payload, offset, (int)contract->state);
    write_int(payload, offset, (int)contract->family);
    write_int(payload, offset, contract->employer_contact_id);
    write_int(payload, offset, contract->target_contact_id);
    write_int(payload, offset, contract->employer_faction_id);
    write_int(payload, offset, contract->opposition_faction_id);
    write_int(payload, offset, contract->target_area);
    write_int(payload, offset, contract->opposition);
    write_int(payload, offset, contract->risk);
    write_int(payload, offset, contract->deadline);
    write_int(payload, offset, contract->base_reward);
    write_int(payload, offset, contract->offered_reward);
    write_int(payload, offset, contract->settled_reward);
    write_u32(payload, offset, contract->objective_mask);
    write_u32(payload, offset, contract->completed_mask);
    write_int(payload, offset, (int)contract->outcome);
    write_int(payload, offset, contract->settlement_code);
}

static bool read_contract(const uint8_t *payload, size_t size,
                          size_t *offset, chum_contract *contract)
{
    int source;
    int state;
    int family;
    int outcome;
    if (!contract) return false;
    return read_u32(payload, size, offset, &contract->uid) &&
           read_u32(payload, size, offset, &contract->seed) &&
           read_int(payload, size, offset, &source) &&
           read_int(payload, size, offset, &state) &&
           read_int(payload, size, offset, &family) &&
           read_int(payload, size, offset,
                    &contract->employer_contact_id) &&
           read_int(payload, size, offset, &contract->target_contact_id) &&
           read_int(payload, size, offset,
                    &contract->employer_faction_id) &&
           read_int(payload, size, offset,
                    &contract->opposition_faction_id) &&
           read_int(payload, size, offset, &contract->target_area) &&
           read_int(payload, size, offset, &contract->opposition) &&
           read_int(payload, size, offset, &contract->risk) &&
           read_int(payload, size, offset, &contract->deadline) &&
           read_int(payload, size, offset, &contract->base_reward) &&
           read_int(payload, size, offset, &contract->offered_reward) &&
           read_int(payload, size, offset, &contract->settled_reward) &&
           read_u32(payload, size, offset, &contract->objective_mask) &&
           read_u32(payload, size, offset, &contract->completed_mask) &&
           read_int(payload, size, offset, &outcome) &&
           read_int(payload, size, offset, &contract->settlement_code) &&
           ((contract->source = (chum_contract_source)source),
            (contract->state = (chum_contract_state)state),
            (contract->family = (chum_run_family_id)family),
            (contract->outcome = (chum_contract_outcome)outcome), true);
}

static void write_roster_member(uint8_t *payload, size_t *offset,
                                const chum_crew_member *member)
{
    int index;
    if (!payload || !offset || !member) return;
    write_u8(payload, offset, (unsigned int)member->runner_state);
    write_u8(payload, offset, (unsigned int)member->loyalty);
    write_u8(payload, offset, (unsigned int)member->availability);
    write_u8(payload, offset, (unsigned int)member->recovery_runs);
    write_u8(payload, offset, (unsigned int)member->hp);
    write_u8(payload, offset, (unsigned int)member->stun);
    write_u8(payload, offset, (unsigned int)member->edge);
    write_u8(payload, offset, (unsigned int)member->advancement);
    write_u8(payload, offset, (unsigned int)member->xp);
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        write_u8(payload, offset, (unsigned int)member->attributes[index]);
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        write_u8(payload, offset, (unsigned int)member->skills[index]);
    write_u8(payload, offset, (unsigned int)member->weapon_id);
    write_u8(payload, offset, (unsigned int)member->armor_id);
    write_u8(payload, offset, (unsigned int)member->cyberware_id);
    write_u8(payload, offset, (unsigned int)member->status);
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        write_u8(payload, offset, (unsigned int)member->inventory[index]);
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        write_u16(payload, offset, (unsigned int)member->ammo[index]);
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_WEAPON)
            write_u8(
                payload, offset,
                (unsigned int)member->weapon_ammo[index]);
    }
    write_u8(payload, offset, (unsigned int)member->deck_condition);
    write_u8(payload, offset, (unsigned int)member->deck_id);
    write_u16(payload, offset, member->program_library_mask);
    write_u16(payload, offset, member->active_program_mask);
    write_u8(payload, offset, member->matrix_file_mask);
    for (index = 0; index < CHUM_PROGRAM_COUNT; ++index)
        write_u8(
            payload, offset,
            (unsigned int)member->program_cooldown[index]);
    write_u64(payload, offset, member->owned_equipment_mask);
    write_u64(payload, offset, member->installed_cyberware_mask);
    write_u64(payload, offset, member->integrated_cyberware_mask);
    write_u32(payload, offset, member->known_spell_mask);
    write_u8(payload, offset, (unsigned int)(uint8_t)member->active_spell);
    write_u8(
        payload, offset,
        (unsigned int)(uint8_t)member->sustained_spell);
    write_u8(payload, offset, (unsigned int)member->magic_barrier);
}

static bool read_roster_member(const uint8_t *payload, size_t size,
                               size_t *offset, int runner_id,
                               chum_crew_member *member)
{
    chum_derived_stats derived;
    uint8_t value8;
    uint16_t value16;
    int index;
    int weapon_records = 0;
    if (!payload || !offset || !member ||
        !initialize_recruit_record(member, runner_id))
        return false;
#define READ_MEMBER_U8(field) \
    (read_u8(payload, size, offset, &value8) && \
     ((member->field = (int)value8), true))
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->runner_state = (chum_runner_state)value8;
    if (!READ_MEMBER_U8(loyalty) ||
        !READ_MEMBER_U8(availability) ||
        !READ_MEMBER_U8(recovery_runs) ||
        !READ_MEMBER_U8(hp) ||
        !READ_MEMBER_U8(stun) ||
        !READ_MEMBER_U8(edge) ||
        !READ_MEMBER_U8(advancement) ||
        !READ_MEMBER_U8(xp))
        return false;
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->attributes[index] = (int)value8;
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->skills[index] = (int)value8;
    if (!READ_MEMBER_U8(weapon_id) ||
        !READ_MEMBER_U8(armor_id) ||
        !READ_MEMBER_U8(cyberware_id))
        return false;
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->status = (chum_status)value8;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->inventory[index] = (int)value8;
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        if (!read_u16(payload, size, offset, &value16))
            return false;
        else
            member->ammo[index] = (int)value16;
    (void)memset(member->weapon_ammo, 0, sizeof member->weapon_ammo);
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (!equipment || equipment->slot != CHUM_SLOT_WEAPON)
            continue;
        if (!read_u8(payload, size, offset, &value8))
            return false;
        member->weapon_ammo[index] = (int)value8;
        weapon_records++;
    }
    if (weapon_records != CHUM_WEAPON_COUNT ||
        !READ_MEMBER_U8(deck_condition) ||
        !READ_MEMBER_U8(deck_id) ||
        !read_u16(payload, size, offset, &value16))
        return false;
    member->program_library_mask = (uint32_t)value16;
    if (!read_u16(payload, size, offset, &value16))
        return false;
    member->active_program_mask = (uint32_t)value16;
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->matrix_file_mask = (uint32_t)value8;
    for (index = 0; index < CHUM_PROGRAM_COUNT; ++index)
        if (!read_u8(payload, size, offset, &value8))
            return false;
        else
            member->program_cooldown[index] = (int)value8;
    if (!read_u64(
            payload, size, offset, &member->owned_equipment_mask) ||
        !read_u64(
            payload, size, offset, &member->installed_cyberware_mask) ||
        !read_u64(
            payload, size, offset, &member->integrated_cyberware_mask) ||
        !read_u32(payload, size, offset, &member->known_spell_mask) ||
        !read_u8(payload, size, offset, &value8))
        return false;
    member->active_spell = (int)(int8_t)value8;
    if (!read_u8(payload, size, offset, &value8))
        return false;
    member->sustained_spell = (int)(int8_t)value8;
    if (!READ_MEMBER_U8(magic_barrier) ||
        !game_derive_stats(member, &derived))
        return false;
#undef READ_MEMBER_U8
    member->max_hp = derived.physical_max;
    member->max_stun = derived.stun_max;
    member->armor = member->attributes[CHUM_ATTRIBUTE_GRIT] / 2;
    member->max_edge = 2 +
        (member->attributes[CHUM_ATTRIBUTE_WILL] +
         member->attributes[CHUM_ATTRIBUTE_PRESENCE]) / 4;
    member->battle_x = 1;
    member->battle_y = 1 + (runner_id % CHUM_CREW_COUNT) * 2;
    member->overwatch = 0;
    return true;
}

void collapse_current_contact_reputation(
    uint8_t payload[GAME_SAVE_BYTES])
{
    size_t extension =
        (size_t)(GAME_V13_CONTACT_COUNT - GAME_V12_CONTACT_COUNT) * 4u;
    size_t old_tail =
        GAME_CONTACT_REPUTATION_OFFSET +
        (size_t)GAME_V12_CONTACT_COUNT * 4u;
    size_t current_tail = old_tail + extension;
    if (!payload || extension == 0u) return;
    (void)memmove(
        payload + old_tail, payload + current_tail,
        GAME_SAVE_BYTES - current_tail);
    (void)memset(payload + GAME_SAVE_BYTES - extension, 0, extension);
}

size_t game_save_encode(const game_state *game,
                        uint8_t payload[GAME_SAVE_BYTES])
{
    size_t offset = 0u;
    int index;
    if (!game || !payload || !game_validate(game, NULL, 0u)) return 0u;
    (void)memset(payload, 0, GAME_SAVE_BYTES);
    write_u32(payload, &offset, GAME_SAVE_MAGIC);
    write_u32(payload, &offset, GAME_SAVE_VERSION);
#define WRITE_STATE_INT(field) write_int(payload, &offset, game->field)
    WRITE_STATE_INT(player_x); WRITE_STATE_INT(player_y);
    WRITE_STATE_INT(credits); WRITE_STATE_INT(reputation);
    WRITE_STATE_INT(mission_stage);
    write_u32(payload, &offset, game->contact_mask);
    write_u32(payload, &offset, game->steps);
    write_u32(payload, &offset, game->tick);
    write_u32(payload, &offset, game->rng);
    write_int(payload, &offset, (int)game->mode);
    WRITE_STATE_INT(area_id); WRITE_STATE_INT(mission_id);
    WRITE_STATE_INT(mission_phase);
    write_u32(payload, &offset, game->mission_flags);
    write_u32(payload, &offset, game->dialogue_flags);
    write_u32(payload, &offset, game->consequence_flags);
    WRITE_STATE_INT(dialogue_id);
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        write_int(payload, &offset, game->inventory[index]);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        write_int(payload, &offset, member->hp);
        write_int(payload, &offset, member->max_hp);
        write_int(payload, &offset, member->edge);
        write_int(payload, &offset, member->max_edge);
        write_int(payload, &offset, member->armor);
        write_int(payload, &offset, member->cyberware);
        write_int(payload, &offset, member->loyalty);
        write_int(payload, &offset, member->xp);
        write_int(payload, &offset, member->weapon_id);
        write_int(payload, &offset, member->armor_id);
        write_int(payload, &offset, member->cyberware_id);
        write_int(payload, &offset, (int)member->status);
        write_int(payload, &offset, member->battle_x);
        write_int(payload, &offset, member->battle_y);
        write_int(payload, &offset, member->overwatch);
    }
    WRITE_STATE_INT(active_crew); WRITE_STATE_INT(action_points);
    WRITE_STATE_INT(target_enemy); WRITE_STATE_INT(enemy_count);
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        write_int(payload, &offset, enemy->archetype);
        write_int(payload, &offset, enemy->hp);
        write_int(payload, &offset, enemy->max_hp);
        write_int(payload, &offset, enemy->armor);
        write_int(payload, &offset, (int)enemy->status);
        write_int(payload, &offset, enemy->x);
        write_int(payload, &offset, enemy->y);
        write_int(payload, &offset, enemy->alert);
    }
    WRITE_STATE_INT(trace); WRITE_STATE_INT(combat_round);
    WRITE_STATE_INT(cover); WRITE_STATE_INT(enemy_disabled_turns);
    WRITE_STATE_INT(flash_ticks); WRITE_STATE_INT(matrix_x);
    WRITE_STATE_INT(matrix_y); WRITE_STATE_INT(matrix_ice_hp);
    WRITE_STATE_INT(matrix_progress); WRITE_STATE_INT(matrix_ap);
    write_int(payload, &offset, (int)game->matrix_program);
    write_int(payload, &offset, (int)game->matrix_return_mode);
    WRITE_STATE_INT(extraction_ready);
    WRITE_STATE_INT(cinematic_id); WRITE_STATE_INT(cinematic_page);
    write_int(payload, &offset, (int)game->cinematic_return_mode);
    WRITE_STATE_INT(cinematic_journal_cursor);
    write_u32(payload, &offset, game->cinematic_elapsed_ticks);
    write_u32(payload, &offset, game->cinematic_seen_mask);
    WRITE_STATE_INT(cinematic_reduced_motion);
    WRITE_STATE_INT(interlude_id); WRITE_STATE_INT(interlude_page);
    WRITE_STATE_INT(standard_aim_actor);
    WRITE_STATE_INT(standard_aim_target);
    WRITE_STATE_INT(starter_archetype);
    WRITE_STATE_INT(onboarding_page);
    WRITE_STATE_INT(tutorial_complete);
    WRITE_STATE_INT(character_crew);
    WRITE_STATE_INT(character_section);
    WRITE_STATE_INT(character_cursor);
    WRITE_STATE_INT(matrix_operator);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int value;
        write_int(payload, &offset, member->stun);
        write_int(payload, &offset, member->max_stun);
        write_int(payload, &offset, member->advancement);
        for (value = 0; value < CHUM_ATTRIBUTE_COUNT; ++value)
            write_int(payload, &offset, member->attributes[value]);
        for (value = 0; value < CHUM_SKILL_COUNT; ++value)
            write_int(payload, &offset, member->skills[value]);
        write_u32(
            payload, &offset,
            (uint32_t)(member->owned_equipment_mask & UINT32_MAX));
        write_int(payload, &offset, member->availability);
        write_int(payload, &offset, member->fee);
        write_int(payload, &offset, member->recovery_runs);
        write_int(payload, &offset, (int)member->runner_state);
    }
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        write_int(payload, &offset, game->stash_ammo[index]);
    write_u32(
        payload, &offset,
        (uint32_t)(game->stash_equipment_mask & UINT32_MAX));
    WRITE_STATE_INT(economy_owner);
    write_int(payload, &offset, (int)game->economy_section);
    WRITE_STATE_INT(economy_cursor);
    WRITE_STATE_INT(vendor_id);
    WRITE_STATE_INT(service_cursor);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int record;
        for (record = 0; record < CHUM_ITEM_COUNT; ++record)
            write_int(payload, &offset, member->inventory[record]);
        for (record = 0; record < CHUM_AMMO_COUNT; ++record)
            write_int(payload, &offset, member->ammo[record]);
        for (record = 0;
             record < GAME_V13_EQUIPMENT_COUNT; ++record)
            write_int(payload, &offset, member->weapon_ammo[record]);
        write_int(payload, &offset, member->deck_condition);
    }
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        write_int(payload, &offset, game->enemies[index].magazine);
        write_int(payload, &offset, game->enemies[index].reserve_ammo);
    }
    WRITE_STATE_INT(campaign_hour);
    write_u32(payload, &offset, game->clue_mask);
    write_u32(payload, &offset, game->map_mask);
    write_u32(payload, &offset, game->key_item_mask);
    for (index = 0; index < CHUM_FACTION_COUNT; ++index)
        write_int(payload, &offset, game->faction_reputation[index]);
    for (index = 0; index < GAME_V13_CONTACT_COUNT; ++index)
        write_int(payload, &offset, game->contact_reputation[index]);
    write_contract(payload, &offset, &game->story_contract);
    write_contract(payload, &offset, &game->generated_contract);
    for (index = 0; index < CHUM_CONTRACT_HISTORY_COUNT; ++index)
        write_contract(payload, &offset, &game->contract_history[index]);
    WRITE_STATE_INT(contract_history_count);
    write_u32(payload, &offset, game->contract_serial);
    write_int(payload, &offset, (int)game->terminal_section);
    WRITE_STATE_INT(terminal_cursor);
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        write_int(payload, &offset, game->enemies[index].morale);
        write_int(payload, &offset, game->enemies[index].surrendered);
    }
    WRITE_STATE_INT(facility_area);
    write_int(payload, &offset, (int)game->facility_alert);
    WRITE_STATE_INT(facility_awareness);
    WRITE_STATE_INT(facility_noise);
    WRITE_STATE_INT(stealth_mode);
    WRITE_STATE_INT(sensors_disabled);
    WRITE_STATE_INT(facility_clearance);
    WRITE_STATE_INT(facility_door_open);
    WRITE_STATE_INT(facility_objective_secured);
    write_int(payload, &offset, (int)game->facility_route);
    write_int(payload, &offset, (int)game->encounter_origin);
    WRITE_STATE_INT(reinforcement_timer);
    WRITE_STATE_INT(reinforcement_waves);
    WRITE_STATE_INT(escape_pressure);
    WRITE_STATE_INT(captured_hostiles);
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        write_int(payload, &offset, (int)game->crew_posture[index]);
    WRITE_STATE_INT(service_option);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        write_u32(
            payload, &offset,
            (uint32_t)(member->installed_cyberware_mask & UINT32_MAX));
        write_u32(
            payload, &offset,
            (uint32_t)(member->integrated_cyberware_mask & UINT32_MAX));
        write_u32(payload, &offset, member->known_spell_mask);
        write_int(payload, &offset, member->active_spell);
        write_int(payload, &offset, member->sustained_spell);
        write_int(payload, &offset, member->magic_barrier);
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        int program_id;
        write_int(payload, &offset, member->deck_id);
        write_u32(payload, &offset, member->program_library_mask);
        write_u32(payload, &offset, member->active_program_mask);
        write_u32(payload, &offset, member->matrix_file_mask);
        for (program_id = 0; program_id < CHUM_PROGRAM_COUNT; ++program_id)
            write_int(payload, &offset,
                      member->program_cooldown[program_id]);
    }
    WRITE_STATE_INT(matrix_persona);
    WRITE_STATE_INT(matrix_persona_max);
    WRITE_STATE_INT(matrix_shield);
    WRITE_STATE_INT(matrix_ice_id);
    WRITE_STATE_INT(matrix_blocked);
    WRITE_STATE_INT(matrix_system_id);
    WRITE_STATE_INT(matrix_objective_id);
    WRITE_STATE_INT(matrix_procedural);
    WRITE_STATE_INT(matrix_owner);
    WRITE_STATE_INT(matrix_tier);
    write_int(payload, &offset, (int)game->matrix_alert_posture);
    write_u32(payload, &offset, game->matrix_system_seed);
    write_u32(payload, &offset, game->matrix_mapped_low);
    write_u32(payload, &offset, game->matrix_mapped_high);
    write_int(payload, &offset, (int)game->matrix_trace_stage);
    WRITE_STATE_INT(matrix_trace_consequence);
    write_u32(payload, &offset, game->dialogue_choice_history);
    WRITE_STATE_INT(dialogue_cursor);
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        write_u32(
            payload, &offset,
            (uint32_t)(game->crew[index].owned_equipment_mask >> 32));
    write_u32(
        payload, &offset,
        (uint32_t)(game->stash_equipment_mask >> 32));
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        int record;
        for (record = GAME_V13_EQUIPMENT_COUNT;
             record < CHUM_EQUIPMENT_COUNT; ++record)
            write_int(
                payload, &offset,
                game->crew[index].weapon_ammo[record]);
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        write_u32(
            payload, &offset,
            (uint32_t)(
                game->crew[index].installed_cyberware_mask >> 32));
        write_u32(
            payload, &offset,
            (uint32_t)(
                game->crew[index].integrated_cyberware_mask >> 32));
    }
    if (offset != GAME_V14_STATE_BYTES) return 0u;
    for (index = 1; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index) {
        const chum_crew_member *member =
            game_roster_member(game, index);
        if (!member) return 0u;
        write_roster_member(payload, &offset, member);
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        write_u8(
            payload, &offset,
            (unsigned int)game->crew_runner_ids[index]);
    for (index = GAME_V13_CONTACT_COUNT;
         index < CHUM_CONTACT_COUNT; ++index)
        write_u8(
            payload, &offset,
            (unsigned int)(uint8_t)(int8_t)
                game->contact_reputation[index]);
    write_u8(payload, &offset, 0u);
    if (offset != GAME_V15_STATE_BYTES) return 0u;
    write_int(payload, &offset, (int)game->player_facing);
    WRITE_STATE_INT(player_offset_x);
    WRITE_STATE_INT(player_offset_y);
#undef WRITE_STATE_INT
    return offset == GAME_V17_STATE_BYTES ? GAME_SAVE_BYTES : 0u;
}

static bool decode_legacy(game_state *game, const uint8_t *payload,
                          size_t payload_size)
{
    game_state restored;
    if (payload_size != GAME_LEGACY_BYTES ||
        get_u32(payload) != GAME_LEGACY_MAGIC ||
        get_u32(payload + 4u) != UINT32_C(1) ||
        get_u32(payload + 8u) > (uint32_t)INT_MAX ||
        get_u32(payload + 12u) > (uint32_t)INT_MAX ||
        get_u32(payload + 16u) > (uint32_t)INT_MAX ||
        get_u32(payload + 20u) > (uint32_t)INT_MAX ||
        get_u32(payload + 24u) > (uint32_t)INT_MAX ||
        get_u32(payload + 28u) > (uint32_t)INT_MAX)
        return false;
    game_init(&restored);
    restored.player_x = (int)get_u32(payload + 8u);
    restored.player_y = (int)get_u32(payload + 12u);
    restored.crew[0].hp = minimum_int((int)get_u32(payload + 16u),
                                      restored.crew[0].max_hp);
    restored.crew[0].edge = minimum_int((int)get_u32(payload + 20u),
                                        restored.crew[0].max_edge);
    restored.credits = (int)get_u32(payload + 24u);
    restored.reputation = (int)get_u32(payload + 28u);
    restored.mission_stage = minimum_int(CHUM_MISSION_COUNT,
                                         restored.reputation);
    restored.steps = get_u32(payload + 32u);
    restored.rng = get_u32(payload + 36u);
    set_message(&restored, "Version-1 save migrated to the production campaign.");
    normalize_migrated_economy(&restored);
    normalize_migrated_contracts(&restored);
    normalize_migrated_infiltration(&restored);
    normalize_migrated_specials(&restored);
    normalize_migrated_matrix(&restored);
    if (!game_validate(&restored, NULL, 0u)) return false;
    *game = restored;
    return true;
}

static bool decode_v2(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    game_state restored;
    size_t offset = 8u;
    int mode;
    int old_enemy_hp;
    int old_enemy_max;
    int old_enemy_armor;
    int index;
    if (payload_size != GAME_V2_BYTES ||
        get_u32(payload) != GAME_SAVE_MAGIC ||
        get_u32(payload + 4u) != GAME_V2_VERSION)
        return false;
    game_init(&restored);
    if (!read_int(payload, payload_size, &offset, &restored.player_x) ||
        !read_int(payload, payload_size, &offset, &restored.player_y) ||
        !read_int(payload, payload_size, &offset, &restored.credits) ||
        !read_int(payload, payload_size, &offset, &restored.reputation) ||
        !read_int(payload, payload_size, &offset, &restored.mission_stage) ||
        !read_u32(payload, payload_size, &offset, &restored.contact_mask) ||
        !read_u32(payload, payload_size, &offset, &restored.steps) ||
        !read_u32(payload, payload_size, &offset, &restored.tick) ||
        !read_u32(payload, payload_size, &offset, &restored.rng) ||
        !read_int(payload, payload_size, &offset, &mode) ||
        !read_int(payload, payload_size, &offset, &restored.active_crew) ||
        !read_int(payload, payload_size, &offset, &restored.action_points) ||
        !read_int(payload, payload_size, &offset, &old_enemy_hp) ||
        !read_int(payload, payload_size, &offset, &old_enemy_max) ||
        !read_int(payload, payload_size, &offset, &old_enemy_armor) ||
        !read_int(payload, payload_size, &offset, &restored.trace) ||
        !read_int(payload, payload_size, &offset, &restored.combat_round) ||
        !read_int(payload, payload_size, &offset, &restored.cover) ||
        !read_int(payload, payload_size, &offset, &restored.enemy_disabled_turns) ||
        !read_int(payload, payload_size, &offset, &restored.flash_ticks))
        return false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &restored.crew[index];
        if (!read_int(payload, payload_size, &offset, &member->hp) ||
            !read_int(payload, payload_size, &offset, &member->max_hp) ||
            !read_int(payload, payload_size, &offset, &member->edge) ||
            !read_int(payload, payload_size, &offset, &member->max_edge) ||
            !read_int(payload, payload_size, &offset, &member->armor) ||
            !read_int(payload, payload_size, &offset, &member->cyberware))
            return false;
    }
    if (offset != GAME_V2_BYTES) return false;
    restored.mission_stage = minimum_int(restored.mission_stage,
                                         CHUM_MISSION_COUNT);
    if (mode == (int)GAME_MODE_ENCOUNTER && old_enemy_hp > 0 &&
        old_enemy_max >= old_enemy_hp) {
        restored.mode = GAME_MODE_ENCOUNTER;
        restored.enemy_count = 1;
        restored.target_enemy = 0;
        restored.enemies[0] = (chum_enemy){
            0, old_enemy_hp, old_enemy_max, old_enemy_armor,
            CHUM_STATUS_CLEAR, 8, 3, 1, 3, 6,
            game_content_enemy(0)->morale, 0
        };
    } else {
        restored.mode = GAME_MODE_WORLD;
        restored.action_points = CHUM_MAX_ACTION_POINTS;
        restored.enemy_count = 0;
        restored.target_enemy = -1;
    }
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        normalize_migrated_member(&restored.crew[index]);
    normalize_migrated_economy(&restored);
    normalize_migrated_contracts(&restored);
    normalize_migrated_infiltration(&restored);
    normalize_migrated_specials(&restored);
    normalize_migrated_matrix(&restored);
    set_message(&restored, "Version-2 crew save migrated with loadouts and campaign state.");
    if (!game_validate(&restored, NULL, 0u)) return false;
    *game = restored;
    return true;
}

static void normalize_migrated_member(chum_crew_member *member)
{
    chum_derived_stats derived;
    int converted_advancement;
    int physical_damage;
    if (!member || !game_derive_stats(member, &derived)) return;
    physical_damage = maximum_int(0, member->max_hp - member->hp);
    member->max_hp = derived.physical_max;
    member->hp = maximum_int(
        0, member->max_hp - minimum_int(member->max_hp, physical_damage));
    member->max_stun = derived.stun_max;
    member->stun = 0;
    member->armor = member->attributes[CHUM_ATTRIBUTE_GRIT] / 2;
    converted_advancement = (member->xp / 40) * 4;
    member->xp %= 40;
    member->advancement = minimum_int(
        CHUM_ADVANCEMENT_MAX,
        member->advancement + converted_advancement);
    member->owned_equipment_mask |=
        equipment_bit(member->weapon_id) |
        equipment_bit(member->armor_id) |
        equipment_bit(member->cyberware_id);
    member->runner_state =
        member->hp > 0 ? CHUM_RUNNER_ACTIVE :
                         CHUM_RUNNER_INCAPACITATED;
    member->recovery_runs = 0;
}

static void normalize_migrated_economy(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_AMMO_COUNT; ++index)
        game->stash_ammo[index] = game_content_ammo(index)->bundle;
    game->stash_equipment_mask = 0u;
    game->economy_owner = game->active_crew;
    game->economy_section = CHUM_INVENTORY_ITEMS;
    game->economy_cursor = 0;
    game->vendor_id = -1;
    game->service_cursor = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        (void)memset(member->inventory, 0, sizeof member->inventory);
        (void)memset(member->ammo, 0, sizeof member->ammo);
        (void)memset(member->weapon_ammo, 0, sizeof member->weapon_ammo);
        member->deck_condition = 100;
        if (weapon && weapon->slot == CHUM_SLOT_WEAPON) {
            member->weapon_ammo[member->weapon_id] = weapon->magazine;
            member->ammo[weapon->ammo_id] =
                game_content_ammo(weapon->ammo_id)->bundle;
        }
    }
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        game->enemies[index].magazine = index < game->enemy_count ? 3 : 0;
        game->enemies[index].reserve_ammo = index < game->enemy_count ? 6 : 0;
    }
}

static void normalize_migrated_contracts(game_state *game)
{
    int index;
    if (!game) return;
    game->contact_mask |=
        (UINT32_C(1) << 0) |
        (UINT32_C(1) << 8) |
        (UINT32_C(1) << 9) |
        (UINT32_C(1) << 10);
    game->map_mask |= UINT32_C(1);
    for (index = 0; index <= game->area_id; ++index)
        game->map_mask |= UINT32_C(1) << (unsigned int)index;
    game->campaign_hour = game->mission_stage * 4;
    game->terminal_section = CHUM_TERMINAL_ACTIVE;
    game->terminal_cursor = 0;
    for (index = 0; index < CHUM_DIALOGUE_COUNT; ++index) {
        const chum_clue *clue = game_content_clue(index);
        int area;
        if ((game->dialogue_flags &
             (UINT32_C(1) << (unsigned int)index)) == 0u || !clue)
            continue;
        game->clue_mask |= UINT32_C(1) << (unsigned int)index;
        game->contact_mask |=
            UINT32_C(1) << (unsigned int)clue->contact_id;
        game->contact_reputation[index] =
            (game->consequence_flags &
             (UINT32_C(1) << (unsigned int)index)) != 0u ? -1 : 1;
        for (area = 0; area <= clue->unlock_area; ++area)
            game->map_mask |= UINT32_C(1) << (unsigned int)area;
    }
    for (index = 0; index < CHUM_MISSION_COUNT; ++index) {
        const chum_mission *mission = game_content_mission(index);
        if ((game->mission_flags &
             (UINT32_C(1) << (unsigned int)index)) == 0u || !mission)
            continue;
        game->key_item_mask |= UINT32_C(1) << (unsigned int)index;
        game->faction_reputation[mission->faction_id] =
            minimum_int(
                10, game->faction_reputation[mission->faction_id] + 2);
    }
    if (game->mission_id >= 0 &&
        game->mission_id < CHUM_MISSION_COUNT &&
        game_contract_begin_story(game, game->mission_id)) {
        uint32_t completed = 0u;
        if (game->mission_phase >= 2) completed |= CHUM_OBJECTIVE_ARRIVE;
        if (game->mission_phase >= 3)
            completed |= CHUM_OBJECTIVE_COMBAT |
                         CHUM_OBJECTIVE_PACKAGE |
                         CHUM_OBJECTIVE_PROTECT;
        if (game->mission_phase >= 4)
            completed |= CHUM_OBJECTIVE_MATRIX;
        game->story_contract.completed_mask =
            completed & game->story_contract.objective_mask;
    }
}

static void normalize_migrated_infiltration(game_state *game)
{
    int index;
    if (!game) return;
    game->facility_area = -1;
    game->facility_alert = CHUM_ALERT_UNAWARE;
    game->facility_awareness = 0;
    game->facility_noise = 0;
    game->stealth_mode = 0;
    game->sensors_disabled = 0;
    game->facility_clearance = 0;
    game->facility_door_open = 0;
    game->facility_objective_secured = 0;
    game->facility_route = CHUM_FACILITY_NONE;
    game->encounter_origin = CHUM_ENCOUNTER_WORLD;
    game->reinforcement_timer = 0;
    game->reinforcement_waves = 0;
    game->escape_pressure = 0;
    game->captured_hostiles = 0;
    reset_runner_ai_postures(game);
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        const chum_enemy_archetype *archetype =
            game_content_enemy(game->enemies[index].archetype);
        game->enemies[index].morale =
            index < game->enemy_count && archetype ?
            archetype->morale : 0;
        game->enemies[index].surrendered = 0;
    }
}

static void normalize_migrated_specials(game_state *game)
{
    int index;
    if (!game) return;
    game->service_option = 0;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_equipment *cyber =
            game_content_equipment(member->cyberware_id);
        uint64_t cyber_bit = equipment_bit(member->cyberware_id);
        member->owned_equipment_mask |=
            equipment_bit(CHUM_UNAUGMENTED_EQUIPMENT);
        member->installed_cyberware_mask = 0u;
        member->integrated_cyberware_mask = 0u;
        if (cyber && cyber->slot == CHUM_SLOT_CYBERWARE &&
            cyber->capacity_cost > 0) {
            member->installed_cyberware_mask = cyber_bit;
            member->integrated_cyberware_mask = cyber_bit;
        } else {
            member->cyberware_id = CHUM_UNAUGMENTED_EQUIPMENT;
        }
        member->known_spell_mask =
            member->skills[CHUM_SKILL_MAGIC] >= 5 ?
            spell_bit(0) | spell_bit(4) : 0u;
        member->active_spell =
            member->known_spell_mask != 0u ? 0 : -1;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        sync_member_derived(member, false);
    }
}

static void normalize_migrated_matrix(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &game->crew[index];
        const chum_cyberdeck *deck;
        member->deck_id =
            member->skills[CHUM_SKILL_MATRIX] >= 7 ? 2 :
            (member->skills[CHUM_SKILL_MATRIX] >= 5 ? 1 : 0);
        if (member->deck_id == 2)
            member->active_program_mask =
                program_bit(CHUM_PROGRAM_SPOOF) |
                program_bit(CHUM_PROGRAM_SLEAZE) |
                program_bit(CHUM_PROGRAM_SPIKE) |
                program_bit(CHUM_PROGRAM_AEGIS) |
                program_bit(CHUM_PROGRAM_PROBE);
        else if (member->deck_id == 1)
            member->active_program_mask =
                program_bit(CHUM_PROGRAM_SPOOF) |
                program_bit(CHUM_PROGRAM_SLEAZE) |
                program_bit(CHUM_PROGRAM_AEGIS) |
                program_bit(CHUM_PROGRAM_PROBE);
        else
            member->active_program_mask =
                program_bit(CHUM_PROGRAM_SPOOF) |
                program_bit(CHUM_PROGRAM_AEGIS) |
                program_bit(CHUM_PROGRAM_PROBE);
        member->program_library_mask = member->active_program_mask;
        if (member->deck_id == 2)
            member->program_library_mask =
                (UINT32_C(1) << CHUM_PROGRAM_COUNT) - UINT32_C(1);
        else if (member->deck_id == 1)
            member->program_library_mask |=
                program_bit(CHUM_PROGRAM_SIPHON);
        member->matrix_file_mask = 0u;
        (void)memset(member->program_cooldown, 0,
                     sizeof member->program_cooldown);
        deck = game_content_cyberdeck(member->deck_id);
        if (deck)
            member->deck_condition =
                clamp_int(member->deck_condition, 0, deck->max_condition);
    }
    game->matrix_ice_id = game->matrix_ice_hp > 0 ? CHUM_ICE_ATTACK : -1;
    game->matrix_blocked = 0;
    game->matrix_system_id = 0;
    game->matrix_objective_id = 0;
    game->matrix_procedural = 0;
    game->matrix_owner = 0;
    game->matrix_tier = 0;
    game->matrix_alert_posture = CHUM_ALERT_UNAWARE;
    game->matrix_system_seed = 0u;
    game->matrix_mapped_low = 0u;
    game->matrix_mapped_high = 0u;
    game->matrix_persona = 0;
    game->matrix_persona_max = 0;
    game->matrix_shield = 0;
    game->matrix_trace_consequence = 0;
    matrix_update_trace_stage(game);
    if (game->mode == GAME_MODE_MATRIX) {
        const chum_mission *mission =
            game_content_mission(game->mission_id);
        const chum_matrix_system *system;
        const chum_cyberdeck *deck;
        if (game->matrix_operator < 0 ||
            game->matrix_operator >= CHUM_CREW_COUNT)
            return;
        deck = game_content_cyberdeck(
            game->crew[game->matrix_operator].deck_id);
        if (!deck) return;
        game->matrix_system_id = mission ? mission->matrix_system_id : 0;
        system = game_content_matrix_system(game->matrix_system_id);
        if (!system) system = game_content_matrix_system(0);
        game->matrix_owner = system->owner_faction_id;
        game->matrix_tier = system->tier;
        game->matrix_objective_id = system->objective_id;
        game->matrix_alert_posture = system->alert_posture;
        game->matrix_system_seed =
            UINT32_C(0x4d415452) ^
            (uint32_t)(game->matrix_system_id + 1);
        game->matrix_persona_max =
            40 + deck->processing * 8 + deck->upgrade_slots * 4;
        game->matrix_persona = game->matrix_persona_max;
        matrix_mark_node(game, game->matrix_x, game->matrix_y);
    }
}

static void normalize_migrated_dialogue_choices(game_state *game)
{
    int index;
    if (!game) return;
    game->dialogue_cursor = 0;
    game->dialogue_choice_history = 0u;
    for (index = 0; index < CHUM_DIALOGUE_COUNT; ++index) {
        const chum_dialogue *dialogue = game_content_dialogue(index);
        int choice_index;
        if ((game->dialogue_flags &
             (UINT32_C(1) << (unsigned int)index)) == 0u ||
            !dialogue || dialogue->choice_count == 0u)
            continue;
        choice_index =
            (game->consequence_flags &
             (UINT32_C(1) << (unsigned int)index)) != 0u ? 1 : 0;
        if ((size_t)choice_index >= dialogue->choice_count)
            choice_index = 0;
        record_dialogue_choice(game, index, choice_index);
    }
}

static void migrate_legacy_matrix_history(game_state *game)
{
    int mission;
    if (!game) return;
    /*
     * The old mission+8 markers overlap completion bits 8..11. Preserve a
     * marker only when its bit is outside the completion mask or campaign
     * stage proves the later mission could not have completed yet.
     */
    for (mission = 0; mission < CHUM_MISSION_COUNT; ++mission) {
        unsigned int legacy_shift = (unsigned int)mission + 8u;
        uint32_t legacy_bit = UINT32_C(1) << legacy_shift;
        bool unambiguous = legacy_shift >= CHUM_MISSION_COUNT ||
            game->mission_stage <= (int)legacy_shift;
        if (unambiguous && (game->mission_flags & legacy_bit) != 0u)
            game->consequence_flags |= UINT32_C(1) <<
                (CHUM_CONSEQUENCE_MATRIX_SHIFT + (unsigned int)mission);
    }
}

static bool decode_production(game_state *game, const uint8_t *payload,
                              size_t payload_size, uint32_t version,
                              bool has_cinematics,
                              bool has_interlude_state,
                              bool has_character_state,
                              bool has_economy_state,
                              bool has_contract_state,
                              bool has_infiltration_state,
                              bool has_special_state,
                              bool has_matrix_state,
                              bool has_dialogue_choice_state,
                              bool has_equipment_breadth,
                              bool has_recruitable_roster)
{
    game_state restored;
    size_t wire_size =
        has_special_state ? GAME_SAVE_BYTES :
        (has_infiltration_state ? GAME_V9_BYTES :
         (has_contract_state ? GAME_V8_BYTES :
        (has_economy_state ? GAME_V7_BYTES :
         (has_character_state ? GAME_V6_BYTES : GAME_V5_BYTES))));
    int equipment_count =
        has_special_state ?
        GAME_V13_EQUIPMENT_COUNT : GAME_V9_EQUIPMENT_COUNT;
    size_t equipment_extension =
        (size_t)(equipment_count - GAME_V9_EQUIPMENT_COUNT) *
        CHUM_CREW_COUNT * 4u;
    int contact_count =
        version >= GAME_V13_VERSION ?
        GAME_V13_CONTACT_COUNT : GAME_V12_CONTACT_COUNT;
    size_t contact_extension =
        (size_t)(contact_count - GAME_V12_CONTACT_COUNT) * 4u;
    size_t offset = 8u;
    int mode;
    int index;
    uint32_t unused;
    if (!game || !payload) return false;
    if (payload_size != wire_size ||
        get_u32(payload) != GAME_SAVE_MAGIC ||
        get_u32(payload + 4u) != version)
        return false;
    game_init(&restored);
#define READ_STATE_INT(field) read_int(payload, payload_size, &offset, &restored.field)
    if (!READ_STATE_INT(player_x) || !READ_STATE_INT(player_y) ||
        !READ_STATE_INT(credits) || !READ_STATE_INT(reputation) ||
        !READ_STATE_INT(mission_stage) ||
        !read_u32(payload, payload_size, &offset, &restored.contact_mask) ||
        !read_u32(payload, payload_size, &offset, &restored.steps) ||
        !read_u32(payload, payload_size, &offset, &restored.tick) ||
        !read_u32(payload, payload_size, &offset, &restored.rng) ||
        !read_int(payload, payload_size, &offset, &mode) ||
        !READ_STATE_INT(area_id) || !READ_STATE_INT(mission_id) ||
        !READ_STATE_INT(mission_phase) ||
        !read_u32(payload, payload_size, &offset, &restored.mission_flags) ||
        !read_u32(payload, payload_size, &offset, &restored.dialogue_flags) ||
        !read_u32(payload, payload_size, &offset, &restored.consequence_flags) ||
        !READ_STATE_INT(dialogue_id))
        return false;
    restored.mode = (game_mode)mode;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        if (!read_int(payload, payload_size, &offset,
                      &restored.inventory[index])) return false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_crew_member *member = &restored.crew[index];
        int status;
        if (!read_int(payload, payload_size, &offset, &member->hp) ||
            !read_int(payload, payload_size, &offset, &member->max_hp) ||
            !read_int(payload, payload_size, &offset, &member->edge) ||
            !read_int(payload, payload_size, &offset, &member->max_edge) ||
            !read_int(payload, payload_size, &offset, &member->armor) ||
            !read_int(payload, payload_size, &offset, &member->cyberware) ||
            !read_int(payload, payload_size, &offset, &member->loyalty) ||
            !read_int(payload, payload_size, &offset, &member->xp) ||
            !read_int(payload, payload_size, &offset, &member->weapon_id) ||
            !read_int(payload, payload_size, &offset, &member->armor_id) ||
            !read_int(payload, payload_size, &offset, &member->cyberware_id) ||
            !read_int(payload, payload_size, &offset, &status) ||
            !read_int(payload, payload_size, &offset, &member->battle_x) ||
            !read_int(payload, payload_size, &offset, &member->battle_y) ||
            !read_int(payload, payload_size, &offset, &member->overwatch))
            return false;
        member->status = (chum_status)status;
    }
    if (!READ_STATE_INT(active_crew) || !READ_STATE_INT(action_points) ||
        !READ_STATE_INT(target_enemy) || !READ_STATE_INT(enemy_count))
        return false;
    for (index = 0; index < CHUM_ENEMY_MAX; ++index) {
        chum_enemy *enemy = &restored.enemies[index];
        int status;
        if (!read_int(payload, payload_size, &offset, &enemy->archetype) ||
            !read_int(payload, payload_size, &offset, &enemy->hp) ||
            !read_int(payload, payload_size, &offset, &enemy->max_hp) ||
            !read_int(payload, payload_size, &offset, &enemy->armor) ||
            !read_int(payload, payload_size, &offset, &status) ||
            !read_int(payload, payload_size, &offset, &enemy->x) ||
            !read_int(payload, payload_size, &offset, &enemy->y) ||
            !read_int(payload, payload_size, &offset, &enemy->alert))
            return false;
        enemy->status = (chum_status)status;
    }
    if (!READ_STATE_INT(trace) || !READ_STATE_INT(combat_round) ||
        !READ_STATE_INT(cover) || !READ_STATE_INT(enemy_disabled_turns) ||
        !READ_STATE_INT(flash_ticks) || !READ_STATE_INT(matrix_x) ||
        !READ_STATE_INT(matrix_y) || !READ_STATE_INT(matrix_ice_hp) ||
        !READ_STATE_INT(matrix_progress) || !READ_STATE_INT(matrix_ap) ||
        !read_int(payload, payload_size, &offset, &mode))
        return false;
    restored.matrix_program = (chum_program)mode;
    if (!read_int(payload, payload_size, &offset, &mode) ||
        !READ_STATE_INT(extraction_ready))
        return false;
    restored.matrix_return_mode = (game_mode)mode;
    if (offset != GAME_V3_STATE_BYTES) return false;
    if (has_cinematics) {
        if (!READ_STATE_INT(cinematic_id) ||
            !READ_STATE_INT(cinematic_page) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(cinematic_journal_cursor) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.cinematic_elapsed_ticks) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.cinematic_seen_mask) ||
            !READ_STATE_INT(cinematic_reduced_motion))
            return false;
        restored.cinematic_return_mode = (game_mode)mode;
        if (offset != GAME_V4_STATE_BYTES) return false;
    }
    if (has_interlude_state) {
        if (!READ_STATE_INT(interlude_id) ||
            !READ_STATE_INT(interlude_page) ||
            !READ_STATE_INT(standard_aim_actor) ||
            !READ_STATE_INT(standard_aim_target) ||
            offset != GAME_V5_STATE_BYTES)
            return false;
    }
    if (has_character_state) {
        if (!READ_STATE_INT(starter_archetype) ||
            !READ_STATE_INT(onboarding_page) ||
            !READ_STATE_INT(tutorial_complete) ||
            !READ_STATE_INT(character_crew) ||
            !READ_STATE_INT(character_section) ||
            !READ_STATE_INT(character_cursor) ||
            !READ_STATE_INT(matrix_operator))
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            int value;
            int runner_state;
            if (!read_int(payload, payload_size, &offset, &member->stun) ||
                !read_int(payload, payload_size, &offset,
                          &member->max_stun) ||
                !read_int(payload, payload_size, &offset,
                          &member->advancement))
                return false;
            for (value = 0; value < CHUM_ATTRIBUTE_COUNT; ++value)
                if (!read_int(payload, payload_size, &offset,
                              &member->attributes[value]))
                    return false;
            for (value = 0; value < CHUM_SKILL_COUNT; ++value)
                if (!read_int(payload, payload_size, &offset,
                              &member->skills[value]))
                    return false;
            if (!read_mask_low(
                    payload, payload_size, &offset,
                    &member->owned_equipment_mask) ||
                !read_int(payload, payload_size, &offset,
                          &member->availability) ||
                !read_int(payload, payload_size, &offset, &member->fee) ||
                !read_int(payload, payload_size, &offset,
                          &member->recovery_runs) ||
                !read_int(payload, payload_size, &offset, &runner_state))
                return false;
            member->runner_state = (chum_runner_state)runner_state;
        }
        if (offset != GAME_V6_STATE_BYTES) return false;
    } else {
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            normalize_migrated_member(&restored.crew[index]);
    }
    if (has_economy_state) {
        for (index = 0; index < CHUM_AMMO_COUNT; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.stash_ammo[index]))
                return false;
        if (!read_mask_low(
                payload, payload_size, &offset,
                &restored.stash_equipment_mask) ||
            !READ_STATE_INT(economy_owner) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(economy_cursor) ||
            !READ_STATE_INT(vendor_id) ||
            !READ_STATE_INT(service_cursor))
            return false;
        restored.economy_section = (chum_inventory_section)mode;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            int record;
            for (record = 0; record < CHUM_ITEM_COUNT; ++record)
                if (!read_int(payload, payload_size, &offset,
                              &member->inventory[record]))
                    return false;
            for (record = 0; record < CHUM_AMMO_COUNT; ++record)
                if (!read_int(payload, payload_size, &offset,
                              &member->ammo[record]))
                    return false;
            for (record = 0; record < equipment_count; ++record)
                if (!read_int(payload, payload_size, &offset,
                              &member->weapon_ammo[record]))
                    return false;
            if (!read_int(payload, payload_size, &offset,
                          &member->deck_condition))
                return false;
        }
        for (index = 0; index < CHUM_ENEMY_MAX; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.enemies[index].magazine) ||
                !read_int(payload, payload_size, &offset,
                          &restored.enemies[index].reserve_ammo))
                return false;
        if (offset != GAME_V7_STATE_BYTES + equipment_extension)
            return false;
    } else {
        normalize_migrated_economy(&restored);
    }
    if (has_contract_state) {
        if (!READ_STATE_INT(campaign_hour) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.clue_mask) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.map_mask) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.key_item_mask))
            return false;
        for (index = 0; index < CHUM_FACTION_COUNT; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.faction_reputation[index]))
                return false;
        for (index = 0; index < contact_count; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.contact_reputation[index]))
                return false;
        if (!read_contract(payload, payload_size, &offset,
                           &restored.story_contract) ||
            !read_contract(payload, payload_size, &offset,
                           &restored.generated_contract))
            return false;
        for (index = 0; index < CHUM_CONTRACT_HISTORY_COUNT; ++index)
            if (!read_contract(payload, payload_size, &offset,
                               &restored.contract_history[index]))
                return false;
        if (!READ_STATE_INT(contract_history_count) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.contract_serial) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(terminal_cursor))
            return false;
        restored.terminal_section = (chum_terminal_section)mode;
        if (offset != GAME_V8_STATE_BYTES + equipment_extension +
                      contact_extension)
            return false;
    } else {
        normalize_migrated_contracts(&restored);
    }
    if (has_infiltration_state) {
        for (index = 0; index < CHUM_ENEMY_MAX; ++index)
            if (!read_int(payload, payload_size, &offset,
                          &restored.enemies[index].morale) ||
                !read_int(payload, payload_size, &offset,
                          &restored.enemies[index].surrendered))
                return false;
        if (!READ_STATE_INT(facility_area) ||
            !read_int(payload, payload_size, &offset, &mode))
            return false;
        restored.facility_alert = (chum_alert_level)mode;
        if (!READ_STATE_INT(facility_awareness) ||
            !READ_STATE_INT(facility_noise) ||
            !READ_STATE_INT(stealth_mode) ||
            !READ_STATE_INT(sensors_disabled) ||
            !READ_STATE_INT(facility_clearance) ||
            !READ_STATE_INT(facility_door_open) ||
            !READ_STATE_INT(facility_objective_secured) ||
            !read_int(payload, payload_size, &offset, &mode))
            return false;
        restored.facility_route = (chum_facility_route)mode;
        if (!read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(reinforcement_timer) ||
            !READ_STATE_INT(reinforcement_waves) ||
            !READ_STATE_INT(escape_pressure) ||
            !READ_STATE_INT(captured_hostiles))
            return false;
        restored.encounter_origin = (chum_encounter_origin)mode;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            if (!read_int(payload, payload_size, &offset, &mode))
                return false;
            restored.crew_posture[index] =
                (chum_runner_posture)mode;
        }
        if (offset != GAME_V9_STATE_BYTES + equipment_extension +
                      contact_extension)
            return false;
    } else {
        normalize_migrated_infiltration(&restored);
    }
    if (has_special_state) {
        if (!READ_STATE_INT(service_option))
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            if (!read_mask_low(
                    payload, payload_size, &offset,
                    &member->installed_cyberware_mask) ||
                !read_mask_low(
                    payload, payload_size, &offset,
                    &member->integrated_cyberware_mask) ||
                !read_u32(payload, payload_size, &offset,
                          &member->known_spell_mask) ||
                !read_int(payload, payload_size, &offset,
                          &member->active_spell) ||
                !read_int(payload, payload_size, &offset,
                          &member->sustained_spell) ||
                !read_int(payload, payload_size, &offset,
                          &member->magic_barrier))
                return false;
        }
        if (offset != GAME_V10_STATE_BYTES + contact_extension)
            return false;
    } else {
        normalize_migrated_specials(&restored);
    }
    if (has_matrix_state) {
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            chum_crew_member *member = &restored.crew[index];
            int program_id;
            if (!read_int(payload, payload_size, &offset,
                          &member->deck_id) ||
                !read_u32(payload, payload_size, &offset,
                          &member->program_library_mask) ||
                !read_u32(payload, payload_size, &offset,
                          &member->active_program_mask) ||
                !read_u32(payload, payload_size, &offset,
                          &member->matrix_file_mask))
                return false;
            for (program_id = 0;
                 program_id < CHUM_PROGRAM_COUNT; ++program_id)
                if (!read_int(
                        payload, payload_size, &offset,
                        &member->program_cooldown[program_id]))
                    return false;
        }
        if (!READ_STATE_INT(matrix_persona) ||
            !READ_STATE_INT(matrix_persona_max) ||
            !READ_STATE_INT(matrix_shield) ||
            !READ_STATE_INT(matrix_ice_id) ||
            !READ_STATE_INT(matrix_blocked) ||
            !READ_STATE_INT(matrix_system_id) ||
            !READ_STATE_INT(matrix_objective_id) ||
            !READ_STATE_INT(matrix_procedural) ||
            !READ_STATE_INT(matrix_owner) ||
            !READ_STATE_INT(matrix_tier) ||
            !read_int(payload, payload_size, &offset, &mode))
            return false;
        restored.matrix_alert_posture = (chum_alert_level)mode;
        if (!read_u32(payload, payload_size, &offset,
                      &restored.matrix_system_seed) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.matrix_mapped_low) ||
            !read_u32(payload, payload_size, &offset,
                      &restored.matrix_mapped_high) ||
            !read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(matrix_trace_consequence))
            return false;
        restored.matrix_trace_stage = (chum_matrix_trace_stage)mode;
        if (offset != GAME_V11_STATE_BYTES + contact_extension)
            return false;
    } else {
        normalize_migrated_matrix(&restored);
    }
    if (has_dialogue_choice_state) {
        if (!read_u32(payload, payload_size, &offset,
                      &restored.dialogue_choice_history) ||
            !READ_STATE_INT(dialogue_cursor) ||
            offset != GAME_V12_STATE_BYTES + contact_extension)
            return false;
    } else {
        normalize_migrated_dialogue_choices(&restored);
    }
    if (has_equipment_breadth) {
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            if (!read_mask_high(
                    payload, payload_size, &offset,
                    &restored.crew[index].owned_equipment_mask))
                return false;
        if (!read_mask_high(
                payload, payload_size, &offset,
                &restored.stash_equipment_mask))
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            int record;
            for (record = GAME_V13_EQUIPMENT_COUNT;
                 record < CHUM_EQUIPMENT_COUNT; ++record)
                if (!read_int(
                        payload, payload_size, &offset,
                        &restored.crew[index].weapon_ammo[record]))
                    return false;
        }
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            if (!read_mask_high(
                    payload, payload_size, &offset,
                    &restored.crew[index].installed_cyberware_mask) ||
                !read_mask_high(
                    payload, payload_size, &offset,
                    &restored.crew[index].integrated_cyberware_mask))
                return false;
        if (offset != GAME_V14_STATE_BYTES) return false;
    } else {
        uint64_t released_equipment_mask =
            (UINT64_C(1) << equipment_count) - UINT64_C(1);
        restored.stash_equipment_mask &= released_equipment_mask;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            int installed;
            restored.crew[index].owned_equipment_mask &=
                released_equipment_mask;
            restored.crew[index].installed_cyberware_mask &=
                released_equipment_mask;
            restored.crew[index].integrated_cyberware_mask &=
                released_equipment_mask;
            if ((restored.crew[index].installed_cyberware_mask &
                 equipment_bit(restored.crew[index].cyberware_id)) == 0u) {
                restored.crew[index].cyberware_id =
                    CHUM_UNAUGMENTED_EQUIPMENT;
                for (installed = 0;
                     installed < equipment_count; ++installed)
                    if ((restored.crew[index].installed_cyberware_mask &
                         equipment_bit(installed)) != 0u) {
                        restored.crew[index].cyberware_id = installed;
                        break;
                    }
            }
            sync_member_derived(&restored.crew[index], false);
        }
    }
    if (has_recruitable_roster) {
        uint8_t value;
        for (index = 1;
             index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
            if (!read_roster_member(
                    payload, payload_size, &offset, index,
                    &restored.runner_roster[index]))
                return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            if (!read_u8(payload, payload_size, &offset, &value))
                return false;
            restored.crew_runner_ids[index] = (int)value;
        }
        for (index = GAME_V13_CONTACT_COUNT;
             index < CHUM_CONTACT_COUNT; ++index) {
            if (!read_u8(payload, payload_size, &offset, &value))
                return false;
            restored.contact_reputation[index] = (int)(int8_t)value;
        }
        if (!read_u8(payload, payload_size, &offset, &value) ||
            value != 0u || offset != GAME_V15_STATE_BYTES)
            return false;
        for (index = 0; index < CHUM_CREW_COUNT; ++index) {
            int runner_id = restored.crew_runner_ids[index];
            if (runner_id >= 0 &&
                runner_id < CHUM_RECRUITABLE_RUNNER_COUNT)
                restored.runner_roster[runner_id] =
                    restored.crew[index];
        }
    } else {
        normalize_migrated_roster(&restored);
    }
    if (version >= GAME_V16_VERSION) {
        if (!read_int(payload, payload_size, &offset, &mode) ||
            !READ_STATE_INT(player_offset_x) ||
            !READ_STATE_INT(player_offset_y) ||
            offset != GAME_V16_STATE_BYTES)
            return false;
        restored.player_facing = (game_player_facing)mode;
    } else {
        snap_player_position(&restored);
    }
    if (version < GAME_SAVE_VERSION &&
        restored.mode == GAME_MODE_ENCOUNTER &&
        !migrate_encounter_to_authored_world(&restored))
        return false;
    if (version >= GAME_SAVE_VERSION &&
        restored.mode == GAME_MODE_ENCOUNTER) {
        int active = restored.active_crew;
        if (active < 0 || active >= CHUM_CREW_COUNT)
            return false;
        restored.encounter_crew_offset_x[active] =
            game_player_world_position_x(&restored) -
            encounter_actor_position(
                restored.crew[active].battle_x, 0);
        restored.encounter_crew_offset_y[active] =
            game_player_world_position_y(&restored) -
            encounter_actor_position(
                restored.crew[active].battle_y, 0);
        sync_player_to_active_encounter(&restored);
    }
#undef READ_STATE_INT
    while (offset < wire_size) {
        if (!read_u32(payload, payload_size, &offset, &unused) || unused != 0u)
            return false;
    }
    if (has_matrix_state)
        migrate_legacy_matrix_history(&restored);
    if (restored.mode == GAME_MODE_DIALOGUE) {
        const chum_dialogue *dialogue =
            game_content_dialogue(restored.dialogue_id);
        if (!dialogue || restored.dialogue_cursor < 0 ||
            (size_t)restored.dialogue_cursor >= dialogue->choice_count)
            return false;
        if (!game_dialogue_choice_visible(
                &restored,
                &dialogue->choices[restored.dialogue_cursor])) {
            int first = dialogue_raw_choice_for_visible(
                &restored, dialogue, 0);
            if (first < 0) return false;
            restored.dialogue_cursor = first;
        }
    }
    restored.quit = false;
    set_message(
        &restored,
        version >= GAME_SAVE_VERSION ?
        "Version-17 authored-world encounter positions restored." :
        (version >= GAME_V16_VERSION ?
        "Version-16 continuous position and facing migrated." :
        (version >= GAME_V15_VERSION ?
        "Version-15 recruitable roster and companion state restored." :
        (version >= GAME_V14_VERSION ?
        "Version-14 expanded equipment and loadout state restored." :
        (version >= GAME_V13_VERSION ?
        "Version-13 contact roles and reputation roster restored." :
        (has_dialogue_choice_state ?
        "Version-12 authored choices and campaign callbacks restored." :
        (has_matrix_state ?
        "Version-11 decks, programs, files, and Matrix state restored." :
        (has_special_state ?
        "Version-10 save migrated with prepared Matrix loadouts." :
        (has_infiltration_state ?
        "Version-9 infiltration, morale, alarms, and escape restored." :
        (has_contract_state ?
        "Version-8 contacts, contracts, reputation, and deadlines restored." :
        (has_economy_state ?
        "Version-7 inventory, ammunition, services, and campaign migrated." :
        (has_character_state ?
        "Version-6 campaign migrated with prepared magazines and stash." :
        (has_interlude_state ?
        "Version-5 campaign migrated with deterministic runner builds." :
        (has_cinematics ?
         "Version-4 campaign migrated with story transitions enabled." :
         "Version-3 campaign migrated with an empty cinematic journal."))))))))))))));
    if (!game_validate(&restored, NULL, 0u)) return false;
    *game = restored;
    return true;
}

static bool decode_v3(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V3_VERSION,
        false, false, false, false, false, false, false, false, false,
        false, false);
}

static bool decode_v4(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    int index;
        if (!decode_production(
            game, payload, payload_size, GAME_V4_VERSION,
            true, false, false, false, false, false, false, false, false,
            false, false))
        return false;
    if (game->mode == GAME_MODE_WORLD) {
        for (index = 0; index < CHUM_INTERLUDE_COUNT; ++index) {
            const chum_interlude *interlude = game_content_interlude(index);
            const chum_mission *mission;
            int completed_cinematic;
            if (!interlude) continue;
            mission = game_content_mission(
                interlude->trigger_after_mission);
            if (!mission) continue;
            completed_cinematic = mission->cinematic_id;
            if (game->mission_stage > interlude->trigger_after_mission &&
                (game->cinematic_seen_mask &
                 cinematic_bit(completed_cinematic)) != 0u &&
                (game->cinematic_seen_mask &
                 cinematic_bit(interlude->next_cinematic)) == 0u) {
                (void)start_interlude(game, index);
                break;
            }
        }
    }
    return game_validate(game, NULL, 0u);
}

static bool decode_v5(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V5_VERSION,
        true, true, false, false, false, false, false, false, false,
        false, false);
}

static bool decode_v6(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V6_VERSION,
        true, true, true, false, false, false, false, false, false,
        false, false);
}

static bool decode_v7(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V7_VERSION,
        true, true, true, true, false, false, false, false, false,
        false, false);
}

static bool decode_v8(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V8_VERSION,
        true, true, true, true, true, false, false, false, false,
        false, false);
}

static bool decode_v9(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V9_VERSION,
        true, true, true, true, true, true, false, false, false,
        false, false);
}

static bool decode_v10(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V10_VERSION,
        true, true, true, true, true, true, true, false, false,
        false, false);
}

static bool decode_v11(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V11_VERSION,
        true, true, true, true, true, true, true, true, false,
        false, false);
}

static bool decode_v12(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V12_VERSION,
        true, true, true, true, true, true, true, true, true,
        false, false);
}

static bool decode_v13(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V13_VERSION,
        true, true, true, true, true, true, true, true, true,
        false, false);
}

static bool decode_v14(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V14_VERSION,
        true, true, true, true, true, true, true, true, true,
        true, false);
}

static bool decode_v15(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V15_VERSION,
        true, true, true, true, true, true, true, true, true,
        true, true);
}

static bool decode_v16(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_V16_VERSION,
        true, true, true, true, true, true, true, true, true,
        true, true);
}

static bool decode_v17(game_state *game, const uint8_t *payload,
                       size_t payload_size)
{
    return decode_production(
        game, payload, payload_size, GAME_SAVE_VERSION,
        true, true, true, true, true, true, true, true, true,
        true, true);
}

typedef struct save_decode_context {
    game_state *game;
    const uint8_t *payload;
    size_t payload_size;
} save_decode_context;

static bool finish_migration(kilixstate_reader *reader, bool decoded)
{
    return decoded &&
           kilixstate_skip(reader, kilixstate_reader_remaining(reader));
}

static bool migrate_v1(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_legacy(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v2(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v2(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v3(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v3(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v4(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v4(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v5(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v5(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v6(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v6(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v7(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v7(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v8(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v8(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v9(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v9(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v10(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v10(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v11(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v11(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v12(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v12(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v13(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v13(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v14(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v14(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v15(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v15(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v16(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v16(decode->game, decode->payload, decode->payload_size));
}

static bool migrate_v17(kilixstate_reader *reader, void *context)
{
    save_decode_context *decode = context;
    return finish_migration(reader,
        decode_v17(decode->game, decode->payload, decode->payload_size));
}

bool game_save_decode(game_state *game, const uint8_t *payload,
                      size_t payload_size)
{
    static const kilixstate_migration migrations[] = {
        {UINT32_C(1), GAME_LEGACY_BYTES - 4u, false, migrate_v1},
        {UINT32_C(2), GAME_V2_BYTES - 4u, false, migrate_v2},
        {GAME_V3_VERSION, GAME_V5_BYTES - 4u, false, migrate_v3},
        {GAME_V4_VERSION, GAME_V5_BYTES - 4u, false, migrate_v4},
        {GAME_V5_VERSION, GAME_V5_BYTES - 4u, false, migrate_v5},
        {GAME_V6_VERSION, GAME_V6_BYTES - 4u, false, migrate_v6},
        {GAME_V7_VERSION, GAME_V7_BYTES - 4u, false, migrate_v7},
        {GAME_V8_VERSION, GAME_V8_BYTES - 4u, false, migrate_v8},
        {GAME_V9_VERSION, GAME_V9_BYTES - 4u, false, migrate_v9},
        {GAME_V10_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v10},
        {GAME_V11_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v11},
        {GAME_V12_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v12},
        {GAME_V13_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v13},
        {GAME_V14_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v14},
        {GAME_V15_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v15},
        {GAME_V16_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v16},
        {GAME_SAVE_VERSION, GAME_SAVE_BYTES - 4u, false, migrate_v17}
    };
    save_decode_context context = {game, payload, payload_size};
    if (!game || !payload || payload_size < 8u) return false;
    return kilixstate_migrate(
               payload + 4u, payload_size - 4u,
               migrations, sizeof migrations / sizeof migrations[0],
               &context, NULL) == KILIXSTATE_CODEC_OK;
}

kilixstate_result game_save_store(kilixstate_store *store,
                                  const game_state *game)
{
    uint8_t payload[GAME_SAVE_BYTES];
    size_t size = game_save_encode(game, payload);
    if (size != GAME_SAVE_BYTES) return KILIXSTATE_INVALID;
    return kilixstate_save(store, payload, size);
}

kilixstate_result game_load_store(kilixstate_store *store,
                                  game_state *game)
{
    uint8_t payload[GAME_SAVE_BYTES];
    size_t size = 0u;
    game_text_speed text_speed;
    game_battle_speed battle_speed;
    int reduced_flash;
    game_hold_action_mode hold_actions;
    game_tactical_assist tactical_assist;
    game_difficulty difficulty;
    kilixstate_result result = kilixstate_load(store, payload,
                                               sizeof payload, &size);
    if (!game) return KILIXSTATE_INVALID;
    if (result != KILIXSTATE_OK) return result;
    text_speed = game->accessibility_text_speed;
    battle_speed = game->accessibility_battle_speed;
    reduced_flash = game->accessibility_reduced_flash;
    hold_actions = game->accessibility_hold_actions;
    tactical_assist = game->accessibility_tactical_assist;
    difficulty = game->difficulty;
    if (!game_save_decode(game, payload, size))
        return KILIXSTATE_CORRUPT;
    game->accessibility_text_speed = text_speed;
    game->accessibility_battle_speed = battle_speed;
    game->accessibility_reduced_flash = reduced_flash;
    game->accessibility_hold_actions = hold_actions;
    game->accessibility_tactical_assist = tactical_assist;
    game->difficulty = difficulty;
    game_accessibility_reset_text(game);
    return KILIXSTATE_OK;
}

void create_v2_fixture(uint8_t payload[GAME_V2_BYTES])
{
    size_t offset = 0u;
    int index;
    game_state game;
    game_init(&game);
    (void)memset(payload, 0, GAME_V2_BYTES);
    write_u32(payload, &offset, GAME_SAVE_MAGIC);
    write_u32(payload, &offset, GAME_V2_VERSION);
    write_int(payload, &offset, 2); write_int(payload, &offset, 2);
    write_int(payload, &offset, 123); write_int(payload, &offset, 2);
    write_int(payload, &offset, 1); write_u32(payload, &offset, 1u);
    write_u32(payload, &offset, 42u); write_u32(payload, &offset, 77u);
    write_u32(payload, &offset, UINT32_C(0x12345678));
    write_int(payload, &offset, (int)GAME_MODE_WORLD);
    write_int(payload, &offset, 1); write_int(payload, &offset, 3);
    write_int(payload, &offset, 0); write_int(payload, &offset, 0);
    write_int(payload, &offset, 0); write_int(payload, &offset, 12);
    write_int(payload, &offset, 3); write_int(payload, &offset, 0);
    write_int(payload, &offset, 0); write_int(payload, &offset, 0);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game.crew[index];
        write_int(payload, &offset, member->hp);
        write_int(payload, &offset, member->max_hp);
        write_int(payload, &offset, member->edge);
        write_int(payload, &offset, member->max_edge);
        write_int(payload, &offset, member->armor);
        write_int(payload, &offset, member->cyberware);
    }
}
