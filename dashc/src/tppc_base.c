/* Generador de PowerPC de dashc (docs/PPC_LOOP.md): lo que sabe de las instrucciones del PowerPC de 32 bits. Lo incluye
   gen68k.c (con -DDASH_PPC) donde va t68k_base.c, con las mismas funciones. Sirve para AmigaOS 4 y para MorphOS.

   Es de 32 bits y big-endian, como el 68000: las medidas de los datos son las suyas. Registros: d0 = r3, d1 = r4,
   a0 = r11, a1 = r12, a2 = r30; las variables en r14-r29; r31, la pila del que llama; r0, r5 y r6 de paso. r2 y r13 son
   del sistema: no se tocan.

   La pila del recorrido no mueve r1 (la función a la que se llama guarda su vuelta en 4(r1)): la función reserva al
   entrar todo lo que va a necesitar, y "meter en la pila" es escribir en un hueco fijo, según sp_depth. Lo más hondo
   que llega se sabe al final: los desplazamientos se ponen entonces (sp_sites). El marco, desde r1:
       0 el r1 de antes; 4, la vuelta del que llamemos; 8, los argumentos del noveno en adelante; la pila del
       recorrido; las variables y los parámetros; 8 bytes de paso para la FPU; los registros guardados; r31 */

enum { R_ADDR32 = 1, R_ADDR16_LO = 4, R_ADDR16_HA = 6, R_REL24 = 10 };   /* reubicaciones de ELF */

#define SLOT 4
#define CAN_FRAMELESS 0
#define FIRST_REG 2          /* las variables en registros: 2..17 son r14..r29 */
#define MAX_REGS 16
static int var_regs(int ptr, int k) { (void)ptr; return k < MAX_REGS ? FIRST_REG + k : -1; }
#define IS_AREG(r) 0
#define XREG(r) ((r) < 2 ? 3 + (r) : 12 + (r))
#define XD0 3
#define XD1 4
#define XA0 11
#define XA1 12
#define XA2 30
#define XT 5                 /* de paso */
#define XT2 6

/* los códigos de condición del recorrido (los del 68000) */
enum { CC_T = 0, CC_F, CC_HI, CC_LS, CC_CC, CC_CS, CC_NE, CC_EQ, CC_VC, CC_VS,
       CC_PL, CC_MI, CC_GE, CC_LT, CC_GT, CC_LE };
/* ... y los de cr0: el bit (0 menor, 1 mayor, 2 igual) y si tiene que estar puesto. Los de sin signo valen tras una
   comparación sin signo (cmplw): branch cambia la que haya justo delante */
static const struct { signed char bit, set; } ppc_cc[16] = {
    {-1, 0}, {-1, 0}, {1, 1}, {1, 0}, {0, 0}, {0, 1}, {2, 0}, {2, 1}, {-1, 0}, {-1, 0},
    {0, 0}, {0, 1}, {0, 0}, {0, 1}, {1, 1}, {1, 0}};
static int cc_unsigned(int cc) { return cc == CC_HI || cc == CC_LS || cc == CC_CC || cc == CC_CS; }

/* ---- el marco de la función ---- */
static int sp_depth;                     /* (gen68k.c) */
static int fn_nparams, fn_base;          /* fn_base: lo que ocupan los registros guardados y el hueco de la FPU */
static int fn_max_sp, fn_out;            /* lo más hondo de la pila del recorrido; bytes de argumentos en la pila */
static int fn_far;                       /* función larga: los saltos condicionales, en dos instrucciones */
static uint32_t fn_start, fn_size1;      /* dónde empieza; lo que ocupó en la primera pasada */
typedef struct { uint32_t at; int depth; } SpSite;
static struct { SpSite *v; int n, cap; } sp_sites;
static int frame_off(int n) { return -fn_base - 4 * (fn_nparams + n); }
static int global_off(int i) { return 16 + 4 * i; }   /* (ver data_start) */

/* ---- el código ---- */
static uint32_t x0_dirty = 0;            /* d0 cambió después de la última comparación: un Bcc lo compara antes */
static uint32_t d0_slot_at = (uint32_t)-1;   /* lo último fue guardar d0 en lo alto de la pila (load_args) */

static void ins(uint32_t v) { buf_long(&obj->code, v); }

static uint32_t ins_at(uint32_t at)
{
    uint8_t *p = obj->code.p + at;
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void ins_put(uint32_t at, uint32_t v)
{
    uint8_t *p = obj->code.p + at;
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static void l(uint32_t v) { buf_long(&obj->code, v); }   /* un dato de una tabla del código (descriptores) */

/* ---- codificación ---- */
enum { O_MULLI = 7, O_CMPLWI = 10, O_CMPWI = 11, O_ADDIC_ = 13, O_ADDI = 14, O_ADDIS = 15, O_ORI = 24,
       O_ORIS = 25, O_XORIS = 27, O_ANDI_ = 28, O_ANDIS_ = 29, O_LWZ = 32, O_LBZ = 34, O_STW = 36, O_STWU = 37, O_STB = 38,
       O_LHZ = 40, O_LHA = 42, O_STH = 44, O_LFS = 48, O_LFD = 50, O_STFS = 52, O_STFD = 54 };
enum { X_CMPW = 0, X_LWZX = 23, X_SLW = 24, X_AND = 28, X_CMPLW = 32, X_SUBF = 40, X_LBZX = 87, X_NEG = 104, X_NOR = 124,
       X_STWX = 151, X_ADDZE = 202, X_MULLW = 235, X_ADD = 266, X_XOR = 316, X_OR = 444, X_DIVW = 491, X_SRAW = 792,
       X_SRAWI = 824, X_EXTSH = 922, X_EXTSB = 954 };

/* op t, imm(a), o con los campos de una operación inmediata */
static void dform(int op, int t, int a, nlong imm)
{
    ins((uint32_t)op << 26 | (uint32_t)t << 21 | (uint32_t)a << 16 | ((uint32_t)imm & 0xFFFF));
}
/* los campos en el orden de la instrucción: en las lógicas y los desplazamientos, s es el origen y a el destino */
static void xform(int xo, int s, int a, int b, int rc)
{
    ins(31u << 26 | (uint32_t)s << 21 | (uint32_t)a << 16 | (uint32_t)b << 11 | (uint32_t)xo << 1 | (uint32_t)rc);
}
static void rlwinm(int a, int s, int sh, int mb, int me, int rc)
{
    ins(21u << 26 | (uint32_t)s << 21 | (uint32_t)a << 16 | (uint32_t)sh << 11 | (uint32_t)mb << 6 | (uint32_t)me << 1 |
        (uint32_t)rc);
}
static void slwi(int a, int s, int n) { rlwinm(a, s, n, 0, 31 - n, 0); }

/* ---- etiquetas y saltos ---- */
/* kind: 0 b o bl, 1 salto condicional, 3 la dirección de una etiqueta (lis y addi), 4 un puntero a ella en una tabla */
static struct { nlong *v; int n, cap; } labels;  /* posición en el código, -1 sin poner */
typedef struct { uint32_t at; int label; int kind; } Fixup;
static struct { Fixup *v; int n, cap; } fixups;

static int new_label(void)
{
    VEC_PUSH(labels, -1);
    nn_label_new(labels.n - 1);
    return labels.n - 1;
}
static void label_put(int l, nlong v) { labels.v[l] = v; }
static void labels_undo(int labels_n, int fixups_n)
{
    (void)labels_n;
    (void)fixups_n;
    while (sp_sites.n && sp_sites.v[sp_sites.n - 1].at >= (uint32_t)obj->code.n) sp_sites.n--;
    d0_slot_at = (uint32_t)-1;
}

static void cmp_x0_zero(void) { dform(O_CMPWI, 0, XD0, 0); x0_dirty = 0; }

/* Las banderas, como en ARM (ta64_base.c): cada camino que llega a una etiqueta las deja puestas según d0 */
static void def_label(int l)
{
    if (x0_dirty) cmp_x0_zero();
    labels.v[l] = (nlong)obj->code.n;
    x0_dirty = 0;
    d0_slot_at = (uint32_t)-1;
    nn_label(l);
}
static void def_label_fwd(int l) { def_label(l); }
static void flags_set(int reg, int full) { (void)reg; (void)full; }

static void add_reloc_t(uint32_t off, int hunk, const char *sym, int type, nlong addend, int in_data)
{
    Reloc r;
    r.off = off;
    r.hunk = hunk;
    r.sym = sym;
    r.type = type;
    r.addend = addend;
    r.in_data = in_data;
    VEC_PUSH(obj->relocs, r);
}

static void fixup(int label, int kind)
{
    Fixup f;
    f.at = (uint32_t)obj->code.n;
    f.label = label;
    f.kind = kind;
    VEC_PUSH(fixups, f);
    nn_jump(label, kind < 2);
}

static void branch(int cc, int label)
{
    uint32_t bo;
    if (cc == CC_F) return;
    if (x0_dirty) cmp_x0_zero();
    if (cc == CC_T) {
        fixup(label, 0);
        ins(0x48000000);                               /* b */
        nn_dead();
        return;
    }
    if (ppc_cc[cc].bit < 0) fatal("condición sin generar (dashc para PowerPC)");
    if (cc_unsigned(cc)) {
        uint32_t c = ins_at((uint32_t)obj->code.n - 4);
        if ((c & 0xFFE007FF) == 0x7C000000) ins_put((uint32_t)obj->code.n - 4, c | X_CMPLW << 1);
        else if ((c & 0xFFE007FF) != (0x7C000000 | X_CMPLW << 1) && c >> 26 != O_CMPLWI)
            fatal("comparación sin signo sin generar (dashc para PowerPC)");
    }
    bo = (ppc_cc[cc].set ? 12u : 4u) << 21 | (uint32_t)ppc_cc[cc].bit << 16;
    if (fn_far) {
        ins(0x40000000 | (bo ^ 8u << 21) | 8);         /* bc al revés, por encima del b */
        fixup(label, 0);
        ins(0x48000000);
    } else {
        fixup(label, 1);
        ins(0x40000000 | bo);
    }
}

/* ---- la pila del recorrido ---- */
/* op t, off(sp): un acceso a lo que está a off de lo alto; el desplazamiento se pone al acabar la función */
static void sp_ins(int op, int t, int off)
{
    SpSite s;
    s.at = (uint32_t)obj->code.n;
    s.depth = sp_depth - off;
    VEC_PUSH(sp_sites, s);
    dform(op, t, 1, 0);
}

static void sp_grow(int bytes)
{
    sp_depth += bytes;
    if (sp_depth > fn_max_sp) fn_max_sp = sp_depth;
}

/* ---- llamadas: los argumentos que dejó el recorrido en la pila (el 0, arriba) a r3-r10 y, del noveno en adelante, a
   8(r1) ---- */
static void load_args(int nargs)
{
    int i;
    if (nargs == 1 && d0_slot_at == (uint32_t)obj->code.n) return;   /* (acaba de salir de r3) */
    for (i = 8; i < nargs; i++) {
        sp_ins(O_LWZ, 0, 4 * i);
        dform(O_STW, 0, 1, 8 + 4 * (i - 8));
    }
    if (nargs > 8 && 4 * (nargs - 8) > fn_out) fn_out = 4 * (nargs - 8);
    for (i = 0; i < nargs && i < 8; i++) sp_ins(O_LWZ, 3 + i, 4 * i);
}

static void jsr_label(int label)
{
    fixup(label, 0);
    ins(0x48000001);                                   /* bl */
    x0_dirty = 1;
}

/* el nombre de C: los del recorrido llevan un _ delante (el del 68000) */
static const char *c_name(const char *sym) { return sym[0] == '_' ? sym + 1 : sym; }

static void jsr_sym(const char *sym)
{
    add_reloc_t((uint32_t)obj->code.n, -1, c_name(sym), R_REL24, 0, 0);
    ins(0x48000001);                                   /* bl símbolo */
    x0_dirty = 1;
}

static void fop(int op, int d, int a, int b, int c, int xo)
{
    ins((uint32_t)op << 26 | (uint32_t)d << 21 | (uint32_t)a << 16 | (uint32_t)b << 11 | (uint32_t)c << 6 | (uint32_t)xo << 1);
}
#define FSCR (-fn_base)                                /* los 8 bytes de paso de la FPU, desde r31 */

/* Float: el recorrido pide las funciones de libgcc del 68000 con los bits del Float en la pila; aquí, la FPU */
static int fpu_call(const char *sym)
{
    static const struct { const char *name; int xo; } ops[] = {
        {"___addsf3", 21}, {"___subsf3", 20}, {"___mulsf3", 25}, {"___divsf3", 18},
        {"___cmpsf2", -1}, {"___floatsisf", -2}, {"___fixsfsi", -3}};
    int i, xo;
    for (i = 0; i < (int)(sizeof ops / sizeof ops[0]) && strcmp(sym, ops[i].name); i++) ;
    if (i == (int)(sizeof ops / sizeof ops[0])) return 0;
    xo = ops[i].xo;
    if (xo == -2) {
        /* un entero a Float: 0x43300000 y el entero con el signo dado la vuelta son el Double 2^52 + 2^31 + n */
        dform(O_ADDIS, 0, 0, 0x4330);
        dform(O_STW, 0, 31, FSCR);
        dform(O_ADDIS, 0, 0, 0x8000);
        dform(O_STW, 0, 31, FSCR + 4);
        dform(O_LFD, 1, 31, FSCR);
        sp_ins(O_LWZ, XT, 0);
        dform(O_XORIS, XT, XT, 0x8000);
        dform(O_STW, XT, 31, FSCR + 4);
        dform(O_LFD, 0, 31, FSCR);
        fop(63, 0, 0, 1, 0, 20);                       /* fsub f0,f0,f1 */
        fop(63, 0, 0, 0, 0, 12);                       /* frsp f0,f0 */
    } else {
        sp_ins(O_LFS, 0, 0);
        if (xo == -3) {
            fop(63, 0, 0, 0, 0, 15);                   /* fctiwz f0,f0 */
            dform(O_STFD, 0, 31, FSCR);
            dform(O_LWZ, XD0, 31, FSCR + 4);
            x0_dirty = 1;
            return 1;
        }
        sp_ins(O_LFS, 1, 4);
        if (xo == -1) {
            /* -1, 0 o 1; con un NaN, 1 (como __cmpsf2) */
            fop(63, 0, 0, 1, 0, 0);                    /* fcmpu cr0,f0,f1 */
            dform(O_ADDI, XD0, 0, -1);
            ins(0x41800010);                           /* blt +16 */
            dform(O_ADDI, XD0, 0, 0);
            ins(0x41820008);                           /* beq +8 */
            dform(O_ADDI, XD0, 0, 1);
            x0_dirty = 1;
            return 1;
        }
        if (xo == 25) fop(59, 0, 0, 0, 1, 25);         /* fmuls f0,f0,f1 (el segundo, en el campo C) */
        else fop(59, 0, 0, 1, 0, xo);
    }
    dform(O_STFS, 0, 31, FSCR);
    dform(O_LWZ, XD0, 31, FSCR);
    x0_dirty = 1;
    return 1;
}

static void call_sym(const char *sym, int nargs)
{
    if (fpu_call(sym)) return;
    load_args(nargs);
    jsr_sym(sym);
}
static void call_label(int label, int nargs) { load_args(nargs); jsr_label(label); }

static void resolve_fixups(void)
{
    int i;
    for (i = 0; i < fixups.n; i++) {
        Fixup *f = &fixups.v[i];
        nlong target = labels.v[f->label], d;
        if (target < 0) fatal("etiqueta sin poner (fallo de dashc)");
        d = target - (nlong)f->at;
        switch (f->kind) {
        case 0:
            if (d < -(1LL << 25) || d >= (1LL << 25)) fatal("salto de más de 32 MB");
            ins_put(f->at, ins_at(f->at) | ((uint32_t)d & 0x3FFFFFC));
            break;
        case 1:
            if (d < -32768 || d > 32767) fatal("salto condicional de más de 32 KB (fallo de dashc)");
            ins_put(f->at, ins_at(f->at) | ((uint32_t)d & 0xFFFC));
            break;
        case 3:
            add_reloc_t(f->at + 2, HK_CODE, NULL, R_ADDR16_HA, target, 0);
            add_reloc_t(f->at + 6, HK_CODE, NULL, R_ADDR16_LO, target, 0);
            break;
        case 4: add_reloc_t(f->at, HK_CODE, NULL, R_ADDR32, target, 0); break;
        }
    }
}

/* ---- los datos: 16 bytes a 0, las globales (4 bytes cada una), las ventanas, las tablas, los textos ----
   (los 16 primeros: el runtime mira la cabecera de un texto, 12 bytes antes, para saber si es de Dash) */
static void data_start(void)
{
    int i;
    if (!obj->data.n) for (i = 0; i < 4; i++) buf_long(&obj->data, 0);
}

static uint32_t data_align(void)
{
    data_start();
    while (obj->data.n & 3) buf_byte(&obj->data, 0);
    return (uint32_t)obj->data.n;
}

static nlong data_word(nlong v)                          /* una palabra de los datos; devuelve dónde está */
{
    nlong off = (nlong)data_align();
    buf_long(&obj->data, (uint32_t)v);
    return off;
}

static void data_elem(nlong v) { data_word(v); }
