/* Dash en un escritorio (Dash 3.0, fase E4; docs/DASH3_LOOP.md): intuition.library y graphics.library imitadas
   sobre SDL3, lo justo para que los runtimes de Dash (ventanas, EventLoop, gfx_*, bitmaps) funcionen sin cambios.

   Como en el Amiga:
   - una pantalla pública "Workbench" del tamaño del escritorio, de 8 bits (256 colores) con la paleta del
     Workbench 3.1; las ventanas comparten su paleta (SetRGB4, SetRGB32, ObtainBestPen...);
   - cada ventana dibuja en un búfer de 8 bits por píxel (un BitMap con un byte por píxel, como uno de RTG) del
     tamaño de la ventana entera, bordes incluidos; los bordes son los de Intuition con topaz 8, para que las
     cuentas del programa salgan como en el Amiga, pero SDL enseña solo el interior (el sistema pone el marco);
   - los mensajes llegan por el UserPort de la ventana (WaitPort, GetMsg, ReplyMsg, Wait con su señal), sacados de
     la cola de eventos de SDL: CLOSEWINDOW, RAWKEY y VANILLAKEY con los códigos de tecla del Amiga, MOUSEBUTTONS,
     MOUSEMOVE, INTUITICKS (cada 100 ms), ACTIVEWINDOW, INACTIVEWINDOW, NEWSIZE, CHANGEWINDOW;
   - el búfer se enseña (con la paleta, en una textura) al esperar mensajes, en WaitTOF, en Delay y en GetMsg (como
     mucho cada 20 ms).

   Sin pantalla (SDL no arranca, o SDL_VIDEO_DRIVER=dummy) todo sigue igual, sin enseñar nada.

   Para las pruebas:
   - DASH_EVENTS="close@500,key@600:a,raw@650:0x45,click@700:10,20,rclick@750:5,5,move@800:30,40,wheel@850:-1,wheelpart@900:10": eventos
     metidos en la ventana activa, en milisegundos desde que se abrió la primera ventana (coordenadas del interior; la
     rueda, en muescas, hacia arriba las positivas, y wheelpart, en centésimas de muesca);
   - DASH_SHOT=fichero.png: el interior de la primera ventana, en PNG, al cerrarla; con DASH_SHOT_MS=n, la primera
     vez que se enseña algo pasados n ms desde que se abrió. */
#ifdef DASH_SIN_SDL
#include <string.h>
#include "sdl_nada.h"
#else
#include <SDL3/SDL.h>
#include "../dialogo_sdl.h"
#define dash_raiz __builtin_sqrt
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#ifndef DASH_SIN_SDL
#include <time.h>
#endif
#if !defined(_WIN32) && !defined(DASH_SIN_SDL)
#include <sys/mman.h>
#endif
#include "amiga_motor.h"
#include "fuente8.h"
#include "../senal_fin.h"
#include "../rueda.h"

#undef Delay

/* ---------------------------------------------------------------------------------------------------------------
   estado */
struct Ventana {
    struct Window w;
    struct RastPort rp;
    struct Layer capa;
    struct BitMap bm;
    SDL_Window *sdl;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    int tw, th;                    /* el tamaño de la textura */
    ULONG gen_vista, pal_vista;    /* lo último enseñado: bm.gen y la paleta */
    int tick_pendiente;            /* un INTUITICKS sin contestar (Intuition no manda otro) */
    unsigned long prox_tick;       /* ms */
    struct BitMap *capa_bm;        /* lo que el motor de GadTools pinta encima (el menú abierto), o NULL */
    struct Rectangle capa_z[4];
    int capa_n;
    int nativa;                    /* con controles del sistema (dash_gui_hwnd) */
    float esc;                     /* píxeles de la ventana del sistema por píxel del Amiga (1; con controles
                                      nativos, lo que los agranda al tamaño de la letra del sistema) */
    int sin_puntero;               /* SetPointer con un puntero vacío */
    struct Ventana *sig;
};

struct MensajeI {                  /* un IntuiMessage nuestro: se libera en ReplyMsg */
    struct IntuiMessage im;
    APTR prev;                     /* (RAWKEY: IAddress apunta aquí, a las teclas muertas anteriores: ninguna) */
    struct Ventana *v;
};

struct Paleta {                    /* la ColorMap de una pantalla, con sus colores y quién usa cada uno */
    struct ColorMap cm;
    ULONG rgb[256];                /* 0x00RRGGBB */
    UWORD uso[256];
};

static int iniciado = 0, con_sdl = 0;
static struct Screen wb;
static struct Paleta wb_pal;
static ULONG pal_gen = 1;
static struct Ventana *ventanas = NULL, *activa = NULL;

/* Una pantalla propia (OpenScreenTags, E12e): en el escritorio, una ventana del sistema de su tamaño (a escala, y
   a pantalla completa con Alt+Intro o F11), con su paleta, su bitmap (de 8 bits con paleta o de color directo, según
   SA_Depth) y su doble búfer (ChangeScreenBuffer cambia el que se enseña). Las ventanas que se abren en ella
   (WA_CustomScreen) no tienen ventana del sistema: pintan en su bitmap y reciben lo que pasa en la de la pantalla. */
struct Pantalla {
    struct Screen s;
    struct Paleta pal;
    struct RasInfo ri;
    SDL_Window *sdl;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    const struct BitMap *bm_vista; /* lo último enseñado: el bitmap, su gen y la paleta */
    const struct BitMap *bm_otro;  /* el segundo búfer de AllocScreenBuffer: se pinta con la paleta de la pantalla */
    ULONG gen_vista, pal_vista;
    int cerrar;                    /* veces que se pidió cerrar su ventana del sistema */
    struct Pantalla *sig;
};
static struct Pantalla *pantallas = NULL;          /* la de delante primero */
static struct IntuitionBase ibase;
static struct GfxBase gfx_lib;
static struct Library lib_layers, lib_keymap, lib_diskfont, lib_utility;
static struct ExecBase exec_lib;
struct ExecBase *SysBase = &exec_lib;
static struct Process proceso;
#define tarea (proceso.pr_Task)
static struct MsgPort puerto_intuition;   /* (el mn_ReplyPort de los IntuiMessage: ReplyMsg los libera) */
static ULONG senales = 0;                 /* las señales recibidas de la tarea */
static unsigned long t_ultimo_vista = 0, t_tof = 0;

static struct TextAttr topaz_attr = { (STRPTR)"topaz.font", 8, FS_NORMAL, FPF_ROMFONT | FPF_DESIGNED };
/* la fuente va por debajo de 2 GB (dash_plat_buffer_alloc), como un búfer: el runtime la guarda en un Int */
static struct TextFont topaz_fija, *topaz_p = &topaz_fija;
#define topaz (*topaz_p)
static UBYTE glifos[256][8];       /* Latin-1: fila a fila, el bit 7 a la izquierda */

static unsigned long ahora_ms(void) { return dash_plat_now_us() / 1000UL; }

/* ---------------------------------------------------------------------------------------------------------------
   la fuente: fuente8.h y las letras del castellano compuestas */
static void glifo_de(UBYTE *g, char c)
{
    int f, x;
    for (f = 0; f < 8; f++) {
        UBYTE b = 0;
        for (x = 0; x < 8; x++) if (fuente8_ascii[c - 32][f][x] == '#') b |= 0x80 >> x;
        g[f] = b;
    }
}

/* una letra con un signo encima: minúsculas, el signo en las filas 0 y 1; mayúsculas, la letra baja una fila y el
   signo va en la 0 */
static void compuesta(int cp, char base, const char *f0, const char *f1)
{
    UBYTE b[8], s0 = 0, s1 = 0;
    int x, f;
    glifo_de(b, base);
    for (x = 0; x < 8; x++) {
        if (f0[x] == '#') s0 |= 0x80 >> x;
        if (f1 && f1[x] == '#') s1 |= 0x80 >> x;
    }
    if (base >= 'A' && base <= 'Z') {
        for (f = 7; f > 0; f--) b[f] = b[f - 1];
        b[0] = s0;
    } else {
        b[0] = s0;
        b[1] = s1;
    }
    memcpy(glifos[cp], b, 8);
}

static void fuente_init(void)
{
    int c, f;
    static const UBYTE caja[8] = { 0x00, 0x7C, 0x44, 0x44, 0x44, 0x44, 0x7C, 0x00 };
    for (c = 0; c < 256; c++) memcpy(glifos[c], caja, 8);
    for (c = 32; c < 127; c++) glifo_de(glifos[c], (char)c);
    memset(glifos[160], 0, 8);
    {
        static const struct { int cp; char base; const char *f0, *f1; } t[] = {
            { 0xE1, 'a', "...##...", "..##...." }, { 0xE9, 'e', "...##...", "..##...." },
            { 0xED, 'i', "...##...", "..##...." }, { 0xF3, 'o', "...##...", "..##...." },
            { 0xFA, 'u', "...##...", "..##...." }, { 0xE0, 'a', ".##.....", "..##...." },
            { 0xE8, 'e', ".##.....", "..##...." }, { 0xF2, 'o', ".##.....", "..##...." },
            { 0xF1, 'n', ".###.##.", "##.###.." }, { 0xFC, 'u', "##..##..", "........" },
            { 0xEF, 'i', "##..##..", "........" }, { 0xE7, 'c', "........", "........" },
            { 0xC1, 'A', "...##...", NULL }, { 0xC9, 'E', "...##...", NULL }, { 0xCD, 'I', "...##...", NULL },
            { 0xD3, 'O', "...##...", NULL }, { 0xDA, 'U', "...##...", NULL }, { 0xD1, 'N', ".#####..", NULL },
            { 0xDC, 'U', "##..##..", NULL }, { 0xC7, 'C', "........", NULL },
        };
        unsigned i;
        for (i = 0; i < sizeof t / sizeof t[0]; i++) compuesta(t[i].cp, t[i].base, t[i].f0, t[i].f1);
        glifos[0xE7][7] = glifos[0xC7][7] = 0x30;                 /* (la cedilla, debajo) */
    }
    for (f = 0; f < 8; f++) {                                      /* ¿ y ¡: ? y ! del revés */
        glifo_de(glifos[0xBF], '?');
        glifo_de(glifos[0xA1], '!');
    }
    {
        UBYTE a[8], b[8];
        memcpy(a, glifos[0xBF], 8);
        memcpy(b, glifos[0xA1], 8);
        for (f = 0; f < 7; f++) { glifos[0xBF][f] = a[6 - f]; glifos[0xA1][f] = b[6 - f]; }
    }
    topaz.tf_Message.mn_Node.ln_Name = (char *)"topaz.font";
    topaz.tf_YSize = 8;
    topaz.tf_XSize = 8;
    topaz.tf_Baseline = 6;
    topaz.tf_BoldSmear = 1;
    topaz.tf_Flags = FPF_ROMFONT | FPF_DESIGNED;
    topaz.tf_LoChar = 32;
    topaz.tf_HiChar = 255;
    topaz.tf_CharData = glifos;
    topaz.tf_Modulo = 8;
}

/* el siguiente carácter de un texto UTF-8 (los textos de Dash en el escritorio), sin pasar de fin */
static ULONG utf8_sig(const UBYTE **p, const UBYTE *fin)
{
    const UBYTE *s = *p;
    ULONG c = *s++;
    int n = c >= 0xF8 ? 0 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0, i;
    /* (un byte que no empieza un UTF-8 entero, el Latin-1 de los textos de Dash: "ó" es 0xF3, ese carácter) */
    for (i = 0; i < n; i++)
        if (s + i >= fin || (s[i] & 0xC0) != 0x80) n = 0;
    if (n) {
        c &= 0x3F >> n;
        while (n--) c = (c << 6) | (*s++ & 0x3F);
    }
    *p = s;
    return c;
}

static LONG caracteres(CONST_STRPTR s, ULONG n)
{
    const UBYTE *p = s, *fin = s + n;
    LONG k = 0;
    while (p < fin) { utf8_sig(&p, fin); k++; }
    return k;
}

/* ---------------------------------------------------------------------------------------------------------------
   exec: listas, puertos, señales */
void NewList(struct List *l)
{
    l->lh_Head = (struct Node *)&l->lh_Tail;
    l->lh_Tail = NULL;
    l->lh_TailPred = (struct Node *)&l->lh_Head;
}

void AddTail(struct List *l, struct Node *n)
{
    n->ln_Succ = (struct Node *)&l->lh_Tail;
    n->ln_Pred = l->lh_TailPred;
    l->lh_TailPred->ln_Succ = n;
    l->lh_TailPred = n;
}

void AddHead(struct List *l, struct Node *n)
{
    n->ln_Succ = l->lh_Head;
    n->ln_Pred = (struct Node *)&l->lh_Head;
    l->lh_Head->ln_Pred = n;
    l->lh_Head = n;
}

struct Node *RemHead(struct List *l)
{
    struct Node *n = l->lh_Head;
    if (!n->ln_Succ) return NULL;
    l->lh_Head = n->ln_Succ;
    n->ln_Succ->ln_Pred = (struct Node *)&l->lh_Head;
    n->ln_Succ = n->ln_Pred = NULL;
    return n;
}

void Remove(struct Node *n)
{
    if (!n->ln_Succ) return;
    n->ln_Pred->ln_Succ = n->ln_Succ;
    n->ln_Succ->ln_Pred = n->ln_Pred;
    n->ln_Succ = n->ln_Pred = NULL;
}

struct Task *FindTask(CONST_STRPTR name) { (void)name; return &tarea; }
void Forbid(void) {}
void Permit(void) {}
void Disable(void) {}
void Enable(void) {}
void CopyMemQuick(const void *src, void *dst, ULONG size) { memmove(dst, src, size); }
ULONG TypeOfMem(const void *p) { return p ? MEMF_PUBLIC | MEMF_FAST : 0; }

BYTE AllocSignal(LONG n)
{
    if (n < 0) for (n = 31; n >= 16 && (tarea.tc_SigAlloc & (1UL << n)); n--) ;
    if (n < 16 || n > 31 || (tarea.tc_SigAlloc & (1UL << n))) return -1;
    tarea.tc_SigAlloc |= 1UL << n;
    __atomic_and_fetch(&senales, ~(1UL << n), __ATOMIC_SEQ_CST);
    return (BYTE)n;
}

void FreeSignal(LONG n) { if (n >= 0 && n < 32) tarea.tc_SigAlloc &= ~(1UL << n); }
/* (puede llegar de otro hilo: una tarea de task_start que acaba; se despierta a quien espera en SDL, sea esto o las
   ventanas del kit, kit_ventanas.c, que también lo inician) */
void Signal(struct Task *t, ULONG s)
{
    (void)t;
    __atomic_or_fetch(&senales, s, __ATOMIC_SEQ_CST);
    if (con_sdl || SDL_WasInit(SDL_INIT_EVENTS)) {
        SDL_Event e;
        SDL_zero(e);
        e.type = SDL_EVENT_USER;
        SDL_PushEvent(&e);
    }
}

ULONG SetSignal(ULONG nuevas, ULONG mascara)
{
    ULONG antes = __atomic_load_n(&senales, __ATOMIC_SEQ_CST), luego;
    do luego = (antes & ~mascara) | (nuevas & mascara);
    while (!__atomic_compare_exchange_n(&senales, &antes, luego, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST));
    return antes;
}

struct MsgPort *CreateMsgPort(void)
{
    struct MsgPort *p = calloc(1, sizeof *p);
    BYTE b;
    if (!p) return NULL;
    if ((b = AllocSignal(-1)) < 0) { free(p); return NULL; }
    p->mp_Node.ln_Type = NT_MSGPORT;
    p->mp_SigBit = (UBYTE)b;
    p->mp_SigTask = &tarea;
    p->mp_Flags = PA_SIGNAL;
    NewList(&p->mp_MsgList);
    return p;
}

void DeleteMsgPort(struct MsgPort *p)
{
    if (!p) return;
    FreeSignal(p->mp_SigBit);
    free(p);
}

void PutMsg(struct MsgPort *p, struct Message *m)
{
    m->mn_Node.ln_Type = NT_MESSAGE;
    AddTail(&p->mp_MsgList, &m->mn_Node);
    __atomic_or_fetch(&senales, 1UL << p->mp_SigBit, __ATOMIC_SEQ_CST);
}

static void bombear(int espera_ms);
static void puntero_mirar(void);
static void presentar_todo(void);

struct Message *GetMsg(struct MsgPort *p)
{
    if (!p) return NULL;
    if (p->mp_MsgList.lh_Head->ln_Succ == NULL) {
        unsigned long t = ahora_ms();
        if (t - t_ultimo_vista >= 20) presentar_todo();
        bombear(0);
    }
    return (struct Message *)RemHead(&p->mp_MsgList);
}

void ReplyMsg(struct Message *m)
{
    if (!m) return;
    if (m->mn_ReplyPort == &puerto_intuition) {
        struct MensajeI *mi = (struct MensajeI *)m;
        if (mi->im.Class == IDCMP_INTUITICKS && mi->v) mi->v->tick_pendiente = 0;
        free(mi);
    } else if (m->mn_ReplyPort) {
        PutMsg(m->mn_ReplyPort, m);
        m->mn_Node.ln_Type = NT_REPLYMSG;
    } else
        m->mn_Node.ln_Type = NT_REPLYMSG;
}

/* ---------------------------------------------------------------------------------------------------------------
   timer.device: TR_ADDREQUEST (el On Timer de EventLoop) */
#define MAX_RELOJES 32
static struct { struct IORequest *io; unsigned long long vence_us; } relojes[MAX_RELOJES];
static struct Device dispositivo_timer, dispositivo_teclado;
static void matriz_teclas(UBYTE *m, ULONG n);

static void reloj_listo(struct IORequest *io)
{
    if (io->io_Message.mn_ReplyPort) PutMsg(io->io_Message.mn_ReplyPort, &io->io_Message);
    io->io_Message.mn_Node.ln_Type = NT_REPLYMSG;
}

static void relojes_mirar(void)
{
    unsigned long long t = dash_plat_now_us();
    int i;
    for (i = 0; i < MAX_RELOJES; i++)
        if (relojes[i].io && t >= relojes[i].vence_us) {
            struct IORequest *io = relojes[i].io;
            relojes[i].io = NULL;
            reloj_listo(io);
        }
}

/* los ms hasta el reloj más próximo (o tope) */
static long relojes_espera(long tope)
{
    unsigned long long t = dash_plat_now_us();
    int i;
    for (i = 0; i < MAX_RELOJES; i++)
        if (relojes[i].io) {
            long ms = relojes[i].vence_us > t ? (long)((relojes[i].vence_us - t + 999) / 1000) : 0;
            if (ms < tope) tope = ms;
        }
    return tope;
}

/* input.device: IND_WRITEEVENT mete eventos como si vinieran del ratón y del teclado (en la ventana activa) */
static struct Device dispositivo_entrada;
static void entrada_escribe(struct InputEvent *ie);

BYTE OpenDevice(CONST_STRPTR name, ULONG unit, struct IORequest *io, ULONG flags)
{
    (void)unit; (void)flags;
    if (name && !strcmp((const char *)name, TIMERNAME)) {
        io->io_Device = &dispositivo_timer;
        io->io_Error = 0;
        return 0;
    }
    if (name && !strcmp((const char *)name, "keyboard.device")) {
        io->io_Device = &dispositivo_teclado;
        io->io_Error = 0;
        return 0;
    }
    if (name && !strcmp((const char *)name, "input.device")) {
        io->io_Device = &dispositivo_entrada;
        io->io_Error = 0;
        return 0;
    }
    io->io_Error = -1;
    return -1;
}

void CloseDevice(struct IORequest *io) { (void)io; }

struct IORequest *CreateIORequest(struct MsgPort *port, ULONG size)
{
    struct IORequest *io;
    if (!port || size < sizeof(struct IORequest) || !(io = calloc(1, size))) return NULL;
    io->io_Message.mn_ReplyPort = port;
    io->io_Message.mn_Length = (UWORD)size;
    io->io_Message.mn_Node.ln_Type = NT_REPLYMSG;
    return io;
}

void DeleteIORequest(struct IORequest *io) { free(io); }

void SendIO(struct IORequest *io)
{
    struct timerequest *tr = (struct timerequest *)io;
    int i;
    io->io_Error = 0;
    io->io_Flags &= ~IOF_QUICK;
    io->io_Message.mn_Node.ln_Type = NT_MESSAGE;
    if (io->io_Device == &dispositivo_timer && io->io_Command == TR_ADDREQUEST) {
        for (i = 0; i < MAX_RELOJES && relojes[i].io; i++) ;
        if (i < MAX_RELOJES) {
            relojes[i].io = io;
            relojes[i].vence_us = dash_plat_now_us() + (unsigned long long)tr->tr_time.tv_secs * 1000000ULL +
                                  tr->tr_time.tv_micro;
            return;
        }
        io->io_Error = -1;
    } else if (io->io_Device == &dispositivo_timer && io->io_Command == TR_GETSYSTIME) {
        struct timespec ts;
        timespec_get(&ts, TIME_UTC);                  /* (C11: también en la ucrt) */
        tr->tr_time.tv_secs = (ULONG)(ts.tv_sec - 252460800L);   /* (desde 1978, como el Amiga) */
        tr->tr_time.tv_micro = (ULONG)(ts.tv_nsec / 1000);
    } else if (io->io_Device == &dispositivo_entrada && io->io_Command == IND_WRITEEVENT) {
        entrada_escribe((struct InputEvent *)((struct IOStdReq *)io)->io_Data);
    } else if (io->io_Device == &dispositivo_entrada) {
        ;                                                         /* (IND_ADDHANDLER...: nada) */
    } else if (io->io_Device == &dispositivo_teclado && io->io_Command == KBD_READMATRIX) {
        struct IOStdReq *sr = (struct IOStdReq *)io;
        matriz_teclas(sr->io_Data, sr->io_Length);
        sr->io_Actual = sr->io_Length < 16 ? sr->io_Length : 16;
    } else
        io->io_Error = -3;                                        /* IOERR_NOCMD */
    reloj_listo(io);
}

struct IORequest *CheckIO(struct IORequest *io)
{
    relojes_mirar();
    if (!(io->io_Flags & IOF_QUICK) && io->io_Message.mn_Node.ln_Type == NT_MESSAGE) return NULL;
    return io;
}

BYTE WaitIO(struct IORequest *io)
{
    while (io->io_Message.mn_Node.ln_Type == NT_MESSAGE)
        Wait(io->io_Message.mn_ReplyPort ? 1UL << io->io_Message.mn_ReplyPort->mp_SigBit : 0);
    Remove(&io->io_Message.mn_Node);
    return io->io_Error;
}

BYTE DoIO(struct IORequest *io)
{
    SendIO(io);
    return WaitIO(io);
}

void AbortIO(struct IORequest *io)
{
    int i;
    for (i = 0; i < MAX_RELOJES; i++)
        if (relojes[i].io == io) {
            relojes[i].io = NULL;
            io->io_Error = IOERR_ABORTED;
            reloj_listo(io);
        }
}

/* ---------------------------------------------------------------------------------------------------------------
   la paleta: la del Workbench 3.1 en los 8 primeros colores */
static struct Paleta *paleta_de(const struct ColorMap *cm) { return (struct Paleta *)cm; }

static void paleta_init(struct Paleta *p)
{
    static const ULONG wb31[8] = { 0xAAAAAA, 0x000000, 0xFFFFFF, 0x6688BB, 0xEE4444, 0x55DD55, 0x0044DD, 0xEE9900 };
    int i;
    memset(p, 0, sizeof *p);
    p->cm.Count = 256;
    p->cm.Type = 2;
    p->cm.ColorTable = p->rgb;
    for (i = 0; i < 8; i++) { p->rgb[i] = wb31[i]; p->uso[i] = 1; }   /* (los de Intuition: compartidos) */
}

static void color_pon(struct ColorMap *cm, ULONG n, ULONG r8, ULONG g8, ULONG b8)
{
    if (!cm || n > 255) return;
    paleta_de(cm)->rgb[n] = (r8 & 255) << 16 | (g8 & 255) << 8 | (b8 & 255);
    pal_gen++;
}

void SetRGB4(struct ViewPort *vp, LONG n, ULONG r, ULONG g, ULONG b)
{
    if (vp) color_pon(vp->ColorMap, (ULONG)n, (r & 15) * 17, (g & 15) * 17, (b & 15) * 17);
}

void SetRGB32(struct ViewPort *vp, ULONG n, ULONG r, ULONG g, ULONG b)
{
    if (vp) color_pon(vp->ColorMap, n, r >> 24, g >> 24, b >> 24);
}

void SetRGB32CM(struct ColorMap *cm, ULONG n, ULONG r, ULONG g, ULONG b) { color_pon(cm, n, r >> 24, g >> 24, b >> 24); }

void LoadRGB4(struct ViewPort *vp, const UWORD *c, LONG count)
{
    LONG i;
    for (i = 0; i < count; i++) SetRGB4(vp, i, c[i] >> 8, c[i] >> 4, c[i]);
}

void LoadRGB32(struct ViewPort *vp, const ULONG *t)
{
    while (t && *t) {
        ULONG n = *t >> 16, first = *t & 0xFFFF, i;
        t++;
        for (i = 0; i < n; i++, t += 3) SetRGB32(vp, first + i, t[0], t[1], t[2]);
    }
}

void GetRGB32(const struct ColorMap *cm, ULONG first, ULONG n, ULONG *t)
{
    ULONG i;
    for (i = 0; i < n; i++) {
        ULONG c = first + i < 256 ? paleta_de(cm)->rgb[first + i] : 0;
        *t++ = ((c >> 16) & 255) * 0x01010101UL;
        *t++ = ((c >> 8) & 255) * 0x01010101UL;
        *t++ = (c & 255) * 0x01010101UL;
    }
}

ULONG GetRGB4(struct ColorMap *cm, LONG n)
{
    ULONG c;
    if (!cm || n < 0 || n > 255) return (ULONG)-1;
    c = paleta_de(cm)->rgb[n];
    return ((c >> 20) & 15) << 8 | ((c >> 12) & 15) << 4 | ((c >> 4) & 15);
}

static LONG distancia(ULONG c, ULONG r, ULONG g, ULONG b)
{
    LONG dr = (LONG)((c >> 16) & 255) - (LONG)r, dg = (LONG)((c >> 8) & 255) - (LONG)g, db = (LONG)(c & 255) - (LONG)b;
    return dr * dr + dg * dg + db * db;
}

LONG FindColor(struct ColorMap *cm, ULONG r, ULONG g, ULONG b, LONG maxpen)
{
    struct Paleta *p = paleta_de(cm);
    LONG i, mejor = 0, d, dm = 0x7FFFFFFF;
    if (!cm) return 0;
    if (maxpen < 0 || maxpen > 255) maxpen = 255;
    for (i = 0; i <= maxpen; i++)
        if ((d = distancia(p->rgb[i], r >> 24, g >> 24, b >> 24)) < dm) { dm = d; mejor = i; }
    return mejor;
}

LONG ObtainPen(struct ColorMap *cm, ULONG n, ULONG r, ULONG g, ULONG b, ULONG flags)
{
    struct Paleta *p = paleta_de(cm);
    LONG i = (LONG)n;
    (void)flags;
    if (!cm) return -1;
    if (i < 0 || i > 255) for (i = 255; i >= 0 && p->uso[i]; i--) ;
    if (i < 0 || p->uso[i]) return -1;
    p->uso[i] = 1;
    color_pon(cm, (ULONG)i, r >> 24, g >> 24, b >> 24);
    return i;
}

LONG ObtainBestPenA(struct ColorMap *cm, ULONG r, ULONG g, ULONG b, const struct TagItem *tags)
{
    struct Paleta *p = paleta_de(cm);
    LONG precision = PRECISION_IMAGE, falla = 0, i, mejor = -1, d, dm = 0x7FFFFFFF, tol;
    for (; tags && tags->ti_Tag != TAG_DONE; tags++) {
        if (tags->ti_Tag == OBP_Precision) precision = (LONG)tags->ti_Data;
        else if (tags->ti_Tag == OBP_FailIfBad) falla = tags->ti_Data != 0;
    }
    if (!cm) return -1;
    r >>= 24; g >>= 24; b >>= 24;
    for (i = 0; i < 256; i++)
        if (p->uso[i] && (d = distancia(p->rgb[i], r, g, b)) < dm) { dm = d; mejor = i; }
    /* (como graphics.library: con PRECISION_IMAGE vale uno muy parecido, medido en 3.2 con 256 lápices: a 3 en un
       componente, sí; a 5, o a 3 en los tres, no. ICON y GUI admiten más) */
    tol = precision < 0 ? 0 : precision == PRECISION_IMAGE ? 16 : 3 * (16 + precision) * (16 + precision);
    if (mejor >= 0 && dm <= tol) { p->uso[mejor]++; return mejor; }
    for (i = 255; i >= 8 && p->uso[i]; i--) ;
    if (i >= 8) {
        p->uso[i] = 1;
        color_pon(cm, (ULONG)i, r, g, b);
        return i;
    }
    if (mejor < 0 || (falla && precision < 0)) return -1;
    p->uso[mejor]++;
    return mejor;
}

LONG ObtainBestPen(struct ColorMap *cm, ULONG r, ULONG g, ULONG b, ...)
{
    struct TagItem t[8];
    va_list ap;
    int n = 0;
    va_start(ap, b);
    for (;;) {
        ULONG tag = va_arg(ap, ULONG);
        if (tag == TAG_DONE || n == 7) break;
        t[n].ti_Tag = tag;
        t[n++].ti_Data = (IPTR)(ULONG)va_arg(ap, ULONG);   /* (las de OBP_ son números) */
    }
    va_end(ap);
    t[n].ti_Tag = TAG_DONE;
    return ObtainBestPenA(cm, r, g, b, t);
}

void ReleasePen(struct ColorMap *cm, ULONG n)
{
    if (cm && n < 256 && n >= 8 && paleta_de(cm)->uso[n]) paleta_de(cm)->uso[n]--;
}

/* ---------------------------------------------------------------------------------------------------------------
   bitmaps: los nuestros, de un byte por píxel; los de planos (InitBitMap con planos del programa) se leen y escriben
   píxel a píxel; los de color directo (como los de una tarjeta gráfica, de más de 8 bits: AllocBitMap) llevan un
   0x00RRGGBB por píxel y un lápiz se pinta con su color de ese momento. Un valor de píxel es un lápiz en los demás */
static int es_chunky(const struct BitMap *bm) { return bm && bm->chunky == DASH_BM_CHUNKY; }
static int es_rgb(const struct BitMap *bm) { return bm && bm->chunky == DASH_BM_RGB; }
#define RGB_PX(bm, x, y) (((ULONG *)(void *)(bm)->Planes[0])[(size_t)(y) * (size_t)(bm)->width + (size_t)(x)])

/* el color de un lápiz y el lápiz más cercano a un color (con una tabla de 32768 colores, rehecha si cambia la
   paleta) */
/* (la paleta de los lápices: la de la pantalla propia del bitmap en que se pinta, o la del Workbench; lienzo la
   pone) */
static struct Paleta *pal_uso = &wb_pal;
static void paleta_para(const struct BitMap *bm)
{
    struct Pantalla *p;
    pal_uso = &wb_pal;
    for (p = pantallas; p; p = p->sig)
        if (bm == &p->s.BitMap || bm == p->ri.BitMap || bm == p->s.RastPort.BitMap || bm == p->bm_otro) {
            pal_uso = &p->pal;
            return;
        }
}
static ULONG lapiz_rgb(ULONG pen) { return pal_uso->rgb[pen & 255] & 0xFFFFFF; }
static UBYTE rgb_lapiz(ULONG rgb)
{
    static UBYTE *tabla = NULL;
    static ULONG tabla_gen = 0;
    static const struct Paleta *tabla_pal = NULL;
    ULONG k = (rgb >> 9 & 0x7C00) | (rgb >> 6 & 0x3E0) | (rgb >> 3 & 0x1F);
    if (!tabla && !(tabla = malloc(32768 * 2))) return 1;
    if (tabla_gen != pal_gen || tabla_pal != pal_uso) { memset(tabla, 0, 32768 * 2); tabla_gen = pal_gen; tabla_pal = pal_uso; }
    if (!tabla[32768 + k]) {
        LONG r = (LONG)(rgb >> 16 & 255), g = (LONG)(rgb >> 8 & 255), b = (LONG)(rgb & 255), mejor = 0, dm = -1;
        int i;
        for (i = 0; i < 256; i++) {
            ULONG c = pal_uso->rgb[i];
            LONG dr = r - (LONG)(c >> 16 & 255), dg = g - (LONG)(c >> 8 & 255), db = b - (LONG)(c & 255);
            LONG d = dr * dr + dg * dg + db * db;
            if (i >= 8 && !pal_uso->uso[i] && pal_uso == &wb_pal) continue;   /* (en el Workbench, solo los que se usan) */
            if (dm < 0 || d < dm) { dm = d; mejor = i; }
        }
        tabla[k] = (UBYTE)mejor;
        tabla[32768 + k] = 1;
    }
    return tabla[k];
}

/* un valor de píxel de un bitmap al de otro (lápiz o color) */
static ULONG valor_a(const struct BitMap *de, const struct BitMap *a, ULONG v)
{
    if (es_rgb(de) == es_rgb(a)) return v;
    return es_rgb(a) ? lapiz_rgb(v) : rgb_lapiz(v);
}

static LONG bm_ancho(const struct BitMap *bm)
{
    if (es_chunky(bm) || es_rgb(bm)) return bm->width;
    if (bm->Depth > 1 && bm->Planes[1] > bm->Planes[0] && (ULONG)(bm->Planes[1] - bm->Planes[0]) < bm->BytesPerRow)
        return bm->BytesPerRow / bm->Depth * 8;                    /* (entrelazado) */
    return bm->BytesPerRow * 8;
}

static ULONG bm_leer(const struct BitMap *bm, LONG x, LONG y)
{
    ULONG v = 0;
    int i;
    if (es_rgb(bm)) return RGB_PX(bm, x, y);
    if (es_chunky(bm)) return bm->Planes[0][y * bm->BytesPerRow + x];
    for (i = 0; i < bm->Depth && i < 8; i++)
        if (bm->Planes[i] && (bm->Planes[i][y * bm->BytesPerRow + (x >> 3)] & (0x80 >> (x & 7)))) v |= 1 << i;
    return v;
}

static void bm_poner(struct BitMap *bm, LONG x, LONG y, ULONG v)
{
    int i;
    if (es_rgb(bm)) { RGB_PX(bm, x, y) = v & 0xFFFFFF; return; }
    if (es_chunky(bm)) { bm->Planes[0][y * bm->BytesPerRow + x] = (UBYTE)v; return; }
    for (i = 0; i < bm->Depth && i < 8; i++) {
        UBYTE *p;
        if (!bm->Planes[i] || bm->Planes[i] == (PLANEPTR)-1) continue;
        p = &bm->Planes[i][y * bm->BytesPerRow + (x >> 3)];
        if (v & (1 << i)) *p |= 0x80 >> (x & 7);
        else *p &= ~(0x80 >> (x & 7));
    }
}

static UBYTE mascara_prof(const struct BitMap *bm) { return bm->Depth >= 8 ? 0xFF : (UBYTE)((1 << bm->Depth) - 1); }

static int bm_chunky_init(struct BitMap *bm, LONG w, LONG h, LONG depth)
{
    memset(bm, 0, sizeof *bm);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (!(bm->Planes[0] = calloc((size_t)w, (size_t)h))) return 0;
    bm->BytesPerRow = (UWORD)w;
    bm->Rows = (UWORD)h;
    bm->Depth = (UBYTE)depth;
    bm->chunky = DASH_BM_CHUNKY;
    bm->width = w;
    bm->gen = 1;
    return 1;
}

/* uno de color directo: un ULONG 0x00RRGGBB por píxel */
static int bm_rgb_init(struct BitMap *bm, LONG w, LONG h)
{
    memset(bm, 0, sizeof *bm);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (!(bm->Planes[0] = calloc((size_t)w * (size_t)h, 4))) return 0;
    bm->BytesPerRow = (UWORD)(w * 4 > 0xFFFF ? 0xFFFF : w * 4);
    bm->Rows = (UWORD)h;
    bm->Depth = 32;
    bm->chunky = DASH_BM_RGB;
    bm->width = w;
    bm->gen = 1;
    return 1;
}

/* AllocBitMap da uno de planos, como el de un Amiga sin tarjeta gráfica: los runtimes leen y escriben sus planos
   (IFF, BOBs); el de la ventana es el único de un byte por píxel */
#define DASH_BM_PLANOS 0x504C414EUL
struct BitMap *AllocBitMap(ULONG w, ULONG h, ULONG depth, ULONG flags, const struct BitMap *amiga)
{
    struct BitMap *bm;
    UBYTE *planos;
    ULONG bpr = ((w + 15) >> 4) << 1, i;
    if (w == 0 || h == 0 || w > 32767 || h > 32767) return NULL;
    if (depth > 8 || (depth == 0 && es_rgb(amiga))) {             /* (de color directo, como los de RTG) */
        if (!(bm = malloc(sizeof *bm))) return NULL;
        if (!bm_rgb_init(bm, (LONG)w, (LONG)h)) { free(bm); return NULL; }
        return bm;
    }
    if (depth == 0) return NULL;
    if (!(bm = malloc(sizeof *bm))) return NULL;
    if (!(planos = calloc(1, (size_t)bpr * h * depth))) { free(bm); return NULL; }
    InitBitMap(bm, (LONG)depth, (LONG)w, (LONG)h);
    for (i = 0; i < depth; i++)
        bm->Planes[i] = (flags & BMF_INTERLEAVED) ? planos + i * bpr : planos + (size_t)i * bpr * h;
    if (flags & BMF_INTERLEAVED) bm->BytesPerRow = (UWORD)(bpr * depth);
    bm->chunky = DASH_BM_PLANOS;
    return bm;
}

void FreeBitMap(struct BitMap *bm)
{
    if (!bm || (!es_chunky(bm) && !es_rgb(bm) && bm->chunky != DASH_BM_PLANOS)) return;
    free(bm->Planes[0]);
    free(bm);
}

void InitBitMap(struct BitMap *bm, LONG depth, LONG w, LONG h)
{
    int i;
    bm->BytesPerRow = (UWORD)(((w + 15) >> 4) * 2);
    bm->Rows = (UWORD)h;
    bm->Depth = (UBYTE)depth;
    bm->Flags = 0;
    bm->pad = 0;
    bm->chunky = 0;
    bm->width = w;
    for (i = 0; i < 8; i++) bm->Planes[i] = NULL;
}

ULONG GetBitMapAttr(const struct BitMap *bm, ULONG attr)
{
    if (!bm) return 0;
    switch (attr) {
    case BMA_HEIGHT: return bm->Rows;
    case BMA_DEPTH: return bm->Depth;
    case BMA_WIDTH: return (ULONG)bm_ancho(bm);
    case BMA_FLAGS:
        if (es_chunky(bm) || es_rgb(bm)) return 0;
        return BMF_STANDARD | (bm_ancho(bm) != bm->BytesPerRow * 8 ? BMF_INTERLEAVED : 0);
    }
    return 0;
}

PLANEPTR AllocRaster(ULONG w, ULONG h) { return calloc(1, RASSIZE(w, h) ? RASSIZE(w, h) : 1); }
void FreeRaster(PLANEPTR p, ULONG w, ULONG h) { (void)w; (void)h; free(p); }
void BltClear(PLANEPTR p, ULONG bytes, ULONG flags)
{
    if (flags & 2) bytes = (bytes >> 16) * (bytes & 0xFFFF);
    if (p) memset(p, 0, bytes);
}

/* ---------------------------------------------------------------------------------------------------------------
   dónde dibuja un RastPort: su bitmap, el desplazamiento y el recorte de su capa */
typedef struct {
    struct BitMap *bm;
    LONG ox, oy;                   /* (x, y) del RastPort = (x + ox, y + oy) del bitmap */
    LONG x0, y0, x1, y1;           /* el recorte, en el bitmap */
    UBYTE mascara;
    const UWORD *patron;           /* el de relleno (SetAfPt): 2^patsz filas de 16 puntos; NULL si no hay */
    int patsz, jam2;
    UBYTE fondo;
} Lienzo;

static int lienzo(struct RastPort *rp, Lienzo *l)
{
    struct BitMap *bm = rp ? rp->BitMap : NULL;
    if (!bm || (!es_chunky(bm) && !bm->Planes[0])) return 0;
    paleta_para(bm);
    l->bm = bm;
    l->ox = l->oy = 0;
    l->x0 = l->y0 = 0;
    l->x1 = bm_ancho(bm) - 1;
    l->y1 = bm->Rows - 1;
    if (rp->Layer) {
        struct Layer *c = rp->Layer;
        l->ox = c->bounds.MinX;
        l->oy = c->bounds.MinY;
        if (c->bounds.MinX > l->x0) l->x0 = c->bounds.MinX;
        if (c->bounds.MinY > l->y0) l->y0 = c->bounds.MinY;
        if (c->bounds.MaxX < l->x1) l->x1 = c->bounds.MaxX;
        if (c->bounds.MaxY < l->y1) l->y1 = c->bounds.MaxY;
        if (c->ClipRegion) {
            const struct Rectangle *r = &c->ClipRegion->bounds;
            if (r->MinX + l->ox > l->x0) l->x0 = r->MinX + l->ox;
            if (r->MinY + l->oy > l->y0) l->y0 = r->MinY + l->oy;
            if (r->MaxX + l->ox < l->x1) l->x1 = r->MaxX + l->ox;
            if (r->MaxY + l->oy < l->y1) l->y1 = r->MaxY + l->oy;
        }
    }
    l->mascara = rp->Mask & mascara_prof(bm);
    l->patron = rp->AreaPtSz >= 0 ? rp->AreaPtrn : NULL;
    l->patsz = rp->AreaPtSz;
    l->jam2 = (rp->DrawMode & 3) == JAM2 && !(rp->DrawMode & COMPLEMENT);
    l->fondo = (UBYTE)rp->BgPen;
    bm->gen++;
    return l->x0 <= l->x1 && l->y0 <= l->y1;
}

/* un punto en coordenadas del RastPort con un modo: el color o, con COMPLEMENT, sus bits dados la vuelta */
static void punto(Lienzo *l, LONG x, LONG y, UBYTE pen, int complemento)
{
    x += l->ox;
    y += l->oy;
    if (x < l->x0 || x > l->x1 || y < l->y0 || y > l->y1) return;
    if (es_rgb(l->bm)) {                                            /* (la máscara de planos no cuenta) */
        ULONG *p = &RGB_PX(l->bm, x, y);
        *p = complemento ? *p ^ 0xFFFFFF : lapiz_rgb(pen);
        return;
    }
    if (es_chunky(l->bm)) {
        UBYTE *p = &l->bm->Planes[0][y * l->bm->BytesPerRow + x];
        *p = complemento ? *p ^ l->mascara : (UBYTE)((*p & ~l->mascara) | (pen & l->mascara));
    } else {
        UBYTE v = (UBYTE)bm_leer(l->bm, x, y);
        bm_poner(l->bm, x, y, complemento ? v ^ l->mascara : (UBYTE)((v & ~l->mascara) | (pen & l->mascara)));
    }
}

/* una fila de x0 a x1 (coordenadas del RastPort) */
static void tramo(Lienzo *l, LONG x0, LONG x1, LONG y, UBYTE pen, int complemento);

/* lo mismo con el patrón de relleno, si lo hay (RectFill, AreaEnd): un punto a 0 se salta (JAM1) o lleva el color de
   fondo (JAM2); el patrón va con las coordenadas del bitmap, como el del blitter */
static void tramo_area(Lienzo *l, LONG x0, LONG x1, LONG y, UBYTE pen, int complemento)
{
    UWORD fila;
    LONG x;
    if (!l->patron) { tramo(l, x0, x1, y, pen, complemento); return; }
    fila = l->patron[(y + l->oy) & ((1 << l->patsz) - 1)];
    if (fila == 0xFFFF) { tramo(l, x0, x1, y, pen, complemento); return; }
    for (x = x0; x <= x1; x++) {
        if (fila & (0x8000 >> ((x + l->ox) & 15))) punto(l, x, y, pen, complemento);
        else if (l->jam2) punto(l, x, y, l->fondo, 0);
    }
}

static void tramo(Lienzo *l, LONG x0, LONG x1, LONG y, UBYTE pen, int complemento)
{
    LONG x;
    x0 += l->ox; x1 += l->ox; y += l->oy;
    if (y < l->y0 || y > l->y1) return;
    if (x0 < l->x0) x0 = l->x0;
    if (x1 > l->x1) x1 = l->x1;
    if (x0 > x1) return;
    if (es_chunky(l->bm) && !complemento && l->mascara == 0xFF) {
        memset(&l->bm->Planes[0][y * l->bm->BytesPerRow + x0], pen, (size_t)(x1 - x0 + 1));
        return;
    }
    if (es_rgb(l->bm) && !complemento) {
        ULONG c = lapiz_rgb(pen), *p = &RGB_PX(l->bm, x0, y);
        for (x = x0; x <= x1; x++) *p++ = c;
        return;
    }
    for (x = x0; x <= x1; x++) punto(l, x - l->ox, y - l->oy, pen, complemento);
}

/* ---------------------------------------------------------------------------------------------------------------
   graphics: el RastPort y el dibujo */
void InitRastPort(struct RastPort *rp)
{
    /* (la fuente, ya con sus medidas: un bitmap de bitmap_create antes que nada, y gfx_text lee su línea base) */
    if (!topaz.tf_YSize) fuente_init();
    memset(rp, 0, sizeof *rp);
    rp->Mask = 0xFF;
    rp->FgPen = -1;
    rp->AOlPen = -1;
    rp->DrawMode = JAM2;
    rp->LinePtrn = 0xFFFF;
    rp->Flags = 0;
    rp->Font = &topaz;
    rp->TxHeight = topaz.tf_YSize;
    rp->TxWidth = topaz.tf_XSize;
    rp->TxBaseline = topaz.tf_Baseline;
    rp->PenWidth = rp->PenHeight = 1;
}

void SetAPen(struct RastPort *rp, ULONG pen) { rp->FgPen = (BYTE)pen; }
void SetBPen(struct RastPort *rp, ULONG pen) { rp->BgPen = (BYTE)pen; }
void SetDrMd(struct RastPort *rp, ULONG mode) { rp->DrawMode = (BYTE)mode; }
ULONG GetAPen(struct RastPort *rp) { return (UBYTE)rp->FgPen; }
ULONG GetBPen(struct RastPort *rp) { return (UBYTE)rp->BgPen; }
ULONG GetDrMd(struct RastPort *rp) { return (UBYTE)rp->DrawMode; }

void Move(struct RastPort *rp, LONG x, LONG y)
{
    rp->cp_x = (WORD)x;
    rp->cp_y = (WORD)y;
    rp->linpatcnt = 15;
}

void Draw(struct RastPort *rp, LONG x, LONG y)
{
    Lienzo l;
    LONG x0 = rp->cp_x, y0 = rp->cp_y, dx = labs(x - x0), dy = -labs(y - y0), sx = x0 < x ? 1 : -1, sy = y0 < y ? 1 : -1;
    LONG err = dx + dy, e2;
    int comp = (rp->DrawMode & COMPLEMENT) != 0, patron = rp->LinePtrn != 0xFFFF;
    if (lienzo(rp, &l))
        for (;;) {
            int bit = 1;
            if (patron) {
                bit = (rp->LinePtrn >> (rp->linpatcnt & 15)) & 1;
                rp->linpatcnt = (BYTE)((rp->linpatcnt - 1) & 15);
            }
            if (bit) punto(&l, x0, y0, (UBYTE)rp->FgPen, comp);
            else if ((rp->DrawMode & 3) == JAM2) punto(&l, x0, y0, (UBYTE)rp->BgPen, 0);
            if (x0 == x && y0 == y) break;
            e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    rp->cp_x = (WORD)x;
    rp->cp_y = (WORD)y;
}

void PolyDraw(struct RastPort *rp, LONG count, const WORD *xy)
{
    LONG i;
    for (i = 0; i < count; i++) Draw(rp, xy[2 * i], xy[2 * i + 1]);
}

void RectFill(struct RastPort *rp, LONG x1, LONG y1, LONG x2, LONG y2)
{
    Lienzo l;
    LONG y;
    if (x1 > x2 || y1 > y2 || !lienzo(rp, &l)) return;
    for (y = y1; y <= y2; y++) tramo_area(&l, x1, x2, y, (UBYTE)rp->FgPen, (rp->DrawMode & COMPLEMENT) != 0);
}

void SetRast(struct RastPort *rp, ULONG pen)
{
    Lienzo l;
    LONG y;
    if (!lienzo(rp, &l)) return;
    for (y = l.y0; y <= l.y1; y++) tramo(&l, l.x0 - l.ox, l.x1 - l.ox, y - l.oy, (UBYTE)pen, 0);
}

LONG WritePixel(struct RastPort *rp, LONG x, LONG y)
{
    Lienzo l;
    if (!lienzo(rp, &l)) return -1;
    if (x + l.ox < l.x0 || x + l.ox > l.x1 || y + l.oy < l.y0 || y + l.oy > l.y1) return -1;
    punto(&l, x, y, (UBYTE)rp->FgPen, (rp->DrawMode & COMPLEMENT) != 0);
    return 0;
}

LONG ReadPixel(struct RastPort *rp, LONG x, LONG y)
{
    Lienzo l;
    if (!lienzo(rp, &l)) return -1;
    l.bm->gen--;                                                    /* (leer no cambia nada) */
    x += l.ox;
    y += l.oy;
    if (x < l.x0 || x > l.x1 || y < l.y0 || y > l.y1) return -1;
    return es_rgb(l.bm) ? rgb_lapiz(bm_leer(l.bm, x, y)) : (LONG)bm_leer(l.bm, x, y);
}

void DrawEllipse(struct RastPort *rp, LONG cx, LONG cy, LONG a, LONG b)
{
    Lienzo l;
    long long a2 = (long long)a * a, b2 = (long long)b * b, x = 0, y = b, d;
    UBYTE pen = (UBYTE)rp->FgPen;
    int comp = (rp->DrawMode & COMPLEMENT) != 0;
    if (a < 0 || b < 0 || !lienzo(rp, &l)) return;
    if (a == 0 || b == 0) {
        LONG i;
        for (i = -a; i <= a; i++) punto(&l, cx + i, cy, pen, comp);
        for (i = -b; i <= b; i++) if (i) punto(&l, cx, cy + i, pen, comp);
        return;
    }
#define CUATRO(px, py) do { punto(&l, cx + (LONG)(px), cy + (LONG)(py), pen, comp); \
        if (px) punto(&l, cx - (LONG)(px), cy + (LONG)(py), pen, comp); \
        if (py) punto(&l, cx + (LONG)(px), cy - (LONG)(py), pen, comp); \
        if ((px) && (py)) punto(&l, cx - (LONG)(px), cy - (LONG)(py), pen, comp); } while (0)
    d = 4 * b2 - 4 * a2 * b + a2;
    while (b2 * x <= a2 * y) {
        CUATRO(x, y);
        if (d >= 0) { d -= 8 * a2 * (y - 1); y--; }
        d += 4 * b2 * (2 * x + 3);
        x++;
    }
    d = b2 * (2 * x + 1) * (2 * x + 1) + 4 * a2 * (y - 1) * (y - 1) - 4 * a2 * b2;
    while (y >= 0) {
        CUATRO(x, y);
        if (d <= 0) { d += 8 * b2 * (x + 1); x++; }
        d -= 8 * a2 * (y - 1) - 4 * a2;
        d -= 4 * a2;
        d += 4 * a2;
        y--;
    }
#undef CUATRO
}

void ScrollRaster(struct RastPort *rp, LONG dx, LONG dy, LONG x1, LONG y1, LONG x2, LONG y2)
{
    Lienzo l;
    LONG w, h, x, y, bx1, by1, bx2, by2;
    ULONG *copia, fondo, m;
    if (x1 > x2 || y1 > y2 || !lienzo(rp, &l)) return;
    fondo = es_rgb(l.bm) ? lapiz_rgb((UBYTE)rp->BgPen) : (UBYTE)rp->BgPen;
    m = es_rgb(l.bm) ? 0xFFFFFF : l.mascara;
    bx1 = x1 + l.ox; by1 = y1 + l.oy; bx2 = x2 + l.ox; by2 = y2 + l.oy;
    if (bx1 < l.x0) bx1 = l.x0;
    if (by1 < l.y0) by1 = l.y0;
    if (bx2 > l.x1) bx2 = l.x1;
    if (by2 > l.y1) by2 = l.y1;
    if (bx1 > bx2 || by1 > by2) return;
    w = bx2 - bx1 + 1;
    h = by2 - by1 + 1;
    if (!(copia = malloc(sizeof(ULONG) * (size_t)w * (size_t)h))) return;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) copia[y * w + x] = bm_leer(l.bm, bx1 + x, by1 + y);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            LONG sx = x + dx, sy = y + dy;
            ULONG v = sx >= 0 && sx < w && sy >= 0 && sy < h ? copia[sy * w + sx] : fondo;
            ULONG viejo = bm_leer(l.bm, bx1 + x, by1 + y);
            bm_poner(l.bm, bx1 + x, by1 + y, (viejo & ~m) | (v & m));
        }
    free(copia);
}

/* áreas: los vértices en el AreaInfo del programa (como el Amiga: 5 bytes por vértice); AreaEnd rellena par-impar */
#define AREA_MOVER 1
#define AREA_ELIPSE 2
static LONG area_pon(struct RastPort *rp, LONG x, LONG y, BYTE marca)
{
    struct AreaInfo *ai = rp->AreaInfo;
    if (!ai || ai->Count >= ai->MaxCount) return -1;
    ai->VctrTbl[2 * ai->Count] = (WORD)x;
    ai->VctrTbl[2 * ai->Count + 1] = (WORD)y;
    ai->FlagTbl[ai->Count] = marca;
    ai->Count++;
    ai->VctrPtr = ai->VctrTbl + 2 * ai->Count;
    ai->FlagPtr = ai->FlagTbl + ai->Count;
    return 0;
}

void InitArea(struct AreaInfo *ai, APTR buf, LONG max)
{
    ai->VctrTbl = ai->VctrPtr = (WORD *)buf;
    ai->FlagTbl = ai->FlagPtr = (BYTE *)buf + 4 * max;
    ai->Count = 0;
    ai->MaxCount = (WORD)max;
    ai->FirstX = ai->FirstY = 0;
}

void InitTmpRas(struct TmpRas *tr, PLANEPTR buf, LONG size) { tr->RasPtr = (BYTE *)buf; tr->Size = size; }
LONG AreaMove(struct RastPort *rp, LONG x, LONG y) { return area_pon(rp, x, y, AREA_MOVER); }
LONG AreaDraw(struct RastPort *rp, LONG x, LONG y) { return area_pon(rp, x, y, 0); }

LONG AreaEllipse(struct RastPort *rp, LONG cx, LONG cy, LONG a, LONG b)
{
    struct AreaInfo *ai = rp->AreaInfo;
    if (!ai || ai->Count + 2 > ai->MaxCount) return -1;
    area_pon(rp, cx, cy, AREA_ELIPSE);
    area_pon(rp, a, b, AREA_ELIPSE);
    return 0;
}

static int cmp_long(const void *a, const void *b)
{
    LONG x = *(const LONG *)a, y = *(const LONG *)b;
    return x < y ? -1 : x > y;
}

LONG AreaEnd(struct RastPort *rp)
{
    struct AreaInfo *ai = rp->AreaInfo;
    Lienzo l;
    LONG i, n, ymin = 0x7FFF, ymax = -0x8000, y, *xs;
    int comp, borde;
    UBYTE pen;
    if (!ai) return -1;
    n = ai->Count;
    if (!n || !lienzo(rp, &l)) { ai->Count = 0; return 0; }
    comp = (rp->DrawMode & COMPLEMENT) != 0;
    borde = (rp->Flags & AREAOUTLINE) != 0;
    pen = (UBYTE)rp->FgPen;
    /* las elipses, aparte */
    for (i = 0; i + 1 < n; i++)
        if (ai->FlagTbl[i] == AREA_ELIPSE) {
            LONG cx = ai->VctrTbl[2 * i], cy = ai->VctrTbl[2 * i + 1], a = ai->VctrTbl[2 * i + 2], b = ai->VctrTbl[2 * i + 3];
            for (y = -b; y <= b; y++) {
                double t = b ? 1.0 - (double)y * y / ((double)b * b) : 1.0;
                LONG hx = (LONG)(a * (t > 0 ? dash_raiz(t) : 0) + 0.5);
                tramo_area(&l, cx - hx, cx + hx, cy + y, pen, comp);
            }
            if (borde) {
                BYTE p = rp->FgPen;
                rp->FgPen = rp->AOlPen;
                DrawEllipse(rp, cx, cy, a, b);
                rp->FgPen = p;
            }
            i++;
        }
    for (i = 0; i < n; i++)
        if (ai->FlagTbl[i] != AREA_ELIPSE) {
            if (ai->VctrTbl[2 * i + 1] < ymin) ymin = ai->VctrTbl[2 * i + 1];
            if (ai->VctrTbl[2 * i + 1] > ymax) ymax = ai->VctrTbl[2 * i + 1];
        } else i++;
    xs = malloc(sizeof(LONG) * (size_t)(n + 2));
    for (y = ymin; xs && y <= ymax; y++) {
        LONG k = 0, ini = -1;
        for (i = 0; i <= n; i++) {
            /* las aristas de cada polígono (de un AreaMove al siguiente), cerrado */
            int fin = i == n || ai->FlagTbl[i] == AREA_MOVER || ai->FlagTbl[i] == AREA_ELIPSE;
            if (fin && ini >= 0 && i - 1 > ini) {
                LONG j;
                for (j = ini; j < i; j++) {
                    LONG a = j, b = j + 1 < i ? j + 1 : ini;
                    LONG ya = ai->VctrTbl[2 * a + 1], yb = ai->VctrTbl[2 * b + 1];
                    LONG xa = ai->VctrTbl[2 * a], xb = ai->VctrTbl[2 * b];
                    if (ya == yb || y < (ya < yb ? ya : yb) || y >= (ya < yb ? yb : ya)) continue;
                    xs[k++] = xa + (LONG)((double)(y - ya) * (xb - xa) / (yb - ya) + (xb >= xa ? 0.5 : -0.5));
                }
            }
            if (i < n && ai->FlagTbl[i] == AREA_ELIPSE) { ini = -1; i++; continue; }
            if (fin) ini = i;
        }
        qsort(xs, (size_t)k, sizeof(LONG), cmp_long);
        for (i = 0; i + 1 < k; i += 2) tramo_area(&l, xs[i], xs[i + 1], y, pen, comp);
    }
    free(xs);
    if (borde) {
        BYTE p = rp->FgPen;
        LONG ini = -1;
        rp->FgPen = rp->AOlPen;
        for (i = 0; i <= n; i++) {
            int fin = i == n || ai->FlagTbl[i] == AREA_MOVER || ai->FlagTbl[i] == AREA_ELIPSE;
            if (fin && ini >= 0) {
                LONG j;
                Move(rp, ai->VctrTbl[2 * ini], ai->VctrTbl[2 * ini + 1]);
                for (j = ini + 1; j < i; j++) Draw(rp, ai->VctrTbl[2 * j], ai->VctrTbl[2 * j + 1]);
                Draw(rp, ai->VctrTbl[2 * ini], ai->VctrTbl[2 * ini + 1]);
            }
            if (i < n && ai->FlagTbl[i] == AREA_ELIPSE) { ini = -1; i++; continue; }
            if (fin) ini = i;
        }
        rp->FgPen = p;
    }
    ai->Count = 0;
    ai->VctrPtr = ai->VctrTbl;
    ai->FlagPtr = ai->FlagTbl;
    return 0;
}

/* Flood: modo 0, hasta el color de AOlPen; modo 1, los píxeles del color del de (x, y) */
BOOL Flood(struct RastPort *rp, ULONG modo, LONG x, LONG y)
{
    Lienzo l;
    LONG w, h, *pila, n = 0, cap;
    UBYTE *visto;
    ULONG objetivo, borde = (UBYTE)rp->AOlPen;
    if (!lienzo(rp, &l)) return FALSE;
    if (es_rgb(l.bm)) borde = lapiz_rgb(borde);
    x += l.ox;
    y += l.oy;
    if (x < l.x0 || x > l.x1 || y < l.y0 || y > l.y1) return FALSE;
    w = l.x1 - l.x0 + 1;
    h = l.y1 - l.y0 + 1;
    objetivo = bm_leer(l.bm, x, y);
    cap = w * h + 1;
    visto = calloc((size_t)w, (size_t)h);
    pila = malloc(sizeof(LONG) * (size_t)cap);
    if (!visto || !pila) { free(visto); free(pila); return FALSE; }
    pila[n++] = (y - l.y0) * w + (x - l.x0);
    while (n) {
        LONG k = pila[--n], px = k % w + l.x0, py = k / w + l.y0;
        ULONG v;
        if (visto[k]) continue;
        v = bm_leer(l.bm, px, py);
        if (modo ? v != objetivo : v == borde) continue;
        visto[k] = 1;
        punto(&l, px - l.ox, py - l.oy, (UBYTE)rp->FgPen, (rp->DrawMode & COMPLEMENT) != 0);
        if (px > l.x0 && !visto[k - 1] && n < cap) pila[n++] = k - 1;
        if (px < l.x1 && !visto[k + 1] && n < cap) pila[n++] = k + 1;
        if (py > l.y0 && !visto[k - w] && n < cap) pila[n++] = k - w;
        if (py < l.y1 && !visto[k + w] && n < cap) pila[n++] = k + w;
    }
    free(visto);
    free(pila);
    return TRUE;
}

/* ---------------------------------------------------------------------------------------------------------------
   texto: la fuente de 8 x 8 (topaz 8, la única) */
struct TextFont *OpenFont(struct TextAttr *ta)
{
    if (!iniciado) fuente_init();
    if (ta && ta->ta_Name && strcmp((const char *)ta->ta_Name, "topaz.font")) return NULL;
    topaz.tf_Accessors++;
    return &topaz;
}

struct TextFont *OpenDiskFont(struct TextAttr *ta) { return OpenFont(ta); }
void CloseFont(struct TextFont *f) { if (f == &topaz && topaz.tf_Accessors) topaz.tf_Accessors--; }

LONG SetFont(struct RastPort *rp, struct TextFont *f)
{
    if (!f) return 0;
    rp->Font = f;
    rp->TxHeight = f->tf_YSize;
    rp->TxWidth = f->tf_XSize;
    rp->TxBaseline = f->tf_Baseline;
    return 1;
}

ULONG SetSoftStyle(struct RastPort *rp, ULONG estilo, ULONG cuales)
{
    cuales &= FSF_BOLD | FSF_ITALIC | FSF_UNDERLINED;
    rp->AlgoStyle = (UBYTE)((rp->AlgoStyle & ~cuales) | (estilo & cuales));
    return rp->AlgoStyle;
}

ULONG AskSoftStyle(struct RastPort *rp) { (void)rp; return FSF_BOLD | FSF_ITALIC | FSF_UNDERLINED; }

/* Otra fuente que la topaz de 8 (Dash 3.0, E12c: las fuentes web de Tachyon, runtime/fontweb): una TextFont del
   Amiga con sus glifos en tf_CharData (una tira de bits por fila, tf_Modulo bytes), tf_CharLoc (bit de inicio << 16 |
   ancho), y si es proporcional tf_CharSpace y tf_CharKern. Lo que no tiene, el glifo de después del último. */
static const struct TextFont *otra_fuente(const struct RastPort *rp)
{
    const struct TextFont *f = rp ? rp->Font : NULL;
    return f && f != &topaz && f->tf_CharData && f->tf_CharLoc && f->tf_YSize > 0 && f->tf_HiChar >= f->tf_LoChar
        ? f : NULL;
}
static LONG fglifo(const struct TextFont *f, ULONG c)
{
    return c < f->tf_LoChar || c > f->tf_HiChar ? f->tf_HiChar - f->tf_LoChar + 1 : (LONG)(c - f->tf_LoChar);
}
static LONG glifo_kern(const struct TextFont *f, LONG i) { return f->tf_CharKern ? ((const WORD *)f->tf_CharKern)[i] : 0; }
static LONG glifo_avance(const struct TextFont *f, LONG i)
{
    return glifo_kern(f, i) + ((f->tf_Flags & FPF_PROPORTIONAL) && f->tf_CharSpace ? ((const WORD *)f->tf_CharSpace)[i]
                                                                                    : f->tf_XSize);
}
static LONG fuente_ancho(const struct TextFont *f, CONST_STRPTR s, ULONG n)
{
    const UBYTE *p = s, *fin = s + n;
    LONG w = 0;
    while (p < fin) w += glifo_avance(f, fglifo(f, utf8_sig(&p, fin)));
    return w;
}

WORD TextLength(struct RastPort *rp, CONST_STRPTR s, ULONG n)
{
    const struct TextFont *f = otra_fuente(rp);
    return (WORD)(f ? fuente_ancho(f, s, n) : caracteres(s, n) * 8);
}

WORD TextExtent(struct RastPort *rp, CONST_STRPTR s, LONG n, struct TextExtent *te)
{
    const struct TextFont *f = otra_fuente(rp);
    LONG w = TextLength(rp, s, (ULONG)n), alto = f ? f->tf_YSize : 8, base = f ? f->tf_Baseline : 6;
    te->te_Width = (UWORD)w;
    te->te_Height = (UWORD)alto;
    te->te_Extent.MinX = 0;
    te->te_Extent.MinY = (WORD)-base;
    te->te_Extent.MaxX = (WORD)(w + ((rp->AlgoStyle & FSF_BOLD) ? (f ? f->tf_BoldSmear : 1) : 0) - 1);
    te->te_Extent.MaxY = (WORD)(alto - 1 - base);
    return (WORD)w;
}

ULONG TextFit(struct RastPort *rp, CONST_STRPTR s, ULONG n, struct TextExtent *te, struct TextExtent *ce, LONG dir,
              ULONG ancho, ULONG alto)
{
    const UBYTE *p = s, *fin = s + n;
    const struct TextFont *f = otra_fuente(rp);
    ULONG k = 0;
    (void)ce; (void)dir;
    if (alto < (ULONG)(f ? f->tf_YSize : 8)) return 0;
    if (f) {
        LONG w = 0;
        while (p < fin) {
            const UBYTE *q = p;
            LONG a = glifo_avance(f, fglifo(f, utf8_sig(&q, fin)));
            if (w + a > (LONG)ancho) break;
            w += a;
            p = q;
        }
    } else
        while (p < fin && (k + 1) * 8 <= ancho) { utf8_sig(&p, fin); k++; }
    if (te) TextExtent(rp, s, (LONG)(p - s), te);
    return (ULONG)(p - s);
}

/* Las fuentes web con sus grises (runtime/fontweb, en un escritorio): el byte de cobertura del punto (bit k de la fila
   fil del plano de 1 bit), o -1 si la fuente no los tiene */
static const UBYTE *fuente_grises(const struct TextFont *f)
{
    const char *nombre = f->tf_Message.mn_Node.ln_Name;
    if (!nombre || strcmp(nombre, "dash-web-gris.font")) return NULL;
    return (const UBYTE *)f->tf_CharData + (size_t)f->tf_Modulo * f->tf_YSize;
}
/* un punto de texto con su cobertura (0-255) sobre un bitmap de color directo: el color del lápiz mezclado con el
   que hay */
static void punto_mezcla(Lienzo *l, LONG x, LONG y, ULONG rgb, int a)
{
    ULONG *p, d;
    x += l->ox;
    y += l->oy;
    if (a <= 0 || x < l->x0 || x > l->x1 || y < l->y0 || y > l->y1) return;
    p = &RGB_PX(l->bm, x, y);
    if (a >= 255) { *p = rgb & 0xFFFFFF; return; }
    d = *p;
    *p = ((((rgb >> 16) & 255) * a + ((d >> 16) & 255) * (255 - a)) / 255) << 16 |
         ((((rgb >> 8) & 255) * a + ((d >> 8) & 255) * (255 - a)) / 255) << 8 |
         (((rgb & 255) * a + (d & 255) * (255 - a)) / 255);
}

LONG Text(struct RastPort *rp, CONST_STRPTR s, ULONG n)
{
    Lienzo l;
    const UBYTE *p = s, *fin = s + n;
    int modo = rp->DrawMode, comp = (modo & COMPLEMENT) != 0, inv = (modo & INVERSVID) != 0;
    int jam2 = (modo & 3) == JAM2 && !comp;
    LONG x = rp->cp_x, arriba = rp->cp_y - topaz.tf_Baseline;
    UBYTE fg = (UBYTE)(inv ? rp->BgPen : rp->FgPen), bg = (UBYTE)(inv ? rp->FgPen : rp->BgPen);
    int ok;
    const struct TextFont *f = otra_fuente(rp);
    if (!iniciado) fuente_init();
    ok = lienzo(rp, &l);
    if (f) {
        LONG alto = f->tf_YSize, smear = f->tf_BoldSmear ? f->tf_BoldSmear : 1, fil, b;
        const UBYTE *datos = (const UBYTE *)f->tf_CharData;
        /* (con grises solo en color directo y pintando, no invirtiendo) */
        const UBYTE *grises = ok && es_rgb(l.bm) && !comp ? fuente_grises(f) : NULL;
        arriba = rp->cp_y - f->tf_Baseline;
        while (ok && p < fin) {
            LONG i = fglifo(f, utf8_sig(&p, fin)), avance = glifo_avance(f, i), x0 = x + glifo_kern(f, i);
            ULONG loc = ((const ULONG *)f->tf_CharLoc)[i];
            LONG bit0 = (LONG)(loc >> 16), ancho = (LONG)(loc & 0xFFFF);
            if (jam2)
                for (fil = 0; fil < alto; fil++)
                    for (b = 0; b < avance; b++) punto(&l, x + b, arriba + fil, bg, 0);
            if (grises) {
                LONG mod = (LONG)f->tf_Modulo * 8, extra = (rp->AlgoStyle & FSF_BOLD) ? smear : 0;
                ULONG rgb = lapiz_rgb(fg);
                for (fil = 0; fil < alto; fil++) {
                    const UBYTE *fila = grises + (size_t)fil * mod + bit0;
                    int desp = (rp->AlgoStyle & FSF_ITALIC) ? (f->tf_Baseline - fil) / 2 : 0;
                    for (b = 0; b < ancho + extra; b++) {
                        /* (la negrita: lo más oscuro del punto y de los que tiene a la izquierda, hasta smear) */
                        LONG s2, a = 0;
                        for (s2 = 0; s2 <= extra; s2++)
                            if (b - s2 >= 0 && b - s2 < ancho && fila[b - s2] > a) a = fila[b - s2];
                        punto_mezcla(&l, x0 + b + desp, arriba + fil, rgb, (int)a);
                    }
                }
            } else
            for (fil = 0; fil < alto; fil++) {
                const UBYTE *fila = datos + (size_t)fil * f->tf_Modulo;
                int desp = (rp->AlgoStyle & FSF_ITALIC) ? (f->tf_Baseline - fil) / 2 : 0;
                for (b = 0; b < ancho; b++) {
                    LONG k = bit0 + b, s2;
                    if (!(fila[k >> 3] & (0x80 >> (k & 7)))) continue;
                    punto(&l, x0 + b + desp, arriba + fil, fg, comp);
                    if (rp->AlgoStyle & FSF_BOLD)
                        for (s2 = 1; s2 <= smear; s2++) punto(&l, x0 + b + desp + s2, arriba + fil, fg, comp);
                }
            }
            if ((rp->AlgoStyle & FSF_UNDERLINED) && f->tf_Baseline + 1 < alto)
                for (b = 0; b < avance; b++) punto(&l, x + b, arriba + f->tf_Baseline + 1, fg, comp);
            x += avance;
        }
        if (!ok) x += fuente_ancho(f, s, n);
        rp->cp_x = (WORD)x;
        return 0;
    }
    while (p < fin) {
        ULONG c = utf8_sig(&p, fin);
        const UBYTE *g = glifos[c < 256 ? c : 0x7F];
        int f, b;
        if (c < 32 || c == 0x7F || (c >= 0x80 && c < 0xA0) || c > 255) g = glifos[0x7F];
        for (f = 0; ok && f < 8; f++) {
            UBYTE fila = g[f];
            int desp = (rp->AlgoStyle & FSF_ITALIC) ? (6 - f) / 2 : 0;
            if (rp->AlgoStyle & FSF_BOLD) fila |= fila >> 1;
            if ((rp->AlgoStyle & FSF_UNDERLINED) && f == 7) fila = 0xFF;
            for (b = 0; b < 8; b++) {
                int on = (fila & (0x80 >> b)) != 0;
                if (inv) on = !on;
                if (on) punto(&l, x + b + desp, arriba + f, fg, comp);
                else if (jam2) punto(&l, x + b + desp, arriba + f, bg, 0);
            }
        }
        x += 8;
    }
    rp->cp_x = (WORD)x;
    return 0;
}

/* ---------------------------------------------------------------------------------------------------------------
   blits: el minterm sobre los bits de cada píxel (el del Amiga, plano a plano) */
static UBYTE minterm_aplica(ULONG minterm, UBYTE b, UBYTE c)
{
    UBYTE r = 0;
    if (minterm & 0x80) r |= b & c;
    if (minterm & 0x40) r |= b & ~c;
    if (minterm & 0x20) r |= ~b & c;
    if (minterm & 0x10) r |= ~b & ~c;
    return r;
}

/* copia w x h de un bitmap (sx, sy) a un lienzo (dx, dy, en coordenadas del bitmap destino), con su recorte; con
   máscara (un plano de bits), solo donde está a 1 */
static void blit(const struct BitMap *src, LONG sx, LONG sy, Lienzo *l, LONG dx, LONG dy, LONG w, LONG h,
                 ULONG minterm, const UBYTE *mask, LONG mask_bpr)
{
    LONG x, y, sw = bm_ancho(src), sh = src->Rows;
    ULONG *tmp, m = es_rgb(l->bm) ? 0xFFFFFF : l->mascara;
    if (sx < 0) { dx -= sx; w += sx; sx = 0; }
    if (sy < 0) { dy -= sy; h += sy; sy = 0; }
    if (sx + w > sw) w = sw - sx;
    if (sy + h > sh) h = sh - sy;
    if (dx < l->x0) { sx += l->x0 - dx; w -= l->x0 - dx; dx = l->x0; }
    if (dy < l->y0) { sy += l->y0 - dy; h -= l->y0 - dy; dy = l->y0; }
    if (dx + w - 1 > l->x1) w = l->x1 - dx + 1;
    if (dy + h - 1 > l->y1) h = l->y1 - dy + 1;
    if (w <= 0 || h <= 0) return;
    /* la fuente, aparte (puede ser el mismo bitmap) */
    if (!(tmp = malloc(sizeof(ULONG) * (size_t)w * (size_t)h))) return;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) tmp[y * w + x] = valor_a(src, l->bm, bm_leer(src, sx + x, sy + y));
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            ULONG b = tmp[y * w + x], c, r;
            if (mask && !(mask[(sy + y) * mask_bpr + ((sx + x) >> 3)] & (0x80 >> ((sx + x) & 7)))) continue;
            c = bm_leer(l->bm, dx + x, dy + y);
            if ((minterm & 0xF0) == 0xC0 || (mask && (minterm & 0xE0) == 0xE0)) r = b;
            else r = (ULONG)minterm_aplica(minterm, (UBYTE)b, (UBYTE)c)            /* (byte a byte: B, G, R) */
                     | (ULONG)minterm_aplica(minterm, (UBYTE)(b >> 8), (UBYTE)(c >> 8)) << 8
                     | (ULONG)minterm_aplica(minterm, (UBYTE)(b >> 16), (UBYTE)(c >> 16)) << 16;
            bm_poner(l->bm, dx + x, dy + y, (c & ~m) | (r & m));
        }
    free(tmp);
}

LONG BltBitMap(const struct BitMap *src, LONG sx, LONG sy, struct BitMap *dst, LONG dx, LONG dy, LONG w, LONG h,
               ULONG minterm, ULONG mask, PLANEPTR temp)
{
    Lienzo l;
    (void)temp;
    if (!src || !dst) return 0;
    l.bm = dst;
    l.ox = l.oy = 0;
    l.x0 = l.y0 = 0;
    l.x1 = bm_ancho(dst) - 1;
    l.y1 = dst->Rows - 1;
    l.mascara = (UBYTE)mask & mascara_prof(dst);
    l.patron = NULL;
    dst->gen++;
    blit(src, sx, sy, &l, dx, dy, w, h, minterm, NULL, 0);
    return dst->Depth;
}

void BltBitMapRastPort(const struct BitMap *src, LONG sx, LONG sy, struct RastPort *rp, LONG dx, LONG dy, LONG w,
                       LONG h, ULONG minterm)
{
    Lienzo l;
    if (src && lienzo(rp, &l)) blit(src, sx, sy, &l, dx + l.ox, dy + l.oy, w, h, minterm, NULL, 0);
}

void BltMaskBitMapRastPort(const struct BitMap *src, LONG sx, LONG sy, struct RastPort *rp, LONG dx, LONG dy,
                           LONG w, LONG h, ULONG minterm, PLANEPTR mask)
{
    Lienzo l;
    LONG mbpr;
    if (!src || !lienzo(rp, &l)) return;
    mbpr = es_chunky(src) || es_rgb(src) ? ((src->width + 15) >> 4) << 1 : bm_ancho(src) >> 3;
    blit(src, sx, sy, &l, dx + l.ox, dy + l.oy, w, h, minterm, mask, mbpr);
}

/* Un dibujo de un bit por punto: los unos con el color de frente; los ceros, nada (JAM1) o el de fondo (JAM2) */
void BltTemplate(const UBYTE *src, LONG sx, LONG mod, struct RastPort *rp, LONG dx, LONG dy, LONG w, LONG h)
{
    Lienzo l;
    LONG x, y, e;
    int comp, inv;
    if (!src || !lienzo(rp, &l)) return;
    comp = (rp->DrawMode & COMPLEMENT) != 0;
    inv = (rp->DrawMode & INVERSVID) != 0;
    for (y = 0; y < h; y++, src += mod) {
        if (dy + y + l.oy < l.y0 || dy + y + l.oy > l.y1) continue;
        for (x = 0; x < w; x = e) {                                 /* cada tramo de bits iguales, de una vez */
            int b = (src[(sx + x) >> 3] >> (7 - ((sx + x) & 7))) & 1;
            for (e = x + 1; e < w && ((src[(sx + e) >> 3] >> (7 - ((sx + e) & 7))) & 1) == b; e++) ;
            if (b != inv) tramo(&l, dx + x, dx + e - 1, dy + y, (UBYTE)rp->FgPen, comp);
            else if (l.jam2) tramo(&l, dx + x, dx + e - 1, dy + y, l.fondo, 0);
        }
    }
}

void ClipBlit(struct RastPort *srp, LONG sx, LONG sy, struct RastPort *drp, LONG dx, LONG dy, LONG w, LONG h,
              ULONG minterm)
{
    Lienzo ls, ld;
    if (!lienzo(srp, &ls)) return;
    ls.bm->gen--;
    if (!lienzo(drp, &ld)) return;
    sx += ls.ox;
    sy += ls.oy;
    /* (lo que de la fuente cae fuera de su capa no se copia) */
    if (sx < ls.x0) { dx += ls.x0 - sx; w -= ls.x0 - sx; sx = ls.x0; }
    if (sy < ls.y0) { dy += ls.y0 - sy; h -= ls.y0 - sy; sy = ls.y0; }
    if (sx + w - 1 > ls.x1) w = ls.x1 - sx + 1;
    if (sy + h - 1 > ls.y1) h = ls.y1 - sy + 1;
    blit(ls.bm, sx, sy, &ld, dx + ld.ox, dy + ld.oy, w, h, minterm, NULL, 0);
}

void WriteChunkyPixels(struct RastPort *rp, ULONG x1, ULONG y1, ULONG x2, ULONG y2, const UBYTE *a, LONG bpr)
{
    Lienzo l;
    LONG x, y;
    if (!lienzo(rp, &l)) return;
    for (y = (LONG)y1; y <= (LONG)y2; y++)
        for (x = (LONG)x1; x <= (LONG)x2; x++) punto(&l, x, y, a[(y - (LONG)y1) * bpr + (x - (LONG)x1)], 0);
}

LONG WritePixelArray8(struct RastPort *rp, ULONG x1, ULONG y1, ULONG x2, ULONG y2, UBYTE *a, struct RastPort *t)
{
    (void)t;
    WriteChunkyPixels(rp, x1, y1, x2, y2, a, (LONG)(((x2 - x1 + 1) + 15) & ~15UL));
    return (LONG)((x2 - x1 + 1) * (y2 - y1 + 1));
}

LONG ReadPixelArray8(struct RastPort *rp, ULONG x1, ULONG y1, ULONG x2, ULONG y2, UBYTE *a, struct RastPort *t)
{
    LONG x, y, bpr = (LONG)(((x2 - x1 + 1) + 15) & ~15UL), v;
    (void)t;
    for (y = (LONG)y1; y <= (LONG)y2; y++)
        for (x = (LONG)x1; x <= (LONG)x2; x++) {
            v = ReadPixel(rp, x, y);
            a[(y - (LONG)y1) * bpr + (x - (LONG)x1)] = (UBYTE)(v < 0 ? 0 : v);
        }
    return (LONG)((x2 - x1 + 1) * (y2 - y1 + 1));
}

ULONG BitMapScale(struct BitScaleArgs *a)
{
    LONG dw, dh, x, y;
    struct BitMap *d = a->bsa_DestBitMap;
    if (!a->bsa_XSrcFactor || !a->bsa_YSrcFactor || !d) return 0;
    dw = (LONG)a->bsa_SrcWidth * a->bsa_XDestFactor / a->bsa_XSrcFactor;
    dh = (LONG)a->bsa_SrcHeight * a->bsa_YDestFactor / a->bsa_YSrcFactor;
    a->bsa_DestWidth = (UWORD)dw;
    a->bsa_DestHeight = (UWORD)dh;
    d->gen++;
    for (y = 0; y < dh; y++)
        for (x = 0; x < dw; x++) {
            LONG sx = a->bsa_SrcX + x * a->bsa_SrcWidth / (dw ? dw : 1);
            LONG sy = a->bsa_SrcY + y * a->bsa_SrcHeight / (dh ? dh : 1);
            LONG tx = a->bsa_DestX + x, ty = a->bsa_DestY + y;
            if (tx < bm_ancho(d) && ty < d->Rows && sx < bm_ancho(a->bsa_SrcBitMap) && sy < a->bsa_SrcBitMap->Rows)
                bm_poner(d, tx, ty, valor_a(a->bsa_SrcBitMap, d, bm_leer(a->bsa_SrcBitMap, sx, sy)));
        }
    return (ULONG)dw;
}

void WaitBlit(void) {}
void OwnBlitter(void) {}
void DisownBlitter(void) {}

/* ---------------------------------------------------------------------------------------------------------------
   layers.library: una capa es un rectángulo del bitmap que recorta (el dibujo recorta siempre) */
struct Layer_Info *NewLayerInfo(void) { return calloc(1, sizeof(struct Layer_Info)); }
void DisposeLayerInfo(struct Layer_Info *li) { free(li); }
BOOL InstallLayerInfoHook(struct Layer_Info *li, const struct Hook *h) { (void)li; (void)h; return TRUE; }

struct Layer *CreateUpfrontHookLayer(struct Layer_Info *li, struct BitMap *bm, LONG x0, LONG y0, LONG x1, LONG y1,
                                     LONG flags, struct Hook *hook, struct BitMap *super)
{
    struct Layer *c = calloc(1, sizeof *c);
    (void)bm; (void)super;
    if (!c) return NULL;
    c->bounds.MinX = (WORD)x0;
    c->bounds.MinY = (WORD)y0;
    c->bounds.MaxX = (WORD)x1;
    c->bounds.MaxY = (WORD)y1;
    c->Width = (WORD)(x1 - x0 + 1);
    c->Height = (WORD)(y1 - y0 + 1);
    c->Flags = (UWORD)flags;
    c->LayerInfo = li;
    c->BackFill = hook;
    return c;
}

struct Layer *CreateUpfrontLayer(struct Layer_Info *li, struct BitMap *bm, LONG x0, LONG y0, LONG x1, LONG y1,
                                 LONG flags, struct BitMap *super)
{
    return CreateUpfrontHookLayer(li, bm, x0, y0, x1, y1, flags, LAYERS_BACKFILL, super);
}

LONG DeleteLayer(LONG dummy, struct Layer *c) { (void)dummy; free(c); return TRUE; }
void LockLayerInfo(struct Layer_Info *li) { (void)li; }
void UnlockLayerInfo(struct Layer_Info *li) { (void)li; }
void LockLayer(LONG dummy, struct Layer *c) { (void)dummy; (void)c; }
void UnlockLayer(struct Layer *c) { (void)c; }
struct Layer *WhichLayer(struct Layer_Info *li, LONG x, LONG y) { (void)li; (void)x; (void)y; return NULL; }

/* ---------------------------------------------------------------------------------------------------------------
   el arranque: SDL, la pantalla del Workbench, los eventos de prueba */
#define MAX_GUION 64
static struct { unsigned long ms; char tipo; LONG a, b; } guion[MAX_GUION];
static int n_guion = 0, i_guion = 0;
static unsigned long t_primera = 0;       /* ms: cuándo se abrió la primera ventana (0: ninguna aún) */
static const char *foto = NULL;
static long foto_ms = -1;
static int foto_hecha = 0;

static void guion_leer(const char *s)
{
    while (s && *s && n_guion < MAX_GUION) {
        char tipo[16];
        int k = 0;
        unsigned long ms;
        LONG a = 0, b = 0;
        char *fin;
        while (*s == ',' || *s == ' ') s++;
        while (*s && *s != '@' && k < 15) tipo[k++] = *s++;
        tipo[k] = 0;
        if (*s != '@') break;
        ms = strtoul(s + 1, &fin, 10);
        s = fin;
        if (*s == ':') {
            s++;
            if (!strcmp(tipo, "text")) {                       /* text@ms:hola: una tecla cada 20 ms */
                unsigned long t2 = ms;
                while (*s && *s != ',' && n_guion < MAX_GUION) {
                    guion[n_guion].ms = t2;
                    guion[n_guion].a = (UBYTE)*s++;
                    guion[n_guion].b = 0;
                    guion[n_guion].tipo = 'k';
                    n_guion++;
                    t2 += 20;
                }
                continue;
            }
            if (!strcmp(tipo, "key")) { a = (UBYTE)*s; if (*s) s++; }
            else {
                a = strtol(s, &fin, 0);
                s = fin;
                if (*s == ',' && (s[1] == '-' || (s[1] >= '0' && s[1] <= '9'))) { b = strtol(s + 1, &fin, 0); s = fin; }
            }
        }
        guion[n_guion].ms = ms;
        guion[n_guion].a = a;
        guion[n_guion].b = b;
        guion[n_guion].tipo = !strcmp(tipo, "close") ? 'c' : !strcmp(tipo, "key") ? 'k' : !strcmp(tipo, "raw") ? 'r' :
                              !strcmp(tipo, "click") ? 'p' : !strcmp(tipo, "rclick") ? 'd' : !strcmp(tipo, "move") ? 'm' :
                              !strcmp(tipo, "down") ? '1' : !strcmp(tipo, "up") ? '2' : !strcmp(tipo, "rdown") ? '3' :
                              !strcmp(tipo, "rup") ? '4' : !strcmp(tipo, "mdown") ? '5' : !strcmp(tipo, "mup") ? '6' :
                              !strcmp(tipo, "rawdown") ? 'K' : !strcmp(tipo, "rawup") ? 'U' :
                              !strcmp(tipo, "wheel") ? 'w' : !strcmp(tipo, "wheelpart") ? 'W' : 0;
        if (guion[n_guion].tipo) n_guion++;
    }
}

static void iniciar(void)
{
    LONG w = 1920, h = 1080;
    const char *e;
    if (iniciado) return;
    fuente_init();
    iniciado = 1;
    tarea.tc_Node.ln_Name = (char *)"dash";
    tarea.tc_Node.ln_Type = NT_PROCESS;
    tarea.tc_SigAlloc = 0xFFFF;                    /* (las 16 de abajo son del sistema, como en el Amiga) */
    NewList(&puerto_intuition.mp_MsgList);
    /* (SDL 3 elige X11 antes que Wayland si el compositor no tiene wp_fifo, como niri; por XWayland la pantalla completa
       se quedaba en una ventana en mosaico: Wayland primero, salvo que SDL_VIDEO_DRIVER diga otra cosa) */
    if (getenv("WAYLAND_DISPLAY") && !getenv("SDL_VIDEO_DRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
    fin_instalar();
    if (SDL_Init(SDL_INIT_VIDEO)) {
        const SDL_DisplayMode *m = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
        con_sdl = 1;
        if (m && m->w > 0 && m->h > 0) { w = m->w; h = m->h; }
    }
    paleta_init(&wb_pal);
    wb.Width = (WORD)w;
    wb.Height = (WORD)h;
    wb.Flags = WBENCHSCREEN | PUBLICSCREEN | SHOWTITLE;
    wb.Title = wb.DefaultTitle = (STRPTR)"Workbench Screen";
    wb.BarHeight = 10;
    wb.BarVBorder = 1;
    wb.BarHBorder = 5;
    wb.MenuVBorder = 2;
    wb.MenuHBorder = 4;
    wb.WBorTop = 2;
    wb.WBorLeft = 4;
    wb.WBorRight = 4;
    wb.WBorBottom = 2;
    wb.Font = &topaz_attr;
    wb.DetailPen = 0;
    wb.BlockPen = 1;
    wb.ViewPort.ColorMap = &wb_pal.cm;
    wb_pal.cm.cm_vp = &wb.ViewPort;
    wb.ViewPort.DWidth = (WORD)w;
    wb.ViewPort.DHeight = (WORD)h;
    wb.ViewPort.Modes = HIRES;
    if (!bm_chunky_init(&wb.BitMap, w, h, 8)) bm_chunky_init(&wb.BitMap, 1, 1, 8);
    InitRastPort(&wb.RastPort);
    wb.RastPort.BitMap = &wb.BitMap;
    ibase.LibNode.lib_Version = 40;
    ibase.FirstScreen = &wb;
    ibase.ActiveScreen = &wb;
    gfx_lib.LibNode.lib_Version = 40;
    gfx_lib.DefaultFont = &topaz;
    gfx_lib.ChipRevBits0 = GFXF_HR_AGNUS | GFXF_HR_DENISE | GFXF_AA_ALICE | GFXF_AA_LISA;
    gfx_lib.NormalDisplayRows = 256;
    gfx_lib.NormalDisplayColumns = 640;
    guion_leer(getenv("DASH_EVENTS"));
    foto = getenv("DASH_SHOT");
    if ((e = getenv("DASH_SHOT_MS")) && *e) foto_ms = strtol(e, NULL, 10);
}

/* IntuitionBase (dash_dashos.h: un APTR que plat.c pone a 1) apunta a la nuestra desde el arranque */
/* los registros del chipset que leen los runtimes sin pasar por el sistema (el botón izquierdo en el PRA de la
   CIA-A, el derecho en POTGOR, los joysticks en JOY0DAT y JOY1DAT, la tecla en el SDR): una página en su dirección
   del Amiga, al día con SDL (hw_al_dia). Lo que escriben el blitter o el copper cae ahí sin efecto (no llegan:
   no hay memoria chip) */
#define CIAA_PRA ((volatile UBYTE *)0xBFE001)
#define CIAA_SDR ((volatile UBYTE *)0xBFEC01)
#define HW_JOY0DAT ((volatile UWORD *)0xDFF00A)
#define HW_JOY1DAT ((volatile UWORD *)0xDFF00C)
#define HW_POTGOR ((volatile UWORD *)0xDFF016)
static int hw_ok = 0;
static UWORD qual_raton, qual_teclas;
/* los contadores del puerto del ratón (JOY0DAT: X en el byte bajo, Y en el alto, con la vuelta a los 256): lo que
   se ha movido, en píxeles de la pantalla, aunque el puntero esté en el borde o escondido */
static double raton_cx, raton_cy;
static int tecla_abajo = -1;

#ifdef _WIN32
/* Windows reserva de 64 KB en 64 KB: el bloque que la contiene (win32.c), una vez */
int dash_posix_map(unsigned long at, unsigned long bytes);
static int hw_pagina(unsigned long at)
{
    static unsigned long hechos[8];
    unsigned long b = at & ~0xFFFFUL;
    int i;
    for (i = 0; i < 8 && hechos[i]; i++)
        if (hechos[i] == b) return 1;
    if (i == 8 || !dash_posix_map(b, 0x10000)) return 0;
    hechos[i] = b;
    return 1;
}
#elif defined(DASH_SIN_SDL)
/* DashOS nativo: una página de memoria en la dirección del Amiga (plat.c), como en Windows de 64 KB en 64 KB */
int dash_dashos_map_fixed(unsigned long at, unsigned long bytes) __attribute__((weak));
static int hw_pagina(unsigned long at)
{
    static unsigned long hechos[8];
    unsigned long b = at & ~0xFFFFUL;
    int i;
    for (i = 0; i < 8 && hechos[i]; i++)
        if (hechos[i] == b) return 1;
    if (i == 8 || !dash_dashos_map_fixed || !dash_dashos_map_fixed(b, 0x10000)) return 0;
    hechos[i] = b;
    return 1;
}
#else
static int hw_pagina(unsigned long at)
{
#ifdef MAP_FIXED_NOREPLACE
    void *p = mmap((void *)at, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
#else
    void *p = mmap((void *)at, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
#endif
    if (p == MAP_FAILED) return 0;
    if ((unsigned long)p != at) { munmap(p, 4096); return 0; }
    return 1;
}
#endif

static void hw_al_dia(void)
{
    UBYTE pra = 0xFF;
    UWORD potgor = 0xFFFF, j1 = 0;
    if (!hw_ok) return;
    if (qual_raton & IEQUALIFIER_LEFTBUTTON) pra &= (UBYTE)~0x40;
    if (qual_raton & IEQUALIFIER_RBUTTON) potgor &= (UWORD)~0x0400;
    if (qual_raton & IEQUALIFIER_MIDBUTTON) potgor &= (UWORD)~0x0100;
    if (con_sdl) {
        /* el joystick del puerto 2: los cursores y Control derecho (como FS-UAE con el teclado) */
        const bool *k = SDL_GetKeyboardState(NULL);
        int der = k[SDL_SCANCODE_RIGHT], izq = k[SDL_SCANCODE_LEFT], arr = k[SDL_SCANCODE_UP], aba = k[SDL_SCANCODE_DOWN];
        if (der) j1 |= 0x0002;
        if (izq) j1 |= 0x0200;
        if (aba != der) j1 |= 0x0001;                       /* (abajo: bit 1 xor bit 0) */
        if (arr != izq) j1 |= 0x0100;                       /* (arriba: bit 9 xor bit 8) */
        if (k[SDL_SCANCODE_RCTRL]) pra &= (UBYTE)~0x80;
    }
    *CIAA_PRA = pra;
    *HW_POTGOR = potgor;
    *HW_JOY0DAT = (UWORD)(((UWORD)((long)raton_cy & 255) << 8) | (UWORD)((long)raton_cx & 255));
    *HW_JOY1DAT = j1;
    *CIAA_SDR = tecla_abajo < 0 ? 0xFF : (UBYTE)~(tecla_abajo << 1);
}

__attribute__((constructor)) static void amiga_gui_arranque(void)
{
    struct TextFont *f = dash_plat_buffer_alloc(sizeof(struct TextFont));
    if (f) topaz_p = f;
    hw_ok = hw_pagina(0xBFE000) && hw_pagina(0xDFF000);
    hw_al_dia();
    exec_lib.LibNode.lib_Version = 40;
    exec_lib.AttnFlags = AFF_68010 | AFF_68020 | AFF_68030 | AFF_68040 | AFF_68881 | AFF_68882 | AFF_FPU40;
    ibase.LibNode.lib_Version = 40;
    IntuitionBase = (APTR)&ibase;
#ifdef DASH_SIN_SDL
    /* (DashOS: el runtime no abre bibliotecas; la graphics imitada, como la intuition, desde el arranque) */
    gfx_lib.LibNode.lib_Version = 40;
    {
        extern struct GfxBase *GfxBase __attribute__((weak));   /* (un programa sin graphics no lo tiene) */
        if (&GfxBase && !GfxBase) GfxBase = &gfx_lib;
    }
#endif
}

struct Library *OpenLibrary(CONST_STRPTR nombre, ULONG version)
{
    const char *n = (const char *)nombre;
    (void)version;
    if (!n) return NULL;
    if (!strcmp(n, "graphics.library")) { iniciar(); return &gfx_lib.LibNode; }
    if (!strcmp(n, "intuition.library")) { iniciar(); return &ibase.LibNode; }
    if (!strcmp(n, "layers.library")) return &lib_layers;
    if (!strcmp(n, "keymap.library")) return &lib_keymap;
    if (!strcmp(n, "diskfont.library")) return &lib_diskfont;
    if (!strcmp(n, "utility.library")) return &lib_utility;
    if (!strcmp(n, "exec.library")) return &exec_lib.LibNode;
    if (!strcmp(n, "gadtools.library")) { static struct Library gt; gt.lib_Version = 40; return &gt; }
    if (!strcmp(n, "cybergraphics.library")) { static struct Library cgx; cgx.lib_Version = 41; return &cgx; }
    return NULL;                                   /* (datatypes, Picasso96API...: no hay) */
}

void CloseLibrary(struct Library *lib) { (void)lib; }

/* ---------------------------------------------------------------------------------------------------------------
   enseñar: el interior de la ventana, con la paleta, en su textura */
static void foto_guardar(struct Ventana *v);
static int png_escribir(const char *nombre, const ULONG *rgb, LONG w, LONG h);
static void pantalla_escala(struct Pantalla *p);
static void foto_mirar(void);
static struct Pantalla *pantalla_de(const struct Screen *s);

/* lo que el motor de GadTools pinta encima (el menú abierto), sobre el interior ya en RGB */
static void capa_componer(struct Ventana *v, ULONG *rgb, LONG iw, LONG ih)
{
    int i;
    LONG x, y;
    if (!v->capa_bm) return;
    for (i = 0; i < v->capa_n; i++) {
        const struct Rectangle *z = &v->capa_z[i];
        LONG x1 = z->MaxX < iw - 1 ? z->MaxX : iw - 1, y1 = z->MaxY < ih - 1 ? z->MaxY : ih - 1;
        if (x1 >= v->capa_bm->BytesPerRow) x1 = v->capa_bm->BytesPerRow - 1;
        if (y1 >= v->capa_bm->Rows) y1 = v->capa_bm->Rows - 1;
        for (y = z->MinY < 0 ? 0 : z->MinY; y <= y1; y++)
            for (x = z->MinX < 0 ? 0 : z->MinX; x <= x1; x++)
                rgb[y * iw + x] = wb_pal.rgb[v->capa_bm->Planes[0][y * v->capa_bm->BytesPerRow + x]];
    }
}

void dash_gui_capa(struct Window *w, struct BitMap *bm, const struct Rectangle *zonas, int n)
{
    struct Ventana *v = (struct Ventana *)w;
    if (!v) return;
    if (n > 4) n = 4;
    v->capa_bm = n > 0 ? bm : NULL;
    v->capa_n = n > 0 ? n : 0;
    if (n > 0) memcpy(v->capa_z, zonas, sizeof(struct Rectangle) * (size_t)n);
    v->gen_vista = v->bm.gen - 1;
}

struct BitMap *dash_gui_bitmap(LONG w, LONG h)
{
    struct BitMap *bm = malloc(sizeof *bm);
    if (bm && !bm_chunky_init(bm, w, h, 8)) { free(bm); bm = NULL; }
    return bm;
}

/* uno de color directo (el lienzo de mui_canvas: imágenes y mezclas sin paleta) */
/* El portapapeles del sistema para clip_* (E12a, Tachyon; el runtime de Dash lo llama si está, ver HOST_CLIP_IO de
   codegen): su texto en UTF-8, en memoria de AllocVec, o NULL sin pantalla ni texto */
char *dash_gui_clip_get(void)
{
    char *t, *r = NULL;
    iniciar();
    if (!con_sdl || !(t = SDL_GetClipboardText())) return NULL;
    if (*t && (r = (char *)AllocVec(strlen(t) + 1, MEMF_ANY))) strcpy(r, t);
    SDL_free(t);
    return r;
}

void dash_gui_clip_set(const char *utf8)
{
    iniciar();
    if (con_sdl) SDL_SetClipboardText(utf8);
}

struct BitMap *dash_gui_bitmap_rgb(LONG w, LONG h)
{
    struct BitMap *bm = malloc(sizeof *bm);
    if (bm && !bm_rgb_init(bm, w, h)) { free(bm); bm = NULL; }
    return bm;
}

void dash_gui_mensaje(struct Window *w, ULONG clase, UWORD code, APTR iaddr);

const struct DashGtMotor *dash_gt_motor = NULL;

/* ¿ventanas de verdad, del sistema? (para los motores nativos de GadTools: no con "offscreen" ni "dummy") */
int dash_gui_nativa(void)
{
    const char *d;
    if (!con_sdl || !(d = SDL_GetCurrentVideoDriver())) return 0;
    return strcmp(d, "offscreen") && strcmp(d, "dummy");
}

/* el color del fondo (el lápiz 0 de la pantalla), 0xRRGGBB: el de los controles nativos */
unsigned long dash_gui_color_fondo(void) { return (unsigned long)(wb_pal.rgb[0] & 0xFFFFFF); }

/* el de un lápiz de la pantalla (la paleta nativa de GadTools) */
unsigned long dash_gui_color_lapiz(int n) { return n >= 0 && n < 256 ? (unsigned long)(wb_pal.rgb[n] & 0xFFFFFF) : 0; }

/* con controles nativos, el fondo (lápiz 0) es el del sistema: las ventanas se ven como las demás */
void dash_gui_pon_fondo(unsigned long rgb) { color_pon(&wb_pal.cm, 0, rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255); }

#ifdef _WIN32
/* el HWND de una ventana, para los controles de Windows (amiga_motor_win32.c). Su dibujo va por el renderer
   "software" de SDL, que copia por GDI y respeta los controles hijos (WS_CLIPCHILDREN): lo elige OpenWindowTagList */
void *dash_gui_hwnd(struct Window *win)
{
    struct Ventana *v = (struct Ventana *)win;
    if (!v || !v->sdl) return NULL;
    return SDL_GetPointerProperty(SDL_GetWindowProperties(v->sdl), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}
#endif

/* de píxeles del Amiga a los de la ventana del sistema, y al revés */
#define A_SIS(v, n) ((int)((float)(n) * (v)->esc + 0.5f))
#define A_AMIGA(v, n) ((LONG)((float)(n) / (v)->esc))

/* la escala de una ventana (amiga_motor_win32.c pone ahí sus controles) */
float dash_gui_escala(struct Window *win)
{
    struct Ventana *v = (struct Ventana *)win;
    return v && v->esc > 0 ? v->esc : 1.0f;
}

static void presentar(struct Ventana *v)
{
    LONG iw = v->w.GZZWidth, ih = v->w.GZZHeight, x, y;
    ULONG *fila;
    if (!v->sdl || iw <= 0 || ih <= 0 || (v->gen_vista == v->bm.gen && v->pal_vista == pal_gen)) return;
    if (!v->tex || v->tw != iw || v->th != ih) {
        if (v->tex) SDL_DestroyTexture(v->tex);
        v->tex = SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, iw, ih);
        if (!v->tex) return;
        SDL_SetTextureScaleMode(v->tex, v->esc != 1.0f ? SDL_SCALEMODE_PIXELART : SDL_SCALEMODE_NEAREST);
        v->tw = iw;
        v->th = ih;
    }
    if (!(fila = malloc(sizeof(ULONG) * (size_t)iw * (size_t)ih))) return;
    for (y = 0; y < ih; y++) {
        const UBYTE *s = v->bm.Planes[0] + (y + v->w.BorderTop) * v->bm.BytesPerRow + v->w.BorderLeft;
        for (x = 0; x < iw; x++) fila[y * iw + x] = wb_pal.rgb[s[x]];
    }
    capa_componer(v, fila, iw, ih);
    SDL_UpdateTexture(v->tex, NULL, fila, (int)(iw * 4));
    free(fila);
    SDL_RenderClear(v->ren);
    SDL_RenderTexture(v->ren, v->tex, NULL, NULL);
    SDL_RenderPresent(v->ren);
    v->gen_vista = v->bm.gen;
    v->pal_vista = pal_gen;
}

/* lo que enseña una pantalla propia: el bitmap de su RasInfo (el del doble búfer que se ve) */
static const struct BitMap *pantalla_bm(const struct Pantalla *p) { return p->ri.BitMap ? p->ri.BitMap : &p->s.BitMap; }

/* sus píxeles en 0x00RRGGBB, w x h, filas de paso ancho (ULONG) */
static void pantalla_pixeles(const struct Pantalla *p, ULONG *d, LONG paso)
{
    const struct BitMap *bm = pantalla_bm(p);
    LONG w = p->s.Width, h = p->s.Height, x, y, bw = bm_ancho(bm), bh = bm->Rows;
    for (y = 0; y < h; y++, d += paso) {
        if (y >= bh) { memset(d, 0, sizeof(ULONG) * (size_t)w); continue; }
        if (es_rgb(bm)) {
            memcpy(d, &RGB_PX(bm, 0, y), sizeof(ULONG) * (size_t)(w < bw ? w : bw));
        } else if (es_chunky(bm)) {
            const UBYTE *f = bm->Planes[0] + (size_t)y * bm->BytesPerRow;
            for (x = 0; x < w && x < bw; x++) d[x] = p->pal.rgb[f[x]];
        } else {
            for (x = 0; x < w && x < bw; x++) d[x] = p->pal.rgb[bm_leer(bm, x, y) & 255];
        }
        for (x = bw; x < w; x++) d[x] = 0;
    }
}

static void presentar_pantalla(struct Pantalla *p)
{
    const struct BitMap *bm = pantalla_bm(p);
    void *px;
    int paso;
    if (!p->sdl || !p->tex) return;
    if (p->bm_vista == bm && p->gen_vista == bm->gen && p->pal_vista == pal_gen) return;
    if (SDL_LockTexture(p->tex, NULL, &px, &paso)) {
        pantalla_pixeles(p, (ULONG *)px, paso / 4);
        SDL_UnlockTexture(p->tex);
    }
    SDL_SetRenderDrawColor(p->ren, 0, 0, 0, 255);
    SDL_RenderClear(p->ren);
    SDL_RenderTexture(p->ren, p->tex, NULL, NULL);
    SDL_RenderPresent(p->ren);
    p->bm_vista = bm;
    p->gen_vista = bm->gen;
    p->pal_vista = pal_gen;
}

/* una pantalla propia en un PNG (DASH_SHOT) */
static void foto_pantalla(struct Pantalla *p)
{
    ULONG *rgb;
    if (!foto || foto_hecha) return;
    foto_hecha = 1;
    if (!(rgb = malloc(sizeof(ULONG) * (size_t)p->s.Width * (size_t)p->s.Height))) return;
    pantalla_pixeles(p, rgb, p->s.Width);
    png_escribir(foto, rgb, p->s.Width, p->s.Height);
    free(rgb);
}

static void presentar_todo(void)
{
    struct Ventana *v;
    struct Pantalla *p;
    t_ultimo_vista = ahora_ms();
    for (v = ventanas; v; v = v->sig) presentar(v);
    for (p = pantallas; p; p = p->sig) presentar_pantalla(p);
    foto_mirar();
}

/* DASH_SHOT_MS: pasado el tiempo, la foto (con pantalla propia, la de delante) */
static void foto_mirar(void)
{
    if (foto && !foto_hecha && foto_ms >= 0 && t_primera && ahora_ms() - t_primera >= (unsigned long)foto_ms) {
        struct Ventana *u = ventanas;
        while (u && u->sig) u = u->sig;               /* (la primera que se abrió: la última de la lista) */
        if (pantallas) foto_pantalla(pantallas);
        else if (u) foto_guardar(u);
    }
}

/* ---------------------------------------------------------------------------------------------------------------
   los mensajes de Intuition */

static void mensaje(struct Ventana *v, ULONG clase, UWORD code, APTR iaddr)
{
    struct MensajeI *m;
    unsigned long long t;
    if (!v || !v->w.UserPort || !(v->w.IDCMPFlags & clase)) return;
    if (!(m = calloc(1, sizeof *m))) return;
    t = dash_plat_now_us();
    m->v = v;
    m->im.ExecMessage.mn_ReplyPort = &puerto_intuition;
    m->im.ExecMessage.mn_Length = sizeof(struct IntuiMessage);
    m->im.Class = clase;
    m->im.Code = code;
    m->im.Qualifier = qual_teclas | qual_raton;
    m->im.IAddress = clase == IDCMP_RAWKEY ? (APTR)&m->prev : iaddr ? iaddr : (APTR)&v->w;
    m->im.MouseX = v->w.MouseX;
    m->im.MouseY = v->w.MouseY;
    m->im.Seconds = (ULONG)(t / 1000000UL);
    m->im.Micros = (ULONG)(t % 1000000UL);
    m->im.IDCMPWindow = &v->w;
    if (clase == IDCMP_INTUITICKS) v->tick_pendiente = 1;
    PutMsg(v->w.UserPort, &m->im.ExecMessage);
}

void dash_gui_mensaje(struct Window *w, ULONG clase, UWORD code, APTR iaddr)
{
    mensaje((struct Ventana *)w, clase, code, iaddr);
}

/* la rueda, como NewMouse: RAWKEY 0x7A arriba y 0x7B abajo, una por muesca (rueda.h) */
static void rueda(struct Ventana *v, float y)
{
    int n;
    if (!v) return;
    for (n = rueda_muescas(y, ahora_ms()); n; n += n > 0 ? -1 : 1) {
        mensaje(v, IDCMP_RAWKEY, n > 0 ? 0x7A : 0x7B, NULL);
        mensaje(v, IDCMP_RAWKEY, n > 0 ? 0xFA : 0xFB, NULL);
    }
}

static struct Pantalla *pantalla_de_sdl(SDL_WindowID id)
{
    struct Pantalla *p;
    for (p = pantallas; p; p = p->sig) if (p->sdl && SDL_GetWindowID(p->sdl) == id) return p;
    return NULL;
}

/* la ventana de una pantalla propia que recibe lo que pasa en (x, y) de la pantalla: la activa si es de ella, si no
   la de delante que tiene el punto (o la de delante, sin punto) */
static struct Ventana *ventana_en(struct Pantalla *p, LONG x, LONG y, int con_punto)
{
    struct Window *w;
    if (activa && activa->w.WScreen == &p->s) return activa;
    for (w = p->s.FirstWindow; w; w = w->NextWindow)
        if (!con_punto || (x >= w->LeftEdge && y >= w->TopEdge && x < w->LeftEdge + w->Width && y < w->TopEdge + w->Height))
            return (struct Ventana *)w;
    return con_punto ? (struct Ventana *)p->s.FirstWindow : NULL;
}

static struct Ventana *de_sdl(SDL_WindowID id)
{
    struct Ventana *v;
    struct Pantalla *p;
    for (v = ventanas; v; v = v->sig) if (v->sdl && SDL_GetWindowID(v->sdl) == id) return v;
    if ((p = pantalla_de_sdl(id))) return ventana_en(p, p->s.MouseX, p->s.MouseY, 0);
    return NULL;
}

static void activar(struct Ventana *v)
{
    if (activa == v) return;
    if (activa) {
        activa->w.Flags &= ~WFLG_WINDOWACTIVE;
        mensaje(activa, IDCMP_INACTIVEWINDOW, 0, NULL);
    }
    activa = v;
    ibase.ActiveWindow = v ? &v->w : NULL;
    if (v) {
        v->w.Flags |= WFLG_WINDOWACTIVE;
        mensaje(v, IDCMP_ACTIVEWINDOW, 0, NULL);
    }
}

/* teclas: los códigos del Amiga de los de SDL (los del PC, en su sitio del teclado del Amiga) */
static const struct { SDL_Scancode sc; UBYTE raw; } teclas[] = {
    { SDL_SCANCODE_GRAVE, 0x00 }, { SDL_SCANCODE_1, 0x01 }, { SDL_SCANCODE_2, 0x02 }, { SDL_SCANCODE_3, 0x03 },
    { SDL_SCANCODE_4, 0x04 }, { SDL_SCANCODE_5, 0x05 }, { SDL_SCANCODE_6, 0x06 }, { SDL_SCANCODE_7, 0x07 },
    { SDL_SCANCODE_8, 0x08 }, { SDL_SCANCODE_9, 0x09 }, { SDL_SCANCODE_0, 0x0A }, { SDL_SCANCODE_MINUS, 0x0B },
    { SDL_SCANCODE_EQUALS, 0x0C }, { SDL_SCANCODE_BACKSLASH, 0x0D }, { SDL_SCANCODE_KP_0, 0x0F },
    { SDL_SCANCODE_Q, 0x10 }, { SDL_SCANCODE_W, 0x11 }, { SDL_SCANCODE_E, 0x12 }, { SDL_SCANCODE_R, 0x13 },
    { SDL_SCANCODE_T, 0x14 }, { SDL_SCANCODE_Y, 0x15 }, { SDL_SCANCODE_U, 0x16 }, { SDL_SCANCODE_I, 0x17 },
    { SDL_SCANCODE_O, 0x18 }, { SDL_SCANCODE_P, 0x19 }, { SDL_SCANCODE_LEFTBRACKET, 0x1A },
    { SDL_SCANCODE_RIGHTBRACKET, 0x1B }, { SDL_SCANCODE_KP_1, 0x1D }, { SDL_SCANCODE_KP_2, 0x1E },
    { SDL_SCANCODE_KP_3, 0x1F }, { SDL_SCANCODE_A, 0x20 }, { SDL_SCANCODE_S, 0x21 }, { SDL_SCANCODE_D, 0x22 },
    { SDL_SCANCODE_F, 0x23 }, { SDL_SCANCODE_G, 0x24 }, { SDL_SCANCODE_H, 0x25 }, { SDL_SCANCODE_J, 0x26 },
    { SDL_SCANCODE_K, 0x27 }, { SDL_SCANCODE_L, 0x28 }, { SDL_SCANCODE_SEMICOLON, 0x29 },
    { SDL_SCANCODE_APOSTROPHE, 0x2A }, { SDL_SCANCODE_NONUSHASH, 0x2B }, { SDL_SCANCODE_KP_4, 0x2D },
    { SDL_SCANCODE_KP_5, 0x2E }, { SDL_SCANCODE_KP_6, 0x2F }, { SDL_SCANCODE_NONUSBACKSLASH, 0x30 },
    { SDL_SCANCODE_Z, 0x31 }, { SDL_SCANCODE_X, 0x32 }, { SDL_SCANCODE_C, 0x33 }, { SDL_SCANCODE_V, 0x34 },
    { SDL_SCANCODE_B, 0x35 }, { SDL_SCANCODE_N, 0x36 }, { SDL_SCANCODE_M, 0x37 }, { SDL_SCANCODE_COMMA, 0x38 },
    { SDL_SCANCODE_PERIOD, 0x39 }, { SDL_SCANCODE_SLASH, 0x3A }, { SDL_SCANCODE_KP_PERIOD, 0x3C },
    { SDL_SCANCODE_KP_7, 0x3D }, { SDL_SCANCODE_KP_8, 0x3E }, { SDL_SCANCODE_KP_9, 0x3F },
    { SDL_SCANCODE_SPACE, 0x40 }, { SDL_SCANCODE_BACKSPACE, 0x41 }, { SDL_SCANCODE_TAB, 0x42 },
    { SDL_SCANCODE_KP_ENTER, 0x43 }, { SDL_SCANCODE_RETURN, 0x44 }, { SDL_SCANCODE_ESCAPE, 0x45 },
    { SDL_SCANCODE_DELETE, 0x46 }, { SDL_SCANCODE_INSERT, 0x47 }, { SDL_SCANCODE_PAGEUP, 0x48 },
    { SDL_SCANCODE_PAGEDOWN, 0x49 }, { SDL_SCANCODE_KP_MINUS, 0x4A }, { SDL_SCANCODE_F11, 0x4B },
    { SDL_SCANCODE_UP, 0x4C }, { SDL_SCANCODE_DOWN, 0x4D }, { SDL_SCANCODE_RIGHT, 0x4E }, { SDL_SCANCODE_LEFT, 0x4F },
    { SDL_SCANCODE_F1, 0x50 }, { SDL_SCANCODE_F2, 0x51 }, { SDL_SCANCODE_F3, 0x52 }, { SDL_SCANCODE_F4, 0x53 },
    { SDL_SCANCODE_F5, 0x54 }, { SDL_SCANCODE_F6, 0x55 }, { SDL_SCANCODE_F7, 0x56 }, { SDL_SCANCODE_F8, 0x57 },
    { SDL_SCANCODE_F9, 0x58 }, { SDL_SCANCODE_F10, 0x59 }, { SDL_SCANCODE_NUMLOCKCLEAR, 0x5A },
    { SDL_SCANCODE_SCROLLLOCK, 0x5B }, { SDL_SCANCODE_KP_DIVIDE, 0x5C }, { SDL_SCANCODE_KP_MULTIPLY, 0x5D },
    { SDL_SCANCODE_KP_PLUS, 0x5E }, { SDL_SCANCODE_F12, 0x5F }, { SDL_SCANCODE_LSHIFT, 0x60 },
    { SDL_SCANCODE_RSHIFT, 0x61 }, { SDL_SCANCODE_CAPSLOCK, 0x62 }, { SDL_SCANCODE_LCTRL, 0x63 },
    { SDL_SCANCODE_RCTRL, 0x63 }, { SDL_SCANCODE_LALT, 0x64 }, { SDL_SCANCODE_RALT, 0x65 },
    { SDL_SCANCODE_LGUI, 0x66 }, { SDL_SCANCODE_RGUI, 0x67 }, { SDL_SCANCODE_HOME, 0x70 }, { SDL_SCANCODE_END, 0x71 },
};

/* la matriz de keyboard.device: las teclas que SDL ve pulsadas, y la del guion (DASH_EVENTS) */
static void matriz_teclas(UBYTE *m, ULONG n)
{
    UBYTE t[16];
    unsigned i;
    memset(t, 0, sizeof t);
    bombear(0);
    if (con_sdl) {
        const bool *k = SDL_GetKeyboardState(NULL);
        for (i = 0; i < sizeof teclas / sizeof teclas[0]; i++)
            if (k[teclas[i].sc]) t[teclas[i].raw >> 3] |= (UBYTE)(1 << (teclas[i].raw & 7));
    }
    if (tecla_abajo >= 0) t[tecla_abajo >> 3] |= (UBYTE)(1 << (tecla_abajo & 7));
    if (m) memcpy(m, t, n < 16 ? n : 16);
}

static int raw_de_sdl(SDL_Scancode sc)
{
    unsigned i;
    for (i = 0; i < sizeof teclas / sizeof teclas[0]; i++) if (teclas[i].sc == sc) return teclas[i].raw;
    return -1;
}

static SDL_Scancode sdl_de_raw(int raw)
{
    unsigned i;
    for (i = 0; i < sizeof teclas / sizeof teclas[0]; i++) if (teclas[i].raw == raw) return teclas[i].sc;
    return SDL_SCANCODE_UNKNOWN;
}

/* el teclado de EE. UU. del Amiga (usa0), sin SDL: el carácter de cada tecla de 0x00 a 0x40, sin y con mayúsculas */
static const char us_normal[] = "`1234567890-=\\\0" "0qwertyuiop[]\0" "123asdfghjkl;'\0\0" "456\0zxcvbnm,./\0" ".789 ";
static const char us_mayus[] = "~!@#$%^&*()_+|\0" "0QWERTYUIOP{}\0" "123ASDFGHJKL:\"\0\0" "456\0ZXCVBNM<>?\0" ".789 ";

/* el texto de una tecla (UTF-8) con unos calificadores; 0 si no da texto */
static LONG tecla_texto(UWORD raw, UWORD qual, UBYTE *buf, LONG len)
{
    ULONG c = 0;
    if (raw & IECODE_UP_PREFIX) return 0;
    switch (raw) {
    case 0x41: c = 8; break;
    case 0x42: c = 9; break;
    case 0x43: case 0x44: c = 13; break;
    case 0x45: c = 27; break;
    case 0x46: c = 127; break;
    case 0x40: c = ' '; break;
    }
    if (!c && raw < 0x40) {
        if (con_sdl) {
            SDL_Keymod m = 0;
            SDL_Keycode k;
            if (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) m |= SDL_KMOD_SHIFT;
            if (qual & IEQUALIFIER_CAPSLOCK) m |= SDL_KMOD_CAPS;
            if (qual & IEQUALIFIER_RALT) m |= SDL_KMOD_MODE;
            k = SDL_GetKeyFromScancode(sdl_de_raw(raw), m, false);
            if (k && k < 0x40000000 && !(k & SDLK_EXTENDED_MASK)) c = k;
        }
        if (!c) {
            int may = (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0;
            c = (UBYTE)(may ? us_mayus : us_normal)[raw];
            if ((qual & IEQUALIFIER_CAPSLOCK) && c >= 'a' && c <= 'z') c -= 32;
        }
        if (c && (qual & IEQUALIFIER_CONTROL) && ((c | 0x20) >= 'a' && (c | 0x20) <= 'z')) c &= 0x1F;
    }
    if (!c || len < 1) return 0;
    if (c < 0x80) { buf[0] = (UBYTE)c; return 1; }
    if (c < 0x800 && len >= 2) { buf[0] = (UBYTE)(0xC0 | (c >> 6)); buf[1] = (UBYTE)(0x80 | (c & 0x3F)); return 2; }
    if (c < 0x10000 && len >= 3) {
        buf[0] = (UBYTE)(0xE0 | (c >> 12)); buf[1] = (UBYTE)(0x80 | ((c >> 6) & 0x3F)); buf[2] = (UBYTE)(0x80 | (c & 0x3F));
        return 3;
    }
    return 0;
}

WORD MapRawKey(const struct InputEvent *ie, STRPTR buf, LONG len, const void *km)
{
    (void)km;
    if (!ie || ie->ie_Class != IECLASS_RAWKEY) return 0;
    return (WORD)tecla_texto(ie->ie_Code, ie->ie_Qualifier, buf, len);
}

/* de un texto, las teclas (código y calificador) que lo escriben con el teclado de EE. UU. */
LONG MapANSI(CONST_STRPTR s, LONG n, STRPTR buf, LONG len, const void *km)
{
    LONG i, k = 0;
    (void)km;
    for (i = 0; i < n; i++) {
        int raw, may = 0;
        UBYTE c = s[i];
        for (raw = 0; raw <= 0x40; raw++) {
            if ((UBYTE)us_normal[raw] == c && c) break;
            if ((UBYTE)us_mayus[raw] == c && c) { may = 1; break; }
        }
        if (c == '\n' || c == '\r') raw = 0x44;
        else if (c == '\t') raw = 0x42;
        else if (c == 8) raw = 0x41;
        else if (raw > 0x40) return -1;
        if (k + 2 > len) return -2;
        buf[k++] = (UBYTE)raw;
        buf[k++] = may ? IEQUALIFIER_LSHIFT : 0;
    }
    return k / 2;
}

UWORD PeekQualifier(void) { return qual_teclas | qual_raton; }

static void tecla(struct Ventana *v, int raw, int abajo, int repite)
{
    UBYTE t[4];
    LONG n;
    if (!v || raw < 0) return;
    tecla_abajo = abajo ? raw : tecla_abajo == raw ? -1 : tecla_abajo;
    if (dash_gt_motor && dash_gt_motor->tecla && dash_gt_motor->tecla(&v->w, raw, abajo, qual_teclas)) return;
    if (repite) qual_teclas |= IEQUALIFIER_REPEAT;
    if (abajo && (v->w.IDCMPFlags & IDCMP_VANILLAKEY) && (n = tecla_texto((UWORD)raw, qual_teclas, t, 4)) > 0) {
        const UBYTE *p = t;
        mensaje(v, IDCMP_VANILLAKEY, (UWORD)utf8_sig(&p, t + n), NULL);
    } else
        mensaje(v, IDCMP_RAWKEY, (UWORD)(raw | (abajo ? 0 : IECODE_UP_PREFIX)), NULL);
    qual_teclas &= ~IEQUALIFIER_REPEAT;
}

static void raton_en(struct Ventana *v, LONG x, LONG y)
{
    v->w.GZZMouseX = (WORD)x;
    v->w.GZZMouseY = (WORD)y;
    v->w.MouseX = (WORD)(x + v->w.BorderLeft);
    v->w.MouseY = (WORD)(y + v->w.BorderTop);
    v->w.WScreen->MouseX = (WORD)(v->w.LeftEdge + v->w.MouseX);
    v->w.WScreen->MouseY = (WORD)(v->w.TopEdge + v->w.MouseY);
}

static void raton_mueve(struct Ventana *v, LONG x, LONG y)
{
    raton_en(v, x, y);
    if (dash_gt_motor && dash_gt_motor->mueve && dash_gt_motor->mueve(&v->w)) return;
    if ((v->w.Flags & WFLG_REPORTMOUSE) || qual_raton) mensaje(v, IDCMP_MOUSEMOVE, IECODE_NOBUTTON, NULL);
}

/* apunta que un botón (1 izquierdo, 2 medio, 3 derecho) está pulsado o no */
static void boton_pulsado(int boton, int abajo)
{
    UWORD q = boton == 1 ? IEQUALIFIER_LEFTBUTTON : boton == 3 ? IEQUALIFIER_RBUTTON : IEQUALIFIER_MIDBUTTON;
    if (abajo) qual_raton |= q; else qual_raton &= (UWORD)~q;
}

static void raton_boton(struct Ventana *v, int boton, int abajo, LONG x, LONG y)
{
    UWORD code = boton == 1 ? IECODE_LBUTTON : boton == 3 ? IECODE_RBUTTON : IECODE_MBUTTON;
    raton_en(v, x, y);
    boton_pulsado(boton, abajo);
    if (abajo) activar(v);
    if (dash_gt_motor && dash_gt_motor->boton && dash_gt_motor->boton(&v->w, boton, abajo)) return;
    if (boton == 3 && !(v->w.Flags & WFLG_RMBTRAP)) {
        if (!abajo) mensaje(v, IDCMP_MENUPICK, 0xFFFF, NULL);   /* (MENUNULL: el botón de los menús, sin menú) */
        return;
    }
    mensaje(v, IDCMP_MOUSEBUTTONS, (UWORD)(code | (abajo ? 0 : IECODE_UP_PREFIX)), NULL);
}

/* input.device (IND_WRITEEVENT): los eventos de una cadena, en la ventana activa (las coordenadas de la pantalla
   pasan a las del interior) */
static void entrada_escribe(struct InputEvent *ie)
{
    for (; ie; ie = ie->ie_NextEvent) {
        struct Ventana *v = activa ? activa : ventanas;
        LONG x, y;
        if (!v) return;
        x = v->w.GZZMouseX;
        y = v->w.GZZMouseY;
        if (ie->ie_Class == IECLASS_RAWKEY) {
            UWORD q = qual_teclas;
            qual_teclas = ie->ie_Qualifier & 0x1FF;
            tecla(v, ie->ie_Code & 0x7F, !(ie->ie_Code & IECODE_UP_PREFIX), 0);
            qual_teclas = q;
            continue;
        }
        if (ie->ie_Class == IECLASS_NEWPOINTERPOS && ie->ie_SubClass == IESUBCLASS_PIXEL && ie->ie_EventAddress) {
            struct IEPointerPixel *pp = (struct IEPointerPixel *)ie->ie_EventAddress;
            x = pp->iepp_Position.X - v->w.LeftEdge - v->w.BorderLeft;
            y = pp->iepp_Position.Y - v->w.TopEdge - v->w.BorderTop;
            raton_mueve(v, x, y);
        } else if (ie->ie_Class == IECLASS_POINTERPOS) {
            x = ie->ie_X - v->w.LeftEdge - v->w.BorderLeft;
            y = ie->ie_Y - v->w.TopEdge - v->w.BorderTop;
            raton_mueve(v, x, y);
        } else if (ie->ie_Class == IECLASS_RAWMOUSE) {
            UWORD c = ie->ie_Code & ~IECODE_UP_PREFIX;
            if (ie->ie_X || ie->ie_Y) {                    /* (0, 0: el botón donde está el puntero) */
                if (ie->ie_Qualifier & IEQUALIFIER_RELATIVEMOUSE) { x += ie->ie_X; y += ie->ie_Y; }
                else { x = ie->ie_X - v->w.LeftEdge - v->w.BorderLeft; y = ie->ie_Y - v->w.TopEdge - v->w.BorderTop; }
                if (c == IECODE_NOBUTTON) raton_mueve(v, x, y);
            }
            if (c == IECODE_LBUTTON || c == IECODE_RBUTTON || c == IECODE_MBUTTON)
                raton_boton(v, c == IECODE_LBUTTON ? 1 : c == IECODE_RBUTTON ? 3 : 2, !(ie->ie_Code & IECODE_UP_PREFIX), x, y);
        }
    }
}

static void redimensionar(struct Ventana *v, LONG w, LONG h);

/* lo que pasa en la ventana del sistema de una pantalla propia: el ratón, en coordenadas de la pantalla, a la ventana
   de la pantalla que lo tiene; cerrarla es Ctrl-C (la segunda vez, el programa acaba); Alt+Intro, pantalla completa
   o ventana. 1 si era de una pantalla y ya está */
static int evento_pantalla(SDL_Event *e)
{
    struct Pantalla *p;
    struct Ventana *v;
    SDL_WindowID id = e->window.windowID;
    LONG x, y;
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) id = e->key.windowID;
    else if (e->type == SDL_EVENT_MOUSE_MOTION) id = e->motion.windowID;
    else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP) id = e->button.windowID;
    else if (e->type == SDL_EVENT_MOUSE_WHEEL) id = e->wheel.windowID;
    if (!(p = pantalla_de_sdl(id))) return 0;
    switch (e->type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (++p->cerrar > 1) exit(0);
        Signal(&tarea, SIGBREAKF_CTRL_C);
        for (v = ventanas; v; v = v->sig)
            if (v->w.WScreen == &p->s && (v->w.IDCMPFlags & IDCMP_CLOSEWINDOW)) mensaje(v, IDCMP_CLOSEWINDOW, 0, NULL);
        return 1;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        ibase.ActiveScreen = &p->s;
        if ((v = ventana_en(p, p->s.MouseX, p->s.MouseY, 0))) activar(v);
        return 1;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        pantalla_escala(p);
        p->bm_vista = NULL;
        return 1;
    case SDL_EVENT_KEY_DOWN:
        if (e->key.scancode == SDL_SCANCODE_RETURN && (e->key.mod & SDL_KMOD_ALT)) {
            if (!e->key.repeat) SDL_SetWindowFullscreen(p->sdl, !(SDL_GetWindowFlags(p->sdl) & SDL_WINDOW_FULLSCREEN));
            return 1;
        }
        return 0;                                   /* (las teclas, como en cualquier ventana: a la activa) */
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (p->ren) SDL_ConvertEventToRenderCoordinates(p->ren, e);
        if (e->type == SDL_EVENT_MOUSE_MOTION) {
            raton_cx += e->motion.xrel;
            raton_cy += e->motion.yrel;
            if (raton_cx > 1e9 || raton_cx < -1e9) raton_cx = 0.0;
            if (raton_cy > 1e9 || raton_cy < -1e9) raton_cy = 0.0;
        }
        x = (LONG)(e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.x : e->button.x);
        y = (LONG)(e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.y : e->button.y);
        if (x < 0) x = 0; else if (x >= p->s.Width) x = p->s.Width - 1;
        if (y < 0) y = 0; else if (y >= p->s.Height) y = p->s.Height - 1;
        p->s.MouseX = (WORD)x;
        p->s.MouseY = (WORD)y;
        if (!(v = ventana_en(p, x, y, 1))) {        /* (una pantalla sin ventanas: los botones, para mouse_button, que
                                                        en el Amiga los lee de sus registros) */
            if (e->type != SDL_EVENT_MOUSE_MOTION) boton_pulsado(e->button.button, e->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            return 1;
        }
        x -= v->w.LeftEdge + v->w.BorderLeft;
        y -= v->w.TopEdge + v->w.BorderTop;
        if (e->type == SDL_EVENT_MOUSE_MOTION) raton_mueve(v, x, y);
        else raton_boton(v, e->button.button, e->type == SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
        return 1;
    case SDL_EVENT_MOUSE_WHEEL:
        rueda(ventana_en(p, p->s.MouseX, p->s.MouseY, 1), e->wheel.y);
        return 1;
    }
    return 0;
}

/* La ventana de 3D (amiga_gl.c, gl_open) se queda sus eventos: lo que leen los programas en los registros del
   chipset (key_down en la CIA, los botones, los contadores del ratón de mouse_dx) se pone al día aquí con ellos. esc:
   de lo que se mueve en la ventana a lo que se mueve en la imagen */
void dash_gui_entrada_gl(const SDL_Event *e, float esc)
{
    UWORD q;
    int raw;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if ((raw = raw_de_sdl(e->key.scancode)) < 0) break;
        if (e->type == SDL_EVENT_KEY_DOWN) tecla_abajo = raw;
        else if (tecla_abajo == raw) tecla_abajo = -1;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        raton_cx += e->motion.xrel * esc;
        raton_cy += e->motion.yrel * esc;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        q = e->button.button == 1 ? IEQUALIFIER_LEFTBUTTON : e->button.button == 3 ? IEQUALIFIER_RBUTTON :
            e->button.button == 2 ? IEQUALIFIER_MIDBUTTON : 0;
        if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) qual_raton |= q;
        else qual_raton &= (UWORD)~q;
        break;
    }
    hw_al_dia();
}

/* (amiga_gl.c: la escala de la ventana de 3D si es esa, 0 si no; sin ella, 0) */
__attribute__((weak)) float dash_gl_de(SDL_WindowID id) { (void)id; return 0.0f; }

static void evento(SDL_Event *e)
{
    /* lo que llega de la ventana de 3D cuando bombea esta cola y no gl_swap: a los registros, como allí */
    if ((e->type >= SDL_EVENT_MOUSE_MOTION && e->type <= SDL_EVENT_MOUSE_BUTTON_UP) ||
        e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) {
        SDL_WindowID id = e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.windowID :
                          (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) ? e->key.windowID : e->button.windowID;
        float k = dash_gl_de(id);
        if (k > 0.0f) {
            dash_gui_entrada_gl(e, k);
            return;
        }
    }
    struct Ventana *v;
    if (pantallas && evento_pantalla(e)) return;
    switch (e->type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if ((v = de_sdl(e->window.windowID)) && (v->w.Flags & WFLG_CLOSEGADGET)) mensaje(v, IDCMP_CLOSEWINDOW, 0, NULL);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        if ((v = de_sdl(e->window.windowID))) activar(v);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        if ((v = de_sdl(e->window.windowID)) && activa == v) activar(NULL);
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
        if ((v = de_sdl(e->window.windowID))) v->gen_vista = v->bm.gen - 1;
        break;
    case SDL_EVENT_WINDOW_RESIZED:
        if ((v = de_sdl(e->window.windowID)) && !(v->w.Flags & WFLG_SIZEGADGET) &&
            (e->window.data1 != A_SIS(v, v->w.GZZWidth) || e->window.data2 != A_SIS(v, v->w.GZZHeight))) {
            /* una ventana sin gadget de tamaño no la cambia el usuario: fue el sistema (en Windows, la barra de
               menús nativa le quita su alto); vuelve a su tamaño */
            SDL_SetWindowSize(v->sdl, A_SIS(v, v->w.GZZWidth), A_SIS(v, v->w.GZZHeight));
            v->gen_vista = v->bm.gen - 1;
            break;
        }
        if ((v = de_sdl(e->window.windowID)) &&
            (A_AMIGA(v, e->window.data1) != v->w.GZZWidth || A_AMIGA(v, e->window.data2) != v->w.GZZHeight)) {
            redimensionar(v, A_AMIGA(v, e->window.data1) + v->w.BorderLeft + v->w.BorderRight,
                          A_AMIGA(v, e->window.data2) + v->w.BorderTop + v->w.BorderBottom);
            mensaje(v, IDCMP_NEWSIZE, 0, NULL);
            mensaje(v, IDCMP_CHANGEWINDOW, 0, NULL);
        }
        break;
    case SDL_EVENT_WINDOW_MOVED:
        if ((v = de_sdl(e->window.windowID))) {
            v->w.LeftEdge = (WORD)(e->window.data1 - v->w.BorderLeft);
            v->w.TopEdge = (WORD)(e->window.data2 - v->w.BorderTop);
            mensaje(v, IDCMP_CHANGEWINDOW, 0, NULL);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        SDL_Keymod m = e->key.mod;
        qual_teclas = (UWORD)(((m & SDL_KMOD_LSHIFT) ? IEQUALIFIER_LSHIFT : 0) |
                              ((m & SDL_KMOD_RSHIFT) ? IEQUALIFIER_RSHIFT : 0) |
                              ((m & SDL_KMOD_CAPS) ? IEQUALIFIER_CAPSLOCK : 0) |
                              ((m & SDL_KMOD_CTRL) ? IEQUALIFIER_CONTROL : 0) |
                              ((m & SDL_KMOD_LALT) ? IEQUALIFIER_LALT : 0) |
                              ((m & (SDL_KMOD_RALT | SDL_KMOD_MODE)) ? IEQUALIFIER_RALT : 0) |
                              ((m & SDL_KMOD_LGUI) ? IEQUALIFIER_LCOMMAND : 0) |
                              ((m & SDL_KMOD_RGUI) ? IEQUALIFIER_RCOMMAND : 0));
        if (e->key.scancode >= SDL_SCANCODE_KP_DIVIDE && e->key.scancode <= SDL_SCANCODE_KP_PERIOD)
            qual_teclas |= IEQUALIFIER_NUMERICPAD;
        if ((v = de_sdl(e->key.windowID)) || (v = activa))
            tecla(v, raw_de_sdl(e->key.scancode), e->type == SDL_EVENT_KEY_DOWN, e->key.repeat);
        qual_teclas &= ~IEQUALIFIER_NUMERICPAD;
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        if ((v = de_sdl(e->motion.windowID))) raton_mueve(v, A_AMIGA(v, e->motion.x), A_AMIGA(v, e->motion.y));
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if ((v = de_sdl(e->button.windowID)))
            raton_boton(v, e->button.button, e->type == SDL_EVENT_MOUSE_BUTTON_DOWN, A_AMIGA(v, e->button.x),
                        A_AMIGA(v, e->button.y));
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        rueda(de_sdl(e->wheel.windowID), e->wheel.y);
        break;
    }
}

static int soltar_boton = 0;
static LONG soltar_x, soltar_y;
static unsigned long soltar_ms;

/* los eventos de DASH_EVENTS que ya tocan */
static void guion_mirar(void)
{
    unsigned long t;
    struct Ventana *v = activa ? activa : ventanas;
    if (!t_primera) return;
    t = ahora_ms() - t_primera;
    if (soltar_boton && t >= soltar_ms && v) {
        raton_boton(v, soltar_boton, 0, soltar_x, soltar_y);
        soltar_boton = 0;
    }
    while (i_guion < n_guion && t >= guion[i_guion].ms &&
           (v || guion[i_guion].tipo == 'K' || guion[i_guion].tipo == 'U')) {
        LONG a = guion[i_guion].a, b = guion[i_guion].b;
        switch (guion[i_guion].tipo) {
        case 'c': mensaje(v, IDCMP_CLOSEWINDOW, 0, NULL); break;
        case 'k': {
            int raw;
            UWORD q = 0;
            for (raw = 0; raw <= 0x40; raw++) {
                if ((UBYTE)us_normal[raw] == (UBYTE)a && a) break;
                if ((UBYTE)us_mayus[raw] == (UBYTE)a && a) { q = IEQUALIFIER_LSHIFT; break; }
            }
            if (raw > 0x40) break;
            qual_teclas = q;
            tecla(v, raw, 1, 0);
            tecla(v, raw, 0, 0);
            qual_teclas = 0;
            break;
        }
        case 'r': tecla(v, (int)(a & 0x7F), 1, 0); tecla(v, (int)(a & 0x7F), 0, 0); break;
        case 'p': case 'd':                       /* (se suelta a los 60 ms: lo ve también quien mira la CIA) */
            if (soltar_boton) raton_boton(v, soltar_boton, 0, soltar_x, soltar_y);
            soltar_boton = guion[i_guion].tipo == 'p' ? 1 : 3;
            soltar_x = a;
            soltar_y = b;
            soltar_ms = t + 60;
            raton_boton(v, soltar_boton, 1, a, b);
            break;
        case 'm':                                 /* (y los contadores del puerto, lo que se ha movido) */
            raton_cx += a - v->w.GZZMouseX;
            raton_cy += b - v->w.GZZMouseY;
            raton_mueve(v, a, b);
            break;
        case 'w': rueda(v, (float)a); break;
        case 'W': rueda(v, (float)a / 100.0f); break;
        case '5': case '6': raton_boton(v, 2, guion[i_guion].tipo == '5', a, b); break;
        case 'K': case 'U':                       /* (mantenida: key_down la ve, también sin ventanas) */
            if (v) tecla(v, (int)(a & 0x7F), guion[i_guion].tipo == 'K', 0);
            else tecla_abajo = guion[i_guion].tipo == 'K' ? (int)(a & 0x7F) : -1;
            break;
        case '1': case '3': raton_boton(v, guion[i_guion].tipo == '1' ? 1 : 3, 1, a, b); break;
        case '2': case '4': raton_boton(v, guion[i_guion].tipo == '2' ? 1 : 3, 0, a, b); break;
        }
        i_guion++;
    }
}

/* los eventos de SDL (esperando como mucho espera_ms al primero), los relojes, los INTUITICKS y el guion */
static void bombear(int espera_ms)
{
    SDL_Event e;
    struct Ventana *v;
    unsigned long t;
    if (!iniciado) return;
    if (con_sdl) {
        if (espera_ms > 0 && SDL_WaitEventTimeout(&e, espera_ms)) evento(&e);
        while (SDL_PollEvent(&e)) evento(&e);
    } else if (espera_ms > 0)
        dash_plat_sleep((unsigned long)espera_ms * 1000UL);
    if (fin_pedido()) {
        /* SIGTERM o SIGINT (senal_fin.h): como cerrar cada ventana, y Ctrl-C, como cerrar la de una pantalla */
        Signal(&tarea, SIGBREAKF_CTRL_C);
        for (v = ventanas; v; v = v->sig)
            if (v->w.IDCMPFlags & IDCMP_CLOSEWINDOW) mensaje(v, IDCMP_CLOSEWINDOW, 0, NULL);
    }
    relojes_mirar();
    guion_mirar();
    puntero_mirar();
    hw_al_dia();
    t = ahora_ms();
    for (v = ventanas; v; v = v->sig)
        if ((v->w.IDCMPFlags & IDCMP_INTUITICKS) && v == activa && !v->tick_pendiente && t >= v->prox_tick) {
            v->prox_tick = t + 100;
            mensaje(v, IDCMP_INTUITICKS, 0, NULL);
        }
}

/* los ms que se puede esperar sin dejar atrás un reloj, un INTUITICKS o un evento del guion */
static int espera_max(void)
{
    long tope = 100;
    unsigned long t = ahora_ms();
    struct Ventana *v;
    for (v = ventanas; v; v = v->sig)
        if ((v->w.IDCMPFlags & IDCMP_INTUITICKS) && v == activa && !v->tick_pendiente)
            tope = v->prox_tick > t ? (long)(v->prox_tick - t) < tope ? (long)(v->prox_tick - t) : tope : 0;
    if (soltar_boton && t_primera) {
        unsigned long cuando = t_primera + soltar_ms;
        long ms = cuando > t ? (long)(cuando - t) : 0;
        if (ms < tope) tope = ms;
    }
    if (t_primera && i_guion < n_guion) {
        unsigned long cuando = t_primera + guion[i_guion].ms;
        long ms = cuando > t ? (long)(cuando - t) : 0;
        if (ms < tope) tope = ms;
    }
    if (foto && !foto_hecha && foto_ms >= 0 && t_primera) {
        unsigned long cuando = t_primera + (unsigned long)foto_ms;
        long ms = cuando > t ? (long)(cuando - t) : 0;
        if (ms < tope) tope = ms;
    }
    tope = relojes_espera(tope);
    return tope < 1 ? 1 : (int)tope;
}

ULONG Wait(ULONG mascara)
{
    if (!iniciado) iniciar();
    for (;;) {
        ULONG r;
        presentar_todo();
        bombear(0);
        if ((r = __atomic_fetch_and(&senales, ~mascara, __ATOMIC_SEQ_CST) & mascara))
            return r;
        if (!mascara) return 0;
        bombear(espera_max());
        if ((r = __atomic_fetch_and(&senales, ~mascara, __ATOMIC_SEQ_CST) & mascara))
            return r;
    }
}

struct Message *WaitPort(struct MsgPort *p)
{
    while (p->mp_MsgList.lh_Head->ln_Succ == NULL) Wait(1UL << p->mp_SigBit);
    return (struct Message *)p->mp_MsgList.lh_Head;
}

void WaitTOF(void)
{
    unsigned long t;
    presentar_todo();
    bombear(0);
    t = ahora_ms();
    if (t - t_tof < 20) dash_plat_sleep((20 - (t - t_tof)) * 1000UL);
    t_tof = ahora_ms();
}

void dash_gui_delay(LONG ticks)
{
    presentar_todo();
    bombear(0);
    if (ticks > 0) dash_plat_sleep((unsigned long)ticks * 20000UL);
    bombear(0);
}

/* ---------------------------------------------------------------------------------------------------------------
   la foto (DASH_SHOT): un PNG de 24 bits sin comprimir (bloques "stored" de deflate) */
static ULONG crc_tabla[256];

static ULONG crc32_de(ULONG crc, const UBYTE *p, size_t n)
{
    size_t i;
    if (!crc_tabla[1]) {
        ULONG c, k, j;
        for (k = 0; k < 256; k++) {
            for (c = k, j = 0; j < 8; j++) c = c & 1 ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
            crc_tabla[k] = c;
        }
    }
    crc = ~crc;
    for (i = 0; i < n; i++) crc = crc_tabla[(crc ^ p[i]) & 255] ^ (crc >> 8);
    return ~crc;
}

static void be32(UBYTE *p, ULONG v) { p[0] = (UBYTE)(v >> 24); p[1] = (UBYTE)(v >> 16); p[2] = (UBYTE)(v >> 8); p[3] = (UBYTE)v; }

static void png_trozo(FILE *f, const char *tipo, const UBYTE *datos, size_t n)
{
    UBYTE c[8];
    ULONG crc;
    be32(c, (ULONG)n);
    memcpy(c + 4, tipo, 4);
    fwrite(c, 1, 8, f);
    if (n) fwrite(datos, 1, n, f);
    crc = crc32_de(crc32_de(0, (const UBYTE *)tipo, 4), datos, n);
    be32(c, crc);
    fwrite(c, 1, 4, f);
}

static int png_escribir(const char *nombre, const ULONG *rgb, LONG w, LONG h)
{
    size_t crudo = (size_t)h * (size_t)(1 + 3 * w), bloques = crudo / 65535 + 1, n = 2 + crudo + 5 * bloques + 4, i, k;
    UBYTE *raw = malloc(crudo), *z = malloc(n), ihdr[13];
    ULONG a = 1, b = 0;
    FILE *f;
    LONG x, y;
    if (!raw || !z || !(f = fopen(nombre, "wb"))) { free(raw); free(z); return 0; }
    for (y = 0, k = 0; y < h; y++) {
        raw[k++] = 0;
        for (x = 0; x < w; x++) {
            ULONG c = rgb[y * w + x];
            raw[k++] = (UBYTE)(c >> 16);
            raw[k++] = (UBYTE)(c >> 8);
            raw[k++] = (UBYTE)c;
        }
    }
    k = 0;
    z[k++] = 0x78;
    z[k++] = 0x01;
    for (i = 0; i < crudo || i == 0; ) {
        size_t m = crudo - i > 65535 ? 65535 : crudo - i;
        z[k++] = i + m >= crudo ? 1 : 0;
        z[k++] = (UBYTE)m; z[k++] = (UBYTE)(m >> 8);
        z[k++] = (UBYTE)~m; z[k++] = (UBYTE)(~m >> 8);
        memcpy(z + k, raw + i, m);
        k += m;
        i += m;
        if (!m) break;
    }
    for (i = 0; i < crudo; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    be32(z + k, b << 16 | a);
    k += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be32(ihdr, (ULONG)w);
    be32(ihdr + 4, (ULONG)h);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    png_trozo(f, "IHDR", ihdr, 13);
    png_trozo(f, "IDAT", z, k);
    png_trozo(f, "IEND", NULL, 0);
    fclose(f);
    free(raw);
    free(z);
    return 1;
}

/* screen_save_png en el escritorio (SHOT_RUNTIME, E12e): la "pantalla de delante" es la ventana de 3D si hay
   (amiga_gl.c, débil: sin gl_* no está) o, si no, el interior de la última ventana abierta, con sus capas; en
   0xRRGGBB, de arriba abajo (malloc: lo libera quien llama). NULL sin ventanas */
extern ULONG *dash_gl_frente_rgb(LONG *w, LONG *h) __attribute__((weak));

ULONG *dash_gui_frente_rgb(LONG *w, LONG *h)
{
    struct Ventana *v = ventanas;
    LONG iw, ih, x, y;
    ULONG *rgb;
    if (dash_gl_frente_rgb && (rgb = dash_gl_frente_rgb(w, h))) return rgb;
    if (pantallas) {
        struct Pantalla *p = pantallas;
        if (!(rgb = malloc(sizeof(ULONG) * (size_t)p->s.Width * (size_t)p->s.Height))) return NULL;
        pantalla_pixeles(p, rgb, p->s.Width);
        *w = p->s.Width;
        *h = p->s.Height;
        return rgb;
    }
    if (!v) return NULL;
    presentar_todo();
    iw = v->w.GZZWidth;
    ih = v->w.GZZHeight;
    if (iw <= 0 || ih <= 0 || !(rgb = malloc(sizeof(ULONG) * (size_t)iw * (size_t)ih))) return NULL;
    for (y = 0; y < ih; y++)
        for (x = 0; x < iw; x++)
            rgb[y * iw + x] = wb_pal.rgb[v->bm.Planes[0][(y + v->w.BorderTop) * v->bm.BytesPerRow + x + v->w.BorderLeft]];
    capa_componer(v, rgb, iw, ih);
    *w = iw;
    *h = ih;
    return rgb;
}

static void foto_guardar(struct Ventana *v)
{
    LONG iw = v->w.GZZWidth, ih = v->w.GZZHeight, x, y;
    ULONG *rgb;
    if (!foto || foto_hecha || iw <= 0 || ih <= 0) return;
    foto_hecha = 1;
    if (!(rgb = malloc(sizeof(ULONG) * (size_t)iw * (size_t)ih))) return;
    for (y = 0; y < ih; y++)
        for (x = 0; x < iw; x++)
            rgb[y * iw + x] = wb_pal.rgb[v->bm.Planes[0][(y + v->w.BorderTop) * v->bm.BytesPerRow + x + v->w.BorderLeft]];
    capa_componer(v, rgb, iw, ih);
    png_escribir(foto, rgb, iw, ih);
    free(rgb);
}

/* ---------------------------------------------------------------------------------------------------------------
   ventanas */
static void bordes(struct Ventana *v, ULONG flags, int con_titulo)
{
    struct Window *w = &v->w;
    if (flags & WFLG_BORDERLESS) {
        w->BorderLeft = w->BorderTop = w->BorderRight = w->BorderBottom = 0;
        return;
    }
    w->BorderLeft = wb.WBorLeft;
    w->BorderRight = wb.WBorRight;
    w->BorderBottom = wb.WBorBottom;
    w->BorderTop = wb.WBorTop;
    if (con_titulo || (flags & (WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET | WFLG_HASZOOM)))
        w->BorderTop = (BYTE)(wb.WBorTop + topaz.tf_YSize + 1);
    if (flags & WFLG_SIZEGADGET) {
        if (flags & WFLG_SIZEBRIGHT) w->BorderRight = 18;
        if (flags & WFLG_SIZEBBOTTOM) w->BorderBottom = 10;
    }
}

/* el búfer, la capa y los tamaños para una ventana de w x h (bordes incluidos); lo dibujado se guarda */
static void medidas(struct Ventana *v, LONG w, LONG h)
{
    struct Window *win = &v->w;
    struct BitMap nuevo;
    LONG y, cw, ch;
    if (w < win->BorderLeft + win->BorderRight + 1) w = win->BorderLeft + win->BorderRight + 1;
    if (h < win->BorderTop + win->BorderBottom + 1) h = win->BorderTop + win->BorderBottom + 1;
    if (v->bm.Planes[0] && w == win->Width && h == win->Height) return;
    if (!bm_chunky_init(&nuevo, w, h, 8)) return;
    if (v->bm.Planes[0]) {
        cw = w < v->bm.width ? w : v->bm.width;
        ch = h < v->bm.Rows ? h : v->bm.Rows;
        for (y = 0; y < ch; y++) memcpy(nuevo.Planes[0] + y * w, v->bm.Planes[0] + y * v->bm.BytesPerRow, (size_t)cw);
        nuevo.gen = v->bm.gen + 1;
        free(v->bm.Planes[0]);
    }
    v->bm = nuevo;
    win->Width = (WORD)w;
    win->Height = (WORD)h;
    win->GZZWidth = (WORD)(w - win->BorderLeft - win->BorderRight);
    win->GZZHeight = (WORD)(h - win->BorderTop - win->BorderBottom);
    if (win->Flags & WFLG_GIMMEZEROZERO) {
        v->capa.bounds.MinX = win->BorderLeft;
        v->capa.bounds.MinY = win->BorderTop;
        v->capa.bounds.MaxX = (WORD)(w - win->BorderRight - 1);
        v->capa.bounds.MaxY = (WORD)(h - win->BorderBottom - 1);
    } else {
        v->capa.bounds.MinX = v->capa.bounds.MinY = 0;
        v->capa.bounds.MaxX = (WORD)(w - 1);
        v->capa.bounds.MaxY = (WORD)(h - 1);
    }
    v->capa.Width = (WORD)(v->capa.bounds.MaxX - v->capa.bounds.MinX + 1);
    v->capa.Height = (WORD)(v->capa.bounds.MaxY - v->capa.bounds.MinY + 1);
}

static void redimensionar(struct Ventana *v, LONG w, LONG h)
{
    if (w < v->w.MinWidth) w = v->w.MinWidth;
    if (h < v->w.MinHeight) h = v->w.MinHeight;
    if (w > v->w.MaxWidth) w = v->w.MaxWidth;
    if (h > v->w.MaxHeight) h = v->w.MaxHeight;
    medidas(v, w, h);
}

struct Window *OpenWindowTagList(const void *nw, const struct TagItem *tags)
{
    struct Ventana *v;
    struct Window *w;
    LONG left = 0, top = 0, ancho = -1, alto = -1, iancho = -1, ialto = -1, minw = 0, minh = 0;
    ULONG maxw = 0xFFFF, maxh = 0xFFFF, flags = 0, idcmp = 0;
    STRPTR titulo = NULL, stitulo = NULL;
    struct Screen *pantalla = NULL;
    int con_titulo = 0;
    (void)nw;
    iniciar();
    flags = WFLG_ACTIVATE;
    for (; tags; tags++) {
        ULONG d = (ULONG)tags->ti_Data;
        switch (tags->ti_Tag) {
        case TAG_DONE: tags = NULL; break;
        case TAG_MORE: tags = (const struct TagItem *)tags->ti_Data; tags--; break;
        case WA_Left: left = (LONG)d; break;
        case WA_Top: top = (LONG)d; break;
        case WA_Width: ancho = (LONG)d; break;
        case WA_Height: alto = (LONG)d; break;
        case WA_InnerWidth: iancho = (LONG)d; break;
        case WA_InnerHeight: ialto = (LONG)d; break;
        case WA_MinWidth: minw = (LONG)d; break;
        case WA_MinHeight: minh = (LONG)d; break;
        case WA_MaxWidth: maxw = d; break;
        case WA_MaxHeight: maxh = d; break;
        case WA_IDCMP: idcmp = d; break;
        case WA_Flags: flags = (flags & ~WFLG_ACTIVATE) | d; break;
        case WA_Title: titulo = (STRPTR)tags->ti_Data; con_titulo = titulo != NULL; break;
        case WA_ScreenTitle: stitulo = (STRPTR)tags->ti_Data; break;
        case WA_CustomScreen: case WA_PubScreen: pantalla = (struct Screen *)tags->ti_Data; break;
#define BANDERA(t, f) case t: flags = d ? flags | (f) : flags & ~(ULONG)(f); break;
        BANDERA(WA_SizeGadget, WFLG_SIZEGADGET)
        BANDERA(WA_DragBar, WFLG_DRAGBAR)
        BANDERA(WA_DepthGadget, WFLG_DEPTHGADGET)
        BANDERA(WA_CloseGadget, WFLG_CLOSEGADGET)
        BANDERA(WA_Backdrop, WFLG_BACKDROP)
        BANDERA(WA_ReportMouse, WFLG_REPORTMOUSE)
        BANDERA(WA_NoCareRefresh, WFLG_NOCAREREFRESH)
        BANDERA(WA_Borderless, WFLG_BORDERLESS)
        BANDERA(WA_Activate, WFLG_ACTIVATE)
        BANDERA(WA_RMBTrap, WFLG_RMBTRAP)
        BANDERA(WA_WBenchWindow, WFLG_WBENCHWINDOW)
        BANDERA(WA_SimpleRefresh, WFLG_SIMPLE_REFRESH)
        BANDERA(WA_SizeBRight, WFLG_SIZEBRIGHT)
        BANDERA(WA_SizeBBottom, WFLG_SIZEBBOTTOM)
        BANDERA(WA_GimmeZeroZero, WFLG_GIMMEZEROZERO)
        BANDERA(WA_NewLookMenus, WFLG_NEWLOOKMENUS)
#undef BANDERA
        default: break;
        }
        if (!tags) break;
    }
    if (pantalla == &wb) pantalla = NULL;
    if (pantalla && !pantalla_de(pantalla)) return NULL;
    if ((flags & WFLG_SIZEGADGET) && !(flags & (WFLG_SIZEBRIGHT | WFLG_SIZEBBOTTOM))) flags |= WFLG_SIZEBRIGHT;
    /* (por debajo de 2 GB, como un búfer: window_find y los demás la dan en un Int) */
    if (!(v = dash_plat_buffer_alloc(sizeof *v))) return NULL;
    w = &v->w;
    w->Flags = flags;
    bordes(v, flags, con_titulo);
    if (iancho >= 0) ancho = iancho + w->BorderLeft + w->BorderRight;
    if (ialto >= 0) alto = ialto + w->BorderTop + w->BorderBottom;
    if (ancho < 0) ancho = (pantalla ? pantalla->Width : wb.Width) - left;
    if (alto < 0) alto = (pantalla ? pantalla->Height : wb.Height) - top;
    w->LeftEdge = (WORD)left;
    w->TopEdge = (WORD)top;
    w->MinWidth = (WORD)minw;
    w->MinHeight = (WORD)minh;
    w->MaxWidth = (UWORD)(maxw > 0x7FFF ? 0x7FFF : maxw);
    w->MaxHeight = (UWORD)(maxh > 0x7FFF ? 0x7FFF : maxh);
    w->Title = titulo;
    w->ScreenTitle = stitulo;
    w->WScreen = pantalla ? pantalla : &wb;
    w->IDCMPFlags = idcmp;
    w->DetailPen = 0;
    w->BlockPen = 1;
    w->IFont = &topaz;
    medidas(v, ancho, alto);
    if (!v->bm.Planes[0]) { dash_plat_buffer_free(v); return NULL; }
    InitRastPort(&v->rp);
    v->rp.BitMap = &v->bm;
    v->rp.Layer = &v->capa;
    v->rp.FgPen = 1;
    v->rp.BgPen = 0;
    v->capa.rp = &v->rp;
    v->capa.Window = w;
    v->capa.SuperBitMap = NULL;
    w->RPort = &v->rp;
    w->BorderRPort = &v->rp;
    w->WLayer = &v->capa;
    v->esc = 1.0f;
    if (pantalla) {
        /* en una pantalla propia: pinta en el bitmap de la pantalla, en su sitio (la capa lleva el desplazamiento) */
        v->rp.BitMap = &pantalla->BitMap;
        v->capa.bounds.MinX = (WORD)(v->capa.bounds.MinX + left);
        v->capa.bounds.MinY = (WORD)(v->capa.bounds.MinY + top);
        v->capa.bounds.MaxX = (WORD)(v->capa.bounds.MaxX + left);
        v->capa.bounds.MaxY = (WORD)(v->capa.bounds.MaxY + top);
    }
    if (idcmp) {
        w->UserPort = CreateMsgPort();
        if (!w->UserPort) { free(v->bm.Planes[0]); dash_plat_buffer_free(v); return NULL; }
    }
    if (con_sdl && !pantalla) {
        SDL_WindowFlags f = SDL_WINDOW_HIDDEN;
        if (flags & WFLG_SIZEGADGET) f |= SDL_WINDOW_RESIZABLE;
        if (flags & WFLG_BORDERLESS) f |= SDL_WINDOW_BORDERLESS;
        v->sdl = SDL_CreateWindow(titulo ? (const char *)titulo : "", w->GZZWidth, w->GZZHeight, f);
        if (v->sdl) {
            v->ren = NULL;
            v->esc = 1.0f;
#ifdef _WIN32
            /* con los controles de Windows (el motor nativo de GadTools, si no se pide "amiga"), el dibujo va por
               GDI desde el principio: lo que presentó Direct3D en una ventana tapa lo que se copie después por GDI */
            {
                const char *m = getenv("DASH_GUI_MOTOR");
                if ((!m || strcmp(m, "amiga")) && dash_gui_nativa() && (v->ren = SDL_CreateRenderer(v->sdl, "software"))) {
                    /* (la letra de Windows, 9 puntos, es vez y media la topaz 8 del Amiga: los controles y el dibujo,
                       a esa escala, por la del monitor; DASH_GUI_ESCALA la cambia) */
                    const char *e = getenv("DASH_GUI_ESCALA");
                    float d = SDL_GetWindowDisplayScale(v->sdl);
                    v->nativa = 1;
                    v->esc = e && atof(e) > 0 ? (float)atof(e) : 1.5f * (d > 0 ? d : 1.0f);
                    SDL_SetWindowSize(v->sdl, A_SIS(v, w->GZZWidth), A_SIS(v, w->GZZHeight));
                }
            }
#endif
            if (!v->ren) v->ren = SDL_CreateRenderer(v->sdl, NULL);
            if (!v->ren) { SDL_DestroyWindow(v->sdl); v->sdl = NULL; }
        }
        if (v->sdl) {
            SDL_SetWindowPosition(v->sdl, left + w->BorderLeft, top + w->BorderTop);
            if (flags & WFLG_SIZEGADGET) {
                SDL_SetWindowMinimumSize(v->sdl, A_SIS(v, minw > w->BorderLeft + w->BorderRight ? minw - w->BorderLeft - w->BorderRight : 1),
                                         A_SIS(v, minh > w->BorderTop + w->BorderBottom ? minh - w->BorderTop - w->BorderBottom : 1));
            }
            SDL_ShowWindow(v->sdl);
            if (flags & WFLG_ACTIVATE) SDL_RaiseWindow(v->sdl);
        }
    }
    v->sig = ventanas;
    ventanas = v;
    w->NextWindow = w->WScreen->FirstWindow;          /* (la lista de la pantalla, la de delante primero) */
    w->WScreen->FirstWindow = w;
    if (!t_primera) t_primera = ahora_ms();
    v->prox_tick = ahora_ms() + 100;
    if ((flags & WFLG_ACTIVATE) || !activa) activar(v);
    presentar(v);
    return w;
}

struct Window *OpenWindowTags(const void *nw, ...)
{
    /* las etiquetas de la llamada, a una lista: la etiqueta, de 32 bits; su valor, un puntero si lo es y si no un
       LONG (un int variádico no tiene por qué llegar extendido a 64 bits) */
    struct TagItem t[96];
    va_list ap;
    int n = 0;
    va_start(ap, nw);
    while (n < 95) {
        ULONG tag = va_arg(ap, ULONG);
        if (tag == TAG_DONE) break;
        t[n].ti_Tag = tag;
        switch (tag) {
        case WA_Title: case WA_ScreenTitle: case WA_CustomScreen: case WA_PubScreen: case WA_PubScreenName:
        case WA_Gadgets: case WA_Checkmark: case WA_SuperBitMap: case WA_Zoom: case WA_BackFill: case WA_Colors:
        case WA_Pointer: case WA_AmigaKey: case TAG_MORE:
            t[n].ti_Data = va_arg(ap, IPTR);
            break;
        default:
            t[n].ti_Data = (IPTR)(ULONG)va_arg(ap, LONG);
            break;
        }
        if (tag == TAG_MORE) { n++; break; }
        n++;
    }
    va_end(ap);
    t[n].ti_Tag = TAG_DONE;
    t[n].ti_Data = 0;
    return OpenWindowTagList(nw, t);
}

void CloseWindow(struct Window *win)
{
    struct Ventana *v = (struct Ventana *)win, **pp;
    struct Message *m;
    if (!win) return;
    if (foto && !foto_hecha) {
        struct Ventana *u = ventanas;
        while (u && u->sig) u = u->sig;
        if (u == v) foto_guardar(v);
    }
    if (dash_gt_motor && dash_gt_motor->ventana_cierra) dash_gt_motor->ventana_cierra(win);
    for (pp = &ventanas; *pp; pp = &(*pp)->sig)
        if (*pp == v) { *pp = v->sig; break; }
    {
        struct Window **wp;
        for (wp = &win->WScreen->FirstWindow; *wp; wp = &(*wp)->NextWindow)
            if (*wp == win) { *wp = win->NextWindow; break; }
    }
    if (activa == v) { activa = NULL; ibase.ActiveWindow = NULL; }
    if (win->UserPort) {
        while ((m = (struct Message *)RemHead(&win->UserPort->mp_MsgList))) ReplyMsg(m);
        DeleteMsgPort(win->UserPort);
    }
    if (v->tex) SDL_DestroyTexture(v->tex);
    if (v->ren) SDL_DestroyRenderer(v->ren);
    if (v->sdl) SDL_DestroyWindow(v->sdl);
    free(v->bm.Planes[0]);
    dash_plat_buffer_free(v);
    if (!activa && ventanas) activar(ventanas);
}

BOOL ModifyIDCMP(struct Window *win, ULONG flags)
{
    if (!win) return FALSE;
    if (flags && !win->UserPort && !(win->UserPort = CreateMsgPort())) return FALSE;
    win->IDCMPFlags = flags;
    if (!flags && win->UserPort) {
        struct Message *m;
        while ((m = (struct Message *)RemHead(&win->UserPort->mp_MsgList))) ReplyMsg(m);
        DeleteMsgPort(win->UserPort);
        win->UserPort = NULL;
    }
    return TRUE;
}

void SetWindowTitles(struct Window *win, CONST_STRPTR titulo, CONST_STRPTR stitulo)
{
    struct Ventana *v = (struct Ventana *)win;
    if (!win) return;
    if (titulo != (CONST_STRPTR)~(IPTR)0) {
        win->Title = (STRPTR)titulo;
        if (v->sdl) SDL_SetWindowTitle(v->sdl, titulo ? (const char *)titulo : "");
    }
    if (stitulo != (CONST_STRPTR)~(IPTR)0) win->ScreenTitle = (STRPTR)stitulo;
}

void WindowToFront(struct Window *win) { if (win && ((struct Ventana *)win)->sdl) SDL_RaiseWindow(((struct Ventana *)win)->sdl); }
void WindowToBack(struct Window *win) { (void)win; }

void ActivateWindow(struct Window *win)
{
    struct Ventana *v = (struct Ventana *)win;
    if (!win) return;
    if (v->sdl) SDL_RaiseWindow(v->sdl);
    activar(v);
}

void ChangeWindowBox(struct Window *win, LONG left, LONG top, LONG ancho, LONG alto)
{
    struct Ventana *v = (struct Ventana *)win;
    LONG viejo_w = win->Width, viejo_h = win->Height;
    if (!win) return;
    win->LeftEdge = (WORD)left;
    win->TopEdge = (WORD)top;
    redimensionar(v, ancho, alto);
    if (v->sdl) {
        SDL_SetWindowPosition(v->sdl, left + win->BorderLeft, top + win->BorderTop);
        SDL_SetWindowSize(v->sdl, A_SIS(v, win->GZZWidth), A_SIS(v, win->GZZHeight));
    }
    if (win->Width != viejo_w || win->Height != viejo_h) mensaje(v, IDCMP_NEWSIZE, 0, NULL);
    mensaje(v, IDCMP_CHANGEWINDOW, 0, NULL);
}

void MoveWindow(struct Window *win, LONG dx, LONG dy)
{
    if (win) ChangeWindowBox(win, win->LeftEdge + dx, win->TopEdge + dy, win->Width, win->Height);
}

void SizeWindow(struct Window *win, LONG dx, LONG dy)
{
    if (win) ChangeWindowBox(win, win->LeftEdge, win->TopEdge, win->Width + dx, win->Height + dy);
}

void ZipWindow(struct Window *win) { (void)win; }
/* El puntero: solo el vacío (todos sus puntos a 0) cuenta, y solo en una ventana de una pantalla propia: mientras
   es la activa, el ratón queda atrapado en la pantalla y sin puntero (el modo relativo de SDL), como en un Amiga,
   donde no sale de la pantalla y los contadores del puerto siguen contando; los juegos que apuntan con el ratón
   leen ahí lo que se mueve (mouse_dx). Los demás punteros se quedan en la flecha del sistema */
static void puntero_mirar(void)
{
    struct Pantalla *p;
    struct Ventana *v = activa;
    SDL_Window *atrapada = NULL;
    static SDL_Window *antes = NULL;
    if (!con_sdl) return;
    if (v && v->sin_puntero && v->w.WScreen != &wb && (p = pantalla_de(v->w.WScreen)) && p->sdl &&
        (SDL_GetWindowFlags(p->sdl) & SDL_WINDOW_INPUT_FOCUS))
        atrapada = p->sdl;
    if (atrapada == antes) return;
    if (antes) {
        for (p = pantallas; p && p->sdl != antes; p = p->sig) ;
        if (p) SDL_SetWindowRelativeMouseMode(antes, false);
    }
    if (atrapada) SDL_SetWindowRelativeMouseMode(atrapada, true);
    antes = atrapada;
}

void SetPointer(struct Window *win, UWORD *d, LONG h, LONG w, LONG x, LONG y)
{
    struct Ventana *v = (struct Ventana *)win;
    LONG i, vacio = 1;
    (void)w; (void)x; (void)y;
    if (!win) return;
    for (i = 0; d && i < h; i++)
        if (d[2 + 2 * i] || d[3 + 2 * i]) vacio = 0;
    v->sin_puntero = vacio;
    puntero_mirar();
}
void ClearPointer(struct Window *win)
{
    if (!win) return;
    ((struct Ventana *)win)->sin_puntero = 0;
    puntero_mirar();
}
void SetWindowPointerA(struct Window *win, const struct TagItem *t) { (void)win; (void)t; }
void SetWindowPointer(struct Window *win, Tag tag, ...) { (void)win; (void)tag; }

/* ---------------------------------------------------------------------------------------------------------------
   la pantalla del Workbench (la única) */
struct Screen *LockPubScreen(CONST_STRPTR nombre)
{
    iniciar();
    if (nombre && strcmp((const char *)nombre, "Workbench")) return NULL;
    return &wb;
}

void UnlockPubScreen(CONST_STRPTR nombre, struct Screen *s) { (void)nombre; (void)s; }

static struct List lista_pub;
static struct PubScreenNode nodo_wb;

struct List *LockPubScreenList(void)
{
    iniciar();
    NewList(&lista_pub);
    memset(&nodo_wb, 0, sizeof nodo_wb);
    nodo_wb.psn_Node.ln_Name = (char *)"Workbench";
    nodo_wb.psn_Screen = &wb;
    AddTail(&lista_pub, &nodo_wb.psn_Node);
    return &lista_pub;
}

void UnlockPubScreenList(void) {}

STRPTR GetDefaultPubScreen(STRPTR nombre)
{
    if (nombre) strcpy((char *)nombre, "Workbench");
    return nombre;
}

void SetDefaultPubScreen(CONST_STRPTR nombre) { (void)nombre; }
UWORD PubScreenStatus(struct Screen *s, ULONG flags) { (void)s; (void)flags; return 0; }
void ShowTitle(struct Screen *s, LONG si) { if (s) s->Flags = (UWORD)(si ? s->Flags | SHOWTITLE : s->Flags & ~SHOWTITLE); }
void ScreenToFront(struct Screen *s) { (void)s; }
void ScreenToBack(struct Screen *s) { (void)s; }
void MakeScreen(struct Screen *s) { (void)s; }
void RethinkDisplay(void) {}
void DisplayBeep(struct Screen *s) { (void)s; }

/* pantallas propias: aún no (fase E9); como un Amiga sin memoria para ellas */
/* ---------------------------------------------------------------------------------------------------------------
   pantallas propias (E12e; struct Pantalla, arriba) */
static struct Pantalla *pantalla_de(const struct Screen *s)
{
    struct Pantalla *p;
    for (p = pantallas; p; p = p->sig) if (&p->s == s) return p;
    return NULL;
}

/* la escala: entera si cabe (píxeles nítidos), si no, lo más grande que quepa con bandas negras */
static void pantalla_escala(struct Pantalla *p)
{
    int w = 0, h = 0;
    if (!p->ren) return;
    int entera;
    SDL_GetRenderOutputSize(p->ren, &w, &h);
    /* (en una ventana, a escala entera si cabe; a pantalla completa, lo más grande que quepa con su forma, que la
       entera dejaba 640 x 512 en 1280 x 1024 en un monitor de 1440 de alto, con el filtro de SDL para pixel art:
       sin emborronar y con los píxeles iguales) */
    entera = w >= p->s.Width && h >= p->s.Height && !(p->sdl && (SDL_GetWindowFlags(p->sdl) & SDL_WINDOW_FULLSCREEN));
    SDL_SetRenderLogicalPresentation(p->ren, p->s.Width, p->s.Height,
                                     entera ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX);
    if (p->tex) SDL_SetTextureScaleMode(p->tex, entera ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_PIXELART);
}

static void pantalla_colores32(struct Pantalla *p, const ULONG *t) { if (t) LoadRGB32(&p->s.ViewPort, t); }

/* La pantalla de w x h: a pantalla completa en el monitor (sin cambiar su modo), escalada; DASH_SCREEN_WINDOW=1, en una
   ventana de su tamaño (a escala entera si cabe), para las pruebas. Alt+Intro cambia de una a otra. */
struct Screen *OpenScreenTagList(const void *ns, const struct TagItem *t)
{
    struct Pantalla *p;
    LONG w = -1, h = -1, depth = 8;
    STRPTR titulo = NULL;
    const ULONG *colores32 = NULL;
    int detras = 0, con_titulo = 1;
    (void)ns;
    iniciar();
    for (; t; t++) {
        IPTR d = t->ti_Data;
        switch (t->ti_Tag) {
        case TAG_DONE: t = NULL; break;
        case TAG_MORE: t = (const struct TagItem *)t->ti_Data; t--; break;
        case SA_Width: w = (LONG)d; break;
        case SA_Height: h = (LONG)d; break;
        case SA_Depth: depth = (LONG)d; break;
        case SA_Title: titulo = (STRPTR)d; break;
        case SA_Colors32: colores32 = (const ULONG *)d; break;
        case SA_Behind: detras = d != 0; break;
        case SA_ShowTitle: con_titulo = d != 0; break;
        default: break;
        }
        if (!t) break;
    }
    if (w <= 0) w = 640;
    if (h <= 0) h = 512;
    if (depth < 1 || w > 16384 || h > 16384) return NULL;
    /* (por debajo de 2 GB, como las ventanas: el runtime la puede guardar en un Int) */
    if (!(p = dash_plat_buffer_alloc(sizeof *p))) return NULL;
    memset(p, 0, sizeof *p);
    if (!(depth > 8 ? bm_rgb_init(&p->s.BitMap, w, h) : bm_chunky_init(&p->s.BitMap, w, h, depth))) {
        dash_plat_buffer_free(p);
        return NULL;
    }
    paleta_init(&p->pal);
    p->pal.cm.cm_vp = &p->s.ViewPort;
    p->s.Width = (WORD)w;
    p->s.Height = (WORD)h;
    p->s.Flags = CUSTOMSCREEN | (con_titulo ? SHOWTITLE : 0);
    p->s.Title = p->s.DefaultTitle = titulo;
    p->s.BarHeight = wb.BarHeight;
    p->s.BarVBorder = wb.BarVBorder;
    p->s.BarHBorder = wb.BarHBorder;
    p->s.MenuVBorder = wb.MenuVBorder;
    p->s.MenuHBorder = wb.MenuHBorder;
    p->s.WBorTop = wb.WBorTop;
    p->s.WBorLeft = wb.WBorLeft;
    p->s.WBorRight = wb.WBorRight;
    p->s.WBorBottom = wb.WBorBottom;
    p->s.Font = &topaz_attr;
    p->s.DetailPen = 0;
    p->s.BlockPen = 1;
    p->s.ViewPort.ColorMap = &p->pal.cm;
    p->s.ViewPort.DWidth = (WORD)w;
    p->s.ViewPort.DHeight = (WORD)h;
    p->s.ViewPort.Modes = HIRES;
    p->s.ViewPort.RasInfo = &p->ri;
    p->ri.BitMap = &p->s.BitMap;
    InitRastPort(&p->s.RastPort);
    p->s.RastPort.BitMap = &p->s.BitMap;
    pantalla_colores32(p, colores32);
    if (con_sdl) {
        const char *e = getenv("DASH_SCREEN_WINDOW");
        int ventana = e && *e && strcmp(e, "0"), k = 1;
        SDL_Rect r;
        if (ventana && SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &r)) {
            k = r.w / w < r.h / h ? r.w / w : r.h / h;      /* (en una ventana: la escala entera que quepa) */
            if (k < 1) k = 1;
        }
        p->sdl = SDL_CreateWindow(titulo ? (const char *)titulo : "", (int)(w * k), (int)(h * k),
                                  SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE);
        if (p->sdl && !(p->ren = SDL_CreateRenderer(p->sdl, NULL))) { SDL_DestroyWindow(p->sdl); p->sdl = NULL; }
        if (p->ren && !(p->tex = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING,
                                                   (int)w, (int)h))) {
            SDL_DestroyRenderer(p->ren);
            SDL_DestroyWindow(p->sdl);
            p->ren = NULL;
            p->sdl = NULL;
        }
        if (p->tex) {
            SDL_SetTextureScaleMode(p->tex, SDL_SCALEMODE_NEAREST);
            pantalla_escala(p);
            SDL_ShowWindow(p->sdl);
            /* (a pantalla completa ya enseñada: así el gestor la pone antes en el monitor en el que se trabaja (si se
               pide al crearla, SDL elige el primero, el de la izquierda) y la pantalla completa va a ese; niri,
               además, no hace caso de la que se pide antes de enseñarla y la ponía en mosaico, como una más) */
            if (!ventana) {
                SDL_SyncWindow(p->sdl);
                SDL_SetWindowFullscreen(p->sdl, true);
                SDL_SyncWindow(p->sdl);
            }
            if (!detras) SDL_RaiseWindow(p->sdl);
        }
    }
    p->sig = pantallas;
    pantallas = p;
    p->s.NextScreen = ibase.FirstScreen;
    ibase.FirstScreen = &p->s;
    ibase.ActiveScreen = &p->s;
    if (!t_primera) t_primera = ahora_ms();
    presentar_pantalla(p);
    return &p->s;
}

struct Screen *OpenScreenTags(const void *ns, ...)
{
    /* (como OpenWindowTags: las de puntero, IPTR; las demás, LONG) */
    struct TagItem t[64];
    va_list ap;
    int n = 0;
    va_start(ap, ns);
    while (n < 63) {
        ULONG tag = va_arg(ap, ULONG);
        if (tag == TAG_DONE) break;
        t[n].ti_Tag = tag;
        switch (tag) {
        case SA_Title: case SA_Colors: case SA_Font: case SA_BitMap: case SA_PubName: case SA_PubTask:
        case SA_DClip: case SA_Pens: case SA_BackFill: case SA_Colors32: case SA_VideoControl: case SA_FrontChild:
        case SA_BackChild: case SA_Parent: case SA_ErrorCode: case TAG_MORE:
            t[n].ti_Data = va_arg(ap, IPTR);
            break;
        default:
            t[n].ti_Data = (IPTR)(ULONG)va_arg(ap, LONG);
            break;
        }
        n++;
        if (tag == TAG_MORE) break;
    }
    va_end(ap);
    t[n].ti_Tag = TAG_DONE;
    t[n].ti_Data = 0;
    return OpenScreenTagList(ns, t);
}

/* FALSE si aún tiene ventanas, como en el Amiga */
BOOL CloseScreen(struct Screen *s)
{
    struct Pantalla *p = pantalla_de(s), **pp;
    struct Screen **sp;
    if (!p || s->FirstWindow) return FALSE;
    if (foto && !foto_hecha && foto_ms < 0) foto_pantalla(p);
    for (pp = &pantallas; *pp; pp = &(*pp)->sig)
        if (*pp == p) { *pp = p->sig; break; }
    for (sp = &ibase.FirstScreen; *sp; sp = &(*sp)->NextScreen)
        if (*sp == s) { *sp = s->NextScreen; break; }
    if (ibase.ActiveScreen == s) ibase.ActiveScreen = ibase.FirstScreen;
    if (p->tex) SDL_DestroyTexture(p->tex);
    if (p->ren) SDL_DestroyRenderer(p->ren);
    if (p->sdl) SDL_DestroyWindow(p->sdl);
    free(p->s.BitMap.Planes[0]);
    dash_plat_buffer_free(p);
    return TRUE;
}

/* El doble búfer: SB_SCREEN_BITMAP es el bitmap de la pantalla; SB_COPY_BITMAP, uno nuevo como él y con lo que
   tiene (o el bm dado). ChangeScreenBuffer enseña el suyo ya (y lo dibujado en el RastPort de la pantalla va a él,
   como en Intuition) y contesta en seguida los dos mensajes (dbi_SafeMessage, dbi_DispMessage) */
struct ScreenBuffer *AllocScreenBuffer(struct Screen *s, struct BitMap *bm, ULONG f)
{
    struct { struct ScreenBuffer sb; struct DBufInfo dbi; struct BitMap propio; int es_propio; } *b;
    if (!pantalla_de(s) || !(b = calloc(1, sizeof *b))) return NULL;
    b->sb.sb_DBufInfo = &b->dbi;
    if (f & SB_SCREEN_BITMAP) {
        b->sb.sb_BitMap = &s->BitMap;
    } else if (bm) {
        b->sb.sb_BitMap = bm;
    } else {
        const struct BitMap *o = &s->BitMap;
        if (!(es_rgb(o) ? bm_rgb_init(&b->propio, s->Width, s->Height) : bm_chunky_init(&b->propio, s->Width, s->Height, o->Depth))) {
            free(b);
            return NULL;
        }
        if (f & SB_COPY_BITMAP)
            memcpy(b->propio.Planes[0], o->Planes[0], es_rgb(o) ? (size_t)s->Width * (size_t)s->Height * 4
                                                                : (size_t)o->BytesPerRow * (size_t)o->Rows);
        b->es_propio = 1;
        b->sb.sb_BitMap = &b->propio;
    }
    /* (el que no es el de la pantalla: el programa pinta en él mientras se enseña el otro, y sus lápices son los de
       la pantalla; sin esto iban con la paleta del Workbench y salían negros un fotograma de cada dos) */
    if (b->sb.sb_BitMap != &s->BitMap) pantalla_de(s)->bm_otro = b->sb.sb_BitMap;
    return &b->sb;
}

void FreeScreenBuffer(struct Screen *s, struct ScreenBuffer *sb)
{
    struct { struct ScreenBuffer sb; struct DBufInfo dbi; struct BitMap propio; int es_propio; } *b = (void *)sb;
    struct Pantalla *p = pantalla_de(s);
    if (!sb) return;
    if (p && p->ri.BitMap == sb->sb_BitMap) p->ri.BitMap = &s->BitMap;
    if (p && s->RastPort.BitMap == sb->sb_BitMap) s->RastPort.BitMap = &s->BitMap;
    if (p && p->bm_otro == sb->sb_BitMap) p->bm_otro = NULL;
    if (b->es_propio) free(b->propio.Planes[0]);
    free(b);
}

ULONG ChangeScreenBuffer(struct Screen *s, struct ScreenBuffer *sb)
{
    struct Pantalla *p = pantalla_de(s);
    struct Message *m;
    if (!p || !sb || !sb->sb_BitMap) return 0;
    p->ri.BitMap = sb->sb_BitMap;
    s->RastPort.BitMap = sb->sb_BitMap;
    presentar_pantalla(p);
    if (p == pantallas) foto_mirar();
    m = &sb->sb_DBufInfo->dbi_SafeMessage;
    if (m->mn_ReplyPort) PutMsg(m->mn_ReplyPort, m);
    m = &sb->sb_DBufInfo->dbi_DispMessage;
    if (m->mn_ReplyPort) PutMsg(m->mn_ReplyPort, m);
    bombear(0);
    return 1;
}

static UWORD pens_wb[NUMDRIPENS + 1] = { 0, 1, 1, 2, 1, 3, 1, 0, 2, 1, 2, 1, (UWORD)~0 };
static struct DrawInfo dri_wb;

struct DrawInfo *GetScreenDrawInfo(struct Screen *s)
{
    (void)s;
    iniciar();
    dri_wb.dri_Version = 2;
    dri_wb.dri_NumPens = NUMDRIPENS;
    dri_wb.dri_Pens = pens_wb;
    dri_wb.dri_Font = &topaz;
    dri_wb.dri_Depth = 8;
    dri_wb.dri_Resolution.X = 44;
    dri_wb.dri_Resolution.Y = 44;
    dri_wb.dri_Screen = &wb;
    return &dri_wb;
}

void FreeScreenDrawInfo(struct Screen *s, struct DrawInfo *d) { (void)s; (void)d; }
ULONG LockIBase(ULONG x) { (void)x; iniciar(); return 0; }
void UnlockIBase(ULONG x) { (void)x; }

void CurrentTime(ULONG *s, ULONG *m)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    if (s) *s = (ULONG)(ts.tv_sec - 252460800L);
    if (m) *m = (ULONG)(ts.tv_nsec / 1000);
}

BOOL DoubleClick(ULONG s1, ULONG m1, ULONG s2, ULONG m2)
{
    long long d = ((long long)s2 - s1) * 1000000LL + ((long long)m2 - m1);
    return d >= 0 && d <= 500000;
}

/* ---------------------------------------------------------------------------------------------------------------
   lo que un Amiga sin esas cosas responde: sin sprites de hardware, sin modos de pantalla, sin datatypes ni
   cybergraphics (el runtime sigue por su camino de error) */
LONG GetSprite(struct SimpleSprite *s, LONG n) { (void)s; (void)n; return -1; }
void FreeSprite(LONG n) { (void)n; }
void ChangeSprite(struct ViewPort *vp, struct SimpleSprite *s, UWORD *d) { (void)vp; (void)s; (void)d; }
void MoveSprite(struct ViewPort *vp, struct SimpleSprite *s, LONG x, LONG y) { (void)vp; (void)s; (void)x; (void)y; }
struct ExtSprite *AllocSpriteDataA(const struct BitMap *bm, const struct TagItem *t) { (void)bm; (void)t; return NULL; }
struct ExtSprite *AllocSpriteData(const struct BitMap *bm, Tag tag, ...) { (void)bm; (void)tag; return NULL; }
void FreeSpriteData(struct ExtSprite *s) { (void)s; }
LONG GetExtSpriteA(struct ExtSprite *s, const struct TagItem *t) { (void)s; (void)t; return -1; }
LONG GetExtSprite(struct ExtSprite *s, Tag tag, ...) { (void)s; (void)tag; return -1; }
LONG ChangeExtSpriteA(struct ViewPort *vp, struct ExtSprite *a, struct ExtSprite *b, const struct TagItem *t)
{
    (void)vp; (void)a; (void)b; (void)t;
    return 0;
}
LONG ChangeExtSprite(struct ViewPort *vp, struct ExtSprite *a, struct ExtSprite *b, Tag tag, ...)
{
    (void)vp; (void)a; (void)b; (void)tag;
    return 0;
}
ULONG BestModeIDA(const struct TagItem *t) { (void)t; return INVALID_ID; }
ULONG BestModeID(Tag tag, ...) { (void)tag; return INVALID_ID; }
/* (un modo de RTG cualquiera: OpenScreenTags abre la pantalla del tamaño y la profundidad que pida, sin mirar el modo) */
ULONG BestCModeIDTagList(const struct TagItem *t) { (void)t; return 0x50001000UL; }
/* Sin pantallas propias no hay copper ni VBlank que servir: los efectos de copper (scroll_bar, los colores por
   línea) no se ponen nunca, y un servidor de interrupción no se llama (E12e) */
void AddIntServer(LONG n, struct Interrupt *is) { (void)n; (void)is; }
void RemIntServer(LONG n, struct Interrupt *is) { (void)n; (void)is; }
void ScrollVPort(struct ViewPort *vp) { (void)vp; }
ULONG ModeNotAvailable(ULONG id) { (void)id; return 1; }
DisplayInfoHandle FindDisplayInfo(ULONG id) { (void)id; return NULL; }
ULONG GetDisplayInfoData(DisplayInfoHandle h, APTR b, ULONG n, ULONG t, ULONG id) { (void)h; (void)b; (void)n; (void)t; (void)id; return 0; }
ULONG GetVPModeID(const struct ViewPort *vp) { (void)vp; return INVALID_ID; }

Object *NewDTObjectA(APTR n, const struct TagItem *t) { (void)n; (void)t; return NULL; }
Object *NewDTObject(APTR n, ...) { (void)n; return NULL; }
void DisposeDTObject(Object *o) { (void)o; }
ULONG GetDTAttrsA(Object *o, const struct TagItem *t) { (void)o; (void)t; return 0; }
ULONG GetDTAttrs(Object *o, ...) { (void)o; return 0; }
ULONG SetDTAttrsA(Object *o, struct Window *w, struct Requester *r, const struct TagItem *t) { (void)o; (void)w; (void)r; (void)t; return 0; }
ULONG SetDTAttrs(Object *o, struct Window *w, struct Requester *r, ...) { (void)o; (void)w; (void)r; return 0; }
IPTR DoDTMethodA(Object *o, struct Window *w, struct Requester *r, APTR m) { (void)o; (void)w; (void)r; (void)m; return 0; }
IPTR DoDTMethod(Object *o, struct Window *w, struct Requester *r, ...) { (void)o; (void)w; (void)r; return 0; }
IPTR DoMethodA(Object *o, APTR m) { (void)o; (void)m; return 0; }
IPTR DoMethod(Object *o, ...) { (void)o; return 0; }

/* cybergraphics.library (Dash 3.0, C5): sobre los bitmaps de color directo (AllocBitMap de más de 8 bits) y, con el
   lápiz más cercano, sobre los de 8. Los formatos de RECTFMT_RAW: un ULONG 0x00RRGGBB por píxel (el del bitmap) o un
   byte (lápiz) */
#define CGX_PIXFMT_LUT8 0
#define CGX_PIXFMT_ARGB32 11
ULONG GetCyberMapAttr(struct BitMap *bm, ULONG a)
{
    if (!bm) return 0;
    switch (a) {
    case CYBRMATTR_ISCYBERGFX:
    case CYBRMATTR_ISLINEARMEM: return es_rgb(bm) || es_chunky(bm);
    case CYBRMATTR_DEPTH: return es_rgb(bm) ? 32 : bm->Depth;
    case CYBRMATTR_WIDTH: return (ULONG)bm_ancho(bm);
    case CYBRMATTR_HEIGHT: return bm->Rows;
    case CYBRMATTR_BPPIX: return es_rgb(bm) ? 4 : 1;
    case CYBRMATTR_XMOD: return es_rgb(bm) ? (ULONG)bm->width * 4 : bm->BytesPerRow;
    case CYBRMATTR_PIXFMT: return es_rgb(bm) ? CGX_PIXFMT_ARGB32 : CGX_PIXFMT_LUT8;
    }
    return 0;                                                       /* (DISPADR: no hay memoria de vídeo) */
}

/* un punto de un color (0x00RRGGBB) en coordenadas del RastPort, recortado */
static void punto_rgb(Lienzo *l, LONG x, LONG y, ULONG rgb)
{
    x += l->ox;
    y += l->oy;
    if (x < l->x0 || x > l->x1 || y < l->y0 || y > l->y1) return;
    if (es_rgb(l->bm)) RGB_PX(l->bm, x, y) = rgb & 0xFFFFFF;
    else bm_poner(l->bm, x, y, rgb_lapiz(rgb));
}

/* el color de un punto (0 fuera) */
static ULONG leer_rgb(const Lienzo *l, LONG x, LONG y)
{
    ULONG v;
    x += l->ox;
    y += l->oy;
    if (x < l->x0 || x > l->x1 || y < l->y0 || y > l->y1) return 0;
    v = bm_leer(l->bm, x, y);
    return es_rgb(l->bm) ? v : lapiz_rgb(v);
}

ULONG ReadRGBPixel(struct RastPort *rp, UWORD x, UWORD y)
{
    Lienzo l;
    ULONG v;
    if (!lienzo(rp, &l)) return 0;
    l.bm->gen--;
    v = leer_rgb(&l, x, y);
    return v;
}

LONG WriteRGBPixel(struct RastPort *rp, UWORD x, UWORD y, ULONG argb)
{
    Lienzo l;
    if (!lienzo(rp, &l)) return -1;
    punto_rgb(&l, x, y, argb);
    return 0;
}

/* el píxel n de una fila en un formato, como color (lut: un lápiz, en *lapiz) */
static ULONG px_de(const UBYTE *p, UBYTE fmt, const Lienzo *l, int *lapiz)
{
    *lapiz = 0;
    switch (fmt) {
    case RECTFMT_RGB: return (ULONG)p[0] << 16 | (ULONG)p[1] << 8 | p[2];
    case RECTFMT_RGBA: return (ULONG)p[0] << 16 | (ULONG)p[1] << 8 | p[2];
    case RECTFMT_ARGB: return (ULONG)p[1] << 16 | (ULONG)p[2] << 8 | p[3];
    case RECTFMT_GREY8: return (ULONG)p[0] * 0x010101UL;
    case RECTFMT_LUT8: *lapiz = 1; return p[0];
    case 5:                                                         /* RECTFMT_RAW */
        if (es_rgb(l->bm)) { ULONG v; memcpy(&v, p, 4); return v & 0xFFFFFF; }
        *lapiz = 1;
        return p[0];
    }
    return 0;
}

static int px_bytes(UBYTE fmt, const Lienzo *l)
{
    switch (fmt) {
    case RECTFMT_RGB: return 3;
    case RECTFMT_RGBA: case RECTFMT_ARGB: return 4;
    case 5: return es_rgb(l->bm) ? 4 : 1;
    }
    return 1;
}

static void px_pon(UBYTE *p, UBYTE fmt, const Lienzo *l, ULONG rgb, ULONG crudo)
{
    UBYTE r = (UBYTE)(rgb >> 16), g = (UBYTE)(rgb >> 8), b = (UBYTE)rgb;
    switch (fmt) {
    case RECTFMT_RGB: p[0] = r; p[1] = g; p[2] = b; break;
    case RECTFMT_RGBA: p[0] = r; p[1] = g; p[2] = b; p[3] = 0; break;
    case RECTFMT_ARGB: p[0] = 0; p[1] = r; p[2] = g; p[3] = b; break;
    case RECTFMT_GREY8: p[0] = (UBYTE)((r * 77 + g * 150 + b * 29) >> 8); break;
    case RECTFMT_LUT8: p[0] = es_rgb(l->bm) ? rgb_lapiz(rgb) : (UBYTE)crudo; break;
    case 5:
        if (es_rgb(l->bm)) memcpy(p, &rgb, 4);
        else p[0] = (UBYTE)crudo;
        break;
    }
}

ULONG ReadPixelArray(APTR dst, UWORD dx, UWORD dy, UWORD dmod, struct RastPort *rp, UWORD sx, UWORD sy, UWORD w,
                     UWORD h, UBYTE fmt)
{
    Lienzo l;
    LONG x, y, n;
    if (!dst || !lienzo(rp, &l)) return 0;
    l.bm->gen--;
    n = px_bytes(fmt, &l);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            LONG bx = sx + x + l.ox, by = sy + y + l.oy;
            ULONG crudo = bx >= l.x0 && bx <= l.x1 && by >= l.y0 && by <= l.y1 ? bm_leer(l.bm, bx, by) : 0;
            px_pon((UBYTE *)dst + (size_t)(dy + y) * dmod + (size_t)(dx + x) * (size_t)n, fmt, &l,
                   es_rgb(l.bm) ? crudo : lapiz_rgb(crudo), crudo);
        }
    return (ULONG)w * h;
}

ULONG WritePixelArray(APTR src, UWORD sx, UWORD sy, UWORD smod, struct RastPort *rp, UWORD dx, UWORD dy, UWORD w,
                      UWORD h, UBYTE fmt)
{
    Lienzo l;
    LONG x, y, n;
    if (!src || !lienzo(rp, &l)) return 0;
    n = px_bytes(fmt, &l);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            int lapiz;
            ULONG v = px_de((const UBYTE *)src + (size_t)(sy + y) * smod + (size_t)(sx + x) * (size_t)n, fmt, &l, &lapiz);
            if (lapiz) punto(&l, dx + x, dy + y, (UBYTE)v, 0);
            else punto_rgb(&l, dx + x, dy + y, v);
        }
    return (ULONG)w * h;
}

ULONG FillPixelArray(struct RastPort *rp, UWORD x, UWORD y, UWORD w, UWORD h, ULONG argb)
{
    Lienzo l;
    LONG i, j;
    if (!lienzo(rp, &l)) return 0;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) punto_rgb(&l, x + i, y + j, argb);
    return (ULONG)w * h;
}

ULONG ScalePixelArray(APTR src, UWORD sw, UWORD sh, UWORD smod, struct RastPort *rp, UWORD dx, UWORD dy, UWORD dw,
                      UWORD dh, UBYTE fmt)
{
    Lienzo l;
    LONG x, y, n;
    if (!src || !sw || !sh || !lienzo(rp, &l)) return 0;
    n = px_bytes(fmt, &l);
    for (y = 0; y < dh; y++)
        for (x = 0; x < dw; x++) {
            int lapiz;
            const UBYTE *p = (const UBYTE *)src + (size_t)(y * sh / dh) * smod + (size_t)(x * sw / dw) * (size_t)n;
            ULONG v = px_de(p, fmt, &l, &lapiz);
            if (lapiz) punto(&l, dx + x, dy + y, (UBYTE)v, 0);
            else punto_rgb(&l, dx + x, dy + y, v);
        }
    return (ULONG)dw * dh;
}
