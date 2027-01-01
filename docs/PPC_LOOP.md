# Dash para PowerPC: AmigaOS 4 y MorphOS (diseño)

`./dash --aos4 programa.dash -o programa` hace un ejecutable de PowerPC para AmigaOS 4.1, y con `--mos`, para MorphOS, con
el mismo generador. Las notas de antes están en `docs/PPC_PLAN.md`.

## Decisiones

- **PowerPC directo, sin pasar por C** (2026-11-20): `dashc` genera las instrucciones.
- **También por C, solo como comprobación** (2026-12-26): `--gcc` con `--aos4` y `--mos`, para saber si un fallo es del
  generador o del runtime. Por hacer.
- **Lo que falte se arregla en Dash**, no con rodeos en los programas.
- **Los destinos de antes no cambian**: 68k, `--gcc`, Linux, Windows y DashOS.

## Destinos

| | AmigaOS 4.1 | MorphOS |
|---|---|---|
| Ejecutable | ELF32 `ET_EXEC` big-endian en 0x01000000 que conserva sus reubicaciones; símbolos `_start` y `__amigaos4__` | ELF32 reubicable, con el símbolo `__abox__` |
| Entrada | `_start(args, largo, SysBase)` | registros del 68k en el `EmulHandle` (r2) |
| Llamar al sistema | interfaces: `IExec->...`, `IDOS->...` | registros del 68k en el `EmulHandle` y salto (cabeceras `ppcinline`) |
| Registros prohibidos | r2, r13 | r2 (`EmulHandle`), r13 |
| TLS | AmiSSL 6.1 o posterior, que instala el usuario | la OpenSSL del sistema (`openssl4.library`, desde MorphOS 3.20) y sus certificados |

## Generador

`dashc-ppc`: el recorrido de `gen68k.c` con `tppc_base.c`, `tppc_ops.c`, `tppc_arith.c` y `tppc_opt.c`, como `ta64_*` y
`tx64_*`. Es de 32 bits y big-endian, así que las medidas de los datos (un campo, un elemento de lista, un puntero: 4
bytes) son las del 68k y no las de los destinos de 64.

- Registros: d0 = r3, d1 = r4, a0 = r11, a1 = r12, a2 = r30, el marco en r31, variables en r14-r29; r0 y r5-r10 de paso.
  r2 y r13 no se tocan nunca.
- **La pila no puede ser la de los otros.** En PowerPC, quien es llamado guarda su vuelta en 4(r1) del que llama: meter y
  sacar argumentos moviendo r1 la pisaría. Cada función reserva su marco entero al entrar, y "meter en la pila" es
  escribir en un hueco fijo, que se sabe al compilar por la profundidad. Los huecos se corrigen al cerrar la función,
  cuando se sabe la profundidad máxima.
- Llamadas con el convenio SysV: r3-r10, y el resto en 8(r1) y siguientes. Float y Double de `@extern`, en f1-f8.
- Float con la FPU, sin softfloat. PowerPC no avisa al dividir por cero: se comprueba, como en ARM.
- Un salto condicional llega a 32 KB: si el destino está más lejos, condición al revés y salto largo (26 bits).
- PowerPC común de 32 bits con FPU, sin AltiVec: vale para G3, G4, Sam y X5000. El A1222 no tiene FPU clásica; su sistema
  la emula, y ahí el Float irá lento.

## Enlace

`tools/ppc_kit.py` compila el runtime con el gcc de cada sistema y lo deja enlazado en un solo objeto (`rt.o`). Después,
`dashc/src/enlaza_ppc.c` une el programa con ese objeto y escribe el ejecutable, sin gcc: así compila también la orden
`dash` dentro del propio AmigaOS 4 (`python3 tools/ppc_kit.py aos4 -o dash`), que lleva el runtime dentro.

En MorphOS enlaza el gcc de su SDK, con el runtime en objetos sueltos: su `ld` pone el `__abox__` y las marcas que mira el
sistema. La orden `dash` dentro de MorphOS está por hacer.

El gcc es el del PATH, el de `DASH_AOS4_GCC` o el de un contenedor (`DASH_AOS4_IMAGEN`). Ni él ni el SDK de cada sistema
van en este repositorio.

## Runtime

Es el C del Amiga que genera `compiler/codegen.py`, adaptado por `dashc/runtime/ppc/adaptar.py`; no el de los destinos de
escritorio, porque aquí hay exec, dos, intuition y MUI de verdad. Las funciones de `ppc_rt.c` sustituyen, por su nombre, a
las que en el 68000 van en ensamblador, tocan los chips o dependen de sus registros.

- *Librerías*: en OS4 se abren también sus interfaces; `__USE_INLINE__` deja igual las llamadas. `bsdsocket.library` y su
  interfaz son de cada proceso (`dash_isocket`).
- *Lo que el sistema llama de vuelta* (ganchos, clases de MUI, interrupciones, el manejador de `input.device`, los
  `CX_CUSTOM` de commodities): MorphOS lo hace como en el 68000, con sus registros o su pila. Cada función va detrás de una
  puerta (`DASH_GATE*` de `dash_ppc.h`), que `adaptar.py` pone en todas. Una sin puerta para el sistema entero: con la de
  commodities, el ratón y el teclado se quedaban muertos.
- *Lo que MorphOS hace de otra forma* está en `mos_rt.c`: leer un punto en una pantalla sin paleta, `Flood` por tramos, las
  ventanas escondidas, los bitmaps de la tarjeta y TLS.
- *Los textos*: para saber si un texto es de Dash se miran los 12 bytes de delante, que pueden caer en una página que no
  es de nadie: se pregunta antes a la MMU (`dash_legible`).
- *Pilas* de los procesos y las órdenes que lanza el runtime: cuatro veces las del 68000.
- *Ventanas y gadgets*: Intuition no abre una ventana más baja que su barra de título, y GadTools no crea un campo de texto
  más bajo que su letra. Llevan un mínimo.
- *Menús de MUI*: son objetos de `menuclass` y sus paneles, capas sin ventana; `input_menu` los busca ahí.
  En MorphOS son ventanas aparte, y las opciones de los de MUI no se sabe dónde caen: con esos, `input_menu` da false. Allí
  un menú se queda abierto al soltar el botón, y el clic siguiente solo lo cierra: es del sistema.
- *El depurador* (`--debug`, los `dbg_*`): el NOP de cada línea se cambia por un `bl` a un trozo que el programa lleva para
  eso, y ese salta al depurador, que lo encuentra por una marca en los datos. El código está en páginas de solo lectura:
  mientras se depura, se abren con la MMU.
- *El perfilador* (`--profile`): lee el contador de tiempo del procesador a la entrada y la salida de cada función
  (`perfil.c`). La misma tabla que en el 68000, con tiempos exactos en vez de muestras.
- *Los juegos*: `scroll_screen_open`, y `screen_open_custom` con `screen_double_buffer`, abren una pantalla de 15 bits o
  más; el juego dibuja en un bitmap propio de 8 bits y `screen_flip` lo enseña centrado y ampliado un número entero de
  veces, a 50 imágenes por segundo como mucho. En esa copia van el scroll, las franjas, el campo de detrás, los colores por
  línea, el destello, el temblor, el marcador y los sprites de `sprite_put` (sin tope por línea). Solo se escriben las
  líneas que cambian.
- *La entrada*: `joy_*` por `lowlevel.library`; los botones del ratón y `mouse_dx`, por `input.device`; `beam_line`, por el
  reloj del procesador.
- *El sonido*: un proceso mezcla los cuatro canales (`sound_*`, `tone_play`, `sound_fx` y los módulos de `music_*`) en
  trozos de 20 ms, de 16 bits y estéreo, y los da a `ahi.device`: la primera unidad que tenga una salida elegida en las
  preferencias de AHI. Sin ninguna, el programa sigue en silencio.
- *La memoria*: `mem_chip_*` da 2 MB y `mem_fast_*` el resto. `AvailMem` cuenta aquí toda la memoria como de las dos.

## Etapas

- **P1.** Hola mundo en AmigaOS 4. Hecha.
- **P2 a P4.** El lenguaje, las ventanas, la red y TLS en AmigaOS 4. Falta la tabla de los builtins que no valen, con su
  mensaje, y las excepciones.
- **P5.** Forja y sus piezas en AmigaOS 4. En marcha.
- **P6.** Tachyon en AmigaOS 4, y Trasfondo, que necesita la carga de CPU por tarea (`cpu_*`).
- **P7.** MorphOS con lo mismo. Hecha, salvo la orden `dash` dentro de MorphOS y Forja.
- **P8.** Tachyon en MorphOS. En marcha.
- **P9.** El cliente de Hangar en los dos.

## Límites

- **Lo que toca el chipset del Amiga clásico no vale**: copper, blitter, sprites por hardware, `asm ... end` y los
  `@native` con ensamblador de 68k, lo de PiStorm y las interrupciones. El compilador tiene que decirlo con su línea; aún no
  lo hace en todos los casos.
- **ReAction** y **MiniGL** no existen en MorphOS.
- **`wb`** habla por ARexx con el Workbench, y Ambient tiene otras órdenes. Soltar iconos (`mui_on_drop`) sí va.
- **Un acceso a memoria mala** lo atiende el sistema, no Dash.
- **`cpu_start`** devuelve false: aún no se mide la carga por tarea.
- **MorphOS** no admite aún `--debug`.
- **Los dispositivos de DOS hechos en Dash** (`handler_*`) se quedan esperando en MorphOS: por hacer.
- **Nada está probado en una máquina real.**

Marcas para las pruebas (`tests/test_*.dash`): `# ppc-skip: motivo` deja una fuera y `# ppc-line N: texto  (motivo)` cambia
la línea N de su salida, solo cuando la diferencia es del sistema. `# mos-skip` y `# mos-line`, lo mismo solo en MorphOS; una
`# mos-line` manda sobre la `# ppc-line` de esa línea.
