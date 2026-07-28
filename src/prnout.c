/* prnout.c — byte-exact .PRN listing writer (spec §14, DRI AS1IO/AS6MAIN). */
#include "drasm/prnout.h"

#include <string.h>

#define NBMAX 16 /* first column of the source echo; also the code-area limit */

static char hexd(unsigned v)
{
    static const char HEX[] = "0123456789ABCDEF";
    return HEX[v & 0x0F];
}

/* Reset the prefix to spaces and park the code cursor after the address field. */
static void blank(drasm_listwriter_t *w)
{
    memset(w->lbuf, ' ', sizeof w->lbuf);
    w->nbp = 6;
}

void drasm_list_init(drasm_listwriter_t *w, FILE *out)
{
    w->out = out;
    blank(w);
    /* Every .PRN opens with two blank lines (PBP=0 flushes). */
    putc('\r', out);
    putc('\n', out);
    putc('\r', out);
    putc('\n', out);
}

void drasm_list_addr(drasm_listwriter_t *w, uint16_t v)
{
    w->lbuf[1] = hexd(v >> 12);
    w->lbuf[2] = hexd(v >> 8);
    w->lbuf[3] = hexd(v >> 4);
    w->lbuf[4] = hexd(v);
    w->nbp = 6; /* code starts after the address + a blank at col 5 */
}

void drasm_list_equ(drasm_listwriter_t *w, uint16_t v)
{
    drasm_list_addr(w, v);
    w->lbuf[6] = '=';
}

void drasm_list_code(drasm_listwriter_t *w, uint16_t aspc, uint8_t byte)
{
    if (w->lbuf[1] == ' ')      /* first byte on the line fills the address */
        drasm_list_addr(w, aspc);
    if (w->nbp < NBMAX) {       /* truncate machine code beyond col 15 */
        w->lbuf[w->nbp++] = hexd((unsigned)byte >> 4);
        w->lbuf[w->nbp++] = hexd(byte);
    }
}

void drasm_list_flush(drasm_listwriter_t *w, char errflag,
                      const char *echo, size_t echolen)
{
    w->lbuf[0] = errflag;
    fwrite(w->lbuf, 1, sizeof w->lbuf, w->out);
    if (echolen)
        fwrite(echo, 1, echolen, w->out);
    putc('\r', w->out);
    putc('\n', w->out);
    blank(w);
}
