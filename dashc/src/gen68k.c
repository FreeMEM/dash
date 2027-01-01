/* Generador de código 68000. Cada expresión deja su valor en d0; un operando que
   no es simple se guarda en la pila mientras se calcula el otro. Las funciones usan
   un marco con a5 (link/unlk): los parámetros en 8(a5), 12(a5)... y las variables
   en -4(a5), -8(a5)... Se llaman como en C (argumentos en la pila, de derecha a
   izquierda, resultado en d0), así que el runtime de gcc se llama igual.

   Cada función se genera dos veces: la primera cuenta cuánto se usa cada variable
   (lo de dentro de un bucle cuenta más) y la segunda pone las más usadas en d2-d7,
   que la función guarda al entrar y recupera al salir. */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "dashc.h"


#define MIN_USES 3   /* menos usos no pagan guardar y recuperar el registro */

static Program *prog;
/* (fixpoint: lo que lee cada evaluación) */
static int fix_eval;
static struct { int *v; int n, cap; } fix_reads;
#define FIX_READ(j) do { if (fix_eval) VEC_PUSH(fix_reads, (j)); } while (0)
static Obj *obj;
int memcheck;
int elf_be;
int handler_mode;     /* --handler: un handler de DOS (docs/HANDLER_LOOP.md) */
int profile;          /* --perfil: dl_prof_enter/leave en cada función */
int cpu020;           /* --fpu o --cpu 68020 y más: muls.l, divs.l */
int fpu881;           /* --fpu: las instrucciones de la FPU en los bloques asm */
/* --debug (el depurador, docs/DEPURADOR_LOOP.md): un NOP al principio de cada línea, que el depurador cambia por
   un TRAP; sin copiar funciones en línea, sin variables en registros ni como constantes; y la información para el
   depurador en debug_info (el texto del HUNK_DEBUG, que escribe hunk.c) */
int debug;
Buf debug_info;
typedef struct { int label, file, line; } DbgLine;
typedef struct { char *name; int start, end, file, line; } DbgFunc;
typedef struct { int func, type, off, line; char *name; } DbgVar;
static struct { DbgLine *v; int n, cap; } dbg_lines;
static struct { DbgFunc *v; int n, cap; } dbg_funcs;
static struct { DbgVar *v; int n, cap; } dbg_vars;
static struct { int *v; int n, cap; } brk_sites;   /* los NOP de Ctrl-C (brk_check), para la tabla _dl_brk_sites */
static int prof_label = -1;   /* los nombres de las funciones, para el perfil */

#include "nonil.c"
#if defined(DASH_X64)
#include "tx64_base.c"
#elif defined(DASH_PPC)
#include "tppc_base.c"
#elif defined(DASH_A64)
#include "ta64_base.c"
#else
#include "t68k_base.c"
#endif

/* un error en un nodo: con el fichero del nodo (un módulo), no el de la última instrucción generada */
static void fatal_node(Node *n, const char *fmt, ...)
{
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    src_name = src_files.v[n->file];
    fatal_at(n->line, n->col, "%s", msg);
}

/* el nombre de C (_nombre) de una función de Dash: sin el sufijo de privada de su módulo (_x__m2 es _x) */
static char *c_symbol(const char *name)
{
    char *sym = xmalloc(strlen(name) + 2), *m;
    sym[0] = '_';
    strcpy(sym + 1, name);
    m = strstr(sym, "__m");
    if (m && isdigit((unsigned char)m[3])) {
        char *e = m + 3;
        while (isdigit((unsigned char)*e)) e++;
        if (!*e) *m = 0;
    }
    return sym;
}

/* ---- nombres: constantes, globales, variables locales y funciones ---- */
/* Una variable con nombre: un hueco (slot >= 0) o, en una función copiada en el
   sitio de la llamada, un parámetro que vale una constante (slot -1 y val). frame
   separa los nombres de cada copia de los de la función que la contiene. */
/* ranged: lo <= valor <= hi siempre. entry: lo mismo, pero solo hasta que se le asigne
   algo, y dentro de los mismos bucles (entry_loops) que cuando se creó */
typedef struct {
    char *name;
    int slot, type, depth, frame;
    nlong val;
    int ranged;
    nlong lo, hi;
    int entry, entry_loops;
    int owned;   /* un texto que es suyo: se libera al salir de su bloque */
} Local;
static struct { Local *v; int n, cap; } locals;
static int depth, cur_frame, frame_count;

/* Cada variable local o parámetro de la función es un "hueco": en la primera pasada
   se cuentan sus usos; en la segunda, slot_reg dice en qué registro va (o -1). */
static struct { nlong *v; int n, cap; } slot_uses, slot_start, slot_end;
static nlong event;   /* posición en el código de cada uso (primera pasada) */
/* Bucles abiertos: una variable de antes del bucle que se usa dentro tiene que
   seguir viva hasta el final del bucle (la vuelta siguiente la vuelve a leer). */
typedef struct { nlong start; struct { int *v; int n, cap; } slots; } LoopLife;
static struct { LoopLife *v; int n, cap; } lives;
static struct { int *v; int n, cap; } slot_reg, slot_off;
static struct { int *v; int n, cap; } slot_ptr;   /* 2: un objeto (se mira con a0); 1: un texto; 0: lo demás */
static nlong loop_weight = 1;
static int nframe;   /* huecos en el marco */
static int pass;     /* 1: contando usos; 2: con los registros ya repartidos */
static struct { int *v; int n, cap; } inl_stack;   /* funciones que se están generando o copiando */

/* Expresiones que se leen de un hueco en vez de calcularse: i * k en un for (el hueco
   suma paso * k en cada vuelta) y las constantes grandes de la condición de un bucle
   (need_reg: solo si el hueco tiene registro; si no, se usa la constante). */
typedef struct { Node *n; int slot, need_reg, type; } Repl;   /* type: TY_INT, o TY_FLOAT (un Float sacado del bucle) */
static struct { Repl *v; int n, cap; } repls;

/* depth: la de las variables del cuerpo; sp: sp_depth dentro del cuerpo */
typedef struct { int brk, cont, depth, sp; } Loop;
static struct { Loop *v; int n, cap; } loops;
static int loop_base;   /* los bucles de antes son de fuera de la función copiada */

static int *func_label;   /* etiqueta de cada función */
static int *global_type;
static int ret_label;
static int ret_sp;    /* sp_depth en ret_label */
static int cur_ret;   /* lo que devuelve la función (o la copia) que se genera */
static int cur_line;  /* la línea de la instrucción que se genera (errores: campo de nil) */
static int cur_file;  /* y su fichero (src_files) */
static int *desc_label;   /* de cada struct: su _DashType (en el código) */
static int *win_desc_label;   /* de cada Window: su DashWinDesc (en el código) */
static nlong *win_off;         /* y dónde está su variable en los datos */
/* EventLoop abiertos: su salida y, dentro de sus On, la profundidad y la pila (Stop) */
typedef struct { int done, depth, sp; } EvLoop;
static struct { EvLoop *v; int n, cap; } evloops;
static int uses_keys, uses_click, uses_inactive;   /* IDCMP de las ventanas */
/* GadTools, como ./dash: gadgets (GT_GetIMsg y On Gadget), gadgets o menús (sus IDCMP) y teclas de gadgets */
static int uses_gadgets, needs_gt, gadget_keys;
static int needs_area;   /* gfx_circle_fill...: la ventana prepara el relleno de áreas al abrirse */
static int uses_mui, uses_tls;   /* la pila: 32 KB con MUI, 64 KB con AmiSSL (como ./dash) */

/* los índices de nombres de las listas del programa y de los builtins (NameIdx, util.c): buscar un nombre no recorre
   toda la lista (lo que más tiempo llevaba en un A1200 con un programa grande) */
static NameIdx idx_funcs, idx_globals, idx_consts, idx_structs, idx_enums, idx_builtins;

static int first_func(const char *name)
{
    int i;
    NIDX_SYNC(&idx_funcs, prog->funcs, name);
    NIDX_FOR(&idx_funcs, name, i)
        if (!strcmp(prog->funcs.v[i].name, name)) return i;
    return -1;
}

/* la primera global con ese nombre (h: su name_hash); visible: solo las que se ven desde aquí (global_visible) */
static int global_visible(int i);
static int first_global_h(const char *name, unsigned h, int visible)
{
    int i;
    NIDX_SYNC(&idx_globals, prog->globals, name);
    NIDX_FOR_H(&idx_globals, h, i)
        if ((!visible || global_visible(i)) && !strcmp(prog->globals.v[i].name, name)) return i;
    return -1;
}
static int first_global(const char *name, int visible) { return first_global_h(name, name_hash(name), visible); }

static int first_const_h(const char *name, unsigned h)
{
    int i;
    NIDX_SYNC(&idx_consts, prog->consts, name);
    NIDX_FOR_H(&idx_consts, h, i)
        if (!strcmp(prog->consts.v[i].name, name)) return i;
    return -1;
}
static int first_const(const char *name) { return first_const_h(name, name_hash(name)); }

static int first_enum(const char *name)
{
    int i;
    NIDX_SYNC(&idx_enums, prog->enums, name);
    NIDX_FOR(&idx_enums, name, i)
        if (!strcmp(prog->enums.v[i].name, name)) return i;
    return -1;
}

/* la tabla de builtins viene ordenada por nombre (runtime/gen_builtins_tab.py): se busca partiendo en dos (el
   primero de los iguales); si no lo estuviera, con un índice */
static int find_builtin(const char *name)
{
    static int sorted = -1;
    int i;
    if (sorted < 0) {
        sorted = 1;
        for (i = 1; i < builtin_count; i++)
            if (strcmp(builtin_info[i - 1].name, builtin_info[i].name) > 0) sorted = 0;
    }
    if (sorted) {
        int lo = 0, hi = builtin_count;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (strcmp(builtin_info[mid].name, name) < 0) lo = mid + 1;
            else hi = mid;
        }
        return lo < builtin_count && !strcmp(builtin_info[lo].name, name) ? lo : -1;
    }
    if (!idx_builtins.n) nidx_sync(&idx_builtins, builtin_info, sizeof(BuiltinInfo), offsetof(BuiltinInfo, name), builtin_count);
    NIDX_FOR(&idx_builtins, name, i)
        if (!strcmp(builtin_info[i].name, name)) return i;
    return -1;
}

static int find_struct(const char *name)
{
    int i;
    NIDX_SYNC(&idx_structs, prog->structs, name);
    NIDX_FOR(&idx_structs, name, i)
        if (!strcmp(prog->structs.v[i].name, name)) return i;
    return -1;
}

static int field_index(Struct *st, const char *name)
{
    int i;
    for (i = 0; i < st->fields.n; i++)
        if (!strcmp(st->fields.v[i].name, name)) return i;
    return -1;
}

/* V_AREG: en un registro de direcciones del 68000 (un puntero); V_FIELD: off(reg), un campo de un struct (field_ea) */
enum { V_NONE, V_LOCAL, V_REG, V_GLOBAL, V_CONST, V_STACK, V_AREG, V_FIELD };

/* Una función sin variables en el marco no hace link: lee sus parámetros con sp,
   sabiendo cuánto ha metido en la pila (sp_depth) en cada punto del código. */
static int frameless, sp_depth, param_base;
typedef struct { int kind, off, reg, type; nlong val; } Var;

static int fold(Node *n, nlong *v);
static int fold_literal;   /* fold sin las variables que valen una constante */

/* Una global del programa principal no se ve desde sus módulos: allí ese nombre es una variable
   suya (como en ./dash, dashweb D14). Las de los módulos se ven desde todos. */
static int cur_file_g;

/* --check: las variables cuya asignación dio un error (las siguientes que las usan no dan otro, que vendría de él) */
static struct { const char **v; int n, cap; } check_poisoned;

static int check_is_poisoned(const char *name)
{
    int i;
    for (i = 0; i < check_poisoned.n; i++)
        if (!strcmp(check_poisoned.v[i], name)) return 1;
    return 0;
}

static int global_visible(int i)
{
    return prog->globals.v[i].file != 0 || cur_file_g == 0;
}

/* Las variables locales por la cabeza de su nombre (loc_head: la más nueva de cada cubo; loc_next: la anterior del
   mismo cubo): find_local las miraba todas en cada nombre que se busca, también los de globales y funciones. Las que
   se añaden entran al buscar (locals_sync); las que se quitan, con locals_cut (todo locals.n más pequeño pasa por ahí). */
#define LOC_BUCKETS 256
static int loc_head[LOC_BUCKETS], loc_n, loc_ready;
static struct { int *v; int n, cap; } loc_next;

static unsigned loc_hash(const char *s)
{
    unsigned h = (unsigned char)s[0];
    if (s[0]) {
        h = (h << 3) ^ (unsigned char)s[1];
        if (s[1]) h = (h << 2) ^ (unsigned char)s[2];
    }
    return (h ^ (h >> 8)) & (LOC_BUCKETS - 1);
}

static void locals_cut(int n)                      /* locals.n = n */
{
    while (loc_n > n) {
        loc_n--;
        loc_head[loc_hash(locals.v[loc_n].name)] = loc_next.v[loc_n];   /* (era la cabeza de su cubo) */
    }
    locals.n = n;
}

static void locals_sync(void)
{
    if (!loc_ready) {
        int b;
        for (b = 0; b < LOC_BUCKETS; b++) loc_head[b] = -1;
        loc_ready = 1;
    }
    while (loc_n < locals.n) {
        unsigned b = loc_hash(locals.v[loc_n].name);
        if (loc_n >= loc_next.cap) {
            loc_next.cap = loc_next.cap ? loc_next.cap * 2 : 64;
            loc_next.v = xrealloc(loc_next.v, sizeof(int) * loc_next.cap);
        }
        loc_next.v[loc_n] = loc_head[b];
        loc_head[b] = loc_n++;
    }
}

static Local *find_local(const char *name)
{
    int i;
    if (loc_n != locals.n || !loc_ready) locals_sync();
    for (i = loc_head[loc_hash(name)]; i >= 0; i = loc_next.v[i])
        if (locals.v[i].frame == cur_frame && locals.v[i].name[0] == name[0] && !strcmp(locals.v[i].name, name))
            return &locals.v[i];
    return NULL;
}

static void use_slot(int slot)
{
    int i;
    slot_uses.v[slot] += loop_weight;
    slot_end.v[slot] = ++event;
    for (i = 0; i < lives.n; i++)
        if (lives.v[i].start > slot_start.v[slot]) {
            VEC_PUSH(lives.v[i].slots, slot);          /* el bucle más externo de los de después */
            break;
        }
}

static Var slot_var(int slot, int type)
{
    Var r = {V_LOCAL, 0, 0, TY_INT, 0};
    r.type = type;
    if (slot_reg.v[slot] >= 0) {
        r.kind = IS_AREG(slot_reg.v[slot]) ? V_AREG : V_REG;
        r.reg = slot_reg.v[slot];
    } else if (frameless) {
        r.kind = V_STACK;                              /* solo los parámetros llegan aquí */
        r.off = slot_off.v[slot];
    } else {
        r.off = slot_off.v[slot];
    }
    return r;
}

static Var lookup(const char *name)
{
    Var r = {V_NONE, 0, 0, TY_INT, 0};
    Local *lc = find_local(name);
    int i;
    unsigned h;
    if (lc && lc->slot < 0) {
        r.kind = V_CONST;
        r.val = lc->val;
        r.type = lc->type;
        return r;
    }
    if (lc) {
        use_slot(lc->slot);
        return slot_var(lc->slot, lc->type);
    }
    h = name_hash(name);
    if ((i = first_global_h(name, h, 1)) >= 0) {
        r.kind = V_GLOBAL;
        r.off = global_off(i);
        r.type = global_type[i];
        return r;
    }
    if ((i = first_const_h(name, h)) >= 0) {
            Const *c = &prog->consts.v[i];
            r.kind = V_CONST;
            if (!fold(c->value, &r.val)) fatal_at(c->line, c->col, "la constante %s no es un número fijo", c->name);
            r.type = c->value->kind == E_BOOL ? TY_BOOL : TY_INT;
            return r;
        }
    return r;
}

/* Un hueco nuevo; en la segunda pasada los huecos salen en el mismo orden. Uno
   opcional (opt) solo se usa si le toca registro: nunca ocupa sitio en el marco. */
static int new_slot_opt(int param_off, int opt)
{
    int slot = slot_uses.n;
    VEC_PUSH(slot_uses, 0);
    VEC_PUSH(slot_start, ++event);
    VEC_PUSH(slot_end, event);
    VEC_PUSH(slot_ptr, 0);
    if (slot >= slot_reg.n) VEC_PUSH(slot_reg, -1);
    if (param_off) {
        VEC_PUSH(slot_off, param_off);
    } else if (slot_reg.v[slot] >= 0 || opt) {
        VEC_PUSH(slot_off, 0);
    } else {
        VEC_PUSH(slot_off, frame_off(++nframe));
    }
    return slot;
}

static int new_slot(int param_off) { return new_slot_opt(param_off, 0); }

/* el tipo de lo que va en el hueco: en qué registros le conviene ir (var_regs) */
static void slot_type(int slot, int type) { slot_ptr.v[slot] = IS_OBJ(type) ? 2 : type == TY_STR; }

/* n se lee de un hueco (ver Repl) */
static int repl_var(Node *n, Var *v)
{
    int i;
    for (i = repls.n - 1; i >= 0; i--)
        if (repls.v[i].n == n) {
            Repl *r = &repls.v[i];
            if (r->need_reg && pass == 2 && slot_reg.v[r->slot] < 0) return 0;
            use_slot(r->slot);
            *v = slot_var(r->slot, r->type);
            return 1;
        }
    return 0;
}

static int is_repl(Node *n)
{
    int i;
    for (i = 0; i < repls.n; i++)
        if (repls.v[i].n == n) return 1;
    return 0;
}

static void add_repl(Node *n, int slot, int need_reg)
{
    Repl r;
    r.n = n;
    r.slot = slot;
    r.need_reg = need_reg;
    r.type = TY_INT;
    VEC_PUSH(repls, r);
}

/* --debug: una variable o parámetro de la función que se genera, con dónde está (en el marco: su desplazamiento
   sobre a5) */
static void dbg_var(const char *name, int type, int slot, int line)
{
    DbgVar d;
    if (!debug || pass != 2 || !dbg_funcs.n || slot < 0) return;
    if (!name || !*name) return;                       /* (las ocultas del compilador: sin nombre, no se enseñan) */
    d.func = dbg_funcs.n - 1;
    d.name = (char *)name;
    d.type = type;
    d.off = slot_off.v[slot];
    d.line = line;
    VEC_PUSH(dbg_vars, d);
}

static Var declare(const char *name, int type)
{
    Local lc;
    lc.name = (char *)name;
    lc.slot = new_slot(0);
    lc.type = type;
    lc.depth = depth;
    lc.frame = cur_frame;
    lc.val = 0;
    lc.ranged = 0;
    lc.entry = 0;
    lc.owned = 0;
    slot_type(lc.slot, type);
    VEC_PUSH(locals, lc);
    use_slot(lc.slot);
    dbg_var(name, type, lc.slot, cur_line);
    return slot_var(lc.slot, type);
}

static void enter_scope(void) { depth++; }

static void free_owned(int from_depth, int all_frame);

/* al salir de un bloque cayendo por el final, se liberan sus textos */
static void leave_scope(void)
{
    free_owned(depth, 0);
    depth--;
    {
        int n = locals.n;
        while (n && locals.v[n - 1].depth > depth) n--;
        locals_cut(n);
    }
}

static int list_assigns(NodeList *l, const char *name);

/* un bucle con ese cuerpo: lo que asigna deja de saberse antes de empezar (a su principio se vuelve desde el final) */
static void nn_loop(NodeList *body)
{
    int i, j;
    if (!nn_cur || nn_cur == NN_ALL) return;
    for (i = 0; i < nn_n; i++) {
        if (!(nn_cur >> i & 1)) continue;
        for (j = 0; j < locals.n; j++)
            if (locals.v[j].slot == nn_slots[i] && list_assigns(body, locals.v[j].name)) {
                nn_cur &= ~((uint64_t)1 << i);
                break;
            }
    }
}

static void enter_loop(NodeList *body)
{
    LoopLife lf;
    if (loop_weight < (1L << 20)) loop_weight *= 8;
    lf.start = ++event;
    lf.slots.v = NULL;
    lf.slots.n = lf.slots.cap = 0;
    VEC_PUSH(lives, lf);
    nn_loop(body);
}

static void leave_loop(void)
{
    LoopLife *lf = &lives.v[--lives.n];
    nlong end = ++event;
    int i;
    if (loop_weight > 1) loop_weight /= 8;
    for (i = 0; i < lf->slots.n; i++)
        if (slot_end.v[lf->slots.v[i]] < end) slot_end.v[lf->slots.v[i]] = end;
    xfree(lf->slots.v);
}

static Func *find_func(const char *name, int *idx)
{
    int i = first_func(name);
    if (i < 0) return NULL;
    if (idx) *idx = i;
    return &prog->funcs.v[i];
}

/* ---- valores conocidos al compilar ---- */
static int32_t arith(int op, int32_t a, int32_t b, Node *at)
{
    switch (op) {
    case P_PLUS: return (int32_t)((uint32_t)a + (uint32_t)b);
    case P_MINUS: return (int32_t)((uint32_t)a - (uint32_t)b);
    case P_STAR: return (int32_t)((uint32_t)a * (uint32_t)b);
    case P_SLASH:
    case P_PERCENT:
        if (!b) fatal_at(at->line, at->col, "división por cero");
        if (a == INT32_MIN && b == -1) return op == P_SLASH ? a : 0;
        return op == P_SLASH ? a / b : a % b;
    case P_AMP: return a & b;
    case P_BAR: return a | b;
    case P_CARET: return a ^ b;
    case P_SHL: return (int32_t)((uint32_t)a << (b & 31));
    case P_SHR: return a >> (b & 31);
    }
    return 0;
}

/* las partes de la expresión que ya están en una variable oculta: dónde iban y qué eran (orden.c) */
typedef struct { Node **at, *was; } Hoist;
static struct { Hoist *v; int n, cap; } hoists;
static int ord_kind(Node *e);
static void ord_begin(Node *n);
static void ord_end(int h);
static int ord_value_first(Node *v, Node *l, Node *i);
static int expr_type(Node *n);
static Local *find_local(const char *name);
static int lookup_global(const char *name);

static int find_window(const char *name);

/* Win.width, height, left, top, title, inner_left, inner_top, inner_width, inner_height: su número (0-8), o -1 */
static int window_member(Node *n)
{
    static const char *const m[] = {"width", "height", "left", "top", "title", "inner_left", "inner_top",
                                    "inner_width", "inner_height", NULL};
    int i;
    if (n->kind != E_FIELD || n->a->kind != E_VAR || find_local(n->a->name) || lookup_global(n->a->name)) return -1;
    for (i = 0; i < prog->windows.n; i++)
        if (!strcmp(prog->windows.v[i].name, n->a->name)) break;
    if (i == prog->windows.n) return -1;
    for (i = 0; m[i]; i++)
        if (!strcmp(m[i], n->name)) return i;
    return -1;
}

/* ---- @amiga struct (docs/AARCH64_LOOP.md, A6): vistas sobre memoria con la disposición del 68000 ---- */
static const char *const ascalar_names[] = {"", "Byte", "UByte", "Word", "UWord", "Long", "ULong"};

static int amiga_index(const char *name)
{
    int i;
    for (i = 0; i < prog->amiga.n; i++)
        if (!strcmp(prog->amiga.v[i].name, name)) return i;
    return -1;
}

static int ascalar(const char *name)
{
    int k;
    for (k = 1; k <= 6; k++)
        if (!strcmp(ascalar_names[k], name)) return k;
    return !strcmp(name, "Int") ? 5 : 0;
}
static int ascalar_size(int k) { return k <= 2 ? 1 : k <= 4 ? 2 : 4; }
static int ascalar_signed(int k) { return k == 1 || k == 3 || k == 5; }

/* el tipo de "Ptr name" */
static int aptr_of(const char *name, int line, int col)
{
    int i = amiga_index(name), k;
    if (i >= 0) return TY_APTR + i;
    if ((k = ascalar(name))) return TY_APTR + APTR_SCALAR + k;
    fatal_at(line, col, "Ptr %s: %s no es una @amiga struct ni Byte, UByte, Word, UWord, Long o ULong", name, name);
    return TY_INT;
}

static void amiga_lay(int si)
{
    AStruct *as = &prog->amiga.v[si];
    int i, off = 0;
    if (as->done == 2) return;
    if (as->done == 1) fatal_at(as->line, as->col, "la @amiga struct %s se contiene a sí misma", as->name);
    as->done = 1;
    for (i = 0; i < as->fields.n; i++) {
        AField *f = &as->fields.v[i];
        const char *t = f->ftype, *br = strchr(t, '[');
        int k, align;
        if (!strncmp(t, "Ptr ", 4)) {
            f->kind = AF_PTR;
            f->size = 4;
            f->target = aptr_of(t + 4, f->line, f->col);
        } else if (!strcmp(t, "BPtr")) {
            f->kind = AF_BPTR;
            f->size = 4;
        } else if (br) {
            char base[64];
            snprintf(base, sizeof base, "%.*s", (int)(br - t), t);
            if (!(k = ascalar(base))) fatal_at(f->line, f->col, "%s: una tabla es de Byte, UByte, Word, UWord, Long o ULong", f->name);
            f->kind = AF_TABLE;
            f->scalar = k;
            f->size = ascalar_size(k) * atoi(br + 1);
        } else if ((k = ascalar(t))) {
            f->kind = AF_SCALAR;
            f->scalar = k;
            f->size = ascalar_size(k);
        } else if ((k = amiga_index(t)) >= 0) {
            amiga_lay(k);
            f->kind = AF_STRUCT;
            f->target = k;
            f->size = prog->amiga.v[k].size;
        } else {
            fatal_at(f->line, f->col, "%s: el tipo %s no existe (Byte, UByte, Word, UWord, Long, ULong, Ptr T, BPtr, "
                     "una @amiga struct o una tabla como UByte[16])", f->name, t);
        }
        align = (f->kind == AF_SCALAR || f->kind == AF_TABLE) && ascalar_size(f->scalar) == 1 ? 1 : 2;
        off = (off + align - 1) / align * align;
        f->off = off;
        off += f->size;
    }
    as->size = (off + 1) / 2 * 2;
    as->done = 2;
}

static AField *amiga_field(int t, const char *name, Node *at)
{
    AStruct *as;
    int i;
    if (t >= TY_APTR + APTR_SCALAR) fatal_node(at, "un puntero a un escalar no tiene campos (.%s)", name);
    as = &prog->amiga.v[t - TY_APTR];
    for (i = 0; i < as->fields.n; i++)
        if (!strcmp(as->fields.v[i].name, name)) return &as->fields.v[i];
    fatal_node(at, "la @amiga struct %s no tiene el campo %s", as->name, name);
    return NULL;
}

/* lo que da leer el campo: un Int, o un puntero (también un struct anidado o una tabla: su dirección) */
static int amiga_field_type(AField *f)
{
    switch (f->kind) {
    case AF_PTR: return f->target;
    case AF_STRUCT: return TY_APTR + f->target;
    case AF_TABLE: return TY_APTR + APTR_SCALAR + f->scalar;
    default: return TY_INT;
    }
}

/* sizeof(S), offsetof(S, campo): constantes (0 si n no es eso) */
static int amiga_const(Node *n, nlong *v)
{
    int si;
    if (n->kind != E_CALL || (strcmp(n->name, "sizeof") && strcmp(n->name, "offsetof")) || !n->args.n ||
        n->args.v[0]->kind != E_VAR || (si = amiga_index(n->args.v[0]->name)) < 0)
        return 0;
    if (n->name[0] == 's') {
        if (n->args.n != 1) fatal_node(n, "sizeof(S) es de una @amiga struct");
        *v = prog->amiga.v[si].size;
    } else {
        if (n->args.n != 2 || n->args.v[1]->kind != E_VAR) fatal_node(n, "offsetof(S, campo)");
        *v = amiga_field(TY_APTR + si, n->args.v[1]->name, n)->off;
    }
    return 1;
}

static int fold(Node *n, nlong *v)
{
    if (n->kind == E_CALL && amiga_const(n, v)) return 1;
    nlong a, b;
    if (n->kind == E_BIN && expr_type(n) == TY_FIXED) {
        /* Fixed: solo lo que es una cuenta de enteros (Fixed + Fixed, Fixed * Int, Fixed / Int); Fixed * Fixed y
           un Int con un Fixed van por el runtime o se convierten */
        int fa = expr_type(n->a) == TY_FIXED, fb = expr_type(n->b) == TY_FIXED;
        if (n->op == P_STAR ? fa && fb : n->op == P_SLASH ? !(fa && !fb) : !(fa && fb)) return 0;
    }
    switch (n->kind) {
    case E_INT:
    case E_BOOL:
        *v = n->val;
        return 1;
    case E_VAR: {
        Local *lc = find_local(n->name);
        int i;
        if (lc) {
            /* (un Float fijo son sus bits: no es un entero con el que hacer cuentas. medio(5) con f / 2 daba 542113792) */
            if (lc->slot >= 0 || fold_literal || lc->type == TY_FLOAT || lc->type == TY_DOUBLE) return 0;
            *v = lc->val;
            return 1;
        }
        {
            unsigned h = name_hash(n->name);
            if (first_global_h(n->name, h, 1) >= 0) return 0;
            if ((i = first_const_h(n->name, h)) >= 0) return fold(prog->consts.v[i].value, v);
        }
        return 0;
    }
    case E_FIELD:
        /* Enum.MIEMBRO */
        if (n->a->kind == E_VAR && !find_local(n->a->name)) {
            int i = first_enum(n->a->name), j;
            if (i >= 0)
                    for (j = 0; j < prog->enums.v[i].names.n; j++)
                        if (!strcmp(prog->enums.v[i].names.v[j], n->name)) {
                            *v = prog->enums.v[i].vals.v[j];
                            return 1;
                        }
        }
        return 0;
    case E_NEG:
        if (!fold(n->a, &a)) return 0;
        *v = (int32_t)(0u - (uint32_t)a);
        return 1;
    case E_BNOT:
        if (!fold(n->a, &a)) return 0;
        *v = ~(int32_t)a;
        return 1;
    case E_BIN:
        if (!fold(n->a, &a) || !fold(n->b, &b)) return 0;
        if ((n->op == P_SLASH || n->op == P_PERCENT) && b == 0) return 0;   /* error al ejecutar */
        *v = arith(n->op, (int32_t)a, (int32_t)b, n);
        return 1;
    }
    return 0;
}

/* k = ±2^s con s >= 1: devuelve s; si no, 0 */
static int pow2(nlong k)
{
    uint32_t m = k < 0 ? 0u - (uint32_t)k : (uint32_t)k;
    int s = 0;
    if (m < 2 || (m & (m - 1))) return 0;
    while (m > 1) { m >>= 1; s++; }
    return s;
}

/* modo de prueba, como ./dash: DASH_TEST_AUTOCLOSE=<segundos> al compilar (el programa acaba solo; tools/emu_run.py)
   y DASH_PRINT_FLUSH=1 (cada Print sale enseguida) */
static int autoclose, print_flush;
static int auto_brk;        /* Ctrl-C en cada vuelta (brk_check) de los while que no cuentan y de los bucles con llamadas */
static int body_calls(NodeList *b);

#if defined(DASH_X64)
#include "tx64_ops.c"
#elif defined(DASH_PPC)
#include "tppc_ops.c"
#elif defined(DASH_A64)
#include "ta64_ops.c"
#else
#include "t68k_ops.c"
#endif

/* un operando que se usa sin calcular nada: una constante o una variable */
/* el tipo de una expresión que se sabe al compilar */
static int fold_type(Node *n)
{
    if (n->kind == E_BOOL) return TY_BOOL;
    if (n->kind == E_VAR) return lookup(n->name).type;   /* una constante: no cuenta como uso */
    if ((n->kind == E_BIN || n->kind == E_NEG) && expr_type(n) == TY_FIXED) return TY_FIXED;
    return TY_INT;
}

static int simple(Node *n, Var *v)
{
    nlong k;
    if (repl_var(n, v)) return 1;
    if (n->kind == E_VAR && n->op) return 0;           /* (una global que otra parte de la expresión cambia: gen_expr) */
    if (fold(n, &k)) {
        v->kind = V_CONST;
        v->val = k;
        v->type = fold_type(n);
        return 1;
    }
    if (n->kind == E_VAR) {
        *v = lookup(n->name);
        if (v->kind == V_NONE) {
            if (check_mode && check_is_poisoned(n->name)) check_quiet();
            fatal_node(n, "la variable %s no existe", n->name);
        }
        return 1;
    }
    return 0;
}

/* n, que simple() ya dio, se usa ahora, después de generar otra cosa: su vida llega hasta aquí. Si no, una
   variable nueva de lo generado entre medias (la de una función copiada en línea) podía tomar su registro y
   pisarla antes de usarla: v = v - 4 y luego "return espacios(b) - v" restaba lo que dejó la copia. */
static void keep_alive(Node *n)
{
    int i;
    Local *lc;
    for (i = repls.n - 1; i >= 0; i--)
        if (repls.v[i].n == n) {
            slot_end.v[repls.v[i].slot] = ++event;
            return;
        }
    if (n->kind == E_VAR && (lc = find_local(n->name)) != NULL && lc->slot >= 0) slot_end.v[lc->slot] = ++event;
}

static int gen_expr(Node *n);
static int gen_expr_1(Node *n);
static void gen_in(Node *n);
static Node *in_const(Node *n);
static void gen_branch(Node *n, int label, int when_true);
static void gen_block(NodeList *b);

static void need_value(Node *n, int ty)
{
    if (ty == TY_VOID) fatal_node(n, "%s no devuelve ningún valor", n->name ? n->name : "la expresión");
}

static void value(Node *n) { need_value(n, gen_expr(n)); }

/* mete en la pila el valor de n (un argumento) */
/* p.campo con p una variable que se sabe que no es nil: se puede leer sin tocar d0 (field_ea, justo antes de usarlo) */
static int field_ready(Node *n);
static void field_ea(Node *n, Var *v);

/* ¿n solo lee (variables, campos, elementos y cuentas)? Lo que se lea después no cambia por calcularlo antes */
static int only_reads(Node *n)
{
    if (!n) return 1;
    switch (n->kind) {
    case E_INT: case E_BOOL: case E_STR: case E_NIL: case E_FLOAT: case E_VAR:
        return 1;
    case E_FIELD: case E_NEG: case E_BNOT: case E_NOT: case E_NN:
        return only_reads(n->a);
    case E_INDEX: case E_BIN: case E_CMP: case E_AND: case E_OR:
        return only_reads(n->a) && only_reads(n->b);
    default:
        return 0;
    }
}

/* las operaciones que miran su segundo operando una vez y sin usar a0 antes */
static int field_op(int op) { return op == P_PLUS || op == P_MINUS || op == P_AMP || op == P_BAR; }

static void push_value(Node *n)
{
    Var v;
    if (n->kind == E_STR) {
        pea_string(n->x->str, n->x->len);
        return;
    }
    if (simple(n, &v)) {
        push_var(&v);
        return;
    }
    if (field_ready(n)) {
        field_ea(n, &v);
        push_var(&v);
        return;
    }
    value(n);
    push_d0();
}

/* ---- textos: llamadas al runtime de ./dash (dl_* en runtime/api.c) ----
   Como en el C de ./dash: una variable de texto es dueña de su texto (lo libera al salir
   de su bloque, en break, continue y return); lo que sale de +, de una interpolación o de
   una función es un temporal, que se libera en bloque al empezar cada vuelta de un bucle
   y al salir de una función (marcas). */
static int made_tmp;   /* desde la última marca, algo ha dejado temporales */

/* jsr sym con nargs argumentos ya en la pila; tmp: el resultado es un temporal nuevo */
static void rt_call(const char *sym, int nargs, int tmp)
{
    call_sym(sym, nargs);
    pop_args(nargs);
    if (tmp) made_tmp = 1;
}

/* ---- tipos sin generar código: los de las variables, y lo que devuelve una función ---- */
typedef struct { const char *name; int type; } TBind;
static struct { TBind *v; int n, cap; } tenv;   /* variables al deducir lo que devuelve una función */
static int tenv_on, tenv_base;
static int func_ret(int idx);

static int var_type(const char *name)
{
    int i;
    unsigned h;
    if (tenv_on) {
        for (i = tenv.n - 1; i >= tenv_base; i--)
            if (tenv.v[i].name[0] == name[0] && !strcmp(tenv.v[i].name, name)) return tenv.v[i].type;
    } else {
        Local *lc = find_local(name);
        if (lc) return lc->type;
    }
    h = name_hash(name);
    if ((i = first_global_h(name, h, 1)) >= 0) return global_type[i];
    if ((i = first_const_h(name, h)) >= 0) {
            Node *v = prog->consts.v[i].value;
            return v->kind == E_BOOL ? TY_BOOL : v->kind == E_STR ? TY_STR : TY_INT;
        }
    return TY_VOID;
}

static int dict_val(int t);

/* el tipo de a op b (E_BIN), con los de a y b */
static int bin_type(Node *n, int ta, int tb)
{
    if (n->op == P_PLUS && (ta == TY_STR || tb == TY_STR)) return TY_STR;
    if (n->op == P_PLUS && (IS_ARR(ta) || IS_ARR(tb)))   /* a + b de listas: lo que guarda la primera con tipo */
        return IS_ARR(ta) && ta != TY_ARR + TY_VOID ? ta : IS_ARR(tb) ? tb : ta;
    if ((ta == TY_DOUBLE || tb == TY_DOUBLE) &&
        (n->op == P_PLUS || n->op == P_MINUS || n->op == P_STAR || n->op == P_SLASH)) return TY_DOUBLE;
    if ((ta == TY_FLOAT || tb == TY_FLOAT) &&
        (n->op == P_PLUS || n->op == P_MINUS || n->op == P_STAR || n->op == P_SLASH)) return TY_FLOAT;
    if ((ta == TY_FIXED || tb == TY_FIXED) && (n->op == P_PLUS || n->op == P_MINUS || n->op == P_STAR ||
                                               n->op == P_SLASH || n->op == P_PERCENT)) return TY_FIXED;
    return TY_INT;
}

static int expr_type(Node *n)
{
    int ta, idx;
    switch (n->kind) {
    case E_NEG:
        ta = expr_type(n->a);
        return ta == TY_FLOAT || ta == TY_DOUBLE || ta == TY_FIXED ? ta : TY_INT;
    case E_INT: case E_BNOT:
        return TY_INT;
    case E_BOOL: case E_CMP: case E_NOT: case E_AND: case E_OR: case E_IN: case E_INRANGE:
        return TY_BOOL;
    case E_STR: case E_INTERP:
        return TY_STR;
    case E_FLOAT:
        return TY_FLOAT;
    case E_NIL:
        return TY_NIL;
    case E_VAR:
        return var_type(n->name);
    case E_CALL:
        if (amiga_const(n, (nlong[]){0})) return TY_INT;
        if (!strncmp(n->name, "__dash_asm", 10)) return n->name[10] ? TY_INT : TY_VOID;   /* asm (asm68k.c) */
        if (find_func(n->name, &idx)) return func_ret(idx);
        if (!strcmp(n->name, "@task_result")) return (int)n->val;   /* (task_types) */
        if (!strncmp(n->name, "@ch_", 4)) {                         /* (chan_rewrite) */
            if (!strcmp(n->name, "@ch_recv") || !strcmp(n->name, "@ch_try") || !strcmp(n->name, "@ch_got"))
                return (int)n->val;
            if (!strcmp(n->name, "@ch_close")) return TY_VOID;
            if (!strcmp(n->name, "@ch_send") || !strcmp(n->name, "@ch_next") || !strcmp(n->name, "@ch_closed"))
                return TY_BOOL;
            return TY_INT;
        }
        if (!strcmp(n->name, "Float")) return TY_FLOAT;
        if (!strcmp(n->name, "Double")) return TY_DOUBLE;
        if (!strcmp(n->name, "Fixed") || !strcmp(n->name, "fx_sqrt") || !strcmp(n->name, "fx_sin") ||
            !strcmp(n->name, "fx_cos")) return TY_FIXED;
        if (!strcmp(n->name, "Int")) return TY_INT;
        if ((idx = find_struct(n->name)) >= 0) return TY_STRUCT + idx;
        if ((idx = find_builtin(n->name)) >= 0) {
                static const int ret[] = {TY_VOID, TY_INT, TY_BOOL, TY_STR, TY_ARR + TY_STR, TY_DOUBLE};
                return ret[builtin_info[idx].ret];
            }
        return TY_VOID;
    case E_NN:
        return expr_type(n->a);
    case E_BIN: {
        /* a + b + c...: por la izquierda, sin recursión (un texto de mil trozos sumados, como los datos de las
           plantillas de Forja, agotaba la pila de dash en el Amiga); el mismo orden que antes: a, b, el b de arriba... */
        Node *spine[32], **sp = spine;
        int ns = 0, cap = 32;
        Node *m = n;
        while (m->kind == E_BIN) {
            if (ns == cap) {
                Node **bigger = xmalloc(sizeof(Node *) * (size_t)cap * 2);
                memcpy(bigger, sp, sizeof(Node *) * (size_t)cap);
                if (sp != spine) xfree(sp);
                sp = bigger;
                cap *= 2;
            }
            sp[ns++] = m;
            m = m->a;
        }
        ta = expr_type(m);
        while (ns) {
            m = sp[--ns];
            ta = bin_type(m, ta, expr_type(m->b));
        }
        if (sp != spine) xfree(sp);
        return ta;
    }
    case E_INDEX:
        ta = expr_type(n->a);
        if (ta == TY_STR) return TY_CHAR;
        if (IS_ARR(ta)) return ta == TY_ARR + TY_VOID ? TY_INT : ta - TY_ARR;
        if (IS_DICT(ta)) return dict_val(ta);
        return TY_INT;
    case E_SLICE:
        return expr_type(n->a);
    case E_ACAST:
        return aptr_of(n->name, n->line, n->col);
    case E_FIELD:
        if (window_member(n) >= 0) return window_member(n) == 4 ? TY_STR : TY_INT;
        ta = expr_type(n->a);
        if (IS_APTR(ta)) return amiga_field_type(amiga_field(ta, n->name, n));
        if (IS_STRUCT(ta)) {
            Struct *st = &prog->structs.v[ta - TY_STRUCT];
            int f = field_index(st, n->name);
            return f >= 0 ? st->fields.v[f].type : TY_VOID;
        }
        return TY_INT;
    case E_DICT:
        if (!n->args.n) return dict_type(TY_STR, TY_VOID);   /* {}: lo que se meta dirá qué guarda */
        ta = expr_type(n->args.v[1]);
        return dict_type(expr_type(n->args.v[0]) == TY_INT ? TY_INT : TY_STR, ta == TY_NIL ? TY_INT : ta);
    case E_LIST:
        if (n->x->type) return TY_ARR + n->x->type;          /* (el de su destino: un campo [Double]...) */
        if (!n->args.n) return TY_ARR + TY_VOID;       /* []: lo que se meta dirá qué guarda */
        ta = expr_type(n->args.v[0]);
        if (ta == TY_INT) {
            /* un entero entre decimales: la lista es de decimales, como en ./dash --gcc ([1, 0.5] da 1.0 0.5) */
            int i, tb;
            for (i = 1; i < n->args.n; i++)
                if ((tb = expr_type(n->args.v[i])) == TY_FLOAT || tb == TY_DOUBLE || tb == TY_FIXED) return TY_ARR + tb;
        }
        return TY_ARR + (ta == TY_NIL ? TY_INT : ta);
    case E_MCALL:
        ta = expr_type(n->a);
        if (IS_ARR(ta) && !strcmp(n->name, "pop")) return ta == TY_ARR + TY_VOID ? TY_INT : ta - TY_ARR;
        if (IS_ARR(ta) && !strcmp(n->name, "has")) return TY_BOOL;
        if (IS_DICT(ta)) {
            if (!strcmp(n->name, "get")) return dict_val(ta);
            if (!strcmp(n->name, "has")) return TY_BOOL;
            if (!strcmp(n->name, "keys")) return TY_ARR + dict_types.v[ta - TY_DICT].key;
            if (!strcmp(n->name, "copy")) return ta;
        }
        if (IS_STRUCT(ta) && prog->structs.v[ta - TY_STRUCT].iface) {
            IfaceMethod *m;
            int i;
            Struct *st = &prog->structs.v[ta - TY_STRUCT];
            for (i = 0, m = NULL; i < st->methods.n; i++)
                if (!strcmp(st->methods.v[i].name, n->name)) m = &st->methods.v[i];
            return m ? m->ret : TY_VOID;
        }
        if (IS_STRUCT(ta)) {
            char name[256];
            snprintf(name, sizeof name, "%s.%s", prog->structs.v[ta - TY_STRUCT].name, n->name);
            if (find_func(name, &idx)) return func_ret(idx);
        }
        if (ta == TY_INT && !strcmp(n->name, "abs")) return TY_INT;
        return TY_VOID;
    }
    return TY_INT;
}

/* el valor de un diccionario (uno que aún no sabe qué guarda, Int) */
static int dict_val(int t)
{
    int v = dict_types.v[t - TY_DICT].val;
    return v == TY_VOID ? TY_INT : v;
}

/* qué guarda una lista de elementos de tipo t: 0 números, 1 objetos, 2 textos (DashArray_own) */
static int elem_kind(int t)
{
    return IS_STRLIKE(t) ? 2 : IS_OBJ(t) ? 1 : 0;
}

/* lo que devuelve una función sin "-> Tipo": el tipo del primer return con valor, con las
   variables de su cuerpo deducidas por su primera asignación. Bool y un carácter salen Int,
   como en ./dash. */
static int *fret_state;   /* 0 sin calcular, 1 calculando (recursión), 2 hecho */

static int infer_on;   /* infer_params: walk_types mira también las llamadas */

/* Una llamada a una función con parámetros sin tipo: cada uno toma el tipo de lo que se le pasa, si no es un
   número (Int es lo que ya tiene). Como ./dash, manda la primera llamada. */
static void infer_calls(Node *e)
{
    int i, idx;
    Func *f;
    if (!e) return;
    infer_calls(e->a);
    infer_calls(e->b);
    infer_calls(e->x->c);
    for (i = 0; i < e->args.n; i++) infer_calls(e->args.v[i]);
    if (e->kind == E_MCALL && !strcmp(e->name, "sort") && e->args.n == 1 &&
        (e->args.v[0]->kind == E_VAR || e->args.v[0]->kind == E_FUNCREF) &&
        (f = find_func(e->args.v[0]->name, &idx)) != NULL) {
        /* l.sort(fn(a, b) -> a < b): los parámetros sin tipo son elementos de la lista (con textos, a < b
           compara los textos, no sus direcciones) */
        int t = expr_type(e->a);
        if (!IS_ARR(t) || t == TY_ARR + TY_VOID) return;
        for (i = 0; i < f->params.n && i < 2; i++)
            if (f->params.v[i].untyped && t - TY_ARR != TY_INT) {
                f->params.v[i].type = t - TY_ARR;
                f->params.v[i].untyped = 0;
            }
        return;
    }
    if (e->kind != E_CALL || !(f = find_func(e->name, &idx)) || e->args.n != f->params.n) return;
    for (i = 0; i < f->params.n; i++)
        if (f->params.v[i].untyped) {
            int t = expr_type(e->args.v[i]);
            if (t == TY_INT || t == TY_VOID || t == TY_NIL) continue;
            f->params.v[i].type = t == TY_BOOL || t == TY_CHAR ? TY_INT : t;
            f->params.v[i].untyped = 0;
        }
}

static int collect_set;   /* walk_types anota los campos a los que algo asigna (lend) */
static int collect_fn;    /* y de qué función es lo que recorre (-1: Main) */
static void add_set_field(int st, char *name);
static void collect_lent(Node *st);
static int is_lent(int obj, const char *name);

static void walk_types(NodeList *l, int *ret)
{
    int i;
    for (i = 0; i < l->n; i++) {
        Node *st = l->v[i];
        TBind b;
        b.name = st->name;
        if (collect_set && st->kind == S_STORE && st->b->kind == E_FIELD) {
            int ts = expr_type(st->b->a);
            add_set_field(IS_STRUCT(ts) ? ts - TY_STRUCT : -1, st->b->name);
        }
        if (collect_set) collect_lent(st);
        if (infer_on) {
            infer_calls(st->a);
            infer_calls(st->b);
            infer_calls(st->x->c);
        }
        switch (st->kind) {
        case S_ASSIGN:
            if (var_type(st->name) == TY_VOID) {
                b.type = expr_type(st->a);
                VEC_PUSH(tenv, b);
            }
            break;
        case S_VAR:
            b.type = st->x->type;
            VEC_PUSH(tenv, b);
            break;
        case S_FOR:
            b.type = TY_INT;
            VEC_PUSH(tenv, b);
            break;
        case S_FOREACH:
            b.type = expr_type(st->a);
            b.type = IS_ARR(b.type) ? b.type - TY_ARR : b.type == TY_STR ? TY_CHAR : TY_INT;
            VEC_PUSH(tenv, b);
            break;
        case S_RETURN:
            if (st->a && (*ret == TY_VOID || *ret == TY_NIL)) *ret = expr_type(st->a);
            break;
        case S_EXPR:
        case S_STORE: {
            /* r = [] y luego r.push(x) o r[i] = x: la lista guarda lo de x */
            Node *list = NULL, *v = NULL;
            int j;
            if (st->kind == S_EXPR && st->a->kind == E_MCALL && st->a->args.n &&
                (!strcmp(st->a->name, "push") || !strcmp(st->a->name, "insert"))) {
                list = st->a->a;
                v = st->a->args.v[st->a->args.n - 1];
            } else if (st->kind == S_STORE && st->b->kind == E_INDEX) {
                list = st->b->a;
                v = st->a;
            }
            if (list && list->kind == E_VAR)
                for (j = tenv.n - 1; j >= tenv_base; j--)
                    if (!strcmp(tenv.v[j].name, list->name)) {
                        if (tenv.v[j].type == TY_ARR + TY_VOID) tenv.v[j].type = TY_ARR + expr_type(v);
                        break;
                    }
            break;
        }
        }
        walk_types(&st->x->body, ret);
        walk_types(&st->x->els, ret);
    }
}

static int func_ret(int idx)
{
    Func *f = &prog->funcs.v[idx];
    int saved_on = tenv_on, saved_base = tenv_base, saved_n = tenv.n, i, r = TY_VOID, saved_file;
    /* (-> Array sin más: lo que guarda, del cuerpo) */
    if ((f->declared && f->ret != TY_ARR + TY_VOID) || fret_state[idx] == 2) return f->ret;
    if (fret_state[idx] == 1) return f->has_value ? TY_INT : TY_VOID;
    fret_state[idx] = 1;
    saved_file = cur_file_g;
    cur_file_g = f->file;                              /* (las globales que ve, las de su fichero) */
    tenv_on = 1;
    tenv_base = tenv.n;
    for (i = 0; i < f->params.n; i++) {
        TBind b;
        b.name = f->params.v[i].name;
        b.type = f->params.v[i].type;
        VEC_PUSH(tenv, b);
    }
    walk_types(&f->body, &r);
    tenv.n = saved_n;
    tenv_on = saved_on;
    tenv_base = saved_base;
    cur_file_g = saved_file;
    if (r == TY_BOOL || r == TY_CHAR || r == TY_NIL || (r == TY_VOID && f->has_value)) r = TY_INT;
    if (f->declared && !IS_ARR(r)) r = f->ret;
    f->ret = r;
    fret_state[idx] = 2;
    return r;
}

/* Los parámetros sin tipo, de las llamadas: Main y luego cada función con sus parámetros (dos vueltas: un
   parámetro que se acaba de saber puede pasar a otra función). Lo que devuelven las funciones se calcula
   después otra vez, ya con los tipos. */
static void infer_params(Program *p)
{
    int pass, i, j, r, *rets = xmalloc(sizeof(int) * (p->funcs.n + 1));
    for (i = 0; i < p->funcs.n; i++) rets[i] = p->funcs.v[i].ret;
    infer_on = 1;
    for (pass = 0; pass < 2; pass++) {
        int saved_base = tenv_base;
        tenv_on = 1;
        tenv_base = tenv.n;
        r = TY_VOID;
        walk_types(&p->main, &r);
        tenv.n = tenv_base;
        for (i = 0; i < p->funcs.n; i++) {
            Func *f = &p->funcs.v[i];
            if (f->native) continue;
            cur_file_g = f->file;
            for (j = 0; j < f->params.n; j++) {
                TBind b;
                b.name = f->params.v[j].name;
                b.type = f->params.v[j].type;
                VEC_PUSH(tenv, b);
            }
            r = TY_VOID;
            walk_types(&f->body, &r);
            tenv.n = tenv_base;
        }
        tenv_base = saved_base;
        tenv_on = 0;
    }
    infer_on = 0;
    cur_file_g = 0;
    for (i = 0; i < p->funcs.n; i++) {
        p->funcs.v[i].ret = rets[i];
        fret_state[i] = 0;
    }
    xfree(rets);
}

/* ¿da dbl_value(n) una caja constante (un literal o un número fijo, ya convertido al compilar)? */
static int dbl_const(Node *n)
{
    nlong k;
    if (n->kind == E_FLOAT || (n->kind == E_NEG && n->a->kind == E_FLOAT)) return 1;
    if (n->kind == E_CALL && !strcmp(n->name, "Double") && n->args.n == 1 && !find_func(n->name, NULL))
        return expr_type(n->args.v[0]) != TY_STR && dbl_const(n->args.v[0]);
    return expr_type(n) != TY_DOUBLE && fold(n, &k);
}

/* lo que deja un temporal nuevo (no lo que ya es de alguien: un literal, una variable) */
static int is_tmp_expr(Node *e)
{
    if (expr_type(e) == TY_DOUBLE && dbl_const(e)) return 0;
    return e->kind == E_BIN || e->kind == E_INTERP || e->kind == E_SLICE || e->kind == E_CALL ||
           e->kind == E_MCALL || e->kind == E_LIST || e->kind == E_DICT;
}

static int fx_borrows(Node *e);

/* ¿puede ser un temporal lo que da e? (lo que devuelve una función sin copiarlo, no) */
static int may_be_tmp(Node *e)
{
    if (!is_tmp_expr(e)) return 0;
    if (e->op || (e->kind != E_CALL && e->kind != E_MCALL) || !fx_borrows(e)) return 1;
    return e->kind == E_MCALL && e->args.n == 2 && is_tmp_expr(e->args.v[1]);   /* (d.get(k, a + b)) */
}

/* un struct nuevo (Punto(...)) o una lista literal: nace con una referencia si se asigna */
static int is_new_obj(Node *e)
{
    return (e->kind == E_LIST && e->args.n) || (e->kind == E_CALL && !find_func(e->name, NULL) &&
                                                 find_struct(e->name) >= 0);
}

/* d0 (de tipo ty) como texto: un número o un carácter pasan a un texto temporal */
static void to_str(int ty)
{
    switch (ty) {
    case TY_INT:
        /* (uno de los 16 búferes fijos de DashString_from_int: no es un temporal que haya que soltar, así que no pide
           marca de temporales; quien lo guarda lo copia, porque no es suyo) */
        push_d0();
        rt_call("_dl_str_from_int", 1, 0);
        break;
    case TY_CHAR:
        push_d0();
        rt_call("_dl_str_from_char", 1, 1);
        break;
    case TY_FLOAT:
        push_d0();
        rt_call("_dl_str_from_float", 1, 1);
        break;
    case TY_DOUBLE:
        push_d0();
        rt_call("_dl_d_str", 1, 1);
        break;
    case TY_FIXED:
        push_d0();
        rt_call("_dl_fx_str", 1, 1);
        break;
    case TY_BOOL:
        bool_to_str();
        break;
    }
}

static void str_value(Node *n)
{
    int ty = gen_expr(n);
    need_value(n, ty);
    to_str(ty);
}

/* ---- Float: el de gcc por software (fp-bit y fastfp, como ./dash); sus bits en un LONG ---- */

/* ¿Dos tipos que no tienen nada que ver? Un texto, un número, un struct, un diccionario y una lista no se mezclan, ni un
   struct con otro, ni una lista o un diccionario con otro de otra cosa. Los números entre sí valen (se convierten), y de
   lo que no se sabe bien (nil, un carácter, un puntero) no se dice nada */
static int type_class(int t)
{
    switch (t) {
    case TY_INT: case TY_BOOL: case TY_FLOAT: case TY_DOUBLE: case TY_FIXED: return 1;
    case TY_STR: return 2;
    }
    if (t < 0 || IS_APTR(t) || (t >= TY_NAMED && t < TY_ARR)) return 0;
    return IS_STRUCT(t) ? 3 : IS_DICT(t) ? 4 : IS_ARR(t) ? 5 : 0;
}

static int types_clash(int tt, int et)
{
    int a = type_class(tt), b = type_class(et);
    if (!a || !b || tt == et) return 0;
    if (a != b) return 1;
    if (a == 3) {
        /* (a una interfaz, los structs que la cumplen) */
        Struct *si = &prog->structs.v[tt - TY_STRUCT], *st = &prog->structs.v[et - TY_STRUCT];
        int i;
        if (si->iface)
            for (i = 0; i < st->ifaces.n; i++) if (!strcmp(st->ifaces.v[i], si->name)) return 0;
        return 1;
    }
    if (a == 4) return dict_types.v[tt - TY_DICT].key != dict_types.v[et - TY_DICT].key ||
                       types_clash(dict_val(tt), dict_val(et));
    if (a == 5) {
        tt -= TY_ARR;
        et -= TY_ARR;
        /* (en una lista los números van tal cual: [Float] por [Int] son otros bits) */
        if (type_class(tt) == 1 && type_class(et) == 1)
            return tt != et && !((tt == TY_INT || tt == TY_BOOL) && (et == TY_INT || et == TY_BOOL));
        return types_clash(tt, et);
    }
    return 0;
}

/* el nombre de un tipo, para los errores: String, [Int], {String: Punto} */
static const char *type_text(int t, char *b, size_t n)
{
    char e[80];
    switch (t) {
    case TY_INT: snprintf(b, n, "Int"); return b;
    case TY_BOOL: snprintf(b, n, "Bool"); return b;
    case TY_STR: snprintf(b, n, "String"); return b;
    case TY_FLOAT: snprintf(b, n, "Float"); return b;
    case TY_DOUBLE: snprintf(b, n, "Double"); return b;
    case TY_FIXED: snprintf(b, n, "Fixed"); return b;
    }
    if (IS_STRUCT(t)) snprintf(b, n, "%s", prog->structs.v[t - TY_STRUCT].name);
    else if (IS_DICT(t)) snprintf(b, n, "{%s: %s}", dict_types.v[t - TY_DICT].key == TY_INT ? "Int" : "String",
                                  type_text(dict_val(t), e, sizeof e));
    else if (IS_ARR(t)) snprintf(b, n, "[%s]", type_text(t - TY_ARR, e, sizeof e));
    else snprintf(b, n, "?");
    return b;
}

/* ¿Es un número de verdad? Int es también el tipo de lo que no se sabe (lo que sale de un Array sin decir de qué, y la
   variable que lo guarda), y un 0 vale por nil */
static int sure_number(Node *v)
{
    int idx;
    switch (v->kind) {
    case E_INT: return v->val != 0;
    case E_FLOAT: case E_BOOL: case E_CMP: case E_NOT: case E_AND: case E_OR: case E_IN: case E_INRANGE: case E_BNOT:
    case E_NEG: return 1;
    case E_BIN: return 1;
    case E_CALL: return !strcmp(v->name, "Int") || !strcmp(v->name, "Float") || !strcmp(v->name, "Double") ||
                        !strcmp(v->name, "Fixed") || (!find_func(v->name, &idx) && find_struct(v->name) < 0 &&
                        (idx = find_builtin(v->name)) >= 0 && builtin_info[idx].ret == 2);
    case E_FIELD: return 1;
    }
    return 0;
}

/* Una variable que nació vacía (x = [], d = {}) y aún no se sabe de qué es: sale como de Int */
static int maybe_empty(Node *v, int tt, int et)
{
    if (v->kind != E_VAR) return 0;
    return (IS_ARR(tt) && IS_ARR(et) && et - TY_ARR == TY_INT) || (IS_DICT(tt) && IS_DICT(et) && dict_val(et) == TY_INT &&
           dict_types.v[tt - TY_DICT].key == dict_types.v[et - TY_DICT].key);
}

/* v va a donde se espera un tt (what lo dice: "el argumento 2 de f"): error si no tiene nada que ver */
static void check_value_type(Node *v, int tt, const char *what, const char *name, int num)
{
    int et = expr_type(v);
    char a[120], b[120], donde[160];
    if (!types_clash(tt, et) || (type_class(et) == 1 && !sure_number(v)) || maybe_empty(v, tt, et)) return;
    if ((v->kind == E_LIST && IS_ARR(tt)) || (v->kind == E_DICT && IS_DICT(tt))) return;   /* (toma el tipo de su destino) */
    snprintf(donde, sizeof donde, what, name, num);
    fatal_node(v, "%s es %s y se le da %s", donde, type_text(tt, a, sizeof a), type_text(et, b, sizeof b));
}

/* d0, de tipo from, pasado a to: Int a Float (__floatsisf) o Float a Int (__fixsfsi, como C) */
static void coerce(int from, int to)
{
    if (from == TY_FIXED && to == TY_FLOAT) {
        push_d0();
        rt_call("_dl_fx_to_float", 1, 0);
    } else if (from == TY_FIXED && (to == TY_INT || to == TY_CHAR)) {
        push_d0();
        rt_call("_dl_fx_int", 1, 0);
    } else if (to == TY_FLOAT && (from == TY_INT || from == TY_CHAR || from == TY_BOOL)) {
        push_d0();
        rt_call("___floatsisf", 1, 0);
    } else if ((to == TY_INT || to == TY_CHAR) && from == TY_FLOAT) {
        push_d0();
        rt_call("___fixsfsi", 1, 0);
    }
}

/* el valor de n como Fixed: un literal, al compilar (Fixed(1.5) es 98304, como ./dash); un Int, << 16; un Float,
   * 65536 */
static void fix_value(Node *n)
{
    nlong k;
    int t;
    Node *lit = n->kind == E_NEG ? n->a : n;
    if ((lit->kind == E_FLOAT || lit->kind == E_INT) && expr_type(n) != TY_FIXED) {
        double v = lit->kind == E_FLOAT ? lit->x->dval : (double)(int32_t)lit->val;
        double r = v * 65536.0;
        nlong q = (nlong)(r < 0 ? r - 0.5 : r + 0.5);       /* (round de Python, salvo los .5 exactos) */
        if (n->kind == E_NEG) q = -q;
        if (q > 0x7FFFFFFFL) q = 0x7FFFFFFFL;
        if (q < -0x7FFFFFFFL - 1) q = -0x7FFFFFFFL - 1;
        load_imm(0, q);
        return;
    }
    if (expr_type(n) != TY_FIXED && expr_type(n) != TY_FLOAT && fold(n, &k)) {
        load_imm(0, (nlong)(int32_t)((uint32_t)k << 16));
        return;
    }
    t = gen_expr(n);
    need_value(n, t);
    if (t == TY_FIXED) return;
    if (t == TY_FLOAT) {
        push_d0();
        rt_call("_dl_fx_from_float", 1, 0);
        return;
    }
    int_to_fixed();
}

/* el valor de n como Float (un número fijo, ya convertido al compilar) */
static void float_value(Node *n)
{
    nlong k;
    int t;
    if (fold(n, &k)) {
        load_imm(0, float_bits((double)(int32_t)k));
        return;
    }
    t = gen_expr(n);
    need_value(n, t);
    coerce(t, TY_FLOAT);
}

/* ---- Double: una caja (un texto con sus 8 bytes en hexadecimal, runtime/api.c) ---- */
static void load_dbl_lit(double d)
{
    uint64_t b;
    char t[17], *p;
    int i, n = memcheck ? 16 : 8;
#ifdef DASH_A64
    int be = elf_be;
#else
    int be = 1;
#endif
    memcpy(&b, &d, 8);                                 /* (los bits, en el orden de esta máquina) */
    memset(t, 0, sizeof t);
    if (memcheck) snprintf(t, sizeof t, "%08lX%08lX", (unsigned long)(b >> 32), (unsigned long)(b & 0xFFFFFFFFu));
    else for (i = 0; i < 8; i++) t[be ? i : 7 - i] = (char)(b >> (56 - 8 * i));   /* (como dl_dbox de api.c) */
    p = xmalloc(sizeof t);                             /* (dash_lit se queda con el puntero) */
    memcpy(p, t, sizeof t);
    load_str_lit(p, n);
}

/* d0, de tipo t, como Double (una caja temporal) */
static void to_dbl(int t)
{
    if (t == TY_DOUBLE) return;
    push_d0();
    rt_call(t == TY_FLOAT ? "_dl_d_from_float" : "_dl_d_from_int", 1, 1);
}

/* ¿Lleva n un literal con decimales en sus + - * / (sin entrar en llamadas)? */
static int has_float_lit(Node *n)
{
    if (n->kind == E_FLOAT) return 1;
    if (n->kind == E_NEG) return has_float_lit(n->a);
    return n->kind == E_BIN && (n->op == P_PLUS || n->op == P_MINUS || n->op == P_STAR || n->op == P_SLASH) &&
           (has_float_lit(n->a) || has_float_lit(n->b));
}

static int args_to_stack_dbl(Node *n);
static void dbl_op_args(Node *n, int slot);
static void dbl_in_slot(Node *e);
static int is_dbl_op(Node *n);

/* el valor de n como Double; un literal o un número fijo, con todas sus cifras, al compilar */
static void dbl_value(Node *n)
{
    nlong k;
    int t;
    if (n->kind == E_FLOAT) {
        load_dbl_lit(n->x->dval);
        return;
    }
    if (n->kind == E_NEG && n->a->kind == E_FLOAT) {
        load_dbl_lit(-n->a->x->dval);
        return;
    }
    if (expr_type(n) != TY_DOUBLE && fold(n, &k)) {
        load_dbl_lit((double)(int32_t)k);
        return;
    }
    /* Como por C: donde va un Double, un literal con decimales es double y sube a double la operación en la que
       está (b * 50.0 con b Float, en floor(): el Float pasa a Double y se multiplica en double; Titán Kaizark daba
       otro número de juntas por el directo que por --gcc) */
    if (n->kind == E_BIN && expr_type(n) == TY_FLOAT && has_float_lit(n) && args_to_stack_dbl(n)) return;
    t = gen_expr(n);
    need_value(n, t);
    to_dbl(t);
}

/* Los argumentos de una llamada al runtime, calculados en orden y dejados en la pila
   como los pone C (el primero arriba). str[i]: el argumento i pasa a texto (1), Float (2) o Double (3). Sitio para
   todos primero y luego cada uno a su hueco: así se calculan de izquierda a derecha. */
static void float_value(Node *n);

static int arg_direct(Node *e, int i);   /* (t68k_opt.c) */
static int args_pushed(Node **a, int n, const char *str);

/* (5: un texto que se va a guardar y es de otro, una copia; 6: un Double) */
static void kept_value(Node *n, int how)
{
    if (how == 7) {
        dbl_in_slot(n);                                /* (7: un Double a medias, en un hueco) */
        return;
    }
    if (how == 6) dbl_value(n);
    else value(n);
    push_d0();
    rt_call("_dl_str_tmpcopy", 1, 1);
}

static void args_to_stack(Node **a, int n, const char *str)
{
    int i;
    if (n == 1) {
        if (str && str[0] == 2) float_value(a[0]);
        else if (str && str[0] == 3) dbl_value(a[0]);
        else if (str && str[0] == 4) fix_value(a[0]);
        else if (str && str[0] >= 5) kept_value(a[0], str[0]);
        else if (str && str[0]) str_value(a[0]);
        else if (arg_direct(a[0], -1)) return;
        else value(a[0]);
        push_d0();
        return;
    }
    if (args_pushed(a, n, str)) return;
    int *tys = str ? xmalloc(sizeof(int) * n) : NULL;
    reserve_args(n);
    for (i = 0; i < n; i++) {
        if (str && str[i] == 2) float_value(a[i]);
        else if (str && str[i] == 3) dbl_value(a[i]);
        else if (str && str[i] == 4) fix_value(a[i]);
        else if (str && str[i] >= 5) kept_value(a[i], str[i]);
        else if (str && str[i] == 1) {
            /* un número que pasa a texto, aún como número: se pasa después (dashweb D88) */
            tys[i] = gen_expr(a[i]);
            need_value(a[i], tys[i]);
        } else if (!(str && str[i]) && arg_direct(a[i], i)) continue;
        else value(a[i]);
        store_d0_arg(i);
    }
    /* Los números que pasan a texto, todos seguidos y tras calcular todas las partes (dashweb D88): DashString_from_int
       y los demás escriben en 16 huecos que van rotando, y una parte de después que llamara a algo con 16 números
       pasados a texto pisaba los de antes ("10: " + siete() + " " + f(10) daba "10: 2"). Aquí no hay nada entre ellos
       y la unión, y son como mucho INTERP_TANDA */
    for (i = 0; str && i < n; i++) {
        int ty = tys[i];
        if (str[i] != 1 || !(ty == TY_INT || ty == TY_CHAR || ty == TY_FLOAT || ty == TY_DOUBLE || ty == TY_FIXED ||
                             ty == TY_BOOL)) continue;
        load_arg_d0(i);
        to_str(ty);
        store_d0_arg(i);
    }
    xfree(tys);
}

/* dbl_value de un + - * / Float con un literal: los dos lados como Double y dl_d_op; 0 si no es de esos */
static int args_to_stack_dbl(Node *n)
{
    if (n->op != P_PLUS && n->op != P_MINUS && n->op != P_STAR && n->op != P_SLASH) return 0;
    dbl_op_args(n, 0);
    rt_call("_dl_d_op", 3, 1);
    return 1;
}

/* ¿Es n una cuenta que dbl_value hace con dl_d_op? */
static int is_dbl_op(Node *n)
{
    int t;
    if (n->kind != E_BIN || (n->op != P_PLUS && n->op != P_MINUS && n->op != P_STAR && n->op != P_SLASH)) return 0;
    t = expr_type(n);
    return t == TY_DOUBLE || (t == TY_FLOAT && has_float_lit(n));
}

/* ¿Deja dbl_value(e) una caja nueva, que solo ve quien la pide? (dl_d_op mira además que sea un temporal) */
static int dbl_fresh(Node *e)
{
    while (e->kind == E_NN) e = e->a;
    if (dbl_const(e)) return 0;
    if (is_dbl_op(e) || expr_type(e) != TY_DOUBLE) return 1;
    return e->kind == E_NEG || (e->kind == E_CALL && may_be_tmp(e));
}

/* Los resultados a medias (x * y en x * y + z), en uno de los DBL_SLOTS huecos de dl_d_op, sin pedir memoria: el de la
   izquierda sigue vivo mientras se calcula la derecha, así que solo si ella no llama al programa (que los usaría) */
#define DBL_SLOTS 4
static int dbl_top;                                    /* los huecos ocupados ahora */

static int dbl_slotted(Node *e, int top)
{
    int t = expr_type(e);
    return top < DBL_SLOTS && !dbl_const(e) &&
           (is_dbl_op(e) || t == TY_INT || t == TY_CHAR || t == TY_BOOL || t == TY_FLOAT);
}

/* e, en el siguiente hueco, que queda ocupado */
static void dbl_in_slot(Node *e)
{
    int k = dbl_top + 1, t;
    if (is_dbl_op(e)) {
        int h = hoists.n, l = locals.n;
        ord_begin(e);
        dbl_op_args(e, k);
        rt_call("_dl_d_op", 3, 0);
        if (hoists.n > h) {
            ord_end(h);
            locals_cut(l);
        }
    } else {
        push_word(k);
        t = gen_expr(e);
        need_value(e, t);
        push_d0();
        rt_call(t == TY_FLOAT ? "_dl_d_float_in" : "_dl_d_int_in", 2, 0);
    }
    dbl_top = k;
}

/* los dos lados de una cuenta o una comparación de Double, en la pila */
static void dbl_pair(Node *n)
{
    Node *a[2];
    char conv[2];
    int top = dbl_top, i, s = 0;
    a[0] = n->a;
    a[1] = n->b;
    for (i = 0; i < 2; i++) {
        if (dbl_slotted(a[i], top + s) && (i || ord_kind(a[1]) != 2)) {
            conv[i] = 7;
            s++;
        } else {
            conv[i] = expr_type(a[i]) == TY_DOUBLE && !dbl_const(a[i]) ? 0 : 3;
        }
    }
    args_to_stack(a, 2, conv[0] || conv[1] ? conv : NULL);
    dbl_top = top;
}

/* a, b y el número de la operación, en la pila, para dl_d_op y dl_d_assign_op. slot: el hueco del resultado, o 0. Sin
   hueco, una cuenta de dentro da su caja para el resultado: f(x) * y + z pide una, no dos */
static void dbl_op_args(Node *n, int slot)
{
    int op = n->op == P_PLUS ? 0 : n->op == P_MINUS ? 1 : n->op == P_STAR ? 2 : 3;
    load_imm(0, op | (slot ? slot << 4 : (dbl_fresh(n->a) ? 4 : 0) | (dbl_fresh(n->b) ? 8 : 0)));
    push_d0();
    dbl_pair(n);
}

/* "a#{x}b": DashString_join(n, trozos), con los trozos en un array en la pila. Con muchos trozos, los primeros se
   unen antes: DashString_from_int pasa los números a texto en 16 huecos que van rotando, y un número 17 pisaba al
   primero antes de la unión (la sonda del mapa de Forja, con 19 números, daba "41 20 -1" por "40 20 16"). Como
   ./dash --gcc, que une de 6 en 6. */
#define INTERP_TANDA 12

static void gen_interp(Node *n)
{
    int np = n->args.n, i;
    char *str;
    if (np > INTERP_TANDA) {
        Node head, rest;
        memset(&head, 0, sizeof head); head.x = &node_no_ext;
        head.kind = E_INTERP;
        head.line = n->line;
        head.col = n->col;
        head.file = n->file;
        rest = head;
        for (i = 0; i < INTERP_TANDA; i++) NL_PUSH(head.args, n->args.v[i]);
        NL_PUSH(rest.args, &head);
        for (i = INTERP_TANDA; i < np; i++) NL_PUSH(rest.args, n->args.v[i]);
        gen_interp(&rest);
        xfree(head.args.v);
        xfree(rest.args.v);
        return;
    }
    str = xmalloc(np + 1);
    for (i = 0; i < np; i++) str[i] = 1;
    args_to_stack(n->args.v, np, str);
    xfree(str);
    push_array(0, np, 0);                              /* la dirección de los trozos */
    push_word(np);
    rt_call("_dl_str_join", 2, 1);
    pop_args(np);
}

/* a + b con algún texto: DashString_concat, con un número pasado a texto */
static void gen_concat(Node *n)
{
    Node *a[2], *e, join;
    static const char str[2] = {1, 1};
    int np = 0, i;
    /* a + b + c...: una sola reserva para toda la cadena (DashString_join, como ./dash), no un texto intermedio por
       cada +; solo los + que ya dan texto (1 + 2 + "x" suma antes 1 + 2) */
    for (e = n; e->kind == E_BIN && e->op == P_PLUS && expr_type(e) == TY_STR; e = e->a) np++;
    if (np >= 2) {
        memset(&join, 0, sizeof join);
        join.kind = E_INTERP;
        join.line = n->line;
        join.col = n->col;
        join.file = n->file;
        for (i = 0; i <= np; i++) NL_PUSH(join.args, NULL);
        for (e = n, i = np; i > 0; e = e->a, i--) join.args.v[i] = e->b;
        join.args.v[0] = e;
        if (join.args.v[0]->kind == E_STR && join.args.v[0]->x->len == 0) {   /* "" + ...: el primero sobra */
            memmove(join.args.v, join.args.v + 1, sizeof(Node *) * np);
            join.args.n--;
        }
        gen_interp(&join);
        xfree(join.args.v);
        return;
    }
    a[0] = n->a;
    a[1] = n->b;
    args_to_stack(a, 2, str);
    rt_call("_dl_str_concat", 2, 1);
}

/* str_code(s, i) en línea, como _dash_str_code: un texto de Dash con su largo en la cabecera; si no, _dl_str_code */
/* el índice a d1 */
static void index_to_d1(Node *i)
{
    Var vi;
    if (simple(i, &vi)) load_var(1, &vi);
    else {
        value(i);
        move_d0_d1();
    }
}

/* Los parámetros de texto que la función no cambia: su largo, medido al entrar (plen_slot), y str_code, s[i] y
   .length solo comparan con él. Un texto no cambia y el argumento que algo podría cambiar llega copiado (lend).
   Solo en el cuerpo de la propia función (no en lo copiado en línea dentro, con otros nombres) */
static struct { const char *name; int slot, param; } plen[8];
static int n_plen, plen_depth = -1;

static int plen_slot(Node *s)
{
    int k;
    Local *lc;
    if (s->kind != E_VAR || inl_stack.n != plen_depth) return -1;
    for (k = 0; k < n_plen; k++)
        if (!strcmp(plen[k].name, s->name)) {
            lc = find_local(s->name);
            return lc && lc->slot == plen[k].param ? plen[k].slot : -1;
        }
    return -1;
}

static void str_code_inline(Node *s, Node *i)
{
    Var vs;
    int ps = plen_slot(s);
    if (ps >= 0 && simple(s, &vs)) {
        int zero = new_label(), done = new_label();
        Var vl;
        index_to_d1(i);
        keep_alive(s);
        use_slot(ps);
        vl = slot_var(ps, TY_INT);
        cmp_d1_ea(&vl);                                /* largo */
        branch(CC_CC, zero);                           /* (sin signo: también i < 0; y nil, con largo 0) */
        load_a0(&vs);
        load_byte_a0_d1();
        branch(CC_T, done);
        def_label(zero);
        zero_d0();
        def_label(done);
        return;
    }
    int slow = new_label(), zero = new_label(), done = new_label();
    if (simple(s, &vs) && vs.kind != V_CONST) {
        index_to_d1(i);
        keep_alive(s);
        load_a0(&vs);
    } else {
        value(s);
        push_d0();
        index_to_d1(i);
        pop_a0();
    }
    str_ours(slow, zero);
    cmp_d1_str_len();
    branch(CC_CC, zero);                               /* (sin signo: también i < 0) */
    load_byte_a0_d1();
    branch(CC_T, done);
    def_label(slow);
    call_a0_d1("_dl_str_code");
    branch(CC_T, done);
    def_label(zero);
    zero_d0();
    def_label(done);
}

/* s.length en línea: de la cabecera si es de Dash; si no, _dl_str_len */
static void str_len_inline(Node *s)
{
    Var vs;
    int ps = plen_slot(s);
    if (ps >= 0) {
        Var vl;
        use_slot(ps);
        vl = slot_var(ps, TY_INT);
        load_var(0, &vl);
        return;
    }
    int slow = new_label(), zero = new_label(), done = new_label();
    if (simple(s, &vs) && vs.kind != V_CONST) load_a0(&vs);
    else {
        value(s);
        move_d0_a0();
    }
    str_ours(slow, zero);
    load_str_len();
    branch(CC_T, done);
    def_label(slow);
    call_a0("_dl_str_len");
    branch(CC_T, done);
    def_label(zero);
    zero_d0();
    def_label(done);
}

/* s[i]: el byte, con signo (char en el C de ./dash) */
static int gen_str_index(Node *n)
{
    str_code_inline(n->a, n->b);
    sext_byte();
    return TY_CHAR;
}

/* s[a:b]: sin a, 0; sin b, hasta el final */
static int gen_str_slice(Node *n)
{
    Node *a[3], from, to;
    memset(&from, 0, sizeof from);
    memset(&to, 0, sizeof to);
    from.kind = to.kind = E_INT;
    from.val = 0;
    to.val = 0x7FFFFFFF;
    a[0] = n->a;
    a[1] = n->b ? n->b : &from;
    a[2] = n->x->c ? n->x->c : &to;
    args_to_stack(a, 3, NULL);
    rt_call("_dl_str_slice", 3, 1);
    return TY_STR;
}

static int gen_field(Node *n)
{
    int t = expr_type(n->a);
    if (!strcmp(n->name, "length") && t == TY_STR) {
        str_len_inline(n->a);
        return TY_INT;
    }
    if (!strcmp(n->name, "length") && (IS_ARR(t) || IS_DICT(t))) {
        args_to_stack(&n->a, 1, NULL);
        rt_call(t == TY_STR ? "_dl_str_len" : IS_DICT(t) ? "_dl_dict_length" : "_dl_arr_length", 1, 0);
        return TY_INT;
    }
    fatal_node(n, "(sin --gcc) .%s aún no está", n->name);
    return TY_VOID;
}

/* ---- listas ---- */

/* el texto de d0 como temporal, si no lo es ya (un texto que guarda una lista es suyo) */
/* un elemento para una lista de et: un Int a una lista de Float o de Double, convertido */
static void list_hint(Node *e, int t);

static void elem_value(Node *v, int et)
{
    list_hint(v, et);                                  /* ([[Double]]: la de dentro también) */
    if (et == TY_DOUBLE) dbl_value(v);
    else if (et == TY_FLOAT) float_value(v);
    else if (et == TY_FIXED) fix_value(v);
    else value(v);
}

/* una lista literal que va a un destino de tipo t ([Double]...): guarda eso, no lo de su primer elemento */
static void list_hint(Node *e, int t)
{
    if (e && e->kind == E_LIST && IS_ARR(t) && t != TY_ARR + TY_VOID && !e->x->type) node_ext(e)->type = t - TY_ARR;
}

static void str_kept(Node *e)
{
    if (may_be_tmp(e) || e->kind == E_NIL) return;
    push_d0();
    rt_call("_dl_str_tmpcopy", 1, 1);
}

/* ¿puede e, sin ser un texto recién hecho, dar un temporal de otro? Un parámetro (de quien llama), o lo que una función
   devuelve prestado de él. El runtime se queda con los temporales que recibe en [e] y {k: e}, así que va una copia */
static int others_tmp(Node *e)
{
    while (e->kind == E_NN) e = e->a;
    return e->kind == E_VAR ? find_local(e->name) != NULL :
           (e->kind == E_CALL || e->kind == E_MCALL) && !may_be_tmp(e);
}

/* [a, b, c]: fresh, con una referencia para una variable (DashArray_from_new); si no, un
   temporal (DashArray_from). Los textos y objetos pasan a ser de la lista (DashArray_own). */
static void gen_list(Node *n, int fresh)
{
    int np = n->args.n, i, kind, all_const = 1, et;
    nlong k;
    if (!np) {
        zero_d0();
        push_d0();
        rt_call("_dl_arr_create", 1, 1);
        return;
    }
    et = expr_type(n) - TY_ARR;
    kind = elem_kind(et);
    for (i = 0; i < np; i++)
        if (!fold(n->args.v[i], &k)) all_const = 0;
    if (all_const && !kind && et != TY_FLOAT && et != TY_FIXED) {
        /* los números, en los datos */
        uint32_t off = data_align();
        for (i = 0; i < np; i++) {
            fold(n->args.v[i], &k);
            data_elem(k);
        }
        push_data(off);
        push_word(np);
        rt_call(fresh ? "_dl_arr_from_new" : "_dl_arr_from", 2, !fresh);
    } else {
        char *conv = xmalloc(np + 1);
        memset(conv, et == TY_DOUBLE ? 3 : et == TY_FLOAT ? 2 : et == TY_FIXED ? 4 : 0, (unsigned)np);
        for (i = 0; i < np && kind == 2; i++) if (others_tmp(n->args.v[i])) conv[i] = et == TY_DOUBLE ? 6 : 5;
        args_to_stack(n->args.v, np, conv);
        xfree(conv);
        push_array(0, np, 0);
        push_word(np);
        rt_call(fresh ? "_dl_arr_from_new" : "_dl_arr_from", 2, !fresh);
        pop_args(np);
    }
    if (kind) {
        push_word(kind);
        push_d0();
        rt_call("_dl_arr_own", 2, 0);
    }
}

/* ---- structs ---- */

/* d0 no puede ser nil: si lo es, "Error: campo de nil (en fuente:línea)" y se acaba */
static void nil_check(void)
{
    if (memcheck) {
        /* --memcheck: avisa y sigue con una zona a cero, como ./dash --memcheck */
        push_d0();
        rt_call("_dl_mc_nn", 1, 0);
        return;
    }
    fail_if_nil(cur_file, cur_line);
}

/* el hueco de n si es una variable local (no una constante), o -1: para nonil.c */
static int nn_slot(Node *n)
{
    Local *lc;
    Var v;
    if (!nn_on || n->kind != E_VAR || repl_var(n, &v) || !(lc = find_local(n->name))) return -1;
    return lc->slot;
}

/* ¿se sabe que n no es nil? Un struct recién hecho, p! o una variable ya comprobada (self: al llamar al método) */
static int not_nil(Node *n)
{
    if (n->kind == E_VAR) return !strcmp(n->name, "self") || nn_known(nn_slot(n));
    return n->kind == E_CALL && !find_func(n->name, NULL) && find_struct(n->name) >= 0;
}

/* comprobado n (o en el camino en que no es nil) */
static void nn_checked(Node *n) { nn_learn(nn_slot(n)); }

/* lo que se sabe si e es cierta: x != nil, y lo de los dos lados de un and */
static uint64_t nn_facts(Node *e)
{
    if (!e) return 0;
    if (e->kind == E_AND) return nn_facts(e->a) | nn_facts(e->b);
    if (e->kind != E_CMP || e->op != P_NE) return 0;
    if (expr_type(e->b) == TY_NIL) return nn_bit(nn_slot(e->a), 1);
    return expr_type(e->a) == TY_NIL ? nn_bit(nn_slot(e->b), 1) : 0;
}

/* l es el principio de un bucle al que se entra saltando a su condición (cond), más abajo: allí se sabrá lo de aquí y lo
   que diga ella */
static void nn_enter(int l, Node *cond)
{
    if (nn_cur == NN_ALL) nn_lab.in[l] &= nn_last | nn_facts(cond);
}

/* n->name = un valor que no es nil (known) o que no se sabe */
static void nn_assigned(Node *n, int known)
{
    Local *lc = find_local(n->name);
    if (!lc) return;
    nn_forget(lc->slot);
    if (known) nn_learn(lc->slot);
}

/* n (un struct) en un registro, comprobado si hace falta: ptr_base dice en cuál (el de su variable, o a0) */
static int ptr_base;
static Struct *struct_ptr(Node *n, const char *field, int *off, int *ftype)
{
    int t = expr_type(n), f;
    Struct *st;
    if (!IS_STRUCT(t)) return NULL;
    st = &prog->structs.v[t - TY_STRUCT];
    f = field_index(st, field);
    if (f < 0) return NULL;
    if (n->kind == E_VAR && not_nil(n)) {
        Var v = lookup(n->name);
        ptr_base = struct_base(&v);                    /* (sin tocar d0) */
    } else {
        value(n);
        if (!not_nil(n)) {
            nil_check();
            nn_checked(n);
        }
        move_d0_a0();
        ptr_base = BASE_A0;
    }
    *off = field_off(f);
    *ftype = st->fields.v[f].type;
    return st;
}

/* ¿es weak el campo de n (p.campo)? */
static int field_weak(Node *n)
{
    int t = expr_type(n->a), f;
    if (!IS_STRUCT(t)) return 0;
    f = field_index(&prog->structs.v[t - TY_STRUCT], n->name);
    return f >= 0 && prog->structs.v[t - TY_STRUCT].fields.v[f].weak;
}

static int gen_struct_field(Node *n)
{
    int off, ft;
    if (!struct_ptr(n->a, n->name, &off, &ft)) return -1;
    load_base_off(ptr_base, off);
    if (memcheck && field_weak(n)) {
        /* --memcheck: un weak a un objeto ya liberado es un error (y nil), como _DASH_WEAK de ./dash */
        push_d0();
        rt_call("_dl_weak_check", 1, 0);
    }
    return ft;
}

static int field_ready(Node *n)
{
    int t;
    if (memcheck || debug || n->kind != E_FIELD || n->a->kind != E_VAR || n->op || n->a->op || is_repl(n)) return 0;
    t = expr_type(n->a);
    return IS_STRUCT(t) && !is_repl(n->a) && field_index(&prog->structs.v[t - TY_STRUCT], n->name) >= 0 && not_nil(n->a);
}

static void field_ea(Node *n, Var *v)
{
    int ft;
    struct_ptr(n->a, n->name, &v->off, &ft);
    v->kind = V_FIELD;
    v->reg = ptr_base;
    v->type = ft;
    v->val = 0;
}

/* p.campo = v: un número va tal cual; un texto, _dash_str_set; un objeto, _dash_obj_set */
static int gen_field_store(Node *target, Node *v)
{
    int off, ft;
    if (IS_APTR(expr_type(target->a))) {
        /* un campo de una @amiga struct: escrito con su tamaño (un puntero, comprobado: en DashOS, de 32 bits) */
        AField *f = amiga_field(expr_type(target->a), target->name, target);
        if (f->kind == AF_STRUCT || f->kind == AF_TABLE)
            fatal_node(target, "%s es un struct anidado o una tabla: se escriben sus campos", f->name);
        value(v);
        push_d0();
        value(target->a);
        move_d0_a0();
        pop_d0();
        if (f->kind == AF_PTR) amiga_check32();
        amiga_store(f->off, f->kind == AF_SCALAR ? ascalar_size(f->scalar) : 4);
        return 1;
    }
    if (!IS_STRUCT(expr_type(target->a))) return 0;
    ft = expr_type(target);
    check_value_type(v, ft, "el campo %s", target->name, 0);
    list_hint(v, ft);
    if (ft == TY_DOUBLE && v->kind != E_NIL && !field_weak(target)) {
        /* en la caja del campo, si tiene */
        int op = is_dbl_op(v), h = hoists.n, l = locals.n;
        if (op) {
            ord_begin(v);
            dbl_op_args(v, 0);
            if (hoists.n > h) {
                ord_end(h);
                locals_cut(l);
            }
        } else {
            dbl_value(v);
            push_d0();
        }
        if (!struct_ptr(target->a, target->name, &off, &ft))
            fatal_node(target, "%s no es un campo", target->name);
        push_base_addr(ptr_base, off);
        rt_call(op ? "_dl_d_set_op" : "_dl_d_set", op ? 4 : 2, 0);
        return 1;
    }
    if (ft == TY_DOUBLE) dbl_value(v);                 /* (un Int o un Float, convertido) */
    else if (ft == TY_FLOAT) float_value(v);
    else if (ft == TY_FIXED) fix_value(v);
    else value(v);
    if (target->a->kind == E_VAR && not_nil(target->a) && (field_weak(target) || !(IS_STRLIKE(ft) || IS_OBJ(ft))) &&
        struct_ptr(target->a, target->name, &off, &ft)) {
        store_base_off(ptr_base, off);                 /* (p está en un registro o va a a0: d0 sigue) */
        return 1;
    }
    push_d0();
    if (!struct_ptr(target->a, target->name, &off, &ft))
        fatal_node(target, "%s no es un campo", target->name);
    if ((IS_STRLIKE(ft) || IS_OBJ(ft)) && !field_weak(target)) {
        push_base_addr(ptr_base, off);
        rt_call(!IS_STRLIKE(ft) ? "_dl_obj_set" : may_be_tmp(v) ? "_dl_str_set" : "_dl_str_set_copy", 2, 0);
    } else {
        pop_to_base(ptr_base, off);
    }
    return 1;
}

/* Punto(a, b): los que faltan, con su valor por defecto. fresh: con una referencia para una
   variable (_dash_rc_new_obj); si no, un temporal (_dash_rc_alloc_obj). Los textos se copian
   (_dash_str_set) y los objetos ganan una referencia, como en el constructor de ./dash. */
static int gen_new(Node *n, int si, int fresh)
{
    Struct *st = &prog->structs.v[si];
    int nf = st->fields.n, i;
    Node **vals = xmalloc(sizeof(Node *) * (nf + 1)), zero;
    if (n->args.n > nf) fatal_node(n, "%s tiene %d campos y se le dan %d", st->name, nf, n->args.n);
    for (i = n->args.n; i < nf; i++)      /* solo se pueden omitir los últimos, y si tienen valor por defecto */
        if (!st->fields.v[i].init)
            fatal_node(n, "%s: falta %s (sin valor por defecto; solo se omiten los últimos campos)", st->name,
                       st->fields.v[i].name);
    memset(&zero, 0, sizeof zero); zero.x = &node_no_ext;
    zero.kind = E_INT;
    char *conv = xmalloc(nf + 1);
    for (i = 0; i < nf; i++) {
        vals[i] = i < n->args.n ? n->args.v[i] : st->fields.v[i].init ? st->fields.v[i].init : &zero;
        /* un Int a un campo Float o Double: convertido */
        conv[i] = st->fields.v[i].type == TY_FLOAT ? 2 : st->fields.v[i].type == TY_DOUBLE ? 3 :
                  st->fields.v[i].type == TY_FIXED ? 4 : 0;
        if (i < n->args.n) check_value_type(vals[i], st->fields.v[i].type, "el campo %s", st->fields.v[i].name, 0);
        list_hint(vals[i], st->fields.v[i].type);
    }
    if (nf) args_to_stack(vals, nf, conv);
    xfree(conv);
    push_label(desc_label[si]);                        /* el descriptor */
    push_word(struct_bytes(nf));                       /* el tamaño */
    rt_call(fresh ? "_dl_rc_new_obj" : "_dl_rc_alloc_obj", 2, !fresh);
    obj_begin();                                       /* el objeto nuevo, a mano mientras se llena */
    for (i = 0; i < nf; i++) {
        int ft = st->fields.v[i].type, off = field_off(i);
        if (ft == TY_STR && vals[i]->kind == E_STR) {
            /* un literal: el texto fijo de Dash (dash_lit), sin copia */
            obj_field_data(off, dash_lit(vals[i]->x->str, vals[i]->x->len));
        } else if (IS_STRLIKE(ft)) {
            obj_field_clear(off);
            push_sp_off(SLOT * (i + 1));               /* el valor (por encima, lo guardado de obj_begin) */
            push_obj_field_addr(off);
            /* un texto que no es un temporal nuevo (una variable, un parámetro) se copia */
            rt_call(may_be_tmp(vals[i]) ? "_dl_str_set" : "_dl_str_set_copy", 2, 0);
        } else {
            obj_field_from_sp(off, SLOT * (i + 1));
            if (IS_OBJ(ft) && !st->fields.v[i].weak) {
                push_obj_field(off);
                rt_call("_dl_retain", 1, 0);
            }
        }
    }
    obj_end();
    pop_args(nf);
    xfree(vals);
    return TY_STRUCT + si;
}

/* ---- préstamos: un argumento que la función llamada podría liberar mientras lo usa ----
   (un campo, una global o un elemento de lista: la función puede cambiarlo). Un texto va como
   copia temporal y un objeto con una referencia hasta que se sueltan los temporales de quien
   llama (_dash_obj_lend). Un campo que nada en el programa cambia va tal cual (dashweb D22). */
/* (de qué struct es cada uno, como ./dash: el mismo nombre en otro struct no cuenta; -1 si no se sabe, y entonces
   vale para todos) */
typedef struct { char *name; int st; } SetField;
static struct { SetField *v; int n, cap; } set_fields;   /* campos a los que algo asigna */
static int lookup_global(const char *name);

static void add_set_field(int st, char *name)
{
    int j;
    SetField sf;
    for (j = 0; j < set_fields.n; j++)
        if (set_fields.v[j].st == st && !strcmp(set_fields.v[j].name, name)) return;
    sf.name = name;
    sf.st = st;
    VEC_PUSH(set_fields, sf);
}

static int field_is_set(int st, const char *name)
{
    int j;
    for (j = 0; j < set_fields.n; j++)
        if ((set_fields.v[j].st == st || set_fields.v[j].st < 0) && !strcmp(set_fields.v[j].name, name)) return 1;
    return 0;
}

static int fx_keeps_arg(Node *a, Node *call, int pos, int idx);   /* (efectos.c) */
static int fx_lent(int idx);

/* ¿el valor de a es un objeto recién hecho que aún no es de nadie? (con op, fx_own ya lo ha sostenido) */
static int obj_is_tmp(Node *a) { return (a->kind == E_BIN || !a->op) && may_be_tmp(a); }

/* ¿tiene que ir a, el argumento pos de call (una llamada a la función idx), como una copia o con una referencia? */
static int lend_needed(Node *a, Node *call, int pos, int idx)
{
    int t = expr_type(a);
    if (!IS_STRLIKE(t) && !IS_OBJ(t)) return 0;
    while (a->kind == E_NN) a = a->a;                  /* (self de un método: comprobado) */
    if (IS_OBJ(t) && obj_is_tmp(a)) {
        /* un objeto recién hecho, aún temporal: el primero que gana una referencia lo saca de los temporales, y si la
           función lo guarda y luego lo cambia (v = p; v = otro) se liberaba con ella usándolo */
        return 1;
    }
    switch (a->kind) {
    case E_FIELD: {
        /* un campo que nada cambia vive lo que su objeto; el de una local lo sostiene ella (otro puede irse: g = nil) */
        int ts = expr_type(a->a);
        Node *o = a->a;
        while (o->kind == E_NN) o = o->a;
        if (o->kind == E_VAR && find_local(o->name) && IS_STRUCT(ts) && !field_is_set(ts - TY_STRUCT, a->name)) return 0;
        break;
    }
    case E_INDEX:
        break;
    case E_VAR:
        if (find_local(a->name) || !lookup_global(a->name)) return 0;
        break;
    case E_CALL: case E_MCALL:                         /* (lo que devuelve otra sin copiarlo) */
        if (a->op || !fx_borrows(a)) return 0;
        break;
    default:
        return 0;
    }
    return !fx_keeps_arg(a, call, pos, idx);
}

/* d0 tiene el valor de a, el argumento pos de call: si hace falta, prestado */
static void lend(Node *a, Node *call, int pos, int idx)
{
    if (!lend_needed(a, call, pos, idx)) return;
    push_d0();
    rt_call(IS_STRLIKE(expr_type(a)) ? "_dl_str_tmpcopy" : "_dl_obj_lend", 1, 1);
}

/* p.metodo(args): la función "Struct.metodo" con p (comprobado) delante */
/* el método name de la interfaz t (un Struct con iface), o NULL */
static IfaceMethod *iface_method(int t, const char *name)
{
    Struct *st;
    int i;
    if (!IS_STRUCT(t) || !(st = &prog->structs.v[t - TY_STRUCT])->iface) return NULL;
    for (i = 0; i < st->methods.n; i++)
        if (!strcmp(st->methods.v[i].name, name)) return &st->methods.v[i];
    return NULL;
}

/* o.metodo(args) con o de una interfaz: el de su struct, por la tabla de métodos de su _DashType (la cabecera del
   objeto, a -4; la tabla, a 8 del tipo), como ./dash */
static int gen_iface_call(Node *n, int t)
{
    IfaceMethod *m = iface_method(t, n->name);
    int i;
    if (!m) fatal_node(n, "%s no tiene el método %s", prog->structs.v[t - TY_STRUCT].name, n->name);
    if (n->args.n != m->nparams)
        fatal_node(n, "%s pide %d argumentos y se le dan %d", n->name, m->nparams, n->args.n);
    for (i = n->args.n - 1; i >= 0; i--) {
        value(n->args.v[i]);
        lend(n->args.v[i], n, i, -1);
        push_d0();
    }
    value(n->a);
    lend(n->a, n, 0, -1);
    if (!not_nil(n->a)) {
        nil_check();
        nn_checked(n->a);
    }
    push_d0();                                         /* self */
    call_method(m->slot, n->args.n + 1);
    pop_args(n->args.n + 1);
    forget_d0();
    if (IS_STRLIKE(m->ret) || IS_OBJ(m->ret)) made_tmp = 1;   /* lo devuelto es un temporal de aquí */
    return m->ret;
}

static int gen_method(Node *n, int t)
{
    char name[256];
    Node call, nn;
    int idx = 0, r;
    if (prog->structs.v[t - TY_STRUCT].iface) return gen_iface_call(n, t);
    snprintf(name, sizeof name, "%s.%s", prog->structs.v[t - TY_STRUCT].name, n->name);
    if (!find_func(name, &idx)) fatal_node(n, "%s no tiene el método %s", prog->structs.v[t - TY_STRUCT].name, n->name);
    memset(&call, 0, sizeof call); call.x = &node_no_ext;
    memset(&nn, 0, sizeof nn); nn.x = &node_no_ext;
    call.kind = E_CALL;
    call.line = n->line;
    call.col = n->col;
    call.name = prog->funcs.v[idx].name;
    nn.kind = E_NN;
    nn.line = n->line;
    nn.a = n->a;
    NL_PUSH(call.args, &nn);
    {
        int i;
        for (i = 0; i < n->args.n; i++) NL_PUSH(call.args, n->args.v[i]);
    }
    r = gen_expr(&call);
    xfree(call.args.v);
    return r;
}

/* ¿La lista es una variable local (en un registro o en el marco)? Entonces se puede leer en cualquier momento: nada
   de lo que se calcula entre medias la cambia (las globales sí podría cambiarlas una función) */
static int arr_local(Node *a, Var *va)
{
    if (a->kind != E_VAR || !find_local(a->name) || !simple(a, va)) return 0;
    return va->kind == V_REG || va->kind == V_LOCAL || va->kind == V_AREG;
}

/* a[i] de una lista, en línea (como DashArray_get: nil o un índice fuera de rango dan 0; data en 0(a), length
   en 4(a)): lo que gcc hace con el camino por C, en vez de llamar a dl_arr_get con los argumentos en la pila */
static int gen_arr_index(Node *n)
{
    int t = expr_type(n->a);
    Var va;
    Var vi;
    if (arr_local(n->a, &va)) {
        /* la lista es una variable local: el índice primero y la lista directa a a0, sin pasar por la pila */
        value(n->b);
        keep_alive(n->a);
        load_a0(&va);
    } else if (n->a->kind == E_VAR && simple(n->b, &vi) && simple(n->a, &va) && va.kind == V_GLOBAL) {
        /* una lista global con un índice que no llama a nada (no la puede cambiar): igual, sin la pila */
        value(n->b);
        load_a0(&va);
    } else if (field_ready(n->a) && only_reads(n->b)) {
        value(n->b);
        field_ea(n->a, &va);
        load_a0(&va);
    } else if (simple(n->b, &vi)) {
        value(n->a);
        move_d0_a0();
        simple(n->b, &vi);
        load_var(0, &vi);
        keep_alive(n->b);
    } else {
        value(n->a);
        push_d0();
        value(n->b);
        pop_a0();
    }
    arr_get();
    return t == TY_ARR + TY_VOID ? TY_INT : t - TY_ARR;
}

static int gen_arr_slice(Node *n)
{
    Node *a[3], from, to;
    memset(&from, 0, sizeof from);
    memset(&to, 0, sizeof to);
    from.kind = to.kind = E_INT;
    to.val = 0x7FFFFFFF;
    a[0] = n->a;
    a[1] = n->b ? n->b : &from;
    a[2] = n->x->c ? n->x->c : &to;
    args_to_stack(a, 3, NULL);
    rt_call("_dl_arr_slice", 3, 1);
    return expr_type(n->a);
}

/* Una lista que aún no sabe qué guarda ([]) lo aprende con lo primero que se le mete */
static int learn_elem(Node *list, Node *v)
{
    int t = expr_type(list), et = expr_type(v);
    if (t == TY_ARR + TY_VOID && list->kind == E_VAR) {
        Local *lc = find_local(list->name);
        if (lc && et != TY_NIL && et != TY_VOID) lc->type = TY_ARR + et;
        return et;
    }
    return t - TY_ARR;
}

static void value_first(Node **a, int na, int et, int kind);

/* lista.metodo(args): push, insert, pop, remove, clear */
static int gen_list_method(Node *n)
{
    int t = expr_type(n->a), et, kind, first;
    Node *a[3];
    if (!strcmp(n->name, "push") || !strcmp(n->name, "insert")) {
        int na = !strcmp(n->name, "push") ? 1 : 2;
        if (n->args.n != na) fatal_node(n, "%s pide %d argumentos", n->name, na);
        et = learn_elem(n->a, n->args.v[na - 1]);
        kind = elem_kind(et);
        a[0] = n->a;
        a[1] = n->args.v[0];
        if (na == 2) a[2] = n->args.v[1];
        first = n->op || ord_value_first(a[na], a[0], na == 2 ? a[1] : NULL);
        if (first) {
            value_first(a, na + 1, et, kind);
        } else if (kind == 2) {
            /* el último, como temporal */
            int i;
            reserve_args(na + 1);
            for (i = 0; i <= na; i++) {
                if (i == na) elem_value(a[i], et);
                else value(a[i]);
                if (i == na) str_kept(a[i]);
                store_d0_arg(i);
            }
        } else {
            char conv[3] = {0, 0, 0};
            conv[na] = et == TY_FLOAT ? 2 : et == TY_FIXED ? 4 : 0;
            list_hint(a[na], et);
            args_to_stack(a, na + 1, conv);
        }
        {
            /* (el nombre se guarda en la reubicación: tiene que ser fijo) */
            static const char *const push_sym[] = {"_dl_arr_push", "_dl_arr_push_obj", "_dl_arr_push_str"};
            static const char *const insert_sym[] = {"_dl_arr_insert", "_dl_arr_insert_obj", "_dl_arr_insert_str"};
            rt_call((na == 1 ? push_sym : insert_sym)[kind], na + 1, 0);
        }
        if (first) pop_args(1);
        return TY_VOID;
    }
    if (!strcmp(n->name, "sort")) {
        /* l.sort(f): f(a, b) -> Bool (a va antes que b) o -> Int (negativo si a va antes), como ./dash */
        Node *f = n->args.n == 1 ? n->args.v[0] : NULL;
        int fi, boolean = 0;
        Func *fn;
        if (!f) fatal_node(n, "sort pide 1 argumento (la función que compara)");
        if (f->kind == E_FUNCREF && (fn = find_func(f->name, &fi)) != NULL)
            boolean = fn->boolret || (fn->declared && fn->ret == TY_BOOL);
        load_imm(0, boolean);
        push_d0();
        a[0] = n->a;
        a[1] = f;
        args_to_stack(a, 2, NULL);
        rt_call("_dl_arr_sort", 3, 0);
        return TY_VOID;
    }
    if (!strcmp(n->name, "pop")) {
        et = t == TY_ARR + TY_VOID ? TY_INT : t - TY_ARR;
        kind = elem_kind(et);
        args_to_stack(&n->a, 1, NULL);
        rt_call(kind == 2 ? "_dl_arr_pop_str" : kind == 1 ? "_dl_arr_pop_obj" : "_dl_arr_pop", 1, kind != 0);
        return et;
    }
    if (!strcmp(n->name, "remove")) {
        a[0] = n->a;
        if (n->args.n != 1) fatal_node(n, "remove pide 1 argumento");
        a[1] = n->args.v[0];
        args_to_stack(a, 2, NULL);
        rt_call("_dl_arr_remove", 2, 0);
        return TY_VOID;
    }
    if (!strcmp(n->name, "clear")) {
        args_to_stack(&n->a, 1, NULL);
        rt_call("_dl_arr_clear", 1, 0);
        return TY_VOID;
    }
    if (!strcmp(n->name, "has")) {
        /* l.has(x): x in l (lo pidió Forja) */
        Node *c;
        if (n->args.n != 1) fatal_node(n, "has pide 1 argumento");
        c = node_alloc();
        *c = *n;
        c->kind = E_IN;
        c->name = NULL;
        c->a = n->args.v[0];
        c->b = n->a;
        memset(&c->args, 0, sizeof c->args);
        value(c);
        return TY_BOOL;
    }
    fatal_node(n, "(sin --gcc) .%s aún no está", n->name);
    return TY_VOID;
}

/* ---- diccionarios ---- */
static int expr_type(Node *n);

/* {k: v, ...}: DashDict_from(kind, n, claves, valores) (o fromi con claves Int); {} es DashDict_new(0) */
static int gen_dict(Node *n)
{
    int t = expr_type(n), np = n->args.n / 2, i, kind, ikeys;
    Node **keys, **vals;
    if (!np) {
        zero_d0();
        push_d0();
        rt_call("_dl_dict_new", 1, 1);
        return t;
    }
    kind = elem_kind(dict_val(t));
    ikeys = dict_types.v[t - TY_DICT].key == TY_INT;
    keys = xmalloc(sizeof(Node *) * np);
    vals = xmalloc(sizeof(Node *) * np);
    for (i = 0; i < np; i++) {
        keys[i] = n->args.v[2 * i];
        vals[i] = n->args.v[2 * i + 1];
    }
    /* los valores y luego las claves, cada lista en su array de la pila */
    if (kind == 2) {
        char *conv = xmalloc(np + 1);
        int dbl = dict_val(t) == TY_DOUBLE, any = dbl;
        for (i = 0; i < np; i++) {
            conv[i] = others_tmp(vals[i]) ? 5 + dbl : dbl ? 3 : 0;
            any |= conv[i];
        }
        args_to_stack(vals, np, any ? conv : NULL);
        xfree(conv);
    } else {
        args_to_stack(vals, np, NULL);
    }
    if (np == 1) {
        /* (con uno solo, args_to_stack lo mete con push: igual vale como array) */
    }
    args_to_stack(keys, np, NULL);
    push_array(SLOT * np, np, 0);                      /* los valores */
    push_array(SLOT, np, ikeys);                       /* las claves: justo encima (de Int: LONG) */
    push_word(np);
    push_word(kind);
    rt_call(ikeys ? "_dl_dict_fromi" : "_dl_dict_from", 4, 1);
    pop_args(2 * np);
    xfree(keys);
    xfree(vals);
    return t;
}

static int dict_ikeys(int t) { return dict_types.v[t - TY_DICT].key == TY_INT; }

/* una clave literal de un diccionario de textos: su hash (el _dash_dict_hash del runtime), en la pila antes que los
   argumentos (va el último): dl_dict_*_h no lo calcula en cada llamada */
static int push_key_hash(int t, Node *k)
{
    uint32_t h = 5381;
    int i;
    if (dict_ikeys(t) || k->kind != E_STR || (int)strlen(k->x->str) != k->x->len) return 0;
    for (i = 0; i < k->x->len; i++) h = (h << 5) + h + (unsigned char)k->x->str[i];
    push_long(h);
    return 1;
}

/* d[k] */
/* for k in d.keys() por la tabla (gen_keys_loop): d[k] dentro es el valor de la misma casilla, sin buscar la
   clave. Solo si d es una variable que el cuerpo no pasa a nada (ni llamadas ni métodos: nada le puede meter
   claves, que moverían la tabla) y k no se reasigna */
typedef struct { const char *d, *k; int d_local, k_slot, depth, dict_slot, idx_slot; } KLoop;
static struct { KLoop *v; int n, cap; } kloops;

static int dict_passed(Node *e, const char *d)
{
    int i;
    if (!e) return 0;
    if (e->kind == E_CALL || e->kind == E_MCALL || e->kind == S_ASSIGN || e->kind == S_STORE || e->kind == S_RETURN ||
        e->kind == E_LIST || e->kind == E_DICT) {
        /* d como argumento, receptor de un método (salvo leer), valor asignado o devuelto */
        if (e->kind == E_MCALL && e->a && e->a->kind == E_VAR && !strcmp(e->a->name, d) &&
            strcmp(e->name, "has") && strcmp(e->name, "get") && strcmp(e->name, "keys") && strcmp(e->name, "length"))
            return 1;
        for (i = 0; i < e->args.n; i++)
            if (e->args.v[i]->kind == E_VAR && !strcmp(e->args.v[i]->name, d)) return 1;
        if ((e->kind == S_ASSIGN || e->kind == S_RETURN) && e->a && e->a->kind == E_VAR && !strcmp(e->a->name, d))
            return 1;
        if (e->kind == S_STORE && e->a && e->a->kind == E_VAR && !strcmp(e->a->name, d)) return 1;
    }
    if (dict_passed(e->a, d) || dict_passed(e->b, d) || dict_passed(e->x->c, d)) return 1;
    for (i = 0; i < e->args.n; i++)
        if (dict_passed(e->args.v[i], d)) return 1;
    for (i = 0; i < e->x->body.n; i++)
        if (dict_passed(e->x->body.v[i], d)) return 1;
    for (i = 0; i < e->x->els.n; i++)
        if (dict_passed(e->x->els.v[i], d)) return 1;
    return 0;
}

/* ¿d[k] de un for k in d.keys() que se está recorriendo? Su KLoop, o NULL */
static KLoop *kloop_of(Node *d, Node *k)
{
    int i;
    Local *ld, *lk;
    if (d->kind != E_VAR || k->kind != E_VAR) return NULL;
    for (i = kloops.n - 1; i >= 0; i--) {
        KLoop *kl = &kloops.v[i];
        if (kl->depth != inl_stack.n || strcmp(kl->d, d->name) || strcmp(kl->k, k->name)) continue;
        ld = find_local(d->name);
        lk = find_local(k->name);
        if (!ld || ld->slot != kl->d_local || !lk || lk->slot != kl->k_slot) return NULL;
        return kl;
    }
    return NULL;
}

static int gen_dict_get(Node *n)
{
    Node *a[2];
    int t = expr_type(n->a);
    KLoop *kl = kloop_of(n->a, n->b);
    int slow = -1, done = -1;
    if (kl && !dict_ikeys(t)) {
        /* solo si la casilla aún guarda k (i < cap y keys[i] == k): el cuerpo puede cambiar el diccionario por
           otro nombre (un alias, un campo, una global) y moverlo o quitarle claves; si no, la búsqueda */
        Var vd, vi, vk;
        slow = new_label();
        done = new_label();
        use_slot(kl->dict_slot);
        vd = slot_var(kl->dict_slot, t);
        load_a0(&vd);
        use_slot(kl->idx_slot);
        vi = slot_var(kl->idx_slot, TY_INT);
        load_var(0, &vi);
        dict_slot(slow);
        use_slot(kl->k_slot);
        vk = slot_var(kl->k_slot, TY_STR);
        move_ea_d1(&vk);
        dict_slot_key(slow);
        dict_slot_val();
        branch(CC_T, done);
        def_label(slow);
    }
    a[0] = n->a;
    a[1] = n->b;
    if (push_key_hash(t, n->b)) {
        args_to_stack(a, 2, NULL);
        rt_call("_dl_dict_get_h", 3, 0);
        if (done >= 0) def_label(done);
        return dict_val(t);
    }
    args_to_stack(a, 2, NULL);
    rt_call(dict_ikeys(t) ? "_dl_dict_geti" : "_dl_dict_get", 2, 0);
    if (done >= 0) def_label(done);
    return dict_val(t);
}

/* Un diccionario que aún no sabe qué guarda ({}) lo aprende con lo primero que se le mete */
static int learn_val(Node *d, Node *k, Node *v)
{
    int t = expr_type(d), vt = expr_type(v);
    if (dict_types.v[t - TY_DICT].val == TY_VOID && d->kind == E_VAR) {
        Local *lc = find_local(d->name);
        if (lc && vt != TY_NIL && vt != TY_VOID)
            lc->type = dict_type(expr_type(k) == TY_INT ? TY_INT : TY_STR, vt);
        return vt;
    }
    return dict_val(t);
}

/* d[k] = v: un texto va como temporal (_str_kept de ./dash), un objeto gana una referencia */
static void gen_dict_set(Node *target, Node *v, int first)
{
    int t = expr_type(target->a), vt = learn_val(target->a, target->b, v), kind = elem_kind(vt), i, ik;
    static const char *const sym[2][3] = {{"_dl_dict_set", "_dl_dict_set_obj", "_dl_dict_set_str"},
                                          {"_dl_dict_seti", "_dl_dict_set_obji", "_dl_dict_set_stri"}};
    Node *a[3];
    t = expr_type(target->a);
    ik = dict_ikeys(t);
    a[0] = target->a;
    a[1] = target->b;
    a[2] = v;
    if (first || ord_value_first(v, a[0], a[1])) {
        value_first(a, 3, vt, kind);
        rt_call(sym[ik][kind], 3, 0);
        pop_args(1);
        return;
    }
    reserve_args(3);
    for (i = 0; i < 3; i++) {
        if (i == 2) elem_value(a[i], vt);
        else value(a[i]);
        if (i == 2 && kind == 2) str_kept(v);
        store_d0_arg(i);
    }
    rt_call(sym[ik][kind], 3, 0);
}

/* d.has(k), d.remove(k), d.get(k, defecto), d.keys(), d.clear() */
static int gen_dict_method(Node *n)
{
    int t = expr_type(n->a), ik = dict_ikeys(t);
    Node *a[3];
    int na = n->args.n, vt = dict_val(t);
    char conv[3] = {0, 0, 0};
    conv[2] = vt == TY_FLOAT ? 2 : vt == TY_DOUBLE ? 3 : vt == TY_FIXED ? 4 : 0;   /* el defecto, como los valores */
    a[0] = n->a;
    if (na >= 1) a[1] = n->args.v[0];
    if (na >= 2) a[2] = n->args.v[1];
    if (!strcmp(n->name, "has") && na == 1 && push_key_hash(t, a[1])) {
        args_to_stack(a, 2, NULL);
        rt_call("_dl_dict_has_h", 3, 0);
        return TY_BOOL;
    }
    if (!strcmp(n->name, "get") && na == 2 && push_key_hash(t, a[1])) {
        args_to_stack(a, 3, conv[2] ? conv : NULL);
        rt_call("_dl_dict_get_or_h", 4, 0);
        return dict_val(t);
    }
    if (!strcmp(n->name, "has") && na == 1) {
        args_to_stack(a, 2, NULL);
        rt_call(ik ? "_dl_dict_hasi" : "_dl_dict_has", 2, 0);
        return TY_BOOL;
    }
    if (!strcmp(n->name, "remove") && na == 1) {
        args_to_stack(a, 2, NULL);
        rt_call(ik ? "_dl_dict_removei" : "_dl_dict_remove", 2, 0);
        return TY_VOID;
    }
    if (!strcmp(n->name, "get") && na == 2) {
        args_to_stack(a, 3, conv[2] ? conv : NULL);
        rt_call(ik ? "_dl_dict_get_ori" : "_dl_dict_get_or", 3, 0);
        return dict_val(t);
    }
    if (!strcmp(n->name, "keys") && na == 0) {
        args_to_stack(a, 1, NULL);
        rt_call("_dl_dict_keys", 1, 1);
        return TY_ARR + dict_types.v[t - TY_DICT].key;
    }
    if (!strcmp(n->name, "copy") && na == 0) {
        args_to_stack(a, 1, NULL);
        rt_call("_dl_dict_copy", 1, 1);
        return t;
    }
    if (!strcmp(n->name, "clear") && na == 0) {
        args_to_stack(a, 1, NULL);
        rt_call("_dl_dict_clear", 1, 0);
        return TY_VOID;
    }
    fatal_node(n, "un diccionario no tiene .%s con %d argumentos", n->name, na);
    return TY_VOID;
}

/* a[i] = v */
/* l[i] = f(), d[k] = f(), l.push(f()), con una f que puede cambiar dónde va (op, de fx_risks; ord_value_first): primero
   el valor, y luego se busca la lista. Quedan en la pila los na argumentos (el último, el valor) y, detrás, el hueco del valor */
static void value_first(Node **a, int na, int et, int kind)
{
    int i;
    elem_value(a[na - 1], et);
    if (kind == 2) str_kept(a[na - 1]);
    push_d0();
    reserve_args(na);
    for (i = 0; i < na - 1; i++) {
        value(a[i]);
        store_d0_arg(i);
    }
    load_arg_d0(na);
    store_d0_arg(na - 1);
}

static void gen_arr_store(Node *target, Node *v, int first)
{
    int et = learn_elem(target->a, v), kind = elem_kind(et), i;
    Node *a[3];
    Var va, vi;
    a[0] = target->a;
    a[1] = target->b;
    a[2] = v;
    if (first || ord_value_first(v, a[0], a[1])) {
        value_first(a, 3, et, kind);
        rt_call(kind == 2 ? "_dl_arr_set_str" : kind == 1 ? "_dl_arr_set_obj" : "_dl_arr_set", 3, 0);
        pop_args(1);
        return;
    }
    if (kind == 0 && arr_local(a[0], &va)) {
        /* la lista es una variable local: el índice a d1 (simple, o por la pila si no), el valor a d0 y la lista a a0 */
        if (simple(a[1], &vi) && (vi.kind == V_CONST || vi.type == TY_INT || vi.type == TY_CHAR)) {
            elem_value(a[2], et);
            keep_alive(a[1]);
            load_var(1, &vi);                          /* move.l i,d1 */
        } else {
            value(a[1]);
            push_d0();
            elem_value(a[2], et);
            pop_d1();
        }
        keep_alive(a[0]);
        load_a0(&va);
        arr_put();
        return;
    }
    if (kind == 0) {
        /* una lista de valores (no textos ni objetos, que llevan cuenta de referencias): en línea, como
           DashArray_set (nil o un índice fuera de rango no hacen nada) */
        reserve2();
        value(a[0]);
        store_d0_arg(0);
        value(a[1]);
        store_d0_arg(1);
        elem_value(a[2], et);
        pop_a0();
        pop_d1();
        arr_put();
        return;
    }
    reserve_args(3);
    for (i = 0; i < 3; i++) {
        if (i == 2) elem_value(a[i], et);
        else value(a[i]);
        if (i == 2 && kind == 2) str_kept(v);
        store_d0_arg(i);
    }
    rt_call(kind == 2 ? "_dl_arr_set_str" : kind == 1 ? "_dl_arr_set_obj" : "_dl_arr_set", 3, 0);
}

/* Libera los textos de las variables de la función o copia actual con profundidad
   >= from_depth (all_frame: todas las de la función o copia) */
static void free_owned(int from_depth, int all_frame)
{
    int i;
    for (i = locals.n - 1; i >= 0; i--) {
        Local *lc = &locals.v[i];
        Var v;
        if (!lc->owned || lc->frame != cur_frame || (!all_frame && lc->depth < from_depth)) continue;
        use_slot(lc->slot);
        v = slot_var(lc->slot, lc->type);
        push_ea(&v);
        rt_call(lc->owned == 2 ? "_dl_release" : "_dl_str_free", 1, 0);
    }
}

static int has_owned(int from_depth, int all_frame)
{
    int i;
    for (i = 0; i < locals.n; i++)
        if (locals.v[i].owned && locals.v[i].frame == cur_frame && (all_frame || locals.v[i].depth >= from_depth))
            return 1;
    return 0;
}

/* ---- marcas de temporales: en la pila mientras dura el bucle o la función ----
   En la primera pasada se ponen todas y se apunta si hacía falta cada una (si algo dejó
   temporales); en la segunda solo van las que hacían falta. */
typedef struct { int idx, on, saved, sp; } MarkScope;
static struct { int *v; int n, cap; } mark_need;
static int mark_seq;

static MarkScope mark_begin(void)
{
    MarkScope m;
    m.idx = mark_seq++;
    if (pass == 1) {
        if (m.idx >= mark_need.n) VEC_PUSH(mark_need, 0);
        mark_need.v[m.idx] = 0;
    }
    m.on = pass == 1 || (m.idx < mark_need.n && mark_need.v[m.idx]);
    m.saved = made_tmp;
    made_tmp = 0;
    if (m.on) {
        call_sym("_dl_tmp_mark", 0);
        push_d0();
    }
    m.sp = sp_depth;
    return m;
}

static void mark_release(MarkScope *m)
{
    int skip;
    if (!m->on) return;
    skip = new_label();
    tmp_newer(sp_depth - m->sp, skip);
    push_sp_off(sp_depth - m->sp);                     /* la marca */
    rt_call("_dl_tmp_release", 1, 0);
    def_label(skip);
}

/* al acabar: fuera los temporales y la marca */
static void mark_end(MarkScope *m)
{
    if (pass == 1) mark_need.v[m->idx] = made_tmp;
    made_tmp = m->saved;
    if (!m->on) return;
    mark_release(m);
    pop_args(1);
}

#if defined(DASH_X64)
#include "tx64_arith.c"
#elif defined(DASH_PPC)
#include "tppc_arith.c"
#elif defined(DASH_A64)
#include "ta64_arith.c"
#else
#include "t68k_arith.c"
#endif

static int commutative(int op)
{
    return op == P_PLUS || op == P_STAR || op == P_AMP || op == P_BAR || op == P_CARET;
}

static NodeList *cur_body(void);
static nlong step_of(Node *s, const char *v);

/* Una variable que solo se asigna con valores fijos o sumándole algo positivo nunca
   baja del menor de esos valores (como gcc, se da por hecho que no se desborda) */
static int monotone(NodeList *l, const char *name, nlong *lo)
{
    int i;
    nlong k;
    for (i = 0; i < l->n; i++) {
        Node *s = l->v[i];
        if ((s->kind == S_ASSIGN || s->kind == S_VAR || s->kind == S_FOR) && !strcmp(s->name, name)) {
            if (s->kind == S_FOR) return 0;
            if (fold(s->a, &k)) {
                if (k < *lo) *lo = k;
            } else if (step_of(s, name) <= 0) {
                return 0;
            }
        }
        if (!monotone(&s->x->body, name, lo) || !monotone(&s->x->els, name, lo)) return 0;
    }
    return 1;
}

/* entre qué valores está n, si se sabe */
static int var_range(Node *n, nlong *lo, nlong *hi)
{
    Local *lc;
    int idx, i;
    if (fold(n, lo)) {
        *hi = *lo;
        return 1;
    }
    if (n->kind == E_BIN && (n->op == P_PLUS || n->op == P_MINUS) && expr_type(n) == TY_INT) {
        /* x + k, x - k y k + x: el rango de x, movido (si sigue dentro de 32 bits) */
        nlong k, a, b;
        long long l2, h2;
        if (fold(n->b, &k) && var_range(n->a, &a, &b)) {
            if (n->op == P_MINUS) k = -k;
        } else if (n->op == P_PLUS && fold(n->a, &k) && var_range(n->b, &a, &b)) {
        } else return 0;
        l2 = (long long)a + k;
        h2 = (long long)b + k;
        if (l2 < INT32_MIN || h2 > INT32_MAX || b == INT32_MAX) return 0;
        *lo = (nlong)l2;
        *hi = (nlong)h2;
        return 1;
    }
    if (n->kind != E_VAR || !(lc = find_local(n->name)) || lc->slot < 0) return 0;
    if (lc->ranged) {
        *lo = lc->lo;
        *hi = lc->hi;
        return 1;
    }
    /* un parámetro empieza con un valor que no se sabe */
    idx = inl_stack.v[inl_stack.n - 1];
    if (idx >= 0)
        for (i = 0; i < prog->funcs.v[idx].params.n; i++)
            if (!strcmp(prog->funcs.v[idx].params.v[i].name, n->name)) return 0;
    *lo = INT32_MAX;
    if (!monotone(cur_body(), n->name, lo) || *lo == INT32_MAX) return 0;
    *hi = INT32_MAX;
    return 1;
}

#if defined(DASH_X64)
#include "tx64_opt.c"
#elif defined(DASH_PPC)
#include "tppc_opt.c"
#elif defined(DASH_A64)
#include "ta64_opt.c"
#else
#include "t68k_opt.c"
#endif

static void gen_binary(Node *n)
{
    Var v;
    Node *x;
    nlong k;
    if (gen_ranged(n)) return;
    if (n->op == P_STAR && n->a->kind == E_VAR && n->b->kind == E_VAR && !strcmp(n->a->name, n->b->name) &&
        !fold(n->a, &k)) {
        value(n->a);                                   /* x * x */
        lookup(n->a->name);                            /* cuenta el segundo uso */
        square_d0();
    } else if ((n->op == P_AMP || n->op == P_BAR) && fold(n->b, &k) && k >= -128 && k <= 127 &&
               n->a->kind == E_VAR && simple(n->a, &v) && v.kind != V_CONST) {
        load_imm(0, k);                                /* x & 1: moveq #1,d0; and.l x,d0 */
        if (n->op == P_AMP) and_ea(&v);
        else or_ea(&v);
    } else if (n->op == P_STAR && (fold(n->b, &k) ? (x = n->a) : fold(n->a, &k) ? (x = n->b) : NULL) &&
               x->kind == E_VAR && simple(x, &v) && v.kind == V_REG) {
        load_var(0, &v);                               /* x * k con x en un registro */
        mul_const(k, v.reg);
    } else if (commutative(n->op) && fold(n->a, &k) && !fold(n->b, &k)) {
        simple(n->a, &v);                              /* 3 * x es x * 3 */
        value(n->b);
        bin_ea(n->op, &v);
    } else if (simple(n->b, &v)) {
        value(n->a);
        keep_alive(n->b);
        bin_ea(n->op, &v);
    } else if (field_op(n->op) && field_ready(n->b)) {
        value(n->a);
        field_ea(n->b, &v);
        bin_ea(n->op, &v);
    } else if (field_op(n->op) && commutative(n->op) && field_ready(n->a) && only_reads(n->b)) {
        value(n->b);
        field_ea(n->a, &v);
        bin_ea(n->op, &v);
    } else if (commutative(n->op) && simple(n->a, &v)) {
        value(n->b);
        keep_alive(n->a);
        bin_ea(n->op, &v);
    } else {
        Var d1 = {V_REG, 0, 1, TY_INT, 0};
        value(n->a);
        push_d0();
        value(n->b);
        if (bin_pop(n->op)) return;
        move_d0_d1();
        pop_d0();
        bin_ea(n->op, &d1);
    }
}

static int cmp_cc(int op)
{
    switch (op) {
    case P_EQ: return CC_EQ;
    case P_NE: return CC_NE;
    case P_LT: return CC_LT;
    case P_LE: return CC_LE;
    case P_GT: return CC_GT;
    default: return CC_GE;
    }
}

/* la condición con los operandos al revés: a < b es b > a */
static int swap_cc(int cc)
{
    switch (cc) {
    case CC_LT: return CC_GT;
    case CC_GT: return CC_LT;
    case CC_LE: return CC_GE;
    case CC_GE: return CC_LE;
    }
    return cc;
}

/* Compara a con b y deja los códigos de condición. Devuelve el código de
   condición que hay que mirar para la comparación de n. */
static int gen_compare_1(Node *n);

static int gen_compare(Node *n)
{
    int h = hoists.n, l = locals.n, cc;
    ord_begin(n);
    cc = gen_compare_1(n);
    if (hoists.n > h) {
        ord_end(h);
        locals_cut(l);
    }
    return cc;
}

static int gen_compare_1(Node *n)
{
    Var va, vb;
    nlong k;
    int cc = cmp_cc(n->op), ta = expr_type(n->a), tb = expr_type(n->b);

    /* x == nil: el puntero */
    if (ta == TY_NIL || tb == TY_NIL) {
        if (ta == TY_NIL && tb == TY_NIL) {
            load_imm(0, 0);
        } else {
            value(ta == TY_NIL ? n->b : n->a);
            tst_d0();
        }
        return cc;
    }
    /* Fixed con un Int: el Int, Fixed(lado); dos Fixed se comparan como enteros */
    if ((ta == TY_FIXED) != (tb == TY_FIXED) && ta != TY_FLOAT && tb != TY_FLOAT && ta != TY_DOUBLE &&
        tb != TY_DOUBLE) {
        Node c = *n, wrap;
        int r;
        memset(&wrap, 0, sizeof wrap); wrap.x = &node_no_ext;
        wrap.kind = E_CALL;
        wrap.name = "Fixed";
        wrap.line = n->line;
        wrap.col = n->col;
        wrap.file = n->file;
        NL_PUSH(wrap.args, ta == TY_FIXED ? n->b : n->a);
        if (ta == TY_FIXED) c.b = &wrap;
        else c.a = &wrap;
        r = gen_compare(&c);
        xfree(wrap.args.v);
        return r;
    }
    /* Double: dl_d_cmp da -1, 0, 1 o 2 (nan: solo != es cierto, como en C) */
    if (ta == TY_DOUBLE || tb == TY_DOUBLE) {
        dbl_pair(n);
        rt_call("_dl_d_cmp", 2, 0);
        if (n->op == P_EQ || n->op == P_NE) {
            tst_d0();
            return cc;
        }
        dbl_cmp_order(n->op == P_GT || n->op == P_GE);   /* <, <=, >, >=: 2 (nan) tiene que dar falso */
        return cc;
    }
    /* Float: __cmpsf2 da -1, 0 o 1 */
    if (ta == TY_FLOAT || tb == TY_FLOAT) {
        Node *a[2];
        static const char conv[2] = {2, 2};
        a[0] = n->a;
        a[1] = n->b;
        args_to_stack(a, 2, conv);
        rt_call("___cmpsf2", 2, 0);
        tst_d0();
        return cc;
    }
    /* un texto == o != un literal: letra a letra en línea (hasta 8; de uno más largo, las dos primeras y el resto
       con dl_str_cmp), sin llamar a nada si ya difiere la primera: _se_hereda de Tachyon son 20 seguidas. nil no es
       igual a ningún literal. (Hasta 24 sacaba siempre el fallo de memoria de D16 en Tachyon) */
    if (ta == TY_STR && tb == TY_STR && (n->op == P_EQ || n->op == P_NE) &&
        ((n->b->kind == E_STR && n->a->kind != E_STR) || (n->a->kind == E_STR && n->b->kind != E_STR))) {
        Node *lit = n->b->kind == E_STR ? n->b : n->a, *s = lit == n->b ? n->a : n->b;
        int i, ok, done, len = lit->x->len, inl = len <= 8 ? len : 2;
        if ((int)strlen(lit->x->str) == len) {
            value(s);
            tst_d0();
            ok = new_label();
            done = new_label();
            branch(CC_NE, ok);
            set_ne();                                  /* nil: distinto */
            branch(CC_T, done);
            def_label(ok);
            move_d0_a0();
            for (i = 0; i < inl; i++) {
                cmp_byte_next((unsigned char)lit->x->str[i]);
                branch(CC_NE, done);
            }
            if (inl == len) {
                tst_byte_a0();                         /* el final */
            } else {
                pea_string(lit->x->str + inl, len - inl);
                push_a0();
                rt_call("_dl_str_cmp", 2, 0);
                test_d0();
            }
            def_label(done);
            return cc;
        }
    }
    /* un carácter (t[i]) con un texto que no es un literal de uno: el carácter como texto, str_char(t[i]) */
    if ((ta == TY_CHAR && tb == TY_STR && !(n->b->kind == E_STR && n->b->x->len == 1)) ||
        (tb == TY_CHAR && ta == TY_STR && !(n->a->kind == E_STR && n->a->x->len == 1))) {
        Node c = *n, wrap;
        int r;
        memset(&wrap, 0, sizeof wrap); wrap.x = &node_no_ext;
        wrap.kind = E_CALL;
        wrap.name = "str_char";
        wrap.line = n->line;
        wrap.col = n->col;
        wrap.file = n->file;
        NL_PUSH(wrap.args, ta == TY_CHAR ? n->a : n->b);
        if (ta == TY_CHAR) c.a = &wrap;
        else c.b = &wrap;
        r = gen_compare(&c);
        xfree(wrap.args.v);
        return r;
    }
    /* textos: el signo de strcmp (nil va antes que cualquier texto) */
    if (ta == TY_STR && tb == TY_STR) {
        Node *a[2];
        a[0] = n->a;
        a[1] = n->b;
        args_to_stack(a, 2, NULL);
        rt_call("_dl_str_cmp", 2, 0);
        tst_d0();
        return cc;
    }
    /* un carácter con un texto de uno: el código del carácter, con signo como char */
    if ((ta == TY_CHAR && n->b->kind == E_STR && n->b->x->len == 1) ||
        (tb == TY_CHAR && n->a->kind == E_STR && n->a->x->len == 1)) {
        Node c = *n, lit;
        Node *s = ta == TY_CHAR ? n->b : n->a;
        memset(&lit, 0, sizeof lit); lit.x = &node_no_ext;
        lit.kind = E_INT;
        lit.val = (signed char)s->x->str[0];
        if (ta == TY_CHAR) c.b = &lit;
        else c.a = &lit;
        return gen_compare(&c);
    }

    /* x % 2^s == 0: basta con mirar los bits bajos, sea cual sea el signo */
    if ((cc == CC_EQ || cc == CC_NE) && fold(n->b, &k) && k == 0 && n->a->kind == E_BIN &&
        n->a->op == P_PERCENT && fold(n->a->b, &k) && pow2(k)) {
        uint32_t mask = (k < 0 ? 0u - (uint32_t)k : (uint32_t)k) - 1;
        if (n->a->a->kind == E_VAR && simple(n->a->a, &va) && va.kind != V_CONST) {
            if (mask == 1 && va.kind == V_REG) {
                test_bit0(va.reg);
                return cc;
            }
            if (mask <= 127) {
                load_imm(0, (nlong)mask);
                and_ea(&va);
                return cc;
            }
            load_var(0, &va);
        } else {
            value(n->a->a);
        }
        and_imm(mask);
        return cc;
    }
    if (simple(n->b, &vb)) {
        if (vb.kind == V_CONST && n->a->kind == E_VAR && simple(n->a, &va) && va.kind != V_CONST) {
            if (vb.val == 0) {
                if (!flags_for(&va, cc)) tst_ea(&va);
            } else if (va.kind == V_REG && vb.val >= -128 && vb.val <= 127) {
                load_imm(0, vb.val);
                cmp_reg_ea(va.reg, NULL);              /* dA con d0 */
            } else {
                cmp_imm_ea(vb.val, &va);
            }
            return cc;
        }
        if (vb.kind != V_CONST && n->a->kind == E_VAR && simple(n->a, &va) && va.kind == V_REG) {
            cmp_reg_ea(va.reg, &vb);                   /* dA con b */
            return cc;
        }
        value(n->a);
        keep_alive(n->b);
        if (vb.kind == V_CONST && vb.val == 0) tst_d0();
        else cmp_reg_ea(0, &vb);                       /* d0 con b */
        return cc;
    }
    if (simple(n->a, &va)) {
        /* b - a: la condición al revés */
        value(n->b);
        keep_alive(n->a);
        cmp_reg_ea(0, &va);                            /* d0 con a */
        return swap_cc(cc);
    }
    if (field_ready(n->b)) {
        value(n->a);
        field_ea(n->b, &vb);
        cmp_reg_ea(0, &vb);
        return cc;
    }
    if (field_ready(n->a) && only_reads(n->b)) {
        value(n->b);
        field_ea(n->a, &va);
        cmp_reg_ea(0, &va);
        return swap_cc(cc);
    }
    value(n->a);
    push_d0();
    value(n->b);
    move_d0_d1();
    pop_d0();
    cmp_d0_d1();
    return cc;
}
/* por qué no está en DashOS (el final del error) */
static __attribute__((unused)) const char *dashos_por_que(const char *name)
{
    if (!strncmp(name, "mui_", 4)) return " (de las ventanas mui_*, solo algunas)";
    if (!strncmp(name, "console_read", 12)) return " (DashOS aún no da una entrada a los programas)";
    return "";
}



/* funciones del runtime: argumentos Int, o S para un texto literal */
static const struct { const char *name, *sym, *args; int ret; } builtins[] = {
    {"bench_start", "__bench_start", "", TY_VOID},
    {"Wait", "__dash_wait", "I", TY_VOID},
    {"bench_end", "__bench_end", "SI", TY_VOID},
    {NULL, NULL, NULL, 0}
};
static nlong sink_off = -1;
#ifndef DASH_ELF
static char builtin_warned[4096];   /* los avisos de handler, uno por builtin */
#endif

/* Un builtin de ./dash (compiler/amiga_builtins.py): su envoltorio db_nombre de la librería, con los
   argumentos que falten a 0. Si guarda lo que recibe, un texto o un objeto pasa escapado (se queda hasta
   el final), como en ./dash. */
static int gen_dash_builtin(Node *n)
{
    int b, i, np;
    char *sym;
    if ((b = find_builtin(n->name)) < 0) fatal_node(n, "la función %s no existe", n->name);
#ifndef DASH_ELF
    if ((prog->handler || handler_mode) && (!strncmp(n->name, "file_", 5) || !strncmp(n->name, "dir_", 4) ||
                                            !strncmp(n->name, "path_", 5)) && b < (int)sizeof builtin_warned && !builtin_warned[b]) {
        /* un handler de DOS que pide al DOS algo de su propio volumen se espera a sí mismo (docs/HANDLER_LOOP.md) */
        builtin_warned[b] = 1;
        err_printf("%s:%d:%d: Warning: en un handler de DOS, %s pide al DOS: una ruta del propio volumen del "
                   "handler lo bloquearía (las de otros volúmenes, bien)\n", src_files.v[n->file], n->line, n->col,
                   n->name);
    }
    if (builtin_info[b].dashos == 1) fatal_node(n, "%s es solo de DashOS (./dash --dashos)", n->name);
#elif defined(DASH_PPC)
    if (builtin_info[b].dashos == 1) fatal_node(n, "%s es solo de DashOS (./dash --dashos)", n->name);
#elif defined(DASH_X64)
    /* el escritorio (Dash 3.0): lo de DashOS no; lo que falta en el escritorio, tampoco. Con --dashos (E12b), como
       dashc-a64 */
    if (!x64_dashos && builtin_info[b].dashos == 1) fatal_node(n, "%s es solo de DashOS (./dash --dashos)", n->name);
    if (!x64_dashos && builtin_info[b].dashos == 2) fatal_node(n, "%s aún no está en el escritorio (Dash 3.0)", n->name);
    if (x64_dashos && builtin_info[b].dashos >= 2)
        fatal_node(n, "%s aún no está en DashOS%s", n->name, dashos_por_que(n->name));
#else
    /* con --escritorio (Linux ARM64 con su libc, E12d), como dashc-x64 sin --dashos */
    if (a64_escritorio && builtin_info[b].dashos == 1) fatal_node(n, "%s es solo de DashOS (./dash --dashos)", n->name);
    if (a64_escritorio && builtin_info[b].dashos == 2) fatal_node(n, "%s aún no está en el escritorio (Dash 3.0)", n->name);
    if (!a64_escritorio && builtin_info[b].dashos >= 2)
        fatal_node(n, "%s aún no está en DashOS%s", n->name, dashos_por_que(n->name));
#endif
    {
        /* "_db_nombre", uno por builtin (lo guardan las reubicaciones: con uno por llamada, miles de copias) */
        static char **syms;
        if (!syms) syms = xmalloc(sizeof(char *) * (builtin_count + 1));
        if (!syms[b]) {
            syms[b] = xmalloc(strlen(n->name) + 5);
            strcpy(syms[b], "_db_");
            strcat(syms[b], n->name);
        }
        sym = syms[b];
    }
    /* (los de DashOS no están en el runtime del 68k, el que mira runtime_has: los pone runtime/dashos/build.py) */
    if (builtin_info[b].dashos != 1 && !runtime_has(sym))
        fatal_node(n, "(sin --gcc) el builtin %s aún no está (ventanas y gráficos, Double...)", n->name);
    np = builtin_info[b].nparams;
    if (n->args.n != np)                       /* como ./dash --gcc: ni de más ni de menos (lo vio rapido-tachyon) */
        fatal_node(n, "%s pide %d argumentos y se le dan %d", n->name, np, n->args.n);
    if (np) {
        reserve_args(np);
        for (i = 0; i < np; i++) {
            if (i < n->args.n) {
                Node *a = n->args.v[i];
                int t;
                if (builtin_info[b].dparams >> i & 1) {
                    dbl_value(a);                      /* un parámetro Double: una caja */
                    t = TY_DOUBLE;
                } else if (builtin_info[b].fmask >> i & 1) {
                    float_value(a);                    /* un float de C (gl_*): sus bits */
                    t = TY_FLOAT;
                } else {
                    t = gen_expr(a);
                    need_value(a, t);
                    if (t == TY_CHAR && (builtin_info[b].smask >> i & 1)) {
                        push_d0();                     /* un carácter (t[i]) donde va un String: str_char */
                        rt_call("_db_str_char", 1, 1);
                        t = TY_STR;
                    }
                }
                if (builtin_info[b].keeps && ((t == TY_STR && a->kind != E_STR) || IS_OBJ(t))) {
                    push_d0();
                    rt_call(t == TY_STR ? "_dl_str_escape" : "_dl_obj_escape", 1, 0);
                }
            } else {
                zero_d0();                             /* el que falta */
            }
            store_d0_arg(i);
        }
    }
    switch (builtin_info[b].ret) {
    case 0: rt_call(sym, np, 0); return TY_VOID;
    case 1: rt_call(sym, np, 0); return TY_INT;
    case 2: rt_call(sym, np, 0); return TY_BOOL;
    case 3: rt_call(sym, np, 1); return TY_STR;
    case 5: rt_call(sym, np, 1); return TY_DOUBLE;
    default: rt_call(sym, np, 1); return TY_ARR + TY_STR;
    }
}

static int task_bridged(Func *f);
static int task_values_ok(void);
static int task_plain(int t);

/* Lo que no puede hacer una tarea de valores (docs/TAREAS_DISEÑO.md, "Qué no puede hacer una tarea"), en su función
   y en lo que llama: usar una variable global (son de la tarea principal; una constante, sí) o la interfaz (ventanas,
   su EventLoop) o un builtin sin revisar para tareas (builtin_info[].task, T4). Da por qué no (y dónde), o NULL */
static const char *task_forbidden_func(int idx, int *visited, Node **at);

/* una tarea de solo números (sin puente) puede usar las globales de números, como antes de T1, cuando su función
   corría con la memoria del programa: así siguen compilando los programas de entonces */
static int task_numbers;

static int task_is_local(Func *f, const char *name)
{
    int i;
    for (i = 0; i < f->params.n; i++)
        if (!strcmp(f->params.v[i].name, name)) return 1;
    return 0;
}

static int task_declares(NodeList *l, const char *name)
{
    int i;
    for (i = 0; i < l->n; i++)
        if ((l->v[i]->kind == S_VAR && !strcmp(l->v[i]->name, name)) || task_declares(&l->v[i]->x->body, name) ||
            task_declares(&l->v[i]->x->els, name))
            return 1;
    return 0;
}

static const char *task_forbidden(Func *f, Node *n, int *visited, Node **at)
{
    static char why[200];
    const char *r;
    int i, idx;
    if (!n) return NULL;
    *at = n;
    switch (n->kind) {
    case S_WINDOW: case S_EVLOOP: case S_ON: case S_STOP:
        return "usar ventanas ni su EventLoop (solo la tarea principal)";
    case E_VAR: case S_ASSIGN:
        if ((i = first_global(n->name, 0)) >= 0 && !task_is_local(f, n->name) && !task_declares(&f->body, n->name) &&
            !(task_numbers && !IS_STRLIKE(global_type[i]) && !IS_OBJ(global_type[i]) && global_type[i] != TY_FIXED)) {
            snprintf(why, sizeof why, "usar la variable global %s (es de la tarea principal: que le llegue por su "
                     "argumento)", n->name);
            return why;
        }
        break;
    case E_CALL: case E_FUNCREF:
        if (find_func(n->name, &idx)) {
            if (!task_is_local(f, n->name) && (r = task_forbidden_func(idx, visited, at))) return r;
        } else if (n->kind == E_CALL && !task_numbers && (i = find_builtin(n->name)) >= 0 && !builtin_info[i].task) {
            snprintf(why, sizeof why, "usar %s (aún no está revisado para tareas: docs/TAREAS_DISEÑO.md)", n->name);
            return why;
        }
        *at = n;
        break;
    default:
        break;
    }
    if ((r = task_forbidden(f, n->a, visited, at)) || (r = task_forbidden(f, n->b, visited, at)) ||
        (r = task_forbidden(f, n->x->c, visited, at)))
        return r;
    for (i = 0; i < n->args.n; i++)
        if ((r = task_forbidden(f, n->args.v[i], visited, at))) return r;
    for (i = 0; i < n->x->body.n; i++)
        if ((r = task_forbidden(f, n->x->body.v[i], visited, at))) return r;
    for (i = 0; i < n->x->els.n; i++)
        if ((r = task_forbidden(f, n->x->els.v[i], visited, at))) return r;
    return NULL;
}

static const char *task_forbidden_func(int idx, int *visited, Node **at)
{
    Func *f = &prog->funcs.v[idx];
    const char *r;
    int i;
    if (visited[idx] || f->native) return NULL;
    visited[idx] = 1;
    for (i = 0; i < f->body.n; i++)
        if ((r = task_forbidden(f, f->body.v[i], visited, at))) return r;
    return NULL;
}

static int gen_builtin(Node *n)
{
    int i, b;
    if (!strcmp(n->name, "bench_sink")) {
        /* guarda el valor donde no se pueda quitar: un move.l, como el volatile de bench_lib.dash */
        Var v;
        Var src;
        if (n->args.n != 1) fatal_node(n, "bench_sink pide 1 argumento");
        if (sink_off < 0) {
            sink_off = data_word(0);
        }
        if (n->args.v[0]->kind == E_VAR && simple(n->args.v[0], &src) && src.kind != V_CONST) {
            store_var_data(&src, sink_off);            /* al sumidero */
            return TY_VOID;
        }
        value(n->args.v[0]);
        v.kind = V_GLOBAL;
        v.off = (int)sink_off;
        store_d0(&v);
        return TY_VOID;
    }
    if (!strncmp(n->name, "@ch_", 4)) {
        /* un canal (chan_rewrite): las dl_chan_* de api.c, del CHAN_RUNTIME de ./dash */
        static const struct { const char *name, *sym; int nargs, ret; } ch[] = {
            {"@ch_new", "_dl_chan_new", 2, TY_INT},   {"@ch_send", "_dl_chan_send", 2, TY_BOOL},
            {"@ch_recv", "_dl_chan_receive", 2, -1},  {"@ch_try", "_dl_chan_receive", 2, -1},
            {"@ch_next", "_dl_chan_next", 1, TY_BOOL}, {"@ch_got", "_dl_chan_got", 1, -1},
            {"@ch_pending", "_dl_chan_pending", 1, TY_INT}, {"@ch_close", "_dl_chan_close", 1, TY_VOID},
            {"@ch_closed", "_dl_chan_closed", 1, TY_BOOL}, {"@ch_signal", "_dl_chan_signal", 1, TY_INT}};
        int k, t = (int)n->val;
        for (k = 0; strcmp(ch[k].name, n->name); k++) ;
        if (!task_values_ok())
            fatal_node(n, "Channel: en DashOS las tareas todavía comparten la memoria y no hay canales "
                       "(docs/TAREAS_DISEÑO.md)");
        reserve_args(ch[k].nargs);
        if (k == 0) {                                   /* channel(T, n): cómo viaja un T, el tope */
            load_imm(0, n->val);
            store_d0_arg(0);
            value(n->args.v[0]);
            store_d0_arg(1);
        } else {
            value(n->args.v[0]);                         /* el canal */
            store_d0_arg(0);
            if (k == 1) {                                /* send: el valor */
                if (t == TY_FLOAT) float_value(n->args.v[1]);
                else value(n->args.v[1]);
                store_d0_arg(1);
            } else if (k <= 3) {                         /* receive espera; try_receive, no */
                load_imm(0, k == 2);
                store_d0_arg(1);
            }
        }
        rt_call(ch[k].sym, ch[k].nargs, ch[k].ret < 0 && !task_plain(t));
        return ch[k].ret < 0 ? t : ch[k].ret;
    }
    if (!strcmp(n->name, "@task_result")) {
        /* task_result de una tarea de valores (task_types): una copia en el montón de quien lo pide */
        args_to_stack(n->args.v, 1, NULL);
        rt_call("_dl_task_result_v", 1, 1);
        return (int)n->val;
    }
    if ((!strcmp(n->name, "task_start") || !strcmp(n->name, "task_start_with")) && n->args.n >= 1 &&
        n->args.v[0]->kind == E_FUNCREF) {
        int idx;
        Func *f = find_func(n->args.v[0]->name, &idx);
        if (f && task_bridged(f)) {
            /* una tarea de valores (T2): el valor viaja copiado a f, que corre con su propio montón, y su resultado
               vuelve igual (_dash_task_start_g del MSG_RUNTIME de ./dash) */
            int pt = f->params.n == 1 ? f->params.v[0].type : TY_INT, rt = f->ret, i;
            if (!task_values_ok())
                fatal_node(n, "task_start: %s lleva textos, listas o structs, y en DashOS las tareas todavía comparten "
                           "la memoria: solo números (docs/TAREAS_DISEÑO.md)", f->name);
            if (f->params.n != 1) fatal_node(n, "task_start: %s tiene que recibir un valor (uno solo)", f->name);
            {
                int *visited = xmalloc(sizeof(int) * (prog->funcs.n + 1));
                Node *at = n->args.v[0];
                const char *why;
                memset(visited, 0, sizeof(int) * (prog->funcs.n + 1));
                if ((why = task_forbidden_func(idx, visited, &at)))
                    fatal_node(at, "task_start: %s corre en una tarea con su propia memoria y no puede %s", f->name, why);
                xfree(visited);
            }
            if (pt == TY_DOUBLE || rt == TY_DOUBLE)
                fatal_node(n, "task_start: un Double todavía no viaja solo a una tarea ni vuelve de ella; dentro de un "
                           "struct, sí (%s)", f->name);
            reserve_args(6);
            value(n->args.v[0]);
            store_d0_arg(0);
            if (n->args.n < 2) zero_d0();
            else if (pt == TY_FLOAT) float_value(n->args.v[1]);
            else value(n->args.v[1]);
            store_d0_arg(1);
            load_imm(0, IS_STRLIKE(pt) ? 2 : IS_OBJ(pt) ? 1 : 0);       /* _DASH_MSG_STR, _OBJ, _VAL */
            store_d0_arg(2);
            load_imm(0, IS_STRLIKE(rt) ? 2 : IS_OBJ(rt) ? 1 : 0);
            store_d0_arg(3);
            for (i = 2; i < 4; i++) {                                    /* task_start_with: pila y prioridad */
                if (n->args.n > i) value(n->args.v[i]);
                else zero_d0();
                store_d0_arg(i + 2);
            }
            rt_call("_dl_task_start_g", 6, 0);
            return TY_INT;
        }
        if (f && !f->native) {
            int *visited = xmalloc(sizeof(int) * (prog->funcs.n + 1));
            Node *at = n->args.v[0];
            const char *why;
            memset(visited, 0, sizeof(int) * (prog->funcs.n + 1));
            if (f->params.n != 1) fatal_node(n, "task_start: %s tiene que recibir un Int", f->name);
            task_numbers = 1;                              /* (sus globales de números, como antes de T1) */
            why = task_forbidden_func(idx, visited, &at);
            task_numbers = 0;
            if (why) fatal_node(at, "task_start: %s corre en una tarea con su propia memoria y no puede %s", f->name, why);
            xfree(visited);
        }
    }
    if (!strcmp(n->name, "str_code") && n->args.n == 2 && expr_type(n->args.v[0]) == TY_STR) {
        str_code_inline(n->args.v[0], n->args.v[1]);
        return TY_INT;
    }
    for (b = 0; builtins[b].name; b++)
        if (!strcmp(builtins[b].name, n->name)) break;
    if (!builtins[b].name && !strcmp(n->name, "Fixed") && n->args.n == 1) {
        fix_value(n->args.v[0]);
        return TY_FIXED;
    }
    if (!builtins[b].name && n->args.n == 1 &&
        (!strcmp(n->name, "fx_sqrt") || !strcmp(n->name, "fx_sin") || !strcmp(n->name, "fx_cos"))) {
        static const char conv[1] = {4};
        args_to_stack(n->args.v, 1, conv);
        rt_call(!strcmp(n->name, "fx_sqrt") ? "_dl_fx_sqrt" : !strcmp(n->name, "fx_sin") ? "_dl_fx_sin" : "_dl_fx_cos",
                1, 0);
        return TY_FIXED;
    }
    if (!builtins[b].name && !strcmp(n->name, "Double") && n->args.n == 1) {
        /* Double(x): de un texto, como str_to_double; lo demás, convertido */
        if (expr_type(n->args.v[0]) == TY_STR) {
            args_to_stack(n->args.v, 1, NULL);
            rt_call("_dl_d_from_str", 1, 1);
        } else {
            dbl_value(n->args.v[0]);
        }
        return TY_DOUBLE;
    }
    if (!builtins[b].name && (!strcmp(n->name, "Int") || !strcmp(n->name, "Float")) && n->args.n == 1 &&
        expr_type(n->args.v[0]) == TY_DOUBLE) {
        args_to_stack(n->args.v, 1, NULL);
        rt_call(n->name[0] == 'I' ? "_dl_d_to_int" : "_dl_d_to_float", 1, 0);
        return n->name[0] == 'I' ? TY_INT : TY_FLOAT;
    }
    if (!builtins[b].name && (!strcmp(n->name, "Int") || !strcmp(n->name, "Float")) && n->args.n == 1) {
        int t = expr_type(n->args.v[0]), to = n->name[0] == 'I' ? TY_INT : TY_FLOAT;
        if (t == TY_STR && to == TY_INT) {
            /* Int("12"): str_to_int en base 10 */
            Node *a[2], ten;
            memset(&ten, 0, sizeof ten);
            ten.kind = E_INT;
            ten.val = 10;
            a[0] = n->args.v[0];
            a[1] = &ten;
            args_to_stack(a, 2, NULL);
            rt_call("_db_str_to_int", 2, 0);
            return TY_INT;
        }
        value(n->args.v[0]);
        coerce(t, to);
        return to;
    }
    if (!builtins[b].name) return gen_dash_builtin(n);
    if (!strcmp(builtins[b].name, "Wait") && n->args.n == 1) {
        int t = expr_type(n->args.v[0]);
        if (t == TY_FLOAT || t == TY_DOUBLE || t == TY_FIXED) {
            /* Wait 0.1: los segundos con decimales pasan a tics, Int(x * 50) (como por C: (x) * 50 y Delay) */
            Node *fifty = node_alloc(), *mul = node_alloc(), *ticks = node_alloc();
            fifty->kind = E_INT;
            fifty->val = 50;
            mul->kind = E_BIN;
            mul->op = P_STAR;
            mul->a = n->args.v[0];
            mul->b = fifty;
            ticks->kind = E_CALL;
            ticks->name = "Int";
            NL_PUSH(ticks->args, mul);
            fifty->line = mul->line = ticks->line = n->line;
            fifty->file = mul->file = ticks->file = n->file;
            push_value(ticks);
            call_sym("__dash_wait_ticks", 1);
            pop_args(1);
            return TY_VOID;
        }
    }
    if (n->args.n != (int)strlen(builtins[b].args))
        fatal_node(n, "%s pide %d argumentos y se le dan %d", n->name, (int)strlen(builtins[b].args), n->args.n);
    for (i = n->args.n - 1; i >= 0; i--) {
        Node *a = n->args.v[i];
        if (builtins[b].args[i] == 'S') {
            if (a->kind != E_STR) fatal_node(a, "(sin --gcc) aquí va un texto literal");
            pea_string(a->x->str, a->x->len);
        } else {
            push_value(a);
        }
    }
    call_sym(builtins[b].sym, n->args.n);
    pop_args(n->args.n);
    return builtins[b].ret;
}

/* ---- funciones copiadas en el sitio de la llamada ----
   Como gcc con las funciones static: se copia una función pequeña, o la que solo
   se llama desde un sitio, si no es recursiva. Cada argumento se calcula una vez,
   en un hueco nuevo; una constante o una variable que la función no cambia se usa
   tal cual. */
#define INLINE_SIZE 25   /* nodos del árbol */
#define INLINE_DEPTH 4

static int *call_sites, *body_size, *needed;
static unsigned char **param_set;   /* la función asigna a ese parámetro */

static struct { int *v; int n, cap; } sub_stack;  /* funciones de una línea puestas como expresión */

/* ¿hay en el cuerpo un bloque asm con section (data_c...)? */
static int asm_sections_node(Node *e)
{
    int i;
    if (!e) return 0;
    if (e->kind == E_CALL && !strcmp(e->name, "__dash_asm") && e->args.n >= 1 && e->args.v[0]->kind == E_INT &&
        e->args.v[0]->val >= 0 && e->args.v[0]->val < asm_blocks.n && asm_blocks.v[e->args.v[0]->val].sections)
        return 1;
    if (asm_sections_node(e->a) || asm_sections_node(e->b) || asm_sections_node(e->x->c)) return 1;
    for (i = 0; i < e->args.n; i++)
        if (asm_sections_node(e->args.v[i])) return 1;
    for (i = 0; i < e->x->body.n; i++)
        if (asm_sections_node(e->x->body.v[i])) return 1;
    for (i = 0; i < e->x->els.n; i++)
        if (asm_sections_node(e->x->els.v[i])) return 1;
    return 0;
}

static int asm_sections_in(NodeList *body)
{
    int i;
    if (!asm_blocks.n) return 0;
    for (i = 0; i < body->n; i++)
        if (asm_sections_node(body->v[i])) return 1;
    return 0;
}

static int can_inline(int idx)
{
    int i;
    static int sin_copiar = -1;
    if (debug || profile) return 0;                    /* --debug y --perfil: cada función en su sitio (con --perfil,
                                                          copiada en línea no salía en el informe; lo vio Forja) */
    if (sin_copiar < 0) sin_copiar = getenv("DASHC_SIN_COPIAR") != NULL;   /* (para buscar fallos: sin copiar en línea) */
    if (sin_copiar) return 0;
    {
        /* DASHC_NO_COPIAR=f,g: esas no (para buscar cuál da un fallo) */
        const char *no = getenv("DASHC_NO_COPIAR"), *nm = no ? c_symbol(prog->funcs.v[idx].name) + 1 : "";
        size_t ln = strlen(nm);
        while (no && *no) {
            const char *c = strchr(no, ',');
            size_t k = c ? (size_t)(c - no) : strlen(no);
            if (k == ln && !strncmp(no, nm, k)) return 0;
            no = c ? c + 1 : NULL;
        }
    }
    if (inl_stack.n + sub_stack.n >= INLINE_DEPTH || prog->funcs.v[idx].native) return 0;
    if (asm_sections_in(&prog->funcs.v[idx].body)) return 0;   /* (los datos de un section: de un solo sitio) */
    for (i = 0; i < inl_stack.n; i++)
        if (inl_stack.v[i] == idx) return 0;
    for (i = 0; i < sub_stack.n; i++)
        if (sub_stack.v[i] == idx) return 0;
    return body_size[idx] <= INLINE_SIZE || call_sites[idx] == 1;
}

/* Una función que solo es "return e" se pone como la expresión e con los argumentos en
   lugar de los parámetros: y = suma1(y) es y = y + 1. Vale si cada argumento es fijo,
   una variable, o se usa una vez y no llama a nada; y si los demás nombres de e (globales
   o constantes) no los tapa una variable del sitio de la llamada. */
static int count_refs(Node *n, const char *name)
{
    int i, c;
    if (!n) return 0;
    c = n->kind == E_VAR && !strcmp(n->name, name);
    for (i = 0; i < n->args.n; i++) c += count_refs(n->args.v[i], name);
    return c + count_refs(n->a, name) + count_refs(n->b, name) + count_refs(n->x->c, name);
}

/* Float, Double y Fixed: un Int que va a ellos se convierte */
static int num_kind(int t)
{
    return t == TY_FLOAT || t == TY_DOUBLE || t == TY_FIXED;
}

/* ¿llama e a name (una variable Func)? el nombre de una llamada no es un nodo que se pueda sustituir */
static int calls_name(Node *n, const char *name)
{
    int i;
    if (!n) return 0;
    if (n->kind == E_CALL && !strcmp(n->name, name)) return 1;
    for (i = 0; i < n->args.n; i++)
        if (calls_name(n->args.v[i], name)) return 1;
    return calls_name(n->a, name) || calls_name(n->b, name) || calls_name(n->x->c, name);
}

static int param_index(Func *f, const char *name)
{
    int i;
    for (i = 0; i < f->params.n; i++)
        if (!strcmp(f->params.v[i].name, name)) return i;
    return -1;
}

static int subst_ok(Node *e, Func *f)
{
    int i;
    if (!e) return 1;
    /* un campo puede dar "campo de nil", que dice la línea de la función: así no se pone */
    if (e->kind == E_FIELD || e->kind == E_MCALL) return 0;
    if (e->kind == E_VAR && param_index(f, e->name) < 0 && find_local(e->name)) return 0;
    for (i = 0; i < e->args.n; i++)
        if (!subst_ok(e->args.v[i], f)) return 0;
    return subst_ok(e->a, f) && subst_ok(e->b, f) && subst_ok(e->x->c, f);
}

static Node *subst(Node *e, Func *f, NodeList *args)
{
    Node *c;
    int i;
    if (!e) return NULL;
    if (e->kind == E_VAR) {
        i = param_index(f, e->name);
        return i >= 0 ? args->v[i] : e;
    }
    c = node_alloc();
    *c = *e;
    c->a = subst(e->a, f, args);
    c->b = subst(e->b, f, args);
    if (e->x != &node_no_ext) {
        /* (el suyo: lo que se cambie en la copia, como el tipo de una lista, no va al original) */
        c->x = node_arena(sizeof(NodeExt));
        *c->x = *e->x;
        c->x->c = subst(e->x->c, f, args);
    }
    if (e->args.n) {
        c->args.v = xmalloc(sizeof(Node *) * e->args.n);
        for (i = 0; i < e->args.n; i++) c->args.v[i] = subst(e->args.v[i], f, args);
    }
    return c;
}

static int has_call(Node *n);

static Node *try_subst(Node *call, int *idx)
{
    Func *f;
    Node *e;
    int i;
    nlong k;
    if (call->kind != E_CALL || !(f = find_func(call->name, idx)) || call->args.n != f->params.n) return NULL;
    if (f->body.n != 1 || f->body.v[0]->kind != S_RETURN || !(e = f->body.v[0]->a)) return NULL;
    if (!can_inline(*idx) || !subst_ok(e, f)) return NULL;
    for (i = 0; i < f->params.n; i++)
        if (calls_name(e, f->params.v[i].name)) return NULL;   /* f(v) con f un parámetro Func */
    /* un número que pasaría a Float, Double o Fixed (en el parámetro o en lo que devuelve): sin sustituir */
    if (num_kind(f->ret) && expr_type(e) != f->ret) return NULL;
    for (i = 0; i < call->args.n; i++)
        if (num_kind(f->params.v[i].type) && expr_type(call->args.v[i]) != f->params.v[i].type) return NULL;
    for (i = 0; i < call->args.n; i++) {
        Node *a = call->args.v[i];
        if (fold(a, &k)) continue;
        if (ord_kind(a) == 2 || (ord_kind(a) && ord_kind(e) == 2)) return NULL;
        if (a->kind == E_VAR || count_refs(e, f->params.v[i].name) == 1) continue;
        return NULL;
    }
    return subst(e, f, &call->args);
}

/* Una función copiada dentro de una condición (if f(x)) salta directamente a donde
   toque en cada return, sin pasar el valor por d0: ret_branch es la etiqueta a la que
   salta un return que vale ret_when (-1: los return dejan el valor en d0). */
static int ret_branch = -1, ret_when;

static int gen_inline(Node *n, Func *f, int idx, int branch_to, int when_true)
{
    int i, saved_frame = cur_frame, saved_ret = ret_label, saved_base = loop_base, frame = ++frame_count;
    int saved_branch = ret_branch, saved_when = ret_when, saved_cur_ret = cur_ret, saved_ret_sp = ret_sp;
    int saved_file_g = cur_file_g, saved_file = cur_file, saved_line = cur_line;
    const char *saved_src = src_name;
    Local *binds = xmalloc(sizeof(Local) * (n->args.n + 1));

    enter_scope();
    for (i = n->args.n - 1; i >= 0; i--) {
        Node *a = n->args.v[i];
        Local *b = &binds[i], *src;
        nlong k;
        b->name = f->params.v[i].name;
        b->type = f->params.v[i].type;
        b->depth = depth;
        b->frame = frame;
        b->slot = -1;
        b->val = 0;
        b->ranged = 0;
        b->entry = 0;
        b->owned = 0;
        if (!param_set[idx][i] && b->type != TY_DOUBLE && (b->type != TY_FIXED || expr_type(a) != TY_FLOAT) &&
            fold(a, &k)) {
            if (b->type == TY_FIXED && expr_type(a) != TY_FIXED) k = (nlong)(int32_t)((uint32_t)k << 16);
            b->val = b->type == TY_FLOAT ? float_bits((double)(int32_t)k) : k;
            continue;
        }
        if (!param_set[idx][i] && a->kind == E_VAR && (src = find_local(a->name)) != NULL &&
            (b->type != TY_FLOAT || src->type == TY_FLOAT) && (b->type != TY_DOUBLE || src->type == TY_DOUBLE) &&
            (b->type != TY_FIXED || src->type == TY_FIXED)) {
            b->slot = src->slot;
            b->val = src->val;
            b->ranged = src->ranged;
            b->lo = src->lo;
            b->hi = src->hi;
            b->entry = src->entry;
            b->entry_loops = src->entry_loops;
            if (src->slot >= 0) use_slot(src->slot);
            continue;
        }
        {
            Var t, sv;
            int simple_arg = a->kind == E_VAR && simple(a, &sv) && sv.kind != V_CONST && find_local(a->name) &&
                             (b->type != TY_FLOAT || expr_type(a) == TY_FLOAT) &&
                             (b->type != TY_DOUBLE || expr_type(a) == TY_DOUBLE) &&
                             (b->type != TY_FIXED || expr_type(a) == TY_FIXED);
            int lit_arg = !simple_arg && a->kind == E_STR && IS_STRLIKE(b->type);   /* (a su registro sin d0) */
            if (!simple_arg && !lit_arg) {
                if (b->type == TY_FLOAT) float_value(a);
                else if (b->type == TY_FIXED) fix_value(a);
                else if (b->type == TY_DOUBLE && expr_type(a) != TY_DOUBLE) dbl_value(a);
                else {
                    value(a);
                    lend(a, n, i, idx);
                }
            }
            b->slot = new_slot(0);
            slot_type(b->slot, b->type);
            use_slot(b->slot);
            t = slot_var(b->slot, b->type);
            if (var_range(a, &b->lo, &b->hi)) {
                b->entry = 1;                          /* la copia empieza con el rango del argumento */
                b->entry_loops = loops.n;
            }
            if (simple_arg && t.kind == V_REG) load_var(t.reg, &sv);   /* move.l x,dN */
            else if (simple_arg && t.kind == V_AREG) load_areg(t.reg, &sv);
            else if (lit_arg && t.kind == V_REG) load_lit_reg(t.reg, a->x->str, a->x->len);   /* move.l #texto,dN */
            else {
                if (simple_arg) load_var(0, &sv);
                if (lit_arg) value(a);
                store_d0(&t);
            }
            if ((IS_STRLIKE(b->type) || IS_OBJ(b->type)) && param_set[idx][i]) {
                /* un parámetro de texto que la función cambia: una copia suya (un objeto: una referencia) */
                push_ea(&t);
                rt_call(IS_STRLIKE(b->type) ? "_dl_str_dup" : "_dl_hold_r", 1, 0);
                store_d0(&t);
                b->owned = IS_STRLIKE(b->type) ? 1 : 2;
            }
        }
    }
    cur_frame = frame;
    for (i = 0; i < n->args.n; i++) VEC_PUSH(locals, binds[i]);
    xfree(binds);
    ret_label = new_label();
    ret_branch = branch_to;
    ret_when = when_true;
    cur_ret = f->ret;
    ret_sp = sp_depth;
    loop_base = loops.n;
    VEC_PUSH(inl_stack, idx);
    gen_block(&f->body);
    inl_stack.n--;
    free_owned(0, 1);                                  /* cayendo por el final */
    def_label_fwd(ret_label);                          /* si solo se llega cayendo, d0 sigue valiendo */
    ret_label = saved_ret;
    ret_branch = saved_branch;
    ret_when = saved_when;
    cur_ret = saved_cur_ret;
    /* (lo copiado es de su fichero: lo que sigue en la instrucción que llama, otra vez del suyo, con sus globales) */
    cur_file_g = saved_file_g;
    cur_file = saved_file;
    cur_line = saved_line;
    src_name = saved_src;
    ret_sp = saved_ret_sp;
    loop_base = saved_base;
    cur_frame = saved_frame;
    depth--;                                           /* sin leave_scope: sus textos ya se liberaron */
    {
        int n = locals.n;
        while (n && locals.v[n - 1].depth > depth) n--;
        locals_cut(n);
    }
    return f->ret;
}

/* ---- el ensamblador en línea (asm68k.c, docs/ASM_DISEÑO.md): asm ... end llega como __dash_asm(n, entradas...) y,
   por cada salida, var = __dash_asm_out(n, j). En la pila, tantos huecos como el mayor de entradas y salidas: las
   entradas van ahí, se guardan con movem los registros de d2-d7/a2-a6 que el bloque toca, se cargan las entradas,
   va el bloque, cada salida a su hueco, se recuperan los registros y cada __dash_asm_out saca la suya (la última
   suelta los huecos que sobran). */
#ifndef DASH_ELF
static int asm_const(const char *name, int file, nlong *val)
{
    int i;
    char priv[160];
    /* (primero la privada de su módulo: el programa puede tener otra con el mismo nombre) */
    snprintf(priv, sizeof priv, "%s__m%d", name, file);
    for (i = 0; name[0] == '_' && i < prog->consts.n; i++) {
        Const *c = &prog->consts.v[i];
        if (!strcmp(c->name, priv)) return c->value->kind != E_STR && fold(c->value, val);
    }
    for (i = 0; i < prog->consts.n; i++) {
        Const *c = &prog->consts.v[i];
        if (!strcmp(c->name, name)) return c->value->kind != E_STR && fold(c->value, val);
    }
    return 0;
}

/* un nombre de fuera del bloque: una función de Dash (su número + 1) o una base de librería (ASM_BASE + k) */
#define ASM_BASE 0x40000000
static const char *const asm_bases[] = {"SysBase", "DOSBase", "GfxBase", "IntuitionBase", NULL};

static int asm_sym(const char *name, int file)
{
    int idx, k;
    Func *f = NULL;
    for (k = 0; asm_bases[k]; k++)
        if (!strcmp(name, asm_bases[k])) return ASM_BASE + k;
    if (name[0] == '_') {                              /* (la privada de su módulo: _x__m2) */
        char priv[160];
        snprintf(priv, sizeof priv, "%s__m%d", name, file);
        f = find_func(priv, &idx);
    }
    if (!f) f = find_func(name, &idx);
    if (f && !f->native) return idx + 1;
    return 0;
}

/* lo de los bloques asm que se escribe al acabar (resolve_fixups ya ha puesto el código en su sitio): un long de los
   datos que apunta a una etiqueta del código; y los bloques con cnop en el código, que tienen que empezar alineados
   (delante llevan nops de sobra, que se quitan hasta que lo están) */
typedef struct { int hunk; uint32_t off; int label; } SecFix;
static struct { SecFix *v; int n, cap; } sec_fix;
typedef struct { int label, align; } AsmAlign;
static struct { AsmAlign *v; int n, cap; } asm_aligns;

static void put_sec_long(int hunk, uint32_t off, uint32_t v)
{
    put_long((hunk == HK_CHIP ? obj->chip.p : obj->data.p) + off, v);
}

/* los bloques con cnop en el código empiezan alineados: se quitan los nops de delante que sobran (resolve_fixups,
   con los saltos ya en su tamaño; quitar solo acerca los destinos) */
static void asm_align_code(void)
{
    int i;
    for (i = 0; i < asm_aligns.n; i++) {
        nlong pos = labels.v[asm_aligns.v[i].label];
        int k;
        if (pos < 0) continue;
        k = (int)(pos & (asm_aligns.v[i].align - 1));
        if (k) cut_code((uint32_t)(pos - k), k);
    }
}

/* al acabar: los longs de los datos de los bloques asm que apuntan al código */
static void asm_resolve(void)
{
    int i;
    for (i = 0; i < sec_fix.n; i++) {
        nlong v = labels.v[sec_fix.v[i].label];
        if (v < 0) fatal("asm: etiqueta sin poner (fallo de dashc)");
        put_sec_long(sec_fix.v[i].hunk, sec_fix.v[i].off, (uint32_t)v);
    }
}

static int asm_hunk(int sec)
{
    return sec == S_DATA ? HK_DATA : sec == S_CHIP ? HK_CHIP : sec == S_BSS ? HK_BSS : sec == S_CHIPBSS ? HK_CHIPBSS
         : HK_CODE;
}
#endif

static int gen_asm(Node *n)
{
    AsmBlock *bk;
    int k, m, rs, i, ns = 0;
    if (n->args.n < 1 || n->args.v[0]->kind != E_INT || n->args.v[0]->val < 0 || n->args.v[0]->val >= asm_blocks.n)
        fatal_node(n, "%s es interna de los bloques asm", n->name);
    bk = &asm_blocks.v[n->args.v[0]->val];
#ifdef DASH_ELF
    (void)bk; (void)k; (void)m; (void)rs; (void)i; (void)ns;
#ifdef DASH_PPC
    fatal_node(n, "asm: el ensamblador en línea es de 68000: no vale en PowerPC");
#else
    fatal_node(n, "asm: el ensamblador en línea es de 68000: no vale en DashOS");
#endif
    return TY_VOID;
#else
    k = bk->nin;
    m = bk->nout;
    rs = k > m ? k : m;
    if (!strcmp(n->name, "__dash_asm_out")) {
        int j = (int)n->args.v[1]->val;
        pop_d0();
        forget_d0();
        if (j == m - 1 && rs > m) pop_args(rs - m);
        return TY_INT;
    }
    if (strcmp(n->name, "__dash_asm") || n->args.n != k + 1) fatal_node(n, "%s es interna de los bloques asm", n->name);
    {
        unsigned touched = bk->uses, save, rmask = 0, fsave = bk->fuses & 0xFC;   /* (fp0 y fp1 son de trabajo) */
        uint32_t base;
        if (bk->fuses && !fpu881) fatal_node(n, "asm: los registros de la FPU (uses fp...) necesitan --fpu");
        if (rs > k) {
            w(0x4FEF);                                 /* lea -4n(sp),sp: los huecos de las salidas */
            w(-4 * (rs - k));
            sp_depth += 4 * (rs - k);
        }
        for (i = 0; i < k; i++) {
            Node *a = n->args.v[i + 1];
            int t = expr_type(a);
            touched |= 1u << bk->in_reg[i];
            if (t == TY_FLOAT || t == TY_DOUBLE)
                fatal_node(a, "asm: un Float o un Double no va a un registro: pasa Int(x) o Fixed(x)");
            if (IS_ARR(t)) {
                value(a);
                w(0x4A80);                             /* tst.l d0 */
                w(0x6704);                             /* beq.s +4: nil da 0 */
                w(0x2040);                             /* movea.l d0,a0 */
                w(0x2010);                             /* move.l (a0),d0: sus elementos */
                push_d0();
            } else {
                push_value(a);
            }
        }
        for (i = 0; i < m; i++) touched |= 1u << bk->out_reg[i];
        save = touched & 0x7CFC;                       /* d2-d7, a2-a6 */
        for (i = 0; i < 16; i++)
            if (save & 1u << i) {
                ns++;
                rmask |= 1u << (15 - i);
            }
        if (save) {
            w(0x48E7);                                 /* movem.l ...,-(sp) */
            w((int)rmask);
            sp_depth += 4 * ns;
        }
        if (fsave) {
            int nf = 0;
            for (i = 0; i < 8; i++) nf += (fsave >> i) & 1;
            w(0xF227);                                 /* fmovem.x ...,-(sp) */
            w(0xE000 | (int)fsave);
            sp_depth += 12 * nf;
            ns += 3 * nf;                              /* (los huecos de las entradas, más arriba) */
        }
        for (i = 0; i < k; i++) {
            int r = bk->in_reg[i];
            w((r < 8 ? 0x202F : 0x206F) | (r & 7) << 9);   /* move.l off(sp),dN / movea.l off(sp),aN */
            w(4 * ns + 4 * (k - 1 - i));
        }
        {
            AsmOut ao;
            uint32_t sbase[S_NSEC];
            int sct;
            memset(&ao, 0, sizeof ao);
            ao.base[S_DATA] = sbase[S_DATA] = ((uint32_t)obj->data.n + 3) & ~3u;
            ao.base[S_CHIP] = sbase[S_CHIP] = ((uint32_t)obj->chip.n + 3) & ~3u;
            ao.base[S_BSS] = sbase[S_BSS] = (obj->bss + 3) & ~3u;
            ao.base[S_CHIPBSS] = sbase[S_CHIPBSS] = (obj->chipbss + 3) & ~3u;
            asm_assemble(bk, &ao, cpu020, fpu881, asm_const, asm_sym);
            if (ao.calign > 2) {
                /* cnop en el código: nops delante, que resolve_fixups quita hasta que el bloque empieza alineado */
                AsmAlign al;
                for (i = 0; i < ao.calign - 2; i += 2) w(0x4E71);
                al.label = new_label();
                al.align = ao.calign;
                def_label(al.label);
                VEC_PUSH(asm_aligns, al);
            }
            base = (uint32_t)obj->code.n;
            buf_bytes(&obj->code, ao.sec[S_CODE].p, ao.sec[S_CODE].n);
            /* las secciones de datos, a los hunks del programa (alineadas a 4) */
            for (sct = S_DATA; sct < S_NSEC; sct++) {
                uint32_t n = (uint32_t)ao.sec[sct].n;
                if (!n) continue;
                if (sct == S_DATA || sct == S_CHIP) {
                    Buf *d = sct == S_DATA ? &obj->data : &obj->chip;
                    while (d->n < sbase[sct]) buf_byte(d, 0);
                    buf_bytes(d, ao.sec[sct].p, n);
                } else if (sct == S_BSS) {
                    obj->bss = sbase[sct] + n;
                } else {
                    obj->chipbss = sbase[sct] + n;
                }
            }
            for (i = 0; i < ao.relocs.n; i++) {
                AsmReloc *r = &ao.relocs.v[i];
                int to = asm_hunk(r->to), fidx = -1, lab = -1;
                const char *sym = NULL;
                if (r->to == S_EXT) {
                    if (r->ext >= ASM_BASE) {
                        static char *bsym[8];
                        int k = r->ext - ASM_BASE;
                        if (!bsym[k]) {
                            bsym[k] = xmalloc(strlen(asm_bases[k]) + 2);
                            bsym[k][0] = '_';
                            strcpy(bsym[k] + 1, asm_bases[k]);
                        }
                        sym = bsym[k];
                    } else {
                        fidx = r->ext - 1;
                        if (!needed[fidx]) needed[fidx] = 1;
                        lab = func_label[fidx];
                    }
                } else if (r->to == S_CODE) {
                    lab = new_label();
                    label_put(lab, (nlong)(base + r->off));
                }
                if (r->from == S_CODE) {
                    uint32_t at = base + r->at;
                    if (lab >= 0) {
                        /* al código: con una etiqueta de dashc, que se mueve si el código de antes cambia de tamaño
                           (relax_branches) */
                        Fixup f;
                        f.at = at;
                        f.label = lab;
                        f.abs = 1;
                        f.size = 2;
                        FIXUP_PUSH(f);
                        add_reloc(at, HK_CODE, NULL);
                    } else if (sym) {
                        add_reloc(at, -1, sym);
                    } else {
                        put_long(obj->code.p + at, sbase[r->to] + r->off);
                        add_reloc(at, to, NULL);
                    }
                } else {
                    int from = asm_hunk(r->from);
                    uint32_t at = sbase[r->from] + r->at;
                    SecReloc sr;
                    sr.from = from;
                    sr.off = at;
                    sr.hunk = sym ? -1 : lab >= 0 ? HK_CODE : to;
                    sr.sym = sym;
                    VEC_PUSH(obj->srelocs, sr);
                    if (lab >= 0) {
                        SecFix sf;
                        sf.hunk = from;
                        sf.off = at;
                        sf.label = lab;
                        VEC_PUSH(sec_fix, sf);
                    } else if (!sym) {
                        put_sec_long(from, at, sbase[r->to] + r->off);
                    }
                }
            }
            for (sct = 0; sct < S_NSEC; sct++) xfree(ao.sec[sct].p);
            xfree(ao.relocs.v);
        }
        for (i = 0; i < m; i++) {
            int r = bk->out_reg[i];
            w(0x2F40 | (r < 8 ? r : 8 | (r & 7)));     /* move.l rN,off(sp) */
            w(4 * ns + 4 * i);
        }
        if (fsave) {
            int nf = 0, rev = 0;
            for (i = 0; i < 8; i++)
                if (fsave & 1u << i) {
                    nf++;
                    rev |= 1 << (7 - i);
                }
            w(0xF21F);                                 /* fmovem.x (sp)+,... */
            w(0xD000 | rev);
            sp_depth -= 12 * nf;
            ns -= 3 * nf;
        }
        if (save) {
            w(0x4CDF);                                 /* movem.l (sp)+,... */
            w((int)save);
            sp_depth -= 4 * ns;
        }
        if (!m) pop_args(rs);
        forget_d0();
        d0_stored = (uint32_t)-1;
        flags_at = (uint32_t)-1;
    }
    return TY_VOID;
#endif
}

#ifdef DASH_A64
#ifdef DASH_X64
#define FFI_WIN x64_win
#define FFI_NREGS (x64_win ? 4 : 6)
#else
#define FFI_WIN 0
#define FFI_NREGS 8
#endif
/* @extern(..., byval) (E3): los campos del struct t, que han de ser de 1 a 4 Int (hasta 16 bytes de int de C) */
static int byval_fields(Func *f, int t, Node *n)
{
    Struct *st = &prog->structs.v[t - TY_STRUCT];
    int j;
    if (st->fields.n < 1 || st->fields.n > 4)
        fatal_node(n, "@extern %s: un struct por valor tiene de 1 a 4 campos Int (%s tiene %d)", f->name, st->name,
                   st->fields.n);
    for (j = 0; j < st->fields.n; j++)
        if (st->fields.v[j].type != TY_INT)
            fatal_node(n, "@extern %s: un struct por valor solo lleva campos Int (%s.%s no lo es)", f->name, st->name,
                       st->fields.v[j].name);
    return st->fields.n;
}

/* el struct de a, por valor: sus words palabras (la primera, arriba), o en Windows con más de 8 bytes, la
   dirección de una copia temporal */
static void byval_push(Node *a, int nf, int words)
{
    int w;
    value(a);
    push_d0();                                         /* el objeto */
    if (FFI_WIN && nf > 2) {
        push_word(nf);
        push_sp_off(SLOT);
        rt_call("_dl_byval_copy", 2, 1);
        store_d0_arg(0);
        return;
    }
    if (words == 2) push_d0();                         /* (otro hueco: el objeto, debajo de la primera palabra) */
    for (w = words - 1; w >= 0; w--) {
        push_word(w);
        push_word(nf);
        push_sp_off(SLOT * 2);
        rt_call("_dl_byval_word", 3, 0);
        store_d0_arg(w);
    }
}

/* lo que devuelve por valor: un struct nuevo (temporal) con sus campos; d0 y la segunda palabra (rdx, x1) o, con
   big, la dirección de la copia */
static void byval_ret(int si, int nf, int big)
{
    if (big) push_d0();
    else ffi_ret_pair();
    push_word(nf);
    push_label(desc_label[si]);
    push_word(struct_bytes(nf));
    rt_call("_dl_rc_alloc_obj", 2, 1);
    push_d0();
    rt_call(big ? "_dl_byval_from_mem" : "_dl_byval_from", big ? 3 : 4, 0);
}
#endif

static const char *type_word(int t);
static int count_assigns(NodeList *l, const char *name);

/* ¿todo lo que se asigna a name en el cuerpo es un número escrito o una cuenta? (un for cuenta números) */
static int only_numbers(NodeList *l, const char *name)
{
    int i;
    for (i = 0; i < l->n; i++) {
        Node *n = l->v[i];
        if ((n->kind == S_ASSIGN || n->kind == S_VAR) && !strcmp(n->name, name) &&
            (!n->a || (n->a->kind != E_INT && n->a->kind != E_BIN && n->a->kind != E_NEG))) return 0;
        if (!only_numbers(&n->x->body, name) || !only_numbers(&n->x->els, name)) return 0;
    }
    return 1;
}

/* g(4) con g un Int. Una función guardada en una variable es también un Int (su dirección), así que solo es un error lo
   que seguro que es un número: una constante, un parámetro ": Int" o una variable que solo recibe números. El analizador de
   --gcc sabe cuál es Func y lo dice siempre */
static void check_callable(Node *n, Var v)
{
    int i, idx = inl_stack.n ? inl_stack.v[inl_stack.n - 1] : -1;
    Func *f = idx >= 0 ? &prog->funcs.v[idx] : NULL;
    NodeList *body = f ? &f->body : &prog->main;
    if (v.type != TY_INT) return;
    for (i = 0; f && i < f->params.n; i++)
        if (!strcmp(f->params.v[i].name, n->name)) {
            if (f->params.v[i].sext)
                fatal_node(n, "%s no es una función: es un Int; un parámetro que recibe una función se declara %s: Func",
                           n->name, n->name);
            return;
        }
    if (find_local(n->name) ? count_assigns(body, n->name) && only_numbers(body, n->name) : v.kind == V_CONST)
        fatal_node(n, "%s no es una función: es un Int", n->name);
}

static int gen_call(Node *n)
{
    int i, idx;
    Func *f;
    if (!strncmp(n->name, "__dash_asm", 10)) return gen_asm(n);
    f = find_func(n->name, &idx);
    if (!f && (idx = find_struct(n->name)) >= 0) return gen_new(n, idx, 0);
    if (!f && lookup(n->name).kind != V_NONE) {
        /* g(4) con g una variable Func: la función a la que apunta, como una de C (Int) */
        Var v = lookup(n->name);
        if (v.type != TY_INT && v.type != TY_VOID && v.type != TY_NIL)   /* (Func es un Int: un número no se distingue) */
            fatal_node(n, "%s no es una función: es %s", n->name, type_word(v.type));
        check_callable(n, v);
        for (i = n->args.n - 1; i >= 0; i--) {
            value(n->args.v[i]);
            lend(n->args.v[i], n, i, -1);
            push_d0();
        }
        v = lookup(n->name);
        load_var(0, &v);
        call_d0(n->args.n);
        pop_args(n->args.n);
        forget_d0();
        return TY_INT;
    }
    if (!f) return gen_builtin(n);
    if (n->args.n != f->params.n)
        fatal_node(n, "%s pide %d argumentos y se le dan %d", n->name, f->params.n, n->args.n);
    for (i = 0; i < n->args.n; i++)
        if (!f->params.v[i].untyped) check_value_type(n->args.v[i], f->params.v[i].type, "%s: el argumento %d", n->name, i + 1);
    if (f->native == 2) {
        /* @extern: la función de C de lo de @link, como una del runtime (los argumentos en la pila, de
           derecha a izquierda; lo devuelto en d0); un texto que devuelve se copia a un temporal de Dash */
        char *sym = c_symbol(f->name);
#ifdef DASH_A64
        /* (64 bits: un Float o un Double va en los registros de coma flotante; un Double, con sus bits. Con byval,
           un struct va por valor: sus campos Int como los int de C seguidos, en una o dos palabras de 8 bytes
           (Windows: hasta 8 bytes en una; más, una copia por su dirección)) */
        unsigned fmask = 0;
        int cslot[33], cn[33], nc, ri = 0, big_ret = 0;
        if (n->args.n > 32) fatal_node(n, "@extern %s: más de 32 argumentos", f->name);
        if (f->byval && IS_STRUCT(f->ret))
            big_ret = FFI_WIN && byval_fields(f, f->ret, n) > 2;   /* (Windows: la dirección del resultado, delante) */
        nc = big_ret;
        for (i = 0; i < n->args.n; i++) {
            int pt = f->params.v[i].type, k = 1;
            if (f->byval && IS_STRUCT(pt) && !FFI_WIN) {
                k = (byval_fields(f, pt, n) + 1) / 2;
                if (k == 2 && ri == FFI_NREGS - 1)
                    fatal_node(n, "@extern %s: un struct de más de 8 bytes que no cabe en los registros (aún no)", f->name);
            }
            cslot[i] = nc;
            cn[i] = k;
            nc += k;
            if (pt != TY_FLOAT && pt != TY_DOUBLE) ri += k;
        }
        for (i = n->args.n - 1; i >= 0; i--) {
            int pt = f->params.v[i].type;
            if (pt == TY_FLOAT) {
                float_value(n->args.v[i]);
                push_d0();
                fmask |= 1u << cslot[i];
            } else if (pt == TY_DOUBLE) {
                dbl_value(n->args.v[i]);
                push_d0();
                rt_call("_dl_dbits", 1, 0);
                push_d0();
                fmask |= 1u << cslot[i];
            } else if (f->byval && IS_STRUCT(pt)) {
                byval_push(n->args.v[i], byval_fields(f, pt, n), cn[i]);
            } else push_value(n->args.v[i]);
        }
        if (big_ret) {
            rt_call("_dl_byval_buf", 0, 1);            /* (16 bytes para el resultado, temporales) */
            push_d0();
        }
        call_ffi(sym, nc, fmask);
        pop_args(nc);
        if (f->ret == TY_FLOAT) ffi_ret_float();
        else if (f->ret == TY_DOUBLE) {
            ffi_ret_double();
            push_d0();
            rt_call("_dl_dfrombits", 1, 1);
        } else if (f->byval && IS_STRUCT(f->ret)) {
            byval_ret(f->ret - TY_STRUCT, byval_fields(f, f->ret, n), big_ret);
            forget_d0();
            return f->ret;
        }
#else
        if (f->byval) fatal_node(n, "@extern %s: los structs por valor (byval) son del escritorio (en el Amiga, con --gcc)", f->name);
        for (i = n->args.n - 1; i >= 0; i--) push_value(n->args.v[i]);
        rt_call(sym, n->args.n, 0);
#endif
        if (f->ret == TY_STR) {
            push_d0();
            rt_call("_dl_str_tmpcopy_c", 1, 1);
        } else if (f->ret == TY_BOOL) {
            c_bool();
        } else if (f->ret == TY_INT && !f->ret_ptr) {
            c_int_result();                            /* (un int de C: en 64 bits, los 32 de arriba sin definir) */
        }
        forget_d0();
        return f->ret;
    }
    if (f->native) {
        /* el envoltorio dn_nombre de la librería (runtime/gen_lib.py) */
        char *sym = xmalloc(strlen(f->name) + 5);
        strcpy(sym, "_dn_");
        strcat(sym, f->name);
        if (!runtime_has(sym))
            fatal_at(f->line, f->col, "@native %s: Dash 2.0 no admite C en los programas (solo el de lib/amiga)", f->name);
        for (i = n->args.n - 1; i >= 0; i--) push_value(n->args.v[i]);
        rt_call(sym, n->args.n, 0);
        return f->ret == TY_VOID ? TY_VOID : f->ret;
    }
    if (can_inline(idx)) {
        Node *e = try_subst(n, &idx);
        if (e) {
            VEC_PUSH(sub_stack, idx);
            need_value(n, gen_expr(e));
            sub_stack.n--;
            return f->ret;                             /* el tipo de la función, no el de e */
        }
        return gen_inline(n, f, idx, -1, 0);
    }
    for (i = n->args.n - 1; i >= 0; i--) {
        Node *a = n->args.v[i], *in = a->kind == E_NN ? a->a : a;   /* (self de un método: comprobado) */
        if (f->params.v[i].type == TY_FLOAT && expr_type(a) != TY_FLOAT) {
            float_value(a);                            /* un Int a un parámetro Float */
            push_d0();
        } else if (f->params.v[i].type == TY_DOUBLE && expr_type(a) != TY_DOUBLE) {
            dbl_value(a);                              /* un Int o un Float a un parámetro Double */
            push_d0();
        } else if (f->params.v[i].type == TY_FIXED && expr_type(a) != TY_FIXED) {
            fix_value(a);                              /* un Int o un literal a un parámetro Fixed */
            push_d0();
        } else if (in->kind == E_FIELD || in->kind == E_INDEX || in->kind == E_CALL || in->kind == E_MCALL ||
                   (in->kind == E_VAR && !find_local(in->name))) {
            if (field_ready(a) && !lend_needed(in, n, i, idx)) {
                push_value(a);
                continue;
            }
            value(a);
            lend(in, n, i, idx);
            push_d0();
        } else {
            push_value(a);
        }
    }
    call_label(func_label[idx], n->args.n);
    pop_args(n->args.n);
    if (!needed[idx]) needed[idx] = 1;               /* 2: ya generada */
    if (!fx_lent(idx) && (IS_STRLIKE(f->ret) || IS_OBJ(f->ret))) made_tmp = 1;   /* lo devuelto es un temporal de aquí */
    return f->ret;
}

/* d0, lo que da la llamada n, de tipo t: si es prestado y algo que se calcula a la vez puede liberarlo (fx_risks), una
   copia o una referencia temporales */
static int fx_own(Node *n, int t)
{
    if (n->op && fx_borrows(n)) {
        push_d0();
        rt_call(IS_STRLIKE(t) ? "_dl_str_ret" : "_dl_obj_lend", 1, 1);
    }
    return t;
}

/* Un texto o un objeto de un campo, una lista, un diccionario o una global que algo que se calcula después en la misma
   instrucción puede soltar (gl[0] + f(), con f cambiando gl; op, de fx_risks): una copia o una referencia temporales */
static int gen_expr(Node *n)
{
    int h = hoists.n, l = locals.n, t;
    ord_begin(n);
    t = gen_expr_1(n);
    if (hoists.n > h) {
        ord_end(h);
        locals_cut(l);
    }
    if (n->op && (n->kind == E_VAR || n->kind == E_FIELD || n->kind == E_INDEX)) {
        push_d0();
        rt_call(IS_STRLIKE(t) ? "_dl_str_tmpcopy" : "_dl_obj_lend", 1, 1);
    }
    return t;
}

static int gen_expr_1(Node *n)
{
    nlong k;
    Var v;

    if (repl_var(n, &v)) {
        load_var(0, &v);
        return v.type;
    }
    if (n->kind != E_CMP && n->kind != E_AND && n->kind != E_OR && n->kind != E_NOT && fold(n, &k)) {
        load_imm(0, k);
        return fold_type(n);
    }
    switch (n->kind) {
    case E_STR:
        load_str_lit(n->x->str, n->x->len);
        return TY_STR;
    case E_NIL:
        load_imm(0, 0);
        return TY_NIL;
    case E_FLOAT:
        load_imm(0, n->val);
        return TY_FLOAT;
    case E_INTERP:
        gen_interp(n);
        return TY_STR;
    case E_INDEX:
        if (expr_type(n->a) == TY_STR) return gen_str_index(n);
        if (IS_ARR(expr_type(n->a))) return gen_arr_index(n);
        if (IS_DICT(expr_type(n->a))) return gen_dict_get(n);
        fatal_node(n, "aquí no se puede usar [ ]");
        return TY_VOID;
    case E_SLICE:
        if (expr_type(n->a) == TY_STR) return gen_str_slice(n);
        if (IS_ARR(expr_type(n->a))) return gen_arr_slice(n);
        fatal_node(n, "aquí no se puede usar [ : ]");
        return TY_VOID;
    case E_FIELD: {
        int t, wm = window_member(n);
        if (IS_APTR(expr_type(n->a))) {
            /* un campo de una @amiga struct: con su tamaño y signo; un struct anidado o una tabla, su dirección */
            AField *f = amiga_field(expr_type(n->a), n->name, n);
            value(n->a);
            move_d0_a0();
            if (f->kind == AF_STRUCT || f->kind == AF_TABLE) amiga_addr(f->off);
            else if (f->kind == AF_SCALAR) amiga_load(f->off, ascalar_size(f->scalar), ascalar_signed(f->scalar));
            else amiga_load(f->off, 4, 0);
            return amiga_field_type(f);
        }
        if (wm >= 0) {
            /* Win.width...: de la ventana abierta (puede haber cambiado) o de su definición, como ./dash */
            int wi = find_window(n->a->name);
            load_imm(0, wm);
            push_d0();
            push_label(win_desc_label[wi]);            /* el descriptor */
            push_data_long(win_off[wi]);               /* la ventana */
            rt_call("_dl_win_member", 3, 0);
            return wm == 4 ? TY_STR : TY_INT;
        }
        t = gen_struct_field(n);
        if (t >= 0) return t;
        return gen_field(n);
    }
    case E_NN: {
        int t = gen_expr(n->a);
        int saved = cur_line;
        cur_line = n->line;
        if (!not_nil(n->a)) {
            nil_check();
            nn_checked(n->a);
        }
        cur_line = saved;
        return t;
    }
    case E_LIST:
        gen_list(n, 0);
        return expr_type(n);
    case E_DICT:
        return gen_dict(n);
    case E_MCALL:
        if (IS_ARR(expr_type(n->a))) return gen_list_method(n);
        if (IS_STRUCT(expr_type(n->a))) return fx_own(n, gen_method(n, expr_type(n->a)));
        if (IS_DICT(expr_type(n->a))) return fx_own(n, gen_dict_method(n));
        if (expr_type(n->a) == TY_INT && !strcmp(n->name, "abs") && !n->args.n) {
            /* x.abs(): el abs() de C, como ./dash */
            need_value(n->a, gen_expr(n->a));
            abs_d0();
            return TY_INT;
        }
        if (expr_type(n->a) == TY_STR)      /* s.ends_with(":"): como ./dash --gcc (lo vio distro32) */
            fatal_node(n, "los textos no tienen el método .%s(): se usan las funciones str_*, con el texto como "
                       "primer argumento", n->name);
        if (expr_type(n->a) >= TY_INT && expr_type(n->a) <= TY_FIXED && expr_type(n->a) != TY_NIL)
            fatal_node(n, "los números y los Bool no tienen el método .%s()", n->name);
        fatal_node(n, "(sin --gcc) .%s() aún no está", n->name);
        return TY_VOID;
    case E_VAR:
        v = lookup(n->name);
        if (v.kind == V_NONE) {
            if (check_mode && check_is_poisoned(n->name)) check_quiet();
            fatal_node(n, "la variable %s no existe", n->name);
        }
        load_var(0, &v);
        return v.type;
    case E_FUNCREF: {
            int idx;
            Func *fn = find_func(n->name, &idx);
            if (fn && !fn->native) {
                /* una función como valor (mui_canvas_on_draw(lienzo, pinta)...): su dirección; la llaman
                   como a una de C, que es como van las de dashc */
                load_label(func_label[idx]);
                if (!needed[idx]) needed[idx] = 1;
                return TY_INT;
            }
            if (fn && fn->native == 2) {
                /* una de @extern: la dirección de su símbolo de C (un puntero a función para otro C, o la función
                   de un task_start) */
                char *sym = c_symbol(fn->name);
                load_sym(sym);
                return TY_INT;
            }
            fatal_node(n, "%s: una función de @native no puede ir como valor", n->name);
            return TY_VOID;
        }
    case E_CALL: {
        nlong k;
        if (amiga_const(n, &k)) {                      /* sizeof, offsetof de una @amiga struct */
            load_imm(0, k);
            return TY_INT;
        }
        return fx_own(n, gen_call(n));
    }
    case E_ACAST:
        /* Ptr X(dirección): una dirección de 32 bits (en DashOS, con ceros arriba) */
        value(n->a);
        zext_d0();
        return aptr_of(n->name, n->line, n->col);
    case E_NEG:
        if (expr_type(n->a) == TY_DOUBLE) {
            args_to_stack(&n->a, 1, NULL);
            rt_call("_dl_d_neg", 1, 1);
            return TY_DOUBLE;
        }
        if (expr_type(n->a) == TY_FLOAT) {
            value(n->a);
            float_neg();
            return TY_FLOAT;
        }
        value(n->a);
        neg_d0();
        return expr_type(n->a) == TY_FIXED ? TY_FIXED : TY_INT;
    case E_BNOT:
        value(n->a);
        not_d0();
        return TY_INT;
    case E_CMP:
        set_cc(gen_compare(n));
        return TY_BOOL;
    case E_INRANGE:
    case E_IN:
        gen_in(n);
        return TY_BOOL;
    case E_NOT:
    case E_AND:
    case E_OR: {
        int f = new_label(), done = new_label();
        gen_branch(n, f, 0);
        set_ne();                                      /* 1 */
        branch(CC_T, done);
        def_label(f);
        zero_d0();
        def_label(done);
        return TY_BOOL;
    }
    case E_BIN:
        if (n->op == P_PLUS && (expr_type(n->a) == TY_STR || expr_type(n->b) == TY_STR)) {
            gen_concat(n);
            return TY_STR;
        }
        if (n->op == P_PLUS && IS_ARR(expr_type(n))) {
            /* a + b de listas: una nueva con las dos (DashArray_concat) */
            Node *a[2];
            a[0] = n->a;
            a[1] = n->b;
            args_to_stack(a, 2, NULL);
            rt_call("_dl_arr_concat", 2, 1);
            return expr_type(n);
        }
        if (expr_type(n) == TY_DOUBLE) {
            /* a op b con algún Double: dl_d_op(a, b, op), una caja nueva */
            dbl_op_args(n, 0);
            rt_call("_dl_d_op", 3, 1);
            return TY_DOUBLE;
        }
        if (expr_type(n) == TY_FLOAT) {
            /* a op b con algún Float: __addsf3, __subsf3, __mulsf3, __divsf3 */
            Node *a[2];
            static const char conv[2] = {2, 2};
            a[0] = n->a;
            a[1] = n->b;
            args_to_stack(a, 2, conv);
            rt_call(n->op == P_PLUS ? "___addsf3" : n->op == P_MINUS ? "___subsf3" :
                    n->op == P_STAR ? "___mulsf3" : "___divsf3", 2, 0);
            return TY_FLOAT;
        }
        if (expr_type(n) == TY_FIXED) {
            /* Fixed, como ./dash: Fixed * Fixed y Fixed / Fixed, el runtime (64 bits); * y / por un Int, la
               cuenta de enteros; + - y %, los dos como Fixed */
            int fa = expr_type(n->a) == TY_FIXED, fb = expr_type(n->b) == TY_FIXED;
            if ((n->op == P_STAR && fa && fb) || (n->op == P_SLASH && !(fa && !fb))) {
                Node *a[2];
                static const char conv[2] = {4, 4};
                a[0] = n->a;
                a[1] = n->b;
                args_to_stack(a, 2, conv);
                rt_call(n->op == P_STAR ? "_dl_fx_mul" : "_dl_fx_div", 2, 0);
                return TY_FIXED;
            }
            if (n->op == P_STAR || n->op == P_SLASH) {
                gen_binary(n);                         /* (Fixed * Int, Int * Fixed, Fixed / Int) */
                return TY_FIXED;
            }
            if (fa && fb) {
                gen_binary(n);
                return TY_FIXED;
            }
            {
                /* + - % con un Int: ese lado, Fixed(lado) */
                Node c = *n, wrap;
                memset(&wrap, 0, sizeof wrap); wrap.x = &node_no_ext;
                wrap.kind = E_CALL;
                wrap.name = "Fixed";
                wrap.line = n->line;
                wrap.col = n->col;
                wrap.file = n->file;
                NL_PUSH(wrap.args, fa ? n->b : n->a);
                if (fa) c.b = &wrap;
                else c.a = &wrap;
                gen_binary(&c);
                xfree(wrap.args.v);
                return TY_FIXED;
            }
        }
        if (expr_type(n->a) == TY_FLOAT || expr_type(n->b) == TY_FLOAT ||
            expr_type(n->a) == TY_DOUBLE || expr_type(n->b) == TY_DOUBLE)
            fatal_node(n, "este operador no es para Float ni Double");
        gen_binary(n);
        return TY_INT;
    }
    fatal_node(n, "expresión no admitida");
    return TY_VOID;
}

/* x in (a..b): todo enteros; con a y b fijos y x una variable (n->c, del parser), a <= x and x <= b */
static Node *in_const(Node *n)
{
    int i, t;
    nlong a, b;
    for (i = 0; i < 4; i++) {
        t = expr_type(i < 3 ? n->args.v[i] : n->a);
        if (t != TY_INT && t != TY_CHAR && t != TY_BOOL)
            fatal_node(n, "x in (a..b) es para enteros (Int() pasa a entero un Float o un Fixed)");
    }
    if (!n->x->c || !fold(n->args.v[0], &a) || !fold(n->args.v[1], &b)) return NULL;
    if (a > b && !n->x->c->val) {
        /* (10..1): de 1 a 10 */
        Node *lo = n->x->c->a->b;
        n->x->c->a->b = n->x->c->b->b;
        n->x->c->b->b = lo;
    }
    n->x->c->val = 1;   /* ya ordenado */
    return n->x->c;
}

/* x in (a..b step s), x in lista, x in texto, x in diccionario (lo pidió David Martínez): 1 o 0 en d0 */
static void gen_in(Node *n)
{
    int t, e;
    if (n->kind == E_INRANGE) {
        int i;
        Node *c = in_const(n);
        if (c) {
            value(c);
            return;
        }
        for (i = 2; i >= 0; i--) push_value(n->args.v[i]);
        push_value(n->a);
        rt_call("_dl_in_range", 4, 0);
        forget_d0();
        return;
    }
    t = expr_type(n->b);
    if (t == TY_STR) {
        Node *c;
        if (expr_type(n->a) == TY_CHAR) {
            push_value(n->a);
            push_value(n->b);
            rt_call("_dl_str_has_char", 2, 0);
            forget_d0();
            return;
        }
        c = node_alloc();
        *c = *n;
        c->kind = E_CALL;
        c->name = "str_contains";
        c->a = c->b = NULL;
        memset(&c->args, 0, sizeof c->args);
        NL_PUSH(c->args, n->b);
        NL_PUSH(c->args, n->a);
        value(c);
        return;
    }
    if (IS_DICT(t)) {
        Node *c = node_alloc();
        *c = *n;
        c->kind = E_MCALL;
        c->name = "has";
        c->a = n->b;
        c->b = NULL;
        memset(&c->args, 0, sizeof c->args);
        NL_PUSH(c->args, n->a);
        value(c);
        return;
    }
    if (!IS_ARR(t)) fatal_node(n, "\"in\" necesita una lista, un texto, un diccionario o un rango (a..b)");
    e = t == TY_ARR + TY_VOID ? TY_INT : t - TY_ARR;
    if (e == TY_DOUBLE) {
        dbl_value(n->a);
        push_d0();
    } else if (e == TY_FLOAT) {
        float_value(n->a);
        push_d0();
    } else if (e == TY_FIXED) {
        fix_value(n->a);
        push_d0();
    } else {
        push_value(n->a);
    }
    push_value(n->b);
    rt_call(e == TY_STR ? "_dl_list_has_str" : e == TY_DOUBLE ? "_dl_list_has_dbl" : "_dl_list_has", 2, 0);
    forget_d0();
}

/* salta a label si n es verdadero (when_true) o falso */
static void gen_branch_1(Node *n, int label, int when_true);

static void gen_branch(Node *n, int label, int when_true)
{
    int h = hoists.n, l = locals.n;
    if (n->kind == E_CALL) ord_begin(n);
    gen_branch_1(n, label, when_true);
    if (hoists.n > h) {
        ord_end(h);
        locals_cut(l);
    }
}

static void gen_branch_1(Node *n, int label, int when_true)
{
    nlong k;
    Var v;
    switch (n->kind) {
    case E_NOT:
        gen_branch(n->a, label, !when_true);
        return;
    case E_AND:
        if (when_true) {
            int skip = new_label();
            gen_branch(n->a, skip, 0);
            gen_branch(n->b, label, 1);
            def_label(skip);
        } else {
            gen_branch(n->a, label, 0);
            gen_branch(n->b, label, 0);
        }
        return;
    case E_OR:
        if (when_true) {
            gen_branch(n->a, label, 1);
            gen_branch(n->b, label, 1);
        } else {
            int skip = new_label();
            gen_branch(n->a, skip, 1);
            gen_branch(n->b, label, 0);
            def_label(skip);
        }
        return;
    case E_CMP: {
        int cc = gen_compare(n);
        /* x != nil, x == nil: en uno de los dos caminos, x no es nil */
        Node *x = expr_type(n->b) == TY_NIL ? n->a : expr_type(n->a) == TY_NIL ? n->b : NULL;
        if (x && (n->op == P_NE) == when_true) {
            uint64_t before = nn_cur;
            nn_checked(x);
            branch(cc ^ !when_true, label);
            nn_cur = before;
            return;
        }
        branch(when_true ? cc : cc ^ 1, label);        /* cc ^ 1: la condición contraria */
        if (x) nn_checked(x);
        return;
    }
    case E_INRANGE: {
        Node *c = in_const(n);
        if (c) {
            gen_branch(c, label, when_true);
            return;
        }
        break;
    }
    case E_CALL: {
        int idx;
        Func *f;
        Node *e = try_subst(n, &idx);
        if (e) {
            VEC_PUSH(sub_stack, idx);
            gen_branch(e, label, when_true);
            sub_stack.n--;
            return;
        }
        /* copiada en modo salto si acaba en "return valor" (así todo camino devuelve algo) */
        f = find_func(n->name, &idx);
        if (f && n->args.n == f->params.n && can_inline(idx) && f->body.n &&
            f->body.v[f->body.n - 1]->kind == S_RETURN && f->body.v[f->body.n - 1]->a) {
            gen_inline(n, f, idx, label, when_true);
            return;
        }
        break;
    }
    }
    if (fold(n, &k)) {
        if ((k != 0) == when_true) branch(CC_T, label);
        return;
    }
    if (n->kind == E_VAR && simple(n, &v)) {
        if (!flags_for(&v, CC_NE)) tst_ea(&v);
    }
    else {
        value(n);
        tst_d0();
    }
    branch(when_true ? CC_NE : CC_EQ, label);
}

/* ---- instrucciones ---- */
static void gen_block(NodeList *b);

static int refs(Node *n, const char *name);
static int list_refs(NodeList *l, const char *name);

/* v = k */
static void set_imm(Var *v, nlong k)
{
    if (v->kind == V_REG) load_imm(v->reg, k);
    else if (v->kind == V_AREG && !k) clear_areg(v->reg);
    else {
        load_imm(0, k);
        store_d0(v);
    }
}

static Var declare_slot(const char *name, int type, int *slot)
{
    Var v = declare(name, type);
    *slot = locals.v[locals.n - 1].slot;
    return v;
}

/* i * k en el cuerpo de un for, con k fijo y caro de multiplicar */
typedef struct { Node *n; nlong k; } Mult;
#define MAX_MULTS 16
#define MAX_SR 3

/* las variables de n no cambian en el cuerpo */
static int stable(Node *n, NodeList *body)
{
    if (!n) return 1;
    if (n->kind == E_VAR && list_assigns(body, n->name)) return 0;
    return stable(n->a, body) && stable(n->b, body);
}

#define MAX_INV 6

/* ¿e no cambia en el cuerpo de un for? Literales, constantes y variables locales que el cuerpo no asigna (ni la
   del for), y +, -, *, / y el signo de ellas. Las globales no: una función que llama el cuerpo podría cambiarlas */
static int loop_inv(Node *e, NodeList *body, const char *ivar)
{
    Local *lc;
    switch (e->kind) {
    case E_FLOAT: case E_INT: return 1;
    case E_NEG: return loop_inv(e->a, body, ivar);
    case E_VAR:
        lc = find_local(e->name);
        return lc && strcmp(e->name, ivar) && !list_assigns(body, e->name);
    case E_BIN:
        return (e->op == P_PLUS || e->op == P_MINUS || e->op == P_STAR || e->op == P_SLASH) &&
               loop_inv(e->a, body, ivar) && loop_inv(e->b, body, ivar);
    default: return 0;
    }
}

/* Las operaciones de Float del cuerpo que no cambian en él (las más grandes): se calculan una vez antes del bucle
   (gcc lo hace igual por el camino por C). Sin efectos ni errores (dividir por cero da infinito), así que da igual
   que el cuerpo no llegue a ejecutarlas */
static void find_float_inv(Node *n, NodeList *body, const char *ivar, Node **inv, int *ninv)
{
    int i;
    if (!n || *ninv >= MAX_INV) return;
    if (n->kind == E_BIN && (n->op == P_PLUS || n->op == P_MINUS || n->op == P_STAR || n->op == P_SLASH) &&
        expr_type(n) == TY_FLOAT && loop_inv(n, body, ivar) && !(n->a->kind == E_FLOAT && n->b->kind == E_FLOAT)) {
        inv[(*ninv)++] = n;
        return;
    }
    find_float_inv(n->a, body, ivar, inv, ninv);
    find_float_inv(n->b, body, ivar, inv, ninv);
    find_float_inv(n->x->c, body, ivar, inv, ninv);
    for (i = 0; i < n->args.n; i++) find_float_inv(n->args.v[i], body, ivar, inv, ninv);
    for (i = 0; i < n->x->body.n; i++) find_float_inv(n->x->body.v[i], body, ivar, inv, ninv);
    for (i = 0; i < n->x->els.n; i++) find_float_inv(n->x->els.v[i], body, ivar, inv, ninv);
}

static void find_mults(Node *n, const char *name, NodeList *body, Mult *m, int *nm)
{
    Node *o = NULL;
    nlong k;
    int i;
    if (!n || *nm >= MAX_MULTS) return;
    if (n->kind == E_BIN && n->op == P_STAR) {
        if (n->a->kind == E_VAR && !strcmp(n->a->name, name)) o = n->b;
        else if (n->b->kind == E_VAR && !strcmp(n->b->name, name)) o = n->a;
        if (o && fold(o, &k) && stable(o, body) && popcount(k < 0 ? 0u - (uint32_t)k : (uint32_t)k) >= 2) {
            m[*nm].n = n;
            m[*nm].k = k;
            (*nm)++;
            return;
        }
    }
    find_mults(n->a, name, body, m, nm);
    find_mults(n->b, name, body, m, nm);
    find_mults(n->x->c, name, body, m, nm);
    for (i = 0; i < n->args.n; i++) find_mults(n->args.v[i], name, body, m, nm);
    for (i = 0; i < n->x->body.n; i++) find_mults(n->x->body.v[i], name, body, m, nm);
    for (i = 0; i < n->x->els.n; i++) find_mults(n->x->els.v[i], name, body, m, nm);
}

/* Un for con el número de vueltas conocido al empezar (el cuerpo no cambia i) lleva
   un contador aparte que acaba con dbra, y el índice solo existe si el cuerpo lo lee.
   i * k se lleva sumando paso * k en un hueco. Si no, se compara i con el final. */
static void gen_for(Node *n)
{
    nlong from = 0, to = 0, step = 1, count = -1;
    int down = 0, top = new_label(), cont = new_label(), done = new_label(), test = -1;
    int step_known = 1, from_known, end_known, counted, use_i;
    int i_slot = -1, end_slot = -1, step_slot = -1, cnt_slot = -1, repl_base = repls.n;
    int nm = 0, nsr = 0, i, j;
    Mult m[MAX_MULTS];
    nlong sr_k[MAX_SR];
    int sr_slot[MAX_SR];
    Node *inv[MAX_INV];
    int ninv = 0, inv_slot[MAX_INV];
    Var vi, vend, vstep, vc, sr_v[MAX_SR];
    Loop lp;
    MarkScope ms;

    if (n->x->c && !fold(n->x->c, &step)) step_known = 0;
    if (step_known && step < 0) down = 1;
    from_known = fold(n->a, &from);
    end_known = fold(n->b, &to);
    /* sin paso, (5..1) cuenta hacia atrás si los dos extremos son literales o
       constantes (no variables, aunque se sepa su valor) */
    fold_literal = 1;
    if (!n->x->c && fold(n->a, &from) && fold(n->b, &to) && from > to) {
        down = 1;
        step = -1;
    }
    fold_literal = 0;
    fold(n->a, &from);
    fold(n->b, &to);
    if (step_known && step == 0) fatal_node(n, "el paso del for no puede ser 0");

    counted = step_known && !list_assigns(&n->x->body, n->name);
    if (counted && from_known && end_known) {
        long long c = 0;
        if (down ? from >= to : from <= to)
            c = down ? ((long long)from - to) / -step + 1 : ((long long)to - from) / step + 1;
        if (c < 1 || c > 0xFFFFFFFFLL) counted = 0;     /* ninguna vuelta: como siempre */
        else count = (nlong)c;
    } else if (counted && step != 1 && step != -1) {
        counted = 0;
    }

    ms = mark_begin();
    enter_scope();
    if (step_known) {
        for (i = 0; i < n->x->body.n; i++) find_mults(n->x->body.v[i], n->name, &n->x->body, m, &nm);
        for (i = 0; i < nm; i++) {
            for (j = 0; j < nsr && sr_k[j] != m[i].k; j++)
                ;
            if (j == nsr) {
                if (nsr == MAX_SR) continue;
                sr_k[nsr++] = m[i].k;
            }
            add_repl(m[i].n, -1, 0);                   /* el hueco, más abajo */
        }
    }
    use_i = !counted || !from_known || refs(n->b, n->name) || (n->x->c && refs(n->x->c, n->name)) ||
            list_refs(&n->x->body, n->name);

    if (use_i) {
        if (!from_known) value(n->a);
        vi = declare_slot(n->name, TY_INT, &i_slot);
        if (from_known) set_imm(&vi, from);
        else store_d0(&vi);
        if (counted && from_known && end_known) {
            /* el cuerpo no cambia i: sus valores están entre los extremos */
            Local *lc = &locals.v[locals.n - 1];
            lc->ranged = 1;
            lc->lo = from < to ? from : to;
            lc->hi = from < to ? to : from;
        }
    }
    for (j = 0; j < nsr; j++) {
        sr_v[j] = declare_slot("", TY_INT, &sr_slot[j]);   /* "": no se puede nombrar */
        if (from_known) {
            set_imm(&sr_v[j], (nlong)(int32_t)((uint32_t)from * (uint32_t)sr_k[j]));
        } else {
            load_var(0, &vi);
            mul_const(sr_k[j], -1);
            store_d0(&sr_v[j]);
        }
    }
    for (i = repl_base; i < repls.n; i++) {
        Mult *mm = NULL;
        for (j = 0; j < nm; j++)
            if (m[j].n == repls.v[i].n) mm = &m[j];
        for (j = 0; j < nsr; j++)
            if (sr_k[j] == mm->k) repls.v[i].slot = sr_slot[j];
    }
    for (i = repl_base; i < repls.n; i++)
        if (repls.v[i].slot < 0) repls.v[i--] = repls.v[--repls.n];   /* sin hueco (más de MAX_SR) */
    /* los Float que no cambian en el cuerpo, en huecos (antes de reservar los del contador) */
    for (i = 0; i < n->x->body.n; i++) find_float_inv(n->x->body.v[i], &n->x->body, n->name, inv, &ninv);
    for (j = 0; j < ninv; j++) {
        Var vv;
        float_value(inv[j]);
        vv = declare_slot("", TY_FLOAT, &inv_slot[j]);
        store_d0(&vv);
        add_repl(inv[j], inv_slot[j], 0);
        repls.v[repls.n - 1].type = TY_FLOAT;
    }

    if (counted) {
        if (count >= 0) {
            vc = declare_slot("", TY_INT, &cnt_slot);
            set_imm(&vc, count - 1);
        } else {
            /* vueltas - 1 = fin - inicio (o al revés); ninguna si es negativo */
            value(n->b);
            if (from_known) {
                if (from) sub_imm(from);
                else tst_d0();
            } else {
                sub_ea(&vi);
            }
            branch(down ? CC_GT : CC_LT, done);
            if (down) neg_d0();
            vc = declare_slot("", TY_INT, &cnt_slot);
            store_d0(&vc);
        }
    } else {
        if (end_known) {
            vend.kind = V_CONST;
            vend.val = to;
        } else {
            value(n->b);
            vend = declare_slot("", TY_INT, &end_slot);
            store_d0(&vend);
        }
        if (!step_known) {
            value(n->x->c);
            vstep = declare_slot("", TY_INT, &step_slot);
            store_d0(&vstep);
        }
    }

    enter_loop(&n->x->body);
    /* las veces que se usan en cada vuelta: comparar, contar e incrementar */
    if (i_slot >= 0) use_slot(i_slot);
    if (end_slot >= 0) use_slot(end_slot);
    if (step_slot >= 0) use_slot(step_slot);
    if (cnt_slot >= 0) use_slot(cnt_slot);
    for (j = 0; j < nsr; j++) use_slot(sr_slot[j]);
    for (j = 0; j < ninv; j++) use_slot(inv_slot[j]);

    /* sin contador, la comparación va al final: una vuelta es cuerpo, incremento y un salto */
    if (!counted) {
        test = new_label();
        branch(CC_T, test);
        nn_enter(top, NULL);
    }
    def_label(top);
    mark_release(&ms);
    if (auto_brk && body_calls(&n->x->body)) brk_check();   /* con llamadas: Ctrl-C (no cuesta nada a su lado) */
    lp.brk = done;
    lp.cont = cont;
    enter_scope();
    lp.depth = depth;
    lp.sp = sp_depth;
    VEC_PUSH(loops, lp);
    gen_block(&n->x->body);
    loops.n--;
    leave_scope();

    def_label(cont);
    if (use_i) {
        if (!step_known) {
            if (vi.kind == V_REG) add_to_reg(vi.reg, &vstep);
            else {
                load_var(0, &vstep);
                op_reg_to(0, 0, &vi);                  /* i += d0 */
            }
        } else {
            add_imm_ea(step, &vi);
        }
    }
    for (j = 0; j < nsr; j++) add_imm_ea((nlong)(int32_t)((uint32_t)step * (uint32_t)sr_k[j]), &sr_v[j]);
    if (counted) {
        loop_count(&vc, top, count < 0 || count > 65536);
    } else {
        int pass_n, neg = new_label();
        def_label(test);
        if (!step_known) {
            /* el paso se sabe al ejecutar: su signo dice el sentido, como en ./dash */
            tst_ea(&vstep);
            branch(CC_MI, neg);
        }
        for (pass_n = 0; pass_n < (step_known ? 1 : 2); pass_n++) {
            if (pass_n) def_label(neg);
            if (vend.kind == V_CONST) cmp_imm_ea(vend.val, &vi);
            else if (vi.kind == V_REG) cmp_reg_ea(vi.reg, &vend);
            else {
                load_var(0, &vi);
                cmp_reg_ea(0, &vend);
            }
            branch(pass_n || down ? CC_GE : CC_LE, top);
            if (!step_known && !pass_n) branch(CC_T, done);
        }
    }
    def_label(done);
    repls.n = repl_base;
    leave_loop();
    leave_scope();
    mark_end(&ms);
}

/* qué es un nombre, sin contarlo como uso */
static int lookup_kind(const char *name)
{
    Local *lc = find_local(name);
    if (!lc) return V_GLOBAL;
    if (lc->slot < 0) return V_CONST;
    return slot_reg.v[lc->slot] >= 0 ? V_REG : V_LOCAL;
}

/* ¿lee n la variable name? (lo que se lee de un hueco no cuenta) */
static int refs(Node *n, const char *name);

static int list_refs(NodeList *l, const char *name)
{
    int i;
    for (i = 0; i < l->n; i++)
        if (refs(l->v[i], name)) return 1;
    return 0;
}

static int refs(Node *n, const char *name)
{
    if (!n || is_repl(n)) return 0;
    if ((n->kind == E_VAR || n->kind == S_FOR) && !strcmp(n->name, name)) return 1;
    return refs(n->a, name) || refs(n->b, name) || refs(n->x->c, name) || list_refs(&n->args, name) ||
           list_refs(&n->x->body, name) || list_refs(&n->x->els, name);
}

static int has_call(Node *n)
{
    int i;
    if (!n) return 0;
    if (n->kind == E_CALL) return 1;
    for (i = 0; i < n->args.n; i++)
        if (has_call(n->args.v[i])) return 1;
    return has_call(n->a) || has_call(n->b) || has_call(n->x->c);
}

/* e como suma de términos con signo; self: si sale la variable name sumando (una vez) */
#define MAX_TERMS 16
static int collect_terms(Node *e, const char *name, Node **t, int *neg, int *nt, int sign, int *self)
{
    if (e->kind == E_BIN && (e->op == P_PLUS || e->op == P_MINUS))
        return collect_terms(e->a, name, t, neg, nt, sign, self) &&
               collect_terms(e->b, name, t, neg, nt, e->op == P_MINUS ? -sign : sign, self);
    if (e->kind == E_VAR && !strcmp(e->name, name) && sign > 0 && !*self) {
        *self = 1;
        return 1;
    }
    if (*nt >= MAX_TERMS) return 0;
    t[*nt] = e;
    neg[*nt] = sign < 0;
    (*nt)++;
    return 1;
}

/* v = v op t, con op = add, sub, and u or (índice en las tablas) */
static void op_into(int op, Var *v, Node *t)
{
    Var s;
    if (t && simple(t, &s) && s.kind != V_CONST) {
        if (v->kind == V_REG) {
            op_to_reg(op, v->reg, &s, -1);
            return;
        }
        if (s.kind == V_REG) { op_reg_to(op, s.reg, v); return; }
        load_var(0, &s);
    } else if (t) {
        int x;
        value(t);
        if ((x = take_move_to_d0()) >= 0) {             /* el valor está en dX: sin pasar por d0 */
            if (v->kind == V_REG) op_to_reg(op, v->reg, NULL, x);
            else op_reg_to(op, x, v);
            return;
        }
    }
    if (v->kind == V_REG) op_to_reg(op, v->reg, NULL, 0);
    else op_reg_to(op, 0, v);
}

/* v = v op e: la operación directamente sobre la variable. Una suma de varios
   términos (v = v + a - b...) se hace término a término. */
static int gen_update(Node *n)
{
    Node *e = n->a, *other;
    Var v;
    nlong k;
    int op, kind = lookup_kind(n->name);
    if (e->kind != E_BIN) return 0;
    op = e->op;
    if (op == P_PLUS || op == P_MINUS) {
        Node *t[MAX_TERMS];
        int neg[MAX_TERMS], nt = 0, self = 0, i;
        if (!collect_terms(e, n->name, t, neg, &nt, 1, &self) || !self) return 0;
        for (i = 0; i < nt; i++)
            if (refs(t[i], n->name) || (kind != V_REG && kind != V_LOCAL && has_call(t[i]))) return 0;
        v = lookup(n->name);
        if (v.kind == V_NONE || v.kind == V_CONST) return 0;
        for (i = 0; i < nt; i++) {
            if (i) v = lookup(n->name);                /* cuenta cada uso */
            if (fold(t[i], &k)) add_imm_ea(neg[i] ? (nlong)(int32_t)(0u - (uint32_t)k) : k, &v);
            else op_into(neg[i], &v, t[i]);
        }
        return 1;
    }
    if (e->a->kind == E_VAR && !strcmp(e->a->name, n->name)) other = e->b;
    else if (commutative(op) && e->b->kind == E_VAR && !strcmp(e->b->name, n->name)) other = e->a;
    else return 0;
    if (op == P_SLASH && kind == V_REG && fold(other, &k) && k > 1 && pow2(k) && pow2(k) <= 8) {
        /* x = x / 2^s en su registro: redondea hacia cero como divmod_pow2 */
        int sh = pow2(k);
        v = lookup(n->name);
        reg_div_pow2(&v, sh);
        return 1;
    }
    if (op == P_CARET || op == P_SHL || op == P_SHR) {
        /* solo con una constante; los desplazamientos, solo en un registro */
        if (!fold(other, &k)) return 0;
        if (op != P_CARET && (kind != V_REG || k < 1 || k > 8)) return 0;
    } else if (op != P_AMP && op != P_BAR) {
        return 0;
    }
    if (refs(other, n->name)) return 0;
    v = lookup(n->name);
    if (v.kind == V_NONE || v.kind == V_CONST) return 0;
    if (fold(other, &k)) {
        op_imm_into(op, k, &v);
        return 1;
    }
    op_into(op == P_AMP ? 2 : 3, &v, other);
    return 1;
}

/* Las constantes grandes (sin moveq) que se comparan en la condición de un bucle van
   en un registro antes de empezar, si queda alguno: cmp.l dN,dM en vez de cmpi.l. */
static void hoist_consts(Node *c)
{
    nlong k;
    Node *side;
    if (c->kind == E_NOT) hoist_consts(c->a);
    if (c->kind == E_AND || c->kind == E_OR) {
        hoist_consts(c->a);
        hoist_consts(c->b);
    }
    if (c->kind != E_CMP) return;
    if (fold(c->b, &k) && !fold(c->a, &k)) side = c->b;
    else if (fold(c->a, &k) && !fold(c->b, &k)) side = c->a;
    else return;
    fold(side, &k);
    if (k >= -128 && k <= 127) return;
    {
        int slot = new_slot_opt(0, 1);
        if (pass == 2 && slot_reg.v[slot] >= 0) load_imm(slot_reg.v[slot], k);
        add_repl(side, slot, 1);
    }
}

/* veces que se asigna a name en el cuerpo (un for también asigna) */
static int count_assigns(NodeList *l, const char *name)
{
    int i, c = 0;
    for (i = 0; i < l->n; i++) {
        Node *n = l->v[i];
        if ((n->kind == S_ASSIGN || n->kind == S_VAR || n->kind == S_FOR) && !strcmp(n->name, name)) c++;
        c += count_assigns(&n->x->body, name) + count_assigns(&n->x->els, name);
    }
    return c;
}

/* el cuerpo de la función que se está generando o copiando */
static NodeList *cur_body(void)
{
    int idx = inl_stack.v[inl_stack.n - 1];
    return idx < 0 ? &prog->main : &prog->funcs.v[idx].body;
}

static int lookup_global(const char *name)
{
    unsigned h = name_hash(name);
    return first_global_h(name, h, 1) >= 0 || first_const_h(name, h) >= 0;
}

/* ¿se sabe que la condición c se cumple al llegar al bucle? (v op k, con el rango de v) */
static int true_at_entry(Node *c)
{
    Node *vn;
    Local *lc;
    nlong k, lo, hi;
    int op;
    if (c->kind != E_CMP) return 0;
    op = c->op;
    if (fold(c->b, &k) && c->a->kind == E_VAR) vn = c->a;
    else if (fold(c->a, &k) && c->b->kind == E_VAR) {
        vn = c->b;
        op = op == P_LT ? P_GT : op == P_GT ? P_LT : op == P_LE ? P_GE : op == P_GE ? P_LE : op;
    } else return 0;
    if (!var_range(vn, &lo, &hi)) {
        if (!(lc = find_local(vn->name)) || lc->slot < 0 || !lc->entry || lc->entry_loops != loops.n) return 0;
        lo = lc->lo;
        hi = lc->hi;
    }
    switch (op) {
    case P_NE: return lo > k || hi < k;
    case P_EQ: return lo == k && hi == k;
    case P_LT: return hi < k;
    case P_LE: return hi <= k;
    case P_GT: return lo > k;
    case P_GE: return lo >= k;
    }
    return 0;
}

static int has_continue(NodeList *l)
{
    int i;
    for (i = 0; i < l->n; i++)
        if (l->v[i]->kind == S_CONTINUE || has_continue(&l->v[i]->x->body) || has_continue(&l->v[i]->x->els)) return 1;
    return 0;
}

/* ¿es s "v = v + d" (o v - d, d + v) con d fijo? Devuelve d (0 si no) */
static nlong step_of(Node *s, const char *v)
{
    Node *e = s->a;
    nlong d;
    if (s->kind != S_ASSIGN || strcmp(s->name, v) || e->kind != E_BIN) return 0;
    if (e->op == P_PLUS && e->a->kind == E_VAR && !strcmp(e->a->name, v) && fold(e->b, &d)) return d;
    if (e->op == P_PLUS && e->b->kind == E_VAR && !strcmp(e->b->name, v) && fold(e->a, &d)) return d;
    if (e->op == P_MINUS && e->a->kind == E_VAR && !strcmp(e->a->name, v) && fold(e->b, &d)) return -d;
    return 0;
}

static void gen_block(NodeList *b);

/* while v < fin con un solo "v = v + 1" en el cuerpo (fuera de los if) y sin continue:
   cada vuelta suma 1, así que las vueltas (fin - v) se saben al entrar y el bucle acaba
   con dbra, como un for. Igual con v > fin y v = v - 1, y con <= y >=. Solo si el
   contador tiene registro; si no, devuelve 0 sin haber generado nada. */
static int gen_counted_while(Node *n)
{
    Node *c = n->a, *vn, *end;
    Local *lc;
    nlong k;
    int op, up, i, inc = 0, slot, top, done;
    Var vv, vc;
    Loop lp;
    MarkScope ms;
    if (c->kind != E_CMP) return 0;
    op = c->op;
    /* v es el lado que cambia en el cuerpo */
    if (c->a->kind == E_VAR && !fold(c->a, &k) && count_assigns(&n->x->body, c->a->name) == 1) {
        vn = c->a;
        end = c->b;
    } else if (c->b->kind == E_VAR && !fold(c->b, &k)) {
        vn = c->b;
        end = c->a;
        op = op == P_LT ? P_GT : op == P_GT ? P_LT : op == P_LE ? P_GE : op == P_GE ? P_LE : op;
    } else {
        return 0;
    }
    if (op != P_LT && op != P_LE && op != P_GT && op != P_GE) return 0;
    up = op == P_LT || op == P_LE;
    if (!(lc = find_local(vn->name)) || lc->slot < 0) return 0;
    if (!fold(end, &k)) {
        Local *le;
        if (end->kind != E_VAR || !(le = find_local(end->name)) || le->slot < 0 ||
            list_assigns(&n->x->body, end->name) || !strcmp(end->name, vn->name)) return 0;
    }
    if (count_assigns(&n->x->body, vn->name) != 1 || has_continue(&n->x->body)) return 0;
    for (i = 0; i < n->x->body.n; i++)
        if (step_of(n->x->body.v[i], vn->name) == (up ? 1 : -1)) inc = 1;
    if (!inc) return 0;

    slot = new_slot_opt(0, 1);
    if (pass == 2 && slot_reg.v[slot] < 0) return 0;
    top = new_label();
    done = new_label();
    ms = mark_begin();
    /* vueltas - 1: fin - v (- 1 con <) o v - fin (- 1 con >); ninguna si no llega */
    value(end);
    simple(vn, &vv);
    sub_ea(&vv);                                       /* fin - v */
    switch (op) {
    case P_LT: branch(CC_LE, done); sub_imm(1); break;
    case P_LE: branch(CC_LT, done); break;
    case P_GT: branch(CC_GE, done); neg_d0(); sub_imm(1); break;
    default: branch(CC_GT, done); neg_d0(); break;
    }
    vc = slot_var(slot, TY_INT);
    store_d0(&vc);
    use_slot(slot);
    enter_loop(&n->x->body);
    use_slot(slot);
    /* si en la segunda pasada el hueco se queda sin registro, el bucle va con su condición (S_WHILE), que lee
       el fin en cada vuelta: tiene que seguir vivo en todo el bucle (si no, su registro lo toma otra variable) */
    if (pass == 1 && end->kind == E_VAR) {
        Local *le = find_local(end->name);
        if (le && le->slot >= 0) use_slot(le->slot);
    }
    def_label(top);
    mark_release(&ms);
    if (auto_brk && body_calls(&n->x->body)) brk_check();   /* con llamadas: Ctrl-C (no cuesta nada a su lado) */
    lp.brk = done;
    lp.cont = -1;                                      /* no hay continue */
    enter_scope();
    lp.depth = depth;
    lp.sp = sp_depth;
    VEC_PUSH(loops, lp);
    gen_block(&n->x->body);
    leave_scope();
    loops.n--;
    use_slot(slot);
    if (vc.kind == V_REG) loop_count(&vc, top, 1);
    def_label(done);
    leave_loop();
    mark_end(&ms);
    return 1;
}

/* r = a + b o r = a - b de enteros, con r en un registro y a y b simples (ninguno lee r): se calcula en el registro
   de r, sin pasar por d0 (como gcc). 0: no es el caso */
static int assign_in_reg(Node *n)
{
    Node *e = n->a;
    Var v, va, vb;
    nlong k;
    if (e->kind != E_BIN || (e->op != P_PLUS && e->op != P_MINUS) || expr_type(e) != TY_INT) return 0;
    v = lookup(n->name);
    if (v.kind != V_NONE && (v.kind != V_REG || v.type != TY_INT)) return 0;
    if (refs(e->b, n->name) || refs(e->a, n->name)) return 0;
    if (!simple(e->a, &va) || !simple(e->b, &vb)) return 0;
    if (va.kind != V_CONST && va.type != TY_INT && va.type != TY_CHAR) return 0;
    if (vb.kind != V_CONST && vb.type != TY_INT && vb.type != TY_CHAR) return 0;
    if (v.kind == V_NONE) {                            /* la primera asignación declara */
        v = declare(n->name, TY_INT);
        if (v.kind != V_REG) {                         /* sin registro: como siempre */
            value(e);
            store_d0(&v);
            return 1;
        }
        keep_alive(e->b);                              /* (b se lee después de poner a en la nueva) */
    }
    load_var(v.reg, &va);                              /* move.l a,dN */
    if (vb.kind == V_CONST) {
        k = e->op == P_PLUS ? vb.val : -vb.val;
        add_imm_ea(k, &v);
        if (!k) flags_set(v.reg, 1);
    } else {
        op_to_reg(e->op == P_PLUS ? 0 : 1, v.reg, &vb, -1);   /* dN += b o -= b */
    }
    return 1;
}

/* La pista de una parte de una unión: el largo de un literal; -2 un número, carácter o Bool pasado a texto (un
   texto de C: strlen, sin mirar cabecera); -1 lo demás */
static int join_hint(Node *p)
{
    int ty;
    if (p->kind == E_STR && p->x->len < 32768) return p->x->len;
    ty = expr_type(p);
    if (ty == TY_INT || ty == TY_CHAR || ty == TY_BOOL) return -2;
    return -1;
}

/* s = a + b + ... o s = "...#{x}..." (hasta 6 partes): dl_str_set_join_r escribe en el texto de s si cabe, sin
   el temporal de la unión ni su copia (como _dash_str_set_join del camino por C). 0: no es el caso */
static int str_set_join(Node *n, Node *e, int fresh)
{
    Node *parts[6], *x;
    char str[6];
    int np = 0, i;
    Var v;
    if (e->kind == E_INTERP) {
        if (e->args.n < 1 || e->args.n > 6) return 0;
        for (i = 0; i < e->args.n; i++) parts[i] = e->args.v[i];
        np = e->args.n;
    } else if (e->kind == E_BIN && e->op == P_PLUS && expr_type(e) == TY_STR) {
        for (x = e; x->kind == E_BIN && x->op == P_PLUS && expr_type(x) == TY_STR; x = x->a) {
            if (np >= 5) return 0;
            np++;
        }
        parts[0] = x;
        for (x = e, i = np; i > 0; x = x->a, i--) parts[i] = x->b;
        np++;
    } else return 0;
    if (np == 2 && parts[0]->kind == E_STR && parts[0]->x->len < 32768 && expr_type(parts[1]) == TY_INT) {
        /* literal + número: dl_str_cat_li_r(var, literal, largo, n) */
        value(parts[1]);
        push_d0();
        push_word(parts[0]->x->len);                      /* el largo */
        load_str_lit(parts[0]->x->str, parts[0]->x->len);
        push_d0();
        if (fresh) {
            push_word(0);                                  /* sin texto antes */
        } else {
            v = lookup(n->name);
            push_ea(&v);
        }
        rt_call("_dl_str_cat_li_r", 4, 0);
        goto guardar;
    }
    for (i = 0; i < np; i++) str[i] = 1;
    args_to_stack(parts, np, str);                     /* las partes, en la pila */
    if (np == 2) {
        /* dos partes: dl_str_cat2_r(var, pista a, pista b, a, b), con las partes ya en la pila */
        for (i = 1; i >= 0; i--) {
            push_word(join_hint(parts[i]));            /* su pista */
        }
        if (fresh) {
            push_word(0);
        } else {
            v = lookup(n->name);
            push_ea(&v);
        }
        rt_call("_dl_str_cat2_r", 5, 0);
        goto guardar;
    }
    reserve_args(np);                                  /* las pistas */
    for (i = 0; i < np; i++) store_arg_imm(i, join_hint(parts[i]));
    push_array(0, np, 1);                              /* las pistas (LONG) */
    push_array(SLOT * (np + 1), np, 0);                /* las partes */
    push_word(np);
    if (fresh) {
        push_word(0);                                  /* sin texto antes */
    } else {
        v = lookup(n->name);
        push_ea(&v);
    }
    rt_call("_dl_str_set_join_r", 4, 0);
    pop_args(2 * np);
guardar:
    if (fresh) {
        v = declare(n->name, TY_STR);
        locals.v[locals.n - 1].owned = 1;
    }
    store_d0(&v);
    return 1;
}

/* s = valor para una variable de texto: la variable es dueña de su texto; s = s + x añade
   en su sitio (_dash_str_append); una variable nueva empieza sin texto */
static void gen_str_assign(Node *n, int ty)
{
    Node *e = n->a;
    Local *lc = find_local(n->name);
    int fresh = n->kind == S_VAR || (!lc && !lookup_global(n->name));
    Var v;
    if (lc && lc->slot < 0) fatal_node(n, "%s es una constante", n->name);
    if (ty == TY_STR && !fresh && e->kind == E_BIN && e->op == P_PLUS && e->a->kind == E_VAR && !strcmp(e->a->name, n->name) &&
        !refs(e->b, n->name)) {
        str_value(e->b);
        push_d0();
        v = lookup(n->name);
        push_ea(&v);
        rt_call("_dl_str_append_r", 2, 0);
        store_d0(&v);
        return;
    }
    if ((lc || fresh) && is_lent(0, n->name)) {
        /* toma prestado el texto (nil, un literal o algo que cuelga de donde nada cambia): ni copia ni free */
        if (e->kind == E_NIL) load_imm(0, 0);
        else if (ty == TY_DOUBLE) dbl_value(e);
        else value(e);
        v = fresh ? declare(n->name, ty) : lookup(n->name);
        store_d0(&v);
        return;
    }
    if (fresh && e->kind == E_NIL) {
        v = declare(n->name, ty);
        locals.v[locals.n - 1].owned = 1;
        set_imm(&v, 0);
        return;
    }
    if (ty == TY_STR && e->kind == E_STR) {
        /* un literal se comparte (KEEP en su cabecera): fuera el texto de antes y ya está */
        if (!fresh) {
            v = lookup(n->name);
            push_ea(&v);
            rt_call("_dl_str_free", 1, 0);
        }
        value(e);
        if (fresh) {
            v = declare(n->name, ty);
            locals.v[locals.n - 1].owned = 1;
        }
        store_d0(&v);
        return;
    }
    if (ty == TY_STR && str_set_join(n, e, fresh)) return;
    if (ty == TY_DOUBLE && e->kind != E_NIL && (is_dbl_op(e) || !fresh)) {
        /* en la caja de la variable, sin pedir otra */
        int op = is_dbl_op(e);
        if (op) {
            dbl_op_args(e, 0);
        } else {
            dbl_value(e);
            push_d0();
        }
        if (fresh) {
            push_word(0);
        } else {
            v = lookup(n->name);
            push_ea(&v);
        }
        rt_call(op ? "_dl_d_assign_op" : "_dl_d_assign", op ? 4 : 2, 0);
        if (fresh) {
            v = declare(n->name, ty);
            locals.v[locals.n - 1].owned = 1;
        }
        store_d0(&v);
        return;
    }
    if (e->kind == E_NIL) load_imm(0, 0);
    else if (ty == TY_DOUBLE) dbl_value(e);            /* (una caja; un número, convertido) */
    else str_value(e);
    push_d0();
    if (fresh) {
        push_word(0);                                  /* sin texto antes */
    } else {
        v = lookup(n->name);
        push_ea(&v);
    }
    rt_call(may_be_tmp(e) ? "_dl_str_assign" : "_dl_str_assign_copy", 2, 0);
    if (fresh) {
        v = declare(n->name, ty);
        locals.v[locals.n - 1].owned = 1;
    }
    store_d0(&v);
}

/* Al empezar Main, las globales de texto toman su valor (una copia suya, como en ./dash) */
static void gen_global_inits(void)
{
    int i;
    for (i = 0; i < prog->globals.n; i++) {
        Global *g = &prog->globals.v[i];
        Var v;
        nlong k;
        v.kind = V_GLOBAL;
        v.off = global_off(i);
        v.type = global_type[i];
        if (g->init->kind == E_NIL) continue;
        list_hint(g->init, global_type[i]);            /* ([1, 2] en una [Double]: cajas, no Float) */
        if (IS_STRLIKE(global_type[i])) {
            if (global_type[i] == TY_DOUBLE) dbl_value(g->init);
            else str_value(g->init);
            push_d0();
            push_word(0);
            rt_call(is_tmp_expr(g->init) ? "_dl_str_assign" : "_dl_str_assign_copy", 2, 0);
        } else if (IS_OBJ(global_type[i])) {
            if (g->init->kind == E_LIST && g->init->args.n) gen_list(g->init, 1);
            else if (is_new_obj(g->init)) gen_new(g->init, find_struct(g->init->name), 1);
            else value(g->init);
            if (!is_new_obj(g->init)) {
                push_d0();
                rt_call("_dl_retain_r", 1, 0);         /* la global se queda con una referencia */
            }
        } else if (!fold(g->init, &k)) {
            value(g->init);
        } else {
            continue;                                  /* (ya en los datos) */
        }
        store_d0(&v);
    }
}

/* v = valor para una lista o un struct: cuenta de referencias (_dash_obj_set). Una lista
   literal nace con su referencia (DashArray_from_new) y la variable se la queda. */
static void gen_obj_assign(Node *n, int tt)
{
    Node *e = n->a;
    Local *lc = find_local(n->name);
    int fresh = n->kind == S_VAR || (!lc && !lookup_global(n->name)), lit = is_new_obj(e);
    Var v;
    if (lc && lc->slot < 0) fatal_node(n, "%s es una constante", n->name);
    if ((lc || fresh) && is_lent(1, n->name)) {
        /* toma prestado el objeto (algo que cuelga de donde nada cambia, o nil): sin referencia propia */
        value(e);
        v = fresh ? declare(n->name, tt) : lookup(n->name);
        store_d0(&v);
        return;
    }
    list_hint(e, tt);
    if (e->kind == E_LIST) gen_list(e, 1);
    else if (lit) gen_new(e, find_struct(e->name), 1);
    else value(e);
    if (fresh && (lit || e->kind == E_NIL)) {
        v = declare(n->name, tt);
        locals.v[locals.n - 1].owned = 2;
        store_d0(&v);
        return;
    }
    push_d0();
    if (fresh) {
        push_word(0);
    } else {
        v = lookup(n->name);
        push_ea(&v);
    }
    rt_call(lit ? "_dl_obj_assign_new" : "_dl_obj_assign", 2, 0);
    if (fresh) {
        v = declare(n->name, tt);
        locals.v[locals.n - 1].owned = 2;
    }
    store_d0(&v);
}

/* for x in lista: la lista sujeta (_dash_hold) mientras dura el bucle; x es el elemento
   (prestado: no es suyo) */
/* for c in texto: cada carácter (Char) hasta el 0, como ./dash; el texto de una variable se lee en cada vuelta
   y, si el cuerpo la cambia, cuenta el largo del principio. Otro texto, una copia suya. */
static void gen_foreach_str(Node *n)
{
    int top = new_label(), cont = new_label(), done = new_label(), src_slot = -1, idx_slot, len_slot = -1;
    int assigned = n->a->kind == E_VAR && list_assigns(&n->x->body, n->a->name);
    MarkScope ms;
    Loop lp;
    Var vs, vi, vl, vx;
    ms = mark_begin();
    enter_scope();
    if (n->a->kind == E_VAR) {
        vs = lookup(n->a->name);
    } else {
        value(n->a);
        push_d0();
        rt_call("_dl_str_dup", 1, 0);
        vs = declare_slot("", TY_STR, &src_slot);
        locals.v[locals.n - 1].owned = 1;              /* al acabar, _dl_str_free */
        store_d0(&vs);
    }
    vi = declare_slot("", TY_INT, &idx_slot);
    set_imm(&vi, 0);
    if (assigned) {
        load_var(0, &vs);
        push_d0();
        rt_call("_dl_str_len", 1, 0);
        vl = declare_slot("", TY_INT, &len_slot);
        store_d0(&vl);
    }
    enter_loop(&n->x->body);
    if (src_slot >= 0) use_slot(src_slot);
    use_slot(idx_slot);
    if (len_slot >= 0) use_slot(len_slot);
    def_label(top);
    mark_release(&ms);
    if (auto_brk && body_calls(&n->x->body)) brk_check();   /* con llamadas: Ctrl-C (no cuesta nada a su lado) */
    lp.brk = done;
    lp.cont = cont;
    enter_scope();
    lp.depth = depth;
    lp.sp = sp_depth;
    VEC_PUSH(loops, lp);
    use_slot(idx_slot);
    vi = slot_var(idx_slot, TY_INT);
    if (assigned) {
        use_slot(len_slot);
        vl = slot_var(len_slot, TY_INT);
        load_var(1, &vl);
        load_var(0, &vi);
        cmp_d0_d1();
        branch(CC_GE, done);
    }
    if (src_slot >= 0) {
        use_slot(src_slot);
        vs = slot_var(src_slot, TY_STR);
    }
    load_var(0, &vs);
    tst_d0();
    branch(CC_EQ, done);                               /* nil: ninguno */
    move_d0_a0();
    load_var(0, &vi);
    load_char();
    if (!assigned) branch(CC_EQ, done);                /* el 0 del final */
    vx = declare(n->name, TY_CHAR);
    store_d0(&vx);
    gen_block(&n->x->body);
    loops.n--;
    leave_scope();
    def_label(cont);
    use_slot(idx_slot);
    add_imm_ea(1, &vi);
    branch(CC_T, top);
    def_label(done);
    leave_loop();
    leave_scope();                                     /* la copia del texto */
    mark_end(&ms);
}

/* ---- for x in lista sin una referencia por vuelta (como ./dash, _loop_keeps_elements) ----
   El bucle sostiene la lista: un elemento solo se va si algo lo saca de una lista (pop, remove, clear, l[i] = y).
   Una función "conserva" si nunca lo hace, ni ella ni lo que llama (en su cuerpo una lista y un diccionario no se
   distinguen: cualquier x[i] = y, pop, remove o clear cuenta). Se calcula una vez (punto fijo). */
static char *keeps_fn;   /* por función: 1 conserva */

/* ¿pasa e una función de Dash como argumento (una retrollamada que el builtin puede llamar)? */
static int passes_func(Node *e)
{
    int i;
    for (i = 0; i < e->args.n; i++)
        if (e->args.v[i]->kind == E_FUNCREF) return 1;
    return 0;
}

static int call_keeps(Node *e)
{
    int idx, b;
    if (find_func(e->name, &idx)) {
        FIX_READ(idx);
        return keeps_fn[idx];
    }
    if (find_struct(e->name) >= 0) return 1;           /* un constructor: un objeto nuevo */
    if (passes_func(e)) return 0;
    if (!strncmp(e->name, "mui_", 4) || !strncmp(e->name, "ra_", 3)) return 0;   /* pueden llamar a Dash */
    if (!strcmp(e->name, "Int") || !strcmp(e->name, "Float") || !strcmp(e->name, "Double") ||
        !strcmp(e->name, "Fixed")) return 1;
    if ((b = find_builtin(e->name)) >= 0) return 1;
    return 0;                                          /* una Func, o algo que no se sabe */
}

/* Los puntos fijos de keeps_fn y de nofree (cada función, ¿conserva / no libera?): con una ronda tras otra por todas
   las funciones hasta que nada cambiaba, un programa grande daba muchas rondas. Ahora (fixpoint) se evalúa cada una y
   se apunta de qué otras leyó el valor (FIX_READ); cuando una pasa a 0 se vuelven a mirar solo las que la leyeron. El
   resultado es el mismo: los valores solo bajan y cada evaluación depende solo de lo que lee. */

static void fixpoint(char *val, int (*eval)(int i))
{
    int n = prog->funcs.n, i, k, *queue, qh = 0, qt = 0;
    char *inq = xmalloc(n + 1);
    struct { int *v; int n, cap; } *rdeps = xmalloc(sizeof(*rdeps) * (n + 1));
    queue = xmalloc(sizeof(int) * (n + 1));
    for (i = 0; i < n; i++)                            /* (una cola circular: cada función, como mucho una vez) */
        if (val[i]) {
            queue[qt++] = i;
            inq[i] = 1;
        }
    qt %= n + 1;
    while (qh != qt) {
        int r;
        i = queue[qh];
        qh = (qh + 1) % (n + 1);
        inq[i] = 0;
        if (!val[i]) continue;
        fix_reads.n = 0;
        fix_eval = 1;
        r = eval(i);
        fix_eval = 0;
        for (k = 0; k < fix_reads.n; k++) VEC_PUSH(rdeps[fix_reads.v[k]], i);
        if (!r) {
            val[i] = 0;
            for (k = 0; k < rdeps[i].n; k++) {
                int j = rdeps[i].v[k];
                if (val[j] && !inq[j]) {
                    inq[j] = 1;
                    queue[qt] = j;
                    qt = (qt + 1) % (n + 1);
                }
            }
        }
    }
    for (i = 0; i < n; i++) xfree(rdeps[i].v);
    xfree(rdeps);
    xfree(queue);
    xfree(inq);
}

/* los métodos por su nombre sin el struct ("Struct.name" -> "name"; "" las funciones sin punto): METHODS_FOR
   recorre, en orden, las funciones cuyo nombre de método puede ser ese (hay que comparar method_suffix) */
static struct { const char **v; int n, cap; } method_suffix;
static NameIdx idx_methods;

static void methods_sync(void)
{
    if (method_suffix.n != prog->funcs.n) {
        int i;
        method_suffix.n = 0;
        for (i = 0; i < prog->funcs.n; i++) {
            const char *dot = strchr(prog->funcs.v[i].name, '.');
            VEC_PUSH(method_suffix, dot ? dot + 1 : "");
        }
    }
    if (idx_methods.base != (const void *)method_suffix.v || idx_methods.n != method_suffix.n)
        nidx_sync(&idx_methods, method_suffix.v, sizeof(char *), 0, method_suffix.n);
}

/* ¿un método de ese nombre que no conserva? (sin tipos: todos los "Struct.name") */
static int method_keeps(const char *name)
{
    int i;
    methods_sync();
    NIDX_FOR(&idx_methods, name, i)
        if (!strcmp(method_suffix.v[i], name)) {
            FIX_READ(i);
            if (!keeps_fn[i]) return 0;
        }
    return 1;
}

static int node_keeps(Node *e, int any_index);

static int list_keeps(NodeList *l, int any_index)
{
    int i;
    for (i = 0; i < l->n; i++)
        if (!node_keeps(l->v[i], any_index)) return 0;
    return 1;
}

/* any_index: x[i] = y cuenta aunque x sea un diccionario (en el cuerpo de otra función no se sabe) */
static int node_keeps(Node *e, int any_index)
{
    if (!e) return 1;
    switch (e->kind) {
    case S_EVLOOP: case S_WINDOW: case S_ON: case S_STOP:
        return 0;
    case S_STORE:
        if (e->b->kind == E_INDEX && (any_index || !IS_DICT(expr_type(e->b->a)))) return 0;
        break;
    case E_MCALL:
        if (!strcmp(e->name, "pop") || !strcmp(e->name, "remove") || !strcmp(e->name, "clear")) {
            if (any_index || !IS_DICT(expr_type(e->a))) return 0;
        } else if (!method_keeps(e->name)) {
            return 0;
        }
        break;
    case E_CALL:
        if (!call_keeps(e)) return 0;
        break;
    }
    return node_keeps(e->a, any_index) && node_keeps(e->b, any_index) && node_keeps(e->x->c, any_index) &&
           list_keeps(&e->args, any_index) && list_keeps(&e->x->body, any_index) && list_keeps(&e->x->els, any_index);
}

static int keeps_eval(int i) { return list_keeps(&prog->funcs.v[i].body, 1); }

static void compute_keeps(void)
{
    int i;
    keeps_fn = xmalloc(prog->funcs.n + 1);
    for (i = 0; i < prog->funcs.n; i++) keeps_fn[i] = !prog->funcs.v[i].native;
    fixpoint(keeps_fn, keeps_eval);
}

/* ¿es name una variable de la función que se recorre (walk_types)? */
static int in_tenv(const char *name)
{
    int i;
    for (i = tenv.n - 1; i >= tenv_base; i--)
        if (tenv.v[i].name[0] == name[0] && !strcmp(tenv.v[i].name, name)) return 1;
    return 0;
}

typedef struct { char **v; int n, cap; } NameVec;
#include "efectos.c"
#include "orden.c"

/* ---- variables que toman prestado su valor, sin copia ni referencia propia ----
   Un texto u objeto que cuelga de algo que nada cambia mientras corre la función (efectos.c) no necesita copia ni
   referencia. Una variable así:
   - solo recibe nil, literales y cosas que cuelgan (a.b, l[i], d[k], d.get(k, x), o la cosa misma) de un parámetro que
     la función no cambia, de una global, de la variable de un for o de otra variable así;
   - y ninguno de los sitios por los que pasan está en W de la función (lo que puede escribir, ella o lo que llama).
   Se usa como un parámetro: quien la guarda, la devuelve o la pasa hace con ella lo mismo que con uno.
   (./dash tiene algo parecido, más corto: D66 y Lorraine D44)
 */
/* name recibe algo de la cadena chain (efectos.c; -1: algo nuevo, o no se sabe). loop: es la variable de un for, y list
   la cadena de su lista. El bucle sostiene la lista: x vale mientras dura si nada escribe sus elementos; y para que otra
   variable cuelgue de x, o devolverla, también tiene que valer la lista (LentName.leaf: no vale) */
typedef struct { char *name; unsigned hash; int chain, str, loop, list, fresh; } LentAssign;
typedef struct {
    struct { LentAssign *v; int n, cap; } as;
    NameVec lstr, lobj;
    IntVec rets;   /* las cadenas de lo que devuelve */
    int ch0, ch1;  /* sus cadenas en fx_ch */
} LentInfo;
static LentInfo *lent_info;

static int name_in(NameVec *v, const char *name)
{
    int i;
    for (i = 0; i < v->n; i++)
        if (!strcmp(v->v[i], name)) return 1;
    return 0;
}

static void lent_begin(void)
{
    lent_info = xmalloc(sizeof(LentInfo) * (prog->funcs.n + 1));
    memset(lent_info, 0, sizeof(LentInfo) * (prog->funcs.n + 1));
    fx_begin();
}

static void lent_add(LentInfo *li, char *name, int str, int chain, int loop, int list, int fresh)
{
    LentAssign la;
    la.name = name;
    la.hash = name_hash(name);
    la.chain = chain;
    la.str = str;
    la.loop = loop;
    la.list = list;
    la.fresh = fresh;
    VEC_PUSH(li->as, la);
}

/* walk_types (collect_set) con los tipos de las variables a mano: lo de cada sentencia de la función collect_fn */
static void collect_lent(Node *st)
{
    LentInfo *li;
    Func *f;
    int t;
    fx_scan_stmt(st);
    if (collect_fn < 0) return;
    li = &lent_info[collect_fn];
    f = &prog->funcs.v[collect_fn];
    fx_stmt(&fx[collect_fn], st);
    switch (st->kind) {
    case S_ASSIGN:
        if (param_index(f, st->name) >= 0) break;
        t = var_type(st->name);
        if (!in_tenv(st->name) && t != TY_VOID) break;     /* una global */
        if (t == TY_VOID) t = expr_type(st->a);
        if (IS_REF(t)) lent_add(li, st->name, IS_STRLIKE(t), fx_build(st->a, t), 0, -1, fx_fresh(st->a));
        break;
    case S_VAR:
        t = st->x->type;
        if (IS_REF(t)) lent_add(li, st->name, IS_STRLIKE(t), fx_build(st->a, t), 0, -1, fx_fresh(st->a));
        break;
    case S_FOREACH: {
        int c = -1, p;
        t = expr_type(st->a);
        if (!IS_ARR(t) || !IS_REF(t - TY_ARR)) break;
        if ((p = fx_elem(t)) >= 0 && !list_assigns(&st->x->body, st->name)) {
            FxChain q;
            memset(&q, 0, sizeof q);
            q.call = q.also = -1;
            q.at = fx_pl.n;
            q.n = 1;
            VEC_PUSH(fx_pl, p);
            c = fx_ch.n;
            VEC_PUSH(fx_ch, q);
        }
        lent_add(li, st->name, IS_STRLIKE(t - TY_ARR), c, 1, fx_build(st->a, t), 0);
        break;
    }
    case S_RETURN:
        if (st->a && IS_REF(f->ret)) VEC_PUSH(li->rets, fx_build(st->a, f->ret));
        break;
    }
}

typedef struct { int first, bad, leaf, loop, str, seen; } LentName;   /* un nombre distinto: su primera asignación */

/* de dónde cuelga lo que guarda la variable k (names) de la función i, que toma prestado su valor: a su fx_ret */
static void lent_ret_var(int i, LentName *names, int nn, int k, FxRet *r);

/* una cadena que devuelve la función i: a su fx_ret (r->lent 0 si no es prestado) */
static void lent_ret_chain(int i, LentName *names, int nn, int c, FxRet *r)
{
    IntVec pl;
    NameVec roots;
    int weak = 0, j, k;
    memset(&pl, 0, sizeof pl);
    memset(&roots, 0, sizeof roots);
    if (c < 0 || !fx_walk(c, &pl, &roots, &weak)) r->lent = 0;
    for (j = 0; j < pl.n && r->lent; j++) {
        for (k = 0; k < r->w.n; k++) if (r->w.v[k] == pl.v[j]) break;
        if (k == r->w.n) VEC_PUSH(r->w, pl.v[j]);
    }
    if (weak) r->weak = 1;
    for (j = 0; j < roots.n && r->lent; j++) {
        if ((k = param_index(&prog->funcs.v[i], roots.v[j])) >= 0) {
            if (param_set[i][k] || k > 31) r->lent = 0;
            else r->params |= (uint32_t)1 << k;
            continue;
        }
        for (k = 0; k < nn; k++) if (!strcmp(lent_info[i].as.v[names[k].first].name, roots.v[j])) break;
        if (k == nn || names[k].bad || names[k].leaf) r->lent = 0;
        else lent_ret_var(i, names, nn, k, r);
    }
    xfree(pl.v);
    xfree(roots.v);
}

static void lent_ret_var(int i, LentName *names, int nn, int k, FxRet *r)
{
    LentInfo *li = &lent_info[i];
    LentAssign *a = &li->as.v[names[k].first];
    int j;
    if (names[k].seen) return;
    names[k].seen = 1;
    for (j = 0; j < li->as.n && r->lent; j++)
        if (li->as.v[j].hash == a->hash && !strcmp(li->as.v[j].name, a->name)) {
            lent_ret_chain(i, names, nn, li->as.v[j].chain, r);
            if (li->as.v[j].loop && r->lent) lent_ret_chain(i, names, nn, li->as.v[j].list, r);
        }
}

/* las variables prestadas de la función i, y si lo que devuelve lo es (fx_ret), con lo que se sabe de las demás. 1: ha
   cambiado lo que devuelve */
static int lent_eval(int i)
{
    static IntVec pl, deps;                            /* deps: variable, la variable de la que cuelga ella (0) o su lista (1)... */
    static NameVec roots;
    LentInfo *li = &lent_info[i];
    Func *f = &prog->funcs.v[i];
    int j, k, m, n = li->as.n, nn = 0, changed, res = 0;
    LentName *names = NULL;
    li->lstr.n = li->lobj.n = 0;
    if (n) {
        int *var = xmalloc(sizeof(int) * n);
        names = xmalloc(sizeof(LentName) * n);
        deps.n = 0;
        for (j = 0; j < n; j++) {
            LentAssign *a = &li->as.v[j];
            for (k = 0; k < nn; k++)
                if (li->as.v[names[k].first].hash == a->hash && !strcmp(li->as.v[names[k].first].name, a->name)) break;
            if (k == nn) {
                memset(&names[nn], 0, sizeof *names);
                names[nn].first = j;
                names[nn].str = a->str;
                names[nn++].loop = a->loop;
            }
            var[j] = k;
            if (a->str != names[k].str || a->loop != names[k].loop) names[k].bad = 1;
        }
        for (j = 0; j < n; j++) {
            LentAssign *a = &li->as.v[j];
            int list;
            k = var[j];
            for (list = 0; list <= a->loop && !names[k].bad; list++) {
                int c = list ? a->list : a->chain, weak = 0, *no = list ? &names[k].leaf : &names[k].bad;
                pl.n = roots.n = 0;
                if (c < 0 || !fx_walk(c, &pl, &roots, &weak) || ((pl.n || weak) && fx_own_hits(i, pl.v, pl.n, weak))) {
                    *no = 1;
                    continue;
                }
                for (m = 0; m < roots.n && !*no; m++) {
                    int p = param_index(f, roots.v[m]), v;
                    if (p >= 0) {
                        if (param_set[i][p]) *no = 1;
                        continue;
                    }
                    for (v = 0; v < nn; v++) if (!strcmp(li->as.v[names[v].first].name, roots.v[m])) break;
                    if (v == nn) *no = 1;
                    else {
                        VEC_PUSH(deps, k);
                        VEC_PUSH(deps, v);
                        VEC_PUSH(deps, list);
                    }
                }
            }
        }
        do {
            changed = 0;
            for (j = 0; j < deps.n; j += 3) {
                int *no = deps.v[j + 2] ? &names[deps.v[j]].leaf : &names[deps.v[j]].bad;
                if ((names[deps.v[j + 1]].bad || names[deps.v[j + 1]].leaf) && !*no) *no = changed = 1;
            }
        } while (changed);
        for (k = 0; k < nn; k++)
            if (!names[k].bad) {
                char *name = li->as.v[names[k].first].name;
                if (names[k].str) VEC_PUSH(li->lstr, name);
                else VEC_PUSH(li->lobj, name);
            }
        xfree(var);
    }
    if (fx_ret[i].lent) {
        FxRet *r = &fx_ret[i];
        int w = r->w.n, weak = r->weak;
        uint32_t params = r->params;
        for (k = 0; k < nn; k++) names[k].seen = 0;
        for (j = 0; j < li->rets.n && r->lent; j++) lent_ret_chain(i, names, nn, li->rets.v[j], r);
        res = !r->lent || r->w.n != w || r->weak != weak || r->params != params;
    }
    xfree(names);
    return res;
}

/* ¿la llama algo que no es una llamada por su nombre (C, un puntero a función, una interfaz)? */
static int called_unseen(Func *f)
{
    int i, j;
    const char *dot = strchr(f->name, '.');
    if (f->native || f->as_value || f->exported) return 1;
    if (!dot) return 0;
    for (i = 0; i < prog->structs.n; i++) {
        Struct *s = &prog->structs.v[i];
        if (!s->iface) continue;
        for (j = 0; j < s->methods.n; j++)
            if (!strcmp(s->methods.v[j].name, dot + 1)) return 1;
    }
    return 0;
}

/* Con todo recogido: W cerrado y, hasta que nada cambie, qué variables toman prestado su valor y qué funciones lo
   devuelven (se empieza por que sí todas las que se puede; cada vuelta solo quita variables y funciones y añade sitios;
   cuando cambia lo que devuelve una, se vuelven a mirar las que la llaman) */
static void lent_end(void)
{
    int n = prog->funcs.n, i, j, qh = 0, qt = 0, *queue = xmalloc(sizeof(int) * (n + 1));
    char *inq = xmalloc(n + 1);
    IntVec *callers = xmalloc(sizeof(IntVec) * (n + 1));
    for (i = 0; i < n; i++)                            /* lo que escribe por una variable: si no es solo de lo que hace ella */
        for (j = 0; j < fx[i].lw.n; j++) {
            FxLocal *q = &fx[i].lw.v[j];
            LentInfo *li = &lent_info[i];
            int k, fresh = param_index(&prog->funcs.v[i], q->name) < 0, seen = 0;
            for (k = 0; k < li->as.n && fresh; k++)
                if (!strcmp(li->as.v[k].name, q->name)) {
                    seen = 1;
                    fresh = li->as.v[k].fresh;
                }
            if (!fresh || !seen) fx_write(&fx[i], q->place);
        }
    fx_close();
    memset(callers, 0, sizeof(IntVec) * (n + 1));
    for (i = 0; i < n; i++) {
        LentInfo *li = &lent_info[i];
        fx_ret[i].lent = IS_REF(prog->funcs.v[i].ret) && li->rets.n && !called_unseen(&prog->funcs.v[i]);
        for (j = li->ch0; j < li->ch1; j++) {
            int c = fx_ch.v[j].call;
            if (c >= 0 && (!callers[c].n || callers[c].v[callers[c].n - 1] != i)) VEC_PUSH(callers[c], i);
        }
        inq[i] = li->as.n || li->rets.n;
        if (inq[i]) queue[qt++] = i;
    }
    qt %= n + 1;
    while (qh != qt) {
        i = queue[qh];
        qh = (qh + 1) % (n + 1);
        inq[i] = 0;
        if (!lent_eval(i)) continue;
        for (j = 0; j < callers[i].n; j++) {
            int c = callers[i].v[j];
            if (inq[c]) continue;
            inq[c] = 1;
            queue[qt] = c;
            qt = (qt + 1) % (n + 1);
        }
    }
    for (i = 0; i < fx_risks.n; i++) {
        FxRisk *q = &fx_risks.v[i];
        if (fx_risky(q->chain, q->busy, q->nbusy)) q->n->op = 1;
    }
    for (i = 0; i < n; i++) xfree(callers[i].v);
    xfree(callers);
    xfree(queue);
    xfree(inq);
}

/* ¿name toma prestado su valor en la función que se genera ahora (obj: un objeto; si no, un texto)? */
static int is_lent(int obj, const char *name)
{
    int idx;
    if (!lent_info || !inl_stack.n) return 0;
    idx = inl_stack.v[inl_stack.n - 1];
    if (idx < 0 || idx >= prog->funcs.n) return 0;
    return name_in(obj ? &lent_info[idx].lobj : &lent_info[idx].lstr, name);
}

/* for x in lista: ¿puede el cuerpo sacar x de una lista? (si no, x va sin referencia propia) */
static int loop_keeps_elements(Node *n)
{
    if (!keeps_fn) compute_keeps();
    if (list_assigns(&n->x->body, n->name)) return 0;
    return list_keeps(&n->x->body, 0);
}

/* ---- for k in d.keys() por la tabla de d, sin hacer la lista de claves (como ./dash, _keys_in_place) ----
   d es una variable local o un parámetro (un diccionario de textos) y el cuerpo no puede quitar ninguna clave: no
   asigna d ni d[...], no llama a pop, remove ni clear, y solo llama a builtins sin retrollamadas, constructores y
   funciones que nunca sacan nada de una lista o diccionario (keeps_fn). k toma prestada cada clave; d se sostiene
   durante el bucle y su tabla se lee en cada vuelta. */
static int keys_body_ok(Node *e, const char *d)
{
    int i;
    if (!e) return 1;
    switch (e->kind) {
    case S_EVLOOP: case S_WINDOW: case S_ON: case S_STOP:
        return 0;
    case S_ASSIGN:
        if (!strcmp(e->name, d)) return 0;
        break;
    case S_STORE:
        if (e->b->kind == E_INDEX && e->b->a->kind == E_VAR && !strcmp(e->b->a->name, d)) return 0;
        break;
    case E_MCALL:
        if (!strcmp(e->name, "pop") || !strcmp(e->name, "remove") || !strcmp(e->name, "clear")) return 0;
        if (!method_keeps(e->name)) return 0;
        break;
    case E_CALL:
        if (!call_keeps(e)) return 0;
        break;
    }
    if (!keys_body_ok(e->a, d) || !keys_body_ok(e->b, d) || !keys_body_ok(e->x->c, d)) return 0;
    for (i = 0; i < e->args.n; i++)
        if (!keys_body_ok(e->args.v[i], d)) return 0;
    for (i = 0; i < e->x->body.n; i++)
        if (!keys_body_ok(e->x->body.v[i], d)) return 0;
    for (i = 0; i < e->x->els.n; i++)
        if (!keys_body_ok(e->x->els.v[i], d)) return 0;
    return 1;
}

static int keys_in_place(Node *n)
{
    Node *it = n->a;
    int t, i;
    if (it->kind != E_MCALL || strcmp(it->name, "keys") || it->args.n || it->a->kind != E_VAR) return 0;
    t = expr_type(it->a);
    if (!IS_DICT(t) || dict_ikeys(t) || !find_local(it->a->name)) return 0;
    if (!keeps_fn) compute_keeps();
    if (list_assigns(&n->x->body, n->name)) return 0;     /* (k = ...: k no puede tomar prestada la clave) */
    for (i = 0; i < n->x->body.n; i++)
        if (!keys_body_ok(n->x->body.v[i], it->a->name)) return 0;
    return 1;
}

static void gen_keys_loop(Node *n)
{
    int top = new_label(), test = new_label(), cont = new_label(), done = new_label(), d_slot, idx_slot;
    MarkScope ms;
    Loop lp;
    Var vd, vi, vx;
    int t = expr_type(n->a->a);
    ms = mark_begin();
    enter_scope();
    value(n->a->a);
    vd = declare_slot("", t, &d_slot);                 /* (lo sostiene su variable: el cuerpo no la cambia) */
    store_d0(&vd);
    vi = declare_slot("", TY_INT, &idx_slot);
    set_imm(&vi, 0);
    enter_loop(&n->x->body);
    use_slot(d_slot);
    use_slot(idx_slot);
    branch(CC_T, test);
    nn_enter(top, NULL);
    def_label(top);
    mark_release(&ms);
    if (auto_brk && body_calls(&n->x->body)) brk_check();   /* con llamadas: Ctrl-C (no cuesta nada a su lado) */
    lp.brk = done;
    lp.cont = cont;
    enter_scope();
    lp.depth = depth;
    lp.sp = sp_depth;
    VEC_PUSH(loops, lp);
    /* k = d->keys[i]; sin clave, la siguiente */
    use_slot(d_slot);
    vd = slot_var(d_slot, t);
    load_a0(&vd);
    a0_deref();                                       /* keys */
    use_slot(idx_slot);
    vi = slot_var(idx_slot, TY_INT);
    load_var(0, &vi);
    load_elem();
    branch(CC_EQ, cont);
    vx = declare(n->name, TY_STR);
    store_d0(&vx);
    {
        /* d[k] del cuerpo: de la casilla (kloop_of) */
        Local *ld = n->a->a->kind == E_VAR ? find_local(n->a->a->name) : NULL;
        int pushed = 0;
        if (ld && !debug && !list_assigns(&n->x->body, n->name)) {
            int i, passed = 0;
            for (i = 0; i < n->x->body.n && !passed; i++) passed = dict_passed(n->x->body.v[i], n->a->a->name);
            if (!passed) {
                KLoop kl;
                kl.d = n->a->a->name;
                kl.k = n->name;
                kl.d_local = ld->slot;
                kl.k_slot = locals.v[locals.n - 1].slot;
                kl.depth = inl_stack.n;
                kl.dict_slot = d_slot;
                kl.idx_slot = idx_slot;
                VEC_PUSH(kloops, kl);
                pushed = 1;
            }
        }
        gen_block(&n->x->body);
        if (pushed) kloops.n--;
    }
    loops.n--;
    leave_scope();
    def_label(cont);
    use_slot(idx_slot);
    add_imm_ea(1, &vi);
    def_label(test);
    /* ¿d, de claves de texto, e i < cap? */
    use_slot(d_slot);
    load_var(0, &vd);
    branch(CC_EQ, done);
    move_d0_a0();
    dict_test_ikeys();
    branch(CC_NE, done);
    use_slot(idx_slot);
    if (vi.kind == V_REG) {
        cmp_reg_a0(vi.reg, DICT_CAP);
    } else {
        load_var(1, &vi);
        cmp_reg_a0(1, DICT_CAP);
    }
    branch(CC_LT, top);
    def_label(done);
    leave_loop();
    leave_scope();                                     /* _dash_release de d */
    mark_end(&ms);
}

/* ¿Nada en el cuerpo de un for puede cambiar listas? Sin llamadas (funciones, builtins, métodos ni constructores),
   sin escribir campos ni elementos (S_STORE), sin asignar globales ni EventLoop. Entonces la lista del for (que se
   sostiene) no cambia: sus datos y su largo se leen una vez (gen_foreach) */
static int body_frozen(Node *e)
{
    int i;
    if (!e) return 1;
    switch (e->kind) {
    case E_CALL: case E_MCALL: case E_FUNCREF: case E_LIST: case E_DICT:
    case S_STORE: case S_EVLOOP: case S_WINDOW: case S_ON: case S_STOP:
        return 0;
    case S_ASSIGN:
        if (lookup_global(e->name) && !find_local(e->name)) return 0;
        break;
    default:
        break;
    }
    if (!body_frozen(e->a) || !body_frozen(e->b) || !body_frozen(e->x->c)) return 0;
    for (i = 0; i < e->args.n; i++)
        if (!body_frozen(e->args.v[i])) return 0;
    for (i = 0; i < e->x->body.n; i++)
        if (!body_frozen(e->x->body.v[i])) return 0;
    for (i = 0; i < e->x->els.n; i++)
        if (!body_frozen(e->x->els.v[i])) return 0;
    return 1;
}

/* for x in lista con el cuerpo sin nada que cambie listas (body_frozen) y sin referencia ni copia por vuelta: un
   puntero a los datos que avanza y las vueltas que quedan, leídos una vez (como gcc con el C de ./dash) */
/* ¿sostiene ya otra cosa la lista l de un for mientras dura (una variable o parámetro que el cuerpo no cambia)? */
static int loop_held(Node *n, Node *l)
{
    return l->kind == E_VAR && find_local(l->name) && !list_assigns(&n->x->body, l->name);
}

static void gen_foreach_frozen(Node *n, int t, int et, int arr_slot, MarkScope *ms)
{
    int top = new_label(), cont = new_label(), done = new_label(), ptr_slot, cnt_slot;
    Var va, vp, vc, vx;
    Loop lp;
    use_slot(arr_slot);
    va = slot_var(arr_slot, t);
    load_var(0, &va);
    branch(CC_EQ, done);                               /* (una lista nil no tiene elementos) */
    move_d0_a0();
    load_a0_raw(ARR_LEN);                              /* el largo */
    branch(CC_LE, done);
    vc = declare_slot("", TY_INT, &cnt_slot);
    store_d0(&vc);
    load_a0_raw(ARR_DATA);                             /* los datos */
    vp = declare_slot("", TY_INT, &ptr_slot);
    store_d0(&vp);
    enter_loop(&n->x->body);
    use_slot(arr_slot);
    use_slot(ptr_slot);
    use_slot(cnt_slot);
    def_label(top);
    mark_release(ms);
    if (auto_brk && body_calls(&n->x->body)) brk_check();   /* con llamadas: Ctrl-C (no cuesta nada a su lado) */
    lp.brk = done;
    lp.cont = cont;
    enter_scope();
    lp.depth = depth;
    lp.sp = sp_depth;
    VEC_PUSH(loops, lp);
    use_slot(ptr_slot);
    vp = slot_var(ptr_slot, TY_INT);
    load_a0(&vp);
    load_a0_raw(0);                                    /* el elemento */
    ptr_add(ELEM, &vp);                                /* el puntero, al siguiente */
    vx = declare(n->name, et);
    store_d0(&vx);
    gen_block(&n->x->body);
    loops.n--;
    leave_scope();
    def_label(cont);
    use_slot(cnt_slot);
    vc = slot_var(cnt_slot, TY_INT);
    add_imm_ea(-1, &vc);                               /* subq.l #1,vueltas */
    branch(CC_NE, top);
    def_label(done);
    leave_loop();
    leave_scope();                                     /* _dash_release de la lista */
    mark_end(ms);
}

static void gen_foreach(Node *n)
{
    int t = expr_type(n->a), et, top = new_label(), test = new_label(), cont = new_label(), done = new_label();
    int arr_slot, idx_slot, keep;
    MarkScope ms;
    Loop lp;
    Var va, vi, vx;
    if (t == TY_STR) {
        gen_foreach_str(n);
        return;
    }
    if (keys_in_place(n)) {
        gen_keys_loop(n);
        return;
    }
    if (!IS_ARR(t)) fatal_node(n, "for ... in pide una lista");
    et = t == TY_ARR + TY_VOID ? TY_INT : t - TY_ARR;
    ms = mark_begin();
    enter_scope();
    value(n->a);
    va = declare_slot("", t, &arr_slot);
    store_d0(&va);
    if (!loop_held(n, n->a)) {
        locals.v[locals.n - 1].owned = 2;              /* al acabar, _dash_release */
        push_d0();
        rt_call("_dl_hold", 1, 0);
    }
    keep = (IS_OBJ(et) && !is_lent(1, n->name) && !loop_keeps_elements(n)) ||
           (IS_STRLIKE(et) && (list_assigns(&n->x->body, n->name) || !is_lent(0, n->name)));
    if (!keep && !debug) {
        int frozen = 1, i;
        for (i = 0; i < n->x->body.n && frozen; i++) frozen = body_frozen(n->x->body.v[i]);
        if (frozen) {
            gen_foreach_frozen(n, t, et, arr_slot, &ms);
            return;
        }
    }
    vi = declare_slot("", TY_INT, &idx_slot);
    set_imm(&vi, 0);
    enter_loop(&n->x->body);
    use_slot(arr_slot);
    use_slot(idx_slot);
    branch(CC_T, test);
    nn_enter(top, NULL);
    def_label(top);
    mark_release(&ms);
    if (auto_brk && body_calls(&n->x->body)) brk_check();   /* con llamadas: Ctrl-C (no cuesta nada a su lado) */
    lp.brk = done;
    lp.cont = cont;
    enter_scope();
    lp.depth = depth;
    lp.sp = sp_depth;
    VEC_PUSH(loops, lp);
    /* x = data[i] */
    use_slot(arr_slot);
    va = slot_var(arr_slot, t);
    load_a0(&va);
    a0_deref();                                       /* los datos */
    use_slot(idx_slot);
    vi = slot_var(idx_slot, TY_INT);
    load_var(0, &vi);
    load_elem();
    keep = IS_OBJ(et) && !is_lent(1, n->name) && !loop_keeps_elements(n);
    if (keep) {
        /* un objeto, con una referencia durante la vuelta: el cuerpo podría sacarlo de la lista */
        push_d0();
        rt_call("_dl_retain_r", 1, 0);
    } else if (IS_STRLIKE(et) && (list_assigns(&n->x->body, n->name) || !is_lent(0, n->name))) {
        /* un texto que el cuerpo cambia (x = str_trim(x)): una copia suya, como ./dash; si no, la asignación
           liberaba el de la lista (y la lista, otra vez al acabar). También si el cuerpo puede cambiar los textos
           de listas (l[0] = otro): la lista libera el de antes y x se quedaba con memoria ya libre */
        push_d0();
        rt_call("_dl_str_dup", 1, 0);
        keep = 1;
    }
    vx = declare(n->name, et);
    if (keep) locals.v[locals.n - 1].owned = IS_OBJ(et) ? 2 : 1;
    store_d0(&vx);
    gen_block(&n->x->body);
    loops.n--;
    leave_scope();
    def_label(cont);
    use_slot(idx_slot);
    add_imm_ea(1, &vi);
    def_label(test);
    /* ¿i < length? (una lista nil no tiene elementos) */
    use_slot(arr_slot);
    load_var(0, &va);
    branch(CC_EQ, done);
    move_d0_a0();
    use_slot(idx_slot);
    if (vi.kind == V_REG) {
        cmp_reg_a0(vi.reg, ARR_LEN);
    } else {
        load_var(1, &vi);
        cmp_reg_a0(1, ARR_LEN);
    }
    branch(CC_LT, top);
    def_label(done);
    leave_loop();
    leave_scope();                                     /* _dash_release de la lista */
    mark_end(&ms);
}

/* ---- ventanas ---- */
static int find_window(const char *name)
{
    int i;
    for (i = 0; i < prog->windows.n; i++)
        if (!strcmp(prog->windows.v[i].name, name)) return i;
    return -1;
}

static void gen_window_op(Node *n)
{
    int wi = find_window(n->name);
    if (wi < 0) fatal_node(n, "la ventana %s no existe", n->name);
    if (n->val) {
        pea_window(wi);                                /* dl_window_open(descriptor, &variable) */
        push_label(win_desc_label[wi]);                /* el descriptor */
        rt_call("_dl_window_open", 2, 0);
        if (needs_area) {
            /* _dash_init_area(_dash_rp, ancho, alto), como ./dash */
            call_sym("_dl_init_area", 0);
        }
    } else {
        pea_window(wi);
        rt_call("_dl_window_close", 1, 0);
    }
}

/* la ventana del EventLoop: la última abierta antes en el código (como ./dash, context.current_window) */
static int cur_window = -1;

/* EventLoop: cada mensaje (dl_event_next) con su marca de temporales; según su clase, los On */
static void gen_evloop(Node *n)
{
    int top = new_label(), done = new_label(), i, wi = cur_window, timer = -1, nmsg = 0;
    Node *chans[4];
    MarkScope ms;
    Loop lp;
    if (wi < 0) fatal_node(n, "EventLoop sin ventana abierta antes");
    for (i = 0; i < n->x->body.n; i++)
        if (n->x->body.v[i]->val == ON_TIMER) timer = i;
        else if (n->x->body.v[i]->val == ON_MESSAGE) {
            if (nmsg == 4) fatal_node(n->x->body.v[i], "un EventLoop espera a 4 canales como mucho (On Message)");
            chans[nmsg++] = n->x->body.v[i]->a;
        }
    if (uses_gadgets) {
        /* los mensajes con GT_GetIMsg, y el del gadget apuntado (gadget_id) */
        load_imm(0, gadget_keys);
        push_d0();
        rt_call("_dl_event_gt_on", 1, 0);
    }
    ms = mark_begin();
    enter_loop(&n->x->body);
    def_label(top);
    mark_release(&ms);
    if (nmsg) {
        /* On Message (T3): dl_event_next_ch(ventana, ms o -1, n, c1..c4); los argumentos, del último al primero */
        for (i = 3; i >= 0; i--) {
            if (i < nmsg) value(chans[i]);
            else zero_d0();
            push_d0();
        }
        load_imm(0, nmsg);
        push_d0();
        if (timer >= 0) value(n->x->body.v[timer]->a);
        else load_imm(0, -1);
        push_d0();
        pea_window(wi);
        rt_call("_dl_event_next_ch", 7, 0);
    } else if (timer >= 0) {
        Node *a[1];
        a[0] = n->x->body.v[timer]->a;
        args_to_stack(a, 1, NULL);                     /* el intervalo, en la pila */
        pea_window(wi);
        rt_call("_dl_event_next_timer", 2, 0);
    } else {
        pea_window(wi);
        rt_call("_dl_event_next", 1, 0);
    }
    tst_d0();
    branch(CC_EQ, done);                               /* la ventana se cerró */
    {
        EvLoop ev;
        ev.done = done;
        ev.depth = depth + 1;                          /* la de los cuerpos de los On */
        ev.sp = sp_depth;                              /* sin la clase */
        VEC_PUSH(evloops, ev);
    }
    for (i = 0; i < n->x->body.n; i++) {
        Node *h = n->x->body.v[i];
        static const nlong cls[] = {0x200 /* CLOSEWINDOW */, 0x400 /* RAWKEY */, 0x8 /* MOUSEBUTTONS */, -1, 0x40, 0x100,
                                   0x8 /* MOUSEBUTTONS */, 0x80000 /* INACTIVEWINDOW */, -2 /* un canal (T3) */};
        int next = new_label(), skip = new_label();
        /* la clase está en d0 hasta aquí: cada On la compara y, si no es la suya, salta al siguiente */
        cmp_d0_k(cls[h->val], 1);
        branch(CC_NE, next);
        push_d0();                                     /* la clase, para el On siguiente */
        if (h->val == ON_KEY) {
            /* las teclas al soltarse no cuentan; On Key "a" mira el texto de la tecla, On Key 69 su código */
            call_sym("_dl_event_code", 0);
            test_bit_d0(7);                            /* IECODE_UP_PREFIX */
            branch(CC_NE, skip);
            if (h->a) {
                nlong code = -1;
                if (h->a->kind == E_INT) code = h->a->val;
                else if (h->a->x->len == 1) {
                    load_imm(0, (unsigned char)h->a->x->str[0]);
                    push_d0();
                    rt_call("_dl_key_char", 1, 0);
                    tst_d0();
                    branch(CC_EQ, skip);
                } else {
                    int k;
                    for (k = 0; key_names[k].name; k++) {
                        const char *a = key_names[k].name, *b = h->a->x->str;
                        while (*a && toupper((unsigned char)*a) == toupper((unsigned char)*b)) a++, b++;
                        if (!*a && !*b) code = key_names[k].code;
                    }
                    if (code < 0) fatal_at(h->a->line, h->a->col, "la tecla %s no existe", h->a->x->str);
                }
                if (code >= 0) {
                    call_sym("_dl_event_code", 0);
                    cmp_d0_k(code, 0);
                    branch(CC_NE, skip);
                }
            }
        } else if (h->val == ON_MESSAGE) {
            /* el suyo tiene algo (pueden ser de otro canal) */
            Node *p = node_alloc();
            p->kind = E_CALL;
            p->name = "@ch_pending";
            p->line = h->line;
            p->col = h->col;
            p->file = h->file;
            NL_PUSH(p->args, h->a);
            value(p);
            tst_d0();
            branch(CC_EQ, skip);
        } else if (h->val == ON_CLICK || h->val == ON_RIGHTCLICK) {
            call_sym("_dl_event_code", 0);
            cmp_d0_k(h->val == ON_CLICK ? 0x68 : 0x69, 0);   /* SELECTDOWN (MENUDOWN) */
            branch(CC_NE, skip);
        }
        {
            /* el cuerpo: un bloque; un break o continue suelto acaba este mensaje (como en el switch
               de ./dash); Stop sale del EventLoop */
            int mtop = new_label();
            if (h->val == ON_MENU) {
                /* una vez por cada opción elegida (menu_id dice cuál) */
                call_sym("_dl_menu_begin", 0);
                def_label(mtop);
                call_sym("_dl_menu_next", 0);
                tst_d0();
                branch(CC_EQ, skip);
            }
            enter_scope();
            lp.brk = skip;
            lp.cont = h->val == ON_MENU ? mtop : skip;
            lp.depth = depth;
            lp.sp = sp_depth;
            VEC_PUSH(loops, lp);
            gen_block(&h->x->body);
            loops.n--;
            leave_scope();
            if (h->val == ON_MENU) branch(CC_T, mtop);
        }
        def_label(skip);
        pop_d0();                                      /* la clase otra vez */
        def_label(next);
    }
    branch(CC_T, top);
    evloops.n--;
    def_label(done);
    leave_loop();
    mark_end(&ms);
    /* al acabar, la ventana se cierra */
    pea_window(wi);
    rt_call("_dl_window_close", 1, 0);
}

static int forced_type = -1;   /* el tipo de una función de una línea puesta como expresión */

/* el nombre de un tipo con su artículo, para los errores */
static const char *type_word(int t)
{
    static char buf[80];
    switch (t) {
    case TY_INT: return "un Int";
    case TY_BOOL: return "un Bool";
    case TY_STR: return "un String";
    case TY_FLOAT: return "un Float";
    case TY_DOUBLE: return "un Double";
    case TY_FIXED: return "un Fixed";
    }
    if (IS_STRUCT(t)) {
        snprintf(buf, sizeof buf, "un %s", prog->structs.v[t - TY_STRUCT].name);
        return buf;
    }
    return IS_APTR(t) ? "un puntero" : IS_DICT(t) ? "un diccionario" : "una lista";
}

/* v = expr con v ya guardando algo: los mismos tipos que admite ./dash --gcc (analyzer.py, visit_Assignment).
   Un texto no pasa a ser otra cosa ni al revés, y un número no pierde decimales ni cambia de clase. */
static void check_assign_type(Node *n, int tt, int et)
{
    const char *why = 0;
    if (tt == TY_VOID || et == TY_VOID || tt == TY_NIL || et == TY_NIL || tt == TY_CHAR || et == TY_CHAR ||
        IS_APTR(tt) || IS_APTR(et) || (tt >= TY_NAMED && tt < TY_ARR) || (et >= TY_NAMED && et < TY_ARR))
        return;                                        /* lo que no se sabe bien, como hace ./dash --gcc */
    if ((tt == TY_STR) != (et == TY_STR))
        why = "";
    else if ((tt == TY_INT || tt == TY_BOOL || tt == TY_FLOAT || tt == TY_DOUBLE || tt == TY_FIXED) !=
             (et == TY_INT || et == TY_BOOL || et == TY_FLOAT || et == TY_DOUBLE || et == TY_FIXED) &&
             (IS_ARR(tt) || IS_DICT(tt) || IS_STRUCT(tt) || IS_ARR(et) || IS_DICT(et) || IS_STRUCT(et)))
        why = "";                                      /* un número no pasa a ser una lista, un struct... ni al revés */
    else if (tt == TY_INT && (et == TY_FLOAT || et == TY_DOUBLE || et == TY_FIXED))
        why = " (usa Int())";
    else if (tt == TY_FLOAT && et == TY_DOUBLE)
        why = " (usa Float())";
    else if ((tt == TY_FIXED && (et == TY_FLOAT || et == TY_DOUBLE)) || (et == TY_FIXED && (tt == TY_FLOAT || tt == TY_DOUBLE)))
        why = tt == TY_FIXED ? " (usa Fixed())" : tt == TY_FLOAT ? " (usa Float())" : " (usa Double())";
    else if (types_clash(tt, et) && !maybe_empty(n->a, tt, et) && !(tt >= TY_ARR && et >= TY_ARR && tt == TY_ARR + TY_INT) && !(n->a->kind == E_LIST && IS_ARR(tt)) && !(n->a->kind == E_DICT && IS_DICT(tt)))
        why = "";                                      /* un struct por otro, una lista por un diccionario... */
    if (why) {
        char et_name[80];
        snprintf(et_name, sizeof et_name, "%s", type_word(et));
        fatal_node(n, "no se puede guardar %s en %s, que guarda %s%s", et_name, n->name, type_word(tt), why);
    }
}

static void gen_stmt(Node *n);

static void gen_stmt_1(Node *n)
{
    Var v;
    nlong k;
    int ty, forced = forced_type;
    forced_type = -1;
    cur_line = n->line;
    cur_file = n->file;
    cur_file_g = n->file;
    src_name = src_files.v[n->file];                   /* para los errores al compilar */
    if (debug) {
        /* el sitio de la línea: un NOP que el depurador cambia por un TRAP */
        if (pass == 2) {
            DbgLine d;
            d.label = new_label();
            def_label(d.label);
            d.file = n->file;
            d.line = n->line;
            VEC_PUSH(dbg_lines, d);
        }
        debug_nop();
    }
    if (memcheck) {
        /* el sitio de la instrucción, para los avisos (_DASH_MC_WHERE de ./dash) */
        char where[600];
        snprintf(where, sizeof where, "%s:%d", visible_name(src_files.v[n->file]), n->line);
        set_rt_var("__dash_mc_where", where, 0);
    }
    switch (n->kind) {
    case S_PRINT:
        if (n->val) {
            /* Print x, newline = false: el texto sin salto de línea, por el mismo búfer de dos que Print (el orden se mantiene) */
            if (n->a->kind == E_STR) {
                if (!n->a->x->len) {
                    if (print_flush) rt_call("_dl_print_flush", 0, 0);
                    return;
                }
                pea_string(n->a->x->str, n->a->x->len);
            } else {
                ty = gen_expr(n->a);
                need_value(n->a, ty);
                if (ty != TY_STR && ty != TY_NIL) to_str(ty);
                push_d0();
            }
            call_sym("__dash_print_raw", 1);
        } else if (n->a->kind == E_STR) {
            pea_string(n->a->x->str, n->a->x->len);
            call_sym("__dash_print_str", 1);
        } else {
            ty = gen_expr(n->a);
            need_value(n->a, ty);
            push_d0();
            if (ty == TY_FLOAT || ty == TY_DOUBLE || ty == TY_FIXED) {
                to_str(ty);                            /* un Float, como texto (DashString_from_float) */
                store_d0_arg(0);
                ty = TY_STR;
            }
            call_sym(ty == TY_BOOL ? "__dash_print_bool" : ty == TY_STR || ty == TY_NIL ? "__dash_print_str" :
                     ty == TY_CHAR ? "__dash_print_char" : "__dash_print_int", 1);
        }
        pop_args(1);
        if (print_flush) rt_call("_dl_print_flush", 0, 0);
        return;
    case S_ASSIGN:
    case S_VAR:
        {
            Local *lc = find_local(n->name);
            if (lc) lc->entry = 0;                     /* el rango de entrada ya no vale */
            /* x = nil de una variable nueva: no dice qué guarda (lo que se le asigne después se perdía), como ./dash */
            if (n->kind == S_ASSIGN && n->a->kind == E_NIL && !lc && lookup_kind(n->name) == V_GLOBAL &&
                !lookup_global(n->name))
                fatal_node(n, "'%s = nil' no dice qué guarda %s: decláralo con su tipo (var %s: Tipo = nil)",
                           n->name, n->name, n->name);
        }
        if (n->kind == S_ASSIGN && n->a->kind == E_CALL) {
            int idx;
            Node *e = try_subst(n->a, &idx), tmp;
            if (e && e->kind != E_NIL) {               /* (una que solo da nil: su tipo lo dice ella) */
                tmp = *n;
                tmp.a = e;
                VEC_PUSH(sub_stack, idx);
                forced_type = prog->funcs.v[idx].ret;
                gen_stmt(&tmp);
                sub_stack.n--;
                return;
            }
        }
        {
            int tt = n->kind == S_VAR ? n->x->type : var_type(n->name);
            if (tt == TY_VOID) tt = expr_type(n->a);   /* una variable nueva */
            else if (n->kind == S_ASSIGN && n->a->kind != E_NIL)
                check_assign_type(n, tt, expr_type(n->a));
            if (IS_STRLIKE(tt)) {
                gen_str_assign(n, tt);
                return;
            }
            if (IS_OBJ(tt)) {
                gen_obj_assign(n, tt);
                return;
            }
            if (tt == TY_FLOAT || tt == TY_FIXED) {
                /* un Float o un Fixed: el valor convertido, sin las cuentas de enteros en su sitio */
                Local *lc = find_local(n->name);
                int fresh = n->kind == S_VAR || (!lc && !lookup_global(n->name));
                if (tt == TY_FIXED) fix_value(n->a);
                else float_value(n->a);
                v = fresh ? declare(n->name, tt) : lookup(n->name);
                if (v.kind == V_CONST) fatal_node(n, "%s es una constante", n->name);
                store_d0(&v);
                return;
            }
        }
        if (n->kind == S_ASSIGN && gen_update(n)) return;
        if (!debug && fold(n->a, &k) && lookup_kind(n->name) == V_GLOBAL && !lookup_global(n->name) &&
            count_assigns(cur_body(), n->name) == 1) {
            /* una variable que solo se asigna una vez, con un valor fijo, es una constante */
            Local lc;
            lc.name = n->name;
            lc.slot = -1;
            lc.type = n->kind == S_VAR ? n->x->type : forced >= 0 ? forced : fold_type(n->a);
            lc.depth = depth;
            lc.frame = cur_frame;
            lc.val = k;
            lc.ranged = 0;
            lc.entry = 0;
            lc.owned = 0;
            VEC_PUSH(locals, lc);
            return;
        }
        if (n->kind == S_ASSIGN && fold(n->a, &k)) {
            v = lookup(n->name);
            if (v.kind == V_NONE) v = declare(n->name, forced >= 0 ? forced : fold_type(n->a));
            if (v.kind == V_CONST) fatal_node(n, "%s es una constante", n->name);
            if (v.kind == V_REG) {
                load_imm(v.reg, k);                    /* moveq #k,dN */
            } else {
                load_imm(0, k);
                store_d0(&v);
            }
            return;
        }
        if (n->kind == S_ASSIGN && forced < 0 && assign_in_reg(n)) return;
        ty = gen_expr(n->a);
        need_value(n->a, ty);
        if (forced >= 0) ty = forced;
        v = lookup(n->name);
        if (n->kind == S_VAR || v.kind == V_NONE) {
            /* la primera asignación declara (en el bloque actual) */
            v = declare(n->name, n->kind == S_VAR ? n->x->type : ty);
        } else if (v.kind == V_CONST) {
            fatal_node(n, "%s es una constante", n->name);
        }
        store_d0_stmt(&v);
        return;
    case S_EXPR:
        gen_expr(n->a);
        return;
    case S_IF: {
        int f = new_label(), done = new_label();
        gen_branch(n->a, f, 0);
        enter_scope();
        gen_block(&n->x->body);
        leave_scope();
        if (n->x->els.n) branch(CC_T, done);
        def_label(f);
        enter_scope();
        gen_block(&n->x->els);
        leave_scope();
        def_label(done);
        return;
    }
    case S_WHILE: {
        Loop lp;
        MarkScope ms;
        int top, test, done, base = repls.n, slots = slot_uses.n;
        if (!autoclose && gen_counted_while(n)) return;
        top = new_label();
        test = new_label();
        done = new_label();
        /* si gen_counted_while no ha podido en la segunda pasada, no se suben constantes:
           los huecos tienen que salir en el mismo orden que en la primera */
        if (slot_uses.n == slots) hoist_consts(n->a);
        ms = mark_begin();
        enter_loop(&n->x->body);
        /* La condición va al final. Si es barata, también al entrar (en vez de saltar
           al final): así al final solo se llega desde el cuerpo y su última instrucción
           puede servir de comparación. */
        if (has_call(n->a)) branch(CC_T, test);
        else if (!true_at_entry(n->a)) gen_branch(n->a, done, 0);   /* si se sabe que se cumple, nada */
        nn_enter(top, n->a);
        def_label(top);
        mark_release(&ms);
        if (auto_brk) brk_check();
        if (autoclose) rt_call("_dl_ac_loop", 0, 0);
        lp.brk = done;
        lp.cont = test;
        enter_scope();
        lp.depth = depth;
        lp.sp = sp_depth;
        VEC_PUSH(loops, lp);
        gen_block(&n->x->body);
        leave_scope();
        loops.n--;
        def_label_fwd(test);
        gen_branch(n->a, top, 1);
        def_label(done);
        repls.n = base;
        leave_loop();
        mark_end(&ms);
        return;
    }
    case S_FOR:
        gen_for(n);
        return;
    case S_FOREACH:
        gen_foreach(n);
        return;
    case S_WINDOW:
        gen_window_op(n);
        if (n->val) cur_window = find_window(n->name);
        return;
    case S_EVLOOP:
        gen_evloop(n);
        return;
    case S_STOP:
        if (!evloops.n) fatal_node(n, "Stop fuera de un EventLoop");
        {
            /* como un break del EventLoop: lo de los bucles de dentro se suelta */
            EvLoop *ev = &evloops.v[evloops.n - 1];
            free_owned(ev->depth, 0);
            if (sp_depth != ev->sp) skip_stack(sp_depth - ev->sp);
            branch(CC_T, ev->done);
        }
        return;
    case S_STORE:
        if (n->b->kind == E_INDEX && IS_ARR(expr_type(n->b->a))) {
            gen_arr_store(n->b, n->a, n->op);
            return;
        }
        if (n->b->kind == E_FIELD && gen_field_store(n->b, n->a)) return;
        if (n->b->kind == E_INDEX && IS_DICT(expr_type(n->b->a))) {
            gen_dict_set(n->b, n->a, n->op);
            return;
        }
        fatal_node(n, "(sin --gcc) esta asignación aún no está");
        return;
    case S_BREAK:
    case S_CONTINUE:
        if (loops.n <= loop_base) fatal_node(n, "%s fuera de un bucle", n->kind == S_BREAK ? "break" : "continue");
        {
            Loop *lp = &loops.v[loops.n - 1];
            free_owned(lp->depth, 0);
            if (sp_depth != lp->sp) skip_stack(sp_depth - lp->sp);
            branch(CC_T, n->kind == S_BREAK ? lp->brk : lp->cont);
        }
        return;
    case S_RETURN: {
        int owned = has_owned(0, 1);
        int lent = inl_stack.n && fx_lent(inl_stack.v[inl_stack.n - 1]);   /* (nada que copiar ni retener) */
        if (n->a && ret_branch >= 0) {
            if (owned || sp_depth != ret_sp) {
                value(n->a);
                if (owned) {
                    push_d0();
                    free_owned(0, 1);
                    pop_d0();
                }
                /* dentro de un bucle (sus marcas en la pila: un for de otra función copiada en una condición), fuera
                   antes de saltar */
                if (sp_depth != ret_sp) {
                    skip_stack(sp_depth - ret_sp);
                    tst_d0();
                    branch(ret_when ? CC_NE : CC_EQ, ret_branch);
                    branch(CC_T, ret_label);           /* (ya sin las marcas: no otra vez abajo) */
                    return;
                }
                tst_d0();
                branch(ret_when ? CC_NE : CC_EQ, ret_branch);
            } else {
                gen_branch(n->a, ret_branch, ret_when);
            }
        } else if (n->a && cur_ret == TY_FIXED) {
            fix_value(n->a);                           /* return 1 en una -> Fixed: 1.0 */
            if (owned) {
                push_d0();
                free_owned(0, 1);
                pop_d0();
            }
        } else if (n->a && cur_ret == TY_DOUBLE) {
            /* un Double: su caja (un número, convertido); la de otro, como temporal de quien llama */
            dbl_value(n->a);
            if (!lent && (!is_tmp_expr(n->a) || fx_borrows(n->a))) {
                push_d0();
                rt_call("_dl_str_ret", 1, 1);
            }
            if (owned) {
                push_d0();
                free_owned(0, 1);
                pop_d0();
            }
        } else if (n->a) {
            if (cur_ret != TY_STR || type_class(expr_type(n->a)) != 1)      /* (return 5 en una -> String: "5") */
                check_value_type(n->a, cur_ret, "lo que devuelve la función%s", "", 0);
            ty = gen_expr(n->a);
            need_value(n->a, ty);
            coerce(ty, cur_ret);
            if (cur_ret == TY_STR) {
                to_str(ty);
                /* un texto que ya es de alguien sale como temporal de quien llama */
                if (!lent && n->a->kind != E_STR && (!is_tmp_expr(n->a) || fx_borrows(n->a))) {
                    push_d0();
                    rt_call("_dl_str_ret", 1, 1);
                }
            }
            if (IS_OBJ(cur_ret) && !lent) {
                /* una referencia mientras se liberan las variables; luego flota (_dash_obj_float):
                   en una función, después de soltar sus temporales (en ret_label) */
                push_d0();
                rt_call("_dl_retain_r", 1, 0);
            }
            if (owned) {
                push_d0();
                free_owned(0, 1);
                pop_d0();
            }
            if (IS_OBJ(cur_ret) && !lent && cur_frame) {
                push_d0();
                rt_call("_dl_obj_float", 1, 1);
            }
        } else if (owned) {
            free_owned(0, 1);
        }
        if (sp_depth != ret_sp) skip_stack(sp_depth - ret_sp);   /* fuera las marcas de los bucles */
        branch(CC_T, ret_label);
        return;
    }
    }
    fatal_node(n, "instrucción no admitida");
}

static void gen_stmt(Node *n)
{
    int set = n->kind == S_ASSIGN || n->kind == S_VAR, known = set && n->a && not_nil(n->a), h = hoists.n;
    if (set && n->a) {
        cur_line = n->line;
        cur_file = cur_file_g = n->file;
        ord_begin(n->a);                               /* (las variables ocultas acaban con el bloque: x puede ser nueva) */
    }
    gen_stmt_1(n);
    ord_end(h);
    if (set) nn_assigned(n, known);
}

/* --check: ¿lee la instrucción (sin sus bloques) una variable cuya asignación dio un error y que sigue sin existir? */
static int check_reads_poisoned(Node *n)
{
    int i;
    if (!n) return 0;
    if (n->kind == E_VAR && check_is_poisoned(n->name) && lookup(n->name).kind == V_NONE) return 1;
    if (check_reads_poisoned(n->a) || check_reads_poisoned(n->b) || check_reads_poisoned(n->x->c)) return 1;
    for (i = 0; i < n->args.n; i++)
        if (check_reads_poisoned(n->args.v[i])) return 1;
    return 0;
}

/* --check: una instrucción que, si da un error, deja todo como estaba antes de ella y sigue con la siguiente */
static void gen_stmt_check(Node *n)
{
    jmp_buf jb, *prev = check_jmp;
    int s_sp = sp_depth, s_locals = locals.n, s_depth = depth, s_loops = loops.n, s_inl = inl_stack.n,
        s_sub = sub_stack.n, s_repls = repls.n, s_lives = lives.n, s_tenv = tenv.n, s_frame = cur_frame,
        s_loop_base = loop_base, s_made = made_tmp, s_win = cur_window, s_infer = infer_on, s_cf = cur_file_g,
        s_hoists = hoists.n;
    nlong s_weight = loop_weight;
    if (setjmp(jb)) {
        check_jmp = prev;
        ord_end(s_hoists);
        sp_depth = s_sp;
        locals_cut(s_locals);
        depth = s_depth;
        loops.n = s_loops;
        inl_stack.n = s_inl;
        sub_stack.n = s_sub;
        repls.n = s_repls;
        lives.n = s_lives;
        tenv.n = s_tenv;
        cur_frame = s_frame;
        loop_base = s_loop_base;
        made_tmp = s_made;
        cur_window = s_win;
        infer_on = s_infer;
        cur_file_g = s_cf;
        loop_weight = s_weight;
        forced_type = -1;
        if ((n->kind == S_ASSIGN || n->kind == S_VAR) && n->name && lookup(n->name).kind == V_NONE)
            VEC_PUSH(check_poisoned, n->name);
        return;
    }
    if (check_poisoned.n && check_reads_poisoned(n)) return;   /* (sus errores vendrían del de antes) */
    check_jmp = &jb;
    gen_stmt(n);
    check_jmp = prev;
}

static void gen_block(NodeList *b)
{
    int i;
    /* (--check: en el cuerpo de la función que se genera, no en lo que se copia dentro) */
    int check = check_mode && inl_stack.n == 1 && !sub_stack.n;
    for (i = 0; i < b->n; i++) {
        if (check) gen_stmt_check(b->v[i]);
        else gen_stmt(b->v[i]);
    }
}

/* una pasada sobre la función: link a5,#-marco; guarda registros ... recupera; unlk a5; rts */
static void gen_global_inits(void);

/* ¿Usa el cuerpo str_code(name, ...), name[i] o name.length? */
static int len_uses_node(Node *e, const char *name)
{
    int i;
    if (!e) return 0;
    if (e->kind == E_CALL && !strcmp(e->name, "str_code") && e->args.n == 2 && e->args.v[0]->kind == E_VAR &&
        !strcmp(e->args.v[0]->name, name)) return 1;
    if ((e->kind == E_INDEX || (e->kind == E_FIELD && !strcmp(e->name, "length"))) && e->a && e->a->kind == E_VAR &&
        !strcmp(e->a->name, name)) return 1;
    if (len_uses_node(e->a, name) || len_uses_node(e->b, name) || len_uses_node(e->x->c, name)) return 1;
    for (i = 0; i < e->args.n; i++)
        if (len_uses_node(e->args.v[i], name)) return 1;
    for (i = 0; i < e->x->body.n; i++)
        if (len_uses_node(e->x->body.v[i], name)) return 1;
    for (i = 0; i < e->x->els.n; i++)
        if (len_uses_node(e->x->els.v[i], name)) return 1;
    return 0;
}

static int len_uses(NodeList *body, const char *name)
{
    int i;
    for (i = 0; i < body->n; i++)
        if (len_uses_node(body->v[i], name)) return 1;
    return 0;
}

static void gen_function_pass(int label, Func *f, NodeList *body)
{
    int i, nregs = 0, used = 0, lent = f && fx_lent((int)(f - prog->funcs.v));
    MarkScope fm;

    n_plen = 0;
    plen_depth = -1;
    locals_cut(0);
    depth = 0;
    check_poisoned.n = 0;
    nframe = 0;
    cur_file_g = f ? f->file : 0;
    loop_weight = 1;
    slot_uses.n = 0;
    slot_start.n = 0;
    slot_end.n = 0;
    slot_ptr.n = 0;
    event = 0;
    slot_off.n = 0;
    cur_frame = 0;
    loops.n = 0;
    loop_base = 0;
    ret_label = new_label();
    ret_branch = -1;

    /* cada registro una vez, aunque lo compartan varias variables */
    for (i = 0; i < slot_reg.n; i++)
        if (slot_reg.v[i] >= 0 && !(used & 1 << slot_reg.v[i])) {
            nregs++;
            used |= 1 << slot_reg.v[i];
        }

    sp_depth = 0;
    param_base = fn_param_base(nregs);
    nn_start();
    def_label(label);
    if (debug && pass == 2) {
        DbgFunc d;
        d.name = f ? f->name : "Main";
        d.start = label;
        d.end = -1;
        d.file = f ? f->file : 0;
        d.line = f ? f->line : 0;
        VEC_PUSH(dbg_funcs, d);
    }
    fn_prologue(frameless, used);

    if (f)
        for (i = 0; i < f->params.n; i++) {
            Local lc;
            lc.name = f->params.v[i].name;
            lc.slot = new_slot(param_off(i));
#ifdef DASH_A64
            /* una función que va como valor la puede llamar C (un callback, E3): un int de C llega con los 32 bits
               de arriba sin definir; un Int o un Bool escrito, extendido (un Pointer o uno sin tipo, no) */
            if (f->as_value && f->params.v[i].sext) param_sext(i);
#endif
            lc.type = f->params.v[i].type;
            slot_type(lc.slot, lc.type);
            lc.depth = 0;
            lc.frame = 0;
            lc.val = 0;
            lc.ranged = 0;
            lc.entry = 0;
            lc.owned = 0;
            VEC_PUSH(locals, lc);
            dbg_var(lc.name, lc.type, lc.slot, f->line);
            if (slot_reg.v[lc.slot] >= 0) load_param(slot_reg.v[lc.slot], i, frameless);
        }
    mark_seq = 0;
    made_tmp = 0;
    cur_ret = f ? f->ret : TY_VOID;
    if (f) {
        /* un parámetro de texto que el cuerpo cambia: una copia suya, como en ./dash */
        int idx = (int)(f - prog->funcs.v);
        for (i = 0; i < f->params.n; i++)
            if ((IS_STRLIKE(f->params.v[i].type) || IS_OBJ(f->params.v[i].type)) && param_set[idx][i]) {
                /* (una lista o un struct: una referencia suya; un temporal de quien llama sigue siéndolo, si no al
                   soltarla al salir se liberaba mientras quien llamó aún lo usa) */
                int str = IS_STRLIKE(f->params.v[i].type);
                Var v = lookup(f->params.v[i].name);
                push_ea(&v);
                rt_call(str ? "_dl_str_dup" : "_dl_hold_r", 1, 0);
                store_d0(&v);
                locals.v[i].owned = str ? 1 : 2;
            }
        n_plen = 0;
        plen_depth = -1;
        /* (el texto de un parámetro vive y no cambia en toda la llamada: lend) */
        if (!debug)
            for (i = 0; i < f->params.n && n_plen < 8; i++)
                if (f->params.v[i].type == TY_STR && !param_set[idx][i] && len_uses(body, f->params.v[i].name)) {
                    Node pv;
                    Var vl;
                    memset(&pv, 0, sizeof pv); pv.x = &node_no_ext;
                    pv.kind = E_VAR;
                    pv.name = f->params.v[i].name;
                    str_len_inline(&pv);                   /* (aún sin plen: lo mide) */
                    plen[n_plen].name = pv.name;
                    plen[n_plen].param = locals.v[i].slot;
                    vl = declare_slot("", TY_INT, &plen[n_plen].slot);
                    store_d0(&vl);
                    n_plen++;
                }
        plen_depth = inl_stack.n;
        if (profile) {
            push_word(idx + 1);                        /* su número */
            rt_call("_dl_prof_enter", 1, 0);
        }
        fm = mark_begin();
    } else {
        if (profile) {
            push_word(prog->funcs.n + 1);              /* cuántas */
            push_label(prof_label);                    /* sus nombres */
            rt_call("_dl_prof_start", 2, 0);
        }
        gen_global_inits();
    }
    ret_sp = sp_depth;
    gen_block(body);
    if (f) free_owned(0, 1);                           /* cayendo por el final */
    if (!f && memcheck) {
        /* --memcheck: al acabar Main se suelta todo, para que el resumen cuente solo lo perdido */
        free_owned(0, 1);
        for (i = 0; i < prog->globals.n; i++)
            if (IS_STRLIKE(global_type[i]) || IS_OBJ(global_type[i])) {
                Var g;
                g.kind = V_GLOBAL;
                g.off = global_off(i);
                g.type = global_type[i];
                push_ea(&g);
                rt_call(IS_STRLIKE(global_type[i]) ? "_dl_str_free" : "_dl_release", 1, 0);
                clear_global(g.off);
            }
        call_sym("_dl_tmp_release_all", 0);
    }
    if (f && IS_OBJ(cur_ret)) zero_d0();               /* sin return, nil */
    def_label(ret_label);
    if (f) {
        if (pass == 1) mark_need.v[fm.idx] = made_tmp;
        if (fm.on) {
            /* fuera los temporales de la función, menos el texto que devuelve */
            int skip = new_label(), keep = IS_STRLIKE(cur_ret) && !lent;
            if (!keep) tmp_newer(0, skip);               /* (d0, lo que devuelve, no se toca) */
            push_d0();
            push_sp_off(SLOT);                           /* la marca */
            rt_call(keep ? "_dl_tmp_release_keep" : "_dl_tmp_release_ret", 2, 0);
            def_label(skip);
            pop_args(1);
        }
        if (IS_OBJ(cur_ret) && !lent) {
            push_d0();
            rt_call("_dl_obj_float", 1, 0);
        }
        if (profile) {
            push_d0();
            call_sym("_dl_prof_leave", 0);
            pop_d0();
        }
    } else if (profile) {
        call_sym("_dl_prof_report", 0);
    }
    if (sp_depth) fatal("la pila no cuadra (fallo de dashc)");
    fn_epilogue(frameless, used, nframe);
    if (debug && pass == 2) {
        dbg_funcs.v[dbg_funcs.n - 1].end = new_label();
        def_label(dbg_funcs.v[dbg_funcs.n - 1].end);
    }
}

/* lo generado hasta un punto, para deshacer lo que venga después */
/* (también lo de la depuración: una función generada y tirada no debe dejar líneas que apunten a código que ya no
   está; el depurador ponía su NOP encima de otro código. Lo vio Forja) */
typedef struct {
    size_t code_n, data_n, chip_n;
    int relocs_n, fixups_n, labels_n, dlines_n, dfuncs_n, dvars_n, brk_n, srelocs_n, secfix_n, aligns_n;
    uint32_t bss, chipbss;
    nlong sink;
} Mark;

static Mark mark(void)
{
    Mark m;
    m.code_n = obj->code.n;
    m.data_n = obj->data.n;
    m.relocs_n = obj->relocs.n;
    m.fixups_n = fixups.n;
    m.labels_n = labels.n;
    m.dlines_n = dbg_lines.n;
    m.dfuncs_n = dbg_funcs.n;
    m.dvars_n = dbg_vars.n;
    m.brk_n = brk_sites.n;
    m.sink = sink_off;
#ifndef DASH_ELF
    m.chip_n = obj->chip.n;
    m.bss = obj->bss;
    m.chipbss = obj->chipbss;
    m.srelocs_n = obj->srelocs.n;
    m.secfix_n = sec_fix.n;
    m.aligns_n = asm_aligns.n;
#endif
    return m;
}

static void undo(Mark *m)
{
    obj->code.n = m->code_n;
    obj->data.n = m->data_n;
    dash_lits_undo(m->data_n);                         /* (sus datos ya no están) */
    obj->relocs.n = m->relocs_n;
    labels_undo(m->labels_n, m->fixups_n);
    fixups.n = m->fixups_n;
    labels.n = m->labels_n;
    dbg_lines.n = m->dlines_n;
    dbg_funcs.n = m->dfuncs_n;
    dbg_vars.n = m->dvars_n;
    brk_sites.n = m->brk_n;
    sink_off = m->sink;
#ifndef DASH_ELF
    obj->chip.n = m->chip_n;
    obj->bss = m->bss;
    obj->chipbss = m->chipbss;
    obj->srelocs.n = m->srelocs_n;
    sec_fix.n = m->secfix_n;
    asm_aligns.n = m->aligns_n;
    /* lo que se sabía de d0 y de los códigos de condición es de código que ya no está */
    d0_loaded = d0_stored = flags_at = d0_load_end = (uint32_t)-1;
#endif
}

static int gen_discarding;   /* gen_program: una función que no va en el ejecutable (solo sus errores) */

static void gen_function(int label, Func *f, NodeList *body)
{
    Mark m = mark();
    int i, r, k;

    /* primera pasada: todo en el marco, contando usos */
    slot_reg.n = 0;
    mark_need.n = 0;
    frameless = 0;
    pass = 1;
    nn_on = !debug && !memcheck;                       /* (--memcheck sigue tras el error con una zona a cero) */
    gen_function_pass(label, f, body);
    if (nn_bad) nn_on = 0;

    /* se deshace y se eligen los huecos más usados para d2-d7 */
    undo(&m);
    /* de más a menos usado: al primer registro libre durante toda su vida, desde que
       se asigna hasta su último uso (dos variables que no viven a la vez lo comparten) */
    for (i = 0; i < slot_reg.n; i++) slot_reg.v[i] = -1;
    while (!debug) {                                   /* (--debug: todas en el marco, donde las lee el depurador) */
        int best = -1, j;
        for (i = 0; i < slot_uses.n; i++)
            if (slot_reg.v[i] == -1 && slot_uses.v[i] >= MIN_USES && (best < 0 || slot_uses.v[i] > slot_uses.v[best]))
                best = i;
        if (best < 0) break;
        slot_reg.v[best] = -2;                         /* visto: si no hay registro, al marco */
        for (k = 0; (r = var_regs(slot_ptr.v[best], k)) >= 0; k++) {
            for (j = 0; j < slot_uses.n; j++)
                if (slot_reg.v[j] == r && slot_start.v[j] < slot_end.v[best] && slot_start.v[best] < slot_end.v[j])
                    break;
            if (j == slot_uses.n) {
                slot_reg.v[best] = r;
                break;
            }
        }
    }
    /* sin marco si todas las variables (no los parámetros) van en registros */
    frameless = 1;
    for (i = 0; i < slot_reg.n; i++) {
        if (slot_reg.v[i] < 0) slot_reg.v[i] = -1;
        if (slot_reg.v[i] < 0 && slot_off.v[i] < 0) frameless = 0;
    }
    if (debug || !CAN_FRAMELESS) frameless = 0;
    /* (--check: la segunda pasada no da otros errores; ni para una función que no va y se genera solo por ellos) */
    if (check_mode || gen_discarding) return;
    pass = 2;
    gen_function_pass(label, f, body);
    if (nn_bad && nn_on) {
        nn_on = 0;
        undo(&m);
        gen_function_pass(label, f, body);
    }
}

/* tamaño del árbol, y de paso cuántas veces se llama a cada función */
static int tree_size(Node *n);

static int list_size(NodeList *l)
{
    int i, s = 0;
    for (i = 0; i < l->n; i++) s += tree_size(l->v[i]);
    return s;
}

static int tree_size(Node *n)
{
    int idx;
    if (!n) return 0;
    if (n->kind == E_CALL && find_func(n->name, &idx)) call_sites[idx]++;
    return 1 + tree_size(n->a) + tree_size(n->b) + tree_size(n->x->c) +
           list_size(&n->args) + list_size(&n->x->body) + list_size(&n->x->els);
}

/* ¿se asigna a name en el árbol? */
static int assigns(Node *n, const char *name);

static int list_assigns(NodeList *l, const char *name)
{
    int i;
    for (i = 0; i < l->n; i++)
        if (assigns(l->v[i], name)) return 1;
    return 0;
}

static int assigns(Node *n, const char *name)
{
    if (!n) return 0;
    if ((n->kind == S_ASSIGN || n->kind == S_VAR || n->kind == S_FOR) && !strcmp(n->name, name)) return 1;
    return list_assigns(&n->x->body, name) || list_assigns(&n->x->els, name);
}

static void gen_one(int idx, int label, Func *f, NodeList *body)
{
#ifndef DASH_ELF
    /* lo ya hecho, aparte (menos lo último, que aún pueden mirar las mejoras de def_label y load_var): con un programa
       grande, el código y los datos no crecen copiándolo todo (gen_program los junta al acabar) */
    buf_spill(&obj->code, 64);
    buf_spill(&obj->data, 64);
    rel_spill();
    lpos_trim((nlong)obj->code.n - 64);
#endif
    VEC_PUSH(inl_stack, idx);
    gen_function(label, f, body);
    inl_stack.n--;
}

/* ¿usa el programa teclas o clics? (las ventanas piden esos mensajes: IDCMP) */
static void find_uses_expr(Node *n)
{
    int i;
    if (!n) return;
    if (n->kind == E_CALL && !strncmp(n->name, "key_", 4)) uses_keys = 1;
    if (n->kind == E_CALL && !find_func(n->name, NULL)) {
        static const char *gad[] = {"button_", "checkbox_", "slider_", "textfield_", "listview_", "gadget_",
                                    "cycle_", "radio_", "integer_", "palette_", "number_", NULL};
        for (i = 0; gad[i]; i++)
            if (!strncmp(n->name, gad[i], strlen(gad[i]))) uses_gadgets = needs_gt = 1;
        if (!strncmp(n->name, "gt_", 3) || !strncmp(n->name, "menu_", 5)) needs_gt = 1;
        if (!strncmp(n->name, "mui_", 4)) uses_mui = 1;
        if (!strncmp(n->name, "tls_", 4) || !strncmp(n->name, "https_", 6)) uses_tls = 1;
        if (!strcmp(n->name, "gfx_ellipse_fill") || !strcmp(n->name, "gfx_circle_fill") ||
            !strncmp(n->name, "gfx_poly_", 9))
            needs_area = 1;
        /* button_create(..., "_Vale"): la tecla del gadget */
        if ((!strcmp(n->name, "button_create") || !strcmp(n->name, "checkbox_create")))
            for (i = 0; i < n->args.n; i++)
                if (n->args.v[i]->kind == E_STR && memchr(n->args.v[i]->x->str, '_', n->args.v[i]->x->len))
                    gadget_keys = uses_keys = 1;
    }
    find_uses_expr(n->a);
    find_uses_expr(n->b);
    find_uses_expr(n->x->c);
    for (i = 0; i < n->args.n; i++) find_uses_expr(n->args.v[i]);
}

static void find_uses(NodeList *l)
{
    int i;
    for (i = 0; i < l->n; i++) {
        Node *n = l->v[i];
        if (n->kind == S_ON && n->val == ON_KEY) uses_keys = 1;
        if (n->kind == S_ON && (n->val == ON_CLICK || n->val == ON_RIGHTCLICK)) uses_click = 1;
        if (n->kind == S_ON && n->val == ON_INACTIVE) uses_inactive = 1;
        if (n->kind == S_ON && n->val == ON_GADGET) uses_gadgets = needs_gt = 1;
        if (n->kind == S_ON && n->val == ON_MENU) needs_gt = 1;
        find_uses_expr(n->a);
        find_uses_expr(n->b);
        find_uses(&n->x->body);
        find_uses(&n->x->els);
    }
}

/* De cada ventana, su DashWinDesc (runtime/api.c), con las propiedades y los valores por defecto de ./dash */
static void gen_window_descs(void)
{
    int i, j;
    for (i = 0; i < prog->windows.n; i++) {
        WindowDef *wd = &prog->windows.v[i];
        nlong left = 50, top = 50, width = 0, height = 0, flags = 1 | 2 | 4 | 32, k;
        const char *title = "";
        static const char *const fl[] = {"closegadget", "dragbar", "depthgadget", "sizegadget", "borderless", "activate",
                                         "rmbtrap", "backdrop"};
        for (j = 0; j < wd->props.n; j++) {
            Node *v = wd->props.v[j];
            int f;
            if (!strcmp(v->name, "title")) {
                if (v->kind != E_STR) fatal_at(v->line, v->col, "title es un texto");
                title = v->x->str;
                continue;
            }
            if (!fold(v, &k)) fatal_at(v->line, v->col, "%s tiene que ser un valor fijo", v->name);
            if (!strcmp(v->name, "left")) left = k;
            else if (!strcmp(v->name, "top")) top = k;
            else if (!strcmp(v->name, "width")) width = k;
            else if (!strcmp(v->name, "height")) height = k;
            else {
                for (f = 0; f < 8 && strcmp(fl[f], v->name); f++)
                    ;
                if (f < 8) flags = k ? flags | 1L << f : flags & ~(1L << f);
            }
        }
        code_align();
        def_label(win_desc_label[i]);                  /* DashWinDesc */
        code_data_ptr(add_string(title, (int)strlen(title)));
        code_long((uint32_t)left);
        code_long((uint32_t)top);
        code_long((uint32_t)width);
        code_long((uint32_t)height);
        code_long((uint32_t)flags);
        code_long(0x200 | (uses_keys ? 0x400 : 0) | (uses_click ? 0x8 : 0) |   /* CLOSEWINDOW, RAWKEY, MOUSEBUTTONS */
                  (uses_inactive ? 0x80000 : 0) |                             /* INACTIVEWINDOW */
                  (needs_gt ? 0x174 : 0));   /* GADGETUP, GADGETDOWN, MOUSEMOVE, MENUPICK, REFRESHWINDOW */
    }
}

/* TY_NAMED (un nombre de tipo que el analizador aún no conocía) -> su struct */
static int resolve_type(int t, int line, int col)
{
    int d = 0;
    while (t >= TY_ARR) {
        t -= TY_ARR;
        d++;
    }
    if (t >= TY_NAMED && (!strncmp(type_names.v[t - TY_NAMED], "Task#", 5) ||
                          !strncmp(type_names.v[t - TY_NAMED], "Chan#", 5)))
        return TY_INT + d * TY_ARR;
    if (t >= TY_NAMED && !strncmp(type_names.v[t - TY_NAMED], "Ptr ", 4))
        return aptr_of(type_names.v[t - TY_NAMED] + 4, line, col) + d * TY_ARR;
    if (t >= TY_NAMED) {
        int si = find_struct(type_names.v[t - TY_NAMED]);
        if (si < 0 && first_enum(type_names.v[t - TY_NAMED]) >= 0) return TY_INT + d * TY_ARR;   /* un enum es Int */
        if (si < 0) fatal_at(line, col, "el tipo %s no existe", type_names.v[t - TY_NAMED]);
        t = TY_STRUCT + si;
    }
    return t + d * TY_ARR;
}

/* ---- tareas de valores (docs/TAREAS_DISEÑO.md, T2): textos, listas, diccionarios y structs a una tarea ---- */

/* el R de un Task[R] sin resolver ("Task#R"), resuelto; -1 si t no es un Task[R] */
static int task_ret_of(int t, int line, int col)
{
    if (t < TY_NAMED || t >= TY_ARR || strncmp(type_names.v[t - TY_NAMED], "Task#", 5)) return -1;
    return resolve_type(atoi(type_names.v[t - TY_NAMED] + 5), line, col);
}

/* un tipo resuelto que va tal cual (un número): Int, Bool, Float, Fixed, un enum, un Pointer, Void */
static int task_plain(int t)
{
    return !IS_STRLIKE(t) && !IS_OBJ(t);
}

/* f va con puente: recibe o da un texto, una lista, un diccionario o un struct (tipos aún sin resolver) */
static int task_bridged(Func *f)
{
    int i;
    if (f->native) return 0;
    for (i = 0; i < f->params.n; i++)
        if (!task_plain(resolve_type(f->params.v[i].type, f->line, f->col))) return 1;
    return f->declared && !task_plain(resolve_type(f->ret, f->line, f->col));
}

/* el R de x = task_start(f, ...) con f con puente; -1 si no */
static int task_start_ret(Node *e)
{
    Func *f;
    if (!e || e->kind != E_CALL || (strcmp(e->name, "task_start") && strcmp(e->name, "task_start_with")) ||
        e->args.n < 1 || (e->args.v[0]->kind != E_VAR && e->args.v[0]->kind != E_FUNCREF))
        return -1;
    if (!(f = find_func(e->args.v[0]->name, NULL)) || !task_bridged(f)) return -1;
    return resolve_type(f->ret, f->line, f->col);
}

/* hay tareas de valores: no en DashOS (sus tareas aún comparten la memoria: su runtime no lleva el MSG_RUNTIME) */
static int task_values_ok(void)
{
#if defined(DASH_X64)
    return !x64_dashos;
#elif defined(DASH_A64)
    return a64_escritorio;
#else
    return 1;
#endif
}

typedef struct { const char *name; int ret; } TaskVar;
static struct { TaskVar *v; int n, cap; } task_vars;

static void task_var(const char *name, int ret)
{
    TaskVar tv;
    if (ret < 0 || (task_plain(ret) && !task_values_ok())) return;
    tv.name = name;
    tv.ret = ret;
    VEC_PUSH(task_vars, tv);
}

static void task_collect(NodeList *l)
{
    int i;
    for (i = 0; i < l->n; i++) {
        Node *n = l->v[i];
        if (n->kind == S_VAR) {
            int r = task_ret_of(n->x->type, n->line, n->col);
            task_var(n->name, r >= 0 ? r : task_start_ret(n->a));
        } else if (n->kind == S_ASSIGN) {
            task_var(n->name, task_start_ret(n->a));
        }
        task_collect(&n->x->body);
        task_collect(&n->x->els);
    }
}

/* task_result(t) de una tarea de valores o de un Task[R]: "@task_result", con val su tipo (el R de t; el de una
   tarea de números sin puente, _dash_task_result_v lo da tal cual) */
static void task_mark(Node *n)
{
    int i;
    if (!n) return;
    if (n->kind == E_CALL && !strcmp(n->name, "task_result") && n->args.n == 1 && n->args.v[0]->kind == E_VAR)
        for (i = task_vars.n - 1; i >= 0; i--)
            if (!strcmp(task_vars.v[i].name, n->args.v[0]->name)) {
                n->name = "@task_result";
                n->val = task_vars.v[i].ret;
                break;
            }
    task_mark(n->a);
    task_mark(n->b);
    task_mark(n->x->c);
    for (i = 0; i < n->args.n; i++) task_mark(n->args.v[i]);
    for (i = 0; i < n->x->body.n; i++) task_mark(n->x->body.v[i]);
    for (i = 0; i < n->x->els.n; i++) task_mark(n->x->els.v[i]);
}

/* ---- canales (docs/TAREAS_DISEÑO.md, T3): Channel[T] es un Int para todo lo demás; lo que se hace con un canal
   pasa a "@ch_..." (gen_builtin), con val su T (resuelto) o, en "@ch_new", cómo viaja un T ---- */

/* el T de un "Chan#T" sin resolver, resuelto; -1 si no lo es */
static int chan_of_type(int t, int line, int col)
{
    if (t < TY_NAMED || t >= TY_ARR || strncmp(type_names.v[t - TY_NAMED], "Chan#", 5)) return -1;
    return resolve_type(atoi(type_names.v[t - TY_NAMED] + 5), line, col);
}

/* el tipo escrito como argumento de channel(T): Pedido, String, [Int], {String: Punto}; -1 si no es un tipo */
static int type_of_expr(Node *e)
{
    static const char *const names[] = {"Int", "Bool", "String", "Float", "Double", "Fixed", "Pointer", "Func", NULL};
    static const int types[] = {TY_INT, TY_BOOL, TY_STR, TY_FLOAT, TY_DOUBLE, TY_FIXED, TY_INT, TY_INT};
    int i, k, v;
    if (e->kind == E_VAR) {
        for (i = 0; names[i]; i++)
            if (!strcmp(e->name, names[i])) return types[i];
        if ((i = find_struct(e->name)) >= 0) return TY_STRUCT + i;
        if (first_enum(e->name) >= 0) return TY_INT;
        return -1;
    }
    if (e->kind == E_LIST && e->args.n == 1)
        return (k = type_of_expr(e->args.v[0])) < 0 ? -1 : k + TY_ARR;
    if (e->kind == E_DICT && e->args.n == 2) {
        if ((k = type_of_expr(e->args.v[0])) < 0 || (v = type_of_expr(e->args.v[1])) < 0) return -1;
        return dict_type(k, v);
    }
    return -1;
}

static int msg_kind(Node *at, int t)                  /* _DASH_MSG_VAL, _OBJ o _STR */
{
    if (t == TY_DOUBLE) fatal_node(at, "channel: un Double todavía no viaja solo por un canal; dentro de un struct, sí");
    return t == TY_STR ? 2 : IS_OBJ(t) ? 1 : 0;
}

typedef struct { const char *name; int type; } ChanVar;
static struct { ChanVar *v; int n, cap; } chan_vars, struct_vars;   /* (de un cuerpo) su T; su struct (TY_STRUCT+n) */

static int cv_find(void *vars, const char *name)
{
    struct { ChanVar *v; int n, cap; } *l = vars;
    int i;
    for (i = l->n - 1; i >= 0; i--)
        if (!strcmp(l->v[i].name, name)) return l->v[i].type;
    return -1;
}

static void cv_add(void *vars, const char *name, int type)
{
    struct { ChanVar *v; int n, cap; } *l = vars;
    ChanVar cv;
    if (type < 0) return;
    cv.name = name;
    cv.type = type;
    VEC_PUSH(*l, cv);
}

static int field_type_of(int st, const char *name)    /* (sin resolver) -1 si no lo tiene */
{
    int j;
    if (st < TY_STRUCT || !IS_STRUCT(st)) return -1;
    for (j = 0; j < prog->structs.v[st - TY_STRUCT].fields.n; j++)
        if (!strcmp(prog->structs.v[st - TY_STRUCT].fields.v[j].name, name))
            return prog->structs.v[st - TY_STRUCT].fields.v[j].type;
    return -1;
}

static int struct_of(Node *e)                          /* TY_STRUCT + n, o -1 */
{
    int t = -1, idx;
    Func *f;
    if (!e) return -1;
    if (e->kind == E_VAR) return cv_find(&struct_vars, e->name);
    if (e->kind == E_CALL) {
        if ((idx = find_struct(e->name)) >= 0) return TY_STRUCT + idx;
        if ((f = find_func(e->name, NULL)) && f->declared) t = resolve_type(f->ret, f->line, f->col);
    } else if (e->kind == E_FIELD) {
        if ((t = field_type_of(struct_of(e->a), e->name)) >= 0) t = resolve_type(t, e->line, e->col);
    }
    return t >= 0 && IS_STRUCT(t) ? t : -1;
}

static int chan_of(Node *e)                            /* su T, o -1 si no es un canal conocido */
{
    Func *f;
    if (!e) return -1;
    if (e->kind == E_CALL && !strcmp(e->name, "channel") && e->args.n >= 1) return type_of_expr(e->args.v[0]);
    if (e->kind == E_CALL && !strcmp(e->name, "@ch_new")) return (int)e->b->val;
    if (e->kind == E_CALL && (f = find_func(e->name, NULL))) return chan_of_type(f->ret, f->line, f->col);
    if (e->kind == E_VAR) return cv_find(&chan_vars, e->name);
    if (e->kind == E_FIELD) return chan_of_type(field_type_of(struct_of(e->a), e->name), e->line, e->col);
    return -1;
}

static void chan_collect(NodeList *l)
{
    int i, t;
    for (i = 0; i < l->n; i++) {
        Node *n = l->v[i];
        if (n->kind == S_VAR) {
            if ((t = chan_of_type(n->x->type, n->line, n->col)) >= 0) cv_add(&chan_vars, n->name, t);
            else if ((t = resolve_type(n->x->type, n->line, n->col)) >= 0 && IS_STRUCT(t)) cv_add(&struct_vars, n->name, t);
        } else if (n->kind == S_ASSIGN) {
            if ((t = chan_of(n->a)) >= 0) cv_add(&chan_vars, n->name, t);
            else cv_add(&struct_vars, n->name, struct_of(n->a));
        }
        chan_collect(&n->x->body);
        chan_collect(&n->x->els);
    }
}

static Node *ch_call(Node *like, const char *name, nlong val)
{
    Node *n = node_alloc();
    n->kind = E_CALL;
    n->name = (char *)name;
    n->val = val;
    n->line = like->line;
    n->col = like->col;
    n->file = like->file;
    return n;
}

static void chan_rewrite(Node *n)
{
    static const char *const methods[] = {"send", "receive", "try_receive", "pending", "close", "closed", "signal",
                                          NULL};
    static const char *const calls[] = {"@ch_send", "@ch_recv", "@ch_try", "@ch_pending", "@ch_close", "@ch_closed",
                                        "@ch_signal"};
    static const int nargs[] = {1, 0, 0, 0, 0, 0, 0};
    int i, t = -1;
    if (!n) return;
    chan_rewrite(n->a);
    chan_rewrite(n->b);
    chan_rewrite(n->x->c);
    for (i = 0; i < n->args.n; i++) chan_rewrite(n->args.v[i]);
    for (i = 0; i < n->x->body.n; i++) chan_rewrite(n->x->body.v[i]);
    for (i = 0; i < n->x->els.n; i++) chan_rewrite(n->x->els.v[i]);
    if (n->kind == E_CALL && !strcmp(n->name, "channel")) {
        /* channel(T) o channel(T, n): "@ch_new" (b, un E_INT con su T) con su tope (0: sin tope) */
        Node *cap;
        if (n->args.n < 1 || n->args.n > 2 || (t = type_of_expr(n->args.v[0])) < 0)
            fatal_node(n, "channel(T) o channel(T, n): T es un tipo (Int, String, Punto, [Int]...)");
        cap = n->args.n == 2 ? n->args.v[1] : ch_call(n, "", 0);
        if (n->args.n < 2) cap->kind = E_INT;
        n->name = "@ch_new";
        n->val = msg_kind(n, t);
        n->b = ch_call(n, "", t);
        n->b->kind = E_INT;
        n->args.v[0] = cap;
        n->args.n = 1;
    } else if (n->kind == E_MCALL && (t = chan_of(n->a)) >= 0) {
        NodeList args = {0};
        for (i = 0; methods[i] && strcmp(methods[i], n->name); i++) ;
        if (!methods[i]) fatal_node(n, "un canal no tiene el método %s (send, receive, try_receive, pending, close, "
                                       "closed, signal)", n->name);
        if (n->args.n != nargs[i]) fatal_node(n, "%s de un canal lleva %d argumento(s)", n->name, nargs[i]);
        NL_PUSH(args, n->a);
        if (nargs[i]) NL_PUSH(args, n->args.v[0]);
        n->kind = E_CALL;
        n->name = (char *)calls[i];
        n->val = t;
        n->a = NULL;
        n->args = args;
    } else if (n->kind == S_FOREACH && (t = chan_of(n->a)) >= 0) {
        /* for m in c: while "@ch_next"(c) con m = "@ch_got"(c) delante */
        Node *c = n->a, *got = ch_call(n, "@ch_got", t), *set = ch_call(n, "", 0);
        NodeList body = {0};
        NL_PUSH(got->args, c);
        set->kind = S_ASSIGN;
        set->name = n->name;
        set->a = got;
        NL_PUSH(body, set);
        for (i = 0; i < n->x->body.n; i++) NL_PUSH(body, n->x->body.v[i]);
        n->kind = S_WHILE;
        n->a = ch_call(n, "@ch_next", 0);
        NL_PUSH(n->a->args, c);
        node_ext(n)->body = body;
    }
}

/* los canales de un cuerpo: sus variables (y las de struct, para s.c), y lo que se hace con ellos */
static void chan_types(NodeList *body, Func *f)
{
    int j, t;
    chan_vars.n = struct_vars.n = 0;
    for (j = 0; f && j < f->params.n; j++) {
        if ((t = chan_of_type(f->params.v[j].type, f->line, f->col)) >= 0) cv_add(&chan_vars, f->params.v[j].name, t);
        else if ((t = resolve_type(f->params.v[j].type, f->line, f->col)) >= 0 && IS_STRUCT(t))
            cv_add(&struct_vars, f->params.v[j].name, t);
    }
    chan_collect(body);
    for (j = 0; j < body->n; j++) chan_rewrite(body->v[j]);
}

/* antes de resolver los tipos (después, un Task[R] ya es un Int): las variables globales, los parámetros y las
   locales de cada cuerpo que guardan una tarea de valores, por su nombre, y sus task_result; y los canales */
static void task_types(Program *p)
{
    int i, j, globals;
    task_vars.n = 0;
    for (i = 0; i < p->globals.n; i++) {
        int r = task_ret_of(p->globals.v[i].type, p->globals.v[i].line, p->globals.v[i].col);
        task_var(p->globals.v[i].name, r >= 0 ? r : task_start_ret(p->globals.v[i].init));
    }
    globals = task_vars.n;
    for (i = 0; i <= p->funcs.n; i++) {
        NodeList *body = i < p->funcs.n ? &p->funcs.v[i].body : &p->main;
        task_vars.n = globals;
        if (i < p->funcs.n)
            for (j = 0; j < p->funcs.v[i].params.n; j++)
                task_var(p->funcs.v[i].params.v[j].name,
                         task_ret_of(p->funcs.v[i].params.v[j].type, p->funcs.v[i].line, p->funcs.v[i].col));
        task_collect(body);
        for (j = 0; j < body->n; j++) task_mark(body->v[j]);
        chan_types(body, i < p->funcs.n ? &p->funcs.v[i] : NULL);
    }
}

/* el cuerpo que se resuelve (Main o una función, con sus parámetros): sus variables tapan a las funciones */
static NodeList *resolving_body;
static Func *resolving_func;
static int list_assigns(NodeList *l, const char *name);

/* las de los for x in lista en los que está lo que se resuelve: fuera del bucle, ese nombre es el de la función */
static struct EachName { const char *name; struct EachName *up; } *each_names;

static int is_local_name(const char *name)
{
    int i;
    struct EachName *en;
    for (en = each_names; en; en = en->up)
        if (!strcmp(en->name, name)) return 1;
    for (i = 0; resolving_func && i < resolving_func->params.n; i++)
        if (!strcmp(resolving_func->params.v[i].name, name)) return 1;
    return resolving_body && list_assigns(resolving_body, name);
}

/* Una constante que no es un número fijo (un texto, un Float): su valor en cada sitio donde se usa */
static void subst_consts(Node **pe)
{
    Node *e = *pe;
    int i;
    nlong k;
    if (!e) return;
    if (e->kind == E_VAR) {
        if (first_global(e->name, 0) >= 0) return;
        Func *fv;
        if ((fv = find_func(e->name, NULL)) && !is_local_name(e->name)) {
            e->kind = E_FUNCREF;                       /* una función como valor */
            fv->as_value = 1;
            return;
        }
        if ((i = first_const(e->name)) >= 0) {
                Node *v = prog->consts.v[i].value;
                if (v->kind == E_FLOAT || !fold(v, &k)) {
                    subst_consts(&prog->consts.v[i].value);
                    *pe = prog->consts.v[i].value;
                }
                return;
            }
        return;
    }
    subst_consts(&e->a);
    subst_consts(&e->b);
    subst_consts(&e->x->c);
    for (i = 0; i < e->args.n; i++) subst_consts(&e->args.v[i]);
}

static void resolve_list(NodeList *l)
{
    int i;
    for (i = 0; i < l->n; i++) {
        Node *n = l->v[i];
        subst_consts(&n->a);
        subst_consts(&n->b);
        subst_consts(&n->x->c);
        for (int j = 0; j < n->args.n; j++) subst_consts(&n->args.v[j]);
        if (n->kind == S_VAR) node_ext(n)->type = resolve_type(n->x->type, n->line, n->col);
        if (n->kind == S_FOREACH) {
            struct EachName en;
            en.name = n->name;
            en.up = each_names;
            each_names = &en;
            resolve_list(&n->x->body);
            each_names = en.up;
        } else resolve_list(&n->x->body);
        resolve_list(&n->x->els);
    }
}

/* De cada struct, su _DashType { destroy, tamaño, métodos, campos } y su destroy: libera los textos y
   suelta los objetos de sus campos (_dash_release_child, como el de ./dash). Van en el código. */
static void gen_struct_types(void)
{
    int si, i;
    for (si = 0; si < prog->structs.n; si++) {
        Struct *st = &prog->structs.v[si];
        int destroy = -1, tab;
        for (i = 0; i < st->fields.n; i++)
            if ((IS_STRLIKE(st->fields.v[i].type) || IS_OBJ(st->fields.v[i].type)) && !st->fields.v[i].weak)
                destroy = new_label();
        if (destroy >= 0) {
            def_label(destroy);
            destroy_begin();
            for (i = 0; i < st->fields.n; i++) {
                int ft = st->fields.v[i].type;
                if ((!IS_STRLIKE(ft) && !IS_OBJ(ft)) || st->fields.v[i].weak) continue;
                destroy_field(field_off(i), IS_STRLIKE(ft) ? "_dl_str_free" : "_dl_release_child");
            }
            destroy_end();
        }
        code_align();
        def_label(desc_label[si]);
        tab = st->ifaces.n ? new_label() : -1;
        code_ptr(destroy);                             /* _DashType: destroy, size, methods, fields */
        code_long((uint32_t)struct_bytes(st->fields.n));
        {
            /* fields: sus campos de texto (2), objeto (1) y débiles (3), (offset << 2) | tipo y un 0, para copiar
               el struct a otra tarea (el MSG_RUNTIME de compiler/codegen.py, T2); NULL si no tiene */
            int fm = -1;
            for (i = 0; i < st->fields.n; i++)
                if (fm < 0 && (IS_STRLIKE(st->fields.v[i].type) || IS_OBJ(st->fields.v[i].type))) fm = new_label();
            code_ptr(tab);
            code_ptr(fm);
            if (fm >= 0) {
                def_label(fm);
                for (i = 0; i < st->fields.n; i++) {
                    int ft = st->fields.v[i].type;
                    if (IS_STRLIKE(ft) || IS_OBJ(ft))
                        code_long((uint32_t)field_off(i) << 2 | (IS_STRLIKE(ft) ? 2 : st->fields.v[i].weak ? 3 : 1));
                }
                code_long(0);
            }
        }
        if (st->ifaces.n) {
            /* la tabla de métodos de sus interfaces: detrás */
            int j, k;
            code_align();
            def_label(tab);
            for (k = 0; k < prog->nslots; k++) {
                /* el método de este slot: de una de sus interfaces, con su "Struct.metodo" */
                const char *mname = NULL;
                int fi = -1;
                for (j = 0; j < st->ifaces.n && !mname; j++) {
                    int ii = find_struct(st->ifaces.v[j]), q;
                    if (ii < 0 || !prog->structs.v[ii].iface) {
                        src_name = src_files.v[st->file];
                        fatal_at(st->line, st->col, "%s no es una interfaz", st->ifaces.v[j]);
                    }
                    for (q = 0; q < prog->structs.v[ii].methods.n; q++)
                        if (prog->structs.v[ii].methods.v[q].slot == k) mname = prog->structs.v[ii].methods.v[q].name;
                }
                if (mname) {
                    char full[256];
                    snprintf(full, sizeof full, "%s.%s", st->name, mname);
                    if (!find_func(full, &fi)) {
                        src_name = src_files.v[st->file];     /* (el fichero del struct, no el último leído) */
                        fatal_at(st->line, st->col, "%s no tiene el método %s de su interfaz", st->name, mname);
                    }
                }
                code_ptr(mname ? func_label[fi] : -1);
            }
        }
    }
}

/* ---- --debug: el texto del HUNK_DEBUG (docs/DEPURADOR_LOOP.md) ---- */

static void dbg_printf(const char *fmt, ...)
{
    char tmp[2200];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    buf_bytes(&debug_info, tmp, (size_t)(n < (int)sizeof tmp ? n : (int)sizeof tmp - 1));
}

/* un tipo como en Dash, sin espacios: Int, String, Punto, [Int], {String:Int} */
static void dbg_type(int t)
{
    if (IS_ARR(t)) {
        dbg_printf("[");
        dbg_type(t - TY_ARR);
        dbg_printf("]");
    } else if (IS_DICT(t)) {
        dbg_printf("{");
        dbg_type(dict_types.v[t - TY_DICT].key);
        dbg_printf(":");
        dbg_type(dict_types.v[t - TY_DICT].val);
        dbg_printf("}");
    } else if (IS_STRUCT(t)) {
        dbg_printf("%s", prog->structs.v[t - TY_STRUCT].name);
    } else {
        static const char *const names[] = {"Void", "Int", "Bool", "String", "Char", "Nil", "Float", "Double", "Fixed"};
        dbg_printf("%s", t >= 0 && t <= TY_FIXED ? names[t] : "Int");
    }
}

/* Una cosa por línea: F ficheros, G globales (desplazamiento en el hunk de datos), S campos de los structs
   (desplazamiento desde el puntero al objeto), P funciones (dónde empiezan y acaban en el hunk de código), V sus
   variables y parámetros (desplazamiento sobre a5, línea donde se declaran) y L el NOP de cada línea. */
static void debug_text(Program *p)
{
    int i, j;
    debug_info.n = 0;
    dbg_printf("DASH-DEBUG 1\n");
#ifdef DASH_PPC
    dbg_printf("H %d\nM %d\n", (int)dbg_stub, (int)dbg_mark);
#endif
    for (i = 0; i < src_files.n; i++) dbg_printf("F %d %s\n", i, src_files.v[i]);
    for (i = 0; i < p->globals.n; i++) {
        dbg_printf("G %s ", p->globals.v[i].name);
        dbg_type(global_type[i]);
        dbg_printf(" %d %d\n", (int)global_off(i), p->globals.v[i].file);
    }
    for (i = 0; i < p->structs.n; i++) {
        Struct *st = &p->structs.v[i];
        if (st->iface) continue;
        for (j = 0; j < st->fields.n; j++) {
            dbg_printf("S %s %s ", st->name, st->fields.v[j].name);
            dbg_type(resolve_type(st->fields.v[j].type, st->fields.v[j].line, st->fields.v[j].col));
            dbg_printf(" %d\n", 4 * j);
        }
    }
    for (i = 0; i < dbg_funcs.n; i++) {
        DbgFunc *d = &dbg_funcs.v[i];
        dbg_printf("P %d %s %ld %ld %d %d\n", i, d->name, labels.v[d->start], labels.v[d->end], d->file, d->line);
    }
    for (i = 0; i < dbg_vars.n; i++) {
        DbgVar *d = &dbg_vars.v[i];
        dbg_printf("V %d %s ", d->func, d->name);
        dbg_type(d->type);
        dbg_printf(" %d %d\n", d->off, d->line);
    }
    for (i = 0; i < dbg_lines.n; i++)
        dbg_printf("L %ld %d %d\n", labels.v[dbg_lines.v[i].label], dbg_lines.v[i].file, dbg_lines.v[i].line);
}

/* ¿hay alguna llamada (una función, un builtin, Print) en estas sentencias? Un bucle que llama a algo mira Ctrl-C en cada
   vuelta aunque acabe solo (un for con time_delay puede tardar minutos), porque a su lado no cuesta nada; uno sin
   llamadas que acaba solo (un for, un while que cuenta) no lo mira */
static int node_calls(Node *n)
{
    int i;
    if (!n) return 0;
    if (n->kind == E_CALL || n->kind == S_PRINT) return 1;
    for (i = 0; i < n->args.n; i++)
        if (node_calls(n->args.v[i])) return 1;
    for (i = 0; i < n->x->body.n; i++)
        if (node_calls(n->x->body.v[i])) return 1;
    for (i = 0; i < n->x->els.n; i++)
        if (node_calls(n->x->els.v[i])) return 1;
    return node_calls(n->a) || node_calls(n->b) || node_calls(n->x->c);
}

static int body_calls(NodeList *b)
{
    int i;
    for (i = 0; i < b->n; i++)
        if (node_calls(b->v[i])) return 1;
    return 0;
}

/* ¿llama el programa a algo que atiende Ctrl-C por su cuenta? (entonces sus bucles no lo miran) */
static int handles_break(Node *n)
{
    int i;
    static const char *own[] = { "break_check", "single_instance", "mui_wait_event", "mui_wait_event_signals", NULL };
    if (!n) return 0;
    if (n->kind == E_CALL && n->name) {
        if (!strncmp(n->name, "cx_", 3)) return 1;
        for (i = 0; own[i]; i++)
            if (!strcmp(n->name, own[i])) return 1;
    }
    for (i = 0; i < n->args.n; i++)
        if (handles_break(n->args.v[i])) return 1;
    for (i = 0; i < n->x->body.n; i++)
        if (handles_break(n->x->body.v[i])) return 1;
    for (i = 0; i < n->x->els.n; i++)
        if (handles_break(n->x->els.v[i])) return 1;
    return handles_break(n->a) || handles_break(n->b) || handles_break(n->x->c);
}

static int prog_handles_break(Program *p)
{
    int i, j;
    for (i = 0; i < p->main.n; i++)
        if (handles_break(p->main.v[i])) return 1;
    for (i = 0; i < p->funcs.n; i++)
        for (j = 0; j < p->funcs.v[i].body.n; j++)
            if (handles_break(p->funcs.v[i].body.v[j])) return 1;
    for (i = 0; i < p->globals.n; i++)
        if (handles_break(p->globals.v[i].init)) return 1;
    return 0;
}

void gen_program(Program *p, Obj *o)
{
    int i, main_label, again, files_label, brk_label = -1;
    (void)brk_label;
    prog = p;
    obj = o;
    {
        const char *e = getenv("DASH_TEST_AUTOCLOSE");
        autoclose = e ? atoi(e) : 0;
        if (autoclose < 0) autoclose = 0;
        e = getenv("DASH_PRINT_FLUSH");
        print_flush = e && *e && strcmp(e, "0");
        /* Ctrl-C en los bucles, como ./dash --gcc (BREAK_RUNTIME): no si el programa lo atiende él (break_check,
           single_instance, la espera de MUI, los commodities) ni con DASH_NO_BREAK=1 */
        e = getenv("DASH_NO_BREAK");
        auto_brk = !(e && *e && strcmp(e, "0")) && !prog_handles_break(p);
    }

    call_sites = xmalloc(sizeof(int) * (p->funcs.n + 1));
    body_size = xmalloc(sizeof(int) * (p->funcs.n + 1));
    needed = xmalloc(sizeof(int) * (p->funcs.n + 1));
    param_set = xmalloc(sizeof(*param_set) * (p->funcs.n + 1));
    list_size(&p->main);
    for (i = 0; i < p->funcs.n; i++) {
        Func *f = &p->funcs.v[i];
        int j;
        body_size[i] = list_size(&f->body);
        param_set[i] = xmalloc(f->params.n + 1);
        for (j = 0; j < f->params.n; j++) param_set[i][j] = (unsigned char)list_assigns(&f->body, f->params.v[j].name);
    }

    func_label = xmalloc(sizeof(int) * (p->funcs.n + 1));
    for (i = 0; i < p->funcs.n; i++) {
        if (first_func(p->funcs.v[i].name) < i)
            fatal_at(p->funcs.v[i].line, p->funcs.v[i].col, "la función %s ya existe", p->funcs.v[i].name);
        func_label[i] = new_label();
    }

    /* las @amiga struct: su disposición (antes de los tipos: "Ptr X") */
    for (i = 0; i < p->amiga.n; i++) amiga_lay(i);
    /* los nombres de tipos, a sus structs (también lo que guarda cada diccionario) */
    for (i = 0; i < dict_types.n; i++) dict_types.v[i].val = resolve_type(dict_types.v[i].val, 0, 0);
    task_types(p);       /* (Task[R] y Channel[T]: antes de que sean un Int) */
    desc_label = xmalloc(sizeof(int) * (p->structs.n + 1));
    for (i = 0; i < p->structs.n; i++) {
        int j;
        Struct *st = &p->structs.v[i];
        if (find_struct(st->name) < i) {
            src_name = src_files.v[st->file];
            fatal_at(st->line, st->col, "el struct %s ya existe", st->name);
        }
        for (j = 0; j < st->fields.n; j++)
            st->fields.v[j].type = resolve_type(st->fields.v[j].type, st->fields.v[j].line, st->fields.v[j].col);
        desc_label[i] = new_label();
    }
    for (i = 0; i < p->globals.n; i++) {
        p->globals.v[i].type = resolve_type(p->globals.v[i].type, p->globals.v[i].line, p->globals.v[i].col);
        subst_consts(&p->globals.v[i].init);
    }
    /* un nombre global es de una sola cosa (como en --gcc): una constante, una variable global o una función */
    for (i = 0; i < p->globals.n; i++) {
        Global *g = &p->globals.v[i];
        if (first_const(g->name) >= 0) {
            src_name = src_files.v[g->file];
            fatal_at(g->line, g->col, "%s ya existe: es una constante", g->name);
        }
        if (first_global(g->name, 0) < i) {
            src_name = src_files.v[g->file];
            fatal_at(g->line, g->col, "la variable global %s ya existe", g->name);
        }
    }
    for (i = 0; i < p->funcs.n; i++) {
        Func *f = &p->funcs.v[i];
        if (first_global(f->name, 0) >= 0) {
            src_name = src_files.v[f->file];
            fatal_at(f->line, f->col, "%s ya existe: es una variable global", f->name);
        }
        if (first_const(f->name) >= 0) {
            src_name = src_files.v[f->file];
            fatal_at(f->line, f->col, "%s ya existe: es una constante", f->name);
        }
    }
    for (i = 0; i < p->funcs.n; i++) {
        Func *f = &p->funcs.v[i];
        int j;
        for (j = 0; j < f->params.n; j++) f->params.v[j].type = resolve_type(f->params.v[j].type, f->line, f->col);
        f->ret = resolve_type(f->ret, f->line, f->col);
        resolving_func = f;
        resolving_body = &f->body;
        resolve_list(&f->body);
    }
    resolving_func = NULL;
    resolving_body = &p->main;
    resolve_list(&p->main);
    resolving_body = NULL;

    /* globales: sus valores iniciales van en el hunk de datos (los textos, al empezar Main) */
    global_type = xmalloc(sizeof(int) * (p->globals.n + 1));
    for (i = 0; i < p->globals.n; i++) {
        nlong v = 0;
        Global *g = &p->globals.v[i];
        global_type[i] = g->type;
        /* un número fijo va en los datos; lo demás, al empezar Main (gen_global_inits) */
        if (!IS_STRLIKE(g->type) && !IS_OBJ(g->type)) fold(g->init, &v);
        data_word(v);                                  /* (en global_off(i)) */
    }

    /* las ventanas: su variable, tras las globales */
    win_off = xmalloc(sizeof(nlong) * (p->windows.n + 1));
    win_desc_label = xmalloc(sizeof(int) * (p->windows.n + 1));
    for (i = 0; i < p->windows.n; i++) {
        win_off[i] = data_word(0);
        win_desc_label[i] = new_label();
    }
    find_uses(&p->main);
    for (i = 0; i < p->funcs.n; i++) find_uses(&p->funcs.v[i].body);

    /* lo que devuelve cada función */
    fret_state = xmalloc(sizeof(int) * (p->funcs.n + 1));
    memset(fret_state, 0, sizeof(int) * (p->funcs.n + 1));
    infer_params(p);
    for (i = 0; i < p->funcs.n; i++) func_ret(i);
    /* los campos a los que algo asigna (préstamos), con los tipos de las variables ya sabidos */
    collect_set = 1;
    tenv_on = 1;
    tenv_base = tenv.n;
    lent_begin();
    {
        int r = TY_VOID;
        collect_fn = -1;
        walk_types(&p->main, &r);
    }
    tenv.n = tenv_base;
    for (i = 0; i < p->funcs.n; i++) {
        Func *f = &p->funcs.v[i];
        int j, r = TY_VOID;
        if (f->native) continue;
        collect_fn = i;
        lent_info[i].ch0 = fx_ch.n;
        cur_file_g = f->file;
        for (j = 0; j < f->params.n; j++) {
            TBind b;
            b.name = f->params.v[j].name;
            b.type = f->params.v[j].type;
            VEC_PUSH(tenv, b);
        }
        walk_types(&f->body, &r);
        lent_info[i].ch1 = fx_ch.n;
        tenv.n = tenv_base;
    }
    for (i = 0; i < p->globals.n; i++) fx_scan(p->globals.v[i].init);
    cur_file_g = 0;
    tenv_on = 0;
    collect_set = 0;
    lent_end();
    if (profile) prof_label = new_label();

    /* arranque: _dash_start (rt_math.s) guarda registros, abre lo necesario, ejecuta Main y sale */
    main_label = new_label();
    /* (a0 y d0 traen la línea de órdenes: no se tocan) */
    files_label = new_label();
    /* @catalog (su nombre, versión e idioma propio) y @workbench_output, en las variables del runtime (antes
       de los globales, que pueden llamar a tr) */
    if (p->catalog) {
        set_rt_var("__dash_catalog_name", p->catalog, 0);
        set_rt_var("__dash_catalog_version", NULL, p->catalog_version);
        if (p->catalog_lang) set_rt_var("__dash_catalog_builtin", p->catalog_lang, 0);
    }
    if (p->wb_output) set_rt_var("__dash_stdiowin", p->wb_output, 0);
    if (p->version) set_rt_var("__dash_version", p->version, 0);   /* program_version() */
#ifndef DASH_ELF
    /* un handler de DOS: _dash_init toma el mensaje de arranque por el paquete del DOS (HANDLER_RUNTIME) */
    if (p->handler || handler_mode) set_rt_var("__dash_hd_on", NULL, 1);
#endif
    if (autoclose) set_rt_var("__dash_ac_secs", NULL, autoclose);
#ifndef DASH_ELF
    if (auto_brk) {
        brk_label = new_label();
        set_rt_label("_dl_brk_sites", brk_label);    /* los NOP de Ctrl-C de los bucles (brk_check) */
    }
#endif
    {
        /* los literales de los campos como textos de Dash (dash_lit): su cabecera, antes que nada */
        lit_init_label = new_label();
        call_label(lit_init_label, 0);
    }
    {
        /* la pila que pide (16 KB, como ./dash; 32 KB con MUI, 64 KB con AmiSSL; más con @stack): _dash_start
           cambia a una así si la del shell es menor */
        nlong stack = uses_tls ? 65536 : uses_mui ? 32768 : 16384;
        if (p->stack_min > stack) stack = p->stack_min;
        start_arg_long((uint32_t)stack);               /* la pila */
    }
    {
        int k;
        for (k = 0; k < 2; k++) start_arg_label(k ? main_label : files_label);   /* los ficheros (para los errores), main */
    }
    jmp_sym("__dash_start");

    /* los métodos de las interfaces van en las tablas de métodos: se generan aunque nadie los llame directo */
    for (i = 0; i < p->structs.n; i++) {
        int j, fi;
        Struct *st = &p->structs.v[i];
        for (j = 0; j < p->funcs.n; j++) {
            size_t len = strlen(st->name);
            if (st->ifaces.n && !strncmp(p->funcs.v[j].name, st->name, len) && p->funcs.v[j].name[len] == '.' &&
                !needed[j]) {
                fi = j;
                needed[fi] = 1;
            }
        }
    }
    /* las @export van siempre: las llama el C de @link */
    for (i = 0; i < p->funcs.n; i++)
        if (p->funcs.v[i].exported && !needed[i]) needed[i] = 1;
    /* Main y las funciones a las que se llama de verdad (no copiadas) */
    gen_one(-1, main_label, NULL, &p->main);
    do {
        again = 0;
        for (i = 0; i < p->funcs.n; i++)
            if (needed[i] == 1) {
                needed[i] = 2;
                gen_one(i, func_label[i], &p->funcs.v[i], &p->funcs.v[i].body);
                again = 1;
            }
    } while (again);
    /* las demás no van en el ejecutable, pero se generan y se tiran para dar sus errores */
    for (i = 0; i < p->funcs.n; i++)
        if (!needed[i] && !p->funcs.v[i].native) {
            Mark m = mark();
            int *saved = xmalloc(sizeof(int) * (p->funcs.n + 1));
            memcpy(saved, needed, sizeof(int) * p->funcs.n);
            gen_discarding = 1;
            gen_one(i, func_label[i], &p->funcs.v[i], &p->funcs.v[i].body);
            gen_discarding = 0;
            undo(&m);
            label_put(func_label[i], -1);
            memcpy(needed, saved, sizeof(int) * p->funcs.n);
            xfree(saved);
        }
    gen_struct_types();
    gen_window_descs();
    {
        def_label(lit_init_label);
        lit_init_begin();
        lit_init_all();
        lit_init_end();
    }
    if (p->version) {
        /* @version: "$VER: versión (d.m.aaaa)", como ./dash (lo lee la orden Version) */
        char ver[512];
        time_t now = time(NULL);
        struct tm *tm = localtime(&now);
        /* (el '$' aparte: con "$VER:" escrito aquí, la orden Version de dash diría "%s (%d.%d.%d)") */
        snprintf(ver, sizeof ver, "%cVER: %s (%d.%d.%d)", '$', p->version, tm->tm_mday, tm->tm_mon + 1,
                 tm->tm_year + 1900);
        add_string(ver, (int)strlen(ver));
    }
    /* los nombres de los ficheros (_dash_srcfiles de ./dash), terminados en 0 */
    code_align();
    def_label(files_label);
    for (i = 0; i < src_files.n && i < 63; i++) {
        const char *f = visible_name(src_files.v[i]);
        code_data_ptr(add_string(f, (int)strlen(f)));
    }
    code_long(0);
#ifndef DASH_ELF
    if (brk_label >= 0) {
        /* los NOP de Ctrl-C (brk_check), terminados en 0: el runtime los cambia por TRAP #14 al llegar Ctrl-C */
        code_align();
        def_label(brk_label);
        for (i = 0; i < brk_sites.n; i++) code_ptr(brk_sites.v[i]);
        code_long(0);
    }
#endif
    if (profile) {
        /* --perfil: el nombre de cada función (0 es Main) */
        code_align();
        def_label(prof_label);
        code_data_ptr(add_string("Main", 4));
        for (i = 0; i < p->funcs.n; i++) code_data_ptr(add_string(p->funcs.v[i].name, (int)strlen(p->funcs.v[i].name)));
    }
#ifndef DASH_ELF
    node_free_all();                                   /* (el árbol ya no hace falta: su sitio, para juntar el código) */
    buf_flatten(&obj->code);
    buf_flatten(&obj->data);
    rel_flatten();
#endif
#ifdef DASH_PPC
    if (debug) debug_hook();
#endif
    resolve_fixups();
#ifndef DASH_ELF
    asm_resolve();
#endif
    {
        /* el NodeExt de los nodos que no tienen el suyo, compartido: nadie puede haber escrito en él */
        static const NodeExt zero;
        if (memcmp(&node_no_ext, &zero, sizeof zero)) fatal("interno: se cambió node_no_ext");
    }
    if (debug) debug_text(p);
    if (getenv("DASHC_SIMBOLOS")) {
        /* para los perfiles: dónde empieza cada función en el código del programa */
        FILE *fs = fopen(getenv("DASHC_SIMBOLOS"), "w");
        for (i = 0; i < p->funcs.n; i++) {
            Export e;
            nlong at = labels.v[func_label[i]];
            if (at < 0 || p->funcs.v[i].native) continue;
            if (fs) fprintf(fs, "%ld %s\n", (long)at, p->funcs.v[i].name);
            e.name = p->funcs.v[i].name;
            e.off = (uint32_t)at;
            VEC_PUSH(obj->syms, e);
        }
        if (fs) fclose(fs);
    }
    /* las @export, con su nombre de C, para hunk.c */
    for (i = 0; i < p->funcs.n; i++)
        if (p->funcs.v[i].exported) {
            Export e;
            e.name = c_symbol(p->funcs.v[i].name);
            e.off = (uint32_t)labels.v[func_label[i]];
            VEC_PUSH(obj->exports, e);
        }
#if defined(DASH_X64) || defined(DASH_A64)
    /* el escritorio (Dash 3.0, E3): las librerías del sistema de @extern("nombre"), para el enlazador (.deplibs,
       como -lnombre); las de Amiga (.library), las cabeceras (x.h) y "" no. En ARM64, con --escritorio (E12d) */
#ifndef DASH_X64
    if (a64_escritorio)
#endif
    for (i = 0; i < p->funcs.n; i++) {
        const char *lib = p->funcs.v[i].lib;
        size_t ln;
        int j;
        if (p->funcs.v[i].native != 2 || !lib || !*lib) continue;
        ln = strlen(lib);
        if (ln > 8 && !strcmp(lib + ln - 8, ".library")) continue;
        if (ln > 2 && !strcmp(lib + ln - 2, ".h")) continue;   /* (una cabecera, como por C: no es una librería) */
#ifdef DASH_X64
        if (x64_win && !strcmp(lib, "c")) continue;   /* (Windows: la libc es la ucrt, que siempre va) */
#endif
        for (j = 0; j < obj->deplibs.n && strcmp(obj->deplibs.v[j], lib); j++) ;
        if (j == obj->deplibs.n) VEC_PUSH(obj->deplibs, lib);
    }
#endif
#ifndef DASH_ELF
    labels_free();
#endif
}

/* ---- dashc --cabecera: los structs del programa para el C de @link ---- */

/* el tipo de C de un campo, tal como lo guarda dashc: 4 bytes cada uno en el 68000; 8 en x86-64 y ARM64 (field_off),
   un número extendido a 64 bits (lo que no es un puntero, int64_t: el C escribe los 8 bytes, y dashc los lee todos) */
static void c_field_type(FILE *f, int t)
{
    if (IS_STRUCT(t)) fprintf(f, "struct _Dash_%s *", prog->structs.v[t - TY_STRUCT].name);
    else if (IS_ARR(t)) fprintf(f, "DashArray *");
    else if (IS_DICT(t)) fprintf(f, "DashDict *");
    else if (t == TY_STR) fprintf(f, "STRPTR ");
    else if (t == TY_DOUBLE) fprintf(f, "STRPTR /* Double: su caja */ ");
#ifdef DASH_A64
    else if (t == TY_FLOAT) fprintf(f, "uint64_t /* Float: sus bits, en los 32 de abajo */ ");
    else if (t == TY_BOOL) fprintf(f, "int64_t /* Bool: 0 o 1 */ ");
    else fprintf(f, "int64_t ");
#else
    else if (t == TY_FLOAT) fprintf(f, "ULONG /* Float: sus bits */ ");
    else if (t == TY_BOOL) fprintf(f, "LONG /* Bool: 0 o 1 */ ");
    else fprintf(f, "LONG ");
#endif
}

void write_c_header(Program *p, FILE *f)
{
    int i, j;
    prog = p;
#ifdef DASH_A64
    fprintf(f, "/* Los structs de Dash del programa tal como los coloca dashc en x86-64 y ARM64 (dashc --cabecera), y lo\n"
               "   del runtime que puede usar el C de @link. El puntero a un objeto apunta a su primer campo; cada campo,\n"
               "   8 bytes. Un texto que una función de C devuelve a Dash (@extern -> String) lo copia dashc: puede ser\n"
               "   suyo. */\n"
               "#ifndef DASH_TIPOS_H\n#define DASH_TIPOS_H\n#include <exec/types.h>\n#include <stdint.h>\n"
               "/* un número o un puntero de una lista o un diccionario: del tamaño de un puntero */\n"
               "#define DL_P intptr_t\n\n");
#else
    fprintf(f, "/* Los structs de Dash del programa tal como los coloca dashc (dashc --cabecera), y lo del runtime que\n"
               "   puede usar el C de @link. El puntero a un objeto apunta a su primer campo; cada campo, 4 bytes. Un\n"
               "   texto que una función de C devuelve a Dash (@extern -> String) lo copia dashc: puede ser suyo. */\n"
               "#ifndef DASH_TIPOS_H\n#define DASH_TIPOS_H\n#include <exec/types.h>\n"
               "#define DL_P LONG\n\n");
#endif
    fprintf(f, "typedef struct DashArray DashArray;\ntypedef struct DashDict DashDict;\n\n"
               "/* textos: una copia de Dash (se libera con dl_str_free), su largo */\n"
               "STRPTR dl_str_dup(STRPTR s);\nvoid dl_str_free(STRPTR s);\nLONG dl_str_len(STRPTR s);\n"
               "/* objetos (structs, listas, diccionarios): sostenerlos y soltarlos */\n"
               "void dl_retain(void *o);\nvoid dl_release(void *o);\n"
               "/* listas: largo y elemento i (un número, o el puntero de un texto u objeto) */\n"
               "LONG dl_arr_length(DashArray *a);\nDL_P dl_arr_get(DashArray *a, LONG i);\n"
               "/* diccionarios de texto: largo y valor */\n"
               "LONG dl_dict_length(DashDict *d);\nDL_P dl_dict_get(DashDict *d, STRPTR k);\n"
               "/* un temporal de Dash (se libera solo); olvidar el largo guardado de un texto de C que se libera */\n"
               "STRPTR dl_str_temp(STRPTR s);\nvoid dl_str_forget(STRPTR s);\n"
               "/* los builtins, como db_nombre(LONG...) (db_time_ms()...) */\n\n"
               "/* los nombres del C de ./dash (Dash 1.x), para el C que venía de @native o @c */\n"
               "#define _dash_str_dup(s, temp) ((temp) ? dl_str_temp((STRPTR)(s)) : dl_str_dup((STRPTR)(s)))\n"
               "#define _dash_str_len(s) dl_str_len((STRPTR)(s))\n#define _dash_str_forget(s) dl_str_forget((STRPTR)(s))\n"
               "#define _dash_retain(o) dl_retain((void *)(o))\n#define _dash_release(o) dl_release((void *)(o))\n"
               "#define DashArray_length(a) dl_arr_length((DashArray *)(a))\n"
               "#define DashArray_get(a, i) dl_arr_get((DashArray *)(a), (i))\n"
               "#define _dash_time_ms() db_time_ms()\nLONG db_time_ms(void);\n\n");
    fprintf(f, "typedef DashArray DashArrayLong;\n\n/* las constantes enteras del programa */\n");
    for (i = 0; i < p->consts.n; i++) {
        nlong k;
        if (fold(p->consts.v[i].value, &k)) fprintf(f, "#define %s %ldL\n", p->consts.v[i].name, (long)k);
    }
    fprintf(f, "\n");
    for (i = 0; i < p->structs.n; i++)
        if (!p->structs.v[i].iface) fprintf(f, "struct _Dash_%s;\n", p->structs.v[i].name);
    for (i = 0; i < p->structs.n; i++) {
        Struct *st = &p->structs.v[i];
        if (st->iface) continue;
        fprintf(f, "\ntypedef struct _Dash_%s {\n", st->name);
        for (j = 0; j < st->fields.n; j++) {
            Field *fd = &st->fields.v[j];
            fprintf(f, "    ");
            c_field_type(f, resolve_type(fd->type, fd->line, fd->col));
            fprintf(f, "%s;%s\n", fd->name, fd->weak ? "   /* weak */" : "");
        }
        if (!st->fields.n) fprintf(f, "    LONG _vacio;\n");
        fprintf(f, "} _Dash_%s;\n", st->name);
    }
    /* las funciones @export: las que el C llama por su nombre */
    for (i = 0; i < p->funcs.n; i++) {
        Func *fn = &p->funcs.v[i];
        if (!fn->exported) continue;
        fprintf(f, "%s", i ? "" : "\n");
        if (fn->ret == TY_VOID) fprintf(f, "\nvoid ");
        else {
            fprintf(f, "\n");
            c_field_type(f, resolve_type(fn->ret, fn->line, fn->col));
        }
        fprintf(f, "%s(", c_symbol(fn->name) + 1);
        for (j = 0; j < fn->params.n; j++) {
            fprintf(f, "%s", j ? ", " : "");
            c_field_type(f, resolve_type(fn->params.v[j].type, fn->line, fn->col));
            fprintf(f, "%s", fn->params.v[j].name);
        }
        fprintf(f, "%s);", fn->params.n ? "" : "void");
    }
    fprintf(f, "\n\n#endif\n");
}
