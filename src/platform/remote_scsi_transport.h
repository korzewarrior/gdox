#ifndef GDOX_REMOTE_SCSI_TRANSPORT_H
#define GDOX_REMOTE_SCSI_TRANSPORT_H

#include "platform/scsi_transport.h"

#include <stdbool.h>

/*
 * Opens an operator-side SCSI transport connected to a local `gdox_remote.py`
 * proxy endpoint.
 *
 * `endpoint` may be either:
 *   - a POSIX Unix domain socket path (for example `/tmp/gdox-remote.sock`), or
 *   - a loopback TCP URL of the form `tcp://127.0.0.1:PORT`.
 */
bool gdox_remote_scsi_transport_open(
    const char *endpoint,
    gdox_scsi_transport *transport,
    gdox_error *error
);

#endif
