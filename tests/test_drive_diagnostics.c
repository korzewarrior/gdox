#include "app/drive_diagnostics.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void require(bool condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(1);
    }
}

static void test_formats_empty_and_populated_snapshots(void)
{
    gdox_app_snapshot *snapshot = (gdox_app_snapshot *)calloc(1U, sizeof(*snapshot));
    char report[4096];

    require(snapshot != NULL, "snapshot allocation succeeded");
    require(gdox_drive_report_format(snapshot, report, sizeof(report)), "empty snapshot formats");
    require(strstr(report, "\"schema\": \"gdox.drive-report/v2\"") != NULL, "schema header present");
    require(strstr(report, "\"drives\": []") != NULL, "empty drives array present");

    snapshot->optical_device_count = 2U;
    snprintf(
        snapshot->optical_devices[0].device.id,
        sizeof(snapshot->optical_devices[0].device.id),
        "usb:0e8d:1887:SERIAL_SECRET_12345"
    );
    snprintf(
        snapshot->optical_devices[0].device.location,
        sizeof(snapshot->optical_devices[0].device.location),
        "/dev/sr0"
    );
    snprintf(
        snapshot->optical_devices[0].device.name,
        sizeof(snapshot->optical_devices[0].device.name),
        "HL-DT-ST DVDRAM GP63EX70 RF02"
    );
    snapshot->optical_devices[0].device.drive = GDOX_OPTICAL_DRIVE_GP63;
    snapshot->optical_devices[0].device.connection = GDOX_OPTICAL_CONNECTION_USB;
    snapshot->optical_devices[0].device.accessible = true;
    snapshot->optical_devices[0].device.media_status_known = true;
    snapshot->optical_devices[0].device.media_present = true;

    snprintf(
        snapshot->optical_devices[1].device.name,
        sizeof(snapshot->optical_devices[1].device.name),
        "Vendor \"Quoted\" \\ Drive\nLine2"
    );
    snapshot->optical_devices[1].device.drive = GDOX_OPTICAL_DRIVE_NONE;
    snapshot->optical_devices[1].device.connection = GDOX_OPTICAL_CONNECTION_SATA;
    snapshot->optical_devices[1].device.accessible = false;
    snprintf(
        snapshot->optical_inventory_notice,
        sizeof(snapshot->optical_inventory_notice),
        "Permission notice"
    );

    require(gdox_drive_report_format(snapshot, report, sizeof(report)), "populated snapshot formats");
    require(strstr(report, "HL-DT-ST DVDRAM GP63EX70 RF02") != NULL, "supported drive name present");
    require(strstr(report, "\"supported\": true") != NULL, "supported flag present");
    require(strstr(report, "\"profile\": \"") != NULL, "supported profile name present");
    require(strstr(report, "Vendor \\\"Quoted\\\" \\\\ Drive\\nLine2") != NULL, "JSON escaping works");
    require(strstr(report, "\"connection\": \"sata\"") != NULL, "SATA connection formatted");
    require(strstr(report, "\"inventory_notice\": \"Permission notice\"") != NULL, "notice present");
    require(strstr(report, "SERIAL_SECRET_12345") == NULL, "device id/serial must never leak");
    require(strstr(report, "/dev/sr0") == NULL, "host device path must never leak");

    require(!gdox_drive_report_format(snapshot, report, 32U), "small buffer rejects cleanly");
    require(!gdox_drive_report_format(NULL, report, sizeof(report)), "NULL snapshot rejects cleanly");

    free(snapshot);
}

int main(void)
{
    test_formats_empty_and_populated_snapshots();
    return 0;
}
