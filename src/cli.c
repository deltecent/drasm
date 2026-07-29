/* asm — command-line parsing.
 *
 * Two accepted forms:
 *   Modern:  asm SOURCE[.asm] [-o OUT.hex] [-l OUT.prn | --list-console]
 *                            [--no-hex] [--no-list] [--syntax-only]
 *   CP/M:    asm NAME[.pbz]
 *            where p1p2p3 are the classic three-letter parameter group.
 *            Drive letters are IGNORED; only 'Z' (suppress that output) and,
 *            for p3, 'X' (listing to console) are honored.  Source is NAME.ASM.
 *
 * The CP/M form is only taken when no modern flag is present and the argument
 * carries a three-letter extension.  Note that a plain ".ASM" argument parses
 * identically under both rules (params A,S,M are drives -> ignored), so
 * `asm foo.asm` does the expected thing either way.
 */
#include "drasm/drasm.h"
#include "drasm/loadcom.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char  *p = malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

/* Return length of the base name (portion before the final '.').
 * If there is no '.', returns strlen(path).  *ext points at the char after
 * the dot (or the terminating NUL when absent); *ext_len is its length. */
static size_t split_ext(const char *path, const char **ext, size_t *ext_len) {
    const char *dot = strrchr(path, '.');
    /* Ignore a dot that is part of a directory component. */
    const char *slash = strrchr(path, '/');
    if (dot && (!slash || dot > slash)) {
        *ext = dot + 1;
        *ext_len = strlen(dot + 1);
        return (size_t)(dot - path);
    }
    *ext = path + strlen(path);
    *ext_len = 0;
    return strlen(path);
}

/* Build "<base[0..base_len]><suffix>" (suffix includes its dot, e.g. ".HEX"). */
static char *make_path(const char *base, size_t base_len, const char *suffix) {
    size_t sl = strlen(suffix);
    char  *p = malloc(base_len + sl + 1);
    if (!p) return NULL;
    memcpy(p, base, base_len);
    memcpy(p + base_len, suffix, sl + 1);
    return p;
}

static void usage(const char *prog) {
    fprintf(stderr,
        "usage: %s SOURCE[.asm] [-o OUT.hex] [-l OUT.prn | --list-console]\n"
        "                       [--no-hex] [--no-list] [--syntax-only] [--asm21]\n"
        "   or: %s NAME[.pbz]      (CP/M param form; drives ignored, Z suppresses)\n"
        "  --asm21: apply Mike Douglas's ASM 2.1 IF/SET bug fixes (default: 2.0)\n",
        prog, prog);
}

int drasm_parse_args(int argc, char **argv, drasm_config_t *cfg) {
    const char *prog = (argc > 0) ? argv[0] : "asm";
    const char *positional = NULL;
    const char *opt_o = NULL, *opt_l = NULL;
    int no_hex = 0, no_list = 0, syntax_only = 0, list_console = 0;

    memset(cfg, 0, sizeof(*cfg));

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-o") == 0) {
            if (++i >= argc) { usage(prog); return 2; }
            opt_o = argv[i];
        } else if (strcmp(a, "-l") == 0) {
            if (++i >= argc) { usage(prog); return 2; }
            opt_l = argv[i];
        } else if (strcmp(a, "--list-console") == 0) {
            list_console = 1;
        } else if (strcmp(a, "--no-hex") == 0) {
            no_hex = 1;
        } else if (strcmp(a, "--no-list") == 0) {
            no_list = 1;
        } else if (strcmp(a, "--syntax-only") == 0) {
            syntax_only = 1;
        } else if (strcmp(a, "--asm21") == 0) {
            /* Orthogonal to output routing: deliberately NOT folded into
             * has_modern so it can accompany the CP/M param form too. */
            cfg->asm21 = 1;
        } else if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            usage(prog);
            return 1;
        } else if (a[0] == '-' && a[1] != '\0') {
            fprintf(stderr, "%s: unknown option '%s'\n", prog, a);
            usage(prog);
            return 2;
        } else {
            if (positional) {
                fprintf(stderr, "%s: multiple source files given\n", prog);
                return 2;
            }
            positional = a;
        }
    }

    if (!positional) {
        usage(prog);
        return 2;
    }

    int has_modern = opt_o || opt_l || list_console || no_hex || no_list ||
                     syntax_only;

    const char *ext;
    size_t ext_len, base_len;
    base_len = split_ext(positional, &ext, &ext_len);

    /* CP/M param form: no modern flag, a three-letter extension, and that
     * extension is not literally "asm" (which we treat as an explicit source
     * name so the file is opened with the exact spelling the user gave). */
    int is_asm_ext = (ext_len == 3 &&
                      tolower((unsigned char)ext[0]) == 'a' &&
                      tolower((unsigned char)ext[1]) == 's' &&
                      tolower((unsigned char)ext[2]) == 'm');
    int cpm_form = 0;
    if (!has_modern && !is_asm_ext && ext_len == 3 &&
        isalpha((unsigned char)ext[0]) &&
        isalpha((unsigned char)ext[1]) &&
        isalpha((unsigned char)ext[2])) {
        cpm_form = 1;
    }

    if (cpm_form) {
        char p2 = (char)toupper((unsigned char)ext[1]);
        char p3 = (char)toupper((unsigned char)ext[2]);
        /* p1 (source drive) ignored. Source is always NAME.ASM. */
        cfg->source_path = make_path(positional, base_len, ".ASM");
        if (!cfg->source_path) return 2;

        cfg->hex = (p2 == 'Z') ? OUT_SUPPRESS : OUT_FILE;
        if (cfg->hex == OUT_FILE) {
            cfg->hex_path = make_path(positional, base_len, ".HEX");
            if (!cfg->hex_path) return 2;
        }
        if (p3 == 'Z')      cfg->prn = OUT_SUPPRESS;
        else if (p3 == 'X') cfg->prn = OUT_CONSOLE;
        else {
            cfg->prn = OUT_FILE;
            cfg->prn_path = make_path(positional, base_len, ".PRN");
            if (!cfg->prn_path) return 2;
        }
        /* We allocated source_path -> mark by using a sentinel: store base? */
        return 0;
    }

    /* Modern form. */
    /* Source path used as-is; if it has no extension, append .ASM. */
    if (ext_len == 0) {
        cfg->source_path = make_path(positional, base_len, ".ASM");
        if (!cfg->source_path) return 2;
    } else {
        cfg->source_path = xstrdup(positional);
        if (!cfg->source_path) return 2;
    }

    cfg->hex = (no_hex || syntax_only) ? OUT_SUPPRESS : OUT_FILE;
    if (cfg->hex == OUT_FILE) {
        cfg->hex_path = opt_o ? xstrdup(opt_o)
                              : make_path(positional, base_len, ".HEX");
        if (!cfg->hex_path) return 2;
    }

    if (no_list || syntax_only) {
        cfg->prn = OUT_SUPPRESS;
    } else if (list_console) {
        cfg->prn = OUT_CONSOLE;
    } else {
        cfg->prn = OUT_FILE;
        cfg->prn_path = opt_l ? xstrdup(opt_l)
                              : make_path(positional, base_len, ".PRN");
        if (!cfg->prn_path) return 2;
    }

    return 0;
}

void drasm_config_free(drasm_config_t *cfg) {
    /* source_path is always heap-allocated in both branches. */
    free((void *)cfg->source_path);
    free(cfg->hex_path);
    free(cfg->prn_path);
    cfg->source_path = NULL;
    cfg->hex_path = NULL;
    cfg->prn_path = NULL;
}

/* --- load — command-line parsing ----------------------------------------
 *
 * Two accepted forms, mirroring drasm_parse_args:
 *   CP/M:    load NAME          -> reads NAME.HEX, writes NAME.COM
 *   Modern:  load INPUT[.hex] [-o OUT.com]
 * A bare name (no extension) takes the CP/M form (input .HEX, output .COM).
 * An input with any extension is opened as given; the default output replaces
 * the extension with .COM. Drive letters have no meaning on a modern host.
 */
static void load_usage(const char *prog) {
    fprintf(stderr,
        "usage: %s NAME               (reads NAME.HEX, writes NAME.COM)\n"
        "   or: %s INPUT[.hex] [-o OUT.com]\n",
        prog, prog);
}

int drasm_parse_load_args(int argc, char **argv, drasm_load_config_t *cfg) {
    const char *prog = (argc > 0) ? argv[0] : "load";
    const char *positional = NULL;
    const char *opt_o = NULL;

    memset(cfg, 0, sizeof(*cfg));

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-o") == 0) {
            if (++i >= argc) { load_usage(prog); return 2; }
            opt_o = argv[i];
        } else if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            load_usage(prog);
            return 1;
        } else if (a[0] == '-' && a[1] != '\0') {
            fprintf(stderr, "%s: unknown option '%s'\n", prog, a);
            load_usage(prog);
            return 2;
        } else {
            if (positional) {
                fprintf(stderr, "%s: multiple input files given\n", prog);
                return 2;
            }
            positional = a;
        }
    }

    if (!positional) {
        load_usage(prog);
        return 2;
    }

    const char *ext;
    size_t ext_len, base_len;
    base_len = split_ext(positional, &ext, &ext_len);
    (void)ext;

    /* Input: use the exact spelling when an extension is present, else NAME.HEX. */
    if (ext_len == 0) {
        cfg->hex_path = make_path(positional, base_len, ".HEX");
    } else {
        cfg->hex_path = xstrdup(positional);
    }
    if (!cfg->hex_path) return 2;

    /* Output: -o wins, otherwise base name + .COM. */
    cfg->com_path = opt_o ? xstrdup(opt_o)
                          : make_path(positional, base_len, ".COM");
    if (!cfg->com_path) { free(cfg->hex_path); cfg->hex_path = NULL; return 2; }

    return 0;
}

void drasm_load_config_free(drasm_load_config_t *cfg) {
    free(cfg->hex_path);
    free(cfg->com_path);
    cfg->hex_path = NULL;
    cfg->com_path = NULL;
}
