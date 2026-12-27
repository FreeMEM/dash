/* Qué sitios puede escribir cada función (gen68k.c lo incluye).

   Un "sitio" es donde puede colgar un texto o un objeto: un campo de un struct (Nodo.hijos), los elementos de las listas
   o diccionarios de un tipo (los de [Caja], los de {String: String}) o una global. W(f) son los sitios que f puede
   escribir, ella o lo que llama: x.campo = v, l[i] = v, d[k] = v, global = v, y pop, remove y clear. Lo que cuelga de un
   sitio solo se puede liberar si el sitio se escribe o si se libera lo que lo contiene. Así, p.a.b[i] leído al principio
   de f, con p un parámetro que f no cambia, vive toda la llamada si a, b y los elementos de esas listas no están en W(f):
   p lo sostiene quien llama, p.a cuelga de p, p.a.b de p.a... y ningún eslabón se cambia. Entonces:
   - no hace falta prestarlo ni copiarlo al pasarlo a otra función (lend), si no están en W de la llamada;
   - una variable que solo recibe cosas así las toma prestadas: ni copia, ni referencia, ni liberar (lent_end).
   Lo que no se ve (una Func, C de @extern que no sea leaf, builtins con retrollamadas) puede llamar a cualquier función
   de la que alguien tenga la dirección: las que se usan como valor y las de @export (FX_ANY las junta). Un EventLoop o una
   ventana, escribirlo todo. Las listas y diccionarios de los que no se sabe qué guardan, y los de una interfaz, cuentan como todos los de su
   clase; una lista tipada [Int] puede ser otra de textos u objetos (check_assign_type lo deja pasar): sus remove y clear
   también.
   Y una función "devuelve prestado" (fx_ret) si todo lo que devuelve es nil, un literal o cuelga así de un parámetro o
   de una global: quien la llama lo recibe sin copia ni referencia, y sabe de qué sitios cuelga (los de ella y los del
   argumento). Si algo que se calcula a la vez (el otro lado de una suma, otro argumento) puede escribir esos sitios,
   esa llamada se marca (Node.op) y su resultado se copia o se retiene como el de cualquier otra.
   Lo que f escribe en una lista, diccionario o struct que ha hecho ella (una variable que solo recibe [], {}, S(...),
   copias...) no cuenta para quien la llama: no existía cuando se leyó lo de nadie más. Para las variables de la propia f
   sí (fx_own_hits): lo nuevo puede colgar ya de otro sitio (g.push(n)) y haberse leído por ahí.
   W se calcula una vez: lo propio de cada función en walk_types (con los tipos a mano) y lo de lo que llama por
   componentes del grafo de llamadas (Tarjan, sin recursión: el Amiga tiene poca pila). */
typedef struct { int *v; int n, cap; } IntVec;
typedef struct { char *name; int place; } FxLocal;     /* escribe ese sitio, pero de lo que guarda la variable name */
typedef struct { IntVec w, calls; struct { FxLocal *v; int n, cap; } lw; char all; } FxFunc;
#define FX_ANY (prog->funcs.n)                         /* (en calls: algo que no se ve; su fx, detrás del de la última) */
enum { FX_ARRS = -1, FX_DICTS = -2 };                  /* (en w: los elementos de todas las listas; diccionarios) */
static FxFunc *fx;
static int *fx_field;                                  /* el sitio del primer campo de cada struct */
static int fx_globals, fx_elems;                       /* el de la primera global y el del primer tipo de lista */
static IntVec fx_types;                                /* las listas y diccionarios con sitio */
static uint32_t **fx_bits;                             /* W, ya cerrado (el último bit: algún sitio de objetos) */
static int fx_nbits;
/* De dónde cuelga un valor: p.a.b[i] pasa por los sitios de [i], b y a (fx_pl.v[at] y los n siguientes) y sale de una
   variable (root), de una global (un sitio más) o de lo que devuelve una función (call, con las cadenas de sus
   argumentos en fx_ca y las funciones que ellos llaman en fx_busy; -1: puede llamar a cualquiera). ibusy: lo que llaman
   los índices. also: otra cadena que también puede ser (el valor por defecto de un get) */
typedef struct { char *root; int at, n, call, args, nargs, busy, nbusy, ibusy, nibusy, also; char weak; } FxChain;
static struct { FxChain *v; int n, cap; } fx_ch;
static IntVec fx_pl, fx_ca, fx_busy;
/* lo que devuelve cada función: lent, prestado; los sitios de los que cuelga y los parámetros de los que sale */
typedef struct { IntVec w; uint32_t params; char lent, weak; } FxRet;
static FxRet *fx_ret;
/* las llamadas que dan algo prestado junto a otras cosas que llaman a funciones */
typedef struct { Node *n; int chain, busy, nbusy; } FxRisk;
static struct { FxRisk *v; int n, cap; } fx_risks;

#define IS_REF(t) (IS_STRLIKE(t) || IS_OBJ(t))
#define IS_IFACE(t) (IS_STRUCT(t) && prog->structs.v[(t) - TY_STRUCT].iface)

/* el sitio de los elementos de una lista o diccionario; -3: no guarda ni textos ni objetos; FX_ARRS o FX_DICTS */
static int fx_elem(int t)
{
    int e = IS_DICT(t) ? dict_types.v[t - TY_DICT].val : t - TY_ARR, i;
    if (e == TY_VOID || IS_IFACE(e)) return IS_DICT(t) ? FX_DICTS : FX_ARRS;
    if (!IS_REF(e)) return -3;
    for (i = 0; i < fx_types.n; i++)
        if (fx_types.v[i] == t) return fx_elems + i;
    VEC_PUSH(fx_types, t);
    return fx_elems + fx_types.n - 1;
}

static void fx_begin(void)
{
    int i, n = 0;
    fx = xmalloc(sizeof(FxFunc) * (prog->funcs.n + 1));      /* (y FX_ANY) */
    memset(fx, 0, sizeof(FxFunc) * (prog->funcs.n + 1));
    fx_ret = xmalloc(sizeof(FxRet) * (prog->funcs.n + 1));
    memset(fx_ret, 0, sizeof(FxRet) * (prog->funcs.n + 1));
    fx_field = xmalloc(sizeof(int) * (prog->structs.n + 1));
    for (i = 0; i < prog->structs.n; i++) {
        fx_field[i] = n;
        n += prog->structs.v[i].fields.n;
    }
    fx_globals = n;
    fx_elems = n + prog->globals.n;
}

static void fx_write(FxFunc *f, int place)
{
    int i;
    if (place == -3) return;
    for (i = 0; i < f->w.n; i++)
        if (f->w.v[i] == place) return;
    VEC_PUSH(f->w, place);
}

/* escribe un sitio de lo que da obj */
static void fx_write_in(FxFunc *f, Node *obj, int place)
{
    FxLocal q;
    while (obj->kind == E_NN) obj = obj->a;
    if (place == -3) return;
    if (obj->kind != E_VAR || !in_tenv(obj->name)) {
        fx_write(f, place);
        return;
    }
    q.name = obj->name;
    q.place = place;
    VEC_PUSH(f->lw, q);
}

static void fx_call(FxFunc *f, int idx)
{
    int i;
    for (i = 0; i < f->calls.n; i++)
        if (f->calls.v[i] == idx) return;
    VEC_PUSH(f->calls, idx);
}

static int fx_quiet_builtin(Node *e)                   /* un builtin que no llama a Dash ni suelta nada */
{
    if (passes_func(e)) return 0;
    if (!strncmp(e->name, "mui_", 4) || !strncmp(e->name, "ra_", 3) || !strcmp(e->name, "__dash_asm")) return 0;
    return !strcmp(e->name, "Int") || !strcmp(e->name, "Float") || !strcmp(e->name, "Double") ||
           !strcmp(e->name, "Fixed") || find_builtin(e->name) >= 0;
}

/* lo que escribe y llama una expresión (sin las instrucciones de dentro) */
static void fx_expr(FxFunc *f, Node *e)
{
    int i, idx;
    if (!e) return;
    if (e->kind == E_CALL) {
        if (find_func(e->name, &idx)) fx_call(f, idx);
        else if (find_struct(e->name) < 0 && !fx_quiet_builtin(e)) fx_call(f, FX_ANY);
    } else if (e->kind == E_MCALL) {
        int t = expr_type(e->a);
        if (IS_ARR(t) || IS_DICT(t)) {
            if (!strcmp(e->name, "pop")) {
                fx_write_in(f, e->a, fx_elem(t));
            } else if (!strcmp(e->name, "remove") || !strcmp(e->name, "clear")) {
                fx_write_in(f, e->a, t == TY_ARR + TY_INT ? FX_ARRS : fx_elem(t));
            } else if (!strcmp(e->name, "sort") && e->args.n) {
                if ((e->args.v[0]->kind == E_FUNCREF || e->args.v[0]->kind == E_VAR) &&
                    find_func(e->args.v[0]->name, &idx)) fx_call(f, idx);
                else fx_call(f, FX_ANY);
            }
        } else {
            int any = 0;
            methods_sync();
            NIDX_FOR(&idx_methods, e->name, i)
                if (!strcmp(method_suffix.v[i], e->name)) {
                    fx_call(f, i);
                    any = 1;
                }
            if (!any && t != TY_INT && t != TY_STR) fx_call(f, FX_ANY);
        }
    }
    fx_expr(f, e->a);
    fx_expr(f, e->b);
    fx_expr(f, e->x->c);
    for (i = 0; i < e->args.n; i++) fx_expr(f, e->args.v[i]);
}

static int fx_is_local(const char *name) { return tenv_on ? in_tenv(name) : find_local(name) != NULL; }

/* el método de struct al que llama e (un E_MCALL), o -1 */
static int fx_method(Node *e)
{
    int t = expr_type(e->a), i;
    size_t n;
    if (!IS_STRUCT(t) || IS_IFACE(t)) return -1;
    n = strlen(prog->structs.v[t - TY_STRUCT].name);
    methods_sync();
    NIDX_FOR(&idx_methods, e->name, i)
        if (!strcmp(method_suffix.v[i], e->name) && !strncmp(prog->funcs.v[i].name, prog->structs.v[t - TY_STRUCT].name, n) &&
            prog->funcs.v[i].name[n] == '.') return i;
    return -1;
}

/* las funciones a las que llama e, en fx_busy (-1: cualquiera, o escribe ella misma) */
static void fx_busy_of(Node *e)
{
    static FxFunc f;
    int i;
    f.w.n = f.lw.n = f.calls.n = f.all = 0;
    fx_expr(&f, e);
    if (f.all || f.w.n || f.lw.n) VEC_PUSH(fx_busy, -1);
    else for (i = 0; i < f.calls.n; i++) VEC_PUSH(fx_busy, f.calls.v[i]);
}

#define FX_DEEP 24

/* la cadena de e, que va a algo de tipo t; -1 si no se sabe o es algo nuevo (un temporal) */
static int fx_build(Node *e, int t)
{
    int places[FX_DEEP], n = 0, i, j, et, p;
    FxChain c;
    memset(&c, 0, sizeof c);
    c.call = c.also = -1;
    while (e->kind == E_NN) e = e->a;
    et = e->kind == E_NIL ? t : expr_type(e);
    if (e->kind != E_NIL && !(t == TY_DOUBLE && dbl_const(e)) && !(IS_OBJ(t) ? IS_OBJ(et) : IS_STRLIKE(t) && t == et)) return -1;
    if (e->kind == E_NIL || (t == TY_STR && e->kind == E_STR) || (t == TY_DOUBLE && dbl_const(e))) goto end;
    for (;;) {
        if (n == FX_DEEP) return -1;
        switch (e->kind) {
        case E_NN:
            break;
        case E_FIELD:
            t = expr_type(e->a);
            if (!IS_STRUCT(t) || IS_IFACE(t)) return -1;
            t -= TY_STRUCT;
            for (j = prog->structs.v[t].fields.n - 1; j >= 0; j--)
                if (!strcmp(prog->structs.v[t].fields.v[j].name, e->name)) break;
            if (j < 0) return -1;
            if (prog->structs.v[t].fields.v[j].weak) c.weak = 1;
            places[n++] = fx_field[t] + j;
            break;
        case E_MCALL:
            et = expr_type(e->a);
            if (IS_STRUCT(et)) {
                if ((j = fx_method(e)) < 0) return -1;
                goto call;
            }
            if (!IS_DICT(et) || strcmp(e->name, "get")) return -1;
            if (e->args.n == 2 && e->args.v[1]->kind != E_NIL && e->args.v[1]->kind != E_STR) {
                if (n || (c.also = fx_build(e->args.v[1], t)) < 0) return -1;
            }
            /* fall through */
        case E_INDEX:
            et = expr_type(e->a);
            if ((!IS_ARR(et) && !IS_DICT(et)) || (p = fx_elem(et)) < 0) return -1;
            places[n++] = p;
            p = fx_busy.n;
            fx_busy_of(e->kind == E_INDEX ? e->b : e->args.v[0]);
            if (fx_busy.n > p) {
                if (!c.nibusy) c.ibusy = p;
                c.nibusy += fx_busy.n - p;
            }
            break;
        case E_VAR:
            if (fx_is_local(e->name)) {
                c.root = e->name;
                goto end;
            }
            if ((j = first_global(e->name, 1)) >= 0) places[n++] = fx_globals + j;
            else if (n || first_const_h(e->name, name_hash(e->name)) < 0) return -1;
            goto end;
        case E_CALL:
            if (!find_func(e->name, &j)) return -1;
            goto call;
        default:
            return -1;
        }
        e = e->a;
    }
call:
    {
        /* e llama a la función j */
        int args[32], self = e->kind == E_MCALL, k = e->args.n + self;
        Func *f = &prog->funcs.v[j];
        if (f->native || k != f->params.n || k > 32) return -1;
        for (i = 0; i < k; i++) args[i] = IS_REF(f->params.v[i].type) ? fx_build(i < self ? e->a : e->args.v[i - self], f->params.v[i].type) : -1;
        c.call = j;
        c.args = fx_ca.n;
        c.nargs = k;
        for (i = 0; i < k; i++) VEC_PUSH(fx_ca, args[i]);
        c.busy = fx_busy.n;
        if (self) fx_busy_of(e->a);
        for (i = 0; i < e->args.n; i++) fx_busy_of(e->args.v[i]);
        c.nbusy = fx_busy.n - c.busy;
    }
end:
    c.at = fx_pl.n;
    c.n = n;
    for (i = 0; i < n; i++) VEC_PUSH(fx_pl, places[i]);
    VEC_PUSH(fx_ch, c);
    return fx_ch.n - 1;
}

/* ¿devuelve la función idx algo prestado? */
static int fx_lent(int idx) { return fx_ret && idx < prog->funcs.n && fx_ret[idx].lent; }

/* ¿da la llamada e (con los tipos a mano) algo que puede ser de otro, no un temporal? */
static int fx_borrows(Node *e)
{
    int j;
    if (e->kind == E_CALL) return find_func(e->name, &j) && fx_ret[j].lent;
    if (e->kind != E_MCALL) return 0;
    if (IS_DICT(expr_type(e->a))) return !strcmp(e->name, "get");
    return (j = fx_method(e)) >= 0 && fx_ret[j].lent;
}

/* ¿da e algo que puede ser de otro (de una global, un campo, una lista...) y que se usa por su dirección? */
static int fx_shared(Node *e)
{
    int j, t;
    switch (e->kind) {
    case E_VAR:
        if (fx_is_local(e->name) || first_global(e->name, 1) < 0) return 0;
        break;
    case E_INDEX:
        t = expr_type(e->a);
        if (!IS_ARR(t) && !IS_DICT(t)) return 0;
        break;
    case E_FIELD: case E_MCALL:
        break;
    case E_CALL:
        if (!find_func(e->name, &j) || prog->funcs.v[j].native) return 0;
        break;
    default:
        return 0;
    }
    t = expr_type(e);
    return IS_REF(t);
}

/* si algo de lo de fx_busy desde at puede soltar lo que da e, n lo tiene que saber (op) */
static void fx_risk(Node *n, Node *e, int at)
{
    FxRisk q;
    if (fx_busy.n <= at) return;
    q.n = n;
    q.busy = at;
    q.nbusy = fx_busy.n - at;
    q.chain = fx_build(e, expr_type(e));
    VEC_PUSH(fx_risks, q);
}

/* Lo que se calcula a la vez (list, de n, con lo que hace quien los recibe: all, no se sabe): lo que es de otro se
   apunta si las demás partes llaman a algo */
static void fx_together(Node **list, int n, int all)
{
    int i, k;
    for (i = 0; i < n; i++) {
        Node *e = list[i];
        int at = fx_busy.n;
        if (!e) continue;
        while (e->kind == E_NN) e = e->a;
        if (!fx_shared(e)) continue;
        if (all) VEC_PUSH(fx_busy, FX_ANY);
        for (k = 0; k < n; k++) if (k != i && list[k]) fx_busy_of(list[k]);
        fx_risk(e, e, at);
    }
}

/* v se guarda en c[i] (c.push(v), c.insert(i, v)), con n la instrucción o la llamada: si v llama a algo que puede cambiar
   c o i, primero v (value_first) */
static void fx_store(Node *n, Node *c, Node *i, Node *v)
{
    Node *w = v;
    int at = fx_busy.n, k;
    fx_busy_of(v);
    for (k = 0; k < 2; k++) {
        Node *e = k ? i : c;
        while (e && e->kind == E_NN) e = e->a;
        if (e && (fx_shared(e) || (!k && e->kind != E_VAR))) fx_risk(n, e, at);
    }
    while (w->kind == E_NN) w = w->a;
    if (fx_shared(w)) {
        at = fx_busy.n;
        fx_busy_of(c);
        if (i) fx_busy_of(i);
        fx_risk(w, w, at);
    }
    if (i) {
        Node *two[2];
        two[0] = c;
        two[1] = i;
        fx_together(two, 2, 0);
    }
}

/* las expresiones de una instrucción, por dentro */
static void fx_scan(Node *e)
{
    Node *list[40];
    int i, n = 0, all = 0;
    if (!e) return;
    if (e->kind == E_BIN) {
        Node *m = e;                                   /* a + b + c...: se calculan todas y luego se juntan */
        while (m->kind == E_BIN && n < 38) {
            list[n++] = m->b;
            m = m->a;
        }
        list[n++] = m;
        fx_together(list, n, 0);
        for (i = 0; i < n; i++) fx_scan(list[i]);
        return;
    }
    if (e->kind == E_CALL) {
        int idx;
        if (find_func(e->name, &idx)) all = prog->funcs.v[idx].native ? 1 : -1;   /* (-1: lend mira lo que hace) */
        else all = find_struct(e->name) < 0 && !fx_quiet_builtin(e);
    } else if (e->kind == E_MCALL) {
        int t = expr_type(e->a);
        if (!IS_ARR(t) && !IS_DICT(t)) all = fx_method(e) >= 0 ? -1 : 1;
        else if (IS_ARR(t) && e->args.n == 1 + (e->name[0] == 'i') && (!strcmp(e->name, "push") || !strcmp(e->name, "insert"))) {
            fx_store(e, e->a, e->args.n == 2 ? e->args.v[0] : NULL, e->args.v[e->args.n - 1]);
            all = -1;
        }
    }
    if (all >= 0 && e->kind != E_AND && e->kind != E_OR) {
        list[n++] = e->a;
        list[n++] = e->b;
        list[n++] = e->x->c;
        for (i = 0; i < e->args.n; i++) {
            if (n == 40) {                             /* (muchos: todos con todos, sin mirar) */
                fx_together(list, n, 1);
                fx_together(e->args.v + i, e->args.n - i, 1);
                n = 0;
                break;
            }
            list[n++] = e->args.v[i];
        }
        if (n > 1 || all) fx_together(list, n, all);
    }
    fx_scan(e->a);
    fx_scan(e->b);
    fx_scan(e->x->c);
    for (i = 0; i < e->args.n; i++) fx_scan(e->args.v[i]);
}

static void fx_scan_stmt(Node *st)
{
    int i;
    if (st->kind == S_STORE && st->b->kind == E_INDEX) {
        fx_store(st, st->b->a, st->b->b, st->a);
    } else if (st->kind == S_STORE) {                  /* (en un campo, siempre el valor primero) */
        Node *list[2];
        list[0] = st->a;
        list[1] = st->b->a;
        fx_together(list, 2, 0);
    } else if (st->args.n > 1) {
        fx_together(st->args.v, st->args.n, 0);
    }
    fx_scan(st->a);
    fx_scan(st->b);
    fx_scan(st->x->c);
    for (i = 0; i < st->args.n; i++) fx_scan(st->args.v[i]);
}

/* una instrucción de la función f (walk_types): lo que escribe ella, sin sus bloques */
static void fx_stmt(FxFunc *f, Node *st)
{
    int j;
    switch (st->kind) {
    case S_EVLOOP: case S_WINDOW: case S_ON: case S_STOP:
        f->all = 1;
        break;
    case S_STORE:
        if (st->b->kind == E_FIELD) {
            int t = expr_type(st->b->a), i;
            for (i = 0; i < prog->structs.n; i++) {
                Struct *s = &prog->structs.v[i];
                if (IS_STRUCT(t) && i != t - TY_STRUCT) continue;   /* (sin saber de cuál: los de todos) */
                for (j = 0; j < s->fields.n; j++)
                    if (!strcmp(s->fields.v[j].name, st->b->name) && IS_REF(s->fields.v[j].type))
                        fx_write_in(f, st->b->a, fx_field[i] + j);
            }
        } else if (st->b->kind == E_INDEX) {
            int t = expr_type(st->b->a);
            if (IS_ARR(t) || IS_DICT(t)) fx_write_in(f, st->b->a, fx_elem(t));
            else if (!IS_APTR(t)) f->all = 1;
        } else {
            f->all = 1;
        }
        break;
    case S_ASSIGN:
        if (!in_tenv(st->name) && (j = first_global(st->name, 1)) >= 0 && IS_REF(prog->globals.v[j].type))
            fx_write(f, fx_globals + j);
        break;
    }
    fx_expr(f, st->a);
    fx_expr(f, st->b);
    fx_expr(f, st->x->c);
}

/* ¿puede algo que escriba W guardar un objeto en ese sitio? */
static int fx_obj_place(int p)
{
    int i, t;
    if (p >= fx_elems) {
        t = fx_types.v[p - fx_elems];
        return IS_OBJ(IS_DICT(t) ? dict_types.v[t - TY_DICT].val : t - TY_ARR);
    }
    if (p >= fx_globals) return IS_OBJ(prog->globals.v[p - fx_globals].type);
    for (i = prog->structs.n - 1; fx_field[i] > p || !prog->structs.v[i].fields.n; i--) ;
    return IS_OBJ(prog->structs.v[i].fields.v[p - fx_field[i]].type);
}

static void fx_set(uint32_t *b, int p)
{
    b[p >> 5] |= (uint32_t)1 << (p & 31);
    if (fx_obj_place(p)) b[(fx_nbits - 1) >> 5] |= (uint32_t)1 << ((fx_nbits - 1) & 31);
}

/* W cerrado: cada componente del grafo de llamadas, después de lo que llama */
static void fx_close(void)
{
    int n = prog->funcs.n + 1, i, k, words, t = 0, sp = 0, cp = 0;
    int *num = xmalloc(sizeof(int) * (n + 1)), *low = xmalloc(sizeof(int) * (n + 1)), *stack = xmalloc(sizeof(int) * (n + 1));
    int *path = xmalloc(sizeof(int) * (n + 1)), *next = xmalloc(sizeof(int) * (n + 1));
    char *on = xmalloc(n + 1);
    fx_nbits = fx_elems + fx_types.n + 1;
    words = (fx_nbits + 31) / 32;
    fx_bits = xmalloc(sizeof(*fx_bits) * (n + 1));
    for (i = 0; i < n; i++) {
        num[i] = -1;
        on[i] = 0;
        fx_bits[i] = NULL;
        if (i == n - 1) break;                         /* (FX_ANY) */
        if (prog->funcs.v[i].native ? !prog->funcs.v[i].leaf : 0) fx_call(&fx[i], FX_ANY);
        if (prog->funcs.v[i].as_value || prog->funcs.v[i].exported) fx_call(&fx[FX_ANY], i);
    }
    for (i = 0; i < n; i++) {
        if (num[i] >= 0) continue;
        path[cp++] = i;
        num[i] = low[i] = t++;
        next[i] = 0;
        stack[sp++] = i;
        on[i] = 1;
        while (cp) {
            int f = path[cp - 1];
            if (next[f] < fx[f].calls.n) {
                int g = fx[f].calls.v[next[f]++];
                if (num[g] < 0) {
                    path[cp++] = g;
                    num[g] = low[g] = t++;
                    next[g] = 0;
                    stack[sp++] = g;
                    on[g] = 1;
                } else if (on[g] && num[g] < low[f]) {
                    low[f] = num[g];
                }
                continue;
            }
            cp--;
            if (cp && low[f] < low[path[cp - 1]]) low[path[cp - 1]] = low[f];
            if (low[f] == num[f]) {
                /* la componente: de f a la cima de la pila */
                int from = sp, all = 0, j;
                uint32_t *b = NULL;
                while (stack[--from] != f) ;
                for (k = from; k < sp; k++) {
                    FxFunc *q = &fx[stack[k]];
                    all |= q->all;
                    for (j = 0; j < q->calls.n && !all; j++)
                        if (!on[q->calls.v[j]]) all |= fx[q->calls.v[j]].all;
                }
                if (!all) {
                    b = xmalloc(sizeof(uint32_t) * words);
                    memset(b, 0, sizeof(uint32_t) * words);
                    for (k = from; k < sp; k++) {
                        FxFunc *q = &fx[stack[k]];
                        for (j = 0; j < q->w.n; j++) {
                            int p = q->w.v[j], e;
                            if (p >= 0) {
                                fx_set(b, p);
                            } else {
                                for (e = 0; e < fx_types.n; e++)
                                    if (IS_DICT(fx_types.v[e]) == (p == FX_DICTS)) fx_set(b, fx_elems + e);
                                b[(fx_nbits - 1) >> 5] |= (uint32_t)1 << ((fx_nbits - 1) & 31);
                            }
                        }
                        for (j = 0; j < q->calls.n; j++) {
                            uint32_t *o = on[q->calls.v[j]] ? NULL : fx_bits[q->calls.v[j]];
                            int w;
                            if (o) for (w = 0; w < words; w++) b[w] |= o[w];
                        }
                    }
                }
                for (k = from; k < sp; k++) {
                    fx[stack[k]].all = (char)all;
                    fx_bits[stack[k]] = b;             /* (la misma para toda la componente) */
                }
                for (k = from; k < sp; k++) on[stack[k]] = 0;
                sp = from;
            }
        }
    }
    xfree(num); xfree(low); xfree(stack); xfree(path); xfree(next); xfree(on);
}

/* ¿puede f escribir alguno de los sitios pl (weak: o cualquiera de objetos)? */
static int fx_hits(int f, const int *pl, int n, int weak)
{
    int i;
    if (!fx_bits || f < 0 || fx[f].all) return 1;
    if (weak && fx_bits[f][(fx_nbits - 1) >> 5] >> ((fx_nbits - 1) & 31) & 1) return 1;
    for (i = 0; i < n; i++)
        if (pl[i] >= fx_nbits - 1 || (fx_bits[f][pl[i] >> 5] >> (pl[i] & 31) & 1)) return 1;
    return 0;
}

/* ¿puede escribir f alguno de los sitios pl, contando lo que hace en sus cosas nuevas (lw)? */
static int fx_own_hits(int f, const int *pl, int n, int weak)
{
    int i, j;
    if (fx_hits(f, pl, n, weak)) return 1;
    for (j = 0; j < fx[f].lw.n; j++) {
        int p = fx[f].lw.v[j].place;
        if (weak && (p < 0 || fx_obj_place(p))) return 1;
        for (i = 0; i < n; i++)
            if (pl[i] == p || (p < 0 && pl[i] >= fx_elems && IS_DICT(fx_types.v[pl[i] - fx_elems]) == (p == FX_DICTS))) return 1;
    }
    return 0;
}

/* ¿es e algo recién hecho (o nil), que no tiene nadie más? */
static int fx_fresh(Node *e)
{
    int t;
    switch (e->kind) {
    case E_NIL: case E_LIST: case E_DICT:
        return 1;
    case E_SLICE:
        return IS_ARR(expr_type(e));
    case E_CALL:
        return !find_func(e->name, NULL) && (find_struct(e->name) >= 0 || !strcmp(e->name, "str_split"));
    case E_MCALL:
        t = expr_type(e->a);
        return (IS_ARR(t) || IS_DICT(t)) && (!strcmp(e->name, "keys") || !strcmp(e->name, "copy"));
    }
    return 0;
}

/* Los sitios de la cadena c y las variables de las que sale, en pl y roots (se añaden). 0: no se sabe, o es algo nuevo */
static int fx_walk(int c, IntVec *pl, NameVec *roots, int *weak)
{
    for (; c >= 0; c = fx_ch.v[c].also) {
        FxChain *q = &fx_ch.v[c];
        FxRet *r;
        int i, k, from, from0 = pl->n;
        for (i = 0; i < q->n; i++) VEC_PUSH(*pl, fx_pl.v[q->at + i]);
        *weak |= q->weak;
        if (q->root) VEC_PUSH(*roots, q->root);
        if (q->call >= 0) {
            r = &fx_ret[q->call];
            if (!r->lent) return 0;
            for (i = 0; i < r->w.n; i++) VEC_PUSH(*pl, r->w.v[i]);
            *weak |= r->weak;
            for (i = 0; i < q->nargs; i++) {
                if (!(r->params >> i & 1)) continue;
                from = pl->n;
                if (fx_ca.v[q->args + i] < 0 || !fx_walk(fx_ca.v[q->args + i], pl, roots, weak)) return 0;
                /* (si ella u otro argumento puede escribir de donde cuelga este, le llega prestado: un temporal) */
                if (pl->n > from || *weak) {
                    if (fx_hits(q->call, pl->v + from, pl->n - from, *weak)) return 0;
                    for (k = 0; k < q->nbusy; k++)
                        if (fx_hits(fx_busy.v[q->busy + k], pl->v + from, pl->n - from, *weak)) return 0;
                }
            }
        }
        for (k = 0; k < q->nibusy; k++)
            if (fx_hits(fx_busy.v[q->ibusy + k], pl->v + from0, pl->n - from0, *weak)) return 0;
        if (q->also < 0) return 1;
    }
    return 0;
}

/* ¿puede algo de lo de fx_busy (at, n) escribir de donde cuelga c? */
static int fx_risky(int c, int at, int n)
{
    static IntVec pl;
    static NameVec roots;
    int weak = 0, k;
    pl.n = roots.n = 0;
    if (c < 0 || !fx_walk(c, &pl, &roots, &weak)) return 1;
    for (k = 0; k < n; k++)
        if (fx_hits(fx_busy.v[at + k], pl.v, pl.n, weak)) return 1;
    return 0;
}

/* ¿aguanta a, el argumento pos de call, toda la llamada a la función idx sin prestarlo? Ni ella ni los demás argumentos
   (unos se calculan antes y otros después: orden.c) escriben los sitios de los que cuelga. Si la
   función cambia ese parámetro, empieza por hacerse con una copia o una referencia suya: solo cuentan los argumentos */
static int fx_keeps_arg(Node *a, Node *call, int pos, int idx)
{
    int ch = fx_ch.n, pl = fx_pl.n, ca = fx_ca.n, busy = fx_busy.n, c, i, r;
    if (idx < 0 || (a->kind == E_VAR && find_local(a->name))) return 0;
    c = fx_build(a, expr_type(a));
    i = fx_busy.n;
    if (!param_set[idx][pos]) VEC_PUSH(fx_busy, idx);
    {
        int k;
        for (k = 0; k < call->args.n; k++) if (k != pos) fx_busy_of(call->args.v[k]);
    }
    r = !fx_risky(c, i, fx_busy.n - i);
    fx_ch.n = ch;
    fx_pl.n = pl;
    fx_ca.n = ca;
    fx_busy.n = busy;
    return r;
}
