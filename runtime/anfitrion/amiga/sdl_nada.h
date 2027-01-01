/* SDL en DashOS mismo (Dash 3.0, E12a C3; las ventanas, en Titán Kaizark nativo): lo de SDL3 que nombra amiga_gui.c,
   sobre las zonas de dibujo de kit-c (sdl_kit.c). Una ventana o una pantalla de amiga_gui.c es una ventana de kit-c
   con una zona (dash_ui_canvas) que la llena; SDL_RenderPresent copia la textura en sus píxeles, a su medida, y la
   enseña. Los eventos de la zona (ratón y teclas, con el código de Linux de cada tecla) pasan a eventos de SDL.

   Sin kit-c enlazado (sus dash_ui_* son débiles) o sin compositor, SDL_Init falla y amiga_gui.c sigue como "sin
   pantalla": los bitmaps, los RastPort, el dibujo, el texto y la paleta funcionan; las ventanas no se enseñan.

   Los números de tecla (SDL_Scancode) son los de SDL3 (los de USB). Lo que no tiene kit-c no hace nada: el
   portapapeles, la pantalla completa, mover o cambiar de tamaño una ventana desde el programa. */
#ifndef DASH_SDL_NADA_H
#define DASH_SDL_NADA_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t SDL_WindowID, SDL_DisplayID, SDL_PropertiesID, SDL_Keycode, SDL_InitFlags;
typedef uint64_t SDL_WindowFlags;
typedef uint16_t SDL_Keymod;
typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;
typedef struct { int w, h; float refresh_rate; } SDL_DisplayMode;
typedef struct { int x, y, w, h; } SDL_Rect;
typedef enum {
    SDL_SCANCODE_UNKNOWN = 0,
    SDL_SCANCODE_A = 4, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E, SDL_SCANCODE_F, SDL_SCANCODE_G,
    SDL_SCANCODE_H, SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_M, SDL_SCANCODE_N,
    SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T, SDL_SCANCODE_U,
    SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X, SDL_SCANCODE_Y, SDL_SCANCODE_Z,
    SDL_SCANCODE_1 = 30, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6,
    SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0,
    SDL_SCANCODE_RETURN = 40, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_TAB, SDL_SCANCODE_SPACE,
    SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET,
    SDL_SCANCODE_BACKSLASH, SDL_SCANCODE_NONUSHASH, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE,
    SDL_SCANCODE_GRAVE, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH, SDL_SCANCODE_CAPSLOCK,
    SDL_SCANCODE_F1 = 58, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5, SDL_SCANCODE_F6,
    SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10, SDL_SCANCODE_F11, SDL_SCANCODE_F12,
    SDL_SCANCODE_PRINTSCREEN = 70, SDL_SCANCODE_SCROLLLOCK, SDL_SCANCODE_PAUSE, SDL_SCANCODE_INSERT,
    SDL_SCANCODE_HOME, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_DELETE, SDL_SCANCODE_END, SDL_SCANCODE_PAGEDOWN,
    SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT, SDL_SCANCODE_DOWN, SDL_SCANCODE_UP, SDL_SCANCODE_NUMLOCKCLEAR,
    SDL_SCANCODE_KP_DIVIDE = 84, SDL_SCANCODE_KP_MULTIPLY, SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_KP_PLUS,
    SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_KP_1, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3, SDL_SCANCODE_KP_4,
    SDL_SCANCODE_KP_5, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_9,
    SDL_SCANCODE_KP_0, SDL_SCANCODE_KP_PERIOD, SDL_SCANCODE_NONUSBACKSLASH, SDL_SCANCODE_APPLICATION,
    SDL_SCANCODE_LCTRL = 224, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LALT, SDL_SCANCODE_LGUI, SDL_SCANCODE_RCTRL,
    SDL_SCANCODE_RSHIFT, SDL_SCANCODE_RALT, SDL_SCANCODE_RGUI,
    SDL_SCANCODE_COUNT = 512
} SDL_Scancode;
enum {
    SDL_EVENT_NADA = 0,
    SDL_EVENT_KEY_DOWN,
    SDL_EVENT_KEY_UP,
    SDL_EVENT_MOUSE_BUTTON_DOWN,
    SDL_EVENT_MOUSE_BUTTON_UP,
    SDL_EVENT_MOUSE_MOTION,
    SDL_EVENT_MOUSE_WHEEL,
    SDL_EVENT_USER,
    SDL_EVENT_WINDOW_CLOSE_REQUESTED,
    SDL_EVENT_WINDOW_EXPOSED,
    SDL_EVENT_WINDOW_FOCUS_GAINED,
    SDL_EVENT_WINDOW_FOCUS_LOST,
    SDL_EVENT_WINDOW_MOVED,
    SDL_EVENT_WINDOW_RESIZED,
    SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED,
    SDL_EVENT_WINDOW_ENTER_FULLSCREEN,
    SDL_EVENT_WINDOW_LEAVE_FULLSCREEN,
};
#define SDL_KMOD_LSHIFT 0x0001u
#define SDL_KMOD_RSHIFT 0x0002u
#define SDL_KMOD_LCTRL 0x0040u
#define SDL_KMOD_RCTRL 0x0080u
#define SDL_KMOD_LALT 0x0100u
#define SDL_KMOD_RALT 0x0200u
#define SDL_KMOD_LGUI 0x0400u
#define SDL_KMOD_RGUI 0x0800u
#define SDL_KMOD_NUM 0x1000u
#define SDL_KMOD_CAPS 0x2000u
#define SDL_KMOD_MODE 0x4000u
#define SDL_KMOD_SHIFT (SDL_KMOD_LSHIFT | SDL_KMOD_RSHIFT)
#define SDL_KMOD_CTRL (SDL_KMOD_LCTRL | SDL_KMOD_RCTRL)
#define SDL_KMOD_ALT (SDL_KMOD_LALT | SDL_KMOD_RALT)
#define SDL_KMOD_GUI (SDL_KMOD_LGUI | SDL_KMOD_RGUI)
#define SDL_INIT_VIDEO 0x20u
#define SDL_INIT_AUDIO 0x10u
#define SDLCALL
typedef int16_t Sint16;
typedef uint32_t SDL_AudioDeviceID;
typedef enum { SDL_AUDIO_UNKNOWN = 0, SDL_AUDIO_S16 = 0x8010u } SDL_AudioFormat;
typedef struct { SDL_AudioFormat format; int channels, freq; } SDL_AudioSpec;
typedef struct SDL_AudioStream SDL_AudioStream;
typedef void (SDLCALL *SDL_AudioStreamCallback)(void *userdata, SDL_AudioStream *stream, int additional_amount, int total_amount);
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK ((SDL_AudioDeviceID)0xFFFFFFFFu)
#define SDL_WINDOW_FULLSCREEN 0x1u
#define SDL_WINDOW_HIDDEN 0x8u
#define SDL_WINDOW_BORDERLESS 0x10u
#define SDL_WINDOW_RESIZABLE 0x20u
#define SDL_INIT_EVENTS 0x4000u
#define SDL_WINDOW_INPUT_FOCUS 0x200u
#define SDL_HINT_VIDEO_DRIVER "SDL_VIDEO_DRIVER"
#define SDL_TEXTUREACCESS_STREAMING 1
#define SDL_PIXELFORMAT_XRGB8888 0x16161804u
#define SDL_SCALEMODE_NEAREST 0
#define SDL_SCALEMODE_PIXELART 2
#define SDL_LOGICAL_PRESENTATION_DISABLED 0
#define SDL_LOGICAL_PRESENTATION_STRETCH 1
#define SDL_LOGICAL_PRESENTATION_LETTERBOX 2
#define SDL_LOGICAL_PRESENTATION_INTEGER_SCALE 4
#define SDL_PROP_WINDOW_WIN32_HWND_POINTER "SDL.window.win32.hwnd"

typedef union SDL_Event {
    uint32_t type;
    struct { uint32_t type, r; uint64_t t; SDL_WindowID windowID; int32_t data1, data2; } window;
    struct { uint32_t type, r; uint64_t t; SDL_WindowID windowID; uint32_t which; SDL_Scancode scancode;
             SDL_Keycode key; SDL_Keymod mod; uint16_t raw; bool down, repeat; } key;
    struct { uint32_t type, r; uint64_t t; SDL_WindowID windowID; uint32_t which, state; float x, y, xrel, yrel; } motion;
    struct { uint32_t type, r; uint64_t t; SDL_WindowID windowID; uint32_t which; uint8_t button; bool down;
             uint8_t clicks, p; float x, y; } button;
    struct { uint32_t type, r; uint64_t t; SDL_WindowID windowID; uint32_t which; float x, y; } wheel;
    uint8_t relleno[128];
} SDL_Event;
#define SDL_zero(x) memset(&(x), 0, sizeof(x))

/* (sdl_kit.c) */
bool SDL_Init(SDL_InitFlags f);
bool SDL_InitSubSystem(SDL_InitFlags flags);
SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec, SDL_AudioStreamCallback callback, void *userdata);
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *stream);
bool SDL_PutAudioStreamData(SDL_AudioStream *stream, const void *buf, int len);
bool SDL_LockAudioStream(SDL_AudioStream *stream);
bool SDL_UnlockAudioStream(SDL_AudioStream *stream);
void SDL_DestroyAudioStream(SDL_AudioStream *stream);
const char *SDL_GetCurrentVideoDriver(void);
bool SDL_PushEvent(SDL_Event *e);
bool SDL_PollEvent(SDL_Event *e);
bool SDL_WaitEventTimeout(SDL_Event *e, int32_t ms);
const bool *SDL_GetKeyboardState(int *n);
SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode s, SDL_Keymod m, bool e);
SDL_DisplayID SDL_GetPrimaryDisplay(void);
const SDL_DisplayMode *SDL_GetCurrentDisplayMode(SDL_DisplayID d);
bool SDL_GetDisplayUsableBounds(SDL_DisplayID d, SDL_Rect *r);
char *SDL_GetClipboardText(void);
bool SDL_SetClipboardText(const char *t);
void SDL_free(void *p);
SDL_Window *SDL_CreateWindow(const char *t, int w, int h, SDL_WindowFlags f);
void SDL_DestroyWindow(SDL_Window *w);
SDL_WindowID SDL_GetWindowID(SDL_Window *w);
SDL_WindowFlags SDL_GetWindowFlags(SDL_Window *w);
SDL_PropertiesID SDL_GetWindowProperties(SDL_Window *w);
void *SDL_GetPointerProperty(SDL_PropertiesID p, const char *n, void *d);
float SDL_GetWindowDisplayScale(SDL_Window *w);
bool SDL_SetWindowTitle(SDL_Window *w, const char *t);
bool SDL_SetWindowSize(SDL_Window *w, int a, int b);
bool SDL_SetWindowMinimumSize(SDL_Window *w, int a, int b);
bool SDL_SetWindowPosition(SDL_Window *w, int a, int b);
bool SDL_SetWindowFullscreen(SDL_Window *w, bool si);
bool SDL_ShowWindow(SDL_Window *w);
bool SDL_RaiseWindow(SDL_Window *w);
SDL_Renderer *SDL_CreateRenderer(SDL_Window *w, const char *n);
void SDL_DestroyRenderer(SDL_Renderer *r);
bool SDL_SetRenderDrawColor(SDL_Renderer *r, uint8_t cr, uint8_t g, uint8_t b, uint8_t a);
bool SDL_RenderClear(SDL_Renderer *r);
bool SDL_RenderPresent(SDL_Renderer *r);
bool SDL_RenderTexture(SDL_Renderer *r, SDL_Texture *t, const void *a, const void *b);
bool SDL_GetRenderOutputSize(SDL_Renderer *r, int *w, int *h);
bool SDL_SetRenderLogicalPresentation(SDL_Renderer *r, int w, int h, int modo);
bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer *r, SDL_Event *e);
SDL_Texture *SDL_CreateTexture(SDL_Renderer *r, uint32_t f, int a, int w, int h);
void SDL_DestroyTexture(SDL_Texture *t);
bool SDL_UpdateTexture(SDL_Texture *t, const void *r, const void *p, int n);
bool SDL_LockTexture(SDL_Texture *t, const void *r, void **px, int *paso);
void SDL_UnlockTexture(SDL_Texture *t);
bool SDL_SetTextureScaleMode(SDL_Texture *t, int m);
/* (lo que kit-c no tiene: el ratón atrapado y los avisos a SDL) */
static inline SDL_InitFlags SDL_WasInit(SDL_InitFlags f) { (void)f; return 0; }
static inline bool SDL_SetHint(const char *n, const char *v) { (void)n; (void)v; return false; }
static inline bool SDL_SetWindowRelativeMouseMode(SDL_Window *w, bool f) { (void)w; (void)f; return false; }
static inline bool SDL_SyncWindow(SDL_Window *w) { (void)w; return false; }

/* Lo de la biblioteca de C que usa amiga_gui.c y la de DashOS no tiene (runtime/dashos: lo justo del runtime de Dash):
   sin entorno ni ficheros (DASH_EVENTS y DASH_SHOT no van), el reloj desde el arranque. */
#ifndef DASH_LIBC_NADA
#define DASH_LIBC_NADA
#define SDLK_EXTENDED_MASK 0x20000000u
#define TIME_UTC 1
struct timespec { long tv_sec, tv_nsec; };
static inline int timespec_get(struct timespec *t, int base)
{
    unsigned long long us = dash_plat_now_us();
    t->tv_sec = (long)(us / 1000000ULL);
    t->tv_nsec = (long)(us % 1000000ULL) * 1000L;
    return base;
}
/* (la raíz cuadrada, con la instrucción de la FPU de ARM o la de SSE2 en x86-64: sin la biblioteca de matemáticas) */
#if defined(__x86_64__)
static inline double dash_sqrt_arm(double x) { double r; __asm__("sqrtsd %1, %0" : "=x"(r) : "x"(x)); return r; }
#else
static inline double dash_sqrt_arm(double x) { double r; __asm__("fsqrt %d0, %d1" : "=w"(r) : "w"(x)); return r; }
#endif
#define dash_raiz dash_sqrt_arm
static inline char *getenv(const char *n) { (void)n; return NULL; }
static inline long labs(long x) { return x < 0 ? -x : x; }
static inline unsigned long strtoul(const char *s, char **fin, int base)
{
    unsigned long v = 0;
    int d;
    if (base == 0) base = (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) ? (s += 2, 16) : 10;
    for (;; s++) {
        d = *s >= '0' && *s <= '9' ? *s - '0' : *s >= 'a' && *s <= 'z' ? *s - 'a' + 10 : *s >= 'A' && *s <= 'Z' ? *s - 'A' + 10 : 99;
        if (d >= base) break;
        v = v * (unsigned long)base + (unsigned long)d;
    }
    if (fin) *fin = (char *)s;
    return v;
}
static inline long strtol(const char *s, char **fin, int base)
{
    int neg = *s == '-';
    long v;
    if (*s == '-' || *s == '+') s++;
    v = (long)strtoul(s, fin, base);
    return neg ? -v : v;
}
static inline void qsort(void *b, size_t n, size_t t, int (*cmp)(const void *, const void *))
{
    unsigned char *p = (unsigned char *)b, tmp[64];
    size_t i, j;
    if (t > sizeof tmp) return;
    for (i = 1; i < n; i++) {
        memcpy(tmp, p + i * t, t);
        for (j = i; j > 0 && cmp(p + (j - 1) * t, tmp) > 0; j--) memcpy(p + j * t, p + (j - 1) * t, t);
        memcpy(p + j * t, tmp, t);
    }
}
static inline char *strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = (char *)malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}
/* (lo que usa GadTools: %s, %d, %ld, %u, %lu, %x, %c y %%, con ancho y relleno de 0) */
static inline int vsnprintf(char *b, size_t n, const char *f, va_list ap)
{
    size_t k = 0;
    char num[24];
#define DASH_PON(c) do { if (k + 1 < n) b[k] = (c); k++; } while (0)
    for (; *f; f++) {
        int ancho = 0, cero = 0, largo = 0, i, m;
        const char *s;
        if (*f != '%') { DASH_PON(*f); continue; }
        f++;
        if (*f == '0') { cero = 1; f++; }
        while (*f >= '0' && *f <= '9') ancho = ancho * 10 + *f++ - '0';
        while (*f == 'l') { largo = 1; f++; }
        if (*f == 's') {
            s = va_arg(ap, const char *);
            if (!s) s = "";
        } else if (*f == 'c') {
            num[0] = (char)va_arg(ap, int); num[1] = 0; s = num;
        } else if (*f == 'd' || *f == 'i' || *f == 'u' || *f == 'x' || *f == 'X') {
            unsigned long v; int neg = 0, base = *f == 'x' || *f == 'X' ? 16 : 10;
            if (*f == 'd' || *f == 'i') {
                long x = largo ? va_arg(ap, long) : va_arg(ap, int);
                neg = x < 0; v = neg ? 0UL - (unsigned long)x : (unsigned long)x;
            } else v = largo ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
            i = (int)sizeof num - 1; num[i] = 0;
            do { num[--i] = "0123456789abcdef"[v % (unsigned)base]; v /= (unsigned)base; } while (v);
            if (*f == 'X') for (m = i; num[m]; m++) if (num[m] >= 'a') num[m] = (char)(num[m] - 32);
            if (neg) num[--i] = '-';
            s = num + i;
        } else { DASH_PON(*f ? *f : '%'); if (!*f) break; continue; }
        for (m = (int)strlen(s); m < ancho; m++) DASH_PON(cero ? '0' : ' ');
        while (*s) DASH_PON(*s++);
    }
#undef DASH_PON
    if (n) b[k < n ? k : n - 1] = 0;
    return (int)k;
}
static inline int snprintf(char *b, size_t n, const char *f, ...)
{
    va_list ap;
    int r;
    va_start(ap, f);
    r = vsnprintf(b, n, f, ap);
    va_end(ap);
    return r;
}
static inline FILE *fopen(const char *n, const char *m) { (void)n; (void)m; return NULL; }
static inline size_t fwrite(const void *p, size_t t, size_t n, FILE *f) { (void)p; (void)t; (void)n; (void)f; return 0; }
static inline int fclose(FILE *f) { (void)f; return 0; }
#endif
#endif
