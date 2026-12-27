/* Para tests/memset.dash: el memset del runtime (runtime/rt_asm.s; con --gcc, el de libnix). memset.o sale de aquí:
   m68k-amigaos-gcc -O2 -fomit-frame-pointer -noixemul -fno-builtin -c memset.c -o memset.o */
#include <string.h>

static unsigned char zona[70064];
static void *(*volatile pon)(void *, int, size_t) = memset;   /* que gcc no ponga su propio bucle */

/* cada principio de 0 a 7 y cada largo de 0 a 100: solo cambian esos bytes. Cuántos están mal */
long ext_memset_mal(long valor)
{
    long mal = 0, ini, n, i;
    unsigned char fondo = (unsigned char)~valor;
    for (ini = 0; ini < 8; ini++)
        for (n = 0; n <= 100; n++) {
            for (i = 0; i < 120; i++) zona[i] = fondo;
            if (pon(zona + 4 + ini, (int)valor, (size_t)n) != zona + 4 + ini) mal++;
            for (i = 0; i < 120; i++)
                if (zona[i] != (i >= 4 + ini && i < 4 + ini + n ? (unsigned char)valor : fondo)) mal++;
        }
    return mal;
}

/* más de 64 KB, desde una dirección impar */
long ext_memset_largo(void)
{
    long mal = 0, i;
    for (i = 0; i < (long)sizeof zona; i++) zona[i] = 1;
    pon(zona + 3, 0, 70001);
    for (i = 0; i < (long)sizeof zona; i++)
        if (zona[i] != (i >= 3 && i < 70004 ? 0 : 1)) mal++;
    return mal;
}
