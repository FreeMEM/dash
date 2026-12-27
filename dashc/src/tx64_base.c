/* Generador de x86-64 de dashc (Dash 3.0, docs/DASH3_LOOP.md, fase E2): lo que sabe de las instrucciones de Intel.
   Lo incluye gen68k.c (con -DDASH_A64 -DDASH_X64) donde va ta64_base.c, con las mismas funciones: el recorrido es el
   mismo y el objeto, un ELF64 que se enlaza con el runtime de escritorio (runtime/anfitrion: la libc del sistema).

   Registros: d0 = rax, d1 = rcx, a0 = rsi, a1 = rdi, a2 = r15 (se guarda); las variables en rbx, r12, r13, r14; r11
   y r10 de paso (XT, XT2), r9 y r8 de paso propio de este fichero (XS, XS2); rdx, el de idiv. Un Int vive en 64 bits
   con el signo extendido (las operaciones se hacen en 32 y se extienden con movsxd).

   Las llamadas, como en C (System V): los argumentos en rdi, rsi, rdx, rcx, r8, r9 y los demás en la pila; el
   resultado en rax. El recorrido deja cada argumento en 16 bytes de la pila (el 0, arriba) y load_args los pasa.

   En Windows (--windows, x64_win: fase E6) las llamadas son las de Microsoft: los argumentos en rcx, rdx, r8 y r9,
   los demás en la pila encima de 32 bytes que el llamado puede usar (se reservan en cada llamada), y rsi y rdi se
   guardan (el prólogo los guarda). El objeto, COFF (coff.c).

   Las banderas: como en ARM (ta64_base.c), lo que el 68000 hace al mover a d0 se hace comparando rax con 0 antes de
   saltar (x0_dirty). Lo que en el 68000 no toca las banderas (lea, la pila, movem) aquí tampoco: lea y mov. */

/* reubicaciones de ELF que usa el generador (R_X86_64_*) */
enum { R_ABS64 = 1, R_PC32 = 2, R_PLT32 = 4 };

#define SLOT 16              /* lo que ocupa cada cosa de la pila (rsp siempre alineado a 16) */
#define CAN_FRAMELESS 0      /* siempre con marco */
#define FIRST_REG 2          /* las variables en registros: 2..5 son rbx, r12, r13, r14 */
#define MAX_REGS 4
static int var_regs(int ptr, int k) { (void)ptr; return k < MAX_REGS ? FIRST_REG + k : -1; }
#define IS_AREG(r) 0
static const int x64_var_reg[4] = { 3, 12, 13, 14 };
#define XREG(r) ((r) < 2 ? (r) : x64_var_reg[(r) - 2])   /* d0 = rax (0), d1 = rcx (1) */
#define XA0 6                /* rsi */
#define XA1 7                /* rdi */
#define XA2 15               /* r15 */
#define XT 11                /* r11 */
#define XT2 10               /* r10 */
#define XS 9                 /* r9 (de este fichero) */
#define XS2 8                /* r8 (de este fichero) */
#define XSP 4                /* rsp */
#define XBP 5                /* rbp */
#define XDX 2                /* rdx */

/* los códigos de condición del recorrido (los del 68000) */
enum { CC_T = 0, CC_F, CC_HI, CC_LS, CC_CC, CC_CS, CC_NE, CC_EQ, CC_VC, CC_VS,
       CC_PL, CC_MI, CC_GE, CC_LT, CC_GT, CC_LE };
/* ... y los de Intel (cmp a, b hace a - b y el acarreo es el préstamo, como en el 68000) */
static const int x86_cc[16] = { -1, -1, 7, 6, 3, 2, 5, 4, 1, 0, 9, 8, 0xD, 0xC, 0xF, 0xE };

/* los huecos del marco: primero los parámetros (param_off, -8 * (i + 1)) y después las variables; el recorrido crea
   los de los parámetros antes que ninguna variable, así que fn_nparams ya es el de la función */
static int fn_nparams;
static int frame_off(int n) { return -8 * (fn_nparams + n); }
static int global_off(int i) { return 16 + 8 * i; }   /* (ver data_start) */

/* ---- el código ---- */
static uint32_t x0_dirty = 0;   /* rax cambió después de la última comparación: un Bcc tiene que compararlo antes */

/* Las tablas que el recorrido pone "en el código" van a los datos (como en ARM: ver ta64_base.c) */
#define DATA_LABEL (1LL << 40)
static int in_table = 0;
static void data_start(void);
static struct { int *v; int n, cap; } pend_labels;
static struct { nlong *v; int n, cap; } labels;  /* posición en el código, -1 sin poner */
static void place_pending(nlong at)
{
    int i;
    for (i = 0; i < pend_labels.n; i++) labels.v[pend_labels.v[i]] = at;
    pend_labels.n = 0;
}

/* un byte de una instrucción (el primero sitúa las etiquetas pendientes) */
static void cb(int v)
{
    if (pend_labels.n) place_pending((nlong)obj->code.n);
    in_table = 0;
    buf_byte(&obj->code, v & 0xFF);
}

static void c32(uint32_t v) { cb((int)(v & 0xFF)); cb((int)(v >> 8 & 0xFF)); cb((int)(v >> 16 & 0xFF)); cb((int)(v >> 24)); }

static uint32_t get32(uint32_t at)
{
    uint8_t *p = obj->code.p + at;
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put32(uint32_t at, uint32_t v)
{
    uint8_t *p = obj->code.p + at;
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

/* un LONG de los datos (little-endian) */
static void dlong(uint32_t v)
{
    buf_byte(&obj->data, (int)(v & 0xFF)); buf_byte(&obj->data, (int)(v >> 8 & 0xFF));
    buf_byte(&obj->data, (int)(v >> 16 & 0xFF)); buf_byte(&obj->data, (int)(v >> 24));
}

/* un dato de una tabla (descriptores) */
static void l(uint32_t v)
{
    if (!in_table) { buf_long(&obj->code, v); return; }
    if (pend_labels.n) place_pending((nlong)obj->data.n | DATA_LABEL);
    dlong(v);
}

static void a64_todo(const char *what)
{
    fatal("dashc para x86-64: aún no está %s", what);
}

/* ---- codificación: prefijo, REX, código de operación (op: 1-3 bytes, el más alto primero) y ModRM ---- */
static void op_bytes(uint32_t op)
{
    if (op > 0xFFFF) cb((int)(op >> 16));
    if (op > 0xFF) cb((int)(op >> 8 & 0xFF));
    cb((int)(op & 0xFF));
}

/* pfx: 0 o 0x66/0xF2/0xF3; w: REX.W; byte: un registro de 8 bits (sil, dil...: REX aunque no haga falta otra cosa) */
static void rex(int pfx, int w, int reg, int index, int base, int byte)
{
    int r = 0x40 | w << 3 | (reg >> 3 & 1) << 2 | (index >> 3 & 1) << 1 | (base >> 3 & 1);
    if (pfx) cb(pfx);
    if (r != 0x40 || (byte && ((reg & 7) >= 4 || (base & 7) >= 4))) cb(r);
}

/* op reg, rm (los dos registros) */
static void op_r(int pfx, int w, uint32_t op, int reg, int rm)
{
    rex(pfx, w, reg, 0, rm, 0);
    op_bytes(op);
    cb(0xC0 | (reg & 7) << 3 | (rm & 7));
}

/* lo mismo con un registro de 8 bits en rm o en reg (setcc, movzx...) */
static void op_r8(int pfx, int w, uint32_t op, int reg, int rm)
{
    rex(pfx, w, reg, 0, rm, 1);
    op_bytes(op);
    cb(0xC0 | (reg & 7) << 3 | (rm & 7));
}

/* op reg, [base + index << sc + disp] (index -1: sin índice); byte: el registro de 8 bits */
static void op_mx(int pfx, int w, uint32_t op, int reg, int base, int index, int sc, nlong disp, int byte)
{
    int mod, sib = index >= 0 || (base & 7) == 4;
    if (disp < -0x80000000LL || disp > 0x7FFFFFFFLL) fatal("desplazamiento de más de 2 GB (dashc para x86-64)");
    rex(pfx, w, reg, index >= 0 ? index : 0, base, byte && (reg & 7) >= 4 ? 1 : 0);
    op_bytes(op);
    mod = disp == 0 && (base & 7) != 5 ? 0 : disp >= -128 && disp < 128 ? 1 : 2;
    cb(mod << 6 | (reg & 7) << 3 | (sib ? 4 : (base & 7)));
    if (sib) cb(sc << 6 | ((index >= 0 ? index : 4) & 7) << 3 | (base & 7));
    if (mod == 1) cb((int)(disp & 0xFF));
    else if (mod == 2) c32((uint32_t)disp);
}

static void op_m(int pfx, int w, uint32_t op, int reg, int base, nlong disp) { op_mx(pfx, w, op, reg, base, -1, 0, disp, 0); }

static void add_reloc_t(uint32_t off, int hunk, const char *sym, int type, nlong addend)
{
    Reloc r;
    r.off = off;
    r.hunk = hunk;
    r.sym = sym;
    r.type = type;
    r.addend = addend;
    r.in_data = 0;
    VEC_PUSH(obj->relocs, r);
}

/* una reubicación en una tabla de los datos */
static void add_reloc_d(uint32_t off, int hunk, int type, nlong addend)
{
    add_reloc_t(off, hunk, NULL, type, addend);
    obj->relocs.v[obj->relocs.n - 1].in_data = 1;
}

/* el nombre de C: los del recorrido llevan un _ delante (el del 68000) */
static const char *c_name(const char *sym) { return sym[0] == '_' ? sym + 1 : sym; }

/* op reg, [rip + algo]: algo es la posición off de los datos (sym NULL) o un símbolo de fuera; tail, los bytes que
   van detrás del desplazamiento (un inmediato) */
static void op_rip(int pfx, int w, uint32_t op, int reg, const char *sym, nlong off, int tail)
{
    rex(pfx, w, reg, 0, 0, 0);
    op_bytes(op);
    cb((reg & 7) << 3 | 5);
    if (sym) add_reloc_t((uint32_t)obj->code.n, -1, c_name(sym), R_PC32, off - 4 - tail);
    else add_reloc_t((uint32_t)obj->code.n, HK_DATA, NULL, R_PC32, off - 4 - tail);
    c32(0);
}

/* ---- etiquetas y saltos ---- */
/* kind: 0 jmp, 1 jcc, 2 call (rel32 en el código), 3 lea de una etiqueta (del código o de los datos), 4 puntero de
   64 bits a una etiqueta (en una tabla de los datos) */
typedef struct { uint32_t at; int label; int kind; int in_data; } Fixup;
static struct { Fixup *v; int n, cap; } fixups;

static int new_label(void)
{
    VEC_PUSH(labels, -1);
    nn_label_new(labels.n - 1);
    return labels.n - 1;
}

static void label_put(int l, nlong v) { labels.v[l] = v; }
static void labels_undo(int labels_n, int fixups_n) { (void)labels_n; (void)fixups_n; }

static void cmp_x0_zero(void);
static void def_label(int l)
{
    if (in_table) { VEC_PUSH(pend_labels, l); return; }
    if (x0_dirty) cmp_x0_zero();       /* (el camino que sigue de largo) */
    labels.v[l] = (nlong)obj->code.n;
    x0_dirty = 0;
    nn_label(l);
}
static void def_label_fwd(int l) { def_label(l); }

static void flags_set(int reg, int full) { (void)reg; (void)full; }   /* (Intel no compara al mover) */

/* at: donde está el rel32 (o el puntero) */
static void fixup_at(uint32_t at, int label, int kind)
{
    Fixup f;
    f.at = at;
    f.label = label;
    f.kind = kind;
    f.in_data = in_table;
    VEC_PUSH(fixups, f);
    nn_jump(label, kind < 2 && !in_table);
}

static void fixup(int label, int kind) { fixup_at((uint32_t)(in_table ? obj->data.n : obj->code.n), label, kind); }

static void cmp_x0_zero(void) { op_r(0, 1, 0x85, 0, 0); x0_dirty = 0; }   /* test rax, rax */

/* Bcc etiqueta (CC_T = jmp). Si rax cambió tras la última comparación, se compara con 0 (el 68000 lo hace al mover) */
static void branch(int cc, int label)
{
    if (cc == CC_F) return;
    if (x0_dirty) cmp_x0_zero();
    if (cc == CC_T) {
        cb(0xE9);                                      /* jmp rel32 */
        fixup(label, 0);
        c32(0);
        x0_dirty = 0;                                  /* (después no se llega de largo) */
        nn_dead();
        return;
    }
    cb(0x0F); cb(0x80 | x86_cc[cc]);                   /* jcc rel32 */
    fixup(label, 1);
    c32(0);
}

/* un salto corto hacia delante dentro de una secuencia (cc -1: jmp); devuelve dónde se pone su destino */
static uint32_t j8(int cc)
{
    if (cc < 0) cb(0xEB); else cb(0x70 | cc);
    cb(0);
    return (uint32_t)obj->code.n;
}

static void j8_here(uint32_t at)
{
    nlong d = (nlong)obj->code.n - (nlong)at;
    if (d > 127) fatal("salto corto de más de 127 bytes (fallo de dashc)");
    obj->code.p[at - 1] = (uint8_t)d;
}

/* ---- llamadas: los argumentos que dejó el recorrido en la pila (el 0, arriba, cada uno en 16 bytes) ---- */
static const int sysv_arg_reg[6] = { 7, 6, 2, 1, 8, 9 };   /* rdi, rsi, rdx, rcx, r8, r9 */
static const int win_arg_reg[4] = { 1, 2, 8, 9 };          /* rcx, rdx, r8, r9 */
#define arg_reg (x64_win ? win_arg_reg : sysv_arg_reg)
#define NARG_REGS (x64_win ? 4 : 6)
#define ARG0 arg_reg[0]
#define ARG1 arg_reg[1]

/* Windows: lo que la llamada que viene bajó rsp (los 32 bytes del llamado y los argumentos de la pila); -1, nada */
static int w64_pending = -1;

static void lea(int d, int base, nlong off);
static void w64_reserve(int nargs)                     /* rsp -= los 32 bytes y los argumentos que no van en registros */
{
    int x = nargs > 4 ? (32 + 8 * (nargs - 4) + 15) & ~15 : 32, i;
    lea(XSP, XSP, -x);
    for (i = 4; i < nargs; i++) {
        op_m(0, 1, 0x8B, XT, XSP, x + 16 * i);
        op_m(0, 1, 0x89, XT, XSP, 32 + 8 * (i - 4));
    }
    w64_pending = x;
}
static void w64_before_call(void) { if (x64_win && w64_pending < 0) w64_reserve(0); }
static void w64_after_call(void)
{
    if (x64_win && w64_pending >= 0) lea(XSP, XSP, w64_pending);
    w64_pending = -1;
}

static void load_args(int nargs)
{
    int i;
    for (i = 0; i < nargs && i < NARG_REGS; i++) op_m(0, 1, 0x8B, arg_reg[i], XSP, 16 * i);   /* mov reg, [rsp + 16i] */
    if (x64_win) { w64_reserve(nargs); return; }
    /* los que no caben en registros, juntos (de 8 en 8) desde rsp, como los espera C: cada uno a un sitio más bajo
       que el suyo o que el de uno ya leído */
    for (i = 6; i < nargs; i++) {
        op_m(0, 1, 0x8B, XT, XSP, 16 * i);
        op_m(0, 1, 0x89, XT, XSP, 8 * (i - 6));
    }
}

static void jsr_label(int label)
{
    w64_before_call();
    cb(0xE8);                                          /* call rel32 */
    fixup(label, 2);
    c32(0);
    w64_after_call();
    x0_dirty = 1;
}

static void jsr_sym(const char *sym)
{
    w64_before_call();
    cb(0xE8);                                          /* call sym */
    add_reloc_t((uint32_t)obj->code.n, -1, c_name(sym), R_PLT32, -4);
    c32(0);
    w64_after_call();
    x0_dirty = 1;
}

/* Float: el recorrido pide las funciones de libgcc del 68000 (___addsf3, ___cmpsf2...), con los bits del float en
   los dos primeros argumentos (edi, esi; en Windows, ecx, edx); aquí son instrucciones de SSE. El resultado, como un
   Int. */
static int fpu_call(const char *sym)
{
    static const struct { const char *name; uint32_t op; } ops[] = {
        {"___addsf3", 0x0F58}, {"___subsf3", 0x0F5C}, {"___mulsf3", 0x0F59}, {"___divsf3", 0x0F5E},
        {"___cmpsf2", 0}, {"___floatsisf", 1}, {"___fixsfsi", 2}};
    int i;
    for (i = 0; i < (int)(sizeof ops / sizeof ops[0]) && strcmp(sym, ops[i].name); i++) ;
    if (i == (int)(sizeof ops / sizeof ops[0])) return 0;
    if (x64_win) w64_after_call();                     /* (no hay llamada: lo reservado vuelve) */
    if (ops[i].op == 1) {
        op_r(0xF3, 0, 0x0F2A, 0, ARG0);                /* cvtsi2ss xmm0, edi */
        op_r(0x66, 0, 0x0F7E, 0, 0);                   /* movd eax, xmm0 */
    } else if (ops[i].op == 2) {
        op_r(0x66, 0, 0x0F6E, 0, ARG0);                /* movd xmm0, edi */
        op_r(0xF3, 0, 0x0F2C, 0, 0);                   /* cvttss2si eax, xmm0 (hacia 0, como C) */
    } else {
        op_r(0x66, 0, 0x0F6E, 0, ARG0);                /* movd xmm0, edi */
        op_r(0x66, 0, 0x0F6E, 1, ARG1);                /* movd xmm1, esi */
        if (ops[i].op) {
            op_r(0xF3, 0, ops[i].op, 0, 1);            /* addss/subss/mulss/divss xmm0, xmm1 */
            op_r(0x66, 0, 0x0F7E, 0, 0);               /* movd eax, xmm0 */
        } else {
            /* -1, 0 o 1; con un NaN, 1 (como __cmpsf2) */
            uint32_t a, b, c;
            op_r(0, 0, 0x0F2E, 0, 1);                  /* ucomiss xmm0, xmm1 */
            cb(0xB8); c32(1);                          /* mov eax, 1 */
            a = j8(0xA);                               /* jp: NaN */
            b = j8(7);                                 /* ja: mayor */
            cb(0xB8); c32(0);                          /* mov eax, 0 */
            c = j8(4);                                 /* je */
            cb(0xB8); c32(0xFFFFFFFF);                 /* mov eax, -1 */
            j8_here(a); j8_here(b); j8_here(c);
        }
    }
    op_r(0, 1, 0x63, 0, 0);                            /* movsxd rax, eax */
    x0_dirty = 1;
    return 1;
}

static void call_sym(const char *sym, int nargs)
{
    load_args(nargs);
    if (fpu_call(sym)) return;
    jsr_sym(sym);
}
static void call_label(int label, int nargs) { load_args(nargs); jsr_label(label); }

/* una función de C de @extern: los argumentos de fmask (Float, o los bits de un Double) van en xmm0-xmm7 y los
   demás en rdi...; los que no caben, a la pila en su orden. al = cuántos van en xmm (lo pide una variádica) */
static void call_ffi(const char *sym, int nargs, unsigned fmask)
{
    int i, ri = 0, fi = 0, k = 0;
    if (x64_win) {
        /* Windows: cada argumento en su sitio (el i, en rcx... o xmm_i); un decimal, en los dos (las variádicas lo
           leen del entero) */
        for (i = 0; i < nargs && i < 4; i++) {
            op_m(0, 1, 0x8B, win_arg_reg[i], XSP, 16 * i);
            if (fmask >> i & 1) op_m(0xF3, 0, 0x0F7E, i, XSP, 16 * i);   /* movq xmm_i, [rsp + 16i] */
        }
        w64_reserve(nargs);
        jsr_sym(sym);
        return;
    }
    for (i = 0; i < nargs; i++) {
        if (fmask >> i & 1) {
            if (fi < 8) { op_m(0xF3, 0, 0x0F7E, fi++, XSP, 16 * i); continue; }   /* movq xmm, [rsp + 16i] */
        } else if (ri < 6) { op_m(0, 1, 0x8B, arg_reg[ri++], XSP, 16 * i); continue; }
        op_m(0, 1, 0x8B, XT, XSP, 16 * i);             /* (a la pila, de 8 en 8 desde rsp) */
        op_m(0, 1, 0x89, XT, XSP, 8 * k++);
    }
    cb(0xB8); c32((uint32_t)fi);                       /* mov eax, fi */
    jsr_sym(sym);
}

static void ffi_ret_float(void) { op_r(0x66, 0, 0x0F7E, 0, 0); op_r(0, 1, 0x63, 0, 0); x0_dirty = 1; }   /* movd eax, xmm0; movsxd */
static void ffi_ret_double(void) { op_r(0x66, 1, 0x0F7E, 0, 0); x0_dirty = 1; }                         /* movq rax, xmm0 */

static void resolve_fixups(void)
{
    int i;
    if (pend_labels.n) place_pending((nlong)obj->code.n);   /* (detrás de la última tabla no hay nada) */
    for (i = 0; i < fixups.n; i++) {
        Fixup *f = &fixups.v[i];
        nlong target = labels.v[f->label];
        int sec = HK_CODE;
        if (target < 0) fatal("etiqueta sin poner (fallo de dashc)");
        if (target & DATA_LABEL) { sec = HK_DATA; target &= ~DATA_LABEL; }
        if (f->kind != 3 && f->kind != 4 && (sec != HK_CODE || f->in_data)) fatal("salto a una tabla (fallo de dashc)");
        switch (f->kind) {
        case 0: case 1: case 2:
            put32(f->at, (uint32_t)(target - ((nlong)f->at + 4)));
            break;
        case 3:   /* lea reg, [rip + etiqueta] */
            if (sec == HK_CODE) put32(f->at, (uint32_t)(target - ((nlong)f->at + 4)));
            else add_reloc_t(f->at, sec, NULL, R_PC32, target - 4);
            break;
        case 4:
            if (f->in_data) add_reloc_d(f->at, sec, R_ABS64, target);
            else add_reloc_t(f->at, sec, NULL, R_ABS64, target);
            break;
        }
    }
    (void)get32;
}

/* ---- los datos: 16 bytes a 0, las globales (8 bytes cada una), las ventanas, las tablas, los textos ---- */
static void data_start(void)
{
    if (!obj->data.n) { buf_long(&obj->data, 0); buf_long(&obj->data, 0); buf_long(&obj->data, 0); buf_long(&obj->data, 0); }
}

static nlong data_word(nlong v)                          /* una palabra (8 bytes) de los datos; devuelve dónde está */
{
    nlong off;
    data_start();
    while (obj->data.n & 7) buf_byte(&obj->data, 0);
    off = (nlong)obj->data.n;
    dlong((uint32_t)v); dlong((uint32_t)((unsigned nlong)v >> 32));
    return off;
}

static uint32_t data_align(void)
{
    data_start();
    while (obj->data.n & 7) buf_byte(&obj->data, 0);
    return (uint32_t)obj->data.n;
}

static void data_elem(nlong v) { data_word(v); }        /* un elemento de lista: un _DashP */
