/* Lo que cambia para el C del runtime de Dash en AmigaOS 4 y MorphOS (docs/PPC_LOOP.md). adaptar.py lo pone delante del
   todo; el resto de los cambios, por nombre de función, en ppc_rt.c. */
#ifndef DASH_PPC_H
#define DASH_PPC_H
#define _DASH_PPC 1

#include <exec/types.h>
#include <exec/exec.h>
#include <proto/exec.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <setjmp.h>
#ifdef __amigaos4__
#include <dos/obsolete.h>
/* los nombres de siempre de lo que OS4 llama de otra forma */
#define dol_Task dol_Port
#define dn_Task dn_Port
#define pr_HomeDir pr_ProgramDir
#define pr_TaskNum pr_CliNum
#define cli_CommandDir cli_PathList

/* GadTools de OS4 no crea un campo de texto más bajo que su letra más un punto (18 de serie), y los programas suelen
   pedirlos de 14: crece lo justo */
#include <proto/gadtools.h>
#include <proto/layers.h>
#undef CreateGadget
#undef CreateGadgetA
#define DASH_GADGET(call, ng) ({ struct Gadget *_dg; struct NewGadget *_dn = (struct NewGadget *)(ng); int _di = 0; \
    while (!(_dg = (call)) && _di++ < 32) _dn->ng_Height++; \
    _dg; })
#define CreateGadget(k, p, ng, ...) ({ struct Gadget *_dp = (p); \
    DASH_GADGET(IGadTools->CreateGadget((k), _dp, (ng), __VA_ARGS__), ng); })
#define CreateGadgetA(k, p, ng, t) ({ struct Gadget *_dp = (p); \
    DASH_GADGET(IGadTools->CreateGadgetA((k), _dp, (ng), (t)), ng); })

/* Un bitmap "como la pantalla" cuyas filas no caben en 4096 bytes (más de 2048 puntos con 16 bits) puede salir con ellas
   a la mitad, según la tarjeta: cada una pisa la anterior, y leerlo se sale de su memoria (ppc_rt.c) */
#include <proto/graphics.h>
static struct BitMap *_dash_ppc_alloc_bitmap(ULONG w, ULONG h, ULONG depth, ULONG flags, struct BitMap *friend);
#define AllocBitMap(w, h, d, f, fr) _dash_ppc_alloc_bitmap((w), (h), (d), (f), (fr))
#endif

#ifdef __MORPHOS__
/* MorphOS llama a los ganchos, a los despachadores de clase y a las interrupciones como en el 68000: con sus registros.
   Una puerta (struct EmulLibEntry) los lee del EmulHandle y llama a la función de C, con los parámetros en el orden de los
   nuestros: el gancho (o la clase), el objeto y el mensaje. DASH_GATE da la dirección que se le pasa al sistema */
#include <emul/emulinterface.h>
#include <emul/emulregs.h>
#include <intuition/intuitionbase.h>
#include <intuition/classusr.h>
#include <exec/system.h>
#include <cybergraphx/cybergraphics.h>
#include <proto/graphics.h>
#include <proto/layers.h>
#include <proto/cybergraphics.h>
#include <proto/screennotify.h>
/* (libraries/mui.h los usa también con MUI_NOSHORTCUTS, y ahí no los define) */
typedef Boopsiobject MUIApplication, MUIArea, MUIDataspace, MUIMenustrip, MUIMenuitem, MUIWindow, MUIPendisplay,
    MUIScrollgroup, MUIVirtgroup, MUIScrollbar, MUIString;
#define DASH_GATE_(trap, fn, call) ({ static struct EmulLibEntry _dg; auto ULONG _dgf(void); \
    ULONG _dgf(void) { return (ULONG)call; } \
    _dg.Trap = (trap); _dg.Extension = 0; _dg.Func = (void (*)(void))_dgf; (APTR)&_dg; })
#define DASH_GATE(fn) DASH_GATE_(TRAP_LIB, fn, ((ULONG (*)(APTR, APTR, APTR))(fn))((APTR)REG_A0, (APTR)REG_A2, (APTR)REG_A1))
/* la de un gancho que se declara ya con su función: DASH_GATE_STATIC(n, fn) delante, y DASH_GATE_OF(n) en su h_Entry */
#define DASH_GATE_STATIC(n, fn) static ULONG n##_gf(void) { \
    return ((ULONG (*)(APTR, APTR, APTR))(fn))((APTR)REG_A0, (APTR)REG_A2, (APTR)REG_A1); } \
    static struct EmulLibEntry n##_ge = { TRAP_LIB, 0, (void (*)(void))n##_gf };
#define DASH_GATE_OF(n) (HOOKFUNC)&n##_ge
/* el manejador de input.device: los sucesos en a0 y sus datos en a1 */
#define DASH_GATE_INPUT(fn) DASH_GATE_(TRAP_LIB, fn, ((APTR (*)(APTR, APTR))(fn))((APTR)REG_A0, (APTR)REG_A1))
/* un servidor de interrupciones: sus datos en a1, y Z según lo que devuelve (0, que siga el siguiente) */
#define DASH_GATE_INT(fn) DASH_GATE_(TRAP_LIBSR, fn, ((LONG (*)(APTR))(fn))((APTR)REG_A1))
/* (_dash_ppc_read_pixel: en mos_rt.c) */
#include <proto/intuition.h>
static struct Library *dash_mos_cgx;              /* (se cierra al salir: dash_mos_fin, en ppc_rt.c) */
extern struct Screen *_dash_screen;               /* (la del programa: su sitio está más adelante, en el runtime) */
static LONG _dash_ppc_read_pixel(struct RastPort *rp, LONG x, LONG y);
static inline LONG _dash_ppc_read_pen(struct RastPort *rp, LONG x, LONG y) { return ReadPixel(rp, x, y); }  /* (con paleta) */
#undef ReadPixel
#define ReadPixel(rp, x, y) _dash_ppc_read_pixel(rp, x, y)
/* un proceso nuestro es código de PowerPC, y la pila que se pide es la suya (la del 68000, aparte) */
#define DASH_NP_PPC NP_CodeType, CODETYPE_PPC
#endif

/* Las librerías: en OS4 se llama a través de su interfaz. OpenLibrary y CloseLibrary del runtime pasan por aquí, que
   pide la interfaz al abrir (IGraphics, IMUIMaster...) y la suelta con el último cierre (ppc_rt.c) */
struct Library *dash_open_library(CONST_STRPTR name, ULONG version);
void dash_close_library(struct Library *base);
BOOL dash_legible(APTR p);              /* ¿se puede leer esa dirección? (OS4 protege las páginas que no son de nadie) */
struct SocketIFace *dash_isocket(struct Library *base);
struct Device *dash_device_base(struct Device *dev, const char *which);
#undef OpenLibrary
#undef CloseLibrary
#define OpenLibrary(n, v) dash_open_library((CONST_STRPTR)(n), (v))
#define CloseLibrary(b) dash_close_library((struct Library *)(b))

/* La pantalla de los juegos (scroll_screen_open, y screen_open_custom con screen_double_buffer) y la entrada, que en el
   Amiga clásico van a los chips: ppc_rt.c */
#include <graphics/rastport.h>
#include <graphics/gfx.h>
struct Screen;
static void (*_dash_screen_closing)(struct Screen *) = NULL;
static void (*_dash_screen_sprites_off)(void) = NULL;
static struct RastPort _dash_ppc_rp;                    /* donde se dibuja sin doble buffer */
static LONG _dash_ppc_zoom, _dash_ppc_x0, _dash_ppc_y0; /* cuánto se amplía cada punto, y dónde empieza la imagen */
static ULONG *_dash_ppc_last;                           /* lo último que se enseñó: solo se escriben las líneas que cambian */
static struct { WORD shape, x, y; } _dash_ppc_put[128]; /* sprite_put: los de esta imagen */
static LONG _dash_ppc_nput;
static struct TextFont *_dash_ppc_font;
static LONG _dash_scr_depth;                             /* los planos que pidió scroll_screen_open */
static volatile LONG _dash_ppc_moved[2];                /* mouse_dx, mouse_dy */
#include <libraries/lowlevel.h>
#include <proto/lowlevel.h>
static struct BitMap *_dash_ppc_bm(LONG w, LONG h);
static BOOL _dash_ppc_lock(struct BitMap *bm, APTR *lock, UBYTE **base, ULONG *bpr, ULONG *fmt);
static void _dash_ppc_unlock(struct BitMap *bm, APTR lock);
static BOOL _dash_ppc_game_open(LONG w, LONG h, LONG tw, LONG th, LONG zmin);
static void _dash_ppc_frame(void);
static void _dash_ppc_present(struct BitMap *bm);
static LONG _dash_ppc_wait_vblank(void);

static inline LONG _dash_ppc_mem(BOOL chip, ULONG flags) {
    ULONG m = AvailMem(MEMF_ANY | flags), c = m < 0x200000 ? m : 0x200000;
    if (m > 0x7FFFFFFF) m = 0x7FFFFFFF;               /* (Int: 2 GB como mucho) */
    return (LONG)(chip ? c : m - c);
}

/* El sonido: los cuatro canales de Paula, por programa. Los mezcla un proceso y los da a ahi.device (ppc_rt.c) */
#include <devices/ahi.h>
#define DASH_PA_HZ 44100
static struct {
    BYTE *p;                    /* lo que suena, sus bytes y por dónde va (con 16 bits de fracción aparte) */
    ULONG len, pos, frac;
    BYTE *rp;                   /* lo que sigue al acabar (el bucle de un módulo); NULL: lo mismo otra vez */
    ULONG rlen;
    LONG cycles;                /* las veces que quedan; 0, para siempre */
    LONG per, vol;
    volatile BOOL on;
} _dash_pa[4];
static volatile LONG _dash_pa_state;                    /* 0 no hay proceso, 1 arranca, 2 en marcha */
static volatile BOOL _dash_pa_quit, _dash_pa_mod;       /* que acabe; el módulo suena */
static LONG _dash_mod_vblank(void);
#endif
