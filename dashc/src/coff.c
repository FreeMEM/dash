/* dashc-x64 --windows (Dash 3.0, docs/DASH3_LOOP.md, fase E6): el programa como objeto COFF de x86-64, el de
   Windows, para enlazarlo con el runtime de escritorio (llvm-mingw y su lld). Lo mismo que elf.c con otro envoltorio:
   secciones .text (empieza por _dashc_start), .data y, si el programa llama a librerías del sistema (@extern),
   .drectve con un -defaultlib:nombre por cada una (lld busca libnombre.a, nombre.lib...).

   COFF no lleva el sumando en la reubicación sino en el sitio: aquí se escribe en una copia del código y de los
   datos. REL32 cuenta desde el final de sus 4 bytes (el de ELF, PC32, desde el principio: 4 menos). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dashc.h"

int x64_win;
int x64_dashos;

enum { R_ABS64 = 1, R_PC32 = 2, R_PLT32 = 4 };         /* (las de tx64_base.c, de ELF) */
enum { IMAGE_REL_AMD64_ADDR64 = 1, IMAGE_REL_AMD64_REL32 = 4 };
enum { CS_TEXT = 1, CS_DATA, CS_DRECTVE };              /* las secciones, desde 1 */

static void w16(Buf *b, unsigned v) { buf_byte(b, (int)(v & 0xFF)); buf_byte(b, (int)(v >> 8 & 0xFF)); }
static void w32(Buf *b, uint32_t v) { w16(b, v & 0xFFFF); w16(b, v >> 16); }

static void put_le(uint8_t *p, uint64_t v, int n)
{
    int i;
    for (i = 0; i < n; i++) p[i] = (uint8_t)(v >> 8 * i);
}

/* un símbolo: nombre (en la tabla de textos si pasa de 8), valor, sección, tipo (0x20: función), clase */
static void sym(Buf *syms, Buf *strs, const char *name, uint32_t value, int sec, int type, int cls, int naux)
{
    size_t n = strlen(name);
    if (n <= 8) {
        char s[8] = {0};
        memcpy(s, name, n);
        buf_bytes(syms, s, 8);
    } else {
        w32(syms, 0);
        w32(syms, (uint32_t)strs->n + 4);              /* (la tabla de textos empieza por su tamaño) */
        buf_bytes(strs, name, (int)n);
        buf_byte(strs, 0);
    }
    w32(syms, value);
    w16(syms, (unsigned)sec);
    w16(syms, (unsigned)type);
    buf_byte(syms, cls);
    buf_byte(syms, naux);
}

/* el símbolo de una sección, con su auxiliar (largo y reubicaciones) */
static void sec_sym(Buf *syms, Buf *strs, const char *name, int sec, uint32_t len, uint32_t nrel)
{
    sym(syms, strs, name, 0, sec, 0, 3, 1);            /* IMAGE_SYM_CLASS_STATIC */
    w32(syms, len);
    w16(syms, nrel > 0xFFFF ? 0xFFFF : nrel);
    w16(syms, 0);
    w32(syms, 0);
    w16(syms, (unsigned)sec);
    buf_byte(syms, 0);
    buf_byte(syms, 0); buf_byte(syms, 0); buf_byte(syms, 0);
}

/* las reubicaciones de cada sección, por su sitio: lld (llvm-mingw 20261202) da por hecho que van en orden; con una
   fuera de él (la de 0x171760 tras la de 0x172638 en el .data de Tachyon) el .reloc del .exe llevaba una de tipo 15,
   y Wine (o Windows con ASLR) dejaba sin aplicar las demás: caía al arrancar (lo vio tachyon-wpt) */
static const Reloc *orden_relocs;
static int por_sitio(const void *a, const void *b)
{
    const Reloc *x = &orden_relocs[*(const int *)a], *y = &orden_relocs[*(const int *)b];
    if (x->in_data != y->in_data) return x->in_data - y->in_data;
    if (x->off != y->off) return x->off < y->off ? -1 : 1;
    return *(const int *)a - *(const int *)b;
}

void write_coff_obj(Obj *obj, const char *out)
{
    Buf text, data, drectve, relt, reld, syms, strs, file;
    struct { const char *name; int idx; } *ext;
    int next = 0, i, nsyms, nsec, first_ext, *orden;
    uint32_t nrt = 0, nrd = 0;
    FILE *f;

    memset(&text, 0, sizeof text); memset(&data, 0, sizeof data); memset(&drectve, 0, sizeof drectve);
    memset(&relt, 0, sizeof relt); memset(&reld, 0, sizeof reld); memset(&syms, 0, sizeof syms);
    memset(&strs, 0, sizeof strs); memset(&file, 0, sizeof file);
    buf_bytes(&text, (const char *)obj->code.p, obj->code.n);
    buf_bytes(&data, (const char *)obj->data.p, obj->data.n);
    for (i = 0; i < obj->deplibs.n; i++) {
        buf_bytes(&drectve, " -defaultlib:", 13);
        buf_bytes(&drectve, obj->deplibs.v[i], (int)strlen(obj->deplibs.v[i]));
    }
    nsec = obj->deplibs.n ? CS_DRECTVE : CS_DATA;

    /* los de fuera, uno por nombre: van detrás de .text, .data (con su auxiliar), _dashc_start y los exportados */
    first_ext = 4 + 1 + obj->exports.n;
    ext = xmalloc(sizeof(*ext) * (size_t)(obj->relocs.n + 1));
    for (i = 0; i < obj->relocs.n; i++) {
        Reloc *r = &obj->relocs.v[i];
        int j;
        if (r->hunk >= 0) continue;
        for (j = 0; j < next && strcmp(ext[j].name, r->sym); j++) ;
        if (j < next) continue;
        ext[next].name = r->sym;
        ext[next].idx = first_ext + next;
        next++;
    }

    /* las reubicaciones (VirtualAddress, símbolo, tipo), con el sumando escrito en su sitio */
    orden = xmalloc(sizeof(int) * (size_t)(obj->relocs.n + 1));
    for (i = 0; i < obj->relocs.n; i++) orden[i] = i;
    orden_relocs = obj->relocs.v;
    qsort(orden, (size_t)obj->relocs.n, sizeof(int), por_sitio);
    for (i = 0; i < obj->relocs.n; i++) {
        Reloc *r = &obj->relocs.v[orden[i]];
        Buf *b = r->in_data ? &reld : &relt;
        uint8_t *at = (r->in_data ? data.p : text.p) + r->off;
        uint32_t s;
        if (r->hunk == HK_CODE) s = 0;                 /* (el símbolo de .text) */
        else if (r->hunk == HK_DATA) s = 2;
        else {
            int j;
            for (j = 0; strcmp(ext[j].name, r->sym); j++) ;
            s = (uint32_t)ext[j].idx;
        }
        w32(b, r->off);
        w32(b, s);
        if (r->type == R_ABS64) {
            w16(b, IMAGE_REL_AMD64_ADDR64);
            put_le(at, (uint64_t)r->addend, 8);
        } else if (r->type == R_PC32 || r->type == R_PLT32) {
            w16(b, IMAGE_REL_AMD64_REL32);
            put_le(at, (uint64_t)(r->addend + 4), 4);
        } else
            fatal("reubicación %d sin COFF (fallo de dashc)", r->type);
        if (r->in_data) nrd++; else nrt++;
    }

    /* los símbolos */
    sec_sym(&syms, &strs, ".text", CS_TEXT, (uint32_t)text.n, nrt);
    sec_sym(&syms, &strs, ".data", CS_DATA, (uint32_t)data.n, nrd);
    sym(&syms, &strs, "_dashc_start", 0, CS_TEXT, 0x20, 2, 0);   /* IMAGE_SYM_CLASS_EXTERNAL */
    for (i = 0; i < obj->exports.n; i++)
        sym(&syms, &strs, obj->exports.v[i].name[0] == '_' ? obj->exports.v[i].name + 1 : obj->exports.v[i].name,
            obj->exports.v[i].off, CS_TEXT, 0x20, 2, 0);
    for (i = 0; i < next; i++) sym(&syms, &strs, ext[i].name, 0, 0, 0x20, 2, 0);   /* sin definir */
    nsyms = first_ext + next;

    /* el fichero: cabecera (20), secciones (40 cada una), sus datos y reubicaciones, símbolos y textos */
    {
        Buf *body[4] = { NULL, &text, &data, &drectve };
        Buf *rel[4] = { NULL, &relt, &reld, NULL };
        uint32_t nrel[4] = { 0, nrt, nrd, 0 };
        static const char *names[4] = { "", ".text", ".data", ".drectve" };
        /* código: CNT_CODE, ALIGN_16, EXECUTE, READ; datos: INITIALIZED, ALIGN_16, READ, WRITE; directivas:
           LNK_INFO, LNK_REMOVE, ALIGN_1 */
        static const uint32_t flags[4] = { 0, 0x60500020, 0xC0500040, 0x00100A00 };
        uint32_t pos = 20 + 40 * (uint32_t)nsec, raw[4], relp[4], symp;
        for (i = 1; i <= nsec; i++) {
            pos = (pos + 15) & ~15u;
            raw[i] = pos;
            pos += (uint32_t)body[i]->n;
            relp[i] = 0;
            if (nrel[i]) {
                relp[i] = pos;
                pos += 10 * (nrel[i] + (nrel[i] > 0xFFFE ? 1 : 0));   /* (con más de 65535, la primera dice cuántas) */
            }
        }
        symp = pos;
        w16(&file, 0x8664);                            /* IMAGE_FILE_MACHINE_AMD64 */
        w16(&file, (unsigned)nsec);
        w32(&file, 0);                                 /* fecha */
        w32(&file, symp);
        w32(&file, (uint32_t)nsyms);
        w16(&file, 0);                                 /* sin cabecera opcional */
        w16(&file, 0);
        for (i = 1; i <= nsec; i++) {
            char n[8] = {0};
            uint32_t fl = flags[i];
            memcpy(n, names[i], strlen(names[i]));
            buf_bytes(&file, n, 8);
            w32(&file, 0);
            w32(&file, 0);
            w32(&file, (uint32_t)body[i]->n);
            w32(&file, raw[i]);
            w32(&file, relp[i]);
            w32(&file, 0);
            if (nrel[i] > 0xFFFE) { w16(&file, 0xFFFF); fl |= 0x01000000; }   /* IMAGE_SCN_LNK_NRELOC_OVFL */
            else w16(&file, nrel[i]);
            w16(&file, 0);
            w32(&file, fl);
        }
        for (i = 1; i <= nsec; i++) {
            while ((uint32_t)file.n < raw[i]) buf_byte(&file, 0);
            buf_bytes(&file, (const char *)body[i]->p, body[i]->n);
            if (nrel[i]) {
                if (nrel[i] > 0xFFFE) { w32(&file, nrel[i] + 1); w32(&file, 0); w16(&file, 0); }
                buf_bytes(&file, (const char *)rel[i]->p, rel[i]->n);
            }
        }
        buf_bytes(&file, (const char *)syms.p, syms.n);
        w32(&file, (uint32_t)strs.n + 4);
        buf_bytes(&file, (const char *)strs.p, strs.n);
    }
    f = fopen(out, "wb");
    if (!f) fatal("no se puede escribir %s", out);
    fwrite(file.p, 1, file.n, f);
    fclose(f);
    xfree(ext);
    xfree(orden);
}
