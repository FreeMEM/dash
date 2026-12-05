# Dash más rápido para Tachyon (para `/loop`)

Encargo (usuario, 2026-11-30): "que Tachyon sea mucho más rápido, estable, fiable y renderice mejor que Amelinium".
Reparto elegido por el usuario: esta sesión acelera **el runtime de Dash por dentro** (diccionarios, textos, objetos
y listas) y lo prueba con Tachyon; la otra sesión de ftapias (projects-db) lleva el código de Tachyon (tarea 80 de
~/Projects/tachyon/docs/DASHWEB_LOOP.md, la 80e es suya). Tope: la cuenta ftapias para al 50 % semanal esta semana
(~/.claude-ftapias/state/uso-7d-ftapias.txt).

Datos de partida (bitácora de Tachyon, 80g): en el estilo entero de Wikipedia cada elemento cuesta ~1 ms y dos
tercios se van en el runtime de Dash (dl_dict_slot 11 %, textos ~30 %, objetos y listas ~12 %; el código de
Tachyon, el 20 %). En la carga entera: QuickJS 30 %, expresiones regulares 6 %, runtime de Dash 31 %, Tachyon 13 %.

## Cómo se mide

- Rama `rapido` en `.worktrees/rapido`; `make -C dashc` (y `make -C dashc runtime` tras tocar `compiler/codegen.py`).
- Copia de Tachyon solo para medir (worktree sin rama en el scratchpad, con su `build/` copiado). Nada de Tachyon se
  sube desde aquí.
- Espejo sin red de Wikipedia: `tools/espejo.py https://es.wikipedia.org 40971 --sin-red` (puertos 4097x: los
  40990/40995 son de la otra sesión).
- `DASH=<worktree> tools/medir_visor.py --fases --maquina rtg --sistema ~/.cache/dash-emu/sys32rtg38 --pagina
  http://127.0.0.1:40971/wiki/Commodore_Amiga --perfil`: `tests/bench/fases.dash` de la copia, con dos vueltas más
  de estilo y maqueta.
- Cada cambio: antes y después en la misma tanda; `python3 tests/run_tests.py` y `make -C dashc test` antes de fusionar.
- No fusionar en main mientras la otra sesión pasa una batería de Tachyon (usa ~/Projects/FreeMEMLang).

## Tareas

- [x] R1. Medida de base y perfil por rutina del runtime (estilo y maqueta de Wikipedia).
- [x] R2. Los literales de texto como textos de Dash con su hash, compartidos sin copia.
- [x] R3. El código de dashc: argumentos y literales sin pasar por d0, lista global indexada sin la pila.
- [ ] R4. Lo que salga del perfil, por orden de peso (cuenta de referencias, temporales de texto).

## Bitácora

### 2026-11-30 — R1-R3
- Base (Dash de main, sin perfil, dos pasadas; fases.dash con dos vueltas más): estilo 1256-1333 ms, maqueta
  1779-1817 ms por vuelta. Perfil: dl_dict_slot 10 % (es cuántas búsquedas, no lo que cuesta cada una: ~1,6 us;
  _val de Tachyon hace 484 000), textos ~20 % (temporales y copias), cuenta de referencias ~10 %, el código del
  programa 21 %, el propio perfil ~5 %.
- R2: todos los literales de texto de ./dash son textos de Dash fijos (dash_lit: hash, cabecera y texto en los
  datos, self con una reubicación de los datos; sin código al arrancar; sin repetidos). El runtime los comparte
  (_DASH_STR_LIT: KEEP y HASHED) al asignar, devolver, escapar y como clave de diccionario. Solo: estilo -3 %,
  maqueta -6 % (ruido de ±5 %); programa +1 KB.
- R3: args_to_stack mete constantes, literales y registros en su sitio de la pila sin pasar por d0 (arg_direct);
  un literal a una función copiada en línea, directo a su registro. Con R2: estilo 1214-1264 (-3 %), maqueta
  1596-1623 ms (-11 %); programa 4 KB menor.
- Batería de Tachyon con la rama (copia en el scratchpad, 2026-12-01): la primera vez el grupo grande no arrancó ni
  el primer programa (cuelgue suelto del emulador; la repetición arrancó bien). La segunda, 196/216: los 19 RC=10 sin
  salida eran falta de memoria del Amiga, porque la copia está en una ruta de 118 caracteres y `--memcheck` guarda
  fichero:línea ~28 000 veces (9 MB por programa en vez de 6); sueltos pasan. Con la misma ruta, la rama da un
  programa un 1,6 % mayor que main (las cabeceras de los literales). `test_http` falla por el puerto 40851, ocupado.
  Con la copia en una ruta tan larga como ~/Projects/tachyon (30 caracteres; quitar `resolve()` no basta, Dash
  hace absolutas las rutas): 215/216, como con main (solo `test_http`, por el puerto). Programas de 6,6 MB.
- Fusionado en main (PR #234). Carga entera de Commodore_Amiga en el visor (espejo, RTG, dos pasadas, main de antes
  frente a main con R2-R3): maqueta 1939/2079 frente a 1922/1800 ms (un 7 % menos de media); estilo, JavaScript e
  imágenes iguales dentro del ruido (±5 %). Visor de 4,75 a 4,85 MB; memoria de la página, de 13 346 a 13 218 KB.

### 2026-12-01 — image_decode y los JPEG progresivos
- Un JPEG progresivo de 780x942 (Ko-fi; lo contó Ferrán García) salía roto en Tachyon: stb_image pedía unos 9 MB a
  la vez y en el A1200 de 8 MB de los tests no cabía. Ahora los píxeles de cada componente se toman al final y los
  coeficientes se sueltan al usarlos (PR #235); misma salida en el PC con cinco JPEG.

### 2026-12-01 — R4, primer intento
- Perfil por rutina con main (estilo y maqueta de Wikipedia): dl_dict_slot 11 %, copias y temporales de texto ~15 %
  (_dash_tmp_release_f 3,9 %, _dash_str_dup 3,9 %, _dash_str_alloc_tmp 2,5 %, _dash_str_set_copy 2 %), el código del
  programa 22 %. Por función de Tachyon: _val 242 000 llamadas (4,9 % propio), _calcular_lento 5,6 %.
- Probado: en dl_dict_slot, la clave con el mismo puntero que la guardada da igual sin comparar. Sin efecto medible
  (estilo2 1143-1157 frente a 1136-1185 ms; maqueta2 1478-1496 frente a 1467-1491): descartado. Las claves de
  Tachyon salen del CSS, no de literales.
- Lo que queda con peso: textos con cuenta de referencias en vez de copia al asignar (cambio grande del runtime) y,
  en Tachyon, menos búsquedas (_val).

### 2026-12-05 — R4: Tachyon en Linux x86-64 se queda sin responder en YouTube (lo vio el usuario)
- Rama `rapido-r4` (de `dash3`); Tachyon de su rama `linux` en `rapido-linux`, compilado con `./dash --linux --gcc`
  en el scratchpad. Medidas sin ventana (`SDL_VIDEO_DRIVER=offscreen`) y con Xvfb a 1920x1200; perfil con gdb como
  padre (`ptrace_scope` = 1: no se engancha a un proceso en marcha), parándolo con SIGINT cada 0,2 s.
- Lo que tenía a Tachyon al 85 % en `watch?v=...` era trabajo de más, en Tachyon: (1) el reloj escondido del
  reproductor de YouTube (`ytp-fine-scrubbing-seek-time`, dentro de un `display: none`) cambia unas 30 veces por
  segundo y cada cambio rehacía la maqueta entera de 1456 bloques (~10 ms); (2) medir algo con `display: none` justo
  tras una maqueta encendía `medida_vieja`, que lanza un `resize`, y el diálogo de cookies (iron-fit) se recolocaba
  con cada uno. En 50 s, 2882 maquetas enteras (31 s). Arreglado en `lib/documento.dash`: un texto dentro de lo que no
  se ve no mueve nada, y medir lo que no se ve no pide `resize`. Test `test_documento_oculto`.
- CPU con el vídeo abierto, de los 20 a los 60 s: Tachyon antes 30 s, después 2 s; Chrome 1 s; Firefox 4 s (sin
  ventana, perfil limpio). Chrome: 0 cambios del DOM en 10 s con la página quieta. En dos minutos, la memoria de
  Tachyon pasaba de 617 a 700 MB; ahora se queda en 598 MB.
- Los 5-14 s (y los 55 s de la búsqueda) eran la línea "entera en", que en la navegación sin recargar de YouTube
  (pushState) contaba desde la primera carga: la búsqueda tardaba 1,6 s. Ahora cuenta desde el pushState.
- `js_memoria` (para esa línea) hacía `JS_ComputeMemoryUsage`, que recorre todo el montón de QuickJS: un 7 % del
  tiempo desplazando los resultados. Ahora lee el contador de su JSMallocState.
- De Dash, pendiente: en el escritorio, el MUI del kit no mira la máscara de `mui_wait_event_signals` y
  `_dash_task_wake` solo despierta a las ventanas imitadas de Intuition, así que la tarea de red no despierta a
  Tachyon y cada paso de red espera su tic de 50 ms. Con un tic de 5 ms las cargas mejoran como mucho un 10 %
  (dentro del ruido): no compensa aún tocar el kit de DashOS (`dash_ui_wait_event` necesitaría despertarse desde otro
  hilo).
- Tachyon: commit ff15661 en `rapido-linux` (de `linux`), sin subir. `test_documento` 16/16 en el emulador (Kickstart
  3.1, con `test_documento_oculto`); la batería entera de Tachyon, sin pasar (la máquina iba justa de memoria).
- Varios núcleos (el usuario, 2026-12-05): el pintado de Dash para Tachyon es pequeño a 1920x1200 (1-5 ms por imagen;
  1 ms al desplazar), así que repartirlo entre núcleos no se notaría: descartado tras medirlo. Lo que pesa al
  desplazar es la composición del kit de DashOS (6-20 % de las muestras), pasado a su sesión por jefe-dash. Las tareas
  de Dash con memoria propia y mensajes (para que el código de Dash use varios núcleos) se las encargó el usuario a
  jefe-dash.
