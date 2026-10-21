/*
 * Economy, store, campaign cadence, acquisition, inventory ownership,
 * and runner loadout selftests.
 */

#include "game_internal.h"

bool economy_place_at_contact(game_state *game, int area_id)
{
    int contact_x;
    int contact_y;
    if (!game || !game_content_area(area_id)) return false;
    game->area_id = area_id;
    if (!find_world_tile(game, 'N', &contact_x, &contact_y)) return false;
    game->player_x = contact_x;
    game->player_y = contact_y;
    game->mode = GAME_MODE_WORLD;
    game->vendor_id = -1;
    return true;
}

static uint32_t economy_random(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value ? value : UINT32_C(0x9e3779b9);
    return *state;
}

static uint32_t economy_hash_u32(uint32_t hash, uint32_t value)
{
    int byte_index;
    for (byte_index = 0; byte_index < 4; ++byte_index) {
        hash ^= value & UINT32_C(0xff);
        hash *= UINT32_C(16777619);
        value >>= 8;
    }
    return hash;
}

bool game_economy_selftest(char *error, size_t error_size,
                           chum_economy_report *report)
{
    enum { CAMPAIGNS_PER_PROFILE = 2048 };
    game_state game;
    chum_equipment_preview preview;
    chum_shot_preview shot_preview;
    chum_economy_report result = {
        .hash = UINT32_C(2166136261),
        .lowest_credits = INT_MAX,
        .highest_credits = INT_MIN,
        .income_routes = 2,
        .expense_families = 11,
        .upgrade_sinks = 5
    };
    int vendor_id;
    int credits_before;
    int hp_before;

    game_init(&game);
    if (game_open_inventory(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INVENTORY || game.economy_owner != -1 ||
        game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_AMMO, 1, 5) ==
            GAME_EVENT_NONE ||
        game.stash_ammo[1] != 7 || game.crew[0].ammo[1] != 5 ||
        game_inventory_transfer(
            &game, 0, 2, CHUM_INVENTORY_AMMO, 1, 2) ==
            GAME_EVENT_NONE ||
        game.crew[0].ammo[1] != 3 || game.crew[2].ammo[1] != 2)
        return fail_test(
            error, error_size,
            "inventory ammunition split or stash transfer failed");
    game.stash_equipment_mask |= equipment_bit(1);
    if (game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_EQUIPMENT, 1, 1) ==
            GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, 0, 2, CHUM_INVENTORY_EQUIPMENT, 1, 1) ==
            GAME_EVENT_NONE ||
        !game_equip(&game, 2, CHUM_SLOT_WEAPON, 1) ||
        game_inventory_drop(
            &game, 2, CHUM_INVENTORY_EQUIPMENT, 1, 1) !=
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "equipment ownership, trade, or equipped-item protection failed");
    game.crew[0].hp -= 10;
    hp_before = game.crew[0].hp;
    if (game_inventory_use(&game, 0, 0) != GAME_EVENT_REWARD ||
        game.crew[0].hp <= hp_before ||
        game_inventory_load(&game, 0) >
            game_inventory_capacity(&game, 0) ||
        game_inventory_load(&game, -1) > CHUM_STASH_CAPACITY)
        return fail_test(
            error, error_size,
            "inventory use or bounded capacity behavior failed");
    if (game_back(&game) == GAME_EVENT_NONE ||
        !economy_place_at_contact(&game, 1) ||
        game_open_inventory(&game) == GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_ITEMS, 0, 1) !=
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "field inventory reached the safehouse stash");

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(error, error_size,
                         "reload scenario did not enter combat");
    game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 7;
    game.crew[0].ammo[0] = 2;
    if (game_reload(&game, 0) == GAME_EVENT_NONE ||
        game.crew[0].weapon_ammo[game.crew[0].weapon_id] != 9 ||
        game.crew[0].ammo[0] != 0 || game.action_points != 2)
        return fail_test(error, error_size,
                         "partial reload did not spend reserve ammo and AP");
    game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 0;
    if (game_standard_attack_aim(&game, 0, 0) ||
        !game_standard_attack_preview(&game, 0, 0, &shot_preview) ||
        shot_preview.can_fire)
        return fail_test(error, error_size,
                         "empty weapon still produced a valid attack");
    game.enemy_count = 1;
    game.enemies[0].x = 2;
    game.enemies[0].y = 1;
    game.enemies[0].magazine = 0;
    game.enemies[0].reserve_ammo = 2;
    hp_before = game.crew[0].hp;
    enemy_turn(&game);
    if (game.enemies[0].magazine != 2 ||
        game.enemies[0].reserve_ammo != 0 ||
        game.crew[0].hp != hp_before)
        return fail_test(error, error_size,
                         "enemy reload did not replace its attack");

    game_init(&game);
    game.mission_stage = 2;
    game.campaign_hour = campaign_hour_from_local(16);
    if (!economy_place_at_contact(&game, 3) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "magical vendor admitted an unqualified crew");
    game_init(&game);
    game.mission_stage = 4;
    game.reputation = 4;
    game.campaign_hour = campaign_hour_from_local(18);
    if (!economy_place_at_contact(&game, 4) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(error, error_size,
                         "restricted vendor ignored its contact gate");

    for (vendor_id = 0; vendor_id < CHUM_VENDOR_COUNT; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        game_init(&game);
        game.mission_stage = vendor->unlock_stage;
        if (vendor->open_hour != vendor->close_hour)
            game.campaign_hour =
                campaign_hour_from_local(vendor->open_hour);
        if (vendor->policy == CHUM_VENDOR_MAGICAL &&
            !apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_test(error, error_size,
                             "magical vendor test build failed");
        if (vendor->policy == CHUM_VENDOR_RESTRICTED) {
            game.reputation = 4;
            game.contact_mask |= UINT32_C(1) << 4;
        }
        if (!economy_place_at_contact(&game, vendor->area_id) ||
            game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id ||
            game_back(&game) == GAME_EVENT_NONE)
            return fail_test(error, error_size,
                             "vendor policy did not admit a valid crew");
    }

    game_init(&game);
    game.credits = 1000;
    game.mission_stage = 1;
    if (!economy_place_at_contact(&game, 1) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        !game_equipment_preview(&game, 0, 1, &preview) ||
        !preview.compatible || !preview.affordable ||
        preview.load_after > preview.carry_capacity_after)
        return fail_test(error, error_size,
                         "equipment purchase preview was incomplete");
    {
        int cycle;
        for (cycle = 0; cycle < 256; ++cycle) {
            game.credits = 1000;
            credits_before = game.credits;
            if (game_vendor_buy(
                    &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                    GAME_EVENT_REWARD ||
                game_vendor_sell(
                    &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                    GAME_EVENT_REWARD ||
                game.credits >= credits_before)
                return fail_test(
                    error, error_size,
                    "consumable round trip yielded a profit");
            result.anti_profit_cycles++;

            game.credits = 1000;
            credits_before = game.credits;
            if (game_vendor_buy(
                    &game, 0, CHUM_INVENTORY_AMMO, 0) !=
                    GAME_EVENT_REWARD ||
                game_vendor_sell(
                    &game, 0, CHUM_INVENTORY_AMMO, 0) !=
                    GAME_EVENT_REWARD ||
                game.credits >= credits_before)
                return fail_test(
                    error, error_size,
                    "ammunition round trip yielded a profit");
            result.anti_profit_cycles++;

            game.credits = 1000;
            credits_before = game.credits;
            if (game_vendor_buy(
                    &game, 0, CHUM_INVENTORY_EQUIPMENT, 1) !=
                    GAME_EVENT_REWARD ||
                (game.crew[0].owned_equipment_mask &
                 equipment_bit(1)) == 0u ||
                game_vendor_sell(
                    &game, 0, CHUM_INVENTORY_EQUIPMENT, 1) !=
                    GAME_EVENT_REWARD ||
                game.credits >= credits_before)
                return fail_test(
                    error, error_size,
                    "equipment round trip yielded profit or lost ownership");
            result.anti_profit_cycles++;
        }
    }

    game_init(&game);
    game.credits = 1000;
    game.crew[0].hp -= 30;
    game.crew[1].hp = 10;
    game.crew[1].deck_condition = 40;
    game.crew[0].owned_equipment_mask |= equipment_bit(5);
    if (game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "safehouse services did not open");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) == GAME_EVENT_NONE ||
        game.credits != credits_before - 20)
        return fail_test(error, error_size,
                         "rest service charged the wrong amount");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_CLINIC, 1) != GAME_EVENT_REWARD ||
        game.credits != credits_before - 45 ||
        game.crew[1].hp != game.crew[1].max_hp)
        return fail_test(error, error_size,
                         "clinic service failed to restore its runner");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_DECK_REPAIR, 1) != GAME_EVENT_REWARD ||
        game.credits != credits_before - 25 ||
        game.crew[1].deck_condition !=
            game_content_cyberdeck(game.crew[1].deck_id)->max_condition)
        return fail_test(error, error_size,
                         "deck repair service failed");
    if (game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) ==
            GAME_EVENT_NONE ||
        game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE)
        return fail_test(error, error_size,
                         "runner dismissal service failed");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_RUNNER_CONTRACT, 2) !=
            GAME_EVENT_REWARD ||
        game.crew[2].runner_state != CHUM_RUNNER_ACTIVE ||
        game.credits != credits_before - game.crew[2].fee)
        return fail_test(error, error_size,
                         "runner hiring service failed");
    credits_before = game.credits;
    game.service_option = 5;
    if (game_service_purchase(
            &game, CHUM_SERVICE_CYBERWARE_INSTALL, 0) !=
            GAME_EVENT_REWARD ||
        game.crew[0].cyberware_id != 5 ||
        game.credits != credits_before - 20)
        return fail_test(error, error_size,
                         "cyberware installation service failed");
    {
        uint32_t library_before = game.crew[0].program_library_mask;
        uint32_t active_before = game.crew[0].active_program_mask;
        uint32_t files_before = matrix_file_bit(6);
        game.crew[0].matrix_file_mask = files_before;
        credits_before = game.credits;
        game.service_option = 0;
        if (game_service_purchase(
                &game, CHUM_SERVICE_DECK_UPGRADE, 0) ==
                GAME_EVENT_NONE ||
            game.credits != credits_before ||
            game.crew[0].deck_id != 0)
            return fail_test(error, error_size,
                             "cyberdeck sidegrade mutated the runner");
        game.service_option = 1;
        if (game_service_purchase(
                &game, CHUM_SERVICE_DECK_UPGRADE, 0) !=
                GAME_EVENT_REWARD ||
            game.crew[0].deck_id != 1 ||
            game.crew[0].deck_condition !=
                game_content_cyberdeck(1)->max_condition ||
            game.crew[0].program_library_mask != library_before ||
            game.crew[0].active_program_mask != active_before ||
            game.crew[0].matrix_file_mask != files_before ||
            game.credits !=
                credits_before - game_content_cyberdeck(1)->price)
            return fail_test(error, error_size,
                             "cyberdeck upgrade service failed");
    }
    credits_before = game.credits;
    game.service_option = 3;
    if (game_service_purchase(
            &game, CHUM_SERVICE_PROGRAM_LOADOUT, 0) !=
            GAME_EVENT_REWARD ||
        (game.crew[0].program_library_mask & program_bit(3)) == 0u ||
        game.credits !=
            credits_before - game_content_program(3)->price)
        return fail_test(error, error_size,
                         "program licensing sink failed");
    game.map_mask |= UINT32_C(1) << 1;
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_TRANSIT_FORWARD, 0) !=
            GAME_EVENT_REWARD ||
        game.mode != GAME_MODE_WORLD || game.area_id != 1 ||
        game.credits != credits_before - 12 ||
        game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "outbound transit service failed");
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_REST, 0) == GAME_EVENT_NONE ||
        game.credits != credits_before ||
        game_service_purchase(
            &game, CHUM_SERVICE_TRANSIT_BACK, 0) !=
            GAME_EVENT_REWARD ||
        game.area_id != 0 || game.mode != GAME_MODE_WORLD ||
        game.credits != credits_before - 8)
        return fail_test(error, error_size,
                         "transit kiosk gate or inbound route failed");

    game_init(&game);
    if (!apply_starter_archetype(&game, CHUM_ARCHETYPE_EMBER_SEER) ||
        game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(error, error_size,
                         "spell-training sink setup failed");
    game.credits = 1000;
    game.service_option = 2;
    credits_before = game.credits;
    if (game_service_purchase(
            &game, CHUM_SERVICE_SPELL_TRAINING, 0) !=
            GAME_EVENT_REWARD ||
        (game.crew[0].known_spell_mask & spell_bit(2)) == 0u ||
        game.credits !=
            credits_before - game_content_spell(2)->price)
        return fail_test(error, error_size,
                         "spell-training sink failed");

    {
        int gross;
        int net;
        int cipher_quote;
        int patch_quote;

        game_init(&game);
        game.credits = 0;
        cipher_quote = game_runner_payroll_quote(&game, 1);
        patch_quote = game_runner_payroll_quote(&game, 2);
        if (cipher_quote != 12 || patch_quote != 10 ||
            !game_contract_begin_story(&game, 0))
            return fail_test(error, error_size,
                             "runner-share quote setup failed");
        net = settle_completed_story_for_test(
            &game, CHUM_OUTCOME_QUIET);
        gross = game.story_contract.settled_reward;
        if (gross != 154 ||
            net != gross - cipher_quote - patch_quote ||
            game.credits != net ||
            game.crew[0].loyalty != 5 ||
            game.crew[1].loyalty != 5 ||
            game.crew[2].loyalty != 5)
            return fail_test(error, error_size,
                             "paid settlement missed recurring runner shares");
        result.payroll_settlements++;
        result.payroll_paid_runners += 2;

        game_init(&game);
        game.credits = 0;
        game.crew[2].runner_state = CHUM_RUNNER_AVAILABLE;
        cipher_quote = game_runner_payroll_quote(&game, 1);
        if (!game_contract_begin_story(&game, 0))
            return fail_test(error, error_size,
                             "reduced-roster payroll setup failed");
        net = settle_completed_story_for_test(
            &game, CHUM_OUTCOME_QUIET);
        gross = game.story_contract.settled_reward;
        if (net != gross - cipher_quote ||
            game.credits != net ||
            game.crew[1].loyalty != 5 ||
            game.crew[2].loyalty != 5 ||
            game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE)
            return fail_test(error, error_size,
                             "payroll charged an unsigned runner");
        result.payroll_settlements++;
        result.payroll_paid_runners++;

        game_init(&game);
        game.credits = 0;
        game.crew[1].fee = 9999;
        game.crew[2].fee = 9999;
        if (!game_contract_begin_story(&game, 0) ||
            settle_completed_story_for_test(
                &game, CHUM_OUTCOME_QUIET) != 0 ||
            game.credits != 0 ||
            game.crew[1].runner_state != CHUM_RUNNER_AVAILABLE ||
            game.crew[2].runner_state != CHUM_RUNNER_AVAILABLE ||
            game.crew[1].loyalty != 4 ||
            game.crew[2].loyalty != 4 ||
            !game_validate(&game, NULL, 0u))
            return fail_test(error, error_size,
                             "unpaid runner contracts did not lapse safely");
        result.payroll_settlements++;
        result.payroll_lapses += 2;

        game.map_mask =
            (UINT32_C(1) << CHUM_DISTRICT_COUNT) - UINT32_C(1);
        if (!game_contract_generate(&game, UINT32_C(0x45434f35)) ||
            game_contract_negotiate(&game, false) ==
                GAME_EVENT_NONE ||
            game_contract_accept(&game) == GAME_EVENT_NONE ||
            game_contract_activate(&game) == GAME_EVENT_NONE ||
            game_contract_record_objective(
                &game, game.generated_contract.objective_mask,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
            game_contract_resolve(
                &game, CHUM_CONTRACT_SUCCESS,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
            game_contract_settle(&game) == GAME_EVENT_NONE ||
            game.credits <= 0)
            return fail_test(error, error_size,
                             "zero-credit solo recovery work did not pay");
        result.bankruptcy_recoveries++;
    }

    {
        int profile;
        for (profile = 0; profile < 3; ++profile) {
            int simulation;
            for (simulation = 0;
                 simulation < CAMPAIGNS_PER_PROFILE; ++simulation) {
                uint32_t random_state =
                    UINT32_C(0x6a09e667) ^
                    (uint32_t)(profile * CAMPAIGNS_PER_PROFILE + simulation);
                int credits = 75;
                bool constrained = false;
                int mission_id;
                for (mission_id = 0; mission_id < CHUM_MISSION_COUNT;
                     ++mission_id) {
                    const chum_ammo *ammo = game_content_ammo(
                        (int)(economy_random(&random_state) %
                              (uint32_t)CHUM_AMMO_COUNT));
                    const chum_vendor *weapons = game_content_vendor(1);
                    int social = profile == 0 ? 14 :
                                 (profile == 1 ? 9 : 5);
                    int bundle_price =
                        (ammo->price * weapons->markup + 99) / 100 -
                        social / 3;
                    int bundle_count =
                        2 + profile +
                        (int)(economy_random(&random_state) %
                              (uint32_t)(2 + profile));
                    int mandatory = mission_id == 0 ? 20 :
                        40 + maximum_int(1, bundle_price) * bundle_count;
                    int recovery = 0;
                    int risk = 25 + profile * 20;
                    int reward = game_content_mission(mission_id)->reward;
                    int payroll =
                        profile == 0 ? 8 :
                        (profile == 1 ? 22 : 33);
                    bool bankrupt_before_reward;
                    if ((int)(economy_random(&random_state) %
                              UINT32_C(100)) < risk)
                        recovery += 45 *
                            (1 + (int)(economy_random(&random_state) %
                                      UINT32_C(2)));
                    if ((int)(economy_random(&random_state) %
                              UINT32_C(100)) < 20 + profile * 15)
                        recovery += 25;
                    if (mandatory > credits) {
                        constrained = true;
                        credits = 0;
                    } else {
                        credits -= mandatory;
                    }
                    if (credits < result.lowest_credits)
                        result.lowest_credits = credits;
                    if ((economy_random(&random_state) &
                         UINT32_C(3)) == 0u)
                        reward += 25;
                    bankrupt_before_reward = credits == 0;
                    credits += reward;
                    if (payroll > credits) {
                        constrained = true;
                        credits = 0;
                    } else {
                        credits -= payroll;
                    }
                    if (bankrupt_before_reward && credits > 0)
                        result.bankruptcy_recoveries++;
                    if (recovery > credits) {
                        constrained = true;
                        credits = 0;
                    } else {
                        credits -= recovery;
                    }
                    if ((int)(economy_random(&random_state) %
                              UINT32_C(100)) < 35) {
                        const chum_equipment *upgrade =
                            game_content_equipment(
                                3 + (int)(economy_random(&random_state) %
                                          UINT32_C(6)));
                        if (upgrade->price > 0 &&
                            credits > upgrade->price + 50)
                            credits -= upgrade->price;
                    }
                    if (mission_id == 4 &&
                        credits > game_content_cyberdeck(1)->price + 100)
                        credits -= game_content_cyberdeck(1)->price;
                    if (mission_id == 8 &&
                        credits > game_content_cyberdeck(2)->price + 100)
                        credits -= game_content_cyberdeck(2)->price;
                }
                result.simulations++;
                if (constrained) result.constrained_campaigns++;
                if (credits < result.lowest_credits)
                    result.lowest_credits = credits;
                if (credits > result.highest_credits)
                    result.highest_credits = credits;
                result.hash = economy_hash_u32(
                    result.hash, (uint32_t)credits);
                result.hash = economy_hash_u32(
                    result.hash,
                    (uint32_t)(constrained ? profile + 1 : 0));
            }
        }
    }
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.simulations);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.constrained_campaigns);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.lowest_credits);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.highest_credits);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.bankruptcy_recoveries);
    result.hash = economy_hash_u32(
        result.hash, (uint32_t)result.anti_profit_cycles);
    if (result.simulations != CAMPAIGNS_PER_PROFILE * 3 ||
        result.constrained_campaigns <= 0 ||
        result.constrained_campaigns >= result.simulations ||
        result.lowest_credits < 0 || result.highest_credits > 2500 ||
        result.income_routes != 2 ||
        result.expense_families != 11 ||
        result.payroll_settlements != 3 ||
        result.payroll_paid_runners != 3 ||
        result.payroll_lapses != 2 ||
        result.upgrade_sinks != 5 ||
        result.anti_profit_cycles != 768 ||
        result.bankruptcy_recoveries <= 1 ||
        result.bankruptcy_recoveries >
            result.simulations * CHUM_MISSION_COUNT + 1)
        return fail_test(error, error_size,
                         "economy soak escaped its campaign bounds");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool store_prepare_vendor_access(
    game_state *game, int vendor_id)
{
    const chum_vendor *vendor = game_content_vendor(vendor_id);
    const chum_contact *contact = NULL;
    int faction_reputation;
    if (!game || !vendor ||
        vendor->faction_id < 0 ||
        vendor->faction_id >= CHUM_FACTION_COUNT)
        return false;
    game_init(game);
    if (vendor->policy == CHUM_VENDOR_TECHNICAL &&
        !apply_starter_archetype(game, CHUM_ARCHETYPE_GHOST_WIRE))
        return false;
    if (vendor->policy == CHUM_VENDOR_MAGICAL &&
        !apply_starter_archetype(game, CHUM_ARCHETYPE_EMBER_SEER))
        return false;
    game->mission_stage = vendor->unlock_stage;
    game->reputation = vendor->minimum_global_reputation;
    faction_reputation =
        maximum_int(0, vendor->minimum_faction_reputation);
    if (vendor->required_contact_id >= 0) {
        contact = game_content_contact(vendor->required_contact_id);
        if (!contact || contact->faction_id != vendor->faction_id)
            return false;
        game->contact_mask |=
            UINT32_C(1) <<
            (unsigned int)vendor->required_contact_id;
        game->contact_reputation[vendor->required_contact_id] =
            maximum_int(0, contact->minimum_reputation);
        faction_reputation = maximum_int(
            faction_reputation, contact->minimum_reputation);
    }
    game->faction_reputation[vendor->faction_id] =
        faction_reputation;
    if (vendor->open_hour != vendor->close_hour)
        game->campaign_hour =
            campaign_hour_from_local(vendor->open_hour);
    game->map_mask |=
        UINT32_C(1) << (unsigned int)vendor->area_id;
    return economy_place_at_contact(game, vendor->area_id);
}

bool game_store_availability_selftest(
    char *error, size_t error_size,
    chum_store_availability_report *report)
{
    static const char *const policy_names[CHUM_VENDOR_COUNT] = {
        "LEGAL/GENERAL",
        "WEAPONS/ARMOR",
        "TECHNICAL/DECK",
        "MAGIC",
        "RESTRICTED/UNDERGROUND"
    };
    chum_store_availability_report result = {0};
    game_state game;
    uint32_t class_mask = 0u;
    int vendor_id;
    int index;

    for (vendor_id = 0; vendor_id < CHUM_VENDOR_COUNT; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        uint32_t class_bit;
        if (!vendor ||
            vendor->policy < CHUM_VENDOR_GENERAL ||
            vendor->policy > CHUM_VENDOR_RESTRICTED ||
            strcmp(
                game_vendor_policy_name(vendor->policy),
                policy_names[vendor_id]) != 0)
            return fail_test(
                error, error_size,
                "store class name or authored policy differs");
        class_bit =
            UINT32_C(1) << (unsigned int)vendor->policy;
        if ((class_mask & class_bit) != 0u)
            return fail_test(
                error, error_size,
                "store policy classes are not unique");
        class_mask |= class_bit;
        result.classes++;
        result.stores++;

        if (!store_prepare_vendor_access(&game, vendor_id) ||
            !vendor_policy_accessible(&game, vendor) ||
            game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id ||
            game_back(&game) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "valid authored store access was rejected");
        result.admissions++;

        if (vendor->open_hour != vendor->close_hour) {
            game.campaign_hour =
                campaign_hour_from_local(vendor->close_hour);
            if (vendor_policy_accessible(&game, vendor))
                return fail_test(
                    error, error_size,
                    "store availability ignored its authored hours");
            result.schedule_rejections++;
        }

        if (!store_prepare_vendor_access(&game, vendor_id))
            return fail_test(
                error, error_size,
                "store district rejection setup failed");
        game.area_id =
            (vendor->area_id + 1) % CHUM_DISTRICT_COUNT;
        if (vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "store availability ignored its district");
        result.district_rejections++;

        if (vendor->unlock_stage > 0) {
            if (!store_prepare_vendor_access(&game, vendor_id))
                return fail_test(
                    error, error_size,
                    "store progression rejection setup failed");
            game.mission_stage = vendor->unlock_stage - 1;
            if (vendor_policy_accessible(&game, vendor))
                return fail_test(
                    error, error_size,
                    "store availability ignored campaign progression");
            result.progression_rejections++;
        }
    }

    for (vendor_id = 2; vendor_id <= 3; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        if (!store_prepare_vendor_access(&game, vendor_id))
            return fail_test(
                error, error_size,
                "qualified-store rejection setup failed");
        for (index = 0; index < CHUM_CREW_COUNT; ++index)
            game.crew[index].hp = 0;
        if (vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "specialist store admitted an unqualified crew");
        result.qualification_rejections++;
    }

    {
        const chum_vendor *restricted = game_content_vendor(4);
        const chum_contact *contact;
        int contact_id;
        int credits;
        int inventory;
        if (!restricted ||
            restricted->policy != CHUM_VENDOR_RESTRICTED ||
            restricted->required_contact_id < 0)
            return fail_test(
                error, error_size,
                "restricted store has no authored trust gate");
        contact_id = restricted->required_contact_id;
        contact = game_content_contact(contact_id);
        if (!contact)
            return fail_test(
                error, error_size,
                "restricted store contact is missing");

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted contact-mask rejection setup failed");
        game.contact_mask &=
            ~(UINT32_C(1) << (unsigned int)contact_id);
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored its required contact");
        result.contact_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted contact-trust rejection setup failed");
        game.contact_reputation[contact_id] =
            contact->minimum_reputation - 1;
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored contact reputation");
        result.contact_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted faction rejection setup failed");
        game.faction_reputation[restricted->faction_id] =
            restricted->minimum_faction_reputation - 1;
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored faction reputation");
        result.faction_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "restricted reputation rejection setup failed");
        game.reputation =
            restricted->minimum_global_reputation - 1;
        if (vendor_policy_accessible(&game, restricted))
            return fail_test(
                error, error_size,
                "restricted store ignored global reputation");
        result.reputation_rejections++;

        if (!store_prepare_vendor_access(&game, 4) ||
            game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR)
            return fail_test(
                error, error_size,
                "transaction availability recheck setup failed");
        game.faction_reputation[restricted->faction_id] =
            restricted->minimum_faction_reputation - 1;
        credits = game.credits;
        inventory = game.crew[0].inventory[1];
        if (game_vendor_buy(
                &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                GAME_EVENT_NONE ||
            game.credits != credits ||
            game.crew[0].inventory[1] != inventory)
            return fail_test(
                error, error_size,
                "store transaction did not recheck availability");
        result.transaction_rechecks++;
    }

    if (class_mask !=
            ((UINT32_C(1) << CHUM_VENDOR_COUNT) - UINT32_C(1)) ||
        result.stores != 5 ||
        result.classes != 5 ||
        result.admissions != 5 ||
        result.district_rejections != 5 ||
        result.progression_rejections != 4 ||
        result.qualification_rejections != 2 ||
        result.contact_rejections != 2 ||
        result.faction_rejections != 1 ||
        result.reputation_rejections != 1 ||
        result.schedule_rejections != 3 ||
        result.transaction_rechecks != 1)
        return fail_test(
            error, error_size,
            "store availability coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_campaign_cadence_selftest(
    char *error, size_t error_size,
    chum_campaign_cadence_report *report)
{
    static const int boundary_hours[8] =
        {4, 5, 7, 8, 17, 18, 20, 21};
    static const chum_campaign_phase boundary_phases[8] = {
        CHUM_CAMPAIGN_NIGHT,
        CHUM_CAMPAIGN_DAWN,
        CHUM_CAMPAIGN_DAWN,
        CHUM_CAMPAIGN_DAY,
        CHUM_CAMPAIGN_DAY,
        CHUM_CAMPAIGN_DUSK,
        CHUM_CAMPAIGN_DUSK,
        CHUM_CAMPAIGN_NIGHT
    };
    static const int phase_hours[CHUM_CAMPAIGN_PHASE_COUNT] =
        {6, 8, 18, 21};
    static const int outbound_fares[CHUM_CAMPAIGN_PHASE_COUNT] =
        {12, 12, 14, 16};
    static const int inbound_fares[CHUM_CAMPAIGN_PHASE_COUNT] =
        {8, 8, 10, 12};
    static const char *const phase_names[CHUM_CAMPAIGN_PHASE_COUNT] = {
        "DAWN", "DAY", "DUSK", "NIGHT"
    };
    chum_campaign_cadence_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    int day_withdrawal_cost;
    int night_withdrawal_cost;
    int index;

    result.phases = CHUM_CAMPAIGN_PHASE_COUNT;
    for (index = 0; index < 8; ++index) {
        game_init(&game);
        game.campaign_hour =
            campaign_hour_from_local(boundary_hours[index]);
        if (game_campaign_local_hour(&game) != boundary_hours[index] ||
            game_campaign_phase_for(&game) != boundary_phases[index] ||
            strcmp(
                game_campaign_phase_name(boundary_phases[index]),
                phase_names[(int)boundary_phases[index]]) != 0)
            return fail_test(
                error, error_size,
                "campaign cadence boundary classification differs");
        result.boundary_checks++;
    }

    for (index = 0; index < CHUM_VENDOR_COUNT; ++index) {
        const chum_vendor *vendor = game_content_vendor(index);
        if (!vendor || !store_prepare_vendor_access(&game, index) ||
            !game_vendor_schedule_open(&game, index) ||
            !vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "campaign cadence rejected an open supplier window");
        result.vendor_open_checks++;
        if (vendor->open_hour == vendor->close_hour) continue;
        game.campaign_hour =
            campaign_hour_from_local(vendor->close_hour);
        if (game_vendor_schedule_open(&game, index) ||
            vendor_policy_accessible(&game, vendor))
            return fail_test(
                error, error_size,
                "campaign cadence admitted a closed supplier window");
        result.vendor_closed_checks++;
    }

    game_init(&game);
    game.campaign_hour = campaign_hour_from_local(8);
    game.credits = 100;
    if (game_campaign_encounter_pressure(&game) != 0 ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        escape_encounter(&game) != GAME_EVENT_CONFIRM)
        return fail_test(
            error, error_size,
            "day encounter-pressure fixture failed");
    day_withdrawal_cost = 100 - game.credits;
    game_init(&game);
    game.campaign_hour = campaign_hour_from_local(21);
    game.credits = 100;
    if (game_campaign_encounter_pressure(&game) != 1 ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        escape_encounter(&game) != GAME_EVENT_CONFIRM)
        return fail_test(
            error, error_size,
            "night encounter-pressure fixture failed");
    night_withdrawal_cost = 100 - game.credits;
    if (night_withdrawal_cost != day_withdrawal_cost + 4)
        return fail_test(
            error, error_size,
            "night cadence did not increase ambient withdrawal pressure");
    result.encounter_comparisons++;

    for (index = 0; index < CHUM_CAMPAIGN_PHASE_COUNT; ++index) {
        game_init(&game);
        game.campaign_hour =
            campaign_hour_from_local(phase_hours[index]);
        if (game_campaign_phase_for(&game) !=
                (chum_campaign_phase)index ||
            game_transit_fare(&game, 1) != outbound_fares[index] ||
            game_transit_fare(&game, -1) != inbound_fares[index])
            return fail_test(
                error, error_size,
                "campaign cadence transit fare profile differs");
        result.transit_fare_checks += 2;
    }

    game_init(&game);
    game.campaign_hour = campaign_hour_from_local(21);
    game.credits = 100;
    game.map_mask |= UINT32_C(1) << 1u;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_service_purchase(
            &game, CHUM_SERVICE_TRANSIT_FORWARD, 0) !=
            GAME_EVENT_REWARD ||
        game.credits != 84 ||
        game.campaign_hour != campaign_hour_from_local(21) + 1 ||
        game.area_id != 1 || game.mode != GAME_MODE_WORLD)
        return fail_test(
            error, error_size,
            "night transit did not apply its cadence fare atomically");
    result.transit_transactions++;

    if (!store_prepare_vendor_access(&game, 4) ||
        game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_VENDOR)
        return fail_test(
            error, error_size,
            "cadence transaction-recheck setup failed");
    {
        const chum_vendor *vendor = game_content_vendor(4);
        int credits = game.credits;
        int inventory = game.crew[0].inventory[1];
        if (!vendor) return false;
        game.campaign_hour =
            campaign_hour_from_local(vendor->close_hour);
        if (game_vendor_buy(
                &game, 0, CHUM_INVENTORY_ITEMS, 1) !=
                GAME_EVENT_NONE ||
            game.credits != credits ||
            game.crew[0].inventory[1] != inventory)
            return fail_test(
                error, error_size,
                "closed supplier transaction was not rejected atomically");
    }
    result.transaction_rechecks++;

    for (index = 0; index < CHUM_CAMPAIGN_PHASE_COUNT; ++index) {
        game_init(&game);
        game.campaign_hour =
            CHUM_CAMPAIGN_DAY_HOURS * 2 +
            campaign_hour_from_local(phase_hours[index]);
        if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            game_campaign_day(&restored) != 3 ||
            game_campaign_local_hour(&restored) != phase_hours[index] ||
            game_campaign_phase_for(&restored) !=
                (chum_campaign_phase)index ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0)
            return fail_test(
                error, error_size,
                "campaign cadence did not round-trip canonically");
        result.canonical_roundtrips++;
    }

    if (result.phases != 4 ||
        result.boundary_checks != 8 ||
        result.vendor_open_checks != 5 ||
        result.vendor_closed_checks != 3 ||
        result.encounter_comparisons != 1 ||
        result.transit_fare_checks != 8 ||
        result.transit_transactions != 1 ||
        result.transaction_rechecks != 1 ||
        result.canonical_roundtrips != 4)
        return fail_test(
            error, error_size,
            "campaign cadence acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_acquisition_route_selftest(
    char *error, size_t error_size,
    chum_acquisition_route_report *report)
{
    static const int route_vendor_ids[3] = {1, 2, 4};
    static const int route_low_prices[3] = {25, 24, 28};
    static const int route_high_prices[3] = {17, 16, 20};
    static const int route_hours[3] = {0, 1, 2};
    static const int route_favors[3] = {0, 0, 1};
    enum { ACQUISITION_ITEM_ID = 2 };
    chum_acquisition_route_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint32_t stocked_routes = 0u;
    int route;
    int vendor_id;

    {
        const chum_item *target =
            game_content_item(ACQUISITION_ITEM_ID);
        if (!target || strcmp(target->id, "ap-ammo") != 0 ||
            target->price != 22)
            return fail_test(
                error, error_size,
                "acquisition target identity or base price differs");
    }
    for (vendor_id = 0; vendor_id < CHUM_VENDOR_COUNT; ++vendor_id) {
        const chum_vendor *vendor = game_content_vendor(vendor_id);
        if (!vendor) {
            return fail_test(
                error, error_size,
                "acquisition route vendor is missing");
        }
        if (vendor_stocked(
                vendor, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID))
            stocked_routes |=
                UINT32_C(1) << (unsigned int)vendor_id;
    }
    if (stocked_routes !=
            ((UINT32_C(1) << 1u) |
             (UINT32_C(1) << 2u) |
             (UINT32_C(1) << 4u)))
        return fail_test(
            error, error_size,
            "AP ammunition must retain exactly three supplier routes");

    for (route = 0; route < 3; ++route) {
        const chum_vendor *vendor;
        int credits_before;
        int faction_before;
        int inventory_before;
        int low_quote;
        int high_quote;
        int hour_before;
        game_event purchase_event;
        char validation_error[96];
        bool valid_state;

        vendor_id = route_vendor_ids[route];
        vendor = game_content_vendor(vendor_id);
        if (!vendor ||
            vendor->fulfillment_hours != route_hours[route] ||
            vendor->faction_favor_cost != route_favors[route] ||
            !store_prepare_vendor_access(&game, vendor_id))
            return fail_test(
                error, error_size,
                "authored acquisition cost profile differs");
        game.credits = 1000;
        game.campaign_hour = 10;
        game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 1;
        game.crew[0].skills[CHUM_SKILL_SOCIAL] = 0;
        low_quote = game_vendor_quote(
            &game, vendor_id, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false);
        game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 8;
        game.crew[0].skills[CHUM_SKILL_SOCIAL] = 8;
        high_quote = game_vendor_quote(
            &game, vendor_id, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false);
        if (low_quote != route_low_prices[route] ||
            high_quote != route_high_prices[route] ||
            high_quote >= low_quote ||
            low_quote - high_quote != 8)
            return fail_test(
                error, error_size,
                "social acquisition quote differs");
        result.social_discounts++;
        result.price_points++;

        game.crew[0].attributes[CHUM_ATTRIBUTE_PRESENCE] = 1;
        game.crew[0].skills[CHUM_SKILL_SOCIAL] = 0;
        if (game_open_vendor(&game) == GAME_EVENT_NONE ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id)
            return fail_test(
                error, error_size,
                "valid acquisition route did not open");
        credits_before = low_quote - 1;
        game.credits = credits_before;
        hour_before = game.campaign_hour;
        faction_before =
            game.faction_reputation[vendor->faction_id];
        inventory_before =
            game.crew[0].inventory[ACQUISITION_ITEM_ID];
        if (game_vendor_buy(
                &game, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID) != GAME_EVENT_CONFIRM ||
            game.credits != credits_before ||
            game.campaign_hour != hour_before ||
            game.faction_reputation[vendor->faction_id] !=
                faction_before ||
            game.crew[0].inventory[ACQUISITION_ITEM_ID] !=
                inventory_before ||
            game.mode != GAME_MODE_VENDOR ||
            game.vendor_id != vendor_id)
            return fail_test(
                error, error_size,
                "rejected acquisition route spent resources");
        result.atomic_rejections++;

        game.credits = 1000;
        credits_before = game.credits;
        hour_before = game.campaign_hour;
        faction_before =
            game.faction_reputation[vendor->faction_id];
        inventory_before =
            game.crew[0].inventory[ACQUISITION_ITEM_ID];
        purchase_event = game_vendor_buy(
            &game, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID);
        valid_state = game_validate(
            &game, validation_error, sizeof validation_error);
        if (purchase_event != GAME_EVENT_REWARD ||
            game.credits != credits_before - low_quote ||
            game.campaign_hour !=
                hour_before + vendor->fulfillment_hours ||
            game.faction_reputation[vendor->faction_id] !=
                faction_before - vendor->faction_favor_cost ||
            game.crew[0].inventory[ACQUISITION_ITEM_ID] !=
                inventory_before + 1 ||
            !valid_state) {
            if (error && error_size > 0u) {
                (void)snprintf(
                    error, error_size,
                    "acquisition route %d not atomic event=%d "
                    "credits=%d/%d hour=%d/%d faction=%d/%d "
                    "inventory=%d/%d valid=%d %.36s",
                    route, (int)purchase_event,
                    game.credits, credits_before - low_quote,
                    game.campaign_hour,
                    hour_before + vendor->fulfillment_hours,
                    game.faction_reputation[vendor->faction_id],
                    faction_before - vendor->faction_favor_cost,
                    game.crew[0].inventory[ACQUISITION_ITEM_ID],
                    inventory_before + 1,
                    valid_state ? 1 : 0, validation_error);
            }
            return false;
        }
        if (vendor->faction_favor_cost > 0) {
            if (game.mode != GAME_MODE_WORLD ||
                game.vendor_id != -1)
                return fail_test(
                    error, error_size,
                    "spent underground favor did not close access");
            result.route_closures++;
        } else if (game.mode != GAME_MODE_VENDOR ||
                   game.vendor_id != vendor_id) {
            return fail_test(
                error, error_size,
                "safe acquisition route closed unexpectedly");
        }
        if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
            !game_save_decode(&restored, first, sizeof first) ||
            game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
            memcmp(first, second, sizeof first) != 0)
            return fail_test(
                error, error_size,
                "acquisition route did not round-trip canonically");
        result.routes++;
        result.purchases++;
        result.fulfillment_hours += vendor->fulfillment_hours;
        result.faction_favors += vendor->faction_favor_cost;
        result.roundtrips++;
    }

    if (!store_prepare_vendor_access(&game, 1))
        return fail_test(
            error, error_size,
            "district acquisition rejection setup failed");
    game.area_id = 2;
    if (game_vendor_quote(
            &game, 1, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false) != 0)
        return fail_test(
            error, error_size,
            "acquisition route ignored its district");
    result.availability_rejections++;

    if (!store_prepare_vendor_access(&game, 1))
        return fail_test(
            error, error_size,
            "progression acquisition rejection setup failed");
    game.mission_stage = 0;
    if (game_vendor_quote(
            &game, 1, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false) != 0)
        return fail_test(
            error, error_size,
            "acquisition route ignored progression");
    result.availability_rejections++;

    if (!store_prepare_vendor_access(&game, 2))
        return fail_test(
            error, error_size,
            "qualification acquisition rejection setup failed");
    for (route = 0; route < CHUM_CREW_COUNT; ++route)
        game.crew[route].hp = 0;
    if (game_vendor_quote(
            &game, 2, 0, CHUM_INVENTORY_ITEMS,
            ACQUISITION_ITEM_ID, false) != 0)
        return fail_test(
            error, error_size,
            "acquisition route ignored specialist qualification");
    result.availability_rejections++;

    {
        const chum_vendor *restricted = game_content_vendor(4);
        if (!restricted || restricted->required_contact_id < 0)
            return fail_test(
                error, error_size,
                "restricted acquisition route has no contact");
        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "contact acquisition rejection setup failed");
        game.contact_mask &=
            ~(UINT32_C(1) <<
              (unsigned int)restricted->required_contact_id);
        if (game_vendor_quote(
                &game, 4, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID, false) != 0)
            return fail_test(
                error, error_size,
                "acquisition route ignored contact access");
        result.availability_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "faction acquisition rejection setup failed");
        game.faction_reputation[restricted->faction_id] =
            restricted->minimum_faction_reputation - 1;
        if (game_vendor_quote(
                &game, 4, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID, false) != 0)
            return fail_test(
                error, error_size,
                "acquisition route ignored faction reputation");
        result.availability_rejections++;

        if (!store_prepare_vendor_access(&game, 4))
            return fail_test(
                error, error_size,
                "global acquisition rejection setup failed");
        game.reputation =
            restricted->minimum_global_reputation - 1;
        if (game_vendor_quote(
                &game, 4, 0, CHUM_INVENTORY_ITEMS,
                ACQUISITION_ITEM_ID, false) != 0)
            return fail_test(
                error, error_size,
                "acquisition route ignored global reputation");
        result.availability_rejections++;
    }

    if (result.routes != 3 ||
        result.purchases != 3 ||
        result.price_points != 3 ||
        result.social_discounts != 3 ||
        result.availability_rejections != 6 ||
        result.atomic_rejections != 3 ||
        result.fulfillment_hours != 3 ||
        result.faction_favors != 1 ||
        result.route_closures != 1 ||
        result.roundtrips != 3)
        return fail_test(
            error, error_size,
            "acquisition route coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_inventory_ownership_selftest(
    char *error, size_t error_size,
    chum_inventory_ownership_report *report)
{
    chum_inventory_ownership_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    int owner;

    game_init(&game);
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        const chum_crew_member *member = &game.crew[owner];
        const chum_equipment *weapon =
            game_content_equipment(member->weapon_id);
        const chum_equipment *armor =
            game_content_equipment(member->armor_id);
        const chum_equipment *cyberware =
            game_content_equipment(member->cyberware_id);
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        if (!weapon || weapon->slot != CHUM_SLOT_WEAPON ||
            !armor || armor->slot != CHUM_SLOT_ARMOR ||
            !cyberware || cyberware->slot != CHUM_SLOT_CYBERWARE ||
            !deck ||
            (member->owned_equipment_mask &
             equipment_bit(member->weapon_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->armor_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->cyberware_id)) == 0u ||
            (member->installed_cyberware_mask &
             ~member->owned_equipment_mask) != 0u ||
            member->program_library_mask == 0u ||
            member->active_program_mask == 0u ||
            (member->active_program_mask &
             ~member->program_library_mask) != 0u ||
            game_program_memory_used(member) > deck->memory ||
            game_inventory_load(&game, owner) >
                game_inventory_capacity(&game, owner))
            return fail_test(
                error, error_size,
                "runner ownership family is incomplete or invalid");
        result.runners++;
    }
    result.ownership_families = 7;

    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        int capacity;
        int destination_before;
        int room;
        int source_before;
        game_init(&game);
        if (game_open_inventory(&game) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "capacity replay could not open inventory");
        capacity = game_inventory_capacity(&game, owner);
        room = capacity -
               game_inventory_load(&game, owner);
        if (room < 1)
            return fail_test(
                error, error_size,
                "starter inventory leaves no capacity boundary");
        game.inventory[0] = room + 1;
        if (game_inventory_transfer(
                &game, -1, owner, CHUM_INVENTORY_ITEMS,
                0, room) == GAME_EVENT_NONE ||
            game_inventory_load(&game, owner) != capacity)
            return fail_test(
                error, error_size,
                "exact personal capacity transfer failed");
        source_before = game.inventory[0];
        destination_before = game.crew[owner].inventory[0];
        if (game_inventory_transfer(
                &game, -1, owner, CHUM_INVENTORY_ITEMS,
                0, 1) != GAME_EVENT_CONFIRM ||
            game.inventory[0] != source_before ||
            game.crew[owner].inventory[0] != destination_before ||
            game_inventory_load(&game, owner) != capacity)
            return fail_test(
                error, error_size,
                "full personal capacity did not reject atomically");
        result.capacity_rejections++;
    }

    game_init(&game);
    {
        const int expanded_armor_id = 3;
        const int lower_capacity_armor_id = game.crew[0].armor_id;
        int room;

        game.crew[0].owned_equipment_mask |=
            equipment_bit(expanded_armor_id);
        if (lower_capacity_armor_id == expanded_armor_id ||
            !game_equip(
                &game, 0, CHUM_SLOT_ARMOR, expanded_armor_id))
            return fail_test(
                error, error_size,
                "expanded-capacity armor fixture failed");
        room = game_inventory_capacity(&game, 0) -
               game_inventory_load(&game, 0);
        if (room < 1)
            return fail_test(
                error, error_size,
                "expanded-capacity armor left no boundary");
        game.crew[0].inventory[0] += room;
        if (game_equip(
                &game, 0, CHUM_SLOT_ARMOR,
                lower_capacity_armor_id) ||
            game.crew[0].armor_id != expanded_armor_id ||
            game_inventory_load(&game, 0) !=
                game_inventory_capacity(&game, 0) ||
            !game_validate(&game, error, error_size))
            return fail_test(
                error, error_size,
                "lower-capacity armor did not reject atomically");
        result.equip_checks++;
    }

    game_init(&game);
    game.inventory[1] = 1;
    game.stash_ammo[1]++;
    game.stash_equipment_mask |= equipment_bit(1);
    if (game_open_inventory(&game) == GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_ITEMS,
            1, 1) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "consumable ownership transfer failed");
    result.transfer_checks++;
    if (game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_AMMO,
            1, 1) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "single-round ammunition distribution failed");
    result.transfer_checks++;
    if (game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_AMMO, 1,
            game_content_ammo(1)->bundle) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "authored ammunition bundle distribution failed");
    result.transfer_checks++;
    if (game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_EQUIPMENT,
            1, 1) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "unequipped weapon ownership transfer failed");
    result.transfer_checks++;

    if (!game_equip(&game, 0, CHUM_SLOT_WEAPON, 1) ||
        game.crew[0].weapon_id != 1)
        return fail_test(
            error, error_size,
            "owned weapon could not be equipped");
    result.equip_checks++;
    {
        uint64_t source_before =
            game.crew[0].owned_equipment_mask;
        uint64_t destination_before =
            game.crew[2].owned_equipment_mask;
        if (game_inventory_transfer(
                &game, 0, 2, CHUM_INVENTORY_EQUIPMENT,
                1, 1) != GAME_EVENT_CONFIRM ||
            game.crew[0].owned_equipment_mask != source_before ||
            game.crew[2].owned_equipment_mask != destination_before)
            return fail_test(
                error, error_size,
                "equipped weapon transfer was not rejected atomically");
    }
    if (!game_equip(
            &game, 0, CHUM_SLOT_ARMOR,
            game.crew[0].armor_id))
        return fail_test(
            error, error_size,
            "owned armor could not be equipped");
    result.equip_checks++;

    if (game_back(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "ownership replay could not leave inventory");
    game.credits = 1000;
    game.crew[2].owned_equipment_mask |= equipment_bit(11);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_cyberware_install(
            &game, 2, 11) != GAME_EVENT_REWARD ||
        (game.crew[2].installed_cyberware_mask &
         equipment_bit(11)) == 0u)
        return fail_test(
            error, error_size,
            "owned cyberware could not be installed");
    result.equip_checks++;

    if (!game_content_cyberdeck(game.crew[0].deck_id) ||
        game.crew[0].deck_condition !=
            game_content_cyberdeck(
                game.crew[0].deck_id)->max_condition)
        return fail_test(
            error, error_size,
            "equipped cyberdeck ownership is invalid");
    result.equip_checks++;

    if (game_program_toggle(
            &game, 0, CHUM_PROGRAM_AEGIS) == GAME_EVENT_NONE ||
        game_program_toggle(
            &game, 0, CHUM_PROGRAM_PROBE) == GAME_EVENT_NONE ||
        game_program_toggle(
            &game, 0, CHUM_PROGRAM_SPIKE) != GAME_EVENT_REWARD ||
        (game.crew[0].program_library_mask &
         program_bit(CHUM_PROGRAM_SPIKE)) == 0u ||
        (game.crew[0].active_program_mask &
         program_bit(CHUM_PROGRAM_SPIKE)) == 0u)
        return fail_test(
            error, error_size,
            "licensed program could not join the active deck loadout");
    result.equip_checks++;

    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "inventory ownership did not round-trip canonically");
    result.roundtrips++;

    if (result.runners != CHUM_CREW_COUNT ||
        result.ownership_families != 7 ||
        result.capacity_rejections != CHUM_CREW_COUNT ||
        result.transfer_checks != 4 ||
        result.equip_checks != 6 ||
        result.roundtrips != 1)
        return fail_test(
            error, error_size,
            "inventory ownership acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

bool game_runner_loadout_selftest(
    char *error, size_t error_size,
    chum_runner_loadout_report *report)
{
    chum_runner_loadout_report result = {0};
    game_state game;
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    int owner;

    game_init(&game);
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        const chum_crew_member *member = &game.crew[owner];
        const chum_cyberdeck *deck =
            game_content_cyberdeck(member->deck_id);
        if (!deck ||
            (member->owned_equipment_mask &
             equipment_bit(member->weapon_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->armor_id)) == 0u ||
            (member->owned_equipment_mask &
             equipment_bit(member->cyberware_id)) == 0u ||
            member->active_program_mask == 0u ||
            (member->active_program_mask &
             ~member->program_library_mask) != 0u ||
            game_program_memory_used(member) > deck->memory ||
            (member->known_spell_mask == 0u &&
             member->active_spell != -1) ||
            (member->active_spell >= 0 &&
             (member->known_spell_mask &
              spell_bit(member->active_spell)) == 0u))
            return fail_test(
                error, error_size,
                "runner loadout ownership is incomplete or inconsistent");
        result.runners++;
    }
    result.ownership_families = 8;

    game_init(&game);
    game.inventory[1] = 1;
    game.stash_ammo[1] = 1;
    game.stash_equipment_mask |= equipment_bit(0);
    if (game_open_inventory(&game) == GAME_EVENT_NONE ||
        game_inventory_transfer(
            &game, -1, 0, CHUM_INVENTORY_ITEMS, 1, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner loadout consumable transfer failed");
    result.transfer_paths++;
    if (game_inventory_transfer(
            &game, -1, 1, CHUM_INVENTORY_AMMO, 1, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner loadout ammunition transfer failed");
    result.transfer_paths++;
    if (game_inventory_transfer(
            &game, -1, 2, CHUM_INVENTORY_EQUIPMENT, 0, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner loadout stash equipment transfer failed");
    result.transfer_paths++;
    if (game_inventory_transfer(
            &game, 2, 1, CHUM_INVENTORY_EQUIPMENT, 0, 1) ==
            GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "runner-to-runner equipment trade failed");
    result.transfer_paths++;
    if (!game_equip(&game, 1, CHUM_SLOT_WEAPON, 0) ||
        game.crew[1].weapon_id != 0 ||
        game.crew[0].weapon_id != 0 ||
        (game.crew[0].owned_equipment_mask &
         equipment_bit(0)) == 0u)
        return fail_test(
            error, error_size,
            "traded weapon did not remain with its selected owner");
    result.loadout_paths++;
    {
        uint64_t source = game.crew[1].owned_equipment_mask;
        uint64_t destination = game.crew[2].owned_equipment_mask;
        if (game_inventory_transfer(
                &game, 1, 2, CHUM_INVENTORY_EQUIPMENT, 0, 1) !=
                GAME_EVENT_CONFIRM ||
            game.crew[1].owned_equipment_mask != source ||
            game.crew[2].owned_equipment_mask != destination)
            return fail_test(
                error, error_size,
                "equipped runner loadout transferred between owners");
    }
    result.ownership_rejections++;
    if (game_equip(&game, 1, CHUM_SLOT_ARMOR, 4))
        return fail_test(
            error, error_size,
            "runner equipped armor they do not own");
    result.ownership_rejections++;

    game_init(&game);
    game.credits = 1000;
    game.crew[0].skills[CHUM_SKILL_MAGIC] = 5;
    if (game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "spell ownership fixture could not open services");
    {
        uint32_t cipher_spells = game.crew[1].known_spell_mask;
        uint32_t patch_spells = game.crew[2].known_spell_mask;
        if (game_spell_learn(&game, 0, 1) != GAME_EVENT_REWARD ||
            (game.crew[0].known_spell_mask & spell_bit(1)) == 0u ||
            game.crew[0].active_spell != 1 ||
            game.crew[1].known_spell_mask != cipher_spells ||
            game.crew[2].known_spell_mask != patch_spells)
            return fail_test(
                error, error_size,
                "learned spell crossed runner ownership");
        result.loadout_paths++;
        if (game_spell_learn(&game, 0, 2) != GAME_EVENT_REWARD ||
            (game.crew[0].known_spell_mask & spell_bit(2)) == 0u ||
            game.crew[0].active_spell != 2 ||
            game.crew[1].known_spell_mask != cipher_spells ||
            game.crew[2].known_spell_mask != patch_spells)
            return fail_test(
                error, error_size,
                "second learned spell crossed runner ownership");
        result.loadout_paths++;
    }
    if (game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD)
        return fail_test(
            error, error_size,
            "spell ownership fixture could not leave services");
    game.active_crew = 0;
    if (game_quick_action(
            &game, CHUM_QUICK_SPELL_CYCLE) != GAME_EVENT_CONFIRM ||
        game.crew[0].active_spell != 1)
        return fail_test(
            error, error_size,
            "spell-cycle quick action ignored runner ownership");
    result.quick_actions++;
    result.loadout_paths++;
    game.active_crew = 1;
    {
        uint32_t known = game.crew[1].known_spell_mask;
        int active = game.crew[1].active_spell;
        if (game_quick_action(
                &game, CHUM_QUICK_SPELL_CYCLE) !=
                GAME_EVENT_CONFIRM ||
            game.crew[1].known_spell_mask != known ||
            game.crew[1].active_spell != active)
            return fail_test(
                error, error_size,
                "runner selected a quick spell they do not own");
    }
    result.ownership_rejections++;
    game.active_crew = 0;
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return fail_test(
            error, error_size,
            "spell quick-action encounter did not start");
    game.active_crew = 0;
    game.crew[0].active_spell = 1;
    {
        int action_points = game.action_points;
        if (game_quick_action(
                &game, CHUM_QUICK_SPELL_CAST) == GAME_EVENT_NONE ||
            game.action_points != action_points - 2 ||
            game.crew[0].sustained_spell != 1)
            return fail_test(
                error, error_size,
                "spell-cast quick action did not use the selected loadout");
    }
    result.quick_actions++;
    if (game_quick_action(
            &game, CHUM_QUICK_SPELL_RELEASE) != GAME_EVENT_CONFIRM ||
        game.crew[0].sustained_spell != -1 ||
        game.crew[0].magic_barrier != 0)
        return fail_test(
            error, error_size,
            "spell-release quick action left a sustained loadout active");
    result.quick_actions++;

    game_init(&game);
    game.credits = 1000;
    if (game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "program ownership fixture could not open services");
    {
        uint32_t cipher_programs = game.crew[1].program_library_mask;
        uint32_t patch_programs = game.crew[2].program_library_mask;
        if (game_program_toggle(
                &game, 0, CHUM_PROGRAM_AEGIS) != GAME_EVENT_CONFIRM ||
            (game.crew[0].active_program_mask &
             program_bit(CHUM_PROGRAM_AEGIS)) != 0u)
            return fail_test(
                error, error_size,
                "owned program did not unload from the runner deck");
        result.loadout_paths++;
        if (game_program_toggle(
                &game, 0, CHUM_PROGRAM_PROBE) != GAME_EVENT_CONFIRM ||
            (game.crew[0].active_program_mask &
             program_bit(CHUM_PROGRAM_PROBE)) != 0u)
            return fail_test(
                error, error_size,
                "second owned program did not unload from the runner deck");
        result.loadout_paths++;
        if (game_program_toggle(
                &game, 0, CHUM_PROGRAM_SPIKE) != GAME_EVENT_REWARD ||
            (game.crew[0].program_library_mask &
             program_bit(CHUM_PROGRAM_SPIKE)) == 0u ||
            (game.crew[0].active_program_mask &
             program_bit(CHUM_PROGRAM_SPIKE)) == 0u ||
            game.crew[1].program_library_mask != cipher_programs ||
            game.crew[2].program_library_mask != patch_programs)
            return fail_test(
                error, error_size,
                "program license crossed runner ownership");
        result.loadout_paths++;
    }

    game_init(&game);
    game.active_crew = 0;
    game.crew[0].owned_equipment_mask |=
        equipment_bit(1) | equipment_bit(3);
    if (game_quick_action(
            &game, CHUM_QUICK_WEAPON_CYCLE) != GAME_EVENT_CONFIRM ||
        game.crew[0].weapon_id != 1)
        return fail_test(
            error, error_size,
            "weapon-cycle quick action ignored owned equipment");
    result.quick_actions++;
    result.loadout_paths++;
    if (game_quick_action(
            &game, CHUM_QUICK_ARMOR_CYCLE) != GAME_EVENT_CONFIRM ||
        game.crew[0].armor_id != 3)
        return fail_test(
            error, error_size,
            "armor-cycle quick action ignored owned equipment");
    result.quick_actions++;
    result.loadout_paths++;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.matrix_operator != 1)
        return fail_test(
            error, error_size,
            "program quick-action Matrix fixture did not start");
    game.crew[1].active_program_mask &=
        ~program_bit(CHUM_PROGRAM_SLEAZE);
    {
        int action_points = game.matrix_ap;
        uint32_t library = game.crew[1].program_library_mask;
        if (game_quick_action(
                &game, CHUM_QUICK_PROGRAM_SLEAZE) !=
                GAME_EVENT_CONFIRM ||
            game.matrix_ap != action_points ||
            game.crew[1].program_library_mask != library)
            return fail_test(
                error, error_size,
                "inactive program quick action bypassed runner loadout");
    }
    result.ownership_rejections++;
    game.crew[1].active_program_mask |=
        program_bit(CHUM_PROGRAM_SLEAZE);
    game.trace = 20;
    if (game_quick_action(
            &game, CHUM_QUICK_PROGRAM_SPOOF) == GAME_EVENT_NONE ||
        game.matrix_program != CHUM_PROGRAM_SPOOF ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPOOF] <= 0)
        return fail_test(
            error, error_size,
            "Spoof quick action did not execute the operator loadout");
    result.quick_actions++;
    if (game_quick_action(
            &game, CHUM_QUICK_PROGRAM_SLEAZE) == GAME_EVENT_NONE ||
        game.matrix_program != CHUM_PROGRAM_SLEAZE ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SLEAZE] <= 0)
        return fail_test(
            error, error_size,
            "Sleaze quick action did not execute the operator loadout");
    result.quick_actions++;
    game.matrix_ice_id = CHUM_ICE_BLACK;
    game.matrix_ice_hp = 100;
    if (game_quick_action(
            &game, CHUM_QUICK_PROGRAM_SPIKE) == GAME_EVENT_NONE ||
        game.matrix_program != CHUM_PROGRAM_SPIKE ||
        game.matrix_ice_hp >= 100 ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPIKE] <= 0)
        return fail_test(
            error, error_size,
            "Spike quick action did not execute the operator loadout");
    result.quick_actions++;

    game_init(&game);
    game.crew[0].inventory[1] = 3;
    game.crew[0].ammo[1] = 5;
    game.crew[0].owned_equipment_mask |= equipment_bit(1);
    game.crew[0].known_spell_mask = spell_bit(1) | spell_bit(2);
    game.crew[0].active_spell = 2;
    game.crew[0].program_library_mask |= program_bit(CHUM_PROGRAM_SPIKE);
    game.crew[0].active_program_mask =
        program_bit(CHUM_PROGRAM_SPOOF) |
        program_bit(CHUM_PROGRAM_SPIKE);
    game.crew[1].known_spell_mask = spell_bit(3);
    game.crew[1].active_spell = 3;
    game.crew[1].active_program_mask =
        program_bit(CHUM_PROGRAM_SLEAZE) |
        program_bit(CHUM_PROGRAM_AEGIS);
    game.crew[2].known_spell_mask = spell_bit(0) | spell_bit(4);
    game.crew[2].active_spell = 4;
    if (!game_validate(&game, error, error_size) ||
        game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "runner loadouts did not round-trip canonically");
    for (owner = 0; owner < CHUM_CREW_COUNT; ++owner) {
        const chum_crew_member *expected = &game.crew[owner];
        const chum_crew_member *actual = &restored.crew[owner];
        if (memcmp(
                expected->inventory, actual->inventory,
                sizeof expected->inventory) != 0 ||
            memcmp(
                expected->ammo, actual->ammo,
                sizeof expected->ammo) != 0 ||
            memcmp(
                expected->weapon_ammo, actual->weapon_ammo,
                sizeof expected->weapon_ammo) != 0 ||
            expected->owned_equipment_mask !=
                actual->owned_equipment_mask ||
            expected->weapon_id != actual->weapon_id ||
            expected->armor_id != actual->armor_id ||
            expected->cyberware_id != actual->cyberware_id ||
            expected->deck_id != actual->deck_id ||
            expected->known_spell_mask != actual->known_spell_mask ||
            expected->active_spell != actual->active_spell ||
            expected->program_library_mask !=
                actual->program_library_mask ||
            expected->active_program_mask !=
                actual->active_program_mask)
            return fail_test(
                error, error_size,
                "save reassigned a runner-owned loadout");
    }
    result.roundtrips++;

    if (result.runners != CHUM_CREW_COUNT ||
        result.ownership_families != 8 ||
        result.transfer_paths != 4 ||
        result.loadout_paths != 9 ||
        result.quick_actions != 8 ||
        result.ownership_rejections != 4 ||
        result.roundtrips != 1)
        return fail_test(
            error, error_size,
            "runner loadout acceptance coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}
