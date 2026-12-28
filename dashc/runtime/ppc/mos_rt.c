/* Runtime de Dash en MorphOS (docs/PPC_LOOP.md): lo que cambia sobre ppc_rt.c. adaptar.py pone cada función en el sitio de
   la que se llama igual (en ppc_rt.c o en el C del runtime). */

/* Picasso96 no está en MorphOS: cybergraphics.library hace lo mismo, y es la que usa el runtime si falta la otra */
static ULONG _dash_p96_read(struct RastPort *rp, LONG x, LONG y) { (void)rp; (void)x; (void)y; return 0; }

static void _dash_p96_write(struct RastPort *rp, LONG x, LONG y, ULONG argb) { (void)rp; (void)x; (void)y; (void)argb; }

static void _dash_p96_pixel_array(LONG lvo, struct _DashRenderInfo *ri, LONG sx, LONG sy, struct RastPort *rp,
                                  LONG dx, LONG dy, LONG w, LONG h) {
    (void)lvo; (void)ri; (void)sx; (void)sy; (void)rp; (void)dx; (void)dy; (void)w; (void)h;
}

static ULONG _dash_p96_bm_attr(struct BitMap *bm, ULONG attr) { (void)bm; (void)attr; return 0; }

/* En una pantalla sin paleta (15 bits o más), el ReadPixel de MorphOS da siempre la misma pluma: aquí, la primera que
   tenga el color del punto, o la que más se le parezca */
static LONG _dash_ppc_read_pixel(struct RastPort *rp, LONG x, LONG y) {
    struct Library *CyberGfxBase;
    struct Screen *sc, *pub = NULL;
    struct ColorMap *cm;
    ULONG c, t[256 * 3];
    LONG i, n;
    if (GetBitMapAttr(rp->BitMap, BMA_DEPTH) <= 8) return _dash_ppc_read_pen(rp, x, y);
    if (!dash_mos_cgx && !(dash_mos_cgx = OpenLibrary((CONST_STRPTR)"cybergraphics.library", 41))) return _dash_ppc_read_pen(rp, x, y);
    CyberGfxBase = dash_mos_cgx;
    if ((c = ReadRGBPixel(rp, x, y)) == (ULONG)-1 && _dash_ppc_read_pen(rp, x, y) == -1) return -1;     /* (fuera) */
    sc = rp->Layer && rp->Layer->Window ? ((struct Window *)rp->Layer->Window)->WScreen : _dash_screen ? _dash_screen
                                                                                        : (pub = LockPubScreen(NULL));
    if (!sc) return -1;
    cm = sc->ViewPort.ColorMap;
    n = cm->Count < 256 ? cm->Count : 256;
    GetRGB32(cm, 0, n, t);
    for (i = 0; i < n; i++)
        if (((t[i * 3] >> 24) << 16 | (t[i * 3 + 1] >> 24) << 8 | t[i * 3 + 2] >> 24) == (c & 0xFFFFFF)) break;
    if (i == n) i = FindColor(cm, (c >> 16 & 255) * 0x1010101, (c >> 8 & 255) * 0x1010101, (c & 255) * 0x1010101, -1);
    if (pub) UnlockPubScreen(NULL, pub);
    return i;
}

/* El Flood de MorphOS, en modo 1 (los puntos seguidos del mismo color), pinta el RastPort entero. Aquí, por tramos: cada
   punto se mira una vez, y la pila crece según hace falta. TRUE si pinta algo */
static BOOL _dash_ppc_flood(struct RastPort *rp, ULONG mode, LONG x, LONG y) {
    LONG w, h, x0, x1, x2, n = 0, tope = 256, color, d, *pila;
    UBYTE *visto;
    UWORD contorno;
    BOOL llena, r = FALSE;
    if (!mode) return _dash_ppc_flood_sys(rp, 0, x, y);
    if (rp->Layer) {
        w = rp->Layer->bounds.MaxX - rp->Layer->bounds.MinX + 1;
        h = rp->Layer->bounds.MaxY - rp->Layer->bounds.MinY + 1;
    } else {
        w = GetBitMapAttr(rp->BitMap, BMA_WIDTH);
        h = GetBitMapAttr(rp->BitMap, BMA_HEIGHT);
    }
    if (x < 0 || y < 0 || x >= w || y >= h || (color = _dash_ppc_read_pixel(rp, x, y)) == -1) return FALSE;
    visto = AllocVec(w * h, MEMF_ANY | MEMF_CLEAR);        /* 0 sin mirar, 1 de ese color, 2 de otro (o ya pintado) */
    pila = AllocVec(tope * 2 * sizeof(LONG), MEMF_ANY);
    if (visto && pila) {
#define DASH_DE_ESE(x, y) ((visto[(y) * w + (x)] ? visto[(y) * w + (x)] \
                            : (visto[(y) * w + (x)] = _dash_ppc_read_pixel(rp, x, y) == color ? 1 : 2)) == 1)
        pila[n++] = x;
        pila[n++] = y;
        while (n) {
            y = pila[--n];
            x = pila[--n];
            if (!DASH_DE_ESE(x, y)) continue;
            for (x0 = x; x0 > 0 && DASH_DE_ESE(x0 - 1, y); x0--) ;
            for (x1 = x; x1 < w - 1 && DASH_DE_ESE(x1 + 1, y); x1++) ;
            for (d = -1; d <= 1; d += 2) {                 /* (los tramos de encima y de debajo, uno por tramo) */
                if (y + d < 0 || y + d >= h) continue;
                for (llena = FALSE, x2 = x0; x2 <= x1; x2++) {
                    if (!DASH_DE_ESE(x2, y + d)) { llena = FALSE; continue; }
                    if (llena) continue;
                    llena = TRUE;
                    if (n + 2 > tope * 2) {
                        LONG *mayor = AllocVec(tope * 4 * sizeof(LONG), MEMF_ANY);
                        if (!mayor) continue;
                        CopyMem(pila, mayor, n * sizeof(LONG));
                        FreeVec(pila);
                        pila = mayor;
                        tope *= 2;
                    }
                    pila[n++] = x2;
                    pila[n++] = y + d;
                }
            }
            memset(visto + y * w + x0, 2, x1 - x0 + 1);
            contorno = rp->Flags & AREAOUTLINE;            /* (si no, RectFill rodea cada tramo) */
            rp->Flags &= ~AREAOUTLINE;
            RectFill(rp, x0, y, x1, y);
            rp->Flags |= contorno;
            r = TRUE;
        }
#undef DASH_DE_ESE
    }
    if (visto) FreeVec(visto);
    if (pila) FreeVec(pila);
    return r;
}

/* input_menu: los menús de MorphOS son ventanas aparte. Los de Intuition se recorren con el botón puesto hasta que se abre
   el panel número menu (los títulos no caen donde dice struct Menu; las opciones, dentro del panel, sí). Los de MUI no dejan
   sus opciones en MenuStrip y no se sabe dónde cae cada una: FALSE, sin abrir nada */
static struct Layer *_dash_ppc_menu_panel(struct Screen *sc, LONG x) {
    struct Layer *l = WhichLayer(&sc->LayerInfo, x, sc->BarHeight + 6);
    return l && l->Window && !((struct Window *)l->Window)->Title && !(l->Flags & LAYERBACKDROP) &&
           l->bounds.MinY >= sc->BarHeight - 2 && l->bounds.MinY <= sc->BarHeight + 4 &&
           l->bounds.MaxX - l->bounds.MinX < sc->Width - 1 ? l : NULL;
}

static BOOL _dash_input_menu(LONG menu, LONG item, LONG hold) {
    struct Window *w = IntuitionBase->ActiveWindow;
    struct Screen *sc;
    struct Menu *m;
    struct MenuItem *it;
    struct Layer *l = NULL;
    LONG k, x, left = -1;
    if (!w || !(m = w->MenuStrip)) return FALSE;
    for (k = 0; k < menu && m; k++) m = m->NextMenu;
    for (k = 0, it = m ? m->FirstItem : NULL; k < item && it; k++) it = it->NextItem;
    if (!it) return FALSE;
    sc = w->WScreen;
    _dash_input_jump(sc, 2, sc->BarHeight / 2);
    _dash_input_rbutton(TRUE);
    for (k = 0; k < 50 && !_dash_ppc_menu_panel(sc, 4); k++) Delay(1);
    for (x = 2, k = -1; x < sc->Width; x += 8) {
        _dash_ppc_menu_point(sc, x, sc->BarHeight / 2);
        l = _dash_ppc_menu_panel(sc, x);
        if (l && l->bounds.MinX != left) { left = l->bounds.MinX; k++; }
        if (l && k == menu) break;
    }
    if (x < sc->Width) _dash_ppc_menu_point(sc, x + 4, l->bounds.MinY + it->TopEdge + it->Height / 2);
    else _dash_ppc_menu_point(sc, sc->Width / 2, sc->Height - 2);         /* (fuera: no se elige nada) */
    Delay(hold > 10 ? hold : 10);
    _dash_input_rbutton(FALSE);
    Delay(10);
    return x < sc->Width;
}

/* SA_LikeWorkbench abre aquí la pantalla en el modo preferido del monitor, no en el del Workbench: se le dicen los suyos */
static BOOL _dash_clone_wb(STRPTR name) {
    struct Screen *wb, *scr;
    if (!name || !*name || _dash_screen) return FALSE;
    if ((wb = LockPubScreen((CONST_STRPTR)name))) {
        UnlockPubScreen(NULL, wb);
        return FALSE;
    }
    if (!(wb = LockPubScreen((CONST_STRPTR)"Workbench"))) return FALSE;
    strncpy(_dash_screen_pubname, (const char *)name, sizeof(_dash_screen_pubname) - 1);
    _dash_screen_pubname[sizeof(_dash_screen_pubname) - 1] = 0;
    scr = OpenScreenTags(NULL, SA_LikeWorkbench, TRUE, SA_DisplayID, GetVPModeID(&wb->ViewPort), SA_Width, wb->Width,
                         SA_Height, wb->Height, SA_Depth, GetBitMapAttr(wb->RastPort.BitMap, BMA_DEPTH),
                         SA_PubName, (ULONG)_dash_screen_pubname, SA_Title, (ULONG)_dash_screen_pubname, SA_ShowTitle, TRUE,
                         SA_SharePens, TRUE, TAG_DONE);
    UnlockPubScreen(NULL, wb);
    if (!scr) return FALSE;
    PubScreenStatus(scr, 0);
    _dash_screen = scr;
    _dash_own_screen = TRUE;
    _dash_screen_public = TRUE;
    if (!_dash_win) _dash_rp = &_dash_screen->RastPort;
    return TRUE;
}

/* Una ventana escondida (WAC_HIDEWINDOW) no lleva marca: su capa pasa detrás de las de fondo */
static BOOL _dash_ppc_hidden(struct Screen *s, struct Layer *l) {
    if (l->Flags & LAYERBACKDROP) return FALSE;
    while ((l = l->front)) if ((l->Flags & LAYERBACKDROP) && l != s->BarLayer) return TRUE;
    return FALSE;
}

/* ¿Es un bitmap de la tarjeta gráfica? */
static BOOL _dash_ppc_is_cgx(struct BitMap *bm) {
    struct Library *CyberGfxBase;
    if (!bm || (!dash_mos_cgx && !(dash_mos_cgx = OpenLibrary((CONST_STRPTR)"cybergraphics.library", 41)))) return FALSE;
    CyberGfxBase = dash_mos_cgx;
    return GetCyberMapAttr(bm, CYBRMATTR_ISCYBERGFX) != 0;
}

static struct BitMap *_dash_ppc_alloc_bitmap(ULONG w, ULONG h, ULONG depth, ULONG flags, struct BitMap *friend) {
    if (friend && _dash_ppc_is_cgx(friend)) flags |= BMF_MINPLANES;
    return _dash_ppc_alloc_bm(w, h, depth, flags, friend);
}

static ULONG _dash_ppc_bitmap_attr(struct BitMap *bm, ULONG attr) {
    ULONG v = _dash_ppc_get_attr(bm, attr);
    return attr == BMA_FLAGS && !_dash_ppc_is_cgx(bm) ? v | BMF_STANDARD : v;
}

/* Un bitmap por planos, a uno de la tarjeta con paleta: de los planos a un byte por punto. FALSE: no es ese caso, o no hay
   memoria */
static BOOL _dash_ppc_blit_planes(struct BitMap *src, LONG sx, LONG sy, struct RastPort *rp, struct BitMap *dst, LONG dx, LONG dy,
                                  LONG w, LONG h) {
    struct RastPort sola;
    UBYTE *t;
    LONG x, y, p;
    if (w <= 0 || h <= 0 || sx < 0 || sy < 0 || !dst || GetBitMapAttr(dst, BMA_DEPTH) > 8) return FALSE;
    if (_dash_ppc_is_cgx(src) || !_dash_ppc_is_cgx(dst)) return FALSE;
    if (sx + w > src->BytesPerRow * 8 || sy + h > src->Rows || !(t = (UBYTE *)AllocVec(w * h, MEMF_CLEAR))) return FALSE;
    for (p = 0; p < src->Depth; p++) {
        UBYTE bit = (UBYTE)(1 << p);
        if (!src->Planes[p]) continue;                                       /* (0: todo a cero; -1: todo a uno) */
        for (y = 0; y < h; y++) {
            UBYTE *o = t + y * w, *f = src->Planes[p] + (sy + y) * src->BytesPerRow;
            if (src->Planes[p] == (PLANEPTR)-1) { for (x = 0; x < w; x++) o[x] |= bit; continue; }
            for (x = 0; x < w; x++) if (f[(sx + x) >> 3] & (0x80 >> ((sx + x) & 7))) o[x] |= bit;
        }
    }
    if (!rp) { InitRastPort(&sola); sola.BitMap = dst; rp = &sola; }
    WriteChunkyPixels(rp, dx, dy, dx + w - 1, dy + h - 1, t, w);
    FreeVec(t);
    return TRUE;
}

/* BitMapScale, al punto más cercano: por planos, o en el formato de la tarjeta */
static void _dash_ppc_scale(struct BitScaleArgs *b) {
    struct Library *CyberGfxBase;
    struct BitMap *s = b->bsa_SrcBitMap, *d = b->bsa_DestBitMap;
    LONG sw = b->bsa_SrcWidth, sh = b->bsa_SrcHeight, w, h, x, y, p, antes = -1;
    w = sw * b->bsa_XDestFactor / b->bsa_XSrcFactor;
    h = sh * b->bsa_YDestFactor / b->bsa_YSrcFactor;
    b->bsa_DestWidth = w;
    b->bsa_DestHeight = h;
    if (w <= 0 || h <= 0) return;
    if (!_dash_ppc_is_cgx(s) && !_dash_ppc_is_cgx(d)) {
        for (p = 0; p < s->Depth && p < d->Depth; p++)
            for (y = 0; y < h; y++) {
                UBYTE *f = s->Planes[p] + (b->bsa_SrcY + y * sh / h) * s->BytesPerRow, *o = d->Planes[p] + (b->bsa_DestY + y) * d->BytesPerRow;
                for (x = 0; x < w; x++) {
                    LONG de = b->bsa_SrcX + x * sw / w, a = b->bsa_DestX + x;
                    if (f[de >> 3] & (0x80 >> (de & 7))) o[a >> 3] |= 0x80 >> (a & 7);
                    else o[a >> 3] &= ~(0x80 >> (a & 7));
                }
            }
        return;
    }
    {
        struct Library *CyberGfxBase = dash_mos_cgx;
        struct RastPort rs, rd;
        BOOL plumas = GetBitMapAttr(d, BMA_DEPTH) <= 8;
        ULONG *fila = (ULONG *)AllocVec((sw + w) * 4, MEMF_ANY), *va = fila + sw;
        if (!fila) return;
        InitRastPort(&rs); rs.BitMap = s;
        InitRastPort(&rd); rd.BitMap = d;
        for (y = 0; y < h; y++) {
            LONG de = y * sh / h;
            if (de != antes) {
                antes = de;
                if (plumas) {
                    for (x = 0; x < sw; x++) ((UBYTE *)fila)[x] = (UBYTE)_dash_ppc_read_pen(&rs, b->bsa_SrcX + x, b->bsa_SrcY + de);
                    for (x = 0; x < w; x++) ((UBYTE *)va)[x] = ((UBYTE *)fila)[x * sw / w];
                } else {
                    ReadPixelArray(fila, 0, 0, sw * 4, &rs, b->bsa_SrcX, b->bsa_SrcY + de, sw, 1, RECTFMT_ARGB);
                    for (x = 0; x < w; x++) va[x] = fila[x * sw / w];
                }
            }
            if (plumas) WriteChunkyPixels(&rd, b->bsa_DestX, b->bsa_DestY + y, b->bsa_DestX + w - 1, b->bsa_DestY + y, (UBYTE *)va, w);
            else WritePixelArray(va, 0, 0, w * 4, &rd, b->bsa_DestX, b->bsa_DestY + y, w, 1, RECTFMT_ARGB);
        }
        FreeVec(fila);
    }
}

/* wb_let_close: screennotify.library, la de MorphOS */
static APTR _dash_wbn_add(struct MsgPort *port) {
    struct Library *ScreenNotifyBase = _dash_wbn_base;
    return AddWorkbenchClient(port, 0);
}

static BOOL _dash_wbn_remove(APTR client) {
    struct Library *ScreenNotifyBase = _dash_wbn_base;
    return RemWorkbenchClient(client);
}

/* TLS: la OpenSSL del sistema. Se abre aquí, y no al arrancar, para que un programa con red funcione sin ella */
static BOOL _dash_tls_init(void) {
    if (!_dash_net_init()) return FALSE;     /* (la red es de quien la abrió) */
    if (_dash_tls_ctx) return TRUE;
    _dash_net_tls_end = _dash_tls_cleanup;
    if (!OpenSSL4Base && !(OpenSSL4Base = OpenLibrary((CONST_STRPTR)"openssl4.library", 1))) {
        _dash_net_err = "no hay openssl4.library (viene con MorphOS 3.20 y posteriores)";
        return FALSE;
    }
    _dash_tls_open = TRUE;
    OPENSSL_init_ssl(OPENSSL_INIT_SSL_DEFAULT, NULL);
    _dash_tls_seed();
    _dash_tls_ctx = SSL_CTX_new(TLS_client_method());
    if (!_dash_tls_ctx) { _dash_net_err = "error de TLS"; return FALSE; }
    SSL_CTX_set_default_verify_paths(_dash_tls_ctx);
    SSL_CTX_set_verify(_dash_tls_ctx, SSL_VERIFY_PEER, _dash_tls_verify);
    SSL_CTX_set_cert_verify_callback(_dash_tls_ctx, _dash_tls_later, NULL);   /* (la cadena, después: _dash_tls_chain) */
    SSL_CTX_set1_groups_list(_dash_tls_ctx, "X25519:P-256:P-384");
    return TRUE;
}

/* Los bytes de cada interfaz de red y la señal del WiFi los da Roadshow; la pila de MorphOS no lo dice por esa vía */
static struct Library *_dash_meter_socket(void) { return NULL; }

static LONG _dash_net_ifs_read(void) { _dash_netif_n = 0; return -1; }

static LONG _dash_wifi_read(STRPTR iface, LONG ms) { (void)iface; (void)ms; return -1; }

/* --debug: buscar la marca del programa cargado pide recorrer los trozos de un ELF, que aquí aún no está hecho */
static BOOL _dash_ppc_dbg_mark(void) { return FALSE; }
