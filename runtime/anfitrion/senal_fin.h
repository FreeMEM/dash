/* SIGTERM y SIGINT (kill, Ctrl+C en la terminal) en un programa con ventanas de SDL (amiga/amiga_gui.c, kit_ventanas.c):
   acaban el programa como cerrar sus ventanas, con su limpieza normal; el segundo lo acaba ya, sin esperar.

   SDL_Init pone sus propios manejadores de esas dos señales, que solo dejan un SDL_EVENT_QUIT en la cola: nadie lo
   atendía y el programa seguía (solo acababa con kill -9). Se le dice a SDL que no los ponga y se ponen estos, que
   solo cuentan la señal (SA_RESETHAND: la siguiente ya es la de siempre); quien bombea los eventos lo mira con
   fin_pedido() y manda el cierre a sus ventanas. Una señal que ya tenía otro dueño o se ignoraba (un programa en
   segundo plano ignora SIGINT) se deja como estaba. Si en 2 s nadie la atendió (el programa calcula sin mirar sus
   eventos), acaba como siempre con esa señal.

   Lo incluyen los dos ficheros; el contador es uno solo (weak) y cada uno lleva la cuenta de lo que ya vio. */
#ifndef DASH_SENAL_FIN_H
#define DASH_SENAL_FIN_H
#if !defined(_WIN32) && !defined(DASH_SIN_SDL)
#include <signal.h>
#include <string.h>
#include <unistd.h>

__attribute__((weak)) volatile sig_atomic_t dash_fin_senales = 0;      /* las que llegaron */
__attribute__((weak)) volatile sig_atomic_t dash_fin_atendidas = 0;    /* las que vio quien bombea */
__attribute__((weak)) volatile sig_atomic_t dash_fin_cual = 0;         /* la última */

/* (SIGALRM, a los 2 s de la señal) */
__attribute__((weak)) void dash_fin_plazo(int s)
{
    (void)s;
    if (dash_fin_atendidas != dash_fin_senales) {
        signal(dash_fin_cual, SIG_DFL);
        raise(dash_fin_cual);
    }
}

__attribute__((weak)) void dash_fin_manejador(int s)
{
    struct sigaction sa;
    dash_fin_cual = s;
    dash_fin_senales++;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = dash_fin_plazo;
    sa.sa_flags = SA_RESETHAND;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);
    alarm(2);
}

/* antes de SDL_Init o SDL_InitSubSystem */
static void fin_instalar(void)
{
    static const int senales[2] = {SIGINT, SIGTERM};
    int i;
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    for (i = 0; i < 2; i++) {
        struct sigaction viejo, sa;
        if (sigaction(senales[i], NULL, &viejo) || viejo.sa_handler != SIG_DFL) continue;
        memset(&sa, 0, sizeof sa);
        sa.sa_handler = dash_fin_manejador;
        sa.sa_flags = SA_RESETHAND;
        sigemptyset(&sa.sa_mask);
        sigaction(senales[i], &sa, NULL);
    }
}

/* 1 si llegó una señal desde la última vez que se miró aquí */
static int fin_pedido(void)
{
    static sig_atomic_t visto = 0;
    if (dash_fin_senales == visto) return 0;
    visto = dash_fin_senales;
    dash_fin_atendidas = visto;
    return 1;
}
#else
static void fin_instalar(void) {}
static int fin_pedido(void) { return 0; }
#endif
#endif
