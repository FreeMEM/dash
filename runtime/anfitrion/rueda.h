/* La rueda del ratón en muescas enteras, para amiga/amiga_gui.c y kit_ventanas.c. Un panel táctil o una rueda fina
   mandan trozos de muesca (wheel.y = 0,1...) y antes cada trozo contaba como una entera; al girar deprisa, en cambio,
   llegan varias en un evento (wheel.y = 3) y contaban como una. Se suman, y el resto espera al evento siguiente. */
#ifndef DASH_RUEDA_H
#define DASH_RUEDA_H

#define RUEDA_TOPE 20               /* muescas de un evento, como mucho */
#define RUEDA_OLVIDO 1000UL         /* ms quieta: lo que quedara a medias ya no cuenta */

/* y: el wheel.y de SDL (hacia arriba, positivo); ahora: el reloj, en ms. Las muescas que ya están enteras, con signo */
static int rueda_muescas(float y, unsigned long ahora)
{
    static float resto = 0.0f;
    static unsigned long antes = 0;
    int n;
    if (!(y > -1000.0f && y < 1000.0f)) return 0;       /* (ni infinitos ni NaN) */
    if (ahora - antes > RUEDA_OLVIDO || (y > 0.0f && resto < 0.0f) || (y < 0.0f && resto > 0.0f)) resto = 0.0f;
    antes = ahora;
    resto += y;
    n = (int)(resto + (resto > 0.0f ? 0.001f : -0.001f));   /* (diez veces 0,1 no llega a 1 justo) */
    resto -= (float)n;
    if ((resto > 0.0f) != (y > 0.0f)) resto = 0.0f;
    return n > RUEDA_TOPE ? RUEDA_TOPE : n < -RUEDA_TOPE ? -RUEDA_TOPE : n;
}
#endif
