# Tareas con memoria propia y canales: diseño

Borrador del 2026-12-06 (rama `tareas-memoria`), para que el usuario lo revise antes de programar. Lo pidió el
usuario el 2026-12-05: que Dash aproveche varios núcleos, porque es el lenguaje de DashOS. Lo primero que lo usará
es Tachyon (pestañas, estilo, fuentes y SVG).

## Qué falla hoy

`task_start(f, arg)` corre `f` en otra tarea, pero `f` solo puede usar números. Ni textos, ni listas, ni structs.
El motivo: la memoria de Dash está en variables globales del runtime, y no aguanta a dos tareas a la vez.

- Los bloques pequeños (de 8 a 256 bytes) salen de unas listas de bloques libres comunes.
- Los textos y objetos temporales van en una pila común, con un contador común.
- Las cuentas de referencias se suben y bajan sin cerrojo.

Si dos tareas tocan eso a la vez, se rompe la memoria. Ponerle cerrojos a todo haría lento cada `+` de textos.

## La idea

Cada tarea tiene su propio montón de memoria. No comparte nada con las demás. Dentro de la tarea, todo es normal:
textos, listas, diccionarios y structs, sin cerrojos y a la misma velocidad que hoy.

Para hablar entre tareas, hay canales. Lo que se manda por un canal se copia. Quien lo recibe tiene su propia
copia, en su propio montón. Es como los puertos de mensajes del Amiga, o como `postMessage` de los Web Workers.

Lo mismo en el Amiga (tareas de exec, un solo núcleo), en el escritorio (hilos del sistema, varios núcleos) y en
DashOS. El programa no cambia de un sitio a otro. En el Amiga no irá más rápido, pero la interfaz no se para
mientras otra tarea trabaja.

## Cómo se escribe

### Un trabajo suelto: `task_start` y `task_result`

Una tarea es una función normal de Dash. Recibe un valor y devuelve otro. Los dos se copian.

```dash
func contar_palabras(texto: String) -> {String: Int}
    var cuenta: {String: Int} = {}
    for p in str_split(texto, " ")
        cuenta[p] = cuenta.get(p, 0) + 1
    end
    return cuenta
end

Main
    t = task_start(contar_palabras, file_load("libro.txt"))
    # aquí el programa sigue con lo suyo
    cuenta = task_result(t)          # espera, y da una copia en la memoria de Main
    Print "la: #{cuenta.get("la", 0)} veces"
    task_free(t)
end
```

- `task_start(f, valor)` copia `valor` al montón nuevo de la tarea y llama a `f(valor)`. Da un `Task[R]`, donde
  `R` es lo que devuelve `f`. El compilador conoce `R`, así que `task_result(t)` tiene su tipo.
- `task_result(t)` espera si hace falta y copia el resultado al montón de quien lo pide.
- `task_done(t)`, `task_free(t)`, `task_start_with(f, valor, pila, prioridad)` y `task_signal()` siguen como hoy.
- Compatible: `Task[Int]` se puede guardar en un `Int`, así que el código de hoy compila igual. Las funciones
  `@native` y `@extern` siguen entrando como ahora.

### Canales: `Channel[T]`

Para tareas que viven mucho y hablan muchas veces (una pestaña del navegador, un decodificador de fuentes).

```dash
struct Pedido
    texto: String
    tam: Int
end

struct Glifos
    texto: String
    ancho: Int
    pixeles: Int          # un búfer de buffer_alloc: memoria del sistema, viaja como número
end

struct Rasterizar
    pedidos: Channel[Pedido]
    hechos: Channel[Glifos]
end

func rasterizador(canales: Rasterizar) -> Int
    for p in canales.pedidos             # espera cada pedido; acaba cuando el canal se cierra y se vacía
        canales.hechos.send(pintar(p.texto, p.tam))
    end
    return 0
end

Main
    c = Rasterizar(channel(Pedido), channel(Glifos))
    for i in (1..cpu_cores())            # una tarea por núcleo; en el Amiga, cpu_cores() es 1
        task_start(rasterizador, c)
    end
    c.pedidos.send(Pedido("Hola", 16))
    g = c.hechos.receive()               # espera el primero que acabe
    c.pedidos.close()                    # las tareas salen de su for y acaban
end
```

| Qué | Hace |
|--|--|
| `channel(T)` | Un canal nuevo de `T`. Su tipo es `Channel[T]`. |
| `channel(T, n)` | Con sitio para `n` mensajes: `send` espera si está lleno. Sin `n`, no tiene tope (como un puerto del Amiga). |
| `c.send(v)` | Copia `v` y lo deja en el canal. No espera (salvo canal lleno). `false` si el canal está cerrado. |
| `c.receive()` | Espera un mensaje y da la copia. Cerrado y vacío: da el valor cero (`0`, `""`, `nil`). |
| `c.try_receive()` | Como `receive`, pero no espera: si no hay nada, el valor cero. |
| `c.pending()` | Cuántos mensajes esperan. |
| `c.close()` | Cierra el canal: ya no admite mensajes, pero los que tiene se pueden recibir. |
| `c.closed()` | `true` si está cerrado. |
| `for m in c` | Recibe uno tras otro hasta que el canal esté cerrado y vacío. |
| `c.signal()` | La señal que el canal da al llegar un mensaje, para `mui_wait_event_signals` y `Wait`. |

Varias tareas pueden mandar y recibir por el mismo canal. Cada mensaje lo recibe una sola. Así se reparte el
trabajo entre núcleos sin hacer nada más: el que queda libre coge el siguiente.

### En el bucle de eventos

La tarea principal no puede quedarse parada en `receive`, porque tiene ventanas. Dos formas:

```dash
EventLoop
    On Message c.hechos                  # nuevo: hay mensajes en ese canal
        while c.hechos.pending() > 0
            dibujar(c.hechos.receive())
        end
    end
    On Close
        Stop
    end
end
```

Con MUI, `mui_wait_event_signals(c.hechos.signal())` y después `try_receive`.

## Qué se puede mandar

Por un canal, como argumento de `task_start` o como resultado de una tarea:

| Tipo | Cómo viaja |
|--|--|
| `Int`, `Bool`, `Float`, `Double`, `Fixed`, enums | Su valor. |
| `String` | Una copia del texto. Los literales del programa no se copian: son de solo lectura y valen para todos. |
| `[T]`, `{String: T}`, `{Int: T}` | Una copia de la lista o del diccionario y de todo lo que lleva dentro. |
| Structs | Una copia del struct y de sus campos, hasta el fondo. |
| Un valor de tipo interfaz | Una copia del struct que es en realidad. |
| `Channel[T]` y `Task[R]` | No se copian: viaja el mismo canal o la misma tarea. Es lo único que se comparte. |
| Funciones de Dash (`Func`) | La función misma (el código es de todos). |
| `Pointer` y direcciones en un `Int` (búferes, imágenes) | El número. La memoria a la que apunta no se copia. Es del sistema, no de un montón, así que se puede pasar; quien la manda no debe tocarla mientras la usa otra. |

La copia respeta la forma de los datos. Si dos campos apuntan al mismo struct, en la copia también. Los ciclos
también se copian bien. Los campos `weak` apuntan a la copia si su destino va en el mismo mensaje, y si no, a `nil`.

El compilador da error si algo no se puede mandar: hoy no hay tipos así, pero lo habrá si entran tipos nuevos que
no se puedan copiar.

## Qué no puede hacer una tarea

El compilador lo comprueba en la función de la tarea y en todo lo que llama, como hace hoy.

- **Variables globales.** No las puede leer ni cambiar, salvo las `const`. Son de la tarea principal. Lo que una
  tarea necesite, que le llegue por su argumento o por un canal.
- **La interfaz.** Ventanas, `EventLoop`, MUI, GadTools, menús y dibujo en ventanas, solo desde la tarea principal.
  Una tarea puede dibujar en su propio búfer de píxeles y mandarlo.
- **Builtins sin revisar.** Cada builtin queda marcado como "se puede en tareas" o no. Al principio entran los de
  textos, matemáticas, búferes, zlib, ficheros y decodificar imágenes (la lista, en "T4 por dentro"; las listas y
  los diccionarios son del lenguaje, no builtins: se pueden). Los demás se van añadiendo según se revisen (los que
  guardan cosas en globales necesitan su propio sitio por tarea o un cerrojo).

## Cómo se copia por dentro

Mandar hace una copia plana del valor en un bloque de memoria del sistema, fuera de todos los montones: el
mensaje. Recibir rehace los objetos desde ese bloque en el montón de quien recibe, y libera el bloque.

Son dos copias. A cambio, el mensaje no es de nadie mientras espera en el canal: el que lo mandó puede acabar, y el
que lo recibe no comparte nada con él.

Una consecuencia para el que programa: mandar cuesta lo que ocupa. Mandar una lista de 100 000 elementos es copiar
100 000 elementos. Lo grande debe quedarse dentro de la tarea que lo usa, y por el canal pasar pedidos y resultados
pequeños. Los píxeles, en búferes, que viajan como número.

## Qué pasa al acabar

- **Al acabar una tarea**, su montón entero se devuelve al sistema de una vez. Lo que se hubiera quedado sin
  liberar dentro de la tarea (por un ciclo, por ejemplo) se libera igual. Es rápido: no recorre objeto a objeto.
- **Los mensajes que mandó y nadie ha recibido** siguen en el canal. Son del canal, no de la tarea, así que valen.
- **Un canal** vive mientras alguien lo tenga (una variable, un campo, un mensaje que espera). Con el último, se
  liberan los mensajes que le queden.
- **El resultado de una tarea** que nadie pide se libera con `task_free` o al acabar el programa.
- **Al acabar `Main`**, el programa cierra todos los canales. Las tareas que esperaban en un `receive` despiertan
  con el valor cero, o salen de su `for`. El programa espera a que acaben todas (como hoy) y se va.
- **Ctrl-C** para las tareas en la siguiente vuelta de un bucle, como hoy. Su montón se libera igual.
- **Si una tarea se queda sin memoria**, acaba con el error "no hay memoria", como con cualquier otro: un campo de
  `nil`, `program_exit`... Acaba solo ella, con resultado 0 (o `nil`), y su memoria se devuelve. El programa sigue, y al
  acabar da el código de la tarea si es mayor que el suyo (20 tras un error). En el Amiga, el mensaje sale por la salida
  del programa: la de una tarea es `NIL:`.

## Cómo se hace por dentro

- **El montón:** las globales de la memoria (listas de bloques libres, bloques grandes, pool, pila de temporales,
  contador, lista de objetos temporales) pasan a un struct, `_dash_hh`, en una dirección fija como antes. Es el montón
  de la tarea que corre. El código no sigue ningún puntero: lee y escribe ahí igual que antes.
- **En el Amiga:** exec puede llamar a un trozo de código cuando una tarea deja la CPU (`tc_Switch`) y cuando la
  coge (`tc_Launch`). Las tareas del programa los tienen: al salir guardan `_dash_hh` en su copia, al entrar cargan
  la suya. Son unos 300 bytes por cambio entre tareas del programa. Main los recibe al crear la primera tarea y los
  pierde al acabar. Un programa sin tareas no paga nada. Los canales, con `Forbid`/`Permit` cortos y una señal por
  tarea para esperar.
- **Con `cpu_start` (Trasfondo):** la medida de CPU usa los mismos ganchos. Los del montón acaban saltando por una
  celda que `cpu_start` apunta a los suyos, sea del mismo programa o de otro que mida. Al acabar, el programa no
  devuelve los ganchos que tenía: quien los puso pudo irse ya, y el siguiente `cpu_sample` lo engancha otra vez.
- **En AmigaOS 4 y MorphOS (un programa de 68000):** el planificador es código PowerPC. AmigaOS 4 llama a
  `tc_Switch` y `tc_Launch` como tal, y un gancho de 68000 congela la máquina entera (lo encontró Hangar, 2026-12-26);
  MorphOS no los llama, y las tareas se mezclan la memoria (visto con `--memcheck`). Allí
  (`FindResident`: "MorphOS" o "elf.library") no se tocan. Las tareas van por turnos (TURN_RUNTIME): solo la que tiene
  el turno, un semáforo, ejecuta código del programa, y quien lo coge pone su montón en `_dash_hh`. Lo suelta en cada
  espera del runtime (`Wait`, `WaitPort`, `DoIO`, `Delay`, semáforos, `SystemTags`, sockets, AmiSSL) y al preguntar
  sin esperar (`task_done`, los canales). La que calcula sin esperar no lo suelta hasta que acaba. En un Amiga cada
  espera cuesta mirar un puntero; pedir memoria, nada. `cpu_start` devuelve `false` allí. Además, `task_start` espera
  a que el proceso nuevo mire qué tarea le toca: en AmigaOS 4 la siguiente podía llegar antes.
- **En el escritorio:** `_dash_hh` es memoria propia de cada hilo (`__thread`). El escritorio usa las cabeceras de
  DashOS, así que el programa lleva `_DASH_HOST` para distinguirlos. Hilos de pthreads, y en Windows
  `CreateThread`, como hoy. Canales con un cerrojo y una variable de condición. En el directo de escritorio, el
  código ya no mira en línea si hubo temporales: lo mira `dl_tmp_release` (una llamada por vuelta).
- **En DashOS:** de momento sus tareas comparten el montón, como hasta ahora (solo C y números). Al acabar una tarea
  no se vacía nada. Darle uno a cada una queda como pregunta abierta (abajo).
- **El precio para un programa sin tareas:** medido el 2026-12-06 en A500 y A1200 (`tools/bench.py` y
  `dashc/bench/bench_run.py`, que gana `bench_memoria.dash`), por C y por el directo: todo entre -2 % y +2 %, el ruido
  de estas medidas. La única subida que se repite, +4 % en `struct_new` por C en el A1200, sale con el mismo código
  de gcc que antes, solo en otra dirección: es la caché de instrucciones del 68020. Una primera versión con un puntero
  al montón costaba hasta un 9 % en el A500; por eso se cambió a esta.
- **En el PC** (Linux x86-64, 2026-12-08, sobre dash3 dee1ac3, lo mejor de 5 vueltas de 20 millones): por C, todo
  entre -3 % y +1 %. Por el directo, textos entre -0,2 % y +1,1 %, y `struct_new` +6,5 %, `list_literal` +4 % y
  `list_push` +4,2 %: es la llamada a `dl_tmp_release` en cada vuelta (unos 0,3 ns). `dict_set` cambia de un 11 % a
  un 19 % según cómo quedó la memoria antes; medido solo, va un 15 % más rápido que antes. Si hiciera falta, el
  directo podría volver a mirarlo en línea leyendo el contador por el registro del hilo (`%fs` en x86-64).

### T2 por dentro: la copia

- **El mapa de cada struct.** El tipo de cada struct (`_DashType`) gana una lista de sus campos de texto, de objeto
  y `weak`, con su posición. Lo emiten los dos compiladores. Las listas y los diccionarios ya dicen qué llevan
  (números, textos, objetos o `Double`), y cada objeto sabe su tipo. Con eso basta una sola función del runtime para
  copiar cualquier valor, en C, que vale para los dos caminos y para todas las máquinas.
- **Empaquetar** (`_dash_msg_pack`) recorre el valor sin recursión, con una cola: así una lista enlazada de miles de
  structs no gasta pila. Cada objeto entra una vez en una tabla (puntero a número), y lo que apunta a él guarda su
  número: así salen bien los objetos compartidos y los ciclos. Los textos se copian en cada sitio. Los `weak` se
  resuelven al final: el número de su destino si va en el mensaje, y si no, `nil`. Todo va en un bloque de memoria
  del sistema.
- **Desempaquetar** (`_dash_msg_unpack`) hace dos pasadas sobre el bloque, en el montón de quien recibe: primero
  crea los objetos y después pone los punteros y las cuentas de referencias. El valor de arriba sale como temporal,
  como el de cualquier función.
- **`task_start(f, v)`** empaqueta `v` y la tarea lo desempaqueta en su montón. Al acabar `f`, la tarea empaqueta el
  resultado antes de vaciar su montón. `task_result` lo desempaqueta en el montón de quien lo pide (cada vez una
  copia nueva), y `task_free` libera el bloque. Con números, nada cambia: van como hoy, sin bloque.
- **Por C**, una función pequeña por cada `f` hace de puente entre el `_DashP` del runtime y los tipos de C de `f`
  (un `Float` va en otro registro en x86-64). **Por el directo**, las funciones ya reciben y dan un número del tamaño
  de un puntero: no hace falta puente. El runtime lo hace todo (`_dash_task_start_g`), con el tipo del resultado
  (número, texto u objeto) como argumento.
- **`Task[R]`** se puede guardar en un `Int`, y `task_result` de un `Task[R]` es de tipo `R`. El tipo se sabe cuando
  la tarea está en una variable, un parámetro o una global declarados `Task[R]`, o en una variable que recibe
  `task_start(f, ...)` en la misma función. Por C lo hace `compiler/task_values.py` antes del análisis; por el
  directo, `task_types` de `dashc/src/gen68k.c` antes de resolver los tipos. Un `Double` suelto todavía no se puede
  mandar: dentro de un struct, sí.
- **Las comprobaciones** de una tarea de valores, en los dos compiladores, en su función y en lo que llama: nada de
  variables globales (las constantes, sí) ni de ventanas y su `EventLoop`. Las tareas de solo números siguen con las
  reglas de antes, para no romper programas que ya funcionan. Los builtins, solo los revisados para tareas (T4).
- **DashOS** todavía no tiene tareas de valores (ver "Preguntas abiertas"): los dos compiladores lo dicen con un
  error claro. En el escritorio (Linux, Windows) y en el Amiga, sí.
- **Pruebas:** `tests/test_task_values.dash` (escritorio, por los dos caminos) y `dashc/tests/tareas_valores.dash`
  (Amiga A1200 y A500, los dos caminos con la misma salida).

### T3 por dentro: los canales

- **Un canal** es memoria del sistema, de todas las tareas, con una cola de mensajes del mismo formato que T2 (la
  copia no está en ningún montón). Cada mensaje lo recibe una sola tarea. Viven hasta que acaba el programa: al
  acabar se cierran primero (lo que espera en ellos se despierta: `receive` da el valor cero y un `for` sobre uno
  acaba), después se espera a las tareas y al final se liberan.
- **En el Amiga** basta `Forbid` para tocar la cola (una sola CPU). Quien espera duerme con una señal propia, que
  `send` y `close` le mandan. Ctrl-C también despierta una espera.
- **En el escritorio**, un cerrojo y una espera del sistema (`dash_plat_lock_*` y `dash_plat_cond_*`: pthreads en
  Linux, SRWLOCK y CONDITION_VARIABLE en Windows). El canal va por debajo de 2 GB, como las tareas: su número cabe
  en un `Int`.
- **`Channel[T]` es un `Int`** para todo lo demás, como `Task[R]`. Por C, `compiler/channels.py` cambia antes del
  análisis cada cosa que se hace con un canal por una llamada con los tipos de `T`. Por el directo lo hace `chan_rewrite`
  de `dashc/src/gen68k.c`. `T` se sabe en variables, parámetros y campos declarados `Channel[T]` o que reciben
  `channel(T)`, y en lo que devuelve una función `-> Channel[T]`.
- **`for m in c`** pasa a `while` con el mensaje cogido en el montón de la tarea, así que varias tareas pueden
  recorrer el mismo canal sin quitarse los mensajes.
- **`On Message c`**: el `EventLoop` espera también a la señal de cada canal (`c.signal()`) y ejecuta el cuerpo si
  hay mensajes. Por el directo, hasta 4 canales por `EventLoop`.
- **`cpu_cores()`** da los núcleos del sistema en el escritorio. En el Amiga, 1. En DashOS también 1 mientras sus
  tareas compartan la memoria.
- **Las tareas de solo números** ya no tienen las reglas de antes de T1 en el directo: desde T1 tienen su propio
  montón, así que pueden usar textos y listas. Siguen sin poder usar globales que no sean números, ni ventanas.
- **Medido** (Linux, 32 núcleos, con otra batería corriendo a la vez): 64 trozos de texto contados por tareas que
  sacan el trabajo del mismo canal. Con 1 tarea, 530 ms por C y 716 por el directo. Con 32, 56 y 75 ms: unas 9,5
  veces más rápido.
- **Pruebas:** `tests/test_channels.dash` y `tests/test_channels_window.dash` (con sus variantes `_directo`) en Linux,
  Windows y el Amiga con `--memcheck`; `dashc/tests/canales.dash` en A1200 y A500.

### T4 por dentro: qué builtins se pueden en una tarea

- **La lista** está en `compiler/amiga_builtins.py` (`TASK_SAFE`). Por el directo va en la tabla de builtins de
  dashc (`builtin_info[].task`, sacada de esa lista). Una tarea de valores que llama a otro builtin, en su función o
  en lo que llama, da un error que lo nombra. Las tareas de solo números siguen como antes.
- **Entran** los textos, las matemáticas, `Double`, UTF-8, los búferes y la búsqueda en ellos, zlib (`inflate`,
  `deflate`, `crc32`, `adler32`), las firmas `ed25519_verify`, `wildcard_match`, los ficheros, decodificar una imagen
  (`image_decode` y sus píxeles), las esperas (`time_delay`, `time_delay_ms`), las arenas, lo que mide la memoria y
  `cpu_cores()`.
- **Cómo se revisó:** el C de cada builtin y lo que llama, compilado con una sección por función, para ver qué datos
  escribibles toca de verdad (las relocaciones del objeto). Lo de cada tarea (su montón, `__thread`) vale; lo que es
  uno para todo el programa, no.
- **Arreglado para entrar:** los textos de una conversión (`"#{n}"`, `str_char`, un `Float`, un `Double`, un
  `Fixed`) salían de 16 búferes por tipo que rotaban, de todo el programa. Varias tareas a la vez se pisaban: en
  Linux, unos 6.000 fallos en 60.000 conversiones. Ahora cada tarea tiene los suyos (`_DashConv`): en el escritorio,
  `__thread`; en el Amiga, detrás de su montón, con un puntero en él (exec copia el montón en cada cambio de tarea:
  así no copia 1,4 KB más).
- **Fuera por ahora**, porque guardan su estado en un sitio del programa:
  - las expresiones regulares menos `wildcard_match` (`_dash_re` guarda la última búsqueda, para `regex_group`);
  - `sha1_*` y `sha256_*` (sus estados son números de una tabla del programa);
  - `file_copy_begin` y compañía (sus copias, otra tabla), `dir_read` y `dir_entry_*` (el directorio leído),
    `dir_change` y la consola;
  - `str_compare_locale` en el escritorio (pone el idioma la primera vez, sin cerrojo);
  - `json_scan`, `random`, la red, TLS, `run_*`, ARexx y todo lo que es de ventanas o pantallas.

  Cada uno necesita su estado por tarea o un cerrojo. Con eso hecho, se añade a la lista.
- **Arreglado de T3:** la señal que pide `c.signal()` (la de `On Message`) no se devolvía al acabar el programa. El
  AmigaOS de las pruebas lo dice ("returned with unfreed signal"); ahora se devuelve al liberar el canal.
- **Pruebas:** `tests/test_task_builtins.dash` (cuatro tareas a la vez con cada grupo, y la tarea principal
  convirtiendo números al mismo tiempo) por los dos caminos en Linux, Windows y el Amiga, y
  `tests/errors/tarea_builtin_sin_revisar.dash` (el error, por los dos compiladores).

## Fases

| Fase | Qué | Cómo se prueba |
|--|--|--|
| T1 | Montón por tarea en el runtime, por los dos caminos | Las baterías de siempre en Amiga (A500, A1200, 3.2), Linux y Windows, sin fallos; velocidad antes y después |
| T2 | `task_start` con cualquier valor, `Task[R]`, `task_result` con copia; comprobaciones del compilador | Tests nuevos con textos, listas, structs con ciclos; memcheck sin fugas |
| T3 | `Channel[T]`, `for m in c`, `On Message`, `c.signal()`, `cpu_cores()` | Varias tareas en varios núcleos en Linux: que vaya más rápido; en el Amiga, que no se pare la ventana |
| T4 | Builtins marcados para tareas: la lista crece | Un test por grupo de builtins dentro de una tarea |
| T5 | Documentación (BUILTINS, MANUAL, SINTAXIS, en español e inglés) | - |
| T6 | Tachyon: pestañas en tareas, estilo en paralelo | Fase aparte, después |
| T7 | Tachyon: fuentes y SVG fuera de la tarea principal | Fase aparte, después |

## Decisiones para el usuario

1. **Los nombres:** `Channel[T]`, `channel(T)`, `send`, `receive`, `try_receive`, `close`, `On Message`. ¿Valen?
2. **Globales:** una tarea no las ve (salvo `const`). La otra opción es que cada tarea tenga su propia copia,
   empezando de cero. Propongo prohibirlas: es más claro y no cuesta nada.
3. **Canal sin tope por defecto**, como los puertos del Amiga. Con `channel(T, n)` tiene tope.
4. **La interfaz, solo en la tarea principal.** Es lo que pide MUI, y lo más simple en todos los sistemas.
5. **El camino de 68k cambia.** Hasta ahora, Dash 3.0 dejaba el código del Amiga idéntico byte a byte. Esto lo
   cambia a propósito: el runtime guarda su memoria en un struct, que exec cambia en cada cambio de tarea.

El usuario aprobó las cinco el 2026-12-06.

## Preguntas abiertas

- **La memoria de cada hilo en DashOS.** En DashOS las tareas comparten el montón, y por eso allí solo pueden llevar
  C y números. Para darle uno a cada tarea hay que saber cómo guarda DashOS lo propio de cada hilo (`__thread`, un
  registro reservado o un puntero en el hilo) y cuánto cuesta leerlo. Hay que hablarlo con la sesión de DashOS cuando
  haya una abierta; hasta entonces, T2 y T3 no se prueban en DashOS.
