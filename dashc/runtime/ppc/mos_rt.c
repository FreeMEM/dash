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
