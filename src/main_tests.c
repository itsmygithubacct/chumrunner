/*
 * Selftest, campaign, systems, fixture, save, audio, and telemetry
 * commands.
 */

#include "main_internal.h"

int selftest(void)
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

int campaign_test(void)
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

int campaign_routes_test(void)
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

int campaign_cadence_test(void)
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

int combat_cadence_test(void)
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

int encounter_awareness_test(void)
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

int physical_movement_test(void)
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

int same_world_encounter_test(void)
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

int run_resolution_test(void)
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

int runner_ai_test(void)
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

int character_sheet_test(void)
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

int economy_test(void)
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

int store_availability_test(void)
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

int acquisition_route_test(void)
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

int contract_test(void)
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

int goal_lifecycle_test(void)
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

int infiltration_test(void)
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

int combat_choice_test(void)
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

int recovery_economy_test(void)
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

int special_test(void)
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

int content_breadth_test(void)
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

int special_feedback_test(void)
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

int matrix_test(void)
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

int dialogue_test(void)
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

int save_boundary_test(void)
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

int failure_test(void)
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

int archetype_route_test(void)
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

int advancement_test(void)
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

int world_topology_test(void)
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

int area_action_test(void)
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

int loyalty_test(void)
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

int roster_consequence_test(void)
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

int inventory_ownership_test(void)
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

int stash_lifecycle_test(void)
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

int fixture_test(const char *directory)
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

int fixture_export(const char *path)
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

int save_test(const char *base_directory)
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

int save_corruption_test(const char *base_directory)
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

int audio_test(void)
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

int telemetry_report(const char *path)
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

int audio_config_check(const char *path)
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

int audio_state_test(const char *path)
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
