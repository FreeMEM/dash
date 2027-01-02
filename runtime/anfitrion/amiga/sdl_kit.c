/* SDL en DashOS mismo, sobre kit-c (sdl_nada.h explica qué hay y qué no): lo que usa amiga_gui.c para enseñar sus
   ventanas y sus pantallas y recibir el ratón y las teclas. Se compila con DASH_SIN_SDL junto a amiga_gui.c
   (tools/dashos_run.py).

   - Cada SDL_Window es una ventana de kit-c con una sola zona de dibujo (dash_ui_canvas) del tamaño pedido; se abre
     con SDL_ShowWindow (o al crearla, sin SDL_WINDOW_HIDDEN).
   - El renderer no guarda nada: SDL_RenderClear pinta la zona de un color, SDL_RenderTexture copia la textura en ella
     (a su medida, con el píxel más cercano; con SDL_SetRenderLogicalPresentation, centrada: a escala entera o lo más
     grande que quepa) y SDL_RenderPresent la enseña (dash_ui_canvas_show).
   - Los eventos de kit-c son números (dash_ui_on): cada ventana tiene cuatro, desde EV0 + 4 * su número: ratón o tecla
     en la zona, el puntero se mueve, hay que pintarla y cerrarla. Lo que pasó se lee con dash_ui_canvas_info, justo
     al llegar su número (kit-c los da de uno en uno).
   - Las teclas llegan con su código de Linux (evdev), que aquí pasa a SDL_Scancode; el estado de cada una
     (SDL_GetKeyboardState, el key_down de Dash) se lleva al pulsar y al soltar.

   Las dash_ui_* son débiles: sin kit-c enlazado son 0 y SDL_Init falla (amiga_gui.c sigue sin pantalla). */
#include "sdl_nada.h"

#define W __attribute__((weak))
int32_t dash_ui_app_begin(const char *titulo, const char *base) W;
int32_t dash_ui_window_begin(const char *titulo, int32_t id) W;
void dash_ui_window_end(void) W;
int32_t dash_ui_window_open(int32_t ventana) W;
void dash_ui_window_close(int32_t ventana) W;
int32_t dash_ui_canvas(int32_t ancho_min, int32_t alto_min) W;
uint32_t *dash_ui_canvas_pixels(int32_t zona, int32_t *ancho, int32_t *alto) W;
void dash_ui_canvas_show(int32_t zona) W;
int32_t dash_ui_canvas_info(int32_t zona, int32_t que) W;
void dash_ui_canvas_take_tab(int32_t zona, int32_t si) W;
void dash_ui_canvas_raw(int32_t zona, int32_t si) W;
void dash_ui_on(int32_t objeto, int32_t clase, int32_t id) W;
int32_t dash_ui_poll_event(void) W;
int32_t dash_ui_wait_event(void) W;
void dash_ui_timer(int32_t ms, int32_t id) W;
int32_t dash_sonido_abrir(int32_t canales, int32_t hz, void (*rellenar)(void *dato, int32_t bytes), void *dato) W;
int32_t dash_sonido_escribir(const void *datos, int32_t bytes) W;
void dash_sonido_cerrar(void) W;
#undef W

#define EV0 0x5D00          /* (los números de los eventos de las ventanas: EV0 + 4 * k + 0..3) */
#define EV_RELOJ 0x5CFF     /* (el temporizador de SDL_WaitEventTimeout) */
#define MAX_VENTANAS 32

struct SDL_Window {
    int32_t ventana, zona;
    int k;                  /* (su sitio en ventanas[]; su SDL_WindowID es k + 1) */
    SDL_WindowFlags flags;
    int abierta;
    int boton;              /* los botones pulsados, como los da SDL_MOUSE_BUTTON_MASK (1 izquierdo, 2 medio, 4 derecho) */
    int rx, ry, con_r;      /* (el último sitio del puntero, para decir cuánto se ha movido: kit-c solo dice dónde está) */
};
struct SDL_Renderer {
    SDL_Window *w;
    uint32_t color;
    int lw, lh, modo;       /* (SDL_SetRenderLogicalPresentation) */
    int dx, dy, dw, dh;     /* (dónde fue la última textura en la zona: para pasar el ratón a sus coordenadas) */
};
struct SDL_Texture {
    int w, h;
    uint32_t *px;
};

static int iniciado;
static SDL_Window *ventanas[MAX_VENTANAS];
static bool teclas[SDL_SCANCODE_COUNT];
static SDL_Event cola[16];
static int cola_n;

/* el código de Linux de una tecla (evdev, linux/input-event-codes.h) en SDL_Scancode */
static const uint8_t de_linux[128] = {
    [1] = SDL_SCANCODE_ESCAPE, [2] = SDL_SCANCODE_1, [3] = SDL_SCANCODE_2, [4] = SDL_SCANCODE_3, [5] = SDL_SCANCODE_4,
    [6] = SDL_SCANCODE_5, [7] = SDL_SCANCODE_6, [8] = SDL_SCANCODE_7, [9] = SDL_SCANCODE_8, [10] = SDL_SCANCODE_9,
    [11] = SDL_SCANCODE_0, [12] = SDL_SCANCODE_MINUS, [13] = SDL_SCANCODE_EQUALS, [14] = SDL_SCANCODE_BACKSPACE,
    [15] = SDL_SCANCODE_TAB, [16] = SDL_SCANCODE_Q, [17] = SDL_SCANCODE_W, [18] = SDL_SCANCODE_E, [19] = SDL_SCANCODE_R,
    [20] = SDL_SCANCODE_T, [21] = SDL_SCANCODE_Y, [22] = SDL_SCANCODE_U, [23] = SDL_SCANCODE_I, [24] = SDL_SCANCODE_O,
    [25] = SDL_SCANCODE_P, [26] = SDL_SCANCODE_LEFTBRACKET, [27] = SDL_SCANCODE_RIGHTBRACKET,
    [28] = SDL_SCANCODE_RETURN, [29] = SDL_SCANCODE_LCTRL, [30] = SDL_SCANCODE_A, [31] = SDL_SCANCODE_S,
    [32] = SDL_SCANCODE_D, [33] = SDL_SCANCODE_F, [34] = SDL_SCANCODE_G, [35] = SDL_SCANCODE_H, [36] = SDL_SCANCODE_J,
    [37] = SDL_SCANCODE_K, [38] = SDL_SCANCODE_L, [39] = SDL_SCANCODE_SEMICOLON, [40] = SDL_SCANCODE_APOSTROPHE,
    [41] = SDL_SCANCODE_GRAVE, [42] = SDL_SCANCODE_LSHIFT, [43] = SDL_SCANCODE_BACKSLASH, [44] = SDL_SCANCODE_Z,
    [45] = SDL_SCANCODE_X, [46] = SDL_SCANCODE_C, [47] = SDL_SCANCODE_V, [48] = SDL_SCANCODE_B, [49] = SDL_SCANCODE_N,
    [50] = SDL_SCANCODE_M, [51] = SDL_SCANCODE_COMMA, [52] = SDL_SCANCODE_PERIOD, [53] = SDL_SCANCODE_SLASH,
    [54] = SDL_SCANCODE_RSHIFT, [55] = SDL_SCANCODE_KP_MULTIPLY, [56] = SDL_SCANCODE_LALT, [57] = SDL_SCANCODE_SPACE,
    [58] = SDL_SCANCODE_CAPSLOCK, [59] = SDL_SCANCODE_F1, [60] = SDL_SCANCODE_F2, [61] = SDL_SCANCODE_F3,
    [62] = SDL_SCANCODE_F4, [63] = SDL_SCANCODE_F5, [64] = SDL_SCANCODE_F6, [65] = SDL_SCANCODE_F7,
    [66] = SDL_SCANCODE_F8, [67] = SDL_SCANCODE_F9, [68] = SDL_SCANCODE_F10, [69] = SDL_SCANCODE_NUMLOCKCLEAR,
    [70] = SDL_SCANCODE_SCROLLLOCK, [71] = SDL_SCANCODE_KP_7, [72] = SDL_SCANCODE_KP_8, [73] = SDL_SCANCODE_KP_9,
    [74] = SDL_SCANCODE_KP_MINUS, [75] = SDL_SCANCODE_KP_4, [76] = SDL_SCANCODE_KP_5, [77] = SDL_SCANCODE_KP_6,
    [78] = SDL_SCANCODE_KP_PLUS, [79] = SDL_SCANCODE_KP_1, [80] = SDL_SCANCODE_KP_2, [81] = SDL_SCANCODE_KP_3,
    [82] = SDL_SCANCODE_KP_0, [83] = SDL_SCANCODE_KP_PERIOD, [86] = SDL_SCANCODE_NONUSBACKSLASH,
    [87] = SDL_SCANCODE_F11, [88] = SDL_SCANCODE_F12, [96] = SDL_SCANCODE_KP_ENTER, [97] = SDL_SCANCODE_RCTRL,
    [98] = SDL_SCANCODE_KP_DIVIDE, [99] = SDL_SCANCODE_PRINTSCREEN, [100] = SDL_SCANCODE_RALT,
    [102] = SDL_SCANCODE_HOME, [103] = SDL_SCANCODE_UP, [104] = SDL_SCANCODE_PAGEUP, [105] = SDL_SCANCODE_LEFT,
    [106] = SDL_SCANCODE_RIGHT, [107] = SDL_SCANCODE_END, [108] = SDL_SCANCODE_DOWN, [109] = SDL_SCANCODE_PAGEDOWN,
    [110] = SDL_SCANCODE_INSERT, [111] = SDL_SCANCODE_DELETE, [119] = SDL_SCANCODE_PAUSE, [125] = SDL_SCANCODE_LGUI,
    [126] = SDL_SCANCODE_RGUI, [127] = SDL_SCANCODE_APPLICATION,
};

static SDL_Keymod modificadores(void)
{
    SDL_Keymod m = 0;
    if (teclas[SDL_SCANCODE_LSHIFT]) m |= SDL_KMOD_LSHIFT;
    if (teclas[SDL_SCANCODE_RSHIFT]) m |= SDL_KMOD_RSHIFT;
    if (teclas[SDL_SCANCODE_LCTRL]) m |= SDL_KMOD_LCTRL;
    if (teclas[SDL_SCANCODE_RCTRL]) m |= SDL_KMOD_RCTRL;
    if (teclas[SDL_SCANCODE_LALT]) m |= SDL_KMOD_LALT;
    if (teclas[SDL_SCANCODE_RALT]) m |= SDL_KMOD_RALT;
    if (teclas[SDL_SCANCODE_LGUI]) m |= SDL_KMOD_LGUI;
    if (teclas[SDL_SCANCODE_RGUI]) m |= SDL_KMOD_RGUI;
    return m;
}

bool SDL_Init(SDL_InitFlags f)
{
    (void)f;
    if (!iniciado) iniciado = dash_ui_app_begin && dash_ui_canvas && dash_ui_app_begin("Dash", "Dash") ? 1 : -1;
    return iniciado > 0;
}

bool SDL_InitSubSystem(SDL_InitFlags f)
{
    if (f & SDL_INIT_AUDIO) return dash_sonido_abrir != NULL;
    return SDL_Init(f);
}

/* El sonido: una corriente, la del servicio de sonido de DashOS (kit-c, dash_sonido_*). Su hilo pide las muestras a la
   función de quien la abrió, con el cerrojo de la corriente cogido (SDL_LockAudioStream), como SDL3. */
struct SDL_AudioStream {
    SDL_AudioStreamCallback rellenar;
    void *dato;
    volatile int cerrojo;
    int marcha;
};
static SDL_AudioStream corriente_unica;

static void cerrar_cerrojo(SDL_AudioStream *s)
{
    while (__atomic_test_and_set(&s->cerrojo, __ATOMIC_ACQUIRE))
        while (s->cerrojo) {
#if defined(__x86_64__)
            __builtin_ia32_pause();
#elif defined(__aarch64__)
            __asm__ volatile("yield");
#endif
        }
}

static void abrir_cerrojo(SDL_AudioStream *s)
{
    __atomic_clear(&s->cerrojo, __ATOMIC_RELEASE);
}

static void pedir_muestras(void *dato, int32_t bytes)
{
    SDL_AudioStream *s = dato;
    if (!s->marcha || !s->rellenar) return;
    cerrar_cerrojo(s);
    s->rellenar(s->dato, s, bytes, bytes);
    abrir_cerrojo(s);
}

SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID d, const SDL_AudioSpec *spec, SDL_AudioStreamCallback f, void *dato)
{
    SDL_AudioStream *s = &corriente_unica;
    (void)d;
    if (!spec || spec->format != SDL_AUDIO_S16 || !dash_sonido_abrir || s->rellenar) return NULL;
    s->rellenar = f;
    s->dato = dato;
    s->marcha = 0;
    if (!dash_sonido_abrir(spec->channels, spec->freq, pedir_muestras, s)) {
        s->rellenar = NULL;
        return NULL;
    }
    return s;
}

bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *s)
{
    if (s) s->marcha = 1;
    return s != NULL;
}

bool SDL_PutAudioStreamData(SDL_AudioStream *s, const void *b, int n)
{
    return s && dash_sonido_escribir && dash_sonido_escribir(b, n) == n;
}

bool SDL_LockAudioStream(SDL_AudioStream *s)
{
    if (s) cerrar_cerrojo(s);
    return s != NULL;
}

bool SDL_UnlockAudioStream(SDL_AudioStream *s)
{
    if (s) abrir_cerrojo(s);
    return s != NULL;
}

void SDL_DestroyAudioStream(SDL_AudioStream *s)
{
    if (!s) return;
    cerrar_cerrojo(s);
    s->marcha = 0;
    s->rellenar = NULL;
    abrir_cerrojo(s);
    if (dash_sonido_cerrar) dash_sonido_cerrar();
}

const char *SDL_GetCurrentVideoDriver(void) { return iniciado > 0 ? "dashos" : NULL; }

bool SDL_PushEvent(SDL_Event *e)
{
    if (cola_n == (int)(sizeof cola / sizeof cola[0])) return false;
    cola[cola_n++] = *e;
    return true;
}

static bool de_cola(SDL_Event *e)
{
    if (!cola_n) return false;
    *e = cola[0];
    memmove(cola, cola + 1, sizeof(SDL_Event) * (size_t)--cola_n);
    return true;
}

/* el puntero, en otro sitio de la zona: dónde y cuánto se ha movido (nada al entrar, que no se sabe de dónde viene) */
static void mover(SDL_Window *v, SDL_Event *e, int botones)
{
    int x = dash_ui_canvas_info(v->zona, 3), y = dash_ui_canvas_info(v->zona, 4);
    e->type = SDL_EVENT_MOUSE_MOTION;
    e->motion.state = (uint32_t)botones;
    e->motion.x = (float)x;
    e->motion.y = (float)y;
    if (v->con_r) {
        e->motion.xrel = (float)(x - v->rx);
        e->motion.yrel = (float)(y - v->ry);
    }
    v->rx = x;
    v->ry = y;
    v->con_r = dash_ui_canvas_info(v->zona, 5) != 0;
}

/* el evento de kit-c `id` como uno de SDL; false si no es de una ventana nuestra o no dice nada */
static bool traducir(int32_t id, SDL_Event *e)
{
    SDL_Window *v;
    int32_t z, que, k = (id - EV0) / 4, clase = (id - EV0) % 4;
    if (id < EV0 || k >= MAX_VENTANAS || !(v = ventanas[k])) return false;
    z = v->zona;
    memset(e, 0, sizeof *e);
    e->window.windowID = (SDL_WindowID)(k + 1);
    switch (clase) {
    case 0:                                         /* ratón o tecla en la zona */
        que = dash_ui_canvas_info(z, 0);
        if (que == 5) {
            int c = dash_ui_canvas_info(z, 8), down = dash_ui_canvas_info(z, 9) != 0;
            SDL_Scancode sc = c > 0 && c < 128 ? (SDL_Scancode)de_linux[c] : SDL_SCANCODE_UNKNOWN;
            if (sc == SDL_SCANCODE_UNKNOWN) return false;
            e->type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            e->key.scancode = sc;
            e->key.down = down;
            e->key.repeat = down && teclas[sc];
            e->key.raw = (uint16_t)c;
            teclas[sc] = down;
            e->key.mod = modificadores();
            if (dash_ui_canvas_info(z, 11) & 16) e->key.mod |= SDL_KMOD_CAPS;
            e->key.key = SDL_GetKeyFromScancode(sc, e->key.mod, false);
            return true;
        }
        if (que == 1 || que == 2) {                 /* el botón, en crudo (info 14: 1 izquierdo, 2 derecho, 3 medio) */
            static const uint8_t de_kit[4] = { 1, 1, 3, 2 };
            int k = dash_ui_canvas_info(z, 14), b = de_kit[k >= 0 && k < 4 ? k : 0];
            e->type = que == 1 ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            e->button.button = (uint8_t)b;
            e->button.down = que == 1;
            e->button.clicks = 1;
            e->button.x = (float)dash_ui_canvas_info(z, 1);
            e->button.y = (float)dash_ui_canvas_info(z, 2);
            if (que == 1) v->boton |= 1 << (b - 1); else v->boton &= ~(1 << (b - 1));
            return true;
        }
        if (que == 3) {                             /* arrastrar: moverse con el botón pulsado */
            mover(v, e, 1);
            return true;
        }
        if (que == 4) {
            e->type = SDL_EVENT_MOUSE_WHEEL;
            e->wheel.y = (float)dash_ui_canvas_info(z, 7);
            e->wheel.x = 0;
            return true;
        }
        return false;
    case 1:                                         /* el puntero se mueve encima */
        mover(v, e, v->boton);
        return true;
    case 2:                                         /* hay que pintarla (al verse y con cada tamaño) */
        e->type = SDL_EVENT_WINDOW_EXPOSED;
        return true;
    default:
        e->type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        return true;
    }
}

bool SDL_PollEvent(SDL_Event *e)
{
    int32_t id;
    if (de_cola(e)) return true;
    if (iniciado <= 0) return false;
    while ((id = dash_ui_poll_event()) > 0)
        if (traducir(id, e)) return true;
    return false;
}

bool SDL_WaitEventTimeout(SDL_Event *e, int32_t ms)
{
    int32_t id;
    if (SDL_PollEvent(e)) return true;
    if (iniciado <= 0 || ms <= 0) return false;
    dash_ui_timer(ms, EV_RELOJ);
    for (;;) {
        id = dash_ui_wait_event();
        if (id == EV_RELOJ || id < 0) return false;
        if (traducir(id, e)) break;
    }
    dash_ui_timer(0, 0);
    return true;
}

const bool *SDL_GetKeyboardState(int *n)
{
    if (n) *n = SDL_SCANCODE_COUNT;
    return teclas;
}

/* la tecla con su letra (un teclado de EE. UU., como el keymap de serie del Amiga), con Mayúsculas si va */
SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode s, SDL_Keymod m, bool e)
{
    static const char normal[] = "1234567890\r\x1b\b\t -=[]\\#;'`,./", may[] = "!@#$%^&*()\r\x1b\b\t _+{}|~:\"~<>?";
    int shift = (m & SDL_KMOD_SHIFT) != 0;
    (void)e;
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z)
        return (SDL_Keycode)((shift != ((m & SDL_KMOD_CAPS) != 0) ? 'A' : 'a') + (s - SDL_SCANCODE_A));
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_SLASH) return (SDL_Keycode)(unsigned char)(shift ? may : normal)[s - SDL_SCANCODE_1];
    if (s == SDL_SCANCODE_DELETE) return 0x7F;
    return s ? (SDL_Keycode)s | 0x40000000u : 0;
}

SDL_DisplayID SDL_GetPrimaryDisplay(void) { return 1; }
const SDL_DisplayMode *SDL_GetCurrentDisplayMode(SDL_DisplayID d) { (void)d; return NULL; }
bool SDL_GetDisplayUsableBounds(SDL_DisplayID d, SDL_Rect *r) { (void)d; (void)r; return false; }
char *SDL_GetClipboardText(void) { return NULL; }
bool SDL_SetClipboardText(const char *t) { (void)t; return false; }
void SDL_free(void *p) { free(p); }

SDL_Window *SDL_CreateWindow(const char *t, int w, int h, SDL_WindowFlags f)
{
    SDL_Window *v;
    int k, base;
    if (iniciado <= 0) return NULL;
    for (k = 0; k < MAX_VENTANAS && ventanas[k]; k++) {}
    if (k == MAX_VENTANAS || !(v = calloc(1, sizeof *v))) return NULL;
    base = EV0 + 4 * k;
    v->k = k;
    v->flags = f;
    v->ventana = dash_ui_window_begin(t ? t : "", base);
    v->zona = v->ventana ? dash_ui_canvas(w > 0 ? w : 1, h > 0 ? h : 1) : 0;
    if (v->zona) {
        dash_ui_canvas_take_tab(v->zona, 1);
        if (dash_ui_canvas_raw) dash_ui_canvas_raw(v->zona, 1);   /* cada tecla al soltarla, cada botón; sin márgenes */
        dash_ui_on(v->zona, 4, base);
        dash_ui_on(v->zona, 5, base + 1);
        dash_ui_on(v->zona, 6, base + 2);
    }
    if (v->ventana) {
        dash_ui_on(v->ventana, 2, base + 3);
        dash_ui_window_end();
    }
    if (!v->zona) {
        if (v->ventana) dash_ui_window_close(v->ventana);
        free(v);
        return NULL;
    }
    ventanas[k] = v;
    if (!(f & SDL_WINDOW_HIDDEN)) SDL_ShowWindow(v);
    return v;
}

void SDL_DestroyWindow(SDL_Window *w)
{
    if (!w) return;
    if (w->abierta) dash_ui_window_close(w->ventana);
    ventanas[w->k] = NULL;
    free(w);
}

SDL_WindowID SDL_GetWindowID(SDL_Window *w) { return w ? (SDL_WindowID)(w->k + 1) : 0; }
SDL_WindowFlags SDL_GetWindowFlags(SDL_Window *w) { return w ? w->flags : 0; }
SDL_PropertiesID SDL_GetWindowProperties(SDL_Window *w) { (void)w; return 0; }
void *SDL_GetPointerProperty(SDL_PropertiesID p, const char *n, void *d) { (void)p; (void)n; return d; }
float SDL_GetWindowDisplayScale(SDL_Window *w) { (void)w; return 1.0f; }
bool SDL_SetWindowTitle(SDL_Window *w, const char *t) { (void)w; (void)t; return false; }
bool SDL_SetWindowSize(SDL_Window *w, int a, int b) { (void)w; (void)a; (void)b; return false; }
bool SDL_SetWindowMinimumSize(SDL_Window *w, int a, int b) { (void)w; (void)a; (void)b; return false; }
bool SDL_SetWindowPosition(SDL_Window *w, int a, int b) { (void)w; (void)a; (void)b; return false; }

/* (kit-c no tiene pantalla completa: se apunta, para que Alt+Intro vaya y vuelva) */
bool SDL_SetWindowFullscreen(SDL_Window *w, bool si)
{
    if (!w) return false;
    w->flags = si ? w->flags | SDL_WINDOW_FULLSCREEN : w->flags & ~(SDL_WindowFlags)SDL_WINDOW_FULLSCREEN;
    return true;
}

bool SDL_ShowWindow(SDL_Window *w)
{
    if (!w) return false;
    if (!w->abierta) w->abierta = dash_ui_window_open(w->ventana) != 0;
    w->flags &= ~(SDL_WindowFlags)SDL_WINDOW_HIDDEN;
    return w->abierta;
}

bool SDL_RaiseWindow(SDL_Window *w) { return w && w->abierta; }

SDL_Renderer *SDL_CreateRenderer(SDL_Window *w, const char *n)
{
    SDL_Renderer *r;
    (void)n;
    if (!w || !(r = calloc(1, sizeof *r))) return NULL;
    r->w = w;
    return r;
}

void SDL_DestroyRenderer(SDL_Renderer *r) { free(r); }

bool SDL_SetRenderDrawColor(SDL_Renderer *r, uint8_t cr, uint8_t g, uint8_t b, uint8_t a)
{
    (void)a;
    if (!r) return false;
    r->color = (uint32_t)cr << 16 | (uint32_t)g << 8 | b;
    return true;
}

bool SDL_RenderClear(SDL_Renderer *r)
{
    int32_t w = 0, h = 0, i;
    uint32_t *px;
    if (!r || !(px = dash_ui_canvas_pixels(r->w->zona, &w, &h))) return false;
    for (i = 0; i < w * h; i++) px[i] = 0xFF000000u | r->color;
    return true;
}

bool SDL_RenderPresent(SDL_Renderer *r)
{
    if (!r) return false;
    dash_ui_canvas_show(r->w->zona);
    return true;
}

bool SDL_GetRenderOutputSize(SDL_Renderer *r, int *w, int *h)
{
    int32_t a = 0, b = 0;
    if (!r || !dash_ui_canvas_pixels(r->w->zona, &a, &b)) return false;
    if (w) *w = a;
    if (h) *h = b;
    return true;
}

bool SDL_SetRenderLogicalPresentation(SDL_Renderer *r, int w, int h, int modo)
{
    if (!r) return false;
    r->lw = w;
    r->lh = h;
    r->modo = modo;
    return true;
}

/* la textura entera en la zona: estirada, o con la presentación lógica, centrada (a escala entera o con bandas) */
bool SDL_RenderTexture(SDL_Renderer *r, SDL_Texture *t, const void *a, const void *b)
{
    int32_t zw = 0, zh = 0, x, y, dx, dy, dw, dh;
    uint32_t *px;
    (void)a;
    (void)b;
    if (!r || !t || !(px = dash_ui_canvas_pixels(r->w->zona, &zw, &zh)) || zw <= 0 || zh <= 0) return false;
    dx = 0, dy = 0, dw = zw, dh = zh;
    if (r->modo && r->lw > 0 && r->lh > 0 && r->modo != SDL_LOGICAL_PRESENTATION_STRETCH) {
        int k = zw / r->lw < zh / r->lh ? zw / r->lw : zh / r->lh;
        if (r->modo == SDL_LOGICAL_PRESENTATION_INTEGER_SCALE && k >= 1) {
            dw = r->lw * k;
            dh = r->lh * k;
        } else if ((long long)zw * r->lh <= (long long)zh * r->lw) {
            dw = zw;
            dh = (int32_t)((long long)zw * r->lh / r->lw);
        } else {
            dh = zh;
            dw = (int32_t)((long long)zh * r->lw / r->lh);
        }
        dx = (zw - dw) / 2;
        dy = (zh - dh) / 2;
    }
    r->dx = dx, r->dy = dy, r->dw = dw, r->dh = dh;
    if (dw <= 0 || dh <= 0) return false;
    for (y = 0; y < dh; y++) {
        const uint32_t *s = t->px + (size_t)(y * t->h / dh) * (size_t)t->w;
        uint32_t *d = px + (size_t)(y + dy) * (size_t)zw + dx;
        if (dw == t->w) {
            for (x = 0; x < dw; x++) d[x] = 0xFF000000u | s[x];
        } else {
            for (x = 0; x < dw; x++) d[x] = 0xFF000000u | s[x * t->w / dw];
        }
    }
    return true;
}

/* el ratón, de la zona a las coordenadas de la presentación lógica (las de la textura) */
bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer *r, SDL_Event *e)
{
    float *x, *y;
    if (!r || !r->lw || !r->lh || r->dw <= 0 || r->dh <= 0) return false;
    if (e->type == SDL_EVENT_MOUSE_MOTION) x = &e->motion.x, y = &e->motion.y;
    else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP) x = &e->button.x, y = &e->button.y;
    else return false;
    *x = (*x - (float)r->dx) * (float)r->lw / (float)r->dw;
    *y = (*y - (float)r->dy) * (float)r->lh / (float)r->dh;
    return true;
}

SDL_Texture *SDL_CreateTexture(SDL_Renderer *r, uint32_t f, int a, int w, int h)
{
    SDL_Texture *t;
    (void)r;
    (void)f;
    (void)a;
    if (w <= 0 || h <= 0 || !(t = calloc(1, sizeof *t))) return NULL;
    if (!(t->px = calloc((size_t)w * (size_t)h, sizeof(uint32_t)))) {
        free(t);
        return NULL;
    }
    t->w = w;
    t->h = h;
    return t;
}

void SDL_DestroyTexture(SDL_Texture *t)
{
    if (!t) return;
    free(t->px);
    free(t);
}

bool SDL_UpdateTexture(SDL_Texture *t, const void *r, const void *p, int n)
{
    int y;
    (void)r;
    if (!t || !p) return false;
    for (y = 0; y < t->h; y++) memcpy(t->px + (size_t)y * (size_t)t->w, (const uint8_t *)p + (size_t)y * (size_t)n, sizeof(uint32_t) * (size_t)t->w);
    return true;
}

bool SDL_LockTexture(SDL_Texture *t, const void *r, void **px, int *paso)
{
    (void)r;
    if (!t) return false;
    *px = t->px;
    *paso = t->w * 4;
    return true;
}

void SDL_UnlockTexture(SDL_Texture *t) { (void)t; }
bool SDL_SetTextureScaleMode(SDL_Texture *t, int m) { (void)t; (void)m; return t != NULL; }
