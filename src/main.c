/* drasm — entry point. */
#include "drasm/drasm.h"
#include "drasm/assembler.h"
#include "drasm/errors.h"
#include "drasm/hexout.h"
#include "drasm/prnout.h"
#include "drasm/symbols.h"

#include <stdio.h>
#include <stdlib.h>

/* Read an entire file into a malloc'd buffer; *len gets the byte count.
 * Returns NULL on error (caller reports the fatal condition). Caller frees. */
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

/* Close an output stream, mapping a deferred write/close failure onto the
 * matching fatal message. Returns non-zero (and prints) on failure. */
static int close_out(FILE *f, int *fatal)
{
    if (!f || f == stdout)
        return 0;
    int werr = ferror(f);
    int cerr = (fclose(f) != 0);
    if (werr) { drasm_print_fatal(stdout, DRASM_FATAL_WRITE_ERROR); *fatal = 1; return 1; }
    if (cerr) { drasm_print_fatal(stdout, DRASM_FATAL_CANNOT_CLOSE); *fatal = 1; return 1; }
    return 0;
}

int main(int argc, char **argv) {
    drasm_config_t cfg;
    int rc = drasm_parse_args(argc, argv, &cfg);
    if (rc != 0) {
        /* rc==1 is help (clean exit), rc>=2 is a usage error. */
        return (rc == 1) ? 0 : rc;
    }

    /* The real assembler prints its banner to the console at startup. Under
     * --asm21 we report VER 2.1 (Mike Douglas's version-byte patch). */
    printf("%s\n", cfg.asm21 ? DRASM_VERSION_BANNER_21 : DRASM_VERSION_BANNER);

    size_t srclen = 0;
    char *src = slurp(cfg.source_path, &srclen);
    if (!src) {
        /* A missing/unreadable source is the first terminal condition. */
        drasm_print_fatal(stdout, DRASM_FATAL_NO_SOURCE);
        drasm_config_free(&cfg);
        return 2;
    }

    /* Open the HEX destination (unless suppressed). */
    FILE *hexf = NULL;
    drasm_hexwriter_t hw;
    if (cfg.hex == OUT_FILE) {
        hexf = fopen(cfg.hex_path, "wb");
        if (!hexf) {
            drasm_print_fatal(stdout, DRASM_FATAL_NO_DIR_SPACE);
            free(src);
            drasm_config_free(&cfg);
            return 2;
        }
    } else if (cfg.hex == OUT_CONSOLE) {
        hexf = stdout;
    }
    if (hexf)
        drasm_hex_init(&hw, hexf);

    /* Open the PRN destination (unless suppressed). */
    FILE *prnf = NULL;
    drasm_listwriter_t lw;
    if (cfg.prn == OUT_FILE) {
        prnf = fopen(cfg.prn_path, "wb");
        if (!prnf) {
            drasm_print_fatal(stdout, DRASM_FATAL_NO_DIR_SPACE);
            if (hexf && hexf != stdout)
                fclose(hexf);
            free(src);
            drasm_config_free(&cfg);
            return 2;
        }
    } else if (cfg.prn == OUT_CONSOLE) {
        prnf = stdout;
    }
    if (prnf)
        drasm_list_init(&lw, prnf);

    /* Own the symbol table so its final geometry drives the USE FACTOR footer. */
    drasm_symtab_t syms;
    drasm_symtab_init(&syms);

    drasm_asm_result_t result;
    drasm_asmopts_t opts = { .asm21 = cfg.asm21 };
    drasm_assemble(src, srclen,
                   hexf ? drasm_hex_emit : NULL, hexf ? (void *)&hw : NULL,
                   prnf ? &lw : NULL,
                   &syms, &result, &opts);

    if (hexf)
        drasm_hex_finish(&hw, result.start_addr);

    int fatal = 0;
    if (result.overflow) {
        /* A table overflow aborts before any footer, exactly as AS3SYM's ERRO. */
        drasm_print_fatal(stdout, DRASM_FATAL_SYMTAB_OVERFLOW);
        fatal = 1;
    }

    /* Flush/close the output files, surfacing any deferred write/close error. */
    close_out(hexf, &fatal);
    close_out(prnf, &fatal);

    /* Normal completion prints the console footer (next free address, USE
     * FACTOR, END OF ASSEMBLY). Fatal conditions skip it. */
    if (!fatal)
        drasm_print_footer(stdout, result.next_addr, &syms);

    drasm_symtab_free(&syms);
    free(src);
    drasm_config_free(&cfg);
    return (fatal || result.errors) ? 1 : 0;
}
