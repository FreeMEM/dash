/* ---- --perfil. El del 68000 mira 50 veces por segundo, con la interrupción de VBlank, qué función corre; aquí esa
   interrupción puede no llegar y hay algo mejor: el contador de tiempo del procesador (mftb), leído a la entrada y a
   la salida de cada función. La misma tabla, con tiempos exactos; las "muestras" son los cincuentavos de segundo ---- */
#define DL_PROF_DEPTH 256
static STRPTR *dl_prof_names;
static LONG dl_prof_n, dl_prof_depth;
static ULONG *dl_prof_calls;
static UWORD *dl_prof_active;                        /* cuántas veces está en la pila (recursiva: el total, una vez) */
static unsigned long long *dl_prof_self, *dl_prof_total, dl_prof_last, dl_prof_begin;
static struct { LONG id; unsigned long long at; } dl_prof_stack[DL_PROF_DEPTH];
static struct DateStamp dl_prof_date;
static BOOL dl_prof_on;

static unsigned long long dl_prof_now(void)
{
    ULONG h, l, h2;
    do __asm__ volatile ("mftbu %0\n mftb %1\n mftbu %2" : "=r" (h), "=r" (l), "=r" (h2)); while (h != h2);
    return (unsigned long long)h << 32 | l;
}

/* names: los nombres (0 es Main), n cuántos */
void dl_prof_start(STRPTR *names, LONG n)
{
    UBYTE *p = AllocVec((ULONG)n * 22, MEMF_CLEAR);
    if (!p) return;
    dl_prof_names = names;
    dl_prof_n = n;
    dl_prof_self = (unsigned long long *)p;
    dl_prof_total = dl_prof_self + n;
    dl_prof_calls = (ULONG *)(dl_prof_total + n);
    dl_prof_active = (UWORD *)(dl_prof_calls + n);
    dl_prof_calls[0] = 1;
    dl_prof_depth = 0;
    DateStamp(&dl_prof_date);
    dl_prof_begin = dl_prof_last = dl_prof_now();
    dl_prof_on = TRUE;
}

/* Lo que ha pasado desde la última vez, para la función que corría */
static unsigned long long dl_prof_charge(void)
{
    unsigned long long t = dl_prof_now();
    LONG d = dl_prof_depth < DL_PROF_DEPTH ? dl_prof_depth : DL_PROF_DEPTH;
    dl_prof_self[d ? dl_prof_stack[d - 1].id : 0] += t - dl_prof_last;
    dl_prof_last = t;
    return t;
}

void dl_prof_enter(LONG id)
{
    if (!dl_prof_on) return;
    dl_prof_calls[id]++;
    if (dl_prof_depth < DL_PROF_DEPTH) {
        dl_prof_stack[dl_prof_depth].at = dl_prof_charge();
        dl_prof_stack[dl_prof_depth].id = id;
        dl_prof_active[id]++;
    }
    dl_prof_depth++;
}

void dl_prof_leave(void)
{
    if (!dl_prof_on || dl_prof_depth <= 0) return;
    if (dl_prof_depth <= DL_PROF_DEPTH) {
        unsigned long long t = dl_prof_charge();
        LONG id = dl_prof_stack[dl_prof_depth - 1].id;
        if (!--dl_prof_active[id]) dl_prof_total[id] += t - dl_prof_stack[dl_prof_depth - 1].at;
    }
    dl_prof_depth--;
}

void dl_prof_report(void)
{
    LONG i, j, best, n = dl_prof_n;
    unsigned long long all;
    struct DateStamp now;
    ULONG args[6], own, tot;
    UBYTE *done;
    if (!dl_prof_on) return;
    while (dl_prof_depth > 0) dl_prof_leave();       /* (acabó dentro de funciones: program_exit) */
    all = dl_prof_charge() - dl_prof_begin;
    dl_prof_on = FALSE;
    if (!all) all = 1;
    dl_prof_total[0] = all;
    if (!(done = AllocVec((ULONG)n, MEMF_CLEAR))) return;
    DateStamp(&now);
    args[0] = ((now.ds_Days - dl_prof_date.ds_Days) * 1440 + now.ds_Minute - dl_prof_date.ds_Minute) * 3000
              + now.ds_Tick - dl_prof_date.ds_Tick;
    if (!args[0]) args[0] = 1;
    VPrintf((CONST_STRPTR)"perfil: %lu muestras (VBlank)\n", (APTR)args);
    PutStr((CONST_STRPTR)"perfil:  propio   total  llamadas  funcion\n");
    for (i = 0; i < n; i++) {
        best = -1;
        for (j = 0; j < n; j++)
            if (!done[j] && (best < 0 || dl_prof_self[j] > dl_prof_self[best]
                             || (dl_prof_self[j] == dl_prof_self[best] && dl_prof_total[j] > dl_prof_total[best])))
                best = j;
        if (best < 0) break;
        done[best] = 1;
        if (!dl_prof_calls[best]) continue;
        own = (ULONG)(dl_prof_self[best] * 1000 / all);
        tot = (ULONG)(dl_prof_total[best] * 1000 / all);
        args[0] = own / 10;
        args[1] = own % 10;
        args[2] = tot / 10;
        args[3] = tot % 10;
        args[4] = dl_prof_calls[best];
        args[5] = (ULONG)dl_prof_names[best];
        VPrintf((CONST_STRPTR)"perfil: %3ld.%ld%% %3ld.%ld%% %9lu  %s\n", (APTR)args);
    }
    FreeVec(done);
    FreeVec(dl_prof_self);
    dl_prof_self = NULL;
}
