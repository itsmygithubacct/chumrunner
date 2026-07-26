#ifndef CHUMRUNNER_RELEASE_H
#define CHUMRUNNER_RELEASE_H

#include "game.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CHUM_RUNTIME_LOG_MAX_BYTES (16u * 1024u)
#define CHUM_RELEASE_UPDATE_HZ UINT32_C(30)
#define CHUM_RELEASE_QUICK_UPDATES UINT32_C(36000)
#define CHUM_RELEASE_SAVE_VERSION UINT32_C(13)
#define CHUM_RELEASE_QUICK_EXPECTED_CRC UINT32_C(0x5b4bed33)
#define CHUM_MIXED_SOAK_EXPECTED_CRC UINT32_C(0x23b00e59)

typedef enum chum_runtime_event {
    CHUM_RUNTIME_EVENT_START = 0,
    CHUM_RUNTIME_EVENT_GRAPHICS,
    CHUM_RUNTIME_EVENT_SAVE,
    CHUM_RUNTIME_EVENT_CONTROLS,
    CHUM_RUNTIME_EVENT_ACCESSIBILITY,
    CHUM_RUNTIME_EVENT_AUDIO,
    CHUM_RUNTIME_EVENT_TERMINAL,
    CHUM_RUNTIME_EVENT_RENDERER,
    CHUM_RUNTIME_EVENT_CLOCK,
    CHUM_RUNTIME_EVENT_SIGNAL,
    CHUM_RUNTIME_EVENT_RECOVERY,
    CHUM_RUNTIME_EVENT_STOP,
    CHUM_RUNTIME_EVENT_ROTATE,
    CHUM_RUNTIME_EVENT_COUNT
} chum_runtime_event;

typedef enum chum_runtime_result {
    CHUM_RUNTIME_RESULT_OK = 0,
    CHUM_RUNTIME_RESULT_DEGRADED,
    CHUM_RUNTIME_RESULT_FAILURE,
    CHUM_RUNTIME_RESULT_COUNT
} chum_runtime_result;

typedef struct chum_runtime_log {
    kilixstate_store store;
    char bytes[CHUM_RUNTIME_LOG_MAX_BYTES + 1u];
    size_t size;
    uint32_t next_sequence;
    bool initialized;
} chum_runtime_log;

typedef struct chum_release_readiness_report {
    uint32_t checks;
    uint32_t updates;
    uint32_t simulated_seconds;
    uint32_t world_updates;
    uint32_t encounter_updates;
    uint32_t matrix_updates;
    uint32_t other_updates;
    uint32_t mode_transitions;
    uint32_t save_roundtrips;
    uint32_t durable_saves;
    uint32_t log_records;
    uint32_t hash;
} chum_release_readiness_report;

bool chum_runtime_log_init(chum_runtime_log *log,
                           const char *base_directory);
bool chum_runtime_log_write(chum_runtime_log *log,
                            chum_runtime_event event,
                            chum_runtime_result result,
                            uint32_t code);
void chum_runtime_log_close(chum_runtime_log *log);

bool chum_release_readiness_test(
    const char *base_directory, uint32_t updates,
    chum_release_readiness_report *report,
    char *error, size_t error_size);
bool chum_mixed_mode_soak_test(
    const char *base_directory,
    chum_mixed_mode_soak_report *report,
    char *error, size_t error_size);

#endif
