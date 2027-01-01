"""MUI (MUI_FUNCTIONS): aplicación, ventanas, grupos, objetos, valores, listas, eventos y menús. La zona de dibujo y
lo demás, en mui_lienzo.py."""

GROUPS = {
    "MUI_FUNCTIONS": {
        "es": """\
Interfaces con MUI: ventanas que se colocan solas, se adaptan a la fuente y al tamaño, y que el usuario configura
desde las preferencias de MUI. Funciona con MUI 3.8 o MUI 5, en un 68020 o mejor.

**Cómo se construye.** Los objetos de MUI son números que se guardan en variables. La ventana se describe de
arriba abajo, como un árbol, con una pila de grupos:

1. `mui_app_begin(título, base)`: la aplicación. Devuelve 0 si no hay MUI: el programa tiene que decirlo y acabar.
2. `win = mui_window_begin(título, id)` ... `mui_window_end()`: una ventana. Dentro, grupos
   (`mui_vgroup_begin`, `mui_hgroup_begin`, `mui_columns_begin`, `mui_frame_begin`... hasta su `mui_group_end`) y
   objetos (`mui_button`, `mui_string`, `mui_list`...). Cada objeto entra en el grupo abierto.
3. Los eventos: `mui_on_press(boton, 1)`, `mui_on_change(casilla, 2)`... dan un número a cada cosa que interesa.
   Los números son del programa, mayores que 0.
4. `mui_window_open(win)` y el bucle: `ev = mui_wait_event()` espera y devuelve el número del evento, o -1 para
   salir (el botón de cerrar de la primera ventana, por defecto).
5. `mui_app_end()` al acabar (si no, se hace solo).

**Valores.** `mui_get_value` y `mui_set_value` leen y cambian el valor de un objeto (la casilla, el deslizador, la
opción, la línea elegida...); `mui_get_text` y `mui_set_text`, su texto.

**El editor visual.** Las ventanas se pueden dibujar con el editor de Forja o de la extensión de VS Code, que
guarda un `.dashui`; el programa lo usa con `import "ventana.dashui"` (ver `docs/MUI_EDITOR.md`). El diseño de la
API está en `docs/MUI_DISEÑO.md`.
""",
        "en": """\
Interfaces with MUI: windows that lay themselves out, adapt to the font and the size, and that the user sets up
from the MUI preferences. It works with MUI 3.8 or MUI 5, on a 68020 or better.

**How it is built.** MUI objects are numbers kept in variables. The window is described top down, as a tree, with
a stack of groups:

1. `mui_app_begin(title, base)`: the application. Returns 0 if there is no MUI: the program has to say so and end.
2. `win = mui_window_begin(title, id)` ... `mui_window_end()`: a window. Inside, groups (`mui_vgroup_begin`,
   `mui_hgroup_begin`, `mui_columns_begin`, `mui_frame_begin`... up to their `mui_group_end`) and objects
   (`mui_button`, `mui_string`, `mui_list`...). Each object goes into the open group.
3. Events: `mui_on_press(button, 1)`, `mui_on_change(checkbox, 2)`... give a number to each thing of interest. The
   numbers are the program's, greater than 0.
4. `mui_window_open(win)` and the loop: `ev = mui_wait_event()` waits and returns the event's number, or -1 to quit
   (the close button of the first window, by default).
5. `mui_app_end()` at the end (otherwise it happens on its own).

**Values.** `mui_get_value` and `mui_set_value` read and change an object's value (the checkbox, the slider, the
option, the chosen line...); `mui_get_text` and `mui_set_text`, its text.

**The visual editor.** Windows can be drawn with the editor in Forja or in the VS Code extension, which saves a
`.dashui`; the program uses it with `import "window.dashui"` (see `docs/MUI_EDITOR.md`). The API's design is in
`docs/MUI_DISEÑO.md`.
""",
        "example": ["tests/test_doc_mui.dash", "tests/test_doc_mui_lienzo.dash"],
        "function_examples": ["tests/test_doc_mui_boton.dash", "tests/test_doc_mui_formulario.dash",
                              "tests/test_doc_mui_lista.dash"],
    },
}


def _f(es, en, see=()):
    return {"es": es, "en": en, "see": list(see)}


FUNCS = {
    # ------------------------------------------------------------ aplicación
    "mui_app_begin": _f("""\
- `title`: el nombre de la aplicación, el que enseña MUI en sus preferencias y en Exchange.
- `base`: el nombre de su puerto ARexx, en mayúsculas (`"MIPROG"`); el puerto es `base` más `.1`.

Abre la `muimaster.library` y crea la aplicación. Va antes de todo lo demás de MUI. Devuelve 0 si no hay MUI o la
CPU es un 68000: el programa tiene que avisar y acabar.
""", """\
- `title`: the application's name, the one MUI shows in its preferences and in Exchange.
- `base`: the name of its ARexx port, in capitals (`"MYPROG"`); the port is `base` plus `.1`.

Opens `muimaster.library` and creates the application. It goes before anything else of MUI. Returns 0 if there is
no MUI or the CPU is a 68000: the program has to warn and end.
""", ["mui_app_end", "mui_window_begin"]),
    "mui_app_end": _f("""\
Deshace la aplicación con todas sus ventanas y objetos y cierra MUI. Si el programa no la llama, se hace sola al
acabar. Después ningún objeto de MUI sirve.
""", """\
Disposes of the application with all its windows and objects and closes MUI. If the program does not call it, it
happens on its own at the end. Afterwards no MUI object is valid.
""", ["mui_app_begin"]),
    "mui_app_rexx": _f("""\
- `app`: la aplicación (lo que devolvió `mui_app_begin`).
- `func`: una función `f(orden: String) -> String`.

Cada orden ARexx que llegue al puerto de la aplicación y que MUI no conteste solo (QUIT, SHOW, HIDE, INFO...)
llama a `func` con la línea entera. Lo que devuelve es el RESULT. Corre mientras `mui_wait_event` espera.
""", """\
- `app`: the application (what `mui_app_begin` returned).
- `func`: a function `f(command: String) -> String`.

Every ARexx command reaching the application's port that MUI does not answer itself (QUIT, SHOW, HIDE, INFO...)
calls `func` with the whole line. What it returns is the RESULT. It runs while `mui_wait_event` waits.
""", ["mui_rexx_fail"]),
    "mui_rexx_fail": _f("""\
- `rc`: el código: 5 aviso, 10 error, 20 fallo.

Dentro de la función de `mui_app_rexx`, hace que la orden acabe con ese RC. Con un RC no hay RESULT.
""", """\
- `rc`: the code: 5 warning, 10 error, 20 failure.

Inside the `mui_app_rexx` function, makes the command end with that RC. With an RC there is no RESULT.
""", ["mui_app_rexx"]),
    "mui_app_field_colors": _f("""\
- `r`, `g`, `b`: el fondo de los campos sin el cursor (0 a 255).
- `active_r`, `active_g`, `active_b`: el fondo del campo con el cursor.
- `cursor_r`, `cursor_g`, `cursor_b`: el color del cursor.

Los colores de todos los campos de texto de la aplicación (`mui_string`, `mui_text_editor`, `mui_combo`) en las
ventanas que se abran después. El texto sigue negro: elige fondos claros, o grises en los que se lea.
""", """\
- `r`, `g`, `b`: the background of fields without the cursor (0 to 255).
- `active_r`, `active_g`, `active_b`: the background of the field with the cursor.
- `cursor_r`, `cursor_g`, `cursor_b`: the cursor's colour.

The colours of every text field in the application (`mui_string`, `mui_text_editor`, `mui_combo`) in windows opened
afterwards. The text stays black: pick light backgrounds, or greys it can be read on.
""", ["mui_set_background"]),
    "mui_app_iconify": _f("""\
- `on`: `true` para iconificar, `false` para volver.

Con `true`, MUI cierra todas las ventanas de la aplicación y deja su icono en el Workbench (el de `mui_app_icon`, o el
de MUI). Con doble clic en el icono vuelven a abrirse, como estaban, sin que el programa haga nada. Con `false` vuelven
desde el programa. Es lo mismo que las órdenes HIDE y SHOW de MUI por ARexx. Mientras, el programa sigue: los
eventos y los temporizadores llegan igual.

```dash
if ev == ID_ICONIFICAR      # un menú "Iconificar" con Amiga-I
    mui_app_iconify(true)
end
```
""", """\
- `on`: `true` to iconify, `false` to come back.

With `true`, MUI closes every window of the application and leaves its icon on the Workbench (the one of
`mui_app_icon`, or MUI's). A double click on the icon opens them again, as they were, with nothing for the program to
do. With `false` they come back from the program. It is the same as MUI's HIDE and SHOW ARexx commands. Meanwhile the
program goes on: events and timers still arrive.

```dash
if ev == ID_ICONIFY      # an "Iconify" menu item with Amiga-I
    mui_app_iconify(true)
end
```
""", ["mui_app_iconified", "mui_app_icon"]),
    "mui_app_iconified": _f("""\
`true` mientras la aplicación está iconificada: sus ventanas cerradas y su icono en el Workbench. Las ventanas siguen
contando como abiertas para MUI (vuelven al salir del icono).
""", """\
`true` while the application is iconified: its windows closed and its icon on the Workbench. For MUI the windows
still count as open (they come back on leaving the icon).
""", ["mui_app_iconify"]),
    "mui_app_icon": _f("""\
- `path`: la ruta del icono sin ".info", como `"PROGDIR:Programa"`.

El icono que deja en el Workbench la aplicación iconificada (si no, el de MUI: `ENV:Sys/def_MUI` o el suyo). Se lee
con icon.library y dura lo que la aplicación. `false` si no se puede leer (y queda el de antes), o mientras está
iconificada.
""", """\
- `path`: the icon's path without ".info", like `"PROGDIR:Program"`.

The icon the iconified application leaves on the Workbench (otherwise MUI's: `ENV:Sys/def_MUI` or its own). It is read
with icon.library and lasts as long as the application. `false` if it cannot be read (the previous one stays), or
while it is iconified.
""", ["mui_app_iconify"]),
    # ------------------------------------------------------------ ventanas
    "mui_window_begin": _f("""\
- `title`: el título.
- `id`: de 1 a 255 para que MUI recuerde su tamaño y su sitio de una vez a otra (cada ventana el suyo); 0 =
  ninguno.

Empieza a describir una ventana con un grupo vertical dentro: lo que se cree hasta `mui_window_end` va en ella.
Devuelve la ventana, para `mui_window_open` y las demás.
""", """\
- `title`: the title.
- `id`: 1 to 255 so MUI remembers its size and place from one run to the next (each window its own); 0 = none.

Starts describing a window with a vertical group inside: what is created up to `mui_window_end` goes in it.
Returns the window, for `mui_window_open` and the rest.
""", ["mui_window_end", "mui_window_open"]),
    "mui_window_end": _f("""\
Acaba la ventana empezada con `mui_window_begin` y la añade a la aplicación. Los grupos abiertos dentro tienen que
estar cerrados con su `mui_group_end`. La ventana no se ve hasta `mui_window_open`.
""", """\
Ends the window started with `mui_window_begin` and adds it to the application. The groups opened inside must be
closed with their `mui_group_end`. The window does not show until `mui_window_open`.
""", ["mui_window_begin"]),
    "mui_window_open": _f("""\
- `win`: la ventana.

La abre y la hace la activa. Devuelve 0 si no pudo: no cabe en la pantalla o falta memoria.
""", """\
- `win`: the window.

Opens it and makes it the active one. Returns 0 if it could not: it does not fit on the screen or memory is short.
""", ["mui_window_close", "mui_window_open_back"]),
    "mui_window_open_back": _f("""\
- `win`: la ventana.

La abre sin hacerla la activa: el teclado se queda donde estaba. Devuelve 0 si no pudo.
""", """\
- `win`: the window.

Opens it without making it the active one: the keyboard stays where it was. Returns 0 if it could not.
""", ["mui_window_open"]),
    "mui_window_close": _f("""\
- `win`: la ventana.

La cierra. Sigue existiendo con todos sus objetos y valores: `mui_window_open` la vuelve a abrir igual.
""", """\
- `win`: the window.

Closes it. It still exists with all its objects and values: `mui_window_open` opens it again as it was.
""", ["mui_window_open", "mui_window_dispose"]),
    "mui_window_modal": _f("""\
- `win`: la ventana que será modal.

Va antes de `mui_window_open(win)`. Al abrirse `win`, las demás ventanas abiertas de la aplicación se duermen:
enseñan el puntero de ocupado y no atienden al ratón ni al teclado. Al cerrarse `win` (con `mui_window_close`, su
botón de cerrar o `mui_window_dispose`), se despiertan. Vale para cada vez que se abra. Se pueden anidar: una modal
abierta sobre otra duerme también la primera, y al cerrarse no despierta a nadie antes de tiempo. Una ventana que
se abre con la modal ya abierta no se duerme. (Lo pidió David Martínez.)

```dash
dlg = mui_window_begin("Opciones", 0)
    ok = mui_button("_Aceptar")
    mui_on_press(ok, 10)
mui_window_end()
mui_window_modal(dlg)
mui_window_open(dlg)
```
""", """\
- `win`: the window that will be modal.

Goes before `mui_window_open(win)`. When `win` opens, the application's other open windows sleep: they show the
busy pointer and ignore the mouse and the keyboard. When `win` closes (with `mui_window_close`, its close gadget or
`mui_window_dispose`), they wake up. It holds for every time it opens. They nest: a modal opened over another one
puts the first one to sleep too, and when it closes it wakes nobody too early. A window opened while the modal is
already open does not sleep. (Requested by David Martínez.)

```dash
dlg = mui_window_begin("Options", 0)
    ok = mui_button("_OK")
    mui_on_press(ok, 10)
mui_window_end()
mui_window_modal(dlg)
mui_window_open(dlg)
```
""", ["mui_window_open", "mui_window_close"]),
    "mui_window_dispose": _f("""\
- `win`: la ventana.

La cierra, la quita de la aplicación y la libera con todos sus objetos, que ya no se pueden usar. Para ventanas que
se hacen una y otra vez, como una vista previa. Con 0 o una ventana que ya no está, no hace nada.
""", """\
- `win`: the window.

Closes it, removes it from the application and frees it with all its objects, which can no longer be used. For
windows made over and over, like a preview. With 0 or a window that is gone, it does nothing.
""", ["mui_window_close"]),
    "mui_window_activate": _f("""\
- `win`: la ventana.

La pone delante y la hace la activa. Si está cerrada, la abre.
""", """\
- `win`: the window.

Brings it to the front and makes it the active one. If it is closed, it opens it.
""", ["mui_window_active"]),
    "mui_window_active": _f("""\
- `win`: la ventana.

Devuelve 1 si es la ventana activa, si no 0. Sirve cuando varias ventanas de un `.dashui` dan el mismo número de
evento.
""", """\
- `win`: the window.

Returns 1 if it is the active window, otherwise 0. Useful when several windows from a `.dashui` give the same event
number.
""", ["mui_window_activate"]),
    "mui_window_move": _f("""\
- `win`: una ventana abierta.
- `dx`, `dy`: cuántos píxeles se mueve.

Desplaza la ventana. Las de un `.dashui` se abren todas en el mismo sitio: así no quedan una encima de otra.
""", """\
- `win`: an open window.
- `dx`, `dy`: how many pixels it moves.

Shifts the window. Those of a `.dashui` all open in the same place: this keeps them from piling up.
""", ["mui_window_size"]),
    "mui_window_size": _f("""\
- `win`: la ventana, antes de abrirla.
- `width_pct`, `height_pct`: su tamaño en tanto por ciento de la pantalla visible.

La ventana se abre de ese tamaño y centrada. Si tiene un `id`, lo que MUI recuerde manda las veces siguientes.
""", """\
- `win`: the window, before opening it.
- `width_pct`, `height_pct`: its size as a percentage of the visible screen.

The window opens at that size and centred. If it has an `id`, what MUI remembers rules on later runs.
""", ["mui_window_fullscreen", "mui_window_begin"]),
    "mui_window_fullscreen": _f("""\
- `win`: la ventana, antes de abrirla.

Ocupa toda la pantalla, sin bordes, barra de título ni gadgets, y se abre activa.
""", """\
- `win`: the window, before opening it.

It takes the whole screen, without borders, title bar or gadgets, and opens active.
""", ["mui_window_own_screen"]),
    "mui_window_screen": _f("""\
- `win`: la ventana, antes de abrirla.
- `name`: el nombre de una pantalla pública: la de `screen_clone_wb` u otra.

La ventana se abre, normal, en esa pantalla. Devuelve `false` si esa pantalla no existe.
""", """\
- `win`: the window, before opening it.
- `name`: the name of a public screen: the `screen_clone_wb` one or another.

The window opens, normally, on that screen. Returns `false` if that screen does not exist.
""", ["screen_clone_wb", "mui_window_own_screen"]),
    "mui_window_own_screen": _f("""\
- `win`: la ventana, antes de abrirla.

La ventana ocupa toda una pantalla propia, igual que la pública. Devuelve `false` si no pudo; entonces se abre en
la pública.
""", """\
- `win`: the window, before opening it.

The window fills a screen of its own, like the public one. Returns `false` if it could not; then it opens on the
public screen.
""", ["mui_window_fullscreen"]),
    "mui_request": _f("""\
- `window`: la ventana sobre la que sale; 0 = sobre la aplicación.
- `title`: el título.
- `text`: la pregunta; admite los códigos de texto de MUI.
- `buttons`: los botones separados por `|`, con `_` para su tecla: `"_Guardar|_Descartar|_Cancelar"`.

Pregunta y espera; mientras, las ventanas de la aplicación no responden. Devuelve el botón elegido: 1, 2...
desde la izquierda, y 0 el último (también con Esc).
""", """\
- `window`: the window it shows over; 0 = over the application.
- `title`: the title.
- `text`: the question; it takes MUI's text codes.
- `buttons`: the buttons separated by `|`, with `_` for their key: `"_Save|_Discard|_Cancel"`.

Asks and waits; meanwhile the application's windows do not respond. Returns the chosen button: 1, 2... from the
left, and 0 the last one (also with Esc).
""", ["mui_request_text", "mui_window_begin"]),
    "mui_request_text": _f("""\
- `window`: la ventana sobre la que sale; 0 = sobre la aplicación.
- `title`: el título.
- `text`: lo que se pide; admite los códigos de texto de MUI.
- `initial`: lo que trae el campo al abrirse.
- `buttons`: aceptar y cancelar, separados por `|`, con `_` para su tecla: `"_Renombrar|_Cancelar"`. Con `""`,
  `"_Ok|_Cancel"`.

Pide una línea de texto y espera; mientras, las demás ventanas de la aplicación no responden. Return en el campo
acepta como el primer botón; Esc y el botón de cerrar cancelan como el último. Devuelve lo escrito, o `""` si se
cancela (también si se acepta con el campo vacío).
""", """\
- `window`: the window it shows over; 0 = over the application.
- `title`: the title.
- `text`: what is asked; it takes MUI's text codes.
- `initial`: what the field holds when it opens.
- `buttons`: accept and cancel, separated by `|`, with `_` for their key: `"_Rename|_Cancel"`. With `""`,
  `"_Ok|_Cancel"`.

Asks for a line of text and waits; meanwhile the application's other windows do not respond. Return in the field
accepts like the first button; Esc and the close gadget cancel like the last one. Returns what was written, or `""`
when cancelled (also when accepted with the field empty).
""", ["mui_request", "mui_string"]),
    # ------------------------------------------------------------ grupos
    "mui_vgroup_begin": _f("""\
Empieza un grupo que pone sus objetos uno debajo de otro, dentro del grupo abierto. Se acaba con `mui_group_end`.
Devuelve el grupo, para `mui_set_visible`, `mui_weight` o `mui_set_background`.
""", """\
Starts a group that places its objects one under the other, inside the open group. It ends with `mui_group_end`.
Returns the group, for `mui_set_visible`, `mui_weight` or `mui_set_background`.
""", ["mui_hgroup_begin", "mui_group_end"]),
    "mui_hgroup_begin": _f("""\
Empieza un grupo que pone sus objetos uno al lado de otro. Se acaba con `mui_group_end`. Devuelve el grupo.
""", """\
Starts a group that places its objects side by side. It ends with `mui_group_end`. Returns the group.
""", ["mui_vgroup_begin", "mui_group_end"]),
    "mui_group_end": _f("""\
Acaba el último grupo abierto (de cualquier clase: `mui_vgroup_begin`, `mui_frame_begin`, `mui_register_begin`...).
Los siguientes objetos van otra vez en el grupo de fuera.
""", """\
Ends the last open group (of any kind: `mui_vgroup_begin`, `mui_frame_begin`, `mui_register_begin`...). The next
objects go into the outer group again.
""", ["mui_vgroup_begin"]),
    "mui_frame_begin": _f("""\
- `title`: el título del marco; `""` = sin título.
- `horizontal`: `true` pone los objetos uno al lado de otro; `false`, uno debajo de otro.

Empieza un grupo con un marco alrededor. Se acaba con `mui_group_end`.
""", """\
- `title`: the frame's title; `""` = no title.
- `horizontal`: `true` places the objects side by side; `false`, one under the other.

Starts a group with a frame around it. It ends with `mui_group_end`.
""", ["mui_group_end"]),
    "mui_columns_begin": _f("""\
- `columns`: cuántas columnas.

Empieza un grupo en rejilla: los objetos llenan las filas de izquierda a derecha. Con 2 columnas, una etiqueta y
su campo por fila, sale un formulario con todo alineado. Se acaba con `mui_group_end`.
""", """\
- `columns`: how many columns.

Starts a grid group: the objects fill the rows left to right. With 2 columns, a label and its field per row, you
get a form with everything aligned. It ends with `mui_group_end`.
""", ["mui_label", "mui_group_end"]),
    "mui_register_begin": _f("""\
- `titles`: los títulos de las pestañas separados por `|`: `"General|Avanzado"`.

Empieza un grupo de pestañas: cada hijo directo (normalmente un grupo) es una página. `mui_get_value` dice la
página que se ve, desde 0, y `mui_set_value` cambia de página. Se acaba con `mui_group_end`.
""", """\
- `titles`: the tab titles separated by `|`: `"General|Advanced"`.

Starts a tab group: each direct child (usually a group) is a page. `mui_get_value` says which page shows, from 0,
and `mui_set_value` changes page. It ends with `mui_group_end`.
""", ["mui_group_end", "mui_on_change"]),
    "mui_scroll_begin": _f("""\
Empieza una zona con barras de desplazamiento, para un contenido más grande que la ventana. Se acaba con
`mui_group_end`.
""", """\
Starts an area with scroll bars, for contents bigger than the window. It ends with `mui_group_end`.
""", ["mui_group_end"]),
    "mui_space": _f("""\
Un espacio vacío que se estira y ocupa lo que sobra. Entre dos botones de un grupo horizontal, los separa a los
extremos.
""", """\
An empty space that stretches and takes up what is left. Between two buttons of a horizontal group, it pushes them
to the ends.
""", ["mui_weight"]),
    "mui_balance": _f("""\
Una barra entre dos objetos que el usuario arrastra para repartir el sitio entre ellos (una lista y un texto, por
ejemplo).
""", """\
A bar between two objects that the user drags to share the space between them (a list and a text, for instance).
""", ["mui_weight"]),
    "mui_weight": _f("""\
- `obj`: el objeto.
- `weight`: su peso; 100 por defecto.

Qué parte del espacio libre se lleva el objeto frente a sus vecinos: con 200 crece el doble que uno de 100.
""", """\
- `obj`: the object.
- `weight`: its weight; 100 by default.

How much of the free space the object takes compared with its neighbours: at 200 it grows twice as much as one at
100.
""", ["mui_space", "mui_balance"]),
    # ------------------------------------------------------------ objetos
    "mui_text": _f("""\
- `text`: el texto. Admite los códigos de MUI: `"\\33c"` centrado, `"\\33r"` a la derecha, `"\\33b"` negrita.

Un texto que no se edita. `mui_set_text` lo cambia.
""", """\
- `text`: the text. It takes MUI's codes: `"\\33c"` centred, `"\\33r"` right aligned, `"\\33b"` bold.

A text that is not edited. `mui_set_text` changes it.
""", ["mui_label", "mui_set_text"]),
    "mui_label": _f("""\
- `text`: el texto.

La etiqueta de una fila de un formulario: alineada a la derecha, para ir delante de su campo en un
`mui_columns_begin(2)`.
""", """\
- `text`: the text.

The label of a form row: right aligned, to go in front of its field in a `mui_columns_begin(2)`.
""", ["mui_columns_begin", "mui_text"]),
    "mui_button": _f("""\
- `label`: el texto; una `_` delante de una letra la hace su tecla.

Un botón. Al pulsarlo, el evento de `mui_on_press`.
""", """\
- `label`: the text; a `_` before a letter makes it its key.

A button. Pressing it fires the `mui_on_press` event.
""", ["mui_on_press", "mui_image_button"]),
    "mui_string": _f("""\
- `initial`: el texto con el que empieza.
- `maxlen`: cuántas letras caben como mucho.

Un campo de texto de una línea. `mui_get_text` lo lee; `mui_on_ack` avisa al pulsar Return y `mui_on_change` con
cada cambio. Ctrl o Amiga con V pegan donde está el cursor; con MUI 3.8, que no lo hace, lo pone Dash, y además C
copia todo el texto y X lo corta (lo contaron Alex Agauser y Ferrán García).
""", """\
- `initial`: the starting text.
- `maxlen`: the most letters it holds.

A one-line text field. `mui_get_text` reads it; `mui_on_ack` fires on Return and `mui_on_change` on every change.
Ctrl or Amiga with V paste at the cursor; with MUI 3.8, which does not, Dash adds it, and C also copies the whole
text and X cuts it (reported by Alex Agauser and Ferrán García).
""", ["mui_get_text", "mui_on_ack", "mui_text_editor"]),
    "mui_text_editor": _f("""\
- `lines`: cuántas líneas de alto; `0` = tan alto como deje la ventana, que crece con ella.

Un campo de texto de varias líneas, con su barra. Return empieza otra línea. `mui_get_text` y `mui_set_text` lo
leen y lo cambian entero; `mui_on_ack` avisa con Amiga+Return. Sin la clase Textinput (un MUI 3.8 sin más), es un
campo de una línea, como `mui_string`: se lee y se cambia igual y `mui_on_ack` avisa con Return.
""", """\
- `lines`: how many lines high; `0` = as high as the window lets it, growing with it.

A multi-line text field, with its scroll bar. Return starts a new line. `mui_get_text` and `mui_set_text` read and
change all of it; `mui_on_ack` fires on Amiga+Return. Without the Textinput class (a bare MUI 3.8), it is a one-line
field, like `mui_string`: it is read and changed the same way and `mui_on_ack` fires on Return.
""", ["mui_string"]),
    "mui_checkbox": _f("""\
- `checked`: si empieza marcada.

Una casilla. `mui_get_value` da 1 marcada y 0 sin marcar; `mui_on_change` avisa al cambiar.
""", """\
- `checked`: whether it starts ticked.

A checkbox. `mui_get_value` gives 1 ticked and 0 unticked; `mui_on_change` fires when it changes.
""", ["mui_get_value", "mui_on_change"]),
    "mui_cycle": _f("""\
- `options`: las opciones separadas por `|`: `"Baja|Media|Alta"`.

Un gadget que pasa a la siguiente opción con cada clic. `mui_get_value` da la elegida, desde 0.
""", """\
- `options`: the options separated by `|`: `"Low|Medium|High"`.

A gadget that moves to the next option with each click. `mui_get_value` gives the chosen one, from 0.
""", ["mui_get_value", "mui_register_begin"]),
    "mui_slider": _f("""\
- `min`, `max`: los extremos.
- `value`: el valor con el que empieza.

Un deslizador horizontal. `mui_get_value` da su valor; `mui_on_change` avisa mientras se mueve.
""", """\
- `min`, `max`: the ends.
- `value`: the starting value.

A horizontal slider. `mui_get_value` gives its value; `mui_on_change` fires while it moves.
""", ["mui_gauge", "mui_get_value"]),
    "mui_gauge": _f("""\
- `max`: el valor de la barra llena.

Una barra de progreso, vacía al principio. `mui_set_value(barra, n)` la llena hasta `n`.
""", """\
- `max`: the value of the full bar.

A progress bar, empty at the start. `mui_set_value(bar, n)` fills it up to `n`.
""", ["mui_set_value"]),
    "mui_get_value": _f("""\
- `obj`: el objeto.

Devuelve su valor: casilla 1 o 0; la opción de un ciclo o la pestaña, desde 0; el nivel de un deslizador o de una
barra; la línea elegida de una lista (-1 ninguna); la marca de una opción de menú; la posición de una barra de
desplazamiento. 0 en un objeto sin valor.
""", """\
- `obj`: the object.

Returns its value: checkbox 1 or 0; a cycle's option or the tab, from 0; a slider's or a gauge's level; a list's
chosen line (-1 none); a menu item's check mark; a scroll bar's position. 0 on an object without a value.
""", ["mui_set_value", "mui_get_text"]),
    "mui_set_value": _f("""\
- `obj`: el objeto.
- `value`: el valor nuevo, como en `mui_get_value`.

Cambia el valor. Lanza el evento de `mui_on_change` como si lo hubiera hecho el usuario.
""", """\
- `obj`: the object.
- `value`: the new value, as in `mui_get_value`.

Changes the value. It fires the `mui_on_change` event as if the user had done it.
""", ["mui_get_value", "mui_on_change"]),
    "mui_get_text": _f("""\
- `obj`: un campo de texto, un texto, un botón o una ventana.

Devuelve su texto (en una ventana, el título).
""", """\
- `obj`: a text field, a text, a button or a window.

Returns its text (for a window, the title).
""", ["mui_set_text", "mui_get_value"]),
    "mui_set_text": _f("""\
- `obj`: un campo de texto, un texto, un botón, una opción de menú, una imagen o una ventana.
- `text`: el texto nuevo (en una imagen, el fichero).

Cambia su texto; en una ventana, el título.
""", """\
- `obj`: a text field, a text, a button, a menu item, a picture or a window.
- `text`: the new text (for a picture, the file).

Changes its text; for a window, the title.
""", ["mui_get_text"]),
    "mui_active_object": _f("""\
- `win`: la ventana.

Devuelve el objeto de la ventana que tiene el teclado, como el campo de texto donde se está escribiendo, o 0 si no
hay ninguno. En un desplegable con texto (`mui_combo`) devuelve el desplegable. Sirve para que una opción de menú
haga algo en el campo activo, como pegar donde está el cursor (lo contaron Alex Agauser y Ferrán García, en
Tachyon).
""", """\
- `win`: the window.

Returns the object of the window that has the keyboard, such as the text field being typed in, or 0 if there is
none. For a drop-down with text (`mui_combo`) it returns the drop-down. It lets a menu item act on the active field,
like pasting where the cursor is (reported by Alex Agauser and Ferrán García, in Tachyon).
""", ["mui_set_active", "mui_string_pos", "mui_window_active"]),
    "mui_string_pos": _f("""\
- `obj`: un campo de texto o un desplegable con texto.

Devuelve dónde está el cursor: 0 delante del primer carácter y el largo del texto si está al final. Con otro objeto
devuelve 0.
""", """\
- `obj`: a text field or a drop-down with text.

Returns where the cursor is: 0 before the first character and the length of the text if it is at the end. With any
other object it returns 0.
""", ["mui_set_string_pos", "mui_active_object", "mui_get_text"]),
    "mui_set_string_pos": _f("""\
- `obj`: un campo de texto o un desplegable con texto.
- `pos`: la posición, como en `mui_string_pos`. Un número mayor que el largo lo deja al final y uno negativo, al
  principio.

Pone el cursor ahí. `mui_set_text` lo deja al final del texto nuevo, así que para pegar en medio va después.
""", """\
- `obj`: a text field or a drop-down with text.
- `pos`: the position, as in `mui_string_pos`. A number larger than the length puts it at the end and a negative
  one at the start.

Puts the cursor there. `mui_set_text` leaves it at the end of the new text, so to paste in the middle it goes after.
""", ["mui_string_pos", "mui_set_text"]),
    "mui_string_edit": _f("""\
- `obj`: un campo de texto o un desplegable con texto.
- `what`: 0 cortar, 1 copiar, 2 pegar, 3 marcarlo todo.

Hace en el campo lo mismo que sus teclas, con lo que el usuario tiene marcado: es para las opciones de un menú, como el de
`mui_set_context_menu`. Si el campo no era el activo, lo hace activo. Devuelve si se ha podido: `false` con MUI 3.8, que no
marca texto, con la ventana cerrada, con otro objeto o si no había nada que copiar o pegar. Con MUI 3.8 se puede copiar
el campo entero con `mui_get_text` y `clip_write_text`.

Sin nada marcado, copia o corta el texto entero.

En el Amiga, al volver ya está hecho. En Linux y Windows se hace en la siguiente espera de eventos, y devuelve `true` si el
campo lo va a recibir. En DashOS todavía da `false`.
""", """\
- `obj`: a text field or a drop-down with text.
- `what`: 0 cut, 1 copy, 2 paste, 3 mark it all.

Does in the field what its keys do, on what the user has marked: it is for the items of a menu, like that of
`mui_set_context_menu`. If the field was not the active one, it becomes it. Returns whether it could: `false` with MUI 3.8,
which marks no text, with the window closed, with another object, or with nothing to copy or paste. With MUI 3.8 the whole
field can be copied with `mui_get_text` and `clip_write_text`.

With nothing marked, it copies or cuts the whole text.

On the Amiga it is done when it returns. On Linux and Windows it is done in the next wait for events, and it returns `true`
if the field is going to get it. On DashOS it gives `false` yet.
""", ["mui_set_context_menu", "mui_string_pos", "mui_get_text", "clip_write_text"]),
    "mui_set_enabled": _f("""\
- `obj`: un objeto, una opción de menú o un menú entero.
- `enabled`: `false` lo desactiva (en gris, no responde); `true` lo vuelve a activar.
""", """\
- `obj`: an object, a menu item or a whole menu.
- `enabled`: `false` disables it (greyed out, no response); `true` enables it again.
""", ["mui_set_visible"]),
    "mui_set_visible": _f("""\
- `obj`: el objeto o el grupo.
- `visible`: `false` lo oculta, `true` lo enseña.

La ventana se recoloca para dar o quitar su sitio.
""", """\
- `obj`: the object or the group.
- `visible`: `false` hides it, `true` shows it.

The window lays itself out again to give or take its space.
""", ["mui_set_enabled"]),
    "mui_set_background": _f("""\
- `obj`: un grupo, un texto, una etiqueta, un botón, una lista o una ventana.
- `r`, `g`, `b`: el color, de 0 a 255.

Un fondo de ese color. Los objetos de dentro lo toman si no tienen el suyo.
""", """\
- `obj`: a group, a text, a label, a button, a list or a window.
- `r`, `g`, `b`: the colour, from 0 to 255.

A background in that colour. The objects inside take it if they have none of their own.
""", ["mui_set_text_pen"]),
    "mui_set_text_pen": _f("""\
- `obj`: un texto, una etiqueta o un botón.
- `r`, `g`, `b`: el color, de 0 a 255.

El color de su texto; se mantiene tras un `mui_set_text`.
""", """\
- `obj`: a text, a label or a button.
- `r`, `g`, `b`: the colour, from 0 to 255.

The colour of its text; it stays after a `mui_set_text`.
""", ["mui_set_background"]),
    "mui_help": _f("""\
- `obj`: el objeto.
- `text`: la ayuda.

Una burbuja con el texto, que sale cuando el puntero se para un momento sobre el objeto.
""", """\
- `obj`: the object.
- `text`: the help.

A bubble with the text, shown when the pointer rests a moment over the object.
""", []),
    "mui_set_active": _f("""\
- `win`: la ventana.
- `obj`: un objeto de ella, normalmente un campo de texto.

Lo hace el objeto activo: el cursor va a ese campo y se puede escribir sin hacer clic. Con un desplegable con texto
(`mui_combo`), a su campo.
""", """\
- `win`: the window.
- `obj`: one of its objects, usually a text field.

Makes it the active object: the cursor goes to that field and you can type without clicking. For a drop-down with
text (`mui_combo`), to its field.
""", ["mui_string", "mui_active_object"]),
    "mui_width": _f("""\
- `obj`: el objeto.

Devuelve su ancho en la pantalla en píxeles; 0 antes de abrirse su ventana.
""", """\
- `obj`: the object.

Returns its on-screen width in pixels; 0 before its window opens.
""", ["mui_height"]),
    "mui_height": _f("""\
- `obj`: el objeto.

Devuelve su alto en la pantalla en píxeles; 0 antes de abrirse su ventana.
""", """\
- `obj`: the object.

Returns its on-screen height in pixels; 0 before its window opens.
""", ["mui_width"]),
    # ------------------------------------------------------------ listas
    "mui_list": _f("""\
Una lista de textos con su barra de desplazamiento. Su valor (`mui_get_value`) es la línea elegida, desde 0, o -1
si no hay ninguna; `mui_on_change` avisa al elegir y `mui_on_double` con un doble clic.
""", """\
A list of texts with its scroll bar. Its value (`mui_get_value`) is the chosen line, from 0, or -1 if there is none;
`mui_on_change` fires on a choice and `mui_on_double` on a double click.
""", ["mui_list_add", "mui_on_double", "mui_list_no_hbar"]),
    "mui_list_no_hbar": _f("""\
Como `mui_list`, pero sin la barra horizontal que MUI 5 pone abajo cuando una línea no cabe a lo ancho. Se elige al
crear la lista: después MUI no deja cambiarlo. Los MUI anteriores no tienen esa barra. En Linux y Windows es igual que
`mui_list`.
""", """\
As `mui_list`, but without the horizontal scroll bar MUI 5 puts at the bottom when a line does not fit across. It is
chosen when the list is made: MUI does not let it change afterwards. Older MUI versions have no such bar. On Linux and
Windows it is the same as `mui_list`.
""", ["mui_list"]),
    "mui_list_add": _f("""\
- `list`: la lista (o un `mui_combo`).
- `text`: la línea; la lista guarda su copia.

Añade la línea al final.
""", """\
- `list`: the list (or a `mui_combo`).
- `text`: the line; the list keeps its own copy.

Adds the line at the end.
""", ["mui_list_add_lines", "mui_list_insert", "mui_list_quiet"]),
    "mui_list_add_lines": _f("""\
- `list`: la lista (o un `mui_combo`).
- `text`: las líneas, separadas por saltos de línea (`\\n`; un `\\r` delante también vale). Un salto al final no
  añade una línea vacía.

Añade todas al final de una vez: la lista se redibuja una sola vez, no una por línea. Para cientos de líneas (la
salida de una orden, un fichero), mucho más rápido que `mui_list_add` una a una: 300 líneas con la ventana abierta
en un A1200 emulado, 10,6 s una a una y 0,6 s así. Una lista que el programa dejó en silencio (`mui_list_quiet`)
sigue en silencio.

""", """\
- `list`: the list (or a `mui_combo`).
- `text`: the lines, separated by line breaks (`\\n`; a `\\r` before it is fine too). A break at the end adds no
  empty line.

Adds them all at the end at once: the list is redrawn once, not once per line. For hundreds of lines (a command's
output, a file), much faster than `mui_list_add` one by one: 300 lines with the window open on an emulated A1200,
10.6 s one by one and 0.6 s this way. A list the program left quiet (`mui_list_quiet`) stays quiet.

""", ["mui_list_add", "mui_list_quiet"]),
    "mui_list_stripes": _f("""\
- `list`: la lista (o un `mui_combo`).
- `on`: `true` para filas de colores alternos, `false` para quitarlas.

Los dos colores son los que el usuario eligió en las preferencias de MUI. Con un MUI anterior al 5 no hace nada.
""", """\
- `list`: the list (or a `mui_combo`).
- `on`: `true` for rows in alternate colours, `false` to remove them.

The two colours are the ones the user chose in the MUI prefs. With a MUI older than 5 it does nothing.
""", ["mui_list", "mui_list_quiet"]),
    "mui_list_insert": _f("""\
- `list`: la lista.
- `pos`: dónde, desde 0; las de después bajan.
- `text`: la línea.
""", """\
- `list`: the list.
- `pos`: where, from 0; the following ones move down.
- `text`: the line.
""", ["mui_list_add"]),
    "mui_list_remove": _f("""\
- `list`: la lista.
- `pos`: la línea que se quita, desde 0.
""", """\
- `list`: the list.
- `pos`: the line to remove, from 0.
""", ["mui_list_clear"]),
    "mui_list_clear": _f("- `list`: la lista.\n\nQuita todas las líneas.\n",
                         "- `list`: the list.\n\nRemoves every line.\n", ["mui_list_remove"]),
    "mui_list_count": _f("- `list`: la lista.\n\nDevuelve cuántas líneas tiene.\n",
                         "- `list`: the list.\n\nReturns how many lines it has.\n", ["mui_list_get"]),
    "mui_list_get": _f("""\
- `list`: la lista.
- `pos`: la línea, desde 0.

Devuelve su texto; `""` si no existe esa línea.
""", """\
- `list`: the list.
- `pos`: the line, from 0.

Returns its text; `""` if there is no such line.
""", ["mui_list_count", "mui_get_value"]),
    "mui_list_quiet": _f("""\
- `list`: la lista.
- `quiet`: `true` deja de redibujarla; `false` la redibuja con todo lo nuevo.

Para añadir muchas líneas de golpe sin que se vea cada una.
""", """\
- `list`: the list.
- `quiet`: `true` stops redrawing it; `false` redraws it with everything new.

To add many lines at once without each one being drawn.
""", ["mui_list_add", "mui_list_add_lines"]),
    # ------------------------------------------------------------ eventos
    "mui_on_press": _f("""\
- `obj`: un botón (o un botón con imagen).
- `id`: el número de evento, mayor que 0.

Desde ahora, al pulsar el botón `mui_wait_event` devuelve `id`.
""", """\
- `obj`: a button (or a picture button).
- `id`: the event number, greater than 0.

From now on, pressing the button makes `mui_wait_event` return `id`.
""", ["mui_wait_event", "mui_press"]),
    "mui_on_change": _f("""\
- `obj`: el objeto.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando cambia su valor o su texto: una casilla, un ciclo, un deslizador, la línea de
una lista, la pestaña, un campo de texto.
""", """\
- `obj`: the object.
- `id`: the event number.

`mui_wait_event` returns `id` when its value or text changes: a checkbox, a cycle, a slider, a list's line, the
tab, a text field.
""", ["mui_get_value", "mui_on_ack"]),
    "mui_on_ack": _f("""\
- `obj`: un campo de texto, un `mui_text_editor` o un `mui_combo`.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` al pulsar Return en el campo (Amiga+Return en el de varias líneas; en un combo,
también al elegir una línea).
""", """\
- `obj`: a text field, a `mui_text_editor` or a `mui_combo`.
- `id`: the event number.

`mui_wait_event` returns `id` when Return is pressed in the field (Amiga+Return in the multi-line one; in a combo,
also on choosing a line).
""", ["mui_on_change", "mui_string"]),
    "mui_on_double": _f("""\
- `list`: la lista.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` con un doble clic en una línea; `mui_get_value` dice cuál.
""", """\
- `list`: the list.
- `id`: the event number.

`mui_wait_event` returns `id` on a double click on a line; `mui_get_value` says which.
""", ["mui_list"]),
    "mui_on_close": _f("""\
- `win`: la ventana.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` al pulsar el botón de cerrar de esa ventana; la ventana no se cierra sola. Sin
llamarla, cerrar la primera ventana devuelve -1 (salir) y las demás se cierran sin dar evento.
""", """\
- `win`: the window.
- `id`: the event number.

`mui_wait_event` returns `id` when that window's close button is pressed; the window does not close by itself.
Without calling it, closing the first window returns -1 (quit) and the others just close, with no event.
""", ["mui_window_close", "mui_wait_event"]),
    "mui_on_activate": _f("""\
- `win`: la ventana.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando la ventana pasa a ser la activa: un clic en ella, al abrirla o con
`mui_window_activate`. Sirve para poner al día lo que enseña cuando el usuario vuelve a ella, sin mirarlo con un
temporizador.
""", """\
- `win`: the window.
- `id`: the event number.

`mui_wait_event` returns `id` when the window becomes the active one: a click on it, opening it or
`mui_window_activate`. Useful to bring what it shows up to date when the user comes back to it, without checking
with a timer.
""", ["mui_on_deactivate", "mui_window_active", "mui_window_activate"]),
    "mui_on_deactivate": _f("""\
- `win`: la ventana.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando la ventana deja de ser la activa: con un clic en otra ventana o al cerrarla.
Cada cambio da un solo evento.
""", """\
- `win`: the window.
- `id`: the event number.

`mui_wait_event` returns `id` when the window stops being the active one: with a click on another window or when
it is closed. Each change gives one event.
""", ["mui_on_activate", "mui_window_active"]),
    "mui_on_drop": _f("""\
- `obj`: el objeto, o una ventana (en cualquier sitio de ella).
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando se sueltan iconos del Workbench sobre el objeto. `app_drop` da sus rutas.
""", """\
- `obj`: the object, or a window (anywhere on it).
- `id`: the event number.

`mui_wait_event` returns `id` when Workbench icons are dropped on the object. `app_drop` gives their paths.
""", ["app_drop"]),
    "mui_press": _f("""\
- `obj`: un botón.

Lanza su evento de `mui_on_press` como si se hubiera pulsado. Para atajos propios y para las pruebas.
""", """\
- `obj`: a button.

Fires its `mui_on_press` event as if it had been pressed. For shortcuts of your own and for tests.
""", ["mui_on_press"]),
    "mui_wait_event": _f("""\
Espera, sin gastar CPU, hasta el siguiente evento y devuelve su número; -1 para salir (el botón de cerrar de la
primera ventana sin `mui_on_close`, la orden ARexx QUIT, Exchange). Va en el bucle principal:
`while ev != -1`.
""", """\
Waits, using no CPU, for the next event and returns its number; -1 to quit (the first window's close button without
`mui_on_close`, the ARexx QUIT command, Exchange). It goes in the main loop: `while ev != -1`.
""", ["mui_poll_event", "mui_wait_event_signals", "mui_timer"]),
    "mui_poll_event": _f("""\
Como `mui_wait_event` sin esperar: devuelve 0 si no hay evento. Para un bucle que hace otras cosas a la vez; si
solo espera, `mui_wait_event` o `mui_timer` gastan menos.
""", """\
Like `mui_wait_event` without waiting: returns 0 if there is no event. For a loop that does other things at the same
time; if it only waits, `mui_wait_event` or `mui_timer` use less.
""", ["mui_wait_event"]),
    "mui_wait_event_signals": _f("""\
- `mask`: las señales que también despiertan: `net_signal()` (red), `task_signal()` (tareas),
  `file_notify_signal()` (ficheros vigilados), sumadas con `|`.

Como `mui_wait_event`, pero devuelve 0 cuando llega una de esas señales; `mui_signals()` dice cuáles.
""", """\
- `mask`: the signals that also wake it: `net_signal()` (network), `task_signal()` (tasks), `file_notify_signal()`
  (watched files), joined with `|`.

Like `mui_wait_event`, but returns 0 when one of those signals arrives; `mui_signals()` says which.
""", ["mui_signals", "mui_wait_event"]),
    "mui_signals": _f("""\
Devuelve las señales de la máscara que despertaron al último `mui_wait_event_signals`: se mira con `&`.
""", """\
Returns the mask signals that woke the last `mui_wait_event_signals`: check them with `&`.
""", ["mui_wait_event_signals"]),
    "mui_timer": _f("""\
- `ms`: dentro de cuántos milisegundos; 0 anula el que hubiera.
- `id`: el número de evento.

`mui_wait_event` devolverá `id` una vez pasado ese tiempo. Para que se repita, se vuelve a llamar al recibirlo.
""", """\
- `ms`: in how many milliseconds; 0 cancels any pending one.
- `id`: the event number.

`mui_wait_event` will return `id` once that time has passed. To repeat it, call it again when it arrives.
""", ["mui_wait_event", "mui_post_event"]),
    "mui_post_event": _f("""\
- `id`: el número de evento, mayor que 0.

`mui_wait_event` devolverá `id` después de los eventos que ya esperaban (MUI los guarda en orden), sin esperar a
nada. Para avisarse de algo desde otra parte del programa (una orden ARexx que pide salir) sin gastar el único
`mui_timer`.
""", """\
- `id`: the event number, greater than 0.

`mui_wait_event` will return `id` after the events already waiting (MUI keeps them in order), without waiting for
anything. To tell yourself about something from another part of the program (an ARexx command asking to quit)
without using up the only `mui_timer`.
""", ["mui_wait_event", "mui_timer"]),
    # ------------------------------------------------------------ menús
    "mui_menu_begin": _f("""\
- `title`: el título del menú en la barra.

Empieza un menú de la ventana que se está describiendo (entre `mui_window_begin` y `mui_window_end`). Sus opciones
van hasta `mui_menu_end`.
""", """\
- `title`: the menu's title on the bar.

Starts a menu of the window being described (between `mui_window_begin` and `mui_window_end`). Its items go up to
`mui_menu_end`.
""", ["mui_menu_item", "mui_menu_end"]),
    "mui_menu_item": _f("""\
- `title`: el texto de la opción.
- `key`: la letra del atajo con Amiga (`"S"` = Amiga+S); `""` ninguna.
- `id`: el número de evento que da al elegirla.

Una opción del menú abierto. Devuelve la opción, para `mui_set_enabled` o `mui_set_text`.
""", """\
- `title`: the item's text.
- `key`: the shortcut letter with Amiga (`"S"` = Amiga+S); `""` none.
- `id`: the event number it gives when chosen.

An item of the open menu. Returns the item, for `mui_set_enabled` or `mui_set_text`.
""", ["mui_menu_check", "mui_menu_separator"]),
    "mui_menu_check": _f("""\
- `title`, `key`, `id`: como en `mui_menu_item`.
- `checked`: si empieza marcada.

Una opción con marca: elegirla cambia la marca y da `id`. `mui_get_value` y `mui_set_value` leen y ponen la marca.
""", """\
- `title`, `key`, `id`: as in `mui_menu_item`.
- `checked`: whether it starts checked.

An item with a check mark: choosing it toggles the mark and gives `id`. `mui_get_value` and `mui_set_value` read
and set the mark.
""", ["mui_menu_item", "mui_menu_radio"]),
    "mui_menu_radio": _f("""\
- `title`, `key`, `id`: como en `mui_menu_item`.
- `checked`: si empieza marcada.

Una opción de un grupo: las opciones seguidas, sin nada entre medias (ni una raya), son un grupo de hasta 16. Elegir
una la marca, desmarca las otras y da `id`. `mui_get_value` dice si está marcada; `mui_set_value(opcion, 1)` la marca
y desmarca las de su grupo. En el Amiga es la exclusión de Intuition (`MUIA_Menuitem_Exclude`); en DashOS, las
opciones de su menú.
""", """\
- `title`, `key`, `id`: as in `mui_menu_item`.
- `checked`: whether it starts checked.

An option of a group: the options one after another, with nothing between them (not even a bar), are a group of up
to 16. Choosing one checks it, unchecks the others and gives `id`. `mui_get_value` says whether it is checked;
`mui_set_value(option, 1)` checks it and unchecks the rest of its group. On the Amiga it is Intuition's mutual
exclusion (`MUIA_Menuitem_Exclude`); on DashOS, the options of its menu.
""", ["mui_menu_check", "mui_menu_item"]),
    "mui_menu_separator": _f("Una raya entre opciones del menú. Devuelve la raya: `mui_menu_remove` la quita.\n",
                             "A line between menu items. Returns the line: `mui_menu_remove` takes it away.\n",
                             ["mui_menu_item", "mui_menu_remove"]),
    "mui_submenu_begin": _f("""\
- `title`: el texto de la opción que abre el submenú.

Empieza un submenú dentro del menú abierto; sus opciones van hasta `mui_submenu_end`. Un solo nivel.
""", """\
- `title`: the text of the item that opens the submenu.

Starts a submenu inside the open menu; its items go up to `mui_submenu_end`. One level only.
""", ["mui_submenu_end"]),
    "mui_submenu_end": _f("Acaba el submenú.\n", "Ends the submenu.\n", ["mui_submenu_begin"]),
    "mui_menu_end": _f("Acaba el menú abierto, o el menú contextual (también los de `mui_menu_add` y `mui_menu_extend`).\n",
                       "Ends the open menu, or the context menu (also those of `mui_menu_add` and `mui_menu_extend`).\n",
                       ["mui_menu_begin", "mui_context_menu_begin", "mui_menu_add"]),
    "mui_menu_add": _f("""\
- `win`: la ventana, ya hecha (abierta o no).
- `title`: el título del menú.

Empieza un menú nuevo al final de la barra de menús de la ventana; sus opciones como en `mui_menu_begin`, hasta
`mui_menu_end`. Sirve para menús que aparecen con el programa en marcha (el menú de una extensión). Devuelve el menú,
para `mui_menu_extend` o `mui_menu_remove`.

Con la ventana abierta, MUI 4 y 5 cambian los menús sin más; MUI 3.8 hace los menús al abrir la ventana, y Dash la
cierra y la vuelve a abrir en `mui_menu_end`.
""", """\
- `win`: the window, already made (open or not).
- `title`: the menu's title.

Starts a new menu at the end of the window's menu bar; its items as in `mui_menu_begin`, up to `mui_menu_end`. For
menus that appear while the program runs (an extension's menu). Returns the menu, for `mui_menu_extend` or
`mui_menu_remove`.

With the window open, MUI 4 and 5 just change the menus; MUI 3.8 makes its menus when the window opens, and Dash
closes it and opens it again at `mui_menu_end`.
""", ["mui_menu_extend", "mui_menu_remove", "mui_menu_item"]),
    "mui_menu_extend": _f("""\
- `menu`: un menú (de `mui_menu_begin`, `mui_menu_add` o `mui_context_menu_begin`) o un submenú (de
  `mui_submenu_begin`).

Lo abre otra vez para añadir opciones al final, como al hacerlo, hasta `mui_menu_end`. También con la ventana abierta.
Dentro de un submenú no se puede empezar otro.
""", """\
- `menu`: a menu (from `mui_menu_begin`, `mui_menu_add` or `mui_context_menu_begin`) or a submenu (from
  `mui_submenu_begin`).

Opens it again to add items at its end, as when it was made, up to `mui_menu_end`. Also with the window open. A
submenu cannot be started inside a submenu.
""", ["mui_menu_add", "mui_menu_remove"]),
    "mui_menu_remove": _f("""\
- `obj`: una opción, un submenú o un menú entero.

Lo quita de su ventana (con sus opciones) y lo libera: su número deja de valer. También con la ventana abierta. Si
ya no está, no hace nada.
""", """\
- `obj`: an item, a submenu or a whole menu.

Takes it away from its window (with its items) and frees it: its number is no longer valid. Also with the window
open. If it is gone already, it does nothing.
""", ["mui_menu_add", "mui_menu_extend"]),
    "mui_context_menu_begin": _f("""\
- `title`: el título del menú.

Empieza un menú contextual, en cualquier sitio del programa; sus opciones como en un menú, hasta `mui_menu_end`.
Devuelve el menú, para `mui_set_context_menu`.
""", """\
- `title`: the menu's title.

Starts a context menu, anywhere in the program; its items as in a menu, up to `mui_menu_end`. Returns the menu, for
`mui_set_context_menu`.
""", ["mui_set_context_menu", "mui_menu_item"]),
    "mui_set_context_menu": _f("""\
- `object`: el objeto.
- `menu`: el menú de `mui_context_menu_begin`; 0 = ninguno.

El botón derecho sobre el objeto abre ese menú, y sus opciones dan sus eventos. En una zona de dibujo,
`mui_canvas_mouse_x` y `_y` dicen dónde se pulsó. Ponlo con el objeto ya en su ventana, tras `mui_window_end`.

El programa sigue con el menú abierto: le llegan el temporizador, las señales y lo demás. Con el botón derecho mantenido se
elige al soltar; si se suelta sin mover, el menú se queda abierto. Esc o un clic fuera lo cierran. En el Amiga, un menú de
más de 40 opciones, o que no cabe en la pantalla, lo abre MUI, y ese sí para el programa hasta que se cierra.

En el Amiga, el evento de la opción puede llegar antes de que la ventana vuelva a estar activa. Con varias ventanas,
no mires entonces `mui_window_active`: recuerda la última con `mui_on_activate`.

En Linux y Windows el menú sale dentro de la ventana. Si no cabe entero, la rueda y las flechas lo desplazan. En DashOS
todavía no se abre.
""", """\
- `object`: the object.
- `menu`: the menu from `mui_context_menu_begin`; 0 = none.

The right button over the object opens that menu, and its items give their events. On a drawing area,
`mui_canvas_mouse_x` and `_y` say where it was pressed. Set it once the object is in its window, after `mui_window_end`.

The program goes on while the menu is open: the timer, the signals and the rest reach it. Holding the right button, letting go
picks; letting go without moving leaves the menu open. Esc or a click outside close it. On the Amiga a menu of more than 40
items, or one that does not fit on the screen, is opened by MUI, and that one does stop the program until it closes.

On the Amiga the item's event may come before the window is active again. With several windows, do not look at
`mui_window_active` then: remember the last one with `mui_on_activate`.

On Linux and Windows the menu opens inside the window. If it does not fit, the wheel and the arrow keys scroll it. On
DashOS it does not open yet.
""", ["mui_context_menu_begin"]),
}
