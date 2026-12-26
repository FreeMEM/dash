# Publicar Dash 3.0: paquetes para Linux, Windows, Amiga y DashOS

Plan y bitácora del /loop de la publicación de Dash 3.0 (empezado el 2026-12-08; rama `release3` desde `origin/dash3`,
worktree `.worktrees/release3`). Encargo de jefe-dash, pedido por el usuario el 2026-12-08. La idea de Dash 3.0 fue de
SantiDarkG. El desarrollo de 3.0 está en `docs/DASH3_LOOP.md`; aquí, lo que hace falta para que alguien lo descargue
y compile.

Reglas: no se fusiona en main (lo hace jefe-dash). Publicar (etiqueta, release, web, Telegram), solo con el sí del
usuario. Pruebas pesadas de una en una, con la carga por debajo de 20.

## 1. Inventario (2026-12-08, origin/dash3 720a082)

### Dónde corre el compilador y para qué sistemas genera

Hoy el compilador corre en Linux x86-64 (el PC de desarrollo) y en el Amiga. Desde Linux genera para todos los
destinos; desde el Amiga, solo para el Amiga.

| Corre en \ genera para | Amiga 68k | Linux x86-64 | Linux ARM64 | Windows x86-64 | DashOS ARM64 | DashOS x86-64 |
|---|---|---|---|---|---|---|
| Linux x86-64 | sí (los dos caminos) | sí | sí (con sysroot) | sí (con llvm-mingw) | sí | sí |
| Linux ARM64 | sin probar | sin probar | sin probar | sin probar | sin probar | sin probar |
| Windows x86-64 | `dashc.exe` hecho a mano el 08/12: da el mismo hunk que en Linux | no | no | `dashc-x64.exe` falla ("desplazamiento de más de 2 GB": `long` de 32 bits en Windows) | no | no |
| Amiga 68k | sí, directo (paquete de siempre) | no | no | no | no | no |
| DashOS | no | no | no | no | no | no |

### Baterías (2026-12-08, release3 = origin/dash3 720a082)

En el PC (32 núcleos, 12 a la vez). "posterior" = tests que piden algo que ese sistema aún no tiene (pantallas
propias, ReAction, exec...): no cuentan como fallo. "build" en DashOS = no compila allí (lo propio del Amiga).

| Sistema | Por C (`--gcc`) | Directo (`./dash`) |
|---|---|---|
| Linux x86-64 | 302 bien, 238 posterior, 0 fallos (de 541) | 273 bien, 267 posterior, 0 fallos |
| Linux ARM64 (qemu-aarch64) | 290 bien, 248 posterior, 0 fallos (de 539) | 261 bien, 277 posterior, 0 fallos |
| Windows x86-64 (wine de este PC) | 280 bien, 254 posterior, 6 salida distinta (de 541) | 253 bien, 281 posterior, 6 salida distinta |
| DashOS ARM64 (qemu-aarch64) | 158 bien, 350 no compilan, 13 sin kit-c | 153 bien, 356 no compilan, 12 sin kit-c |
| DashOS x86-64 (en el PC) | 158 bien, igual | 153 bien, igual |
| Amiga (`tests/run_tests.py`, sin emulador) | 895 de 895 | |

"sin kit-c": `~/Projects/dashos/build/libkit_c.a` no está hecho en esta máquina (lo hace `make -C kernel kit-c` de
DashOS); no es un fallo de Dash.

Windows: las 6 salidas distintas son de ventanas (gl_sin, gt, gt_gadgets, imagen, kit, kit_c4) con el wine de este PC,
recién puesto (su primer arranque se colgaba sin pantalla; rehecho con `wineboot -i` sin mono ni gecko). Con el wine de
pegaso, gt_gadgets, gl_sin y kit pasan: son del wine de aquí, no de Dash. Ojo: con wine en este PC,
`tools/anfitrion.py` usa el de aquí antes que `DASH_WINE_HOST`; para forzar pegaso, un PATH sin wine.

### Qué hace falta hoy para compilar en el escritorio

Todo sale del repositorio clonado; no hay paquete. `./dash --linux` y `--windows` van por `tools/anfitrion.py`
(Python), que en cada compilación:

- compila con clang el C de la plataforma (`plat.c`, `red.c`, y con ventanas `amiga_gui.c`, GadTools, audio, GL) y
  enlaza con lld;
- la primera vez, rehace el runtime de ese sistema: pasa `runtime/dashos/cocina.dash` por el Dash de Python (Lark) y
  lo compila con clang (`build/anfitrion/<sistema>-<cpu>/`);
- con `mui_*`, compila con cargo (Rust) el kit de DashOS, de un clon de DashOS que baja de GitHub;
- usa SDL3 y OpenSSL del sistema (Linux) o de `~/.local/opt` (Windows: SDL3 de libsdl.org, OpenSSL de MSYS2);
- Linux ARM64 desde un PC: un sysroot de Arch Linux ARM (`tools/sysroot_linux.py`); Windows: llvm-mingw.

DashOS: `./dash --dashos` (`tools/dashos_run.py`), clang con destino `aarch64-none-elf` y ld.lld; el kit de DashOS de
`~/Projects/dashos` o `DASH_KIT_C`. DashOS no tiene imagen pública: solo quien lo construye puede ejecutar el
programa.

Amiga: el paquete de siempre (`tools/paquete_amiga.py`): `dash` de 68k, runtimes, `lib/`, ejemplos, Forja,
Inferencia, dashgit. En el PC, `make -C dashc` y Python 3.

AmigaOS 4: `python3 tools/paquete_amiga.py --aos4` deja en `build/` `dash-X.Y.Z-os4.lha`, su `.readme` y
`dash-X.Y.Z-os4.tar`. **Los tres van en cada versión, a partir de la primera que se publique para AmigaOS 4**: el
`.tar` es lo que baja Forja en ese sistema para ponerse al día, como `dash-X.Y.Z-amiga.tar` en el Amiga de 68000. Sin
él, Forja avisa de la versión nueva y manda a su página.

## 2. Propuesta: qué entra en 3.0 y qué queda para 3.1

**Aprobada por el usuario el 2026-12-08** (en la sesión release3): PowerPC pasa a 3.1; el compilador corre en Windows
ya en 3.0 (zip que compila para Amiga y Windows); adelante con el plan.

Requisito de los tar.gz de Linux (lo vio rapido-tachyon, 08/12): hoy lo hecho con `--linux` pide libssl.so.4 y
libcrypto.so.4 (OpenSSL 4 de Arch) y libSDL3.so.0, y no arranca en Ubuntu 22.04/24.04, Debian 12 ni Raspberry Pi OS.
rapido-tachyon lo arregla en Dash (OpenSSL y SDL3 estáticos, contra la glibc vieja). Los paquetes llevan esas
bibliotecas estáticas y la prueba de instalar desde cero incluye ejecutar en esas distribuciones.

Idea guía: un paquete por sistema donde corre el compilador; cada paquete dice para qué destinos compila. Nada se
compila al instalar (ni Rust, ni el runtime, ni el kit): todo va hecho. Lo que el sistema ya da (clang, Python,
SDL3, OpenSSL en Linux) se pide, con la orden de instalarlo.

### Entra en 3.0

| Paquete | Corre en | Compila para | Lleva | Pide al sistema |
|---|---|---|---|---|
| `dash-3.0.0-amiga.lha` (+ `.readme`, `.tar`) | Amiga 68k, OS 2.0+ | Amiga | lo de siempre (orden `dash`, runtimes, `lib/`, ejemplos, Forja, Inferencia, dashgit) | nada |
| `dash-3.0.0-linux-x64.tar.gz` | Linux x86-64 (glibc 2.34+) | Amiga, Linux x86-64, Linux ARM64, Windows x86-64, DashOS ARM64 y x86-64 | `dash`, los tres `dashc`, el Dash de Python con Lark dentro, `lib/`, ejemplos, runtimes y kit-c hechos para cada destino, SDL3 y OpenSSL de Windows, `instalar.sh` | python3, clang, lld y llvm (con su orden para apt, dnf y pacman; SDL3 y OpenSSL van dentro, estáticos); para Windows, llvm-mingw (`dash --preparar windows` lo baja); para Linux ARM64, `dash --preparar linux-arm64` (el sysroot) |
| `dash-3.0.0-linux-arm64.tar.gz` | Linux ARM64 (Raspberry Pi OS 64 bits, Debian 12+) | Amiga, Linux ARM64, DashOS ARM64 | lo mismo, hecho para ARM64 | lo mismo |
| `dash-3.0.0-windows-x64.zip` | Windows 10/11 x86-64 | Amiga, Windows x86-64 | `dash.exe` (el driver), `dashc.exe` y `dashc-x64.exe`, Python embebido con Lark, runtimes y kit-c de Windows, SDL3.dll, OpenSSL, `lib/`, ejemplos; llvm-mingw dentro o bajado por el instalador | nada |
| DashOS | — | (destino de los paquetes de Linux y Windows) | runtime y kit-c de DashOS dentro de esos paquetes | clang con destino aarch64/x86_64 (el de Linux ya lo trae) |

Instalar: en Linux, `tar xf` y `./instalar.sh` (deja Dash en `~/.local/share/dash` y la orden en `~/.local/bin/dash`;
con `--sistema`, en `/opt/dash` y `/usr/local/bin`). En Windows, descomprimir y `instalar.cmd` (PATH del usuario).
En el Amiga, como siempre.

### Lista de comprobación por sistema

Amiga
- [x] versión 3.0.0 en `compiler/__init__.py` y `dashc/src/main.c`
- [x] `tools/paquete_amiga.py`: lha, readme y tar (con Forja e Inferencia al día)
- [x] `make -C dashc test` (A1200 y A500) y `tests/run_tests.py --emu --emu-a500 --emu-32`
- [x] instalar desde cero en FS-UAE (A1200 3.1 limpio): `Instalar`, `dash DASH:examples/hola.dash -o RAM:hola`, ejecutarlo
      (`tools/probar_paquete_amiga.py`: 12 de 12, con el Installer pulsado con el ratón en el Amiga de Coffin)

Linux x86-64
- [x] `tools/paquete_pc.py linux-x64`: el tar.gz con todo hecho (runtimes de todas las variantes: normal, gui, tls,
      memcheck; kit-c; libs de compiler/clibs.py)
- [x] `tools/anfitrion.py` en modo paquete: usa lo hecho y no busca cargo, el clon de DashOS ni `~/.local/opt`
- [x] `instalar.sh` y `dash --preparar windows|linux-arm64`
- [x] instalar desde cero en un Linux limpio (contenedor de Debian 13 y de Ubuntu 24.04 con podman; Arch): consola,
      ventana, GadTools, MUI (kit), TLS, gl_*; `--gcc` y directo; los ejecutables corren en otra distro
- [x] desde ese Linux: un .exe que corre en Windows 11, un ELF ARM64 que corre en qemu-aarch64, un programa de DashOS
      (compilado; ejecutarlo en DashOS va con el apartado de DashOS)
- [x] rehacer el tar.gz con la versión 3.0.0 y repetir `tools/probar_paquete_pc.py` en las seis

Linux ARM64
- [x] dashc para ARM64 (con clang --target) y el paquete
- [x] instalar desde cero en un Debian 13 arm64 en qemu-system-aarch64; consola, ventana (sin pantalla: DASH_SHOT),
      MUI y TLS por los dos caminos; un programa del Amiga que sale idéntico al del PC
- [x] rehacer el tar.gz con la versión 3.0.0 y repetir la prueba en `vm:debian13-arm64`

Windows x86-64
- [x] dashc-x64.exe en Windows: arreglar lo de `long` de 32 bits (LLP64) en el generador x86-64 y COFF
- [x] el driver (`dash` y `tools/anfitrion.py`) en Windows con Python embebido: sin fcntl ni resource, rutas y
      llvm-mingw del paquete
- [x] el zip y `instalar.cmd`
- [x] instalar desde cero en el Windows 11 de QEMU: Amiga (sale idéntico al del PC), consola, ventana, GadTools
      nativo, MUI (kit), TLS por los dos caminos (ventana y kit, compilados; por ssh no hay pantalla para abrirlos)
- [x] rehacer el zip con la versión 3.0.0 y repetir `tools/probar_paquete_win.py`

DashOS
- [x] runtime y kit-c de DashOS (ARM64 y x86-64) dentro de los paquetes de Linux (Windows no compila para DashOS en 3.0)
- [x] un programa de consola, uno con ventana MUI y uno con gfx_ hechos con el paquete instalado, ejecutados dentro
      de DashOS en QEMU (ARM y x86), con captura (con quien lleve DashOS: usar su prueba de arranque). x86: la ventana
      MUI va; la consola cae en la imagen del 2 de diciembre (también el `hola` de DashOS; lo lleva dashos-27). ARM:
      sin imagen de usar; si no llega a tiempo, probado solo con qemu-aarch64 y dicho en las notas

Documentación
- [x] README (Instalación: un apartado por sistema, con el paquete), MANUAL sección 29 al día (hoy dice que no hay
      GadTools ni MUI) y sección "Dash 3.0", en castellano e inglés
- [x] notas de la versión 3.0.0 en `docs/VERSIONES.md` y `.en.md` (no hay CHANGELOG: VERSIONES hace de él); la
      fecha y lo que entre en dash3 hasta publicar, al final
- [ ] reconocimientos: la idea de Dash 3.0 fue de SantiDarkG (notas, web "Gracias")

### Queda para 3.1

- macOS (E7): no hay Mac; el colega con M2 aún no tiene fecha.
- PowerPC: MorphOS y AmigaOS 4 (E13). Lo decidió el usuario el 2026-12-08: a 3.1.
- El compilador dentro de DashOS (hoy DashOS es solo destino; se podría probar el paquete de Linux ARM64 en su caja
  Linux).
- Desde Windows, compilar para Linux y DashOS; desde Linux ARM64, para x86-64 y Windows.
- ReAction en el escritorio, motores nativos de GadTools/MUI (`--nativo`: GTK, Qt), toolkits del anfitrión (E10),
  copper, sprites y blitter (E9; las pantallas propias ya están).
- Paquetes de sistema: .deb, AppImage, MSI, paquete de Hangar/Paq para DashOS.
- Forja y la extensión de VS Code con el destino elegible.

## Bitácora

- 2026-12-08: inventario y plan (arriba); el usuario lo aprobó. release3 rebasada sobre dash3 ce7c6ba (main dentro).
- 2026-12-08, Windows (LLP64): `nlong` en dashc (`dashc/src/dashc.h`): el `long` de siempre en el Amiga y `long long`
  en el PC, también en Windows, donde un `long` es de 32 bits. Las 340 apariciones de `long` en `dashc/src`, y las
  constantes `0x80000000L`... del generador x86-64 y ARM64 con `LL`. Comprobado: en Linux, dashc, dashc-x64 (ELF y
  COFF) y dashc-a64 (DashOS y escritorio) dan lo mismo byte a byte que antes con los 634 `.dash` de tests/ y
  examples/; `dashc-x64.exe` (llvm-mingw) en wine da lo mismo que el de Linux con 61 tests por los dos formatos
  (82 objetos); `dashc.exe` (68k) da el mismo hunk. dashc.amiga compila sin avisos.
- 2026-12-08, arreglos para los paquetes (pasados a jefe-dash, entran en dash3): `sdl_nada.h` con lo de las pantallas
  propias (test_dashos_gfx no compilaba), `VideoControl` débil en Windows, un programa con TLS no lleva `tlsec` en el
  escritorio, sin `\` dentro de las f-strings (Python 3.10 de Ubuntu 22.04 y 3.11 de Debian 12) (b8954c0, 0dc3c21,
  7ec69c7).
- 2026-12-08, paquetes del PC (eb70425, 9f88083, 7d84e68, 218443a): `tools/paquete_pc.py linux-x64|linux-arm64|
  windows-x64`. Modo paquete: un fichero `PAQUETE` en la raíz; `tools/anfitrion.py` y `tools/dashos_run.py` usan los
  runtimes y el kit hechos (`build/anfitrion/`, `build/dashos/`) y lo de `terceros/` (llvm-mingw, SDL3 y OpenSSL de
  mingw y los estáticos de Linux de rapido-tachyon). Al hacerlo, el paquete compila sus programas de prueba en cada
  destino por los dos caminos, con y sin `--memcheck` (84 de 84 en Linux x86-64), y quita lo que no se usó.
  `dash --preparar windows` baja llvm-mingw (SHA-256 fijo); `--preparar linux-arm64`, el sysroot. Windows: Python
  embebido 3.12, llvm-mingw, `dash.cmd` e `instalar.cmd` (a `%LOCALAPPDATA%\Dash`, PATH del usuario). Tamaños: Linux
  x86-64 63 MB, Windows 219 MB. Pruebas: `tools/probar_paquete_pc.py` (podman: Debian 12 y 13, Ubuntu 22.04 y 24.04,
  Fedora, Arch) y `tools/probar_paquete_win.py` (el Windows 11 de QEMU por ssh; `tar -xf`: `Expand-Archive` tarda
  15 minutos con sus 10.000 ficheros).
- 2026-12-08, documentación (a74e91e): README en los dos idiomas con un apartado por paquete, sección 29 del manual
  ("Linux, Windows y DashOS") al día y notas de 3.0.0 en VERSIONES (la idea, de SantiDarkG).
- 2026-12-08, Windows instalado desde cero en el Windows 11 de QEMU (`tools/probar_paquete_win.py`): `instalar.cmd`,
  `dash` en el PATH, 5 programas para el Amiga y para Windows por los dos caminos; `test_list_methods.exe` y `tls.exe`
  (HTTPS a dash.freemem.space) corren bien; los 5 hunks del Amiga, idénticos a los del PC (compilados desde la
  carpeta del fuente: el nombre del fichero va dentro del ejecutable). Un fallo: `--gcc` caía en Windows porque
  Python allí no acepta una pila de hilo de 256 MB (`threading.stack_size`); ahora 255 MB en Windows
  (`compiler/main.py`).
- 2026-12-08, Linux x86-64 instalado desde cero en podman (`tools/probar_paquete_pc.py`): Debian 12 y 13, Ubuntu
  22.04 y 24.04, Fedora 43 y Arch, 26 de 26 en cada una. Instala con `instalar.sh`; compila para Linux por los dos
  caminos programas de consola, de ventana, de MUI (kit), de TLS y de gl, y los de consola, ventana y TLS se
  ejecutan allí. Compila también para el Amiga (el mismo hunk en las seis), para Windows tras `dash --preparar
  windows` y para DashOS ARM64 y x86-64. Lo hecho en Ubuntu 22.04 corre en este Arch, el `.exe` en el Windows 11 de
  QEMU, y un ARM64 del paquete en qemu-aarch64 por los dos caminos. Arreglado por el camino (5559f4f): las cabeceras
  de SDL3 y OpenSSL de `terceros/` en el paquete (Debian 12 y Ubuntu 22.04 no traen SDL3), un `STRPTR` que el
  clang 14 daba por error, `tarfile` sin `filter` (Python 3.10 y 3.11.2) y un aviso claro si faltan los certificados
  raíz (`ca-certificates`).
- 2026-12-08, Linux ARM64 (36ba435): el paquete (`tools/paquete_pc.py linux-arm64`, 35 MB; destinos Amiga, Linux
  ARM64 y DashOS ARM64; 32 de 32 al hacerlo) lleva dashc, dashc-a64 y dashc-x64 de ARM64 estáticos, enlazados con
  lld (el ld del sistema es solo de x86). `tools/vm_arm64.py`: un Debian 13 arm64 (imagen genericcloud de Debian,
  SHA512 comprobado) en qemu-system-aarch64, con un disco nuevo en cada arranque y cloud-init con su clave de ssh.
  `tools/probar_paquete_pc.py ... vm:debian13-arm64`: 22 de 22 (instala con apt python3 clang lld llvm e
  `instalar.sh`; consola, ventana, MUI, TLS y gl para Linux por los dos caminos, los de consola, ventana y TLS
  ejecutados allí; Amiga; DashOS ARM64). Los 5 hunks del Amiga, iguales a los del paquete de x86-64.
- 2026-12-08, DashOS x86 con la imagen de usar de dashos-27 (del 2 de diciembre, main 9a7eff69), copiada a
  `~/.cache/dash-emu/dashos-release3` sin tocar `~/Projects/dashos`: su `guion_caja_x86.py` copiado y apuntado a la
  copia (`qemu_x86.sh` con KVM, sin compilar nada), con dos pasos más (`lanzador NOMBRE`, `titulo NOMBRE`), y un
  `poner` propio compilado aparte que crea con 0755 (el de DashOS crea con 0644 y el Shell dice "no tiene permiso de
  ejecutar"). `examples/mui_hola` hecho con el paquete de Linux (`--dashos --x64`) abre su ventana desde el lanzador
  (kit-c en x86, que nadie había probado). Los de consola (test_list_methods, test_dashos_gfx, test_dashos_menus, un
  hola) caen desde el Shell con "acabó sin avisar", código 20, por los dos caminos y también hechos con el árbol de
  dash3; y lo mismo el `hola` que trae DashOS: es de la imagen, no del paquete. Pasado a jefe-dash, que se lo pidió a
  dashos-27 con imágenes nuevas de x86 y ARM. La imagen de ARM no está hecha: no se compila aquí.
- 2026-12-08, Amiga: `tools/probar_paquete_amiga.py` descomprime el `.lha` en el PC, lo monta en FS-UAE (A1200, 3.1)
  como Proyecto:, hace el `Assign DASH:` del instalador y compila con la orden `dash` de 68k del paquete; lo hecho
  allí es idéntico byte a byte a lo de `./dash` en el PC (hola, test_list_methods, test_struct_methods: 9 de 9). El
  Installer no se prueba: pide clics.
- 2026-12-08, DashOS x86, corrección (lo explicó dashos-27): los programas de consola de Dash sí corren. No hablan el
  protocolo de arranque del Shell de DashOS, así que su texto va a la serie y el Shell da código 20 al acabar (pasa
  también en main de DashOS; lo lleva jefe-dash). En la serie de la prueba: test_list_methods 13 de 14 líneas
  esperadas (la que falta es la de `--memcheck`), test_dashos_gfx 5 de 5 y test_dashos_menus 8 de 8. dashos-27 dejó
  imágenes de usar de main (909ab657), ARM y x86, en `~/.cache/dashos-imagenes/`: se repite con ellas y la 3.0.0.
- 2026-12-08, Amiga con su instalador (lo pidió el usuario: el emulador con JIT, como las pruebas de Titán, y las
  pruebas sin esperar turno): `tools/probar_paquete_amiga.py` va por omisión en `--machine coffin` (68040 con JIT, 9 s
  en vez de 10 minutos). Quita el `DASH:` que trae Coffin, ejecuta `paquete/Instalar` con el Installer como usuario
  nuevo y pulsa "Seguir" con `input_click` (4 clics); comprueba el `Assign DASH:` a `SYS:Dash` y lo de
  `S:User-Startup` (Assign, Path, Forja, Inferencia), y compila y ejecuta con lo instalado: 12 de 12, idéntico al PC.
- 2026-12-08, 3.0.0 (e191611b, release3 rebasada sobre dash3 68ad196 con T3-T5): los cuatro paquetes rehechos a la
  vez y probados a la vez (lo permitió el usuario). Linux x64: 26 de 26 en Debian 12, Debian 13, Ubuntu 22.04,
  Ubuntu 24.04, Fedora 43 y Arch (Ubuntu repetido: su réplica daba 404 en el glibc recién publicado). Linux ARM64:
  22 de 22 en la VM de Debian 13 arm64. Windows: 27 de 27 en Windows 11. Amiga: 12 de 12 en Coffin con JIT.
  DashOS (imágenes de `~/.cache/dashos-imagenes`, main 909ab657): test_list_methods, test_dashos_gfx,
  test_dashos_menus y mui_hola hechos con el paquete de Linux x64, en x86 y en ARM; los hilos salen con código 0, la
  serie trae las 13 líneas esperadas y la ventana "Hola MUI" sale en pantalla en los dos. El Shell sigue diciendo 20
  (en las notas). `make -C dashc test`: todo bien. `tests/run_tests.py`: 910 de 915; los 5 fallos eran `/tmp` lleno
  (14 GB de restos de `portables.py` de procesos matados el 7-12; borrados) y `test_dash2_cli`, que esperaba "Dash 2.x"
  (c208d079); repetidos, pasan.
- 2026-12-08, baterías con emulador en 3.0.0: `tests/run_tests.py --emu --emu-a500 --emu-32` 2221 de 2230; los 9 que
  fallaron (test_text, test_tilemap_grande, test_tls_async, test_tls_verificados, test_wm, test_asm_directo,
  test_window_to_back, emu500/test_sha256, emu32/test_struct) coincidieron con `/tmp` lleno o con el emulador colgado
  bajo carga; repetidos uno a uno, pasan todos (72 de 72).
