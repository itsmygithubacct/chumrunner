/*
 * Vendors, campaign clock, services, cyberware and program purchases,
 * and Matrix file trade.
 */

#include "game_internal.h"

static int vendor_price(const game_state *game, const chum_vendor *vendor,
                        int owner, int base, bool selling);

const char *game_vendor_policy_name(chum_vendor_policy policy)
{
    static const char *const names[CHUM_VENDOR_RESTRICTED + 1] = {
        "LEGAL/GENERAL",
        "WEAPONS/ARMOR",
        "TECHNICAL/DECK",
        "MAGIC",
        "RESTRICTED/UNDERGROUND"
    };
    return policy >= CHUM_VENDOR_GENERAL &&
           policy <= CHUM_VENDOR_RESTRICTED ?
           names[(int)policy] : "INVALID";
}

int game_campaign_local_hour(const game_state *game)
{
    int campaign_hour = game ? game->campaign_hour : 0;
    return (
        campaign_hour % CHUM_CAMPAIGN_DAY_HOURS +
        CHUM_CAMPAIGN_START_LOCAL_HOUR
    ) % CHUM_CAMPAIGN_DAY_HOURS;
}

int game_campaign_day(const game_state *game)
{
    return game ? game->campaign_hour / CHUM_CAMPAIGN_DAY_HOURS + 1 : 1;
}

int campaign_hour_from_local(int local_hour)
{
    return (
        local_hour - CHUM_CAMPAIGN_START_LOCAL_HOUR +
        CHUM_CAMPAIGN_DAY_HOURS
    ) % CHUM_CAMPAIGN_DAY_HOURS;
}

chum_campaign_phase game_campaign_phase_for(const game_state *game)
{
    int hour = game_campaign_local_hour(game);
    if (hour >= 5 && hour < 8) return CHUM_CAMPAIGN_DAWN;
    if (hour >= 8 && hour < 18) return CHUM_CAMPAIGN_DAY;
    if (hour >= 18 && hour < 21) return CHUM_CAMPAIGN_DUSK;
    return CHUM_CAMPAIGN_NIGHT;
}

const char *game_campaign_phase_name(chum_campaign_phase phase)
{
    static const char *const names[CHUM_CAMPAIGN_PHASE_COUNT] = {
        "DAWN", "DAY", "DUSK", "NIGHT"
    };
    return phase >= CHUM_CAMPAIGN_DAWN &&
           phase < CHUM_CAMPAIGN_PHASE_COUNT ?
           names[(int)phase] : "INVALID";
}

int game_campaign_encounter_pressure(const game_state *game)
{
    return game_campaign_phase_for(game) == CHUM_CAMPAIGN_NIGHT ? 1 : 0;
}

static bool local_hour_in_window(int hour, int open_hour, int close_hour)
{
    if (open_hour == close_hour) return true;
    if (open_hour < close_hour)
        return hour >= open_hour && hour < close_hour;
    return hour >= open_hour || hour < close_hour;
}

bool game_vendor_schedule_open(const game_state *game, int vendor_id)
{
    const chum_vendor *vendor = game_content_vendor(vendor_id);
    return game && vendor &&
           local_hour_in_window(
               game_campaign_local_hour(game),
               vendor->open_hour, vendor->close_hour);
}

int game_transit_fare(const game_state *game, int direction)
{
    int fare;
    chum_campaign_phase phase;
    if (!game || (direction != -1 && direction != 1)) return -1;
    fare = direction > 0 ? 12 : 8;
    phase = game_campaign_phase_for(game);
    if (phase == CHUM_CAMPAIGN_DUSK)
        fare += CHUM_TRANSIT_DUSK_SURCHARGE;
    else if (phase == CHUM_CAMPAIGN_NIGHT)
        fare += CHUM_TRANSIT_NIGHT_SURCHARGE;
    return fare;
}

bool vendor_policy_accessible(const game_state *game,
                                     const chum_vendor *vendor)
{
    int index;
    if (!game || !vendor ||
        current_district_id(game) != vendor->area_id ||
        !local_hour_in_window(
            game_campaign_local_hour(game),
            vendor->open_hour, vendor->close_hour) ||
        game->mission_stage < vendor->unlock_stage ||
        vendor->faction_id < 0 ||
        vendor->faction_id >= CHUM_FACTION_COUNT ||
        game->faction_reputation[vendor->faction_id] <
            vendor->minimum_faction_reputation ||
        game->reputation < vendor->minimum_global_reputation ||
        (vendor->required_contact_id >= 0 &&
         !game_contact_available(game, vendor->required_contact_id)))
        return false;
    if (vendor->policy == CHUM_VENDOR_GENERAL ||
        vendor->policy == CHUM_VENDOR_WEAPONS)
        return true;
    if (vendor->policy == CHUM_VENDOR_RESTRICTED)
        return true;
    for (index = 0; index < CHUM_CREW_COUNT; ++index) {
        chum_derived_stats derived;
        if (!member_conscious(&game->crew[index]) ||
            game->crew[index].deck_condition <= 0 ||
            !game_derive_stats(&game->crew[index], &derived))
            continue;
        if (vendor->policy == CHUM_VENDOR_TECHNICAL &&
            (derived.matrix_score >= 12 || derived.security_score >= 12))
            return true;
        if (vendor->policy == CHUM_VENDOR_MAGICAL &&
            derived.magic_score >= 12)
            return true;
    }
    return false;
}

static int vendor_price(const game_state *game, const chum_vendor *vendor,
                        int owner, int base, bool selling)
{
    chum_derived_stats derived;
    int social = 0;
    int value;
    if (owner >= 0 && owner < CHUM_CREW_COUNT &&
        game_derive_stats(&game->crew[owner], &derived))
        social = derived.social_score;
    value = (base * vendor->markup + 99) / 100;
    value = maximum_int(1, value - social / 3);
    if (selling) value = maximum_int(1, value * 45 / 100);
    return value;
}

bool vendor_stocked(const chum_vendor *vendor,
                           chum_inventory_section section, int record_id)
{
    uint32_t bit;
    if (!vendor || record_id < 0 || record_id >= section_count(section))
        return false;
    if (section == CHUM_INVENTORY_EQUIPMENT)
        return (vendor->equipment_mask & equipment_bit(record_id)) != 0u;
    bit = UINT32_C(1) << (unsigned int)record_id;
    if (section == CHUM_INVENTORY_ITEMS)
        return (vendor->item_mask & bit) != 0u;
    return (vendor->ammo_mask & bit) != 0u;
}

int game_vendor_quote(const game_state *game, int vendor_id, int owner,
                      chum_inventory_section section, int record_id,
                      bool selling)
{
    const chum_vendor *vendor = game_content_vendor(vendor_id);
    int base;
    if (!game || !vendor || owner < 0 || owner >= CHUM_CREW_COUNT ||
        !vendor_policy_accessible(game, vendor) ||
        !vendor_stocked(vendor, section, record_id))
        return 0;
    if (section == CHUM_INVENTORY_ITEMS) {
        const chum_item *item = game_content_item(record_id);
        if (!item) return 0;
        base = item->price;
    } else if (section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo = game_content_ammo(record_id);
        if (!ammo) return 0;
        base = ammo->price;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        const chum_equipment *equipment =
            game_content_equipment(record_id);
        if (!equipment) return 0;
        base = equipment->price;
    } else {
        return 0;
    }
    return vendor_price(game, vendor, owner, base, selling);
}

game_event game_open_inventory(game_state *game)
{
    bool stash;
    if (!game ||
        (game->mode != GAME_MODE_WORLD &&
         game->mode != GAME_MODE_SERVICES))
        return GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_SERVICES &&
        game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    stash = game_service_available(game, CHUM_SERVICE_STASH);
    game->mode = GAME_MODE_INVENTORY;
    game->economy_owner = stash ? -1 : game->active_crew;
    game->economy_section = CHUM_INVENTORY_ITEMS;
    game->economy_cursor = 0;
    set_message(game, stash ?
                "Safehouse stash open; transfer preparation is persistent." :
                "Field inventory open; the shared stash is out of reach.");
    return GAME_EVENT_CONFIRM;
}

game_event game_open_vendor(game_state *game)
{
    const chum_area *area;
    const chum_area_action *vendor_action;
    int preferred_vendor = -1;
    int index;
    if (!game || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    area = current_area(game);
    vendor_action = nearby_area_action(
        game, CHUM_AREA_TRIGGER_ACTION,
        CHUM_AREA_EFFECT_VENDOR, true);
    if (vendor_action && area)
        preferred_vendor = area->vendor_id;
    else if (!nearby_area_effect(game, CHUM_AREA_EFFECT_DIALOGUE))
        return GAME_EVENT_NONE;
    for (index = 0; index < CHUM_VENDOR_COUNT; ++index) {
        const chum_vendor *vendor = game_content_vendor(index);
        if (!vendor ||
            (preferred_vendor >= 0 && index != preferred_vendor) ||
            vendor->area_id != current_district_id(game))
            continue;
        if (!game_vendor_schedule_open(game, index)) {
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is closed at %02d:00; hours %02d:00-%02d:00.",
                vendor->name, game_campaign_local_hour(game),
                vendor->open_hour, vendor->close_hour);
            return GAME_EVENT_CONFIRM;
        }
        if (!vendor_policy_accessible(game, vendor)) {
            set_message(game,
                        "This supplier requires more progress, skill, or trust.");
            return GAME_EVENT_CONFIRM;
        }
        game->mode = GAME_MODE_VENDOR;
        game->vendor_id = index;
        game->economy_owner = game->active_crew;
        game->economy_section = CHUM_INVENTORY_ITEMS;
        game->economy_cursor = 0;
        (void)snprintf(game->message, sizeof game->message,
                       "%s opens a priced, policy-filtered catalog.",
                       vendor->name);
        return GAME_EVENT_CONFIRM;
    }
    set_message(game, "No supplier works from this contact point.");
    return GAME_EVENT_CONFIRM;
}

game_event game_economy_move(game_state *game, int dx, int dy)
{
    int count;
    int step;
    if (!game || absolute_int(dx) + absolute_int(dy) != 1 ||
        (game->mode != GAME_MODE_INVENTORY &&
         game->mode != GAME_MODE_VENDOR &&
         game->mode != GAME_MODE_SERVICES))
        return GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_SERVICES &&
        game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (dx != 0) {
        if (game->mode == GAME_MODE_INVENTORY &&
            game_service_available(game, CHUM_SERVICE_STASH)) {
            int encoded = game->economy_owner + 1;
            encoded = (encoded + dx + CHUM_CREW_COUNT + 1) %
                      (CHUM_CREW_COUNT + 1);
            game->economy_owner = encoded - 1;
        } else {
            int owner = game->economy_owner < 0 ?
                game->active_crew : game->economy_owner;
            game->economy_owner =
                (owner + dx + CHUM_CREW_COUNT) % CHUM_CREW_COUNT;
        }
        if (game->mode == GAME_MODE_SERVICES &&
            game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL)
            (void)game_service_option_move(game, 1);
        if (game->mode == GAME_MODE_SERVICES &&
            game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT)
            game->service_option =
                game->crew_runner_ids[game->economy_owner];
        return GAME_EVENT_CONFIRM;
    }
    if (game->mode == GAME_MODE_SERVICES) {
        for (step = 0; step < CHUM_SERVICE_COUNT; ++step) {
            game->service_cursor =
                (game->service_cursor + dy + CHUM_SERVICE_COUNT) %
                CHUM_SERVICE_COUNT;
            if (game_service_available(
                    game, (chum_service)game->service_cursor))
                break;
        }
        if (game->service_cursor == CHUM_SERVICE_SPELL_TRAINING &&
            game->service_option >= CHUM_SPELL_COUNT)
            game->service_option = 0;
        if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT)
            game->service_option =
                game->crew_runner_ids[game->economy_owner];
        if (game->service_cursor == CHUM_SERVICE_DECK_UPGRADE &&
            game->service_option >= CHUM_CYBERDECK_COUNT)
            game->service_option = 0;
        if (game->service_cursor == CHUM_SERVICE_CYBERWARE_INSTALL) {
            const chum_equipment *equipment =
                game_content_equipment(game->service_option);
            const chum_crew_member *member =
                &game->crew[game->economy_owner];
            if (!equipment ||
                equipment->slot != CHUM_SLOT_CYBERWARE ||
                equipment->capacity_cost <= 0 ||
                (member->owned_equipment_mask &
                 equipment_bit(game->service_option)) == 0u)
                (void)game_service_option_move(game, 1);
        }
        return GAME_EVENT_CONFIRM;
    }
    count = section_count(game->economy_section);
    game->economy_cursor =
        (game->economy_cursor + dy + count) % count;
    return GAME_EVENT_CONFIRM;
}

game_event game_economy_toggle_section(game_state *game)
{
    if (!game ||
        (game->mode != GAME_MODE_INVENTORY &&
         game->mode != GAME_MODE_VENDOR))
        return GAME_EVENT_NONE;
    game->economy_section =
        (chum_inventory_section)(((int)game->economy_section + 1) % 3);
    game->economy_cursor = 0;
    return GAME_EVENT_CONFIRM;
}

game_event game_vendor_buy(game_state *game, int owner,
                           chum_inventory_section section, int record_id)
{
    const chum_vendor *vendor;
    bool route_closed;
    int price;
    int quantity = 1;
    if (!game || game->mode != GAME_MODE_VENDOR ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        !(vendor = game_content_vendor(game->vendor_id)) ||
        !vendor_policy_accessible(game, vendor) ||
        !vendor_stocked(vendor, section, record_id))
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(&game->crew[owner])) {
        set_message(game, "This runner is absent from the vendor.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        const chum_item *item = game_content_item(record_id);
        if (!item) return GAME_EVENT_NONE;
        price = vendor_price(game, vendor, owner, item->price, false);
    } else if (section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo = game_content_ammo(record_id);
        if (!ammo) return GAME_EVENT_NONE;
        price = vendor_price(game, vendor, owner, ammo->price, false);
        quantity = ammo->bundle;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        const chum_equipment *equipment =
            game_content_equipment(record_id);
        if (!equipment ||
            (game->crew[owner].owned_equipment_mask &
             equipment_bit(record_id)) != 0u)
            return GAME_EVENT_NONE;
        price = vendor_price(
            game, vendor, owner, equipment->price, false);
    } else {
        return GAME_EVENT_NONE;
    }
    if (!owner_has_capacity(game, owner, section, record_id, quantity)) {
        set_message(game, "Purchase rejected: personal carry is full.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < price) {
        (void)snprintf(game->message, sizeof game->message,
                       "Purchase costs %d credits; only %d remain.",
                       price, game->credits);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= price;
    if (section == CHUM_INVENTORY_ITEMS)
        game->crew[owner].inventory[record_id]++;
    else if (section == CHUM_INVENTORY_AMMO)
        game->crew[owner].ammo[record_id] += quantity;
    else
        game->crew[owner].owned_equipment_mask |=
            equipment_bit(record_id);
    game_advance_campaign_time(game, vendor->fulfillment_hours);
    if (vendor->faction_favor_cost > 0) {
        int *faction_reputation =
            &game->faction_reputation[vendor->faction_id];
        *faction_reputation = maximum_int(
            -10, *faction_reputation - vendor->faction_favor_cost);
    }
    route_closed = !vendor_policy_accessible(game, vendor);
    if (route_closed) {
        game->mode = GAME_MODE_WORLD;
        game->vendor_id = -1;
    }
    (void)snprintf(game->message, sizeof game->message,
                   "%s buys %d unit%s for C%d // route %dH F%d%s.",
                   game_crew_member_name(game, owner), quantity,
                   quantity == 1 ? "" : "s", price,
                   vendor->fulfillment_hours,
                   vendor->faction_favor_cost,
                   route_closed ? " // CACHE CLOSED" : "");
    return GAME_EVENT_REWARD;
}

game_event game_vendor_sell(game_state *game, int owner,
                            chum_inventory_section section, int record_id)
{
    const chum_vendor *vendor;
    int price;
    if (!game || game->mode != GAME_MODE_VENDOR ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        !(vendor = game_content_vendor(game->vendor_id)) ||
        !vendor_policy_accessible(game, vendor) ||
        !vendor_stocked(vendor, section, record_id))
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(&game->crew[owner])) {
        set_message(game, "This runner is absent from the vendor.");
        return GAME_EVENT_CONFIRM;
    }
    if (section == CHUM_INVENTORY_ITEMS) {
        const chum_item *item = game_content_item(record_id);
        if (!item || game->crew[owner].inventory[record_id] < 1)
            return GAME_EVENT_NONE;
        price = vendor_price(game, vendor, owner, item->price, true);
        game->crew[owner].inventory[record_id]--;
    } else if (section == CHUM_INVENTORY_AMMO) {
        const chum_ammo *ammo = game_content_ammo(record_id);
        int quantity;
        if (!ammo || game->crew[owner].ammo[record_id] < 1)
            return GAME_EVENT_NONE;
        quantity = minimum_int(
            ammo->bundle, game->crew[owner].ammo[record_id]);
        price = vendor_price(game, vendor, owner, ammo->price, true);
        price = maximum_int(1, price * quantity / ammo->bundle);
        game->crew[owner].ammo[record_id] -= quantity;
    } else if (section == CHUM_INVENTORY_EQUIPMENT) {
        const chum_equipment *equipment =
            game_content_equipment(record_id);
        uint64_t bit = equipment_bit(record_id);
        if (!equipment || equipment->price < 1 ||
            (game->crew[owner].owned_equipment_mask & bit) == 0u ||
            equipment_is_equipped(&game->crew[owner], record_id))
            return GAME_EVENT_NONE;
        price = vendor_price(
            game, vendor, owner, equipment->price, true);
        game->crew[owner].owned_equipment_mask &= ~bit;
        if (equipment->slot == CHUM_SLOT_WEAPON) {
            game->crew[owner].ammo[equipment->ammo_id] +=
                game->crew[owner].weapon_ammo[record_id];
            game->crew[owner].weapon_ammo[record_id] = 0;
        }
    } else {
        return GAME_EVENT_NONE;
    }
    game->credits += price;
    (void)snprintf(game->message, sizeof game->message,
                   "%s sells selected stock for %d credits.",
                   game_crew_member_name(game, owner), price);
    return GAME_EVENT_REWARD;
}

game_event game_open_services(game_state *game)
{
    int service;
    if (!game || game->mode != GAME_MODE_WORLD ||
        !service_access(game) ||
        (game->dialogue_flags &
         CHUM_SAFEHOUSE_CALLBACK_PENDING_MASK) != 0u)
        return GAME_EVENT_NONE;
    game->mode = GAME_MODE_SERVICES;
    game->economy_owner = game->active_crew;
    game->service_cursor = 0;
    for (service = CHUM_SERVICE_STASH;
         service < CHUM_SERVICE_COUNT; ++service)
        if (game_service_available(game, (chum_service)service)) {
            game->service_cursor = service;
            break;
        }
    game->service_option = 0;
    set_message(
        game, safehouse_access(game) ?
        "Safehouse services price every preparation and recovery." :
        transit_stop_access(game) ?
        "Transit kiosk open; only paid district routes are available." :
        "Service counter open; only its authored options are available.");
    queue_safehouse_callback(game);
    return GAME_EVENT_CONFIRM;
}

static int conscious_runner_count(const game_state *game)
{
    int count = 0;
    int index;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (member_conscious(&game->crew[index]))
            count++;
    return count;
}

int roster_slot_for_runner(const game_state *game, int runner_id)
{
    int slot;
    if (!game || runner_id < 0 ||
        runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT)
        return -1;
    for (slot = 0; slot < CHUM_CREW_COUNT; ++slot)
        if (game->crew_runner_ids[slot] == runner_id)
            return slot;
    return -1;
}

const chum_crew_member *game_roster_member(
    const game_state *game, int runner_id)
{
    int slot = roster_slot_for_runner(game, runner_id);
    if (!game || runner_id < 0 ||
        runner_id >= CHUM_RECRUITABLE_RUNNER_COUNT)
        return NULL;
    return slot >= 0 ?
        &game->crew[slot] : &game->runner_roster[runner_id];
}

bool game_recruit_available(const game_state *game, int runner_id)
{
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    return game && runner && !runner->player_character &&
           game->mission_stage >= runner->unlock_stage &&
           game_contact_available(game, runner->contact_id);
}

void capture_slot_runner(game_state *game, int slot)
{
    int runner_id;
    if (!game || slot < 0 || slot >= CHUM_CREW_COUNT) return;
    runner_id = game->crew_runner_ids[slot];
    if (runner_id >= 0 && runner_id < CHUM_RECRUITABLE_RUNNER_COUNT)
        game->runner_roster[runner_id] = game->crew[slot];
}

void activate_roster_runner(game_state *game, int slot,
                                   int runner_id)
{
    const chum_recruitable_runner *runner =
        game_content_recruitable_runner(runner_id);
    const chum_runner_ai_profile *profile;
    if (!game || !runner || slot <= 0 || slot >= CHUM_CREW_COUNT)
        return;
    game->crew[slot] = game->runner_roster[runner_id];
    game->crew[slot].runner_state = CHUM_RUNNER_ACTIVE;
    game->crew[slot].recovery_runs = 0;
    game->crew[slot].hp = game->crew[slot].max_hp;
    game->crew[slot].stun = 0;
    game->crew[slot].status = CHUM_STATUS_CLEAR;
    game->crew[slot].overwatch = 0;
    game->crew[slot].sustained_spell = -1;
    game->crew[slot].magic_barrier = 0;
    game->crew[slot].battle_x = 1;
    game->crew[slot].battle_y = 1 + slot * 2;
    game->crew_runner_ids[slot] = runner_id;
    (void)game_loyalty_change(game, slot, CHUM_LOYALTY_PAY, 0);
    game->runner_roster[runner_id] = game->crew[slot];
    profile = game_content_runner_ai_profile(runner->ai_profile_id);
    game->crew_posture[slot] = profile ?
        profile->default_posture : CHUM_POSTURE_FOLLOW;
}

static game_event clinic_service(game_state *game, int owner)
{
    chum_crew_member *member;
    const int cost = CHUM_RECOVERY_CLINIC_COST;
    if (owner < 0 || owner >= CHUM_CREW_COUNT) return GAME_EVENT_NONE;
    member = &game->crew[owner];
    if (member->runner_state == CHUM_RUNNER_AVAILABLE) {
        set_message(game, "That runner is not under an active crew contract.");
        return GAME_EVENT_CONFIRM;
    }
    if (!member_on_active_roster(member)) {
        set_message(
            game,
            member->runner_state == CHUM_RUNNER_CAPTURED ?
            "A captured runner must be recovered through the contract desk." :
            "A permanently lost runner cannot receive clinic treatment.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->hp == member->max_hp && member->stun == 0 &&
        member->sustained_spell < 0 &&
        member->runner_state == CHUM_RUNNER_ACTIVE) {
        set_message(game, "The selected runner needs no clinic treatment.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Clinic treatment costs 45 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->hp = member->max_hp;
    member->stun = 0;
    member->edge = member->max_edge;
    member->status = CHUM_STATUS_CLEAR;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    member->runner_state = CHUM_RUNNER_ACTIVE;
    member->recovery_runs = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "%s receives full clinic treatment for %d credits.",
                   game_crew_member_name(game, owner), cost);
    return GAME_EVENT_REWARD;
}

game_event deck_repair_service(game_state *game, int owner)
{
    chum_crew_member *member;
    const chum_cyberdeck *deck;
    const int cost = 25;
    if (owner < 0 || owner >= CHUM_CREW_COUNT) return GAME_EVENT_NONE;
    member = &game->crew[owner];
    deck = game_content_cyberdeck(member->deck_id);
    if (!deck) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "That runner is absent from the deck bench.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->deck_condition >= deck->max_condition) {
        set_message(game, "The selected runner's deck is already fully repaired.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Deck bench repair costs 25 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->deck_condition = deck->max_condition;
    (void)snprintf(game->message, sizeof game->message,
                   "%s's deck is restored for %d credits.",
                   game_crew_member_name(game, owner), cost);
    return GAME_EVENT_REWARD;
}

game_event game_deck_upgrade(game_state *game, int owner, int deck_id)
{
    chum_crew_member *member;
    const chum_cyberdeck *current;
    const chum_cyberdeck *candidate;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    if (game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (!game_service_available(game, CHUM_SERVICE_DECK_UPGRADE))
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    current = game_content_cyberdeck(member->deck_id);
    candidate = game_content_cyberdeck(deck_id);
    if (!current || !candidate) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "Deck upgrades require a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (candidate->tier <= current->tier) {
        set_message(game, "Select a higher-tier deck for a permanent upgrade.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < candidate->price) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s costs %d credits; no deck trade-in is available.",
            candidate->name, candidate->price);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= candidate->price;
    member->deck_id = deck_id;
    member->deck_condition = candidate->max_condition;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s upgrades to %s for %d credits // tier %d // memory %d.",
        game_crew_member_name(game, owner), candidate->name,
        candidate->price,
        candidate->tier, candidate->memory);
    return GAME_EVENT_REWARD;
}

static game_event transit_service(game_state *game, int direction)
{
    const chum_area *source = current_area(game);
    const chum_area *destination;
    int source_district = current_district_id(game);
    int destination_id = source_district + direction;
    int maximum_unlocked =
        minimum_int(CHUM_DISTRICT_COUNT - 1, game->mission_stage + 1);
    int cost = game_transit_fare(game, direction);
    chum_campaign_phase departure_phase =
        game_campaign_phase_for(game);
    if (!source ||
        (source->kind != CHUM_AREA_EXTERIOR &&
         source->kind != CHUM_AREA_PUBLIC_INTERIOR) ||
        destination_id < 0 ||
        destination_id >= CHUM_DISTRICT_COUNT ||
        destination_id > maximum_unlocked ||
        (game->map_mask &
         (UINT32_C(1) << (unsigned int)destination_id)) == 0u) {
        set_message(game,
                    "Transit has no unlocked destination in that direction.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Transit fare cannot be paid without stranding.");
        return GAME_EVENT_CONFIRM;
    }
    destination = game_content_area(destination_id);
    if (!destination) return GAME_EVENT_NONE;
    if (game->generated_contract.state == CHUM_CONTRACT_ACTIVE &&
        game_in_district(game, game->generated_contract.target_area) &&
        (game->generated_contract.objective_mask &
         CHUM_OBJECTIVE_EXTRACT) != 0u) {
        const chum_run_family *family =
            game_content_run_family(
                (int)game->generated_contract.family);
        chum_contract_outcome outcome =
            game->generated_contract.outcome != CHUM_OUTCOME_NONE ?
            game->generated_contract.outcome :
            (family && family->quiet_outcome ?
             CHUM_OUTCOME_QUIET : CHUM_OUTCOME_LOUD);
        (void)game_contract_record_objective(
            game, CHUM_OBJECTIVE_EXTRACT, outcome);
        if (game_contract_required_complete(
                &game->generated_contract))
            (void)game_contract_resolve(
                game, CHUM_CONTRACT_SUCCESS, outcome);
    }
    game->credits -= cost;
    game->area_id = destination_id;
    record_generated_arrival(game, destination_id);
    game->player_x = destination->entry_x;
    game->player_y = destination->entry_y;
    snap_player_position(game);
    game->mode = GAME_MODE_WORLD;
    game->vendor_id = -1;
    game_advance_campaign_time(game, 1);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s transit costs %d credits at %s; return routes remain open.",
        direction > 0 ? "Outbound" : "Inbound", cost,
        game_campaign_phase_name(departure_phase));
    return GAME_EVENT_REWARD;
}

static game_event runner_contract_service(game_state *game, int owner)
{
    chum_crew_member *member;
    const chum_recruitable_runner *candidate_record;
    const chum_crew_member *candidate_member;
    chum_crew_member candidate;
    int current_runner;
    int selected_runner;
    int assigned_slot;
    int contract_cost;
    bool player_contract_selected;
    if (owner < 0 || owner >= CHUM_CREW_COUNT) return GAME_EVENT_NONE;
    member = &game->crew[owner];
    current_runner = game->crew_runner_ids[owner];
    player_contract_selected =
        game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT &&
        game->service_option == 0;
    selected_runner = game->service_option;
    if (selected_runner < 0 ||
        selected_runner >= CHUM_RECRUITABLE_RUNNER_COUNT)
        selected_runner = current_runner;
    if (selected_runner == 0 && !player_contract_selected)
        selected_runner = current_runner;
    if (player_contract_selected) {
        set_message(game, "Rook's player contract cannot be changed.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->runner_state == CHUM_RUNNER_CAPTURED) {
        bool debt;
        int recovery_cost = game_runner_recovery_cost(game, owner);
        debt = game->credits < recovery_cost;
        if (debt) {
            game->credits = 0;
            game->reputation = maximum_int(0, game->reputation - 1);
        } else {
            game->credits -= recovery_cost;
        }
        member->hp = maximum_int(1, member->max_hp / 4);
        member->stun = minimum_int(
            member->max_stun - 1, member->max_stun / 2);
        member->runner_state = CHUM_RUNNER_RECOVERING;
        member->recovery_runs = 2;
        member->status = CHUM_STATUS_CLEAR;
        member->overwatch = 0;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        if (debt)
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is recovered on debt; all credits and up to 1 reputation are spent.",
                game_crew_member_name(game, owner));
        else
            (void)snprintf(
                game->message, sizeof game->message,
                "%s is recovered for %d credits and needs two recovery rests.",
                game_crew_member_name(game, owner), recovery_cost);
        capture_slot_runner(game, owner);
        return GAME_EVENT_REWARD;
    }
    if (member->runner_state == CHUM_RUNNER_LOST &&
        selected_runner == current_runner) {
        set_message(game, "Permanent roster loss cannot be reversed.");
        return GAME_EVENT_CONFIRM;
    }
    if (owner == 0) {
        set_message(game, "Rook cannot dismiss the player character.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->runner_state == CHUM_RUNNER_RECOVERING ||
        member->runner_state == CHUM_RUNNER_INCAPACITATED) {
        set_message(game, "Recovering runners cannot renegotiate contracts.");
        return GAME_EVENT_CONFIRM;
    }
    if (selected_runner == current_runner &&
        member->runner_state == CHUM_RUNNER_AVAILABLE) {
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(current_runner);
        if (!runner ||
            !game_contact_available(game, runner->contact_id)) {
            (void)snprintf(
                game->message, sizeof game->message,
                "%s declines while their network reputation is hostile.",
                game_crew_member_name(game, owner));
            return GAME_EVENT_CONFIRM;
        }
        contract_cost = game_runner_contract_cost(game, owner);
        if (game->credits < contract_cost) {
            (void)snprintf(game->message, sizeof game->message,
                           "%s requires a %d-credit contract.",
                           game_crew_member_name(game, owner), contract_cost);
            return GAME_EVENT_CONFIRM;
        }
        game->credits -= contract_cost;
        member->runner_state = CHUM_RUNNER_ACTIVE;
        member->recovery_runs = 0;
        member->hp = member->max_hp;
        member->stun = 0;
        (void)game_loyalty_change(
            game, owner, CHUM_LOYALTY_PAY, 0);
        (void)snprintf(game->message, sizeof game->message,
                       "%s rejoins for %d credits; paid terms restore trust.",
                       game_crew_member_name(game, owner), contract_cost);
        capture_slot_runner(game, owner);
        return GAME_EVENT_REWARD;
    }
    if (selected_runner == current_runner) {
        if (member->runner_state != CHUM_RUNNER_ACTIVE) {
            set_message(game, "That runner is not available for a contract.");
            return GAME_EVENT_CONFIRM;
        }
        if (conscious_runner_count(game) <= 1) {
            set_message(game, "The final active runner cannot be dismissed.");
            return GAME_EVENT_CONFIRM;
        }
        member->runner_state = CHUM_RUNNER_AVAILABLE;
        (void)game_loyalty_change(
            game, owner, CHUM_LOYALTY_DISMISSAL, 0);
        member->availability = maximum_int(0, member->availability - 5);
        member->status = CHUM_STATUS_CLEAR;
        member->overwatch = 0;
        member->sustained_spell = -1;
        member->magic_barrier = 0;
        if (game->active_crew == owner)
            game->active_crew = next_living_crew(game, owner);
        capture_slot_runner(game, owner);
        (void)snprintf(game->message, sizeof game->message,
                       "%s is dismissed; loyalty and availability fall.",
                       game_crew_member_name(game, owner));
        return GAME_EVENT_CONFIRM;
    }
    candidate_record =
        game_content_recruitable_runner(selected_runner);
    assigned_slot = roster_slot_for_runner(game, selected_runner);
    if (!candidate_record || candidate_record->player_character) {
        set_message(game, "Select a recruitable companion.");
        return GAME_EVENT_CONFIRM;
    }
    if (assigned_slot >= 0 && assigned_slot != owner) {
        set_message(game, "That runner is already assigned to another slot.");
        return GAME_EVENT_CONFIRM;
    }
    if (!game_recruit_available(game, selected_runner)) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s is locked until stage %d and a trusted contact.",
            candidate_record->name, candidate_record->unlock_stage);
        return GAME_EVENT_CONFIRM;
    }
    candidate_member =
        game_roster_member(game, selected_runner);
    if (!candidate_member ||
        candidate_member->runner_state != CHUM_RUNNER_AVAILABLE) {
        set_message(game, "That runner is not available for a contract.");
        return GAME_EVENT_CONFIRM;
    }
    candidate = *candidate_member;
    contract_cost = member_contract_cost(&candidate);
    if (game->credits < contract_cost) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s requires a %d-credit contract.",
            candidate_record->name, contract_cost);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= contract_cost;
    if (member->runner_state == CHUM_RUNNER_ACTIVE) {
        member->runner_state = CHUM_RUNNER_AVAILABLE;
        (void)game_loyalty_change(
            game, owner, CHUM_LOYALTY_DISMISSAL, 0);
        member->availability = maximum_int(0, member->availability - 5);
    }
    member->status = CHUM_STATUS_CLEAR;
    member->overwatch = 0;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    capture_slot_runner(game, owner);
    game->runner_roster[selected_runner] = candidate;
    activate_roster_runner(game, owner, selected_runner);
    if (game->active_crew < 0 ||
        !member_conscious(&game->crew[game->active_crew]))
        game->active_crew = owner;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s joins for %d credits // %s route // active cap %d.",
        candidate_record->name, contract_cost,
        game_recruit_route_name(candidate_record->route),
        CHUM_CREW_COUNT);
    return GAME_EVENT_REWARD;
}

game_event game_cyberware_install(game_state *game, int owner,
                                  int equipment_id)
{
    chum_crew_member *member;
    const chum_equipment *equipment;
    uint64_t bit;
    int capacity;
    const int cost = 20;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    if (game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (!game_service_available(game, CHUM_SERVICE_CYBERWARE_INSTALL))
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    equipment = game_content_equipment(equipment_id);
    bit = equipment_bit(equipment_id);
    if (!equipment || equipment->slot != CHUM_SLOT_CYBERWARE ||
        equipment->capacity_cost <= 0 ||
        (member->owned_equipment_mask & bit) == 0u) {
        set_message(game, "Select owned clinic-grade cyberware to install.");
        return GAME_EVENT_CONFIRM;
    }
    if (!member_on_active_roster(member)) {
        set_message(game, "Cyberware service requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if ((member->installed_cyberware_mask & bit) != 0u) {
        set_message(game, "That augmentation is already installed.");
        return GAME_EVENT_CONFIRM;
    }
    capacity = game_cyberware_capacity_used(member);
    if (capacity + equipment->capacity_cost > CHUM_CYBERWARE_CAPACITY) {
        (void)snprintf(
            game->message, sizeof game->message,
            "Capacity rejected: %d + %d exceeds the %d-point limit.",
            capacity, equipment->capacity_cost, CHUM_CYBERWARE_CAPACITY);
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Cyberware installation costs 20 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->installed_cyberware_mask |= bit;
    member->integrated_cyberware_mask |= bit;
    member->cyberware_id = equipment_id;
    sync_member_derived(member, false);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s installs %s for %d credits // capacity %d/%d // magic %d.",
        game_crew_member_name(game, owner), equipment->name, cost,
        game_cyberware_capacity_used(member), CHUM_CYBERWARE_CAPACITY,
        game_magic_rating(member));
    return GAME_EVENT_REWARD;
}

game_event game_cyberware_remove(game_state *game, int owner,
                                 int equipment_id)
{
    chum_crew_member *member;
    const chum_equipment *equipment;
    uint64_t bit;
    int index;
    const int cost = 10;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    if (game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (!game_service_available(game, CHUM_SERVICE_CYBERWARE_INSTALL))
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    equipment = game_content_equipment(equipment_id);
    bit = equipment_bit(equipment_id);
    if (!equipment || equipment->slot != CHUM_SLOT_CYBERWARE ||
        equipment->capacity_cost <= 0 ||
        (member->installed_cyberware_mask & bit) == 0u) {
        set_message(game, "Select an installed augmentation to remove.");
        return GAME_EVENT_CONFIRM;
    }
    if (!member_on_active_roster(member)) {
        set_message(game, "Cyberware service requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < cost) {
        set_message(game, "Cyberware removal costs 10 credits.");
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= cost;
    member->installed_cyberware_mask &= ~bit;
    member->cyberware_id = CHUM_UNAUGMENTED_EQUIPMENT;
    for (index = 0; index < CHUM_EQUIPMENT_COUNT; ++index)
        if ((member->installed_cyberware_mask & equipment_bit(index)) != 0u) {
            member->cyberware_id = index;
            break;
        }
    sync_member_derived(member, false);
    (void)snprintf(
        game->message, sizeof game->message,
        "%s removes %s for %d credits // capacity %d/%d; integration strain remains.",
        game_crew_member_name(game, owner), equipment->name, cost,
        game_cyberware_capacity_used(member), CHUM_CYBERWARE_CAPACITY);
    return GAME_EVENT_REWARD;
}

game_event game_spell_learn(game_state *game, int owner, int spell_id)
{
    chum_crew_member *member;
    const chum_spell *spell;
    uint32_t bit;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    if (game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (!game_service_available(game, CHUM_SERVICE_SPELL_TRAINING))
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    spell = game_content_spell(spell_id);
    bit = spell_bit(spell_id);
    if (!spell || bit == 0u) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "Spell training requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (member->skills[CHUM_SKILL_MAGIC] < 1 ||
        game_magic_rating(member) < 3) {
        set_message(
            game,
            "Spell training requires Magic skill and at least rating 3.");
        return GAME_EVENT_CONFIRM;
    }
    if ((member->known_spell_mask & bit) != 0u) {
        member->active_spell = spell_id;
        (void)snprintf(game->message, sizeof game->message,
                       "%s prepares %s.",
                       game_crew_member_name(game, owner),
                       spell->name);
        return GAME_EVENT_CONFIRM;
    }
    if (game->credits < spell->price) {
        (void)snprintf(game->message, sizeof game->message,
                       "%s training costs %d credits.",
                       spell->name, spell->price);
        return GAME_EVENT_CONFIRM;
    }
    game->credits -= spell->price;
    member->known_spell_mask |= bit;
    member->active_spell = spell_id;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s learns %s (%s, potency %d, drain %d) for %d credits.",
        game_crew_member_name(game, owner), spell->name,
        game_spell_role_name(spell->role), spell->potency,
        spell->drain, spell->price);
    return GAME_EVENT_REWARD;
}

game_event game_program_toggle(game_state *game, int owner,
                               chum_program program_id)
{
    chum_crew_member *member;
    const chum_cyberdeck *deck;
    const chum_program_record *program;
    uint32_t bit;
    bool owned;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        program_id < CHUM_PROGRAM_SPOOF ||
        program_id > CHUM_PROGRAM_PURGE)
        return GAME_EVENT_NONE;
    if (game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (!game_service_available(game, CHUM_SERVICE_PROGRAM_LOADOUT))
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    deck = game_content_cyberdeck(member->deck_id);
    program = game_content_program((int)program_id);
    bit = program_bit((int)program_id);
    if (!deck || !program || bit == 0u) return GAME_EVENT_NONE;
    if (!member_on_active_roster(member)) {
        set_message(game, "Program preparation requires a present runner.");
        return GAME_EVENT_CONFIRM;
    }
    if (program->minimum_tier > deck->tier) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s requires a tier-%d deck; %s is tier %d.",
            program->name, program->minimum_tier, deck->name, deck->tier);
        return GAME_EVENT_CONFIRM;
    }
    owned = (member->program_library_mask & bit) != 0u;
    if (!owned) {
        if (game->credits < program->price) {
            (void)snprintf(game->message, sizeof game->message,
                           "%s costs %d credits.", program->name,
                           program->price);
            return GAME_EVENT_CONFIRM;
        }
        game->credits -= program->price;
        member->program_library_mask |= bit;
    }
    if ((member->active_program_mask & bit) != 0u) {
        if (mask_count(member->active_program_mask) <= 1) {
            set_message(game, "A deck must keep at least one active program.");
            return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
        }
        member->active_program_mask &= ~bit;
        member->program_cooldown[(int)program_id] = 0;
        (void)snprintf(
            game->message, sizeof game->message,
            "%s unloads %s // memory %d/%d.",
            game_crew_member_name(game, owner), program->name,
            game_program_memory_used(member), deck->memory);
        return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
    }
    if (game_program_memory_used(member) + program->size > deck->memory) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s is licensed but needs %d memory; %d/%d is active.",
            program->name, program->size,
            game_program_memory_used(member), deck->memory);
        return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
    }
    member->active_program_mask |= bit;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s loads %s // memory %d/%d%s.",
        game_crew_member_name(game, owner), program->name,
        game_program_memory_used(member), deck->memory,
        owned ? "" : " // license purchased");
    return owned ? GAME_EVENT_CONFIRM : GAME_EVENT_REWARD;
}

game_event game_matrix_file_acquire(game_state *game, int owner, int file_id)
{
    chum_crew_member *member;
    const chum_cyberdeck *deck;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    deck = game_content_cyberdeck(member->deck_id);
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!deck || !file || bit == 0u) return GAME_EVENT_NONE;
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if ((member->matrix_file_mask & bit) != 0u) {
        set_message(game, "That file is already stored on this deck.");
        return GAME_EVENT_CONFIRM;
    }
    if (game_matrix_storage_used(member) + file->size > deck->storage) {
        (void)snprintf(
            game->message, sizeof game->message,
            "%s needs %d storage; %s has %d/%d occupied.",
            file->name, file->size, deck->name,
            game_matrix_storage_used(member), deck->storage);
        return GAME_EVENT_CONFIRM;
    }
    member->matrix_file_mask |= bit;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s stores %s // storage %d/%d.",
        game_crew_member_name(game, owner), file->name,
        game_matrix_storage_used(member), deck->storage);
    return GAME_EVENT_REWARD;
}

game_event game_matrix_file_transfer(game_state *game, int from_owner,
                                     int to_owner, int file_id)
{
    chum_crew_member *source;
    chum_crew_member *destination;
    const chum_cyberdeck *deck;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || from_owner < 0 || from_owner >= CHUM_CREW_COUNT ||
        to_owner < 0 || to_owner >= CHUM_CREW_COUNT ||
        from_owner == to_owner)
        return GAME_EVENT_NONE;
    source = &game->crew[from_owner];
    destination = &game->crew[to_owner];
    deck = game_content_cyberdeck(destination->deck_id);
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!deck || !file || bit == 0u ||
        (source->matrix_file_mask & bit) == 0u)
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(source) ||
        !member_inventory_accessible(destination)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if ((destination->matrix_file_mask & bit) != 0u) {
        set_message(game, "The destination deck already holds that file.");
        return GAME_EVENT_CONFIRM;
    }
    if (game_matrix_storage_used(destination) + file->size > deck->storage) {
        set_message(game, "The destination deck has insufficient storage.");
        return GAME_EVENT_CONFIRM;
    }
    source->matrix_file_mask &= ~bit;
    destination->matrix_file_mask |= bit;
    if (game->mode == GAME_MODE_TERMINAL &&
        game->terminal_section == CHUM_TERMINAL_FILES)
        game->terminal_cursor = 0;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s transfers %s to %s.",
        game_crew_member_name(game, from_owner), file->name,
        game_crew_member_name(game, to_owner));
    return GAME_EVENT_CONFIRM;
}

game_event game_matrix_file_delete(game_state *game, int owner, int file_id)
{
    chum_crew_member *member;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!file || bit == 0u || (member->matrix_file_mask & bit) == 0u)
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (file->mission_bound) {
        set_message(game, "Mission-bound data cannot be deleted.");
        return GAME_EVENT_CONFIRM;
    }
    member->matrix_file_mask &= ~bit;
    if (game->mode == GAME_MODE_TERMINAL &&
        game->terminal_section == CHUM_TERMINAL_FILES)
        game->terminal_cursor = 0;
    (void)snprintf(game->message, sizeof game->message,
                   "%s deletes %s.",
                   game_crew_member_name(game, owner), file->name);
    return GAME_EVENT_CONFIRM;
}

game_event game_matrix_file_sell(game_state *game, int owner, int file_id)
{
    chum_crew_member *member;
    const chum_matrix_file *file;
    uint32_t bit;
    if (!game || owner < 0 || owner >= CHUM_CREW_COUNT)
        return GAME_EVENT_NONE;
    member = &game->crew[owner];
    file = game_content_matrix_file(file_id);
    bit = matrix_file_bit(file_id);
    if (!file || bit == 0u || (member->matrix_file_mask & bit) == 0u)
        return GAME_EVENT_NONE;
    if (!member_inventory_accessible(member)) {
        set_message(game, "Captured or lost runner data is inaccessible.");
        return GAME_EVENT_CONFIRM;
    }
    if (file->mission_bound) {
        set_message(game, "Mission-bound data cannot be sold.");
        return GAME_EVENT_CONFIRM;
    }
    member->matrix_file_mask &= ~bit;
    game->credits += file->value;
    if (game->mode == GAME_MODE_TERMINAL &&
        game->terminal_section == CHUM_TERMINAL_FILES)
        game->terminal_cursor = 0;
    (void)snprintf(
        game->message, sizeof game->message,
        "%s sells %s for %d credits.",
        game_crew_member_name(game, owner), file->name, file->value);
    return GAME_EVENT_REWARD;
}

game_event game_service_option_move(game_state *game, int direction)
{
    int count;
    int step;
    int index;
    const chum_crew_member *member;
    if (!game || game->mode != GAME_MODE_SERVICES ||
        (direction != -1 && direction != 1))
        return GAME_EVENT_NONE;
    if (game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    member = &game->crew[game->economy_owner];
    if (game->service_cursor == CHUM_SERVICE_RUNNER_CONTRACT) {
        int selected = game->service_option;
        if (selected < 0 ||
            selected >= CHUM_RECRUITABLE_RUNNER_COUNT)
            selected = game->crew_runner_ids[game->economy_owner];
        selected =
            (selected + direction + CHUM_RECRUITABLE_RUNNER_COUNT) %
            CHUM_RECRUITABLE_RUNNER_COUNT;
        game->service_option = selected;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor == CHUM_SERVICE_SPELL_TRAINING) {
        game->service_option =
            (game->service_option + direction + CHUM_SPELL_COUNT) %
            CHUM_SPELL_COUNT;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor == CHUM_SERVICE_PROGRAM_LOADOUT) {
        game->service_option =
            (game->service_option + direction + CHUM_PROGRAM_COUNT) %
            CHUM_PROGRAM_COUNT;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor == CHUM_SERVICE_DECK_UPGRADE) {
        game->service_option =
            (game->service_option + direction + CHUM_CYBERDECK_COUNT) %
            CHUM_CYBERDECK_COUNT;
        return GAME_EVENT_CONFIRM;
    }
    if (game->service_cursor != CHUM_SERVICE_CYBERWARE_INSTALL)
        return GAME_EVENT_NONE;
    count = CHUM_EQUIPMENT_COUNT;
    index = game->service_option;
    for (step = 0; step < count; ++step) {
        const chum_equipment *equipment;
        index = (index + direction + count) % count;
        equipment = game_content_equipment(index);
        if (equipment && equipment->slot == CHUM_SLOT_CYBERWARE &&
            equipment->capacity_cost > 0 &&
            (member->owned_equipment_mask & equipment_bit(index)) != 0u) {
            game->service_option = index;
            return GAME_EVENT_CONFIRM;
        }
    }
    set_message(game, "This runner owns no clinic-grade augmentation.");
    return GAME_EVENT_CONFIRM;
}

static game_event cyberware_service(game_state *game, int owner)
{
    uint64_t bit = equipment_bit(game->service_option);
    if ((game->crew[owner].installed_cyberware_mask & bit) != 0u)
        return game_cyberware_remove(game, owner, game->service_option);
    return game_cyberware_install(game, owner, game->service_option);
}

game_event game_service_purchase(game_state *game, chum_service service,
                                 int owner)
{
    if (!game || game->mode != GAME_MODE_SERVICES)
        return GAME_EVENT_NONE;
    if (game_safehouse_callback_pending_runner(game) >= 0)
        return acknowledge_safehouse_callback(game);
    if (!service_access(game) ||
        service < CHUM_SERVICE_STASH || service >= CHUM_SERVICE_COUNT)
        return GAME_EVENT_NONE;
    if (!game_service_available(game, service)) {
        set_message(game,
                    "This site cannot provide the selected service.");
        return GAME_EVENT_CONFIRM;
    }
    if (service == CHUM_SERVICE_STASH)
        return game_open_inventory(game);
    if (service == CHUM_SERVICE_REST)
        return rest_at_safehouse(game);
    if (service == CHUM_SERVICE_CLINIC)
        return clinic_service(game, owner);
    if (service == CHUM_SERVICE_DECK_REPAIR)
        return deck_repair_service(game, owner);
    if (service == CHUM_SERVICE_TRANSIT_FORWARD)
        return transit_service(game, 1);
    if (service == CHUM_SERVICE_TRANSIT_BACK)
        return transit_service(game, -1);
    if (service == CHUM_SERVICE_RUNNER_CONTRACT)
        return runner_contract_service(game, owner);
    if (service == CHUM_SERVICE_CYBERWARE_INSTALL)
        return cyberware_service(game, owner);
    if (service == CHUM_SERVICE_SPELL_TRAINING)
        return game_spell_learn(game, owner, game->service_option);
    if (service == CHUM_SERVICE_DECK_UPGRADE)
        return game_deck_upgrade(game, owner, game->service_option);
    return game_program_toggle(
        game, owner, (chum_program)game->service_option);
}
