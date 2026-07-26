#ifndef CHUMRUNNER_LOCALIZATION_H
#define CHUMRUNNER_LOCALIZATION_H

#include <stdbool.h>
#include <stddef.h>

typedef enum game_locale {
    GAME_LOCALE_EN_US = 0,
    GAME_LOCALE_QPS_PLOC = 1
} game_locale;

typedef struct game_l10n_diagnostics {
    size_t id_lookups;
    size_t source_lookups;
    size_t dynamic_fallbacks;
    size_t missing_ids;
    size_t unsupported_glyphs;
    size_t required_control_draws;
    size_t clipped_required_controls;
} game_l10n_diagnostics;

const char *game_l10n_locale_name(void);
bool game_l10n_set_locale_name(const char *name);
void game_l10n_set_locale(game_locale locale);
game_locale game_l10n_locale(void);

const char *game_l10n_text(const char *id, const char *fallback);
const char *game_l10n_source(const char *source);
int game_l10n_snprintf_source(
    char *destination, size_t destination_size, const char *format, ...);
int game_l10n_snprintf_id(
    char *destination, size_t destination_size, const char *id,
    const char *fallback_format, ...);
int game_l10n_plural(
    char *destination, size_t destination_size, const char *id,
    int count, const char *fallback_one, const char *fallback_other);

void game_l10n_diagnostics_reset(void);
game_l10n_diagnostics game_l10n_diagnostics_read(void);
void game_l10n_note_draw(
    const char *text, int x, int y, int width, int height, int scale);
bool game_l10n_supported_text(const char *text);
bool game_l10n_catalog_selftest(char *error, size_t error_size);
size_t game_l10n_catalog_count(void);

#endif
