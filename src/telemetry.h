#ifndef CHUMRUNNER_TELEMETRY_H
#define CHUMRUNNER_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>

#define GAME_TELEMETRY_SCHEMA_VERSION 1
#define GAME_TELEMETRY_BUILD_VERSION "0.61.0"

bool game_telemetry_export(const char *path, char *error, size_t error_size);

#endif
