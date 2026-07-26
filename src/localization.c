#include "localization.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef enum game_l10n_entry_kind {
    GAME_L10N_ENTRY_TEXT = 0,
    GAME_L10N_ENTRY_FORMAT = 1,
    GAME_L10N_ENTRY_PLURAL = 2
} game_l10n_entry_kind;

typedef struct game_l10n_generated_entry {
    const char *id;
    game_l10n_entry_kind kind;
    const char *source;
    const char *pseudo;
    const char *one;
    const char *pseudo_one;
    const char *other;
    const char *pseudo_other;
    int max_columns;
} game_l10n_generated_entry;

#include "localization_generated.h"

#define GAME_L10N_DYNAMIC_BUFFERS 32
#define GAME_L10N_DYNAMIC_BYTES 512

static game_locale current_locale = GAME_LOCALE_EN_US;
static game_l10n_diagnostics diagnostics;
static char dynamic_buffers[GAME_L10N_DYNAMIC_BUFFERS][GAME_L10N_DYNAMIC_BYTES];
static size_t dynamic_buffer_cursor;

static const game_l10n_generated_entry *find_id(const char *id)
{
    size_t index;
    if (!id) return NULL;
    for (index = 0u; index < GAME_L10N_GENERATED_ENTRY_COUNT; ++index)
        if (strcmp(game_l10n_generated_entries[index].id, id) == 0)
            return &game_l10n_generated_entries[index];
    return NULL;
}

static const game_l10n_generated_entry *find_source(const char *source)
{
    size_t index;
    if (!source) return NULL;
    for (index = 0u; index < GAME_L10N_GENERATED_ENTRY_COUNT; ++index) {
        const game_l10n_generated_entry *entry =
            &game_l10n_generated_entries[index];
        if (entry->source && strcmp(entry->source, source) == 0)
            return entry;
    }
    return NULL;
}

bool game_l10n_supported_text(const char *text)
{
    const unsigned char *cursor = (const unsigned char *)text;
    if (!cursor) return false;
    while (*cursor) {
        if (*cursor < 32u || *cursor > 126u) return false;
        cursor++;
    }
    return true;
}

static void note_glyphs(const char *text)
{
    const unsigned char *cursor = (const unsigned char *)text;
    if (!cursor) return;
    while (*cursor) {
        if (*cursor < 32u || *cursor > 126u)
            diagnostics.unsupported_glyphs++;
        cursor++;
    }
}

static bool looks_pseudolocalized(const char *text)
{
    size_t length;
    if (!text) return false;
    length = strlen(text);
    return length >= 2u && text[0] == '[' && text[length - 1u] == ']';
}

static const char *dynamic_pseudo(const char *source)
{
    char *output;
    size_t source_length;
    size_t target;
    size_t expansion_room;
    size_t letter_count = 0u;
    size_t expansion_accumulator = 0u;
    size_t source_index;
    size_t output_index = 0u;
    if (!source) return "";
    if (looks_pseudolocalized(source)) return source;
    output = dynamic_buffers[
        dynamic_buffer_cursor++ % GAME_L10N_DYNAMIC_BUFFERS];
    source_length = strlen(source);
    target = source_length + (source_length + 3u) / 4u + 2u;
    if (target >= GAME_L10N_DYNAMIC_BYTES)
        target = GAME_L10N_DYNAMIC_BYTES - 1u;
    expansion_room =
        target > source_length + 2u ? target - source_length - 2u : 0u;
    for (source_index = 0u; source[source_index] != '\0'; ++source_index)
        if ((source[source_index] >= 'A' && source[source_index] <= 'Z') ||
            (source[source_index] >= 'a' && source[source_index] <= 'z'))
            letter_count++;
    output[output_index++] = '[';
    for (source_index = 0u;
         source[source_index] != '\0' &&
         output_index + 2u < GAME_L10N_DYNAMIC_BYTES;
         ++source_index) {
        char character = source[source_index];
        switch (character) {
        case 'A':
        case 'a': character = '@'; break;
        case 'E':
        case 'e': character = '3'; break;
        case 'I':
        case 'i': character = '!'; break;
        case 'O':
        case 'o': character = '0'; break;
        case 'U': character = 'V'; break;
        case 'u': character = 'v'; break;
        default: break;
        }
        output[output_index++] = character;
        if ((source[source_index] >= 'A' &&
             source[source_index] <= 'Z') ||
            (source[source_index] >= 'a' &&
             source[source_index] <= 'z')) {
            expansion_accumulator += expansion_room;
            if (letter_count > 0u &&
                expansion_accumulator >= letter_count &&
                output_index + 2u < GAME_L10N_DYNAMIC_BYTES) {
                output[output_index++] = '~';
                expansion_accumulator -= letter_count;
            }
        }
    }
    output[output_index++] = ']';
    output[output_index] = '\0';
    diagnostics.dynamic_fallbacks++;
    note_glyphs(output);
    return output;
}

const char *game_l10n_locale_name(void)
{
    return current_locale == GAME_LOCALE_QPS_PLOC ? "qps-ploc" : "en-US";
}

bool game_l10n_set_locale_name(const char *name)
{
    if (!name || strcmp(name, "en-US") == 0) {
        current_locale = GAME_LOCALE_EN_US;
        return true;
    }
    if (strcmp(name, "qps-ploc") == 0) {
        current_locale = GAME_LOCALE_QPS_PLOC;
        return true;
    }
    return false;
}

void game_l10n_set_locale(game_locale locale)
{
    current_locale =
        locale == GAME_LOCALE_QPS_PLOC ?
        GAME_LOCALE_QPS_PLOC : GAME_LOCALE_EN_US;
}

game_locale game_l10n_locale(void)
{
    return current_locale;
}

const char *game_l10n_text(const char *id, const char *fallback)
{
    const game_l10n_generated_entry *entry;
    const char *value;
    diagnostics.id_lookups++;
    entry = find_id(id);
    if (!entry || entry->kind == GAME_L10N_ENTRY_PLURAL) {
        diagnostics.missing_ids++;
        value = fallback ? fallback : "";
    } else {
        value = current_locale == GAME_LOCALE_QPS_PLOC ?
                entry->pseudo : entry->source;
    }
    note_glyphs(value);
    return value;
}

const char *game_l10n_source(const char *source)
{
    const game_l10n_generated_entry *entry;
    const char *value;
    if (!source) return "";
    diagnostics.source_lookups++;
    if (current_locale == GAME_LOCALE_EN_US) return source;
    if (looks_pseudolocalized(source)) return source;
    entry = find_source(source);
    value = entry ? entry->pseudo : dynamic_pseudo(source);
    note_glyphs(value);
    return value;
}

/*
 * Catalog compilation proves placeholder parity before these trusted runtime
 * formats reach libc.  The compiler cannot see that build-time proof.
 */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif

static int l10n_vsnprintf(
    char *destination, size_t destination_size,
    const char *format, va_list arguments)
{
    int written;
    if (!destination || destination_size == 0u || !format) return -1;
    written = vsnprintf(destination, destination_size, format, arguments);
    if (written >= 0) note_glyphs(destination);
    return written;
}

int game_l10n_snprintf_source(
    char *destination, size_t destination_size, const char *format, ...)
{
    const char *localized = game_l10n_source(format);
    va_list arguments;
    int written;
    va_start(arguments, format);
    written = l10n_vsnprintf(
        destination, destination_size, localized, arguments);
    va_end(arguments);
    return written;
}

int game_l10n_snprintf_id(
    char *destination, size_t destination_size, const char *id,
    const char *fallback_format, ...)
{
    const char *localized = game_l10n_text(id, fallback_format);
    va_list arguments;
    int written;
    va_start(arguments, fallback_format);
    written = l10n_vsnprintf(
        destination, destination_size, localized, arguments);
    va_end(arguments);
    return written;
}

int game_l10n_plural(
    char *destination, size_t destination_size, const char *id,
    int count, const char *fallback_one, const char *fallback_other)
{
    const game_l10n_generated_entry *entry = find_id(id);
    const char *format;
    diagnostics.id_lookups++;
    if (!entry || entry->kind != GAME_L10N_ENTRY_PLURAL) {
        diagnostics.missing_ids++;
        format = count == 1 ? fallback_one : fallback_other;
    } else if (current_locale == GAME_LOCALE_QPS_PLOC) {
        format = count == 1 ? entry->pseudo_one : entry->pseudo_other;
    } else {
        format = count == 1 ? entry->one : entry->other;
    }
    if (!format) format = "%d";
    note_glyphs(format);
    return snprintf(destination, destination_size, format, count);
}

#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

void game_l10n_diagnostics_reset(void)
{
    diagnostics = (game_l10n_diagnostics){0};
    dynamic_buffer_cursor = 0u;
}

game_l10n_diagnostics game_l10n_diagnostics_read(void)
{
    return diagnostics;
}

static bool required_localized_text(const char *text)
{
    size_t index;
    if (!text || current_locale != GAME_LOCALE_QPS_PLOC) return false;
    for (index = 0u; index < GAME_L10N_GENERATED_ENTRY_COUNT; ++index) {
        const game_l10n_generated_entry *entry =
            &game_l10n_generated_entries[index];
        if (entry->max_columns > 0 && entry->pseudo &&
            strcmp(entry->pseudo, text) == 0)
            return true;
    }
    return false;
}

void game_l10n_note_draw(
    const char *text, int x, int y, int width, int height, int scale)
{
    size_t text_width;
    size_t text_height;
    if (!required_localized_text(text)) return;
    diagnostics.required_control_draws++;
    if (scale < 1) scale = 1;
    text_width = strlen(text) * 8u * (size_t)scale;
    text_height = 16u * (size_t)scale;
    if (x < 0 || y < 0 ||
        (size_t)x + text_width > (size_t)(width < 0 ? 0 : width) ||
        (size_t)y + text_height > (size_t)(height < 0 ? 0 : height))
        diagnostics.clipped_required_controls++;
}

bool game_l10n_catalog_selftest(char *error, size_t error_size)
{
    size_t index;
    if (GAME_L10N_GENERATED_ENTRY_COUNT == 0u) {
        if (error && error_size)
            (void)snprintf(error, error_size, "catalog is empty");
        return false;
    }
    for (index = 0u; index < GAME_L10N_GENERATED_ENTRY_COUNT; ++index) {
        const game_l10n_generated_entry *entry =
            &game_l10n_generated_entries[index];
        size_t prior;
        if (!entry->id || !entry->id[0]) {
            if (error && error_size)
                (void)snprintf(error, error_size, "entry %zu has no id", index);
            return false;
        }
        for (prior = 0u; prior < index; ++prior)
            if (strcmp(
                    game_l10n_generated_entries[prior].id,
                    entry->id) == 0) {
                if (error && error_size)
                    (void)snprintf(
                        error, error_size, "duplicate id %s", entry->id);
                return false;
            }
        if (entry->kind == GAME_L10N_ENTRY_PLURAL) {
            if (!game_l10n_supported_text(entry->one) ||
                !game_l10n_supported_text(entry->other) ||
                !game_l10n_supported_text(entry->pseudo_one) ||
                !game_l10n_supported_text(entry->pseudo_other)) {
                if (error && error_size)
                    (void)snprintf(
                        error, error_size, "unsupported glyph in %s",
                        entry->id);
                return false;
            }
        } else if (
            !game_l10n_supported_text(entry->source) ||
            !game_l10n_supported_text(entry->pseudo)) {
            if (error && error_size)
                (void)snprintf(
                    error, error_size, "unsupported glyph in %s", entry->id);
            return false;
        }
    }
    if (error && error_size) error[0] = '\0';
    return true;
}

size_t game_l10n_catalog_count(void)
{
    return GAME_L10N_GENERATED_ENTRY_COUNT;
}
