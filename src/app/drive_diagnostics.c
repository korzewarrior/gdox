#include "app/drive_diagnostics.h"

#include "gdox/optical.h"

#include <stdio.h>
#include <string.h>

typedef struct report_writer {
    char *buffer;
    size_t capacity;
    size_t length;
    bool overflow;
} report_writer;

static void writer_append_raw(report_writer *writer, const char *text)
{
    size_t bytes;

    if (writer->overflow || text == NULL) {
        return;
    }
    bytes = strlen(text);
    if (bytes >= writer->capacity - writer->length) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->buffer + writer->length, text, bytes);
    writer->length += bytes;
    writer->buffer[writer->length] = '\0';
}

static void writer_append_json_string(report_writer *writer, const char *text)
{
    const unsigned char *cursor = (const unsigned char *)(text != NULL ? text : "");
    char escaped[8];

    writer_append_raw(writer, "\"");
    while (*cursor != '\0' && !writer->overflow) {
        const unsigned char c = *cursor++;
        if (c == '"') {
            writer_append_raw(writer, "\\\"");
        } else if (c == '\\') {
            writer_append_raw(writer, "\\\\");
        } else if (c == '\n') {
            writer_append_raw(writer, "\\n");
        } else if (c == '\r') {
            writer_append_raw(writer, "\\r");
        } else if (c == '\t') {
            writer_append_raw(writer, "\\t");
        } else if (c < 0x20U) {
            (void)snprintf(escaped, sizeof(escaped), "\\u%04x", (unsigned int)c);
            writer_append_raw(writer, escaped);
        } else {
            escaped[0] = (char)c;
            escaped[1] = '\0';
            writer_append_raw(writer, escaped);
        }
    }
    writer_append_raw(writer, "\"");
}

static const char *host_platform_name(void)
{
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#elif defined(__linux__)
    return "linux";
#else
    return "unknown";
#endif
}

static const char *connection_name(gdox_optical_connection connection)
{
    switch (connection) {
        case GDOX_OPTICAL_CONNECTION_USB:
            return "usb";
        case GDOX_OPTICAL_CONNECTION_SATA:
            return "sata";
        case GDOX_OPTICAL_CONNECTION_OTHER:
            return "other";
        case GDOX_OPTICAL_CONNECTION_UNKNOWN:
            return "unknown";
    }
    return "unknown";
}

static bool format_device_list(
    const gdox_optical_device *devices,
    size_t count,
    const char *inventory_notice,
    char *output,
    size_t capacity
)
{
    report_writer writer = {output, capacity, 0U, false};
    size_t index;

    if (output == NULL || capacity < 64U) {
        return false;
    }
    output[0] = '\0';
    writer_append_raw(&writer, "{\n  \"schema\": \"gdox.drive-report/v2\",\n");
    writer_append_raw(&writer, "  \"gdox_version\": ");
    writer_append_json_string(&writer, GDOX_VERSION);
    writer_append_raw(&writer, ",\n  \"platform\": ");
    writer_append_json_string(&writer, host_platform_name());
    if (inventory_notice != NULL && inventory_notice[0] != '\0') {
        writer_append_raw(&writer, ",\n  \"inventory_notice\": ");
        writer_append_json_string(&writer, inventory_notice);
    }
    writer_append_raw(&writer, ",\n  \"drives\": [");
    for (index = 0U; index < count; ++index) {
        const gdox_optical_device *device = &devices[index];
        const bool supported = device->drive != GDOX_OPTICAL_DRIVE_NONE;
        writer_append_raw(&writer, index == 0U ? "\n    {" : ",\n    {");
        writer_append_raw(&writer, "\n      \"name\": ");
        writer_append_json_string(&writer, device->name);
        writer_append_raw(&writer, ",\n      \"connection\": ");
        writer_append_json_string(&writer, connection_name(device->connection));
        writer_append_raw(&writer, ",\n      \"supported\": ");
        writer_append_raw(&writer, supported ? "true" : "false");
        if (supported) {
            writer_append_raw(&writer, ",\n      \"profile\": ");
            writer_append_json_string(&writer, gdox_optical_drive_name(device->drive));
        }
        writer_append_raw(&writer, ",\n      \"accessible\": ");
        writer_append_raw(&writer, device->accessible ? "true" : "false");
        writer_append_raw(&writer, ",\n      \"media_status_known\": ");
        writer_append_raw(&writer, device->media_status_known ? "true" : "false");
        writer_append_raw(&writer, ",\n      \"media_present\": ");
        writer_append_raw(&writer, device->media_present ? "true" : "false");
        writer_append_raw(&writer, "\n    }");
    }
    writer_append_raw(&writer, count == 0U ? "]\n}\n" : "\n  ]\n}\n");
    return !writer.overflow;
}

bool gdox_drive_report_format(
    const gdox_app_snapshot *snapshot,
    char *output,
    size_t capacity
)
{
    gdox_optical_device devices[GDOX_OPTICAL_MAX_DEVICES];
    size_t count;
    size_t index;

    if (snapshot == NULL) {
        return false;
    }
    count = snapshot->optical_device_count;
    if (count > GDOX_OPTICAL_MAX_DEVICES) {
        count = GDOX_OPTICAL_MAX_DEVICES;
    }
    for (index = 0U; index < count; ++index) {
        devices[index] = snapshot->optical_devices[index].device;
    }
    return format_device_list(
        devices, count, snapshot->optical_inventory_notice, output, capacity
    );
}

bool gdox_drive_report_collect(
    char *output,
    size_t capacity,
    gdox_error *error
)
{
    gdox_optical_device devices[GDOX_OPTICAL_MAX_DEVICES];
    size_t count = 0U;
    gdox_error inventory_error;
    bool listed;

    gdox_error_clear(error);
    gdox_error_clear(&inventory_error);
    listed = gdox_optical_list_devices(
        devices, GDOX_OPTICAL_MAX_DEVICES, &count, true, &inventory_error
    );
    if (!format_device_list(
            devices,
            count,
            listed ? "" : inventory_error.message,
            output,
            capacity
        )) {
        gdox_error_set(
            error,
            GDOX_ERROR_INTERNAL,
            "drive diagnostic report exceeded buffer capacity"
        );
        return false;
    }
    return true;
}
