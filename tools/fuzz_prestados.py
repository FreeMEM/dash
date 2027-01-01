#!/usr/bin/env python3
"""Programas al azar para lo que el compilador directo presta en vez de copiar (dashc/src/efectos.c) y para las
comprobaciones de nil que se ahorra (dashc/src/nonil.c).

    tools/fuzz_prestados.py                 # 200 programas en Linux, con --memcheck y sin él
    tools/fuzz_prestados.py -n 2000 --seed 7
    tools/fuzz_prestados.py --gcc           # además, por C
    tools/fuzz_prestados.py --emu -n 40     # en el A1200 emulado (Kickstart en $DASH_KICKSTART)
    tools/fuzz_prestados.py --keep DIR      # guarda los que fallan

Cada programa lleva funciones al azar que devuelven textos y objetos de campos, listas, diccionarios y globales, y que
los cambian mientras quien llama aún los usa. El mismo programa se escribe en Python, que da la salida esperada. Un
programa falla si su salida no es esa, si memcheck avisa o si queda algo vivo. Si en Python un campo es de nil, el de
Dash tiene que acabar ahí con su error (código 20)."""
import argparse
import random
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIMPIO = "memcheck: vivos 0 objetos y 0 strings (escapados 0 y 0), errores 0"
PASOS = 60000


class Muchos(Exception):
    pass


class DeNil(Exception):
    pass


class N:
    def __init__(self, nombre, otro, sig, hijos, dic, val, num):
        self.nombre, self.otro, self.sig, self.hijos, self.dic, self.val = nombre, otro, sig, hijos, dic, val
        self.num = num


PRELUDIO = '''struct N
    nombre: String
    otro: String
    sig: N
    hijos: [N]
    dic: {String: String}
    val: Int
    num: Int
    func rotulo() -> String
        return self.nombre
    end
    func cambia(t: String) -> Int
        self.nombre = t + "'"
        return self.val
    end
end

var g: N = nil
var gs: String = "gs"
var gl: [String] = []
var gd: {String: String} = {}
var gn: [N] = []
var gls: [[String]] = []
var gds: [{String: String}] = []
var pasos: Int = 0
var nums: Int = 0

func nuevo(t: String, v: Int) -> N
    var h: [N] = []
    var d: {String: String} = {}
    nums = nums + 1
    return N(t, t + "o", nil, h, d, v, nums)
end

func corta(t: String) -> String
    if t.length > 14
        return t[0:5] + "~"
    end
    return t
end

'''


class Fn:
    def __init__(self, name, params, ret):
        self.name, self.params, self.ret = name, params, ret


class Gen:
    """Escribe a la vez el programa en Dash (self.d) y en Python (self.p)."""

    def __init__(self, seed):
        self.r = random.Random(seed)
        self.fns = []
        self.d, self.p = [], []
        self.tmp = 0

    def out(self, ind, dash, py=None):
        self.d.append("    " * ind + dash)
        if py is not None:
            self.p.append("    " * ind + py)

    # ---- expresiones: (texto en Dash, texto en Python). calls: cuántas llamadas pueden ir dentro
    def var(self, t):
        vs = [v for v, ty in self.scope if ty == t]
        return self.r.choice(vs) if vs else None

    def nodo(self):                       # un objeto que suele no ser nil, para mirar un campo suyo
        r = self.r
        v = self.var("N")
        k = r.random()
        if k < 0.03 and v:
            return f"{v}.sig", f"nn({v}).sig"
        if k < 0.10 or not v:
            return "g", "G.g"
        return v, v

    def deref(self, campo):
        d, p = self.nodo()
        return f"{d}.{campo}", f"nn({p}).{campo}"

    def args(self, f, calls):
        a = [self.expr(t, calls - 1) for _, t in f.params]
        return (f"{f.name}({', '.join(x[0] for x in a)})",
                f"call(f_{f.name}, {', '.join('lambda: ' + x[1] for x in a)})")

    def llamada(self, t, calls):
        fs = [f for f in self.fns if f.ret == t]
        return self.args(self.r.choice(fs), calls) if fs and calls > 0 else None

    def indice(self, dl, pl):             # un índice que vale: 0 (la lista no está vacía)
        return f"{dl}[0]", f"{pl}[0]"

    def expr(self, t, calls=1):
        r = self.r
        k = r.random()
        if t == "Int":
            if k < 0.3:
                n = str(r.randrange(10))
                return n, n
            if k < 0.5:
                return self.deref("val")
            if k < 0.7:
                v = self.var("Int")
                if v:
                    return v, v
            if k < 0.85:
                d, p = self.expr("String", 0)
                if d.isidentifier():
                    return f"{d}.length", f"len({p})"
            c = self.llamada("Int", calls)
            return c or ("k0", "k0")
        if t == "String":
            if k < 0.08:
                s = '"' + r.choice(["a", "bc", "", "uno dos"]) + '"'
                return s, s
            if k < 0.3:
                return self.deref(r.choice(["nombre", "otro"]))
            if k < 0.45:
                v = self.var("String")
                if v:
                    return v, v
            if k < 0.52:
                return "gs", "G.gs"
            if k < 0.6:
                return "gl[0]", "G.gl[0]"
            if k < 0.68:
                d, p = self.deref("dic")
                kk = r.choice(["a", "b", "c"])
                e = self.expr("String", 0)
                return f'{d}.get("{kk}", {e[0]})', f'dget({p}, "{kk}", {e[1]})'
            if k < 0.74:
                kk = r.choice(["a", "b"])
                return f'gd.get("{kk}", "-")', f'dget(G.gd, "{kk}", "-")'
            if k < 0.78:
                d, p = self.nodo()
                return f"{d}.rotulo()", f"nn({p}).nombre"
            c = self.llamada("String", calls)
            if c and k < 0.95:
                return c
            a, b = self.expr("String", 0), self.expr("Int", 0)
            return f"corta({a[0]} + {b[0]})", f"corta({a[1]} + str({b[1]}))"
        if t == "N":
            if k < 0.45:
                v = self.var("N")
                if v:
                    return v, v
            if k < 0.55:
                return "g", "G.g"
            if k < 0.65:
                return self.deref("sig")
            c = self.llamada("N", calls)
            if c and k < 0.9:
                return c
            a, b = self.expr("String", 0), self.expr("Int", 0)
            return f"nuevo({a[0]}, {b[0]})", f"nuevo({a[1]}, {b[1]})"
        if t == "[N]":
            v = self.var("[N]")
            if v and k < 0.4:
                return v, v
            return self.deref("hijos")
        if t == "[String]":
            v = self.var("[String]")
            return (v, v) if v and k < 0.6 else ("gl", "G.gl")
        raise ValueError(t)

    def cond(self):
        r = self.r
        k = r.random()
        if k < 0.35:
            v = self.var("N")
            if v:
                op = r.choice(["==", "!="])
                return f"{v} {op} nil", f"{v} {'is' if op == '==' else 'is not'} None"
        if k < 0.5:
            v = self.var("N")
            if v:
                return f"{v} != nil and {v}.val > 3", f"{v} is not None and {v}.val > 3"
        if k < 0.6:
            v = self.var("N")
            if v:
                return f"{v} == nil or {v}.val < 4", f"{v} is None or {v}.val < 4"
        if k < 0.8:
            a, b = self.expr("String", 1), self.expr("String", 0)
            return f"{a[0]} == {b[0]}", f"{a[1]} == {b[1]}"
        a, b = self.expr("Int", 1), self.r.randrange(8)
        return f"{a[0]} > {b}", f"{a[1]} > {b}"

    # ---- algo recién hecho aquí, colgado de otro sitio, leído por ahí y cambiado por la variable
    # (solo: sin nada más en la función que escriba esos sitios, que es cuando se presta)
    def nuevo_colgado(self, ind, depth, bucle, solo=False):
        r = self.r
        self.tmp += 1
        z, y = f"z{self.tmp}", f"y{self.tmp}"
        ruido = lambda: [self.stmt(ind, 2, bucle) for _ in range(0 if solo else r.randrange(3))]
        texto = lambda: self.expr("String", 0)
        fijo = self.expr("Int", 0)
        self.fijas |= {z, y}
        k = r.randrange(3)
        if k == 0:                        # un objeto: en una global, una lista, un campo u otra variable
            a, b, c = texto(), texto(), texto()
            hijo = r.random() < 0.6
            self.d.append("    " * ind + "nums = nums + 2")
            sig = (f"N({c[0]}, {b[0]}, nil, [], {{}}, 1, nums)", f"fresco({c[1]}, {b[1]}, None, 1)") if hijo else ("nil", "None")
            self.out(ind, f"{z} = N({a[0]}, {b[0]}, {sig[0]}, [], {{}}, {fijo[0]}, nums - 1)",
                     f"{z} = fresco({a[1]}, {b[1]}, {sig[1]}, {fijo[1]})")
            self.p.append("    " * ind + f"corre({z})")
            m = r.choice([0, 3]) if solo else r.randrange(5)
            t = self.nodo()
            if m == 0:
                self.out(ind, f"gn.push({z})", f"G.gn.append({z})")
                via = ("gn[gn.length - 1]", "G.gn[-1]")
            elif m == 1:
                self.out(ind, f"g = {z}", f"G.g = {z}")
                via = ("g", "G.g")
            elif m == 2:
                self.out(ind, f"{t[0]}.sig = {z}", f"nn({t[1]}).sig = {z}")
                via = (f"{t[0]}.sig", f"nn({t[1]}).sig")
            elif m == 3:
                self.out(ind, f"{t[0]}.hijos.push({z})", f"nn({t[1]}).hijos.append({z})")
                via = (f"{t[0]}.hijos[{t[0]}.hijos.length - 1]", f"nn({t[1]}).hijos[-1]")
            else:
                self.out(ind, f"{z}b = {z}", f"{z}b = {z}")
                via = (f"{z}b", f"{z}b")
            j = r.randrange(4) if hijo else r.randrange(2)
            campo = ["nombre", "otro", "sig", "sig.nombre"][j]
            self.out(ind, f"{y} = {via[0]}.{campo}", f"{y} = nn({via[1]}).{campo}")
            self.scope.append((z, "N"))
            ruido()
            e = texto()
            if j < 2:
                self.out(ind, f"{z}.{campo} = {e[0]}", f"{z}.{campo} = {e[1]}")
            else:
                self.out(ind, f"{z}.sig = nil", f"{z}.sig = None")
            fin = (f"{y}.nombre", f"{y}.nombre") if j == 2 else (y, y)
            self.scope.append((y, "N" if j == 2 else "String"))
        elif k == 1:                      # una lista de textos: en la global, en otra variable o recorrida por otra
            a, b, e = texto(), texto(), texto()
            self.out(ind, f"{z} = [{a[0]}, {b[0]}]", f"{z} = [{a[1]}, {b[1]}]")
            m = 1 if solo else r.randrange(4)
            v = ("gl", "G.gl") if m == 0 else ("gls[gls.length - 1]", "G.gls[-1]") if m == 1 else (f"{z}b", f"{z}b")
            if m == 1:
                self.out(ind, f"gls.push({z})", f"G.gls.append({z})")
            else:
                self.out(ind, f"{v[0]} = {z}", f"{v[1]} = {z}")
            if r.random() < 0.4:
                self.out(ind, f"for {y} in {v[0]}", f"for {y} in {v[1]}:")
                self.out(ind + 1, f"{z}[0] = {e[0]}", f"{z}[0] = {e[1]}")
                self.out(ind + 1, f"{z}[1] = {b[0]} + 1", f"{z}[1] = {b[1]} + '1'")
                self.out(ind + 1, f'{y}r = corta("ruido" + 1)', f'{y}r = corta("ruido1")')
                self.out(ind + 1, f"Print {y} + {y}r", f"Print({y} + {y}r)")
                return self.out(ind, "end")
            self.out(ind, f"{y} = {v[0]}[0]", f"{y} = {v[1]}[0]")
            self.scope.append((z, "[String]"))
            ruido()
            self.out(ind, f"{z}[0] = {e[0]}", f"{z}[0] = {e[1]}")
            fin = (y, y)
            self.scope.append((y, "String"))
        else:                             # un diccionario: en la global, en un campo o en otra variable
            a, e, t = texto(), texto(), self.nodo()
            self.out(ind, f'{z} = {{"a": {a[0]}}}', f'{z} = {{"a": {a[1]}}}')
            v = r.choice([("gds[gds.length - 1]", "G.gds[-1]"), ("gd", "G.gd"), (f"{t[0]}.dic", f"nn({t[1]}).dic"),
                          (f"{z}b", f"{z}b")][:1 if solo else 4])
            if v[0][:3] == "gds":
                self.out(ind, f"gds.push({z})", f"G.gds.append({z})")
            else:
                self.out(ind, f"{v[0]} = {z}", f"{v[1]} = {z}")
            self.out(ind, f'{y} = {v[0]}.get("a", "-")', f'{y} = dget({v[1]}, "a", "-")')
            ruido()
            if r.random() < 0.7:
                self.out(ind, f'{z}["a"] = {e[0]}', f'{z}["a"] = {e[1]}')
            else:
                self.out(ind, f"{z}.clear()", f"{z}.clear()")
            fin = (y, y)
            self.scope.append((y, "String"))
        self.out(ind, f'{y}r = corta("ruido" + {fijo[0]})', f'{y}r = corta("ruido" + str({fijo[1]}))')
        self.out(ind, f'Print {fin[0]} + "|" + {y}r', f'Print({fin[1]} + "|" + {y}r)')

    # ---- en la misma instrucción, un texto de otro y una llamada que lo puede cambiar. El orden no está fijado: vale el
    # texto de antes o el de después, y nunca otra cosa
    def cruce(self, ind):
        r = self.r
        self.tmp += 1
        a, m, b, n = (f"{x}{self.tmp}" for x in ("a", "m", "b", "n"))
        t = self.nodo()
        ref = r.choice([("gl[0]", "G.gl[0]"), ("gs", "G.gs"), ("g.nombre", "nn(G.g).nombre"), ('gd.get("a", "-")', 'dget(G.gd, "a", "-")'),
                        (f"{t[0]}.otro", f"nn({t[1]}).otro"), (f"{t[0]}.nombre", f"nn({t[1]}).nombre"),
                        (f'{t[0]}.dic.get("a", "-")', f'dget(nn({t[1]}).dic, "a", "-")')])
        c = self.llamada("String", 1)
        if not c:
            c = self.llamada("Int", 1)
            if not c:
                return self.out(ind, "k0 = k0", "pass")
            c = f"{c[0]} + \"\"", f"str({c[1]})"
        self.out(ind, f'{a} = {ref[0]} + ""', f"{a} = {ref[1]}")
        k = r.randrange(5)
        if k == 0:
            self.out(ind, f"{m} = {ref[0]} + {c[0]}")
        elif k == 1:
            self.out(ind, f'{m} = "" + {ref[0]} + "" + {c[0]}')
        elif k == 2:
            self.out(ind, f"{m}l = [{ref[0]}, {c[0]}]")
            self.out(ind, f"{m} = {m}l[0] + {m}l[1]")
        elif k == 3:
            self.out(ind, f"{m}n = N({ref[0]}, {c[0]}, nil, [], {{}}, 0, 0)")
            self.out(ind, f"{m} = {m}n.nombre + {m}n.otro")
        else:
            self.out(ind, f"gls.push([{ref[0]}, {c[0]}])")
            self.out(ind, f"{m} = gls[gls.length - 1][0] + gls[gls.length - 1][1]")
            self.out(ind, "gls.pop()")
        self.p.append("    " * ind + f"{n} = {c[1]}")
        self.p.append("    " * ind + f"{ref[1]}")
        self.out(ind, f'{b} = {ref[0]} + ""')
        self.out(ind, f"if str_starts({m}, {a}) or str_starts({m}, {b})")
        self.out(ind + 1, f'Print "cruce"')
        self.out(ind, "else")
        self.out(ind + 1, f'Print "mal: " + {m}')
        self.out(ind, "end")
        self.p.append("    " * ind + 'Print("cruce")')

    # ---- instrucciones
    def bloque(self, ind, n, depth, bucle):
        base = len(self.scope)
        for _ in range(n):
            self.stmt(ind, depth, bucle)
        del self.scope[base:]

    def stmt(self, ind, depth, bucle):
        r = self.r
        if r.random() < 0.12:
            return self.nuevo_colgado(ind, depth, bucle)
        if r.random() < 0.1 and self.fns:
            return self.cruce(ind)
        k = r.randrange(26)
        if k < 3:
            v = self.var("N")
            if v and v not in self.fijas:
                e = self.expr("N")
                return self.out(ind, f"{v} = {e[0]}", f"{v} = {e[1]}")
        if k < 6:
            v = self.var("String")
            if v and v not in self.fijas:
                e = self.expr("String")
                return self.out(ind, f"{v} = {e[0]}", f"{v} = {e[1]}")
        if k < 9:
            f = r.choice(["nombre", "otro"])
            e, t = self.expr("String"), self.nodo()
            return self.out(ind, f"{t[0]}.{f} = {e[0]}", f"pon(lambda: {t[1]}, '{f}', lambda: {e[1]})")
        if k == 9 and r.random() < 0.3:
            e = self.expr(r.choice(["N", "String"]))
            if e[0].isidentifier() or "(" not in e[0]:
                e = self.llamada("String", 1) or ("gs", "G.gs")
                return self.out(ind, f"gls.push([{e[0]}])", f"pushe(lambda: G.gls, lambda: [{e[1]}])")
        if k == 9:
            e = self.expr("String")
            return self.out(ind, f"gs = {e[0]}", f"G.gs = {e[1]}")
        if k == 10:
            e = self.expr("String")       # (primero el valor y luego la lista: e puede cambiar gl entera)
            return self.out(ind, f"gl[0] = {e[0]}", f"pone(lambda: G.gl, 0, lambda: {e[1]})")
        if k == 11:
            e, t, kk = self.expr("String", 0), self.nodo(), r.choice(["a", "b", "c"])
            return self.out(ind, f'{t[0]}.dic["{kk}"] = {e[0]}', f'pone(lambda: nn({t[1]}).dic, "{kk}", lambda: {e[1]})')
        if k == 12:
            e, kk = self.expr("String", 0), r.choice(["a", "b"])
            return self.out(ind, f'gd["{kk}"] = {e[0]}', f'pone(lambda: G.gd, "{kk}", lambda: {e[1]})')
        if k == 13:
            t = self.nodo()
            v = self.var("N") or "g"
            pv = "G.g" if v == "g" else v
            # (num sube con cada objeto: de uno viejo solo cuelgan más nuevos, y así no hay ciclos)
            self.out(ind, f"if {v} != nil and {v}.num > {t[0]}.num", f"if {pv} is not None and {pv}.num > nn({t[1]}).num:")
            self.out(ind + 1, f"{t[0]}.hijos.push({v})", f"nn({t[1]}).hijos.append({pv})")
            return self.out(ind, "end")
        if k == 14:
            l = self.expr("[N]", 0)
            self.tmp += 1
            t = f"t{self.tmp}"
            self.out(ind, f"{t} = {l[0]}", f"{t} = {l[1]}")
            m = r.choice([0, 0, 2])
            self.out(ind, f"if {t}.length > {m}", f"if len({t}) > {m}:")
            v = self.var("N")
            m = r.randrange(3)
            if v and v not in self.fijas and m == 0:
                self.out(ind + 1, f"{v} = {t}[0]", f"{v} = {t}[0]")
                self.out(ind + 1, f"{t}.pop()", f"{t}.pop()")
            elif m == 1:
                self.out(ind + 1, f"{t}.clear()", f"{t}.clear()")
            else:
                self.out(ind + 1, f"{t}.pop()", f"{t}.pop()")
            return self.out(ind, "end")
        if k == 15:
            e = self.expr(r.choice(["String", "Int"]))
            return self.out(ind, f"g = nuevo(corta(\"g\" + {e[0]}), 5)", f"G.g = nuevo(corta(\"g\" + str({e[1]})), 5)")
        if k == 16:
            a = self.nodo()
            v = self.var("N")
            if v and v not in self.fijas:      # (sin ciclos: solo hacia uno nuevo)
                self.out(ind, f"{a[0]}.sig = nuevo({a[0]}.nombre, 2)", f"nn({a[1]}).sig = nuevo(nn({a[1]}).nombre, 2)")
                return
        if k == 17:
            v = self.var("Int")
            if v and v not in self.fijas:
                e = self.expr("Int")
                return self.out(ind, f"{v} = {e[0]}", f"{v} = {e[1]}")
        if k == 18:
            a, e = self.nodo(), self.expr("String", 0)
            return self.out(ind, f"{a[0]}.cambia({e[0]})", f"cambia(nn({a[1]}), {e[1]})")
        if k == 19:
            e = self.expr("String")
            return self.out(ind, f"Print {e[0]}", f"Print({e[1]})")
        if k == 20 and bucle and depth:
            c = self.cond()
            w = r.choice(["break", "continue"])
            self.out(ind, f"if {c[0]}", f"if {c[1]}:")
            self.out(ind + 1, w, w)
            return self.out(ind, "end")
        if depth >= 2:
            e = self.expr("String")
            return self.out(ind, f"Print {e[0]}", f"Print({e[1]})")
        if k <= 22:
            c = self.cond()
            self.out(ind, f"if {c[0]}", f"if {c[1]}:")
            self.bloque(ind + 1, r.randrange(1, 4), depth + 1, bucle)
            if r.random() < 0.4:
                self.out(ind, "else", "else:")
                self.bloque(ind + 1, r.randrange(1, 3), depth + 1, bucle)
            return self.out(ind, "end")
        self.tmp += 1
        if k == 23:
            l = self.expr("[N]", 0)
            v = f"x{self.tmp}"
            self.out(ind, f"for {v} in {l[0]}", f"for {v} in {l[1]}:")
            self.out(ind + 1, "if gasta() > %d" % PASOS, "paso()")
            self.out(ind + 2, "break")
            self.out(ind + 1, "end")
            self.scope.append((v, "N"))
            self.fijas.add(v)
            self.bloque(ind + 1, r.randrange(1, 4), depth + 1, True)
            self.scope.pop()
            return self.out(ind, "end")
        if k == 24:
            l = self.expr("[String]", 0)
            v = f"s{self.tmp}"
            self.out(ind, f"for {v} in {l[0]}", f"for {v} in {l[1]}:")
            self.scope.append((v, "String"))
            if r.random() < 0.7:
                self.fijas.add(v)
            self.bloque(ind + 1, r.randrange(1, 4), depth + 1, True)
            self.scope.pop()
            return self.out(ind, "end")
        v, w = f"n{self.tmp}", f"w{self.tmp}"
        a = self.expr("N", 0)
        self.out(ind, f"var {v}: N = {a[0]}", f"{v} = {a[1]}")
        self.out(ind, f"{w} = 0", f"{w} = 0")
        c = self.cond() if r.random() < 0.3 else None
        extra = (f" and ({c[0]})", f" and ({c[1]})") if c else ("", "")
        self.out(ind, f"while {v} != nil and {w} < 4{extra[0]}", f"while {v} is not None and {w} < 4{extra[1]}:")
        self.out(ind + 1, f"{w} = {w} + 1", f"{w} = {w} + 1; paso()")
        self.scope.append((v, "N"))
        self.bloque(ind + 1, r.randrange(1, 4), depth + 1, False)
        self.out(ind + 1, f"if {v} != nil", f"if {v} is not None:")
        self.out(ind + 2, f"{v} = {v}.sig", f"{v} = {v}.sig")
        self.out(ind + 1, "end")
        self.out(ind, "end")

    def func(self, i):
        r = self.r
        tipos = ["N", "N", "String", "String", "Int"]
        params = [(f"p{j}", r.choice(tipos)) for j in range(r.randrange(1, 4))]
        if r.random() < 0.2:
            params.append((f"p{len(params)}", r.choice(["[N]", "[String]"])))
        f = Fn(f"f{i}", params, r.choice(["String", "String", "N", "N", "Int"]))
        self.out(0, f"func {f.name}({', '.join(f'{a}: {t}' for a, t in params)}) -> {f.ret}",
                 f"def f_{f.name}({', '.join(a for a, _ in params)}):")
        self.scope = list(params)
        self.fijas = {a for a, _ in params if r.random() < 0.75}
        self.out(1, "k0 = 1", "k0 = 1; paso()")
        k = r.random()
        if k < 0.15:
            self.nuevo_colgado(1, 0, False, True)
            e = self.expr(f.ret, 0)
            self.out(1, f"return {e[0]}", f"return {e[1]}")
        elif k < 0.5:
            self.cuerpo_corto(f)
        else:
            self.cuerpo(f)
        self.out(0, "end")
        self.out(0, "")
        self.fns.append(f)

    def cuerpo_corto(self, f):            # un camino hasta un valor prestado
        r = self.r
        if r.random() < 0.4:
            c = self.cond()
            self.out(1, f"if {c[0]}", f"if {c[1]}:")
            e = self.expr(f.ret, 1)
            self.out(2, f"return {e[0]}", f"return {e[1]}")
            self.out(1, "end")
        e = self.expr(f.ret, 1)
        self.out(1, f"return {e[0]}", f"return {e[1]}")

    def cuerpo(self, f):
        r = self.r
        for j in range(r.randrange(1, 4)):
            t = r.choice(["N", "String", "String"])
            e = self.expr(t)
            self.out(1, f"var v{j}: {t} = {e[0]}", f"v{j} = {e[1]}")
            self.scope.append((f"v{j}", t))
        self.bloque(1, r.randrange(1, 6), 0, False)
        e = self.expr(f.ret)
        self.out(1, f"return {e[0]}", f"return {e[1]}")

    def programa(self):
        r = self.r
        self.d.append(PRELUDIO + f"func gasta() -> Int\n    pasos = pasos + 1\n    return 0\nend\n")
        for i in range(r.randrange(4, 9)):
            self.func(i)
        self.scope, self.fijas = [], set()
        self.out(0, "Main", "def main():")
        self.out(1, 'g = nuevo("ge" + 1, 4)', 'G.g = nuevo("ge1", 4)')
        self.out(1, 'gl.push("l" + 1)', 'G.gl.append("l1")')
        self.out(1, 'gl.push("l" + 2)', 'G.gl.append("l2")')
        self.out(1, "k0 = 1", "k0 = 1")
        for v in ("a", "b", "c"):
            n = r.randrange(8)
            self.out(1, f'var {v}: N = nuevo("{v}" + 1, {n})', f'{v} = nuevo("{v}1", {n})')
            self.scope.append((v, "N"))
        self.out(1, 'var s: String = "s" + 1', 's = "s1"')
        self.out(1, 'var t: String = "t" + 1', 't = "t1"')
        self.scope += [("s", "String"), ("t", "String")]
        self.out(1, "a.sig = b", "a.sig = b")
        self.out(1, "b.hijos.push(c)", "b.hijos.append(c)")
        self.out(1, "for ronda in (1..4)", "for ronda in range(1, 5):")
        self.scope.append(("ronda", "Int"))
        self.fijas.add("ronda")
        self.bloque(2, r.randrange(4, 9), 0, False)
        self.out(1, "end")
        self.out(1, 'Print s + "," + t + "," + gs + "," + gl[0]', 'Print(s + "," + t + "," + G.gs + "," + G.gl[0])')
        self.out(0, "end")
        return "\n".join(self.d) + "\n", "\n".join(self.p) + "\n"


def modelo(py):
    """La salida del programa en Python: (líneas, acaba con error de nil)"""
    out, pasos, nums = [], [0], [0]

    class G:
        g, gs, gl, gd, gn, gls, gds = None, "gs", [], {}, [], [], []

    def paso():
        pasos[0] += 1
        if pasos[0] > PASOS:
            raise Muchos()

    def nn(x):
        if x is None:
            raise DeNil()
        return x

    def call(f, *a):                      # los argumentos, del último al primero, como el compilador
        v = [None] * len(a)
        for i in range(len(a) - 1, -1, -1):
            v[i] = a[i]()
        return f(*v)

    def pon(o, campo, v):
        x = v()
        setattr(nn(o()), campo, x)

    def pone(l, i, v):
        x = v()
        l()[i] = x

    def pushe(l, v):
        x = v()
        l().append(x)

    def nuevo(t, v):
        nums[0] += 1
        return N(t, t + "o", None, [], {}, v, nums[0])

    def fresco(t, o, sig, v):
        return N(t, o, sig, [], {}, v, 0)

    def corre(z):                         # (los números, como en el programa: el de dentro, uno más)
        nums[0] += 2
        z.num = nums[0] - 1
        if z.sig:
            z.sig.num = nums[0]

    def cambia(n, t):
        n.nombre = t + "'"
        if len(n.nombre) > 60:
            raise Muchos()
        return n.val

    def corta(t):
        return t[0:5] + "~" if len(t) > 14 else t

    def dget(d, k, v):
        return d.get(k, v)

    env = dict(G=G, N=N, paso=paso, nn=nn, call=call, pon=pon, pone=pone, pushe=pushe, nuevo=nuevo, corta=corta, dget=dget,
               fresco=fresco, corre=corre, cambia=cambia, Print=lambda x: out.append(str(x)))
    exec(py, env)
    try:
        env["main"]()
    except DeNil:
        return out, True
    if len(out) > 3000:
        raise Muchos()
    return out, False


def program(seed):
    """El programa de esa semilla: (Dash, líneas esperadas, acaba en error de nil), o None si se alarga demasiado"""
    d, p = Gen(seed).programa()
    try:
        out, nil = modelo(p)
    except (Muchos, RecursionError):
        return None
    return d, out, nil


def compila(src, exe, *flags):
    r = subprocess.run([str(ROOT / "dash"), *flags, str(src), "-o", str(exe)], capture_output=True, text=True, cwd=ROOT)
    return None if exe.exists() else (r.stdout + r.stderr)[-400:]


def compara(got, want, nil, mc, rc=None):
    got = [l.rstrip() for l in got]
    want = [l.rstrip() for l in want]
    if nil:
        if got[:len(want)] != want or len(got) <= len(want) or not got[len(want)].startswith("Error: campo de nil"):
            i = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), min(len(got), len(want)))
            return f"línea {i + 1}: {got[i:i + 1]} en vez de {want[i:i + 1] or ['Error: campo de nil']}"
        return None
    if mc:
        want = want + [LIMPIO]
    if got != want or rc:
        i = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), min(len(got), len(want)))
        return f"código {rc}, línea {i + 1}: {got[i:i + 1]} en vez de {want[i:i + 1]}"
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-n", type=int, default=200, help="programas (200)")
    ap.add_argument("--seed", type=int, default=1, help="la primera semilla")
    ap.add_argument("--gcc", action="store_true", help="además, por C")
    ap.add_argument("--emu", action="store_true", help="en el A1200 emulado, no en Linux")
    ap.add_argument("--keep", metavar="DIR", help="copia aquí los .dash que fallan")
    ap.add_argument("-j", type=int, default=8, help="a la vez (8)")
    args = ap.parse_args()
    fallos = saltados = de_nil = 0
    with tempfile.TemporaryDirectory(prefix="dash_fuzz_") as tmp:
        tmp = Path(tmp)
        modos = [("--memcheck",), ()] + ([("--gcc",)] if args.gcc else [])

        def linux(seed):
            pr = program(seed)
            if not pr:
                return seed, None, []
            d, out, nil = pr
            src = tmp / f"p{seed}.dash"
            src.write_text(d)
            mal = []
            for i, m in enumerate(modos):
                if nil and "--memcheck" in m:
                    continue                             # (memcheck avisa y sigue)
                exe = tmp / f"p{seed}_{i}"
                e = compila(src, exe, "--linux", *m)
                if e:
                    mal.append(f"{' '.join(m) or 'normal'}: no compila: {e}")
                    continue
                try:
                    p = subprocess.run([str(exe)], capture_output=True, timeout=60)
                    t = (p.stdout + p.stderr).decode("utf-8", "replace").splitlines()
                    c = compara(t, out, nil, "--memcheck" in m, p.returncode)
                except subprocess.TimeoutExpired:
                    c = "no acaba"
                exe.unlink()
                if c:
                    mal.append(f"{' '.join(m) or 'normal'}: {c}")
            if mal and args.keep:
                Path(args.keep).mkdir(parents=True, exist_ok=True)
                shutil.copy(src, args.keep)
            src.unlink()
            return seed, nil, mal

        seeds = range(args.seed, args.seed + args.n)
        if not args.emu:
            with ThreadPoolExecutor(args.j) as ex:
                for seed, nil, mal in ex.map(linux, seeds):
                    saltados += nil is None
                    de_nil += bool(nil)
                    fallos += bool(mal)
                    for m in mal:
                        print(f"semilla {seed}: {m}", flush=True)
        else:
            sys.path.insert(0, str(ROOT / "tools"))
            from emu_run import run_programs
            tanda = []
            for seed in seeds:
                pr = program(seed)
                saltados += pr is None
                if pr:
                    de_nil += pr[2]
                    tanda.append((seed, *pr))
            for b in range(0, len(tanda), 10):
                exes = []
                for seed, d, out, nil in tanda[b:b + 10]:
                    src = tmp / f"p{seed}.dash"
                    src.write_text(d)
                    for mc in (False,) if nil else (False, True):
                        exe = tmp / f"p{seed}{'m' if mc else ''}"
                        e = compila(src, exe, *(["--memcheck"] if mc else []))
                        if e:
                            fallos += 1
                            print(f"semilla {seed}: no compila: {e}", flush=True)
                        else:
                            exes.append((exe, seed, out, nil, mc))
                for (exe, seed, out, nil, mc), res in zip(exes, run_programs([e[0] for e in exes],
                                                                              timeout=60 + 30 * len(exes))):
                    c = "no acaba" if res.timed_out else compara((res.output or "").splitlines(), out, nil, mc)
                    if c:
                        fallos += 1
                        print(f"semilla {seed}{' --memcheck' if mc else ''}: {c}", flush=True)
    print(f"{args.n} programas ({saltados} saltados por largos, {de_nil} acaban en nil), {fallos} fallan")
    return 1 if fallos else 0


if __name__ == "__main__":
    import temporales
    temporales.preparar()
    sys.exit(main())
