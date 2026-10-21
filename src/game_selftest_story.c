/*
 * Dialogue, safehouse callback, and failure-recovery selftests.
 */

#include "game_internal.h"

bool prepare_dialogue_test_fixture(
    game_state *game, int dialogue_id, bool high_social,
    bool has_callback, bool has_escrow)
{
    const chum_area *area;
    const chum_dialogue *dialogue;
    if (!game) return false;
    game_init(game);
    dialogue = game_content_dialogue(dialogue_id);
    if (!dialogue) return false;
    game->mission_stage = dialogue_id;
    game->area_id = dialogue->area_id;
    area = game_content_area(game->area_id);
    if (!area) return false;
    game->player_x = area->entry_x;
    game->player_y = area->entry_y;
    game->map_mask =
        UINT32_C(1) |
        (UINT32_C(1) << (unsigned int)game->area_id);
    game->mode = GAME_MODE_DIALOGUE;
    game->dialogue_id = dialogue_id;
    game->dialogue_cursor = 0;
    game->crew[game->active_crew].skills[CHUM_SKILL_SOCIAL] =
        high_social ?
        minimum_int(
            CHUM_SKILL_MAX,
            game->crew[game->active_crew].
                attributes[CHUM_ATTRIBUTE_PRESENCE] + 1) : 0;
    if (has_escrow)
        game->key_item_mask |=
            UINT32_C(1) << 5u;
    if (has_callback) {
        int prior_dialogue = dialogue_id - 1;
        game->dialogue_flags |=
            UINT32_C(1) << (unsigned int)prior_dialogue;
        record_dialogue_choice(game, prior_dialogue, 0);
    }
    return game_validate(game, NULL, 0u);
}

static bool prepare_safehouse_callback_fixture(
    game_state *game, int area_id)
{
    const chum_interlude *interlude =
        game_content_interlude(CHUM_LOW_TIDE_INTERLUDE);
    const chum_area_action *action = area_action_by_id(
        area_id,
        area_id == 0 ?
        "null-market-safehouse" : "mara-back-room-safehouse");
    if (!game || !interlude || !action ||
        action->effect != CHUM_AREA_EFFECT_SAFEHOUSE)
        return false;
    game_init(game);
    game->area_id = area_id;
    game->map_mask |= UINT32_C(1) << (unsigned int)area_id;
    game->player_x = action->x;
    game->player_y = action->y;
    game->mission_stage = interlude->trigger_after_mission + 1;
    game->cinematic_seen_mask |=
        cinematic_bit(interlude->next_cinematic);
    return safehouse_access(game) && game_validate(game, NULL, 0u);
}

static bool safehouse_callback_selftest(char *error, size_t error_size)
{
    static const char *const runner_ids[CHUM_RECRUITABLE_RUNNER_COUNT] = {
        "rook-recruit", "cipher-recruit", "patch-recruit",
        "moth-recruit", "latch-recruit", "tern-recruit",
        "kilo-recruit", "canto-recruit", "oriel-recruit",
        "knell-recruit"
    };
    static const char *const callbacks[CHUM_RECRUITABLE_RUNNER_COUNT] = {
        "No one becomes a line item while Rook still has a vote.",
        "The machine predicts obedience; Cipher intends to give it noise.",
        "Patch can fix a gate, not a city that agrees to forget its people.",
        "LOW TIDE cannot erase a name that Moth carries into the Wake.",
        "Every perfect cage still has a hinge; Latch only needs one.",
        "Tern has seen efficient triage; this is murder wearing a clinic badge.",
        "Kilo knows demolition charges; LOW TIDE is one with a committee.",
        "Canto can imitate authority, but not consent from the disappeared.",
        "A ward protects life; LOW TIDE protects a ledger from the living.",
        "Knell offers surrender to people; LOW TIDE offers silence to statistics."
    };
    const chum_interlude *interlude =
        game_content_interlude(CHUM_LOW_TIDE_INTERLUDE);
    const chum_area_action *null_market =
        area_action_by_id(0, "null-market-safehouse");
    const chum_area_action *mara =
        area_action_by_id(CHUM_PUBLIC_INTERIOR_AREA,
                          "mara-back-room-safehouse");
    const chum_area_action *generic_service =
        area_action_by_id(27, "voss-liaison-office-service");
    game_state game;
    game_state restored;
    game_state snapshot;
    game_state invalid;
    game_state dialogue;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    uint32_t callback_history;
    int original_option;
    int original_service;
    int runner_id;

    if (!interlude || strcmp(interlude->id, "low-tide-reveal") != 0 ||
        interlude->trigger_after_mission != 2 ||
        interlude->next_cinematic != 9 || interlude->page_count != 6u ||
        !null_market || !mara || !generic_service ||
        null_market->effect != CHUM_AREA_EFFECT_SAFEHOUSE ||
        mara->effect != CHUM_AREA_EFFECT_SAFEHOUSE)
        return fail_test(
            error, error_size,
            "LOW TIDE safehouse callback trigger content drifted");
    for (runner_id = 0;
         runner_id < CHUM_RECRUITABLE_RUNNER_COUNT; ++runner_id) {
        const chum_recruitable_runner *runner =
            game_content_recruitable_runner(runner_id);
        if (!runner || strcmp(runner->id, runner_ids[runner_id]) != 0 ||
            !runner->low_tide_callback ||
            strcmp(runner->low_tide_callback, callbacks[runner_id]) != 0)
            return fail_test(
                error, error_size,
                "authored LOW TIDE runner callback content drifted");
    }

    game_init(&game);
    game.mission_stage = interlude->trigger_after_mission + 1;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&game) >= 0 ||
        (game.dialogue_flags &
         CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK) != 0u ||
        game_back(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "mission stage exposed LOW TIDE callbacks before the reveal");

    game_init(&game);
    game.area_id = 27;
    game.map_mask |= UINT32_C(1) << 27u;
    game.player_x = generic_service->x;
    game.player_y = generic_service->y;
    game.mission_stage = interlude->trigger_after_mission + 1;
    game.cinematic_seen_mask |= cinematic_bit(interlude->next_cinematic);
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&game) >= 0)
        return fail_test(
            error, error_size,
            "generic service counter exposed a safehouse-only callback");

    if (!prepare_safehouse_callback_fixture(
            &game, CHUM_PUBLIC_INTERIOR_AREA) ||
        game_open_services(&game) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&game) != 0 ||
        game_safehouse_callback_seen(&game, 0) ||
        !game_validate(&game, error, error_size))
        return fail_test(
            error, error_size,
            "Mara's safehouse did not queue Rook's first response");
    if (game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_safehouse_callback_pending_runner(&restored) != 0 ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "pending safehouse response did not round-trip canonically");

    restored.economy_owner = 1;
    snapshot = restored;
    original_option = restored.service_option;
    original_service = restored.service_cursor;
    if (game_back(&restored) != GAME_EVENT_CONFIRM ||
        restored.mode != GAME_MODE_SERVICES ||
        game_safehouse_callback_pending_runner(&restored) >= 0 ||
        !game_safehouse_callback_seen(&restored, 0) ||
        restored.service_option != original_option ||
        restored.service_cursor != original_service ||
        restored.credits != snapshot.credits ||
        restored.reputation != snapshot.reputation ||
        restored.campaign_hour != snapshot.campaign_hour ||
        restored.mission_stage != snapshot.mission_stage ||
        restored.mission_id != snapshot.mission_id ||
        restored.mission_phase != snapshot.mission_phase ||
        restored.mission_flags != snapshot.mission_flags ||
        restored.consequence_flags != snapshot.consequence_flags ||
        restored.clue_mask != snapshot.clue_mask ||
        restored.contact_mask != snapshot.contact_mask ||
        restored.key_item_mask != snapshot.key_item_mask ||
        memcmp(&restored.story_contract, &snapshot.story_contract,
               sizeof snapshot.story_contract) != 0 ||
        memcmp(&restored.generated_contract, &snapshot.generated_contract,
               sizeof snapshot.generated_contract) != 0 ||
        memcmp(restored.crew, snapshot.crew,
               sizeof snapshot.crew) != 0 ||
        memcmp(restored.runner_roster, snapshot.runner_roster,
               sizeof snapshot.runner_roster) != 0)
        return fail_test(
            error, error_size,
            "callback acknowledgement mutated services or campaign state");
    snapshot = restored;
    restored.service_cursor = CHUM_SERVICE_RUNNER_CONTRACT;
    restored.service_option = 1;
    if (game_service_option_move(&restored, -1) != GAME_EVENT_CONFIRM ||
        restored.service_option != 0 ||
        game_service_purchase(
            &restored, CHUM_SERVICE_RUNNER_CONTRACT, 1) !=
            GAME_EVENT_CONFIRM ||
        restored.service_option != 0 ||
        restored.credits != snapshot.credits ||
        memcmp(restored.crew, snapshot.crew,
               sizeof snapshot.crew) != 0 ||
        memcmp(restored.runner_roster, snapshot.runner_roster,
               sizeof snapshot.runner_roster) != 0 ||
        game_service_option_move(&restored, -1) !=
            GAME_EVENT_CONFIRM ||
        restored.service_option != 9 ||
        game_service_option_move(&restored, 1) !=
            GAME_EVENT_CONFIRM ||
        restored.service_option != 0)
        return fail_test(
            error, error_size,
            "Rook's archived callback was not safely selectable");
    if (game_back(&restored) != GAME_EVENT_CONFIRM ||
        restored.mode != GAME_MODE_WORLD ||
        game_open_services(&restored) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&restored) != 1)
        return fail_test(
            error, error_size,
            "acknowledged callback replayed instead of advancing");
    original_service = restored.service_cursor;
    if (game_economy_move(&restored, 0, 1) != GAME_EVENT_CONFIRM ||
        restored.mode != GAME_MODE_SERVICES ||
        restored.service_cursor != original_service ||
        !game_safehouse_callback_seen(&restored, 1) ||
        game_safehouse_callback_pending_runner(&restored) >= 0 ||
        game_back(&restored) == GAME_EVENT_NONE ||
        game_open_services(&restored) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&restored) != 2)
        return fail_test(
            error, error_size,
            "navigation did not acknowledge exactly one callback");
    original_option = restored.service_option;
    if (game_service_option_move(&restored, 1) != GAME_EVENT_CONFIRM ||
        restored.service_option != original_option ||
        !game_safehouse_callback_seen(&restored, 2) ||
        game_safehouse_callback_pending_runner(&restored) >= 0 ||
        game_back(&restored) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "option input mutated the services menu behind a callback");

    capture_slot_runner(&restored, 1);
    activate_roster_runner(&restored, 1, 3);
    restored.crew[1].runner_state = CHUM_RUNNER_INCAPACITATED;
    restored.crew[1].hp = 0;
    restored.crew[1].stun = restored.crew[1].max_stun;
    restored.runner_roster[3] = restored.crew[1];
    capture_slot_runner(&restored, 2);
    activate_roster_runner(&restored, 2, 4);
    if (game_open_services(&restored) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&restored) != 4 ||
        game_service_purchase(
            &restored, CHUM_SERVICE_STASH, 0) != GAME_EVENT_CONFIRM ||
        restored.mode != GAME_MODE_SERVICES ||
        !game_safehouse_callback_seen(&restored, 4) ||
        game_back(&restored) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "an unconscious runner was not deferred behind active crew");
    restored.crew[1].runner_state = CHUM_RUNNER_ACTIVE;
    restored.crew[1].hp = restored.crew[1].max_hp;
    restored.crew[1].stun = 0;
    restored.runner_roster[3] = restored.crew[1];
    restored.mission_stage = 4;
    if (game_open_services(&restored) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&restored) != 3 ||
        game_action(&restored) != GAME_EVENT_CONFIRM ||
        restored.mode != GAME_MODE_SERVICES ||
        !game_safehouse_callback_seen(&restored, 3) ||
        game_back(&restored) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "a recovered runner did not regain their deferred callback");

    restored.mission_stage = CHUM_MISSION_COUNT;
    for (runner_id = 5;
         runner_id < CHUM_RECRUITABLE_RUNNER_COUNT; ++runner_id) {
        capture_slot_runner(&restored, 1);
        activate_roster_runner(&restored, 1, runner_id);
        if (game_open_services(&restored) == GAME_EVENT_NONE ||
            game_safehouse_callback_pending_runner(&restored) != runner_id ||
            game_action(&restored) != GAME_EVENT_CONFIRM ||
            !game_safehouse_callback_seen(&restored, runner_id) ||
            restored.mode != GAME_MODE_SERVICES ||
            game_back(&restored) == GAME_EVENT_NONE)
            return fail_test(
                error, error_size,
                "stable runner callback order or acknowledgement failed");
    }
    if ((restored.dialogue_flags &
         CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK) !=
            CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK ||
        game_open_services(&restored) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&restored) >= 0)
        return fail_test(
            error, error_size,
            "delivered callbacks were not one-shot across the full roster");
    if (game_back(&restored) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "callback-complete services did not close normally");

    if (!prepare_safehouse_callback_fixture(&game, 0))
        return fail_test(
            error, error_size,
            "invalid-state callback fixture did not open");
    game.mission_stage = CHUM_MISSION_COUNT;
    game.dialogue_flags |= CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK;
    game.dialogue_flags &=
        ~safehouse_callback_bit(
            5, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    game.dialogue_flags &=
        ~safehouse_callback_bit(
            6, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    activate_roster_runner(&game, 1, 5);
    game.crew[1].runner_state = CHUM_RUNNER_CAPTURED;
    game.crew[1].hp = 0;
    game.crew[1].stun = game.crew[1].max_stun;
    game.runner_roster[5] = game.crew[1];
    activate_roster_runner(&game, 2, 6);
    game.crew[2].runner_state = CHUM_RUNNER_LOST;
    game.crew[2].availability = 0;
    game.crew[2].hp = 0;
    game.crew[2].stun = game.crew[2].max_stun;
    game.runner_roster[6] = game.crew[2];
    if (!game_validate(&game, error, error_size) ||
        game_open_services(&game) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&game) >= 0 ||
        game_back(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "an unconscious runner was not deferred behind active crew");

    if (!prepare_safehouse_callback_fixture(&game, 0) ||
        game_open_services(&game) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "invalid-state callback fixture did not open");
    invalid = game;
    invalid.dialogue_flags |= safehouse_callback_bit(
        1, CHUM_SAFEHOUSE_CALLBACK_PENDING_SHIFT);
    if (game_validate(&invalid, NULL, 0u))
        return fail_test(
            error, error_size,
            "multiple pending safehouse callbacks validated");
    invalid = game;
    invalid.dialogue_flags |= safehouse_callback_bit(
        0, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    if (game_validate(&invalid, NULL, 0u))
        return fail_test(
            error, error_size,
            "overlapping pending and seen callback validated");
    invalid = game;
    invalid.mode = GAME_MODE_WORLD;
    if (game_validate(&invalid, NULL, 0u))
        return fail_test(
            error, error_size,
            "out-of-services pending callback validated");
    game_init(&invalid);
    invalid.dialogue_flags |= safehouse_callback_bit(
        0, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    if (game_validate(&invalid, NULL, 0u) ||
        game_save_encode(&invalid, first) != 0u)
        return fail_test(
            error, error_size,
            "seen safehouse callback validated before reveal");
    game_init(&invalid);
    invalid.cinematic_seen_mask |=
        cinematic_bit(interlude->next_cinematic);
    invalid.dialogue_flags |= safehouse_callback_bit(
        9, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    if (game_validate(&invalid, NULL, 0u) ||
        game_save_encode(&invalid, first) != 0u)
        return fail_test(
            error, error_size,
            "future runner safehouse callback history validated");

    if (!prepare_safehouse_callback_fixture(&game, 0))
        return fail_test(
            error, error_size,
            "legacy v17 services fixture did not prepare");
    game.mode = GAME_MODE_SERVICES;
    game.economy_owner = game.active_crew;
    game.service_cursor = CHUM_SERVICE_STASH;
    game.service_option = 0;
    if (!game_validate(&game, error, error_size) ||
        game_save_encode(&game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_safehouse_callback_pending_runner(&restored) >= 0 ||
        game_back(&restored) == GAME_EVENT_NONE ||
        game_open_services(&restored) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&restored) != 0)
        return fail_test(
            error, error_size,
            "old v17 services state did not defer callbacks until reopen");

    if (!prepare_dialogue_test_fixture(
            &dialogue, 6, false, false, false))
        return fail_test(
            error, error_size,
            "callback preservation dialogue fixture did not prepare");
    dialogue.cinematic_seen_mask |=
        cinematic_bit(interlude->next_cinematic);
    dialogue.dialogue_flags |=
        safehouse_callback_bit(0, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT) |
        safehouse_callback_bit(6, CHUM_SAFEHOUSE_CALLBACK_SEEN_SHIFT);
    callback_history = dialogue.dialogue_flags &
        CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK;
    if (game_dialogue_choose(&dialogue, 2) == GAME_EVENT_NONE ||
        (dialogue.dialogue_flags &
         CHUM_SAFEHOUSE_CALLBACK_SEEN_MASK) != callback_history)
        return fail_test(
            error, error_size,
            "dialogue transaction erased safehouse callback history");
    if (!game_validate(&dialogue, error, error_size))
        return false;
    if (game_save_encode(&dialogue, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_test(
            error, error_size,
            "dialogue callback history did not round-trip canonically");
    return true;
}

bool game_dialogue_selftest(char *error, size_t error_size)
{
    const int dialogue_id = 6;
    const int prior_dialogue = 5;
    const int passenger_dialogue_id = 7;
    const int passenger_prior_dialogue = 1;
    const int repair_dialogue_id = 8;
    const int repair_prior_dialogue = 3;
    const int choir_dialogue_id = 9;
    const int names_dialogue_id = 10;
    const int finale_dialogue_id = 11;
    const int escrow_id = 5;
    const int order_id = 6;
    const int clue_id = 8;
    const int passenger_clue_id = 9;
    const int repair_clue_id = 10;
    const int choir_clue_id = 11;
    const int names_clue_id = 12;
    const int finale_clue_id = 13;
    const int tones_id = 9;
    const int free_runners = CHUM_FACTION_COUNT - 1;
    const int kestrel = 1;
    const int signal_union = 2;
    const int cipher_runner = 1;
    const int patch_runner = 2;
    const chum_dialogue *dialogue = game_content_dialogue(dialogue_id);
    const chum_dialogue *passenger_dialogue =
        game_content_dialogue(passenger_dialogue_id);
    const chum_dialogue *repair_dialogue =
        game_content_dialogue(repair_dialogue_id);
    const chum_dialogue *choir_dialogue =
        game_content_dialogue(choir_dialogue_id);
    const chum_dialogue *names_dialogue =
        game_content_dialogue(names_dialogue_id);
    const chum_dialogue *finale_dialogue =
        game_content_dialogue(finale_dialogue_id);
    const chum_dialogue_choice *publish;
    const chum_dialogue_choice *leverage;
    const chum_dialogue_choice *break_order;
    chum_dialogue_choice paid_fixture;
    chum_dialogue_choice completion_fixture;
    chum_dialogue_choice exhaustive_fixture;
    game_state low;
    game_state gated;
    game_state published;
    game_state broken;
    game_state conflict;
    game_state legacy;
    game_state migrated;
    game_state callback;
    game_state knowledge;
    game_state knowledge_restored;
    game_state passenger;
    game_state passenger_restored;
    game_state private_route;
    game_state private_restored;
    game_state repair;
    game_state choir;
    game_state names;
    game_state names_restored;
    game_state survival;
    game_state survival_restored;
    game_state sold;
    game_state sold_restored;
    game_state ending;
    game_state invalid;
    game_state collision;
    game_state exhaustive;
    game_state legacy_matrix;
    game_state legacy_matrix_restored;
    chum_contract contract_before;
    uint8_t payload[GAME_SAVE_BYTES];
    uint8_t legacy_payload[GAME_SAVE_BYTES];
    chum_dialogue_requirement_report requirement_report;
    char reason[40];
    char summary[256];
    char exhaustive_summary[CHUM_DIALOGUE_REQUIREMENT_SUMMARY_BYTES];
    int faction_before[CHUM_FACTION_COUNT];
    int contact_before[CHUM_CONTACT_COUNT];
    int loyalty_before[CHUM_CREW_COUNT];
    int credits_before;
    int publish_score;
    uint32_t dialogue_flags_before;
    uint32_t consequence_flags_before;
    uint32_t choice_history_before;
    uint32_t clue_mask_before;
    uint32_t contact_mask_before;
    uint32_t key_item_mask_before;
    uint32_t contract_serial_before;
    int index;

    if (!dialogue || dialogue->choice_count != 3u ||
        !passenger_dialogue ||
        passenger_dialogue->choice_count != 3u ||
        passenger_dialogue->area_id != 1 ||
        !repair_dialogue ||
        repair_dialogue->choice_count != 3u ||
        repair_dialogue->area_id != 3 ||
        !choir_dialogue ||
        choir_dialogue->choice_count != 3u ||
        choir_dialogue->area_id != 7 ||
        !names_dialogue ||
        names_dialogue->choice_count != 3u ||
        names_dialogue->area_id != 7 ||
        !finale_dialogue ||
        finale_dialogue->choice_count != 4u ||
        finale_dialogue->area_id != 7)
        return fail_test(
            error, error_size,
            "authored three-route dialogue fixture is missing");
    if (!safehouse_callback_selftest(error, error_size))
        return false;
    publish = &dialogue->choices[0];
    leverage = &dialogue->choices[1];
    break_order = &dialogue->choices[2];
    if (!passenger_dialogue->choices[1].hide_when_unavailable ||
        !passenger_dialogue->choices[2].hide_when_unavailable ||
        passenger_dialogue->choices[2].required_mission != 1 ||
        passenger_dialogue->choices[2].mission_requirement !=
            CHUM_MISSION_REQUIRE_COMPLETED ||
        !passenger_dialogue->choices[2].requires_optional_objective ||
        repair_dialogue->choices[2].required_runner != patch_runner ||
        repair_dialogue->choices[2].runner_requirement !=
            CHUM_RUNNER_REQUIRE_ACTIVE ||
        repair_dialogue->choices[2].route_requirement !=
            CHUM_ROUTE_REQUIRE_TECHNICAL ||
        choir_dialogue->choices[0].minimum_faction != signal_union ||
        choir_dialogue->choices[0].minimum_faction_reputation != 2 ||
        choir_dialogue->choices[0].route_requirement !=
            CHUM_ROUTE_REQUIRE_QUIET ||
        !choir_dialogue->choices[2].requires_alarm_history ||
        names_dialogue->choices[2].attribute != CHUM_ATTRIBUTE_LOGIC ||
        names_dialogue->choices[2].attribute_difficulty != 7 ||
        names_dialogue->choices[2].required_mission != choir_dialogue_id ||
        names_dialogue->choices[2].mission_requirement !=
            CHUM_MISSION_REQUIRE_MATRIX ||
        finale_dialogue->choices[1].required_runner != cipher_runner ||
        finale_dialogue->choices[1].runner_requirement !=
            CHUM_RUNNER_REQUIRE_SURVIVING)
        return fail_test(
            error, error_size,
            "authored scene-context dialogue conditions drifted");

    game_init(&invalid);
    invalid.active_crew = -1;
    (void)memset(&requirement_report, 0xa5, sizeof requirement_report);
    if (game_dialogue_choice_requirements(
            &invalid, publish, &requirement_report) ||
        requirement_report.required_mask != 0u ||
        requirement_report.met_mask != 0u ||
        requirement_report.required_count != 0 ||
        requirement_report.met_count != 0 ||
        game_dialogue_choice_available(
            &invalid, publish, reason, sizeof reason) ||
        strcmp(reason, "INVALID") != 0 ||
        game_dialogue_choice_requirement_summary(
            &invalid, publish, summary, sizeof summary) ||
        strcmp(summary, "INVALID") != 0 ||
        game_dialogue_choice_visible(&invalid, publish))
        return fail_test(
            error, error_size,
            "invalid dialogue actor state was not rejected safely");

    game_init(&exhaustive);
    exhaustive_fixture = *break_order;
    exhaustive_fixture.skill = CHUM_SKILL_SOCIAL;
    exhaustive_fixture.difficulty = 30;
    exhaustive_fixture.credit_delta = -999;
    exhaustive_fixture.required_clue = 0;
    exhaustive_fixture.required_key_item = 0;
    exhaustive_fixture.required_dialogue = 0;
    exhaustive_fixture.required_choice = 2;
    exhaustive_fixture.attribute = CHUM_ATTRIBUTE_LOGIC;
    exhaustive_fixture.attribute_difficulty = 8;
    exhaustive_fixture.required_runner = 0;
    exhaustive_fixture.runner_requirement = CHUM_RUNNER_REQUIRE_ACTIVE;
    exhaustive_fixture.required_mission = 0;
    exhaustive_fixture.mission_requirement = CHUM_MISSION_REQUIRE_MATRIX;
    exhaustive_fixture.route_requirement = CHUM_ROUTE_REQUIRE_ESCAPED;
    exhaustive_fixture.minimum_faction = 0;
    exhaustive_fixture.minimum_faction_reputation = 10;
    exhaustive_fixture.requires_optional_objective = true;
    exhaustive_fixture.requires_alarm_history = true;
    (void)game_dialogue_choice_requirements(
        &exhaustive, &exhaustive_fixture, &requirement_report);
    (void)game_dialogue_choice_requirement_summary(
        &exhaustive, &exhaustive_fixture,
        exhaustive_summary, sizeof exhaustive_summary);
    if (requirement_report.required_count != 12 ||
        strlen(exhaustive_summary) < 5u ||
        strcmp(
            exhaustive_summary + strlen(exhaustive_summary) - 5u,
            "ALARM") != 0)
        return fail_test(
            error, error_size,
            "all-requirement dialogue summary was incomplete");

    game_init(&collision);
    completion_fixture = passenger_dialogue->choices[2];
    completion_fixture.required_mission = 8;
    completion_fixture.mission_requirement =
        CHUM_MISSION_REQUIRE_COMPLETED;
    collision.mission_stage = 8;
    collision.mission_flags |= UINT32_C(1) << 8u;
    if (dialogue_mission_requirement_met(
            &collision, &completion_fixture))
        return fail_test(
            error, error_size,
            "legacy Matrix marker impersonated mission completion");
    collision.mission_stage = 9;
    if (!dialogue_mission_requirement_met(
            &collision, &completion_fixture))
        return fail_test(
            error, error_size,
            "completed mission stage did not satisfy its callback");

    game_init(&legacy_matrix);
    legacy_matrix.mission_stage = 9;
    legacy_matrix.mission_flags = UINT32_C(1) << 8u;
    if (game_save_encode(&legacy_matrix, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &legacy_matrix_restored, payload, sizeof payload) ||
        (legacy_matrix_restored.consequence_flags &
         (UINT32_C(1) << CHUM_CONSEQUENCE_MATRIX_SHIFT)) != 0u)
        return fail_test(
            error, error_size,
            "ambiguous legacy mission bit invented Matrix history");

    game_init(&legacy_matrix);
    legacy_matrix.mission_stage = 10;
    legacy_matrix.mission_flags =
        (UINT32_C(1) << 9u) | (UINT32_C(1) << 17u);
    completion_fixture = names_dialogue->choices[2];
    if (game_save_encode(&legacy_matrix, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &legacy_matrix_restored, payload, sizeof payload) ||
        (legacy_matrix_restored.consequence_flags &
         (UINT32_C(1) <<
          (CHUM_CONSEQUENCE_MATRIX_SHIFT + 9u))) == 0u ||
        !dialogue_mission_requirement_met(
            &legacy_matrix_restored, &completion_fixture))
        return fail_test(
            error, error_size,
            "unambiguous v17 Matrix history was not migrated");

    if (!prepare_dialogue_test_fixture(
            &low, dialogue_id, false, false, true))
        return fail_test(error, error_size,
                         "low-social dialogue fixture is invalid");
    publish_score = game_dialogue_choice_score(&low, publish);
    if (publish_score >= publish->difficulty ||
        game_dialogue_choice_available(
            &low, publish, reason, sizeof reason) ||
        strcmp(reason, "SKILL TOO LOW") != 0 ||
        game_dialogue_select(&low, 0) == GAME_EVENT_NONE ||
        strstr(low.message, "SKILL TOO LOW") == NULL)
        return fail_test(
            error, error_size,
            "social gate did not expose score and readable failure");

    credits_before = low.credits;
    dialogue_flags_before = low.dialogue_flags;
    consequence_flags_before = low.consequence_flags;
    choice_history_before = low.dialogue_choice_history;
    clue_mask_before = low.clue_mask;
    contact_mask_before = low.contact_mask;
    key_item_mask_before = low.key_item_mask;
    contract_serial_before = low.contract_serial;
    contract_before = low.story_contract;
    (void)memcpy(faction_before, low.faction_reputation,
                 sizeof faction_before);
    (void)memcpy(contact_before, low.contact_reputation,
                 sizeof contact_before);
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        loyalty_before[index] = low.crew[index].loyalty;
    if (game_dialogue_choose(&low, 0) != GAME_EVENT_CONFIRM ||
        low.credits != credits_before ||
        low.dialogue_flags != dialogue_flags_before ||
        low.consequence_flags != consequence_flags_before ||
        low.dialogue_choice_history != choice_history_before ||
        low.clue_mask != clue_mask_before ||
        low.contact_mask != contact_mask_before ||
        low.key_item_mask != key_item_mask_before ||
        low.contract_serial != contract_serial_before ||
        memcmp(&low.story_contract, &contract_before,
               sizeof contract_before) != 0 ||
        memcmp(low.faction_reputation, faction_before,
               sizeof faction_before) != 0 ||
        memcmp(low.contact_reputation, contact_before,
               sizeof contact_before) != 0)
        return fail_test(
            error, error_size,
            "unavailable dialogue route mutated campaign state");
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (low.crew[index].loyalty != loyalty_before[index])
            return fail_test(
                error, error_size,
                "unavailable dialogue route mutated loyalty");

    if (!prepare_dialogue_test_fixture(
            &gated, dialogue_id, true, false, false) ||
        game_dialogue_choice_available(
            &gated, publish, reason, sizeof reason) ||
        strcmp(reason, "KEY ITEM MISSING") != 0)
        return fail_test(error, error_size,
                         "key-item dialogue condition did not gate");
    gated.key_item_mask |=
        UINT32_C(1) << (unsigned int)escrow_id;
    if (game_dialogue_choice_available(
            &gated, leverage, reason, sizeof reason) ||
        strcmp(reason, "CLUE MISSING") != 0)
        return fail_test(error, error_size,
                         "learned clue did not gate its dialogue route");
    gated.clue_mask |=
        UINT32_C(1) << (unsigned int)leverage->required_clue;
    if (game_dialogue_choice_available(
            &gated, leverage, reason, sizeof reason) ||
        strcmp(reason, "PRIOR CHOICE LOCKED") != 0)
        return fail_test(error, error_size,
                         "prior-choice callback did not gate");
    paid_fixture = *break_order;
    paid_fixture.credit_delta = -100;
    if (game_dialogue_choice_available(
            &gated, &paid_fixture, reason, sizeof reason) ||
        strcmp(reason, "CREDITS TOO LOW") != 0)
        return fail_test(error, error_size,
                         "payment affordability condition did not gate");

    if (!prepare_dialogue_test_fixture(
            &published, dialogue_id, true, false, true))
        return fail_test(error, error_size,
                         "publish-route fixture is invalid");
    credits_before = published.credits;
    loyalty_before[0] = published.crew[0].loyalty;
    if (!game_dialogue_choice_available(
            &published, publish, reason, sizeof reason) ||
        game_dialogue_choice_score(&published, publish) <= publish_score ||
        game_dialogue_choose(&published, 0) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(&published, dialogue_id) != 0 ||
        published.mission_id != dialogue_id ||
        published.mission_phase != 1 ||
        published.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        published.story_contract.target_area !=
            game_content_mission(dialogue_id)->target_area ||
        published.credits != credits_before ||
        (published.key_item_mask &
         (UINT32_C(1) << (unsigned int)escrow_id)) != 0u ||
        (published.key_item_mask &
         (UINT32_C(1) << (unsigned int)order_id)) == 0u ||
        (published.clue_mask &
         (UINT32_C(1) << (unsigned int)clue_id)) == 0u ||
        published.faction_reputation[free_runners] != 2 ||
        published.contact_reputation[0] != 1 ||
        published.crew[0].loyalty != loyalty_before[0] + 3 ||
        (published.consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u ||
        settle_completed_story_for_test(
            &published, publish->outcome) < 0 ||
        published.story_contract.state != CHUM_CONTRACT_SETTLED ||
        published.story_contract.outcome != CHUM_OUTCOME_ALTERNATE)
        return fail_test(
            error, error_size,
            "social/item/contact/contract dialogue route failed");

    if (!prepare_dialogue_test_fixture(
            &broken, dialogue_id, false, false, false) ||
        !game_dialogue_choice_available(
            &broken, break_order, reason, sizeof reason))
        return fail_test(error, error_size,
                         "unconditional dialogue route is unavailable");
    loyalty_before[0] = broken.crew[0].loyalty;
    if (game_dialogue_choose(&broken, 2) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(&broken, dialogue_id) != 2 ||
        broken.faction_reputation[kestrel] != -2 ||
        broken.crew[0].loyalty != loyalty_before[0] + 1 ||
        (broken.consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) == 0u ||
        settle_completed_story_for_test(
            &broken, break_order->outcome) < 0 ||
        broken.story_contract.outcome != CHUM_OUTCOME_LOUD)
        return fail_test(error, error_size,
                         "unconditional consequence route failed");

    if (!prepare_dialogue_test_fixture(
            &conflict, dialogue_id, false, false, false) ||
        !game_contract_begin_story(&conflict, 0) ||
        game_save_encode(&conflict, payload) != GAME_SAVE_BYTES ||
        game_dialogue_choose(&conflict, 2) != GAME_EVENT_CONFIRM ||
        game_save_encode(&conflict, legacy_payload) != GAME_SAVE_BYTES ||
        memcmp(payload, legacy_payload, sizeof payload) != 0 ||
        conflict.mode != GAME_MODE_DIALOGUE ||
        conflict.dialogue_id != dialogue_id)
        return fail_test(
            error, error_size,
            "contract conflict did not roll dialogue effects back");

    game_init(&legacy);
    legacy.mission_stage = dialogue_id;
    legacy.dialogue_flags |=
        UINT32_C(1) << (unsigned int)prior_dialogue;
    record_dialogue_choice(&legacy, prior_dialogue, 0);
    legacy.cinematic_seen_mask = UINT32_C(1);
    legacy.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    if (game_save_encode(&legacy, legacy_payload) != GAME_SAVE_BYTES)
        return fail_test(error, error_size,
                         "callback migration fixture did not encode");
    collapse_current_contact_reputation(legacy_payload);
    put_u32(legacy_payload + 4u, GAME_V11_VERSION);
    (void)memset(
        legacy_payload + GAME_V11_STATE_BYTES, 0,
        GAME_SAVE_BYTES - GAME_V11_STATE_BYTES);
    if (!game_save_decode(
            &migrated, legacy_payload, sizeof legacy_payload) ||
        game_dialogue_recorded_choice(&migrated, prior_dialogue) != 0 ||
        game_open_terminal(&migrated) == GAME_EVENT_NONE ||
        game_back(&migrated) == GAME_EVENT_NONE ||
        game_open_journal(&migrated) == GAME_EVENT_NONE ||
        game_back(&migrated) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "legacy choice callback did not survive mode transitions");
    game_advance_campaign_time(&migrated, 3);
    if (game_save_encode(&migrated, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&callback, payload, sizeof payload) ||
        game_dialogue_recorded_choice(&callback, prior_dialogue) != 0)
        return fail_test(
            error, error_size,
            "migrated choice callback did not survive v15 round trip");
    callback.area_id = dialogue->area_id;
    callback.player_x =
        game_content_area(callback.area_id)->entry_x;
    callback.player_y =
        game_content_area(callback.area_id)->entry_y;
    callback.map_mask |=
        UINT32_C(1) << (unsigned int)callback.area_id;
    callback.key_item_mask |=
        UINT32_C(1) << (unsigned int)escrow_id;
    callback.clue_mask |=
        UINT32_C(1) << (unsigned int)leverage->required_clue;
    callback.mode = GAME_MODE_DIALOGUE;
    callback.dialogue_id = dialogue_id;
    callback.dialogue_cursor = 1;
    credits_before = callback.credits;
    loyalty_before[0] = callback.crew[0].loyalty;
    if (!game_dialogue_choice_available(
            &callback, leverage, reason, sizeof reason) ||
        game_dialogue_confirm(&callback) != GAME_EVENT_REWARD ||
        game_dialogue_recorded_choice(&callback, dialogue_id) != 1 ||
        game_clue_resolved_dialogue(
            &callback, leverage->required_clue) != dialogue_id ||
        callback.credits != credits_before + 25 ||
        callback.faction_reputation[kestrel] != 1 ||
        callback.crew[0].loyalty != loyalty_before[0] - 2 ||
        (callback.key_item_mask &
         (UINT32_C(1) << (unsigned int)escrow_id)) == 0u ||
        (callback.key_item_mask &
         (UINT32_C(1) << (unsigned int)order_id)) == 0u ||
        (callback.consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u ||
        settle_completed_story_for_test(
            &callback, leverage->outcome) < 0 ||
        callback.story_contract.outcome != CHUM_OUTCOME_QUIET)
        return fail_test(
            error, error_size,
            "payment/callback dialogue route failed after migration");

    game_init(&knowledge);
    knowledge.player_x = 4;
    knowledge.player_y = 1;
    if (game_action(&knowledge) == GAME_EVENT_NONE ||
        knowledge.mode != GAME_MODE_DIALOGUE ||
        game_dialogue_choose(&knowledge, 0) == GAME_EVENT_NONE ||
        game_save_encode(&knowledge, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &knowledge_restored, payload, sizeof payload) ||
        (knowledge_restored.clue_mask & UINT32_C(1)) == 0u ||
        (knowledge_restored.contact_mask & UINT32_C(2)) == 0u ||
        (knowledge_restored.map_mask & UINT32_C(4)) == 0u ||
        !game_contact_available(&knowledge_restored, 1))
        return fail_test(
            error, error_size,
            "clue did not persist its contact and destination unlocks");

    game_init(&passenger);
    passenger.mission_stage = passenger_dialogue_id;
    passenger.area_id = passenger_dialogue->area_id;
    passenger.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    passenger.player_x =
        game_content_area(passenger.area_id)->entry_x;
    passenger.player_y =
        game_content_area(passenger.area_id)->entry_y;
    passenger.active_crew = 1;
    passenger.crew[1].attributes[CHUM_ATTRIBUTE_LOGIC] =
        CHUM_ATTRIBUTE_MAX;
    passenger.crew[1].skills[CHUM_SKILL_MATRIX] = CHUM_SKILL_MAX;
    passenger.clue_mask |=
        UINT32_C(1) <<
        (unsigned int)passenger_dialogue->choices[1].required_clue;
    if (!route_world_to(&passenger, 'N') ||
        game_action(&passenger) == GAME_EVENT_NONE ||
        passenger.mode != GAME_MODE_DIALOGUE ||
        passenger.dialogue_id != passenger_dialogue_id ||
        game_dialogue_choice_available(
            &passenger, &passenger_dialogue->choices[1],
            reason, sizeof reason) ||
        strcmp(reason, "PRIOR CHOICE LOCKED") != 0)
        return fail_test(
            error, error_size,
            "revisited district did not expose its authored contact gate");
    passenger.dialogue_flags |=
        UINT32_C(1) << (unsigned int)passenger_prior_dialogue;
    record_dialogue_choice(
        &passenger, passenger_prior_dialogue, 0);
    loyalty_before[1] = passenger.crew[1].loyalty;
    if (!game_dialogue_choice_available(
            &passenger, &passenger_dialogue->choices[1],
            reason, sizeof reason) ||
        game_dialogue_choose(&passenger, 1) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(
            &passenger, passenger_dialogue_id) != 1 ||
        game_clue_resolved_dialogue(
            &passenger,
            passenger_dialogue->choices[1].required_clue) !=
            passenger_dialogue_id ||
        passenger.mission_id != passenger_dialogue_id ||
        passenger.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        passenger.story_contract.target_area != 1 ||
        passenger.faction_reputation[signal_union] != 2 ||
        passenger.contact_reputation[1] != 2 ||
        passenger.crew[1].loyalty != loyalty_before[1] + 3 ||
        (passenger.clue_mask &
         (UINT32_C(1) << (unsigned int)passenger_clue_id)) == 0u)
        return fail_test(
            error, error_size,
            "selective passenger restoration route failed");
    if (game_save_encode(&passenger, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(
            &passenger_restored, payload, sizeof payload) ||
        game_clue_resolved_dialogue(
            &passenger_restored,
            passenger_dialogue->choices[1].required_clue) !=
            passenger_dialogue_id ||
        game_open_terminal(&passenger_restored) == GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "used clue did not derive from restored dialogue history");
    passenger_restored.terminal_section = CHUM_TERMINAL_CLUES;
    passenger_restored.terminal_cursor = 0;
    if (game_terminal_action(&passenger_restored) == GAME_EVENT_NONE ||
        strstr(passenger_restored.message, "PASSENGER ZERO") == NULL ||
        strstr(passenger_restored.message, "USED") == NULL)
        return fail_test(
            error, error_size,
            "terminal clue inspection did not expose resolved provenance");

    game_init(&private_route);
    private_route.mission_stage = passenger_dialogue_id;
    private_route.area_id = passenger_dialogue->area_id;
    private_route.player_x =
        game_content_area(private_route.area_id)->entry_x;
    private_route.player_y =
        game_content_area(private_route.area_id)->entry_y;
    private_route.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    private_route.mode = GAME_MODE_DIALOGUE;
    private_route.dialogue_id = passenger_dialogue_id;
    private_route.dialogue_cursor = 2;
    set_message(&private_route, passenger_dialogue->prompt);
    game_accessibility_complete_current_text(&private_route);
    if (game_dialogue_choice_visible(
            &private_route, &passenger_dialogue->choices[2]) ||
        game_dialogue_choice_requirements(
            &private_route, &passenger_dialogue->choices[2],
            &requirement_report) ||
        requirement_report.required_count != 2 ||
        requirement_report.met_count != 0 ||
        game_dialogue_choice_requirement_summary(
            &private_route, &passenger_dialogue->choices[2],
            summary, sizeof summary) ||
        strstr(summary, "NEED MISSION DONE+OPTIONAL") == NULL ||
        game_save_encode(&private_route, payload) != GAME_SAVE_BYTES ||
        game_dialogue_choose(&private_route, 2) != GAME_EVENT_CONFIRM ||
        game_save_encode(&private_route, legacy_payload) != GAME_SAVE_BYTES ||
        memcmp(payload, legacy_payload, sizeof payload) != 0 ||
        game_dialogue_choose_visible(&private_route, 2) != GAME_EVENT_NONE)
        return fail_test(
            error, error_size,
            "hidden compound route was exposed or mutated state");
    private_route.dialogue_cursor = 2;
    if (game_save_encode(&private_route, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&private_restored, payload, sizeof payload) ||
        private_restored.dialogue_cursor != 0 ||
        game_dialogue_choice_visible(
            &private_restored, &passenger_dialogue->choices[1]) ||
        game_dialogue_choice_visible(
            &private_restored, &passenger_dialogue->choices[2]) ||
        game_dialogue_select(&private_restored, 1) == GAME_EVENT_NONE ||
        private_restored.dialogue_cursor != 0)
        return fail_test(
            error, error_size,
            "hidden choice navigation or restored cursor was not normalized");
    private_restored.mission_flags |= UINT32_C(1) << 1u;
    if (game_dialogue_choice_visible(
            &private_restored, &passenger_dialogue->choices[2]) ||
        game_dialogue_choice_requirements(
            &private_restored, &passenger_dialogue->choices[2],
            &requirement_report) ||
        requirement_report.met_count != 1)
        return fail_test(
            error, error_size,
            "completed-mission callback bypassed its optional outcome");
    private_restored.consequence_flags |=
        CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
    private_restored.dialogue_cursor = 0;
    if (!game_dialogue_choice_visible(
            &private_restored, &passenger_dialogue->choices[2]) ||
        game_dialogue_choice_visible(
            &private_restored, &passenger_dialogue->choices[1]) ||
        !game_dialogue_choice_requirements(
            &private_restored, &passenger_dialogue->choices[2],
            &requirement_report) ||
        requirement_report.met_count != requirement_report.required_count ||
        game_dialogue_select(&private_restored, 1) == GAME_EVENT_NONE ||
        private_restored.dialogue_cursor != 2 ||
        game_dialogue_select(&private_restored, -1) == GAME_EVENT_NONE ||
        private_restored.dialogue_cursor != 0)
        return fail_test(
            error, error_size,
            "middle-hidden choice did not renumber navigation");
    private_restored.dialogue_cursor = 2;
    if (
        game_save_encode(&private_restored, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&private_route, payload, sizeof payload) ||
        private_route.dialogue_cursor != 2 ||
        !game_dialogue_choice_visible(
            &private_route, &passenger_dialogue->choices[2]) ||
        game_dialogue_choose_visible(&private_route, 1) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(
            &private_route, passenger_dialogue_id) != 2)
        return fail_test(
            error, error_size,
            "mission/optional route did not reveal and survive save resolution");

    game_init(&repair);
    repair.mission_stage = repair_dialogue_id;
    repair.area_id = repair_dialogue->area_id;
    repair.player_x = game_content_area(repair.area_id)->entry_x;
    repair.player_y = game_content_area(repair.area_id)->entry_y;
    repair.map_mask =
        (UINT32_C(1) << (CHUM_DISTRICT_COUNT - 1)) - UINT32_C(1);
    repair.active_crew = 2;
    repair.credits = 100;
    repair.crew[2].attributes[CHUM_ATTRIBUTE_REFLEX] =
        CHUM_ATTRIBUTE_MAX;
    repair.crew[2].skills[CHUM_SKILL_SECURITY] = CHUM_SKILL_MAX;
    repair.clue_mask |=
        UINT32_C(1) <<
        (unsigned int)repair_dialogue->choices[2].required_clue;
    sync_member_derived(&repair.crew[2], true);
    repair.dialogue_flags |=
        UINT32_C(1) << (unsigned int)repair_prior_dialogue;
    record_dialogue_choice(&repair, repair_prior_dialogue, 0);
    repair.mode = GAME_MODE_DIALOGUE;
    repair.dialogue_id = repair_dialogue_id;
    repair.dialogue_cursor = 2;
    repair.crew[2].runner_state = CHUM_RUNNER_AVAILABLE;
    if (game_dialogue_choice_available(
            &repair, &repair_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "RUNNER NOT ACTIVE") != 0)
        return fail_test(
            error, error_size,
            "manual-controller route did not require Patch on the crew");
    repair.crew[2].runner_state = CHUM_RUNNER_ACTIVE;
    if (game_dialogue_choice_available(
            &repair, &repair_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "ROUTE HISTORY MISSING") != 0)
        return fail_test(
            error, error_size,
            "manual-controller route did not require a technical history");
    repair.consequence_flags |= CHUM_CONSEQUENCE_ROUTE_TECHNICAL;
    credits_before = repair.credits;
    loyalty_before[2] = repair.crew[2].loyalty;
    if (!game_dialogue_choice_available(
            &repair, &repair_dialogue->choices[2],
            reason, sizeof reason) ||
        game_dialogue_confirm(&repair) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(
            &repair, repair_dialogue_id) != 2 ||
        game_clue_resolved_dialogue(
            &repair, repair_dialogue->choices[2].required_clue) !=
            repair_dialogue_id ||
        repair.credits != credits_before - 60 ||
        repair.mission_id != repair_dialogue_id ||
        repair.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        repair.story_contract.target_area != 3 ||
        repair.faction_reputation[0] != 2 ||
        repair.contact_reputation[3] != 2 ||
        repair.crew[2].loyalty != loyalty_before[2] + 3 ||
        (repair.clue_mask &
         (UINT32_C(1) << (unsigned int)repair_clue_id)) == 0u ||
        (repair.map_mask &
         (UINT32_C(1) << (CHUM_DISTRICT_COUNT - 1))) == 0u)
        return fail_test(
            error, error_size,
            "allied manual-controller route failed");

    game_init(&choir);
    choir.mission_stage = choir_dialogue_id;
    choir.area_id = choir_dialogue->area_id;
    choir.player_x = game_content_area(choir.area_id)->entry_x;
    choir.player_y = game_content_area(choir.area_id)->entry_y;
    choir.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    choir.active_crew = 1;
    choir.mode = GAME_MODE_DIALOGUE;
    choir.dialogue_id = choir_dialogue_id;
    choir.dialogue_cursor = 2;
    choir.clue_mask |=
        UINT32_C(1) <<
        (unsigned int)choir_dialogue->choices[2].required_clue;
    if (game_dialogue_choice_requirements(
            &choir, &choir_dialogue->choices[0],
            &requirement_report) ||
        requirement_report.required_count != 2 ||
        requirement_report.met_count != 0)
        return fail_test(
            error, error_size,
            "allied Choir route did not expose both contextual gates");
    choir.faction_reputation[signal_union] = 2;
    if (game_dialogue_choice_available(
            &choir, &choir_dialogue->choices[0],
            reason, sizeof reason) ||
        strcmp(reason, "ROUTE HISTORY MISSING") != 0)
        return fail_test(
            error, error_size,
            "faction access bypassed the quiet-route callback");
    choir.consequence_flags |= CHUM_CONSEQUENCE_ROUTE_QUIET;
    if (!game_dialogue_choice_available(
            &choir, &choir_dialogue->choices[0],
            reason, sizeof reason))
        return fail_test(
            error, error_size,
            "faction and quiet-route callback did not unlock allied access");
    if (game_dialogue_choice_available(
            &choir, &choir_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "KEY ITEM MISSING") != 0)
        return fail_test(
            error, error_size,
            "Kestrel vault access did not require Field Order 71");
    choir.key_item_mask |=
        UINT32_C(1) << (unsigned int)order_id;
    if (game_dialogue_choice_available(
            &choir, &choir_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "ALARM HISTORY MISSING") != 0)
        return fail_test(
            error, error_size,
            "Kestrel vault access did not require an alarm callback");
    choir.consequence_flags |= CHUM_CONSEQUENCE_ALARM_HISTORY;
    credits_before = choir.credits;
    loyalty_before[1] = choir.crew[1].loyalty;
    if (!game_dialogue_choice_available(
            &choir, &choir_dialogue->choices[2],
            reason, sizeof reason) ||
        game_dialogue_confirm(&choir) != GAME_EVENT_REWARD ||
        game_dialogue_recorded_choice(
            &choir, choir_dialogue_id) != 2 ||
        game_clue_resolved_dialogue(
            &choir, choir_dialogue->choices[2].required_clue) !=
            choir_dialogue_id ||
        choir.credits != credits_before + 80 ||
        choir.mission_id != choir_dialogue_id ||
        choir.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        choir.story_contract.target_area != 7 ||
        choir.faction_reputation[kestrel] != 2 ||
        choir.contact_reputation[7] != -2 ||
        choir.crew[1].loyalty != loyalty_before[1] - 3 ||
        (choir.clue_mask &
         (UINT32_C(1) << (unsigned int)choir_clue_id)) == 0u ||
        (choir.consequence_flags &
         (UINT32_C(1) << (unsigned int)choir_dialogue_id)) == 0u)
        return fail_test(
            error, error_size,
            "Kestrel outer-vault route failed");

    game_init(&names);
    names.mission_stage = names_dialogue_id;
    names.area_id = names_dialogue->area_id;
    names.player_x = game_content_area(names.area_id)->entry_x;
    names.player_y = game_content_area(names.area_id)->entry_y;
    names.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    names.active_crew = 1;
    names.crew[1].attributes[CHUM_ATTRIBUTE_LOGIC] =
        CHUM_ATTRIBUTE_MAX;
    names.crew[1].skills[CHUM_SKILL_MATRIX] = CHUM_SKILL_MAX;
    sync_member_derived(&names.crew[1], true);
    names.mode = GAME_MODE_DIALOGUE;
    names.dialogue_id = names_dialogue_id;
    names.dialogue_cursor = 2;
    names.credits = 80;
    if (game_dialogue_choice_requirements(
            &names, &names_dialogue->choices[2],
            &requirement_report) ||
        requirement_report.required_mask !=
            (CHUM_DIALOGUE_REQUIRE_SKILL |
             CHUM_DIALOGUE_REQUIRE_ATTRIBUTE |
             CHUM_DIALOGUE_REQUIRE_CREDITS |
             CHUM_DIALOGUE_REQUIRE_CLUE |
             CHUM_DIALOGUE_REQUIRE_KEY_ITEM |
             CHUM_DIALOGUE_REQUIRE_MISSION) ||
        requirement_report.required_count != 6 ||
        requirement_report.met_count != 2 ||
        game_dialogue_choice_requirement_summary(
            &names, &names_dialogue->choices[2],
            summary, sizeof summary) ||
        strstr(summary, "HAVE SKILL+ATTRIBUTE") == NULL ||
        strstr(
            summary,
            "NEED CREDITS+CLUE+KEY ITEM+MISSION MATRIX") == NULL ||
        game_dialogue_choice_available(
            &names, &names_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "CREDITS TOO LOW") != 0)
        return fail_test(
            error, error_size,
            "compound dialogue report omitted acquired or missing gates");
    names.key_item_mask |=
        UINT32_C(1) << (unsigned int)tones_id;
    names.consequence_flags |=
        UINT32_C(1) <<
        (CHUM_CONSEQUENCE_MATRIX_SHIFT +
         (unsigned int)choir_dialogue_id);
    if (dialogue_mission_requirement_met(
            &names, &names_dialogue->choices[2]))
        return fail_test(
            error, error_size,
            "Matrix outcome bypassed mission completion");
    names.mission_flags |=
        UINT32_C(1) << (unsigned int)choir_dialogue_id;
    if (game_save_encode(&names, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&names_restored, payload, sizeof payload) ||
        game_dialogue_choice_requirements(
            &names_restored, &names_dialogue->choices[2],
            &requirement_report) ||
        requirement_report.required_count != 6 ||
        requirement_report.met_count != 4 ||
        game_dialogue_choice_requirement_summary(
            &names_restored, &names_dialogue->choices[2],
            summary, sizeof summary) ||
        strstr(summary, "NEED CREDITS+CLUE") == NULL)
        return fail_test(
            error, error_size,
            "partial compound gates did not survive pre-resolution save");
    names = names_restored;
    names.credits = 100;
    names.clue_mask |=
        UINT32_C(1) <<
        (unsigned int)names_dialogue->choices[2].required_clue;
    names.crew[1].attributes[CHUM_ATTRIBUTE_LOGIC] = 6;
    if (game_dialogue_choice_available(
            &names, &names_dialogue->choices[2],
            reason, sizeof reason) ||
        strcmp(reason, "ATTRIBUTE TOO LOW") != 0)
        return fail_test(
            error, error_size,
            "redacted release did not enforce its explicit Logic gate");
    names.crew[1].attributes[CHUM_ATTRIBUTE_LOGIC] = CHUM_ATTRIBUTE_MAX;
    credits_before = names.credits;
    loyalty_before[1] = names.crew[1].loyalty;
    if (!game_dialogue_choice_available(
            &names, &names_dialogue->choices[2],
            reason, sizeof reason) ||
        game_dialogue_confirm(&names) == GAME_EVENT_NONE ||
        game_dialogue_recorded_choice(
            &names, names_dialogue_id) != 2 ||
        game_clue_resolved_dialogue(
            &names, names_dialogue->choices[2].required_clue) !=
            names_dialogue_id ||
        names.credits != credits_before - 90 ||
        names.mission_id != names_dialogue_id ||
        names.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        names.story_contract.target_area != 7 ||
        names.faction_reputation[signal_union] != 3 ||
        names.contact_reputation[7] != 3 ||
        names.crew[1].loyalty != loyalty_before[1] + 3 ||
        (names.clue_mask &
         (UINT32_C(1) << (unsigned int)names_clue_id)) == 0u ||
        (names.consequence_flags &
         (UINT32_C(1) << (unsigned int)names_dialogue_id)) != 0u)
        return fail_test(
            error, error_size,
            "redacted evidence release route failed");

    game_init(&survival);
    survival.mission_stage = finale_dialogue_id;
    survival.area_id = finale_dialogue->area_id;
    survival.player_x = game_content_area(survival.area_id)->entry_x;
    survival.player_y = game_content_area(survival.area_id)->entry_y;
    survival.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    survival.active_crew = 2;
    survival.crew[2].attributes[CHUM_ATTRIBUTE_REFLEX] =
        CHUM_ATTRIBUTE_MAX;
    survival.crew[2].skills[CHUM_SKILL_SECURITY] = CHUM_SKILL_MAX;
    sync_member_derived(&survival.crew[2], true);
    survival.clue_mask |=
        UINT32_C(1) <<
        (unsigned int)finale_dialogue->choices[1].required_clue;
    survival.key_item_mask |=
        UINT32_C(1) <<
        (unsigned int)finale_dialogue->choices[1].required_key_item;
    survival.mode = GAME_MODE_DIALOGUE;
    survival.dialogue_id = finale_dialogue_id;
    survival.dialogue_cursor = 1;
    if (!game_dialogue_choice_available(
            &survival, &finale_dialogue->choices[1],
            reason, sizeof reason))
        return fail_test(
            error, error_size,
            "surviving-runner callback rejected a living Cipher");
    survival.crew[1].hp = 0;
    survival.crew[1].stun = survival.crew[1].max_stun;
    survival.crew[1].availability = 0;
    survival.crew[1].runner_state = CHUM_RUNNER_LOST;
    survival.runner_roster[cipher_runner] = survival.crew[1];
    survival.consequence_flags |= CHUM_PERMANENT_LOSS_FLAG;
    if (game_dialogue_choice_available(
            &survival, &finale_dialogue->choices[1],
            reason, sizeof reason) ||
        strcmp(reason, "RUNNER NOT SURVIVING") != 0 ||
        game_save_encode(&survival, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&survival_restored, payload, sizeof payload) ||
        survival_restored.crew[1].runner_state != CHUM_RUNNER_LOST ||
        game_dialogue_choice_available(
            &survival_restored, &finale_dialogue->choices[1],
            reason, sizeof reason))
        return fail_test(
            error, error_size,
            "named runner loss did not persist into its story callback");
    survival_restored.crew[1].runner_state = CHUM_RUNNER_CAPTURED;
    survival_restored.runner_roster[cipher_runner] =
        survival_restored.crew[1];
    if (!game_dialogue_choice_available(
            &survival_restored, &finale_dialogue->choices[1],
            reason, sizeof reason))
        return fail_test(
            error, error_size,
            "captured runner was incorrectly treated as a named death");

    game_init(&sold);
    sold.mission_stage = finale_dialogue_id;
    sold.area_id = finale_dialogue->area_id;
    sold.player_x = game_content_area(sold.area_id)->entry_x;
    sold.player_y = game_content_area(sold.area_id)->entry_y;
    sold.map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    sold.mode = GAME_MODE_DIALOGUE;
    sold.dialogue_id = finale_dialogue_id;
    sold.dialogue_cursor = 3;
    credits_before = sold.credits;
    loyalty_before[0] = sold.crew[0].loyalty;
    if (!game_dialogue_choice_available(
            &sold, &finale_dialogue->choices[3],
            reason, sizeof reason) ||
        game_dialogue_confirm(&sold) != GAME_EVENT_REWARD ||
        game_dialogue_recorded_choice(
            &sold, finale_dialogue_id) != 3 ||
        sold.credits != credits_before + 500 ||
        sold.mission_id != finale_dialogue_id ||
        sold.story_contract.state != CHUM_CONTRACT_ACTIVE ||
        sold.story_contract.target_area != 7 ||
        sold.faction_reputation[kestrel] != 5 ||
        sold.contact_reputation[7] != -5 ||
        sold.crew[0].loyalty !=
            maximum_int(0, loyalty_before[0] - 5) ||
        (sold.clue_mask &
         (UINT32_C(1) << (unsigned int)finale_clue_id)) == 0u ||
        (sold.dialogue_flags &
         (UINT32_C(1) << (unsigned int)finale_dialogue_id)) == 0u ||
        (sold.consequence_flags &
         (UINT32_C(1) << (unsigned int)finale_dialogue_id)) == 0u ||
        game_save_encode(&sold, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&sold_restored, payload, sizeof payload) ||
        game_dialogue_recorded_choice(
            &sold_restored, finale_dialogue_id) != 3)
        return fail_test(
            error, error_size,
            "fourth finale route or its save encoding failed");
    sold_restored.mission_stage = CHUM_MISSION_COUNT;
    sold_restored.mission_flags |=
        UINT32_C(1) << (CHUM_MISSION_COUNT - 1);
    if (finale_ending_cinematic(&sold_restored) !=
            CHUM_CINEMATIC_PRICE_OF_FRIENDS)
        return fail_test(
            error, error_size,
            "Kestrel settlement did not select its ending");

    game_init(&ending);
    ending.mission_stage = CHUM_MISSION_COUNT;
    ending.mission_flags |=
        UINT32_C(1) << (CHUM_MISSION_COUNT - 1);
    ending.crew[0].loyalty = 7;
    ending.crew[1].loyalty = 7;
    ending.crew[2].loyalty = 7;
    record_dialogue_choice(&ending, names_dialogue_id, 2);
    record_dialogue_choice(&ending, finale_dialogue_id, 1);
    if (finale_ending_cinematic(&ending) !=
            CHUM_CINEMATIC_NO_ONE_IS_BAIT)
        return fail_test(
            error, error_size,
            "redacted high-trust settlement did not select hopeful ending");
    ending.crew[2].loyalty = 6;
    if (finale_ending_cinematic(&ending) !=
            CHUM_CINEMATIC_GLASS_HARBOR)
        return fail_test(
            error, error_size,
            "low-trust rebuild did not select audited ending");
    record_dialogue_choice(&ending, finale_dialogue_id, 0);
    if (finale_ending_cinematic(&ending) != CHUM_CINEMATIC_BREAKWATER)
        return fail_test(
            error, error_size,
            "core destruction did not select Breakwater ending");
    record_dialogue_choice(&ending, finale_dialogue_id, 2);
    if (finale_ending_cinematic(&ending) !=
            CHUM_CINEMATIC_GLASS_HARBOR)
        return fail_test(
            error, error_size,
            "public transfer did not select Glass Harbor ending");

    if (!game_validate(&published, error, error_size) ||
        !game_validate(&broken, error, error_size) ||
        !game_validate(&callback, error, error_size) ||
        !game_validate(&knowledge_restored, error, error_size) ||
        !game_validate(&passenger, error, error_size) ||
        !game_validate(&passenger_restored, error, error_size) ||
        !game_validate(&private_route, error, error_size) ||
        !game_validate(&private_restored, error, error_size) ||
        !game_validate(&repair, error, error_size) ||
        !game_validate(&choir, error, error_size) ||
        !game_validate(&names, error, error_size) ||
        !game_validate(&names_restored, error, error_size) ||
        !game_validate(&survival_restored, error, error_size) ||
        !game_validate(&sold, error, error_size))
        return false;
    if (error && error_size) error[0] = '\0';
    return true;
}

static bool fail_failure_test(char *error, size_t error_size,
                              const char *case_id, const char *reason)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s: %s",
            case_id ? case_id : "unknown", reason ? reason : "failed");
    return false;
}

static bool failure_round_trip(const game_state *game, const char *case_id,
                               char *error, size_t error_size)
{
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    char validation[128];
    if (!game ||
        !game_validate(game, validation, sizeof validation))
        return fail_failure_test(
            error, error_size, case_id,
            game ? validation : "state pointer is null");
    if (game_save_encode(game, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        !game_validate(&restored, validation, sizeof validation))
        return fail_failure_test(
            error, error_size, case_id,
            "terminal recovery state did not round-trip");
    if (game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return fail_failure_test(
            error, error_size, case_id,
            "terminal recovery payload was not canonical");
    return true;
}

void failure_down_member(chum_crew_member *member)
{
    if (!member) return;
    member->hp = 0;
    member->stun = member->max_stun;
    member->status = CHUM_STATUS_CLEAR;
    member->sustained_spell = -1;
    member->magic_barrier = 0;
    member->overwatch = 0;
    member->runner_state = CHUM_RUNNER_INCAPACITATED;
    member->recovery_runs = 0;
}

static bool failure_at_safehouse(const game_state *game)
{
    return game && game->mode == GAME_MODE_WORLD &&
           game->area_id == 0 &&
           safehouse_access(game) &&
           game->enemy_count == 0 && game->target_enemy == -1 &&
           crew_alive(game);
}

bool prepare_failure_contract(game_state *game, uint32_t seed)
{
    if (!game) return false;
    game_init(game);
    game->contact_mask =
        (UINT32_C(1) << CHUM_CONTACT_COUNT) - UINT32_C(1);
    game->map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    game->credits = 100;
    game->reputation = 5;
    return game_contract_generate(game, seed) &&
           game_contract_negotiate(game, false) != GAME_EVENT_NONE &&
           game_contract_accept(game) != GAME_EVENT_NONE &&
           game_contract_activate(game) != GAME_EVENT_NONE;
}

static bool generate_recovery_contract(game_state *game,
                                       uint32_t first_seed)
{
    uint32_t offset;
    for (offset = 0u; offset < UINT32_C(1024); ++offset)
        if (game_contract_generate(game, first_seed + offset))
            return true;
    return false;
}

bool game_failure_selftest(char *error, size_t error_size,
                           chum_failure_report *report)
{
    chum_failure_report result = {0};
    game_state game;
    int credits;
    int hour;
    int reputation;
    int index;

    {
        const char *case_id = "enemy-crew-wipe";
        game_init(&game);
        game.map_mask |= UINT32_C(1) << 1u;
        game.area_id = 1;
        game.player_x = game_content_area(1)->entry_x;
        game.player_y = game_content_area(1)->entry_y;
        game.reputation = 5;
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "encounter did not start");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.crew[0].hp = 1;
        game.crew[0].stun = 0;
        game.player_x = 10;
        game.player_y = 4;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        clear_encounter_offsets(&game);
        game.crew[0].battle_x = 10;
        game.crew[0].battle_y = 4;
        game.enemy_count = 1;
        game.target_enemy = 0;
        game.enemies[0].archetype = 0;
        game.enemies[0].x = 14;
        game.enemies[0].y = 4;
        game.enemies[0].alert = 1;
        game.enemies[0].magazine = 3;
        credits = game.credits;
        hour = game.campaign_hour;
        reputation = game.reputation;
        enemy_turn(&game);
        if (!failure_at_safehouse(&game) ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != reputation - 1)
            return fail_failure_test(
                error, error_size, case_id,
                "enemy loss missed safehouse recovery or its costs");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "battlefield-hazard-wipe";
        int hazard_x = -1;
        int hazard_y = -1;
        int start_x = -1;
        int start_y = -1;
        int move_x;
        int move_y;
        int x;
        int y;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "facility encounter did not start");
        game.area_id = 3;
        game.facility_area = 3;
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.crew[0].hp = 8;
        game.crew[0].stun = 0;
        for (y = 0; y < CHUM_ENCOUNTER_ROWS && hazard_x < 0; ++y)
            for (x = 0; x < CHUM_ENCOUNTER_COLUMNS; ++x)
                if (battle_tile(&game, x, y) == 'h' &&
                    adjacent_encounter_cell(
                        &game, x, y, 0, -1,
                        &start_x, &start_y)) {
                    hazard_x = x;
                    hazard_y = y;
                    break;
                }
        if (hazard_x < 0)
            return fail_failure_test(
                error, error_size, case_id,
                "authored battlefield hazard is unreachable");
        game.player_x = start_x;
        game.player_y = start_y;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        clear_encounter_offsets(&game);
        game.crew[0].battle_x = start_x;
        game.crew[0].battle_y = start_y;
        game.reputation = 5;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_move(
                &game, hazard_x - start_x,
                hazard_y - start_y) == GAME_EVENT_NONE ||
            !failure_at_safehouse(&game) ||
            game.facility_route != CHUM_FACILITY_FAILED ||
            game.facility_alert != CHUM_ALERT_LOCKDOWN ||
            game.mission_phase != 1 ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "hazard loss missed failed-route recovery or its costs");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "spell-drain-wipe";
        game_init(&game);
        if (!apply_starter_archetype(
                &game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_failure_test(
                error, error_size, case_id, "caster build did not load");
        game.map_mask |= UINT32_C(1) << 1u;
        game.area_id = 1;
        game.player_x = game_content_area(1)->entry_x;
        game.player_y = game_content_area(1)->entry_y;
        game.reputation = 5;
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "encounter did not start");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.target_enemy = 0;
        game.player_x = 10;
        game.player_y = 4;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        clear_encounter_offsets(&game);
        game.crew[0].battle_x = 10;
        game.crew[0].battle_y = 4;
        game.enemies[0].x = 13;
        game.enemies[0].y = 4;
        game.crew[0].active_spell = 0;
        game.crew[0].stun = game.crew[0].max_stun - 1;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_spell_cast(&game, 0) != GAME_EVENT_ATTACK ||
            !failure_at_safehouse(&game) ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "spell drain left the crew down or charged the wrong cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "role-channel-wipe";
        game_init(&game);
        if (!apply_starter_archetype(
                &game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_failure_test(
                error, error_size, case_id, "channel build did not load");
        game.map_mask |= UINT32_C(1) << 1u;
        game.area_id = 1;
        game.player_x = game_content_area(1)->entry_x;
        game.player_y = game_content_area(1)->entry_y;
        game.reputation = 5;
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "encounter did not start");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.target_enemy = 0;
        game.crew[0].stun = game.crew[0].max_stun - 1;
        game.crew[0].edge = game.crew[0].max_edge;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_tactical_action(&game, CHUM_ACTION_ROLE) !=
                GAME_EVENT_ATTACK ||
            !failure_at_safehouse(&game) ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "channel drain left the crew down or charged the wrong cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "facility-magic-drain-wipe";
        int move_x;
        int move_y;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !apply_starter_archetype(
                &game, CHUM_ARCHETYPE_EMBER_SEER))
            return fail_failure_test(
                error, error_size, case_id,
                "facility caster fixture did not load");
        failure_down_member(&game.crew[1]);
        failure_down_member(&game.crew[2]);
        game.active_crew = 0;
        game.crew[0].active_spell = 4;
        game.crew[0].stun = game.crew[0].max_stun - 1;
        game.reputation = 5;
        credits = game.credits;
        hour = game.campaign_hour;
        if (game_facility_magic(&game) != GAME_EVENT_HIT ||
            !failure_at_safehouse(&game) ||
            game.facility_route != CHUM_FACILITY_FAILED ||
            game.credits != credits ||
            game.campaign_hour !=
                hour + 1 + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "facility drain missed recovery or its time cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "matrix-dumpshock-wipe";
        int move_x;
        int move_y;
        int deck_condition;
        int deck_cost;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            !find_world_tile(
                &game, 'T', &game.player_x, &game.player_y))
            return fail_failure_test(
                error, error_size, case_id,
                "facility Matrix fixture did not load");
        failure_down_member(&game.crew[0]);
        failure_down_member(&game.crew[2]);
        game.active_crew = CHUM_ROLE_DECKER;
        game.crew[CHUM_ROLE_DECKER].stun =
            game.crew[CHUM_ROLE_DECKER].max_stun - 1;
        game.reputation = 5;
        if (game_enter_matrix(&game) != GAME_EVENT_MATRIX)
            return fail_failure_test(
                error, error_size, case_id, "Matrix entry failed");
        deck_condition =
            game.crew[CHUM_ROLE_DECKER].deck_condition;
        deck_cost = maximum_int(4, game.matrix_tier * 2);
        credits = game.credits;
        hour = game.campaign_hour;
        game.trace = 99;
        if (game_matrix_disconnect(&game, true) != GAME_EVENT_TRACE ||
            !failure_at_safehouse(&game) ||
            game.facility_route != CHUM_FACILITY_FAILED ||
            game.crew[CHUM_ROLE_DECKER].deck_condition !=
                deck_condition - deck_cost ||
            game.credits != credits ||
            game.campaign_hour != hour + CHUM_RECOVERY_WIPE_HOURS ||
            game.reputation != 4)
            return fail_failure_test(
                error, error_size, case_id,
                "dumpshock missed recovery or deck-condition cost");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.combat_losses++;
        result.roundtrips++;
    }

    {
        const char *case_id = "tactical-withdrawal";
        int move_x;
        int move_y;
        int loyalty;
        const int expected_cost =
            8 + (int)CHUM_ALERT_ALARMED * 4 + 2 * 3 + 1 * 2;
        if (!setup_infiltration_fixture(&game, &move_x, &move_y) ||
            game_move(&game, move_x, move_y) != GAME_EVENT_ENCOUNTER)
            return fail_failure_test(
                error, error_size, case_id, "facility encounter did not start");
        game.facility_alert = CHUM_ALERT_ALARMED;
        game.facility_awareness = CHUM_AWARENESS_ALARMED;
        game.reinforcement_waves = 2;
        game.escape_pressure = 1;
        game.credits = 100;
        game.reputation = 5;
        failure_down_member(&game.crew[2]);
        loyalty = game.crew[2].loyalty;
        hour = game.campaign_hour;
        if (escape_encounter(&game) != GAME_EVENT_CONFIRM ||
            game.mode != GAME_MODE_WORLD ||
            game.facility_route != CHUM_FACILITY_ESCAPED ||
            game.facility_alert < CHUM_ALERT_ALARMED ||
            game.escape_pressure != 2 ||
            game.credits != 100 - expected_cost ||
            game.campaign_hour != hour + 2 ||
            game.reputation != 5 ||
            game.mission_phase != 1 ||
            game.story_contract.state != CHUM_CONTRACT_ACTIVE ||
            game.crew[2].runner_state != CHUM_RUNNER_CAPTURED ||
            game.crew[2].hp != 0 ||
            game.crew[2].recovery_runs != 0 ||
            game.crew[2].loyalty != loyalty - 1 ||
            !crew_alive(&game))
            return fail_failure_test(
                error, error_size, case_id,
                "withdrawal missed retry, pursuit, or captured-runner costs");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.run_failures++;
        result.roundtrips++;
    }

    {
        const char *case_id = "contract-failure-settlement";
        int employer;
        int contact;
        int employer_reputation;
        int contact_reputation;
        int loyalty;
        if (!prepare_failure_contract(&game, UINT32_C(41)))
            return fail_failure_test(
                error, error_size, case_id, "contract did not activate");
        employer = game.generated_contract.employer_faction_id;
        contact = game.generated_contract.employer_contact_id;
        employer_reputation = game.faction_reputation[employer];
        contact_reputation = game.contact_reputation[contact];
        credits = game.credits;
        reputation = game.reputation;
        loyalty = game.crew[2].loyalty;
        if (game_contract_resolve(
                &game, CHUM_CONTRACT_FAILURE,
                CHUM_OUTCOME_LOUD) == GAME_EVENT_NONE ||
            game_contract_settle(&game) == GAME_EVENT_NONE ||
            game.generated_contract.state != CHUM_CONTRACT_SETTLED ||
            game.generated_contract.settled_reward != 0 ||
            game.credits != credits ||
            game.reputation != reputation - 1 ||
            game.crew[2].loyalty != loyalty - 2 ||
            game.faction_reputation[employer] !=
                employer_reputation - 2 ||
            game.contact_reputation[contact] !=
                contact_reputation - 2 ||
            game.contract_history_count != 1 ||
            !generate_recovery_contract(&game, UINT32_C(42)) ||
            game.generated_contract.state != CHUM_CONTRACT_NEGOTIATION)
            return fail_failure_test(
                error, error_size, case_id,
                "failed settlement missed costs or did not reopen work");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.run_failures++;
        result.roundtrips++;
    }

    {
        const char *case_id = "contract-expiry-settlement";
        int deadline;
        int loyalty;
        if (!prepare_failure_contract(&game, UINT32_C(43)))
            return fail_failure_test(
                error, error_size, case_id, "contract did not activate");
        deadline = game.generated_contract.deadline;
        credits = game.credits;
        reputation = game.reputation;
        loyalty = game.crew[2].loyalty;
        game_advance_campaign_time(&game, deadline + 1);
        if (game.generated_contract.state != CHUM_CONTRACT_EXPIRED ||
            game_contract_settle(&game) == GAME_EVENT_NONE ||
            game.generated_contract.state != CHUM_CONTRACT_SETTLED ||
            game.generated_contract.settled_reward != 0 ||
            game.credits != credits ||
            game.reputation != reputation - 1 ||
            game.crew[2].loyalty != loyalty - 1 ||
            game.campaign_hour != deadline + 1 ||
            !generate_recovery_contract(&game, UINT32_C(44)) ||
            game.generated_contract.state != CHUM_CONTRACT_NEGOTIATION)
            return fail_failure_test(
                error, error_size, case_id,
                "expired settlement missed costs or did not reopen work");
        if (!failure_round_trip(&game, case_id, error, error_size))
            return false;
        result.cases++;
        result.run_failures++;
        result.roundtrips++;
    }

    {
        const char *case_id = "zero-credit-return-routes";
        for (index = 1; index < CHUM_DISTRICT_COUNT; ++index) {
            const chum_area *area;
            game_init(&game);
            game.map_mask =
                (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
            game.mission_stage = CHUM_MISSION_COUNT;
            game.area_id = index;
            area = game_content_area(index);
            if (!area)
                return fail_failure_test(
                    error, error_size, case_id, "area record is missing");
            game.player_x = area->entry_x;
            game.player_y = area->entry_y;
            game.credits = 0;
            hour = game.campaign_hour;
            if (game_open_services(&game) == GAME_EVENT_NONE ||
                game_service_purchase(
                    &game, CHUM_SERVICE_TRANSIT_BACK, 0) !=
                    GAME_EVENT_CONFIRM ||
                game.area_id != index ||
                game.credits != 0 ||
                game.campaign_hour != hour ||
                game_back(&game) == GAME_EVENT_NONE ||
                transition_area(&game, -1) == GAME_EVENT_NONE ||
                game.area_id != index - 1 ||
                game.credits != 0 ||
                game.campaign_hour != hour + 1)
                return fail_failure_test(
                    error, error_size, case_id,
                    "unpaid kiosk or physical return route charged incorrectly");
            if (!failure_round_trip(
                    &game, case_id, error, error_size))
                return false;
            result.zero_credit_routes++;
            result.roundtrips++;
        }
        result.cases++;
        result.travel_exhaustion++;
    }

    if (result.cases != 10 ||
        result.combat_losses != 6 ||
        result.run_failures != 3 ||
        result.travel_exhaustion != 1 ||
        result.zero_credit_routes != CHUM_DISTRICT_COUNT - 1 ||
        result.roundtrips != 16)
        return fail_failure_test(
            error, error_size, "failure-matrix",
            "coverage totals differ from the declared matrix");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}
