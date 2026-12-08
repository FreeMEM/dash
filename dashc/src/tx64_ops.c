/* Generador de x86-64 de dashc (Dash 3.0, docs/DASH3_LOOP.md, fase E2): operandos y operaciones con valores de
   Dash. Lo incluye gen68k.c (con -DDASH_X64) donde va ta64_ops.c, con las mismas funciones. Ver tx64_base.c. */

/* ---- codificación ---- */
static void wrote(int x) { if (x == 0) x0_dirty = 1; }

static void mov_reg(int d, int s)                      /* mov d, s (64 bits) */
{
    if (d == s) return;
    op_r(0, 1, 0x89, s, d);
    wrote(d);
}

static void mov32(int d, int s) { op_r(0, 0, 0x89, s, d); wrote(d); }   /* mov d32, s32 (arriba, ceros) */

static void mov_imm(int d, nlong v)                     /* d = v (64 bits); sin tocar las banderas */
{
    if (v >= 0 && v <= 0xFFFFFFFFLL) {                  /* mov r32, imm32 (con ceros arriba) */
        rex(0, 0, 0, 0, d, 0);
        cb(0xB8 | (d & 7));
        c32((uint32_t)v);
    } else if (v >= -0x80000000LL && v < 0) {           /* mov r64, imm32 (con el signo) */
        op_r(0, 1, 0xC7, 0, d);
        c32((uint32_t)v);
    } else {                                           /* movabs */
        rex(0, 1, 0, 0, d, 0);
        cb(0xB8 | (d & 7));
        c32((uint32_t)v);
        c32((uint32_t)((unsigned nlong)v >> 32));
    }
    wrote(d);
}

static void lea(int d, int base, nlong off) { op_m(0, 1, 0x8D, d, base, off); }   /* (no toca las banderas) */

static void add_imm(int d, int n, nlong k)              /* d = n + k (cualquier k), sin tocar las banderas */
{
    if (k == 0) { mov_reg(d, n); return; }
    if (k >= -0x80000000LL && k <= 0x7FFFFFFFLL) lea(d, n, k);
    else {
        int t = n == XS ? XS2 : XS;
        mov_imm(t, k);
        op_mx(0, 1, 0x8D, d, n, t, 0, 0, 0);           /* lea d, [n + t] */
    }
    wrote(d);
}

/* mov de 64 bits entre un registro y [n + off] */
static void mem64(int load, int t, int n, nlong off)
{
    op_m(0, 1, load ? 0x8B : 0x89, t, n, off);
    if (load) wrote(t);
}

static void mem64_zero(int n, nlong off) { op_m(0, 1, 0xC7, 0, n, off); c32(0); }   /* mov qword [n + off], 0 */

static void ldrsw(int t, int n, nlong off) { op_m(0, 1, 0x63, t, n, off); wrote(t); }   /* movsxd t, dword [n + off] */
static void ldrw(int t, int n, nlong off) { op_m(0, 0, 0x8B, t, n, off); wrote(t); }    /* mov t32, [n + off] */

static void push_x(int t)                              /* lea rsp, [rsp - 16]; mov [rsp], t */
{
    lea(XSP, XSP, -SLOT);
    op_m(0, 1, 0x89, t, XSP, 0);
    sp_depth += SLOT;
}

static void pop_x(int t)                               /* mov t, [rsp]; lea rsp, [rsp + 16] */
{
    op_m(0, 1, 0x8B, t, XSP, 0);
    lea(XSP, XSP, SLOT);
    sp_depth -= SLOT;
    wrote(t);
}

static void sxtw(int d) { op_r(0, 1, 0x63, d, d); }   /* movsxd d, d32 (no toca las banderas) */

/* d32 = n32 op m32 con una instrucción de dos operandos de Intel (opc: la forma "op r/m, reg"); comm: conmutativa */
static void op2(uint32_t opc, int comm, int d, int n, int m)
{
    if (d == n) op_r(0, 0, opc, m, d);
    else if (d != m) { mov32(d, n); op_r(0, 0, opc, m, d); }
    else if (comm) op_r(0, 0, opc, n, d);
    else { mov32(XS, n); op_r(0, 0, opc, m, XS); mov32(d, XS); }
}

/* operaciones de Int (en 32 bits, el resultado extendido): op = 'a' add, 's' sub, '&', '|', '^', '*', '/', '%',
   '<' shl, '>' sar */
static void wop(int op, int d, int n, int m)
{
    switch (op) {   /* (add, sub y and ponen las banderas, como en el 68000: el recorrido a veces las usa) */
    case 'a': op2(0x01, 1, d, n, m); sxtw(d); x0_dirty = 0; return;
    case 's': op2(0x29, 0, d, n, m); sxtw(d); x0_dirty = 0; return;
    case '&': op2(0x21, 1, d, n, m); sxtw(d); x0_dirty = 0; return;
    case '|': op2(0x09, 1, d, n, m); break;
    case '^': op2(0x31, 1, d, n, m); break;
    case '*':                                          /* imul r32, r/m32 (la forma "op reg, r/m") */
        if (d == n) op_r(0, 0, 0x0FAF, d, m);
        else if (d == m) op_r(0, 0, 0x0FAF, d, n);
        else { mov32(d, n); op_r(0, 0, 0x0FAF, d, m); }
        break;
    case '<': case '>':                                /* shl/sar r/m32, cl (la cuenta, módulo 32 como en ARM) */
        mov32(XS, n);
        if (m != 1) { mov_reg(XS2, 1); mov32(1, m); }
        op_r(0, 0, 0xD3, op == '<' ? 4 : 7, XS);
        if (m != 1) mov_reg(1, XS2);
        mov32(d, XS);
        break;
    case '/': case '%': {
        uint32_t ok, neg, done;
        op_r(0, 0, 0x85, m, m);                        /* test m32, m32 */
        ok = j8(5);                                    /* jne */
        jsr_sym("_dl_div_zero");                       /* (no vuelve: "división por cero") */
        j8_here(ok);
        mov32(XS, m);                                  /* el divisor, aparte (m puede ser rax) */
        mov_reg(XS2, 0);                               /* rax, guardado */
        mov32(0, n);
        op_r(0, 0, 0x83, 7, XS); cb(0xFF);             /* cmp r9d, -1: Intel falla con el mínimo / -1 */
        neg = j8(5);                                   /* jne */
        if (op == '/') op_r(0, 0, 0xF7, 3, 0);         /* neg eax */
        else mov_imm(0, 0);
        done = j8(-1);
        j8_here(neg);
        cb(0x99);                                      /* cdq */
        op_r(0, 0, 0xF7, 7, XS);                       /* idiv r9d */
        if (op == '%') mov32(0, XDX);
        j8_here(done);
        mov32(XS, 0);
        mov_reg(0, XS2);
        mov32(d, XS);
        break;
    }
    }
    sxtw(d);
    wrote(d);
}

static int pop_op(int op)                              /* el operador de Dash (P_*) a wop */
{
    switch (op) {
    case P_PLUS: return 'a';
    case P_MINUS: return 's';
    case P_AMP: return '&';
    case P_BAR: return '|';
    case P_CARET: return '^';
    case P_STAR: return '*';
    case P_SLASH: return '/';
    case P_PERCENT: return '%';
    case P_SHL: return '<';
    case P_SHR: return '>';
    }
    return 0;
}

/* direcciones de los datos y de símbolos de fuera (lea rip) */
static void addr_data(int d, nlong off) { op_rip(0, 1, 0x8D, d, NULL, off, 0); wrote(d); }
static void addr_sym(int d, const char *sym) { op_rip(0, 1, 0x8D, d, sym, 0, 0); wrote(d); }

static void addr_label(int d, int label)
{
    rex(0, 1, d, 0, 0, 0);
    cb(0x8D);
    cb((d & 7) << 3 | 5);
    fixup(label, 3);
    c32(0);
    wrote(d);
}

/* ---- variables: registro, marco (desde rbp), global (en los datos) o constante ---- */
static void var_to(int d, Var *v)
{
    switch (v->kind) {
    case V_REG: mov_reg(d, XREG(v->reg)); break;
    case V_LOCAL: mem64(1, d, XBP, v->off); break;
    case V_GLOBAL: op_rip(0, 1, 0x8B, d, NULL, v->off, 0); wrote(d); break;
    case V_CONST: mov_imm(d, v->val); break;
    default: a64_todo("una variable en la pila (sin marco)");
    }
}

static void x_to_var(int s, Var *v)
{
    switch (v->kind) {
    case V_REG: mov_reg(XREG(v->reg), s); break;
    case V_LOCAL: mem64(0, s, XBP, v->off); break;
    case V_GLOBAL: op_rip(0, 1, 0x89, s, NULL, v->off, 0); break;
    default: a64_todo("guardar en una constante o en la pila");
    }
}

/* ---- lo que pide el recorrido (las mismas que t68k_ops.c) ---- */
static int flags_for(Var *v, int cc) { (void)v; (void)cc; return 0; }
static void forget_d0(void) { x0_dirty = 1; }
static void tst_d0(void) { cmp_x0_zero(); }
static void test_d0(void) { cmp_x0_zero(); }
static void load_imm(int reg, nlong v) { mov_imm(XREG(reg), (nlong)(int32_t)v); }
static void load_var(int reg, Var *v) { var_to(XREG(reg), v); }
static int take_move_to_d0(void) { return -1; }
static void store_d0(Var *v) { x_to_var(0, v); }
static void store_d0_stmt(Var *v) { x_to_var(0, v); }

static void add_imm_ea(nlong k, Var *v)                 /* v += k */
{
    if (!k) return;
    if (v->kind == V_REG) {
        int r = XREG(v->reg);
        mov_imm(XT, k);
        wop('a', r, r, XT);
        return;
    }
    var_to(XT, v);
    mov_imm(XT2, k);
    wop('a', XT, XT, XT2);
    x_to_var(XT, v);
}

static uint32_t add_string(const char *s, int len)
{
    uint32_t off;
    data_start();
    off = (uint32_t)obj->data.n;
    buf_bytes(&obj->data, s, len);
    buf_byte(&obj->data, 0);
    if (obj->data.n & 1) buf_byte(&obj->data, 0);
    return off;
}

/* Un literal como texto de Dash fijo para un campo (ver ta64_ops.c) */
static struct { uint32_t off; const char *s; int len; } *dash_lits;
static int n_dash_lits, cap_dash_lits;
static int lit_init_label = -1;
static int autoclose, print_flush;
static void dash_lits_undo(uint32_t data_n)
{
    while (n_dash_lits && dash_lits[n_dash_lits - 1].off >= data_n) n_dash_lits--;
}

static uint32_t dash_lit(const char *s, int len)
{
    int i;
    for (i = 0; i < n_dash_lits; i++)
        if (dash_lits[i].len == len && !memcmp(dash_lits[i].s, s, (size_t)len)) return dash_lits[i].off;
    if (n_dash_lits == cap_dash_lits) {
        cap_dash_lits = cap_dash_lits ? cap_dash_lits * 2 : 16;
        dash_lits = realloc(dash_lits, sizeof(*dash_lits) * (size_t)cap_dash_lits);
    }
    data_align();
    buf_long(&obj->data, 0); buf_long(&obj->data, 0); buf_long(&obj->data, 0); buf_long(&obj->data, 0);
    dash_lits[n_dash_lits].off = add_string(s, len);
    dash_lits[n_dash_lits].s = s;
    dash_lits[n_dash_lits].len = len;
    return dash_lits[n_dash_lits++].off;
}

/* una variable del runtime, al arrancar: un texto (puntero) o un número (un LONG) */
static void set_rt_var(const char *sym, const char *str, nlong n)
{
    if (str) {
        addr_data(XT, add_string(str, (int)strlen(str)));
        op_rip(0, 1, 0x89, XT, sym, 0, 0);             /* mov [rip + sym], r11 */
    } else {
        op_rip(0, 0, 0xC7, 0, sym, 0, 4);              /* mov dword [rip + sym], n */
        c32((uint32_t)n);
    }
}

static void push_d0(void) { push_x(0); }
static void pop_d0(void) { pop_x(0); }

static void pea_string(const char *str, int len)
{
    addr_data(XT, add_string(str, len));
    push_x(XT);
}

static void pop_args(int n)
{
    sp_depth -= SLOT * n;
    if (n) lea(XSP, XSP, SLOT * n);
}

static void move_d0_d1(void) { mov_reg(1, 0); }
static void move_d0_a0(void) { mov_reg(XA0, 0); }
static void zero_d0(void) { mov_imm(0, 0); }
static void cmp_regs(int a, int b) { op_r(0, 1, 0x39, b, a); x0_dirty = 0; }   /* cmp a, b (a - b) */
static void cmp_d1_ea(Var *v) { var_to(XT, v); cmp_regs(1, XT); }
static void pop_a0(void) { pop_x(XA0); }
static void pop_d1(void) { pop_x(1); }
static void load_byte_a0_d1(void) { op_mx(0, 0, 0x0FB6, 0, XA0, 1, 0, 0, 0); wrote(0); }   /* movzx eax, byte [rsi + rcx] */

static void call_a0(const char *sym) { mov_reg(ARG0, XA0); jsr_sym(sym); }                    /* rdi = a0 */
static void call_a0_d1(const char *sym)                /* rdi = a0, rsi = d1 (Windows: rcx y rdx; d1 es rcx: antes) */
{
    if (x64_win) { mov_reg(2, 1); mov_reg(1, XA0); }
    else { mov_reg(7, XA0); mov_reg(6, 1); }
    jsr_sym(sym);
}

/* ---- textos de Dash: la cabecera (_DashStrHdr: size, len, self) delante del texto, 16 bytes ---- */
static void cbz_label(int reg, int label, int nz)      /* (aquí, con test: cambia las banderas) */
{
    op_r(0, 1, 0x85, reg, reg);
    cb(0x0F); cb(nz ? 0x85 : 0x84);
    fixup(label, 1);
    c32(0);
}

static void tst_bit(int reg, int bit)                  /* test reg, 1 << bit */
{
    if (bit < 31) { op_r(0, 1, 0xF7, 0, reg); c32(1U << bit); }
    else { mov_imm(XS, 1LL << bit); op_r(0, 1, 0x85, XS, reg); }
    x0_dirty = 0;
}

/* ¿el texto de a0 es de Dash? Si lo es, a1 = su cabecera; si no, a slow; nil, a nil_label */
static void str_ours(int slow, int nil_label)
{
    cbz_label(XA0, nil_label, 0);
    tst_bit(XA0, 0);
    branch(CC_NE, slow);
    lea(XA1, XA0, -16);
    mem64(1, XT, XA1, 8);                              /* self */
    mov_imm(XT2, 0xDA5C7E57LL);                         /* _DASH_STR_KEY */
    op_mx(0, 1, 0x8D, XT2, XT2, XA1, 0, 0, 0);         /* lea r10, [r10 + rdi] */
    cmp_regs(XT, XT2);
    branch(CC_NE, slow);
}

static void cmp_d1_str_len(void) { ldrw(XT, XA1, 4); cmp_regs(1, XT); }
static void load_str_len(void) { ldrw(0, XA1, 4); }
static void load_a0(Var *vs) { var_to(XA0, vs); }

/* ---- la pila ---- */
static void push_var(Var *v) { var_to(XT, v); push_x(XT); }
static void push_ea(Var *v) { var_to(XT, v); push_x(XT); }
static void push_word(int k) { mov_imm(XT, k); push_x(XT); }
static void push_long(uint32_t k) { mov_imm(XT, (nlong)k); push_x(XT); }
static __attribute__((unused)) void push_sp(void) { mov_reg(XT, XSP); push_x(XT); }
static void push_sp_off(int off) { mem64(1, XT, XSP, off); push_x(XT); }
static void push_label(int label) { addr_label(XT, label); push_x(XT); }
static void push_data(uint32_t off) { addr_data(XT, off); push_x(XT); }
static __attribute__((unused)) void push_sp_addr(int off) { lea(XT, XSP, off); push_x(XT); }
static void push_a0_addr(int off) { lea(XT, XA0, off); push_x(XT); }
static void push_a0(void) { push_x(XA0); }
static void pop_to_a0(int off) { pop_x(XT); mem64(0, XT, XA0, off); }

static void push_data_long(nlong off)
{
    Var g;
    g.kind = V_GLOBAL;
    g.off = (int)off;
    var_to(XT, &g);
    push_x(XT);
}

static void reserve_args(int n)
{
    lea(XSP, XSP, -SLOT * n);
    sp_depth += SLOT * n;
}
static void reserve2(void) { reserve_args(2); }
static void store_d0_arg(int i) { mem64(0, 0, XSP, SLOT * i); }
static void load_arg_d0(int i) { mem64(1, 0, XSP, SLOT * i); }
static void store_arg_imm(int i, nlong k) { mov_imm(XT, k); mem64(0, XT, XSP, SLOT * i); }

static void store_var_data(Var *v, nlong off)
{
    Var g;
    g.kind = V_GLOBAL;
    g.off = (int)off;
    var_to(XT, v);
    x_to_var(XT, &g);
}

/* ---- conversiones de d0 ---- */
static void sext_byte(void) { op_r(0, 1, 0x0FBE, 0, 0); wrote(0); }   /* movsx rax, al */

static void int_to_fixed(void)                         /* d0 << 16 */
{
    op_r(0, 0, 0xC1, 4, 0); cb(16);                    /* shl eax, 16 */
    sxtw(0);
    wrote(0);
}

static void load_str_lit(const char *str, int len) { addr_data(0, add_string(str, len)); }

static void bool_to_str(void)                          /* d0 (Bool) al texto "true" o "false" */
{
    cmp_x0_zero();
    addr_data(XT, add_string("true", 4));
    addr_data(XT2, add_string("false", 5));
    mov_reg(0, XT);
    op_r(0, 1, 0x0F44, 0, XT2);                        /* cmove rax, r10: con 0, "false" */
    wrote(0);
}

/* ---- structs: cada campo, 8 bytes; la cabecera (_Dash_RefHeader) delante, con el tipo en -8 ---- */
static int field_off(int f) { return 8 * f; }
static int struct_bytes(int nfields) { return 8 * (nfields ? nfields : 1); }
static void load_a0_off(int off) { mem64(1, 0, XA0, off); }

static void fail_if_nil(int file, int line)
{
    int ok = new_label();
    cbz_label(0, ok, 1);
    addr_data(ARG0, add_string("campo de nil", 12));    /* rdi */
    mov_imm(ARG1, (nlong)((uint32_t)file << 16 | (line & 0xFFFF)));   /* rsi */
    jsr_sym("_dl_fail_at");
    def_label(ok);
}

/* ¿Se hizo algún temporal desde la marca de off(sp)? Si no, salta a skip. Usa a0 y d1 */
/* ¿Se hizo algún temporal desde la marca? Aquí no se mira en línea: el contador está en el montón de cada hilo
   (_dash_h es __thread, docs/TAREAS_DISEÑO.md) y dl_tmp_release lo mira él; en un PC la llamada cuesta poco */
static void tmp_newer(int off, int skip)
{
    (void)off;
    (void)skip;
}

static void pea_window(int wi) { addr_data(XT, win_off[wi]); push_x(XT); }

/* d0 = (lo de lo alto de la pila) op d0 */
static int bin_pop(int op)
{
    int o = pop_op(op);
    if (op != P_PLUS && op != P_AMP && op != P_BAR && op != P_MINUS && op != P_STAR) return 0;
    pop_x(XT);
    wop(o, 0, XT, 0);
    return 1;
}

static void call_d0(int nargs)                         /* call r11 */
{
    mov_reg(XT, 0);
    load_args(nargs);
    op_r(0, 0, 0xFF, 2, XT);
    w64_after_call();
    x0_dirty = 1;
}

static void call_method(int slot, int nargs)
{
    mov_reg(XT, 0);
    mem64(1, XT, XT, -8);                              /* su tipo */
    mem64(1, XT, XT, 16);                              /* su tabla de métodos */
    mem64(1, XT, XT, 8 * slot);
    load_args(nargs);
    op_r(0, 0, 0xFF, 2, XT);                           /* call r11 */
    w64_after_call();
    x0_dirty = 1;
}

static void c_int_result(void) { sxtw(0); wrote(0); }   /* un int de C, extendido (eax: lo de arriba, sin definir) */

static void c_bool(void)                               /* un BOOL de C a 0 o 1 */
{
    op_r(0, 0, 0x85, 0, 0);                            /* test eax, eax */
    op_r8(0, 0, 0x0F95, 0, 0);                         /* setne al */
    op_r8(0, 0, 0x0FB6, 0, 0);                         /* movzx eax, al */
    wrote(0);
}

/* ---- listas (DashArrayLong: data en 0, length en 8) y diccionarios ---- */
#define ELEM 8
#define ARR_DATA 0
#define ARR_LEN 8
#define DICT_CAP 20                                    /* DashDict: keys 0, vals 8, count 16, cap 20, ikeys 40 */

static void arr_get(void)                              /* d0 = la lista de a0 [d0]; nil o fuera: 0 */
{
    int zero = new_label(), done = new_label();
    cbz_label(XA0, zero, 0);
    ldrsw(XT, XA0, ARR_LEN);
    cmp_regs(0, XT);
    branch(CC_CC, zero);
    mem64(1, XA0, XA0, 0);
    op_mx(0, 1, 0x8B, 0, XA0, 0, 3, 0, 0);             /* mov rax, [rsi + rax * 8] */
    wrote(0);
    branch(CC_T, done);
    def_label(zero);
    mov_imm(0, 0);
    def_label(done);
}

static void arr_put(void)                              /* la lista de a0 [d1] = d0 */
{
    int done = new_label();
    cbz_label(XA0, done, 0);
    ldrsw(XT, XA0, ARR_LEN);
    cmp_regs(1, XT);
    branch(CC_CC, done);
    mem64(1, XA0, XA0, 0);
    op_mx(0, 1, 0x89, 0, XA0, 1, 3, 0, 0);             /* mov [rsi + rcx * 8], rax */
    def_label(done);
}

/* ---- un objeto nuevo mientras se llenan sus campos: en r15, que se guarda ---- */
static void obj_begin(void) { push_x(XA2); mov_reg(XA2, 0); }
static void obj_end(void) { mov_reg(0, XA2); pop_x(XA2); }
static void obj_field_data(int off, uint32_t data) { addr_data(XT, data); mem64(0, XT, XA2, off); }
static void obj_field_clear(int off) { mem64_zero(XA2, off); }
static void obj_field_from_sp(int off, int spoff) { mem64(1, XT, XSP, spoff); mem64(0, XT, XA2, off); }
static void push_obj_field_addr(int off) { lea(XT, XA2, off); push_x(XT); }
static void push_obj_field(int off) { mem64(1, XT, XA2, off); push_x(XT); }

static void move_ea_d1(Var *v) { var_to(1, v); }

/* la casilla d0 del diccionario de a0: si no es una casilla (>= cap), a slow; a1 = keys */
static void dict_slot(int slow)
{
    ldrsw(XT, XA0, DICT_CAP);
    cmp_regs(0, XT);
    branch(CC_CC, slow);
    mem64(1, XA1, XA0, 0);
}

static void dict_slot_key(int slow)
{
    op_mx(0, 1, 0x8B, XT, XA1, 0, 3, 0, 0);            /* mov r11, [rdi + rax * 8] */
    cmp_regs(1, XT);
    branch(CC_NE, slow);
}

static void dict_slot_val(void)
{
    mem64(1, XA0, XA0, 8);                             /* vals */
    op_mx(0, 1, 0x8B, 0, XA0, 0, 3, 0, 0);             /* mov rax, [rsi + rax * 8] */
    wrote(0);
}

/* ---- comparaciones (de 64 bits: los Int están extendidos) ---- */
static void tst_ea(Var *v) { var_to(XT, v); op_r(0, 1, 0x85, XT, XT); x0_dirty = 0; }
static void cmp_imm_ea(nlong k, Var *v) { var_to(XT, v); mov_imm(XT2, (nlong)(int32_t)k); cmp_regs(XT, XT2); }
static void cmp_d0_d1(void) { cmp_regs(0, 1); }
static void set_ne(void) { mov_imm(0, 1); cmp_x0_zero(); }
static void test_bit0(int reg) { tst_bit(XREG(reg), 0); }
static void and_ea(Var *v) { var_to(XT, v); wop('&', 0, 0, XT); }
static void or_ea(Var *v) { var_to(XT, v); wop('|', 0, 0, XT); }
static void and_imm(uint32_t k) { mov_imm(XT, (nlong)(int32_t)k); wop('&', 0, 0, XT); }

static void cmp_reg_ea(int reg, Var *v)
{
    if (v) { var_to(XT, v); cmp_regs(XREG(reg), XT); }
    else cmp_regs(XREG(reg), 0);
}

static void cmp_byte_next(int c)                       /* el byte de a0 con c, y a0 al siguiente */
{
    op_m(0, 0, 0x0FB6, XT, XA0, 0);                    /* movzx r11d, byte [rsi] */
    lea(XA0, XA0, 1);
    op_r(0, 0, 0x81, 7, XT); c32((uint32_t)(c & 0xFF));   /* cmp r11d, c */
    x0_dirty = 0;
}

static void tst_byte_a0(void)
{
    op_m(0, 0, 0x0FB6, XT, XA0, 0);                    /* movzx r11d, byte [rsi] */
    op_r(0, 0, 0x85, XT, XT);
    x0_dirty = 0;
}

static void dbl_cmp_order(int gt)
{
    int no = new_label(), done = new_label();
    op_r(0, 1, 0x83, 7, 0); cb(2);                     /* cmp rax, 2 */
    x0_dirty = 0;
    branch(CC_EQ, no);
    cmp_x0_zero();
    branch(CC_T, done);
    def_label(no);
    if (gt) mov_imm(0, -1);
    cmp_x0_zero();
    def_label(done);
    x0_dirty = 0;
}

static void load_label(int label) { addr_label(0, label); }
static void load_sym(const char *sym) { addr_sym(0, sym); }

static void neg_d0(void) { op_r(0, 0, 0xF7, 3, 0); sxtw(0); x0_dirty = 0; }       /* neg eax */
static void not_d0(void) { op_r(0, 0, 0xF7, 2, 0); sxtw(0); wrote(0); }          /* not eax */
static void float_neg(void) { cb(0x35); c32(0x80000000U); sxtw(0); wrote(0); }   /* xor eax, 0x80000000 */

static void abs_d0(void)
{
    mov32(XS, 0);
    op_r(0, 0, 0xF7, 3, 0);                            /* neg eax */
    op_r(0, 0, 0x0F48, 0, XS);                         /* cmovs eax, r9d (si -x es negativo, x) */
    sxtw(0);
    wrote(0);
}

static void set_cc(int cc)                             /* d0 = 1 si se cumple cc */
{
    if (cc == CC_T || cc == CC_F) { mov_imm(0, cc == CC_T); return; }
    op_r8(0, 0, 0x0F90 | (uint32_t)x86_cc[cc], 0, 0);  /* setcc al */
    op_r8(0, 0, 0x0FB6, 0, 0);                         /* movzx eax, al */
    wrote(0);
}

/* ---- v op= algo: op = 0 add, 1 sub, 2 and, 3 or ---- */
static const int op4[4] = {'a', 's', '&', '|'};

static void op_to_reg(int op, int reg, Var *s, int x)
{
    int r = XREG(reg);
    if (s) { var_to(XT, s); wop(op4[op], r, r, XT); }
    else wop(op4[op], r, r, XREG(x));
}

static void op_reg_to(int op, int x, Var *v)
{
    var_to(XT, v);
    wop(op4[op], XT, XT, XREG(x));
    x_to_var(XT, v);
}

static void op_imm_into(int op, nlong k, Var *v)
{
    int o = pop_op(op);
    var_to(XT, v);
    mov_imm(XT2, k);
    wop(o, XT, XT, XT2);
    x_to_var(XT, v);
}

static void reg_div_pow2(Var *v, int sh)               /* v (en un registro) /= 2^sh, hacia cero */
{
    int r = XREG(v->reg);
    mov_imm(XT, 1LL << sh);
    wop('/', r, r, XT);
}

static void a0_deref(void) { mem64(1, XA0, XA0, 0); }

static void ptr_add(nlong k, Var *v)                    /* un puntero += k (en 64 bits) */
{
    if (v->kind == V_REG) { add_imm(XREG(v->reg), XREG(v->reg), k); return; }
    var_to(XT, v);
    add_imm(XT, XT, k);
    x_to_var(XT, v);
}
static void load_a0_raw(int off)                       /* (el largo de una lista es un LONG; lo demás, punteros) */
{
    if (off == ARR_LEN) ldrsw(0, XA0, off);
    else mem64(1, 0, XA0, off);
}
static void load_elem(void) { op_mx(0, 1, 0x8B, 0, XA0, 0, 3, 0, 0); wrote(0); }      /* mov rax, [rsi + rax * 8] */
static void load_char(void) { op_mx(0, 1, 0x0FBE, 0, XA0, 0, 0, 0, 0); wrote(0); }   /* movsx rax, byte [rsi + rax] */
static void cmp_reg_a0(int reg, int off) { ldrsw(XT, XA0, off); cmp_regs(XREG(reg), XT); }

static void dict_test_ikeys(void)
{
    op_m(0, 0, 0x0FBF, XT, XA0, 40);                   /* movsx r11d, word [rsi + 40] */
    op_r(0, 0, 0x85, XT, XT);
    x0_dirty = 0;
}

static void sub_imm(nlong k) { mov_imm(XT, k); wop('s', 0, 0, XT); }
static void sub_ea(Var *v) { var_to(XT, v); wop('s', 0, 0, XT); }
static void add_to_reg(int reg, Var *v) { int r = XREG(reg); var_to(XT, v); wop('a', r, r, XT); }

static __attribute__((unused)) void dbra(int reg, int label) { (void)reg; (void)label; a64_todo("dbra"); }

/* fin de una vuelta con contador (vc, de vueltas - 1): si quedan, a top */
static void loop_count(Var *vc, int top, int big)
{
    (void)big;
    if (vc->kind == V_REG) {
        int r = XREG(vc->reg);
        op_r(0, 0, 0x83, 5, r); cb(1);                 /* sub r32, 1 */
        sxtw(r);
    } else {
        var_to(XT, vc);
        op_r(0, 0, 0x83, 5, XT); cb(1);
        sxtw(XT);
        x_to_var(XT, vc);
    }
    x0_dirty = 0;
    branch(CC_GE, top);
}

static void cmp_d0_k(nlong k, int small)
{
    (void)small;
    if (k >= -0x80000000LL && k <= 0x7FFFFFFFLL) { op_r(0, 1, 0x81, 7, 0); c32((uint32_t)k); x0_dirty = 0; }   /* cmp rax, k */
    else { mov_imm(XT, k); cmp_regs(0, XT); }
}
static void test_bit_d0(int bit) { tst_bit(0, bit); }

/* Ctrl-C en los bucles: en el escritorio, aún no */
static void brk_check(void) { }
static void debug_nop(void) { cb(0x90); }
static void skip_stack(int bytes) { lea(XSP, XSP, bytes); }

/* ---- funciones: marco con rbp; los parámetros llegan en rdi, rsi... (Windows: rcx, rdx...) y se guardan en el
   marco. En Windows, la pila crece tocando una página de guarda: un marco grande se tantea antes (___chkstk_ms), y
   rsi y rdi se guardan ---- */
static uint32_t fn_frame_at, fn_probe_at;
static int fn_param_base(int nregs) { (void)nregs; return 0; }

static int param_off(int i)
{
    if (i + 1 > fn_nparams) fn_nparams = i + 1;
    if (i < NARG_REGS) mem64(0, arg_reg[i], XBP, -8 * (i + 1));   /* el parámetro, a su hueco */
    else {
        /* (los de la pila, encima de la vuelta; en Windows, también de los 32 bytes del llamado) */
        mem64(1, XT, XBP, x64_win ? 16 + 32 + 8 * (i - 4) : 16 + 8 * (i - 6));
        mem64(0, XT, XBP, -8 * (i + 1));
    }
    return -8 * (i + 1);
}

/* lo que devuelve un struct por valor de C (E3): rdx (la segunda palabra) y rax, a la pila (rax arriba) */
static void ffi_ret_pair(void) { push_x(XDX); push_x(0); }
/* un parámetro Int de un callback de C (E3): sus 32 bits de abajo, con el signo */
static void param_sext(int i) { ldrsw(XT, XBP, -8 * (i + 1)); mem64(0, XT, XBP, -8 * (i + 1)); }

static int fn_saved;   /* cuántos registros guardó el prólogo (con el hueco de alinear) */

static void fn_prologue(int frameless, int used)
{
    int r, n = 0;
    (void)frameless;
    fn_nparams = 0;
    cb(0x55);                                          /* push rbp */
    op_r(0, 1, 0x89, XSP, XBP);                        /* mov rbp, rsp */
    if (x64_win) {
        cb(0xB8);                                      /* mov eax, marco (se pone al final) */
        fn_probe_at = (uint32_t)obj->code.n;
        c32(0);
        cb(0x0F); cb(0x1F); cb(0x44); cb(0); cb(0);    /* nop de 5 bytes: con un marco grande, call ___chkstk_ms */
    }
    op_r(0, 1, 0x81, 5, XSP);                          /* sub rsp, marco (se pone al final) */
    fn_frame_at = (uint32_t)obj->code.n;
    c32(0);
    for (r = 0; r < 16; r++)
        if (used & 1 << r) {
            int x = XREG(r);
            rex(0, 0, 0, 0, x, 0);
            cb(0x50 | (x & 7));                        /* push */
            n++;
        }
    if (x64_win) { cb(0x56); cb(0x57); n += 2; }       /* push rsi; push rdi */
    if (n & 1) lea(XSP, XSP, -8);                      /* (rsp, alineado a 16) */
    fn_saved = n;
}

static void load_param(int reg, int i, int frameless) { (void)frameless; mem64(1, XREG(reg), XBP, -8 * (i + 1)); }

static void fn_epilogue(int frameless, int used, int nframe)
{
    int r, regs[16], n = 0, i, frame;
    (void)frameless;
    for (r = 0; r < 16; r++)
        if (used & 1 << r) regs[n++] = XREG(r);
    if ((n + (x64_win ? 2 : 0)) & 1) lea(XSP, XSP, 8);
    if (x64_win) { cb(0x5F); cb(0x5E); }               /* pop rdi; pop rsi */
    for (i = n - 1; i >= 0; i--) {
        rex(0, 0, 0, 0, regs[i], 0);
        cb(0x58 | (regs[i] & 7));                      /* pop */
    }
    cb(0xC9);                                          /* leave */
    cb(0xC3);                                          /* ret */
    x0_dirty = 0;
    frame = (8 * (fn_nparams + nframe) + 15) & ~15;
    put32(fn_frame_at, (uint32_t)frame);
    if (x64_win) {
        put32(fn_probe_at, (uint32_t)frame);
        if (frame >= 3072) {                           /* (lo que queda de la página, para lo que se apila después) */
            obj->code.p[fn_probe_at + 4] = 0xE8;       /* call ___chkstk_ms */
            add_reloc_t(fn_probe_at + 5, -1, "___chkstk_ms", R_PLT32, -4);
            put32(fn_probe_at + 5, 0);
        }
    }
}

static void clear_global(nlong off)
{
    op_rip(0, 1, 0xC7, 0, NULL, off, 4);               /* mov qword [rip + off], 0 */
    c32(0);
}

/* ---- las tablas que el recorrido pone "en el código" (descriptores...): en los datos (ver in_table) ---- */
static void code_align(void)
{
    x0_dirty = 0;                                      /* (antes, el final de una función: no se llega de largo) */
    in_table = 1;
    data_start();
    while (obj->data.n & 7) buf_byte(&obj->data, 0);
}
static void code_long(uint32_t v) { l(v); }

static void code_ptr(int label)
{
    code_align();
    if (label >= 0) fixup(label, 4);
    l(0); l(0);
}

static void code_data_ptr(uint32_t off)
{
    code_align();
    add_reloc_d((uint32_t)obj->data.n, HK_DATA, R_ABS64, off);
    l(0); l(0);
}

/* el destructor de un struct: el runtime lo llama con el objeto en rdi */
static void destroy_begin(void)
{
    cb(0x55);                                          /* push rbp */
    op_r(0, 1, 0x89, XSP, XBP);                        /* mov rbp, rsp */
    cb(0x41); cb(0x57);                                /* push r15 */
    lea(XSP, XSP, -8);
    mov_reg(XA2, ARG0);                                /* mov r15, rdi */
}

static void destroy_field(int off, const char *sym) { mem64(1, ARG0, XA2, off); jsr_sym(sym); }

static void destroy_end(void)
{
    lea(XSP, XSP, 8);
    cb(0x41); cb(0x5F);                                /* pop r15 */
    cb(0x5D);                                          /* pop rbp */
    cb(0xC3);                                          /* ret */
    x0_dirty = 0;
}

/* ---- el arranque: _dash_start(main, ficheros, pila) del runtime ---- */
static int start_args;
static void start_arg_long(uint32_t v) { mov_imm(XT, (nlong)v); lea(XSP, XSP, -SLOT); mem64(0, XT, XSP, 0); start_args++; }
static void start_arg_label(int label) { addr_label(XT, label); lea(XSP, XSP, -SLOT); mem64(0, XT, XSP, 0); start_args++; }

static void jmp_sym(const char *sym)
{
    load_args(start_args);
    cb(0xE9);                                          /* jmp sym */
    add_reloc_t((uint32_t)obj->code.n, -1, c_name(sym), R_PLT32, -4);
    c32(0);
    w64_pending = -1;                                  /* (no vuelve) */
    x0_dirty = 0;
}

/* la cabecera de los literales de los campos (dash_lit), al arrancar */
static void lit_init_begin(void) { cb(0x55); op_r(0, 1, 0x89, XSP, XBP); }   /* push rbp; mov rbp, rsp */
static void lit_init_one(uint32_t off) { addr_data(ARG0, off); jsr_sym("_dl_str_lit"); }
static void lit_init_end(void) { cb(0x5D); cb(0xC3); x0_dirty = 0; }           /* pop rbp; ret */

/* la dirección de un array de n cosas que el recorrido dejó en la pila desde off(sp), cada una en 16 bytes: se
   juntan ahí mismo como las espera el C (lng: LONG de 4 bytes; si no, de 8) y se mete su dirección */
static void push_array(int off, int n, int lng)
{
    int i;
    for (i = lng ? 0 : 1; i < n; i++) {
        mem64(1, XT, XSP, off + SLOT * i);
        if (lng) op_m(0, 0, 0x89, XT, XSP, off + 4 * i);   /* mov [rsp + off + 4i], r11d */
        else mem64(0, XT, XSP, off + 8 * i);
    }
    lea(XT, XSP, off);
    push_x(XT);
}

/* ---- @amiga struct: campos de 1, 2 y 4 bytes en rsi + off, big-endian (se les da la vuelta) ---- */
static void zext_d0(void) { mov32(0, 0); wrote(0); }   /* mov eax, eax: con ceros arriba */

static void amiga_check32(void)                        /* una dirección de 4 GB o más no cabe en un campo de 32 bits */
{
    uint32_t ok;
    mov_reg(XS, 0);
    op_r(0, 1, 0xC1, 5, XS); cb(32);                   /* shr r9, 32 */
    ok = j8(4);                                        /* je */
    jsr_sym("_dl_a32_fail");
    j8_here(ok);
}

static void amiga_load(int off, int size, int sgn)
{
    if (size == 4) {
        op_m(0, 0, 0x8B, 0, XA0, off);                 /* mov eax, [rsi + off] */
        cb(0x0F); cb(0xC8);                            /* bswap eax */
        if (sgn) sxtw(0);
    } else if (size == 2) {
        op_m(0, 0, 0x0FB7, 0, XA0, off);               /* movzx eax, word [rsi + off] */
        cb(0x66); cb(0xC1); cb(0xC0); cb(8);           /* rol ax, 8 */
        if (sgn) op_r(0, 1, 0x0FBF, 0, 0);             /* movsx rax, ax */
    } else {
        op_m(0, sgn, sgn ? 0x0FBE : 0x0FB6, 0, XA0, off);   /* movsx rax / movzx eax, byte [rsi + off] */
    }
    wrote(0);
}

static void amiga_store(int off, int size)
{
    if (size == 4) {
        mov32(XT2, 0);
        cb(0x41); cb(0x0F); cb(0xC8 | (XT2 & 7));      /* bswap r10d */
        op_m(0, 0, 0x89, XT2, XA0, off);
    } else if (size == 2) {
        mov32(XT2, 0);
        cb(0x66); cb(0x41); cb(0xC1); cb(0xC0 | (XT2 & 7)); cb(8);   /* rol r10w, 8 */
        op_m(0x66, 0, 0x89, XT2, XA0, off);            /* mov [rsi + off], r10w */
    } else {
        op_m(0, 0, 0x88, 0, XA0, off);                 /* mov [rsi + off], al */
    }
}

static void amiga_addr(int off) { lea(0, XA0, off); wrote(0); }

/* un literal a un registro: por rax (como value) */
static void load_lit_reg(int reg, const char *str, int len)
{
    Var t;
    load_str_lit(str, len);
    t.kind = V_REG;
    t.reg = reg;
    store_d0(&t);
}
