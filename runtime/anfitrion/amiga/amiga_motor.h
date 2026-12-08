/* Dash en un escritorio (Dash 3.0, fase E8): lo de dentro de los gadgets y menús de GadTools imitados
   (amiga_gadtools.c). No lo ve el programa.

   Tres piezas:
   - amiga_gadtools.c, la API de gadtools.library y de intuition (CreateGadgetA, GT_SetGadgetAttrsA, CreateMenusA,
     SetMenuStrip...): guarda el estado de cada gadget y menú (GtGadget, GtItem) y manda los IntuiMessage;
   - un motor, que los enseña y los maneja (DashGtMotor). Hoy hay uno, "amiga" (amiga_motor_amiga.c): los dibuja como
     GadTools de Workbench 3.1 en el búfer de la ventana y lleva el ratón y el teclado; va igual en todos los
     sistemas y se prueba sin pantalla. Los nativos (controles hijos del HWND de la ventana de SDL y un HMENU en
     Windows; GTK 4 en Linux) irán al lado, con la misma tabla: el programa no cambia;
   - amiga_gui.c (intuition y graphics), que le pasa al motor el ratón y las teclas de la ventana antes de hacer
     de ellos un mensaje, y compone encima de la ventana lo que el motor pinta aparte (el menú abierto). */
#ifndef DASH_AMIGA_MOTOR_H
#define DASH_AMIGA_MOTOR_H

#include "amiga_gui.h"

/* Un gadget de GadTools: el Gadget que ve el programa (el primero: el puntero vale para los dos) y su estado */
typedef struct GtGadget {
    struct Gadget g;
    ULONG kind;                       /* BUTTON_KIND... (GENERIC_KIND: el de CreateContext) */
    struct Window *win;               /* la ventana donde está (AddGList), o NULL */
    STRPTR label;                     /* ng_GadgetText (del programa, como en GadTools) */
    ULONG place;                      /* ng_Flags: PLACETEXT_*, NG_HIGHLABEL */
    UBYTE underscore;                 /* GT_Underscore: el carácter que subraya la letra siguiente */
    LONG level, min, max;             /* SLIDER_KIND; SCROLLER_KIND: top, total, visible */
    LONG visible;
    char levelfmt[24];                /* GTSL_LevelFormat ("" sin nivel) */
    LONG maxlevellen;
    LONG active;                      /* CYCLE_KIND, MX_KIND */
    STRPTR *labels;                   /* GTCY_Labels, GTMX_Labels (del programa) */
    LONG nlabels;
    LONG spacing;                     /* GTMX_Spacing */
    LONG depth, color, indw, indh;    /* PALETTE_KIND */
    LONG number;                      /* NUMBER_KIND */
    UBYTE *text;                      /* TEXT_KIND (copia propia con GTTX_CopyText) */
    BOOL copytext, border;
    struct List *lvlabels;            /* LISTVIEW_KIND: la lista (NULL o ~0: ninguna) */
    LONG lvtop, lvsel;
    BOOL showsel, readonly;
    struct StringInfo si;             /* STRING_KIND, INTEGER_KIND: SpecialInfo apunta aquí */
    UBYTE *buf, *undo;
    struct IntuiText it;              /* la etiqueta, como GadgetText (la mira el programa) */
    /* del motor */
    BOOL pulsado;                     /* lo tiene el ratón (un botón hundido) */
    LONG agarre;                      /* SLIDER_KIND: dónde se cogió el tirador */
    void *nativo;                     /* (un motor nativo: su control) */
} GtGadget;

/* Una opción de menú: su MenuItem (con el dato del programa detrás, GTMENUITEM_USERDATA) y su texto */
typedef struct GtItem {
    struct MenuItem mi;
    APTR userdata;
    struct IntuiText it;
    STRPTR label, commkey;            /* NM_BARLABEL: una raya */
} GtItem;

typedef struct GtMenu {
    struct Menu m;
    APTR userdata;
} GtMenu;

#define GT_ES_RAYA(i) ((i)->label == NM_BARLABEL)

/* Un motor. Lo que no hace queda a NULL */
struct DashGtMotor {
    const char *nombre;
    /* gadgets: entran en una ventana (AddGList), salen, o cambian (hay que enseñarlos de nuevo) */
    void (*gadget_pon)(GtGadget *g);
    void (*gadget_quita)(GtGadget *g);
    void (*gadget_dibuja)(GtGadget *g);
    /* menús: la tira de una ventana (SetMenuStrip; NULL al quitarla) */
    void (*menus_pon)(struct Window *w, struct Menu *m);
    /* del ratón y del teclado de la ventana (amiga_gui.c): 1 si era suyo (no llega al programa como tal) */
    int (*boton)(struct Window *w, int boton, int abajo);
    int (*mueve)(struct Window *w);
    int (*tecla)(struct Window *w, int raw, int abajo, UWORD qual);
    /* la ventana se cierra */
    void (*ventana_cierra)(struct Window *w);
};

/* el motor de las ventanas de este programa (amiga_gui.c lo mira; NULL hasta que hay gadgets o menús) */
extern const struct DashGtMotor *dash_gt_motor;
extern const struct DashGtMotor dash_gt_motor_amiga;
#ifdef _WIN32
extern const struct DashGtMotor dash_gt_motor_win32;   /* (amiga_motor_win32.c: los controles de Windows) */
void dash_gt_motor_win32_arranca(void);
#endif
/* de amiga_gui.c: ¿ventanas de verdad, del sistema? (el vídeo de SDL no es "offscreen" ni "dummy") */
int dash_gui_nativa(void);

/* de amiga_gui.c */
void dash_gui_mensaje(struct Window *w, ULONG clase, UWORD code, APTR iaddr);
/* lo que el motor pinta encima de la ventana (en coordenadas del interior): un bitmap de un byte por píxel del tamaño
   del interior, y en qué rectángulos se ve; n = 0 lo quita */
void dash_gui_capa(struct Window *w, struct BitMap *bm, const struct Rectangle *zonas, int n);

/* los lápices de la pantalla del Workbench (los de GetScreenDrawInfo de amiga_gui.c, con la paleta de 3.1: 0 gris,
   1 negro, 2 blanco, 3 azul) */
#define BACKGROUNDPEN_WB 0
#define TEXTPEN_WB 1
#define SHINEPEN_WB 2
#define SHADOWPEN_WB 1
#define FILLPEN_WB 3
#define FILLTEXTPEN_WB 1
#define HIGHLIGHTTEXTPEN_WB 2
#define BARDETAILPEN_WB 1
#define BARBLOCKPEN_WB 2
#define BARTRIMPEN_WB 1

/* un chunky de w x h (para lo que el motor pinta aparte); FreeBitMap lo libera */
struct BitMap *dash_gui_bitmap(LONG w, LONG h);
struct BitMap *dash_gui_bitmap_rgb(LONG w, LONG h);

/* de amiga_gadtools.c, para el motor */
void dash_gt_bisel(struct RastPort *rp, LONG x, LONG y, LONG w, LONG h, int hundido);
void dash_gt_avisa(GtGadget *g, ULONG clase, UWORD code);          /* un mensaje del gadget al programa */
void dash_gt_menu_elegido(struct Window *w, UWORD code);           /* MENUPICK (MENUNULL: ninguno) */
int dash_gt_menu_tecla(struct Window *w, UBYTE c);                 /* Amiga derecha + c: 1 si era de un menú */
void dash_gt_string_fin(GtGadget *g);                               /* INTEGER_KIND: el texto a LongInt */
GtGadget *dash_gt_de(struct Gadget *g);                              /* el GtGadget de un Gadget (NULL: no es nuestro) */
void dash_gt_ventana_fuera(struct Window *w);                        /* sus gadgets se quedan sin ventana */
static inline LONG entre_l(LONG v, LONG a, LONG b) { return v < a ? a : v > b ? b : v; }

#endif
