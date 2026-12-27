/* El orden de una expresión: de izquierda a derecha, como está escrita (gen68k.c lo incluye).

   f(a(), b()) pone los argumentos en la pila del último al primero, y g + a() lee la global g cuando ya tiene a(). Aquí,
   antes de generar una operación o una llamada, lo que va delante de la última parte que llama a algo se calcula y se
   guarda en una variable oculta (un hueco, casi siempre un registro); y esa última parte también, si detrás se lee algo
   que ella puede cambiar. Lo que queda no llama a nada o es una sola llamada: da igual por dónde se empiece. Sin
   llamadas (casi todas las expresiones) no se hace nada.
   Lo que ya va en su orden no pasa por aquí: las partes de un texto, los elementos de una lista o un diccionario, los
   campos de un struct nuevo, los dos lados de and y or. Al guardar algo (l[i] = v, d[k] = v, p.x = v, l.push(v)), primero
   va v, y luego dónde: ord_value_first. */
/* (hoists, en gen68k.c) */
static struct { Node **v; int n, cap; } hoist_vars;    /* las variables ocultas: \001 y su número */

/* un builtin que solo hace cuentas con lo que recibe: cuándo se llama, no se nota */
static int ord_quiet(const char *name)
{
    static const char *const k[] = {"Int", "Float", "Double", "Fixed", "sqrt", "pow", "exp", "log", "log10", "sin", "cos",
                                    "tan", "asin", "acos", "atan", "atan2", "floor", "ceil", "round", "trunc", "fmod", "abs",
                                    "tr", "sizeof", "offsetof", NULL};
    int i;
    if (!strncmp(name, "str_", 4) || !strncmp(name, "utf8_", 5)) return strcmp(name, "str_to_buffer") != 0;
    for (i = 0; k[i]; i++)
        if (!strcmp(name, k[i])) return 1;
    return 0;
}

/* ¿Qué hace e? 0: nada que dependa del momento; 1: lee algo que una llamada puede cambiar; 2: llama a algo */
static int ord_kind(Node *e)
{
    int i, k = 0, r;
    if (!e) return 0;
    switch (e->kind) {
    case E_INT: case E_BOOL: case E_STR: case E_NIL: case E_FLOAT: case E_FUNCREF:
        return 0;
    case E_VAR:
        return !find_local(e->name) && lookup_global(e->name) && lookup_kind(e->name) == V_GLOBAL;
    case E_CALL:
        if (find_func(e->name, NULL) || (find_struct(e->name) < 0 && !ord_quiet(e->name))) return 2;
        break;
    case E_MCALL:
        if (!(IS_ARR(expr_type(e->a)) || IS_DICT(expr_type(e->a))) ||
            (strcmp(e->name, "get") && strcmp(e->name, "has") && strcmp(e->name, "keys") && strcmp(e->name, "copy"))) return 2;
        k = 1;
        break;
    case E_FIELD:
        k = 1;
        break;
    case E_INDEX: case E_SLICE:
        k = expr_type(e->a) != TY_STR;
        break;
    }
    if ((r = ord_kind(e->a)) > k) k = r;
    if (k < 2 && (r = ord_kind(e->b)) > k) k = r;
    if (k < 2 && e->kind != E_INRANGE && (r = ord_kind(e->x->c)) > k) k = r;
    for (i = 0; k < 2 && i < e->args.n; i++)
        if ((r = ord_kind(e->args.v[i])) > k) k = r;
    return k;
}

/* el valor de *p, a una variable oculta, que ocupa su sitio en el árbol hasta ord_end. call: la llamada a la función idx
   (-1: no se sabe cuál) de la que es el argumento pos */
static void ord_hoist(Node **p, Node *call, int pos, int idx)
{
    Node *a = *p, *in = a->kind == E_NN ? a->a : a, *v;
    Hoist h;
    Local lc;
    Var t;
    int ty = gen_expr(a);
    need_value(a, ty);
    if (call) lend(in, call, pos, idx);
    if (hoists.n == hoist_vars.n) {
        v = node_alloc();
        v->kind = E_VAR;
        v->name = xmalloc(8);
        snprintf(v->name, 8, "\001%d", hoists.n);
        VEC_PUSH(hoist_vars, v);
    }
    v = hoist_vars.v[hoists.n];
    v->line = a->line;
    v->col = a->col;
    v->file = a->file;
    memset(&lc, 0, sizeof lc);
    lc.name = v->name;
    lc.slot = new_slot(0);
    lc.type = ty;
    lc.depth = depth;
    lc.frame = cur_frame;
    slot_type(lc.slot, ty);
    VEC_PUSH(locals, lc);
    use_slot(lc.slot);
    t = slot_var(lc.slot, ty);
    store_d0(&t);
    h.at = p;
    h.was = a;
    VEC_PUSH(hoists, h);
    *p = v;
}

/* las partes de una operación, en su orden */
static void ord_parts(Node **const *part, int n, Node *call, int idx)
{
    int i, last = -1, after = 0, k[34];
    if (n > 34) n = 34;
    for (i = 0; i < n; i++) {
        k[i] = ord_kind(*part[i]);
        if (k[i] == 2) {
            last = i;
            after = 0;
        } else if (k[i]) {
            after = 1;
        }
    }
    if (last < 0) return;
    for (i = 0; i < last + after; i++)
        if (k[i]) ord_hoist(part[i], call, i, idx);
}

/* antes de generar n: lo que tiene que ir antes, ya calculado */
static void ord_begin(Node *n)
{
    Node **part[34];
    int i, k = 0, idx = -1, user = 0;
    switch (n->kind) {
    case E_BIN:
        if (n->op == P_PLUS && (expr_type(n->a) == TY_STR || expr_type(n->b) == TY_STR)) return;
        break;
    case E_CMP: case E_INDEX: case E_SLICE: case E_IN: case E_INRANGE:
        break;
    case E_CALL:
        if (n->args.n < 2 || !strncmp(n->name, "__dash_asm", 10)) return;
        if (!find_func(n->name, &idx)) {
            idx = -1;
            if (find_struct(n->name) >= 0) return;
            user = lookup(n->name).kind != V_NONE;     /* (una variable Func) */
        } else {
            user = !prog->funcs.v[idx].native;
        }
        break;
    case E_MCALL:
        i = expr_type(n->a);
        if (IS_STRUCT(i)) {
            if (!IS_IFACE(i)) return;                  /* (gen_method: pasa a ser un E_CALL) */
            user = 1;
        } else if (strcmp(n->name, "get") && strcmp(n->name, "has")) {
            return;
        }
        break;
    default:
        return;
    }
    if (n->a) part[k++] = &n->a;
    if (n->b) part[k++] = &n->b;
    if (n->kind == E_SLICE && n->x->c) part[k++] = &n->x->c;
    for (i = 0; i < n->args.n && k < 34; i++) part[k++] = &n->args.v[i];
    if (k > 1) ord_parts(part, k, user ? n : NULL, idx);
}

/* el árbol, como estaba */
static void ord_end(int h)
{
    while (hoists.n > h) {
        hoists.n--;
        *hoists.v[hoists.n].at = hoists.v[hoists.n].was;
    }
}

/* l[i] = v, l.push(v): ¿hay que calcular v antes que l e i? (si no, da igual) */
static int ord_value_first(Node *v, Node *l, Node *i)
{
    int kv = ord_kind(v), kl = ord_kind(l), ki = i ? ord_kind(i) : 0;
    return (kv == 2 && (kl || ki)) || (kv && (kl == 2 || ki == 2));
}
