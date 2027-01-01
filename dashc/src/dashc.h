/* dashc: prueba de concepto de un compilador de Dash autosuficiente.
   De un .dash saca un ejecutable de Amiga (formato Hunk) sin compilador de C:
   genera código 68000 y lo enlaza con el runtime, ya compilado y metido en dashc. */
#ifndef DASHC_H
#define DASHC_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <setjmp.h>

/* nlong: el long de dashc. En el Amiga, el de siempre (32 bits); en el PC, 64 bits, también en Windows, donde un long
   es de 32 (LLP64) y el generador de x86-64 se quedaba sin la parte alta de direcciones y constantes */
#ifdef __amigaos__
#define nlong long
#else
#define nlong long long
#endif

/* ---- utilidades (util.c) ---- */
/* Un Buf puede tener lo de antes de base fuera (buf_spill): en trozos aparte (segs), sin moverlo más al crecer. p
   está corrido base bytes: p[i] vale para i >= base (lo de antes, tras buf_flatten) */
struct BufSeg;
typedef struct {
    uint8_t *p;
    size_t n, cap;     /* cap: lo que cabe desde base */
    size_t base;
    struct BufSeg *segs, *segs_end;
} Buf;

void buf_byte(Buf *b, int v);
void buf_word(Buf *b, int v);
void buf_long(Buf *b, uint32_t v);
void buf_bytes(Buf *b, const void *p, size_t n);
char *buf_text(Buf *b);   /* lo de b como texto del tamaño justo (y b, vacío) */
/* el código y los datos de un programa grande (gen68k.c): entre función y función, lo ya hecho (menos los últimos
   keep bytes) sale aparte, y el Buf no tiene que crecer copiándolo todo (con dos veces su tamaño a la vez); se junta
   otra vez con buf_flatten antes de volver a tocarlo */
void buf_spill(Buf *b, size_t keep);
void buf_flatten(Buf *b);
/* (en línea: se llaman cientos de miles de veces al leer el runtime y escribir el código) */
static inline void put_word(uint8_t *p, int v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}
static inline void put_long(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}
static inline uint32_t get_long(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
void xfree(void *p);      /* lo de xmalloc y xrealloc (no el free de C) */
size_t xcap(const void *p);   /* lo que cabe en un trozo de xmalloc (0 con NULL) */
void mem_init(void);      /* al empezar main: suelta la memoria al acabar */
char *xstrndup(const char *s, size_t n);
/* índice de nombres de una lista (util.c): nidx_sync(&x, lista.v, sizeof(*lista.v), offsetof(T, name), lista.n) antes de
   buscar (vale con la lista crecida o rehecha); NIDX_FOR recorre, en orden, los elementos del cubo de name (hay que
   comparar el nombre: un cubo puede tener otros) */
typedef struct { int *head, *tail, *next; int nb, n, cap; const void *base; } NameIdx;
unsigned name_hash(const char *s);
void nidx_sync(NameIdx *x, const void *base, size_t stride, size_t off, int n);
#define NIDX_FOR(x, name, i) NIDX_FOR_H(x, name_hash(name), i)
/* (con el hash ya hecho: el mismo nombre se busca en varias listas) */
#define NIDX_FOR_H(x, h, i) for ((i) = (x)->nb ? (x)->head[(h) & (unsigned)((x)->nb - 1)] : -1; (i) >= 0; (i) = (x)->next[i])
#define NIDX_SYNC(x, list, field) do { \
        if ((x)->base != (const void *)(list).v || (x)->n != (list).n) \
            nidx_sync((x), (list).v, sizeof(*(list).v), offsetof(__typeof__(*(list).v), field), (list).n); \
    } while (0)

/* lista dinámica: struct { T *v; int n, cap; } */
/* (crece al doble; desde 4.096 elementos, la mitad más: con listas de decenas de miles, menos sitio sin usar y menos
   memoria a la vez al crecer, la vieja y la nueva) */
#define VEC_PUSH(vec, x) do { \
        if ((vec).n == (vec).cap) { \
            (vec).cap = (vec).cap ? (vec).cap + ((vec).cap < 4096 ? (vec).cap : (vec).cap / 2) : 8; \
            (vec).v = xrealloc((vec).v, (vec).cap * sizeof(*(vec).v)); \
        } \
        (vec).v[(vec).n++] = (x); \
    } while (0)

extern int parse_module_ok;     /* --cabecera de un módulo: sin Main vale */
extern const char *src_name;   /* el fichero de los errores de ahora (fatal_at) */
/* los ficheros del programa: el principal y los importados (en los errores al ejecutar, por número) */
extern struct SrcFiles { const char **v; int n, cap; } src_files;
extern int lex_file;            /* el número del fichero que se está leyendo (Token.file) */
void fatal(const char *fmt, ...);
void tiempo(const char *fase);   /* --tiempos: lo que lleva cada fase (para medir en el Amiga) */
extern int tiempos;
void fatal_at(int line, int col, const char *fmt, ...);
/* --check: los errores siguen tras el primero. fatal_at los da (cada uno una vez, hasta CHECK_MAX) y salta a
   check_jmp, si lo hay (gen68k.c: la instrucción siguiente); check_quiet salta sin decir nada (un error que viene
   de otro, como una variable cuya asignación falló) */
#define CHECK_MAX 20
extern int check_mode, check_errors;
extern jmp_buf *check_jmp;
void check_quiet(void);
void check_flush(void);

/* ---- léxico (lexer.c) ---- */
enum {
    T_EOF, T_INT, T_STR, T_ID,
    /* palabras clave, en el orden de kw_names */
    K_FUNC, K_END, K_IF, K_ELIF, K_ELSE, K_WHILE, K_FOR, K_IN, K_STEP, K_RETURN,
    K_BREAK, K_CONTINUE, K_VAR, K_CONST, K_MAIN, K_PRINT, K_AND, K_OR, K_NOT,
    K_TRUE, K_FALSE, K_NIL, K_STRUCT,
    /* signos */
    P_LP, P_RP, P_COMMA, P_COLON, P_ASSIGN, P_EQ, P_NE, P_LT, P_LE, P_GT, P_GE,
    P_PLUS, P_MINUS, P_STAR, P_SLASH, P_PERCENT, P_AMP, P_BAR, P_CARET, P_TILDE,
    P_SHL, P_SHR, P_ARROW, P_DOTDOT, P_LB, P_RB, P_DOT, P_LBRACE, P_RBRACE,
    /* un texto con #{...}: trozos de texto y de código alternos */
    T_ISTR,
    T_FLOAT   /* val: los bits del float (IEEE de 32 bits) */
};

/* (32 bytes: un fuente grande tiene decenas de miles, y están todos a la vez mientras se lee su fichero) */
typedef struct {
    int line;
    nlong val;      /* T_INT */
    char *text;    /* T_ID; T_STR ya en Latin-1 y sin escapes */
    int len;
    union {
        double dval;   /* T_FLOAT: el valor entero (un Double lo quiere con todas sus cifras) */
        struct {
            /* T_ISTR: piece[0] texto, piece[1] código, piece[2] texto...; plen: largo de cada texto */
            char **piece;
            int *plen;
        };
    };
    unsigned short col, file, npieces;
    unsigned char kind;
} Token;

Token *lex(const char *src);
void lex_rename_private(Token *t);   /* (con lex_priv y lex_npriv puestos) */
extern const char **lex_priv;  /* los nombres privados del módulo que se lee (rename_private) */
extern int lex_npriv;
const char *tok_name(int kind);

/* ---- árbol (parser.c) ---- */
enum {
    E_INT, E_STR, E_BOOL, E_VAR, E_CALL, E_BIN, E_CMP, E_NEG, E_BNOT, E_NOT, E_AND, E_OR,
    E_NIL,      /* nil */
    E_INDEX,    /* a[b] */
    E_SLICE,    /* a[b:c]; b o c pueden faltar (NULL) */
    E_FIELD,    /* a.name */
    E_MCALL,    /* a.name(args) */
    E_LIST,     /* [args] */
    E_INTERP,   /* "...#{x}...": args son los trozos (E_STR y expresiones) */
    E_DICT,     /* {k: v, ...}: args son clave, valor, clave, valor... */
    E_FLOAT,    /* val: los bits del float */
    E_FUNCREF,  /* name: una función como valor (Func), su dirección */
    E_NN,       /* a, comprobando que no es nil (lo pone gen68k.c en las llamadas a métodos) */
    E_ACAST,    /* Ptr name(a): la dirección a como puntero a una @amiga struct (o a un Byte, UByte...) */
    E_IN,       /* a in b: b una lista, un texto o un diccionario (lo pidió David Martínez) */
    E_INRANGE,  /* a in (args[0]..args[1] step args[2]); sin step, args[2] es 0 */
    S_ASSIGN, S_VAR, S_IF, S_WHILE, S_FOR, S_RETURN, S_BREAK, S_CONTINUE, S_PRINT, S_EXPR,
    S_STORE,    /* a = b con a un a[i] o un p.campo */
    S_FOREACH,  /* for name in a */
    S_WINDOW,   /* Ventana.open (val 1) o .close (val 0): name es la ventana */
    S_EVLOOP,   /* EventLoop: body son los S_ON */
    S_ON,       /* On ...: val el evento (ON_*); a, la tecla o el intervalo; body */
    S_STOP      /* Stop: acaba el EventLoop */
};

/* Tipos: los básicos; un struct es TY_STRUCT + su número; una lista suma TY_ARR por cada nivel
   (Array sin más es TY_ARR + TY_VOID: lo que guarda se deduce, o Int). TY_NAMED + n: un nombre de tipo aún sin resolver
   (type_names[n]), que gen68k.c cambia por su struct. */
enum { TY_VOID, TY_INT, TY_BOOL, TY_STR, TY_CHAR, TY_NIL, TY_FLOAT, TY_DOUBLE, TY_FIXED };
/* un Double es, en dashc, una caja: un texto con sus 8 bytes en hexadecimal (runtime/api.c, dl_d_*); su
   variable, campo o elemento es dueño de ella como de un texto */
#define IS_STRLIKE(t) ((t) == TY_STR || (t) == TY_DOUBLE)
nlong float_bits(double d);   /* lexer.c: los bits del float de 32 bits más cercano */
#define TY_STRUCT 16
#define TY_DICT 0x4000   /* + n: dict_types.v[n] */
#define TY_NAMED 0x8000
#define TY_ARR 0x10000
#define TY_APTR 0x3000   /* + n: puntero a la @amiga struct amiga.v[n]; + APTR_SCALAR + k: a un escalar (Byte...) */
#define APTR_SCALAR 0x800
#define IS_STRUCT(t) ((t) >= TY_STRUCT && (t) < TY_APTR)
#define IS_APTR(t) ((t) >= TY_APTR && (t) < TY_DICT)
#define IS_DICT(t) ((t) >= TY_DICT && (t) < TY_NAMED)
#define IS_ARR(t) ((t) >= TY_ARR)
#define IS_OBJ(t) (IS_STRUCT(t) || IS_DICT(t) || IS_ARR(t))
/* los diccionarios {K: V}: la clave (TY_STR o TY_INT) y el valor de cada uno */
typedef struct { int key, val; } DictType;
extern struct DictTypes { DictType *v; int n, cap; } dict_types;
int dict_type(int key, int val);
extern struct TypeNames { char **v; int n, cap; } type_names;

typedef struct Node Node;
/* lista de nodos: v sale de xmalloc (o NULL) y su sitio es el del trozo pedido (xcap): sin campo cap, que en cada
   nodo eran 4 bytes por lista */
typedef struct { Node **v; int n; } NodeList;
/* añadir x (crece al doble, como VEC_PUSH) */
#define NL_PUSH(l, x) do { \
        if ((size_t)((l).n + 1) * sizeof(Node *) > xcap((l).v)) \
            (l).v = xrealloc((l).v, (size_t)((l).n ? (l).n * 2 : 2) * sizeof(Node *)); \
        (l).v[(l).n++] = (x); \
    } while (0)

/* Lo que llevan pocos nodos (los bloques de if, while, for...; el texto de un literal; c; el tipo de un var o de
   una lista), aparte: así los demás (casi todos: nombres, números, operaciones, llamadas) no cargan con ello */
typedef struct {
    NodeList body;   /* S_IF (rama sí), S_WHILE, S_FOR... */
    NodeList els;    /* S_IF (rama no; un elif es un S_IF dentro) */
    Node *c;         /* S_FOR: el paso; E_SLICE: el final; E_INRANGE: la comprobación */
    int type;        /* S_VAR: tipo declarado; E_LIST: lo que guarda, si lo dice su destino ([Double]) */
    union {
        struct {
            char *str;   /* E_STR */
            int len;
        };
        double dval;     /* E_FLOAT */
    };
} NodeExt;
extern NodeExt node_no_ext;      /* (parser.c) el de los nodos sin nada de eso: todo a 0, y nadie lo cambia */
NodeExt *node_ext(Node *n);      /* (parser.c) el suyo, para escribir en él */

/* Un nodo del árbol. Con un programa grande hay decenas de miles (Forja: 75.000): sus campos, de lo más pequeño que
   cabe; salen de corrido de bloques (node_alloc), sin cabecera. */
struct Node {
    int line;
    nlong val;        /* E_INT, E_BOOL */
    char *name;      /* E_VAR, E_CALL, S_ASSIGN, S_VAR, S_FOR */
    Node *a, *b;     /* operandos; S_IF: a = condición; S_FOR: desde, hasta (x->c el paso) */
    NodeList args;   /* E_CALL */
    NodeExt *x;      /* lo de NodeExt (n->x->body...). Nunca NULL: sin nada de eso, &node_no_ext (node_alloc) */
    unsigned short col, file;
    unsigned char kind;
    unsigned char op;    /* E_BIN, E_CMP: el token del operador */
};
Node *node_alloc(void);   /* util.c: un nodo a 0 */
void *node_arena(size_t size);   /* util.c: de donde salen los nodos (a 0): un NodeExt */
void node_free_all(void);        /* util.c: suelta todos los nodos (tras generar: el árbol ya no hace falta) */

typedef struct {
    char *name;
    int type;
    int untyped;     /* sin ": Tipo": el de lo que se le pasa en la primera llamada (Int si es un número) */
    int sext;        /* ": Int" o ": Bool" escrito (no Pointer): en 64 bits, un callback de C lo extiende (E3) */
} Param;

typedef struct {
    char *name;
    int line, col, file;
    struct { Param *v; int n, cap; } params;
    int ret;         /* tipo que devuelve (sin "-> Tipo", lo deduce gen68k.c) */
    int declared;    /* con "-> Tipo" */
    int has_value;   /* tiene algún "return valor" */
    int native;      /* 1, @native: su C va en la librería de dashc (solo los de lib/amiga); 2, @extern: de @link */
    int boolret;     /* una lambda "fn(a, b) -> a < b": da un Bool (sort: si a va antes que b) */
    int exported;    /* @export: va siempre, con su nombre de C (_nombre), para el C de @link */
    int ret_ptr;     /* @extern ... -> Pointer: lo devuelto es una dirección (64 bits en el escritorio, sin cortar) */
    int as_value;    /* va como valor (Func) en algún sitio: la puede llamar C (E3) */
    int byval;       /* @extern("lib", byval): sus structs van y vuelven por valor, como los de C (E3) */
    int leaf;        /* @extern("lib", leaf): su C nunca llama a una función de Dash (efectos.c) */
    const char *lib; /* @extern("lib"): la librería (en el escritorio, la del sistema: libSDL3...) */
    NodeList body;
} Func;

typedef struct {
    char *name;
    int line, col, type, file;   /* file: las del programa (0) no se ven desde sus módulos */
    Node *init;
} Global;

typedef struct {
    char *name;
    int line, col;
    Node *value;
} Const;

typedef struct {
    char *name;
    int line, col, type;
    Node *init;      /* valor por defecto, o NULL */
    int weak;        /* weak padre: Nodo: apunta sin sostener (sin referencia) */
} Field;

/* Un método de una interfaz: su posición en la tabla de métodos de los structs (slot, única en el programa) */
typedef struct {
    char *name;
    int ret, nparams, slot;
} IfaceMethod;

/* Los métodos van en funcs como "Struct.metodo", con self de primer parámetro. Una interfaz es un Struct sin
   campos con iface y sus métodos; un struct dice las que cumple en ifaces. */
typedef struct {
    char *name;
    int line, col, file;                              /* (file: src_files, para sus errores) */
    struct { Field *v; int n, cap; } fields;
    int iface;
    struct { IfaceMethod *v; int n, cap; } methods;   /* (de una interfaz) */
    struct { char **v; int n, cap; } ifaces;          /* (de un struct: los nombres de sus interfaces) */
} Struct;

typedef struct {
    char *name;
    struct { char **v; int n, cap; } names;
    struct { nlong *v; int n, cap; } vals;
} Enum;

enum { ON_CLOSE, ON_KEY, ON_CLICK, ON_TIMER, ON_GADGET, ON_MENU, ON_RIGHTCLICK, ON_INACTIVE, ON_MESSAGE };

/* Window Nombre ... end: sus propiedades (title, width...), cada una con su valor */
typedef struct {
    char *name;
    int line, col;
    NodeList props;   /* E_* con name = la propiedad */
} WindowDef;

/* @amiga struct (docs/AARCH64_LOOP.md, A6): una vista sobre memoria con la disposición del 68000. Cada campo: su
   tipo tal cual (ftype: "UByte", "Ptr Node", "Node", "UByte[16]"); gen68k.c pone el resto (amiga_layout) */
enum { AF_SCALAR, AF_PTR, AF_BPTR, AF_STRUCT, AF_TABLE };
typedef struct {
    char *name, *ftype;
    int line, col;
    int kind, off, size;
    int scalar;          /* AF_SCALAR y AF_TABLE: 1 Byte, 2 UByte, 3 Word, 4 UWord, 5 Long, 6 ULong */
    int target;          /* AF_PTR: el tipo apuntado (TY_APTR + ...); AF_STRUCT: la struct anidada */
} AField;
typedef struct {
    char *name;
    int line, col, size, done;
    struct { AField *v; int n, cap; } fields;
} AStruct;

typedef struct {
    struct { AStruct *v; int n, cap; } amiga;
    struct { WindowDef *v; int n, cap; } windows;
    struct { Enum *v; int n, cap; } enums;
    struct { Struct *v; int n, cap; } structs;
    struct { Func *v; int n, cap; } funcs;
    struct { Global *v; int n, cap; } globals;
    struct { Const *v; int n, cap; } consts;
    NodeList main;
    int has_main;
    char *version;   /* @version: lo que va tras "$VER: " */
    char *catalog, *catalog_lang;   /* @catalog "X.catalog" versión "idioma propio" */
    nlong catalog_version;
    char *wb_output;  /* @workbench_output "NIL:": desde el Workbench, en vez de la consola */
    int wb_output_main;
    nlong stack_min;  /* @stack N: al menos esa pila */
    int handler;     /* @handler o --handler: un handler de DOS (docs/HANDLER_LOOP.md) */
    int nslots;      /* los métodos de interfaz del programa (tamaño de la tabla de métodos de un struct) */
} Program;

Program *parse(Token *toks);
char *dashui_generate(const char *json, const char *filename);   /* dashui.c: un .dashui como Dash */
char *read_text(const char *path);   /* main.c: el fichero entero, o NULL */
/* Los errores y avisos de dashc: en el PC por stderr; en el Amiga por stdout, porque antes de 3.2 una orden lanzada
   con System (la de un IDE, run_start de Dash) no tiene canal de errores y libnix mandaría stderr a "*", la consola
   del que la lanzó (o a ningún sitio): así se recogen con la salida */
int valid_utf8(const unsigned char *s);   /* lexer.c: si no, el fuente está en Latin-1 */
void err_printf(const char *fmt, ...);   /* util.c: por DASHC_ERR, en Latin-1 en el Amiga */
#ifdef __amigaos__
#define DASHC_ERR stdout
#else
#define DASHC_ERR stderr
#endif
const char *visible_name(const char *f);   /* parser.c: el de un fichero, para los avisos del programa */
extern char dash_home[1024];        /* main.c: la carpeta de Dash (con lib/), "" sin ella */
int runtime_has(const char *sym);    /* hunk.c: ¿define el runtime este símbolo? */
extern const uint8_t *rt_blob;       /* main.c: el runtime que se va a enlazar */
extern size_t rt_blob_len;

/* ---- código 68000 (gen68k.c) ---- */
enum { HK_CODE = 0, HK_DATA = 1, HK_CHIP = 2, HK_BSS = 3, HK_CHIPBSS = 4 };   /* (los de asm: section) */

/* El destino: el 68000 (sin nada: ejecutable Hunk, con su runtime dentro); DASH_A64, los de 64 bits (DASH_X64: Intel);
   DASH_PPC, el PowerPC de 32 bits (AmigaOS 4 y MorphOS). DASH_ELF: los que escriben un objeto para un enlazador */
#if defined(DASH_A64) || defined(DASH_PPC)
#define DASH_ELF 1
#endif

typedef struct {
#ifndef DASH_ELF
    /* (8 bytes: un programa grande lleva decenas de miles) */
    uint32_t off : 28; /* dónde está el long que hay que reubicar */
    int hunk : 4;      /* HK_CODE, HK_DATA, HK_CHIP..., o -1 si va a un símbolo del runtime */
    const char *sym;
#else
    uint32_t off;
    int hunk;
    const char *sym;
#endif
#ifdef DASH_ELF
    int type;          /* AArch64: el tipo de reubicación de ELF (R_AARCH64_*); el 68000 no lo usa */
    nlong addend;       /* AArch64: el sumando (en el 68000 va en los bytes del código) */
    int in_data;       /* AArch64: el sitio está en los datos (si no, en el código) */
#endif
} Reloc;

typedef struct {
    const char *name;  /* "_nombre", como lo pide el C */
    uint32_t off;      /* en el código del programa */
} Export;

/* una reubicación en los datos de un bloque asm (section): el long de from (HK_DATA o HK_CHIP) en off apunta a
   hunk (o al símbolo sym) */
typedef struct { int from, hunk; uint32_t off; const char *sym; } SecReloc;

typedef struct {
    Buf code, data;
    struct { Reloc *v; int n, cap; } relocs;
    Buf chip;                                    /* los datos de chip de los bloques asm (data_c) */
    uint32_t bss, chipbss;                       /* y el tamaño de su bss y su bss de chip */
    struct { SecReloc *v; int n, cap; } srelocs;
    struct { Export *v; int n, cap; } exports;   /* las funciones @export */
    struct { Export *v; int n, cap; } syms;      /* con DASHC_SIMBOLOS: todas, para los perfiles (elf.c) */
    struct { const char **v; int n, cap; } deplibs;   /* las librerías del sistema de @extern (el escritorio: .deplibs) */
} Obj;

void gen_program(Program *prog, Obj *obj);
void write_c_header(Program *prog, FILE *f);   /* dashc --cabecera */
extern int memcheck;
extern int elf_be;      /* AArch64: datos y ELF en big-endian (--be: bibliotecas de la caja Amiga); si no, little */
extern int debug;      /* --debug: un NOP por línea y el HUNK_DEBUG (debug_info) */
extern Buf debug_info;
extern int handler_mode;   /* --handler */
extern int profile;    /* --perfil */
extern int cpu020;     /* --fpu o --cpu 68020 y más */   /* --memcheck: como ./dash --memcheck */
extern int fpu881;     /* --fpu: la FPU en los bloques asm */

/* builtins (build/builtins_tab.c): ret 0 nada, 1 Int, 2 Bool, 3 String, 4 [String]; keeps: guarda lo
   que recibe (un texto o un objeto pasa escapado) */
/* ret: 0 nada, 1 Int, 2 Bool, 3 String, 4 [String], 5 Double; dparams: los parámetros Double (bits) */
typedef struct { const char *name; unsigned char nparams, ret, keeps, dparams, dashos; unsigned smask, fmask; unsigned char task; } BuiltinInfo;  /* dashos: 1 solo de DashOS (A7), 2 aún no en DashOS (ni en el escritorio), 3 aún no en DashOS pero sí en el escritorio (Dash 3.0); smask: los parámetros String (un carácter va con str_char); fmask: los float de C (gl_*: van como Float); task: se puede en una tarea de valores (T4, compiler/amiga_builtins.py TASK_SAFE) */
extern const BuiltinInfo builtin_info[];
extern const int builtin_count;
typedef struct { const char *name; int code; } KeyName;
extern const KeyName key_names[];

/* ---- ensamblador en línea (asm68k.c, docs/ASM_DISEÑO.md) ---- */
typedef struct { uint32_t *v; int n, cap; } U32Vec;
typedef struct {
    char *body;            /* las líneas del cuerpo */
    int line, file;        /* la línea de la primera y el fichero (src_files) */
    int nin, nout;
    signed char in_reg[16], out_reg[16];   /* 0-7 d0-d7, 8-15 a0-a7 */
    unsigned uses;         /* bit r: el registro r */
    unsigned fuses;        /* bit r: fpr (uses fp2-fp7) */
    int sections;          /* tiene section/data_c...: su función no se copia en línea (datos de un solo sitio) */
} AsmBlock;
extern struct AsmBlocks { AsmBlock *v; int n, cap; } asm_blocks;
/* el fuente con cada asm ... end cambiado por __dash_asm(n, entradas) var = __dash_asm_out(n, j)...; NULL si no hay */
char *asm_extract(const char *src);
/* una constante de Dash por su nombre (del fichero file), para las expresiones del bloque */
typedef int (*AsmConstFn)(const char *name, int file, nlong *val);
/* un nombre de fuera del bloque al que se llega con una dirección de 32 bits (una función de Dash, una base de
   librería): su número (> 0), o 0 */
typedef int (*AsmSymFn)(const char *name, int file);
/* las secciones de un bloque: el código, los datos (fast o cualquiera), los de chip, bss y bss de chip; S_EXT: un
   nombre de fuera (AsmSymFn) */
enum { S_CODE, S_DATA, S_CHIP, S_BSS, S_CHIPBSS, S_NSEC, S_EXT = S_NSEC };
typedef struct {
    unsigned char from, to;   /* la sección del long que se reubica y la de su destino (o S_EXT) */
    int ext;                  /* S_EXT: el número de AsmSymFn */
    uint32_t at, off;         /* dónde está (en su sección, desde el bloque) y adónde apunta (en la suya) */
} AsmReloc;
typedef struct {
    Buf sec[S_NSEC];          /* los bytes de cada sección (bss: ceros, solo cuenta su tamaño) */
    uint32_t base[S_NSEC];    /* entra: dónde empieza cada una en su hunk (para cnop; el código, en 0) */
    int calign;               /* sale: el mayor cnop del código (el bloque tiene que empezar alineado así) */
    struct { AsmReloc *v; int n, cap; } relocs;
} AsmOut;
void asm_assemble(AsmBlock *bk, AsmOut *o, int cpu020, int fpu, AsmConstFn cfn, AsmSymFn sfn);

/* ---- enlazado y ejecutable (hunk.c) ---- */
void link_exe(Obj *obj, const uint8_t *rt, size_t rtlen, const char *out);
void elf_obj(Obj *obj, Buf *res);                /* el objeto ELF, en memoria */
void write_elf_obj(Obj *obj, const char *out);
/* dashc-ppc: el programa (su objeto ELF) con el runtime, a un ejecutable de AmigaOS 4 (enlaza_ppc.c) */
void link_ppc(const uint8_t *prog, size_t proglen, const char *out);
void ppc_runtime(const uint8_t *rt, size_t len);
int ppc_has(const char *sym);
extern int x64_dashos;  /* dashc-x64 --dashos (Dash 3.0, E12b): para DashOS en x86-64, con sus builtins */
extern int a64_escritorio;   /* dashc-a64 --escritorio (Dash 3.0, E12d): Linux ARM64 con su libc (main.c) */
extern int x64_win;     /* dashc-x64 --windows (Dash 3.0, E6): la convención de Microsoft y el objeto COFF (coff.c) */
void write_coff_obj(Obj *obj, const char *out);   /* dashc para DashOS (-DDASH_A64): el objeto ELF (elf.c) */
void link_add(const char *path);
int links_any(void);                  /* hunk.c: ¿pide el programa algo con @link? */
void links_write(const char *path);   /* hunk.c: las rutas de @link, a un fichero (el escritorio) */
void prepare_runtime(const uint8_t *rt, size_t len, const char *out);   /* dashc --preparar: hunk.c */     /* @link: un objeto o una biblioteca más que enlazar */

#endif
