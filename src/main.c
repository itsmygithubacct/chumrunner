#include "game.h"
#include "accessibility.h"
#include "audio.h"
#include "input.h"
#include "localization.h"
#include "release.h"
#include "save_corruption.h"
#include "telemetry.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static kittyts_session terminal_session;
static bool physical_movement_input_selftest(
    int *keyboard_routes, int *controller_routes);
static bool same_world_encounter_input_selftest(
    int *keyboard_routes, int *controller_routes);

static bool event_letter(const kittykb_event *event, char lower)
{
    char upper = (char)(lower - 'a' + 'A');
    return kittykb_event_matches_key(event, (uint32_t)(unsigned char)lower) ||
           kittykb_event_matches_key(event, (uint32_t)(unsigned char)upper);
}

static int selected_terminal_file(const game_state *game)
{
    const chum_crew_member *member;
    int file_id;
    int ordinal = 0;
    if (!game || game->terminal_section != CHUM_TERMINAL_FILES ||
        game->active_crew < 0 || game->active_crew >= CHUM_CREW_COUNT)
        return -1;
    member = &game->crew[game->active_crew];
    for (file_id = 0; file_id < CHUM_MATRIX_FILE_COUNT; ++file_id) {
        if ((member->matrix_file_mask &
             (UINT32_C(1) << (unsigned int)file_id)) == 0u)
            continue;
        if (ordinal++ == game->terminal_cursor) return file_id;
    }
    return -1;
}

static void play_event(
    game_audio *audio, const game_state *game, game_event event)
{
    uint32_t mask = game_audio_mask_for_event(game, event);
    uint32_t cue;
    for (cue = 0u;
         cue < GAME_AUDIO_CUE_COUNT &&
         cue < GAME_AUDIO_EVENT_MASK_BITS;
         ++cue)
        if ((mask & (UINT32_C(1) << cue)) != 0u)
            game_audio_play(audio, (game_audio_cue)cue);
}

static bool init_state_store(kilixstate_store *store, const char *base)
{
    kilixstate_options options;
    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "campaign.save";
    options.max_payload = GAME_SAVE_BYTES;
    options.base_directory = base;
    return kilixstate_store_init(store, &options) == KILIXSTATE_OK;
}

static int selftest(void)
{
    game_state game;
    uint8_t payload[GAME_SAVE_BYTES];
    char error[160];
    uint32_t hash;
    int tick;
    if (!game_genre_selftest(error, sizeof error)) {
        (void)fprintf(stderr, "FAIL genre: %s\n", error);
        return EXIT_FAILURE;
    }
    game_init(&game);
    for (tick = 0; tick < 1200; ++tick) {
        game_autopilot(&game);
        game_update(&game);
        if (!game_validate(&game, error, sizeof error)) {
            (void)fprintf(stderr, "FAIL tick=%d: %s\n", tick, error);
            return EXIT_FAILURE;
        }
    }
    if (game_save_encode(&game, payload) != GAME_SAVE_BYTES) {
        (void)fprintf(stderr, "FAIL: save encoding\n");
        return EXIT_FAILURE;
    }
    hash = kilixstate_crc32(payload, sizeof payload);
    if (hash != GAME_EXPECTED_SELFTEST_CRC) {
        (void)fprintf(stderr,
                      "FAIL selftest hash game=%s expected=%08x actual=%08x\n",
                      GAME_PROFILE.id, GAME_EXPECTED_SELFTEST_CRC, hash);
        return EXIT_FAILURE;
    }
    (void)printf("PASS selftest game=%s ticks=%u steps=%u rep=%d hash=%08x\n",
                 GAME_PROFILE.id, game.tick, game.steps, game.reputation, hash);
    return EXIT_SUCCESS;
}

static int campaign_test(void)
{
    char error[160];
    uint32_t hash = 0u;
    if (!game_campaign_selftest(error, sizeof error, &hash)) {
        (void)fprintf(stderr, "FAIL campaign: %s\n", error);
        return EXIT_FAILURE;
    }
    if (hash != GAME_EXPECTED_CAMPAIGN_CRC) {
        (void)fprintf(stderr,
                      "FAIL campaign hash expected=%08x actual=%08x\n",
                      GAME_EXPECTED_CAMPAIGN_CRC, hash);
        return EXIT_FAILURE;
    }
    (void)printf("PASS campaign game=%s missions=%d ticks=50000 hash=%08x\n",
                 GAME_PROFILE.id, CHUM_MISSION_COUNT, hash);
    return EXIT_SUCCESS;
}

static int campaign_routes_test(void)
{
    char error[192];
    chum_campaign_route_report report = {0};
    if (!game_campaign_route_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL campaign routes: %s\n", error);
        return EXIT_FAILURE;
    }
    if (report.low_hash != GAME_EXPECTED_CAMPAIGN_ROUTE_LOW_CRC ||
        report.median_hash !=
            GAME_EXPECTED_CAMPAIGN_ROUTE_MEDIAN_CRC ||
        report.high_hash != GAME_EXPECTED_CAMPAIGN_ROUTE_HIGH_CRC ||
        report.aggregate_hash !=
            GAME_EXPECTED_CAMPAIGN_ROUTE_AGGREGATE_CRC) {
        (void)fprintf(
            stderr,
            "FAIL campaign route hashes "
            "low=%08x median=%08x high=%08x aggregate=%08x\n",
            report.low_hash, report.median_hash,
            report.high_hash, report.aggregate_hash);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS campaign-routes routes=%d missions=%d "
        "optional=%d/%d/%d total=%d families=%02x/%02x "
        "templates=%06x/%06x "
        "matrix=%d physical=%d endings=%d pairs=%d "
        "roundtrips=%d ticks=%d hashes=%08x/%08x/%08x "
        "aggregate=%08x\n",
        report.routes, report.story_missions,
        report.low_optional_contracts,
        report.median_optional_contracts,
        report.high_optional_contracts,
        report.optional_contracts,
        report.median_family_mask, report.high_family_mask,
        report.median_template_mask, report.high_template_mask,
        report.matrix_optional_contracts,
        report.physical_optional_contracts,
        report.ending_variants, report.deterministic_pairs,
        report.canonical_roundtrips, report.soak_ticks,
        report.low_hash, report.median_hash, report.high_hash,
        report.aggregate_hash);
    return EXIT_SUCCESS;
}

static int campaign_cadence_test(void)
{
    char error[192];
    chum_campaign_cadence_report report = {0};
    if (!game_campaign_cadence_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL campaign cadence: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS campaign-cadence phases=%d boundaries=%d "
        "vendors=%d/%d encounters=%d fares=%d/%d "
        "transactions=%d roundtrips=%d\n",
        report.phases, report.boundary_checks,
        report.vendor_open_checks, report.vendor_closed_checks,
        report.encounter_comparisons, report.transit_fare_checks,
        report.transit_transactions, report.transaction_rechecks,
        report.canonical_roundtrips);
    return EXIT_SUCCESS;
}

static int combat_cadence_test(void)
{
    char error[192];
    chum_combat_cadence_report report = {0};
    if (!game_combat_cadence_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL combat cadence: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS combat-cadence hz=%d phase-ticks=%d idle=%d "
        "deterministic=%d pauses=%d resumes=%d ap-bridge=%d "
        "speeds=%d roundtrips=%d matrix-host=%d matrix-pause=%d "
        "matrix-operator=%d overwatch=%d matrix-spoof=%d dumpshock=%d "
        "matrix-completion=%d matrix-roundtrips=%d\n",
        report.update_hz, report.phase_ticks,
        report.idle_phases, report.deterministic_pairs,
        report.pause_checks, report.resume_checks,
        report.action_point_bridges, report.speed_profiles,
        report.canonical_roundtrips,
        report.matrix_host_phases, report.matrix_pause_checks,
        report.matrix_operator_checks, report.overwatch_checks,
        report.matrix_spoof_checks,
        report.matrix_dumpshocks, report.matrix_completion_checks,
        report.matrix_roundtrips);
    return EXIT_SUCCESS;
}

static int encounter_awareness_test(void)
{
    char error[192];
    chum_encounter_awareness_report report = {0};
    if (!game_encounter_awareness_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL encounter awareness: %s\n", error);
        return EXIT_FAILURE;
    }
    if (report.replay_hash !=
        GAME_EXPECTED_ENCOUNTER_AWARENESS_CRC) {
        (void)fprintf(
            stderr,
            "FAIL encounter awareness hash expected=%08x actual=%08x\n",
            GAME_EXPECTED_ENCOUNTER_AWARENESS_CRC,
            report.replay_hash);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS encounter-awareness ambush=%d preview=%d wake=%d "
        "panic=%d killzones=%d deterministic=%d roundtrips=%d "
        "hash=%08x\n",
        report.ambush_checks, report.preview_checks,
        report.wake_checks, report.panic_checks,
        report.killzone_checks, report.deterministic_replays,
        report.canonical_roundtrips, report.replay_hash);
    return EXIT_SUCCESS;
}

static int physical_movement_test(void)
{
    char error[192];
    chum_physical_movement_report report = {0};
    if (!game_physical_movement_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL physical movement: %s\n", error);
        return EXIT_FAILURE;
    }
    if (!physical_movement_input_selftest(
            &report.keyboard_routes,
            &report.controller_routes)) {
        (void)fprintf(
            stderr,
            "FAIL physical movement: semantic keyboard/controller route\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS physical-movement hz=%d cardinal=%d diagonal=%d "
        "held=%d opposite=%d facing=%d footprint=%d entries=%d "
        "deterministic=%d roundtrips=%d keyboard=%d controller=%d\n",
        report.update_hz, report.cardinal_speed,
        report.diagonal_speed, report.held_input_checks,
        report.opposite_input_checks, report.facing_checks,
        report.footprint_checks, report.cell_entry_checks,
        report.deterministic_pairs, report.canonical_roundtrips,
        report.keyboard_routes, report.controller_routes);
    return EXIT_SUCCESS;
}

static int same_world_encounter_test(void)
{
    char error[192];
    chum_same_world_encounter_report report = {0};
    if (!game_same_world_encounter_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL same-world encounter: %s\n", error);
        return EXIT_FAILURE;
    }
    if (!same_world_encounter_input_selftest(
            &report.keyboard_routes,
            &report.controller_routes)) {
        (void)fprintf(
            stderr,
            "FAIL same-world encounter: semantic keyboard/controller route\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS same-world-encounter hz=%d grid=%dx%d "
        "origin=%d held=%d footprint=%d semantics=%d "
        "interpolation=%d retreats=%d continuity=%d migrations=%d "
        "deterministic=%d roundtrips=%d keyboard=%d controller=%d\n",
        report.update_hz, report.columns, report.rows,
        report.origin_checks, report.held_input_checks,
        report.footprint_checks, report.world_semantic_checks,
        report.interpolation_checks, report.retreat_checks,
        report.continuity_checks, report.migration_checks,
        report.deterministic_pairs, report.canonical_roundtrips,
        report.keyboard_routes, report.controller_routes);
    return EXIT_SUCCESS;
}

static int run_resolution_test(void)
{
    char error[192];
    chum_run_resolution_report report = {0};
    if (!game_run_resolution_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL run resolutions: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS run-resolutions families=%d hotspots=%d optionals=%d "
        "routes=%d outcomes=%d records=%d rejects=%d roundtrips=%d\n",
        report.optional_families,
        report.opportunity_hotspots,
        report.optional_objectives,
        report.extraction_routes,
        report.settlement_outcomes,
        report.distinct_records,
        report.atomic_rejections,
        report.canonical_roundtrips);
    return EXIT_SUCCESS;
}

static int runner_ai_test(void)
{
    char error[192];
    chum_runner_ai_report report = {0};
    if (!game_runner_ai_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL runner AI: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS runner-ai profiles=%d authored=%d generated=%d "
        "behaviors=%d risk=%d retreats=%d deterministic=%d "
        "roundtrips=%d\n",
        report.profiles,
        report.authored_runners,
        report.generated_runners,
        report.distinct_behaviors,
        report.risk_checks,
        report.retreat_checks,
        report.deterministic_replays,
        report.canonical_roundtrips);
    return EXIT_SUCCESS;
}

static int character_sheet_test(void)
{
    char error[192];
    chum_character_sheet_report report = {0};
    if (!game_character_sheet_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL character sheet: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS character-sheet stats=%d explanations=%d "
        "attributes=%d skills=%d previews=%d deltas=%d "
        "locks=%d sections=%d roundtrips=%d\n",
        report.stats,
        report.explanations,
        report.attributes,
        report.skills,
        report.previews,
        report.deltas,
        report.locks,
        report.sections,
        report.roundtrips);
    return EXIT_SUCCESS;
}

static int economy_test(void)
{
    char error[160];
    chum_economy_report report = {0};
    if (!game_economy_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL economy: %s\n", error);
        return EXIT_FAILURE;
    }
    if (report.hash != GAME_EXPECTED_ECONOMY_CRC) {
        (void)fprintf(
            stderr, "FAIL economy hash expected=%08x actual=%08x\n",
            GAME_EXPECTED_ECONOMY_CRC, report.hash);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS economy simulations=%d constrained=%d credits=%d..%d "
        "income=%d expenses=%d payroll=%d/%d/%d upgrades=%d "
        "anti-profit=%d bankruptcy-recoveries=%d hash=%08x\n",
        report.simulations, report.constrained_campaigns,
        report.lowest_credits, report.highest_credits,
        report.income_routes, report.expense_families,
        report.payroll_settlements, report.payroll_paid_runners,
        report.payroll_lapses, report.upgrade_sinks,
        report.anti_profit_cycles, report.bankruptcy_recoveries,
        report.hash);
    return EXIT_SUCCESS;
}

static int store_availability_test(void)
{
    char error[160];
    chum_store_availability_report report = {0};
    if (!game_store_availability_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL store availability: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS store-availability stores=%d classes=%d admitted=%d "
        "district=%d progression=%d qualification=%d contact=%d "
        "faction=%d reputation=%d schedule=%d transaction=%d\n",
        report.stores, report.classes, report.admissions,
        report.district_rejections, report.progression_rejections,
        report.qualification_rejections, report.contact_rejections,
        report.faction_rejections, report.reputation_rejections,
        report.schedule_rejections,
        report.transaction_rechecks);
    return EXIT_SUCCESS;
}

static int acquisition_route_test(void)
{
    char error[160];
    chum_acquisition_route_report report = {0};
    if (!game_acquisition_route_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL acquisition routes: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS acquisition-routes routes=%d purchases=%d prices=%d "
        "social=%d rejected=%d atomic=%d hours=%d favors=%d closures=%d "
        "roundtrips=%d\n",
        report.routes, report.purchases, report.price_points,
        report.social_discounts, report.availability_rejections,
        report.atomic_rejections, report.fulfillment_hours,
        report.faction_favors,
        report.route_closures, report.roundtrips);
    return EXIT_SUCCESS;
}

static int contract_test(void)
{
    char error[160];
    chum_contract_report report = {0};
    if (!game_contract_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL contracts: %s\n", error);
        return EXIT_FAILURE;
    }
    if (!game_contract_world_selftest(error, sizeof error)) {
        (void)fprintf(stderr, "FAIL contract world paths: %s\n", error);
        return EXIT_FAILURE;
    }
    if (report.hash != GAME_EXPECTED_CONTRACT_CRC) {
        (void)fprintf(
            stderr, "FAIL contract hash expected=%08x actual=%08x\n",
            GAME_EXPECTED_CONTRACT_CRC, report.hash);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS contracts generated=%d families=%d templates=%d transitions=%d "
        "rewards=%d..%d hash=%08x\n",
        report.generated, report.playable_families,
        report.playable_templates, report.transitions,
        report.lowest_reward, report.highest_reward, report.hash);
    return EXIT_SUCCESS;
}

static int goal_lifecycle_test(void)
{
    char error[160];
    chum_goal_lifecycle_report report = {0};
    if (!game_goal_lifecycle_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL goal lifecycle: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS goal-lifecycle authored=%d generated=%d hidden=%d "
        "started=%d success=%d failure=%d dialogue=%d "
        "roundtrips=%d save=v17 hash=%08x\n",
        report.authored_goals, report.generated_goals,
        report.hidden_checks, report.started_checks,
        report.success_checks, report.failure_checks,
        report.dialogue_updates, report.canonical_roundtrips,
        report.hash);
    return EXIT_SUCCESS;
}

static int infiltration_test(void)
{
    char error[160];
    if (!game_infiltration_selftest(error, sizeof error)) {
        (void)fprintf(stderr, "FAIL infiltration: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS infiltration routes=5 origins=4 enemy-turns=1000 save=v17\n");
    return EXIT_SUCCESS;
}

static int combat_choice_test(void)
{
    char error[160];
    chum_combat_choice_report report = {0};
    if (!game_combat_choice_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL combat choices: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS combat-choices categories=%d scenarios=%d comparisons=%d "
        "optimal=%d positioning=%d resources=%d collateral=%d "
        "capture=%d ordinary-armor=%d\n",
        report.categories, report.scenarios, report.comparisons,
        report.optimal_winners, report.positioning_checks,
        report.resource_checks, report.collateral_checks,
        report.capture_checks, report.ordinary_armor_checks);
    return EXIT_SUCCESS;
}

static int recovery_economy_test(void)
{
    char error[160];
    chum_recovery_economy_report report = {0};
    if (!game_recovery_economy_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL recovery economy: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS recovery-economy healing=%d stabilization=%d wounds=%d "
        "resource-costs=%d profiles=%d cycles=%d zero-credit=%d "
        "costed=%d static-armor=%d roundtrips=%d\n",
        report.healing_routes, report.stabilization_paths,
        report.persistent_wound_checks, report.resource_cost_checks,
        report.soak_profiles, report.soak_cycles,
        report.zero_credit_recoveries, report.costed_recoveries,
        report.static_armor_checks, report.roundtrips);
    return EXIT_SUCCESS;
}

static int special_test(void)
{
    char error[160];
    if (!game_special_selftest(error, sizeof error)) {
        (void)fprintf(stderr, "FAIL special: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS special cyber-capacity=6 spell-roles=6 shared-routes=4 save=v17\n");
    return EXIT_SUCCESS;
}

static int content_breadth_test(void)
{
    char error[160];
    chum_content_breadth_report report = {0};
    if (!game_content_breadth_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL content breadth: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS content-breadth spells=%d spell-roles=%d "
        "spell-variants=%d hostiles=%d hostile-roles=%d "
        "kinds=%d tactics=%d hostile-variants=%d "
        "run-templates=%d run-families=%d run-variants=%d "
        "approaches=%d routes=%d roundtrips=%d "
        "contacts=%d contact-roles=%d discoveries=%d availability=%d "
        "contact-roundtrips=%d "
        "runners=%d runner-routes=%d hires=%d runner-roundtrips=%d "
        "equipment=%d weapons=%d weapon-roles=%d "
        "armor=%d armor-tradeoffs=%d cyberware=%d "
        "cyberware-effects=%d suppliers=%d "
        "equipment-behaviors=%d equipment-roundtrips=%d "
        "site-kits=%d site-route-types=%d site-routes=%d "
        "site-security-tiers=%d site-roundtrips=%d "
        "turns=%d hash=%08x\n",
        report.spell_records, report.spell_roles,
        report.spell_variants_per_role, report.enemy_records,
        report.enemy_roles, report.enemy_kinds,
        report.enemy_tactics, report.enemy_variants_per_role,
        report.run_templates, report.run_families,
        report.run_variants_per_family, report.run_approaches,
        report.run_routes, report.run_roundtrips,
        report.contact_records, report.contact_roles,
        report.contact_discovery_routes,
        report.contact_availability_routes,
        report.contact_roundtrips,
        report.recruitable_runners, report.recruit_routes,
        report.recruit_hires, report.recruit_roundtrips,
        report.equipment_records, report.weapon_records,
        report.weapon_roles, report.armor_records,
        report.armor_tradeoffs, report.cyberware_records,
        report.cyberware_effects,
        report.equipment_supplier_routes,
        report.equipment_behavior_routes,
        report.equipment_roundtrips,
        report.site_kits, report.site_route_types,
        report.site_route_replays, report.site_security_tiers,
        report.site_roundtrips,
        report.seeded_turns, report.hash);
    return EXIT_SUCCESS;
}

static int special_feedback_test(void)
{
    char error[160];
    chum_special_feedback_report report = {0};
    if (!game_special_feedback_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL special feedback: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS special-feedback spell-states=%d force=%d resistance=%d "
        "drain=%d cyberware=%d cooldown=%d actions=%d "
        "audio=%d semantics=%d "
        "reduced=%d renders=%d\n",
        report.spell_states, report.force_checks,
        report.resistance_checks, report.drain_checks,
        report.cyberware_activations, report.cooldown_states,
        report.action_states,
        report.audio_routes, report.semantic_markers,
        report.reduced_modes, report.render_fixtures);
    return EXIT_SUCCESS;
}

static int matrix_test(void)
{
    char error[160];
    if (!game_matrix_selftest(error, sizeof error)) {
        (void)fprintf(stderr, "FAIL matrix: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS matrix decks=3 programs=12 roles=5 ice=5 objectives=8 "
        "ice-states=30 travel=4 generated=10000 save=v17\n");
    return EXIT_SUCCESS;
}

static int dialogue_test(void)
{
    char error[160];
    if (!game_dialogue_selftest(error, sizeof error)) {
        (void)fprintf(stderr, "FAIL dialogue: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS dialogue story-routes=12 finale-routes=4 conditions=13 "
        "callbacks=8 safehouse=10 compound=reported hidden=transactional "
        "save=v17\n");
    return EXIT_SUCCESS;
}

static int save_boundary_test(void)
{
    char error[160];
    chum_save_boundary_report report = {0};
    if (!game_save_boundary_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL save boundaries: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS save-boundaries modes=%d mission-phases=%d "
        "contract-states=%d alerts=%d trace-stages=%d "
        "transient=%d save=v17\n",
        report.modes, report.mission_phases, report.contract_states,
        report.alert_levels, report.matrix_trace_stages,
        report.transient_fields);
    return EXIT_SUCCESS;
}

static int failure_test(void)
{
    char error[160];
    chum_failure_report report = {0};
    if (!game_failure_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL failure recovery: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS failure-recovery cases=%d combat=%d runs=%d travel=%d "
        "zero-credit-routes=%d roundtrips=%d\n",
        report.cases, report.combat_losses, report.run_failures,
        report.travel_exhaustion, report.zero_credit_routes,
        report.roundtrips);
    return EXIT_SUCCESS;
}

static int archetype_route_test(void)
{
    char error[160];
    chum_archetype_route_report report = {0};
    if (!game_archetype_route_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL archetype routes: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS archetype-routes archetypes=%d tutorials=%d "
        "shared-runs=%d distinct-routes=%d starter-driven=%d "
        "roundtrips=%d\n",
        report.archetypes, report.tutorials, report.shared_runs,
        report.distinct_routes, report.starter_driven_routes,
        report.roundtrips);
    return EXIT_SUCCESS;
}

static int advancement_test(void)
{
    char error[160];
    chum_advancement_report report = {0};
    if (!game_advancement_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL advancement: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS advancement earnings=%d paths=%d purchases=%d "
        "prerequisites=%d caps=%d refunds=%d migrations=%d "
        "roundtrips=%d\n",
        report.earnings, report.upgrade_paths, report.purchases,
        report.prerequisite_checks, report.cap_checks,
        report.refund_checks, report.migrations, report.roundtrips);
    return EXIT_SUCCESS;
}

static int world_topology_test(void)
{
    char error[160];
    chum_world_topology_report report = {0};
    if (!game_world_topology_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL world topology: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS world-topology areas=%d districts=%d public=%d "
        "restricted=%d instances=%d links=%d visited=%d "
        "gate-rejections=%d roundtrips=%d\n",
        report.areas, report.exterior_districts,
        report.public_interiors, report.restricted_interiors,
        report.mission_instances, report.directed_links,
        report.visited_nodes, report.gate_rejections,
        report.roundtrips);
    return EXIT_SUCCESS;
}

static int area_action_test(void)
{
    char error[160];
    chum_area_action_report report = {0};
    if (!game_area_action_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL area actions: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS area-actions areas=%d actions=%d verbs=%d "
        "action-triggers=%d step-triggers=%d fixtures=%d\n",
        report.areas, report.actions, report.verbs,
        report.action_triggers, report.step_triggers,
        report.fixture_executions);
    return EXIT_SUCCESS;
}

static int loyalty_test(void)
{
    char error[160];
    chum_loyalty_report report = {0};
    if (!game_loyalty_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL loyalty: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS loyalty sources=%d cases=%d positive=%d negative=%d "
        "clamps=%d thresholds=%d integrations=%d roundtrips=%d\n",
        report.sources, report.table_cases,
        report.positive_cases, report.negative_cases,
        report.clamp_cases, report.threshold_checks,
        report.integration_paths, report.roundtrips);
    return EXIT_SUCCESS;
}

static int roster_consequence_test(void)
{
    char error[160];
    chum_roster_consequence_report report = {0};
    if (!game_roster_consequence_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL roster consequences: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS roster-consequences states=%d modes=%d transitions=%d "
        "zero-hp=%d recovery-paths=%d access-locks=%d roundtrips=%d\n",
        report.states, report.loss_modes, report.transitions,
        report.zero_hp_cases, report.recovery_paths,
        report.access_locks, report.roundtrips);
    return EXIT_SUCCESS;
}

static int inventory_ownership_test(void)
{
    char error[160];
    chum_inventory_ownership_report report = {0};
    if (!game_inventory_ownership_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL inventory ownership: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS inventory-ownership runners=%d families=%d "
        "capacity-rejections=%d transfers=%d equip-checks=%d "
        "roundtrips=%d save=v17\n",
        report.runners, report.ownership_families,
        report.capacity_rejections, report.transfer_checks,
        report.equip_checks, report.roundtrips);
    return EXIT_SUCCESS;
}

static int stash_lifecycle_test(void)
{
    char error[160];
    chum_stash_lifecycle_report report = {0};
    if (!game_stash_lifecycle_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL stash lifecycle: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS stash-lifecycle domains=%d states=%d preserved=%d "
        "accessible=%d locked=%d transfers=%d protected=%d "
        "migrations=%d roundtrips=%d save=v17\n",
        report.storage_domains, report.lifecycle_states,
        report.ownership_preservations, report.accessible_states,
        report.locked_states, report.transfer_checks,
        report.protected_checks, report.migration_checks,
        report.roundtrips);
    return EXIT_SUCCESS;
}

static bool write_scenario_render(ki_td_soft_renderer *renderer,
                                  const char *base_path,
                                  const char *scenario)
{
    char path[1024];
    int written;
    if (!renderer || !base_path || !scenario) return false;
    written = snprintf(path, sizeof path, "%s.%s.ppm", base_path, scenario);
    if (written < 0 || (size_t)written >= sizeof path) return false;
    return sr_write_ppm(ki_td_soft_canvas(renderer), path);
}

static bool capture_indexed_cinematic(
    ki_td_soft_renderer *renderer, const char *base_path,
    int cinematic_id, const char *expected_id, int page,
    const char *scenario, uint32_t *hash)
{
    game_state game;
    const chum_cinematic *cinematic;
    uint8_t *rgba;
    if (!renderer || !base_path || !expected_id || !scenario || !hash)
        return false;
    game_init(&game);
    if (game_cinematic_start(&game, cinematic_id) !=
            GAME_EVENT_CINEMATIC)
        return false;
    cinematic = game_content_cinematic(game.cinematic_id);
    if (!cinematic || strcmp(cinematic->id, expected_id) != 0 ||
        page < 0 || (size_t)page >= cinematic->caption_count)
        return false;
    game.cinematic_page = page;
    game.cinematic_elapsed_ticks = 60u;
    if (!game_render(renderer, &game)) return false;
    rgba = ki_td_soft_pack_rgba(renderer);
    *hash = kilixstate_crc32(rgba, renderer->rgba_size);
    return write_scenario_render(renderer, base_path, scenario);
}

static int render_test(const char *path)
{
    ki_td_soft_renderer renderer = {0};
    game_state game;
    uint8_t *rgba;
    uint32_t hash;
    uint32_t recoil_hash;
    uint32_t enemy_attack_hash;
    uint32_t melee_hash;
    uint32_t spell_hash;
    uint32_t spell_resist_hash;
    uint32_t spell_reduced_hash;
    uint32_t cyberware_hash;
    uint32_t cooldown_hash;
    uint32_t impact_reaction_hash;
    uint32_t reload_hash;
    uint32_t support_hash;
    uint32_t enemy_defeated_hash;
    uint32_t downed_hash;
    uint32_t world_hash;
    uint32_t world_ambient_hash;
    uint32_t world_occlusion_hash;
    uint32_t world_reduced_hash;
    uint32_t dialogue_hash;
    uint32_t matrix_hash;
    uint32_t brine_hash;
    uint32_t sump_hash;
    uint32_t cinder_hash;
    uint32_t pale_hash;
    uint32_t glassbank_hash;
    uint32_t clinic_hash;
    uint32_t identity_hash;
    uint32_t null_market_landmarks_hash;
    uint32_t null_market_landmarks_encounter_hash;
    uint32_t null_market_ferry_hash;
    uint32_t interlude_hash;
    uint32_t act2_interlude_hash;
    uint32_t new_game_hash;
    uint32_t onboarding_hash;
    uint32_t character_hash;
    uint32_t character_derived_hash;
    uint32_t inventory_hash;
    uint32_t vendor_hash;
    uint32_t services_hash;
    uint32_t safehouse_callback_hash;
    uint32_t terminal_hash;
    if (!path || !ki_td_soft_renderer_init(&renderer, 960, 540))
        return EXIT_FAILURE;
    game_init(&game);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    world_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "world")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    {
        game_state world_variant = game;
        world_variant.tick = 44u;
        if (!game_render(&renderer, &world_variant)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        world_ambient_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "world-ambient")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        world_variant.cinematic_reduced_motion = 1;
        if (!game_render(&renderer, &world_variant)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        world_reduced_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (world_reduced_hash != world_hash) {
            (void)fprintf(
                stderr,
                "FAIL world ambient reduced-motion freeze "
                "%08x/%08x\n",
                world_hash, world_reduced_hash);
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        world_variant = game;
        world_variant.player_x = 7;
        world_variant.player_y = 2;
        world_variant.player_facing = GAME_PLAYER_DOWN;
        if (!game_render(&renderer, &world_variant)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        world_occlusion_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "world-occlusion")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    {
        game_state landmark = game;
        game_state landmark_encounter;
        landmark.player_x = 9;
        landmark.player_y = 4;
        landmark.player_facing = GAME_PLAYER_RIGHT;
        landmark.tick = 0u;
        (void)snprintf(
            landmark.message, sizeof landmark.message,
            "The courier spine marks Null Market's parcel exchange.");
        if (!game_render(&renderer, &landmark)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        null_market_landmarks_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "null-market-landmarks")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }

        landmark_encounter = landmark;
        if (game_begin_encounter(&landmark_encounter) !=
                GAME_EVENT_ENCOUNTER) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        landmark_encounter.active_crew = 0;
        landmark_encounter.target_enemy = 0;
        landmark_encounter.player_x = 9;
        landmark_encounter.player_y = 4;
        landmark_encounter.player_offset_x = 0;
        landmark_encounter.player_offset_y = 0;
        landmark_encounter.crew[0].battle_x = 9;
        landmark_encounter.crew[0].battle_y = 4;
        landmark_encounter.crew[1].battle_x = 7;
        landmark_encounter.crew[1].battle_y = 5;
        landmark_encounter.crew[2].battle_x = 7;
        landmark_encounter.crew[2].battle_y = 7;
        landmark_encounter.enemies[0].x = 12;
        landmark_encounter.enemies[0].y = 4;
        if (landmark_encounter.enemy_count > 1) {
            landmark_encounter.enemies[1].x = 11;
            landmark_encounter.enemies[1].y = 6;
        }
        (void)memset(
            landmark_encounter.encounter_crew_offset_x, 0,
            sizeof landmark_encounter.encounter_crew_offset_x);
        (void)memset(
            landmark_encounter.encounter_crew_offset_y, 0,
            sizeof landmark_encounter.encounter_crew_offset_y);
        (void)memset(
            landmark_encounter.encounter_enemy_offset_x, 0,
            sizeof landmark_encounter.encounter_enemy_offset_x);
        (void)memset(
            landmark_encounter.encounter_enemy_offset_y, 0,
            sizeof landmark_encounter.encounter_enemy_offset_y);
        if (!game_render(&renderer, &landmark_encounter)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        null_market_landmarks_encounter_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path,
                "null-market-landmarks-encounter")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }

        landmark = game;
        landmark.player_x = 16;
        landmark.player_y = 9;
        landmark.player_facing = GAME_PLAYER_UP;
        landmark.tick = 0u;
        (void)snprintf(
            landmark.message, sizeof landmark.message,
            "Exchange rings, ferry waves, and a ready-room shield.");
        if (!game_render(&renderer, &landmark)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        rgba = ki_td_soft_pack_rgba(&renderer);
        null_market_ferry_hash =
            kilixstate_crc32(rgba, renderer.rgba_size);
        if (!write_scenario_render(
                &renderer, path, "null-market-ferry")) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    game_begin_new_game(&game);
    (void)game_new_game_select(&game, 1);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    new_game_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "new-game")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    (void)game_new_game_confirm(&game);
    (void)game_new_game_confirm(&game);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    onboarding_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "onboarding")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    character_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "character")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_open_inventory(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.economy_owner = 0;
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 11;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    inventory_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "inventory")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 1;
    game.player_x = 5;
    game.player_y = 1;
    game.mission_stage = 1;
    game.credits = 240;
    if (game_open_vendor(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_VENDOR) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.economy_section = CHUM_INVENTORY_EQUIPMENT;
    game.economy_cursor = 1;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    vendor_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "vendor")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.crew[0].hp = 55;
    game.credits = 400;
    if (game_open_services(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.economy_owner = 0;
    game.service_cursor = CHUM_SERVICE_DECK_UPGRADE;
    game.service_option = 1;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    services_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "services")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.mission_stage = 3;
    game.cinematic_seen_mask |= UINT32_C(1) << 9u;
    if (game_open_services(&game) == GAME_EVENT_NONE ||
        game_safehouse_callback_pending_runner(&game) != 0 ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    safehouse_callback_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "safehouse-callback")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_matrix_file_acquire(&game, game.active_crew, 6) ==
            GAME_EVENT_NONE ||
        game_open_terminal(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.terminal_section = CHUM_TERMINAL_FILES;
    game.terminal_cursor = 0;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    terminal_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "terminal")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.dialogue_id = CHUM_DIALOGUE_COUNT - 1;
    game.area_id =
        game_content_dialogue(game.dialogue_id)->area_id;
    game.player_x = game_content_area(game.area_id)->entry_x;
    game.player_y = game_content_area(game.area_id)->entry_y;
    game.mission_stage = CHUM_MISSION_COUNT - 1;
    game.mode = GAME_MODE_DIALOGUE;
    game.dialogue_cursor = 3;
    (void)snprintf(
        game.message, sizeof game.message, "%s",
        game_content_dialogue(game.dialogue_id)->prompt);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    dialogue_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "dialogue")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 1;
    game.player_x = 14;
    game.player_y = 7;
    game.mission_id = 1;
    game.mission_phase = 3;
    (void)game_enter_matrix(&game);
    (void)game_move(&game, 1, 0);
    (void)game_move(&game, 1, 0);
    (void)game_move(&game, 1, 0);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    matrix_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "matrix")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 3;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 3;
    game.mission_id = 3;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Nix waits at Relay Six. Recover the suppressed messages.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    brine_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "brine")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 4;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 4;
    game.mission_id = 4;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Edda keeps the cooperative vote open under threat.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    sump_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "sump")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 5;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 5;
    game.mission_id = 5;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Curfew lights climb Cinder Steps behind Finch.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    cinder_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "cinder")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 6;
    game.player_x = 2;
    game.player_y = 10;
    game.mission_stage = 6;
    game.mission_id = 6;
    game.mission_phase = 1;
    (void)snprintf(game.message, sizeof game.message,
                   "Field Order 71 waits behind the Pale Quarter gate.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    pale_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "pale")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 7;
    game.player_x = 17;
    game.player_y = 10;
    game.mission_stage = CHUM_MISSION_COUNT;
    (void)snprintf(game.message, sizeof game.message,
                   "Three outer-vault locks wait across Glassbank.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    glassbank_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "glassbank")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 16;
    game.player_x = 10;
    game.player_y = 6;
    game.mission_stage = 6;
    (void)snprintf(
        game.message, sizeof game.message,
        "Pale Clinic keeps a staffed clean room behind the night window.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    clinic_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "clinic-interior")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    {
        static const int runner_ids[CHUM_CREW_COUNT] = {6, 8, 4};
        static const int archetypes[3] = {18, 30, 33};
        int actor;
        for (actor = 0; actor < CHUM_CREW_COUNT; ++actor) {
            game.crew_runner_ids[actor] = runner_ids[actor];
            game.crew[actor] = game.runner_roster[runner_ids[actor]];
            game.crew[actor].runner_state = CHUM_RUNNER_ACTIVE;
            game.crew[actor].hp = game.crew[actor].max_hp;
            game.crew[actor].battle_x = 8 + actor;
            game.crew[actor].battle_y = 4 + actor;
        }
        game.enemy_count = 3;
        for (actor = 0; actor < game.enemy_count; ++actor) {
            const chum_enemy_archetype *archetype =
                game_content_enemy(archetypes[actor]);
            game.enemies[actor].archetype = archetypes[actor];
            game.enemies[actor].hp = archetype ? archetype->hp : 40;
            game.enemies[actor].max_hp = game.enemies[actor].hp;
            game.enemies[actor].status = CHUM_STATUS_CLEAR;
            game.enemies[actor].surrendered = 0;
            game.enemies[actor].x = 13 + actor;
            game.enemies[actor].y = 4 + actor;
        }
    }
    game.active_crew = 0;
    game.target_enemy = 1;
    game.player_x = game.crew[0].battle_x;
    game.player_y = game.crew[0].battle_y;
    game.encounter_crew_offset_x[1] = 96;
    game.encounter_enemy_offset_y[2] = -96;
    (void)snprintf(
        game.message, sizeof game.message,
        "Runner and hostile silhouettes remain readable in motion.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    identity_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "identity-families")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.mission_stage = 3;
    if (game_cinematic_start(&game, 3) != GAME_EVENT_CINEMATIC) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.cinematic_page =
        (int)game_content_cinematic(3)->caption_count - 1;
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INTERLUDE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    interlude_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "interlude")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.mission_stage = 6;
    if (game_cinematic_start(&game, 6) != GAME_EVENT_CINEMATIC) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.cinematic_page =
        (int)game_content_cinematic(6)->caption_count - 1;
    if (game_cinematic_advance(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_INTERLUDE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    act2_interlude_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "act2-interlude")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = 0;
    game.enemy_attack_actor = -1;
    game.enemy_attack_target = -1;
    game.enemy_attack_damage = 0;
    game.enemies[game.target_enemy].x = 5;
    game.enemies[game.target_enemy].y =
        game.crew[game.active_crew].battle_y;
    if (!game_standard_attack_aim(&game, game.active_crew,
                                  game.target_enemy)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = CHUM_ENEMY_ATTACK_TICKS;
    game.enemy_attack_actor = 0;
    game.enemy_attack_target = game.active_crew;
    game.enemy_attack_damage = 5;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!sr_write_ppm(ki_td_soft_canvas(&renderer), path)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = 0;
    game.enemy_attack_actor = -1;
    game.enemy_attack_target = -1;
    game.enemy_attack_damage = 0;
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) == GAME_EVENT_NONE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    recoil_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "recoil")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.action_points = 1;
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 10;
    game.crew[0].battle_y = 5;
    game.crew[1].battle_x = 8;
    game.crew[1].battle_y = 5;
    game.crew[2].battle_x = 7;
    game.crew[2].battle_y = 5;
    game.crew_posture[1] = CHUM_POSTURE_HOLD;
    game.crew_posture[2] = CHUM_POSTURE_HOLD;
    game.enemies[0].archetype = 0;
    game.enemies[0].x = 14;
    game.enemies[0].y = 5;
    if (game_tactical_action(&game, CHUM_ACTION_COVER) == GAME_EVENT_NONE ||
        game.enemy_attack_ticks != CHUM_ENEMY_ATTACK_TICKS ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    enemy_attack_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "enemy-attack")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_attack_ticks = 0;
    game.enemy_attack_actor = -1;
    game.enemy_attack_target = -1;
    game.crew[0].hp = 0;
    game.crew[0].runner_state = CHUM_RUNNER_INCAPACITATED;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    downed_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "downed")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    if (downed_hash == hash || downed_hash == enemy_attack_hash) {
        (void)fprintf(stderr,
                      "FAIL downed crew pose was not visually distinct\n");
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.action_points = 2;
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 10;
    game.crew[0].battle_y = 5;
    game.enemies[0].x = 11;
    game.enemies[0].y = 5;
    game.enemies[0].hp = 200;
    game.enemies[0].max_hp = 200;
    if (game_tactical_action(&game, CHUM_ACTION_MELEE) !=
            GAME_EVENT_MELEE_HIT ||
        !game_standard_attack_melee_target(&game, NULL)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS - 5;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    melee_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "melee")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 10;
    game.crew[0].battle_y = 5;
    game.enemies[0].x = 13;
    game.enemies[0].y = 5;
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0, 0, 0, 31, 12, 3, 0
    };
    game.flash_ticks = 4;
    (void)snprintf(
        game.message, sizeof game.message,
        "EMBER LANCE: force 31 beats resistance 12; drain 3.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    spell_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "spell")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        CHUM_SPECIAL_RESISTED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0, 0, 0, 14, 21, 3, 0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "EMBER LANCE: resistance 21 holds against force 14; drain 3.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    spell_resist_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "spell-resisted")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SPELL,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0, -1, 2, 27, 0, 2, 0
    };
    game.cinematic_reduced_motion = 1;
    game.accessibility_reduced_flash = 1;
    (void)snprintf(
        game.message, sizeof game.message,
        "MENDER THREAD: force 27 restores condition; drain 2.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    spell_reduced_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "spell-reduced")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_CYBERWARE,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 4,
        0,
        game.target_enemy,
        game.crew[0].cyberware_id,
        game_content_equipment(game.crew[0].cyberware_id)->power,
        0, 0, 0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "REFLEX RIG overclock active; role action augmented.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    cyberware_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "cyberware")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.area_id = 1;
    game.player_x = 14;
    game.player_y = 7;
    game.map_mask |= UINT32_C(1) << 1u;
    if (game_enter_matrix(&game) != GAME_EVENT_MATRIX) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.crew[game.matrix_operator].
        program_cooldown[CHUM_PROGRAM_SPOOF] = 2;
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_COOLDOWN,
        CHUM_SPECIAL_BLOCKED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 4,
        game.matrix_operator,
        -1,
        CHUM_PROGRAM_SPOOF,
        game_content_program(CHUM_PROGRAM_SPOOF)->rating,
        0, 0, 2
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "SPOOF refreshes in 2 turns; choose another active program.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    cooldown_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "cooldown")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 1;
    game.target_enemy = 0;
    game.active_crew = 0;
    game.player_x = 9;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 9;
    game.crew[0].battle_y = 5;
    (void)memset(
        game.encounter_crew_offset_x, 0,
        sizeof game.encounter_crew_offset_x);
    (void)memset(
        game.encounter_crew_offset_y, 0,
        sizeof game.encounter_crew_offset_y);
    (void)memset(
        game.encounter_enemy_offset_x, 0,
        sizeof game.encounter_enemy_offset_x);
    (void)memset(
        game.encounter_enemy_offset_y, 0,
        sizeof game.encounter_enemy_offset_y);
    game.crew[1].battle_x = 7;
    game.crew[1].battle_y = 6;
    game.crew[2].battle_x = 7;
    game.crew[2].battle_y = 4;
    game.enemies[0].x = 13;
    game.enemies[0].y = 5;
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_IMPACT,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        0,
        0,
        game.crew[0].weapon_id,
        11,
        game.enemies[0].armor,
        0,
        0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "Weapon impact forces a readable hostile reaction.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    impact_reaction_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "impact-reaction")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.active_crew = 0;
    game.action_points = 3;
    game.player_x = 9;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 9;
    game.crew[0].battle_y = 5;
    (void)memset(
        game.encounter_crew_offset_x, 0,
        sizeof game.encounter_crew_offset_x);
    (void)memset(
        game.encounter_crew_offset_y, 0,
        sizeof game.encounter_crew_offset_y);
    (void)memset(
        game.encounter_enemy_offset_x, 0,
        sizeof game.encounter_enemy_offset_x);
    (void)memset(
        game.encounter_enemy_offset_y, 0,
        sizeof game.encounter_enemy_offset_y);
    {
        const chum_equipment *weapon =
            game_content_equipment(game.crew[0].weapon_id);
        if (!weapon || weapon->ammo_id < 0 ||
            weapon->ammo_id >= CHUM_AMMO_COUNT) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        game.crew[0].weapon_ammo[game.crew[0].weapon_id] = 0;
        game.crew[0].ammo[weapon->ammo_id] = 3;
    }
    if (game_reload(&game, 0) != GAME_EVENT_CONFIRM ||
        game.special_feedback.kind != CHUM_SPECIAL_FEEDBACK_RELOAD ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    reload_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "reload")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.enemy_count = 2;
    game.target_enemy = -1;
    game.player_x = 8;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.crew[0].battle_x = 8;
    game.crew[0].battle_y = 5;
    game.crew[1].battle_x = 7;
    game.crew[1].battle_y = 7;
    game.crew[2].battle_x = 6;
    game.crew[2].battle_y = 4;
    game.enemies[0].archetype = 5;
    game.enemies[0].x = 9;
    game.enemies[0].y = 3;
    game.enemies[0].hp = game_content_enemy(5)->hp;
    game.enemies[0].max_hp = game_content_enemy(5)->hp;
    game.enemies[1].archetype = 2;
    game.enemies[1].x = 11;
    game.enemies[1].y = 6;
    game.enemies[1].hp = game_content_enemy(2)->hp - 8;
    game.enemies[1].max_hp = game_content_enemy(2)->hp;
    (void)memset(
        game.encounter_crew_offset_x, 0,
        sizeof game.encounter_crew_offset_x);
    (void)memset(
        game.encounter_crew_offset_y, 0,
        sizeof game.encounter_crew_offset_y);
    (void)memset(
        game.encounter_enemy_offset_x, 0,
        sizeof game.encounter_enemy_offset_x);
    (void)memset(
        game.encounter_enemy_offset_y, 0,
        sizeof game.encounter_enemy_offset_y);
    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_SUPPORT,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 5,
        CHUM_CREW_COUNT,
        1,
        -1,
        8,
        0,
        0,
        0
    };
    (void)snprintf(
        game.message, sizeof game.message,
        "Field support restores the wounded guard.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    support_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "support")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game.special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_NONE,
        CHUM_SPECIAL_APPLIED,
        0, -1, -1, -1, 0, 0, 0, 0
    };
    game.enemies[0].hp = 0;
    game.target_enemy = 1;
    (void)snprintf(
        game.message, sizeof game.message,
        "The defeated medic remains spatially readable.");
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    enemy_defeated_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "enemy-defeated")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_open_character(&game) == GAME_EVENT_NONE ||
        game_character_toggle_section(&game) == GAME_EVENT_NONE ||
        game_character_toggle_section(&game) == GAME_EVENT_NONE) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.character_cursor = CHUM_DERIVED_SECURITY;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    character_derived_hash =
        kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(
            &renderer, path, "character-derived")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    if (hash != GAME_EXPECTED_RENDER_CRC ||
        recoil_hash != GAME_EXPECTED_RECOIL_RENDER_CRC ||
        enemy_attack_hash != GAME_EXPECTED_ENEMY_ATTACK_RENDER_CRC ||
        melee_hash != GAME_EXPECTED_MELEE_RENDER_CRC ||
        spell_hash != GAME_EXPECTED_SPELL_RENDER_CRC ||
        spell_resist_hash != GAME_EXPECTED_SPELL_RESIST_RENDER_CRC ||
        spell_reduced_hash != GAME_EXPECTED_SPELL_REDUCED_RENDER_CRC ||
        cyberware_hash != GAME_EXPECTED_CYBERWARE_RENDER_CRC ||
        cooldown_hash != GAME_EXPECTED_COOLDOWN_RENDER_CRC ||
        impact_reaction_hash !=
            GAME_EXPECTED_IMPACT_REACTION_RENDER_CRC ||
        reload_hash != GAME_EXPECTED_RELOAD_RENDER_CRC ||
        support_hash != GAME_EXPECTED_SUPPORT_RENDER_CRC ||
        enemy_defeated_hash !=
            GAME_EXPECTED_ENEMY_DEFEATED_RENDER_CRC ||
        world_hash != GAME_EXPECTED_WORLD_RENDER_CRC ||
        world_ambient_hash !=
            GAME_EXPECTED_WORLD_AMBIENT_RENDER_CRC ||
        world_occlusion_hash !=
            GAME_EXPECTED_WORLD_OCCLUSION_RENDER_CRC ||
        dialogue_hash != GAME_EXPECTED_DIALOGUE_RENDER_CRC ||
        matrix_hash != GAME_EXPECTED_MATRIX_RENDER_CRC ||
        brine_hash != GAME_EXPECTED_BRINE_RENDER_CRC ||
        sump_hash != GAME_EXPECTED_SUMP_RENDER_CRC ||
        cinder_hash != GAME_EXPECTED_CINDER_RENDER_CRC ||
        pale_hash != GAME_EXPECTED_PALE_RENDER_CRC ||
        glassbank_hash != GAME_EXPECTED_GLASSBANK_RENDER_CRC ||
        clinic_hash != GAME_EXPECTED_CLINIC_RENDER_CRC ||
        identity_hash != GAME_EXPECTED_IDENTITY_RENDER_CRC ||
        null_market_landmarks_hash !=
            GAME_EXPECTED_NULL_MARKET_LANDMARKS_RENDER_CRC ||
        null_market_landmarks_encounter_hash !=
            GAME_EXPECTED_NULL_MARKET_LANDMARKS_ENCOUNTER_CRC ||
        null_market_ferry_hash !=
            GAME_EXPECTED_NULL_MARKET_FERRY_RENDER_CRC ||
        interlude_hash != GAME_EXPECTED_INTERLUDE_RENDER_CRC ||
        act2_interlude_hash != GAME_EXPECTED_ACT2_INTERLUDE_RENDER_CRC ||
        new_game_hash != GAME_EXPECTED_NEW_GAME_RENDER_CRC ||
        onboarding_hash != GAME_EXPECTED_ONBOARDING_RENDER_CRC ||
        character_hash != GAME_EXPECTED_CHARACTER_RENDER_CRC ||
        character_derived_hash !=
            GAME_EXPECTED_CHARACTER_DERIVED_RENDER_CRC ||
        inventory_hash != GAME_EXPECTED_INVENTORY_RENDER_CRC ||
        vendor_hash != GAME_EXPECTED_VENDOR_RENDER_CRC ||
        services_hash != GAME_EXPECTED_SERVICES_RENDER_CRC ||
        safehouse_callback_hash !=
            GAME_EXPECTED_SAFEHOUSE_CALLBACK_RENDER_CRC ||
        terminal_hash != GAME_EXPECTED_TERMINAL_RENDER_CRC) {
        (void)fprintf(stderr,
                      "FAIL render hashes game=%s tactical=%08x/%08x "
                      "recoil=%08x/%08x "
                      "enemy-attack=%08x/%08x "
                      "melee=%08x/%08x "
                      "spell=%08x/%08x resist=%08x/%08x "
                      "spell-reduced=%08x/%08x "
                      "cyberware=%08x/%08x cooldown=%08x/%08x "
                      "impact=%08x/%08x reload=%08x/%08x "
                      "support=%08x/%08x defeated=%08x/%08x "
                      "world=%08x/%08x ambient=%08x/%08x "
                      "occlusion=%08x/%08x "
                      "dialogue=%08x/%08x matrix=%08x/%08x "
                      "brine=%08x/%08x sump=%08x/%08x cinder=%08x/%08x "
                      "pale=%08x/%08x glassbank=%08x/%08x "
                      "clinic=%08x/%08x identity=%08x/%08x "
                      "landmarks=%08x/%08x "
                      "landmark-encounter=%08x/%08x "
                      "ferry=%08x/%08x "
                      "interlude=%08x/%08x act2=%08x/%08x "
                      "new-game=%08x/%08x onboarding=%08x/%08x "
                      "character=%08x/%08x derived=%08x/%08x "
                      "inventory=%08x/%08x "
                      "vendor=%08x/%08x services=%08x/%08x "
                      "safehouse-callback=%08x/%08x "
                      "terminal=%08x/%08x\n",
                      GAME_PROFILE.id, GAME_EXPECTED_RENDER_CRC, hash,
                      GAME_EXPECTED_RECOIL_RENDER_CRC, recoil_hash,
                      GAME_EXPECTED_ENEMY_ATTACK_RENDER_CRC,
                      enemy_attack_hash,
                      GAME_EXPECTED_MELEE_RENDER_CRC, melee_hash,
                      GAME_EXPECTED_SPELL_RENDER_CRC, spell_hash,
                      GAME_EXPECTED_SPELL_RESIST_RENDER_CRC,
                      spell_resist_hash,
                      GAME_EXPECTED_SPELL_REDUCED_RENDER_CRC,
                      spell_reduced_hash,
                      GAME_EXPECTED_CYBERWARE_RENDER_CRC,
                      cyberware_hash,
                      GAME_EXPECTED_COOLDOWN_RENDER_CRC,
                      cooldown_hash,
                      GAME_EXPECTED_IMPACT_REACTION_RENDER_CRC,
                      impact_reaction_hash,
                      GAME_EXPECTED_RELOAD_RENDER_CRC, reload_hash,
                      GAME_EXPECTED_SUPPORT_RENDER_CRC, support_hash,
                      GAME_EXPECTED_ENEMY_DEFEATED_RENDER_CRC,
                      enemy_defeated_hash,
                      GAME_EXPECTED_WORLD_RENDER_CRC, world_hash,
                      GAME_EXPECTED_WORLD_AMBIENT_RENDER_CRC,
                      world_ambient_hash,
                      GAME_EXPECTED_WORLD_OCCLUSION_RENDER_CRC,
                      world_occlusion_hash,
                      GAME_EXPECTED_DIALOGUE_RENDER_CRC, dialogue_hash,
                      GAME_EXPECTED_MATRIX_RENDER_CRC, matrix_hash,
                      GAME_EXPECTED_BRINE_RENDER_CRC, brine_hash,
                      GAME_EXPECTED_SUMP_RENDER_CRC, sump_hash,
                      GAME_EXPECTED_CINDER_RENDER_CRC, cinder_hash,
                      GAME_EXPECTED_PALE_RENDER_CRC, pale_hash,
                      GAME_EXPECTED_GLASSBANK_RENDER_CRC, glassbank_hash,
                      GAME_EXPECTED_CLINIC_RENDER_CRC, clinic_hash,
                      GAME_EXPECTED_IDENTITY_RENDER_CRC, identity_hash,
                      GAME_EXPECTED_NULL_MARKET_LANDMARKS_RENDER_CRC,
                      null_market_landmarks_hash,
                      GAME_EXPECTED_NULL_MARKET_LANDMARKS_ENCOUNTER_CRC,
                      null_market_landmarks_encounter_hash,
                      GAME_EXPECTED_NULL_MARKET_FERRY_RENDER_CRC,
                      null_market_ferry_hash,
                      GAME_EXPECTED_INTERLUDE_RENDER_CRC, interlude_hash,
                      GAME_EXPECTED_ACT2_INTERLUDE_RENDER_CRC,
                      act2_interlude_hash,
                      GAME_EXPECTED_NEW_GAME_RENDER_CRC, new_game_hash,
                      GAME_EXPECTED_ONBOARDING_RENDER_CRC, onboarding_hash,
                      GAME_EXPECTED_CHARACTER_RENDER_CRC, character_hash,
                      GAME_EXPECTED_CHARACTER_DERIVED_RENDER_CRC,
                      character_derived_hash,
                      GAME_EXPECTED_INVENTORY_RENDER_CRC, inventory_hash,
                      GAME_EXPECTED_VENDOR_RENDER_CRC, vendor_hash,
                      GAME_EXPECTED_SERVICES_RENDER_CRC, services_hash,
                      GAME_EXPECTED_SAFEHOUSE_CALLBACK_RENDER_CRC,
                      safehouse_callback_hash,
                      GAME_EXPECTED_TERMINAL_RENDER_CRC, terminal_hash);
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    (void)printf("PASS render game=%s size=%dx%d tactical=%08x "
                 "recoil=%08x enemy-attack=%08x downed=%08x "
                 "melee=%08x "
                 "spell=%08x resist=%08x spell-reduced=%08x "
                 "cyberware=%08x cooldown=%08x "
                 "impact=%08x reload=%08x support=%08x defeated=%08x "
                 "world=%08x ambient=%08x occlusion=%08x "
                 "dialogue=%08x matrix=%08x "
                 "brine=%08x sump=%08x cinder=%08x pale=%08x "
                 "glassbank=%08x "
                 "clinic=%08x identity=%08x "
                 "landmarks=%08x landmark-encounter=%08x ferry=%08x "
                 "interlude=%08x act2=%08x new-game=%08x "
                 "onboarding=%08x character=%08x derived=%08x "
                 "inventory=%08x "
                 "vendor=%08x services=%08x safehouse-callback=%08x "
                 "terminal=%08x file=%s\n",
                 GAME_PROFILE.id, renderer.width, renderer.height, hash,
                 recoil_hash, enemy_attack_hash, downed_hash,
                 melee_hash,
                 spell_hash, spell_resist_hash, spell_reduced_hash,
                 cyberware_hash, cooldown_hash,
                 impact_reaction_hash, reload_hash, support_hash,
                 enemy_defeated_hash,
                 world_hash, world_ambient_hash, world_occlusion_hash,
                 dialogue_hash, matrix_hash,
                 brine_hash,
                 sump_hash, cinder_hash, pale_hash, glassbank_hash,
                 clinic_hash, identity_hash,
                 null_market_landmarks_hash,
                 null_market_landmarks_encounter_hash,
                 null_market_ferry_hash,
                 interlude_hash,
                 act2_interlude_hash, new_game_hash,
                 onboarding_hash, character_hash,
                 character_derived_hash, inventory_hash,
                 vendor_hash, services_hash, safehouse_callback_hash,
                 terminal_hash, path);
    ki_td_soft_renderer_destroy(&renderer);
    return EXIT_SUCCESS;
}

static bool capture_physical_actor_fixture(
    ki_td_soft_renderer *renderer, const char *path,
    const char *scenario, game_state *game, uint32_t *hash)
{
    uint8_t *rgba;
    if (!renderer || !path || !scenario || !game || !hash ||
        !game_render(renderer, game))
        return false;
    rgba = ki_td_soft_pack_rgba(renderer);
    if (!rgba) return false;
    *hash = kilixstate_crc32(rgba, renderer->rgba_size);
    return write_scenario_render(renderer, path, scenario);
}

static int physical_actor_test(const char *path)
{
    static const char *const direction_scenarios[4] = {
        "physical-direction-down",
        "physical-direction-left",
        "physical-direction-right",
        "physical-direction-up"
    };
    static const char *const runner_scenarios[4] = {
        "physical-runners-a",
        "physical-runners-b",
        "physical-runners-c",
        "physical-runners-d"
    };
    static const char *const hostile_scenarios[4] = {
        "physical-hostiles-a",
        "physical-hostiles-b",
        "physical-hostiles-c",
        "physical-hostiles-d"
    };
    static const int runner_groups[4][CHUM_CREW_COUNT] = {
        {0, 1, 2},
        {3, 4, 5},
        {6, 7, 8},
        {9, 3, 7}
    };
    static const int hostile_archetypes[CHUM_ENEMY_ROLE_COUNT] = {
        0, 1, 2, 3, 4, 5, 18, 21, 24, 27, 30, 33
    };
    static const uint32_t expected[13] = {
        GAME_EXPECTED_ACTOR_DIRECTION_DOWN_CRC,
        GAME_EXPECTED_ACTOR_DIRECTION_LEFT_CRC,
        GAME_EXPECTED_ACTOR_DIRECTION_RIGHT_CRC,
        GAME_EXPECTED_ACTOR_DIRECTION_UP_CRC,
        GAME_EXPECTED_RUNNER_CATALOG_A_CRC,
        GAME_EXPECTED_RUNNER_CATALOG_B_CRC,
        GAME_EXPECTED_RUNNER_CATALOG_C_CRC,
        GAME_EXPECTED_RUNNER_CATALOG_D_CRC,
        GAME_EXPECTED_HOSTILE_CATALOG_A_CRC,
        GAME_EXPECTED_HOSTILE_CATALOG_B_CRC,
        GAME_EXPECTED_HOSTILE_CATALOG_C_CRC,
        GAME_EXPECTED_HOSTILE_CATALOG_D_CRC,
        GAME_EXPECTED_MARA_ACTOR_CRC
    };
    ki_td_soft_renderer renderer = {0};
    uint32_t hashes[13] = {0};
    game_state game;
    int fixture;
    if (!path || !ki_td_soft_renderer_init(&renderer, 960, 540))
        return EXIT_FAILURE;

    for (fixture = 0; fixture < 4; ++fixture) {
        game_init(&game);
        game.player_x = 9;
        game.player_y = 4;
        game.player_facing = (game_player_facing)fixture;
        game.walk_ticks = 6u;
        game.walk_phase = (uint32_t)(unsigned int)(fixture * 3);
        (void)snprintf(
            game.message, sizeof game.message,
            "The crew keeps one readable heading through the route.");
        if (!capture_physical_actor_fixture(
                &renderer, path, direction_scenarios[fixture],
                &game, &hashes[fixture])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    for (fixture = 0; fixture < 4; ++fixture) {
        int actor;
        game_init(&game);
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        game.active_crew = 0;
        game.enemy_count = 1;
        game.target_enemy = 0;
        game.player_x = 7;
        game.player_y = 4;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        game.player_facing =
            (game_player_facing)(fixture % 4);
        game.walk_phase = (uint32_t)(unsigned int)(fixture * 3);
        (void)memset(
            game.encounter_crew_offset_x, 0,
            sizeof game.encounter_crew_offset_x);
        (void)memset(
            game.encounter_crew_offset_y, 0,
            sizeof game.encounter_crew_offset_y);
        (void)memset(
            game.encounter_enemy_offset_x, 0,
            sizeof game.encounter_enemy_offset_x);
        (void)memset(
            game.encounter_enemy_offset_y, 0,
            sizeof game.encounter_enemy_offset_y);
        for (actor = 0; actor < CHUM_CREW_COUNT; ++actor) {
            int runner_id = runner_groups[fixture][actor];
            game.crew_runner_ids[actor] = runner_id;
            game.crew[actor] = game.runner_roster[runner_id];
            game.crew[actor].runner_state = CHUM_RUNNER_ACTIVE;
            game.crew[actor].hp = game.crew[actor].max_hp;
            game.crew[actor].battle_x = 7 + actor * 2;
            game.crew[actor].battle_y = 4 + actor * 2;
        }
        game.enemies[0].archetype = 0;
        game.enemies[0].hp = game_content_enemy(0)->hp;
        game.enemies[0].max_hp = game.enemies[0].hp;
        game.enemies[0].status = CHUM_STATUS_CLEAR;
        game.enemies[0].surrendered = 0;
        game.enemies[0].x = 14;
        game.enemies[0].y = 5;
        game.encounter_crew_offset_x[1] = -96;
        game.encounter_crew_offset_y[2] = 96;
        game.standard_aim_actor = 0;
        game.standard_aim_target = 0;
        (void)snprintf(
            game.message, sizeof game.message,
            "Every recruited runner keeps a distinct native silhouette.");
        if (!capture_physical_actor_fixture(
                &renderer, path, runner_scenarios[fixture],
                &game, &hashes[4 + fixture])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    for (fixture = 0; fixture < 4; ++fixture) {
        int actor;
        game_init(&game);
        if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        game.active_crew = 0;
        game.enemy_count = CHUM_ENEMY_MAX;
        game.target_enemy = 0;
        game.player_x = 6;
        game.player_y = 5;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        game.crew[0].battle_x = 6;
        game.crew[0].battle_y = 5;
        game.crew[1].battle_x = 5;
        game.crew[1].battle_y = 7;
        game.crew[2].battle_x = 5;
        game.crew[2].battle_y = 3;
        (void)memset(
            game.encounter_crew_offset_x, 0,
            sizeof game.encounter_crew_offset_x);
        (void)memset(
            game.encounter_crew_offset_y, 0,
            sizeof game.encounter_crew_offset_y);
        (void)memset(
            game.encounter_enemy_offset_x, 0,
            sizeof game.encounter_enemy_offset_x);
        (void)memset(
            game.encounter_enemy_offset_y, 0,
            sizeof game.encounter_enemy_offset_y);
        for (actor = 0; actor < CHUM_ENEMY_MAX; ++actor) {
            int archetype_id =
                hostile_archetypes[fixture * CHUM_ENEMY_MAX + actor];
            const chum_enemy_archetype *archetype =
                game_content_enemy(archetype_id);
            game.enemies[actor].archetype = archetype_id;
            game.enemies[actor].hp = archetype ? archetype->hp : 40;
            game.enemies[actor].max_hp = game.enemies[actor].hp;
            game.enemies[actor].status = CHUM_STATUS_CLEAR;
            game.enemies[actor].surrendered = 0;
            game.enemies[actor].x = 8 + actor;
            game.enemies[actor].y = 3 + actor * 2;
        }
        game.enemy_attack_ticks = 0;
        game.enemy_attack_actor = -1;
        game.enemy_attack_target = -1;
        game.special_feedback = (chum_special_feedback){
            CHUM_SPECIAL_FEEDBACK_NONE,
            CHUM_SPECIAL_APPLIED,
            0, -1, -1, -1, 0, 0, 0, 0
        };
        if (fixture == 0) {
            game.special_feedback = (chum_special_feedback){
                CHUM_SPECIAL_FEEDBACK_SUPPORT,
                CHUM_SPECIAL_APPLIED,
                CHUM_SPECIAL_FEEDBACK_TICKS - 5,
                CHUM_CREW_COUNT + 1, 2, -1, 8, 0, 0, 0
            };
            game.enemy_attack_ticks = CHUM_ENEMY_ATTACK_TICKS;
            game.enemy_attack_actor = 0;
            game.enemy_attack_target = 0;
        } else if (fixture == 1) {
            game.special_feedback = (chum_special_feedback){
                CHUM_SPECIAL_FEEDBACK_IMPACT,
                CHUM_SPECIAL_APPLIED,
                CHUM_SPECIAL_FEEDBACK_TICKS - 5,
                0, 1, game.crew[0].weapon_id, 11,
                game.enemies[1].armor, 0, 0
            };
            game.encounter_enemy_offset_x[0] = 96;
            game.encounter_enemy_offset_y[2] = -96;
        } else if (fixture == 2) {
            game.enemies[0].status = CHUM_STATUS_JAMMED;
            game.enemies[1].hp = 0;
            game.enemy_attack_ticks = 2;
            game.enemy_attack_actor = 2;
            game.enemy_attack_target = 0;
        } else {
            game.special_feedback = (chum_special_feedback){
                CHUM_SPECIAL_FEEDBACK_RELOAD,
                CHUM_SPECIAL_APPLIED,
                CHUM_SPECIAL_FEEDBACK_TICKS - 5,
                CHUM_CREW_COUNT, -1, -1, 3, 0, 0, 0
            };
            game.encounter_enemy_offset_x[1] = -96;
            game.encounter_enemy_offset_y[2] = 96;
        }
        (void)snprintf(
            game.message, sizeof game.message,
            "Every hostile behavior family keeps a distinct native body.");
        if (!capture_physical_actor_fixture(
                &renderer, path, hostile_scenarios[fixture],
                &game, &hashes[8 + fixture])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    game_init(&game);
    game.area_id = 8;
    game.player_x = 10;
    game.player_y = 7;
    game.player_facing = GAME_PLAYER_UP;
    (void)snprintf(
        game.message, sizeof game.message,
        "Mara keeps the same ledger coat beside her wall map.");
    if (!capture_physical_actor_fixture(
            &renderer, path, "physical-mara",
            &game, &hashes[12])) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    for (fixture = 0; fixture < 13; ++fixture)
        if (hashes[fixture] != expected[fixture]) {
            (void)fprintf(
                stderr,
                "FAIL physical-actors "
                "down=%08x left=%08x right=%08x up=%08x "
                "runners=%08x/%08x/%08x/%08x "
                "hostiles=%08x/%08x/%08x/%08x mara=%08x\n",
                hashes[0], hashes[1], hashes[2], hashes[3],
                hashes[4], hashes[5], hashes[6], hashes[7],
                hashes[8], hashes[9], hashes[10], hashes[11],
                hashes[12]);
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    (void)printf(
        "PASS physical-actors runners=10 principal=1 hostiles=12 "
        "directions=4 states=9 renders=13 "
        "down=%08x left=%08x right=%08x up=%08x "
        "runner-a=%08x runner-b=%08x runner-c=%08x runner-d=%08x "
        "hostile-a=%08x hostile-b=%08x hostile-c=%08x hostile-d=%08x "
        "mara=%08x\n",
        hashes[0], hashes[1], hashes[2], hashes[3],
        hashes[4], hashes[5], hashes[6], hashes[7],
        hashes[8], hashes[9], hashes[10], hashes[11], hashes[12]);
    ki_td_soft_renderer_destroy(&renderer);
    return EXIT_SUCCESS;
}

static void print_district_landmark_hashes(
    FILE *stream, const char *result, const uint32_t *hashes,
    uint32_t aggregate)
{
    int index;
    (void)fprintf(
        stream,
        "%s district-landmarks areas=30 exterior=14 residents=8 "
        "stories=4 renders=57 area-crcs=",
        result);
    for (index = 0; index < 30; ++index)
        (void)fprintf(
            stream, "%s%08x", index == 0 ? "" : ",", hashes[index]);
    (void)fprintf(stream, " exterior-crcs=");
    for (index = 0; index < 14; ++index)
        (void)fprintf(
            stream, "%s%08x", index == 0 ? "" : ",",
            hashes[30 + index]);
    (void)fprintf(stream, " resident-crcs=");
    for (index = 0; index < 8; ++index)
        (void)fprintf(
            stream, "%s%08x", index == 0 ? "" : ",",
            hashes[44 + index]);
    (void)fprintf(stream, " story-crcs=");
    for (index = 0; index < 4; ++index)
        (void)fprintf(
            stream, "%s%08x", index == 0 ? "" : ",",
            hashes[52 + index]);
    (void)fprintf(
        stream, " reduced=%08x aggregate=%08x\n",
        hashes[56], aggregate);
}

static int district_landmarks_test(const char *path)
{
    static const int area_positions[CHUM_AREA_COUNT][2] = {
        {6, 4}, {6, 3}, {6, 3}, {6, 3}, {6, 3},
        {6, 3}, {6, 3}, {9, 3}, {6, 5}, {6, 4},
        {6, 4}, {5, 4}, {6, 4}, {7, 4}, {8, 4},
        {9, 4}, {5, 4}, {6, 4}, {7, 4}, {8, 4},
        {8, 4}, {5, 4}, {6, 4}, {7, 4}, {8, 4},
        {9, 4}, {5, 4}, {6, 4}, {7, 4}, {8, 4}
    };
    static const int exterior_positions[14][2] = {
        {7, 4}, {5, 7}, {6, 4}, {9, 7}, {11, 3},
        {5, 4}, {11, 3}, {6, 4}, {9, 3}, {5, 4},
        {9, 3}, {5, 4}, {6, 3}, {5, 4}
    };
    static const int resident_positions[CHUM_DISTRICT_COUNT][2] = {
        {3, 8}, {9, 7}, {7, 5}, {6, 6},
        {6, 6}, {12, 6}, {12, 6}, {12, 6}
    };
    static const int story_areas[4] = {13, 14, 11, 12};
    static const int story_positions[4][2] = {
        {12, 5}, {14, 5}, {12, 5}, {14, 5}
    };
    static const uint32_t expected[57] = {
        UINT32_C(0x0389f0aa), UINT32_C(0x3b5e93f7),
        UINT32_C(0x18d3fe51), UINT32_C(0xd6d87bb8),
        UINT32_C(0xa73431e2), UINT32_C(0xeb84820a),
        UINT32_C(0x1469f1ac), UINT32_C(0x190cf71c),
        UINT32_C(0x7eb307ec), UINT32_C(0xa62710a8),
        UINT32_C(0x26401945), UINT32_C(0x1b88168a),
        UINT32_C(0xad8c7b77), UINT32_C(0xf2342e89),
        UINT32_C(0x1fa2d78f), UINT32_C(0x6cc23749),
        UINT32_C(0x448e1ab5), UINT32_C(0x0261aa8a),
        UINT32_C(0x1398ea51), UINT32_C(0x7c891dab),
        UINT32_C(0xabe92cda), UINT32_C(0x7833ce37),
        UINT32_C(0x1a0a658a), UINT32_C(0x8a74abf1),
        UINT32_C(0x75f6bb20), UINT32_C(0xada718e9),
        UINT32_C(0x11f2cb4c), UINT32_C(0x5de027dc),
        UINT32_C(0x190edf23), UINT32_C(0x28666618),
        UINT32_C(0xf5a0cd67), UINT32_C(0xb7d56a00),
        UINT32_C(0xf5340290), UINT32_C(0xde3cd0bd),
        UINT32_C(0xf155e3f3), UINT32_C(0x816b67ca),
        UINT32_C(0x40d508f8), UINT32_C(0x368b3395),
        UINT32_C(0xce496d88), UINT32_C(0x977cf288),
        UINT32_C(0xc90283f8), UINT32_C(0x85ca9e97),
        UINT32_C(0x9930e572), UINT32_C(0x5c5aea5d),
        UINT32_C(0xbc63e71c), UINT32_C(0x7bb936cc),
        UINT32_C(0xf30c56de), UINT32_C(0x35afffb0),
        UINT32_C(0x3ce1e327), UINT32_C(0xfdea896c),
        UINT32_C(0x67599a1c), UINT32_C(0xe4b4521a),
        UINT32_C(0xabf51f57), UINT32_C(0xfaa902fa),
        UINT32_C(0xb8b400c7), UINT32_C(0x8469b655),
        UINT32_C(0x3b5e93f7)
    };
    ki_td_soft_renderer renderer = {0};
    uint32_t hashes[57] = {0};
    uint32_t aggregate;
    game_state game;
    char scenario[64];
    int fixture;
    int other;
    if (!path || !ki_td_soft_renderer_init(&renderer, 960, 540))
        return EXIT_FAILURE;

    for (fixture = 0; fixture < CHUM_AREA_COUNT; ++fixture) {
        const chum_area *area = game_content_area(fixture);
        game_init(&game);
        game.area_id = fixture;
        game.player_x = area_positions[fixture][0];
        game.player_y = area_positions[fixture][1];
        game.player_facing = GAME_PLAYER_DOWN;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        game.tick = 0u;
        if (!area) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        (void)snprintf(
            game.message, sizeof game.message, "%s", area->name);
        (void)snprintf(
            scenario, sizeof scenario,
            "landmark-area-%02d", fixture);
        if (!capture_physical_actor_fixture(
                &renderer, path, scenario, &game, &hashes[fixture])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    for (fixture = 0; fixture < 14; ++fixture) {
        int area_index = fixture / 2 + 1;
        const chum_area *area = game_content_area(area_index);
        game_init(&game);
        game.area_id = area_index;
        game.player_x = exterior_positions[fixture][0];
        game.player_y = exterior_positions[fixture][1];
        game.player_facing = GAME_PLAYER_DOWN;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        game.tick = 0u;
        if (!area) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        (void)snprintf(
            game.message, sizeof game.message, "%s", area->name);
        (void)snprintf(
            scenario, sizeof scenario,
            "landmark-exterior-%02d", fixture);
        if (!capture_physical_actor_fixture(
                &renderer, path, scenario, &game,
                &hashes[30 + fixture])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    for (fixture = 0; fixture < CHUM_DISTRICT_COUNT; ++fixture) {
        const chum_area *area = game_content_area(fixture);
        game_init(&game);
        game.area_id = fixture;
        game.player_x = resident_positions[fixture][0];
        game.player_y = resident_positions[fixture][1];
        game.player_facing = GAME_PLAYER_DOWN;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        game.tick = 16u;
        if (!area) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        (void)snprintf(
            game.message, sizeof game.message, "%s", area->name);
        (void)snprintf(
            scenario, sizeof scenario,
            "landmark-resident-%02d", fixture);
        if (!capture_physical_actor_fixture(
                &renderer, path, scenario, &game,
                &hashes[44 + fixture])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    for (fixture = 0; fixture < 4; ++fixture) {
        int area_index = story_areas[fixture];
        const chum_area *area = game_content_area(area_index);
        game_init(&game);
        game.area_id = area_index;
        game.player_x = story_positions[fixture][0];
        game.player_y = story_positions[fixture][1];
        game.player_facing = GAME_PLAYER_DOWN;
        game.player_offset_x = 0;
        game.player_offset_y = 0;
        game.tick = 0u;
        if (!area) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        (void)snprintf(
            game.message, sizeof game.message, "%s", area->name);
        (void)snprintf(
            scenario, sizeof scenario,
            "landmark-story-%02d", fixture);
        if (!capture_physical_actor_fixture(
                &renderer, path, scenario, &game,
                &hashes[52 + fixture])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    game_init(&game);
    game.area_id = 1;
    game.player_x = area_positions[1][0];
    game.player_y = area_positions[1][1];
    game.player_facing = GAME_PLAYER_DOWN;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    game.tick = 44u;
    game.cinematic_reduced_motion = 1;
    (void)snprintf(
        game.message, sizeof game.message, "%s",
        game_content_area(1)->name);
    if (!capture_physical_actor_fixture(
            &renderer, path, "landmark-reduced",
            &game, &hashes[56])) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    for (fixture = 0; fixture < 56; ++fixture)
        for (other = fixture + 1; other < 56; ++other)
            if (hashes[fixture] == hashes[other]) {
                (void)fprintf(
                    stderr,
                    "FAIL district-landmarks duplicate=%d/%d:%08x\n",
                    fixture, other, hashes[fixture]);
                ki_td_soft_renderer_destroy(&renderer);
                return EXIT_FAILURE;
            }
    if (hashes[56] != hashes[1]) {
        (void)fprintf(
            stderr,
            "FAIL district-landmarks reduced=%08x/%08x\n",
            hashes[1], hashes[56]);
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    aggregate = kilixstate_crc32(
        (const uint8_t *)hashes, sizeof hashes);
    for (fixture = 0; fixture < 57; ++fixture)
        if (hashes[fixture] != expected[fixture]) {
            print_district_landmark_hashes(
                stderr, "FAIL", hashes, aggregate);
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    print_district_landmark_hashes(
        stdout, "PASS", hashes, aggregate);
    ki_td_soft_renderer_destroy(&renderer);
    return EXIT_SUCCESS;
}

static bool prepare_mission_site_fixture(
    game_state *game, int mission_id, int part)
{
    static const int positions[CHUM_MISSION_COUNT][3][2] = {
        {{12, 9}, {7, 3}, {16, 1}},
        {{12, 9}, {12, 7}, {16, 10}},
        {{15, 9}, {8, 5}, {16, 1}},
        {{14, 8}, {6, 6}, {16, 9}},
        {{16, 9}, {8, 5}, {16, 9}},
        {{14, 8}, {6, 6}, {16, 9}},
        {{13, 8}, {6, 6}, {16, 6}},
        {{14, 9}, {12, 7}, {16, 10}},
        {{13, 8}, {15, 3}, {16, 9}},
        {{13, 8}, {6, 6}, {16, 6}},
        {{15, 8}, {13, 3}, {16, 6}},
        {{13, 8}, {6, 6}, {16, 6}}
    };
    const chum_mission *mission;
    const chum_site_kit *site_kit;
    if (!game || mission_id < 0 ||
        mission_id >= CHUM_MISSION_COUNT ||
        part < 0 || part >= 3)
        return false;
    mission = game_content_mission(mission_id);
    site_kit = game_content_site_kit(mission_id);
    if (!mission || !site_kit ||
        site_kit->mission_id != mission_id ||
        site_kit->battlefield_id != mission_id)
        return false;
    game_init(game);
    game->map_mask =
        (UINT32_C(1) << CHUM_AREA_COUNT) - UINT32_C(1);
    game->mission_stage = mission_id;
    game->mission_id = mission_id;
    game->mission_phase = 2;
    game->area_id = mission->target_area;
    game->player_x = positions[mission_id][part][0];
    game->player_y = positions[mission_id][part][1];
    game->player_facing = GAME_PLAYER_DOWN;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    game->tick = 0u;
    return game_contract_begin_story(game, mission_id);
}

static bool prepare_mission_site_instance_fixture(
    game_state *game, int part)
{
    static const int positions[3][2] = {
        {9, 6}, {7, 3}, {14, 8}
    };
    if (!game || part < 0 || part >= 3 ||
        !prepare_mission_site_fixture(game, 2, part))
        return false;
    game->area_id = 10;
    game->player_x = positions[part][0];
    game->player_y = positions[part][1];
    return true;
}

static void print_mission_site_hashes(
    FILE *stream, const char *result, const uint32_t *hashes,
    uint32_t aggregate)
{
    int index;
    (void)fprintf(
        stream,
        "%s mission-sites missions=12 parts=3 world-renders=36 "
        "encounter-renders=12 instance-renders=4 renders=52 "
        "world-crcs=",
        result);
    for (index = 0; index < 36; ++index)
        (void)fprintf(
            stream, "%s%08x", index == 0 ? "" : ",",
            hashes[index]);
    (void)fprintf(stream, " encounter-crcs=");
    for (index = 0; index < CHUM_MISSION_COUNT; ++index)
        (void)fprintf(
            stream, "%s%08x", index == 0 ? "" : ",",
            hashes[36 + index]);
    (void)fprintf(stream, " instance-crcs=");
    for (index = 0; index < 4; ++index)
        (void)fprintf(
            stream, "%s%08x", index == 0 ? "" : ",",
            hashes[48 + index]);
    (void)fprintf(stream, " aggregate=%08x\n", aggregate);
}

static int mission_sites_test(const char *path)
{
    static const char *const part_names[3] = {
        "objective", "security", "extraction"
    };
    static const uint32_t expected[52] = {
        UINT32_C(0xacc98d98), UINT32_C(0xdc5a8acf),
        UINT32_C(0xc1b6ced9), UINT32_C(0x0f0998f6),
        UINT32_C(0xdc0ad9ff), UINT32_C(0x714b19b2),
        UINT32_C(0x4d2fbbe6), UINT32_C(0xf185e2fe),
        UINT32_C(0xc33424f4), UINT32_C(0xddc8df8f),
        UINT32_C(0x0f2e1974), UINT32_C(0xb00a6b25),
        UINT32_C(0xb0b200ee), UINT32_C(0x354dd67c),
        UINT32_C(0x8a662d97), UINT32_C(0xa646dfa3),
        UINT32_C(0x06dab600), UINT32_C(0x62909ed2),
        UINT32_C(0x715baa8c), UINT32_C(0xd0fa9ce5),
        UINT32_C(0x71428e05), UINT32_C(0x169b6ea3),
        UINT32_C(0x2308cd0c), UINT32_C(0xe8df15fe),
        UINT32_C(0x05c758ea), UINT32_C(0xc44566ca),
        UINT32_C(0xa3693c38), UINT32_C(0x0845aa7f),
        UINT32_C(0xd6769842), UINT32_C(0x0f462871),
        UINT32_C(0xd8ae5593), UINT32_C(0xd22303d4),
        UINT32_C(0x47775922), UINT32_C(0xfb31fbf6),
        UINT32_C(0x276ecc0b), UINT32_C(0xfde40306),
        UINT32_C(0x07c84709), UINT32_C(0xb8f86b97),
        UINT32_C(0x1edbc076), UINT32_C(0xe36ccce7),
        UINT32_C(0x14a1223f), UINT32_C(0x79e275fc),
        UINT32_C(0x57dc3ab1), UINT32_C(0x3bfded51),
        UINT32_C(0x51c2db75), UINT32_C(0x8db6febb),
        UINT32_C(0xc4f670de), UINT32_C(0xe60df592),
        UINT32_C(0x4cf08045), UINT32_C(0x23058fbb),
        UINT32_C(0x128123a4), UINT32_C(0x4aa33ef3)
    };
    ki_td_soft_renderer renderer = {0};
    uint32_t hashes[52] = {0};
    uint32_t aggregate;
    game_state game;
    char scenario[64];
    int mission_id;
    int part;
    int fixture;
    int other;
    if (!path || !ki_td_soft_renderer_init(&renderer, 960, 540))
        return EXIT_FAILURE;

    for (mission_id = 0;
         mission_id < CHUM_MISSION_COUNT; ++mission_id) {
        for (part = 0; part < 3; ++part) {
            fixture = mission_id * 3 + part;
            if (!prepare_mission_site_fixture(
                    &game, mission_id, part)) {
                ki_td_soft_renderer_destroy(&renderer);
                return EXIT_FAILURE;
            }
            (void)snprintf(
                game.message, sizeof game.message,
                "MISSION SITE: %s LANDMARK",
                part == 0 ? "OBJECTIVE" :
                (part == 1 ? "SECURITY" : "EXTRACTION"));
            (void)snprintf(
                scenario, sizeof scenario,
                "mission-site-%02d-%s-world",
                mission_id, part_names[part]);
            if (!capture_physical_actor_fixture(
                    &renderer, path, scenario, &game,
                    &hashes[fixture])) {
                ki_td_soft_renderer_destroy(&renderer);
                return EXIT_FAILURE;
            }
        }
    }

    for (mission_id = 0;
         mission_id < CHUM_MISSION_COUNT; ++mission_id) {
        if (!prepare_mission_site_fixture(
                &game, mission_id, 0) ||
            game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        (void)snprintf(
            game.message, sizeof game.message,
            "MISSION SITE: ENCOUNTER CONTINUITY");
        (void)snprintf(
            scenario, sizeof scenario,
            "mission-site-%02d-encounter", mission_id);
        if (!capture_physical_actor_fixture(
                &renderer, path, scenario, &game,
                &hashes[36 + mission_id])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }

    for (part = 0; part < 3; ++part) {
        if (!prepare_mission_site_instance_fixture(
                &game, part)) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
        (void)snprintf(
            game.message, sizeof game.message,
            "MISSION INSTANCE: %s LANDMARK",
            part == 0 ? "OBJECTIVE" :
            (part == 1 ? "SECURITY" : "EXTRACTION"));
        (void)snprintf(
            scenario, sizeof scenario,
            "mission-site-02-instance-%s-world",
            part_names[part]);
        if (!capture_physical_actor_fixture(
                &renderer, path, scenario, &game,
                &hashes[48 + part])) {
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    }
    if (!prepare_mission_site_instance_fixture(&game, 0) ||
        game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    (void)snprintf(
        game.message, sizeof game.message,
        "MISSION INSTANCE: ENCOUNTER CONTINUITY");
    if (!capture_physical_actor_fixture(
            &renderer, path,
            "mission-site-02-instance-encounter",
            &game, &hashes[51])) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    for (fixture = 0; fixture < 52; ++fixture)
        for (other = fixture + 1; other < 52; ++other)
            if (hashes[fixture] == hashes[other]) {
                (void)fprintf(
                    stderr,
                    "FAIL mission-sites duplicate=%d/%d:%08x\n",
                    fixture, other, hashes[fixture]);
                ki_td_soft_renderer_destroy(&renderer);
                return EXIT_FAILURE;
            }
    aggregate = kilixstate_crc32(
        (const uint8_t *)hashes, sizeof hashes);
    for (fixture = 0; fixture < 52; ++fixture)
        if (hashes[fixture] != expected[fixture]) {
            print_mission_site_hashes(
                stderr, "FAIL", hashes, aggregate);
            ki_td_soft_renderer_destroy(&renderer);
            return EXIT_FAILURE;
        }
    print_mission_site_hashes(
        stdout, "PASS", hashes, aggregate);
    ki_td_soft_renderer_destroy(&renderer);
    return EXIT_SUCCESS;
}

static int cinematic_test(const char *path)
{
    ki_td_soft_renderer renderer = {0};
    game_state game;
    uint8_t *rgba;
    uint32_t first_hash;
    uint32_t final_hash;
    uint32_t reduced_hash;
    uint32_t choir_hash;
    uint32_t names_hash;
    uint32_t extraction_hash;
    uint32_t hopeful_hash;
    uint32_t price_hash;
    uint32_t breakwater_hash;
    uint32_t glass_harbor_hash;
    uint32_t journal_hash;
    uint32_t missing_hash;
    const chum_cinematic *cinematic;
    if (!path || !ki_td_soft_renderer_init(&renderer, 960, 540))
        return EXIT_FAILURE;
    game_init(&game);
    if (game_cinematic_start(&game, 0) != GAME_EVENT_CINEMATIC ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    first_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "first")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    cinematic = game_content_cinematic(game.cinematic_id);
    if (!cinematic || cinematic->caption_count == 0u) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.cinematic_page = (int)cinematic->caption_count - 1;
    game.cinematic_elapsed_ticks = 180u;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    final_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "final")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    (void)game_cinematic_toggle_reduced_motion(&game);
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    reduced_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "reduced")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_cinematic_start(
            &game,
            game_content_mission(9)->cinematic_id) !=
            GAME_EVENT_CINEMATIC) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    cinematic = game_content_cinematic(game.cinematic_id);
    if (!cinematic || strcmp(cinematic->id, "choir-of-locks") != 0 ||
        cinematic->caption_count < 2u) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.cinematic_page = 1;
    game.cinematic_elapsed_ticks = 60u;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    choir_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "choir")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_cinematic_start(
            &game,
            game_content_mission(10)->cinematic_id) !=
            GAME_EVENT_CINEMATIC) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    cinematic = game_content_cinematic(game.cinematic_id);
    if (!cinematic || strcmp(cinematic->id, "all-our-names") != 0 ||
        cinematic->caption_count < 2u) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    game.cinematic_page = 1;
    game.cinematic_elapsed_ticks = 60u;
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    names_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "names")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    if (!capture_indexed_cinematic(
            &renderer, path, 8, "chumrunner-extraction", 1,
            "extraction", &extraction_hash) ||
        !capture_indexed_cinematic(
            &renderer, path, 13, "no-one-is-bait", 3,
            "hopeful", &hopeful_hash) ||
        !capture_indexed_cinematic(
            &renderer, path, 14, "the-price-of-friends", 3,
            "price", &price_hash) ||
        !capture_indexed_cinematic(
            &renderer, path, 16, "breakwater", 3,
            "breakwater", &breakwater_hash) ||
        !capture_indexed_cinematic(
            &renderer, path, 17, "glass-harbor", 3,
            "glass-harbor", &glass_harbor_hash)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    game.cinematic_seen_mask = UINT32_C(0x0000000f);
    if (game_open_journal(&game) == GAME_EVENT_NONE ||
        !game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    journal_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "journal")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }

    game_init(&game);
    if (game_cinematic_start(&game, 0) != GAME_EVENT_CINEMATIC) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    cinematic = game_content_cinematic(game.cinematic_id);
    game.cinematic_page = cinematic ?
        (int)cinematic->caption_count - 1 : 0;
    game_graphics_shutdown();
    if (!game_render(&renderer, &game)) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    rgba = ki_td_soft_pack_rgba(&renderer);
    missing_hash = kilixstate_crc32(rgba, renderer.rgba_size);
    if (!write_scenario_render(&renderer, path, "missing")) {
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    if (first_hash != GAME_EXPECTED_CINEMATIC_FIRST_CRC ||
        final_hash != GAME_EXPECTED_CINEMATIC_FINAL_CRC ||
        reduced_hash != GAME_EXPECTED_CINEMATIC_REDUCED_CRC ||
        choir_hash != GAME_EXPECTED_CINEMATIC_CHOIR_CRC ||
        names_hash != GAME_EXPECTED_CINEMATIC_NAMES_CRC ||
        extraction_hash != GAME_EXPECTED_CINEMATIC_EXTRACTION_CRC ||
        hopeful_hash != GAME_EXPECTED_CINEMATIC_HOPEFUL_CRC ||
        price_hash != GAME_EXPECTED_CINEMATIC_PRICE_CRC ||
        breakwater_hash != GAME_EXPECTED_CINEMATIC_BREAKWATER_CRC ||
        glass_harbor_hash != GAME_EXPECTED_CINEMATIC_GLASS_HARBOR_CRC ||
        journal_hash != GAME_EXPECTED_CINEMATIC_JOURNAL_CRC ||
        missing_hash != GAME_EXPECTED_CINEMATIC_MISSING_CRC) {
        (void)fprintf(
            stderr,
            "FAIL cinematic hashes first=%08x/%08x final=%08x/%08x "
            "reduced=%08x/%08x choir=%08x/%08x names=%08x/%08x "
            "extraction=%08x/%08x hopeful=%08x/%08x price=%08x/%08x "
            "breakwater=%08x/%08x glass-harbor=%08x/%08x "
            "journal=%08x/%08x "
            "missing=%08x/%08x\n",
            GAME_EXPECTED_CINEMATIC_FIRST_CRC, first_hash,
            GAME_EXPECTED_CINEMATIC_FINAL_CRC, final_hash,
            GAME_EXPECTED_CINEMATIC_REDUCED_CRC, reduced_hash,
            GAME_EXPECTED_CINEMATIC_CHOIR_CRC, choir_hash,
            GAME_EXPECTED_CINEMATIC_NAMES_CRC, names_hash,
            GAME_EXPECTED_CINEMATIC_EXTRACTION_CRC, extraction_hash,
            GAME_EXPECTED_CINEMATIC_HOPEFUL_CRC, hopeful_hash,
            GAME_EXPECTED_CINEMATIC_PRICE_CRC, price_hash,
            GAME_EXPECTED_CINEMATIC_BREAKWATER_CRC, breakwater_hash,
            GAME_EXPECTED_CINEMATIC_GLASS_HARBOR_CRC,
            glass_harbor_hash,
            GAME_EXPECTED_CINEMATIC_JOURNAL_CRC, journal_hash,
            GAME_EXPECTED_CINEMATIC_MISSING_CRC, missing_hash);
        ki_td_soft_renderer_destroy(&renderer);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS cinematic game=%s size=%dx%d first=%08x final=%08x "
        "reduced=%08x choir=%08x names=%08x journal=%08x "
        "extraction=%08x hopeful=%08x price=%08x "
        "breakwater=%08x glass-harbor=%08x "
        "missing=%08x base=%s\n",
        GAME_PROFILE.id, renderer.width, renderer.height, first_hash,
        final_hash, reduced_hash, choir_hash, names_hash, journal_hash,
        extraction_hash, hopeful_hash, price_hash, breakwater_hash,
        glass_harbor_hash, missing_hash, path);
    ki_td_soft_renderer_destroy(&renderer);
    return EXIT_SUCCESS;
}

static int hex_digit(int character)
{
    if (character >= '0' && character <= '9') return character - '0';
    if (character >= 'a' && character <= 'f') return character - 'a' + 10;
    if (character >= 'A' && character <= 'F') return character - 'A' + 10;
    return -1;
}

static bool load_hex(const char *path, uint8_t *bytes, size_t capacity,
                     size_t *size)
{
    FILE *stream;
    int high = -1;
    int character;
    size_t used = 0u;
    if (!path || !bytes || !size) return false;
    stream = fopen(path, "rb");
    if (!stream) return false;
    while ((character = fgetc(stream)) != EOF) {
        int digit = hex_digit(character);
        if (digit < 0) continue;
        if (high < 0) high = digit;
        else {
            if (used >= capacity) {
                (void)fclose(stream);
                return false;
            }
            bytes[used++] = (uint8_t)((high << 4) | digit);
            high = -1;
        }
    }
    if (ferror(stream) || high >= 0 || fclose(stream) != 0) return false;
    *size = used;
    return true;
}

static int fixture_test(const char *directory)
{
    static const char *const names[] = {
        "save-v1.hex", "save-v2.hex", "save-v3.hex", "save-v4.hex",
        "save-v5.hex", "save-v6.hex", "save-v7.hex", "save-v8.hex",
        "save-v9.hex", "save-v10.hex", "save-v11.hex", "save-v12.hex",
        "save-v13.hex", "save-v14.hex", "save-v15.hex", "save-v16.hex"
    };
    uint8_t bytes[GAME_SAVE_BYTES];
    char path[512];
    game_state game;
    size_t size;
    size_t index;
    if (!directory) return EXIT_FAILURE;
    for (index = 0u; index < sizeof names / sizeof names[0]; ++index) {
        (void)snprintf(path, sizeof path, "%s/%s", directory, names[index]);
        if (!load_hex(path, bytes, sizeof bytes, &size) ||
            !game_save_decode(&game, bytes, size)) {
            (void)fprintf(stderr, "FAIL fixture: %s\n", path);
            return EXIT_FAILURE;
        }
        if ((index == 0u && (size != 40u || game.credits != 99 ||
                             game.reputation != 2)) ||
            (index == 1u && (size != 160u || game.credits != 123 ||
                             game.reputation != 2)) ||
            (index == 2u && (size != 512u ||
                             game.credits != 207 ||
                             game.reputation != 4 ||
                             game.cinematic_seen_mask != 0u ||
                             game.cinematic_id != -1)) ||
            (index == 3u && (size != 512u ||
                             game.credits != 207 ||
                             game.reputation != 4 ||
                             game.cinematic_seen_mask != 0u ||
                             game.cinematic_id != -1 ||
                             game.interlude_id != -1)) ||
            (index == 4u && (size != 512u ||
                             game.credits != 207 ||
                             game.reputation != 4 ||
                             game.starter_archetype !=
                                CHUM_ARCHETYPE_IRON_JACKAL ||
                             game.crew[0].max_stun < 1 ||
                             game.matrix_operator != CHUM_ROLE_DECKER)) ||
            (index == 5u && (size != 768u ||
                             game.credits != 207 ||
                             game.reputation != 4 ||
                             game.starter_archetype !=
                                CHUM_ARCHETYPE_IRON_JACKAL ||
                             game.stash_ammo[0] !=
                                game_content_ammo(0)->bundle ||
                             game.crew[0].weapon_ammo[
                                game.crew[0].weapon_id] <= 0)) ||
            (index == 6u && (size != 1024u ||
                             game.credits != 207 ||
                             game.reputation != 4 ||
                             game.starter_archetype !=
                                CHUM_ARCHETYPE_IRON_JACKAL ||
                             (game.contact_mask & UINT32_C(1)) == 0u ||
                             (game.map_mask & UINT32_C(1)) == 0u ||
                             game.generated_contract.state !=
                                CHUM_CONTRACT_EMPTY)) ||
            (index == 7u && (size != 2048u ||
                             game.credits != 207 ||
                             game.reputation != 4 ||
                             game.facility_area != -1 ||
                             game.facility_route != CHUM_FACILITY_NONE ||
                             game.crew_posture[0] != CHUM_POSTURE_HOLD)) ||
            (index == 8u && (size != 2048u ||
                             game.credits != 207 ||
                             game.reputation != 4 ||
                             game.facility_area != -1 ||
                             game.facility_route != CHUM_FACILITY_NONE ||
                             game.crew_posture[0] != CHUM_POSTURE_HOLD)) ||
            (index == 9u && (size != GAME_SAVE_BYTES ||
                             game.crew[CHUM_ROLE_DECKER].deck_id != 2 ||
                             game.crew[CHUM_ROLE_DECKER].
                                active_program_mask == 0u)) ||
            (index == 10u && (size != GAME_SAVE_BYTES ||
                              game.credits != 207 ||
                              game.reputation != 4 ||
                              game.dialogue_choice_history != 0u)) ||
            (index == 11u && (size != GAME_SAVE_BYTES ||
                              game.credits != 207 ||
                              game.reputation != 4 ||
                              game.contact_reputation[
                                  CHUM_CONTACT_COUNT - 1] != 0)) ||
            (index == 12u && (size != GAME_SAVE_BYTES ||
                              game.credits != 207 ||
                              game.reputation != 4 ||
                              game.crew[0].weapon_ammo[12] != 0 ||
                              (game.crew[0].owned_equipment_mask &
                               ~((UINT64_C(1) << 12u) -
                                 UINT64_C(1))) != 0u)) ||
            (index == 13u && (size != GAME_SAVE_BYTES ||
                              game.credits != 207 ||
                              game.reputation != 4 ||
                              game.crew_runner_ids[0] != 0 ||
                              game.crew_runner_ids[1] != 1 ||
                              game.crew_runner_ids[2] != 2 ||
                              strcmp(
                                  game_crew_member_name(&game, 1),
                                  "CIPHER") != 0)) ||
            (index == 14u && (size != GAME_SAVE_BYTES ||
                              game.credits != 207 ||
                              game.reputation != 4 ||
                              game.player_offset_x != 0 ||
                              game.player_offset_y != 0 ||
                              game.player_facing != GAME_PLAYER_DOWN)) ||
            (index == 15u && (size != GAME_SAVE_BYTES ||
                              game.credits != 207 ||
                              game.reputation != 4 ||
                              game.encounter_crew_offset_x[0] != 0 ||
                              game.encounter_crew_offset_y[0] != 0 ||
                              game.encounter_enemy_offset_x[0] != 0 ||
                              game.encounter_enemy_offset_y[0] != 0))) {
            (void)fprintf(stderr, "FAIL fixture values: %s\n", path);
            return EXIT_FAILURE;
        }
    }
    (void)printf(
        "PASS fixtures game=%s "
        "versions=1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16 "
        "migrate-to=17\n",
                 GAME_PROFILE.id);
    return EXIT_SUCCESS;
}

static int fixture_export(const char *path)
{
    uint8_t bytes[GAME_SAVE_BYTES];
    game_state game;
    FILE *stream;
    size_t index;
    if (!path) return EXIT_FAILURE;
    game_init(&game);
    game.credits = 207;
    game.reputation = 4;
    if (game_save_encode(&game, bytes) != GAME_SAVE_BYTES)
        return EXIT_FAILURE;
    stream = fopen(path, "wb");
    if (!stream) return EXIT_FAILURE;
    for (index = 0u; index < sizeof bytes; ++index) {
        if (fprintf(stream, "%02x", (unsigned int)bytes[index]) < 0 ||
            ((index + 1u) % 32u == 0u && fputc('\n', stream) == EOF)) {
            (void)fclose(stream);
            return EXIT_FAILURE;
        }
    }
    if (sizeof bytes % 32u != 0u && fputc('\n', stream) == EOF) {
        (void)fclose(stream);
        return EXIT_FAILURE;
    }
    if (fclose(stream) != 0) return EXIT_FAILURE;
    (void)printf(
        "PASS fixture-export game=%s version=%u bytes=%u file=%s\n",
        GAME_PROFILE.id, (unsigned int)bytes[4],
        (unsigned int)GAME_SAVE_BYTES, path);
    return EXIT_SUCCESS;
}

static int save_test(const char *base_directory)
{
    kilixstate_store store;
    game_state expected;
    game_state loaded;
    uint8_t expected_bytes[GAME_SAVE_BYTES];
    uint8_t loaded_bytes[GAME_SAVE_BYTES];
    if (!base_directory || base_directory[0] != '/' ||
        !init_state_store(&store, base_directory)) {
        (void)fprintf(stderr, "FAIL: state store initialization\n");
        return EXIT_FAILURE;
    }
    game_init(&expected);
    expected.credits = 314;
    expected.reputation = 7;
    expected.mission_stage = 2;
    expected.contact_mask = UINT32_C(1);
    expected.steps = 42u;
    expected.crew[CHUM_ROLE_DECKER].hp = 61;
    expected.crew[CHUM_ROLE_DECKER].edge = 2;
    if (game_save_store(&store, &expected) != KILIXSTATE_OK) {
        kilixstate_store_close(&store);
        return EXIT_FAILURE;
    }
    game_init(&loaded);
    loaded.credits = 0;
    if (game_load_store(&store, &loaded) != KILIXSTATE_OK ||
        game_save_encode(&expected, expected_bytes) != GAME_SAVE_BYTES ||
        game_save_encode(&loaded, loaded_bytes) != GAME_SAVE_BYTES ||
        memcmp(expected_bytes, loaded_bytes, GAME_SAVE_BYTES) != 0) {
        kilixstate_store_close(&store);
        return EXIT_FAILURE;
    }
    if (kilixstate_remove(&store) != KILIXSTATE_OK) {
        kilixstate_store_close(&store);
        return EXIT_FAILURE;
    }
    kilixstate_store_close(&store);
    (void)printf("PASS save game=%s bytes=%u\n",
                 GAME_PROFILE.id, (unsigned int)GAME_SAVE_BYTES);
    return EXIT_SUCCESS;
}

static int save_corruption_test(const char *base_directory)
{
    chum_save_corruption_report report = {0};
    char error[192] = {0};

    if (!chum_save_corruption_test(
            base_directory, &report, error, sizeof error)) {
        (void)fprintf(
            stderr, "FAIL save-corruption: %s\n",
            error[0] != '\0' ? error : "unknown failure");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS save-corruption raw=%" PRIu32
        " accepted=%" PRIu32 " rejected=%" PRIu32
        " lengths=%" PRIu32 " record-bits=%" PRIu32
        " truncations=%" PRIu32 " semantics=%" PRIu32
        " oversize=%" PRIu32 " canonical=%" PRIu32
        " hash=%08" PRIx32 "\n",
        report.raw_mutations, report.raw_accepted,
        report.raw_rejected, report.length_cases,
        report.record_bit_flips, report.record_truncations,
        report.semantic_records, report.oversize_records,
        report.canonical_roundtrips, report.hash);
    return EXIT_SUCCESS;
}

static int audio_test(void)
{
    size_t loaded_cues = 0u;
    if (!game_audio_selftest() ||
        !game_audio_assets_selftest(&loaded_cues)) {
        (void)fprintf(stderr, "FAIL: offline PCM mixer integration\n");
        return EXIT_FAILURE;
    }
    (void)printf("PASS audio game=%s mixer=offline bank=variant assets=%zu\n",
                 GAME_PROFILE.id, loaded_cues);
    return EXIT_SUCCESS;
}

static int telemetry_report(const char *path)
{
    char error[160];
    if (!game_telemetry_export(path, error, sizeof error)) {
        (void)fprintf(stderr, "FAIL telemetry: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS telemetry schema=%d sections=6 seed-profile=fixed-v1 "
        "local-only=yes\n",
        GAME_TELEMETRY_SCHEMA_VERSION);
    return EXIT_SUCCESS;
}

static int audio_config_check(const char *path)
{
    game_audio_settings settings;
    char error[160];

    game_audio_settings_init(&settings);
    if (!game_audio_load_config(
            &settings, path, true, error, sizeof error)) {
        (void)fprintf(stderr, "FAIL audio-config: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS audio-config game=%s schema=%d master=%d sfx=%d ui=%d "
        "ambience=%d music=%d mute=%s\n",
        GAME_PROFILE.id, GAME_AUDIO_CONFIG_VERSION,
        settings.volumes[KILIX_GAME_AUDIO_BUS_MASTER],
        settings.volumes[KILIX_GAME_AUDIO_BUS_SFX],
        settings.volumes[KILIX_GAME_AUDIO_BUS_UI],
        settings.volumes[KILIX_GAME_AUDIO_BUS_AMBIENCE],
        settings.volumes[KILIX_GAME_AUDIO_BUS_MUSIC],
        settings.muted ? "true" : "false");
    return EXIT_SUCCESS;
}

static int audio_state_test(const char *path)
{
    game_audio_settings settings;
    game_audio_trace report;
    char error[160];

    game_audio_settings_init(&settings);
    if (!game_audio_load_config(
            &settings, path, true, error, sizeof error)) {
        (void)fprintf(stderr, "FAIL audio-state config: %s\n", error);
        return EXIT_FAILURE;
    }
    if (!game_audio_state_selftest(&settings, &report)) {
        (void)fprintf(stderr, "FAIL audio-state behavioral acceptance\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS audio-state settings=6 buses=5 contexts=5 "
        "scenes=9 districts=8 entries=%d exits=%d transitions=%d "
        "ambience=%d/%d district-transitions=%d "
        "alarms=%d/%d ducks=%d fades=%d persistence=%d\n",
        report.context_entries, report.context_exits,
        report.music_transitions, report.ambience_starts,
        report.ambience_stops, report.district_transitions,
        report.alarm_entries, report.alarm_exits,
        report.ducks, report.fades,
        report.persistence_roundtrips);
    return EXIT_SUCCESS;
}

static void set_status(game_state *game, const char *prefix,
                       kilixstate_result result)
{
    (void)snprintf(game->message, sizeof game->message, "%s: %s",
                   prefix, kilixstate_result_name(result));
}

static void handle_key(const kittykb_event *event, game_state *game,
                       game_audio *audio, kilixstate_store *store,
                       bool store_ready)
{
    bool repeat = event->action == KITTYKB_ACTION_REPEAT;
    game_event result = GAME_EVENT_NONE;
    if (game->mode == GAME_MODE_CINEMATIC && event_letter(event, 's')) {
        if (game->accessibility_hold_actions ==
            GAME_HOLD_ACTIONS_TOGGLE) {
            if (event->action == KITTYKB_ACTION_PRESS)
                result = game_cinematic_set_skip_held(
                    game, !game->cinematic_skip_held);
        } else {
            result = game_cinematic_set_skip_held(
                game, event->action != KITTYKB_ACTION_RELEASE);
        }
        if (event->action == KITTYKB_ACTION_PRESS)
            play_event(audio, game, result);
        return;
    }
    if (event->action == KITTYKB_ACTION_RELEASE) return;
    if (event_letter(event, 'c') &&
        (event->modifiers & KITTYKB_MOD_CTRL) != 0u) {
        game->quit = true;
        return;
    }
    if (game->mode == GAME_MODE_CINEMATIC) {
        if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                        kittykb_event_matches_key(event, ' '))) {
            if (!game_accessibility_current_text_complete(game)) {
                game_accessibility_complete_current_text(game);
                result = GAME_EVENT_CONFIRM;
            } else {
                result = game_cinematic_advance(game);
            }
        }
        else if (!repeat && event_letter(event, 'm'))
            result = game_cinematic_toggle_reduced_motion(game);
        else if (!repeat && event->key == KITTYKB_KEY_ESCAPE)
            result = game_cinematic_skip(game);
        else if (!repeat && event->key == KITTYKB_KEY_F5) {
            kilixstate_result saved = store_ready ?
                game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            set_status(game, "Save", saved);
            if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
        } else if (!repeat && event->key == KITTYKB_KEY_F9) {
            kilixstate_result loaded = store_ready ?
                game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
            else result = GAME_EVENT_CONFIRM;
        }
        play_event(audio, game, result);
        return;
    }
    if (game->mode == GAME_MODE_JOURNAL) {
        if (event->key == KITTYKB_KEY_UP || event_letter(event, 'w'))
            result = game_journal_move(game, -1);
        else if (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's'))
            result = game_journal_move(game, 1);
        else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                             kittykb_event_matches_key(event, ' ')))
            result = game_journal_replay(game);
        else if (!repeat && event_letter(event, 'm'))
            result = game_cinematic_toggle_reduced_motion(game);
        else if (!repeat && (event->key == KITTYKB_KEY_ESCAPE ||
                             event_letter(event, 'j')))
            result = game_back(game);
        play_event(audio, game, result);
        return;
    }
    if (game->mode == GAME_MODE_NEW_GAME) {
        if (event->key == KITTYKB_KEY_LEFT || event_letter(event, 'a'))
            result = game_new_game_select(game, -1);
        else if (event->key == KITTYKB_KEY_RIGHT || event_letter(event, 'd'))
            result = game_new_game_select(game, 1);
        else if (!repeat && game->onboarding_page == 2 &&
                 kittykb_event_matches_key(event, '1'))
            result = game_tutorial_attempt(game, CHUM_TUTORIAL_COMBAT);
        else if (!repeat && game->onboarding_page == 2 &&
                 kittykb_event_matches_key(event, '2'))
            result = game_tutorial_attempt(game, CHUM_TUTORIAL_MATRIX);
        else if (!repeat && game->onboarding_page == 2 &&
                 kittykb_event_matches_key(event, '3'))
            result = game_tutorial_attempt(game, CHUM_TUTORIAL_MAGIC);
        else if (!repeat && game->onboarding_page == 0 &&
                 event_letter(event, 'l'))
            result = game_roster_loss_mode_select(
                game,
                game_roster_loss_mode_for(game) ==
                    CHUM_ROSTER_LOSS_RECOVERY ?
                CHUM_ROSTER_LOSS_PERMANENT :
                CHUM_ROSTER_LOSS_RECOVERY);
        else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                             kittykb_event_matches_key(event, ' ')))
            result = game_new_game_confirm(game);
        else if (!repeat && event->key == KITTYKB_KEY_ESCAPE)
            result = game_back(game);
        else if (!repeat && event->key == KITTYKB_KEY_F5) {
            kilixstate_result saved = store_ready ?
                game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            set_status(game, "Save", saved);
            if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
        } else if (!repeat && event->key == KITTYKB_KEY_F9) {
            kilixstate_result loaded = store_ready ?
                game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
            else result = GAME_EVENT_CONFIRM;
        }
        play_event(audio, game, result);
        return;
    }
    if (game->mode == GAME_MODE_CHARACTER) {
        if (event->key == KITTYKB_KEY_LEFT || event_letter(event, 'a'))
            result = game_move(game, -1, 0);
        else if (event->key == KITTYKB_KEY_RIGHT || event_letter(event, 'd'))
            result = game_move(game, 1, 0);
        else if (event->key == KITTYKB_KEY_UP || event_letter(event, 'w'))
            result = game_move(game, 0, -1);
        else if (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's'))
            result = game_move(game, 0, 1);
        else if (!repeat && event_letter(event, 'x'))
            result = game_character_toggle_section(game);
        else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                             kittykb_event_matches_key(event, ' ')))
            result = game_action(game);
        else if (!repeat && event->key == KITTYKB_KEY_ESCAPE)
            result = game_back(game);
        else if (!repeat && event->key == KITTYKB_KEY_F5) {
            kilixstate_result saved = store_ready ?
                game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            set_status(game, "Save", saved);
            if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
        } else if (!repeat && event->key == KITTYKB_KEY_F9) {
            kilixstate_result loaded = store_ready ?
                game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
            else result = GAME_EVENT_CONFIRM;
        }
        play_event(audio, game, result);
        return;
    }
    if (game->mode == GAME_MODE_INVENTORY) {
        if (event->key == KITTYKB_KEY_LEFT || event_letter(event, 'a'))
            result = game_economy_move(game, -1, 0);
        else if (event->key == KITTYKB_KEY_RIGHT || event_letter(event, 'd'))
            result = game_economy_move(game, 1, 0);
        else if (event->key == KITTYKB_KEY_UP || event_letter(event, 'w'))
            result = game_economy_move(game, 0, -1);
        else if (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's'))
            result = game_economy_move(game, 0, 1);
        else if (!repeat && event_letter(event, 'x'))
            result = game_economy_toggle_section(game);
        else if (!repeat &&
                 (event_letter(event, 't') || event_letter(event, 'r'))) {
            int destination = game->economy_owner < 0 ?
                game->active_crew : -1;
            const chum_ammo *ammo =
                game->economy_section == CHUM_INVENTORY_AMMO ?
                game_content_ammo(game->economy_cursor) : NULL;
            int quantity = ammo && event_letter(event, 'r') ?
                ammo->bundle : 1;
            result = game_inventory_transfer(
                game, game->economy_owner, destination,
                game->economy_section, game->economy_cursor, quantity);
            if (result == GAME_EVENT_NONE && game->economy_owner >= 0)
                result = game_inventory_transfer(
                    game, game->economy_owner,
                    (game->economy_owner + 1) % CHUM_CREW_COUNT,
                    game->economy_section, game->economy_cursor, quantity);
        } else if (!repeat && event_letter(event, 'g'))
            result = game_inventory_drop(
                game, game->economy_owner, game->economy_section,
                game->economy_cursor, 1);
        else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                             kittykb_event_matches_key(event, ' ') ||
                             event_letter(event, 'u')))
            result = game_action(game);
        else if (!repeat && (event->key == KITTYKB_KEY_ESCAPE ||
                             event_letter(event, 'i')))
            result = game_back(game);
        else if (!repeat && event->key == KITTYKB_KEY_F5) {
            kilixstate_result saved = store_ready ?
                game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            set_status(game, "Save", saved);
            if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
        } else if (!repeat && event->key == KITTYKB_KEY_F9) {
            kilixstate_result loaded = store_ready ?
                game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
            else result = GAME_EVENT_CONFIRM;
        }
        play_event(audio, game, result);
        return;
    }
    if (game->mode == GAME_MODE_VENDOR) {
        if (event->key == KITTYKB_KEY_LEFT || event_letter(event, 'a'))
            result = game_economy_move(game, -1, 0);
        else if (event->key == KITTYKB_KEY_RIGHT || event_letter(event, 'd'))
            result = game_economy_move(game, 1, 0);
        else if (event->key == KITTYKB_KEY_UP || event_letter(event, 'w'))
            result = game_economy_move(game, 0, -1);
        else if (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's'))
            result = game_economy_move(game, 0, 1);
        else if (!repeat && event_letter(event, 'x'))
            result = game_economy_toggle_section(game);
        else if (!repeat && event_letter(event, 'z'))
            result = game_vendor_sell(
                game, game->economy_owner, game->economy_section,
                game->economy_cursor);
        else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                             kittykb_event_matches_key(event, ' ') ||
                             event_letter(event, 'b')))
            result = game_action(game);
        else if (!repeat && (event->key == KITTYKB_KEY_ESCAPE ||
                             event_letter(event, 'v')))
            result = game_back(game);
        else if (!repeat && event->key == KITTYKB_KEY_F5) {
            kilixstate_result saved = store_ready ?
                game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            set_status(game, "Save", saved);
            if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
        } else if (!repeat && event->key == KITTYKB_KEY_F9) {
            kilixstate_result loaded = store_ready ?
                game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
            else result = GAME_EVENT_CONFIRM;
        }
        play_event(audio, game, result);
        return;
    }
    if (game->mode == GAME_MODE_SERVICES) {
        if (event->key == KITTYKB_KEY_LEFT || event_letter(event, 'a'))
            result = game_economy_move(game, -1, 0);
        else if (event->key == KITTYKB_KEY_RIGHT || event_letter(event, 'd'))
            result = game_economy_move(game, 1, 0);
        else if (event->key == KITTYKB_KEY_UP || event_letter(event, 'w'))
            result = game_economy_move(game, 0, -1);
        else if (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's'))
            result = game_economy_move(game, 0, 1);
        else if (!repeat && event_letter(event, 'x'))
            result = game_service_option_move(game, 1);
        else if (!repeat && event_letter(event, 'z'))
            result = game_service_option_move(game, -1);
        else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                             kittykb_event_matches_key(event, ' ')))
            result = game_action(game);
        else if (!repeat && (event->key == KITTYKB_KEY_ESCAPE ||
                             event_letter(event, 'p')))
            result = game_back(game);
        else if (!repeat && event->key == KITTYKB_KEY_F5) {
            kilixstate_result saved = store_ready ?
                game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            set_status(game, "Save", saved);
            if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
        } else if (!repeat && event->key == KITTYKB_KEY_F9) {
            kilixstate_result loaded = store_ready ?
                game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
            else result = GAME_EVENT_CONFIRM;
        }
        play_event(audio, game, result);
        return;
    }
    if (game->mode == GAME_MODE_TERMINAL) {
        if (event->key == KITTYKB_KEY_LEFT || event_letter(event, 'a'))
            result = game_terminal_move(game, -1, 0);
        else if (event->key == KITTYKB_KEY_RIGHT || event_letter(event, 'd'))
            result = game_terminal_move(game, 1, 0);
        else if (event->key == KITTYKB_KEY_UP || event_letter(event, 'w'))
            result = game_terminal_move(game, 0, -1);
        else if (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's'))
            result = game_terminal_move(game, 0, 1);
        else if (!repeat && event_letter(event, 'h') &&
                 game->generated_contract.state ==
                     CHUM_CONTRACT_NEGOTIATION)
            result = game_contract_negotiate(game, true);
        else if (!repeat && event_letter(event, 't') &&
                 game->terminal_section == CHUM_TERMINAL_FILES) {
            int file_id = selected_terminal_file(game);
            result = game_matrix_file_transfer(
                game, game->active_crew,
                (game->active_crew + 1) % CHUM_CREW_COUNT, file_id);
        } else if (!repeat && event_letter(event, 'g') &&
                   game->terminal_section == CHUM_TERMINAL_FILES)
            result = game_matrix_file_delete(
                game, game->active_crew, selected_terminal_file(game));
        else if (!repeat && event_letter(event, 'z') &&
                 game->terminal_section == CHUM_TERMINAL_FILES)
            result = game_matrix_file_sell(
                game, game->active_crew, selected_terminal_file(game));
        else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                             kittykb_event_matches_key(event, ' ')))
            result = game_terminal_action(game);
        else if (!repeat && (event->key == KITTYKB_KEY_ESCAPE ||
                             event_letter(event, 't')))
            result = game_back(game);
        else if (!repeat && event->key == KITTYKB_KEY_F5) {
            kilixstate_result saved = store_ready ?
                game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            set_status(game, "Save", saved);
            if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
        } else if (!repeat && event->key == KITTYKB_KEY_F9) {
            kilixstate_result loaded = store_ready ?
                game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
            if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
            else result = GAME_EVENT_CONFIRM;
        }
        play_event(audio, game, result);
        return;
    }
    if (!repeat && game->mode == GAME_MODE_INTERLUDE &&
        (event->key == KITTYKB_KEY_ENTER ||
         kittykb_event_matches_key(event, ' '))) {
        if (!game_accessibility_current_text_complete(game)) {
            game_accessibility_complete_current_text(game);
            result = GAME_EVENT_CONFIRM;
        } else {
            result = game_interlude_advance(game);
        }
    } else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
        (event->key == KITTYKB_KEY_UP || event_letter(event, 'w')))
        result = game_dialogue_select(game, -1);
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's')))
        result = game_dialogue_select(game, 1);
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             (event->key == KITTYKB_KEY_ENTER ||
              kittykb_event_matches_key(event, ' '))) {
        if (!game_accessibility_current_text_complete(game)) {
            game_accessibility_complete_current_text(game);
            result = GAME_EVENT_CONFIRM;
        } else {
            result = game_dialogue_confirm(game);
        }
    }
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             kittykb_event_matches_key(event, '1'))
        result = game_dialogue_choose_visible(game, 0);
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             kittykb_event_matches_key(event, '2'))
        result = game_dialogue_choose_visible(game, 1);
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             kittykb_event_matches_key(event, '3'))
        result = game_dialogue_choose_visible(game, 2);
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             kittykb_event_matches_key(event, '4'))
        result = game_dialogue_choose_visible(game, 3);
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             event_letter(event, 'y'))
        result = game_dialogue_choice(game, true);
    else if (!repeat && game->mode == GAME_MODE_DIALOGUE &&
             event_letter(event, 'n'))
        result = game_dialogue_choice(game, false);
    else if (event->key == KITTYKB_KEY_LEFT || event_letter(event, 'a'))
        result = game_move(game, -1, 0);
    else if (event->key == KITTYKB_KEY_RIGHT || event_letter(event, 'd'))
        result = game_move(game, 1, 0);
    else if (event->key == KITTYKB_KEY_UP || event_letter(event, 'w'))
        result = game_move(game, 0, -1);
    else if (event->key == KITTYKB_KEY_DOWN || event_letter(event, 's'))
        result = game_move(game, 0, 1);
    else if (!repeat && game->mode == GAME_MODE_MATRIX &&
             kittykb_event_matches_key(event, '1'))
        result = game_quick_action(game, CHUM_QUICK_PROGRAM_SPOOF);
    else if (!repeat && game->mode == GAME_MODE_MATRIX &&
             kittykb_event_matches_key(event, '2'))
        result = game_quick_action(game, CHUM_QUICK_PROGRAM_SLEAZE);
    else if (!repeat && game->mode == GAME_MODE_MATRIX &&
             kittykb_event_matches_key(event, '3'))
        result = game_quick_action(game, CHUM_QUICK_PROGRAM_SPIKE);
    else if (!repeat && game->mode == GAME_MODE_MATRIX &&
             event_letter(event, 'q'))
        result = game_matrix_program_select(game, -1);
    else if (!repeat && game->mode == GAME_MODE_MATRIX &&
             event_letter(event, 'e'))
        result = game_matrix_program_select(game, 1);
    else if (!repeat && game->mode == GAME_MODE_MATRIX &&
             event_letter(event, 'l'))
        result = game_matrix_load_program(game, game->matrix_program);
    else if (!repeat && game->mode == GAME_MODE_MATRIX &&
             event_letter(event, 'm'))
        result = game_matrix_toggle_map(game);
    else if (!repeat && kittykb_event_matches_key(event, '1'))
        result = game_tactical_action(game, CHUM_ACTION_AIM);
    else if (!repeat && kittykb_event_matches_key(event, '2'))
        result = game_tactical_action(game, CHUM_ACTION_ROLE);
    else if (!repeat && kittykb_event_matches_key(event, '3'))
        result = game_tactical_action(game, CHUM_ACTION_COVER);
    else if (!repeat && kittykb_event_matches_key(event, '4'))
        result = game_tactical_action(game, CHUM_ACTION_SWITCH);
    else if (!repeat && kittykb_event_matches_key(event, '5'))
        result = game_tactical_action(game, CHUM_ACTION_OVERWATCH);
    else if (!repeat && kittykb_event_matches_key(event, '6'))
        result = game_tactical_action(game, CHUM_ACTION_TARGET);
    else if (!repeat && kittykb_event_matches_key(event, '7'))
        result = game_tactical_action(game, CHUM_ACTION_ITEM);
    else if (!repeat && kittykb_event_matches_key(event, '8'))
        result = game_tactical_action(game, CHUM_ACTION_RELOAD);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             kittykb_event_matches_key(event, '9'))
        result = game_tactical_action(game, CHUM_ACTION_MELEE);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             kittykb_event_matches_key(event, '0'))
        result = game_tactical_action(game, CHUM_ACTION_NONLETHAL);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             event_letter(event, 'e'))
        result = game_tactical_action(game, CHUM_ACTION_INTERACT);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             event_letter(event, 't'))
        result = game_toggle_tactical_pause(game);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             event_letter(event, 'p'))
        result = game_tactical_action(game, CHUM_ACTION_POSTURE);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             event_letter(event, 'l'))
        result = game_quick_action(game, CHUM_QUICK_SPELL_CAST);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             event_letter(event, 'c'))
        result = game_quick_action(game, CHUM_QUICK_SPELL_CYCLE);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             event_letter(event, 'u'))
        result = game_quick_action(game, CHUM_QUICK_SPELL_RELEASE);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             (event->key == KITTYKB_KEY_ENTER ||
              kittykb_event_matches_key(event, (uint32_t)' ')))
        result = game_tactical_action(game, CHUM_ACTION_FIRE);
    else if (!repeat && game->mode == GAME_MODE_ENCOUNTER &&
             event_letter(event, 'z'))
        result = game_tactical_action(
            game,
            game->standard_aim_actor >= 0 ?
            CHUM_ACTION_FIRE : CHUM_ACTION_MELEE);
    else if (!repeat && (event->key == KITTYKB_KEY_ENTER ||
                         kittykb_event_matches_key(event, ' ')))
        result = game_action(game);
    else if (!repeat && event_letter(event, 'j'))
        result = game_open_journal(game);
    else if (!repeat && event_letter(event, 'k'))
        result = game_open_character(game);
    else if (!repeat && event_letter(event, 'i'))
        result = game_open_inventory(game);
    else if (!repeat && event_letter(event, 'v'))
        result = game_open_vendor(game);
    else if (!repeat && event_letter(event, 'p'))
        result = game_open_services(game);
    else if (!repeat && event_letter(event, 't'))
        result = game_open_terminal(game);
    else if (!repeat && event_letter(event, 'b'))
        result = game_begin_encounter(game);
    else if (!repeat && event_letter(event, 'm'))
        result = game_enter_matrix(game);
    else if (!repeat && event_letter(event, 'f'))
        result = game_toggle_stealth(game);
    else if (!repeat && event_letter(event, 'h'))
        result = game_facility_negotiate(game);
    else if (!repeat && event_letter(event, 'g'))
        result = game_facility_technical(game);
    else if (!repeat && event_letter(event, 'l'))
        result = game_facility_magic(game);
    else if (!repeat && event_letter(event, 'c'))
        result = game_quick_action(game, CHUM_QUICK_SPELL_CYCLE);
    else if (!repeat && event_letter(event, 'u'))
        result = game_quick_action(game, CHUM_QUICK_SPELL_RELEASE);
    else if (!repeat && event_letter(event, 'z'))
        result = game_quick_action(game, CHUM_QUICK_WEAPON_CYCLE);
    else if (!repeat && event_letter(event, 'x'))
        result = game_quick_action(game, CHUM_QUICK_ARMOR_CYCLE);
    else if (!repeat && event->key == KITTYKB_KEY_ESCAPE)
        result = game_back(game);
    else if (!repeat && event->key == KITTYKB_KEY_F5) {
        kilixstate_result saved = store_ready ?
            game_save_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
        set_status(game, "Save", saved);
        if (saved == KILIXSTATE_OK) result = GAME_EVENT_SAVE;
    } else if (!repeat && event->key == KITTYKB_KEY_F9) {
        kilixstate_result loaded = store_ready ?
            game_load_store(store, game) : KILIXSTATE_NOT_INITIALIZED;
        if (loaded != KILIXSTATE_OK) set_status(game, "Load", loaded);
        else result = GAME_EVENT_CONFIRM;
    }
    if (result != GAME_EVENT_NONE && game->mode == GAME_MODE_DIALOGUE)
        game_audio_play(audio, GAME_AUDIO_DIALOGUE);
    else
        play_event(audio, game, result);
}

static bool movement_action_vector(
    uint16_t action, int *dx, int *dy)
{
    int horizontal = 0;
    int vertical = 0;
    if (action == GAME_INPUT_LEFT) horizontal = -1;
    else if (action == GAME_INPUT_RIGHT) horizontal = 1;
    else if (action == GAME_INPUT_UP) vertical = -1;
    else if (action == GAME_INPUT_DOWN) vertical = 1;
    else return false;
    if (dx) *dx = horizontal;
    if (dy) *dy = vertical;
    return true;
}

static void handle_input_action(
    game_input *input, const kittyin_action_event *action,
    game_state *game, game_audio *audio, kilixstate_store *store,
    bool store_ready)
{
    kittykb_event key;
    int dx;
    int dy;

    if (movement_action_vector(action->action, &dx, &dy)) {
        bool release = action->phase == KITTYIN_ACTION_RELEASE;
        if (!release)
            game_set_prompt_device(
                game,
                action->device == KITTYIN_DEVICE_GAMEPAD ?
                GAME_PROMPT_CONTROLLER : GAME_PROMPT_KEYBOARD);
        if (release)
            (void)game_set_movement_input(game, dx, dy, false);
        if (game->mode == GAME_MODE_WORLD ||
            (game->mode == GAME_MODE_ENCOUNTER &&
             !game->combat_paused)) {
            if (!release)
                (void)game_set_movement_input(game, dx, dy, true);
            return;
        }
    }
    if (game_input_resolve(input, game, action, &key))
        handle_key(&key, game, audio, store, store_ready);
}

static void handle_input_actions(
    game_input *input, const kittyin_action_event *actions,
    size_t count, game_state *game, game_audio *audio,
    kilixstate_store *store, bool store_ready)
{
    size_t index;

    for (index = 0u; index < count; ++index)
        handle_input_action(
            input, actions + index, game, audio, store, store_ready);
}

static bool physical_movement_input_selftest(
    int *keyboard_routes, int *controller_routes)
{
    game_input input = {0};
    game_state game;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    kittyin_gamepad_event gamepad = {0};
    size_t count;
    int start_x;
    int stopped_x;
    int keyboard = 0;
    int controller = 0;

    if (!game_input_init(&input)) return false;
    game_init(&game);
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    start_x = game_player_world_position_x(&game);
    key.key = 'd';
    key.shifted_key = 'd';
    key.base_layout_key = 'd';
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u ||
        game.player_facing != GAME_PLAYER_RIGHT ||
        game.movement_held == 0)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    key.action = KITTYKB_ACTION_RELEASE;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_player_world_position_x(&game);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_player_world_position_x(&game) != stopped_x ||
        game.movement_held != 0 ||
        game.input_prompt_device != GAME_PROMPT_KEYBOARD)
        goto failure;
    keyboard++;

    game_init(&game);
    game.player_x = 10;
    game.player_y = 5;
    game.player_offset_x = 0;
    game.player_offset_y = 0;
    start_x = game_player_world_position_x(&game);
    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_AXIS;
    gamepad.control = 0u;
    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u || game.movement_held == 0 ||
        game.input_prompt_device != GAME_PROMPT_CONTROLLER)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    gamepad.value = 0;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_player_world_position_x(&game);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_player_world_position_x(&game) != stopped_x ||
        game.movement_held != 0)
        goto failure;
    controller++;

    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    count = game_input_release_all(
        &input, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (game.movement_held != 0) goto failure;
    controller++;

    game_input_shutdown(&input);
    if (keyboard_routes) *keyboard_routes = keyboard;
    if (controller_routes) *controller_routes = controller;
    return keyboard == 1 && controller == 2;

failure:
    game_input_shutdown(&input);
    return false;
}

static bool setup_input_encounter(game_state *game)
{
    if (!game) return false;
    game_init(game);
    game->area_id = 0;
    game->player_x = 10;
    game->player_y = 5;
    game->player_offset_x = 0;
    game->player_offset_y = 0;
    game->player_facing = GAME_PLAYER_RIGHT;
    return game_begin_encounter(game) == GAME_EVENT_ENCOUNTER;
}

static bool same_world_encounter_input_selftest(
    int *keyboard_routes, int *controller_routes)
{
    game_input input;
    game_state game;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    kittyin_gamepad_event gamepad = {0};
    size_t count;
    int active;
    int start_x;
    int stopped_x;
    int keyboard = 0;
    int controller = 0;

    if (!game_input_init(&input)) return false;
    if (!setup_input_encounter(&game)) goto failure;
    active = game.active_crew;
    start_x = game_crew_encounter_position_x(&game, active);
    key.key = 'd';
    key.shifted_key = 'd';
    key.base_layout_key = 'd';
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u || game.movement_held == 0 ||
        game.input_prompt_device != GAME_PROMPT_KEYBOARD)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    key.action = KITTYKB_ACTION_RELEASE;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_crew_encounter_position_x(&game, active);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_crew_encounter_position_x(&game, active) != stopped_x ||
        game.movement_held != 0 ||
        game.mode != GAME_MODE_ENCOUNTER)
        goto failure;
    keyboard++;

    if (!setup_input_encounter(&game)) goto failure;
    active = game.active_crew;
    start_x = game_crew_encounter_position_x(&game, active);
    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_AXIS;
    gamepad.control = 0u;
    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (count != 1u || game.movement_held == 0 ||
        game.input_prompt_device != GAME_PROMPT_CONTROLLER)
        goto failure;
    game_update(&game);
    game_update(&game);
    game_update(&game);
    gamepad.value = 0;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    stopped_x = game_crew_encounter_position_x(&game, active);
    game_update(&game);
    if (count != 1u ||
        stopped_x - start_x != CHUM_WORLD_MOVE_SPEED * 3 ||
        game_crew_encounter_position_x(&game, active) != stopped_x ||
        game.movement_held != 0 ||
        game.mode != GAME_MODE_ENCOUNTER)
        goto failure;
    controller++;

    gamepad.value = 12000;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    count = game_input_release_all(
        &input, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, &game, NULL, NULL, false);
    if (game.movement_held != 0) goto failure;
    controller++;

    game_input_shutdown(&input);
    if (keyboard_routes) *keyboard_routes = keyboard;
    if (controller_routes) *controller_routes = controller;
    return keyboard == 1 && controller == 2;

failure:
    game_input_shutdown(&input);
    return false;
}

typedef struct feedback_latency_report {
    int cases;
    int devices;
    int battle_speeds;
    int visible_worst;
    int audible_worst;
    int budget;
    int controls;
} feedback_latency_report;

static bool feedback_latency_visible(const game_state *game)
{
    return game->standard_attack_ticks > 0 || game->flash_ticks > 0 ||
           game->special_feedback.ticks > 0;
}

/*
 * Encounter entry arms its own presentation state. Every measurement must
 * start from a quiet frame, otherwise a zero-tick reading would prove
 * nothing about the action under test. The drain stays inside the first
 * 24-update hostile window so no hostile phase can re-arm feedback.
 */
static bool feedback_latency_drain(game_state *game)
{
    int tick;

    for (tick = 0; tick < 23; ++tick) {
        if (!feedback_latency_visible(game)) return true;
        game_update(game);
    }
    return !feedback_latency_visible(game);
}

static int feedback_latency_audio_events(const game_audio *audio)
{
    int total = 0;
    int bus;

    for (bus = 0; bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus)
        total += audio->trace.bus_events[bus];
    return total;
}

/*
 * CR-FEEL-004 instrument. Drives one committed attack through the real
 * semantic input boundary and measures how many fixed 30 Hz updates pass
 * before the renderer-visible state and the audio bus both carry the
 * response. The audio runtime is intentionally left zero-initialised so
 * the enqueue path is observed without a WAV bank; game_audio_play still
 * records the bus event before the mixer call.
 */
static bool feedback_latency_case(
    bool controller, game_battle_speed speed,
    int *visible_ticks, int *audible_ticks)
{
    game_input input;
    game_state game;
    game_audio audio;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    kittyin_gamepad_event gamepad = {0};
    size_t count;
    int baseline;
    int tick;
    int visible = -1;
    int audible = -1;

    memset(&audio, 0, sizeof audio);
    if (!game_input_init(&input)) return false;
    if (!setup_input_encounter(&game)) goto failure;
    game.accessibility_tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
    game.accessibility_battle_speed = speed;
    /* game_begin_encounter restores the full AP budget, so the measured
       action is never confounded by an AP-exhaustion hostile phase. */
    if (!feedback_latency_drain(&game)) goto failure;
    baseline = feedback_latency_audio_events(&audio);
    game.input_prompt_device =
        controller ? GAME_PROMPT_KEYBOARD : GAME_PROMPT_CONTROLLER;
    if (controller) {
        gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
        gamepad.gamepad = 0u;
        (void)kittyin_action_map_gamepad(
            &input.actions, &gamepad,
            actions, GAME_INPUT_EVENT_CAPACITY);
        gamepad.kind = KITTYIN_GAMEPAD_BUTTON;
        gamepad.control = 0u;
        gamepad.value = 1;
        count = kittyin_action_map_gamepad(
            &input.actions, &gamepad,
            actions, GAME_INPUT_EVENT_CAPACITY);
    } else {
        key.key = KITTYKB_KEY_ENTER;
        key.shifted_key = KITTYKB_KEY_ENTER;
        key.base_layout_key = KITTYKB_KEY_ENTER;
        key.action = KITTYKB_ACTION_PRESS;
        count = game_input_key(
            &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    }
    if (count != 1u) goto failure;
    handle_input_actions(
        &input, actions, count, &game, &audio, NULL, false);
    if (game.input_prompt_device !=
        (controller ? GAME_PROMPT_CONTROLLER : GAME_PROMPT_KEYBOARD))
        goto failure;
    for (tick = 0;
         tick <= CHUM_FEEDBACK_LATENCY_TICKS + 4; ++tick) {
        if (visible < 0 && feedback_latency_visible(&game))
            visible = tick;
        if (audible < 0 &&
            feedback_latency_audio_events(&audio) > baseline)
            audible = tick;
        if (visible >= 0 && audible >= 0) break;
        game_update(&game);
    }
    game_input_shutdown(&input);
    if (visible < 0 || audible < 0) return false;
    if (visible_ticks) *visible_ticks = visible;
    if (audible_ticks) *audible_ticks = audible;
    return true;

failure:
    game_input_shutdown(&input);
    return false;
}

/*
 * Negative control. Without the quick tactical assist an unaimed confirm
 * is rejected by game_tactical_action, so neither the renderer-visible
 * state nor the audio bus may move. This proves the instrument above can
 * observe the absence of feedback and is not vacuously passing.
 */
static bool feedback_latency_absent_case(void)
{
    game_input input;
    game_state game;
    game_audio audio;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    size_t count;
    int tick;
    bool quiet = true;

    memset(&audio, 0, sizeof audio);
    if (!game_input_init(&input)) return false;
    if (!setup_input_encounter(&game)) {
        game_input_shutdown(&input);
        return false;
    }
    game.accessibility_tactical_assist = GAME_TACTICAL_ASSIST_PREVIEW;
    if (!feedback_latency_drain(&game)) {
        game_input_shutdown(&input);
        return false;
    }
    key.key = KITTYKB_KEY_ENTER;
    key.shifted_key = KITTYKB_KEY_ENTER;
    key.base_layout_key = KITTYKB_KEY_ENTER;
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    if (count != 1u) {
        game_input_shutdown(&input);
        return false;
    }
    handle_input_actions(
        &input, actions, count, &game, &audio, NULL, false);
    for (tick = 0; tick <= CHUM_FEEDBACK_LATENCY_TICKS; ++tick) {
        if (feedback_latency_visible(&game) ||
            feedback_latency_audio_events(&audio) != 0)
            quiet = false;
        game_update(&game);
    }
    game_input_shutdown(&input);
    return quiet;
}

static bool feedback_latency_selftest(
    char *error, size_t error_size, feedback_latency_report *report)
{
    static const game_battle_speed speeds[3] = {
        GAME_BATTLE_SPEED_DELIBERATE,
        GAME_BATTLE_SPEED_NORMAL,
        GAME_BATTLE_SPEED_FAST
    };
    int device;
    int speed;

    if (!report) return false;
    memset(report, 0, sizeof *report);
    report->budget = CHUM_FEEDBACK_LATENCY_TICKS;
    report->devices = 2;
    report->battle_speeds = 3;
    for (device = 0; device < 2; ++device)
        for (speed = 0; speed < 3; ++speed) {
            int visible = 0;
            int audible = 0;
            if (!feedback_latency_case(
                    device == 1, speeds[speed], &visible, &audible)) {
                if (error && error_size)
                    (void)snprintf(
                        error, error_size,
                        "%s device at battle speed %d produced no "
                        "committed feedback within %d ticks",
                        device == 1 ? "controller" : "keyboard",
                        speed, CHUM_FEEDBACK_LATENCY_TICKS);
                return false;
            }
            if (visible > CHUM_FEEDBACK_LATENCY_TICKS ||
                audible > CHUM_FEEDBACK_LATENCY_TICKS) {
                if (error && error_size)
                    (void)snprintf(
                        error, error_size,
                        "feedback exceeded the %d tick budget: "
                        "visible=%d audible=%d",
                        CHUM_FEEDBACK_LATENCY_TICKS, visible, audible);
                return false;
            }
            if (visible > report->visible_worst)
                report->visible_worst = visible;
            if (audible > report->audible_worst)
                report->audible_worst = audible;
            report->cases++;
        }
    if (report->cases != 6) {
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "expected 6 measured cases, observed %d",
                report->cases);
        return false;
    }
    if (!feedback_latency_absent_case()) {
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "negative control observed feedback for a rejected "
                "action");
        return false;
    }
    report->controls = 1;
    return true;
}

static int feedback_latency_test(void)
{
    char error[160];
    feedback_latency_report report = {0};

    if (!feedback_latency_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL feedback-latency: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS feedback-latency budget=%d cases=%d devices=%d "
        "speeds=%d visible-worst=%d audible-worst=%d controls=%d\n",
        report.budget, report.cases, report.devices,
        report.battle_speeds, report.visible_worst,
        report.audible_worst, report.controls);
    return EXIT_SUCCESS;
}

#define WORLD_SCROLL_STOPS 5
#define WORLD_SCROLL_WALK_UPDATES 512
#define WORLD_SCROLL_CENTRE_ROW 5
#define WORLD_SCROLL_CENTRE_COLUMN 10
#define WORLD_SCROLL_DIAGONAL_UPDATES 3

typedef struct world_scroll_stop {
    const char *name;
    game_world_camera camera;
} world_scroll_stop;

typedef struct world_scroll_report {
    int world_width;
    int world_height;
    int view_width;
    int view_height;
    int extent_x_centi;
    int extent_y_centi;
    int clamp_x;
    int clamp_y;
    int stops;
    int camera_min_x;
    int camera_max_x;
    int camera_min_y;
    int camera_max_y;
    int travel_x;
    int travel_y;
    int travel_x_centi;
    int travel_y_centi;
    int integer_samples;
    int clamped_samples;
    int subcell_samples;
} world_scroll_report;

static bool world_scroll_fail(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

/*
 * CR-PRESENT-002 route primitive. Walks with the real held-movement
 * pipeline, so every sampled camera origin belongs to a position the
 * authored collision data actually allows. A negative target cell means
 * "hold until authored collision stops the walker"; otherwise the hold
 * releases once the player's cell on the moving axis reaches the target.
 */
static bool world_scroll_walk(
    game_state *game, int dx, int dy, int target_cell)
{
    int update;

    if (!game_set_movement_input(game, dx, dy, true)) return false;
    for (update = 0; update < WORLD_SCROLL_WALK_UPDATES; ++update) {
        int before_x = game_player_world_position_x(game);
        int before_y = game_player_world_position_y(game);
        int cell = dx != 0 ? game->player_x : game->player_y;
        if (target_cell >= 0 &&
            (dx + dy > 0 ? cell >= target_cell : cell <= target_cell))
            break;
        game_update(game);
        if (game->mode != GAME_MODE_WORLD) break;
        if (game_player_world_position_x(game) == before_x &&
            game_player_world_position_y(game) == before_y)
            break;
    }
    (void)game_set_movement_input(game, dx, dy, false);
    return game->mode == GAME_MODE_WORLD && game->area_id == 0;
}

/*
 * Diagonal traversal advances CHUM_WORLD_DIAGONAL_SPEED units per axis
 * per update, and that stride does not divide a logical pixel. Holding
 * both axes therefore parks the walker on a subcell position whose raw
 * camera is fractional, which is the only way the whole-pixel floor can
 * be observed doing work rather than assumed.
 */
static bool world_scroll_walk_diagonal(
    game_state *game, int dx, int dy, int updates)
{
    int update;

    if (!game_set_movement_input(game, dx, 0, true) ||
        !game_set_movement_input(game, 0, dy, true))
        return false;
    for (update = 0; update < updates; ++update) {
        game_update(game);
        if (game->mode != GAME_MODE_WORLD) break;
    }
    (void)game_set_movement_input(game, dx, 0, false);
    (void)game_set_movement_input(game, 0, dy, false);
    return game->mode == GAME_MODE_WORLD && game->area_id == 0;
}

static bool world_scroll_stop_valid(
    const world_scroll_stop *stop, const game_world_camera *metrics)
{
    const game_world_camera *camera = &stop->camera;

    return camera->world_width == metrics->world_width &&
           camera->world_height == metrics->world_height &&
           camera->view_width == metrics->view_width &&
           camera->view_height == metrics->view_height &&
           camera->max_x == metrics->max_x &&
           camera->max_y == metrics->max_y;
}

static bool world_scroll_record(
    const game_state *game, world_scroll_stop *stop, const char *name)
{
    stop->name = name;
    return game_world_camera_sample(game, &stop->camera);
}

/*
 * CR-PRESENT-002 instrument. Measures the authored scroll extent against
 * the renderer's own viewport, then walks a fixed five-stop route to the
 * four world extremes and the centre, sampling the camera the renderer
 * configures at every stop. The route proves the declared extent is
 * camera-reachable rather than merely declared, and every sample must be
 * clamped inside the world and land on a whole logical pixel.
 */
static bool world_scroll_selftest(
    char *error, size_t error_size, world_scroll_report *report)
{
    world_scroll_stop stops[WORLD_SCROLL_STOPS];
    game_world_camera metrics;
    game_state game;
    int index;

    if (!report) return false;
    memset(report, 0, sizeof *report);
    memset(stops, 0, sizeof stops);
    memset(&metrics, 0, sizeof metrics);
    game_init(&game);
    if (game.mode != GAME_MODE_WORLD)
        return world_scroll_fail(
            error, error_size, "route did not start in the world");
    if (!game_world_camera_sample(&game, &metrics))
        return world_scroll_fail(
            error, error_size, "renderer camera sample is unavailable");
    if (metrics.view_width <= 0 || metrics.view_height <= 0)
        return world_scroll_fail(
            error, error_size, "renderer viewport is degenerate");
    report->world_width = metrics.world_width;
    report->world_height = metrics.world_height;
    report->view_width = metrics.view_width;
    report->view_height = metrics.view_height;
    report->clamp_x = metrics.max_x;
    report->clamp_y = metrics.max_y;
    /* The threshold is strict on both axes: a world exactly two
       viewports wide or tall does not satisfy CR-PRESENT-002. */
    if (metrics.world_width <= 2 * metrics.view_width ||
        metrics.world_height <= 2 * metrics.view_height)
        return world_scroll_fail(
            error, error_size,
            "world does not exceed two viewports on both axes");
    if (metrics.max_x != metrics.world_width - metrics.view_width ||
        metrics.max_y != metrics.world_height - metrics.view_height)
        return world_scroll_fail(
            error, error_size, "camera clamp is not the world bound");
    report->extent_x_centi =
        metrics.world_width * 100 / metrics.view_width;
    report->extent_y_centi =
        metrics.world_height * 100 / metrics.view_height;

    if (!world_scroll_walk(&game, -1, 0, -1) ||
        !world_scroll_record(&game, &stops[0], "west"))
        return world_scroll_fail(
            error, error_size, "west leg left the authored world");
    if (!world_scroll_walk(&game, 0, -1, -1) ||
        !world_scroll_record(&game, &stops[1], "north"))
        return world_scroll_fail(
            error, error_size, "north leg left the authored world");
    if (!world_scroll_walk(&game, 1, 0, -1) ||
        !world_scroll_record(&game, &stops[2], "east"))
        return world_scroll_fail(
            error, error_size, "east leg left the authored world");
    if (!world_scroll_walk(&game, -1, 0, -1) ||
        !world_scroll_walk(&game, 0, 1, -1) ||
        !world_scroll_record(&game, &stops[3], "south"))
        return world_scroll_fail(
            error, error_size, "south leg left the authored world");
    if (!world_scroll_walk(
            &game, 0, -1, WORLD_SCROLL_CENTRE_ROW) ||
        !world_scroll_walk(
            &game, 1, 0, WORLD_SCROLL_CENTRE_COLUMN) ||
        !world_scroll_walk_diagonal(
            &game, 1, 1, WORLD_SCROLL_DIAGONAL_UPDATES) ||
        !world_scroll_record(&game, &stops[4], "centre"))
        return world_scroll_fail(
            error, error_size, "centre leg left the authored world");

    for (index = 0; index < WORLD_SCROLL_STOPS; ++index) {
        const game_world_camera *camera = &stops[index].camera;
        int origin_x;
        int origin_y;
        if (!stops[index].name ||
            !world_scroll_stop_valid(&stops[index], &metrics))
            return world_scroll_fail(
                error, error_size, "camera metrics drifted mid-route");
        /* Clamped: never negative, never past world minus viewport. */
        if (camera->origin_x < 0.0f || camera->origin_y < 0.0f ||
            camera->origin_x > (float)camera->max_x ||
            camera->origin_y > (float)camera->max_y) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "camera escaped the clamp at the %s stop",
                    stops[index].name);
            return false;
        }
        if (camera->clamped_x < 0.0f || camera->clamped_y < 0.0f ||
            camera->clamped_x > (float)camera->max_x ||
            camera->clamped_y > (float)camera->max_y) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "camera clamp ran after the floor at the %s stop",
                    stops[index].name);
            return false;
        }
        report->clamped_samples++;
        /* Integer: the published origin is a whole pixel and is exactly
           the floor of the clamped camera, so a camera that stopped
           flooring cannot report an already-integral value. */
        if (camera->origin_x != floorf(camera->origin_x) ||
            camera->origin_y != floorf(camera->origin_y) ||
            camera->origin_x != floorf(camera->clamped_x) ||
            camera->origin_y != floorf(camera->clamped_y)) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size,
                    "camera origin is not a whole pixel at the %s stop",
                    stops[index].name);
            return false;
        }
        report->integer_samples++;
        /* Subcell evidence: at least one stop must sit on a fractional
           raw camera, otherwise the whole-pixel proof above is vacuous. */
        if (camera->clamped_x != camera->origin_x ||
            camera->clamped_y != camera->origin_y)
            report->subcell_samples++;
        origin_x = (int)camera->origin_x;
        origin_y = (int)camera->origin_y;
        if (report->stops == 0) {
            report->camera_min_x = origin_x;
            report->camera_max_x = origin_x;
            report->camera_min_y = origin_y;
            report->camera_max_y = origin_y;
        } else {
            if (origin_x < report->camera_min_x)
                report->camera_min_x = origin_x;
            if (origin_x > report->camera_max_x)
                report->camera_max_x = origin_x;
            if (origin_y < report->camera_min_y)
                report->camera_min_y = origin_y;
            if (origin_y > report->camera_max_y)
                report->camera_max_y = origin_y;
        }
        report->stops++;
    }
    if (report->stops != WORLD_SCROLL_STOPS)
        return world_scroll_fail(
            error, error_size, "route did not record every stop");
    report->travel_x = report->camera_max_x - report->camera_min_x;
    report->travel_y = report->camera_max_y - report->camera_min_y;
    report->travel_x_centi =
        report->travel_x * 100 / metrics.view_width;
    report->travel_y_centi =
        report->travel_y * 100 / metrics.view_height;
    /* Reachability: the camera itself must cross more than one whole
       viewport on each axis, otherwise the extent would be declared by
       the map data and never observed by the camera. */
    if (report->travel_x <= metrics.view_width ||
        report->travel_y <= metrics.view_height)
        return world_scroll_fail(
            error, error_size,
            "camera travel did not exceed one viewport on both axes");
    if (report->camera_min_x != 0 || report->camera_min_y != 0)
        return world_scroll_fail(
            error, error_size,
            "camera never reached the north-west clamp");
    if (report->camera_max_x != metrics.max_x)
        return world_scroll_fail(
            error, error_size, "camera never reached the east clamp");
    if (report->subcell_samples < 1)
        return world_scroll_fail(
            error, error_size,
            "route never sampled a subcell camera position");
    return true;
}

static int world_scroll_test(void)
{
    char error[160];
    world_scroll_report report = {0};

    if (!world_scroll_selftest(error, sizeof error, &report)) {
        (void)fprintf(stderr, "FAIL world-scroll: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS world-scroll world=%dx%d view=%dx%d "
        "extent=%d.%02dx%d.%02d "
        "clamp=%dx%d stops=%d camera-x=%d..%d camera-y=%d..%d "
        "travel=%dx%d views=%d.%02dx%d.%02d integer=%d clamped=%d "
        "subcell=%d\n",
        report.world_width, report.world_height,
        report.view_width, report.view_height,
        report.extent_x_centi / 100, report.extent_x_centi % 100,
        report.extent_y_centi / 100, report.extent_y_centi % 100,
        report.clamp_x, report.clamp_y, report.stops,
        report.camera_min_x, report.camera_max_x,
        report.camera_min_y, report.camera_max_y,
        report.travel_x, report.travel_y,
        report.travel_x_centi / 100, report.travel_x_centi % 100,
        report.travel_y_centi / 100, report.travel_y_centi % 100,
        report.integer_samples, report.clamped_samples,
        report.subcell_samples);
    return EXIT_SUCCESS;
}

typedef struct inventory_verbs_report {
    int verbs;
    int invalid_cases;
    int protected_rejections;
    int controller_events;
} inventory_verbs_report;

static bool inventory_verbs_fail(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

static void controller_press(
    game_state *game, uint32_t key, int *event_count)
{
    kittykb_event event = {0};
    event.key = key;
    event.shifted_key = key;
    event.base_layout_key = key;
    event.action = KITTYKB_ACTION_PRESS;
    handle_key(&event, game, NULL, NULL, false);
    if (event_count) (*event_count)++;
}

typedef struct runner_loadout_controller_report {
    int quick_actions;
    int ownership_rejections;
    int controller_events;
} runner_loadout_controller_report;

static bool runner_loadout_controller_selftest(
    char *error, size_t error_size,
    runner_loadout_controller_report *report)
{
    runner_loadout_controller_report result = {0};
    game_state game;
    uint64_t other_equipment;
    int action_points;

    game_init(&game);
    game.crew[0].owned_equipment_mask |=
        (UINT64_C(1) << 1) | (UINT64_C(1) << 3);
    other_equipment = game.crew[1].owned_equipment_mask;
    controller_press(&game, 'z', &result.controller_events);
    if (game.crew[0].weapon_id != 1 ||
        game.crew[1].owned_equipment_mask != other_equipment)
        return inventory_verbs_fail(
            error, error_size,
            "weapon quick key crossed runner ownership");
    result.quick_actions++;
    controller_press(&game, 'x', &result.controller_events);
    if (game.crew[0].armor_id != 3 ||
        game.crew[1].owned_equipment_mask != other_equipment)
        return inventory_verbs_fail(
            error, error_size,
            "armor quick key crossed runner ownership");
    result.quick_actions++;

    game_init(&game);
    controller_press(&game, 'c', &result.controller_events);
    if (game.crew[0].known_spell_mask != 0u ||
        game.crew[0].active_spell != -1)
        return inventory_verbs_fail(
            error, error_size,
            "spell quick key prepared an unowned spell");
    result.ownership_rejections++;
    game.crew[2].known_spell_mask =
        (UINT32_C(1) << 0) | (UINT32_C(1) << 4);
    game.crew[2].active_spell = 0;
    game.crew[2].skills[CHUM_SKILL_MAGIC] = 6;
    game.active_crew = 2;
    controller_press(&game, 'c', &result.controller_events);
    if (game.crew[2].active_spell != 4 ||
        game.crew[0].active_spell != -1)
        return inventory_verbs_fail(
            error, error_size,
            "spell-cycle key did not stay on the selected runner");
    result.quick_actions++;
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER)
        return inventory_verbs_fail(
            error, error_size,
            "spell quick-key encounter did not start");
    game.active_crew = 2;
    game.crew[2].active_spell = 4;
    action_points = game.action_points;
    controller_press(&game, 'l', &result.controller_events);
    if (game.action_points != action_points - 2 ||
        game.crew[2].sustained_spell != 4)
        return inventory_verbs_fail(
            error, error_size,
            "spell-cast key did not execute the selected spell");
    result.quick_actions++;
    controller_press(&game, 'u', &result.controller_events);
    if (game.crew[2].sustained_spell != -1 ||
        game.crew[2].magic_barrier != 0)
        return inventory_verbs_fail(
            error, error_size,
            "spell-release key left the runner loadout sustained");
    result.quick_actions++;

    game_init(&game);
    if (game_begin_encounter(&game) != GAME_EVENT_ENCOUNTER ||
        game_enter_matrix(&game) != GAME_EVENT_MATRIX ||
        game.matrix_operator != 1)
        return inventory_verbs_fail(
            error, error_size,
            "program quick-key Matrix fixture did not start");
    game.crew[1].active_program_mask &=
        ~(UINT32_C(1) << CHUM_PROGRAM_SLEAZE);
    action_points = game.matrix_ap;
    controller_press(&game, '2', &result.controller_events);
    if (game.matrix_ap != action_points ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SLEAZE] != 0)
        return inventory_verbs_fail(
            error, error_size,
            "program quick key executed an inactive program");
    result.ownership_rejections++;
    game.crew[1].active_program_mask |=
        UINT32_C(1) << CHUM_PROGRAM_SLEAZE;
    game.trace = 20;
    controller_press(&game, '1', &result.controller_events);
    if (game.matrix_program != CHUM_PROGRAM_SPOOF ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPOOF] <= 0)
        return inventory_verbs_fail(
            error, error_size,
            "Spoof quick key did not execute the operator loadout");
    result.quick_actions++;
    controller_press(&game, '2', &result.controller_events);
    if (game.matrix_program != CHUM_PROGRAM_SLEAZE ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SLEAZE] <= 0)
        return inventory_verbs_fail(
            error, error_size,
            "Sleaze quick key did not execute the operator loadout");
    result.quick_actions++;
    game.matrix_ice_id = CHUM_ICE_BLACK;
    game.matrix_ice_hp = 100;
    controller_press(&game, '3', &result.controller_events);
    if (game.matrix_program != CHUM_PROGRAM_SPIKE ||
        game.matrix_ice_hp >= 100 ||
        game.crew[1].program_cooldown[CHUM_PROGRAM_SPIKE] <= 0)
        return inventory_verbs_fail(
            error, error_size,
            "Spike quick key did not execute the operator loadout");
    result.quick_actions++;

    if (result.quick_actions != 8 ||
        result.ownership_rejections != 2 ||
        result.controller_events != 10)
        return inventory_verbs_fail(
            error, error_size,
            "controller runner-loadout coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static int runner_loadout_test(void)
{
    char error[160];
    chum_runner_loadout_report native = {0};
    runner_loadout_controller_report controller = {0};
    if (!game_runner_loadout_selftest(
            error, sizeof error, &native)) {
        (void)fprintf(
            stderr, "FAIL runner loadouts: %s\n", error);
        return EXIT_FAILURE;
    }
    if (!runner_loadout_controller_selftest(
            error, sizeof error, &controller)) {
        (void)fprintf(
            stderr, "FAIL runner loadout controls: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS runner-loadouts runners=%d families=%d transfers=%d "
        "loadouts=%d quick=%d rejected=%d controller=%d "
        "controller-rejected=%d roundtrips=%d\n",
        native.runners, native.ownership_families,
        native.transfer_paths, native.loadout_paths,
        native.quick_actions, native.ownership_rejections,
        controller.quick_actions, controller.ownership_rejections,
        native.roundtrips);
    return EXIT_SUCCESS;
}

static bool inventory_verbs_controller_selftest(
    char *error, size_t error_size, inventory_verbs_report *report)
{
    inventory_verbs_report result = {0};
    game_state game;
    int before;
    int index;

    game_init(&game);
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 'd', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    controller_press(&game, 'w', &result.controller_events);
    if (game.mode != GAME_MODE_INVENTORY ||
        game.economy_owner != 0 ||
        game.economy_section != CHUM_INVENTORY_ITEMS ||
        game.economy_cursor != 0)
        return inventory_verbs_fail(
            error, error_size,
            "controller inspection did not select a personal item");
    result.verbs++;

    game.crew[0].hp -= 10;
    before = game.crew[0].inventory[0];
    controller_press(&game, 'u', &result.controller_events);
    if (game.crew[0].inventory[0] != before - 1 ||
        game.crew[0].hp != game.crew[0].max_hp)
        return inventory_verbs_fail(
            error, error_size,
            "controller use did not consume and apply the item");
    result.verbs++;
    game.crew[0].inventory[0] = 1;
    before = game.crew[0].hp;
    controller_press(&game, 'u', &result.controller_events);
    if (game.crew[0].inventory[0] != 1 ||
        game.crew[0].hp != before)
        return inventory_verbs_fail(
            error, error_size,
            "invalid controller use mutated a full-health runner");
    result.invalid_cases++;

    game.crew[0].owned_equipment_mask |= UINT64_C(1) << 1;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    controller_press(
        &game, KITTYKB_KEY_ENTER, &result.controller_events);
    if (game.economy_section != CHUM_INVENTORY_EQUIPMENT ||
        game.economy_cursor != 1 ||
        game.crew[0].weapon_id != 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller equip did not select the owned weapon");
    result.verbs++;
    controller_press(&game, 's', &result.controller_events);
    controller_press(
        &game, KITTYKB_KEY_ENTER, &result.controller_events);
    if (game.economy_cursor != 2 ||
        game.crew[0].weapon_id != 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller equip accepted an unowned weapon");
    result.invalid_cases++;
    controller_press(&game, 'i', &result.controller_events);

    game.area_id = 1;
    game.player_x = game_content_area(1)->entry_x;
    game.player_y = game_content_area(1)->entry_y;
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    before = game.crew[1].inventory[1];
    controller_press(&game, 't', &result.controller_events);
    if (game.crew[0].inventory[1] != 0 ||
        game.crew[1].inventory[1] != before + 1)
        return inventory_verbs_fail(
            error, error_size,
            "field controller trade did not reach the next runner");
    result.verbs++;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 's', &result.controller_events);
    {
        uint64_t source = game.crew[0].owned_equipment_mask;
        uint64_t destination = game.crew[1].owned_equipment_mask;
        controller_press(&game, 't', &result.controller_events);
        if (game.crew[0].owned_equipment_mask != source ||
            game.crew[1].owned_equipment_mask != destination)
            return inventory_verbs_fail(
                error, error_size,
                "controller trade moved an equipped weapon");
    }
    result.invalid_cases++;

    game_init(&game);
    game.stash_ammo[0] = game_content_ammo(0)->bundle + 1;
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    before = game.crew[0].ammo[0];
    controller_press(&game, 't', &result.controller_events);
    if (game.stash_ammo[0] != game_content_ammo(0)->bundle ||
        game.crew[0].ammo[0] != before + 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller ammunition split did not move one round");
    result.verbs++;
    controller_press(&game, 'r', &result.controller_events);
    if (game.stash_ammo[0] != 0 ||
        game.crew[0].ammo[0] !=
            before + 1 + game_content_ammo(0)->bundle)
        return inventory_verbs_fail(
            error, error_size,
            "controller ammunition distribution missed its bundle");
    result.verbs++;
    game.stash_ammo[0] = 0;
    before = game.crew[0].ammo[0];
    controller_press(&game, 't', &result.controller_events);
    if (game.stash_ammo[0] != 0 ||
        game.crew[0].ammo[0] != before)
        return inventory_verbs_fail(
            error, error_size,
            "empty controller split mutated ammunition");
    result.invalid_cases++;
    game.stash_ammo[0] = game_content_ammo(0)->bundle - 1;
    controller_press(&game, 'r', &result.controller_events);
    if (game.stash_ammo[0] != game_content_ammo(0)->bundle - 1 ||
        game.crew[0].ammo[0] != before)
        return inventory_verbs_fail(
            error, error_size,
            "short controller bundle mutated ammunition");
    result.invalid_cases++;

    game_init(&game);
    controller_press(&game, 'i', &result.controller_events);
    controller_press(&game, 'd', &result.controller_events);
    before = game.crew[0].inventory[0];
    controller_press(&game, 'g', &result.controller_events);
    if (game.crew[0].inventory[0] != before - 1)
        return inventory_verbs_fail(
            error, error_size,
            "controller drop did not remove the selected item");
    result.verbs++;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    {
        uint64_t owned = game.crew[0].owned_equipment_mask;
        controller_press(&game, 'g', &result.controller_events);
        if (game.crew[0].owned_equipment_mask != owned)
            return inventory_verbs_fail(
                error, error_size,
                "controller drop removed equipped gear");
    }
    result.invalid_cases++;

    game_init(&game);
    game.crew[0].owned_equipment_mask |= UINT64_C(1) << 3;
    game.crew[0].armor_id = 3;
    game.player_x = 4;
    game.player_y = 2;
    controller_press(&game, 'v', &result.controller_events);
    before = game.credits;
    controller_press(&game, 'z', &result.controller_events);
    if (game.mode != GAME_MODE_VENDOR ||
        game.crew[0].inventory[0] != 0 ||
        game.credits <= before)
        return inventory_verbs_fail(
            error, error_size,
            "controller sale did not exchange the selected item");
    result.verbs++;
    controller_press(&game, 'x', &result.controller_events);
    controller_press(&game, 'x', &result.controller_events);
    for (index = 0; index < 3; ++index)
        controller_press(&game, 's', &result.controller_events);
    before = game.credits;
    controller_press(&game, 'z', &result.controller_events);
    if ((game.crew[0].owned_equipment_mask &
         (UINT32_C(1) << 3)) == 0u ||
        game.credits != before)
        return inventory_verbs_fail(
            error, error_size,
            "controller sale accepted equipped armor");
    result.invalid_cases++;

    game_init(&game);
    game.key_item_mask = UINT32_C(1);
    game.crew[0].matrix_file_mask = UINT32_C(1);
    controller_press(&game, 't', &result.controller_events);
    for (index = 0; index < 6; ++index)
        controller_press(&game, 'd', &result.controller_events);
    controller_press(&game, 'g', &result.controller_events);
    if (game.key_item_mask != UINT32_C(1))
        return inventory_verbs_fail(
            error, error_size,
            "controller drop removed a protected key item");
    result.invalid_cases++;
    result.protected_rejections++;
    controller_press(&game, 'z', &result.controller_events);
    if (game.key_item_mask != UINT32_C(1))
        return inventory_verbs_fail(
            error, error_size,
            "controller sale removed a protected key item");
    result.invalid_cases++;
    result.protected_rejections++;
    controller_press(&game, 'd', &result.controller_events);
    before = game.credits;
    controller_press(&game, 'g', &result.controller_events);
    if (game.crew[0].matrix_file_mask != UINT32_C(1))
        return inventory_verbs_fail(
            error, error_size,
            "controller delete removed mission-bound data");
    result.invalid_cases++;
    result.protected_rejections++;
    controller_press(&game, 'z', &result.controller_events);
    if (game.crew[0].matrix_file_mask != UINT32_C(1) ||
        game.credits != before)
        return inventory_verbs_fail(
            error, error_size,
            "controller sale removed mission-bound data");
    result.invalid_cases++;
    result.protected_rejections++;

    if (result.verbs != 8 ||
        result.invalid_cases != 11 ||
        result.protected_rejections != 4 ||
        result.controller_events != 52)
        return inventory_verbs_fail(
            error, error_size,
            "controller inventory verb coverage is incomplete");
    if (report) *report = result;
    if (error && error_size) error[0] = '\0';
    return true;
}

static int inventory_verbs_test(void)
{
    char error[160];
    inventory_verbs_report report = {0};
    if (!inventory_verbs_controller_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL inventory verbs: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS inventory-verbs verbs=%d invalid=%d protected=%d "
        "controller-events=%d\n",
        report.verbs, report.invalid_cases,
        report.protected_rejections, report.controller_events);
    return EXIT_SUCCESS;
}

static bool input_walk_keyboard_cancel(game_state *game)
{
    game_input input;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event key = {0};
    size_t count;

    if (!game || !game_input_init(&input)) return false;
    key.key = KITTYKB_KEY_ESCAPE;
    key.shifted_key = KITTYKB_KEY_ESCAPE;
    key.base_layout_key = KITTYKB_KEY_ESCAPE;
    key.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        &input, &key, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, game, NULL, NULL, false);
    game_input_shutdown(&input);
    return count == 1u &&
           game->input_prompt_device == GAME_PROMPT_KEYBOARD;
}

static bool input_walk_controller_cancel(game_state *game)
{
    game_input input;
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event gamepad = {0};
    size_t count;

    if (!game || !game_input_init(&input)) return false;
    gamepad.kind = KITTYIN_GAMEPAD_CONNECTED;
    gamepad.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    gamepad.kind = KITTYIN_GAMEPAD_BUTTON;
    gamepad.control = 1u;
    gamepad.value = 1;
    count = kittyin_action_map_gamepad(
        &input.actions, &gamepad,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        &input, actions, count, game, NULL, NULL, false);
    game_input_shutdown(&input);
    return count == 1u &&
           game->input_prompt_device == GAME_PROMPT_CONTROLLER;
}

static bool input_walk_prompts_differ(
    const game_state *keyboard, const game_state *controller)
{
    ki_td_soft_renderer renderer = {0};
    uint8_t *keyboard_pixels;
    size_t pixel_bytes;
    bool differs = false;

    if (!keyboard || !controller ||
        !ki_td_soft_renderer_init(
            &renderer, GAME_LOGICAL_WIDTH, GAME_LOGICAL_HEIGHT))
        return false;
    pixel_bytes = (size_t)renderer.width *
                  (size_t)renderer.height * 4u;
    keyboard_pixels = malloc(pixel_bytes);
    if (keyboard_pixels &&
        game_render(&renderer, keyboard)) {
        (void)memcpy(
            keyboard_pixels, renderer.rgba, pixel_bytes);
        if (game_render(&renderer, controller))
            differs = memcmp(
                keyboard_pixels, renderer.rgba, pixel_bytes) != 0;
    }
    free(keyboard_pixels);
    ki_td_soft_renderer_destroy(&renderer);
    return differs;
}

static int controller_input_test(void)
{
    game_input_mapper_report mapper = {0};
    char error[160];
    int walks = 0;
    int prompts = 0;
    int mode;

    if (!game_input_mapper_selftest(
            error, sizeof error, &mapper)) {
        (void)fprintf(
            stderr, "FAIL controller input: %s\n", error);
        return EXIT_FAILURE;
    }
    for (mode = GAME_MODE_WORLD; mode <= GAME_MODE_TERMINAL; ++mode) {
        game_state before;
        game_state keyboard;
        game_state controller;

        if (!game_prepare_input_mode_fixture(
                &before, (game_mode)mode)) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d fixture failed\n",
                mode);
            return EXIT_FAILURE;
        }
        keyboard = before;
        controller = before;
        if (!input_walk_keyboard_cancel(&keyboard) ||
            !input_walk_controller_cancel(&controller)) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d action walk failed\n",
                mode);
            return EXIT_FAILURE;
        }
        walks += 2;
        if (memcmp(&before, &keyboard, sizeof before) == 0 ||
            memcmp(&before, &controller, sizeof before) == 0) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d did not respond\n",
                mode);
            return EXIT_FAILURE;
        }
        if (!input_walk_prompts_differ(&keyboard, &controller)) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d prompt did not switch\n",
                mode);
            return EXIT_FAILURE;
        }
        prompts++;
        controller.input_prompt_device = GAME_PROMPT_KEYBOARD;
        if (memcmp(&keyboard, &controller, sizeof keyboard) != 0) {
            (void)fprintf(
                stderr,
                "FAIL controller input: mode %d devices diverged\n",
                mode);
            return EXIT_FAILURE;
        }
    }
    (void)printf(
        "PASS controller-input actions=%d modes=%d devices=%d "
        "walks=%d prompts=%d hotplug=%d remaps=%d deadzone=%d "
        "repeats=%d modal-gates=%d\n",
        mapper.actions, mapper.mode_commands, mapper.devices,
        walks, prompts, mapper.hotplug_checks, mapper.remap_checks,
        mapper.dead_zone_checks, mapper.repeat_checks,
        mapper.modal_gate_checks);
    return EXIT_SUCCESS;
}

static int controls_check(const char *path)
{
    game_input input;
    char error[160];
    size_t bindings;

    if (!game_input_init(&input)) {
        (void)fprintf(
            stderr, "FAIL controls: default bindings are invalid\n");
        return EXIT_FAILURE;
    }
    if (!game_input_load_config(
            &input, path, true, error, sizeof error)) {
        (void)fprintf(stderr, "FAIL controls: %s\n", error);
        game_input_shutdown(&input);
        return EXIT_FAILURE;
    }
    bindings = input.actions.binding_count;
    game_input_shutdown(&input);
    (void)printf(
        "PASS controls game=%s schema=%d bindings=%zu\n",
        GAME_PROFILE.id, GAME_INPUT_CONFIG_VERSION, bindings);
    return EXIT_SUCCESS;
}

static int accessibility_check(const char *path)
{
    game_accessibility_settings settings;
    char error[160];

    game_accessibility_settings_init(&settings);
    if (!game_accessibility_load_config(
            &settings, path, true, error, sizeof error)) {
        (void)fprintf(stderr, "FAIL accessibility: %s\n", error);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS accessibility-config game=%s schema=%d "
        "text=%s battle=%s motion=%s flash=%s hold=%s tactical=%s\n",
        GAME_PROFILE.id, GAME_ACCESSIBILITY_CONFIG_VERSION,
        game_accessibility_text_speed_name(settings.text_speed),
        game_accessibility_battle_speed_name(settings.battle_speed),
        settings.reduced_motion ? "reduced" : "full",
        settings.reduced_flash ? "reduced" : "full",
        game_accessibility_hold_mode_name(settings.hold_actions),
        game_accessibility_tactical_assist_name(
            settings.tactical_assist));
    return EXIT_SUCCESS;
}

static bool accessibility_render_hash(
    const game_state *game, int width, int height, uint32_t *hash)
{
    ki_td_soft_renderer renderer = {0};
    uint8_t *rgba;
    bool valid = false;

    if (!game || !hash ||
        !ki_td_soft_renderer_init(&renderer, width, height))
        return false;
    if (game_render(&renderer, game)) {
        rgba = ki_td_soft_pack_rgba(&renderer);
        if (rgba) {
            *hash = kilixstate_crc32(rgba, renderer.rgba_size);
            valid = true;
        }
    }
    ki_td_soft_renderer_destroy(&renderer);
    return valid;
}

static bool accessibility_capture(
    const game_state *game, const char *path, const char *scenario,
    int width, int height, uint32_t *hash)
{
    ki_td_soft_renderer renderer = {0};
    uint8_t *rgba;
    bool valid = false;

    if (!game || !path || !scenario || !hash ||
        !ki_td_soft_renderer_init(&renderer, width, height))
        return false;
    if (game_render(&renderer, game)) {
        rgba = ki_td_soft_pack_rgba(&renderer);
        if (rgba) {
            *hash = kilixstate_crc32(rgba, renderer.rgba_size);
            valid = write_scenario_render(
                &renderer, path, scenario);
        }
    }
    ki_td_soft_renderer_destroy(&renderer);
    return valid;
}

static bool matrix_ui_keyboard_press(
    game_input *input, game_state *game, uint32_t key, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittykb_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.key = key;
    event.shifted_key = key;
    event.base_layout_key = key;
    event.action = KITTYKB_ACTION_PRESS;
    count = game_input_key(
        input, &event, actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.action = KITTYKB_ACTION_RELEASE;
    count = game_input_key(
        input, &event, actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool matrix_ui_controller_connect(game_input *input)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};

    if (!input) return false;
    event.kind = KITTYIN_GAMEPAD_CONNECTED;
    event.gamepad = 0u;
    (void)kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    return true;
}

static bool matrix_ui_controller_button(
    game_input *input, game_state *game, uint8_t button, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.kind = KITTYIN_GAMEPAD_BUTTON;
    event.gamepad = 0u;
    event.control = button;
    event.value = 1;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.value = 0;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool matrix_ui_controller_right(
    game_input *input, game_state *game, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.kind = KITTYIN_GAMEPAD_AXIS;
    event.gamepad = 0u;
    event.control = 0u;
    event.value = 12000;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.value = 0;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool equipment_preview_controller_down(
    game_input *input, game_state *game, int *presses)
{
    kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
    kittyin_gamepad_event event = {0};
    size_t count;

    if (!input || !game) return false;
    event.kind = KITTYIN_GAMEPAD_AXIS;
    event.gamepad = 0u;
    event.control = 1u;
    event.value = 12000;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    if (count == 0u) return false;
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    event.value = 0;
    count = kittyin_action_map_gamepad(
        &input->actions, &event,
        actions, GAME_INPUT_EVENT_CAPACITY);
    handle_input_actions(
        input, actions, count, game, NULL, NULL, false);
    if (presses) (*presses)++;
    return true;
}

static bool matrix_ui_prepare_display(game_state *game)
{
    chum_crew_member *operator;

    if (!game ||
        !game_prepare_input_mode_fixture(game, GAME_MODE_MATRIX) ||
        game->matrix_operator < 0 ||
        game->matrix_operator >= CHUM_CREW_COUNT)
        return false;
    operator = &game->crew[game->matrix_operator];
    game->matrix_mapped_low = UINT32_MAX;
    game->matrix_mapped_high = UINT32_C(7);
    game->matrix_x = 2;
    game->matrix_y = 1;
    if (game_matrix_node(game, game->matrix_x, game->matrix_y) != 'I')
        return false;
    game->matrix_ap = 3;
    game->matrix_persona =
        game->matrix_persona_max > 9 ?
        game->matrix_persona_max - 9 : game->matrix_persona_max;
    game->matrix_shield = 7;
    game->trace = 58;
    game->matrix_trace_stage = CHUM_TRACE_ESCALATED;
    game->matrix_ice_id = CHUM_ICE_BLACK;
    game->matrix_ice_hp = 34;
    game->matrix_blocked = 1;
    game->matrix_program = CHUM_PROGRAM_SPIKE;
    operator->program_cooldown[CHUM_PROGRAM_SPIKE] = 2;
    operator->matrix_file_mask =
        (UINT32_C(1) << 6u) | (UINT32_C(1) << 7u);
    (void)snprintf(
        game->message, sizeof game->message,
        "BLACK TIDE blocks this node; choose an active response.");
    return true;
}

static bool matrix_ui_prepare_animation(
    game_state *game, chum_matrix_ice_family family,
    chum_matrix_visual_state state)
{
    const chum_matrix_ice *ice;
    chum_crew_member *operator;
    if (!matrix_ui_prepare_display(game) ||
        family < CHUM_ICE_PROBE || family > CHUM_ICE_BLACK ||
        state < CHUM_MATRIX_VISUAL_IDLE ||
        state > CHUM_MATRIX_VISUAL_DEFEATED)
        return false;
    ice = game_content_matrix_ice((int)family);
    if (!ice || ice->family != family)
        return false;
    operator = &game->crew[game->matrix_operator];
    game->matrix_ice_id = (int)family;
    game->matrix_ice_hp = ice->integrity;
    game->matrix_blocked = 0;
    game->matrix_shield = state == CHUM_MATRIX_VISUAL_ATTACK ? 0 : 7;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_NONE,
        CHUM_SPECIAL_APPLIED,
        0, -1, -1, -1, 0, 0, 0, 0
    };
    if (state == CHUM_MATRIX_VISUAL_ENTRANCE ||
        state == CHUM_MATRIX_VISUAL_ATTACK ||
        state == CHUM_MATRIX_VISUAL_BLOCK) {
        game->special_feedback = (chum_special_feedback){
            CHUM_SPECIAL_FEEDBACK_MATRIX_ICE,
            CHUM_SPECIAL_APPLIED,
            CHUM_SPECIAL_FEEDBACK_TICKS - 6,
            game->matrix_operator,
            -1,
            (int)family,
            (int)state,
            0, 0, 0
        };
    } else if (state == CHUM_MATRIX_VISUAL_DAMAGE ||
               state == CHUM_MATRIX_VISUAL_DEFEATED) {
        game->matrix_program = CHUM_PROGRAM_SPIKE;
        operator->program_cooldown[CHUM_PROGRAM_SPIKE] = 2;
        game->matrix_ice_hp =
            state == CHUM_MATRIX_VISUAL_DAMAGE ?
            (ice->integrity / 2 > 0 ? ice->integrity / 2 : 1) : 0;
        game->special_feedback = (chum_special_feedback){
            CHUM_SPECIAL_FEEDBACK_COOLDOWN,
            CHUM_SPECIAL_APPLIED,
            CHUM_SPECIAL_FEEDBACK_TICKS - 6,
            game->matrix_operator,
            -1,
            CHUM_PROGRAM_SPIKE,
            4,
            0, 0, 2
        };
    }
    (void)snprintf(
        game->message, sizeof game->message,
        "%s // %s animation fixture.",
        ice->name,
        state == CHUM_MATRIX_VISUAL_IDLE ? "idle" :
        state == CHUM_MATRIX_VISUAL_ENTRANCE ? "entrance" :
        state == CHUM_MATRIX_VISUAL_ATTACK ? "attack" :
        state == CHUM_MATRIX_VISUAL_BLOCK ? "block" :
        state == CHUM_MATRIX_VISUAL_DAMAGE ? "damage" : "defeated");
    return true;
}

static bool matrix_ui_prepare_travel(
    game_state *game, bool reduced_motion)
{
    if (!matrix_ui_prepare_display(game))
        return false;
    game->matrix_ice_id = -1;
    game->matrix_ice_hp = 0;
    game->matrix_blocked = 0;
    game->matrix_shield = 0;
    game->cinematic_reduced_motion = reduced_motion ? 1 : 0;
    game->special_feedback = (chum_special_feedback){
        CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL,
        CHUM_SPECIAL_APPLIED,
        CHUM_SPECIAL_FEEDBACK_TICKS - 8,
        game->matrix_operator,
        -1,
        1,
        0, 0, 0, 0
    };
    (void)snprintf(
        game->message, sizeof game->message,
        reduced_motion ?
        "Persona route RIGHT; stable reduced-motion arrival." :
        "Persona route RIGHT; portal travel in progress.");
    return true;
}

static int matrix_ui_test(const char *path)
{
    game_state display;
    game_state controller_display;
    game_state animation;
    game_state keyboard;
    game_state workflow;
    game_state disconnect;
    game_input keyboard_input;
    game_input controller_input;
    chum_crew_member *operator;
    uint32_t keyboard_hash;
    uint32_t controller_hash;
    uint32_t workflow_hash;
    uint32_t travel_hash;
    uint32_t travel_reduced_hash;
    uint32_t ice_idle_hash;
    uint32_t ice_entrance_hash;
    uint32_t ice_attack_hash;
    uint32_t ice_block_hash;
    uint32_t ice_damage_hash;
    uint32_t ice_defeated_hash;
    int keyboard_presses = 0;
    int controller_presses = 0;
    int before_ap;
    int before_x;
    int index;

    if (!path || !matrix_ui_prepare_display(&display)) {
        (void)fprintf(stderr, "FAIL matrix UI display fixture\n");
        return EXIT_FAILURE;
    }
    controller_display = display;
    display.input_prompt_device = GAME_PROMPT_KEYBOARD;
    controller_display.input_prompt_device = GAME_PROMPT_CONTROLLER;
    controller_display.input_command_cursor = 2;
    if (!accessibility_capture(
            &display, path, "matrix-small-keyboard",
            640, 400, &keyboard_hash) ||
        !accessibility_capture(
            &controller_display, path, "matrix-small-controller",
            640, 400, &controller_hash)) {
        (void)fprintf(stderr, "FAIL matrix UI small-window captures\n");
        return EXIT_FAILURE;
    }

    if (!matrix_ui_prepare_travel(&animation, false) ||
        !accessibility_capture(
            &animation, path, "matrix-travel",
            960, 540, &travel_hash) ||
        !matrix_ui_prepare_travel(&animation, true) ||
        !accessibility_capture(
            &animation, path, "matrix-travel-reduced",
            960, 540, &travel_reduced_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_PROBE,
            CHUM_MATRIX_VISUAL_IDLE) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-idle",
            960, 540, &ice_idle_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_BLOCKER,
            CHUM_MATRIX_VISUAL_ENTRANCE) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-entrance",
            960, 540, &ice_entrance_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_ATTACK,
            CHUM_MATRIX_VISUAL_ATTACK) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-attack",
            960, 540, &ice_attack_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_BLOCKER,
            CHUM_MATRIX_VISUAL_BLOCK) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-block",
            960, 540, &ice_block_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_SUPPRESSOR,
            CHUM_MATRIX_VISUAL_DAMAGE) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-damage",
            960, 540, &ice_damage_hash) ||
        !matrix_ui_prepare_animation(
            &animation, CHUM_ICE_BLACK,
            CHUM_MATRIX_VISUAL_DEFEATED) ||
        !accessibility_capture(
            &animation, path, "matrix-ice-defeated",
            960, 540, &ice_defeated_hash)) {
        (void)fprintf(stderr, "FAIL matrix animation captures\n");
        return EXIT_FAILURE;
    }

    if (!game_prepare_input_mode_fixture(
            &keyboard, GAME_MODE_MATRIX) ||
        !game_input_init(&keyboard_input)) {
        (void)fprintf(stderr, "FAIL matrix UI keyboard fixture\n");
        return EXIT_FAILURE;
    }
    before_ap = keyboard.matrix_ap;
    before_x = keyboard.matrix_x;
    if (!matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'm', &keyboard_presses) ||
        keyboard.matrix_map_visible == 0 ||
        keyboard.matrix_ap != before_ap ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'm', &keyboard_presses) ||
        keyboard.matrix_map_visible != 0 ||
        keyboard.matrix_ap != before_ap ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'd', &keyboard_presses) ||
        keyboard.matrix_x != before_x + 1 || keyboard.matrix_y != 0 ||
        keyboard.matrix_ap != before_ap - 1 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        keyboard.matrix_ap != before_ap - 2 ||
        keyboard.input_prompt_device != GAME_PROMPT_KEYBOARD) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(stderr, "FAIL matrix UI keyboard workflow\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&keyboard_input);

    if (!game_prepare_input_mode_fixture(
            &workflow, GAME_MODE_MATRIX) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input)) {
        (void)fprintf(stderr, "FAIL matrix UI controller fixture\n");
        return EXIT_FAILURE;
    }
    operator = &workflow.crew[workflow.matrix_operator];
    before_ap = workflow.matrix_ap;
    before_x = workflow.matrix_x;
    if (!matrix_ui_controller_right(
            &controller_input, &workflow, &controller_presses) ||
        workflow.matrix_x != before_x + 1 || workflow.matrix_y != 0 ||
        workflow.matrix_ap != before_ap - 1 ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 5u,
            &controller_presses)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller movement\n");
        return EXIT_FAILURE;
    }
    for (index = 0; index < 9; ++index)
        if (!matrix_ui_controller_button(
                &controller_input, &workflow, 2u,
                &controller_presses)) {
            game_input_shutdown(&controller_input);
            (void)fprintf(
                stderr, "FAIL matrix UI controller program selection\n");
            return EXIT_FAILURE;
        }
    if (workflow.matrix_program != CHUM_PROGRAM_SIPHON ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 5u,
            &controller_presses)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller command cycle\n");
        return EXIT_FAILURE;
    }
    before_ap = workflow.matrix_ap;
    if (strcmp(
            game_input_command_label(&workflow),
            "LOAD PROGRAM") != 0 ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 2u,
            &controller_presses) ||
        (operator->active_program_mask &
         (UINT32_C(1) << CHUM_PROGRAM_SIPHON)) == 0u ||
        workflow.matrix_ap != before_ap - 1) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller hot-load\n");
        return EXIT_FAILURE;
    }
    before_ap = workflow.matrix_ap;
    if (!matrix_ui_controller_button(
            &controller_input, &workflow, 0u,
            &controller_presses) ||
        workflow.mode != GAME_MODE_MATRIX ||
        workflow.matrix_ap != before_ap - 1 ||
        operator->program_cooldown[CHUM_PROGRAM_SIPHON] <= 0 ||
        workflow.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller execution\n");
        return EXIT_FAILURE;
    }
    for (index = 0; index < 4; ++index)
        if (!matrix_ui_controller_button(
                &controller_input, &workflow, 5u,
                &controller_presses)) {
            game_input_shutdown(&controller_input);
            (void)fprintf(
                stderr, "FAIL matrix UI controller map selection\n");
            return EXIT_FAILURE;
        }
    if (strcmp(
            game_input_command_label(&workflow),
            "MAP OVERLAY") != 0 ||
        !matrix_ui_controller_button(
            &controller_input, &workflow, 2u,
            &controller_presses) ||
        workflow.matrix_map_visible == 0) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller map open\n");
        return EXIT_FAILURE;
    }
    workflow.matrix_mapped_low = UINT32_MAX;
    workflow.matrix_mapped_high = UINT32_C(7);
    if (!accessibility_capture(
            &workflow, path, "matrix-workflow-controller",
            960, 540, &workflow_hash)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI workflow capture\n");
        return EXIT_FAILURE;
    }
    if (!matrix_ui_controller_button(
            &controller_input, &workflow, 2u,
            &controller_presses) ||
        workflow.matrix_map_visible != 0) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller map close\n");
        return EXIT_FAILURE;
    }
    disconnect = workflow;
    if (!matrix_ui_controller_button(
            &controller_input, &disconnect, 1u,
            &controller_presses) ||
        disconnect.mode == GAME_MODE_MATRIX ||
        disconnect.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(stderr, "FAIL matrix UI controller disconnect\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);

    if (keyboard_hash != GAME_EXPECTED_MATRIX_UI_KEYBOARD_CRC ||
        controller_hash != GAME_EXPECTED_MATRIX_UI_CONTROLLER_CRC ||
        workflow_hash != GAME_EXPECTED_MATRIX_UI_WORKFLOW_CRC ||
        travel_hash != GAME_EXPECTED_MATRIX_TRAVEL_CRC ||
        travel_reduced_hash !=
            GAME_EXPECTED_MATRIX_TRAVEL_REDUCED_CRC ||
        ice_idle_hash != GAME_EXPECTED_MATRIX_ICE_IDLE_CRC ||
        ice_entrance_hash != GAME_EXPECTED_MATRIX_ICE_ENTRANCE_CRC ||
        ice_attack_hash != GAME_EXPECTED_MATRIX_ICE_ATTACK_CRC ||
        ice_block_hash != GAME_EXPECTED_MATRIX_ICE_BLOCK_CRC ||
        ice_damage_hash != GAME_EXPECTED_MATRIX_ICE_DAMAGE_CRC ||
        ice_defeated_hash != GAME_EXPECTED_MATRIX_ICE_DEFEATED_CRC) {
        (void)fprintf(
            stderr,
            "FAIL matrix UI hashes keyboard=%08x/%08x "
            "controller=%08x/%08x workflow=%08x/%08x "
            "travel=%08x/%08x travel-reduced=%08x/%08x "
            "idle=%08x/%08x entrance=%08x/%08x "
            "attack=%08x/%08x block=%08x/%08x "
            "damage=%08x/%08x defeated=%08x/%08x\n",
            GAME_EXPECTED_MATRIX_UI_KEYBOARD_CRC, keyboard_hash,
            GAME_EXPECTED_MATRIX_UI_CONTROLLER_CRC, controller_hash,
            GAME_EXPECTED_MATRIX_UI_WORKFLOW_CRC, workflow_hash,
            GAME_EXPECTED_MATRIX_TRAVEL_CRC, travel_hash,
            GAME_EXPECTED_MATRIX_TRAVEL_REDUCED_CRC,
            travel_reduced_hash,
            GAME_EXPECTED_MATRIX_ICE_IDLE_CRC, ice_idle_hash,
            GAME_EXPECTED_MATRIX_ICE_ENTRANCE_CRC,
            ice_entrance_hash,
            GAME_EXPECTED_MATRIX_ICE_ATTACK_CRC, ice_attack_hash,
            GAME_EXPECTED_MATRIX_ICE_BLOCK_CRC, ice_block_hash,
            GAME_EXPECTED_MATRIX_ICE_DAMAGE_CRC, ice_damage_hash,
            GAME_EXPECTED_MATRIX_ICE_DEFEATED_CRC,
            ice_defeated_hash);
        return EXIT_FAILURE;
    }
    if (keyboard_presses != 4 || controller_presses != 21) {
        (void)fprintf(stderr, "FAIL matrix UI input coverage\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS matrix-ui fields=9 cues=7 active=5+1 costs=3 "
        "keyboard=4 controller=21 viewports=2 renders=11 "
        "ice-states=30 travel=4 "
        "hashes=%08x/%08x/%08x/%08x/%08x/%08x/%08x/"
        "%08x/%08x/%08x/%08x\n",
        keyboard_hash, controller_hash, workflow_hash,
        travel_hash, travel_reduced_hash, ice_idle_hash,
        ice_entrance_hash, ice_attack_hash, ice_block_hash,
        ice_damage_hash, ice_defeated_hash);
    return EXIT_SUCCESS;
}

static bool equipment_preview_prepare_vendor(
    game_state *game, int vendor_id, int owner, int equipment_id)
{
    const chum_vendor *vendor =
        game_content_vendor(vendor_id);
    if (!game || !vendor ||
        owner < 0 || owner >= CHUM_CREW_COUNT ||
        equipment_id < 0 ||
        equipment_id >= CHUM_EQUIPMENT_COUNT)
        return false;
    game_init(game);
    game->credits = 1000;
    game->mode = GAME_MODE_VENDOR;
    game->vendor_id = vendor_id;
    game->area_id = vendor->area_id;
    game->mission_stage = vendor->unlock_stage;
    game->campaign_hour =
        vendor->open_hour == vendor->close_hour ?
        8 : vendor->open_hour;
    game->reputation = vendor->minimum_global_reputation;
    if (vendor->faction_id >= 0 &&
        vendor->faction_id < CHUM_FACTION_COUNT)
        game->faction_reputation[vendor->faction_id] =
            vendor->minimum_faction_reputation;
    if (vendor->required_contact_id >= 0)
        game->contact_mask |=
            UINT32_C(1) <<
            (unsigned int)vendor->required_contact_id;
    game->economy_owner = owner;
    game->economy_section = CHUM_INVENTORY_EQUIPMENT;
    game->economy_cursor = equipment_id;
    return game_vendor_quote(
               game, vendor_id, owner,
               CHUM_INVENTORY_EQUIPMENT,
               equipment_id, false) > 0;
}

static int equipment_preview_test(const char *path)
{
    chum_equipment_preview_report report = {0};
    chum_equipment_preview preview;
    game_state armor;
    game_state weapon;
    game_state clinic;
    game_input keyboard_input;
    game_input controller_input;
    uint32_t weapon_hash;
    uint32_t armor_hash;
    uint32_t cyberware_hash;
    char error[160];
    int keyboard_presses = 0;
    int controller_presses = 0;
    int credits;

    if (!path ||
        !game_equipment_preview_selftest(
            error, sizeof error, &report)) {
        (void)fprintf(
            stderr, "FAIL equipment preview: %s\n",
            path ? error : "capture path is missing");
        return EXIT_FAILURE;
    }

    if (!game_prepare_input_mode_fixture(
            &armor, GAME_MODE_INVENTORY) ||
        !game_input_init(&keyboard_input)) {
        (void)fprintf(
            stderr, "FAIL equipment preview keyboard fixture\n");
        return EXIT_FAILURE;
    }
    armor.economy_owner = 0;
    armor.crew[0].owned_equipment_mask |=
        UINT32_C(1) << 3u;
    if (!matrix_ui_keyboard_press(
            &keyboard_input, &armor, 'x',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 'x',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 's',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 's',
            &keyboard_presses) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, 's',
            &keyboard_presses) ||
        armor.economy_section != CHUM_INVENTORY_EQUIPMENT ||
        armor.economy_cursor != 3 ||
        armor.crew[0].armor_id != 4 ||
        !accessibility_capture(
            &armor, path, "equipment-armor-keyboard",
            640, 400, &armor_hash) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &armor, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        armor.crew[0].armor_id != 3 ||
        armor.input_prompt_device != GAME_PROMPT_KEYBOARD) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(
            stderr, "FAIL equipment preview keyboard workflow\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&keyboard_input);

    if (!equipment_preview_prepare_vendor(
            &weapon, 1, 0, 0) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input)) {
        (void)fprintf(
            stderr, "FAIL equipment preview controller fixture\n");
        return EXIT_FAILURE;
    }
    weapon.economy_section = CHUM_INVENTORY_ITEMS;
    weapon.economy_cursor = 0;
    if (!matrix_ui_controller_button(
            &controller_input, &weapon, 2u,
            &controller_presses) ||
        !matrix_ui_controller_button(
            &controller_input, &weapon, 2u,
            &controller_presses) ||
        !equipment_preview_controller_down(
            &controller_input, &weapon,
            &controller_presses) ||
        weapon.economy_section != CHUM_INVENTORY_EQUIPMENT ||
        weapon.economy_cursor != 1 ||
        !game_equipment_preview(
            &weapon, 0, 1, &preview) ||
        !preview.compatible || !preview.affordable ||
        !accessibility_capture(
            &weapon, path, "equipment-weapon-controller",
            640, 400, &weapon_hash)) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL equipment preview controller selection\n");
        return EXIT_FAILURE;
    }
    credits = weapon.credits;
    if (!matrix_ui_controller_button(
            &controller_input, &weapon, 0u,
            &controller_presses) ||
        (weapon.crew[0].owned_equipment_mask &
         (UINT32_C(1) << 1u)) == 0u ||
        weapon.credits >= credits ||
        !matrix_ui_controller_button(
            &controller_input, &weapon, 1u,
            &controller_presses) ||
        weapon.mode != GAME_MODE_WORLD ||
        weapon.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL equipment preview controller purchase\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);

    if (!game_prepare_input_mode_fixture(
            &clinic, GAME_MODE_SERVICES)) {
        (void)fprintf(
            stderr, "FAIL equipment preview clinic fixture\n");
        return EXIT_FAILURE;
    }
    clinic.credits = 1000;
    clinic.economy_owner = 0;
    clinic.crew[0].installed_cyberware_mask = 0u;
    clinic.crew[0].integrated_cyberware_mask = 0u;
    clinic.crew[0].cyberware_id =
        CHUM_UNAUGMENTED_EQUIPMENT;
    clinic.crew[0].attributes[CHUM_ATTRIBUTE_WILL] = 6;
    clinic.crew[0].skills[CHUM_SKILL_MAGIC] = 5;
    clinic.crew[0].owned_equipment_mask |=
        UINT32_C(1) << 11u;
    clinic.service_cursor =
        CHUM_SERVICE_CYBERWARE_INSTALL;
    clinic.service_option = 11;
    clinic.input_prompt_device = GAME_PROMPT_CONTROLLER;
    if (!game_equipment_preview(
            &clinic, 0, 11, &preview) ||
        preview.capacity_before != 0 ||
        preview.capacity_after != 1 ||
        preview.magic_after != preview.magic_before - 2 ||
        !preview.capacity_fits || !preview.compatible ||
        !accessibility_capture(
            &clinic, path, "equipment-cyberware-controller",
            960, 540, &cyberware_hash) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input) ||
        !matrix_ui_controller_button(
            &controller_input, &clinic, 0u,
            &controller_presses) ||
        (clinic.crew[0].installed_cyberware_mask &
         (UINT32_C(1) << 11u)) == 0u ||
        game_cyberware_capacity_used(&clinic.crew[0]) !=
            preview.capacity_after ||
        game_magic_rating(&clinic.crew[0]) !=
            preview.magic_after ||
        !matrix_ui_controller_button(
            &controller_input, &clinic, 1u,
            &controller_presses) ||
        clinic.mode != GAME_MODE_WORLD ||
        clinic.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL equipment preview clinic workflow\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);

    if (weapon_hash !=
            GAME_EXPECTED_EQUIPMENT_PREVIEW_WEAPON_CRC ||
        armor_hash !=
            GAME_EXPECTED_EQUIPMENT_PREVIEW_ARMOR_CRC ||
        cyberware_hash !=
            GAME_EXPECTED_EQUIPMENT_PREVIEW_CYBERWARE_CRC) {
        (void)fprintf(
            stderr,
            "FAIL equipment preview hashes weapon=%08x/%08x "
            "armor=%08x/%08x cyberware=%08x/%08x\n",
            GAME_EXPECTED_EQUIPMENT_PREVIEW_WEAPON_CRC,
            weapon_hash,
            GAME_EXPECTED_EQUIPMENT_PREVIEW_ARMOR_CRC,
            armor_hash,
            GAME_EXPECTED_EQUIPMENT_PREVIEW_CYBERWARE_CRC,
            cyberware_hash);
        return EXIT_FAILURE;
    }
    if (keyboard_presses != 6 ||
        controller_presses != 7) {
        (void)fprintf(
            stderr, "FAIL equipment preview input coverage\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS equipment-preview families=%d records=%d stats=%d "
        "capacity=%d compatibility=%d tradeoffs=%d nonmutating=%d "
        "keyboard=%d controller=%d viewports=2 renders=3 "
        "hashes=%08x/%08x/%08x\n",
        report.families, report.records,
        report.stat_fields, report.capacity_checks,
        report.compatibility_checks, report.tradeoff_checks,
        report.nonmutating_checks,
        keyboard_presses, controller_presses,
        weapon_hash, armor_hash, cyberware_hash);
    return EXIT_SUCCESS;
}

static bool conversation_open(
    game_state *game, int dialogue_id, game_text_speed speed,
    bool complete)
{
    const chum_dialogue *dialogue =
        game_content_dialogue(dialogue_id);
    const chum_area *area;
    if (!game || !dialogue ||
        speed < GAME_TEXT_SPEED_SLOW ||
        speed > GAME_TEXT_SPEED_INSTANT)
        return false;
    area = game_content_area(dialogue->area_id);
    if (!area) return false;
    game->mission_stage = dialogue_id;
    game->area_id = dialogue->area_id;
    game->player_x = area->entry_x;
    game->player_y = area->entry_y;
    game->map_mask |=
        UINT32_C(1) << (unsigned int)dialogue->area_id;
    game->mode = GAME_MODE_DIALOGUE;
    game->dialogue_id = dialogue_id;
    game->dialogue_cursor = 0;
    game->accessibility_text_speed = speed;
    game_accessibility_reset_text(game);
    if (complete)
        game_accessibility_complete_current_text(game);
    (void)snprintf(
        game->message, sizeof game->message, "%s",
        dialogue->prompt);
    return true;
}

static bool conversation_prepare(
    game_state *game, int dialogue_id, game_text_speed speed,
    bool complete)
{
    if (!game) return false;
    game_init(game);
    return conversation_open(
        game, dialogue_id, speed, complete);
}

static bool conversation_metadata_selftest(
    int *portraits, int *fallbacks)
{
    static const int expected_columns[CHUM_DIALOGUE_COUNT] = {
        10, 17, 13, 18, 14, 10, 16, 17, 2, 19, 1, 11
    };
    int portrait_count = 0;
    int fallback_count = 0;
    int dialogue_id;
    game_state history;
    game_init(&history);
    for (dialogue_id = 0;
         dialogue_id < CHUM_DIALOGUE_COUNT; ++dialogue_id) {
        const chum_dialogue *dialogue =
            game_content_dialogue(dialogue_id);
        int column;
        int row;
        bool has_portrait = game_dialogue_portrait_cell(
            dialogue_id, &column, &row);
        if (!dialogue || !dialogue->speaker ||
            dialogue->speaker[0] == '\0' ||
            !dialogue->prompt ||
            dialogue->prompt[0] == '\0' ||
            game_dialogue_recorded_choice(
                &history, dialogue_id) != -1 ||
            has_portrait != (expected_columns[dialogue_id] >= 0))
            return false;
        if (has_portrait) {
            if (column != expected_columns[dialogue_id] ||
                row != (dialogue_id == 0 ? 0 : 1))
                return false;
            portrait_count++;
        } else {
            if (column != -1 || row != -1)
                return false;
            fallback_count++;
        }
    }
    if (portraits) *portraits = portrait_count;
    if (fallbacks) *fallbacks = fallback_count;
    return portrait_count == 12 && fallback_count == 0;
}

static bool conversation_text_speed_selftest(int *reveal_gates)
{
    int gates = 0;
    int speed;
    for (speed = GAME_TEXT_SPEED_SLOW;
         speed <= GAME_TEXT_SPEED_INSTANT; ++speed) {
        game_state game;
        game_event event;
        if (!conversation_prepare(
                &game, 0, (game_text_speed)speed, false) ||
            game_dialogue_history_count(&game) != 0)
            return false;
        event = game_dialogue_choose(&game, 0);
        if (speed == GAME_TEXT_SPEED_INSTANT) {
            if (event == GAME_EVENT_NONE ||
                game.mode != GAME_MODE_WORLD ||
                game_dialogue_history_count(&game) != 1)
                return false;
        } else {
            if (event != GAME_EVENT_CONFIRM ||
                game.mode != GAME_MODE_DIALOGUE ||
                game.dialogue_flags != 0u ||
                game.dialogue_choice_history != 0u ||
                !game_accessibility_current_text_complete(&game))
                return false;
            gates++;
            if (game_dialogue_choose(&game, 0) ==
                    GAME_EVENT_NONE ||
                game.mode != GAME_MODE_WORLD ||
                game_dialogue_history_count(&game) != 1)
                return false;
        }
    }
    if (reveal_gates) *reveal_gates = gates;
    return gates == 3;
}

static bool conversation_interrupt_selftest(void)
{
    game_state game;
    uint32_t dialogue_flags;
    uint32_t consequence_flags;
    uint32_t choice_history;
    uint32_t clue_mask;
    uint32_t contact_mask;
    int credits;

    game_init(&game);
    game.player_x = 4;
    game.player_y = 1;
    if (game_action(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_DIALOGUE ||
        game.dialogue_id != 0)
        return false;
    game.accessibility_text_ticks = 2u;
    dialogue_flags = game.dialogue_flags;
    consequence_flags = game.consequence_flags;
    choice_history = game.dialogue_choice_history;
    clue_mask = game.clue_mask;
    contact_mask = game.contact_mask;
    credits = game.credits;
    if (game_back(&game) == GAME_EVENT_NONE ||
        game.mode != GAME_MODE_WORLD ||
        game.dialogue_id != -1 ||
        game.dialogue_flags != dialogue_flags ||
        game.consequence_flags != consequence_flags ||
        game.dialogue_choice_history != choice_history ||
        game.clue_mask != clue_mask ||
        game.contact_mask != contact_mask ||
        game.credits != credits ||
        game_dialogue_history_count(&game) != 0)
        return false;
    return game_action(&game) != GAME_EVENT_NONE &&
           game.mode == GAME_MODE_DIALOGUE &&
           game.dialogue_id == 0 &&
           game.accessibility_text_ticks == 0u &&
           game_dialogue_history_count(&game) == 0;
}

static bool conversation_hidden_projection_selftest(void)
{
    enum { PASSENGER_DIALOGUE = 7, REQUIRED_MISSION = 1 };
    game_state keyboard;
    game_state controller;
    game_state yes_no;
    game_state restored;
    game_input input = {0};
    uint8_t payload[GAME_SAVE_BYTES];

    if (!conversation_prepare(
            &keyboard, PASSENGER_DIALOGUE,
            GAME_TEXT_SPEED_INSTANT, true))
        return false;
    keyboard.mission_flags |= UINT32_C(1) << REQUIRED_MISSION;
    keyboard.consequence_flags |= CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
    if (!game_input_init(&input) ||
        !matrix_ui_keyboard_press(&input, &keyboard, '2', NULL) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(
            &keyboard, PASSENGER_DIALOGUE) != 2 ||
        game_save_encode(&keyboard, payload) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, payload, sizeof payload) ||
        game_dialogue_recorded_choice(
            &restored, PASSENGER_DIALOGUE) != 2) {
        game_input_shutdown(&input);
        return false;
    }
    game_input_shutdown(&input);

    if (!conversation_prepare(
            &controller, PASSENGER_DIALOGUE,
            GAME_TEXT_SPEED_INSTANT, true))
        return false;
    controller.mission_flags |= UINT32_C(1) << REQUIRED_MISSION;
    controller.consequence_flags |= CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
    if (!game_input_init(&input) ||
        !matrix_ui_controller_connect(&input) ||
        !equipment_preview_controller_down(&input, &controller, NULL) ||
        controller.dialogue_cursor != 2 ||
        !matrix_ui_controller_button(&input, &controller, 0u, NULL) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(
            &controller, PASSENGER_DIALOGUE) != 2) {
        game_input_shutdown(&input);
        return false;
    }
    game_input_shutdown(&input);

    if (!conversation_prepare(
            &yes_no, PASSENGER_DIALOGUE,
            GAME_TEXT_SPEED_INSTANT, true))
        return false;
    yes_no.mission_flags |= UINT32_C(1) << REQUIRED_MISSION;
    yes_no.consequence_flags |= CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE;
    if (game_dialogue_choice(&yes_no, false) == GAME_EVENT_NONE ||
        yes_no.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(
            &yes_no, PASSENGER_DIALOGUE) != 2)
        return false;
    return true;
}

static int conversation_ui_test(const char *path)
{
    game_state reveal;
    game_state ready;
    game_state principal;
    game_state keyboard;
    game_state controller;
    game_input keyboard_input;
    game_input controller_input;
    uint32_t reveal_hash;
    uint32_t ready_hash;
    uint32_t principal_hash;
    int portraits = 0;
    int fallbacks = 0;
    int reveal_gates = 0;
    int interrupts = 0;
    int keyboard_presses = 0;
    int controller_presses = 0;

    if (!path ||
        !conversation_metadata_selftest(&portraits, &fallbacks) ||
        !conversation_text_speed_selftest(&reveal_gates) ||
        !conversation_interrupt_selftest() ||
        !conversation_hidden_projection_selftest()) {
        (void)fprintf(
            stderr, "FAIL conversation UI semantic acceptance\n");
        return EXIT_FAILURE;
    }

    if (!conversation_prepare(
            &reveal, 0, GAME_TEXT_SPEED_FAST, false)) {
        (void)fprintf(
            stderr, "FAIL conversation UI reveal fixture\n");
        return EXIT_FAILURE;
    }
    reveal.accessibility_text_ticks = 4u;
    if (!accessibility_capture(
            &reveal, path, "conversation-reveal-keyboard",
            640, 400, &reveal_hash)) {
        (void)fprintf(
            stderr, "FAIL conversation UI reveal capture\n");
        return EXIT_FAILURE;
    }
    if (!conversation_prepare(
            &ready, 0, GAME_TEXT_SPEED_INSTANT, true) ||
        game_dialogue_choose(&ready, 0) == GAME_EVENT_NONE ||
        game_dialogue_history_count(&ready) != 1 ||
        !conversation_open(
            &ready, 10, GAME_TEXT_SPEED_INSTANT, true)) {
        (void)fprintf(
            stderr, "FAIL conversation UI history fixture\n");
        return EXIT_FAILURE;
    }
    ready.input_prompt_device = GAME_PROMPT_CONTROLLER;
    ready.dialogue_cursor = 2;
    if (!accessibility_capture(
            &ready, path, "conversation-ready-controller",
            960, 540, &ready_hash) ||
        !conversation_prepare(
            &principal, 2, GAME_TEXT_SPEED_NORMAL, true) ||
        !accessibility_capture(
            &principal, path, "conversation-principal-keyboard",
            640, 400, &principal_hash)) {
        (void)fprintf(
            stderr, "FAIL conversation UI ready/principal capture\n");
        return EXIT_FAILURE;
    }

    if (!conversation_prepare(
            &keyboard, 0, GAME_TEXT_SPEED_FAST, false) ||
        !game_input_init(&keyboard_input) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, '2',
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&keyboard) ||
        game_dialogue_history_count(&keyboard) != 0 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ESCAPE,
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_history_count(&keyboard) != 0) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(
            stderr, "FAIL conversation UI keyboard interrupt\n");
        return EXIT_FAILURE;
    }
    interrupts++;
    if (!conversation_prepare(
            &keyboard, 0, GAME_TEXT_SPEED_NORMAL, false) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&keyboard) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 's',
            &keyboard_presses) ||
        keyboard.dialogue_cursor != 1 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, KITTYKB_KEY_ENTER,
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&keyboard, 0) != 1 ||
        !conversation_prepare(
            &keyboard, 0, GAME_TEXT_SPEED_SLOW, false) ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'y',
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_DIALOGUE ||
        game_dialogue_history_count(&keyboard) != 0 ||
        !matrix_ui_keyboard_press(
            &keyboard_input, &keyboard, 'y',
            &keyboard_presses) ||
        keyboard.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&keyboard, 0) != 0 ||
        keyboard.input_prompt_device != GAME_PROMPT_KEYBOARD) {
        game_input_shutdown(&keyboard_input);
        (void)fprintf(
            stderr, "FAIL conversation UI keyboard advance\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&keyboard_input);
    reveal_gates += 3;

    if (!conversation_prepare(
            &controller, 0, GAME_TEXT_SPEED_SLOW, false) ||
        !game_input_init(&controller_input) ||
        !matrix_ui_controller_connect(&controller_input) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 2u,
            &controller_presses) ||
        controller.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&controller) ||
        game_dialogue_history_count(&controller) != 0 ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 2u,
            &controller_presses) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&controller, 0) != 0 ||
        !conversation_prepare(
            &controller, 0, GAME_TEXT_SPEED_NORMAL, false) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 1u,
            &controller_presses) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_history_count(&controller) != 0) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL conversation UI controller command/interrupt\n");
        return EXIT_FAILURE;
    }
    interrupts++;
    if (!conversation_prepare(
            &controller, 0, GAME_TEXT_SPEED_NORMAL, false) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 0u,
            &controller_presses) ||
        controller.mode != GAME_MODE_DIALOGUE ||
        !game_accessibility_current_text_complete(&controller) ||
        !matrix_ui_controller_button(
            &controller_input, &controller, 0u,
            &controller_presses) ||
        controller.mode != GAME_MODE_WORLD ||
        game_dialogue_recorded_choice(&controller, 0) != 0 ||
        controller.input_prompt_device != GAME_PROMPT_CONTROLLER) {
        game_input_shutdown(&controller_input);
        (void)fprintf(
            stderr, "FAIL conversation UI controller advance\n");
        return EXIT_FAILURE;
    }
    game_input_shutdown(&controller_input);
    reveal_gates += 2;

    if (reveal_hash != GAME_EXPECTED_CONVERSATION_REVEAL_CRC ||
        ready_hash != GAME_EXPECTED_CONVERSATION_READY_CRC ||
        principal_hash != GAME_EXPECTED_CONVERSATION_PRINCIPAL_CRC) {
        (void)fprintf(
            stderr,
            "FAIL conversation UI hashes reveal=%08x/%08x "
            "ready=%08x/%08x principal=%08x/%08x\n",
            GAME_EXPECTED_CONVERSATION_REVEAL_CRC, reveal_hash,
            GAME_EXPECTED_CONVERSATION_READY_CRC, ready_hash,
            GAME_EXPECTED_CONVERSATION_PRINCIPAL_CRC, principal_hash);
        return EXIT_FAILURE;
    }
    if (portraits != 12 || fallbacks != 0 ||
        reveal_gates != 8 || interrupts != 2 ||
        keyboard_presses != 7 || controller_presses != 5) {
        (void)fprintf(
            stderr, "FAIL conversation UI coverage totals\n");
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS conversation-ui layout=full dialogues=12 portraits=12 fallbacks=0 "
        "history=12 text-speeds=4 reveal-gates=8 interrupts=2 "
        "keyboard=7 controller=5 viewports=2 renders=3 "
        "hashes=%08x/%08x/%08x\n",
        reveal_hash, ready_hash, principal_hash);
    return EXIT_SUCCESS;
}

static int identity_object_art_test(const char *path)
{
    game_state items;
    game_state equipment;
    game_state spell_service;
    game_state program_service;
    game_state runner_service;
    game_state matrix;
    game_state encounter;
    game_state cinematic;
    uint32_t item_hash;
    uint32_t equipment_hash;
    uint32_t spell_hash;
    uint32_t program_hash;
    uint32_t runner_hash;
    uint32_t matrix_hash;
    uint32_t encounter_hash;
    uint32_t cinematic_hash;
    int index;

    if (!path ||
        !game_prepare_input_mode_fixture(
            &items, GAME_MODE_INVENTORY) ||
        !game_prepare_input_mode_fixture(
            &equipment, GAME_MODE_INVENTORY) ||
        !game_prepare_input_mode_fixture(
            &spell_service, GAME_MODE_SERVICES) ||
        !game_prepare_input_mode_fixture(
            &program_service, GAME_MODE_SERVICES) ||
        !game_prepare_input_mode_fixture(
            &runner_service, GAME_MODE_SERVICES) ||
        !matrix_ui_prepare_display(&matrix) ||
        !game_prepare_input_mode_fixture(
            &encounter, GAME_MODE_ENCOUNTER)) {
        (void)fprintf(
            stderr, "FAIL identity/object art fixture preparation\n");
        return EXIT_FAILURE;
    }

    items.economy_owner = 0;
    items.economy_section = CHUM_INVENTORY_ITEMS;
    items.economy_cursor = 2;
    for (index = 0; index < CHUM_ITEM_COUNT; ++index)
        items.crew[0].inventory[index] = index + 1;

    equipment.economy_owner = 0;
    equipment.economy_section = CHUM_INVENTORY_EQUIPMENT;
    equipment.economy_cursor = 7;
    for (index = 0; index <= 7; ++index)
        equipment.crew[0].owned_equipment_mask |=
            UINT64_C(1) << (unsigned int)index;
    equipment.input_prompt_device = GAME_PROMPT_CONTROLLER;

    spell_service.credits = 1000;
    spell_service.economy_owner = 0;
    spell_service.crew[0].skills[CHUM_SKILL_MAGIC] = 6;
    spell_service.service_cursor = CHUM_SERVICE_SPELL_TRAINING;
    spell_service.service_option = CHUM_SPELL_COUNT - 1;

    program_service.credits = 1000;
    program_service.economy_owner = 1;
    program_service.service_cursor = CHUM_SERVICE_PROGRAM_LOADOUT;
    program_service.service_option = CHUM_PROGRAM_COUNT - 1;
    program_service.input_prompt_device = GAME_PROMPT_CONTROLLER;

    runner_service.credits = 1000;
    runner_service.economy_owner = 0;
    runner_service.service_cursor = CHUM_SERVICE_RUNNER_CONTRACT;
    runner_service.service_option = 3;

    encounter.combat_paused = 1;
    encounter.crew[0].known_spell_mask |=
        UINT32_C(1) << (CHUM_SPELL_COUNT - 1);
    encounter.crew[0].sustained_spell = CHUM_SPELL_COUNT - 1;
    if (encounter.enemy_count <= 0) {
        (void)fprintf(
            stderr, "FAIL identity/object art encounter fixture\n");
        return EXIT_FAILURE;
    }
    encounter.enemies[0].status = CHUM_STATUS_SUPPRESSED;

    game_init(&cinematic);
    if (game_cinematic_start(&cinematic, 3) !=
            GAME_EVENT_CINEMATIC) {
        (void)fprintf(
            stderr, "FAIL identity/object art cinematic fixture\n");
        return EXIT_FAILURE;
    }
    cinematic.cinematic_page = 0;
    cinematic.cinematic_elapsed_ticks = 60u;
    game_accessibility_complete_current_text(&cinematic);

    if (!accessibility_capture(
            &items, path, "identity-items-keyboard",
            640, 400, &item_hash) ||
        !accessibility_capture(
            &equipment, path, "identity-equipment-controller",
            640, 400, &equipment_hash) ||
        !accessibility_capture(
            &spell_service, path, "identity-spell-service",
            960, 540, &spell_hash) ||
        !accessibility_capture(
            &program_service, path, "identity-program-service",
            960, 540, &program_hash) ||
        !accessibility_capture(
            &runner_service, path, "identity-runner-service",
            640, 400, &runner_hash) ||
        !accessibility_capture(
            &matrix, path, "identity-matrix-programs",
            960, 540, &matrix_hash) ||
        !accessibility_capture(
            &encounter, path, "identity-encounter-effects",
            960, 540, &encounter_hash) ||
        !accessibility_capture(
            &cinematic, path, "identity-cinematic-speaker",
            960, 540, &cinematic_hash)) {
        (void)fprintf(
            stderr, "FAIL identity/object art captures\n");
        return EXIT_FAILURE;
    }

    if (item_hash != GAME_EXPECTED_IDENTITY_ITEMS_CRC ||
        equipment_hash != GAME_EXPECTED_IDENTITY_EQUIPMENT_CRC ||
        spell_hash != GAME_EXPECTED_IDENTITY_SPELL_SERVICE_CRC ||
        program_hash != GAME_EXPECTED_IDENTITY_PROGRAM_SERVICE_CRC ||
        runner_hash != GAME_EXPECTED_IDENTITY_RUNNER_SERVICE_CRC ||
        matrix_hash != GAME_EXPECTED_IDENTITY_MATRIX_CRC ||
        encounter_hash != GAME_EXPECTED_IDENTITY_ENCOUNTER_CRC ||
        cinematic_hash != GAME_EXPECTED_IDENTITY_CINEMATIC_CRC) {
        (void)fprintf(
            stderr,
            "FAIL identity/object art hashes "
            "items=%08x/%08x equipment=%08x/%08x "
            "spell=%08x/%08x program=%08x/%08x "
            "runner=%08x/%08x matrix=%08x/%08x "
            "encounter=%08x/%08x cinematic=%08x/%08x\n",
            GAME_EXPECTED_IDENTITY_ITEMS_CRC, item_hash,
            GAME_EXPECTED_IDENTITY_EQUIPMENT_CRC, equipment_hash,
            GAME_EXPECTED_IDENTITY_SPELL_SERVICE_CRC, spell_hash,
            GAME_EXPECTED_IDENTITY_PROGRAM_SERVICE_CRC, program_hash,
            GAME_EXPECTED_IDENTITY_RUNNER_SERVICE_CRC, runner_hash,
            GAME_EXPECTED_IDENTITY_MATRIX_CRC, matrix_hash,
            GAME_EXPECTED_IDENTITY_ENCOUNTER_CRC, encounter_hash,
            GAME_EXPECTED_IDENTITY_CINEMATIC_CRC, cinematic_hash);
        return EXIT_FAILURE;
    }

    (void)printf(
        "PASS identity-object-art portraits=20 states=2 "
        "portrait-cells=40 items=4 programs=12 equipment=51 "
        "spells=18 statuses=5 system=6 object-cells=96 "
        "placements=8 viewports=2 renders=8 "
        "hashes=%08x/%08x/%08x/%08x/%08x/%08x/%08x/%08x\n",
        item_hash, equipment_hash, spell_hash, program_hash,
        runner_hash, matrix_hash, encounter_hash, cinematic_hash);
    return EXIT_SUCCESS;
}

static bool accessibility_text_speed_selftest(void)
{
    static const size_t expected[] = {2u, 8u, 16u, 100u};
    game_state game;
    int speed;

    game_init(&game);
    game.accessibility_text_ticks = 4u;
    for (speed = GAME_TEXT_SPEED_SLOW;
         speed <= GAME_TEXT_SPEED_INSTANT; ++speed) {
        game.accessibility_text_speed = (game_text_speed)speed;
        if (game_accessibility_visible_characters(&game, 100u) !=
            expected[speed])
            return false;
    }
    return true;
}

static bool accessibility_story_mode_selftest(void)
{
    static const game_mode modes[] = {
        GAME_MODE_DIALOGUE,
        GAME_MODE_CINEMATIC,
        GAME_MODE_INTERLUDE
    };
    size_t index;

    for (index = 0u; index < sizeof modes / sizeof modes[0]; ++index) {
        game_state game;
        if (!game_prepare_input_mode_fixture(&game, modes[index]))
            return false;
        game.accessibility_text_speed = GAME_TEXT_SPEED_NORMAL;
        game_accessibility_reset_text(&game);
        if (game_accessibility_current_text_length(&game) == 0u ||
            game_accessibility_current_text_complete(&game))
            return false;
        game_accessibility_complete_current_text(&game);
        if (!game_accessibility_current_text_complete(&game))
            return false;
    }
    return true;
}

static bool accessibility_battle_speed_selftest(void)
{
    static const int expected_ticks[] = {24, 12, 4};
    int speed;

    for (speed = GAME_BATTLE_SPEED_DELIBERATE;
         speed <= GAME_BATTLE_SPEED_FAST; ++speed) {
        game_state game;
        int ticks = 0;
        if (!game_prepare_input_mode_fixture(
                &game, GAME_MODE_ENCOUNTER))
            return false;
        game.accessibility_battle_speed = (game_battle_speed)speed;
        game.standard_attack_ticks = CHUM_STANDARD_ATTACK_TICKS;
        game.standard_attack_actor = game.active_crew;
        game.standard_attack_target = game.target_enemy;
        while (game.standard_attack_ticks > 0 && ticks < 64) {
            game_update(&game);
            ticks++;
        }
        if (ticks != expected_ticks[speed])
            return false;
    }
    return true;
}

static void accessibility_skip_key(
    game_state *game, uint8_t action)
{
    kittykb_event event = {0};
    event.key = 's';
    event.shifted_key = 's';
    event.base_layout_key = 's';
    event.action = action;
    handle_key(&event, game, NULL, NULL, false);
}

static bool accessibility_hold_toggle_selftest(void)
{
    game_accessibility_settings settings;
    game_state game;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_CINEMATIC))
        return false;
    game_accessibility_settings_init(&settings);
    settings.hold_actions = GAME_HOLD_ACTIONS_HOLD;
    game_accessibility_apply(&game, &settings);
    accessibility_skip_key(&game, KITTYKB_ACTION_PRESS);
    if (!game.cinematic_skip_held) return false;
    accessibility_skip_key(&game, KITTYKB_ACTION_RELEASE);
    if (game.cinematic_skip_held) return false;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_CINEMATIC))
        return false;
    settings.hold_actions = GAME_HOLD_ACTIONS_TOGGLE;
    game_accessibility_apply(&game, &settings);
    accessibility_skip_key(&game, KITTYKB_ACTION_PRESS);
    accessibility_skip_key(&game, KITTYKB_ACTION_RELEASE);
    if (!game.cinematic_skip_held ||
        strcmp(game_input_command_label(&game), "TOGGLE SKIP") != 0)
        return false;
    accessibility_skip_key(&game, KITTYKB_ACTION_PRESS);
    return game.cinematic_skip_held == 0;
}

static void accessibility_prepare_clear_shot(game_state *game)
{
    int target;

    if (!game) return;
    target = game->target_enemy;
    if (target < 0 || target >= game->enemy_count) return;
    game->enemy_attack_ticks = 0;
    game->enemy_attack_actor = -1;
    game->enemy_attack_target = -1;
    game->enemy_attack_damage = 0;
    game->enemies[target].x = 5;
    game->enemies[target].y =
        game->crew[game->active_crew].battle_y;
}

static bool accessibility_tactical_assist_selftest(void)
{
    game_accessibility_settings settings;
    game_state game;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_ENCOUNTER))
        return false;
    accessibility_prepare_clear_shot(&game);
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) !=
            GAME_EVENT_NONE ||
        game.standard_aim_actor != -1)
        return false;

    if (!game_prepare_input_mode_fixture(
            &game, GAME_MODE_ENCOUNTER))
        return false;
    accessibility_prepare_clear_shot(&game);
    game_accessibility_settings_init(&settings);
    settings.tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
    game_accessibility_apply(&game, &settings);
    if (game_tactical_action(&game, CHUM_ACTION_FIRE) ==
            GAME_EVENT_NONE ||
        game.standard_attack_ticks != CHUM_STANDARD_ATTACK_TICKS)
        return false;
    return true;
}

static bool accessibility_all_mode_render_selftest(int *render_count)
{
    static const int sizes[][2] = {
        {640, 400},
        {960, 540},
        {1280, 800}
    };
    game_accessibility_settings settings;
    size_t size_index;
    int mode;
    int renders = 0;

    game_accessibility_settings_init(&settings);
    settings.text_speed = GAME_TEXT_SPEED_NORMAL;
    settings.battle_speed = GAME_BATTLE_SPEED_FAST;
    settings.reduced_motion = true;
    settings.reduced_flash = true;
    settings.hold_actions = GAME_HOLD_ACTIONS_TOGGLE;
    settings.tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
    for (size_index = 0u;
         size_index < sizeof sizes / sizeof sizes[0]; ++size_index) {
        ki_td_soft_renderer renderer = {0};
        if (!ki_td_soft_renderer_init(
                &renderer, sizes[size_index][0],
                sizes[size_index][1]))
            return false;
        for (mode = GAME_MODE_WORLD;
             mode <= GAME_MODE_TERMINAL; ++mode) {
            game_state game;
            if (!game_prepare_input_mode_fixture(
                    &game, (game_mode)mode)) {
                ki_td_soft_renderer_destroy(&renderer);
                return false;
            }
            game_accessibility_apply(&game, &settings);
            game_accessibility_complete_current_text(&game);
            if (!game_render(&renderer, &game)) {
                ki_td_soft_renderer_destroy(&renderer);
                return false;
            }
            renders++;
        }
        ki_td_soft_renderer_destroy(&renderer);
    }
    if (render_count) *render_count = renders;
    return renders == 39;
}

static int accessibility_test(const char *path)
{
    game_accessibility_settings settings;
    game_state world;
    game_state tactical;
    game_state effects;
    game_state flash_only;
    uint32_t small_hash;
    uint32_t medium_hash;
    uint32_t large_hash;
    uint32_t tactical_hash;
    uint32_t normal_effect_hash;
    uint32_t flash_effect_hash;
    uint32_t reduced_hash;
    int renders = 0;

    if (!path || !accessibility_text_speed_selftest() ||
        !accessibility_story_mode_selftest() ||
        !accessibility_battle_speed_selftest() ||
        !accessibility_hold_toggle_selftest() ||
        !accessibility_tactical_assist_selftest() ||
        !accessibility_all_mode_render_selftest(&renders)) {
        (void)fprintf(
            stderr, "FAIL accessibility behavioral acceptance\n");
        return EXIT_FAILURE;
    }

    game_init(&world);
    if (!accessibility_capture(
            &world, path, "small", 640, 400, &small_hash) ||
        !accessibility_capture(
            &world, path, "medium", 960, 540, &medium_hash) ||
        !accessibility_capture(
            &world, path, "large", 1280, 800, &large_hash))
        return EXIT_FAILURE;

    if (!game_prepare_input_mode_fixture(
            &tactical, GAME_MODE_ENCOUNTER))
        return EXIT_FAILURE;
    accessibility_prepare_clear_shot(&tactical);
    if (game_tactical_action(&tactical, CHUM_ACTION_AIM) ==
            GAME_EVENT_NONE ||
        !accessibility_capture(
            &tactical, path, "tactical-symbols", 960, 540,
            &tactical_hash))
        return EXIT_FAILURE;

    effects = tactical;
    if (game_tactical_action(&effects, CHUM_ACTION_FIRE) ==
            GAME_EVENT_NONE)
        return EXIT_FAILURE;
    effects.flash_ticks = 8;
    effects.tick = 41u;
    if (!accessibility_render_hash(
            &effects, 960, 540, &normal_effect_hash))
        return EXIT_FAILURE;
    flash_only = effects;
    flash_only.accessibility_reduced_flash = 1;
    if (!accessibility_render_hash(
            &flash_only, 960, 540, &flash_effect_hash) ||
        flash_effect_hash == normal_effect_hash)
        return EXIT_FAILURE;
    game_accessibility_settings_init(&settings);
    settings.reduced_motion = true;
    settings.reduced_flash = true;
    game_accessibility_apply(&effects, &settings);
    if (!accessibility_capture(
            &effects, path, "reduced-effects", 960, 540,
            &reduced_hash) ||
        reduced_hash == flash_effect_hash)
        return EXIT_FAILURE;

    if (small_hash != GAME_EXPECTED_ACCESSIBILITY_SMALL_CRC ||
        medium_hash != GAME_EXPECTED_ACCESSIBILITY_MEDIUM_CRC ||
        large_hash != GAME_EXPECTED_ACCESSIBILITY_LARGE_CRC ||
        tactical_hash != GAME_EXPECTED_ACCESSIBILITY_TACTICAL_CRC ||
        reduced_hash != GAME_EXPECTED_ACCESSIBILITY_REDUCED_CRC) {
        (void)fprintf(
            stderr,
            "FAIL accessibility goldens "
            "small=%08x/%08x medium=%08x/%08x large=%08x/%08x "
            "tactical=%08x/%08x reduced=%08x/%08x\n",
            GAME_EXPECTED_ACCESSIBILITY_SMALL_CRC, small_hash,
            GAME_EXPECTED_ACCESSIBILITY_MEDIUM_CRC, medium_hash,
            GAME_EXPECTED_ACCESSIBILITY_LARGE_CRC, large_hash,
            GAME_EXPECTED_ACCESSIBILITY_TACTICAL_CRC, tactical_hash,
            GAME_EXPECTED_ACCESSIBILITY_REDUCED_CRC, reduced_hash);
        return EXIT_FAILURE;
    }
    (void)printf(
        "PASS accessibility settings=6 text-speeds=4 battle-speeds=3 "
        "story-modes=3 modes=13 viewports=3 renders=%d goldens=5 "
        "cues=9 reduced=2 hold-toggle=2 tactical-assists=2\n",
        renders);
    return EXIT_SUCCESS;
}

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

static int localization_test(const char *path)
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
static int area_revisit_test(const char *path)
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

static int release_readiness_test(const char *base_directory)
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

static int mixed_mode_soak_test(const char *base_directory)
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

static void runtime_log_note(
    chum_runtime_log *log, chum_runtime_event event,
    chum_runtime_result result, uint32_t code)
{
    if (log && log->initialized)
        (void)chum_runtime_log_write(log, event, result, code);
}

static int run_interactive(
    const char *controls_path, bool controls_required,
    const char *accessibility_path, bool accessibility_required,
    const char *audio_path, bool audio_required,
    bool graphics_ready)
{
    kittyts_options terminal_options;
    kilix_game_clock clock;
    kilix_game_clock_options clock_options;
    kilix_game_signal_scope signals = {0};
    kilixstate_store store;
    ki_td_soft_renderer renderer = {0};
    game_audio audio;
    game_input input;
    game_state game;
    chum_runtime_log runtime_log;
    game_accessibility_settings accessibility;
    game_audio_settings audio_settings;
    kilixstate_result load_result = KILIXSTATE_NOT_INITIALIZED;
    int saved_reduced_motion = 0;
    bool log_ready;
    bool audio_ready;
    bool store_ready;
    bool failed = false;
    int width;
    int height;
    int64_t next_frame;
    int64_t last_input_ms;
    char controls_error[160];
    char accessibility_error[160];
    char audio_error[160];

    (void)memset(&runtime_log, 0, sizeof runtime_log);
    runtime_log.store.directory_fd = -1;
    log_ready = chum_runtime_log_init(&runtime_log, NULL);
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_START,
        CHUM_RUNTIME_RESULT_OK, 0u);
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_GRAPHICS,
        graphics_ready ? CHUM_RUNTIME_RESULT_OK :
                         CHUM_RUNTIME_RESULT_DEGRADED,
        graphics_ready ? 0u : 1u);
    game_init(&game);
    store_ready = init_state_store(&store, NULL);
    if (store_ready) load_result = game_load_store(&store, &game);
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_SAVE,
        store_ready ? CHUM_RUNTIME_RESULT_OK :
                      CHUM_RUNTIME_RESULT_DEGRADED,
        (uint32_t)load_result);
    if (load_result == KILIXSTATE_OK)
        saved_reduced_motion = game.cinematic_reduced_motion;
    if (load_result != KILIXSTATE_OK)
        game_begin_new_game(&game);
    game_accessibility_settings_init(&accessibility);
    if (accessibility_path &&
        !game_accessibility_load_config(
            &accessibility, accessibility_path,
            accessibility_required, accessibility_error,
            sizeof accessibility_error)) {
        (void)fprintf(
            stderr, "%s: accessibility initialization failed: %s\n",
            GAME_PROFILE.id, accessibility_error);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_ACCESSIBILITY,
            CHUM_RUNTIME_RESULT_FAILURE, 1u);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_STOP,
            CHUM_RUNTIME_RESULT_FAILURE, 1u);
        if (store_ready) kilixstate_store_close(&store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        return EXIT_FAILURE;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_ACCESSIBILITY,
        CHUM_RUNTIME_RESULT_OK, 0u);
    game_accessibility_apply(&game, &accessibility);
    if (load_result == KILIXSTATE_OK && !accessibility_required)
        game.cinematic_reduced_motion = saved_reduced_motion;
    game_audio_settings_init(&audio_settings);
    if (audio_path &&
        !game_audio_load_config(
            &audio_settings, audio_path, audio_required,
            audio_error, sizeof audio_error)) {
        (void)fprintf(
            stderr, "%s: audio initialization failed: %s\n",
            GAME_PROFILE.id, audio_error);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_AUDIO,
            CHUM_RUNTIME_RESULT_FAILURE, 1u);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_STOP,
            CHUM_RUNTIME_RESULT_FAILURE, 2u);
        if (store_ready) kilixstate_store_close(&store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        return EXIT_FAILURE;
    }
    audio_ready = game_audio_init(&audio, true, &audio_settings);
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_AUDIO,
        audio_ready ? CHUM_RUNTIME_RESULT_OK :
                      CHUM_RUNTIME_RESULT_DEGRADED,
        audio_ready ? 0u : 2u);
    game_audio_sync(&audio, &game);
    if (!game_input_init(&input) ||
        (controls_path &&
         !game_input_load_config(
             &input, controls_path, controls_required,
             controls_error, sizeof controls_error))) {
        (void)fprintf(
            stderr, "%s: controls initialization failed: %s\n",
            GAME_PROFILE.id,
            controls_path ? controls_error : "default bindings");
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_CONTROLS,
            CHUM_RUNTIME_RESULT_FAILURE, 1u);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_STOP,
            CHUM_RUNTIME_RESULT_FAILURE, 3u);
        game_input_shutdown(&input);
        game_audio_shutdown(&audio);
        if (store_ready) kilixstate_store_close(&store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        return EXIT_FAILURE;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_CONTROLS,
        CHUM_RUNTIME_RESULT_OK, 0u);

    kittyts_session_init(&terminal_session);
    kittyts_options_init(&terminal_options);
    /* The logical frame is 320x240, drawn at the largest integer scale
       that fits. The floor is 640x480 so the frame is never presented
       below 2x, where 8x16 glyphs stop being readable on a normal
       desktop panel. 1024x768 is the comfortable target (3x, with a
       small border); a larger terminal simply earns a larger integer
       scale, up to 6x. */
    terminal_options.framebuffer.min_width = GAME_LOGICAL_WIDTH * 2;
    terminal_options.framebuffer.min_height = GAME_LOGICAL_HEIGHT * 2;
    terminal_options.framebuffer.max_width = GAME_LOGICAL_WIDTH * 6;
    terminal_options.framebuffer.max_height = GAME_LOGICAL_HEIGHT * 6;
    if (kittyts_start(&terminal_session, STDIN_FILENO, STDOUT_FILENO,
                      &terminal_options) != 0) {
        (void)fprintf(stderr, "%s: terminal start failed: %s\n",
                      GAME_PROFILE.id, strerror(errno));
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_TERMINAL,
            CHUM_RUNTIME_RESULT_FAILURE, (uint32_t)errno);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_STOP,
            CHUM_RUNTIME_RESULT_FAILURE, 4u);
        game_audio_shutdown(&audio);
        game_input_shutdown(&input);
        if (store_ready) kilixstate_store_close(&store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        return EXIT_FAILURE;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_TERMINAL,
        CHUM_RUNTIME_RESULT_OK, 0u);
    if (!kilix_game_signals_install(&signals)) {
        (void)fprintf(stderr, "%s: signal scope failed\n", GAME_PROFILE.id);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_SIGNAL,
            CHUM_RUNTIME_RESULT_FAILURE, 0u);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_STOP,
            CHUM_RUNTIME_RESULT_FAILURE, 5u);
        kittyts_stop(&terminal_session);
        game_audio_shutdown(&audio);
        game_input_shutdown(&input);
        if (store_ready) kilixstate_store_close(&store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        return EXIT_FAILURE;
    }
    width = kittyts_width(&terminal_session);
    height = kittyts_height(&terminal_session);
    if (!ki_td_soft_renderer_init(&renderer, width, height)) {
        failed = true;
        game.quit = true;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_RENDERER,
        failed ? CHUM_RUNTIME_RESULT_FAILURE :
                 CHUM_RUNTIME_RESULT_OK,
        failed ? 1u : 0u);
    kilix_game_clock_options_init(&clock_options);
    clock_options.step_ns =
        KILIX_GAME_NANOSECONDS_PER_SECOND /
        (int64_t)CHUM_FIXED_UPDATE_HZ;
    if (!failed && !kilix_game_clock_init(&clock, &clock_options)) {
        failed = true;
        game.quit = true;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_CLOCK,
        failed ? CHUM_RUNTIME_RESULT_FAILURE :
                 CHUM_RUNTIME_RESULT_OK,
        failed ? 1u : 0u);
    next_frame = kilix_game_monotonic_ns();
    last_input_ms = next_frame / INT64_C(1000000);
    if (!failed) kilix_game_clock_reset(&clock, next_frame);

    while (!game.quit && !kilix_game_signals_requested(&signals)) {
        int resized_width;
        int resized_height;
        int64_t now;
        kilix_game_frame frame;
        uint32_t step;
        kittykb_event event;
        kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
        size_t action_count;
        int64_t input_now_ms;
        uint32_t input_elapsed_ms;

        if (kittyts_check_resize(&terminal_session, &resized_width,
                                 &resized_height) &&
            !ki_td_soft_renderer_resize(&renderer, resized_width,
                                        resized_height)) {
            failed = true;
            break;
        }
        if (kittyts_read_input(&terminal_session) < 0) {
            if (errno == EINTR &&
                kilix_game_signals_requested(&signals)) break;
            failed = true;
            break;
        }
        while (kittyts_next_key_event(&terminal_session, &event)) {
            action_count = game_input_key(
                &input, &event, actions, GAME_INPUT_EVENT_CAPACITY);
            handle_input_actions(
                &input, actions, action_count,
                &game, &audio, &store, store_ready);
        }

        now = kilix_game_monotonic_ns();
        input_now_ms = now / INT64_C(1000000);
        input_elapsed_ms =
            input_now_ms > last_input_ms ?
            (uint32_t)(
                input_now_ms - last_input_ms > INT64_C(1000) ?
                INT64_C(1000) : input_now_ms - last_input_ms) : 0u;
        action_count = game_input_poll(
            &input, input_now_ms, input_elapsed_ms,
            actions, GAME_INPUT_EVENT_CAPACITY);
        handle_input_actions(
            &input, actions, action_count,
            &game, &audio, &store, store_ready);
        game_set_prompt_device(
            &game, game_input_prompt_device(&input));
        game_audio_sync(&audio, &game);
        last_input_ms = input_now_ms;
        frame = kilix_game_clock_advance(&clock, now);
        for (step = 0u; step < frame.steps; ++step) {
            game_update(&game);
            game_audio_update(
                &audio, (float)kilix_game_clock_step_seconds(&clock));
        }
        if (now >= next_frame) {
            if (!game_render(&renderer, &game) ||
                !kittyts_present(&terminal_session, renderer.rgba,
                                 renderer.width, renderer.height)) {
                failed = true;
                break;
            }
            next_frame += KILIX_GAME_NANOSECONDS_PER_SECOND / INT64_C(30);
            if (next_frame < now)
                next_frame = now + KILIX_GAME_NANOSECONDS_PER_SECOND /
                                   INT64_C(30);
        }
        (void)kilix_game_sleep_until_ns(
            kilix_game_monotonic_ns() + INT64_C(2000000));
    }

    if (kilix_game_signals_requested(&signals))
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_SIGNAL,
            CHUM_RUNTIME_RESULT_OK,
            (uint32_t)kilix_game_signals_number(&signals));
    if (store_ready) {
        kilixstate_result save_result = game_save_store(&store, &game);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_SAVE,
            save_result == KILIXSTATE_OK ?
                CHUM_RUNTIME_RESULT_OK :
                CHUM_RUNTIME_RESULT_FAILURE,
            (uint32_t)save_result);
    }
    kittyts_stop(&terminal_session);
    kilix_game_signals_restore(&signals);
    ki_td_soft_renderer_destroy(&renderer);
    game_audio_shutdown(&audio);
    game_input_shutdown(&input);
    if (store_ready) kilixstate_store_close(&store);
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_STOP,
        failed ? CHUM_RUNTIME_RESULT_FAILURE :
                 CHUM_RUNTIME_RESULT_OK,
        failed ? 1u : 0u);
    if (log_ready) chum_runtime_log_close(&runtime_log);
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

static void usage(const char *program)
{
    (void)fprintf(stderr,
        "usage: %s [--selftest | --render-test FILE | "
        "--physical-actors-test FILE | "
        "--district-landmarks-test FILE | "
        "--mission-sites-test FILE | "
        "--cinematic-test FILE | --save-test DIR | "
        "--save-corruption-test DIR | --campaign-test | "
        "--campaign-routes-test | "
        "--campaign-cadence-test | "
        "--combat-cadence-test | "
        "--encounter-awareness-test | "
        "--physical-movement-test | "
        "--same-world-encounter-test | "
        "--run-resolution-test | "
        "--runner-ai-test | "
        "--character-sheet-test | "
        "--economy-test | --contract-test | --goal-lifecycle-test | "
        "--infiltration-test | "
        "--combat-choice-test | --recovery-economy-test | "
        "--special-test | --content-breadth-test | "
        "--special-feedback-test | --feedback-latency-test | "
        "--world-scroll-test | "
        "--matrix-test | "
        "--matrix-ui-test FILE | "
        "--equipment-preview-test FILE | "
        "--conversation-ui-test FILE | "
        "--identity-object-art-test FILE | "
        "--dialogue-test | "
        "--store-availability-test | "
        "--acquisition-route-test | "
        "--save-boundary-test | --failure-test | --archetype-route-test | "
        "--advancement-test | --world-topology-test | --area-action-test | "
        "--loyalty-test | --roster-consequence-test | "
        "--runner-loadout-test | "
        "--inventory-ownership-test | --stash-lifecycle-test | "
        "--inventory-verbs-test | --controller-input-test | "
        "--controls-check FILE | --controls FILE | "
        "--accessibility-test FILE | --accessibility-check FILE | "
        "--accessibility FILE | "
        "--localization-test FILE | --area-revisit-test FILE | "
        "--locale LOCALE | "
        "--graphics-check | --release-readiness-test DIR | "
        "--mixed-mode-soak-test DIR | "
        "--audio-state-test FILE | --audio-check FILE | --audio FILE | "
        "--telemetry-report FILE | "
        "--fixture-test DIR | --fixture-export FILE | "
        "--audio-test | --version]\n",
        program);
}

int main(int argc, char **argv)
{
    bool graphics_ready;

    if (argc == 3 && strcmp(argv[1], "--telemetry-report") == 0)
        return telemetry_report(argv[2]);
    if (argc == 3 &&
        strcmp(argv[1], "--release-readiness-test") == 0)
        return release_readiness_test(argv[2]);
    if (argc == 3 &&
        strcmp(argv[1], "--mixed-mode-soak-test") == 0)
        return mixed_mode_soak_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--save-corruption-test") == 0)
        return save_corruption_test(argv[2]);
    if (argc == 2 &&
        strcmp(argv[1], "--campaign-routes-test") == 0)
        return campaign_routes_test();
    if (argc == 2 &&
        strcmp(argv[1], "--campaign-cadence-test") == 0)
        return campaign_cadence_test();
    if (argc == 2 &&
        strcmp(argv[1], "--combat-cadence-test") == 0)
        return combat_cadence_test();
    if (argc == 2 &&
        strcmp(argv[1], "--encounter-awareness-test") == 0)
        return encounter_awareness_test();
    if (argc == 2 &&
        strcmp(argv[1], "--physical-movement-test") == 0)
        return physical_movement_test();
    if (argc == 2 &&
        strcmp(argv[1], "--same-world-encounter-test") == 0)
        return same_world_encounter_test();
    if (argc == 2 &&
        strcmp(argv[1], "--run-resolution-test") == 0)
        return run_resolution_test();
    if (argc == 2 && strcmp(argv[1], "--runner-ai-test") == 0)
        return runner_ai_test();
    if (argc == 2 &&
        strcmp(argv[1], "--character-sheet-test") == 0)
        return character_sheet_test();
    if (argc == 2 && strcmp(argv[1], "--special-feedback-test") == 0)
        return special_feedback_test();
    if (argc == 2 && strcmp(argv[1], "--feedback-latency-test") == 0)
        return feedback_latency_test();
    if (argc == 2 && strcmp(argv[1], "--world-scroll-test") == 0)
        return world_scroll_test();
    if (argc == 2 && strcmp(argv[1], "--content-breadth-test") == 0)
        return content_breadth_test();
    if (argc == 2 && strcmp(argv[1], "--goal-lifecycle-test") == 0)
        return goal_lifecycle_test();
    graphics_ready = game_graphics_init();
    if (graphics_ready) (void)atexit(game_graphics_shutdown);
    if (argc == 1)
        return run_interactive(
            NULL, false, "accessibility.cfg", false,
            "audio.cfg", false, graphics_ready);
    if (argc == 2 && strcmp(argv[1], "--graphics-check") == 0) {
        if (!graphics_ready) {
            (void)fprintf(stderr, "FAIL graphics-runtime assets unavailable\n");
            return EXIT_FAILURE;
        }
        (void)printf("PASS graphics-runtime assets=loaded\n");
        return EXIT_SUCCESS;
    }
    if (argc == 2 && strcmp(argv[1], "--selftest") == 0) return selftest();
    if (argc == 2 && strcmp(argv[1], "--campaign-test") == 0)
        return campaign_test();
    if (argc == 2 && strcmp(argv[1], "--economy-test") == 0)
        return economy_test();
    if (argc == 2 && strcmp(
            argv[1], "--store-availability-test") == 0)
        return store_availability_test();
    if (argc == 2 && strcmp(
            argv[1], "--acquisition-route-test") == 0)
        return acquisition_route_test();
    if (argc == 2 && strcmp(argv[1], "--contract-test") == 0)
        return contract_test();
    if (argc == 2 && strcmp(argv[1], "--infiltration-test") == 0)
        return infiltration_test();
    if (argc == 2 && strcmp(argv[1], "--combat-choice-test") == 0)
        return combat_choice_test();
    if (argc == 2 && strcmp(argv[1], "--recovery-economy-test") == 0)
        return recovery_economy_test();
    if (argc == 2 && strcmp(argv[1], "--special-test") == 0)
        return special_test();
    if (argc == 2 && strcmp(argv[1], "--matrix-test") == 0)
        return matrix_test();
    if (argc == 3 && strcmp(argv[1], "--matrix-ui-test") == 0)
        return matrix_ui_test(argv[2]);
    if (argc == 3 &&
        strcmp(argv[1], "--equipment-preview-test") == 0)
        return equipment_preview_test(argv[2]);
    if (argc == 3 &&
        strcmp(argv[1], "--conversation-ui-test") == 0)
        return conversation_ui_test(argv[2]);
    if (argc == 3 &&
        strcmp(argv[1], "--identity-object-art-test") == 0)
        return identity_object_art_test(argv[2]);
    if (argc == 2 && strcmp(argv[1], "--dialogue-test") == 0)
        return dialogue_test();
    if (argc == 2 && strcmp(argv[1], "--save-boundary-test") == 0)
        return save_boundary_test();
    if (argc == 2 && strcmp(argv[1], "--failure-test") == 0)
        return failure_test();
    if (argc == 2 && strcmp(argv[1], "--archetype-route-test") == 0)
        return archetype_route_test();
    if (argc == 2 && strcmp(argv[1], "--advancement-test") == 0)
        return advancement_test();
    if (argc == 2 && strcmp(argv[1], "--world-topology-test") == 0)
        return world_topology_test();
    if (argc == 2 && strcmp(argv[1], "--area-action-test") == 0)
        return area_action_test();
    if (argc == 2 && strcmp(argv[1], "--loyalty-test") == 0)
        return loyalty_test();
    if (argc == 2 && strcmp(
            argv[1], "--roster-consequence-test") == 0)
        return roster_consequence_test();
    if (argc == 2 && strcmp(
            argv[1], "--runner-loadout-test") == 0)
        return runner_loadout_test();
    if (argc == 2 && strcmp(
            argv[1], "--inventory-ownership-test") == 0)
        return inventory_ownership_test();
    if (argc == 2 && strcmp(
            argv[1], "--stash-lifecycle-test") == 0)
        return stash_lifecycle_test();
    if (argc == 2 && strcmp(
            argv[1], "--inventory-verbs-test") == 0)
        return inventory_verbs_test();
    if (argc == 2 && strcmp(
            argv[1], "--controller-input-test") == 0)
        return controller_input_test();
    if (argc == 3 && strcmp(argv[1], "--controls-check") == 0)
        return controls_check(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--controls") == 0)
        return run_interactive(
            argv[2], true, "accessibility.cfg", false,
            "audio.cfg", false, graphics_ready);
    if (argc == 3 && strcmp(argv[1], "--accessibility-check") == 0)
        return accessibility_check(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--accessibility-test") == 0)
        return accessibility_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--accessibility") == 0)
        return run_interactive(
            NULL, false, argv[2], true, "audio.cfg", false,
            graphics_ready);
    if (argc == 3 && strcmp(argv[1], "--localization-test") == 0)
        return localization_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--area-revisit-test") == 0)
        return area_revisit_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--locale") == 0) {
        if (!game_l10n_set_locale_name(argv[2])) {
            (void)fprintf(
                stderr, "unsupported locale: %s (use en-US or qps-ploc)\n",
                argv[2]);
            return 2;
        }
        return run_interactive(
            NULL, false, "accessibility.cfg", false,
            "audio.cfg", false, graphics_ready);
    }
    if (argc == 3 && strcmp(argv[1], "--audio-check") == 0)
        return audio_config_check(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--audio-state-test") == 0)
        return audio_state_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--audio") == 0)
        return run_interactive(
            NULL, false, "accessibility.cfg", false, argv[2], true,
            graphics_ready);
    if (argc == 3 && strcmp(argv[1], "--render-test") == 0)
        return render_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--physical-actors-test") == 0)
        return physical_actor_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--district-landmarks-test") == 0)
        return district_landmarks_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--mission-sites-test") == 0)
        return mission_sites_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--cinematic-test") == 0)
        return cinematic_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--save-test") == 0)
        return save_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--fixture-test") == 0)
        return fixture_test(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--fixture-export") == 0)
        return fixture_export(argv[2]);
    if (argc == 2 && strcmp(argv[1], "--audio-test") == 0)
        return audio_test();
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        (void)printf("%s 0.65.0\n", GAME_PROFILE.id);
        return EXIT_SUCCESS;
    }
    usage(argv[0]);
    return 2;
}
