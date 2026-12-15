/*
 * Headless verification for the front-end shell, settings, Dossier
 * records, and the difficulty policy.
 */

#include "main_internal.h"
#include "records.h"
#include "settings.h"
#include "shell.h"

static int shell_checks;
static int shell_failures;

#define CHECK(condition, ...)                                           \
    do {                                                                \
        ++shell_checks;                                                 \
        if (!(condition)) {                                             \
            ++shell_failures;                                           \
            (void)fprintf(stderr, "FAIL shell %s:%d: ", __FILE__,       \
                          __LINE__);                                    \
            (void)fprintf(stderr, __VA_ARGS__);                         \
            (void)fputc('\n', stderr);                                  \
        }                                                               \
    } while (0)

static game_state shell_demo;

/* ---- settings ---------------------------------------------------------- */

static void settings_tests(void)
{
    chum_settings settings;
    chum_settings decoded;
    char text[CHUM_SETTINGS_BYTES];
    char value[48];
    size_t length;
    int step;

    chum_settings_init(&settings);
    CHECK(chum_settings_valid(&settings), "defaults are valid");
    CHECK(settings.difficulty == GAME_DIFFICULTY_STANDARD,
          "default difficulty is STANDARD");
    CHECK(settings.mouse && settings.attract, "mouse and demo default on");

    for (step = 0; step < 20; ++step)
        (void)chum_setting_step(&settings, CHUM_SETTING_MUSIC, 1);
    CHECK(settings.audio.volumes[KILIX_GAME_AUDIO_BUS_MUSIC] == 100,
          "music volume clamps at 100");
    CHECK(!chum_setting_step(&settings, CHUM_SETTING_MUSIC, 1),
          "a clamped slider reports no change");
    for (step = 0; step < 20; ++step)
        (void)chum_setting_step(&settings, CHUM_SETTING_MUSIC, -1);
    CHECK(settings.audio.volumes[KILIX_GAME_AUDIO_BUS_MUSIC] == 0,
          "music volume clamps at 0");
    settings.audio.volumes[KILIX_GAME_AUDIO_BUS_AMBIENCE] = 65;
    (void)chum_setting_step(&settings, CHUM_SETTING_AMBIENCE, -1);
    CHECK(settings.audio.volumes[KILIX_GAME_AUDIO_BUS_AMBIENCE] == 60,
          "off-grid volume snaps down to the step grid");
    (void)chum_setting_step(&settings, CHUM_SETTING_AMBIENCE, 1);
    CHECK(settings.audio.volumes[KILIX_GAME_AUDIO_BUS_AMBIENCE] == 70,
          "volume steps by ten");
    chum_setting_value(&settings, CHUM_SETTING_AMBIENCE, value,
                       sizeof value);
    CHECK(strcmp(value, "70%") == 0, "volume value text %s", value);

    CHECK(chum_setting_step(&settings, CHUM_SETTING_DIFFICULTY, -1),
          "difficulty steps toward STORY");
    CHECK(settings.difficulty == GAME_DIFFICULTY_STORY, "STORY selected");
    CHECK(!chum_setting_step(&settings, CHUM_SETTING_DIFFICULTY, -1),
          "difficulty does not wrap below STORY");
    (void)chum_setting_step(&settings, CHUM_SETTING_DIFFICULTY, 1);
    (void)chum_setting_step(&settings, CHUM_SETTING_DIFFICULTY, 1);
    CHECK(settings.difficulty == GAME_DIFFICULTY_HARDBOILED,
          "HARDBOILED is the top difficulty");
    chum_setting_value(&settings, CHUM_SETTING_DIFFICULTY, value,
                       sizeof value);
    CHECK(strcmp(value, "HARDBOILED") == 0, "difficulty text %s", value);

    (void)chum_setting_step(&settings, CHUM_SETTING_TEXT_SPEED, -1);
    chum_setting_value(&settings, CHUM_SETTING_TEXT_SPEED, value,
                       sizeof value);
    CHECK(strcmp(value, "FAST") == 0, "text speed text %s", value);
    CHECK(chum_setting_step(&settings, CHUM_SETTING_REDUCED_MOTION, 1) &&
              settings.accessibility.reduced_motion,
          "reduced motion toggles on");
    CHECK(chum_setting_step(&settings, CHUM_SETTING_TRANSPORT, -1) &&
              settings.transport == CHUM_FRAME_TRANSPORT_INLINE,
          "transport cycles backwards to INLINE");
    CHECK(chum_setting_step(&settings, CHUM_SETTING_SCALE, 1) &&
              chum_settings_scale_cap(&settings) == 2,
          "scale cap 2X");
    CHECK(chum_setting_restarts_frame(CHUM_SETTING_SCALE) &&
              chum_setting_restarts_frame(CHUM_SETTING_TRANSPORT) &&
              !chum_setting_restarts_frame(CHUM_SETTING_MUSIC),
          "only frame rows restart the terminal session");
    for (step = 0; step < CHUM_SETTING_COUNT; ++step) {
        CHECK(chum_setting_label((chum_setting_id)step)[0] != '\0',
              "row %d has a label", step);
        CHECK(chum_setting_help((chum_setting_id)step)[0] != '\0',
              "row %d has help", step);
        chum_setting_value(&settings, (chum_setting_id)step, value,
                           sizeof value);
        CHECK(value[0] != '\0', "row %d has a value", step);
    }

    length = chum_settings_encode(&settings, text, sizeof text);
    CHECK(length > 0u, "settings encode");
    chum_settings_init(&decoded);
    CHECK(chum_settings_decode(&decoded, text, length),
          "settings decode their own encoding");
    CHECK(memcmp(&decoded, &settings, sizeof settings) == 0,
          "settings round-trip exactly");
    {
        static const char *const bad[] = {
            "master-volume=50\n",
            "version=9\nmaster-volume=50\n",
            "version=1\nmaster-volume=101\n",
            "version=1\ndifficulty=7\n",
            "version=1\nmouse\n",
            "version=1\nscale=-1\n"
        };
        size_t index;
        for (index = 0u; index < sizeof bad / sizeof bad[0]; ++index) {
            chum_settings probe = settings;
            CHECK(!chum_settings_decode(&probe, bad[index],
                                        strlen(bad[index])),
                  "malformed settings %zu rejected", index);
            CHECK(memcmp(&probe, &settings, sizeof probe) == 0,
                  "rejected settings %zu leave the target untouched", index);
        }
    }
    {
        static const char future[] =
            "version=1\nmusic-volume=30\nfuture-option=4\n";
        chum_settings probe;
        chum_settings_init(&probe);
        CHECK(chum_settings_decode(&probe, future, sizeof future - 1u) &&
                  probe.audio.volumes[KILIX_GAME_AUDIO_BUS_MUSIC] == 30,
              "unknown keys from newer builds are ignored");
    }
}

static void settings_store_tests(const char *directory)
{
    kilixstate_store store;
    chum_settings settings;
    chum_settings loaded;
    chum_settings_init(&settings);
    settings.difficulty = GAME_DIFFICULTY_HARDBOILED;
    settings.audio.volumes[KILIX_GAME_AUDIO_BUS_SFX] = 40;
    CHECK(chum_settings_store_init(&store, directory),
          "settings store opens");
    CHECK(chum_settings_save(&store, &settings) == KILIXSTATE_OK,
          "settings save");
    chum_settings_init(&loaded);
    CHECK(chum_settings_load(&store, &loaded) == KILIXSTATE_OK &&
              memcmp(&loaded, &settings, sizeof loaded) == 0,
          "settings load what was saved");
    (void)kilixstate_remove(&store);
    kilixstate_store_close(&store);
}

/* ---- difficulty -------------------------------------------------------- */

static void difficulty_tests(void)
{
    game_state game;
    int damage;
    game_init(&game);
    for (damage = 1; damage <= 40; ++damage) {
        game.difficulty = GAME_DIFFICULTY_STANDARD;
        CHECK(game_difficulty_incoming_damage(&game, damage) == damage &&
                  game_difficulty_outgoing_damage(&game, damage) == damage &&
                  game_difficulty_trace_gain(&game, damage) == damage,
              "STANDARD leaves %d unchanged", damage);
        game.difficulty = GAME_DIFFICULTY_STORY;
        CHECK(game_difficulty_incoming_damage(&game, damage) >= 1 &&
                  game_difficulty_incoming_damage(&game, damage) <= damage,
              "STORY never raises incoming %d", damage);
        CHECK(game_difficulty_outgoing_damage(&game, damage) > damage,
              "STORY raises outgoing %d", damage);
        CHECK(game_difficulty_trace_gain(&game, damage) >= 1 &&
                  game_difficulty_trace_gain(&game, damage) <= damage,
              "STORY slows trace %d", damage);
        game.difficulty = GAME_DIFFICULTY_HARDBOILED;
        CHECK(game_difficulty_incoming_damage(&game, damage) > damage,
              "HARDBOILED raises incoming %d", damage);
        CHECK(game_difficulty_outgoing_damage(&game, damage) == damage,
              "HARDBOILED keeps outgoing %d", damage);
        CHECK(game_difficulty_trace_gain(&game, damage) > damage,
              "HARDBOILED speeds trace %d", damage);
    }
    game.difficulty = GAME_DIFFICULTY_HARDBOILED;
    CHECK(game_difficulty_incoming_damage(&game, 0) == 0 &&
              game_difficulty_trace_gain(&game, -5) == -5,
          "non-positive amounts pass through every difficulty");

    /* The same fight on three difficulties: tougher settings cost HP. */
    {
        int lost[GAME_DIFFICULTY_COUNT] = {0};
        int difficulty;
        for (difficulty = 0; difficulty < GAME_DIFFICULTY_COUNT;
             ++difficulty) {
            game_state fight;
            int before = 0;
            int after = 0;
            int member;
            uint32_t tick;
            game_init(&fight);
            fight.difficulty = (game_difficulty)difficulty;
            if (game_begin_encounter(&fight) != GAME_EVENT_ENCOUNTER) {
                CHECK(false, "encounter starts on difficulty %d",
                      difficulty);
                continue;
            }
            for (member = 0; member < CHUM_CREW_COUNT; ++member)
                before += fight.crew[member].hp;
            for (tick = 0u; tick < 900u &&
                            fight.mode == GAME_MODE_ENCOUNTER;
                 ++tick)
                game_update(&fight);
            for (member = 0; member < CHUM_CREW_COUNT; ++member)
                after += fight.crew[member].hp;
            lost[difficulty] = before - after;
        }
        CHECK(lost[GAME_DIFFICULTY_STORY] <= lost[GAME_DIFFICULTY_STANDARD] &&
                  lost[GAME_DIFFICULTY_STANDARD] <=
                      lost[GAME_DIFFICULTY_HARDBOILED] &&
                  lost[GAME_DIFFICULTY_HARDBOILED] >
                      lost[GAME_DIFFICULTY_STORY],
              "idle crew loses story=%d standard=%d hardboiled=%d HP",
              lost[GAME_DIFFICULTY_STORY], lost[GAME_DIFFICULTY_STANDARD],
              lost[GAME_DIFFICULTY_HARDBOILED]);
        (void)printf("difficulty idle-fight hp-lost story=%d standard=%d "
                     "hardboiled=%d\n",
                     lost[GAME_DIFFICULTY_STORY],
                     lost[GAME_DIFFICULTY_STANDARD],
                     lost[GAME_DIFFICULTY_HARDBOILED]);
    }
}

/* ---- records ----------------------------------------------------------- */

static void records_tests(const char *directory)
{
    chum_records records;
    chum_records decoded;
    chum_records_watch watch;
    game_state game;
    char text[CHUM_RECORDS_BYTES];
    size_t length;
    int frame;

    chum_records_init(&records);
    game_init(&game);
    chum_records_watch_reset(&watch, &game);
    chum_records_note_campaign_started(&records);
    CHECK(records.campaigns_started == 1u, "campaign start counted");

    game.credits = 900;
    game.mode = GAME_MODE_MATRIX;
    CHECK(chum_records_observe(&records, &watch, &game),
          "entering the Matrix changes records");
    CHECK(records.matrix_runs == 1u && records.peak_credits == 900u,
          "matrix run and peak credits");
    (void)chum_records_observe(&records, &watch, &game);
    CHECK(records.matrix_runs == 1u, "staying in the Matrix is one run");
    game.mode = GAME_MODE_WORLD;
    game.credits = 100;
    game.mission_stage = 3;
    (void)chum_records_observe(&records, &watch, &game);
    CHECK(records.contracts_settled == 3u &&
              records.best_contract_stage == 3u &&
              records.peak_credits == 900u,
          "contract progress and peak credits keep the maximum");

    game.mode = GAME_MODE_CINEMATIC;
    game.cinematic_id = 17;
    game.campaign_hour = 140;
    game.difficulty = GAME_DIFFICULTY_HARDBOILED;
    for (frame = 0; frame < 5; ++frame)
        (void)chum_records_observe(&records, &watch, &game);
    CHECK(records.campaigns_finished == 1u &&
              records.endings_mask == 2u &&
              records.fastest_finale_hours == 140u &&
              records.hardboiled_finishes == 1u,
          "one ending playback counts once");
    game.mode = GAME_MODE_WORLD;
    (void)chum_records_observe(&records, &watch, &game);
    game.mode = GAME_MODE_CINEMATIC;
    game.cinematic_id = 16;
    game.campaign_hour = 120;
    (void)chum_records_observe(&records, &watch, &game);
    CHECK(chum_records_endings_found(&records) == 2 &&
              records.fastest_finale_hours == 120u,
          "a second ending and a faster finale");
    game.cinematic_id = 3;
    game.mode = GAME_MODE_WORLD;
    (void)chum_records_observe(&records, &watch, &game);
    game.mode = GAME_MODE_CINEMATIC;
    (void)chum_records_observe(&records, &watch, &game);
    CHECK(records.campaigns_finished == 2u,
          "story cinematics are not endings");
    CHECK(chum_ending_for_cinematic(13) == 2 &&
              chum_ending_for_cinematic(14) == 3 &&
              chum_ending_for_cinematic(0) == -1,
          "ending cinematic map");
    CHECK(strcmp(chum_ending_name(1), "GLASS HARBOR") == 0,
          "ending names");

    {
        game_state fight;
        chum_records_watch fight_watch;
        int index;
        game_init(&fight);
        CHECK(game_begin_encounter(&fight) == GAME_EVENT_ENCOUNTER,
              "fight for records");
        chum_records_watch_reset(&fight_watch, &fight);
        (void)chum_records_observe(&records, &fight_watch, &fight);
        for (index = 0; index < fight.enemy_count; ++index)
            fight.enemies[index].hp = 0;
        fight.mode = GAME_MODE_WORLD;
        (void)chum_records_observe(&records, &fight_watch, &fight);
        CHECK(records.encounters_won == 1u, "a cleared fight is a win");
    }

    for (frame = 0; frame < 95; ++frame)
        (void)chum_records_observe(&records, &watch, &game);
    CHECK(records.play_seconds == 3u, "play time counts in seconds (%u)",
          (unsigned int)records.play_seconds);

    length = chum_records_encode(&records, text, sizeof text);
    CHECK(length > 0u, "records encode");
    chum_records_init(&decoded);
    CHECK(chum_records_decode(&decoded, text, length), "records decode");
    CHECK(decoded.endings_mask == records.endings_mask &&
              decoded.campaigns_finished == records.campaigns_finished &&
              decoded.fastest_finale_hours ==
                  records.fastest_finale_hours &&
              decoded.play_seconds == records.play_seconds &&
              decoded.matrix_runs == records.matrix_runs,
          "records round-trip");
    {
        static const char *const bad[] = {
            "campaigns-started=1\n",
            "version=1\ncampaigns-started=-1\n",
            "version=1\nlast-ending=9\n",
            "version=1\nmatrix-runs\n",
            "version=2\n"
        };
        size_t index;
        for (index = 0u; index < sizeof bad / sizeof bad[0]; ++index) {
            chum_records probe;
            chum_records_init(&probe);
            CHECK(!chum_records_decode(&probe, bad[index],
                                       strlen(bad[index])),
                  "malformed records %zu rejected", index);
        }
    }
    {
        kilixstate_store store;
        chum_records loaded;
        CHECK(chum_records_store_init(&store, directory),
              "records store opens");
        CHECK(chum_records_save(&store, &records) == KILIXSTATE_OK,
              "records save");
        chum_records_init(&loaded);
        CHECK(chum_records_load(&store, &loaded) == KILIXSTATE_OK &&
                  loaded.endings_mask == records.endings_mask,
              "records load");
        (void)kilixstate_remove(&store);
        kilixstate_store_close(&store);
    }
}

/* ---- shell navigation -------------------------------------------------- */

static chum_shell_command press(chum_shell *shell, chum_settings *settings,
                                chum_shell_input input)
{
    return chum_shell_input_event(shell, settings, input);
}

static chum_shell_command click_item(chum_shell *shell,
                                     chum_settings *settings, int index)
{
    chum_shell_rect rect;
    if (!chum_shell_item_rect(shell, index, &rect)) return CHUM_SHELL_CMD_NONE;
    return chum_shell_pointer_click(shell, settings, rect.x + 4.0f,
                                    rect.y + rect.h * 0.5f, 1);
}

static void shell_navigation_tests(void)
{
    chum_shell shell;
    chum_settings settings;
    int index;
    chum_settings_init(&settings);

    chum_shell_init(&shell, &shell_demo, false);
    CHECK(shell.screen == CHUM_SHELL_TITLE, "boot to the title");
    CHECK(shell.title_cursor == 1, "no save focuses NEW CAMPAIGN");
    CHECK(!chum_shell_menu_enabled(&shell, 0), "CONTINUE needs a save");
    (void)press(&shell, &settings, CHUM_SHELL_IN_UP);
    CHECK(shell.title_cursor == 6, "up skips disabled CONTINUE and wraps");
    (void)press(&shell, &settings, CHUM_SHELL_IN_DOWN);
    CHECK(shell.title_cursor == 1, "down wraps past disabled CONTINUE");
    CHECK(click_item(&shell, &settings, 0) == CHUM_SHELL_CMD_NONE &&
              shell.screen == CHUM_SHELL_TITLE,
          "clicking a disabled item does nothing");
    CHECK(chum_shell_take_feedback(&shell) == CHUM_SHELL_FEEDBACK_DENIED,
          "disabled click is denied audibly");
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_NEW_CAMPAIGN,
          "NEW CAMPAIGN without a save starts at once");
    CHECK(!chum_shell_active(&shell) && shell.campaign_live,
          "the campaign is live");

    chum_shell_init(&shell, &shell_demo, true);
    CHECK(shell.title_cursor == 0, "a save focuses CONTINUE");
    (void)press(&shell, &settings, CHUM_SHELL_IN_DOWN);
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_NONE &&
              shell.screen == CHUM_SHELL_CONFIRM &&
              shell.confirm == CHUM_CONFIRM_NEW_CAMPAIGN,
          "NEW CAMPAIGN over a save asks first");
    CHECK(shell.confirm_cursor == 1, "confirmations default to CANCEL");
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    CHECK(shell.screen == CHUM_SHELL_TITLE, "cancel returns to the title");
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    (void)press(&shell, &settings, CHUM_SHELL_IN_LEFT);
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_NEW_CAMPAIGN,
          "confirming starts the new campaign");

    chum_shell_init(&shell, &shell_demo, true);
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_CONTINUE,
          "CONTINUE resumes the save");
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_NONE,
          "inputs with no shell open are ignored");
    {
        static const game_mode modes[] = {
            GAME_MODE_WORLD, GAME_MODE_ENCOUNTER, GAME_MODE_MATRIX
        };
        size_t i;
        for (i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
            CHECK(chum_shell_pause_on_back(&shell, modes[i], true) &&
                      shell.screen == CHUM_SHELL_PAUSE &&
                      shell.help_mode == modes[i] && shell.pause_cursor == 0,
                  "Escape opens pause on Resume");
            CHECK(press(&shell, &settings, CHUM_SHELL_IN_BACK) ==
                      CHUM_SHELL_CMD_RESUME && !chum_shell_active(&shell),
                  "Escape returns to the same game");
        }
        CHECK(!chum_shell_pause_on_back(&shell, GAME_MODE_ENCOUNTER, false) &&
                  !chum_shell_pause_on_back(&shell, GAME_MODE_MATRIX, false) &&
                  !chum_shell_pause_on_back(&shell, GAME_MODE_DIALOGUE, true),
              "controller and dialogue cancel keep their local actions");
    }
    chum_shell_open_pause(&shell, GAME_MODE_WORLD);
    CHECK(shell.screen == CHUM_SHELL_PAUSE && shell.pause_cursor == 0,
          "pause opens on RESUME");
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_BACK) ==
              CHUM_SHELL_CMD_RESUME && !chum_shell_active(&shell),
          "ESC resumes from pause");
    chum_shell_open_pause(&shell, GAME_MODE_WORLD);
    (void)press(&shell, &settings, CHUM_SHELL_IN_DOWN);
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_SAVE && shell.screen == CHUM_SHELL_PAUSE,
          "SAVE keeps the pause menu open");
    for (index = 0; index < 2; ++index)
        (void)press(&shell, &settings, CHUM_SHELL_IN_DOWN);
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    CHECK(shell.screen == CHUM_SHELL_SETTINGS, "pause opens SETTINGS");
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_RIGHT) ==
              CHUM_SHELL_CMD_SETTINGS_CHANGED &&
              settings.difficulty == GAME_DIFFICULTY_HARDBOILED,
          "right raises difficulty and reports a settings change");
    for (index = 0; index < CHUM_SETTING_SCALE; ++index)
        (void)press(&shell, &settings, CHUM_SHELL_IN_DOWN);
    CHECK(shell.settings_cursor == CHUM_SETTING_SCALE &&
              shell.settings_scroll > 0,
          "the settings list scrolls to keep the cursor visible");
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_RIGHT) ==
              CHUM_SHELL_CMD_FRAME_CHANGED,
          "frame rows ask for a frame restart");
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_BACK) ==
              CHUM_SHELL_CMD_NONE && shell.screen == CHUM_SHELL_PAUSE,
          "settings return to pause");
    (void)press(&shell, &settings, CHUM_SHELL_IN_HELP);
    CHECK(shell.screen == CHUM_SHELL_CONTROLS && shell.controls_page == 0,
          "F1 in pause opens the world controls page");
    (void)press(&shell, &settings, CHUM_SHELL_IN_RIGHT);
    CHECK(shell.controls_page == 1, "right turns the controls page");
    (void)press(&shell, &settings, CHUM_SHELL_IN_BACK);
    CHECK(shell.screen == CHUM_SHELL_PAUSE, "controls return to pause");
    (void)press(&shell, &settings, CHUM_SHELL_IN_BACK);
    CHECK(!chum_shell_active(&shell), "pause closes");

    chum_shell_open_controls(&shell, GAME_MODE_MATRIX);
    CHECK(shell.controls_page == 2, "F1 in the Matrix shows MATRIX keys");
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    CHECK(!chum_shell_active(&shell), "controls opened in play return to play");

    chum_shell_open_pause(&shell, GAME_MODE_ENCOUNTER);
    for (index = 0; index < 6; ++index)
        (void)press(&shell, &settings, CHUM_SHELL_IN_DOWN);
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    CHECK(shell.screen == CHUM_SHELL_CONFIRM &&
              shell.confirm == CHUM_CONFIRM_QUIT_TO_TITLE,
          "QUIT TO TITLE asks first");
    CHECK(strstr(chum_shell_confirm_text(&shell), "saved") != NULL,
          "the prompt says the campaign is saved");
    (void)press(&shell, &settings, CHUM_SHELL_IN_LEFT);
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_QUIT_TO_TITLE &&
              shell.screen == CHUM_SHELL_TITLE && !shell.campaign_live,
          "confirmed quit-to-title lands on the title");
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_BACK) == CHUM_SHELL_CMD_NONE &&
              shell.confirm == CHUM_CONFIRM_QUIT,
          "ESC on the title asks to quit");
    (void)press(&shell, &settings, CHUM_SHELL_IN_BACK);
    CHECK(shell.screen == CHUM_SHELL_TITLE, "the quit prompt cancels");

    /* Dossier and credits from the title. */
    shell.title_cursor = 4;
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    CHECK(shell.screen == CHUM_SHELL_DOSSIER, "DOSSIER opens");
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    CHECK(shell.screen == CHUM_SHELL_TITLE, "DOSSIER closes to the title");
    shell.title_cursor = 5;
    (void)press(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    CHECK(shell.screen == CHUM_SHELL_CREDITS, "CREDITS opens");
    (void)press(&shell, &settings, CHUM_SHELL_IN_BACK);
    CHECK(shell.screen == CHUM_SHELL_TITLE, "CREDITS closes");
    shell.title_cursor = 6;
    CHECK(press(&shell, &settings, CHUM_SHELL_IN_CONFIRM) ==
              CHUM_SHELL_CMD_QUIT && shell.quit_requested,
          "QUIT on the title quits");
}

static void shell_pointer_tests(void)
{
    chum_shell shell;
    chum_settings settings;
    chum_shell_rect rect;
    int index;
    chum_settings_init(&settings);
    chum_shell_init(&shell, &shell_demo, true);
    for (index = 0; index < chum_shell_menu_count(&shell); ++index) {
        int other;
        CHECK(chum_shell_item_rect(&shell, index, &rect), "title rect %d",
              index);
        CHECK(rect.x >= 0.0f && rect.y >= 0.0f &&
                  rect.x + rect.w <= (float)GAME_LOGICAL_WIDTH &&
                  rect.y + rect.h <= (float)GAME_LOGICAL_HEIGHT,
              "title rect %d inside the frame", index);
        for (other = 0; other < index; ++other) {
            chum_shell_rect earlier;
            (void)chum_shell_item_rect(&shell, other, &earlier);
            CHECK(rect.y >= earlier.y + earlier.h ||
                      earlier.y >= rect.y + rect.h,
                  "title rects %d and %d do not overlap", other, index);
        }
    }
    (void)chum_shell_item_rect(&shell, 2, &rect);
    CHECK(chum_shell_pointer_move(&shell, rect.x + 3.0f, rect.y + 3.0f) &&
              shell.title_cursor == 2 && shell.hover == 2,
          "hover moves keyboard focus");
    CHECK(!chum_shell_pointer_move(&shell, rect.x + 4.0f, rect.y + 3.0f),
          "moving inside the same row is not a change");
    (void)chum_shell_pointer_click(&shell, &settings, rect.x + 3.0f,
                                   rect.y + 3.0f, 1);
    CHECK(shell.screen == CHUM_SHELL_SETTINGS, "click opens SETTINGS");
    (void)chum_shell_item_rect(&shell, CHUM_SETTING_MASTER, &rect);
    settings.audio.volumes[KILIX_GAME_AUDIO_BUS_MASTER] = 50;
    CHECK(chum_shell_pointer_click(&shell, &settings,
                                   rect.x + rect.w * 0.9f, rect.y + 2.0f,
                                   1) == CHUM_SHELL_CMD_SETTINGS_CHANGED &&
              settings.audio.volumes[KILIX_GAME_AUDIO_BUS_MASTER] == 60,
          "clicking the right of a slider raises it");
    (void)chum_shell_pointer_click(&shell, &settings,
                                   rect.x + rect.w * 0.6f, rect.y + 2.0f, 1);
    CHECK(settings.audio.volumes[KILIX_GAME_AUDIO_BUS_MASTER] == 50,
          "clicking the middle of a slider lowers it");
    CHECK(chum_shell_pointer_wheel(&shell, &settings, 1) ==
              CHUM_SHELL_CMD_NONE &&
              shell.settings_cursor == CHUM_SETTING_MASTER + 1,
          "wheel moves the settings cursor");
    CHECK(chum_shell_pointer_click(&shell, &settings, 0.0f, 0.0f, 2) ==
              CHUM_SHELL_CMD_NONE && shell.screen == CHUM_SHELL_SETTINGS,
          "middle click leaves settings open");
    CHECK(chum_shell_pointer_click(&shell, &settings, 0.0f, 0.0f, 3) ==
              CHUM_SHELL_CMD_NONE && shell.screen == CHUM_SHELL_TITLE,
          "right click goes back");
    chum_shell_open_pause(&shell, GAME_MODE_WORLD);
    (void)chum_shell_item_rect(&shell, 0, &rect);
    shell.campaign_live = true;
    CHECK(chum_shell_pointer_click(&shell, &settings, rect.x + 2.0f,
                                   rect.y + 2.0f, 1) ==
              CHUM_SHELL_CMD_RESUME,
          "clicking RESUME resumes");
}

/* ---- attract ----------------------------------------------------------- */

static uint32_t demo_digest(const game_state *game)
{
    uint8_t payload[GAME_SAVE_BYTES];
    size_t size = game_save_encode(game, payload);
    uint32_t digest = kilixstate_crc32(&game->mode, sizeof game->mode);
    if (size > 0u) digest ^= kilixstate_crc32(payload, size);
    digest ^= kilixstate_crc32(&game->tick, sizeof game->tick);
    return digest;
}

static uint32_t run_attract_reel(uint32_t *scene_digests)
{
    chum_shell shell;
    chum_settings settings;
    uint32_t tick;
    uint32_t total = 0u;
    int last_scene = -1;
    chum_settings_init(&settings);
    chum_shell_init(&shell, &shell_demo, false);
    for (tick = 0u; tick < CHUM_SHELL_ATTRACT_IDLE_TICKS; ++tick)
        chum_shell_update(&shell, &settings, NULL);
    CHECK(shell.screen == CHUM_SHELL_ATTRACT,
          "an idle title starts the demo");
    for (tick = 0u;
         tick < CHUM_SHELL_ATTRACT_SCENE_TICKS * CHUM_SHELL_ATTRACT_SCENES;
         ++tick) {
        char detail[96] = {0};
        if (shell.screen != CHUM_SHELL_ATTRACT) break;
        if (shell.attract_scene != last_scene) {
            last_scene = shell.attract_scene;
        }
        chum_shell_update(&shell, &settings, NULL);
        if (shell.screen == CHUM_SHELL_ATTRACT &&
            !game_validate(shell.demo, detail, sizeof detail)) {
            CHECK(false, "demo scene %d invalid at %u: %s (area %d at %d,%d "
                  "mode %d)",
                  shell.attract_scene, (unsigned int)shell.attract_ticks,
                  detail, shell.demo->area_id, shell.demo->player_x,
                  shell.demo->player_y, (int)shell.demo->mode);
            break;
        }
        if (shell.screen == CHUM_SHELL_ATTRACT &&
            shell.attract_ticks + 1u == CHUM_SHELL_ATTRACT_SCENE_TICKS &&
            scene_digests) {
            scene_digests[shell.attract_scene] = demo_digest(shell.demo);
            total ^= scene_digests[shell.attract_scene] +
                     (uint32_t)shell.attract_scene;
        }
    }
    CHECK(last_scene == CHUM_SHELL_ATTRACT_SCENES - 1,
          "the reel reaches its last scene (%d)", last_scene);
    CHECK(shell.screen == CHUM_SHELL_TITLE, "the reel returns to the title");
    return total;
}

static void attract_tests(void)
{
    uint32_t first[CHUM_SHELL_ATTRACT_SCENES] = {0};
    uint32_t second[CHUM_SHELL_ATTRACT_SCENES] = {0};
    uint32_t a;
    uint32_t b;
    int scene;
    chum_shell shell;
    chum_settings settings;
    for (scene = 0; scene < CHUM_SHELL_ATTRACT_SCENES; ++scene) {
        CHECK(chum_shell_attract_prepare(&shell_demo, scene),
              "demo scene %d prepares", scene);
        CHECK(chum_shell_attract_caption(scene)[0] != '\0',
              "demo scene %d has a caption", scene);
    }
    CHECK(shell_demo.mode == GAME_MODE_CINEMATIC, "last scene is a story plate");
    CHECK(chum_shell_attract_prepare(&shell_demo, 1) &&
              shell_demo.mode == GAME_MODE_ENCOUNTER,
          "scene 1 is a fight");
    CHECK(chum_shell_attract_prepare(&shell_demo, 2) &&
              shell_demo.mode == GAME_MODE_MATRIX,
          "scene 2 is the Matrix");
    a = run_attract_reel(first);
    b = run_attract_reel(second);
    CHECK(a == b && memcmp(first, second, sizeof first) == 0,
          "the demo reel is deterministic");
    (void)printf("attract scenes=%d digests=%08x,%08x,%08x,%08x,%08x\n",
                 CHUM_SHELL_ATTRACT_SCENES, first[0], first[1], first[2],
                 first[3], first[4]);

    chum_settings_init(&settings);
    settings.attract = false;
    chum_shell_init(&shell, &shell_demo, false);
    for (scene = 0; scene < (int)CHUM_SHELL_ATTRACT_IDLE_TICKS * 2; ++scene)
        chum_shell_update(&shell, &settings, NULL);
    CHECK(shell.screen == CHUM_SHELL_TITLE,
          "the demo stays off when disabled");
    settings.attract = true;
    for (scene = 0; scene < (int)CHUM_SHELL_ATTRACT_IDLE_TICKS; ++scene)
        chum_shell_update(&shell, &settings, NULL);
    CHECK(shell.screen == CHUM_SHELL_ATTRACT, "the demo starts when enabled");
    (void)chum_shell_input_event(&shell, &settings, CHUM_SHELL_IN_OTHER);
    CHECK(shell.screen == CHUM_SHELL_TITLE && shell.idle_ticks == 0u,
          "any key leaves the demo");
}

static void wipe_tests(void)
{
    chum_shell shell;
    chum_settings settings;
    game_state game;
    chum_settings_init(&settings);
    game_init(&game);
    chum_shell_init(&shell, &shell_demo, false);
    (void)chum_shell_input_event(&shell, &settings, CHUM_SHELL_IN_CONFIRM);
    chum_shell_update(&shell, &settings, &game);
    CHECK(shell.wipe_ticks == CHUM_SHELL_WIPE_TICKS - 1u ||
              shell.wipe_ticks == CHUM_SHELL_WIPE_TICKS,
          "entering play opens with a wipe");
    while (shell.wipe_ticks > 0u)
        chum_shell_update(&shell, &settings, &game);
    chum_shell_update(&shell, &settings, &game);
    CHECK(shell.wipe_ticks == 0u, "no wipe while the mode holds");
    game.mode = GAME_MODE_ENCOUNTER;
    chum_shell_update(&shell, &settings, &game);
    CHECK(shell.wipe_ticks > 0u, "a mode change wipes");
    settings.accessibility.reduced_motion = true;
    game.mode = GAME_MODE_WORLD;
    chum_shell_update(&shell, &settings, &game);
    CHECK(shell.wipe_ticks == 0u, "reduced motion removes wipes");
    chum_shell_toast(&shell, "CAMPAIGN SAVED");
    CHECK(shell.toast_ticks == CHUM_SHELL_TOAST_TICKS, "toast shows");
}

static void controls_tests(void)
{
    int page;
    for (page = 0; page < CHUM_SHELL_CONTROLS_PAGES; ++page) {
        int row;
        CHECK(chum_shell_controls_rows(page) > 0 &&
                  chum_shell_controls_rows(page) <= 12,
              "controls page %d fits", page);
        for (row = 0; row < chum_shell_controls_rows(page); ++row) {
            const char *keys = NULL;
            const char *action = NULL;
            CHECK(chum_shell_controls_row(page, row, &keys, &action) &&
                      keys && action && strlen(keys) <= 18u &&
                      strlen(action) <= 54u,
                  "controls row %d/%d fits its columns", page, row);
        }
    }
    CHECK(chum_shell_controls_page_for_mode(GAME_MODE_ENCOUNTER) == 1 &&
              chum_shell_controls_page_for_mode(GAME_MODE_DIALOGUE) == 3,
          "help opens on the current mode's page");
}

/* Regression: pressing into a wall in any direction, alone or
   diagonally, must keep the durable player cell walkable. Before the fix
   the anchor slid into a north wall and every save was refused. */
static void wall_save_tests(void)
{
    static const int directions[8][2] = {
        {0, -1}, {0, 1}, {-1, 0}, {1, 0},
        {-1, -1}, {1, -1}, {-1, 1}, {1, 1}
    };
    int area;
    for (area = 0; area < CHUM_AREA_COUNT; area += 7) {
        int direction;
        for (direction = 0; direction < 8; ++direction) {
            game_state game;
            uint8_t payload[GAME_SAVE_BYTES];
            const chum_area *content = game_content_area(area);
            char detail[96] = {0};
            uint32_t tick;
            bool valid = true;
            game_init(&game);
            if (!content) continue;
            game.area_id = area;
            game.map_mask |= UINT32_C(1) << (unsigned int)area;
            game.player_x = content->entry_x;
            game.player_y = content->entry_y;
            game.steps = 1u;
            (void)game_set_movement_input(&game, directions[direction][0],
                                          0, directions[direction][0] != 0);
            (void)game_set_movement_input(&game, 0, directions[direction][1],
                                          directions[direction][1] != 0);
            for (tick = 0u; tick < 240u && game.mode == GAME_MODE_WORLD &&
                            game.area_id == area;
                 ++tick) {
                game_update(&game);
                if (!game_validate(&game, detail, sizeof detail)) {
                    valid = false;
                    break;
                }
            }
            CHECK(valid && game_save_encode(&game, payload) > 0u,
                  "area %d direction %d stays savable against walls: %s",
                  area, direction, detail);
        }
    }
}

/* Esc in the world opens pause instead of quitting; headless callers
   without a live shell keep the old behaviour. */
static void escape_tests(void)
{
    game_state game;
    kittykb_event event;
    game_init(&game);
    (void)memset(&event, 0, sizeof event);
    event.key = KITTYKB_KEY_ESCAPE;
    event.action = KITTYKB_ACTION_PRESS;
    handle_key(&event, &game, NULL, NULL, false);
    CHECK(game.quit, "headless ESC in the world still ends a scripted run");
}

/* ---- shell strings in the locale pipeline ------------------------------ */

/* A static shell string must reach qps-ploc through the catalog, not the
   dynamic fallback that only formatted runtime text should need. */
static void check_catalogued(const char *source, const char *where)
{
    game_l10n_diagnostics before;
    game_l10n_diagnostics after;
    const char *localized;
    bool letters = false;
    const char *cursor;
    if (!source || !*source) return;
    for (cursor = source; *cursor; ++cursor)
        if ((*cursor >= 'A' && *cursor <= 'Z') ||
            (*cursor >= 'a' && *cursor <= 'z'))
            letters = true;
    if (!letters) return;
    before = game_l10n_diagnostics_read();
    localized = game_l10n_source(source);
    after = game_l10n_diagnostics_read();
    CHECK(localized[0] == '[' && strcmp(localized, source) != 0 &&
              after.dynamic_fallbacks == before.dynamic_fallbacks,
          "%s \"%s\" is catalogued for qps-ploc", where, source);
}

static void shell_locale_tests(void)
{
    static const chum_shell_screen menus[] = {
        CHUM_SHELL_TITLE, CHUM_SHELL_PAUSE, CHUM_SHELL_SETTINGS,
        CHUM_SHELL_DOSSIER, CHUM_SHELL_CREDITS, CHUM_SHELL_CONFIRM
    };
    static const chum_shell_confirm confirms[] = {
        CHUM_CONFIRM_NEW_CAMPAIGN, CHUM_CONFIRM_QUIT_TO_TITLE,
        CHUM_CONFIRM_QUIT, CHUM_CONFIRM_LOAD
    };
    game_locale previous = game_l10n_locale();
    chum_shell shell;
    size_t index;
    int item;
    game_l10n_set_locale(GAME_LOCALE_QPS_PLOC);
    game_l10n_diagnostics_reset();
    for (index = 0u; index < sizeof menus / sizeof menus[0]; ++index) {
        chum_shell_init(&shell, &shell_demo, true);
        shell.campaign_live = true;
        shell.screen = menus[index];
        shell.confirm = CHUM_CONFIRM_QUIT;
        for (item = 0; item < chum_shell_menu_count(&shell); ++item)
            check_catalogued(chum_shell_menu_label(&shell, item), "menu");
    }
    for (index = 0u; index < sizeof confirms / sizeof confirms[0];
         ++index) {
        chum_shell_init(&shell, &shell_demo, true);
        shell.screen = CHUM_SHELL_CONFIRM;
        shell.confirm = confirms[index];
        check_catalogued(chum_shell_confirm_text(&shell), "confirm");
    }
    for (item = 0; item < CHUM_SETTING_COUNT; ++item) {
        check_catalogued(chum_setting_label((chum_setting_id)item),
                         "setting");
        check_catalogued(chum_setting_help((chum_setting_id)item),
                         "setting help");
    }
    for (item = 0; item < GAME_DIFFICULTY_COUNT; ++item)
        check_catalogued(chum_difficulty_summary((game_difficulty)item),
                         "difficulty");
    for (item = 0; item < CHUM_SHELL_CONTROLS_PAGES; ++item) {
        int row;
        check_catalogued(chum_shell_controls_title(item), "controls page");
        for (row = 0; row < chum_shell_controls_rows(item); ++row) {
            const char *keys = NULL;
            const char *action = NULL;
            if (!chum_shell_controls_row(item, row, &keys, &action))
                continue;
            check_catalogued(keys, "controls keys");
            check_catalogued(action, "controls action");
        }
    }
    for (item = 0; item < CHUM_SHELL_ATTRACT_SCENES; ++item)
        check_catalogued(chum_shell_attract_caption(item), "attract");
    for (item = 0; item < CHUM_ENDING_COUNT; ++item)
        check_catalogued(chum_ending_name(item), "ending");
    CHECK(game_l10n_diagnostics_read().unsupported_glyphs == 0u,
          "shell pseudolocale stays inside the font repertoire");
    game_l10n_set_locale(previous);
}

/* Feed raw SGR reports through the same parser used in the terminal.
   Buttons in the report are numbered differently from decoded buttons. */
static void terminal_pointer_tests(void)
{
    static const char reports[] =
        "\x1b[<0;161;176M"  /* response 2 */
        "\x1b[<0;161;176m"  /* release */
        "\x1b[<0;161;100M"  /* portrait */
        "\x1b[<1;161;176M"  /* middle */
        "\x1b[<2;161;176M"  /* right */
        "\x1b[<64;161;176M" /* wheel up */
        "\x1b[<65;161;176M";/* wheel down */
    static const uint32_t keys[] = {
        '2', 0u, 0u, 0u, KITTYKB_KEY_ESCAPE, KITTYKB_KEY_UP, KITTYKB_KEY_DOWN
    };
    kittyin_input input;
    kittyin_event event;
    size_t i = 0u;
    kittyin_input_init(&input);
    kittyin_input_feed(&input, reports, sizeof reports - 1u);
    while (kittyin_input_next(&input, &event)) {
        const kittyin_mouse_event *mouse = &event.data.mouse;
        CHECK(event.kind == KITTYIN_EVENT_MOUSE, "mouse event %zu", i);
        if (event.kind != KITTYIN_EVENT_MOUSE || i >= sizeof keys / sizeof keys[0]) {
            CHECK(false, "unexpected event at %zu", i);
            return;
        }
        CHECK(game_pointer_key(GAME_MODE_DIALOGUE, mouse,
                               (float)mouse->x, (float)mouse->y) == keys[i],
              "terminal response routing for report %zu", i);
        if (i == 0u) {
            CHECK(game_pointer_key(GAME_MODE_SERVICES, mouse, 160.0f, 175.0f)
                      == KITTYKB_KEY_ENTER, "left click confirms a service");
            CHECK(game_pointer_key(GAME_MODE_WORLD, mouse, 160.0f, 175.0f)
                      == 0u, "left click in the field is inert");
        }
        ++i;
    }
    CHECK(i == sizeof keys / sizeof keys[0], "all reports decoded");
}

/* ---- conversation response rows under the pointer ---------------------- */

/* A click must land on the response row drawn under it, at every window
   size, including fractional fits. Rows are found from the pixels: the
   selected row carries an accent bar the other rows do not. */
static void dialogue_click_tests(void)
{
    static const struct {
        int width;
        int height;
    } sizes[] = {{640, 480}, {700, 440}, {960, 540}, {1280, 800}};
    ki_td_soft_renderer renderer = {0};
    const chum_dialogue *dialogue = NULL;
    game_state game;
    int dialogue_id;
    int visible_choice[CHUM_SHELL_DIALOGUE_ROWS];
    int visible = 0;
    size_t size_index;
    for (dialogue_id = 0; dialogue_id < CHUM_DIALOGUE_COUNT; ++dialogue_id) {
        size_t index;
        int count = 0;
        game_init(&game);
        if (!conversation_open(&game, dialogue_id,
                               GAME_TEXT_SPEED_INSTANT, true))
            continue;
        dialogue = game_content_dialogue(dialogue_id);
        for (index = 0u; dialogue && index < dialogue->choice_count &&
                         count < CHUM_SHELL_DIALOGUE_ROWS; ++index)
            if (game_dialogue_choice_visible(&game,
                                             &dialogue->choices[index]))
                visible_choice[count++] = (int)index;
        if (count >= 3) {
            visible = count;
            break;
        }
    }
    CHECK(visible >= 3, "a conversation with three visible responses");
    if (visible < 3) return;
    CHECK(chum_shell_dialogue_row_at(160.0f, 150.0f) < 0 &&
              chum_shell_dialogue_row_at(5.0f, 162.0f) < 0 &&
              chum_shell_dialogue_row_at(312.0f, 162.0f) < 0 &&
              chum_shell_dialogue_row_at(160.0f, 156.0f + 13.0f * 4.0f) < 0,
          "points outside the response rows choose nothing");
    for (size_index = 0u; size_index < sizeof sizes / sizeof sizes[0];
         ++size_index) {
        ki_td_view view;
        int row;
        if (!ki_td_soft_renderer_init(&renderer, sizes[size_index].width,
                                      sizes[size_index].height)) {
            CHECK(false, "renderer %dx%d", sizes[size_index].width,
                  sizes[size_index].height);
            continue;
        }
        CHECK(chum_shell_view(&renderer, &view), "dialogue view");
        for (row = 0; row < visible; ++row) {
            float row_y = 156.0f + 13.0f * (float)row;
            int screen_x = ki_td_screen_x(&view, 11.5f);
            int screen_y = ki_td_screen_y(&view, row_y + 6.0f);
            int click_x = ki_td_screen_x(&view, 160.0f);
            float logical_x = 0.0f;
            float logical_y = 0.0f;
            uint32_t selected_pixel;
            uint32_t other_pixel;
            sr_canvas *canvas;
            int edge;
            /* The live pointer path: a screen pixel at the top, middle and
               bottom of the drawn row, back to logical. */
            for (edge = 0; edge < 3; ++edge) {
                float edge_y = row_y + 0.5f + 5.5f * (float)edge;
                int edge_screen = ki_td_screen_y(&view, edge_y);
                CHECK(ki_td_screen_to_logical(&view, (float)click_x,
                                              (float)edge_screen,
                                              &logical_x, &logical_y) &&
                          chum_shell_dialogue_row_at(logical_x,
                                                     logical_y) == row,
                      "%dx%d click on row %d edge %d maps to row %d",
                      sizes[size_index].width, sizes[size_index].height,
                      row, edge,
                      chum_shell_dialogue_row_at(logical_x, logical_y));
            }
            game.dialogue_cursor = visible_choice[row];
            CHECK(game_render(&renderer, &game), "dialogue render");
            canvas = ki_td_soft_canvas(&renderer);
            selected_pixel = canvas->px[screen_x + screen_y * canvas->w];
            game.dialogue_cursor = visible_choice[(row + 1) % visible];
            CHECK(game_render(&renderer, &game), "dialogue render");
            other_pixel = canvas->px[screen_x + screen_y * canvas->w];
            CHECK(selected_pixel != other_pixel,
                  "%dx%d row %d is drawn under its click point",
                  sizes[size_index].width, sizes[size_index].height, row);
        }
        ki_td_soft_renderer_destroy(&renderer);
    }
    /* A click on row n is the number key n+1: both choose visible n. */
    {
        game_state by_click = game;
        game_state by_key = game;
        int row = chum_shell_dialogue_row_at(160.0f, 156.0f + 13.0f + 6.0f);
        by_click.dialogue_cursor = 0;
        by_key.dialogue_cursor = 0;
        CHECK(row == 1, "second row hit");
        (void)game_dialogue_choose_visible(&by_click, row);
        (void)game_dialogue_choose_visible(&by_key, 1);
        CHECK(by_click.mode == by_key.mode &&
                  by_click.dialogue_cursor == by_key.dialogue_cursor &&
                  strcmp(by_click.message, by_key.message) == 0,
              "a row click chooses the same route as its number key");
    }
}

int shell_test(void)
{
    char directory[] = "/tmp/chumrunner-shell-XXXXXX";
    shell_checks = 0;
    shell_failures = 0;
    if (!mkdtemp(directory)) {
        (void)fprintf(stderr, "FAIL shell temporary directory\n");
        return EXIT_FAILURE;
    }
    settings_tests();
    settings_store_tests(directory);
    difficulty_tests();
    records_tests(directory);
    shell_navigation_tests();
    shell_pointer_tests();
    terminal_pointer_tests();
    controls_tests();
    attract_tests();
    wipe_tests();
    escape_tests();
    wall_save_tests();
    shell_locale_tests();
    dialogue_click_tests();
    {
        char app[sizeof directory + 16];
        (void)snprintf(app, sizeof app, "%s/%s", directory, GAME_PROFILE.id);
        (void)rmdir(app);
        (void)rmdir(directory);
    }
    if (shell_failures > 0) {
        (void)fprintf(stderr, "FAIL shell checks=%d failures=%d\n",
                      shell_checks, shell_failures);
        return EXIT_FAILURE;
    }
    (void)printf("PASS shell checks=%d settings=%d controls-pages=%d "
                 "attract-scenes=%d endings=%d\n",
                 shell_checks, CHUM_SETTING_COUNT,
                 CHUM_SHELL_CONTROLS_PAGES, CHUM_SHELL_ATTRACT_SCENES,
                 CHUM_ENDING_COUNT);
    return EXIT_SUCCESS;
}

/* ---- render evidence --------------------------------------------------- */

static bool write_frame(ki_td_soft_renderer *renderer, const char *directory,
                        const char *name, uint32_t *crc)
{
    char path[1024];
    int written = snprintf(path, sizeof path, "%s/%s.ppm", directory, name);
    uint8_t *rgba = ki_td_soft_pack_rgba(renderer);
    if (written < 0 || (size_t)written >= sizeof path || !rgba) return false;
    *crc = kilixstate_crc32(rgba, renderer->rgba_size);
    return sr_write_ppm(ki_td_soft_canvas(renderer), path);
}

static bool render_shell_frame(ki_td_soft_renderer *renderer,
                               const chum_shell *shell,
                               const chum_settings *settings,
                               const chum_records *records,
                               const game_state *game)
{
    bool draws_game = shell->screen == CHUM_SHELL_NONE ||
                      shell->screen == CHUM_SHELL_PAUSE ||
                      (shell->campaign_live &&
                       shell->screen != CHUM_SHELL_TITLE &&
                       shell->screen != CHUM_SHELL_ATTRACT &&
                       shell->screen != CHUM_SHELL_CREDITS);
    if (draws_game && !game_render(renderer, game)) return false;
    return chum_shell_render(renderer, shell, settings, records, game);
}

/* Set up shell render-evidence screen `screen` (0-10); returns its label. */
static const char *prepare_shell_screen(int screen, chum_shell *shell,
                                        chum_settings *settings)
{
    const char *label = "";
    chum_shell_init(shell, &shell_demo, true);
    shell->ticks = 90u;
    shell->screen_ticks = 90u;
    switch (screen) {
    case 0: label = "title"; break;
    case 1:
        label = "pause";
        shell->campaign_live = true;
        chum_shell_open_pause(shell, GAME_MODE_WORLD);
        shell->pause_cursor = 3;
        break;
    case 2:
        label = "settings";
        shell->screen = CHUM_SHELL_SETTINGS;
        shell->settings_cursor = 1;
        break;
    case 3:
        label = "settings-scrolled";
        shell->campaign_live = true;
        shell->screen = CHUM_SHELL_SETTINGS;
        shell->settings_cursor = CHUM_SETTING_TRANSPORT;
        shell->settings_scroll =
            CHUM_SETTING_TRANSPORT - CHUM_SHELL_SETTINGS_VISIBLE + 2;
        break;
    case 4:
        label = "controls";
        shell->screen = CHUM_SHELL_CONTROLS;
        shell->controls_page = 1;
        break;
    case 5:
        label = "dossier";
        shell->screen = CHUM_SHELL_DOSSIER;
        break;
    case 6:
        label = "credits";
        shell->screen = CHUM_SHELL_CREDITS;
        break;
    case 7:
        label = "confirm";
        shell->campaign_live = true;
        shell->back_screen = CHUM_SHELL_PAUSE;
        shell->screen = CHUM_SHELL_CONFIRM;
        shell->confirm = CHUM_CONFIRM_QUIT_TO_TITLE;
        shell->confirm_cursor = 1;
        break;
    case 8: {
        uint32_t tick;
        label = "attract-fight";
        shell->screen = CHUM_SHELL_ATTRACT;
        (void)chum_shell_attract_prepare(&shell_demo, 1);
        shell->attract_scene = 1;
        for (tick = 0u; tick < 120u; ++tick) {
            chum_shell_attract_step(&shell_demo, 1, tick);
            game_update(&shell_demo);
        }
        shell->attract_ticks = 120u;
        break;
    }
    case 9:
        label = "wipe";
        shell->campaign_live = true;
        shell->screen = CHUM_SHELL_NONE;
        shell->wipe_ticks = CHUM_SHELL_WIPE_TICKS / 2u;
        chum_shell_toast(shell, "CAMPAIGN SAVED");
        shell->toast_ticks = CHUM_SHELL_TOAST_TICKS - 20u;
        break;
    case 10:
        label = "title-reduced";
        settings->accessibility.reduced_motion = true;
        break;
    default: break;
    }
    return label;
}

int shell_render_test(const char *directory)
{
    static const struct {
        int width;
        int height;
        const char *suffix;
    } sizes[] = {
        {640, 480, "640"}, {960, 720, "960"}, {1920, 1080, "1080p"}
    };
    ki_td_soft_renderer renderer = {0};
    chum_shell shell;
    chum_settings settings;
    chum_records records;
    game_state game;
    uint32_t crcs[64];
    int frames = 0;
    size_t size_index;
    bool art = chum_shell_graphics_init();
    if (!directory) return EXIT_FAILURE;
    chum_settings_init(&settings);
    chum_records_init(&records);
    records.campaigns_started = 3u;
    records.campaigns_finished = 1u;
    records.contracts_settled = 17u;
    records.best_contract_stage = 12u;
    records.encounters_won = 41u;
    records.matrix_runs = 9u;
    records.peak_credits = 4820u;
    records.fastest_finale_hours = 163u;
    records.play_seconds = 6u * 3600u + 41u * 60u;
    records.endings_mask = 0x5u;
    game_init(&game);
    game.area_id = 1;
    game.mission_stage = 4;
    game.credits = 1240;
    game.campaign_hour = 37;
    game.difficulty = GAME_DIFFICULTY_HARDBOILED;
    for (size_index = 0u; size_index < sizeof sizes / sizeof sizes[0];
         ++size_index) {
        char name[96];
        int screen;
        if (!ki_td_soft_renderer_init(&renderer, sizes[size_index].width,
                                      sizes[size_index].height))
            return EXIT_FAILURE;
        for (screen = 0; screen < 11; ++screen) {
            const char *label =
                prepare_shell_screen(screen, &shell, &settings);
            if (!render_shell_frame(&renderer, &shell, &settings, &records,
                                    &game)) {
                ki_td_soft_renderer_destroy(&renderer);
                return EXIT_FAILURE;
            }
            settings.accessibility.reduced_motion = false;
            (void)snprintf(name, sizeof name, "shell-%s-%s", label,
                           sizes[size_index].suffix);
            if (frames >= (int)(sizeof crcs / sizeof crcs[0]) ||
                !write_frame(&renderer, directory, name, &crcs[frames])) {
                ki_td_soft_renderer_destroy(&renderer);
                return EXIT_FAILURE;
            }
            ++frames;
        }
        ki_td_soft_renderer_destroy(&renderer);
    }
    {
        int index;
        int distinct = 0;
        for (index = 0; index < 11; ++index) {
            int other;
            bool unique = true;
            for (other = 0; other < index; ++other)
                if (crcs[other] == crcs[index]) unique = false;
            if (unique) ++distinct;
        }
        if (distinct < 10) {
            (void)fprintf(stderr, "FAIL shell-render distinct=%d\n",
                          distinct);
            return EXIT_FAILURE;
        }
        (void)printf("PASS shell-render frames=%d sizes=%zu distinct=%d "
                     "title-art=%s\n",
                     frames, sizeof sizes / sizeof sizes[0], distinct,
                     art ? "loaded" : "fallback");
    }
    {
        /* The title, pause, settings and confirmation screens again in the
           qps-ploc pseudolocale: every shell string must change, stay in
           the font repertoire, and come from the catalog. */
        static const int screens[] = {0, 1, 2, 7};
        game_locale previous = game_l10n_locale();
        game_l10n_diagnostics report;
        int localized = 0;
        bool valid = true;
        game_l10n_set_locale(GAME_LOCALE_QPS_PLOC);
        game_l10n_diagnostics_reset();
        for (size_index = 0u; size_index < 2u; ++size_index) {
            size_t index;
            if (!ki_td_soft_renderer_init(&renderer,
                                          sizes[size_index].width,
                                          sizes[size_index].height)) {
                valid = false;
                break;
            }
            for (index = 0u; index < sizeof screens / sizeof screens[0];
                 ++index) {
                char name[96];
                uint32_t crc = 0u;
                const char *label =
                    prepare_shell_screen(screens[index], &shell, &settings);
                if (!render_shell_frame(&renderer, &shell, &settings,
                                        &records, &game)) {
                    valid = false;
                    break;
                }
                (void)snprintf(name, sizeof name, "shell-%s-qps-ploc-%s",
                               label, sizes[size_index].suffix);
                if (!write_frame(&renderer, directory, name, &crc)) {
                    valid = false;
                    break;
                }
                if (crc != crcs[size_index * 11u + (size_t)screens[index]])
                    ++localized;
            }
            ki_td_soft_renderer_destroy(&renderer);
            if (!valid) break;
        }
        report = game_l10n_diagnostics_read();
        game_l10n_set_locale(previous);
        if (!valid || localized != 8 || report.unsupported_glyphs != 0u ||
            report.missing_ids != 0u) {
            (void)fprintf(stderr,
                          "FAIL shell-locale qps-ploc valid=%d changed=%d "
                          "unsupported=%zu missing=%zu\n",
                          valid ? 1 : 0, localized,
                          report.unsupported_glyphs, report.missing_ids);
            return EXIT_FAILURE;
        }
        (void)printf("PASS shell-locale qps-ploc screens=4 sizes=2 "
                     "changed=%d unsupported=0 dynamic=%zu\n",
                     localized, report.dynamic_fallbacks);
    }
    chum_shell_graphics_shutdown();
    return EXIT_SUCCESS;
}
