/* Qué sitios puede escribir cada función (gen68k.c lo incluye).

   Un "sitio" es donde puede colgar un texto o un objeto: un campo de un struct (Nodo.hijos), los elementos de las listas
   o diccionarios de un tipo (los de [Caja], los de {String: String}) o una global. W(f) son los sitios que f puede
   escribir, ella o lo que llama: x.campo = v, l[i] = v, d[k] = v, global = v, y pop, remove y clear. Lo que cuelga de un
   sitio solo se puede liberar si el sitio se escribe o si se libera lo que lo contiene. Así, p.a.b[i] leído al principio
   de f, con p un parámetro que f no cambia, vive toda la llamada si a, b y los elementos de esas listas no están en W(f):
   p lo sostiene quien llama, p.a cuelga de p, p.a.b de p.a... y ningún eslabón se cambia. Entonces:
   - no hace falta prestarlo ni copiarlo al pasarlo a otra función (lend), si no están en W de la llamada;
   - una variable que solo recibe cosas así las toma prestadas: ni copia, ni referencia, ni liberar (lent_end).
   Lo que no se sabe (una Func, C de @extern, ventanas, builtins con retrollamadas o que llaman a Dash) puede escribirlo
   todo. Las listas y diccionarios de los que no se sabe qué guardan, y los de una interfaz, cuentan como todos los de su
   clase; una lista tipada [Int] puede ser otra de textos u objetos (check_assign_type lo deja pasar): sus remove y clear
   también.
   W se calcula una vez: lo propio de cada función en walk_types (con los tipos a mano) y lo de lo que llama por
   componentes del grafo de llamadas (Tarjan, sin recursión: el Amiga tiene poca pila). */
typedef struct { int *v; int n, cap; } IntVec;
typedef struct { IntVec w, calls; char all; } FxFunc;
enum { FX_ARRS = -1, FX_DICTS = -2 };                  /* (en w: los elementos de todas las listas; diccionarios) */
static FxFunc *fx;
static int *fx_field;                                  /* el sitio del primer campo de cada struct */
static int fx_globals, fx_elems;                       /* el de la primera global y el del primer tipo de lista */
static IntVec fx_types;                                /* las listas y diccionarios con sitio */
static uint32_t **fx_bits;                             /* W, ya cerrado (el último bit: algún sitio de objetos) */
static int fx_nbits;
static IntVec fx_pl;                                   /* los sitios de las cadenas apuntadas (LentAssign) */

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
    fx = xmalloc(sizeof(FxFunc) * (prog->funcs.n + 1));
    memset(fx, 0, sizeof(FxFunc) * (prog->funcs.n + 1));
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
        else if (find_struct(e->name) < 0 && !fx_quiet_builtin(e)) f->all = 1;
    } else if (e->kind == E_MCALL) {
        int t = expr_type(e->a);
        if (IS_ARR(t) || IS_DICT(t)) {
            if (!strcmp(e->name, "pop")) {
                fx_write(f, fx_elem(t));
            } else if (!strcmp(e->name, "remove") || !strcmp(e->name, "clear")) {
                fx_write(f, t == TY_ARR + TY_INT ? FX_ARRS : fx_elem(t));
            } else if (!strcmp(e->name, "sort") && e->args.n) {
                if ((e->args.v[0]->kind == E_FUNCREF || e->args.v[0]->kind == E_VAR) &&
                    find_func(e->args.v[0]->name, &idx)) fx_call(f, idx);
                else f->all = 1;
            }
        } else {
            int any = 0;
            methods_sync();
            NIDX_FOR(&idx_methods, e->name, i)
                if (!strcmp(method_suffix.v[i], e->name)) {
                    fx_call(f, i);
                    any = 1;
                }
            if (!any && t != TY_INT && t != TY_STR) f->all = 1;
        }
    }
    fx_expr(f, e->a);
    fx_expr(f, e->b);
    fx_expr(f, e->x->c);
    for (i = 0; i < e->args.n; i++) fx_expr(f, e->args.v[i]);
}

static int fx_is_local(const char *name) { return tenv_on ? in_tenv(name) : find_local(name) != NULL; }

/* La cadena de e, desde lo de fuera: p.a.b[i] escribe en pl los sitios de [i], b y a, y da su raíz: 1 una variable o
   parámetro (*root), 2 una global (con su sitio en pl), 3 otra cosa (una llamada: *root NULL), 0 no se puede saber.
   *weak: pasa por un campo weak (no sostiene). *def: el valor por defecto de un d.get(k, def) de lo de fuera, si no es
   nil ni un literal (def NULL: entonces, 3) */
static int fx_chain(Node *e, IntVec *pl, char **root, int *weak, Node **def)
{
    *root = NULL;
    if (def) *def = NULL;
    *weak = 0;
    for (;;) {
        int t, p, j;
        switch (e->kind) {
        case E_NN:
            break;
        case E_FIELD:
            t = expr_type(e->a);
            if (!IS_STRUCT(t) || IS_IFACE(t)) return 0;
            t -= TY_STRUCT;
            for (j = prog->structs.v[t].fields.n - 1; j >= 0; j--)
                if (!strcmp(prog->structs.v[t].fields.v[j].name, e->name)) break;
            if (j < 0) return 0;
            if (prog->structs.v[t].fields.v[j].weak) *weak = 1;
            VEC_PUSH(*pl, fx_field[t] + j);
            break;
        case E_INDEX:
        case E_MCALL:
            t = expr_type(e->a);
            if (e->kind == E_MCALL) {
                if (strcmp(e->name, "get") || !IS_DICT(t)) return 3;
                if (e->args.n == 2 && e->args.v[1]->kind != E_NIL && e->args.v[1]->kind != E_STR) {
                    if (!def) return 3;
                    *def = e->args.v[1];
                }
            }
            if (!IS_ARR(t) && !IS_DICT(t)) return 0;
            if ((p = fx_elem(t)) < 0) return 0;
            VEC_PUSH(*pl, p);
            break;
        case E_VAR:
            if (fx_is_local(e->name)) {
                *root = e->name;
                return 1;
            }
            if ((j = first_global(e->name, 1)) < 0) return 0;
            VEC_PUSH(*pl, fx_globals + j);
            return 2;
        default:
            return e->kind == E_CALL ? 3 : 0;
        }
        def = NULL;
        e = e->a;
    }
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
                        fx_write(f, fx_field[i] + j);
            }
        } else if (st->b->kind == E_INDEX) {
            int t = expr_type(st->b->a);
            if (IS_ARR(t) || IS_DICT(t)) fx_write(f, fx_elem(t));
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
    int n = prog->funcs.n, i, k, words, t = 0, sp = 0, cp = 0;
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
        if (prog->funcs.v[i].native) fx[i].all = 1;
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

/* ¿y evaluar e? (los otros argumentos de una llamada) */
static int fx_expr_hits(Node *e, const int *pl, int n, int weak)
{
    int i, idx;
    if (!e) return 0;
    if (e->kind == E_CALL) {
        if (find_func(e->name, &idx)) {
            if (fx_hits(idx, pl, n, weak)) return 1;
        } else if (find_struct(e->name) < 0 && !fx_quiet_builtin(e)) {
            return 1;
        }
    } else if (e->kind == E_MCALL) {
        int t = expr_type(e->a);
        if (!IS_ARR(t) && !IS_DICT(t)) return 1;
        if (!strcmp(e->name, "pop") || !strcmp(e->name, "remove") || !strcmp(e->name, "clear") || !strcmp(e->name, "sort"))
            return 1;
    }
    if (fx_expr_hits(e->a, pl, n, weak) || fx_expr_hits(e->b, pl, n, weak) || fx_expr_hits(e->x->c, pl, n, weak)) return 1;
    for (i = 0; i < e->args.n; i++)
        if (fx_expr_hits(e->args.v[i], pl, n, weak)) return 1;
    return 0;
}

/* ¿aguanta a, el argumento pos de call, toda la llamada a la función idx sin prestarlo? Ni ella ni los argumentos que se
   calculan después (los de antes en la lista: van del último al primero) escriben los sitios de los que cuelga. Si la
   función cambia ese parámetro, empieza por hacerse con una copia o una referencia suya: solo cuentan los argumentos */
static int fx_keeps_arg(Node *a, Node *call, int pos, int idx)
{
    static IntVec pl;
    char *root;
    int weak, i;
    pl.n = 0;
    i = fx_chain(a, &pl, &root, &weak, NULL);
    if (i != 1 && i != 2) return 0;
    if (!param_set[idx][pos] && fx_hits(idx, pl.v, pl.n, weak)) return 0;
    for (i = 0; i < pos; i++)
        if (fx_expr_hits(call->args.v[i], pl.v, pl.n, weak)) return 0;
    return 1;
}
