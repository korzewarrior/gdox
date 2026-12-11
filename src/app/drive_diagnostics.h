#ifndef GDOX_APP_DRIVE_DIAGNOSTICS_H
#define GDOX_APP_DRIVE_DIAGNOSTICS_H

#include "app/model.h"
#include "gdox/error.h"

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Formats a zero-PII JSON summary of detected optical drives (no usernames,
 * hostnames, serial numbers, or file paths) suitable for support tickets. */
bool gdox_drive_report_format(
    const gdox_app_snapshot *snapshot,
    char *output,
    size_t capacity
);

/* Enumerates connected optical drives directly without starting the GUI or
 * runtime worker, for `gdox --diag`. */
bool gdox_drive_report_collect(
    char *output,
    size_t capacity,
    gdox_error *error
);

#ifdef __cplusplus
}
#endif

#endif
