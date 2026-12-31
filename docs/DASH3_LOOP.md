# Dash 3.0: Linux, Windows y macOS (y después MorphOS y AmigaOS 4)

Plan y bitácora del /loop de Dash 3.0 (empezado el 2026-12-04, rama `dash3`, worktree `.worktrees/dash3`). Idea del usuario: el mismo programa Dash compila para el Amiga y para los sistemas
de escritorio. Motivo: SantiDarkG está haciendo un programa de 3D para AmigaOS que hoy no se puede llevar con
facilidad a otras plataformas.

## Decisiones del usuario (2026-12-04)

- **Orden:** escritorio primero (Linux, Windows, macOS). PPC (`docs/PPC_PLAN.md`) después.
- **Los dos caminos:** `./dash` directo (sin C) desde el principio y `./dash --gcc` por C. Como siempre, todo
  cambio del lenguaje va en los dos.
- **API de Amiga en el escritorio:** se imita. Un programa de Amiga escrito en Dash debe funcionar en el
  escritorio sin cambios (ventanas, gráficos, sonido, entrada, GadTools, ReAction, MUI, 3D).
- **Y además lo del sistema anfitrión:** el programa puede usar GTK, Qt, Cocoa, Win32/WinUI y cualquier otra
  biblioteca del sistema (FFI).
- **Qt, obligatorio** (lo dijo el usuario el 2026-12-04): dos usos. Como motor nativo de GadTools, ReAction y
  MUI (E8), junto al de Win32 y el de GTK 4: en Linux con KDE el programa se ve como el resto. Y como toolkit
  que el programa usa directamente (E10). Va por una biblioteca puente en C++ con API en C.

## Punto de partida

- `dashc` ya genera 68k (`t68k_*`) y AArch64 (`ta64_*`) sobre una capa común, con punteros de 64 bits de verdad
  en AArch64 (`docs/AARCH64_LOOP.md`). El runtime tiene funciones de plataforma enchufables (`plat.c`:
  `DASH_PLAT_LINUX` y DashOS).
- **Linux ARM64 ya funciona en consola**, por los dos caminos: `tools/dashos_run.py [--directo] prog.dash` da un
  ELF estático que habla con el kernel (write, exit, mmap) y corre en `qemu-aarch64`. Probado el 2026-12-04 con
  un bucle y `Print`. No hay opción para el usuario ni ventanas: `Window` falla al enlazar (`_dash_wait`...).
- No hay generador de x86-64 ni formatos PE (Windows) ni Mach-O (macOS).
- `@extern("x.library")` llama a librerías de Amiga. Es la base para llamar a las del anfitrión.
- La caja Amiga de DashOS (`~/Projects/dashos/caja`, `caja-linux`) ya implementa exec, dos, intuition y
  graphics sobre Linux (Wayland), y el chipset en `caja/chips`. Está hecha para programas 68k emulados (memoria
  del Amiga, big-endian), no para código nativo, pero sus piezas pueden servir. Antes de tocarla, hablar con quien
  lleve DashOS.

## Lo que cambia según el sistema

| | Linux | Windows | macOS |
|--|--|--|--|
| Procesadores | x86-64, ARM64 | x86-64, ARM64 | ARM64 (Apple), x86-64 (Intel, a extinguir) |
| Formato | ELF | PE/COFF | Mach-O |
| Llamar al sistema | kernel directo o libc | solo por DLL (kernel32, user32...) | solo por libSystem (las llamadas al kernel no son estables) |
| Convención de llamada x86-64 | System V | Microsoft (rcx, rdx, r8, r9 y 32 bytes reservados) | System V |
| Requisito extra | enlace dinámico para GTK | tabla de importaciones | firma de código ad hoc obligatoria en ARM64; enlace con dyld |
| Pruebas en este PC | nativo y qemu | wine (no instalado) | ninguna: hace falta un Mac |

## Toolkits del anfitrión: lo que se puede y lo que no

- **GTK 4:** API en C. Directo. Sus ficheros `.gir` describen toda la API: se pueden generar los enlaces de Dash
  solos (también GLib, GStreamer, libadwaita).
- **Cocoa (AppKit):** sigue siendo el toolkit de macOS. Es Objective-C, pero se llama desde C con
  `objc_msgSend`: viable. **SwiftUI** (el nuevo de Apple) solo se usa desde Swift: fuera.
- **Win32:** API en C. Directo.
- **WinUI 3** (el nuevo de Microsoft, Windows App SDK): es WinRT, interfaces COM. Se puede llamar por sus tablas
  de funciones, pero es mucho trabajo. Más adelante.
- **Windows Forms:** es .NET. Habría que arrancar el runtime de .NET dentro del programa. No compensa: fuera,
  salvo que el usuario diga lo contrario.
- **Qt (obligatorio):** es C++, sin API en C. Necesita una pequeña biblioteca puente en C++ (compilada aparte, o por el camino
  de C). Viable, con ese coste.

## Ventanas: estilo Flutter por defecto, nativo a elección (lo decidió el usuario, 2026-12-05)

Por defecto, GadTools, MUI y ReAction en el escritorio se dibujan con el kit de DashOS, igual en todos los sistemas
(como Flutter). Con una opción al compilar (`./dash --nativo`, nombre por confirmar), el programador elige los
controles nativos de cada sistema. Encaja con lo que hay:
- GadTools: la tabla de motores de `amiga_motor.h` (hoy "amiga" y "win32") gana un motor "kit", que pasa a ser el de
  por defecto en el escritorio; los nativos (win32, GTK/Qt, Cocoa) entran con `--nativo`.
- MUI: hoy, el kit (E12a). Con `--nativo`, otra versión de los `mui_*` por toolkit (grupos de MUI a cajas de GTK y
  layouts de Qt, Win32, Cocoa).
- ReAction: igual, kit por defecto y nativo a elección.
En Linux nativo, según el escritorio (lo decidió el usuario): KDE con Qt, GNOME con GTK; en los demás (niri con
DMS...), por decidir. Como DMS (DankMaterialShell): sus paneles los dibuja él con Material 3 (lo nuestro por
defecto) y a las apps GTK y Qt solo les da colores Material con matugen (`~/.config/gtk-4.0/dank-colors.css`,
`~/.local/share/color-schemes/DankMatugen.colors`); un programa de Dash con `--nativo` los coge sin hacer nada.
En los demás escritorios, Qt (lo decidió el usuario): DMS ya le da sus colores. El kit lee los de DMS: E12a (5).

## Fases

Cada fase deja algo usable y probado. El camino de 68k sigue idéntico byte a byte (`dashc/tests/identicos.py`).

- **E1. Opción de usuario y Linux ARM64.** `./dash --linux prog.dash -o prog` (y `--windows`, `--macos`, con
  `--arm64`/`--x64`; por defecto, el procesador del PC). Sale de lo que ya hay: consola, texto, ficheros,
  listas, structs, matemáticas. El runner de tests gana un modo `--host` que compila y ejecuta los tests de
  consola en Linux (nativo o qemu), sin emulador de Amiga.
- **E2. x86-64 directo.** Generador nuevo `tx64_*` sobre la capa común, como `ta64`. ELF de Linux x86-64. Por C,
  clang. Con esto, los tests corren nativos en este PC.
- **E3. Enlace dinámico y FFI del anfitrión.** `@extern("libgtk-4.so.1")` en el directo: ELF dinámico (DT_NEEDED,
  PLT/GOT), tipos de C (punteros, structs por valor, callbacks). Base de todo lo que sigue.
- **E4. API de Amiga en el escritorio, nivel 1.** Builtins de ventanas, gráficos 2D, entrada, sonido, tiempo y
  ficheros (dos) sobre una capa común (SDL3: los tres sistemas). Rutas de Amiga (`RAM:`, `PROGDIR:`, `T:`) a rutas
  del anfitrión.
  Cómo (decidido al empezarla, 2026-12-04): por C, el programa con ventana ya genera en Linux el mismo C que en el
  Amiga; solo faltan intuition y graphics. Se imitan en `runtime/anfitrion/amiga/` sobre SDL3: cabeceras propias
  de 64 bits con lo que tocan los runtimes (Window, Screen, RastPort, BitMap, IntuiMessage, ViewPort...) y las
  funciones (OpenWindowTags, GetMsg/ReplyMsg/WaitPort, SetAPen, Move/Draw, RectFill, WritePixel, Text,
  SetRGB4/SetRGB32, BltBitMapRastPort...). Cada ventana dibuja en un búfer de 8 bits con su paleta, como el
  Amiga, que SDL presenta. Así los runtimes de Window, EventLoop y gfx_* valen sin tocarlos, y el directo los
  enlaza igual. Orden: ventana y eventos (cerrar, teclas, ratón), dibujo básico y texto (topaz 8), paleta, bitmaps
  y blits; después pantallas, menús y sonido. Pruebas sin ventana: SDL con el vídeo "offscreen" y una captura PNG
  del búfer.
- **E5. 3D.** `gl_*` (MiniGL, que ya imita OpenGL) a OpenGL del anfitrión (o Vulkan/Metal por debajo más
  adelante). Prueba de fuego: el programa de SantiDarkG, si está en Dash (preguntar).
- **E6. Windows.** PE/COFF con tabla de importaciones y la convención de Microsoft; x86-64 y ARM64. Por C,
  clang con mingw-w64. Pruebas con wine; al final, en un Windows de verdad.
- **E7. macOS.** Mach-O con dyld (chained fixups), libSystem y firma ad hoc; ARM64 y x86-64. Por C, clang con el
  SDK de macOS. Pruebas solo en un Mac.
- **E8. API de Amiga, nivel 2.** GadTools, ReAction y MUI sobre controles nativos (GTK, Cocoa, Win32): el diseño
  de ReAction y MUI (grupos que se reparten el espacio) encaja con los tres. ReAction lo pidió el usuario
  (2026-12-04). Los `.dashui` del editor visual valen tal cual.
- **E9. Chipset.** Copper, blitter, sprites y pantallas de Amiga dentro de una ventana (un framebuffer con su
  paleta), para juegos y demos. Mirar si sirve `caja/chips` de DashOS.
- **E10. Toolkits del anfitrión.** Enlaces de GTK 4 generados desde `.gir`, Cocoa por `objc_msgSend`, Win32;
  después Qt (puente C++) y WinUI 3.
- **E11. Paquetes.** Instalador o paquete por sistema (AppImage/deb, zip o MSI, `.app`), y Forja/VS Code con el
  destino elegible.

Prueba de fuego grande: Tachyon en Linux x86-64 (mirado el 2026-12-04: 278 ficheros `.dash`, 557 de C con QuickJS,
328 usos de `mui_`, 87 `@extern` a librerías de Amiga, red con bsdsocket y AmiSSL). Necesita E2, E3, E8, red y TLS
del anfitrión (OpenSSL en vez de AmiSSL) y su C por el compilador del sistema. De paso, Tachyon se podría
desarrollar y probar en el PC sin emulador.

- **E12. Tachyon como prueba general** (lo pidió el usuario, 2026-12-04): Tachyon compilado para Linux x86-64 y
  para DashOS nativo en x86-64. Medido ese día por C para Linux: de 241 builtins que usa, le faltan 38, todos `mui_`
  (lienzo, ventanas, visibilidad, temporizador...); en DashOS, esos 38 y `arg`/`arg_count`. Sus `@extern` son a su
  propio C (QuickJS, vídeo, lienzo). Partes:
  - E12a. MUI en el escritorio y en DashOS: los 82 `mui_` (Tachyon usa 38 que aún no hay). Por eso va antes que los
    motores GTK y Qt de GadTools: MUI se adelanta dentro de E8.
    Los 37 que faltan (2026-12-05): sobre todo `mui_canvas*` (la página se pinta ahí, con `gfx_*`, `SetAPen`,
    `RectFill`, `BltBitMapRastPort` y `gfx_rgb_draw_scaled`), más tamaño, visible, activo, temporizador, ayuda,
    soltar ficheros y ventana (mover, pantalla completa, icono). En DashOS nativo no hay `gfx_` (no hay
    graphics.library); en el escritorio, la imitada de E4 (bitmaps de 8 bits con paleta). Pasos:
    - C1. Kit: un control "zona" (DashOS: kit y kit-c) con su búfer de píxeles y sus eventos (clic, rueda, teclas,
      movimiento, puntero dentro), en una rama de DashOS.
    - C2. Escritorio: `mui_canvas_*` en el runtime de MUI de DashOS: la función de dibujo pinta con `gfx_` en un
      RastPort de E4 (bitmap del tamaño de la zona) y se pasa a ARGB al búfer de la zona.
    - C3. DashOS nativo: la parte de gráficos de E4 (`amiga_gui.c` sin SDL: RastPort, bitmaps, paleta, texto)
      también para DashOS, para que haya `gfx_` en la zona.
    - C4. Los demás `mui_*` que faltan.
    - C5. Bitmaps de 32 bits (lo de RTG: color directo, imágenes sin paleta).
  - E12b. `./dash --dashos --x64`: DashOS en x86-64 (S30 de DashOS: "los builtins de DashOS en x86, sesiones de
    Dash"). Directo con el generador `tx64`, y por C con clang; la entrada al kernel por `syscall`. Pruebas en el
    QEMU de x86 de DashOS.
    Pasos (2026-12-05): (1) el runtime de DashOS en x86-64: plat.c con `syscall` (número en rax, argumentos en rdi,
    rsi, rdx, r10 y r8; los mismos números que en ARM), el reloj con rdtsc, `_start`; `./dash --dashos --x64 --gcc`
    y todos los tests de DashOS compilados ("build"); (2) el directo, `dashc-x64` con ese runtime; (3) kit-c para
    `x86_64-unknown-none` y los `mui_*`; (4) en la imagen de x86 de DashOS, con la sesión de DashOS: `dash-ventana`
    de x86 y su prueba de arranque (como en ARM: `make -C kernel kit-c`); (5) Tachyon: sus librerías de C para
    DashOS x86, la red por los sockets de POSIX de DashOS (P3) y captura en QEMU.
    Hechos (1) y (2), y una cosa más: el runtime de DashOS con las llamadas de Linux (`DASH_PLAT_LINUX`, lo que en ARM
    va con qemu-aarch64) también en x86-64, así la batería de DashOS corre en este PC tal cual.
  - E12c. El C de Tachyon (`src_c`, QuickJS): bsdsocket a los sockets del sistema y AmiSSL a OpenSSL en Linux; en
    DashOS, su red.
  - Meta: Tachyon abre una página en Linux x86-64 y en DashOS x86-64, con captura.
  - Lo que vio el usuario probando Tachyon en Linux (2026-12-05), por orden: (a) youtube.com lo tira (SIGSEGV en
    `_dash_str_alloc_own` desde `_dash_dict_put`, en el cálculo de estilos: un puntero de la lista libre de la caché
    de bloques machacado, o sea memoria escrita tras liberarla o por fuera de su bloque; buscarlo con `--memcheck`);
    (b) Inicio y Fin no mueven el cursor en los campos de texto (en el kit; en el Amiga tampoco, en el String de
    MUI); (c) las fuentes web pequeñas se ven mal: se pasan a un TextFont de 1 bit sin suavizado; en el escritorio,
    glifos con grises (cobertura de 8 bits) mezclados al pintar; y los iconos de fuentes como Font Awesome salen
    como cuadros, y `text-transform: uppercase` deja la ó en minúscula.
  - E12d (lo pidió el usuario, 2026-12-05): Tachyon también en ARM (Linux AArch64 y DashOS AArch64) y en Windows.
    Cuando cada versión funcione, su release en GitHub (FreeMEM/tachyon) y en la web de Tachyon, con el visto bueno
    del usuario.
  - E12e (lo pidió el usuario, 2026-12-05): lo mismo con Titán Kaizark (`~/Projects/titanforce`, antes Titan Force:
    3D con MiniGL, los `gl_*` de E5) y todo el set de Forja (`~/Projects/forja` con sus extensiones Contar, Demos,
    Escenas, Git, Inferencia, Mapas, Sprites y Taller3D; `forja-disenador`): Linux, Windows, DashOS, x86-64 y ARM,
    con releases cuando funcionen. Cambia la decisión del 2026-11-16 de que Forja no estaría en DashOS. Va después
    de que Tachyon abra páginas en Linux; cada fallo que salga se arregla en Dash, como con Tachyon.
    En curso (2026-12-05): Titán Kaizark en Linux x86-64 lo lleva la sesión titanforce-ae (worktree
    `.worktrees/titan-linux`, rama titan-linux desde dash3 con la rama acabados de `lib/motor3d.dash`); lo que toque
    del compilador o del runtime lo pasa a dash3 esta sesión. Windows, ARM, DashOS y Forja, aquí.
  - Qué gana cada programa de Dash: los arreglos van al compilador y al runtime, no a Tachyon. Un programa solo en
    Dash compila para el escritorio sin cambios; uno con su propio C (como `src_c` de Tachyon) necesita que ese C
    compile allí (ifdefs, sus librerías con `tools/build_anfitrion.sh`).

- **E13. PowerPC: MorphOS y AmigaOS 4** (el usuario lo recordó el 2026-12-05: "también tiene que compilar para
  PPC", para generar programas de MorphOS y AmigaOS 4). Es parte de Dash 3.0, no algo de después. Según
  `docs/PPC_PLAN.md`: por C con los gcc cruzados (`ppc-morphos-gcc`, `ppc-amigaos-gcc`) y directo, con un
  generador PPC en el compilador directo. La API de Amiga se queda (las mismas librerías en los dos, con sus
  diferencias: interfaces de OS4, MUI 4/5 de MorphOS), y los mui_* van a la MUI de verdad. El diseño, en
  `docs/PPC_LOOP.md`. WarpOS/PowerUP, detrás.

## Lo que no se puede imitar

Lo que toca el hardware del Amiga por direcciones (`peek`/`poke` a `$DFF000`, ensamblador 68k en línea, `@native`
con código de Amiga) no funciona en el escritorio. El compilador debe decirlo al compilar, con la línea, no fallar
al ejecutar. Los builtins que solo tienen sentido en Amiga se marcan como los de DashOS (`needs_dashos`).

## Máquinas de prueba (todo emulado; mirado el 2026-12-04)

No hay Mac ni Windows de verdad. Todo se prueba emulado en este PC.

- **Windows 11** (x86-64, 25H2), listo el 2026-12-04: `~/.cache/dash-emu/win11` (no va al repo). Sale de la
  base `win11-ntfs` de AmiCachy, copiada en un disco propio de 26 GB. `vm.py start` la arranca sin ventana (unos
  4 min); `ssh -F ~/.cache/dash-emu/win11/ssh_config win11` entra con la llave `~/.ssh/id_dash_win` (usuario
  `tester`, contraseña `Dash3tester`); `vm.py shot x.png` captura la pantalla, `vm.py type`/`key` teclea, `vm.py
  stop` apaga. Probado: un `.exe` de llvm-mingw corre ahí por SSH. Desde el 2026-12-04 entra sola en el escritorio
  (AutoAdminLogon): por SSH no hay escritorio, y OpenGL sin él no deja leer sus píxeles. Con
  `DASH_WINDOWS_DESKTOP=1`, lo que pide ventanas de verdad (`SDL_VIDEO_DRIVER=windows`, los tests de `gl_*`) corre
  ahí con una tarea programada interactiva (`tools/anfitrion.py`).
- **wine** 10 en pegaso (`ssh pegaso`), para las pruebas rápidas: probado con el mismo `.exe`.
- **Compilador para Windows:** llvm-mingw 20261202 en `~/.local/opt/toolchains/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64`
  (x86-64 y ARM64; sin `sudo`). Es el `gcc` del camino por C y da las bibliotecas de importación al directo.
- **macOS:** un colega del usuario tiene un Mac con M2 (2026-12-04). Prueba el ARM64 nativo y el x86-64 por
  Rosetta, así que no hace falta emular macOS. Las pruebas de E7 se juntan en tandas: un guion que compila nada,
  solo ejecuta los binarios ya hechos y devuelve la salida. Falta saber si da acceso por SSH o lo ejecuta él.
- **MorphOS:** falta la máquina de pruebas.

## Preguntas abiertas

- Vulkan (lo preguntó el usuario, 2026-12-04): con E3 se llama a `libvulkan`/`vulkan-1.dll` como a cualquier
  librería de C (en macOS, MoltenVK sobre Metal); en E5 los `gl_*` van a OpenGL y más adelante a Vulkan/Metal por
  debajo, sin cambiar el programa. ¿Builtins `vk_*` propios de Dash? Sería una fase aparte: por decidir.

- GTK y Qt en el Amiga (lo preguntó el usuario, 2026-12-04; estudio): un programa de Dash con GTK o Qt directos
  (E10) hoy no compilaría para AmigaOS, MorphOS ni DashOS nativo. Lo que hay fuera: Qt 6.2 para AmigaOS 4.1
  (alfkil/amiga-qt6, LGPL, PPC, C++, sin WebEngine); de Qt en MorphOS solo una recompensa (Qt 5.4) sin fecha de
  final; para 68k, nada. GTK-MUI (GTK 1.2/2 sobre MUI, LGPL) sin mantener para AmigaOS y MorphOS, y su API no es la
  de GTK 4. Propuesta: el mismo truco que E8 al revés. Desde Dash, GTK y Qt se usan por una capa de Dash (los
  enlaces generados de GTK y el puente C++ de Qt); en el Amiga esa capa se escribe sobre MUI: ventana, cajas y
  rejilla (grupos de MUI), botón, casilla, campo, lista, deslizador, menús, señales (notificaciones de MUI) y
  dibujo básico (RastPort). En DashOS nativo, sobre su kit; o el programa de Linux en la caja Linux, sin tocar.
  Un subconjunto, no todo GTK: fuera CSS, Cairo completo, GtkWebView, QML y WebEngine; el compilador avisa de lo
  que no está en el Amiga, como ya hace con lo que no está en Linux. En AmigaOS 4, más adelante, el Qt 6 de verdad
  por el puente. El usuario no lo quiere aún (2026-12-04): un GTK a medias no le convence. Tampoco entra por ahora
  un motor "material" (Material 3 dibujado por Dash para GadTools, MUI y ReAction), que se habló ese día.

1. ¿El programa de 3D de SantiDarkG está escrito en Dash? Si no, ¿en qué (C, AMOS, Blitz)?
2. ¿Nombre del destino en la orden: `--linux`/`--windows`/`--macos` o `--target linux-x64`?

## Cómo trabaja el loop

- Cada vuelta: mirar el uso semanal (`~/.claude/state/uso-7d.txt`; a partir del 90 %, parar en un punto seguro y
  apuntarlo), coger el siguiente paso pendiente, hacerlo, probarlo, apuntarlo aquí con su commit.
- Antes de fusionar en main: `python3 tests/run_tests.py`, `make -C dashc test` y `dashc/tests/identicos.py` (el 68k
  idéntico byte a byte). Fusionar con PR al acabar cada fase.
- Los dos caminos en cada cambio del lenguaje. Lo de Amiga no cambia.
- Otras sesiones tocan `dashc` y `codegen.py` (Tachyon, Dash más rápido, DashOS): fusionar `origin/main` a menudo.

## Bitácora

- 2026-12-04: plan, máquinas de prueba (Windows 11 por SSH, wine en pegaso, llvm-mingw). Empieza E1.
- 2026-12-04, E1 (997113d): `./dash --linux` para ARM64 por los dos caminos (qemu-aarch64). Decisión: en el
  escritorio el runtime va sobre la libc del sistema (glibc, libSystem, ucrt), no con llamadas directas: macOS y
  Windows lo exigen y GTK/SDL la necesitan. `runtime/anfitrion/posix.h` (`DASH_PLAT_POSIX`) da las funciones de
  plataforma; `dos.c` gana una parte POSIX con los volúmenes del Amiga en carpetas del PC (RAM:, T:, ENV: en
  `$TMPDIR/dash-UID`, ENVARC: en `~/.config/dash`, PROGDIR: la del ejecutable; `$DASH_X_DIR` manda).
- 2026-12-04, E1: `DASH_HOST` (linux, windows, macos) junto a `DASH_TARGET=dashos`: fecha y orden de textos con
  el locale del sistema (strftime, wcscoll), variables de entorno, memoria libre, espacio en disco, `system()`.
  `./dash --linux` en un PC x86-64 compila por C con clang (el directo x86-64 es E2). Arnés:
  `tests/dashos_tests.py --anfitrion`, con `# anfitrion-line` y `# anfitrion-skip`; lo de fases posteriores
  (ventanas, red, tareas, MUI, @extern...) cuenta aparte. Linux x86-64 por C: 163 bien, 327 de fases
  posteriores, 0 fallos. DashOS sin cambios por los dos caminos.
- 2026-12-04, E2: `dashc-x64`, el directo para x86-64 (`dashc/src/tx64_*.c`, calcado de ARM64: d0 = rax, d1 = rcx,
  variables en rbx y r12-r14, llamadas de System V, Float con SSE). El objeto ELF se enlaza con clang y la libc;
  el runtime directo de escritorio sale de `dashc/runtime/dashos/build.py --anfitrion linux-x64`. `./dash --linux`
  en x86-64 ya va directo (`--gcc`, por C). Tests de consola: 149 bien y ningún fallo (por C, 163; la diferencia son huecos del
  directo, que también tiene ARM64). Velocidad: entre 1,4 y 2 veces más lento que clang -O2.
- 2026-12-04, E2, arreglos de paso (sirven también a ARM64 y al Amiga): una variable local pisaba el hueco del
  primer parámetro en funciones con muchas variables (`test_inflate_auto` de ARM64 ya pasa); `[1, 0.5]` da una
  lista de decimales en el directo, como por C; `json_scan` solo, sin más textos, no compilaba; `Wait` en el
  directo de DashOS y escritorio.
- 2026-12-04, E3 (1): `@extern("nombre")` en el escritorio llama a la librería del sistema `libnombre`, por los dos
  caminos. El directo escribe sus nombres en `.deplibs` del objeto; por C, `#pragma comment(lib)`. Los dos los lee
  lld como `-lnombre` (Windows y macOS tienen lo mismo: `.drectve` y `LC_LINKER_OPTION`). Un `int` de C se extiende
  a 64 bits; `-> Pointer` vuelve entero. Por C, cada `@extern` lleva nombre propio atado al símbolo, para no chocar
  con las cabeceras de la libc. Test: `tests/dashos/test_anfitrion_extern.dash` (libc y zlib).
  Pendiente: por C, una `@extern` con el nombre de un builtin (`abs`, `adler32`) llama al builtin (el directo, a la
  de C); funciones de Dash como callbacks de C con `Int` (un negativo llega sin signo: un `Pointer` es `Int` en el
  directo y no se puede extender); structs por valor.
- 2026-12-04, E3 (2): `Float` y `Double` en `@extern` en el escritorio, por los dos caminos (x86-64 y ARM64: van
  en xmm/d; `al` con cuántos, para las variádicas). Test con la libm: `test_anfitrion_extern_fp.dash`.
- 2026-12-04: E1, E2 y la primera parte de E3 fusionadas en main (PR #237, 51e1836; runtime del 68000 rehecho en
  main, 76ab826). Comprobado: run_tests 860/860, `make -C dashc test` en A1200 y A500 bien, identicos 3660/3666
  (los 6, el arreglo de listas mixtas). Empieza E4 (intuition y graphics sobre SDL3).
- 2026-12-04, E6 (1, faca54e): `./dash --windows --gcc`, un .exe de Windows x86-64 por C con llvm-mingw (ucrt). Lo de
  Win32 va en `runtime/anfitrion/win32.c` (aparte: `windows.h` choca con los tipos del Amiga); `dos.c` gana lo
  de Windows (caminos `C:/x`, fechas con `_utime`, el comentario en el flujo NTFS `fichero:amiga.comment`, borrar
  o fechar algo protegido contra escritura como en el Amiga). Un manifiesto pone el programa en UTF-8. RAM:, T: y
  ENV: en `%TEMP%\dash`, ENVARC: en `%APPDATA%\dash`. Idioma, formato de fecha y prioridad, de Windows. Arnés:
  `DASH_WINE_HOST=pegaso tests/dashos_tests.py --windows` (con wine aquí o por ssh). Windows por C: 163 bien,
  0 fallos (Linux por C, 169; directo, 151). Wine falla en `mbsrtowcs` con UTF-8: el orden de textos decodifica
  el UTF-8 él mismo, en todos los sistemas. Pendiente: el directo (COFF y la convención de Microsoft), un
  `long` de 32 bits en Windows (`dash_plat_now_us` da la vuelta a los 71 minutos).
- 2026-12-04, E6 (2, 6d811a5): la batería en el Windows 11 emulado, sin wine: `DASH_WINDOWS_SSH="-F
  ~/.cache/dash-emu/win11/ssh_config win11" tests/dashos_tests.py --windows` (cmd por ssh; cada test en un cajón
  del usuario). 163 bien, 0 fallos, como con wine.
- 2026-12-04, E4 (1, 8037e69): intuition y graphics imitadas sobre SDL3 (`runtime/anfitrion/amiga/`: `amiga_gui.h` declara lo
  que usan los runtimes; lo que no hay responde como un Amiga sin ello: `OpenScreen` da NULL, sin sprites ni
  datatypes). Ventanas con bordes del Amiga, eventos (cierre, teclas con sus códigos, ratón, INTUITICKS, tamaño),
  `On Timer`, `WaitTOF`, dibujo, texto con fuente 8x8, bitmaps de planos y lápices; los registros de la CIA y del
  chipset que leen `mouse_wait`, `joy_*` y `key_down`, en una página en su dirección. Por C en Linux; sin pantalla,
  `DASH_EVENTS` mete eventos y `DASH_SHOT` guarda un PNG; marca de test `# anfitrion-env:`. Linux por C: 192 bien
  (antes 165); 55 de 79 tests de ventanas compilan. El C del Amiga, idéntico. Pendiente: gadgets, menús y GadTools
  (E8), interrupciones, copper, pantallas propias y de 24 bits, el directo. Decisión pendiente: las plantillas
  guardan punteros en LONG y etiquetas en `(ULONG)`; hoy se reescriben con expresiones regulares en el C del
  escritorio (`_host_gui`): lo sano es `_DashP`/`IPTR` en las plantillas (mismo binario de Amiga, otro texto de C).
- 2026-12-04, E6 (3, 7ada7f0; 2f75f8f: `./dash --windows` va directo): el directo para Windows, `dashc-x64 --windows`: la convención de Microsoft (rcx, rdx, r8, r9;
  32 bytes para el llamado en cada llamada; rsi y rdi se guardan; un decimal de `@extern` va en su xmm y en su
  entero) y el objeto COFF (`dashc/src/coff.c`; `@extern` en `.drectve` como `-defaultlib:`). Un marco de 3 KB o
  más tantea la pila con `___chkstk_ms` (Windows la hace crecer por una página de guarda). El runtime directo,
  con llvm-mingw (`build.py --anfitrion windows-x64`). `@extern("c")` no hace falta en Windows (la ucrt va
  siempre) y `@extern("z")` usa una `libz.a` de las fuentes de Dash. Por C, las librerías de `@extern` van como
  `-l` (clang con mingw no lee `#pragma comment(lib)`). Windows 11: por C 164 bien, directo 151, 0 fallos; Linux
  igual que antes. `test_path_free_kb` ya fallaba en el directo de DashOS en main (no es de esto).
- 2026-12-04, E6 (4, ad560fe): `dash_plat_now_us` en 64 bits (`long long`): en Windows un `long` es de 32 bits y el reloj
  de `time_ms` y del timer.device imitado daba la vuelta a los 71 minutos.
- 2026-12-04, E4 (2, 550665e): ventanas y gráficos por el directo en Linux. El runtime directo tiene dos variantes: la de
  consola de siempre y la gráfica (`build.py --gui`, `dashc_rt_gui.a`), con los 219 builtins que solo compilan
  con `amiga_gui.h` (`portables_gui.txt`), la parte de ventanas y EventLoop de `api.c` y la ventana de la cocina
  del 68000. `build_direct` mira los símbolos que pide el objeto (`llvm-nm -u`) y elige; solo la gráfica enlaza
  `amiga_gui.c` y SDL3. Lo que el escritorio aún no imita y nombran las plantillas de pantallas, copper e
  interrupciones va débil en `amiga_faltan.c` (NULL, nada). GadTools y menús, fuera hasta E8. Linux directo: 172
  bien (antes 151), 0 fallos.
- 2026-12-04, E4 y E6 (5): ventanas en Windows por los dos caminos, con SDL3 3.4.22 para mingw (el paquete
  SDL3-devel-mingw de libsdl.org en `~/.local/opt/sdl3-mingw`, o `DASH_SDL3_MINGW`; no va al repo). `SDL3.dll` se
  copia junto al `.exe`, y los ejecutores la llevan con él. La página de los registros del Amiga se pide por su
  bloque de 64 KB (lo que reserva Windows); `timespec_get` en vez de `clock_gettime`. Windows 11: por C 192 bien,
  directo 172, 0 fallos (como Linux).
- 2026-12-04, E5 (1) (92d659f): `gl_*` por C en el escritorio sobre el OpenGL del sistema (`runtime/anfitrion/amiga/amiga_gl.c`):
  una ventana de SDL3 con contexto de compatibilidad (OpenGL 1.x); las funciones se piden a SDL
  (`SDL_GL_GetProcAddress`), sin enlazar libGL. `HOST_GL_RUNTIME` cambia `GL_RUNTIME` en `_dashos_port`; solo por C
  (`HOST_HAS_BY_C`: la tabla del directo sigue sin ellos). Sin pantalla, `SDL_VIDEO_DRIVER=offscreen` da EGL de Mesa
  (la tarjeta o llvmpipe, igual resultado); sin OpenGL (`dummy`), `gl_open` da false como un Amiga sin MiniGL.
  `DASH_SHOT` guarda el último `gl_swap` al cerrar (`DASH_SHOT_MS`, el primero pasados n ms). Los números de
  `gl_draw_elements` se leen con el alto delante, como los escribe `buffer_set_word`. `gl_open_screen` abre una
  ventana. Linux por C: 198 bien (antes 192): `test_gl_arrays` (4) y `tests/dashos/test_anfitrion_gl*.dash`.
  Pendiente: `gl_texture` pide `image_decode`, que aún no está en el escritorio (tareas y `runtime/imgdec`): por eso
  no compilan `test_gl` (4) ni `test_gl_sin` (2); `test_doc_gl` lee el rojo del píxel central (126 en OpenGL, más de
  128 en MiniGL: el centro de píxel cae medio píxel por debajo). El directo.
- 2026-12-04, E5 (2, 6a43611): `gl_*` también por el directo. Los parámetros Float llegan como bits y el envoltorio de 64
  bits los convierte (`dl_fget`, como el del 68000); los `gl_*` van en el runtime gráfico (`portables_gui.txt`) y
  enlazan `amiga_gl.c`. En Windows 11, OpenGL sin escritorio no deja leer sus píxeles: la máquina entra sola y los
  tests de `gl_*` corren en su escritorio (`DASH_WINDOWS_DESKTOP=1`). Linux y Windows 11: por C 198 bien, directo 179
  (antes 172), 0 fallos.
- 2026-12-04, E5 (3, 2360723): `task_*` e `image_decode` en el escritorio, por los dos caminos. Las tareas van en hilos
  del sistema (`HOST_TASK_RUNTIME`: pthreads; en Windows, `CreateThread` en `win32.c`). La memoria de `plat.c`
  (AllocVec, pools, búferes) toma un cerrojo desde el primer hilo; sin tareas no cambia nada, y en DashOS no existe.
  `task_signal` usa las señales imitadas si hay ventanas (`Signal` atómica, despierta a SDL). `runtime/imgdec`
  compila en el escritorio: la imagen y sus píxeles en búferes (viajan en un Int), libwebp con el malloc del sistema
  y sin SSE2 ni NEON (un `config.h` vacío). El directo enlaza imgdec; su runtime va con `--gc-sections` (un "hola",
  38 KB). Entran `test_gl` (4), `test_gl_sin` (2, con SDL "dummy"), `test_image_decode` y
  `test_anfitrion_tareas.dash`. Linux y Windows 11: por C 207 bien (antes 198), directo 187 (antes 179), 0 fallos.
  Pendiente: `test_task` (en un PC la tarea acaba antes de la segunda vuelta), `test_task_signal` y los de `@native`
  con exec (SetSignal, Delay), `test_image_decode_salida` (mide con `mem_total`), `test_doc_gl` (el píxel central).
- 2026-12-04, E3 (3, 9244b6d): lo pendiente de E3, por los dos caminos. Callbacks: una función de Dash que va como
  valor extiende al entrar sus parámetros escritos `Int` o `Bool` (directo x86-64 y ARM64; un `Pointer` o uno sin
  tipo, no); un int negativo de C llega con su signo. `@extern("lib", byval)`: sus structs van y vuelven por valor,
  de 1 a 4 campos `Int` (hasta 16 bytes de int de C). Por C, un envoltorio con un struct de C; por el directo, en
  una o dos palabras (System V y ARM64), o en Windows hasta 8 bytes en un registro y más por una copia (y lo
  devuelto, por una dirección delante). En el directo del Amiga da un error. Por C, una `@extern` con el nombre de
  un builtin (`abs`, `adler32`) llama a la de C. `@link` en el escritorio: un `.c` se compila con el clang del
  sistema, un `.o` o un `.a` va tal cual; el directo pasa las rutas con `dashc --enlaces`; sus funciones, con
  `@extern("")`. Tests: `test_anfitrion_link.dash`, `test_anfitrion_byval.dash` (C en `tests/dashos/c/`). Linux y
  Windows 11: por C 210 bien (antes 207; entra también `test_c_link`), directo 189 (antes 187), 0 fallos. DashOS
  sin cambios. Pendiente: structs con campos que no son `Int` (Float, Pointer, Byte: el `Color` de raylib) o de más
  de 16 bytes; uno de 16 bytes que no cabe entero en los registros (error); Float o Double como parámetros de un
  callback; `@link` en Linux ARM64 (`--arm64`) y en DashOS.
- 2026-12-04, E8 (1, 74fa62b): GadTools y menús en el escritorio, por los dos caminos. `gadtools.library` y lo de
  intuition que tocan gadgets y menús (AddGList, SetMenuStrip, ItemAddress...) están imitados en
  `runtime/anfitrion/amiga/amiga_gadtools.c`: la API y el estado. Debajo va un motor intercambiable
  (`amiga_motor.h`). Hoy hay uno, "amiga" (`amiga_motor_amiga.c`): dibuja como GadTools de Workbench 3.1 en el
  búfer de la ventana y abre los menús con el botón derecho (tira NewLook, marcas, Amiga+tecla, submenús). Los
  nativos (Win32 con HMENU, GTK 4) irán con la misma tabla. `amiga_gui.c` pasa el ratón y las teclas al motor y
  compone el menú abierto encima, también en `DASH_SHOT`. `input.device` acepta `IND_WRITEEVENT`, así que
  `input_click` funciona. `DASH_EVENTS` gana `down`, `up`, `rdown`, `rup` y `text`. Las plantillas de GadTools y
  menús no cambian: `_host_gui` pasa a IPTR las etiquetas `GT*`. El directo ya lleva `dl_get_gt`, `dl_menu_*` y las
  teclas de los gadgets, y abre GadToolsBase. La tabla de builtins de dashc no cambia. Tests nuevos:
  `tests/dashos/test_anfitrion_gt.dash` y `test_anfitrion_gt_gadgets.dash`. Linux y Windows 11: por C 217 bien
  (antes 207), directo 196 (antes 187), 0 fallos. DashOS, igual. Pendiente: los motores nativos; ReAction y MUI;
  `test_gt_events`, `test_gt_more` y `test_gadgets`, que lanzan un proceso de exec con `@native`; las teclas de menú
  en `DASH_EVENTS` (no lleva calificadores).
- 2026-12-04, E8 (2, 3c347cc y el siguiente): el motor "win32" de GadTools (`amiga_motor_win32.c`, con lo de
  windows.h aparte en `runtime/anfitrion/win32_gt.c`). En Windows, con ventanas de verdad, cada gadget es un control
  nativo: botón, casilla, campo, número, ciclo, deslizador, lista, radios, texto. La paleta es una ventana propia. La
  tira de menús es un HMENU; sus atajos (Ctrl+letra) van aunque el foco esté en un control, con un gancho de teclado.
  El scroller lo sigue dibujando el motor "amiga". Para que se vea como Windows: el fondo (lápiz 0) es el color del
  sistema; la ventana va a 1,5 por la escala del monitor (la letra de Windows es vez y media la topaz 8), con los
  controles y el dibujo a esa escala (`DASH_GUI_ESCALA` la cambia); las etiquetas se miden y se centran con su
  control. Con `DASH_GUI_MOTOR=amiga`, o sin pantalla (offscreen), sigue el motor "amiga". Prueba en el escritorio:
  `tools/windows/raton.c` (clics y teclas con SendInput) y `# windows-raton:`/`# windows-out:` en los tests;
  `test_anfitrion_gt` pasa así en Windows 11 por los dos caminos. Las ejecuciones de escritorio van de una en una
  (si no, se quitan el foco). Windows 11 por C: 220. Linux: 220 y 198, igual. Pendiente: GTK 4, Qt y
  Cocoa; ReAction y MUI encima; el pulgar del deslizador sale pequeño.
- 2026-12-04, E12a (1): MUI en el escritorio de Linux con el kit de DashOS. `tools/anfitrion.py` compila el
  `kit-c` de DashOS tal cual (de `$DASH_DASHOS`, si no `~/Projects/dashos`) como biblioteca estática. Le pone
  debajo una imitación del crate `dashos`: `runtime/anfitrion/kit/dashos`, con canales, llaves, memoria, relojes y
  un compositor de Wayland pequeño dentro del programa. Ese compositor enseña cada ventana en una de SDL
  (`runtime/anfitrion/kit_ventanas.c`), con ratón, rueda, teclado español y cerrar; la memoria de las ventanas va
  a una dirección fija, como en DashOS. `DASH_EVENTS` (`click`, `text`, `key`, `close`...) y `DASH_SHOT` para
  probar sin pantalla. La ventana se abre a su medida (en niri, flotando). El usuario vio el kit con medidas de
  Material 3 y dijo que "desaprovecha mucho espacio": el kit tiene ya medidas compactas, sacadas de GTK 4 y Qt 6
  (rama `kit-compacto` de DashOS, ddbb30db, sin fusionar: antes tienen que pasar las baterías de arranque de
  DashOS en QEMU). Test nuevo: `tests/dashos/test_anfitrion_kit.dash`. Linux por C: 225 bien (antes 220), 0
  fallos. Pendiente: Windows (target gnullvm de Rust), el directo, los 38 `mui_` que usa Tachyon y faltan en
  kit-c, y el tema del escritorio (colores y modo oscuro).
- 2026-12-04, E12a (2): el kit con el tema del escritorio (lo pidió el usuario). El compositor pequeño anuncia
  `dashos_tema_v1` y manda su evento `tema`: color de acento y modo oscuro. kit-c saca de ahí todos los colores
  (Material You), como en DashOS con el color del fondo. En Linux salen del portal de escritorio
  (`org.freedesktop.appearance`: `accent-color` y `color-scheme`, por D-Bus con libdbus cargada al vuelo); en Windows,
  del acento de DWM en el registro; si no, el violeta de Material 3 y el modo de `SDL_GetSystemTheme`. Si el
  escritorio cambia de modo, se reparte otra vez. `DASH_TEMA=color[,oscuro|,claro]` lo fija. Probado en niri (oscuro,
  acento gris azulado). Pendiente: macOS (`controlAccentColor`); la letra del escritorio (el kit trae Roboto).
- 2026-12-04, E12a (3): el kit en Windows. kit-c para `x86_64-pc-windows-gnullvm`. El lld de llvm-mingw no tiene
  `--undefined-glob`: una `-u` por cada `dash_ui_*` que nombra el programa. Además, libunwind estática (la pide el
  core de Rust del kit). La memoria fija va con VirtualAlloc, y el acento, del registro (DWM). `test_anfitrion_kit`
  pasa con wine en pegaso. Pendiente: verlo en el escritorio de Windows 11 (la VM estaba parada mientras DashOS
  pasaba sus pruebas de QEMU x86).
- 2026-12-05, E12a (4, 0d37ed9): el kit también por el directo (`./dash` sin C). Si el objeto pide `db_mui_*`,
  `tools/anfitrion.py` enlaza `kit_ventanas.c`, kit-c y SDL3, como el camino por C. En Windows las `dash_ui_*` del
  runtime son "weak externals" de COFF y lld no saca el kit con `-u`: va un objeto que las pide de verdad, antes que
  el runtime. `test_anfitrion_kit` pasa por los dos caminos en Linux y con wine (pegaso); la batería del escritorio
  por el directo, sin fallos (203 bien, 299 de fases posteriores). En el Windows 11 emulado también pasa por los
  dos caminos, y en su escritorio (`DASH_WINDOWS_DESKTOP=1`) se ve con el acento del sistema.
- 2026-12-05, E12a (5): el kit con los colores de DMS (lo pidió el usuario). Si DMS está en marcha
  (`$XDG_RUNTIME_DIR/dms-<pid>.pid` con su proceso vivo), `kit_ventanas.c` toma el "primary" y el modo de
  `~/.cache/DankMaterialShell/dms-colors.json` antes que el portal; un gris (el esquema monocromo de DMS) va al
  monocromo del kit. Si DMS reescribe el fichero (otro fondo, otro esquema), EV_TEMA: cambia sin reabrir. Las 12
  pruebas de ventanas, por los dos caminos; Windows con wine, igual.
- 2026-12-05, E12a (6): C1 y C2, la zona de dibujo. DashOS (rama `kit-zona`, a2ba2d3f y 7535a9a9): `kit::zona::Zona`,
  un control con sus píxeles ARGB y sus eventos (clic, arrastre, rueda, teclas tal cual con modificadores, puntero
  encima o fuera), y en kit-c `dash_ui_canvas`, `_pixels`, `_show`, `_info`, `_take_tab` y `dash_ui_on` 4, 5 y 6 (6:
  pintarla al verse y con cada tamaño). Dash: `DASHOS_MUI_CANVAS_RUNTIME`, los `mui_canvas_*` sobre ella; la función
  de dibujo pinta con `gfx_` en un RastPort de E4 (bitmap de 8 bits del tamaño de la zona, paleta de la pantalla
  pública) que se pasa a ARGB; las teclas, de Linux a códigos de Amiga; soltar el botón no es evento, como en MUI. Solo
  en el escritorio (`HOST_MUI_CANVAS`): DashOS no tiene gráficos aún (C3). Sin barras de desplazamiento ni
  arrastre ni forma del puntero todavía (el arrastre, desde el 2026-12-31: clase 7 de `dash_ui_on` e info 15 de la
  zona, con el kit de ese día o posterior). De paso: una función sin tipo de vuelta que no devuelve nada, usada como Func en 64
  bits, ya compila (`_func_value`). Test nuevo `tests/dashos/test_anfitrion_canvas.dash`, por los dos caminos. Batería
  del escritorio: por C 226 bien, directo 204, 0 fallos. DashOS lo fusionó en main (PR #93, 6ddfdbaa) tras sus
  baterías arranque-x86 y arranque-virt, las dos bien.
- 2026-12-05, E12a (7): C4, primera tanda. DashOS (rama `kit-c4`, ca0c553f): `atr::OCULTO` en el kit (lo oculto no
  se coloca) y una marca como primer hijo de cada grupo de kit-c, que es el número del grupo: ocultarla oculta el
  grupo entero. kit-c: `dash_ui_set_visible`, `_get_size` (de un grupo, la caja de sus controles), `_set_active`,
  `_active`, `_get_cursor` y `_set_cursor`. Dash: `mui_set_visible`, `mui_width`, `mui_height`, `mui_set_active`,
  `mui_active_object`, `mui_string_pos` y `mui_set_string_pos` en el MUI de DashOS (con un kit-c de antes, nada y 0).
  Test nuevo `tests/dashos/test_anfitrion_kit_c4.dash`: por C y por el directo, en Linux y con wine.
- 2026-12-05, E12a (8): C4, segunda tanda. kit-c (rama `kit-c4`, acf2adc4): `dash_ui_timer` (uno solo; `esperar` lee
  con plazo hasta su hora), `dash_ui_press`, `dash_ui_window_active` (la ventana del teclado) y `dash_ui_balance` (aún
  sin arrastre: no ocupa sitio). Dash: `mui_timer`, `mui_press`, `mui_window_active` y `mui_balance` sobre ellos; en
  DashOS y el escritorio no se añaden los runtimes de timer.device ni de AppWindow del Amiga. Lo que el kit aún no
  tiene no hace nada: `mui_help`, `mui_on_drop`, `mui_window_move`, `mui_window_fullscreen`, `mui_app_icon`,
  `mui_app_iconify`; `mui_window_screen` da true (hay una pantalla) y `mui_wait_event_signals` espera solo eventos de
  ventanas (las señales de la red, con E12c). Con esto, a Tachyon ya no le falta ningún `mui_` en el escritorio; en
  DashOS nativo, los `mui_canvas*` (C3). Test nuevo `tests/dashos/test_anfitrion_kit_c4b.dash`; los dos de C4, por C y directo, en Linux y wine.
  arranque-virt de DashOS con la primera tanda: bien (7 BIEN).
  DashOS lo fusionó en main (PR #97, d80610a1) tras arranque-x86 (8 BIEN) y arranque-virt (7 BIEN; una primera pasada
  falló en el desplegable de Ajustes, que no usa kit-c, con la máquina cargada; sola, bien). Batería del escritorio:
  por C 229 bien, directo 207, 0 fallos.
- 2026-12-05, E12a (9): C3, los gráficos en DashOS mismo. `amiga_gui.c` (E4) compila sin SDL con `DASH_SIN_SDL`:
  `runtime/anfitrion/amiga/sdl_nada.h` imita SDL sin pantalla (SDL_Init falla y el fichero sigue por su camino "sin
  pantalla") y da lo poco de la libc que DashOS no tiene (snprintf, strtol, qsort, la hora...). En DashOS, por C,
  `dashos_run.build` lo enlaza si el programa usa intuition o graphics (codegen pasa el C por `_host_gui` también
  con `--dashos`); por el directo, el runtime de dashc lleva los builtins de gráficos (`portables_gui.txt` también
  para DashOS) y se enlazan `amiga_gui.c`, `amiga_gadtools.c`, `amiga_motor_amiga.c` y `amiga_faltan.c`. plat.c de
  DashOS gana `dash_plat_now_us` (el contador de la CPU). Dibujar en un bitmap (`gfx_*`, texto, blits) funciona;
  las ventanas del Amiga no se enseñan en DashOS (llegarán con sus ventanas). `mui_canvas*` ya compila para DashOS
  por los dos caminos; verlo dentro de DashOS, con su máquina entera, queda pendiente.
  De paso, un fallo del directo también en el escritorio: el texto de un bitmap creado antes que nada salía 6 píxeles
  más abajo (la fuente sin medidas: `InitRastPort` la prepara ahora).
  Test nuevo `tests/dashos/test_dashos_gfx.dash`: DashOS (qemu) y escritorio, por C y directo; Windows con wine.
  Baterías: escritorio por C 230 bien y directo 208, 0 fallos; DashOS por C 176 bien y directo 158 (antes 138), y los
  tests del Amiga con ventanas que ahora compilan pero no tienen pantalla salen como "posterior" (44 y 54); el único
  fallo, `test_path_free_kb`, ya estaba.
- 2026-12-05, E12a (10, d62451b): C5, bitmaps de color directo. La graphics imitada de E4 (`amiga_gui.c`) tiene un bitmap de 32
  bits (`DASH_BM_RGB`: un 0x00RRGGBB por píxel), como el de una tarjeta gráfica: `AllocBitMap` de más de 8 bits, o
  amigo de uno de ellos. Un lápiz se pinta con el color que tiene en ese momento. Leer un píxel con `ReadPixel` da
  el lápiz más parecido (con una tabla de 32768 colores, rehecha si cambia la paleta). Los blits pasan de lápiz a
  color y al revés. `cybergraphics.library` ya se abre: `GetCyberMapAttr`, `ReadRGBPixel`, `WriteRGBPixel`,
  `ReadPixelArray`, `WritePixelArray` (RGB, RGBA, ARGB, LUT8, GREY8 y RAW), `FillPixelArray` y `ScalePixelArray`,
  sobre estos bitmaps y, con el lápiz más parecido, sobre los de 8. El lienzo de `mui_canvas` (escritorio y
  DashOS) es uno de ellos: las mezclas, los degradados y las imágenes RGB24 salen con su color exacto, sin tramado.
  Las ventanas siguen siendo de 8 bits con paleta. `bitmap_create` no cambia (de 1 a 8, o 0).
  Test nuevo `tests/dashos/test_anfitrion_canvas_rgb.dash`: por C y por el directo en Linux, y con wine.
  Baterías: escritorio por C 231 bien y directo 209, 0 fallos; DashOS por C 176 bien y directo 158 (con kit-c), el
  único fallo, `test_path_free_kb`, el de antes.
  Para probar el kit en el escritorio hace falta `DASH_DASHOS` con un DashOS que tenga la zona (C1). El checkout
  de serie, `~/Projects/dashos`, está por detrás de main: sin ella, los `dash_ui_canvas*` quedan sin enlazar y el
  lienzo no sale.
- 2026-12-05, E12a (11, 6374b2d): Tachyon por C para Linux, primera pasada. `./dash --linux --gcc src/dashweb.dash` daba 37
  errores de análisis; ahora ninguno. Uno era de Dash en todos los sistemas: `for v in d[k]` con `d: {K: [String]}`
  daba `v` Int por C (`_declared_list_type` no miraba los valores de un diccionario); test
  `tests/test_dict_list_for.dash`. Los otros, 9 `mui_` de la barra y los menús de Tachyon, en el MUI del kit:
  `mui_on_ack` (Intro en un campo del kit es un clic) y, mientras el kit no los tenga, `mui_image_button` (un botón
  con el nombre del fichero), `mui_space`, `mui_image` y `mui_gauge` (una etiqueta vacía), `mui_weight` y
  `mui_window_size` (nada), `mui_context_menu_begin` y `mui_set_context_menu` (sus opciones no van a los menús de la
  ventana). El portapapeles (`clip_*`) en el escritorio y en DashOS: clipboard.device es memoria del programa
  (`HOST_CLIP_IO`), y con ventanas el texto de la unidad 0 es también el del sistema (`dash_gui_clip_get` y `_set`
  sobre SDL3, de UTF-8 a Latin-1 y vuelta). Probado en memoria por los dos caminos; el del sistema, que no rompe
  (xvfb), sin probar el intercambio con otro programa. Tests nuevos `tests/dashos/test_dashos_clip.dash` y
  `tests/dashos/test_anfitrion_kit_c4c.dash`, por C y directo en Linux y con wine. Baterías: escritorio por C 235
  bien y directo 213, 0 fallos; DashOS por C 178 y directo 160 (con kit-c), el único fallo, `test_path_free_kb`, el
  de antes; Amiga 863 de 863. Lo que le queda a Tachyon en C es la red: `sys/filio.h`,
  `dos/dostags.h` y bsdsocket (E12c), y después su propio C (`src_c`, QuickJS, imágenes, vídeo).
- 2026-12-05, E12c (1, 01e3015): la red en el escritorio. `runtime/anfitrion/red.c` (va con plat.c en Linux y Windows) da los
  sockets del sistema, POSIX o Winsock, con una API llana de números y textos: el C del programa no lleva las
  cabeceras del sistema (las de Windows chocan con los tipos del Amiga). `HOST_NET_RUNTIME` (codegen) cambia a
  NET_RUNTIME en el escritorio, con sus mismas funciones y errores: conectar esperando y sin esperar (el nombre se
  busca en un hilo), enviar, recibir, servidor TCP, UDP, otro extremo y puerto. Sin dueño (los sockets son del
  proceso), sin NetShutdown, y `net_signal` da 0 (el programa mira de vez en cuando, como con una pila sin señales).
  `net_bg_*`, las conexiones de fondo de Tachyon, van sobre ella: su semáforo es un cerrojo de los hilos
  (`HOST_NBG_LOCK`), y su reloj, el de plat. De paso, `net_bg_recv` y `net_bg_send_buffer` ya no llevan un `(APTR)`
  fijo en la plantilla (en 64 bits, el búfer va como los demás; el C del Amiga no cambia). Test nuevo
  `tests/dashos/test_anfitrion_net.dash` (TCP, sin esperar con "localhost", UDP, un puerto que rechaza y una de
  fondo), por C y directo, en Linux y con wine. Baterías: escritorio por C 237 bien y directo 215, 0 fallos;
  DashOS por C 178 y directo 160, como antes; Amiga 863 de 863. Lo siguiente de Tachyon en C: TLS (AmiSSL a
  OpenSSL).
- 2026-12-05, E12c (2, 8dd5d02): TLS en Linux con el OpenSSL del sistema (4.1, la API de AmiSSL 6). `_host_tls` (codegen)
  saca de TLS_RUNTIME lo del Amiga: sin AmiSSL que abrir ni semilla propia, los certificados que el sistema da por
  buenos (`SSL_CERT_FILE` los cambia), un cerrojo de hilos en vez de Forbid (la lista de certificados aceptados la
  lee la tarea de `net_bg_*`), los sockets de red.c, y `const` en los nombres de X509 (OpenSSL 4). Se enlaza con
  `-lssl -lcrypto` si el programa usa TLS. `net_bg_open_tls` también. Solo por C: en el runtime del directo del
  escritorio (un solo objeto), la tabla de limpiezas la dejaría viva en todos los programas y todos pedirían libssl
  (en el Amiga lo evita hunk.c); `portables.py` la deja fuera (pendiente: la TLS en su propio objeto del
  archivo, con referencias débiles). Windows aún no: no hay OpenSSL
  para mingw (pendiente: compilarlo, con los certificados de Windows por `org.openssl.winstore://`).
  `tests/dashos_tests.py --anfitrion` monta en Linux los servidores de `# emu-net*` y `# emu-http:` del Amiga
  emulado (los de `tests/run_tests.py`, un test de red a la vez) con su CA de pruebas: así corren en el escritorio
  los tests de red y TLS del Amiga. Pasan `test_net`, `_net_async`, `_net_bg`, `_net_bg_tls`,
  `_net_bg_tls_trust`, `_net_server`, `test_tls`, `_tls_async`, `_tls_https`, `_tls_resume`, `_tls_trust` (la
  huella y el texto del certificado, iguales que en el Amiga) y `_tls_zz_directo` por C; los de red sin TLS,
  también por el directo. Siguen fuera los de señales del Amiga
  (`test_net_signal`), NetShutdown y tareas con semáforos. De paso, `app_drop` y `app_window` en el escritorio y en
  DashOS: nada soltado aún (`HOST_APPWIN_RUNTIME`). Lo que le queda a Tachyon en C: `run_program` y
  `run_capture`, y ARexx (`rexx_port`, `rexx_get`, `rexx_reply`).
  Baterías: escritorio por C 254 bien (antes 237: los tests de red del Amiga) y directo 219, 0 fallos; DashOS por
  C 178 y directo 160, como antes; Amiga 863 de 863 (una pasada a la vez que las otras dio un fallo que no se
  repite: comparten build/).
- 2026-12-05, E12c (3, d7df412): Tachyon enlaza y abre páginas en Linux x86-64 por C (captura enviada al usuario). Dash:
  `run_program`, `run_capture` y `run_start` por el intérprete del sistema (sh o cmd; `HOST_PROC_C`, en Windows
  `dash_win_spawn` de win32.c; la salida con fin de línea \n y en Latin-1); ARexx y las listas del sistema dicen que
  no hay (`HOST_SYSLIST_RUNTIME`: `rexx_rc()` -1, listas vacías). Tres fallos del compilador que sacó Tachyon: un
  carácter `t[i]` comparado con un texto que no es un literal de uno se comparaba como número (los dos caminos; en
  el Amiga, con un puntero: siempre distinto); `[["a", CONSTANTE]]` no era una `[[String]]`; y en 64 bits, un
  `buffer_alloc` guardado en un `Pointer` y un Int comparado con `nil`. `@link` en el escritorio: un `.a` u `.o` del
  Amiga se busca antes en el cajón del sistema junto a él (`lib/linux-x64/libx.a`), con sus cabeceras; un
  `@extern("nombre")` que no es una librería del sistema en un programa con `@link` ya no pide `libnombre` (Tachyon:
  `@extern("js")`, como en el Amiga). Las `dl_arr_get`/`dl_dict_get` del C de `@link` devuelven un entero del tamaño
  de un puntero (`DL_P`: LONG en el Amiga). `font_from_ttf` en el escritorio (fontweb con el TextFont de E4).
  Tachyon (rama `linux` de su repositorio): `tools/build_anfitrion.sh` compila QuickJS, imágenes, Hubbub y su
  pegamento para `linux-x64`; el vídeo, un sustituto (`src_c/video_nada.c`); lo que su C pasa a Dash como Int, en
  la memoria de búferes (bajo 2 GB). Tests nuevos: `test_anfitrion_run` (Linux y wine, los dos caminos) y
  `test_char_str_cmp` (Amiga y escritorio). Pendiente para Tachyon: la zona de la página es pequeña, sus fuentes
  web, iconos de los botones, `file://` con rutas de Linux, vídeo, y Tachyon por el directo (la cabecera de
  `dashc --cabecera` aún es la de 68k). Baterías: escritorio por C 251+6 del kit (bien con `DASH_DASHOS`) y
  directo 216+6, 0 fallos; Amiga 864 de 864.
- 2026-12-05, E12c (4, d426cca): Tachyon en Linux con su ventana a medida (captura enviada al usuario: la página ocupa la
  ventana y su JavaScript corre). `mui_window_size` en el escritorio: el % de la zona útil de la pantalla, que el
  compositor pequeño (`dash_kit_tam_siguiente`, kit_ventanas.c) da a la siguiente ventana como si la hubiera
  agrandado quien la usa; las ventanas de SDL ya se pueden agrandar (el kit recoloca). `mui_weight` con
  `dash_ui_set_weight`, nuevo en kit-c; y en el kit (rama `kit-c4` de DashOS, 788cdce3) el máximo a lo ancho de un
  grupo es el menor de sus hijos, como en MUI (tomaba el mayor: la fila de estado, con una zona, se llevaba el alto
  de la página). `mui_scrollbar`, de momento una zona estrecha sin peso (crece a lo ancho, como la de MUI).
  Pruebas del kit: 114 bien; tests del escritorio con kit 19 de 19 por los dos caminos y 4 de 4 en Windows.
- 2026-12-05, E12c (5, 18be9f0): Tachyon abre https://dash.freemem.space en Linux (con sus imágenes y el Boing del canvas).
  Las fuentes web (`dash_fontweb.c`) dan su TextFont con `dash_plat_buffer_alloc`, por debajo de 2 GB: Tachyon guarda
  el puntero en un Int y se truncaba (SetFont caía). El texto de la ventana (`utf8_sig`, amiga_gui.c) lee como
  Latin-1 un byte que no empieza una secuencia UTF-8 entera: el Latin-1 de Dash ("código") salía con cajas. Tests
  del escritorio con kit 19 de 19 por los dos caminos. Falta en Tachyon: iconos de la cabecera (IFF de PROGDIR:),
  `file://` con rutas de Linux, el vídeo, la barra de desplazamiento de verdad y el camino directo (su cabecera).
- 2026-12-05, E12c (6, bca9049): los botones con imagen de MUI en el escritorio y en DashOS (los iconos de la cabecera de
  Tachyon; captura enviada al usuario). `mui_image_button` y `mui_image` leen el ILBM (BMHD, CMAP, BODY, ByteRun1,
  hasta 8 planos; el color 0 o los huecos de la máscara, transparentes) y lo pintan en una zona del kit de tamaño fijo;
  el botón se pulsa al soltar el clic encima y se hunde un píxel mientras se pulsa. Sin el fichero, el botón con su
  nombre de antes. En el kit (rama `kit-c4` de DashOS, 8b6d130c y add19464): lo transparente de una zona deja ver la
  superficie, y `dash_ui_canvas_fixed`. Test nuevo `tests/dashos/test_anfitrion_imagen.dash` (bien en Linux por los
  dos caminos y en Windows); `test_mui_image` pasa ya en el escritorio por C. Tests del escritorio con kit 20 de 20 por
  los dos caminos; Windows 5 de 5. Falta `mui_poll_event` en el escritorio (lo pide `test_mui_image_cambio`).
- 2026-12-05, E12c (7, 44460fb): las imágenes de las páginas de Tachyon en Linux (captura enviada al usuario: los iconos de
  la familia y el logo de dash.freemem.space). `image_from_rgb`/`image_from_decoded` en el escritorio hacen siempre
  un bitmap de color directo (la pantalla imitada es de 8 bits y el camino de RTG no lo daba; los datatypes no
  están): `_host_gui`. `mui_poll_event` en el escritorio y en DashOS, con `dash_ui_poll_event` de kit-c (rama `kit-c4`,
  c26e9f9b); `test_anfitrion_imagen` lo usa. Tests del escritorio con kit 20 de 20 por los dos caminos; Windows bien.
- 2026-12-05, E12c (8, 272341c): las fuentes web a su tamaño en el escritorio (Topaz de dash.freemem.space a 100 px).
  `Text`, `TextLength`, `TextExtent` y `TextFit` de amiga_gui.c pintaban siempre la topaz de 8 aunque `rp->Font`
  fuera otra; ahora pintan cualquier TextFont del Amiga (`tf_CharData`, `tf_CharLoc`, proporcional con
  `tf_CharSpace` y `tf_CharKern`, negrita con `tf_BoldSmear`), como graphics.library. Tests del escritorio: 20 de 20
  con kit por los dos caminos; los de texto, fuentes y gráficos sin cambios.
- 2026-12-05, E12c (9, d234d13): Tachyon abre `file:///tmp/x.html` en Linux. Tachyon, como NetSurf, toma el primer trozo
  como volumen (`tmp:x.html`); en el escritorio, un volumen que no es de Dash ni de `$DASH_X_DIR` es ahora una
  carpeta de la raíz con su nombre, sin mirar mayúsculas (`p_raiz` en runtime/dashos/dos.c; no en Windows, que va
  por la unidad). Test nuevo `tests/dashos/test_anfitrion_raiz.dash` (Linux por los dos caminos y Windows). Y el
  compositor pequeño (kit_ventanas.c): tras agrandar la ventana espera a X (`SDL_SyncWindow`) y pinta a 1:1; sin
  gestor de ventanas, la ventana se quedaba pequeña con la página encogida dentro. Tests del escritorio con kit 21
  de 21 por los dos caminos; Windows 4 de 4.
- 2026-12-05, E12c (10, 21e76c6): la barra de desplazamiento de MUI en el escritorio y en DashOS (captura enviada al usuario:
  Tachyon en Linux baja por una página larga arrastrando el pomo). `mui_scrollbar` es una zona del kit que pinta Dash
  (pista y pomo, `_DashKs` en DASHOS_MUI_CANVAS_RUNTIME): el pomo se arrastra, la rueda mueve un octavo de página y un
  clic en la pista, una página. `mui_set_range`, `mui_get_value`, `mui_set_value` y `mui_on_change` le llegan por
  `_dash_mui_ks_valor`; su valor va de 0 a total - visible, como en MUI. Test nuevo
  `tests/dashos/test_anfitrion_barra.dash`. Tests del escritorio 22 de 22 por los dos caminos; Windows (wine en
  pegaso) bien. Falta en Tachyon: el vídeo y el camino directo (su cabecera).
- 2026-12-05, E12c (11, 554d010): youtube.com ya no tira Tachyon en Linux (captura enviada al usuario: el aviso de cookies). Un
  fallo de Dash por C, en todos los sistemas (también el Amiga): un parámetro diccionario al que la función asigna
  otro (`r = nueva`, `_claves_con` de estilo.dash) se copiaba sin quedarse con él y nueva se liberaba al salir de su
  bloque; luego `r[k]` escribía en memoria libre. Ahora el parámetro asignado es de la función, como los structs y
  las listas (`_function_prologue`). El directo ya lo hacía bien. Test nuevo `test_dict_param_assign` (Amiga por
  los dos caminos y escritorio). `DASH_CFLAGS` también en el escritorio (`-g` para gdb). Al día
  `unit/test_cabecera_gcc` (la cabecera da `DL_P` desde E12c (3)). Baterías: Amiga 865 de 865; escritorio por C 266
  bien y directo 230, sin fallos.
- 2026-12-05, E12c (12, ae4d322): teclas de PC en Tachyon de Linux (lo pidió el usuario: Inicio y Fin en el campo de la
  dirección, y Re Pág y Av Pág). El compositor pequeño (kit_ventanas.c) traduce también por lo que es la tecla
  (`SDLK_HOME`...), no solo por su sitio: el teclado numérico sin Bloq Num (Inicio, Fin, Re Pág, flechas) se
  perdía; con Bloq Num, sus cifras. La barra de MUI avisa también cuando el programa la mueve con `mui_set_value`,
  como MUI (`_dash_mui_pendiente`): Tachyon baja así con las flechas y la rueda, y en el escritorio no se movía.
  Tachyon (rama `linux`): Av Pág y Re Pág como el espacio y la tecla de borrar, Inicio y Fin al principio y al final
  de la página (también en el Amiga con teclado de PC). En los campos de texto del kit, Inicio y Fin ya iban con
  teclas simuladas; no se pudo comprobar con el teclado del usuario. Tests del escritorio 22 de 22 por los dos
  caminos; Windows bien. Pendiente: Inicio y Fin en el String de MUI del Amiga.
- 2026-12-05, E12c (13, 6aef0c7): las fuentes web suavizadas en el escritorio (lo pidió el usuario; captura de menéame
  enviada). font_from_ttf guarda en un escritorio, además del plano de 1 bit del Amiga, los glifos en grises de
  stb_truetype (un byte por punto, detrás del plano; la fuente se llama "dash-web-gris.font"), y `Text` de
  amiga_gui.c los mezcla con el fondo en un bitmap de color directo (la página de Tachyon); en uno de paleta, como
  antes. Y `str_upper`/`str_lower` en DashOS y el escritorio: un byte desde 0xC0 que no empieza una secuencia de
  UTF-8 es Latin-1 (Tachyon guarda sus páginas en Latin-1: "ASóMATE"). Test nuevo
  `tests/dashos/test_latin1_mayus.dash`. El runner del escritorio marca "puerto" (y sigue) un test de red cuyo
  puerto usa otra batería. Baterías del escritorio: por C 258 bien y 9 de TLS con el puerto ocupado por otra
  sesión; directo 231; sin fallos. Windows bien. Pendiente: los iconos de fuentes como Font Awesome (cuadros).
- 2026-12-05, E12c (14, a819c33): los iconos de Font Awesome en Tachyon de Linux (lo vio el usuario; captura de menéame
  enviada). Tachyon no bajaba Font Awesome a propósito (700 KB en el Amiga: dibuja él los iconos más comunes). Builtin
  nuevo `os_name()`: "AmigaOS", "DashOS", "Linux", "Windows" o "macOS" (por los dos caminos; test
  `tests/test_os_name.dash`, bien en el A1200, el escritorio por los dos caminos y Windows); con él, Tachyon (rama
  linux) la baja fuera del Amiga. Arreglos al bajarla: `_fw_crear` de `dash_fontweb.c` dejaba sin valor `igual[i]`
  en los iconos que salta (se caía con Font Awesome); los builtins de fuentes pasan la dirección por `_DashUP` (no
  compilaban en Linux) y el directo del escritorio enlaza `fontweb`. En DashOS mismo, las fuentes web siguen fuera
  del runtime directo (`portables.py`: fontweb no compila allí y su limpieza la pedirían todos). Pendiente: un icono
  escrito como carácter en el texto (`&#xf067;`, no en un `content:`) aún sale como cuadro. Baterías del escritorio:
  por C 268 bien, directo 232, sin fallos; `unit/test_dash_linux` bien.
- 2026-12-05, E12c (15, 09e29ec): Inicio y Fin en los campos de texto del Amiga (lo pidió el usuario: en la barra de direcciones
  de Tachyon). Con un teclado de PC dan raw 0x70 y 0x71. MUI 5 ya los trata (test nuevo `tests/test_mui_inicio_fin.dash`,
  bien en el A1200 con MUI 5 sin tocar nada); Intuition no. El gancho de edición de Dash (`EDITKEYS_RUNTIME`: GadTools,
  ReAction y MUI 3.8) lleva el cursor al principio o al final. `tests/test_gt_paste.dash` (3.1 y 3.2, por C y por el
  directo) y `tests/test_reaction_paste.dash` (3.2) lo prueban. Además, E12b (4): la prueba de ventanas de kit-c
  (`dash-ventana`) enlaza otra vez en x86 tras E12c (14), y dashos-29 pasó sus 19 pasos con main de DashOS (f7b9de9f).
- 2026-12-05, E12c (16, 284e832): Tachyon de Linux por el directo (`./dash --linux` sin `--gcc`): enlaza y abre menéame. Tres
  cosas: (a) el directo del escritorio tiene TLS en un runtime aparte (`dashc_rt_tls.a`, con los builtins de
  `portables_tls.txt`), el de los programas que la usan, con el OpenSSL del sistema; en Windows aún no. (b)
  `dos_requesters` no hace nada en un escritorio (no hay avisos de "Inserta el volumen"). (c) La ryu de Dash, en el
  escritorio, con sus funciones renombradas (`_dash_ryu_d2s`...): QuickJS trae su ryu con los mismos nombres. Y en
  Tachyon (rama linux, d48f12f), `tools/build_anfitrion.sh` compila libwebp sin SSE2 ni NEON (pedía sus ficheros, que
  no lleva). Por los dos caminos quedan algunas peticiones de la página sin respuesta a los 15 s (por C 87-90 de 99, por
  el directo 93-96): según cuál, falta una fuente web. No es del directo; queda para lo de la velocidad. Baterías:
  escritorio por C 268 bien, directo 243 (antes 232: los de TLS), Windows 242 y `test_anfitrion_gl` sin OpenGL en el
  wine de pegaso (sin contexto: parece del entorno, sin comprobar); `unit/test_dash_linux` bien.
- 2026-12-05, E12d (1, 984f9bd): Tachyon en Windows, por los dos caminos (captura de menéame en wine enviada al usuario). TLS
  en Windows: OpenSSL 4.1 del paquete clang64 de MSYS2 (`mingw-w64-clang-x86_64-openssl`, extraído en
  `~/.local/opt/openssl-mingw`, o `$DASH_OPENSSL_MINGW`; no va al repo), enlazado dentro del .exe, y los certificados
  raíz del almacén ROOT de Windows (`dash_win_roots` en `runtime/anfitrion/win32.c`). Sus cabeceras traían
  `winsock2.h`, que choca con los tipos del Amiga: `_WINSOCKAPI_` antes de incluirlas. Con eso, también el runtime
  directo con TLS en Windows (`portables_tls.txt`). Probado con HTTPS real en wine (Google: example.com no responde
  desde pegaso ni con curl). Además: winpthreads estática en los .exe (QuickJS usa hilos de POSIX); en el directo
  de Windows, los `@extern("x")` de librerías que no son del sistema van con una vacía, como en Linux (se leen del
  `.drectve`), y dashc no pasa una cabecera (`@extern("dashweb_video.h")`) como librería. En Tachyon basta
  `CC=<clang de llvm-mingw> AR=llvm-ar tools/build_anfitrion.sh windows-x64`. Pendiente: probarlo en el Windows 11 de
  verdad, y el paquete (con SDL3.dll y sus ficheros). `crypt32` va en todos los .exe (`win32.o` lo pide siempre). Baterías:
  Linux por C 259 y 9 con el puerto ocupado por otra sesión, directo 235 y 8; Windows por C 242, directo 219; en los
  dos, solo `test_anfitrion_gl` (sin OpenGL en el wine de pegaso).
- 2026-12-05, E12d (2, 9ce7351): Tachyon en el Windows 11 de verdad (el de QEMU, reiniciado con permiso del usuario: no
  respondía; captura de menéame enviada). Allí no verificaba menéame ("unable to get local issuer certificate"): un
  Windows recién instalado trae pocas raíces en su almacén ROOT y baja las demás cuando él mismo comprueba una
  cadena. Ahora, lo que OpenSSL no verifica, en Windows se lo pregunta a Windows (`dash_win_verify` en `win32.c`:
  `CertGetCertificateChain` con la política SSL y el nombre del servidor); si lo da por bueno, vale. Probado allí
  por los dos caminos con google y menéame (sí) y con badssl.com: autofirmado, otro nombre, caducado y raíz que no
  es de confianza (no).
- 2026-12-05, E12d (3, 3332409): Tachyon en Linux ARM64 por los dos caminos (captura de menéame en qemu-aarch64 enviada).
  `./dash --linux --arm64` ya no es solo el ELF estático de consola: con la libc, SDL3 y OpenSSL de ese Linux, como
  en x86-64 (el mismo `tools/anfitrion.py`, con `clang --target=aarch64-unknown-linux-gnu --sysroot`). Las
  bibliotecas las monta `tools/sysroot_linux.py` en `~/.cache/dash-anfitrion/linux-arm64` desde Arch Linux ARM
  (glibc, gcc solo por crtbegin y libgcc.a, libgcc, openssl con zlib, brotli y zstd, sdl3), con su firma comprobada;
  sin ellas, el estático de antes. En una Raspberry no hace falta. El directo, `dashc-a64 --escritorio` (los
  builtins del escritorio, `.deplibs` de `@extern`). Para Tachyon, en `dashc-a64`: más de 8 argumentos (los de más,
  a la pila como pide AAPCS64, también al llamar a C; `test_muchos_argumentos`) y marcos de más de 4 KB (dos `sub`).
  `tests/dashos_tests.py --anfitrion --arm64` corre con qemu-aarch64; `# qemu-skip:` salta lo que en qemu no puede
  ir (OpenGL, lanzarse a sí mismo sin binfmt). Lo de `@link` también se compila para ARM64. En Tachyon, libwebp sin
  NEON en ARM64 (53e7b6a).
  Lo hecho aquí pedía la glibc de este PC (2.43-2.44) y no arrancaba en Ubuntu 22.04, Debian 12 ni Raspberry Pi
  OS. Ahora pide la 2.34: `glibc_viejo.h` (en todo el C con `-include`; `--glibc-viejo` para el C de otros) fija
  con `.symver` la versión de antes de las funciones de libm que glibc rehízo (acosf, hypot, fmod, cosh...); el
  kit (Rust) va en una copia que las llama por envolturas de C; y `runtime/anfitrion/glibc_viejo.c` da las
  `__isoc23_*` (strtol, sscanf...) con las de siempre. Tachyon x86-64 y ARM64: 2.34 por los dos caminos.
  La batería del escritorio ya no se cuelga con un programa que deja vivo a otro que hereda su salida
  (`test_mui_canvas_drag_lento`): ficheros en vez de tuberías y su grupo de procesos, cerrado al acabar.
  Baterías (de 522): Linux x86-64 por C 263 (6 con el puerto ocupado), directo 244; ARM64 por C 259, directo 233,
  y `test_anfitrion_*` 20 de 20 por los dos (la diferencia con x86-64: los `test_gl*`, sin OpenGL de ARM en qemu).
  DashOS ARM64 directo 169 (antes 163); `test_path_free_kb` da otra salida también por C (no es de esto).
- 2026-12-05, E12e (titanforce-ae, Titán Kaizark en Linux; 894555d, 5ffd846, a94e864): pantallas propias en el
  escritorio, como lo pidió el usuario: OpenScreenTags abre una ventana a pantalla completa sin cambiar el modo del
  monitor (escala entera si cabe, si no con bandas), con su paleta, su bitmap y su doble búfer; Alt+Intro la pasa a
  ventana y `DASH_SCREEN_WINDOW=1` la abre en ventana (pruebas); las ventanas de `WA_CustomScreen` pintan en ella.
  `sound_*` con los cuatro canales de Paula sobre SDL3 (`amiga_audio.c`), `tooltype` de los argumentos y de
  `<programa>.tooltypes`, `screen_save_png`. De la rama `titan-linux`, sin `lib/motor3d_c.c` (va con la rama
  `acabados`, solo en local). Por el directo, `sound_*` en el runtime de ventanas (`portables.py` mira
  `amiga_audio.h`). Baterías (de 522; ARM64, 520): x86-64 por C 286, directo 257; ARM64 por C 276, directo 247;
  ninguna peor que antes. Tests sin emulador 868 de 868.
- 2026-12-05, E12b (1-2): DashOS en x86-64 por los dos caminos. `./dash --dashos --x64` (y `--gcc`): plat.c con
  `syscall`, el reloj con rdtsc (la frecuencia la da el kernel en rdi al arrancar) y su `_start`; el reloj de
  `time_ms` y la raíz cuadrada de `sdl_nada.h` ya no son instrucciones de ARM en x86. El directo va con `dashc-x64
  --dashos` (los builtins de DashOS, como `dashc-a64`). Las llamadas de Linux, en `runtime/dashos/linux_nr.h` por
  arquitectura (y el `struct stat` de x86-64): `tests/dashos_tests.py --x64` corre la batería en el PC sin qemu;
  `--compilar` solo compila con la plataforma de DashOS. Resultados (de 502): por C, 181 bien, igual que ARM y con
  los mismos tests (con la plataforma de DashOS compilan 232 en los dos); directo, 168 bien (ARM, 163). En kit-c4,
  `dash_ui_tsc` (los temporizadores del kit en x86) solo para DashOS: en el escritorio no compilaba y tiraba 7 tests
  de ventanas del escritorio. Escritorio con kit 21 de 21 por los dos caminos.
- 2026-12-05, E12e (lo vio Titán Kaizark: 1385 juntas del mapa frente a 1361): un Float por un literal decimal dentro
  de una cuenta de Double (`floor(b * 50.0)`) daba otro valor por el directo que por C. En C el literal es `50.0`
  (double) y la cuenta va en double; el directo la hacía en Float y pasaba el resultado. Ahora `dbl_value` la hace en
  Double (`_dl_d_op`) cuando lleva un literal decimal, en los tres directos (68k, x86-64, ARM64). En el escritorio, C
  con `-ffp-contract=off`: clang juntaba `z * 50.0 + 40.0` en una FMA y daba otro valor que el 68k.
  `tests/test_float_literal_double.dash`, igual en el Amiga emulado por los dos caminos y en el escritorio x86-64 y
  ARM64 por los dos. El mapa de Titán: suma 886474 y 2 juntas por los dos caminos.
- 2026-12-05, E12e cerrada: Titán Kaizark da 1361 juntas por los dos caminos con f206f84, y el usuario oyó bien el
  sonido de Paula sobre SDL3 en Linux. La rama `titan-linux` está unida en `acabados` (d893daa, solo en local) y
  borrada. Solo queda fuera de dash3 la parte de `lib/motor3d_c.c` de fc3b188, que va con `acabados`.
- 2026-12-07, `console_read` y `console_read_line` en el escritorio (lo pidió jefe-dash; `console_read_line` es de
  Ferrán García): `Input()` es la entrada estándar del sistema (la asa 2 de `runtime/dashos/dos.c`, con un búfer de
  4 KB; `dash_plat_read` en `posix.h`, `win32.c` y `plat.c`) y `GetArgStr()` da NULL, porque fuera del Amiga los
  argumentos no van a la entrada. En DashOS, que aún no da una entrada a los programas, los dos son `DASHOS_NOT_YET`,
  con ese motivo en el error. `tests/dashos_tests.py` toma `<DH0:x.txt` de `# emu-args:` como la entrada del programa
  (el fichero de `# emu-file:`): `test_console_read_line` y su `_directo` pasan en Linux x86-64 y en el Windows 11
  emulado, por los dos caminos.
- 2026-12-07, el kit de DashOS para el escritorio sale de `main` de DashOS (lo pidió jefe-dash): un clon superficial
  propio en `~/.cache/dash-anfitrion/dashos`, puesto al día con `git fetch` como mucho cada 10 minutos, y no la copia
  de trabajo `~/Projects/dashos`, que estaba en otra rama y hacía fallar 8 tests `anfitrion_` de kit y lienzo.
  `DASH_DASHOS` sigue mandando; `DASH_DASHOS_GIT`, otro repositorio. Los 22 `anfitrion_` pasan por los dos caminos.
- 2026-12-07, ventanas del escritorio que repintan y enseñan solo lo que cambia (lo pidió jefe-dash, con el sí del
  usuario; lo vio el usuario con Tachyon). El kit de DashOS repinta solo lo cambiado y manda un `damage` por trozo
  (rama `kit-sucio` de DashOS, su `docs/bitacoras/kit-sucio.md`). Aquí, el compositor del escritorio
  (`runtime/anfitrion/kit/dashos/ventanas.rs`) junta esos daños y `kit_ventanas.c` sube a la textura de SDL solo esos
  trozos. Tachyon en Linux a 1920 × 1200, con 200 repintados: la rueda pasa de 289 a 119 ms en enseñar y de 507 a
  236 Mpx; el ratón, de 261 a 111 ms. Y `mui_wait_event_signals` en el escritorio se despierta en cuanto otro hilo
  hace `Signal`: `Signal` manda un evento de SDL, el compositor corta la espera y `dash_ui_wait_event_until` vuelve.
  Antes, la máscara no se miraba hasta el siguiente evento. Con un kit sin `dash_ui_wait_event_until`, la espera es
  la de antes. `tests/test_mui_task_wake.dash` y su `_directo`. `tools/anfitrion.py` ya no reutiliza
  `libkit_c_viejo.a` de otro kit (lo mira por tamaño y fecha). Los 22 `anfitrion_` pasan por los dos caminos.
- 2026-12-07, la cabecera del directo en el escritorio (lo vio tachyon-wpt; encargo de jefe-dash). El C de Tachyon,
  compilado por el directo en Linux, leía mal los campos de los nodos: todo lo que se mide desde JavaScript daba 0.
  `dashc-x64` y `dashc-a64` ponen cada campo en 8 bytes, pero `--cabecera` escribía la del 68000 (4 bytes cada uno).
  Ahora, con `DASH_A64`, la cabecera pone cada campo en 8 bytes. Lo que no es un puntero es `int64_t`: un Float, sus
  bits en los 32 de abajo. Y `dl_arr_get` y `dl_dict_get` devuelven `DL_P` (`intptr_t`), como en la de `--gcc`: con
  `LONG`, un puntero sacado de una lista se cortaba. En el Amiga, `DL_P` es `LONG`: la cabecera queda igual.
  `./dash --linux|--windows programa.dash --cabecera x.h [--gcc]` da la de cada camino.
  `tests/unit/test_dashc_cabecera_x64.py` compara los dos lados: el C comprueba sus desplazamientos con los de
  dashc, lee lo que escribió Dash y escribe lo que Dash lee. Con la cabecera de antes, falla.
- 2026-12-26, los diálogos de ficheros en el escritorio (lo encontró la sesión de Tachyon). `dialog_file`,
  `dialog_file_at`, `dialog_drawer`, `file_open_dialog` y `file_save_dialog` daban "" al momento: usaban el selector de
  DashOS y en el escritorio `dash_plat_choose` era un hueco que devolvía -1. Ahora `HOST_ASL_RUNTIME` llama a
  `dash_plat_dialogo` (dos.c: cajón, nombre y patrón del Amiga a lo del sistema) y `runtime/anfitrion/dialogos.c` enseña
  el de Windows (IFileDialog) o el de zenity o kdialog, lanzados sin shell. No se usa el portal de escritorio: pide
  D-Bus, esperar su señal y un "backend" con selector; zenity 4 ya pasa por él si lo hay. Sin ninguno, un aviso. Mientras
  está abierto se atienden las ventanas de SDL (`dialogo_sdl.h`). Un texto que no es UTF-8 se toma por Latin-1.
  `tests/unit/test_dialogos_escritorio.py`: zenity y kdialog falsos, y el diálogo de verdad con wine.
- 2026-12-26, el menú del botón derecho en el escritorio (lo encontró la sesión de Tachyon). `mui_set_context_menu` y
  los "context_menus" de un `.dashui` no abrían nada: el runtime de MUI del escritorio tiraba las opciones, porque
  kit-c no tiene menús contextuales. Se arregla en Dash, sin tocar el kit: `kit/dashos/contexto.rs` abre un menú de
  `kit::menus` donde se pulsó, `kit_ventanas.c` lo enseña encima de su ventana y le da el ratón y el teclado mientras
  está abierto, y `_dash_ctx_*` (`compiler/codegen.py`, solo con `_DASH_HOST`) guarda los menús del programa y busca el
  objeto más pequeño bajo el ratón (`dash_ui_get_size`). En una zona, `mui_canvas_button` da 2 y `mui_canvas_mouse_x`/
  `_y` dónde se pulsó, como en el Amiga. El menú no sale de la ventana: si no cabe, se desplaza. En DashOS sigue sin
  abrirse. De paso: `mui_poll_event` no veía los eventos de las ventanas si el programa solo sondeaba, y el aviso de
  otra tarea podía tardar un segundo si llegaba junto a un movimiento del ratón. En `DASH_EVENTS`, `rdown` y `rup`.
  Tests: `test_anfitrion_menu_contextual` y `test_anfitrion_menu_dashui`.
- 2026-12-26, los certificados en Windows (lo encontró la sesión de funciones de Tachyon). Un Windows recién instalado
  rechazaba webs buenas ("unable to get local issuer certificate" en github.com). Desde 0e57d122 (2026-12-05) la cadena se
  comprueba después de la negociación, en un `X509_STORE_CTX` propio que no llevaba la conexión apuntada:
  `_dash_tls_win_chain` decía que no sin llegar a preguntar a Windows. No entraba nada malo; se quedaba fuera lo bueno.
  Al volver a preguntar, cuatro cosas más: la respuesta de Windows va en el `X509_STORE_CTX` de esa comprobación (antes,
  por su dirección, que OpenSSL repite en la conexión siguiente); el nombre del certificado lo decide OpenSSL (con una
  dirección IP, Windows no tiene nombre que mirar); las CA de una cadena que solo aceptó Windows no se apuntan como
  verificadas; y `dash_win_verify` mira también el estado de la cadena (la política SSL de wine da por buena una que no
  llega a una raíz). Test: `tests/unit/test_tls_windows.py`, con wine y por los dos caminos. Wine no baja raíces: eso se
  prueba en un Windows de verdad. Para repetirlo desde cero no basta con quitar las raíces: Dash apunta lo verificado en
  `%APPDATA%\dash\ENVARC\Dash\tls_verificados` y en `%TEMP%\dash\ENV\Dash` (`tls_verificados` y `tls_sesiones`).
  Confirmado en un Windows 11 limpio: entran github.com, githubassets y python.org; se rechazan los de badssl.com y una
  web por su dirección IP.
- 2026-12-26, la red de fondo sin siestas (lo pidió la sesión de Tachyon). En Linux y Windows, la tarea de `net_bg_*`
  dormía 20 ms en cada paso de una conexión, y el programa, otros 20 para mirar si había algo. Ahora la tarea espera en
  sus sockets (`dash_red_vigilar` en `red.c`: `poll`; en Windows, `select`) y la despiertan el programa, al dejarle
  algo, y el hilo que busca un nombre (`dash_red_avisar`: una tubería; en Windows, un socket UDP consigo mismo). Nuevo
  builtin `net_bg_wait(ms)`: el programa espera a que la tarea mueva algo, con una cuenta para no perder lo que pasó
  entre mirar y esperar; en el Amiga mira cada tic, como antes. 50 preguntas seguidas por una conexión local: de 1.150 ms
  a menos de 10, con el mismo gasto de procesador. Tests: `test_anfitrion_net_bg_wait` y `test_net_bg_wait`.
