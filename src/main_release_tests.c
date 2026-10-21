/*
 * Localization, area revisit, release readiness, and mixed-mode soak
 * commands.
 */

#include "main_internal.h"

static bool localization_glyph_capture(
    const char *path, uint32_t *hash)
{
    ki_td_soft_renderer renderer = {0};
    sr_canvas *canvas;
    uint8_t *rgba;
    char glyphs[96];
    int character;
    bool valid = false;
    if (!path || !hash ||
        !ki_td_soft_renderer_init(&renderer, 800, 40))
        return false;
    for (character = 32; character <= 126; ++character)
        glyphs[character - 32] = (char)character;
    glyphs[95] = '\0';
    canvas = ki_td_soft_canvas(&renderer);
    sr_clear(canvas, UINT32_C(0x07131b));
    sr_text_shadow(
        canvas, 16.0f, 10.0f, glyphs,
        UINT32_C(0x8be9fd), 1.0f, 1);
    rgba = ki_td_soft_pack_rgba(&renderer);
    if (rgba) {
        *hash = kilixstate_crc32(rgba, renderer.rgba_size);
        valid = write_scenario_render(
            &renderer, path, "glyph-repertoire");
    }
    ki_td_soft_renderer_destroy(&renderer);
    return valid;
}

int localization_test(const char *path)
{
    game_locale previous_locale = game_l10n_locale();
    game_l10n_diagnostics report;
    const chum_recruitable_runner *archive_runner;
    const chum_contact *archive_contact;
    game_state world;
    game_state dialogue;
    game_state terminal;
    game_state safehouse_callback;
    game_state safehouse_callback_controller;
    game_state safehouse_callback_archive;
    char error[160];
    char variable[96];
    char singular[32];
    char plural[32];
    uint32_t world_hash = 0u;
    uint32_t dialogue_hash = 0u;
    uint32_t terminal_hash = 0u;
    uint32_t safehouse_callback_hash = 0u;
    uint32_t safehouse_callback_controller_hash = 0u;
    uint32_t safehouse_callback_archive_hash = 0u;
    uint32_t glyph_hash = 0u;
    int renders = 0;
    bool valid = false;

    game_l10n_set_locale(GAME_LOCALE_QPS_PLOC);
    game_l10n_diagnostics_reset();
    if (!path ||
        !game_l10n_catalog_selftest(error, sizeof error)) {
        (void)fprintf(
            stderr, "FAIL localization catalog: %s\n",
            path ? error : "capture path is missing");
        goto cleanup;
    }
    if (game_l10n_snprintf_id(
            variable, sizeof variable,
            "ui.localization.variable-sample",
            "RUN %d // %s", 7, "ROOK") < 0 ||
        strstr(variable, "7") == NULL ||
        strstr(variable, "ROOK") == NULL ||
        game_l10n_plural(
            singular, sizeof singular, "ui.terminal.record-count",
            1, "%d RECORD", "%d RECORDS") < 0 ||
        game_l10n_plural(
            plural, sizeof plural, "ui.terminal.record-count",
            2, "%d RECORD", "%d RECORDS") < 0 ||
        strcmp(singular, plural) == 0) {
        (void)fprintf(
            stderr, "FAIL localization variable/plural formatting\n");
        goto cleanup;
    }
    if (!accessibility_all_mode_render_selftest(&renders)) {
        (void)fprintf(
            stderr, "FAIL localization all-mode layout replay\n");
        goto cleanup;
    }
    if (!game_prepare_input_mode_fixture(&world, GAME_MODE_WORLD) ||
        !conversation_open(
            &dialogue, 10, GAME_TEXT_SPEED_INSTANT, true) ||
        !game_prepare_input_mode_fixture(
            &terminal, GAME_MODE_TERMINAL)) {
        (void)fprintf(
            stderr, "FAIL localization fixture preparation\n");
        goto cleanup;
    }
    game_init(&safehouse_callback);
    safehouse_callback.mission_stage = 3;
    safehouse_callback.cinematic_seen_mask |= UINT32_C(1) << 9u;
    if (game_open_services(&safehouse_callback) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(
            &safehouse_callback) != 0) {
        (void)fprintf(
            stderr, "FAIL localization safehouse callback fixture\n");
        goto cleanup;
    }
    safehouse_callback_controller = safehouse_callback;
    game_set_prompt_device(
        &safehouse_callback_controller, GAME_PROMPT_CONTROLLER);
    safehouse_callback_archive = safehouse_callback;
    if (game_action(&safehouse_callback_archive) == GAME_EVENT_NONE ||
        !game_safehouse_callback_seen(&safehouse_callback_archive, 0) ||
        game_safehouse_callback_pending_runner(
            &safehouse_callback_archive) >= 0) {
        (void)fprintf(
            stderr, "FAIL localization safehouse archive fixture\n");
        goto cleanup;
    }
    if (game_back(&safehouse_callback_archive) == GAME_EVENT_NONE ||
        game_open_services(&safehouse_callback_archive) ==
            GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(
            &safehouse_callback_archive) != 1 ||
        game_action(&safehouse_callback_archive) == GAME_EVENT_NONE ||
        !game_safehouse_callback_seen(&safehouse_callback_archive, 1) ||
        game_back(&safehouse_callback_archive) == GAME_EVENT_NONE ||
        game_open_services(&safehouse_callback_archive) ==
            GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(
            &safehouse_callback_archive) != 2 ||
        game_action(&safehouse_callback_archive) == GAME_EVENT_NONE ||
        !game_safehouse_callback_seen(&safehouse_callback_archive, 2)) {
        (void)fprintf(
            stderr, "FAIL localization reachable archive history\n");
        goto cleanup;
    }
    archive_runner = game_content_recruitable_runner(9);
    archive_contact = archive_runner ?
        game_content_contact(archive_runner->contact_id) : NULL;
    if (!archive_runner || !archive_contact) {
        (void)fprintf(
            stderr, "FAIL localization long archive content\n");
        goto cleanup;
    }
    safehouse_callback_archive.mission_stage = CHUM_MISSION_COUNT;
    safehouse_callback_archive.contact_mask |=
        UINT32_C(1) << (unsigned int)archive_runner->contact_id;
    safehouse_callback_archive.faction_reputation[
        archive_contact->faction_id] = archive_contact->minimum_reputation;
    safehouse_callback_archive.contact_reputation[
        archive_runner->contact_id] = archive_contact->minimum_reputation;
    safehouse_callback_archive.credits = 1000;
    safehouse_callback_archive.service_cursor =
        CHUM_SERVICE_RUNNER_CONTRACT;
    safehouse_callback_archive.service_option = 9;
    if (!game_recruit_available(&safehouse_callback_archive, 9) ||
        game_service_purchase(
            &safehouse_callback_archive,
            CHUM_SERVICE_RUNNER_CONTRACT, 1) != GAME_EVENT_REWARD ||
        safehouse_callback_archive.crew_runner_ids[1] != 9 ||
        game_back(&safehouse_callback_archive) == GAME_EVENT_NONE ||
        game_open_services(&safehouse_callback_archive) ==
            GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(
            &safehouse_callback_archive) != 9 ||
        game_action(&safehouse_callback_archive) == GAME_EVENT_NONE ||
        !game_safehouse_callback_seen(&safehouse_callback_archive, 9) ||
        game_safehouse_callback_pending_runner(
            &safehouse_callback_archive) >= 0) {
        (void)fprintf(
            stderr, "FAIL localization reachable long archive fixture\n");
        goto cleanup;
    }
    safehouse_callback_archive.service_cursor =
        CHUM_SERVICE_RUNNER_CONTRACT;
    safehouse_callback_archive.service_option = 9;
    if (!game_validate(
            &safehouse_callback_archive, error, sizeof error)) {
        (void)fprintf(
            stderr, "FAIL localization long archive fixture: %s\n",
            error);
        goto cleanup;
    }
    dialogue.dialogue_cursor = 2;
    game_accessibility_complete_current_text(&dialogue);
    if (!accessibility_capture(
            &world, path, "world-small", 640, 400, &world_hash) ||
        !accessibility_capture(
            &dialogue, path, "dialogue-medium",
            960, 540, &dialogue_hash) ||
        !accessibility_capture(
            &terminal, path, "terminal-large",
            1280, 800, &terminal_hash) ||
        !accessibility_capture(
            &safehouse_callback, path, "safehouse-callback-medium",
            960, 540, &safehouse_callback_hash) ||
        !accessibility_capture(
            &safehouse_callback_controller, path,
            "safehouse-callback-controller-medium",
            960, 540, &safehouse_callback_controller_hash) ||
        !accessibility_capture(
            &safehouse_callback_archive, path,
            "safehouse-callback-archive-medium",
            960, 540, &safehouse_callback_archive_hash) ||
        !localization_glyph_capture(path, &glyph_hash)) {
        (void)fprintf(
            stderr, "FAIL localization acceptance captures\n");
        goto cleanup;
    }
    report = game_l10n_diagnostics_read();
    if (report.missing_ids != 0u ||
        report.unsupported_glyphs != 0u ||
        report.clipped_required_controls != 0u ||
        report.required_control_draws < 6u ||
        report.dynamic_fallbacks == 0u ||
        renders != 39) {
        (void)fprintf(
            stderr,
            "FAIL localization diagnostics missing=%zu unsupported=%zu "
            "clipped=%zu required-draws=%zu dynamic=%zu renders=%d\n",
            report.missing_ids, report.unsupported_glyphs,
            report.clipped_required_controls,
            report.required_control_draws,
            report.dynamic_fallbacks, renders);
        goto cleanup;
    }
    (void)printf(
        "PASS localization locale=qps-ploc entries=%zu formats=1 "
        "plural-branches=2 glyphs=95 modes=13 viewports=3 renders=%d "
        "required-draws=%zu missing=%zu clipped=%zu unsupported=%zu "
        "dynamic=%zu hashes=%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",
        game_l10n_catalog_count(), renders,
        report.required_control_draws, report.missing_ids,
        report.clipped_required_controls,
        report.unsupported_glyphs, report.dynamic_fallbacks,
        world_hash, dialogue_hash, terminal_hash,
        safehouse_callback_hash, safehouse_callback_controller_hash,
        safehouse_callback_archive_hash, glyph_hash);
    valid = true;

cleanup:
    game_l10n_set_locale(previous_locale);
    return valid ? EXIT_SUCCESS : EXIT_FAILURE;
}

enum area_revisit_fixture {
    AREA_REVISIT_BASELINE = 0,
    AREA_REVISIT_NIX_ACTIVE = 1,
    AREA_REVISIT_PATCH_ACTIVE = 2,
    AREA_REVISIT_DESTROYED = 3,
    AREA_REVISIT_REWRITTEN = 4,
    AREA_REVISIT_MANUAL = 5,
    AREA_REVISIT_FIXTURE_COUNT = 6
};

static bool area_revisit_id_matches(
    const char *id, const char *expected)
{
    return id && expected && strcmp(id, expected) == 0;
}

static const chum_area_action *area_revisit_action(
    const chum_area *area, const char *id)
{
    size_t index;
    if (!area || !id) return NULL;
    for (index = 0u; index < area->action_count; ++index)
        if (area->actions[index].id &&
            strcmp(area->actions[index].id, id) == 0)
            return &area->actions[index];
    return NULL;
}

static bool area_revisit_reset_to_brine(game_state *game)
{
    const chum_area *area = game_content_area(3);
    if (!game || !area) return false;
    game->area_id = 3;
    game->player_x = area->entry_x;
    game->player_y = area->entry_y;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    game->movement_held = 0;
    game->walk_ticks = 0u;
    game->walk_phase = 0u;
    game->map_mask |= UINT32_C(1) << 3u;
    game->map_mask |= UINT32_C(1) << 4u;
    game->mode = GAME_MODE_WORLD;
    game->dialogue_id = -1;
    game->dialogue_cursor = 0;
    game->tick = 0u;
    return true;
}

static bool area_revisit_settle_story(
    game_state *game, int mission_id, chum_contract_outcome outcome)
{
    if (!game || mission_id < 0 || mission_id >= CHUM_MISSION_COUNT ||
        game->mission_id != mission_id ||
        game->story_contract.state != CHUM_CONTRACT_ACTIVE)
        return false;
    game_contract_story_objective(
        game,
        game->story_contract.objective_mask &
            ~((uint32_t)CHUM_OBJECTIVE_EXTRACT),
        CHUM_OUTCOME_NONE);
    if (game_contract_complete_story(game, outcome) < 0)
        return false;
    game->mission_flags |=
        UINT32_C(1) << (unsigned int)mission_id;
    if (mission_id < CHUM_KEY_ITEM_COUNT)
        game->key_item_mask |=
            UINT32_C(1) << (unsigned int)mission_id;
    game->mission_stage = mission_id + 1;
    game->mission_id = -1;
    game->mission_phase = 0;
    game->extraction_ready = 0;
    return area_revisit_reset_to_brine(game);
}

static bool area_revisit_prepare_fixture(
    game_state *game, enum area_revisit_fixture fixture)
{
    const chum_dialogue *patch = game_content_dialogue(8);
    int choice;
    if (!game || !patch) return false;
    game_init(game);
    if (!area_revisit_reset_to_brine(game)) return false;
    if (fixture == AREA_REVISIT_BASELINE) return true;

    if (fixture == AREA_REVISIT_NIX_ACTIVE ||
        fixture == AREA_REVISIT_MANUAL) {
        const chum_dialogue *nix = game_content_dialogue(3);
        if (!nix ||
            !conversation_open(
                game, 3, GAME_TEXT_SPEED_INSTANT, true) ||
            game_dialogue_choose(game, 0) == GAME_EVENT_NONE)
            return false;
        if (fixture == AREA_REVISIT_NIX_ACTIVE)
            return area_revisit_reset_to_brine(game);
        if (!area_revisit_settle_story(
                game, 3, nix->choices[0].outcome))
            return false;
    }

    choice = fixture >= AREA_REVISIT_DESTROYED ?
        (int)fixture - (int)AREA_REVISIT_DESTROYED : 0;
    game->active_crew = 2;
    game->crew[2].attributes[CHUM_ATTRIBUTE_REFLEX] = 8;
    game->crew[2].skills[CHUM_SKILL_SECURITY] = 8;
    game->credits = 100;
    if (choice == 2) {
        if (patch->choices[2].required_clue < 0) return false;
        game->clue_mask |=
            UINT32_C(1) <<
            (unsigned int)patch->choices[2].required_clue;
        game->consequence_flags |= CHUM_CONSEQUENCE_ROUTE_TECHNICAL;
    }
    if (!conversation_open(
            game, 8, GAME_TEXT_SPEED_INSTANT, true) ||
        !game_dialogue_choice_available(
            game, &patch->choices[choice], NULL, 0u) ||
        game_dialogue_choose(game, choice) == GAME_EVENT_NONE)
        return false;
    if (fixture == AREA_REVISIT_PATCH_ACTIVE)
        return area_revisit_reset_to_brine(game);
    return area_revisit_settle_story(
        game, 8, patch->choices[choice].outcome);
}

static bool area_revisit_roundtrip(
    const game_state *source, const chum_area_action *inspect,
    int actor_x, int actor_y)
{
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];
    game_state restored;
    const chum_area_visit *before;
    const chum_area_visit *after;
    const char *before_message;
    const char *after_message;
    char error[160];
    bool before_actor;
    if (!source || !inspect ||
        !game_validate(source, error, sizeof error))
        return false;
    before = game_area_visit(source, 3);
    before_message = game_area_action_message(source, inspect);
    before_actor = game_area_actor_visible(source, 3, actor_x, actor_y);
    if (!before || !before_message ||
        game_save_encode(source, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return false;
    after = game_area_visit(&restored, 3);
    after_message = game_area_action_message(&restored, inspect);
    return after && after_message &&
           strcmp(before->id, after->id) == 0 &&
           before->presentation == after->presentation &&
           before->population_mask == after->population_mask &&
           strcmp(before_message, after_message) == 0 &&
           before_actor ==
               game_area_actor_visible(&restored, 3, actor_x, actor_y);
}

/*
 * This acceptance harness intentionally consumes only the public area-visit
 * runtime contract. It does not keep a parallel selector or render model.
 */
int area_revisit_test(const char *path)
{
    static const char *const suffixes[AREA_REVISIT_FIXTURE_COUNT] = {
        "baseline", "nix-on-deck", "patch-on-deck",
        "swarm-destroyed", "swarm-rewritten", "manual-control"
    };
    static const chum_area_visit_presentation
        presentations[AREA_REVISIT_FIXTURE_COUNT] = {
            CHUM_AREA_VISIT_PRESENTATION_BASELINE,
            CHUM_AREA_VISIT_PRESENTATION_ACTIVE,
            CHUM_AREA_VISIT_PRESENTATION_ACTIVE,
            CHUM_AREA_VISIT_PRESENTATION_DISRUPTED,
            CHUM_AREA_VISIT_PRESENTATION_MONITORED,
            CHUM_AREA_VISIT_PRESENTATION_MANUAL
        };
    static const bool actor_visibility[AREA_REVISIT_FIXTURE_COUNT] = {
        false, true, true, false, false, false
    };
    static const int capture_fixtures[5] = {
        AREA_REVISIT_BASELINE, AREA_REVISIT_PATCH_ACTIVE,
        AREA_REVISIT_DESTROYED, AREA_REVISIT_REWRITTEN,
        AREA_REVISIT_MANUAL
    };
    static const char *const capture_names[5] = {
        "baseline", "patch-on-deck", "swarm-destroyed",
        "swarm-rewritten", "manual-control"
    };
    static const uint32_t expected_hashes[5] = {
        GAME_EXPECTED_AREA_REVISIT_BASELINE_CRC,
        GAME_EXPECTED_AREA_REVISIT_PATCH_CRC,
        GAME_EXPECTED_AREA_REVISIT_DESTROYED_CRC,
        GAME_EXPECTED_AREA_REVISIT_REWRITTEN_CRC,
        GAME_EXPECTED_AREA_REVISIT_MANUAL_CRC
    };
    game_state fixtures[AREA_REVISIT_FIXTURE_COUNT];
    const chum_area_visit *visits[AREA_REVISIT_FIXTURE_COUNT];
    const char *messages[AREA_REVISIT_FIXTURE_COUNT];
    const chum_area *brine = game_content_area(3);
    const chum_area_action *inspect;
    const chum_area_action *nix_action;
    const chum_area_action *patch_action;
    uint32_t hashes[5] = {0u};
    int actor_x;
    int actor_y;
    int index;
    int other;

    if (!path || !brine || strcmp(brine->id, "brine-ward") != 0 ||
        brine->visit_count != AREA_REVISIT_FIXTURE_COUNT) {
        (void)fprintf(stderr, "FAIL area-revisit authored Brine Ward table\n");
        return EXIT_FAILURE;
    }
    inspect = area_revisit_action(brine, "brine-ward-inspect");
    nix_action = area_revisit_action(brine, "nix-bell-converse");
    patch_action =
        area_revisit_action(brine, "patch-swarm-plan-converse");
    if (!inspect || !nix_action || !patch_action ||
        nix_action->x != patch_action->x ||
        nix_action->y != patch_action->y) {
        (void)fprintf(stderr, "FAIL area-revisit Brine Ward action anchors\n");
        return EXIT_FAILURE;
    }
    actor_x = nix_action->x;
    actor_y = nix_action->y;

    for (index = 0; index < AREA_REVISIT_FIXTURE_COUNT; ++index) {
        if (!area_revisit_prepare_fixture(
                &fixtures[index], (enum area_revisit_fixture)index)) {
            (void)fprintf(
                stderr, "FAIL area-revisit fixture=%s preparation\n",
                suffixes[index]);
            return EXIT_FAILURE;
        }
        visits[index] = game_area_visit(&fixtures[index], 3);
        messages[index] =
            game_area_action_message(&fixtures[index], inspect);
        if (!visits[index] || !messages[index] ||
            messages[index][0] == '\0' ||
            !area_revisit_id_matches(
                visits[index]->id, suffixes[index]) ||
            visits[index]->presentation != presentations[index] ||
            game_area_actor_visible(
                &fixtures[index], 3, actor_x, actor_y) !=
                actor_visibility[index] ||
            strcmp(
                messages[index],
                game_area_action_message(&fixtures[index], inspect)) != 0 ||
            !area_revisit_roundtrip(
                &fixtures[index], inspect, actor_x, actor_y)) {
            (void)fprintf(
                stderr, "FAIL area-revisit fixture=%s runtime contract\n",
                suffixes[index]);
            return EXIT_FAILURE;
        }
    }

    for (index = 0; index < AREA_REVISIT_FIXTURE_COUNT; ++index)
        for (other = index + 1;
             other < AREA_REVISIT_FIXTURE_COUNT; ++other)
            if (strcmp(visits[index]->id, visits[other]->id) == 0 ||
                visits[index]->population_mask ==
                    visits[other]->population_mask) {
                (void)fprintf(
                    stderr,
                    "FAIL area-revisit distinct ids/populations %s/%s\n",
                    suffixes[index], suffixes[other]);
                return EXIT_FAILURE;
            }
    if (strcmp(messages[AREA_REVISIT_BASELINE], inspect->message) != 0 ||
        strcmp(messages[AREA_REVISIT_NIX_ACTIVE], inspect->message) != 0 ||
        strcmp(messages[AREA_REVISIT_PATCH_ACTIVE], inspect->message) != 0)
        return (void)fprintf(
            stderr, "FAIL area-revisit baseline/active inspect fallback\n"),
            EXIT_FAILURE;
    for (index = AREA_REVISIT_DESTROYED;
         index < AREA_REVISIT_FIXTURE_COUNT; ++index) {
        if (strcmp(messages[index], inspect->message) == 0) {
            (void)fprintf(
                stderr, "FAIL area-revisit fixture=%s inspect override\n",
                suffixes[index]);
            return EXIT_FAILURE;
        }
        for (other = index + 1;
             other < AREA_REVISIT_FIXTURE_COUNT; ++other)
            if (strcmp(messages[index], messages[other]) == 0) {
                (void)fprintf(
                    stderr, "FAIL area-revisit aftermath inspect identity\n");
                return EXIT_FAILURE;
            }
    }

    {
        game_state rejected;
        const chum_area_visit *visit;
        if (!area_revisit_prepare_fixture(
                &rejected, AREA_REVISIT_BASELINE))
            return EXIT_FAILURE;
        rejected.mission_stage = 9;
        visit = game_area_visit(&rejected, 3);
        if (!visit ||
            !area_revisit_id_matches(visit->id, "baseline") ||
            game_area_actor_visible(&rejected, 3, actor_x, actor_y)) {
            (void)fprintf(stderr, "FAIL area-revisit stage-alone rejection\n");
            return EXIT_FAILURE;
        }
        if (!area_revisit_prepare_fixture(
                &rejected, AREA_REVISIT_BASELINE))
            return EXIT_FAILURE;
        rejected.dialogue_flags |= UINT32_C(1) << 8u;
        rejected.dialogue_choice_history |= UINT32_C(1) << 16u;
        rejected.consequence_flags |= UINT32_C(1) << 8u;
        visit = game_area_visit(&rejected, 3);
        if (!visit ||
            !area_revisit_id_matches(visit->id, "baseline") ||
            game_area_actor_visible(&rejected, 3, actor_x, actor_y)) {
            (void)fprintf(stderr, "FAIL area-revisit choice-alone rejection\n");
            return EXIT_FAILURE;
        }
    }

    for (index = AREA_REVISIT_DESTROYED;
         index < AREA_REVISIT_FIXTURE_COUNT; ++index) {
        game_state travel = fixtures[index];
        const chum_area_visit *after;
        const char *message;
        travel.player_x = 17;
        travel.player_y = 10;
        if (game_move(&travel, 1, 0) == GAME_EVENT_NONE ||
            travel.area_id != 4 ||
            game_move(&travel, -1, 0) == GAME_EVENT_NONE ||
            travel.area_id != 3) {
            (void)fprintf(
                stderr, "FAIL area-revisit fixture=%s leave/re-enter route\n",
                suffixes[index]);
            return EXIT_FAILURE;
        }
        after = game_area_visit(&travel, 3);
        message = game_area_action_message(&travel, inspect);
        if (!after || !message ||
            strcmp(after->id, visits[index]->id) != 0 ||
            after->presentation != visits[index]->presentation ||
            after->population_mask != visits[index]->population_mask ||
            strcmp(message, messages[index]) != 0) {
            (void)fprintf(
                stderr, "FAIL area-revisit fixture=%s re-entry persistence\n",
                suffixes[index]);
            return EXIT_FAILURE;
        }
    }

    for (index = 0; index < 5; ++index) {
        const game_state *fixture =
            &fixtures[capture_fixtures[index]];
        game_state capture;
        uint32_t repeated = 0u;
        game_init(&capture);
        if (!area_revisit_reset_to_brine(&capture))
            return EXIT_FAILURE;
        capture.mission_stage = fixture->mission_stage;
        capture.dialogue_flags = fixture->dialogue_flags;
        capture.dialogue_choice_history =
            fixture->dialogue_choice_history;
        capture.player_x = 7;
        capture.player_y = 4;
        (void)snprintf(
            capture.message, sizeof capture.message, "%s",
            inspect->message);
        if (!accessibility_capture(
                &capture, path, capture_names[index],
                960, 540, &hashes[index]) ||
            !accessibility_render_hash(
                &capture, 960, 540, &repeated) ||
            hashes[index] != repeated) {
            (void)fprintf(
                stderr, "FAIL area-revisit capture=%s deterministic render\n",
                capture_names[index]);
            return EXIT_FAILURE;
        }
        for (other = 0; other < index; ++other)
            if (hashes[index] == hashes[other] ||
                visits[capture_fixtures[index]]->presentation ==
                    visits[capture_fixtures[other]]->presentation) {
                (void)fprintf(
                    stderr, "FAIL area-revisit capture identities\n");
                return EXIT_FAILURE;
            }
    }
    for (index = 0; index < 5; ++index)
        if (hashes[index] != expected_hashes[index]) {
            (void)fprintf(
                stderr,
                "FAIL area-revisit hashes expected="
                "%08x,%08x,%08x,%08x,%08x actual="
                "%08x,%08x,%08x,%08x,%08x\n",
                expected_hashes[0], expected_hashes[1],
                expected_hashes[2], expected_hashes[3],
                expected_hashes[4], hashes[0], hashes[1],
                hashes[2], hashes[3], hashes[4]);
            return EXIT_FAILURE;
        }

    (void)printf(
        "PASS area-revisit visits=6 active=2 aftermath=3 rejections=2 "
        "actors=6 messages=6 transitions=6 roundtrips=6 renders=5 "
        "hashes=%08x,%08x,%08x,%08x,%08x save=v17\n",
        hashes[0], hashes[1], hashes[2], hashes[3], hashes[4]);
    return EXIT_SUCCESS;
}

int release_readiness_test(const char *base_directory)
{
    chum_release_readiness_report report = {0};
    char error[192] = {0};

    if (!chum_release_readiness_test(
            base_directory, CHUM_RELEASE_QUICK_UPDATES,
            &report, error, sizeof error)) {
        (void)fprintf(
            stderr, "FAIL release-readiness: %s\n",
            error[0] != '\0' ? error : "unknown failure");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS release-readiness checks=%08" PRIx32
        " updates=%" PRIu32 " seconds=%" PRIu32
        " world=%" PRIu32 " encounter=%" PRIu32
        " matrix=%" PRIu32 " other=%" PRIu32
        " transitions=%" PRIu32 " roundtrips=%" PRIu32
        " durable=%" PRIu32 " logs=%" PRIu32
        " hash=%08" PRIx32 "\n",
        report.checks, report.updates, report.simulated_seconds,
        report.world_updates, report.encounter_updates,
        report.matrix_updates, report.other_updates,
        report.mode_transitions, report.save_roundtrips,
        report.durable_saves, report.log_records, report.hash);
    return EXIT_SUCCESS;
}

int mixed_mode_soak_test(const char *base_directory)
{
    chum_mixed_mode_soak_report report = {0};
    char error[192] = {0};

    if (!chum_mixed_mode_soak_test(
            base_directory, &report, error, sizeof error)) {
        (void)fprintf(
            stderr, "FAIL mixed-mode-soak: %s\n",
            error[0] != '\0' ? error : "unknown failure");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS mixed-mode-soak updates=%" PRIu32
        " seconds=%" PRIu32 " world=%" PRIu32
        " encounter=%" PRIu32 " matrix=%" PRIu32
        " transitions=%" PRIu32 " sessions=%" PRIu32
        "/%" PRIu32 " quarters=%" PRIu32
        " boundaries=%" PRIu32 "/%" PRIu32 "/%" PRIu32
        " samples=%" PRIu32 " roundtrips=%" PRIu32
        " durable=%" PRIu32 " hours=%" PRIu32
        " phases=%02" PRIx32 " hash=%08" PRIx32 "\n",
        report.updates, report.simulated_seconds,
        report.world_updates, report.encounter_updates,
        report.matrix_updates, report.mode_transitions,
        report.physical_sessions, report.matrix_sessions,
        report.quarter_segments, report.boundary_modes,
        report.boundary_updates, report.boundary_roundtrips,
        report.invariant_samples, report.codec_roundtrips,
        report.durable_saves, report.campaign_hours,
        report.phase_mask, report.hash);
    return EXIT_SUCCESS;
}
