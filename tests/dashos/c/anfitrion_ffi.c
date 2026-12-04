/* C de fuera para los tests del escritorio (Dash 3.0, E3): tests/dashos/test_anfitrion_link.dash lo enlaza con
   @link (se compila con el clang del sistema; en Windows, el de llvm-mingw) */
#include <stdint.h>

/* callbacks: una función de Dash que el C llama con int de 32 bits (negativos incluidos) */
int ffi_aplicar(int (*f)(int, int), int a, int b) { return f(a, b); }
int ffi_suma_cb(int (*f)(int), int n)
{
    int i, s = 0;
    for (i = -n; i <= n; i++) s += f(i);
    return s;
}
int ffi_es_cierto(int (*f)(int), int v) { return f(v) ? 1 : 0; }

/* structs por valor: de 4, 8, 12 y 16 bytes de int */
typedef struct { int32_t a; } Uno;
typedef struct { int32_t x, y; } Par;
typedef struct { int32_t r, g, b; } Trio;
typedef struct { int32_t x, y, w, h; } Rect;

int32_t ffi_uno(Uno u) { return u.a * 3; }
int32_t ffi_par_suma(Par p) { return p.x + p.y; }
Par ffi_par(int32_t x, int32_t y) { Par p = { x * 2, y - 1 }; return p; }
int32_t ffi_trio(int32_t k, Trio t) { return k * 1000000 + t.r * 10000 + t.g * 100 + t.b; }
Trio ffi_trio_de(int32_t v) { Trio t = { v, -v, v * v }; return t; }
int32_t ffi_area(Rect r) { return r.w * r.h - r.x - r.y; }
Rect ffi_rect_crece(Rect r, int32_t d) { Rect o = { r.x - d, r.y - d, r.w + 2 * d, r.h + 2 * d }; return o; }
/* uno detrás de otros argumentos: ocupa los registros que quedan */
int32_t ffi_mezcla(int32_t a, Par p, int32_t b, Rect r) { return a + p.x * p.y + b + r.x + r.y + r.w + r.h; }
