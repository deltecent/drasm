/* drasm — native CP/M ASM 2.0-compatible assembler
 * Common types and configuration.
 */
#ifndef DRASM_DRASM_H
#define DRASM_DRASM_H

#include <stdint.h>
#include <stdio.h>

/* Banner emitted by the real assembler; we target VER 2.0 by default. The 2.1
 * banner is printed only under --asm21 (Mike Douglas's 2018 patch that also
 * bumped the version byte 0FB7h: '0'->'1'). */
#define DRASM_VERSION_BANNER    "CP/M ASSEMBLER - VER 2.0"
#define DRASM_VERSION_BANNER_21 "CP/M ASSEMBLER - VER 2.1"

/* Where a listing / hex stream is directed. */
typedef enum {
    OUT_FILE,     /* write to a named file            */
    OUT_CONSOLE,  /* write to stdout (p3 == 'X')      */
    OUT_SUPPRESS  /* skip generation  (p_ == 'Z')     */
} out_mode_t;

/* Resolved command-line configuration for one assembly. */
typedef struct {
    const char *source_path; /* path to the .ASM source                     */
    char       *hex_path;    /* owned; output .HEX path (when hex==OUT_FILE) */
    char       *prn_path;    /* owned; output .PRN path (when prn==OUT_FILE) */
    out_mode_t  hex;
    out_mode_t  prn;
    int         asm21;       /* --asm21: apply the ASM 2.1 IF/SET bug fixes  */
} drasm_config_t;

/* Parse argv into cfg. Returns 0 on success, non-zero on usage error
 * (message already printed to stderr). Allocates strings in cfg that the
 * caller frees with drasm_config_free(). */
int  drasm_parse_args(int argc, char **argv, drasm_config_t *cfg);
void drasm_config_free(drasm_config_t *cfg);

#endif /* DRASM_DRASM_H */
