/* The functions of libgcc for 68020 or more that use "bfffo Dn{..}", which the 68k emulator of AmigaOS 4 gets wrong
   (see div64.s, with the division). The bfffo that gcc puts here goes through compiler/emu68/as. */
typedef unsigned long u32;
typedef unsigned long long u64;

u64 __udivmoddi4(u64 a, u64 b, u64 *r)
{
    u64 q = a / b;
    if (r) *r = a - q * b;
    return q;
}

int __clzdi2(u64 a) { u32 h = a >> 32; return h ? __builtin_clz(h) : 32 + __builtin_clz((u32)a); }
int __ctzsi2(u32 a) { return 31 - __builtin_clz(a & -a); }
int __ctzdi2(u64 a) { u32 l = (u32)a; return l ? __ctzsi2(l) : 32 + __ctzsi2(a >> 32); }
int __ffssi2(u32 a) { return a ? 1 + __ctzsi2(a) : 0; }
int __ffsdi2(u64 a) { return a ? 1 + __ctzdi2(a) : 0; }
