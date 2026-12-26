/* The 64 bit division of libgcc for 68020 or more, and its bit counts, without "bfffo Dn{..}": the 68k emulator of
   AmigaOS 4 (Petunia) gets that instruction wrong when it reads a register (it is right when it reads memory), and
   libgcc comes compiled with it. The C that gcc compiles goes through compiler/emu68/as, which changes it too.
   Linked before libgcc by ./dash --gcc with --cpu 68020 or --fpu (compiler/softfloat.py) and in dashrt_fpu.o. */
typedef unsigned long u32;
typedef unsigned long long u64;
typedef long long s64;
typedef union { u64 ll; struct { u32 h, l; } s; } w64;      /* (big endian) */

/* (h:l) / d with h < d: quotient of 32 bits, and the remainder */
static inline u32 div6432(u32 h, u32 l, u32 d, u32 *r)
{
    __asm__("divu%.l %4,%1:%0" : "=d"(l), "=d"(h) : "0"(l), "1"(h), "dm"(d) : "cc");
    *r = h;
    return l;
}

static inline w64 mul3264(u32 a, u32 b)
{
    w64 p;
    __asm__("mulu%.l %3,%1:%0" : "=d"(p.s.l), "=d"(p.s.h) : "%0"(a), "dm"(b) : "cc");
    return p;
}

u64 __udivmoddi4(u64 num, u64 den, u64 *rem)
{
    w64 n, d, q, r;
    n.ll = num;
    d.ll = den;
    q.s.h = 0;
    if (d.s.h == 0) {
        u32 h = n.s.h;
        if (h >= d.s.l) {                       /* (den 0: the division by zero trap, as libgcc) */
            q.s.h = h / d.s.l;
            h -= q.s.h * d.s.l;
        }
        r.s.h = 0;
        q.s.l = div6432(h, n.s.l, d.s.l, &r.s.l);
    } else if (den > num) {
        q.s.l = 0;
        r = n;
    } else {
        int s = __builtin_clz(d.s.h);
        if (s == 0) {
            q.s.l = 1;
            r.ll = num - den;
        } else {
            int t = 32 - s;
            u32 dh = d.s.h << s | d.s.l >> t, dl = d.s.l << s;
            u32 n2 = n.s.h >> t, n1 = n.s.h << s | n.s.l >> t, n0 = n.s.l << s;
            w64 m, x;
            q.s.l = div6432(n2, n1, dh, &x.s.h);
            x.s.l = n0;
            m = mul3264(q.s.l, dl);
            if (m.ll > x.ll) {                  /* one too many (never two: dh has its top bit set) */
                w64 y;
                y.s.h = dh;
                y.s.l = dl;
                q.s.l--;
                m.ll -= y.ll;
            }
            x.ll -= m.ll;
            r.s.l = x.s.h << t | x.s.l >> s;
            r.s.h = x.s.h >> s;
        }
    }
    if (rem) *rem = r.ll;
    return q.ll;
}

u64 __udivdi3(u64 a, u64 b) { return __udivmoddi4(a, b, 0); }

u64 __umoddi3(u64 a, u64 b)
{
    u64 r;
    __udivmoddi4(a, b, &r);
    return r;
}

s64 __divdi3(s64 a, s64 b)
{
    u64 q = __udivmoddi4(a < 0 ? -(u64)a : (u64)a, b < 0 ? -(u64)b : (u64)b, 0);
    return (a < 0) != (b < 0) ? -q : q;
}

s64 __moddi3(s64 a, s64 b)
{
    u64 r;
    __udivmoddi4(a < 0 ? -(u64)a : (u64)a, b < 0 ? -(u64)b : (u64)b, &r);
    return a < 0 ? -r : r;
}

int __clzdi2(u64 a) { w64 x; x.ll = a; return x.s.h ? __builtin_clz(x.s.h) : 32 + __builtin_clz(x.s.l); }
int __ctzsi2(u32 a) { return 31 - __builtin_clz(a & -a); }
int __ctzdi2(u64 a) { w64 x; x.ll = a; return x.s.l ? __ctzsi2(x.s.l) : 32 + __ctzsi2(x.s.h); }
int __ffssi2(u32 a) { return a ? 1 + __ctzsi2(a) : 0; }
int __ffsdi2(u64 a) { return a ? 1 + __ctzdi2(a) : 0; }
