/* Los literales de texto de los generadores de 64 bits (ta64_ops.c y tx64_ops.c lo incluyen), como dash_lit de
   t68k_ops.c: cada uno, un texto de Dash fijo, con su hash de clave de diccionario y su cabecera (_DashStrHdr: size,
   len, self) delante. Con KEEP y HASHED, el runtime lo comparte en vez de copiarlo (una variable, lo que se devuelve,
   una clave) y no le calcula el largo ni el hash. Los datos llevan todo menos self (la dirección, que se sabe al
   cargar): la pone _dl_str_lits al arrancar, con la tabla de dónde está cada uno. Iguales, una vez (una tabla por
   hash; undo quita los últimos). */
#define DASH_LIT_BUCKETS 4096
static struct { uint32_t off, hash; const char *s; int len, next; } *dash_lits;
static int n_dash_lits, cap_dash_lits;
static int lit_init_label = -1;
static int dash_lit_head[DASH_LIT_BUCKETS];
static int dash_lit_inited;

static void dash_lits_undo(uint32_t data_n)
{
    while (n_dash_lits && dash_lits[n_dash_lits - 1].off >= data_n) {
        n_dash_lits--;
        dash_lit_head[dash_lits[n_dash_lits].hash & (DASH_LIT_BUCKETS - 1)] = dash_lits[n_dash_lits].next;
    }
}

static uint32_t dash_lit(const char *s, int len)
{
    uint32_t h = 5381;
    int i, b;
    if (!dash_lit_inited) {
        for (i = 0; i < DASH_LIT_BUCKETS; i++) dash_lit_head[i] = -1;
        dash_lit_inited = 1;
    }
    for (i = 0; i < len; i++) h = (h << 5) + h + (unsigned char)s[i];
    b = (int)(h & (DASH_LIT_BUCKETS - 1));
    for (i = dash_lit_head[b]; i >= 0; i = dash_lits[i].next)
        if (dash_lits[i].hash == h && dash_lits[i].len == len && !memcmp(dash_lits[i].s, s, (size_t)len))
            return dash_lits[i].off;
    if (n_dash_lits == cap_dash_lits) {
        cap_dash_lits = cap_dash_lits ? cap_dash_lits * 2 : 64;
        dash_lits = realloc(dash_lits, sizeof(*dash_lits) * (size_t)cap_dash_lits);
    }
    data_word((nlong)h);                               /* el hash, y la cabecera (16 bytes) */
    dlong((uint32_t)(16 + len + 1) | 0x58000000u | 0x80000000u | 0x02000000u);   /* TAG | KEEP | HASHED */
    dlong((uint32_t)len);
    data_word(0);
    dash_lits[n_dash_lits].off = add_string(s, len);
    dash_lits[n_dash_lits].hash = h;
    dash_lits[n_dash_lits].s = s;
    dash_lits[n_dash_lits].len = len;
    dash_lits[n_dash_lits].next = dash_lit_head[b];
    dash_lit_head[b] = n_dash_lits;
    return dash_lits[n_dash_lits++].off;
}

/* la tabla para _dl_str_lits (dónde está cada literal, desde el primero): devuelve dónde queda */
static uint32_t dash_lits_table(void)
{
    int i;
    uint32_t at = data_align();
    for (i = 0; i < n_dash_lits; i++) dlong(dash_lits[i].off - dash_lits[0].off);
    return at;
}
