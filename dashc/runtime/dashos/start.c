/* El arranque y la salida del código de dashc para DashOS (runtime/dashos/build.py): lo que en el 68000 hacen
   rt_math.s (_dash_start, _dash_quit) y _dash_init/_dash_finish de api.c. El código de dashc entra en _dashc_start,
   que llama a _dash_start(main, ficheros, pila). */
const char *_dash_srcfiles[64];
/* lo que el código de dashc pone al arrancar y en DashOS aún no se usa */
LONG _dash_ac_secs;
const char *_dash_stdiowin;


void _dash_quit(int code)
{
    _dash_exit_cleanup();
    exit(_dash_sub_rc > code ? _dash_sub_rc : code);   /* (un error en una tarea: _dash_sub_exit) */
}

void _dash_start(void (*main_fn)(void), const char *const *files, _DashP stack)
{
    int i;
    (void)stack;                                       /* (la pila la pone el cargador: PT_GNU_STACK) */
    for (i = 0; i < 63 && files[i]; i++) _dash_srcfiles[i] = files[i];
    main_fn();
    _dash_quit(0);
}

/* Wait segundos (como Delay(s * 50) en el Amiga) */
void _dash_wait(_DashP s) { if ((LONG)s > 0) dash_plat_sleep((unsigned long)(LONG)s * 1000000UL); }
/* Wait con decimales: tics de 1/50 s */
void _dash_wait_ticks(_DashP t) { if ((LONG)t > 0) dash_plat_sleep((unsigned long)(LONG)t * 20000UL); }
/* un Double de @extern (Dash 3.0): sus bits, que van en un registro de coma flotante, y al revés */
_DashP dl_dbits(STRPTR d) { double x = dl_dget(d); _DashP b; memcpy(&b, &x, 8); return b; }
STRPTR dl_dfrombits(_DashP b) { double x; memcpy(&x, &b, 8); return dl_dbox(x); }

/* structs por valor de @extern(..., byval) (Dash 3.0, E3): los campos Int de un struct de dashc (8 bytes cada uno)
   como los int de C seguidos (4 bytes); de 1 a 4 campos */
static void dl_byval_nil(void) { _dash_fail("struct nil por valor a @extern", NULL); }
/* la palabra half (8 bytes: los campos 2 * half y 2 * half + 1) */
_DashP dl_byval_word(_DashP *o, _DashP nf, _DashP half)
{
    uint32_t lo, hi;
    if (!o) dl_byval_nil();
    lo = (uint32_t)o[2 * half];
    hi = 2 * half + 1 < nf ? (uint32_t)o[2 * half + 1] : 0;
    return (_DashP)((uint64_t)hi << 32 | lo);
}
/* una copia temporal (Windows: más de 8 bytes va por su dirección) */
void *dl_byval_copy(_DashP *o, _DashP nf)
{
    int32_t *c = (int32_t *)_dash_str_alloc(16, TRUE);
    _DashP i;
    if (!o) dl_byval_nil();
    if (c)
        for (i = 0; i < nf; i++) c[i] = (int32_t)o[i];
    return c;
}
/* 16 bytes temporales para lo que devuelve (Windows: más de 8 bytes, por una dirección que se le da) */
void *dl_byval_buf(void) { return _dash_str_alloc(16, TRUE); }
/* los campos del struct nuevo o, desde lo devuelto en dos palabras o en memoria */
_DashP *dl_byval_from(_DashP *o, _DashP nf, _DashP lo, _DashP hi)
{
    uint32_t w[4];
    _DashP i;
    w[0] = (uint32_t)lo; w[1] = (uint32_t)((uint64_t)lo >> 32);
    w[2] = (uint32_t)hi; w[3] = (uint32_t)((uint64_t)hi >> 32);
    if (o)
        for (i = 0; i < nf; i++) o[i] = (_DashP)(int32_t)w[i];
    return o;
}
_DashP *dl_byval_from_mem(_DashP *o, _DashP nf, const int32_t *p)
{
    _DashP i;
    if (o && p)
        for (i = 0; i < nf; i++) o[i] = (_DashP)p[i];
    return o;
}

void _dash_print_str(STRPTR s) { Printf((CONST_STRPTR)"%s\n", s); }
void _dash_print_raw(STRPTR s) { Printf((CONST_STRPTR)"%s", s); }      /* Print x, newline = false: sin salto de línea */
void _dash_print_int(_DashP v) { Printf((CONST_STRPTR)"%ld\n", (LONG)v); }
void _dash_print_char(_DashP c) { Printf((CONST_STRPTR)"%lc\n", (LONG)(UBYTE)c); }
void _dash_print_bool(_DashP v) { PutStr((CONST_STRPTR)(v ? "true\n" : "false\n")); }
void dl_div_zero(void) { _dash_fail("divisi\363n por cero", NULL); }
void dl_a32_fail(void) { _dash_fail("puntero de Amiga de 4 GB o m\341s", NULL); }
