# Emulator bugs

Bugs of FS-UAE and Amiberry seen while testing Dash that do not happen on a real Amiga. If needed, they can be sent
to their authors with the program of each one.

## FPU: an inf or a nan does not come back from fmovem

Seen in FS-UAE 3.2.35 (68020 with 68882, and 68040) and in Amiberry 8.5 (68040, with and without JIT, the CoffinOS
machine), in December 2026. Sent to their authors on 2026-12-07:
[FS-UAE #401](https://github.com/FrodeSolheim/fs-uae/issues/401) and
[Amiberry #2818](https://github.com/BlitterStudio/amiberry/issues/2818).

An inf or a nan in an FPU register is spoiled when it goes through memory in extended precision (`fmovem`,
`fmove.x`). When it is loaded again, the register keeps what it had or gets another number. Through a double
(`fmove.d`) it works. With FS-UAE's software FPU (`uae_fpu_softfloat = 1`) it also works on a 68020 with a
68882; on the 68040 it breaks other things.

Why it matters: a function that uses fp2-fp7 saves them with `fmovem` when it starts and gets them back when it
ends. If its caller had an inf or a nan in one of them, another number comes back. In Dash it showed with `--fpu`
in `tests/test_math_fpu.dash`: `pow(10.0, 400.0)` came out as the number before it (2.0) instead of `inf`. Dash
does not work around it (it would lose six registers on a real Amiga too); the test turns each Double into text at
once.

The program that shows it, with nothing of Dash:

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

Output:

| Machine | nan | inf |
|---------|-----|-----|
| FS-UAE 3.2.35, 68020 + 68882 | `3ff00000 00000000` (1.0) | `40000000 00000000` (2.0) |
| The same with `uae_fpu_softfloat = 1` | `7ff80000 00000000` | `7ff00000 00000000` |
| Amiberry 8.5, 68040 with and without JIT | `7ff00000 00000000` (inf) or `7fefffff ffffffff` | `40000000 00000000` (2.0) or `3fffffff ffffffff` |
