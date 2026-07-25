#include "telemetry.h"

#include "game.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool telemetry_fail(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

static bool telemetry_section_fail(
    char *error, size_t error_size,
    const char *section, const char *detail)
{
    if (error && error_size)
        (void)snprintf(
            error, error_size, "%s telemetry failed: %.96s",
            section, detail ? detail : "unknown error");
    return false;
}

static bool telemetry_collect(
    chum_contract_report *contracts,
    chum_economy_report *economy,
    chum_combat_choice_report *combat,
    chum_failure_report *failures,
    uint32_t *campaign_hash,
    char *error, size_t error_size)
{
    char detail[160] = {0};
    if (!contracts || !economy || !combat || !failures || !campaign_hash)
        return telemetry_fail(
            error, error_size, "telemetry output storage is missing");
    if (!game_contract_selftest(
            detail, sizeof detail, contracts) ||
        contracts->hash != GAME_EXPECTED_CONTRACT_CRC)
        return telemetry_section_fail(
            error, error_size, "run-generation", detail);
    if (!game_economy_selftest(
            detail, sizeof detail, economy) ||
        economy->hash != GAME_EXPECTED_ECONOMY_CRC)
        return telemetry_section_fail(
            error, error_size, "economy", detail);
    if (!game_combat_choice_selftest(
            detail, sizeof detail, combat))
        return telemetry_section_fail(
            error, error_size, "combat", detail);
    if (!game_matrix_selftest(detail, sizeof detail))
        return telemetry_section_fail(
            error, error_size, "matrix", detail);
    if (!game_campaign_selftest(
            detail, sizeof detail, campaign_hash) ||
        *campaign_hash != GAME_EXPECTED_CAMPAIGN_CRC)
        return telemetry_section_fail(
            error, error_size, "build", detail);
    if (!game_failure_selftest(
            detail, sizeof detail, failures))
        return telemetry_section_fail(
            error, error_size, "failure", detail);
    return true;
}

static bool telemetry_write(
    FILE *stream,
    const chum_contract_report *contracts,
    const chum_economy_report *economy,
    const chum_combat_choice_report *combat,
    const chum_failure_report *failures,
    uint32_t campaign_hash)
{
    int written;
    if (!stream || !contracts || !economy || !combat || !failures)
        return false;
    written = fprintf(
        stream,
        "{\n"
        "  \"schema\": \"chumrunner.local-telemetry\",\n"
        "  \"schema_version\": %d,\n"
        "  \"game\": \"chumrunner\",\n"
        "  \"build_version\": \"%s\",\n"
        "  \"seed_profile\": {\n"
        "    \"id\": \"fixed-v1\",\n"
        "    \"run_first\": 1,\n"
        "    \"run_count\": 10000,\n"
        "    \"economy_base\": \"6a09e667\",\n"
        "    \"economy_profiles\": 3,\n"
        "    \"economy_per_profile\": 2048,\n"
        "    \"matrix_first\": 1,\n"
        "    \"matrix_count\": 10000\n"
        "  },\n"
        "  \"privacy\": {\n"
        "    \"local_only\": true,\n"
        "    \"network_access\": false,\n"
        "    \"personal_data\": false,\n"
        "    \"environment_data\": false,\n"
        "    \"timestamps\": false\n"
        "  },\n"
        "  \"run_generation\": {\n"
        "    \"generated\": %d,\n"
        "    \"families\": %d,\n"
        "    \"transitions\": %d,\n"
        "    \"reward_min\": %d,\n"
        "    \"reward_max\": %d,\n"
        "    \"fingerprint\": \"%08x\"\n"
        "  },\n"
        "  \"economy\": {\n"
        "    \"simulations\": %d,\n"
        "    \"constrained_campaigns\": %d,\n"
        "    \"credits_min\": %d,\n"
        "    \"credits_max\": %d,\n"
        "    \"income_routes\": %d,\n"
        "    \"expense_families\": %d,\n"
        "    \"payroll_settlements\": %d,\n"
        "    \"payroll_paid_runners\": %d,\n"
        "    \"payroll_lapses\": %d,\n"
        "    \"upgrade_sinks\": %d,\n"
        "    \"anti_profit_cycles\": %d,\n"
        "    \"bankruptcy_recoveries\": %d,\n"
        "    \"fingerprint\": \"%08x\"\n"
        "  },\n"
        "  \"combat\": {\n"
        "    \"categories\": %d,\n"
        "    \"scenarios\": %d,\n"
        "    \"comparisons\": %d,\n"
        "    \"optimal_winners\": %d,\n"
        "    \"positioning_checks\": %d,\n"
        "    \"resource_checks\": %d,\n"
        "    \"collateral_checks\": %d,\n"
        "    \"capture_checks\": %d,\n"
        "    \"ordinary_armor_checks\": %d\n"
        "  },\n"
        "  \"matrix\": {\n"
        "    \"decks\": %d,\n"
        "    \"programs\": %d,\n"
        "    \"program_roles\": 5,\n"
        "    \"ice_families\": %d,\n"
        "    \"objectives\": %d,\n"
        "    \"authored_systems\": %d,\n"
        "    \"generated_systems\": 10000\n"
        "  },\n"
        "  \"build\": {\n"
        "    \"missions\": %d,\n"
        "    \"areas\": %d,\n"
        "    \"battlefields\": %d,\n"
        "    \"equipment_records\": %d,\n"
        "    \"spells\": %d,\n"
        "    \"enemy_archetypes\": %d,\n"
        "    \"matrix_systems\": %d,\n"
        "    \"save_version\": 12,\n"
        "    \"save_bytes\": %u,\n"
        "    \"campaign_ticks\": 50000,\n"
        "    \"campaign_fingerprint\": \"%08x\"\n"
        "  },\n"
        "  \"failure\": {\n"
        "    \"cases\": %d,\n"
        "    \"combat_losses\": %d,\n"
        "    \"run_failures\": %d,\n"
        "    \"travel_exhaustion\": %d,\n"
        "    \"zero_credit_routes\": %d,\n"
        "    \"roundtrips\": %d\n"
        "  }\n"
        "}\n",
        GAME_TELEMETRY_SCHEMA_VERSION,
        GAME_TELEMETRY_BUILD_VERSION,
        contracts->generated,
        contracts->playable_families,
        contracts->transitions,
        contracts->lowest_reward,
        contracts->highest_reward,
        (unsigned int)contracts->hash,
        economy->simulations,
        economy->constrained_campaigns,
        economy->lowest_credits,
        economy->highest_credits,
        economy->income_routes,
        economy->expense_families,
        economy->payroll_settlements,
        economy->payroll_paid_runners,
        economy->payroll_lapses,
        economy->upgrade_sinks,
        economy->anti_profit_cycles,
        economy->bankruptcy_recoveries,
        (unsigned int)economy->hash,
        combat->categories,
        combat->scenarios,
        combat->comparisons,
        combat->optimal_winners,
        combat->positioning_checks,
        combat->resource_checks,
        combat->collateral_checks,
        combat->capture_checks,
        combat->ordinary_armor_checks,
        CHUM_CYBERDECK_COUNT,
        CHUM_PROGRAM_COUNT,
        CHUM_MATRIX_ICE_COUNT,
        CHUM_MATRIX_OBJECTIVE_COUNT,
        CHUM_MATRIX_SYSTEM_COUNT,
        CHUM_MISSION_COUNT,
        CHUM_AREA_COUNT,
        CHUM_BATTLEFIELD_COUNT,
        CHUM_EQUIPMENT_COUNT,
        CHUM_SPELL_COUNT,
        CHUM_ENEMY_ARCHETYPE_COUNT,
        CHUM_MATRIX_SYSTEM_COUNT,
        GAME_SAVE_BYTES,
        (unsigned int)campaign_hash,
        failures->cases,
        failures->combat_losses,
        failures->run_failures,
        failures->travel_exhaustion,
        failures->zero_credit_routes,
        failures->roundtrips);
    return written > 0 && !ferror(stream);
}

bool game_telemetry_export(const char *path, char *error, size_t error_size)
{
    chum_contract_report contracts = {0};
    chum_economy_report economy = {0};
    chum_combat_choice_report combat = {0};
    chum_failure_report failures = {0};
    uint32_t campaign_hash = 0u;
    char *temporary;
    size_t path_size;
    FILE *stream;
    bool written;

    if (!path || !path[0])
        return telemetry_fail(
            error, error_size, "telemetry output path is empty");
    path_size = strlen(path);
    if (path_size > SIZE_MAX - 5u)
        return telemetry_fail(
            error, error_size, "telemetry output path is too long");
    temporary = malloc(path_size + 5u);
    if (!temporary)
        return telemetry_fail(
            error, error_size, "telemetry temporary path allocation failed");
    (void)memcpy(temporary, path, path_size);
    (void)memcpy(temporary + path_size, ".tmp", 5u);

    if (!telemetry_collect(
            &contracts, &economy, &combat, &failures, &campaign_hash,
            error, error_size)) {
        free(temporary);
        return false;
    }

    stream = fopen(temporary, "wb");
    if (!stream) {
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "cannot open telemetry temporary file: %s",
                strerror(errno));
        free(temporary);
        return false;
    }
    written = telemetry_write(
        stream, &contracts, &economy, &combat, &failures, campaign_hash);
    if (fflush(stream) != 0) written = false;
    if (fclose(stream) != 0) written = false;
    if (!written) {
        (void)remove(temporary);
        free(temporary);
        return telemetry_fail(
            error, error_size, "cannot write telemetry report");
    }
    if (rename(temporary, path) != 0) {
        if (error && error_size)
            (void)snprintf(
                error, error_size,
                "cannot publish telemetry report: %s",
                strerror(errno));
        (void)remove(temporary);
        free(temporary);
        return false;
    }
    free(temporary);
    if (error && error_size) error[0] = '\0';
    return true;
}
