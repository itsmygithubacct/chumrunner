/*
 * Physical actor, district landmark, mission site, and cinematic capture
 * commands.
 */

#include "main_internal.h"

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

int physical_actor_test(const char *path)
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

int district_landmarks_test(const char *path)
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
        UINT32_C(0x981bd1ea), UINT32_C(0xcdf2e5d5),
        UINT32_C(0x9780fd18), UINT32_C(0xe4852ad8),
        UINT32_C(0x40f0ab3d), UINT32_C(0x5423faaf),
        UINT32_C(0x014482bc), UINT32_C(0xf7c0935d),
        UINT32_C(0xd6919ca2), UINT32_C(0xda5dca7a),
        UINT32_C(0xa0dbbb95), UINT32_C(0xbbc7143b),
        UINT32_C(0x023604b4), UINT32_C(0x20c180c0),
        UINT32_C(0xa1616a5b), UINT32_C(0xfe67de0f),
        UINT32_C(0x9ef16051), UINT32_C(0xdfddedbd),
        UINT32_C(0xbe780c66), UINT32_C(0x1aa4c1f5),
        UINT32_C(0x67428672), UINT32_C(0xefa9192c),
        UINT32_C(0x0258d7b5), UINT32_C(0x173197d1),
        UINT32_C(0xb50b0ed0), UINT32_C(0xd3af7176),
        UINT32_C(0x8e65b9f9), UINT32_C(0xd41702d7),
        UINT32_C(0x6320e342), UINT32_C(0xd882a29c),
        UINT32_C(0x0f14d399), UINT32_C(0x2194d26a),
        UINT32_C(0xa2c4ce42), UINT32_C(0x38b419f4),
        UINT32_C(0x2c22b2af), UINT32_C(0x775dcc0b),
        UINT32_C(0x0bf90345), UINT32_C(0xd3429eb6),
        UINT32_C(0x141ac36f), UINT32_C(0xf17c46b3),
        UINT32_C(0xcc84c535), UINT32_C(0x0f3bbb66),
        UINT32_C(0x3ab83bc2), UINT32_C(0x2144f947),
        UINT32_C(0x049136a8), UINT32_C(0xd92bf23e),
        UINT32_C(0x130020dc), UINT32_C(0x42a7e6cb),
        UINT32_C(0x305e3175), UINT32_C(0x2eb19694),
        UINT32_C(0x29aa3416), UINT32_C(0xeb0e92cb),
        UINT32_C(0xac9d8cf8), UINT32_C(0x0f4cb259),
        UINT32_C(0x25056c1e), UINT32_C(0x0bb872a8),
        UINT32_C(0xcdf2e5d5)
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

int mission_sites_test(const char *path)
{
    static const char *const part_names[3] = {
        "objective", "security", "extraction"
    };
    static const uint32_t expected[52] = {
        UINT32_C(0xdd5779c6), UINT32_C(0x68b77f8e),
        UINT32_C(0x8eaf5277), UINT32_C(0xc4cebef0),
        UINT32_C(0x4564cb21), UINT32_C(0xc170c1c8),
        UINT32_C(0xe37164cc), UINT32_C(0xf3d4b550),
        UINT32_C(0x8c2db85a), UINT32_C(0x8dd14bd0),
        UINT32_C(0x3c07012c), UINT32_C(0xf47d3d00),
        UINT32_C(0x84ae1644), UINT32_C(0xa2e826d2),
        UINT32_C(0xbe7a3b3d), UINT32_C(0x81eb5762),
        UINT32_C(0x94f83292), UINT32_C(0xc473adae),
        UINT32_C(0xf7098d95), UINT32_C(0xd4bd70e4),
        UINT32_C(0x82fcc82d), UINT32_C(0xd29cc9fd),
        UINT32_C(0xba66dfd2), UINT32_C(0x58e4cd84),
        UINT32_C(0x21279fdc), UINT32_C(0x757c44fb),
        UINT32_C(0xe71e6a1d), UINT32_C(0x72b25d78),
        UINT32_C(0x4e45e3c9), UINT32_C(0x47cc226b),
        UINT32_C(0x573f2987), UINT32_C(0x28251f78),
        UINT32_C(0x46d8c999), UINT32_C(0x81c60cf1),
        UINT32_C(0x4f8138e9), UINT32_C(0x72801c44),
        UINT32_C(0xf19fc48f), UINT32_C(0xf9bf14e1),
        UINT32_C(0xe0639042), UINT32_C(0x6d574c21),
        UINT32_C(0xbacb04d9), UINT32_C(0x8b8025ec),
        UINT32_C(0x2c694ca9), UINT32_C(0xe5eb80f3),
        UINT32_C(0x6606705a), UINT32_C(0x38fe3e7d),
        UINT32_C(0xc681ee1c), UINT32_C(0x53453554),
        UINT32_C(0x1051835f), UINT32_C(0x014c3fea),
        UINT32_C(0xa75689ec), UINT32_C(0x94404a61)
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

int cinematic_test(const char *path)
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
