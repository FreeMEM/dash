/* Dash en Windows (Dash 3.0, fase E8): el motor "win32" de GadTools. Cada gadget es un control nativo de Windows
   en la ventana (runtime/anfitrion/win32_gt.c, aparte por los tipos de windows.h), y la tira de menús un HMENU.
   El programa no cambia: amiga_gadtools.c guarda el estado y manda los IntuiMessage, como con el motor "amiga".

   Lo que Windows no tiene: PALETTE_KIND es una ventana propia de win32_gt.c, y SCROLLER_KIND lo dibuja el motor "amiga" en el búfer de la ventana; el
   ratón y el teclado que llegan a la ventana (no a un control) también van a él. Lo elige amiga_gadtools.c cuando
   las ventanas son de verdad (el vídeo "windows" de SDL) y DASH_GUI_MOTOR no pide "amiga". */
#ifdef _WIN32
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "amiga_motor.h"
#include "amiga_gadtools.h"

/* de win32_gt.c */
enum { W_BOTON = 1, W_CASILLA, W_CICLO, W_TEXTO, W_NUMERO, W_DESLIZA, W_LISTA, W_ETIQUETA, W_RADIO, W_INFO, W_ETIQUETA_D, W_PALETA };
enum { A_ARRIBA = 1, A_MUEVE, A_MENU };
extern void (*dash_w32_aviso)(void *dueno, int tipo, int valor);
extern unsigned long dash_w32_fondo;
extern int dash_w32_px;
unsigned long dash_gui_color_fondo(void);
unsigned long dash_gui_color_lapiz(int n);
void dash_gui_pon_fondo(unsigned long rgb);
float dash_gui_escala(struct Window *w);
void *dash_w32_paleta(void *padre, int x, int y, int w, int h, int indw, void *dueno);
void dash_w32_paleta_colores(void *ctl, const unsigned long *rgb, int n);
int dash_w32_mide(const char *texto);
unsigned long dash_w32_color_sistema(void);
void *dash_w32_crea(void *padre, int clase, int x, int y, int w, int h, const char *texto, void *dueno);
void *dash_w32_radios(void *padre, int x, int y, int w, int h, int sep, const char **textos, int n, void *dueno);
void dash_w32_destruye(void *ctl);
void dash_w32_activo(void *ctl, int si);
void dash_w32_texto(void *ctl, const char *s);
int dash_w32_lee_texto(void *ctl, char *buf, int n);
void dash_w32_valor(void *ctl, int v);
void dash_w32_rango(void *ctl, int min, int max);
void dash_w32_opciones(void *ctl, const char **textos, int n);
void *dash_w32_menu_barra(void);
void *dash_w32_menu_abre(void *barra, const char *texto, int activo);
void *dash_w32_menu_sub(void *menu, const char *texto, int activo);
void dash_w32_menu_opcion(void *menu, const char *texto, const char *tecla, int id, int flags);
void dash_w32_menu_pon(void *ventana, void *barra);
void dash_w32_menu_marca(void *ventana, int id, int marcada);
/* de amiga_gui.c: el HWND de la ventana (y, la primera vez, su dibujo por GDI: los controles quedan encima) */
void *dash_gui_hwnd(struct Window *w);

/* lo nativo de un gadget */
typedef struct {
    void *ctl, *etq;                  /* el control y su etiqueta */
    void *ctl_de;                     /* (para saber si sigue siendo el mismo gadget) */
    STRPTR *labels;                   /* lo último enseñado en un ciclo o una lista */
    struct List *lvlabels;
    LONG nlabels;
} Nativo;

/* las ventanas con menús: su HWND (los avisos de menú llegan con él) */
static struct { void *hwnd; struct Window *w; } con_menu[16];

static int es_nativo(ULONG kind)
{
    return kind == BUTTON_KIND || kind == CHECKBOX_KIND || kind == INTEGER_KIND || kind == STRING_KIND ||
           kind == CYCLE_KIND || kind == SLIDER_KIND || kind == MX_KIND || kind == LISTVIEW_KIND ||
           kind == TEXT_KIND || kind == NUMBER_KIND || kind == PALETTE_KIND;
}

/* el texto del programa (con GT_Underscore: "_Abrir") como lo quiere Windows ("&Abrir") */
static void texto_win(GtGadget *g, const UBYTE *s, char *d, size_t n)
{
    size_t i = 0;
    if (!s) s = (const UBYTE *)"";
    for (; *s && i + 2 < n; s++) {
        if (g && g->underscore && *s == g->underscore) d[i++] = '&';
        else if (*s == '&') { d[i++] = '&'; d[i++] = '&'; }
        else d[i++] = (char)*s;
    }
    d[i] = 0;
}


/* la etiqueta, donde la pone GadTools (PLACETEXT_*), centrada a lo alto con el control */
static void *etiqueta(void *padre, GtGadget *g, LONG x, LONG y, LONG w, LONG h)
{
    char t[256];
    LONG tw, lx, ly, lh = h, sep = dash_w32_px / 2;
    ULONG p = g->place & 0x1F;
    if (!g->label || !*g->label) return NULL;
    if (!p) p = g->kind == BUTTON_KIND ? PLACETEXT_IN : PLACETEXT_LEFT;
    if (p & PLACETEXT_IN) return NULL;
    texto_win(g, g->label, t, sizeof t);
    tw = dash_w32_mide(t) + 4;
    if (p & (PLACETEXT_ABOVE | PLACETEXT_BELOW)) lh = dash_w32_px * 3 / 2;
    if (lh < dash_w32_px + 4) { ly = (dash_w32_px + 4 - lh) / 2; lh = dash_w32_px + 4; } else ly = 0;
    if (p & PLACETEXT_RIGHT) { lx = x + w + sep; ly = y - ly; }
    else if (p & PLACETEXT_ABOVE) { lx = x + (w - tw) / 2; ly = y - lh - 2; }
    else if (p & PLACETEXT_BELOW) { lx = x + (w - tw) / 2; ly = y + h + 2; }
    else { lx = x - tw - sep; ly = y - ly; }
    if (lx < 0) lx = 0;
    return dash_w32_crea(padre, (p & (PLACETEXT_RIGHT | PLACETEXT_ABOVE | PLACETEXT_BELOW)) ? W_ETIQUETA : W_ETIQUETA_D,
                         (int)lx, (int)ly, (int)tw, (int)lh, t, NULL);
}

static void opciones_ciclo(GtGadget *g, Nativo *n)
{
    const char *v[64];
    LONG i;
    for (i = 0; i < g->nlabels && i < 64; i++) v[i] = (const char *)g->labels[i];
    dash_w32_opciones(n->ctl, v, (int)i);
    n->labels = g->labels;
    n->nlabels = g->nlabels;
}

static void opciones_lista(GtGadget *g, Nativo *n)
{
    const char *v[512];
    int k = 0;
    struct Node *nd;
    if (g->lvlabels && g->lvlabels != (struct List *)~0UL)
        for (nd = g->lvlabels->lh_Head; nd && nd->ln_Succ && k < 512; nd = nd->ln_Succ) v[k++] = nd->ln_Name ? nd->ln_Name : "";
    dash_w32_opciones(n->ctl, v, k);
    n->lvlabels = g->lvlabels;
}

/* lo que enseña el control, desde el estado del gadget */
static void al_dia(GtGadget *g, Nativo *n)
{
    char t[64];
    dash_w32_activo(n->ctl, !(g->g.Flags & GFLG_DISABLED));
    switch (g->kind) {
    case CHECKBOX_KIND: dash_w32_valor(n->ctl, (g->g.Flags & GFLG_SELECTED) != 0); break;
    case STRING_KIND: case INTEGER_KIND: if (g->buf) dash_w32_texto(n->ctl, (const char *)g->buf); break;
    case CYCLE_KIND:
        if (n->labels != g->labels || n->nlabels != g->nlabels) opciones_ciclo(g, n);
        dash_w32_valor(n->ctl, (int)g->active);
        break;
    case MX_KIND: dash_w32_valor(n->ctl, (int)g->active); break;
    case SLIDER_KIND: dash_w32_rango(n->ctl, (int)g->min, (int)g->max); dash_w32_valor(n->ctl, (int)g->level); break;
    case LISTVIEW_KIND:
        if (n->lvlabels != g->lvlabels) opciones_lista(g, n);
        dash_w32_valor(n->ctl, (int)g->lvsel);
        break;
    case TEXT_KIND: dash_w32_texto(n->ctl, g->text ? (const char *)g->text : ""); break;
    case PALETTE_KIND: {
        unsigned long c[256];
        int i, k = 1 << (g->depth < 1 ? 1 : g->depth > 8 ? 8 : g->depth);
        for (i = 0; i < k; i++) c[i] = dash_gui_color_lapiz(i);
        dash_w32_paleta_colores(n->ctl, c, k);
        dash_w32_valor(n->ctl, (int)g->color);
        break;
    }
    case NUMBER_KIND: snprintf(t, sizeof t, "%ld", (long)g->number); dash_w32_texto(n->ctl, t); break;
    }
}

static void crea(GtGadget *g)
{
    void *p = dash_gui_hwnd(g->win);
    Nativo *n;
    char t[256];
    LONG x, y, w, h;
    int clase;
    float k = dash_gui_escala(g->win);
    if (!p || !(n = calloc(1, sizeof *n))) return;
    /* (en una ventana GimmeZeroZero se cuentan desde el interior, como dibuja el RastPort de la ventana) */
    x = g->g.LeftEdge - ((g->win->Flags & WFLG_GIMMEZEROZERO) ? 0 : g->win->BorderLeft);
    y = g->g.TopEdge - ((g->win->Flags & WFLG_GIMMEZEROZERO) ? 0 : g->win->BorderTop);
    w = g->g.Width;
    h = g->g.Height;
    /* (a la escala de la ventana: amiga_gui.c la agranda al tamaño de la letra de Windows) */
    x = (LONG)((float)x * k + 0.5f);
    y = (LONG)((float)y * k + 0.5f);
    w = (LONG)((float)w * k + 0.5f);
    h = (LONG)((float)h * k + 0.5f);
    dash_w32_px = (int)(8.0f * k + 0.5f);
    texto_win(g, g->label, t, sizeof t);
    switch (g->kind) {
    case BUTTON_KIND: clase = W_BOTON; break;
    case CHECKBOX_KIND: clase = W_CASILLA; break;
    case INTEGER_KIND: clase = W_NUMERO; break;
    case STRING_KIND: clase = W_TEXTO; break;
    case CYCLE_KIND: clase = W_CICLO; break;
    case SLIDER_KIND: clase = W_DESLIZA; break;
    case LISTVIEW_KIND: clase = W_LISTA; break;
    case TEXT_KIND: case NUMBER_KIND: clase = W_INFO; break;
    case PALETTE_KIND: clase = W_PALETA; break;
    default: clase = W_RADIO; break;
    }
    if (clase == W_RADIO) {
        const char *v[32];
        LONG i;
        for (i = 0; i < g->nlabels && i < 32; i++) v[i] = (const char *)g->labels[i];
        n->ctl = dash_w32_radios(p, (int)x, (int)y, (int)(200 * k), (int)h, (int)((float)g->spacing * k + 0.5f), v, (int)i, g);
    } else if (clase == W_PALETA) {
        n->ctl = dash_w32_paleta(p, (int)x, (int)y, (int)w, (int)h, (int)((float)g->indw * k + 0.5f), g);
        n->etq = etiqueta(p, g, x, y, w, h);
    } else {
        n->ctl = dash_w32_crea(p, clase, (int)x, (int)y, (int)w, (int)h, clase == W_BOTON ? t : "", g);
        if (clase != W_BOTON) n->etq = etiqueta(p, g, x, y, w, h);
    }
    if (!n->ctl) { dash_w32_destruye(n->etq); free(n); return; }
    if (g->kind == CYCLE_KIND) opciones_ciclo(g, n);
    if (g->kind == LISTVIEW_KIND) opciones_lista(g, n);
    g->nativo = n;
    al_dia(g, n);
}

static void w_gadget_dibuja(GtGadget *g)
{
    if (!es_nativo(g->kind)) { dash_gt_motor_amiga.gadget_dibuja(g); return; }
    if (!g->win) return;
    if (!g->nativo) crea(g);
    else al_dia(g, g->nativo);
}

static void w_gadget_quita(GtGadget *g)
{
    Nativo *n = g->nativo;
    if (dash_gt_motor_amiga.gadget_quita) dash_gt_motor_amiga.gadget_quita(g);
    if (!n) return;
    dash_w32_destruye(n->ctl);
    dash_w32_destruye(n->etq);
    free(n);
    g->nativo = NULL;
}

/* un control avisa (win32_gt.c): el estado del gadget y su mensaje, como lo haría el Amiga */
static void aviso(void *dueno, int tipo, int v)
{
    GtGadget *g = dueno;
    if (tipo == A_MENU) {
        int i;
        for (i = 0; i < 16; i++)
            if (con_menu[i].hwnd == dueno && con_menu[i].w) {
                struct Window *w = con_menu[i].w;
                struct MenuItem *it = ItemAddress(w->MenuStrip, (UWORD)v);
                dash_gt_menu_elegido(w, (UWORD)v);
                if (it && (it->Flags & CHECKIT)) dash_w32_menu_marca(dueno, v + 1, (it->Flags & CHECKED) != 0);
            }
        return;
    }
    if (!g || !g->win) return;
    switch (g->kind) {
    case BUTTON_KIND: dash_gt_avisa(g, IDCMP_GADGETUP, 0); break;
    case CHECKBOX_KIND:
        if (v) g->g.Flags |= GFLG_SELECTED; else g->g.Flags &= ~GFLG_SELECTED;
        dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)(v != 0));
        break;
    case CYCLE_KIND: g->active = v; dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)v); break;
    case MX_KIND: g->active = v; dash_gt_avisa(g, IDCMP_GADGETDOWN, (UWORD)v); break;
    case PALETTE_KIND: g->color = v; dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)v); break;
    case LISTVIEW_KIND: if (!g->readonly) g->lvsel = v; dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)v); break;
    case SLIDER_KIND: {                          /* (un clic en la guía o una tecla: el nivel cambia sin arrastre) */
        int cambia = g->level != v;
        g->level = v;
        if (tipo != A_MUEVE && (g->g.Activation & GACT_RELVERIFY)) dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)v);
        else if (cambia) dash_gt_avisa(g, IDCMP_MOUSEMOVE, (UWORD)v);
        break;
    }
    case STRING_KIND: case INTEGER_KIND: {
        Nativo *n = g->nativo;
        char t[1024];
        LONG max = g->si.MaxChars > 0 ? g->si.MaxChars : 1;
        if (!n || !g->buf) break;
        dash_w32_lee_texto(n->ctl, t, sizeof t);
        strncpy((char *)g->buf, t, (size_t)max - 1);
        g->buf[max - 1] = 0;
        g->si.NumChars = (WORD)strlen((char *)g->buf);
        g->si.BufferPos = g->si.NumChars;
        dash_gt_string_fin(g);
        dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)v);
        break;
    }
    }
}

/* ---------------------------------------------------------------------------------------------------------------
   menús */
static int opciones(void *menu, struct MenuItem *it, int mn, int sub_de)
{
    int in = 0;
    for (; it; it = it->NextItem, in++) {
        GtItem *gi = (GtItem *)it;
        int code = sub_de >= 0 ? (int)FULLMENUNUM(mn, sub_de, in) : (int)FULLMENUNUM(mn, in, NOSUB);
        if (GT_ES_RAYA(gi)) { dash_w32_menu_opcion(menu, NULL, NULL, 0, 1); continue; }
        if (it->SubItem && sub_de < 0) {
            void *s = dash_w32_menu_sub(menu, (const char *)gi->label, (it->Flags & ITEMENABLED) != 0);
            opciones(s, it->SubItem, mn, in);
            continue;
        }
        dash_w32_menu_opcion(menu, (const char *)gi->label, (const char *)gi->commkey, code + 1,
                             ((it->Flags & CHECKIT) ? 2 : 0) | ((it->Flags & CHECKED) ? 4 : 0) |
                             ((it->Flags & ITEMENABLED) ? 0 : 8));
    }
    return in;
}

static void w_menus_pon(struct Window *w, struct Menu *m)
{
    void *h = dash_gui_hwnd(w), *barra = NULL;
    int i, libre = -1, mn = 0;
    if (!h) return;
    for (i = 0; i < 16; i++) {
        if (con_menu[i].w == w) { libre = i; break; }
        if (!con_menu[i].w && libre < 0) libre = i;
    }
    if (m) {
        struct Menu *k;
        barra = dash_w32_menu_barra();
        for (k = m; k; k = k->NextMenu, mn++)
            opciones(dash_w32_menu_abre(barra, (const char *)k->MenuName, (k->Flags & MENUENABLED) != 0), k->FirstItem, mn, -1);
    }
    if (libre >= 0) {
        con_menu[libre].w = m ? w : NULL;
        con_menu[libre].hwnd = m ? h : NULL;
    }
    dash_w32_menu_pon(h, barra);
}

/* Ctrl y una letra: la opción de menú que la lleva (en el Amiga, Amiga derecha) */
static int w_tecla(struct Window *w, int raw, int abajo, UWORD qual)
{
    if (abajo && (qual & IEQUALIFIER_CONTROL) && (raw & 0x7F) < 0x40) {
        struct InputEvent ie;
        UBYTE t[8];
        memset(&ie, 0, sizeof ie);
        ie.ie_Class = IECLASS_RAWKEY;
        ie.ie_Code = (UWORD)(raw & 0x7F);
        if (MapRawKey(&ie, (STRPTR)t, sizeof t, NULL) == 1 && dash_gt_menu_tecla(w, t[0])) return 1;
    }
    return dash_gt_motor_amiga.tecla(w, raw, abajo, qual);
}

static int w_boton(struct Window *w, int b, int abajo)
{
    if (b == 3) return 0;                        /* (los menús son los de Windows) */
    return dash_gt_motor_amiga.boton(w, b, abajo);
}

static void w_ventana_cierra(struct Window *w)
{
    int i;
    for (i = 0; i < 16; i++)
        if (con_menu[i].w == w) con_menu[i].w = NULL, con_menu[i].hwnd = NULL;
    dash_gt_motor_amiga.ventana_cierra(w);       /* (sus gadgets se quedan sin ventana: amiga_gadtools.c) */
}

static int w_mueve(struct Window *w) { return dash_gt_motor_amiga.mueve(w); }

static void w_gadget_pon(GtGadget *g) { (void)g; dash_w32_aviso = aviso; }

const struct DashGtMotor dash_gt_motor_win32 = {
    "win32",
    w_gadget_pon,
    w_gadget_quita,
    w_gadget_dibuja,
    w_menus_pon,
    w_boton,
    w_mueve,                 /* (el ratón que llega a la ventana, no a un control: para el motor "amiga") */
    w_tecla,
    w_ventana_cierra,
};

void dash_gt_motor_win32_arranca(void)
{
    dash_w32_aviso = aviso;
    dash_gui_pon_fondo(dash_w32_color_sistema());   /* (el fondo de las ventanas, el de Windows) */
    dash_w32_fondo = dash_gui_color_fondo();
}
#endif
