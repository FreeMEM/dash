/* Dash en un escritorio (Dash 3.0, fase E5; docs/DASH3_LOOP.md): los builtins gl_* sobre el OpenGL del sistema.

   En el Amiga van a minigl.library (compiler/codegen.py, GL_RUNTIME), que imita OpenGL 1.x. Aquí se llama al OpenGL
   de verdad: gl_open abre una ventana de SDL3 con un contexto de compatibilidad (el OpenGL 1.x de siempre: glBegin,
   matrices, luces fijas), y cada gl_* llama a la función que le toca. Lo que hace es lo mismo que en el Amiga:
   gl_open deja la vista entera, una perspectiva de 60 grados (zn 0,5, zf 100), la matriz de modelo en uso, colores
   suavizados, doble búfer, un búfer Z de 16 bits (o más) y la espera al refresco; gl_read_pixel cuenta y desde
   arriba; gluPerspective y gluLookAt se hacen aquí (no hay GLU). Las texturas se suben tal cual (el OpenGL de un PC
   no pide potencias de dos ni el tope de 256 de MiniGL).

   Diferencias con el Amiga:
   - sin OpenGL (SDL no arranca, el vídeo no lo tiene: SDL_VIDEO_DRIVER=dummy, o falla el contexto) gl_open da
     false y todo lo demás no hace nada, como en un Amiga sin minigl.library;
   - gl_open_screen abre una ventana como gl_open (no cambia el modo de la pantalla del PC);
   - el programa no ve los eventos de la ventana de 3D por otro lado; gl_swap, gl_closed y gl_key los recogen (los
     de otras ventanas, las de amiga_gui.c, se quedan en la cola de SDL).

   Las funciones de OpenGL se piden a SDL (SDL_GL_GetProcAddress): no se enlaza con libGL ni con opengl32, y vale lo
   mismo en Linux (GLX o EGL), Windows y macOS.

   Para las pruebas, sin pantalla: SDL_VIDEO_DRIVER=offscreen (EGL de Mesa; sin tarjeta, llvmpipe). Y como en
   amiga_gui.c, DASH_SHOT=fichero.png guarda en PNG lo dibujado: el último gl_swap antes de gl_close o, con
   DASH_SHOT_MS=n, el primer gl_swap pasados n ms desde gl_open. */
#include <SDL3/SDL.h>
#include "../dialogo_sdl.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "amiga_gl.h"

#pragma comment(lib, "SDL3")

#ifndef APIENTRY
#define APIENTRY
#endif

/* ---------------------------------------------------------------------------------------------------------------
   las funciones de OpenGL que se usan, pedidas a SDL al crear el primer contexto */
#define GL_FUNCIONES(X) \
    X(void, Begin, (GLenum)) \
    X(void, End, (void)) \
    X(void, Vertex3f, (GLfloat, GLfloat, GLfloat)) \
    X(void, Vertex4f, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, Color4f, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, Normal3f, (GLfloat, GLfloat, GLfloat)) \
    X(void, TexCoord2f, (GLfloat, GLfloat)) \
    X(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, Clear, (GLbitfield)) \
    X(void, DepthFunc, (GLenum)) \
    X(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, Scissor, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, BlendFunc, (GLenum, GLenum)) \
    X(void, ShadeModel, (GLenum)) \
    X(void, CullFace, (GLenum)) \
    X(void, MatrixMode, (GLenum)) \
    X(void, LoadIdentity, (void)) \
    X(void, PushMatrix, (void)) \
    X(void, PopMatrix, (void)) \
    X(void, Translatef, (GLfloat, GLfloat, GLfloat)) \
    X(void, Rotatef, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, Scalef, (GLfloat, GLfloat, GLfloat)) \
    X(void, MultMatrixf, (const GLfloat *)) \
    X(void, Ortho, (GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble)) \
    X(void, Enable, (GLenum)) \
    X(void, Disable, (GLenum)) \
    X(void, EnableClientState, (GLenum)) \
    X(void, DisableClientState, (GLenum)) \
    X(void, VertexPointer, (GLint, GLenum, GLsizei, const void *)) \
    X(void, ColorPointer, (GLint, GLenum, GLsizei, const void *)) \
    X(void, DrawArrays, (GLenum, GLint, GLsizei)) \
    X(void, DrawElements, (GLenum, GLsizei, GLenum, const void *)) \
    X(void, GenTextures, (GLsizei, GLuint *)) \
    X(void, BindTexture, (GLenum, GLuint)) \
    X(void, DeleteTextures, (GLsizei, const GLuint *)) \
    X(void, TexParameteri, (GLenum, GLenum, GLint)) \
    X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, PixelStorei, (GLenum, GLint)) \
    X(void, Lightfv, (GLenum, GLenum, const GLfloat *)) \
    X(void, LightModelfv, (GLenum, const GLfloat *)) \
    X(void, ColorMaterial, (GLenum, GLenum)) \
    X(void, Fogi, (GLenum, GLint)) \
    X(void, Fogf, (GLenum, GLfloat)) \
    X(void, Fogfv, (GLenum, const GLfloat *)) \
    X(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)) \
    X(GLenum, GetError, (void))

#define GL_PUNTERO(ret, nombre, args) static ret (APIENTRY *gl_##nombre) args;
GL_FUNCIONES(GL_PUNTERO)

static int cargar_funciones(void)
{
#define GL_CARGAR(ret, nombre, args) \
    if (!(*(SDL_FunctionPointer *)&gl_##nombre = SDL_GL_GetProcAddress("gl" #nombre))) return 0;
    GL_FUNCIONES(GL_CARGAR)
    return 1;
}

/* ---------------------------------------------------------------------------------------------------------------
   estado */
static int sdl_iniciado = 0;       /* SDL_InitSubSystem(SDL_INIT_VIDEO) hecho (se deshace al acabar) */
static SDL_Window *ventana = NULL;
static SDL_GLContext ctx = NULL;   /* NULL: sin gl_open, cada gl_* no hace nada */
static SDL_WindowID ventana_id = 0;
static int ancho = 0, alto = 0;
static int cerrada = 0;            /* se pidió cerrar la ventana */
static int pantalla = 0;           /* gl_open_screen: a pantalla completa, con el ratón atrapado */
static int vx = 0, vy = 0;         /* la imagen de ancho x alto en la ventana: su esquina y su escala (a pantalla */
static float vesc = 1.0f;          /* completa, lo más grande que quepa con su forma, centrada, con bandas negras) */
/* gl_side_open: los monitores de los lados, una ventana a pantalla completa en cada uno (0 izquierda, 1 derecha), con el
   mismo contexto; gl_side elige en cuál se dibuja (lado: -1, 1, o 0 la principal) */
static SDL_Window *lados[2] = {NULL, NULL};
static SDL_WindowID lados_id[2] = {0, 0};
static int lado = 0;
static int lvx[3], lvy[3];          /* la imagen en cada ventana (0 la principal, 1 izquierda, 2 derecha) */
static float lesc[3] = {1.0f, 1.0f, 1.0f};
static int vsync_on = 1;
static int32_t teclas[16];
static int n_teclas = 0;
static Uint64 t_abierta = 0;

static const char *foto = NULL;    /* DASH_SHOT */
static long foto_ms = -1;          /* DASH_SHOT_MS */
static int foto_hecha = 0;
static unsigned char *foto_px = NULL;   /* lo último que se enseñó (RGBA, de abajo arriba como lo da OpenGL) */

/* ---------------------------------------------------------------------------------------------------------------
   la foto (DASH_SHOT) */
static void foto_leer(void)
{
    if (!foto_px && !(foto_px = malloc((size_t)ancho * (size_t)alto * 4))) return;
    gl_PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl_ReadPixels(0, 0, ancho, alto, GL_RGBA, GL_UNSIGNED_BYTE, foto_px);
}

static void foto_guardar(void)
{
    unsigned char *px;
    SDL_Surface *s;
    int y;
    if (!foto_px || foto_hecha) return;
    foto_hecha = 1;
    if (!(px = malloc((size_t)ancho * (size_t)alto * 4))) return;
    for (y = 0; y < alto; y++)            /* (de arriba abajo) */
        memcpy(px + (size_t)y * ancho * 4, foto_px + (size_t)(alto - 1 - y) * ancho * 4, (size_t)ancho * 4);
    if ((s = SDL_CreateSurfaceFrom(ancho, alto, SDL_PIXELFORMAT_RGBA32, px, ancho * 4))) {
        SDL_SavePNG(s, foto);
        SDL_DestroySurface(s);
    }
    free(px);
}

/* ---------------------------------------------------------------------------------------------------------------
   eventos: los de la ventana de 3D se quitan de la cola de SDL; los demás se quedan (amiga_gui.c, si hay ventanas
   del Amiga a la vez) */
static void tecla(int32_t c)
{
    if (n_teclas < 16) teclas[n_teclas++] = c;
}

/* lo que leen los registros del chipset imitados (key_down, los botones, mouse_dx: amiga_gui.c, que lo pone si está;
   si no, nada) con los eventos de la ventana de 3D, que no llegan allí; esc pasa del movimiento en la ventana al de la
   imagen */
__attribute__((weak)) void dash_gui_entrada_gl(const SDL_Event *e, float esc) { (void)e; (void)esc; }

/* La imagen en la ventana: a su tamaño (una ventana) o, a pantalla completa, escalada con su forma y centrada; las
   bandas, negras (los dos búferes), y Scissor para que gl_clear no las pinte */
static void vista(void)
{
    int pw = ancho, ph = alto;
    if (pantalla) SDL_GetWindowSizeInPixels(ventana, &pw, &ph);
    vesc = (float)pw / (float)ancho < (float)ph / (float)alto ? (float)pw / (float)ancho : (float)ph / (float)alto;
    if (vesc <= 0.0f) vesc = 1.0f;
    vx = (pw - (int)(ancho * vesc)) / 2;
    vy = (ph - (int)(alto * vesc)) / 2;
    if (!pantalla) return;
    gl_Disable(GL_SCISSOR_TEST);
    gl_ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    gl_Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    SDL_GL_SwapWindow(ventana);
    gl_Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    gl_Viewport(vx, vy, (int)(ancho * vesc), (int)(alto * vesc));
    gl_Scissor(vx, vy, (int)(ancho * vesc), (int)(alto * vesc));
    gl_Enable(GL_SCISSOR_TEST);
}

/* La escala de la ventana de 3D (de su movimiento al de la imagen) si id es ella; 0 si no (amiga_gui.c la mira) */
float dash_gl_de(SDL_WindowID id)
{
    int ww = ancho, wh = alto;
    float k;
    if (!ventana || id != ventana_id) return 0.0f;
    SDL_GetWindowSize(ventana, &ww, &wh);
    k = (float)ww / (float)ancho < (float)wh / (float)alto ? (float)ww / (float)ancho : (float)wh / (float)alto;
    return k > 0.0f ? 1.0f / k : 1.0f;
}

static bool SDLCALL filtro(void *datos, SDL_Event *e)
{
    (void)datos;
    if (lados[0] || lados[1]) {
        SDL_WindowID w = 0;
        if (e->type >= SDL_EVENT_WINDOW_FIRST && e->type <= SDL_EVENT_WINDOW_LAST) w = e->window.windowID;
        else if (e->type >= SDL_EVENT_MOUSE_MOTION && e->type <= SDL_EVENT_MOUSE_WHEEL) w = e->motion.windowID;
        else if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) w = e->key.windowID;
        if (w && (w == lados_id[0] || w == lados_id[1])) {
            int i = w == lados_id[0] ? 0 : 1;
            if (e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                int pw = 0, ph = 0;
                SDL_GetWindowSizeInPixels(lados[i], &pw, &ph);
                lesc[i + 1] = (float)pw / (float)ancho < (float)ph / (float)alto ? (float)pw / (float)ancho : (float)ph / (float)alto;
                if (lesc[i + 1] <= 0.0f) lesc[i + 1] = 1.0f;
                lvx[i + 1] = (pw - (int)(ancho * lesc[i + 1])) / 2;
                lvy[i + 1] = (ph - (int)(alto * lesc[i + 1])) / 2;
            }
            return false;
        }
    }
    if (ventana && ((e->type >= SDL_EVENT_MOUSE_MOTION && e->type <= SDL_EVENT_MOUSE_WHEEL && e->motion.windowID == ventana_id) ||
                    ((e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) && e->key.windowID == ventana_id))) {
        dash_gui_entrada_gl(e, dash_gl_de(ventana_id));
    }
    if (pantalla && e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && e->window.windowID == ventana_id) {
        vista();
        return false;
    }
    switch (e->type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (e->window.windowID != ventana_id) return true;
        cerrada = 1;
        return false;
    case SDL_EVENT_KEY_DOWN:              /* (las que no dan texto, con su código como VANILLAKEY) */
        if (e->key.windowID != ventana_id) return true;
        switch (e->key.key) {
        case SDLK_RETURN: case SDLK_KP_ENTER: tecla(13); break;
        case SDLK_ESCAPE: tecla(27); break;
        case SDLK_BACKSPACE: tecla(8); break;
        case SDLK_TAB: tecla(9); break;
        case SDLK_DELETE: tecla(127); break;
        default:
            if ((e->key.mod & SDL_KMOD_CTRL) && e->key.key >= 'a' && e->key.key <= 'z') tecla((int32_t)(e->key.key - 'a' + 1));
        }
        return false;
    case SDL_EVENT_TEXT_INPUT: {          /* (lo que se escribe: cada carácter, su código Unicode) */
        const unsigned char *p = (const unsigned char *)e->text.text;
        if (e->text.windowID != ventana_id) return true;
        while (p && *p) {
            int32_t c = *p++;
            int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
            if (n) c &= 0x3F >> n;
            while (n-- && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 0x3F);
            tecla(c);
        }
        return false;
    }
    default:
        if (e->type >= SDL_EVENT_WINDOW_FIRST && e->type <= SDL_EVENT_WINDOW_LAST)
            return e->window.windowID != ventana_id;
        if (e->type == SDL_EVENT_KEY_UP) return e->key.windowID != ventana_id;
        if (e->type >= SDL_EVENT_MOUSE_MOTION && e->type <= SDL_EVENT_MOUSE_WHEEL)
            return e->motion.windowID != ventana_id;
        return true;
    }
}

static void recoger(void)
{
    if (!ventana) return;
    SDL_PumpEvents();
    SDL_FilterEvents(filtro, NULL);
}

/* ---------------------------------------------------------------------------------------------------------------
   abrir y cerrar */
static void cerrar(void)
{
    if (!ctx) return;
    if (foto && !foto_hecha) {
        if (!foto_px) foto_leer();        /* (sin gl_swap: lo que haya dibujado) */
        foto_guardar();
    }
    free(foto_px);
    foto_px = NULL;
    {
        int i;
        for (i = 0; i < 2; i++) if (lados[i]) { SDL_DestroyWindow(lados[i]); lados[i] = NULL; lados_id[i] = 0; }
        lado = 0;
    }
    SDL_GL_DestroyContext(ctx);
    ctx = NULL;
    SDL_DestroyWindow(ventana);
    ventana = NULL;
    ventana_id = 0;
}

void _dash_gl_close(void) { cerrar(); }

void _dash_gl_cleanup(void)
{
    cerrar();
    if (sdl_iniciado) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        sdl_iniciado = 0;
    }
}

static int16_t abrir(int32_t w, int32_t h, int propia)
{
    static int funciones = 0;
    const char *e;
    int muestras;
    int profundidad;
    cerrar();
    if (w <= 0 || h <= 0) return 0;
    if (!sdl_iniciado) {
        /* (SDL 3 elige X11 antes que Wayland si el compositor no tiene wp_fifo, como niri; por XWayland la pantalla completa
           se quedaba en una ventana en mosaico: Wayland primero, salvo que SDL_VIDEO_DRIVER diga otra cosa) */
        if (getenv("WAYLAND_DISPLAY") && !getenv("SDL_VIDEO_DRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
        /* (sin los manejadores de SIGTERM y SIGINT de SDL, que se los quedaban: los de amiga_gui.c, o los de siempre) */
        SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return 0;
        sdl_iniciado = 1;
    }
    /* (con la tarjeta, los bordes suavizados: 4 muestras por pixel, o DASH_GL_MSAA=n, 0 sin; si no se puede, sin) */
    muestras = (e = getenv("DASH_GL_MSAA")) ? atoi(e) : 4;
    profundidad = 24;
    for (;;) {
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        /* (24 bits de profundidad: con 16, de lejos (la camara del dron de Titan Kaizark, a 200 m) muchas cosas
           quedaban a la misma y las paredes de detras asomaban por los tejados; si no hay, 16) */
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, profundidad);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        if (muestras > 0) {
            SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
            SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, muestras);
        }
        pantalla = propia;
        if (!(ventana = SDL_CreateWindow("Dash", w, h, SDL_WINDOW_OPENGL | (propia ? SDL_WINDOW_RESIZABLE : 0)))) {
            if (profundidad > 16) { profundidad = 16; continue; }
            if (muestras > 0) { muestras = 0; continue; }
            return 0;
        }
        if (!(ctx = SDL_GL_CreateContext(ventana)) || !SDL_GL_MakeCurrent(ventana, ctx) ||
            (!funciones && !(funciones = cargar_funciones()))) {
            if (ctx) SDL_GL_DestroyContext(ctx);
            ctx = NULL;
            SDL_DestroyWindow(ventana);
            ventana = NULL;
            if (profundidad > 16) { profundidad = 16; continue; }
            if (muestras > 0) { muestras = 0; continue; }
            return 0;
        }
        break;
    }
    if (muestras > 0) gl_Enable(0x809D);  /* (GL_MULTISAMPLE) */
    /* (a igual profundidad gana lo ultimo: todo va de lejos a cerca, asi que lo de delante; con GL_LESS ganaba lo de
       detras) */
    gl_DepthFunc(0x0203);  /* (GL_LEQUAL) */
    ventana_id = SDL_GetWindowID(ventana);
    ancho = w;
    alto = h;
    cerrada = 0;
    n_teclas = 0;
    SDL_StartTextInput(ventana);
    /* (gl_vsync: la espera al refresco, puesta; DASH_GL_VSYNC=0 la quita, para medir) */
    SDL_GL_SetSwapInterval(getenv("DASH_GL_VSYNC") && !strcmp(getenv("DASH_GL_VSYNC"), "0") ? 0 : 1);
    gl_Viewport(0, 0, w, h);
    gl_MatrixMode(GL_PROJECTION);
    gl_LoadIdentity();
    _dash_gl_perspective(60.0f, (float)w / (float)h, 0.5f, 100.0f);
    gl_MatrixMode(GL_MODELVIEW);
    gl_LoadIdentity();
    gl_ShadeModel(GL_SMOOTH);
    gl_ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    gl_Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    SDL_GL_SwapWindow(ventana);
    gl_Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (propia) {
        /* (ya enseñada: el gestor la pone en el monitor en el que se trabaja y la pantalla completa va a ese; niri,
           además, no hace caso de la que se pide antes) y el ratón, atrapado: mouse_dx */
        SDL_SyncWindow(ventana);
        SDL_SetWindowFullscreen(ventana, true);
        SDL_SyncWindow(ventana);
        SDL_SetWindowRelativeMouseMode(ventana, true);
    }
    vista();
    gl_GetError();
    foto = getenv("DASH_SHOT");
    if (foto && !*foto) foto = NULL;
    foto_ms = (e = getenv("DASH_SHOT_MS")) && *e ? strtol(e, NULL, 10) : -1;
    t_abierta = SDL_GetTicks();
    return 1;
}

int16_t _dash_gl_open(int32_t w, int32_t h) { return abrir(w, h, 0); }
/* (en el Amiga, una pantalla propia; aquí, la ventana a pantalla completa, salvo DASH_SCREEN_WINDOW=1, como las
   pantallas de amiga_gui.c) */
int16_t _dash_gl_open_screen(int32_t w, int32_t h)
{
    const char *e = getenv("DASH_SCREEN_WINDOW");
    return abrir(w, h, !(e && *e && strcmp(e, "0")));
}

/* Dibujar en la ventana de un lado (-1 izquierda, 1 derecha) o en la principal (0): su contexto y su imagen
   (Viewport y Scissor) */
static void poner_lado(int l)
{
    int i = l < 0 ? 1 : l > 0 ? 2 : 0;
    SDL_Window *w = i ? lados[i - 1] : ventana;
    if (!ctx || !w) return;
    if (i == 0) { lvx[0] = vx; lvy[0] = vy; lesc[0] = vesc; }
    SDL_GL_MakeCurrent(w, ctx);
    lado = l;
    if (!pantalla && i == 0) return;
    gl_Viewport(lvx[i], lvy[i], (int)(ancho * lesc[i]), (int)(alto * lesc[i]));
    gl_Scissor(lvx[i], lvy[i], (int)(ancho * lesc[i]), (int)(alto * lesc[i]));
    gl_Enable(GL_SCISSOR_TEST);
}

void _dash_gl_side(int32_t l)
{
    if (l < -1 || l > 1 || (l && !lados[l < 0 ? 0 : 1])) return;
    poner_lado(l);
}

/* Los monitores a los lados del de la pantalla completa (pegados a su izquierda y a su derecha): una ventana a pantalla
   completa en cada uno, sin foco, con la imagen de ancho x alto escalada con su forma. Da 1 si hay el de la izquierda,
   2 el de la derecha, 3 los dos; 0 sin ninguno o sin gl_open_screen. */
int32_t _dash_gl_side_open(void)
{
    SDL_DisplayID *ds, d;
    SDL_Rect b, o;
    int n = 0, i, k, hay = 0;
    if (!ctx || !pantalla) return 0;
    if (lados[0] || lados[1]) return (lados[0] ? 1 : 0) | (lados[1] ? 2 : 0);
    /* (en Wayland, el monitor de la ventana se sabe cuando llega su evento: antes, SDL daba el primero) */
    SDL_SyncWindow(ventana);
    SDL_PumpEvents();
    d = SDL_GetDisplayForWindow(ventana);

    if (!d || !SDL_GetDisplayBounds(d, &b) || !(ds = SDL_GetDisplays(&n))) return 0;
    for (k = 0; k < 2; k++) {
        for (i = 0; i < n; i++) {
            const SDL_DisplayMode *m;
            SDL_Window *w;
            if (ds[i] == d || !SDL_GetDisplayBounds(ds[i], &o)) continue;
            if (o.y >= b.y + b.h || o.y + o.h <= b.y) continue;
            if (k == 0 ? o.x + o.w != b.x : o.x != b.x + b.w) continue;
            if (!(w = SDL_CreateWindow("Dash", o.w, o.h, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS |
                                                         SDL_WINDOW_NOT_FOCUSABLE)))
                break;
            SDL_SetWindowPosition(w, o.x, o.y);
            m = SDL_GetDesktopDisplayMode(ds[i]);
            SDL_SetWindowFullscreenMode(w, m);
            SDL_ShowWindow(w);
            SDL_SyncWindow(w);
            SDL_SetWindowFullscreen(w, true);
            SDL_SyncWindow(w);
            if (!SDL_GL_MakeCurrent(w, ctx)) { SDL_DestroyWindow(w); break; }
            lados[k] = w;
            lados_id[k] = SDL_GetWindowID(w);
            {
                int pw = o.w, ph = o.h;
                SDL_GetWindowSizeInPixels(w, &pw, &ph);
                lesc[k + 1] = (float)pw / (float)ancho < (float)ph / (float)alto ? (float)pw / (float)ancho : (float)ph / (float)alto;
                if (lesc[k + 1] <= 0.0f) lesc[k + 1] = 1.0f;
                lvx[k + 1] = (pw - (int)(ancho * lesc[k + 1])) / 2;
                lvy[k + 1] = (ph - (int)(alto * lesc[k + 1])) / 2;
            }
            gl_Disable(GL_SCISSOR_TEST);
            gl_ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            gl_Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            SDL_GL_SetSwapInterval(0);
            SDL_GL_SwapWindow(w);
            gl_Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            hay |= 1 << k;
            break;
        }
    }
    SDL_free(ds);
    SDL_GL_MakeCurrent(ventana, ctx);
    SDL_GL_SetSwapInterval(vsync_on);
    poner_lado(0);
    SDL_RaiseWindow(ventana);
    return hay;
}

/* screen_save_png (SHOT_RUNTIME del escritorio, E12e): lo último que se enseñó, de arriba abajo, en 0xRRGGBB (malloc;
   lo libera quien llama), o NULL sin ventana de 3D. Desde la primera vez, cada gl_swap guarda una copia antes de
   enseñar (después de SDL_GL_SwapWindow el búfer de atrás ya no vale); esa primera vez lee lo que hay en él. */
static unsigned char *copia_px = NULL;
static int copia_w = 0, copia_h = 0, copiar_cada = 0;

static void copia_leer(void)
{
    if (copia_w != ancho || copia_h != alto) {
        free(copia_px);
        copia_px = malloc((size_t)ancho * (size_t)alto * 4);
        copia_w = copia_px ? ancho : 0;
        copia_h = copia_px ? alto : 0;
    }
    if (!copia_px) return;
    gl_PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl_ReadPixels(0, 0, copia_w, copia_h, GL_RGBA, GL_UNSIGNED_BYTE, copia_px);
}

uint32_t *dash_gl_frente_rgb(int32_t *w, int32_t *h)
{
    uint32_t *rgb;
    int x, y;
    if (!ctx || ancho <= 0 || alto <= 0) return NULL;
    if (!copiar_cada) { copiar_cada = 1; copia_leer(); }
    if (!copia_px || !(rgb = malloc(sizeof(uint32_t) * (size_t)copia_w * (size_t)copia_h))) return NULL;
    for (y = 0; y < copia_h; y++) {
        const unsigned char *p = copia_px + (size_t)(copia_h - 1 - y) * copia_w * 4;
        for (x = 0; x < copia_w; x++, p += 4) rgb[(size_t)y * copia_w + x] = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
    }
    *w = copia_w;
    *h = copia_h;
    return rgb;
}

void _dash_gl_swap(void)
{
    if (!ctx) return;
    if (copiar_cada) copia_leer();
    if (foto && !foto_hecha && (foto_ms < 0 || SDL_GetTicks() - t_abierta >= (Uint64)foto_ms)) {
        foto_leer();
        if (foto_ms >= 0) foto_guardar();
    }
    if (lados[0] || lados[1]) {
        /* (los de los lados sin esperar al refresco: si no, cada uno esperaba el suyo; la principal, la última) */
        int i;
        for (i = 0; i < 2; i++) {
            if (!lados[i]) continue;
            SDL_GL_MakeCurrent(lados[i], ctx);
            SDL_GL_SetSwapInterval(0);
            SDL_GL_SwapWindow(lados[i]);
        }
        SDL_GL_MakeCurrent(ventana, ctx);
        SDL_GL_SetSwapInterval(vsync_on);
        poner_lado(0);
    }
    SDL_GL_SwapWindow(ventana);
    recoger();
}

void _dash_gl_vsync(int16_t on) { vsync_on = on ? 1 : 0; if (ctx) SDL_GL_SetSwapInterval(vsync_on); }

int16_t _dash_gl_closed(void)
{
    recoger();
    return (int16_t)cerrada;
}

int32_t _dash_gl_key(void)
{
    int32_t k;
    recoger();
    if (!n_teclas) return 0;
    k = teclas[0];
    memmove(teclas, teclas + 1, sizeof teclas[0] * (size_t)--n_teclas);
    return k;
}

/* ---------------------------------------------------------------------------------------------------------------
   estado, matrices y dibujo */
void _dash_gl_enable(int32_t cap) { if (ctx) gl_Enable((GLenum)cap); }
void _dash_gl_disable(int32_t cap) { if (ctx) gl_Disable((GLenum)cap); }
void _dash_gl_clear_color(float r, float g, float b) { if (ctx) gl_ClearColor(r, g, b, 1.0f); }
void _dash_gl_clear(void) { if (ctx) gl_Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); }
void _dash_gl_viewport(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (ctx) gl_Viewport(vx + (int)(x * vesc), vy + (int)(y * vesc), (int)(w * vesc), (int)(h * vesc));
}
void _dash_gl_blend_func(int32_t src, int32_t dst) { if (ctx) gl_BlendFunc((GLenum)src, (GLenum)dst); }
void _dash_gl_shade_model(int32_t mode) { if (ctx) gl_ShadeModel((GLenum)mode); }
void _dash_gl_cull_face(int32_t mode) { if (ctx) gl_CullFace((GLenum)mode); }
void _dash_gl_matrix_mode(int32_t mode) { if (ctx) gl_MatrixMode((GLenum)mode); }
void _dash_gl_load_identity(void) { if (ctx) gl_LoadIdentity(); }
void _dash_gl_push_matrix(void) { if (ctx) gl_PushMatrix(); }
void _dash_gl_pop_matrix(void) { if (ctx) gl_PopMatrix(); }
void _dash_gl_translate(float x, float y, float z) { if (ctx) gl_Translatef(x, y, z); }
void _dash_gl_rotate(float angle, float x, float y, float z) { if (ctx) gl_Rotatef(angle, x, y, z); }
void _dash_gl_scale(float x, float y, float z) { if (ctx) gl_Scalef(x, y, z); }

/* gluPerspective */
void _dash_gl_perspective(float fovy, float aspect, float zn, float zf)
{
    float m[16], f;
    if (!ctx || aspect == 0.0f || zn == zf) return;
    f = 1.0f / tanf(fovy * 3.14159265f / 360.0f);
    memset(m, 0, sizeof m);
    m[0] = f / aspect;
    m[5] = f;
    m[10] = (zf + zn) / (zn - zf);
    m[11] = -1.0f;
    m[14] = 2.0f * zf * zn / (zn - zf);
    gl_MultMatrixf(m);
}

void _dash_gl_ortho(float l, float r, float b, float t, float n, float f)
{
    if (ctx && r != l && t != b && f != n) gl_Ortho(l, r, b, t, n, f);
}

/* gluLookAt */
void _dash_gl_look_at(float ex, float ey, float ez, float cx, float cy, float cz, float ux, float uy, float uz)
{
    float fx = cx - ex, fy = cy - ey, fz = cz - ez, sx, sy, sz, l, m[16];
    if (!ctx) return;
    if ((l = sqrtf(fx * fx + fy * fy + fz * fz)) > 0.0f) { fx /= l; fy /= l; fz /= l; }
    sx = fy * uz - fz * uy;               /* s = f x up */
    sy = fz * ux - fx * uz;
    sz = fx * uy - fy * ux;
    if ((l = sqrtf(sx * sx + sy * sy + sz * sz)) > 0.0f) { sx /= l; sy /= l; sz /= l; }
    ux = sy * fz - sz * fy;               /* u = s x f */
    uy = sz * fx - sx * fz;
    uz = sx * fy - sy * fx;
    memset(m, 0, sizeof m);
    m[0] = sx; m[4] = sy; m[8] = sz;
    m[1] = ux; m[5] = uy; m[9] = uz;
    m[2] = -fx; m[6] = -fy; m[10] = -fz;
    m[15] = 1.0f;
    gl_MultMatrixf(m);
    gl_Translatef(-ex, -ey, -ez);
}

void _dash_gl_begin(int32_t mode) { if (ctx) gl_Begin((GLenum)mode); }
void _dash_gl_end(void) { if (ctx) gl_End(); }

static void arrays_on(const void *vertices, const void *colors)
{
    gl_VertexPointer(3, GL_FLOAT, 0, vertices);
    gl_EnableClientState(GL_VERTEX_ARRAY);
    if (colors) {
        gl_ColorPointer(4, GL_UNSIGNED_BYTE, 0, colors);
        gl_EnableClientState(GL_COLOR_ARRAY);
    }
}

static void arrays_off(const void *colors)
{
    if (colors) gl_DisableClientState(GL_COLOR_ARRAY);
    gl_DisableClientState(GL_VERTEX_ARRAY);
}

void _dash_gl_draw_arrays(int32_t mode, const void *vertices, const void *colors, int32_t first, int32_t count)
{
    if (!ctx || !vertices || count <= 0 || first < 0) return;
    arrays_on(vertices, colors);
    gl_DrawArrays((GLenum)mode, first, count);
    arrays_off(colors);
}

void _dash_gl_draw_elements(int32_t mode, const void *vertices, const void *colors, int32_t nverts, const void *indices,
                            int32_t count)
{
    const unsigned char *p = indices;
    GLushort *ix;
    int32_t k;
    if (!ctx || !vertices || !indices || nverts <= 0 || count <= 0) return;
    /* los números van de 2 bytes como en el Amiga, el alto delante (los de buffer_set_word o de un fichero): aquí,
       al orden del PC */
    if (!(ix = malloc(sizeof *ix * (size_t)count))) return;
    for (k = 0; k < count; k++) ix[k] = (GLushort)(p[2 * k] << 8 | p[2 * k + 1]);
    arrays_on(vertices, colors);
    gl_DrawElements((GLenum)mode, count, GL_UNSIGNED_SHORT, ix);
    arrays_off(colors);
    free(ix);
}

/* la matriz en uso por una de 3x4 dada por filas (OpenGL las guarda por columnas) */
void _dash_gl_mult_matrix(float a, float b, float c, float tx, float d, float e, float f, float ty, float g, float h,
                          float i, float tz)
{
    float m[16];
    if (!ctx) return;
    m[0] = a; m[1] = d; m[2] = g; m[3] = 0.0f;
    m[4] = b; m[5] = e; m[6] = h; m[7] = 0.0f;
    m[8] = c; m[9] = f; m[10] = i; m[11] = 0.0f;
    m[12] = tx; m[13] = ty; m[14] = tz; m[15] = 1.0f;
    gl_MultMatrixf(m);
}

void _dash_gl_vertex(float x, float y, float z) { if (ctx) gl_Vertex3f(x, y, z); }
void _dash_gl_vertex_w(float x, float y, float z, float w) { if (ctx) gl_Vertex4f(x * w, y * w, z * w, w); }
void _dash_gl_color_alpha(float r, float g, float b, float a) { if (ctx) gl_Color4f(r, g, b, a); }
void _dash_gl_color(float r, float g, float b) { _dash_gl_color_alpha(r, g, b, 1.0f); }
void _dash_gl_normal(float x, float y, float z) { if (ctx) gl_Normal3f(x, y, z); }
void _dash_gl_tex_coord(float s, float t) { if (ctx) gl_TexCoord2f(s, t); }

/* ---------------------------------------------------------------------------------------------------------------
   texturas: de los píxeles RGB o RGBA de image_decode, tal cual */
int32_t _dash_gl_texture(const void *pixels, int32_t w, int32_t h, int16_t alpha)
{
    GLuint id = 0;
    if (!ctx || !pixels || w <= 0 || h <= 0) return 0;
    gl_GetError();
    gl_GenTextures(1, &id);
    if (!id) return 0;
    gl_BindTexture(GL_TEXTURE_2D, id);
    /* (con mipmaps: de lejos, la textura reducida, sin el centelleo de los texels que saltan; y anisotrópico si lo
       hay, para el suelo y las fachadas de lado) */
    gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 0x2703);       /* GL_LINEAR_MIPMAP_LINEAR */
    gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D, 0x8191, 1);                           /* GL_GENERATE_MIPMAP */
    gl_TexParameteri(GL_TEXTURE_2D, 0x84FE, 8);                           /* GL_TEXTURE_MAX_ANISOTROPY */
    gl_GetError();
    gl_PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, alpha ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, pixels);
    if (gl_GetError() != GL_NO_ERROR) {   /* (más grande de lo que admite la tarjeta) */
        gl_DeleteTextures(1, &id);
        return 0;
    }
    return (int32_t)id;
}

void _dash_gl_texture_bind(int32_t id)
{
    if (!ctx) return;
    if (id) {
        gl_Enable(GL_TEXTURE_2D);
        gl_BindTexture(GL_TEXTURE_2D, (GLuint)id);
    } else
        gl_Disable(GL_TEXTURE_2D);
}

void _dash_gl_texture_free(int32_t id)
{
    GLuint i = (GLuint)id;
    if (ctx && id) gl_DeleteTextures(1, &i);
}

/* ---------------------------------------------------------------------------------------------------------------
   luces y niebla */
static void luz_v(int32_t n, GLenum que, float a, float b, float c, float w)
{
    float v[4];
    v[0] = a; v[1] = b; v[2] = c; v[3] = w;
    gl_Lightfv(GL_LIGHT0 + (GLenum)n, que, v);
}

/* la luz n (0-7) desde la dirección (x, y, z): la iluminación puesta, con los colores de gl_color como material */
void _dash_gl_light(int32_t n, float x, float y, float z)
{
    if (!ctx || n < 0 || n > 7) return;
    luz_v(n, GL_POSITION, x, y, z, 0.0f);
    gl_ColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    gl_Enable(GL_COLOR_MATERIAL);
    gl_Enable(GL_LIGHT0 + (GLenum)n);
    gl_Enable(GL_LIGHTING);
}

void _dash_gl_light_color(int32_t n, float r, float g, float b)
{
    if (ctx && n >= 0 && n <= 7) luz_v(n, GL_DIFFUSE, r, g, b, 1.0f);
}

void _dash_gl_ambient(float r, float g, float b)
{
    float v[4];
    if (!ctx) return;
    v[0] = r; v[1] = g; v[2] = b; v[3] = 1.0f;
    gl_LightModelfv(GL_LIGHT_MODEL_AMBIENT, v);
}

void _dash_gl_fog(float start, float end, float r, float g, float b)
{
    float v[4];
    if (!ctx) return;
    v[0] = r; v[1] = g; v[2] = b; v[3] = 1.0f;
    gl_Fogi(GL_FOG_MODE, GL_LINEAR);
    gl_Fogf(GL_FOG_START, start);
    gl_Fogf(GL_FOG_END, end);
    gl_Fogfv(GL_FOG_COLOR, v);
    gl_Enable(GL_FOG);
}

/* ---------------------------------------------------------------------------------------------------------------
   lectura */
/* el color de un píxel de lo que se está dibujando (antes de gl_swap), 0xRRGGBB, y desde arriba; -1 sin contexto */
int32_t _dash_gl_read_pixel(int32_t x, int32_t y)
{
    unsigned char px[4] = {0, 0, 0, 0};
    if (!ctx) return -1;
    gl_PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl_ReadPixels(x, alto - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    return (int32_t)px[0] << 16 | (int32_t)px[1] << 8 | px[2];
}

int32_t _dash_gl_error(void) { return ctx ? (int32_t)gl_GetError() : 0; }
