#include "app/runtime_internal.h"
#include "app/xemu_performance.h"
#include "app/runtime_actions.h"
#include "app/runtime_playback.h"
#include "app/runtime_physical.h"
#include "app/runtime_session.h"
#include "app/runtime_setup.h"
#include "app/runtime_drives.h"
#include "app/runtime_drive_loop.h"
#include "app/optical_monitor.h"
#include "platform/user_storage.h"

#include "gdox/optical.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool take_request(
    gdox_runtime *runtime,
    gdox_runtime_request_entry *request
)
{
    bool available = false;

    if (gdox_mutex_lock(&runtime->mutex)) {
        available = gdox_runtime_request_dequeue(&runtime->requests, request);
        gdox_mutex_unlock(&runtime->mutex);
    }
    return available;
}

static void publish_missing_drive(
    gdox_runtime *runtime,
    gdox_runtime_snapshot *snapshot,
    const char *notice
)
{
    gdox_runtime_mark_drive_unavailable(snapshot, notice);
    gdox_runtime_set_controls(snapshot, runtime->optical_drive, false, false);
    snapshot->can_eject = false;
    gdox_runtime_publish(runtime, snapshot);
}

static void publish_empty_drive(
    gdox_runtime *runtime,
    gdox_runtime_snapshot *snapshot
)
{
    gdox_runtime_playback_reset_xenia(runtime, snapshot);
    gdox_runtime_reset_media_snapshot(
        snapshot, GDOX_MEDIA_PHYSICAL_DISC
    );
    snapshot->phase = GDOX_RUNTIME_EMPTY;
    gdox_runtime_copy_text(
        snapshot->drive,
        sizeof(snapshot->drive),
        runtime->optical_device.name
    );
    gdox_runtime_copy_text(
        snapshot->disc, sizeof(snapshot->disc), "No game disc"
    );
    gdox_runtime_copy_text(
        snapshot->status, sizeof(snapshot->status), "Waiting for a game disc"
    );
    gdox_runtime_copy_text(
        snapshot->notice, sizeof(snapshot->notice), "Drive is ready"
    );
    gdox_runtime_set_controls(snapshot, runtime->optical_drive, false, false);
    gdox_runtime_publish(runtime, snapshot);
}



static bool run_cleanup_cycle(
    gdox_runtime *runtime,
    gdox_runtime_loop *loop
)
{
    if (runtime->media.open
        || !gdox_runtime_media_is_owned(&runtime->media)) {
        loop->cleanup_delay = 0U;
        return false;
    }
    if (loop->cleanup_delay > 0U) {
        --loop->cleanup_delay;
        return true;
    }
    gdox_runtime_physical_validate_cleanup(runtime, &loop->physical);
    if (!gdox_runtime_media_close(&runtime->media, &loop->error)) {
        gdox_runtime_attention(
            runtime,
            &loop->snapshot,
            "Could not restore the optical drive",
            &loop->error,
            false,
            false
        );
        loop->cleanup_delay = GDOX_RUNTIME_OBSERVATION_INTERVAL_TICKS;
        return true;
    }
    loop->observation_delay = 0U;
    if (loop->snapshot.media_source == GDOX_MEDIA_PHYSICAL_DISC) {
        publish_empty_drive(runtime, &loop->snapshot);
    } else {
        gdox_runtime_copy_text(
            loop->snapshot.notice,
            sizeof(loop->snapshot.notice),
            "Media cleanup completed"
        );
        gdox_runtime_set_controls(
            &loop->snapshot, runtime->optical_drive, false, false
        );
        gdox_runtime_publish(runtime, &loop->snapshot);
    }
    gdox_runtime_physical_cleanup_completed(
        runtime,
        &loop->snapshot,
        &loop->physical,
        &loop->optical_monitor,
        &loop->error
    );
    return true;
}

static void observe_available_media(
    gdox_runtime *runtime,
    gdox_runtime_loop *loop
)
{
    gdox_optical_presence presence = {0};
    char previous_device[GDOX_OPTICAL_DEVICE_ID_CAPACITY];

    gdox_runtime_refresh_bundle_snapshot(runtime, &loop->snapshot);
    gdox_runtime_copy_text(previous_device, sizeof(previous_device),
        runtime->optical_device.id);
    if (!gdox_runtime_drives_resolve(
            runtime, &loop->snapshot, &presence, &loop->error
        )) {
        gdox_optical_monitor_observation_failed(&loop->optical_monitor);
        runtime->optical_drive = GDOX_OPTICAL_DRIVE_NONE;
        if (gdox_optical_monitor_has_pending_failure(&loop->optical_monitor)) {
            gdox_runtime_publish_optical_failure(runtime, &loop->snapshot);
        } else {
            publish_missing_drive(
                runtime, &loop->snapshot, loop->error.message
            );
        }
        return;
    }
    if (strcmp(previous_device, runtime->optical_device.id) != 0) {
        gdox_optical_monitor_retry(&loop->optical_monitor);
        loop->unavailable_checks = 0U;
    }
    if (!presence.drive_present) {
        runtime->optical_drive = GDOX_OPTICAL_DRIVE_NONE;
        (void)gdox_optical_monitor_observe(&loop->optical_monitor, &presence);
        if (loop->unavailable_checks < GDOX_MEDIA_REARM_OBSERVATIONS) {
            ++loop->unavailable_checks;
        }
        if (loop->unavailable_checks >= GDOX_MEDIA_REARM_OBSERVATIONS) {
            gdox_runtime_playback_reset_xenia(runtime, &loop->snapshot);
            gdox_runtime_reset_media_snapshot(
                &loop->snapshot, GDOX_MEDIA_PHYSICAL_DISC
            );
        }
        if (gdox_optical_monitor_has_pending_failure(&loop->optical_monitor)) {
            gdox_runtime_publish_optical_failure(runtime, &loop->snapshot);
        } else {
            publish_missing_drive(
                runtime,
                &loop->snapshot,
                "Connect a supported optical drive"
            );
        }
        return;
    }

    loop->unavailable_checks = 0U;
    runtime->optical_drive = presence.drive;
    if (presence.media_status_known && !presence.media_present) {
        (void)gdox_optical_monitor_observe(&loop->optical_monitor, &presence);
        if (gdox_optical_monitor_has_pending_failure(&loop->optical_monitor)) {
            gdox_runtime_publish_optical_failure(runtime, &loop->snapshot);
        } else {
            publish_empty_drive(runtime, &loop->snapshot);
        }
    } else if (
        gdox_optical_monitor_observe(&loop->optical_monitor, &presence)
    ) {
        const gdox_runtime_live_prepare_result prepared =
            gdox_runtime_session_prepare_live(
                runtime, &loop->snapshot, loop->force_launch, &loop->error
            );

        if (prepared != GDOX_RUNTIME_LIVE_PREPARED) {
            gdox_optical_monitor_fail(
                &loop->optical_monitor,
                prepared == GDOX_RUNTIME_LIVE_RETRYABLE_FAILURE
                    ? GDOX_OPTICAL_MONITOR_FAILURE_TRANSIENT
                    : GDOX_OPTICAL_MONITOR_FAILURE_TERMINAL
            );
        }
        if (prepared != GDOX_RUNTIME_LIVE_RETRYABLE_FAILURE) {
            loop->force_launch = false;
        }
    } else if (gdox_optical_monitor_is_armed(&loop->optical_monitor)) {
        loop->snapshot.phase = GDOX_RUNTIME_DISCOVERING;
        gdox_runtime_copy_text(
            loop->snapshot.drive,
            sizeof(loop->snapshot.drive),
            runtime->optical_device.name
        );
        gdox_runtime_copy_text(
            loop->snapshot.status,
            sizeof(loop->snapshot.status),
            "Waiting for the disc to become ready"
        );
        gdox_runtime_publish(runtime, &loop->snapshot);
    }
}

static void run_idle_cycle(gdox_runtime *runtime, gdox_runtime_loop *loop)
{
    if (loop->snapshot.media_source == GDOX_MEDIA_DISC_IMAGE
        || runtime->preservation_hold) {
        return;
    }
    if (loop->observation_delay > 0U) {
        --loop->observation_delay;
        return;
    }
    observe_available_media(runtime, loop);
    loop->observation_delay = GDOX_RUNTIME_OBSERVATION_INTERVAL_TICKS;
}

static void poll_playback(
    gdox_runtime *runtime,
    gdox_runtime_loop *loop,
    bool physical
)
{
    bool running;
    int exit_code;

    if (!gdox_runtime_playback_running(runtime)) {
        return;
    }
    if (!gdox_runtime_playback_poll(
            runtime, &running, &exit_code, &loop->error
        )) {
        gdox_runtime_attention(
            runtime,
            &loop->snapshot,
            "Could not monitor playback",
            &loop->error,
            true,
            gdox_runtime_playback_running(runtime)
        );
        return;
    }
    if (running) {
        return;
    }
    loop->snapshot.phase = GDOX_RUNTIME_READY;
    gdox_runtime_copy_text(
        loop->snapshot.status,
        sizeof(loop->snapshot.status),
        physical ? "Disc ready" : "Disc image ready"
    );
    if (exit_code != 0) {
        const char *backend_name =
            loop->snapshot.media_backend == GDOX_MEDIA_BACKEND_XENIA
                ? "Xenia"
                : loop->snapshot.media_backend == GDOX_MEDIA_BACKEND_DOLPHIN
                    ? "Dolphin"
                    : "xemu";
        (void)snprintf(
            loop->snapshot.notice,
            sizeof(loop->snapshot.notice),
            "%s exited with status %d",
            backend_name,
            exit_code
        );
    }
    gdox_runtime_set_controls(
        &loop->snapshot, runtime->optical_drive, true, false
    );
    gdox_runtime_publish(runtime, &loop->snapshot);
}

static void run_active_cycle(gdox_runtime *runtime, gdox_runtime_loop *loop)
{
    const bool physical =
        loop->snapshot.media_source == GDOX_MEDIA_PHYSICAL_DISC;

    poll_playback(runtime, loop, physical);
    if (physical) {
        if (gdox_runtime_physical_poll(
                runtime,
                &loop->snapshot,
                &loop->physical,
                &loop->optical_monitor,
                &loop->observation_delay,
                &loop->error
            )) {
            return;
        }
    } else {
        gdox_runtime_physical_reset(&loop->physical);
    }
    if (!physical && runtime->media.exported != NULL
        && gdox_nbd_runtime_error(
            runtime->media.exported, &loop->error
        )) {
        gdox_runtime_attention(
            runtime,
            &loop->snapshot,
            "Disc image failed",
            &loop->error,
            true,
            gdox_runtime_playback_running(runtime)
        );
    }
    if (physical && loop->read_stats_delay == 0U) {
        (void)gdox_runtime_session_refresh_read_stats(
            runtime, &loop->snapshot, true
        );
        loop->read_stats_delay = GDOX_RUNTIME_READ_STATS_INTERVAL_TICKS;
    } else if (physical) {
        --loop->read_stats_delay;
    }
}

static void run_runtime_cycle(gdox_runtime *runtime, gdox_runtime_loop *loop)
{
    gdox_runtime_request_entry request = {0};

    if (atomic_load_explicit(&runtime->stopping, memory_order_acquire)) {
        return;
    }
    /* Sources setup is independent of a failed drive restoration. Other
     * actions stay queued until the normal ownership checks below finish. */
    if (gdox_runtime_setup_take_request(runtime, &request)
        && gdox_runtime_setup_execute(runtime, &loop->snapshot, &request)) {
        return;
    }
    if (!gdox_runtime_setup_flush_preferences(runtime, false, &loop->error)) {
        gdox_runtime_attention(runtime, &loop->snapshot,
            "Could not save settings", &loop->error,
            runtime->media.open, gdox_runtime_playback_running(runtime));
        return;
    }
    if (atomic_load_explicit(&runtime->stopping, memory_order_acquire)
        || gdox_runtime_drive_loop_poll(runtime, loop)
        || atomic_load_explicit(&runtime->stopping, memory_order_acquire)) {
        return;
    }
    if (run_cleanup_cycle(runtime, loop)) {
        return;
    }
    if (atomic_load_explicit(&runtime->stopping, memory_order_acquire)) {
        return;
    }
    (void)take_request(runtime, &request);
    if (gdox_runtime_setup_execute(runtime, &loop->snapshot, &request)) {
        return;
    }
    if (gdox_runtime_actions_execute(
            runtime,
            &loop->snapshot,
            &request,
            &loop->optical_monitor,
            &loop->observation_delay,
            &loop->force_launch,
            &loop->error
        )) {
        return;
    }
    if (!runtime->media.open) {
        gdox_runtime_physical_reset(&loop->physical);
        run_idle_cycle(runtime, loop);
    } else {
        run_active_cycle(runtime, loop);
    }
}

static void runtime_thread(void *raw_runtime)
{
    gdox_runtime *runtime = raw_runtime;
    gdox_runtime_loop *loop = calloc(1U, sizeof(*loop));
    if (loop == NULL) {
        atomic_store_explicit(&runtime->worker_finished, true, memory_order_release);
        return;
    }
    gdox_optical_monitor_initialize(&loop->optical_monitor);
    gdox_runtime_physical_initialize(&loop->physical);
    gdox_runtime_copy_snapshot(runtime, &loop->snapshot);
    while (!atomic_load_explicit(&runtime->stopping, memory_order_acquire)) {
        run_runtime_cycle(runtime, loop);
        gdox_sleep_ms(100U);
    }
    gdox_runtime_copy_snapshot(runtime, &loop->snapshot);
    loop->snapshot.phase = GDOX_RUNTIME_ATTENTION;
    loop->snapshot.can_select_drive = false;
    loop->snapshot.can_start = false;
    loop->snapshot.can_restart = false;
    loop->snapshot.can_preserve = false;
    loop->snapshot.can_close = false;
    loop->snapshot.can_eject = false;
    gdox_runtime_copy_text(loop->snapshot.status, sizeof(loop->snapshot.status),
        "Closing GDOX");
    gdox_runtime_copy_text(loop->snapshot.notice, sizeof(loop->snapshot.notice),
        "Finishing the current operation and restoring the drive");
    gdox_runtime_drives_describe(runtime, &loop->snapshot);
    gdox_runtime_publish(runtime, &loop->snapshot);
    for (;;) {
        if (gdox_runtime_cleanup(runtime, &loop->error)) {
            break;
        }
        gdox_runtime_drives_describe(runtime, &loop->snapshot);
        gdox_runtime_copy_text(loop->snapshot.notice, sizeof(loop->snapshot.notice),
            loop->error.message);
        gdox_runtime_publish(runtime, &loop->snapshot);
        gdox_sleep_ms(1000U);
    }
    free(loop);
    atomic_store_explicit(&runtime->worker_finished, true, memory_order_release);
}

static void apply_default_preservation_directory(gdox_preferences *preferences)
{
    char path[GDOX_STORAGE_PATH_CAPACITY];
    gdox_error error;

    if (preferences->preservation_directory[0] != '\0') {
        return;
    }
    if (gdox_user_data_path("preservations", path, &error)
        && gdox_storage_ensure_directory(path, &error)) {
        gdox_runtime_copy_text(
            preferences->preservation_directory,
            sizeof(preferences->preservation_directory),
            path
        );
    }
}

gdox_runtime *gdox_runtime_create(gdox_host_profile host_profile)
{
    gdox_runtime *runtime;
    gdox_preferences preferences;
    gdox_error preferences_error;
    gdox_error preferences_save_error;
    gdox_error bundle_error;
    bool preferences_loaded;
    bool preferences_saved = true;
    bool bundle_prepared;
    uint8_t requested_resolution_scale;

    if (host_profile != GDOX_HOST_PROFILE_DESKTOP
        && host_profile != GDOX_HOST_PROFILE_HANDHELD) {
        return NULL;
    }
    runtime = calloc(1U, sizeof(*runtime));
    if (runtime == NULL || !gdox_mutex_init(&runtime->mutex)) {
        free(runtime);
        return NULL;
    }
    runtime->host_profile = host_profile;
    preferences_loaded = gdox_preferences_load(
        &preferences,
        &preferences_error
    );
    if (!preferences_loaded) {
        gdox_preferences_defaults(&preferences);
    }
    requested_resolution_scale = preferences.internal_resolution_scale;
    preferences.internal_resolution_scale =
        gdox_xemu_effective_resolution_scale(
            host_profile, preferences.internal_resolution_scale
        );
    apply_default_preservation_directory(&preferences);
    if (preferences.internal_resolution_scale != requested_resolution_scale) {
        preferences_saved = gdox_preferences_save(
            &preferences, &preferences_save_error
        );
    }
    bundle_prepared = gdox_runtime_bundle_prepare(
        preferences.xemu_override,
        &runtime->bundle,
        &bundle_error
    );
    runtime->snapshot.phase = GDOX_RUNTIME_DISCOVERING;
    runtime->snapshot.settings = preferences;
    gdox_runtime_copy_bundle_status(&runtime->snapshot, &runtime->bundle);
    gdox_runtime_describe_bundle(&runtime->snapshot, &runtime->bundle);
    if (!bundle_prepared) {
        (void)snprintf(
            runtime->snapshot.xemu_setup,
            sizeof(runtime->snapshot.xemu_setup),
            "xemu setup: %.145s",
            bundle_error.message
        );
    }
    gdox_runtime_copy_text(
        runtime->snapshot.drive,
        sizeof(runtime->snapshot.drive),
        "Checking optical drive"
    );
    gdox_runtime_copy_text(
        runtime->snapshot.disc, sizeof(runtime->snapshot.disc), "No game disc"
    );
    gdox_runtime_copy_text(
        runtime->snapshot.status,
        sizeof(runtime->snapshot.status),
        "Starting GDOX"
    );
    gdox_runtime_copy_text(
        runtime->snapshot.notice,
        sizeof(runtime->snapshot.notice),
        !preferences_loaded
            ? "Saved settings could not be loaded; defaults are active"
            : !preferences_saved
                ? "Handheld display profile is active; settings could not be saved"
                : "Native runtime is initializing"
    );
    atomic_init(&runtime->snapshot_generation, 1U);
    atomic_init(&runtime->stopping, false);
    atomic_init(&runtime->worker_finished, false);
    atomic_init(&runtime->preservation_cancelled, false);
    if (!gdox_thread_start(&runtime->thread, runtime_thread, runtime)) {
        gdox_mutex_destroy(&runtime->mutex);
        free(runtime);
        return NULL;
    }
    runtime->thread_started = true;
    return runtime;
}
