/* loadcom.h — byte-exact Intel HEX -> .COM loader (mirrors DRI LOAD RELOC/SETMEM).
 *
 * The inverse of hexout.c: consumes the Intel HEX text an assembler emits and
 * reconstructs the executable .COM image exactly as CP/M's LOAD.COM does.
 *
 * LOAD reads Intel HEX DATA records `:` LL AAAA TT data… CC:
 *   - the record TYPE byte is read but ignored;
 *   - a zero byte-count record (`:00…`) terminates the stream (there is no
 *     dependence on the classic :00000001FF EOF record);
 *   - AAAA is big-endian; only uppercase 0-9 A-F are accepted (READHEX);
 *   - the checksum is two's complement: (LL+Ahi+Alo+TT+Σdata+CC) & 0FFH == 0.
 * The .COM image begins at 0100H (the TPA), is written in 128-byte records and
 * padded to a 128-byte boundary, so its size is always P*128. Forward address
 * gaps are zero-filled; an address below the already-flushed window is the fatal
 * INVERTED LOAD ADDRESS. LOAD's sliding MBUFF/L window is reproduced faithfully
 * so the record count P (RECORDS WRITTEN) and padding match byte-for-byte.
 */
#ifndef DRASM_LOADCOM_H
#define DRASM_LOADCOM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Transient Program Area: every .COM image loads and begins here. */
#define DRASM_LOAD_TPA 0x0100u

/* Parse errors surfaced by drasm_load_run(), mirroring RELOC's abort paths. */
typedef enum {
    DRASM_LOAD_OK = 0,
    DRASM_LOAD_ERR_HEX_DIGIT, /* READHEX saw a non-[0-9A-F] digit (INVALID HEX) */
    DRASM_LOAD_ERR_CHECKSUM,  /* record checksum did not sum to zero            */
    DRASM_LOAD_ERR_INVERTED   /* a record addressed below the flushed window    */
} drasm_load_error_t;

/* Result of a load: the four console statistics plus the derived COM size, and
 * (on error) the DIAGNOSE addresses. All addresses are 16-bit like LOAD's. */
typedef struct {
    uint16_t first_addr;         /* SA: address of the first data record       */
    uint16_t last_addr;          /* FA: address of the last byte loaded         */
    uint16_t bytes_read;         /* NB: Σ record byte-counts (16-bit, wraps)    */
    unsigned records;            /* P:  128-byte records written (RECORDS)      */
    size_t   com_size;           /* records * 128: the .COM file length         */
    drasm_load_error_t error;    /* DRASM_LOAD_OK unless parsing aborted        */
    uint16_t err_load_addr;      /* DIAGNOSE "LOAD  ADDRESS": failing record TA */
    uint16_t err_addr;           /* DIAGNOSE "ERROR ADDRESS": current LA        */
} drasm_load_result_t;

/* Parse `len` bytes of Intel HEX text at `hex` into `image` (a full 64K memory,
 * zero-filled by this call). The .COM payload is image[0x0100 .. 0x0100+com_size).
 * Returns 0 on success; on a parse error returns non-zero with r->error set and
 * r->err_load_addr / r->err_addr populated for the DIAGNOSE dump. */
int drasm_load_run(const char *hex, size_t len, uint8_t *image,
                   drasm_load_result_t *r);

/* Print the four success statistics (FIRST/LAST/BYTES/RECORDS) to `out`, with
 * the verbatim DRI labels and spacing. Console-only; never a byte-tested file. */
void drasm_load_print_stats(FILE *out, const drasm_load_result_t *r);

/* --- CLI (the LOAD analogue of drasm_config_t) --------------------------- */

/* Resolved command line for one load: read hex_path, write com_path. */
typedef struct {
    char *hex_path; /* owned; input .HEX path  */
    char *com_path; /* owned; output .COM path */
} drasm_load_config_t;

/* Parse argv into cfg. Returns 0 on success, 1 for help (clean), 2 on usage
 * error (message already printed to stderr). Frees with drasm_load_config_free. */
int  drasm_parse_load_args(int argc, char **argv, drasm_load_config_t *cfg);
void drasm_load_config_free(drasm_load_config_t *cfg);

#endif /* DRASM_LOADCOM_H */
