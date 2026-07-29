/* load — entry point for the CP/M LOAD utility (HEX -> COM).
 *
 * Mirrors src/main.c: parse the command line, slurp the .HEX source, run the
 * loader, write the .COM image, and print LOAD's console statistics. LOAD.COM
 * prints no startup banner, so neither do we.
 */
#include "drasm/errors.h"
#include "drasm/loadcom.h"

#include <stdio.h>
#include <stdlib.h>

/* Read an entire file into a malloc'd buffer; *len gets the byte count.
 * Returns NULL on error (caller reports the terminal condition). Caller frees. */
static char *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    rewind(f);
    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    int rderr = ferror(f);
    fclose(f);
    if (rderr) { free(buf); return NULL; }
    buf[got] = '\0';
    *len = got;
    return buf;
}

int main(int argc, char **argv)
{
    drasm_load_config_t cfg;
    int rc = drasm_parse_load_args(argc, argv, &cfg);
    if (rc != 0)
        return (rc == 1) ? 0 : rc; /* rc==1 is help (clean exit) */

    size_t hexlen = 0;
    char *hex = slurp(cfg.hex_path, &hexlen);
    if (!hex) {
        /* A missing/unreadable .HEX is LOAD's CANNOT OPEN SOURCE (LA = TPA). */
        drasm_load_print_error(stdout, DRASM_LOAD_MSG_CANNOT_OPEN, DRASM_LOAD_TPA);
        drasm_load_config_free(&cfg);
        return 2;
    }

    uint8_t *image = malloc(65536);
    if (!image) {
        free(hex);
        drasm_load_config_free(&cfg);
        return 2;
    }

    drasm_load_result_t res;
    int perr = drasm_load_run(hex, hexlen, image, &res);
    if (perr) {
        /* Parse failures abort exactly where RELOC does. */
        switch (res.error) {
        case DRASM_LOAD_ERR_INVERTED:
            drasm_load_print_error(stdout, DRASM_LOAD_MSG_INVERTED, res.err_addr);
            break;
        case DRASM_LOAD_ERR_HEX_DIGIT:
            drasm_load_print_diagnose(stdout, DRASM_LOAD_MSG_INVALID_HEX,
                                      res.err_load_addr, res.err_addr, image);
            break;
        case DRASM_LOAD_ERR_CHECKSUM:
            drasm_load_print_diagnose(stdout, DRASM_LOAD_MSG_CHECKSUM,
                                      res.err_load_addr, res.err_addr, image);
            break;
        default:
            break;
        }
        free(image);
        free(hex);
        drasm_load_config_free(&cfg);
        return 1;
    }

    /* Open and write the .COM image (image[0x0100 .. 0x0100 + com_size)). */
    FILE *comf = fopen(cfg.com_path, "wb");
    if (!comf) {
        drasm_load_print_error(stdout, DRASM_LOAD_MSG_NO_DIR_SPACE, DRASM_LOAD_TPA);
        free(image);
        free(hex);
        drasm_load_config_free(&cfg);
        return 2;
    }

    int fatal = 0;
    if (res.com_size)
        fwrite(image + DRASM_LOAD_TPA, 1, res.com_size, comf);
    if (ferror(comf)) { drasm_load_print_error(stdout, DRASM_LOAD_MSG_DISK_WRITE, res.last_addr); fatal = 1; }
    if (fclose(comf) != 0 && !fatal) {
        drasm_load_print_error(stdout, DRASM_LOAD_MSG_CANNOT_CLOSE, DRASM_LOAD_TPA);
        fatal = 1;
    }

    if (!fatal)
        drasm_load_print_stats(stdout, &res);

    free(image);
    free(hex);
    drasm_load_config_free(&cfg);
    return fatal ? 1 : 0;
}
