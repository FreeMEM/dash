/* Generador de PowerPC de dashc (docs/PPC_LOOP.md): aritmética de d0 (r3). Lo incluye gen68k.c donde va
   t68k_arith.c. */

static int popcount(uint32_t m)
{
    int c = 0;
    for (; m; m &= m - 1) c++;
    return c;
}

/* d0 = d0 * k; src: un registro que ya tiene el valor de d0 (-1: ninguno) */
static void mul_const(nlong k, int src) { wop_imm('*', XD0, src >= 0 ? XREG(src) : XD0, k); }

/* d0 = d0 / k o d0 % k, con k = ±2^s */
static __attribute__((unused)) void divmod_pow2(int op, nlong k, int s)
{
    (void)s;
    wop_imm(op == P_SLASH ? '/' : '%', XD0, XD0, k);
}

static void square_d0(void) { wop('*', XD0, XD0, XD0); }

/* d0 = d0 op v */
static void bin_ea(int op, Var *v)
{
    int o = pop_op(op);
    if (!o) fatal("operador sin generar (dashc para PowerPC)");
    if (v->kind == V_CONST) wop_imm(o, XD0, XD0, v->val);
    else wop(o, XD0, XD0, var_reg(v, XT));
}
