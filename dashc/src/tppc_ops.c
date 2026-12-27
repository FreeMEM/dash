/* Generador de PowerPC de dashc (docs/PPC_LOOP.md): operandos y operaciones con valores de Dash. Lo incluye gen68k.c
   (con -DDASH_PPC) donde va t68k_ops.c, con las mismas funciones. Ver tppc_base.c. */

static int ha(nlong v) { return (int)(((uint32_t)v + 0x8000) >> 16); }
static int fits16(nlong v) { return v >= -32768 && v <= 32767; }
static void wrote(int r) { if (r == XD0) x0_dirty = 1; }

static void mov_reg(int d, int s)
{
    if (d == s) return;
    xform(X_OR, s, d, s, 0);                           /* mr d,s */
    wrote(d);
}

static void mov_imm(int d, nlong v)
{
    int32_t k = (int32_t)v;
    if (fits16(k)) dform(O_ADDI, d, 0, k);             /* li */
    else {
        dform(O_ADDIS, d, 0, (uint32_t)k >> 16);       /* lis */
        if (k & 0xFFFF) dform(O_ORI, d, d, k & 0xFFFF);
    }
    wrote(d);
}

static void add_imm(int d, int n, nlong k)              /* d = n + k (n no puede ser r0) */
{
    int32_t v = (int32_t)k;
    if (!v) { mov_reg(d, n); return; }
    if (fits16(v)) dform(O_ADDI, d, n, v);
    else {
        dform(O_ADDIS, d, n, ha(v));
        if (v & 0xFFFF) dform(O_ADDI, d, d, v);
    }
    wrote(d);
}

static void mem(int op, int t, int n, nlong off)        /* op t, off(n) */
{
    if (fits16(off)) dform(op, t, n, off);
    else {
        dform(O_ADDIS, XT2, n, ha(off));
        dform(op, t, XT2, off);
    }
    if (op == O_LWZ || op == O_LBZ || op == O_LHZ || op == O_LHA) wrote(t);
}

static void push_x(int t)
{
    sp_grow(SLOT);
    sp_ins(O_STW, t, 0);
    if (t == XD0) d0_slot_at = (uint32_t)obj->code.n;
}
static void pop_x(int t)
{
    if (t != XD0 || d0_slot_at != (uint32_t)obj->code.n) sp_ins(O_LWZ, t, 0);
    sp_depth -= SLOT;
    wrote(t);
}

/* un divisor de r: 0, "división por cero"; -1, aparte (el PowerPC no dice cuánto es -2^31 / -1). Con op, d = n / m */
static void divide(int op, int d, int n, int m)
{
    int ok = new_label(), neg = new_label(), done = new_label();
    dform(O_ADDI, 0, m, 1);
    dform(O_CMPLWI, 0, 0, 1);                          /* cmplwi r0,1: m es 0 o -1 */
    x0_dirty = 0;
    branch(CC_HI, ok);
    dform(O_CMPWI, 0, m, 0);
    branch(CC_NE, neg);
    call_sym("_dl_div_zero", 0);                       /* (no vuelve) */
    x0_dirty = 0;
    def_label(neg);
    if (op == '/') xform(X_NEG, d, n, 0, 0);
    else dform(O_ADDI, d, 0, 0);
    branch(CC_T, done);
    def_label(ok);
    if (op == '/') xform(X_DIVW, d, n, m, 0);
    else {
        xform(X_DIVW, 0, n, m, 0);
        xform(X_MULLW, 0, 0, m, 0);
        xform(X_SUBF, d, 0, n, 0);                     /* n - r0 */
    }
    def_label(done);
}

/* operaciones de Int: 'a' suma, 's' resta, & | ^ * / %, '<' y '>' desplazar. La suma, la resta y el y dejan las
   banderas, como en el 68000 (el recorrido a veces las usa) */
static void wop(int op, int d, int n, int m)
{
    switch (op) {
    case 'a': xform(X_ADD, d, n, m, 1); x0_dirty = 0; return;
    case 's': xform(X_SUBF, d, m, n, 1); x0_dirty = 0; return;
    case '&': xform(X_AND, n, d, m, 1); x0_dirty = 0; return;
    case '|': xform(X_OR, n, d, m, 0); break;
    case '^': xform(X_XOR, n, d, m, 0); break;
    case '*': xform(X_MULLW, d, n, m, 0); break;
    case '<': xform(X_SLW, n, d, m, 0); break;
    case '>': xform(X_SRAW, n, d, m, 0); break;
    case '/': case '%': divide(op, d, n, m); break;
    }
    x0_dirty = 1;
}

static int pow2_exp(uint32_t k)                        /* el n de k = 2^n, o -1 */
{
    int n = 0;
    if (!k || k & (k - 1)) return -1;
    while (!(k & 1)) { k >>= 1; n++; }
    return n;
}

/* d = n op k, con k una constante; las banderas, como wop */
static void wop_imm(int op, int d, int n, nlong kk)
{
    int32_t k = (int32_t)kk;
    int s, neg;
    switch (op) {
    case 'a': case 's':
        if (op == 's') k = (int32_t)(0u - (uint32_t)k);
        if (!fits16(k)) { mov_imm(0, k); wop('a', d, n, 0); return; }
        dform(O_ADDIC_, d, n, k);
        x0_dirty = 0;
        return;
    case '&':
        if (!((uint32_t)k >> 16)) dform(O_ANDI_, n, d, k);
        else if (!(k & 0xFFFF)) dform(O_ANDIS_, n, d, (uint32_t)k >> 16);
        else { mov_imm(0, k); wop('&', d, n, 0); return; }
        x0_dirty = 0;
        return;
    case '<': case '>':
        if (k < 0 || k > 31) break;
        if (op == '<') slwi(d, n, k);
        else xform(X_SRAWI, n, d, k, 0);
        x0_dirty = 1;
        return;
    case '*':
        if ((s = pow2_exp((uint32_t)k)) >= 0) slwi(d, n, s);
        else if (fits16(k)) dform(O_MULLI, d, n, k);
        else break;
        x0_dirty = 1;
        return;
    case '/': case '%':
        neg = k < 0;
        if (k == 0) break;
        if (k == 1 || k == -1) {
            if (op == '%') dform(O_ADDI, d, 0, 0);
            else if (neg) xform(X_NEG, d, n, 0, 0);
            else mov_reg(d, n);
        } else if ((s = pow2_exp(neg ? 0u - (uint32_t)k : (uint32_t)k)) >= 0) {
            xform(X_SRAWI, n, 0, s, 0);
            xform(X_ADDZE, 0, 0, 0, 0);                /* n / 2^s, hacia cero */
            if (op == '%') { slwi(0, 0, s); xform(X_SUBF, d, 0, n, 0); }
            else if (neg) xform(X_NEG, d, 0, 0, 0);
            else mov_reg(d, 0);
        } else {
            int t = n == XT || d == XT ? XT2 : XT;
            mov_imm(t, k);
            if (op == '/') xform(X_DIVW, d, n, t, 0);
            else {
                xform(X_DIVW, 0, n, t, 0);
                xform(X_MULLW, 0, 0, t, 0);
                xform(X_SUBF, d, 0, n, 0);
            }
        }
        x0_dirty = 1;
        return;
    case '|': case '^': break;
    }
    s = n == XT || d == XT ? XT2 : XT;
    mov_imm(s, k);
    wop(op, d, n, s);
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

/* ---- direcciones de los datos, de símbolos de fuera y de etiquetas del código (lis y addi) ---- */
static void addr_rel(int d, int hunk, const char *sym, nlong off)
{
    add_reloc_t((uint32_t)obj->code.n + 2, hunk, sym, R_ADDR16_HA, off, 0);
    dform(O_ADDIS, d, 0, 0);
    add_reloc_t((uint32_t)obj->code.n + 2, hunk, sym, R_ADDR16_LO, off, 0);
    dform(O_ADDI, d, d, 0);
    wrote(d);
}
static void addr_data(int d, nlong off) { addr_rel(d, HK_DATA, NULL, off); }
static void addr_sym(int d, const char *sym) { addr_rel(d, -1, c_name(sym), 0); }

static void addr_label(int d, int label)
{
    fixup(label, 3);
    dform(O_ADDIS, d, 0, 0);
    dform(O_ADDI, d, d, 0);
    wrote(d);
}

/* op t, algo de los datos o un símbolo; b: el registro de paso para su dirección */
static void mem_rel(int op, int t, int b, int hunk, const char *sym, nlong off)
{
    add_reloc_t((uint32_t)obj->code.n + 2, hunk, sym, R_ADDR16_HA, off, 0);
    dform(O_ADDIS, b, 0, 0);
    add_reloc_t((uint32_t)obj->code.n + 2, hunk, sym, R_ADDR16_LO, off, 0);
    dform(op, t, b, 0);
    if (op == O_LWZ) wrote(t);
}

/* ---- variables: registro, marco (desde r31), global (en los datos) o constante ---- */
static void var_to(int d, Var *v)
{
    switch (v->kind) {
    case V_REG: mov_reg(d, XREG(v->reg)); break;
    case V_LOCAL: mem(O_LWZ, d, 31, v->off); break;
    case V_FIELD: mem(O_LWZ, d, v->reg, v->off); break;
    case V_GLOBAL: mem_rel(O_LWZ, d, d ? d : XT2, HK_DATA, NULL, v->off); break;
    case V_CONST: mov_imm(d, v->val); break;
    default: fatal("una variable en la pila (fallo de dashc para PowerPC)");
    }
}

static int var_reg(Var *v, int t)                      /* el registro en que está v, o t con ella cargada */
{
    if (v->kind == V_REG) return XREG(v->reg);
    var_to(t, v);
    return t;
}

static void x_to_var(int s, Var *v)
{
    switch (v->kind) {
    case V_REG: mov_reg(XREG(v->reg), s); break;
    case V_LOCAL: mem(O_STW, s, 31, v->off); break;
    case V_GLOBAL: mem_rel(O_STW, s, XT2, HK_DATA, NULL, v->off); break;
    default: fatal("guardar en una constante o en la pila (fallo de dashc para PowerPC)");
    }
}

/* ---- lo que pide el recorrido (las mismas que t68k_ops.c) ---- */
static int flags_for(Var *v, int cc) { (void)v; (void)cc; return 0; }
static void forget_d0(void) { x0_dirty = 1; }
static void tst_d0(void) { cmp_x0_zero(); }
static void test_d0(void) { cmp_x0_zero(); }
static void load_imm(int reg, nlong v) { mov_imm(XREG(reg), v); }
static void load_var(int reg, Var *v) { var_to(XREG(reg), v); }
static int take_move_to_d0(void) { return -1; }
static void store_d0(Var *v) { x_to_var(XD0, v); }
static void store_d0_stmt(Var *v) { x_to_var(XD0, v); }

static void add_imm_ea(nlong k, Var *v)                 /* v += k */
{
    int r;
    if (!k) return;
    r = var_reg(v, XT);
    wop_imm('a', r, r, k);
    if (v->kind != V_REG) x_to_var(r, v);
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

/* Un literal como texto de Dash fijo, como en el 68000 (t68k_ops.c, dash_lit): el hash, la cabecera (_DashStrHdr: size,
   len, self) y el texto. self es su dirección más _DASH_STR_KEY, con una reubicación: nada que hacer al arrancar */
#define DASH_STR_KEY 0xDA5C7E57u
#define DASH_STR_LITSIZE (0x58000000u | 0x80000000u | 0x02000000u)   /* TAG | KEEP | HASHED */
#define DASH_LIT_BUCKETS 4096
static struct { uint32_t off, hash; int len, next; } *dash_lits;
static int n_dash_lits, cap_dash_lits;
static int lit_init_label = -1;
static int dash_lit_head[DASH_LIT_BUCKETS];
static int dash_lit_inited;

static uint32_t dash_lit(const char *s, int len)
{
    uint32_t h = 5381, at;
    int i, b;
    if (!dash_lit_inited) {
        for (i = 0; i < DASH_LIT_BUCKETS; i++) dash_lit_head[i] = -1;
        dash_lit_inited = 1;
    }
    for (i = 0; i < len; i++) h = (h << 5) + h + (unsigned char)s[i];
    b = (int)(h & (DASH_LIT_BUCKETS - 1));
    for (i = dash_lit_head[b]; i >= 0; i = dash_lits[i].next)
        if (dash_lits[i].hash == h && dash_lits[i].len == len && !memcmp(obj->data.p + dash_lits[i].off, s, (size_t)len))   /* (s puede ser un buffer de paso) */
            return dash_lits[i].off;
    if (n_dash_lits == cap_dash_lits) {
        cap_dash_lits = cap_dash_lits ? cap_dash_lits * 2 : 64;
        dash_lits = realloc(dash_lits, sizeof(*dash_lits) * (size_t)cap_dash_lits);
    }
    data_align();
    buf_long(&obj->data, h);
    at = (uint32_t)obj->data.n;
    buf_long(&obj->data, (uint32_t)(12 + len + 1) | DASH_STR_LITSIZE);
    buf_long(&obj->data, (uint32_t)len);
    add_reloc_t((uint32_t)obj->data.n, HK_DATA, NULL, R_ADDR32, (nlong)(int32_t)(at + DASH_STR_KEY), 1);
    buf_long(&obj->data, 0);
    dash_lits[n_dash_lits].off = add_string(s, len);
    dash_lits[n_dash_lits].hash = h;
    dash_lits[n_dash_lits].len = len;
    dash_lits[n_dash_lits].next = dash_lit_head[b];
    dash_lit_head[b] = n_dash_lits;
    return dash_lits[n_dash_lits++].off;
}

static void dash_lits_undo(uint32_t data_n)
{
    while (n_dash_lits && dash_lits[n_dash_lits - 1].off >= data_n) {
        n_dash_lits--;
        dash_lit_head[dash_lits[n_dash_lits].hash & (DASH_LIT_BUCKETS - 1)] = dash_lits[n_dash_lits].next;
    }
}

/* una variable del runtime, al arrancar: un texto (puntero) o un número */
static void set_rt_var(const char *sym, const char *str, nlong n)
{
    if (str) addr_data(XT, add_string(str, (int)strlen(str)));
    else mov_imm(XT, n);
    mem_rel(O_STW, XT, XT2, -1, c_name(sym), 0);
}

static void push_d0(void) { push_x(XD0); }
static void pop_d0(void) { pop_x(XD0); }

static void pea_string(const char *str, int len)
{
    addr_data(XT, add_string(str, len));
    push_x(XT);
}

static void pop_args(int n) { sp_depth -= SLOT * n; }

static void move_d0_d1(void) { mov_reg(XD1, XD0); }
static void move_d0_a0(void) { mov_reg(XA0, XD0); }
static void zero_d0(void) { mov_imm(XD0, 0); }

static void cmp_regs(int a, int b) { xform(X_CMPW, 0, a, b, 0); x0_dirty = 0; }
static void cmpu_regs(int a, int b) { xform(X_CMPLW, 0, a, b, 0); x0_dirty = 0; }
static void cmp_imm(int a, nlong k)                    /* a con k, con signo */
{
    if (fits16((int32_t)k)) { dform(O_CMPWI, 0, a, k); x0_dirty = 0; }
    else { mov_imm(0, k); cmp_regs(a, 0); }
}

static void cmp_d1_ea(Var *v) { cmp_regs(XD1, var_reg(v, XT)); }
static void pop_a0(void) { pop_x(XA0); }
static void pop_d1(void) { pop_x(XD1); }
static void load_byte_a0_d1(void) { xform(X_LBZX, XD0, XA0, XD1, 0); wrote(XD0); }

static void call_a0(const char *sym) { mov_reg(3, XA0); jsr_sym(sym); }
static void call_a0_d1(const char *sym) { mov_reg(3, XA0); jsr_sym(sym); }   /* (r4 ya es d1) */

/* ---- textos de Dash: la cabecera (_DashStrHdr: size, len, self) delante del texto, 12 bytes ---- */
static void nil_a0(int label) { cmp_imm(XA0, 0); branch(CC_EQ, label); }

static void tst_bit(int reg, int bit)                  /* Z si el bit está a 0 */
{
    dform(bit < 16 ? O_ANDI_ : O_ANDIS_, reg, 0, 1L << (bit & 15));
    x0_dirty = 0;
}

/* ¿el texto de a0 es de Dash? Si lo es, a1 = su cabecera; si no, a slow; nil, a nil_label */
static void str_ours(int slow, int nil_label)
{
    nil_a0(nil_label);
    tst_bit(XA0, 0);
    branch(CC_NE, slow);
    rlwinm(XT, XA0, 0, 20, 29, 1);                     /* (al principio de una página: la de antes puede no estar) */
    branch(CC_EQ, slow);
    add_imm(XA1, XA0, -12);
    mem(O_LWZ, XT, XA1, 8);                            /* self */
    add_imm(XT2, XA1, (nlong)(int32_t)DASH_STR_KEY);
    cmp_regs(XT, XT2);
    branch(CC_NE, slow);
}

static void cmp_d1_str_len(void) { mem(O_LWZ, XT, XA1, 4); cmpu_regs(XD1, XT); }
static void load_str_len(void) { mem(O_LWZ, XD0, XA1, 4); }
static void load_a0(Var *vs) { var_to(XA0, vs); }

/* ---- la pila ---- */
static void push_ea(Var *v) { push_x(var_reg(v, XT)); }
static void push_var(Var *v) { push_ea(v); }
static void push_word(int k) { mov_imm(XT, (short)k); push_x(XT); }
static void push_long(uint32_t k) { mov_imm(XT, (nlong)(int32_t)k); push_x(XT); }
static void sp_addr(int d, int off) { sp_ins(O_ADDI, d, off); wrote(d); }   /* la dirección de off(sp) */
static __attribute__((unused)) void push_sp(void) { sp_addr(XT, 0); push_x(XT); }
static void push_sp_off(int off) { sp_ins(O_LWZ, XT, off); push_x(XT); }
static void push_label(int label) { addr_label(XT, label); push_x(XT); }
static void push_data(uint32_t off) { addr_data(XT, off); push_x(XT); }
static void push_sp_addr(int off) { sp_addr(XT, off); push_x(XT); }
/* un struct (una variable que no es nil) en un registro: el suyo, o XA0 */
#define BASE_A0 XA0
static int struct_base(Var *v)
{
    if (v->kind == V_REG) return XREG(v->reg);
    var_to(XA0, v);
    return XA0;
}
static void clear_areg(int reg) { (void)reg; }
static void load_areg(int reg, Var *v) { (void)reg; (void)v; }
static void load_base_off(int base, int off) { mem(O_LWZ, XD0, base, off); }
static void store_base_off(int base, int off) { mem(O_STW, XD0, base, off); }
static void push_base_addr(int base, int off) { add_imm(XT, base, off); push_x(XT); }
static void push_a0(void) { push_x(XA0); }
static void pop_to_base(int base, int off) { pop_x(XT); mem(O_STW, XT, base, off); }

static void push_data_long(nlong off) { mem_rel(O_LWZ, XT, XT, HK_DATA, NULL, off); push_x(XT); }

static void reserve_args(int n) { sp_grow(SLOT * n); }
static void reserve2(void) { reserve_args(2); }
static void store_d0_arg(int i)
{
    sp_ins(O_STW, XD0, SLOT * i);
    if (!i) d0_slot_at = (uint32_t)obj->code.n;
}
static void load_arg_d0(int i) { sp_ins(O_LWZ, XD0, SLOT * i); wrote(XD0); }
static void store_arg_imm(int i, nlong k) { mov_imm(XT, k); sp_ins(O_STW, XT, SLOT * i); }

static void store_var_data(Var *v, nlong off) { mem_rel(O_STW, var_reg(v, XT), XT2, HK_DATA, NULL, off); }

/* ---- conversiones de d0 ---- */
static void sext_byte(void) { xform(X_EXTSB, XD0, XD0, 0, 0); wrote(XD0); }
static void int_to_fixed(void) { slwi(XD0, XD0, 16); wrote(XD0); }

static void load_str_lit(const char *str, int len) { addr_data(XD0, dash_lit(str, len)); }
static void load_lit_reg(int reg, const char *str, int len) { addr_data(XREG(reg), dash_lit(str, len)); }

static void bool_to_str(void)                          /* d0 (Bool) al texto "true" o "false" */
{
    int no = new_label(), done = new_label();
    tst_d0();
    branch(CC_EQ, no);
    load_str_lit("true", 4);
    branch(CC_T, done);
    def_label(no);
    load_str_lit("false", 5);
    def_label(done);
    x0_dirty = 1;
}

/* ---- structs: cada campo, 4 bytes; el tipo, a -4 del objeto ---- */
static int field_off(int f) { return 4 * f; }
/* (un struct sin campos mide uno: ver t68k_ops.c) */
static int struct_bytes(int nfields) { return 4 * (nfields ? nfields : 1); }
static void load_a0_raw(int off) { mem(O_LWZ, XD0, XA0, off); }

static void fail_if_nil(int file, int line)
{
    int ok = new_label();
    tst_d0();
    branch(CC_NE, ok);
    addr_data(3, add_string("campo de nil", 12));
    mov_imm(4, (nlong)(int32_t)((uint32_t)file << 16 | (line & 0xFFFF)));
    jsr_sym("_dl_fail_at");                            /* (no vuelve) */
    x0_dirty = 0;
    def_label(ok);
}

/* ¿Se hizo algún temporal desde la marca de off(sp)? Si no, salta a skip. No toca d0 */
static void tmp_newer(int off, int skip)
{
    mem_rel(O_LWZ, XA0, XA0, -1, "dl_tmp_serial_p", 0);
    mem(O_LWZ, XT, XA0, 0);
    sp_ins(O_LWZ, XT2, off);
    cmpu_regs(XT, XT2);
    branch(CC_LS, skip);
}

static void pea_window(int wi) { addr_data(XT, win_off[wi]); push_x(XT); }

/* d0 = (lo de lo alto de la pila) op d0 */
static int bin_pop(int op)
{
    if (op != P_PLUS && op != P_AMP && op != P_BAR && op != P_MINUS && op != P_STAR) return 0;
    pop_x(XT);
    wop(pop_op(op), XD0, XT, XD0);
    return 1;
}

static void call_ctr(int r, int nargs)                 /* a la función cuya dirección está en r */
{
    ins(0x7C0903A6 | (uint32_t)r << 21);               /* mtctr r */
    load_args(nargs);
    ins(0x4E800421);                                   /* bctrl */
    x0_dirty = 1;
}
static void call_d0(int nargs) { call_ctr(XD0, nargs); }

static void call_method(int slot, int nargs)
{
    mem(O_LWZ, XA0, XD0, -4);                          /* su tipo */
    mem(O_LWZ, XA0, XA0, 8);                           /* su tabla de métodos */
    mem(O_LWZ, XA0, XA0, 4 * slot);
    call_ctr(XA0, nargs);
}

static void c_int_result(void) { }

/* d0 = 1 si se cumple cc, 0 si no (li no toca las banderas) */
static void set_cc(int cc)
{
    if (ppc_cc[cc].bit < 0 || cc_unsigned(cc)) fatal("condición sin generar (dashc para PowerPC)");
    dform(O_ADDI, XD0, 0, 1);
    ins(0x40000008 | (ppc_cc[cc].set ? 12u : 4u) << 21 | (uint32_t)ppc_cc[cc].bit << 16);   /* bc +8 */
    dform(O_ADDI, XD0, 0, 0);
    wrote(XD0);
}

static void c_bool(void)                               /* un BOOL de C a 0 o 1 */
{
    /* (un BOOL de C son 16 bits: los de arriba, sin definir) */
    ins(28u << 26 | XD0 << 21 | XD0 << 16 | 0xFFFF);   /* andi. r3,r3,0xFFFF */
    set_cc(CC_NE);
}

/* ---- listas (DashArrayLong: data en 0, length en 4) y diccionarios ---- */
#define ELEM 4
#define ARR_DATA 0
#define ARR_LEN 4
#define DICT_CAP 12                                    /* DashDict: keys 0, vals 4, count 8, cap 12, ikeys 24 */

static void ldx(int d, int base, int i)                /* d = base[i] (r0 de paso) */
{
    slwi(0, i, 2);
    xform(X_LWZX, d, base, 0, 0);
    wrote(d);
}

static void arr_get(void)                              /* d0 = la lista de a0 [d0]; nil o fuera: 0 */
{
    int zero = new_label(), done = new_label();
    nil_a0(zero);
    mem(O_LWZ, XT, XA0, ARR_LEN);
    cmpu_regs(XD0, XT);
    branch(CC_CC, zero);
    mem(O_LWZ, XA0, XA0, 0);
    ldx(XD0, XA0, XD0);
    branch(CC_T, done);
    def_label(zero);
    mov_imm(XD0, 0);
    def_label(done);
}

static void arr_put(void)                              /* la lista de a0 [d1] = d0 */
{
    int done = new_label();
    nil_a0(done);
    mem(O_LWZ, XT, XA0, ARR_LEN);
    cmpu_regs(XD1, XT);
    branch(CC_CC, done);
    mem(O_LWZ, XA0, XA0, 0);
    slwi(0, XD1, 2);
    xform(X_STWX, XD0, XA0, 0, 0);
    def_label(done);
    x0_dirty = 1;
}

/* ---- un objeto nuevo mientras se llenan sus campos: en r30, que se guarda ---- */
static void obj_begin(void) { push_x(XA2); mov_reg(XA2, XD0); }
static void obj_end(void) { mov_reg(XD0, XA2); pop_x(XA2); }
static void obj_field_data(int off, uint32_t data) { addr_data(XT, data); mem(O_STW, XT, XA2, off); }
static void obj_field_clear(int off) { dform(O_ADDI, XT, 0, 0); mem(O_STW, XT, XA2, off); }
static void obj_field_from_sp(int off, int spoff) { sp_ins(O_LWZ, XT, spoff); mem(O_STW, XT, XA2, off); }
static void push_obj_field_addr(int off) { add_imm(XT, XA2, off); push_x(XT); }
static void push_obj_field(int off) { mem(O_LWZ, XT, XA2, off); push_x(XT); }

static void move_ea_d1(Var *v) { var_to(XD1, v); }

/* la casilla d0 del diccionario de a0: si no es una casilla (>= cap), a slow; a1 = keys */
static void dict_slot(int slow)
{
    mem(O_LWZ, XT, XA0, DICT_CAP);
    cmpu_regs(XD0, XT);
    branch(CC_CC, slow);
    mem(O_LWZ, XA1, XA0, 0);
}
static void dict_slot_key(int slow)
{
    ldx(XT, XA1, XD0);
    cmp_regs(XD1, XT);
    branch(CC_NE, slow);
}
static void dict_slot_val(void) { mem(O_LWZ, XA0, XA0, 4); ldx(XD0, XA0, XD0); }

/* ---- comparaciones ---- */
static void tst_ea(Var *v) { cmp_imm(var_reg(v, XT), 0); }
static void cmp_imm_ea(nlong k, Var *v) { cmp_imm(var_reg(v, XT), k); }
static void cmp_d0_d1(void) { cmp_regs(XD0, XD1); }
static void set_ne(void) { mov_imm(XD0, 1); cmp_x0_zero(); }
static void test_bit0(int reg) { tst_bit(XREG(reg), 0); }
static void and_ea(Var *v) { wop('&', XD0, XD0, var_reg(v, XT)); }
static void or_ea(Var *v) { wop('|', XD0, XD0, var_reg(v, XT)); }
static void and_imm(uint32_t k) { wop_imm('&', XD0, XD0, (nlong)(int32_t)k); }

static void cmp_reg_ea(int reg, Var *v)
{
    if (v && v->kind == V_CONST) cmp_imm(XREG(reg), v->val);
    else cmp_regs(XREG(reg), v ? var_reg(v, XT) : XD0);
}

static void cmp_byte_next(int c)                       /* el byte de a0 con c, y a0 al siguiente */
{
    mem(O_LBZ, XT, XA0, 0);
    add_imm(XA0, XA0, 1);
    cmp_imm(XT, c & 0xFF);
}
static void tst_byte_a0(void) { mem(O_LBZ, XT, XA0, 0); cmp_imm(XT, 0); }

static void dbl_cmp_order(int gt)
{
    int no = new_label(), done = new_label();
    cmp_imm(XD0, 2);
    branch(CC_EQ, no);
    cmp_x0_zero();
    branch(CC_T, done);
    def_label(no);
    if (gt) mov_imm(XD0, -1);
    cmp_x0_zero();
    def_label(done);
}

static void load_label(int label) { addr_label(XD0, label); }
static void load_sym(const char *sym) { addr_sym(XD0, sym); }

static void neg_d0(void) { xform(X_NEG, XD0, XD0, 0, 0); wrote(XD0); }
static void not_d0(void) { xform(X_NOR, XD0, XD0, XD0, 0); wrote(XD0); }
static void float_neg(void) { dform(O_XORIS, XD0, XD0, 0x8000); wrote(XD0); }

static void abs_d0(void)
{
    xform(X_SRAWI, XD0, 0, 31, 0);
    xform(X_XOR, XD0, XD0, 0, 0);
    xform(X_SUBF, XD0, 0, XD0, 0);
    wrote(XD0);
}

/* ---- v op= algo: op = 0 suma, 1 resta, 2 y, 3 o ---- */
static const int op4[4] = {'a', 's', '&', '|'};

static void op_to_reg(int op, int reg, Var *s, int x)
{
    int r = XREG(reg);
    if (s && s->kind == V_CONST) wop_imm(op4[op], r, r, s->val);
    else wop(op4[op], r, r, s ? var_reg(s, XT) : XREG(x));
}

static void op_reg_to(int op, int x, Var *v)
{
    int r = var_reg(v, XT);
    wop(op4[op], r, r, XREG(x));
    if (v->kind != V_REG) x_to_var(r, v);
}

static void op_imm_into(int op, nlong k, Var *v)
{
    int r = var_reg(v, XT);
    wop_imm(pop_op(op), r, r, k);
    if (v->kind != V_REG) x_to_var(r, v);
}

static void reg_div_pow2(Var *v, int sh) { wop_imm('/', XREG(v->reg), XREG(v->reg), 1LL << sh); }

static void a0_deref(void) { mem(O_LWZ, XA0, XA0, 0); }
static void ptr_add(nlong k, Var *v) { add_imm_ea(k, v); }
static void load_elem(void) { ldx(XD0, XA0, XD0); }
static void load_char(void) { xform(X_LBZX, XD0, XA0, XD0, 0); sext_byte(); }
static void cmp_reg_a0(int reg, int off) { mem(O_LWZ, XT, XA0, off); cmp_regs(XREG(reg), XT); }
static void dict_test_ikeys(void) { mem(O_LHA, XT, XA0, 24); cmp_imm(XT, 0); }

static void sub_imm(nlong k) { wop_imm('s', XD0, XD0, k); }
static void sub_ea(Var *v) { wop('s', XD0, XD0, var_reg(v, XT)); }
static void add_to_reg(int reg, Var *v) { wop('a', XREG(reg), XREG(reg), var_reg(v, XT)); }

static __attribute__((unused)) void dbra(int reg, int label)
{
    (void)reg;
    (void)label;
    fatal("dbra (fallo de dashc para PowerPC)");
}

/* fin de una vuelta con contador (vc, de vueltas - 1): si quedan, a top */
static void loop_count(Var *vc, int top, int big)
{
    int r = var_reg(vc, XT);
    (void)big;
    wop_imm('a', r, r, -1);
    if (vc->kind != V_REG) x_to_var(r, vc);
    branch(CC_GE, top);
}

static void cmp_d0_k(nlong k, int small) { (void)small; cmp_imm(XD0, k); }
static void test_bit_d0(int bit) { tst_bit(XD0, bit); }

/* Ctrl-C en los bucles: en el 68000 es una excepción que cambia el código; aquí, aún no (docs/PPC_LOOP.md) */
/* Ctrl-C en los bucles: si la señal ya está en la tarea del programa (*dl_brk_sig, su tc_SigRecvd), a _dl_brk, que no
   vuelve */
static void brk_check(void)
{
    int sigue = new_label();
    mem_rel(O_LWZ, XT, XT, -1, "dl_brk_sig", 0);
    mem(O_LWZ, 0, XT, 0);
    ins(28u << 26 | 0 << 21 | 0 << 16 | 0x1000);       /* andi. r0,r0,SIGBREAKF_CTRL_C */
    branch(CC_EQ, sigue);
    call_sym("_dl_brk", 0);
    def_label(sigue);
}
static void debug_nop(void) { ins(0x60000000); }

/* --debug: el NOP de cada línea se cambia al depurar por un bl a este trozo, que salta a quien diga el depurador
   (_dbg_user_stop, ppc_rt.c), con todos los registros por guardar. En los datos, para que el depurador los encuentre
   en el programa cargado sin saber cómo lo carga cada sistema: una marca, dónde empieza el código, _dash_quit y el
   sitio del salto. "H" es el trozo y "M" la marca (debug_text) */
static uint32_t dbg_stub, dbg_mark;

static void debug_hook(void)
{
    int k;
    data_align();
    dbg_mark = (uint32_t)obj->data.n;
    buf_bytes(&obj->data, "DASH-DBG-HOOK-1", 16);
    add_reloc_t((uint32_t)obj->data.n, HK_CODE, NULL, R_ADDR32, 0, 1);
    buf_long(&obj->data, 0);
    add_reloc_t((uint32_t)obj->data.n, -1, "_dash_quit", R_ADDR32, 0, 1);
    buf_long(&obj->data, 0);
    k = (int)obj->data.n;
    buf_long(&obj->data, 0);
    dbg_stub = (uint32_t)obj->code.n;
    dform(O_STWU, 1, 1, -160);
    dform(O_STW, 0, 1, 8);
    dform(O_STW, XT, 1, 8 + 4 * XT);
    ins(0x7C0802A6);                                   /* mflr r0 */
    mem_rel(O_LWZ, XT, XT, HK_DATA, NULL, k);
    ins(0x7C0903A6 | (uint32_t)XT << 21);              /* mtctr */
    ins(0x4E800420);                                   /* bctr */
}
static void skip_stack(int bytes) { (void)bytes; }     /* (la pila del recorrido no mueve r1) */

/* ---- funciones (el marco, en tppc_base.c); los parámetros llegan en r3-r10 y se guardan en él ---- */
static int fn_param_base(int nregs) { (void)nregs; return 0; }

static int param_off(int i)
{
    int off = -fn_base - 4 * (i + 1);
    if (i + 1 > fn_nparams) fn_nparams = i + 1;
    if (i >= 8) {                                      /* del noveno en adelante, de la pila del que llama */
        dform(O_LWZ, 0, 31, 8 + 4 * (i - 8));
        dform(O_STW, 0, 31, off);
    } else
        dform(O_STW, 3 + i, 31, off);
    return off;
}

static void fn_prologue(int frameless, int used)
{
    int r, n = 0;
    (void)frameless;
    fn_nparams = fn_max_sp = fn_out = 0;
    sp_sites.n = 0;
    d0_slot_at = (uint32_t)-1;
    x0_dirty = 0;
    fn_start = (uint32_t)obj->code.n;
    /* (la segunda pasada suele ser más corta que la primera; con margen, por lo que pueda crecer) */
    fn_far = pass == 2 && fn_size1 > 24000;
    dform(O_STWU, 1, 1, 0);                            /* stwu r1,-marco(r1) */
    dform(O_STW, 31, 1, 0);                            /* stw r31,marco-4(r1) */
    ins(0x7C0802A6);                                   /* mflr r0 */
    dform(O_STW, 0, 1, 0);                             /* stw r0,marco+4(r1) */
    dform(O_ADDI, 31, 1, 0);                           /* addi r31,r1,marco: el r1 de antes */
    for (r = 0; r < 32; r++)
        if (used & 1 << r) dform(O_STW, XREG(r), 31, -4 * (++n + 1));
    fn_base = ((4 * (n + 1) + 7) & ~7) + 8;
}

static void load_param(int reg, int i, int frameless) { (void)frameless; dform(O_LWZ, XREG(reg), 31, -fn_base - 4 * (i + 1)); }

static void put_imm(uint32_t at, int v) { ins_put(at, (ins_at(at) & 0xFFFF0000u) | ((uint32_t)v & 0xFFFF)); }

static void fn_epilogue(int frameless, int used, int nframe)
{
    int r, n = 0, i, frame, base = 8 + fn_out;
    (void)frameless;
    frame = (base + fn_max_sp + 4 * (fn_nparams + nframe) + fn_base + 15) & ~15;
    if (frame > 32000) fatal("demasiadas variables en una función (dashc para PowerPC)");
    dform(O_LWZ, 0, 1, frame + 4);
    for (r = 0; r < 32; r++)
        if (used & 1 << r) dform(O_LWZ, XREG(r), 31, -4 * (++n + 1));
    ins(0x7C0803A6);                                   /* mtlr r0 */
    dform(O_LWZ, 31, 1, frame - 4);
    dform(O_ADDI, 1, 1, frame);
    ins(0x4E800020);                                   /* blr */
    x0_dirty = 0;
    put_imm(fn_start, -frame);
    put_imm(fn_start + 4, frame - 4);
    put_imm(fn_start + 12, frame + 4);
    put_imm(fn_start + 16, frame);
    for (i = 0; i < sp_sites.n; i++) put_imm(sp_sites.v[i].at, base + fn_max_sp - sp_sites.v[i].depth);
    sp_sites.n = 0;
    if (pass == 1) fn_size1 = (uint32_t)obj->code.n - fn_start;
}

static void clear_global(nlong off)
{
    dform(O_ADDI, XT, 0, 0);
    mem_rel(O_STW, XT, XT2, HK_DATA, NULL, off);
}

/* ---- las tablas que el recorrido pone en el código (descriptores _DashType, tablas de métodos) ---- */
static void code_align(void) { x0_dirty = 0; }         /* (antes, el final de una función: no se llega de largo) */
static void code_long(uint32_t v) { l(v); }
static void code_ptr(int label) { if (label >= 0) fixup(label, 4); l(0); }
static void code_data_ptr(uint32_t off) { add_reloc_t((uint32_t)obj->code.n, HK_DATA, NULL, R_ADDR32, off, 0); l(0); }

/* el destructor de un struct: el runtime lo llama con el objeto en r3 */
static void destroy_begin(void)
{
    dform(O_STWU, 1, 1, -16);
    ins(0x7C0802A6);                                   /* mflr r0 */
    dform(O_STW, XA2, 1, 12);
    dform(O_STW, 0, 1, 20);
    mov_reg(XA2, 3);
}
static void destroy_field(int off, const char *sym) { mem(O_LWZ, 3, XA2, off); jsr_sym(sym); }
static void destroy_end(void)
{
    dform(O_LWZ, 0, 1, 20);
    dform(O_LWZ, XA2, 1, 12);
    ins(0x7C0803A6);                                   /* mtlr r0 */
    dform(O_ADDI, 1, 1, 16);
    ins(0x4E800020);
    x0_dirty = 0;
}

/* ---- el arranque: _dash_start(main, ficheros, pila) del runtime; el recorrido da los argumentos del último al
   primero. No vuelve: _dash_quit sale por donde entró _start (runtime/ppc) ---- */
static int start_arg_reg = 5;
static void start_arg_long(uint32_t v) { mov_imm(start_arg_reg--, (nlong)(int32_t)v); }
static void start_arg_label(int label) { addr_label(start_arg_reg--, label); }

static void jmp_sym(const char *sym)
{
    add_reloc_t((uint32_t)obj->code.n, -1, c_name(sym), R_REL24, 0, 0);
    ins(0x48000000);                                   /* b símbolo */
    x0_dirty = 0;
}

/* (la cabecera de los literales ya va hecha en los datos: dash_lit) */
static void lit_init_begin(void) { x0_dirty = 0; }
static void lit_init_all(void) { }
static void lit_init_end(void) { ins(0x4E800020); }

/* la dirección de un array de n cosas que el recorrido dejó en la pila desde off(sp): cada una ocupa ya 4 bytes */
static void push_array(int off, int n, int lng) { (void)n; (void)lng; push_sp_addr(off); }

/* ---- @amiga struct: campos de 1, 2 y 4 bytes en a0 + off ---- */
static void zext_d0(void) { }
static void amiga_check32(void) { }
static void amiga_load(int off, int size, int sgn)
{
    mem(size == 4 ? O_LWZ : size == 2 ? sgn ? O_LHA : O_LHZ : O_LBZ, XD0, XA0, off);
    if (size == 1 && sgn) sext_byte();
}
static void amiga_store(int off, int size) { mem(size == 4 ? O_STW : size == 2 ? O_STH : O_STB, XD0, XA0, off); }
static void amiga_addr(int off) { add_imm(XD0, XA0, off); }
