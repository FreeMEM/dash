/* Generador de PowerPC de dashc (docs/PPC_LOOP.md): las optimizaciones que el recorrido pide por su nombre. Las del
   68000 (divisiones y multiplicaciones de 16 bits) no hacen falta. */

static int gen_ranged(Node *n) { (void)n; return 0; }

/* un argumento que es una constante, un literal de texto o una variable en un registro: a su sitio de la pila sin pasar
   por d0; con i < 0, encima de la pila */
static int arg_direct(Node *e, int i)
{
    Var v;
    int r = XT;
    if (e->kind == E_STR) addr_data(XT, dash_lit(e->x->str, e->x->len));
    else if (simple(e, &v) && (v.kind == V_CONST || v.kind == V_REG)) {
        r = var_reg(&v, XT);
        keep_alive(e);
    } else
        return 0;
    if (i < 0) push_x(r);
    else sp_ins(O_STW, r, SLOT * i);
    return 1;
}
static int args_pushed(Node **a, int n, const char *str) { (void)a; (void)n; (void)str; return 0; }
