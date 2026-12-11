#include "core/nintendo_disc.h"

#include <stdio.h>
#include <string.h>

#define GDOX_NINTENDO_SEED_BITS 15U
#define GDOX_NINTENDO_EDC_BITS 32U

typedef enum gdox_nintendo_seed_solution {
    GDOX_NINTENDO_SEED_UNIQUE,
    GDOX_NINTENDO_SEED_INCONSISTENT,
    GDOX_NINTENDO_SEED_AMBIGUOUS,
} gdox_nintendo_seed_solution;

static uint32_t read_be_u24(const uint8_t *input)
{
    return (uint32_t)input[0] << 16U
        | (uint32_t)input[1] << 8U
        | (uint32_t)input[2];
}

static uint32_t read_be_u32(const uint8_t *input)
{
    return (uint32_t)input[0] << 24U
        | (uint32_t)input[1] << 16U
        | (uint32_t)input[2] << 8U
        | (uint32_t)input[3];
}

static uint32_t edc_table_value(uint8_t index)
{
    uint32_t value = (uint32_t)index << 24U;
    unsigned int bit;

    for (bit = 0U; bit < 8U; ++bit) {
        const bool high = (value & UINT32_C(0x80000000)) != 0U;
        value <<= 1U;
        if (high) {
            value ^= UINT32_C(0x80000011);
        }
    }
    return value;
}

static uint32_t edc_update(
    const uint32_t table[256],
    uint32_t edc,
    uint8_t value
)
{
    return table[(uint8_t)((edc >> 24U) ^ value)] ^ (edc << 8U);
}

void gdox_nintendo_edc_table_init(uint32_t table[256])
{
    unsigned int index;

    for (index = 0U; index < 256U; ++index) {
        table[index] = edc_table_value((uint8_t)index);
    }
}

static uint8_t lfsr_byte(uint16_t *state)
{
    uint8_t value = 0U;
    unsigned int bit;

    for (bit = 0U; bit < 8U; ++bit) {
        const uint16_t output = (uint16_t)(*state >> 14U);
        const uint16_t feedback =
            (uint16_t)(output ^ ((*state >> 10U) & 1U));
        *state = (uint16_t)(((*state << 1U) | feedback) & UINT16_C(0x7fff));
        value = (uint8_t)((value << 1U) | (uint8_t)output);
    }
    return value;
}

bool gdox_nintendo_frame_identity_matches(const uint8_t *frame, uint32_t lba)
{
    return (frame[0] & 1U) == 0U
        && read_be_u24(frame + 1U) == GDOX_NINTENDO_PHYSICAL_BASE + lba;
}

bool gdox_nintendo_raw_block_identity_matches(
    const uint8_t raw[GDOX_NINTENDO_RAW_BLOCK_BYTES],
    uint32_t lba
)
{
    uint32_t index;

    for (index = 0U; index < GDOX_NINTENDO_SECTORS_PER_BLOCK; ++index) {
        if (!gdox_nintendo_frame_identity_matches(
                raw + (size_t)index * GDOX_NINTENDO_CACHE_RECORD_BYTES,
                lba + index
            )) {
            return false;
        }
    }
    return true;
}

static uint32_t decoded_frame_edc(
    const uint32_t table[256],
    const uint8_t *frame,
    uint16_t seed,
    uint8_t *output
)
{
    uint16_t lfsr = seed;
    uint32_t edc = 0U;
    size_t index;

    for (index = 0U; index < 12U; ++index) {
        edc = edc_update(table, edc, frame[index]);
    }
    if (output != NULL) {
        memcpy(output, frame + 6U, 6U);
    }
    for (index = 0U; index < GDOX_LOGICAL_SECTOR_BYTES; ++index) {
        const uint8_t decoded =
            (uint8_t)(frame[12U + index] ^ lfsr_byte(&lfsr));
        edc = edc_update(table, edc, decoded);
        if (output != NULL && index < GDOX_LOGICAL_SECTOR_BYTES - 6U) {
            output[6U + index] = decoded;
        }
    }
    return edc;
}

static bool decode_frame(
    const uint32_t table[256],
    const uint8_t *frame,
    uint16_t seed,
    uint8_t *output
)
{
    return decoded_frame_edc(table, frame, seed, output)
        == read_be_u32(frame + 2060U);
}

static gdox_nintendo_seed_solution solve_frame_seed(
    const uint32_t table[256],
    const uint8_t *frame,
    uint16_t *seed
)
{
    const uint32_t coefficient_mask =
        (UINT32_C(1) << GDOX_NINTENDO_SEED_BITS) - UINT32_C(1);
    const uint32_t right_hand_side =
        UINT32_C(1) << GDOX_NINTENDO_SEED_BITS;
    uint32_t columns[GDOX_NINTENDO_SEED_BITS];
    uint32_t equations[GDOX_NINTENDO_EDC_BITS];
    uint8_t pivot_columns[GDOX_NINTENDO_SEED_BITS];
    const uint32_t baseline = decoded_frame_edc(table, frame, 0U, NULL);
    const uint32_t target = read_be_u32(frame + 2060U) ^ baseline;
    unsigned int variable;
    unsigned int output_bit;
    unsigned int rank = 0U;
    uint16_t result = 0U;

    /* LFSR and EDC are linear over GF(2): solve each seed bit's EDC column. */
    for (variable = 0U; variable < GDOX_NINTENDO_SEED_BITS; ++variable) {
        columns[variable] = decoded_frame_edc(
            table,
            frame,
            (uint16_t)(UINT16_C(1) << variable),
            NULL
        ) ^ baseline;
    }
    for (output_bit = 0U; output_bit < GDOX_NINTENDO_EDC_BITS; ++output_bit) {
        uint32_t equation =
            ((target >> output_bit) & UINT32_C(1)) << GDOX_NINTENDO_SEED_BITS;

        for (variable = 0U; variable < GDOX_NINTENDO_SEED_BITS; ++variable) {
            equation |=
                ((columns[variable] >> output_bit) & UINT32_C(1)) << variable;
        }
        equations[output_bit] = equation;
    }
    for (variable = 0U; variable < GDOX_NINTENDO_SEED_BITS; ++variable) {
        unsigned int pivot;
        unsigned int row;

        for (pivot = rank; pivot < GDOX_NINTENDO_EDC_BITS; ++pivot) {
            if ((equations[pivot] & (UINT32_C(1) << variable)) != 0U) {
                break;
            }
        }
        if (pivot == GDOX_NINTENDO_EDC_BITS) {
            continue;
        }
        if (pivot != rank) {
            const uint32_t temporary = equations[rank];
            equations[rank] = equations[pivot];
            equations[pivot] = temporary;
        }
        pivot_columns[rank] = (uint8_t)variable;
        for (row = 0U; row < GDOX_NINTENDO_EDC_BITS; ++row) {
            if (row != rank
                && (equations[row] & (UINT32_C(1) << variable)) != 0U) {
                equations[row] ^= equations[rank];
            }
        }
        ++rank;
    }
    for (output_bit = 0U; output_bit < GDOX_NINTENDO_EDC_BITS; ++output_bit) {
        if ((equations[output_bit] & coefficient_mask) == 0U
            && (equations[output_bit] & right_hand_side) != 0U) {
            return GDOX_NINTENDO_SEED_INCONSISTENT;
        }
    }
    if (rank != GDOX_NINTENDO_SEED_BITS) {
        return GDOX_NINTENDO_SEED_AMBIGUOUS;
    }
    for (variable = 0U; variable < rank; ++variable) {
        if ((equations[variable] & right_hand_side) != 0U) {
            result |= (uint16_t)(UINT16_C(1) << pivot_columns[variable]);
        }
    }
    *seed = result;
    return GDOX_NINTENDO_SEED_UNIQUE;
}

bool gdox_nintendo_decode_block(
    const uint32_t edc_table[256],
    const uint8_t raw[GDOX_NINTENDO_RAW_BLOCK_BYTES],
    uint32_t lba,
    uint8_t output[GDOX_NINTENDO_LOGICAL_BLOCK_BYTES],
    gdox_error *error
)
{
    gdox_nintendo_seed_solution solution;
    uint32_t index;
    uint16_t seed;

    if (!gdox_nintendo_raw_block_identity_matches(raw, lba)) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_SOURCE,
            "cache did not contain the requested Nintendo sector sequence"
        );
        return false;
    }
    solution = solve_frame_seed(edc_table, raw, &seed);
    if (solution != GDOX_NINTENDO_SEED_UNIQUE) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_SOURCE,
            solution == GDOX_NINTENDO_SEED_INCONSISTENT
                ? "cache frame has no valid Nintendo scrambling seed"
                : "cache frame has an ambiguous Nintendo scrambling seed"
        );
        return false;
    }
    for (index = 0U; index < GDOX_NINTENDO_SECTORS_PER_BLOCK; ++index) {
        const uint8_t *frame =
            raw + (size_t)index * GDOX_NINTENDO_CACHE_RECORD_BYTES;
        uint8_t *sector = output == NULL
            ? NULL
            : output + (size_t)index * GDOX_LOGICAL_SECTOR_BYTES;

        if (!gdox_nintendo_frame_identity_matches(frame, lba + index)
            || !decode_frame(edc_table, frame, seed, sector)) {
            gdox_error_set(
                error,
                GDOX_ERROR_INVALID_SOURCE,
                "cache block failed Nintendo EDC validation"
            );
            return false;
        }
    }
    return true;
}

/* DVD outer parity is RS(208,192) over GF(256), polynomial 0x11d. */
static size_t po_byte_offset(size_t row, size_t column)
{
    if (row < 192U) {
        return (row / 12U) * GDOX_NINTENDO_CACHE_RECORD_BYTES
            + (row % 12U) * 172U + column;
    }
    return (row - 192U) * GDOX_NINTENDO_CACHE_RECORD_BYTES
        + GDOX_NINTENDO_FRAME_BYTES + column;
}

static uint8_t gf_multiply(
    uint8_t a,
    uint8_t b,
    const uint8_t exponent[510],
    const uint8_t logarithm[256]
)
{
    return a != 0U && b != 0U
        ? exponent[(unsigned int)logarithm[a] + logarithm[b]]
        : 0U;
}

static bool correct_po_column(
    uint8_t raw[GDOX_NINTENDO_RAW_BLOCK_BYTES],
    size_t column,
    const uint8_t syndrome[16],
    const uint8_t exponent[510],
    const uint8_t logarithm[256]
)
{
    uint8_t locator[17] = {1U};
    uint8_t previous[17] = {1U};
    unsigned int degree = 0U;
    unsigned int shift = 1U;
    uint8_t last_discrepancy = 1U;
    unsigned int positions[8];
    unsigned int powers[8];
    unsigned int count = 0U;
    uint8_t matrix[8][9] = {{0}};

    for (unsigned int n = 0U; n < 16U; ++n) {
        uint8_t discrepancy = syndrome[n];
        for (unsigned int i = 1U; i <= degree; ++i) {
            discrepancy ^=
                gf_multiply(locator[i], syndrome[n - i], exponent, logarithm);
        }
        if (discrepancy == 0U) {
            ++shift;
            continue;
        }
        uint8_t saved[17];
        memcpy(saved, locator, sizeof(saved));
        const uint8_t scale = exponent[(unsigned int)logarithm[discrepancy]
            + 255U - logarithm[last_discrepancy]];
        for (unsigned int i = 0U; i + shift <= 16U; ++i) {
            locator[i + shift] ^=
                gf_multiply(scale, previous[i], exponent, logarithm);
        }
        if (2U * degree <= n) {
            degree = n + 1U - degree;
            memcpy(previous, saved, sizeof(previous));
            last_discrepancy = discrepancy;
            shift = 1U;
        } else {
            ++shift;
        }
    }
    if (degree == 0U || degree > 8U) {
        return false;
    }
    for (unsigned int row = 0U; row < 208U; ++row) {
        const unsigned int power = 207U - row;
        const uint8_t inverse = exponent[(255U - power) % 255U];
        uint8_t value = locator[degree];
        for (unsigned int i = degree; i > 0U; --i) {
            value = gf_multiply(value, inverse, exponent, logarithm)
                ^ locator[i - 1U];
        }
        if (value != 0U) {
            continue;
        }
        if (count >= degree) {
            return false;
        }
        positions[count] = row;
        powers[count++] = power;
    }
    if (count != degree) {
        return false;
    }
    for (unsigned int row = 0U; row < count; ++row) {
        for (unsigned int col = 0U; col < count; ++col) {
            matrix[row][col] = exponent[(row * powers[col]) % 255U];
        }
        matrix[row][count] = syndrome[row];
    }
    for (unsigned int col = 0U; col < count; ++col) {
        unsigned int pivot = col;
        while (pivot < count && matrix[pivot][col] == 0U) {
            ++pivot;
        }
        if (pivot == count) {
            return false;
        }
        if (pivot != col) {
            for (unsigned int i = 0U; i <= count; ++i) {
                const uint8_t tmp = matrix[pivot][i];
                matrix[pivot][i] = matrix[col][i];
                matrix[col][i] = tmp;
            }
        }
        const uint8_t inverse = exponent[255U - logarithm[matrix[col][col]]];
        for (unsigned int i = col; i <= count; ++i) {
            matrix[col][i] =
                gf_multiply(matrix[col][i], inverse, exponent, logarithm);
        }
        for (unsigned int row = 0U; row < count; ++row) {
            if (row == col) {
                continue;
            }
            const uint8_t scale = matrix[row][col];
            for (unsigned int i = col; i <= count; ++i) {
                matrix[row][i] ^=
                    gf_multiply(scale, matrix[col][i], exponent, logarithm);
            }
        }
    }
    for (unsigned int root = 0U; root < 16U; ++root) {
        uint8_t value = 0U;
        for (unsigned int i = 0U; i < count; ++i) {
            value ^= gf_multiply(
                matrix[i][count],
                exponent[(root * powers[i]) % 255U],
                exponent,
                logarithm
            );
        }
        if (value != syndrome[root]) {
            return false;
        }
    }
    for (unsigned int i = 0U; i < count; ++i) {
        raw[po_byte_offset(positions[i], column)] ^= matrix[i][count];
    }
    return true;
}

bool gdox_nintendo_correct_outer_parity(
    uint8_t raw[GDOX_NINTENDO_RAW_BLOCK_BYTES]
)
{
    uint8_t exponent[510];
    uint8_t logarithm[256] = {0};
    unsigned int value = 1U;

    for (unsigned int i = 0U; i < 255U; ++i) {
        exponent[i] = (uint8_t)value;
        logarithm[value] = (uint8_t)i;
        value <<= 1U;
        if ((value & 256U) != 0U) {
            value ^= 0x11dU;
        }
    }
    for (unsigned int i = 255U; i < 510U; ++i) {
        exponent[i] = exponent[i - 255U];
    }
    for (size_t column = 0U; column < 172U; ++column) {
        uint8_t syndrome[16] = {0};
        uint8_t nonzero = 0U;
        for (size_t row = 0U; row < 208U; ++row) {
            const uint8_t symbol = raw[po_byte_offset(row, column)];
            for (unsigned int root = 0U; root < 16U; ++root) {
                syndrome[root] =
                    gf_multiply(syndrome[root], exponent[root],
                        exponent, logarithm) ^ symbol;
            }
        }
        for (unsigned int root = 0U; root < 16U; ++root) {
            nonzero |= syndrome[root];
        }
        if (nonzero == 0U) {
            continue;
        }
        if (!correct_po_column(raw, column, syndrome, exponent, logarithm)) {
            return false;
        }
    }
    return true;
}

bool gdox_nintendo_identify_header(
    const uint8_t header[GDOX_NINTENDO_HEADER_BYTES],
    gdox_nintendo_disc_info *info,
    gdox_error *error
)
{
    const bool is_wii = read_be_u32(header + 0x18U) == GDOX_NINTENDO_WII_MAGIC
        && read_be_u32(header + 0x1cU) == 0U;
    const bool is_gc = !is_wii
        && read_be_u32(header + 0x1cU) == GDOX_NINTENDO_GAMECUBE_MAGIC;
    size_t index;

    gdox_error_clear(error);
    if (header == NULL || info == NULL) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_ARGUMENT,
            "Nintendo header and output info are required"
        );
        return false;
    }
    memset(info, 0, sizeof(*info));
    if (!is_wii && !is_gc) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_VOLUME,
            "disc header is not a valid GameCube or Wii disc"
        );
        return false;
    }
    info->kind = is_wii ? GDOX_NINTENDO_DISC_WII : GDOX_NINTENDO_DISC_GAMECUBE;
    for (index = 0U; index < 6U; ++index) {
        const uint8_t c = header[index];
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')
            || (c >= 'a' && c <= 'z')) {
            info->game_id[index] = (char)c;
        } else {
            info->game_id[0] = '\0';
            break;
        }
    }
    info->game_id[6] = '\0';
    for (index = 0U;
         index + 1U < sizeof(info->title) && index < 0x3e0U
             && header[0x20U + index] != 0U;
         ++index) {
        const uint8_t c = header[0x20U + index];
        info->title[index] = c >= 0x20U && c < 0x7fU ? (char)c : '?';
    }
    info->title[index] = '\0';
    if (index == 0U) {
        (void)snprintf(
            info->title,
            sizeof(info->title),
            "%s",
            is_wii ? "Wii disc" : "GameCube disc"
        );
    }
    return true;
}

bool gdox_nintendo_validate_wii_layout(
    gdox_nintendo_read_bytes_fn reader,
    void *context,
    uint64_t total_sectors,
    gdox_error *error
)
{
    uint8_t groups[32];
    uint8_t entries[32 * 8];
    uint8_t header[0x2c0];
    bool game = false;
    const uint64_t length = total_sectors * GDOX_LOGICAL_SECTOR_BYTES;

    gdox_error_clear(error);
    if (reader == NULL) {
        gdox_error_set(
            error,
            GDOX_ERROR_INVALID_ARGUMENT,
            "Wii layout reader is required"
        );
        return false;
    }
    if (!reader(context, UINT64_C(0x40000), groups, sizeof(groups), error)) {
        return false;
    }
    for (size_t group = 0U; group < 4U; ++group) {
        const uint32_t count = read_be_u32(groups + group * 8U);
        const uint64_t table =
            (uint64_t)read_be_u32(groups + group * 8U + 4U) * 4U;
        if (count == 0U) {
            continue;
        }
        if (count > 32U || table < UINT64_C(0x40020)
            || table > UINT64_C(0x50000) - (uint64_t)count * 8U) {
            gdox_error_set(
                error, GDOX_ERROR_INVALID_VOLUME, "Invalid Wii partition table"
            );
            return false;
        }
        if (!reader(context, table, entries, (size_t)count * 8U, error)) {
            return false;
        }
        for (uint32_t i = 0U; i < count; ++i) {
            const uint64_t offset =
                (uint64_t)read_be_u32(entries + i * 8U) * 4U;
            const uint32_t type = read_be_u32(entries + i * 8U + 4U);
            if (offset < UINT64_C(0x50000)
                || offset % UINT64_C(0x8000) != 0U) {
                gdox_error_set(
                    error,
                    GDOX_ERROR_INVALID_VOLUME,
                    "Invalid Wii partition offset"
                );
                return false;
            }
            if (offset > length - sizeof(header)) {
                gdox_error_set(
                    error,
                    GDOX_ERROR_UNSUPPORTED,
                    "Wii dual-layer discs are not supported by this reader"
                );
                return false;
            }
            if (!reader(context, offset, header, sizeof(header), error)) {
                return false;
            }
            const uint64_t data =
                (uint64_t)read_be_u32(header + 0x2b8U) * 4U;
            const uint64_t size =
                (uint64_t)read_be_u32(header + 0x2bcU) * 4U;
            if (data < UINT64_C(0x20000) || data % UINT64_C(0x8000) != 0U
                || size == 0U || size % UINT64_C(0x8000) != 0U) {
                gdox_error_set(
                    error,
                    GDOX_ERROR_INVALID_VOLUME,
                    "Invalid Wii partition size"
                );
                return false;
            }
            if (data > length - offset || size > length - offset - data) {
                gdox_error_set(
                    error,
                    GDOX_ERROR_UNSUPPORTED,
                    "Wii dual-layer discs are not supported by this reader"
                );
                return false;
            }
            game = game || type == 0U;
        }
    }
    if (!game) {
        gdox_error_set(
            error, GDOX_ERROR_INVALID_VOLUME, "Wii disc has no game partition"
        );
        return false;
    }
    return true;
}
