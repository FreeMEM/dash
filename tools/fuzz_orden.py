#!/usr/bin/env python3
"""El orden de una expresión: de izquierda a derecha, como está escrita. Programas al azar con llamadas que cambian lo que
otras partes de la misma expresión leen, comparados con lo mismo en Python, que va siempre en ese orden.

    python3 tools/fuzz_orden.py [-n PROGRAMAS] [-j N] [--seed S] [--gcc] [--memcheck] [--keep CARPETA]

En Linux (./dash --linux; con --gcc, por C). Con --solo-dash escribe un programa y su salida esperada, para el emulador."""
import argparse
import random
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

DASH = '''struct P
    x: Int
    s: String
    l: [Int]
    func mete(a: Int, b: Int) -> Int
        self.x = (self.x * 3 + a * 2 + b) % 997
        return self.x
    end
    func une(a: String, b: Int) -> String
        self.s = corta(a + b)
        return self.s
    end
    func lee(a: Int, b: Int, c: Int) -> Int
        return (self.x + a * 100 + b * 10 + c) % 997
    end
end

var g: Int = 1
var gs: String = "g"
var gl: [Int] = [1, 2, 3]
var gt: [String] = ["a", "b"]

func corta(t: String) -> String
    if t.length > 12
        return t[t.length - 12:t.length] + ""
    end
    return t
end

func suma() -> Int
    g = g + 1
    return g
end

func pon(p: P, v: Int) -> Int
    p.x = (p.x + v) % 997
    return p.x
end

func pons(p: P, t: String) -> String
    p.s = corta(t + "x")
    return p.s
end

func texto(n: Int) -> String
    gs = corta(gs + n)
    return gs
end

func lista(i: Int) -> Int
    gl[i % 3] = (gl[i % 3] * 2 + i) % 997
    return gl[i % 3]
end

func cambiat(i: Int, t: String) -> String
    gt[i % 2] = corta(t + i)
    return gt[i % 2]
end

func dos(a: Int, b: Int) -> Int
    return (a * 31 + b) % 997
end

func tres(a: Int, b: Int, c: Int) -> Int
    return ((a * 31 + b) * 7 + c) % 997
end

func junta(a: String, b: String) -> String
    return corta(a + "." + b)
end

func largo(a: String, n: Int, b: String) -> Int
    return (a.length * 7 + n * 3 + b.length) % 997
end

func hace(a: Int, t: String) -> P
    return P(a, t, [a, a + 1])
end

func nada(p: P, n: Int) -> Int
    return (p.x + n) % 997
end

var gp: P = nil
var gd: {String: Int} = {"a": 1}

func otrogp(v: Int) -> Int
    gp = P(v, "n" + v, [v])
    return v
end

func otragl(v: Int) -> Int
    gl = [v, v + 1, v + 2]
    return v
end

struct D
    a: Double
    b: Double
end

var gx: Double = 1.5
var gq: D = nil
var gz: [Double] = [0.25, 2.5]

func cl(x: Double) -> Double
    return Double(Int(x * 4.0) % 4000) * 0.25
end

func masx(v: Double) -> Double
    gx = cl(gx + v)
    return gx
end

func cambiaz(i: Int, v: Double) -> Double
    gz[i % 2] = cl(gz[i % 2] - v)
    return gz[i % 2]
end

func otroq(v: Double) -> Double
    gq = D(v, cl(v * 0.5))
    return v
end

func menosq(q: D, v: Double) -> Double
    q.a = cl(q.b - v)
    q.b = cl(q.b + 0.25)
    return q.a
end

func igual(v: Double) -> Double
    return v
end

func clave(n: Int) -> String
    gd["a"] = gd["a"] + 1
    return "k" + n % 3
end

'''

PY = '''
class P:
    def __init__(self, x, s, l): self.x, self.s, self.l = x, s, l
    def mete(self, a, b):
        self.x = (self.x * 3 + a * 2 + b) % 997
        return self.x
    def une(self, a, b):
        self.s = corta(a + str(b))
        return self.s
    def lee(self, a, b, c): return (self.x + a * 100 + b * 10 + c) % 997
g, gs, gl, gt = 1, "g", [1, 2, 3], ["a", "b"]
def corta(t): return t[len(t) - 12:] if len(t) > 12 else t
def suma():
    global g
    g += 1
    return g
def pon(p, v):
    p.x = (p.x + v) % 997
    return p.x
def pons(p, t):
    p.s = corta(t + "x")
    return p.s
def texto(n):
    global gs
    gs = corta(gs + str(n))
    return gs
def lista(i):
    gl[i % 3] = (gl[i % 3] * 2 + i) % 997
    return gl[i % 3]
def cambiat(i, t):
    gt[i % 2] = corta(t + str(i))
    return gt[i % 2]
def dos(a, b): return (a * 31 + b) % 997
def tres(a, b, c): return ((a * 31 + b) * 7 + c) % 997
def junta(a, b): return corta(a + "." + b)
def largo(a, n, b): return (len(a) * 7 + n * 3 + len(b)) % 997
def hace(a, t): return P(a, t, [a, a + 1])
def nada(p, n): return (p.x + n) % 997
gp, gd = P(9, "gp", [9]), {"a": 1}
def otrogp(v):
    global gp
    gp = P(v, "n" + str(v), [v])
    return v
def otragl(v):
    global gl
    gl = [v, v + 1, v + 2]
    return v
class D:
    def __init__(self, a, b): self.a, self.b = a, b
gx, gq, gz = 1.5, D(1.0, 2.0), [0.25, 2.5]
def cl(x):
    n = int(x * 4.0)
    return (abs(n) % 4000) * (0.25 if n >= 0 else -0.25)
def masx(v):
    global gx
    gx = cl(gx + v)
    return gx
def cambiaz(i, v):
    gz[i % 2] = cl(gz[i % 2] - v)
    return gz[i % 2]
def otroq(v):
    global gq
    gq = D(v, cl(v * 0.5))
    return v
def menosq(q, v):
    q.a = cl(q.b - v)
    q.b = cl(q.b + 0.25)
    return q.a
def igual(v): return v
def clave(n):
    gd["a"] += 1
    return "k" + str(n % 3)
def una(*l): return "".join(str(x) for x in l)
def num(v): return repr(v + 0.0) if v else "0.0"
def bool_(b): return "true" if b else "false"
out = []
'''


class Gen:
    """Cada expresión, dos veces: en Dash y en Python"""

    def __init__(self, r):
        self.r = r

    def ent(self, d):
        r = self.r
        k = r.randrange(5 if d <= 0 else 30)
        if k == 0:
            n = str(r.randrange(9))
            return n, n
        if k == 1:
            return "g", "g"
        if k == 2:
            v = r.choice(["p.x", "q.x", "gp.x", 'gd["a"]'])
            return v, v
        if k == 3:
            i = r.randrange(3)
            return f"gl[{i}]", f"gl[{i}]"
        if k == 4:
            return "suma()", "suma()"
        a, b = self.ent(d - 1), self.ent(d - 1)
        p = r.choice(["p", "q"])
        if k in (5, 6):
            return f"(({a[0]} + {b[0]}) % 997)", f"(({a[1]} + {b[1]}) % 997)"
        if k == 7:
            return f"(({a[0]} * 3 + {b[0]} * 5) % 997)", f"(({a[1]} * 3 + {b[1]} * 5) % 997)"
        if k == 8:
            return f"pon({p}, {a[0]})", f"pon({p}, {a[1]})"
        if k == 9:
            return f"lista({a[0]})", f"lista({a[1]})"
        if k in (10, 11):
            return f"dos({a[0]}, {b[0]})", f"dos({a[1]}, {b[1]})"
        if k in (12, 13):
            c = self.ent(d - 1)
            return f"tres({a[0]}, {b[0]}, {c[0]})", f"tres({a[1]}, {b[1]}, {c[1]})"
        if k == 14:
            return f"{p}.mete({a[0]}, {b[0]})", f"{p}.mete({a[1]}, {b[1]})"
        if k == 15:
            c = self.ent(d - 1)
            return f"{p}.lee({a[0]}, {b[0]}, {c[0]})", f"{p}.lee({a[1]}, {b[1]}, {c[1]})"
        s, t = self.txt(d - 1), self.txt(d - 1)
        if k == 16:
            return f"largo({s[0]}, {a[0]}, {t[0]})", f"largo({s[1]}, {a[1]}, {t[1]})"
        if k == 17:
            return f"(str_find({s[0]}, {t[0]}) + 1)", f"({s[1]}.find({t[1]}) + 1)"
        if k == 18:
            return f"nada(hace({a[0]}, {s[0]}), {b[0]})", f"nada(hace({a[1]}, {s[1]}), {b[1]})"
        if k == 19:
            return f"gl[({a[0]} + {b[0]}) % 3]", f"gl[({a[1]} + {b[1]}) % 3]"
        if k == 20:
            return f"nada({p}, {a[0]})", f"nada({p}, {a[1]})"
        if k == 21:
            return f"(({a[0]} & 15) | ({b[0]} & 240))", f"(({a[1]} & 15) | ({b[1]} & 240))"
        if k == 22:
            return f"{s[0]}.length" if s[0].isidentifier() else f"dos({a[0]}, {p}.x)", \
                f"len({s[1]})" if s[0].isidentifier() else f"dos({a[1]}, {p}.x)"
        if k == 24:
            return f"otrogp({a[0]})", f"otrogp({a[1]})"
        if k == 25:
            return f"otragl({a[0]})", f"otragl({a[1]})"
        if k == 26:
            return f"nada(gp, {a[0]})", f"nada(gp, {a[1]})"
        if k == 27:
            return f"(gl[{a[0]} % 2:3].length + {b[0]})", f"(len(gl[{a[1]} % 2:3]) + {b[1]})"
        if k == 28:
            return f'(gd["a"] + clave({a[0]}).length)', f'(gd["a"] + len(clave({a[1]})))'
        # (nunca negativo: el resto de un negativo no es el mismo en Python)
        return f"({a[0]} % 997 - {b[0]} % 997 + 997)", f"({a[1]} % 997 - {b[1]} % 997 + 997)"

    def txt(self, d):
        r = self.r
        k = r.randrange(4 if d <= 0 else 15)
        if k == 0:
            t = r.choice("abc")
            return f'"{t}"', f'"{t}"'
        if k == 1:
            return "gs", "gs"
        if k == 2:
            v = r.choice(["p.s", "q.s"])
            return v, v
        if k == 3:
            i = r.randrange(2)
            return f"gt[{i}]", f"gt[{i}]"
        a, s, t = self.ent(d - 1), self.txt(d - 1), self.txt(d - 1)
        p = r.choice(["p", "q"])
        if k == 4:
            return f"texto({a[0]})", f"texto({a[1]})"
        if k == 5:
            return f"pons({p}, {s[0]})", f"pons({p}, {s[1]})"
        if k == 6:
            return f"cambiat({a[0]}, {s[0]})", f"cambiat({a[1]}, {s[1]})"
        if k in (7, 8):
            return f"junta({s[0]}, {t[0]})", f"junta({s[1]}, {t[1]})"
        if k == 9:
            return f"{p}.une({s[0]}, {a[0]})", f"{p}.une({s[1]}, {a[1]})"
        if k in (10, 11):
            return f"corta({s[0]} + {t[0]})", f"corta({s[1]} + {t[1]})"
        if k == 12:
            return f'corta({s[0]} + "-" + {a[0]} + {t[0]})', f'corta({s[1]} + "-" + str({a[1]}) + {t[1]})'
        if k == 13:
            return f"str_replace({s[0]}, {t[0]}, {t[0]})" if t[0][0] == '"' else f"str_upper({s[0]})", \
                f"{s[1]}.replace({t[1]}, {t[1]})" if t[0][0] == '"' else f"{s[1]}.upper()"
        return f"str_from_int({a[0]}, 10)", f"str({a[1]})"

    def dob(self, d):
        """Un Double: cuartos de número y menos de 1000, para que se escriba igual en los dos"""
        r = self.r
        k = r.randrange(6 if d <= 0 else 22)
        if k == 0:
            n = str(r.randrange(40) * 0.25)
            return n, n
        if k in (1, 2):
            v = r.choice(["gx", "x", "y", "gq.a", "gq.b", "u.a", "u.b"])
            return v, v
        if k == 3:
            i = r.randrange(2)
            return f"gz[{i}]", f"gz[{i}]"
        if k == 4:
            return "masx(0.5)", "masx(0.5)"
        if k == 5:
            return "Double(g % 50)", "float(g % 50)"
        a, b = self.dob(d - 1), self.dob(d - 1)
        if k in (6, 7, 8, 9):
            o = r.choice("+-")
            return f"({a[0]} {o} {b[0]})", f"({a[1]} {o} {b[1]})"
        if k == 10:
            return f"cl({a[0]} * 0.5 + {b[0]} * 3.0)", f"cl({a[1]} * 0.5 + {b[1]} * 3.0)"
        if k == 11:
            return f"cl({a[0]} * {b[0]})", f"cl({a[1]} * {b[1]})"
        if k == 12:
            return f"masx({a[0]})", f"masx({a[1]})"
        if k == 13:
            i = self.ent(d - 1)
            return f"cambiaz({i[0]}, {a[0]})", f"cambiaz({i[1]}, {a[1]})"
        if k == 14:
            return f"cl(otroq({a[0]}))", f"cl(otroq({a[1]}))"
        if k in (15, 16):
            q = r.choice(["gq", "u"])
            return f"menosq({q}, {a[0]})", f"menosq({q}, {a[1]})"
        if k == 17:
            i = self.ent(d - 1)
            return f"({a[0]} + {i[0]})", f"({a[1]} + {i[1]})"
        if k == 18:
            i = r.choice(["g % 9", "gl[1]"])
            return f"cl(({i}) * {a[0]})", f"cl(({i}) * {a[1]})"
        if k in (19, 20):
            return f"igual({a[0]})", f"igual({a[1]})"
        return f"(-{a[0]})", f"(-{a[1]})"

    def orden(self, i):
        """Una instrucción: líneas de Dash y de Python"""
        r = self.r
        k = r.randrange(32)
        if k >= 22:
            return self.orden_dob(i, k)
        a, b, c = self.ent(2), self.ent(2), self.ent(1)
        s, t = self.txt(2), self.txt(2)
        p = r.choice(["p", "q"])
        if k == 0:
            return [f"Print {a[0]}"], [f"out.append(una({a[1]}))"]
        if k == 1:
            return [f'Print {s[0]} + "|" + {t[0]}'], [f'out.append({s[1]} + "|" + {t[1]})']
        if k == 2:
            return [f'Print "" + {a[0]} + " " + {b[0]} + " " + {s[0]}'], [f'out.append(una({a[1]}, " ", {b[1]}, " ", {s[1]}))']
        if k == 3:
            return [f"l{i} = [{a[0]}, {b[0]}, {c[0]}]", f'Print "" + l{i}[0] + " " + l{i}[1] + " " + l{i}[2]'], \
                [f"l{i} = [{a[1]}, {b[1]}, {c[1]}]", f'out.append(una(l{i}[0], " ", l{i}[1], " ", l{i}[2]))']
        if k == 4:
            return [f"{p} = P({a[0]}, {s[0]}, [{b[0]}])"], [f"{p} = P({a[1]}, {s[1]}, [{b[1]}])"]
        if k == 5:
            return [f"c{i} = {a[0]} < {b[0]}", f"Print c{i}"], [f"c{i} = {a[1]} < {b[1]}", f"out.append(bool_(c{i}))"]
        if k == 6:
            return [f"c{i} = {s[0]} == {t[0]}", f"Print c{i}"], [f"c{i} = {s[1]} == {t[1]}", f"out.append(bool_(c{i}))"]
        if k == 7:
            return [f'd{i} = {{"a": {a[0]}, "b": {b[0]}}}', f'Print "" + d{i}["a"] + " " + d{i}["b"]'], \
                [f'd{i} = {{"a": {a[1]}, "b": {b[1]}}}', f'out.append(una(d{i}["a"], " ", d{i}["b"]))']
        if k == 8:
            return [f"tres({a[0]}, {b[0]}, {c[0]})", f"junta({s[0]}, {t[0]})"], [f"tres({a[1]}, {b[1]}, {c[1]})", f"junta({s[1]}, {t[1]})"]
        if k == 9:
            return [f"{p}.x = {a[0]}", f"{p}.s = {s[0]}"], [f"{p}.x = {a[1]}", f"{p}.s = {s[1]}"]
        if k == 10:
            return [f"if {a[0]} > {b[0]} and {c[0]} > 3", f"    g = g + 1", "end"], [f"if {a[1]} > {b[1]} and {c[1]} > 3:", "    g = g + 1"]
        if k == 11:
            return [f'Print "#{{{p}.x}} #{{{p}.s}} #{{g}} #{{gs}} #{{gl[0]}} #{{gt[1]}}"'], \
                [f'out.append(una({p}.x, " ", {p}.s, " ", g, " ", gs, " ", gl[0], " ", gt[1]))']
        if k == 12:
            return [f"lt{i} = [{s[0]}, {t[0]}]", f'Print lt{i}[0] + " " + lt{i}[1]'], \
                [f"lt{i} = [{s[1]}, {t[1]}]", f'out.append(lt{i}[0] + " " + lt{i}[1])']
        if k == 13:
            return [f"s{i} = {s[0]} + {t[0]}", f"Print s{i}"], [f"s{i} = {s[1]} + {t[1]}", f"out.append(s{i})"]
        if k == 14:                                     # guardar: primero el valor, y luego dónde (como en Python)
            return [f"gl[{b[0]} % 3] = {a[0]}", 'Print "" + gl[0] + " " + gl[1] + " " + gl[2]'], \
                [f"gl[{b[1]} % 3] = {a[1]}", 'out.append(una(gl[0], " ", gl[1], " ", gl[2]))']
        if k == 15:
            return [f"gt[{b[0]} % 2] = {s[0]}", 'Print gt[0] + " " + gt[1]'], \
                [f"gt[{b[1]} % 2] = {s[1]}", 'out.append(gt[0] + " " + gt[1])']
        if k == 16:
            return [f"gd[clave({b[0]})] = {a[0]}", 'Print "" + gd.get("k0", 0) + " " + gd.get("k1", 0) + " " + gd["a"]'], \
                [f"gd[clave({b[1]})] = {a[1]}", 'out.append(una(gd.get("k0", 0), " ", gd.get("k1", 0), " ", gd["a"]))']
        if k == 17:
            return [f"gp.x = {a[0]}", f"gp.s = {s[0]}", 'Print gp.s + " " + gp.x'], \
                [f"gp.x = {a[1]}", f"gp.s = {s[1]}", 'out.append(una(gp.s, " ", gp.x))']
        if k == 18:                                     # (en Python, gl.append(v) mira gl antes: aquí, el valor aparte)
            return [f"gl.push({a[0]})", 'Print "" + gl.length + " " + gl[gl.length - 1]', "gl.pop()"], \
                [f"v = {a[1]}", "gl.append(v)", 'out.append(una(len(gl), " ", gl[-1]))', "gl.pop()"]
        if k == 19:
            return [f"gt.insert({b[0]} % 2, {s[0]})", 'Print gt[0] + " " + gt[1] + " " + gt[2]', "gt.remove(0)"], \
                [f"v = {s[1]}", f"gt.insert({b[1]} % 2, v)", 'out.append(gt[0] + " " + gt[1] + " " + gt[2])', "del gt[0]"]
        if k == 20:
            return [f"g = g + {a[0]}", "g = g % 997", "Print g"], [f"g = g + {a[1]}", "g = g % 997", "out.append(una(g))"]
        return [f"n{i} = {a[0]} - {b[0]}", f"Print n{i}"], [f"n{i} = {a[1]} - {b[1]}", f"out.append(una(n{i}))"]


    def orden_dob(self, i, k):
        r = self.r
        a, b, c = self.dob(3), self.dob(2), self.dob(1)
        v = r.choice(["x", "y", "gx"])
        if k in (22, 23, 24):
            return [f"{v} = {a[0]}", f"{v} = cl({v})", f"Print {v}"], [f"{v} = {a[1]}", f"{v} = cl({v})", f"out.append(num({v}))"]
        if k in (25, 26):
            q, f = r.choice(["gq", "u"]), r.choice("ab")
            return [f"{q}.{f} = {a[0]}", f"{q}.{f} = cl({q}.{f})", f'Print "#{{gq.a}} #{{gq.b}} #{{u.a}} #{{u.b}}"'], \
                [f"{q}.{f} = {a[1]}", f"{q}.{f} = cl({q}.{f})", 'out.append(" ".join(map(num, (gq.a, gq.b, u.a, u.b))))']
        if k == 27:
            j = r.randrange(2)
            return [f"gz[{j}] = {a[0]}", f"gz[{j}] = cl(gz[{j}])", 'Print "#{gz[0]} #{gz[1]}"'], \
                [f"gz[{j}] = {a[1]}", f"gz[{j}] = cl(gz[{j}])", 'out.append(num(gz[0]) + " " + num(gz[1]))']
        if k == 28:
            o = r.choice(["<", ">", "<=", ">=", "==", "!="])
            return [f"if {a[0]} {o} {b[0]}", "    x = cl(x + 1.0)", "end", 'Print "#{x} #{y} #{gx}"'], \
                [f"if {a[1]} {o} {b[1]}:", "    x = cl(x + 1.0)", 'out.append(" ".join(map(num, (x, y, gx))))']
        if k == 29:
            return ["u = gq", "y = x"], ["u = gq", "y = x"]
        if k == 30:
            return [f"u = D({a[0]}, {b[0]})", "u.a = cl(u.a)", "u.b = cl(u.b)"], [f"u = D({a[1]}, {b[1]})", "u.a = cl(u.a)", "u.b = cl(u.b)"]
        return [f'Print "" + cl({a[0]}) + " " + cl({b[0]} - {c[0]})'], [f'out.append(num(cl({a[1]})) + " " + num(cl({b[1]} - {c[1]})))']


def programa(seed, ordenes):
    r = random.Random(seed)
    g = Gen(r)
    d = ['    gq = D(1.0, 2.0)', '    u = D(3.0, 4.0)', '    var x: Double = 0.5', '    var y: Double = 0.75', '    gp = P(9, "gp", [9])', '    p = P(5, "p", [1])', '    q = P(7, "q", [2])']
    py = [PY, 'p, q = P(5, "p", [1]), P(7, "q", [2])', "u, x, y = D(3.0, 4.0), 0.5, 0.75"]
    for i in range(ordenes):
        a, b = g.orden(i)
        d += ["    " + x for x in a]
        py += b
    ns = {}
    exec("\n".join(py), ns)          # noqa: S102 (lo que acaba de escribir este mismo programa)
    return DASH + "Main\n" + "\n".join(d) + "\nend\n", ns["out"]


def prueba(seed, o, tmp):
    src, espera = programa(seed, o.ordenes)
    f = Path(tmp) / f"o{seed}.dash"
    f.write_text(src, encoding="utf-8")
    exe = f.with_suffix("")
    cmd = [str(ROOT / "dash"), "--linux", str(f), "-o", str(exe)]
    if o.gcc:
        cmd.insert(1, "--gcc")
    if o.memcheck:
        cmd.insert(1, "--memcheck")
    c = subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT)
    if c.returncode or not exe.exists():
        return seed, src, "no compila: " + (c.stderr + c.stdout)[-400:]
    r = subprocess.run([str(exe)], capture_output=True, timeout=60)
    sale = r.stdout.decode("utf-8", "replace").splitlines()
    if o.memcheck and sale and sale[-1].startswith("memcheck:"):
        if "vivos 0 objetos y 0 strings (escapados 0 y 0), errores 0" not in sale[-1]:
            return seed, src, sale[-1]
        sale.pop()
    if r.returncode or sale != espera:
        i = next((i for i, (a, b) in enumerate(zip(sale, espera)) if a != b), min(len(sale), len(espera)))
        return seed, src, f"código {r.returncode}, línea {i + 1}: {sale[i:i + 1]} en vez de {espera[i:i + 1]}"
    return seed, src, ""


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-n", type=int, default=50)
    ap.add_argument("-j", type=int, default=6)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--ordenes", type=int, default=25)
    ap.add_argument("--gcc", action="store_true")
    ap.add_argument("--memcheck", action="store_true")
    ap.add_argument("--keep", help="guarda aquí los que fallan")
    ap.add_argument("--solo-dash", metavar="FICHERO", help="escribe el programa --seed en FICHERO, con su salida esperada")
    o = ap.parse_args()
    if o.solo_dash:
        src, espera = programa(o.seed, o.ordenes)
        Path(o.solo_dash).write_text("".join(f"# expect-out: {x}\n" for x in espera) + src, encoding="utf-8")
        return 0
    mal = 0
    with tempfile.TemporaryDirectory(prefix="fuzz_orden_") as tmp, ThreadPoolExecutor(o.j) as ex:
        for seed, src, error in ex.map(lambda s: prueba(s, o, tmp), range(o.seed, o.seed + o.n)):
            if error:
                mal += 1
                print(f"semilla {seed}: {error}", flush=True)
                if o.keep:
                    Path(o.keep).mkdir(parents=True, exist_ok=True)
                    (Path(o.keep) / f"o{seed}.dash").write_text(src, encoding="utf-8")
    print(f"{o.n} programas, {mal} fallan")
    return 1 if mal else 0


if __name__ == "__main__":
    import temporales
    temporales.preparar()
    sys.exit(main())
