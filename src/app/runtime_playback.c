#include "app/runtime_playback.h"

#include "app/runtime_dolphin.h"
#include "app/runtime_xemu.h"
#include "app/runtime_xenia.h"

#include <stdio.h>
#include <string.h>

typedef struct gdox_playback_backend_ops {
    gdox_runtime_playback_owner owner;
    gdox_media_backend media_backend;
    const char *name;
    const char *running_status;
    bool (*has_process)(const gdox_runtime *runtime);
    bool (*is_ready)(const gdox_runtime_snapshot *snapshot);
    bool (*prepare)(
        gdox_runtime *runtime,
        gdox_runtime_snapshot *snapshot,
        gdox_error *error
    );
    bool (*start)(gdox_runtime *runtime, gdox_error *error);
    bool (*stop)(gdox_runtime *runtime, gdox_error *error);
    bool (*poll)(
        gdox_runtime *runtime,
        bool *running,
        int *exit_code,
        gdox_error *error
    );
    void (*destroy)(gdox_runtime *runtime);
} gdox_playback_backend_ops;

static bool xemu_has_process(const gdox_runtime *r) { return r->xemu != NULL; }
static bool xenia_has_process(const gdox_runtime *r) { return r->xenia != NULL; }
static bool dolphin_has_process(const gdox_runtime *r) { return r->dolphin != NULL; }

static bool xemu_is_ready(const gdox_runtime_snapshot *s) { return s->xemu_ready; }
static bool xenia_is_ready(const gdox_runtime_snapshot *s) { return s->xenia_ready; }
static bool dolphin_is_ready(const gdox_runtime_snapshot *s) { return s->dolphin_ready; }

static void xemu_destroy(gdox_runtime *r)
{
    gdox_emulator_process_destroy(r->xemu);
    r->xemu = NULL;
}

static void xenia_destroy(gdox_runtime *r)
{
    gdox_xenia_process_destroy(r->xenia);
    r->xenia = NULL;
}

static void dolphin_destroy(gdox_runtime *r)
{
    /* Consumed by gdox_runtime_dolphin_stop/poll; keep ownership if still live. */
    (void)r;
}

static const gdox_playback_backend_ops playback_backends[] = {
    {
        GDOX_RUNTIME_PLAYBACK_XEMU,
        GDOX_MEDIA_BACKEND_XEMU,
        "xemu",
        "xemu is running",
        xemu_has_process,
        xemu_is_ready,
        NULL,
        gdox_runtime_xemu_start,
        gdox_runtime_xemu_stop,
        gdox_runtime_xemu_poll,
        xemu_destroy,
    },
    {
        GDOX_RUNTIME_PLAYBACK_XENIA,
        GDOX_MEDIA_BACKEND_XENIA,
        "Xenia",
        "Xenia is running",
        xenia_has_process,
        xenia_is_ready,
        gdox_runtime_xenia_prepare,
        gdox_runtime_xenia_start,
        gdox_runtime_xenia_stop,
        gdox_runtime_xenia_poll,
        xenia_destroy,
    },
    {
        GDOX_RUNTIME_PLAYBACK_DOLPHIN,
        GDOX_MEDIA_BACKEND_DOLPHIN,
        "Dolphin",
        "Dolphin is running",
        dolphin_has_process,
        dolphin_is_ready,
        gdox_runtime_dolphin_prepare,
        gdox_runtime_dolphin_start,
        gdox_runtime_dolphin_stop,
        gdox_runtime_dolphin_poll,
        dolphin_destroy,
    },
};

static const gdox_playback_backend_ops *find_by_owner(
    gdox_runtime_playback_owner owner
)
{
    for (size_t i = 0U;
         i < sizeof(playback_backends) / sizeof(playback_backends[0]);
         ++i) {
        if (playback_backends[i].owner == owner) {
            return &playback_backends[i];
        }
    }
    return NULL;
}

static const gdox_playback_backend_ops *find_by_media(
    gdox_media_backend backend
)
{
    for (size_t i = 0U;
         i < sizeof(playback_backends) / sizeof(playback_backends[0]);
         ++i) {
        if (playback_backends[i].media_backend == backend) {
            return &playback_backends[i];
        }
    }
    return NULL;
}

const char *gdox_runtime_playback_backend_name(gdox_media_backend backend)
{
    const gdox_playback_backend_ops *ops = find_by_media(backend);
    return ops != NULL ? ops->name : "Emulator";
}

static bool any_process_owned(const gdox_runtime *runtime)
{
    if (runtime == NULL) {
        return false;
    }
    for (size_t i = 0U;
         i < sizeof(playback_backends) / sizeof(playback_backends[0]);
         ++i) {
        if (playback_backends[i].has_process(runtime)) {
            return true;
        }
    }
    return false;
}

static bool owner_has_process(const gdox_runtime *runtime)
{
    const gdox_playback_backend_ops *ops;

    if (runtime == NULL) {
        return false;
    }
    ops = find_by_owner(runtime->playback_owner);
    return ops != NULL && ops->has_process(runtime);
}

static void destroy_owned_process(gdox_runtime *runtime)
{
    const gdox_playback_backend_ops *ops = find_by_owner(runtime->playback_owner);

    if (ops != NULL) {
        ops->destroy(runtime);
        if (ops->has_process(runtime)) {
            return;
        }
    }
    runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
}

static void set_missing_process_error(gdox_error *error)
{
    gdox_error_set(
        error,
        GDOX_ERROR_INTERNAL,
        "playback ownership does not contain a process"
    );
}

bool gdox_runtime_playback_running(const gdox_runtime *runtime)
{
    if (runtime == NULL) {
        return false;
    }
    if (runtime->playback_owner == GDOX_RUNTIME_PLAYBACK_NONE) {
        return any_process_owned(runtime);
    }
    return owner_has_process(runtime);
}

bool gdox_runtime_playback_ready(const gdox_runtime_snapshot *snapshot)
{
    const gdox_playback_backend_ops *ops;

    if (snapshot == NULL) {
        return false;
    }
    ops = find_by_media(snapshot->media_backend);
    return ops != NULL && ops->is_ready(snapshot);
}

void gdox_runtime_playback_prepare(
    gdox_runtime *runtime,
    gdox_runtime_snapshot *snapshot
)
{
    const gdox_playback_backend_ops *ops;
    gdox_error error;

    if (runtime == NULL || snapshot == NULL) {
        return;
    }
    ops = find_by_media(snapshot->media_backend);
    if (ops != NULL && ops->prepare != NULL) {
        (void)ops->prepare(runtime, snapshot, &error);
    }
}

void gdox_runtime_playback_reset_xenia(
    gdox_runtime *runtime,
    gdox_runtime_snapshot *snapshot
)
{
    const bool running = gdox_runtime_playback_running(runtime);

    if (runtime != NULL && !running) {
        memset(&runtime->xenia_runtime, 0, sizeof(runtime->xenia_runtime));
        memset(&runtime->dolphin_runtime, 0, sizeof(runtime->dolphin_runtime));
    }
    if (snapshot == NULL || running) {
        return;
    }
    snapshot->dolphin_ready = false;
    snapshot->bundled_dolphin = false;
    snapshot->dolphin_setup[0] = '\0';
    snapshot->dolphin_executable[0] = '\0';
    snapshot->xenia_ready = false;
    snapshot->bundled_xenia = false;
    snapshot->xenia_policy = NULL;
    snapshot->xenia_executable[0] = '\0';
    snapshot->xenia_setup[0] = '\0';
}

bool gdox_runtime_playback_start(
    gdox_runtime *runtime,
    gdox_runtime_snapshot *snapshot,
    gdox_error *error
)
{
    const gdox_playback_backend_ops *ops;
    bool started;

    gdox_error_clear(error);
    if (runtime == NULL || snapshot == NULL) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_ARGUMENT,
            "runtime and playback state are required"
        );
        return false;
    }
    if (runtime->playback_owner != GDOX_RUNTIME_PLAYBACK_NONE
        || any_process_owned(runtime)) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_ARGUMENT,
            "a playback process is already owned"
        );
        return false;
    }
    if (snapshot->media_backend != runtime->media.info.backend) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_ARGUMENT,
            "playback state does not match the open media session"
        );
        return false;
    }
    ops = find_by_media(snapshot->media_backend);
    if (ops == NULL) {
        gdox_error_set(
            error, GDOX_ERROR_INVALID_ARGUMENT, "media backend is unavailable"
        );
        return false;
    }

    if (ops->owner == GDOX_RUNTIME_PLAYBACK_XEMU) {
        snapshot->phase = GDOX_RUNTIME_PREPARING;
        gdox_runtime_copy_text(
            snapshot->status,
            sizeof(snapshot->status),
            "Preparing Original Xbox playback"
        );
        gdox_runtime_copy_text(
            snapshot->notice,
            sizeof(snapshot->notice),
            "Checking persistent Xbox saved games"
        );
        gdox_runtime_set_controls(
            snapshot, runtime->optical_drive, false, false
        );
        gdox_runtime_publish(runtime, snapshot);
        if (!gdox_runtime_xemu_prepare_launch(runtime, error)) {
            return false;
        }
    }

    runtime->playback_owner = ops->owner;
    started = ops->start(runtime, error);
    if (!started) {
        if (!ops->has_process(runtime)) {
            runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
        }
        return false;
    }
    if (!ops->has_process(runtime)) {
        runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
        set_missing_process_error(error);
        return false;
    }

    snapshot->phase = GDOX_RUNTIME_PLAYING;
    gdox_runtime_copy_text(
        snapshot->status, sizeof(snapshot->status), ops->running_status
    );
    if (ops->owner == GDOX_RUNTIME_PLAYBACK_XEMU
        && runtime->xemu_save_migration.retained_due_to_rejected_migration) {
        gdox_runtime_copy_text(
            snapshot->notice,
            sizeof(snapshot->notice),
            "Legacy Xbox hard disk retained because migration was rejected. Playback is using the included HDD and available saved games."
        );
    } else if (ops->owner == GDOX_RUNTIME_PLAYBACK_XEMU
        && runtime->xemu_save_migration.retained_due_to_unclassified) {
        const uint32_t entries =
            runtime->xemu_save_migration.unclassified_tdata_entries;

        (void)snprintf(
            snapshot->notice,
            sizeof(snapshot->notice),
            "Saved games ready. Legacy Xbox hard disk kept because %u title-data file%s (%llu bytes) could not be safely classified.",
            entries,
            entries == 1U ? "" : "s",
            (unsigned long long)runtime->xemu_save_migration
                .unclassified_tdata_bytes
        );
    } else if (ops->owner == GDOX_RUNTIME_PLAYBACK_XEMU
        && runtime->xemu_save_migration.retained_due_to_save_conflict) {
        gdox_runtime_copy_text(
            snapshot->notice,
            sizeof(snapshot->notice),
            "Saved games ready. Legacy Xbox hard disk kept because some legacy saves conflict with existing saved games."
        );
    } else {
        gdox_runtime_copy_text(
            snapshot->notice,
            sizeof(snapshot->notice),
            snapshot->media_source == GDOX_MEDIA_PHYSICAL_DISC
                ? "Live physical-disc session is active"
                : "Read-only disc-image session is active"
        );
    }
    gdox_runtime_set_controls(
        snapshot, runtime->optical_drive, true, true
    );
    gdox_runtime_publish(runtime, snapshot);
    return true;
}

bool gdox_runtime_playback_stop(
    gdox_runtime *runtime,
    gdox_runtime_snapshot *snapshot,
    gdox_error *error
)
{
    const gdox_playback_backend_ops *ops;
    bool stopped;

    gdox_error_clear(error);
    if (runtime == NULL || snapshot == NULL) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_ARGUMENT,
            "runtime and playback state are required"
        );
        return false;
    }
    if (runtime->playback_owner == GDOX_RUNTIME_PLAYBACK_NONE) {
        if (any_process_owned(runtime)) {
            set_missing_process_error(error);
            return false;
        }
        return true;
    }
    ops = find_by_owner(runtime->playback_owner);
    if (ops == NULL || !ops->has_process(runtime)) {
        runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
        set_missing_process_error(error);
        return false;
    }

    stopped = ops->stop(runtime, error);
    if (!stopped) {
        if (!ops->has_process(runtime)) {
            runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
        }
        return false;
    }
    if (ops->has_process(runtime)) {
        destroy_owned_process(runtime);
    } else {
        runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
    }

    snapshot->phase = GDOX_RUNTIME_READY;
    gdox_runtime_copy_text(
        snapshot->status,
        sizeof(snapshot->status),
        snapshot->media_source == GDOX_MEDIA_PHYSICAL_DISC
            ? "Disc ready"
            : "Disc image ready"
    );
    gdox_runtime_set_controls(
        snapshot, runtime->optical_drive, runtime->media.open, false
    );
    gdox_runtime_publish(runtime, snapshot);
    return true;
}

bool gdox_runtime_playback_poll(
    gdox_runtime *runtime,
    bool *running,
    int *exit_code,
    gdox_error *error
)
{
    const gdox_playback_backend_ops *ops;
    bool polled;

    gdox_error_clear(error);
    if (runtime == NULL || running == NULL || exit_code == NULL
        || runtime->playback_owner == GDOX_RUNTIME_PLAYBACK_NONE) {
        gdox_error_set(
            error, GDOX_ERROR_INVALID_ARGUMENT, "playback process is not running"
        );
        return false;
    }
    ops = find_by_owner(runtime->playback_owner);
    if (ops == NULL || !ops->has_process(runtime)) {
        runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
        set_missing_process_error(error);
        return false;
    }
    polled = ops->poll(runtime, running, exit_code, error);
    if (!polled) {
        if (!ops->has_process(runtime)) {
            runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
        }
        return false;
    }
    if (*running) {
        if (!ops->has_process(runtime)) {
            runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
            set_missing_process_error(error);
            return false;
        }
        return true;
    }
    if (ops->has_process(runtime)) {
        destroy_owned_process(runtime);
    } else {
        runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
    }
    return true;
}

bool gdox_runtime_playback_shutdown(
    gdox_runtime *runtime,
    gdox_error *error
)
{
    const gdox_playback_backend_ops *ops;
    gdox_error stop_error;
    bool stopped;

    gdox_error_clear(error);
    if (runtime == NULL) {
        gdox_error_set(
            error, GDOX_ERROR_INVALID_ARGUMENT, "runtime is required"
        );
        return false;
    }
    if (runtime->playback_owner == GDOX_RUNTIME_PLAYBACK_NONE) {
        if (any_process_owned(runtime)) {
            set_missing_process_error(error);
            return false;
        }
        return true;
    }
    ops = find_by_owner(runtime->playback_owner);
    if (ops == NULL || !ops->has_process(runtime)) {
        runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
        set_missing_process_error(error);
        return false;
    }

    gdox_error_clear(&stop_error);
    stopped = ops->stop(runtime, &stop_error);
    if (stopped && ops->has_process(runtime)) {
        destroy_owned_process(runtime);
    } else if (!ops->has_process(runtime)) {
        runtime->playback_owner = GDOX_RUNTIME_PLAYBACK_NONE;
    }
    if (!stopped) {
        if (gdox_error_is_set(&stop_error)) {
            gdox_error_copy(error, &stop_error);
        } else {
            gdox_error_set(
                error,
                GDOX_ERROR_IO,
                "playback required forced shutdown"
            );
        }
    }
    return stopped;
}
