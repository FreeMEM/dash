# Versiones de Dash

*[English](VERSIONES.en.md) | Castellano*

Lo que lleva número es el compilador: el lenguaje, sus builtins, el runtime que va dentro de cada programa y las
herramientas (`tools/`). Un programa ya compilado no depende de la versión: es un ejecutable del Amiga y sigue
funcionando igual. La versión sirve para saber qué Dash hace falta para compilar un programa y qué ha cambiado.

`./dash --version` dice la que tienes. Cada versión es una etiqueta `vX.Y.Z` del repositorio con su página en
[Releases](https://github.com/FreeMEM/dash/releases) (las etiquetas `vscode-X.Y.Z` son de la extensión de VS Code,
que va aparte).

## Qué significa cada número

`X.Y.Z`, como en [Semantic Versioning](https://semver.org/lang/es/):

- **Z (arreglos):** fallos corregidos, programas más rápidos o más pequeños, documentación. Nada que haga falta
  cambiar en un programa.
- **Y (novedades):** builtins, sintaxis u opciones nuevas. Todo programa que compilaba sigue compilando y hace lo
  mismo; uno que use lo nuevo necesita esta versión o una posterior.
- **X (cambios que rompen):** algo deja de compilar o cambia lo que hace (un builtin que cambia de nombre o de
  argumentos, una palabra reservada nueva). Las notas de la versión dicen qué cambiar en cada caso.

No cuentan como cambio que rompe: arreglar un fallo aunque algún programa dependiera de él, mensajes de error
distintos, el C generado (puede cambiar en cualquier versión), lo marcado como experimental en la documentación ni
el código `@native` que use funciones internas del runtime (`_dash_*`).

## Cómo actualizar

Con el repositorio clonado: `git pull` (o `git checkout v1.2.0` para una versión concreta). Si no, el zip de la
versión en Releases. La extensión de VS Code avisa una vez al día si hay una versión más nueva que la del
compilador que usa (ajuste `dash.updates.check`; la consulta va a `api.github.com`).

## Notas de cada versión

### 3.2.2 (2026-12-27)

Un arreglo para los programas que usan números con decimales, en todos los sistemas. Conviene volver a compilarlos. Los
que se compilan con `--gcc` no tenían el fallo.

- **Arreglado:** dar un entero a un parámetro `Float` de una función podía dar un número disparatado: con
  `func medio(f: Float) -> Float` y `return f / 2`, `medio(5)` daba 542113792 en lugar de 2.5. Pasaba en
  funciones cortas con un entero fijo en la llamada; con `medio(5.0)` salía bien.
- **Arreglado:** `dialog_file_at` con el nombre vacío deja el campo vacío, como decía la ayuda. Antes salía el del último
  fichero elegido.
- El paquete del Amiga lleva Forja 0.9.2. "Guardar como" propone el nombre del fichero que tienes abierto, así que ya no
  es fácil guardar encima de otro. "Nuevo proyecto → Aplicación MUI" vuelve a crear el proyecto, y un proyecto dañado ya
  no hace que deje de responder a los clics.

### 3.2.1 (2026-12-23)

Arreglos de seguridad para los programas que abren fuentes, imágenes o respuestas que vienen de internet. Conviene
volver a compilarlos con esta versión. Todo programa que compilaba sigue compilando y hace lo mismo.

- **Arreglado (seguridad):** `font_from_ttf` y `font_ttf_icon` ya no leen ni escriben fuera de su memoria con una
  fuente TTF, OTF, WOFF o WOFF2 cortada o hecha con mala idea. La fuente que no vale da 0.
- **Arreglado (seguridad):** `image_decode` da 0 con una imagen que dice un tamaño que no cabe en memoria. Antes, en
  el Amiga y en Windows, podía escribir fuera.
- **Arreglado (seguridad):** `lib/red/http.dash` da el error "cut body" si un servidor manda un trozo con un tamaño
  falso. Antes el programa se podía caer.
- **Arreglado:** si falta memoria al recibir una respuesta grande, `lib/red` da el error "out of memory" y el programa
  sigue. Antes se caía.
- **Nuevo:** `red_max_bytes`, en `lib/red/red.dash`: lo más que guarda una conexión sin leer, en bytes. De serie,
  512 MB; un programa puede bajarlo.

### 3.2.0 (2026-12-21)

Dos builtins nuevos, la memoria de los programas sale de la fast y arreglos de seguridad en `lib/red`. Todo programa
que compilaba sigue compilando y hace lo mismo.

- **Nuevo:** `tls_trust_host(huella, servidor)` acepta un certificado solo para ese servidor. El mismo certificado con
  otro nombre se comprueba como siempre. `tls_trust` sigue aceptándolo para cualquier servidor.
- **Nuevo:** `mem_fast_largest()` da el bloque de memoria fast libre más grande, en bytes (0 sin fast).
- **Cambiado:** con memoria fast, lo que pide un programa sale de la fast. De la chip solo si después queda libre una
  reserva (la cuarta parte de la chip, 2 MB como mucho). Si no cabe, nil. Antes, acabada la fast, seguía gastando la
  chip y el Amiga entero se podía congelar sin memoria para la pantalla y el sonido. Sin fast, todo sale de la chip
  como antes.
- **Arreglado (seguridad):** `lib/red/http.dash` ya no manda `Authorization`, `Proxy-Authorization` ni `Cookie` de
  las cabeceras extra a la web a la que redirige un servidor si es otra, otro puerto o pasa de https a http.
- **Arreglado (seguridad):** `lib/red/cookies.dash` no acepta una cookie para un sufijo público (`co.uk`,
  `github.io`...) ni con `Domain` en una IP.
- **Arreglado:** usar como tipo un struct o un enum privado de otro módulo da error, también sin choque de nombres
  (lo contó Aurora Rogers, de Perch Scan).
- **Arreglado:** con `./dash --gcc`, `mem_chip_free() - x` y compañía dan un número con signo, como en `./dash`.
- **Arreglado:** `./dash --linux` y `--dashos` con `-o` sin fichero detrás dicen cómo se usan, en vez de un error de
  Python.
- **Arreglado en Linux y Windows:** los programas con ventanas MUI vuelven a compilar por `--gcc` con el kit de
  DashOS de ahora.

### 3.1.0 (2026-12-10)

Una forma nueva de `Print` y dos arreglos. Todo programa que compilaba sigue compilando y hace lo mismo.

- **Nuevo:** `Print x, newline = false` escribe sin salto de línea. Lo siguiente sale en la misma línea. Es la única
  opción de `Print` y lleva nombre, como en Python. `newline = true` es lo mismo que no ponerla (lo pidió Ferrán
  García).
- **Nuevo:** `Print` tiene su apartado en el manual: el salto de línea, la interpolación, el búfer de salida y
  `console_write` (lo pidió Ferrán García).
- **Nuevo en el paquete del Amiga:** los documentos de `docs/` van en `DASH:Docs`, cada uno con un icono para
  abrirlo con MultiView (lo pidió Ferrán García).
- **Arreglado:** el índice de la ayuda del Amiga (`Dash.guide`) ya no tiene entradas raras. "print" lleva a su
  apartado, las palabras sin apartado llevan a su capítulo y los títulos repetidos dicen de dónde son (lo contó
  Ferrán García).
- **Arreglado:** `On Gadget` de un `EventLoop` recibe los gadgets de `gt_*`. Antes un `gt_button` en un `EventLoop`
  no hacía nada, en el Amiga y en el PC. `gadget_id()` da su número.
- **Arreglado en Linux:** un programa con ventanas acaba con `kill` o Ctrl-C como si se cerrara su ventana, con su
  limpieza. Antes seguía en marcha y solo acababa con `kill -9`.

### 3.0.1 (2026-12-10)

Arreglos, sobre todo de Windows. Ningún programa tiene que cambiar.

- **Arreglado:** `console_write` y `Print` mezclados salen en orden. Antes, en el Amiga, lo de `console_write`
  podía salir antes que lo de un `Print` anterior (lo contó Ferrán García).
- **Arreglado en Windows:** el programa tiene 8 MB de pila, como en Linux. Con 1 MB, una recursión honda se quedaba
  sin pila en Windows y en Linux no.
- **Arreglado en Windows:** algunos `.exe` grandes no arrancaban (en Wine, o en Windows con direcciones al azar).
  Una reubicación del `.exe` salía mal porque el compilador directo no las daba ordenadas.
- **Arreglado en Windows:** `PROGDIR:` y `LOCALE:` son la carpeta del programa. Antes eran la carpeta actual, y un
  programa lanzado desde un acceso directo no encontraba sus iconos, catálogos ni fuentes.
- **Arreglado en Windows:** un programa con ventanas (MUI, GadTools, gráficos u OpenGL) ya no abre también una
  ventana negra de consola. Los demás siguen siendo de consola.
- **Arreglado:** `--linux` y `--windows` vuelven a compilar programas con MUI desde el repositorio con el DashOS
  más reciente. Los paquetes de 3.0.0 no tenían este fallo.
- **Nuevo para quien estudia un `.exe` o un ejecutable de Linux:** `DASH_LDFLAGS` añade opciones al enlazar y
  `DASH_GUARDAR_O` guarda una copia del `.o` del programa.
- **Sigue pendiente en DashOS:** un programa de consola lanzado desde el Shell de DashOS escribe aún por la salida
  serie y no en la ventana del Shell. Las notas de 3.0.0 decían que se arreglaba aquí; queda para una versión
  posterior.

### 3.0.0 (2026-12-08)

El mismo programa de Dash compila ahora también para **Linux** (x86-64 y ARM64), **Windows** (x86-64) y
**DashOS**, por los dos caminos (directo y `--gcc`). La idea fue de SantiDarkG, que quería llevar su 3D del Amiga
al PC. Lo que ya compilaba para el Amiga sigue igual: el número sube a 3 porque cambia lo que es Dash, no porque
haya que tocar los programas.

- **Nuevo:** `dash --linux`, `dash --linux --arm64`, `dash --windows` y `dash --dashos` (`--x64`). Ventanas,
  gráficos, pantallas propias, GadTools, MUI (con el kit de DashOS), sonido de Paula, MiniGL (`gl_*`) sobre OpenGL,
  red y HTTPS (OpenSSL) funcionan allí sin cambiar el programa. Qué hay y qué no: sección 29 del manual.
- **Nuevo:** paquetes para cada sistema donde corre el compilador: `dash-3.0.0-linux-x64.tar.gz`,
  `dash-3.0.0-linux-arm64.tar.gz`, `dash-3.0.0-windows-x64.zip` (con Python y llvm-mingw dentro) y el de siempre del
  Amiga. Se instalan sin compilar nada y sin permisos de administrador (README, "Instalación").
- **Nuevo:** `dash --preparar windows` y `dash --preparar linux-arm64` bajan lo que esos destinos piden la primera
  vez, con su SHA-256 comprobado.
- **Nuevo:** `@extern("lib")` y `@link "c/x.c"` en el escritorio: funciones de C de las librerías del sistema o
  propias, con callbacks y structs por valor.
- **Nuevo:** los ejecutables de Linux llevan SDL3 y OpenSSL dentro y arrancan con glibc 2.34 o más nueva (Ubuntu
  22.04, Debian 12, Raspberry Pi OS).
- **Nuevo:** tareas de Dash con su propia memoria y canales, en el Amiga y en el escritorio, por los dos caminos.
  `task_start(f, valor)` da un `Task[R]` y `task_result` una copia del resultado; viajan textos, listas,
  diccionarios y structs. Canales entre tareas: `Channel[T]`, `channel(T, n)`, `send`, `receive`, `try_receive`,
  `for m in c` y `On Message` en el `EventLoop`, y `cpu_cores()`. El compilador comprueba lo que una tarea no puede
  hacer (globales, ventanas, builtins sin revisar para tareas). Manual, "Tareas de Dash con su propia memoria y
  canales", y `docs/TAREAS_DISEÑO.md`.
- **Nuevo en el Amiga:** pantallas con scroll de hardware (`scroll_screen_open`, `scroll_map`, `scroll_camera`...,
  también de 256 colores en AGA), BOBs y líneas con el blitter programado por Dash, `console_read_line()` (lo pidió
  Ferrán García), `mouse_dx`, `mouse_dy` y `mouse_hide`, y en el motor 3D de
  `lib/` luz suave, sombras, agua y transparencia con MiniGL.
- **Más rápido en el Amiga:** asignador con clases medianas hasta 2 KB y `mem_trim` más rápido; `regex_find`,
  `color_pen` y las listas, más rápidos. TLS en un 68020/030 con curvas propias (X25519, P-256, P-384) y sesiones
  compartidas entre programas.
- **Arreglado:** el compilador directo de x86-64 en Windows perdía la parte alta de direcciones y constantes (un
  `long` de Windows es de 32 bits); un builtin con argumentos de menos da error también por el directo; un método
  sobre un texto o un número da error al analizar; en el directo de 68k, `a = b` en el mismo registro daba por
  buenos los códigos de otra variable; un Float por un literal decimal dentro de una cuenta de Double da lo mismo por
  los dos caminos; `gfx_rgb` ya no toca un color que la pantalla no tiene.
- **Limitación conocida en DashOS:** un programa de consola lanzado desde el Shell de DashOS escribe por la salida
  serie y no en la ventana del Shell, que da el código 20 al acabar aunque el programa acabe bien: Dash aún no habla
  el protocolo de arranque del Shell. Se arregla en 3.0.1. Los programas con ventana, desde el lanzador, van bien.
- **Queda para 3.1:** PowerPC (MorphOS y AmigaOS 4), macOS, ReAction y los controles nativos (GTK, Qt, Win32) en el
  escritorio, el compilador corriendo dentro de DashOS.

### 2.21.0 (2026-11-25)

- **Nuevo:** aceptar un certificado TLS que no se puede comprobar (autofirmado, de un emisor desconocido,
  caducado...) después de avisar al usuario, como hacen los navegadores. `tls_last_cert(host)` da sus datos para
  enseñarlos (servidor, para quién es, quién lo emite, fechas, huella SHA-256 y motivo), `tls_last_fingerprint(host)`
  su huella, y `tls_trust(huella)` lo acepta desde ese momento, también por `net_bg_open_tls`; `tls_untrust` y
  `tls_trust_clear` lo quitan. Los demás certificados se siguen comprobando, y una sesión reanudada no se salta la
  lista. Lo pidió el usuario, para Tachyon, Trasfondo, Hangar y los demás programas hechos con Dash.
- **dashgit** (en el paquete del Amiga): si el certificado de un servidor https no se puede comprobar, enseña sus datos
  y pregunta si aceptarlo; `dashgit certificados` los lista y los olvida, y `--aceptar-cert HUELLA` lo acepta sin
  preguntar, para guiones. Lo pidió el usuario.

### 2.20.0 (2026-11-24)

Builtins nuevos para MUI, MiniGL, gráficos y handlers de DOS, un motor 3D en `lib/` y dos arreglos. Todo lo que
compilaba sigue compilando igual, salvo un programa que metía un número donde va una lista (ver abajo).

- **Nuevo:** `mui_list_stripes(list, true)` pone las filas de una lista en colores alternos, los de las preferencias
  de MUI (MUI 5). Lo pidió el usuario para el cliente de Hangar.
- **Nuevo:** `mui_app_iconify(on)`, `mui_app_iconified()` y `mui_app_icon(ruta)`: iconificar una aplicación MUI
  desde el programa, por ejemplo con un menú Amiga-I, y elegir el icono que deja en el Workbench. Lo pidió
  PerspexSphinx para Tachyon.
- **Nuevo:** handlers de DOS escritos en Dash: `./dash --handler` (o `@handler`) y `lib/amiga/handler.dash`, con 19
  builtins para paquetes, volúmenes y bloques del dispositivo. Ejemplo `examples/handler_ram.dash` y sección 28 del
  manual. Idea del usuario.
- **Nuevo:** MiniGL en bloque, `gl_draw_arrays`, `gl_draw_elements` y `gl_mult_matrix`, y `buffer_set_float` /
  `buffer_get_float`. Para Titan Force.
- **Nuevo:** `buffer_tex_span`, una línea de un triángulo con textura (motor 3D por software), y
  `gfx_pens_draw_rgb`, una imagen de lápices con una tabla de colores 0xRRGGBB para pantallas de 16 a 32 bits. Para
  Titan Force.
- **Nuevo:** `lib/motor3d.dash`, el motor 3D por software de Titan Force para otros juegos: modelos con huesos,
  cámara, luz, texturas, tramado, y relleno con MiniGL (`m3d_abrir_gl`, `m3d_con_gl`) para quien tenga tarjeta 3D.
- **Arreglo:** rodeo del fallo del JIT de Emu68 1.1.0-beta.1 con las multiplicaciones de 32 bits (Tachyon se colgaba
  en una PiStorm). Lo contaron David Martínez y BordanBordan. Lo arregla también Emu68 1.1.0-beta.2.
- **Arreglo:** con `--gcc`, escribir en una `[[Float]]` (`l[i][j] = 1.5`) daba error; el camino directo ya iba bien.
- **Cambio:** un número no pasa a ser una lista ni al revés. Con `--gcc` se aceptaba con un aviso del C y leía
  basura; ahora los dos caminos dan un error claro. Si un programa lo hacía, estaba mal y hay que corregirlo.
- Extensión de VS Code 0.6.0, aparte: doble clic en un objeto del editor de `.dashui` lleva al código de su evento,
  como en el diseñador de Forja. Lo pidió Jose.

### 2.19.0 (2026-11-21)

Un builtin nuevo para la red. Todo lo que compilaba sigue compilando igual.

- **Nuevo:** `net_bg_peer(c)` dice la dirección IPv4 a la que llegó de verdad una conexión de `net_bg_open`, una vez
  conectada, después de buscar el nombre. Sirve, por ejemplo, para que un navegador compruebe que un nombre de
  internet no apunta de pronto a la red de casa (DNS rebinding). Lo pidió la revisión de seguridad de Tachyon de
  Rodrigo Sáez.
- Para Nix (y sistemas como SteamOS): `flake.nix` con el compilador, la toolchain de gcc para Amiga, VS Code y
  FS-UAE; lo mantiene la comunidad (de nihirash).

### 2.18.2 (2026-11-21)

Un arreglo para los programas que se abren desde un icono de proyecto. Todo lo que compilaba sigue compilando igual.

- **Arreglo:** desde el Workbench, `tooltype()` mira primero el icono de proyecto con el que se abrió el programa
  (un documento, o un icono de WBStartup que apunta al programa con su Herramienta por defecto) y luego el icono del
  propio programa. Antes solo miraba el del programa, así que los tooltypes puestos en el icono de proyecto no
  servían. Es lo que hace el Workbench con los demás programas (lo contó Ferrán García).

### 2.18.1 (2026-11-18)

Un arreglo para quien usa el escritorio de DOpus. Todo lo que compilaba sigue compilando igual.

- **Arreglo:** con DOpus de escritorio (su ventana de fondo guarda lo que queda tapado), un programa que pinta en el
  escritorio con `desktop_canvas`, como el panel de Trasfondo, se quedaba pintado al quitarse. Ahora la zona se
  repinta con el fondo de DOpus; lo que DOpus tuviera ahí vuelve cuando él repinta (lo contaron Ferrán García y pcotter72).

### 2.18.0 (2026-11-18)

Un builtin nuevo y arreglos, casi todos de lo que salió haciendo Fragua y Tachyon. Todo lo que compilaba sigue
compilando igual.

- **Nuevo:** `wm_screen_front()` dice si la pantalla del Workbench es la de delante. Con otra delante (la de DOpus,
  por ejemplo), el puntero sigue moviéndose en la del Workbench; el dock de Trasfondo la usa para no asomarse (lo
  contó Ernesto Laura de la Fuente).
- **Arreglo:** liberar un objeto de un struct sin campos (solo métodos) colgaba el Amiga, por los dos caminos.
- **Arreglo:** con `--fpu`, pasar un número con decimales a un entero de 64 bits o sin signo desde C (`@link`)
  redondeaba en vez de truncar: 1709164800000.0 daba 2^32 de más. Venía de la libgcc del compilador; Dash trae las
  suyas, por los dos caminos.
- **Arreglo:** con `./dash --gcc`, `x.close()` de un struct dentro de un `if` y un campo que empieza por `open`
  (`opened`) ya no se confunden con las ventanas; y una constante llamada como algo del runtime (`const W = 320`)
  ya no rompe la compilación.
- **Arreglo:** con `./dash`, `step` vale como nombre de parámetro; un struct de otro fichero puede cumplir una
  interfaz con métodos que empiezan por `_`; y el error de un struct que no cumple su interfaz sale con su fichero.
- **Arreglo:** el compilador directo para DashOS (AArch64) vuelve a compilar.

### 2.17.1 (2026-11-17)

Arreglos que salieron al grabar el vídeo de Forja 0.8 en CoffinOS. Todo lo que compilaba sigue compilando igual.

- **Arreglo:** en CoffinOS, Esc cerraba Forja (y cualquier ventana MUI con un lienzo que recoge teclas) porque una
  commodity convierte Esc en cerrar la ventana activa. Ahora ese cierre justo tras un Esc no se hace; el botón de
  cerrar sigue cerrando.
- **Arreglo:** con el teclado castellano, Ctrl con un signo (Ctrl+/) da el signo, no un código de control.
- **Arreglo:** con MUI 3.8, `mui_app_field_colors` ya no deja los campos de texto negro sobre negro (solo se aplica con
  MUI 4 o más).
- **Arreglo:** los sprites se esconden y se liberan al acabar el programa, también tras Ctrl-C.
- **Forja 0.8.1:** "Arreglar el error" del copiloto pasa a Ctrl Alt G (CoffinOS se queda con Ctrl Alt F) y plantillas
  en inglés cuando Forja va en inglés. El paquete se hace siempre con Forja e Inferencia al día.
- **Vídeo:** todo lo nuevo de Forja 0.8 en castellano (https://www.youtube.com/watch?v=DvtbXxg0bA8) y en inglés
  (https://www.youtube.com/watch?v=TKwCyB3B76s).

### 2.17.0 (2026-11-17)

El ensamblador en línea, completo para demos; la orden `dash` del Amiga gasta menos de la mitad de memoria, y
Forja 0.8. Todo lo que compilaba sigue compilando igual.

- **Nuevo:** `asm func`, funciones enteras en ensamblador; `jsr` a funciones de Dash desde un bloque; secciones
  (`data`, `bss` y en memoria chip `data_c`, `bss_c`); `cnop`; la FPU (`--fpu`) y el resto del 68020; e
  interrupciones con `vblank_server`, `int_server_add` e `int_server_remove`, que se quitan solas al salir.
  Ejemplo `examples/asm_copper.dash`.
- **Nuevo, para demos:** `music_seek(pos, fila)`, `music_tick`, `music_speed`, `music_bpm`, `music_playing`;
  `beam_line`, `beam_lines`, `video_pal`, `vblank_count`; `copper_set` y `copper_count` para cambiar el copper ya
  instalado. Y `mui_post_event`, `env_get_text`; `mui_menu_separator` devuelve su raya. 1079 funciones.
- **Arreglo:** `--gcc` compila programas grandes como Forja (antes se quedaba sin recursión) y acepta
  `f().campo = x`.

- **Mejora:** compilar Forja entera pasa de 18 MB a 7,6 MB de memoria: ya cabe en un A1200 con 8 MB de fast. El
  código generado no cambia.
- **Nuevo:** `dbg_set(i, expr, valor)` cambia una variable al depurar (Int, Char, Bool, Fixed o Float); también la
  orden `set` del servidor de depuración.
- **Nuevo:** `icon_save(ruta, base, tipo, herramienta, tooltypes)` escribe un icono `.info` con icon.library.
- **Arreglo:** un texto hecho de muchos trozos sumados agotaba la pila de la orden `dash` del Amiga (Software
  Failure).
- **Arreglo:** con `--gcc`, `not` de una función que devuelve un puntero ya no da aviso de gcc.
- **Forja 0.8:** pestañas que no caben con botones y lista, la sesión recuerda marcadores, plegados y los ficheros
  de las extensiones, Demos mucho más rápida y con varias pistas abiertas, Cambiar valor al depurar, tope de tamaño
  del ejecutable para intros de 4 y 64 KB, y una prueba de punta a punta en CoffinOS. Con Inferencia 0.2, el
  copiloto de Forja.

### 2.16.0 (2026-11-17)

Ensamblador en línea, 3D con MiniGL, la ayuda dentro del Amiga y compilar el doble de rápido. Todo lo que compilaba
sigue compilando igual.

- **Nuevo:** ensamblador 68k en línea: bloques `asm ... end` con la sintaxis de Devpac y ASM-One, con `in`, `out` y
  `uses` para pasar variables; todo el 68000 y lo común del 68020, `incbin` y `dc`. Por los dos caminos. Manual,
  sección 26.
- **Nuevo:** 3D con MiniGL: 41 funciones `gl_*` (ventana o pantalla, matrices, figuras, texturas, luces, niebla).
  Constantes en `lib/amiga/gl.dash`. `gl_open` da falso si falta la biblioteca o la FPU.
- **Nuevo:** la ayuda de Dash para el Amiga, dentro del paquete (`Dash/Ayuda/`): `Dash.guide` para MultiView y
  `Dash.ayuda` para Forja, en castellano y en inglés, con las 1277 fichas.
- **Nuevo:** `./dash --check` comprueba sin compilar y da todos los errores (hasta 20); con `--texto ruta=fichero`
  lee el texto sin guardar de un módulo.
- **Nuevo:** `mui_on_activate` y `mui_on_deactivate`; menús MUI que cambian con la ventana abierta
  (`mui_menu_add`, `mui_menu_extend`, `mui_menu_remove`); `mui_list_add_lines` (300 líneas en 0,6 s en un A1200,
  antes 10,6 s); `mui_request_text`; `rexx_send_wait` (ARexx con tiempo límite); `str_join`; `l.has(x)`.
  1061 funciones.
- **Mejora:** la orden `dash` compila en la mitad de tiempo o menos en el Amiga, con los mismos bytes.
- **Mejora:** `input_menu` elige en los menús de MUI; `mui_text_editor` sin Textinput da un campo de una línea.
- **Arreglo:** con `./dash`, una función que cambiaba un parámetro (por ejemplo dentro de un `if`) podía dejarlo con
  su valor de antes y pisar un dato del programa. Conviene recompilar lo hecho con `./dash`.
- **Arreglo:** `l.sort(fn(a, b) -> a < b)` con textos ordena; `--profile` ve todas las funciones; nombres que son
  palabras de C (`int`, `main`...) valen por `--gcc`.
- **Extensión de VS Code 0.6.0** (en el repositorio, aún no en la tienda): ejecutar en DashOS, la ayuda de Dash y
  errores con `--check`.

### 2.15.0 (2026-11-16)

Programas de Dash con ventanas en DashOS, el espacio libre de un disco y elegir un cajón. Todo lo que compilaba
sigue compilando igual.

- **Nuevo:** `path_free_kb(ruta)`: los KB libres del disco donde está una ruta o una asignación (`SYS:`, `Work:`), sin
  pedir que se meta un disco; -1 si no se puede saber.
- **Nuevo:** `dialog_drawer(title, initial)`: la petición del sistema para elegir un cajón (solo cajones). Devuelve
  la ruta entera (`"Work:Juegos"`) o `""` si se cancela.
- **Nuevo:** `mui_menu_radio`: opciones de menú excluyentes en MUI; al marcar una, se desmarcan las de su grupo.
  1011 funciones.
- **Mejora:** `mui_text_editor(0)` no tiene alto fijo: crece con la ventana.
- **Mejora:** `mui_set_text` cambia la imagen de `mui_image`, `mui_image_button` y `mui_image_toggle` también en MUI
  3.8, y un texto de MUI 3.8 que cambia de número de líneas se vuelve a colocar.
- **Arreglo:** con AmigaOS 3.9 y su ROM Update, los programas de `./dash` caían al pedir memoria (Recoverable
  Alert 0100000F). Lo contó JaviTecH.
- **DashOS:** con `./dash --dashos`, un programa de Dash abre ventanas (texto, campos, botones, listas, menús con
  casillas, opciones y submenús, `mui_request`), lee y escribe ficheros y cajones, y abre el selector de ficheros
  de DashOS. Los textos salen en el idioma del sistema.

### 2.14.0 (2026-11-12)

Lo que necesitan los espacios virtuales de TrasfondoVentanas, y salir sin esperar a las imágenes. Todo lo que
compilaba sigue compilando igual.

- **Nuevo:** esconder ventanas de otros programas: `wm_hide(id)` y `wm_show(id)` (AmigaOS 3.2; la ventana
  desaparece del todo y su programa sigue) y `wm_can_hide()`, que dice si el sistema puede. En 3.1 no hacen nada y
  dan `false`. El bit 256 de `wm_flags` dice si está escondida. 1008 funciones.
- **Nuevo:** `window_create` con el flag 32 abre la ventana sin activarla: un aviso que no quita el foco.
- **Mejora:** `cx_key_add` y `cx_watch_add` admiten hasta 64 teclas (antes 32).
- **Arreglo:** sin pantalla propia ni ventana, `screen_width()` y `screen_height()` miden la pantalla pública
  (el Workbench), no 640 x 256. Sirve para medir una ventana antes de abrirla.
- **Arreglo:** al acabar, las imágenes que `image_decode_start` aún decodifica se paran en vez de esperarlas, y las
  que el programa no recogió se liberan. Tras un fallo, Tachyon esperaba a cada foto (casi 3 minutos con una de
  1920x1080 en un A1200) y no devolvía 1,4 MB por imagen.

### 2.13.0 (2026-11-12)

Ventanas modales de MUI. Todo lo que compilaba sigue compilando igual.

- **Nuevo:** `mui_window_modal(win)`, antes de `mui_window_open(win)`: mientras `win` está abierta, las demás
  ventanas abiertas del programa duermen (puntero de ocupado, no atienden) y al cerrarla, de cualquier forma, se
  despiertan. Se pueden poner una encima de otra. Lo pidió David Martínez. 1005 funciones.
- **Arreglo:** un programa que aborta desde el C de `@link` ya muestra lo que imprimió y el aviso, aunque su
  limpieza se cuelgue (lo destapó Tachyon).

### 2.12.1 (2026-11-12)

Para la barra de Trasfondo 2.9. Nada cambia en lo que compilaba.

- **Arreglo:** `window_to_back`, `window_to_front` y `screen_show_title` no hacen nada si la ventana o la pantalla ya
  están así: se pueden llamar en cada vuelta sin gastar. `window_to_back` con una ventana de fondo la pone detrás de
  las otras de fondo. La barra de Trasfondo en la barra de título gasta así 2 puntos menos de CPU en un 68030, y la
  barra completa recupera su sitio si el Workbench deja de ir de fondo (lo contó Ferrán García).

### 2.12.0 (2026-11-12)

Lo que necesitan las ventanas modernas y el explorador de ficheros de Trasfondo, que pidió el usuario. Todo lo que
compilaba sigue compilando igual.

- **Nuevo:** mirar clics y teclas sin quitárselos a nadie: `cx_watch_add` (un filtro de commodity que deja seguir
  el evento) y `cx_event_x`, `cx_event_y` y `cx_event_ms` (dónde estaba el puntero y cuándo pasó).
- **Nuevo:** la barra de título de cualquier ventana: `wm_box` 8 a 15 (bordes, la parte libre de la barra, el botón
  de cerrar), `wm_box_now` (sin esperar mientras se arrastra una ventana), `wm_close` (un clic en su botón de
  cerrar, como haría el usuario) y `wm_double_click_ms`.
- **Nuevo:** para un explorador de ficheros: bits de protección, comentario y fecha de un fichero, para leer y poner
  (`file_protection`, `file_comment`, `file_date` y sus `file_set_*`; `dir_entry_protection` y
  `dir_entry_comment` en `dir_read`), `file_copy_attrs` (la copia igual que el original, como `Copy CLONE`) y copiar
  a trozos para enseñar el progreso y poder cancelar (`file_copy_begin`, `file_copy_step`, `file_copy_end`; la copia
  cancelada se borra). 1004 funciones.
- **Arreglo:** un filtro `"rawmouse mouse_leftpress"` de `cx_key_add` no llegaba nunca: los botones del ratón
  contaban como teclas pulsadas. Ahora no cuentan si la descripción no los nombra.
- **Arreglo:** `wm_active` ya no espera mientras se arrastra una ventana.
- **Arreglo:** el depurador de `./dash` enseñaba como variables las ocultas del compilador (sin nombre; Forja las
  ponía como "Int = ?" tras un `for`). Lo destapó el árbol de variables de Forja que pidió David Martínez.
- **Arreglo:** un programa hecho con `./dash` que falla con una excepción ya da el aviso, en vez de quedarse colgado
  sin sacar nada (lo destapó Tachyon en Amiberry).

### 2.11.0 (2026-11-12)

Ctrl-C para los programas que dan vueltas, y funciones nuevas para MUI y para las ventanas de fondo. Lo que ya
compilaba sigue compilando, salvo lo que guardaba en una variable algo de otro tipo (ver abajo).

- **Nuevo:** Ctrl-C para cualquier programa que esté en un bucle: `Break` en la Shell, el botón Parar de Forja o el
  final del depurador. El programa escribe `***Break` y acaba con código 5, con la limpieza de siempre. Antes, un
  bucle sin fin obligaba a reiniciar el Amiga. Casi no cuesta: con `./dash`, el bucle más apretado tarda un 16 % más
  en un A1200 y un 8 % más en un A500; al lado de una llamada no se nota. Las tareas de `task_start` también acaban.
  Un programa que atiende Ctrl-C él mismo (`break_check`, MUI, `single_instance`, commodities) sigue igual, y
  `DASH_NO_BREAK=1` al compilar lo quita. Hace falta para el Parar de Forja 0.6.1 (lo contó David Martínez).
- **Nuevo:** `mui_active_object`, `mui_string_pos` y `mui_set_string_pos`, para pegar desde un menú donde está el
  cursor de un campo de texto MUI (en MUI 3.8, Amiga+V no pega en la barra de direcciones de Tachyon; lo contaron
  Alex Agauser y Ferrán García).
- **Nuevo:** ventanas de fondo: la propiedad `backdrop` de `Window`, `window_next_backdrop` para decidirlo al
  ejecutar y `screen_show_title` para la barra de título de la pantalla. Así la barra de Trasfondo queda siempre
  detrás de las demás ventanas (lo contó Ferrán García).
- **Arreglo:** con MUI 3.8, `mui_string` y `mui_combo` pegan, copian y cortan con Ctrl o Amiga + V, C y X; MUI 3.8
  no lo hacía solo (lo contaron Alex Agauser y Ferrán García).
- **Arreglo:** `./dash` daba cuentas mal sin avisar en casos como `return espacios(b) - v`: una función copiada en
  línea pisaba el registro de una variable que se usaba después (salía 0 en vez de 4). Lo encontró Forja.
- **Arreglo:** `./dash` rechaza, como ya hacía `./dash --gcc`, guardar en una variable algo de otro tipo (un
  número en un `String`, un `Float` en un `Int`...). Antes compilaba y en el Amiga daba basura o un cuelgue. Un
  programa así ya no compila: hay que convertir el valor (`Int(x)`, `"#{n}"`...).

### 2.10.0 (2026-11-10)

Funciones nuevas para las expresiones regulares. Lo que ya compilaba sigue igual.

- **Nuevo:** los grupos de las expresiones regulares, lo que atrapa cada `( )` (lo pidió David Martínez).
  `regex_group(n)` da el texto del grupo `n` de lo último que encajó (0 es todo). `regex_groups()` da un `[String]`
  con todos, como `groups()` de Python. `regex_group_count()`, `regex_group_start(n)` y `regex_group_length(n)`
  dan cuántos hay, dónde empieza cada uno y cuánto mide. `regex_group_parent(n)` dice dentro de qué grupo está otro,
  para los anidados. Los grupos se numeran por el orden de su `(`; `(?: )` no cuenta.
- **Herramienta:** la que hace el `.lha` y el `.readme` de un programa para Aminet se llama ahora
  `tools/paquete_aminet.py`.
- El paquete del Amiga trae Forja 0.6.0, como el de la 2.9.1.
- Probado en A500, A1200 (3.1) y A1200 con OS 3.2, emulados, y en DashOS.

### 2.9.1 (2026-11-10)

El lenguaje no cambia. Novedades del paquete del Amiga y de Forja, que va dentro.

- **Forja 0.6.0** pone Dash al día desde el propio Amiga. En el menú Proyecto, "Buscar versión nueva de Dash..."
  mira en GitHub y, si hay una más nueva, pregunta si la instala. Cambia todo el cajón de Dash: la orden `dash`,
  Forja, Inferencia, `lib/` y los ejemplos. Antes de tocar nada lo comprueba todo; si algo llega mal, Dash se queda
  como estaba. Los ficheros propios del cajón no se tocan. Al abrir Forja mira una vez al día y solo avisa en la
  salida (se apaga en Preferencias). Por ARexx, `ACTUALIZAR`.
- **Forja 0.6.0** tiene una barra de botones nueva: iconos de color con su nombre, más pequeña. Los botones del
  depurador se ven siempre, en gris mientras no se depura, y el que está bajo el puntero se ilumina.
- El paquete trae también `dash-2.9.1-amiga.tar`, que es lo que baja Forja: cada fichero del cajón comprimido aparte,
  para no necesitar `lha` en el Amiga.
- Quien tenga Dash 2.9.0 o anterior lo instala a mano esta vez (Instalar del `.lha`). Desde la 2.9.1, Forja trae las
  siguientes.
- Probado en el A1200 emulado (FS-UAE) contra una copia de GitHub en el PC. No en un Amiga de verdad.

### 2.9.0 (2026-11-10)

Sintaxis nueva, un módulo y una función nuevos, y dos arreglos. Lo que ya compilaba sigue igual.

- **Nuevo:** `x in ...` dice si x está en algo (lo pidió David Martínez). `x in (1..10)` y `x in (0..20 step 5)`
  valen para los números que daría el `for`. `x in [1, 5, 9]` o `x in lista` buscan un elemento igual, y los textos
  se comparan por su contenido. `x in texto` busca un trozo o un carácter (`s[0] in "aeiou"`). `x in diccionario`
  busca una clave. `x not in ...` es lo contrario.
- **Nuevo:** las comparaciones se encadenan como en Python: `1 <= a <= 10` es `1 <= a and a <= 10`. El valor del
  medio no puede llamar a una función, porque se haría dos veces: eso da error.
- **Nuevo:** `lib/requisitos.dash` lee lo que necesita un programa de la línea `Requires:` de su `.readme` (la
  de Aminet) y comprueba en el Amiga qué falta: CPU, FPU, chipset, tarjeta gráfica, versión del sistema,
  memoria y librerías. Es para que los instaladores sepan lo que falta.
- **Nuevo:** `chipset_model()` da "AGA", "ECS" u "OCS".
- El paquete del Amiga lleva su `Dash.readme`, con lo que necesita Dash.
- **Arreglo:** por `./dash --gcc`, una lista de listas escrita a mano (`[["a", "40"]]`) daba números en vez de
  textos.
- **Arreglo:** por `./dash --gcc`, un programa cuyo único texto venía de una función (`Print locale_language()`) no
  enlazaba.
- Probado en A500, A1200 (3.1) y A1200 con OS 3.2, emulados, y en DashOS.

### 2.8.0 (2026-11-09)

Dos funciones nuevas y dos arreglos. Lo que ya compilaba sigue igual.

- **Nuevo:** `screen_save_png(fichero)` guarda la pantalla de delante, tal como se ve, en un PNG de color verdadero.
  Vale para pantallas con paleta y para las de una tarjeta gráfica. Da `false` si falta memoria o no se puede
  escribir. Las pantallas HAM no salen con sus colores. Salió para las capturas de Trasfondo (lo pidió JaviTecH).
- **Nuevo:** `rexx_signal()` da la señal del puerto ARexx de `rexx_port`, para esperar sus órdenes con
  `mui_wait_event_signals(task_signal() | rexx_signal())` sin que haga falta otro evento (para Tachyon).
- **Arreglo:** `./dash` hacía ejecutables que el Amiga no cargaba ("file is not executable") cuando un programa muy
  grande tenía más de 65535 referencias hacia un mismo trozo de sí mismo. Lo vio Tachyon.
- `./dash --help` explica `--cpu` y `--fpu`: los valores, que por defecto es para 68000 y que un programa hecho para
  otra CPU o con FPU no arranca en un Amiga inferior.
- **Herramienta:** `tools/emu_run.py` elige el vídeo sin ventana con `DASH_EMU_SDL_VIDEO`, para el FS-UAE de Ubuntu.
- Probado en A500, A1200 (3.1), A1200 con OS 3.2 y en el Amiga como CoffinOS con tarjeta gráfica, emulados.

### 2.7.0 (2026-11-09)

Una función nueva y dos novedades de funciones que ya estaban. Lo que ya compilaba sigue igual.

- **Nuevo:** `mui_canvas_take_keys(canvas, true)`: una zona de dibujo de MUI recibe las teclas de la ventana aunque
  el puntero no esté encima, si ningún otro objeto tiene el teclado. Salió del editor de Forja, donde F5 y F10 solo
  llegaban con el puntero sobre el código (lo contó David Martínez).
- **Nuevo:** `bitmap_create` con profundidad 0 crea un bitmap como la pantalla donde se dibuja, también la de una
  tarjeta gráfica. Sirve para preparar un dibujo sin que se vea y copiarlo de una vez, sin parpadeo (lo contó
  JaviTecH, por el dock de Trasfondo).
- **Arreglo:** `font_use` y `font_style` ya no cambian la letra de la pantalla pública del programa
  (`screen_clone_wb`). Los títulos de las ventanas salían con la letra elegida.
- El paquete del Amiga trae Forja 0.5.2: Help o F1 sacan la ayuda del nombre que hay en el cursor (idea de Javier
  R. Santurde "Tolkien"), y F5, F10 y las demás teclas del editor llegan con el puntero en cualquier sitio de la
  ventana (lo contó David Martínez).
- **Herramienta:** `tools/paquete_aminet.py` (antes con otro nombre) hace, de un cajón y su `paquete.txt`, el `.lha` y el `.readme` de un
  programa, listos para Aminet.
- Probado en A1200 (3.1) y A1200 con OS 3.2 emulados.

### 2.6.4 (2026-11-08)

La documentación de los builtins, ampliada, y los arreglos que salieron al escribirla. Lo que ya compilaba sigue
igual.

- **Documentación:** las 961 funciones de [BUILTINS.md](BUILTINS.md) tienen ya su explicación: qué recibe, qué
  devuelve y con qué otras funciones va. Cada grupo empieza con una introducción y un ejemplo completo. Cada ejemplo
  es también un test que se prueba en el emulador. La tabla da los tipos de Dash (`Int`, `String`...).
- **Arreglo:** `joy_x` y `joy_y` no daban arriba ni abajo, y `joy_button` miraba el segundo botón en vez del
  disparo.
- **Arreglo:** `wait_key` volvía con 0 si llegaba otro mensaje antes de la tecla, y `wait_click` gastaba toda la
  CPU mientras esperaba.
- **Arreglo:** `gfx_flood` no rellenaba en una ventana de `window_create`.
- **Arreglo:** `tilemap_draw` dejaba vacías las celdas que seguían a la primera celda en espejo.
- **Arreglo:** en una pantalla propia, `color_pen` daba el color 1 para cualquier color; `rtg_write_pixel` y
  `rtg_fill_rect` en una pantalla de paleta pintaban casi todo en el último color. Ahora usan el más parecido de la
  paleta.
- **Arreglo:** `random_range` con `max` menor que `min` podía dividir por cero; ahora devuelve `min`.
- **Arreglo (`./dash --gcc`):** unas comillas dentro de una interpolación (`"#{f("x")}"`) daban error de sintaxis.
  Con `./dash` ya iba bien.
- **Arreglo:** un carácter (`t[i]`) donde va un texto, como en `str_find` o `str_replace`, iba como un número sin
  sentido. Ahora va como un texto de una letra, por los dos caminos.
- Probado en A1200 (3.1), A500 y A1200 con OS 3.2 emulados.

### 2.6.3 (2026-11-08)

Un arreglo de `./dash --gcc` y Forja 0.5.1 en el paquete. Lo que ya compilaba sigue igual.

- **Arreglo (`./dash --gcc`):** un programa que solo usaba `run_start` y `run_finish` no enlazaba (faltaban
  funciones de textos del runtime). Con `./dash` ya iba bien.
- El paquete del Amiga trae Forja 0.5.1: al depurar, el código ya no salta ni se repinta entero en cada paso (lo
  contó David Martínez).
- Probado en A1200 (3.1) emulado.

### 2.6.2 (2026-11-08)

Un arreglo del compilador y dos cosas de las herramientas. Lo que ya compilaba sigue igual.

- **Arreglo (`./dash`):** una interpolación con más de 16 números (`"#{a} #{b} ..."`) daba algunos mal: los
  últimos pisaban a los primeros. Salió en el editor de mapas de Forja. Con `./dash --gcc` ya iba bien.
- **Herramientas:** `tools/emu_run.py --cd CARPETA` monta esa carpeta como `Proyecto:` y ejecuta los programas en
  ella, así que encuentran sus ficheros con una ruta relativa.
- **Extensión de VS Code:** ajuste `dash.outputFolder` para elegir dónde van los ejecutables (idea de Ferrán
  García), y "Ejecutar en emulador" arranca el programa en la carpeta de su `.dash`. Llega con la próxima versión
  de la extensión.
- El paquete del Amiga trae Forja 0.5: "Ejecutables en:" en Preferencias (idea de Ferrán García).
- Probado en A1200 (3.1) y A500 emulados, por los dos caminos.

### 2.6.1 (2026-11-07)

Dos arreglos. Lo que ya compilaba sigue igual.

- **Arreglo (`desktop_canvas`):** dos programas con lienzo en el escritorio a la vez (Trasfondo y otro) colgaban la
  pantalla. Ahora pueden estar los dos, y cada uno deja el fondo como estaba al acabar. Los dos programas tienen que
  estar compilados con esta versión o una posterior.
- **Arreglo (sprites):** en una pantalla PAL o NTSC normal, `sprite_load` avisaba de que era una pantalla de
  tarjeta gráfica (RTG). Salió con el juego de ejemplo de la extensión de VS Code.
- Probado en A1200 (3.1 y 3.2), A500 y un CoffinOS emulados.

### 2.6.0 (2026-11-07)

Soltar iconos sobre las ventanas MUI y los builtins propios de DashOS. Lo que ya compilaba sigue igual.

- **Iconos soltados sobre una ventana MUI:** `mui_on_drop(objeto, id)` hace que `mui_wait_event()` devuelva `id`
  cuando se suelta un icono del Workbench sobre ese objeto (sobre una ventana, en cualquier sitio de ella). Las
  rutas, con `app_drop()`. Todas las ventanas MUI admiten ya iconos. Lo usa Tachyon para abrir una página guardada
  (idea de Ferrán García). Probado con MUI 3.8 y MUI 5.
- **DashOS:** 32 builtins propios (canales, llaves, temporizadores, memoria compartida, procesos y grupos). Solo
  compilan para DashOS; en el Amiga dan un error que lo dice.
- **`return` en `Main`:** sin valor, acaba el programa, ahora también con `./dash --gcc` (antes solo con `./dash`).
- Probado en A1200 (3.1 y 3.2) y A500 emulados, por los dos caminos.

### 2.5.0 (2026-11-07)

Arreglos del compilador que encontró Forja, la fuga de memoria de Trasfondo y un builtin para las imágenes de su
dock. Lo que ya compilaba sigue igual.

- **Imágenes a otro tamaño:** `image_from_decoded_size(d, ancho, alto)` hace una imagen de una decodificada (un PNG
  con transparencia, por ejemplo) a otro tamaño, con los bordes suaves.
- **Arreglo (fuga de memoria):** las funciones que solo leen sus textos recibían una copia que no se liberaba nunca
  cuando el texto era calculado. Ahora reciben el texto tal cual: `tooltype`, `date_text`, `file_copy`, `notify`,
  `screen_font_text_width`, `wifi_read`, `net_driver_read`, `rexx_reply`, `dir_change`, `input_text` y las que
  cargan o guardan ficheros. Era la memoria que perdía el fondo de Trasfondo con las horas (lo contó Oskisrp).
- **Arreglo (`./dash`):** en un programa muy largo, un salto que había que alargar podía pisar la instrucción
  siguiente.
- **Arreglo (`./dash --debug`):** una función que nadie llama ya no deja datos de depuración que apuntan a otra
  función. El depurador de Forja podía romper el programa al ir paso a paso.
- Probado en A1200 (3.1 y 3.2) y A500 emulados, por los dos caminos.

### 2.4.0 (2026-11-06)

Lo que piden el dock y los avisos de Trasfondo 2.2. Todo son novedades; lo que ya compilaba sigue igual.

- **Iconos a otro tamaño:** `icon_draw_size(icon, x, y, ancho, alto)` dibuja un icono de `icon_load` más pequeño o
  más grande, con los bordes suaves (en pantallas de color real; en las de paleta, a su tamaño y centrado).
- **Un puerto ARexx propio:** `rexx_port(nombre)` lo abre; las órdenes llegan con `rexx_get()` y se contestan con
  `rexx_reply(rc, resultado)`. Antes Dash solo podía mandar órdenes (`rexx_send`). Manual, sección 18.
- **Avisos:** `notify(titulo, texto)` deja un aviso en el escritorio, con el nombre del programa: a la barra de
  Trasfondo por ARexx (puerto `TRASFONDO`) o, si no está en marcha, en su lista, que enseña al arrancar.
- **Arreglo:** `run_program` y `run_command` en un programa arrancado desde el Workbench daban a la orden solo `C:`
  en el path, y así también a un Shell abierto con `C:WBRun` (el del dock de Trasfondo). Ahora le dan una copia
  del path del Workbench, el mismo que da un doble clic.
- **`wm_bar_gadgets()`:** a qué distancia del borde derecho empiezan los botones de la barra de título de la
  pantalla del Workbench (el de profundidad), preguntado a la pantalla.
- **Pegar en los campos de texto:** en los de GadTools y ReAction (`gt_string`, `gt_integer`, `textfield_create`,
  `integer_create`, `ra_add_string`), Amiga derecha, Amiga izquierda o Ctrl con V pegan el portapapeles donde está
  el cursor (su primera línea; en uno de números, solo las cifras), con C copian todo el texto y con X lo cortan.
  Antes, Amiga + V escribía una "v". Los de MUI ya pegan solos, con Amiga derecha o Ctrl + V.
- **Arreglo:** `window_move` justo después de `window_resize` (o al revés) devolvía a la ventana el tamaño (o el
  sitio) de antes, porque el sistema cambia la ventana más tarde. Ahora la segunda parte de lo pedido por la
  primera. Se notaba en la barra de Trasfondo en la de título: al encoger dejaba un hueco.
- Probado en A1200 (3.1 y 3.2) y A500 emulados, por los dos caminos.
- **Arreglo:** en MUI, el color de un texto (`mui_set_text_pen`, el `"color"` de un `.dashui`) usa un color de la
  paleta de la pantalla en todas las pantallas. En una de 32 bits con MUI 5 el texto se quedaba oscuro (Forja).

### 2.3.1 (2026-11-04)

Arreglos y el paquete del Amiga con dashgit. Nada que cambiar en los programas.

- **Red con `./dash`:** el compilador directo no cerraba `bsdsocket.library` al salir. Cada programa con red la
  dejaba abierta, y en un mismo Shell FS-UAE la negaba desde el noveno.
- **Paquete del Amiga:** trae dashgit, un git escrito en Dash (`DASH:dashgit`, GPLv2 como git, con
  `DASH:dashgit.LICENSE`; fuentes en https://github.com/FreeMEM/dashgit). **Está en alfa:** queda mucho por
  probar. Trae Forja 0.3, con su menú Git, y los `.dashui` de los ejemplos (sin `mui_navegador.dashui`,
  `mui_navegador_editor.dash` no compilaba en el Amiga).

### 2.3.0 (2026-11-04)

Dash para DashOS (AArch64), lo que piden el dock y los colores de Trasfondo 2.0 y lo que necesita dashgit, un git
escrito en Dash. Todo son novedades; lo que ya compilaba sigue igual.

- **DashOS:** `./dash --dashos` compila para DashOS, un ELF de AArch64 (little-endian; `--be` big-endian, `--pie`
  en cualquier dirección), por los dos caminos (`--dashos --gcc`, con clang). Float y Double con la FPU, textos en
  UTF-8. `@amiga struct` y `Ptr X`: vistas sobre memoria con la disposición del 68000, para las estructuras de
  AmigaOS, con `amiga_alloc` y `amiga_free`. En 68k, los ejecutables salen igual que antes. Manual, sección 25.
- **Ventanas de otros programas y del Workbench:** `wm_path` (la ruta del programa de una ventana),
  `file_real_path`, `screen_pixel_rgb` (el color de la pantalla, sea de quien sea), `screen_pen_rgb` (los colores
  del Workbench), `app_window` y `app_drop` (iconos soltados encima desde el Workbench), `icon_load` e
  `icon_draw` (iconos .info como los pinta el Workbench, sin datatypes) y `window_use` (volver a dibujar en la
  ventana declarada).
- **Para git:** `sha1` y `sha1_text`, y por partes `sha1_new`, `sha1_add`, `sha1_hex`, `sha1_bytes`...;
  `adler32`, `inflate_used` (dónde acaba un objeto comprimido), `program_exit(rc)` y `locale_gmt_offset`.
- **`./dash --gcc` con C de `@link`:** lo que se le pasa ya no se queda sin liberar (con `--memcheck`, Tachyon dejaba
  textos y objetos vivos) y sus librerías se enlazan en cualquier orden y solo con lo que se usa.
- **`dash` en el Amiga:** `version dash` dice su versión (antes, "%s (%d.%d.%d)"), y los programas con catálogo ya
  no llevan una marca de versión vacía delante de la suya.
- **Instalador:** si ya hay `DASH:`, ofrece poner al día esa instalación en su sitio; un fichero que estorba se
  aparta como `.antes`; en `S:User-Startup`, `DASH:` y el Path (también `DASH:Forja` y `DASH:Inferencia`: `forja` e
  `inferencia` desde cualquier Shell) solo si su cajón está, así que mover el cajón ya no para el arranque; la ruta
  de dash de Forja es `DASH:dash`. Trae Forja 0.2 e Inferencia 0.1, con su número de versión.
- **MorphOS:** los ejecutables de 68k de Dash funcionan en MorphOS (los probó Tolkien).
- Probado en A1200 (3.1 y 3.2) y A500 emulados, y el instalador en Coffin.

### 2.2.0 (2026-11-03)

Lo que piden el editor de sprites y de mapas de Forja y Fragua, la biblioteca de juegos. Todo son builtins nuevos;
lo que ya compilaba sigue igual, salvo las ventanas sin pantalla propia (abajo).

- **Mapas de tiles:** `tilemap_create`, `tilemap_load` y `tilemap_save` (IFF `FORM FMAP`, el del editor de mapas
  de Forja), celdas con espejo (`tilemap_get`, `tilemap_set`), capas (nombre, tipo, visibles; añadir, quitar,
  mover), `tilemap_resize` y objetos (`tilemap_object_add`, `_find`, `_x`, `_y`, `_kind`...). `tilemap_draw` y
  `tilemap_draw_masked` pintan un trozo del mapa con los fotogramas de un BOB, de una vez en la ventana.
- **Sprites y BOB:** `sprite_load_attached` (sprites acoplados de 15 colores), `sprite_rgb8`, `sprite_load_colors`,
  `bob_load_colors`, `bob_frame_width` (y `bob_load` lee el ancho de fotograma que guarda Forja), `bob_paste`
  (un fotograma con máscara sin guardar el fondo) y `bob_width`, `bob_height`, `bob_frames`.
- **Pantallas:** `screen_double_buffer` y `screen_flip` (doble búfer), `screen_clone_wb` (un clon público del
  Workbench), `screen_make_default`, `screen_visitors`, `mui_window_screen`, `dialog_screen_mode` y
  `screen_open_mode`. Una pantalla propia sin ventana ya se puede dibujar (`gfx_rgb8` colgaba).
- **Ventanas sin pantalla propia:** se abren en la pantalla pública por defecto en vez de en el Workbench siempre.
  Mientras nadie cambie la pública por defecto, es el Workbench, como antes.
- **Dibujo:** `gfx_pens_draw` (una imagen de lápices de una vez, con zoom; en planos, una sola copia del blitter),
  `color_pen_free`, y `key_down` (si una tecla está pulsada ahora, para juegos).
- **Para el Amiga:** el paquete trae Forja con sus editores de sprites y de mapas.

### 2.1.0 (2026-11-03)

El mismo C de `@link` vale por los dos caminos, el directo y por C con gcc. Es el paso para llevar programas como
Tachyon a PowerPC.

- **`@link` por C con gcc:** `./dash --gcc` da al C enlazado las mismas funciones del runtime que el directo
  (`dl_str_dup`, `dl_arr_get`, `dl_retain`...) y los builtins como `db_nombre` (`db_time_ms`...). Solo entran las
  que ese C llama.
- **`./dash --gcc --cabecera tipos.h programa.dash`:** escribe los structs del programa tal como los coloca el
  camino por C, sus constantes y los prototipos de las `@export`, con los mismos nombres que la del directo. Un
  `Bool` ocupa ahí 2 bytes, así que el C se compila aparte para cada camino, cada uno con su cabecera.
- **`./dash --gcc` desde cualquier carpeta:** antes había que estar en la del repositorio o poner `PYTHONPATH`.
- **Constructores:** solo se pueden omitir los últimos campos, y solo si tienen valor por defecto. Antes, con un
  campo con valor por defecto en medio del struct, los dos compiladores aceptaban una llamada a la que le faltaba
  un campo obligatorio de detrás. Ahora es un error, como dice el manual. Un programa que compilaba así tenía
  los campos desplazados.

### 2.0.2 (2026-11-03)

El compilador directo genera código más rápido. Ya va igual o más rápido que el camino por C (`--gcc`) en casi
todo. Nada que cambiar en los programas.

- **Textos:** unir textos (`s = a + b`, `s = "x" + n`, `"...#{x}..."`) va la mitad de tiempo que en la 2.0.1. Ya es
  un 9 % más rápido que por C en un A1200 y un 7 % en un A500.
- **Coma flotante:** la mitad de tiempo que en la 2.0.1; igual que por C. Los cálculos que no cambian dentro de un
  bucle se hacen una sola vez, antes.
- **Listas:** leer y escribir `a[i]` va en línea, sin llamar al runtime: un 31 % menos de tiempo. Aún es un 12-15 %
  más lento que por C.
- **Enteros:** `r = a + b` se calcula en el registro de `r`, y dividir por una constante sin comprobaciones cuando
  se sabe el rango. Las llamadas a funciones, un 8 % más rápidas.

Medido con `tools/comparativa/medir_dash.py` en un A1200 y un A500 emulados.

### 2.0.1 (2026-11-02)

La 2.0 pasa a `main`. Una sola orden, `./dash`, con dos caminos: directo a hunk (por defecto) y por C con gcc
(`--gcc`). Cómo instalar cada uno y cuándo usarlo: [README, Instalación](../README.es.md#instalación).

- **Un solo `dash`:** lo que en la 2.0.0 era la orden `./dash1` es ahora `./dash --gcc`. Un programa con C dentro
  (`@native`, `@c`, `@header`) o una opción de gcc (`-O`, `-O0`, `--small`, `--multifile`, `--no-hunk`) ya no da
  un error: `./dash` lo pasa por C él solo y lo dice en una línea. `./dash --version` dice "Dash 2.0.1". En el
  Amiga la orden también se llama `dash` (antes `dashc`), y sus runtimes, `dash_*.drt`.
- **Amiberry con JIT ya no se cierra:** en Amiberry 8.2.2 con JIT, en un PC, el emulador entero se cerraba con
  algunos programas (lo vio Tachyon, al descomprimir con zlib). Es un fallo de Amiberry
  ([aviso](https://github.com/BlitterStudio/amiberry/issues/2591)); gcc ya no genera las instrucciones que lo
  provocan (`-fno-branch-count-reg`), tampoco en el runtime del compilador directo. En un A500, algunos bucles
  muy cerrados compilados por C van hasta un 10 % más lentos; en un A1200, sin cambio claro.
- **`cpu_start` y `cpu_sample` con varios programas a la vez:** antes, dos programas que medían la CPU (la barra y
  el panel de Trasfondo) se repartían las tareas y cada uno veía solo las suyas. Ahora el primero publica su tabla
  y los demás la leen: todos ven todas las tareas.
- **Extensión de VS Code:** sus tareas, la vista previa y el depurador usan `./dash` y `./dash --gcc`; con una
  2.0.0 siguen como antes.

### 2.0.0 (2026-10-31, versión previa)

Un compilador nuevo. `./dash` es ahora **dashc**: escrito en C, genera él mismo el código 68000 y enlaza el
ejecutable con su runtime, sin gcc ni el Python con Lark de antes. El compilador de la 1.x sigue, sin cambios,
como `./dash1`. Sube el número mayor porque `./dash` deja de compilar los programas con C dentro y algunas opciones;
`./dash1` los compila como siempre. Detalle en el [manual, sección 24](MANUAL_REFERENCIA.md#24-dash-20-el-compilador-directo).

- **dashc:** el mismo lenguaje, los mismos builtins y el mismo runtime que la 1.x, así que los programas hacen lo
  mismo. En la batería de tests de Dash compilan todos los programas que no llevan C, y los que se comprueban en
  el emulador dan la misma salida que con la 1.x (salvo uno, por la FPU del emulador). Para construirlo basta un compilador de C del PC y Python 3
  (`make -C dashc`). `./dash --version` dice "Dash 2.0.0 (dashc)".
- **En el Amiga:** dashc también se compila para el Amiga (`make -C dashc amiga`, corre en un 68000) y, con el
  mismo fichero de entrada, escribe el mismo ejecutable byte a byte que el del PC. Para instalarlo allí,
  `dash-2.0.0-amiga.lha` (de `tools/paquete_amiga.py`), con su instalador: el cajón Dash y el `Assign DASH:`.
- **Qué cambiar:** un programa con `@native`, `@c` o `@header`, a `./dash1`, o su C a un objeto con `@link` y
  `@extern`. Las opciones `-O`, `-O0`, `--small`, `--multifile` y `--no-hunk`, a `./dash1`. En los dos casos
  `./dash` da un error con la orden de `./dash1` que lo hace. `--stack 0` ya no deja la pila del shell.
- **C ya compilado:** `@link "x.o"` o `"libx.a"` enlaza un objeto o una biblioteca del gcc de Amiga; `@extern`
  declara sus funciones (con `Int`, `Bool`, `String`, structs y `Func`); `@export` (nuevo, también en la 1.x)
  hace que una función de Dash se pueda llamar desde ese C por su nombre. El runtime pone lo de libc y libm que
  ese C necesita, y `dashc --cabecera` escribe los structs del programa como cabecera de C.
- **Opciones de dashc:** `--fpu`, `--cpu`, `--memcheck` (también junto con `--fpu`), `--stack`, `--profile` y
  `--debug`, que prepara el programa para el depurador nuevo.
- **Depurador nuevo:** los builtins `dbg_*` depuran desde otro programa uno compilado con `./dash --debug`
  (puntos de parada, paso a paso, pila, variables, registros y memoria). No usa el modo traza de la CPU, el que
  Emu68 no tiene.
- **`task_start`** acepta una función de Dash; dashc comprueba al compilar que no crea textos, listas ni structs
  (corre a la vez que el programa).
- **Builtins nuevos (también en la 1.x), 836 en total:** imágenes PNG, JPEG, GIF, BMP, WebP y SVG decodificadas
  por el programa, sin datatypes (`image_decode`); fuentes TrueType, WOFF y WOFF2 (`font_from_ttf`); red en una
  tarea aparte (`net_bg_*`); gzip y zlib (`inflate_auto`); sistema y programa (`time_unix`, `run_command`,
  `program_path`, `cpu_model`...); tareas, puertos y asignaciones del sistema (`tasks_read`, `ports_read`,
  `assigns_read`); ARexx (`rexx_send`); variables de entorno (`env_get`, `env_set`); memoria (`mem_puddle`,
  `mem_trim`); ventanas de otros programas, para pruebas (`window_find`, `input_menu`...); un gestor de ventanas
  (`wm_*`); el depurador (`dbg_*`) y más MUI.
- **Ventanas (también en la 1.x):** `On RightClick` (con `rmbtrap`), `On Inactive` y ventanas sin barra de título
  (`title ""`).
- **Memoria del C enlazado:** el `malloc` de dashc para ese C usa un pool de exec, y el `FreePooled` de exec 40
  (Kickstart 3.1) podía devolver al sistema un trozo del pool con bloques aún en uso, según lo que hubiera antes
  en esa memoria. dashc lo evita.
- **VS Code:** las tareas (compilar, ejecutar en el emulador, con comprobación de memoria o con perfil) y la vista
  previa de MUI ("Ver en Amiga") compilan con `./dash`, y con `./dash1` si el programa lleva C (`DASH_FALLBACK_DASH1=1`
  en `./dash`). El depurador (F5) también: compila con `./dash --debug` y depura en el Amiga emulado con el depurador
  nuevo, a través de `tools/amiga/dbgserver.dash`, que lo maneja con los `dbg_*` y habla con VS Code por la red. Un
  programa con C sigue con `./dash1 --debug` y gdb, como antes.
- **Medidas:** los ejecutables de los programas de prueba suelen salir algo más pequeños que con gcc, aunque hay
  casos más grandes. En Tachyon, de momento, más lento que la 1.x en casi todas las fases (hasta un 18 %, en un
  A1200 emulado).
- Probado en A1200 y A500 emulados (FS-UAE).

### 1.0.1 (2026-10-28)

Programas más rápidos y con menos memoria. No cambia nada del lenguaje: lo que compilaba con la 1.0.0 compila igual.
Detalle y medidas en [RECURSOS_LOOP.md](RECURSOS_LOOP.md) ("Tercera ronda").

- **Textos:** cada texto guarda su longitud y `s = a + b` se escribe en el sitio de `s` si cabe. Unir texto y número
  va un 17 % más rápido; la interpolación, un 8 %.
- **Diccionarios:** las claves literales llevan su hash calculado al compilar. Buscar con una clave literal va un
  34-41 % más rápido.
- **Comparar con un literal:** `s == "hola"` mira el primer carácter antes de llamar a `strcmp`. Una cadena de
  comparaciones va un 54 % más rápida.
- **Float:** en un 68020, 030 o 040 la multiplicación usa la instrucción de 32 bits del procesador: un 20 % más
  rápida. En el 68000, un 2 % más lenta (lo que cuesta mirar el procesador).
- **Memoria:** cada programa usa 8 KB menos (la pila para las excepciones del procesador ya no es aparte).
- **RTG:** el lienzo del escritorio sin fondo no lee de la tarjeta gráfica al actualizarse.
- **Coste:** los ejecutables son un 1,8 % más grandes; retornar un texto y crear un struct con texto, un 2-3 % más
  lentos.
- Sin probar en un 68060 ni en una máquina real.

### 1.0.0 (2026-10-27)

La primera versión con número. Recoge todo lo hecho hasta ahora (registro completo en [ROADMAP.md](ROADMAP.md)):

- **Lenguaje:** tipos inferidos, `Int`, `Float` (por software) y `Fixed` (16.16), textos con interpolación,
  listas y diccionarios con tipo, structs con métodos e interfaces, funciones como valores y lambdas, módulos con
  parte privada, memoria automática sin recolector (temporales por vuelta y contadores de referencias).
- **Sin gurús por un descuido:** un campo de `nil` o una excepción del procesador acaban el programa con un mensaje
  y la limpieza normal; `--memcheck` comprueba la memoria y `--debug` lleva al depurador.
- **686 builtins** (94 de MUI): Intuition, GadTools, ReAction, MUI 3.8 y 5, gráficos (también RTG), sprites,
  Copper, Blitter, audio y módulos ProTracker, IFF y datatypes, red (TCP, UDP y TLS con AmiSSL), procesos,
  commodities, catálogos de idioma, el portapapeles, el fondo del Workbench y monitores del sistema. Lista en
  [BUILTINS.md](BUILTINS.md).
- **Herramientas:** catálogos sin FlexCat (`tools/catalogo.py`), el emulador sin ventana (`tools/emu_run.py`),
  benchmarks y el editor visual de ventanas MUI (`.dashui`).
- **VS Code:** colores, errores al escribir, autocompletado, compilar y ejecutar en el Amiga emulado, depurar
  (también en un Amiga real por red) y el editor visual de MUI. Desde esta versión avisa de versiones nuevas de Dash.
- **Requisitos de los programas:** Kickstart 3.0 y un 68000; MUI y TLS piden un 68020. `--cpu 68020` a `68060`
  afina el código para cada procesador.
- **Para compilar:** Python 3 con Lark y el gcc de Amiga de bebbo (6.5); ver [INSTALACION.md](INSTALACION.md).
