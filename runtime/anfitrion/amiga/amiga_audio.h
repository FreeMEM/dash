/* Dash en un escritorio (Dash 3.0, E12e): el sonido del Amiga (audio.device, los cuatro canales de Paula) sobre SDL3.
   Lo usa el SOUND_RUNTIME del escritorio (compiler/codegen.py, HOST_SOUND_RUNTIME); amiga_audio.c lo explica. */
#ifndef AMIGA_AUDIO_H
#define AMIGA_AUDIO_H
#if !defined(_DASH_DASHOS) && !defined(DASH_SIN_SDL)   /* (en DashOS, sdl_kit.c sobre kit-c) */
#pragma comment(lib, "SDL3")
#endif

#define DASH_PAULA_RELOJ 3546895L      /* el reloj de Paula en un Amiga PAL: frecuencia = reloj / periodo */

int dash_paula_abrir(void);                                   /* 1 si hay sonido (se abre una vez) */
void dash_paula_tocar(int canal, const signed char *datos, long largo, long periodo, long vueltas, int volumen);
void dash_paula_parar(int canal);
int dash_paula_sonando(int canal);
void dash_paula_cambiar(int canal, long periodo, int volumen);   /* ADCMD_PERVOL */
void dash_paula_cerrar(void);

/* La salida seguida (sound_stream_*): lo que el programa calcula, en estéreo de 16 bits (big-endian, como lo deja
   buffer_set_word), detrás de lo que falta por sonar. Una sola, y cabe un segundo. */
int dash_seguido_abrir(long ritmo);
long dash_seguido_escribir(const unsigned char *datos, long cuadros);
long dash_seguido_faltan(void);
void dash_seguido_cerrar(void);

#endif
