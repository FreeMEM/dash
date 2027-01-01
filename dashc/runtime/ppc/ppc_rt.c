/* Runtime de Dash en AmigaOS 4 y MorphOS (docs/PPC_LOOP.md): las funciones que en el 68000 van en ensamblador, tocan los
   chips o llaman por registros. adaptar.py cambia cada una por la del mismo nombre del C del runtime; las de detrás de
   la marca "al final" se añaden tal cual. */

static LONG _dash_cx_send(STRPTR name, LONG command) {      /* (BrokerCommand es privada y del 68000) */
    (void)name; (void)command;
    return -99;
}

/* Picasso96: por su interfaz */
static ULONG _dash_p96_read(struct RastPort *rp, LONG x, LONG y) { return p96ReadPixel(rp, x, y); }

static void _dash_p96_write(struct RastPort *rp, LONG x, LONG y, ULONG argb) { p96WritePixel(rp, x, y, argb); }

static void _dash_p96_pixel_array(LONG lvo, struct _DashRenderInfo *ri, LONG sx, LONG sy, struct RastPort *rp,
                                  LONG dx, LONG dy, LONG w, LONG h) {
    if (lvo == -108) p96ReadPixelArray((struct RenderInfo *)ri, sx, sy, rp, dx, dy, w, h);
    else p96WritePixelArray((struct RenderInfo *)ri, sx, sy, rp, dx, dy, w, h);
}

static ULONG _dash_p96_bm_attr(struct BitMap *bm, ULONG attr) { return p96GetBitMapAttr(bm, attr); }

/* un parche de input.device (la curva del ratón): no */
static void _dash_mc_patch(struct IOStdReq *io, struct Device *dev) { (void)io; (void)dev; }

static void _dash_mc_stub_to(APTR where) { (void)where; }

/* la PiStorm, Poseidon y Warp3D del 68000: no están */
static LONG _dash_pistorm_temperature(void) { return -1; }

static void _dash_psd_lock(struct Library *pb, LONG lvo) { (void)pb; (void)lvo; }

static APTR _dash_psd_next_device(struct Library *pb, APTR pd) { (void)pb; (void)pd; return NULL; }

static LONG _dash_psd_get(struct Library *pb, LONG type, APTR obj, struct TagItem *tags) {
    (void)pb; (void)type; (void)obj; (void)tags;
    return 0;
}

static APTR _dash_gl_dispatch(struct Library *base) { (void)base; return NULL; }

/* interrupciones de los chips: no hay */
static LONG _dash_irq_add(LONG intb, APTR fn, LONG data) { (void)intb; (void)fn; (void)data; return 0; }

/* el uso de la CPU por tarea (ganchos de exec en código 68000): no */
static BOOL _dash_cpu_start(void) { return FALSE; }

static void _dash_cpu_hook(struct Task *t) { (void)t; }

static void _dash_cpu_unhook(struct Task *t) { (void)t; }

/* una tarea de task_start: su montón va en su tc_UserData (_dash_heap_task) */
static void _dash_task_proc(void) {
    struct _DashTask *t = _dash_task_next;
    struct Task *me = FindTask(NULL);
    jmp_buf fin;
    _dash_task_next = NULL;                     /* (recogida: task_start sigue) */
    t->self = me;
    t->heap->owner = me;
    me->tc_UserData = t->heap;
    SetTaskPri(me, t->pri);
    if (setjmp(fin)) goto acaba;                /* (Ctrl-C en un bucle: dl_brk) */
    t->heap->fin = &fin;
    if (t->bridged == 2)
        t->msg_out = _dash_msg_result((_DashP)t->func((LONG)_dash_msg_unpack(t->msg_in)), t->arg - 1);
    else if (t->bridged) t->msg_out = (APTR)t->func((LONG)t->msg_in);
    else t->result = t->func(t->arg);
acaba:
    _dash_net_release();
    _dash_heap_empty();
    Forbid();             /* (done solo cuando el proceso ya no va a pasar por código del programa) */
    me->tc_UserData = NULL;
    _dash_heap_dispose(t->heap);
    t->heap = NULL;
    t->done = 1;
    if (_dash_task_sigmask) Signal(t->owner, _dash_task_sigmask);
}

/* las excepciones y Ctrl-C en los bucles: aún no (docs/PPC_LOOP.md) */
static __attribute__((noinline)) void _dash_trap_on(void) { }

static void _dash_trap_off(void) { }

void _dash_brk_on(void (*go)(void), ULONG *sites) { (void)go; (void)sites; }

static void _dash_brk_off(void) { }

static BOOL _dash_trap_where(ULONG pc, LONG *hunk, ULONG *offset) { (void)pc; (void)hunk; (void)offset; return FALSE; }

/* ---- api.c ---- */
/* Ctrl-C en los bucles (brk_check de tppc_ops.c): el programa acaba con "***Break" y código 5, y cada tarea, en su
   siguiente vuelta, como si su función devolviera 0 */
void dl_brk(void)
{
    if (FindTask(NULL) != dl_brk_task) {
        _DashHeap *h = _dash_heap_task();
        if (h != &_dash_heap0 && h->fin) longjmp(*h->fin, 1);
        return;
    }
    SetSignal(0L, SIGBREAKF_CTRL_C);
    dl_brk_sig = &dl_brk_si;                      /* (y las tareas lo siguen viendo) */
    dl_brk_task = NULL;                           /* (la limpieza ya no se para) */
    if (Output()) PutStr((CONST_STRPTR)"***Break\n");
    _dash_exit(5);
}

/* desde el Shell o el Workbench: main() de más abajo ya trae los argumentos partidos por la libc */
LONG _dash_init(const char *cmd, LONG len)
{
    (void)cmd; (void)len;
    dl_brk_task = FindTask(NULL);
    dl_brk_sig = &dl_brk_task->tc_SigRecvd;
    dash_ifaces_init();
    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 37);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 37);
    LayersBase = OpenLibrary((CONST_STRPTR)"layers.library", 37);
    UtilityBase = (APTR)OpenLibrary((CONST_STRPTR)"utility.library", 37);
    RexxSysBase = (APTR)OpenLibrary((CONST_STRPTR)"rexxsyslib.library", 36);
    if (_dash_weak_dl_gt_open) _dash_weak_dl_gt_open();
    if (!IntuitionBase || !GfxBase || !UtilityBase) {
        _dash_exit_cleanup();
        return 10;
    }
    if (_WBenchMsg && _dash_weak_dl_hd_begin && _dash_weak_dl_hd_begin((struct Message *)_WBenchMsg)) _WBenchMsg = NULL;
    if (_WBenchMsg && _dash_stdiowin && (dash_wb_con = Open((CONST_STRPTR)_dash_stdiowin, MODE_OLDFILE))) {
        /* desde el Workbench, la entrada y la salida, como en el 68000: una consola que se abre al escribir, o la de
           @workbench_output (con newlib, en vez de la que abre ella, que no mira esa opción: Tachyon salía con una
           ventana de texto encima) */
        dash_wb_in = SelectInput(dash_wb_con);
        dash_wb_out = SelectOutput(dash_wb_con);
    }
    if (_WBenchMsg && _WBenchMsg->sm_ArgList) dash_old_dir = CurrentDir(_WBenchMsg->sm_ArgList[0].wa_Lock);
    if (_dash_weak_dash_time_init) _dash_weak_dash_time_init();
    return 0;
}

/* (las librerías que falten por cerrar, el mensaje del Workbench y la memoria de malloc: la libc) */
void _dash_finish(void)
{
    static BOOL done = FALSE;
    if (done) return;
    done = TRUE;
    if (Output()) Flush(Output());
    if (bench_tr) {
        struct MsgPort *port = bench_tr->tr_node.io_Message.mn_ReplyPort;
        dash_device_base(NULL, "timer");
        TimerBase = NULL;
        CloseDevice((struct IORequest *)bench_tr);
        DeleteIORequest((struct IORequest *)bench_tr);
        DeleteMsgPort(port);
        bench_tr = NULL;
    }
    if (dl_weak_close_windows) dl_weak_close_windows();
    _dash_exit_cleanup();
    _dash_atexit_run();
    if (dash_wb_con) {
        SelectInput(dash_wb_in);
        SelectOutput(dash_wb_out);
        Close(dash_wb_con);
        dash_wb_con = 0;
    }
    if (_WBenchMsg && dash_old_dir) CurrentDir(dash_old_dir);
    dash_ifaces_end();
}

/* input_menu. Los menús de OS4 son capas sin ventana que Intuition coloca a su manera (las medidas de struct Menu no
   valen), y los de MUI, además, objetos de menuclass: se recorren los títulos con el botón puesto hasta que se abre el
   panel número menu, y la opción se busca dentro de él */
static void *_dash_ppc_menu_next(void *padre, void *antes, BOOL objeto) {
    if (objeto) return (void *)IDoMethod((Object *)padre, 4005 /* MM_NEXTCHILD */, 0, antes);
    return antes ? ((struct MenuItem *)antes)->NextItem : ((struct Menu *)padre)->FirstItem;
}

static BOOL _dash_ppc_menu_is_bar(void *it, BOOL objeto) {
    ULONG v = 0;
    if (!objeto) return !(((struct MenuItem *)it)->Flags & (ITEMTEXT | HIGHBOX | ITEMENABLED)) ||
                        ((struct MenuItem *)it)->Height < 8;
    if (GetAttr(TAG_USER + 0x440004 /* MA_Separator */, (Object *)it, &v) && v) return TRUE;
    v = 0;
    GetAttr(TAG_USER + 0x440002 /* MA_Label */, (Object *)it, &v);
    return !v || v == ~0UL;
}

static void _dash_ppc_menu_point(struct Screen *sc, LONG x, LONG y) {
    struct InputEvent ie;
    struct IEPointerPixel pp;
    memset(&ie, 0, sizeof(ie));
    pp.iepp_Screen = sc;
    pp.iepp_Position.X = x;
    pp.iepp_Position.Y = y;
    ie.ie_Class = IECLASS_NEWPOINTERPOS;
    ie.ie_SubClass = IESUBCLASS_PIXEL;
    ie.ie_Qualifier = IEQUALIFIER_RBUTTON;
    ie.ie_EventAddress = (APTR)&pp;
    _dash_input_send(&ie);
    Delay(3);
}

static struct Layer *_dash_ppc_menu_panel(struct Screen *sc, LONG x) {
    struct Layer *l = WhichLayer(&sc->LayerInfo, x, sc->BarHeight + 4);
    return l && !l->Window && l != sc->BarLayer && l->bounds.MaxX - l->bounds.MinX < sc->Width - 1 ? l : NULL;
}

static BOOL _dash_input_menu(LONG menu, LONG item, LONG hold) {
    struct Window *w = IntuitionBase->ActiveWindow;
    struct Screen *sc;
    struct Layer *l = NULL;
    struct DrawInfo *dri;
    void *m, *it;
    BOOL objeto;
    LONG k, x, y, n, left = -1, high = 0, bars = 0, texts = 0, before_t = 0, before_b = 0, bar = 0;
    if (!w || (!w->MenuStrip && !(w->Flags & WFLG_RMBTRAP))) return FALSE;
    sc = w->WScreen;
    _dash_input_jump(sc, 2, sc->BarHeight / 2);
    _dash_input_rbutton(TRUE);
    for (k = 0; k < 100 && !(w->MenuStrip && (w->Flags & WFLG_MENUSTATE)); k++) Delay(1);
    if (!(w->Flags & WFLG_MENUSTATE) || !w->MenuStrip) { _dash_input_rbutton(FALSE); return FALSE; }
    objeto = !w->MenuStrip->MenuName;
    m = objeto ? _dash_ppc_menu_next(w->MenuStrip, NULL, TRUE) : (void *)w->MenuStrip;
    for (k = 0; k < menu && m; k++) m = objeto ? _dash_ppc_menu_next(w->MenuStrip, m, TRUE) : (void *)((struct Menu *)m)->NextMenu;
    for (n = 0, it = m ? _dash_ppc_menu_next(m, NULL, objeto) : NULL; it; n++, it = _dash_ppc_menu_next(m, it, objeto)) {
        bar = _dash_ppc_menu_is_bar(it, objeto);
        if (bar) bars++; else texts++;
        if (n < item) { if (bar) before_b++; else before_t++; }
    }
    for (x = 2, k = -1; n > item && x < sc->Width && k < menu; ) {
        _dash_ppc_menu_point(sc, x, sc->BarHeight / 2);
        l = _dash_ppc_menu_panel(sc, x);
        if (l && l->bounds.MinX != left) { left = l->bounds.MinX; k++; }
        if (k < menu) x += 8;
    }
    if (n <= item || k < menu || !l) {
        _dash_ppc_menu_point(sc, sc->Width / 2, sc->Height - 2);       /* (fuera: no se elige nada) */
        _dash_input_rbutton(FALSE);
        for (k = 0; k < 25 && (w->Flags & WFLG_MENUSTATE); k++) Delay(1);
        return FALSE;
    }
    if ((dri = GetScreenDrawInfo(sc))) { high = dri->dri_Font->tf_YSize + 1; FreeScreenDrawInfo(sc, dri); }
    y = l->bounds.MaxY - l->bounds.MinY + 1 - 8 - texts * high;    /* lo que queda para las barras */
    y = l->bounds.MinY + 4 + before_t * high + (bars && y > 0 ? before_b * y / bars : 0) + high / 2;
    _dash_ppc_menu_point(sc, x + 4, y);
    Delay(hold > 10 ? hold : 10);
    _dash_input_rbutton(FALSE);
    for (k = 0; k < 25 && (w->Flags & WFLG_MENUSTATE); k++) Delay(1);
    return TRUE;
}

/* wb_let_close: AmigaOS 4 no tiene screennotify.library (OpenLibrary ya falla y devuelve FALSE). MorphOS sí: con las
   llamadas de su SDK cuando le toque (P7) */
static APTR _dash_wbn_add(struct MsgPort *port) { (void)port; return NULL; }

static BOOL _dash_wbn_remove(APTR client) { (void)client; return TRUE; }

/* ---- la pantalla de los juegos. En el Amiga clásico es del chipset: planos, copper, blitter y sprites. Aquí el juego
   dibuja en un bitmap propio de 8 bits (en memoria normal) y cada imagen se compone por líneas en una pantalla de color
   real, centrada y ampliada un número entero de veces. En esa pasada van el scroll, las franjas, el campo de detrás,
   los cambios de color por línea, el destello, el temblor, el marcador y los sprites de sprite_put. ---- */

/* AllocBitMap: si las filas salen más cortas que lo que ocupan sus puntos, otro igual en memoria normal, donde salen
   enteras (dash_ppc.h) */
static struct BitMap *_dash_ppc_alloc_bitmap(ULONG w, ULONG h, ULONG depth, ULONG flags, struct BitMap *friend) {
#ifdef __amigaos4__
    struct BitMap *bm = (IGraphics->AllocBitMap)(w, h, depth, flags, friend);
    ULONG bpp, bpr = 0, fmt;
    UBYTE *base;
    APTR lock;
    if (!bm || !friend || !GetBitMapAttr(bm, BMA_ISRTG) || (bpp = GetBitMapAttr(bm, BMA_BYTESPERPIXEL)) * w <= 4096) return bm;
    if (_dash_ppc_lock(bm, &lock, &base, &bpr, &fmt)) _dash_ppc_unlock(bm, lock);
    if (bpr >= bpp * w) return bm;
    fmt = GetBitMapAttr(bm, BMA_PIXELFORMAT);
    FreeBitMap(bm);
    return AllocBitMapTags(w, h, depth, BMATags_PixelFormat, fmt, BMATags_Clear, (flags & BMF_CLEAR) != 0,
                           BMATags_UserPrivate, TRUE, TAG_DONE);
#else
    return AllocBitMap(w, h, depth, flags, friend);
#endif
}

/* Un bitmap de 8 bits para dibujar en él, siempre en memoria normal (se lee entero en cada imagen) */
static struct BitMap *_dash_ppc_bm(LONG w, LONG h) {
#ifdef __amigaos4__
    return AllocBitMapTags(w, h, 8, BMATags_PixelFormat, PIXF_CLUT, BMATags_Clear, TRUE, BMATags_UserPrivate, TRUE,
                           TAG_DONE);
#else
    return AllocBitMap(w, h, 8, BMF_CLEAR | BMF_SPECIALFMT | SHIFT_PIXFMT(PIXFMT_LUT8), NULL);
#endif
}

/* La memoria de un bitmap: dónde empieza, los bytes de una fila y su formato (PIXF_ de OS4) */
static BOOL _dash_ppc_lock(struct BitMap *bm, APTR *lock, UBYTE **base, ULONG *bpr, ULONG *fmt) {
    *base = NULL;
#ifdef __amigaos4__
    *lock = LockBitMapTags(bm, LBM_BaseAddress, (ULONG)base, LBM_BytesPerRow, (ULONG)bpr, LBM_PixelFormat, (ULONG)fmt,
                           TAG_DONE);
#else
    /* (los PIXFMT_ de MorphOS, por su número: RGB15, RGB15PC, RGB16, RGB16PC, ARGB32, BGRA32, RGBA32 y ABGR32) */
    static const UBYTE pixf[15] = { 1, 11, 0, 5, 0, 10, 0, 4, 0, 0, 0, 6, 9, 8, 7 };
    struct Library *CyberGfxBase = _dash_ppc_cgx();
    /* (LockBitMapTags es de la biblioteca de enlaces, con la CyberGfxBase del programa, que puede no estar) */
    ULONG tags[] = { LBMI_BASEADDRESS, (ULONG)base, LBMI_BYTESPERROW, (ULONG)bpr, LBMI_PIXFMT, (ULONG)fmt, TAG_DONE };
    if (!CyberGfxBase) return FALSE;
    *lock = LockBitMapTagList(bm, (struct TagItem *)tags);
    if (*lock && !(*fmt = *fmt < 15 ? pixf[*fmt] : 0)) *base = NULL;
#endif
    if (*lock && !*base) { _dash_ppc_unlock(bm, *lock); *lock = NULL; }
    return *lock != NULL;
}

static void _dash_ppc_unlock(struct BitMap *bm, APTR lock) {
    (void)bm;
#ifdef __amigaos4__
    UnlockBitMap(lock);
#else
    struct Library *CyberGfxBase = _dash_ppc_cgx();
    UnLockBitMap(lock);
#endif
}

/* Espera a la siguiente imagen: al refresco del monitor, y a 50 por segundo como mucho, las de un Amiga PAL, que son
   las que cuentan los juegos (los monitores de aquí van a 60 o más, y con cada uno iría a otra velocidad) */
static void _dash_ppc_frame(void) {
    static LONG last = -1;
    struct DateStamp d;
    LONG n = 0;
    for (;;) {
        WaitTOF();
        DateStamp(&d);
        if (d.ds_Tick != last || n > 8) break;
        if (++n > 3) Delay(1);                     /* (un controlador cuyo WaitTOF no espera) */
    }
    last = d.ds_Tick;
}

/* wait_vblank */
static LONG _dash_ppc_wait_vblank(void) {
    _dash_ppc_frame();
    if (_dash_scr_bm[0] && !_dash_scr_db) _dash_ppc_present(_dash_scr_bm[0]);
    return 0;
}

/* Abre la pantalla de un juego de w x h con un bitmap de tw x th: el modo de color real que más llena la imagen
   ampliada (hasta medio millón de puntos: se escriben enteros cuando todo se mueve), sin pasar del tamaño del
   escritorio, que es el que se sabe que el monitor enseña. FALSE si no se puede, o ampliada menos de zmin */
static BOOL _dash_ppc_game_open(LONG w, LONG h, LONG tw, LONG th, LONG zmin) {
    struct Screen *wb = LockPubScreen(NULL), *scr;
    LONG mw = wb ? wb->Width : 800, mh = wb ? wb->Height : 600, bz = 0, bw = 0, bh = 0, bd = 0;
    ULONG id = INVALID_ID, best = INVALID_ID, bpr = 0, fmt = 0;
    struct BitMap *bm;
    UBYTE *base;
    APTR lock;
    if (wb) UnlockPubScreen(NULL, wb);
    while ((id = NextDisplayInfo(id)) != INVALID_ID) {
        struct DimensionInfo di;
        struct DisplayInfo in;
        LONG W, H, z;
        if (!GetDisplayInfoData(NULL, &di, sizeof di, DTAG_DIMS, id) ||
            !GetDisplayInfoData(NULL, &in, sizeof in, DTAG_DISP, id) || in.NotAvailable) continue;
        W = di.Nominal.MaxX - di.Nominal.MinX + 1;
        H = di.Nominal.MaxY - di.Nominal.MinY + 1;
        if (di.MaxDepth < 15 || W > mw || H > mh || W < w || H < h) continue;
        z = W / w < H / h ? W / w : H / h;
        while (z > 1 && w * z * h * z > 500000) z--;
        /* (lo que llena: z * z * w * h / (W * H); a igual ampliación, la pantalla más pequeña, y la de más color) */
        if (z > bz || (z == bz && (W * H < bw * bh || (W * H == bw * bh && di.MaxDepth > bd)))) {
            bz = z; bw = W; bh = H; bd = di.MaxDepth; best = id;
        }
    }
    if (best == INVALID_ID || bz < zmin) return FALSE;
    if (!(bm = _dash_ppc_bm(tw, th))) return FALSE;
    _dash_ppc_last = (ULONG *)AllocVec((ULONG)w * h * 4, MEMF_ANY);
    scr = _dash_ppc_last ? OpenScreenTags(NULL,
        SA_Width, bw,
        SA_Height, bh,
        SA_Depth, bd,
        SA_DisplayID, best,
        SA_ShowTitle, FALSE,
        SA_Quiet, TRUE,
        SA_Type, CUSTOMSCREEN,
        SA_AutoScroll, FALSE,
        SA_Draggable, FALSE,
        SA_Pens, (ULONG)_dash_default_pens,
        TAG_DONE) : NULL;
    if (scr && _dash_ppc_lock(scr->RastPort.BitMap, &lock, &base, &bpr, &fmt)) {
        LONG y;
        for (y = 0; y < bh; y++) memset(base + y * bpr, 0, bpr);       /* los bordes, negros */
        _dash_ppc_unlock(scr->RastPort.BitMap, lock);
    } else {
        if (scr) CloseScreen(scr);
        FreeVec(_dash_ppc_last);
        _dash_ppc_last = NULL;
        FreeBitMap(bm);
        return FALSE;
    }
    memset(_dash_ppc_last, 0xFF, (ULONG)w * h * 4);
    _dash_screen = scr;
    _dash_own_screen = TRUE;
    _dash_scr_bm[0] = bm;
    _dash_scr_w = w;
    _dash_scr_h = h;
    _dash_scr_tw = tw;
    _dash_scr_th = th;
    _dash_scr_x = _dash_scr_y = 0;
    _dash_ppc_zoom = bz;
    _dash_ppc_x0 = (bw - w * bz) / 2;
    _dash_ppc_y0 = (bh - h * bz) / 2;
    InitRastPort(&_dash_ppc_rp);
    _dash_ppc_rp.BitMap = bm;
    {                                               /* la letra de un Amiga clásico: los juegos cuentan con sus 8 x 8 */
        struct TextAttr ta = { (STRPTR)"topaz.font", 8, 0, FPF_ROMFONT };
        if (!_dash_ppc_font) _dash_ppc_font = OpenFont(&ta);
        SetFont(&_dash_ppc_rp, _dash_ppc_font ? _dash_ppc_font : scr->RastPort.Font);
    }
    SetAPen(&_dash_ppc_rp, 1);
    if (!_dash_win) _dash_rp = &_dash_ppc_rp;
    return TRUE;
}

static void _dash_scroll_show(struct BitMap *bm) { _dash_ppc_present(bm); }

/* La pantalla se cerró: lo suyo, fuera */
static void _dash_scroll_closed(void) {
    LONG i;
    _dash_scr_period = 0;
    for (i = 0; i < 2; i++) {
        if (!_dash_scr_bm[i]) continue;
        if (_dash_rp && _dash_rp->BitMap == _dash_scr_bm[i]) _dash_rp = NULL;
        FreeBitMap(_dash_scr_bm[i]);
        _dash_scr_bm[i] = NULL;
    }
    if (_dash_ppc_font) { CloseFont(_dash_ppc_font); _dash_ppc_font = NULL; }
    FreeVec(_dash_ppc_last);
    _dash_ppc_last = NULL;
    _dash_ppc_nput = 0;
    _dash_scr_db = FALSE;
    _dash_bar_lines = 0;
    _dash_bar_bm = NULL;
    _dash_scr_x = _dash_scr_y = 0;
    if (_dash_cfx_closed_hook) _dash_cfx_closed_hook();
    _dash_cfx_closed_hook = NULL;
    _dash_screen_gen++;
}

static void _dash_dbuf_free(void) {
    if (!_dash_screen) return;
    _dash_clip_forget(NULL);
    if (_dash_scr_db) {
        _dash_scr_db = FALSE;
        if (_dash_rp == &_dash_dbuf_rp) _dash_rp = _dash_dbuf_old_rp;
        FreeBitMap(_dash_scr_bm[1]);
        _dash_scr_bm[1] = NULL;
        _dash_screen_gen++;
    } else {
        if (_dash_dbuf[0] && _dash_dbuf[1]) {
            _dash_dbuf_wait(_dash_dbuf_safe, &_dash_dbuf_safe_ok);
            _dash_dbuf_wait(_dash_dbuf_disp, &_dash_dbuf_disp_ok);
            if (_dash_dbuf_back == 0) {       /* se ve el 1: antes de soltarlos vuelve el de la pantalla */
                while (!ChangeScreenBuffer(_dash_screen, _dash_dbuf[0])) WaitTOF();
                _dash_dbuf_safe_ok = _dash_dbuf_disp_ok = FALSE;
                _dash_dbuf_wait(_dash_dbuf_safe, &_dash_dbuf_safe_ok);
                _dash_dbuf_wait(_dash_dbuf_disp, &_dash_dbuf_disp_ok);
            }
        }
        if (_dash_dbuf[1]) FreeScreenBuffer(_dash_screen, _dash_dbuf[1]);
        if (_dash_dbuf[0]) FreeScreenBuffer(_dash_screen, _dash_dbuf[0]);
        if (_dash_dbuf[0] || _dash_dbuf[1]) _dash_screen_gen++;
        _dash_dbuf[0] = _dash_dbuf[1] = NULL;
        if (_dash_dbuf_safe) { DeleteMsgPort(_dash_dbuf_safe); _dash_dbuf_safe = NULL; }
        if (_dash_dbuf_disp) { DeleteMsgPort(_dash_dbuf_disp); _dash_dbuf_disp = NULL; }
        _dash_dbuf_safe_ok = _dash_dbuf_disp_ok = TRUE;
        if (_dash_rp == &_dash_dbuf_rp) _dash_rp = _dash_dbuf_old_rp;
    }
    _dash_dbuf_back = 1;
    _dash_dbuf_old_rp = NULL;
}

/* Una pantalla pequeña (320 x 256) sin ventanas pasa a ser de las de arriba, ampliada, con sus colores y lo que tenía
   dibujado; las demás, con los dos buffers de Intuition */
static BOOL _dash_screen_double_buffer(void) {
    LONG i;
    if (_dash_dbuf[0] || _dash_scr_db) return TRUE;
    if (!_dash_screen || !_dash_own_screen || _dash_screen_public) return FALSE;
    if (!_dash_scr_bm[0] && !_dash_win && !_dash_screen->FirstWindow) {
        struct Screen *old = _dash_screen;
        LONG w = old->Width, h = old->Height;
        if (_dash_ppc_game_open(w, h, w, h, 2)) {
            struct ColorMap *cm = old->ViewPort.ColorMap;
            ULONG t[3];
            for (i = 0; cm && i < cm->Count && i < 256; i++) {
                GetRGB32(cm, i, 1, t);
                SetRGB32(&_dash_screen->ViewPort, i, t[0], t[1], t[2]);
            }
            if (GetBitMapAttr(old->RastPort.BitMap, BMA_DEPTH) <= 8)
                BltBitMap(old->RastPort.BitMap, 0, 0, _dash_scr_bm[0], 0, 0, w, h, 0xC0, 0xFF, NULL);
            _dash_ppc_rp.FgPen = old->RastPort.FgPen;
            SetAPen(&_dash_ppc_rp, old->RastPort.FgPen);
            if (_dash_screen_sprites_off) _dash_screen_sprites_off();
            if (_dash_screen_closing) _dash_screen_closing(old);
            _dash_clip_forget(NULL);
            CloseScreen(old);
            _dash_scroll_win_open();
        }
    }
    if (_dash_scr_bm[0]) {
        if (!(_dash_scr_bm[1] = _dash_ppc_bm(_dash_scr_tw, _dash_scr_th))) return FALSE;
        BltBitMap(_dash_scr_bm[0], 0, 0, _dash_scr_bm[1], 0, 0, _dash_scr_tw, _dash_scr_th, 0xC0, 0xFF, NULL);
        _dash_scr_db = TRUE;
    } else {
        _dash_dbuf_safe = CreateMsgPort();
        _dash_dbuf_disp = CreateMsgPort();
        if (_dash_dbuf_safe && _dash_dbuf_disp) {
            _dash_dbuf[0] = AllocScreenBuffer(_dash_screen, NULL, SB_SCREEN_BITMAP);
            _dash_dbuf[1] = AllocScreenBuffer(_dash_screen, NULL, SB_COPY_BITMAP);
        }
        if (!_dash_dbuf[0] || !_dash_dbuf[1]) { _dash_dbuf_free(); return FALSE; }
        for (i = 0; i < 2; i++) {
            _dash_dbuf[i]->sb_DBufInfo->dbi_SafeMessage.mn_ReplyPort = _dash_dbuf_safe;
            _dash_dbuf[i]->sb_DBufInfo->dbi_DispMessage.mn_ReplyPort = _dash_dbuf_disp;
        }
    }
    _dash_dbuf_back = 1;
    _dash_dbuf_rp = _dash_scr_db ? _dash_ppc_rp : _dash_screen->RastPort;
    _dash_dbuf_rp.Layer = NULL;
    _dash_dbuf_rp.BitMap = _dash_scr_db ? _dash_scr_bm[1] : _dash_dbuf[1]->sb_BitMap;
    _dash_dbuf_old_rp = _dash_rp;
    _dash_rp = &_dash_dbuf_rp;
    return TRUE;
}

static BOOL _dash_screen_flip(void) {
    if (_dash_scr_bm[0] && _dash_screen) {
        _dash_ppc_frame();
        _dash_ppc_present(_dash_scr_db ? _dash_scr_bm[_dash_dbuf_back] : _dash_scr_bm[0]);
        _dash_ppc_nput = 0;
        if (!_dash_scr_db) return FALSE;
        _dash_dbuf_back ^= 1;
        _dash_dbuf_rp.BitMap = _dash_scr_bm[_dash_dbuf_back];
        return TRUE;
    }
    if (!_dash_dbuf[0] || !_dash_screen) return FALSE;
    _dash_dbuf_wait(_dash_dbuf_disp, &_dash_dbuf_disp_ok);
    _dash_ppc_frame();                              /* (aquí ChangeScreenBuffer no espera a la imagen siguiente) */
    if (!ChangeScreenBuffer(_dash_screen, _dash_dbuf[_dash_dbuf_back])) return FALSE;
    _dash_dbuf_safe_ok = _dash_dbuf_disp_ok = FALSE;
    _dash_dbuf_back ^= 1;
    _dash_dbuf_rp.BitMap = _dash_dbuf[_dash_dbuf_back]->sb_BitMap;
    _dash_dbuf_wait(_dash_dbuf_safe, &_dash_dbuf_safe_ok);
    return TRUE;
}

static BOOL _dash_scroll_screen_open(LONG width, LONG height, LONG tw, LONG th, LONG depth) {
    if (width < 16 || height < 8 || depth < 1 || depth > 8) return FALSE;
    if (tw < width) tw = width;
    if (th < height) th = height;
    tw = (tw + 15) & ~15L;
    _dash_close_screen();
    if (_dash_screen) return FALSE;                 /* una que no es nuestra, o pública y en uso */
    if (!_dash_ppc_game_open(width, height, tw, th, 1)) return FALSE;
    _dash_scr_depth = depth;
    _dash_scroll_win_open();
    return TRUE;
}

static void _dash_bar_rethink(void) { }

static void _dash_bar_remove(void) {
    _dash_bar_lines = 0;
    _dash_bar_bm = NULL;
}

static BOOL _dash_scroll_bar_set(struct BitMap *bar, LONG lines) {
    LONG w, h;
    if (!_dash_screen || !_dash_scr_bm[0]) return FALSE;
    _dash_bar_remove();
    if (lines <= 0) return TRUE;
    if (!bar || lines >= _dash_scr_h) return FALSE;
    w = GetBitMapAttr(bar, BMA_WIDTH);
    h = GetBitMapAttr(bar, BMA_HEIGHT);
    if (w < _dash_scr_w || h < lines) return FALSE;
    _dash_bar_bm = bar;
    _dash_bar_lines = lines;
    if (!_dash_scr_db) _dash_ppc_present(_dash_scr_bm[0]);
    return TRUE;
}

/* (con doble buffer se ve en el siguiente screen_flip) */
static void _dash_cfx_changed(void) {
    if (_dash_cfx_on && !_dash_scr_db && _dash_scr_bm[0]) _dash_ppc_present(_dash_scr_bm[0]);
}

static void _dash_cfx_now(void) { }

static void _dash_cfx_closed(void) {
    _dash_cfx_on = FALSE;
    _dash_back_bm = NULL;
    _dash_scr_dpf = FALSE;
    _dash_back_x = _dash_back_y = 0;
    _dash_nstrips = _dash_nrast = 0;
    _dash_flash_level = 0;
    _dash_shake_x = _dash_shake_y = 0;
}

static BOOL _dash_cfx_begin(void) {
    if (!_dash_screen || !_dash_scr_bm[0]) return FALSE;
    _dash_cfx_on = TRUE;
    _dash_cfx_closed_hook = _dash_cfx_closed;
    return TRUE;
}

static BOOL _dash_scroll_back_set(struct BitMap *bm, LONG w, LONG h) {
    LONG d = _dash_scr_depth;
    if (!_dash_screen || !_dash_scr_bm[0]) return FALSE;
    if (bm) {
        LONG bd = GetBitMapAttr(bm, BMA_DEPTH);
        if (bd < 1 || bd > d || d > bd + 1 || d > 3 || w < _dash_scr_w || h < _dash_scr_h) return FALSE;
        _dash_cfx_begin();
    } else if (!_dash_back_bm) {
        return TRUE;
    }
    _dash_back_bm = bm;
    _dash_scr_dpf = bm != NULL;
    _dash_back_w = w;
    _dash_back_h = h;
    if (_dash_back_x > w - _dash_scr_w) _dash_back_x = w - _dash_scr_w;
    if (_dash_back_y > h - _dash_scr_h) _dash_back_y = h - _dash_scr_h;
    if (_dash_back_x < 0) _dash_back_x = 0;
    if (_dash_back_y < 0) _dash_back_y = 0;
    _dash_cfx_changed();
    return TRUE;
}

/* w puntos de la fila y de bm desde la columna x, un byte cada uno: de 8 bits (con su memoria a la vista: base) o por
   planos. Lo que cae fuera del bitmap, 0 */
static void _dash_ppc_row(struct BitMap *bm, UBYTE *base, ULONG bpr, LONG bw, LONG bh, LONG x, LONG y, LONG w,
                          UBYTE *out) {
    LONG p, i, n = w;
    if (y < 0 || y >= bh || x < 0 || x >= bw) { memset(out, 0, w); return; }
    if (n > bw - x) { n = bw - x; memset(out + n, 0, w - n); }
    if (base) { memcpy(out, base + y * bpr + x, n); return; }
    memset(out, 0, n);
    for (p = 0; p < bm->Depth; p++) {
        UBYTE *s = bm->Planes[p] + y * bm->BytesPerRow + (x >> 3), m = 0x80 >> (x & 7), b = 1 << p, v = *s++;
        for (i = 0; i < n; i++) {
            if (v & m) out[i] |= b;
            if (!(m >>= 1)) { m = 0x80; v = *s++; }
        }
    }
}

/* Un color 0xRRGGBB como se escribe en la pantalla */
static ULONG _dash_ppc_color(ULONG c, ULONG fmt) {
    ULONG r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, v;
    switch (fmt) {
        case 7: return b << 16 | g << 8 | r;                                    /* A8B8G8R8 */
        case 8: return r << 24 | g << 16 | b << 8;                              /* R8G8B8A8 */
        case 9: return b << 24 | g << 16 | r << 8;                              /* B8G8R8A8 */
        case 10: return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;                /* R5G6B5 */
        case 11: return (r >> 3) << 10 | (g >> 3) << 5 | b >> 3;                /* R5G5B5 */
        case 4: v = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; return (v & 255) << 8 | v >> 8;
        case 5: v = (r >> 3) << 10 | (g >> 3) << 5 | b >> 3; return (v & 255) << 8 | v >> 8;
    }
    return c;                                                                    /* A8R8G8B8 */
}

/* Compone la imagen (bm, con la ventana del scroll y los efectos) y la enseña ampliada */
static void _dash_ppc_present(struct BitMap *bm) {
    static UBYTE row[4096], back[4096];
    static ULONG line[4096];
    ULONG base_pal[256], pal[256], t[768], bpr = 0, sbpr = 0, bbpr = 0, kbpr = 0, fmt = 0, f0 = 0;
    UBYTE *dst, *src, *bbase = NULL, *kbase = NULL;
    APTR ld, ls, lb = NULL, lk = NULL;
    struct BitMap *scr, *bar = _dash_bar_bm, *kb = _dash_back_bm;
    struct ColorMap *cm;
    LONG w = _dash_scr_w, h = _dash_scr_h, z = _dash_ppc_zoom, hb = bar ? h - _dash_bar_lines : h, y, i, n, bpp;
    LONG dx = _dash_shake_x, dy = _dash_shake_y, P = _dash_scr_period, fx = _dash_scr_x + dx, ir = 0, is = 0;
    LONG sx = -1, sy = -1, sl = 0;
    BOOL was_bar = FALSE;
    if (!_dash_screen || !bm || !_dash_ppc_last || w > 4096) return;
    scr = _dash_screen->RastPort.BitMap;
    cm = _dash_screen->ViewPort.ColorMap;
    n = cm && cm->Count < 256 ? cm->Count : 256;
    memset(t, 0, sizeof t);
    if (cm) GetRGB32(cm, 0, n, t);
    for (i = 0; i < 256; i++)
        base_pal[i] = (t[i * 3] >> 8 & 0xFF0000) | (t[i * 3 + 1] >> 16 & 0xFF00) | t[i * 3 + 2] >> 24;
    if (!_dash_ppc_lock(bm, &ls, &src, &sbpr, &f0)) return;
    if (bar && !(GetBitMapAttr(bar, BMA_FLAGS) & BMF_STANDARD) && !_dash_ppc_lock(bar, &lb, &bbase, &bbpr, &f0)) hb = h;
    if (kb && !(GetBitMapAttr(kb, BMA_FLAGS) & BMF_STANDARD) && !_dash_ppc_lock(kb, &lk, &kbase, &kbpr, &f0)) kb = NULL;
    if (!_dash_ppc_lock(scr, &ld, &dst, &bpr, &fmt)) goto out;
    bpp = fmt == 4 || fmt == 5 || fmt == 10 || fmt == 11 ? 2 : 4;
    for (i = 0; i < 256; i++) {
        if (_dash_flash_level > 0) base_pal[i] = _dash_cfx_mix(base_pal[i], _dash_flash_rgb, _dash_flash_level);
        pal[i] = base_pal[i] = _dash_ppc_color(base_pal[i], fmt);
    }
    if (fx < 0) fx = (P > 0 && fx + P + w <= _dash_scr_tw) ? fx + P : 0;
    if (fx > _dash_scr_tw - w) fx = (P > 0 && fx - P >= 0) ? fx - P : _dash_scr_tw - w;
    for (y = 0; y < h; y++) {
        LONG cl = y - dy;                            /* la línea de la imagen que se ve en y */
        ULONG *prev = _dash_ppc_last + y * w;
        if (y >= hb) {                               /* el marcador, con los colores de la paleta */
            if (!was_bar) { was_bar = TRUE; memcpy(pal, base_pal, sizeof pal); }
            _dash_ppc_row(bar, bbase, bbpr, w, _dash_bar_lines, 0, y - hb, w, row);
        } else {
            while (ir < _dash_nrast && _dash_rast_line[ir] <= cl) {
                ULONG c = _dash_rast_rgb[ir];
                if (_dash_flash_level > 0) c = _dash_cfx_mix(c, _dash_flash_rgb, _dash_flash_level);
                pal[_dash_rast_idx[ir++] & 255] = _dash_ppc_color(c, fmt);
            }
            while (is < _dash_nstrips && _dash_strip_line[is] <= cl) {
                sx = _dash_strip_x[is];
                sy = _dash_strip_y[is];
                sl = _dash_strip_line[is++];
            }
            if (cl < 0 || cl >= h) {
                memset(row, 0, w);
            } else {
                LONG x = fx, r = _dash_scr_y + cl;
                if (!kb && sx >= 0) {                /* una franja del propio campo */
                    x = sx + dx;
                    if (x > _dash_scr_tw - w) x = _dash_scr_tw - w;
                    if (x < 0) x = 0;
                    if (sy >= 0) r = sy + cl - sl;
                }
                _dash_ppc_row(bm, src, sbpr, _dash_scr_tw, _dash_scr_th, x, r, w, row);
                if (kb) {                            /* dos campos: el 0 de delante deja ver el de detrás (8 a 15) */
                    LONG bx = (sx >= 0 ? sx : _dash_back_x) + dx, br = sx >= 0 && sy >= 0 ? sy + cl - sl : _dash_back_y + cl;
                    if (bx > _dash_back_w - w) bx = _dash_back_w - w;
                    if (bx < 0) bx = 0;
                    _dash_ppc_row(kb, kbase, kbpr, _dash_back_w, _dash_back_h, bx, br, w, back);
                    for (i = 0; i < w; i++) {
                        row[i] &= 7;
                        if (!row[i] && (back[i] & 7)) row[i] = 8 | (back[i] & 7);
                    }
                }
            }
        }
        for (n = 0; n < _dash_ppc_nput; n++) {       /* los de sprite_put: colores 17 a 19 */
            LONG id = _dash_ppc_put[n].shape, r = y - (_dash_ppc_put[n].y + dy), x = _dash_ppc_put[n].x - dx, b;
            UWORD *s = _dash_mux_shape[id];
            if (!s || r < 0 || r >= _dash_mux_sh_h[id]) continue;
            for (s += r * 8, b = 0; b < _dash_mux_w; b++) {
                UWORD m = 0x8000 >> (b & 15);
                LONG v = ((s[b >> 4] & m) ? 1 : 0) | ((s[4 + (b >> 4)] & m) ? 2 : 0);
                if (v && x + b >= 0 && x + b < w) row[x + b] = 16 + v;
            }
        }
        for (i = 0; i < w; i++) line[i] = pal[row[i]];
        if (!memcmp(line, prev, w * 4)) continue;    /* la misma que la última vez */
        memcpy(prev, line, w * 4);
        for (n = 0; n < z; n++) {
            UBYTE *d = dst + (_dash_ppc_y0 + y * z + n) * bpr + _dash_ppc_x0 * bpp;
            LONG k;
            if (bpp == 4) {
                ULONG *o = (ULONG *)d;
                if (z == 1) memcpy(o, line, w * 4);
                else if (z == 2) for (i = 0; i < w; i++, o += 2) o[0] = o[1] = line[i];
                else for (i = 0; i < w; i++) for (k = 0; k < z; k++) *o++ = line[i];
            } else {
                UWORD *o = (UWORD *)d;
                for (i = 0; i < w; i++) for (k = 0; k < z; k++) *o++ = (UWORD)line[i];
            }
        }
    }
    _dash_ppc_unlock(scr, ld);
out:
    if (lk) _dash_ppc_unlock(kb, lk);
    if (lb) _dash_ppc_unlock(bar, lb);
    _dash_ppc_unlock(bm, ls);
}

/* sprite_mux y sprite_put: sin sprites de hardware no hay un máximo por línea; los pone _dash_ppc_present */
static LONG _dash_sprite_mux(LONG width) {
    _dash_ppc_nput = 0;
    _dash_mux_w = _dash_mux_nch = 0;
    if ((width != 16 && width != 32 && width != 64) || !_dash_screen || !_dash_scr_bm[0]) return 0;
    _dash_mux_w = width;
    return _dash_mux_nch = 7;
}

static BOOL _dash_sprite_put(LONG shape, LONG x, LONG y) {
    if (!_dash_mux_nch || !_dash_screen || shape < 0 || shape >= _DASH_MUX_SHAPES || !_dash_mux_shape[shape] ||
        _dash_ppc_nput >= 128) return FALSE;
    _dash_ppc_put[_dash_ppc_nput].shape = (WORD)shape;
    _dash_ppc_put[_dash_ppc_nput].x = (WORD)x;
    _dash_ppc_put[_dash_ppc_nput++].y = (WORD)y;
    return TRUE;
}

static BOOL _dash_mux_shape_set(LONG id, struct BitMap *bm, LONG sx, LONG w, LONG h, LONG bw) {
    struct RastPort rp;
    LONG r, i;
    UWORD *d;
    ULONG size;
    if (id < 0 || id >= _DASH_MUX_SHAPES || !bm || h < 1 || w < 1 || h > 256) return FALSE;
    size = (ULONG)h << 4;
    if (_dash_mux_shape[id]) FreeMem(_dash_mux_shape[id], _dash_mux_sh_size[id]);
    _dash_mux_shape[id] = NULL;
    if (!(d = (UWORD *)AllocMem(size, MEMF_PUBLIC | MEMF_CLEAR))) return FALSE;
    if (w > 64) w = 64;
    InitRastPort(&rp);
    rp.BitMap = bm;
    for (r = 0; r < h; r++)
        for (i = 0; i < w && sx + i < bw; i++) {
            LONG v = ReadPixel(&rp, sx + i, r);
            if (v & 1) d[r * 8 + (i >> 4)] |= 0x8000 >> (i & 15);
            if (v & 2) d[r * 8 + 4 + (i >> 4)] |= 0x8000 >> (i & 15);
        }
    _dash_mux_shape[id] = d;
    _dash_mux_sh_h[id] = (UWORD)h;
    _dash_mux_sh_size[id] = size;
    return TRUE;
}

/* El tamaño que pidió el juego, no el de la pantalla donde se amplía */
static LONG _dash_screen_dim(BOOL height) {
    struct Screen *s;
    LONG r;
    if (_dash_screen && _dash_scr_bm[0]) return height ? _dash_scr_h : _dash_scr_w;
    if (_dash_screen) return height ? _dash_screen->Height : _dash_screen->Width;
    if (_dash_win) return height ? _dash_win->WScreen->Height : _dash_win->WScreen->Width;
    if (!(s = LockPubScreen(NULL))) return height ? 256 : 640;
    r = height ? s->Height : s->Width;
    UnlockPubScreen(NULL, s);
    return r;
}

/* Los botones del ratón (0x4000 el izquierdo, 0x2000 el derecho, 0x1000 el del medio): los de input.device */
static ULONG _dash_ppc_buttons(void) {
    struct Device *InputBase;
    if (!_dash_input_init()) return 0;
    InputBase = (APTR)dash_device_base((APTR)(_dash_in_io->io_Device), "input");
    return PeekQualifier();
}

static BOOL _dash_check_lmb(void) { return (_dash_ppc_buttons() & 0x4000) != 0; }

static BOOL _dash_check_rmb(void) { return (_dash_ppc_buttons() & 0x2000) != 0; }

static BOOL _dash_check_esc(void) { return _dash_key_down(0x45); }

static struct Screen *_dash_pen_screen(void) {
    if (_dash_rp && _dash_rp->Layer && _dash_rp->Layer->Window)
        return ((struct Window *)_dash_rp->Layer->Window)->WScreen;
    if (_dash_screen && (_dash_rp == &_dash_screen->RastPort || _dash_rp == &_dash_ppc_rp || _dash_rp == &_dash_dbuf_rp))
        return _dash_screen;
    if (!_dash_pub_screen) _dash_pub_screen = LockPubScreen(NULL);
    return _dash_pub_screen;
}

/* (el blitter programado a mano: nunca) */
static BOOL _dash_bm_chip(struct BitMap *bm) { (void)bm; return FALSE; }

/* El haz: por el reloj, una imagen de 313 líneas cada 20 ms */
static ULONG _dash_ppc_lines(void) {
    static double por_linea = 0;
    static unsigned long long t0;
    ULONG h, l, h2;
    unsigned long long t;
    do __asm__ volatile ("mftbu %0\n mftb %1\n mftbu %2" : "=r" (h), "=r" (l), "=r" (h2)); while (h != h2);
    t = (unsigned long long)h << 32 | l;
    if (por_linea == 0) {
        unsigned long long f = 0;
#ifdef __amigaos4__
        GetCPUInfoTags(GCIT_TimeBaseSpeed, (ULONG)&f, TAG_DONE);
#else
        NewGetSystemAttrs(&f, sizeof f, SYSTEMINFOTYPE_TBCLOCKFREQUENCY, TAG_DONE);
#endif
        if (!f) f = 33333333;
        por_linea = (double)f / (50 * 313);
        t0 = t;
    }
    return (ULONG)((double)(t - t0) / por_linea);
}

static LONG _dash_beam_line(void) { return _dash_ppc_lines() % 313; }

static LONG _dash_beam_lines(void) { return 313; }

static LONG _dash_vblank_count(void) {
    static ULONG first;
    static BOOL on = FALSE;
    ULONG n = _dash_ppc_lines() / 313;
    if (!on) { on = TRUE; first = n; }
    return (LONG)(n - first);
}

static BOOL _dash_mouse_button(LONG btn) {
    return btn >= 0 && btn < 3 && (_dash_ppc_buttons() & (btn == 0 ? 0x4000 : btn == 1 ? 0x2000 : 0x1000)) != 0;
}

/* mouse_dx y mouse_dy: lo que cuenta el ratón, también en el borde de la pantalla. Un mirón en input.device suma sus
   movimientos */
static struct InputEvent *_dash_ppc_mouse(struct InputEvent *ie, APTR data) {
    struct InputEvent *e;
    LONG *m = (LONG *)data;
    for (e = ie; e; e = e->ie_NextEvent)
        if (e->ie_Class == IECLASS_RAWMOUSE && (e->ie_Qualifier & IEQUALIFIER_RELATIVEMOUSE)) {
            m[0] += e->ie_X;
            m[1] += e->ie_Y;
        }
    return ie;
}

static void _dash_ppc_mouse_hook(BOOL on) {
    static struct Interrupt h;
    static BOOL puesto = FALSE;
    if (on == puesto || !_dash_input_init()) return;
    h.is_Node.ln_Pri = 90;                          /* (antes que Intuition, a 50) */
    h.is_Node.ln_Name = (char *)"dash mouse_dx";
    h.is_Code = (void (*)())_dash_ppc_mouse;
    h.is_Data = _dash_ppc_moved;
    _dash_in_io->io_Command = on ? IND_ADDHANDLER : IND_REMHANDLER;
    _dash_in_io->io_Data = &h;
    DoIO((struct IORequest *)_dash_in_io);
    puesto = on;
}

static void _dash_ppc_mouse_off(void) { _dash_ppc_mouse_hook(FALSE); }

static LONG _dash_mouse_delta(LONG i) {
    static BOOL first = TRUE;
    LONG r;
    if (first) {
        first = FALSE;
        _dash_ppc_mouse_hook(TRUE);
        _dash_atexit(_dash_ppc_mouse_off);
    }
    r = _dash_ppc_moved[i];
    _dash_ppc_moved[i] -= r;
    return r;
}

/* El joystick o el mando: lowlevel.library (en OS4, los que AmigaInput tenga puestos). Las direcciones, en la palabra
   que descifran _dash_joy_dir_x y _dash_joy_dir_y */
static ULONG _dash_ppc_pad(LONG port) {
    static BOOL tried = FALSE;
    ULONG v;
    if (!tried) {
        tried = TRUE;
        LowLevelBase = OpenLibrary((CONST_STRPTR)"lowlevel.library", 40);
    }
    if (!LowLevelBase || port < 0 || port > 1) return 0;
    v = ReadJoyPort(port);
    return (v & JP_TYPE_MASK) == JP_TYPE_GAMECTLR || (v & JP_TYPE_MASK) == JP_TYPE_JOYSTK ? v : 0;
}

static UWORD _dash_joy_dat(LONG port) {
    ULONG v = _dash_ppc_pad(port);
    UWORD d = 0;
    if (v & JPF_JOY_RIGHT) d |= 0x0002;
    if (v & JPF_JOY_LEFT) d |= 0x0200;
    if (v & JPF_JOY_DOWN) d ^= (d & 2) ? 0 : 1;
    else if (d & 2) d |= 1;
    if (v & JPF_JOY_UP) d ^= (d & 0x200) ? 0 : 0x100;
    else if (d & 0x200) d |= 0x100;
    return d;
}

static BOOL _dash_joy_button(LONG port) {
    if (port == 0 && _dash_mouse_button(0)) return TRUE;
    return (_dash_ppc_pad(port) & JPF_BUTTON_RED) != 0;
}

/* ---- el sonido. En el Amiga clásico lo hacen los cuatro canales de Paula (audio.device para sound_*, los registros
   para music_*). Aquí un proceso mezcla cuatro canales iguales (_dash_pa) en trozos de 20 ms, de 16 bits y estéreo, y
   los da a ahi.device; antes de cada trozo da el paso del reproductor de módulos, que en el clásico va en el VBlank ---- */
static LONG _dash_audio_clock(void) { return 3546895; }

/* n puntos de los cuatro canales en out (izquierda y derecha): el 0 y el 3 a la izquierda, el 1 y el 2 a la derecha, con
   un cuarto en el otro lado (en unos auriculares, del todo separados cansan) */
static void _dash_ppc_mix(WORD *out, LONG n) {
    static LONG sum[2 * (DASH_PA_HZ / 50)];
    LONG c, i;
    memset(sum, 0, n * 2 * sizeof(LONG));
    Forbid();
    for (c = 0; c < 4; c++) {
        BYTE *p = _dash_pa[c].p;
        ULONG len = _dash_pa[c].len, pos = _dash_pa[c].pos, frac = _dash_pa[c].frac, step;
        LONG vol = _dash_pa[c].vol, side = c == 1 || c == 2;
        if (!_dash_pa[c].on || !p || len < 2 || _dash_pa[c].per < 1) continue;
        step = (ULONG)(3546895.0 * 65536.0 / DASH_PA_HZ / _dash_pa[c].per);
        for (i = 0; i < n; i++) {
            LONG a, b, v;
            while (pos >= len) {
                if (_dash_pa[c].cycles && !--_dash_pa[c].cycles) { _dash_pa[c].on = FALSE; break; }
                pos -= len;
                if (_dash_pa[c].rp) {
                    p = _dash_pa[c].p = _dash_pa[c].rp;
                    len = _dash_pa[c].len = _dash_pa[c].rlen;
                    if (pos >= len) pos %= len;
                }
            }
            if (!_dash_pa[c].on) break;
            a = p[pos];
            b = pos + 1 < len ? p[pos + 1] : a;
            v = (a * 256 + ((b - a) * (LONG)(frac >> 8))) * vol >> 9;      /* (+-8128 a volumen 64) */
            sum[i * 2 + side] += v * 3;
            sum[i * 2 + (side ^ 1)] += v;
            frac += step;
            pos += frac >> 16;
            frac &= 0xFFFF;
        }
        _dash_pa[c].pos = pos;
        _dash_pa[c].frac = frac;
    }
    Permit();
    for (i = 0; i < n * 2; i++) {
        LONG v = sum[i] >> 1;
        out[i] = (WORD)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}

static void _dash_ppc_mixer(void) {
    static WORD buf[2][2 * (DASH_PA_HZ / 50)];
    struct MsgPort *port = CreateMsgPort();
    struct AHIRequest *io[2] = {NULL, NULL};
    BOOL open = FALSE, sent[2] = {FALSE, FALSE};
    LONG k = 0;
    if (port && (io[0] = (struct AHIRequest *)CreateIORequest(port, sizeof(struct AHIRequest))) &&
        (io[1] = (struct AHIRequest *)CreateIORequest(port, sizeof(struct AHIRequest)))) {
        BYTE bad = 1;
        for (k = 0; k < 4 && bad; k++) {            /* (la primera unidad con una salida elegida en sus preferencias) */
            io[0]->ahir_Version = 4;
            bad = OpenDevice((CONST_STRPTR)"ahi.device", k, (struct IORequest *)io[0], 0);
        }
        k = 0;
        if (!bad) {
            struct MsgPort *own = io[1]->ahir_Std.io_Message.mn_ReplyPort;
            open = TRUE;
            CopyMem(io[0], io[1], sizeof(struct AHIRequest));
            io[1]->ahir_Std.io_Message.mn_ReplyPort = own;
        }
    }
    if (open) {
        _dash_pa_state = 2;
        while (!_dash_pa_quit) {
            struct AHIRequest *r = io[k];
            if (sent[k]) WaitIO((struct IORequest *)r);
            if (_dash_pa_mod) { Forbid(); _dash_mod_vblank(); Permit(); }
            _dash_ppc_mix(buf[k], DASH_PA_HZ / 50);
            r->ahir_Std.io_Message.mn_Node.ln_Pri = 0;
            r->ahir_Std.io_Command = CMD_WRITE;
            r->ahir_Std.io_Data = buf[k];
            r->ahir_Std.io_Length = sizeof buf[k];
            r->ahir_Std.io_Offset = 0;
            r->ahir_Frequency = DASH_PA_HZ;
            r->ahir_Type = AHIST_S16S;
            r->ahir_Volume = 0x10000;
            r->ahir_Position = 0x8000;
            r->ahir_Link = sent[k ^ 1] ? io[k ^ 1] : NULL;
            SendIO((struct IORequest *)r);
            sent[k] = TRUE;
            k ^= 1;
        }
        for (k = 0; k < 2; k++)
            if (sent[k]) { AbortIO((struct IORequest *)io[k]); WaitIO((struct IORequest *)io[k]); }
        CloseDevice((struct IORequest *)io[0]);
    }
    if (io[1]) DeleteIORequest((struct IORequest *)io[1]);
    if (io[0]) DeleteIORequest((struct IORequest *)io[0]);
    if (port) DeleteMsgPort(port);
    Forbid();                                       /* (hasta que el proceso acabe: su código es del programa) */
    _dash_pa_state = 0;
}

static BOOL _dash_audio_open(void) {
    static BOOL failed = FALSE;
    if (_dash_pa_state == 2) return TRUE;
    if (failed) return FALSE;                       /* (sin ahi.device o sin modo de sonido: en silencio) */
    _dash_pa_quit = FALSE;
    _dash_pa_state = 1;
    if (!CreateNewProcTags(NP_Entry, (ULONG)_dash_ppc_mixer, NP_Name, (ULONG)"dash sonido", NP_Priority, 20,
                           NP_StackSize, 65536, TAG_DONE)) _dash_pa_state = 0;
    while (_dash_pa_state == 1) Delay(1);
    failed = _dash_pa_state != 2;
    return !failed;
}

static void _dash_sound_stop(LONG ch) {
    if (ch < 0 || ch > 3 || !_dash_abusy[ch]) return;
    Forbid();
    _dash_pa[ch].on = FALSE;
    _dash_abusy[ch] = FALSE;
    Permit();
}

static BOOL _dash_sound_playing(LONG ch) {
    if (ch < 0 || ch > 3 || !_dash_abusy[ch]) return FALSE;
    if (_dash_pa[ch].on) return TRUE;
    _dash_abusy[ch] = FALSE;
    return FALSE;
}

static void _dash_audio_write(LONG ch, BYTE *data, LONG length, LONG period, LONG cycles) {
    if (ch < 0 || ch > 3 || !data || length < 2 || !_dash_audio_open()) return;
    Forbid();
    _dash_pa[ch].p = data;
    _dash_pa[ch].len = length;
    _dash_pa[ch].pos = _dash_pa[ch].frac = 0;
    _dash_pa[ch].rp = NULL;
    _dash_pa[ch].cycles = cycles;
    _dash_pa[ch].per = _dash_aperiod[ch] = period < 20 ? 20 : period;     /* (sin el tope de Paula, 124) */
    _dash_pa[ch].vol = _dash_avol[ch];
    _dash_pa[ch].on = TRUE;
    _dash_abusy[ch] = TRUE;
    Permit();
    _dash_sfx_pri[ch] = 0x7FFFFFFF;
}

static void _dash_sound_free(LONG id) {
    _DashSound *snd = _dash_sound_get(id);
    LONG c;
    if (!snd) return;
    for (c = 0; c < 4; c++) if (_dash_abusy[c] && _dash_pa[c].p == snd->data) _dash_sound_stop(c);
    FreeMem(snd->data, snd->length);
    snd->data = NULL;
}

static void _dash_audio_pervol(LONG ch) {
    if (ch < 0 || ch > 3 || !_dash_abusy[ch]) return;
    _dash_pa[ch].per = _dash_aperiod[ch];
    _dash_pa[ch].vol = _dash_avol[ch];
}

static void _dash_sound_cleanup(void) {
    LONG i;
    _dash_pa_mod = FALSE;
    _dash_pa_quit = TRUE;
    while (_dash_pa_state) Delay(1);
    for (i = 0; i < 4; i++) _dash_abusy[i] = _dash_pa[i].on = FALSE;
    for (i = 0; i < _DASH_MAX_SOUNDS; i++) _dash_sound_free(i);
    if (_dash_tone_wave) { FreeMem(_dash_tone_wave, 32); _dash_tone_wave = NULL; }
}

/* (en el proceso del sonido, con Forbid) */
static void _dash_mod_hw(LONG *periods) {
    LONG c;
    for (c = 0; c < 4; c++) {
        _DashModChan *ch = &_dash_mod_ch[c];
        if (_dash_sfx_lock & (1 << c)) {            /* (sound_fx: el canal vuelve cuando su efecto acaba) */
            if (!_dash_abusy[c] || _dash_pa[c].on) { ch->trigger = FALSE; continue; }
            _dash_sfx_lock &= (UWORD)~(1 << c);
            _dash_abusy[c] = FALSE;
        }
        if (ch->trigger && ch->smp && ch->smp->length > 2) {
            _DashModSample *s = ch->smp;
            ULONG off = ch->offset < s->length ? ch->offset : 0;
            _dash_pa[c].p = s->data + off;
            _dash_pa[c].len = s->length - off;
            _dash_pa[c].pos = _dash_pa[c].frac = 0;
            _dash_pa[c].rp = s->loop_len > 2 ? s->data + s->loop_start : _dash_mod_silence;
            _dash_pa[c].rlen = s->loop_len > 2 ? s->loop_len : 2;
            _dash_pa[c].cycles = 0;
            _dash_pa[c].on = TRUE;
            ch->trigger = FALSE;
        }
        _dash_pa[c].per = periods[c];
        _dash_pa[c].vol = (ch->vol * _dash_mod_master) >> 6;
    }
}

static void _dash_mod_silence_hw(void) {
    LONG c;
    Forbid();
    for (c = 0; c < 4; c++) if (!(_dash_sfx_lock & (1 << c)) && !_dash_abusy[c]) _dash_pa[c].on = FALSE;
    Permit();
    _dash_sfx_music = 0;
}

static void _dash_music_stop(void) {
    _dash_pa_mod = FALSE;
    _dash_mod_playing = FALSE;
    _dash_mod_paused = FALSE;
    _dash_mod_silence_hw();
}

static void _dash_music_play(void) {
    LONG c;
    if (!_dash_mod || !_dash_audio_open()) return;
    for (c = 0; c < 4; c++) _dash_sound_stop(c);
    _dash_music_stop();
    memset(_dash_mod_ch, 0, sizeof(_dash_mod_ch));
    _dash_mod_pos = _dash_mod_row = _dash_mod_tick = _dash_mod_acc = 0;
    _dash_mod_speed = 6;
    _dash_mod_bpm = 125;
    _dash_mod_jump = _dash_mod_break = -1;
    _dash_mod_playing = TRUE;
    _dash_sfx_lock = 0;
    _dash_sfx_music = 15;
    _dash_pa_mod = TRUE;
}

/* ---- el depurador (DEBUGGER_RUNTIME de codegen.py). En PowerPC una parada no es un TRAP: el NOP de la línea se cambia
   por un bl al trozo que el programa lleva para esto (tppc_ops.c, debug_hook), y ese salta a _dbg_user_stop (abajo),
   que guarda los registros y llama a _dbg_stopped. regs: r0-r31, el CR y la dirección de vuelta ---- */

/* La marca de los datos del programa cargado: su código, sus datos, _dash_quit y el sitio del salto */
static BOOL _dash_ppc_dbg_mark(void) {
    BPTR seg = _dbg.seg, next;
    while (seg) {
        ULONG *p = NULL, *end, size = 0;
        next = 0;
        GetSegListInfoTags(seg, GSLI_SectionData, &p, GSLI_SectionSize, &size, GSLI_NextSegment, &next, TAG_DONE);
        p = (ULONG *)(((ULONG)p + 3) & ~3UL);
        for (end = p + size / 4; p && p + 7 <= end; p++)
            if (p[0] == 0x44415348 && !memcmp(p, "DASH-DBG-", 9) && !strcmp((char *)p + 9, "HOOK-1")) {
                _dbg.code = p[4];
                _dbg.quit = p[5] - p[4];
                _dbg.data = (ULONG)p - _dbg.mark;
                p[6] = (ULONG)_dbg_user_stop;
                return TRUE;
            }
        seg = next;
    }
    return FALSE;
}

/* El código se carga en páginas de solo lectura: mientras se depura, también se puede escribir */
static void _dash_ppc_dbg_unlock(void) {
#ifdef __amigaos4__
    struct MMUIFace *IMMU = (struct MMUIFace *)GetInterface((struct Library *)SysBase, "mmu", 1, NULL);
    ULONG at = _dbg.code & ~4095UL, end = _dbg.code + _dbg.lines[_dbg.nlines - 1].off + 4;
    if (!IMMU) return;
    for (; at < end; at += 4096) {
        APTR st = SuperState();
        ULONG a = GetMemoryAttrs((APTR)at, 0);
        if (!(a & MEMATTRF_NOT_MAPPED) && (a & MEMATTRF_RW_MASK) != MEMATTRF_READ_WRITE)
            SetMemoryAttrs((APTR)at, 4096, (a & ~(MEMATTRF_RW_MASK | MEMATTRF_REFERENCED | MEMATTRF_CHANGED)) | MEMATTRF_READ_WRITE);
        if (st) UserState(st);
    }
    DropInterface((struct Interface *)IMMU);
#endif
}

static void _dbg_patch(LONG i, UWORD op) {
    ULONG *at = (ULONG *)(_dbg.code + _dbg.lines[i].off);
    ULONG v = op == _DBG_TRAP ? 0x48000001UL | ((_dbg.stub - _dbg.lines[i].off) & 0x03FFFFFCUL) : 0x60000000UL;
    if (*at != v) *(volatile ULONG *)at = v;
}

void _dbg_stopped(ULONG *regs) {
    ULONG pc = regs[33] - 4;
    LONG i = _dbg_line_at(pc);
    if (_dbg.kill) {
        /* acabar: a _dash_quit(20) del programa, con su limpieza de siempre */
        regs[33] = _dbg.code + _dbg.quit;
        regs[3] = 20;
        return;
    }
    if (i < 0) return;
    switch (_dbg.mode) {
    case DBG_CONT: if (!_dbg.bp[i]) return; break;
    case DBG_STEP: break;
    /* (por el marco, r31, la pila de quien la llamó) */
    case DBG_NEXT: if (regs[31] < _dbg.ref_a5 && !_dbg.bp[i]) return; break;
    case DBG_OUT: if (regs[31] <= _dbg.ref_a5 && !_dbg.bp[i]) return; break;
    }
    _dbg.regs = regs;
    _dbg.a7 = (ULONG)(regs - 2) + 160;
    _dbg.pc = pc;
    _dbg.at = i;
    _dbg.state = DBG_STOPPED;
    Signal(_dbg.owner, _dbg.owner_mask);
    Wait(_dbg.child_mask);
    _dbg.regs = NULL;
    _dbg.at = -1;
    if (_dbg.kill) {
        regs[33] = _dbg.code + _dbg.quit;
        regs[3] = 20;
    }
}

static void _dbg_child(void) {
    struct Task *me = FindTask(NULL);
    BYTE sig = AllocSignal(-1);
    LONG rc;
    _dbg.child_mask = sig >= 0 ? 1UL << sig : SIGBREAKF_CTRL_F;
    _dbg.child = me;
    _dbg.state = DBG_PAUSED;
    Signal(_dbg.owner, _dbg.owner_mask);
    Wait(_dbg.child_mask);
    _dbg.state = DBG_RUNNING;
    SetProgramName((STRPTR)_dbg.path);
    rc = RunCommand(_dbg.seg, 262144, (STRPTR)_dbg.args, strlen(_dbg.args));
    if (sig >= 0) FreeSignal(sig);
    Forbid();                            /* (acabado del todo solo cuando ya ha salido de este código) */
    _dbg.rc = rc;
    _dbg.state = DBG_ENDED;
    Signal(_dbg.owner, _dbg.owner_mask);
}

/* Un registro del programa parado, por el papel que hacen en Dash los del 68000: d0-d7, a0-a7 y el PC */
static LONG _dash_dbg_reg(LONG n) {
    static const UBYTE r[15] = {3, 4, 14, 15, 16, 17, 18, 19, 11, 12, 30, 20, 21, 31, 22};
    if (_dbg.state != DBG_STOPPED || !_dbg.regs) return 0;
    if (n >= 0 && n < 15) return _dbg.regs[r[n]];
    if (n == 15) return _dbg.a7;
    if (n == 16) return _dbg.pc;
    return 0;
}

/* ---- al final ---- */

/* (desde el trozo del programa: r1 bajado 160, con r0 en 8 y r5 en 28; r0, la vuelta) */
__asm__(
"       .section .text._dbg_user_stop,\"ax\"\n"
"       .align 2\n"
"       .globl _dbg_user_stop\n"
"_dbg_user_stop:\n"
"       stw 0,140(1)\n"
"       stw 2,16(1)\n"
"       stw 3,20(1)\n"
"       stw 4,24(1)\n"
"       stmw 6,32(1)\n"
"       addi 0,1,160\n"
"       stw 0,12(1)\n"
"       mfcr 0\n"
"       stw 0,136(1)\n"
"       addi 3,1,8\n"
"       bl _dbg_stopped\n"
"       lwz 0,136(1)\n"
"       mtcrf 255,0\n"
"       lwz 0,140(1)\n"
"       mtlr 0\n"
"       lwz 3,20(1)\n"
"       lwz 4,24(1)\n"
"       lwz 5,28(1)\n"
"       lmw 6,32(1)\n"
"       lwz 0,8(1)\n"
"       addi 1,1,160\n"
"       blr\n"
"       .previous\n"
);

/* las interfaces de lo que abre el runtime: en qué global va la de cada librería, y cuántas veces está abierta */
struct Library *LayersBase;
struct Library *RexxSysBase;
struct Library *LowLevelBase;

#ifdef __amigaos4__
struct IntuitionIFace *IIntuition; struct GraphicsIFace *IGraphics; struct LayersIFace *ILayers;
struct RexxSysIFace *IRexxSys; struct GadToolsIFace *IGadTools; struct AslIFace *IAsl; struct KeymapIFace *IKeymap;
struct DiskfontIFace *IDiskfont; struct LocaleIFace *ILocale; struct IconIFace *IIcon; struct WorkbenchIFace *IWorkbench;
struct CommoditiesIFace *ICommodities; struct DataTypesIFace *IDataTypes;
struct AmiSSLMasterIFace *IAmiSSLMaster; struct AmiSSLIFace *IAmiSSL; struct MUIMasterIFace *IMUIMaster;
struct CyberGfxIFace *ICyberGfx; struct P96IFace *IP96; struct WindowIFace *IWindow; struct LayoutIFace *ILayout;
struct ButtonIFace *IButton; struct StringIFace *IString; struct IntegerIFace *IInteger; struct CheckBoxIFace *ICheckBox;
struct SliderIFace *ISlider; struct PaletteIFace *IPalette; struct ChooserIFace *IChooser;
struct ListBrowserIFace *IListBrowser; struct RadioButtonIFace *IRadioButton; struct FuelGaugeIFace *IFuelGauge;
struct ClickTabIFace *IClickTab; struct GetFileIFace *IGetFile; struct ScrollerIFace *IScroller; struct SpaceIFace *ISpace;
struct LabelIFace *ILabel; struct BevelIFace *IBevel; struct TimerIFace *ITimer; struct InputIFace *IInput;
struct LowLevelIFace *ILowLevel;
#define DASH_IFACES(X) \
    X(IIntuition, "intuition.library") X(IGraphics, "graphics.library") X(ILayers, "layers.library") \
    X(IUtility, "utility.library") X(IRexxSys, "rexxsyslib.library") X(IGadTools, "gadtools.library") \
    X(IAsl, "asl.library") X(IKeymap, "keymap.library") X(IDiskfont, "diskfont.library") X(ILocale, "locale.library") \
    X(IIcon, "icon.library") X(IWorkbench, "workbench.library") X(ICommodities, "commodities.library") \
    X(IDataTypes, "datatypes.library") X(IAmiSSLMaster, "amisslmaster.library") \
    X(IMUIMaster, "muimaster.library") X(ICyberGfx, "cybergraphics.library") X(IP96, "Picasso96API.library") \
    X(IWindow, "window.class") X(ILayout, "gadgets/layout.gadget") X(IButton, "gadgets/button.gadget") \
    X(IString, "gadgets/string.gadget") X(IInteger, "gadgets/integer.gadget") X(ICheckBox, "gadgets/checkbox.gadget") \
    X(ISlider, "gadgets/slider.gadget") X(IPalette, "gadgets/palette.gadget") X(IChooser, "gadgets/chooser.gadget") \
    X(IListBrowser, "gadgets/listbrowser.gadget") X(IRadioButton, "gadgets/radiobutton.gadget") \
    X(IFuelGauge, "gadgets/fuelgauge.gadget") X(IClickTab, "gadgets/clicktab.gadget") \
    X(IGetFile, "gadgets/getfile.gadget") X(IScroller, "gadgets/scroller.gadget") X(ISpace, "gadgets/space.gadget") \
    X(ILabel, "images/label.image") X(IBevel, "images/bevel.image") X(ILowLevel, "lowlevel.library")
static struct { const char *name; struct Interface **iface; struct Library *base; LONG opens; } dash_ifaces[] = {
#define X(i, n) {n, (struct Interface **)&i, NULL, 0},
    DASH_IFACES(X)
#undef X
};
#define DASH_NIFACES ((int)(sizeof dash_ifaces / sizeof dash_ifaces[0]))
#endif

static void dash_ifaces_init(void) { }

BOOL dash_legible(APTR p)
{
#ifdef __amigaos4__
    static struct MMUIFace *IMMU;
    ULONG a;
    APTR st;
    if (!IMMU && !(IMMU = (struct MMUIFace *)GetInterface((struct Library *)SysBase, "mmu", 1, NULL))) return FALSE;
    st = SuperState();
    a = GetMemoryAttrs(p, 0);
    if (st) UserState(st);
    return !(a & MEMATTRF_NOT_MAPPED) && (a & MEMATTRF_RW_MASK) != MEMATTRF_SUPER_RW;
#else
    return TRUE;
#endif
}

/* bsdsocket.library se abre por proceso, y cada base lleva su interfaz (adaptar.py: ISocket es dash_isocket(SocketBase)) */
#ifdef __amigaos4__
#define DASH_NSOCK 32
static struct { struct Library *base; struct Interface *iface; LONG opens; } dash_socks[DASH_NSOCK];

struct SocketIFace *dash_isocket(struct Library *base)
{
    int i;
    for (i = 0; i < DASH_NSOCK; i++) if (dash_socks[i].base == base) return (struct SocketIFace *)dash_socks[i].iface;
    return NULL;
}

static BOOL dash_sock_add(struct Library *b)
{
    struct Interface *f;
    int i;
    Forbid();
    for (i = 0; i < DASH_NSOCK && dash_socks[i].base != b; i++) ;
    if (i < DASH_NSOCK) dash_socks[i].opens++;
    Permit();
    if (i < DASH_NSOCK) return TRUE;
    if (!(f = GetInterface(b, "main", 1, NULL))) return FALSE;
    Forbid();
    for (i = 0; i < DASH_NSOCK && dash_socks[i].base; i++) ;
    if (i < DASH_NSOCK) { dash_socks[i].iface = f; dash_socks[i].opens = 1; dash_socks[i].base = b; }
    Permit();
    if (i < DASH_NSOCK) return TRUE;
    DropInterface(f);
    return FALSE;
}

static void dash_sock_del(struct Library *b)
{
    struct Interface *f = NULL;
    int i;
    Forbid();
    for (i = 0; i < DASH_NSOCK; i++)
        if (dash_socks[i].base == b) {
            if (!--dash_socks[i].opens) { f = dash_socks[i].iface; dash_socks[i].base = NULL; }
            break;
        }
    Permit();
    if (f) DropInterface(f);
}
#endif

#undef OpenLibrary
#undef CloseLibrary

/* amisslmaster.library da una base distinta en cada apertura: la tarea de la red tiene la suya y library_version abre y cierra
   otra. La interfaz (una por librería: IAmiSSLMaster) es de la primera; las demás se apuntan aquí y se cierran sin tocarla.
   Contarlas como de la primera la cerraba de más al acabar, y el sistema caía */
#ifdef __amigaos4__
#define DASH_NOTRAS 16
static struct { struct Library *base; int i; } dash_otras[DASH_NOTRAS];

static void dash_otra_add(struct Library *b, int i)
{
    int k;
    Forbid();
    for (k = 0; k < DASH_NOTRAS && dash_otras[k].base; k++) ;
    if (k < DASH_NOTRAS) { dash_otras[k].i = i; dash_otras[k].base = b; }
    Permit();
}

static BOOL dash_otra_del(struct Library *b)
{
    int k;
    Forbid();
    for (k = 0; k < DASH_NOTRAS && dash_otras[k].base != b; k++) ;
    if (k < DASH_NOTRAS) dash_otras[k].base = NULL;
    Permit();
    return k < DASH_NOTRAS;
}

/* cerrada la primera: la interfaz, de otra que siga abierta, o ninguna (puesta la nueva antes de soltar la de antes) */
static void dash_iface_suelta(int i)
{
    struct Interface *antes = *dash_ifaces[i].iface, *f = NULL;
    struct Library *b = NULL;
    int k;
    Forbid();
    for (k = 0; k < DASH_NOTRAS && !b; k++)
        if (dash_otras[k].base && dash_otras[k].i == i) { b = dash_otras[k].base; dash_otras[k].base = NULL; }
    Permit();
    if (b) f = GetInterface(b, "main", 1, NULL);
    *dash_ifaces[i].iface = f;
    dash_ifaces[i].base = f ? b : NULL;
    dash_ifaces[i].opens = f ? 1 : 0;
    DropInterface(antes);
}
#endif

/* Abre name y, si es de las que el runtime llama, deja su interfaz en su global. Sin interfaz (una librería del 68000,
   que OS4 emula) no vale: NULL */
struct Library *dash_open_library(CONST_STRPTR name, ULONG version)
{
#ifdef __amigaos4__
    struct Library *b = IExec->OpenLibrary(name, version);
    int i;
    if (!b) return NULL;
    if (!strcmp((const char *)name, "bsdsocket.library")) {
        if (dash_sock_add(b)) return b;
        IExec->CloseLibrary(b);
        return NULL;
    }
    for (i = 0; i < DASH_NIFACES; i++)
        if (!strcmp(dash_ifaces[i].name, (const char *)name)) {
            if (dash_ifaces[i].opens && dash_ifaces[i].base != b) {
                dash_otra_add(b, i);
                return b;
            }
            if (!dash_ifaces[i].opens) {
                if (!(*dash_ifaces[i].iface = GetInterface(b, "main", 1, NULL))) {
                    IExec->CloseLibrary(b);
                    return NULL;
                }
                dash_ifaces[i].base = b;
            }
            dash_ifaces[i].opens++;
            break;
        }
    return b;
#else
    return OpenLibrary(name, version);
#endif
}

void dash_close_library(struct Library *base)
{
#ifdef __amigaos4__
    int i;
    if (!base) return;
    dash_sock_del(base);
    if (dash_otra_del(base)) {
        IExec->CloseLibrary(base);
        return;
    }
    for (i = 0; i < DASH_NIFACES; i++)
        if (dash_ifaces[i].base == base && dash_ifaces[i].opens) {
            if (!--dash_ifaces[i].opens) dash_iface_suelta(i);
            break;
        }
    IExec->CloseLibrary(base);
#else
    if (base) CloseLibrary(base);
#endif
}

/* al acabar: lo que quede abierto (intuition, graphics...) */
static void dash_ifaces_end(void)
{
#ifdef __amigaos4__
    int i;
    for (i = DASH_NIFACES - 1; i >= 0; i--)
        while (dash_ifaces[i].opens) dash_close_library(dash_ifaces[i].base);
#endif
}

/* timer.device e input.device, que se llaman como librerías: dev, tal cual, y su interfaz en ITimer o IInput (dev NULL:
   se suelta) */
struct Device *dash_device_base(struct Device *dev, const char *which)
{
#ifdef __amigaos4__
    struct Interface **p = which[0] == 't' ? (struct Interface **)&ITimer : (struct Interface **)&IInput;
    if (dev && !*p) *p = GetInterface((struct Library *)dev, "main", 1, NULL);
    else if (!dev && *p) {
        DropInterface(*p);
        *p = NULL;
    }
#endif
    return dev;
}

/* Una tarea que acaba el programa (un error, program_exit) está en otro proceso: no puede hacer la limpieza, que espera a
   las tareas, ni salir por la pila de Main. Acaba solo ella, como con Ctrl-C, y el programa da su código si es mayor que
   el de Main. Llamada desde Main, no hace nada */
static struct Task *dash_main;
static volatile int dash_tarea_rc;

void dash_fin_tarea(int code)
{
    _DashHeap *h;
    if (!dash_main || FindTask(NULL) == dash_main) return;
    if (code > dash_tarea_rc) dash_tarea_rc = code;
    h = _dash_heap_task();
    if (h != &_dash_heap0 && h->fin) longjmp(*h->fin, 1);
    for (;;) Wait(0);                             /* (un proceso que no es de task_start: se queda quieto) */
}

/* La pila de Main. AmigaOS 4 da al programa la mayor de tres: la del Shell o la del icono, la que pide la marca $STACK
   (al final de este fichero) y la de sus preferencias. Si @stack o --stack piden más, o si quien lo abre no mira la
   marca, Main va en una nueva, como en el 68000 (_dash_stack_get); la de antes se pone al acabar. Las cambia exec; esto,
   en ensamblador: el C no puede seguir en su marco. En MorphOS no hay marca, y NewPPCStackSwap de exec hace ella sola la
   ida y la vuelta */
#define DASH_PILA 262144
#if defined(__amigaos4__) || defined(__MORPHOS__)
static struct StackSwapStruct dash_pila;
static APTR dash_pila_mem;                    /* (con una nueva: _dash_quit vuelve por dash_pila_fin) */
static jmp_buf dash_pila_fin;
static int dash_pila_rc;
static void (*dash_pila_prog)(void);
#endif
static ULONG dash_pila_falta;                 /* la pila que se pidió y no cabía: el programa acaba con su error */

#ifdef __amigaos4__
void _dash_en_pila(struct StackSwapStruct *s, void (*f)(void), struct ExecIFace *exec, APTR stackswap);
__asm__(
    "    .text\n    .balign 4\n    .globl _dash_en_pila\n    .type _dash_en_pila, @function\n_dash_en_pila:\n"
    "    stwu 1, -48(1)\n    mflr 0\n    stw 0, 52(1)\n    stmw 26, 16(1)\n"
    "    mr 31, 3\n    mr 30, 4\n    mr 29, 5\n    mr 28, 6\n    mr 27, 1\n    lwz 26, 8(3)\n"
    "    mr 3, 29\n    mr 4, 31\n    mtctr 28\n    bctrl\n    mr 1, 26\n"      /* a la nueva */
    "    mtctr 30\n    bctrl\n"
    "    mr 3, 29\n    mr 4, 31\n    mtctr 28\n    bctrl\n    mr 1, 27\n"      /* a la de antes */
    "    lmw 26, 16(1)\n    lwz 0, 52(1)\n    mtlr 0\n    addi 1, 1, 48\n    blr\n"
    "    .size _dash_en_pila, .-_dash_en_pila\n");
#endif

/* el arranque: la libc llama a main; el programa (dashc) empieza en _dashc_start, que llama a _dash_start */
void _dashc_start(void);
static void dash_corre(void (*prog)(void))
{
    LONG rc;
    if (!(rc = _dash_init(NULL, 0))) {
        if (dash_pila_falta) _dash_oom(dash_pila_falta);
        prog();
    }
    _dash_quit(rc);
}

#if defined(__amigaos4__) || defined(__MORPHOS__)
static void dash_corre_en_pila(void)
{
    if (!setjmp(dash_pila_fin)) dash_corre(dash_pila_prog);
}
#endif

void _dash_start(void (*prog)(void), const char *const *files, ULONG stack)
{
    int i;
    for (i = 0; i < 63 && files[i]; i++) _dash_srcfiles[i] = files[i];
    dash_main = FindTask(NULL);
#ifdef __amigaos4__
    {
        struct Task *me = FindTask(NULL);
        if (stack < DASH_PILA) stack = DASH_PILA;
        stack = (stack + 15) & ~15UL;
        /* (la que da el sistema se queda unos bytes por debajo de la pedida: esa vale) */
        int poca = (ULONG)me->tc_SPUpper - (ULONG)me->tc_SPLower + 4096 < stack;
        if (poca && !(dash_pila_mem = AllocVecTags(stack, AVT_Type, MEMF_SHARED, AVT_Alignment, 16, TAG_DONE)))
            dash_pila_falta = stack;
        else if (poca) {
            APTR mem = dash_pila_mem;
            ULONG *alto = (ULONG *)((ULONG)mem + stack - 32);
            alto[0] = alto[1] = alto[2] = alto[3] = 0;             /* (el primer marco: detrás no hay otro) */
            dash_pila.stk_Lower = mem;
            dash_pila.stk_Upper = (ULONG)mem + stack;
            dash_pila.stk_Pointer = alto;
            dash_pila_prog = prog;
            _dash_en_pila(&dash_pila, dash_corre_en_pila, IExec, (APTR)IExec->StackSwap);
            dash_pila_mem = NULL;
            FreeVec(mem);
            exit(dash_pila_rc);
        }
    }
#else
    {
        struct ETask *et = FindTask(NULL)->tc_ETask;
        if (stack < DASH_PILA) stack = DASH_PILA;
        stack = (stack + 31) & ~31UL;
        int poca = (ULONG)et->PPCSPUpper - (ULONG)et->PPCSPLower + 4096 < stack;
        if (poca && !(dash_pila_mem = AllocVecAligned(stack, MEMF_PUBLIC, 32, 0))) dash_pila_falta = stack;
        else if (poca) {
            struct PPCStackSwapArgs args = { { 0 } };
            dash_pila.stk_Lower = dash_pila_mem;
            dash_pila.stk_Upper = (ULONG)dash_pila_mem + stack;
            dash_pila.stk_Pointer = (APTR)dash_pila.stk_Upper;
            dash_pila_prog = prog;
            NewPPCStackSwap(&dash_pila, (APTR)dash_corre_en_pila, &args);
            FreeVec(dash_pila_mem);
            dash_pila_mem = NULL;
            exit(dash_pila_rc);
        }
    }
#endif
    dash_corre(prog);
}

void _dash_quit(int code)
{
    dash_fin_tarea(code);
    _dash_finish();
    if (dash_tarea_rc > code) code = dash_tarea_rc;
#if defined(__amigaos4__) || defined(__MORPHOS__)
    if (dash_pila_mem) {
        dash_pila_rc = code;
        longjmp(dash_pila_fin, 1);
    }
#endif
    exit(code);
}

#ifdef __amigaos4__
/* el final de la lista de versiones que mira el arranque de newlib: el de crtend.o no lo pide nadie, y --gc-sections se
   lo lleva (y entonces "requires newlib.library 283.65535") */
static const ULONG dash_newlib_end __attribute__((section(".__newlib_version"), used)) = 0;
#endif

#ifdef __MORPHOS__
/* El crtbegin.o de gcc 11 del SDK de MorphOS, al salir, llama a la última función "destructor" del programa sin mirar si
   hay alguna; sin ninguna, salta a -1 y el programa cae. Esta tiene que estar, aunque un día no haya nada que cerrar */
static void __attribute__((destructor, used)) dash_mos_fin(void)
{
    if (dash_mos_cgx) CloseLibrary(dash_mos_cgx);
    dash_mos_cgx = NULL;
}
#endif

int main(int argc, char **argv)
{
#ifdef __amigaos4__
    __asm__ volatile ("" : : "r" (&dash_newlib_end));
#endif
    if (argc) {
        _dash_argc = argc;
        _dash_argv = argv;
    } else _WBenchMsg = (struct WBStartup *)argv;
    _dashc_start();
    return 0;
}

LONG dl_dict_slot(STRPTR *keys, ULONG mask, STRPTR key)
{
    ULONG len, i = _dash_dict_keyhash(key, &len) & mask;
    while (keys[i]) {
        if (keys[i] == key || (_dash_str_len(keys[i]) == len && !memcmp(keys[i], key, len))) break;
        i = (i + 1) & mask;
    }
    return (LONG)i;
}

void dl_div_zero(void) { _dash_fail("divisi\363n por cero", NULL); }

/* (la misma cifra que DASH_PILA, arriba) */
const char dash_stack_cookie[] __attribute__((used)) = "$STACK:262144";
