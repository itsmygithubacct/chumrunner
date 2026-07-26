#include "save_corruption.h"

#include "game.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define SAVE_CORRUPTION_FNV_OFFSET UINT32_C(2166136261)
#define SAVE_CORRUPTION_FNV_PRIME UINT32_C(16777619)
#define SAVE_CORRUPTION_SEED UINT32_C(0x4352554d)

static bool set_error(
    char *error, size_t error_size, const char *message)
{
    if (error && error_size > 0u)
        (void)snprintf(error, error_size, "%s", message);
    return false;
}

static bool set_case_error(
    char *error, size_t error_size, const char *label,
    size_t index, const char *detail)
{
    if (error && error_size > 0u)
        (void)snprintf(
            error, error_size, "%s %zu %s", label, index, detail);
    return false;
}

static bool set_result_error(
    char *error, size_t error_size, const char *label,
    size_t index, kilixstate_result result)
{
    if (error && error_size > 0u)
        (void)snprintf(
            error, error_size, "%s %zu returned %s",
            label, index, kilixstate_result_name(result));
    return false;
}

static bool set_count_error(
    char *error, size_t error_size, const char *label,
    uint32_t count)
{
    if (error && error_size > 0u)
        (void)snprintf(
            error, error_size, "%s accepted %u cases",
            label, count);
    return false;
}

static uint32_t hash_u32(uint32_t hash, uint32_t value)
{
    unsigned int shift;

    for (shift = 0u; shift < 32u; shift += 8u) {
        hash ^= (value >> shift) & UINT32_C(0xff);
        hash *= SAVE_CORRUPTION_FNV_PRIME;
    }
    return hash;
}

static uint32_t next_random(uint32_t *state)
{
    uint32_t value = *state;

    value ^= value << 13u;
    value ^= value >> 17u;
    value ^= value << 5u;
    *state = value;
    return value;
}

static void put_u32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)(value & UINT32_C(0xff));
    bytes[1] = (uint8_t)((value >> 8u) & UINT32_C(0xff));
    bytes[2] = (uint8_t)((value >> 16u) & UINT32_C(0xff));
    bytes[3] = (uint8_t)((value >> 24u) & UINT32_C(0xff));
}

static bool write_file(
    const char *path, const uint8_t *bytes, size_t byte_count)
{
    size_t offset = 0u;
    int descriptor;

    descriptor = open(
        path, O_WRONLY | O_TRUNC | O_CLOEXEC | O_NOFOLLOW);
    if (descriptor < 0) return false;
    while (offset < byte_count) {
        ssize_t written = write(
            descriptor, bytes + offset, byte_count - offset);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) {
            (void)close(descriptor);
            return false;
        }
        offset += (size_t)written;
    }
    return close(descriptor) == 0;
}

static bool read_record(
    const char *path,
    uint8_t record[CHUM_SAVE_CORRUPTION_RECORD_BYTES])
{
    struct stat status;
    size_t offset = 0u;
    int descriptor;

    descriptor = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (descriptor < 0) return false;
    if (fstat(descriptor, &status) != 0 ||
        status.st_size !=
            (off_t)CHUM_SAVE_CORRUPTION_RECORD_BYTES) {
        (void)close(descriptor);
        return false;
    }
    while (offset < (size_t)CHUM_SAVE_CORRUPTION_RECORD_BYTES) {
        ssize_t received = read(
            descriptor, record + offset,
            (size_t)CHUM_SAVE_CORRUPTION_RECORD_BYTES - offset);
        if (received < 0 && errno == EINTR) continue;
        if (received <= 0) {
            (void)close(descriptor);
            return false;
        }
        offset += (size_t)received;
    }
    return close(descriptor) == 0;
}

static bool state_unchanged(
    const game_state *state, const game_state *sentinel)
{
    return memcmp(state, sentinel, sizeof *state) == 0;
}

static bool canonical_state(
    const game_state *state, uint32_t *checksum)
{
    game_state restored;
    uint8_t first[GAME_SAVE_BYTES];
    uint8_t second[GAME_SAVE_BYTES];

    game_init(&restored);
    if (!game_validate(state, NULL, 0u) ||
        game_save_encode(state, first) != GAME_SAVE_BYTES ||
        !game_save_decode(&restored, first, sizeof first) ||
        game_save_encode(&restored, second) != GAME_SAVE_BYTES ||
        memcmp(first, second, sizeof first) != 0)
        return false;
    if (checksum)
        *checksum = kilixstate_crc32(first, sizeof first);
    return true;
}

static bool raw_mutation_test(
    const uint8_t baseline[GAME_SAVE_BYTES],
    const game_state *sentinel,
    chum_save_corruption_report *report,
    uint32_t *hash, char *error, size_t error_size)
{
    uint8_t mutation[GAME_SAVE_BYTES];
    uint32_t random = SAVE_CORRUPTION_SEED;
    uint32_t index;

    for (index = 0u;
         index < CHUM_SAVE_CORRUPTION_MUTATIONS;
         ++index) {
        uint32_t bits[4] = {0u, 0u, 0u, 0u};
        uint32_t bit_count = 1u;
        uint32_t bit;
        uint32_t checksum = 0u;
        game_state destination = *sentinel;
        bool accepted;

        (void)memcpy(mutation, baseline, sizeof mutation);
        bits[0] = index % (GAME_SAVE_BYTES * UINT32_C(8));
        if (index >= GAME_SAVE_BYTES * UINT32_C(8))
            bit_count += UINT32_C(1) + index % UINT32_C(3);
        for (bit = 1u; bit < bit_count; ++bit) {
            bool duplicate;
            do {
                uint32_t prior;
                bits[bit] =
                    next_random(&random) %
                    (GAME_SAVE_BYTES * UINT32_C(8));
                duplicate = false;
                for (prior = 0u; prior < bit; ++prior)
                    if (bits[prior] == bits[bit]) duplicate = true;
            } while (duplicate);
        }
        for (bit = 0u; bit < bit_count; ++bit)
            mutation[bits[bit] / UINT32_C(8)] ^=
                (uint8_t)(UINT32_C(1) <<
                          (bits[bit] % UINT32_C(8)));

        accepted = game_save_decode(
            &destination, mutation, sizeof mutation);
        report->raw_mutations++;
        if (accepted) {
            if (!canonical_state(&destination, &checksum))
                return set_error(
                    error, error_size, "raw mutation is noncanonical");
            report->raw_accepted++;
            report->canonical_roundtrips++;
        } else {
            if (!state_unchanged(&destination, sentinel))
                return set_case_error(
                    error, error_size,
                    "raw mutation", (size_t)index,
                    "changed rejected destination");
            report->raw_rejected++;
        }
        *hash = hash_u32(*hash, index);
        *hash = hash_u32(*hash, accepted ? UINT32_C(1) : 0u);
        *hash = hash_u32(*hash, checksum);
    }
    return true;
}

static bool length_test(
    const uint8_t baseline[GAME_SAVE_BYTES],
    const game_state *sentinel,
    chum_save_corruption_report *report,
    uint32_t *hash, char *error, size_t error_size)
{
    uint8_t extended[GAME_SAVE_BYTES + UINT32_C(1)];
    uint32_t accepted_count = 0u;
    uint32_t length;
    game_state destination = *sentinel;

    (void)memcpy(extended, baseline, GAME_SAVE_BYTES);
    extended[GAME_SAVE_BYTES] = 0u;
    if (game_save_decode(NULL, baseline, GAME_SAVE_BYTES) ||
        game_save_decode(&destination, NULL, GAME_SAVE_BYTES) ||
        !state_unchanged(&destination, sentinel))
        return set_error(
            error, error_size,
            "null raw decode contract differs");

    for (length = 0u;
         length < CHUM_SAVE_CORRUPTION_LENGTH_CASES;
         ++length) {
        uint32_t checksum = 0u;
        bool accepted;

        destination = *sentinel;
        accepted = game_save_decode(
            &destination, extended, (size_t)length);
        report->length_cases++;
        if (accepted) {
            if (length != GAME_SAVE_BYTES ||
                !canonical_state(&destination, &checksum))
                return set_error(
                    error, error_size,
                    "raw length accepted unexpectedly");
            accepted_count++;
            report->canonical_roundtrips++;
        } else if (!state_unchanged(&destination, sentinel)) {
            return set_case_error(
                error, error_size,
                "raw length", (size_t)length,
                "changed rejected destination");
        }
        *hash = hash_u32(*hash, length);
        *hash = hash_u32(*hash, accepted ? UINT32_C(1) : 0u);
        *hash = hash_u32(*hash, checksum);
    }
    if (accepted_count != 1u)
        return set_count_error(
            error, error_size, "raw length sweep", accepted_count);
    return true;
}

static bool rejected_load(
    kilixstate_store *store, const game_state *sentinel,
    kilixstate_result expected, size_t case_index,
    const char *label, char *error, size_t error_size)
{
    game_state destination = *sentinel;
    kilixstate_result result = game_load_store(store, &destination);

    if (result != expected)
        return set_result_error(
            error, error_size, label, case_index, result);
    if (!state_unchanged(&destination, sentinel))
        return set_case_error(
            error, error_size,
            label, case_index, "changed rejected destination");
    return true;
}

static bool durable_test(
    const char *base_directory,
    const game_state *expected,
    const game_state *sentinel,
    chum_save_corruption_report *report,
    uint32_t *hash, char *error, size_t error_size)
{
    uint8_t baseline[CHUM_SAVE_CORRUPTION_RECORD_BYTES];
    uint8_t mutation[CHUM_SAVE_CORRUPTION_RECORD_BYTES + UINT32_C(1)];
    uint8_t expected_payload[GAME_SAVE_BYTES];
    uint8_t loaded_payload[GAME_SAVE_BYTES];
    static const size_t semantic_offsets[
        CHUM_SAVE_CORRUPTION_SEMANTIC_CASES] = {
            0u, 4u, 44u, GAME_SAVE_BYTES - 1u
        };
    char path[KILIXSTATE_PATH_CAPACITY];
    kilixstate_options options;
    kilixstate_store store;
    size_t index;
    bool valid = false;

    kilixstate_options_init(&options);
    options.app_id = GAME_PROFILE.id;
    options.filename = "save-corruption.save";
    options.base_directory = base_directory;
    options.max_payload = GAME_SAVE_BYTES;
    if (kilixstate_store_init(&store, &options) != KILIXSTATE_OK)
        return set_error(
            error, error_size,
            "save-corruption store initialization failed");
    if (game_save_store(&store, expected) != KILIXSTATE_OK ||
        kilixstate_store_path(&store, path, sizeof path) !=
            KILIXSTATE_OK ||
        !read_record(path, baseline)) {
        (void)set_error(
            error, error_size,
            "valid durable baseline could not be created");
        goto cleanup;
    }
    if (memcmp(baseline, "KST1", 4u) != 0 ||
        baseline[4] != 1u || baseline[5] != 0u ||
        baseline[6] != 0u || baseline[7] != 0u) {
        (void)set_error(
            error, error_size,
            "durable record header differs");
        goto cleanup;
    }

    for (index = 0u;
         index < (size_t)CHUM_SAVE_CORRUPTION_RECORD_BITS;
         ++index) {
        (void)memcpy(mutation, baseline, sizeof baseline);
        mutation[index / 8u] ^=
            (uint8_t)(UINT32_C(1) << (index % 8u));
        if (!write_file(path, mutation, sizeof baseline) ||
            !rejected_load(
                &store, sentinel, KILIXSTATE_CORRUPT, index,
                "record bit", error, error_size))
            goto cleanup;
        report->record_bit_flips++;
        *hash = hash_u32(*hash, (uint32_t)index);
        *hash = hash_u32(*hash, (uint32_t)KILIXSTATE_CORRUPT);
    }

    for (index = 0u;
         index < (size_t)CHUM_SAVE_CORRUPTION_TRUNCATIONS;
         ++index) {
        if (!write_file(path, baseline, index) ||
            !rejected_load(
                &store, sentinel, KILIXSTATE_CORRUPT, index,
                "record truncation", error, error_size))
            goto cleanup;
        report->record_truncations++;
        *hash = hash_u32(*hash, (uint32_t)index);
        *hash = hash_u32(*hash, (uint32_t)KILIXSTATE_CORRUPT);
    }

    (void)memcpy(mutation, baseline, sizeof baseline);
    mutation[CHUM_SAVE_CORRUPTION_RECORD_BYTES] = UINT8_C(0xa5);
    if (!write_file(path, mutation, sizeof mutation) ||
        !rejected_load(
            &store, sentinel, KILIXSTATE_TOO_LARGE, 0u,
            "oversize record", error, error_size))
        goto cleanup;
    report->oversize_records++;
    *hash = hash_u32(*hash, (uint32_t)KILIXSTATE_TOO_LARGE);

    for (index = 0u;
         index < (size_t)CHUM_SAVE_CORRUPTION_SEMANTIC_CASES;
         ++index) {
        uint8_t *payload;
        uint32_t checksum;

        (void)memcpy(mutation, baseline, sizeof baseline);
        payload =
            mutation + CHUM_SAVE_CORRUPTION_RECORD_HEADER_BYTES;
        if (index == 0u) {
            payload[semantic_offsets[index]] ^= UINT8_C(1);
        } else if (index == 1u || index == 2u) {
            (void)memset(
                payload + semantic_offsets[index], 0xff, 4u);
        } else {
            payload[semantic_offsets[index]] = UINT8_C(1);
        }
        checksum = kilixstate_crc32(payload, GAME_SAVE_BYTES);
        put_u32(mutation + 12u, checksum);
        if (!write_file(path, mutation, sizeof baseline) ||
            !rejected_load(
                &store, sentinel, KILIXSTATE_CORRUPT, index,
                "semantic record", error, error_size))
            goto cleanup;
        report->semantic_records++;
        *hash = hash_u32(*hash, (uint32_t)index);
        *hash = hash_u32(*hash, checksum);
    }

    {
        game_state loaded = *sentinel;

        if (!write_file(path, baseline, sizeof baseline) ||
            game_load_store(&store, &loaded) != KILIXSTATE_OK ||
            game_save_encode(expected, expected_payload) !=
                GAME_SAVE_BYTES ||
            game_save_encode(&loaded, loaded_payload) !=
                GAME_SAVE_BYTES ||
            memcmp(
                expected_payload, loaded_payload,
                sizeof expected_payload) != 0 ||
            !canonical_state(&loaded, NULL)) {
            (void)set_error(
                error, error_size,
                "valid durable record did not recover exactly");
            goto cleanup;
        }
        report->canonical_roundtrips++;
    }
    *hash = hash_u32(
        *hash, kilixstate_crc32(baseline, sizeof baseline));
    valid = true;

cleanup:
    kilixstate_store_close(&store);
    return valid;
}

bool chum_save_corruption_test(
    const char *base_directory,
    chum_save_corruption_report *report,
    char *error, size_t error_size)
{
    game_state expected;
    game_state sentinel;
    uint8_t baseline[GAME_SAVE_BYTES];
    uint32_t hash = SAVE_CORRUPTION_FNV_OFFSET;

    if (error && error_size > 0u) error[0] = '\0';
    if (!base_directory || base_directory[0] != '/' || !report)
        return set_error(
            error, error_size,
            "save-corruption requires an absolute directory and report");
    (void)memset(report, 0, sizeof *report);

    game_init(&expected);
    expected.credits = 314;
    expected.reputation = 7;
    expected.mission_stage = 2;
    expected.contact_mask = UINT32_C(1);
    expected.steps = UINT32_C(42);
    expected.crew[CHUM_ROLE_DECKER].hp = 61;
    expected.crew[CHUM_ROLE_DECKER].edge = 2;
    game_init(&sentinel);
    sentinel.credits = 911;
    sentinel.reputation = 3;
    sentinel.steps = UINT32_C(0x13579bdf);
    if (game_save_encode(&expected, baseline) != GAME_SAVE_BYTES ||
        !game_validate(&sentinel, NULL, 0u))
        return set_error(
            error, error_size,
            "save-corruption fixtures are invalid");

    if (!raw_mutation_test(
            baseline, &sentinel, report, &hash,
            error, error_size) ||
        !length_test(
            baseline, &sentinel, report, &hash,
            error, error_size) ||
        !durable_test(
            base_directory, &expected, &sentinel,
            report, &hash, error, error_size))
        return false;

    if (report->raw_mutations !=
            CHUM_SAVE_CORRUPTION_MUTATIONS ||
        report->raw_accepted + report->raw_rejected !=
            CHUM_SAVE_CORRUPTION_MUTATIONS ||
        report->length_cases !=
            CHUM_SAVE_CORRUPTION_LENGTH_CASES ||
        report->record_bit_flips !=
            CHUM_SAVE_CORRUPTION_RECORD_BITS ||
        report->record_truncations !=
            CHUM_SAVE_CORRUPTION_TRUNCATIONS ||
        report->semantic_records !=
            CHUM_SAVE_CORRUPTION_SEMANTIC_CASES ||
        report->oversize_records != 1u)
        return set_error(
            error, error_size,
            "save-corruption coverage totals differ");
    report->hash = hash;
    return true;
}
