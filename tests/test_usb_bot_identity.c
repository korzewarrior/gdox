#include "platform/usb_bot_identity.h"

#include "gdox/optical.h"
#include "test.h"

#include <stddef.h>

int gdox_test_failures = 0;

typedef struct candidate {
    gdox_usb_bot_observed_identity identity;
    gdox_usb_bot_location location;
} candidate;

static size_t select_candidate(
    gdox_usb_bot_identity requested,
    const gdox_usb_bot_location *location,
    const candidate *candidates,
    size_t candidate_count
)
{
    size_t index;

    for (index = 0U; index < candidate_count; ++index) {
        if (gdox_usb_bot_candidate_matches(
                requested,
                location,
                &candidates[index].identity,
                &candidates[index].location
            )) {
            return index;
        }
    }
    return candidate_count;
}

static gdox_usb_bot_observed_identity observed_gp63(void)
{
    return (gdox_usb_bot_observed_identity){
        GDOX_GP63_USB_VENDOR_ID,
        GDOX_GP63_USB_PRODUCT_ID,
        GDOX_GP63_SCSI_VENDOR,
        GDOX_GP63_SCSI_MODEL,
        GDOX_GP63_SCSI_REVISION,
    };
}

static gdox_usb_bot_observed_identity observed_gp65(void)
{
    return (gdox_usb_bot_observed_identity){
        GDOX_GP65_USB_VENDOR_ID,
        GDOX_GP65_USB_PRODUCT_ID,
        GDOX_GP65_SCSI_VENDOR,
        GDOX_GP65_SCSI_MODEL,
        GDOX_GP65_SCSI_REVISION,
    };
}

static gdox_usb_bot_observed_identity observed_sp80(void)
{
    return (gdox_usb_bot_observed_identity){
        GDOX_SP80_USB_VENDOR_ID,
        GDOX_SP80_USB_PRODUCT_ID,
        GDOX_SP80_SCSI_VENDOR,
        GDOX_SP80_SCSI_MODEL,
        GDOX_SP80_SCSI_REVISION,
    };
}

static gdox_usb_bot_observed_identity observed_gp08(void)
{
    return (gdox_usb_bot_observed_identity){
        GDOX_GP08_USB_VENDOR_ID,
        GDOX_GP08_USB_PRODUCT_ID,
        GDOX_GP08_SCSI_VENDOR,
        GDOX_GP08_SCSI_MODEL,
        GDOX_GP08_SCSI_REVISION,
    };
}

static gdox_usb_bot_observed_identity observed_asus(void)
{
    return (gdox_usb_bot_observed_identity){
        GDOX_ASUS_USB_VENDOR_ID,
        GDOX_ASUS_USB_PRODUCT_ID,
        GDOX_ASUS_SCSI_VENDOR,
        GDOX_ASUS_SCSI_MODEL,
        GDOX_ASUS_SCSI_REVISION,
    };
}

static void run(void)
{
    const gdox_usb_bot_identity_spec *gp63 =
        gdox_usb_bot_identity_get(GDOX_USB_BOT_GP63);
    const gdox_usb_bot_identity_spec *gp65 =
        gdox_usb_bot_identity_get(GDOX_USB_BOT_GP65);
    const gdox_usb_bot_identity_spec *gp08 =
        gdox_usb_bot_identity_get(GDOX_USB_BOT_GP08);
    const gdox_usb_bot_identity_spec *asus =
        gdox_usb_bot_identity_get(GDOX_USB_BOT_ASUS_NR09);
    const gdox_usb_bot_identity_spec *sp80 =
        gdox_usb_bot_identity_get(GDOX_USB_BOT_SP80);
    gdox_usb_bot_observed_identity gp63_observed = observed_gp63();
    gdox_usb_bot_observed_identity gp65_observed = observed_gp65();
    gdox_usb_bot_observed_identity gp08_observed = observed_gp08();
    gdox_usb_bot_observed_identity asus_observed = observed_asus();
    gdox_usb_bot_observed_identity sp80_observed = observed_sp80();
    gdox_usb_bot_location gp63_location = {
        1U,
        7U,
        {2U, 3U},
        2U,
    };
    gdox_usb_bot_location gp65_location = {
        1U,
        8U,
        {2U, 4U},
        2U,
    };
    candidate candidates[2];
    gdox_usb_bot_identity recovery;

    GDOX_TEST_CHECK(gp63 != NULL);
    GDOX_TEST_CHECK(gp65 != NULL);
    GDOX_TEST_CHECK(gp08 != NULL);
    GDOX_TEST_CHECK(asus != NULL);
    GDOX_TEST_CHECK(sp80 != NULL);
    if (gp63 == NULL || gp65 == NULL || gp08 == NULL || asus == NULL
        || sp80 == NULL) {
        return;
    }
    GDOX_TEST_CHECK(gdox_usb_bot_recovery_identity(
        GDOX_GP63_USB_VENDOR_ID,
        GDOX_GP63_USB_PRODUCT_ID,
        &recovery
    ));
    GDOX_TEST_CHECK(recovery == GDOX_USB_BOT_GP63);
    GDOX_TEST_CHECK(gdox_usb_bot_recovery_identity(
        GDOX_GP08_USB_VENDOR_ID,
        GDOX_GP08_USB_PRODUCT_ID,
        &recovery
    ));
    GDOX_TEST_CHECK(recovery == GDOX_USB_BOT_GP08);
    GDOX_TEST_CHECK(gdox_usb_bot_recovery_identity(
        GDOX_ASUS_USB_VENDOR_ID,
        GDOX_ASUS_USB_PRODUCT_ID,
        &recovery
    ));
    GDOX_TEST_CHECK(recovery == GDOX_USB_BOT_ASUS_NR09);
    GDOX_TEST_CHECK(!gdox_usb_bot_recovery_identity(
        UINT16_C(0xffff), UINT16_C(0xffff), &recovery
    ));
    {
        gdox_usb_bot_observed_identity rf01 = observed_gp63();

        GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP63_RF01, &rf01));
        rf01.scsi_revision = "RF01";
        GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP63_RF01, &rf01));
        GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP63, &rf01));
        rf01.product_id++;
        GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP63_RF01, &rf01));
    }
    GDOX_TEST_CHECK(gp63->vendor_id == gp65->vendor_id);
    GDOX_TEST_CHECK(gp63->product_id == gp65->product_id);
    GDOX_TEST_CHECK(gp63->vendor_id == sp80->vendor_id);
    GDOX_TEST_CHECK(gp63->product_id == sp80->product_id);
    GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP63,
        &gp63_observed
    ));
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP65,
        &gp63_observed
    ));
    GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP65,
        &gp65_observed
    ));
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP63,
        &gp65_observed
    ));
    GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_SP80,
        &sp80_observed
    ));
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP63,
        &sp80_observed
    ));
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_SP80,
        &gp63_observed
    ));
    sp80_observed.scsi_revision = "RF03";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_SP80,
        &sp80_observed
    ));
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP65,
        NULL
    ));
    GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP08,
        &gp08_observed
    ));
    gp08_observed.scsi_revision = "JE02";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP08,
        &gp08_observed
    ));
    GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_ASUS_NR09,
        &asus_observed
    ));
    asus_observed.scsi_revision = "A203";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_ASUS_NR09,
        &asus_observed
    ));
    GDOX_TEST_CHECK(gdox_optical_drive_can_eject(
        GDOX_OPTICAL_DRIVE_GP63
    ));
    GDOX_TEST_CHECK(gdox_optical_drive_can_eject(
        GDOX_OPTICAL_DRIVE_GP65
    ));
    GDOX_TEST_CHECK(gdox_optical_drive_can_eject(
        GDOX_OPTICAL_DRIVE_GP08
    ));
    GDOX_TEST_CHECK(!gdox_optical_drive_can_eject(
        GDOX_OPTICAL_DRIVE_SP80
    ));
    GDOX_TEST_CHECK(!gdox_optical_drive_can_eject(
        GDOX_OPTICAL_DRIVE_ASUS_NR09
    ));
    GDOX_TEST_CHECK(!gdox_optical_drive_can_eject(
        GDOX_OPTICAL_DRIVE_NONE
    ));

    gp65_observed.scsi_revision = "PB01";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP65,
        &gp65_observed
    ));
    gp65_observed = observed_gp65();
    ++gp65_observed.product_id;
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP65,
        &gp65_observed
    ));
    gp65_observed = observed_gp65();
    gp65_observed.scsi_model = GDOX_GP63_SCSI_MODEL;
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP65,
        &gp65_observed
    ));
    gp65_observed = observed_gp65();
    gp65_observed.scsi_vendor = "HL-DT-SX";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(
        GDOX_USB_BOT_GP65,
        &gp65_observed
    ));

    candidates[0] = (candidate){observed_gp63(), gp63_location};
    candidates[1] = (candidate){observed_gp65(), gp65_location};
    GDOX_TEST_CHECK(select_candidate(
        GDOX_USB_BOT_GP65,
        NULL,
        candidates,
        1U
    ) == 1U);
    GDOX_TEST_CHECK(select_candidate(
        GDOX_USB_BOT_GP65,
        NULL,
        candidates,
        2U
    ) == 1U);
    GDOX_TEST_CHECK(select_candidate(
        GDOX_USB_BOT_GP65,
        &gp65_location,
        candidates,
        2U
    ) == 1U);

    candidates[1].location.address = 19U;
    GDOX_TEST_CHECK(gdox_usb_bot_location_matches(
        &gp65_location,
        &candidates[1].location
    ));
    GDOX_TEST_CHECK(select_candidate(
        GDOX_USB_BOT_GP65,
        &gp65_location,
        candidates,
        2U
    ) == 1U);

    candidates[1].identity = observed_gp63();
    GDOX_TEST_CHECK(select_candidate(
        GDOX_USB_BOT_GP65,
        NULL,
        candidates,
        2U
    ) == 2U);
    GDOX_TEST_CHECK(select_candidate(
        GDOX_USB_BOT_GP65,
        &gp65_location,
        candidates,
        2U
    ) == 2U);

    gp65_location.port_count = 0U;
    candidates[1].location.port_count = 0U;
    candidates[1].location.address = gp65_location.address;
    GDOX_TEST_CHECK(gdox_usb_bot_location_matches(
        &gp65_location,
        &candidates[1].location
    ));
    candidates[1].location.address = (uint8_t)(gp65_location.address + 1U);
    GDOX_TEST_CHECK(!gdox_usb_bot_location_matches(
        &gp65_location,
        &candidates[1].location
    ));
}

static void test_native_sata(void)
{
    gdox_usb_bot_identity recovered;
    const gdox_usb_bot_observed_identity native = {
        0U, 0U, "ASUS", "DRW-24D5MT", "2.00"
    };
    GDOX_TEST_CHECK(gdox_optical_native_sata_identity_matches(
        GDOX_SATA_ASUS_MT1862, "ASUS", "DRW-24D5MT", "2.00"));
    GDOX_TEST_CHECK(!gdox_optical_native_sata_identity_matches(
        GDOX_SATA_ASUS_MT1862, "ASUS", "DRW-24D5MT", "1.00"));
    GDOX_TEST_CHECK(!gdox_optical_native_sata_identity_matches(
        GDOX_SATA_ASUS_MT1862, "ASUS", "SDRW-08D1S-U", "2.00"));
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_SATA_ASUS_MT1862, &native));
    GDOX_TEST_CHECK(!gdox_usb_bot_recovery_identity(0U, 0U, &recovered));
}

static void test_gp57(void)
{
    gdox_usb_bot_observed_identity observed = {
        0x0e8dU, 0x1887U, "HL-DT-ST", "DVDRAM GP57EB40", "PB00"
    };
    GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP57, &observed));
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP65, &observed));
    GDOX_TEST_CHECK(!gdox_optical_identity_requires_windows(GDOX_USB_BOT_GP57));
    GDOX_TEST_CHECK(!gdox_optical_identity_requires_native_sata(GDOX_USB_BOT_GP57));
    observed.scsi_revision = "PB01";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP57, &observed));
    observed.scsi_revision = "PB00";
    observed.scsi_model = "DVDRAM GP65NB60";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP57, &observed));
    observed.scsi_model = "DVDRAM GP57EB40";
    observed.vendor_id = 0x1234U;
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_GP57, &observed));
}

static void test_ad7701h(void)
{
    gdox_usb_bot_observed_identity observed = {
        0x13fdU, 0x0840U, "hp", "DVD RW AD-7701H", "2.85"
    };
    GDOX_TEST_CHECK(gdox_usb_bot_identity_matches(GDOX_USB_BOT_AD7701H, &observed));
    GDOX_TEST_CHECK(!gdox_optical_identity_requires_windows(GDOX_USB_BOT_AD7701H));
    GDOX_TEST_CHECK(!gdox_optical_identity_requires_native_sata(GDOX_USB_BOT_AD7701H));
    observed.product_id = 0x1640U;
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_AD7701H, &observed));
    observed.product_id = 0x0840U;
    observed.scsi_revision = "2.86";
    GDOX_TEST_CHECK(!gdox_usb_bot_identity_matches(GDOX_USB_BOT_AD7701H, &observed));
}

int main(void)
{
    test_ad7701h();
    test_gp57();
    test_native_sata();
    run();
    return gdox_test_failures == 0 ? 0 : 1;
}
