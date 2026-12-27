/* Variables que ya se sabe que no son nil: la segunda p.campo seguida no mira p otra vez. gen68k.c lo incluye antes de
   los ficheros de cada procesador.

   nn_cur dice qué variables locales no son nil en el punto que se genera. Se aprende de una comprobación (p.campo) y
   de una condición (if p != nil), y se olvida al asignar la variable. Cada etiqueta junta lo que se sabe en cada salto
   que llega a ella (solo queda lo que saben todos). A la de un bucle se salta también desde más abajo, y al ponerla eso
   aún no se ha visto: nn_loop olvida antes las variables que el cuerpo asigna, y cada salto hacia atrás comprueba que
   trae todo lo que la etiqueta dio por sabido. Si alguno no, nn_bad: la función se genera otra vez sin nada de esto. */
#define NN_ALL (~(uint64_t)0)
#define NN_MAX 62
static uint64_t nn_cur, nn_last;                       /* NN_ALL: aquí no se llega (después de un salto) */
static int nn_slots[NN_MAX], nn_n;                     /* el hueco (slot) de cada bit */
static int nn_on, nn_bad;
static struct { uint64_t *in, *def; int cap; } nn_lab; /* de cada etiqueta: lo que traen los saltos, y lo que valía */

static void nn_label_new(int l)
{
    if (l >= nn_lab.cap) {
        nn_lab.cap = nn_lab.cap ? nn_lab.cap * 2 : 1024;
        if (nn_lab.cap <= l) nn_lab.cap = l + 1;
        nn_lab.in = xrealloc(nn_lab.in, sizeof(uint64_t) * nn_lab.cap);
        nn_lab.def = xrealloc(nn_lab.def, sizeof(uint64_t) * nn_lab.cap);
    }
    nn_lab.in[l] = NN_ALL;
    nn_lab.def[l] = 0;
}

/* un salto a l desde aquí (real 0: su dirección va a una tabla o a una llamada, y se puede llegar desde cualquier sitio) */
static void nn_jump(int l, int real)
{
    if (nn_lab.def[l] & ~nn_cur) nn_bad = 1;
    nn_lab.in[l] &= real ? nn_cur : 0;
}

static void nn_dead(void)                              /* después de un salto sin condición */
{
    if (nn_cur != NN_ALL) nn_last = nn_cur;
    nn_cur = NN_ALL;
}

static void nn_label(int l)
{
    uint64_t in = nn_lab.in[l];
    nn_cur = nn_cur == NN_ALL && in == NN_ALL ? 0 : nn_cur & in;
    nn_lab.def[l] = nn_cur;
}

static void nn_start(void)
{
    nn_cur = nn_last = 0;
    nn_n = 0;
    nn_bad = 0;
}

static uint64_t nn_bit(int slot, int make)
{
    int i;
    if (slot < 0 || !nn_on) return 0;
    for (i = 0; i < nn_n; i++)
        if (nn_slots[i] == slot) return (uint64_t)1 << i;
    if (!make || nn_n == NN_MAX) return 0;
    nn_slots[nn_n] = slot;
    return (uint64_t)1 << nn_n++;
}

static int nn_known(int slot)
{
    return nn_cur != NN_ALL && (nn_cur & nn_bit(slot, 0));
}

static void nn_learn(int slot)
{
    if (nn_cur != NN_ALL) nn_cur |= nn_bit(slot, 1);
}

static void nn_forget(int slot)
{
    if (nn_cur != NN_ALL) nn_cur &= ~nn_bit(slot, 0);
}
