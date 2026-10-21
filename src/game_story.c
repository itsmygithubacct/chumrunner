/*
 * Cinematics, interludes, journal, and authored dialogue.
 */

#include "game_internal.h"

uint32_t cinematic_bit(int cinematic_id)
{
    return cinematic_id >= 0 && cinematic_id < 32 ?
           UINT32_C(1) << (unsigned int)cinematic_id : 0u;
}

game_event start_mission_cinematic(
    game_state *game, int mission_id, chum_story_trigger trigger)
{
    const chum_mission *mission = game_content_mission(mission_id);
    if (!game || !mission || mission->cinematic_trigger != trigger ||
        (mission->cinematic_requires_supportive &&
         (game->consequence_flags &
          (UINT32_C(1) << (unsigned int)mission_id)) != 0u) ||
        (game->cinematic_seen_mask &
         cinematic_bit(mission->cinematic_id)) != 0u)
        return GAME_EVENT_NONE;
    return game_cinematic_start(game, mission->cinematic_id);
}

static int latest_seen_cinematic(const game_state *game)
{
    int index;
    if (!game) return -1;
    for (index = game_content_cinematic_count() - 1; index >= 0; --index)
        if ((game->cinematic_seen_mask & cinematic_bit(index)) != 0u)
            return index;
    return -1;
}

int pending_interlude_after_cinematic(const game_state *game,
                                             int cinematic_id)
{
    int index;
    if (!game) return -1;
    for (index = 0; index < CHUM_INTERLUDE_COUNT; ++index) {
        const chum_interlude *interlude = game_content_interlude(index);
        const chum_mission *mission = interlude ?
            game_content_mission(interlude->trigger_after_mission) : NULL;
        if (interlude && mission &&
            cinematic_id == mission->cinematic_id &&
            game->mission_stage > interlude->trigger_after_mission &&
            (game->cinematic_seen_mask &
             cinematic_bit(interlude->next_cinematic)) == 0u)
            return index;
    }
    return -1;
}

int finale_ending_cinematic(const game_state *game)
{
    int choice;
    bool high_trust;
    if (!game || game->mission_stage != CHUM_MISSION_COUNT ||
        (game->mission_flags &
         (UINT32_C(1) << (CHUM_MISSION_COUNT - 1))) == 0u)
        return -1;
    choice = game_dialogue_recorded_choice(
        game, CHUM_DIALOGUE_COUNT - 1);
    if (choice == 0) return CHUM_CINEMATIC_BREAKWATER;
    if (choice == 2) return CHUM_CINEMATIC_GLASS_HARBOR;
    if (choice == 3) return CHUM_CINEMATIC_PRICE_OF_FRIENDS;
    if (choice != 1) return -1;
    high_trust =
        member_on_active_roster(&game->crew[0]) &&
        member_on_active_roster(&game->crew[1]) &&
        member_on_active_roster(&game->crew[2]) &&
        game_loyalty_band_for(game->crew[0].loyalty) ==
            CHUM_LOYALTY_TRUSTED &&
        game_loyalty_band_for(game->crew[1].loyalty) ==
            CHUM_LOYALTY_TRUSTED &&
        game_loyalty_band_for(game->crew[2].loyalty) ==
            CHUM_LOYALTY_TRUSTED;
    return high_trust &&
           game_dialogue_recorded_choice(game, 10) == 2 ?
           CHUM_CINEMATIC_NO_ONE_IS_BAIT :
           CHUM_CINEMATIC_GLASS_HARBOR;
}

game_event start_pending_finale_ending(game_state *game,
                                              int finished_cinematic)
{
    int ending_id;
    if (!game || finished_cinematic != CHUM_CINEMATIC_EXTRACTION)
        return GAME_EVENT_NONE;
    ending_id = finale_ending_cinematic(game);
    if (ending_id < 0 ||
        (game->cinematic_seen_mask & cinematic_bit(ending_id)) != 0u)
        return GAME_EVENT_NONE;
    return game_cinematic_start(game, ending_id);
}

game_event start_interlude(game_state *game, int interlude_id)
{
    const chum_interlude *interlude =
        game_content_interlude(interlude_id);
    if (!game || !interlude || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    game->mode = GAME_MODE_INTERLUDE;
    game->interlude_id = interlude_id;
    game->interlude_page = 0;
    game_accessibility_reset_text(game);
    (void)snprintf(game->message, sizeof game->message,
                   "Story: %.76s", interlude->title);
    return GAME_EVENT_CONFIRM;
}

static game_event finish_cinematic(game_state *game, bool skipped)
{
    const chum_cinematic *cinematic;
    game_mode destination;
    int finished_id;
    int interlude_id;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    finished_id = game->cinematic_id;
    cinematic = game_content_cinematic(game->cinematic_id);
    destination = game->cinematic_return_mode;
    if (cinematic)
        game->cinematic_seen_mask |= cinematic_bit(game->cinematic_id);
    if (destination != GAME_MODE_WORLD && destination != GAME_MODE_JOURNAL)
        destination = GAME_MODE_WORLD;
    game->mode = destination;
    game->cinematic_id = -1;
    game->cinematic_page = 0;
    game->cinematic_elapsed_ticks = 0u;
    game->cinematic_skip_held = 0;
    game->cinematic_skip_ticks = 0;
    game_accessibility_reset_text(game);
    set_message(game, skipped ?
                "Cinematic skipped. Replay remains available in the journal." :
                "Cinematic complete. Replay added to the journal.");
    interlude_id = destination == GAME_MODE_WORLD ?
        pending_interlude_after_cinematic(game, finished_id) : -1;
    if (interlude_id >= 0)
        return start_interlude(game, interlude_id);
    if (destination == GAME_MODE_WORLD &&
        start_pending_finale_ending(game, finished_id) ==
            GAME_EVENT_CINEMATIC)
        return GAME_EVENT_CINEMATIC;
    return GAME_EVENT_CONFIRM;
}

game_event game_cinematic_start(game_state *game, int cinematic_id)
{
    const chum_cinematic *cinematic = game_content_cinematic(cinematic_id);
    game_mode return_mode;
    if (!game || !cinematic ||
        (game->mode != GAME_MODE_WORLD && game->mode != GAME_MODE_JOURNAL))
        return GAME_EVENT_NONE;
    return_mode = game->mode;
    game->mode = GAME_MODE_CINEMATIC;
    game->cinematic_id = cinematic_id;
    game->cinematic_page = 0;
    game->cinematic_return_mode = return_mode;
    game->cinematic_elapsed_ticks = 0u;
    game->cinematic_skip_held = 0;
    game->cinematic_skip_ticks = 0;
    game_accessibility_reset_text(game);
    (void)snprintf(game->message, sizeof game->message,
                   "Cinematic: %.70s", cinematic->title);
    return GAME_EVENT_CINEMATIC;
}

game_event game_cinematic_advance(game_state *game)
{
    const chum_cinematic *cinematic;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    cinematic = game_content_cinematic(game->cinematic_id);
    if (!cinematic) return finish_cinematic(game, false);
    if ((size_t)(game->cinematic_page + 1) < cinematic->caption_count) {
        game->cinematic_page++;
        game->cinematic_elapsed_ticks = 0u;
        game->cinematic_skip_held = 0;
        game->cinematic_skip_ticks = 0;
        game_accessibility_reset_text(game);
        return GAME_EVENT_CONFIRM;
    }
    return finish_cinematic(game, false);
}

game_event game_cinematic_skip(game_state *game)
{
    const chum_cinematic *cinematic;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    cinematic = game_content_cinematic(game->cinematic_id);
    if (cinematic && !cinematic->skippable) {
        set_message(game, "This story scene must be advanced one page at a time.");
        return GAME_EVENT_NONE;
    }
    return finish_cinematic(game, true);
}

game_event game_cinematic_set_skip_held(game_state *game, bool held)
{
    const chum_cinematic *cinematic;
    if (!game || game->mode != GAME_MODE_CINEMATIC)
        return GAME_EVENT_NONE;
    cinematic = game_content_cinematic(game->cinematic_id);
    if (held && cinematic && !cinematic->skippable) {
        game->cinematic_skip_held = 0;
        game->cinematic_skip_ticks = 0;
        set_message(game, "This story scene must be advanced one page at a time.");
        return GAME_EVENT_NONE;
    }
    game->cinematic_skip_held = held ? 1 : 0;
    if (!held) game->cinematic_skip_ticks = 0;
    return GAME_EVENT_CONFIRM;
}

game_event game_cinematic_toggle_reduced_motion(game_state *game)
{
    if (!game || (game->mode != GAME_MODE_CINEMATIC &&
                  game->mode != GAME_MODE_JOURNAL))
        return GAME_EVENT_NONE;
    game->cinematic_reduced_motion =
        game->cinematic_reduced_motion ? 0 : 1;
    set_message(game, game->cinematic_reduced_motion ?
                "Reduced motion enabled across gameplay." :
                "Gameplay motion enabled.");
    return GAME_EVENT_CONFIRM;
}

game_event game_interlude_advance(game_state *game)
{
    const chum_interlude *interlude;
    int next_cinematic;
    if (!game || game->mode != GAME_MODE_INTERLUDE)
        return GAME_EVENT_NONE;
    interlude = game_content_interlude(game->interlude_id);
    if (!interlude) return GAME_EVENT_NONE;
    if ((size_t)(game->interlude_page + 1) < interlude->page_count) {
        game->interlude_page++;
        game_accessibility_reset_text(game);
        return GAME_EVENT_CONFIRM;
    }
    next_cinematic = interlude->next_cinematic;
    game->mode = GAME_MODE_WORLD;
    game->interlude_id = -1;
    game->interlude_page = 0;
    if (next_cinematic < 0) {
        set_message(game,
                    "The crew rejects Voss's offer and keeps running.");
        return GAME_EVENT_CONFIRM;
    }
    if (game_cinematic_start(game, next_cinematic) == GAME_EVENT_CINEMATIC)
        return GAME_EVENT_CINEMATIC;
    set_message(game, "The safehouse screens go dark before the call connects.");
    return GAME_EVENT_CONFIRM;
}

game_event game_open_journal(game_state *game)
{
    int latest;
    if (!game || game->mode != GAME_MODE_WORLD)
        return GAME_EVENT_NONE;
    latest = latest_seen_cinematic(game);
    if (latest < 0) {
        set_message(game, "No cinematic memories have been recorded yet.");
        return GAME_EVENT_CONFIRM;
    }
    game->cinematic_journal_cursor = latest;
    game->mode = GAME_MODE_JOURNAL;
    set_message(game, "Cinematic journal opened.");
    return GAME_EVENT_CONFIRM;
}

game_event game_journal_move(game_state *game, int direction)
{
    int count;
    int offset;
    int start;
    if (!game || game->mode != GAME_MODE_JOURNAL ||
        (direction != -1 && direction != 1))
        return GAME_EVENT_NONE;
    count = game_content_cinematic_count();
    start = game->cinematic_journal_cursor;
    for (offset = 1; offset <= count; ++offset) {
        int candidate = (start + direction * offset) % count;
        if (candidate < 0) candidate += count;
        if ((game->cinematic_seen_mask & cinematic_bit(candidate)) != 0u) {
            game->cinematic_journal_cursor = candidate;
            return GAME_EVENT_CONFIRM;
        }
    }
    return GAME_EVENT_NONE;
}

game_event game_journal_replay(game_state *game)
{
    if (!game || game->mode != GAME_MODE_JOURNAL ||
        (game->cinematic_seen_mask &
         cinematic_bit(game->cinematic_journal_cursor)) == 0u)
        return GAME_EVENT_NONE;
    return game_cinematic_start(game, game->cinematic_journal_cursor);
}

int game_dialogue_recorded_choice(const game_state *game, int dialogue_id)
{
    uint32_t encoded;
    unsigned int shift;
    if (!game || dialogue_id < 0 || dialogue_id >= CHUM_DIALOGUE_COUNT)
        return -1;
    shift = (unsigned int)dialogue_id * 2u;
    encoded = (game->dialogue_choice_history >> shift) & UINT32_C(3);
    /*
     * The finale is the only four-route dialogue. Its loud fourth route uses
     * the existing dialogue/consequence flags while the first three retain
     * the stable two-bit history encoding used by v12 and later saves.
     */
    if (dialogue_id == CHUM_DIALOGUE_COUNT - 1 && encoded == 0u &&
        (game->dialogue_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u &&
        (game->consequence_flags &
         (UINT32_C(1) << (unsigned int)dialogue_id)) != 0u)
        return 3;
    return encoded == 0u ? -1 : (int)encoded - 1;
}

int game_dialogue_history_count(const game_state *game)
{
    int count = 0;
    int dialogue_id;
    if (!game) return 0;
    for (dialogue_id = 0;
         dialogue_id < CHUM_DIALOGUE_COUNT; ++dialogue_id)
        if (game_dialogue_recorded_choice(game, dialogue_id) >= 0)
            count++;
    return count;
}

int game_clue_resolved_dialogue(const game_state *game, int clue_id)
{
    int dialogue_id;
    if (!game || clue_id < 0 || clue_id >= CHUM_CLUE_COUNT ||
        (game->clue_mask &
         (UINT32_C(1) << (unsigned int)clue_id)) == 0u)
        return -1;
    for (dialogue_id = 0;
         dialogue_id < CHUM_DIALOGUE_COUNT; ++dialogue_id) {
        const chum_dialogue *dialogue =
            game_content_dialogue(dialogue_id);
        int choice_id =
            game_dialogue_recorded_choice(game, dialogue_id);
        if (dialogue && choice_id >= 0 &&
            (size_t)choice_id < dialogue->choice_count &&
            dialogue->choices[choice_id].required_clue == clue_id)
            return dialogue_id;
    }
    return -1;
}

bool game_speaker_portrait_cell(
    const char *speaker, bool high_stakes, int *column, int *row)
{
    int selected = -1;
    if (column) *column = -1;
    if (row) *row = -1;
    if (!speaker || !column || !row) return false;
    if (strcmp(speaker, "ROOK") == 0)
        selected = 0;
    else if (strcmp(speaker, "CIPHER") == 0)
        selected = 1;
    else if (strcmp(speaker, "PATCH") == 0)
        selected = 2;
    else if (strcmp(speaker, "MOTH") == 0)
        selected = 3;
    else if (strcmp(speaker, "LATCH") == 0)
        selected = 4;
    else if (strcmp(speaker, "TERN") == 0)
        selected = 5;
    else if (strcmp(speaker, "KILO") == 0)
        selected = 6;
    else if (strcmp(speaker, "CANTO") == 0)
        selected = 7;
    else if (strcmp(speaker, "ORIEL") == 0)
        selected = 8;
    else if (strcmp(speaker, "KNELL") == 0)
        selected = 9;
    else if (strcmp(speaker, "MARA") == 0 ||
             strcmp(speaker, "MARA VELLE") == 0)
        selected = 10;
    else if (strcmp(speaker, "VOSS") == 0 ||
             strcmp(speaker, "SERA VOSS") == 0)
        selected = 11;
    else if (strcmp(speaker, "ANJA") == 0 ||
             strcmp(speaker, "ANJA LO") == 0 ||
             strcmp(speaker, "DR. ANJA LO") == 0)
        selected = 12;
    else if (strcmp(speaker, "DOCTOR PALE") == 0)
        selected = 13;
    else if (strcmp(speaker, "EDDA MOSS") == 0)
        selected = 14;
    else if (strcmp(speaker, "FINCH") == 0 ||
             strcmp(speaker, "MORROW FINCH") == 0)
        selected = 15;
    else if (strcmp(speaker, "DARROW SENN") == 0)
        selected = 16;
    else if (strcmp(speaker, "UNCLE STATIC") == 0)
        selected = 17;
    else if (strcmp(speaker, "NIX BELL") == 0)
        selected = 18;
    else if (strcmp(speaker, "CHOIR NINE") == 0)
        selected = 19;
    if (selected < 0) return false;
    *column = selected;
    *row = high_stakes ? 1 : 0;
    return true;
}

bool game_dialogue_portrait_cell(int dialogue_id, int *column, int *row)
{
    const chum_dialogue *dialogue =
        game_content_dialogue(dialogue_id);
    if (column) *column = -1;
    if (row) *row = -1;
    if (!dialogue || !column || !row) return false;
    return game_speaker_portrait_cell(
        dialogue->speaker, dialogue_id != 0, column, row);
}

void record_dialogue_choice(game_state *game, int dialogue_id,
                                   int choice_index)
{
    unsigned int shift = (unsigned int)dialogue_id * 2u;
    uint32_t mask = UINT32_C(3) << shift;
    if (dialogue_id == CHUM_DIALOGUE_COUNT - 1 && choice_index == 3) {
        game->dialogue_choice_history &= ~mask;
        return;
    }
    game->dialogue_choice_history =
        (game->dialogue_choice_history & ~mask) |
        ((uint32_t)(choice_index + 1) << shift);
}

int game_dialogue_choice_score(const game_state *game,
                               const chum_dialogue_choice *choice)
{
    chum_derived_stats derived;
    if (!game || !choice || choice->skill < 0 ||
        choice->skill >= CHUM_SKILL_COUNT ||
        !game_derive_stats(&game->crew[game->active_crew], &derived))
        return 0;
    if (choice->skill == CHUM_SKILL_FIREARMS)
        return derived.firearm_score;
    if (choice->skill == CHUM_SKILL_CLOSE_COMBAT)
        return derived.close_combat_score;
    if (choice->skill == CHUM_SKILL_MATRIX)
        return derived.matrix_score;
    if (choice->skill == CHUM_SKILL_SOCIAL)
        return derived.social_score;
    if (choice->skill == CHUM_SKILL_SECURITY)
        return derived.security_score;
    return derived.magic_score;
}

static void dialogue_requirement_record(
    chum_dialogue_requirement_report *report, uint32_t requirement,
    bool met)
{
    if (!report) return;
    report->required_mask |= requirement;
    report->required_count++;
    if (met) {
        report->met_mask |= requirement;
        report->met_count++;
    }
}

static bool dialogue_runner_requirement_met(
    const game_state *game, const chum_dialogue_choice *choice)
{
    const chum_crew_member *member;
    int slot;
    if (!game || !choice || choice->required_runner < 0)
        return false;
    member = game_roster_member(game, choice->required_runner);
    if (!member) return false;
    if (choice->runner_requirement == CHUM_RUNNER_REQUIRE_SURVIVING)
        return member->runner_state != CHUM_RUNNER_LOST;
    if (choice->runner_requirement != CHUM_RUNNER_REQUIRE_ACTIVE)
        return false;
    slot = roster_slot_for_runner(game, choice->required_runner);
    return slot >= 0 &&
           game->crew[slot].runner_state == CHUM_RUNNER_ACTIVE;
}

static uint32_t dialogue_matrix_history_mask(void)
{
    return ((UINT32_C(1) << CHUM_MISSION_COUNT) - UINT32_C(1)) <<
           CHUM_CONSEQUENCE_MATRIX_SHIFT;
}

bool dialogue_mission_requirement_met(
    const game_state *game, const chum_dialogue_choice *choice)
{
    uint32_t bit;
    if (!game || !choice || choice->required_mission < 0 ||
        choice->required_mission >= CHUM_MISSION_COUNT)
        return false;
    if (game->mission_stage <= choice->required_mission ||
        (game->mission_flags &
         (UINT32_C(1) <<
          (unsigned int)choice->required_mission)) == 0u)
        return false;
    if (choice->mission_requirement == CHUM_MISSION_REQUIRE_COMPLETED)
        return true;
    if (choice->mission_requirement != CHUM_MISSION_REQUIRE_MATRIX)
        return false;
    bit = UINT32_C(1) <<
          (CHUM_CONSEQUENCE_MATRIX_SHIFT +
           (unsigned int)choice->required_mission);
    return (game->consequence_flags & bit) != 0u;
}

static uint32_t dialogue_route_history_bit(
    chum_dialogue_route_requirement requirement)
{
    if (requirement == CHUM_ROUTE_REQUIRE_QUIET)
        return CHUM_CONSEQUENCE_ROUTE_QUIET;
    if (requirement == CHUM_ROUTE_REQUIRE_LOUD)
        return CHUM_CONSEQUENCE_ROUTE_LOUD;
    if (requirement == CHUM_ROUTE_REQUIRE_TECHNICAL)
        return CHUM_CONSEQUENCE_ROUTE_TECHNICAL;
    if (requirement == CHUM_ROUTE_REQUIRE_MAGICAL)
        return CHUM_CONSEQUENCE_ROUTE_MAGICAL;
    if (requirement == CHUM_ROUTE_REQUIRE_ESCAPED)
        return CHUM_CONSEQUENCE_ROUTE_ESCAPED;
    return 0u;
}

static bool dialogue_route_requirement_met(
    const game_state *game, const chum_dialogue_choice *choice)
{
    uint32_t bit;
    if (!game || !choice ||
        choice->route_requirement == CHUM_ROUTE_REQUIRE_NONE)
        return false;
    if (choice->route_requirement == CHUM_ROUTE_REQUIRE_MATRIX)
        return (game->consequence_flags &
                dialogue_matrix_history_mask()) != 0u;
    bit = dialogue_route_history_bit(choice->route_requirement);
    return bit != 0u && (game->consequence_flags & bit) != 0u;
}

bool game_dialogue_choice_requirements(
    const game_state *game, const chum_dialogue_choice *choice,
    chum_dialogue_requirement_report *report)
{
    chum_dialogue_requirement_report result = {0};
    bool valid = game && choice &&
        game->active_crew >= 0 && game->active_crew < CHUM_CREW_COUNT;
    if (!valid) {
        if (report) *report = result;
        return false;
    }
    if (choice->skill >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_SKILL,
            game_dialogue_choice_score(game, choice) >=
                choice->difficulty);
    if (choice->attribute >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_ATTRIBUTE,
            choice->attribute < CHUM_ATTRIBUTE_COUNT &&
            game->crew[game->active_crew].attributes[choice->attribute] >=
                choice->attribute_difficulty);
    if (choice->credit_delta < 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_CREDITS,
            game->credits >= -choice->credit_delta);
    if (choice->required_clue >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_CLUE,
            (game->clue_mask &
             (UINT32_C(1) <<
              (unsigned int)choice->required_clue)) != 0u);
    if (choice->required_key_item >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_KEY_ITEM,
            (game->key_item_mask &
             (UINT32_C(1) <<
              (unsigned int)choice->required_key_item)) != 0u);
    if (choice->required_dialogue >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_PRIOR_CHOICE,
            game_dialogue_recorded_choice(
                game, choice->required_dialogue) ==
                choice->required_choice);
    if (choice->required_runner >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_RUNNER,
            dialogue_runner_requirement_met(game, choice));
    if (choice->required_mission >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_MISSION,
            dialogue_mission_requirement_met(game, choice));
    if (choice->route_requirement != CHUM_ROUTE_REQUIRE_NONE)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_ROUTE,
            dialogue_route_requirement_met(game, choice));
    if (choice->minimum_faction >= 0)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_FACTION,
            choice->minimum_faction < CHUM_FACTION_COUNT &&
            game->faction_reputation[choice->minimum_faction] >=
                choice->minimum_faction_reputation);
    if (choice->requires_optional_objective)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE,
            (game->consequence_flags &
             CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE) != 0u);
    if (choice->requires_alarm_history)
        dialogue_requirement_record(
            &result, CHUM_DIALOGUE_REQUIRE_ALARM_HISTORY,
            (game->consequence_flags &
             CHUM_CONSEQUENCE_ALARM_HISTORY) != 0u);
    if (report) *report = result;
    return result.met_count == result.required_count;
}

static const char *dialogue_requirement_token(
    const chum_dialogue_choice *choice, uint32_t requirement)
{
    if (requirement == CHUM_DIALOGUE_REQUIRE_SKILL) return "SKILL";
    if (requirement == CHUM_DIALOGUE_REQUIRE_ATTRIBUTE) return "ATTRIBUTE";
    if (requirement == CHUM_DIALOGUE_REQUIRE_CREDITS) return "CREDITS";
    if (requirement == CHUM_DIALOGUE_REQUIRE_CLUE) return "CLUE";
    if (requirement == CHUM_DIALOGUE_REQUIRE_KEY_ITEM) return "KEY ITEM";
    if (requirement == CHUM_DIALOGUE_REQUIRE_PRIOR_CHOICE)
        return "PRIOR CHOICE";
    if (requirement == CHUM_DIALOGUE_REQUIRE_RUNNER)
        return choice && choice->runner_requirement ==
               CHUM_RUNNER_REQUIRE_SURVIVING ?
               "RUNNER SURVIVES" : "RUNNER ACTIVE";
    if (requirement == CHUM_DIALOGUE_REQUIRE_MISSION)
        return choice && choice->mission_requirement ==
               CHUM_MISSION_REQUIRE_MATRIX ?
               "MISSION MATRIX" : "MISSION DONE";
    if (requirement == CHUM_DIALOGUE_REQUIRE_ROUTE) {
        if (choice && choice->route_requirement == CHUM_ROUTE_REQUIRE_QUIET)
            return "QUIET ROUTE";
        if (choice && choice->route_requirement == CHUM_ROUTE_REQUIRE_LOUD)
            return "LOUD ROUTE";
        if (choice && choice->route_requirement ==
            CHUM_ROUTE_REQUIRE_TECHNICAL)
            return "TECH ROUTE";
        if (choice && choice->route_requirement ==
            CHUM_ROUTE_REQUIRE_MAGICAL)
            return "MAGIC ROUTE";
        if (choice && choice->route_requirement == CHUM_ROUTE_REQUIRE_MATRIX)
            return "MATRIX ROUTE";
        return "ESCAPE ROUTE";
    }
    if (requirement == CHUM_DIALOGUE_REQUIRE_FACTION) return "FACTION";
    if (requirement == CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE)
        return "OPTIONAL";
    return "ALARM";
}

static void dialogue_summary_append(
    char *summary, size_t summary_size, const char *separator,
    const char *token)
{
    size_t used;
    if (!summary || summary_size == 0u || !token) return;
    used = strlen(summary);
    if (used >= summary_size - 1u) return;
    (void)snprintf(
        summary + used, summary_size - used, "%s%s",
        separator ? separator : "", token);
}

bool game_dialogue_choice_requirement_summary(
    const game_state *game, const chum_dialogue_choice *choice,
    char *summary, size_t summary_size)
{
    static const uint32_t requirements[] = {
        CHUM_DIALOGUE_REQUIRE_SKILL,
        CHUM_DIALOGUE_REQUIRE_ATTRIBUTE,
        CHUM_DIALOGUE_REQUIRE_CREDITS,
        CHUM_DIALOGUE_REQUIRE_CLUE,
        CHUM_DIALOGUE_REQUIRE_KEY_ITEM,
        CHUM_DIALOGUE_REQUIRE_PRIOR_CHOICE,
        CHUM_DIALOGUE_REQUIRE_RUNNER,
        CHUM_DIALOGUE_REQUIRE_MISSION,
        CHUM_DIALOGUE_REQUIRE_ROUTE,
        CHUM_DIALOGUE_REQUIRE_FACTION,
        CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE,
        CHUM_DIALOGUE_REQUIRE_ALARM_HISTORY
    };
    chum_dialogue_requirement_report report;
    size_t index;
    int listed = 0;
    bool available = game_dialogue_choice_requirements(
        game, choice, &report);
    if (!summary || summary_size == 0u) return available;
    summary[0] = '\0';
    if (!game || !choice || game->active_crew < 0 ||
        game->active_crew >= CHUM_CREW_COUNT) {
        dialogue_summary_append(summary, summary_size, "", "INVALID");
        return false;
    }
    if (report.required_count == 0) {
        dialogue_summary_append(summary, summary_size, "", "READY");
        return true;
    }
    dialogue_summary_append(summary, summary_size, "", "HAVE ");
    for (index = 0u;
         index < sizeof requirements / sizeof requirements[0]; ++index) {
        uint32_t bit = requirements[index];
        if ((report.required_mask & report.met_mask & bit) == 0u) continue;
        dialogue_summary_append(
            summary, summary_size, listed++ ? "+" : "",
            dialogue_requirement_token(choice, bit));
    }
    if (listed == 0)
        dialogue_summary_append(summary, summary_size, "", "NONE");
    dialogue_summary_append(summary, summary_size, "", " // NEED ");
    listed = 0;
    for (index = 0u;
         index < sizeof requirements / sizeof requirements[0]; ++index) {
        uint32_t bit = requirements[index];
        if ((report.required_mask & bit) == 0u ||
            (report.met_mask & bit) != 0u)
            continue;
        dialogue_summary_append(
            summary, summary_size, listed++ ? "+" : "",
            dialogue_requirement_token(choice, bit));
    }
    if (listed == 0)
        dialogue_summary_append(summary, summary_size, "", "NONE");
    return available;
}

bool game_dialogue_choice_available(const game_state *game,
                                    const chum_dialogue_choice *choice,
                                    char *reason, size_t reason_size)
{
    chum_dialogue_requirement_report report = {0};
    const char *message = "READY";
    if (!game || !choice || game->active_crew < 0 ||
        game->active_crew >= CHUM_CREW_COUNT) {
        message = "INVALID";
        if (reason && reason_size)
            (void)snprintf(reason, reason_size, "%s", message);
        return false;
    } else {
        (void)game_dialogue_choice_requirements(game, choice, &report);
    }
    if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_SKILL) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_SKILL) == 0u) {
        message = "SKILL TOO LOW";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_ATTRIBUTE) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_ATTRIBUTE) == 0u) {
        message = "ATTRIBUTE TOO LOW";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_CREDITS) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_CREDITS) == 0u) {
        message = "CREDITS TOO LOW";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_CLUE) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_CLUE) == 0u) {
        message = "CLUE MISSING";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_KEY_ITEM) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_KEY_ITEM) == 0u) {
        message = "KEY ITEM MISSING";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_PRIOR_CHOICE) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_PRIOR_CHOICE) == 0u) {
        message = "PRIOR CHOICE LOCKED";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_RUNNER) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_RUNNER) == 0u) {
        message = choice->runner_requirement == CHUM_RUNNER_REQUIRE_SURVIVING ?
                  "RUNNER NOT SURVIVING" : "RUNNER NOT ACTIVE";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_MISSION) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_MISSION) == 0u) {
        message = choice->mission_requirement == CHUM_MISSION_REQUIRE_MATRIX ?
                  "MATRIX OUTCOME MISSING" : "MISSION INCOMPLETE";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_ROUTE) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_ROUTE) == 0u) {
        message = "ROUTE HISTORY MISSING";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_FACTION) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_FACTION) == 0u) {
        message = "FACTION TOO LOW";
    } else if (game && choice &&
        (report.required_mask &
         CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE) != 0u &&
        (report.met_mask &
         CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE) == 0u) {
        message = "OPTIONAL OUTCOME MISSING";
    } else if (game && choice &&
        (report.required_mask & CHUM_DIALOGUE_REQUIRE_ALARM_HISTORY) != 0u &&
        (report.met_mask & CHUM_DIALOGUE_REQUIRE_ALARM_HISTORY) == 0u) {
        message = "ALARM HISTORY MISSING";
    }
    if (reason && reason_size)
        (void)snprintf(reason, reason_size, "%s", message);
    return strcmp(message, "READY") == 0;
}

bool game_dialogue_choice_visible(
    const game_state *game, const chum_dialogue_choice *choice)
{
    return game && choice &&
           game->active_crew >= 0 &&
           game->active_crew < CHUM_CREW_COUNT &&
           (!choice->hide_when_unavailable ||
            game_dialogue_choice_available(game, choice, NULL, 0u));
}

int dialogue_raw_choice_for_visible(
    const game_state *game, const chum_dialogue *dialogue,
    int visible_choice_index)
{
    size_t raw;
    int visible = 0;
    if (!game || !dialogue || visible_choice_index < 0) return -1;
    for (raw = 0u; raw < dialogue->choice_count; ++raw) {
        if (!game_dialogue_choice_visible(game, &dialogue->choices[raw]))
            continue;
        if (visible == visible_choice_index) return (int)raw;
        visible++;
    }
    return -1;
}

game_event game_dialogue_select(game_state *game, int direction)
{
    const chum_dialogue *dialogue;
    const chum_dialogue_choice *choice;
    char reason[40];
    char summary[CHUM_DIALOGUE_REQUIREMENT_SUMMARY_BYTES];
    int offset;
    if (!game || game->mode != GAME_MODE_DIALOGUE ||
        !(dialogue = game_content_dialogue(game->dialogue_id)) ||
        dialogue->choice_count == 0u)
        return GAME_EVENT_NONE;
    if (direction != 0) {
        int step = direction < 0 ? -1 : 1;
        for (offset = 1; offset <= (int)dialogue->choice_count; ++offset) {
            int candidate =
                (game->dialogue_cursor + step * offset) %
                (int)dialogue->choice_count;
            if (candidate < 0) candidate += (int)dialogue->choice_count;
            if (game_dialogue_choice_visible(
                    game, &dialogue->choices[candidate])) {
                game->dialogue_cursor = candidate;
                break;
            }
        }
    } else if (!game_dialogue_choice_visible(
                   game, &dialogue->choices[game->dialogue_cursor])) {
        int first = dialogue_raw_choice_for_visible(game, dialogue, 0);
        if (first < 0) return GAME_EVENT_NONE;
        game->dialogue_cursor = first;
    }
    choice = &dialogue->choices[game->dialogue_cursor];
    (void)game_dialogue_choice_available(
        game, choice, reason, sizeof reason);
    (void)game_dialogue_choice_requirement_summary(
        game, choice, summary, sizeof summary);
    (void)snprintf(
        game->message, sizeof game->message,
        "%.24s // %.20s // %.39s", choice->label, reason, summary);
    return GAME_EVENT_CONFIRM;
}

game_event game_dialogue_choose(game_state *game, int choice_index)
{
    const chum_dialogue *dialogue;
    const chum_dialogue_choice *choice;
    const chum_clue *clue;
    kilix_story_action actions[4];
    kilix_story_state story;
    game_state snapshot;
    uint64_t flags[2];
    int32_t loyalty;
    size_t action_count = 0u;
    int dialogue_id;
    int area;
    if (!game || game->mode != GAME_MODE_DIALOGUE ||
        game->dialogue_id < 0 || game->dialogue_id >= CHUM_DIALOGUE_COUNT)
        return GAME_EVENT_NONE;
    dialogue_id = game->dialogue_id;
    dialogue = game_content_dialogue(dialogue_id);
    if (!dialogue || choice_index < 0 ||
        (size_t)choice_index >= dialogue->choice_count)
        return GAME_EVENT_NONE;
    if (!game_accessibility_current_text_complete(game)) {
        game_accessibility_complete_current_text(game);
        return GAME_EVENT_CONFIRM;
    }
    choice = &dialogue->choices[choice_index];
    if (!game_dialogue_choice_visible(game, choice)) {
        (void)snprintf(
            game->message, sizeof game->message,
            "That response is not visible under the current conditions.");
        return GAME_EVENT_CONFIRM;
    }
    if (!game_dialogue_choice_available(game, choice, NULL, 0u)) {
        char reason[40];
        char summary[CHUM_DIALOGUE_REQUIREMENT_SUMMARY_BYTES];
        (void)game_dialogue_choice_available(
            game, choice, reason, sizeof reason);
        (void)game_dialogue_choice_requirement_summary(
            game, choice, summary, sizeof summary);
        (void)snprintf(
            game->message, sizeof game->message,
            "%.20s unavailable: %.18s // %.38s.",
            choice->label, reason, summary);
        return GAME_EVENT_CONFIRM;
    }
    snapshot = *game;

    flags[0] = (uint64_t)game->dialogue_flags |
               (uint64_t)game->contact_mask << 32;
    flags[1] = game->consequence_flags;
    loyalty = choice->loyalty_crew >= 0 ?
        game->crew[choice->loyalty_crew].loyalty : 0;
    if (kilix_story_state_bind(&story, flags, 2u, &loyalty, 1u) !=
        KILIX_STORY_OK)
        return GAME_EVENT_NONE;
    actions[action_count++] = (kilix_story_action){
        KILIX_STORY_ACTION_SET_FLAG, (uint32_t)dialogue_id, 0
    };
    if (choice->grant_contact >= 0)
        actions[action_count++] = (kilix_story_action){
            KILIX_STORY_ACTION_SET_FLAG,
            UINT32_C(32) + (uint32_t)choice->grant_contact, 0
        };
    if (choice->outcome == CHUM_OUTCOME_LOUD)
        actions[action_count++] = (kilix_story_action){
            KILIX_STORY_ACTION_SET_FLAG,
            UINT32_C(64) + (uint32_t)dialogue_id, 0
        };
    if (choice->loyalty_crew >= 0) {
        loyalty = clamp_int(
            loyalty + loyalty_event_delta(
                CHUM_LOYALTY_DIALOGUE, choice->loyalty_delta),
            0, CHUM_MAX_LOYALTY);
        actions[action_count++] = (kilix_story_action){
            KILIX_STORY_ACTION_SET_COUNTER, 0u, loyalty
        };
    }
    if (kilix_story_apply_actions(&story, actions, action_count) !=
        KILIX_STORY_OK)
        return GAME_EVENT_NONE;
    game->dialogue_flags = (uint32_t)flags[0];
    game->contact_mask = (uint32_t)(flags[0] >> 32);
    game->consequence_flags = (uint32_t)flags[1];
    if (choice->loyalty_crew >= 0)
        (void)game_loyalty_change(
            game, choice->loyalty_crew,
            CHUM_LOYALTY_DIALOGUE, choice->loyalty_delta);
    record_dialogue_choice(game, dialogue_id, choice_index);

    game->credits += choice->credit_delta;
    if (choice->consume_key_item)
        game->key_item_mask &=
            ~(UINT32_C(1) <<
              (unsigned int)choice->required_key_item);
    if (choice->grant_key_item >= 0)
        game->key_item_mask |=
            UINT32_C(1) << (unsigned int)choice->grant_key_item;
    if (choice->faction_id >= 0)
        game->faction_reputation[choice->faction_id] =
            clamp_int(
                game->faction_reputation[choice->faction_id] +
                    choice->faction_reputation,
                -10, 10);
    if (choice->contact_id >= 0)
        game->contact_reputation[choice->contact_id] =
            clamp_int(
                game->contact_reputation[choice->contact_id] +
                    choice->contact_reputation,
                -10, 10);
    clue = game_content_clue(choice->grant_clue);
    if (clue) {
        game->clue_mask |=
            UINT32_C(1) << (unsigned int)choice->grant_clue;
        game->contact_mask |=
            UINT32_C(1) << (unsigned int)clue->contact_id;
        for (area = 0; area <= clue->unlock_area; ++area)
            game->map_mask |= UINT32_C(1) << (unsigned int)area;
    }

    if (choice->starts_contract && game->mission_id < 0 &&
        game->mission_stage < CHUM_MISSION_COUNT) {
        int mission_id = game->mission_stage;
        if (!game_contract_begin_story(game, mission_id)) {
            *game = snapshot;
            set_message(
                game, "The contract could not be opened. Terms remain active.");
            return GAME_EVENT_CONFIRM;
        }
        game->mission_id = mission_id;
        game->mission_phase = 1;
        prepare_facility(
            game, game_content_mission(game->mission_id)->target_area);
    }
    set_message(game, choice->result);
    game->dialogue_id = -1;
    game->dialogue_cursor = 0;
    game->mode = GAME_MODE_WORLD;
    return choice->credit_delta > 0 ?
           GAME_EVENT_REWARD : GAME_EVENT_CONFIRM;
}

game_event game_dialogue_confirm(game_state *game)
{
    return game ? game_dialogue_choose(game, game->dialogue_cursor) :
           GAME_EVENT_NONE;
}

game_event game_dialogue_choose_visible(
    game_state *game, int visible_choice_index)
{
    const chum_dialogue *dialogue;
    int raw;
    if (!game || game->mode != GAME_MODE_DIALOGUE ||
        !(dialogue = game_content_dialogue(game->dialogue_id)))
        return GAME_EVENT_NONE;
    raw = dialogue_raw_choice_for_visible(
        game, dialogue, visible_choice_index);
    return raw >= 0 ? game_dialogue_choose(game, raw) : GAME_EVENT_NONE;
}

game_event game_dialogue_choice(game_state *game, bool supportive)
{
    return game_dialogue_choose_visible(game, supportive ? 0 : 1);
}
