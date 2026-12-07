# Fallos de los emuladores

Fallos de FS-UAE y Amiberry que se ven al probar Dash y que en un Amiga de verdad no pasan. Si hace falta, se
pueden enviar a sus autores con el programa de cada uno.

## FPU: un inf o un nan no vuelve de fmovem

Visto en FS-UAE 3.2.35 (68020 con 68882 y 68040) y en Amiberry 8.5 (68040, con JIT y sin él, la máquina de
CoffinOS), en diciembre de 2026. Enviado a sus autores el 2026-12-07:
[FS-UAE #401](https://github.com/FrodeSolheim/fs-uae/issues/401) y
[Amiberry #2818](https://github.com/BlitterStudio/amiberry/issues/2818).

Un inf o un nan en un registro de la FPU se estropea al pasar por memoria en precisión extendida (`fmovem`,
`fmove.x`). Al cargarlo de nuevo, el registro se queda con lo que tenía o con otro número. Por double (`fmove.d`)
va bien. Con la FPU por software de FS-UAE (`uae_fpu_softfloat = 1`) también va bien en un 68020 con 68882; en
el 68040 rompe otras cosas.

Por qué importa: una función que usa fp2-fp7 los guarda al empezar con `fmovem` y los recupera al acabar. Si quien
la llama tenía un inf o un nan en uno de ellos, le vuelve otro número. En Dash se vio con `--fpu` en
`tests/test_math_fpu.dash`: `pow(10.0, 400.0)` salía como el número de antes (2.0) en vez de `inf`. Dash no lo
esquiva (perdería seis registros también en un Amiga de verdad); el test pasa cada Double a texto en el momento.

El programa que lo reproduce, sin nada de Dash:

```c
/* fmovem with an infinity or a NaN in an FPU register, saved and restored as a function saves fp2-fp7.
   m68k-amigaos-gcc -O2 -m68020 -m68881 fmovem_nan.c -o fmovem_nan */
#include <stdio.h>
static const unsigned long nan_bits[2] = {0x7ff80000, 0}, inf_bits[2] = {0x7ff00000, 0};
static double round_trip(const unsigned long *bits) {
    double r;
    __asm__ volatile ("fmove.d (%1),fp2\n\t"       /* fp2 = the nan or the inf */
                      "fmovem fp2,-(sp)\n\t"       /* saved, as at the start of a function */
                      "fmove.d #0r1.0,fp2\n\t"     /* fp2 used for something else */
                      "fmovem (sp)+,fp2\n\t"       /* restored, as at its end */
                      "fmove.d fp2,%0"
                      : "=m" (r) : "a" (bits) : "fp2");
    return r;
}
int main(void) {
    union { double d; unsigned long w[2]; } u;
    u.d = round_trip(nan_bits);
    printf("nan: %08lx %08lx (expected a nan: 7ff... or fff... with a mantissa)\n", u.w[0], u.w[1]);
    u.d = round_trip(inf_bits);
    printf("inf: %08lx %08lx (expected 7ff00000 00000000)\n", u.w[0], u.w[1]);
    return 0;
}
```

Salida:

| Máquina | nan | inf |
|---------|-----|-----|
| FS-UAE 3.2.35, 68020 + 68882 | `3ff00000 00000000` (1.0) | `40000000 00000000` (2.0) |
| La misma con `uae_fpu_softfloat = 1` | `7ff80000 00000000` | `7ff00000 00000000` |
| Amiberry 8.5, 68040 con JIT y sin él | `7ff00000 00000000` (inf) o `7fefffff ffffffff` | `40000000 00000000` (2.0) o `3fffffff ffffffff` |
