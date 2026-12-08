/* Dash en un escritorio (Dash 3.0, fase E8): el motor "amiga" de los gadgets y menús de GadTools imitados
   (amiga_motor.h). Los dibuja en el búfer de la ventana como GadTools de Workbench 3.1 (biseles de dos columnas,
   el símbolo del cycle, campos con su cursor de bloque, menús "NewLook" en blanco y negro) y lleva el ratón y el
   teclado como Intuition:
   - botón, checkbox, cycle y paleta responden al soltar dentro (GADGETUP); los mx al pulsar (GADGETDOWN);
   - el slider manda GADGETDOWN al cogerlo, MOUSEMOVE con cada nivel nuevo mientras se arrastra y GADGETUP al
     soltarlo (Code: el nivel); un clic fuera del tirador lo mueve de uno en uno;
   - un campo de texto se activa con un clic: cursor, teclas de edición, Amiga derecha + X (vaciar) y + Q (deshacer);
     Return o Tab lo acaban con GADGETUP (Tab pasa al siguiente);
   - los menús: con el botón derecho pulsado, la tira de menús sale encima de lo alto de la ventana (en el Amiga va
     en la barra de la pantalla, que aquí no se ve); al soltarlo sobre una opción, MENUPICK. Amiga derecha + la
     tecla de una opción la elige.
   Lo que pinta va en el búfer de la ventana, como en el Amiga (la foto de DASH_SHOT lo lleva); el menú abierto va
   aparte, encima (dash_gui_capa), y se quita al cerrarlo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "amiga_motor.h"
#ifdef DASH_SIN_SDL
#include "sdl_nada.h"     /* (DashOS mismo: lo que falta de la biblioteca de C; E12a C3) */
#endif

/* ---------------------------------------------------------------------------------------------------------------
   dibujo */

/* un RastPort para dibujar en la ventana sin tocar el del programa: el suyo (bitmap y capa), con topaz y JAM1 */
static void rp_de(struct Window *w, struct RastPort *r)
{
    *r = *w->RPort;
    r->Mask = 0xFF;
    r->DrawMode = JAM1;
    r->AreaPtrn = NULL;
    r->AreaPtSz = 0;
    r->LinePtrn = 0xFFFF;
    r->Flags = 0;
    SetFont(r, w->IFont);
    SetSoftStyle(r, 0, 0xFF);
}

static void caja(struct RastPort *r, LONG x0, LONG y0, LONG x1, LONG y1, ULONG pen)
{
    if (x0 > x1 || y0 > y1) return;
    SetAPen(r, pen);
    RectFill(r, x0, y0, x1, y1);
}

static void texto(struct RastPort *r, LONG x, LONG y, const UBYTE *s, LONG n, ULONG pen)
{
    if (!s || n <= 0) return;
    SetAPen(r, pen);
    SetDrMd(r, JAM1);
    Move(r, x, y + r->TxBaseline);
    Text(r, s, (ULONG)n);
}

static LONG ancho(struct RastPort *r, const UBYTE *s, LONG n) { return s && n > 0 ? TextLength(r, s, (ULONG)n) : 0; }
static LONG largo(const UBYTE *s) { return s ? (LONG)strlen((const char *)s) : 0; }

/* los bytes de s que caben en w puntos */
static LONG cabe(struct RastPort *r, const UBYTE *s, LONG n, LONG w)
{
    LONG k = n;
    while (k > 0 && ancho(r, s, k) > w) {
        k--;
        while (k > 0 && (s[k] & 0xC0) == 0x80) k--;
    }
    return k;
}

/* el punteado de lo deshabilitado (el de GadTools: un punto de cada cuatro, a tresbolillo) */
static void fantasma(struct RastPort *r, LONG x, LONG y, LONG w, LONG h, ULONG pen)
{
    LONG i, j;
    SetAPen(r, pen);
    for (j = 0; j < h; j++)
        for (i = (j & 1) * 2; i < w; i += 4) WritePixel(r, x + i, y + j);
}

/* un dibujo de ancho w (como mucho 16) y alto h: una cadena por fila, 'X' el lápiz */
static void glifo(struct RastPort *r, LONG x, LONG y, const char *const *filas, int h, ULONG pen)
{
    int i, j;
    SetAPen(r, pen);
    for (j = 0; j < h; j++)
        for (i = 0; filas[j][i]; i++)
            if (filas[j][i] == 'X') WritePixel(r, x + i, y + j);
}

static const char *const g_cycle[8] = {
    ".XXXXXX...",
    "XX....XX..",
    "XX....XX..",
    "XX..XXXXXX",
    "XX...XXXX.",
    "XX....XX..",
    "XX........",
    ".XXXXXX...",
};
static const char *const g_marca[7] = {
    "..........XX",
    ".........XX.",
    "XX......XX..",
    ".XX....XX...",
    "..XX..XX....",
    "...XXXX.....",
    "....XX......",
};
static const char *const g_amiga[8] = {
    "XXXXXXXXXXXXX",
    "XXXXXX.XXXXXX",
    "XXXXX...XXXXX",
    "XXXX..X..XXXX",
    "XXX.......XXX",
    "XX..XXXXX..XX",
    "X..XXXXXXX..X",
    "XXXXXXXXXXXXX",
};
static const char *const g_sub[5] = { "XX..XX..", ".XX..XX.", "..XX..XX", ".XX..XX.", "XX..XX.." };   /* » */
static const char *const g_arriba[4] = { "...X...", "..XXX..", ".XXXXX.", "XXXXXXX" };
static const char *const g_abajo[4] = { "XXXXXXX", ".XXXXX.", "..XXX..", "...X..." };

/* la etiqueta de un gadget (sin el carácter de subrayar, y la letra que le sigue subrayada) */
static LONG etiqueta_ancho(struct RastPort *r, GtGadget *g)
{
    const UBYTE *s = g->label, *u;
    if (!s) return 0;
    if (g->underscore && (u = (const UBYTE *)strchr((const char *)s, g->underscore)))
        return ancho(r, s, (LONG)(u - s)) + ancho(r, u + 1, largo(u + 1));
    return ancho(r, s, largo(s));
}

static void etiqueta_en(struct RastPort *r, GtGadget *g, LONG x, LONG y, ULONG pen)
{
    const UBYTE *s = g->label, *u;
    if (!s) return;
    if (g->underscore && (u = (const UBYTE *)strchr((const char *)s, g->underscore)) && u[1]) {
        LONG a = ancho(r, s, (LONG)(u - s)), n = 1;
        texto(r, x, y, s, (LONG)(u - s), pen);
        while ((u[1 + n] & 0xC0) == 0x80) n++;
        texto(r, x + a, y, u + 1, largo(u + 1), pen);
        caja(r, x + a, y + r->TxBaseline + 1, x + a + ancho(r, u + 1, n) - 1, y + r->TxBaseline + 1, pen);
    } else
        texto(r, x, y, s, largo(s), pen);
}

/* la etiqueta en su sitio (PLACETEXT_*), junto a la caja x, y, w, h del gadget */
static void etiqueta(struct RastPort *r, GtGadget *g, LONG x, LONG y, LONG w, LONG h, ULONG pen_dentro)
{
    LONG tw = etiqueta_ancho(r, g), th = r->TxHeight, tx, ty;
    ULONG pen = (g->place & NG_HIGHLABEL) ? HIGHLIGHTTEXTPEN_WB : TEXTPEN_WB;
    if (!g->label) return;
    ty = y + (h - th + 1) / 2;
    switch (g->place & (PLACETEXT_LEFT | PLACETEXT_RIGHT | PLACETEXT_ABOVE | PLACETEXT_BELOW | PLACETEXT_IN)) {
    case PLACETEXT_RIGHT: tx = x + w + INTERWIDTH; break;
    case PLACETEXT_ABOVE: tx = x + (w - tw) / 2; ty = y - th - 3; break;
    case PLACETEXT_BELOW: tx = x + (w - tw) / 2; ty = y + h + 3; break;
    case PLACETEXT_IN: tx = x + (w - tw) / 2; pen = pen_dentro; break;
    default: tx = x - tw - INTERWIDTH; break;
    }
    etiqueta_en(r, g, tx, ty, pen);
}

/* lo que ocupa un gadget (los mx: todas sus opciones) */
static LONG alto_de(GtGadget *g)
{
    if (g->kind == MX_KIND && g->nlabels > 0) return g->nlabels * (g->g.Height + g->spacing) - g->spacing;
    return g->g.Height;
}

/* el slider: el ancho del tirador y dónde empieza (desde el borde de dentro) */
static void tirador(GtGadget *g, LONG *kx, LONG *kw)
{
    LONG iw = g->g.Width - 4, n = g->max - g->min + 1, w;
    if (g->kind == SCROLLER_KIND) {
        LONG total = g->max > 0 ? g->max : 1, vis = g->visible > total ? total : g->visible;
        w = vis > 0 ? iw * vis / total : iw;
        if (w < 8) w = 8;
        if (w > iw) w = iw;
        *kw = w;
        *kx = total > vis ? (iw - w) * g->level / (total - vis) : 0;
        return;
    }
    w = n > 0 ? iw / n : iw;
    if (w < 8) w = 8;
    if (w > iw) w = iw;
    *kw = w;
    *kx = n > 1 ? (iw - w) * (g->level - g->min) / (n - 1) : 0;
}

/* un listview: cuántas líneas tiene, cuántas se ven y su ancho de lista */
#define LV_BARRA 16
#define LV_FLECHA 11
static LONG lv_total(GtGadget *g)
{
    LONG n = 0;
    struct Node *nd;
    if (!g->lvlabels) return 0;
    for (nd = g->lvlabels->lh_Head; nd && nd->ln_Succ; nd = nd->ln_Succ) n++;
    return n;
}

static LONG lv_vistas(GtGadget *g, struct RastPort *r) { return (g->g.Height - 4) / r->TxHeight; }

static void lv_ajusta(GtGadget *g, struct RastPort *r)
{
    LONG max = lv_total(g) - lv_vistas(g, r);
    if (g->lvtop > max) g->lvtop = max;
    if (g->lvtop < 0) g->lvtop = 0;
}

/* la paleta: columnas y filas, y la caja de los colores */
static void paleta_rejilla(GtGadget *g, LONG *ax, LONG *aw, LONG *cols, LONG *filas)
{
    LONG n = 1L << (g->depth < 1 ? 1 : g->depth > 8 ? 8 : g->depth), c, mejor = -1;
    LONG iw, ih;
    *ax = g->g.LeftEdge + (g->indw > 0 ? g->indw + 4 : 0);
    *aw = g->g.Width - (*ax - g->g.LeftEdge);
    iw = *aw - 4;
    ih = g->g.Height - 2;
    *cols = n;
    *filas = 1;
    for (c = 1; c <= n; c++) {
        LONG f = (n + c - 1) / c, cw = iw / c, ch = ih / f, p = cw < ch * 2 ? cw : ch * 2;
        if (cw < 2 || ch < 2) continue;
        if (p > mejor) { mejor = p; *cols = c; *filas = f; }
    }
}

static void campo_vista(GtGadget *g, struct RastPort *r);

static void dibuja(GtGadget *g)
{
    struct Window *w = g ? g->win : NULL;
    struct RastPort rp, *r = &rp;
    LONG x, y, wd, h, ty;
    if (!w || !w->RPort || g->kind == GENERIC_KIND) return;
    rp_de(w, r);
    x = g->g.LeftEdge;
    y = g->g.TopEdge;
    wd = g->g.Width;
    h = g->g.Height;
    ty = y + (h - r->TxHeight + 1) / 2;
    switch (g->kind) {
    case BUTTON_KIND:
        caja(r, x + 2, y + 1, x + wd - 3, y + h - 2, g->pulsado ? FILLPEN_WB : BACKGROUNDPEN_WB);
        dash_gt_bisel(r, x, y, wd, h, g->pulsado);
        etiqueta(r, g, x, y, wd, h, g->pulsado ? FILLTEXTPEN_WB : TEXTPEN_WB);
        break;
    case CHECKBOX_KIND:
        caja(r, x + 2, y + 1, x + wd - 3, y + h - 2, BACKGROUNDPEN_WB);
        dash_gt_bisel(r, x, y, wd, h, g->pulsado);
        if (g->g.Flags & GFLG_SELECTED) glifo(r, x + (wd - 12) / 2, y + (h - 7) / 2, g_marca, 7, TEXTPEN_WB);
        etiqueta(r, g, x, y, wd, h, TEXTPEN_WB);
        break;
    case CYCLE_KIND: {
        const UBYTE *s = g->labels && g->nlabels ? g->labels[g->active] : NULL;
        LONG n = largo(s), ax = x + 20, aw = wd - 23;
        caja(r, x + 2, y + 1, x + wd - 3, y + h - 2, g->pulsado ? FILLPEN_WB : BACKGROUNDPEN_WB);
        dash_gt_bisel(r, x, y, wd, h, g->pulsado);
        glifo(r, x + 6, y + (h - 8) / 2, g_cycle, 8, g->pulsado ? FILLTEXTPEN_WB : TEXTPEN_WB);
        caja(r, x + 18, y + 2, x + 18, y + h - 3, SHADOWPEN_WB);
        caja(r, x + 19, y + 2, x + 19, y + h - 3, SHINEPEN_WB);
        n = cabe(r, s, n, aw);
        texto(r, ax + (aw - ancho(r, s, n)) / 2, ty, s, n, g->pulsado ? FILLTEXTPEN_WB : TEXTPEN_WB);
        etiqueta(r, g, x, y, wd, h, TEXTPEN_WB);
        break;
    }
    case MX_KIND: {
        LONG i;
        for (i = 0; i < g->nlabels; i++) {
            LONG by = y + i * (h + g->spacing);
            caja(r, x + 2, by + 1, x + wd - 3, by + h - 2, BACKGROUNDPEN_WB);
            dash_gt_bisel(r, x, by, wd, h, i == g->active);
            if (i == g->active) caja(r, x + 4, by + 2, x + wd - 5, by + h - 3, FILLPEN_WB);
            texto(r, x + wd + INTERWIDTH, by + (h - r->TxHeight + 1) / 2, g->labels[i], largo(g->labels[i]), TEXTPEN_WB);
        }
        etiqueta(r, g, x, y, wd, alto_de(g), TEXTPEN_WB);
        break;
    }
    case SLIDER_KIND: case SCROLLER_KIND: {
        LONG kx, kw;
        caja(r, x + 2, y + 1, x + wd - 3, y + h - 2, BACKGROUNDPEN_WB);
        dash_gt_bisel(r, x, y, wd, h, 0);
        tirador(g, &kx, &kw);
        caja(r, x + 2 + kx + 2, y + 2, x + 2 + kx + kw - 3, y + h - 3, g->pulsado ? FILLPEN_WB : BACKGROUNDPEN_WB);
        dash_gt_bisel(r, x + 2 + kx, y + 1, kw, h - 2, 0);
        if (g->kind == SLIDER_KIND && g->levelfmt[0]) {
            char b[64];
            LONG lx = x + wd + INTERWIDTH, n, aw;
            snprintf(b, sizeof b, g->levelfmt, (long)g->level);
            n = largo((const UBYTE *)b);
            aw = (g->maxlevellen > n ? g->maxlevellen : n) * r->TxWidth;
            caja(r, lx, ty, lx + aw - 1, ty + r->TxHeight - 1, BACKGROUNDPEN_WB);
            texto(r, lx, ty, (const UBYTE *)b, n, TEXTPEN_WB);
        }
        etiqueta(r, g, x, y, wd, h, TEXTPEN_WB);
        break;
    }
    case STRING_KIND: case INTEGER_KIND:
        dash_gt_bisel(r, x, y, wd, h, 0);
        dash_gt_bisel(r, x + 2, y + 1, wd - 4, h - 2, 1);
        caja(r, x + 4, y + 2, x + wd - 5, y + h - 3, BACKGROUNDPEN_WB);
        campo_vista(g, r);
        etiqueta(r, g, x, y, wd, h, TEXTPEN_WB);
        break;
    case TEXT_KIND: case NUMBER_KIND: {
        char b[24];
        const UBYTE *s = g->text;
        LONG n, tx = x + (g->border ? 6 : 0), aw = wd - (g->border ? 12 : 0);
        if (g->kind == NUMBER_KIND) {
            snprintf(b, sizeof b, "%ld", (long)g->number);
            s = (const UBYTE *)b;
        }
        if (g->border) {
            caja(r, x + 2, y + 1, x + wd - 3, y + h - 2, BACKGROUNDPEN_WB);
            dash_gt_bisel(r, x, y, wd, h, 1);
        } else
            caja(r, x, y, x + wd - 1, y + h - 1, BACKGROUNDPEN_WB);
        n = cabe(r, s, largo(s), aw);
        texto(r, tx, ty, s, n, TEXTPEN_WB);
        etiqueta(r, g, x, y, wd, h, TEXTPEN_WB);
        break;
    }
    case PALETTE_KIND: {
        LONG ax, aw, cols, filas, i, n = 1L << (g->depth < 1 ? 1 : g->depth > 8 ? 8 : g->depth), cw, ch;
        paleta_rejilla(g, &ax, &aw, &cols, &filas);
        if (g->indw > 0) {
            dash_gt_bisel(r, x, y, g->indw, h, 1);
            caja(r, x + 2, y + 1, x + g->indw - 3, y + h - 2, (ULONG)g->color);
        }
        dash_gt_bisel(r, ax, y, aw, h, 0);
        cw = (aw - 4) / cols;
        ch = (h - 2) / filas;
        caja(r, ax + 2, y + 1, ax + aw - 3, y + h - 2, BACKGROUNDPEN_WB);
        for (i = 0; i < n; i++) {
            LONG cx = ax + 2 + (i % cols) * cw, cy = y + 1 + (i / cols) * ch;
            if (i == g->color) {
                caja(r, cx, cy, cx + cw - 1, cy + ch - 1, SHADOWPEN_WB);
                caja(r, cx + 1, cy + 1, cx + cw - 2, cy + ch - 2, SHINEPEN_WB);
                caja(r, cx + 2, cy + 2, cx + cw - 3, cy + ch - 3, (ULONG)i);
            } else
                caja(r, cx + 1, cy + 1, cx + cw - 2, cy + ch - 2, (ULONG)i);
        }
        etiqueta(r, g, x, y, wd, h, TEXTPEN_WB);
        break;
    }
    case LISTVIEW_KIND: {
        LONG lw = wd - LV_BARRA, sx = x + lw, vis, total, i, th = r->TxHeight, ph = h - 2 * LV_FLECHA;
        struct Node *nd = NULL;
        lv_ajusta(g, r);
        vis = lv_vistas(g, r);
        total = lv_total(g);
        caja(r, x + 2, y + 1, x + lw - 3, y + h - 2, BACKGROUNDPEN_WB);
        dash_gt_bisel(r, x, y, lw, h, g->readonly);
        if (g->lvlabels) for (nd = g->lvlabels->lh_Head, i = 0; nd && nd->ln_Succ && i < g->lvtop; i++) nd = nd->ln_Succ;
        for (i = 0; i < vis && nd && nd->ln_Succ; i++, nd = nd->ln_Succ) {
            LONG ry = y + 2 + i * th, n = largo((const UBYTE *)nd->ln_Name);
            ULONG pen = TEXTPEN_WB;
            if (g->showsel && g->lvtop + i == g->lvsel) {
                caja(r, x + 4, ry, x + lw - 5, ry + th - 1, FILLPEN_WB);
                pen = FILLTEXTPEN_WB;
            }
            n = cabe(r, (const UBYTE *)nd->ln_Name, n, lw - 12);
            texto(r, x + 6, ry, (const UBYTE *)nd->ln_Name, n, pen);
        }
        /* la barra: el tirador y las dos flechas */
        if (ph < 8) ph = h;
        caja(r, sx + 2, y + 1, sx + LV_BARRA - 3, y + ph - 2, BACKGROUNDPEN_WB);
        dash_gt_bisel(r, sx, y, LV_BARRA, ph, 0);
        {
            LONG ih = ph - 2, kh = total > vis && total > 0 ? ih * vis / total : ih, ky;
            if (kh < 6) kh = 6;
            if (kh > ih) kh = ih;
            ky = total > vis ? (ih - kh) * g->lvtop / (total - vis) : 0;
            dash_gt_bisel(r, sx + 2, y + 1 + ky, LV_BARRA - 4, kh, 0);
        }
        if (ph < h) {
            LONG ay = y + ph, k;
            for (k = 0; k < 2; k++, ay += LV_FLECHA) {
                caja(r, sx + 2, ay + 1, sx + LV_BARRA - 3, ay + LV_FLECHA - 2, BACKGROUNDPEN_WB);
                dash_gt_bisel(r, sx, ay, LV_BARRA, LV_FLECHA, 0);
                glifo(r, sx + (LV_BARRA - 7) / 2, ay + (LV_FLECHA - 4) / 2, k ? g_abajo : g_arriba, 4, TEXTPEN_WB);
            }
        }
        etiqueta(r, g, x, y, wd, h, TEXTPEN_WB);
        break;
    }
    }
    if (g->g.Flags & GFLG_DISABLED) fantasma(r, x, y, wd, alto_de(g), TEXTPEN_WB);
}

/* ---------------------------------------------------------------------------------------------------------------
   los campos de texto (STRING_KIND, INTEGER_KIND) */
static GtGadget *campo;                /* el activo (con su cursor), o NULL */

static LONG campo_x(GtGadget *g) { return g->g.LeftEdge + 6; }
static LONG campo_ancho(GtGadget *g) { return g->g.Width - 12; }

/* el texto visible desde DispPos, con el cursor a la vista */
static void campo_vista(GtGadget *g, struct RastPort *r)
{
    UBYTE *b = g->buf;
    LONG n = g->si.NumChars, pos = g->si.BufferPos, d = g->si.DispPos, aw = campo_ancho(g), tx = campo_x(g),
         ty = g->g.TopEdge + (g->g.Height - r->TxHeight + 1) / 2, k;
    if (!b) return;
    if (pos > n) pos = n;
    if (d > pos) d = pos;
    while (d < pos && ancho(r, b + d, pos - d) + r->TxWidth > aw) {
        d++;
        while (d < pos && (b[d] & 0xC0) == 0x80) d++;
    }
    g->si.DispPos = (WORD)d;
    k = cabe(r, b + d, n - d, aw);
    texto(r, tx, ty, b + d, k, TEXTPEN_WB);
    if (g->g.Flags & GFLG_SELECTED) {
        LONG cx = tx + ancho(r, b + d, pos - d), cn = 0;
        if (pos < n) for (cn = 1; pos + cn < n && (b[pos + cn] & 0xC0) == 0x80; cn++) ;
        caja(r, cx, ty, cx + r->TxWidth - 1, ty + r->TxHeight - 1, FILLPEN_WB);
        if (cn) texto(r, cx, ty, b + pos, cn, FILLTEXTPEN_WB);
    }
}

static void campo_suelta(GtGadget *g, int fin)
{
    if (!g) return;
    g->g.Flags &= ~GFLG_SELECTED;
    if (campo == g) campo = NULL;
    dash_gt_string_fin(g);
    dibuja(g);
    if (fin) dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)(fin == 9 ? 9 : 0));
}

static void campo_coge(GtGadget *g)
{
    if (campo == g) return;
    if (campo) campo_suelta(campo, 0);
    campo = g;
    g->g.Flags |= GFLG_SELECTED;
    if (g->undo && g->buf) memcpy(g->undo, g->buf, (size_t)g->si.NumChars + 1);
    g->si.UndoPos = g->si.BufferPos;
}

/* el siguiente campo de la ventana con GFLG_TABCYCLE (atrás: el anterior) */
static GtGadget *campo_siguiente(GtGadget *g, int atras)
{
    struct Gadget *gad;
    GtGadget *prev = NULL, *primero = NULL, *ultimo = NULL;
    int visto = 0;
    if (!g->win) return NULL;
    for (gad = g->win->FirstGadget; gad; gad = gad->NextGadget) {
        GtGadget *o = dash_gt_de(gad);
        if (!o || (o->kind != STRING_KIND && o->kind != INTEGER_KIND) || !(o->g.Flags & GFLG_TABCYCLE) ||
            (o->g.Flags & GFLG_DISABLED)) continue;
        if (!primero) primero = o;
        if (o == g) {
            if (atras) return prev ? prev : NULL;
            visto = 1;
        } else if (visto && !atras) return o;
        prev = o;
        ultimo = o;
    }
    if (atras) return ultimo != g ? ultimo : NULL;
    return primero != g ? primero : NULL;
}

static LONG atras_uno(const UBYTE *b, LONG p)
{
    if (p > 0) p--;
    while (p > 0 && (b[p] & 0xC0) == 0x80) p--;
    return p;
}

static LONG adelante_uno(const UBYTE *b, LONG p, LONG n)
{
    if (p < n) p++;
    while (p < n && (b[p] & 0xC0) == 0x80) p++;
    return p;
}

static void campo_tecla(GtGadget *g, int raw, UWORD qual)
{
    UBYTE *b = g->buf;
    LONG n = g->si.NumChars, p = g->si.BufferPos, max = g->si.MaxChars - 1;
    int may = (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0;
    if (p > n) p = n;
    if (qual & IEQUALIFIER_RCOMMAND) {
        if (raw == 0x32) { n = p = 0; b[0] = 0; }                                   /* X: vaciar */
        else if (raw == 0x10 && g->undo) {                                         /* Q: deshacer */
            memcpy(b, g->undo, (size_t)max + 1);
            b[max] = 0;
            n = largo(b);
            p = g->si.UndoPos < n ? g->si.UndoPos : n;
        } else
            return;
    } else switch (raw) {
    case 0x41:                                                                     /* retroceso */
        if (may) { memmove(b, b + p, (size_t)(n - p + 1)); n -= p; p = 0; }
        else if (p > 0) { LONG q = atras_uno(b, p); memmove(b + q, b + p, (size_t)(n - p + 1)); n -= p - q; p = q; }
        break;
    case 0x46:                                                                     /* Supr */
        if (may) { b[p] = 0; n = p; }
        else if (p < n) { LONG q = adelante_uno(b, p, n); memmove(b + p, b + q, (size_t)(n - q + 1)); n -= q - p; }
        break;
    case 0x4F: p = may ? 0 : atras_uno(b, p); break;                              /* izquierda */
    case 0x4E: p = may ? n : adelante_uno(b, p, n); break;                         /* derecha */
    case 0x70: p = 0; break;                                                      /* Inicio */
    case 0x71: p = n; break;                                                      /* Fin */
    default: {
        struct InputEvent ie;
        UBYTE t[8];
        LONG k, i;
        memset(&ie, 0, sizeof ie);
        ie.ie_Class = IECLASS_RAWKEY;
        ie.ie_Code = (UWORD)raw;
        ie.ie_Qualifier = qual;
        k = MapRawKey(&ie, (STRPTR)t, sizeof t, NULL);
        if (k <= 0 || t[0] < 0x20 || t[0] == 0x7F) return;
        if (g->kind == INTEGER_KIND)
            for (i = 0; i < k; i++)
                if (!((t[i] >= '0' && t[i] <= '9') || (t[i] == '-' && p == 0))) return;
        if (n + k > max) return;
        memmove(b + p + k, b + p, (size_t)(n - p + 1));
        memcpy(b + p, t, (size_t)k);
        n += k;
        p += k;
        break;
    }
    }
    g->si.NumChars = (WORD)n;
    g->si.BufferPos = (WORD)p;
    dibuja(g);
}

/* ---------------------------------------------------------------------------------------------------------------
   el ratón en los gadgets */
static struct {
    GtGadget *g;                   /* el que tiene cogido el botón izquierdo */
    LONG fila;                     /* LISTVIEW_KIND: la línea pulsada (-1: ninguna); -2: arrastrando el tirador */
    int tragar;                    /* el botón se pulsó en un gadget: soltarlo no es del programa */
} raton = { NULL, -1, 0 };

static void raton_xy(struct Window *w, LONG *x, LONG *y)
{
    if (w->Flags & WFLG_GIMMEZEROZERO) { *x = w->GZZMouseX; *y = w->GZZMouseY; }
    else { *x = w->MouseX; *y = w->MouseY; }
}

static int dentro(GtGadget *g, LONG x, LONG y)
{
    return x >= g->g.LeftEdge && x < g->g.LeftEdge + g->g.Width && y >= g->g.TopEdge && y < g->g.TopEdge + alto_de(g);
}

static GtGadget *bajo(struct Window *w, LONG x, LONG y)
{
    struct Gadget *gad;
    for (gad = w->FirstGadget; gad; gad = gad->NextGadget) {
        GtGadget *g = dash_gt_de(gad);
        if (!g || g->kind == GENERIC_KIND || g->kind == TEXT_KIND || g->kind == NUMBER_KIND ||
            (g->g.Flags & GFLG_DISABLED)) continue;
        if (dentro(g, x, y)) return g;
    }
    return NULL;
}

static LONG nivel_de(GtGadget *g, LONG x)
{
    LONG kx, kw, iw = g->g.Width - 4, pos;
    tirador(g, &kx, &kw);
    pos = x - (g->g.LeftEdge + 2) - raton.fila;            /* (raton.fila: dónde se cogió, en el tirador) */
    if (iw <= kw) return g->kind == SCROLLER_KIND ? 0 : g->min;
    if (g->kind == SCROLLER_KIND) {
        LONG total = g->max > 0 ? g->max : 1, vis = g->visible > total ? total : g->visible;
        return total > vis ? entre_l((pos * (total - vis) + (iw - kw) / 2) / (iw - kw), 0, total - vis) : 0;
    }
    return entre_l(g->min + (pos * (g->max - g->min) + (iw - kw) / 2) / (iw - kw), g->min, g->max);
}

static int lv_barra(GtGadget *g, struct RastPort *r, LONG x, LONG y, int arrastre)
{
    LONG lw = g->g.Width - LV_BARRA, sx = g->g.LeftEdge + lw, ph = g->g.Height - 2 * LV_FLECHA, vis = lv_vistas(g, r),
         total = lv_total(g), ih, kh, ky, ry = y - g->g.TopEdge;
    if (ph < 8) ph = g->g.Height;
    ih = ph - 2;
    kh = total > vis && total > 0 ? ih * vis / total : ih;
    if (kh < 6) kh = 6;
    if (kh > ih) kh = ih;
    ky = total > vis ? (ih - kh) * g->lvtop / (total - vis) : 0;
    if (arrastre) {
        g->lvtop = ih > kh && total > vis ? ((ry - 1 - raton.g->agarre) * (total - vis) + (ih - kh) / 2) / (ih - kh) : 0;
        return 1;
    }
    if (x < sx) return 0;
    if (ry >= ph) g->lvtop += ry < ph + LV_FLECHA ? -1 : 1;                        /* las flechas */
    else if (ry - 1 < ky) g->lvtop -= vis;
    else if (ry - 1 >= ky + kh) g->lvtop += vis;
    else { g->agarre = ry - 1 - ky; raton.fila = -2; }
    return 1;
}

static int gt_boton(struct Window *w, int abajo)
{
    LONG x, y;
    GtGadget *g;
    raton_xy(w, &x, &y);
    if (abajo) {
        g = bajo(w, x, y);
        if (campo && campo != g) campo_suelta(campo, 0);
        raton.tragar = g != NULL;
        if (!g) return 0;
        raton.g = NULL;
        raton.fila = -1;
        switch (g->kind) {
        case BUTTON_KIND: case CHECKBOX_KIND: case CYCLE_KIND: case PALETTE_KIND:
            raton.g = g;
            g->pulsado = 1;
            dibuja(g);
            break;
        case MX_KIND: {
            LONG i = (y - g->g.TopEdge) / (g->g.Height + g->spacing);
            if (i >= g->nlabels) i = g->nlabels - 1;
            if (i < 0) break;
            g->active = i;
            dibuja(g);
            dash_gt_avisa(g, IDCMP_GADGETDOWN, (UWORD)i);
            break;
        }
        case SLIDER_KIND: case SCROLLER_KIND: {
            LONG kx, kw, px = x - (g->g.LeftEdge + 2);
            tirador(g, &kx, &kw);
            raton.g = g;
            if (px >= kx && px < kx + kw) {
                raton.fila = px - kx;
                g->pulsado = 1;
            } else {
                raton.fila = -1;
                if (g->kind == SLIDER_KIND) g->level = entre_l(g->level + (px < kx ? -1 : 1), g->min, g->max);
                else g->level = entre_l(g->level + (px < kx ? -g->visible : g->visible), 0,
                                        g->max > g->visible ? g->max - g->visible : 0);
            }
            dibuja(g);
            if (g->g.Activation & GACT_IMMEDIATE) dash_gt_avisa(g, IDCMP_GADGETDOWN, (UWORD)g->level);
            if (raton.fila < 0 && !(g->g.Activation & (GACT_IMMEDIATE | GACT_RELVERIFY)))
                dash_gt_avisa(g, IDCMP_MOUSEMOVE, (UWORD)g->level);       /* (un paso, sin más mensajes que este) */
            break;
        }
        case STRING_KIND: case INTEGER_KIND: {
            struct RastPort rp;
            LONG d, p, n = g->si.NumChars;
            campo_coge(g);
            rp_de(w, &rp);
            d = g->si.DispPos;
            p = d + cabe(&rp, g->buf + d, n - d, x - campo_x(g) + rp.TxWidth / 2);
            g->si.BufferPos = (WORD)(p > n ? n : p);
            dibuja(g);
            break;
        }
        case LISTVIEW_KIND: {
            struct RastPort rp;
            rp_de(w, &rp);
            raton.g = g;
            raton.fila = -1;
            if (lv_barra(g, &rp, x, y, 0)) { lv_ajusta(g, &rp); dibuja(g); break; }
            {
                LONG f = (y - g->g.TopEdge - 2) / rp.TxHeight, i = g->lvtop + f;
                if (f >= 0 && f < lv_vistas(g, &rp) && i < lv_total(g)) {
                    raton.fila = i;
                    if (!g->readonly) g->lvsel = i;
                    dibuja(g);
                    dash_gt_avisa(g, IDCMP_GADGETDOWN, (UWORD)i);
                }
            }
            break;
        }
        }
        return 1;
    }
    if (!(g = raton.g)) {
        int t = raton.tragar;
        raton.tragar = 0;
        return t;
    }
    raton.g = NULL;
    raton.tragar = 0;
    switch (g->kind) {
    case BUTTON_KIND:
        g->pulsado = 0;
        dibuja(g);
        if (dentro(g, x, y)) dash_gt_avisa(g, IDCMP_GADGETUP, 0);
        break;
    case CHECKBOX_KIND:
        g->pulsado = 0;
        if (dentro(g, x, y)) g->g.Flags ^= GFLG_SELECTED;
        dibuja(g);
        if (dentro(g, x, y)) dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)((g->g.Flags & GFLG_SELECTED) != 0));
        break;
    case CYCLE_KIND:
        g->pulsado = 0;
        if (dentro(g, x, y) && g->nlabels > 0) {
            int atras = (PeekQualifier() & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0;
            g->active = (g->active + (atras ? g->nlabels - 1 : 1)) % g->nlabels;
            dibuja(g);
            dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)g->active);
        } else
            dibuja(g);
        break;
    case PALETTE_KIND: {
        LONG ax, aw, cols, filas, cw, ch, c, f;
        g->pulsado = 0;
        paleta_rejilla(g, &ax, &aw, &cols, &filas);
        cw = (aw - 4) / cols;
        ch = (g->g.Height - 2) / filas;
        c = cw > 0 ? (x - ax - 2) / cw : -1;
        f = ch > 0 ? (y - g->g.TopEdge - 1) / ch : -1;
        if (dentro(g, x, y) && x >= ax + 2 && c >= 0 && c < cols && f >= 0 && f < filas &&
            f * cols + c < (1L << (g->depth < 1 ? 1 : g->depth > 8 ? 8 : g->depth))) {
            g->color = f * cols + c;
            dibuja(g);
            dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)g->color);
        } else
            dibuja(g);
        break;
    }
    case SLIDER_KIND: case SCROLLER_KIND:
        g->pulsado = 0;
        dibuja(g);
        if (g->g.Activation & GACT_RELVERIFY) dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)g->level);
        break;
    case LISTVIEW_KIND:
        if (raton.fila >= 0) dash_gt_avisa(g, IDCMP_GADGETUP, (UWORD)raton.fila);
        break;
    }
    raton.fila = -1;
    return 1;
}

static int gt_mueve(struct Window *w)
{
    LONG x, y;
    GtGadget *g = raton.g;
    if (!g || g->win != w) return 0;
    raton_xy(w, &x, &y);
    switch (g->kind) {
    case BUTTON_KIND: case CYCLE_KIND: case CHECKBOX_KIND: {
        BOOL p = dentro(g, x, y);
        if (p != g->pulsado) { g->pulsado = p; dibuja(g); }
        break;
    }
    case SLIDER_KIND: case SCROLLER_KIND:
        if (raton.fila >= 0) {
            LONG n = nivel_de(g, x);
            if (n != g->level) {
                g->level = n;
                dibuja(g);
                dash_gt_avisa(g, IDCMP_MOUSEMOVE, (UWORD)n);
            }
        }
        break;
    case LISTVIEW_KIND:
        if (raton.fila == -2) {
            struct RastPort rp;
            LONG antes = g->lvtop;
            rp_de(w, &rp);
            lv_barra(g, &rp, x, y, 1);
            lv_ajusta(g, &rp);
            if (g->lvtop != antes) dibuja(g);
        }
        break;
    }
    return 1;
}

/* ---------------------------------------------------------------------------------------------------------------
   los menús */
#define BARRA_ALTO 11
static struct {
    struct Window *w;              /* la ventana con la tira abierta, o NULL */
    struct BitMap *bm;             /* lo que se pinta encima (del tamaño del interior) */
    LONG bw, bh;
    struct Menu *m; LONG mn;       /* el menú abierto */
    struct MenuItem *it; LONG in;  /* la opción bajo el puntero */
    struct MenuItem *padre; LONG pn;   /* la opción con su submenú abierto */
    struct MenuItem *sub; LONG sn;     /* la subopción bajo el puntero */
} mn;

/* la caja de unas opciones: x, y (la de la primera, menos el margen), ancho y alto */
static void caja_opciones(struct MenuItem *primero, LONG x, LONG y, struct Rectangle *c)
{
    struct MenuItem *it;
    LONG w = 0, h = 0;
    for (it = primero; it; it = it->NextItem) {
        if (it->Width > w) w = it->Width;
        if (it->TopEdge + it->Height > h) h = it->TopEdge + it->Height;
    }
    w += 8;
    h += 4;
    if (x + w > mn.bw) x = mn.bw - w;
    if (x < 0) x = 0;
    c->MinX = (WORD)x;
    c->MinY = (WORD)y;
    c->MaxX = (WORD)(x + w - 1);
    c->MaxY = (WORD)(y + h - 1);
}

static void caja_menu(struct Rectangle *c) { caja_opciones(mn.m->FirstItem, 4 + mn.m->LeftEdge, BARRA_ALTO - 1, c); }

static void caja_sub(struct Rectangle *c)
{
    struct Rectangle p;
    caja_menu(&p);
    caja_opciones(mn.padre->SubItem, p.MinX + 4 + mn.padre->Width - 12, p.MinY + 2 + mn.padre->TopEdge - 2, c);
}

static int en(const struct Rectangle *c, LONG x, LONG y) { return x >= c->MinX && x <= c->MaxX && y >= c->MinY && y <= c->MaxY; }

static int habilitada(struct MenuItem *it) { return it && (it->Flags & ITEMENABLED) && !GT_ES_RAYA((GtItem *)it); }

static void opciones_pinta(struct RastPort *r, struct MenuItem *primero, const struct Rectangle *c,
                           struct MenuItem *luz, int menu_ok)
{
    struct MenuItem *it;
    LONG marca = 0, base = primero->LeftEdge;      /* (las subopciones cuentan desde su opción: base) */
    for (it = primero; it; it = it->NextItem) {
        if (it->Flags & CHECKIT) marca = 15;
        if (it->LeftEdge < base) base = it->LeftEdge;
    }
    caja(r, c->MinX, c->MinY, c->MaxX, c->MaxY, BARDETAILPEN_WB);
    caja(r, c->MinX + 1, c->MinY + 1, c->MaxX - 1, c->MaxY - 1, BARBLOCKPEN_WB);
    for (it = primero; it; it = it->NextItem) {
        GtItem *g = (GtItem *)it;
        LONG ix = c->MinX + 4 + it->LeftEdge - base, iy = c->MinY + 2 + it->TopEdge, iw = c->MaxX - 3 - ix, ih = it->Height;
        ULONG pen = BARDETAILPEN_WB;
        int ok = menu_ok && (it->Flags & ITEMENABLED);
        if (GT_ES_RAYA(g)) {
            LONG k;
            SetAPen(r, BARDETAILPEN_WB);
            for (k = ix; k < ix + iw; k += 2) { WritePixel(r, k, iy + 2); WritePixel(r, k + 1, iy + 3); }
            continue;
        }
        if (it == luz && ok) {
            caja(r, ix - 2, iy, ix + iw + 1, iy + ih - 1, BARDETAILPEN_WB);
            pen = BARBLOCKPEN_WB;
        }
        if ((it->Flags & CHECKIT) && (it->Flags & CHECKED)) glifo(r, ix, iy + 1, g_marca, 7, pen);
        texto(r, ix + marca, iy + 1, g->label, largo(g->label), pen);
        if (it->SubItem)
            glifo(r, ix + iw - 9, iy + 2, g_sub, 5, pen);
        else if (g->commkey) {
            LONG cw = ancho(r, g->commkey, largo(g->commkey)), cx = ix + iw - 2 - cw;
            texto(r, cx, iy + 1, g->commkey, largo(g->commkey), pen);
            if (it->Flags & COMMSEQ) glifo(r, cx - 16, iy + 1, g_amiga, 8, pen);
        }
        if (!ok) fantasma(r, ix - 2, iy, iw + 4, ih, BARBLOCKPEN_WB);
    }
}

static void menu_pinta(void)
{
    struct RastPort rp, *r = &rp;
    struct Rectangle z[3];
    struct Menu *m;
    int n = 0;
    if (!mn.w || !mn.bm) return;
    InitRastPort(r);
    r->BitMap = mn.bm;
    SetFont(r, mn.w->IFont);
    caja(r, 0, 0, mn.bw - 1, BARRA_ALTO - 2, BARBLOCKPEN_WB);
    caja(r, 0, BARRA_ALTO - 1, mn.bw - 1, BARRA_ALTO - 1, BARTRIMPEN_WB);
    for (m = mn.w->MenuStrip; m; m = m->NextMenu) {
        LONG tx = 4 + m->LeftEdge;
        ULONG pen = BARDETAILPEN_WB;
        if (m == mn.m) {
            caja(r, tx, 0, tx + m->Width - 1, BARRA_ALTO - 2, BARDETAILPEN_WB);
            pen = BARBLOCKPEN_WB;
        }
        texto(r, tx + 6, 1, (const UBYTE *)m->MenuName, largo((const UBYTE *)m->MenuName), pen);
        if (!(m->Flags & MENUENABLED)) fantasma(r, tx, 0, m->Width, BARRA_ALTO - 1, BARBLOCKPEN_WB);
    }
    z[n].MinX = 0; z[n].MinY = 0; z[n].MaxX = (WORD)(mn.bw - 1); z[n].MaxY = BARRA_ALTO - 1;
    n++;
    if (mn.m && mn.m->FirstItem) {
        caja_menu(&z[n]);
        opciones_pinta(r, mn.m->FirstItem, &z[n], mn.padre ? mn.padre : mn.it, (mn.m->Flags & MENUENABLED) != 0);
        n++;
        if (mn.padre && mn.padre->SubItem) {
            caja_sub(&z[n]);
            opciones_pinta(r, mn.padre->SubItem, &z[n], mn.sub,
                           (mn.m->Flags & MENUENABLED) && (mn.padre->Flags & ITEMENABLED));
            n++;
        }
    }
    dash_gui_capa(mn.w, mn.bm, z, n);
}

/* lo que hay bajo el puntero */
static void menu_sigue(void)
{
    struct Window *w = mn.w;
    LONG x = w->GZZMouseX, y = w->GZZMouseY, i;
    struct Menu *m;
    struct MenuItem *it;
    struct Rectangle c;
    struct Menu *am = mn.m;
    struct MenuItem *ait = mn.it, *apadre = mn.padre, *asub = mn.sub;
    if (y >= 0 && y < BARRA_ALTO) {
        for (m = w->MenuStrip, i = 0; m; m = m->NextMenu, i++)
            if (x >= 4 + m->LeftEdge && x < 4 + m->LeftEdge + m->Width) {
                if (m != mn.m) { mn.m = m; mn.mn = i; mn.padre = NULL; }
                break;
            }
        mn.it = NULL;
        mn.sub = NULL;
    } else if (mn.m) {
        mn.sub = NULL;
        if (mn.padre) {
            caja_sub(&c);
            if (en(&c, x, y)) {
                for (it = mn.padre->SubItem, i = 0; it; it = it->NextItem, i++)
                    if (y >= c.MinY + 2 + it->TopEdge && y < c.MinY + 2 + it->TopEdge + it->Height) {
                        mn.sub = habilitada(it) ? it : NULL;
                        mn.sn = i;
                        break;
                    }
                goto pinta;
            }
        }
        caja_menu(&c);
        mn.it = NULL;
        if (en(&c, x, y)) {
            for (it = mn.m->FirstItem, i = 0; it; it = it->NextItem, i++)
                if (y >= c.MinY + 2 + it->TopEdge && y < c.MinY + 2 + it->TopEdge + it->Height) {
                    if (habilitada(it)) { mn.it = it; mn.in = i; }
                    break;
                }
            mn.padre = mn.it && mn.it->SubItem ? mn.it : NULL;
            if (mn.padre) mn.pn = mn.in;
        }
    }
pinta:
    if (am != mn.m || ait != mn.it || apadre != mn.padre || asub != mn.sub) menu_pinta();
}

static void menu_cierra(int elegir)
{
    struct Window *w = mn.w;
    UWORD code = MENUNULL;
    if (!w) return;
    if (mn.m && (mn.m->Flags & MENUENABLED)) {
        if (mn.padre && mn.sub && (mn.padre->Flags & ITEMENABLED)) code = (UWORD)FULLMENUNUM(mn.mn, mn.pn, mn.sn);
        else if (mn.it && !mn.it->SubItem) code = (UWORD)FULLMENUNUM(mn.mn, mn.in, NOSUB);
    }
    dash_gui_capa(w, NULL, NULL, 0);
    if (mn.bm) FreeBitMap(mn.bm);
    memset(&mn, 0, sizeof mn);
    w->Flags &= ~WFLG_MENUSTATE;
    if (elegir) dash_gt_menu_elegido(w, code);
}

static void menu_abre(struct Window *w)
{
    if (mn.w) menu_cierra(0);
    mn.bw = w->GZZWidth;
    mn.bh = w->GZZHeight;
    if (mn.bw < 1 || mn.bh < 1 || !(mn.bm = dash_gui_bitmap(mn.bw, mn.bh))) return;
    mn.w = w;
    w->Flags |= WFLG_MENUSTATE;
    menu_pinta();
    menu_sigue();
}

/* ---------------------------------------------------------------------------------------------------------------
   la tabla del motor */
static void m_gadget_quita(GtGadget *g)
{
    if (raton.g == g) raton.g = NULL;
    if (campo == g) campo = NULL;
}

static void m_menus_pon(struct Window *w, struct Menu *m)
{
    (void)m;
    if (mn.w == w) menu_cierra(0);
}

static int m_boton(struct Window *w, int b, int abajo)
{
    if (b == 3) {
        if (!w->MenuStrip || (w->Flags & WFLG_RMBTRAP)) return mn.w == w;
        if (abajo) menu_abre(w);
        else if (mn.w == w) menu_cierra(1);
        else return 0;
        return 1;
    }
    if (mn.w) return 1;                          /* (con la tira abierta, los otros botones no hacen nada) */
    if (b != 1) return 0;
    return gt_boton(w, abajo);
}

static int m_mueve(struct Window *w)
{
    if (mn.w) {
        if (mn.w == w) menu_sigue();
        return 1;
    }
    return gt_mueve(w);
}

static int m_tecla(struct Window *w, int raw, int abajo, UWORD qual)
{
    if (mn.w) return 1;
    raw &= 0x7F;
    if (abajo && (qual & IEQUALIFIER_RCOMMAND) && raw < 0x40) {
        struct InputEvent ie;
        UBYTE t[8];
        memset(&ie, 0, sizeof ie);
        ie.ie_Class = IECLASS_RAWKEY;
        ie.ie_Code = (UWORD)raw;
        if (MapRawKey(&ie, (STRPTR)t, sizeof t, NULL) == 1 && dash_gt_menu_tecla(w, t[0])) return 1;
    }
    if (!campo || campo->win != w) return 0;
    if (raw >= 0x60 && raw <= 0x67) return 0;    /* (las de mayúsculas, Ctrl, Alt y Amiga: también para el programa) */
    if (!abajo) return 1;
    if (raw == 0x44 || raw == 0x43) { campo_suelta(campo, 13); return 1; }
    if (raw == 0x42) {
        GtGadget *g = campo, *o = campo_siguiente(g, (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0);
        campo_suelta(g, 9);
        if (o && o->win == w) {
            campo_coge(o);
            o->si.BufferPos = o->si.NumChars;
            dibuja(o);
        }
        return 1;
    }
    if (raw == 0x45) { campo_suelta(campo, 0); return 1; }
    campo_tecla(campo, raw, qual);
    return 1;
}

static void m_ventana_cierra(struct Window *w)
{
    if (mn.w == w) menu_cierra(0);
    if (raton.g && raton.g->win == w) raton.g = NULL;
    if (campo && campo->win == w) campo = NULL;
    dash_gt_ventana_fuera(w);
}

const struct DashGtMotor dash_gt_motor_amiga = {
    "amiga",
    NULL,                    /* gadget_pon: se ve con RefreshGList / GT_RefreshWindow, como en el Amiga */
    m_gadget_quita,
    dibuja,
    m_menus_pon,
    m_boton,
    m_mueve,
    m_tecla,
    m_ventana_cierra,
};
