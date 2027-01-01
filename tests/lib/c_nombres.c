/* Un C de @link con nombres que también usa Dash (tests/test_link_nombres.dash) */
extern void _dash_quit(int code);
extern void _dash_finish(void);

/* como el Ryu que trae QuickJS: su d2s no es el de Dash */
int d2s_buffered_n(double f, char *result)
{
    result[0] = (char)('0' + (int)f);
    return 1;
}

char *d2s(double f)
{
    static char b[2];
    b[d2s_buffered_n(f, b)] = 0;
    return b;
}

long ext_cifra(long n)
{
    return d2s((double)n)[0];
}

long ext_tiene_salida(void)
{
    return (void *)_dash_finish != (void *)_dash_quit;
}

/* acaba el programa desde el C, con la limpieza de Dash */
void ext_acabar(long code)
{
    _dash_quit((int)code);
}
