/* El enlazador de dashc para PowerPC (docs/PPC_LOOP.md, etapa 5): une el objeto del programa con el runtime, ya
   enlazado en un solo objeto (ld -r: tools/ppc_kit.py), y escribe el ejecutable ELF de AmigaOS 4. Así compilar no
   pide gcc ni binutils, ni en el PC ni en el propio AmigaOS 4.

   Los dos son ET_REL de 32 bits big-endian. Se quedan solo las secciones a las que se llega desde _start (las
   funciones del runtime van cada una en la suya). El ejecutable, como los del ld de OS4 con -q: tres segmentos
   (código, constantes, y datos con su bss) y las reubicaciones (.rela.*), que el sistema aplica al cargarlo; van
   contra el símbolo de la sección, y el símbolo __amigaos4__ dice de qué sistema es. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dashc.h"
#if !defined(_WIN32)
#include <sys/stat.h>
#endif

enum { R_ADDR32 = 1, R_ADDR16_LO = 4, R_ADDR16_HI = 5, R_ADDR16_HA = 6, R_REL24 = 10, R_REL14 = 11, R_REL32 = 26 };
enum { T_PROGBITS = 1, T_SYMTAB = 2, T_RELA = 4, T_NOBITS = 8 };
enum { F_WRITE = 1, F_ALLOC = 2, F_EXEC = 4 };

/* las secciones del ejecutable, en su orden */
enum { O_TEXT, O_RODATA, O_NEWLIB, O_CTORS, O_DTORS, O_DATA, O_BSS, O_N };
static const char *const o_name[O_N] = {".text", ".rodata", ".__newlib_version", ".ctors", ".dtors", ".data", ".bss"};

typedef struct {
    const uint8_t *p;      /* su contenido (bss: NULL) */
    uint32_t size, align, addr;
    const uint8_t *rela;   /* sus reubicaciones (Elf32_Rela) */
    uint32_t nrela;
    int obj;
    signed char out;       /* la sección del ejecutable, o -1: no va */
    char live;
} LSec;

typedef struct { const uint8_t *syms; const char *str; uint32_t nsyms; int first; int nsec; } LObj;   /* first: su sección 0 en secs */

static struct { LSec *v; int n, cap; } secs;
static LObj objs[2];                                  /* el runtime y el programa */
static int nobjs;

/* los símbolos globales definidos: tabla por hash */
typedef struct { const char *name; int sec; uint32_t value; char weak; } GSym;
static GSym *gtab;
static uint32_t gmask;

static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t g16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

static GSym *g_find(const char *name)
{
    uint32_t h = 2166136261u;
    const char *s;
    for (s = name; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
    for (h &= gmask; gtab[h].name && strcmp(gtab[h].name, name); h = (h + 1) & gmask) ;
    return &gtab[h];
}

static int starts(const char *s, const char *p) { return !strncmp(s, p, strlen(p)); }

static int out_of(const char *name, uint32_t type, uint32_t flags)
{
    if (!(flags & F_ALLOC) || starts(name, ".eh_frame") || starts(name, ".gcc_except_table")) return -1;
    if (type == T_NOBITS) return O_BSS;
    if (flags & F_EXEC) return O_TEXT;
    if (!strcmp(name, ".__newlib_version")) return O_NEWLIB;
    if (starts(name, ".ctors")) return O_CTORS;
    if (starts(name, ".dtors")) return O_DTORS;
    return flags & F_WRITE ? O_DATA : O_RODATA;
}

static void obj_read(const uint8_t *d, size_t len)
{
    LObj *o = &objs[nobjs];
    const uint8_t *sh, *names;
    uint32_t i, n;
    if (len < 52 || memcmp(d, "\177ELF\1\2", 6) || g16(d + 16) != 1 || g16(d + 18) != 20) fatal("el runtime de PowerPC está mal");
    sh = d + g32(d + 32);
    n = g16(d + 48);
    names = d + g32(sh + 40 * g16(d + 50) + 16);
    o->first = secs.n;
    o->nsec = (int)n;
    for (i = 0; i < n; i++) {
        const uint8_t *s = sh + 40 * i;
        uint32_t type = g32(s + 4);
        LSec x;
        memset(&x, 0, sizeof x);
        x.obj = nobjs;
        x.out = -1;
        if (type == T_PROGBITS || type == T_NOBITS)
            x.out = (signed char)out_of((const char *)names + g32(s), type, g32(s + 8));
        x.p = type == T_NOBITS ? NULL : d + g32(s + 16);
        x.size = g32(s + 20);
        x.align = g32(s + 32) ? g32(s + 32) : 1;
        VEC_PUSH(secs, x);
        if (type == T_SYMTAB) {
            o->syms = d + g32(s + 16);
            o->nsyms = g32(s + 20) / 16;
            o->str = (const char *)d + g32(sh + 40 * g32(s + 24) + 16);
        }
    }
    for (i = 0; i < n; i++) {
        const uint8_t *s = sh + 40 * i;
        LSec *t;
        if (g32(s + 4) != T_RELA) continue;
        t = &secs.v[o->first + (int)g32(s + 28)];
        t->rela = d + g32(s + 16);
        t->nrela = g32(s + 20) / 12;
    }
    nobjs++;
}

static void globals(int i)
{
    uint32_t k;
    for (k = 1; k < objs[i].nsyms; k++) {
        const uint8_t *s = objs[i].syms + 16 * k;
        uint32_t shn = g16(s + 14);
        GSym *g;
        if (s[12] >> 4 == 0 || !shn || shn >= 0xFF00) continue;          /* local, de fuera o absoluto */
        g = g_find(objs[i].str + g32(s));
        if (g->name && (!g->weak || s[12] >> 4 == 2)) continue;
        g->name = objs[i].str + g32(s);
        g->sec = objs[i].first + (int)shn;
        g->value = g32(s + 4);
        g->weak = s[12] >> 4 == 2;
    }
}

/* el runtime que se va a enlazar: antes de generar, para saber lo que tiene (ppc_has) */
void ppc_runtime(const uint8_t *rt, size_t len)
{
    uint32_t cap = 1024;
    obj_read(rt, len);
    while (cap < objs[0].nsyms * 2 + 1024) cap *= 2;                     /* (y sitio para lo que defina el programa) */
    gtab = xmalloc(cap * sizeof *gtab);
    gmask = cap - 1;
    globals(0);
}

/* ¿define el runtime sym? -1: no se ha dado ninguno (se escribe solo el objeto) */
int ppc_has(const char *sym) { return nobjs ? g_find(sym)->name != NULL : -1; }

/* a qué apunta el símbolo k del objeto o: su sección (-1: absoluto, *value) y su sitio en ella */
static int resolve(int o, uint32_t k, uint32_t *value, const char **name)
{
    const uint8_t *s = objs[o].syms + 16 * k;
    uint32_t shn = g16(s + 14);
    GSym *g;
    *name = objs[o].str + g32(s);
    *value = g32(s + 4);
    if (shn == 0xFFF1) return -1;
    if (s[12] >> 4 == 0) return objs[o].first + (int)shn;
    g = g_find(*name);
    if (g->name) { *value = g->value; return g->sec; }
    *value = 0;
    if (!strcmp(*name, "_SDA_BASE_")) return -2;          /* (la base de .sdata: el arranque la pone en r13) */
    if (s[12] >> 4 == 2) return -1;                       /* débil y sin definir: 0 */
    fatal("al enlazar: falta %s", *name);
    return -1;
}

static struct { int *v; int n, cap; } pend;

static void live(int s)
{
    if (s < 0 || secs.v[s].live) return;
    secs.v[s].live = 1;
    VEC_PUSH(pend, s);
}

static void live_name(const char *name)
{
    GSym *g = g_find(name);
    if (g->name) live(g->sec);
}

static void mark(void)
{
    int i;
    live_name("_start");
    live_name("dash_stack_cookie");
    for (i = 0; i < secs.n; i++)
        if (secs.v[i].out == O_CTORS || secs.v[i].out == O_DTORS || secs.v[i].out == O_NEWLIB) live(i);
    while (pend.n) {
        LSec s = secs.v[pend.v[--pend.n]];
        uint32_t k;
        for (k = 0; k < s.nrela; k++) {
            const char *name;
            uint32_t v;
            live(resolve(s.obj, g32(s.rela + 12 * k + 4) >> 8, &v, &name));
        }
    }
}

static uint32_t up(uint32_t x, uint32_t a) { return (x + a - 1) & ~(a - 1); }

static void put_rela(Buf *b, uint32_t at, int out, int type, uint32_t add)
{
    buf_long(b, at);
    buf_long(b, (uint32_t)(out + 1) << 8 | (uint32_t)type);
    buf_long(b, add);
}

void link_ppc(const uint8_t *prog, size_t proglen, const char *out)
{
    uint32_t base[O_N], size[O_N], off[O_N], pos, stro, symo, shstro, relo[O_N], sho, n_sh, entry, dbgo;
    uint8_t *mem[O_N];
    Buf rela[O_N], sym, str, shstr, h;
    int i, o, sh_of[O_N], rel_of[O_N];
    FILE *f;

    obj_read(prog, proglen);
    globals(1);
    mark();

    /* los sitios: el código desde 0x01000000 (con las cabeceras del fichero delante), y cada segmento en su página */
    pos = 52 + 3 * 32;
    memset(rela, 0, sizeof rela);
    for (o = 0; o < O_N; o++) {
        uint32_t a = 8;
        if (o == O_RODATA || o == O_CTORS) pos = up(pos, 0x10000);
        for (i = 0; i < secs.n; i++)
            if (secs.v[i].live && secs.v[i].out == o && secs.v[i].align > a) a = secs.v[i].align;
        pos = up(pos, a);
        base[o] = 0x01000000 + pos;
        for (i = 0; i < secs.n; i++) {
            LSec *s = &secs.v[i];
            if (!s->live || s->out != o) continue;
            pos = up(pos, s->align);
            s->addr = 0x01000000 + pos;
            pos += s->size;
        }
        size[o] = 0x01000000 + pos - base[o];
        mem[o] = o == O_BSS ? NULL : xmalloc(size[o] + 1);
        if (mem[o]) memset(mem[o], 0, size[o]);
    }

    for (i = 0; i < secs.n; i++) {
        LSec *s = &secs.v[i];
        uint32_t k;
        uint8_t *m;
        if (!s->live || s->out < 0 || s->out == O_BSS) continue;
        m = mem[s->out] + (s->addr - base[s->out]);
        memcpy(m, s->p, s->size);
        for (k = 0; k < s->nrela; k++) {
            const uint8_t *r = s->rela + 12 * k;
            uint32_t at = g32(r), info = g32(r + 4), v, P = s->addr + at, type = info & 0xFF;
            const char *name;
            int t = resolve(s->obj, info >> 8, &v, &name), to = -1;
            uint8_t *w = m + at;
            if (t == -2) { to = O_DATA; v = base[O_DATA] + 0x8000; }
            else if (t >= 0) { to = secs.v[t].out; v += secs.v[t].addr; }
            if (t >= 0 && to < 0) fatal("al enlazar: %s está en una sección que no va", name);
            v += g32(r + 8);
            switch (type) {
            case R_ADDR32: p32(w, v); break;
            case R_ADDR16_LO: p16(w, v); break;
            case R_ADDR16_HI: p16(w, v >> 16); break;
            case R_ADDR16_HA: p16(w, (v + 0x8000) >> 16); break;
            case R_REL32: p32(w, v - P); break;
            case R_REL24:
                if (v - P + 0x2000000 >= 0x4000000) fatal("al enlazar: %s queda demasiado lejos", name);
                p32(w, (g32(w) & 0xFC000003) | ((v - P) & 0x03FFFFFC));
                break;
            case R_REL14: p32(w, (g32(w) & 0xFFFF0003) | ((v - P) & 0xFFFC)); break;
            default: fatal("al enlazar: reubicación de PowerPC %u desconocida (%s)", (unsigned)type, name);
            }
            if (to < 0 || (to == s->out && (type == R_REL24 || type == R_REL14 || type == R_REL32))) continue;
            put_rela(&rela[s->out], P, to, (int)type, v - base[to]);
        }
    }

    /* los símbolos: los de las secciones, y los dos que mira el sistema */
    memset(&sym, 0, sizeof sym); memset(&str, 0, sizeof str); memset(&shstr, 0, sizeof shstr); memset(&h, 0, sizeof h);
    for (i = 0; i < 4; i++) buf_long(&sym, 0);
    n_sh = 1;
    for (o = 0; o < O_N; o++) {
        sh_of[o] = (int)n_sh++;
        if (rela[o].n) n_sh++;
        buf_long(&sym, 0); buf_long(&sym, base[o]); buf_long(&sym, 0); buf_long(&sym, 3u << 24 | (uint32_t)sh_of[o]);
    }
    entry = g_find("_start")->value + secs.v[g_find("_start")->sec].addr;
    buf_byte(&str, 0);
    buf_long(&sym, (uint32_t)str.n); buf_long(&sym, entry); buf_long(&sym, 0); buf_long(&sym, 0x12u << 24 | (uint32_t)sh_of[O_TEXT]);
    buf_bytes(&str, "_start", 7);
    buf_long(&sym, (uint32_t)str.n); buf_long(&sym, 1); buf_long(&sym, 0); buf_long(&sym, 0x10u << 24 | 0xFFF1);
    buf_bytes(&str, "__amigaos4__", 13);

    /* el fichero: las cabeceras y los segmentos, donde dicen sus direcciones; detrás, lo demás */
    for (o = 0; o < O_N; o++) off[o] = base[o] - 0x01000000;
    pos = up(off[O_BSS], 4);
    symo = pos; pos += (uint32_t)sym.n;
    stro = pos; pos = up(pos + (uint32_t)str.n, 4);
    for (o = 0; o < O_N; o++) { relo[o] = pos; pos += (uint32_t)rela[o].n; }
    shstro = pos;
    buf_byte(&shstr, 0);
    for (o = 0; o < O_N; o++) {
        rel_of[o] = (int)shstr.n;                     /* (".rela.text": su nombre, y desde el 5 el de la sección) */
        buf_bytes(&shstr, ".rela", 5);
        buf_bytes(&shstr, o_name[o], strlen(o_name[o]) + 1);
    }
    i = (int)shstr.n;
    buf_bytes(&shstr, ".symtab\0.strtab\0.shstrtab", 26);
    buf_bytes(&shstr, ".dash.debug", 12);
    dbgo = up(pos + (uint32_t)shstr.n, 4);
    sho = up(dbgo + (uint32_t)debug_info.n, 4);

    buf_bytes(&h, "\177ELF\1\2\1\0\0\0\0\0\0\0\0\0", 16);
    buf_long(&h, 2u << 16 | 20); buf_long(&h, 1); buf_long(&h, entry); buf_long(&h, 52); buf_long(&h, sho);
    buf_long(&h, 0); buf_long(&h, 52u << 16 | 32); buf_long(&h, 3u << 16 | 40);
    buf_long(&h, (n_sh + 3 + (debug_info.n != 0)) << 16 | (n_sh + 2));
#define SEG(o1, o2, fsize, msize, fl) do { uint32_t a_ = (o1) == O_TEXT ? 0x01000000 : base[o1]; \
        buf_long(&h, 1); buf_long(&h, a_ - 0x01000000); buf_long(&h, a_); buf_long(&h, a_); \
        buf_long(&h, (fsize) - a_); buf_long(&h, (msize) - a_); buf_long(&h, fl); buf_long(&h, 0x10000); } while (0)
    SEG(O_TEXT, O_TEXT, base[O_TEXT] + size[O_TEXT], base[O_TEXT] + size[O_TEXT], 5);
    SEG(O_RODATA, O_NEWLIB, base[O_NEWLIB] + size[O_NEWLIB], base[O_NEWLIB] + size[O_NEWLIB], 4);
    SEG(O_CTORS, O_BSS, base[O_DATA] + size[O_DATA], base[O_BSS] + size[O_BSS], 6);

    f = fopen(out, "wb");
    if (!f) fatal("no se puede escribir %s", out);
    pos = 0;
#define PUT(at, p, n) do { static const char z_[256]; while (pos < (at)) { uint32_t k_ = (at) - pos < 256 ? (at) - pos : 256; \
        fwrite(z_, 1, k_, f); pos += k_; } if (n) fwrite(p, 1, n, f); pos += (uint32_t)(n); } while (0)
    fwrite(h.p, 1, h.n, f);
    pos = (uint32_t)h.n;
    for (o = 0; o < O_BSS; o++) if (size[o]) PUT(off[o], mem[o], size[o]);
    PUT(symo, sym.p, sym.n);
    PUT(stro, str.p, str.n);
    for (o = 0; o < O_N; o++) if (rela[o].n) PUT(relo[o], rela[o].p, rela[o].n);
    PUT(shstro, shstr.p, shstr.n);
    if (debug_info.n) PUT(dbgo, debug_info.p, debug_info.n);   /* --debug: lo lee el depurador del fichero; no se carga */
    h.n = 0;
#define SH(name, type, flags, addr, offs, sz, link, info, al, ent) do { buf_long(&h, (uint32_t)(name)); buf_long(&h, type); \
        buf_long(&h, flags); buf_long(&h, addr); buf_long(&h, offs); buf_long(&h, sz); buf_long(&h, link); buf_long(&h, info); \
        buf_long(&h, al); buf_long(&h, ent); } while (0)
    SH(0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    for (o = 0; o < O_N; o++) {
        SH(rel_of[o] + 5, o == O_BSS ? T_NOBITS : T_PROGBITS,
           F_ALLOC | (o == O_TEXT ? F_EXEC : o >= O_CTORS ? F_WRITE : 0), base[o], o == O_BSS ? off[O_DATA] + size[O_DATA] : off[o],
           size[o], 0, 0, 8, 0);
        if (rela[o].n) SH(rel_of[o], T_RELA, 0x40, 0, relo[o], (uint32_t)rela[o].n, n_sh, (uint32_t)sh_of[o], 4, 12);
    }
    SH(i, T_SYMTAB, 0, 0, symo, (uint32_t)sym.n, n_sh + 1, O_N + 1, 4, 16);
    SH(i + 8, 3, 0, 0, stro, (uint32_t)str.n, 0, 0, 1, 0);
    SH(i + 16, 3, 0, 0, shstro, (uint32_t)shstr.n, 0, 0, 1, 0);
    if (debug_info.n) SH(i + 26, T_PROGBITS, 0, 0, dbgo, (uint32_t)debug_info.n, 0, 0, 1, 0);
    PUT(sho, h.p, h.n);
    if (fclose(f)) fatal("no se puede escribir %s", out);
#if !defined(_WIN32)
    chmod(out, 0755);                                 /* (OS4 no ejecuta un fichero sin su bit) */
#endif
}
