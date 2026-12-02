/*
 * Dossier records: observation, persistence, and ending names.
 */

#include "records.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Cinematic indices of the four epilogues (see game_internal.h). */
static const int ENDING_CINEMATICS[CHUM_ENDING_COUNT] = {16, 17, 13, 14};
static const char *const ENDING_NAMES[CHUM_ENDING_COUNT] = {
    "BREAKWATER", "GLASS HARBOR", "NO ONE IS BAIT", "THE PRICE OF FRIENDS"
};

void chum_records_init(chum_records *records)
{
    if (!records) return;
    (void)memset(records, 0, sizeof *records);
    records->last_ending = -1;
}

int chum_ending_for_cinematic(int cinematic_id)
{
    int index;
    for (index = 0; index < CHUM_ENDING_COUNT; ++index)
        if (ENDING_CINEMATICS[index] == cinematic_id) return index;
    return -1;
}

const char *chum_ending_name(int ending)
{
    return ending >= 0 && ending < CHUM_ENDING_COUNT ?
        ENDING_NAMES[ending] : "UNWRITTEN";
}

int chum_records_endings_found(const chum_records *records)
{
    int count = 0;
    int index;
    if (!records) return 0;
    for (index = 0; index < CHUM_ENDING_COUNT; ++index)
        if ((records->endings_mask & (UINT32_C(1) << index)) != 0u)
            ++count;
    return count;
}

void chum_records_note_campaign_started(chum_records *records)
{
    if (records) records->campaigns_started++;
}

void chum_records_watch_reset(chum_records_watch *watch,
                              const game_state *game)
{
    if (!watch) return;
    (void)memset(watch, 0, sizeof *watch);
    if (!game) return;
    watch->primed = true;
    watch->mode = game->mode;
    watch->mission_stage = game->mission_stage;
    watch->cinematic_seen = game->cinematic_seen_mask;
}

static bool encounter_cleared(const game_state *game)
{
    int index;
    bool crew_standing = false;
    for (index = 0; index < game->enemy_count && index < CHUM_ENEMY_MAX;
         ++index)
        if (game->enemies[index].hp > 0) return false;
    for (index = 0; index < CHUM_CREW_COUNT; ++index)
        if (game->crew[index].hp > 0) crew_standing = true;
    return crew_standing;
}

bool chum_records_observe(chum_records *records, chum_records_watch *watch,
                          const game_state *game)
{
    chum_records before;
    if (!records || !watch || !game) return false;
    if (!watch->primed) {
        chum_records_watch_reset(watch, game);
        return false;
    }
    before = *records;
    if (game->mode != GAME_MODE_NEW_GAME && game->credits > 0 &&
        (uint32_t)game->credits > records->peak_credits)
        records->peak_credits = (uint32_t)game->credits;
    if (game->mission_stage > watch->mission_stage &&
        game->mission_stage > 0) {
        records->contracts_settled +=
            (uint32_t)(game->mission_stage - watch->mission_stage);
        if ((uint32_t)game->mission_stage > records->best_contract_stage)
            records->best_contract_stage = (uint32_t)game->mission_stage;
    }
    if (watch->mode != GAME_MODE_MATRIX && game->mode == GAME_MODE_MATRIX)
        records->matrix_runs++;
    if (watch->mode == GAME_MODE_ENCOUNTER &&
        game->mode != GAME_MODE_ENCOUNTER && encounter_cleared(game))
        records->encounters_won++;
    if (game->mode == GAME_MODE_CINEMATIC &&
        (watch->mode != GAME_MODE_CINEMATIC ||
         watch->cinematic_seen != game->cinematic_seen_mask)) {
        int ending = chum_ending_for_cinematic(game->cinematic_id);
        if (ending >= 0 && records->last_ending != ending + 100) {
            records->endings_mask |= UINT32_C(1) << ending;
            records->campaigns_finished++;
            if (game->difficulty == GAME_DIFFICULTY_HARDBOILED)
                records->hardboiled_finishes++;
            if (game->campaign_hour > 0 &&
                (records->fastest_finale_hours == 0u ||
                 (uint32_t)game->campaign_hour <
                     records->fastest_finale_hours))
                records->fastest_finale_hours =
                    (uint32_t)game->campaign_hour;
            /* +100 marks "this ending is still on screen" so one
               playback counts once; leaving the cinematic clears it. */
            records->last_ending = ending + 100;
        }
    }
    if (game->mode != GAME_MODE_CINEMATIC && records->last_ending >= 100)
        records->last_ending -= 100;
    if (game->mode != GAME_MODE_NEW_GAME) {
        watch->ticks++;
        if (watch->ticks >= 30u) {
            watch->ticks = 0u;
            records->play_seconds++;
        }
    }
    watch->mode = game->mode;
    watch->mission_stage = game->mission_stage;
    watch->cinematic_seen = game->cinematic_seen_mask;
    return memcmp(&before, records, sizeof before) != 0;
}

/* ---- persistence ---------------------------------------------------- */

#define RECORD_FIELDS(X)                                    \
    X("campaigns-started", campaigns_started)               \
    X("campaigns-finished", campaigns_finished)             \
    X("contracts-settled", contracts_settled)               \
    X("best-contract-stage", best_contract_stage)           \
    X("encounters-won", encounters_won)                     \
    X("matrix-runs", matrix_runs)                           \
    X("peak-credits", peak_credits)                         \
    X("fastest-finale-hours", fastest_finale_hours)         \
    X("play-seconds", play_seconds)                         \
    X("endings", endings_mask)                              \
    X("hardboiled-finishes", hardboiled_finishes)

size_t chum_records_encode(const chum_records *records,
                           char *out, size_t out_size)
{
    size_t used = 0u;
    int written;
    int last;
    if (!records || !out || out_size == 0u) return 0u;
    last = records->last_ending >= 100 ? records->last_ending - 100 :
                                         records->last_ending;
    written = snprintf(out, out_size, "version=%d\nlast-ending=%d\n",
                       CHUM_RECORDS_VERSION, last);
    if (written < 0 || (size_t)written >= out_size) return 0u;
    used = (size_t)written;
#define EMIT_FIELD(key, field)                                          \
    written = snprintf(out + used, out_size - used, "%s=%lu\n", key,    \
                       (unsigned long)records->field);                  \
    if (written < 0 || (size_t)written >= out_size - used) return 0u;   \
    used += (size_t)written;
    RECORD_FIELDS(EMIT_FIELD)
#undef EMIT_FIELD
    return used;
}

bool chum_records_decode(chum_records *records,
                         const char *text, size_t length)
{
    chum_records parsed;
    char line[96];
    size_t start = 0u;
    bool versioned = false;
    if (!records || !text) return false;
    chum_records_init(&parsed);
    while (start < length) {
        size_t end = start;
        size_t line_length;
        char *equals;
        char *tail = NULL;
        const char *key;
        unsigned long value;
        while (end < length && text[end] != '\n') ++end;
        line_length = end - start;
        if (line_length >= sizeof line) return false;
        (void)memcpy(line, text + start, line_length);
        line[line_length] = '\0';
        start = end + 1u;
        if (line_length == 0u) continue;
        equals = strchr(line, '=');
        if (!equals) return false;
        *equals = '\0';
        key = line;
        if (strcmp(key, "last-ending") == 0) {
            long ending = strtol(equals + 1, &tail, 10);
            if (!tail || *tail != '\0' || ending < -1 ||
                ending >= CHUM_ENDING_COUNT)
                return false;
            parsed.last_ending = (int)ending;
            continue;
        }
        if (equals[1] == '-' || equals[1] == '\0') return false;
        value = strtoul(equals + 1, &tail, 10);
        if (!tail || *tail != '\0' || value > UINT32_MAX) return false;
        if (strcmp(key, "version") == 0) {
            if (value != CHUM_RECORDS_VERSION) return false;
            versioned = true;
            continue;
        }
#define PARSE_FIELD(name, field)                                        \
        if (strcmp(key, name) == 0) {                                   \
            parsed.field = (uint32_t)value;                             \
            continue;                                                   \
        }
        RECORD_FIELDS(PARSE_FIELD)
#undef PARSE_FIELD
    }
    if (!versioned) return false;
    parsed.endings_mask &= (UINT32_C(1) << CHUM_ENDING_COUNT) - 1u;
    *records = parsed;
    return true;
}

bool chum_records_store_init(kilixstate_store *store, const char *base)
{
    kilixstate_options options;
    if (!store) return false;
    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "dossier.state";
    options.max_payload = CHUM_RECORDS_BYTES;
    options.base_directory = base;
    return kilixstate_store_init(store, &options) == KILIXSTATE_OK;
}

kilixstate_result chum_records_load(kilixstate_store *store,
                                    chum_records *records)
{
    char payload[CHUM_RECORDS_BYTES];
    size_t size = 0u;
    kilixstate_result result;
    if (!store || !records) return KILIXSTATE_INVALID;
    result = kilixstate_load(store, payload, sizeof payload, &size);
    if (result != KILIXSTATE_OK) return result;
    return chum_records_decode(records, payload, size) ?
        KILIXSTATE_OK : KILIXSTATE_CORRUPT;
}

kilixstate_result chum_records_save(kilixstate_store *store,
                                    const chum_records *records)
{
    char payload[CHUM_RECORDS_BYTES];
    size_t size;
    if (!store || !records) return KILIXSTATE_INVALID;
    size = chum_records_encode(records, payload, sizeof payload);
    if (size == 0u) return KILIXSTATE_INVALID;
    return kilixstate_save(store, payload, size);
}
