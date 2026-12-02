#ifndef CHUMRUNNER_RECORDS_H
#define CHUMRUNNER_RECORDS_H

/*
 * The Dossier: lifetime records kept in the user data directory across
 * campaigns. The runtime observes the live game once per frame, so the
 * campaign rules never need to know that records exist.
 */

#include "game.h"

#include "kilix_state.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CHUM_RECORDS_VERSION 1
#define CHUM_RECORDS_BYTES 1024u
#define CHUM_ENDING_COUNT 4

typedef struct chum_records {
    uint32_t campaigns_started;
    uint32_t campaigns_finished;
    uint32_t contracts_settled;
    uint32_t best_contract_stage;
    uint32_t encounters_won;
    uint32_t matrix_runs;
    uint32_t peak_credits;
    uint32_t fastest_finale_hours;
    uint32_t play_seconds;
    uint32_t endings_mask;
    int last_ending;
    uint32_t hardboiled_finishes;
} chum_records;

/* What the observer remembers between frames. */
typedef struct chum_records_watch {
    bool primed;
    game_mode mode;
    int mission_stage;
    uint32_t cinematic_seen;
    uint32_t ticks;
} chum_records_watch;

void chum_records_init(chum_records *records);
void chum_records_watch_reset(chum_records_watch *watch,
                              const game_state *game);
/* Updates records from a frame of play; true when anything changed. */
bool chum_records_observe(chum_records *records, chum_records_watch *watch,
                          const game_state *game);
void chum_records_note_campaign_started(chum_records *records);

int chum_records_endings_found(const chum_records *records);
const char *chum_ending_name(int ending);
/* Ending index 0..3 for a cinematic id, or -1. */
int chum_ending_for_cinematic(int cinematic_id);

size_t chum_records_encode(const chum_records *records,
                           char *out, size_t out_size);
bool chum_records_decode(chum_records *records,
                         const char *text, size_t length);

bool chum_records_store_init(kilixstate_store *store, const char *base);
kilixstate_result chum_records_load(kilixstate_store *store,
                                    chum_records *records);
kilixstate_result chum_records_save(kilixstate_store *store,
                                    const chum_records *records);

#endif
