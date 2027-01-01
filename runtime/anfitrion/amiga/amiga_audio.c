/* Dash en un escritorio (Dash 3.0, E12e; docs/DASH3_LOOP.md): los cuatro canales de Paula sobre SDL3.

   En el Amiga, sound_play, sound_fx, sound_loop y tone_play mandan un CMD_WRITE a audio.device: muestras de 8 bits
   con signo, un periodo (frecuencia = 3546895 / periodo, el reloj PAL), un volumen de 0 a 64 y cuántas vueltas
   (0, sin fin). Aquí cada canal lee sus muestras al ritmo de su periodo y la mezcla sale por una corriente de SDL3
   (estéreo, 16 bits, 48000 Hz). Como Paula: sin interpolar (cada muestra se mantiene hasta la siguiente), y los
   canales 0 y 3 a la izquierda, 1 y 2 a la derecha (con un 25 % del otro lado, que con auriculares no canse).

   Los datos no se copian: el runtime de Dash los tiene hasta que el canal para (sound_free para antes). Sin sonido
   (SDL no lo abre: SDL_AUDIO_DRIVER=dummy lo deja abrir sin tarjeta) todo se hace igual, pero el tiempo de cada
   sonido no se cuenta: dash_paula_sonando da 0. */
#ifdef DASH_SIN_SDL                 /* DashOS: la corriente de sdl_kit.c, el servicio de sonido (kit-c) */
#include "sdl_nada.h"
#else
#include <SDL3/SDL.h>
#endif
#include <stdlib.h>
#include <string.h>
#include "amiga_audio.h"

#define FREC 48000

typedef struct {
    const signed char *datos;
    long largo;                 /* en muestras (par) */
    unsigned long long pos;     /* en muestras, coma fija de 32 bits */
    unsigned long long paso;    /* cuánto avanza por muestra de salida */
    long vueltas;               /* las que faltan; 0, sin fin */
    int volumen;                /* 0..64 */
    int activo;
} Canal;

static Canal canales[4];
static SDL_AudioStream *corriente = NULL;
static int intentado = 0;

static unsigned long long paso_de(long periodo)
{
    if (periodo < 124) periodo = 124;
    return (((unsigned long long)DASH_PAULA_RELOJ << 32) / (unsigned long long)periodo) / FREC;
}

/* La salida seguida: un anillo de un segundo que el programa llena y el hilo del sonido vacía, los dos con la corriente
   cerrada a los demás (SDL_LockAudioStream; el hilo ya la tiene cogida cuando llama a rellenar). Se lee a su ritmo, con
   una recta entre cada dos cuadros: sin eso, pasar de 22050 a 48000 chirría. */
#define RITMO_MIN 4000
#define RITMO_MAX 96000
static Sint16 *anillo = NULL;
static long a_caben = 0, a_lee = 0, a_hay = 0;      /* en cuadros */
static unsigned long a_parte = 0, a_paso = 0;       /* lo andado entre dos cuadros y lo que se anda, por 65536 */

static void junta_seguido(long lado[2])
{
    const Sint16 *uno, *otro;
    int c;
    if (a_hay <= 0) return;
    uno = anillo + 2 * a_lee;
    otro = a_hay > 1 ? anillo + 2 * ((a_lee + 1) % a_caben) : uno;
    for (c = 0; c < 2; c++) lado[c] = uno[c] + (((long)otro[c] - uno[c]) * (long)(a_parte >> 1)) / 32768;
    for (a_parte += a_paso; a_parte >= 65536 && a_hay > 0; a_parte -= 65536) {
        a_lee = (a_lee + 1) % a_caben;
        a_hay--;
    }
    if (a_hay <= 0) a_parte = 0;
}

static Sint16 recorta(long x)
{
    return (Sint16)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
}

static void SDLCALL rellenar(void *dato, SDL_AudioStream *s, int falta, int total)
{
    Sint16 trozo[2 * 512];
    (void)dato; (void)total;
    while (falta > 0) {
        int n = falta / 4 < 512 ? falta / 4 : 512, i, c;
        if (n <= 0) n = 1;
        for (i = 0; i < n; i++) {
            long lado[2] = { 0, 0 }, suyo[2] = { 0, 0 };
            for (c = 0; c < 4; c++) {
                Canal *k = &canales[c];
                long m;
                if (!k->activo) continue;
                m = (long)k->datos[k->pos >> 32] * k->volumen;        /* -8192..8128 */
                lado[c == 0 || c == 3 ? 0 : 1] += m;
                k->pos += k->paso;
                if ((long)(k->pos >> 32) >= k->largo) {
                    k->pos -= (unsigned long long)k->largo << 32;
                    if (k->vueltas > 0 && --k->vueltas == 0) k->activo = 0;
                }
            }
            /* (dos canales por lado: hasta ±16384; 75 % de su lado y 25 % del otro, y a 16 bits) */
            junta_seguido(suyo);
            trozo[2 * i] = recorta((lado[0] * 3 + lado[1]) / 2 + suyo[0]);
            trozo[2 * i + 1] = recorta((lado[1] * 3 + lado[0]) / 2 + suyo[1]);
        }
        SDL_PutAudioStreamData(s, trozo, n * 4);
        falta -= n * 4;
    }
}

int dash_paula_abrir(void)
{
    SDL_AudioSpec spec;
    if (corriente) return 1;
    if (intentado) return 0;
    intentado = 1;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return 0;
    spec.format = SDL_AUDIO_S16;
    spec.channels = 2;
    spec.freq = FREC;
    corriente = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, rellenar, NULL);
    if (!corriente) return 0;
    SDL_ResumeAudioStreamDevice(corriente);
    return 1;
}

void dash_paula_tocar(int canal, const signed char *datos, long largo, long periodo, long vueltas, int volumen)
{
    Canal *k;
    if (canal < 0 || canal > 3 || !datos || largo < 2) return;
    dash_paula_abrir();
    if (corriente) SDL_LockAudioStream(corriente);
    k = &canales[canal];
    k->datos = datos;
    k->largo = largo & ~1L;
    k->pos = 0;
    k->paso = paso_de(periodo);
    k->vueltas = vueltas < 0 ? 1 : vueltas;
    k->volumen = volumen < 0 ? 0 : volumen > 64 ? 64 : volumen;
    k->activo = corriente != NULL;
    if (corriente) SDL_UnlockAudioStream(corriente);
}

void dash_paula_parar(int canal)
{
    if (canal < 0 || canal > 3) return;
    if (corriente) SDL_LockAudioStream(corriente);
    canales[canal].activo = 0;
    if (corriente) SDL_UnlockAudioStream(corriente);
}

int dash_paula_sonando(int canal)
{
    return canal >= 0 && canal <= 3 && canales[canal].activo;
}

void dash_paula_cambiar(int canal, long periodo, int volumen)
{
    if (canal < 0 || canal > 3) return;
    if (corriente) SDL_LockAudioStream(corriente);
    canales[canal].paso = paso_de(periodo);
    canales[canal].volumen = volumen < 0 ? 0 : volumen > 64 ? 64 : volumen;
    if (corriente) SDL_UnlockAudioStream(corriente);
}

void dash_paula_cerrar(void)
{
    int c;
    if (corriente) {
        SDL_DestroyAudioStream(corriente);     /* (cierra también el dispositivo que abrió) */
        corriente = NULL;
    }
    for (c = 0; c < 4; c++) canales[c].activo = 0;
    free(anillo);               /* (ya sin hilo que lo lea) */
    anillo = NULL;
    a_caben = a_lee = a_hay = 0;
}

int dash_seguido_abrir(long ritmo)
{
    Sint16 *nuevo;
    if (ritmo < RITMO_MIN || ritmo > RITMO_MAX || !dash_paula_abrir()) return 0;
    if (!(nuevo = calloc((size_t)ritmo, 2 * sizeof *nuevo))) return 0;
    dash_seguido_cerrar();
    SDL_LockAudioStream(corriente);
    anillo = nuevo;
    a_caben = ritmo;
    a_lee = a_hay = 0;
    a_parte = 0;
    a_paso = (unsigned long)(((unsigned long long)ritmo << 16) / FREC);
    SDL_UnlockAudioStream(corriente);
    return 1;
}

long dash_seguido_escribir(const unsigned char *datos, long cuadros)
{
    long i, pone;
    if (!datos || cuadros <= 0 || !corriente || !anillo) return 0;
    SDL_LockAudioStream(corriente);
    if (cuadros > a_caben - a_hay) cuadros = a_caben - a_hay;
    pone = (a_lee + a_hay) % a_caben;
    for (i = 0; i < 2 * cuadros; i++, datos += 2) {
        anillo[2 * pone + (i & 1)] = (Sint16)((unsigned)datos[0] << 8 | datos[1]);
        if (i & 1) pone = (pone + 1) % a_caben;
    }
    a_hay += cuadros;
    SDL_UnlockAudioStream(corriente);
    return cuadros;
}

long dash_seguido_faltan(void)
{
    long n;
    if (!corriente || !anillo) return 0;
    SDL_LockAudioStream(corriente);
    n = a_hay;
    SDL_UnlockAudioStream(corriente);
    return n;
}

void dash_seguido_cerrar(void)
{
    Sint16 *viejo;
    if (!anillo) return;
    if (corriente) SDL_LockAudioStream(corriente);
    viejo = anillo;
    anillo = NULL;
    a_caben = a_lee = a_hay = 0;
    if (corriente) SDL_UnlockAudioStream(corriente);
    free(viejo);
}
