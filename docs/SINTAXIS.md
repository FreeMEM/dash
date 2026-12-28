# Sintaxis de Dash en una página

Resumen al día del lenguaje para escribir código Dash. Referencia completa: `docs/QUICK_REFERENCE.md` y
`docs/MANUAL_REFERENCIA.md`; la lista real de builtins es `docs/BUILTINS.md`.

<!-- indice -->
<a id="indice"></a>

**Índice**

- [Estructura de un programa](#estructura-de-un-programa)
- [Variables y tipos (primera asignación declara)](#variables-y-tipos-primera-asignación-declara)
- [Control de flujo](#control-de-flujo)
- [Funciones (tipos opcionales)](#funciones-tipos-opcionales)
- [Arrays y strings](#arrays-y-strings)
- [Structs con métodos y enums](#structs-con-métodos-y-enums)
- [FFI](#ffi)
- [Ensamblador en línea (68000, sintaxis de Motorola; docs/ASM_DISEÑO.md)](#ensamblador-en-línea-68000-sintaxis-de-motorola-docsasm_diseñomd)
- [Tareas y canales](#tareas-y-canales)
- [Ventanas y eventos](#ventanas-y-eventos)
- [Scope léxico](#scope-léxico)
- [Qué C genera](#qué-c-genera)
<!-- /indice -->

<a id="estructura-de-un-programa"></a>

## Estructura de un programa
```dash
import "lib/math_utils.dash"   # imports (rutas relativas)

const MAX = 100                # constantes
enum State IDLE, RUN end       # enums (también uno por línea, con "= N" opcional)
struct Player x: Int end       # structs
Window Win title "App" end     # ventanas
func f() end                   # funciones

Main
    # punto de entrada
end
```

[Volver al índice](#indice)

<a id="variables-y-tipos-primera-asignación-declara"></a>

## Variables y tipos (primera asignación declara)
```dash
x = 10
nombre = "Dash"
activo = true
nums = [1, 2, 3]
p = Player(10, 20)
var lista: Nodo = nil          # nil (C NULL) para structs, Array y String; x == nil, x = nil
f = Fixed(1.5)                 # coma fija 16.16 (DashFixed): Fixed*Int entero, Fixed*Fixed _dash_fx_mul
x = 1.5                        # Float (por software, runtime/softfloat)
c = 0xDFF000                   # literales hex y binarios (0b1010)
```

[Volver al índice](#indice)

<a id="control-de-flujo"></a>

## Control de flujo
```dash
if cond
else
end

while cond
end

for i in (1..10)               # (3..1) cuenta hacia atrás; (0..10 step 5), (10..1 step -3)
    if i in (3..5) or i in [7, 9]   # in: rango, lista, texto, diccionario; not in; 1 <= i <= 10
        Print i
    end
    if i == 5
        continue               # también break
    end
end

for item in array
end
```

[Volver al índice](#indice)

<a id="funciones-tipos-opcionales"></a>

## Funciones (tipos opcionales)
```dash
func suma(a, b)
    return a + b
end

func doble(x: Int) -> Int      # tipos: Int, Float, String, Bool, Array, Pointer, Void, Func, struct, enum (otro: error)
    return x * 2
end

doble_l = fn(x) -> x * 2       # lambda (soporte parcial, ver examples/test_lambda.dash)
```

[Volver al índice](#indice)

<a id="arrays-y-strings"></a>

## Arrays y strings
```dash
arr = [1, 2, 3, 4, 5]
arr[2] = 99
n = arr.length
trozo = arr[1:3]               # slicing: [a:b], [:b], [a:] (también en strings: s[5:])
arr.push(6)                    # también pop(), insert(i, x), remove(i), clear(), sort(f)
si = arr.has(99)               # true si está: como 99 in arr

s = "Hola, " + nombre          # concatenación
c = nombre[0]                  # carácter
m = "Hola #{nombre}!"          # interpolación
Print m                        # escribe y salta de línea
Print m, newline = false       # sin saltar: la única opción con nombre de Print (false o true, tal cual)
```

[Volver al índice](#indice)

<a id="structs-con-métodos-y-enums"></a>

## Structs con métodos y enums
```dash
struct Enemy
    x: Int = 0
    health: Int = 100

    func move(dx)
        self.x = self.x + dx
    end
end

e = Enemy(10, 50)
e.move(5)
jefe().x = 0                   # el campo de lo que devuelve una función (-> Enemy)

enum State
    IDLE = 0
    RUNNING = 1
end
st = State.RUNNING
```

[Volver al índice](#indice)

<a id="ffi"></a>

## FFI
```dash
@extern("mylib.library")
func MyFunc(x: Int) -> Int
@extern("m") func pow(x: Double, y: Double) -> Double   # Linux/Windows: la librería del sistema (libm)
@link "c/geo.c"                                          # un .c se compila (Linux/Windows: clang; AmigaOS 4: gcc)
@extern("", byval) func area(r: Rect) -> Int             # byval: structs de 1 a 4 Int por valor, como en C
@extern("", leaf) func suma(a: Int, b: Int) -> Int       # leaf: su C nunca llama a una función de Dash (menos copias)

@native func peek(addr: Pointer) -> Int
"""
    return (LONG)*(volatile UBYTE *)addr;
"""
end
```

`@link` en AmigaOS 4 (`--aos4`): un `.o` o un `.a` es el del Amiga de 68000, así que se coge el de PowerPC, que va con el
mismo nombre en un cajón `aos4` a su lado (`@link "lib/libx.a"` usa `lib/aos4/libx.a`). Si no está pero hay un `.c` con ese
nombre, se compila. Un programa con `@link` necesita el gcc cruzado de AmigaOS 4 (los demás los enlaza Dash solo) y lleva
dentro trozos de su biblioteca de C, newlib: al repartirlo, su licencia va con él.

En MorphOS (`--mos`), igual, con el cajón `mos` (`lib/mos/libx.a`) y su gcc cruzado, que ahí enlaza todos los programas.

[Volver al índice](#indice)

<a id="ensamblador-en-línea-68000-sintaxis-de-motorola-docsasm_diseñomd"></a>

## Ensamblador en línea (68000, sintaxis de Motorola; docs/ASM_DISEÑO.md)
```dash
func suma(a: Int, b: Int) -> Int
    asm in d0 = a, d1 = b out r = d0 uses d2     # in: registro = valor; out: variable = registro
        move.l  d1,d2                           ; ; es comentario; etiquetas .x: o x:
        add.l   d2,d0                           ; registros: d0-d7, a0-a4, a6 (no a5 ni sp)
    end                                          # acaba en la línea que solo dice end
    return r
end
```
Un texto entra como la dirección de sus caracteres y una lista como la de su primer elemento. Datos: `dc.b/w/l`,
`dc.s/d`, `ds`, `even`, `cnop 0,4`, `incbin "f"`; constantes `X equ 5` y las `const` de Dash. Secciones: `data`,
`bss`, `data_c`/`bss_c` (memoria chip), `code` para volver. `jsr nombre` llama a una función de Dash (argumentos en
la pila, resultado en d0); `GfxBase`, `DOSBase`... son las bases. Del 68020 (`muls.l`, `bfextu`, `([a0],4)`...),
con `--cpu 68020`; la FPU (`fmove`, `fadd`, `fbeq`... y `uses fp2`), con `--fpu`. `asm` no es reservada: fuera de
esa línea es un nombre más (`func asm(x)`), como `int` o `default`.
```dash
asm func suma(a: Int, b: Int) -> Int    # una función en asm: parámetros en d0, d1...; devuelve d0 (o out d1)
    add.l   d1,d0
end
s = vblank_server(mi_vblank, datos)      # mi_vblank(datos) en cada VBlank; int_server_remove(s) o al salir
```

[Volver al índice](#indice)

<a id="tareas-y-canales"></a>

## Tareas y canales
```dash
func cuenta(texto: String) -> Int             # corre en otra tarea, con su propia memoria
    return str_split(texto, " ").length
end

t = task_start(cuenta, "uno dos tres")        # el valor viaja copiado; t es un Task[Int]
n = task_result(t)                            # espera y da una copia del resultado
task_free(t)

c = channel(String)                           # Channel[String]; channel(String, 8): con tope
c.send("hola")                                # copia; false si está cerrado
s = c.receive()                               # espera; cerrado y vacío: ""
s = c.try_receive()                           # sin esperar
Print "#{c.pending()} #{c.closed()}"
c.close()
for m in c                                    # hasta que esté cerrado y vacío
    Print m
end

EventLoop
    On Message c                              # una ventana recibe sin pararse
        Print c.receive()
    end
end
```
Una tarea no usa globales (las `const`, sí), ni ventanas, ni builtins sin revisar para tareas: el compilador lo
dice. `Task[R]` y `Channel[T]` sirven de tipo (`var t: Task[Punto]`). `cpu_cores()`: los núcleos (1 en el Amiga).
Más en `docs/MANUAL_REFERENCIA.md` y `docs/TAREAS_DISEÑO.md`.

[Volver al índice](#indice)

<a id="ventanas-y-eventos"></a>

## Ventanas y eventos
```dash
MiVentana.open

EventLoop
    On Close
        Stop
    end
    On Key "a"                 # On Key sin texto: cualquier tecla (key_raw())
        Print "tecla a"
    end
end
```

Comandos: `Print`, `Wait`, `Stop`.

[Volver al índice](#indice)

<a id="scope-léxico"></a>

## Scope léxico

- Variables declaradas en bloques (if/while/for) son locales a ese bloque
- Se puede acceder y modificar variables del scope padre
- Las variables del bloque hijo NO son visibles en el padre
- Lo que empieza por `_` en un módulo importado (funciones, constantes, globales, structs y enums) es privado:
  fuera de él no se usa, ni como tipo ni con `_Modo.UNO`

[Volver al índice](#indice)

<a id="qué-c-genera"></a>

## Qué C genera

| Dash | C |
|------|---|
| número | `LONG` |
| string | `STRPTR` |
| boolean | `BOOL` |
| array | `DashArrayLong` (runtime, con bounds checking) |
| struct | `struct` C con constructor generado |

[Volver al índice](#indice)
