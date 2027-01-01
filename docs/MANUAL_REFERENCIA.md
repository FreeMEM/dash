# D.A.S.H. Language - Manual de Referencia del Programador

*[English](MANUAL_REFERENCIA.en.md) | Castellano*

**D.A.S.H.** (*Development Amiga Synthesis Hub*) — Lenguaje de alto nivel para Amiga que compila a C

*Actualizado: noviembre 2026*

---

<a id="tabla-de-contenidos"></a>

## Tabla de Contenidos

1. [Introduccion](#1-introduccion)
2. [Estructura del Programa](#2-estructura-del-programa)
3. [Variables y Tipos de Datos](#3-variables-y-tipos-de-datos)
4. [Constantes](#4-constantes)
5. [Operadores](#5-operadores)
6. [Estructuras de Control](#6-estructuras-de-control)
7. [Funciones](#7-funciones)
8. [Estructuras (Structs)](#8-estructuras-structs)
9. [Enumeraciones](#9-enumeraciones)
10. [Arrays](#10-arrays)
11. [Screens (Pantallas)](#11-screens-pantallas)
12. [Ventanas y Eventos](#12-ventanas-y-eventos)
13. [Graficos](#13-graficos)
14. [Entrada (Teclado, Raton, Joystick)](#14-entrada-teclado-raton-joystick)
15. [Audio y Musica](#15-audio-y-musica)
16. [Sistema de Archivos](#16-sistema-de-archivos)
17. [Gestion de Memoria](#17-gestion-de-memoria)
18. [Funciones del Sistema](#18-funciones-del-sistema)
19. [Interfaz de Usuario - GadTools](#19-interfaz-de-usuario---gadtools)
20. [Interfaz de Usuario - ReAction](#20-interfaz-de-usuario---reaction)
20b. [Interfaz de Usuario - MUI](#20b-interfaz-de-usuario---mui)
21. [Modulos e Imports](#21-modulos-e-imports)
22. [Ejemplos Completos](#22-ejemplos-completos)
23. [Referencia Rapida](#23-referencia-rapida)
24. [Dash 2.0: el compilador directo](#24-dash-20-el-compilador-directo)
25. [DashOS (AArch64)](#25-dashos-aarch64)
26. [Ensamblador en línea](#26-ensamblador-en-línea)
27. [3D con MiniGL](#27-3d-con-minigl)
28. [Handlers de DOS (sistemas de archivos)](#28-handlers-de-dos-sistemas-de-archivos)
29. [Linux, Windows y DashOS (Dash 3.0)](#29-linux-windows-y-dashos-dash-30)

[Volver al índice](#tabla-de-contenidos)

---

<a id="1-introduccion"></a>

## 1. Introduccion

Dash es un lenguaje de programacion de alto nivel disenado para crear aplicaciones y juegos para Amiga. El compilador traduce codigo Dash a un solo fichero C, y el gcc de bebbo (`m68k-amigaos-gcc`) lo compila a un ejecutable de AmigaOS.

### Caracteristicas Principales

- Sintaxis clara y moderna inspirada en Ruby y Python
- Integracion nativa con AmigaOS (Intuition, Graphics, DOS, Exec, Commodities, Locale...)
- Sistema de ventanas y graficos simplificado
- 1164 funciones built-in (cada una explicada en [BUILTINS.md](BUILTINS.md)) para graficos, audio, archivos, red (TCP, UDP,
  TLS), GUI (GadTools, ReAction, MUI), commodities, catalogos, fecha y hora, discos y WiFi, y mas
- Structs con metodos (programacion orientada a objetos ligera)
- Gestion automatica de memoria con Reference Counting
- Arena Allocators para rendimiento maximo

### Requisitos

- AmigaOS 3.0 (Kickstart 39) o posterior. Vale un 68000, salvo MUI 5 y TLS (AmiSSL), que piden un 68020.
- TLS: AmiSSL 5.1 o posterior instalado. Red: una pila TCP/IP (Roadshow, AmiTCP, MiamiDx...).
- ReAction: AmigaOS 3.2 (es donde se prueba).

### Lo que no hay

- HTTP: no hay `Http.get` ni un builtin de HTTP. Cada programa lo hace sobre `net_*` (TCP) y `tls_*`.
- Sockets raw (`SOCK_RAW`) ni tramas en crudo de SANA-II: de los drivers solo se leen contadores y la señal WiFi.
- Clases (OOP con herencia) y macros: preguntas abiertas, sin decidir.
- `export` en los modulos: descartado a proposito (lo que empieza por `_` es privado; lo demas, publico).

Programas reales hechos con Dash: Tachyon (navegador web, MUI), Trasfondo (monitor en el fondo del Workbench)
y Ratonera (una curva de aceleracion para cada ratón, en desarrollo).

### Hola Mundo

```
Main
    Print "Hola Amiga!"
end
```

### Compilacion

Las órdenes de este apartado son las del camino por C con gcc, que desde Dash 2.0 es `./dash --gcc`. Sin
`--gcc`, `./dash` compila directo a hunk, sin gcc: sus opciones, lo que no admite y cómo usar C con él, en la
[sección 24](#24-dash-20-el-compilador-directo).

```bash
./dash programa.dash -o programa              # gcc -O2, para 68000
./dash -O0 programa.dash -o programa          # sin optimizar (para depurar)
./dash --small programa.dash -o programa      # gcc -Os: ~7 % mas pequeno, bucles mas lentos
./dash --stack 32768 programa.dash -o prog    # pila minima (por defecto 16 KB; 0 = la del shell)
./dash --fpu programa.dash -o programa        # solo 68020 con FPU 68881/68882
./dash --cpu 68040 programa.dash -o programa  # código de 68020 afinado para el 68040 (68020/030/040/060)
./dash --memcheck programa.dash -o programa   # comprobacion de memoria (para pruebas)
./dash -q programa.dash -o programa           # solo avisos, errores y el resultado
./dash -v programa.dash -o programa           # ensena cada paso del transpilador
./dash --multifile programa.dash -o programa  # un .c por modulo (en build/<nombre>_multi/)
./dash --no-hunk programa.dash -o programa    # deja la salida de gcc tal cual, sin pasarla a Hunk
```

El C y los ficheros intermedios van a `build/`, en el directorio desde el que se llama a `./dash`.
El gcc de bebbo ya genera Hunk, asi que `--no-hunk` solo cambia algo con un gcc que de ELF.

Sin `--cpu`, el programa es código de 68000 y arranca en cualquier Amiga. Con `--cpu 68020`, `68030`, `68040` o
`68060` es código de 68020 afinado para esa CPU: no arranca en una inferior, pero en un Amiga acelerado multiplica y
divide en una instrucción (en un 68040 emulado, `Fixed` divide unas 30 veces más rápido y multiplica 4 veces; los
textos, un 13 %). Con `--cpu 68060` el runtime evita las instrucciones de 64 bits que el 68060 no tiene (las emula
68060.library, muy despacio). Se combina con `--fpu`.

Variables de entorno:

| Variable | Para que |
|---|---|
| `DASH_TOOLCHAIN` | Carpeta del gcc de bebbo, si no esta en `/opt/amiga` |
| `DASH_CFLAGS` | Opciones de mas para gcc (por ejemplo `DASH_CFLAGS="-fbbb=-"`) |
| `DASH_MUI_SDK` | Carpeta `SDK/MUI` del SDK de MUI (por defecto, la de `tools/get_mui_sdk.sh`) |
| `DASH_AMISSL_SDK` | Carpeta `AmiSSL/Developer` del SDK de AmiSSL (por defecto, la de `tools/get_amissl.sh`) |
| `DASH_PRINT_FLUSH=1` | Cada `Print` sale en el momento (ver abajo) |

`./dash --debug` compila para el depurador: `-O0 -g` (DWARF en el ejecutable) y, en el C, `#line` hacia las
lineas del `.dash`: `m68k-amigaos-gdb` para, avanza y ensena la pila y las variables en lineas de Dash
(con `bgdbserver` en el Amiga: ver la extension de VS Code). Sin `--debug` el C no cambia. Con `--debug`, ademas:
cada `Print` sale en el momento; si la variable de DOS `DASH_OUT` tiene un nombre de fichero, la salida va ahi;
un error del programa (indice fuera de la lista, error de memoria) llama a `_dash_debug_stop`, donde el depurador
para; y las globales a cero (`.bss`) van en el mismo bloque que las demas, para que gdb las encuentre
(`tools/gdb_relay.py`). El ejecutable crece lo que ocupan.

Con `--memcheck`, cada error de memoria dice tambien donde paso: `memcheck: ERROR campo de nil (en
prog.dash:15)` (cada sentencia apunta su fichero y linea; solo en esas compilaciones).

Con `DASH_PRINT_FLUSH=1` al compilar, cada `Print` sale en el momento (`Flush` de dos.library) aunque la
salida vaya a un fichero: así la ven en vivo `tools/emu_run.py --follow` y la extension de VS Code. Sin ella
el C no cambia.

Los errores del compilador dicen dónde: `fichero.dash:línea:columna: Error: mensaje` (también los de un
módulo importado, con su fichero), como gcc: los editores los enlazan con el código. Los de sintaxis se
dicen en una frase (`sintaxis: no se esperaba ... aquí; se esperaba ...`).

Los programas necesitan Kickstart 3.0 o superior. Al arrancar piden una pila de al menos 16 KB:
el shell de 3.1 da 4 KB y una recursion algo honda la desbordaria (cuesta 720 bytes por programa;
`--stack 0` lo quita). Con MUI piden 32 KB y con TLS 64 KB. Un programa o un modulo que necesita
mas lo dice con `@stack 262144` (en bytes, al nivel de las funciones): el programa toma la mayor de
todas; `--stack` sigue mandando. Si no hay memoria para esa pila, el programa no empieza: acaba con
`Error: no hay memoria` (con `--gcc`, una ventana que lo dice en inglés).

Arrancado desde el Workbench (su icono), un programa no tiene consola: lo primero que escribe abre una
ventana `CON:` de libnix. `@workbench_output "NIL:"` (al nivel de las funciones) la quita: lo escrito se
pierde. Vale cualquier fichero o ventana, por ejemplo `@workbench_output "CON:0/0/640/200/Mi programa/AUTO/CLOSE"`.
Desde la Shell no cambia nada. Si la ponen el programa y un modulo, manda la del programa.

`@version "Mi programa 1.2"` (al nivel de las funciones) pone en el ejecutable `$VER: Mi programa 1.2 (24.10.2026)`,
con la fecha del dia en que se compila, para `C:Version` y el Workbench (Informacion). `program_version()` da
`"Mi programa 1.2"` dentro del programa (`""` sin la directiva), por ejemplo para el titulo de `cx_broker`.

`--profile` compila una version que, al salir, escribe una tabla con las llamadas a cada funcion y
el tiempo que paso en ella (propio) y en lo que llama (total), de la mas lenta a la mas rapida
(`perfil: ...`). El tiempo se mide mirando 50 veces por segundo donde esta el programa (interrupcion
VBlank): hacen falta unos segundos de ejecucion para que sea fiable. Con `--profile` el compilador no copia
las funciones pequenas en el sitio de cada llamada, para que todas salgan en la tabla.

`--memcheck` compila una version de prueba que vigila la memoria de listas, structs y textos. Avisa
en cuanto algo se libera dos veces o se usa despues de liberarse (`memcheck: ERROR ...`) y, al
salir, dice cuanto queda vivo:

```
memcheck: vivos 0 objetos y 0 strings (escapados 0 y 0), errores 0
```

"Escapados" son los que se guardaron dentro de una lista o se dieron a codigo C: se liberan al
salir del programa. Para que la cuenta sea util, `Main` suelta sus variables al acabar (solo en
este modo). Los bloques liberados se rellenan con `0xDB` y los 64 ultimos no se reutilizan, para
reconocerlos. Es mas lento y gasta algo mas de memoria; sin la opcion no cuesta nada.

[Volver al índice](#tabla-de-contenidos)

---

<a id="2-estructura-del-programa"></a>

## 2. Estructura del Programa

### Estructura Basica

```
# Imports (opcional)
import "lib/utils.dash"

# Constantes (opcional)
const MAX_ENEMIES = 10
const TITLE = "Mi Juego"

# Enumeraciones (opcional)
enum GameState
    MENU
    PLAYING
    PAUSED
end

# Variables globales (opcional): con var y su tipo
var puntos: Int = 0

# Estructuras (opcional)
struct Player
    x: Int
    y: Int
end

# Definicion de Ventanas (opcional)
Window MainWindow
    title "Mi Aplicacion"
    width 320
    height 200
end

# Funciones (opcional)
func calculate(a, b)
    return a + b
end

# Bloque Principal (requerido)
Main
    # Codigo del programa
    Print "Iniciando..."
end
```

Las partes pueden ir en cualquier orden, salvo que una constante solo puede usar las de antes.

### Comentarios

```
# Esto es un comentario de una linea
x = 10  # Comentario al final de linea
```

### Print: escribir en la salida

`Print x` escribe el valor de `x` en la salida del programa y después un salto de línea. La salida es la consola
de la Shell desde la que se arrancó, o la ventana que se abre al arrancar desde el Workbench (ver
`@workbench_output`). Vale cualquier valor sencillo: un texto, un número (`Int`, `Float`, `Double`, `Fixed`), un
`Bool` (escribe `true` o `false`) o un carácter (`s[0]` escribe la letra).

```
Print "Hola"            # Hola
Print 6 * 7             # 42
Print 1.5               # 1.5
Print n > 3             # true o false
```

Con `newline = false` detrás, `Print x, newline = false` escribe sin el salto de línea: lo siguiente sale en la
misma línea. Un `Print ""` acaba la línea. Es la única opción con nombre de `Print`, y va con `true` o `false` tal
cual; `newline = true` es lo mismo que no ponerla. `newline` no es palabra reservada: una variable puede llamarse
así.

```
for y in (1..3)
    for x in (1..3)
        Print "#{x * y} ", newline = false
    end
    Print ""
end
# 1 2 3
# 2 4 6
# 3 6 9
```

Para juntar textos y valores en una línea está la [interpolación](#interpolacion): `Print "Tienes #{puntos}
puntos"`. Dentro de `#{...}` va cualquier expresión.

`Print` escribe con el búfer de salida de dos.library (`Printf`): lo escrito se junta y sale por tandas, que es
mucho más rápido que escribir carácter a carácter, y al acabar el programa sale todo. `Print x, newline = false` usa
el mismo búfer, así que el orden se mantiene. `console_write(texto)` escribe en el momento, sin búfer (antes saca lo que
`Print` dejó en él, para que lo de los dos no se cruce). Con `DASH_PRINT_FLUSH=1` al compilar, cada `Print` (también
sin salto) sale en el momento, aunque la salida vaya a un fichero; lo mismo con `--debug`.

En Linux, Windows y DashOS, `Print` escribe en la salida estándar, igual.

[Volver al índice](#tabla-de-contenidos)

---

<a id="3-variables-y-tipos-de-datos"></a>

## 3. Variables y Tipos de Datos

### Declaracion de Variables

Las variables se declaran implicitamente en su primera asignacion:

```
# Enteros
edad = 25
puntuacion = -100
hex_value = 0xFF       # hexadecimal (también $FF, al estilo Amiga)
bits = 0b1010          # binario

# Strings
nombre = "Amiga"
mensaje = "Hola Mundo"

# Booleanos
activo = true
pausado = false

# Arrays
numeros = [1, 2, 3, 4, 5]
vacio = []
```

### Tipos de Datos

| Tipo | Descripcion | Ejemplo |
|------|-------------|---------|
| Int | Entero 32-bit con signo | `42`, `-100`, `0xFF`, `$DFF000`, `0b1010` |
| Float | Decimal de 32 bits (unos 7 digitos) | `1.5`, `-0.25`, `2.0e3` |
| Double | Decimal de 64 bits (15 a 17 digitos) | `Double(0.1)`, `var d: Double = 2.5` |
| Fixed | Coma fija 16.16: decimales rapidos en 68000 | `Fixed(1.5)`, `Fixed(n)` |
| String | Cadena de texto | `"Hola"` |
| Bool | Valor booleano (`Print` y los textos lo escriben `true` / `false`) | `true`, `false` |
| Array | Coleccion de elementos (sin tipo: se leen como enteros) | `[1, 2, 3]` |
| `[T]` | Lista de `T` (`[Int]`, `[String]`, `[Enemigo]`, `[[Int]]`, `[Fixed]`) | `var l: [String] = []` |
| `{String: T}` | Diccionario con claves de texto | `{"Ana": 30}` |
| `{Int: T}` | Diccionario con claves enteras | `{1: "uno"}` |
| Struct | Tipo compuesto definido por usuario | `Player(10, 20)` |
| Func | Una funcion o una lambda, para pasarla como valor | `fn(x) -> x * 2` |
| Pointer | Direccion de memoria (para C y el sistema) | `buffer_alloc(64)` |

### Fixed (coma fija)

`Fixed` guarda un numero con decimales en un entero de 32 bits: 16 bits de parte entera y 16 de
decimales. Rango de -32768 a 32767,9999, con un paso de 1/65536 (unas 4 cifras decimales). En un
68000 sin FPU es mucho mas rapido que `Float`:

| Operacion (A500, ciclos) | Fixed | Float |
|--------------------------|-------|-------|
| Suma, resta, comparacion | como un entero | ~750 |
| Multiplicacion | ~390 | ~940 |
| Por o entre un entero | como un entero | ~940 |
| Division | ~2.200 | |

```
v = Fixed(1.5)              # un literal se calcula al compilar
g = Fixed(0.35)
y = Fixed(0)
y = y + v                   # suma de enteros
v = v * Fixed(0.85)         # Fixed * Fixed
v = v * 2                   # por un entero: multiplicacion entera
x = Int(y)                  # trunca hacia cero
Print "y = #{y}"            # hasta 4 decimales: y = 1.5
r = fx_sqrt(Fixed(2))       # 1.4142
s = fx_sin(Fixed(30))       # 0.5 (grados); tambien fx_cos
```

- Un entero dado a un `Fixed` (variable, campo, parametro, `return`) se convierte solo:
  `var v: Fixed = 3`, `b.x = 2`, `mitad(5)` con `func mitad(v: Fixed)`.
- Mezclar `Fixed` y `Float` es un error: hay que convertir con `Fixed(f)` o `Float(x)`.
- Si se pasa del rango da la vuelta, como un entero. Dividir entre 0 da el valor maximo con
  el signo del dividendo (no cuelga el Amiga).
- Campos, parametros y retornos pueden ser `Fixed`. Ejemplo completo: `examples/fixed_gravedad.dash`.
- Listas de `Fixed`: un literal con algun `Fixed` (`[Fixed(1.5), 2, Fixed(-0.25)]`: los numeros se
  convierten), o declaradas `[Fixed]` (variables, parametros, retornos, campos). `l[i]`, `push`, `insert`,
  `pop`, `for v in l`, trozos y `+` dan y reciben `Fixed`; `l.push(2)` guarda 2.0. Se guardan como una
  lista de enteros (un `Fixed` es un `LONG`). Las listas de `Float` y de `Double` van en la seccion de `Double`.

### Double (64 bits)

`Double` es un `double` de C (IEEE 754 de 64 bits): 15 a 17 digitos, para importes y celdas de una hoja
de calculo. Con `--fpu` lo hace la FPU; sin ella, la coma flotante por software de GCC (mas lento que
`Float`).

```
d = Double(0.1)             # un literal donde va un Double guarda todos sus digitos
var t: Double = 0.2         # tambien en variables declaradas, campos, parametros y return
s = d + t                   # 0.30000000000000004, como en cualquier lenguaje con double
n = Int(d)                  # trunca hacia cero; Float(d) pierde digitos
x = Double("2.5e-3")        # de texto: exacto hasta 17 cifras significativas; 0.0 si no hay numero
Print "s = #{s}"            # el decimal mas corto que se lee igual (Ryu): s = 0.30000000000000004
p = str_from_double(2.675, 2)   # "2.68": con decimales fijos, redondeando el decimal mas corto (como una hoja)
```

- Un literal (`0.1`) donde va un `Double` (operado con un `Double`, asignado a una variable, campo o
  parametro `Double`, en un `return` de una funcion `Double`) es un `double` de C. En otro sitio es un
  `Float`: `d = 0.1` sin declarar es un `Float`.
- Un `Float` o un `Int` se convierten solos a `Double`; un `Double` en un `Float` o un `Int` es un error
  (`Float(d)`, `Int(d)`). Mezclar `Fixed` y `Double` es un error.
- Se escribe en notacion fija mientras la coma cae a 17 cifras o menos (`150.0`, `0.00001`) y con
  exponente fuera de eso (`1.0e17`, `1.0e-6`); `inf`, `-inf` y `nan` si toca.
- Listas de `Double` y de `Float`: un literal con algun `Double` es un `[Double]`, y uno con algun
  `Float` (`[1.5, 2]`) es un `[Float]`. Tambien declaradas: `var l: [Double] = [1, 2]` (ahi los numeros
  del literal son `Double`), parametros, retornos, campos, `[[Double]]` y `{String: [Double]}`. `l[i]`,
  `push`, `insert`, `pop`, `remove`, `clear`, `for v in l`, trozos y `+` funcionan igual que en una
  lista de enteros. Un `[Double]` gasta 8 bytes por elemento; un `[Float]`, 4. Un `[Float]` no vale
  donde va un `[Double]` (se guardan distinto): es un error.

Funciones matematicas (con fdlibm; un `Int` o un `Float` entra como `Double` y sale un `Double`):
`sqrt`, `pow`, `exp`, `log`, `log10`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(y, x)`, `floor`,
`ceil`, `round` (la mitad se aleja del cero: `round(2.5)` es `3.0`), `trunc`, `fmod`, `abs`, `is_nan` e
`is_inf`. Los angulos van en radianes. Dan los mismos digitos con y sin `--fpu` (alguna vez, el ultimo no).
Sin FPU son lentas: en un A1200, `sin` tarda unos 7 ms y `pow` unos 20; con una 68882, 0,1 y 0,25 ms.

```
h = sqrt(3.0 * 3.0 + 4.0 * 4.0)     # 5.0
n = Int(round(2.5))                 # 3: Int() para guardarlo en un Int
x = fmod(-7.5, 2.0)                 # -1.5: el signo del primero
if is_nan(sqrt(Double(-1)))         # nan no es igual ni a si mismo: is_nan
```

### Inferencia de Tipos

El tipo se infiere automaticamente:

```
x = 10          # Int
name = "Dash"   # String
flag = true     # Bool
nums = [1,2,3]  # Array de Int
v = 1.5         # Float
```

### Float

```
v = 2.5
area = 3.14159 * r * r      # Int y Float se mezclan: el resultado es Float
n = Int(v)                  # 2 (trunca hacia cero)
f = Float(7) / 2            # 3.5 (7 / 2 entre enteros da 3)
Print "v = " + v            # v = 2.5
Print "#{v} metros"

struct Cuerpo
    masa: Float
end

func doble(x: Float) -> Float
    return x * 2.0
end
```

- Un literal decimal necesita digitos a los dos lados del punto: `1.0`, no `1.` (asi `1..10` sigue siendo un rango).
- Una variable que empezo siendo Int no puede recibir un Float (`n = 0` y luego `n = 2.5` es error):
  declarala con `n = 0.0` o convierte con `Int()`.
- `%` solo con enteros. Las listas guardan enteros, `Bool`, textos, `Fixed`, structs, listas y
  diccionarios, pero no `Float` (`[1.5, 2.0]` es un error): usar un struct con campos `Float` o `Fixed`.
- `./dash --fpu` compila para 68020 + FPU 68881/68882: los Float usan instrucciones de la FPU
  (mucho mas rapido, y el ejecutable es mas pequeno). En una maquina sin FPU, libnix muestra un
  aviso del sistema y el programa termina. Como LightWave: una version para cada maquina.
- Sin `--fpu` (un 68000 no tiene FPU) las operaciones son por software (rutinas de GCC en
  `runtime/softfloat`, unos 4 KB, solo si el programa usa Float). No dependen de
  `mathieeesingbas.library`, que con Kickstart 3.1 sin FPU se cuelga en FS-UAE.

### Variables globales

Una variable global se declara fuera de `Main` y de las funciones, con `var`, su nombre y su tipo.
El tipo es obligatorio (`var x = 5` es un error de sintaxis). El valor es opcional: sin el, empieza
en 0 (o `nil` en textos, listas, diccionarios y structs).

```
var puntos: Int = 0
var nombres: [String] = []
var titulo: String = "Dash"
var total: Int                  # 0

func sumar(n)
    puntos = puntos + n         # las funciones del programa la ven y la cambian
end

Main
    sumar(10)
    Print puntos                # 10
end
```

Las funciones de un modulo importado no ven las globales del programa (ver
[Modulos e Imports](#21-modulos-e-imports)). Dentro de `Main` o de una funcion, `var nombre: Tipo = valor`
declara una variable local con su tipo.

### Ambito de las variables

Una variable creada dentro de un bloque (`if`, `elif`, `else`, `while`, `for`) solo existe en ese
bloque. Desde dentro se ven y se cambian las del bloque de fuera:

```
a = 1
if a == 1
    b = 2                       # b solo existe dentro del if
    a = 3                       # cambia la a de fuera
end
Print a                         # 3
Print b                         # error: Variable 'b' is not defined
```

Para usar despues un valor calculado dentro, crear la variable antes del bloque (`b = 0`).

[Volver al índice](#tabla-de-contenidos)

---

<a id="4-constantes"></a>

## 4. Constantes

Las constantes se definen con `const` y no pueden modificarse:

```
const MAX_VIDAS = 3
const SCREEN_WIDTH = 320
const SCREEN_HEIGHT = 200
const GAME_TITLE = "Space Invaders"
const DEBUG_MODE = true
const AREA = SCREEN_WIDTH * SCREEN_HEIGHT   # expresion entera: se calcula al compilar
const NOMBRES = ["uno", "dos"]               # otra expresion (lista, diccionario...): va tal cual donde se usa
const BIT_FUEGO = 1 << 7
```

El valor es un literal (numero, texto, `true`/`false`, `Float`) o una expresion entera de numeros y
constantes declaradas antes (`+ - * / %` y los operadores de bits); se calcula al compilar, en 32 bits.
Cualquier otra expresion (una lista, un diccionario...) se pone tal cual en cada sitio donde se usa la
constante: cada uso es un valor nuevo, y cambiarlo no cambia la constante. Igual con `./dash` y con `--gcc`.

### Uso de Constantes

```
Main
    Print GAME_TITLE

    for i in (1..MAX_VIDAS)
        Print "Vida: "
        Print i
    end

    if DEBUG_MODE
        Print "Modo debug activo"
    end
end
```

[Volver al índice](#tabla-de-contenidos)

---

<a id="5-operadores"></a>

## 5. Operadores

### Operadores Aritmeticos

| Operador | Operacion | Ejemplo |
|----------|-----------|---------|
| `+` | Suma | `a + b` |
| `-` | Resta | `a - b` |
| `*` | Multiplicacion | `a * b` |
| `/` | Division | `a / b` |
| `%` | Modulo | `a % b` |
| `-` | Negacion (unario) | `-x` |

```
resultado = (10 + 5) * 2    # 30
resto = 17 % 5              # 2
negativo = -valor
```

### Operadores de Bits

Sobre enteros (un `Float` o un `Fixed` se convierte antes con `Int()`):

| Operador | Operacion | Ejemplo |
|----------|-----------|---------|
| `&` | Y de bits | `color & 0xFF` |
| `\|` | O de bits | `flags \| 4` |
| `^` | O exclusivo | `a ^ b` |
| `~` | Complemento (unario) | `~mascara` |
| `<<` | Desplazar a la izquierda | `1 << 4` |
| `>>` | Desplazar a la derecha (aritmetico: conserva el signo) | `rgb >> 16` |

Precedencia como en Python: los desplazamientos van por encima de `&`, que va por encima de `^`, que
va por encima de `|`; todos por debajo de `+ -` y por encima de las comparaciones. Asi `1 + 2 << 1`
es 6 y `a & 4 == 4` es `(a & 4) == 4` (en C seria al reves). `~` va como el `-` unario.

```
const MASCARA = 1 << 4             # una const puede ser una expresion entera de numeros y
const TODOS = (1 << 8) - 1         # constantes de antes: se calcula al compilar (255)
rojo = (rgb >> 16) & 0xFF
if flags & MASCARA != 0
    Print "activo"
end
```

### Operadores de Comparacion

| Operador | Significado |
|----------|-------------|
| `==` | Igual a |
| `!=` | Diferente de |
| `<` | Menor que |
| `>` | Mayor que |
| `<=` | Menor o igual |
| `>=` | Mayor o igual |

Con textos, `==` y `!=` comparan el contenido, y `<`, `>`, `<=`, `>=` el orden: byte a byte, como
`strcmp` (`"abc" < "abd"`, `"" < "a"`, mayusculas antes que minusculas).

Las comparaciones se encadenan como en Python: `1 <= a <= 10` es `1 <= a and a <= 10`. El valor
del medio se escribe dos veces, así que no puede llamar a una función (es un error): se guarda antes
en una variable, o se usa `in`.

### Pertenencia: in

`x in ...` es `true` si x está en lo que sigue; `x not in ...` es lo contrario (lo pidió David Martínez).

| Forma | Es cierto si |
|-------|--------------|
| `x in (a..b)` | `x` está entre `a` y `b`, los dos incluidos (como el `for`); `(10..1)` también vale de 1 a 10 |
| `x in (a..b step s)` | `x` es uno de los números que daría `for i in (a..b step s)` |
| `x in lista` | algún elemento es igual a `x` (textos: el mismo texto; structs: el mismo objeto) |
| `x in texto` | `x` es un trozo del texto (`str_contains`) o, si es un carácter, uno de sus caracteres |
| `x in diccionario` | `x` es una de sus claves (`d.has(x)`) |

```
if a in (1..10)
    Print "entre 1 y 10"
end
if dia not in ["sábado", "domingo"]
    Print "laborable"
end
if s[0] in "aeiou"
    Print "empieza por vocal"
end
```

Con un rango, todo son enteros (`Int()` convierte un Float o un Fixed). Con `x` una variable, una lista
escrita ahí, `x in [1, 5, 9]`, se queda en `x == 1 or x == 5 or x == 9`, sin crear la lista.

### Operadores Logicos

| Operador | Significado |
|----------|-------------|
| `and` | Y logico |
| `or` | O logico |
| `not` | Negacion |

```
if x > 0 and x < 100
    Print "En rango"
end

if not activo or pausado
    Print "Detenido"
end
```

### Concatenacion de Strings

```
saludo = "Hola " + nombre + "!"
Print saludo
```

### Interpolacion

Dentro de `#{...}` va cualquier expresion: una variable, una llamada, una cuenta, un campo, un elemento...

```
Print "Hola #{nombre}, tienes #{puntos * 10} puntos"
Print "#{p.x},#{p.y} de #{lista.length} (#{doble(n)})"
Print "#{a}#{b}"            # siempre texto: con a = 1 y b = 2 da "12"
Print "#{str_upper(\"ok\")}"   # las comillas de dentro van escapadas: \"
```

El resultado es siempre un texto, aunque solo haya un numero (`"#{n}"`). Un `#{` sin su `}` se queda tal cual.

### Funciones de texto

Devuelven textos nuevos (el original no cambia) o numeros. Las posiciones empiezan en 0.

| Funcion | Que hace |
|---|---|
| `s.length`, `s[i]` | Longitud y caracter en la posicion `i` (`""`/0 fuera del texto) |
| `str_code(s, i)`, `Int(s[i])` | Codigo del caracter (0-255, Latin-1) |
| `str_char(codigo)` | Texto de un caracter con ese codigo |
| `str_find(s, sub)`, `str_find_from(s, sub, desde)` | Posicion de `sub`, o -1 |
| `str_find_any(s, signos, desde)` | Posicion del primer caracter que es uno de los de `signos`, o -1 |
| `str_starts(s, prefijo)`, `str_ends(s, sufijo)` | Empieza / termina por |
| `str_lower(s)`, `str_upper(s)` | Minusculas / mayusculas (tambien `Ñ`, `É`...) |
| `str_trim(s)` | Sin espacios, tabuladores ni saltos de linea a los lados |
| `Int(s)`, `str_to_int(s, base)` | Numero escrito en el texto (`Int("42")`, `str_to_int("ff", 16)`) |
| `str_from_int(n, base)` | Numero escrito en otra base (`str_from_int(255, 16)` = `"ff"`) |
| `str_replace(s, de, a)` | Cambia todas las apariciones de `de` por `a` |
| `str_contains(s, sub)` | Si `sub` esta en `s` (`""` esta en todos) |
| `str_split(s, sep)` | Los trozos entre cada `sep`, en una lista nueva `[String]`; con `sep` `""` o si no esta, `[s]`; dos `sep` seguidos dan `""` |
| `str_join(lista, sep)` | Lo contrario: los textos de una lista `[String]` uno tras otro, con `sep` entre cada dos; `""` con la lista vacía |
| `file_read_text(nombre)` | El fichero entero como texto (`nil` si no se puede leer) |
| `file_write_text(nombre, texto)` | Escribe el texto como fichero entero (`true` si fue bien) |
| `str_from_buffer(buffer, desde, n)` | Texto con `n` bytes de un buffer |
| `str_to_buffer(s, buffer, desde)` | Copia los bytes del texto al buffer; devuelve cuantos |

Un texto termina en el primer byte 0, asi que al leer ficheros o buffers los bytes 0 se
convierten en espacios. Para datos binarios, usar los buffers (`buffer_get_byte`...).

Recorrer un texto largo por posicion es rapido: la longitud de los textos largos se
recuerda, asi que `while i < s.length` con `s[i]` no lo mide en cada vuelta.

```
linea = str_trim(linea)
if str_starts(linea, "#")
    continue
end
p = str_find(linea, "=")
clave = str_lower(linea[:p])
valor = Int(linea[p + 1:])
```

#### Expresiones regulares y comodines

Sobre textos UTF-8 (lo de fuera de ASCII, de `latin1_to_utf8`); posiciones y largos en bytes, como `utf8_next`.

| Funcion | Que hace |
|---|---|
| `regex_match(patron, texto, sin_mayusculas)` | Si el texto entero cumple el patron |
| `regex_find(patron, texto, desde, sin_mayusculas)` | Donde empieza lo primero que lo cumple desde el byte `desde`, o -1; `regex_length()` da su largo |
| `regex_group(n)` | El texto del grupo `n` de lo último que encajó (0: todo); `""` si no participó (lo pidió David Martínez) |
| `regex_groups()` | Un `[String]` con el texto de los grupos 1 a `regex_group_count()` |
| `regex_group_start(n)`, `regex_group_length(n)` | Dónde empieza el grupo (-1 si no participó) y cuántos bytes mide |
| `regex_group_parent(n)` | El grupo que contiene al `n` (0 si ninguno): para montar el árbol de los anidados |
| `regex_error()` | Por que esta mal el ultimo patron (`""` si esta bien); uno malo da `false` o -1, sin parar el programa |
| `wildcard_match(patron, texto, sin_mayusculas)` | Comodines de Excel sobre el texto entero: `*` lo que sea, `?` un caracter, `~` delante de un caracter lo toma tal cual (`~*`, `~?`, `~~`) |

Sintaxis de ICU en lo comun: `.` (no salto de linea), `*`, `+`, `?`, `{m}`, `{m,}`, `{m,n}` (y las vagas `*?`, `+?`,
`??`), `[abc]`, `[a-z]`, `[^...]`, `^`, `$`, `\d`, `\w`, `\s` y sus contrarios en mayuscula, `\b`, `\B`, `\t`, `\n`,
`\xhh`, `\x{h...}`, `\uhhhh`, `\.` y demas signos, `|`, grupos `( )` y `(?: )`; `(?i)` al principio ignora mayusculas.
No hay referencias atras, miradas adelante ni cuantificadores posesivos (dan error). Las mayusculas se comparan en
ASCII, Latin-1, Latin extendido A, griego y cirilico. Nunca se cuelga: `(a*)*b` sobre muchas `a` acaba enseguida.
Con bucles que pueden dar vueltas vacias, como `(a|b*)*`, `regex_find` puede dar un largo distinto del de ICU.
En un A1200, comparar un texto corto tarda unos 0,7 ms; con comodines, 0,3 ms.

```
if regex_match("D.", celda, false)        # VLOOKUP de ODF: "D." encuentra "DD"
p = regex_find("\\d+", texto, 0, false)    # en un literal de Dash, "\\d" es \d
n = regex_length()
if regex_match("(\\d+)-(\\d+)", "91-555", false)
    Print regex_group(1) + " y " + regex_group(2)   # 91 y 555
end
```

Los grupos se numeran por el orden de su `(`, desde 1; `(?: )` no cuenta. En un grupo que se repite queda la
última vuelta, como en Python.

### Precedencia de Operadores

De mas fuerte a mas debil:

1. `-` y `~` (unarios)
2. `*`, `/`, `%`
3. `+`, `-`
4. `<<`, `>>`
5. `&`
6. `^`
7. `|`
8. `==`, `!=`, `<`, `>`, `<=`, `>=`, `in`, `not in`
9. `not` (como en Python: `not a == b` es `not (a == b)`)
10. `and`
11. `or`

[Volver al índice](#tabla-de-contenidos)

---

<a id="6-estructuras-de-control"></a>

## 6. Estructuras de Control

### If / Else

```
if condicion
    # codigo si verdadero
end

if edad >= 18
    Print "Adulto"
else
    Print "Menor"
end
```

### If / Elif / Else

Con `elif` se encadenan condiciones sin anidar; se prueba cada una en orden y solo se ejecuta
la primera que se cumple (o el `else`, si ninguna):

```
if puntos >= 1000
    Print "Experto"
elif puntos >= 500
    Print "Intermedio"
else
    Print "Principiante"
end
```

Es lo mismo que anidar un `if` dentro del `else` (y genera el mismo C).

### While

```
contador = 10
while contador > 0
    Print contador
    contador = contador - 1
end
Print "Despegue!"
```

### For con Rango

Itera desde `inicio` hasta `fin` (ambos incluidos):

```
# Imprime 1, 2, 3, 4, 5
for i in (1..5)
    Print i
end

# Hacia atrás: 5, 4, 3, 2, 1 (los dos límites son constantes y inicio > fin)
for i in (5..1)
    Print i
end

# Con paso: 0, 5, 10 / 10, 7, 4, 1
for i in (0..10 step 5)
    Print i
end
for i in (10..1 step -3)
    Print i
end

# Cuenta regresiva usando variable: con límites variables el rango
# siempre sube ((1..0) no da vueltas), así que hace falta step -1
for i in (n..1 step -1)
    Print i
end
```

`step` no puede ser 0. Si es una variable, su signo decide al ejecutar si el bucle sube o baja.

### For Each (Iteracion de Arrays)

```
enemigos = [enemy1, enemy2, enemy3]

for enemigo in enemigos
    enemigo.mover(1, 0)
end
```

### break y continue

```
for i in (1..10)
    if i % 2 == 0
        continue        # salta los pares
    end
    if i > 7
        break           # termina el bucle
    end
    Print i
end
```

Solo valen dentro de un `while` o `for`. Dentro de cualquier manejador `On ...` del `EventLoop`
(`On Close`, `On Key`, `On Gadget`, `On Menu`, `On Click`, `On RightClick`, `On Inactive`, `On Timer`), aunque el `EventLoop` esté
dentro de un bucle, son un error: para salir del `EventLoop` se usa `Stop`.

### Comandos de Control

| Comando | Efecto |
|---------|--------|
| `Print x` | Escribe `x` y un salto de línea; `Print x, newline = false`, sin el salto (ver [Print](#print-escribir-en-la-salida)) |
| `Stop` | Sale del EventLoop y termina programa |
| `Wait n` | Espera `n` segundos (`Wait 2`; `n` puede ser una expresion) |
| `break` | Sale del `while`/`for` más interno |
| `continue` | Salta a la siguiente vuelta del `while`/`for` más interno |
| `return valor` | Retorna de una funcion con valor |
| `return` | Retorna de una funcion sin valor |

[Volver al índice](#tabla-de-contenidos)

---

<a id="7-funciones"></a>

## 7. Funciones

### Definicion Basica

```
func saludar()
    Print "Hola!"
end

func duplicar(n)
    return n * 2
end
```

### Con Anotaciones de Tipo

```
func sumar(a: Int, b: Int) -> Int
    return a + b
end

func crear_mensaje(nombre: String) -> String
    return "Bienvenido " + nombre
end

func siguientes(a: Array) -> Array     # lista de enteros
    return [a[0] + 1, a[1] + 1]
end
```

Tipos que se pueden escribir: `Int`, `Float`, `Fixed`, `String`, `Bool`, `Array`, `Pointer`, `Func`, `Void`,
listas `[T]`, diccionarios `{String: T}` o `{Int: T}` y el nombre de un struct o de un enum. Cualquier otro nombre es un error (antes se tomaba como `Int` sin avisar).
Un campo `Array` de un struct se libera con el struct, igual que un campo de tipo struct.

El `return` se comprueba contra el tipo declarado: es un error devolver un texto donde va un numero o un
`Bool` (y al reves), un struct de otro tipo, `nil` en una funcion de `Int`, `Float`, `Fixed` o `Bool`, o un
valor en una funcion `Void`. Un entero vale para `Bool` y para `Fixed` (se convierte).

Lo mismo con lo que se da a un parametro, a un campo o a un constructor: un struct donde se pide un diccionario,
una lista donde va un texto o un texto donde va un numero son un error (antes se leia una cosa como si fuera la
otra). Solo se avisa de lo seguro: un elemento de un `Array` puede ser cualquier cosa, y `0` vale por `nil`.

### Llamada a Funciones

```
saludar()
resultado = duplicar(21)
suma = sumar(10, 20)
```

Todo se calcula de izquierda a derecha, tal como está escrito: en `f(a(), b())` se llama a `a()`, luego a `b()` y por
último a `f`; en `total + suma()`, `total` se lee antes de llamar a `suma()`, aunque `suma()` lo cambie. La excepción es
guardar algo: en `lista[i] = f()`, `p.x = f()` y `lista.push(f())`, primero se calcula el valor, y luego dónde va. (Desde la 3.3.0; antes dependía de la
expresión y de la máquina.)

### Funciones Recursivas

```
func factorial(n)
    if n <= 1
        return 1
    end
    return n * factorial(n - 1)
end
```

### Funciones como valores y lambdas

Una funcion se puede pasar a otra por su nombre. El parametro que la recibe se declara `Func` y se
llama como una funcion. Una lambda es una funcion sin nombre: `fn(x) -> expresion`, o con varias
lineas, `fn(x) ... end` con su `return`.

```
func doble(x: Int) -> Int
    return x * 2
end

func aplicar(f: Func, v: Int) -> Int
    return f(v)
end

Main
    Print aplicar(doble, 5)              # 10
    Print aplicar(fn(x) -> x + 1, 9)     # 10
    triple = fn(x) -> x * 3
    Print triple(2)                      # 6
    g = doble                            # una funcion con nombre, en una variable
    Print g(4)                           # 8
    cuadrado = fn(x)
        y = x * x
        return y
    end
    Print cuadrado(3)                    # 9
end
```

Una lambda no captura variables: solo ve sus parametros, las globales, las constantes y las funciones.
Usar una variable local de fuera es un error (`lambdas cannot use local variables from outside`); hay
que pasarla como parametro. Una funcion con nombre se guarda en una variable sin parentesis: `g = doble`,
`var g: Func = doble` o una global `var g: Func = doble`; despues `g(4)` la llama.

[Volver al índice](#tabla-de-contenidos)

---

<a id="8-estructuras-structs"></a>

## 8. Estructuras (Structs)

### Definicion

```
struct Enemigo
    x: Int
    y: Int
    vida: Int = 100     # Valor por defecto
    nombre: String
end
```

### Creacion de Instancias

```
# Constructor: los campos en orden
e1 = Enemigo(100, 50, 100, "Alien")

# Acceso a campos
Print e1.x
Print e1.nombre
e1.vida = e1.vida - 10
```

Los ultimos campos se pueden omitir si tienen valor por defecto: toman ese valor. Los demas son
obligatorios (`Struct 'X' expects 1-2 arguments`):

```
struct Bala
    x: Int
    y: Int = 0
    velocidad: Int = 4
end

b1 = Bala(10)            # y = 0, velocidad = 4
b2 = Bala(10, 20)        # velocidad = 4
b3 = Bala(10, 20, 8)
```

### Structs dentro de structs

Un campo puede ser de otro tipo struct. Se lee y se asigna encadenando puntos:

```
struct Punto
    x: Int
    y: Int
end

struct Sprite
    pos: Punto
end

s = Sprite(Punto(10, 20))
s.pos.x = 15            # también self.pos.x dentro de un método
Print s.pos.x

var lista: [Punto] = [Punto(1, 2), Punto(3, 4)]
lista[0].x = 5          # el campo de un elemento de una lista (también caja.items[i].nombre)
lista[0].mover(1)       # y sus métodos; d["k"].push(x) en un {String: [T]}
jugador().pos.x = 0     # el campo de lo que devuelve una función (-> Sprite)
```

Para asignar `a.b.c` el compilador tiene que saber que `a.b` es un struct: la variable
debe venir de un constructor (`Sprite(...)`), de una función con tipo de retorno struct,
o ser un parámetro con tipo (`func f(s: Sprite)`). Si no, da error.
Asignar un campo que el struct no tiene también es error.

### Metodos

```
struct Jugador
    x: Int = 0
    y: Int = 0
    velocidad: Int = 5

    func mover(dx, dy)
        self.x = self.x + dx * self.velocidad
        self.y = self.y + dy * self.velocidad
    end

    func dibujar()
        gfx_rect(self.x, self.y, self.x + 16, self.y + 16)
    end

    func reset()
        self.x = 160
        self.y = 100
    end
end

Main
    player = Jugador(160, 100, 5)
    player.mover(1, 0)      # Mueve a la derecha
    player.dibujar()
end
```

### Interfaces

Una `interface` dice que metodos tiene algo, sin campos ni cuerpo. Un struct que la tiene lo dice tras su nombre
(`struct Escribir: Orden`, o varias: `struct Cuadro: Figura, Orden`) y tiene esos metodos con los mismos
parametros y el mismo tipo de vuelta. Un valor de la interfaz (variable, parametro, campo, retorno, elemento de
una lista) es cualquier struct que la tenga, y al llamar a un metodo se usa el de su struct:

```
interface Orden
    func hacer() -> String
    func deshacer() -> String
end

struct Escribir: Orden
    texto: String
    func hacer() -> String
        return "escribo " + self.texto
    end
    func deshacer() -> String
        return "borro " + self.texto
    end
end

Main
    var pila: [Orden] = []
    pila.push(Escribir("hola"))
    o = pila.pop()
    Print o.deshacer()      # el deshacer de Escribir
end
```

- No cuesta memoria por objeto: los metodos van en una tabla de la ficha de tipo que ya tiene cada struct. Llamar
  cuesta solo dos lecturas mas que un metodo normal.
- No se pueden crear (`Orden()` es un error), no tienen campos y solo se les llaman sus metodos.
- Un struct que no tiene la interfaz no vale donde va ella, y un valor de la interfaz no vale donde va un struct
  concreto: no hay forma de bajar de la interfaz al struct.
- `nil` vale como en cualquier struct.

[Volver al índice](#tabla-de-contenidos)

---

<a id="9-enumeraciones"></a>

## 9. Enumeraciones

### Definicion

```
enum Estado
    MENU
    JUGANDO
    PAUSADO
    GAME_OVER
end

enum Direccion
    ARRIBA = 0
    ABAJO = 1
    IZQUIERDA = 2
    DERECHA = 3
end

enum Resultado
    ERROR = -1      # valores negativos y hexadecimales (0xFF) permitidos
    OK              # sigue contando: 0
end
```

Sin `=`, cada valor es el anterior + 1 (el primero, 0).

Tambien en una linea, separados por comas: `enum Estado IDLE, RUN, STOP end`.

### Uso

```
estado_actual = Estado.MENU

if estado_actual == Estado.JUGANDO
    actualizar_juego()
end

direccion = Direccion.ARRIBA
```

[Volver al índice](#tabla-de-contenidos)

---

<a id="10-arrays"></a>

## 10. Arrays

### Creacion

```
numeros = [1, 2, 3, 4, 5]
nombres = ["Ana", "Bob", "Carlos"]
vacio = []
```

### Acceso y Modificacion

```
primero = numeros[0]      # Acceso (indice 0)
numeros[2] = 100          # Modificacion
```

### Propiedades

```
longitud = numeros.length
```

### Slicing (Rebanado)

```
arr = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9]

sub1 = arr[2:5]     # [2, 3, 4]
sub2 = arr[:3]      # [0, 1, 2]
sub3 = arr[7:]      # [7, 8, 9]
```

### Iteracion

```
for num in numeros
    Print num
end
```

### Unir listas

`a + b` crea una lista nueva con los elementos de las dos (las originales no cambian). Sirve para
listas de enteros, de textos, de structs y de listas; la nueva es del tipo de la primera que lo
tenga (`[] + enemigos` es una lista de `Enemigo`).

```
numeros = numeros + [6, 7]
todos = enemigos + [Enemigo(90, 3)]
```

Sumar listas de tipos distintos (`[1] + ["a"]`) o una lista con otra cosa (`lista + 3`) es un error.
Cada suma copia la lista entera: para ir anadiendo uno a uno, `push`.

### Listas que crecen

| Metodo | Que hace |
|---|---|
| `l.push(x)` | Anade `x` al final |
| `l.insert(i, x)` | Anade `x` en la posicion `i` (0 a `l.length`); los de detras se mueven |
| `l.pop()` | Quita y devuelve el ultimo |
| `l.remove(i)` | Quita el de la posicion `i` |
| `l.clear()` | Deja la lista vacia |
| `l.sort(f)` | La ordena con la funcion `f(a, b)`, sin cambiar el orden de los iguales |
| `l.has(x)` | `true` si algun elemento es igual a `x`: lo mismo que `x in l` (lo pidio Forja) |

Funcionan tambien a traves de campos (`nodo.hijos.push(h)`, `self.lista.clear()`). Al llenarse,
la lista pasa a un bloque del doble de tamano: anadir 20.000 elementos uno a uno tarda menos de
medio segundo en un A1200. La lista es duena de sus textos y structs: `remove` y `clear` los
sueltan, y `pop` se los entrega a quien lo recibe. Meter algo de otro tipo (`l.push(5)` en una
`[String]`) es un error.

`l.sort(f)` ordena la lista (por mezcla, estable: los iguales quedan como estaban). `f` recibe dos elementos y
devuelve `Bool` (`true` si `a` va antes que `b`) o `Int` (negativo si `a` va antes, 0 si son iguales, positivo
si va despues). Puede ser una funcion del programa, una lambda o una variable `Func` (esa, que devuelva `Int`).
Ordenar 1.000 enteros tarda unos 0,36 s en un A1200; 1.000 `Double`, unos 1,3 s sin FPU.

```
func por_nota(a: Fila, b: Fila) -> Int
    return a.nota - b.nota
end
filas.sort(por_nota)
numeros.sort(fn(a, b) -> a < b)
```

```
var pila: [String] = []
pila.push("a")
pila.push("b")
Print pila.pop()             # b
```

### Listas de structs y de listas

Una lista cuyo literal tiene solo structs del mismo tipo, solo textos o solo listas sabe
lo que guarda: sus elementos se leen con su tipo y la lista es duena de ellos.

```
enemigos = [Enemigo(0, 10), Enemigo(50, 10)]
enemigos[1] = Enemigo(80, 5)     # el Enemigo anterior se libera
e = enemigos[0]                  # e es un Enemigo
Print enemigos[1].vida
for x in enemigos
    Print x.x
end
filas = [[1, 2], [3, 4]]
Print filas[1][0]
```

### Diccionarios

Un diccionario guarda valores por clave de texto. Su tipo es `{String: T}`:

```
edades = {"Ana": 30, "Bob": 25}
edades["Eva"] = 41             # anade o cambia
Print edades["Ana"]            # 30; una clave que no esta da 0 (nil en textos y structs)
Print edades.get("Zoe", -1)    # -1: el valor, o el de por defecto si no esta (una sola busqueda)
if edades.has("Bob")
    edades.remove("Bob")
end
Print edades.length            # 2
for nombre in edades.keys()    # lista de las claves (en cualquier orden)
    Print nombre
end

var cabeceras: {String: String} = {}
cabeceras["Host"] = "ejemplo.org"
```

Con claves enteras, `{Int: T}`: lo mismo, y `keys()` da una lista de `Int`. Una clave de otro tipo es un
error al compilar.

```
estilos = {0: "normal", 7: "titulo"}
var celdas: {Int: Celda} = {}
celdas[fila * 1024 + columna] = Celda(...)
```

Los valores pueden ser `Int`, `Bool`, `String`, structs, listas u otros diccionarios
(`{String: {String: T}}`), y el diccionario es dueno de ellos como una lista; tambien hay
listas de diccionarios (`[{String: T}]`). Una variable que toma uno de ellos (`x = d[k]`, `y = l[0]`)
es un diccionario de su tipo, sin declararla con `var`. `for k in d.keys()` no crea la lista de claves si el
cuerpo no cambia ese diccionario. `d.clear()` lo vacia. Tambien se escribe a traves de campos
(`hoja.reglas["color"] = "red"`). Buscar, anadir y quitar cuestan lo mismo con 10 claves
que con 10.000 (tabla hash).

`d.get(clave, defecto)` busca una vez: `if d.has(k)` seguido de `d[k]` busca dos. El defecto es del tipo
de los valores (`""` en un `{String: String}`); en un diccionario de structs, listas o diccionarios solo
puede ser `nil`. El resultado se usa como el de `d[k]`.

`d.copy()` da otro diccionario con lo mismo. Cambiar uno no cambia el otro, pero los structs, listas y
diccionarios que haya dentro son los mismos en los dos. Es unas cuatro veces mas rapido que recorrer las claves
y copiarlas una a una.

### nil

`nil` es "ningun struct, lista, diccionario o texto". Una variable que empieza vacia necesita su tipo:

```
struct Nodo
    valor: Int
    siguiente: Nodo
end

var lista: Nodo = nil            # lista enlazada vacia
for i in (1..10)
    lista = Nodo(i, lista)
end
n = lista
while n != nil
    Print n.valor
    n = n.siguiente
end
nave = Nave("x", nil)            # campo "sin objetivo"
if buscar(lista, 3) == nil
    Print "no esta"
end
```

- `x = nil` suelta lo que tenia `x`; `x == nil` y `x != nil` comparan el puntero (tambien en textos).
- Solo para structs, listas, diccionarios y `String`: `n = nil` con un entero da error, y `x = nil` sin
  `var x: Tipo` tambien.
- Leer o escribir un campo de `nil`, o llamar a un metodo de `nil`, para el programa con
  `Error: campo de nil (en prog.dash:12)` y el codigo de retorno 20 (ver "Errores en tiempo de
  ejecucion"). Sin la comprobacion, leer daria basura de la memoria baja y escribir iria a la direccion 0
  y colgaria el Amiga. Con `--memcheck` avisa (`memcheck: ERROR campo de nil`) y sigue.

### Tipos de lista: `[T]`

`[T]` es una lista de `T`: `[Int]`, `[String]`, `[Enemigo]`, `[[Int]]`. Con ese tipo, la lista
conserva el de sus elementos al pasar por una variable global, un parametro, el valor de una
funcion o un campo de un struct:

```
var NOMBRES: [String] = ["Ana", "Bob"]

struct Nodo
    nombre: String
    hijos: [Nodo]
end

func nombres_de(n: Nodo) -> [String]
    r = [n.nombre]
    for h in n.hijos             # for recorre cualquier lista: variable, campo, llamada o literal
        r = r + [h.nombre]
    end
    return r
end
```

`Array` sigue siendo una lista sin tipo (sus elementos se leen como enteros).

[Volver al índice](#tabla-de-contenidos)

---

<a id="11-screens-pantallas"></a>

## 11. Screens (Pantallas)

Cada función explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, Entrada y pantallas](BUILTINS.md#input_functions).

Las screens en Amiga son superficies de dibujo independientes que pueden tener su propia resolucion, profundidad de color y paleta. Dash proporciona funciones para crear screens que clonan el Workbench o screens personalizadas.

### Clonar Workbench

La funcion `screen_open()` clona el modo de display del Workbench, incluyendo resolucion, modo de video y pens del sistema:

```
# Abrir screen clonando Workbench con 16 colores (4 bitplanes)
screen_open(4, "Mi Aplicacion")

# Con 32 colores (5 bitplanes)
screen_open(5, "Juego 32 colores")
```

Esta funcion:
- Bloquea el Workbench para leer sus propiedades
- Obtiene el ModeID del ViewPort
- Copia los DrawInfo pens para consistencia visual
- Crea una screen con el mismo modo de display

### Screen Personalizada

Para screens con dimensiones especificas, usa `screen_open_custom()`:

```
# Screen 320x256 con 32 colores
screen_open_custom(320, 256, 5, "Juego Retro")

# Screen 640x480 con 256 colores (para RTG)
screen_open_custom(640, 480, 8, "Aplicacion HiRes")

# Screen 1280x720 para monitores modernos
screen_open_custom(1280, 720, 8, "App Moderna")
```

Esta funcion usa `BestModeID()` para encontrar el mejor modo de display que soporte las dimensiones solicitadas. Si no encuentra uno especifico, usa el modo del Workbench como fallback.

### Cerrar Screen

```
screen_close()
```

Cierra la screen abierta y libera recursos.

### Ejemplo Completo

```
Window MiVentana
    title "Demo Screen"
    width 300
    height 200
    left 10
    top 20
end

Main
    # Abrir screen clonando Workbench
    screen_open(4, "Demo Dash")

    # Abrir ventana en la screen
    MiVentana.open

    # Configurar paleta personalizada
    gfx_rgb(0, 0, 0, 8)      # Fondo azul oscuro
    gfx_rgb(1, 15, 15, 15)   # Blanco
    gfx_rgb(2, 15, 0, 0)     # Rojo
    gfx_rgb(3, 0, 15, 0)     # Verde

    # Dibujar
    gfx_pen(1)
    gfx_text_at(50, 100, "Hola desde Dash!")

    # Esperar tecla
    key_wait()

    # Cerrar todo
    close_window()
    screen_close()
end
```

### Funciones de Screen

| Funcion | Descripcion |
|---------|-------------|
| `screen_open(depth, title)` | Clona Workbench con profundidad especificada |
| `screen_open_custom(w, h, depth, title)` | Screen con dimensiones personalizadas |
| `screen_close()` | Cierra la screen actual |

### Notas Importantes

- Las ventanas abiertas despues de `screen_open()` se abren automaticamente en esa screen
- La profundidad (depth) determina el numero de colores: 4=16, 5=32, 6=64, 8=256
- En sistemas RTG, `screen_open_custom()` puede usar resoluciones no nativas
- Siempre cierra la screen al terminar para liberar recursos

[Volver al índice](#tabla-de-contenidos)

---

<a id="12-ventanas-y-eventos"></a>

## 12. Ventanas y Eventos

Cada función explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, Intuition](BUILTINS.md#intuition_expanded).

### Definicion de Ventana

```
Window MiVentana
    title "Mi Aplicacion"
    width 400
    height 300
    left 50
    top 50
    closegadget true
    dragbar true
    depthgadget true
    sizegadget false
end
```

### Propiedades de Ventana

| Propiedad | Descripcion | Tipo |
|-----------|-------------|------|
| `title` | Titulo de la ventana | String |
| `width` | Ancho en pixeles | Int |
| `height` | Alto en pixeles | Int |
| `left` | Posicion X inicial | Int |
| `top` | Posicion Y inicial | Int |
| `closegadget` | Boton de cerrar | Bool |
| `dragbar` | Barra para arrastrar | Bool |
| `depthgadget` | Gadget de profundidad | Bool |
| `sizegadget` | Permite redimensionar (por defecto `false`) | Bool |
| `borderless` | Sin bordes (por defecto `false`) | Bool |
| `activate` | Activa la ventana al abrirla (por defecto `true`) | Bool |
| `rmbtrap` | El botón derecho va al programa (`On RightClick`), no a los menús (por defecto `false`) | Bool |
| `backdrop` | Ventana de fondo: siempre detrás de las demás de la pantalla, como la del Workbench con los iconos en el escritorio (por defecto `false`). Para decidirlo al ejecutar, `window_next_backdrop(true)` antes de `.open` | Bool |

`closegadget`, `dragbar` y `depthgadget` valen `true` por defecto. Una propiedad
desconocida o con un valor del tipo equivocado (`closegadget 1`) es un error.

Con `title ""`, `borderless true` y los tres botones a `false`, la ventana no tiene barra de título
(lo mismo `window_create("", x, y, w, h, 2 | 4)`).

Se pueden leer `MiVentana.width`, `.height`, `.left`, `.top` y `.title`: con la ventana
abierta dan el valor actual (tras redimensionarla o moverla); si no, el de la definición.
`.inner_left`, `.inner_top`, `.inner_width` e `.inner_height` dan la zona de dentro de los
bordes (donde se dibuja): solo con la ventana abierta (cerrada valen 0). Las ventanas de Dash
dibujan ya dentro de los bordes (GimmeZeroZero), asi que `inner_left` e `inner_top` valen 0.

### Abrir y Cerrar

```
MiVentana.open      # Abre la ventana
MiVentana.close     # Cierra la ventana (dentro de su EventLoop, tambien lo termina)
```

### Ventanas por numero

Para abrir ventanas desde el codigo, sin declararlas con `Window`:

```
a = window_create("Herramientas", 10, 20, 200, 100, 0)   # devuelve 1..16 (0 si falla)
window_move(a, 100, 30)         # posicion absoluta
window_resize(a, 300, 150)
window_title(a, "Nuevo titulo")
window_to_front(a)              # tambien window_to_back, window_activate
window_close(a)
```

- `flags`: 1 = se puede redimensionar, 2 = sin bordes, 4 = sin boton de cerrar, 8 = ancho y alto son el
  interior, sin los bordes, 16 = el botón derecho al programa (`On RightClick`, como `rmbtrap`) (se suman).
- Para que quepa con cualquier fuente: `screen_font_height()` y `screen_font_text_width(texto)` miden con la
  fuente de la pantalla (la del programa o la del Workbench), que es la de las barras de titulo y la de los
  gadgets de GadTools. Con la ventana abierta, `window_border_top()`, `window_border_bottom()`,
  `window_border_left()` y `window_border_right()` dan sus bordes. Los gadgets cuentan desde el interior (la
  esquina de dentro de los bordes), asi que con el flag 8 basta medirlos:

```
alto = screen_font_height() + 6                  # un boton con la fuente de la pantalla
v = window_create("Prefs", 40, 30, 300, 4 * alto + 20, 8)    # el interior justo
y = 4                                            # la primera fila de gadgets, ya dentro
```
- La ventana creada pasa a ser la actual: los `gfx_*` dibujan en ella. El numero 0 es la ventana actual.
- Un numero que no es una ventana abierta no hace nada. Las que sigan abiertas se cierran al salir.
- Tamano minimo 40x20 (Intuition 3.1 se cuelga con una ventana de 0x0).
- Un `EventLoop` atiende también estas ventanas: sus gadgets llegan a `On Gadget` y su boton de cerrar a
  `On Close`. `event_window()` dice de cual vino el evento (su numero; 0 = la ventana del `EventLoop`):

```
EventLoop
    On Close
        if event_window() == a
            window_close(a)     # solo esa ventana
        else
            Stop
        end
    end
end
```

Los `gt_*` son de una sola ventana; para programas con muchas ventanas, gadgets por numero, ReAction
(hasta 4 ventanas, ver `ra_window_use`) o MUI.

### Event Loop

```
Main
    MiVentana.open

    EventLoop
        On Close
            Print "Cerrando..."
            Stop
        end
    end
end
```

### Ejemplo Completo

```
Window GameWindow
    title "Space Game"
    width 320
    height 256
end

Main
    Print "Iniciando juego..."
    GameWindow.open

    # Dibujar contenido inicial
    gfx_pen(1)
    gfx_text_at(100, 128, "Pulsa para jugar")

    EventLoop
        On Close
            Stop
        end
    end

    Print "Juego terminado"
end
```

[Volver al índice](#tabla-de-contenidos)

---

<a id="13-graficos"></a>

## 13. Graficos

Cada función explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, Gráficos básicos](BUILTINS.md#graphics_basic). Sprites, BOBs, mapas, copper y bitmaps: [Gráficos avanzados](BUILTINS.md#graphics_advanced).

### Configuracion de Color

```
gfx_pen(color)                  # Color de dibujo (0-31)
gfx_pen_bg(color)               # Color de fondo
gfx_pen_outline(color)          # Color de contorno

# Definir colores RGB (0-15 cada componente)
gfx_rgb(0, 0, 0, 0)             # Color 0 = Negro
gfx_rgb(1, 15, 15, 15)          # Color 1 = Blanco
gfx_rgb(2, 15, 0, 0)            # Color 2 = Rojo
gfx_rgb(3, 0, 15, 0)            # Color 3 = Verde
gfx_rgb(4, 0, 0, 15)            # Color 4 = Azul
```

### Primitivas Basicas

```
# Pixel
gfx_pixel(x, y)
color = gfx_pixel_read(x, y)

# Lineas
gfx_move(x, y)                  # Mover cursor
gfx_draw(x, y)                  # Linea hasta punto
gfx_line(x1, y1, x2, y2)        # Linea directa

# Rectangulos
gfx_rect(x1, y1, x2, y2)        # Rectangulo relleno
gfx_box(x1, y1, x2, y2)         # Rectangulo contorno

# Circulos y Elipses
gfx_circle(cx, cy, radio)              # Circulo contorno
gfx_circle_fill(cx, cy, radio)         # Circulo relleno
gfx_ellipse(cx, cy, rx, ry)            # Elipse contorno
gfx_ellipse_fill(cx, cy, rx, ry)       # Elipse rellena
```

### Poligonos

```
gfx_pen(3)
gfx_poly_begin(100, 50)         # Primer vertice
gfx_poly_add(150, 100)          # Segundo vertice
gfx_poly_add(50, 100)           # Tercer vertice
gfx_poly_end()                  # Cierra y rellena
```

Los rellenos (círculo, elipse y polígono, hasta 100 vértices) funcionan en cualquier RastPort: en una
zona de dibujo de MUI o una ventana sin sus búferes, Dash presta los suyos mientras dura el relleno.

### Texto

```
gfx_text_at(x, y, "Texto")      # Texto en posicion
gfx_text("Mas texto")           # Texto en cursor
ancho = gfx_text_len("Hola")    # Ancho en pixeles
```

### Fuentes y colores RGB

```
f = font_open("helvetica.font", 13)    # 0 si no existe (la topaz 8 de la ROM siempre esta)
                                       # (un tamano menor que 2 pide 2: el 1 y el 0 hacen que diskfont de 3.2 pise memoria)
font_use(f)                            # el texto que se dibuje despues usa esta fuente
font_style(2)                          # 0 normal, +1 subrayado, +2 negrita, +4 cursiva
ancho = font_text_width("Hola")        # con la fuente y el estilo actuales
alto = font_height()                   # y font_baseline(): de arriba a la linea base
rojo = color_pen(255, 0, 0)            # el lapiz mas parecido en la pantalla donde se dibuja
gfx_pen(rojo)
```

`font_size(f)` dice el tamano que dio el sistema (el mas cercano que tiene). `font_close(f)` cierra una
fuente antes de salir (si es la que esta en uso, antes poner otra con `font_use`). Sin ventana abierta (o con
MUI, fuera de la zona de dibujo) `font_use`, `font_style` y las medidas trabajan sobre un RastPort propio de
Dash: se puede maquetar un texto antes de pintarlo. Las fuentes de
disco necesitan `diskfont.library` y la fuente en `FONTS:`. Las fuentes abiertas y los lapices
se devuelven al salir.

### Transparencia y degradados

```
gfx_blend_rect(0, 80, 199, 99, 0x000000, 128)        # negro a medias sobre lo que ya hay (alfa 0-255)
gfx_gradient_rect(0, 40, 199, 99, 0x000000, 0, 0x000000, 230, true)   # oscurece hacia abajo
gfx_gradient_rect(0, 0, 99, 9, 0xFF0000, 255, 0xFFFF00, 255, false)   # de rojo a amarillo, a lo ancho
c = gfx_pixel_rgb(10, 10)                             # color de un pixel como 0xRRGGBB
```

En una pantalla de color real (RTG de 15, 16, 24 o 32 bits) cada pixel se mezcla de verdad con
lo que habia: se lee y se escribe por bloques de filas (`Picasso96API.library`, o `cybergraphics.library`
si no esta), unos 20 ms para 400x300 en un 68040; con alfa 255 no se lee nada. En una pantalla
de paleta (AGA, ECS, RTG de 8 bits) no hay mezcla: el color se dibuja con el lapiz mas parecido y
un tramado ordenado de 4x4 (alfa 128 pinta la mitad de los pixeles, 0 ninguno, 255 todos), con el
blitter. Lo que cae fuera de la ventana no se pinta. En un degradado cada fila (o columna) tiene su
color y su alfa; con pocos colores en la paleta, los intermedios salen del lapiz mas cercano.

### Imagenes RGB desde un buffer (video)

```
buf = buffer_alloc(640 * 360 * 3)                   # RGB24: 3 bytes por pixel, filas seguidas
gfx_rgb_draw(buf, 640, 360, 0, 0)                   # tal cual en 0, 0
gfx_rgb_draw_scaled(buf, 640, 360, 0, 0, 1024, 576) # escalado (pixel mas cercano)
```

En RTG va con `WritePixelArray` de `cybergraphics.library` o `p96WritePixelArray` de Picasso96: sin
escalar, una sola llamada; escalado, cada fila de origen se escala una vez y se escribe para todas
las filas de destino que da. En un 68040 emulado con uaegfx a 16 bits: 640x360 en unos 10 ms y a
1024x576 en unos 43 ms. En una pantalla de paleta cada color toma el lapiz mas cercano (3 bits por
canal) con `WriteChunkyPixels`, sin buscar velocidad. Lo que cae fuera de la ventana no se pinta.

### Imagenes (datatypes)

```
img = image_load("logo.png")           # 0 si no se puede leer
ancho = image_width(img)               # e image_height(img)
image_draw(img, 10, 20)                # entera en 10, 20
image_draw_part(img, 0, 8, 10, 20, 32, 16)   # el trozo 32x16 que empieza en 0, 8
peq = image_scale(img, 64, 48)         # una copia a otro tamano (otra imagen)
image_free(peq)                        # las que queden se liberan al salir
```

Lee cualquier formato con datatype en el sistema: ILBM siempre; PNG, GIF, JPEG y BMP desde
3.2 o con sus datatypes instalados. Los colores se adaptan a la pantalla de la ventana actual
(abrir la ventana antes de cargar; sin ventana, la pantalla publica por defecto). Los pixeles
transparentes no se pintan cuando el datatype da la mascara (GIF transparente en 3.2) o un
canal alfa que no sea todo 0; el `png.datatype` de 3.2 no lo da, asi que un PNG con alfa sale
con fondo.

Un programa que decodifica sus imagenes (como dashweb, con sus propios decodificadores de JPEG y
PNG) las pasa a la pantalla con `image_from_rgb(buffer, ancho, alto, alfa)`: filas de pixeles RGB
(3 bytes) o, con `alfa`, RGBA (4 bytes). Usa el `picture.datatype`
V43 (AmigaOS 3.5 y despues) para adaptar los colores a la pantalla, como con un fichero; en 3.1
de serie da 0. En una pantalla de tarjeta grafica (RTG de 15 a 32 bits, con Picasso96 o CyberGraphX)
no usa el datatype: escribe los pixeles en un bitmap como el de la pantalla, unas 20 veces mas
rapido (5 ms para 400x300 en un 68040). La imagen se usa como las de `image_load`.

El alfa de `image_from_rgb`: en una pantalla de paleta (AGA, ECS, RTG de 8 bits) se pinta el pixel con alfa de 128 o
mas y el resto no. En RTG de 15 a 32 bits se mezcla con lo que hay debajo (alfa 64: una cuarta parte
de la imagen y tres de lo de debajo), tambien en `image_draw_part` y en las copias de `image_scale`.
Es mas lento que pintar sin mezcla: lee y escribe lo de debajo. Si los alfas son solo 0 y 255, se
pinta con la mascara, sin leer nada.

### Pantalla

```
gfx_clear()                     # Limpiar con color 0
gfx_clear_color(color)          # Limpiar con color
gfx_scroll(dx, dy, x1, y1, x2, y2)  # Scroll de region
gfx_copy(sx, sy, ancho, alto, dx, dy)   # Copia un trozo de la ventana a otro sitio de ella
gfx_bits_draw(bufer, fila, ancho, alto, x, y)   # Vuelca de una vez un dibujo de un bit por pixel (fila: bytes de cada linea)
```

### Iconos del Workbench

Los iconos `.info` de programas, cajones y ficheros, como los pinta el Workbench (en 3.5 o posterior, también los
de color y PNG). Los usa el dock de Trasfondo.

```
ic = icon_load("SYS:Utilities/Clock")   # la ruta sin ".info"; 0 si no hay icono
w = icon_width(ic)                      # lo que mide, tal como se dibuja
h = icon_height(ic)
icon_draw(ic, 10, 10)                   # a su tamaño, esquina en (10, 10)
icon_draw_size(ic, 10, 10, 32, 32)      # a 32 x 32, más pequeño o más grande
icon_free(ic)
```

`icon_draw_size` deja los bordes suaves: dibuja el icono una vez sobre negro y otra sobre blanco para saber lo
transparente que es cada punto, y lo escala con la media de los puntos que cubre. Guarda el resultado hasta que se
pida otro tamaño, así que repintar sale barato. En pantallas de paleta (256 colores o menos) lo dibuja a su
tamaño, centrado en ese recuadro.

### Mas funciones de dibujo

| Funcion | Que hace |
|---|---|
| `gfx_rgb8(color, r, g, b)` | Como `gfx_rgb`, con componentes de 0 a 255 (AGA y RTG); necesita una ventana abierta |
| `gfx_mode(modo)` | Modo de dibujo: 0 solo el lapiz (JAM1), 1 lapiz y fondo (JAM2), 2 invierte lo que hay (COMPLEMENT), 4 texto invertido (INVERSVID) |
| `gfx_pattern(patron)` | Patron de 16 bits para las lineas: `0xFFFF` continua, `0xF0F0` discontinua |
| `gfx_flood(x, y, modo)` | Rellena desde `x, y` con el lapiz: modo 0 hasta el color de `gfx_pen_outline`, modo 1 la zona del mismo color que ese punto |

### Bitmaps fuera de pantalla

Hasta 32 bitmaps (numeros 0..31) en memoria chip, para preparar imagenes y copiarlas:

```
bitmap_create(0, 64, 32, 4)          # id, ancho, alto, planos (colores = 2^planos)
bitmap_draw_to(0)                    # gfx_* dibuja en el bitmap...
gfx_pen(3)
gfx_circle_fill(16, 16, 10)
bitmap_draw_screen()                 # ...y vuelve a la ventana
bitmap_blit(0, 0, 0, 64, 32, 10, 10) # id, origen x/y, ancho, alto, destino x/y

bitmap_create(1, 64, 32, 1)          # mascara: 1 plano, mismo ancho
bitmap_blit_mask(0, 1, 0, 0, 64, 32, 80, 10)   # solo donde la mascara tiene 1

if bitmap_load(2, "Work:fondo.iff")  # IFF ILBM (ByteRun1 o sin comprimir)
    bitmap_blit(2, 0, 0, 320, 200, 0, 0)
end
bitmap_save(0, "RAM:dibujo.iff")
bitmap_free(0)
```

`bitmap_load` en una pantalla propia (`screen_open`) pone tambien los colores de la imagen;
en el Workbench se dibuja con sus colores. Los bitmaps se liberan al salir.

### Bobs

Un bob es un bitmap que se mueve sobre la pantalla guardando lo que tapa. Usa como imagen
el bitmap con su mismo numero (0..31): se pinta con `bitmap_draw_to` o se carga de un IFF.
El color 0 es transparente.

```
bob_create(0, 16, 16, 4)            # o bob_load(0, "Work:nave.iff")
bitmap_draw_to(0)
gfx_pen(5)
gfx_circle_fill(8, 8, 6)
bitmap_draw_screen()

bob_pos(0, x, y)
bob_draw(0)                         # guarda el fondo y dibuja (si ya estaba, lo borra antes)
bob_erase(0)                        # devuelve el fondo
if bob_collision(0, 1)              # pixel a pixel
    Print "choque"
end
bob_frame(0, 2)                     # una tira de cuadrados (48x16 = 3 frames de 16x16)
bob_free(0)                         # lo quita de la pantalla y lo libera
```

Con varios bobs que se tapan: borrarlos en orden inverso al de dibujado. `bob_draw` y `bob_paste` recortan a los
bordes del bitmap (un bob puede entrar por un lado) y, en una pantalla sin ventana, Dash programa el blitter él
mismo: una pasada por plano con la máscara (0,34 ms un bob de 16 x 16 en un A1200, 0,9 en un A500). Con
`screen_double_buffer`, cada búfer guarda lo que tapa el bob: en cada imagen, `bob_erase` y `bob_draw` en el
escondido.

### Scroll de hardware

Una pantalla que enseña parte de un bitmap más ancho y lo mueve píxel a píxel sin copiar nada, como los juegos de
scroll lateral. Funciona en un A500 a 50 imágenes por segundo. El ejemplo entero: `examples/scroll_moto.dash`.

```
scroll_screen_open(320, 256, 672, 256, 4)   # se ven 320 x 256 de un bitmap de 672 x 256, 4 planos
screen_double_buffer()
scroll_set(100, 0)                          # la esquina de lo que se ve, dentro del bitmap
x = scroll_x()

# con un mapa de tiles: un nivel tan largo como se quiera
scroll_map(0, 0, 1)                         # mapa 0, capa 0, tiles en los fotogramas del bob 1
while camara < fin
    bob_erase(2)
    scroll_camera(camara, 0)                # pinta las columnas que entran y mueve la ventana
    bob_pos(2, scroll_x() + 80, y)          # un bob en la x 80 de lo que se ve
    bob_draw(2)
    screen_flip()                           # enseña el búfer dibujado con su ventana
    camara = camara + 2
end
```

El bitmap guarda una franja del nivel que da la vuelta: cada columna del mapa se pinta en su sitio y, si cabe, otra
vez una vuelta más allá, así que la ventana siempre ve el nivel entero. Por eso el ancho total tiene que ser al menos
el doble del visible más un tile. Moverse 2 píxeles por imagen pinta una columna cada 8 imágenes. Los sprites de
hardware no se mueven con el scroll (para un marcador o algo fijo). Lo que se ve se mueve escribiendo los punteros
de los planos y `BPLCON1` en la lista del copper durante el retrazado vertical; `ScrollVPort` tardaba 5 ms en un
A500 y llegaba tarde a la imagen.

Un marcador fijo abajo, como en los juegos de 8 y 16 bits: `scroll_bar(bitmap, lineas)` parte la pantalla con el
copper, y sus últimas líneas enseñan otro bitmap que no se mueve. Se dibuja en él solo cuando cambia; no se copia
nada en cada imagen. `scroll_touch(x, ancho)` hace que `scroll_camera` vuelva a pintar las columnas del mapa de esa
parte del nivel: para borrar lo pintado encima sin guardar el fondo.

```
bitmap_create(5, 320, 24, 4)                # el marcador: tan ancho como la pantalla y con sus planos
bitmap_draw_to(5)
gfx_text_at(8, 16, "PUNTOS 0")
bitmap_draw_screen()
scroll_bar(5, 24)                           # las 24 líneas de abajo lo enseñan
scroll_touch(camara + 100, 16)              # esas columnas se vuelven a pintar
```

#### Efectos de recreativa

Para un matamarcianos de scroll lateral (lo pidió el usuario, para Fragua). Todo lo hace una lista del copper de Dash
que se escribe en cada `screen_flip`: no se copia nada de los bitmaps.

- **Dos campos de juego**: `scroll_back(bitmap)` pone otro bitmap detrás (dual playfield), con su propia ventana
  (`scroll_back_set(x, y)`). La pantalla, de 3 planos como mucho (colores 0 a 7); el bitmap de detrás, de 3 o de 2
  (colores 8 a 15).
- **Parallax**: `scroll_strip(linea, x)` hace que desde esa línea el campo de detrás enseñe desde su columna `x`:
  una franja de estrellas despacio, otra de montañas más deprisa...
- **Colores por línea**: `scroll_raster(linea, color, 0xRRGGBB)` cambia un color desde una línea (un degradado
  de cielo); `scroll_raster_clear()` los quita.
- **Destello y temblor**: `scroll_flash(0xRRGGBB, nivel)` lleva todos los colores hacia uno (nivel de 0 a 255, más
  bajo en cada imagen para que se apague); `scroll_shake(dx, dy)` mueve lo que se ve sin volver a dibujarlo.
- **Sprites repartidos**: `sprite_mux(16)` toma los siete sprites libres (32 o 64 de ancho en AGA);
  `sprite_shape(n, bob, fotograma)` hace una imagen de un BOB (colores 1 a 3, que son el 17 a 19), y
  `sprite_put(n, x, y)` la enseña en esta imagen. Cada sprite sale muchas veces, uno debajo de otro con una línea
  de hueco; si no queda ninguno libre a esa altura devuelve `false` (se dibuja como un BOB).
- **Rayos con el blitter**: `blit_line`, `blit_rect` y `blit_beam(x1, y1, x2, y2, grueso, color)` (un láser:
  inclinado, lo rellena el blitter); con color 0 borran.
- **Sonido**: `sound_fx(sonido, prioridad)` lo toca en un canal libre o en el de menos prioridad (un disparo no corta
  una explosión), también sobre la música.

```
scroll_screen_open(320, 256, 672, 256, 3)
bitmap_create(1, 640, 256, 3)               # el cielo, dibujado dos veces seguidas para dar la vuelta
scroll_back(1)
scroll_strip(0, camara / 4 % 320)           # en cada imagen: las estrellas a 1/4 de la cámara
scroll_strip(80, camara / 2 % 320)          # las montañas a 1/2
scroll_raster(100, 0, 0x402060)             # el fondo, morado desde la línea 100
sprite_mux(16)
sprite_shape(0, 3, 0)                       # la bala: el fotograma 0 del BOB 3
sprite_put(0, x, y)                         # en cada imagen, cada bala
blit_beam(nx, ny, nx + 250, ny, 6, 5)       # un láser
scroll_flash(0xFFFFFF, 200)                 # y un destello que se apaga
sound_fx(1, 5)                              # una explosión, que no cortan los disparos (prioridad 1)
```

Ejemplo entero: `examples/recreativa.dash`. En un A1200 sin memoria Fast, la lista cuesta unos 1,4 ms por imagen,
más unos 0,07 ms por cada parte de sprite y por cada cambio de color.

### Copper

Una lista de copper de usuario (la forma que respeta el sistema): cambia registros del chip
grafico en una linea concreta de la pantalla, por ejemplo colores para un degradado.

```
copper_create(32)              # instrucciones como maximo
copper_wait(40, 0)             # esperar a la linea 40 (desde arriba de la pantalla)
copper_color(0, 0xF00)         # color 0 = rojo (formato 0xRGB de 12 bits)
copper_wait(80, 0)
copper_move(0x180, 0x0F0)      # cualquier registro: 0x180 es COLOR00
copper_end()
copper_install()               # en la pantalla actual (la propia o la del Workbench)
copper_free()                  # quitarla (al salir se quita sola)
```

La lista se puede cambiar ya instalada (para un editor que manda el copper a una demo en marcha; lo pidió Forja).
`copper_set(i, valor)` cambia la instrucción `i` (desde 0, en el orden en que se añadieron; `copper_count()` antes
de añadir una da su número): en un `copper_move` o un `copper_color`, el valor; en un `copper_wait`, la línea. Un
valor que está una sola vez en la lista del copper se cambia allí mismo (20 cambios, 10 ms en un A1200); si no, se
rehace la pantalla (unos 20 ms en un A1200, 60 en un A500). Un `copper_create` con una lista instalada la deja a la
vista hasta que `copper_install` pone la nueva, sin una imagen sin lista entre las dos.

```
copper_create(32)
copper_wait(40, 0)
rojo = copper_count()          # el número de la instrucción que viene
copper_color(0, 0xF00)
copper_end()
copper_install()
copper_set(rojo, 0x00F)        # ahora azul
```

### Sprites de hardware

Los sprites del chip grafico (hasta 8, numeros 0..7): 16 pixeles de ancho y 3 colores mas el
transparente. Necesitan una pantalla propia (`screen_open`) de chipset (no RTG: ahi avisa y no se ven).

| Funcion | Que hace |
|---|---|
| `sprite_create(id, ancho, alto)` | Reserva un sprite libre del sistema (`false` si no queda). El ancho siempre es 16 |
| `sprite_set_row(id, fila, plano0, plano1)` | Pone una fila: dos palabras de 16 bits; cada pixel toma el color `bit0 + 2*bit1` (0 = transparente) |
| `sprite_color(id, indice, r, g, b)` | Color 0..2 del sprite (los colores 1..3), con componentes de 0 a 15 |
| `sprite_pos(id, x, y)`, `sprite_show(id)`, `sprite_hide(id)` | Lo mueve, lo muestra o lo esconde |
| `sprite_collision(id1, id2)` | Si se tocan sus rectangulos |
| `sprite_free(id)` | Lo devuelve al sistema |
| `sprite_load(id, fichero)` | Sprite desde un dibujo (ILBM...): marcos de 16 pixeles de ancho uno al lado de otro, tan altos como el dibujo; los colores 0-3 del dibujo son los del sprite (0 transparente). Muestra el primer marco. `false` si no puede |
| `sprite_frame(id, marco)` | Muestra ese marco (0 el primero) de un sprite de `sprite_load` |

### Sprites por software

Hasta 16 (numeros 0..15). Se dibujan con el blitter en la ventana actual, guardando lo que tapan,
asi que valen tambien en RTG. El color 0 es transparente.

| Funcion | Que hace |
|---|---|
| `soft_sprite_create(id, ancho, alto, planos)` | Crea uno vacio (`false` si no se pudo); hace falta una ventana abierta |
| `soft_sprite_pixel(id, x, y, color)`, `soft_sprite_clear(id, color)` | Pinta un pixel o todo el sprite |
| `soft_sprite_row(id, fila, plano0, plano1)` | Una fila en el formato de los sprites de hardware (16 pixeles, 4 colores) |
| `soft_sprite_show(id)`, `soft_sprite_hide(id)` | Lo dibuja o lo quita (devuelve el fondo) |
| `soft_sprite_pos(id, x, y)`, `soft_sprite_x(id)`, `soft_sprite_y(id)` | Lo mueve (si se ve, se redibuja) y da su posicion |
| `soft_sprite_free(id)` | Lo libera |

### RTG (tarjetas graficas)

Funciones de `cybergraphics.library` (CyberGraphX, o Picasso96 con su capa de compatibilidad).
Dibujan en la ventana o pantalla actual con colores `0xRRGGBB`. En una pantalla de 8 bits o menos
`rtg_write_pixel` y `rtg_fill_rect` usan un lapiz aproximado, y las de arrays no hacen nada.

| Funcion | Que hace |
|---|---|
| `rtg_available()` | Si hay `cybergraphics.library` (V41 o mas) |
| `rtg_is_active()` | Si la pantalla actual es de color real (mas de 8 bits) |
| `rtg_get_depth()`, `rtg_get_width()`, `rtg_get_height()` | Bits por pixel y tamano de la pantalla actual |
| `rtg_best_mode(ancho, alto, bits)` | El mejor modo de pantalla RTG para ese tamano |
| `rtg_open_screen(ancho, alto, bits, titulo)` | Abre una pantalla RTG propia (con el mejor modo; `false` si no hay) |
| `rtg_write_pixel(x, y, rgb)`, `rtg_read_pixel(x, y)` | Escribe o lee un pixel |
| `rtg_fill_rect(x, y, ancho, alto, rgb)` | Rectangulo relleno |
| `rtg_write_array(buffer, bpr, x, y, ancho, alto)` | Copia pixeles ARGB (4 bytes) de un buffer; `bpr` = bytes por fila |
| `rtg_read_array(buffer, bpr, x, y, ancho, alto)` | Lo contrario: de la pantalla al buffer |
| `rtg_rgb(r, g, b)`, `rtg_argb(a, r, g, b)` | Junta componentes de 0 a 255 en un color |
| `rtg_rgb_r(c)`, `rtg_rgb_g(c)`, `rtg_rgb_b(c)` | Saca cada componente |
| `rtg_alloc_bitmap(ancho, alto, bits)`, `rtg_free_bitmap(bm)` | Bitmap fuera de pantalla, del formato de la ventana |
| `rtg_blit(bm, sx, sy, dx, dy, ancho, alto)` | Copia un trozo del bitmap a la ventana |
| `rtg_scale_blit(bm, sx, sy, sw, sh, dx, dy, dw, dh)` | Lo mismo escalado (toma el bitmap como de 8 bits por pixel; sin RTG, copia sin escalar) |

Para pintar una imagen RGB entera, `gfx_rgb_draw` (ver mas arriba) es mas sencillo y vale en cualquier pantalla.

### Ejemplo de Graficos

```
Window GfxDemo
    title "Demo Graficos"
    width 320
    height 200
end

Main
    GfxDemo.open

    # Definir paleta
    gfx_rgb(1, 15, 15, 15)      # Blanco
    gfx_rgb(2, 15, 0, 0)        # Rojo
    gfx_rgb(3, 0, 15, 0)        # Verde

    # Dibujar formas
    gfx_pen(1)
    gfx_box(10, 10, 310, 190)   # Marco

    gfx_pen(2)
    gfx_circle_fill(160, 100, 40)

    gfx_pen(3)
    gfx_line(0, 100, 320, 100)

    gfx_pen(1)
    gfx_text_at(120, 180, "Demo!")

    EventLoop
        On Close
            Stop
        end
    end
end
```

[Volver al índice](#tabla-de-contenidos)

---

<a id="14-entrada-teclado-raton-joystick"></a>

## 14. Entrada (Teclado, Raton, Joystick)

Cada función explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, Entrada y pantallas](BUILTINS.md#input_functions).

### Teclado

```
# Verificar si hay tecla disponible (key_pressed solo mira; key_get la saca)
while key_pressed()
    tecla = key_get()
    Print tecla
end

# Bucle de juego: cerrar y teclas a la vez (ninguna se come los mensajes de la otra)
while not window_check_close()
    if key_pressed()
        tecla = key_get()
    end
    wait_vblank()
end

# Esperar tecla (bloqueante)
tecla = key_wait()

# Codigo raw de la ultima tecla (EventLoop, key_get, key_wait...)
raw = key_raw()

# Texto que produce un codigo raw con el teclado activo ("a", "1"...)
texto = key_text(raw)
```

`key_get()` da el codigo raw de la tecla mas antigua que espera (0 si no hay ninguna), y tambien las
teclas al soltarse: el codigo mas 128 (soltar Esc, 69, da 197). Para quedarse solo con las pulsaciones,
`if tecla < 128`. `key_wait()` ya se salta las de soltar.

Otras funciones de entrada y de pantalla:

| Funcion | Que hace |
|---|---|
| `wait_key()` | Espera una tecla en la ventana y da su codigo raw (sin ventana, espera un segundo y da 0) |
| `wait_click()` | Espera a que se pulse y se suelte un boton del raton (mira el hardware 50 veces por segundo) |
| `check_lmb()`, `check_rmb()`, `check_mouse()` | Si esta pulsado el boton izquierdo, el derecho o cualquiera (lee el hardware) |
| `check_esc()` | Si Esc esta pulsada (lee el teclado en el hardware) |
| `screen_width()`, `screen_height()` | Tamano de la pantalla propia o de la de la ventana |
| `screen_to_front()`, `screen_to_back()` | Pone la pantalla propia (`screen_open`) delante o detras de las demas |

### Teclas en el EventLoop

```
EventLoop
    On Key "a"          # un caracter (segun el keymap: "a" no es "A")
        Print "a"
    end
    On Key "ESC"        # un nombre: SPACE BACKSPACE TAB ENTER RETURN ESC DEL HELP
        Stop            #            UP DOWN LEFT RIGHT F1..F10
    end
    On Key 0x4C         # un codigo raw
        Print "arriba"
    end
    On Key              # cualquier tecla
        Print key_raw()
    end
    On Close
        Stop
    end
end
```

Si varios `On Key` encajan con la tecla, se ejecutan todos, en orden. Las teclas al
soltarse no cuentan. Si el programa usa teclas, la ventana las pide a Intuition al abrirse.

### Clics y temporizador en el EventLoop

```
paso = 100
EventLoop
    On Click            # boton izquierdo pulsado en la ventana
        Print "" + click_x() + "," + click_y()   # dentro de los bordes (donde se dibuja)
    end
    On RightClick       # boton derecho, en una ventana con rmbtrap (si no, abre los menus)
        Print "derecho en " + click_x() + "," + click_y()
    end
    On Inactive         # la ventana dejo de ser la activa (se pulso fuera): event_window() dice cual
        Print "fuera"
    end
    On Timer paso       # cada 100 ms (un numero o una variable, que se lee cada vez)
        Print "tic"
    end
    On Close
        Stop
    end
end
```

`On Timer` usa `timer.device` mientras el bucle espera: no gasta CPU entre tics. Un solo `On Timer`
por bucle. Tambien funciona si el programa abre ventanas con `window_create`.

### Raton

```
x = mouse_x()
y = mouse_y()

# Botones: 0 = izquierdo, 1 = derecho
if mouse_button(0)
    Print "Click izquierdo"
end
```

### Joystick

```
# Puerto 1: el del joystick (el 0 es el del raton, solo con un segundo joystick)
dx = joy_x(1)       # -1, 0, o 1
dy = joy_y(1)       # -1, 0, o 1

if joy_button(1)
    Print "Disparo!"
end

# Funciones de direccion (devuelven Bool)
if joy_up(1)
    y = y - 1
end
if joy_down(1)
    y = y + 1
end
if joy_left(1)
    x = x - 1
end
if joy_right(1)
    x = x + 1
end
if joy_fire(1)
    disparar()
end
```

[Volver al índice](#tabla-de-contenidos)

---

<a id="15-audio-y-musica"></a>

## 15. Audio y Musica

Cada función explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, Audio](BUILTINS.md#audio_functions).

### Cargar y Reproducir Sonidos

```
# Cargar sonido IFF 8SVX
sound_load(0, "disparo.8svx")
sound_load(1, "explosion.8svx")

# Reproducir en canal (0-3)
sound_play(0, 0)        # Sonido 0 en canal 0

# Reproducir en loop
sound_loop(1, 1)        # Sonido 1 en canal 1, loop

# Detener canal
sound_stop(0)

# Volumen (0-64) y periodo (tono: menor = mas agudo) de un canal
sound_volume(0, 48)
sound_period(0, 300)

if sound_playing(0)          # sigue sonando?
    Print "sonando"
end

# Sonido sintetizado: muestras de -128 a 127
sound_create(2, 2000, 8000)  # id, muestras, muestras por segundo
for i in (0..1999)
    sound_sample(2, i, (i % 20) * 12 - 120)
end
sound_play(2, 0)
sound_free(2)
```

Usa `audio.device`: los cuatro canales se reservan al primer sonido y se devuelven al
salir. Todo es asincrono: `sound_play` y `tone_play` vuelven enseguida. 8SVX sin comprimir.

### Musica MOD

```
# Cargar modulo
music_load("intro.mod")

# Control de reproduccion
music_play()
music_pause()
music_resume()
music_stop()

# Volumen (0-64)
music_volume(64)

# Posicion
music_position(0)       # Ir al inicio
music_seek(2, 16)       # a la fila 16 de la posicion 2 (con la velocidad que tiene ahi la cancion)
Print music_pos()       # posicion en la lista de patrones
Print music_row()       # fila del patron (0-63)
Print music_tick()      # tics de la fila que ya sonaron (0 a music_speed() - 1)
Print music_speed()     # tics por fila; music_bpm(), el tempo
Print music_playing()   # true mientras suena

# Liberar
music_free()
```

Modulos ProTracker de 4 canales y 31 instrumentos (M.K., M!K!, FLT4, 4CHN). Suena con
una interrupcion de VBlank (los BPM de `Fxx` se aproximan con un acumulador); efectos 0, 1,
2, 3, 4, 5, 6, 9, A, B, C, D, F y E1, E2, EA, EB, EC. Mientras suena la musica, los canales
son suyos: `music_play` para los `sound_*`.

### Tonos Sintetizados

```
# tone_play(canal, frecuencia_hz, volumen, duracion_ms)
tone_play(0, 440, 64, 500)  # La 440 Hz, medio segundo (onda senoidal)
tone_play(1, 523, 48, 250)  # Do
```

[Volver al índice](#tabla-de-contenidos)

---

<a id="16-sistema-de-archivos"></a>

## 16. Sistema de Archivos

Cada función explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, Ficheros](BUILTINS.md#dos_functions).

### Abrir y Cerrar Archivos

```
# Modos: 1005 = leer (el fichero tiene que existir), 1006 = fichero nuevo (borra el que hubiera),
#        1004 = leer y escribir (lo crea si no existe)
handle = file_open("datos.txt", 1005)

if handle != 0              # 0 si no se pudo abrir
    # Usar archivo...
    file_close(handle)
end
```

Los modos son los de `Open` de dos.library. `import "lib/amiga/dos.dash"` les da nombre:
`MODE_READ` (1005), `MODE_WRITE` (1006) y `MODE_READWRITE` (1004). Los nombres del C
(`MODE_OLDFILE`, `MODE_NEWFILE`...) no existen en Dash.

### Lectura

```
handle = file_open("config.txt", 1005)

while not file_eof(handle)
    byte = file_read_byte(handle)    # 0-255; -1 al final
end

file_close(handle)
```

`file_eof` mira el siguiente byte sin gastarlo, asi que el bucle lee todos los bytes. Para leer un
fichero de texto entero es mas sencillo `file_read_text(nombre)` (ver [Funciones de texto](#funciones-de-texto)).

### Escritura

```
handle = file_open("salida.txt", 1006)

file_write_line(handle, "Primera linea")
file_print(handle, "Texto sin salto")
file_write_byte(handle, 65)     # 'A'

file_close(handle)
```

### Posicion en Archivo

```
file_seek(handle, 0, -1)        # al principio
file_seek(handle, -10, 1)       # 10 bytes antes del final
file_seek(handle, 5, 0)         # 5 bytes despues de la posicion actual
pos = file_pos(handle)          # posicion actual
```

El tercer parametro dice desde donde se cuenta, como en `Seek` de dos.library: -1 desde el
principio, 0 desde la posicion actual y 1 desde el final. Devuelve la posicion de antes (-1 si falla).
`lib/amiga/dos.dash` trae las constantes `SEEK_START`, `SEEK_CURRENT` y `SEEK_END` (-1, 0 y 1) y las funciones
`seek_start(h, pos)`, `seek_forward(h, n)`, `seek_end(h, n)` y `seek_rewind(h)`.

### Datos binarios y buffers

Un buffer es un bloque de memoria (un numero, como un fichero), para datos binarios:

```
buf = buffer_alloc(1024)                    # a ceros; 0 si no hay memoria
n = file_load("datos.bin", buf, 1024)      # bytes leidos; -1 si no existe o no cabe
if n > 0
    Print buffer_get_byte(buf, 0)
    buffer_set_word(buf, 2, 0x1234)        # 16 bits, big-endian (como el 68000)
    file_save("RAM:copia.bin", buf, n)
end
buffer_free(buf)
```

| Funcion | Que hace |
|---|---|
| `buffer_alloc(n)`, `buffer_free(b)` | Pide `n` bytes a cero y los devuelve. No se liberan solos al salir: `buffer_free` |
| `buffer_get_byte(b, i)`, `buffer_set_byte(b, i, v)` | Un byte (0-255) en la posicion `i` |
| `buffer_get_word(b, i)`, `buffer_set_word(b, i, v)` | 16 bits en `i` (big-endian) |
| `buffer_get_long(b, i)`, `buffer_set_long(b, i, v)` | 32 bits en `i` (big-endian) |
| `buffer_copy(dest, i_dest, origen, i_origen, n)` | Copia `n` bytes (destino primero) |
| `buffer_fill(b, i, n, v)` | Pone `n` bytes a `v` desde `i` |
| `file_read_line(h, b, max)` | Lee una linea (con su salto) en el buffer, hasta `max - 1` bytes; da el texto, o `nil` al final |
| `file_read(h, b, n)`, `file_write(h, b, n)` | Lee o escribe hasta `n` bytes entre un fichero abierto y el buffer; da cuantos (-1 si falla) |
| `file_load(nombre, b, max)` | Lee el fichero entero en el buffer; da los bytes, o -1 si no existe o es mayor que `max` |
| `file_save(nombre, b, n)` | Escribe `n` bytes del buffer como fichero nuevo; da cuantos |
| `console_read(b, max)` | Lee de la entrada del programa (la consola) hasta `max` bytes; da cuantos |
| `console_write(texto)` | Escribe el texto en la salida, sin salto de linea |
| `str_from_buffer(b, i, n)`, `str_to_buffer(s, b, i)` | Texto desde o hacia un buffer (ver [Funciones de texto](#funciones-de-texto)) |

Ningun acceso comprueba los limites del buffer: una posicion fuera de el escribe en otra memoria.

### Sistema de Archivos

```
if file_exists("config.dat")
    Print "Archivo encontrado"
end

tamano = file_size("datos.bin")

file_delete("temp.tmp")
file_rename("viejo.txt", "nuevo.txt")
file_copy("original.dat", "backup.dat")
```

### Directorios

```
dir_create("saves")
dir_change("work:")         # true si existe; al salir se vuelve al directorio inicial
Print dir_current()         # nombre completo: "Work:", "Ram Disk:"...
```

---

### Red (TCP y UDP)

Conexiones TCP y UDP con `bsdsocket.library` (necesita una pila TCP/IP: Roadshow, AmiTCP, Miami...).
Un socket es un numero (-1 = ninguno). La libreria se abre al usarla y se cierra al salir,
con los sockets que queden abiertos.

| Funcion | Que hace |
|---|---|
| `net_connect(host, puerto, ms)` | Conecta (nombre o direccion); el socket o -1 si falla o pasan `ms` |
| `net_send(s, texto)`, `net_send_buffer(s, buf, n)` | Envia todo; los bytes o -1 |
| `net_recv(s, max, ms)` | Hasta `max` bytes como texto: `""` si no llego nada en `ms` (-1: esperar), `nil` al cerrarse |
| `net_recv_buffer(s, buf, max, ms)` | Lo mismo en un buffer: los bytes, 0 si no llego nada, -1 al cerrarse |
| `net_wait(s, ms)` | Espera a que haya algo que leer: 1 si, 0 tiempo agotado, -1 error |
| `net_close(s)` | Cierra |
| `net_resolve(host)` | Direccion IPv4 (`"a.b.c.d"`), `nil` si no se encuentra |
| `net_error()` | Que fallo en la ultima llamada |
| `net_stack_running()` | `true` si hay una pila TCP/IP en marcha (su `bsdsocket.library` en memoria); no carga nada. La de Roadshow sigue en memoria tras `NetShutdown`: esa se abre y se cierra para saberlo |
| `net_release()` | Suelta la red ya: cierra la libreria y con ella los sockets, TLS y busquedas que queden; el siguiente `net_` la abre otra vez |

```
s = net_connect("ejemplo.org", 80, 10000)
if s < 0
    Print "Error: " + net_error()
else
    net_send(s, "GET / HTTP/1.0\r\nHost: ejemplo.org\r\n\r\n")
    trozo = net_recv(s, 4096, 10000)
    while trozo != nil
        Print trozo
        trozo = net_recv(s, 4096, 10000)
    end
    net_close(s)
end
```

**Si la red se apaga.** El `NetShutdown` de Roadshow (tambien el de WHDLoad al lanzar un juego) avisa a cada
programa con la libreria abierta y espera a que la cierre. Por defecto el aviso es Ctrl-C, que acabaria el
programa; Dash pone un aviso propio. Al llegar, el programa suelta la red como con `net_release` y sigue: en
`cx_wait` y `mui_wait_event` en seguida, y si no, en la siguiente llamada `net_` que abra algo, que falla. Una
espera de la red (`net_recv`, `net_wait`) acaba en seguida. Despues, las llamadas `net_` fallan (`net_error()`
dice por que) hasta que la red vuelve. Ctrl-C sigue parando el programa como siempre.

**Sin esperar.** `net_connect` espera a que el nombre se encuentre y a que la conexion se haga.
Un programa con ventanas puede no esperar: `net_connect_start` busca el nombre en otro proceso
(la pila TCP/IP no tiene una consulta DNS que no espere) y conecta sin bloquear;
`net_connect_poll` sigue cada vez que se le llama (en cada tic de un temporizador). Los nombres
encontrados se recuerdan (los ocho ultimos). Al salir, el programa espera a las consultas que
sigan en marcha.

| Funcion | Que hace |
|---|---|
| `net_connect_start(host, puerto, ms)` | Empieza y vuelve en seguida: el socket, o -1. `ms` para buscar el nombre y otra vez para conectar |
| `net_connect_poll(s)` | 1 conectado, 0 todavia no, -1 fallo (el socket queda cerrado; `net_error()`) |
| `net_connect_stage(s)` | 0 buscando el nombre, 1 conectando, 2 hecho |

```
s = net_connect_start("ejemplo.org", 80, 10000)
r = net_connect_poll(s)
while r == 0
    ... la interfaz sigue; r = net_connect_poll(s) en el siguiente tic
end
```

`net_close` sobre un socket que aun se esta abriendo lo deja sin terminar. El tiempo en que el
programa no llama a `net_connect_poll` ni a `tls_connect_poll` (ocupado en otra cosa) no cuenta
para el limite, y el de la negociacion TLS empieza de nuevo cada vez que esta da un paso.

**Despertar con la red.** En vez de mirar cada poco, el programa puede dormir hasta que pase algo:
`net_signal()` da una señal que los sockets envian en cada suceso (conectado, llegan datos, se cierra,
error) y la busqueda del nombre al acabar. Se llama antes de cada espera, porque cada llamada vacia la
cola de sucesos de la pila TCP/IP:

```
ev = mui_wait_event_signals(net_signal())
if ev == 0
    ... mirar las conexiones: net_connect_poll, net_recv_buffer(s, buf, max, 0), tls_...
end
```

**Servidor TCP.** `net_listen` abre un puerto y `net_accept` da cada conexión que llega, como un socket
más (`net_send`, `net_recv`, `net_close`).

| Funcion | Que hace |
|---|---|
| `net_listen(puerto)` | Escucha en ese puerto (0: uno libre): el socket del servidor, o -1 (`net_error()`: "ese puerto está ocupado"...) |
| `net_accept(s, ms)` | La siguiente conexión, esperando `ms` como mucho (-1: esperar, 0: solo mirar): su socket, o -1 si no llegó ninguna |
| `net_peer(s)` | La dirección del otro extremo (`"a.b.c.d"`), `nil` si no está conectado |
| `net_port(s)` | El puerto propio de un socket (el que tocó con `net_listen(0)` o `net_udp_open(0)`) |

```
srv = net_listen(8080)
while not break_check()
    c = net_accept(srv, 1000)
    if c >= 0
        Print "conexión de " + net_peer(c)
        peticion = net_recv(c, 4096, 5000)
        net_send(c, "HTTP/1.0 200 OK\r\n\r\nHola desde el Amiga\n")
        net_close(c)
    end
end
net_close(srv)
```

**UDP.** Mensajes sueltos (datagramas), sin conexión: cada uno lleva su destino y llega entero o no llega.

| Funcion | Que hace |
|---|---|
| `net_udp_open(puerto)` | Un socket UDP en ese puerto (0: uno libre); -1 si falla. Se cierra con `net_close` |
| `net_udp_send(s, host, puerto, texto)`, `net_udp_send_buffer(s, host, puerto, buf, n)` | Envía un datagrama; los bytes o -1. `"255.255.255.255"`: a toda la red local |
| `net_udp_recv(s, max, ms)` | El siguiente datagrama como texto (hasta `max` bytes; lo demás se pierde): `""` si no llegó ninguno en `ms`, `nil` si hubo error |
| `net_udp_recv_buffer(s, buf, max, ms)` | Lo mismo en un buffer: los bytes, 0 si no llegó ninguno, -1 si hubo error |
| `net_udp_from()`, `net_udp_from_port()` | Quién envió el último datagrama recibido: para contestarle |

```
u = net_udp_open(5000)
m = net_udp_recv(u, 1500, 10000)
if m != nil and m != ""
    net_udp_send(u, net_udp_from(), net_udp_from_port(), "recibido: " + m)
end
net_close(u)
```

No hay sockets raw (`SOCK_RAW`): para eso, `@native` con `bsdsocket.library`. Tampoco hay HTTP como builtin
(ni `Http.get`): la peticion se escribe a mano sobre TCP o TLS, como en los ejemplos. La red tambien se puede usar
desde otro proceso: ver [La red desde una tarea](#c-en-otro-proceso-task_start).

Si la pila no sabe (la `bsdsocket.library` de FS-UAE no tiene `SO_EVENTMASK`), `net_signal()` da 0 y
hay que seguir mirando con un temporizador. Los limites de tiempo de `net_connect_start` solo se
comprueban al llamar a `net_connect_poll`: conviene un temporizador lento (un segundo) aunque haya señal.
Probado con la `bsdsocket` de Amiberry 8.2; Roadshow y AmiTCP 4 tienen lo mismo (`SBTC_SIGEVENTMASK`).

### TLS (HTTPS) con AmiSSL

Sobre un socket de `net_connect`, `tls_connect` negocia TLS con AmiSSL 5 y comprueba que el
certificado del servidor es valido y es para ese nombre (contra `AmiSSL:Certs`; una direccion IPv4
como `127.0.0.1` se comprueba como direccion). Necesita AmiSSL 5.1 o posterior instalado (vale cualquier
AmiSSL 5, aunque Dash se compile con el SDK de la 5.27) y un 68020 o mejor; el programa pide 64 KB de
pila (OpenSSL la necesita).
Para compilar hacen falta las cabeceras del SDK: `tools/get_amissl.sh` las descarga.

| Funcion | Que hace |
|---|---|
| `tls_connect(socket, host)` | La conexion TLS, o -1 (`net_error()` dice por que: certificado, nombre...) |
| `tls_send(t, texto)`, `tls_send_buffer(t, buf, n)` | Como `net_send` |
| `tls_recv(t, max, ms)`, `tls_recv_buffer(t, buf, max, ms)` | Como `net_recv` |
| `tls_close(t)` | Termina TLS (el socket se cierra despues con `net_close`) |
| `tls_connect_start(socket, host, ms)` | Como `tls_connect` sin esperar a la negociacion: la conexion o -1 |
| `tls_connect_poll(t)` | 1 negociada (certificado comprobado), 0 todavia no, -1 fallo (`t` se libera; el socket sigue abierto) |
| `tls_resumed(t)` | `true` si la conexion reanudo una sesion anterior con el mismo servidor |
| `tls_last_cert(host)` | El ultimo certificado de `host` que no se pudo comprobar, en lineas para el usuario (`""`: de cualquiera) |
| `tls_last_fingerprint(host)` | Su huella SHA-256, `"AB:CD:..."` |
| `tls_trust(huella)` | Acepta ese certificado aunque no se pueda comprobar, mientras dure el programa |
| `tls_untrust(huella)`, `tls_trust_clear()` | Deja de aceptarlo / de aceptar todos |

Dash guarda la sesion de cada servidor (nombre y puerto; hasta 8) cuando una conexion ha leido algo
o se cierra (TLS 1.3 la manda despues de negociar), y la siguiente conexion a ese servidor la
reanuda: no se comprueba otra vez el certificado. Con TLS 1.3 el intercambio de claves se repite
igualmente (en un A1200 emulado, 9 s nueva y 7,9 s reanudada); con TLS 1.2 tambien se lo salta.
Las conexiones abiertas a la vez antes de que la primera lea algo no tienen sesion que reanudar.

Un certificado que no se puede comprobar (autofirmado, de un emisor desconocido, caducado, de otro
nombre) hace fallar la conexion. Para aceptarlo despues de avisar al usuario, como un navegador (lo
pidio el usuario): `tls_last_cert(host)` da el servidor, para quien es, quien lo emite, sus fechas, su
huella SHA-256 y el motivo; si el usuario lo acepta, `tls_trust(tls_last_fingerprint(host))`. Desde
ahi se acepta ese certificado, y solo ese, en todas las conexiones, tambien las de `net_bg_open_tls`;
los demas se comprueban como siempre. Una sesion reanudada de un certificado aceptado asi se mira
otra vez contra la lista: tras `tls_untrust` ya no vale. La lista dura lo que el programa: para
recordarla, el programa guarda las huellas en sus ajustes y llama a `tls_trust` al arrancar.

```
s = net_connect("ejemplo.org", 443, 10000)
t = tls_connect(s, "ejemplo.org")
if t >= 0
    tls_send(t, "GET / HTTP/1.0\r\nHost: ejemplo.org\r\n\r\n")
    Print tls_recv(t, 4096, 10000)
    tls_close(t)
end
net_close(s)
```

[Volver al índice](#tabla-de-contenidos)

<a id="17-gestion-de-memoria"></a>

## 17. Gestion de Memoria

### Strings (automatico)

Los textos se liberan solos mientras el programa corre, sin recolector de basura
ni pausas:

- Cada variable String (local, global o campo de un struct) es duena de su texto.
  Al reasignarla se libera el texto anterior; al salir de su bloque o funcion, tambien.
- Los textos intermedios (`a + b`, `"#{x}"`, lo que devuelve una funcion) se liberan
  al final de cada vuelta de un bucle o del `EventLoop`, y al salir de una funcion.
- Una lista de textos (`nombres = ["a", "b"]`) es duena de sus textos: al reemplazar uno se
  libera el anterior. Un texto entregado a una funcion del sistema que se queda con el
  (etiqueta de un gadget, titulo de una pantalla, `@native`) se copia y queda fijo hasta
  que el programa termina.
- Coste: 12 bytes por texto y una copia corta al asignar un texto que no es temporal.

Un bucle que concatena 100.000 veces ocupa lo mismo al final que al principio.

Para ir construyendo un texto, `s = s + algo` (o `s = s + a + b`) sobre una variable anade al
final del texto que ya tiene, sin copiarlo entero: deja hueco de sobra y, cuando no cabe, lo
pasa a un bloque del doble de tamano. Construir un texto de 20.000 caracteres de uno en uno
tarda menos de un segundo en un A1200 (antes, minutos). No pasa si otra parte de la suma lee
la misma variable (`s = s + s` hace una copia nueva) ni con campos de structs.

Copias de textos largos. Asignar un texto a una variable lo copia (`s = t.texto` duplica el
texto entero). Pasar un campo String a una funcion (`f(t.texto)`) tambien lo copia, porque la
funcion podria cambiar ese campo y liberar el texto, salvo si ningun codigo del programa asigna
ese campo de ese struct (solo lo pone el constructor) y `t` es una variable local o un
parametro: entonces va tal cual. Para recorrer un texto largo guardado en un struct, pasarlo
como parametro (`func trocear(t: Lector, s: String)` llamada con `trocear(t, t.texto)`) en vez
de copiarlo a una variable en cada llamada. La longitud de los textos de 64 caracteres o mas se
recuerda (una cache de 8), asi que `s.length`, `s[i]` y `s[a:b]` no recorren el texto entero.

### Arrays y structs (automatico, conteo de referencias)

Varias variables pueden compartir el mismo array o struct, asi que cada uno lleva un
contador de quien lo usa (16 bytes de cabecera). Se suma al asignarlo a una variable,
a un campo o al devolverlo, y se resta cuando esa variable se reasigna o su bloque
termina. Al llegar a 0 se libera, con sus Strings y sus structs.

```
struct Objeto
    valor: Int
end

Main
    obj = Objeto(42)        # refcount(obj) = 1
    otro = obj              # 2: comparten el mismo struct
    otro.valor = 7          # obj.valor tambien vale 7
    otro = Objeto(1)        # obj vuelve a 1
end
```

- Un array o struct nuevo que nadie guarda (`suma([1, 2])`) se libera al final de la
  vuelta del bucle, como los textos temporales.
- Una lista de structs o de listas (ver "Listas de structs y de listas") cuenta como una
  referencia de cada elemento: al reemplazar uno o al liberarse la lista se sueltan.
  Un struct guardado en una lista de enteros o mezclada, o entregado a codigo C
  (`@native`, `@extern`), queda fijo hasta que el programa termina.
- Un struct que llega a una funcion desde un campo, una global o un elemento de una lista
  queda retenido hasta el final de la vuelta: la funcion puede reemplazar ese campo sin
  que el struct que esta usando se libere.
- Una variable local que solo toma un elemento o un campo (`ce = h.celdas[j]`, `fi = filas[i]`) no suma ni
  resta, como la de un `for`, si la funcion no libera ningun objeto (no quita elementos, no reemplaza campos ni
  globales de structs o listas, y solo llama a funciones como ella), la lista cuelga de un parametro, una global
  u otra variable asi, y la variable solo se lee (no se devuelve ni se guarda en otro sitio). Un `while` con
  indices va entonces igual de rapido que un `for`.
- Liberar una lista enlazada larga (miles de structs que apuntan al siguiente) no gasta pila.
- Ciclos: si un struct apunta a otro que apunta al primero, no se liberan hasta salir.
  `--memcheck` los muestra como vivos al salir.
- `refcount(x)`, `retain(x)` y `release(x)` siguen existiendo para casos avanzados; un
  `release` de mas libera algo que una variable aun usa.

### Campos `weak` (sin ciclos)

El conteo de referencias no libera los ciclos: un nodo que apunta a su padre, y el padre a sus
hijos, se quedarian vivos hasta salir. Un campo marcado `weak` apunta sin retener:

```
struct Nodo
    nombre: String
    hijos: [Nodo]          # el padre retiene a sus hijos
    weak padre: Nodo       # el hijo solo apunta a su padre
end
```

Cuando nadie retiene la raiz, se libera el arbol entero. El objeto de un campo `weak` tiene que
vivir mas que quien lo apunta (un padre vive mas que sus hijos). Si no, el campo apunta a algo
liberado: con `--memcheck`, leerlo da el error `campo weak de un objeto ya liberado` (y `nil`).
Solo vale para campos de structs, listas o diccionarios.

### Cuando se libera cada cosa

| Que | Se libera |
|-----|-----------|
| Variable String, array o struct de un bloque o funcion | Al reasignarla o al salir del bloque (tambien con `break`, `continue`, `return`) |
| Campo String, struct o `Array` de un struct | Al reasignar el campo o al liberarse el struct |
| Elemento de una lista de textos, structs o listas | Al reemplazarlo o al liberarse la lista |
| Valor intermedio (`a + b`, `Punto(1, 2)` pasado a una funcion, `[1, 2]` sin variable) | Al final de la vuelta del bucle o del `EventLoop`, o al salir de la funcion |
| Lo que devuelve una funcion | Pasa a ser intermedio de quien la llamo (o de la variable que lo recibe) |
| Variable global | Al reasignarla; si no, al terminar el programa |
| Struct en una lista de enteros o mezclada, o entregado a `@native`/`@extern`; texto entregado al sistema | Al terminar el programa |
| Ciclos de structs | Al terminar el programa |

Lo mas barato es asignar el valor nuevo directamente a una variable o campo
(`p = Punto(x, y)`, `b = [1, 2, 3]`): se crea ya con su referencia. Un valor intermedio
pasa por la lista de temporales.

### Buscar fallos de memoria (`--memcheck`)

Con `./dash --memcheck` el programa avisa en cuanto algo se libera dos veces, se usa
liberado o se suelta sin que nadie lo tenga (`memcheck: ERROR ...`), y al salir imprime:

```
memcheck: vivos 0 objetos y 0 strings (escapados 0 y 0), errores 0
```

- "Vivos" que no son "escapados" al salir son fugas o ciclos: algo que nada liberara.
- "Escapados" son los que se quedan hasta el final a proposito (ver la tabla).
- En esta version los bloques liberados se rellenan con `0xDB`: un numero como
  `-606348325` en la salida es un valor leido de memoria ya liberada.

Para el compilador: `python3 tests/run_tests.py --emu --memcheck` pasa todos los tests asi, y
`tools/fuzz_refcount.py` genera programas al azar con structs, listas y textos, los compara
con un modelo y comprueba la memoria.

### Arena Allocator (Manual)

Para asignaciones temporales de alto rendimiento:

```
# Crear arena de 64KB
arena = arena_new(65536)

# Asignar rapidamente (sin overhead)
ptr1 = arena_alloc(arena, 100)
ptr2 = arena_alloc(arena, 200)
ptr3 = arena_alloc(arena, 50)

# Ver uso
Print arena_used(arena)         # Bytes usados
Print arena_available(arena)    # Bytes disponibles

# Resetear todo de una vez (instantaneo)
arena_reset(arena)

# Liberar arena completa
arena_free(arena)
```

### Cuando Usar Cada Uno

| Escenario | Metodo |
|-----------|--------|
| Objetos de larga vida | Reference Counting (automatico) |
| Objetos temporales por frame | Arena Allocator |
| Pools de enemigos/balas | Arena Allocator |
| Datos de juego persistentes | Reference Counting |

[Volver al índice](#tabla-de-contenidos)

---

<a id="18-funciones-del-sistema"></a>

## 18. Funciones del Sistema

### Reloj

`time_ms()` da los milisegundos desde que empezo el programa (el EClock de `timer.device`). La fecha y la
hora del reloj del sistema: `clock_read` y `date_text` (ver [La fecha y la hora](#la-fecha-y-la-hora-clock_-y-date_text)).

```
t = time_ms()
procesa()
Print "tardo " + (time_ms() - t) + " ms"
```

### Depurar en el emulador

`debug_break()` para la máquina emulada en el depurador de UAE (FS-UAE, WinUAE). En un Amiga real
no hace nada. Con `tools/emu_run.py --debug ORDEN` (se repite) cada orden va al depurador mientras
espera, y después `g` para que el programa siga. Al final sale lo que contestó:

```
x = 41
debug_break()
x = x + 1
```

```bash
tools/emu_run.py --debug r --debug t --debug "d" prog.dash
```

Órdenes útiles: `r` registros, `t` una instrucción, `d dir n` desensamblar, `m dir n` memoria,
`H n` las últimas instrucciones, `f dir` punto de parada, `g` seguir. `h` da la lista entera.
Sin `--debug` (los tests) el programa sigue solo.

### Errores en tiempo de ejecucion

Un fallo del programa no cuelga el Amiga: el programa dice que paso y donde, hace la misma limpieza que al
acabar bien (cierra sus ventanas, pantallas y librerias y libera su memoria) y termina con el codigo de
retorno 20. El sistema sigue funcionando.

| Fallo | Mensaje |
|---|---|
| Un campo o un metodo de `nil` | `Error: campo de nil (en prog.dash:12)` |
| Una excepcion del procesador | `Error: division por cero (excepcion 5)` y, debajo, `en el programa: hunk 0 + $4AC` |
| No queda memoria para un struct, un texto, una lista o un diccionario | `Error: no hay memoria` y, debajo, `pedidos 65 KB, libres 94 KB (el trozo mayor, 62 KB)` |
| Un texto de más de 16 MB, o una lista de más de 16 millones de elementos | `Error: un texto de más de 16 MB` |

**Quedarse sin memoria.** La memoria libre suele estar en trozos, y lo que se pide tiene que caber en uno: por eso el
mensaje dice también el mayor. Con `--memcheck` sale además la línea de Dash. Un programa que puede necesitar mucha
memoria debería mirar antes lo que queda, con `mem_fast_largest()` o `mem_largest()`. Las funciones que avisan ellas
mismas siguen igual: `buffer_alloc` da 0, `file_read_text` da `nil` si el fichero no cabe, `c.send(v)` da `false`.

**En una tarea.** Un error (también los del procesador), o `program_exit`, dentro de una tarea de `task_start` acaba solo esa tarea: `task_result` da 0
(o `nil`), su memoria se devuelve y el programa sigue. Al acabar, el programa da el código de la tarea si es mayor que el
suyo: 20 tras un error.

Las excepciones del procesador son las que en C dan el Guru: error de bus (2), direccion impar (3, un salto o
una palabra en direccion impar en un 68000), instruccion ilegal (4), division por cero (5), CHK (6), TRAPV (7),
instruccion privilegiada (8) y lineas A y F (10 y 11). Salen sobre todo de codigo `@native` o de una
libreria a la que se le pasa un puntero malo; si el fallo esta dentro de una libreria, la segunda linea
dice `fuera del programa (una libreria)`. El hunk y la distancia sirven para buscar la instruccion en el
ejecutable (`m68k-amigaos-objdump -d`); con `--memcheck` sale ademas la linea de Dash.

Como funciona: el programa pone su propio manejador en `tc_TrapCode` de su tarea al empezar (y deja el que
habia al salir: desde el Shell, el programa corre en el proceso del Shell). Exec salta ahi con la excepcion;
el manejador descarta el marco de la excepcion y sigue en modo usuario, con una pila propia, en una funcion
que escribe el mensaje y llama a la limpieza. Con `./dash --debug`, el depurador para antes.

Lo que no se puede evitar: AmigaOS 3 no protege la memoria. Una escritura por un puntero salvaje (en
`@native`) puede romper otra parte del sistema sin que nadie se entere, y un fallo dentro de otra tarea
(un manejador de entrada) o con el sistema en `Forbid()`/`Disable()` puede
dejarlo tocado. Sin consola (un programa arrancado desde el Workbench), el mensaje sale en un requester.

### Argumentos del programa

Desde el Shell, lo que va detras del nombre del programa (`visor pagina.html "otra cosa"`):

```
for i in (0..arg_count() - 1)
    Print arg(i)
end
```

`arg(i)` da `""` si no hay ese argumento. Desde el Workbench son los iconos de proyecto con los que se
arranco: doble clic en un documento cuya herramienta por defecto es el programa, o Mayusculas + clic en
varios y doble clic en el ultimo. `arg(i)` da entonces la ruta completa de cada uno
(`Work:Textos/carta.odt`; de un cajon o un disco, su propia ruta).

### Memoria del Sistema

```
chip = mem_chip_free()      # RAM Chip libre, en bytes
fast = mem_fast_free()      # RAM Fast libre
libre = mem_total()         # libre de las dos (no es el tamaño de la RAM)
tam = mem_chip_total()      # tamaño de la RAM Chip (libre y en uso); mem_fast_total(), el de la Fast
bloque = mem_fast_largest() # el trozo de Fast libre más grande: lo más grande que cabe de una vez
```

La memoria del programa (textos, listas, structs, `buffer_alloc`, imágenes) sale de la Fast cuando el Amiga la tiene.
Si se acaba, sale de la Chip solo mientras quede libre una reserva para la pantalla y el sonido: la cuarta parte de
la Chip, 2 MB como mucho (512 KB en un A1200 con 2 MB). Lo que no cabe da `nil`, como cualquier falta de memoria. Si
la Chip se agotara, el Amiga entero se quedaría congelado. Sin Fast (un A500 sin ampliar), todo sale de la Chip, como
siempre. Lo que leen los chips (bitmaps, sprites, sonido, copper) se pide en Chip siempre.

### Leer y escribir memoria: peek y poke

```
v = peek_byte(0xBFE001)          # tambien peek_word y peek_long
poke_word(0xDFF180, 0x0F00)      # tambien poke_byte y poke_long
```

Leen o escriben 8, 16 o 32 bits en una direccion (un numero o un buffer). No comprueban nada: una
direccion mala cuelga el Amiga, y en un 68000 `peek_word`, `peek_long` y sus `poke` necesitan una
direccion par. Para los registros del chip, mejor las funciones de graficos y sonido.

### Tiempo y Espera

```
time_delay(50)              # Esperar 50 ticks (1 segundo)
time_delay_ms(500)          # Esperar 500 milisegundos
wait_vblank()               # Esperar vertical blank
wait_blit()                 # Esperar que termine el blitter
```

Para demos (lo pidió Forja): `beam_line()` es la línea que dibuja el haz (lee `VPOSR` y `VHPOSR` sin mezclar dos
líneas), `beam_lines()` las líneas de una imagen (313 en PAL, 263 en NTSC), `video_pal()` si el Amiga es PAL y
`vblank_count()` las imágenes mostradas desde su primera llamada (que da 0), contadas por una interrupción: si un
bucle de una imagen tarda dos, se ve.

### Numeros Aleatorios

```
n = random()                        # Numero aleatorio
dado = random_range(1, 6)           # Entre 1 y 6
random_seed(12345)                  # Establecer semilla
```

### ARexx: mandar y recibir órdenes

Un programa en Dash puede mandar órdenes ARexx a otros y tener su propio puerto para recibirlas.

```
# mandar: al puerto público de otro programa, esperando su respuesta
r = rexx_send("MULTIVIEW.1", "QUIT")    # su RESULT ("" si no hay)
rc = rexx_rc()                          # 0 bien; -1 no existe ese puerto; -2 sin rexxsyslib.library

# sin quedarse colgado si el otro no contesta: 2 s como mucho (0: no espera)
r = rexx_send_wait("FORJA.1", "ESTADO", 2000)    # "" y rexx_rc() -3 si no contestó a tiempo

# recibir: un puerto propio ("ADDRESS MIPROGRAMA" desde ARexx)
if rexx_port("MIPROGRAMA")              # false si ya hay uno con ese nombre
    ...
end
```

Las órdenes llegan una a una con `rexx_get()` ("" si no hay ninguna). Cada una se contesta con
`rexx_reply(rc, resultado)`: el RC (0 bien, 5, 10, 20) y, con 0, el texto que el guion recibe en `RESULT` ("":
ninguno). Si no se contesta, el siguiente `rexx_get` lo hace con RC 0. Lo normal es mirar el puerto en el
temporizador del `EventLoop`:

```
EventLoop
    On Timer 100
        orden = rexx_get()
        while orden != ""
            if str_upper(orden) == "HOLA"
                rexx_reply(0, "hola a ti")
            else
                rexx_reply(10, "")
            end
            orden = rexx_get()
        end
    end
end
```

Desde un guion: `ADDRESS MIPROGRAMA` y `'HOLA'`; con `OPTIONS RESULTS`, la respuesta queda en `RESULT`. Al acabar el
programa, el puerto se quita y lo que estuviera esperando recibe RC 20.

### Avisos en el escritorio

`notify(titulo, texto)` deja un aviso con el nombre del programa:

```
ok = notify("Copia terminada", "12 ficheros a Work:Fotos")
```

Lo recibe la barra de [Trasfondo](https://github.com/FreeMEM/trasfondo) (su puerto ARexx `TRASFONDO`, orden
`NOTIFY`), que lo enseña un momento y lo guarda en la lista de su panel. Si la barra no está en marcha, queda en esa
lista (`ENV:Trasfondo.avisos`) y lo verá al arrancar. Da false si no llegó a ninguno de los dos sitios.

[Volver al índice](#tabla-de-contenidos)

---

<a id="19-interfaz-de-usuario---gadtools"></a>

## 19. Interfaz de Usuario - GadTools

GadTools es el sistema de gadgets nativo de AmigaOS 2.0+. Es ideal para aplicaciones que necesitan combinar gadgets con dibujo personalizado (como editores graficos).

### Inicializacion

```
gt_init()       # Inicializar GadTools (despues de abrir ventana)
gt_attach()     # Adjuntar gadgets a la ventana
gt_cleanup()    # Limpiar al cerrar
```

### Botones

```
# gt_button(x, y, width, height, label) -> gadget_id
btn_ok = gt_button(10, 10, 80, 20, "OK")
btn_cancel = gt_button(100, 10, 80, 20, "Cancel")
```

### Paleta de Colores

```
# gt_palette(x, y, width, height, label, depth, color_inicial) -> gadget_id
pal = gt_palette(10, 40, 100, 80, "Color", 4, 1)    # 16 colores (4 planos), elegido el 1

# Obtener color seleccionado
color = gt_get_value(pal)
```

### Slider

```
# gt_slider(x, y, width, height, label, min, max, initial) -> gadget_id
slider = gt_slider(10, 130, 150, 20, "Volumen", 0, 100, 50)

# Obtener/establecer valor
valor = gt_get_value(slider)
gt_set_value(slider, 75)
```

### Checkbox

```
# gt_checkbox(x, y, width, height, label, checked) -> gadget_id
check = gt_checkbox(10, 160, 150, 20, "Activar", false)

# Obtener estado
activo = gt_get_value(check)
```

### Eventos de Gadgets

```
# En el loop principal:
event = gt_event()

if event == -2          # Ventana cerrada
    running = false
end

if event == btn_ok
    Print "OK pulsado"
end

if event == slider
    valor = gt_get_value(slider)
end
```

### Menus

```
# Crear estructura de menus
menu_title("Archivo")
menu_item("Nuevo", "N", MENU_NEW)
menu_item("Abrir...", "O", MENU_OPEN)
menu_item("Guardar...", "S", MENU_SAVE)
menu_separator()
menu_item("Salir", "Q", MENU_QUIT)

menu_title("Ayuda")
menu_item("Acerca de...", "?", MENU_ABOUT)

# Adjuntar menus a la ventana
menu_attach()

# En el loop:
menu_ev = menu_event()
if menu_ev == MENU_QUIT
    running = false
end
```

Los `gt_*` y los menús pertenecen a la ventana en la que se llamó a `gt_init()` (aunque luego otra
pase a ser la actual). Llamar otra vez a `gt_init()` empieza de cero, y otra vez a `menu_attach()`
cambia los menús. `gt_event()` y `menu_event()` leen el mismo puerto de la ventana: lo que una lee para la otra queda
guardado, así que se pueden llamar las dos en cada vuelta. `gt_event()` devuelve -1 si no hay nada y
-2 al cerrar; `gt_wait_event()` espera. Las coordenadas de `gt_*` cuentan desde dentro de los bordes
de la ventana.

Con un `EventLoop`, el menú se atiende con `On Menu` y `menu_id()`:

```
EventLoop
    On Menu
        if menu_id() == MENU_QUIT
            Stop
        end
    end
end
```

Si se eligen varias opciones a la vez (arrastrando con el botón derecho y pulsando el izquierdo),
`On Menu` se ejecuta una vez por cada una.

Los gadgets de `gt_*` llegan a `On Gadget`, y `gadget_id()` da su número (el que devolvió `gt_button`, empezando en
0), como `gt_event()`. Un deslizador avisa también mientras se arrastra. No mezclar en una ventana gadgets de `gt_*`
con los de `button_create` y compañía: los números de unos y otros coinciden (lo vio rapido-tachyon al hacer la web de
Dash).

```
vale = gt_button(20, 8, 80, 14, "Vale")
gt_attach()
EventLoop
    On Gadget
        if gadget_id() == vale
            Print "Vale"
        end
    end
    On Close
        Stop
    end
end
```

### Dialogos ASL

```
# Selector de archivo para abrir
if file_open_dialog("Abrir Sprite", "#?.iff")
    ruta = file_fullpath()          # "Work:sprites/nave.iff"
    nombre = file_get_name()        # "nave.iff"
    carpeta = file_get_path()       # "Work:sprites"
end

# Selector de archivo para guardar
if file_save_dialog("Guardar Como", "#?.iff")
    destino = file_fullpath()
end

# Devuelven directamente lo elegido ("" si se cancela)
ruta = dialog_file("Abrir", "#?.iff", false)      # true: selector de guardar
cajon = dialog_drawer("Instalar en", "Work:")     # solo cajones: "Work:Juegos"
fuente = dialog_font("Tipo de letra")            # "topaz.font/8"
color = dialog_color("Color de pluma", 1)        # numero de color de la pantalla
```

`file_fullpath()`, `file_get_name()` y `file_get_path()` dan lo elegido en el ultimo
`file_open_dialog` o `file_save_dialog` que se acepto (la carpeta y el nombre juntos, solo el nombre o
solo la carpeta). Guardarlo en una variable, porque el siguiente dialogo lo cambia.

`asl.library` esta en el disco de Workbench (`LIBS:`), no en la ROM: sin ella los dialogos
ASL devuelven `""` (o falso). `dialog_color` no usa ASL (la 3.1 no tiene selector de color):
abre una ventana con la paleta de la pantalla; se elige con el raton o con las flechas y
Return, y Esc o el boton de cerrar devuelven el color inicial.

### Gadgets por numero (sin gt_init / gt_attach)

Se crean en cualquier momento y aparecen enseguida. Devuelven un numero (1..64, 0 si falla).
El primer parametro es la ventana: 0 = la actual (o el numero de `window_create`).
Las coordenadas son dentro de la ventana, como las de `gfx_*`.

```
b = button_create(0, 10, 10, 80, 14, "OK")
c = checkbox_create(0, 10, 30, "Activo")
s = slider_create(0, 10, 50, 100, 10, 0, 10, 3)       # min, max, valor
t = textfield_create(0, 10, 66, 120, 14, 20)          # hasta 20 caracteres
l = listview_create(0, 150, 10, 120, 60)
listview_add(l, "uno")
listview_add_lines(l, "dos\ntres")                      # varias de una vez: mucho más rápido

EventLoop
    On Gadget
        g = gadget_id()
        if g == b
            Print textfield_get(t)
        end
        if g == l
            Print listview_selected(l)                # fila, o -1
        end
    end
    On Close
        Stop
    end
end
```

Tambien: `button_enable/disable`, `checkbox_get/set`, `slider_get/set`, `textfield_set`,
`listview_clear`, y estos otros gadgets (su valor también se actualiza con `On Gadget`):

| Función | Gadget |
|---|---|
| `cycle_create(win, x, y, w, h, "Uno|Dos")`, `cycle_get/set` | Lista desplegable; valor = opción (desde 0) |
| `radio_create(win, x, y, "A|B|C")`, `radio_get/set` | Botones de radio, uno bajo otro |
| `integer_create(win, x, y, w, h, valor)`, `integer_get/set` | Campo de número |
| `palette_create(win, x, y, w, h, prof)`, `palette_get/set` | Paleta de 2^prof colores; valor = color |
| `number_create(win, x, y, w, h, valor)`, `number_set` | Número en un recuadro (solo se lee) |

**Tamaño segun la fuente:** con ancho o alto 0, el gadget se mide con la fuente de la pantalla (la
que usa GadTools, que puede no ser la de la ventana): un boton se ajusta a su etiqueta, un ciclo a su
opcion mas larga y un campo a diez letras; el alto es el de la fuente mas 6. `gadget_width(g)` y
`gadget_height(g)` dan el tamaño para colocar el siguiente:

```
b = button_create(0, 10, 10, 0, 0, "_Guardar")
c = cycle_create(0, 10, 10 + gadget_height(b) + 4, 0, 0, "Uno|Dos|Cuatro")
```

**Atajos de teclado:** un `_` en la etiqueta de un boton o una casilla subraya la letra siguiente
(`button_create(0, 10, 10, 80, 14, "_Guardar")`), y esa tecla, con o sin Mayusculas, lo pulsa en el
`EventLoop` como un clic: llega a `On Gadget` con su `gadget_id()` y una casilla cambia. No llega a
`On Key`; las demas teclas si. Con Amiga, Ctrl o Alt no cuenta (son de los menus).

Los gadgets se liberan al salir; no se usan despues de cerrar su ventana.
GadTools no admite ventanas GimmeZeroZero (todas las de Dash lo son): la fila elegida en un
listview la calcula Dash con la posicion del raton.

### Ejemplo Completo con GadTools

```
Window EditorWin
    title "Editor"
    width 320
    height 220
end

const BTN_CLEAR = 1
const BTN_SAVE = 2

Main
    screen_open(4, "Mi Editor")
    EditorWin.open

    gt_init()

    # Crear gadgets
    pal = gt_palette(10, 40, 70, 80, "Color", 4, 1)
    btn_clear = gt_button(10, 130, 70, 20, "Limpiar")
    btn_save = gt_button(10, 155, 70, 20, "Guardar")

    gt_attach()

    # Dibujar area de trabajo
    gfx_pen(1)
    gfx_box(90, 40, 300, 200)

    running = true
    while running
        event = gt_event()

        if event == -2
            running = false
        end

        if event == btn_clear
            gfx_pen(0)
            gfx_rect(91, 41, 299, 199)
        end

        if event == pal
            color = gt_get_value(pal)
            gfx_pen(color)
        end

        wait_vblank()
    end

    gt_cleanup()
    close_window()
    screen_close()
end
```

### Funciones GadTools

Cada una explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, GadTools y menús](BUILTINS.md#gadtools_functions).

| Funcion | Descripcion |
|---------|-------------|
| `gt_init()` | Inicializar GadTools |
| `gt_attach()` | Adjuntar gadgets a ventana |
| `gt_cleanup()` | Limpiar recursos |
| `gt_button(x,y,w,h,label)` | Crear boton |
| `gt_palette(x,y,w,h,label,depth,color)` | Crear selector de paleta (2^depth colores; `color` = el elegido al empezar) |
| `gt_slider(x,y,w,h,label,min,max,init)` | Crear slider |
| `gt_checkbox(x,y,w,h,label,checked)` | Crear checkbox |
| `gt_string(x,y,w,h,label,inicial,max)` | Campo de texto de hasta `max` caracteres |
| `gt_integer(x,y,w,h,label,inicial)` | Campo de numero (`gt_get_value` da el numero) |
| `gt_text(x,y,w,h,label,texto)` | Texto fijo con marco (se cambia con `gt_set_text`) |
| `gt_get_string(gadget)` | Texto de un `gt_string` |
| `gt_event()` | Obtener evento de gadget (-1 nada, -2 cerrar) |
| `gt_wait_event()` | Como `gt_event()`, pero espera a que haya uno |
| `gt_get_value(gadget)` | Valor: casilla 1/0, deslizador, color de la paleta, número de un campo entero |
| `gt_set_value(gadget,value)` | Cambiar ese valor |
| `menu_title(name)` | Crear titulo de menu |
| `menu_item(name,shortcut,id)` | Crear item de menu (`shortcut` `""` = sin atajo) |
| `menu_sub(name,shortcut,id)` | Crear subopcion de la ultima `menu_item` |
| `menu_separator()` | Crear separador |
| `menu_attach()` | Adjuntar menus |
| `menu_event()` | Obtener evento de menu |
| `menu_id()` | En `On Menu`: la opción elegida |
| `menu_check_item(name,shortcut,id)` | Opción con marca que se activa y desactiva al elegirla |
| `menu_checked(id)` | 1 si la marca de esa opción está puesta |
| `menu_enable(id, si)` | Activa o desactiva (en gris) una opción, después de `menu_attach` |
| `gt_cycle(x,y,w,h,label,"A|B")` | Lista desplegable (`gt_get_value`: opción) |
| `gt_enable(id)`, `gt_disable(id)` | Activar o desactivar un gadget |
| `gt_set_text(id, texto)` | Cambiar el texto de un `gt_text` o `gt_string` |

En los campos de texto y de números (`gt_string`, `gt_integer`, y también `textfield_create`, `integer_create` y
`ra_add_string`), Amiga derecha, Amiga izquierda o Ctrl con V pegan el portapapeles donde está el cursor (su
primera línea; en uno de números, solo las cifras), con C copian todo el texto y con X lo cortan. Los de MUI 4 y 5
pegan solos, con Amiga derecha o Ctrl + V, y copian lo que esté seleccionado. Con MUI 3.8, que no lo hace,
`mui_string` y `mui_combo` funcionan como los de GadTools (lo contaron Alex Agauser y Ferrán García).

[Volver al índice](#tabla-de-contenidos)

---

<a id="20-interfaz-de-usuario---reaction"></a>

## 20. Interfaz de Usuario - ReAction

ReAction es el sistema de GUI de AmigaOS 3.2 (Dash lo prueba ahi) basado en BOOPSI. Usa un sistema de layout automatico que gestiona el posicionamiento de gadgets.

**Nota:** ReAction es ideal para dialogos y formularios. Para aplicaciones con dibujo personalizado extenso (como editores de pixels), usa GadTools.

### Crear Ventana ReAction

```
# ra_window_create(titulo, ancho, alto)
ra_window_create("Mi Aplicacion", 300, 200)

# Abrir la ventana
ra_window_open()

# Cerrar al terminar
ra_window_close()
```

### Varias ventanas

Hasta 4. `ra_window_create` devuelve el numero de la ventana (1-4) y la deja como actual: los `ra_add_*`,
`ra_window_open` y `ra_window_close` que siguen son para ella. `ra_window_use(n)` elige otra.
`ra_wait_event` escucha todas y `ra_event_window()` dice de cual vino el evento. Los ids de los gadgets
son de todo el programa (no repetirlos entre ventanas); `ra_get_value`/`ra_set_value` y los demas
funcionan aunque su ventana no sea la actual.

```
v1 = ra_window_create("Una", 220, 120)
ra_add_button(10, "Uno")
ra_window_open()
v2 = ra_window_create("Dos", 220, 120)
ra_add_button(20, "Dos")
ra_window_open()
abiertas = 2
while abiertas > 0
    ev = ra_wait_event()
    if ev == RA_EVENT_CLOSE()
        ra_window_use(ra_event_window())
        ra_window_close()           # la otra queda como actual
        abiertas = abiertas - 1
    elif ev >= 0
        Print "boton #{ev} de la ventana #{ra_event_window()}"
    end
end
```

### Gadgets Disponibles

```
# Etiqueta de texto
ra_add_label("Titulo:")

# Boton
# ra_add_button(id, label)
ra_add_button(1, "Aceptar")
ra_add_button(2, "Cancelar")

# Campo de texto
# ra_add_string(id, texto_inicial, max_chars)
ra_add_string(3, "Nombre", 64)

# Checkbox
# ra_add_checkbox(id, label, checked)
ra_add_checkbox(4, "Activar opcion", false)

# Slider
# ra_add_slider(id, min, max, initial)
ra_add_slider(5, 0, 100, 50)

# Entero
# ra_add_integer(id, initial, min, max)
ra_add_integer(6, 0, 0, 999)

# Paleta de colores (selector de color)
# ra_add_palette(id, depth, initial_color)
ra_add_palette(7, 4, 1)   # 4 bits = 16 colores, color inicial 1

# Chooser (dropdown/menu desplegable)
# ra_add_chooser(id) - crea el chooser vacio
ra_add_chooser(8)
ra_chooser_add_item(8, "Opcion 1")
ra_chooser_add_item(8, "Opcion 2")
ra_chooser_add_item(8, "Opcion 3")

# Scroller (horizontal)
# ra_add_scroller(id, min, max, visible, initial)
ra_add_scroller(9, 0, 100, 10, 0)

# Scroller vertical
# ra_add_scroller_vert(id, min, max, visible, initial)
ra_add_scroller_vert(10, 0, 100, 10, 0)
```

### Layout con Grupos

ReAction permite organizar gadgets en grupos horizontales y verticales:

```
# Crear un grupo horizontal
ra_layout_hgroup_begin()
    ra_add_button(1, "Izq")
    ra_add_button(2, "Centro")
    ra_add_button(3, "Der")
ra_layout_group_end()

# Crear un grupo vertical
ra_layout_vgroup_begin()
    ra_add_label("Seccion 1")
    ra_add_string(4, "", 32)
    ra_add_label("Seccion 2")
    ra_add_string(5, "", 32)
ra_layout_group_end()

# Espaciadores
ra_add_space()   # Espacio horizontal
ra_add_vspace()  # Espacio vertical
```

### Obtener y Establecer Valores

```
# Obtener valor numerico (slider, checkbox, integer, scroller)
valor = ra_get_value(gadget_id)

# Obtener texto (string gadget)
texto = ra_get_string(gadget_id)

# Establecer valor numerico
ra_set_value(gadget_id, nuevo_valor)

# Establecer texto en string gadget
ra_set_string(gadget_id, "nuevo texto")

# Establecer texto en label
ra_set_text(gadget_id, "Nuevo titulo")

# Para Palette
color = ra_get_palette_color(palette_id)

# Para Chooser (dropdown)
indice = ra_get_chooser_selected(chooser_id)
ra_set_chooser_selected(chooser_id, nuevo_indice)
```

### Control de Gadgets

```
# Activar/desactivar gadgets
ra_disable_gadget(gadget_id)  # Deshabilitar (gris)
ra_enable_gadget(gadget_id)   # Habilitar de nuevo

# Verificar si gadget existe
if ra_gadget_exists(gadget_id)
    valor = ra_get_value(gadget_id)
end
```

### Utilidades de Ventana

```
# Obtener dimensiones de la ventana
ancho = ra_window_width()
alto = ra_window_height()

# Verificar si ventana esta abierta
if ra_window_is_open()
    # La ventana existe
end
```

### Manejo de Eventos

```
# Esperar y obtener evento
event = ra_wait_event()

# Constantes de eventos
# RA_EVENT_CLOSE() - Ventana cerrada
# RA_EVENT_NONE()  - Sin evento

if event == RA_EVENT_CLOSE()
    running = false
end

if event == 1  # ID del boton Aceptar
    Print "Aceptar pulsado"
end
```

`RA_EVENT_NONE()` vale -3, así que un gadget puede tener el id 0. `ra_wait_event()` devuelve antes los
mensajes que quedaron pendientes y luego espera; puede devolver `RA_EVENT_NONE()` si lo que llegó no
era de un gadget (por ejemplo, el ratón). Los ids van de 0 a 63; uno fuera de ese rango no se guarda.
`ra_get_value` y `ra_set_value` sirven también antes de abrir la ventana.

Para que `func render_canvas()` dibuje el área de `ra_add_drawing_area`, hay que llamar a
`ra_init_canvas_render()` antes de crear el área y a `ra_canvas_enable()` cuando el programa esté listo.

### Dibujo Personalizado en ReAction

Para dibujar en una ventana ReAction:

```
# Obtener RastPort despues de abrir ventana
ra_get_rastport()

# Ahora puedes usar funciones gfx_*
gfx_pen(1)
gfx_rect(10, 100, 200, 150)
```

**Advertencia:** El layout automatico de ReAction puede sobrescribir dibujos personalizados al redimensionar. Para aplicaciones con mucho dibujo, usa GadTools.

### Ejemplo: Dialogo de Configuracion

```
const BTN_OK = 1
const BTN_CANCEL = 2
const CHK_SOUND = 3
const SLD_VOLUME = 4
const STR_NAME = 5

Main
    ra_window_create("Configuracion", 250, 180)

    ra_add_label("Nombre del jugador:")
    ra_add_string(STR_NAME, "Player1", 32)

    ra_add_checkbox(CHK_SOUND, "Activar sonido", true)

    ra_add_label("Volumen:")
    ra_add_slider(SLD_VOLUME, 0, 100, 75)

    ra_add_label("---")
    ra_add_button(BTN_OK, "Aceptar")
    ra_add_button(BTN_CANCEL, "Cancelar")

    ra_window_open()

    running = true
    while running
        event = ra_wait_event()

        if event == RA_EVENT_CLOSE()
            running = false
        end

        if event == BTN_OK
            nombre = ra_get_string(STR_NAME)
            sonido = ra_get_value(CHK_SOUND)
            volumen = ra_get_value(SLD_VOLUME)
            # Guardar configuracion...
            running = false
        end

        if event == BTN_CANCEL
            running = false
        end
    end

    ra_window_close()
end
```

### ReAction con Screen Personalizada

```
Main
    # Abrir screen primero
    screen_open(4, "Mi App")

    # La ventana ReAction se abrira en esa screen
    ra_window_create("Opciones", 200, 150)
    ra_add_button(1, "OK")
    ra_window_open()

    # ...

    ra_window_close()
    screen_close()
end
```

### Funciones ReAction

Cada una explicada, con sus parámetros y un ejemplo que se prueba: [BUILTINS.md, ReAction](BUILTINS.md#reaction_functions).

#### Ventana
| Funcion | Descripcion |
|---------|-------------|
| `ra_window_create(title,w,h)` | Crear ventana ReAction (devuelve su numero, 1-4; queda como actual) |
| `ra_window_use(n)` | Elegir la ventana actual |
| `ra_event_window()` | Ventana del ultimo evento |
| `ra_window_open()` | Abrir ventana |
| `ra_window_close()` | Cerrar ventana (la actual) |
| `ra_window_width()` | Obtener ancho de ventana |
| `ra_window_height()` | Obtener alto de ventana |
| `ra_window_is_open()` | Verificar si ventana esta abierta |
| `ra_get_rastport()` | Obtener RastPort para dibujo |

#### Gadgets Basicos
| Funcion | Descripcion |
|---------|-------------|
| `ra_add_label(text)` | Anadir etiqueta |
| `ra_add_button(id,label)` | Anadir boton |
| `ra_add_string(id,text,max)` | Anadir campo de texto |
| `ra_add_checkbox(id,label,checked)` | Anadir checkbox |
| `ra_add_slider(id,min,max,init)` | Anadir slider |
| `ra_add_integer(id,init,min,max)` | Anadir campo numerico |

#### Gadgets Avanzados
| Funcion | Descripcion |
|---------|-------------|
| `ra_add_palette(id,depth,init)` | Selector de color (depth=bits) |
| `ra_add_listbrowser(id)` | Lista de líneas (valor: línea elegida, -1 ninguna) |
| `ra_listbrowser_add(id,texto)`, `ra_listbrowser_add_lines(id,texto)`, `ra_listbrowser_clear(id)`, `ra_listbrowser_count(id)` | Añadir una o varias (separadas por saltos de línea), vaciar, contar líneas |
| `ra_add_radio(id,"A|B|C")` | Botones de radio (valor: opción) |
| `ra_add_clicktab(id,"A|B")` | Pestañas (valor: pestaña, desde 0) |
| `ra_add_fuelgauge(id,max)` | Barra de progreso (valor: nivel) |
| `ra_add_getfile(id,titulo)` | Botón que abre el selector de ficheros; `ra_get_string(id)` da el fichero elegido |
| `ra_menu_title(texto)`, `ra_menu_item(texto,tecla,id)`, `ra_menu_separator()` | Menús de la ventana (antes de `ra_window_open`) |
| `ra_menu_id()` | La opción elegida, cuando `ra_wait_event()` devuelve `RA_EVENT_MENU()` (-4) |
| `ra_add_chooser(id)` | Crear dropdown vacio |
| `ra_chooser_add_item(id,label)` | Anadir item a dropdown |
| `ra_add_scroller(id,min,max,vis,init)` | Scroller horizontal |
| `ra_add_scroller_vert(id,min,max,vis,init)` | Scroller vertical |

#### Layout
| Funcion | Descripcion |
|---------|-------------|
| `ra_layout_hgroup_begin()` | Iniciar grupo horizontal |
| `ra_layout_vgroup_begin()` | Iniciar grupo vertical |
| `ra_layout_group_end()` | Cerrar grupo |
| `ra_add_space()` | Espacio horizontal |
| `ra_add_vspace()` | Espacio vertical |

#### Obtener/Establecer Valores
| Funcion | Descripcion |
|---------|-------------|
| `ra_get_value(id)` | Obtener valor numerico |
| `ra_set_value(id,value)` | Establecer valor numerico |
| `ra_get_string(id)` | Obtener texto |
| `ra_set_string(id,text)` | Establecer texto en string gadget |
| `ra_set_text(id,text)` | Establecer texto en label |
| `ra_get_palette_color(id)` | Obtener color de paleta |
| `ra_get_chooser_selected(id)` | Obtener indice de dropdown |
| `ra_set_chooser_selected(id,idx)` | Establecer seleccion dropdown |

#### Control de Gadgets
| Funcion | Descripcion |
|---------|-------------|
| `ra_enable_gadget(id)` | Habilitar gadget |
| `ra_disable_gadget(id)` | Deshabilitar gadget |
| `ra_gadget_exists(id)` | Verificar si gadget existe |

#### Eventos
| Funcion | Descripcion |
|---------|-------------|
| `ra_wait_event()` | Esperar evento |
| `RA_EVENT_CLOSE()` | Constante: ventana cerrada |
| `RA_EVENT_NONE()` | Constante: sin evento |
| `ra_handle_events()` | Como `ra_wait_event()` sin esperar: el evento, o `RA_EVENT_NONE()` si no hay |
| `ra_window_sigmask()` | Señales de las ventanas abiertas, para esperarlas junto con otras |

#### Mas gadgets y layout
| Funcion | Descripcion |
|---------|-------------|
| `ra_get_scroller(id)`, `ra_set_scroller(id,pos)` | Posicion de un scroller |
| `ra_set_palette_color(id,color)` | Elegir el color de una paleta |
| `ra_layout_hgroup_weighted(peso)`, `ra_layout_vgroup_weighted(peso)` | Grupo horizontal o vertical con peso: la parte del espacio libre que recibe frente a sus vecinos |
| `ra_layout_group_end_weighted()` | Cierra uno de esos grupos (con `ra_layout_group_end` el peso no cuenta) |
| `ra_refresh_layout()` | Recalcular la ventana despues de anadir gadgets con ella abierta |
| `ra_get_inner_left()`, `ra_get_inner_top()`, `ra_get_inner_width()`, `ra_get_inner_height()` | Zona de dentro de los bordes de la ventana |

#### Zona de dibujo
| Funcion | Descripcion |
|---------|-------------|
| `ra_add_drawing_area(id,ancho_min,alto_min)` | Zona para dibujar con `gfx_*`; crece con la ventana |
| `ra_init_canvas_render()` | Antes de crear la zona: la pinta la funcion `render_canvas()` del programa |
| `ra_canvas_enable()` | Cuando el programa esta listo: desde aqui se llama a `render_canvas()` |
| `ra_canvas_left()`, `ra_canvas_top()`, `ra_canvas_width()`, `ra_canvas_height()` | Dentro de `render_canvas()`: donde esta la zona en la ventana |
| `ra_refresh_canvas(id)` | Volver a pintar la zona (llama a `render_canvas()`) |
| `ra_get_drawing_bounds(id)` | Con la ventana abierta, mide la zona (1 si pudo) para `ra_drawing_*` |
| `ra_drawing_left()`, `ra_drawing_top()`, `ra_drawing_width()`, `ra_drawing_height()` | Lo medido por `ra_get_drawing_bounds` o `ra_calc_drawing_area` |
| `ra_calc_drawing_area(barra_h,linea_h,izq_w,der_w)` | Calcula la zona restando de la ventana esos margenes (si no hay zona que medir) |

### GadTools vs ReAction

| Caracteristica | GadTools | ReAction |
|----------------|----------|----------|
| Posicionamiento | Manual (absoluto) | Automatico (layout) |
| Compatibilidad | AmigaOS 3.0+ (lo que pide Dash) | AmigaOS 3.2 (donde se prueba) |
| Dibujo custom | Excelente | Limitado |
| Redimensionar | Sin problemas | Layout recalcula |
| Ideal para | Editores, juegos | Dialogos, formularios |
| Estilo visual | Clasico | Moderno |

[Volver al índice](#tabla-de-contenidos)

---

<a id="20b-interfaz-de-usuario---mui"></a>

## 20b. Interfaz de Usuario - MUI

MUI (MagicUserInterface) es la interfaz que usan la mayoría de programas grandes de Amiga. Dash
usa MUI 5 (también vale 3.8). Necesita:

- **En el Amiga:** MUI instalado y un **68020** o superior (MUI 5 para AmigaOS 3 es código de 68020).
  En un 68000 `mui_app_begin` escribe "MUI: needs a 68020 or better" y devuelve 0.
- **Para compilar:** el SDK de MUI, que no viene con la toolchain: `tools/get_mui_sdk.sh` lo descarga
  en `~/.cache/dash-mui` (o `DASH_MUI_SDK` apunta a su carpeta `SDK/MUI`).

Los programas con MUI piden 32 KB de pila (con menos, MUI se para con un aviso). Diseño completo (listas,
menús, zona de dibujo...): `docs/MUI_DISEÑO.md`.

### Construir la ventana

La ventana se describe de arriba abajo. Cada objeto que se crea entra en el grupo abierto;
`mui_window_begin` abre un grupo vertical y `mui_hgroup_begin`/`mui_vgroup_begin` abren otros dentro.
Los objetos son números (como los buffers o los ficheros): se guardan en variables y se pasan a otras funciones.

```dash
const ID_SALUDA = 1

Main
    if mui_app_begin("Hola MUI", "HOLAMUI") == 0
        Print "No se puede usar MUI"
    else
        win = mui_window_begin("Hola MUI", 1)   # 1: MUI recuerda tamaño y posición (0: no)
            mui_text("\33cPulsa el botón")      # \33c = centrado
            mui_hgroup_begin()
                saluda = mui_button("_Saluda")  # _S: atajo de teclado
            mui_group_end()
        mui_window_end()
        mui_on_press(saluda, ID_SALUDA)
        mui_window_open(win)
        while true
            ev = mui_wait_event()
            if ev == -1                         # ventana cerrada o Ctrl-C
                break
            end
            if ev == ID_SALUDA
                Print "Hola"
            end
        end
        mui_app_end()
    end
end
```

### Eventos

Los eventos son números que elige el programa (mayores que 0). `mui_on_press(boton, id)` hace que
`mui_wait_event()` devuelva `id` cuando se pulsa el botón. Cerrar la primera ventana devuelve -1;
`mui_on_close(ventana, id)` lo cambia por otro número. `mui_poll_event()` no espera (0 si no hay nada)
y `mui_press(boton)` lanza el evento del botón como si se pulsara (en una opción de menú, como si se eligiera).

Se pueden crear varias ventanas (cada una con su `mui_window_begin` ... `mui_window_end`). Cerrar una
ventana que no es la primera solo la cierra, salvo que tenga su `mui_on_close`. `mui_on_activate(ventana, id)` da
`id` cuando la ventana pasa a ser la activa (al volver a ella, para ponerla al día) y `mui_on_deactivate(ventana, id)`
cuando deja de serlo (otra ventana se activa o se cierra).

Las ventanas MUI admiten iconos soltados desde el Workbench. `mui_on_drop(objeto, id)` hace que `mui_wait_event()`
devuelva `id` cuando se suelta uno sobre ese objeto (sobre una ventana: en cualquier sitio de ella). Después,
`app_drop()` da la ruta de cada icono, uno a uno, hasta `""`, y `app_drop_x()`/`app_drop_y()` dónde cayó. Solo en
la pantalla del Workbench.

### Funciones

Cada una explicada, con sus parámetros y dos ejemplos que se prueban: [BUILTINS.md, MUI](BUILTINS.md#mui_functions).

| Función | Qué hace |
|---|---|
| `mui_app_begin(titulo, base)` | Abre MUI y crea la aplicación (`base`: nombre ARexx). 0 si no se puede. |
| `mui_window_begin(titulo, id)` / `mui_window_end()` | Empieza y termina una ventana. |
| `mui_vgroup_begin()`, `mui_hgroup_begin()` / `mui_group_end()` | Grupo vertical u horizontal. |
| `mui_frame_begin(titulo, horizontal)` | Grupo con marco y título (`""` = sin título). |
| `mui_columns_begin(n)` | Rejilla de `n` columnas, se llena por filas (etiqueta, campo, etiqueta, campo...). |
| `mui_register_begin("Uno|Dos")` | Pestañas: cada hijo es una página. Su valor es la página visible (desde 0). |
| `mui_scroll_begin()` | Zona con barras de desplazamiento para contenido más grande que la ventana. |
| `mui_space()`, `mui_balance()` | Espacio que ocupa lo que sobra; barra que el usuario arrastra para repartir. |
| `mui_weight(obj, peso)` | Parte del espacio libre que recibe (100 por defecto). |
| `mui_set_visible(obj, si)` | Muestra u oculta (la ventana se recoloca). |
| `mui_menu_begin(titulo)` ... `mui_menu_end()` | Menú de la ventana que se está construyendo. |
| `mui_menu_item(texto, tecla, id)` | Opción de menú: `tecla` = letra para Amiga+tecla (`""` = ninguna); devuelve el objeto (para `mui_set_enabled`). |
| `mui_menu_separator()` | Línea de separación. |
| `mui_menu_check(texto, tecla, id, marcada)` | Opción con marca (casilla): elegirla cambia la marca y da su `id`. `mui_get_value(op)` dice si está marcada (1/0) y `mui_set_value(op, 1)` la marca desde el programa. |
| `mui_menu_radio(texto, tecla, id, marcada)` | Opción de un grupo: las opciones seguidas, sin nada entre medias (ni una raya), son un grupo de hasta 16, y elegir una la marca y desmarca las otras. Da su `id`; `mui_get_value`/`mui_set_value` como en `mui_menu_check` (marcar una desmarca las de su grupo). |
| `mui_submenu_begin(titulo)` ... `mui_submenu_end()` | Submenú dentro del menú (un nivel, como Intuition). |
| `mui_context_menu_begin(titulo)` ... `mui_menu_end()` | Menú contextual (del botón derecho), dentro o fuera de una ventana: sus opciones como las de un menú. `mui_set_context_menu(obj, menu)` hace que el botón derecho sobre `obj` lo abra; cada opción da su `id`. En un lienzo, `mui_canvas_mouse_x`/`_y` dicen dónde se pulsó y `mui_canvas_button` es 2. El programa sigue mientras está abierto. |
| `mui_string_edit(campo, que)` | En un campo de texto o un desplegable con texto: 0 corta, 1 copia, 2 pega y 3 lo marca todo, como sus teclas (sin nada marcado, corta o copia el texto entero). Para el menú contextual de un campo. `false` si no se puede, como con MUI 3.8, que no marca texto. |
| `mui_menu_add(ventana, titulo)` ... `mui_menu_end()` | Un menú nuevo al final de la barra de una ventana ya hecha, también abierta (el menú de una extensión). Devuelve el menú. |
| `mui_menu_extend(menu)` ... `mui_menu_end()` | Más opciones al final de un menú o submenú ya hecho, también con la ventana abierta. |
| `mui_menu_remove(obj)` | Quita una opción, un submenú o un menú entero, y lo libera. Con la ventana abierta, MUI 4 y 5 cambian los menús sin más; con MUI 3.8, Dash cierra la ventana y la vuelve a abrir. |
| `mui_set_enabled(op, false)`, `mui_set_text(op, texto)` | Desactiva una opción o un menú entero (el objeto de `mui_menu_begin`); cambia el texto de una opción ("Abrir recientes"). |
| `mui_canvas(ancho_min, alto_min)` | Zona de dibujo propia; crece con la ventana. |
| `mui_canvas_on_draw(zona, funcion)` | Función `f(x, y, ancho, alto)` que la pinta con los `gfx_`. MUI la llama cuando hace falta (al abrir, al cambiar de tamaño...). Solo se puede pintar dentro. Valen también los rellenos (`gfx_circle_fill`, `gfx_poly_*`...). |
| `mui_canvas_redraw(zona)` | La vuelve a pintar ahora. |
| `mui_canvas_buffered(zona, true)` | La función de dibujo pinta en un mapa de bits aparte (con las mismas coordenadas) y la zona se copia a la ventana de una vez al acabar: un dibujo lento nunca se ve a medias. Gasta la memoria de la ventana hasta la esquina de la zona (en RTG, de la tarjeta). `mui_canvas_update` sigue pintando directo en la ventana. |
| `mui_canvas_update(zona)` | Llama ahora a su función de dibujo sin borrarla antes: pinta solo lo que cambió (un vídeo, un cursor). |
| `mui_canvas_update_area(zona, x, y, ancho, alto)` | Como `mui_canvas_update`, solo esa parte (x, y desde la esquina de la zona): lo que pinta la función de dibujo se recorta ahí. Con `mui_canvas_buffered` pinta en el búfer y solo esa parte pasa a la ventana, sin parpadeo; la función debe pintar toda la parte, porque el resto de ella en el búfer es lo de la última vez. |
| `mui_canvas_updating()` | Dentro de la función de dibujo: `true` si viene de `mui_canvas_update` (lo demás sigue pintado). Al abrir, al cambiar de tamaño o al destaparse, MUI la borra y es `false`: hay que pintarlo todo. |
| `mui_canvas_on_input(zona, id)` | Evento con un clic, la rueda o una tecla sobre la zona (antes de abrir la ventana). Esc es una tecla más: su ventana ya no se cierra con Esc (sí con su botón de cerrar). |
| `mui_canvas_mouse_x(z)`, `mui_canvas_mouse_y(z)`, `mui_canvas_button(z)`, `mui_canvas_wheel(z)`, `mui_canvas_key(z)` | La última entrada: posición dentro de la zona, 1 si fue clic, +1/-1 la rueda, código de tecla (-1 si no fue tecla). |
| `mui_canvas_char(z)` | El carácter de esa tecla, con mayúsculas y el keymap (`"A"`, `"ñ"`; `""` si no da ninguno; Retroceso da el código 8). |
| `mui_canvas_qualifiers(z)` | Las teclas que estaban pulsadas en la última tecla, clic o giro de rueda, sumadas: 1 Shift, 2 Ctrl, 4 Alt, 8 Amiga (`q & 1` dice si Shift). Amiga + clic no llega: se lo queda el sistema. Shift, Ctrl, Alt o Amiga solas no dan evento de tecla. |
| `mui_canvas_on_drag(zona, id)`, `mui_canvas_drag(z)` | Evento `id` al arrastrar (mover con el botón izquierdo pulsado después de pulsarlo en la zona) y otro al soltar; `mui_canvas_drag` dice cuál: 1 moviendo, 2 soltado. `mui_canvas_mouse_x/_y` dan la posición, también fuera de la zona. Los movimientos se juntan: llega uno por cada vez que el programa pregunta. Un clic sin mover no es arrastre (solo da su evento de `mui_canvas_on_input`). Antes de abrir la ventana. |
| `mui_canvas_on_move(zona, id)` | Evento cuando el ratón se mueve sobre la zona, sin clic, y cuando sale de ella (antes de abrir la ventana). Los movimientos que llegan antes de que el programa recoja uno cuentan como uno; no retrasa los clics. |
| `mui_canvas_pointer_x(z)`, `mui_canvas_pointer_y(z)`, `mui_canvas_pointer_inside(z)` | Dónde está el ratón ahora, desde la esquina de la zona, y si está dentro de ella; valga o no un clic. |
| `mui_canvas_set_pointer(z, forma)` | La forma del puntero sobre la zona: 0 normal, 1 texto, 2 ancho (izquierda y derecha), 3 alto (arriba y abajo), 4 ocupado; fuera de la zona vuelve a la normal. Para el borde de una cabecera de columna. |
| `mui_canvas_take_tab(z, si)` | Con el puntero sobre la zona, Tab y Mayúsculas+Tab son teclas para ella (`mui_canvas_key` 66, Mayúsculas en `mui_canvas_qualifiers`; hace falta `mui_canvas_on_input`) y no pasan al gadget siguiente o anterior; fuera de ella, Tab mueve el foco como siempre. Para pasar de celda en una hoja. |
| `mui_scrollbar(vertical)` | Barra de desplazamiento; su valor es la primera línea visible. |
| `mui_image(fichero)` | Imagen de un fichero por datatypes: ILBM siempre; PNG, JPEG, GIF y BMP si están sus datatypes (AmigaOS 3.2 los trae). `mui_set_text` cambia el fichero. |
| `mui_image_button(fichero)` | Botón con una imagen (un icono de una barra de herramientas): el marco y el fondo de los botones de imagen de MUI; se pulsa como un botón (`mui_on_press`) y `mui_set_text` cambia la imagen. |
| `mui_image_toggle(fichero, grupo, pulsado)` | Botón con imagen que se queda pulsado (negrita, cursiva): su valor es 1 pulsado o 0 (`mui_get_value`/`mui_set_value`) y `mui_on_change` da su evento al cambiar. Con `grupo` > 0, los de ese grupo se excluyen (alineación): pulsar uno suelta los demás, y `mui_on_change` solo da el evento del que se pulsa. `mui_set_text` cambia la imagen. (Lorraine D14) |
| `mui_combo(texto, opciones)` | Campo de texto con una lista que se despliega (fuente, tamaño; opciones `"A\|B"`): se escribe o se elige una línea con doble clic. `mui_get_text`/`mui_set_text` son el texto, `mui_list_insert`/`mui_list_clear`/`mui_list_count`/`mui_list_get` cambian las líneas, y `mui_on_ack` da su evento con Return y al elegir una línea, ya con el texto nuevo. (Lorraine D14) |
| `mui_help(obj, texto)` | La ayuda que MUI muestra en un globo cuando el puntero se para encima. |
| `mui_window_size(ventana, ancho, alto)` | Tamaño con que se abre la ventana, en tanto por ciento de la pantalla visible, centrada (antes de `mui_window_open`). |
| `mui_window_fullscreen(ventana)` | La ventana ocupa la pantalla entera: sin bordes, sin barra de título ni botones, en 0,0, activa al abrirse (antes de `mui_window_open`). Para vídeo o juegos. |
| `mui_window_own_screen(ventana)` | Lo mismo en una pantalla nueva, con el modo, tamaño y colores de la pública; se cierra al acabar la aplicación. `false` si no pudo abrirla (la ventana queda a pantalla completa en la pública). |
| `mui_width(obj)`, `mui_height(obj)` | Tamaño en pantalla en píxeles (0 antes de abrir la ventana). |
| `mui_set_range(barra, total, visible)` | Tamaño del documento y de lo que cabe. |
| `mui_text(texto)` | Texto. |
| `mui_label(texto)` | Etiqueta de un formulario (alineada a la derecha). |
| `mui_button(texto)` | Botón. |
| `mui_string(inicial, max)` | Campo de texto de hasta `max` caracteres. |
| `mui_checkbox(marcada)` | Casilla. |
| `mui_cycle("Uno|Dos|Tres")` | Lista desplegable de opciones. |
| `mui_slider(min, max, valor)` | Deslizador. |
| `mui_gauge(max)` | Barra de progreso de 0 a `max`. |
| `mui_get_value(obj)`, `mui_set_value(obj, v)` | Valor: casilla 1/0, opción del ciclo (desde 0), nivel del deslizador, progreso. Cambiarlo lanza su `mui_on_change`. |
| `mui_get_text(obj)`, `mui_set_text(obj, texto)` | Texto de un campo, texto, botón o título de ventana. |
| `mui_set_enabled(obj, si)` | Activa o desactiva (en gris). |
| `mui_list()` | Lista de textos con barra de desplazamiento. Su valor es la línea elegida (-1 = ninguna). |
| `mui_list_no_hbar()` | Como `mui_list()`, pero sin la barra horizontal que MUI 5 pone abajo cuando una línea no cabe. |
| `mui_list_add(l, texto)`, `mui_list_insert(l, pos, texto)` | Añade al final o en `pos` (0 = primera). |
| `mui_list_add_lines(l, texto)` | Añade al final cada línea del texto (separadas por saltos de línea) de una vez: para cientos de líneas, mucho más rápido que `mui_list_add` una a una (300 líneas en un A1200: 0,6 s en vez de 10,6 s). |
| `mui_list_remove(l, pos)`, `mui_list_clear(l)` | Borra una línea o todas. |
| `mui_list_count(l)`, `mui_list_get(l, pos)` | Número de líneas y texto de una (`""` fuera de la lista). |
| `mui_list_quiet(l, si)` | Mientras está "quieta" no se redibuja: para añadir muchas líneas. |
| `mui_on_double(l, id)` | Evento con doble clic en una línea. |
| `mui_on_change(obj, id)` | Evento cuando cambia el valor o el texto. |
| `mui_on_ack(campo, id)` | Evento al pulsar Intro en un campo de texto. |
| `mui_window_open(ventana)` | Abre la ventana; falso si no pudo. |
| `mui_window_close(ventana)` | La cierra (sigue existiendo). |
| `mui_window_active(ventana)` | 1 si es la ventana activa: con varias ventanas del mismo `.dashui` (mismos números de evento), dice de cuál viene un evento. |
| `mui_on_press(boton, id)`, `mui_on_close(ventana, id)` | Eventos. |
| `mui_wait_event()`, `mui_poll_event()`, `mui_press(boton)` | Esperar, consultar o lanzar eventos. |
| `mui_timer(ms, id)` | Dentro de `ms` milisegundos, `mui_wait_event` devuelve `id` (una vez; para repetir, volver a llamar; 0 = cancelar). |
| `mui_post_event(id)` | Un evento para el propio programa: `mui_wait_event` da `id` tras los que ya esperaban. |
| `mui_wait_event_signals(mascara)` | Como `mui_wait_event`, pero también vuelve con 0 cuando llega una de esas señales (red...). |
| `mui_signals()` | Qué señales de la máscara despertaron la última espera. |
| `mui_app_end()` | Libera la aplicación, sus ventanas y objetos (también se hace al salir). |

Los objetos dejan de valer después de `mui_app_end()`.

Ejemplo de zona de dibujo con su barra:

```dash
func pinta(x: Int, y: Int, ancho: Int, alto: Int)
    gfx_pen(2)
    gfx_rect(x, y, x + ancho - 1, y + alto - 1)
    gfx_pen(1)
    gfx_text_at(x + 4, y + 12, "Página")
end
...
    mui_hgroup_begin()
        pagina = mui_canvas(320, 200)
        barra = mui_scrollbar(true)
    mui_group_end()
...
mui_canvas_on_draw(pagina, pinta)
mui_set_range(barra, 1000, 200)
```

En un A1200 (68020 a 14 MHz) repintar 320 x 200 cuesta unos 20 ms el fondo y unos 5 ms cada línea de
50 caracteres: una página llena de texto, unos 115 ms. Mejor repintar solo lo que cambia.

### Ventanas hechas con el editor visual (`.dashui`)

Un fichero `.dashui` (JSON, formato en `docs/MUI_EDITOR.md`) describe ventanas MUI. Se importa como un módulo y
cada ventana da un struct con sus objetos con nombre y una función `<Ventana>_create()` que la construye:

```dash
import "ventana.dashui"

Main
    mui_app_begin("Navegador", "NAVEGADOR")
    v = Principal_create()     # v.window, v.url, v.ir...
    mui_window_open(v.window)
    ...
end
```

Los eventos (`"event"`, `"change"`, `"ack"`, `"double"` con su número) se pueden poner en el `.dashui`.
Ejemplo: `examples/mui_navegador_editor.dash` con `examples/mui_navegador.dashui` (la misma ventana que
`mui_navegador.dash`, pero descrita en el `.dashui`). El editor visual está en `editor/vscode/` (extensión de VS Code).

Ejemplo completo: `examples/mui_navegador.dash`, el esqueleto de la ventana del navegador dashweb
(barra de direcciones, historial, página pintada con su barra, estado, progreso con `mui_timer`, menú
y una segunda ventana). Así se ve en un A1200 emulado con AmigaOS 3.1 y MUI 5:

![Ventana del navegador en MUI](img/mui_navegador.png)

[Volver al índice](#tabla-de-contenidos)

---

<a id="21-modulos-e-imports"></a>

## 21. Modulos e Imports

### Importar Modulo

```
import "lib/matematicas.dash"
import "utils/helpers.dash"
```

La ruta se busca, en este orden: junto al fichero que hace el `import`; en la raiz del proyecto (la
primera carpeta de mas arriba que tiene el script `dash` o la carpeta `compiler`); y en el directorio
desde el que se compila. Una ruta absoluta se usa tal cual. Un modulo importado dos veces se lee una.

Dash trae modulos listos en `lib/amiga/`: `audio`, `blitter`, `copper`, `dos`, `doublebuf`, `graphics`,
`iff`, `intuition`, `memory`, `rtg` y `sprites` (`import "lib/amiga/dos.dash"`). Son funciones Dash
sobre los builtins; cada fichero las explica en sus comentarios (en ingles).

### Crear un Modulo

Archivo `lib/matematicas.dash`:
```
func cuadrado(n)
    return n * n
end

func cubo(n)
    return n * n * n
end

func maximo(a, b)
    if a > b
        return a
    end
    return b
end
```

Las funciones cuyo nombre empieza por `_` son privadas del modulo: solo las llama el
propio modulo. Cada modulo tiene las suyas: dos modulos (o el programa y un modulo) pueden
tener una `_ayuda` cada uno sin que choquen.
Lo mismo vale para las constantes, variables globales, structs y enums con `_`: dos modulos
pueden tener cada uno su `_TOPE` o su `_Caja`. Las que coinciden con las de otro modulo o con
las del programa cambian de nombre en el C (`_TOPE_m1_a`); las demas lo conservan.
Fuera de su modulo no se pueden usar de ninguna forma: ni leer un valor de un enum privado
(`_Modo.UNO`) ni poner un struct o enum privado como tipo (`x: _Caja`, `func f(m: _Modo)`).

Las funciones de un modulo no ven las variables globales (`var`) del programa que lo importa: si el
modulo hace `actual = 0` y el programa tiene `var actual`, la del modulo es una variable local suya y la
global no cambia. El programa si ve las globales de sus modulos. Una variable tambien puede llamarse como
una funcion (por ejemplo un `inicio = 0` en un modulo cuando el programa tiene `func inicio()`): dentro de
ese bloque el nombre es la variable.

### Usar el Modulo

```
import "lib/matematicas.dash"

Main
    x = cuadrado(5)         # 25
    y = cubo(3)             # 27
    z = maximo(10, 20)      # 20
    Print z
end
```

### Codigo C: @native y @extern

Este apartado y el siguiente son del camino por C (`./dash --gcc`; `./dash` va por ahí solo cuando ve C en el
programa). El compilador directo no admite C dentro del programa: enlaza C ya compilado con `@link`, `@extern` y
`@export` ([sección 24](#24-dash-20-el-compilador-directo)).

`@native` escribe una funcion en C dentro del programa. Sus parametros y su resultado son los tipos
de Dash (`Int` es `LONG`, `String` es `STRPTR`, `Pointer` es `APTR`):

```
@native func peek(addr: Pointer) -> Int
"""
    return (LONG)*(volatile UBYTE *)addr;
"""
end
```

`@extern("milib.library")` declara una funcion de una libreria que no esta en las cabeceras del NDK:

```
@extern("milib.library")
func MiFuncion(x: Int, y: Int) -> Int
```

**Aviso (68000):** en el C de un `@native`, no pases a una funcion del sistema un argumento que lleve
`*`, `/` o `%` de 32 bits (`SetAPen(rp, a * b)`). En un 68000 GCC lo calcula con una llamada a libgcc
que puede borrar los registros que la macro de la libreria ya habia cargado. Calcula antes el valor en
una variable y pasa la variable. Los builtins de Dash ya lo hacen asi.

Un String que un `@native` guarda o devuelve al sistema queda fuera del control de Dash: se copia y
se libera al salir del programa (ver [Gestion de Memoria](#17-gestion-de-memoria)). Lo mismo un struct
o una lista que recibe: se retiene hasta salir. Si el C solo usa sus argumentos durante la llamada,
`@native(borrow) func f(s: String) ...` se los presta como a una funcion Dash y se liberan como siempre
(si el C quiere quedarse un objeto, lo retiene el mismo con `_dash_retain` y lo suelta con
`_dash_release`).

**Textos de C largos.** Dash recuerda la longitud de los textos largos (64 caracteres o mas) que hace el
mismo, y por eso recorrerlos con `s[i]`, `str_code(s, i)` o `s.length` en un bucle es rapido. Un texto que
viene de C (un puntero que devuelve un `@native`, o que el C de un `@c` pasa a una funcion Dash) no se
recuerda, porque el C puede liberarlo y otro texto ocupar su direccion: cada `s.length` o `str_code` lo mide
entero, y recorrerlo es cuadratico (un texto de 26 KB: segundos). Si un `@native` devuelve un texto largo
que se va a recorrer, que devuelva una copia de Dash: `return _dash_str_dup(texto_de_c, TRUE);` (un temporal
de Dash, que se libera como los demas; el C puede soltar el suyo despues). Asignarlo a una variable
(`t = f()`) tambien lo copia.

### C de fuera: @link, @header y @c

`@link` enlaza con el programa un fuente C, un objeto o una libreria (`.c`, `.o`, `.a`), con la ruta
relativa al fichero `.dash` que lo dice. Su directorio va tambien a gcc con `-I`, para su cabecera.
`@header` pone una linea de C al principio (`#include`, declaraciones). `@c` pone C libre despues de
los prototipos de las funciones Dash: funciones con firma de C (callbacks) que llaman a funciones Dash
por su nombre. Las `@native` pueden llamar a lo que defina un `@c`.

```
@link "lib/externo.c"                  # o "libqjs.a"; si no existe, error al compilar
@header "#include <externo.h>"         # o "#include \"externo.h\""

func doble(x: Int) -> Int
    return x * 2
end

@c
"""
static long cb_doble(long x) { return doble(x); }   /* un callback que llama a Dash */
"""
end

@native func aplicar(x: Int) -> Int
"""
    return ext_aplicar(cb_doble, x);   /* funcion de externo.c */
"""
end
```

Desde C se llama a las funciones publicas (las privadas `_x` de un modulo cambian de nombre). Un String
que devuelve una funcion Dash es temporal: copiarlo si el C lo guarda. El C de una `@native` o de un `@c`
puede usar las funciones del runtime de Dash (`_dash_str_dup(s, TRUE)` da un texto temporal de Dash) y el
programa las incluye. El C de fuera puede usar el stdio de libnix (`printf`). `./dash` y el runner leen los
`@link` del C generado (`/* dash-link: ruta */`).

---

### Tareas de Dash con su propia memoria y canales

Una función de Dash puede correr en otra tarea con textos, listas, diccionarios y structs. Cada tarea tiene su propia
memoria y no comparte nada con las demás: lo que recibe y lo que devuelve viaja copiado. En Linux y Windows las
tareas corren a la vez en varios núcleos; en el Amiga, en el único que hay, pero se escriben igual. En DashOS todavía
solo pueden llevar números y C (como en la sección siguiente). El diseño completo está en `docs/TAREAS_DISEÑO.md`.

```dash
func contar(texto: String) -> {String: Int}
    var cuenta: {String: Int} = {}
    for p in str_split(texto, " ")
        cuenta[p] = cuenta.get(p, 0) + 1
    end
    return cuenta
end

Main
    t = task_start(contar, "la casa la")      # el texto viaja copiado a la tarea
    # aquí el programa sigue con lo suyo
    cuenta = task_result(t)                     # espera, y da una copia del resultado
    Print "la: #{cuenta.get("la", 0)}"
    task_free(t)
end
```

`task_start(f, valor)` da un `Task[R]`, donde `R` es lo que devuelve `f`, y `task_result` tiene ese tipo. El
compilador lo sabe si la tarea está en una variable que recibe `task_start` en la misma función, o en una variable,
parámetro o global declarados `Task[R]` (`var t: Task[Punto] = ...`). Un `Task[R]` también se puede guardar en un
`Int`, como antes.

Viajan los números, `Bool`, `Float`, `Fixed`, los enums, los textos, las listas, los diccionarios y los structs
(con lo que llevan dentro, ciclos incluidos). Un `Double` suelto todavía no: dentro de un struct, sí. Un búfer de
`buffer_alloc` viaja como número: la memoria es la misma, y quien lo manda no debe tocarlo mientras lo usa otra
tarea.

**Lo que no puede hacer una tarea.** El compilador lo comprueba en su función y en lo que llama:

- usar variables globales (las `const`, sí): lo que necesite, que le llegue por su argumento o por un canal;
- abrir ventanas o tener su `EventLoop`: la interfaz es de la tarea principal;
- usar builtins sin revisar para tareas. Se pueden los de textos, matemáticas, `Double`, UTF-8, búferes, zlib,
  ficheros, `image_decode`, `wildcard_match`, las esperas (`time_delay_ms`), las arenas y `cpu_cores()`. La lista
  completa está en `docs/TAREAS_DISEÑO.md`, "T4 por dentro". Los demás dan un error que los nombra.

**Canales.** Para tareas que viven mucho y hablan muchas veces. Cada mensaje lo recibe una sola tarea, así que
varias pueden repartirse el trabajo de un canal:

```dash
func obrero(c: Channel[String]) -> Int
    n = 0
    for texto in c                     # espera cada mensaje; acaba cuando c se cierra y se vacía
        n = n + texto.length
    end
    return n
end

Main
    c = channel(String)
    var obreros: [Int] = []
    for i in (1..cpu_cores())          # una tarea por núcleo (en el Amiga, 1)
        obreros.push(task_start(obrero, c))
    end
    c.send("hola")
    c.close()
    total = 0
    for o in obreros
        total = total + task_result(o)
        task_free(o)
    end
end
```

| Qué | Hace |
|--|--|
| `channel(T)` | Un canal nuevo de `T`, sin tope. Su tipo es `Channel[T]`. |
| `channel(T, n)` | Con sitio para `n` mensajes: `send` espera si está lleno. |
| `c.send(v)` | Copia `v` al canal. `false` si está cerrado. |
| `c.receive()` | Espera un mensaje. Cerrado y vacío: el valor cero (`0`, `""`, `nil`). |
| `c.try_receive()` | Como `receive`, sin esperar. |
| `c.pending()` | Cuántos mensajes esperan. |
| `c.close()`, `c.closed()` | Cerrar el canal (lo que tiene se puede recibir aún) y saber si lo está. |
| `for m in c` | Recibe hasta que el canal esté cerrado y vacío. |
| `c.signal()` | Su señal, para `mui_wait_event_signals` (después, `try_receive`). |

Un canal se puede guardar en un struct, pasar a una tarea y devolver de una función: no se copia, es el mismo para
todos. Al acabar el programa, los canales se cierran (lo que espera en uno se despierta) y después se espera a las
tareas.

**En una ventana.** La tarea principal no se queda parada en `receive`: `On Message c` la despierta cuando llega algo.

```dash
EventLoop
    On Message c
        while c.pending() > 0
            Print c.receive()
        end
    end
    On Close
        Stop
    end
end
```

Por el directo (`./dash` sin `--gcc`), hasta 4 `On Message` en un `EventLoop`.

---

### C en otro proceso: task_start

Una funcion `@native` que tarda (decodificar una imagen, por ejemplo) puede ir en otro proceso de
AmigaOS mientras el programa sigue con lo suyo (su bucle de MUI):

```dash
@native func decodificar(datos: Int) -> Int
"""
    /* C: puede usar malloc/free (los de libnix toman un semaforo) */
    return 0;
"""
end

t = task_start(decodificar, buffer)        # el proceso, o 0 si no pudo crearse
if task_done(t)                            # true cuando la funcion ha vuelto (no espera)
    r = task_result(t)                     # lo que devolvio (espera si aun no ha vuelto)
    task_free(t)                           # olvidarla (espera si aun corre)
end
t2 = task_start_with(decodificar, buffer, 65536, -1)   # pila en bytes (0: 128 KB) y prioridad
task_set_priority(t2, 0)               # otra prioridad en marcha: a -1 no corre mientras otro programa calcula a 0
ev = mui_wait_event_signals(task_signal())  # despierta cuando acaba una (0 si no quedan señales)
```

Con una función de C, en el otro proceso no se usan textos, listas ni `Print` de Dash (una función de Dash
lleva su propia memoria: la sección anterior). La funcion recibe un `Int` (un numero o una direccion) y
devuelve otro. `task_start` usa 128 KB de pila y la prioridad del programa; con prioridad `-1`
solo avanza cuando el programa espera (por ejemplo en `mui_wait_event`), y la ventana responde
antes. Al acabar, el programa espera a las tareas que sigan en marcha.

Para avisar al programa sin acabar (por ejemplo, que ha dejado datos), el C de la tarea llama a
`_dash_task_wake()`: el programa recibe la señal de `task_signal()`. Lo que se pasen, detrás de un
`SignalSemaphore` de exec (`InitSemaphore`, `ObtainSemaphore`, `ReleaseSemaphore`).

**La red desde una tarea.** En AmigaOS cada proceso abre su propia `bsdsocket.library`, así que la red
es de un proceso cada vez: del que la usa primero (el programa o una tarea), hasta que su tarea acaba (o el
programa termina). Desde otro, las funciones de red dan -1 y `net_error()` dice "la red es de otra
tarea". La tarea que es dueña tiene sus búsquedas de nombres, su caché de nombres y de sesiones TLS y su
AmiSSL, y al acabar los cierra en su propio proceso; después, otro puede tomar la red.

En el C de la tarea valen las funciones de red que no usan textos de Dash: `_dash_net_connect`,
`_dash_net_connect_start`, `_dash_net_connect_poll`, `_dash_net_connect_stage`,
`_dash_net_send_buffer`, `_dash_net_recv_buffer`, `_dash_net_select` (`net_wait`), `_dash_net_close`,
`_dash_net_error`, `_dash_net_signal`, `_dash_net_listen`, `_dash_net_accept`, `_dash_net_port`,
`_dash_net_udp_open`, `_dash_net_udp_send_buffer`, `_dash_net_udp_recv_buffer`, `_dash_tls_connect`,
`_dash_tls_connect_start`, `_dash_tls_connect_poll`, `_dash_tls_send_buffer`, `_dash_tls_recv_buffer`,
`_dash_tls_close` y `_dash_tls_resumed` (las de los builtins del mismo nombre). No: `net_recv`,
`net_send`, `net_resolve`, `net_peer`, `net_udp_recv`, `net_udp_from`, `tls_recv` ni `tls_send`, que
crean o leen textos de Dash. `_dash_net_signal()` en la tarea da una señal de la tarea, para dormir con
`Wait` hasta que una conexión tenga algo.

### Ctrl-C para un programa que da vueltas

Desde Dash 2.11, Ctrl-C para cualquier programa que esté en un bucle: `Break` en la Shell, el botón Parar de Forja
o el final del depurador. Cada vuelta de un `while` que puede no acabar, o de un bucle que llama a algo (una función,
`Print`, `time_delay`...), mira si llegó; un `for` o un `while` que cuenta (`while i < n` con `i = i + 1`) sin
llamadas acaban solos enseguida y no lo miran. Si llegó, el programa escribe
`***Break` y acaba con código 5, con la limpieza de siempre (ventanas, ficheros, memoria). Así un bucle sin fin se
puede parar sin reiniciar el Amiga.

Un programa que atiende Ctrl-C él mismo no lo recibe en sus bucles: el que llama a `break_check`,
`single_instance`, `mui_wait_event` o `mui_wait_event_signals`, o a algún `cx_` de las commodities. Así acaba a su
manera (por ejemplo, guardando antes lo que tenga). Con `DASH_NO_BREAK=1` al compilar, tampoco.

Casi no cuesta nada. Con `./dash`, cada bucle lleva una instrucción vacía (`nop`) que Ctrl-C cambia por un salto al
final; hasta entonces, el `while` más apretado sin llamadas tarda un 16 % más en un A1200 y un 8 % más en un A500. Con
`./dash --gcc` cada vuelta mira un byte: en ese mismo bucle, un 60 % más. Al lado de una llamada no se nota. Las
tareas de `task_start` también acaban su función en la vuelta siguiente: si no, el programa las esperaría para siempre
al salir. Un programa que espera a su ventana (sin dar vueltas) no lo ve hasta que le llega un mensaje: se para
cerrando su ventana.

### Un programa sin ventana que se puede parar: break_check y single_instance

```dash
Main
    if not single_instance("Trasfondo")
        Print "Ya estaba en marcha: se para"    # la otra copia recibe Ctrl-C
    else
        while not break_check()                 # Ctrl-C ("Break" en la Shell, o lanzarlo otra vez)
            time_delay(50)
        end
    end
end
```

`break_check()` dice si llegó Ctrl-C y lo borra. `single_instance(nombre)` deja una sola copia del programa en
marcha: con un puerto público con ese nombre. Si ya existe, manda Ctrl-C a la copia que lo tiene y da `false`
(esta debe acabar); si no, lo crea y da `true`. El puerto se quita al acabar el programa. Así, lanzar otra vez un
programa sin ventana desde el Workbench lo cierra.

### Una commodity: tooltype y cx_*

Un programa sin ventana puede ser una commodity: sale en Exchange, que le manda órdenes (Mostrar, Ocultar,
Desactivar, Activar, Eliminar), y puede tener una tecla rápida.

```dash
const CX_OCULTAR = 1
const CX_MOSTRAR = 2
const CX_DESACTIVAR = 3
const CX_ACTIVAR = 4
const CX_ELIMINAR = 5
const CX_TECLA = 6

Main
    if single_instance("Trasfondo")
        prioridad = Int(tooltype("CX_PRIORITY", "0"))
        cx_broker("Trasfondo", "Trasfondo 0.2", "La CPU en el fondo del Workbench", prioridad)
        tecla = tooltype("CX_POPKEY", "")
        if tecla != "" and not cx_hotkey(tecla)
            Print "CX_POPKEY no vale: " + tecla
        end
        while true
            orden = cx_wait(1000)           # una orden, Ctrl-C (-1) o pasa el segundo (0)
            if orden == -1 or orden == CX_ELIMINAR
                break
            end
            # CX_OCULTAR, CX_MOSTRAR, CX_TECLA... y cada segundo, pintar
        end
    end
end
```

- `tooltype(nombre, defecto)`: desde la Shell, el argumento `NOMBRE=valor` (`CX_POPKEY="ctrl alt t"`; el nombre en
  mayúsculas o minúsculas); si no está, o desde el Workbench, el tooltype del icono de proyecto con el que se abrió (uno
  de WBStartup, por ejemplo) y, si no está ahí, el del icono del programa; si tampoco, el
  defecto.
- `cx_broker(nombre, título, descripción, prioridad)`: la commodity en Exchange, con Mostrar y Ocultar, activada
  (nombre hasta 23 letras; título y descripción hasta 39). `false` sin `commodities.library` o si ya hay una con ese
  nombre. Una segunda llamada pone otra en su lugar.
- `cx_hotkey(descripción)`: la tecla rápida (`"ctrl alt t"`); `false` si la descripción no vale. `""` la quita.
- `cx_command()`: la siguiente orden: 0 ninguna, 1 ocultar, 2 mostrar, 3 desactivar, 4 activar, 5 eliminar,
  6 la tecla rápida. Desactivar y activar apagan y encienden la commodity (Exchange lo enseña, y la tecla no hace
  nada mientras está desactivada).
- `cx_wait(ms)`: espera sin gastar CPU a que llegue una orden (la da, como `cx_command`), Ctrl-C (-1, y lo borra,
  como `break_check`), cambie un fichero vigilado con `file_notify` (7) o pasen `ms` milisegundos (0).

Al acabar el programa, la commodity y su tecla se quitan solas. Lanzar otra vez el programa lo sigue parando con
`single_instance`, que va antes.

### Discos, red y WiFi para un medidor

Cada lectura se hace de nuevo, así que un volumen que se va, una red que se cae o una pila que se para se notan en
la siguiente. Solo el driver al que preguntan `wifi_read_device` y `net_driver_read` se queda abierto entre una
lectura y otra (ver abajo). Ninguna espera más de su tiempo.

```dash
n = disks_read(500)                  # cada volumen montado, esperando 500 ms como mucho
for i in (0..n - 1)
    if disk_kb(i) >= 0
        Print disk_name(i) + ": #{disk_free_kb(i)} KB libres de #{disk_kb(i)}"
    else
        Print disk_name(i) + ": sin respuesta"
    end
end

m = net_ifs_read()                   # -1: no hay Roadshow
for i in (0..m - 1)
    Print net_if_name(i) + " #{net_if_up(i)} #{net_if_bytes_in(i)} #{net_if_bytes_out(i)}"
end

if wifi_read("wlan0", 500) == 0      # el nombre del interfaz en Roadshow
    Print "señal: #{wifi_signal()} dBm, ruido: #{wifi_noise()} dBm"
end

# con cualquier pila (Roadshow, MiamiDx, AmiTCP...): preguntando al driver
d = net_drivers_read()               # los drivers de DEVS:Networks/ en uso
for i in (0..d - 1)
    driver = net_driver_name(i)      # "wifipi.device"
    if wifi_read_device(driver, 0, 500) == 0
        Print driver + ": #{wifi_signal()} dBm"
    end
    if net_driver_read(driver, 0, 500) == 0
        Print "paquetes: #{net_driver_packets_in()} #{net_driver_packets_out()}"
    end
end
```

- `disks_read(ms)`: lee los volúmenes montados (con disco dentro) y da cuántos hay. Pregunta a todos a la vez
  (`ACTION_DISK_INFO`) y espera `ms` milisegundos como mucho. Nunca pide un disco.
- `disk_name(i)`, `disk_kb(i)`, `disk_free_kb(i)`: el nombre (sin los dos puntos), el tamaño y lo libre en KB, como
  los da `Info`. -1 si ese volumen no contestó a tiempo. Un volumen que no contesta no se vuelve a preguntar hasta
  que conteste; mientras tanto da -1 enseguida.
- `net_ifs_read()`: lee los interfaces de red de Roadshow (también `lo0`) y da cuántos hay. -1 sin pila TCP/IP o
  con una que no lo dice (AmiTCP, Miami, la del emulador); ese -1 se recuerda un minuto (no se abre
  `bsdsocket.library` cada segundo para nada). Solo usa una `bsdsocket.library` que ya esté en memoria: no la
  carga de `LIBS:` (eso arrancaría una pila, o estorbaría a una que arranca: CaffeineOS la saca de memoria para
  poner la de Miami).
- `net_if_name(i)`, `net_if_up(i)`: el nombre y si está conectado.
- `net_if_bytes_in(i)`, `net_if_bytes_out(i)`: los bytes recibidos y enviados. La resta de dos lecturas da los
  bytes de entre medias, aunque pase de 2 GB. Para la velocidad: la resta entre el tiempo que pasó.
- `wifi_read(interfaz, ms)`: pide la señal al driver SANA-II del interfaz (`S2_GETSIGNALQUALITY`, la extensión
  inalámbrica de `prism2.device` y otros) y espera `ms` como mucho. Da 0 si la leyó, 1 si no contestó a tiempo (se
  aborta), 2 si el driver no la da, 3 si no hay ese interfaz, 4 si el driver da error (desconectado), 5 si la pila
  tiene el driver solo para ella y -1 sin Roadshow. Si un driver se queda la petición después de abortarla,
  no se le pregunta más hasta que la devuelva.
- `net_drivers_read()`, `net_driver_name(i)`: los drivers de red (SANA-II) en uso, con cualquier pila: los de
  `DEVS:Networks/` que alguien tiene abiertos. No hace falta `bsdsocket.library`. El cajón se lee una vez por
  minuto; la lista de dispositivos abiertos, en cada lectura.
- `wifi_read_device(driver, unidad, ms)`: como `wifi_read`, pero preguntando a ese driver directamente (la unidad
  casi siempre es 0). Solo pregunta a un driver que ya está en uso: no carga ninguno, porque eso pondría en marcha
  su tarjeta. Con un driver que nadie usa da 3. Entre pregunta y pregunta el driver se queda abierto (hasta cuatro
  drivers y unidades), para no abrirlo y cerrarlo cada segundo; cuando solo lo tiene abierto el programa (su pila
  lo soltó), se cierra y da 3.
- `net_driver_read(driver, unidad, ms)`, `net_driver_packets_in()`, `net_driver_packets_out()`: los paquetes
  recibidos y enviados por el driver, con los mismos códigos. Si el driver cuenta bytes por tipo de paquete
  (`S2_TRACKTYPE` y `S2_GETTYPESTATS` de IPv4, IPv6 y ARP), `net_driver_has_bytes()` es `true` y
  `net_driver_bytes_in()` y `net_driver_bytes_out()` los dan (los 32 bits bajos, como `net_if_bytes_in`). No todos
  los cuentan: `wifipi.device`, no. Al acabar se dejan de seguir los tipos que se empezaron a seguir.
- `wifi_signal()`, `wifi_noise()`: la señal y el ruido de la última lectura buena, en dBm (-30 muy buena, -90 muy
  mala).
- `pistorm_temperature()`: la temperatura de la Raspberry Pi de una PiStorm (Emu68), en décimas de grado (523 =
  52,3 °C). La da el firmware de la Pi, a través del `mailbox.resource` de Emu68, como EmuControl. -1 sin Emu68. Un
  Amiga sin PiStorm no tiene sensor de temperatura.

De los drivers SANA-II solo se leen estos contadores y la señal: no hay funciones para enviar ni recibir tramas en
crudo.

### Una curva para cada ratón: mouse_curve y usb_hid_*

Cada ratón con su aceleración: el del Amiga y cada ratón o trackpad USB (Poseidon). Un movimiento de un ratón
USB llega a `input.device` desde la tarea de `hid.class` de ese ratón (`hid.class<emisor>`); el número de esa
tarea es su **emisor**. El emisor 0 es el ratón Amiga (y cualquier movimiento que no venga de un ratón USB).

```dash
mouse_prefs_set(1, false)            # el sistema: velocidad 1, sin aceleración (vuelven solas al acabar)
mouse_curve(0, [100, 100, 150, 200]) # el ratón Amiga: igual hasta 2, después más rápido
n = usb_hid_read()                   # -1: no hay Poseidon
for i in (0..n - 1)
    if usb_hid_kind(i) != 2          # no los teclados
        Print usb_hid_name(i) + " de " + usb_hid_maker(i)
        mouse_curve(usb_hid_emitter(i), [50, 80, 120, 200])
    end
end
```

- `usb_hid_read()`: lee los dispositivos USB que maneja `hid.class` (`poseidon.library` 4): cuántos hay, o -1 sin
  Poseidon. Un ratón y un teclado en el mismo aparato salen como dos, cada uno con su emisor.
- `usb_hid_name(i)`, `usb_hid_maker(i)`, `usb_hid_vendor(i)`, `usb_hid_product(i)`: producto, fabricante e IDs.
- `usb_hid_kind(i)`: 1 ratón, 2 teclado, 0 otro (muchos trackpads dan 0).
- `usb_hid_emitter(i)`: su emisor, para `mouse_curve`.
- `mouse_curve(emisor, factores)`: la curva de ese emisor, en centésimas (100 = como llega). La entrada i vale para
  un movimiento de i unidades (el eje más largo) y la última de ahí en adelante; hasta 32. `[]` la quita. La parte
  fraccionaria se guarda para el siguiente movimiento: con factores menores que 100, el movimiento lento no se
  pierde. Se puede cambiar en cualquier momento. `false` si `input.device` no abre o ya hay 16 emisores.
- `mouse_curve_events(emisor)`: cuántos movimientos ha pasado por su curva.
- `mouse_curves_off()`: quita las curvas de `input.device` (también al acabar el programa); otra `mouse_curve`
  las vuelve a poner.
- `mouse_prefs_ticks()`, `mouse_prefs_accel()`, `mouse_prefs_set(ticks, accel)`: la velocidad (1 la más rápida,
  2, 4) y la aceleración de Preferencias de entrada. Las de antes vuelven solas al acabar el programa.

Cómo funciona: los ratones USB, con un parche en `BeginIO` de `input.device` que escala una copia del evento
(la memoria de `hid.class` no se toca); el ratón Amiga, con un input handler por encima de Intuition. Rueda,
botones y posiciones absolutas no se tocan. Al quitarlo, si otro programa ha parcheado `BeginIO` encima, queda
un trozo de 8 bytes que pasa todo sin tocar y no se libera nunca (`mouse_patch_left()` dice cuántos).

### Vigilar un fichero: file_notify

En vez de leer un fichero cada poco por si ha cambiado (los ajustes en `ENV:` que escribe un programa de
preferencias), el sistema avisa cuando cambia:

```dash
ajustes = file_notify("ENV:MiPrograma.prefs")      # también si aún no existe; 0 si no se puede
while true
    orden = cx_wait(1000)                           # 7: cambió un fichero vigilado
    if orden == 7 and file_changed(ajustes)
        leer_ajustes()
    end
end
```

- `file_notify(ruta)`: vigila ese fichero (hasta 8): da su número, o 0. `file_changed(n)`: si cambió desde la
  última vez que se preguntó. `file_notify_end(n)`: deja de vigilarlo (al acabar el programa, todos).
- `cx_wait` despierta con 7 cuando cambia uno; para `mui_wait_event_signals`, `file_notify_signal()`.

### Lanzar programas: run_program y program_relaunch

- `run_program(orden)`: lanza una línea de órdenes (`"SYS:Prefs/Font"`, con comillas si la ruta tiene espacios) en
  otro proceso, sin esperarla, con la entrada y la salida a `NIL:`. `false` si no pudo arrancar. La orden busca en
  el path del programa o, si arrancó desde el Workbench (que no da path), en el del Workbench. `run_command` igual.
- `program_relaunch()`: al acabar el programa, lo vuelve a lanzar, después de todo lo demás del final (también el
  puerto de `single_instance`, así que la copia nueva no encuentra a la vieja) y como arrancó: desde el Workbench
  con `OpenWorkbenchObject` (3.5 o posterior: lee los tooltypes de su icono) o desde una Shell con los mismos
  argumentos. Sirve para actualizarse: cambiar el ejecutable, `program_relaunch()` y acabar.
- `wb_let_close()`: para un programa que siempre tiene una ventana en el Workbench (un dock, una barra). Cuando otro
  programa va a cerrar esa pantalla (VisualPrefs, Plumage), este recibe un Ctrl-C, acaba como siempre y, cuando la
  pantalla vuelve a estar abierta, empieza otra vez. Necesita `screennotify.library`; sin ella da `false` (lo contó
  Oskis R.P).

### Simular teclado y ratón: input_*

Para probar un programa desde otro en el emulador (escribir, pulsar teclas, hacer clic, arrastrar) y sacar
capturas. Mandan sucesos por `input.device`, como un usuario, a la ventana activa; las posiciones son desde la
esquina de esa ventana. Entre suceso y suceso esperan un tic (20 ms).

| Funcion | Que hace |
|---|---|
| `input_key(codigo, calificadores)` | Pulsa y suelta una tecla cruda (`0x44` Intro, `0x45` Esc, `0x41` Retroceso, `0x4C`-`0x4F` flechas arriba, abajo, derecha, izquierda) con 1 Shift, 2 Ctrl, 4 Alt, 8 Amiga (sumados) pulsadas alrededor; Amiga es la derecha, la de los atajos de menu |
| `input_text(texto)` | Teclea un texto con el keymap del teclado (`"=SUM(A1:A3)"`); lo que el keymap no sabe escribir se salta |
| `input_move(x, y)` | Lleva el puntero alli |
| `input_button(boton, pulsado)` | Pulsa (`true`) o suelta un boton del raton donde este el puntero: 1 izquierdo, 2 derecho (menus, un menu contextual), 3 central |
| `input_click(x, y, calificadores)` | Clic con el boton izquierdo (Amiga + clic se lo queda el sistema) |
| `input_drag(x1, y1, x2, y2)` | Pulsa en (x1, y1), va a (x2, y2) con el boton pulsado y suelta |
| `input_active_title()` | El titulo de la ventana activa (`""` si no hay): para esperar a la del programa |

```
run_program("Calc hoja.ods")
while input_active_title() != "Calc - hoja.ods"
    time_delay_ms(50)
end
input_move(100, 60)              # un lienzo MUI toma las teclas con el puntero encima
input_text("1.234,5")
input_key(0x44, 0)               # Intro
input_key(0x4E, 1)               # Mayusculas + derecha
```

### Portapapeles: clip_*

Copiar y pegar con `clipboard.device` (en `DEVS:` del Workbench; sin él, escribir da `false` y leer, `""`). El texto
va a la unidad 0 como IFF FTXT con un trozo CHRS en Latin-1, que es lo que leen los demás programas del Amiga; Dash lo
da y lo toma en UTF-8. Lo que no cabe en Latin-1 se cambia como en `utf8_to_latin1` (`€` pasa a `EUR`).

Los datos propios de un programa (las celdas de una hoja con sus fórmulas) van como un FORM con un tipo propio en otra
unidad (1 a 255), escrito justo después del texto. El bloque guarda una huella del texto de la unidad 0: si otro
programa copia algo después, el bloque ya no vale y se lee como si no hubiera. Así el programa pega sus celdas si lo
último copiado es suyo, y el texto si no.

| Funcion | Que hace |
|---|---|
| `clip_write_text(texto)` | Copia un texto UTF-8; `false` si no se puede |
| `clip_read_text()` | El texto copiado, en UTF-8 (todos sus trozos CHRS); `""` si no hay o no es texto |
| `clip_write_block(unidad, tipo, buf, n)` | Copia `n` bytes de un búfer como FORM de `tipo` (4 letras, `"LCLC"`) en esa unidad |
| `clip_block_size(unidad, tipo)` | Los bytes del bloque, `-1` si no hay o ya no vale |
| `clip_read_block(unidad, tipo, dest, max)` | Lo copia en `dest`: sus bytes, `-1` si no hay o ya no vale, `-2` si no cabe en `max` |

```
clip_write_text("10\t20\n")              # lo que pegan los demás
clip_write_block(1, "LCLC", celdas, n)    # lo que pega Calc
...
n = clip_block_size(1, "LCLC")
if n >= 0
    buf = buffer_alloc(n)
    clip_read_block(1, "LCLC", buf, n)
else
    texto = clip_read_text()
end
```

### La fecha y la hora: clock_* y date_text

```dash
clock_read()                                   # toma la fecha y la hora del reloj del sistema
Print "#{clock_day()}/#{clock_month()}/#{clock_year()} #{clock_hour()}:#{clock_minute()}"
Print date_text("%A %d-%b-%Y %H:%M")           # "Saturday 24-Oct-2026 18:05", en el idioma del sistema
```

- `clock_read()`: toma la fecha y la hora; `clock_year()`, `clock_month()` (1 a 12), `clock_day()`,
  `clock_weekday()` (0 domingo, 1 lunes ... 6 sabado), `clock_hour()`, `clock_minute()` y `clock_second()` dan
  sus partes (las de la ultima `clock_read`, todas del mismo momento). Sin bibliotecas.
- `date_text(formato)`: la fecha y la hora de ahora con `FormatDate` de `locale.library`, en el idioma y el pais
  del sistema. Codigos: `%A`/`%a` dia de la semana (largo o corto), `%B`/`%b` mes, `%d` dia, `%m` mes en numero,
  `%Y`/`%y` año, `%H` hora, `%I` hora de 12, `%p` AM/PM, `%M` minuto, `%S` segundo, `%w` dia de la semana en
  numero, `%%`; `locale.library` tiene mas (`%x`, `%X`, `%c`: la fecha y la hora como las escribe ese pais). Sin
  `locale.library` (un 3.0 sin ella), los de la lista, en ingles.
- `locale_decimal_point()`, `locale_group_separator()` y `locale_date_order()`: como escribe los numeros y las
  fechas el pais del usuario. El separador de los decimales y el de los miles (en ingles `"."` y `","`, tambien sin
  `locale.library`) y el orden de dia, mes y año en la fecha corta: `"DMY"`, `"MDY"` o `"YMD"`. Ojo: el
  `españa.country` de Workbench 3.1 y 3.2 trae `"'"` para los decimales y `","` para los miles.
- `str_compare_locale(a, b, sin_mayusculas)`: compara dos textos UTF-8 en el orden del idioma del usuario
  (`StrnCmp` de `locale.library`): `-1` si `a` va antes, `0` si son iguales, `1` si va después. Los acentos y las
  mayúsculas solo cuentan después de las letras (`"árbol"` antes que `"barco"`, `"apple"` antes que `"Banana"`), y con
  `sin_mayusculas` a `true` no cuentan. Lo que no cabe en Latin-1 se compara como en `utf8_to_latin1` (`€` como `EUR`).
  Sirve para ordenar filas: `l.sort(f)` con `f(a, b) -> Int` que la devuelva. Sin `locale.library`, por los bytes.

### Traducciones: tr y @catalog

Los textos que ve el usuario pueden salir de un catálogo de `locale.library`, en su idioma. El programa lleva
sus textos en su propio idioma, y cada uno con un número:

```dash
@catalog "Tachyon.catalog" 1 "español"   # el catálogo, su versión (0: cualquiera) y el idioma de los textos

const MSG_SALIR = 3

Main
    Print tr(1, "Hola")                   # "Hello" con el catálogo inglés; "Hola" sin catálogo
    Print tr(MSG_SALIR, "Salir")
end
```

- `@catalog "X.catalog" versión "idioma"` (al nivel de las funciones; el idioma es opcional, por omisión
  `english`): el catálogo se abre con el primer `tr` (también el de una global) desde `PROGDIR:Catalogs/<idioma>/` o
  `LOCALE:Catalogs/<idioma>/`, en los idiomas que el usuario eligió en Preferencias. Para el idioma de los textos del
  programa no se busca catálogo. Si no hay catálogo en ninguno de los idiomas del usuario ni está entre ellos el del
  programa, se usa el inglés (`Catalogs/english/`), si lo hay. Se cierra solo al acabar. Con versión distinta de 0, solo vale un catálogo de esa
  versión.
- `tr(número, "texto")`: el texto de ese número en el catálogo; el del programa si no hay catálogo, no tiene ese
  número o no hay `locale.library`. Sin `@catalog`, siempre el del programa.
- `catalog_open("X.catalog", versión)`: abre otro catálogo en lugar del que había (`false` si no hay: `tr` da los
  textos del programa). `catalog_language()`: el idioma del catálogo en uso, `""` sin ninguno.
- El catálogo se lee de su fichero cada vez que se abre, no con `OpenCatalog`. `locale.library` guarda los catálogos
  que carga y da el mismo mientras alguien lo tenga abierto: un programa que se actualiza con un catálogo nuevo
  seguía con los textos viejos hasta reiniciar. Así, un `catalog_open` tras escribir el fichero nuevo, o el programa
  nuevo al arrancar, ya tienen los textos nuevos.
- En un `.dashui`, `"tr": N` en un objeto, ventana o menú (ver `docs/MUI_EDITOR.md`).

Los catálogos se hacen con `tools/catalogo.py`, sin FlexCat:

```bash
python3 tools/catalogo.py cd tachyon.dash -o Tachyon.cd       # los textos (y los de sus .dashui e imports)
python3 tools/catalogo.py ct Tachyon.cd --language english --name Tachyon.catalog --version 1.0 \
        [--update english.ct] -o english.ct                    # para traducir (--update guarda lo traducido)
python3 tools/catalogo.py catalog english.ct                   # -> Catalogs/english/Tachyon.catalog
```

En el `.ct`, debajo de cada `MSG_<número>` va la traducción (vacía: queda el texto del programa) y, como
comentario, el original. Vale lo mismo que en un texto de Dash: `\n`, `\t`, `\"`, `\e`. El catálogo sale en
Latin-1, como los textos del programa. La versión del `.ct` (`1.0`) debe coincidir con la de `@catalog` (`1`).

### Sin requesters de DOS: dos_requesters

```dash
dos_requesters(false)            # sin "Inserte el volumen" ni errores de disco
h = file_open("NOEXISTE:x", 1005)    # da 0 enseguida, sin esperar un clic
dos_requesters(true)             # como estaban
```

Apagados, una llamada que pondria un requester (un volumen que no esta, un disco con errores) falla y ya. Al
acabar el programa vuelven solos. Sirve a un programa que abre rutas que no elige el usuario, como un navegador.

### Base64 a un fichero: base64_to_file

`base64_to_file(texto, fichero)` escribe en el fichero los bytes del texto en base64 (por ejemplo, el de una
direccion `data:...;base64,`). Se salta espacios y saltos de linea, y el relleno `=` puede estar o no. Da los bytes
escritos, o -1 si el texto no es base64 (entonces no escribe nada) o el fichero no se puede escribir.

### CPU de cada tarea: cpu_sample

```dash
if cpu_start()                         # false sin EClock o antes de OS 2.04
    while true
        time_delay(50)                 # un segundo
        n = cpu_sample()               # las tareas, de la que mas CPU tomo a la que menos
        Print "en uso #{cpu_total() / 10} %"
        for i in (0..n - 1)
            Print "#{cpu_task_load(i)} por mil  #{cpu_task_name(i)}"
        end
    end
end
```

Cuenta la CPU exacta de cada tarea con los ganchos de cambio de tarea de exec y el reloj EClock, como
PM de Michael Sinz. Cada muestra da lo de cada tarea desde la anterior, en tantos por mil; lo que no
se cuenta es tiempo libre. De un proceso de Shell, el nombre es el de su orden. Cada muestra engancha
las tareas nuevas y olvida las que acabaron. Una tarea que ya tiene esos ganchos de otro programa no se
toca ni se cuenta. La cuenta de una tarea incluye las interrupciones que llegan mientras tiene la CPU.
`cpu_stop()` quita los ganchos; al acabar el programa se quitan solos (tambien si el C llama a `exit`).

### Dibujar en el fondo del Workbench: desktop_canvas

```dash
func panel(x, y, w, h)
    gfx_pen(1)
    gfx_text_at(x + 4, y + 12, "CPU #{cpu_total() / 10} %")
end

Main
    c = desktop_canvas(-1, 4, 300, 90)    # arriba a la derecha (-1: pegado al borde)
    if c != 0
        desktop_canvas_on_draw(c, panel)
        desktop_canvas_update(c)           # todo
        while true
            time_delay(50)
            desktop_canvas_update_area(c, 0, 0, 120, 20)   # solo donde va la cifra
        end
    end
end
```

Una zona del escritorio del Workbench (debajo de la barra de la pantalla), detras de los iconos y sin recibir
clics. Funciona con el Workbench en modo backdrop (iconos en el escritorio) o sin el (el fondo de la
pantalla, donde no hay ventanas), y si se cambia de modo con el programa en marcha (menu Workbench >
Backdrop); también con otro programa como escritorio (Directory Opus 5, Scalos: su ventana de fondo, la que
ocupa toda la pantalla y está más al frente); en pantallas planares y RTG (8 bits con paleta, 16, 24 y 32). Las coordenadas son las del
escritorio; negativas, desde el borde derecho o inferior. Da 0 si no puede (sin pantalla Workbench, sin
memoria, o en RTG de 16 bits o mas sin Picasso96 ni CyberGraphX).

La funcion de dibujo pinta con `gfx_` en un mapa de bits aparte que ya tiene debajo el fondo de pantalla:
lo que no se pinta deja ver el fondo. `desktop_canvas_update` la llama y pasa a la pantalla solo las filas
que cambiaron. `desktop_canvas_update_area(c, x, y, w, h)` hace lo mismo solo en esa parte: el dibujo se
recorta a ella y solo ella se compara; lo que cambie fuera no sale hasta otra actualizacion que lo cubra.
Si una ventana tapa la zona y se va, la zona se repinta sola con lo ultimo dibujado. Cada vez que el escritorio
repinta la zona, el lienzo toma otra vez el fondo que acaba de pintarse: si el Workbench pone su patron despues
(arrancado desde WBStartup), la siguiente actualizacion ya lo tiene debajo. Tambien
`desktop_canvas_update_area`: esa vez dibuja ademas donde el escritorio repinto, aunque quede fuera de su parte.

**Velos que no cuestan cada vez.** Un panel semitransparente sobre el fondo de pantalla mezclaba su velo
(`gfx_blend_rect` de todo el lienzo) en cada dibujo: en RTG era la mitad del tiempo de Trasfondo.
`desktop_canvas_veil(c, rgb, alpha)` mezcla el fondo de debajo con ese color una vez, y otra vez solo donde el
escritorio lo repinta; el dibujo empieza ya sobre el fondo con velo. `desktop_canvas_veil_rect(c, x, y, w, h,
rgb, alpha)` anade otro velo solo en un rectangulo que siempre esta (hasta 16; `desktop_canvas_veil` los quita,
asi que va primero). Con alpha 255 el fondo queda tapado por ese color: un fondo opaco que tampoco se pinta cada
vez. Se ven desde la siguiente `desktop_canvas_update`.

**Dibujar solo lo que se ve.** Dentro de la funcion de dibujo, `desktop_canvas_drawing(x, y, w, h)` dice si ese
rectangulo cae en la parte que se dibuja (todo el lienzo, o el area de `desktop_canvas_update_area` con lo que el
escritorio repinto): lo demas se puede saltar, porque no saldria.

En modo backdrop los iconos no se tocan (no parpadean): un pixel es de icono si no es el fondo de
pantalla ni lo que dejo el lienzo, o si ya lo era la vez anterior. La siguiente actualizacion arregla los
recuadros que el Workbench limpia al redibujar sus iconos. Limite: un pixel de un icono del color del
fondo de pantalla en ese punto, o que el Workbench pinta con el color que el lienzo tiene ahi, se toma por
fondo y el lienzo lo pinta encima.

Al liberar (`desktop_canvas_free`, o al acabar el programa) la zona vuelve a ser la del Workbench: se
repinta una vez, y los iconos de debajo parpadean entonces.

Varios programas pueden tener lienzos a la vez (Trasfondo y otro), en zonas distintas del escritorio, y acabar en
cualquier orden. Hasta Dash 2.5.0 el segundo colgaba la pantalla: los dos programas
tienen que estar compilados con una versión posterior.

Coste medido en FS-UAE con un lienzo de 300x90 a 4 colores con iconos debajo:

| Maquina | Cambia casi todo | Cambia una cifra | `update_area` de 120x20 |
|---------|------------------|------------------|--------------------------|
| A1200 (planar) | 37 ms | 22 ms | 13 ms |
| 68040 con JIT, RTG 16 bits | 6 ms | 5 ms | 0,6 ms |

En el A1200 lo que mas cuesta es comparar el dibujo con el anterior (memoria Chip); `update_area` se lo
ahorra. En RTG, con Picasso96, el dibujo se lee y se compara en el formato de la pantalla, sin convertirlo, y fila
a fila. Trasfondo midiendo cada segundo, en un 68030 sin JIT con uaegfx a 16 bits: del 99 % de CPU al 22 % con el
velo y las areas (y del 21,5 % al 15,5 % en el A1200).

[Volver al índice](#tabla-de-contenidos)

<a id="22-ejemplos-completos"></a>

## 22. Ejemplos Completos

### Ejemplo 1: Hola Mundo con Ventana

```
Window HelloWin
    title "Hola Mundo"
    width 300
    height 100
end

Main
    HelloWin.open

    gfx_pen(1)
    gfx_text_at(100, 50, "Hola Amiga!")

    EventLoop
        On Close
            Stop
        end
    end
end
```

### Ejemplo 2: Contador Interactivo

```
Window CounterWin
    title "Contador"
    width 200
    height 100
end

const MAX_COUNT = 100

Main
    CounterWin.open

    count = 0

    while count < MAX_COUNT
        gfx_clear()
        gfx_pen(1)
        gfx_text_at(20, 50, "Contador: #{count}")

        count = count + 1
        time_delay(25)      # Medio segundo
    end

    EventLoop
        On Close
            Stop
        end
    end
end
```

### Ejemplo 3: Movimiento con Joystick

```
Window GameWin
    title "Joystick Demo"
    width 320
    height 200
end

struct Player
    x: Int = 160
    y: Int = 100
    size: Int = 10

    func update()
        dx = joy_x(1)
        dy = joy_y(1)
        self.x = self.x + dx * 2
        self.y = self.y + dy * 2

        # Limites de pantalla
        if self.x < 0
            self.x = 0
        end
        if self.x > 310
            self.x = 310
        end
        if self.y < 0
            self.y = 0
        end
        if self.y > 190
            self.y = 190
        end
    end

    func draw()
        gfx_pen(2)
        gfx_rect(self.x, self.y, self.x + self.size, self.y + self.size)
    end
end

Main
    GameWin.open

    gfx_rgb(2, 0, 15, 0)    # Verde para jugador

    player = Player(160, 100, 10)

    while not window_check_close()      # hasta que se pulse el boton de cerrar
        gfx_clear()

        player.update()
        player.draw()

        wait_vblank()
    end
end
```

### Ejemplo 4: Dibujo de Graficos

```
Window ArtWin
    title "Arte Amiga"
    width 320
    height 256
end

Main
    ArtWin.open

    # Configurar paleta
    gfx_rgb(0, 0, 0, 4)         # Fondo azul oscuro
    gfx_rgb(1, 15, 15, 15)      # Blanco
    gfx_rgb(2, 15, 8, 0)        # Naranja
    gfx_rgb(3, 15, 0, 0)        # Rojo
    gfx_rgb(4, 0, 15, 0)        # Verde

    gfx_clear()

    # Marco
    gfx_pen(1)
    gfx_box(5, 5, 315, 251)

    # Sol
    gfx_pen(2)
    gfx_circle_fill(260, 50, 30)

    # Montanas
    gfx_pen(4)
    gfx_poly_begin(0, 200)
    gfx_poly_add(80, 120)
    gfx_poly_add(160, 200)
    gfx_poly_end()

    gfx_poly_begin(100, 200)
    gfx_poly_add(200, 100)
    gfx_poly_add(300, 200)
    gfx_poly_end()

    # Texto
    gfx_pen(1)
    gfx_text_at(110, 240, "Amiga Forever!")

    EventLoop
        On Close
            Stop
        end
    end
end
```

### Ejemplo 5: Sistema de Archivos

```
Main
    # Escribir archivo
    handle = file_open("RAM:test.txt", 1006)     # fichero nuevo
    if handle != 0
        file_write_line(handle, "Linea 1")
        file_write_line(handle, "Linea 2")
        file_write_line(handle, "Linea 3")
        file_close(handle)
        Print "Archivo escrito"
    end

    # Leer archivo
    handle = file_open("RAM:test.txt", 1005)     # leer
    if handle != 0
        Print "Contenido:"
        bytes = 0
        while not file_eof(handle)
            byte = file_read_byte(handle)
            bytes = bytes + 1
        end
        Print "#{bytes} bytes"
        file_close(handle)
    end

    # Verificar existencia
    if file_exists("RAM:test.txt")
        tamano = file_size("RAM:test.txt")
        Print "Tamano del archivo:"
        Print tamano
    end
end
```

### Ejemplo 6: Sonido y Musica

```
Window SoundWin
    title "Demo Audio"
    width 200
    height 100
end

Main
    SoundWin.open

    # Cargar sonidos
    sound_load(0, "sounds/beep.8svx")
    sound_load(1, "sounds/boom.8svx")

    # Cargar musica
    music_load("mods/intro.mod")
    music_volume(48)
    music_play()

    gfx_pen(1)
    gfx_text_at(50, 50, "Musica sonando...")

    EventLoop
        On Close
            music_stop()
            music_free()
            Stop
        end
    end
end
```

[Volver al índice](#tabla-de-contenidos)

---

<a id="23-referencia-rapida"></a>

## 23. Referencia Rapida

### Sintaxis Basica

| Construccion | Sintaxis |
|--------------|----------|
| Variable | `nombre = valor` |
| Variable global | `var nombre: Tipo = valor` (fuera de `Main` y de las funciones) |
| Constante | `const NOMBRE = valor` |
| Funcion | `func nombre(params) ... end` |
| Struct | `struct Nombre ... end` |
| Enum | `enum Nombre ... end` o `enum Nombre A, B, C end` |
| Lambda | `fn(x) -> x * 2` o `fn(x) ... end` |
| If | `if cond ... end` |
| If/Else | `if cond ... else ... end` |
| While | `while cond ... end` |
| For Range | `for i in (a..b) ... end` |
| For Each | `for x in array ... end` (tambien los caracteres de un String) |
| For con paso | `for i in (a..b step s) ... end`; `(10..1)` baja |
| Salir / saltar | `break`, `continue` (dentro de `while`/`for`) |
| Esperar | `Wait 2` (segundos) |
| Ventana | `Window Nombre ... end` |
| Main | `Main ... end` |
| EventLoop | `EventLoop ... end` |
| On Close | `On Close ... end` |
| On Key | `On Key "ESC" ... end` (tambien `"a"`, `0x4C` o sin tecla = cualquiera) |
| Comentario | `# comentario` |

### Funciones por Categoria

Son 1010, todas implementadas. La lista completa está en [docs/BUILTINS.md](BUILTINS.md), por grupos: cada grupo
empieza con una introducción (para qué sirve, qué hace falta antes, el flujo de siempre) y un ejemplo que se prueba
con los tests, sigue con la tabla de sus funciones y acaba con cada función explicada (parámetros, qué devuelve, qué
pasa si falla y las relacionadas).

### Colores Estandar Amiga

| Indice | Color Tipico |
|--------|--------------|
| 0 | Fondo (negro/gris) |
| 1 | Texto (blanco) |
| 2 | Resaltado |
| 3 | Sombra |

### Codigos de Tecla Comunes

| Tecla | Codigo |
|-------|--------|
| ESC | 69 |
| RETURN | 68 |
| SPACE | 64 |
| UP | 76 |
| DOWN | 77 |
| LEFT | 79 |
| RIGHT | 78 |

[Volver al índice](#tabla-de-contenidos)

---

<a id="24-dash-20-el-compilador-directo"></a>

## 24. Dash 2.0: el compilador directo

### `./dash` y `./dash --gcc`

Desde Dash 2.0, `./dash` compila **directo a hunk**: su compilador, escrito en C (carpeta `dashc/`), genera él
mismo el código 68000 y enlaza el ejecutable Hunk con su runtime, que ya lleva dentro compilado. No necesita gcc ni el Python con Lark de la 1.x.
El mismo código se compila para el PC y para el Amiga, así que también compila dentro del Amiga.

El lenguaje, los builtins y el runtime son los de la 1.x: los programas hacen lo mismo, también con la memoria.
Lo nuevo del lenguaje y los builtins nuevos entran en los dos compiladores.

El camino de la 1.x sigue, sin cambios, como `./dash --gcc`: traduce a C y compila con gcc, y todo lo que dicen
las secciones anteriores sobre el C generado vale para él. Hace falta para los programas con C dentro (ver
"Cuándo va por C" más abajo); `./dash` los pasa por ahí él solo.

```bash
make -C dashc                                   # construye el compilador (un compilador de C del PC y Python 3)
./dash programa.dash -o programa                # directo a hunk
./dash --gcc programa.dash -o programa          # por C con gcc
./dash --version                                # Dash 2.3.1
```

`./dash` es un guion corto que llama al compilador (`dashc/dashc`) o, con `--gcc`, al camino por C. Si el
programa lleva C o se pide una opción que solo tiene ese camino, `./dash` lo pasa por C él solo y lo dice en una
línea: `dash: el programa lleva C: se compila por C con gcc`.

### Opciones

```bash
./dash programa.dash -o programa                # código de 68000, arranca en cualquier Amiga
./dash --fpu programa.dash -o programa          # Float y Double con la FPU (68020 con 68881/68882, 68040 o 68060)
./dash --cpu 68020 programa.dash -o programa    # multiplica y divide con muls.l y divs.l (68020 a 68060)
./dash --memcheck programa.dash -o programa     # comprobación de memoria
./dash --stack 65536 programa.dash -o programa  # pila mínima en bytes, como @stack
./dash --profile programa.dash -o programa      # perfil al acabar (también --perfil)
./dash --debug programa.dash -o programa        # para el depurador de los builtins dbg_*
./dash --cabecera tipos.h programa.dash         # los structs del programa en C, para el C de @link
```

| Opción | Qué hace |
|---|---|
| `-o fichero` | El ejecutable que se escribe |
| `--fpu` | Float y Double con la FPU. El programa necesita un 68020 o superior con FPU |
| `--cpu X` | `68000` (por defecto), `68020`, `68030`, `68040` o `68060`. Desde `68020`, el código multiplica y divide con instrucciones de 32 bits (`muls.l`, `divs.l`), que el 68000 no tiene |
| `--memcheck` | Versión de prueba que vigila la memoria (abajo) |
| `--stack N` | Pide al menos N bytes de pila, como `@stack N` |
| `--profile`, `--perfil` | Al acabar `Main`, cuántas veces se llamó a cada función y dónde se fue el tiempo |
| `--debug` | Un `NOP` al principio de cada línea y la información de depuración (abajo) |
| `--debug-info prog` | Enseña la información de depuración de un ejecutable hecho con `--debug` |
| `--cabecera x.h` | Escribe una cabecera de C con los structs del programa (abajo). Sin `-o`, solo eso |
| `--check` | Solo comprueba: da los errores como al compilar, sin hacer el ejecutable y sin `-o` (un editor los marca al guardar). También con `--gcc`, sin llamar a gcc. Da todos los que puede, por orden de línea y como mucho 20 (no los que vienen de otro, como una variable cuya asignación falló). Vale un módulo sin `Main` |
| `--texto ruta=fichero` | Con `--check`: el texto de `ruta` (un módulo o el programa) se lee de `fichero`, lo que el editor aún no ha guardado; los errores dicen `ruta`. Así se comprueba un módulo dentro de su programa: `./dash --check principal.dash --texto lib/modulo.dash=T:copia`. Se repite para varios ficheros |
| `--dashui fichero` | Enseña el código Dash que sale de un `.dashui` (el que compila un `import`) |
| `--tiempos` | Cuánto tarda cada fase de la compilación, la memoria que lleva pedida al acabar cada una y lo más que llegó a pedir (pico) |
| `--gcc` | Por C con gcc (la 1.x). Con él valen además `-O`, `-O0`, `--small`, `--multifile` y `--no-hunk` |
| `--version` | `Dash 2.3.1` |

`./dash` acepta `-v` y `-q` de la 1.x y sin `--gcc` no cambian nada: el compilador solo escribe si hay un error. Los errores dicen dónde, como los
de la 1.x: `fichero.dash:línea:columna: Error: mensaje`. Los del enlazado (por ejemplo, una función de `@extern`
que nadie define) empiezan por `dash: Error:`.

Variables de entorno al compilar:

| Variable | Para qué |
|---|---|
| `DASH_PRINT_FLUSH=1` | Cada `Print` sale en el momento, como en la 1.x |
| `DASH_TEST_AUTOCLOSE=<s>` | El programa acaba solo a los `s` segundos con código 0 (para pruebas en el emulador) |
| `DASH_PROFILE=1` | Lo mismo que `--profile` (solo con `./dash`) |
| `DASH_HOME` | La carpeta de Dash, para los `import` de `lib/`. Si no está, la de encima de `dashc/` (en el Amiga, la de la orden `dash`) |

`tools/emu_run.py --dash2 programa.dash` compila con `./dash` (si el programa lleva C, por C) y lo ejecuta en el
emulador como siempre; sin `--dash2`, con `./dash --gcc`.

### C de fuera: @link, @extern y @export

El compilador directo no compila C, pero enlaza C ya compilado. El C se compila aparte con el gcc de Amiga (`m68k-amigaos-gcc`)
a un objeto `.o` o una biblioteca `.a`, y el programa lo usa así:

- `@link "c/saludo.o"` (o `"libx.a"`) enlaza el objeto o la biblioteca, con la ruta relativa al fichero `.dash`
  que lo dice. Solo entra lo que el programa alcanza; un objeto compilado sin `-ffunction-sections` entra entero.
  Un fichero `.c` no vale: el compilador dice que no es un objeto Hunk.
- `@extern("nombre") func f(a: Int, s: String) -> Int` declara una función de C de lo enlazado. Se llama como en
  C: los argumentos en la pila y el resultado en `d0`. El texto entre paréntesis no lo usa el compilador
  directo (el camino por C lo pide).
- `@export func f(...)` es una función de Dash que el C llama por su nombre. El compilador la genera aunque nadie la llame
  desde Dash y le da como nombre de C el suyo de Dash, también si es privada de un módulo.

Tipos que admite `@extern`:

| Tipo de Dash | En C | Notas |
|---|---|---|
| `Int`, `Pointer` | `long`, un puntero | Un número de 32 bits. Un parámetro sin tipo es `Int` |
| `Bool` | `long` | Lo que devuelve el C pasa a `true` o `false` (cualquier valor distinto de 0 es `true`) |
| `String` | `const char *` | El texto de Dash, para usarlo durante la llamada: si el C lo guarda, lo copia. Uno que devuelve el C se copia a un texto de Dash |
| Un struct | puntero al primer campo | Prestado durante la llamada. Uno que devuelve el C se sostiene al guardarlo, como el de una función de Dash |
| `Func` | puntero a función | La dirección de una función de Dash, que el C llama como una suya: `long (*f)(long)` |

`Float`, `Double`, `Fixed`, las listas y los diccionarios no se pueden pasar ni devolver. Una función de
`@extern` sin `->` no devuelve nada. Una función de `@extern` también es un valor: se puede pasar a
`task_start(f, n)` o a otro C.

Las funciones de Dash siguen el convenio de C (pila, `d0`, y guardan los registros que usan), así que el C las
puede llamar por un `Func` o, si son `@export`, por su nombre. Un texto que devuelve una función de Dash es un
temporal: si el C lo guarda, lo copia.

Un ejemplo completo. El C, compilado con
`m68k-amigaos-gcc -noixemul -O2 -fomit-frame-pointer -c c/saludo.c -o c/saludo.o`:

```c
#include <stdio.h>

extern long triple(long x);                  /* de Dash: @export func triple */

long suma(long a, long b) { return a + b; }

const char *saludo(long n)
{
    static char buf[40];
    snprintf(buf, sizeof buf, "hola %ld veces", n);
    return buf;
}

long aplicar(long (*f)(long), long x) { return f(x) + triple(x); }
```

El programa:

```dash
@link "c/saludo.o"

@extern("saludo") func suma(a: Int, b: Int) -> Int
@extern("saludo") func saludo(n: Int) -> String
@extern("saludo") func aplicar(f: Func, x: Int) -> Int

@export func triple(x: Int) -> Int
    return x * 3
end

func doble(x: Int) -> Int
    return x * 2
end

Main
    Print suma(2, 40)                # 42
    Print saludo(3)                  # hola 3 veces
    Print aplicar(doble, 5)          # 25: doble(5) + triple(5)
end
```

Compila igual con `./dash` y con `./dash --gcc`.

**Lo que el C encuentra en el runtime.** El C de `@link` se compila con las cabeceras de libnix, pero no se
enlaza con libnix: lo que llama de libc, libm y libgcc lo pone el runtime del compilador, y solo entra lo que se usa.
Están `malloc`, `calloc`, `realloc` y `free` (con un semáforo: valen desde una tarea de `task_start`), las de
textos (`strchr`, `strdup`, `strtol`, `strtod`, `qsort`...), `printf`, `snprintf` y el stdio de ficheros
(`fopen`, `fread`, `fwrite`...; la salida estándar va a la del programa), `gmtime`, `localtime`, `mktime`, la
tabla de `ctype.h` y las de `math.h` (`sin`, `pow`, `sqrt`, `round`...). Si falta algo, el compilador dice al enlazar qué
nombres no define nadie. Diferencia con libnix: la familia de `printf` no escribe números de coma flotante
(`%f`, `%e` y `%g` sacan `?`).

**Los structs de Dash en C.** `./dash --cabecera tipos.h programa.dash` escribe una cabecera con los structs
tal como los coloca el compilador (el puntero apunta al primer campo; cada campo ocupa 4 bytes), las constantes enteras,
los prototipos de las `@export` y las funciones del runtime que puede usar ese C: `dl_str_dup`, `dl_str_free`,
`dl_str_len`, `dl_str_temp`, `dl_retain`, `dl_release`, `dl_arr_length`, `dl_arr_get`, `dl_dict_length` y
`dl_dict_get`. Vale también para un módulo sin `Main`. Para C que venía de un `@native` o de un `@c` de la 1.x,
la cabecera define los nombres de entonces (`_dash_str_dup`, `_dash_retain`, `DashArray_get`...) sobre estas.

**El mismo C por los dos caminos.** Por C con gcc vale el mismo C de `@link`: `./dash --gcc` da al programa las
funciones `dl_*` y los builtins `db_nombre` que ese C llama (los mira en el objeto o la librería). Los structs se
colocan distinto (un `Bool` ocupa 2 bytes, un `Double` 8), así que ese C se compila aparte para cada camino, con
su cabecera: `./dash --gcc --cabecera tipos.h programa.dash` escribe la del camino por C, con los mismos nombres.
Un C que lee los campos por su nombre vale tal cual para los dos.

**En Linux y Windows.** Cada camino coloca los structs a su manera, y la cabecera se pide para el que se usa:
`./dash --linux programa.dash --cabecera tipos.h` da la del directo (cada campo ocupa 8 bytes; un `Int` o un `Bool`
es un `int64_t`), y con `--gcc`, la del camino por C. `dl_arr_get` y `dl_dict_get` devuelven `DL_P`, del tamaño de
un puntero. Con `--windows` es igual. (Desde Dash 3.0; antes, la cabecera del directo era la del Amiga y ese C leía
mal los campos: lo vio Tachyon.)

### --memcheck, --fpu y --stack

`--memcheck` es el de la 1.x (sección 1): avisa en cuanto algo se libera dos veces o se usa después de liberarse,
con el fichero y la línea (`memcheck: ERROR campo de nil (en prog.dash:15)`), y al salir dice lo que queda vivo.
Rellena lo liberado con `0xDB` y no reutiliza los 64 últimos bloques. Lleva su propio runtime, así que no cuesta
nada sin la opción.

Con `--fpu`, `Float` y `Double` se calculan con la FPU, y el runtime está compilado para 68020 con FPU; el
código del programa sigue siendo de 68000. El programa pone la FPU en precisión extendida al arrancar. El C de
`@link` puede estar compilado para la FPU (`-m68020 -m68881`), aunque `@extern` no pasa números de coma
flotante. `--fpu --memcheck` va con su propio runtime.

Un programa pide al arrancar al menos 16 KB de pila (32 KB con MUI y 64 KB con TLS) y la cambia por una nueva si
el shell le da menos. `@stack N` y `--stack N` piden más; manda el mayor. A diferencia de la 1.x, `--stack 0` no
deja la pila del shell.

Con `--aos4`, el programa pide 256 KB. Si el Shell o el icono dan más, se queda con eso. Si `@stack` o `--stack` piden
más, también se cambia a una nueva al arrancar.

### --debug y el depurador

`./dash --debug` pone un `NOP` al principio de cada línea de Dash y añade al ejecutable un bloque `HUNK_DEBUG`
con los ficheros, las líneas, las funciones, las variables, las globales y los campos de los structs
(`./dash --debug-info programa` lo enseña). No copia funciones en línea y deja todas las variables en
memoria, para que el depurador las encuentre; el programa hace lo mismo que sin `--debug`.

Un programa así se depura desde otro con los builtins `dbg_*` (lista en [BUILTINS.md](BUILTINS.md), sección
"Depurador"): cargarlo en pausa, puntos de parada, paso a paso, la pila de llamadas, las variables, los registros
y la memoria. Un punto de parada cambia el `NOP` de su línea por un `TRAP`: no usa el modo traza de la CPU, el
que Emu68 no tiene.

El depurador de VS Code (F5) usa estos mismos builtins: compila con `./dash --debug` y arranca el programa en el
Amiga emulado bajo `tools/amiga/dbgserver.dash`, un programa de Dash que lo maneja con los `dbg_*` y atiende a VS
Code por TCP (`tools/emu_run.py --dbgserver PUERTO`). Un programa con C se compila por C (`./dash --gcc --debug`) y
lo depura gdb, como en la 1.x; `"debugger": "gdb"` en `launch.json` elige ese camino siempre.

### El compilador en el Amiga

```bash
make -C dashc amiga                             # dashc/build/dashc.amiga (necesita el gcc de bebbo)
python3 tools/paquete_amiga.py                  # el paquete para el Amiga, con su instalador
python3 tools/paquete_amiga.py --aos4           # el de AmigaOS 4 (PowerPC)
```

`dashc/build/dashc.amiga` es el compilador para el Amiga (corre en un 68000). El paquete lo copia con el nombre
`dash`, y junto a él los runtimes que no lleva dentro para no ocupar el doble:

| En el Amiga (en `dashc/build/`) | Para |
|---|---|
| `dash_mc.drt` (`dashc_mc.drt`) | `--memcheck` |
| `dash_fpu.drt` (`dashc_fpu.drt`) | `--fpu` |
| `dash_fpu_mc.drt` (`dashc_fpu_mc.drt`) | `--fpu --memcheck` |

Un `.drt` es un runtime ya preparado (leído, troceado y comprimido) para que compilar no tenga que hacerlo cada
vez. La orden los busca en su carpeta (`PROGDIR:`); si falta el que hace falta, lo dice. Para los `import` de
`lib/`, la carpeta `lib` va junto a ella, o la variable `DASH_HOME` dice dónde está la que la contiene.

```
dash programa.dash -o programa
```

Con el mismo fichero de entrada, el compilador del Amiga escribe el mismo ejecutable, byte a byte, que el del PC (el
nombre del fichero va dentro, para los mensajes de error: tiene que ser el mismo).

El paquete trae también la ayuda, en `DASH:Ayuda`: `Dash.guide` (castellano) y `Dash_en.guide` (inglés) para
MultiView, con una página por función, por grupo y por apartado de este manual, y `Dash.ayuda` y `Dash_en.ayuda`, lo
mismo con índices para que un programa lo lea a trozos (Forja; el formato, en `docs/AYUDA_FORMATO.md`). Salen de
esta documentación con `tools/gen_ayuda.py`.

### Cuándo va por C (`--gcc`)

| Sin `--gcc` | Qué pasa o qué hacer |
|---|---|
| Un programa con `@native`, `@c` o `@header` | `./dash` lo pasa por C él solo; o pasar el C a un objeto con `@link` y `@extern`. El `@native` de los módulos de `lib/amiga` sí vale: va compilado dentro del compilador |
| `-O`, `-O0`, `--small`, `--multifile`, `--no-hunk` | Van por C. El compilador directo no tiene niveles de optimización y escribe Hunk directamente |
| Ver o compilar el C generado (`python3 -m compiler.main`) | Es del camino por C: el compilador directo no genera C |
| Depurar con gdb | `./dash --gcc --debug`. El `--debug` directo es para los builtins `dbg_*` (y el depurador de VS Code, que los usa) |
| `@link "x.c"` | Compilar el `.c` antes con el gcc de Amiga y enlazar el `.o` |
| Una función de una `.library` por `@extern` | El compilador directo no llama por registros: un builtin, o C enlazado que la llame |
| `Float` o `Double` en una función de `@extern` | Pasarlos como texto o como enteros (por ejemplo, en coma fija) |
| `--stack 0` | No deja la pila del shell; el compilador directo pide siempre la suya |

Lo demás es igual: el lenguaje, los builtins, el runtime, los mensajes de error de los programas y lo que
necesitan para arrancar (Kickstart 3.0 y un 68000; MUI 5 y TLS, un 68020).

[Volver al índice](#tabla-de-contenidos)

<a id="25-dashos-aarch64"></a>

## 25. DashOS (AArch64)

El mismo programa Dash compila también para DashOS, el sistema para Raspberry Pi con una caja Amiga dentro. Es un
ELF de AArch64 little-endian, lo nativo de DashOS. Los detalles y el estado están en `docs/AARCH64_LOOP.md`.

```bash
make -C dashc dashc-a64                          # una vez: el compilador directo para ARM
./dash --dashos programa.dash -o programa        # directo
./dash --dashos --gcc programa.dash -o programa  # por C, con clang
./dash --dashos --pie programa.dash -o programa  # se carga en cualquier dirección (si no, en 0x400000)
./dash --dashos --be programa.dash -o programa   # big-endian: las bibliotecas de la caja Amiga
python3 tools/dashos_run.py programa.dash        # compilarlo y ejecutarlo en el PC (qemu-aarch64)
```

Hace falta `clang` (con los objetivos `aarch64-none-elf` y `aarch64_be-none-elf`), `ld.lld` y, para probar en el PC,
`qemu-aarch64` (y `qemu-aarch64_be` para `--be`).

- El lenguaje es el mismo: textos, listas, diccionarios, structs, interfaces, Float, Double, Fixed.
- Los builtins que no dependen de AmigaOS, también: textos, matemáticas, UTF-8, expresiones regulares, `peek_*` y
  `poke_*`, entre otros. Los de ficheros, también (ver abajo). Los de gráficos o red llegarán con la API de DashOS.
- Los punteros son de 64 bits. Un Int sigue siendo de 32.
- Float y Double usan la FPU del procesador.
- Los textos van en UTF-8 (en el Amiga, en Latin-1).

### Ventanas y catálogos en DashOS

Las ventanas de MUI (`mui_*`) funcionan en DashOS con el kit de DashOS: el mismo programa sale con MUI en el Amiga y
con el aspecto de Material 3 en DashOS. De momento, estas: `mui_app_begin`/`end`, `mui_window_begin`/`end`/`open`/
`close`, `mui_vgroup_begin`, `mui_hgroup_begin`, `mui_group_end`, `mui_text`, `mui_label`, `mui_button`, `mui_string`,
`mui_checkbox`, `mui_cycle`, `mui_list` (con `mui_list_add`, `_add_lines`, `_insert`, `_remove`, `_clear`, `_count`, `_get` y
`mui_on_double`), los menús (`mui_menu_begin`, `mui_menu_item`, `mui_menu_check`, `mui_menu_radio`,
`mui_menu_separator`, `mui_submenu_begin`/`end`, `mui_menu_end`), los eventos
(`mui_on_press`, `mui_on_change`, `mui_on_close`, `mui_wait_event`), `mui_get_text`, `mui_set_text`,
`mui_get_value`, `mui_set_value`, `mui_set_enabled` y `mui_request`. Las demás `mui_*` dan un error al compilar.

- Hace falta `libkit_c.a` de DashOS (`make -C kernel kit-c` en DashOS). Se busca en `$DASH_KIT_C`,
  `$DASHOS_DIR/build` (de serie `~/Projects/dashos/build`) y `$DASHOS_DIR/kit-c/target/`. Solo se enlaza si el
  programa usa `mui_*`.
- Una etiqueta (`mui_label`) seguida de un campo, un desplegable o una casilla pasa a ser la etiqueta de ese control,
  como en Material 3. Los códigos de texto de MUI y el subrayado de las teclas no se ven.
- Los menús van en una fila arriba de la ventana o, si el escritorio lo tiene así, en la barra de arriba (S10:
  `dashos_menus_v1`). Las casillas (`mui_menu_check`), las opciones (`mui_menu_radio`) y los submenús funcionan como
  en el Amiga: `mui_get_value`/`mui_set_value` leen y ponen la marca, y `mui_set_enabled` vale también para un menú
  entero. Necesitan un `libkit_c.a` con los menús de DashOS (de la rama `menus` en adelante); con uno anterior, las
  casillas y las opciones salen como opciones normales y lo del submenú va en su menú.

`tr`, `@catalog`, `catalog_open` y `catalog_language` también funcionan. El catálogo se busca en
`LOCALE:Catalogs/<idioma>/` (y en `PROGDIR:Catalogs/` en el PC). El idioma sale de `ENV:Sys/locale.prefs`, como en
el Amiga; mientras DashOS no tenga `ENV:`, es el castellano (en el PC, con qemu, `DASH_LANGUAGE`). En Linux, Windows y
macOS es el del sistema, el mismo que da `locale_language()`, salvo que `DASH_LANGUAGE` diga otro. Los catálogos de
DashOS van en UTF-8: `tools/catalogo.py catalog x.ct --utf8`. Uno del Amiga (Latin-1) también sirve.

### Ficheros en DashOS

Los builtins de ficheros y cajones funcionan en DashOS por el servicio de archivos: `file_read_text`,
`file_write_text`, `file_open` y los de leer y escribir por partes, `file_exists`, `file_size`, `file_delete`,
`file_rename`, `file_copy`, `dir_create`, `dir_read` y los `dir_entry_*`, la protección, el comentario y la fecha (`file_set_date`).

Los nombres son los del Amiga, de momento con pocos volúmenes: `SYS:` y `PROGDIR:` son la raíz del programa en el
servicio de archivos, y `LOCALE:` su cajón `Locale`. Un nombre sin volumen va desde el cajón actual (`dir_change`).
Las asignaciones de DashOS (`ENV:`, `RAM:`, `Work:`...) llegarán después.

`file_open_dialog`, `file_save_dialog`, `dialog_file` y `dialog_file_at` abren el selector de ficheros de DashOS:

- El programa recibe solo lo que elige el usuario, con su nombre pero sin el camino: un fichero es
  `"Elegido:3/cancion.mod"` y un cajón (`dialog_drawer`) es `"Carpeta:4/Musica"`. El número es el de esa elección: con
  ese nombre se abre mientras dure el programa, y ya no vale la próxima vez que arranque.
- Al abrir, el fichero es solo para leer. Al guardar, el usuario pone el nombre en el selector (propone el que se pasa a
  `dialog_file_at`) y, si ya existe, el selector pregunta.
- El patrón vale si es sencillo (`#?.mod`); con alternativas (`#?.(mod|med)`) se enseña todo. El título y el cajón no se
  usan: el selector empieza donde él dice y enseña quién lo pide.
- Sin selector (los programas del sistema, los de otra persona) o si se cancela, el diálogo da false (o `""`).

Lanzado desde el Shell de DashOS, los argumentos (`arg_count`, `arg`) son los que se escriben allí, partidos como en
AmigaDOS; lo que escribe `Print` sale en su ventana y el Shell ve el código con que acaba el programa. Ctrl-C lo para
cuando escribe. Sin Shell (la barra, el dock), lo escrito va al registro del sistema.

Aún no hay red, TLS ni ARexx: `net_connect`, `net_bg_open` y `tls_connect` dan -1 y `rexx_port` da false, sin parar
el programa. `time_unix` da 0 mientras la máquina no sepa la hora.

En el PC, con qemu, los ficheros son los de Linux: `X:` es el cajón de la variable `DASH_X_DIR` (`DASH_RAM_DIR`,
`DASH_T_DIR`...) y no hay selector.

### Estructuras de Amiga: `@amiga struct`

Una `@amiga struct` es una vista sobre memoria con la disposición del 68000, como las de los includes de AmigaOS.
No es un objeto de Dash: no tiene contador de referencias y no se crea con `Node(...)`.

```dash
@amiga struct Node
    ln_Succ: Ptr Node
    ln_Pred: Ptr Node
    ln_Type: UByte
    ln_Pri: Byte
    ln_Name: Ptr UByte
end

# (Task y List, declaradas también con @amiga struct)
@amiga struct MsgPort
    mp_Node: Node            # por valor
    mp_Flags: UByte
    mp_SigBit: UByte
    mp_SigTask: Ptr Task
    mp_MsgList: List
end

Main
    m = amiga_alloc(sizeof(MsgPort))
    p = Ptr MsgPort(m)
    p.mp_SigBit = 7
    n = p.mp_Node                     # un campo anidado da su dirección
    Print offsetof(Node, ln_Name)     # 10
    amiga_free(m, sizeof(MsgPort))
end
```

- Tipos de campo: `Byte`, `UByte`, `Word`, `UWord`, `Long`, `ULong`, `Ptr T` (32 bits), `BPtr`, otra `@amiga struct`
  por valor y tablas como `UByte[16]`. Un campo se lee como Int y, al escribirlo, se corta a su tamaño.
- Disposición del 68000: `Byte` y `UByte` van alineados a 1 y lo demás a 2. `sizeof` y `offsetof` son constantes.
- `Ptr T(x)` toma una dirección. Las variables y los parámetros pueden ser de tipo `Ptr T`.
- `amiga_alloc(bytes)` y `amiga_free(dirección, bytes)`: en el Amiga son `AllocMem` y `FreeMem`; en DashOS, memoria
  de la caja Amiga, por debajo de 4 GB. En DashOS, escribir en un campo `Ptr` una dirección de 4 GB o más es un
  error de ejecución.
- La memoria del Amiga es big-endian. En un programa little-endian, los campos `Word` y `Long` se leen y escriben
  dando la vuelta a los bytes, así que valen lo mismo que en el Amiga. `peek_*` y `poke_*` usan el orden del
  procesador.

[Volver al índice](#tabla-de-contenidos)

---

<a id="26-ensamblador-en-línea"></a>

## 26. Ensamblador en línea

Un bloque `asm ... end` mete código 68000 en una función o en `Main`, con la sintaxis de Motorola (la de Devpac,
ASM-One y vasm). Es para demos y para lo que tiene que ir lo más rápido posible. Va igual por los dos caminos:
`./dash` lo ensambla él mismo y `./dash --gcc` se lo pasa al ensamblador de GCC. Diseño completo:
`docs/ASM_DISEÑO.md`. Lo pidió el usuario, para demos.

```dash
func suma_lista(datos: [Int]) -> Int
    asm in a0 = datos, d0 = datos.length - 1 out total = d1
        moveq   #0,d1
    .bucle:
        add.l   (a0)+,d1        ; comentario
        dbra    d0,.bucle
    end
    return total
end
```

La línea de `asm` dice qué entra y qué sale:

- `in r = expresión, ...`: antes del bloque, el registro recibe el valor. Un Int o un Bool, su número; un Fixed, sus
  32 bits; un texto, la dirección de su primer carácter; una lista, la de su primer elemento (4 bytes cada uno; 0 si
  es `nil`). Un Float o un Double no valen: `Int(x)` o `Fixed(x)`.
- `out variable = r, ...`: después, la variable recibe el registro como Int (si es nueva, queda declarada).
- `uses r, ...`: los demás registros que el bloque cambia, también como en `movem`: `uses d2-d4/a1`. Con `--fpu`,
  también los de la FPU: `uses fp0-fp3` (no van en `in` ni en `out`: un valor pasa por un registro de datos).

Se pueden usar d0-d7, a0-a4 y a6. a5 no (es el marco de las funciones de Dash) ni a7 (sp). Todo registro que el
bloque cambie va en `in`, `out` o `uses`; los demás tienen que quedar como estaban. La pila tiene que quedar igual
y el bloque acaba por abajo: ni `rts` ni saltos fuera de él.

El cuerpo:

- Una instrucción por línea, `[etiqueta:] instrucción[.tamaño] operandos ; comentario`. Una línea que empieza por
  `*` es un comentario. Las etiquetas son del bloque (`.bucle` o `bucle`); otro bloque puede usar el mismo nombre.
- Números `123`, `$1F`, `0x1F`, `%1010`, `0b1010`, `'A'`; expresiones con `+ - * / << >> & | ^ ~` y paréntesis. Un
  nombre puede ser una etiqueta, una constante del bloque (`ANCHO equ 320` o `ANCHO = 320`) o una `const` de Dash.
- Datos: `dc.b 1,2,"hola",0`, `dc.w`, `dc.l` (también `dc.l etiqueta`), `dc.s 1.5` y `dc.d 2.0` (coma flotante),
  `ds.b`/`ds.w`/`ds.l n` (ceros), `even`, `cnop 0,4` (alinea a 2, 4 u 8) e `incbin "fichero"[,desde[,cuántos]]` (la
  ruta, desde el `.dash`). Los datos del código van entre las instrucciones: el bloque salta por encima
  (`bra.s .fin`).
- Secciones: `section nombre,tipo` o solo el tipo. `data` y `bss` sacan los datos del código; `data_c` y `bss_c`
  los ponen en memoria chip (listas del copper, sprites, planos, sonido); `code` vuelve al código. Lo de una sección
  se guarda entre llamadas. En ellas solo van datos (en `bss` y `bss_c`, `ds`). Desde el código se llega a sus
  etiquetas por su dirección: `lea tabla,a0`, `move.l #tabla,d0`.
- Todas las instrucciones del 68000 con todos sus modos (`4(a0)` o `(4,a0)`, `8(a0,d1.w)`, `tabla(pc)`, `$dff180`,
  `4.w`...) y los alias de siempre (`dbra`, `bhs`, `blo`...). Un salto sin tamaño elige solo el corto o el largo.
- Del 68020, con `--cpu 68020` o más (o `--fpu`): `muls.l`/`mulu.l` (también de 64 bits, `d1:d2`), `divs.l`,
  `divu.l`, `divsl.l`, `divul.l`, `extb.l`, los campos de bits (`bfextu d0{4:8},d1`...), `bra.l`, `link.l`, `rtd`,
  `chk.l`, el índice con escala (`(a0,d0.l*4)`), la indirección de memoria (`([4,a0,d0.l*4],8)`), `cas`, `cas2`,
  `cmp2`, `chk2`, `pack`, `unpk`, `trapcc`, `bkpt` y `movec`. Sin la opción, el error lo dice.
- De la FPU, con `--fpu`: `fmove` (`.b .w .l .s .d .x`, y `fpcr`, `fpsr`, `fpiar`), `fmovem`, `fadd`, `fsub`,
  `fmul`, `fdiv`, `fcmp`, `ftst`, `fsqrt`, `fsin`, `fcos`, `fetox`, `flogn` y las demás de la 68881, `fsincos`,
  `fmovecr`, `fbcc` (`fbeq`, `fblt`...), `fdbcc`, `fscc`, `ftrapcc`, `fnop`, `fsave` y `frestore`. Un inmediato
  `.s`/`.d`/`.x` es un número: `fmul.s #2.5,fp1`.
- No están: la MMU, `callm`, `moves`, `move16`, las del 68040 (`fsadd`...) y el formato `.p` (BCD).

Desde un bloque se llama a una función de Dash con `jsr nombre`, como la llama Dash: los argumentos en la pila, de
derecha a izquierda (4 bytes cada uno), lo que devuelve en d0; el bloque quita los argumentos. La función cambia
d0, d1, a0 y a1 (el compilador ya lo sabe) y deja los demás como estaban. Del runtime se usan las bases de las
librerías: `SysBase`, `DOSBase`, `GfxBase`, `IntuitionBase`.

```dash
asm in d2 = 21 out r = d0
    move.l  d2,-(sp)
    jsr     doble               ; una función de Dash: doble(21)
    addq.l  #4,sp
    move.l  GfxBase,a6
    jsr     -270(a6)            ; WaitTOF
end
```

Una función entera en ensamblador es una `asm func`. Sin `in`, los parámetros van en d0, d1... por orden; sin
`out`, lo que devuelve sale de d0 (`out d1`: de d1). Devuelve Int, Bool o Pointer, o nada. Se llama como cualquier
otra, también con `jsr` y como valor:

```dash
asm func suma(a: Int, b: Int) -> Int
    add.l   d1,d0
end

asm func cuenta(p: Pointer) in a0 = p        # para el VBlank: suma 1 en *p
    addq.l  #1,(a0)
end
```

Interrupciones: `vblank_server(f, datos)` pone `f(datos)` en el VBlank (50 veces por segundo en PAL);
`int_server_add(intb, f, datos)`, en otra cadena de exec (4 copper, 3 CIA-A, 13 CIA-B). Devuelven el servidor;
`int_server_remove(s)` lo quita, y al salir del programa (también tras un error) se quitan todos. `f` corre en la
interrupción: lo normal es una `asm func` (de Dash, solo cuentas y peek/poke). Ahí no se puede pedir memoria, y
pasar un struct a otra función a veces la pide sin que se vea: cuando sale de una global, de un campo o de una
lista, Dash guarda una referencia mientras dura la llamada. En la interrupción, usa números y `peek`/`poke`.

Un error del bloque sale con la línea del `.dash`: `prog.dash:9:9: Error: asm: instrucción desconocida: movx`. En
DashOS (AArch64) un bloque `asm` es un error.

`asm` no es una palabra reservada: abre un bloque solo al principio de una línea, solo o seguido de `in`, `out`,
`uses` o `func`. En cualquier otro sitio es un nombre más: una función o una variable pueden llamarse `asm`. Lo mismo con
las palabras de C (`int`, `default`, `long`, `static`...) y `main`: por C se renombran (`asm__kw`) y los errores
dicen el nombre de Dash (lo encontró Forja).

Ejemplos de demo: `examples/asm_barras.dash` (barras de raster: el bucle de cada imagen, en ensamblador) y
`examples/asm_copper.dash` (una barra de copper con la lista en memoria chip y un servidor de VBlank en asm que la
mueve; quita la pantalla del sistema y la deja como estaba al acabar).

[Volver al índice](#tabla-de-contenidos)

---

<a id="27-3d-con-minigl"></a>

## 27. 3D con MiniGL

Las funciones `gl_*` dibujan en 3D con MiniGL (OpenGL 1.x del Amiga) a través de `minigl.library` 29 o más: MiniGL
Classic encima de Warp3D o Wazp3D, PiStorm3D o RadeonGL. La biblioteca necesita una FPU; sin ella, o sin la
biblioteca, `gl_open` da `false`. Van por los dos caminos, con y sin `--fpu` (con `--fpu`, las cuentas del programa
van más rápidas). Lo pidió el usuario.

```dash
import "lib/amiga/gl.dash"      # GL_TRIANGLES, GL_DEPTH_TEST...

Main
    if not gl_open(320, 240)    # ventana con doble búfer, Z-buffer y perspectiva de 60 grados
        Print "Hace falta minigl.library y una FPU"
        program_exit(5)
    end
    angulo = 0.0
    while not gl_closed()
        gl_clear()
        gl_load_identity()
        gl_translate(0, 0, -4)
        gl_rotate(angulo, 0, 1, 0)
        gl_begin(GL_TRIANGLES)
        gl_color(1, 0, 0)
        gl_vertex(0, 1, 0)
        gl_color(0, 0, 1)
        gl_vertex(-1, -1, 0)
        gl_vertex(1, -1, 0)
        gl_end()
        gl_swap()               # se ve; espera al refresco de la pantalla
        angulo = angulo + 2.0
    end
end
```

Hay estado (`gl_enable`, `gl_blend_func`...), matrices (`gl_perspective`, `gl_ortho`, `gl_look_at`...), texturas
desde `image_decode` (`gl_texture`), luces (`gl_light`), niebla (`gl_fog`) y `gl_read_pixel` para pruebas. Todo,
con lo probado en el emulador y lo que Wazp3D no hace, en [MINIGL.md](MINIGL.md). Ejemplo: `examples/gl_cubo.dash`.

[Volver al índice](#tabla-de-contenidos)

---

<a id="28-handlers-de-dos-sistemas-de-archivos"></a>

## 28. Handlers de DOS (sistemas de archivos)

Con Dash se puede escribir un handler de DOS de AmigaOS 3.x: el programa que hay detrás de un dispositivo como
`DF0:` o `RAM:`, que recibe un paquete del DOS por cada cosa que piden los demás programas y la contesta. Va por los
dos caminos: `./dash --handler` y `./dash --gcc --handler`, o la directiva `@handler`, que ya pone
`lib/amiga/handler.dash` al importarlo. Idea del usuario. Plan y bitácora: [HANDLER_LOOP.md](HANDLER_LOOP.md).

```dash
import "lib/amiga/handler.dash"   # @handler, DosPacket, FileLock, FileInfoBlock, ACTION_*, ERROR_*...

Main
    handler_log("T:mio.log")                  # Print va ahí (sin registro, a ninguna parte)
    volumen = handler_volume_add("Mio", ID_DOS_DISK)
    handler_ready(true, 0)                    # contesta al paquete de arranque
    while true
        p = handler_wait()                    # el siguiente paquete; 0 con Ctrl-C
        if p == 0
            break
        end
        pk = Ptr DosPacket(p)
        if pk.dp_Type == ACTION_IS_FILESYSTEM
            packet_reply(p, DOSTRUE, 0)
        elif pk.dp_Type == ACTION_LOCATE_OBJECT and bstr_text(pk.dp_Arg2) == "Mio:"
            packet_reply(p, lock_new(0, SHARED_LOCK, volumen), 0)
        else
            Print "sin hacer: #{pk.dp_Type}"
            packet_reply(p, DOSFALSE, ERROR_ACTION_NOT_KNOWN)
        end
    end
end
```

Se monta con una mountlist (en `DEVS:DOSDrivers` o con `Mount MIO: FROM fichero`):

```
MIO:
    Handler = L:mio-handler        /* con un disco: FileSystem = ..., Device = ..., Unit = ..., la geometría */
    Stacksize = 8000
    Priority = 5
    GlobVec = -1                   /* un handler en C (o en Dash), no en BCPL */
    Activate = 1                   /* arranca al montarlo, no en el primer acceso */
#
```

- **El arranque.** `handler_name()` da el nombre del dispositivo y `handler_startup()` el valor de `Startup =`; con
  `Device =`, `lib/amiga/handler.dash` lee la `FileSysStartupMsg`: `fssm_device()`, `fssm_unit()`, `fssm_env()` (el
  `DosEnvec`), `fssm_first_block()`, `fssm_blocks()`, `fssm_block_size()` y `fssm_open()`, que abre el dispositivo
  para `dev_read` y `dev_write` (pasados los 4 GB, con TD64 o NSD).
- **Los paquetes.** `handler_wait()` da la dirección del `DosPacket`; `Ptr DosPacket(p)` lee `dp_Type` y los
  argumentos. Los BPTR se pasan a dirección con `baddr` y al revés con `mkbptr`; los BSTR se leen con `bstr_text` y se
  escriben con `bstr_put`. Cerraduras: `lock_new(clave, acceso, volumen)`, `lock_key`, `lock_free`. Para
  `EXAMINE_OBJECT` y `EXAMINE_NEXT`, `fib_fill`; para `DISK_INFO` e `INFO`, `info_fill`. `ExAll` no hace falta: el DOS
  lo hace con `EXAMINE_NEXT` si el handler contesta `ERROR_ACTION_NOT_KNOWN`.
- **Sin consola.** `Print` no va a ninguna parte hasta `handler_log(ruta)`. Un error de ejecución va a ese registro
  (sin registro, a un requester). Si el handler acaba con un paquete sin contestar, el runtime lo contesta con
  `ERROR_OBJECT_NOT_FOUND`, igual que los que quedaban en cola, y el DOS carga una copia nueva en el siguiente acceso.
- **El DOS desde un handler.** Los paquetes llegan a un puerto propio del handler, no al del proceso: así puede usar
  las funciones de ficheros de Dash con otros volúmenes (un registro en `T:`, una imagen de disco). Con una ruta de
  su propio volumen se esperaría a sí mismo: el compilador avisa de cada función de ficheros que use un handler.
- **Errores que abren requesters.** `ERROR_DISK_WRITE_PROTECTED`, `ERROR_NO_DISK` y `ERROR_DEVICE_NOT_MOUNTED` hacen
  que el DOS del cliente abra un requester y espere.

Ejemplo completo: `examples/handler_ram.dash`, un disco en memoria (leer, escribir, listar, renombrar, borrar,
protección y notas). Pruebas en el emulador: `tests/test_handler_*.dash`, con `# emu-handler:` en el runner.

[Volver al índice](#tabla-de-contenidos)

---

<a id="29-linux-windows-y-dashos-dash-30"></a>

## 29. Linux, Windows y DashOS (Dash 3.0)

Desde la 3.0, el mismo programa compila también para Linux, Windows y DashOS. Va por los dos caminos: directo y,
con `--gcc`, por C (con el clang del sistema). La idea de Dash 3.0 fue de SantiDarkG. El diseño y su historia
están en `docs/DASH3_LOOP.md`. macOS y PowerPC (MorphOS y AmigaOS 4) llegarán después.

```bash
dash --linux programa.dash -o programa              # este PC (x86-64 o ARM64, el que sea)
dash --linux --arm64 programa.dash -o programa      # Raspberry Pi y otros ARM de 64 bits
dash --windows programa.dash -o programa.exe        # Windows 10 u 11 de 64 bits
dash --dashos programa.dash -o programa             # DashOS ARM64 (--x64: DashOS x86-64)
```

Con los paquetes de la 3.0 (ver el README) todo va hecho: solo se piden `python3`, `clang`, `lld` y `llvm` en
Linux, y nada en Windows. Algunos destinos piden algo la primera vez, y `dash --preparar` lo baja (con su SHA-256
comprobado):

- `dash --preparar windows`: llvm-mingw, el compilador y enlazador para Windows (unos 80 MB). El zip de Windows ya
  lo trae.
- `dash --preparar linux-arm64`: las bibliotecas de Linux ARM64 (glibc, SDL3 y OpenSSL, de Arch Linux ARM, con su
  firma comprobada), en `~/.cache/dash-anfitrion/linux-arm64`. Sin ellas, `--arm64` hace un ejecutable estático solo
  de consola. En el PC se prueba con `QEMU_LD_PREFIX=~/.cache/dash-anfitrion/linux-arm64/sysroot qemu-aarch64
  ./programa`. En una Raspberry Pi no hace falta.

Los ejecutables de Linux llevan dentro SDL3 y OpenSSL, y piden glibc 2.34 o más nueva (Ubuntu 22.04, Debian 12,
Raspberry Pi OS 12 y posteriores): arrancan sin instalar nada. Los de Windows llevan `SDL3.dll` (y las DLL de
OpenSSL si usan TLS) junto al `.exe`: hay que llevarlas con él. Un programa de Windows con ventanas (MUI, GadTools,
ReAction, gráficos, OpenGL) es de ventanas: con doble clic no abre también una consola negra, y lo que escribe
con `Print` solo se ve si se redirige (`programa.exe > salida.txt`). Los demás son de consola. DashOS no tiene aún imagen pública: lo compilado para
él solo lo puede probar quien construye DashOS.

Qué hay:

- Programas de consola: textos, listas, ficheros, fechas, catálogos, red, HTTPS (OpenSSL en vez de AmiSSL),
  `console_read_line`...
- Ventanas y gráficos del Amiga (`Window`, `EventLoop`, `gfx_*`, bitmaps, teclado, ratón y joystick), imitados
  sobre SDL3. Pantallas propias (`OpenScreenTags`): una ventana a pantalla completa con su paleta, sin cambiar el modo
  del monitor (Alt+Intro la pasa a ventana). En Linux, `kill` o Ctrl+C en la terminal acaban el programa como cerrar
  sus ventanas (llega `On Close`); si en 2 segundos no mira sus eventos, o con una segunda vez, acaba ya.
- GadTools y MUI: se dibujan con el kit de DashOS, igual en todos los sistemas. Las ventanas de `.dashui` valen tal
  cual. Los menús del botón derecho (`mui_set_context_menu`) salen dentro de la ventana, en Linux y en Windows.
- Diálogos de ficheros: `dialog_file`, `dialog_file_at`, `dialog_drawer`, `file_open_dialog` y `file_save_dialog` abren
  el de Windows o, en Linux, el de `zenity` o `kdialog` (en KDE, antes `kdialog`). En Linux hace falta uno de los dos
  instalado. Si no lo hay, el programa saca un aviso y el diálogo devuelve `""`. Las rutas salen como las del sistema
  (`/home/x/foto.png`, `C:/x/foto.png`), de 255 bytes como mucho.
- Sonido: `sound_*`, con los cuatro canales de Paula sobre SDL3.
- 3D: `gl_*` (lo de MiniGL) sobre el OpenGL del sistema.
- `@extern("lib")` llama a funciones de C de las librerías del sistema (`@extern("m")`: la libm; `@extern("z")`:
  zlib). Una `@extern` con el nombre de un builtin (`abs`) llama a la de C.
- `@link "c/mio.c"` enlaza C propio: un `.c` se compila con el clang del sistema; un `.o` o un `.a` va tal cual. Sus
  funciones se declaran con `@extern("")` (sin librería del sistema).
- Una función de Dash puede ir a C como callback (`Func`): sus parámetros `Int` y `Bool` llegan con su signo.
- `@extern("lib", byval)`: los structs de esa función van y vuelven por valor, como los de C. Valen structs de 1 a
  4 campos `Int` (un `struct { int x, y; }` de C). Lo que devuelve es un struct nuevo.
- `@extern("lib", leaf)`: el C de esa función nunca llama a una función de Dash (ni a un callback ni a una `@export`).
  El compilador directo lo aprovecha para no copiar textos ni retener objetos por si acaso alrededor de la llamada. Si
  no es verdad, el programa puede usar memoria ya liberada. Se puede poner junto a `byval`.

```dash
@link "c/geo.c"                       # int area(Rect r); Par doble(int x, int y);
struct Rect
    x: Int
    y: Int
    w: Int
    h: Int
end
@extern("", byval) func area(r: Rect) -> Int
```

Los volúmenes del Amiga son carpetas del sistema:

| Volumen | Linux | Windows |
|---|---|---|
| RAM:, T:, ENV: | `$TMPDIR/dash-UID/` | `%TEMP%\dash\` |
| ENVARC: | `~/.config/dash/ENVARC` | `%APPDATA%\dash\ENVARC` |
| PROGDIR: | la carpeta del ejecutable | la carpeta del `.exe` |
| SYS: | `/` | la unidad de Windows |

Un camino del sistema (`/home/x`, `C:/x`) también vale tal cual. Lo que aún no está (ReAction, copper, sprites,
blitter, ensamblador 68k, `peek`/`poke` al chipset...) da un error al compilar o responde como un Amiga que no lo
tiene. En DashOS hay menos: consola, ficheros, ventanas MUI y gráficos de DashOS; lo del Amiga que no tiene da un
error al compilar. Un programa de consola lanzado desde el Shell de DashOS escribe aún por la salida serie, no en la
ventana del Shell (que da el código 20 al acabar): se arregla en 3.0.1.

[Volver al índice](#tabla-de-contenidos)

---

<a id="apendice-errores-comunes"></a>

## Apendice: Errores Comunes

### Error: Variable no definida
```
# Mal
Print x     # x no existe

# Bien
x = 10
Print x
```

### Error: Falta 'end'
```
# Mal
if x > 0
    Print "positivo"
# Falta end

# Bien
if x > 0
    Print "positivo"
end
```

### Error: Tipo incorrecto
```
# Mal
s = "hola"
s = 5               # Cannot assign a int to 's', which holds a string

# Bien
s = "hola"
s = "5"             # o "#{n}" para poner un numero en el texto
n = 5               # o una variable nueva para el numero
```

Una variable conserva el tipo de su primera asignacion. Sumar un numero a un texto si vale:
`"hola" + 5` da `"hola5"`.

---

**Dash Language** - Creado para revivir la magia de programar en Amiga.

[Volver al índice](#tabla-de-contenidos)
