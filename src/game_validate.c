/*
 * Whole-state invariant validation.
 */

#include "game_internal.h"

static const char *tactical_positions_error(const game_state *game)
{
    int first;
    int second;
    for (first = 0; first < CHUM_CREW_COUNT; ++first) {
        const chum_crew_member *member = &game->crew[first];
        if (!member_conscious(member)) continue;
        if (!battle_tile_open(game, member->battle_x, member->battle_y))
            return "active crew occupies blocked tactical terrain";
        for (second = first + 1; second < CHUM_CREW_COUNT; ++second)
            if (member_conscious(&game->crew[second]) &&
                game->crew[second].battle_x == member->battle_x &&
                game->crew[second].battle_y == member->battle_y)
                return "active crew tactical positions overlap";
        for (second = 0; second < game->enemy_count; ++second)
            if (game->enemies[second].hp > 0 &&
                game->enemies[second].x == member->battle_x &&
                game->enemies[second].y == member->battle_y)
                return "crew and hostile tactical positions overlap";
    }
    for (first = 0; first < game->enemy_count; ++first) {
        const chum_enemy *enemy = &game->enemies[first];
        if (enemy->hp <= 0) continue;
        if (!battle_tile_open(game, enemy->x, enemy->y))
            return "hostile occupies blocked tactical terrain";
        for (second = first + 1; second < game->enemy_count; ++second)
            if (game->enemies[second].hp > 0 &&
                game->enemies[second].x == enemy->x &&
                game->enemies[second].y == enemy->y)
                return "hostile tactical positions overlap";
    }
    return NULL;
}

bool game_validate(const game_state *game, char *error, size_t error_size)
{
    const char *message = NULL;
    const chum_cinematic *cinematic = NULL;
    const chum_interlude *interlude = NULL;
    const char *tactical_error = NULL;
    uint32_t valid_cinematic_mask;
    int cinematic_count = game_content_cinematic_count();
    int index;
    bool living = false;
    uint64_t valid_equipment_mask =
        (UINT64_C(1) << CHUM_EQUIPMENT_COUNT) - UINT64_C(1);
    uint32_t valid_spell_mask =
        (UINT32_C(1) << CHUM_SPELL_COUNT) - UINT32_C(1);
    uint32_t valid_program_mask =
        (UINT32_C(1) << CHUM_PROGRAM_COUNT) - UINT32_C(1);
    uint32_t valid_matrix_file_mask =
        (UINT32_C(1) << CHUM_MATRIX_FILE_COUNT) - UINT32_C(1);
    uint32_t active_runner_mask = 0u;
    uint64_t valid_cyberware_mask = UINT64_C(0);
    uint32_t valid_contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    uint32_t valid_clue_mask =
        (UINT32_C(1) << CHUM_CLUE_COUNT) - UINT32_C(1);
    uint32_t valid_map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    uint32_t valid_key_item_mask =
        (UINT32_C(1) << CHUM_KEY_ITEM_COUNT) - UINT32_C(1);
    uint32_t seen_callback_flags = 0u;
    uint32_t pending_callback_flags = 0u;
    int pending_callback_runner = -1;
    valid_cinematic_mask =
        cinematic_count >= 32 ? UINT32_MAX :
        (UINT32_C(1) << (unsigned int)cinematic_count) - UINT32_C(1);
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->capacity_cost > 0)
            valid_cyberware_mask |= equipment_bit(index);
    }
    if (!game) message = "state pointer is null";
    if (!message &&
        (game->input_prompt_device < GAME_PROMPT_KEYBOARD ||
         game->input_prompt_device > GAME_PROMPT_CONTROLLER ||
         game->input_command_cursor < 0 ||
         game->input_command_cursor > 63 ||
         game->matrix_map_visible < 0 ||
         game->matrix_map_visible > 1))
        message = "transient input state is invalid";
    if (!message && !game_content_validate(NULL, 0u))
        message = "compiled content is invalid";
    if (!message &&
        (game->area_id < 0 || game->area_id >= CHUM_AREA_COUNT ||
         (game->mode == GAME_MODE_ENCOUNTER ?
          !battle_tile_open(game, game->player_x, game->player_y) :
          !tile_walkable(game, game->player_x, game->player_y))))
        message = "world position or area is invalid";
    if (!message &&
        ((game->contact_mask & ~valid_contact_mask) != 0u ||
         (game->clue_mask & ~valid_clue_mask) != 0u ||
         (game->map_mask & ~valid_map_mask) != 0u ||
         (game->key_item_mask & ~valid_key_item_mask) != 0u ||
         (game->contact_mask & UINT32_C(1)) == 0u ||
         (game->map_mask & UINT32_C(1)) == 0u ||
         (game->map_mask &
          (UINT32_C(1) << (unsigned int)game->area_id)) == 0u))
        message = "terminal knowledge masks are invalid";
    if (!message && (game->credits < 0 || game->reputation < 0 ||
                     game->mission_stage < 0 ||
                     game->mission_stage > CHUM_MISSION_COUNT))
        message = "career counters are invalid";
    if (!message && (game->mission_id < -1 ||
                     game->mission_id >= CHUM_MISSION_COUNT ||
                     game->mission_phase < 0 || game->mission_phase > 4 ||
                     (game->mission_id < 0 && game->mission_phase != 0)))
        message = "mission state is invalid";
    if (!message && (game->dialogue_id < -1 ||
                     game->dialogue_id >= CHUM_DIALOGUE_COUNT))
        message = "dialogue state is invalid";
    if (!message) {
        seen_callback_flags =
            game->dialogue_flags & CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK;
        if (seen_callback_flags != 0u &&
            !safehouse_callback_reveal_seen(game))
            message = "safehouse callback history precedes its reveal";
        for (index = 0;
             !message && index < CHUM_RECRUITABLE_RUNNER_COUNT;
             ++index) {
            const chum_recruitable_runner *runner =
                game_content_recruitable_runner(index);
            if ((seen_callback_flags & safehouse_callback_bit(
                    index, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT)) != 0u &&
                (!runner || game->mission_stage < runner->unlock_stage))
                message =
                    "safehouse callback history precedes runner unlock";
        }
    }
    if (!message) {
        const chum_recruitable_runner *pending_runner;
        int pending_slot;
        pending_callback_flags =
            game->dialogue_flags &
            CHUM_SAFEHOUSE_CALLBACK_PENDING_MASK;
        pending_callback_runner =
            game_safehouse_callback_pending_runner(game);
        pending_runner = pending_callback_runner >= 0 ?
            game_content_recruitable_runner(pending_callback_runner) :
            NULL;
        pending_slot = pending_callback_runner >= 0 ?
            roster_slot_for_runner(game, pending_callback_runner) : -1;
        if (pending_callback_flags != 0u &&
            (pending_callback_runner < 0 ||
             !pending_runner ||
             game->mission_stage < pending_runner->unlock_stage ||
             game->mode != GAME_MODE_SERVICES ||
             !safehouse_access(game) ||
             !safehouse_callback_reveal_seen(game) ||
             pending_slot < 0 ||
             !member_conscious(&game->crew[pending_slot]) ||
             game_safehouse_callback_seen(
                 game, pending_callback_runner)))
            message = "safehouse callback state is invalid";
    }
    if (!message &&
        (game->dialogue_cursor < 0 ||
         game->dialogue_cursor >= CHUM_DIALOGUE_CHOICE_MAX ||
         (game->mode != GAME_MODE_DIALOGUE &&
          game->dialogue_cursor != 0) ||
         (game->mode == GAME_MODE_DIALOGUE &&
          (size_t)game->dialogue_cursor >=
              game_content_dialogue(game->dialogue_id)->choice_count) ||
         (game->dialogue_choice_history &
          ~((UINT32_C(1) << (CHUM_DIALOGUE_COUNT * 2)) -
            UINT32_C(1))) != 0u))
        message = "dialogue choice state is invalid";
    for (index = 0; !message && index < CHUM_DIALOGUE_COUNT; ++index) {
        int recorded = game_dialogue_recorded_choice(game, index);
        bool settled =
            (game->dialogue_flags &
             (UINT32_C(1) << (unsigned int)index)) != 0u;
        if ((recorded >= 0) != settled ||
            (recorded >= 0 &&
             (size_t)recorded >=
                 game_content_dialogue(index)->choice_count))
            message = "dialogue choice history is inconsistent";
    }
    for (index = 0; !message && index < CHUM_ITEM_COUNT; ++index)
        if (game->inventory[index] < 0 || game->inventory[index] > 99)
            message = "inventory quantity is invalid";
    for (index = 0; !message && index < CHUM_AMMO_COUNT; ++index)
        if (game->stash_ammo[index] < 0 ||
            game->stash_ammo[index] > 999)
            message = "stash ammunition is invalid";
    if (!message &&
        ((game->stash_equipment_mask & ~valid_equipment_mask) != 0u ||
         game_inventory_load(game, -1) > CHUM_STASH_CAPACITY))
        message = "group stash capacity or ownership is invalid";
    if (!message && (game->active_crew < 0 ||
                     game->active_crew >= CHUM_CREW_COUNT ||
                     game->action_points < 0 ||
                     game->action_points > CHUM_MAX_ACTION_POINTS))
        message = "active crew or action points are invalid";
    for (index = 0; !message && index < CHUM_CREW_COUNT; ++index) {
        int runner_id = game->crew_runner_ids[index];
        uint32_t bit;
        if (runner_id < 0 ||
            runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT ||
            (index == 0 && runner_id != 0)) {
            message = "active runner mapping is invalid";
            continue;
        }
        bit = UINT32_C(1) << (unsigned int)runner_id;
        if ((active_runner_mask & bit) != 0u)
            message = "active runner mapping is duplicated";
        active_runner_mask |= bit;
    }
    if (!message &&
        !member_conscious(&game->crew[game->active_crew]))
        message = "selected active crew member is not conscious";
    for (index = 0; !message && index < CHUM_CREW_COUNT; ++index) {
        const chum_crew_member *member = &game->crew[index];
        const chum_equipment *weapon = game_content_equipment(member->weapon_id);
        const chum_equipment *armor = game_content_equipment(member->armor_id);
        const chum_equipment *cyber = game_content_equipment(member->cyberware_id);
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        chum_derived_stats derived;
        int record;
        if (member->max_hp < 1 || member->hp < 0 || member->hp > member->max_hp)
            message = "crew HP is invalid";
        else if (member->max_edge < 1 || member->edge < 0 ||
                 member->edge > member->max_edge)
            message = "crew Edge is invalid";
        else if (member->armor < 0 || member->armor > 12 ||
                 member->cyberware < 0 || member->cyberware > 12 ||
                 member->loyalty < 0 || member->loyalty > CHUM_MAX_LOYALTY ||
                 member->xp < 0 || member->xp >= 40 ||
                 member->advancement < 0 ||
                 member->advancement > CHUM_ADVANCEMENT_MAX ||
                 member->deck_condition < 0 ||
                 !deck ||
                 member->deck_condition > deck->max_condition)
            message = "crew advancement is invalid";
        else if (!game_validate_build(member, NULL, 0u) ||
                 !game_derive_stats(member, &derived) ||
                 member->max_hp != derived.physical_max ||
                 member->max_stun != derived.stun_max ||
                 member->stun < 0 || member->stun > member->max_stun)
            message = "crew build or derived statistics are invalid";
        else if (!weapon || weapon->slot != CHUM_SLOT_WEAPON ||
                 !armor || armor->slot != CHUM_SLOT_ARMOR ||
                 !cyber || cyber->slot != CHUM_SLOT_CYBERWARE)
            message = "crew loadout is invalid";
        else if ((member->owned_equipment_mask & ~valid_equipment_mask) != 0u ||
                 (member->owned_equipment_mask &
                  equipment_bit(member->weapon_id)) == 0u ||
                 (member->owned_equipment_mask &
                  equipment_bit(member->armor_id)) == 0u ||
                 (member->owned_equipment_mask &
                  equipment_bit(member->cyberware_id)) == 0u)
            message = "crew loadout ownership is invalid";
        else if ((member->installed_cyberware_mask &
                  ~valid_cyberware_mask) != 0u ||
                 (member->integrated_cyberware_mask &
                  ~valid_cyberware_mask) != 0u ||
                 (member->installed_cyberware_mask &
                  ~member->owned_equipment_mask) != 0u ||
                 (member->installed_cyberware_mask &
                  ~member->integrated_cyberware_mask) != 0u ||
                 game_cyberware_capacity_used(member) < 0 ||
                 game_cyberware_capacity_used(member) >
                    CHUM_CYBERWARE_CAPACITY ||
                 (member->installed_cyberware_mask == 0u &&
                  member->cyberware_id != CHUM_UNAUGMENTED_EQUIPMENT) ||
                 (member->installed_cyberware_mask != 0u &&
                  (member->installed_cyberware_mask &
                   equipment_bit(member->cyberware_id)) == 0u))
            message = "crew cyberware capacity or integration is invalid";
        else if ((member->known_spell_mask & ~valid_spell_mask) != 0u ||
                 (member->active_spell < -1 ||
                  member->active_spell >= CHUM_SPELL_COUNT) ||
                 (member->known_spell_mask == 0u &&
                  member->active_spell != -1) ||
                 (member->active_spell >= 0 &&
                  (member->known_spell_mask &
                   spell_bit(member->active_spell)) == 0u) ||
                 member->sustained_spell < -1 ||
                 member->sustained_spell >= CHUM_SPELL_COUNT ||
                 (member->sustained_spell >= 0 &&
                  ((member->known_spell_mask &
                    spell_bit(member->sustained_spell)) == 0u ||
                   !game_content_spell(member->sustained_spell) ||
                   !game_content_spell(member->sustained_spell)->sustained)) ||
                 member->magic_barrier < 0 ||
                 member->magic_barrier > 100 ||
                 (member->magic_barrier > 0 &&
                  (member->sustained_spell < 0 ||
                   game_content_spell(member->sustained_spell)->role !=
                    CHUM_SPELL_DEFENSIVE)) ||
                 (!member_conscious(member) &&
                  (member->sustained_spell >= 0 ||
                   member->magic_barrier > 0)))
            message = "crew spell loadout or sustained effect is invalid";
        else if ((member->program_library_mask & ~valid_program_mask) != 0u ||
                 (member->active_program_mask &
                  ~member->program_library_mask) != 0u ||
                 member->active_program_mask == 0u ||
                 (member->matrix_file_mask & ~valid_matrix_file_mask) != 0u ||
                 game_program_memory_used(member) > deck->memory ||
                 game_matrix_storage_used(member) > deck->storage)
            message = "crew deck memory, library, or storage is invalid";
        else if (member->availability < 0 || member->availability > 100 ||
                 member->fee < 0 || member->fee > 9999 ||
                 member->recovery_runs < 0 || member->recovery_runs > 99 ||
                 member->runner_state < CHUM_RUNNER_ACTIVE ||
                 member->runner_state > CHUM_RUNNER_LOST ||
                 ((member->runner_state == CHUM_RUNNER_ACTIVE ||
                   member->runner_state == CHUM_RUNNER_AVAILABLE ||
                   member->runner_state == CHUM_RUNNER_RECOVERING) &&
                  (member->hp <= 0 ||
                   member->stun >= member->max_stun)) ||
                 ((member->runner_state == CHUM_RUNNER_ACTIVE ||
                   member->runner_state == CHUM_RUNNER_AVAILABLE ||
                   member->runner_state == CHUM_RUNNER_INCAPACITATED ||
                   member->runner_state == CHUM_RUNNER_CAPTURED ||
                   member->runner_state == CHUM_RUNNER_LOST) &&
                  member->recovery_runs != 0) ||
                 (member->runner_state == CHUM_RUNNER_RECOVERING &&
                  member->recovery_runs == 0) ||
                 (member->runner_state == CHUM_RUNNER_INCAPACITATED &&
                  member->hp > 0 &&
                  member->stun < member->max_stun) ||
                 ((member->runner_state == CHUM_RUNNER_CAPTURED ||
                   member->runner_state == CHUM_RUNNER_LOST) &&
                  (member->hp != 0 ||
                   member->stun != member->max_stun)) ||
                 (member->runner_state == CHUM_RUNNER_LOST &&
                  member->availability != 0))
            message = "crew roster state is invalid";
        else if (member->status < CHUM_STATUS_CLEAR ||
                 member->status > CHUM_STATUS_SUPPRESSED ||
                 member->overwatch < 0 || member->overwatch > 1)
            message = "crew tactical state is invalid";
        else if (member->battle_x < 0 || member->battle_x >= CHUM_ENCOUNTER_COLUMNS ||
                 member->battle_y < 0 || member->battle_y >= CHUM_ENCOUNTER_ROWS)
            message = "crew battle position is invalid";
        for (record = 0;
             !message && record < CHUM_PROGRAM_COUNT; ++record) {
            const chum_program_record *program =
                game_content_program(record);
            if (member->program_cooldown[record] < 0 ||
                member->program_cooldown[record] > 99 ||
                ((member->program_library_mask & program_bit(record)) != 0u &&
                 (!program || program->minimum_tier > deck->tier)))
                message = "crew program compatibility or cooldown is invalid";
        }
        for (record = 0; !message && record < CHUM_ITEM_COUNT; ++record)
            if (member->inventory[record] < 0 ||
                member->inventory[record] > 99)
                message = "personal item quantity is invalid";
        for (record = 0; !message && record < CHUM_AMMO_COUNT; ++record)
            if (member->ammo[record] < 0 || member->ammo[record] > 999)
                message = "personal ammunition is invalid";
        for (record = 0;
             !message && record < CHUM_EQUIPMENT_COUNT; ++record) {
            const chum_equipment *equipment =
                game_content_equipment(record);
            if (!equipment) {
                message = "personal weapon record is invalid";
            } else if (equipment->slot == CHUM_SLOT_WEAPON) {
                bool owned =
                    (member->owned_equipment_mask &
                     equipment_bit(record)) != 0u;
                if (member->weapon_ammo[record] < 0 ||
                    member->weapon_ammo[record] > equipment->magazine ||
                    (!owned && member->weapon_ammo[record] != 0))
                    message = "personal magazine state is invalid";
            } else if (member->weapon_ammo[record] != 0) {
                message = "non-weapon magazine state is invalid";
            }
        }
        if (!message &&
            game_inventory_load(game, index) >
                game_inventory_capacity(game, index))
            message = "personal inventory capacity is exceeded";
        if (!message &&
            (game->crew_posture[index] < CHUM_POSTURE_HOLD ||
             game->crew_posture[index] > CHUM_POSTURE_AGGRESSIVE))
            message = "runner posture is invalid";
        if (member_conscious(member)) living = true;
    }
    if (!message && !living) message = "the entire crew is down";
    if (!message && (game->mode < GAME_MODE_WORLD ||
                     game->mode > GAME_MODE_TERMINAL))
        message = "game mode is invalid";
    if (!message &&
        (game->starter_archetype < 0 ||
         game->starter_archetype >= CHUM_STARTER_ARCHETYPE_COUNT ||
         game->onboarding_page < 0 || game->onboarding_page > 2 ||
         game->tutorial_complete < 0 || game->tutorial_complete > 1 ||
         (game->mode == GAME_MODE_NEW_GAME &&
          game->tutorial_complete != 0) ||
         (game->mode != GAME_MODE_NEW_GAME &&
          (game->tutorial_complete != 1 || game->onboarding_page != 0))))
        message = "new-game onboarding state is invalid";
    if (!message &&
        (game->character_crew < 0 ||
         game->character_crew >= CHUM_CREW_COUNT ||
         game->character_section < CHUM_CHARACTER_ATTRIBUTES ||
         game->character_section >= CHUM_CHARACTER_SECTION_COUNT ||
         game->character_cursor < 0 ||
         game->character_cursor >=
            character_section_size(game->character_section)))
        message = "character sheet state is invalid";
    if (!message &&
        (game->economy_owner < -1 ||
         game->economy_owner >= CHUM_CREW_COUNT ||
         game->economy_section < CHUM_INVENTORY_ITEMS ||
         game->economy_section > CHUM_INVENTORY_EQUIPMENT ||
         game->economy_cursor < 0 ||
         game->economy_cursor >= section_count(game->economy_section) ||
         game->service_cursor < 0 ||
         game->service_cursor >= CHUM_SERVICE_COUNT ||
         game->service_option < 0 ||
         game->service_option >=
            (game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT ?
             CHUM_PROGRAM_COUNT : CHUM_EQUIPMENT_COUNT) ||
         game->vendor_id < -1 || game->vendor_id >= CHUM_VENDOR_COUNT))
        message = "economy menu state is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT &&
        game->service_option >= CHUM_RECRUITABLE_RUNNER_COUNT)
        message = "runner-contract selection is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_SPELL_TRAINING &&
        game->service_option >= CHUM_SPELL_COUNT)
        message = "spell-training selection is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT &&
        game->service_option >= CHUM_PROGRAM_COUNT)
        message = "program-loadout selection is invalid";
    if (!message && game->mode == GAME_MODE_SERVICES &&
        game->service_cursor == CHUM_SERVICE_DECK_UPGRADE &&
        game->service_option >= CHUM_CYBERDECK_COUNT)
        message = "deck-upgrade selection is invalid";
    if (!message &&
        ((game->mode == GAME_MODE_VENDOR) != (game->vendor_id >= 0)))
        message = "vendor mode is inconsistent";
    if (!message &&
        ((game->mode == GAME_MODE_VENDOR ||
          game->mode == GAME_MODE_SERVICES) &&
         game->economy_owner < 0))
        message = "economy menu has no selected runner";
    if (!message && game->mode == GAME_MODE_VENDOR &&
        !vendor_policy_accessible(
            game, game_content_vendor(game->vendor_id)))
        message = "active vendor policy is invalid";
    if (!message &&
        ((game->mode == GAME_MODE_SERVICES &&
          !service_access(game)) ||
         (game->mode == GAME_MODE_INVENTORY &&
          game->economy_owner < 0 &&
          !game_service_available(game, CHUM_SERVICE_STASH))))
        message = "safehouse economy access is invalid";
    if (!message &&
        (game->campaign_hour < 0 || game->campaign_hour > 999999 ||
         game->contract_history_count < 0 ||
         game->contract_history_count > CHUM_CONTRACT_HISTORY_COUNT ||
         game->terminal_section < CHUM_TERMINAL_ACTIVE ||
         game->terminal_section >= CHUM_TERMINAL_SECTION_COUNT ||
         game->terminal_cursor < 0 ||
         game->terminal_cursor > CHUM_CONTACT_COUNT ||
         !game_contract_valid(&game->story_contract) ||
         !game_contract_valid(&game->generated_contract)))
        message = "contract or terminal state is invalid";
    for (index = 0; !message && index < CHUM_FACTION_COUNT; ++index)
        if (game->faction_reputation[index] < -10 ||
            game->faction_reputation[index] > 10)
            message = "faction reputation is invalid";
    for (index = 0; !message && index < CHUM_CONTACT_COUNT; ++index)
        if (game->contact_reputation[index] < -10 ||
            game->contact_reputation[index] > 10)
            message = "contact reputation is invalid";
    for (index = 0;
         !message && index < CHUM_CONTRACT_HISTORY_COUNT; ++index) {
        if (index < game->contract_history_count) {
            if (!game_contract_valid(&game->contract_history[index]) ||
                game->contract_history[index].state !=
                    CHUM_CONTRACT_SETTLED)
                message = "contract history is invalid";
        } else if (game->contract_history[index].state !=
                   CHUM_CONTRACT_EMPTY) {
            message = "unused contract history is not empty";
        }
    }
    if (!message &&
        (game->player_facing < GAME_PLAYER_DOWN ||
         game->player_facing > GAME_PLAYER_UP ||
         game->player_offset_x < -CHUM_WORLD_POSITION_SCALE / 2 ||
         game->player_offset_x >= CHUM_WORLD_POSITION_SCALE / 2 ||
         game->player_offset_y < -CHUM_WORLD_POSITION_SCALE / 2 ||
         game->player_offset_y >= CHUM_WORLD_POSITION_SCALE / 2 ||
         game->movement_held < 0 ||
         (game->movement_held & ~CHUM_MOVEMENT_MASK) != 0 ||
         game->walk_ticks > 12u))
        message = "player fixed-step movement state is invalid";
    for (index = 0; !message && index < CHUM_CREW_COUNT; ++index)
        if (game->encounter_crew_offset_x[index] <
                -CHUM_WORLD_POSITION_SCALE ||
            game->encounter_crew_offset_x[index] >
                CHUM_WORLD_POSITION_SCALE ||
            game->encounter_crew_offset_y[index] <
                -CHUM_WORLD_POSITION_SCALE ||
            game->encounter_crew_offset_y[index] >
                CHUM_WORLD_POSITION_SCALE ||
            (game->mode != GAME_MODE_ENCOUNTER &&
             (game->encounter_crew_offset_x[index] != 0 ||
              game->encounter_crew_offset_y[index] != 0)))
            message = "crew subcell encounter position is invalid";
    for (index = 0; !message && index < CHUM_ENEMY_MAX; ++index)
        if (game->encounter_enemy_offset_x[index] <
                -CHUM_WORLD_POSITION_SCALE ||
            game->encounter_enemy_offset_x[index] >
                CHUM_WORLD_POSITION_SCALE ||
            game->encounter_enemy_offset_y[index] <
                -CHUM_WORLD_POSITION_SCALE ||
            game->encounter_enemy_offset_y[index] >
                CHUM_WORLD_POSITION_SCALE ||
            (game->mode != GAME_MODE_ENCOUNTER &&
             (game->encounter_enemy_offset_x[index] != 0 ||
              game->encounter_enemy_offset_y[index] != 0)))
            message = "hostile subcell encounter position is invalid";
    if (!message && ((game->mode == GAME_MODE_DIALOGUE) !=
                     (game->dialogue_id >= 0)))
        message = "dialogue mode is inconsistent";
    if (!message && (game->cinematic_seen_mask & ~valid_cinematic_mask) != 0u)
        message = "cinematic history contains unknown scenes";
    if (!message && (game->cinematic_reduced_motion < 0 ||
                     game->cinematic_reduced_motion > 1 ||
                     game->cinematic_skip_held < 0 ||
                     game->cinematic_skip_held > 1 ||
                     game->cinematic_skip_ticks < 0 ||
                     game->cinematic_skip_ticks > CHUM_CINEMATIC_SKIP_TICKS))
        message = "cinematic accessibility state is invalid";
    if (!message &&
        (game->accessibility_text_speed < GAME_TEXT_SPEED_SLOW ||
         game->accessibility_text_speed > GAME_TEXT_SPEED_INSTANT ||
         game->accessibility_battle_speed <
             GAME_BATTLE_SPEED_DELIBERATE ||
         game->accessibility_battle_speed > GAME_BATTLE_SPEED_FAST ||
         game->accessibility_reduced_flash < 0 ||
         game->accessibility_reduced_flash > 1 ||
         game->accessibility_hold_actions < GAME_HOLD_ACTIONS_HOLD ||
         game->accessibility_hold_actions > GAME_HOLD_ACTIONS_TOGGLE ||
         game->accessibility_tactical_assist <
             GAME_TACTICAL_ASSIST_PREVIEW ||
         game->accessibility_tactical_assist >
             GAME_TACTICAL_ASSIST_QUICK))
        message = "session accessibility state is invalid";
    if (!message && game->mode == GAME_MODE_CINEMATIC) {
        cinematic = game_content_cinematic(game->cinematic_id);
        if (!cinematic || game->cinematic_page < 0 ||
            (size_t)game->cinematic_page >= cinematic->caption_count ||
            (game->cinematic_return_mode != GAME_MODE_WORLD &&
             game->cinematic_return_mode != GAME_MODE_JOURNAL))
            message = "active cinematic state is invalid";
    }
    if (!message && game->mode != GAME_MODE_CINEMATIC &&
        (game->cinematic_id != -1 || game->cinematic_page != 0 ||
         game->cinematic_elapsed_ticks != 0u ||
         game->cinematic_skip_held != 0 ||
         game->cinematic_skip_ticks != 0))
        message = "inactive cinematic state is inconsistent";
    if (!message && game->cinematic_journal_cursor != -1 &&
        (game->cinematic_journal_cursor < 0 ||
         game->cinematic_journal_cursor >= cinematic_count ||
         (game->cinematic_seen_mask &
          cinematic_bit(game->cinematic_journal_cursor)) == 0u))
        message = "cinematic journal cursor is invalid";
    if (!message && game->mode == GAME_MODE_JOURNAL &&
        game->cinematic_journal_cursor < 0)
        message = "cinematic journal has no selected scene";
    if (!message && game->mode == GAME_MODE_CINEMATIC &&
        game->cinematic_return_mode == GAME_MODE_JOURNAL &&
        game->cinematic_journal_cursor < 0)
        message = "cinematic replay return state is invalid";
    if (!message && game->mode == GAME_MODE_INTERLUDE) {
        interlude = game_content_interlude(game->interlude_id);
        if (!interlude || game->interlude_page < 0 ||
            (size_t)game->interlude_page >= interlude->page_count)
            message = "active interlude state is invalid";
    }
    if (!message && game->mode != GAME_MODE_INTERLUDE &&
        (game->interlude_id != -1 || game->interlude_page != 0))
        message = "inactive interlude state is inconsistent";
    if (!message && (game->trace < 0 || game->trace > 100 ||
                     game->cover < 0 || game->cover > 3 ||
                     game->enemy_disabled_turns < 0 ||
                     game->enemy_disabled_turns > 1 ||
                     game->combat_cadence_ticks >=
                         CHUM_COMBAT_CADENCE_TICKS ||
                     game->combat_paused < 0 ||
                     game->combat_paused > 1 ||
                     game->enemy_count < 0 || game->enemy_count > CHUM_ENEMY_MAX ||
                     game->combat_round < 0 || game->flash_ticks < 0 ||
                     game->flash_ticks > 8))
        message = "tactical counters are invalid";
    if (!message && !special_feedback_valid(game))
        message = "special feedback presentation is invalid";
    if (!message &&
        (game->standard_attack_ticks < 0 ||
         game->standard_attack_ticks > CHUM_STANDARD_ATTACK_TICKS ||
         (game->standard_attack_ticks == 0 &&
          (game->standard_attack_actor != -1 ||
           game->standard_attack_target != -1)) ||
         (game->standard_attack_ticks > 0 &&
          (game->mode != GAME_MODE_ENCOUNTER ||
           game->standard_attack_actor < 0 ||
           game->standard_attack_actor >= CHUM_CREW_COUNT ||
           (game->standard_attack_target >= 0 ?
            game->standard_attack_target >= game->enemy_count :
            !game_standard_attack_melee_target(game, NULL))))))
        message = "standard attack presentation is invalid";
    if (!message &&
        (game->enemy_attack_ticks < 0 ||
         game->enemy_attack_ticks > CHUM_ENEMY_ATTACK_TICKS ||
         (game->enemy_attack_ticks == 0 &&
          (game->enemy_attack_actor != -1 ||
           game->enemy_attack_target != -1 ||
           game->enemy_attack_damage != 0)) ||
         (game->enemy_attack_ticks > 0 &&
          (game->mode != GAME_MODE_ENCOUNTER ||
           game->enemy_attack_actor < 0 ||
           game->enemy_attack_actor >= game->enemy_count ||
           game->enemy_attack_target < 0 ||
           game->enemy_attack_target >= CHUM_CREW_COUNT ||
           game->enemy_attack_damage < 1))))
        message = "enemy attack presentation is invalid";
    if (!message &&
        ((game->standard_aim_actor == -1) !=
         (game->standard_aim_target == -1) ||
         (game->standard_aim_actor >= 0 &&
          (game->mode != GAME_MODE_ENCOUNTER ||
           game->standard_aim_actor >= CHUM_CREW_COUNT ||
           game->standard_aim_target < 0 ||
           game->standard_aim_target >= game->enemy_count ||
           !member_conscious(
               &game->crew[game->standard_aim_actor]) ||
           !enemy_active(
               &game->enemies[game->standard_aim_target])))))
        message = "standard attack aim is invalid";
    for (index = 0; !message && index < game->enemy_count; ++index) {
        const chum_enemy *enemy = &game->enemies[index];
        if (!game_content_enemy(enemy->archetype) || enemy->max_hp < 1 ||
            enemy->hp < 0 || enemy->hp > enemy->max_hp || enemy->armor < 0 ||
            enemy->status < CHUM_STATUS_CLEAR ||
            enemy->status > CHUM_STATUS_SUPPRESSED ||
            enemy->x < 0 || enemy->x >= CHUM_ENCOUNTER_COLUMNS ||
            enemy->y < 0 || enemy->y >= CHUM_ENCOUNTER_ROWS ||
            enemy->alert < 0 || enemy->alert > 1 ||
            enemy->magazine < 0 || enemy->magazine > 3 ||
            enemy->reserve_ammo < 0 || enemy->reserve_ammo > 99 ||
            enemy->morale < 0 || enemy->morale > 100 ||
            enemy->surrendered < 0 || enemy->surrendered > 1 ||
            (enemy->surrendered && enemy->morale != 0))
            message = "enemy tactical state is invalid";
    }
    if (!message &&
        (game->facility_area < -1 ||
         game->facility_area >= CHUM_DISTRICT_COUNT ||
         game->facility_alert < CHUM_ALERT_UNAWARE ||
         game->facility_alert > CHUM_ALERT_LOCKDOWN ||
         game->facility_awareness < 0 || game->facility_awareness > 100 ||
         game->facility_noise < 0 || game->facility_noise > 100 ||
         game->stealth_mode < 0 || game->stealth_mode > 1 ||
         game->sensors_disabled < 0 || game->sensors_disabled > 1 ||
         game->facility_clearance < 0 || game->facility_clearance > 1 ||
         game->facility_door_open < 0 || game->facility_door_open > 1 ||
         game->facility_objective_secured < 0 ||
         game->facility_objective_secured > 1 ||
         game->facility_route < CHUM_FACILITY_NONE ||
         game->facility_route > CHUM_FACILITY_MAGICAL ||
         game->encounter_origin < CHUM_ENCOUNTER_WORLD ||
         game->encounter_origin > CHUM_ENCOUNTER_MAGICAL ||
         game->reinforcement_timer < 0 ||
         game->reinforcement_timer > 12 ||
         game->reinforcement_waves < 0 ||
         game->reinforcement_waves > 99 ||
         game->escape_pressure < 0 || game->escape_pressure > 99 ||
         game->captured_hostiles < 0 ||
         game->captured_hostiles > 99 ||
         (game->facility_area < 0 &&
          (game->facility_alert != CHUM_ALERT_UNAWARE ||
           game->facility_awareness != 0 ||
           game->facility_noise != 0 ||
           game->stealth_mode != 0 ||
           game->sensors_disabled != 0 ||
           game->facility_clearance != 0 ||
           game->facility_door_open != 0 ||
           game->facility_objective_secured != 0 ||
           game->facility_route != CHUM_FACILITY_NONE ||
           game->reinforcement_timer != 0 ||
           game->reinforcement_waves != 0 ||
           game->escape_pressure != 0))))
        message = "facility security state is invalid";
    if (!message && (game->matrix_return_mode != GAME_MODE_WORLD &&
                     game->matrix_return_mode != GAME_MODE_ENCOUNTER))
        message = "matrix return mode is invalid";
    if (!message &&
        (game->matrix_operator < 0 ||
         game->matrix_operator >= CHUM_CREW_COUNT ||
         (game->mode == GAME_MODE_MATRIX &&
          (!member_conscious(&game->crew[game->matrix_operator]) ||
           game->crew[game->matrix_operator].deck_condition <= 0))))
        message = "matrix operator is invalid";
    if (!message && (game->extraction_ready < 0 ||
                     game->extraction_ready > 1 ||
                     (game->extraction_ready != 0 &&
                      (game->mission_id < 0 || game->mission_phase != 4))))
        message = "extraction state is invalid";
    if (!message &&
        (game->mode == GAME_MODE_ENCOUNTER ||
         (game->mode == GAME_MODE_MATRIX &&
          game->matrix_return_mode == GAME_MODE_ENCOUNTER))) {
        if (game->enemy_count < 1)
            message = "active encounter has no hostile records";
        else if (enemies_alive(game) &&
                 (game->target_enemy < 0 ||
                  game->target_enemy >= game->enemy_count ||
                  !enemy_active(
                      &game->enemies[game->target_enemy])))
            message = "active encounter target is invalid";
        else if (!enemies_alive(game) &&
                 (!facility_battle(game) ||
                  game->facility_objective_secured ||
                  game->target_enemy != -1))
            message = "cleared facility encounter state is invalid";
        else if ((tactical_error =
                      tactical_positions_error(game)) != NULL)
            message = tactical_error;
    }
    if (!message && (game->matrix_x < 0 ||
                     game->matrix_x >= CHUM_MATRIX_COLUMNS ||
                     game->matrix_y < 0 ||
                     game->matrix_y >= CHUM_MATRIX_ROWS ||
                     game->matrix_ice_hp < 0 || game->matrix_progress < 0 ||
                     game->matrix_progress > 2 || game->matrix_ap < 0 ||
                     game->matrix_ap > CHUM_MATRIX_MAX_AP + 1 ||
                     game->matrix_program < CHUM_PROGRAM_SPOOF ||
                     game->matrix_program > CHUM_PROGRAM_PURGE ||
                     game->matrix_ice_id < -1 ||
                     game->matrix_ice_id >= CHUM_MATRIX_ICE_COUNT ||
                     (game->matrix_ice_hp > 0 &&
                      game->matrix_ice_id < 0) ||
                     game->matrix_blocked < 0 ||
                     game->matrix_blocked > 1 ||
                     game->matrix_system_id < 0 ||
                     game->matrix_system_id >= CHUM_MATRIX_SYSTEM_COUNT ||
                     game->matrix_objective_id < 0 ||
                     game->matrix_objective_id >=
                        CHUM_MATRIX_OBJECTIVE_COUNT ||
                     game->matrix_procedural < 0 ||
                     game->matrix_procedural > 1 ||
                     game->matrix_owner < 0 ||
                     game->matrix_owner >= CHUM_FACTION_COUNT ||
                     game->matrix_tier < 0 || game->matrix_tier > 4 ||
                     game->matrix_alert_posture < CHUM_ALERT_UNAWARE ||
                     game->matrix_alert_posture > CHUM_ALERT_LOCKDOWN ||
                     game->matrix_persona < 0 ||
                     game->matrix_persona > game->matrix_persona_max ||
                     game->matrix_persona_max < 0 ||
                     game->matrix_persona_max > 200 ||
                     game->matrix_shield < 0 ||
                     game->matrix_shield > game->matrix_persona_max ||
                     game->matrix_trace_stage < CHUM_TRACE_CLEAR ||
                     game->matrix_trace_stage > CHUM_TRACE_RESOLVED ||
                     game->matrix_trace_consequence < 0 ||
                     game->matrix_trace_consequence > 1 ||
                     (game->matrix_mapped_high &
                      ~UINT32_C(0x80000007)) != 0u ||
                     (game->mode == GAME_MODE_MATRIX &&
                      (game->matrix_tier < 1 ||
                       game->matrix_system_seed == 0u ||
                       game->matrix_persona_max < 1 ||
                       game->matrix_persona < 1)) ||
                     (game->mode == GAME_MODE_MATRIX &&
                      !matrix_open(game, game->matrix_x, game->matrix_y))))
        message = "matrix state is invalid";
    if (message && error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    else if (!message && error && error_size)
        error[0] = '\0';
    return message == NULL;
}
