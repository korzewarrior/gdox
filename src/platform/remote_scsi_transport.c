#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "platform/remote_scsi_transport.h"

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32

bool gdox_remote_scsi_transport_open(
    const char *endpoint,
    gdox_scsi_transport *transport,
    gdox_error *error
)
{
    (void)endpoint;
    (void)transport;
    gdox_error_set(
        error,
        GDOX_ERROR_UNSUPPORTED,
        "remote operator transport requires a POSIX host"
    );
    return false;
}

#else

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

enum {
    GDOX_REMOTE_VERSION = 1U,
    GDOX_REMOTE_FRAME_COMMAND = 1U,
    GDOX_REMOTE_FRAME_RESPONSE = 2U,
    GDOX_REMOTE_FRAME_PING = 3U,
    GDOX_REMOTE_FRAME_PONG = 4U,
    GDOX_REMOTE_OP_SCSI = 2U,
    GDOX_REMOTE_SCSI_NONE = 0U,
    GDOX_REMOTE_SCSI_IN = 1U,
    GDOX_REMOTE_SCSI_OUT = 2U,
    GDOX_REMOTE_HEADER_BYTES = 20U,
    GDOX_REMOTE_CMD_HEADER_BYTES = 32U,
    GDOX_REMOTE_RESP_HEADER_BYTES = 32U,
    GDOX_REMOTE_MAX_DETAIL_BYTES = 512U,
    GDOX_REMOTE_MAX_DATA_BYTES = 128U * 2048U,
    GDOX_REMOTE_MAX_FRAME_BYTES =
        GDOX_REMOTE_HEADER_BYTES + GDOX_REMOTE_RESP_HEADER_BYTES
        + GDOX_REMOTE_MAX_DETAIL_BYTES + GDOX_REMOTE_MAX_DATA_BYTES,
};

typedef struct gdox_remote_context {
    int fd;
    uint32_t next_request_id;
    bool sense_valid;
    uint8_t sense[18];
} gdox_remote_context;

static void set_errorf(gdox_error *error, gdox_error_code code, const char *fmt, ...)
{
    char message[GDOX_ERROR_MESSAGE_CAPACITY];
    va_list args;

    va_start(args, fmt);
    (void)vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);
    gdox_error_set(error, code, message);
}

static void write_be16(uint8_t *dst, uint16_t value)
{
    dst[0] = (uint8_t)(value >> 8U);
    dst[1] = (uint8_t)(value & 0xFFU);
}

static void write_be32(uint8_t *dst, uint32_t value)
{
    dst[0] = (uint8_t)(value >> 24U);
    dst[1] = (uint8_t)((value >> 16U) & 0xFFU);
    dst[2] = (uint8_t)((value >> 8U) & 0xFFU);
    dst[3] = (uint8_t)(value & 0xFFU);
}

static uint32_t read_be32(const uint8_t *src)
{
    return ((uint32_t)src[0] << 24U)
        | ((uint32_t)src[1] << 16U)
        | ((uint32_t)src[2] << 8U)
        | (uint32_t)src[3];
}

static bool write_all(int fd, const uint8_t *data, size_t size, gdox_error *error)
{
    size_t sent = 0U;
    while (sent < size) {
        ssize_t n = send(fd, data + sent, size - sent, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            set_errorf(
                error,
                GDOX_ERROR_IO,
                "failed to write to remote proxy: %s",
                strerror(errno)
            );
            return false;
        }
        if (n == 0) {
            gdox_error_set(error, GDOX_ERROR_IO, "remote proxy closed connection");
            return false;
        }
        sent += (size_t)n;
    }
    return true;
}

static bool read_all(int fd, uint8_t *data, size_t size, gdox_error *error)
{
    size_t received = 0U;
    while (received < size) {
        ssize_t n = recv(fd, data + received, size - received, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            set_errorf(
                error,
                GDOX_ERROR_IO,
                "failed to read from remote proxy: %s",
                strerror(errno)
            );
            return false;
        }
        if (n == 0) {
            gdox_error_set(error, GDOX_ERROR_IO, "remote proxy closed connection");
            return false;
        }
        received += (size_t)n;
    }
    return true;
}

static bool set_socket_timeout(int fd, uint32_t timeout_ms)
{
    struct timeval tv;
    uint32_t effective_ms = timeout_ms < 5000U ? 5000U : timeout_ms;
    tv.tv_sec = (time_t)(effective_ms / 1000U);
    tv.tv_usec = (suseconds_t)((effective_ms % 1000U) * 1000U);
    return setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) == 0
        && setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) == 0;
}

static bool send_frame(
    int fd,
    uint8_t frame_type,
    uint16_t flags,
    uint32_t request_id,
    uint32_t status,
    const uint8_t *payload,
    size_t payload_bytes,
    gdox_error *error
)
{
    uint8_t header[GDOX_REMOTE_HEADER_BYTES];

    if (payload_bytes > GDOX_REMOTE_MAX_FRAME_BYTES) {
        gdox_error_set(error, GDOX_ERROR_INVALID_ARGUMENT, "remote payload too large");
        return false;
    }
    memcpy(header, "GDXT", 4U);
    header[4] = (uint8_t)GDOX_REMOTE_VERSION;
    header[5] = frame_type;
    write_be16(header + 6U, flags);
    write_be32(header + 8U, request_id);
    write_be32(header + 12U, status);
    write_be32(header + 16U, (uint32_t)payload_bytes);
    if (!write_all(fd, header, sizeof(header), error)) {
        return false;
    }
    if (payload_bytes > 0U && !write_all(fd, payload, payload_bytes, error)) {
        return false;
    }
    return true;
}

static bool recv_frame(
    int fd,
    uint8_t *frame_type,
    uint32_t *request_id,
    uint32_t *status,
    uint8_t **payload_out,
    size_t *payload_bytes_out,
    gdox_error *error
)
{
    uint8_t header[GDOX_REMOTE_HEADER_BYTES];
    uint32_t payload_len;
    uint8_t *payload = NULL;

    if (!read_all(fd, header, sizeof(header), error)) {
        return false;
    }
    if (memcmp(header, "GDXT", 4U) != 0 || header[4] != GDOX_REMOTE_VERSION) {
        gdox_error_set(error, GDOX_ERROR_PROTOCOL, "invalid remote frame header");
        return false;
    }
    payload_len = read_be32(header + 16U);
    if (payload_len > GDOX_REMOTE_MAX_FRAME_BYTES) {
        gdox_error_set(error, GDOX_ERROR_PROTOCOL, "remote frame payload exceeds limit");
        return false;
    }
    if (payload_len > 0U) {
        payload = (uint8_t *)malloc(payload_len);
        if (payload == NULL) {
            gdox_error_set(error, GDOX_ERROR_INTERNAL, "failed to allocate remote payload buffer");
            return false;
        }
        if (!read_all(fd, payload, payload_len, error)) {
            free(payload);
            return false;
        }
    }
    *frame_type = header[5];
    *request_id = read_be32(header + 8U);
    *status = read_be32(header + 12U);
    *payload_out = payload;
    *payload_bytes_out = payload_len;
    return true;
}

static bool execute_scsi(
    gdox_remote_context *ctx,
    const char *name,
    uint8_t direction,
    const uint8_t *cdb,
    size_t cdb_bytes,
    const uint8_t *input,
    size_t input_bytes,
    uint8_t *output,
    size_t output_bytes,
    uint32_t timeout_ms,
    size_t *transferred,
    gdox_error *error
)
{
    uint32_t data_length = (uint32_t)(direction == GDOX_REMOTE_SCSI_OUT ? input_bytes : output_bytes);
    size_t cmd_bytes = GDOX_REMOTE_CMD_HEADER_BYTES + (direction == GDOX_REMOTE_SCSI_OUT ? input_bytes : 0U);
    uint8_t *cmd = NULL;
    uint32_t req_id;
    uint8_t reply_type = 0U;
    uint32_t reply_id = 0U;
    uint32_t reply_status = 0U;
    uint8_t *reply = NULL;
    size_t reply_bytes = 0U;
    bool ok = false;

    ctx->sense_valid = false;
    memset(ctx->sense, 0, sizeof(ctx->sense));
    if (data_length > GDOX_REMOTE_MAX_DATA_BYTES) {
        gdox_error_set(error, GDOX_ERROR_INVALID_ARGUMENT, "remote SCSI transfer exceeds 256 KiB");
        return false;
    }
    (void)set_socket_timeout(ctx->fd, timeout_ms + 5000U);

    cmd = (uint8_t *)calloc(1U, cmd_bytes);
    if (cmd == NULL) {
        gdox_error_set(error, GDOX_ERROR_INTERNAL, "failed to allocate remote command buffer");
        return false;
    }
    cmd[0] = (uint8_t)GDOX_REMOTE_OP_SCSI;
    cmd[1] = direction;
    cmd[2] = (uint8_t)cdb_bytes;
    cmd[3] = 0U;
    write_be32(cmd + 4U, data_length);
    write_be32(cmd + 8U, timeout_ms);
    write_be32(cmd + 12U, 0U);
    memcpy(cmd + 16U, cdb, cdb_bytes);
    if (direction == GDOX_REMOTE_SCSI_OUT && input_bytes > 0U) {
        memcpy(cmd + GDOX_REMOTE_CMD_HEADER_BYTES, input, input_bytes);
    }

    req_id = ctx->next_request_id++;
    if (ctx->next_request_id == 0U) {
        ctx->next_request_id = 1U;
    }
    if (!send_frame(
            ctx->fd,
            GDOX_REMOTE_FRAME_COMMAND,
            0U,
            req_id,
            0U,
            cmd,
            cmd_bytes,
            error
        )) {
        free(cmd);
        return false;
    }
    free(cmd);

    if (!recv_frame(ctx->fd, &reply_type, &reply_id, &reply_status, &reply, &reply_bytes, error)) {
        return false;
    }
    if (reply_type != GDOX_REMOTE_FRAME_RESPONSE || reply_id != req_id) {
        set_errorf(error, GDOX_ERROR_PROTOCOL, "unexpected remote response frame for %s", name);
        free(reply);
        return false;
    }
    if (reply_bytes < GDOX_REMOTE_RESP_HEADER_BYTES) {
        set_errorf(error, GDOX_ERROR_PROTOCOL, "truncated remote SCSI response for %s", name);
        free(reply);
        return false;
    }

    {
        uint8_t scsi_status = reply[1];
        uint8_t sense_valid = reply[2];
        uint8_t sense_key = reply[3];
        uint8_t asc = reply[4];
        uint8_t ascq = reply[5];
        uint32_t os_error = read_be32(reply + 8U);
        uint32_t remote_transferred = read_be32(reply + 12U);
        uint32_t detail_size = read_be32(reply + 24U);
        uint32_t data_size = read_be32(reply + 28U);
        size_t expected = (size_t)GDOX_REMOTE_RESP_HEADER_BYTES + detail_size + data_size;

        if (detail_size > GDOX_REMOTE_MAX_DETAIL_BYTES
            || data_size > GDOX_REMOTE_MAX_DATA_BYTES
            || expected != reply_bytes) {
            gdox_error_set(error, GDOX_ERROR_PROTOCOL, "malformed remote SCSI response sizes");
            free(reply);
            return false;
        }
        if (sense_valid != 0U) {
            ctx->sense_valid = true;
            ctx->sense[0] = 0x70U;
            ctx->sense[2] = (uint8_t)(sense_key & 0x0FU);
            ctx->sense[7] = 10U;
            ctx->sense[12] = asc;
            ctx->sense[13] = ascq;
        }
        if (direction == GDOX_REMOTE_SCSI_IN && output != NULL && data_size > 0U) {
            size_t copy_bytes = data_size < output_bytes ? data_size : output_bytes;
            memcpy(output, reply + GDOX_REMOTE_RESP_HEADER_BYTES + detail_size, copy_bytes);
            if (transferred != NULL) {
                *transferred = copy_bytes;
            }
        } else if (transferred != NULL) {
            *transferred = remote_transferred;
        }

        if (reply_status == 0U && scsi_status == 0U && os_error == 0U) {
            ok = true;
        } else if (detail_size > 0U) {
            char detail[GDOX_REMOTE_MAX_DETAIL_BYTES + 1U];
            memcpy(detail, reply + GDOX_REMOTE_RESP_HEADER_BYTES, detail_size);
            detail[detail_size] = '\0';
            set_errorf(
                error,
                GDOX_ERROR_IO,
                "%s failed remotely (status=%u scsi=%u os=%u): %s",
                name,
                reply_status,
                scsi_status,
                os_error,
                detail
            );
        } else {
            set_errorf(
                error,
                GDOX_ERROR_IO,
                "%s failed remotely (status=%u scsi=0x%02x sense=%02x/%02x/%02x os=%u)",
                name,
                reply_status,
                scsi_status,
                sense_key,
                asc,
                ascq,
                os_error
            );
        }
    }

    free(reply);
    return ok;
}

static bool remote_command_in(
    void *context,
    const char *name,
    const uint8_t *cdb,
    size_t cdb_bytes,
    uint8_t *output,
    size_t output_bytes,
    uint32_t timeout_ms,
    size_t *transferred,
    gdox_error *error
)
{
    return execute_scsi(
        (gdox_remote_context *)context,
        name,
        GDOX_REMOTE_SCSI_IN,
        cdb,
        cdb_bytes,
        NULL,
        0U,
        output,
        output_bytes,
        timeout_ms,
        transferred,
        error
    );
}

static bool remote_command_out(
    void *context,
    const char *name,
    const uint8_t *cdb,
    size_t cdb_bytes,
    const uint8_t *input,
    size_t input_bytes,
    uint32_t timeout_ms,
    size_t *transferred,
    gdox_error *error
)
{
    return execute_scsi(
        (gdox_remote_context *)context,
        name,
        GDOX_REMOTE_SCSI_OUT,
        cdb,
        cdb_bytes,
        input,
        input_bytes,
        NULL,
        0U,
        timeout_ms,
        transferred,
        error
    );
}

static bool remote_command_none(
    void *context,
    const char *name,
    const uint8_t *cdb,
    size_t cdb_bytes,
    uint32_t timeout_ms,
    gdox_error *error
)
{
    return execute_scsi(
        (gdox_remote_context *)context,
        name,
        GDOX_REMOTE_SCSI_NONE,
        cdb,
        cdb_bytes,
        NULL,
        0U,
        NULL,
        0U,
        timeout_ms,
        NULL,
        error
    );
}

static bool remote_ping(gdox_remote_context *ctx, gdox_error *error)
{
    uint32_t req_id = ctx->next_request_id++;
    uint8_t reply_type = 0U;
    uint32_t reply_id = 0U;
    uint32_t reply_status = 0U;
    uint8_t *reply = NULL;
    size_t reply_bytes = 0U;

    if (ctx->next_request_id == 0U) {
        ctx->next_request_id = 1U;
    }
    if (!send_frame(ctx->fd, GDOX_REMOTE_FRAME_PING, 0U, req_id, 0U, NULL, 0U, error)) {
        return false;
    }
    if (!recv_frame(ctx->fd, &reply_type, &reply_id, &reply_status, &reply, &reply_bytes, error)) {
        return false;
    }
    free(reply);
    if (reply_type != GDOX_REMOTE_FRAME_PONG || reply_id != req_id) {
        gdox_error_set(error, GDOX_ERROR_PROTOCOL, "unexpected response to remote ping");
        return false;
    }
    return true;
}

static bool remote_reset(void *context, gdox_error *error)
{
    return remote_ping((gdox_remote_context *)context, error);
}

static bool remote_last_sense(
    const void *context,
    uint8_t *output,
    size_t output_bytes,
    size_t *sense_bytes
)
{
    const gdox_remote_context *ctx = (const gdox_remote_context *)context;
    size_t copy_bytes;

    if (!ctx->sense_valid) {
        return false;
    }
    copy_bytes = sizeof(ctx->sense) < output_bytes ? sizeof(ctx->sense) : output_bytes;
    memcpy(output, ctx->sense, copy_bytes);
    *sense_bytes = copy_bytes;
    return true;
}

static bool remote_device_present(const void *context, bool *present, gdox_error *error)
{
    const gdox_remote_context *ctx = (const gdox_remote_context *)context;
    gdox_error_clear(error);
    *present = ctx != NULL && ctx->fd >= 0;
    return true;
}

static bool remote_close(void *context, gdox_error *error)
{
    gdox_remote_context *ctx = (gdox_remote_context *)context;
    gdox_error_clear(error);
    if (ctx != NULL) {
        if (ctx->fd >= 0) {
            close(ctx->fd);
        }
        free(ctx);
    }
    return true;
}

static const gdox_scsi_transport_ops k_remote_ops = {
    .command_in = remote_command_in,
    .command_out = remote_command_out,
    .command_none = remote_command_none,
    .reset = remote_reset,
    .close = remote_close,
    .prepare_close = NULL,
    .last_sense = remote_last_sense,
    .device_present = remote_device_present,
};

static int connect_tcp(const char *host_port, gdox_error *error)
{
    const char *colon = strrchr(host_port, ':');
    char host[64];
    unsigned long port;
    char *end = NULL;
    struct sockaddr_in addr;
    int fd;

    if (colon == NULL || colon == host_port || (size_t)(colon - host_port) >= sizeof(host)) {
        gdox_error_set(error, GDOX_ERROR_INVALID_ARGUMENT, "invalid tcp endpoint (expected tcp://127.0.0.1:PORT)");
        return -1;
    }
    memcpy(host, host_port, (size_t)(colon - host_port));
    host[colon - host_port] = '\0';
    port = strtoul(colon + 1, &end, 10);
    if (end == NULL || *end != '\0' || port == 0UL || port > 65535UL) {
        gdox_error_set(error, GDOX_ERROR_INVALID_ARGUMENT, "invalid tcp port");
        return -1;
    }
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        gdox_error_set(error, GDOX_ERROR_INVALID_ARGUMENT, "tcp endpoint must be a numeric IPv4 address");
        return -1;
    }
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        set_errorf(error, GDOX_ERROR_IO, "socket() failed: %s", strerror(errno));
        return -1;
    }
    if (connect(fd, (const struct sockaddr *)&addr, sizeof(addr)) != 0) {
        set_errorf(error, GDOX_ERROR_IO, "connect(%s) failed: %s", host_port, strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

static int connect_unix(const char *path, gdox_error *error)
{
    struct sockaddr_un addr;
    int fd;

    if (strlen(path) >= sizeof(addr.sun_path)) {
        gdox_error_set(error, GDOX_ERROR_INVALID_ARGUMENT, "Unix socket path is too long");
        return -1;
    }
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, path, strlen(path) + 1U);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        set_errorf(error, GDOX_ERROR_IO, "socket() failed: %s", strerror(errno));
        return -1;
    }
    if (connect(fd, (const struct sockaddr *)&addr, sizeof(addr)) != 0) {
        set_errorf(error, GDOX_ERROR_IO, "connect(%s) failed: %s", path, strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

bool gdox_remote_scsi_transport_open(
    const char *endpoint,
    gdox_scsi_transport *transport,
    gdox_error *error
)
{
    gdox_remote_context *ctx;
    int fd;

    gdox_error_clear(error);
    if (endpoint == NULL || endpoint[0] == '\0' || transport == NULL) {
        gdox_error_set(error, GDOX_ERROR_INVALID_ARGUMENT, "endpoint and transport output are required");
        return false;
    }
    if (strncmp(endpoint, "tcp://", 6U) == 0) {
        fd = connect_tcp(endpoint + 6U, error);
    } else {
        fd = connect_unix(endpoint, error);
    }
    if (fd < 0) {
        return false;
    }
    (void)set_socket_timeout(fd, 15000U);

    ctx = (gdox_remote_context *)calloc(1U, sizeof(*ctx));
    if (ctx == NULL) {
        close(fd);
        gdox_error_set(error, GDOX_ERROR_INTERNAL, "failed to allocate remote transport");
        return false;
    }
    ctx->fd = fd;
    ctx->next_request_id = 1U;
    transport->context = ctx;
    transport->ops = &k_remote_ops;
    return true;
}

#endif
