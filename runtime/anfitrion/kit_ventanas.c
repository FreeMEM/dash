/* Dash en el escritorio (Dash 3.0, E12a): las ventanas del kit de DashOS (los mui_* con el aspecto de DashOS). kit-c
   de DashOS dibuja cada ventana en memoria; el compositor pequeño de runtime/anfitrion/kit/dashos/ventanas.rs la
   enseña aquí, en una ventana de SDL, y le pasa el ratón y el teclado (con los números de tecla de Linux, evdev, que
   el kit traduce con su mapa de teclado).

   Para las pruebas, como las ventanas de amiga_gui.c:
   - DASH_EVENTS="click@500:120,40,move@600:10,10,key@700:a,text@800:hola,close@900": eventos en la primera ventana,
     en ms desde que se abrió (coordenadas del interior); size@1000:2560,1440 la agranda; rclick, rdown y rup, el
     botón derecho;
   - DASH_SHOT=fichero.png: lo que enseña la primera ventana, en PNG, al cerrarla (o con DASH_SHOT_MS=n, la primera vez
     que se pinta pasados n ms);
   - DASH_TEMA=color[,oscuro|,claro]: el tema, en vez del del escritorio (color en hex: 6750a4 es el de Material 3).

   El tema (dash_kit_tema): el color de acento y el modo oscuro del escritorio. En Linux, del portal de escritorio
   (org.freedesktop.appearance: accent-color y color-scheme, por D-Bus con libdbus cargada al vuelo, la que usa SDL);
   en Windows, del registro (el acento de DWM); si no, el de Material 3 y el modo de SDL_GetSystemTheme. Si el
   escritorio cambia de modo, EV_TEMA (SDL_EVENT_SYSTEM_THEME_CHANGED) y el compositor lo reparte. Con DMS
   (DankMaterialShell) en marcha, sus colores Material antes que el portal: el "primary" y el modo de
   ~/.cache/DankMaterialShell/dms-colors.json, para ir a juego con su barra (lo pidió el usuario); si DMS reescribe
   el fichero (otro fondo, otro esquema), EV_TEMA. */
#include <SDL3/SDL.h>
#include "dialogo_sdl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#include <dlfcn.h>
#include <dirent.h>
#include <sys/stat.h>
#endif

enum { EV_MUEVE = 1, EV_BOTON, EV_RUEDA, EV_TECLA, EV_CERRAR, EV_FOCO, EV_SALE, EV_TAMANO, EV_TEMA };

typedef struct Kv {
    unsigned id;
    SDL_Window *sdl;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    int w, h, tw, th;
    int crece;                    /* pidió otro tamaño al abrirse (mui_window_size): la ventana, al primer pintado con él */
    unsigned *copia;              /* lo último enseñado (para DASH_SHOT) */
    int programa;                 /* su número en el programa (mui_window_begin); 0: una pregunta del kit */
    struct Kv *sig;
} Kv;

#include "senal_fin.h"
#include "rueda.h"

static Kv *ventanas;
static int iniciado, con_sdl;
static Uint64 t0, t_primera;

/* el guion de DASH_EVENTS */
typedef struct { unsigned long ms; char tipo; int a, b; } Paso;
#define MAX_GUION 512
static Paso guion[MAX_GUION];
static int n_guion, i_guion;
static const char *foto;
static long foto_ms = -1;
static int foto_hecha;

/* la cola de eventos para el compositor */
#define MAX_COLA 256
static int cola[MAX_COLA][8];
static int c_ini, c_fin;

static unsigned long ahora_ms(void) { return (unsigned long)(SDL_GetTicks() - t0); }

/* ---- el menú del botón derecho (mui_set_context_menu) ----
   Lo lleva y lo pinta kit/dashos/contexto.rs con los menús del kit; aquí va encima de su ventana, y mientras está
   abierto se queda con el ratón y el teclado de ella. El programa (_dash_ctx_* del runtime de MUI) dice qué menú toca:
   una pulsación del botón derecho se apunta y lo despierta, y él abre el menú del objeto que haya debajo. */
int dash_ctx_abre(int w, int h, int x, int y, unsigned color, int oscuro);
int dash_ctx_abierto(void);
void dash_ctx_cierra(void);
int dash_ctx_raton(int x, int y, int pulsado);
int dash_ctx_rueda(int x, int y, int pasos);
int dash_ctx_tecla(int codigo, int pulsada);
void dash_ctx_pinta(unsigned *px, int w, int h);
void dash_kit_tema(unsigned *color, int *oscuro);

static struct {
    int activo;                   /* el programa tiene algún menú contextual */
    int hay, suelto, px, py;      /* la pulsación por atender: dónde, y si ya se soltó el botón */
    unsigned en;                  /* su ventana */
    Uint64 cuando;
    unsigned id;                  /* la ventana con el menú abierto (0: ninguno) */
    int x, y, izquierdo;          /* el ratón en ella */
    int sujeto;                   /* 1: el botón que lo abrió sigue pulsado; 2: y el ratón ya se movió */
    int traga;                    /* botones pulsados en el menú: soltarlos tampoco es de la ventana */
    unsigned char teclas[32];     /* y las teclas */
    int elegido;
    unsigned *pix;
    int pw, ph;
    SDL_Texture *tex;
} ctx;

static int despierto;             /* (dash_kit_despierto) */
static int ctx_filtra(int tipo, unsigned id, int a, int b);

static void meter(int tipo, unsigned id, int a, int b, int c)
{
    int *e = cola[c_fin];
    if (ctx.activo && ctx_filtra(tipo, id, a, b)) return;
    if ((c_fin + 1) % MAX_COLA == c_ini) return;
    e[0] = tipo; e[1] = (int)id; e[2] = a; e[3] = b; e[4] = c; e[5] = (int)ahora_ms();
    c_fin = (c_fin + 1) % MAX_COLA;
}

/* ---- las teclas: de SDL (USB, por su sitio) a evdev (lo que espera el kit) ---- */
static int evdev(SDL_Scancode s, SDL_Keycode k)
{
    static const unsigned char letras[26] = { 30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50, 49, 24, 25, 16, 19,
                                              31, 20, 22, 47, 17, 45, 21, 44 };
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) return letras[s - SDL_SCANCODE_A];
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_0) return 2 + (s - SDL_SCANCODE_1);
    if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F10) return 59 + (s - SDL_SCANCODE_F1);
    switch (s) {
    case SDL_SCANCODE_RETURN: return 28;
    case SDL_SCANCODE_ESCAPE: return 1;
    case SDL_SCANCODE_BACKSPACE: return 14;
    case SDL_SCANCODE_TAB: return 15;
    case SDL_SCANCODE_SPACE: return 57;
    case SDL_SCANCODE_MINUS: return 12;
    case SDL_SCANCODE_EQUALS: return 13;
    case SDL_SCANCODE_LEFTBRACKET: return 26;
    case SDL_SCANCODE_RIGHTBRACKET: return 27;
    case SDL_SCANCODE_BACKSLASH: return 43;
    case SDL_SCANCODE_SEMICOLON: return 39;
    case SDL_SCANCODE_APOSTROPHE: return 40;
    case SDL_SCANCODE_GRAVE: return 41;
    case SDL_SCANCODE_COMMA: return 51;
    case SDL_SCANCODE_PERIOD: return 52;
    case SDL_SCANCODE_SLASH: return 53;
    case SDL_SCANCODE_NONUSBACKSLASH: return 86;
    case SDL_SCANCODE_CAPSLOCK: return 58;
    case SDL_SCANCODE_F11: return 87;
    case SDL_SCANCODE_F12: return 88;
    case SDL_SCANCODE_INSERT: return 110;
    case SDL_SCANCODE_HOME: return 102;
    case SDL_SCANCODE_PAGEUP: return 104;
    case SDL_SCANCODE_DELETE: return 111;
    case SDL_SCANCODE_END: return 107;
    case SDL_SCANCODE_PAGEDOWN: return 109;
    case SDL_SCANCODE_RIGHT: return 106;
    case SDL_SCANCODE_LEFT: return 105;
    case SDL_SCANCODE_DOWN: return 108;
    case SDL_SCANCODE_UP: return 103;
    case SDL_SCANCODE_LCTRL: return 29;
    case SDL_SCANCODE_LSHIFT: return 42;
    case SDL_SCANCODE_LALT: return 56;
    case SDL_SCANCODE_LGUI: return 125;
    case SDL_SCANCODE_RCTRL: return 97;
    case SDL_SCANCODE_RSHIFT: return 54;
    case SDL_SCANCODE_RALT: return 100;
    case SDL_SCANCODE_RGUI: return 126;
    case SDL_SCANCODE_KP_ENTER: return 96;
    default: break;
    }
    /* (el teclado numérico: con Bloq Num, sus cifras como las de arriba; sin él, lo que dice su tecla: Inicio, Fin,
       Re Pág, las flechas...; y un teclado que da esas teclas con otro sitio, por lo que son) */
    if (s >= SDL_SCANCODE_KP_1 && s <= SDL_SCANCODE_KP_0 && (SDL_GetModState() & SDL_KMOD_NUM))
        return 2 + (s - SDL_SCANCODE_KP_1);
    switch (k) {
    case SDLK_HOME: return 102;
    case SDLK_UP: return 103;
    case SDLK_PAGEUP: return 104;
    case SDLK_LEFT: return 105;
    case SDLK_RIGHT: return 106;
    case SDLK_END: return 107;
    case SDLK_DOWN: return 108;
    case SDLK_PAGEDOWN: return 109;
    case SDLK_INSERT: return 110;
    case SDLK_DELETE: return 111;
    default: return 0;
    }
}

/* una letra del guion (key@, text@) en el teclado español del kit: su tecla y si va con mayúsculas */
static int tecla_de(int c, int *mayus)
{
    static const char *normal = "\0\0" "1234567890'\xa1\0\0" "qwertyuiop`+\0\0" "asdfghjkl\xf1\0\0\0\0" "zxcvbnm,.-";
    static const char *alta = "\0\0" "!\"\xb7$%&/()=?\xbf\0\0" "QWERTYUIOP^*\0\0" "ASDFGHJKL\xd1\0\0\0\0" "ZXCVBNM;:_";
    int k;
    *mayus = 0;
    if (c == ' ') return 57;
    if (c == '\n') return 28;
    for (k = 2; k <= 53; k++) {
        if ((unsigned char)normal[k] == (unsigned char)c && c) return k;
        if ((unsigned char)alta[k] == (unsigned char)c && c) { *mayus = 1; return k; }
    }
    return 0;
}

static void guion_leer(const char *s)
{
    while (s && *s && n_guion < MAX_GUION) {
        char tipo[16];
        int k = 0, a = 0, b = 0;
        unsigned long ms;
        char *fin;
        while (*s == ',' || *s == ' ') s++;
        while (*s && *s != '@' && k < 15) tipo[k++] = *s++;
        tipo[k] = 0;
        if (*s != '@') break;
        ms = strtoul(s + 1, &fin, 10);
        s = fin;
        if (*s == ':') {
            s++;
            if (!strcmp(tipo, "text") || !strcmp(tipo, "key")) {        /* (una letra cada 20 ms) */
                int una = !strcmp(tipo, "key");
                while (*s && (*s != ',' || una) && n_guion < MAX_GUION) {
                    guion[n_guion].ms = ms;
                    guion[n_guion].tipo = 'k';
                    unsigned char c = (unsigned char)*s++;
                    /* (UTF-8 de dos bytes, lo de Latin-1: ñ, ¡, ¿...) */
                    if ((c & 0xe0) == 0xc0 && ((unsigned char)*s & 0xc0) == 0x80) c = (unsigned char)(((c & 0x1f) << 6) | ((unsigned char)*s++ & 0x3f));
                    guion[n_guion].a = c;
                    n_guion++;
                    ms += 20;
                    if (una) break;
                }
                continue;
            }
            a = (int)strtol(s, &fin, 0);
            s = fin;
            if (*s == ',' && (s[1] == '-' || (s[1] >= '0' && s[1] <= '9'))) { b = (int)strtol(s + 1, &fin, 0); s = fin; }
        }
        guion[n_guion].ms = ms;
        guion[n_guion].a = a;
        guion[n_guion].b = b;
        guion[n_guion].tipo = !strcmp(tipo, "close") ? 'c' : !strcmp(tipo, "click") ? 'p' : !strcmp(tipo, "rclick") ? 'd' :
                              !strcmp(tipo, "move") ? 'm' : !strcmp(tipo, "down") ? '1' : !strcmp(tipo, "up") ? '2' :
                              !strcmp(tipo, "rdown") ? '3' : !strcmp(tipo, "rup") ? '4' :
                              !strcmp(tipo, "raw") ? 'r' : !strcmp(tipo, "wheel") ? 'w' : !strcmp(tipo, "wheelpart") ? 'W' : !strcmp(tipo, "size") ? 's' : '?';
        n_guion++;
    }
}

/* la rueda: un aviso por muesca entera (rueda.h) */
static void rueda(Kv *v, float y)
{
    int n = rueda_muescas(y, (unsigned long)SDL_GetTicks());
    for (; n; n += n > 0 ? -1 : 1) meter(EV_RUEDA, v->id, n > 0 ? 1 : -1, 0, 0);
}

/* Cortar, copiar, pegar o marcarlo todo en un campo (mui_string_edit): Ctrl y su letra, como si se pulsaran en su
   ventana. El foco va al campo; si no es un objeto con foco de una ventana abierta, nada y 0 */
extern __attribute__((weak)) void dash_ui_set_active(int obj);
extern __attribute__((weak)) int dash_ui_active(int win);

static int *campos, n_campos;      /* los objetos que son campos de texto (mui_string, mui_combo) */

void dash_kit_campo(int obj)
{
    int *c = n_campos % 16 ? campos : realloc(campos, (n_campos + 16) * sizeof *campos);
    if (!c || !obj) return;
    campos = c;
    campos[n_campos++] = obj;
}

int dash_kit_edita(int obj, int que)
{
    static const int letra[] = { 45, 46, 47, 30 };            /* X, C, V y A, de evdev */
    Kv *v;
    int i = 0;
    while (i < n_campos && campos[i] != obj) i++;
    if (i == n_campos || que < 0 || que > 3 || !dash_ui_set_active || !dash_ui_active) return 0;
    dash_ui_set_active(obj);
    for (v = ventanas; v; v = v->sig)
        if (v->programa && dash_ui_active(v->programa) == obj) {
            meter(EV_TECLA, v->id, 29, 1, 0);
            meter(EV_TECLA, v->id, letra[que], 1, 0);
            meter(EV_TECLA, v->id, letra[que], 0, 0);
            meter(EV_TECLA, v->id, 29, 0, 0);
            return 1;
        }
    return 0;
}

static void guion_mirar(void)
{
    unsigned long t;
    Kv *v = ventanas;
    if (!t_primera || !v) return;
    while (v->sig) v = v->sig;                     /* (la primera que se abrió: la lista va al revés) */
    t = (unsigned long)(SDL_GetTicks() - t_primera);
    while (i_guion < n_guion && t >= guion[i_guion].ms) {
        Paso *p = &guion[i_guion++];
        switch (p->tipo) {
        case 'c': meter(EV_CERRAR, v->id, 0, 0, 0); break;
        case 'm': meter(EV_MUEVE, v->id, p->a, p->b, 0); break;
        case 'p': case 'd':
            meter(EV_MUEVE, v->id, p->a, p->b, 0);
            meter(EV_BOTON, v->id, p->tipo == 'p' ? 1 : 3, 1, 0);
            meter(EV_BOTON, v->id, p->tipo == 'p' ? 1 : 3, 0, 0);
            break;
        case '1': meter(EV_MUEVE, v->id, p->a, p->b, 0); meter(EV_BOTON, v->id, 1, 1, 0); break;
        case '2': meter(EV_MUEVE, v->id, p->a, p->b, 0); meter(EV_BOTON, v->id, 1, 0, 0); break;
        case '3': case '4': meter(EV_MUEVE, v->id, p->a, p->b, 0); meter(EV_BOTON, v->id, 3, p->tipo == '3', 0); break;
        case 'w': rueda(v, (float)p->a); break;
        case 'W': rueda(v, (float)p->a / 100.0f); break;   /* (wheelpart: en centésimas de muesca) */
        case 's':                                  /* (size@ms:ancho,alto: como si se agrandara la ventana) */
            if (v->sdl) SDL_SetWindowSize(v->sdl, p->a, p->b);
            meter(EV_TAMANO, v->id, p->a, p->b, 0);
            break;
        case 'r': meter(EV_TECLA, v->id, p->a, 1, 0); meter(EV_TECLA, v->id, p->a, 0, 0); break;
        case 'k': {
            int mayus, k = tecla_de(p->a, &mayus);
            if (!k) break;
            if (mayus) meter(EV_TECLA, v->id, 42, 1, 0);
            meter(EV_TECLA, v->id, k, 1, 0);
            meter(EV_TECLA, v->id, k, 0, 0);
            if (mayus) meter(EV_TECLA, v->id, 42, 0, 0);
            break;
        }
        }
    }
}

/* ---- el PNG de DASH_SHOT: 24 bits sin comprimir (bloques "stored" de deflate) ---- */
static unsigned long crc_png(const unsigned char *d, size_t n, unsigned long c)
{
    size_t i;
    int k;
    c ^= 0xFFFFFFFFUL;
    for (i = 0; i < n; i++) {
        c ^= d[i];
        for (k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320UL & (0UL - (c & 1)));
    }
    return c ^ 0xFFFFFFFFUL;
}

static void be32(unsigned char *p, unsigned long v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }

static void trozo(FILE *f, const char *tipo, const unsigned char *d, size_t n)
{
    unsigned char b[4];
    unsigned long c;
    be32(b, (unsigned long)n);
    fwrite(b, 1, 4, f);
    fwrite(tipo, 1, 4, f);
    if (n) fwrite(d, 1, n, f);
    c = crc_png((const unsigned char *)tipo, 4, 0);
    c = crc_png(d, n, c);
    be32(b, c);
    fwrite(b, 1, 4, f);
}

static void png(const char *nombre, const unsigned *px, int w, int h)
{
    size_t fila = (size_t)w * 3 + 1, crudo = fila * (size_t)h, bloques = (crudo + 65534) / 65535, n = 2 + crudo + bloques * 5 + 4, i, k = 0;
    unsigned char *raw = malloc(crudo), *z = malloc(n), ihdr[13];
    unsigned long a = 1, b = 0;
    FILE *f;
    int x, y;
    if (!raw || !z || !(f = fopen(nombre, "wb"))) { free(raw); free(z); return; }
    for (y = 0; y < h; y++) {
        unsigned char *r = raw + (size_t)y * fila;
        *r++ = 0;
        for (x = 0; x < w; x++) {
            unsigned p = px[(size_t)y * w + x];
            *r++ = (unsigned char)(p >> 16); *r++ = (unsigned char)(p >> 8); *r++ = (unsigned char)p;
        }
    }
    z[k++] = 0x78; z[k++] = 0x01;
    for (i = 0; i < crudo; i += 65535) {
        size_t m = crudo - i < 65535 ? crudo - i : 65535;
        z[k++] = (unsigned char)(i + m >= crudo); z[k++] = (unsigned char)m; z[k++] = (unsigned char)(m >> 8);
        z[k++] = (unsigned char)~m; z[k++] = (unsigned char)(~m >> 8);
        memcpy(z + k, raw + i, m);
        k += m;
    }
    for (i = 0; i < crudo; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    be32(z + k, (b << 16) | a);
    k += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be32(ihdr, (unsigned long)w); be32(ihdr + 4, (unsigned long)h);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = ihdr[11] = ihdr[12] = 0;
    trozo(f, "IHDR", ihdr, 13);
    trozo(f, "IDAT", z, k);
    trozo(f, "IEND", NULL, 0);
    fclose(f);
    free(raw);
    free(z);
}

static void hacer_foto(Kv *v)
{
    if (foto && !foto_hecha && v->copia) {
        int k;
        if (ctx.id == v->id && ctx.pix && ctx.pw == v->w && ctx.ph == v->h)      /* (con el menú abierto encima) */
            for (k = 0; k < v->w * v->h; k++) {
                unsigned p = ctx.pix[k], f = v->copia[k], q = 255 - (p >> 24);
                v->copia[k] = p + (((f >> 16 & 0xff) * q / 255) << 16 | ((f >> 8 & 0xff) * q / 255) << 8 | (f & 0xff) * q / 255)
                              + ((f >> 24) * q / 255 << 24);
            }
        png(foto, v->copia, v->w, v->h);
        foto_hecha = 1;
    }
}

/* ---- lo que llama el compositor (kit/dashos/ventanas.rs) ---- */

/* ---- el portapapeles del sistema para los campos de texto (Ctrl con C, X y V) ---- */
/* (débil: un DashOS de antes no la tiene) */
extern __attribute__((weak)) void dash_ui_portapapeles(size_t (*leer)(char *, size_t), void (*poner)(const char *, size_t));

static size_t portapapeles_leer(char *b, size_t max)
{
    char *t = con_sdl ? SDL_GetClipboardText() : NULL;
    size_t n;
    if (!t) return 0;
    n = strlen(t);
    if (n > max) n = max;
    memcpy(b, t, n);
    SDL_free(t);
    return n;
}

static void portapapeles_poner(const char *t, size_t n)
{
    char *c = con_sdl ? (char *)malloc(n + 1) : NULL;
    if (!c) return;
    memcpy(c, t, n);
    c[n] = 0;
    SDL_SetClipboardText(c);
    free(c);
}

static void iniciar(void)
{
    const char *e;
    if (iniciado) return;
    iniciado = 1;
    t0 = SDL_GetTicks();
    /* (SDL 3 elige X11 antes que Wayland si el compositor no tiene wp_fifo, como niri; por XWayland la pantalla completa
       se quedaba en una ventana en mosaico: Wayland primero, salvo que SDL_VIDEO_DRIVER diga otra cosa) */
    if (getenv("WAYLAND_DISPLAY") && !getenv("SDL_VIDEO_DRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
    fin_instalar();
    con_sdl = SDL_InitSubSystem(SDL_INIT_VIDEO);
    if (con_sdl && dash_ui_portapapeles) dash_ui_portapapeles(portapapeles_leer, portapapeles_poner);
    guion_leer(getenv("DASH_EVENTS"));
    foto = getenv("DASH_SHOT");
    if ((e = getenv("DASH_SHOT_MS")) && *e) foto_ms = strtol(e, NULL, 10);
}

/* ---- el tema del escritorio ---- */

void dash_kit_tema(unsigned *color, int *oscuro);

#ifndef _WIN32
/* lo poco de libdbus que hace falta, cargado al vuelo (sin cabeceras: sus tipos son opacos o de tamaño fijo) */
typedef struct { const char *name, *message; unsigned dummy; void *padding; } DbErr;
typedef struct { void *a[16]; } DbIter;                /* (DBusMessageIter mide 72 en 64 bits) */
static struct {
    int listo;
    void (*error_init)(DbErr *);
    void (*error_free)(DbErr *);
    void *(*bus_get)(int, DbErr *);
    void *(*new_call)(const char *, const char *, const char *, const char *);
    int (*append)(void *, int, ...);
    void *(*send_block)(void *, void *, int, DbErr *);
    int (*iter_init)(void *, DbIter *);
    int (*iter_type)(DbIter *);
    void (*iter_recurse)(DbIter *, DbIter *);
    void (*iter_basic)(DbIter *, void *);
    int (*iter_next)(DbIter *);
    void (*unref)(void *);
} db;

static int db_cargar(void)
{
    void *h;
    if (db.listo) return db.listo > 0;
    db.listo = -1;
    if (!(h = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL))) return 0;
#define F(campo, nombre) if (!(*(void **)&db.campo = dlsym(h, nombre))) return 0;
    F(error_init, "dbus_error_init") F(error_free, "dbus_error_free") F(bus_get, "dbus_bus_get")
    F(new_call, "dbus_message_new_method_call") F(append, "dbus_message_append_args")
    F(send_block, "dbus_connection_send_with_reply_and_block") F(iter_init, "dbus_message_iter_init")
    F(iter_type, "dbus_message_iter_get_arg_type") F(iter_recurse, "dbus_message_iter_recurse")
    F(iter_basic, "dbus_message_iter_get_basic") F(iter_next, "dbus_message_iter_next") F(unref, "dbus_message_unref")
#undef F
    db.listo = 1;
    return 1;
}

/* un ajuste del portal (org.freedesktop.portal.Settings.ReadOne): un número (tipo 'u') o tres doubles (ddd) */
static int portal_leer(const char *clave, unsigned *u, double *d)
{
    static void *con;
    DbErr err;
    DbIter it, sub;
    void *m, *r;
    const char *ns = "org.freedesktop.appearance";
    int t, ok = 0, k;
    if (!db_cargar()) return 0;
    db.error_init(&err);
    if (!con && !(con = db.bus_get(0, &err))) { db.error_free(&err); return 0; }
    if (!(m = db.new_call("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                          "org.freedesktop.portal.Settings", "ReadOne"))) return 0;
    db.append(m, 's', &ns, 's', &clave, 0);
    r = db.send_block(con, m, 300, &err);
    db.unref(m);
    if (!r) { db.error_free(&err); return 0; }
    if (db.iter_init(r, &it)) {
        while ((t = db.iter_type(&it)) == 'v') { db.iter_recurse(&it, &sub); it = sub; }
        if (t == 'u' && u) { db.iter_basic(&it, u); ok = 1; }
        else if (t == 'r' && d) {
            db.iter_recurse(&it, &sub);
            for (k = 0; k < 3 && db.iter_type(&sub) == 'd'; k++) { db.iter_basic(&sub, &d[k]); db.iter_next(&sub); }
            ok = k == 3;
        }
    }
    db.unref(r);
    return ok;
}

/* DMS: ¿está en marcha? ($XDG_RUNTIME_DIR/dms-<pid>.pid con su proceso vivo) */
static int dms_vivo(void)
{
    const char *rt = getenv("XDG_RUNTIME_DIR");
    DIR *d;
    struct dirent *f;
    int vivo = 0;
    if (!rt || !(d = opendir(rt))) return 0;
    while (!vivo && (f = readdir(d))) {
        char proc[64];
        long pid;
        if (strncmp(f->d_name, "dms-", 4) || !strstr(f->d_name, ".pid") || (pid = strtol(f->d_name + 4, NULL, 10)) <= 0) continue;
        snprintf(proc, sizeof proc, "/proc/%ld", pid);
        vivo = access(proc, F_OK) == 0;
    }
    closedir(d);
    return vivo;
}

static void dms_fichero(char *f, size_t n)
{
    const char *c = getenv("XDG_CACHE_HOME"), *h = getenv("HOME");
    if (c && *c) snprintf(f, n, "%s/DankMaterialShell/dms-colors.json", c);
    else snprintf(f, n, "%s/.cache/DankMaterialShell/dms-colors.json", h ? h : "");
}

/* el valor de texto de "clave" a partir de p (sin entender todo el JSON: el de DMS es plano y fijo) */
static const char *json_texto(const char *p, const char *clave, char *v, size_t n)
{
    char k[48];
    size_t i = 0;
    snprintf(k, sizeof k, "\"%s\"", clave);
    if (!p || !(p = strstr(p, k))) return NULL;
    p += strlen(k);
    while (*p == ' ' || *p == ':' || *p == '\n' || *p == '\t') p++;
    if (*p != '"' || !v) return p;      /* (un objeto: devuelve dónde empieza) */
    for (p++; *p && *p != '"' && i + 1 < n; p++) v[i++] = *p;
    v[i] = 0;
    return p;
}

/* los colores de DMS: 1 si los hay */
static int dms_tema(unsigned *color, int *oscuro)
{
    char f[512], modo[16] = "", prim[16] = "", *t;
    const char *p;
    FILE *fp;
    long n;
    int ok = 0;
    if (!dms_vivo()) return 0;
    dms_fichero(f, sizeof f);
    if (!(fp = fopen(f, "rb"))) return 0;
    fseek(fp, 0, SEEK_END);
    n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (n > 0 && n < 1 << 20 && (t = malloc(n + 1))) {
        t[fread(t, 1, n, fp)] = 0;
        if (json_texto(t, "mode", modo, sizeof modo) && (!strcmp(modo, "dark") || !strcmp(modo, "light")) &&
            (p = json_texto(json_texto(t, "colors", NULL, 0), modo, NULL, 0)) &&
            json_texto(p, "primary", prim, sizeof prim) && prim[0] == '#' && strlen(prim) == 7) {
            unsigned c = (unsigned)strtoul(prim + 1, NULL, 16);
            /* (un gris es el esquema monocromo de DMS: el monocromo del kit, 0xff000000, en vez de una paleta de
               Material sacada de un color sin tono) */
            *color = (c >> 16 & 0xff) == (c >> 8 & 0xff) && (c >> 8 & 0xff) == (c & 0xff) ? 0xff000000 : 0xff000000 | c;
            *oscuro = !strcmp(modo, "dark");
            ok = 1;
        }
        free(t);
    }
    fclose(fp);
    return ok;
}

/* ¿cambió el fichero de DMS desde la última vez? (se mira cada 2 s como mucho) */
static int dms_cambio(void)
{
    static time_t antes;
    static Uint64 mirado;
    struct stat st;
    char f[512];
    Uint64 ahora = SDL_GetTicks();
    if (mirado && ahora - mirado < 2000) return 0;
    mirado = ahora;
    dms_fichero(f, sizeof f);
    if (stat(f, &st)) return 0;
    if (!antes) { antes = st.st_mtime; return 0; }
    if (st.st_mtime == antes) return 0;
    antes = st.st_mtime;
    return dms_vivo();
}
#endif

void dash_kit_tema(unsigned *color, int *oscuro)
{
    const char *e = getenv("DASH_TEMA");
    *color = 0xff6750a4;
    iniciar();
    *oscuro = con_sdl && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK;
    if (e && *e) {
        *color = 0xff000000 | (unsigned)strtoul(e, NULL, 16);
        if (strstr(e, "oscuro")) *oscuro = 1;
        if (strstr(e, "claro")) *oscuro = 0;
        return;
    }
#ifdef _WIN32
    {
        DWORD v = 0, n = sizeof v;
        /* (AccentColor de DWM va en ABGR) */
        if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\DWM", "AccentColor", RRF_RT_REG_DWORD, NULL, &v, &n) == ERROR_SUCCESS)
            *color = 0xff000000 | (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff);
    }
#else
    {
        unsigned esquema;
        double d[3];
        if (dms_tema(color, oscuro)) return;
        if (portal_leer("color-scheme", &esquema, NULL) && esquema) *oscuro = esquema == 1;
        if (portal_leer("accent-color", NULL, d) && d[0] >= 0 && d[0] <= 1 && d[1] >= 0 && d[1] <= 1 && d[2] >= 0 && d[2] <= 1)
            *color = 0xff000000 | (unsigned)(d[0] * 255 + .5) << 16 | (unsigned)(d[1] * 255 + .5) << 8 | (unsigned)(d[2] * 255 + .5);
    }
#endif
}

static Kv *de(unsigned id)
{
    Kv *v;
    for (v = ventanas; v; v = v->sig)
        if (v->id == id) return v;
    return NULL;
}

/* De qué ventana del programa es cada una del compositor: la que se estaba abriendo cuando la pidió */
static struct Nueva { unsigned id; int programa; struct Nueva *sig; } *nuevas;
static int abriendo;

void dash_kit_abre_de(int programa) { abriendo = programa; }

void dash_kit_ventana_nueva(unsigned id)
{
    struct Nueva *n = abriendo ? malloc(sizeof *n) : NULL;
    if (!n) return;
    n->id = id;
    n->programa = abriendo;
    n->sig = nuevas;
    nuevas = n;
}

static int nueva_de(unsigned id)
{
    struct Nueva **p, *n;
    int programa = 0;
    for (p = &nuevas; (n = *p); p = &n->sig)
        if (n->id == id) {
            programa = n->programa;
            *p = n->sig;
            free(n);
            break;
        }
    return programa;
}

static void presenta(Kv *v)
{
    SDL_FRect d = { 0, 0, (float)v->w, (float)v->h };
    if (!v->ren || !v->tex) return;
    SDL_RenderClear(v->ren);
    /* (a su tamaño, sin estirar: si la ventana aún no tiene el del kit, se recorta o sobra, no se deforma) */
    SDL_RenderTexture(v->ren, v->tex, NULL, &d);
    if (ctx.id == v->id && ctx.tex) SDL_RenderTexture(v->ren, ctx.tex, NULL, &d);
    SDL_RenderPresent(v->ren);
}

static void ctx_fin(void)
{
    Kv *v = de(ctx.id);
    ctx.id = 0;
    ctx.izquierdo = ctx.sujeto = 0;
    if (ctx.tex) SDL_DestroyTexture(ctx.tex);
    ctx.tex = NULL;
    free(ctx.pix);
    ctx.pix = NULL;
    dash_ctx_cierra();
    if (v) presenta(v);
}

static void ctx_pinta(void)
{
    Kv *v = de(ctx.id);
    if (!v || !ctx.pix) return;
    dash_ctx_pinta(ctx.pix, ctx.pw, ctx.ph);
    if (v->ren && !ctx.tex) {
        ctx.tex = SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, ctx.pw, ctx.ph);
        if (ctx.tex) SDL_SetTextureBlendMode(ctx.tex, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    }
    if (ctx.tex) SDL_UpdateTexture(ctx.tex, NULL, ctx.pix, ctx.pw * 4);
    presenta(v);
    if (foto && foto_ms >= 0 && t_primera && (long)(SDL_GetTicks() - t_primera) >= foto_ms) hacer_foto(v);
}

/* Lo que dijo el menú de un evento: el número de lo elegido, -1 si hay que repintarlo */
static void ctx_hecho(int r)
{
    if (r > 0) {
        ctx.elegido = r;
        __atomic_store_n(&despierto, 1, __ATOMIC_SEQ_CST);
    }
    if (!dash_ctx_abierto()) ctx_fin();
    else if (r) ctx_pinta();
}

/* Un evento de la ventana `id` antes de ir al kit: 1 si es del menú abierto */
static int ctx_filtra(int tipo, unsigned id, int a, int b)
{
    static int x, y;              /* el ratón, donde sea */
    if (tipo == EV_MUEVE) { x = a; y = b; }
    if (tipo == EV_BOTON && !b && (ctx.traga & 1 << a)) {
        ctx.traga &= ~(1 << a);
        if (ctx.id == id) {
            ctx.izquierdo = 0;
            ctx_hecho(dash_ctx_raton(x, y, 0));
        }
        return 1;
    }
    if (tipo == EV_TECLA && !b && a >= 0 && a < 256 && (ctx.teclas[a >> 3] & 1 << (a & 7))) {
        ctx.teclas[a >> 3] &= ~(1 << (a & 7));
        if (ctx.id == id) dash_ctx_tecla(a, 0);
        return 1;
    }
    if (ctx.id && ctx.id != id) {
        if (tipo == EV_BOTON && b) ctx_fin();                    /* (un clic en otra ventana lo cierra) */
    } else if (ctx.id) switch (tipo) {
        case EV_MUEVE:
            if (ctx.sujeto == 1 && (abs(a - ctx.x) > 4 || abs(b - ctx.y) > 4)) ctx.sujeto = 2;
            ctx_hecho(dash_ctx_raton(a, b, ctx.izquierdo));
            return 1;
        case EV_BOTON:
            if (a == 3 && !b) {
                /* soltar el botón que lo abrió: sin moverse, se queda abierto; si no, elige lo que haya debajo */
                int s = ctx.sujeto;
                ctx.sujeto = 0;
                if (s != 2) return 0;
                ctx_hecho(dash_ctx_raton(x, y, 1));
                if (ctx.id) ctx_hecho(dash_ctx_raton(x, y, 0));
                return 0;
            }
            ctx.izquierdo = 1;
            ctx_hecho(dash_ctx_raton(x, y, 1));
            /* (el derecho fuera del menú lo cierra y sigue abajo como la primera vez: abre otro ahí) */
            if (a == 3 && !ctx.id) break;
            ctx.traga |= 1 << a;
            return 1;
        case EV_RUEDA:
            ctx_hecho(dash_ctx_rueda(x, y, -a));
            return 1;
        case EV_TECLA:
            if (!b) { dash_ctx_tecla(a, 0); return 0; }
            if (a >= 0 && a < 256) ctx.teclas[a >> 3] |= 1 << (a & 7);
            ctx_hecho(dash_ctx_tecla(a, 1));
            return 1;
        case EV_SALE:
            ctx_hecho(dash_ctx_raton(-1, -1, ctx.izquierdo));
            return 0;
        case EV_FOCO:
            if (!a) ctx_fin();
            return 0;
        case EV_CERRAR: case EV_TAMANO:
            ctx_fin();
            return 0;
        }
    if (tipo == EV_BOTON && a == 3) {
        if (b) {
            ctx.hay = 1; ctx.suelto = 0;
            ctx.px = x; ctx.py = y; ctx.en = id;
            ctx.cuando = SDL_GetTicks();
            __atomic_store_n(&despierto, 1, __ATOMIC_SEQ_CST);
        } else ctx.suelto = 1;
    }
    return 0;
}

/* Para el programa: hay menús contextuales; la pulsación por atender (la ventana del programa, o 0), y sin atender en
   medio segundo se olvida (llegó durante una pregunta); abre ahí el menú llenado con dash_ctx_*; y lo elegido */
void dash_kit_menu_activa(void) { ctx.activo = 1; }

int dash_kit_menu_pide(int *px, int *py)
{
    Kv *v = ctx.hay ? de(ctx.en) : NULL;
    ctx.hay = 0;
    if (!v || SDL_GetTicks() - ctx.cuando > 500) return 0;
    *px = ctx.px;
    *py = ctx.py;
    return v->programa;
}

int dash_kit_menu_abre(void)
{
    Kv *v = de(ctx.en);
    unsigned color;
    int oscuro;
    if (ctx.id) ctx_fin();
    if (!v) return 0;
    dash_kit_tema(&color, &oscuro);
    if (!dash_ctx_abre(v->w, v->h, ctx.px, ctx.py, color, oscuro)) return 0;
    if (!(ctx.pix = malloc((size_t)v->w * v->h * 4))) { dash_ctx_cierra(); return 0; }
    ctx.pw = v->w;
    ctx.ph = v->h;
    ctx.id = v->id;
    ctx.x = ctx.px;
    ctx.y = ctx.py;
    ctx.sujeto = !ctx.suelto;
    ctx_pinta();
    return 1;
}

int dash_kit_menu_elegido(void)
{
    int n = ctx.elegido;
    ctx.elegido = 0;
    return n;
}

static Kv *de_sdl(SDL_WindowID w)
{
    Kv *v;
    for (v = ventanas; v; v = v->sig)
        if (v->sdl && SDL_GetWindowID(v->sdl) == w) return v;
    return NULL;
}

/* El tamaño de la siguiente ventana que se abre, en % de la zona útil de la pantalla (mui_window_size); 0: el suyo */
static int tam_pw, tam_ph;
void dash_kit_tam_siguiente(int pw, int ph)
{
    tam_pw = pw;
    tam_ph = ph;
}

int dash_kit_ventana_abre(unsigned id, int w, int h, const char *titulo, size_t n)
{
    Kv *v;
    char t[256];
    int qw = 0, qh = 0;
    iniciar();
    if (!(v = calloc(1, sizeof *v))) return 0;
    if (n >= sizeof t) n = sizeof t - 1;
    memcpy(t, titulo, n);
    t[n] = 0;
    v->id = id;
    v->programa = nueva_de(id);
    v->w = w;
    v->h = h;
    if (con_sdl && tam_pw > 0) {
        SDL_Rect r;
        if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &r)) {
            qw = r.w * tam_pw / 100;
            qh = r.h * tam_ph / 100;
        }
        tam_pw = tam_ph = 0;
    }
    /* (se puede cambiar de tamaño: el compositor se lo dice al kit, que recoloca) */
    if (con_sdl && (v->sdl = SDL_CreateWindow(t, w, h, SDL_WINDOW_RESIZABLE))) {
        v->ren = SDL_CreateRenderer(v->sdl, NULL);
        SDL_SetWindowMinimumSize(v->sdl, w, h);
        SDL_StartTextInput(v->sdl);
    }
    v->sig = ventanas;
    ventanas = v;
    if (!t_primera) t_primera = SDL_GetTicks();
    meter(EV_FOCO, id, 1, 0, 0);
    if (qw > w || qh > h) {        /* (el tamaño pedido: como si la hubiera agrandado quien la usa) */
        v->crece = 1;
        meter(EV_TAMANO, id, qw > w ? qw : w, qh > h ? qh : h, 0);
    }
    return 1;
}

void dash_kit_ventana_titulo(unsigned id, const char *titulo, size_t n)
{
    Kv *v = de(id);
    char t[256];
    if (!v || !v->sdl) return;
    if (n >= sizeof t) n = sizeof t - 1;
    memcpy(t, titulo, n);
    t[n] = 0;
    SDL_SetWindowTitle(v->sdl, t);
}

void dash_kit_ventana_pinta(unsigned id, const unsigned *px, int w, int h, int paso, const int *rects, int n)
{
    Kv *v = de(id);
    int y, k;
    if (!v) return;
    if (v->crece && v->sdl && (v->w != w || v->h != h)) {
        v->crece = 0;
        SDL_SetWindowSize(v->sdl, w, h);
        SDL_SetWindowPosition(v->sdl, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        SDL_SyncWindow(v->sdl);    /* (X sin gestor de ventanas lo hace después: una carrera con el pintado) */
    }
    /* lo que cambió: los `n` rectángulos (dentro de la ventana) o, con n = 0 o un tamaño nuevo, todo */
    if (v->w != w || v->h != h) {
        free(v->copia);
        v->copia = NULL;
        v->w = w;
        v->h = h;
        n = 0;
    }
    if (n <= 0) {
        static int todo[4];
        todo[0] = 0; todo[1] = 0; todo[2] = w; todo[3] = h;
        rects = todo;
        n = 1;
    }
    /* la copia, solo para la foto (DASH_SHOT) */
    if (foto && !foto_hecha) {
        if (!v->copia) {
            v->copia = malloc((size_t)w * h * 4);
            if (v->copia) {
                static int todo[4];
                todo[2] = w; todo[3] = h;
                rects = todo;
                n = 1;
            }
        }
        if (v->copia)
            for (k = 0; k < n; k++) {
                int x0 = rects[4 * k] < 0 ? 0 : rects[4 * k], y0 = rects[4 * k + 1] < 0 ? 0 : rects[4 * k + 1];
                int x1 = rects[4 * k] + rects[4 * k + 2], y1 = rects[4 * k + 1] + rects[4 * k + 3];
                if (x1 > w) x1 = w;
                if (y1 > h) y1 = h;
                for (y = y0; y < y1 && x1 > x0; y++)
                    memcpy(v->copia + (size_t)y * w + x0, (const char *)px + (size_t)y * paso + (size_t)x0 * 4, (size_t)(x1 - x0) * 4);
            }
    }
    if (foto && foto_ms >= 0 && !foto_hecha && t_primera && (long)(SDL_GetTicks() - t_primera) >= foto_ms) hacer_foto(v);
    if (!v->ren) return;
    if (!v->tex || v->tw != w || v->th != h) {
        if (v->tex) SDL_DestroyTexture(v->tex);
        v->tex = SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        v->tw = w;
        v->th = h;
        if (!v->tex) return;
        SDL_UpdateTexture(v->tex, NULL, px, paso);
        n = 0;
    }
    for (k = 0; k < n; k++) {
        SDL_Rect r = { rects[4 * k], rects[4 * k + 1], rects[4 * k + 2], rects[4 * k + 3] };
        if (r.x < 0) { r.w += r.x; r.x = 0; }
        if (r.y < 0) { r.h += r.y; r.y = 0; }
        if (r.x + r.w > w) r.w = w - r.x;
        if (r.y + r.h > h) r.h = h - r.y;
        if (r.w > 0 && r.h > 0)
            SDL_UpdateTexture(v->tex, &r, (const char *)px + (size_t)r.y * paso + (size_t)r.x * 4, paso);
    }
    presenta(v);
}

void dash_kit_ventana_cierra(unsigned id)
{
    Kv **p, *v;
    if (ctx.id == id) ctx_fin();
    nueva_de(id);
    for (p = &ventanas; (v = *p); p = &v->sig)
        if (v->id == id) {
            if (!v->sig) hacer_foto(v);                 /* (la primera) */
            *p = v->sig;
            if (v->tex) SDL_DestroyTexture(v->tex);
            if (v->ren) SDL_DestroyRenderer(v->ren);
            if (v->sdl) SDL_DestroyWindow(v->sdl);
            free(v->copia);
            free(v);
            return;
        }
}

/* Otro hilo despertó al programa (Signal de amiga_gui.c, con un SDL_EVENT_USER): la espera con plazo del kit
   (dash_ui_wait_event_until) vuelve para que el programa mire sus señales. También lo despiertan el botón derecho y
   lo elegido en un menú contextual */
int dash_kit_despierto(void)
{
    return __atomic_exchange_n(&despierto, 0, __ATOMIC_SEQ_CST);
}

static void de_sdl_evento(const SDL_Event *e)
{
    Kv *v;
    if (e->type >= SDL_EVENT_USER && e->type <= SDL_EVENT_LAST) {
        __atomic_store_n(&despierto, 1, __ATOMIC_SEQ_CST);
        return;
    }
    switch (e->type) {
    case SDL_EVENT_MOUSE_MOTION:
        if ((v = de_sdl(e->motion.windowID))) meter(EV_MUEVE, v->id, (int)e->motion.x, (int)e->motion.y, 0);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if ((v = de_sdl(e->button.windowID))) {
            meter(EV_MUEVE, v->id, (int)e->button.x, (int)e->button.y, 0);
            meter(EV_BOTON, v->id, e->button.button == SDL_BUTTON_RIGHT ? 3 : e->button.button == SDL_BUTTON_MIDDLE ? 2 : 1,
                  e->type == SDL_EVENT_MOUSE_BUTTON_DOWN, 0);
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if ((v = de_sdl(e->wheel.windowID))) rueda(v, e->wheel.y);
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        int k = evdev(e->key.scancode, e->key.key);
        if (k && (v = de_sdl(e->key.windowID))) meter(EV_TECLA, v->id, k, e->type == SDL_EVENT_KEY_DOWN, 0);
        break;
    }
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if ((v = de_sdl(e->window.windowID))) meter(EV_CERRAR, v->id, 0, 0, 0);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        if ((v = de_sdl(e->window.windowID))) meter(EV_FOCO, v->id, e->type == SDL_EVENT_WINDOW_FOCUS_GAINED, 0, 0);
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        if ((v = de_sdl(e->window.windowID))) meter(EV_SALE, v->id, 0, 0, 0);
        break;
    case SDL_EVENT_WINDOW_RESIZED:
        if ((v = de_sdl(e->window.windowID)) && (e->window.data1 != v->w || e->window.data2 != v->h))
            meter(EV_TAMANO, v->id, e->window.data1, e->window.data2, 0);
        break;
    case SDL_EVENT_SYSTEM_THEME_CHANGED: {
        unsigned color;
        int oscuro;
        dash_kit_tema(&color, &oscuro);
        meter(EV_TEMA, 0, (int)color, oscuro, 0);
        break;
    }
    }
}

int dash_kit_evento(unsigned long long espera_us, int *ev)
{
    SDL_Event e;
    iniciar();
    for (;;) {
        if (c_ini != c_fin) {
            memcpy(ev, cola[c_ini], sizeof cola[0]);
            c_ini = (c_ini + 1) % MAX_COLA;
            return 1;
        }
        guion_mirar();
        if (fin_pedido()) {
            /* SIGTERM o SIGINT (senal_fin.h): como cerrar cada ventana */
            Kv *k;
            for (k = ventanas; k; k = k->sig) meter(EV_CERRAR, k->id, 0, 0, 0);
            if (c_ini != c_fin) continue;
        }
#ifndef _WIN32
        if (con_sdl && dms_cambio()) {
            unsigned color;
            int oscuro;
            dash_kit_tema(&color, &oscuro);
            meter(EV_TEMA, 0, (int)color, oscuro, 0);
        }
#endif
        if (c_ini != c_fin) continue;
        if (con_sdl) {
            int ms = (int)(espera_us / 1000);
            /* (con guion, se despierta a tiempo para su siguiente paso) */
            if (i_guion < n_guion && t_primera) {
                long falta = (long)guion[i_guion].ms - (long)(SDL_GetTicks() - t_primera);
                if (falta < ms) ms = falta < 0 ? 0 : (int)falta;
            }
            if (ms > 0 ? SDL_WaitEventTimeout(&e, ms) : SDL_PollEvent(&e)) {
                de_sdl_evento(&e);
                while (SDL_PollEvent(&e)) de_sdl_evento(&e);
                espera_us = 0;
                continue;
            }
            guion_mirar();
            if (c_ini != c_fin) continue;
            return 0;
        }
        if (espera_us) SDL_Delay((Uint32)(espera_us / 1000));
        guion_mirar();
        if (c_ini == c_fin) return 0;
    }
}

/* ---- lo demás que pide la imitación de DashOS (kit/dashos/lib.rs) ---- */

void dash_kit_linea(const char *p, size_t n)
{
    if (getenv("DASH_UI_DEPURA")) fwrite(p, 1, n, stderr);
}

void dash_kit_dormir_us(unsigned long long us) { SDL_DelayNS((Uint64)us * 1000); }

unsigned long long dash_kit_ms(void) { return (unsigned long long)SDL_GetTicks(); }

/* la memoria de una ventana, donde la quiere kit-c (una dirección fija, lejos del montón) */
int dash_kit_proyectar(size_t va, size_t tam)
{
#ifdef _WIN32
    return VirtualAlloc((void *)va, tam, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) == (void *)va ? 0 : -1;
#else
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE MAP_FIXED
#endif
    void *p = mmap((void *)va, tam, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    return p == (void *)va ? 0 : -1;
#endif
}

void dash_kit_quitar(size_t va, size_t tam)
{
#ifdef _WIN32
    (void)tam;
    VirtualFree((void *)va, 0, MEM_RELEASE);
#else
    munmap((void *)va, tam);
#endif
}

/* el core y el alloc de Rust que vienen hechos se compilaron para deshacer la pila en un pánico; kit-c no lo hace
   (panic = "abort"), pero sus objetos aún nombran la rutina: una que no se llama nunca */
void rust_eh_personality(void) {}
