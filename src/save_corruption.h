#ifndef CHUMRUNNER_SAVE_CORRUPTION_H
#define CHUMRUNNER_SAVE_CORRUPTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CHUM_SAVE_CORRUPTION_MUTATIONS UINT32_C(65536)
#define CHUM_SAVE_CORRUPTION_LENGTH_CASES UINT32_C(4098)
#define CHUM_SAVE_CORRUPTION_RECORD_HEADER_BYTES UINT32_C(16)
#define CHUM_SAVE_CORRUPTION_RECORD_BYTES UINT32_C(4112)
#define CHUM_SAVE_CORRUPTION_RECORD_BITS UINT32_C(32896)
#define CHUM_SAVE_CORRUPTION_TRUNCATIONS UINT32_C(4112)
#define CHUM_SAVE_CORRUPTION_SEMANTIC_CASES UINT32_C(4)

typedef struct chum_save_corruption_report {
    uint32_t raw_mutations;
    uint32_t raw_accepted;
    uint32_t raw_rejected;
    uint32_t length_cases;
    uint32_t record_bit_flips;
    uint32_t record_truncations;
    uint32_t semantic_records;
    uint32_t oversize_records;
    uint32_t canonical_roundtrips;
    uint32_t hash;
} chum_save_corruption_report;

bool chum_save_corruption_test(
    const char *base_directory,
    chum_save_corruption_report *report,
    char *error, size_t error_size);

#endif
