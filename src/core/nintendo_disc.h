#ifndef GDOX_CORE_NINTENDO_DISC_H
#define GDOX_CORE_NINTENDO_DISC_H

#include "gdox/error.h"
#include "gdox/source.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GDOX_NINTENDO_PHYSICAL_BASE UINT32_C(0x30000)
#define GDOX_NINTENDO_FRAME_BYTES 2064U
#define GDOX_NINTENDO_CACHE_RECORD_BYTES 2236U
#define GDOX_NINTENDO_SECTORS_PER_BLOCK 16U
#define GDOX_NINTENDO_RAW_BLOCK_BYTES \
    (GDOX_NINTENDO_SECTORS_PER_BLOCK * GDOX_NINTENDO_CACHE_RECORD_BYTES)
#define GDOX_NINTENDO_LOGICAL_BLOCK_BYTES \
    (GDOX_NINTENDO_SECTORS_PER_BLOCK * GDOX_LOGICAL_SECTOR_BYTES)
#define GDOX_NINTENDO_GAMECUBE_MAGIC UINT32_C(0xc2339f3d)
#define GDOX_NINTENDO_WII_MAGIC UINT32_C(0x5d1c9ea3)
#define GDOX_NINTENDO_HEADER_BYTES 0x400U

typedef enum gdox_nintendo_disc_kind {
    GDOX_NINTENDO_DISC_NONE = 0,
    GDOX_NINTENDO_DISC_GAMECUBE,
    GDOX_NINTENDO_DISC_WII,
} gdox_nintendo_disc_kind;

typedef struct gdox_nintendo_disc_info {
    gdox_nintendo_disc_kind kind;
    char game_id[7];
    char title[256];
} gdox_nintendo_disc_info;

typedef bool (*gdox_nintendo_read_bytes_fn)(
    void *context,
    uint64_t offset,
    uint8_t *output,
    size_t bytes,
    gdox_error *error
);

void gdox_nintendo_edc_table_init(uint32_t table[256]);
bool gdox_nintendo_frame_identity_matches(const uint8_t *frame, uint32_t lba);
bool gdox_nintendo_raw_block_identity_matches(
    const uint8_t raw[GDOX_NINTENDO_RAW_BLOCK_BYTES],
    uint32_t lba
);
bool gdox_nintendo_decode_block(
    const uint32_t edc_table[256],
    const uint8_t raw[GDOX_NINTENDO_RAW_BLOCK_BYTES],
    uint32_t lba,
    uint8_t output[GDOX_NINTENDO_LOGICAL_BLOCK_BYTES],
    gdox_error *error
);
bool gdox_nintendo_correct_outer_parity(
    uint8_t raw[GDOX_NINTENDO_RAW_BLOCK_BYTES]
);
bool gdox_nintendo_identify_header(
    const uint8_t header[GDOX_NINTENDO_HEADER_BYTES],
    gdox_nintendo_disc_info *info,
    gdox_error *error
);
bool gdox_nintendo_validate_wii_layout(
    gdox_nintendo_read_bytes_fn reader,
    void *context,
    uint64_t total_sectors,
    gdox_error *error
);

#ifdef __cplusplus
}
#endif

#endif
