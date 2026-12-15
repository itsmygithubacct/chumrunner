/*
 * Entry point, interactive session, and keyboard/controller input routing.
 */

#include "main_internal.h"
#include "records.h"
#include "settings.h"
#include "shell.h"

/* A terminal that is still opening its tab can answer the graphics probe
 * late: give it longer, then probe once more, so a late reply still counts
 * instead of ending the game before it starts. */
static int start_terminal(kittyts_session *session, int input_fd,
                          int output_fd, const kittyts_options *options)
{
    kittyts_options patient = *options;
    if (patient.framebuffer.probe_timeout_ms < 3000)
        patient.framebuffer.probe_timeout_ms = 3000;
    if (kittyts_start(session, input_fd, output_fd, &patient) == 0) return 0;
    if (errno != ENOTSUP) return -1;
    return kittyts_start(session, input_fd, output_fd, &patient);
}

static kittyts_session terminal_session;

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

bool init_state_store(kilixstate_store *store, const char *base)
{
    kilixstate_options options;
    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "campaign.save";
    options.max_payload = GAME_SAVE_BYTES;
    options.base_directory = base;
    return kilixstate_store_init(store, &options) == KILIXSTATE_OK;
}

static void set_status(game_state *game, const char *prefix,
                       kilixstate_result result)
{
    (void)snprintf(game->message, sizeof game->message, "%s: %s",
                   prefix, kilixstate_result_name(result));
}

void handle_key(const kittykb_event *event, game_state *game,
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
    if (event_letter(event, 'q') &&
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

/* The live session's shell. Headless tests leave it NULL, so their input
   reaches the campaign exactly as before. */
static chum_shell *interactive_shell;
static chum_settings *interactive_settings;
static chum_shell_command pending_shell_commands[8];
static size_t pending_shell_command_count;

static void queue_shell_command(chum_shell_command command)
{
    if (command == CHUM_SHELL_CMD_NONE ||
        pending_shell_command_count >=
            sizeof pending_shell_commands /
                sizeof pending_shell_commands[0])
        return;
    pending_shell_commands[pending_shell_command_count++] = command;
}

static bool shell_route_action(
    const kittyin_action_event *action, game_state *game)
{
    chum_shell_input input;
    int dx;
    int dy;
    if (!interactive_shell || !action || !game) return false;
    if (!chum_shell_active(interactive_shell)) {
        if (action->action != GAME_INPUT_CANCEL ||
            action->phase != KITTYIN_ACTION_PRESS)
            return false;
        if (chum_shell_pause_on_back(
                interactive_shell, game->mode,
                action->device == KITTYIN_DEVICE_KEYBOARD)) {
            game->movement_held = 0;
            return true;
        }
        if (game->mode == GAME_MODE_NEW_GAME &&
            game->onboarding_page == 0) {
            chum_shell_open_title(interactive_shell);
            return true;
        }
        return false;
    }
    if (action->phase == KITTYIN_ACTION_RELEASE) {
        if (movement_action_vector(action->action, &dx, &dy))
            (void)game_set_movement_input(game, dx, dy, false);
        return true;
    }
    switch (action->action) {
    case GAME_INPUT_UP: input = CHUM_SHELL_IN_UP; break;
    case GAME_INPUT_DOWN: input = CHUM_SHELL_IN_DOWN; break;
    case GAME_INPUT_LEFT: input = CHUM_SHELL_IN_LEFT; break;
    case GAME_INPUT_RIGHT: input = CHUM_SHELL_IN_RIGHT; break;
    case GAME_INPUT_CONFIRM:
    case GAME_INPUT_COMMAND_EXECUTE: input = CHUM_SHELL_IN_CONFIRM; break;
    case GAME_INPUT_CANCEL: input = CHUM_SHELL_IN_BACK; break;
    case GAME_INPUT_QUIT:
        game->quit = true;
        return true;
    default:
        if (action->phase == KITTYIN_ACTION_REPEAT) return true;
        input = CHUM_SHELL_IN_OTHER;
        break;
    }
    queue_shell_command(chum_shell_input_event(
        interactive_shell, interactive_settings, input));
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

    if (shell_route_action(action, game)) return;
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

void handle_input_actions(
    game_input *input, const kittyin_action_event *actions,
    size_t count, game_state *game, game_audio *audio,
    kilixstate_store *store, bool store_ready)
{
    size_t index;

    for (index = 0u; index < count; ++index)
        handle_input_action(
            input, actions + index, game, audio, store, store_ready);
}

static void runtime_log_note(
    chum_runtime_log *log, chum_runtime_event event,
    chum_runtime_result result, uint32_t code)
{
    if (log && log->initialized)
        (void)chum_runtime_log_write(log, event, result, code);
}

/* ---- live session ------------------------------------------------------ */

typedef struct live_session {
    kittyts_options terminal_options;
    ki_td_soft_renderer renderer;
    game_audio audio;
    game_input input;
    game_state game;
    game_state demo;
    chum_shell shell;
    chum_settings settings;
    chum_records records;
    chum_records_watch watch;
    kilixstate_store store;
    kilixstate_store settings_store;
    kilixstate_store records_store;
    bool store_ready;
    bool settings_ready;
    bool records_ready;
    bool records_dirty;
    bool settings_dirty;
    bool campaign_touched;
    bool accessibility_locked;
    bool audio_locked;
    uint32_t records_save_countdown;
} live_session;

static void configure_terminal_options(live_session *session)
{
    int cap = chum_settings_scale_cap(&session->settings);
    kittyts_options_init(&session->terminal_options);
    /* The logical frame is 320x240, drawn at the largest integer scale
       that fits, up to 6x or the cap chosen in settings; 1024x768 is the
       comfortable target (3x with a small border). The canvas follows
       the window down to 1x: the framebuffer never shrinks below its
       minimum, so a 2x floor made any window shorter than 480 pixels
       scroll the frame off its top. Below 2x the fit uses a smooth
       fractional scale instead. */
    session->terminal_options.framebuffer.min_width = GAME_LOGICAL_WIDTH;
    session->terminal_options.framebuffer.min_height = GAME_LOGICAL_HEIGHT;
    session->terminal_options.framebuffer.max_width =
        GAME_LOGICAL_WIDTH * cap;
    session->terminal_options.framebuffer.max_height =
        GAME_LOGICAL_HEIGHT * cap;
    switch (session->settings.transport) {
    case CHUM_FRAME_TRANSPORT_SHARED:
        session->terminal_options.framebuffer.transport =
            KITTYFB_TRANSPORT_SHM;
        break;
    case CHUM_FRAME_TRANSPORT_INLINE:
        session->terminal_options.framebuffer.transport =
            KITTYFB_TRANSPORT_INLINE;
        break;
    case CHUM_FRAME_TRANSPORT_AUTO:
    case CHUM_FRAME_TRANSPORT_COUNT:
    default:
        session->terminal_options.framebuffer.transport =
            KITTYFB_TRANSPORT_AUTO;
        break;
    }
    session->terminal_options.mouse_tracking =
        session->settings.mouse ? KITTYIN_MOUSE_TRACKING_MOTION :
                                  KITTYIN_MOUSE_TRACKING_OFF;
    session->terminal_options.pixel_mouse = true;
}

static void apply_settings_to_game(live_session *session, game_state *game)
{
    game_accessibility_apply(game, &session->settings.accessibility);
    game->difficulty = session->settings.difficulty;
}

static void apply_settings_live(live_session *session)
{
    apply_settings_to_game(session, &session->game);
    game_audio_apply_settings(&session->audio, &session->settings.audio);
}

static void save_settings(live_session *session)
{
    if (session->settings_ready)
        (void)chum_settings_save(&session->settings_store,
                                 &session->settings);
    session->settings_dirty = false;
}

static void save_records(live_session *session)
{
    if (session->records_ready && session->records_dirty)
        (void)chum_records_save(&session->records_store, &session->records);
    session->records_dirty = false;
    session->records_save_countdown = 0u;
}

static void play_shell_feedback(live_session *session)
{
    switch (chum_shell_take_feedback(&session->shell)) {
    case CHUM_SHELL_FEEDBACK_MOVE:
        game_audio_play(&session->audio, GAME_AUDIO_DIALOGUE);
        break;
    case CHUM_SHELL_FEEDBACK_CONFIRM:
        game_audio_play(&session->audio, GAME_AUDIO_CONFIRM);
        break;
    case CHUM_SHELL_FEEDBACK_BACK:
        game_audio_play(&session->audio, GAME_AUDIO_ALARM_CLEAR);
        break;
    case CHUM_SHELL_FEEDBACK_DENIED:
        game_audio_play(&session->audio, GAME_AUDIO_TRACE);
        break;
    case CHUM_SHELL_FEEDBACK_NONE:
    default:
        break;
    }
}

static bool save_campaign(live_session *session, bool toast)
{
    kilixstate_result saved = session->store_ready ?
        game_save_store(&session->store, &session->game) :
        KILIXSTATE_NOT_INITIALIZED;
    if (saved == KILIXSTATE_OK) {
        session->shell.has_save = true;
        if (toast) chum_shell_toast(&session->shell, "CAMPAIGN SAVED");
        return true;
    }
    if (toast) {
        char line[64];
        (void)snprintf(line, sizeof line, "SAVE FAILED: %s",
                       kilixstate_result_name(saved));
        chum_shell_toast(&session->shell, line);
    }
    return false;
}

static bool load_campaign(live_session *session)
{
    kilixstate_result loaded = session->store_ready ?
        game_load_store(&session->store, &session->game) :
        KILIXSTATE_NOT_INITIALIZED;
    if (loaded != KILIXSTATE_OK) {
        char line[64];
        (void)snprintf(line, sizeof line, "LOAD FAILED: %s",
                       kilixstate_result_name(loaded));
        chum_shell_toast(&session->shell, line);
        return false;
    }
    apply_settings_to_game(session, &session->game);
    chum_records_watch_reset(&session->watch, &session->game);
    return true;
}

static bool restart_terminal(live_session *session)
{
    kittyts_stop(&terminal_session);
    configure_terminal_options(session);
    if (start_terminal(&terminal_session, STDIN_FILENO, STDOUT_FILENO,
                       &session->terminal_options) != 0)
        return false;
    return ki_td_soft_renderer_resize(
        &session->renderer, kittyts_width(&terminal_session),
        kittyts_height(&terminal_session));
}

/* Returns false when the session must end. */
static bool run_shell_command(live_session *session,
                              chum_shell_command command)
{
    switch (command) {
    case CHUM_SHELL_CMD_CONTINUE:
        if (!load_campaign(session)) {
            chum_shell_open_title(&session->shell);
            return true;
        }
        session->campaign_touched = true;
        break;
    case CHUM_SHELL_CMD_NEW_CAMPAIGN:
        game_begin_new_game(&session->game);
        apply_settings_to_game(session, &session->game);
        chum_records_note_campaign_started(&session->records);
        chum_records_watch_reset(&session->watch, &session->game);
        session->records_dirty = true;
        save_records(session);
        session->campaign_touched = true;
        break;
    case CHUM_SHELL_CMD_RESUME:
        break;
    case CHUM_SHELL_CMD_SAVE:
        (void)save_campaign(session, true);
        break;
    case CHUM_SHELL_CMD_LOAD:
        if (load_campaign(session))
            chum_shell_toast(&session->shell, "LAST SAVE LOADED");
        break;
    case CHUM_SHELL_CMD_QUIT_TO_TITLE:
        if (session->campaign_touched) (void)save_campaign(session, false);
        save_records(session);
        session->game.movement_held = 0;
        break;
    case CHUM_SHELL_CMD_QUIT:
        session->game.quit = true;
        return false;
    case CHUM_SHELL_CMD_SETTINGS_CHANGED:
        apply_settings_live(session);
        save_settings(session);
        break;
    case CHUM_SHELL_CMD_FRAME_CHANGED:
        save_settings(session);
        if (!restart_terminal(session)) return false;
        break;
    case CHUM_SHELL_CMD_NONE:
    default:
        break;
    }
    return true;
}

static bool drain_shell_commands(live_session *session)
{
    size_t index;
    bool keep = true;
    for (index = 0u; index < pending_shell_command_count; ++index)
        if (!run_shell_command(session, pending_shell_commands[index]))
            keep = false;
    pending_shell_command_count = 0u;
    play_shell_feedback(session);
    return keep;
}

static bool pointer_logical(const live_session *session,
                            const kittyin_mouse_event *mouse,
                            float *x, float *y)
{
    ki_td_view view;
    float px = (float)mouse->x;
    float py = (float)mouse->y;
    if (!chum_shell_view(&session->renderer, &view)) return false;
    if (mouse->pixel_coordinates) {
        px -= (float)kittyts_origin_x(&terminal_session);
        py -= (float)kittyts_origin_y(&terminal_session);
    } else {
        /* kitty-input already converted the reports to zero-based cells. */
        px = ((float)mouse->x + 0.5f) *
                 (float)kittyts_cell_width(&terminal_session) -
             (float)kittyts_origin_x(&terminal_session);
        py = ((float)mouse->y + 0.5f) *
                 (float)kittyts_cell_height(&terminal_session) -
             (float)kittyts_origin_y(&terminal_session);
    }
    return ki_td_screen_to_logical(&view, px, py, x, y);
}

static void synthesize_key(live_session *session, uint32_t key)
{
    kittykb_event event;
    (void)memset(&event, 0, sizeof event);
    event.key = key;
    event.action = KITTYKB_ACTION_PRESS;
    if (key == KITTYKB_KEY_ESCAPE) {
        kittyin_action_event action = {
            GAME_INPUT_CANCEL, KITTYIN_ACTION_PRESS,
            KITTYIN_DEVICE_KEYBOARD, 0u
        };
        if (shell_route_action(&action, &session->game)) return;
    }
    handle_key(&event, &session->game, &session->audio, &session->store,
               session->store_ready);
}

static bool list_mode(game_mode mode)
{
    return mode == GAME_MODE_DIALOGUE || mode == GAME_MODE_JOURNAL ||
           mode == GAME_MODE_CHARACTER || mode == GAME_MODE_INVENTORY ||
           mode == GAME_MODE_VENDOR || mode == GAME_MODE_SERVICES ||
           mode == GAME_MODE_TERMINAL || mode == GAME_MODE_NEW_GAME;
}

/* Use the normalized kitty-input button numbers. In a conversation a
   click outside the rows must not accept the highlighted response. */
uint32_t game_pointer_key(game_mode mode, const kittyin_mouse_event *mouse,
                          float x, float y)
{
    if (x < 0.0f || y < 0.0f || x >= (float)GAME_LOGICAL_WIDTH ||
        y >= (float)GAME_LOGICAL_HEIGHT)
        return 0u;
    if (mouse->action == KITTYIN_MOUSE_WHEEL && mouse->wheel_y != 0 &&
        list_mode(mode))
        return mouse->wheel_y < 0 ? KITTYKB_KEY_UP : KITTYKB_KEY_DOWN;
    if (mouse->action != KITTYIN_MOUSE_PRESS) return 0u;
    if (mouse->button == 3u) return KITTYKB_KEY_ESCAPE;
    if (mouse->button != 1u) return 0u;
    if (mode == GAME_MODE_DIALOGUE) {
        int row = chum_shell_dialogue_row_at(x, y);
        return row < 0 ? 0u : (uint32_t)('1' + row);
    }
    return mode == GAME_MODE_WORLD ? 0u : KITTYKB_KEY_ENTER;
}

static void handle_mouse(live_session *session,
                         const kittyin_mouse_event *mouse)
{
    float x;
    float y;
    if (!session->settings.mouse ||
        !pointer_logical(session, mouse, &x, &y))
        return;
    if (chum_shell_active(&session->shell)) {
        if (mouse->action == KITTYIN_MOUSE_MOVE)
            (void)chum_shell_pointer_move(&session->shell, x, y);
        else if (mouse->action == KITTYIN_MOUSE_PRESS)
            queue_shell_command(chum_shell_pointer_click(
                &session->shell, &session->settings, x, y, mouse->button));
        else if (mouse->action == KITTYIN_MOUSE_WHEEL &&
                 mouse->wheel_y != 0)
            queue_shell_command(chum_shell_pointer_wheel(
                &session->shell, &session->settings,
                mouse->wheel_y < 0 ? -1 : 1));
        return;
    }
    uint32_t key = game_pointer_key(session->game.mode, mouse, x, y);
    if (key != 0u) synthesize_key(session, key);
}

/* On the onboarding drill page, Enter runs the route the build is ready
   for (its strongest score) instead of doing nothing; 1/2/3 still pick a
   route explicitly. Interactive only, so replays and goldens keep the
   original key semantics. */
static bool onboarding_confirm(live_session *session,
                               const kittykb_event *event)
{
    chum_derived_stats derived;
    uint32_t key = '1';
    if (chum_shell_active(&session->shell) ||
        session->game.mode != GAME_MODE_NEW_GAME ||
        session->game.onboarding_page != 2 ||
        event->action != KITTYKB_ACTION_PRESS ||
        (event->key != KITTYKB_KEY_ENTER && event->key != ' ') ||
        !game_derive_stats(&session->game.crew[0], &derived))
        return false;
    if (derived.matrix_score > derived.firearm_score &&
        derived.matrix_score >= derived.magic_score)
        key = '2';
    else if (derived.magic_score > derived.firearm_score &&
             derived.magic_score > derived.matrix_score)
        key = '3';
    synthesize_key(session, key);
    return true;
}

static bool help_key(const kittykb_event *event)
{
    if (event->action == KITTYKB_ACTION_RELEASE) return false;
    return event->key == KITTYKB_KEY_F1 ||
           kittykb_event_matches_key(event, (uint32_t)'?');
}

static bool shell_draws_game(const chum_shell *shell)
{
    switch (shell->screen) {
    case CHUM_SHELL_NONE:
    case CHUM_SHELL_PAUSE:
        return true;
    case CHUM_SHELL_SETTINGS:
    case CHUM_SHELL_CONTROLS:
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CONFIRM:
        return shell->campaign_live;
    case CHUM_SHELL_TITLE:
    case CHUM_SHELL_ATTRACT:
    case CHUM_SHELL_CREDITS:
    case CHUM_SHELL_SCREEN_COUNT:
    default:
        return false;
    }
}

static void sync_menu_audio(live_session *session)
{
    static game_state menu_probe;
    if (session->shell.campaign_live ||
        session->shell.screen == CHUM_SHELL_ATTRACT) {
        game_audio_sync(&session->audio,
                        session->shell.screen == CHUM_SHELL_ATTRACT ?
                        &session->demo : &session->game);
        return;
    }
    menu_probe.mode = GAME_MODE_NEW_GAME;
    game_audio_sync(&session->audio, &menu_probe);
}

static int run_interactive(
    const char *controls_path, bool controls_required,
    const char *accessibility_path, bool accessibility_required,
    const char *audio_path, bool audio_required,
    bool graphics_ready)
{
    static live_session session;
    kilix_game_clock clock;
    kilix_game_clock_options clock_options;
    kilix_game_signal_scope signals = {0};
    chum_runtime_log runtime_log;
    kilixstate_result load_result = KILIXSTATE_NOT_INITIALIZED;
    chum_settings saved_settings;
    bool log_ready;
    bool audio_ready;
    bool failed = false;
    bool skip_title;
    int width;
    int height;
    int64_t next_frame;
    int64_t last_input_ms;
    char controls_error[160];
    char accessibility_error[160];
    char audio_error[160];

    (void)memset(&session, 0, sizeof session);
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
    (void)chum_shell_graphics_init();
    game_init(&session.game);
    session.store_ready = init_state_store(&session.store, NULL);
    if (session.store_ready)
        load_result = game_load_store(&session.store, &session.game);
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_SAVE,
        session.store_ready ? CHUM_RUNTIME_RESULT_OK :
                              CHUM_RUNTIME_RESULT_DEGRADED,
        (uint32_t)load_result);
    if (load_result != KILIXSTATE_OK)
        game_begin_new_game(&session.game);

    chum_settings_init(&session.settings);
    if (accessibility_path &&
        !game_accessibility_load_config(
            &session.settings.accessibility, accessibility_path,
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
        if (session.store_ready) kilixstate_store_close(&session.store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        chum_shell_graphics_shutdown();
        return EXIT_FAILURE;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_ACCESSIBILITY,
        CHUM_RUNTIME_RESULT_OK, 0u);
    if (audio_path &&
        !game_audio_load_config(
            &session.settings.audio, audio_path, audio_required,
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
        if (session.store_ready) kilixstate_store_close(&session.store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        chum_shell_graphics_shutdown();
        return EXIT_FAILURE;
    }
    /* Settings saved from the in-game menu win over the optional default
       config files, and lose to a file named on the command line. */
    session.accessibility_locked = accessibility_required;
    session.audio_locked = audio_required;
    session.settings_ready =
        chum_settings_store_init(&session.settings_store, NULL);
    saved_settings = session.settings;
    if (session.settings_ready &&
        chum_settings_load(&session.settings_store, &saved_settings) ==
            KILIXSTATE_OK) {
        if (accessibility_required)
            saved_settings.accessibility = session.settings.accessibility;
        if (audio_required) saved_settings.audio = session.settings.audio;
        session.settings = saved_settings;
    }
    apply_settings_to_game(&session, &session.game);
    session.records_ready =
        chum_records_store_init(&session.records_store, NULL);
    chum_records_init(&session.records);
    if (session.records_ready)
        (void)chum_records_load(&session.records_store, &session.records);
    chum_records_watch_reset(&session.watch, &session.game);

    audio_ready = game_audio_init(&session.audio, true,
                                  &session.settings.audio);
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_AUDIO,
        audio_ready ? CHUM_RUNTIME_RESULT_OK :
                      CHUM_RUNTIME_RESULT_DEGRADED,
        audio_ready ? 0u : 2u);
    if (!game_input_init(&session.input) ||
        (controls_path &&
         !game_input_load_config(
             &session.input, controls_path, controls_required,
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
        game_input_shutdown(&session.input);
        game_audio_shutdown(&session.audio);
        if (session.store_ready) kilixstate_store_close(&session.store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        chum_shell_graphics_shutdown();
        return EXIT_FAILURE;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_CONTROLS,
        CHUM_RUNTIME_RESULT_OK, 0u);

    chum_shell_init(&session.shell, &session.demo,
                    load_result == KILIXSTATE_OK);
    skip_title = getenv("CHUMRUNNER_SKIP_TITLE") != NULL;
    if (skip_title) {
        /* Straight into the campaign, as earlier builds started. */
        session.shell.campaign_live = true;
        session.shell.screen = CHUM_SHELL_NONE;
        session.campaign_touched = true;
    }
    interactive_shell = &session.shell;
    interactive_settings = &session.settings;
    sync_menu_audio(&session);

    kittyts_session_init(&terminal_session);
    configure_terminal_options(&session);
    if (start_terminal(&terminal_session, STDIN_FILENO, STDOUT_FILENO,
                       &session.terminal_options) != 0) {
        (void)fprintf(stderr, "%s: terminal start failed: %s\n",
                      GAME_PROFILE.id, strerror(errno));
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_TERMINAL,
            CHUM_RUNTIME_RESULT_FAILURE, (uint32_t)errno);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_STOP,
            CHUM_RUNTIME_RESULT_FAILURE, 4u);
        interactive_shell = NULL;
        interactive_settings = NULL;
        game_audio_shutdown(&session.audio);
        game_input_shutdown(&session.input);
        if (session.store_ready) kilixstate_store_close(&session.store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        chum_shell_graphics_shutdown();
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
        interactive_shell = NULL;
        interactive_settings = NULL;
        game_audio_shutdown(&session.audio);
        game_input_shutdown(&session.input);
        if (session.store_ready) kilixstate_store_close(&session.store);
        if (log_ready) chum_runtime_log_close(&runtime_log);
        chum_shell_graphics_shutdown();
        return EXIT_FAILURE;
    }
    width = kittyts_width(&terminal_session);
    height = kittyts_height(&terminal_session);
    if (!ki_td_soft_renderer_init(&session.renderer, width, height)) {
        failed = true;
        session.game.quit = true;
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
        session.game.quit = true;
    }
    runtime_log_note(
        &runtime_log, CHUM_RUNTIME_EVENT_CLOCK,
        failed ? CHUM_RUNTIME_RESULT_FAILURE :
                 CHUM_RUNTIME_RESULT_OK,
        failed ? 1u : 0u);
    next_frame = kilix_game_monotonic_ns();
    last_input_ms = next_frame / INT64_C(1000000);
    if (!failed) kilix_game_clock_reset(&clock, next_frame);

    while (!session.game.quit && !kilix_game_signals_requested(&signals)) {
        int resized_width;
        int resized_height;
        int64_t now;
        kilix_game_frame frame;
        uint32_t step;
        kittyin_event event;
        kittyin_action_event actions[GAME_INPUT_EVENT_CAPACITY];
        size_t action_count;
        int64_t input_now_ms;
        uint32_t input_elapsed_ms;

        if (kittyts_check_resize(&terminal_session, &resized_width,
                                 &resized_height) &&
            !ki_td_soft_renderer_resize(&session.renderer, resized_width,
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
        while (kittyts_next_event(&terminal_session, &event)) {
            if (event.kind == KITTYIN_EVENT_MOUSE) {
                handle_mouse(&session, &event.data.mouse);
                continue;
            }
            if (event.kind != KITTYIN_EVENT_KEY) continue;
            if (event.data.key.key == KITTYKB_KEY_BACKSPACE &&
                !chum_shell_active(&session.shell) &&
                (session.game.mode == GAME_MODE_ENCOUNTER ||
                 session.game.mode == GAME_MODE_MATRIX)) {
                if (event.data.key.action == KITTYKB_ACTION_PRESS)
                    play_event(&session.audio, &session.game,
                               game_back(&session.game));
                continue;
            }
            if (help_key(&event.data.key)) {
                if (event.data.key.action == KITTYKB_ACTION_PRESS) {
                    if (chum_shell_active(&session.shell))
                        queue_shell_command(chum_shell_input_event(
                            &session.shell, &session.settings,
                            CHUM_SHELL_IN_HELP));
                    else {
                        session.game.movement_held = 0;
                        chum_shell_open_controls(&session.shell,
                                                 session.game.mode);
                    }
                }
                continue;
            }
            if (onboarding_confirm(&session, &event.data.key)) continue;
            action_count = game_input_key(
                &session.input, &event.data.key, actions,
                GAME_INPUT_EVENT_CAPACITY);
            handle_input_actions(
                &session.input, actions, action_count,
                &session.game, &session.audio, &session.store,
                session.store_ready);
        }

        now = kilix_game_monotonic_ns();
        input_now_ms = now / INT64_C(1000000);
        input_elapsed_ms =
            input_now_ms > last_input_ms ?
            (uint32_t)(
                input_now_ms - last_input_ms > INT64_C(1000) ?
                INT64_C(1000) : input_now_ms - last_input_ms) : 0u;
        action_count = game_input_poll(
            &session.input, input_now_ms, input_elapsed_ms,
            actions, GAME_INPUT_EVENT_CAPACITY);
        handle_input_actions(
            &session.input, actions, action_count,
            &session.game, &session.audio, &session.store,
            session.store_ready);
        if (!drain_shell_commands(&session)) break;
        if (session.shell.campaign_live &&
            session.game.cinematic_reduced_motion !=
                (session.settings.accessibility.reduced_motion ? 1 : 0)) {
            /* M in a cinematic changes the same preference. */
            session.settings.accessibility.reduced_motion =
                session.game.cinematic_reduced_motion != 0;
            save_settings(&session);
        }
        game_set_prompt_device(
            &session.game, game_input_prompt_device(&session.input));
        sync_menu_audio(&session);
        last_input_ms = input_now_ms;
        frame = kilix_game_clock_advance(&clock, now);
        for (step = 0u; step < frame.steps; ++step) {
            bool blocked = chum_shell_blocks_game(&session.shell);
            if (!blocked) {
                game_update(&session.game);
                if (chum_records_observe(&session.records, &session.watch,
                                         &session.game))
                    session.records_dirty = true;
            }
            chum_shell_update(&session.shell, &session.settings,
                              blocked ? NULL : &session.game);
            game_audio_update(
                &session.audio,
                (float)kilix_game_clock_step_seconds(&clock));
            if (session.records_dirty &&
                ++session.records_save_countdown >=
                    CHUM_FIXED_UPDATE_HZ * 20u)
                save_records(&session);
        }
        if (now >= next_frame) {
            bool drew = true;
            if (shell_draws_game(&session.shell))
                drew = game_render(&session.renderer, &session.game);
            if (!drew ||
                !chum_shell_render(&session.renderer, &session.shell,
                                   &session.settings, &session.records,
                                   &session.game) ||
                !kittyts_present(&terminal_session,
                                 session.renderer.rgba,
                                 session.renderer.width,
                                 session.renderer.height)) {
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
    if (session.store_ready && session.campaign_touched) {
        kilixstate_result save_result =
            game_save_store(&session.store, &session.game);
        runtime_log_note(
            &runtime_log, CHUM_RUNTIME_EVENT_SAVE,
            save_result == KILIXSTATE_OK ?
                CHUM_RUNTIME_RESULT_OK :
                CHUM_RUNTIME_RESULT_FAILURE,
            (uint32_t)save_result);
    }
    session.records_dirty = true;
    save_records(&session);
    if (session.settings_dirty) save_settings(&session);
    kittyts_stop(&terminal_session);
    kilix_game_signals_restore(&signals);
    interactive_shell = NULL;
    interactive_settings = NULL;
    ki_td_soft_renderer_destroy(&session.renderer);
    game_audio_shutdown(&session.audio);
    game_input_shutdown(&session.input);
    if (session.store_ready) kilixstate_store_close(&session.store);
    if (session.settings_ready)
        kilixstate_store_close(&session.settings_store);
    if (session.records_ready)
        kilixstate_store_close(&session.records_store);
    chum_shell_graphics_shutdown();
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
        "--shell-test | --shell-render-test DIR | "
        "--capture-replay SCRIPT DIR | "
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
        "--effect-inventory-test | "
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
    if (argc == 2 && strcmp(argv[1], "--effect-inventory-test") == 0)
        return effect_inventory_test();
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
    if (argc == 2 && strcmp(argv[1], "--shell-test") == 0)
        return shell_test();
    if (argc == 3 && strcmp(argv[1], "--shell-render-test") == 0)
        return shell_render_test(argv[2]);
    if (argc == 4 && strcmp(argv[1], "--capture-replay") == 0)
        return capture_replay(argv[2], argv[3]);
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
        (void)printf("%s 0.66.0\n", GAME_PROFILE.id);
        return EXIT_SUCCESS;
    }
    usage(argv[0]);
    return 2;
}
