/*
 * Runner equipment, inventory, spells, derived stats, safehouse callbacks,
 * roster setup, and character advancement.
 */

#include "game_internal.h"

static int member_armor_carry_bonus(const chum_crew_member *member);

static int equipment_power(int id, chum_equipment_slot slot)
{
    const chum_equipment *item = game_content_equipment(id);
    return item && item->slot == slot ? item->power : 0;
}

static int member_armor_carry_bonus(const chum_crew_member *member)
{
    const chum_equipment *armor =
        member ? game_content_equipment(member->armor_id) : NULL;
    return armor && armor->slot == CHUM_SLOT_ARMOR ?
           armor->carry_bonus : 0;
}

int member_armor_stealth_modifier(const chum_crew_member *member)
{
    const chum_equipment *armor =
        member ? game_content_equipment(member->armor_id) : NULL;
    return armor && armor->slot == CHUM_SLOT_ARMOR ?
           armor->stealth_modifier : 0;
}

int member_armor(const chum_crew_member *member)
{
    int index;
    int augmentation = 0;
    if (!member) return 0;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment &&
            equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->cyberware_effect == CHUM_CYBERWARE_ARMOR &&
            (member->installed_cyberware_mask &
             equipment_bit(index)) != 0u)
            augmentation += equipment->power;
    }
    return member->armor +
           equipment_power(member->armor_id, CHUM_SLOT_ARMOR) +
           augmentation;
}

int member_cyberware_effect(
    const chum_crew_member *member, chum_cyberware_effect effect)
{
    int index;
    int power = 0;
    if (!member) return 0;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment &&
            equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->cyberware_effect == effect &&
            (member->installed_cyberware_mask &
             equipment_bit(index)) != 0u)
            power += equipment->power;
    }
    return power;
}

int member_cyberware(const chum_crew_member *member)
{
    int effect;
    int power = member ? member->cyberware : 0;
    for (effect = CHUM_CYBERWARE_REFLEX;
         effect <= CHUM_CYBERWARE_SENSOR; ++effect)
        power += member_cyberware_effect(
            member, (chum_cyberware_effect)effect);
    return power;
}

int game_cyberware_capacity_used(const chum_crew_member *member)
{
    int index;
    int used = 0;
    if (!member) return -1;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            (member->installed_cyberware_mask &
             equipment_bit(index)) != 0u)
            used += equipment->capacity_cost;
    }
    return used;
}

static int member_cyberware_strain(const chum_crew_member *member)
{
    int index;
    int strain = 0;
    if (!member) return 0;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            (member->integrated_cyberware_mask &
             equipment_bit(index)) != 0u)
            strain += equipment->capacity_cost;
    }
    return strain;
}

int game_magic_rating(const chum_crew_member *member)
{
    int rating;
    if (!member) return 0;
    rating =
        member->attributes[CHUM_ATTRIBUTE_WILL] +
        member->skills[CHUM_SKILL_MAGIC] * 2 -
        member_cyberware_strain(member) * 2;
    if (member->sustained_spell >= 0) rating -= 2;
    return maximum_int(0, rating);
}

int member_weapon_damage(const chum_crew_member *member)
{
    return equipment_power(member->weapon_id, CHUM_SLOT_WEAPON);
}

int game_standard_attack_raw_damage(game_state *game, int crew_index)
{
    const chum_crew_member *member;
    chum_derived_stats derived;
    int damage;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return 0;
    member = &game->crew[crew_index];
    damage = member_weapon_damage(member) +
             (game_derive_stats(member, &derived) ?
              derived.firearm_score / 8 : 0) +
             (int)(next_random(game) % UINT32_C(4));
    if (member->status == CHUM_STATUS_SUPPRESSED) damage -= 2;
    return damage;
}

int member_weapon_range(const chum_crew_member *member)
{
    const chum_equipment *weapon = game_content_equipment(member->weapon_id);
    return weapon && weapon->slot == CHUM_SLOT_WEAPON ? weapon->range : 4;
}

void advance_member(chum_crew_member *member)
{
    while (member->xp >= 40) {
        member->xp -= 40;
        member->advancement =
            minimum_int(CHUM_ADVANCEMENT_MAX, member->advancement + 4);
    }
}

bool game_equip(game_state *game, int crew_index,
                chum_equipment_slot slot, int equipment_id)
{
    chum_crew_member *member;
    const chum_equipment *equipment;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        slot < CHUM_SLOT_WEAPON || slot > CHUM_SLOT_CYBERWARE)
        return false;
    equipment = game_content_equipment(equipment_id);
    if (!equipment || equipment->slot != slot) return false;
    if (slot == CHUM_SLOT_CYBERWARE) return false;
    member = &game->crew[crew_index];
    if (!member_inventory_accessible(member)) return false;
    if ((member->owned_equipment_mask & equipment_bit(equipment_id)) == 0u)
        return false;
    if (slot == CHUM_SLOT_ARMOR &&
        game_inventory_load(game, crew_index) >
            CHUM_PERSONAL_CAPACITY + equipment->carry_bonus) {
        set_message(game, "That armor cannot carry the current load.");
        return false;
    }
    if (slot == CHUM_SLOT_WEAPON) member->weapon_id = equipment_id;
    else member->armor_id = equipment_id;
    (void)snprintf(game->message, sizeof game->message,
                   "%s equips %s.",
                   game_crew_member_name(game, crew_index),
                   equipment->name);
    return true;
}

game_event game_cycle_loadout(game_state *game, chum_equipment_slot slot)
{
    chum_crew_member *member;
    int current;
    int offset;
    if (!game || game->mode != GAME_MODE_WORLD ||
        slot < CHUM_SLOT_WEAPON || slot > CHUM_SLOT_CYBERWARE)
        return GAME_EVENT_NONE;
    if (slot == CHUM_SLOT_CYBERWARE) {
        set_message(game,
                    "Cyberware changes require the safehouse clinic.");
        return GAME_EVENT_CONFIRM;
    }
    member = &game->crew[game->active_crew];
    current = slot == CHUM_SLOT_WEAPON ? member->weapon_id :
              (slot == CHUM_SLOT_ARMOR ? member->armor_id :
                                         member->cyberware_id);
    for (offset = 1; offset <= CHUM_EQUIPMENT_COUNT; ++offset) {
        int candidate = (current + offset) % CHUM_EQUIPMENT_COUNT;
        const chum_equipment *equipment = game_content_equipment(candidate);
        if (equipment && equipment->slot == slot &&
            (member->owned_equipment_mask & equipment_bit(candidate)) != 0u &&
            game_equip(game, game->active_crew, slot, candidate))
            return GAME_EVENT_CONFIRM;
    }
    return GAME_EVENT_NONE;
}

int section_count(chum_inventory_section section)
{
    if (section == CHUM_INVENTORY_ITEMS) return CHUM_ITEM_COUNT;
    if (section == CHUM_INVENTORY_AMMO) return CHUM_AMMO_COUNT;
    if (section == CHUM_INVENTORY_EQUIPMENT) return CHUM_EQUIPMENT_COUNT;
    return 0;
}

int game_inventory_capacity(const game_state *game, int owner)
{
    if (!game || owner < -1 || owner >= CHUM_CREW_COUNT) return 0;
    return owner < 0 ?
           CHUM_STASH_CAPACITY :
           CHUM_PERSONAL_CAPACITY +
               member_armor_carry_bonus(&game->crew[owner]);
}

static int *owner_items(game_state *game, int owner)
{
    return owner < 0 ? game->inventory : game->crew[owner].inventory;
}

static int *owner_ammo(game_state *game, int owner)
{
    return owner < 0 ? game->stash_ammo : game->crew[owner].ammo;
}

static uint64_t *owner_equipment(game_state *game, int owner)
{
    return owner < 0 ? &game->stash_equipment_mask :
                       &game->crew[owner].owned_equipment_mask;
}

bool equipment_is_equipped(const chum_crew_member *member,
                                  int equipment_id)
{
    const chum_equipment *equipment = game_content_equipment(equipment_id);
    if (!member || !equipment) return false;
    if (equipment->slot == CHUM_SLOT_WEAPON)
        return member->weapon_id == equipment_id;
    if (equipment->slot == CHUM_SLOT_ARMOR)
        return member->armor_id == equipment_id;
    return (member->installed_cyberware_mask &
            equipment_bit(equipment_id)) != 0u;
}

bool owner_has_capacity(const game_state *game, int owner,
                               chum_inventory_section section,
                               int record_id, int quantity)
{
    int extra = 0;
    int current;
    if (!game || owner < -1 || owner >= CHUM_CREW_COUNT || quantity < 1)
        return false;
    current = game_inventory_load(game, owner);
    if (section == CHUM_INVENTORY_ITEMS) {
        if (record_id < 0 || record_id >= CHUM_ITEM_COUNT) return false;
        extra = quantity;
    } else if (section == CHUM_INVENTORY_AMMO) {
        const int *ammo = owner < 0 ?
            game->stash_ammo : game->crew[owner].ammo;
        const chum_ammo *ammunition = game_content_ammo(record_id);
        int before;
        int after;
        if (!ammunition) return false;
        before = (ammo[record_id] + ammunition->bundle - 1) /
                 ammunition->bundle;
        after = (ammo[record_id] + quantity + ammunition->bundle - 1) /
                ammunition->bundle;
        extra = after - before;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        uint64_t mask;
        if (record_id < 0 || record_id >= CHUM_EQUIPMENT_COUNT ||
            quantity != 1)
            return false;
        mask = owner < 0 ? game->stash_equipment_mask :
                           game->crew[owner].owned_equipment_mask;
        extra = record_id == CHUM_UNAUGMENTED_EQUIPMENT ? 0 :
                ((mask & equipment_bit(record_id)) == 0u ? 1 : 0);
    } else {
        return false;
    }
    return current + extra <= game_inventory_capacity(game, owner);
}

game_event game_inventory_transfer(game_state *game, int from_owner,
                                   int to_owner,
                                   chum_inventory_section section,
                                   int record_id, int quantity)
{
    if (!game || game->mode != GAME_MODE_INVENTORY ||
        from_owner < -1 || from_owner >= CHUM_CREW_COUNT ||
        to_owner < -1 || to_owner >= CHUM_CREW_COUNT ||
        from_owner == to_owner || quantity < 1 ||
        ((from_owner < 0 || to_owner < 0) &&
         !game_service_available(game, CHUM_SERVICE_STASH)))
        return GAME_EVENT_NONE;
    if ((from_owner >= 0 &&
         !member_inventory_accessible(&game->crew[from_owner])) ||
        (to_owner >= 0 &&
         !member_inventory_accessible(&game->crew[to_owner]))) {
        set_message(game, "Captured or lost runner inventory is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (!owner_has_capacity(game, to_owner, section, record_id, quantity)) {
        set_message(game, "Destination capacity cannot hold that transfer.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        int *source = owner_items(game, from_owner);
        int *destination = owner_items(game, to_owner);
        if (record_id < 0 || record_id >= CHUM_ITEM_COUNT ||
            source[record_id] < quantity)
            return GAME_EVENT_NONE;
        source[record_id] -= quantity;
        destination[record_id] += quantity;
    } else if (section == CHUM_INVENTORY_AMMO) {
        int *source = owner_ammo(game, from_owner);
        int *destination = owner_ammo(game, to_owner);
        if (record_id < 0 || record_id >= CHUM_AMMO_COUNT ||
            source[record_id] < quantity)
            return GAME_EVENT_NONE;
        source[record_id] -= quantity;
        destination[record_id] += quantity;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        uint64_t *source;
        uint64_t *destination;
        uint64_t bit;
        if (record_id < 0 || record_id >= CHUM_EQUIPMENT_COUNT ||
            quantity != 1)
            return GAME_EVENT_NONE;
        if (record_id == CHUM_UNAUGMENTED_EQUIPMENT) {
            set_message(game, "Unmodified is a body state, not transferable gear.");
            return GAME_EVENT_CONFIRM;
        }
        bit = equipment_bit(record_id);
        source = owner_equipment(game, from_owner);
        destination = owner_equipment(game, to_owner);
        if ((*source & bit) == 0u || (*destination & bit) != 0u ||
            (from_owner >= 0 &&
             equipment_is_equipped(&game->crew[from_owner], record_id))) {
            set_message(game,
                        "Equipped or duplicate gear cannot be transferred.");
            return GAME_EVENT_CONFIRM;
        }
        *source &= ~bit;
        *destination |= bit;
        {
            const chum_equipment *equipment =
                game_content_equipment(record_id);
            if (equipment && equipment->slot == CHUM_SLOT_WEAPON) {
                int loaded = from_owner >= 0 ?
                    game->crew[from_owner].weapon_ammo[record_id] : 0;
                if (from_owner >= 0)
                    game->crew[from_owner].weapon_ammo[record_id] = 0;
                if (to_owner >= 0)
                    game->crew[to_owner].weapon_ammo[record_id] = loaded;
                else if (from_owner >= 0)
                    game->crew[from_owner].ammo[equipment->ammo_id] += loaded;
            }
        }
    } else {
        return GAME_EVENT_NONE;
    }
    (void)snprintf(
        game->message, sizeof game->message,
        "Transferred %d unit%s from %s to %s.",
        quantity, quantity == 1 ? "" : "s",
        from_owner < 0 ? "STASH" :
        game_crew_member_name(game, from_owner),
        to_owner < 0 ? "STASH" :
        game_crew_member_name(game, to_owner));
    return GAME_EVENT_CONFIRM;
}

game_event game_inventory_use(game_state *game, int owner, int item_id)
{
    chum_crew_member *member;
    if (!game ||
        (game->mode != GAME_MODE_INVENTORY &&
         game->mode != GAME_MODE_WORLD) ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        item_id < 0 || item_id >= CHUM_ITEM_COUNT ||
        game->crew[owner].inventory[item_id] < 1)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runners cannot use inventory.");
        return GAME_EVENT_CONFIRM;
    }
    if (item_id == 0 && member->hp < member->max_hp) {
        member->inventory[item_id]--;
        member->hp = minimum_int(
            member->max_hp, member->hp + game_content_item(item_id)->power);
        set_message(game, "Medpatch restores physical condition.");
    } else if (item_id == 3 && member->edge < member->max_edge) {
        member->inventory[item_id]--;
        member->edge = minimum_int(
            member->max_edge,
            member->edge + game_content_item(item_id)->power);
        set_message(game, "Edge stim restores personal reserves.");
    } else {
        set_message(game, "That item has no safe use in this context.");
        return GAME_EVENT_CONFIRM;
    }
    return GAME_EVENT_REWARD;
}

game_event game_inventory_drop(game_state *game, int owner,
                               chum_inventory_section section,
                               int record_id, int quantity)
{
    if (!game || game->mode != GAME_MODE_INVENTORY ||
        owner < -1 || owner >= CHUM_CREW_COUNT || quantity < 1 ||
        (owner < 0 &&
         !game_service_available(game, CHUM_SERVICE_STASH)))
        return GAME_EVENT_NONE;
    if (owner >= 0 &&
        !member_inventory_accessible(&game->crew[owner])) {
        set_message(game, "Captured or lost runner inventory is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        int *items = owner_items(game, owner);
        if (record_id < 0 || record_id >= CHUM_ITEM_COUNT ||
            items[record_id] < quantity)
            return GAME_EVENT_NONE;
        items[record_id] -= quantity;
    } else if (section == CHUM_INVENTORY_AMMO) {
        int *ammo = owner_ammo(game, owner);
        if (record_id < 0 || record_id >= CHUM_AMMO_COUNT ||
            ammo[record_id] < quantity)
            return GAME_EVENT_NONE;
        ammo[record_id] -= quantity;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        uint64_t *mask;
        uint64_t bit;
        if (record_id < 0 || record_id >= CHUM_EQUIPMENT_COUNT ||
            quantity != 1 ||
            (owner >= 0 &&
             equipment_is_equipped(&game->crew[owner], record_id)))
            return GAME_EVENT_NONE;
        if (record_id == CHUM_UNAUGMENTED_EQUIPMENT) {
            set_message(game, "Unmodified cannot be dropped.");
            return GAME_EVENT_CONFIRM;
        }
        mask = owner_equipment(game, owner);
        bit = equipment_bit(record_id);
        if ((*mask & bit) == 0u) return GAME_EVENT_NONE;
        *mask &= ~bit;
        if (owner >= 0) {
            const chum_equipment *equipment =
                game_content_equipment(record_id);
            if (equipment && equipment->slot == CHUM_SLOT_WEAPON) {
                game->crew[owner].ammo[equipment->ammo_id] +=
                    game->crew[owner].weapon_ammo[record_id];
                game->crew[owner].weapon_ammo[record_id] = 0;
            }
        }
    } else {
        return GAME_EVENT_NONE;
    }
    set_message(game, "Selected inventory was dropped permanently.");
    return GAME_EVENT_CONFIRM;
}

bool game_equipment_preview(const game_state *game, int owner,
                            int equipment_id,
                            chum_equipment_preview *preview)
{
    const chum_crew_member *member;
    const chum_equipment *candidate;
    const chum_equipment *current;
    chum_crew_member projected;
    int current_id;
    int stat;
    if (preview) (void)memset(preview, 0, sizeof *preview);
    if (!game || !preview || owner < -1 || owner >= CHUM_CREW_COUNT ||
        !(candidate = game_content_equipment(equipment_id)))
        return false;
    preview->current_equipment_id = -1;
    member = owner >= 0 ? &game->crew[owner] : NULL;
    current_id = !member ? -1 :
                 (candidate->slot == CHUM_SLOT_WEAPON ? member->weapon_id :
                  (candidate->slot == CHUM_SLOT_ARMOR ? member->armor_id :
                                                        member->cyberware_id));
    current = game_content_equipment(current_id);
    preview->current_equipment_id = current ? current_id : -1;
    preview->owned =
        (((member ? member->owned_equipment_mask :
                    game->stash_equipment_mask) &
          equipment_bit(equipment_id)) != 0u);
    preview->equipped =
        member && equipment_is_equipped(member, equipment_id);
    preview->installed =
        member && candidate->slot == CHUM_SLOT_CYBERWARE &&
        (member->installed_cyberware_mask &
         equipment_bit(equipment_id)) != 0u;
    preview->accessible =
        !member || member_inventory_accessible(member);
    preview->carry_before = game_inventory_load(game, owner);
    preview->carry_capacity = game_inventory_capacity(game, owner);
    preview->carry_capacity_after = preview->carry_capacity;
    if (member && candidate->slot == CHUM_SLOT_ARMOR)
        preview->carry_capacity_after =
            CHUM_PERSONAL_CAPACITY + candidate->carry_bonus;
    preview->load_after = preview->carry_before +
        (preview->owned ||
         equipment_id == CHUM_UNAUGMENTED_EQUIPMENT ? 0 : 1);
    preview->carry_fits =
        preview->load_after <= preview->carry_capacity_after;
    preview->capacity_limit = CHUM_CYBERWARE_CAPACITY;
    preview->capacity_before =
        member ? game_cyberware_capacity_used(member) : 0;
    preview->capacity_after = preview->capacity_before;
    preview->capacity_fits = true;
    if (member && candidate->slot == CHUM_SLOT_CYBERWARE &&
        candidate->capacity_cost > 0)
        preview->capacity_after += preview->installed ?
            -candidate->capacity_cost : candidate->capacity_cost;
    if (candidate->slot == CHUM_SLOT_CYBERWARE)
        preview->capacity_fits =
            preview->capacity_after <= preview->capacity_limit;
    preview->compatible =
        preview->accessible && preview->carry_fits &&
        preview->capacity_fits;
    preview->price =
        game->mode == GAME_MODE_VENDOR && game->vendor_id >= 0 ?
        game_vendor_quote(
            game, game->vendor_id, owner,
            CHUM_INVENTORY_EQUIPMENT, equipment_id, false) :
        candidate->price;
    preview->affordable = game->credits >= preview->price;
    preview->current_power = current ? current->power : 0;
    preview->candidate_power = candidate->power;
    preview->current_range = current ? current->range : 0;
    preview->candidate_range = candidate->range;
    preview->current_optimal_range =
        current ? current->optimal_range : 0;
    preview->candidate_optimal_range = candidate->optimal_range;
    preview->current_action_cost =
        current ? current->action_cost : 0;
    preview->candidate_action_cost = candidate->action_cost;
    preview->current_accuracy = current ? current->accuracy : 0;
    preview->candidate_accuracy = candidate->accuracy;
    preview->current_magazine = current ? current->magazine : 0;
    preview->candidate_magazine = candidate->magazine;
    preview->current_noise = current ? current->noise : 0;
    preview->candidate_noise = candidate->noise;
    preview->current_carry_bonus = current ? current->carry_bonus : 0;
    preview->candidate_carry_bonus = candidate->carry_bonus;
    preview->current_stealth_modifier =
        current ? current->stealth_modifier : 0;
    preview->candidate_stealth_modifier =
        candidate->stealth_modifier;
    if (!member) return true;

    projected = *member;
    preview->armor_before = member_armor(member);
    preview->magic_before = game_magic_rating(member);
    (void)game_derive_stats(member, &preview->derived_before);
    if (candidate->slot == CHUM_SLOT_WEAPON) {
        projected.weapon_id = equipment_id;
    } else if (candidate->slot == CHUM_SLOT_ARMOR) {
        projected.armor_id = equipment_id;
    } else if (candidate->capacity_cost > 0) {
        uint64_t bit = equipment_bit(equipment_id);
        if (preview->installed) {
            int index;
            projected.installed_cyberware_mask &= ~bit;
            projected.cyberware_id = CHUM_UNAUGMENTED_EQUIPMENT;
            for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index)
                if ((projected.installed_cyberware_mask &
                     equipment_bit(index)) != 0u) {
                    projected.cyberware_id = index;
                    break;
                }
        } else {
            projected.installed_cyberware_mask |= bit;
            projected.integrated_cyberware_mask |= bit;
            projected.cyberware_id = equipment_id;
        }
    }
    preview->armor_after = member_armor(&projected);
    preview->magic_after = game_magic_rating(&projected);
    (void)game_derive_stats(&projected, &preview->derived_after);
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat)
        if (game_derived_stat_value(
                &preview->derived_before,
                (chum_derived_stat)stat) !=
            game_derived_stat_value(
                &preview->derived_after,
                (chum_derived_stat)stat))
            preview->derived_changed_mask |=
                UINT32_C(1) << (unsigned int)stat;
    return true;
}

game_event game_toggle_tactical_pause(game_state *game)
{
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        !enemies_alive(game))
        return GAME_EVENT_NONE;
    game->combat_paused = !game->combat_paused;
    game->movement_held = 0;
    set_message(
        game,
        game->combat_paused ?
        "Tactical command pause: issue orders; the action clock is held." :
        "Live cadence resumed; hostiles and companions act continuously.");
    return GAME_EVENT_CONFIRM;
}

game_event game_spell_select(game_state *game, int crew_index,
                             int direction)
{
    chum_crew_member *member;
    int spell_id;
    int step;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        (direction != -1 && direction != 1) ||
        (game->mode != GAME_MODE_WORLD &&
         game->mode != GAME_MODE_ENCOUNTER &&
         game->mode != GAME_MODE_SERVICES))
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    if (member->known_spell_mask == 0u) {
        set_message(game, "This runner has no learned spells.");
        return GAME_EVENT_CONFIRM;
    }
    spell_id = member->active_spell;
    if (spell_id < 0 || spell_id >= CHUM_SPELL_COUNT)
        spell_id = direction > 0 ? CHUM_SPELL_COUNT - 1 : 0;
    for (step = 0; step < CHUM_SPELL_COUNT; ++step) {
        const chum_spell *spell;
        spell_id =
            (spell_id + direction + CHUM_SPELL_COUNT) % CHUM_SPELL_COUNT;
        if ((member->known_spell_mask & spell_bit(spell_id)) == 0u)
            continue;
        member->active_spell = spell_id;
        spell = game_content_spell(spell_id);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s prepares %s // %s // potency %d // drain %d.",
            game_crew_member_name(game, crew_index), spell->name,
            game_spell_role_name(spell->role), spell->potency,
            spell->drain);
        return GAME_EVENT_CONFIRM;
    }
    return GAME_EVENT_NONE;
}

game_event game_spell_release(game_state *game, int crew_index)
{
    chum_crew_member *member;
    const chum_spell *spell;
    if (!game || crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    spell = game_content_spell(member->sustained_spell);
    if (!spell) {
        set_message(game, "No sustained spell is active.");
        return GAME_EVENT_CONFIRM;
    }
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    if (spell->role == CHUM_SPELL_CONCEALMENT)
        game->stealth_mode = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "%s releases %s; full magic rating returns.",
                   game_crew_member_name(game, crew_index), spell->name);
    return GAME_EVENT_CONFIRM;
}

static int spell_drain(const chum_crew_member *member,
                       const chum_spell *spell)
{
    return maximum_int(
        1, spell->drain -
           member->attributes[CHUM_ATTRIBUTE_WILL] / 3);
}

static void start_spell_feedback(
    game_state *game, int crew_index, int spell_id,
    int target, int force, int resistance, int drain, bool resisted)
{
    if (!game) return;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        resisted ? CHUM_SPECIAL_RESISTED : CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS,
        crew_index,
        target,
        spell_id,
        force,
        resistance,
        drain,
        0
    };
    game->flash_ticks = maximum_int(game->flash_ticks, 4);
}

game_event game_spell_cast(game_state *game, int crew_index)
{
    chum_crew_member *member;
    const chum_spell *spell;
    const chum_enemy_archetype *archetype = NULL;
    chum_enemy *enemy = NULL;
    int rating;
    int drain;
    int attack = 0;
    int resistance = 0;
    int index;
    bool resisted = false;
    bool incapacitated;
    if (!game || game->mode != GAME_MODE_ENCOUNTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT ||
        game->action_points < 2)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    spell = game_content_spell(member->active_spell);
    if (!member_conscious(member) || !spell ||
        (member->known_spell_mask &
         spell_bit(member->active_spell)) == 0u)
        return GAME_EVENT_NONE;
    rating = game_magic_rating(member);
    if (rating <= 0) {
        set_message(game, "Integration strain leaves no magic to channel.");
        return GAME_EVENT_CONFIRM;
    }
    attack = rating + spell->potency;
    if (spell->role == CHUM_SPELL_OFFENSIVE ||
        spell->role == CHUM_SPELL_MANIPULATION) {
        int distance;
        if (game->target_enemy < 0 ||
            game->target_enemy >= game->enemy_count ||
            !enemy_active(&game->enemies[game->target_enemy]))
            game->target_enemy =
                next_living_enemy(game, game->target_enemy);
        if (game->target_enemy < 0) return GAME_EVENT_NONE;
        enemy = &game->enemies[game->target_enemy];
        archetype = game_content_enemy(enemy->archetype);
        distance = battle_distance(
            member->battle_x, member->battle_y, enemy->x, enemy->y);
        if (!archetype || distance > spell->range ||
            !battle_los(game, member->battle_x, member->battle_y,
                        enemy->x, enemy->y)) {
            (void)snprintf(
                game->message, sizeof game->message,
                "%s requires line of sight within range %d.",
                spell->name, spell->range);
            return GAME_EVENT_CONFIRM;
        }
        attack = rating + spell->potency +
                 (int)(next_random(game) % UINT32_C(6));
        resistance = archetype->perception + enemy->alert * 2 +
                     (int)(next_random(game) % UINT32_C(6));
        resisted = attack <= resistance;
    }
    drain = spell_drain(member, spell);
    start_spell_feedback(
        game, crew_index, member->active_spell,
        enemy ? game->target_enemy : -1,
        attack, resistance, drain, resisted);
    incapacitated = add_stun(game, crew_index, drain);
    facility_add_noise(game, maximum_int(1, spell->drain - 1));
    if (incapacitated && !crew_alive(game)) {
        restore_crew_after_failure(game);
        set_message(
            game,
            "Spell drain drops the last runner. The crew wakes at the safehouse.");
        return GAME_EVENT_ATTACK;
    }
    if (spell->sustained && !incapacitated) {
        member->sustained_spell = member->active_spell;
        member->magic_barrier = 0;
    }
    if (spell->role == CHUM_SPELL_OFFENSIVE) {
        if (!resisted) {
            int target_index = game->target_enemy;
            bool ended = resolve_crew_attack_damage(
                game, target_index, spell->potency + rating / 2, true,
                CHUM_ATTACK_NO_WEAPON_NOISE);
            if (ended) return GAME_EVENT_HIT;
            (void)snprintf(
                game->message, sizeof game->message,
                "%s pierces armor: force %d beats resistance %d; drain %d.",
                spell->name, attack, resistance, drain);
        } else {
            wake_hostiles_near(
                game, enemy->x, enemy->y,
                CHUM_ATTACK_NO_WEAPON_NOISE);
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is resisted %d/%d; the caster still takes %d Stun.",
                spell->name, resistance, attack, drain);
        }
    } else if (spell->role == CHUM_SPELL_DEFENSIVE) {
        member->magic_barrier = spell->potency + rating / 2;
            (void)snprintf(
                game->message, sizeof game->message,
                "%s force %d raises barrier %d; sustain -2; drain %d.",
                spell->name, attack, member->magic_barrier, drain);
    } else if (spell->role == CHUM_SPELL_HEALING) {
        int restored = minimum_int(
            member->max_hp - member->hp,
            spell->potency + rating / 3);
        member->hp += maximum_int(0, restored);
            (void)snprintf(
                game->message, sizeof game->message,
                "%s force %d restores %d physical condition; drain %d.",
                spell->name, attack, maximum_int(0, restored), drain);
    } else if (spell->role == CHUM_SPELL_DETECTION) {
        for (index = 0; index < game->enemy_count; ++index)
            if (enemy_active(&game->enemies[index]))
                game->enemies[index].status = CHUM_STATUS_MARKED;
        game->facility_awareness =
            maximum_int(0, game->facility_awareness - spell->potency);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s force %d marks hostiles and reads intent; drain %d.",
            spell->name, attack, drain);
    } else if (spell->role == CHUM_SPELL_CONCEALMENT) {
        game->stealth_mode = facility_active(game) ? 1 : game->stealth_mode;
        game->facility_awareness =
            maximum_int(0, game->facility_awareness - spell->potency);
        (void)snprintf(
            game->message, sizeof game->message,
            "%s force %d blurs the crew; sustain -2; drain %d.",
            spell->name, attack, drain);
    } else if (!resisted) {
        enemy->status = CHUM_STATUS_JAMMED;
        enemy->morale = maximum_int(0, enemy->morale - spell->potency);
        game->enemy_disabled_turns = 1;
        (void)snprintf(
            game->message, sizeof game->message,
            "%s bends motion: force %d beats resistance %d; drain %d.",
            spell->name, attack, resistance, drain);
    } else {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s is resisted %d/%d; the caster still takes %d Stun.",
            spell->name, resistance, attack, drain);
    }
    spend_action_points(game, 2);
    return incapacitated ? GAME_EVENT_ATTACK :
           (resisted ? GAME_EVENT_ATTACK : GAME_EVENT_HIT);
}

bool game_derive_stats(const chum_crew_member *member,
                       chum_derived_stats *derived)
{
    if (!member || !derived) return false;
    derived->physical_max =
        40 + member->attributes[CHUM_ATTRIBUTE_GRIT] * 8 +
        member->attributes[CHUM_ATTRIBUTE_POWER] * 4 +
        member_cyberware_effect(
            member, CHUM_CYBERWARE_RESILIENCE) * 3;
    derived->stun_max =
        8 + member->attributes[CHUM_ATTRIBUTE_WILL] * 2 +
        member_cyberware_effect(
            member, CHUM_CYBERWARE_RESILIENCE);
    derived->initiative =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] * 2 +
        member->attributes[CHUM_ATTRIBUTE_LOGIC] +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX);
    derived->defense =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] +
        member->attributes[CHUM_ATTRIBUTE_GRIT] +
        member->skills[CHUM_SKILL_SECURITY] +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX) +
        member_cyberware_effect(member, CHUM_CYBERWARE_SENSOR);
    derived->firearm_score =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] +
        member->skills[CHUM_SKILL_FIREARMS] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX);
    derived->close_combat_score =
        member->attributes[CHUM_ATTRIBUTE_POWER] +
        member->skills[CHUM_SKILL_CLOSE_COMBAT] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_REFLEX);
    derived->matrix_score =
        member->attributes[CHUM_ATTRIBUTE_LOGIC] +
        member->skills[CHUM_SKILL_MATRIX] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_MATRIX);
    derived->social_score =
        member->attributes[CHUM_ATTRIBUTE_PRESENCE] +
        member->skills[CHUM_SKILL_SOCIAL] * 2;
    derived->security_score =
        member->attributes[CHUM_ATTRIBUTE_REFLEX] +
        member->skills[CHUM_SKILL_SECURITY] * 2 +
        member_cyberware_effect(member, CHUM_CYBERWARE_CONTROL) +
        member_cyberware_effect(member, CHUM_CYBERWARE_SENSOR);
    derived->magic_score = game_magic_rating(member);
    return true;
}

int game_derived_stat_value(const chum_derived_stats *derived,
                            chum_derived_stat stat)
{
    if (!derived) return -1;
    switch (stat) {
    case CHUM_DERIVED_PHYSICAL_MAX:
        return derived->physical_max;
    case CHUM_DERIVED_STUN_MAX:
        return derived->stun_max;
    case CHUM_DERIVED_INITIATIVE:
        return derived->initiative;
    case CHUM_DERIVED_DEFENSE:
        return derived->defense;
    case CHUM_DERIVED_FIREARMS:
        return derived->firearm_score;
    case CHUM_DERIVED_CLOSE_COMBAT:
        return derived->close_combat_score;
    case CHUM_DERIVED_MATRIX:
        return derived->matrix_score;
    case CHUM_DERIVED_SOCIAL:
        return derived->social_score;
    case CHUM_DERIVED_SECURITY:
        return derived->security_score;
    case CHUM_DERIVED_MAGIC:
        return derived->magic_score;
    }
    return -1;
}

bool game_validate_build(const chum_crew_member *member,
                         char *error, size_t error_size)
{
    const char *message = NULL;
    int index;
    if (!member) message = "runner build is null";
    for (index = 0; !message && index < CHUM_ATTRIBUTE_COUNT; ++index)
        if (member->attributes[index] < CHUM_ATTRIBUTE_MIN ||
            member->attributes[index] > CHUM_ATTRIBUTE_MAX)
            message = "runner attribute is outside the 1-8 cap";
    for (index = 0; !message && index < CHUM_SKILL_COUNT; ++index)
        if (member->skills[index] < 0 ||
            member->skills[index] > CHUM_SKILL_MAX)
            message = "runner skill is outside the 0-8 cap";
        else if (member->skills[index] >
                 member->attributes[SKILL_ATTRIBUTES[index]] + 1)
            message = "runner skill exceeds its linked attribute prerequisite";
    if (message && error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    else if (!message && error && error_size)
        error[0] = '\0';
    return message == NULL;
}

uint64_t equipment_bit(int equipment_id)
{
    return equipment_id >= 0 && equipment_id < 64 ?
           UINT64_C(1) << (unsigned int)equipment_id : UINT64_C(0);
}

uint32_t spell_bit(int spell_id)
{
    return spell_id >= 0 && spell_id < 32 ?
           UINT32_C(1) << (unsigned int)spell_id : 0u;
}

uint32_t program_bit(int program_id)
{
    return program_id >= 0 && program_id < 32 ?
           UINT32_C(1) << (unsigned int)program_id : 0u;
}

uint32_t matrix_file_bit(int file_id)
{
    return file_id >= 0 && file_id < 32 ?
           UINT32_C(1) << (unsigned int)file_id : 0u;
}

int mask_count(uint32_t mask)
{
    int count = 0;
    while (mask != 0u) {
        count += (int)(mask & UINT32_C(1));
        mask >>= 1;
    }
    return count;
}

static int equipment_mask_count(uint64_t mask)
{
    int count = 0;
    while (mask != UINT64_C(0)) {
        count += (int)(mask & UINT64_C(1));
        mask >>= 1;
    }
    return count;
}

int game_program_memory_used(const chum_crew_member *member)
{
    int program_id;
    int used = 0;
    if (!member) return 0;
    for (program_id = 0; program_id < CHUM_PROGRAM_COUNT; ++program_id) {
        const chum_program_record *program;
        if ((member->active_program_mask & program_bit(program_id)) == 0u)
            continue;
        program = game_content_program(program_id);
        if (program) used += program->size;
    }
    return used;
}

int game_matrix_storage_used(const chum_crew_member *member)
{
    int file_id;
    int used = 0;
    if (!member) return 0;
    for (file_id = 0; file_id < CHUM_MATRIX_FILE_COUNT; ++file_id) {
        const chum_matrix_file *file;
        if ((member->matrix_file_mask & matrix_file_bit(file_id)) == 0u)
            continue;
        file = game_content_matrix_file(file_id);
        if (file) used += file->size;
    }
    return used;
}

static int carried_load(const int items[CHUM_ITEM_COUNT],
                        const int ammo[CHUM_AMMO_COUNT],
                        uint64_t equipment_mask)
{
    int load = equipment_mask_count(
        equipment_mask & ~equipment_bit(CHUM_UNAUGMENTED_EQUIPMENT));
    int index;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        load += items[index];
    for (index = 0; index < CHUM_AMMO_COUNT; ++index) {
        const chum_ammo *ammunition = game_content_ammo(index);
        if (ammunition)
            load += (ammo[index] + ammunition->bundle - 1) /
                    ammunition->bundle;
    }
    return load;
}

int game_inventory_load(const game_state *game, int owner)
{
    if (!game || owner < -1 || owner >= CHUM_CREW_COUNT) return -1;
    if (owner < 0)
        return carried_load(
            game->inventory, game->stash_ammo, game->stash_equipment_mask);
    return carried_load(
        game->crew[owner].inventory, game->crew[owner].ammo,
        game->crew[owner].owned_equipment_mask);
}

bool safehouse_access(const game_state *game)
{
    return nearby_area_effect(game, CHUM_AREA_EFFECT_SAFEHOUSE);
}

uint32_t safehouse_callback_bit(int runner_id, unsigned int shift)
{
    return runner_id >= 0 && runner_id < CHUM_RECRUITABLE_RUNNER_COUNT ?
           UINT32_C(1) << (shift + (unsigned int)runner_id) : 0u;
}

bool game_safehouse_callback_seen(const game_state *game, int runner_id)
{
    uint32_t bit = safehouse_callback_bit(
        runner_id, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    return game && bit != 0u && (game->dialogue_flags & bit) != 0u;
}

int game_safehouse_callback_pending_runner(const game_state *game)
{
    uint32_t pending;
    int runner_id;
    if (!game) return -1;
    pending =
        (game->dialogue_flags & CHUM_SAFEHOUSE_CALLBACK_PENDING_MASK) >>
        CHUM_SAFEHOUSE_CALLBACK_PENDING_SHIFT;
    if (pending == 0u ||
        (pending & (pending - UINT32_C(1))) != 0u)
        return -1;
    for (runner_id = 0;
         runner_id < CHUM_RECRUITABLE_RUNNER_COUNT; ++runner_id)
        if ((pending &
             (UINT32_C(1) << (unsigned int)runner_id)) != 0u)
            return runner_id;
    return -1;
}

bool safehouse_callback_reveal_seen(const game_state *game)
{
    const chum_interlude *interlude =
        game_content_interlude(CHUM_LOW_TIDE_INTERLUDE);
    return game && interlude &&
           (game->cinematic_seen_mask &
            cinematic_bit(interlude->next_cinematic)) != 0u;
}

static int next_safehouse_callback_runner(const game_state *game)
{
    int runner_id;
    int slot;
    if (!game || !safehouse_callback_reveal_seen(game)) return -1;
    for (runner_id = 0;
         runner_id < CHUM_RECRUITABLE_RUNNER_COUNT; ++runner_id) {
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(runner_id);
        if (!runner || game->mission_stage < runner->unlock_stage)
            continue;
        if (game_safehouse_callback_seen(game, runner_id)) continue;
        for (slot = 0; slot < CHUM_CREW_COUNT; ++slot)
            if (game->crew_runner_ids[slot] == runner_id &&
                member_conscious(&game->crew[slot]))
                return runner_id;
    }
    return -1;
}

void queue_safehouse_callback(game_state *game)
{
    int runner_id;
    const chum_recruitable_runner *runner;
    if (!game || !safehouse_access(game) ||
        (game->dialogue_flags &
         CHUM_SAFEHOUSE_CALLBACK_PENDING_MASK) != 0u)
        return;
    runner_id = next_safehouse_callback_runner(game);
    runner = game_content_recruitable_runner(runner_id);
    if (!runner || !runner->low_tide_callback ||
        runner->low_tide_callback[0] == '\0')
        return;
    game->dialogue_flags |= safehouse_callback_bit(
        runner_id, CHUM_SAFEHOUSE_CALLBACK_PENDING_SHIFT);
    game_accessibility_reset_text(game);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s posts a LOW TIDE response; acknowledge to continue services.",
        runner->name);
}

game_event acknowledge_safehouse_callback(game_state *game)
{
    int runner_id = game_safehouse_callback_pending_runner(game);
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    uint32_t pending_bit;
    if (!game || runner_id < 0 || !runner) return GAME_EVENT_NONE;
    pending_bit = safehouse_callback_bit(
        runner_id, CHUM_SAFEHOUSE_CALLBACK_PENDING_SHIFT);
    game->dialogue_flags &= ~pending_bit;
    game->dialogue_flags |= safehouse_callback_bit(
        runner_id, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    game_accessibility_reset_text(game);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s's LOW TIDE response archived; safehouse services remain open.",
        runner->name);
    return GAME_EVENT_CONFIRM;
}

bool transit_stop_access(const game_state *game)
{
    return nearby_area_effect(game, CHUM_AREA_EFFECT_TRANSIT);
}

bool game_service_available(const game_state *game, chum_service service)
{
    const chum_area *area;
    if (!game || service < CHUM_SERVICE_STASH ||
        service >= CHUM_SERVICE_COUNT)
        return false;
    if (safehouse_access(game))
        return true;
    if (transit_stop_access(game))
        return service == CHUM_SERVICE_TRANSIT_FORWARD ||
               service == CHUM_SERVICE_TRANSIT_BACK;
    area = current_area(game);
    return area &&
           nearby_area_effect(game, CHUM_AREA_EFFECT_SERVICE) &&
           (area->service_mask &
            (UINT32_C(1) << (unsigned int)service)) != 0u;
}

bool service_access(const game_state *game)
{
    int service;
    for (service = CHUM_SERVICE_STASH;
         service < CHUM_SERVICE_COUNT; ++service)
        if (game_service_available(game, (chum_service)service))
            return true;
    return false;
}

static void load_owned_weapons(chum_crew_member *member)
{
    int index;
    if (!member) return;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index) {
        const chum_equipment *equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_WEAPON &&
            (member->owned_equipment_mask & equipment_bit(index)) != 0u)
            member->weapon_ammo[index] = equipment->magazine;
    }
}

void sync_member_derived(chum_crew_member *member, bool refill)
{
    chum_derived_stats derived;
    int old_hp_max;
    int old_stun_max;
    if (!member || !game_derive_stats(member, &derived)) return;
    old_hp_max = member->max_hp;
    old_stun_max = member->max_stun;
    member->max_hp = derived.physical_max;
    member->max_stun = derived.stun_max;
    member->armor = member->attributes[CHUM_ATTRIBUTE_GRIT] / 2;
    if (refill || old_hp_max < 1)
        member->hp = member->max_hp;
    else
        member->hp = minimum_int(
            member->max_hp,
            member->hp + maximum_int(0, member->max_hp - old_hp_max));
    if (refill || old_stun_max < 1)
        member->stun = 0;
    else
        member->stun = minimum_int(member->stun, member->max_stun);
}

static void initialize_member(
    chum_crew_member *member, const int attributes[CHUM_ATTRIBUTE_COUNT],
    const int skills[CHUM_SKILL_COUNT], int weapon_id, int armor_id,
    int cyberware_id, int loyalty, int advancement, int availability,
    int fee, int battle_y)
{
    int index;
    if (!member) return;
    (void)memset(member, 0, sizeof *member);
    for (index = 0; index < CHUM_ATTRIBUTE_COUNT; ++index)
        member->attributes[index] = attributes[index];
    for (index = 0; index < CHUM_SKILL_COUNT; ++index)
        member->skills[index] = skills[index];
    member->weapon_id = weapon_id;
    member->armor_id = armor_id;
    member->cyberware_id = cyberware_id;
    member->owned_equipment_mask =
        equipment_bit(weapon_id) | equipment_bit(armor_id) |
        equipment_bit(cyberware_id) |
        equipment_bit(CHUM_UNAUGMENTED_EQUIPMENT);
    if (game_content_equipment(cyberware_id) &&
        game_content_equipment(cyberware_id)->capacity_cost > 0) {
        member->installed_cyberware_mask = equipment_bit(cyberware_id);
        member->integrated_cyberware_mask = equipment_bit(cyberware_id);
    }
    member->known_spell_mask =
        skills[CHUM_SKILL_MAGIC] >= 5 ?
        spell_bit(0) | spell_bit(4) : 0u;
    member->active_spell =
        member->known_spell_mask != 0u ? 0 : -1;
    member->sustained_spell = -1;
    member->loyalty = loyalty;
    member->advancement = advancement;
    member->availability = availability;
    member->fee = fee;
    member->runner_state = CHUM_RUNNER_ACTIVE;
    member->deck_id = skills[CHUM_SKILL_MATRIX] >= 7 ? 2 :
                      (skills[CHUM_SKILL_MATRIX] >= 5 ? 1 : 0);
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
    member->deck_condition =
        game_content_cyberdeck(member->deck_id)->max_condition;
    member->max_edge = 2 +
        (attributes[CHUM_ATTRIBUTE_WILL] +
         attributes[CHUM_ATTRIBUTE_PRESENCE]) / 4;
    member->edge = member->max_edge;
    member->status = CHUM_STATUS_CLEAR;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    member->battle_x = 1;
    member->battle_y = battle_y;
    member->inventory[0] = 1;
    if (game_content_equipment(weapon_id) &&
        game_content_equipment(weapon_id)->ammo_id >= 0) {
        int ammo_id = game_content_equipment(weapon_id)->ammo_id;
        member->ammo[ammo_id] = game_content_ammo(ammo_id)->bundle * 2;
    }
    load_owned_weapons(member);
    sync_member_derived(member, true);
}

bool apply_starter_archetype(game_state *game, int archetype_id)
{
    const chum_starter_archetype *archetype =
        game_content_starter_archetype(archetype_id);
    if (!game || !archetype) return false;
    initialize_member(
        &game->crew[0], archetype->attributes, archetype->skills,
        archetype->weapon_id, archetype->armor_id,
        archetype->cyberware_id, 5, 6, 100, 0, 1);
    game->crew[0].inventory[1] = 1;
    game->crew[0].inventory[3] = 1;
    game->starter_archetype = archetype_id;
    game->crew_posture[0] =
        game_content_runner_ai_profile(archetype->ai_profile_id) ?
        game_content_runner_ai_profile(
            archetype->ai_profile_id)->default_posture :
        CHUM_POSTURE_HOLD;
    game->crew_runner_ids[0] = 0;
    game->runner_roster[0] = game->crew[0];
    return true;
}

bool initialize_recruit_record(chum_crew_member *member,
                                      int runner_id)
{
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    if (!member || !runner) return false;
    initialize_member(
        member, runner->attributes, runner->skills,
        runner->weapon_id, runner->armor_id, runner->cyberware_id,
        runner->loyalty, 4, runner->availability, runner->fee,
        1 + (runner_id % CHUM_CREW_COUNT) * 2);
    member->runner_state = runner->player_character ?
        CHUM_RUNNER_ACTIVE : CHUM_RUNNER_AVAILABLE;
    if (runner_id == 1) member->inventory[2] = 1;
    return true;
}

void initialize_recruitable_roster(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
        (void)initialize_recruit_record(
            &game->runner_roster[index], index);
    game->crew_runner_ids[0] = 0;
    game->crew_runner_ids[1] = 1;
    game->crew_runner_ids[2] = 2;
    game->runner_roster[0] = game->crew[0];
    for (index = 1; index < CHUM_CREW_COUNT; ++index) {
        game->crew[index] = game->runner_roster[index];
        game->crew[index].runner_state = CHUM_RUNNER_ACTIVE;
        game->crew[index].battle_x = 1;
        game->crew[index].battle_y = 1 + index * 2;
        game->runner_roster[index] = game->crew[index];
    }
}

void normalize_migrated_roster(game_state *game)
{
    int index;
    if (!game) return;
    for (index = 0; index < CHUM_RECRUITABLE_RUNNER_COUNT; ++index)
        (void)initialize_recruit_record(
            &game->runner_roster[index], index);
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        game->crew_runner_ids[index] = index;
        game->runner_roster[index] = game->crew[index];
    }
}

int character_section_size(int section)
{
    if (section == CHUM_CHARACTER_ATTRIBUTES)
        return CHUM_ATTRIBUTE_COUNT;
    if (section == CHUM_CHARACTER_SKILLS)
        return CHUM_SKILL_COUNT;
    if (section == CHUM_CHARACTER_DERIVED)
        return CHUM_DERIVED_STAT_COUNT;
    return 0;
}

game_event game_open_character(game_state *game)
{
    if (!game || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    game->mode = GAME_MODE_CHARACTER;
    game->character_crew = game->active_crew;
    game->character_section = CHUM_CHARACTER_ATTRIBUTES;
    game->character_cursor = 0;
    set_message(game, "Character sheet opened. Purchases are final.");
    return GAME_EVENT_CONFIRM;
}

game_event game_character_toggle_section(game_state *game)
{
    if (!game || game->mode != GAME_MODE_CHARACTER)
        return GAME_EVENT_NONE;
    game->character_section =
        (game->character_section + 1) % CHUM_CHARACTER_SECTION_COUNT;
    game->character_cursor = 0;
    if (game->character_section == CHUM_CHARACTER_ATTRIBUTES)
        set_message(
            game, "Attributes improve several derived scores at once.");
    else if (game->character_section == CHUM_CHARACTER_SKILLS)
        set_message(
            game,
            "Skill upgrades use linked attributes as prerequisites.");
    else
        set_message(
            game,
            "Derived scores show their formula and gameplay effect.");
    return GAME_EVENT_CONFIRM;
}

int game_attribute_upgrade_cost(const chum_crew_member *member,
                                chum_attribute attribute)
{
    if (!member || attribute < CHUM_ATTRIBUTE_POWER ||
        attribute > CHUM_ATTRIBUTE_PRESENCE ||
        member->attributes[(int)attribute] >= CHUM_ATTRIBUTE_MAX)
        return -1;
    return member->attributes[(int)attribute] + 2;
}

int game_skill_upgrade_cost(const chum_crew_member *member,
                            chum_skill skill)
{
    int current;
    if (!member || skill < CHUM_SKILL_FIREARMS ||
        skill > CHUM_SKILL_MAGIC)
        return -1;
    current = member->skills[(int)skill];
    if (current >= CHUM_SKILL_MAX ||
        current + 1 >
            member->attributes[SKILL_ATTRIBUTES[(int)skill]] + 1)
        return -1;
    return current + 1;
}

bool game_character_upgrade_preview(
    const chum_crew_member *member,
    chum_character_section section, int selection,
    chum_character_upgrade_preview *preview)
{
    chum_character_upgrade_preview result = {0};
    chum_crew_member upgraded;
    int stat;
    if (!member || !preview ||
        (section != CHUM_CHARACTER_ATTRIBUTES &&
         section != CHUM_CHARACTER_SKILLS) ||
        selection < 0 ||
        (section == CHUM_CHARACTER_ATTRIBUTES &&
         selection >= CHUM_ATTRIBUTE_COUNT) ||
        (section == CHUM_CHARACTER_SKILLS &&
         selection >= CHUM_SKILL_COUNT) ||
        !game_derive_stats(member, &result.before))
        return false;
    result.section = section;
    result.selection = selection;
    upgraded = *member;
    if (section == CHUM_CHARACTER_ATTRIBUTES) {
        result.current_rank = member->attributes[selection];
        result.cost = game_attribute_upgrade_cost(
            member, (chum_attribute)selection);
        if (result.cost >= 0)
            upgraded.attributes[selection]++;
    } else {
        result.current_rank = member->skills[selection];
        result.cost = game_skill_upgrade_cost(
            member, (chum_skill)selection);
        if (result.cost >= 0)
            upgraded.skills[selection]++;
    }
    result.available = result.cost >= 0;
    result.affordable =
        result.available && member->advancement >= result.cost;
    result.next_rank =
        result.current_rank + (result.available ? 1 : 0);
    if (result.available) {
        if (!game_derive_stats(&upgraded, &result.after))
            return false;
    } else {
        result.after = result.before;
    }
    for (stat = 0; stat < CHUM_DERIVED_STAT_COUNT; ++stat)
        if (game_derived_stat_value(
                &result.before, (chum_derived_stat)stat) !=
            game_derived_stat_value(
                &result.after, (chum_derived_stat)stat))
            result.changed_mask |=
                UINT32_C(1) << (unsigned int)stat;
    *preview = result;
    return true;
}

bool game_advancement_refunds_allowed(void)
{
    return false;
}

game_event game_buy_attribute(game_state *game, int crew_index,
                              chum_attribute attribute)
{
    chum_crew_member *member;
    int cost;
    if (!game || game->mode != GAME_MODE_CHARACTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    cost = game_attribute_upgrade_cost(member, attribute);
    if (cost < 0) {
        set_message(game, "That attribute is already at its hard cap.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->advancement < cost) {
        (void)snprintf(game->message, sizeof game->message,
                       "%s needs %d advancement; %d is available.",
                       game_attribute_name(attribute), cost,
                       member->advancement);
        return GAME_EVENT_CONFIRM;
    }
    member->advancement -= cost;
    member->attributes[(int)attribute]++;
    sync_member_derived(member, false);
    (void)snprintf(game->message, sizeof game->message,
                   "%s raises %s to %d for %d advancement.",
                   game_crew_member_name(game, crew_index),
                   game_attribute_name(attribute),
                   member->attributes[(int)attribute], cost);
    return GAME_EVENT_REWARD;
}

game_event game_buy_skill(game_state *game, int crew_index,
                          chum_skill skill)
{
    chum_crew_member *member;
    int cost;
    if (!game || game->mode != GAME_MODE_CHARACTER ||
        crew_index < 0 || crew_index >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[crew_index];
    cost = game_skill_upgrade_cost(member, skill);
    if (cost < 0) {
        set_message(
            game,
            "Skill cap or linked-attribute prerequisite blocks that upgrade.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->advancement < cost) {
        (void)snprintf(game->message, sizeof game->message,
                       "%s needs %d advancement; %d is available.",
                       game_skill_name(skill), cost, member->advancement);
        return GAME_EVENT_CONFIRM;
    }
    member->advancement -= cost;
    member->skills[(int)skill]++;
    (void)snprintf(game->message, sizeof game->message,
                   "%s raises %s to %d for %d advancement.",
                   game_crew_member_name(game, crew_index),
                   game_skill_name(skill),
                   member->skills[(int)skill], cost);
    return GAME_EVENT_REWARD;
}
