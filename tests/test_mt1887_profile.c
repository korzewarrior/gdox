#include "platform/mt1887_profile.h"

#include "gdox/optical.h"
#include "test.h"

#include <string.h>

int gdox_test_failures = 0;

static void run(void)
{
    const gdox_mt1887_profile *gp63 = gdox_mt1887_profile_find(
        GDOX_USB_BOT_GP63,
        GDOX_GP63_SCSI_VENDOR,
        GDOX_GP63_SCSI_MODEL,
        GDOX_GP63_SCSI_REVISION
    );
    const gdox_mt1887_profile *rf01 = gdox_mt1887_profile_find(
        GDOX_USB_BOT_GP63_RF01, GDOX_GP63_SCSI_VENDOR,
        GDOX_GP63_SCSI_MODEL, "RF01"
    );
    const gdox_mt1887_profile *gp65 = gdox_mt1887_profile_find(
        GDOX_USB_BOT_GP65,
        GDOX_GP65_SCSI_VENDOR,
        GDOX_GP65_SCSI_MODEL,
        GDOX_GP65_SCSI_REVISION
    );
    const gdox_mt1887_profile *sp80 = gdox_mt1887_profile_find(
        GDOX_USB_BOT_SP80,
        GDOX_SP80_SCSI_VENDOR,
        GDOX_SP80_SCSI_MODEL,
        GDOX_SP80_SCSI_REVISION
    );

    GDOX_TEST_CHECK(rf01 != NULL);
    if (rf01 == NULL) {
        return;
    }
    GDOX_TEST_CHECK(gp63 != NULL);
    GDOX_TEST_CHECK(gp65 != NULL);
    GDOX_TEST_CHECK(sp80 != NULL);
    GDOX_TEST_CHECK(gdox_mt1887_profile_find(
        GDOX_USB_BOT_GP65,
        GDOX_GP65_SCSI_VENDOR,
        GDOX_GP65_SCSI_MODEL,
        "PB01"
    ) == NULL);
    GDOX_TEST_CHECK(gdox_mt1887_profile_find(
        GDOX_USB_BOT_GP63,
        GDOX_GP65_SCSI_VENDOR,
        GDOX_GP65_SCSI_MODEL,
        GDOX_GP65_SCSI_REVISION
    ) == NULL);
    GDOX_TEST_CHECK(gdox_mt1887_profile_find(
        GDOX_USB_BOT_GP08,
        GDOX_GP08_SCSI_VENDOR,
        GDOX_GP08_SCSI_MODEL,
        GDOX_GP08_SCSI_REVISION
    ) == NULL);
    GDOX_TEST_CHECK(gdox_mt1887_profile_find(
        GDOX_USB_BOT_SP80,
        GDOX_SP80_SCSI_VENDOR,
        GDOX_SP80_SCSI_MODEL,
        "RF03"
    ) == NULL);
    if (gp63 == NULL || gp65 == NULL || sp80 == NULL) {
        return;
    }
    GDOX_TEST_CHECK(gp63->capacity_addresses[0] == 0x8538U);
    GDOX_TEST_CHECK(gp63->geometry_addresses[0] == 0x8be2U);
    GDOX_TEST_CHECK(rf01->auxiliary_present && rf01->auxiliary_read_only);
    GDOX_TEST_CHECK(rf01->auxiliary_addresses[0] == 0x8a37U);
    GDOX_TEST_CHECK(rf01->manual_tray && rf01->retain_read_speed);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(rf01, false) == 32U);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(rf01, true) == 32U);
    GDOX_TEST_CHECK(!gp63->auxiliary_present);
    GDOX_TEST_CHECK(gp65->capacity_addresses[0] == 0x8a37U);
    GDOX_TEST_CHECK(gp65->geometry_addresses[0] == 0x8be2U);
    GDOX_TEST_CHECK(gp65->auxiliary_present);
    GDOX_TEST_CHECK(gp65->auxiliary_addresses[0] == 0x8538U);
    GDOX_TEST_CHECK(memcmp(
        gp65->auxiliary,
        (const uint8_t[]){0x64U, 0x00U, 0x64U},
        3U
    ) == 0);
    GDOX_TEST_CHECK(sp80->capacity_addresses[0] == 0x8538U);
    GDOX_TEST_CHECK(sp80->geometry_addresses[0] == 0x8be2U);
    GDOX_TEST_CHECK(!sp80->auxiliary_present);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(gp63, false) == 128U);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(gp63, true) == 32U);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(gp65, false) == 128U);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(gp65, true) == 32U);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(sp80, false) == 32U);
    GDOX_TEST_CHECK(gdox_mt1887_max_read_blocks(sp80, true) == 32U);
}

int main(void)
{
    run();
    return gdox_test_failures == 0 ? 0 : 1;
}
