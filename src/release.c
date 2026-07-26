#include "release.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define CHUM_RELEASE_CHECK_WRITABLE UINT32_C(0x01)
#define CHUM_RELEASE_CHECK_LOGGING UINT32_C(0x02)
#define CHUM_RELEASE_CHECK_RECOVERY UINT32_C(0x04)
#define CHUM_RELEASE_CHECK_SIGNAL UINT32_C(0x08)
#define CHUM_RELEASE_CHECK_SOAK UINT32_C(0x10)
#define CHUM_RELEASE_CHECK_ROUNDTRIP UINT32_C(0x20)
#define CHUM_RELEASE_CHECK_ALL UINT32_C(0x3f)

static const char *const RUNTIME_EVENT_NAMES[
    CHUM_RUNTIME_EVENT_COUNT] = {
    "start",
    "graphics",
    "save",
    "controls",
    "accessibility",
    "audio",
    "terminal",
    "renderer",
    "clock",
    "signal",
    "recovery",
    "stop",
    "rotate"
};

static const char *const RUNTIME_RESULT_NAMES[
    CHUM_RUNTIME_RESULT_COUNT] = {
    "ok",
    "degraded",
    "failure"
};

static bool release_fail(char *error, size_t error_size,
                         const char *message)
{
    if (error && error_size > 0u)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

static bool runtime_name_known(const char *name,
                               const char *const *names,
                               size_t count)
{
    size_t index;
    if (!name) return false;
    for (index = 0u; index < count; ++index)
        if (strcmp(name, names[index]) == 0) return true;
    return false;
}

static bool runtime_log_validate(const char *bytes, size_t size,
                                 uint32_t *last_sequence,
                                 uint32_t *record_count)
{
    size_t offset = 0u;
    uint32_t previous = 0u;
    uint32_t records = 0u;

    if ((!bytes && size != 0u) || size > CHUM_RUNTIME_LOG_MAX_BYTES)
        return false;
    while (offset < size) {
        char event[24];
        char result[16];
        uint32_t sequence;
        uint32_t code;
        uint32_t campaign;
        uint32_t save_version;
        int consumed = 0;
        const char *newline =
            memchr(bytes + offset, '\n', size - offset);
        size_t line_size;
        size_t index;

        if (!newline) return false;
        line_size = (size_t)(newline - (bytes + offset));
        if (line_size == 0u || line_size > 160u) return false;
        for (index = 0u; index < line_size; ++index) {
            unsigned char byte =
                (unsigned char)bytes[offset + index];
            if (byte < 0x20u || byte > 0x7eu) return false;
        }
        if (sscanf(
                bytes + offset,
                "CHUM1 seq=%" SCNu32
                " event=%23[a-z] result=%15[a-z]"
                " code=%" SCNu32 " campaign=%" SCNx32
                " save=%" SCNu32 "%n",
                &sequence, event, result, &code, &campaign,
                &save_version, &consumed) != 6 ||
            consumed < 0 || (size_t)consumed != line_size ||
            sequence == 0u ||
            (records > 0u &&
             sequence != previous + UINT32_C(1)) ||
            !runtime_name_known(
                event, RUNTIME_EVENT_NAMES,
                CHUM_RUNTIME_EVENT_COUNT) ||
            !runtime_name_known(
                result, RUNTIME_RESULT_NAMES,
                CHUM_RUNTIME_RESULT_COUNT) ||
            campaign != GAME_EXPECTED_CAMPAIGN_CRC ||
            save_version != CHUM_RELEASE_SAVE_VERSION)
            return false;
        previous = sequence;
        records++;
        offset += line_size + 1u;
    }
    if (last_sequence) *last_sequence = previous;
    if (record_count) *record_count = records;
    return true;
}

static bool runtime_log_append(
    chum_runtime_log *log, chum_runtime_event event,
    chum_runtime_result result, uint32_t code)
{
    int length;

    if (!log || event < CHUM_RUNTIME_EVENT_START ||
        event >= CHUM_RUNTIME_EVENT_COUNT ||
        result < CHUM_RUNTIME_RESULT_OK ||
        result >= CHUM_RUNTIME_RESULT_COUNT ||
        log->next_sequence == 0u)
        return false;
    length = snprintf(
        log->bytes + log->size,
        sizeof log->bytes - log->size,
        "CHUM1 seq=%" PRIu32 " event=%s result=%s"
        " code=%" PRIu32 " campaign=%08" PRIx32
        " save=%u\n",
        log->next_sequence, RUNTIME_EVENT_NAMES[event],
        RUNTIME_RESULT_NAMES[result], code,
        GAME_EXPECTED_CAMPAIGN_CRC,
        (unsigned int)CHUM_RELEASE_SAVE_VERSION);
    if (length < 0 ||
        (size_t)length >= sizeof log->bytes - log->size)
        return false;
    log->size += (size_t)length;
    log->next_sequence++;
    return true;
}

bool chum_runtime_log_init(chum_runtime_log *log,
                           const char *base_directory)
{
    kilixstate_options options;
    kilixstate_result result;
    size_t loaded = 0u;
    uint32_t last_sequence = 0u;
    bool recovered = false;
    uint32_t recovery_code = 0u;

    if (!log) return false;
    (void)memset(log, 0, sizeof *log);
    log->store.directory_fd = -1;
    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "runtime.log";
    options.base_directory = base_directory;
    options.max_payload = CHUM_RUNTIME_LOG_MAX_BYTES;
    options.format = KILIXSTATE_FORMAT_RAW;
    result = kilixstate_store_init(&log->store, &options);
    if (result != KILIXSTATE_OK) return false;
    result = kilixstate_load(
        &log->store, log->bytes, CHUM_RUNTIME_LOG_MAX_BYTES,
        &loaded);
    if (result == KILIXSTATE_OK) {
        if (!runtime_log_validate(
                log->bytes, loaded, &last_sequence, NULL) ||
            last_sequence == UINT32_MAX) {
            recovered = true;
            recovery_code = (uint32_t)KILIXSTATE_CORRUPT;
            loaded = 0u;
            last_sequence = 0u;
        }
    } else if (result != KILIXSTATE_NOT_FOUND) {
        recovered = true;
        recovery_code = (uint32_t)result;
        loaded = 0u;
        last_sequence = 0u;
    }
    log->size = loaded;
    log->bytes[loaded] = '\0';
    log->next_sequence = last_sequence + UINT32_C(1);
    log->initialized = true;
    if (recovered &&
        !chum_runtime_log_write(
            log, CHUM_RUNTIME_EVENT_RECOVERY,
            CHUM_RUNTIME_RESULT_OK, recovery_code)) {
        chum_runtime_log_close(log);
        return false;
    }
    return true;
}

bool chum_runtime_log_write(chum_runtime_log *log,
                            chum_runtime_event event,
                            chum_runtime_result result,
                            uint32_t code)
{
    char line[192];
    int required;

    if (!log || !log->initialized) return false;
    required = snprintf(
        line, sizeof line,
        "CHUM1 seq=%" PRIu32 " event=%s result=%s"
        " code=%" PRIu32 " campaign=%08" PRIx32
        " save=%u\n",
        log->next_sequence,
        event >= CHUM_RUNTIME_EVENT_START &&
            event < CHUM_RUNTIME_EVENT_COUNT ?
            RUNTIME_EVENT_NAMES[event] : "",
        result >= CHUM_RUNTIME_RESULT_OK &&
            result < CHUM_RUNTIME_RESULT_COUNT ?
            RUNTIME_RESULT_NAMES[result] : "",
        code, GAME_EXPECTED_CAMPAIGN_CRC,
        (unsigned int)CHUM_RELEASE_SAVE_VERSION);
    if (required < 0 || (size_t)required >= sizeof line ||
        event < CHUM_RUNTIME_EVENT_START ||
        event >= CHUM_RUNTIME_EVENT_COUNT ||
        result < CHUM_RUNTIME_RESULT_OK ||
        result >= CHUM_RUNTIME_RESULT_COUNT)
        return false;
    if ((size_t)required >
        CHUM_RUNTIME_LOG_MAX_BYTES - log->size) {
        log->size = 0u;
        log->bytes[0] = '\0';
        log->next_sequence = 1u;
        if (!runtime_log_append(
                log, CHUM_RUNTIME_EVENT_ROTATE,
                CHUM_RUNTIME_RESULT_OK, 0u))
            return false;
    }
    if (!runtime_log_append(log, event, result, code))
        return false;
    return kilixstate_save(
               &log->store, log->bytes, log->size) ==
           KILIXSTATE_OK;
}

void chum_runtime_log_close(chum_runtime_log *log)
{
    if (!log) return;
    if (log->store.initialized)
        kilixstate_store_close(&log->store);
    log->initialized = false;
}

static bool init_recovery_store(kilixstate_store *store,
                                const char *base_directory)
{
    kilixstate_options options;

    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "release-recovery.save";
    options.base_directory = base_directory;
    options.max_payload = GAME_SAVE_BYTES;
    return kilixstate_store_init(store, &options) == KILIXSTATE_OK;
}

static bool path_mode_is(const char *path, mode_t expected,
                         bool directory)
{
    struct stat status;

    if (!path || stat(path, &status) != 0) return false;
    if (directory ? !S_ISDIR(status.st_mode) :
                    !S_ISREG(status.st_mode))
        return false;
    return (status.st_mode & (mode_t)0777) == expected;
}

static bool store_paths(
    const kilixstate_store *store, char *file_path, size_t file_size,
    char *directory_path, size_t directory_size)
{
    char *slash;
    size_t length;

    if (!store || !file_path || !directory_path ||
        kilixstate_store_path(store, file_path, file_size) !=
            KILIXSTATE_OK)
        return false;
    slash = strrchr(file_path, '/');
    if (!slash) return false;
    length = (size_t)(slash - file_path);
    if (length == 0u || length >= directory_size) return false;
    (void)memcpy(directory_path, file_path, length);
    directory_path[length] = '\0';
    return true;
}

static bool write_all(int descriptor, const uint8_t *bytes,
                      size_t size)
{
    size_t offset = 0u;

    while (offset < size) {
        ssize_t written =
            write(descriptor, bytes + offset, size - offset);
        if (written > 0) {
            offset += (size_t)written;
        } else if (written < 0 && errno == EINTR) {
            continue;
        } else {
            return false;
        }
    }
    return true;
}

static bool state_bytes_equal(const game_state *first,
                              const game_state *second)
{
    uint8_t first_bytes[GAME_SAVE_BYTES];
    uint8_t second_bytes[GAME_SAVE_BYTES];

    return first && second &&
           game_save_encode(first, first_bytes) == GAME_SAVE_BYTES &&
           game_save_encode(second, second_bytes) == GAME_SAVE_BYTES &&
           memcmp(first_bytes, second_bytes, GAME_SAVE_BYTES) == 0;
}

static bool roundtrip_state(game_state *game)
{
    uint8_t before[GAME_SAVE_BYTES];
    uint8_t after[GAME_SAVE_BYTES];
    game_state restored;

    if (!game ||
        game_save_encode(game, before) != GAME_SAVE_BYTES)
        return false;
    game_init(&restored);
    if (!game_save_decode(&restored, before, sizeof before) ||
        game_save_encode(&restored, after) != GAME_SAVE_BYTES ||
        memcmp(before, after, sizeof before) != 0)
        return false;
    *game = restored;
    return true;
}

static void put_u32(uint8_t *bytes, size_t offset, uint32_t value)
{
    bytes[offset] = (uint8_t)(value & UINT32_C(0xff));
    bytes[offset + 1u] =
        (uint8_t)((value >> 8) & UINT32_C(0xff));
    bytes[offset + 2u] =
        (uint8_t)((value >> 16) & UINT32_C(0xff));
    bytes[offset + 3u] =
        (uint8_t)((value >> 24) & UINT32_C(0xff));
}

static uint32_t release_report_hash(
    const game_state *game,
    const chum_release_readiness_report *report)
{
    uint8_t bytes[GAME_SAVE_BYTES + 44u];
    size_t offset = GAME_SAVE_BYTES;

    if (!game || !report ||
        game_save_encode(game, bytes) != GAME_SAVE_BYTES)
        return 0u;
    put_u32(bytes, offset, report->checks);
    offset += 4u;
    put_u32(bytes, offset, report->updates);
    offset += 4u;
    put_u32(bytes, offset, report->simulated_seconds);
    offset += 4u;
    put_u32(bytes, offset, report->world_updates);
    offset += 4u;
    put_u32(bytes, offset, report->encounter_updates);
    offset += 4u;
    put_u32(bytes, offset, report->matrix_updates);
    offset += 4u;
    put_u32(bytes, offset, report->other_updates);
    offset += 4u;
    put_u32(bytes, offset, report->mode_transitions);
    offset += 4u;
    put_u32(bytes, offset, report->save_roundtrips);
    offset += 4u;
    put_u32(bytes, offset, report->durable_saves);
    offset += 4u;
    put_u32(bytes, offset, report->log_records);
    offset += 4u;
    return kilixstate_crc32(bytes, offset);
}

bool chum_release_readiness_test(
    const char *base_directory, uint32_t updates,
    chum_release_readiness_report *report,
    char *error, size_t error_size)
{
    static const char orphan_name[] =
        ".kilixstate.0000000000000000.tmp";
    chum_release_readiness_report measured = {0};
    chum_runtime_log runtime_log;
    kilixstate_store recovery_store;
    kilix_game_signal_scope signals = {0};
    game_state saved;
    game_state loaded;
    game_state soak;
    uint8_t saved_bytes[GAME_SAVE_BYTES];
    char save_path[KILIXSTATE_PATH_CAPACITY];
    char log_path[KILIXSTATE_PATH_CAPACITY];
    char directory_path[KILIXSTATE_PATH_CAPACITY];
    char log_directory[KILIXSTATE_PATH_CAPACITY];
    char orphan_path[KILIXSTATE_PATH_CAPACITY];
    uint32_t roundtrip_stride;
    uint32_t durable_stride;
    uint32_t index;
    size_t log_size = 0u;
    uint32_t log_count = 0u;
    int path_length;
    int orphan_fd = -1;
    bool signal_installed = false;
    bool log_ready = false;
    bool store_ready = false;
    bool orphan_created = false;
    bool ok = false;
    uint32_t expected_hash = 0u;

    (void)memset(&runtime_log, 0, sizeof runtime_log);
    (void)memset(&recovery_store, 0, sizeof recovery_store);
    recovery_store.directory_fd = -1;
    if (error && error_size > 0u) error[0] = '\0';
    if (!base_directory || base_directory[0] != '/' ||
        updates < UINT32_C(1000) ||
        updates % CHUM_RELEASE_UPDATE_HZ != 0u)
        return release_fail(
            error, error_size,
            "release test requires an absolute directory and whole seconds");
    if (!chum_runtime_log_init(&runtime_log, base_directory))
        return release_fail(
            error, error_size, "runtime log initialization failed");
    log_ready = true;
    if (!chum_runtime_log_write(
            &runtime_log, CHUM_RUNTIME_EVENT_START,
            CHUM_RUNTIME_RESULT_OK, 0u))
        goto cleanup;
    measured.log_records++;
    if (!init_recovery_store(&recovery_store, base_directory))
        goto cleanup;
    store_ready = true;

    game_init(&saved);
    saved.credits = 314;
    saved.reputation = 7;
    saved.steps = 42u;
    if (game_save_encode(&saved, saved_bytes) != GAME_SAVE_BYTES ||
        game_save_store(&recovery_store, &saved) != KILIXSTATE_OK ||
        !store_paths(
            &recovery_store, save_path, sizeof save_path,
            directory_path, sizeof directory_path) ||
        !store_paths(
            &runtime_log.store, log_path, sizeof log_path,
            log_directory, sizeof log_directory) ||
        strcmp(directory_path, log_directory) != 0 ||
        !path_mode_is(directory_path, (mode_t)0700, true) ||
        !path_mode_is(save_path, (mode_t)0600, false) ||
        !path_mode_is(log_path, (mode_t)0600, false))
        goto cleanup;
    measured.checks |= CHUM_RELEASE_CHECK_WRITABLE;

    path_length = snprintf(
        orphan_path, sizeof orphan_path, "%s/%s",
        directory_path, orphan_name);
    if (path_length < 0 ||
        (size_t)path_length >= sizeof orphan_path)
        goto cleanup;
    orphan_fd = open(
        orphan_path,
        O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW,
        0600);
    if (orphan_fd < 0 ||
        !write_all(orphan_fd, saved_bytes, 37u) ||
        close(orphan_fd) != 0)
        goto cleanup;
    orphan_fd = -1;
    orphan_created = true;
    game_init(&loaded);
    if (game_load_store(&recovery_store, &loaded) != KILIXSTATE_OK ||
        !state_bytes_equal(&saved, &loaded))
        goto cleanup;
    measured.checks |= CHUM_RELEASE_CHECK_RECOVERY;
    if (!chum_runtime_log_write(
            &runtime_log, CHUM_RUNTIME_EVENT_RECOVERY,
            CHUM_RUNTIME_RESULT_OK, 1u))
        goto cleanup;
    measured.log_records++;

    if (!kilix_game_signals_install(&signals)) goto cleanup;
    signal_installed = true;
    if (raise(SIGTERM) != 0 ||
        !kilix_game_signals_requested(&signals) ||
        kilix_game_signals_number(&signals) != SIGTERM)
        goto cleanup;
    kilix_game_signals_restore(&signals);
    signal_installed = false;
    if (game_save_store(&recovery_store, &loaded) != KILIXSTATE_OK)
        goto cleanup;
    game_init(&saved);
    if (game_load_store(&recovery_store, &saved) != KILIXSTATE_OK ||
        !state_bytes_equal(&saved, &loaded))
        goto cleanup;
    measured.checks |= CHUM_RELEASE_CHECK_SIGNAL;
    if (!chum_runtime_log_write(
            &runtime_log, CHUM_RUNTIME_EVENT_SIGNAL,
            CHUM_RUNTIME_RESULT_OK, (uint32_t)SIGTERM))
        goto cleanup;
    measured.log_records++;

    game_init(&soak);
    roundtrip_stride = updates / UINT32_C(4);
    if (roundtrip_stride == 0u) roundtrip_stride = 1u;
    durable_stride = updates / UINT32_C(2);
    if (durable_stride == 0u) durable_stride = 1u;
    for (index = 0u; index < updates; ++index) {
        game_mode before = soak.mode;

        game_autopilot(&soak);
        if (soak.mode != before) measured.mode_transitions++;
        switch (soak.mode) {
        case GAME_MODE_WORLD:
            measured.world_updates++;
            break;
        case GAME_MODE_ENCOUNTER:
            measured.encounter_updates++;
            break;
        case GAME_MODE_MATRIX:
            measured.matrix_updates++;
            break;
        default:
            measured.other_updates++;
            break;
        }
        game_update(&soak);
        if (!game_validate(&soak, error, error_size)) goto cleanup;
        if ((index + UINT32_C(1)) % roundtrip_stride == 0u ||
            index + UINT32_C(1) == updates) {
            if (!roundtrip_state(&soak)) goto cleanup;
            measured.save_roundtrips++;
        }
        if ((index + UINT32_C(1)) % durable_stride == 0u ||
            index + UINT32_C(1) == updates) {
            if (game_save_store(&recovery_store, &soak) !=
                    KILIXSTATE_OK)
                goto cleanup;
            game_init(&loaded);
            if (game_load_store(&recovery_store, &loaded) !=
                    KILIXSTATE_OK ||
                !state_bytes_equal(&soak, &loaded))
                goto cleanup;
            soak = loaded;
            measured.durable_saves++;
        }
    }
    measured.updates = updates;
    measured.simulated_seconds = updates / CHUM_RELEASE_UPDATE_HZ;
    if (measured.world_updates == 0u ||
        measured.encounter_updates == 0u ||
        measured.world_updates + measured.encounter_updates +
            measured.matrix_updates + measured.other_updates != updates ||
        measured.mode_transitions == 0u)
        goto cleanup;
    measured.checks |= CHUM_RELEASE_CHECK_SOAK;
    if (measured.save_roundtrips != 4u ||
        measured.durable_saves != 2u)
        goto cleanup;
    measured.checks |= CHUM_RELEASE_CHECK_ROUNDTRIP;

    if (!chum_runtime_log_write(
            &runtime_log, CHUM_RUNTIME_EVENT_STOP,
            CHUM_RUNTIME_RESULT_OK, updates))
        goto cleanup;
    measured.log_records++;
    if (kilixstate_load(
            &runtime_log.store, runtime_log.bytes,
            CHUM_RUNTIME_LOG_MAX_BYTES, &log_size) != KILIXSTATE_OK ||
        !runtime_log_validate(
            runtime_log.bytes, log_size, NULL, &log_count) ||
        log_count < measured.log_records ||
        !path_mode_is(log_path, (mode_t)0600, false))
        goto cleanup;
    measured.checks |= CHUM_RELEASE_CHECK_LOGGING;
    if (measured.checks != CHUM_RELEASE_CHECK_ALL) goto cleanup;
    measured.hash = release_report_hash(&soak, &measured);
    if (updates == CHUM_RELEASE_QUICK_UPDATES)
        expected_hash = CHUM_RELEASE_QUICK_EXPECTED_CRC;
    if (expected_hash != 0u && measured.hash != expected_hash)
        goto cleanup;
    if (report) *report = measured;
    if (error && error_size > 0u) error[0] = '\0';
    ok = true;

cleanup:
    if (orphan_fd >= 0) (void)close(orphan_fd);
    if (orphan_created) (void)unlink(orphan_path);
    if (signal_installed) kilix_game_signals_restore(&signals);
    if (store_ready) kilixstate_store_close(&recovery_store);
    if (log_ready) chum_runtime_log_close(&runtime_log);
    if (!ok && (!error || error_size == 0u || error[0] == '\0'))
        (void)release_fail(
            error, error_size, "release readiness check failed");
    return ok;
}

static bool init_mixed_soak_store(
    kilixstate_store *store, const char *base_directory)
{
    kilixstate_options options;

    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "mixed-mode-soak.save";
    options.base_directory = base_directory;
    options.max_payload = GAME_SAVE_BYTES;
    return kilixstate_store_init(store, &options) == KILIXSTATE_OK;
}

static uint32_t mixed_soak_report_hash(
    const game_state *game,
    const chum_mixed_mode_soak_report *report)
{
    uint8_t bytes[GAME_SAVE_BYTES + 68u];
    size_t offset = GAME_SAVE_BYTES;

    if (!game || !report ||
        game_save_encode(game, bytes) != GAME_SAVE_BYTES)
        return 0u;
#define PUT_SOAK_FIELD(field)                  \
    do {                                       \
        put_u32(bytes, offset, report->field); \
        offset += 4u;                          \
    } while (0)
    PUT_SOAK_FIELD(updates);
    PUT_SOAK_FIELD(simulated_seconds);
    PUT_SOAK_FIELD(invariant_samples);
    PUT_SOAK_FIELD(world_updates);
    PUT_SOAK_FIELD(encounter_updates);
    PUT_SOAK_FIELD(matrix_updates);
    PUT_SOAK_FIELD(mode_transitions);
    PUT_SOAK_FIELD(physical_sessions);
    PUT_SOAK_FIELD(matrix_sessions);
    PUT_SOAK_FIELD(quarter_segments);
    PUT_SOAK_FIELD(boundary_modes);
    PUT_SOAK_FIELD(boundary_updates);
    PUT_SOAK_FIELD(boundary_roundtrips);
    PUT_SOAK_FIELD(phase_mask);
    PUT_SOAK_FIELD(campaign_hours);
    PUT_SOAK_FIELD(codec_roundtrips);
    PUT_SOAK_FIELD(durable_saves);
#undef PUT_SOAK_FIELD
    return kilixstate_crc32(bytes, offset);
}

bool chum_mixed_mode_soak_test(
    const char *base_directory,
    chum_mixed_mode_soak_report *report,
    char *error, size_t error_size)
{
    chum_mixed_mode_soak_report measured = {0};
    kilixstate_store store;
    game_state game;
    game_state loaded;
    char save_path[KILIXSTATE_PATH_CAPACITY];
    char directory_path[KILIXSTATE_PATH_CAPACITY];
    uint32_t quarter;
    int initial_hour;
    bool store_ready = false;
    bool ok = false;

    (void)memset(&store, 0, sizeof store);
    store.directory_fd = -1;
    if (error && error_size > 0u) error[0] = '\0';
    if (!base_directory || base_directory[0] != '/')
        return release_fail(
            error, error_size,
            "mixed-mode soak requires an absolute directory");
    if (!init_mixed_soak_store(&store, base_directory))
        return release_fail(
            error, error_size,
            "mixed-mode soak store initialization failed");
    store_ready = true;
    if (!game_mixed_mode_soak_init(
            &game, &measured, error, error_size))
        goto cleanup;
    initial_hour = game.campaign_hour;
    for (quarter = 0u;
         quarter < GAME_MIXED_SOAK_QUARTERS; ++quarter) {
        if (!game_mixed_mode_soak_quarter(
                &game, quarter, &measured,
                error, error_size) ||
            !roundtrip_state(&game))
            goto cleanup;
        measured.codec_roundtrips++;
        if ((quarter + UINT32_C(1)) % UINT32_C(4) == 0u) {
            if (game_save_store(&store, &game) != KILIXSTATE_OK)
                goto cleanup;
            game_init(&loaded);
            if (game_load_store(&store, &loaded) != KILIXSTATE_OK ||
                !state_bytes_equal(&game, &loaded))
                goto cleanup;
            game = loaded;
            measured.durable_saves++;
        }
    }
    if (!store_paths(
            &store, save_path, sizeof save_path,
            directory_path, sizeof directory_path) ||
        !path_mode_is(directory_path, (mode_t)0700, true) ||
        !path_mode_is(save_path, (mode_t)0600, false) ||
        game.campaign_hour != initial_hour + 24 ||
        measured.updates != UINT32_C(2592000) ||
        measured.simulated_seconds != UINT32_C(86400) ||
        measured.invariant_samples != UINT32_C(86400) ||
        measured.world_updates != UINT32_C(1296000) ||
        measured.encounter_updates != UINT32_C(648000) ||
        measured.matrix_updates != UINT32_C(648000) ||
        measured.mode_transitions != UINT32_C(96) ||
        measured.physical_sessions != UINT32_C(24) ||
        measured.matrix_sessions != UINT32_C(24) ||
        measured.quarter_segments != GAME_MIXED_SOAK_QUARTERS ||
        measured.boundary_modes != UINT32_C(13) ||
        measured.boundary_updates != UINT32_C(1560) ||
        measured.boundary_roundtrips != UINT32_C(13) ||
        measured.phase_mask != UINT32_C(0x0f) ||
        measured.campaign_hours != UINT32_C(24) ||
        measured.codec_roundtrips != GAME_MIXED_SOAK_QUARTERS ||
        measured.durable_saves != UINT32_C(24))
        goto cleanup;
    measured.hash = mixed_soak_report_hash(&game, &measured);
    if (CHUM_MIXED_SOAK_EXPECTED_CRC != 0u &&
        measured.hash != CHUM_MIXED_SOAK_EXPECTED_CRC)
        goto cleanup;
    if (report) *report = measured;
    if (error && error_size > 0u) error[0] = '\0';
    ok = true;

cleanup:
    if (store_ready) kilixstate_store_close(&store);
    if (!ok && (!error || error_size == 0u || error[0] == '\0'))
        (void)release_fail(
            error, error_size, "mixed-mode soak check failed");
    return ok;
}
