/* Dash en un escritorio (Dash 3.0, fase E8; docs/DASH3_LOOP.md): gadtools.library y lo de intuition.library que tocan
   los gadgets y los menús (AddGList, SetMenuStrip, ItemAddress, OnMenu...), imitados para que los runtimes de GadTools
   y de menús de Dash (gt_*, menu_*, button_create...) valgan sin cambios.

   Aquí está la API y el estado: cada gadget es un GtGadget (amiga_motor.h) y cada opción de menú un GtItem, con el
   dato del programa detrás (GTMENUITEM_USERDATA), como en GadTools. Enseñarlos y manejarlos es cosa del motor
   (dash_gt_motor): hoy el "amiga" (amiga_motor_amiga.c), que los dibuja como GadTools de Workbench 3.1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "amiga_motor.h"
#ifdef DASH_SIN_SDL
#include "sdl_nada.h"     /* (DashOS mismo: lo que falta de la biblioteca de C; E12a C3) */
#endif

/* ---------------------------------------------------------------------------------------------------------------
   el motor y los gadgets de este programa */
static GtGadget *todos[512];        /* (para saber si un Gadget es nuestro) */
static int n_todos = 0;

static const struct DashGtMotor *motor(void)
{
    if (!dash_gt_motor) {
        /* DASH_GUI_MOTOR: el que se pida ("amiga": dibujados como en Workbench 3.1). Si no, el nativo del sistema
           cuando las ventanas son de verdad (en Windows, sus controles: amiga_motor_win32.c) */
        const char *m = getenv("DASH_GUI_MOTOR");
        dash_gt_motor = &dash_gt_motor_amiga;
#ifdef _WIN32
        if ((!m || strcmp(m, "amiga")) && dash_gui_nativa()) {
            dash_gt_motor = &dash_gt_motor_win32;
            dash_gt_motor_win32_arranca();
        }
#else
        (void)m;
#endif
    }
    return dash_gt_motor;
}

static GtGadget *nuestro(struct Gadget *g)
{
    int i;
    if (!g) return NULL;
    for (i = 0; i < n_todos; i++) if (&todos[i]->g == g) return todos[i];
    return NULL;
}

GtGadget *dash_gt_de(struct Gadget *g) { return nuestro(g); }

/* la ventana se cierra: sus gadgets se quedan sin ella (FreeGadgets puede venir después) */
void dash_gt_ventana_fuera(struct Window *w)
{
    int i;
    for (i = 0; i < n_todos; i++) if (todos[i]->win == w) todos[i]->win = NULL;
}

static void apuntar(GtGadget *g)
{
    if (n_todos < (int)(sizeof todos / sizeof todos[0])) todos[n_todos++] = g;
}

static void olvidar(GtGadget *g)
{
    int i;
    for (i = 0; i < n_todos; i++)
        if (todos[i] == g) { todos[i] = todos[--n_todos]; return; }
}

/* ---------------------------------------------------------------------------------------------------------------
   las etiquetas */
static const struct TagItem *sig_etiqueta(const struct TagItem **tp)
{
    const struct TagItem *t = *tp;
    while (t) {
        switch (t->ti_Tag) {
        case TAG_DONE: *tp = NULL; return NULL;
        case TAG_IGNORE: t++; continue;
        case TAG_MORE: t = (const struct TagItem *)t->ti_Data; continue;
        case TAG_SKIP: t += 1 + t->ti_Data; continue;
        default: *tp = t + 1; return t;
        }
    }
    *tp = NULL;
    return NULL;
}

/* las que llevan un puntero (en una llamada variádica: 64 bits; las demás, un LONG) */
static int etiqueta_puntero(Tag t)
{
    switch (t) {
    case TAG_MORE: case GTST_String: case GTTX_Text: case GTCY_Labels: case GTLV_Labels: case GTMX_Labels:
    case GTSL_LevelFormat: case GTSL_DispFunc: case GTST_EditHook: case GTMN_TextAttr: case GTMN_Menu:
    case GTMN_SecondaryError: case GTMN_Checkmark: case GTMN_AmigaKey: case GT_VisualInfo: case GTPA_ColorTable:
    case GTLV_CallBack: case GTNM_Format: case GTVI_NewWindow: case GTVI_NWTags: case GA_Text: case GA_Image:
    case GA_Border: case GA_SelectRender: case GA_SpecialInfo: case GA_UserData:
        return 1;
    }
    return 0;
}

#define MAX_ETIQ 64
/* las etiquetas de una llamada variádica, a una lista (todas: todas son punteros, como las de GT_GetGadgetAttrs) */
static void etiquetas(struct TagItem *t, Tag tag, va_list ap, int todas)
{
    int n = 0;
    while (tag != TAG_DONE && n < MAX_ETIQ - 1) {
        t[n].ti_Tag = tag;
        t[n].ti_Data = todas || etiqueta_puntero(tag) ? va_arg(ap, IPTR) : (IPTR)(ULONG)va_arg(ap, LONG);
        n++;
        if (tag == TAG_MORE) break;
        tag = va_arg(ap, ULONG);
    }
    t[n].ti_Tag = TAG_DONE;
    t[n].ti_Data = 0;
}

/* un puntero que el programa pudo dar como ~0 (un int: los 32 bits de abajo) */
static int es_menos_uno(IPTR d) { return (ULONG)d == 0xFFFFFFFFUL; }

/* ---------------------------------------------------------------------------------------------------------------
   la información visual (GetVisualInfo): la pantalla, nada más */
struct InfoVisual { struct Screen *s; };

APTR GetVisualInfoA(struct Screen *s, const struct TagItem *t)
{
    struct InfoVisual *vi;
    (void)t;
    if (!s || !(vi = calloc(1, sizeof *vi))) return NULL;
    vi->s = s;
    return vi;
}

APTR GetVisualInfo(struct Screen *s, Tag tag, ...) { (void)tag; return GetVisualInfoA(s, NULL); }
void FreeVisualInfo(APTR vi) { free(vi); }

/* ---------------------------------------------------------------------------------------------------------------
   los gadgets */
struct Gadget *CreateContext(struct Gadget **glist)
{
    GtGadget *g;
    if (!glist || !(g = calloc(1, sizeof *g))) return NULL;
    g->kind = GENERIC_KIND;
    g->g.Flags = GFLG_GADGHNONE;
    g->g.GadgetType = GTYP_BOOLGADGET;
    apuntar(g);
    *glist = &g->g;
    return &g->g;
}

static void texto_copia(GtGadget *g, const UBYTE *s)
{
    if (g->copytext) {
        free(g->text);
        g->text = s ? (UBYTE *)strdup((const char *)s) : NULL;
    } else
        g->text = (UBYTE *)s;
}

/* el texto de un campo (GTST_String, GTIN_Number) */
static void campo_pon(GtGadget *g, const UBYTE *s)
{
    size_t n = s ? strlen((const char *)s) : 0;
    if (!g->buf) return;
    if (n > (size_t)g->si.MaxChars - 1) n = (size_t)g->si.MaxChars - 1;
    while (n > 0 && s && (s[n] & 0xC0) == 0x80) n--;          /* (sin partir un carácter de UTF-8) */
    if (n) memcpy(g->buf, s, n);
    g->buf[n] = 0;
    g->si.NumChars = (WORD)n;
    g->si.BufferPos = (WORD)n;
    g->si.DispPos = 0;
}

static void numero_pon(GtGadget *g, LONG v)
{
    char b[24];
    snprintf(b, sizeof b, "%ld", (long)v);
    g->si.LongInt = v;
    campo_pon(g, (const UBYTE *)b);
}

static LONG cuantas(STRPTR *l)
{
    LONG n = 0;
    while (l && l[n]) n++;
    return n;
}

static LONG entre(LONG v, LONG a, LONG b) { return v < a ? a : v > b ? b : v; }

/* las etiquetas de un gadget, al crearlo (nuevo) o con GT_SetGadgetAttrs */
static void aplicar(GtGadget *g, const struct TagItem *tags, int nuevo)
{
    const struct TagItem *t, *tt;
    if (nuevo)                    /* (GTTX_CopyText vale para el GTTX_Text de antes o de después) */
        for (tt = tags; (t = sig_etiqueta(&tt)); ) if (t->ti_Tag == GTTX_CopyText) g->copytext = t->ti_Data != 0;
    while ((t = sig_etiqueta(&tags))) {
        IPTR d = t->ti_Data;
        LONG v = (LONG)d;
        switch (t->ti_Tag) {
        case GA_Disabled: g->g.Flags = (UWORD)(v ? g->g.Flags | GFLG_DISABLED : g->g.Flags & ~GFLG_DISABLED); break;
        case GA_Immediate: if (v) g->g.Activation |= GACT_IMMEDIATE; break;
        case GA_RelVerify: if (v) g->g.Activation |= GACT_RELVERIFY; break;
        case GA_TabCycle: g->g.Flags = (UWORD)(v ? g->g.Flags | GFLG_TABCYCLE : g->g.Flags & ~GFLG_TABCYCLE); break;
        case GT_Underscore: g->underscore = (UBYTE)v; break;
        case GTCB_Checked:
            g->g.Flags = (UWORD)(v ? g->g.Flags | GFLG_SELECTED : g->g.Flags & ~GFLG_SELECTED);
            break;
        case GTSL_Min: g->min = v; break;
        case GTSL_Max: g->max = v; break;
        case GTSL_Level: g->level = v; break;
        case GTSL_MaxLevelLen: g->maxlevellen = v; break;
        case GTSL_LevelFormat:
            snprintf(g->levelfmt, sizeof g->levelfmt, "%s", d ? (const char *)d : "");
            break;
        case GTSC_Top: g->level = v; break;
        case GTSC_Total: g->max = v; break;
        case GTSC_Visible: g->visible = v; break;
        case GTCY_Labels: case GTMX_Labels:
            g->labels = (STRPTR *)d;
            g->nlabels = cuantas(g->labels);
            break;
        case GTCY_Active: case GTMX_Active: g->active = v; break;
        case GTMX_Spacing: g->spacing = v; break;
        case GTPA_Depth: g->depth = v; break;
        case GTPA_Color: g->color = v; break;
        case GTPA_IndicatorWidth: g->indw = v; break;
        case GTPA_IndicatorHeight: g->indh = v; break;
        case GTNM_Number: g->number = v; break;
        case GTNM_Border: case GTTX_Border: g->border = v != 0; break;
        case GTTX_CopyText: break;
        case GTTX_Text: texto_copia(g, (const UBYTE *)d); break;
        case GTLV_Labels: g->lvlabels = es_menos_uno(d) ? NULL : (struct List *)d; break;
        case GTLV_Top: g->lvtop = v; break;
        case GTLV_MakeVisible: g->lvtop = v; break;
        case GTLV_Selected: g->lvsel = v; break;
        case GTLV_ShowSelected: g->showsel = TRUE; break;
        case GTLV_ReadOnly: g->readonly = v != 0; break;
        case GTST_MaxChars: case GTIN_MaxChars:
            if (nuevo) g->si.MaxChars = (WORD)(v + 1);
            break;
        case GTST_String: if (!nuevo) campo_pon(g, (const UBYTE *)d); break;
        case GTIN_Number: if (!nuevo) numero_pon(g, v); else g->si.LongInt = v; break;
        default: break;
        }
    }
    if (g->kind == SLIDER_KIND) {
        if (g->max < g->min) g->max = g->min;
        g->level = entre(g->level, g->min, g->max);
    }
    if ((g->kind == CYCLE_KIND || g->kind == MX_KIND) && g->nlabels) g->active = entre(g->active, 0, g->nlabels - 1);
    if (g->kind == PALETTE_KIND) g->color = entre(g->color, 0, (1L << entre(g->depth, 1, 8)) - 1);
}

struct Gadget *CreateGadgetA(ULONG kind, struct Gadget *prev, struct NewGadget *ng, const struct TagItem *tags)
{
    GtGadget *g;
    const struct TagItem *t, *tt;
    if (!prev || !ng || kind >= NUM_KINDS || !(g = calloc(1, sizeof *g))) return NULL;
    g->kind = kind;
    g->g.LeftEdge = ng->ng_LeftEdge;
    g->g.TopEdge = ng->ng_TopEdge;
    g->g.Width = ng->ng_Width;
    g->g.Height = ng->ng_Height;
    g->g.GadgetID = ng->ng_GadgetID;
    g->g.UserData = ng->ng_UserData;
    g->label = ng->ng_GadgetText;
    g->place = ng->ng_Flags;
    if (g->label) {
        g->it.FrontPen = (g->place & NG_HIGHLABEL) ? HIGHLIGHTTEXTPEN : 1;
        g->it.IText = g->label;
        g->g.GadgetText = &g->it;
    }
    g->g.Flags = GFLG_GADGHCOMP;
    g->g.GadgetType = GTYP_BOOLGADGET;
    g->lvsel = -1;
    g->spacing = 1;
    g->depth = 1;
    g->color = 1;
    g->max = 15;
    switch (kind) {
    case BUTTON_KIND: case CHECKBOX_KIND: case CYCLE_KIND: case PALETTE_KIND:
        g->g.Activation = GACT_RELVERIFY;
        break;
    case MX_KIND: g->g.Activation = GACT_IMMEDIATE; break;
    case SLIDER_KIND: case SCROLLER_KIND:
        g->g.Activation = GACT_FOLLOWMOUSE;      /* (GADGETDOWN con GA_Immediate, GADGETUP con GA_RelVerify) */
        g->g.GadgetType = GTYP_PROPGADGET;
        if (kind == SCROLLER_KIND) { g->max = 0; g->visible = 2; }
        break;
    case LISTVIEW_KIND: g->g.Activation = GACT_RELVERIFY | GACT_IMMEDIATE; break;
    case STRING_KIND: case INTEGER_KIND:
        g->g.Activation = GACT_RELVERIFY | (kind == INTEGER_KIND ? GACT_LONGINT : 0);
        g->g.GadgetType = GTYP_STRGADGET;
        g->g.Flags |= GFLG_TABCYCLE;
        g->si.MaxChars = kind == INTEGER_KIND ? 11 : 65;
        break;
    case TEXT_KIND: case NUMBER_KIND: g->g.Flags = GFLG_GADGHNONE; break;
    }
    aplicar(g, tags, 1);
    if (kind == STRING_KIND || kind == INTEGER_KIND) {
        if (g->si.MaxChars < 2) g->si.MaxChars = 2;
        g->buf = calloc(1, (size_t)g->si.MaxChars + 8);
        g->undo = calloc(1, (size_t)g->si.MaxChars + 8);
        if (!g->buf || !g->undo) { free(g->buf); free(g->undo); free(g); return NULL; }
        g->si.Buffer = g->buf;
        g->si.UndoBuffer = g->undo;
        g->g.SpecialInfo = &g->si;
        if (kind == STRING_KIND) {
            for (tt = tags; (t = sig_etiqueta(&tt)); )
                if (t->ti_Tag == GTST_String) campo_pon(g, (const UBYTE *)t->ti_Data);
            g->si.BufferPos = 0;
        } else {
            numero_pon(g, g->si.LongInt);
            g->si.BufferPos = 0;
        }
    }
    apuntar(g);
    prev->NextGadget = &g->g;
    return &g->g;
}

struct Gadget *CreateGadget(ULONG kind, struct Gadget *prev, struct NewGadget *ng, Tag tag, ...)
{
    struct TagItem t[MAX_ETIQ];
    va_list ap;
    va_start(ap, tag);
    etiquetas(t, tag, ap, 0);
    va_end(ap);
    return CreateGadgetA(kind, prev, ng, t);
}

void FreeGadgets(struct Gadget *gad)
{
    while (gad) {
        struct Gadget *sig = gad->NextGadget;
        GtGadget *g = nuestro(gad);
        if (g) {
            if (g->win && motor()->gadget_quita) motor()->gadget_quita(g);
            if (g->copytext) free(g->text);
            free(g->buf);
            free(g->undo);
            olvidar(g);
            free(g);
        }
        gad = sig;
    }
}

static void dibujar(GtGadget *g)
{
    if (g && g->win && motor()->gadget_dibuja) motor()->gadget_dibuja(g);
}

void GT_SetGadgetAttrsA(struct Gadget *gad, struct Window *win, struct Requester *req, const struct TagItem *tags)
{
    GtGadget *g = nuestro(gad);
    (void)req;
    if (!g) return;
    aplicar(g, tags, 0);
    if (win) dibujar(g);
}

void GT_SetGadgetAttrs(struct Gadget *gad, struct Window *win, struct Requester *req, Tag tag, ...)
{
    struct TagItem t[MAX_ETIQ];
    va_list ap;
    va_start(ap, tag);
    etiquetas(t, tag, ap, 0);
    va_end(ap);
    GT_SetGadgetAttrsA(gad, win, req, t);
}

LONG GT_GetGadgetAttrsA(struct Gadget *gad, struct Window *win, struct Requester *req, const struct TagItem *tags)
{
    GtGadget *g = nuestro(gad);
    const struct TagItem *t;
    LONG n = 0;
    (void)win; (void)req;
    if (!g) return 0;
    while ((t = sig_etiqueta(&tags))) {
        LONG v;
        if (!t->ti_Data) continue;
        switch (t->ti_Tag) {
        case GA_Disabled: v = (g->g.Flags & GFLG_DISABLED) != 0; break;
        case GTCB_Checked: v = (g->g.Flags & GFLG_SELECTED) != 0; break;
        case GTSL_Min: v = g->min; break;
        case GTSL_Max: v = g->max; break;
        case GTSL_Level: case GTSC_Top: v = g->level; break;
        case GTSC_Total: v = g->max; break;
        case GTSC_Visible: v = g->visible; break;
        case GTCY_Active: case GTMX_Active: v = g->active; break;
        case GTPA_Color: v = g->color; break;
        case GTPA_Depth: v = g->depth; break;
        case GTNM_Number: v = g->number; break;
        case GTIN_Number: v = g->si.LongInt; break;
        case GTLV_Top: v = g->lvtop; break;
        case GTLV_Selected: v = g->lvsel; break;
        case GTST_String: *(IPTR *)t->ti_Data = (IPTR)g->buf; n++; continue;
        case GTTX_Text: *(IPTR *)t->ti_Data = (IPTR)g->text; n++; continue;
        case GTCY_Labels: case GTMX_Labels: *(IPTR *)t->ti_Data = (IPTR)g->labels; n++; continue;
        case GTLV_Labels: *(IPTR *)t->ti_Data = (IPTR)g->lvlabels; n++; continue;
        default: continue;
        }
        *(LONG *)t->ti_Data = v;          /* (los runtimes dan la dirección de un LONG) */
        n++;
    }
    return n;
}

LONG GT_GetGadgetAttrs(struct Gadget *gad, struct Window *win, struct Requester *req, Tag tag, ...)
{
    struct TagItem t[MAX_ETIQ];
    va_list ap;
    va_start(ap, tag);
    etiquetas(t, tag, ap, 1);
    va_end(ap);
    return GT_GetGadgetAttrsA(gad, win, req, t);
}

/* ---------------------------------------------------------------------------------------------------------------
   los gadgets en las ventanas (intuition) */
UWORD AddGList(struct Window *win, struct Gadget *gad, ULONG pos, LONG num, struct Requester *req)
{
    struct Gadget **pp, *ult = gad, *g;
    LONG n = 1;
    UWORD i = 0;
    (void)req;
    if (!win || !gad) return 0xFFFF;
    while ((num < 0 || n < num) && ult->NextGadget) { ult = ult->NextGadget; n++; }
    for (pp = &win->FirstGadget; *pp && i < pos; pp = &(*pp)->NextGadget) i++;
    ult->NextGadget = *pp;
    *pp = gad;
    for (g = gad; ; g = g->NextGadget) {
        GtGadget *o = nuestro(g);
        if (o) {
            o->win = win;
            if (motor()->gadget_pon) motor()->gadget_pon(o);
        }
        if (g == ult) break;
    }
    return i;
}

UWORD AddGadget(struct Window *win, struct Gadget *gad, ULONG pos) { return AddGList(win, gad, pos, 1, NULL); }

UWORD RemoveGList(struct Window *win, struct Gadget *gad, LONG num)
{
    struct Gadget **pp, *ult, *g;
    LONG n = 1;
    UWORD i = 0;
    if (!win || !gad) return 0xFFFF;
    for (pp = &win->FirstGadget; *pp && *pp != gad; pp = &(*pp)->NextGadget) i++;
    if (!*pp) return 0xFFFF;
    for (ult = gad; (num < 0 || n < num) && ult->NextGadget; ult = ult->NextGadget) n++;
    *pp = ult->NextGadget;
    ult->NextGadget = NULL;
    for (g = gad; g; g = g->NextGadget) {
        GtGadget *o = nuestro(g);
        if (o && o->win) {
            if (motor()->gadget_quita) motor()->gadget_quita(o);
            o->win = NULL;
        }
    }
    return i;
}

UWORD RemoveGadget(struct Window *win, struct Gadget *gad) { return RemoveGList(win, gad, 1); }

void RefreshGList(struct Gadget *gad, struct Window *win, struct Requester *req, LONG num)
{
    LONG n = 0;
    (void)req;
    for (; gad && (num < 0 || n < num); gad = gad->NextGadget, n++) {
        GtGadget *g = nuestro(gad);
        if (g && g->win == win) dibujar(g);
    }
}

void RefreshGadgets(struct Gadget *gad, struct Window *win, struct Requester *req) { RefreshGList(gad, win, req, -1); }

void GT_RefreshWindow(struct Window *win, struct Requester *req)
{
    if (win) RefreshGList(win->FirstGadget, win, req, -1);
}

void OnGadget(struct Gadget *gad, struct Window *win, struct Requester *req)
{
    (void)req;
    if (!gad) return;
    gad->Flags &= ~GFLG_DISABLED;
    if (win) dibujar(nuestro(gad));
}

void OffGadget(struct Gadget *gad, struct Window *win, struct Requester *req)
{
    (void)req;
    if (!gad) return;
    gad->Flags |= GFLG_DISABLED;
    if (win) dibujar(nuestro(gad));
}

BOOL ActivateGadget(struct Gadget *gad, struct Window *win, struct Requester *req)
{
    (void)gad; (void)win; (void)req;
    return FALSE;
}

void GT_BeginRefresh(struct Window *win) { (void)win; }
void GT_EndRefresh(struct Window *win, LONG complete) { (void)win; (void)complete; }
void BeginRefresh(struct Window *win) { (void)win; }
void EndRefresh(struct Window *win, LONG complete) { (void)win; (void)complete; }

/* los mensajes ya llegan hechos: GT_GetIMsg es GetMsg */
struct IntuiMessage *GT_GetIMsg(struct MsgPort *port) { return (struct IntuiMessage *)GetMsg(port); }
void GT_ReplyIMsg(struct IntuiMessage *m) { if (m) ReplyMsg(&m->ExecMessage); }
struct IntuiMessage *GT_FilterIMsg(const struct IntuiMessage *m) { return (struct IntuiMessage *)m; }
struct IntuiMessage *GT_PostFilterIMsg(struct IntuiMessage *m) { return m; }

void dash_gt_avisa(GtGadget *g, ULONG clase, UWORD code)
{
    if (g && g->win) dash_gui_mensaje(g->win, clase, code, &g->g);
}

void dash_gt_string_fin(GtGadget *g)
{
    if (g && g->kind == INTEGER_KIND && g->buf) g->si.LongInt = (LONG)strtol((const char *)g->buf, NULL, 10);
}

/* ---------------------------------------------------------------------------------------------------------------
   dibujar (DrawBevelBox, PrintIText, DrawBorder) */
void DrawBevelBoxA(struct RastPort *rp, LONG x, LONG y, LONG w, LONG h, const struct TagItem *tags)
{
    const struct TagItem *t;
    int hundido = 0, tipo = BBFT_BUTTON;
    struct RastPort r;
    if (!rp || w < 2 || h < 2) return;
    while ((t = sig_etiqueta(&tags))) {
        if (t->ti_Tag == GTBB_Recessed) hundido = t->ti_Data != 0;
        else if (t->ti_Tag == GTBB_FrameType) tipo = (int)t->ti_Data;
    }
    r = *rp;
    r.DrawMode = JAM1;
    r.AreaPtrn = NULL;
    r.AreaPtSz = 0;
    if (tipo == BBFT_RIDGE) {
        dash_gt_bisel(&r, x, y, w, h, hundido);
        dash_gt_bisel(&r, x + 2, y + 1, w - 4, h - 2, !hundido);
    } else
        dash_gt_bisel(&r, x, y, w, h, hundido);
}

void DrawBevelBox(struct RastPort *rp, LONG x, LONG y, LONG w, LONG h, Tag tag, ...)
{
    struct TagItem t[MAX_ETIQ];
    va_list ap;
    va_start(ap, tag);
    etiquetas(t, tag, ap, 0);
    va_end(ap);
    DrawBevelBoxA(rp, x, y, w, h, t);
}

/* el bisel de GadTools 3.1: arriba y a la izquierda (dos columnas) el lápiz claro, abajo y a la derecha el oscuro;
   hundido, al revés */
void dash_gt_bisel(struct RastPort *rp, LONG x, LONG y, LONG w, LONG h, int hundido)
{
    ULONG claro = hundido ? SHADOWPEN_WB : SHINEPEN_WB, oscuro = hundido ? SHINEPEN_WB : SHADOWPEN_WB;
    if (w < 2 || h < 2) return;
    SetAPen(rp, claro);
    RectFill(rp, x, y, x + w - 2, y);
    RectFill(rp, x, y, x, y + h - 1);
    if (w > 3) RectFill(rp, x + 1, y + 1, x + 1, y + h - 2);
    SetAPen(rp, oscuro);
    RectFill(rp, x + 1, y + h - 1, x + w - 1, y + h - 1);
    RectFill(rp, x + w - 1, y, x + w - 1, y + h - 1);
    if (w > 3) RectFill(rp, x + w - 2, y + 1, x + w - 2, y + h - 2);
}

LONG IntuiTextLength(struct IntuiText *it)
{
    struct RastPort r;
    if (!it || !it->IText) return 0;
    InitRastPort(&r);
    return TextLength(&r, it->IText, (ULONG)strlen((const char *)it->IText));
}

void PrintIText(struct RastPort *rp, struct IntuiText *it, LONG left, LONG top)
{
    struct RastPort r;
    if (!rp) return;
    r = *rp;
    for (; it; it = it->NextText) {
        if (!it->IText) continue;
        SetAPen(&r, it->FrontPen);
        SetBPen(&r, it->BackPen);
        SetDrMd(&r, it->DrawMode);
        Move(&r, left + it->LeftEdge, top + it->TopEdge + r.TxBaseline);
        Text(&r, it->IText, (ULONG)strlen((const char *)it->IText));
    }
}

void DrawBorder(struct RastPort *rp, struct Border *b, LONG left, LONG top)
{
    struct RastPort r;
    if (!rp) return;
    r = *rp;
    for (; b; b = b->NextBorder) {
        int i;
        if (b->Count < 1 || !b->XY) continue;
        SetAPen(&r, b->FrontPen);
        SetDrMd(&r, b->DrawMode);
        Move(&r, left + b->LeftEdge + b->XY[0], top + b->TopEdge + b->XY[1]);
        for (i = 1; i < b->Count; i++) Draw(&r, left + b->LeftEdge + b->XY[2 * i], top + b->TopEdge + b->XY[2 * i + 1]);
    }
}

/* ---------------------------------------------------------------------------------------------------------------
   los menús */
static GtItem *item_nuevo(const struct NewMenu *nm)
{
    GtItem *it = calloc(1, sizeof *it);
    if (!it) return NULL;
    it->label = nm->nm_Label;
    it->userdata = nm->nm_UserData;
    it->mi.MutualExclude = nm->nm_MutualExclude;
    it->mi.NextSelect = MENUNULL;
    if (GT_ES_RAYA(it)) {
        it->mi.Flags = HIGHNONE;
        return it;
    }
    it->mi.Flags = (UWORD)(ITEMTEXT | HIGHCOMP | ITEMENABLED | (nm->nm_Flags & (CHECKIT | CHECKED | MENUTOGGLE)));
    if (nm->nm_Flags & NM_ITEMDISABLED) it->mi.Flags &= ~ITEMENABLED;
    if (nm->nm_CommKey && nm->nm_CommKey[0] && !(nm->nm_Flags & NM_COMMANDSTRING)) {
        it->commkey = nm->nm_CommKey;
        it->mi.Flags |= COMMSEQ;
        it->mi.Command = (BYTE)nm->nm_CommKey[0];
    } else if (nm->nm_CommKey && nm->nm_CommKey[0])
        it->commkey = nm->nm_CommKey;
    it->it.FrontPen = 1;
    it->it.DrawMode = JAM1;
    it->it.IText = it->label;
    it->mi.ItemFill = &it->it;
    return it;
}

static void items_libera(struct MenuItem *it)
{
    while (it) {
        struct MenuItem *sig = it->NextItem;
        items_libera(it->SubItem);
        free(it);
        it = sig;
    }
}

void FreeMenus(struct Menu *m)
{
    while (m) {
        struct Menu *sig = m->NextMenu;
        items_libera(m->FirstItem);
        free(m);
        m = sig;
    }
}

struct Menu *CreateMenusA(const struct NewMenu *nm, const struct TagItem *tags)
{
    struct Menu *primero = NULL, *m = NULL;
    struct MenuItem *it = NULL, *sub = NULL;
    (void)tags;
    if (!nm) return NULL;
    for (; nm->nm_Type != NM_END; nm++) {
        switch (nm->nm_Type & ~MENU_IMAGE) {
        case NM_TITLE: {
            GtMenu *n = calloc(1, sizeof *n);
            if (!n) goto mal;
            n->m.MenuName = (BYTE *)nm->nm_Label;
            n->m.Flags = (nm->nm_Flags & NM_MENUDISABLED) ? 0 : MENUENABLED;
            n->userdata = nm->nm_UserData;
            if (m) m->NextMenu = &n->m;
            else primero = &n->m;
            m = &n->m;
            it = sub = NULL;
            break;
        }
        case NM_ITEM: {
            GtItem *n;
            if (!m || !(n = item_nuevo(nm))) goto mal;
            if (it) it->NextItem = &n->mi;
            else m->FirstItem = &n->mi;
            it = &n->mi;
            sub = NULL;
            break;
        }
        case NM_SUB: {
            GtItem *n;
            if (!it || !(n = item_nuevo(nm))) goto mal;
            if (sub) sub->NextItem = &n->mi;
            else it->SubItem = &n->mi;
            sub = &n->mi;
            break;
        }
        default: break;
        }
    }
    return primero;
mal:
    FreeMenus(primero);
    return NULL;
}

struct Menu *CreateMenus(const struct NewMenu *nm, Tag tag, ...) { (void)tag; return CreateMenusA(nm, NULL); }

/* los tamaños, con topaz 8 (los del menú, en la barra; los de las opciones, dentro de su caja; los de las
   subopciones, desde su opción) */
static LONG texto_ancho(STRPTR s)
{
    struct RastPort r;
    if (!s || s == NM_BARLABEL) return 0;
    InitRastPort(&r);
    return TextLength(&r, s, (ULONG)strlen((const char *)s));
}

#define MENU_ALTO_OPCION 10
#define MENU_ALTO_RAYA 6
#define MENU_MARCA 15                     /* el sitio de la marca de las opciones con CHECKIT */

static void items_medir(struct MenuItem *primero, LONG desde_x)
{
    struct MenuItem *it;
    LONG ancho = 0, marca = 0, tecla = 0, flecha = 0, y = 0;
    for (it = primero; it; it = it->NextItem) {
        GtItem *g = (GtItem *)it;
        LONG w = texto_ancho(g->label);
        if (w > ancho) ancho = w;
        if (it->Flags & CHECKIT) marca = MENU_MARCA;
        if (g->commkey) {
            LONG c = (it->Flags & COMMSEQ) ? COMMWIDTH + texto_ancho(g->commkey) : 16 + texto_ancho(g->commkey);
            if (c > tecla) tecla = c;
        }
        if (it->SubItem) flecha = 16;
    }
    for (it = primero; it; it = it->NextItem) {
        it->LeftEdge = (WORD)desde_x;
        it->TopEdge = (WORD)y;
        it->Width = (WORD)(marca + ancho + (tecla || flecha ? 16 + (tecla > flecha ? tecla : flecha) : 0) + 8);
        it->Height = GT_ES_RAYA((GtItem *)it) ? MENU_ALTO_RAYA : MENU_ALTO_OPCION;
        y += it->Height;
    }
    for (it = primero; it; it = it->NextItem)
        if (it->SubItem) items_medir(it->SubItem, it->Width - 12);
}

BOOL LayoutMenuItemsA(struct MenuItem *it, APTR vi, const struct TagItem *tags)
{
    (void)vi; (void)tags;
    items_medir(it, 0);
    return TRUE;
}

BOOL LayoutMenuItems(struct MenuItem *it, APTR vi, Tag tag, ...) { (void)tag; return LayoutMenuItemsA(it, vi, NULL); }

BOOL LayoutMenusA(struct Menu *m, APTR vi, const struct TagItem *tags)
{
    LONG x = 0;
    (void)vi; (void)tags;
    for (; m; m = m->NextMenu) {
        m->LeftEdge = (WORD)x;
        m->TopEdge = 0;
        m->Width = (WORD)(texto_ancho((STRPTR)m->MenuName) + 12);
        m->Height = 10;
        x += m->Width;
        items_medir(m->FirstItem, 0);
    }
    return TRUE;
}

BOOL LayoutMenus(struct Menu *m, APTR vi, Tag tag, ...) { (void)tag; return LayoutMenusA(m, vi, NULL); }

BOOL SetMenuStrip(struct Window *win, struct Menu *m)
{
    if (!win) return FALSE;
    win->MenuStrip = m;
    if (motor()->menus_pon) motor()->menus_pon(win, m);
    return TRUE;
}

BOOL ResetMenuStrip(struct Window *win, struct Menu *m) { return SetMenuStrip(win, m); }

void ClearMenuStrip(struct Window *win)
{
    if (!win) return;
    win->MenuStrip = NULL;
    if (dash_gt_motor && dash_gt_motor->menus_pon) dash_gt_motor->menus_pon(win, NULL);
}

struct MenuItem *ItemAddress(struct Menu *m, ULONG num)
{
    struct MenuItem *it;
    ULONG i;
    if (num == MENUNULL || !m) return NULL;
    for (i = 0; m && i < MENUNUM(num); i++) m = m->NextMenu;
    if (!m || ITEMNUM(num) == NOITEM) return NULL;
    for (it = m->FirstItem, i = 0; it && i < ITEMNUM(num); i++) it = it->NextItem;
    if (!it || SUBNUM(num) == NOSUB) return it;
    for (it = it->SubItem, i = 0; it && i < SUBNUM(num); i++) it = it->NextItem;
    return it;
}

static void menu_activa(struct Window *win, ULONG num, int si)
{
    struct Menu *m;
    struct MenuItem *it;
    ULONG i;
    if (!win || !(m = win->MenuStrip)) return;
    for (i = 0; m && i < MENUNUM(num); i++) m = m->NextMenu;
    if (!m) return;
    if (ITEMNUM(num) == NOITEM) {
        m->Flags = (UWORD)(si ? m->Flags | MENUENABLED : m->Flags & ~MENUENABLED);
        return;
    }
    if (!(it = ItemAddress(win->MenuStrip, num))) return;
    it->Flags = (UWORD)(si ? it->Flags | ITEMENABLED : it->Flags & ~ITEMENABLED);
}

void OnMenu(struct Window *win, ULONG num) { menu_activa(win, num, 1); }
void OffMenu(struct Window *win, ULONG num) { menu_activa(win, num, 0); }

/* una opción elegida: su marca (CHECKIT: MENUTOGGLE la da la vuelta; si no, la pone, y quita las que excluye) y el
   MENUPICK */
void dash_gt_menu_elegido(struct Window *w, UWORD code)
{
    struct MenuItem *it = code == MENUNULL || !w ? NULL : ItemAddress(w->MenuStrip, code);
    if (it) {
        if (it->Flags & CHECKIT) {
            if ((it->Flags & MENUTOGGLE) && (it->Flags & CHECKED)) it->Flags &= ~CHECKED;
            else it->Flags |= CHECKED;
            if ((it->Flags & CHECKED) && it->MutualExclude) {
                /* las de su mismo nivel cuyo número está en MutualExclude */
                struct MenuItem *o = SUBNUM(code) != NOSUB ? ItemAddress(w->MenuStrip, (code & 0x07FF) | SHIFTSUB(NOSUB))
                                                             : NULL;
                struct Menu *m = w->MenuStrip;
                ULONG i;
                if (o) o = o->SubItem;
                else {
                    for (i = 0; m && i < MENUNUM(code); i++) m = m->NextMenu;
                    o = m ? m->FirstItem : NULL;
                }
                for (i = 0; o && i < 32; o = o->NextItem, i++)
                    if (o != it && (it->MutualExclude & (1L << i))) o->Flags &= ~CHECKED;
            }
        }
        it->NextSelect = MENUNULL;
    }
    if (w) dash_gui_mensaje(w, IDCMP_MENUPICK, code, NULL);
}

static int minuscula(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* Amiga derecha y una tecla: la opción que la lleva (habilitada, y su menú también) */
int dash_gt_menu_tecla(struct Window *w, UBYTE c)
{
    struct Menu *m;
    struct MenuItem *it, *sub;
    ULONG mn, in, sn;
    if (!w || !w->MenuStrip || (w->Flags & WFLG_RMBTRAP)) return 0;
    for (m = w->MenuStrip, mn = 0; m; m = m->NextMenu, mn++) {
        if (!(m->Flags & MENUENABLED)) continue;
        for (it = m->FirstItem, in = 0; it; it = it->NextItem, in++) {
            if ((it->Flags & COMMSEQ) && (it->Flags & ITEMENABLED) && minuscula((UBYTE)it->Command) == minuscula(c)) {
                dash_gt_menu_elegido(w, (UWORD)FULLMENUNUM(mn, in, NOSUB));
                return 1;
            }
            for (sub = it->SubItem, sn = 0; sub; sub = sub->NextItem, sn++)
                if ((sub->Flags & COMMSEQ) && (sub->Flags & ITEMENABLED) && (it->Flags & ITEMENABLED) &&
                    minuscula((UBYTE)sub->Command) == minuscula(c)) {
                    dash_gt_menu_elegido(w, (UWORD)FULLMENUNUM(mn, in, sn));
                    return 1;
                }
        }
    }
    return 0;
}
