"""Gráficos avanzados (GRAPHICS_ADVANCED): el copper y los bitmaps fuera de pantalla."""

GROUPS = {}


def _f(es, en, see=()):
    return {"es": es, "en": en, "see": list(see)}


_B_ES = "- `id`: el número del bitmap, de 0 a 31 (los mismos que los BOBs).\n"
_B_EN = "- `id`: the bitmap's number, 0 to 31 (the same as the BOBs).\n"

FUNCS = {
    # ------------------------------------------------------------ copper
    "copper_create": _f("""\
- `size`: cuántas instrucciones caben; 0 = 64. Cada `copper_wait`, `copper_move` o `copper_color` es una.

Empieza una lista del copper vacía. Después van las instrucciones, `copper_end` y `copper_install`. Hay una sola
lista: si había una instalada, se sigue viendo hasta que `copper_install` pone la nueva en su sitio (sin una imagen
sin lista entre las dos). Devuelve `false` sin memoria.
""", """\
- `size`: how many instructions fit; 0 = 64. Each `copper_wait`, `copper_move` or `copper_color` is one.

Starts an empty copper list. Then come the instructions, `copper_end` and `copper_install`. There is a single
list: if one was installed, it stays on screen until `copper_install` puts the new one in its place (with no frame
without a list between them). Returns `false` without memory.
""", ["copper_wait", "copper_color", "copper_install"]),
    "copper_wait": _f("""\
- `y`: la línea de la pantalla, contando desde arriba de la pantalla del programa.
- `x`: la posición en la línea; 0 = el principio.

El copper espera a que el haz llegue ahí antes de seguir con la lista. Las líneas van en orden: una espera a una
línea ya pasada no se cumple hasta el siguiente fotograma.
""", """\
- `y`: the screen line, counting from the top of the program's screen.
- `x`: the position along the line; 0 = the start.

The copper waits for the beam to get there before going on with the list. Lines go in order: a wait for a line
already passed is not met until the next frame.
""", ["copper_color", "copper_move"]),
    "copper_move": _f("""\
- `reg`: el registro del chip de vídeo, como desplazamiento desde 0xDFF000: 0x180 es COLOR00.
- `value`: el valor de 16 bits.

Escribe ese valor en el registro cuando el copper llega a esta instrucción. Para efectos que no son de color; un
registro equivocado puede estropear la imagen hasta que se quite la lista.
""", """\
- `reg`: the video chip register, as an offset from 0xDFF000: 0x180 is COLOR00.
- `value`: the 16-bit value.

Writes that value to the register when the copper reaches this instruction. For effects other than colour; a wrong
register can spoil the picture until the list is removed.
""", ["copper_color"]),
    "copper_color": _f("""\
- `index`: el color, de 0 a 31.
- `rgb`: el color en 12 bits, `0xRGB`: `0xF00` rojo, `0x00F` azul.

Cambia ese color desde la línea de la espera anterior. Varias esperas con un color cada una hacen un degradado de
fondo.
""", """\
- `index`: the colour, 0 to 31.
- `rgb`: the colour in 12 bits, `0xRGB`: `0xF00` red, `0x00F` blue.

Changes that colour from the line of the previous wait on. Several waits with a colour each make a background
gradient.
""", ["copper_wait", "copper_move"]),
    "copper_end": _f("Cierra la lista. Va después de la última instrucción y antes de `copper_install`.\n",
                     "Closes the list. It goes after the last instruction and before `copper_install`.\n",
                     ["copper_install"]),
    "copper_install": _f("""\
Pone la lista en marcha en la pantalla del programa (o en la de la ventana, que puede ser el Workbench: mejor una
pantalla propia). Funciona por el sistema, sin quitarle el control. Una instrucción de la lista instalada se cambia
con `copper_set`; para otra lista, `copper_create` y las instrucciones nuevas: la de antes se ve hasta este
`copper_install`.
""", """\
Starts the list on the program's screen (or on the window's, which may be the Workbench: better a screen of your
own). It goes through the system, without taking it over. An instruction of the installed list changes with
`copper_set`; for another list, `copper_create` and the new instructions: the old one shows until this
`copper_install`.
""", ["copper_free", "copper_create", "copper_set"]),
    "copper_free": _f("Quita la lista de la pantalla y libera su memoria. Al acabar el programa se quita sola.\n",
                      "Removes the list from the screen and frees its memory. It is removed on its own when the program ends.\n",
                      ["copper_install"]),
    "copper_set": _f("""\
- `i`: la instrucción, desde 0, en el orden en que se añadieron (`copper_wait`, `copper_move`, `copper_color` y
  `copper_end` cuentan una cada una). `copper_count()` antes de añadir una da su número.
- `value`: en un `copper_move` o un `copper_color`, el valor nuevo (`0xRGB` en un color); en un `copper_wait`, la
  línea nueva.

Cambia esa instrucción. Si la lista está instalada se ve enseguida: la pantalla se rehace por el sistema
(`MakeScreen` y `RethinkDisplay`, unos milisegundos), así que es para cambios de vez en cuando (un editor que manda
colores a una demo en marcha), no para cada imagen. Un número que no es de la lista no hace nada.
""", """\
- `i`: the instruction, from 0, in the order they were added (`copper_wait`, `copper_move`, `copper_color` and
  `copper_end` count one each). `copper_count()` before adding one gives its number.
- `value`: in a `copper_move` or a `copper_color`, the new value (`0xRGB` in a colour); in a `copper_wait`, the new
  line.

Changes that instruction. If the list is installed it shows at once: the screen is made again through the system
(`MakeScreen` and `RethinkDisplay`, a few milliseconds), so it is for changes now and then (an editor sending
colours to a running demo), not for every frame. A number outside the list does nothing.
""", ["copper_count", "copper_install"]),
    "copper_count": _f("Devuelve cuántas instrucciones tiene la lista: el número que tendrá la siguiente, para `copper_set`.\n",
                       "Returns how many instructions the list has: the number the next one will have, for `copper_set`.\n",
                       ["copper_set"]),
    # ------------------------------------------------------------ el haz
    "beam_line": _f("""\
Devuelve la línea que dibuja ahora el haz de vídeo: 0 arriba de la imagen, hasta 312 en PAL (262 en NTSC). Lee
`VPOSR` y `VHPOSR` hasta que salen de la misma línea: nunca medio número de una y medio de la siguiente. Para medir
cuánto de la imagen gasta una parte de una demo: la línea antes y después.
""", """\
Returns the line the video beam is drawing now: 0 at the top of the frame, up to 312 on PAL (262 on NTSC). It reads
`VPOSR` and `VHPOSR` until they come from the same line: never half the number of one and half of the next. To
measure how much of the frame a part of a demo takes: the line before and after.
""", ["beam_lines", "vblank_count"]),
    "beam_lines": _f("""\
Devuelve las líneas de una imagen de la pantalla: 313 en PAL, 263 en NTSC (las del monitor que usa graphics; si no,
las de la máquina). Con `beam_line`, la parte de la imagen que se ha gastado.
""", """\
Returns the lines of a frame of the display: 313 on PAL, 263 on NTSC (those of the monitor graphics uses; otherwise,
the machine's). With `beam_line`, the part of the frame used up.
""", ["beam_line", "video_pal"]),
    "video_pal": _f("Devuelve `true` en un Amiga PAL (50 imágenes por segundo) y `false` en uno NTSC (60).\n",
                    "Returns `true` on a PAL Amiga (50 frames a second) and `false` on an NTSC one (60).\n",
                    ["beam_lines"]),
    "vblank_count": _f("""\
Devuelve las imágenes mostradas (las interrupciones de VBlank) desde la primera llamada, que da 0: un servidor de
interrupción las cuenta, y se quita al acabar el programa. Si un bucle de una imagen tarda más, la cuenta sube 2: así
se saben las imágenes perdidas, lo que no dice un tiempo.
""", """\
Returns the frames shown (the VBlank interrupts) since the first call, which returns 0: an interrupt server counts
them, and goes away when the program ends. If a one-frame loop takes longer, the count goes up by 2: that is how
lost frames are known, which a time does not tell.
""", ["beam_line", "wait_vblank"]),
    # ------------------------------------------------------------ scroll de hardware
    "scroll_screen_open": _f("""\
- `width`, `height`: lo que se ve: 320 x 256 es PAL de baja resolución.
- `total_width`, `total_height`: el bitmap entero, más ancho (y más alto si se quiere scroll vertical); el ancho
  se redondea a múltiplos de 16.
- `depth`: la profundidad, de 1 a 8 (5 en un A500 de baja resolución; 4 deja más tiempo al blitter). De 6 a 8
  (64 a 256 colores) hace falta AGA (A1200, A4000, CD32): si el sistema no lo ha encendido (un A1200 arrancado sin
  SetPatch), Dash lo enciende; con OCS o ECS avisa y devuelve `false`.

Abre una pantalla propia con un modo del chipset (nunca el de una tarjeta gráfica), sin barra de título, que enseña
una ventana de `width` x `height` de un bitmap más grande. `scroll_set` mueve esa ventana por hardware, píxel a
píxel, sin copiar nada: es el scroll suave de los juegos. Los `gfx_*`, los BOBs y `screen_double_buffer` van como
en cualquier pantalla propia, con coordenadas del bitmap entero, y los sprites de hardware no se mueven con el
scroll. El bitmap es entrelazado: `bob_paste` pinta un BOB con una sola pasada del blitter. Devuelve `false` si no
se puede abrir (falta memoria de chip: cada búfer ocupa ancho x alto x planos / 8 bytes). Se cierra con
`screen_close`.
""", """\
- `width`, `height`: what shows: 320 x 256 is PAL low resolution.
- `total_width`, `total_height`: the whole bitmap, wider (and taller for vertical scrolling); the width is rounded
  up to a multiple of 16.
- `depth`: the depth, 1 to 8 (5 on a low resolution A500; 4 leaves the blitter more time). 6 to 8 (64 to 256
  colours) need AGA (A1200, A4000, CD32): if the system has not turned it on (an A1200 started without SetPatch),
  Dash does; on OCS or ECS it says so and returns `false`.

Opens a screen of its own with a chipset mode (never a graphics card's), with no title bar, that shows a window of
`width` x `height` on a bigger bitmap. `scroll_set` moves that window by hardware, pixel by pixel, copying nothing:
the smooth scrolling of games. The `gfx_*` functions, BOBs and `screen_double_buffer` work as on any screen of its
own, with coordinates of the whole bitmap, and hardware sprites do not move with the scroll. The bitmap is
interleaved: `bob_paste` draws a BOB with a single blitter pass. Returns `false` if it cannot be opened (no chip
memory left: each buffer takes width x height x planes / 8 bytes). `screen_close` closes it.
""", ["scroll_set", "scroll_map", "screen_double_buffer", "screen_close"]),
    "scroll_set": _f("""\
- `x`, `y`: la esquina de arriba a la izquierda de lo que se ve, dentro del bitmap; se queda dentro de él.

Mueve la ventana de una pantalla de `scroll_screen_open`. Sin doble búfer se ve en la imagen siguiente: en un bucle,
`wait_vblank` y después `scroll_set`. Con `screen_double_buffer`, se ve en el siguiente `screen_flip`, a la vez que
lo dibujado para esa posición. Dash escribe los punteros de los planos y `BPLCON1` en la lista del copper durante el
retrazado: unos microsegundos (con `ScrollVPort` eran 5 ms en un A500).
""", """\
- `x`, `y`: the top left corner of what shows, inside the bitmap; it is kept inside it.

Moves the window of a `scroll_screen_open` screen. Without double buffering it shows in the next frame: in a loop,
`wait_vblank` and then `scroll_set`. With `screen_double_buffer`, it shows at the next `screen_flip`, together with
what was drawn for that position. Dash writes the plane pointers and `BPLCON1` in the copper list during the
vertical blank: a few microseconds (with `ScrollVPort` it was 5 ms on an A500).
""", ["scroll_x", "scroll_camera", "screen_flip"]),
    "scroll_x": _f("""\
Devuelve la x de lo que se ve dentro del bitmap: la de `scroll_set`, o la que puso `scroll_camera`. Un BOB en la x
`wx` del nivel va en `wx - camara + scroll_x()` del bitmap.
""", """\
Returns the x of what shows inside the bitmap: the one of `scroll_set`, or the one `scroll_camera` set. A BOB at x
`wx` of the level goes at `wx - camera + scroll_x()` of the bitmap.
""", ["scroll_y", "scroll_camera"]),
    "scroll_y": _f("Devuelve la y de lo que se ve dentro del bitmap.\n",
                   "Returns the y of what shows inside the bitmap.\n", ["scroll_x"]),
    "scroll_map": _f("""\
- `map`: el mapa de tiles (`tilemap_create` o `tilemap_load`).
- `layer`: la capa que se pinta.
- `bob`: el BOB con los tiles: el tile n del mapa es su fotograma n - 1; sus fotogramas dan el tamaño de la celda.

Une una capa de un mapa a la pantalla de scroll: desde ahora `scroll_camera` la enseña. El bitmap guarda una franja
del nivel que da la vuelta, así que el mapa puede ser todo lo largo que se quiera: lo que sobra del ancho total
sobre el visible tiene que caber al menos una columna de tiles (`total_width` >= `width` * 2 + el tile). Los tiles se
copian tal cual, color 0 incluido; las celdas vacías quedan en color 0. Devuelve `false` sin pantalla de scroll, si
no hay ese mapa, capa o BOB o si el bitmap es estrecho. Tras cambiar el mapa entero (otro `tilemap_load`), otra vez
`scroll_map`; un `tilemap_set` se ve solo.
""", """\
- `map`: the tile map (`tilemap_create` or `tilemap_load`).
- `layer`: the layer painted.
- `bob`: the BOB with the tiles: tile n of the map is its frame n - 1; its frames give the cell size.

Ties a layer of a map to the scroll screen: from now on `scroll_camera` shows it. The bitmap keeps a strip of the
level that goes round, so the map can be as long as you like: what the total width has over the visible one must
fit at least one column of tiles (`total_width` >= `width` * 2 + the tile). Tiles are copied as they are, colour 0
included; empty cells stay colour 0. Returns `false` without a scroll screen, if there is no such map, layer or BOB,
or if the bitmap is too narrow. After changing the whole map (another `tilemap_load`), `scroll_map` again; a
`tilemap_set` shows by itself.
""", ["scroll_camera", "scroll_screen_open", "tilemap_create"]),
    "scroll_camera": _f("""\
- `x`, `y`: la esquina de lo que se ve, en píxeles del nivel; se queda dentro del mapa.

Pinta en el búfer donde se dibuja las columnas de tiles que entran (cada búfer de `screen_double_buffer` las suyas)
y pone la ventana donde toca con `scroll_set`. Moverse 2 píxeles por imagen pinta una columna cada 8 imágenes. En
cada imagen: `bob_erase` de lo que se mueve, `scroll_camera`, `bob_draw` y `screen_flip`.
""", """\
- `x`, `y`: the corner of what shows, in pixels of the level; it is kept inside the map.

Paints on the buffer being drawn the tile columns that come in (each buffer of `screen_double_buffer` its own) and
puts the window in its place with `scroll_set`. Moving 2 pixels a frame paints a column every 8 frames. Every
frame: `bob_erase` of what moves, `scroll_camera`, `bob_draw` and `screen_flip`.
""", ["scroll_map", "scroll_x", "bob_draw"]),
    "scroll_bar": _f("""\
- `bitmap`: el bitmap que se ve abajo (`bitmap_create`), tan ancho como la pantalla y con sus planos.
- `lines`: las líneas de abajo que lo enseñan; 0 lo quita.

Parte la pantalla de scroll con el copper, como los juegos de 8 y 16 bits: arriba el nivel, que se mueve, y en las
últimas `lines` líneas las primeras del bitmap, quietas (el marcador, las vidas). No hay que copiar nada en cada
imagen: se dibuja en el bitmap (`bitmap_draw_to` y los `gfx_*`) solo cuando cambia, y se ve enseguida. Vale con
`screen_double_buffer`: el marcador es el mismo para los dos búferes. El bitmap no puede liberarse mientras se ve
(`bitmap_free` quita el marcador). Devuelve `false` sin pantalla de scroll, con un bitmap que no está en memoria de
chip, más estrecho o con menos planos que la pantalla, si hay una lista de `copper_install` en la pantalla o si la
lista del copper no es la que Dash conoce.
""", """\
- `bitmap`: the bitmap shown at the bottom (`bitmap_create`), as wide as the screen and with its planes.
- `lines`: the lines at the bottom that show it; 0 takes it away.

Splits the scroll screen with the copper, as 8 and 16-bit games did: the level at the top, moving, and in the last
`lines` lines the first ones of the bitmap, still (the score, the lives). Nothing has to be copied every frame: draw
on the bitmap (`bitmap_draw_to` and the `gfx_*` functions) only when it changes, and it shows at once. It works with
`screen_double_buffer`: the panel is the same for both buffers. The bitmap cannot be freed while it shows
(`bitmap_free` takes the panel away). Returns `false` without a scroll screen, with a bitmap that is not in chip
memory, narrower or with fewer planes than the screen, if the screen has a `copper_install` list, or if the copper
list is not the one Dash knows.
""", ["scroll_screen_open", "bitmap_create", "bitmap_draw_to"]),
    "scroll_touch": _f("""\
- `x`: la primera columna de píxeles del nivel.
- `w`: cuántas.

Las columnas de tiles del mapa de `scroll_map` que caen ahí se vuelven a pintar la próxima vez que `scroll_camera`
las enseñe (en cada búfer, en su turno). Para borrar lo que se pintó encima sin guardar el fondo (partículas, una
imagen pegada con `bob_paste`) o tras cambiar celdas con `tilemap_set` de una vez.
""", """\
- `x`: the first column of pixels of the level.
- `w`: how many.

The map's tile columns (`scroll_map`) that fall there are painted again the next time `scroll_camera` shows them
(on each buffer, in its turn). To clear what was painted over them without saving the background (particles, a
picture put with `bob_paste`), or after changing cells with `tilemap_set` all at once.
""", ["scroll_camera", "tilemap_set"]),
    "scroll_back": _f("""\
- `bitmap`: el bitmap de detrás (`bitmap_create`), al menos tan grande como la pantalla, con tantos planos como la
  pantalla o uno menos; -1 lo quita.

La pantalla de scroll pasa a tener dos campos de juego (dual playfield): delante, el suyo, el que mueven
`scroll_set` y `scroll_camera`; detrás, este bitmap, con su propia ventana (`scroll_back_set`) y en franjas
(`scroll_strip`). El color 0 de los dos es el fondo. La pantalla de delante, de 3 planos como mucho (`scroll_screen_open`
con 2 o 3): sus colores son el 0 a 7; los del de detrás, el 8 a 15 (el 8, transparente). Se dibuja en él con
`bitmap_draw_to`. Va con `scroll_bar`, `screen_double_buffer` y los sprites. Devuelve `false` sin pantalla de scroll,
con un bitmap pequeño o con más planos, si la pantalla tiene más de 3 planos o una lista de `copper_install`.
""", """\
- `bitmap`: the back bitmap (`bitmap_create`), at least as big as the screen, with as many planes as the screen or
  one less; -1 takes it away.

The scroll screen gets two playfields (dual playfield): in front, its own, the one `scroll_set` and `scroll_camera`
move; behind, this bitmap, with its own window (`scroll_back_set`) and in strips (`scroll_strip`). Colour 0 of both is
the background. The front screen, 3 planes at most (`scroll_screen_open` with 2 or 3): its colours are 0 to 7; the
back one's, 8 to 15 (8 is transparent). Draw on it with `bitmap_draw_to`. It works with `scroll_bar`,
`screen_double_buffer` and the sprites. Returns `false` without a scroll screen, with a small bitmap or one with more
planes, if the screen has more than 3 planes or a `copper_install` list.
""", ["scroll_back_set", "scroll_strip", "scroll_screen_open"]),
    "scroll_back_set": _f("""\
- `x`, `y`: la esquina de la ventana del campo de detrás en su bitmap (se queda dentro).

Donde mira el campo de detrás, arriba de la pantalla (y en las franjas sin `scroll_strip`). Con
`screen_double_buffer` se ve con el siguiente `screen_flip`.
""", """\
- `x`, `y`: the corner of the back playfield's window in its bitmap (kept inside).

Where the back playfield looks, at the top of the screen (and in the strips with no `scroll_strip`). With
`screen_double_buffer` it shows with the next `screen_flip`.
""", ["scroll_back", "scroll_strip"]),
    "scroll_strip": _f("""\
- `line`: la línea de la pantalla donde empieza la franja (0 arriba).
- `x`: la columna del bitmap de detrás que se ve desde ahí; menor que 0 quita la franja.

Desde esa línea hasta la siguiente franja, el campo de detrás (sin `scroll_back`, el de la propia pantalla) enseña
su bitmap desde la columna `x`: cada franja va a su velocidad (parallax). Lo hace el copper, cambiando los punteros
de los planos y el desplazamiento fino en esa línea, así que no se copia nada. Se llama en cada imagen con la `x`
nueva: estrellas a 1/4 de la cámara, montañas a 1/2... Para que dé la vuelta, dibuja el bitmap dos veces seguido y
usa `x % ancho`. Hasta 16 franjas.
""", """\
- `line`: the screen line where the strip starts (0 at the top).
- `x`: the column of the back bitmap shown from there; less than 0 takes the strip away.

From that line down to the next strip, the back playfield (with no `scroll_back`, the screen's own) shows its bitmap
from column `x`: each strip at its own speed (parallax). The copper does it, changing the plane pointers and the
fine scroll on that line, so nothing is copied. Call it every frame with the new `x`: stars at 1/4 of the camera,
mountains at 1/2... To wrap around, draw the bitmap twice side by side and use `x % width`. Up to 16 strips.
""", ["scroll_back", "scroll_back_set", "scroll_strip_at", "scroll_raster"]),
    "scroll_strip_at": _f("""\
- `line`: la línea de la pantalla donde empieza la franja (0 arriba).
- `x`: la columna del bitmap que se ve desde ahí; menor que 0 quita la franja.
- `y`: la fila del bitmap que se ve en esa línea; menor que 0, las filas de la ventana, como `scroll_strip`.

Como `scroll_strip`, y además la franja puede enseñar otra parte del bitmap en vertical. Así se hace un fondo lejano
en una pantalla de un solo campo (por ejemplo de 8 planos, que no admite `scroll_back`): se dibuja una vez en unas
filas del bitmap que no se ven (debajo del nivel) y una franja las enseña a su velocidad. Otra franja más abajo, con
`scroll_strip`, vuelve al nivel a la velocidad de la cámara. Lo hace el copper, sin copiar nada.
""", """\
- `line`: the screen line where the strip starts (0 at the top).
- `x`: the bitmap column shown from there; less than 0 takes the strip away.
- `y`: the bitmap row shown at that line; less than 0, the window's rows, as `scroll_strip`.

As `scroll_strip`, and the strip can also show another part of the bitmap vertically. That makes a far background on
a screen with one playfield (one of 8 planes, say, which cannot have `scroll_back`): draw it once on rows of the
bitmap that do not show (under the level) and a strip shows them at its own speed. Another strip further down, with
`scroll_strip`, goes back to the level at the camera's speed. The copper does it, copying nothing.
""", ["scroll_strip", "scroll_camera", "scroll_screen_open"]),
    "scroll_raster": _f("""\
- `line`: la línea de la pantalla de scroll desde la que cambia.
- `index`: el color, de 0 a 31 (hasta 255 en AGA).
- `rgb`: el color nuevo, `0xRRGGBB` (exacto en AGA; en OCS y ECS, 4 bits por componente); menor que 0 quita el
  cambio.

El copper cambia ese color desde esa línea hacia abajo, en cada imagen: un degradado de cielo (el color 0 cada pocas
líneas), agua de otro tono, más colores que los de la paleta. Se queda hasta que se quita; llamarla otra vez con la
misma línea y color cambia el valor. En el marcador de `scroll_bar` vuelven los colores de la paleta. Hasta 64.
""", """\
- `line`: the line of the scroll screen it changes from.
- `index`: the colour, 0 to 31 (up to 255 on AGA).
- `rgb`: the new colour, `0xRRGGBB` (exact on AGA; on OCS and ECS, 4 bits a component); less than 0 takes the change
  away.

The copper changes that colour from that line down, every frame: a sky gradient (colour 0 every few lines), water of
another hue, more colours than the palette has. It stays until taken away; calling it again with the same line and
colour changes the value. On the panel of `scroll_bar` the palette's colours come back. Up to 64.
""", ["scroll_raster_clear", "scroll_flash", "copper_color"]),
    "scroll_raster_clear": _f("Quita todos los cambios de color de `scroll_raster`.\n",
                              "Takes away all the colour changes of `scroll_raster`.\n", ["scroll_raster"]),
    "scroll_flash": _f("""\
- `rgb`: el color del destello, `0xRRGGBB` (blanco: `0xFFFFFF`).
- `level`: cuánto, de 0 (nada) a 255 (todo de ese color).

Todos los colores de la pantalla de scroll (también los de `scroll_raster` y los de los sprites) van ese tanto hacia
`rgb`, con el copper, hasta que se cambie: para un destello que se apaga, bájalo en cada imagen (220, 180, 140...) y
acaba con 0.
""", """\
- `rgb`: the flash's colour, `0xRRGGBB` (white: `0xFFFFFF`).
- `level`: how much, 0 (nothing) to 255 (all of that colour).

All the colours of the scroll screen (also those of `scroll_raster` and the sprites') go that far towards `rgb`, with
the copper, until changed: for a flash that fades, lower it every frame (220, 180, 140...) and end with 0.
""", ["scroll_raster", "scroll_shake"]),
    "scroll_shake": _f("""\
- `dx`: píxeles a los lados, de -8 a 8.
- `dy`: líneas arriba o abajo, de -16 a 16.

Mueve lo que se ve de la pantalla de scroll (los dos campos y los sprites de `sprite_put`) sin volver a dibujar nada:
para que tiemble con una explosión, otros valores pequeños en cada imagen y 0, 0 al acabar. Lo que entra por arriba o
por abajo es del color 0; el marcador de `scroll_bar` no se mueve. `scroll_camera` pinta también las columnas que
enseña el temblor.
""", """\
- `dx`: pixels sideways, -8 to 8.
- `dy`: lines up or down, -16 to 16.

Moves what shows of the scroll screen (both playfields and the sprites of `sprite_put`) without drawing anything
again: to shake it with an explosion, other small values every frame and 0, 0 at the end. What comes in at the top
or the bottom is colour 0; the panel of `scroll_bar` does not move. `scroll_camera` also paints the columns the shake
shows.
""", ["scroll_flash", "scroll_camera"]),
    # ------------------------------------------------------------ bitmaps
    "bitmap_create": _f(_B_ES + """\
- `width`, `height`: el tamaño en píxeles.
- `depth`: la profundidad, de 1 a 8. Con 0, la de la pantalla donde se dibuja y en su formato, también el de una
  tarjeta gráfica: para preparar algo sin que se vea (imágenes, iconos y colores RGB incluidos) y copiarlo a la
  ventana de una vez, sin parpadeo.

Crea un bitmap vacío (todo color 0) fuera de pantalla; el que hubiera en ese número se libera. Devuelve `false` con
medidas fuera de rango o sin memoria.
""", _B_EN + """\
- `width`, `height`: the size in pixels.
- `depth`: the depth, 1 to 8. With 0, that of the screen being drawn on and in its format, a graphics card's too:
  to prepare something out of sight (pictures, icons and RGB colours included) and copy it to the window at once,
  without flicker.

Creates an empty bitmap (all colour 0) off screen; any bitmap at that number is freed. Returns `false` with sizes
out of range or without memory.
""", ["bitmap_draw_to", "bitmap_blit"]),
    "bitmap_load": _f(_B_ES + """\
- `filename`: una imagen IFF ILBM, comprimida o no.

La carga en el bitmap. En una pantalla propia, la paleta pasa a ser la de la imagen; el Workbench se queda con la
suya. Devuelve `false` si no se puede leer o no es un ILBM.
""", _B_EN + """\
- `filename`: an IFF ILBM picture, compressed or not.

Loads it into the bitmap. On a screen of your own, the palette becomes the picture's; the Workbench keeps its own.
Returns `false` if it cannot be read or is not an ILBM.
""", ["bitmap_blit", "bob_load_colors", "image_load"]),
    "bitmap_save": _f(_B_ES + """\
- `filename`: el fichero.

Lo guarda como IFF ILBM sin comprimir, con la paleta de la pantalla del programa o de la ventana. Devuelve `false`
si no se puede escribir, o si el bitmap es de más de 8 planos (uno de `bitmap_create` con profundidad 0 en una
tarjeta gráfica).
""", _B_EN + """\
- `filename`: the file.

Saves it as an uncompressed IFF ILBM, with the palette of the program's screen or the window's. Returns `false` if
it cannot be written, or if the bitmap has more than 8 planes (one from `bitmap_create` with depth 0 on a graphics
card).
""", ["bitmap_load"]),
    "bitmap_free": _f(_B_ES + "\nLibera el bitmap. Si se estaba dibujando en él, se vuelve a dibujar en la pantalla.\n",
                      _B_EN + "\nFrees the bitmap. If drawing was going to it, drawing goes back to the screen.\n",
                      ["bitmap_create"]),
    "bitmap_blit": _f("""\
- `src_id`: el bitmap de origen.
- `sx`, `sy`: la esquina de la parte que se copia, dentro del bitmap.
- `w`, `h`: su tamaño.
- `dx`, `dy`: dónde va en el destino de los `gfx_*`.

Copia esa parte del bitmap tal cual, color 0 incluido. Es la forma rápida de poner un fondo o una pantalla
preparada. Lo que se sale del bitmap o del destino no se copia. En una pantalla sin ventana (también la de scroll) o
en otro bitmap, Dash programa el blitter él mismo: una sola pasada para todos los planos si los dos bitmaps son
entrelazados.
""", """\
- `src_id`: the source bitmap.
- `sx`, `sy`: the corner of the part to copy, inside the bitmap.
- `w`, `h`: its size.
- `dx`, `dy`: where it goes on the `gfx_*` target.

Copies that part of the bitmap as it is, colour 0 included. It is the fast way to put up a background or a prepared
screen. What falls out of the bitmap or the destination is not copied. On a screen with no window (the scroll one
too) or another bitmap, Dash programs the blitter itself: a single pass for all the planes if both bitmaps are
interleaved.
""", ["bitmap_blit_mask", "bob_paste"]),
    "bitmap_blit_mask": _f("""\
- `src_id`: el bitmap de origen.
- `mask_id`: un bitmap del mismo ancho que dice dónde se copia: los píxeles con el primer plano a 1 (color impar).
- `sx`, `sy`, `w`, `h`, `dx`, `dy`: como en `bitmap_blit`.

Copia solo donde la máscara lo dice; lo demás deja ver lo que había. Si los anchos no coinciden, no hace nada. Un
BOB hace su máscara solo: para imágenes con color 0 transparente es más cómodo `bob_paste`.
""", """\
- `src_id`: the source bitmap.
- `mask_id`: a bitmap of the same width that says where to copy: pixels with the first plane set (odd colour).
- `sx`, `sy`, `w`, `h`, `dx`, `dy`: as in `bitmap_blit`.

Copies only where the mask says; elsewhere what was there shows. If the widths do not match, it does nothing. A BOB
makes its own mask: for pictures with colour 0 transparent, `bob_paste` is easier.
""", ["bitmap_blit", "bob_paste"]),
    "blit_line": _f("""\
- `x1`, `y1`, `x2`, `y2`: los dos extremos.
- `color`: el color (de la paleta).

Una línea de un píxel con el blitter que programa Dash, una pasada por plano, sin pasar por el sistema: rápida en la
pantalla de scroll, en una pantalla sin ventana o en un bitmap (`bitmap_draw_to`). Lo que se sale se corta. En una
ventana, la del sistema.
""", """\
- `x1`, `y1`, `x2`, `y2`: the two ends.
- `color`: the colour (of the palette).

A one-pixel line with the blitter Dash programs, one pass a plane, not through the system: fast on the scroll screen,
on a screen with no window or on a bitmap (`bitmap_draw_to`). What goes out is cut. On a window, the system's.
""", ["blit_rect", "blit_beam", "gfx_line"]),
    "blit_rect": _f("""\
- `x`, `y`: la esquina de arriba a la izquierda.
- `w`, `h`: el ancho y el alto.
- `color`: el color; 0 borra.

Un rectángulo relleno con el blitter que programa Dash: una pasada por plano, sin leer ninguna imagen. Para un láser
recto, una barra o borrar lo que se pintó en la imagen de antes. Lo que se sale se corta.
""", """\
- `x`, `y`: the top left corner.
- `w`, `h`: the width and height.
- `color`: the colour; 0 clears.

A filled rectangle with the blitter Dash programs: one pass a plane, reading no picture. For a straight laser, a bar,
or clearing what was painted the frame before. What goes out is cut.
""", ["blit_beam", "gfx_rect"]),
    "blit_beam": _f("""\
- `x1`, `y1`, `x2`, `y2`: de dónde a dónde va el rayo (su línea de en medio).
- `width`: el grueso, en píxeles; 1, una línea.
- `color`: el color; 0 borra.

Una línea gruesa: un rayo láser de recreativa. Recto (a lo ancho o a lo alto) es un rectángulo; inclinado, un
paralelogramo que rellena el blitter con su relleno de áreas, a trozos para no rellenar más de lo que ocupa. Lo que
se sale se corta. Para borrarlo, el mismo con color 0.
""", """\
- `x1`, `y1`, `x2`, `y2`: where the beam goes from and to (its middle line).
- `width`: the thickness, in pixels; 1, a line.
- `color`: the colour; 0 clears.

A thick line: an arcade laser beam. Straight (across or down) it is a rectangle; slanted, a parallelogram the blitter
fills with its area fill, in pieces so as not to fill more than it takes. What goes out is cut. To clear it, the same
with colour 0.
""", ["blit_rect", "blit_line"]),
    "bitmap_draw_to": _f(_B_ES + """\
Desde ahora los `gfx_*` dibujan en ese bitmap (o BOB) en vez de en la pantalla, hasta `bitmap_draw_screen`. Las
coordenadas cuentan desde su esquina. Lo que se sale del bitmap se recorta, como en una ventana.
""", _B_EN + """\
From now on the `gfx_*` functions draw on that bitmap (or BOB) instead of the screen, until `bitmap_draw_screen`.
Coordinates count from its corner. What falls out of the bitmap is cut, as in a window.
""", ["bitmap_draw_screen", "bob_create"]),
    "bitmap_draw_screen": _f("""\
Los `gfx_*` vuelven a dibujar donde dibujaban antes del `bitmap_draw_to`: la ventana o la pantalla.
""", """\
The `gfx_*` functions go back to drawing where they drew before `bitmap_draw_to`: the window or the screen.
""", ["bitmap_draw_to"]),
}
