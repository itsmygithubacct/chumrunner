/*
 * Entry point, interactive session, and keyboard/controller input routing.
 */

#include "main_internal.h"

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
    if (argc == 2 && strcmp(argv[1], "--effect-inventory-test") == 0)
        return effect_inventory_test();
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
        (void)printf("%s 0.65.0\n", GAME_PROFILE.id);
        return EXIT_SUCCESS;
    }
    usage(argv[0]);
    return 2;
}
