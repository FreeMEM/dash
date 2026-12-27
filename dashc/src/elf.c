/* dashc para DashOS (docs/AARCH64_LOOP.md, fase A4): el programa como objeto ELF64 de AArch64, little-endian (o
   big-endian con --be)
   (ET_REL), para enlazarlo con el runtime de dashc para ARM. Secciones: .text (el código; empieza por el arranque,
   el símbolo _dashc_start), .data (las globales, los textos...), .rela.text, .rela.data, .symtab, .strtab y
   .shstrtab. Las reubicaciones van a la sección .text o .data (con el sumando) o a un símbolo de fuera. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dashc.h"

/* en el orden de bytes del objeto: little-endian (lo nativo de DashOS) o, con --be, big-endian (la caja Amiga) */
static void e16(Buf *b, unsigned v)
{
    if (elf_be) { buf_byte(b, (int)(v >> 8 & 0xFF)); buf_byte(b, (int)(v & 0xFF)); }
    else { buf_byte(b, (int)(v & 0xFF)); buf_byte(b, (int)(v >> 8 & 0xFF)); }
}
static void e32(Buf *b, uint32_t v)
{
    if (elf_be) { e16(b, v >> 16); e16(b, v & 0xFFFF); } else { e16(b, v & 0xFFFF); e16(b, v >> 16); }
}
static __attribute__((unused)) void e64(Buf *b, uint64_t v)
{
    if (elf_be) { e32(b, (uint32_t)(v >> 32)); e32(b, (uint32_t)v); } else { e32(b, (uint32_t)v); e32(b, (uint32_t)(v >> 32)); }
}

/* una dirección, un desplazamiento o un tamaño: 64 bits, o 32 en el PowerPC (ELF32) */
#ifdef DASH_PPC
#define EADDR(b, v) e32(b, (uint32_t)(v))
#define EHSIZE 52
#define SHSIZE 40
#define RELASIZE 12
#define SYMSIZE 16
#else
#define EADDR(b, v) e64(b, v)
#define EHSIZE 64
#define SHSIZE 64
#define RELASIZE 24
#define SYMSIZE 24
#endif

/* las secciones: 0 nula, 1 .text, 2 .data, 3 .rela.text, 4 .rela.data, 5 .symtab, 6 .strtab, 7 .shstrtab y, si
   el programa llama a librerías del sistema (el escritorio, @extern), 8 .deplibs: sus nombres, que el enlazador
   (lld) toma como -lnombre */
enum { ES_TEXT = 1, ES_DATA, ES_RELT, ES_RELD, ES_SYM, ES_STR, ES_SHSTR, ES_DEPLIBS, ES_N };

typedef struct { uint32_t name; uint8_t info, other; uint16_t shndx; uint64_t value, size; } Sym;

static uint32_t str_add(Buf *b, const char *s)
{
    uint32_t off = (uint32_t)b->n;
    buf_bytes(b, s, (int)strlen(s));
    buf_byte(b, 0);
    return off;
}

static int by_off(const void *a, const void *b)
{
    uint32_t x = ((const Export *)a)->off, y = ((const Export *)b)->off;
    return x < y ? -1 : x > y;
}

void elf_obj(Obj *obj, Buf *res)
{
    Buf strtab, shstr, symtab, relt, reld, file, deplibs;
    int nsec;
    struct { Sym *v; int n, cap; } syms = {0};
    struct { const char *name; int idx; } *ext = NULL;
    int next = 0, i, nlocal;
    uint32_t sh_name[ES_N];
    uint64_t off[ES_N], size[ES_N];
    Sym s;

    memset(&strtab, 0, sizeof strtab); memset(&shstr, 0, sizeof shstr); memset(&symtab, 0, sizeof symtab);
    memset(&relt, 0, sizeof relt); memset(&reld, 0, sizeof reld); memset(&file, 0, sizeof file);
    memset(&deplibs, 0, sizeof deplibs);
    for (i = 0; i < obj->deplibs.n; i++) str_add(&deplibs, obj->deplibs.v[i]);
    nsec = obj->deplibs.n ? ES_N : ES_DEPLIBS;
    buf_byte(&strtab, 0);
    buf_byte(&shstr, 0);
    /* símbolos: nulo, las secciones .text y .data (locales), y luego los globales */
    memset(&s, 0, sizeof s);
    VEC_PUSH(syms, s);
    s.info = 3;                                        /* STB_LOCAL, STT_SECTION */
    s.shndx = ES_TEXT;
    VEC_PUSH(syms, s);
    s.shndx = ES_DATA;
    VEC_PUSH(syms, s);
    if (obj->syms.n) qsort(obj->syms.v, (size_t)obj->syms.n, sizeof *obj->syms.v, by_off);
    for (i = 0; i < obj->syms.n; i++) {                /* (DASHC_SIMBOLOS: las funciones, para perf y objdump) */
        memset(&s, 0, sizeof s);
        s.name = str_add(&strtab, obj->syms.v[i].name);
        s.info = 2;                                    /* STB_LOCAL, STT_FUNC */
        s.shndx = ES_TEXT;
        s.value = obj->syms.v[i].off;
        s.size = (i + 1 < obj->syms.n ? obj->syms.v[i + 1].off : (uint32_t)obj->code.n) - s.value;
        VEC_PUSH(syms, s);
    }
    nlocal = syms.n;
    memset(&s, 0, sizeof s);
    s.name = str_add(&strtab, "_dashc_start");         /* la entrada: el principio del código */
    s.info = 0x12;                                     /* STB_GLOBAL, STT_FUNC */
    s.shndx = ES_TEXT;
    VEC_PUSH(syms, s);
    for (i = 0; i < obj->exports.n; i++) {
        memset(&s, 0, sizeof s);
        s.name = str_add(&strtab, obj->exports.v[i].name[0] == '_' ? obj->exports.v[i].name + 1 : obj->exports.v[i].name);
        s.info = 0x12;
        s.shndx = ES_TEXT;
        s.value = obj->exports.v[i].off;
        VEC_PUSH(syms, s);
    }
    /* los de fuera, uno por nombre */
    ext = xmalloc(sizeof(*ext) * (size_t)(obj->relocs.n + 1));
    for (i = 0; i < obj->relocs.n; i++) {
        Reloc *r = &obj->relocs.v[i];
        int j;
        if (r->hunk >= 0) continue;
        for (j = 0; j < next && strcmp(ext[j].name, r->sym); j++) ;
        if (j < next) continue;
        memset(&s, 0, sizeof s);
        s.name = str_add(&strtab, r->sym);
        s.info = 0x10;                                 /* STB_GLOBAL, STT_NOTYPE, sin definir */
        ext[next].name = r->sym;
        ext[next].idx = syms.n;
        next++;
        VEC_PUSH(syms, s);
    }
    for (i = 0; i < syms.n; i++) {
        e32(&symtab, syms.v[i].name);
#ifdef DASH_PPC
        e32(&symtab, (uint32_t)syms.v[i].value);       /* (Elf32_Sym: el valor y el tamaño, delante) */
        e32(&symtab, (uint32_t)syms.v[i].size);
#endif
        buf_byte(&symtab, syms.v[i].info);
        buf_byte(&symtab, syms.v[i].other);
        e16(&symtab, syms.v[i].shndx);
#ifndef DASH_PPC
        e64(&symtab, syms.v[i].value);
        e64(&symtab, syms.v[i].size);
#endif
    }
    /* las reubicaciones (Elf64_Rela: offset, info = símbolo << 32 | tipo, sumando), cada una en la suya */
    for (i = 0; i < obj->relocs.n; i++) {
        Reloc *r = &obj->relocs.v[i];
        Buf *b = r->in_data ? &reld : &relt;          /* (las de las tablas, en los datos) */
        uint64_t sym;
        if (r->hunk == HK_CODE) sym = 1;
        else if (r->hunk == HK_DATA) sym = 2;
        else {
            int j;
            for (j = 0; strcmp(ext[j].name, r->sym); j++) ;
            sym = (uint64_t)ext[j].idx;
        }
        EADDR(b, r->off);
#ifdef DASH_PPC
        e32(b, (uint32_t)sym << 8 | (uint32_t)r->type);
#else
        e64(b, sym << 32 | (uint32_t)r->type);
#endif
        EADDR(b, (uint64_t)r->addend);
    }
    sh_name[0] = 0;
    sh_name[ES_TEXT] = str_add(&shstr, ".text");
    sh_name[ES_DATA] = str_add(&shstr, ".data");
    sh_name[ES_RELT] = str_add(&shstr, ".rela.text");
    sh_name[ES_RELD] = str_add(&shstr, ".rela.data");
    sh_name[ES_SYM] = str_add(&shstr, ".symtab");
    sh_name[ES_STR] = str_add(&shstr, ".strtab");
    sh_name[ES_SHSTR] = str_add(&shstr, ".shstrtab");
    sh_name[ES_DEPLIBS] = str_add(&shstr, ".deplibs");

    /* el fichero: cabecera (64 bytes), las secciones (alineadas a 16) y la tabla de secciones */
    {
        Buf *body[ES_N];
        uint64_t pos = EHSIZE;
        body[0] = NULL;
        body[ES_TEXT] = &obj->code;
        body[ES_DATA] = &obj->data;
        body[ES_RELT] = &relt;
        body[ES_RELD] = &reld;
        body[ES_SYM] = &symtab;
        body[ES_STR] = &strtab;
        body[ES_SHSTR] = &shstr;
        body[ES_DEPLIBS] = &deplibs;
        off[0] = size[0] = 0;
        for (i = 1; i < nsec; i++) {
            pos = (pos + 15) & ~(uint64_t)15;
            off[i] = pos;
            size[i] = (uint64_t)body[i]->n;
            pos += size[i];
        }
        pos = (pos + 15) & ~(uint64_t)15;
        /* cabecera */
        buf_bytes(&file, "\177ELF", 4);
#ifdef DASH_PPC
        buf_byte(&file, 1);                            /* ELFCLASS32 */
#else
        buf_byte(&file, 2);                            /* ELFCLASS64 */
#endif
        buf_byte(&file, elf_be ? 2 : 1);               /* ELFDATA2MSB o ELFDATA2LSB */
        buf_byte(&file, 1);                            /* EV_CURRENT */
        for (i = 0; i < 9; i++) buf_byte(&file, 0);
        e16(&file, 1);                                /* ET_REL */
#if defined(DASH_PPC)
        e16(&file, 20);                               /* EM_PPC */
#elif defined(DASH_X64)
        e16(&file, 62);                               /* EM_X86_64 */
#else
        e16(&file, 183);                              /* EM_AARCH64 */
#endif
        e32(&file, 1);
        EADDR(&file, 0);                                /* e_entry */
        EADDR(&file, 0);                                /* e_phoff */
        EADDR(&file, pos);                              /* e_shoff */
        e32(&file, 0);                                /* e_flags */
        e16(&file, EHSIZE);
        e16(&file, 0); e16(&file, 0);                /* sin cabeceras de programa */
        e16(&file, SHSIZE);                           /* e_shentsize */
        e16(&file, nsec);
        e16(&file, ES_SHSTR);
        for (i = 1; i < nsec; i++) {
            while ((uint64_t)file.n < off[i]) buf_byte(&file, 0);
            buf_bytes(&file, (const char *)body[i]->p, body[i]->n);
        }
        while ((uint64_t)file.n < pos) buf_byte(&file, 0);
        /* la tabla de secciones */
        for (i = 0; i < nsec; i++) {
            /* PROGBITS, RELA, SYMTAB, STRTAB y SHT_LLVM_DEPENDENT_LIBRARIES */
            static const uint32_t type[ES_N] = {0, 1, 1, 4, 4, 2, 3, 3, 0x6fff4c04};
            static const uint64_t flags[ES_N] = {0, 6, 3, 0x40, 0x40, 0, 0, 0, 0x30};   /* AX, WA, INFO_LINK, MERGE|STRINGS */
            static const uint64_t align[ES_N] = {0, 8, 8, 8, 8, 8, 1, 1, 1};
            uint32_t link = 0, info = 0;
            uint64_t entsize = 0;
            if (i == ES_DEPLIBS) entsize = 1;
            if (i == ES_RELT || i == ES_RELD) { link = ES_SYM; info = i == ES_RELT ? ES_TEXT : ES_DATA; entsize = RELASIZE; }
            if (i == ES_SYM) { link = ES_STR; info = (uint32_t)nlocal; entsize = SYMSIZE; }
            e32(&file, sh_name[i]);
            e32(&file, type[i]);
            EADDR(&file, flags[i]);
            EADDR(&file, 0);
            EADDR(&file, off[i]);
            EADDR(&file, size[i]);
            e32(&file, link);
            e32(&file, info);
            EADDR(&file, align[i]);
            EADDR(&file, entsize);
        }
    }
    xfree(ext);
    *res = file;
}

void write_elf_obj(Obj *obj, const char *out)
{
    Buf file;
    FILE *f;
    elf_obj(obj, &file);
    f = fopen(out, "wb");
    if (!f) fatal("no se puede escribir %s", out);
    fwrite(file.p, 1, file.n, f);
    fclose(f);
}
