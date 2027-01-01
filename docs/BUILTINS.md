*[English](BUILTINS.en.md) | Castellano*

# Funciones built-in

> Generado por `tools/gen_builtins_doc.py` desde `compiler/amiga_builtins.py`. No editar a mano.

Las marcadas **sin implementar** están declaradas pero no tienen código C:
usarlas da el error `Builtin 'x' is declared but not implemented yet`.

Total: 1164 funciones, 1164 implementadas, 0 sin implementar.

<a id="indice"></a>

**Índice** de los grupos. En cada función explicada, su nombre lleva a la tabla de su grupo y el enlace "índice", aquí.

- **[Datos y búferes](#tema_datos_y_buferes)**
  - [Buffers](#buffer_functions) (13 funciones)
  - [Comparar y buscar en un búfer](#bufsearch_functions) (3 funciones)
  - [Compresión (zlib)](#zlib_functions) (23 funciones)
  - [JSON leído en C (para lib/json.dash)](#json_functions) (6 funciones)
- **[Entrada](#tema_entrada)**
  - [Entrada (teclado, ratón, joystick)](#input_functions) (40 funciones)
  - [Simular teclado y ratón](#siminput_functions) (10 funciones)
- **[Ficheros](#tema_ficheros)**
  - [Ficheros (DOS)](#dos_functions) (43 funciones)
  - [Handlers de DOS (sistemas de archivos)](#handler_functions) (19 funciones)
- **[Gráficos](#tema_graficos)**
  - [3D con MiniGL](#gl_functions) (48 funciones)
  - [Fuentes TrueType, WOFF y WOFF2](#ttf_functions) (4 funciones)
  - [Fuentes y colores](#font_functions) (10 funciones)
  - [Gráficos avanzados](#graphics_advanced) (113 funciones)
  - [Gráficos básicos](#graphics_basic) (31 funciones)
  - [RTG (CyberGraphX / Picasso96)](#rtg_functions) (21 funciones)
  - [Transparencia y degradados](#blend_functions) (3 funciones)
- **[Imágenes](#tema_imagenes)**
  - [Imágenes (datatypes)](#image_functions) (8 funciones)
  - [Imágenes decodificadas por el programa (sin datatypes)](#imgdec_functions) (11 funciones)
  - [Imágenes RGB desde un buffer (vídeo)](#rgb_functions) (3 funciones)
- **[Interfaz](#tema_interfaz)**
  - [GadTools](#gadtools_functions) (19 funciones)
  - [Gestor de ventanas (las de todos los programas)](#wm_functions) (39 funciones)
  - [Intuition](#intuition_expanded) (61 funciones)
  - [Menús](#menu_functions) (10 funciones)
  - [MUI](#mui_functions) (128 funciones)
  - [ReAction](#reaction_functions) (80 funciones)
  - [Requesters ASL](#asl_functions) (5 funciones)
  - [Ventanas de otros programas (pruebas)](#otherwin_functions) (12 funciones)
- **[Números](#tema_numeros)**
  - [Double y texto](#double_functions) (2 funciones)
  - [Matemáticas de Double](#math_functions) (20 funciones)
- **[Red](#tema_red)**
  - [Red (TCP)](#net_functions) (26 funciones)
  - [Red en una tarea aparte](#netbg_functions) (14 funciones)
  - [TLS (AmiSSL)](#tls_functions) (15 funciones)
- **[Sistema](#tema_sistema)**
  - [Argumentos](#args_functions) (5 funciones)
  - [DashOS (solo con ./dash --dashos)](#dashos_functions) (32 funciones)
  - [Depurador (el programa depurado, con dash --debug)](#debugger_functions) (32 funciones)
  - [Sistema y memoria](#system_functions) (32 funciones)
  - [Sistema y programa](#sysprog_functions) (51 funciones)
  - [Tareas, reloj, traducciones y escritorio](#task_functions) (96 funciones)
- **[Sonido](#tema_sonido)**
  - [Audio](#audio_functions) (31 funciones)
- **[Texto](#tema_texto)**
  - [Expresiones regulares y comodines](#regex_functions) (11 funciones)
  - [Ordenar textos según el idioma](#collate_functions) (1 funciones)
  - [Portapapeles](#clip_functions) (5 funciones)
  - [Texto](#text_functions) (20 funciones)
  - [UTF-8](#utf8_functions) (8 funciones)

<a id="tema_datos_y_buferes"></a>

## Datos y búferes

<a id="buffer_functions"></a>

### Buffers

Memoria en bruto para datos binarios: ficheros que no son texto, imágenes, lo que se manda por la red. Un búfer es
la dirección de un bloque de memoria; las posiciones (`offset`) son bytes desde su principio.

Dash no comprueba los límites: leer o escribir fuera del búfer toca otra memoria y puede colgar el Amiga. Y no se
libera solo: cada `buffer_alloc` necesita su `buffer_free`, o esa memoria se pierde hasta reiniciar.

Los números de 16 y 32 bits van como en el 68000, el byte alto primero (big-endian), que es como los guardan los
ficheros del Amiga (IFF).

<a id="buffer_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`buffer_alloc(size)`](#buffer_alloc) | Int (dirección) | Pide un búfer de memoria |  |
| [`buffer_copy(dest, dest_offset, src, src_offset, length)`](#buffer_copy) | — | Copia bytes de un búfer a otro |  |
| [`buffer_fill(buffer, offset, length, value)`](#buffer_fill) | — | Llena una zona de un búfer con un byte |  |
| [`buffer_free(buffer)`](#buffer_free) | — | Libera un búfer |  |
| [`buffer_get_byte(buffer, offset)`](#buffer_get_byte) | Int | El byte en una posición |  |
| [`buffer_get_float(buffer, offset)`](#buffer_get_float) | Double | El float de 32 bits de una posición, como Double |  |
| [`buffer_get_long(buffer, offset)`](#buffer_get_long) | Int | El long de 32 bits en una posición (big-endian) |  |
| [`buffer_get_word(buffer, offset)`](#buffer_get_word) | Int | El word de 16 bits en una posición (big-endian) |  |
| [`buffer_set_byte(buffer, offset, value)`](#buffer_set_byte) | — | Pone el byte de una posición |  |
| [`buffer_set_float(buffer, offset, value)`](#buffer_set_float) | — | Pone un float de 32 bits (el de C) en una posición: los vértices de gl_draw_arrays |  |
| [`buffer_set_long(buffer, offset, value)`](#buffer_set_long) | — | Pone el long de 32 bits de una posición (big-endian) |  |
| [`buffer_set_word(buffer, offset, value)`](#buffer_set_word) | — | Pone el word de 16 bits de una posición (big-endian) |  |
| [`buffer_tex_span(dest, offset, count, texture, shift, u, v, du, dv, table)`](#buffer_tex_span) | — | Rellena count bytes con los de una textura cuadrada (u, v y sus pasos en coma fija 16.16), cada uno por una tabla si la hay: una línea de un triángulo con textura |  |

<a id="buffer_alloc"></a>

#### [`buffer_alloc(size)`](#buffer_functions_table) → `Int (dirección)` · [índice](#indice)

- `size`: cuántos bytes.

Pide un bloque de memoria, lleno de ceros. Devuelve su dirección, o 0 si no hay memoria. Hay que liberarlo con
`buffer_free`.

Ver también: [`buffer_free`](#buffer_free), [`file_load`](#file_load).

<a id="buffer_copy"></a>

#### [`buffer_copy(dest, dest_offset, src, src_offset, length)`](#buffer_functions_table) · [índice](#indice)

- `dest`, `dest_offset`: adónde.
- `src`, `src_offset`: de dónde.
- `length`: cuántos bytes.

Copia bytes de un búfer a otro, o dentro del mismo si las zonas no se pisan.

Ver también: [`buffer_fill`](#buffer_fill).

<a id="buffer_fill"></a>

#### [`buffer_fill(buffer, offset, length, value)`](#buffer_functions_table) · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.
- `length`: cuántos bytes.
- `value`: el byte con el que se llenan.

Ver también: [`buffer_copy`](#buffer_copy).

<a id="buffer_free"></a>

#### [`buffer_free(buffer)`](#buffer_functions_table) · [índice](#indice)

- `buffer`: el búfer; 0 no hace nada.

Devuelve la memoria. Después el búfer no se puede usar.

Ver también: [`buffer_alloc`](#buffer_alloc).

<a id="buffer_get_byte"></a>

#### [`buffer_get_byte(buffer, offset)`](#buffer_functions_table) → `Int` · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.

Devuelve el byte, de 0 a 255.

Ver también: [`buffer_set_byte`](#buffer_set_byte).

<a id="buffer_get_float"></a>

#### [`buffer_get_float(buffer, offset)`](#buffer_functions_table) → `Double` · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.

Devuelve, como `Double`, el `float` de 32 bits de esa posición.

Ver también: [`buffer_set_float`](#buffer_set_float).

<a id="buffer_get_long"></a>

#### [`buffer_get_long(buffer, offset)`](#buffer_functions_table) → `Int` · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.

Devuelve el número de 32 bits de esa posición, con signo, con el byte alto primero.

Ver también: [`buffer_set_long`](#buffer_set_long).

<a id="buffer_get_word"></a>

#### [`buffer_get_word(buffer, offset)`](#buffer_functions_table) → `Int` · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.

Devuelve el número de 16 bits de esa posición, de 0 a 65535, con el byte alto primero.

Ver también: [`buffer_set_word`](#buffer_set_word).

<a id="buffer_set_byte"></a>

#### [`buffer_set_byte(buffer, offset, value)`](#buffer_functions_table) · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.
- `value`: el byte; cuentan sus 8 bits de abajo.

Ver también: [`buffer_get_byte`](#buffer_get_byte).

<a id="buffer_set_float"></a>

#### [`buffer_set_float(buffer, offset, value)`](#buffer_functions_table) · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.
- `value`: el número (un `Float`, un `Int` o un `Double`).

Lo guarda como un `float` de C de 32 bits, el que piden MiniGL y `gl_draw_arrays`.

Ver también: [`buffer_get_float`](#buffer_get_float), [`gl_draw_arrays`](#gl_draw_arrays).

<a id="buffer_set_long"></a>

#### [`buffer_set_long(buffer, offset, value)`](#buffer_functions_table) · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.
- `value`: el número.

Ver también: [`buffer_get_long`](#buffer_get_long).

<a id="buffer_set_word"></a>

#### [`buffer_set_word(buffer, offset, value)`](#buffer_functions_table) · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.
- `value`: el número; cuentan sus 16 bits de abajo.

Ver también: [`buffer_get_word`](#buffer_get_word).

<a id="buffer_tex_span"></a>

#### [`buffer_tex_span(dest, offset, count, texture, shift, u, v, du, dv, table)`](#buffer_functions_table) · [índice](#indice)

- `dest`, `offset`: el búfer donde se escribe (un búfer de lápices de una pantalla, por ejemplo) y desde dónde.
- `count`: cuántos bytes.
- `texture`: la textura, un byte por texel, fila tras fila; cuadrada, de `2^shift` de lado.
- `shift`: el lado de la textura en potencia de dos: 7 para 128 x 128 (hasta 12).
- `u`, `v`: el texel del primer byte, en coma fija 16.16 (`x * 65536`).
- `du`, `dv`: cuánto avanzan `u` y `v` en cada byte, también en 16.16. Se dan la vuelta al salir de la textura.
- `table`: 0, o un búfer de 256 bytes por el que pasa cada texel (la luz: una tabla por cada nivel, como el
  colormap de Quake).

Es el bucle de dentro de un motor 3D con texturas: una llamada por cada línea de un triángulo, con las `u`, `v` de
sus dos extremos. Va en C: unas pocas instrucciones por byte.

Ver también: [`buffer_fill`](#buffer_fill), [`gfx_pens_draw`](#gfx_pens_draw).

[Volver al índice](#indice)

<a id="bufsearch_functions"></a>

### Comparar y buscar en un búfer

Comparar y buscar dentro de un búfer sin pasarlo a texto, para leer formatos o protocolos deprisa.

<a id="bufsearch_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`buffer_equals(buffer, offset, n, s)`](#buffer_equals) | Bool | Si los n bytes de un búfer en offset son el texto s (y s tiene n bytes) |  |
| [`buffer_find_any(buffer, from, to, bytes)`](#buffer_find_any) | Int | La posición del primer byte, de from a to - 1, que es uno de los bytes del texto bytes; o -1 |  |
| [`buffer_find_byte(buffer, from, to, byte)`](#buffer_find_byte) | Int | La posición del primer byte igual a byte, de from a to - 1; o -1 |  |

<a id="buffer_equals"></a>

#### [`buffer_equals(buffer, offset, n, s)`](#bufsearch_functions_table) → `Bool` · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.
- `n`: cuántos bytes.
- `s`: el texto.

Devuelve `true` si esos `n` bytes son exactamente el texto `s` y `s` tiene `n` bytes. Para mirar la cabecera de un
fichero: `buffer_equals(b, 0, 4, "FORM")`.

Ver también: [`buffer_find_byte`](#buffer_find_byte).

<a id="buffer_find_any"></a>

#### [`buffer_find_any(buffer, from, to, bytes)`](#bufsearch_functions_table) → `Int` · [índice](#indice)

- `buffer`: el búfer.
- `from`, `to`: de `from` a `to - 1`.
- `bytes`: un texto con los bytes que valen.

Devuelve la posición del primer byte que sea cualquiera de los de `bytes`, o -1.

Ver también: [`buffer_find_byte`](#buffer_find_byte).

<a id="buffer_find_byte"></a>

#### [`buffer_find_byte(buffer, from, to, byte)`](#bufsearch_functions_table) → `Int` · [índice](#indice)

- `buffer`: el búfer.
- `from`, `to`: dónde se busca, de `from` a `to - 1`.
- `byte`: el byte que se busca.

Devuelve la posición del primero, o -1. Para encontrar el final de una línea: `buffer_find_byte(b, i, n, 10)`.

Ver también: [`buffer_find_any`](#buffer_find_any).

[Volver al índice](#indice)

<a id="zlib_functions"></a>

### Compresión (zlib)

Comprimir y descomprimir deflate, gzip y zlib (lo de ZIP, PNG y HTTP), sumas de comprobación (CRC-32, Adler-32) y
SHA-1, todo sobre búferes. Es la zlib de siempre dentro del programa: no hace falta ninguna librería instalada.

<a id="zlib_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`adler32(buffer, n, a)`](#adler32) | Int | El Adler-32 (la suma del final de un zlib) de n bytes de un búfer, siguiendo desde a (1 para empezar) |  |
| [`crc32(buffer, n, crc)`](#crc32) | Int | El CRC-32 (como en ZIP y PNG) de n bytes de un búfer, siguiendo desde crc (0 para empezar) |  |
| [`deflate(src, n, dest, max, level)`](#deflate) | Int | Comprime n bytes del búfer src a dest como deflate sin cabecera, nivel 0 (sin comprimir) a 9 (lo más pequeño; -1: 6): los bytes escritos, -2 si no caben en max, -3 si no hay memoria (zlib; unos 260 KB mientras trabaja, con cualquier nivel) |  |
| [`ed25519_verify(key, signature, buffer, n)`](#ed25519_verify) | Bool | Si signature (128 cifras hexadecimales) es la firma Ed25519 de n bytes de un búfer hecha con la clave privada de key (la pública, 64 cifras hexadecimales): para fiarse de un fichero que llegó por HTTP o de un espejo |  |
| [`ed25519_verify_text(key, signature, s)`](#ed25519_verify_text) | Bool | ed25519_verify para un texto |  |
| [`inflate(src, n, dest, max)`](#inflate) | Int | Descomprime n bytes de deflate sin cabecera (como en un ZIP) del búfer src a dest: los bytes escritos, o -1 si no es deflate o está cortado, -2 si no cabe en max, -3 si no hay memoria (zlib) |  |
| [`inflate_auto(src, n, dest, max)`](#inflate_auto) | Int | inflate para gzip, zlib o deflate sin cabecera, según sus primeros bytes (un cuerpo HTTP con Content-Encoding gzip o deflate): los bytes escritos, o lo mismo que inflate |  |
| [`inflate_used()`](#inflate_used) | Int | Los bytes de entrada que usó el último inflate o inflate_auto (con cabecera zlib, también su adler32): dónde empieza el siguiente objeto en un pack de git |  |
| [`sha1(buffer, n)`](#sha1) | String | El SHA-1 de n bytes de un búfer, en 40 cifras hexadecimales (así nombra git sus objetos) |  |
| [`sha1_add(sha, buffer, n)`](#sha1_add) | — | Añade n bytes de un búfer a un SHA-1 de sha1_new |  |
| [`sha1_add_byte(sha, b)`](#sha1_add_byte) | — | Añade un byte (0-255) a un SHA-1 de sha1_new (el 0 tras el "blob 6" de git) |  |
| [`sha1_add_text(sha, s)`](#sha1_add_text) | — | Añade un texto a un SHA-1 de sha1_new |  |
| [`sha1_bytes(sha, out)`](#sha1_bytes) | Bool | Acaba un SHA-1 de sha1_new: sus 20 bytes a un búfer (como los guarda git en los árboles y el índice); false si ese número no está en uso |  |
| [`sha1_hex(sha)`](#sha1_hex) | String | Acaba un SHA-1 de sha1_new: sus 40 cifras hexadecimales ("" si ese número no está en uso) |  |
| [`sha1_new()`](#sha1_new) | Int | Un SHA-1 hecho por partes con sha1_add, sha1_add_text y sha1_add_byte: su número (1-8), 0 si están todos en uso. Lo acaban sha1_hex o sha1_bytes |  |
| [`sha1_text(s)`](#sha1_text) | String | El SHA-1 de un texto, en 40 cifras hexadecimales |  |
| [`sha256(buffer, n)`](#sha256) | String | El SHA-256 de n bytes de un búfer, en 64 cifras hexadecimales (para comprobar una descarga) |  |
| [`sha256_add(sha, buffer, n)`](#sha256_add) | — | Añade n bytes de un búfer a un SHA-256 de sha256_new |  |
| [`sha256_add_text(sha, s)`](#sha256_add_text) | — | Añade un texto a un SHA-256 de sha256_new |  |
| [`sha256_bytes(sha, out)`](#sha256_bytes) | Bool | Acaba un SHA-256 de sha256_new: sus 32 bytes a un búfer; false si ese número no está en uso |  |
| [`sha256_hex(sha)`](#sha256_hex) | String | Acaba un SHA-256 de sha256_new: sus 64 cifras hexadecimales ("" si ese número no está en uso) |  |
| [`sha256_new()`](#sha256_new) | Int | Un SHA-256 hecho por partes con sha256_add y sha256_add_text (un fichero grande, leído a trozos): su número (1-8), 0 si están todos en uso. Lo acaban sha256_hex o sha256_bytes |  |
| [`sha256_text(s)`](#sha256_text) | String | El SHA-256 de un texto, en 64 cifras hexadecimales |  |

<a id="adler32"></a>

#### [`adler32(buffer, n, a)`](#zlib_functions_table) → `Int` · [índice](#indice)

- `buffer`, `n`: los bytes.
- `a`: lo anterior; 1 para empezar.

Devuelve el Adler-32, la suma del final de un zlib.

Ver también: [`crc32`](#crc32).

<a id="crc32"></a>

#### [`crc32(buffer, n, crc)`](#zlib_functions_table) → `Int` · [índice](#indice)

- `buffer`, `n`: los bytes.
- `crc`: el CRC de lo anterior, para seguir por partes; 0 para empezar.

Devuelve el CRC-32, el de ZIP y PNG.

Ver también: [`adler32`](#adler32).

<a id="deflate"></a>

#### [`deflate(src, n, dest, max, level)`](#zlib_functions_table) → `Int` · [índice](#indice)

- `src`, `n`: lo que se comprime.
- `dest`, `max`: dónde y cuánto cabe.
- `level`: de 0 (sin comprimir, rápido) a 9 (lo más pequeño); -1 = 6.

Comprime como deflate sin cabecera. Devuelve los bytes escritos, -2 si no caben, -3 sin memoria. Mientras trabaja
usa unos 260 KB.

Ver también: [`inflate`](#inflate).

<a id="ed25519_verify"></a>

#### [`ed25519_verify(key, signature, buffer, n)`](#zlib_functions_table) → `Bool` · [índice](#indice)

- `key`: la clave pública, 32 bytes en 64 cifras hexadecimales.
- `signature`: la firma, 64 bytes en 128 cifras hexadecimales.
- `buffer`, `n`: los bytes firmados.

Devuelve `true` si la firma es buena: esos bytes los firmó quien tiene la clave privada. Así uno se puede fiar de
un fichero que llegó por HTTP sin cifrar o desde un espejo (un índice de paquetes, una descarga). Solo comprueba:
firmar se hace en el servidor. Tarda unos segundos en un 68020.

Ver también: [`ed25519_verify_text`](#ed25519_verify_text), [`sha256`](#sha256).

<a id="ed25519_verify_text"></a>

#### [`ed25519_verify_text(key, signature, s)`](#zlib_functions_table) → `Bool` · [índice](#indice)

- `key`, `signature`: como en `ed25519_verify`.
- `s`: el texto firmado.

Devuelve `true` si la firma es buena.

Ver también: [`ed25519_verify`](#ed25519_verify).

<a id="inflate"></a>

#### [`inflate(src, n, dest, max)`](#zlib_functions_table) → `Int` · [índice](#indice)

- `src`, `n`: el búfer comprimido y cuántos bytes tiene.
- `dest`, `max`: dónde se descomprime y cuánto cabe.

Descomprime deflate sin cabecera (el de dentro de un ZIP). Devuelve los bytes escritos, -1 si no es deflate o está
cortado, -2 si no cabe en `max`, -3 sin memoria.

Ver también: [`inflate_auto`](#inflate_auto), [`deflate`](#deflate), [`inflate_used`](#inflate_used).

<a id="inflate_auto"></a>

#### [`inflate_auto(src, n, dest, max)`](#zlib_functions_table) → `Int` · [índice](#indice)

- `src`, `n`, `dest`, `max`: como en `inflate`.

Como `inflate`, pero mira los primeros bytes y sirve para gzip, zlib o deflate sin cabecera: lo que llega por HTTP
con `Content-Encoding: gzip`.

Ver también: [`inflate`](#inflate).

<a id="inflate_used"></a>

#### [`inflate_used()`](#zlib_functions_table) → `Int` · [índice](#indice)

Devuelve cuántos bytes de entrada usó el último `inflate` o `inflate_auto`: dónde empieza lo siguiente si van
varias cosas comprimidas seguidas (como en un pack de git).

Ver también: [`inflate`](#inflate).

<a id="sha1"></a>

#### [`sha1(buffer, n)`](#zlib_functions_table) → `String` · [índice](#indice)

- `buffer`, `n`: los bytes.

Devuelve su SHA-1 en 40 cifras hexadecimales.

Ver también: [`sha1_text`](#sha1_text), [`sha1_new`](#sha1_new).

<a id="sha1_add"></a>

#### [`sha1_add(sha, buffer, n)`](#zlib_functions_table) · [índice](#indice)

- `sha`: el número de `sha1_new`.
- `buffer`, `n`: los bytes que se añaden.

Ver también: [`sha1_new`](#sha1_new).

<a id="sha1_add_byte"></a>

#### [`sha1_add_byte(sha, b)`](#zlib_functions_table) · [índice](#indice)

- `sha`: el número de `sha1_new`.
- `b`: el byte, de 0 a 255.

Ver también: [`sha1_new`](#sha1_new).

<a id="sha1_add_text"></a>

#### [`sha1_add_text(sha, s)`](#zlib_functions_table) · [índice](#indice)

- `sha`: el número de `sha1_new`.
- `s`: el texto que se añade.

Ver también: [`sha1_new`](#sha1_new).

<a id="sha1_bytes"></a>

#### [`sha1_bytes(sha, out)`](#zlib_functions_table) → `Bool` · [índice](#indice)

- `sha`: el número de `sha1_new`.
- `out`: un búfer de 20 bytes.

Lo acaba y escribe sus 20 bytes en `out`. Devuelve `false` si ese número no está en uso.

Ver también: [`sha1_hex`](#sha1_hex).

<a id="sha1_hex"></a>

#### [`sha1_hex(sha)`](#zlib_functions_table) → `String` · [índice](#indice)

- `sha`: el número de `sha1_new`.

Lo acaba y devuelve las 40 cifras hexadecimales; `""` si ese número no está en uso. El número queda libre.

Ver también: [`sha1_bytes`](#sha1_bytes).

<a id="sha1_new"></a>

#### [`sha1_new()`](#zlib_functions_table) → `Int` · [índice](#indice)

Empieza un SHA-1 por partes, para datos que no están todos juntos. Devuelve su número (1 a 8), o 0 si están todos
en uso. Se le añade con `sha1_add*` y se acaba con `sha1_hex` o `sha1_bytes`.

Ver también: [`sha1_add`](#sha1_add), [`sha1_hex`](#sha1_hex).

<a id="sha1_text"></a>

#### [`sha1_text(s)`](#zlib_functions_table) → `String` · [índice](#indice)

- `s`: el texto.

Devuelve su SHA-1 en 40 cifras hexadecimales.

Ver también: [`sha1`](#sha1).

<a id="sha256"></a>

#### [`sha256(buffer, n)`](#zlib_functions_table) → `String` · [índice](#indice)

- `buffer`, `n`: los bytes.

Devuelve su SHA-256 en 64 cifras hexadecimales.

Ver también: [`sha256_text`](#sha256_text), [`sha256_new`](#sha256_new).

<a id="sha256_add"></a>

#### [`sha256_add(sha, buffer, n)`](#zlib_functions_table) · [índice](#indice)

- `sha`: el número de `sha256_new`.
- `buffer`, `n`: los bytes que se añaden.

Ver también: [`sha256_new`](#sha256_new).

<a id="sha256_add_text"></a>

#### [`sha256_add_text(sha, s)`](#zlib_functions_table) · [índice](#indice)

- `sha`: el número de `sha256_new`.
- `s`: el texto que se añade.

Ver también: [`sha256_new`](#sha256_new).

<a id="sha256_bytes"></a>

#### [`sha256_bytes(sha, out)`](#zlib_functions_table) → `Bool` · [índice](#indice)

- `sha`: el número de `sha256_new`.
- `out`: un búfer de 32 bytes.

Lo acaba y escribe sus 32 bytes en `out`. Devuelve `false` si ese número no está en uso.

Ver también: [`sha256_hex`](#sha256_hex).

<a id="sha256_hex"></a>

#### [`sha256_hex(sha)`](#zlib_functions_table) → `String` · [índice](#indice)

- `sha`: el número de `sha256_new`.

Lo acaba y devuelve las 64 cifras hexadecimales; `""` si ese número no está en uso. El número queda libre.

Ver también: [`sha256_bytes`](#sha256_bytes).

<a id="sha256_new"></a>

#### [`sha256_new()`](#zlib_functions_table) → `Int` · [índice](#indice)

Empieza un SHA-256 por partes, para un fichero que se lee a trozos. Devuelve su número (1 a 8), o 0 si están todos
en uso. Se le añade con `sha256_add` y `sha256_add_text` y se acaba con `sha256_hex` o `sha256_bytes`.

Ver también: [`sha256_add`](#sha256_add), [`sha256_hex`](#sha256_hex).

<a id="sha256_text"></a>

#### [`sha256_text(s)`](#zlib_functions_table) → `String` · [índice](#indice)

- `s`: el texto.

Devuelve su SHA-256 en 64 cifras hexadecimales.

Ver también: [`sha256`](#sha256).

[Volver al índice](#indice)

<a id="json_functions"></a>

### JSON leído en C (para lib/json.dash)

La parte en C del lector de JSON. Para usar JSON en un programa, mejor el módulo `lib/json.dash`, que hace con
esto un árbol cómodo de recorrer.

<a id="json_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`json_scan(text)`](#json_scan) | Int | Lee un texto JSON a una tabla de nodos en orden, cada uno seguido de lo que contiene (lib/json.dash hace su árbol con ella): cuántos, -1 si no es JSON (json_scan_error dice por qué y dónde) |  |
| [`json_scan_count(i)`](#json_scan_count) | Int | Cuántos elementos tiene un nodo de lista u objeto (van detrás); 1 si es true, 0 si es false |  |
| [`json_scan_error()`](#json_scan_error) | String | Por qué el último json_scan dio -1, y en qué byte ("unexpected end at byte 1") |  |
| [`json_scan_kind(i)`](#json_scan_kind) | Int | El tipo del nodo i: 0 null, 1 true o false, 2 número, 3 texto, 4 lista, 5 objeto |  |
| [`json_scan_name(i)`](#json_scan_name) | String | El nombre del nodo i dentro de su objeto ("" en una lista o arriba del todo) |  |
| [`json_scan_text(i)`](#json_scan_text) | String | El texto de un nodo de texto (sin sus escapes, \uXXXX en UTF-8) o de número (como está escrito) |  |

<a id="json_scan"></a>

#### [`json_scan(text)`](#json_functions_table) → `Int` · [índice](#indice)

- `text`: el JSON.

Lo lee a una tabla de nodos en orden, cada uno seguido de lo que contiene. Devuelve cuántos nodos, o -1 si no es
JSON (`json_scan_error`).

Ver también: [`json_scan_kind`](#json_scan_kind), [`json_scan_error`](#json_scan_error).

<a id="json_scan_count"></a>

#### [`json_scan_count(i)`](#json_functions_table) → `Int` · [índice](#indice)

- `i`: el nodo, desde 0.

En una lista u objeto, cuántos elementos tiene (van detrás); en un booleano, 1 si es true.

Ver también: [`json_scan_kind`](#json_scan_kind).

<a id="json_scan_error"></a>

#### [`json_scan_error()`](#json_functions_table) → `String` · [índice](#indice)

Devuelve por qué el último `json_scan` dio -1 y en qué byte.

Ver también: [`json_scan`](#json_scan).

<a id="json_scan_kind"></a>

#### [`json_scan_kind(i)`](#json_functions_table) → `Int` · [índice](#indice)

- `i`: el nodo, desde 0.

Devuelve su tipo: 0 null, 1 true o false, 2 número, 3 texto, 4 lista, 5 objeto.

Ver también: [`json_scan_count`](#json_scan_count).

<a id="json_scan_name"></a>

#### [`json_scan_name(i)`](#json_functions_table) → `String` · [índice](#indice)

- `i`: el nodo, desde 0.

Devuelve su nombre dentro de su objeto; `""` en una lista o arriba del todo.

Ver también: [`json_scan_text`](#json_scan_text).

<a id="json_scan_text"></a>

#### [`json_scan_text(i)`](#json_functions_table) → `String` · [índice](#indice)

- `i`: el nodo, desde 0.

Devuelve el texto de un nodo de texto, sin escapes y en UTF-8, o un número tal como está escrito.

Ver también: [`json_scan_name`](#json_scan_name).

[Volver al índice](#indice)

<a id="tema_entrada"></a>

## Entrada

<a id="input_functions"></a>

### Entrada (teclado, ratón, joystick)

El teclado, el ratón y el joystick, y las pantallas propias del programa.

**Dos formas de leer la entrada.**

- **Por eventos**, en un programa con ventanas: el `EventLoop` recibe `On Key`, `On Click`, `On Gadget`... y el
  programa no gasta CPU mientras espera (manual, secciones 12 y 14). `key_wait` y `wait_key` esperan una tecla de la
  misma forma, sin bucle.
- **Preguntando**, en un juego: en cada vuelta del bucle principal se mira cómo están ahora las teclas
  (`key_down`), el joystick (`joy_*`) y los botones del ratón (`mouse_button`). Estas leen el hardware o el
  teclado del sistema: no necesitan ventana, pero tampoco miran cuál está activa.

**Códigos de tecla.** Las funciones de teclado usan el código en bruto de la tecla, el mismo en todos los mapas
de teclado: 0x45 Esc, 0x40 espacio, 0x44 Return, 0x41 retroceso, 0x4C arriba, 0x4D abajo, 0x4E derecha, 0x4F
izquierda, 0x50 a 0x59 F1 a F10. `key_text` dice qué letra da una tecla con el mapa que haya puesto.

**El joystick** va en el puerto 1, el de siempre. El puerto 0 es el del ratón: solo sirve si se enchufa ahí un
segundo joystick.

**Pantallas.** Una pantalla propia tiene su paleta, su resolución y su profundidad, sin molestar al Workbench. Se
abre una (`screen_open`, `screen_open_custom`, `screen_open_mode`), se abren en ella las ventanas o se dibuja
directamente, y al acabar se cierran las ventanas y luego la pantalla. Hay una sola a la vez. Para animar sin
parpadeo, `screen_double_buffer` y `screen_flip`.

**Ejemplo** (`tests/test_doc_entrada.dash`, que también es un test: se prueba con los demás):

```dash
# Entrada: el bucle de un juego que mueve un cuadrado con el joystick o las flechas, en una pantalla propia.

const ESC = 0x45
const ARRIBA = 0x4C
const ABAJO = 0x4D
const DERECHA = 0x4E
const IZQUIERDA = 0x4F

# v, sin salirse de a..b
func entre(v: Int, a: Int, b: Int) -> Int
    if v < a
        return a
    elif v > b
        return b
    end
    return v
end

Main
    if not screen_open_custom(320, 200, 3, "Entrada")
        Print "no se pudo abrir la pantalla"
        return
    end
    Print "la A escribe #{key_text(0x20)}"
    x = 150
    y = 90
    fin = time_ms() + 2000                 # para la prueba: acaba sola a los dos segundos
    while time_ms() < fin and not key_down(ESC) and not joy_fire(1)
        dx = joy_x(1)                      # -1, 0 o 1
        dy = joy_y(1)
        if key_down(IZQUIERDA)
            dx = -1
        elif key_down(DERECHA)
            dx = 1
        end
        if key_down(ARRIBA)
            dy = -1
        elif key_down(ABAJO)
            dy = 1
        end
        gfx_pen(0)
        gfx_rect(x, y, x + 19, y + 19)     # borra el cuadrado donde estaba
        x = entre(x + 2 * dx, 0, 300)
        y = entre(y + 2 * dy, 12, 180)
        gfx_pen(1)
        gfx_rect(x, y, x + 19, y + 19)
        time_delay(1)                      # una vuelta por fotograma, más o menos
    end
    Print "x = #{x}, y = #{y}"
    screen_close()
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="input_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`check_esc()`](#check_esc) | Bool | Mira si está pulsada la tecla Esc (hardware) |  |
| [`check_lmb()`](#check_lmb) | Bool | Mira si está pulsado el botón izquierdo del ratón (hardware) |  |
| [`check_mouse()`](#check_mouse) | Bool | Mira si está pulsado algún botón del ratón (hardware) |  |
| [`check_rmb()`](#check_rmb) | Bool | Mira si está pulsado el botón derecho del ratón (hardware) |  |
| [`close_window()`](#close_window) | — | Cierra la ventana actual |  |
| [`event_window()`](#event_window) | Int | En un EventLoop: la ventana de la que vino el evento (window_create), 0 para la del propio bucle |  |
| [`joy_button(port)`](#joy_button) | Bool | El estado del botón del joystick |  |
| [`joy_down(port)`](#joy_down) | Bool | Joystick hacia abajo |  |
| [`joy_fire(port)`](#joy_fire) | Bool | El botón de disparo del joystick |  |
| [`joy_left(port)`](#joy_left) | Bool | Joystick a la izquierda |  |
| [`joy_right(port)`](#joy_right) | Bool | Joystick a la derecha |  |
| [`joy_up(port)`](#joy_up) | Bool | Joystick hacia arriba |  |
| [`joy_x(port)`](#joy_x) | Int | La dirección X del joystick (-1, 0, 1) |  |
| [`joy_y(port)`](#joy_y) | Int | La dirección Y del joystick (-1, 0, 1) |  |
| [`key_down(code)`](#key_down) | Bool | Si una tecla está pulsada ahora, por su código (0x45 Esc, 0x40 espacio, 0x4C arriba, 0x4D abajo, 0x4E derecha, 0x4F izquierda): para juegos, se pregunta en cada fotograma; no necesita ventana |  |
| [`key_get()`](#key_get) | Int | El código de la tecla |  |
| [`key_pressed()`](#key_pressed) | Bool | Mira si hay una tecla pulsada esperando |  |
| [`key_raw()`](#key_raw) | Int | El código de tecla en bruto (sin traducir) |  |
| [`key_text(keycode)`](#key_text) | String | Pasa un código de tecla a texto |  |
| [`key_wait()`](#key_wait) | Int | Espera una tecla y da su código |  |
| [`mouse_button(btn)`](#mouse_button) | Bool | Mira un botón del ratón (0 izquierdo, 1 derecho, 2 el del medio) |  |
| [`mouse_dx()`](#mouse_dx) | Int | Lo que se movió el ratón a la derecha desde la última vez (a la izquierda, negativo), con los contadores del puerto |  |
| [`mouse_dy()`](#mouse_dy) | Int | Lo que se movió el ratón hacia abajo desde la última vez (hacia arriba, negativo), con los contadores del puerto |  |
| [`mouse_hide(hide)`](#mouse_hide) | — | Esconde el puntero en la ventana actual (true) o lo vuelve a poner (false); en un escritorio, la ventana de una pantalla propia se queda además con el ratón |  |
| [`mouse_x()`](#mouse_x) | Int | La X del ratón dentro del interior de la ventana (0 sin ventana) |  |
| [`mouse_y()`](#mouse_y) | Int | La Y del ratón dentro del interior de la ventana (0 sin ventana) |  |
| [`screen_clone_wb(name)`](#screen_clone_wb) | Bool | Abre una pantalla pública igual que la del Workbench (modo, tamaño, profundidad, lápices y fuente) con ese nombre, donde otros programas pueden abrir ventanas; falso si no se puede (o el nombre ya está). screen_close espera a que se cierren sus ventanas |  |
| [`screen_close()`](#screen_close) | — | Cierra la pantalla |  |
| [`screen_double_buffer()`](#screen_double_buffer) | Bool | Dos búferes para la pantalla propia del programa: se dibuja en el escondido y screen_flip lo enseña; falso sin pantalla propia (o si es pública) o antes de AmigaOS 3.0 |  |
| [`screen_flip()`](#screen_flip) | Bool | Enseña lo dibujado en el búfer escondido (screen_double_buffer) y pasa a dibujar en el otro; espera a la pantalla, un fotograma como mucho. Falso si ahora no pudo cambiarlo |  |
| [`screen_height()`](#screen_height) | Int | El alto de la pantalla en píxeles |  |
| [`screen_make_default()`](#screen_make_default) | Bool | La pantalla pública del programa (screen_clone_wb) pasa a ser la pública por defecto: ahí se abren las ventanas que no dicen pantalla (los programas que lanza, las consolas); screen_close deja la de antes. Falso si no tiene pantalla pública |  |
| [`screen_open(depth, title)`](#screen_open) | Bool | Abre una pantalla con el modo del Workbench y la profundidad que se diga |  |
| [`screen_open_custom(width, height, depth, title)`](#screen_open_custom) | Bool | Abre una pantalla propia del tamaño y la profundidad que se digan |  |
| [`screen_open_mode(mode, width, height, depth, title)`](#screen_open_mode) | Bool | Abre una pantalla con un modo exacto (el de dialog_screen_mode, o uno conocido: 0x21000 es PAL de baja resolución y 0x29000 la de alta), tamaño y profundidad; falso si el modo no existe o no admite esa profundidad |  |
| [`screen_visitors()`](#screen_visitors) | Int | Cuántos usos de la pantalla pública del programa hay: ventanas y bloqueos (LockPubScreen; una ventana de MUI puede contar dos); 0 si ninguno |  |
| [`screen_width()`](#screen_width) | Int | El ancho de la pantalla en píxeles |  |
| [`wait_click()`](#wait_click) | Int | Espera un clic del ratón (pulsar y soltar) |  |
| [`wait_key()`](#wait_key) | Int | Espera una tecla y da su código |  |
| [`window_check_close()`](#window_check_close) | Bool | Mira si se pulsó el botón de cerrar (sin esperar) |  |

<a id="check_esc"></a>

#### [`check_esc()`](#input_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si lo último que mandó el teclado fue Esc pulsada. Si a la vez se pulsa otra tecla, deja de verla:
`key_down(0x45)` es más fiable.

Ver también: [`key_down`](#key_down).

<a id="check_lmb"></a>

#### [`check_lmb()`](#input_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si el botón izquierdo del ratón está pulsado ahora. Es `mouse_button(0)`.

Ver también: [`mouse_button`](#mouse_button), [`check_rmb`](#check_rmb).

<a id="check_mouse"></a>

#### [`check_mouse()`](#input_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si está pulsado alguno de los dos botones del ratón.

Ver también: [`mouse_button`](#mouse_button).

<a id="check_rmb"></a>

#### [`check_rmb()`](#input_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si el botón derecho del ratón está pulsado ahora. Es `mouse_button(1)`.

Ver también: [`mouse_button`](#mouse_button), [`check_lmb`](#check_lmb).

<a id="close_window"></a>

#### [`close_window()`](#input_functions_table) · [índice](#indice)

Cierra la ventana actual, sea declarada o de `window_create`. Después no queda ventana actual.

Ver también: [`window_close`](#window_close), [`window_check_close`](#window_check_close).

<a id="event_window"></a>

#### [`event_window()`](#input_functions_table) → `Int` · [índice](#indice)

Dentro de un `EventLoop`, devuelve de qué ventana vino el evento: el número de `window_create`, o 0 si fue de la
ventana del propio bucle. Sirve para cerrar solo esa ventana en su `On Close`.

Ver también: [`window_create`](#window_create), [`gadget_id`](#gadget_id).

<a id="joy_button"></a>

#### [`joy_button(port)`](#input_functions_table) → `Bool` · [índice](#indice)

- `port`: 1 el puerto del joystick; 0 el del ratón.

Devuelve `true` si el botón de disparo está pulsado. En el puerto 0 es también el botón izquierdo del ratón.

Ver también: [`joy_fire`](#joy_fire).

<a id="joy_down"></a>

#### [`joy_down(port)`](#input_functions_table) → `Bool` · [índice](#indice)

- `port`: el puerto, 1 normalmente.

Devuelve `true` si el joystick está hacia abajo (también en diagonal).

Ver también: [`joy_y`](#joy_y).

<a id="joy_fire"></a>

#### [`joy_fire(port)`](#input_functions_table) → `Bool` · [índice](#indice)

- `port`: el puerto, 1 normalmente.

Devuelve `true` si el botón de disparo está pulsado. Es `joy_button`.

Ver también: [`joy_button`](#joy_button).

<a id="joy_left"></a>

#### [`joy_left(port)`](#input_functions_table) → `Bool` · [índice](#indice)

- `port`: el puerto, 1 normalmente.

Devuelve `true` si el joystick está a la izquierda (también en diagonal).

Ver también: [`joy_x`](#joy_x).

<a id="joy_right"></a>

#### [`joy_right(port)`](#input_functions_table) → `Bool` · [índice](#indice)

- `port`: el puerto, 1 normalmente.

Devuelve `true` si el joystick está a la derecha (también en diagonal).

Ver también: [`joy_x`](#joy_x).

<a id="joy_up"></a>

#### [`joy_up(port)`](#input_functions_table) → `Bool` · [índice](#indice)

- `port`: el puerto, 1 normalmente.

Devuelve `true` si el joystick está hacia arriba (también en diagonal).

Ver también: [`joy_y`](#joy_y).

<a id="joy_x"></a>

#### [`joy_x(port)`](#input_functions_table) → `Int` · [índice](#indice)

- `port`: 1 el puerto del joystick; 0 el del ratón.

Devuelve -1 si el joystick está a la izquierda, 1 a la derecha y 0 en el centro. Se mira en cada fotograma.

Ver también: [`joy_y`](#joy_y), [`joy_fire`](#joy_fire), [`key_down`](#key_down).

<a id="joy_y"></a>

#### [`joy_y(port)`](#input_functions_table) → `Int` · [índice](#indice)

- `port`: 1 el puerto del joystick; 0 el del ratón.

Devuelve -1 arriba, 1 abajo y 0 en el centro.

Ver también: [`joy_x`](#joy_x).

<a id="key_down"></a>

#### [`key_down(code)`](#input_functions_table) → `Bool` · [índice](#indice)

- `code`: el código en bruto de la tecla, de 0 a 127.

Devuelve `true` si esa tecla está pulsada ahora mismo. Lee el estado del teclado del sistema: no necesita ventana
y no consume nada de la cola. Es lo que va en el bucle de un juego, una vez por fotograma. Ojo: ve las teclas
aunque el programa no sea el activo.

Ver también: [`joy_x`](#joy_x), [`key_get`](#key_get), [`check_esc`](#check_esc).

<a id="key_get"></a>

#### [`key_get()`](#input_functions_table) → `Int` · [índice](#indice)

Saca la siguiente tecla de la cola de la ventana actual y devuelve su código en bruto, o 0 si no hay ninguna. Al
soltar una tecla llega otra vez con 128 sumado (0x80): `if k < 128` se queda solo con las pulsaciones. La cola
guarda 16; si se llena, se pierden las más viejas.

Ver también: [`key_pressed`](#key_pressed), [`key_wait`](#key_wait), [`key_text`](#key_text).

<a id="key_pressed"></a>

#### [`key_pressed()`](#input_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si hay una tecla esperando en la ventana actual, sin sacarla: la recogen después `key_get` o
`key_wait`. Cuentan también las teclas soltadas. Sin ventana, `false`. Dentro de un `EventLoop` las teclas van a
`On Key`.

Ver también: [`key_get`](#key_get), [`key_wait`](#key_wait), [`key_down`](#key_down).

<a id="key_raw"></a>

#### [`key_raw()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve el código en bruto de la última tecla leída, con `key_get`, `key_wait` o un `On Key`. No mira el
teclado: para saber si una tecla está pulsada ahora, `key_down`.

Ver también: [`key_get`](#key_get), [`key_down`](#key_down).

<a id="key_text"></a>

#### [`key_text(keycode)`](#input_functions_table) → `String` · [índice](#indice)

- `keycode`: un código en bruto de tecla.

Devuelve el texto que da esa tecla con el mapa de teclado puesto, sin Mayúsculas: `key_text(0x20)` es `"a"`.
`""` para las teclas sin letra, como las flechas o las de función.

Ver también: [`key_get`](#key_get), [`key_raw`](#key_raw).

<a id="key_wait"></a>

#### [`key_wait()`](#input_functions_table) → `Int` · [índice](#indice)

Espera a que se pulse una tecla en la ventana actual y devuelve su código en bruto. No gasta CPU mientras espera.
Las teclas soltadas no cuentan. Sin ventana devuelve 0 enseguida.

Ver también: [`key_get`](#key_get), [`wait_key`](#wait_key), [`key_text`](#key_text).

<a id="mouse_button"></a>

#### [`mouse_button(btn)`](#input_functions_table) → `Bool` · [índice](#indice)

- `btn`: 0 el izquierdo, 1 el derecho, 2 el del medio (en un ratón de tres botones).

Devuelve `true` si ese botón está pulsado ahora. Lee el hardware del puerto del ratón: no necesita ventana y ve
los clics en cualquier sitio de la pantalla. En un programa con ventana, `On Click` es mejor.

Ver también: [`mouse_x`](#mouse_x), [`check_lmb`](#check_lmb), [`wait_click`](#wait_click).

<a id="mouse_dx"></a>

#### [`mouse_dx()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve lo que se ha movido el ratón hacia la derecha desde la última llamada (hacia la izquierda, negativo). Lee
los contadores del puerto del ratón, como los juegos del Amiga: cuentan aunque el puntero esté en el borde de la
pantalla o escondido (`mouse_hide`), así que sirve para girar la vista con el ratón. La primera llamada da 0. Con
más de 127 entre dos llamadas saldría al revés: basta con llamarla en cada fotograma. En un escritorio cuenta en
píxeles de la pantalla del programa.

Ver también: [`mouse_dy`](#mouse_dy), [`mouse_hide`](#mouse_hide), [`mouse_x`](#mouse_x).

<a id="mouse_dy"></a>

#### [`mouse_dy()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve lo que se ha movido el ratón hacia abajo desde la última llamada (hacia arriba, negativo), como `mouse_dx`.

Ver también: [`mouse_dx`](#mouse_dx).

<a id="mouse_hide"></a>

#### [`mouse_hide(hide)`](#input_functions_table) · [índice](#indice)

- `hide`: `true` lo esconde, `false` lo vuelve a poner.

Esconde el puntero en la ventana actual. En un escritorio (Linux, Windows), si la ventana es de una pantalla propia
del programa, se queda además con el ratón mientras está activa: no sale de ella y `mouse_dx` y `mouse_dy` siguen
contando, como en un Amiga. Sin ventana no hace nada.

Ver también: [`mouse_dx`](#mouse_dx).

<a id="mouse_x"></a>

#### [`mouse_x()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve la X del puntero contando desde la esquina de dentro de los bordes de la ventana actual, como los
`gfx_*`. Puede ser negativa o pasar del ancho si el puntero está fuera. Sin ventana, 0.

Ver también: [`mouse_y`](#mouse_y), [`mouse_button`](#mouse_button), [`click_x`](#click_x).

<a id="mouse_y"></a>

#### [`mouse_y()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve la Y del puntero dentro de la ventana actual, como `mouse_x`. Sin ventana, 0.

Ver también: [`mouse_x`](#mouse_x).

<a id="screen_clone_wb"></a>

#### [`screen_clone_wb(name)`](#input_functions_table) → `Bool` · [índice](#indice)

- `name`: el nombre público de la pantalla.

Abre una pantalla pública igual que la del Workbench (modo, tamaño, profundidad, lápices y fuente) con ese nombre.
Otros programas pueden abrir ventanas en ella si se lo dicen. Devuelve `false` si el nombre ya existe o ya hay una
pantalla abierta. `screen_close` espera a que los demás cierren sus ventanas, un minuto como mucho; si siguen
abiertas, la deja.

Ver también: [`screen_visitors`](#screen_visitors), [`screen_make_default`](#screen_make_default), [`screen_close`](#screen_close).

<a id="screen_close"></a>

#### [`screen_close()`](#input_functions_table) · [índice](#indice)

Cierra la pantalla propia. Antes hay que cerrar las ventanas que haya en ella. Sin pantalla propia no hace nada.

Ver también: [`screen_open`](#screen_open), [`window_close`](#window_close).

<a id="screen_double_buffer"></a>

#### [`screen_double_buffer()`](#input_functions_table) → `Bool` · [índice](#indice)

Prepara dos imágenes para la pantalla propia: desde ahora los `gfx_*` dibujan en la escondida y `screen_flip` la
enseña. Así se ve cada fotograma entero, sin parpadeo. Se dibuja sobre la pantalla, no en ventanas: es para juegos
y demos a pantalla completa. Devuelve `false` sin pantalla propia, con una pública (`screen_clone_wb`) o antes de
AmigaOS 3.0. Llamarlo otra vez no hace nada. En una pantalla de `scroll_screen_open`, el segundo bitmap es como el
primero y empieza con lo que tenía.

Ver también: [`screen_flip`](#screen_flip), [`screen_open_custom`](#screen_open_custom).

<a id="screen_flip"></a>

#### [`screen_flip()`](#input_functions_table) → `Bool` · [índice](#indice)

Enseña lo dibujado en la imagen escondida y pasa a dibujar en la otra. Espera a la pantalla, un fotograma como
mucho, así que marca el ritmo del bucle: 50 vueltas por segundo en PAL. La imagen nueva tiene lo de hace dos
fotogramas: hay que borrar o repintar lo que se mueve. Devuelve `false` si ahora no pudo cambiarla. En una pantalla
de `scroll_screen_open` pone a la vez la ventana de `scroll_set`.

Ver también: [`screen_double_buffer`](#screen_double_buffer).

<a id="screen_height"></a>

#### [`screen_height()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve el alto en píxeles de la pantalla propia o de la de la ventana actual. Sin ninguna, el de la pantalla pública donde se abriría una ventana.

Ver también: [`screen_width`](#screen_width).

<a id="screen_make_default"></a>

#### [`screen_make_default()`](#input_functions_table) → `Bool` · [índice](#indice)

Hace de la pantalla pública del programa (`screen_clone_wb`) la pública por defecto: ahí se abren las ventanas que
no dicen pantalla, como las de los programas que lance o una consola. `screen_close` deja la de antes. Devuelve
`false` si no hay pantalla pública.

Ver también: [`screen_clone_wb`](#screen_clone_wb).

<a id="screen_open"></a>

#### [`screen_open(depth, title)`](#input_functions_table) → `Bool` · [índice](#indice)

- `depth`: la profundidad: 1 = 2 colores, 2 = 4, 3 = 8, 4 = 16, 5 = 32, 8 = 256 (AGA o tarjeta gráfica).
- `title`: el título de la barra de la pantalla.

Abre una pantalla con el modo y el tamaño del Workbench y la profundidad que se diga. Las ventanas que se abran
después van en ella y, sin ventana, los `gfx_*` dibujan en la pantalla. Devuelve `false` si no se pudo abrir. Solo
una pantalla a la vez: cierra la anterior antes de abrir otra.

Ver también: [`screen_open_custom`](#screen_open_custom), [`screen_open_mode`](#screen_open_mode), [`screen_close`](#screen_close).

<a id="screen_open_custom"></a>

#### [`screen_open_custom(width, height, depth, title)`](#input_functions_table) → `Bool` · [índice](#indice)

- `width`, `height`: el tamaño en píxeles: 320 x 256 es PAL de baja resolución, 640 x 256 la de alta.
- `depth`: la profundidad, como en `screen_open`.
- `title`: el título.

Abre una pantalla de ese tamaño; el sistema elige el modo que mejor le cuadra (sin HAM ni medio brillo). Devuelve
`false` si no se pudo abrir.

Ver también: [`screen_open`](#screen_open), [`screen_close`](#screen_close), [`gfx_rgb`](#gfx_rgb).

<a id="screen_open_mode"></a>

#### [`screen_open_mode(mode, width, height, depth, title)`](#input_functions_table) → `Bool` · [índice](#indice)

- `mode`: el modo exacto: el de `dialog_screen_mode` (`screen_mode_id`), o uno conocido: 0x21000 PAL baja
  resolución, 0x29000 PAL alta.
- `width`, `height`, `depth`: tamaño y profundidad.
- `title`: el título.

Abre la pantalla en ese modo. Devuelve `false` si el modo no existe en esta máquina, no admite esa profundidad o ya
hay una pantalla abierta.

Ver también: [`dialog_screen_mode`](#dialog_screen_mode), [`screen_open_custom`](#screen_open_custom).

<a id="screen_visitors"></a>

#### [`screen_visitors()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve cuántas ventanas y bloqueos de otros programas hay en la pantalla pública del programa
(`screen_clone_wb`); una ventana de MUI puede contar dos. 0 si no hay ninguno o no hay pantalla pública.

Ver también: [`screen_clone_wb`](#screen_clone_wb).

<a id="screen_width"></a>

#### [`screen_width()`](#input_functions_table) → `Int` · [índice](#indice)

Devuelve el ancho en píxeles de la pantalla propia o, si no hay, de la pantalla de la ventana actual. Sin ninguna, el de la pantalla pública donde se abriría una ventana (el Workbench, por lo general): sirve para medir una ventana antes de abrirla.

Ver también: [`screen_height`](#screen_height).

<a id="wait_click"></a>

#### [`wait_click()`](#input_functions_table) → `Int` · [índice](#indice)

Espera a que se pulse y se suelte un botón del ratón, en cualquier sitio de la pantalla. Mira el ratón 50 veces
por segundo. Devuelve 1. En un programa con ventana, `On Click` dice además dónde fue.

Ver también: [`mouse_button`](#mouse_button), [`wait_key`](#wait_key).

<a id="wait_key"></a>

#### [`wait_key()`](#input_functions_table) → `Int` · [índice](#indice)

Espera a que se pulse una tecla en la ventana actual y devuelve su código en bruto. Los demás mensajes de la
ventana (el botón de cerrar, por ejemplo) se pierden mientras espera. Sin ventana, espera un segundo y devuelve 0.

Ver también: [`key_wait`](#key_wait), [`wait_click`](#wait_click).

<a id="window_check_close"></a>

#### [`window_check_close()`](#input_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si se pulsó el botón de cerrar de la ventana actual desde la última vez que se miró, sin esperar.
Para un bucle propio, sin `EventLoop`: `while not window_check_close()`.

Ver también: [`close_window`](#close_window), [`key_get`](#key_get).

[Volver al índice](#indice)

<a id="siminput_functions"></a>

### Simular teclado y ratón

Teclas y clics de mentira, como si los hiciera el usuario, por el `input.device` del sistema: van a la ventana
activa, sea del programa o de otro. Sirven para probar un programa solo (los tests de Forja y de Dash los usan) y
para automatizar otros. Las coordenadas cuentan desde la esquina de fuera de la ventana activa, con los bordes.

**Ejemplo** (`tests/test_doc_otros.dash`, que también es un test: se prueba con los demás):

```dash
# Manejar una ventana como un usuario: buscarla por su título, hacer clic en un campo y escribir en él, y verla en
# la lista de ventanas del Workbench.

Main
    v = window_create("Prueba de entrada", 40, 40, 260, 60, 8)
    campo = textfield_create(v, 10, 10, 200, 0, 40)
    time_delay(25)

    w = window_find("Prueba de")                   # vale el principio del título
    Print "encontrada: #{w != 0}"
    window_found_activate(w)                       # los input_* van a la ventana activa
    bl = window_found_box(w, 4)                    # sus bordes: input_click cuenta desde fuera
    bt = window_found_box(w, 5)
    input_click(bl + 20, bt + 15, 0)               # en el campo
    input_text("hola Amiga")
    input_key(0x44, 0)                             # Return
    time_delay(10)
    Print "escrito: " + textfield_get(campo)

    esta = false
    n = wm_read()
    i = 0
    while i < n
        if wm_title(i) == "Prueba de entrada"
            esta = true
        end
        i = i + 1
    end
    Print "en la lista del Workbench: #{esta}"
    window_close(v)
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="siminput_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`input_active_title()`](#input_active_title) | String | El título de la ventana activa ("" si no hay): para esperar a la del programa que se prueba |  |
| [`input_button(button, down)`](#input_button) | — | Pulsa (down true) o suelta un botón del ratón donde está el puntero: 1 izquierdo, 2 derecho (menús, un menú contextual), 3 central |  |
| [`input_click(x, y, qualifiers)`](#input_click) | — | Clic con el botón izquierdo en (x, y) desde la esquina de la ventana activa, con las teclas 1 Mayúsculas, 2 Ctrl, 4 Alt (Amiga + clic es del sistema) |  |
| [`input_drag(x1, y1, x2, y2)`](#input_drag) | — | Pulsa el botón izquierdo en (x1, y1), lo lleva pulsado a (x2, y2) y lo suelta (desde la esquina de la ventana activa) |  |
| [`input_key(code, qualifiers)`](#input_key) | — | Pulsa y suelta una tecla en bruto en la ventana activa (0x44 Return, 0x45 Esc, 0x4C arriba, 0x4D abajo, 0x4E derecha, 0x4F izquierda, 0x41 Retroceso), con las teclas 1 Mayúsculas, 2 Ctrl, 4 Alt, 8 Amiga (sumadas) pulsadas alrededor |  |
| [`input_menu(menu, item, hold)`](#input_menu) | Bool | Elige con el ratón, como un usuario, la opción item (desde 0, separadores incluidos) del menú menu (desde 0) de la ventana activa: el botón derecho en su título, hasta la opción, hold tics (1/50 s) pulsado, y suelta; false si no hay esa opción. También con MUI |  |
| [`input_move(x, y)`](#input_move) | — | Lleva el puntero a (x, y) desde la esquina de la ventana activa |  |
| [`input_move_screen(x, y, buttons)`](#input_move_screen) | — | Lleva el puntero a (x, y) de la pantalla de píxel en píxel con botones pulsados (1 izquierdo, 2 derecho, 0 ninguno): los menús de MUI lo siguen |  |
| [`input_qualifiers()`](#input_qualifiers) | Int | Las teclas pulsadas ahora (PeekQualifier de input.device): 1, 2 Mayúsculas; 8 Ctrl; 16, 32 Alt; 64, 128 Amiga; 0 si no se puede abrir input.device |  |
| [`input_text(text)`](#input_text) | — | Escribe un texto en la ventana activa con el mapa de teclado ("=SUM(A1:A3)"); lo que el mapa no puede escribir se queda fuera |  |

<a id="input_active_title"></a>

#### [`input_active_title()`](#siminput_functions_table) → `String` · [índice](#indice)

Devuelve el título de la ventana activa, o `""`. Para esperar a que se abra la del programa que se prueba.

Ver también: [`window_find`](#window_find).

<a id="input_button"></a>

#### [`input_button(button, down)`](#siminput_functions_table) · [índice](#indice)

- `button`: 1 izquierdo, 2 derecho (los menús), 3 central.
- `down`: `true` lo pulsa, `false` lo suelta.

Donde esté el puntero. Para mantener abierto un menú mientras se mueve el puntero.

Ver también: [`input_menu`](#input_menu).

<a id="input_click"></a>

#### [`input_click(x, y, qualifiers)`](#siminput_functions_table) · [índice](#indice)

- `x`, `y`: el punto, desde la esquina de fuera de la ventana activa (con los bordes).
- `qualifiers`: las teclas pulsadas durante el clic: 1 Mayúsculas, 2 Ctrl, 4 Alt.

Hace un clic con el botón izquierdo. Para dar en un gadget de otro programa, `gadget_x` y `gadget_y` dicen dónde.

Ver también: [`input_drag`](#input_drag), [`gadget_x`](#gadget_x).

<a id="input_drag"></a>

#### [`input_drag(x1, y1, x2, y2)`](#siminput_functions_table) · [índice](#indice)

- `x1`, `y1`: donde se pulsa.
- `x2`, `y2`: donde se suelta.

Arrastra con el botón izquierdo, desde la esquina de la ventana activa.

Ver también: [`input_click`](#input_click).

<a id="input_key"></a>

#### [`input_key(code, qualifiers)`](#siminput_functions_table) · [índice](#indice)

- `code`: el código en bruto de la tecla (0x44 Return, 0x45 Esc, 0x4C arriba...). 0x7A y 0x7B son la rueda del ratón, arriba y
  abajo.
- `qualifiers`: las teclas que van pulsadas alrededor: 1 Mayúsculas, 2 Ctrl, 4 Alt, 8 Amiga, sumadas; 0 ninguna.

Pulsa y suelta la tecla en la ventana activa.

Ver también: [`input_text`](#input_text), [`key_text`](#key_text).

<a id="input_menu"></a>

#### [`input_menu(menu, item, hold)`](#siminput_functions_table) → `Bool` · [índice](#indice)

- `menu`: el menú, desde 0.
- `item`: la opción, desde 0, contando los separadores.
- `hold`: cuántos tics (1/50 s) se queda pulsado antes de soltar.

Elige esa opción del menú de la ventana activa con el ratón, como un usuario. Devuelve `false` si no hay esa opción.
Vale también con MUI: busca los menús ya abiertos (MUI 4 y 5 los hacen al pulsar el botón derecho).

Ver también: [`input_button`](#input_button).

<a id="input_move"></a>

#### [`input_move(x, y)`](#siminput_functions_table) · [índice](#indice)

- `x`, `y`: el punto, desde la esquina de la ventana activa.

Lleva allí el puntero.

Ver también: [`input_click`](#input_click).

<a id="input_move_screen"></a>

#### [`input_move_screen(x, y, buttons)`](#siminput_functions_table) · [índice](#indice)

- `x`, `y`: el punto en la pantalla.
- `buttons`: los botones pulsados durante el camino: 1 izquierdo, 2 derecho, 0 ninguno.

Lleva el puntero píxel a píxel, para que lo sigan los menús de MUI.

Ver también: [`input_move`](#input_move).

<a id="input_qualifiers"></a>

#### [`input_qualifiers()`](#siminput_functions_table) → `Int` · [índice](#indice)

Devuelve las teclas pulsadas ahora, sumadas: 1 y 2 Mayúsculas, 8 Ctrl, 16 y 32 Alt, 64 y 128 Amiga (izquierda y derecha); 0 si no se puede.

Ver también: [`input_key`](#input_key).

<a id="input_text"></a>

#### [`input_text(text)`](#siminput_functions_table) · [índice](#indice)

- `text`: el texto.

Lo escribe en la ventana activa con el mapa de teclado; lo que el mapa no puede escribir se queda fuera.

Ver también: [`input_key`](#input_key).

[Volver al índice](#indice)

<a id="tema_ficheros"></a>

## Ficheros

<a id="dos_functions"></a>

### Ficheros (DOS)

Ficheros y cajones con la `dos.library`: abrir, leer, escribir, copiar, borrar, listar un cajón.

**Lo más sencillo primero.** Para un fichero de texto entero no hace falta abrirlo: `file_read_text(ruta)` lo
devuelve como un texto (o `nil` si no se puede leer) y `file_write_text(ruta, texto)` lo escribe (grupo Texto).
Con `str_split(texto, "\n")` salen las líneas. Para datos binarios enteros, `file_load` y `file_save` con un búfer.

**Abrir y cerrar.** Para leer o escribir por partes:

1. `f = file_open(ruta, modo)`: 1005 para leer un fichero que existe, 1006 para crear uno nuevo (si existía, lo
   vacía), 1004 para leer y escribir uno que existe. Devuelve 0 si no se puede.
2. Leer o escribir: por bytes (`file_read_byte`), por líneas (`file_read_line`, `file_write_line`) o por bloques
   con un búfer (`file_read`, `file_write`).
3. `file_close(f)`. Lo que se escribió no está seguro en el disco hasta cerrarlo.

**Rutas.** Como en AmigaOS: `"RAM:notas.txt"`, `"DH0:Proyectos/juego/nivel1.map"`, `"PROGDIR:datos"` (el cajón del
programa). Una ruta sin volumen cuenta desde el cajón actual. Las mayúsculas no importan.

**Con búfer y sin él.** Las funciones de bytes y líneas (`file_read_byte`, `file_read_line`, `file_write_byte`,
`file_write_line`, `file_print`) usan un búfer de la `dos.library`, rápidas para cosas pequeñas. `file_read` y
`file_write` van directas. No las mezcles en el mismo fichero sin un `file_seek` entre medias.

**Ejemplo** (`tests/test_doc_ficheros.dash`, que también es un test: se prueba con los demás):

```dash
# Ficheros: escribir unas líneas, leerlas una a una, mirar un cajón, renombrar y borrar.

Main
    cajon = "RAM:Prueba"
    dir_create(cajon)
    ruta = cajon + "/notas.txt"

    f = file_open(ruta, 1006)                  # nuevo
    if f == 0
        Print "no se pudo crear " + ruta
        return
    end
    file_write_line(f, "uno")
    file_write_line(f, "dos")
    file_write_line(f, "tres")
    file_close(f)

    f = file_open(ruta, 1005)                  # leer
    linea = buffer_alloc(80)
    n = 0
    segunda = ""
    l = file_read_line(f, linea, 80)
    while l != nil
        n = n + 1
        if n == 2
            segunda = str_trim(l)              # la línea trae su salto al final
        end
        l = file_read_line(f, linea, 80)
    end
    file_seek(f, 0, -1)                        # al principio
    primera = file_read_byte(f)
    file_close(f)
    buffer_free(linea)
    Print "#{n} lineas, la segunda: #{segunda}"
    Print "notas.txt pesa #{file_size(ruta)} bytes"

    copia = cajon + "/copia.txt"
    file_copy(ruta, copia)
    total = dir_read(cajon)
    Print "Prueba: #{total} entradas"
    i = 0
    while i < total
        Print "- #{dir_entry_name(i)} #{dir_entry_size(i)}"
        i = i + 1
    end
    Print "en el principio otra vez: #{str_char(primera)}"

    Print "borrados: #{file_delete(ruta)} #{file_delete(copia)} #{file_delete(cajon)}"
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="dos_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`console_read(buffer, maxlen)`](#console_read) | Int | Lee de la consola |  |
| [`console_read_line()`](#console_read_line) | String | Una línea de la entrada del Shell como texto, sin el salto de línea: "" si está vacía, nil al final de la entrada (sin límite de largo) |  |
| [`console_write(str)`](#console_write) | — | Escribe en la consola (sin búfer) |  |
| [`dir_change(path)`](#dir_change) | Bool | Cambia el cajón actual |  |
| [`dir_create(path)`](#dir_create) | Bool | Crea un cajón |  |
| [`dir_current()`](#dir_current) | String | El nombre entero del cajón actual ("Ram Disk:"...) |  |
| [`dir_entry_comment(i)`](#dir_entry_comment) | String | El comentario (nota) de la entrada i del último dir_read; "" si no tiene |  |
| [`dir_entry_date(i)`](#dir_entry_date) | Int | La fecha de la entrada i del último dir_read, como time_unix: segundos desde el 1 de enero de 1970 |  |
| [`dir_entry_is_dir(i)`](#dir_entry_is_dir) | Bool | Verdadero si la entrada i del último dir_read es un cajón |  |
| [`dir_entry_name(i)`](#dir_entry_name) | String | El nombre de la entrada i (desde 0) del último dir_read; "" si no la hay |  |
| [`dir_entry_protection(i)`](#dir_entry_protection) | Int | Los bits de protección de la entrada i del último dir_read, como los guarda el sistema de ficheros (0-3 d e w r puestos: no se permite; 4 a, 5 p, 6 s, 7 h); -1 si no la hay |  |
| [`dir_entry_size(i)`](#dir_entry_size) | Int | El tamaño en bytes de la entrada i del último dir_read (0 si es un cajón) |  |
| [`dir_read(path)`](#dir_read) | Int | Lee lo que hay en un cajón, por orden de nombre (sin mirar mayúsculas): cuántas entradas, -1 si no es un cajón que se pueda leer. dir_entry_name y las demás las leen, hasta el siguiente dir_read |  |
| [`file_close(handle)`](#file_close) | — | Cierra un fichero |  |
| [`file_comment(path)`](#file_comment) | String | El comentario (nota) de un fichero o cajón; "" si no tiene o no se puede leer |  |
| [`file_copy(src, dest)`](#file_copy) | Bool | Copia un fichero |  |
| [`file_copy_attrs(src, dest)`](#file_copy_attrs) | Bool | Da a dest los bits de protección, el comentario y la fecha de src (una copia igual que el original); false si alguno no se pudo poner |  |
| [`file_copy_begin(src, dest)`](#file_copy_begin) | Int | Empieza a copiar un fichero a trozos (file_copy_step, file_copy_end), para enseñar cómo va y poder parar: su número (1-8), 0 si no se puede (dest se reemplaza) |  |
| [`file_copy_end(n, keep)`](#file_copy_end) | Bool | Acaba la copia n: con keep true y la copia entera, la copia se queda con los bits, el comentario y la fecha del original (true); si no, se borra lo copiado (false) |  |
| [`file_copy_step(n, most)`](#file_copy_step) | Int | Copia hasta most bytes más de la copia n: cuántos copió, 0 cuando ha acabado, -1 si hubo un error |  |
| [`file_date(path)`](#file_date) | Int | La fecha del último cambio de un fichero o cajón, como time_unix; 0 si no se puede leer |  |
| [`file_delete(filename)`](#file_delete) | Bool | Borra un fichero |  |
| [`file_eof(handle)`](#file_eof) | Bool | True al final del fichero (mira el byte siguiente sin gastarlo) |  |
| [`file_exists(filename)`](#file_exists) | Bool | Mira si existe un fichero |  |
| [`file_load(filename, buffer, maxsize)`](#file_load) | Int | Carga un fichero entero en un búfer: los bytes leídos, o -1 |  |
| [`file_open(filename, mode)`](#file_open) | Int | Abre un fichero (modo: 1005 leer, 1006 nuevo, 1004 leer y escribir; 0 si no se puede) |  |
| [`file_pos(handle)`](#file_pos) | Int | El sitio actual en el fichero |  |
| [`file_print(handle, str)`](#file_print) | — | Escribe un texto en un fichero |  |
| [`file_protection(path)`](#file_protection) | Int | Los bits de protección de un fichero o cajón, como los guarda el sistema de ficheros (0-3 d e w r puestos: no se permite; 4 a, 5 p, 6 s, 7 h); -1 si no se puede leer |  |
| [`file_read(handle, buffer, length)`](#file_read) | Int | Lee bytes en un búfer |  |
| [`file_read_byte(handle)`](#file_read_byte) | Int | Lee un byte |  |
| [`file_read_line(handle, buffer, maxlen)`](#file_read_line) | String | Lee una línea en un búfer |  |
| [`file_rename(oldname, newname)`](#file_rename) | Bool | Cambia el nombre de un fichero |  |
| [`file_save(filename, buffer, size)`](#file_save) | Int | Guarda un búfer en un fichero: los bytes escritos |  |
| [`file_seek(handle, position, mode)`](#file_seek) | Int | Va a un sitio del fichero (modo: OFFSET_BEGINNING, OFFSET_CURRENT, OFFSET_END) |  |
| [`file_set_comment(path, text)`](#file_set_comment) | Bool | Pone el comentario (nota) de un fichero o cajón (hasta 79 letras; "" lo quita); false si no pudo |  |
| [`file_set_date(path, t)`](#file_set_date) | Bool | Pone la fecha de un fichero o cajón (como time_unix); false si no pudo |  |
| [`file_set_protection(path, bits)`](#file_set_protection) | Bool | Pone los bits de protección de un fichero o cajón (como los da file_protection); false si no pudo |  |
| [`file_size(filename)`](#file_size) | Int | El tamaño de un fichero |  |
| [`file_write(handle, buffer, length)`](#file_write) | Int | Escribe bytes de un búfer |  |
| [`file_write_byte(handle, byte)`](#file_write_byte) | Int | Escribe un byte |  |
| [`file_write_line(handle, str)`](#file_write_line) | Int | Escribe un texto y un salto de línea (0 bien, -1 error) |  |
| [`path_free_kb(path)`](#path_free_kb) | Int | El espacio libre en KB del volumen donde está un fichero, cajón o asignación (SYS:, PROGDIR:, RAM:T/...); -1 si no se encuentra o no se puede leer |  |

<a id="console_read"></a>

#### [`console_read(buffer, maxlen)`](#dos_functions_table) → `Int` · [índice](#indice)

- `buffer`: dónde se lee.
- `maxlen`: cuántos bytes como mucho.

Lee de la entrada del programa: el Shell, o lo que llegue con `<`. En el Shell espera a que se pulse Return y
devuelve cuántos bytes leyó, con el salto de línea; 0 al final de la entrada. Para tener la línea ya como texto,
`console_read_line`.

Ver también: [`console_read_line`](#console_read_line), [`console_write`](#console_write).

<a id="console_read_line"></a>

#### [`console_read_line()`](#dos_functions_table) → `String` · [índice](#indice)

Lee una línea de la entrada del programa: el Shell, o lo que llegue con `<`. En el Shell espera a que se pulse
Return. Devuelve la línea como texto, sin el salto de línea: `""` si la línea está vacía y `nil` al final de la
entrada (Ctrl-\\ en la consola, o el final del fichero), para poder distinguirlos. No tiene límite de largo.
Lo escrito con `Print` sale antes de esperar. Lo pidió Ferrán García.

```dash
console_write("¿Cómo te llamas? ")
nombre = console_read_line()
while nombre != nil
    Print "Hola, #{nombre}"
    nombre = console_read_line()
end
```

Ver también: [`console_read`](#console_read), [`console_write`](#console_write).

<a id="console_write"></a>

#### [`console_write(str)`](#dos_functions_table) · [índice](#indice)

- `str`: el texto.

Lo escribe en la salida del programa, sin salto de línea y sin búfer: sale al momento. Para una línea, `Print`.

Ver también: [`console_read`](#console_read), [`console_read_line`](#console_read_line).

<a id="dir_change"></a>

#### [`dir_change(path)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `path`: el cajón.

Lo hace el cajón actual: las rutas sin volumen cuentan desde él. Devuelve `false` si no existe. Al acabar el
programa se deja el cajón de antes.

Ver también: [`dir_current`](#dir_current).

<a id="dir_create"></a>

#### [`dir_create(path)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `path`: la ruta del cajón nuevo.

Lo crea. Devuelve `false` si no pudo o ya existía. No crea los de encima.

Ver también: [`dir_read`](#dir_read), [`dir_change`](#dir_change).

<a id="dir_current"></a>

#### [`dir_current()`](#dos_functions_table) → `String` · [índice](#indice)

Devuelve la ruta entera del cajón actual, con el nombre del volumen: `"Ram Disk:"`, `"Work:Proyectos"`.

Ver también: [`dir_change`](#dir_change).

<a id="dir_entry_comment"></a>

#### [`dir_entry_comment(i)`](#dos_functions_table) → `String` · [índice](#indice)

- `i`: la entrada, desde 0.

Devuelve su comentario (la nota de `FileNote`); `""` si no tiene.

Ver también: [`dir_read`](#dir_read), [`file_comment`](#file_comment).

<a id="dir_entry_date"></a>

#### [`dir_entry_date(i)`](#dos_functions_table) → `Int` · [índice](#indice)

- `i`: la entrada, desde 0.

Devuelve la fecha de su último cambio en segundos desde el 1 de enero de 1970, como `time_unix`. 0 si no hay
entrada `i`.

Ver también: [`dir_read`](#dir_read), [`time_unix`](#time_unix).

<a id="dir_entry_is_dir"></a>

#### [`dir_entry_is_dir(i)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `i`: la entrada, desde 0.

Devuelve `true` si es un cajón.

Ver también: [`dir_read`](#dir_read).

<a id="dir_entry_name"></a>

#### [`dir_entry_name(i)`](#dos_functions_table) → `String` · [índice](#indice)

- `i`: la entrada, desde 0.

Devuelve su nombre, sin la ruta; `""` si no hay entrada `i`.

Ver también: [`dir_read`](#dir_read).

<a id="dir_entry_protection"></a>

#### [`dir_entry_protection(i)`](#dos_functions_table) → `Int` · [índice](#indice)

- `i`: la entrada, desde 0.

Devuelve sus bits de protección tal como los guarda el sistema de ficheros: los bits 0 a 3 (d borrar, e ejecutar,
w escribir, r leer) puestos quieren decir que eso **no** se permite; 4 a (archivado), 5 p (puro), 6 s (guion),
7 h (oculto). -1 si no hay entrada `i`. Para un explorador de ficheros, como `List`.

Ver también: [`dir_read`](#dir_read), [`file_protection`](#file_protection).

<a id="dir_entry_size"></a>

#### [`dir_entry_size(i)`](#dos_functions_table) → `Int` · [índice](#indice)

- `i`: la entrada, desde 0.

Devuelve su tamaño en bytes; 0 si es un cajón.

Ver también: [`dir_read`](#dir_read).

<a id="dir_read"></a>

#### [`dir_read(path)`](#dos_functions_table) → `Int` · [índice](#indice)

- `path`: el cajón.

Lee lo que hay en él, ordenado por nombre sin mirar mayúsculas, y devuelve cuántas entradas tiene; -1 si no es un
cajón que se pueda leer. Después, `dir_entry_name(i)` y las demás dan cada entrada, de 0 a la cuenta menos uno,
hasta el siguiente `dir_read`.

Ver también: [`dir_entry_name`](#dir_entry_name), [`dir_entry_is_dir`](#dir_entry_is_dir), [`dir_entry_size`](#dir_entry_size), [`dir_entry_date`](#dir_entry_date).

<a id="file_close"></a>

#### [`file_close(handle)`](#dos_functions_table) · [índice](#indice)

- `handle`: el fichero de `file_open`.

Cierra el fichero y escribe en el disco lo que quedaba en el búfer. Hay que cerrarlo siempre: un fichero abierto
queda bloqueado para los demás programas.

Ver también: [`file_open`](#file_open).

<a id="file_comment"></a>

#### [`file_comment(path)`](#dos_functions_table) → `String` · [índice](#indice)

- `path`: el fichero o cajón.

Devuelve su comentario (la nota de `FileNote`); `""` si no tiene o no se puede leer.

Ver también: [`file_set_comment`](#file_set_comment), [`dir_entry_comment`](#dir_entry_comment).

<a id="file_copy"></a>

#### [`file_copy(src, dest)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `src`: el fichero que se copia.
- `dest`: la copia; si existía, se reemplaza.

Devuelve `true` si copió todo.

Ver también: [`file_rename`](#file_rename).

<a id="file_copy_attrs"></a>

#### [`file_copy_attrs(src, dest)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `src`: el original.
- `dest`: la copia.

Da a `dest` los bits de protección, el comentario y la fecha de `src`, para que la copia quede igual que el
original (como `Copy CLONE`). Devuelve `false` si alguno no se pudo poner.

Ver también: [`file_copy`](#file_copy), [`file_copy_begin`](#file_copy_begin).

<a id="file_copy_begin"></a>

#### [`file_copy_begin(src, dest)`](#dos_functions_table) → `Int` · [índice](#indice)

- `src`: el fichero que se copia.
- `dest`: la copia; si existía, se reemplaza.

Empieza a copiar a trozos: entre un trozo y otro se puede enseñar cómo va y dejarlo a medias. Devuelve el número
de la copia (1 a 8; caben 8 a la vez), o 0 si no se puede abrir alguno de los dos.

```dash
n = file_copy_begin("DH0:grande.lha", "RAM:grande.lha")
total = file_size("DH0:grande.lha")
hecho = 0
paso = file_copy_step(n, 65536)
while paso > 0 and not parar
    hecho = hecho + paso
    Print "#{hecho * 100 / total} %"
    paso = file_copy_step(n, 65536)
end
ok = file_copy_end(n, paso == 0)    # entera: se queda; si no, se borra
```

Ver también: [`file_copy_step`](#file_copy_step), [`file_copy_end`](#file_copy_end), [`file_copy`](#file_copy).

<a id="file_copy_end"></a>

#### [`file_copy_end(n, keep)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `n`: la copia de `file_copy_begin`.
- `keep`: `true` para quedársela.

Cierra los dos ficheros. Con `keep` y la copia entera, la copia se queda con los bits, el comentario y la fecha del
original y devuelve `true`; si no (cancelada, a medias o con error), borra lo copiado y devuelve `false`. Las que
queden abiertas al acabar el programa se borran.

Ver también: [`file_copy_begin`](#file_copy_begin), [`file_copy_step`](#file_copy_step).

<a id="file_copy_step"></a>

#### [`file_copy_step(n, most)`](#dos_functions_table) → `Int` · [índice](#indice)

- `n`: la copia de `file_copy_begin`.
- `most`: cuántos bytes como mucho en este trozo.

Devuelve cuántos copió; 0 cuando ya está entera; -1 si hubo un error (disco lleno...).

Ver también: [`file_copy_begin`](#file_copy_begin), [`file_copy_end`](#file_copy_end).

<a id="file_date"></a>

#### [`file_date(path)`](#dos_functions_table) → `Int` · [índice](#indice)

- `path`: el fichero o cajón.

Devuelve la fecha de su último cambio, como `time_unix`; 0 si no se puede leer.

Ver también: [`file_set_date`](#file_set_date), [`dir_entry_date`](#dir_entry_date).

<a id="file_delete"></a>

#### [`file_delete(filename)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `filename`: la ruta.

Borra el fichero, o el cajón si está vacío. Devuelve `false` si no pudo: no existe, está abierto, está protegido.

Ver también: [`file_rename`](#file_rename).

<a id="file_eof"></a>

#### [`file_eof(handle)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `handle`: el fichero.

Devuelve `true` si ya no quedan bytes. Mira el siguiente sin gastarlo, así que se puede preguntar antes de cada
lectura: `while not file_eof(f)`.

Ver también: [`file_read_byte`](#file_read_byte).

<a id="file_exists"></a>

#### [`file_exists(filename)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `filename`: la ruta.

Devuelve `true` si existe, sea fichero o cajón.

Ver también: [`file_size`](#file_size).

<a id="file_load"></a>

#### [`file_load(filename, buffer, maxsize)`](#dos_functions_table) → `Int` · [índice](#indice)

- `filename`: la ruta.
- `buffer`: un búfer de `buffer_alloc`.
- `maxsize`: su tamaño.

Carga el fichero entero en el búfer. Devuelve los bytes leídos, o -1 si no existe o no cabe (`file_size` dice
cuánto hace falta).

Ver también: [`file_save`](#file_save), [`file_size`](#file_size), [`file_read_text`](#file_read_text).

<a id="file_open"></a>

#### [`file_open(filename, mode)`](#dos_functions_table) → `Int` · [índice](#indice)

- `filename`: la ruta.
- `mode`: 1005 = leer uno que existe; 1006 = crear uno nuevo, vaciándolo si existía; 1004 = leer y escribir uno
  que existe, empezando por el principio.

Devuelve el fichero abierto, un número que se pasa a las demás funciones, o 0 si no se pudo: no existe, el cajón
no existe, el disco está protegido. Con 1006 y 1004, otro programa no puede abrirlo a la vez.

Ver también: [`file_close`](#file_close), [`file_read_line`](#file_read_line), [`file_read_text`](#file_read_text).

<a id="file_pos"></a>

#### [`file_pos(handle)`](#dos_functions_table) → `Int` · [índice](#indice)

- `handle`: el fichero.

Devuelve el sitio actual, en bytes desde el principio.

Ver también: [`file_seek`](#file_seek).

<a id="file_print"></a>

#### [`file_print(handle, str)`](#dos_functions_table) · [índice](#indice)

- `handle`: el fichero.
- `str`: el texto.

Escribe el texto tal cual, sin salto de línea.

Ver también: [`file_write_line`](#file_write_line).

<a id="file_protection"></a>

#### [`file_protection(path)`](#dos_functions_table) → `Int` · [índice](#indice)

- `path`: el fichero o cajón.

Devuelve sus bits de protección (como `dir_entry_protection`); -1 si no existe o no se puede leer.

```dash
p = file_protection("RAM:hola")
if p & 4 != 0
    Print "no se puede escribir"
    ok = file_set_protection("RAM:hola", p - 4)   # que se pueda
end
```

Ver también: [`file_set_protection`](#file_set_protection), [`dir_entry_protection`](#dir_entry_protection).

<a id="file_read"></a>

#### [`file_read(handle, buffer, length)`](#dos_functions_table) → `Int` · [índice](#indice)

- `handle`: el fichero.
- `buffer`: dónde se leen los bytes.
- `length`: cuántos, como mucho; el búfer tiene que tener sitio.

Devuelve cuántos bytes leyó: menos que `length` cerca del final, 0 al final y -1 si hubo un error.

Ver también: [`file_write`](#file_write), [`file_load`](#file_load), [`buffer_get_byte`](#buffer_get_byte).

<a id="file_read_byte"></a>

#### [`file_read_byte(handle)`](#dos_functions_table) → `Int` · [índice](#indice)

- `handle`: el fichero.

Devuelve el siguiente byte, de 0 a 255, o -1 al final del fichero.

Ver también: [`file_eof`](#file_eof), [`file_read`](#file_read).

<a id="file_read_line"></a>

#### [`file_read_line(handle, buffer, maxlen)`](#dos_functions_table) → `String` · [índice](#indice)

- `handle`: el fichero.
- `buffer`: un búfer de `buffer_alloc` donde se lee la línea.
- `maxlen`: su tamaño en bytes; una línea más larga sale en trozos.

Devuelve la siguiente línea, con su `"\n"` al final (`str_trim` lo quita), o `nil` al final del fichero. Lo que
devuelve vive en el búfer hasta la siguiente lectura; guardarlo en una variable hace una copia.

Ver también: [`file_write_line`](#file_write_line), [`file_read_text`](#file_read_text), [`buffer_alloc`](#buffer_alloc).

<a id="file_rename"></a>

#### [`file_rename(oldname, newname)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `oldname`, `newname`: la ruta de antes y la nueva.

Cambia el nombre o lo mueve a otro cajón del mismo disco. Devuelve `false` si no pudo; entre discos distintos no
se puede: `file_copy` y luego `file_delete`.

Ver también: [`file_copy`](#file_copy), [`file_delete`](#file_delete).

<a id="file_save"></a>

#### [`file_save(filename, buffer, size)`](#dos_functions_table) → `Int` · [índice](#indice)

- `filename`: la ruta; si existía, se reemplaza.
- `buffer`: los bytes.
- `size`: cuántos.

Guarda el búfer como el fichero entero. Devuelve los bytes escritos: si no es `size`, falló (0 si no pudo crearlo).

Ver también: [`file_load`](#file_load), [`file_write_text`](#file_write_text).

<a id="file_seek"></a>

#### [`file_seek(handle, position, mode)`](#dos_functions_table) → `Int` · [índice](#indice)

- `handle`: el fichero.
- `position`: cuántos bytes.
- `mode`: desde dónde: -1 = el principio, 0 = el sitio actual, 1 = el final. Dash no tiene las constantes
  `OFFSET_*`: se pone el número.

Lleva el sitio de lectura y escritura a esa posición: `file_seek(f, 0, -1)` vuelve al principio. Devuelve el
sitio de antes, o -1 si no pudo.

Ver también: [`file_pos`](#file_pos).

<a id="file_set_comment"></a>

#### [`file_set_comment(path, text)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `path`: el fichero o cajón.
- `text`: el comentario, hasta 79 letras; `""` lo quita.

Lo pone, como `FileNote`. Devuelve `false` si no pudo.

Ver también: [`file_comment`](#file_comment).

<a id="file_set_date"></a>

#### [`file_set_date(path, t)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `path`: el fichero o cajón.
- `t`: la fecha, como `time_unix`.

La pone, como `SetDate`. Devuelve `false` si no pudo.

Ver también: [`file_date`](#file_date).

<a id="file_set_protection"></a>

#### [`file_set_protection(path, bits)`](#dos_functions_table) → `Bool` · [índice](#indice)

- `path`: el fichero o cajón.
- `bits`: los bits, como los da `file_protection`.

Los pone, como `Protect`. Devuelve `false` si no pudo.

Ver también: [`file_protection`](#file_protection).

<a id="file_size"></a>

#### [`file_size(filename)`](#dos_functions_table) → `Int` · [índice](#indice)

- `filename`: la ruta.

Devuelve el tamaño en bytes, sin abrirlo, o -1 si no existe.

Ver también: [`file_exists`](#file_exists), [`dir_entry_size`](#dir_entry_size).

<a id="file_write"></a>

#### [`file_write(handle, buffer, length)`](#dos_functions_table) → `Int` · [índice](#indice)

- `handle`: el fichero.
- `buffer`: los bytes.
- `length`: cuántos.

Devuelve cuántos bytes escribió; menos que `length`, o -1, es un error.

Ver también: [`file_read`](#file_read), [`file_save`](#file_save).

<a id="file_write_byte"></a>

#### [`file_write_byte(handle, byte)`](#dos_functions_table) → `Int` · [índice](#indice)

- `handle`: el fichero.
- `byte`: el byte, de 0 a 255.

Devuelve el byte escrito, o -1 si hubo un error.

Ver también: [`file_read_byte`](#file_read_byte), [`file_write`](#file_write).

<a id="file_write_line"></a>

#### [`file_write_line(handle, str)`](#dos_functions_table) → `Int` · [índice](#indice)

- `handle`: el fichero.
- `str`: el texto.

Escribe el texto y un salto de línea. Devuelve 0 si fue bien y -1 si hubo un error (el disco lleno).

Ver también: [`file_print`](#file_print), [`file_read_line`](#file_read_line), [`file_write_text`](#file_write_text).

<a id="path_free_kb"></a>

#### [`path_free_kb(path)`](#dos_functions_table) → `Int` · [índice](#indice)

- `path`: un fichero, un cajón o una asignación (`SYS:`, `PROGDIR:`, `RAM:T/`...).

Devuelve el espacio libre en KB del volumen donde está, como lo da `Info`; -1 si no existe o no se puede leer. No pide
que se meta un disco. Sirve para no empezar a copiar o instalar algo que no cabe.

```dash
libre = path_free_kb("SYS:")
if libre >= 0 and libre < 2048
    Print "Hacen falta 2 MB libres en SYS:"
end
```

Ver también: [`disk_free_kb`](#disk_free_kb), [`file_size`](#file_size).

[Volver al índice](#indice)

<a id="handler_functions"></a>

### Handlers de DOS (sistemas de archivos)

Un handler de DOS es el programa que hay detrás de un dispositivo como `DF0:` o `RAM:`: el DOS le manda un paquete
por cada cosa que piden los demás programas (abrir, leer, listar un cajón...) y él contesta. Con Dash se escribe
uno compilando con `./dash --handler` (o `--gcc --handler`), o importando `lib/amiga/handler.dash`, que ya lo pide
y trae las estructuras (`DosPacket`, `FileLock`, `FileInfoBlock`, `InfoData`...), las constantes `ACTION_*` y
`ERROR_*` y ayudas para cerraduras y fechas. Se monta con una mountlist (`Handler =` o, con un dispositivo de bloques,
`FileSystem =` y `Device =`) con `GlobVec = -1`.

El esquema: `handler_ready(true, 0)` al acabar de prepararse, y un bucle con `handler_wait()`, que da cada
paquete, y `packet_reply(paquete, res1, res2)`. Sin consola: `Print` no va a ninguna parte hasta `handler_log`, y un
error de ejecución va a ese registro. Un handler no debe pedir al DOS rutas de su propio volumen (se esperaría a sí
mismo); las de otros volúmenes, sí. Si acaba (con error o no), el DOS carga una copia nueva en el siguiente acceso.
Ejemplo completo: `examples/handler_ram.dash`, un disco en memoria. Más en la sección 28 del manual.

<a id="handler_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`bstr_put(addr, text, max)`](#bstr_put) | — | Escribe text como BSTR (un byte de largo y las letras) en addr, en max bytes como mucho |  |
| `bstr_text(bptr)` | String | El texto de un BSTR, desde su BPTR ("" para 0) |  |
| `dev_actual(dev)` | Int | io_Actual de la última orden de dev (TD_CHANGESTATE: 0 con un disco dentro) |  |
| `dev_close(dev)` | — | Cierra lo que abrió dev_open (al acabar el programa, solo) |  |
| `dev_cmd(dev, command, length)` | Int | Manda una orden sin datos (TD_MOTOR, TD_CHANGESTATE, CMD_UPDATE...): 0, o el error del dispositivo; dev_actual da su resultado |  |
| `dev_open(name, unit, flags)` | Int | Abre una unidad de un dispositivo (trackdisk.device, scsi.device...) para dev_read y dev_write: su IORequest, o 0 |  |
| [`dev_read(dev, block, block_size, buf, len)`](#dev_read) | Int | Lee len bytes desde block (bloques de block_size bytes) en buf: 0, o el error del dispositivo. Pasados los 4 GB, con TD64 o NSD |  |
| `dev_write(dev, block, block_size, buf, len)` | Int | Escribe len bytes de buf desde block: 0, o el error del dispositivo |  |
| `handler_devnode()` | Int | La dirección del DeviceNode del handler |  |
| [`handler_log(path)`](#handler_log) | Bool | Print, y los errores de ejecución, van a este fichero (nunca uno del propio handler); false si no se abre |  |
| `handler_name()` | String | El nombre del dispositivo del handler, sin los dos puntos ("RAM9") |  |
| `handler_poll()` | Int | El siguiente paquete si hay uno esperando, o 0 sin esperar |  |
| `handler_port()` | Int | El puerto al que llegan los paquetes (dn_Task, y el dl_Task de los volúmenes y el fl_Task de las cerraduras) |  |
| [`handler_ready(ok, error)`](#handler_ready) | — | Contesta al paquete de arranque: true, listo para paquetes; false, con ese error, y el programa debería acabar |  |
| `handler_startup()` | Int | dn_Startup del DeviceNode del handler: con Device= en la mountlist, el BPTR de su FileSysStartupMsg (0 si el programa no es un handler) |  |
| [`handler_volume_add(name, disk_type)`](#handler_volume_add) | Int | Pone un volumen del handler en la lista del DOS (y avisa al Workbench): su DosList, 0 si no se puede |  |
| `handler_volume_remove(volume)` | — | Quita el volumen de la lista del DOS y lo libera (sin cerraduras suyas pendientes) |  |
| [`handler_wait()`](#handler_wait) | Int | Espera el siguiente paquete: su DosPacket; 0 con Ctrl-C |  |
| [`packet_reply(packet, res1, res2)`](#packet_reply) | — | Contesta a un paquete: res1 es lo que devuelve la función del DOS, res2 el error (IoErr) |  |

<a id="bstr_put"></a>

#### [`bstr_put(addr, text, max)`](#handler_functions_table) · [índice](#indice)

- `addr`: dónde escribirlo (el `fib_FileName` de un `FileInfoBlock`: `fib + offsetof(FileInfoBlock, fib_FileName)`).
- `text`: el texto.
- `max`: los bytes que hay ahí (108 para `fib_FileName`, 80 para `fib_Comment`).

Pone un byte con el largo, las letras y un 0 detrás si cabe. Un texto más largo se corta.

Ver también: `bstr_text`.

<a id="dev_read"></a>

#### [`dev_read(dev, block, block_size, buf, len)`](#handler_functions_table) → `Int` · [índice](#indice)

- `dev`: lo que dio `dev_open` (o `fssm_open()` de `lib/amiga/handler.dash`, con el dispositivo del montaje).
- `block`, `block_size`: desde qué bloque y de qué tamaño (el sitio en bytes es su producto, en 64 bits).
- `buf`, `len`: dónde dejarlo y cuántos bytes.

Devuelve 0 o el error del dispositivo. Hasta 4 GB usa `CMD_READ`; más allá, `TD_READ64` y, si el dispositivo no lo
conoce, `NSCMD_TD_READ64`. `buf` debe ser memoria que el dispositivo pueda usar (la de `buffer_alloc` vale).

Ver también: `dev_open`, `dev_write`, `dev_cmd`.

<a id="handler_log"></a>

#### [`handler_log(path)`](#handler_functions_table) → `Bool` · [índice](#indice)

- `path`: un fichero de otro volumen (`T:mi.log`); se vacía al abrirlo y se puede leer mientras el handler va.

Desde ahí, `Print` y los errores de ejecución van a ese fichero. Sin él, `Print` no va a ninguna parte y un error
abre un requester.

<a id="handler_ready"></a>

#### [`handler_ready(ok, error)`](#handler_functions_table) · [índice](#indice)

- `ok`: `true` si el handler está listo; `false` si no puede funcionar.
- `error`: con `false`, el error que verá quien lo montó (`ERROR_NO_FREE_STORE`, `ERROR_NO_DISK`...).

Contesta al paquete de arranque. Hasta entonces, quien monta el dispositivo espera, y los paquetes de los demás se
quedan en cola. Con `false`, el programa debería acabar después.

Ver también: [`handler_wait`](#handler_wait), `handler_startup`.

<a id="handler_volume_add"></a>

#### [`handler_volume_add(name, disk_type)`](#handler_functions_table) → `Int` · [índice](#indice)

- `name`: el nombre del volumen, sin los dos puntos.
- `disk_type`: lo que dirá `Info` (`ID_DOS_DISK`...).

El volumen apunta al puerto del handler, con la fecha de ahora. Se avisa al Workbench para que enseñe su icono. Al
acabar el programa, el volumen se queda como un disco sacado (por si alguien tiene cerraduras suyas): para
quitarlo, `handler_volume_remove`.

Ver también: `handler_volume_remove`.

<a id="handler_wait"></a>

#### [`handler_wait()`](#handler_functions_table) → `Int` · [índice](#indice)

Espera el siguiente paquete y devuelve su dirección: con `Ptr DosPacket(p)` (de `lib/amiga/handler.dash`) se leen
`dp_Type` y `dp_Arg1`... Devuelve 0 si el handler recibe Ctrl-C (por ejemplo con `Break`). Antes de esperar,
vacía el registro de `handler_log`.

Cada paquete se contesta una vez con `packet_reply`. Si el programa acaba con un paquete sin contestar (un error de
ejecución), el runtime lo contesta con `ERROR_OBJECT_NOT_FOUND`, y también los que quedaban en cola.

Ver también: [`packet_reply`](#packet_reply), `handler_poll`.

<a id="packet_reply"></a>

#### [`packet_reply(packet, res1, res2)`](#handler_functions_table) · [índice](#indice)

- `packet`: lo que dio `handler_wait`.
- `res1`: el resultado (`DOSTRUE`, `DOSFALSE`, un BPTR de cerradura, los bytes leídos, -1...).
- `res2`: el error para `IoErr()` cuando falla (`ERROR_OBJECT_NOT_FOUND`...), 0 si no.

Ojo con `ERROR_DISK_WRITE_PROTECTED`, `ERROR_NO_DISK` y `ERROR_DEVICE_NOT_MOUNTED`: el DOS del cliente abre un
requester con ellos y espera a que alguien lo cierre.

Ver también: [`handler_wait`](#handler_wait).

[Volver al índice](#indice)

<a id="tema_graficos"></a>

## Gráficos

<a id="gl_functions"></a>

### 3D con MiniGL

3D con MiniGL, la parte de OpenGL 1.x del Amiga, a través de `minigl.library` 29 o más: MiniGL Classic encima de
Warp3D (tarjetas 3D clásicas, QuarkTex en WinUAE o Wazp3D, por software), PiStorm3D en un PiStorm32 con una Pi 4, o
RadeonGL. La biblioteca necesita una FPU; los programas también van sin `--fpu`, pero con `--fpu` sus cuentas son
mucho más rápidas.

`gl_open(ancho, alto)` abre una ventana con doble búfer y Z-buffer, y da `false` si falta la biblioteca o la FPU.
Cada fotograma: `gl_clear`, las matrices (`gl_load_identity`, `gl_translate`, `gl_rotate`...), las figuras entre
`gl_begin` y `gl_end` con `gl_color` y `gl_vertex`, y `gl_swap` para enseñarlo. Los números de los estados y las
figuras (`GL_TRIANGLES`, `GL_DEPTH_TEST`...) están en `lib/amiga/gl.dash`. Detalles, rendimiento y lo que falta en
[MINIGL.md](MINIGL.md).

**Ejemplo** (`tests/test_doc_gl.dash`, que también es un test: se prueba con los demás):

```dash
# 3D con MiniGL: un triángulo de colores que gira medio segundo en una ventana de 160 x 120. Sin minigl.library o
# sin FPU, gl_open da false y el programa lo dice.
import "lib/amiga/gl.dash"

Main
    if not gl_open(160, 120)
        Print "Hace falta minigl.library y una FPU"
        program_exit(5)
    end
    angulo = 0.0
    for i in (1..25)
        gl_clear_color(0, 0, 0.3)
        gl_clear()
        gl_load_identity()
        gl_translate(0, 0, -3)              # tres unidades hacia el fondo
        gl_rotate(angulo, 0, 0, 1)          # girado en el plano de la pantalla
        gl_begin(GL_TRIANGLES)
        gl_color(1, 0, 0)
        gl_vertex(0, 1, 0)
        gl_color(0, 1, 0)
        gl_vertex(-1, -1, 0)
        gl_color(0, 0, 1)
        gl_vertex(1, -1, 0)
        gl_end()
        if i == 1 and (gl_read_pixel(80, 60) >> 16) > 128
            Print "dibujado: rojo en el centro"
        end
        gl_swap()                           # se ve, y se espera al refresco de la pantalla
        angulo = angulo + 4.0
    end
    gl_close()
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="gl_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| `gl_ambient(r, g, b)` | — | La luz que llega a todas las caras (gris oscuro si no se dice) |  |
| [`gl_begin(mode)`](#gl_begin) | — | Empieza una figura: GL_TRIANGLES, GL_QUADS, GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN, GL_LINES, GL_POLYGON...; sus esquinas con gl_vertex hasta gl_end |  |
| `gl_blend_func(src, dst)` | — | Cómo se mezcla un píxel con el de debajo con GL_BLEND (glBlendFunc): GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE... |  |
| `gl_clear()` | — | Borra el dibujo (con gl_clear_color) y el Z-buffer |  |
| `gl_clear_color(r, g, b)` | — | El color con el que borra gl_clear, cada parte de 0.0 a 1.0 |  |
| `gl_close()` | — | Cierra la ventana o la pantalla de MiniGL (al acabar el programa también); sus texturas se van con ella |  |
| [`gl_closed()`](#gl_closed) | Bool | True desde que se pulsó el botón de cerrar de la ventana de MiniGL |  |
| `gl_color(r, g, b)` | — | El color de las esquinas siguientes, cada parte de 0.0 a 1.0 |  |
| `gl_color_alpha(r, g, b, a)` | — | Como gl_color, con la opacidad a (0.0 a 1.0; con GL_BLEND) |  |
| `gl_cull_face(mode)` | — | Qué caras quita GL_CULL_FACE: GL_BACK (lo normal) o GL_FRONT |  |
| `gl_disable(cap)` | — | Desactiva un estado de GL (glDisable) |  |
| [`gl_draw_arrays(mode, vertices, colors, first, count)`](#gl_draw_arrays) | — | Dibuja count esquinas de una vez desde búferes (vértices: 3 float; colores: 4 bytes, o 0) |  |
| [`gl_draw_elements(mode, vertices, colors, nverts, indices, count)`](#gl_draw_elements) | — | Dibuja count esquinas de una vez por sus números (2 bytes cada uno), con las esquinas bloqueadas (glLockArrays) |  |
| `gl_enable(cap)` | — | Activa un estado de GL (glEnable): GL_DEPTH_TEST, GL_CULL_FACE, GL_BLEND, GL_FOG, GL_LIGHTING... (sus nombres con import "lib/amiga/gl.dash") |  |
| `gl_end()` | — | Acaba la figura de gl_begin |  |
| `gl_error()` | Int | El último error de GL (glGetError), 0 si no hay |  |
| [`gl_fog(start, end, r, g, b)`](#gl_fog) | — | Niebla lineal de ese color, de start a end (distancias desde el ojo); gl_disable(GL_FOG) la quita |  |
| `gl_key()` | Int | La siguiente tecla pulsada en la ventana de MiniGL (su código de carácter), 0 si no hay |  |
| [`gl_light(n, x, y, z)`](#gl_light) | — | Enciende la luz n (0 a 7), que llega desde la dirección (x, y, z), y la iluminación: las figuras necesitan gl_normal; gl_color da su material |  |
| `gl_light_color(n, r, g, b)` | — | El color de la luz n (blanca si no se dice) |  |
| `gl_load_identity()` | — | Pone a cero la matriz activa (la identidad) |  |
| `gl_look_at(ex, ey, ez, cx, cy, cz, ux, uy, uz)` | — | Una cámara en (ex, ey, ez) que mira a (cx, cy, cz), con (ux, uy, uz) hacia arriba (gluLookAt) |  |
| `gl_matrix_mode(mode)` | — | La matriz que cambian las llamadas siguientes: GL_PROJECTION o GL_MODELVIEW |  |
| [`gl_mult_matrix(a, b, c, tx, d, e, f, ty, g, h, i, tz)`](#gl_mult_matrix) | — | Multiplica la matriz activa por una de 3x4 dada por filas (giro y desplazamiento) |  |
| `gl_normal(x, y, z)` | — | Hacia dónde miran las esquinas siguientes, para las luces (de largo 1) |  |
| [`gl_open(width, height)`](#gl_open) | Bool | Abre una ventana de MiniGL de width x height en el Workbench (con doble búfer, Z-buffer de 16 bits, perspectiva de 60 grados y la matriz modelview activa): false sin minigl.library 29 o más, sin FPU o si no se abre |  |
| `gl_open_screen(width, height)` | Bool | Como gl_open, pero en una pantalla propia de width x height (16 bits) |  |
| `gl_ortho(left, right, bottom, top, near, far)` | — | Multiplica la matriz activa por una proyección paralela (glOrtho) |  |
| `gl_perspective(fovy, aspect, near, far)` | — | Multiplica la matriz activa por una perspectiva (gluPerspective): fovy grados de alto, aspect = ancho / alto, near y far > 0 |  |
| `gl_pop_matrix()` | — | Recupera la matriz del último gl_push_matrix |  |
| `gl_push_matrix()` | — | Guarda una copia de la matriz activa |  |
| [`gl_read_pixel(x, y)`](#gl_read_pixel) | Int | El color de un píxel del dibujo en curso (antes de gl_swap), 0xRRGGBB, y desde arriba; -1 sin gl_open |  |
| `gl_rotate(angle, x, y, z)` | — | Gira lo que se dibuja después angle grados alrededor del eje (x, y, z) |  |
| `gl_scale(x, y, z)` | — | Cambia de tamaño lo que se dibuja después |  |
| `gl_shade_model(mode)` | — | GL_SMOOTH (los colores se mezclan entre las esquinas, lo normal) o GL_FLAT |  |
| [`gl_side(side)`](#gl_side) | — | Adónde va lo que se dibuja: -1 el monitor de la izquierda, 1 el de la derecha (gl_side_open), 0 la pantalla principal; gl_swap los enseña todos |  |
| [`gl_side_open()`](#gl_side_open) | Int | En un escritorio, después de gl_open_screen: una ventana a pantalla completa en cada monitor de al lado (1 el de la izquierda, 2 el de la derecha, 3 los dos; 0 ninguno). En el Amiga, 0 |  |
| [`gl_swap()`](#gl_swap) | — | Enseña lo dibujado (lo siguiente se dibuja en el otro búfer) |  |
| `gl_tex_coord(s, t)` | — | El punto de la textura (de 0.0 a 1.0 a lo ancho y hacia abajo) de la esquina siguiente |  |
| [`gl_texture(d)`](#gl_texture) | Int | Una textura de una imagen decodificada con image_decode (llevada a potencias de dos, hasta 256 x 256): su número, o 0. La imagen decodificada se puede liberar después |  |
| `gl_texture_bind(texture)` | — | Dibuja las figuras siguientes con esa textura (0: sin textura) |  |
| `gl_texture_free(texture)` | — | Libera una textura |  |
| `gl_texture_rgba(buffer, width, height)` | Int | Una textura de un búfer de ancho x alto texels, de 4 bytes cada uno (rojo, verde, azul, alfa; alfa 0 es un hueco, con gl_enable(GL_ALPHA_TEST) o GL_BLEND): su número, o 0 |  |
| `gl_translate(x, y, z)` | — | Mueve lo que se dibuja después x, y, z |  |
| `gl_vertex(x, y, z)` | — | Una esquina, con el color, la normal y el punto de textura puestos los últimos |  |
| `gl_vertex_w(x, y, z, w)` | — | Como gl_vertex, pero va como (x*w, y*w, z*w, w): con gl_ortho y w la distancia a la cámara, las esquinas ya proyectadas llevan la textura y los colores en perspectiva (sin estirarse por la pantalla) |  |
| `gl_viewport(x, y, width, height)` | — | La parte de la ventana donde se dibuja (gl_open pone la ventana entera) |  |
| `gl_vsync(on)` | — | Con true (lo normal), gl_swap espera al refresco de la pantalla: sin cortes, como mucho a su ritmo (50 a 60 por segundo); con false dibuja tan rápido como puede |  |

<a id="gl_begin"></a>

#### [`gl_begin(mode)`](#gl_functions_table) · [índice](#indice)

- `mode`: la figura, con los números de OpenGL (`lib/amiga/gl.dash`): `GL_POINTS` 0, `GL_LINES` 1, `GL_LINE_LOOP` 2,
  `GL_LINE_STRIP` 3, `GL_TRIANGLES` 4, `GL_TRIANGLE_STRIP` 5, `GL_TRIANGLE_FAN` 6, `GL_QUADS` 7, `GL_QUAD_STRIP` 8,
  `GL_POLYGON` 9.

Las esquinas van con `gl_vertex` hasta `gl_end`. Las caras de delante son las que se ven en sentido contrario a las
agujas del reloj, como en OpenGL.

Ver también: `gl_vertex`, `gl_end`, `gl_color`.

<a id="gl_closed"></a>

#### [`gl_closed()`](#gl_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` desde que se pulsó el botón de cerrar de la ventana. Para el bucle de dibujo:
`while not gl_closed()`. En `gl_open_screen` no hay botón: la salida va con `gl_key` o `key_down`.

Ver también: `gl_key`, [`key_down`](#key_down).

<a id="gl_draw_arrays"></a>

#### [`gl_draw_arrays(mode, vertices, colors, first, count)`](#gl_functions_table) · [índice](#indice)

- `mode`: la figura, como en `gl_begin` (`GL_TRIANGLES`...).
- `vertices`: un búfer con 3 `float` por esquina (x, y, z), puestos con `buffer_set_float` o leídos de un fichero.
- `colors`: un búfer con 4 bytes por esquina (rojo, verde, azul, alfa, de 0 a 255), o 0 para usar el color de
  `gl_color`.
- `first`: la primera esquina que se dibuja, desde 0.
- `count`: cuántas esquinas.

Dibuja todas esas esquinas de una vez (`glDrawArrays`), con la matriz y el estado de ese momento: un modelo de 1200
triángulos son 3600 llamadas menos en cada fotograma. Los búferes se preparan una vez y se mueven con
`gl_mult_matrix` o `gl_translate` y `gl_rotate`. Está pensado para una tarjeta 3D (sin probar): con MiniGL Classic
sobre Wazp3D, que lo hace todo por software, no fue más rápido que `gl_vertex` (docs/MINIGL.md).

Ver también: [`gl_begin`](#gl_begin), [`buffer_set_float`](#buffer_set_float), [`gl_mult_matrix`](#gl_mult_matrix).

<a id="gl_draw_elements"></a>

#### [`gl_draw_elements(mode, vertices, colors, nverts, indices, count)`](#gl_functions_table) · [índice](#indice)

- `mode`: la figura, como en `gl_begin` (`GL_TRIANGLES`...).
- `vertices`, `colors`: como en `gl_draw_arrays` (`colors` puede ser 0).
- `nverts`: cuántas esquinas hay en `vertices`.
- `indices`: un búfer con los números de las esquinas de cada figura, 2 bytes cada uno (0 es la primera de
  `vertices`), puestos con `buffer_set_word` o leídos de un fichero.
- `count`: cuántos números se usan.

Como `gl_draw_arrays`, pero cada esquina va una sola vez en `vertices` aunque la compartan varias caras: MiniGL la
debería calcular una vez (bloquea las `nverts` esquinas con `glLockArrays` y dibuja con `glDrawElements`). Está
pensado para una tarjeta 3D (sin probar): con MiniGL Classic sobre Wazp3D fue más lento que `gl_draw_arrays`
(docs/MINIGL.md).

Ver también: [`gl_draw_arrays`](#gl_draw_arrays), [`gl_mult_matrix`](#gl_mult_matrix).

<a id="gl_fog"></a>

#### [`gl_fog(start, end, r, g, b)`](#gl_functions_table) · [índice](#indice)

- `start`, `end`: dónde empieza y dónde lo tapa todo, en distancia desde el ojo.
- `r`, `g`, `b`: su color, de 0.0 a 1.0.

Niebla lineal. Con Wazp3D (Warp3D por software) solo se ve si se activa la niebla en sus preferencias.

Ver también: `gl_disable`.

<a id="gl_light"></a>

#### [`gl_light(n, x, y, z)`](#gl_functions_table) · [índice](#indice)

- `n`: la luz, de 0 a 7.
- `x`, `y`, `z`: de dónde llega la luz (una dirección, como el sol).

Enciende esa luz y la iluminación (`GL_LIGHTING`), con el color de `gl_color` como material de las figuras. Cada cara
necesita su `gl_normal`. `gl_disable(GL_LIGHTING)` apaga todas.

Ver también: `gl_light_color`, `gl_ambient`, `gl_normal`.

<a id="gl_mult_matrix"></a>

#### [`gl_mult_matrix(a, b, c, tx, d, e, f, ty, g, h, i, tz)`](#gl_functions_table) · [índice](#indice)

- `a`, `b`, `c`, `tx`: la primera fila de la matriz.
- `d`, `e`, `f`, `ty`: la segunda.
- `g`, `h`, `i`, `tz`: la tercera (la cuarta es 0, 0, 0, 1).

Multiplica la matriz activa por esa: un giro (las 3 primeras columnas) y un desplazamiento (`tx`, `ty`, `tz`) en una
sola llamada (`glMultMatrixf`). Es lo que hace falta para los huesos de un modelo: el programa calcula la matriz de
cada hueso y la pone antes de dibujar su pieza.

Ver también: `gl_push_matrix`, [`gl_draw_arrays`](#gl_draw_arrays), `gl_translate`.

<a id="gl_open"></a>

#### [`gl_open(width, height)`](#gl_functions_table) → `Bool` · [índice](#indice)

- `width`, `height`: el tamaño del dibujo en píxeles.

Abre una ventana de MiniGL en el Workbench, con doble búfer y un Z-buffer de 16 bits. Deja puesta una perspectiva de
60 grados (lo que está entre 0.5 y 100 unidades delante de la cámara, que mira hacia -z) y la matriz modelview
activa, así que `gl_translate(0, 0, -5)` ya deja ver lo que se dibuja en el origen. Si ya había una abierta, la
cierra antes.

Devuelve `false` si no está `minigl.library` 29 o más, si la máquina no tiene FPU (la biblioteca la usa) o si no se
pudo abrir. Las demás `gl_*` no hacen nada sin una ventana abierta.

Ver también: `gl_open_screen`, `gl_close`, [`gl_swap`](#gl_swap), [`gl_closed`](#gl_closed).

<a id="gl_read_pixel"></a>

#### [`gl_read_pixel(x, y)`](#gl_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: el píxel, desde la esquina de arriba a la izquierda.

Devuelve el color de ese píxel del dibujo en curso, antes de `gl_swap`, como `0xRRGGBB`; -1 sin ventana. Es lento:
para pruebas o para saber qué hay bajo el ratón, no para cada píxel.

Ver también: [`gl_swap`](#gl_swap).

<a id="gl_side"></a>

#### [`gl_side(side)`](#gl_functions_table) · [índice](#indice)

Elige adónde va lo que se dibuja a continuación: -1 el monitor de la izquierda, 1 el de la derecha, 0 la pantalla
principal. `gl_clear` borra solo esa. `gl_swap` enseña todas a la vez; después se dibuja otra vez en la principal.

Ver también: [`gl_side_open`](#gl_side_open), [`gl_swap`](#gl_swap).

<a id="gl_side_open"></a>

#### [`gl_side_open()`](#gl_functions_table) → `Int` · [índice](#indice)

Solo en un escritorio (Linux, Windows, macOS), después de `gl_open_screen`: abre una ventana a pantalla completa en el
monitor pegado a la izquierda y otra en el de la derecha, si los hay, con el mismo contexto de GL. Da 1 si abrió la de
la izquierda, 2 la de la derecha, 3 las dos y 0 ninguna (en el Amiga, siempre 0). Cada fotograma se dibuja tres veces,
una por monitor, eligiendo con `gl_side`, con la cámara girada a cada lado para ganar visión.

Ver también: [`gl_side`](#gl_side), `gl_open_screen`.

<a id="gl_swap"></a>

#### [`gl_swap()`](#gl_functions_table) · [índice](#indice)

Enseña lo dibujado desde el último `gl_swap` y deja el otro búfer para el fotograma siguiente. Espera al refresco de
la pantalla (`gl_vsync`), así que un bucle de dibujo va como mucho a 50 o 60 fotogramas por segundo.

Ver también: `gl_vsync`, `gl_clear`.

<a id="gl_texture"></a>

#### [`gl_texture(d)`](#gl_functions_table) → `Int` · [índice](#indice)

- `d`: una imagen decodificada con `image_decode` (PNG, JPEG, GIF, BMP, WebP).

Devuelve el número de una textura nueva, o 0. MiniGL quiere lados de potencias de dos: la imagen se lleva a la
potencia de dos que no pasa de su tamaño, hasta 256 x 256 (el punto más cercano). Después se puede liberar la imagen
con `image_decoded_free`. Se dibuja con `gl_texture_bind` y `gl_tex_coord`; con `gl_close` las texturas se pierden.

Ver también: `gl_texture_bind`, `gl_tex_coord`, `gl_texture_free`, [`image_decode`](#image_decode).

[Volver al índice](#indice)

<a id="ttf_functions"></a>

### Fuentes TrueType, WOFF y WOFF2

Fuentes TrueType (TTF, OTF con contornos TrueType, WOFF y WOFF2) convertidas a una fuente del Amiga de un tamaño,
con sus caracteres Latin-1. Se escribe con ellas con `font_use` como con cualquier otra. Las usa Tachyon para las
fuentes de las páginas web.

<a id="ttf_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`font_from_ttf(file, size, width)`](#font_from_ttf) | Int | Una fuente TrueType (TTF, un OTF con contornos TrueType, o un WOFF o WOFF2 de ellos) a size píxeles de em y al width % de su ancho (0: 100), sus caracteres Latin-1 en un plano de 1 bit (stb_truetype): una fuente para font_use, o 0. Se libera con font_ttf_free, no con font_close |  |
| [`font_ttf_forget(file)`](#font_ttf_forget) | — | font_from_ttf guarda los 8 últimos ficheros leídos para otros tamaños: este se lee otra vez la próxima |  |
| [`font_ttf_free(font)`](#font_ttf_free) | — | Libera una fuente de font_from_ttf (no mientras una ventana siga escribiendo con ella); las que queden se liberan al acabar |  |
| [`font_ttf_icon(file, size, code)`](#font_ttf_icon) | Int | Una fuente del fichero cuya "A" es el carácter code (un icono de una fuente web, en la zona privada de Unicode) a size píxeles, con las demás letras vacías: se dibuja "A" con ella; 0 si no se puede |  |

<a id="font_from_ttf"></a>

#### [`font_from_ttf(file, size, width)`](#ttf_functions_table) → `Int` · [índice](#indice)

- `file`: el fichero de la fuente.
- `size`: el tamaño en píxeles.
- `width`: el ancho en tanto por ciento del normal; 0 = 100.

Devuelve una fuente con sus caracteres Latin-1 a ese tamaño, para `font_use`, o 0 si no se puede. Se libera con
`font_ttf_free`.

Hacerla cuesta poco: solo mide sus letras. Cada una se dibuja la primera vez que se escribe con `gfx_text`, o con
`Text` en `@native`. Un C de `@link` que lea las letras él mismo (`tf_CharData`) las pide antes con
`dash_fontweb_ready(fuente, texto, n)`, o todas con `dash_fontweb_ready_all(fuente)`.

Ver también: [`font_use`](#font_use), [`font_ttf_free`](#font_ttf_free).

<a id="font_ttf_forget"></a>

#### [`font_ttf_forget(file)`](#ttf_functions_table) · [índice](#indice)

- `file`: el fichero.

`font_from_ttf` guarda en memoria los 8 últimos ficheros para sacar otros tamaños sin leerlos otra vez; este lo
olvida. Para cuando el fichero ha cambiado.

Ver también: [`font_from_ttf`](#font_from_ttf).

<a id="font_ttf_free"></a>

#### [`font_ttf_free(font)`](#ttf_functions_table) · [índice](#indice)

- `font`: una fuente de `font_from_ttf`.

La libera. No mientras una ventana siga escribiendo con ella.

Ver también: [`font_from_ttf`](#font_from_ttf).

<a id="font_ttf_icon"></a>

#### [`font_ttf_icon(file, size, code)`](#ttf_functions_table) → `Int` · [índice](#indice)

- `file`: una fuente de iconos (de las que usan las webs).
- `size`: el tamaño.
- `code`: el código Unicode del icono.

Devuelve una fuente cuya letra "A" es ese icono: se dibuja escribiendo "A" con ella. 0 si no se puede.

Ver también: [`font_from_ttf`](#font_from_ttf).

[Volver al índice](#indice)

<a id="font_functions"></a>

### Fuentes y colores

Escribir con otras fuentes y elegir colores por su valor RGB.

**Fuentes.** `font_open` abre una fuente del sistema (de `FONTS:`) de un tamaño; `font_use` hace que `gfx_text` y
`gfx_text_at` escriban con ella en el destino actual. `font_height`, `font_baseline` y `font_text_width` miden con
la fuente puesta. Para fuentes TrueType, `font_from_ttf`.

**Colores RGB.** En una pantalla de paleta solo hay unos pocos colores. `color_pen(r, g, b)` busca el más parecido
de la pantalla (o reserva uno libre) y devuelve su número, para `gfx_pen`. Cuando ya no hace falta,
`color_pen_free`.

**Ejemplo** (`tests/test_doc_fuentes.dash`, que también es un test: se prueba con los demás):

```dash
# Fuentes y colores: escribir con una fuente del sistema, colores por su valor RGB, una sombra translúcida y una
# imagen RGB hecha en un búfer.

Main
    screen_open_custom(320, 200, 4, "Fuentes")
    gfx_rgb8(5, 255, 0, 0)

    f = font_open("topaz.font", 8)
    if f == 0
        Print "no hay topaz"
        return
    end
    font_use(f)
    t = "Hola"
    Print "topaz de #{font_size(f)}: #{t} mide #{font_text_width(t)}"
    gfx_pen(1)
    gfx_text_at(20, 30 + font_baseline(), t)       # con la parte de arriba en y = 30
    font_style(2)                                  # negrita
    gfx_text_at(20, 45 + font_baseline(), t)
    font_style(0)

    rojo = color_pen(255, 0, 0)                    # el color de la pantalla más parecido
    gfx_pen(rojo)
    gfx_rect(100, 20, 140, 60)
    rgb = gfx_pixel_rgb(120, 40)
    Print "rojo puro: 0x#{str_from_int(rgb, 16)}"
    color_pen_free(rojo)
    gfx_blend_rect(110, 30, 160, 70, 0x000000, 128)   # una sombra a medias

    b = buffer_alloc(16 * 16 * 3)                  # 16 x 16 píxeles RGB, todos verdes
    i = 0
    while i < 16 * 16
        buffer_set_byte(b, i * 3 + 1, 255)
        i = i + 1
    end
    gfx_rgb_draw(b, 16, 16, 200, 30)
    buffer_free(b)
    verde = gfx_pixel_rgb(208, 38)
    Print "el centro de la imagen es verde: #{(verde >> 8) & 255 > 128}"

    time_delay(50)
    font_close(f)
    screen_close()
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="font_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`color_pen(r, g, b)`](#color_pen) | Int | El color de la pantalla en la que se dibuja más parecido a r, g, b (0-255); para gfx_pen |  |
| [`color_pen_free(pen)`](#color_pen_free) | — | Un color_pen de ese lápiz ya no hace falta; cuando no queda ninguno, vuelve a la pantalla (ReleasePen) |  |
| [`font_baseline()`](#font_baseline) | Int | Los píxeles de arriba del texto a su línea base |  |
| [`font_close(font)`](#font_close) | — | Cierra una fuente (las abiertas se cierran al acabar) |  |
| [`font_height()`](#font_height) | Int | El alto de la fuente actual |  |
| [`font_open(name, size)`](#font_open) | Int | Abre una fuente ("helvetica.font", tamaño en píxeles, 2 como poco): la fuente, o 0 si no hay |  |
| [`font_size(font)`](#font_size) | Int | El tamaño que dio el sistema para esta fuente (el más cercano que tiene) |  |
| [`font_style(style)`](#font_style) | — | El estilo del texto: 0 normal, +1 subrayado, +2 negrita, +4 cursiva |  |
| [`font_text_width(text)`](#font_text_width) | Int | El ancho de un texto en píxeles con la fuente y el estilo actuales |  |
| [`font_use(font)`](#font_use) | — | Escribe con esta fuente |  |

<a id="color_pen"></a>

#### [`color_pen(r, g, b)`](#font_functions_table) → `Int` · [índice](#indice)

- `r`, `g`, `b`: el color, de 0 a 255.

Devuelve el número del color de la pantalla de dibujo más parecido, para `gfx_pen`. En el Workbench o en otra
pantalla compartida, reserva el color para el programa (uno exacto, si hay sitio) y cada `color_pen` necesita su
`color_pen_free`. En una pantalla propia, toda su paleta es del programa: da el más parecido de los que tiene.

Ver también: [`color_pen_free`](#color_pen_free), [`gfx_pen`](#gfx_pen).

<a id="color_pen_free"></a>

#### [`color_pen_free(pen)`](#font_functions_table) · [índice](#indice)

- `pen`: lo que dio `color_pen`.

Avisa de que ese color ya no hace falta. Cuando no queda ningún uso, el sistema puede dárselo a otro programa.

Ver también: [`color_pen`](#color_pen).

<a id="font_baseline"></a>

#### [`font_baseline()`](#font_functions_table) → `Int` · [índice](#indice)

Devuelve cuántos píxeles hay desde arriba de las letras hasta su línea de base. `gfx_text_at` escribe con la línea
de base en `y`: para que la parte de arriba quede en `y`, se le suma esto.

Ver también: [`gfx_text_at`](#gfx_text_at), [`font_height`](#font_height).

<a id="font_close"></a>

#### [`font_close(font)`](#font_functions_table) · [índice](#indice)

- `font`: la fuente.

La cierra. Las abiertas se cierran solas al acabar.

Ver también: [`font_open`](#font_open).

<a id="font_height"></a>

#### [`font_height()`](#font_functions_table) → `Int` · [índice](#indice)

Devuelve el alto en píxeles de la fuente puesta: lo que hay entre una línea de texto y la siguiente.

Ver también: [`font_baseline`](#font_baseline), [`font_text_width`](#font_text_width).

<a id="font_open"></a>

#### [`font_open(name, size)`](#font_functions_table) → `Int` · [índice](#indice)

- `name`: el nombre de la fuente con `.font`: `"helvetica.font"`, `"topaz.font"`.
- `size`: el alto en píxeles, 2 como poco.

Abre la fuente; si no tiene ese tamaño, el sistema da el más cercano (`font_size` dice cuál). Devuelve la fuente, o
0 si no existe.

Ver también: [`font_use`](#font_use), [`font_close`](#font_close), [`font_from_ttf`](#font_from_ttf).

<a id="font_size"></a>

#### [`font_size(font)`](#font_functions_table) → `Int` · [índice](#indice)

- `font`: la fuente.

Devuelve el tamaño que dio el sistema, que puede no ser el pedido.

Ver también: [`font_open`](#font_open).

<a id="font_style"></a>

#### [`font_style(style)`](#font_functions_table) · [índice](#indice)

- `style`: sumados: 0 normal, 1 subrayado, 2 negrita, 4 cursiva (`2 + 4` negrita y cursiva).

El estilo del texto que viene. Si la fuente no tiene ese estilo dibujado, el sistema lo imita.

Ver también: [`font_use`](#font_use).

<a id="font_text_width"></a>

#### [`font_text_width(text)`](#font_functions_table) → `Int` · [índice](#indice)

- `text`: el texto.

Devuelve su ancho en píxeles con la fuente y el estilo puestos.

Ver también: [`gfx_text_len`](#gfx_text_len).

<a id="font_use"></a>

#### [`font_use(font)`](#font_functions_table) · [índice](#indice)

- `font`: una fuente de `font_open` o `font_from_ttf`.

Desde ahora `gfx_text` escribe con ella en el destino actual.

Ver también: [`font_open`](#font_open), [`font_style`](#font_style), [`gfx_text`](#gfx_text).

[Volver al índice](#indice)

<a id="graphics_advanced"></a>

### Gráficos avanzados

Lo que usan los juegos: sprites, BOBs, mapas de tiles, el copper y bitmaps fuera de pantalla. Todo se maneja por
número (`id`), que elige el programa.

**Sprites de hardware** (`sprite_*`): los dibuja el chip de vídeo encima de todo, sin tocar la pantalla, así que
moverlos no cuesta nada. Necesitan una pantalla propia (`screen_open_custom`), y no van en tarjetas gráficas. Hay 8
números, del 0 al 7, pero el chip tiene 8 sprites y el puntero del ratón usa uno: caben 7 a la vez, o menos si van
acoplados. Cada uno mide 16 píxeles de ancho y tiene 3 colores más el transparente. Dos sprites seguidos (0 y 1,
2 y 3...) comparten sus colores: los del 0 y el 1 son los colores 17 a 19 de la pantalla. `sprite_load_attached` une
dos para tener 15 colores.

**Sprites por software** (`soft_sprite_*`): imágenes que Dash dibuja en la ventana o la pantalla y quita
restaurando lo que había detrás. Van en cualquier pantalla, también en tarjetas gráficas. Hasta 16.

**BOBs** (`bob_*`): imágenes de cualquier tamaño y colores, con el color 0 transparente, que se pegan en el
destino de los `gfx_*` con el blitter. Un BOB puede tener varios fotogramas, uno al lado de otro en la imagen.
`bob_draw` guarda lo que tapa y `bob_erase` lo devuelve; `bob_paste` solo pinta, para juegos que repintan todo en
cada fotograma con `screen_double_buffer`. Los BOBs y los bitmaps comparten números, del 0 al 31: un BOB es un
bitmap con su máscara, y se puede dibujar en él con `bitmap_draw_to`.

**Mapas de tiles** (`tilemap_*`): un nivel hecho de celdas, con capas y objetos, como el que guarda el editor de
mapas de Forja o de la extensión. Se pinta con los fotogramas de un BOB.

**Scroll de hardware** (`scroll_*`): una pantalla que enseña parte de un bitmap más ancho y la mueve píxel a píxel
sin copiar nada (`scroll_screen_open`, `scroll_set`). Con un mapa de tiles, `scroll_map` y `scroll_camera` pintan
solo las columnas que entran, y el nivel puede ser todo lo largo que se quiera: un juego de scroll lateral a 50
imágenes por segundo en un A500. Ejemplo: `examples/scroll_moto.dash`.

**Efectos de recreativa en la pantalla de scroll**: un segundo campo de juego detrás, con su propia ventana
(`scroll_back`, `scroll_back_set`) y en franjas que van cada una a su velocidad (`scroll_strip`: parallax); colores
que cambian desde una línea (`scroll_raster`), un destello de toda la pantalla (`scroll_flash`) y temblor sin volver
a dibujar (`scroll_shake`). Todo lo hace el copper: nada que copiar en cada imagen. Los sprites de hardware se
reparten en la pantalla (`sprite_mux`, `sprite_shape`, `sprite_put`): los siete libres valen para decenas de balas.
Ejemplo: `examples/recreativa.dash`.

**El copper** (`copper_*`): una lista de instrucciones que cambian registros del chip de vídeo en una línea concreta
de la pantalla, para degradados de fondo y otros efectos. `copper_set` cambia una instrucción de la lista ya
instalada. Para demos: `beam_line` (la línea que dibuja el haz), `beam_lines` y `vblank_count` (las imágenes
mostradas).

**Bitmaps** (`bitmap_*`): imágenes fuera de pantalla, para cargar una imagen IFF, preparar algo sin que se vea y
copiarlo de golpe.

Las imágenes salen de ficheros IFF ILBM, los que guardan Deluxe Paint, PPaint y el editor de sprites de Forja.

**Ejemplo** (`tests/test_doc_sprites.dash`, que también es un test: se prueba con los demás):

```dash
# Gráficos avanzados: un BOB de dos fotogramas dibujado desde el programa, que se mueve sobre un fondo y choca con
# otro, y un sprite de hardware hecho fila a fila.

Main
    screen_open_custom(320, 200, 3, "Sprites")
    gfx_clear_color(3)                             # el fondo

    bob_create(0, 32, 16, 3)                       # 32 x 16: dos fotogramas cuadrados
    bitmap_draw_to(0)                              # los gfx_ dibujan en el BOB
    gfx_pen(1)
    gfx_circle_fill(7, 7, 6)                       # el fotograma 0
    gfx_pen(2)
    gfx_rect(18, 2, 29, 13)                        # el fotograma 1
    bitmap_draw_screen()                           # y otra vez en la pantalla
    Print "nave: #{bob_frames(0)} fotogramas de #{bob_width(0)} x #{bob_height(0)}"

    bob_create(1, 16, 16, 3)
    bitmap_draw_to(1)
    gfx_pen(4)
    gfx_circle_fill(7, 7, 6)
    bitmap_draw_screen()

    bob_pos(1, 100, 100)
    bob_draw(1)
    bob_pos(0, 126, 100)                           # 10 píxeles a la derecha del otro
    bob_draw(0)
    Print "choque a 10 pixeles: #{bob_collision(0, 1)}"
    bob_pos(0, 104, 100)
    bob_draw(0)                                    # quita el de antes y lo pinta en el sitio nuevo
    Print "choque encima: #{bob_collision(0, 1)}"
    bob_erase(0)                                   # en orden inverso al que se pintaron
    bob_erase(1)
    Print "fondo devuelto: #{gfx_pixel_read(107, 107)}"

    ok = sprite_create(0, 16, 8)
    fila = 0
    while fila < 8
        sprite_set_row(0, fila, 0x3C3C, 0x0FF0)    # colores 1, 2 y 3 del sprite
        fila = fila + 1
    end
    sprite_color(0, 0, 15, 15, 0)
    sprite_pos(0, 160, 50)
    sprite_show(0)
    Print "sprite: #{ok}"
    time_delay(50)

    sprite_free(0)
    bob_free(0)
    bob_free(1)
    screen_close()
    Print "fin"
end
```

**Ejemplo** (`tests/test_doc_tiles.dash`, que también es un test: se prueba con los demás):

```dash
# Mapas de tiles: un nivel hecho desde el programa, con un tileset de dos tiles, pintado en la pantalla, guardado y
# vuelto a cargar, y su objeto "jugador".

const SUELO = 1
const LADRILLO = 2

Main
    screen_open_custom(320, 200, 3, "Nivel")

    bob_create(0, 32, 16, 3)                   # el tileset: dos fotogramas de 16 x 16
    bitmap_draw_to(0)
    gfx_pen(2)
    gfx_rect(0, 0, 15, 15)                     # tile 1, el suelo
    gfx_pen(4)
    gfx_rect(16, 0, 31, 15)                    # tile 2, un ladrillo
    gfx_pen(1)
    gfx_box(16, 0, 31, 15)
    bitmap_draw_screen()

    tilemap_create(0, 20, 12, 16, 2)           # 20 x 12 celdas de 16 píxeles, 2 capas
    x = 0
    while x < 20
        tilemap_set(0, 0, x, 9, SUELO)         # una fila de suelo
        x = x + 1
    end
    tilemap_set(0, 0, 6, 7, LADRILLO)
    tilemap_set(0, 0, 7, 7, LADRILLO + 16384)  # el mismo, en espejo
    tilemap_object_add(0, 32, 128, "jugador")
    Print "suelo en la celda 2, 9: tile #{tilemap_get(0, 0, 2, 9)}"

    tilemap_draw(0, 0, 0, 0, 0, 20, 12, 0, 0)  # todo el mapa en la esquina de la pantalla
    Print "pintado: #{gfx_pixel_read(40, 9 * 16 + 8)}"

    tilemap_save(0, "RAM:nivel.fmap")
    tilemap_free(0)
    tilemap_load(1, "RAM:nivel.fmap")
    Print "cargado: #{tilemap_width(1)} x #{tilemap_height(1)} celdas de #{tilemap_tile_size(1)}, #{tilemap_layers(1)} capas"
    j = tilemap_object_find(1, "jugador", 0)
    Print "jugador en #{tilemap_object_x(1, j)}, #{tilemap_object_y(1, j)}"

    time_delay(50)
    tilemap_free(1)
    bob_free(0)
    screen_close()
    file_delete("RAM:nivel.fmap")
    Print "fin"
end
```

**Ejemplo** (`tests/test_doc_bitmaps.dash`, que también es un test: se prueba con los demás):

```dash
# Bitmaps y copper: un fondo preparado fuera de pantalla y copiado de golpe, guardado en un IFF y vuelto a cargar,
# y un degradado de fondo con el copper.

Main
    screen_open_custom(320, 200, 3, "Bitmaps")

    bitmap_create(0, 64, 32, 3)
    bitmap_draw_to(0)                          # se prepara sin que se vea
    gfx_clear_color(5)
    gfx_pen(1)
    gfx_box(0, 0, 63, 31)
    bitmap_draw_screen()
    bitmap_blit(0, 0, 0, 64, 32, 100, 80)      # y se copia de una vez
    Print "copiado: #{gfx_pixel_read(130, 95)}"

    bitmap_save(0, "RAM:fondo.iff")
    bitmap_load(1, "RAM:fondo.iff")
    bitmap_blit(1, 0, 0, 64, 32, 200, 80)
    Print "guardado y cargado: #{gfx_pixel_read(230, 95)}"

    copper_create(40)                          # un degradado de azul en el color 0
    y = 0
    while y < 16
        copper_wait(y * 12, 0)
        copper_color(0, y)                     # 0x000 a 0x00F
        y = y + 1
    end
    copper_end()
    copper_install()
    time_delay(50)

    copper_free()
    bitmap_free(0)
    bitmap_free(1)
    screen_close()
    file_delete("RAM:fondo.iff")
    Print "fin"
end
```

**Más ejemplos**, pequeños, de unas funciones (también son tests; la ayuda del Amiga los enseña en la ficha de cada función que usan): `tests/test_doc_sprite.dash`, `tests/test_doc_bob.dash`, `tests/test_doc_scroll.dash`, `tests/test_doc_recreativa.dash`.

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="graphics_advanced_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`beam_line()`](#beam_line) | Int | La línea que dibuja ahora el haz de vídeo (0 arriba de la imagen) |  |
| [`beam_lines()`](#beam_lines) | Int | Las líneas de una imagen de la pantalla: 313 en PAL, 263 en NTSC |  |
| [`bitmap_blit(src_id, sx, sy, w, h, dx, dy)`](#bitmap_blit) | — | Copia de un bitmap a la pantalla |  |
| [`bitmap_blit_mask(src_id, mask_id, sx, sy, w, h, dx, dy)`](#bitmap_blit_mask) | — | Copia de un bitmap con máscara |  |
| [`bitmap_create(id, width, height, depth)`](#bitmap_create) | Bool | Crea un bitmap |  |
| [`bitmap_draw_screen()`](#bitmap_draw_screen) | — | Dibuja en la pantalla desde ahora |  |
| [`bitmap_draw_to(id)`](#bitmap_draw_to) | — | Dibuja en un bitmap desde ahora |  |
| [`bitmap_free(id)`](#bitmap_free) | — | Libera un bitmap |  |
| [`bitmap_load(id, filename)`](#bitmap_load) | Bool | Carga un bitmap IFF |  |
| [`bitmap_save(id, filename)`](#bitmap_save) | Bool | Guarda un bitmap IFF |  |
| [`blit_beam(x1, y1, x2, y2, width, color)`](#blit_beam) | — | Una línea gruesa (un láser) de width píxeles de x1, y1 a x2, y2 del color color: la rellena el blitter (con su relleno de áreas si va inclinada) |  |
| [`blit_line(x1, y1, x2, y2, color)`](#blit_line) | — | Una línea del color color con el blitter que programa Dash (una pasada por plano): rápida en la pantalla de scroll, en una pantalla sin ventana o en un bitmap |  |
| [`blit_rect(x, y, w, h, color)`](#blit_rect) | — | Un rectángulo relleno de w x h del color color con el blitter que programa Dash (una pasada por plano) |  |
| [`bob_collision(id1, id2)`](#bob_collision) | Bool | Mira si chocan dos BOB |  |
| [`bob_create(id, width, height, depth)`](#bob_create) | Bool | Crea un BOB vacío |  |
| [`bob_draw(id)`](#bob_draw) | — | Dibuja un BOB |  |
| [`bob_erase(id)`](#bob_erase) | — | Borra un BOB (deja el fondo como estaba) |  |
| [`bob_frame(id, frame)`](#bob_frame) | — | Pone el fotograma de la animación de un BOB |  |
| [`bob_frame_width(id, width)`](#bob_frame_width) | — | La imagen del BOB es una tira de fotogramas de ese ancho en píxeles (bob_load lo toma del trozo FRJA de Forja; si no, supone fotogramas cuadrados) |  |
| [`bob_frames(id)`](#bob_frames) | Int | Cuántos fotogramas tiene un BOB |  |
| [`bob_free(id)`](#bob_free) | — | Libera la memoria de un BOB |  |
| [`bob_height(id)`](#bob_height) | Int | El alto de un BOB |  |
| [`bob_load(id, filename)`](#bob_load) | Bool | Carga un BOB de un fichero |  |
| [`bob_load_colors(filename, first)`](#bob_load_colors) | Int | Los colores de la paleta (CMAP) de una imagen en la paleta de la pantalla desde el color first: cuántos puso |  |
| [`bob_paste(id, frame, x, y)`](#bob_paste) | — | Pinta un fotograma de un BOB en x, y con su máscara (el color 0, transparente), sin guardar lo que hay debajo: para juegos que pintan el fotograma entero cada vez (doble búfer) |  |
| [`bob_pos(id, x, y)`](#bob_pos) | — | Pone la posición de un BOB |  |
| [`bob_width(id)`](#bob_width) | Int | El ancho de un fotograma de un BOB (0 si no hay ese BOB) |  |
| [`copper_color(index, rgb)`](#copper_color) | — | Añade un cambio de color del copper |  |
| [`copper_count()`](#copper_count) | Int | Las instrucciones de la lista del copper (el número de la siguiente, para copper_set) |  |
| [`copper_create(size)`](#copper_create) | Bool | Crea una lista del copper |  |
| [`copper_end()`](#copper_end) | — | Termina la lista del copper |  |
| [`copper_free()`](#copper_free) | — | Libera la lista del copper |  |
| [`copper_install()`](#copper_install) | — | Pone en marcha la lista del copper |  |
| [`copper_move(reg, value)`](#copper_move) | — | Añade una instrucción MOVE del copper |  |
| [`copper_set(i, value)`](#copper_set) | — | Cambia la instrucción i (desde 0) de la lista del copper, también instalada: un move o un color toma value, una espera la línea value |  |
| [`copper_wait(y, x)`](#copper_wait) | — | Añade una instrucción WAIT del copper |  |
| [`scroll_back(bitmap)`](#scroll_back) | Bool | La pantalla de scroll tiene un campo de juego detrás (dual playfield) que enseña ese bitmap, con su ventana (scroll_back_set) y franjas (scroll_strip); -1 lo quita. El bitmap en memoria de chip, al menos como la pantalla, con sus planos o uno menos (3 como mucho); false si no se puede |  |
| [`scroll_back_set(x, y)`](#scroll_back_set) | — | Dónde está la ventana del campo de detrás en su bitmap (se ve con el siguiente screen_flip) |  |
| [`scroll_bar(bitmap, lines)`](#scroll_bar) | Bool | Las últimas líneas de la pantalla de scroll enseñan un bitmap que no se mueve (un marcador), partida con el copper: nada que copiar en cada imagen; lines 0 lo quita. El bitmap, en memoria de chip, tan ancho como la pantalla y con sus planos; false si no se puede |  |
| [`scroll_camera(x, y)`](#scroll_camera) | — | Enseña el mapa de scroll_map desde x, y (píxeles del nivel): pinta los tiles que entran y mueve la ventana (scroll_set) |  |
| [`scroll_flash(rgb, level)`](#scroll_flash) | — | Todos los colores de la pantalla de scroll van level/255 hacia rgb (0xRRGGBB) con el copper, hasta que se cambie: menos cada imagen para un destello que se apaga; 0 lo quita |  |
| [`scroll_map(map, layer, bob)`](#scroll_map) | Bool | La pantalla de scroll enseña una capa de un mapa de tiles, pintada con los fotogramas de un BOB: scroll_camera la recorre entera pintando las columnas que entran |  |
| [`scroll_raster(line, index, rgb)`](#scroll_raster) | — | Desde esa línea de la pantalla de scroll, el color index es rgb (0xRRGGBB, exacto en AGA), con el copper; rgb < 0 quita el cambio. Hasta 64 |  |
| [`scroll_raster_clear()`](#scroll_raster_clear) | — | Quita todos los cambios de color de scroll_raster |  |
| [`scroll_screen_open(width, height, total_width, total_height, depth)`](#scroll_screen_open) | Bool | Abre una pantalla width x height (del chipset, sin barra de título) que enseña parte de un bitmap total_width x total_height: scroll_set mueve la ventana por hardware, píxel a píxel |  |
| [`scroll_set(x, y)`](#scroll_set) | — | Dónde está la ventana de una pantalla de scroll en su bitmap (su esquina de arriba a la izquierda): enseguida, o con screen_double_buffer en el siguiente screen_flip |  |
| [`scroll_shake(dx, dy)`](#scroll_shake) | — | El dibujo de la pantalla de scroll se mueve dx, dy píxeles (8 y 16 como mucho) sin volver a dibujarlo: otros valores en cada imagen para que tiemble; 0, 0 lo vuelve a su sitio |  |
| [`scroll_strip(line, x)`](#scroll_strip) | — | Desde esa línea de la pantalla hasta la siguiente franja, el campo de detrás (sin campo de detrás, el de la pantalla) enseña desde su columna x (parallax: cada franja a su velocidad); x < 0 quita la franja. Hasta 16 |  |
| [`scroll_strip_at(line, x, y)`](#scroll_strip_at) | — | Como scroll_strip, y la franja enseña el bitmap desde su fila y en esa línea (una banda dibujada aparte, debajo del nivel: un fondo lejano con un solo campo); y < 0: las filas de la ventana |  |
| [`scroll_touch(x, w)`](#scroll_touch) | — | scroll_camera vuelve a pintar las columnas del mapa bajo x .. x + w - 1 (píxeles del nivel) cuando se ven: tras dibujar encima o cambiar sus celdas |  |
| [`scroll_x()`](#scroll_x) | Int | La x de la ventana en el bitmap de la pantalla de scroll |  |
| [`scroll_y()`](#scroll_y) | Int | La y de la ventana en el bitmap de la pantalla de scroll |  |
| [`soft_sprite_clear(id, color)`](#soft_sprite_clear) | — | Borra un sprite por software con un color |  |
| [`soft_sprite_create(id, width, height, depth)`](#soft_sprite_create) | Bool | Crea un sprite por software (vale en RTG) |  |
| [`soft_sprite_free(id)`](#soft_sprite_free) | — | Libera un sprite por software |  |
| [`soft_sprite_hide(id)`](#soft_sprite_hide) | — | Oculta un sprite por software |  |
| [`soft_sprite_pixel(id, x, y, color)`](#soft_sprite_pixel) | — | Pone un píxel de un sprite por software |  |
| [`soft_sprite_pos(id, x, y)`](#soft_sprite_pos) | — | Pone la posición de un sprite por software |  |
| [`soft_sprite_row(id, row, plane0, plane1)`](#soft_sprite_row) | — | Pone una fila del sprite (en el formato de los sprites de hardware) |  |
| [`soft_sprite_show(id)`](#soft_sprite_show) | — | Enseña un sprite por software |  |
| [`soft_sprite_x(id)`](#soft_sprite_x) | Int | La posición X de un sprite por software |  |
| [`soft_sprite_y(id)`](#soft_sprite_y) | Int | La posición Y de un sprite por software |  |
| [`sprite_collision(id1, id2)`](#sprite_collision) | Bool | Mira si chocan dos sprites |  |
| [`sprite_color(id, index, r, g, b)`](#sprite_color) | — | Pone un color de un sprite, índice 0-2 (0-14 en una pareja acoplada; componentes de 0 a 15) |  |
| [`sprite_create(id, width, height)`](#sprite_create) | Bool | Crea un sprite vacío |  |
| [`sprite_frame(id, frame)`](#sprite_frame) | — | Enseña el fotograma frame (0 el primero) de un sprite de sprite_load o sprite_load_attached |  |
| [`sprite_free(id)`](#sprite_free) | — | Libera la memoria de un sprite |  |
| [`sprite_hide(id)`](#sprite_hide) | — | Oculta un sprite |  |
| [`sprite_load(id, filename)`](#sprite_load) | Bool | Un sprite de una imagen (ILBM...): fotogramas de 16 píxeles uno al lado del otro, los colores 0-3 los suyos (el 0, transparente); FALSE si no se puede |  |
| [`sprite_load_attached(id, filename)`](#sprite_load_attached) | Bool | Un sprite de 15 colores de una imagen: una pareja de sprites acoplados; los colores 1-15 de la imagen (0 transparente) son los 17-31 de la pantalla. Falso si no puede |  |
| [`sprite_load_colors(id, filename)`](#sprite_load_colors) | Bool | Los colores 1-3 (1-15 en una pareja acoplada) de la paleta (CMAP) de una imagen como los colores del sprite, con 8 bits; falso si el fichero no la tiene |  |
| [`sprite_mux(width)`](#sprite_mux) | Int | Toma los sprites de hardware libres para sprite_put, que enseña cada uno muchas veces en una imagen, de width píxeles de ancho (16; 32 o 64 en AGA): cuántos tiene (0 si ninguno); 0 los suelta |  |
| [`sprite_pos(id, x, y)`](#sprite_pos) | — | Pone la posición de un sprite |  |
| [`sprite_put(shape, x, y)`](#sprite_put) | Bool | Enseña la imagen shape en x, y de la pantalla en esta imagen con un sprite de sprite_mux (desde el siguiente screen_flip); false si no hay sprite libre en esas líneas (dibújala como un BOB) |  |
| [`sprite_rgb8(id, index, r, g, b)`](#sprite_rgb8) | — | Pone un color de un sprite, índice 0-2 (0-14 en una pareja acoplada), con componentes de 8 bits (0-255; exacto en AGA, 4 bits en ECS) |  |
| [`sprite_set_row(id, row, plane0, plane1)`](#sprite_set_row) | — | Pone una fila de los datos de un sprite (2 planos de bits) |  |
| [`sprite_shape(shape, bob, frame)`](#sprite_shape) | Bool | Hace la imagen shape (0 a 63) para sprite_put con un fotograma de un BOB: sus colores 1 a 3 son los colores 17 a 19 de los sprites |  |
| [`sprite_show(id)`](#sprite_show) | — | Hace visible un sprite |  |
| [`tilemap_create(id, width, height, tile, layers)`](#tilemap_create) | Bool | Un mapa de tiles nuevo en id (el que hubiera se va): ancho x alto celdas (hasta 1.048.576 por capa, de 1 a 65535 cada lado), tiles cuadrados de 8, 16 o 32 píxeles y de 1 a 8 capas de celdas vacías |  |
| [`tilemap_draw(id, layer, bob, tx, ty, tw, th, x, y)`](#tilemap_draw) | — | Pinta tw x th celdas de una capa, desde la celda tx, ty, en x, y, con los fotogramas de un BOB (el tile n es el fotograma n - 1, en espejo si la celda lo dice; cada celda, del tamaño de un fotograma); las celdas vacías dejan ver lo de debajo. De una vez en la ventana |  |
| [`tilemap_draw_masked(id, layer, bob, tx, ty, tw, th, x, y)`](#tilemap_draw_masked) | — | Como tilemap_draw, pero el color 0 y las celdas vacías dejan ver lo de debajo (para las capas de delante) |  |
| [`tilemap_free(id)`](#tilemap_free) | — | Libera un mapa de tiles |  |
| [`tilemap_get(id, layer, x, y)`](#tilemap_get) | Int | Una celda de una capa (0 la primera): el tile (1 el primer fotograma del tileset, 0 vacía) más 16384 si va en espejo de izquierda a derecha y 32768 si de arriba abajo; 0 fuera del mapa |  |
| [`tilemap_height(id)`](#tilemap_height) | Int | El alto de un mapa de tiles en celdas |  |
| [`tilemap_layer_add(id)`](#tilemap_layer_add) | Int | Una capa vacía nueva al final: su número, o -1 (como mucho hay 8) |  |
| [`tilemap_layer_move(id, from, to)`](#tilemap_layer_move) | Bool | Mueve una capa a otro puesto (las de en medio se corren uno) |  |
| [`tilemap_layer_name(id, layer)`](#tilemap_layer_name) | String | El nombre de una capa |  |
| [`tilemap_layer_remove(id, layer)`](#tilemap_layer_remove) | Bool | Quita una capa (las de detrás bajan un puesto); falso si es la única |  |
| [`tilemap_layer_set(id, layer, name, type, visible)`](#tilemap_layer_set) | — | Nombre (hasta 31 caracteres), tipo y si se ve de una capa |  |
| [`tilemap_layer_type(id, layer)`](#tilemap_layer_type) | Int | El tipo de una capa (0 tiles; el editor usa otros para choques y objetos) |  |
| [`tilemap_layer_visible(id, layer)`](#tilemap_layer_visible) | Bool | Si una capa se ve (para el editor) |  |
| [`tilemap_layers(id)`](#tilemap_layers) | Int | Cuántas capas tiene un mapa de tiles |  |
| [`tilemap_load(id, filename)`](#tilemap_load) | Bool | Carga en id un mapa de tiles (IFF FORM FMAP, el que guarda el editor de mapas de Forja); falso si no lo es |  |
| [`tilemap_object_add(id, x, y, kind)`](#tilemap_object_add) | Int | Un objeto nuevo de esa clase (un texto: "jugador", "moneda"...) en x, y en píxeles del mapa: su número (0 el primero), o -1 (como mucho 256) |  |
| [`tilemap_object_find(id, kind, from)`](#tilemap_object_find) | Int | El primer objeto de esa clase desde el número from; -1 si no hay (para encontrar al jugador, o recorrer los enemigos) |  |
| [`tilemap_object_kind(id, object)`](#tilemap_object_kind) | String | La clase de un objeto |  |
| [`tilemap_object_move(id, object, x, y)`](#tilemap_object_move) | — | Lleva un objeto a x, y |  |
| [`tilemap_object_name(id, object)`](#tilemap_object_name) | String | El nombre de un objeto |  |
| [`tilemap_object_remove(id, object)`](#tilemap_object_remove) | Bool | Quita un objeto (los de detrás bajan un puesto) |  |
| [`tilemap_object_set(id, object, kind, name, sprite)`](#tilemap_object_set) | — | Clase, nombre (hasta 31 caracteres cada uno) y fichero del sprite de un objeto |  |
| [`tilemap_object_sprite(id, object)`](#tilemap_object_sprite) | String | El fichero del sprite de un objeto ("" si no tiene) |  |
| [`tilemap_object_x(id, object)`](#tilemap_object_x) | Int | Dónde está un objeto: x en píxeles del mapa |  |
| [`tilemap_object_y(id, object)`](#tilemap_object_y) | Int | Dónde está un objeto: y en píxeles del mapa |  |
| [`tilemap_objects(id)`](#tilemap_objects) | Int | Cuántos objetos tiene el mapa |  |
| [`tilemap_resize(id, width, height)`](#tilemap_resize) | Bool | Tamaño nuevo en celdas: lo que cabe se queda, desde la esquina de arriba a la izquierda, y las celdas nuevas van vacías |  |
| [`tilemap_save(id, filename)`](#tilemap_save) | Bool | Guarda un mapa de tiles en IFF FORM FMAP; falso si no se puede |  |
| [`tilemap_set(id, layer, x, y, value)`](#tilemap_set) | — | Pone una celda de una capa (como la da tilemap_get); nada fuera del mapa |  |
| [`tilemap_set_tileset(id, filename)`](#tilemap_set_tileset) | — | El nombre del fichero del tileset del mapa (un IFF del editor de sprites de Forja: un BOB con un fotograma por tile) |  |
| [`tilemap_tile_size(id)`](#tilemap_tile_size) | Int | El lado de los tiles de un mapa en píxeles (8, 16 o 32) |  |
| [`tilemap_tileset(id)`](#tilemap_tileset) | String | El nombre del fichero del tileset del mapa, como va guardado en él ("" si no tiene) |  |
| [`tilemap_width(id)`](#tilemap_width) | Int | El ancho de un mapa de tiles en celdas (0 si no hay) |  |
| [`vblank_count()`](#vblank_count) | Int | Las imágenes mostradas (VBlanks) desde la primera llamada, que da 0 |  |
| [`video_pal()`](#video_pal) | Bool | true en un Amiga PAL (50 imágenes por segundo), false en NTSC (60) |  |

<a id="beam_line"></a>

#### [`beam_line()`](#graphics_advanced_table) → `Int` · [índice](#indice)

Devuelve la línea que dibuja ahora el haz de vídeo: 0 arriba de la imagen, hasta 312 en PAL (262 en NTSC). Lee
`VPOSR` y `VHPOSR` hasta que salen de la misma línea: nunca medio número de una y medio de la siguiente. Para medir
cuánto de la imagen gasta una parte de una demo: la línea antes y después.

Ver también: [`beam_lines`](#beam_lines), [`vblank_count`](#vblank_count).

<a id="beam_lines"></a>

#### [`beam_lines()`](#graphics_advanced_table) → `Int` · [índice](#indice)

Devuelve las líneas de una imagen de la pantalla: 313 en PAL, 263 en NTSC (las del monitor que usa graphics; si no,
las de la máquina). Con `beam_line`, la parte de la imagen que se ha gastado.

Ver también: [`beam_line`](#beam_line), [`video_pal`](#video_pal).

<a id="bitmap_blit"></a>

#### [`bitmap_blit(src_id, sx, sy, w, h, dx, dy)`](#graphics_advanced_table) · [índice](#indice)

- `src_id`: el bitmap de origen.
- `sx`, `sy`: la esquina de la parte que se copia, dentro del bitmap.
- `w`, `h`: su tamaño.
- `dx`, `dy`: dónde va en el destino de los `gfx_*`.

Copia esa parte del bitmap tal cual, color 0 incluido. Es la forma rápida de poner un fondo o una pantalla
preparada. Lo que se sale del bitmap o del destino no se copia. En una pantalla sin ventana (también la de scroll) o
en otro bitmap, Dash programa el blitter él mismo: una sola pasada para todos los planos si los dos bitmaps son
entrelazados.

Ver también: [`bitmap_blit_mask`](#bitmap_blit_mask), [`bob_paste`](#bob_paste).

<a id="bitmap_blit_mask"></a>

#### [`bitmap_blit_mask(src_id, mask_id, sx, sy, w, h, dx, dy)`](#graphics_advanced_table) · [índice](#indice)

- `src_id`: el bitmap de origen.
- `mask_id`: un bitmap del mismo ancho que dice dónde se copia: los píxeles con el primer plano a 1 (color impar).
- `sx`, `sy`, `w`, `h`, `dx`, `dy`: como en `bitmap_blit`.

Copia solo donde la máscara lo dice; lo demás deja ver lo que había. Si los anchos no coinciden, no hace nada. Un
BOB hace su máscara solo: para imágenes con color 0 transparente es más cómodo `bob_paste`.

Ver también: [`bitmap_blit`](#bitmap_blit), [`bob_paste`](#bob_paste).

<a id="bitmap_create"></a>

#### [`bitmap_create(id, width, height, depth)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del bitmap, de 0 a 31 (los mismos que los BOBs).
- `width`, `height`: el tamaño en píxeles.
- `depth`: la profundidad, de 1 a 8. Con 0, la de la pantalla donde se dibuja y en su formato, también el de una
  tarjeta gráfica: para preparar algo sin que se vea (imágenes, iconos y colores RGB incluidos) y copiarlo a la
  ventana de una vez, sin parpadeo.

Crea un bitmap vacío (todo color 0) fuera de pantalla; el que hubiera en ese número se libera. Devuelve `false` con
medidas fuera de rango o sin memoria.

Ver también: [`bitmap_draw_to`](#bitmap_draw_to), [`bitmap_blit`](#bitmap_blit).

<a id="bitmap_draw_screen"></a>

#### [`bitmap_draw_screen()`](#graphics_advanced_table) · [índice](#indice)

Los `gfx_*` vuelven a dibujar donde dibujaban antes del `bitmap_draw_to`: la ventana o la pantalla.

Ver también: [`bitmap_draw_to`](#bitmap_draw_to).

<a id="bitmap_draw_to"></a>

#### [`bitmap_draw_to(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del bitmap, de 0 a 31 (los mismos que los BOBs).
Desde ahora los `gfx_*` dibujan en ese bitmap (o BOB) en vez de en la pantalla, hasta `bitmap_draw_screen`. Las
coordenadas cuentan desde su esquina. Lo que se sale del bitmap se recorta, como en una ventana.

Ver también: [`bitmap_draw_screen`](#bitmap_draw_screen), [`bob_create`](#bob_create).

<a id="bitmap_free"></a>

#### [`bitmap_free(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del bitmap, de 0 a 31 (los mismos que los BOBs).

Libera el bitmap. Si se estaba dibujando en él, se vuelve a dibujar en la pantalla.

Ver también: [`bitmap_create`](#bitmap_create).

<a id="bitmap_load"></a>

#### [`bitmap_load(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del bitmap, de 0 a 31 (los mismos que los BOBs).
- `filename`: una imagen IFF ILBM, comprimida o no.

La carga en el bitmap. En una pantalla propia, la paleta pasa a ser la de la imagen; el Workbench se queda con la
suya. Devuelve `false` si no se puede leer o no es un ILBM.

Ver también: [`bitmap_blit`](#bitmap_blit), [`bob_load_colors`](#bob_load_colors), [`image_load`](#image_load).

<a id="bitmap_save"></a>

#### [`bitmap_save(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del bitmap, de 0 a 31 (los mismos que los BOBs).
- `filename`: el fichero.

Lo guarda como IFF ILBM sin comprimir, con la paleta de la pantalla del programa o de la ventana. Devuelve `false`
si no se puede escribir, o si el bitmap es de más de 8 planos (uno de `bitmap_create` con profundidad 0 en una
tarjeta gráfica).

Ver también: [`bitmap_load`](#bitmap_load).

<a id="blit_beam"></a>

#### [`blit_beam(x1, y1, x2, y2, width, color)`](#graphics_advanced_table) · [índice](#indice)

- `x1`, `y1`, `x2`, `y2`: de dónde a dónde va el rayo (su línea de en medio).
- `width`: el grueso, en píxeles; 1, una línea.
- `color`: el color; 0 borra.

Una línea gruesa: un rayo láser de recreativa. Recto (a lo ancho o a lo alto) es un rectángulo; inclinado, un
paralelogramo que rellena el blitter con su relleno de áreas, a trozos para no rellenar más de lo que ocupa. Lo que
se sale se corta. Para borrarlo, el mismo con color 0.

Ver también: [`blit_rect`](#blit_rect), [`blit_line`](#blit_line).

<a id="blit_line"></a>

#### [`blit_line(x1, y1, x2, y2, color)`](#graphics_advanced_table) · [índice](#indice)

- `x1`, `y1`, `x2`, `y2`: los dos extremos.
- `color`: el color (de la paleta).

Una línea de un píxel con el blitter que programa Dash, una pasada por plano, sin pasar por el sistema: rápida en la
pantalla de scroll, en una pantalla sin ventana o en un bitmap (`bitmap_draw_to`). Lo que se sale se corta. En una
ventana, la del sistema.

Ver también: [`blit_rect`](#blit_rect), [`blit_beam`](#blit_beam), [`gfx_line`](#gfx_line).

<a id="blit_rect"></a>

#### [`blit_rect(x, y, w, h, color)`](#graphics_advanced_table) · [índice](#indice)

- `x`, `y`: la esquina de arriba a la izquierda.
- `w`, `h`: el ancho y el alto.
- `color`: el color; 0 borra.

Un rectángulo relleno con el blitter que programa Dash: una pasada por plano, sin leer ninguna imagen. Para un láser
recto, una barra o borrar lo que se pintó en la imagen de antes. Lo que se sale se corta.

Ver también: [`blit_beam`](#blit_beam), [`gfx_rect`](#gfx_rect).

<a id="bob_collision"></a>

#### [`bob_collision(id1, id2)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id1`, `id2`: dos BOBs distintos.

Devuelve `true` si se tocan sus píxeles no transparentes, con sus posiciones y fotogramas de ahora. Mira primero
los rectángulos y luego los píxeles de la parte común.

Ver también: [`sprite_collision`](#sprite_collision).

<a id="bob_create"></a>

#### [`bob_create(id, width, height, depth)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
- `width`, `height`: el tamaño de la imagen; si el ancho es múltiplo del alto, salen fotogramas cuadrados.
- `depth`: la profundidad, de 1 a 8; la de la pantalla, normalmente.

Crea un BOB vacío (todo color 0, transparente). Se dibuja en él con `bitmap_draw_to(id)` y los `gfx_*`, y
`bitmap_draw_screen()` vuelve a la pantalla.

Ver también: [`bitmap_draw_to`](#bitmap_draw_to), [`bob_draw`](#bob_draw).

<a id="bob_draw"></a>

#### [`bob_draw(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
Lo pinta en su posición y fotograma, guardando antes lo que tapa. Si ya estaba pintado, primero lo quita del sitio
de antes: para moverlo basta `bob_pos` y `bob_draw`. Con varios BOBs que se tocan (a menos de 16 píxeles), se quitan
en orden inverso al que se pintaron. Con `screen_double_buffer`, cada búfer guarda lo suyo: en cada imagen,
`bob_erase` y `bob_draw` en el búfer escondido. Se recorta a los bordes del bitmap.

Ver también: [`bob_erase`](#bob_erase), [`bob_paste`](#bob_paste), [`bob_pos`](#bob_pos).

<a id="bob_erase"></a>

#### [`bob_erase(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
Lo quita devolviendo lo que tapaba donde dibujan ahora los `gfx_*`. Con `screen_double_buffer`, en el búfer
escondido: el que se ve guarda su BOB hasta que le toca otra vez.

Ver también: [`bob_draw`](#bob_draw).

<a id="bob_frame"></a>

#### [`bob_frame(id, frame)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
- `frame`: el fotograma, desde 0; da la vuelta (con 4 fotogramas, el 5 es el 1).

Elige el fotograma del siguiente `bob_draw`.

Ver también: [`bob_frames`](#bob_frames), [`bob_frame_width`](#bob_frame_width).

<a id="bob_frame_width"></a>

#### [`bob_frame_width(id, width)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
- `width`: el ancho de cada fotograma en píxeles.

Dice que la imagen es una tira de fotogramas de ese ancho, cuando no son cuadrados.

Ver también: [`bob_frame`](#bob_frame), [`bob_frames`](#bob_frames).

<a id="bob_frames"></a>

#### [`bob_frames(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.

Devuelve cuántos fotogramas tiene; 0 si no hay ese BOB.

Ver también: [`bob_frame`](#bob_frame).

<a id="bob_free"></a>

#### [`bob_free(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.

Lo quita de la pantalla si estaba pintado y libera su memoria.

Ver también: [`bob_erase`](#bob_erase).

<a id="bob_height"></a>

#### [`bob_height(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.

Devuelve el alto; 0 si no hay ese BOB.

Ver también: [`bob_width`](#bob_width).

<a id="bob_load"></a>

#### [`bob_load(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
- `filename`: una imagen IFF ILBM. Si es más ancha que alta y su ancho es múltiplo del alto, son fotogramas
  cuadrados uno al lado de otro; los del editor de sprites de Forja dicen su ancho de fotograma.

Carga el BOB. Su color 0 es transparente. En una pantalla propia, la paleta pasa a ser la de la imagen; para
ponerla en otro sitio de la paleta, `bob_load_colors`. Devuelve `false` si no se puede leer.

Ver también: [`bob_load_colors`](#bob_load_colors), [`bob_draw`](#bob_draw), [`bob_frame_width`](#bob_frame_width).

<a id="bob_load_colors"></a>

#### [`bob_load_colors(filename, first)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `filename`: una imagen IFF con paleta.
- `first`: desde qué color de la pantalla se ponen.

Copia la paleta de la imagen en la de la pantalla (la propia o la de la ventana), desde el color `first`. Devuelve
cuántos colores puso, 0 si el fichero no tiene paleta.

Ver también: [`bob_load`](#bob_load), [`gfx_rgb8`](#gfx_rgb8).

<a id="bob_paste"></a>

#### [`bob_paste(id, frame, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
- `frame`: el fotograma.
- `x`, `y`: dónde.

Pinta ese fotograma en `x`, `y` con su color 0 transparente, sin guardar lo que tapa ni moverlo de donde esté.
Para juegos que repintan la pantalla entera en cada fotograma, y para dibujar el mismo BOB en muchos sitios. Se
recorta a los bordes del bitmap, así que un BOB puede entrar por un lado. En una pantalla (sin ventana) Dash programa
el blitter él mismo: una pasada por plano con la máscara, o una sola para todos en una pantalla de
`scroll_screen_open`. Un BOB de 16 x 16 de 5 planos tarda 0,34 ms en un A1200 y 0,9 en un A500 (con el blitter del
sistema eran 1,6 y 3,4).

Ver también: [`bob_draw`](#bob_draw), [`screen_double_buffer`](#screen_double_buffer).

<a id="bob_pos"></a>

#### [`bob_pos(id, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.
- `x`, `y`: la posición de su esquina en el destino.

Cambia dónde irá; se ve en el siguiente `bob_draw`.

Ver también: [`bob_draw`](#bob_draw).

<a id="bob_width"></a>

#### [`bob_width(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del BOB, de 0 a 31.

Devuelve el ancho de un fotograma; 0 si no hay ese BOB.

Ver también: [`bob_height`](#bob_height).

<a id="copper_color"></a>

#### [`copper_color(index, rgb)`](#graphics_advanced_table) · [índice](#indice)

- `index`: el color, de 0 a 31.
- `rgb`: el color en 12 bits, `0xRGB`: `0xF00` rojo, `0x00F` azul.

Cambia ese color desde la línea de la espera anterior. Varias esperas con un color cada una hacen un degradado de
fondo.

Ver también: [`copper_wait`](#copper_wait), [`copper_move`](#copper_move).

<a id="copper_count"></a>

#### [`copper_count()`](#graphics_advanced_table) → `Int` · [índice](#indice)

Devuelve cuántas instrucciones tiene la lista: el número que tendrá la siguiente, para `copper_set`.

Ver también: [`copper_set`](#copper_set).

<a id="copper_create"></a>

#### [`copper_create(size)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `size`: cuántas instrucciones caben; 0 = 64. Cada `copper_wait`, `copper_move` o `copper_color` es una.

Empieza una lista del copper vacía. Después van las instrucciones, `copper_end` y `copper_install`. Hay una sola
lista: si había una instalada, se sigue viendo hasta que `copper_install` pone la nueva en su sitio (sin una imagen
sin lista entre las dos). Devuelve `false` sin memoria.

Ver también: [`copper_wait`](#copper_wait), [`copper_color`](#copper_color), [`copper_install`](#copper_install).

<a id="copper_end"></a>

#### [`copper_end()`](#graphics_advanced_table) · [índice](#indice)

Cierra la lista. Va después de la última instrucción y antes de `copper_install`.

Ver también: [`copper_install`](#copper_install).

<a id="copper_free"></a>

#### [`copper_free()`](#graphics_advanced_table) · [índice](#indice)

Quita la lista de la pantalla y libera su memoria. Al acabar el programa se quita sola.

Ver también: [`copper_install`](#copper_install).

<a id="copper_install"></a>

#### [`copper_install()`](#graphics_advanced_table) · [índice](#indice)

Pone la lista en marcha en la pantalla del programa (o en la de la ventana, que puede ser el Workbench: mejor una
pantalla propia). Funciona por el sistema, sin quitarle el control. Una instrucción de la lista instalada se cambia
con `copper_set`; para otra lista, `copper_create` y las instrucciones nuevas: la de antes se ve hasta este
`copper_install`.

Ver también: [`copper_free`](#copper_free), [`copper_create`](#copper_create), [`copper_set`](#copper_set).

<a id="copper_move"></a>

#### [`copper_move(reg, value)`](#graphics_advanced_table) · [índice](#indice)

- `reg`: el registro del chip de vídeo, como desplazamiento desde 0xDFF000: 0x180 es COLOR00.
- `value`: el valor de 16 bits.

Escribe ese valor en el registro cuando el copper llega a esta instrucción. Para efectos que no son de color; un
registro equivocado puede estropear la imagen hasta que se quite la lista.

Ver también: [`copper_color`](#copper_color).

<a id="copper_set"></a>

#### [`copper_set(i, value)`](#graphics_advanced_table) · [índice](#indice)

- `i`: la instrucción, desde 0, en el orden en que se añadieron (`copper_wait`, `copper_move`, `copper_color` y
  `copper_end` cuentan una cada una). `copper_count()` antes de añadir una da su número.
- `value`: en un `copper_move` o un `copper_color`, el valor nuevo (`0xRGB` en un color); en un `copper_wait`, la
  línea nueva.

Cambia esa instrucción. Si la lista está instalada se ve enseguida: la pantalla se rehace por el sistema
(`MakeScreen` y `RethinkDisplay`, unos milisegundos), así que es para cambios de vez en cuando (un editor que manda
colores a una demo en marcha), no para cada imagen. Un número que no es de la lista no hace nada.

Ver también: [`copper_count`](#copper_count), [`copper_install`](#copper_install).

<a id="copper_wait"></a>

#### [`copper_wait(y, x)`](#graphics_advanced_table) · [índice](#indice)

- `y`: la línea de la pantalla, contando desde arriba de la pantalla del programa.
- `x`: la posición en la línea; 0 = el principio.

El copper espera a que el haz llegue ahí antes de seguir con la lista. Las líneas van en orden: una espera a una
línea ya pasada no se cumple hasta el siguiente fotograma.

Ver también: [`copper_color`](#copper_color), [`copper_move`](#copper_move).

<a id="scroll_back"></a>

#### [`scroll_back(bitmap)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `bitmap`: el bitmap de detrás (`bitmap_create`), al menos tan grande como la pantalla, con tantos planos como la
  pantalla o uno menos; -1 lo quita.

La pantalla de scroll pasa a tener dos campos de juego (dual playfield): delante, el suyo, el que mueven
`scroll_set` y `scroll_camera`; detrás, este bitmap, con su propia ventana (`scroll_back_set`) y en franjas
(`scroll_strip`). El color 0 de los dos es el fondo. La pantalla de delante, de 3 planos como mucho (`scroll_screen_open`
con 2 o 3): sus colores son el 0 a 7; los del de detrás, el 8 a 15 (el 8, transparente). Se dibuja en él con
`bitmap_draw_to`. Va con `scroll_bar`, `screen_double_buffer` y los sprites. Devuelve `false` sin pantalla de scroll,
con un bitmap pequeño o con más planos, si la pantalla tiene más de 3 planos o una lista de `copper_install`.

Ver también: [`scroll_back_set`](#scroll_back_set), [`scroll_strip`](#scroll_strip), [`scroll_screen_open`](#scroll_screen_open).

<a id="scroll_back_set"></a>

#### [`scroll_back_set(x, y)`](#graphics_advanced_table) · [índice](#indice)

- `x`, `y`: la esquina de la ventana del campo de detrás en su bitmap (se queda dentro).

Donde mira el campo de detrás, arriba de la pantalla (y en las franjas sin `scroll_strip`). Con
`screen_double_buffer` se ve con el siguiente `screen_flip`.

Ver también: [`scroll_back`](#scroll_back), [`scroll_strip`](#scroll_strip).

<a id="scroll_bar"></a>

#### [`scroll_bar(bitmap, lines)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `bitmap`: el bitmap que se ve abajo (`bitmap_create`), tan ancho como la pantalla y con sus planos.
- `lines`: las líneas de abajo que lo enseñan; 0 lo quita.

Parte la pantalla de scroll con el copper, como los juegos de 8 y 16 bits: arriba el nivel, que se mueve, y en las
últimas `lines` líneas las primeras del bitmap, quietas (el marcador, las vidas). No hay que copiar nada en cada
imagen: se dibuja en el bitmap (`bitmap_draw_to` y los `gfx_*`) solo cuando cambia, y se ve enseguida. Vale con
`screen_double_buffer`: el marcador es el mismo para los dos búferes. El bitmap no puede liberarse mientras se ve
(`bitmap_free` quita el marcador). Devuelve `false` sin pantalla de scroll, con un bitmap que no está en memoria de
chip, más estrecho o con menos planos que la pantalla, si hay una lista de `copper_install` en la pantalla o si la
lista del copper no es la que Dash conoce.

Ver también: [`scroll_screen_open`](#scroll_screen_open), [`bitmap_create`](#bitmap_create), [`bitmap_draw_to`](#bitmap_draw_to).

<a id="scroll_camera"></a>

#### [`scroll_camera(x, y)`](#graphics_advanced_table) · [índice](#indice)

- `x`, `y`: la esquina de lo que se ve, en píxeles del nivel; se queda dentro del mapa.

Pinta en el búfer donde se dibuja las columnas de tiles que entran (cada búfer de `screen_double_buffer` las suyas)
y pone la ventana donde toca con `scroll_set`. Moverse 2 píxeles por imagen pinta una columna cada 8 imágenes. En
cada imagen: `bob_erase` de lo que se mueve, `scroll_camera`, `bob_draw` y `screen_flip`.

Ver también: [`scroll_map`](#scroll_map), [`scroll_x`](#scroll_x), [`bob_draw`](#bob_draw).

<a id="scroll_flash"></a>

#### [`scroll_flash(rgb, level)`](#graphics_advanced_table) · [índice](#indice)

- `rgb`: el color del destello, `0xRRGGBB` (blanco: `0xFFFFFF`).
- `level`: cuánto, de 0 (nada) a 255 (todo de ese color).

Todos los colores de la pantalla de scroll (también los de `scroll_raster` y los de los sprites) van ese tanto hacia
`rgb`, con el copper, hasta que se cambie: para un destello que se apaga, bájalo en cada imagen (220, 180, 140...) y
acaba con 0.

Ver también: [`scroll_raster`](#scroll_raster), [`scroll_shake`](#scroll_shake).

<a id="scroll_map"></a>

#### [`scroll_map(map, layer, bob)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `map`: el mapa de tiles (`tilemap_create` o `tilemap_load`).
- `layer`: la capa que se pinta.
- `bob`: el BOB con los tiles: el tile n del mapa es su fotograma n - 1; sus fotogramas dan el tamaño de la celda.

Une una capa de un mapa a la pantalla de scroll: desde ahora `scroll_camera` la enseña. El bitmap guarda una franja
del nivel que da la vuelta, así que el mapa puede ser todo lo largo que se quiera: lo que sobra del ancho total
sobre el visible tiene que caber al menos una columna de tiles (`total_width` >= `width` * 2 + el tile). Los tiles se
copian tal cual, color 0 incluido; las celdas vacías quedan en color 0. Devuelve `false` sin pantalla de scroll, si
no hay ese mapa, capa o BOB o si el bitmap es estrecho. Tras cambiar el mapa entero (otro `tilemap_load`), otra vez
`scroll_map`; un `tilemap_set` se ve solo.

Ver también: [`scroll_camera`](#scroll_camera), [`scroll_screen_open`](#scroll_screen_open), [`tilemap_create`](#tilemap_create).

<a id="scroll_raster"></a>

#### [`scroll_raster(line, index, rgb)`](#graphics_advanced_table) · [índice](#indice)

- `line`: la línea de la pantalla de scroll desde la que cambia.
- `index`: el color, de 0 a 31 (hasta 255 en AGA).
- `rgb`: el color nuevo, `0xRRGGBB` (exacto en AGA; en OCS y ECS, 4 bits por componente); menor que 0 quita el
  cambio.

El copper cambia ese color desde esa línea hacia abajo, en cada imagen: un degradado de cielo (el color 0 cada pocas
líneas), agua de otro tono, más colores que los de la paleta. Se queda hasta que se quita; llamarla otra vez con la
misma línea y color cambia el valor. En el marcador de `scroll_bar` vuelven los colores de la paleta. Hasta 64.

Ver también: [`scroll_raster_clear`](#scroll_raster_clear), [`scroll_flash`](#scroll_flash), [`copper_color`](#copper_color).

<a id="scroll_raster_clear"></a>

#### [`scroll_raster_clear()`](#graphics_advanced_table) · [índice](#indice)

Quita todos los cambios de color de `scroll_raster`.

Ver también: [`scroll_raster`](#scroll_raster).

<a id="scroll_screen_open"></a>

#### [`scroll_screen_open(width, height, total_width, total_height, depth)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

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

Ver también: [`scroll_set`](#scroll_set), [`scroll_map`](#scroll_map), [`screen_double_buffer`](#screen_double_buffer), [`screen_close`](#screen_close).

<a id="scroll_set"></a>

#### [`scroll_set(x, y)`](#graphics_advanced_table) · [índice](#indice)

- `x`, `y`: la esquina de arriba a la izquierda de lo que se ve, dentro del bitmap; se queda dentro de él.

Mueve la ventana de una pantalla de `scroll_screen_open`. Sin doble búfer se ve en la imagen siguiente: en un bucle,
`wait_vblank` y después `scroll_set`. Con `screen_double_buffer`, se ve en el siguiente `screen_flip`, a la vez que
lo dibujado para esa posición. Dash escribe los punteros de los planos y `BPLCON1` en la lista del copper durante el
retrazado: unos microsegundos (con `ScrollVPort` eran 5 ms en un A500).

Ver también: [`scroll_x`](#scroll_x), [`scroll_camera`](#scroll_camera), [`screen_flip`](#screen_flip).

<a id="scroll_shake"></a>

#### [`scroll_shake(dx, dy)`](#graphics_advanced_table) · [índice](#indice)

- `dx`: píxeles a los lados, de -8 a 8.
- `dy`: líneas arriba o abajo, de -16 a 16.

Mueve lo que se ve de la pantalla de scroll (los dos campos y los sprites de `sprite_put`) sin volver a dibujar nada:
para que tiemble con una explosión, otros valores pequeños en cada imagen y 0, 0 al acabar. Lo que entra por arriba o
por abajo es del color 0; el marcador de `scroll_bar` no se mueve. `scroll_camera` pinta también las columnas que
enseña el temblor.

Ver también: [`scroll_flash`](#scroll_flash), [`scroll_camera`](#scroll_camera).

<a id="scroll_strip"></a>

#### [`scroll_strip(line, x)`](#graphics_advanced_table) · [índice](#indice)

- `line`: la línea de la pantalla donde empieza la franja (0 arriba).
- `x`: la columna del bitmap de detrás que se ve desde ahí; menor que 0 quita la franja.

Desde esa línea hasta la siguiente franja, el campo de detrás (sin `scroll_back`, el de la propia pantalla) enseña
su bitmap desde la columna `x`: cada franja va a su velocidad (parallax). Lo hace el copper, cambiando los punteros
de los planos y el desplazamiento fino en esa línea, así que no se copia nada. Se llama en cada imagen con la `x`
nueva: estrellas a 1/4 de la cámara, montañas a 1/2... Para que dé la vuelta, dibuja el bitmap dos veces seguido y
usa `x % ancho`. Hasta 16 franjas.

Ver también: [`scroll_back`](#scroll_back), [`scroll_back_set`](#scroll_back_set), [`scroll_strip_at`](#scroll_strip_at), [`scroll_raster`](#scroll_raster).

<a id="scroll_strip_at"></a>

#### [`scroll_strip_at(line, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `line`: la línea de la pantalla donde empieza la franja (0 arriba).
- `x`: la columna del bitmap que se ve desde ahí; menor que 0 quita la franja.
- `y`: la fila del bitmap que se ve en esa línea; menor que 0, las filas de la ventana, como `scroll_strip`.

Como `scroll_strip`, y además la franja puede enseñar otra parte del bitmap en vertical. Así se hace un fondo lejano
en una pantalla de un solo campo (por ejemplo de 8 planos, que no admite `scroll_back`): se dibuja una vez en unas
filas del bitmap que no se ven (debajo del nivel) y una franja las enseña a su velocidad. Otra franja más abajo, con
`scroll_strip`, vuelve al nivel a la velocidad de la cámara. Lo hace el copper, sin copiar nada.

Ver también: [`scroll_strip`](#scroll_strip), [`scroll_camera`](#scroll_camera), [`scroll_screen_open`](#scroll_screen_open).

<a id="scroll_touch"></a>

#### [`scroll_touch(x, w)`](#graphics_advanced_table) · [índice](#indice)

- `x`: la primera columna de píxeles del nivel.
- `w`: cuántas.

Las columnas de tiles del mapa de `scroll_map` que caen ahí se vuelven a pintar la próxima vez que `scroll_camera`
las enseñe (en cada búfer, en su turno). Para borrar lo que se pintó encima sin guardar el fondo (partículas, una
imagen pegada con `bob_paste`) o tras cambiar celdas con `tilemap_set` de una vez.

Ver también: [`scroll_camera`](#scroll_camera), [`tilemap_set`](#tilemap_set).

<a id="scroll_x"></a>

#### [`scroll_x()`](#graphics_advanced_table) → `Int` · [índice](#indice)

Devuelve la x de lo que se ve dentro del bitmap: la de `scroll_set`, o la que puso `scroll_camera`. Un BOB en la x
`wx` del nivel va en `wx - camara + scroll_x()` del bitmap.

Ver también: [`scroll_y`](#scroll_y), [`scroll_camera`](#scroll_camera).

<a id="scroll_y"></a>

#### [`scroll_y()`](#graphics_advanced_table) → `Int` · [índice](#indice)

Devuelve la y de lo que se ve dentro del bitmap.

Ver también: [`scroll_x`](#scroll_x).

<a id="soft_sprite_clear"></a>

#### [`soft_sprite_clear(id, color)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.
- `color`: el color; 0 lo deja todo transparente.

Pinta todo el sprite de un color.

Ver también: [`soft_sprite_pixel`](#soft_sprite_pixel).

<a id="soft_sprite_create"></a>

#### [`soft_sprite_create(id, width, height, depth)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.
- `width`, `height`: el tamaño en píxeles.
- `depth`: la profundidad de su imagen (los colores, como en una pantalla).

Crea un sprite por software vacío, transparente, para el destino actual de los `gfx_*`. Se dibuja con
`soft_sprite_pixel` o `soft_sprite_row`. Devuelve `false` sin destino o sin memoria.

Ver también: [`soft_sprite_pixel`](#soft_sprite_pixel), [`soft_sprite_show`](#soft_sprite_show), [`soft_sprite_pos`](#soft_sprite_pos).

<a id="soft_sprite_free"></a>

#### [`soft_sprite_free(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.

Lo quita (devolviendo lo que tapaba) y libera su memoria.

Ver también: [`soft_sprite_hide`](#soft_sprite_hide).

<a id="soft_sprite_hide"></a>

#### [`soft_sprite_hide(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.

Lo quita devolviendo lo que tapaba.

Ver también: [`soft_sprite_show`](#soft_sprite_show).

<a id="soft_sprite_pixel"></a>

#### [`soft_sprite_pixel(id, x, y, color)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.
- `x`, `y`: el píxel dentro del sprite.
- `color`: el color; 0 = transparente.

Ver también: [`soft_sprite_clear`](#soft_sprite_clear).

<a id="soft_sprite_pos"></a>

#### [`soft_sprite_pos(id, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.
- `x`, `y`: la posición nueva.

Lo mueve: si se ve, devuelve el fondo de donde estaba y lo dibuja en el sitio nuevo. Si se dibuja algo debajo
mientras se ve, quítalo antes con `soft_sprite_hide`: si no, al moverlo vuelve el fondo viejo.

Ver también: [`soft_sprite_x`](#soft_sprite_x), [`soft_sprite_show`](#soft_sprite_show).

<a id="soft_sprite_row"></a>

#### [`soft_sprite_row(id, row, plane0, plane1)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.
- `row`: la fila.
- `plane0`, `plane1`: como en `sprite_set_row`.

Pone los 16 primeros píxeles de una fila con el formato de los sprites de hardware, para usar el mismo dibujo.

Ver también: [`sprite_set_row`](#sprite_set_row).

<a id="soft_sprite_show"></a>

#### [`soft_sprite_show(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.

Lo dibuja en su posición, guardando lo que tapa.

Ver también: [`soft_sprite_hide`](#soft_sprite_hide).

<a id="soft_sprite_x"></a>

#### [`soft_sprite_x(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.

Devuelve su posición X.

Ver también: [`soft_sprite_y`](#soft_sprite_y).

<a id="soft_sprite_y"></a>

#### [`soft_sprite_y(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del sprite por software, de 0 a 15.

Devuelve su posición Y.

Ver también: [`soft_sprite_x`](#soft_sprite_x).

<a id="sprite_collision"></a>

#### [`sprite_collision(id1, id2)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id1`, `id2`: dos sprites.

Devuelve `true` si sus rectángulos (16 píxeles por su alto) se tocan. No mira los píxeles transparentes: para eso,
los BOBs y `bob_collision`.

Ver también: [`bob_collision`](#bob_collision).

<a id="sprite_color"></a>

#### [`sprite_color(id, index, r, g, b)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `index`: el color del sprite, de 0 a 2 (sus colores 1 a 3); de 0 a 14 en una pareja acoplada.
- `r`, `g`, `b`: rojo, verde y azul, de 0 a 15.

Cambia un color del sprite. Lo comparte con el sprite de su pareja (el 0 con el 1, el 2 con el 3...).

Ver también: [`sprite_rgb8`](#sprite_rgb8), [`sprite_load_colors`](#sprite_load_colors).

<a id="sprite_create"></a>

#### [`sprite_create(id, width, height)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `width`: no cuenta: los sprites de hardware miden siempre 16 píxeles de ancho.
- `height`: el alto en píxeles.

Crea un sprite vacío, transparente. Su dibujo se pone fila a fila con `sprite_set_row`. Devuelve `false` sin
pantalla propia o si no queda un sprite libre.

Ver también: [`sprite_set_row`](#sprite_set_row), [`sprite_load`](#sprite_load).

<a id="sprite_frame"></a>

#### [`sprite_frame(id, frame)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `frame`: el fotograma, desde 0.

Enseña ese fotograma de un sprite de `sprite_load` o `sprite_load_attached`. Para animarlo, se cambia cada pocos
fotogramas de pantalla. Un fotograma que no existe no hace nada.

Ver también: [`sprite_load`](#sprite_load).

<a id="sprite_free"></a>

#### [`sprite_free(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.

Lo quita y deja libre su sprite de hardware. Al acabar el programa se liberan solos.

Ver también: [`sprite_hide`](#sprite_hide).

<a id="sprite_hide"></a>

#### [`sprite_hide(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.

Lo oculta: lo lleva fuera de la pantalla. Sigue siendo suyo.

Ver también: [`sprite_show`](#sprite_show), [`sprite_free`](#sprite_free).

<a id="sprite_load"></a>

#### [`sprite_load(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `filename`: una imagen IFF ILBM con los fotogramas de 16 píxeles de ancho uno al lado del otro; el alto de la
  imagen es el del sprite.

Crea el sprite con la imagen y enseña el primer fotograma (`sprite_frame` cambia de fotograma). Sus colores son los
1 a 3 de la imagen; el 0 es transparente. No pone los colores: `sprite_load_colors` los toma de la imagen. Devuelve
`false` si no se puede leer el fichero, no hay pantalla propia o no queda un sprite libre.

Ver también: [`sprite_load_colors`](#sprite_load_colors), [`sprite_frame`](#sprite_frame), [`sprite_pos`](#sprite_pos), [`sprite_load_attached`](#sprite_load_attached).

<a id="sprite_load_attached"></a>

#### [`sprite_load_attached(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `filename`: una imagen IFF ILBM de hasta 16 colores, con los fotogramas de 16 píxeles de ancho.

Como `sprite_load`, pero une dos sprites de hardware para tener 15 colores más el transparente: los colores 1 a 15
de la imagen se ven con los colores 17 a 31 de la pantalla. Gasta dos sprites. Devuelve `false` si no queda una
pareja libre.

Ver también: [`sprite_load`](#sprite_load), [`sprite_load_colors`](#sprite_load_colors).

<a id="sprite_load_colors"></a>

#### [`sprite_load_colors(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `filename`: una imagen IFF con paleta: la del sprite, normalmente.

Pone como colores del sprite los colores 1 a 3 de la paleta de la imagen (1 a 15 en una pareja acoplada).
Devuelve `false` si el fichero no tiene paleta o el sprite no existe.

Ver también: [`sprite_load`](#sprite_load), [`bob_load_colors`](#bob_load_colors).

<a id="sprite_mux"></a>

#### [`sprite_mux(width)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `width`: el ancho de los sprites: 16, o 32 o 64 en AGA (todos iguales); 0 los suelta.

Toma los sprites de hardware libres (siete: el 0 es el del puntero) para `sprite_put`, que enseña cada uno muchas
veces en una imagen, uno debajo de otro: un sprite lee su siguiente posición en la línea de después de acabar, así que
vuelve a salir más abajo tras una línea de hueco. Devuelve cuántos tiene (0 si ninguno). Los colores de los sprites
son el 17, el 18 y el 19 de la pantalla, y Dash los copia a las otras parejas (21-23, 25-27, 29-31): ponlos antes,
con `gfx_rgb8`. En la pantalla de scroll, la lista del copper de Dash pone cada parte en su línea, y cuesta poco
en cada imagen; en otra pantalla, Dash rehace la cadena de cada sprite en cada `screen_flip` (más lento).

Ver también: [`sprite_shape`](#sprite_shape), [`sprite_put`](#sprite_put), [`scroll_screen_open`](#scroll_screen_open).

<a id="sprite_pos"></a>

#### [`sprite_pos(id, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `x`, `y`: la posición de su esquina de arriba a la izquierda en la pantalla.

Mueve el sprite. No hay que borrar ni repintar nada.

Ver también: [`sprite_show`](#sprite_show), [`sprite_collision`](#sprite_collision).

<a id="sprite_put"></a>

#### [`sprite_put(shape, x, y)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `shape`: una imagen de `sprite_shape`.
- `x`, `y`: dónde, en la pantalla (no en el nivel).

Enseña la imagen en esta imagen del juego, con un sprite de `sprite_mux` libre en esas líneas: se ve desde el
siguiente `screen_flip`, y en cada imagen hay que volver a ponerlas. Devuelve `false` si los sprites están todos
ocupados en esas líneas (más de siete partes a la misma altura): entonces dibújala como un BOB. Lo que cae fuera de
la pantalla devuelve `true` sin gastar ningún sprite. Hasta 128 por imagen.

Ver también: [`sprite_mux`](#sprite_mux), [`sprite_shape`](#sprite_shape), [`screen_flip`](#screen_flip).

<a id="sprite_rgb8"></a>

#### [`sprite_rgb8(id, index, r, g, b)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `index`: como en `sprite_color`.
- `r`, `g`, `b`: rojo, verde y azul, de 0 a 255; en OCS y ECS solo cuentan los 4 bits de arriba.

Como `sprite_color`, con 8 bits por componente.

Ver también: [`sprite_color`](#sprite_color).

<a id="sprite_set_row"></a>

#### [`sprite_set_row(id, row, plane0, plane1)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.
- `row`: la fila, desde 0.
- `plane0`, `plane1`: 16 bits cada uno; el bit de más a la izquierda es el píxel 0. El color de cada píxel es su bit
  de `plane0` más el doble del de `plane1`: 0 transparente, 1 a 3 los colores del sprite.

Cambia una fila del dibujo del sprite: `sprite_set_row(0, 0, 0xFFFF, 0)` pinta la primera fila con el color 1.

Ver también: [`sprite_create`](#sprite_create).

<a id="sprite_shape"></a>

#### [`sprite_shape(shape, bob, frame)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `shape`: el número de la imagen, de 0 a 63.
- `bob`: un BOB (`bob_create`, `bob_load`).
- `frame`: su fotograma (0 el primero).

Hace la imagen `shape` para `sprite_put` con ese fotograma: sus colores 1 a 3 son los colores 17 a 19 de los
sprites (el 0, transparente; de más planos solo cuentan los dos primeros). Hasta 64 píxeles de ancho y 256 de alto.
Devuelve `false` si no hay ese BOB o ese fotograma.

Ver también: [`sprite_mux`](#sprite_mux), [`sprite_put`](#sprite_put).

<a id="sprite_show"></a>

#### [`sprite_show(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del sprite, de 0 a 7.

Lo enseña en su posición, después de un `sprite_hide`.

Ver también: [`sprite_hide`](#sprite_hide).

<a id="tilemap_create"></a>

#### [`tilemap_create(id, width, height, tile, layers)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `width`, `height`: cuántas celdas de ancho y de alto: hasta 1.048.576 por capa (como 1024 x 1024) con
  cualquier forma, de 1 a 65535 cada lado (un nivel largo: 16000 columnas de 64 filas).
- `tile`: el lado de cada tile en píxeles: 8, 16 o 32.
- `layers`: cuántas capas, de 1 a 8.

Crea un mapa vacío en ese número; el que hubiera se libera. Devuelve `false` con medidas fuera de rango o sin
memoria.

Ver también: [`tilemap_set`](#tilemap_set), [`tilemap_draw`](#tilemap_draw), [`tilemap_load`](#tilemap_load).

<a id="tilemap_draw"></a>

#### [`tilemap_draw(id, layer, bob, tx, ty, tw, th, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.
- `bob`: el BOB del tileset; el tile n es su fotograma n - 1, y cada celda mide lo que un fotograma.
- `tx`, `ty`: la primera celda que se pinta.
- `tw`, `th`: cuántas celdas de ancho y de alto.
- `x`, `y`: dónde va en el destino de los `gfx_*`.

Pinta ese trozo de la capa de una vez. Las celdas vacías dejan ver lo que había debajo. Para desplazar el nivel se
cambian `tx`, `ty` (de celda en celda) o `x`, `y`.

Ver también: [`tilemap_draw_masked`](#tilemap_draw_masked), [`bob_load`](#bob_load).

<a id="tilemap_draw_masked"></a>

#### [`tilemap_draw_masked(id, layer, bob, tx, ty, tw, th, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.
- Lo demás, como en `tilemap_draw`.

Como `tilemap_draw`, pero además el color 0 de cada tile es transparente: para las capas de delante, que dejan ver
el fondo entre sus dibujos.

Ver también: [`tilemap_draw`](#tilemap_draw).

<a id="tilemap_free"></a>

#### [`tilemap_free(id)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Libera el mapa. Al acabar el programa se liberan solos.

<a id="tilemap_get"></a>

#### [`tilemap_get(id, layer, x, y)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.
- `x`, `y`: la celda, desde 0.

Devuelve lo que hay en la celda: 0 vacía; si no, el número del tile (1 es el primer fotograma del tileset), más
16384 si va en espejo de izquierda a derecha y 32768 si va de arriba abajo. El tile solo es `v & 16383`. Fuera
del mapa, 0. En las capas de choques, lo que no es 0 es sólido.

Ver también: [`tilemap_set`](#tilemap_set), [`tilemap_tile_size`](#tilemap_tile_size).

<a id="tilemap_height"></a>

#### [`tilemap_height(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Devuelve su alto en celdas; 0 si no hay mapa.

Ver también: [`tilemap_width`](#tilemap_width).

<a id="tilemap_layer_add"></a>

#### [`tilemap_layer_add(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Añade una capa vacía al final. Devuelve su número, o -1 si ya hay 8.

Ver también: [`tilemap_layer_remove`](#tilemap_layer_remove).

<a id="tilemap_layer_move"></a>

#### [`tilemap_layer_move(id, from, to)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `from`: la capa que se mueve.
- `to`: su puesto nuevo; las de en medio se corren uno.

Ver también: [`tilemap_layer_add`](#tilemap_layer_add).

<a id="tilemap_layer_name"></a>

#### [`tilemap_layer_name(id, layer)`](#graphics_advanced_table) → `String` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.

Devuelve el nombre de la capa.

Ver también: [`tilemap_layer_set`](#tilemap_layer_set).

<a id="tilemap_layer_remove"></a>

#### [`tilemap_layer_remove(id, layer)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.

Quita la capa; las de detrás bajan un puesto. Devuelve `false` si es la única.

Ver también: [`tilemap_layer_add`](#tilemap_layer_add).

<a id="tilemap_layer_set"></a>

#### [`tilemap_layer_set(id, layer, name, type, visible)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.
- `name`: su nombre, hasta 31 letras.
- `type`: su tipo (0 tiles).
- `visible`: si se ve en el editor.

Ver también: [`tilemap_layer_name`](#tilemap_layer_name).

<a id="tilemap_layer_type"></a>

#### [`tilemap_layer_type(id, layer)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.
Devuelve su tipo: 0 tiles. El editor usa otros números para las capas de choques y de objetos.

Ver también: [`tilemap_layer_set`](#tilemap_layer_set).

<a id="tilemap_layer_visible"></a>

#### [`tilemap_layer_visible(id, layer)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.

Devuelve si la capa se ve en el editor. `tilemap_draw` no lo mira.

Ver también: [`tilemap_layer_set`](#tilemap_layer_set).

<a id="tilemap_layers"></a>

#### [`tilemap_layers(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Devuelve cuántas capas tiene.

Ver también: [`tilemap_layer_add`](#tilemap_layer_add).

<a id="tilemap_load"></a>

#### [`tilemap_load(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `filename`: un fichero IFF FORM FMAP, el que guarda el editor de mapas de Forja o de la extensión de VS Code.

Lo carga con sus capas, sus objetos y el nombre de su tileset. Devuelve `false` si no es un mapa.

Ver también: [`tilemap_save`](#tilemap_save), [`tilemap_tileset`](#tilemap_tileset).

<a id="tilemap_object_add"></a>

#### [`tilemap_object_add(id, x, y, kind)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `x`, `y`: dónde, en píxeles del mapa.
- `kind`: su clase, un texto: `"jugador"`, `"moneda"`.

Añade un objeto. Devuelve su número, o -1 si ya hay 256.

Ver también: [`tilemap_object_find`](#tilemap_object_find), [`tilemap_object_set`](#tilemap_object_set).

<a id="tilemap_object_find"></a>

#### [`tilemap_object_find(id, kind, from)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `kind`: la clase que se busca.
- `from`: desde qué número de objeto.

Devuelve el primer objeto de esa clase desde `from`, o -1 si no hay. Para encontrar al jugador:
`tilemap_object_find(0, "jugador", 0)`. Para recorrer todos los enemigos, se vuelve a buscar desde el encontrado
más uno.

Ver también: [`tilemap_object_add`](#tilemap_object_add), [`tilemap_objects`](#tilemap_objects).

<a id="tilemap_object_kind"></a>

#### [`tilemap_object_kind(id, object)`](#graphics_advanced_table) → `String` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.

Devuelve su clase.

Ver también: [`tilemap_object_find`](#tilemap_object_find).

<a id="tilemap_object_move"></a>

#### [`tilemap_object_move(id, object, x, y)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.
- `x`, `y`: el sitio nuevo, en píxeles del mapa.

Ver también: [`tilemap_object_x`](#tilemap_object_x).

<a id="tilemap_object_name"></a>

#### [`tilemap_object_name(id, object)`](#graphics_advanced_table) → `String` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.

Devuelve su nombre.

Ver también: [`tilemap_object_set`](#tilemap_object_set).

<a id="tilemap_object_remove"></a>

#### [`tilemap_object_remove(id, object)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.

Quita el objeto; los de detrás bajan un puesto.

Ver también: [`tilemap_object_add`](#tilemap_object_add).

<a id="tilemap_object_set"></a>

#### [`tilemap_object_set(id, object, kind, name, sprite)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.
- `kind`, `name`: su clase y su nombre, hasta 31 letras cada uno.
- `sprite`: el fichero de su sprite; `""` ninguno.

Ver también: [`tilemap_object_add`](#tilemap_object_add).

<a id="tilemap_object_sprite"></a>

#### [`tilemap_object_sprite(id, object)`](#graphics_advanced_table) → `String` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.

Devuelve el fichero de su sprite; `""` si no tiene.

Ver también: [`tilemap_object_set`](#tilemap_object_set).

<a id="tilemap_object_x"></a>

#### [`tilemap_object_x(id, object)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.

Devuelve su X en píxeles del mapa.

Ver también: [`tilemap_object_y`](#tilemap_object_y).

<a id="tilemap_object_y"></a>

#### [`tilemap_object_y(id, object)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `object`: el número del objeto, desde 0.

Devuelve su Y en píxeles del mapa.

Ver también: [`tilemap_object_x`](#tilemap_object_x).

<a id="tilemap_objects"></a>

#### [`tilemap_objects(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Devuelve cuántos objetos tiene el mapa.

Ver también: [`tilemap_object_find`](#tilemap_object_find).

<a id="tilemap_resize"></a>

#### [`tilemap_resize(id, width, height)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `width`, `height`: el tamaño nuevo en celdas, con los topes de `tilemap_create`.

Lo que cabe se queda, contando desde la esquina de arriba a la izquierda; las celdas nuevas van vacías. Devuelve
`false` sin memoria o con medidas fuera de rango.

Ver también: [`tilemap_create`](#tilemap_create).

<a id="tilemap_save"></a>

#### [`tilemap_save(id, filename)`](#graphics_advanced_table) → `Bool` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `filename`: el fichero.

Guarda el mapa en IFF FORM FMAP. Devuelve `false` si no se puede escribir.

Ver también: [`tilemap_load`](#tilemap_load).

<a id="tilemap_set"></a>

#### [`tilemap_set(id, layer, x, y, value)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `layer`: la capa, desde 0.
- `x`, `y`: la celda.
- `value`: lo que se pone, como lo da `tilemap_get`; 0 la vacía.

Fuera del mapa no hace nada.

Ver también: [`tilemap_get`](#tilemap_get).

<a id="tilemap_set_tileset"></a>

#### [`tilemap_set_tileset(id, filename)`](#graphics_advanced_table) · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.
- `filename`: el fichero del tileset: una imagen IFF con un fotograma por tile, como la del editor de sprites de
  Forja.

Guarda en el mapa el nombre de su tileset. No lo carga: se carga con `bob_load` y se pasa a `tilemap_draw`.

Ver también: [`tilemap_tileset`](#tilemap_tileset).

<a id="tilemap_tile_size"></a>

#### [`tilemap_tile_size(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Devuelve el lado de sus tiles en píxeles: 8, 16 o 32.

<a id="tilemap_tileset"></a>

#### [`tilemap_tileset(id)`](#graphics_advanced_table) → `String` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Devuelve el nombre del fichero del tileset tal como va guardado en el mapa; `""` si no tiene.

Ver también: [`tilemap_set_tileset`](#tilemap_set_tileset), [`bob_load`](#bob_load).

<a id="tilemap_width"></a>

#### [`tilemap_width(id)`](#graphics_advanced_table) → `Int` · [índice](#indice)

- `id`: el número del mapa, de 0 a 7.

Devuelve su ancho en celdas; 0 si no hay mapa.

Ver también: [`tilemap_height`](#tilemap_height).

<a id="vblank_count"></a>

#### [`vblank_count()`](#graphics_advanced_table) → `Int` · [índice](#indice)

Devuelve las imágenes mostradas (las interrupciones de VBlank) desde la primera llamada, que da 0: un servidor de
interrupción las cuenta, y se quita al acabar el programa. Si un bucle de una imagen tarda más, la cuenta sube 2: así
se saben las imágenes perdidas, lo que no dice un tiempo.

Ver también: [`beam_line`](#beam_line), [`wait_vblank`](#wait_vblank).

<a id="video_pal"></a>

#### [`video_pal()`](#graphics_advanced_table) → `Bool` · [índice](#indice)

Devuelve `true` en un Amiga PAL (50 imágenes por segundo) y `false` en uno NTSC (60).

Ver también: [`beam_lines`](#beam_lines).

[Volver al índice](#indice)

<a id="graphics_basic"></a>

### Gráficos básicos

Dibujo con la `graphics.library` del sistema: puntos, líneas, rectángulos, círculos, polígonos y texto, con los
colores de la paleta (lápices).

**Dónde dibujan.** Todos los `gfx_*` dibujan en el destino actual:

- la última ventana abierta, con `Window X ... end` y `X.open` o con `window_create`; `window_use` elige otra;
- la pantalla abierta con `screen_open` o `screen_open_custom`, si no hay ventana;
- un bitmap fuera de pantalla, entre `bitmap_draw_to` y `bitmap_draw_screen`;
- la zona de dibujo de MUI, dentro de la función de `mui_canvas_on_draw`.

Antes de dibujar hay que abrir una de esas cosas. Las coordenadas son píxeles desde la esquina de arriba a la
izquierda del destino. En las ventanas de Dash es la esquina de dentro de los bordes: (0, 0) no pisa la barra de
título. Lo que se sale del destino no se dibuja.

**Colores.** Se dibuja con un número de color de la paleta, el lápiz: `gfx_pen(2)`. Una pantalla de profundidad
3 tiene 8 colores (0 a 7); una de 5, 32. `gfx_rgb` y `gfx_rgb8` cambian cómo se ve un color de la paleta. En el
Workbench los colores son de todos los programas: para cambiarlos sin molestar, abre una pantalla propia. Para
dibujar con un color RGB cualquiera, sin pensar en la paleta, están `color_pen` (Fuentes y colores) y
`gfx_pixel_rgb` (Transparencia y degradados).

**El flujo de siempre:** abrir la pantalla o la ventana, poner los colores, elegir el lápiz, dibujar, esperar
(`key_wait`, un `EventLoop`) y cerrar.

**Ejemplo** (`tests/test_doc_graficos.dash`, que también es un test: se prueba con los demás):

```dash
# Gráficos básicos: una pantalla propia con su paleta, una ventana y unas figuras.

Main
    screen_open_custom(320, 200, 3, "Dibujo")      # profundidad 3: 8 colores, del 0 al 7
    v = window_create("Figuras", 0, 12, 300, 150, 8)
    if v == 0
        Print "no se pudo abrir la ventana"
        screen_close()
        return
    end
    gfx_rgb(2, 15, 0, 0)           # el color 2, rojo
    gfx_rgb(3, 0, 0, 15)           # el 3, azul
    gfx_clear()

    gfx_pen(2)
    gfx_rect(10, 10, 60, 40)       # un rectángulo relleno
    gfx_pen(1)
    gfx_box(10, 10, 60, 40)        # y su borde

    gfx_circle(120, 40, 25)
    gfx_pen(3)
    gfx_flood(120, 40, 1)          # rellena el interior del círculo
    Print "dentro del circulo: #{gfx_pixel_read(120, 40)}"

    gfx_pen(2)
    gfx_poly_begin(200, 15)        # un triángulo
    gfx_poly_add(240, 65)
    gfx_poly_add(160, 65)
    gfx_poly_end()
    Print "triangulo: #{gfx_pixel_read(200, 50)}"

    gfx_pen(1)
    t = "Hola"
    gfx_text_at((300 - gfx_text_len(t)) / 2, 100, t)    # centrado

    time_delay(100)                # dos segundos para verlo; en un programa, key_wait() o un EventLoop
    window_close(v)
    screen_close()
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="graphics_basic_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`gfx_bits_draw(buffer, row, width, height, x, y)`](#gfx_bits_draw) | — | Dibuja una imagen de un bit por píxel en x, y en una llamada: los unos con gfx_pen, los ceros según gfx_mode (BltTemplate) |  |
| [`gfx_box(x1, y1, x2, y2)`](#gfx_box) | — | Dibuja el contorno de un rectángulo |  |
| [`gfx_circle(cx, cy, r)`](#gfx_circle) | — | Dibuja el contorno de un círculo |  |
| [`gfx_circle_fill(cx, cy, r)`](#gfx_circle_fill) | — | Dibuja un círculo relleno |  |
| [`gfx_clear()`](#gfx_clear) | — | Borra con el color 0 |  |
| [`gfx_clear_color(color)`](#gfx_clear_color) | — | Borra con un color |  |
| [`gfx_copy(sx, sy, w, h, dx, dy)`](#gfx_copy) | — | Copia una zona dentro de la ventana |  |
| [`gfx_draw(x, y)`](#gfx_draw) | — | Dibuja una línea del cursor al punto |  |
| [`gfx_ellipse(cx, cy, rx, ry)`](#gfx_ellipse) | — | Dibuja el contorno de una elipse |  |
| [`gfx_ellipse_fill(cx, cy, rx, ry)`](#gfx_ellipse_fill) | — | Dibuja una elipse rellena |  |
| [`gfx_flood(x, y, mode)`](#gfx_flood) | — | Rellena un área (como un cubo de pintura) |  |
| [`gfx_line(x1, y1, x2, y2)`](#gfx_line) | — | Dibuja una línea entre dos puntos |  |
| [`gfx_mode(mode)`](#gfx_mode) | — | Pone el modo de dibujo (JAM1, JAM2, COMPLEMENT, INVERSVID) |  |
| [`gfx_move(x, y)`](#gfx_move) | — | Mueve el cursor de dibujo |  |
| [`gfx_pattern(pattern)`](#gfx_pattern) | — | Pone el patrón de las líneas (16 bits) |  |
| [`gfx_pen(color)`](#gfx_pen) | — | Pone el color (lápiz) de dibujo |  |
| [`gfx_pen_bg(color)`](#gfx_pen_bg) | — | Pone el color de fondo |  |
| [`gfx_pen_outline(color)`](#gfx_pen_outline) | — | Pone el color del borde de los rellenos |  |
| [`gfx_pens_draw(buffer, width, height, x, y, zoom)`](#gfx_pens_draw) | — | Dibuja una imagen de lápices (un byte por píxel, fila tras fila) en x, y, cada píxel de zoom x zoom: una imagen entera en una llamada (3.1: WriteChunkyPixels) |  |
| [`gfx_pixel(x, y)`](#gfx_pixel) | — | Dibuja un píxel |  |
| [`gfx_pixel_read(x, y)`](#gfx_pixel_read) | Int | Lee el color de un píxel |  |
| [`gfx_poly_add(x, y)`](#gfx_poly_add) | — | Añade un vértice al polígono |  |
| [`gfx_poly_begin(x, y)`](#gfx_poly_begin) | — | Empieza un polígono en un punto |  |
| [`gfx_poly_end()`](#gfx_poly_end) | — | Cierra y rellena el polígono |  |
| [`gfx_rect(x1, y1, x2, y2)`](#gfx_rect) | — | Dibuja un rectángulo relleno |  |
| [`gfx_rgb(index, r, g, b)`](#gfx_rgb) | — | Cambia un color de la paleta (componentes de 4 bits, 0-15) |  |
| [`gfx_rgb8(index, r, g, b)`](#gfx_rgb8) | — | Cambia un color de la paleta (componentes de 8 bits, AGA) |  |
| [`gfx_scroll(dx, dy, x1, y1, x2, y2)`](#gfx_scroll) | — | Desplaza una zona |  |
| [`gfx_text(str)`](#gfx_text) | — | Escribe un texto en el cursor |  |
| [`gfx_text_at(x, y, str)`](#gfx_text_at) | — | Escribe un texto en una posición |  |
| [`gfx_text_len(str)`](#gfx_text_len) | Int | El ancho de un texto en píxeles |  |

<a id="gfx_bits_draw"></a>

#### [`gfx_bits_draw(buffer, row, width, height, x, y)`](#graphics_basic_table) · [índice](#indice)

- `buffer`: un búfer (`buffer_alloc`) con un bit por píxel; el de la izquierda, en el bit más alto de cada byte.
- `row`: los bytes de cada fila, al menos `(width + 7) / 8`.
- `width`, `height`: el tamaño del dibujo en píxeles.
- `x`, `y`: dónde va la esquina de arriba a la izquierda.

Dibuja la imagen entera en una llamada. Los unos salen con el color de `gfx_pen`. Los ceros, con `gfx_mode(0)` no se
tocan, y con `gfx_mode(1)` salen con el de `gfx_pen_bg`. Va bien para algo de pocos colores que cambia a menudo, como
un espectro o una onda: se compone en el búfer y se vuelca una vez por color, en vez de un `gfx_rect` o un `gfx_draw`
por cada barra o tramo.

El búfer vale en cualquier memoria. En una pantalla planar el blitter lo lee de la chip: si no está en ella, Dash hace
una copia para cada llamada. Con el búfer en chip y `row` par, esa copia no hace falta.

Ver también: [`gfx_pens_draw`](#gfx_pens_draw), [`gfx_mode`](#gfx_mode), [`gfx_pen_bg`](#gfx_pen_bg), [`buffer_alloc`](#buffer_alloc).

<a id="gfx_box"></a>

#### [`gfx_box(x1, y1, x2, y2)`](#graphics_basic_table) · [índice](#indice)

- `x1`, `y1`, `x2`, `y2`: dos esquinas opuestas, incluidas.

El borde de un rectángulo, de un píxel de grueso, con el lápiz y el patrón. Deja el cursor en `x1`, `y1`.

Ver también: [`gfx_rect`](#gfx_rect), [`gfx_line`](#gfx_line).

<a id="gfx_circle"></a>

#### [`gfx_circle(cx, cy, r)`](#graphics_basic_table) · [índice](#indice)

- `cx`, `cy`: el centro.
- `r`: el radio, en píxeles.

El borde de un círculo con el lápiz. Es `gfx_ellipse(cx, cy, r, r)`.

Ver también: [`gfx_circle_fill`](#gfx_circle_fill), [`gfx_ellipse`](#gfx_ellipse).

<a id="gfx_circle_fill"></a>

#### [`gfx_circle_fill(cx, cy, r)`](#graphics_basic_table) · [índice](#indice)

- `cx`, `cy`: el centro.
- `r`: el radio.

Un círculo relleno con el lápiz. Es `gfx_ellipse_fill(cx, cy, r, r)`.

Ver también: [`gfx_circle`](#gfx_circle), [`gfx_ellipse_fill`](#gfx_ellipse_fill).

<a id="gfx_clear"></a>

#### [`gfx_clear()`](#graphics_basic_table) · [índice](#indice)

Pinta todo el destino con el color 0. En una ventana es su interior.

Ver también: [`gfx_clear_color`](#gfx_clear_color).

<a id="gfx_clear_color"></a>

#### [`gfx_clear_color(color)`](#graphics_basic_table) · [índice](#indice)

- `color`: un número de color de la paleta.

Pinta todo el destino con ese color.

Ver también: [`gfx_clear`](#gfx_clear), [`gfx_rect`](#gfx_rect).

<a id="gfx_copy"></a>

#### [`gfx_copy(sx, sy, w, h, dx, dy)`](#graphics_basic_table) · [índice](#indice)

- `sx`, `sy`: la esquina de arriba a la izquierda de la zona que se copia.
- `w`, `h`: su ancho y alto.
- `dx`, `dy`: dónde va la copia.

Copia un rectángulo del destino a otro sitio del mismo destino. La zona de origen no se borra. Para copiar desde
un bitmap fuera de pantalla están los `bitmap_*`.

Ver también: [`gfx_scroll`](#gfx_scroll), [`bitmap_draw_to`](#bitmap_draw_to).

<a id="gfx_draw"></a>

#### [`gfx_draw(x, y)`](#graphics_basic_table) · [índice](#indice)

- `x`, `y`: el final de la línea.

Una línea desde el cursor hasta ese punto, con el lápiz y el patrón. El cursor se queda en el final, así que
varios `gfx_draw` seguidos hacen una línea quebrada.

Ver también: [`gfx_move`](#gfx_move), [`gfx_line`](#gfx_line).

<a id="gfx_ellipse"></a>

#### [`gfx_ellipse(cx, cy, rx, ry)`](#graphics_basic_table) · [índice](#indice)

- `cx`, `cy`: el centro.
- `rx`, `ry`: el radio horizontal y el vertical, en píxeles.

El borde de una elipse con el lápiz. En los modos de pantalla de píxeles alargados (640 x 256 en PAL) un círculo
se ve estirado: con `ry` la mitad de `rx` se ve redondo.

Ver también: [`gfx_ellipse_fill`](#gfx_ellipse_fill), [`gfx_circle`](#gfx_circle).

<a id="gfx_ellipse_fill"></a>

#### [`gfx_ellipse_fill(cx, cy, rx, ry)`](#graphics_basic_table) · [índice](#indice)

- `cx`, `cy`: el centro.
- `rx`, `ry`: los radios.

Una elipse rellena con el lápiz. Va en cualquier destino: si no tiene los búferes de relleno del sistema (una zona
de MUI), Dash le presta los suyos mientras dura. Lo que se sale se recorta; una elipse de más de 1024 x 1024
píxeles no se dibuja (el sistema la rellena entera en un búfer de memoria de chip antes de recortarla).

Ver también: [`gfx_ellipse`](#gfx_ellipse), [`gfx_circle_fill`](#gfx_circle_fill), [`gfx_poly_begin`](#gfx_poly_begin).

<a id="gfx_flood"></a>

#### [`gfx_flood(x, y, mode)`](#graphics_basic_table) · [índice](#indice)

- `x`, `y`: el punto donde empieza el relleno.
- `mode`: 1 = rellena los píxeles vecinos que tienen el mismo color que el de `x`, `y`; 0 = rellena hasta
  encontrar el color del borde (`gfx_pen_outline`).

Rellena con el lápiz, como el bote de pintura de un programa de dibujo. Si la figura tiene un hueco en el borde,
el relleno se sale por él.

Ver también: [`gfx_pen_outline`](#gfx_pen_outline), [`gfx_poly_begin`](#gfx_poly_begin).

<a id="gfx_line"></a>

#### [`gfx_line(x1, y1, x2, y2)`](#graphics_basic_table) · [índice](#indice)

- `x1`, `y1`: el principio.
- `x2`, `y2`: el final.

Una línea entre dos puntos, con el lápiz y el patrón. Los dos puntos se pintan. Deja el cursor en el final.

Ver también: [`gfx_draw`](#gfx_draw), [`gfx_pattern`](#gfx_pattern), [`gfx_box`](#gfx_box).

<a id="gfx_mode"></a>

#### [`gfx_mode(mode)`](#graphics_basic_table) · [índice](#indice)

- `mode`: 0 = JAM1, 1 = JAM2, 2 = COMPLEMENT, 4 = INVERSVID. Dash no tiene esas constantes: se pone el número.

Cómo se pinta. Con JAM1, lo normal, solo se pinta el lápiz: el texto no tapa lo que hay detrás. Con JAM2 el
texto lleva su fondo, del color de `gfx_pen_bg`. Con COMPLEMENT se invierten los bits de lo que ya hay: dibujar
dos veces lo mismo lo deja como estaba, útil para un cursor o un marco de selección. INVERSVID cambia de sitio
lápiz y fondo en el texto; se suma a los otros (`1 + 4`).

Ver también: [`gfx_pen`](#gfx_pen), [`gfx_pen_bg`](#gfx_pen_bg), [`gfx_pattern`](#gfx_pattern).

<a id="gfx_move"></a>

#### [`gfx_move(x, y)`](#graphics_basic_table) · [índice](#indice)

- `x`, `y`: el punto, en píxeles.

Lleva el cursor de dibujo a ese punto sin pintar. Desde ahí empiezan `gfx_draw` y `gfx_text`.

Ver también: [`gfx_draw`](#gfx_draw), [`gfx_text`](#gfx_text).

<a id="gfx_pattern"></a>

#### [`gfx_pattern(pattern)`](#graphics_basic_table) · [índice](#indice)

- `pattern`: 16 bits; cada bit a 1 es un píxel pintado. `0xFFFF` es la línea entera, `0xF0F0` discontinua y
  `0xAAAA` de puntos.

El patrón de las líneas que vienen después (`gfx_line`, `gfx_draw`, `gfx_box`). Se repite a lo largo de la línea.
Para volver a la línea entera: `gfx_pattern(0xFFFF)`.

Ver también: [`gfx_line`](#gfx_line), [`gfx_mode`](#gfx_mode).

<a id="gfx_pen"></a>

#### [`gfx_pen(color)`](#graphics_basic_table) · [índice](#indice)

- `color`: el número de color de la paleta, de 0 al último de la pantalla (7 con profundidad 3, 31 con 5).

El color de las líneas, los puntos, los rellenos y el texto que vienen después. Sigue puesto hasta el siguiente
`gfx_pen`. Llamarlo con el color que ya tiene no cuesta nada, así que se puede poner en cada vuelta de un bucle.

Ver también: [`gfx_pen_bg`](#gfx_pen_bg), [`gfx_rgb`](#gfx_rgb), [`color_pen`](#color_pen).

<a id="gfx_pen_bg"></a>

#### [`gfx_pen_bg(color)`](#graphics_basic_table) · [índice](#indice)

- `color`: un número de color de la paleta.

El color de fondo. Se usa en el texto con el modo JAM2 (`gfx_mode(1)`, el fondo de cada letra) y en los huecos de
las líneas con patrón (`gfx_pattern`) en ese modo.

Ver también: [`gfx_pen`](#gfx_pen), [`gfx_mode`](#gfx_mode).

<a id="gfx_pen_outline"></a>

#### [`gfx_pen_outline(color)`](#graphics_basic_table) · [índice](#indice)

- `color`: un número de color de la paleta.

El color del borde. Lo usa `gfx_flood` con el modo 0: rellena hasta encontrar ese color.

Ver también: [`gfx_flood`](#gfx_flood).

<a id="gfx_pens_draw"></a>

#### [`gfx_pens_draw(buffer, width, height, x, y, zoom)`](#graphics_basic_table) · [índice](#indice)

- `buffer`: un búfer (`buffer_alloc`) con un byte por píxel, el número de color, fila tras fila.
- `width`, `height`: el tamaño de la imagen en píxeles. El búfer tiene que tener al menos `width * height` bytes.
- `x`, `y`: dónde va la esquina de arriba a la izquierda.
- `zoom`: cuántas veces se agranda cada píxel; 1 = tamaño real, 2 = cada píxel ocupa 2 x 2.

Dibuja la imagen entera en una llamada, mucho más rápido que un `gfx_pixel` por píxel. Va bien para imágenes que
el programa calcula (un fractal, un mapa) o que lee de un fichero.

Ver también: [`gfx_pixel`](#gfx_pixel), [`buffer_alloc`](#buffer_alloc), [`gfx_rgb_draw`](#gfx_rgb_draw).

<a id="gfx_pixel"></a>

#### [`gfx_pixel(x, y)`](#graphics_basic_table) · [índice](#indice)

- `x`, `y`: el punto.

Pinta un píxel con el lápiz. Para muchos píxeles es más rápido preparar la imagen en un búfer y dibujarla de una
vez con `gfx_pens_draw`.

Ver también: [`gfx_pixel_read`](#gfx_pixel_read), [`gfx_pens_draw`](#gfx_pens_draw).

<a id="gfx_pixel_read"></a>

#### [`gfx_pixel_read(x, y)`](#graphics_basic_table) → `Int` · [índice](#indice)

- `x`, `y`: el punto.

Devuelve el número de color de ese píxel, o -1 si está fuera del destino.

Ver también: [`gfx_pixel`](#gfx_pixel).

<a id="gfx_poly_add"></a>

#### [`gfx_poly_add(x, y)`](#graphics_basic_table) · [índice](#indice)

- `x`, `y`: el siguiente vértice.

Añade un vértice al polígono que empezó `gfx_poly_begin`. Sin un `gfx_poly_begin` antes no hace nada.

Ver también: [`gfx_poly_begin`](#gfx_poly_begin), [`gfx_poly_end`](#gfx_poly_end).

<a id="gfx_poly_begin"></a>

#### [`gfx_poly_begin(x, y)`](#graphics_basic_table) · [índice](#indice)

- `x`, `y`: el primer vértice.

Empieza un polígono relleno. Después van los vértices con `gfx_poly_add` y se cierra con `gfx_poly_end`, que es
cuando se pinta. Hasta 100 vértices.

Ver también: [`gfx_poly_add`](#gfx_poly_add), [`gfx_poly_end`](#gfx_poly_end).

<a id="gfx_poly_end"></a>

#### [`gfx_poly_end()`](#graphics_basic_table) · [índice](#indice)

Cierra el polígono uniendo el último vértice con el primero y lo rellena con el lápiz. Lo que se sale se recorta;
uno de más de 1024 x 1024 píxeles no se dibuja, como en `gfx_ellipse_fill`.

Ver también: [`gfx_poly_begin`](#gfx_poly_begin), [`gfx_poly_add`](#gfx_poly_add).

<a id="gfx_rect"></a>

#### [`gfx_rect(x1, y1, x2, y2)`](#graphics_basic_table) · [índice](#indice)

- `x1`, `y1`: la esquina de arriba a la izquierda.
- `x2`, `y2`: la de abajo a la derecha, incluida.

Un rectángulo relleno con el lápiz. `x2` tiene que ser mayor o igual que `x1`, y `y2` que `y1`: al revés, el
sistema no garantiza lo que pinta. `gfx_rect(0, 0, 9, 9)` pinta 10 x 10 píxeles.

Ver también: [`gfx_box`](#gfx_box), [`gfx_clear_color`](#gfx_clear_color).

<a id="gfx_rgb"></a>

#### [`gfx_rgb(index, r, g, b)`](#graphics_basic_table) · [índice](#indice)

- `index`: el color de la paleta que se cambia.
- `r`, `g`, `b`: rojo, verde y azul, de 0 a 15.

Lo que ya está dibujado con ese color cambia al momento: no se vuelve a dibujar nada. Cambia la paleta de la
pantalla propia, o la de la pantalla de la ventana si no hay. En el Workbench eso cambia los colores de todos los
programas. Sin pantalla ni ventana no hace nada.

Ver también: [`gfx_rgb8`](#gfx_rgb8), [`gfx_pen`](#gfx_pen), [`screen_open_custom`](#screen_open_custom).

<a id="gfx_rgb8"></a>

#### [`gfx_rgb8(index, r, g, b)`](#graphics_basic_table) · [índice](#indice)

- `index`: el color de la paleta que se cambia.
- `r`, `g`, `b`: rojo, verde y azul, de 0 a 255.

Como `gfx_rgb`, con 8 bits por componente. Exacto en AGA y en tarjetas gráficas. En OCS y ECS solo cuentan los
4 bits de arriba: 192 y 200 se ven igual.

Ver también: [`gfx_rgb`](#gfx_rgb).

<a id="gfx_scroll"></a>

#### [`gfx_scroll(dx, dy, x1, y1, x2, y2)`](#graphics_basic_table) · [índice](#indice)

- `dx`, `dy`: cuántos píxeles se desplaza. Positivo mueve el contenido hacia la izquierda (`dx`) o hacia
  arriba (`dy`); negativo, al revés.
- `x1`, `y1`, `x2`, `y2`: el rectángulo que se desplaza, esquinas incluidas.

Mueve lo que hay dentro del rectángulo y pinta con el color de fondo (`gfx_pen_bg`) la franja que queda libre.
Para un texto que sube o un fondo que avanza.

Ver también: [`gfx_copy`](#gfx_copy), [`gfx_pen_bg`](#gfx_pen_bg).

<a id="gfx_text"></a>

#### [`gfx_text(str)`](#graphics_basic_table) · [índice](#indice)

- `str`: el texto.

Escribe el texto en el cursor con la fuente actual y el lápiz. El cursor marca la línea de base de las letras, no
su parte de arriba: con la fuente topaz de 8 puntos, el texto ocupa desde `y - 6` hasta `y + 1`. Después, el cursor
queda al final del texto. No parte líneas: un texto largo se corta en el borde.

Ver también: [`gfx_text_at`](#gfx_text_at), [`gfx_text_len`](#gfx_text_len), [`font_use`](#font_use), [`font_baseline`](#font_baseline).

<a id="gfx_text_at"></a>

#### [`gfx_text_at(x, y, str)`](#graphics_basic_table) · [índice](#indice)

- `x`, `y`: dónde empieza el texto; `y` es la línea de base.
- `str`: el texto.

Es `gfx_move(x, y)` y `gfx_text(str)`. Para escribir con la esquina de arriba en `y`, suma la línea de base de la
fuente: `gfx_text_at(x, y + font_baseline(), "Hola")`.

Ver también: [`gfx_text`](#gfx_text), [`gfx_text_len`](#gfx_text_len), [`font_baseline`](#font_baseline).

<a id="gfx_text_len"></a>

#### [`gfx_text_len(str)`](#graphics_basic_table) → `Int` · [índice](#indice)

- `str`: el texto.

Devuelve cuántos píxeles de ancho ocupa el texto con la fuente actual, sin dibujarlo. Sirve para centrar:
`gfx_text_at((ancho - gfx_text_len(t)) / 2, y, t)`.

Ver también: [`gfx_text`](#gfx_text), [`font_height`](#font_height).

[Volver al índice](#indice)

<a id="rtg_functions"></a>

### RTG (CyberGraphX / Picasso96)

Tarjetas gráficas (RTG) con CyberGraphX o Picasso96: pantallas de 16, 24 o 32 bits donde cada píxel lleva su
color RGB, sin paleta.

`rtg_available` dice si hay librería RTG y `rtg_is_active` si la pantalla de dibujo es de color verdadero. Los
colores van como `0xRRGGBB` (`rtg_rgb` los compone). En una pantalla de paleta, `rtg_write_pixel` y
`rtg_fill_rect` usan el color más parecido de la paleta; `rtg_write_array` y `rtg_read_array` solo funcionan en
RTG. Para dibujar con RGB en cualquier pantalla, también `color_pen` y `gfx_rgb_draw`.

**Ejemplo** (`tests/test_doc_rtg.dash`, que también es un test: se prueba con los demás):

```dash
# RTG: colores RGB que valen con tarjeta gráfica y sin ella. Sin tarjeta (como en el emulador de las pruebas),
# rtg_fill_rect y rtg_write_pixel usan el color más parecido de la paleta.

Main
    c = rtg_rgb(255, 128, 0)
    Print "rojo de 0x#{str_from_int(c, 16)}: #{rtg_rgb_r(c)}"
    screen_open_custom(320, 200, 3, "RTG")         # una pantalla de paleta
    Print "con color verdadero: #{rtg_is_active()}"
    gfx_rgb8(5, 255, 0, 0)
    gfx_rgb8(6, 255, 128, 0)
    rtg_fill_rect(10, 20, 30, 30, rtg_rgb(250, 10, 0))
    rtg_write_pixel(100, 50, c)
    Print "rojo: color #{gfx_pixel_read(20, 30)}, naranja: color #{gfx_pixel_read(100, 50)}"
    screen_close()
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="rtg_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`rtg_alloc_bitmap(width, height, depth)`](#rtg_alloc_bitmap) | Int (dirección) | Pide un bitmap que vale para RTG |  |
| [`rtg_argb(a, r, g, b)`](#rtg_argb) | Int | Un color ARGB de 32 bits a partir de sus componentes |  |
| [`rtg_available()`](#rtg_available) | Bool | Mira si hay CyberGraphX o Picasso96 |  |
| [`rtg_best_mode(width, height, depth)`](#rtg_best_mode) | Int | El mejor modo de pantalla RTG para ese tamaño |  |
| [`rtg_blit(src, sx, sy, dx, dy, w, h)`](#rtg_blit) | — | Copia de un bitmap a la pantalla |  |
| [`rtg_fill_rect(x, y, w, h, rgb)`](#rtg_fill_rect) | — | Rellena un rectángulo con un color RGB de 24 bits |  |
| [`rtg_free_bitmap(bitmap)`](#rtg_free_bitmap) | — | Libera un bitmap RTG |  |
| [`rtg_get_depth()`](#rtg_get_depth) | Int | La profundidad en bits de la pantalla actual (la del programa, o si no la del Workbench: también fuera del dibujo de un desktop_canvas) |  |
| [`rtg_get_height()`](#rtg_get_height) | Int | El alto de la pantalla actual (la del programa, o si no la del Workbench: también fuera del dibujo de un desktop_canvas) |  |
| [`rtg_get_width()`](#rtg_get_width) | Int | El ancho de la pantalla actual (la del programa, o si no la del Workbench: también fuera del dibujo de un desktop_canvas) |  |
| [`rtg_is_active()`](#rtg_is_active) | Bool | Mira si la pantalla actual es RTG |  |
| [`rtg_open_screen(width, height, depth, title)`](#rtg_open_screen) | Bool | Abre una pantalla RTG del tamaño que se diga |  |
| [`rtg_read_array(buffer, bpr, x, y, w, h)`](#rtg_read_array) | — | Lee un bloque de píxeles de la pantalla a un búfer |  |
| [`rtg_read_pixel(x, y)`](#rtg_read_pixel) | Int | Lee un píxel: su color RGB de 24 bits |  |
| [`rtg_rgb(r, g, b)`](#rtg_rgb) | Int | Un color RGB de 24 bits a partir de sus componentes |  |
| [`rtg_rgb_b(color)`](#rtg_rgb_b) | Int | El componente azul de un color RGB |  |
| [`rtg_rgb_g(color)`](#rtg_rgb_g) | Int | El componente verde de un color RGB |  |
| [`rtg_rgb_r(color)`](#rtg_rgb_r) | Int | El componente rojo de un color RGB |  |
| [`rtg_scale_blit(src, sx, sy, sw, sh, dx, dy, dw, dh)`](#rtg_scale_blit) | — | Copia de un bitmap a la pantalla cambiando el tamaño |  |
| [`rtg_write_array(buffer, bpr, x, y, w, h)`](#rtg_write_array) | — | Escribe un bloque de píxeles (el búfer es ARGB de 32 bits; bpr, los bytes por fila) |  |
| [`rtg_write_pixel(x, y, rgb)`](#rtg_write_pixel) | — | Escribe un píxel con un color RGB de 24 bits |  |

<a id="rtg_alloc_bitmap"></a>

#### [`rtg_alloc_bitmap(width, height, depth)`](#rtg_functions_table) → `Int (dirección)` · [índice](#indice)

- `width`, `height`: el tamaño.
- `depth`: la profundidad en bits.

Pide un bitmap fuera de pantalla del formato de la tarjeta, para `rtg_blit`. Devuelve su dirección, o 0. Se libera
con `rtg_free_bitmap`.

Ver también: [`rtg_free_bitmap`](#rtg_free_bitmap), [`rtg_blit`](#rtg_blit).

<a id="rtg_argb"></a>

#### [`rtg_argb(a, r, g, b)`](#rtg_functions_table) → `Int` · [índice](#indice)

- `a`, `r`, `g`, `b`: de 0 a 255; `a` es la opacidad.

Devuelve el color `0xAARRGGBB`, para los búferes de `rtg_write_array`.

Ver también: [`rtg_rgb`](#rtg_rgb).

<a id="rtg_available"></a>

#### [`rtg_available()`](#rtg_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si está instalada CyberGraphX o Picasso96 (su `cybergraphics.library`).

Ver también: [`rtg_is_active`](#rtg_is_active).

<a id="rtg_best_mode"></a>

#### [`rtg_best_mode(width, height, depth)`](#rtg_functions_table) → `Int` · [índice](#indice)

- `width`, `height`, `depth`: lo que se quiere.

Devuelve el modo de pantalla RTG que mejor le cuadra, o -1 si no hay (o no hay RTG).

Ver también: [`rtg_open_screen`](#rtg_open_screen), [`screen_open_mode`](#screen_open_mode).

<a id="rtg_blit"></a>

#### [`rtg_blit(src, sx, sy, dx, dy, w, h)`](#rtg_functions_table) · [índice](#indice)

- `src`: un bitmap de `rtg_alloc_bitmap`.
- `sx`, `sy`: la esquina de origen.
- `dx`, `dy`: dónde va.
- `w`, `h`: el tamaño.

Copia esa parte del bitmap al destino de los `gfx_*`.

Ver también: [`rtg_scale_blit`](#rtg_scale_blit).

<a id="rtg_fill_rect"></a>

#### [`rtg_fill_rect(x, y, w, h, rgb)`](#rtg_functions_table) · [índice](#indice)

- `x`, `y`: la esquina.
- `w`, `h`: el tamaño.
- `rgb`: el color `0xRRGGBB`.

Rellena el rectángulo; en una pantalla de paleta, con el color más parecido.

Ver también: [`rtg_write_pixel`](#rtg_write_pixel).

<a id="rtg_free_bitmap"></a>

#### [`rtg_free_bitmap(bitmap)`](#rtg_functions_table) · [índice](#indice)

- `bitmap`: el de `rtg_alloc_bitmap`.

Lo libera.

Ver también: [`rtg_alloc_bitmap`](#rtg_alloc_bitmap).

<a id="rtg_get_depth"></a>

#### [`rtg_get_depth()`](#rtg_functions_table) → `Int` · [índice](#indice)

Devuelve la profundidad en bits de la pantalla del programa o, si no hay, del Workbench: 8 de paleta, 16, 24 o 32 de color verdadero.

Ver también: [`rtg_get_width`](#rtg_get_width).

<a id="rtg_get_height"></a>

#### [`rtg_get_height()`](#rtg_functions_table) → `Int` · [índice](#indice)

Devuelve el alto de la pantalla del programa o, si no hay, del Workbench.

Ver también: [`rtg_get_width`](#rtg_get_width).

<a id="rtg_get_width"></a>

#### [`rtg_get_width()`](#rtg_functions_table) → `Int` · [índice](#indice)

Devuelve el ancho de la pantalla del programa o, si no hay, del Workbench.

Ver también: [`rtg_get_height`](#rtg_get_height).

<a id="rtg_is_active"></a>

#### [`rtg_is_active()`](#rtg_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si la pantalla donde se dibuja es de una tarjeta gráfica y de color verdadero.

Ver también: [`rtg_available`](#rtg_available).

<a id="rtg_open_screen"></a>

#### [`rtg_open_screen(width, height, depth, title)`](#rtg_functions_table) → `Bool` · [índice](#indice)

- `width`, `height`: el tamaño.
- `depth`: 16, 24 o 32 bits.
- `title`: el título.

Abre una pantalla propia en la tarjeta gráfica; si no hay un modo de ese tamaño, prueba con 640 x 480. Cierra antes
la pantalla propia que hubiera. Devuelve `false` sin RTG o sin modo.

Ver también: [`rtg_best_mode`](#rtg_best_mode), [`screen_close`](#screen_close).

<a id="rtg_read_array"></a>

#### [`rtg_read_array(buffer, bpr, x, y, w, h)`](#rtg_functions_table) · [índice](#indice)

- `buffer`, `bpr`, `x`, `y`, `w`, `h`: como en `rtg_write_array`.

Lee el bloque de la pantalla al búfer. Solo en RTG.

Ver también: [`rtg_write_array`](#rtg_write_array).

<a id="rtg_read_pixel"></a>

#### [`rtg_read_pixel(x, y)`](#rtg_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: el punto.

Devuelve su color `0xRRGGBB`.

Ver también: [`rtg_write_pixel`](#rtg_write_pixel), [`gfx_pixel_rgb`](#gfx_pixel_rgb).

<a id="rtg_rgb"></a>

#### [`rtg_rgb(r, g, b)`](#rtg_functions_table) → `Int` · [índice](#indice)

- `r`, `g`, `b`: de 0 a 255.

Devuelve el color `0xRRGGBB`.

Ver también: [`rtg_rgb_r`](#rtg_rgb_r), [`rtg_argb`](#rtg_argb).

<a id="rtg_rgb_b"></a>

#### [`rtg_rgb_b(color)`](#rtg_functions_table) → `Int` · [índice](#indice)

- `color`: un color `0xRRGGBB`.

Devuelve su azul, de 0 a 255.

Ver también: [`rtg_rgb_r`](#rtg_rgb_r).

<a id="rtg_rgb_g"></a>

#### [`rtg_rgb_g(color)`](#rtg_functions_table) → `Int` · [índice](#indice)

- `color`: un color `0xRRGGBB`.

Devuelve su verde, de 0 a 255.

Ver también: [`rtg_rgb_r`](#rtg_rgb_r).

<a id="rtg_rgb_r"></a>

#### [`rtg_rgb_r(color)`](#rtg_functions_table) → `Int` · [índice](#indice)

- `color`: un color `0xRRGGBB`.

Devuelve su rojo, de 0 a 255.

Ver también: [`rtg_rgb_g`](#rtg_rgb_g), [`rtg_rgb_b`](#rtg_rgb_b).

<a id="rtg_scale_blit"></a>

#### [`rtg_scale_blit(src, sx, sy, sw, sh, dx, dy, dw, dh)`](#rtg_functions_table) · [índice](#indice)

- `src`: un bitmap de `rtg_alloc_bitmap`.
- `sx`, `sy`, `sw`, `sh`: la parte de origen.
- `dx`, `dy`, `dw`, `dh`: dónde va y a qué tamaño.

Como `rtg_blit`, agrandando o reduciendo.

Ver también: [`rtg_blit`](#rtg_blit).

<a id="rtg_write_array"></a>

#### [`rtg_write_array(buffer, bpr, x, y, w, h)`](#rtg_functions_table) · [índice](#indice)

- `buffer`: los píxeles, 4 bytes cada uno (alfa, rojo, verde, azul).
- `bpr`: los bytes de cada fila del búfer (normalmente `w * 4`).
- `x`, `y`, `w`, `h`: dónde y cuánto.

Copia el bloque a la pantalla de una vez. Solo en RTG: en una pantalla de paleta no hace nada (para eso,
`gfx_rgb_draw`).

Ver también: [`rtg_read_array`](#rtg_read_array), [`gfx_rgb_draw`](#gfx_rgb_draw).

<a id="rtg_write_pixel"></a>

#### [`rtg_write_pixel(x, y, rgb)`](#rtg_functions_table) · [índice](#indice)

- `x`, `y`: el punto.
- `rgb`: el color `0xRRGGBB`.

Pinta el píxel; en una pantalla de paleta, con el color más parecido.

Ver también: [`rtg_read_pixel`](#rtg_read_pixel), [`rtg_fill_rect`](#rtg_fill_rect).

[Volver al índice](#indice)

<a id="blend_functions"></a>

### Transparencia y degradados

Color semitransparente sobre lo ya dibujado. En pantallas de color verdadero (RTG de 15 bits o más) se mezcla de
verdad; en las de paleta se imita con un tramado de puntos del color más cercano.

<a id="blend_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`gfx_blend_rect(x1, y1, x2, y2, rgb, alpha)`](#gfx_blend_rect) | — | Mezcla el color 0xRRGGBB con lo dibujado, alfa 0-255 (pantallas de paleta: un tramado 4x4 del color más cercano) |  |
| [`gfx_gradient_rect(x1, y1, x2, y2, rgb1, alpha1, rgb2, alpha2, vertical)`](#gfx_gradient_rect) | — | Un degradado de (rgb1, alpha1) a (rgb2, alpha2), de arriba abajo si vertical, si no de izquierda a derecha, mezclado con lo dibujado |  |
| [`gfx_pixel_rgb(x, y)`](#gfx_pixel_rgb) | Int | El color de un píxel como 0xRRGGBB (en una pantalla de paleta, el de su color) |  |

<a id="gfx_blend_rect"></a>

#### [`gfx_blend_rect(x1, y1, x2, y2, rgb, alpha)`](#blend_functions_table) · [índice](#indice)

- `x1`, `y1`, `x2`, `y2`: el rectángulo, esquinas incluidas.
- `rgb`: el color, `0xRRGGBB`.
- `alpha`: cuánto tapa, de 0 (nada) a 255 (del todo).

Mezcla el color con lo que ya hay dentro del rectángulo: para oscurecer un fondo detrás de un texto o un panel
translúcido.

Ver también: [`gfx_gradient_rect`](#gfx_gradient_rect).

<a id="gfx_gradient_rect"></a>

#### [`gfx_gradient_rect(x1, y1, x2, y2, rgb1, alpha1, rgb2, alpha2, vertical)`](#blend_functions_table) · [índice](#indice)

- `x1`, `y1`, `x2`, `y2`: el rectángulo.
- `rgb1`, `alpha1`: el color y la transparencia del principio.
- `rgb2`, `alpha2`: los del final.
- `vertical`: `true` de arriba abajo, `false` de izquierda a derecha.

Un degradado entre los dos, mezclado con lo dibujado.

Ver también: [`gfx_blend_rect`](#gfx_blend_rect).

<a id="gfx_pixel_rgb"></a>

#### [`gfx_pixel_rgb(x, y)`](#blend_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: el punto.

Devuelve el color de ese píxel como `0xRRGGBB`; en una pantalla de paleta, el de su número de color.

Ver también: [`gfx_pixel_read`](#gfx_pixel_read).

[Volver al índice](#indice)

<a id="tema_imagenes"></a>

## Imágenes

<a id="image_functions"></a>

### Imágenes (datatypes)

Imágenes de fichero con los datatypes del sistema: ILBM siempre; PNG, GIF o JPEG si están instalados sus
datatypes. La imagen se adapta a los colores de la pantalla donde se dibuja. Cada imagen es un número que se
dibuja las veces que haga falta y se libera con `image_free` (al acabar, las que queden). Para decodificar sin
datatypes, `image_decode`.

<a id="image_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`image_draw(image, x, y)`](#image_draw) | — | Dibuja una imagen en x, y (sus píxeles transparentes no se dibujan) |  |
| [`image_draw_part(image, sx, sy, x, y, w, h)`](#image_draw_part) | — | Dibuja la parte w x h de una imagen que empieza en sx, sy, en x, y |  |
| [`image_free(image)`](#image_free) | — | Libera una imagen (las que queden se liberan al acabar) |  |
| [`image_from_rgb(buffer, width, height, alpha)`](#image_from_rgb) | Int | Una imagen con los píxeles de un búfer (RGB, o RGBA con alfa: mezclado con lo de debajo en RTG, dibujado desde 128 en una pantalla de paleta), con los colores de la pantalla: la imagen, o 0 (necesita picture.datatype V43, AmigaOS 3.5+, salvo en pantallas RTG) |  |
| [`image_height(image)`](#image_height) | Int | El alto de una imagen |  |
| [`image_load(file)`](#image_load) | Int | Una imagen de un fichero con los datatypes (ILBM; PNG, GIF, JPEG si el sistema los tiene), con los colores de la pantalla en la que se dibuja: la imagen, o 0 |  |
| [`image_scale(image, w, h)`](#image_scale) | Int | Una copia de una imagen a w x h píxeles: una imagen nueva, o 0 |  |
| [`image_width(image)`](#image_width) | Int | El ancho de una imagen |  |

<a id="image_draw"></a>

#### [`image_draw(image, x, y)`](#image_functions_table) · [índice](#indice)

- `image`: la imagen.
- `x`, `y`: dónde va su esquina.

La dibuja en el destino actual; los píxeles transparentes dejan ver lo de debajo.

Ver también: [`image_draw_part`](#image_draw_part), [`image_scale`](#image_scale).

<a id="image_draw_part"></a>

#### [`image_draw_part(image, sx, sy, x, y, w, h)`](#image_functions_table) · [índice](#indice)

- `image`: la imagen.
- `sx`, `sy`: la esquina de la parte, dentro de la imagen.
- `x`, `y`: dónde va.
- `w`, `h`: el tamaño de la parte.

Dibuja solo esa parte: para una imagen con varias piezas (iconos, letras).

Ver también: [`image_draw`](#image_draw).

<a id="image_free"></a>

#### [`image_free(image)`](#image_functions_table) · [índice](#indice)

- `image`: la imagen.

La libera. Las que queden se liberan al acabar.

Ver también: [`image_load`](#image_load).

<a id="image_from_rgb"></a>

#### [`image_from_rgb(buffer, width, height, alpha)`](#image_functions_table) → `Int` · [índice](#indice)

- `buffer`: los píxeles, fila tras fila: 3 bytes (RGB) o 4 (RGBA).
- `width`, `height`: el tamaño.
- `alpha`: `true` si hay 4 bytes por píxel. La transparencia se mezcla en RTG; en una pantalla de paleta, un píxel
  se dibuja si su alfa es 128 o más.

Devuelve una imagen con esos píxeles, para `image_draw`, o 0. En pantallas de paleta necesita AmigaOS 3.5 o más.

Ver también: [`image_draw`](#image_draw), [`image_from_decoded`](#image_from_decoded).

<a id="image_height"></a>

#### [`image_height(image)`](#image_functions_table) → `Int` · [índice](#indice)

- `image`: la imagen.

Devuelve su alto en píxeles.

Ver también: [`image_width`](#image_width).

<a id="image_load"></a>

#### [`image_load(file)`](#image_functions_table) → `Int` · [índice](#indice)

- `file`: la imagen: ILBM; PNG, GIF o JPEG si están sus datatypes.

La carga ya adaptada a los colores de la pantalla donde se dibuja ahora. Devuelve la imagen, o 0 si no se puede.

Ver también: [`image_draw`](#image_draw), [`image_free`](#image_free), [`image_decode`](#image_decode).

<a id="image_scale"></a>

#### [`image_scale(image, w, h)`](#image_functions_table) → `Int` · [índice](#indice)

- `image`: la imagen.
- `w`, `h`: el tamaño nuevo.

Devuelve una copia de ese tamaño, otra imagen que también hay que liberar, o 0. En Linux, Windows y macOS, al reducir
promedia los puntos; en el Amiga coge el más cercano.

Ver también: [`image_draw`](#image_draw).

<a id="image_width"></a>

#### [`image_width(image)`](#image_functions_table) → `Int` · [índice](#indice)

- `image`: la imagen.

Devuelve su ancho en píxeles.

Ver también: [`image_height`](#image_height).

[Volver al índice](#indice)

<a id="imgdec_functions"></a>

### Imágenes decodificadas por el programa (sin datatypes)

Decodificar JPEG, WebP, PNG, GIF, BMP y SVG con código del propio programa, sin datatypes: va en cualquier Amiga.
El resultado son píxeles RGB o RGBA en memoria (`image_decoded_*`); `image_from_decoded` los convierte en una
imagen para `image_draw`. Decodificar una imagen grande tarda: `image_decode_start` lo hace en otro proceso para
que la ventana siga respondiendo.

<a id="imgdec_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`image_decode(file, maxw, maxh)`](#image_decode) | Int | Decodifica un JPEG (TJpgDec), WebP (libwebp; los dos ya reducidos al decodificar), PNG, GIF, BMP (stb_image) o SVG (nanosvg: dibujado para cubrir maxw x maxh, RGBA) a píxeles RGB o RGBA, reducidos hasta que no pasen mucho de maxw x maxh (0, 0: su tamaño; negativos, un tope: un SVG va entonces a su tamaño, más pequeño si no cabe): la imagen decodificada, o 0. Sin datatypes, y vale dentro de un task_start |  |
| [`image_decode_finish(t)`](#image_decode_finish) | Int | Lo que decodificó un image_decode_start, como image_decode (0 si no pudo); espera si aún no ha acabado y libera su proceso |  |
| [`image_decode_ready(t)`](#image_decode_ready) | Bool | Cierto cuando un image_decode_start ha terminado (no espera) |  |
| [`image_decode_start(file, maxw, maxh)`](#image_decode_start) | Int | image_decode en un proceso aparte, uno por debajo de la prioridad del programa, para que la ventana siga respondiendo: un número para image_decode_ready e image_decode_finish, o 0 si no pudo empezar |  |
| [`image_decoded_alpha(d)`](#image_decoded_alpha) | Bool | True si una imagen decodificada tiene alfa (4 bytes por píxel, RGBA; si no, 3, RGB) |  |
| [`image_decoded_free(d)`](#image_decoded_free) | — | Libera una imagen decodificada |  |
| [`image_decoded_height(d)`](#image_decoded_height) | Int | El alto de una imagen decodificada |  |
| [`image_decoded_pixels(d)`](#image_decoded_pixels) | Int (dirección) | Los píxeles de una imagen decodificada, fila tras fila: un búfer para buffer_get_byte o image_from_rgb |  |
| [`image_decoded_width(d)`](#image_decoded_width) | Int | El ancho de una imagen decodificada |  |
| [`image_from_decoded(d)`](#image_from_decoded) | Int | Una imagen (como image_from_rgb) de una imagen decodificada, que hay que liberar después |  |
| [`image_from_decoded_size(d, w, h)`](#image_from_decoded_size) | Int | Como image_from_decoded, pero a ancho x alto, con los bordes suaves (cada punto, la media de los que cubre, también la transparencia); la imagen decodificada hay que liberarla después |  |

<a id="image_decode"></a>

#### [`image_decode(file, maxw, maxh)`](#imgdec_functions_table) → `Int` · [índice](#indice)

- `file`: la imagen: JPEG, WebP, PNG, GIF, BMP o SVG.
- `maxw`, `maxh`: el tamaño máximo; se reduce hasta que no pase mucho de él. 0, 0 = su tamaño.

Devuelve la imagen decodificada, o 0 si no se puede. Se lee con `image_decoded_*` y se libera con
`image_decoded_free`.

Ver también: [`image_decode_start`](#image_decode_start), [`image_from_decoded`](#image_from_decoded), [`image_decoded_free`](#image_decoded_free).

<a id="image_decode_finish"></a>

#### [`image_decode_finish(t)`](#imgdec_functions_table) → `Int` · [índice](#indice)

- `t`: el número de `image_decode_start`.

Devuelve la imagen decodificada, como `image_decode`, o 0. Si aún no acabó, espera. Hay que llamarla siempre: libera
el proceso.

Ver también: [`image_decode_start`](#image_decode_start).

<a id="image_decode_ready"></a>

#### [`image_decode_ready(t)`](#imgdec_functions_table) → `Bool` · [índice](#indice)

- `t`: el número de `image_decode_start`.

Devuelve `true` cuando ha acabado, sin esperar.

Ver también: [`image_decode_finish`](#image_decode_finish).

<a id="image_decode_start"></a>

#### [`image_decode_start(file, maxw, maxh)`](#imgdec_functions_table) → `Int` · [índice](#indice)

- `file`, `maxw`, `maxh`: como en `image_decode`.

Empieza a decodificar en otro proceso y vuelve enseguida. Devuelve un número para `image_decode_ready` e
`image_decode_finish`, o 0 si no pudo empezar.

Si el programa acaba con una sin terminar, esa decodificación se para y el programa no la espera. Una imagen que
acabó y no se recogió con `image_decode_finish` se libera al salir.

Ver también: [`image_decode_ready`](#image_decode_ready), [`image_decode_finish`](#image_decode_finish).

<a id="image_decoded_alpha"></a>

#### [`image_decoded_alpha(d)`](#imgdec_functions_table) → `Bool` · [índice](#indice)

- `d`: la imagen decodificada.

Devuelve `true` si tiene transparencia: 4 bytes por píxel (RGBA); si no, 3 (RGB).

Ver también: [`image_decoded_pixels`](#image_decoded_pixels).

<a id="image_decoded_free"></a>

#### [`image_decoded_free(d)`](#imgdec_functions_table) · [índice](#indice)

- `d`: la imagen decodificada.

La libera.

Ver también: [`image_decode`](#image_decode).

<a id="image_decoded_height"></a>

#### [`image_decoded_height(d)`](#imgdec_functions_table) → `Int` · [índice](#indice)

- `d`: la imagen decodificada.

Devuelve su alto en píxeles.

Ver también: [`image_decoded_width`](#image_decoded_width).

<a id="image_decoded_pixels"></a>

#### [`image_decoded_pixels(d)`](#imgdec_functions_table) → `Int (dirección)` · [índice](#indice)

- `d`: la imagen decodificada.

Devuelve la dirección de sus píxeles, fila tras fila, para `buffer_get_byte` o `image_from_rgb`. Vive hasta `image_decoded_free`.

Ver también: [`image_decoded_alpha`](#image_decoded_alpha).

<a id="image_decoded_width"></a>

#### [`image_decoded_width(d)`](#imgdec_functions_table) → `Int` · [índice](#indice)

- `d`: la imagen decodificada.

Devuelve su ancho en píxeles.

Ver también: [`image_decoded_height`](#image_decoded_height).

<a id="image_from_decoded"></a>

#### [`image_from_decoded(d)`](#imgdec_functions_table) → `Int` · [índice](#indice)

- `d`: la imagen decodificada.

Devuelve una imagen para `image_draw` con sus píxeles, o 0. Las dos se liberan por separado.

Ver también: [`image_from_decoded_size`](#image_from_decoded_size), [`image_from_rgb`](#image_from_rgb).

<a id="image_from_decoded_size"></a>

#### [`image_from_decoded_size(d, w, h)`](#imgdec_functions_table) → `Int` · [índice](#indice)

- `d`: la imagen decodificada.
- `w`, `h`: el tamaño de la imagen nueva.

Como `image_from_decoded`, a ese tamaño y con los bordes suaves: cada punto es la media de los que cubre.

Ver también: [`image_from_decoded`](#image_from_decoded).

[Volver al índice](#indice)

<a id="rgb_functions"></a>

### Imágenes RGB desde un buffer (vídeo)

Dibujar una imagen que el programa tiene en un búfer, con 3 bytes por píxel (rojo, verde, azul), como un fotograma
de vídeo. En RTG va directa; en una pantalla de paleta cada píxel toma el color más cercano.

<a id="rgb_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`gfx_pens_draw_rgb(buffer, width, height, x, y, colors)`](#gfx_pens_draw_rgb) | — | Dibuja una imagen de lápices con los colores de una tabla (256 longs 0xRRGGBB) en vez de la paleta: para pantallas de 16 a 32 bits |  |
| [`gfx_rgb_draw(buffer, width, height, x, y)`](#gfx_rgb_draw) | — | Dibuja un búfer RGB24 (3 bytes por píxel, filas una tras otra) en x, y (RTG: con un WritePixelArray; pantallas de paleta: los colores más cercanos) |  |
| [`gfx_rgb_draw_scaled(buffer, width, height, x, y, dest_width, dest_height)`](#gfx_rgb_draw_scaled) | — | Dibuja un búfer RGB24 en x, y a dest_width x dest_height (el píxel más cercano, fila a fila) |  |

<a id="gfx_pens_draw_rgb"></a>

#### [`gfx_pens_draw_rgb(buffer, width, height, x, y, colors)`](#rgb_functions_table) · [índice](#indice)

- `buffer`: un búfer con un byte por píxel, el número de color (lápiz), fila tras fila, como en `gfx_pens_draw`.
- `width`, `height`: el tamaño de la imagen.
- `x`, `y`: dónde va la esquina de arriba a la izquierda.
- `colors`: un búfer de 1024 bytes: 256 números `0xRRGGBB` (`buffer_set_long`), el color de cada lápiz.

Como `gfx_pens_draw`, pero los colores salen de la tabla y no de la paleta de la pantalla: en una pantalla de 16,
24 o 32 bits (RTG) cada lápiz tiene su color de 8 bits por componente, sin los 4 bits de `gfx_rgb`. Se pasa a RGB
en C y va de una vez con `WritePixelArray`. En una pantalla de paleta se usan los lápices más parecidos (más lento).

Ver también: [`gfx_pens_draw`](#gfx_pens_draw), [`gfx_rgb_draw`](#gfx_rgb_draw), [`rtg_open_screen`](#rtg_open_screen).

<a id="gfx_rgb_draw"></a>

#### [`gfx_rgb_draw(buffer, width, height, x, y)`](#rgb_functions_table) · [índice](#indice)

- `buffer`: los píxeles, 3 bytes cada uno (rojo, verde, azul), fila tras fila.
- `width`, `height`: el tamaño de la imagen.
- `x`, `y`: dónde va.

La dibuja de una vez. En una pantalla de paleta, cada píxel toma el color más cercano.

Ver también: [`gfx_rgb_draw_scaled`](#gfx_rgb_draw_scaled), [`gfx_pens_draw`](#gfx_pens_draw).

<a id="gfx_rgb_draw_scaled"></a>

#### [`gfx_rgb_draw_scaled(buffer, width, height, x, y, dest_width, dest_height)`](#rgb_functions_table) · [índice](#indice)

- `buffer`, `width`, `height`: como en `gfx_rgb_draw`.
- `x`, `y`: dónde va.
- `dest_width`, `dest_height`: el tamaño con el que se dibuja.

La dibuja agrandada o reducida, tomando para cada punto el píxel más cercano.

Ver también: [`gfx_rgb_draw`](#gfx_rgb_draw).

[Volver al índice](#indice)

<a id="tema_interfaz"></a>

## Interfaz

<a id="gadtools_functions"></a>

### GadTools

Gadgets de GadTools para una sola ventana, con su propio bucle de eventos. Es la forma más antigua de Dash; para
programas nuevos, los gadgets por número del grupo Intuition (`button_create`...), que admiten varias ventanas y el
`EventLoop`, o MUI.

**El flujo:**

1. Abrir la ventana (`Window X ... end` y `X.open`, o `window_create`).
2. `gt_init()`: prepara GadTools para la ventana actual. Los `gt_*` y los menús son de esa ventana.
3. Crear los gadgets: `gt_button`, `gt_string`, `gt_slider`... Cada uno devuelve su número, desde 0 y por orden, o
   -1 si no se pudo. Hasta 64. `x`, `y` cuentan desde la esquina de dentro de los bordes.
4. `gt_attach()`: los pone en la ventana. Los creados después no salen.
5. El bucle: `gt_wait_event()` espera y devuelve el número del gadget usado, o -2 si se pulsó el botón de cerrar.

`gt_init` otra vez empieza de cero: libera los gadgets y menús de antes. Al acabar el programa se libera todo.

**Ejemplo** (`tests/test_doc_gadtools.dash`, que también es un test: se prueba con los demás):

```dash
# GadTools y menús: una ventana con gadgets, un menú con una opción de marca, y su bucle.

const MENU_SONIDO = 1
const MENU_SALIR = 2

Window Ajustes
    title "Ajustes"
    width 300
    height 110
end

Main
    Ajustes.open
    gt_init()
    menu_title("Proyecto")
    menu_check_item("Sonido", "S", MENU_SONIDO)
    menu_separator()
    menu_item("Salir", "Q", MENU_SALIR)
    menu_attach()

    aceptar = gt_button(40, 70, 80, 16, "_Aceptar")
    nombre = gt_string(90, 10, 180, 14, "Nombre", "Amiga", 40)
    volumen = gt_slider(90, 35, 180, 12, "Volumen", 0, 64, 32)
    gt_attach()
    Print "botón #{aceptar}, campo #{nombre}, deslizador #{volumen}"

    gt_set_value(volumen, 40)
    input_click(44 + window_border_left(), 74 + window_border_top(), 0)   # para la prueba: pulsa Aceptar
    ev = gt_wait_event()
    while ev != -2 and ev != aceptar
        ev = gt_wait_event()
    end
    Print "pulsado: #{ev}"
    Print "#{gt_get_string(nombre)}, volumen #{gt_get_value(volumen)}, sonido #{menu_checked(MENU_SONIDO)}"
    gt_cleanup()
    Ajustes.close
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="gadtools_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`gt_attach()`](#gt_attach) | — | Pone los gadgets en la ventana (después de crearlos todos) |  |
| [`gt_button(x, y, w, h, label)`](#gt_button) | Int | Crea un botón; da su número |  |
| [`gt_checkbox(x, y, w, h, label, checked)`](#gt_checkbox) | Int | Crea una casilla |  |
| [`gt_cleanup()`](#gt_cleanup) | — | Libera lo de GadTools |  |
| [`gt_cycle(x, y, w, h, label, options)`](#gt_cycle) | Int | Crea un gadget de opciones que cambian al pulsarlo; opciones separadas por \| (gt_get_value: la elegida) |  |
| [`gt_disable(gad_id)`](#gt_disable) | — | Desactiva (en gris) un gadget |  |
| [`gt_enable(gad_id)`](#gt_enable) | — | Activa un gadget |  |
| [`gt_event()`](#gt_event) | Int | Mira si hay un evento de gadget: su número, -1 (ninguno) o -2 (cerrar) |  |
| [`gt_get_string(gad_id)`](#gt_get_string) | String | El texto de un campo de texto |  |
| [`gt_get_value(gad_id)`](#gt_get_value) | Int | El valor de un gadget (deslizador, paleta...) |  |
| [`gt_init()`](#gt_init) | Bool | Prepara GadTools (después de abrir la ventana) |  |
| [`gt_integer(x, y, w, h, label, initial)`](#gt_integer) | Int | Crea un campo de números |  |
| [`gt_palette(x, y, w, h, label, depth, color)`](#gt_palette) | Int | Crea un selector de color de la paleta |  |
| [`gt_set_text(gad_id, text)`](#gt_set_text) | — | Cambia el texto de un gt_text o un gt_string |  |
| [`gt_set_value(gad_id, value)`](#gt_set_value) | — | Cambia el valor de un gadget |  |
| [`gt_slider(x, y, w, h, label, min, max, level)`](#gt_slider) | Int | Crea un deslizador |  |
| [`gt_string(x, y, w, h, label, initial, maxchars)`](#gt_string) | Int | Crea un campo de texto |  |
| [`gt_text(x, y, w, h, label, text)`](#gt_text) | Int | Crea un texto fijo |  |
| [`gt_wait_event()`](#gt_wait_event) | Int | Espera un evento de gadget: su número o -2 (cerrar) |  |

<a id="gt_attach"></a>

#### [`gt_attach()`](#gadtools_functions_table) · [índice](#indice)

Pone en la ventana los gadgets creados desde `gt_init` y los dibuja. Va después del último `gt_*`.

Ver también: [`gt_init`](#gt_init), [`gt_wait_event`](#gt_wait_event).

<a id="gt_button"></a>

#### [`gt_button(x, y, w, h, label)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.

Crea un botón. Devuelve su número, o -1. `gt_wait_event` lo devuelve al pulsarlo.

Ver también: [`gt_wait_event`](#gt_wait_event).

<a id="gt_checkbox"></a>

#### [`gt_checkbox(x, y, w, h, label, checked)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.
- `checked`: si empieza marcada.

Crea una casilla, con el texto a la izquierda. `gt_get_value` da 1 o 0.

Ver también: [`gt_get_value`](#gt_get_value).

<a id="gt_cleanup"></a>

#### [`gt_cleanup()`](#gadtools_functions_table) · [índice](#indice)

Quita los gadgets y los menús de la ventana y los libera. Al acabar el programa se hace solo.

Ver también: [`gt_init`](#gt_init).

<a id="gt_cycle"></a>

#### [`gt_cycle(x, y, w, h, label, options)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.
- `options`: las opciones separadas por `|`.

Crea un gadget que pasa a la siguiente opción con cada clic. `gt_get_value` da la elegida, desde 0.

Ver también: [`gt_get_value`](#gt_get_value).

<a id="gt_disable"></a>

#### [`gt_disable(gad_id)`](#gadtools_functions_table) · [índice](#indice)

- `gad_id`: el número que dio su `gt_*`.

Lo desactiva: se ve en gris y no responde.

Ver también: [`gt_enable`](#gt_enable).

<a id="gt_enable"></a>

#### [`gt_enable(gad_id)`](#gadtools_functions_table) · [índice](#indice)

- `gad_id`: el número que dio su `gt_*`.

Vuelve a dejar usar un gadget desactivado.

Ver también: [`gt_disable`](#gt_disable).

<a id="gt_event"></a>

#### [`gt_event()`](#gadtools_functions_table) → `Int` · [índice](#indice)

Mira, sin esperar, si se usó un gadget. Devuelve su número, -1 si no hay nada o -2 si se pulsó el botón de
cerrar. Los eventos de menú los deja para `menu_event`.

Ver también: [`gt_wait_event`](#gt_wait_event), [`menu_event`](#menu_event).

<a id="gt_get_string"></a>

#### [`gt_get_string(gad_id)`](#gadtools_functions_table) → `String` · [índice](#indice)

- `gad_id`: el número que dio su `gt_*`.

Devuelve el texto de un `gt_string`.

Ver también: [`gt_set_text`](#gt_set_text).

<a id="gt_get_value"></a>

#### [`gt_get_value(gad_id)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `gad_id`: el número que dio su `gt_*`.
Devuelve su valor: 1 o 0 en una casilla; el nivel de un deslizador; el color de una paleta; el número de un campo
de números; la opción de un ciclo. 0 en los demás.

Ver también: [`gt_set_value`](#gt_set_value), [`gt_get_string`](#gt_get_string).

<a id="gt_init"></a>

#### [`gt_init()`](#gadtools_functions_table) → `Bool` · [índice](#indice)

Prepara GadTools para la ventana actual, que tiene que estar abierta. Libera los gadgets y menús de un `gt_init`
anterior. Devuelve `false` sin ventana o sin memoria.

Ver también: [`gt_attach`](#gt_attach), [`gt_cleanup`](#gt_cleanup).

<a id="gt_integer"></a>

#### [`gt_integer(x, y, w, h, label, initial)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.
- `initial`: el número con el que empieza.

Crea un campo de números enteros. `gt_get_value` lo lee.

Ver también: [`gt_get_value`](#gt_get_value).

<a id="gt_palette"></a>

#### [`gt_palette(x, y, w, h, label, depth, color)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.
- `depth`: cuántos colores enseña: 2 elevado a `depth`.
- `color`: el elegido al empezar.

Crea un selector con los colores de la pantalla. `gt_get_value` da el elegido.

Ver también: [`gt_get_value`](#gt_get_value).

<a id="gt_set_text"></a>

#### [`gt_set_text(gad_id, text)`](#gadtools_functions_table) · [índice](#indice)

- `gad_id`: el número que dio su `gt_*`.
- `text`: el texto nuevo.

Cambia lo que enseña un `gt_text` o un `gt_string`.

Ver también: [`gt_get_string`](#gt_get_string).

<a id="gt_set_value"></a>

#### [`gt_set_value(gad_id, value)`](#gadtools_functions_table) · [índice](#indice)

- `gad_id`: el número que dio su `gt_*`.
- `value`: el valor nuevo, como en `gt_get_value`.

No manda evento.

Ver también: [`gt_get_value`](#gt_get_value).

<a id="gt_slider"></a>

#### [`gt_slider(x, y, w, h, label, min, max, level)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.
- `min`, `max`: los extremos.
- `level`: el valor con el que empieza.

Crea un deslizador horizontal. Manda su evento mientras se mueve; `gt_get_value` da el valor.

Ver también: [`gt_get_value`](#gt_get_value), [`gt_set_value`](#gt_set_value).

<a id="gt_string"></a>

#### [`gt_string(x, y, w, h, label, initial, maxchars)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.
- `initial`: el texto con el que empieza.
- `maxchars`: cuántas letras caben.

Crea un campo de texto, con la etiqueta a la izquierda. Llega su evento al pulsar Return o Tab; `gt_get_string`
lo lee.

Ver también: [`gt_get_string`](#gt_get_string), [`gt_set_text`](#gt_set_text).

<a id="gt_text"></a>

#### [`gt_text(x, y, w, h, label, text)`](#gadtools_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: la esquina, dentro de los bordes.
- `w`, `h`: el tamaño.
- `label`: el texto; con una `_` delante, la letra sale subrayada.
- `text`: lo que enseña.

Crea un texto con borde que no se edita; `gt_set_text` lo cambia.

Ver también: [`gt_set_text`](#gt_set_text).

<a id="gt_wait_event"></a>

#### [`gt_wait_event()`](#gadtools_functions_table) → `Int` · [índice](#indice)

Espera, sin gastar CPU, a que se use un gadget y devuelve su número, o -2 si se pulsó el botón de cerrar.

Ver también: [`gt_event`](#gt_event).

[Volver al índice](#indice)

<a id="wm_functions"></a>

### Gestor de ventanas (las de todos los programas)

Lo que necesita un gestor de ventanas o una barra de tareas (Trasfondo, por ejemplo): la lista de ventanas de la
pantalla del Workbench con su programa y su tamaño, moverlas, traerlas delante, y los iconos del Workbench, para
dibujarlos o recibir los que se sueltan sobre una ventana.

`wm_read` lee una foto de las ventanas, de delante atrás; las demás `wm_*` dan cada una por número, desde 0. Para
cambiarlas se usa su id (`wm_id`), que sigue valiendo aunque cambie el orden.

<a id="wm_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`app_drop()`](#app_drop) | String | La ruta del siguiente icono soltado en una app_window, "" si no hay (se mira desde On Timer); app_drop_x y app_drop_y, dónde cayó |  |
| [`app_drop_x()`](#app_drop_x) | Int | Dónde cayó el último icono de app_drop: x desde la esquina de la ventana |  |
| [`app_drop_y()`](#app_drop_y) | Int | Dónde cayó el último icono de app_drop: y desde la esquina de la ventana |  |
| [`app_window(handle)`](#app_window) | Bool | La ventana (0 la actual, o un número de window_create) acepta iconos soltados encima desde el Workbench (AppWindow): true si los acepta. Los da app_drop |  |
| [`file_real_path(path)`](#file_real_path) | String | La ruta real de un fichero o cajón, como la nombra su sistema de ficheros ("SYS:Utilities/Clock" da "System:Utilities/Clock"), para compararla con wm_path: "" si no está |  |
| [`icon_draw(icon, x, y)`](#icon_draw) | — | Dibuja un icono de icon_load con su esquina de arriba a la izquierda en (x, y), como el Workbench, sin su nombre ni marco |  |
| [`icon_draw_size(icon, x, y, width, height)`](#icon_draw_size) | — | Dibuja un icono de icon_load en (x, y) a width x height, más pequeño o más grande, con los bordes suaves (en una pantalla de color real; en otra, a su tamaño, centrado en ese recuadro) |  |
| [`icon_free(icon)`](#icon_free) | — | Libera un icono de icon_load (los que queden, al salir) |  |
| [`icon_height(icon)`](#icon_height) | Int | El alto de un icono de icon_load tal como lo dibuja icon_draw (0 si no está) |  |
| [`icon_load(path)`](#icon_load) | Int | El icono (.info) de un programa, cajón o fichero (la ruta sin ".info"), con icon.library y los colores de la pantalla de la ventana (3.5+: iconos en color y PNG, y el de su tipo si no tiene): un número para icon_draw, o 0 |  |
| [`icon_save(path, base, type, tool, tooltypes)`](#icon_save) | Bool | Escribe el icono (.info) de path (sin ".info") con icon.library: una copia del icono de base (otro fichero, con o sin ".info") o, con base "", el de su tipo; type 0 deja el de la base (1 disco, 2 cajón, 3 herramienta, 4 proyecto, 5 papelera); tool, su herramienta por defecto, y tooltypes, sus tooltypes uno por línea ("" deja los de la base). El Workbench lo coloca. true si se escribió |  |
| [`icon_width(icon)`](#icon_width) | Int | El ancho de un icono de icon_load tal como lo dibuja icon_draw (0 si no está) |  |
| [`screen_show_title(on)`](#screen_show_title) | — | La barra de título de la pantalla delante de sus ventanas de fondo (true, como viene) o detrás (false): para una barra propia, en una ventana de fondo, que ocupe su sitio |  |
| [`window_next_backdrop(on)`](#window_next_backdrop) | — | La próxima ventana declarada que se abra con .open es de fondo (backdrop: detrás de todas las demás de la pantalla, como la propiedad backdrop), decidido mientras corre el programa |  |
| [`wm_activate(id)`](#wm_activate) | Bool | Hace activa una ventana (las teclas van a ella); false si ya no está abierta |  |
| [`wm_active()`](#wm_active) | Int | El id de la ventana activa, si está en la pantalla del Workbench; 0 si no |  |
| [`wm_at(x, y)`](#wm_at) | Int | El id de la ventana que hay en (x, y) de la pantalla del Workbench, la de delante; 0 si ninguna |  |
| [`wm_back(id)`](#wm_back) | Bool | Una ventana detrás de las demás; false si ya no está abierta |  |
| [`wm_bar_gadgets()`](#wm_bar_gadgets) | Int | A qué distancia del borde derecho de la barra de título de la pantalla del Workbench empiezan sus botones del sistema (el de profundidad), preguntado a la pantalla; 0 si no lo sabe |  |
| [`wm_bar_height()`](#wm_bar_height) | Int | El alto de la barra de título de la pantalla del Workbench (donde suelen empezar las ventanas) |  |
| [`wm_box(i, what)`](#wm_box) | Int | De la ventana i: 0 izquierda, 1 arriba, 2 ancho, 3 alto, 4 ancho mínimo, 5 alto mínimo, 6 ancho máximo, 7 alto máximo (0 o 65535: sin límite), 8-11 sus bordes (izquierda, arriba, derecha, abajo), 12 y 13 dónde empieza y acaba la parte libre de su barra de título, 14 y 15 el centro de su botón de cerrar (-1 sin él), desde su esquina; -1 fuera de la lista |  |
| [`wm_box_now(id, what)`](#wm_box_now) | Int | Lo que da wm_box (0-15), de la ventana de ese id tal como está ahora, sin esperar mientras se arrastra una ventana; -1 si ya no está |  |
| [`wm_can_hide()`](#wm_can_hide) | Bool | true si el sistema puede esconder ventanas (wm_hide, wm_show): AmigaOS 3.2 o posterior (Intuition 46) |  |
| [`wm_close(id)`](#wm_close) | Bool | Pide al programa de una ventana que la cierre: un clic en su botón de cerrar, como el usuario, y el puntero vuelve donde estaba; false si ya no está o no tiene ese botón |  |
| [`wm_double_click_ms()`](#wm_double_click_ms) | Int | El tiempo máximo entre los dos clics de un doble clic, en ms (preferencias de Input) |  |
| [`wm_flags(i)`](#wm_flags) | Int | De la ventana i, sumados: 1 se puede redimensionar, 2 de fondo (backdrop), 4 sin bordes, 8 activa, 16 con barra de arrastre, 32 del propio programa, 64 un cajón del Workbench, 128 con un requester, 256 escondida (wm_hide) |  |
| [`wm_front(id)`](#wm_front) | Bool | Una ventana delante de las demás; false si ya no está abierta |  |
| [`wm_hide(id)`](#wm_hide) | Bool | Esconde una ventana (AmigaOS 3.2: HideWindow); su programa sigue y puede dibujar en ella. false si ya no está abierta o el sistema no puede (wm_can_hide) |  |
| [`wm_id(i)`](#wm_id) | Int | El id de la ventana i del último wm_read, para wm_set_box, wm_front... (0 fuera de la lista) |  |
| [`wm_path(i)`](#wm_path) | String | La ruta del programa de la ventana i (el directorio del que se cargó su proceso y su nombre): "" si no es de un proceso, o si la ventana se cerró desde el wm_read |  |
| [`wm_pointer_x()`](#wm_pointer_x) | Int | Dónde está el puntero en la pantalla del Workbench: la x |  |
| [`wm_pointer_y()`](#wm_pointer_y) | Int | Dónde está el puntero en la pantalla del Workbench: la y |  |
| [`wm_read()`](#wm_read) | Int | Lee las ventanas de la pantalla del Workbench, de delante atrás (hasta 64): cuántas, para wm_id, wm_title, wm_task, wm_box y wm_flags, hasta el siguiente wm_read |  |
| `wm_screen_front()` | Bool | true si la pantalla del Workbench es la de delante (otra, como la de DOpus, puede taparla mientras wm_pointer_x y wm_pointer_y siguen al puntero) |  |
| [`wm_set_box(id, x, y, width, height)`](#wm_set_box) | Bool | Mueve y redimensiona una ventana por su id, dentro de sus límites y de su pantalla (la que no tiene botón de tamaño se queda con el suyo); false si ya no está abierta. Intuition lo hace justo después |  |
| [`wm_show(id)`](#wm_show) | Bool | Vuelve a enseñar una ventana escondida, delante de las demás; false si ya no está abierta o el sistema no puede (wm_can_hide) |  |
| [`wm_task(i)`](#wm_task) | String | El programa de la ventana i: la orden de un proceso de Shell (sin su ruta), o el nombre de su tarea ("Workbench") |  |
| [`wm_title(i)`](#wm_title) | String | El título de la ventana i del último wm_read ("" si no tiene) |  |
| [`wm_zip(id)`](#wm_zip) | Bool | Una ventana a su otro tamaño, como su botón de zoom; false si ya no está abierta |  |

<a id="app_drop"></a>

#### [`app_drop()`](#wm_functions_table) → `String` · [índice](#indice)

Devuelve la ruta del siguiente icono soltado en una `app_window`, o `""` si no hay; se mira desde un `On Timer`. Varios iconos salen uno a uno.

Ver también: [`app_drop_x`](#app_drop_x), [`app_window`](#app_window).

<a id="app_drop_x"></a>

#### [`app_drop_x()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve la x de donde cayó el último icono, desde la esquina de la ventana.

Ver también: [`app_drop_y`](#app_drop_y).

<a id="app_drop_y"></a>

#### [`app_drop_y()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve la y de donde cayó el último icono.

Ver también: [`app_drop_x`](#app_drop_x).

<a id="app_window"></a>

#### [`app_window(handle)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `handle`: la ventana: 0 la actual, o un número de `window_create`.

Hace que acepte iconos soltados desde el Workbench. Devuelve `true` si los acepta. Las rutas, con `app_drop`.

Ver también: [`app_drop`](#app_drop), [`mui_on_drop`](#mui_on_drop).

<a id="file_real_path"></a>

#### [`file_real_path(path)`](#wm_functions_table) → `String` · [índice](#indice)

- `path`: un fichero o cajón.

Devuelve su ruta real, con el nombre del volumen (`"SYS:Utilities/Clock"` da `"System:Utilities/Clock"`), para compararla con `wm_path`; `""` si no existe.

Ver también: [`wm_path`](#wm_path).

<a id="icon_draw"></a>

#### [`icon_draw(icon, x, y)`](#wm_functions_table) · [índice](#indice)

- `icon`: el icono de `icon_load`.
- `x`, `y`: su esquina.

Lo dibuja como el Workbench, sin nombre ni marco.

Ver también: [`icon_draw_size`](#icon_draw_size).

<a id="icon_draw_size"></a>

#### [`icon_draw_size(icon, x, y, width, height)`](#wm_functions_table) · [índice](#indice)

- `icon`: el icono de `icon_load`.
- `x`, `y`, `width`, `height`: el recuadro.

Lo dibuja a ese tamaño con los bordes suaves en una pantalla de color real; en otra, a su tamaño y centrado.

Ver también: [`icon_draw`](#icon_draw).

<a id="icon_free"></a>

#### [`icon_free(icon)`](#wm_functions_table) · [índice](#indice)

- `icon`: el icono de `icon_load`.

Lo libera. Los que queden, al acabar.

Ver también: [`icon_load`](#icon_load).

<a id="icon_height"></a>

#### [`icon_height(icon)`](#wm_functions_table) → `Int` · [índice](#indice)

- `icon`: el icono de `icon_load`.

Devuelve su alto tal como lo dibuja `icon_draw`; 0 si no está.

Ver también: [`icon_width`](#icon_width).

<a id="icon_load"></a>

#### [`icon_load(path)`](#wm_functions_table) → `Int` · [índice](#indice)

- `path`: el programa, cajón o fichero, sin `.info`.

Carga su icono con los colores de la pantalla de la ventana (con AmigaOS 3.5 o más, también iconos de color y PNG,
y el de su tipo si no tiene). Devuelve un número para `icon_draw`, o 0.

Ver también: [`icon_draw`](#icon_draw), [`icon_free`](#icon_free).

<a id="icon_save"></a>

#### [`icon_save(path, base, type, tool, tooltypes)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `path`: el fichero cuyo icono se escribe, sin `.info`.
- `base`: otro fichero (con o sin `.info`) cuyo icono se copia; con `""`, el de su tipo que trae icon.library.
- `type`: 0 el de la base; 1 disco, 2 cajón, 3 herramienta, 4 proyecto, 5 papelera. Un cajón, un disco o una
  papelera solo salen de una base que lo sea.
- `tool`: su herramienta por defecto (con la que un proyecto se abre); `""` deja la de la base.
- `tooltypes`: sus tooltypes, uno por línea (`"PUBSCREEN=Workbench\nDONOTWAIT"`); `""` deja los de la base.

Escribe `path.info` con icon.library (`PutDiskObject`), sin posición: el Workbench lo coloca. Devuelve `true` si lo
escribió. Así, el icono de un proyecto que se abre con un programa:
`icon_save("RAM:notas.txt", "", 4, "SYS:Utilities/MultiView", "")`; y la copia de uno, cambiando su herramienta:
`icon_save("Trabajo:juego", "Trabajo:juego_viejo", 0, "Trabajo:Juego", "")`.

Ver también: [`icon_load`](#icon_load), [`tooltype`](#tooltype).

<a id="icon_width"></a>

#### [`icon_width(icon)`](#wm_functions_table) → `Int` · [índice](#indice)

- `icon`: el icono de `icon_load`.

Devuelve su ancho tal como lo dibuja `icon_draw`; 0 si no está.

Ver también: [`icon_height`](#icon_height).

<a id="screen_show_title"></a>

#### [`screen_show_title(on)`](#wm_functions_table) · [índice](#indice)

- `on`: `true` para que la barra de título de la pantalla vaya delante de sus ventanas de fondo (como viene), `false`
  para que vaya detrás.

Sirve para una barra propia en una ventana de fondo (`window_next_backdrop` o la propiedad `backdrop`) que ocupa el
sitio de la del Workbench: con la del sistema delante, la ventana de fondo quedaría tapada. Es de la pantalla de la
ventana del programa o, sin ella, de la pública por defecto. Si ya está como se pide, no hace nada: se puede llamar
en cada vuelta (el Workbench vuelve a sacar el título al dejar de ir de fondo).

Ver también: [`window_next_backdrop`](#window_next_backdrop), [`wm_bar_height`](#wm_bar_height).

<a id="window_next_backdrop"></a>

#### [`window_next_backdrop(on)`](#wm_functions_table) · [índice](#indice)

- `on`: `true` para que la próxima ventana declarada (`Window ... end`) que se abra con `.open` sea de fondo.

Una ventana de fondo (backdrop) queda siempre detrás de todas las demás de la pantalla, como la del Workbench con los
iconos en el escritorio. La propiedad `backdrop true` de `Window` hace lo mismo, pero fija al compilar; con esto se
decide mientras corre el programa (por ejemplo, según sus preferencias). Vale para una sola apertura.

Ver también: [`screen_show_title`](#screen_show_title).

<a id="wm_activate"></a>

#### [`wm_activate(id)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).

La hace activa: las teclas van a ella. Devuelve `false` si ya no está.

Ver también: [`wm_active`](#wm_active).

<a id="wm_active"></a>

#### [`wm_active()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve el id de la ventana activa si está en la pantalla del Workbench; 0 si no.

Ver también: [`wm_activate`](#wm_activate).

<a id="wm_at"></a>

#### [`wm_at(x, y)`](#wm_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: un punto de la pantalla del Workbench.

Devuelve el id de la ventana de delante en ese punto; 0 si ninguna.

Ver también: [`wm_pointer_x`](#wm_pointer_x).

<a id="wm_back"></a>

#### [`wm_back(id)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).

La pone detrás. Devuelve `false` si ya no está.

Ver también: [`wm_front`](#wm_front).

<a id="wm_bar_gadgets"></a>

#### [`wm_bar_gadgets()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve a qué distancia del borde derecho de la barra de la pantalla empiezan sus botones del sistema; 0 si no lo sabe.

<a id="wm_bar_height"></a>

#### [`wm_bar_height()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve el alto de la barra de título de la pantalla del Workbench, donde suelen empezar las ventanas.

<a id="wm_box"></a>

#### [`wm_box(i, what)`](#wm_functions_table) → `Int` · [índice](#indice)

- `i`: la ventana, desde 0, del último `wm_read`.
- `what`: 0 izquierda, 1 arriba, 2 ancho, 3 alto, 4 y 5 el mínimo, 6 y 7 el máximo (0 o 65535: sin límite), 8 a 11 sus bordes (izquierda, arriba, derecha, abajo), 12 y 13 dónde empieza y acaba la parte libre de su barra de título (sin botones: la que se arrastra), 14 y 15 el centro de su botón de cerrar (-1 sin él); estos, desde la esquina de la ventana.

Devuelve ese dato, o -1 fuera de la lista.

Ver también: [`wm_set_box`](#wm_set_box).

<a id="wm_box_now"></a>

#### [`wm_box_now(id, what)`](#wm_functions_table) → `Int` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).
- `what`: lo mismo que en `wm_box`, de 0 a 15.

Devuelve ese dato de la ventana tal como está ahora, sin `wm_read`. No espera mientras Intuition arrastra una ventana (`wm_read` sí): sirve para saber dónde estaba una ventana justo al empezar a arrastrarla. -1 si ya no está.

Ver también: [`wm_box`](#wm_box).

<a id="wm_can_hide"></a>

#### [`wm_can_hide()`](#wm_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si el sistema puede esconder ventanas: AmigaOS 3.2 o posterior (Intuition 46). En 3.1, `wm_hide` y `wm_show` no hacen nada y dan `false`.

Ver también: [`wm_hide`](#wm_hide).

<a id="wm_close"></a>

#### [`wm_close(id)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).

Pide a su programa que la cierre: hace clic en su botón de cerrar, como el usuario, y deja el puntero donde estaba. Solo su programa puede cerrarla; si pregunta antes, preguntará. Devuelve `false` si ya no está o no tiene ese botón.

Ver también: [`wm_box`](#wm_box).

<a id="wm_double_click_ms"></a>

#### [`wm_double_click_ms()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve el tiempo máximo entre los dos clics de un doble clic, en milisegundos, el de las preferencias de Input.

Ver también: [`cx_event_ms`](#cx_event_ms).

<a id="wm_flags"></a>

#### [`wm_flags(i)`](#wm_functions_table) → `Int` · [índice](#indice)

- `i`: la ventana, desde 0, del último `wm_read`.

Devuelve, sumados: 1 se puede redimensionar, 2 de fondo, 4 sin bordes, 8 activa, 16 con barra de arrastre, 32 del propio programa, 64 un cajón del Workbench, 128 con un requester, 256 escondida (`wm_hide`).

Ver también: [`wm_box`](#wm_box).

<a id="wm_front"></a>

#### [`wm_front(id)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).

La pone delante. Devuelve `false` si ya no está.

Ver también: [`wm_back`](#wm_back).

<a id="wm_hide"></a>

#### [`wm_hide(id)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).

La esconde del todo (HideWindow de AmigaOS 3.2). Su programa sigue y puede dibujar en ella: si es de refresco inteligente, lo verá al volver. Sigue en la lista de `wm_read`, con 256 en `wm_flags`, y `wm_at` no la encuentra. Intuition lo hace en su siguiente evento de entrada (una décima de segundo como mucho). Devuelve `false` si ya no está o el sistema no puede (`wm_can_hide`).

Ver también: [`wm_show`](#wm_show), [`wm_can_hide`](#wm_can_hide).

<a id="wm_id"></a>

#### [`wm_id(i)`](#wm_functions_table) → `Int` · [índice](#indice)

- `i`: la ventana, desde 0, del último `wm_read`.

Devuelve su id, para `wm_set_box`, `wm_front` y las demás; 0 fuera de la lista.

Ver también: [`wm_read`](#wm_read).

<a id="wm_path"></a>

#### [`wm_path(i)`](#wm_functions_table) → `String` · [índice](#indice)

- `i`: la ventana, desde 0, del último `wm_read`.

Devuelve la ruta del programa de esa ventana; `""` si no es de un proceso o ya se cerró.

Ver también: [`file_real_path`](#file_real_path).

<a id="wm_pointer_x"></a>

#### [`wm_pointer_x()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve la x del puntero en la pantalla del Workbench.

Ver también: [`wm_pointer_y`](#wm_pointer_y).

<a id="wm_pointer_y"></a>

#### [`wm_pointer_y()`](#wm_functions_table) → `Int` · [índice](#indice)

Devuelve la y del puntero en la pantalla del Workbench.

Ver también: [`wm_pointer_x`](#wm_pointer_x).

<a id="wm_read"></a>

#### [`wm_read()`](#wm_functions_table) → `Int` · [índice](#indice)

Lee las ventanas de la pantalla del Workbench, de delante atrás, hasta 64, y devuelve cuántas.

Ver también: [`wm_id`](#wm_id), [`wm_title`](#wm_title).

<a id="wm_set_box"></a>

#### [`wm_set_box(id, x, y, width, height)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).
- `x`, `y`, `width`, `height`: la caja nueva.

Mueve y redimensiona la ventana, dentro de sus límites y de su pantalla. Devuelve `false` si ya no está.

Ver también: [`wm_box`](#wm_box).

<a id="wm_show"></a>

#### [`wm_show(id)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).

Vuelve a enseñar una ventana escondida con `wm_hide`, delante de las demás. Devuelve `false` si ya no está o el sistema no puede.

Ver también: [`wm_hide`](#wm_hide).

<a id="wm_task"></a>

#### [`wm_task(i)`](#wm_functions_table) → `String` · [índice](#indice)

- `i`: la ventana, desde 0, del último `wm_read`.

Devuelve su programa: la orden de un proceso de Shell, sin la ruta, o el nombre de su tarea (`"Workbench"`).

Ver también: [`wm_path`](#wm_path).

<a id="wm_title"></a>

#### [`wm_title(i)`](#wm_functions_table) → `String` · [índice](#indice)

- `i`: la ventana, desde 0, del último `wm_read`.

Devuelve su título, o `""`.

Ver también: [`wm_task`](#wm_task).

<a id="wm_zip"></a>

#### [`wm_zip(id)`](#wm_functions_table) → `Bool` · [índice](#indice)

- `id`: el id de la ventana (`wm_id`).

La pasa a su otro tamaño, como su botón de zoom. Devuelve `false` si ya no está.

Ver también: [`wm_set_box`](#wm_set_box).

[Volver al índice](#indice)

<a id="intuition_expanded"></a>

### Intuition

Ventanas abiertas desde el código, sus gadgets y las peticiones del sistema (fichero, color, fuente, modo de
pantalla).

**Dos formas de tener ventanas.** Con `Window X ... end` se declara una ventana y se abre con `X.open` (ver el
manual, sección 12). Con `window_create` se abre desde el código, sin declararla, y se le pueden abrir varias. Las
dos se pueden mezclar. El `EventLoop` necesita una ventana declarada y abierta; atiende también las de
`window_create`, y `event_window()` dice de cuál vino cada evento.

**Los números de ventana.** `window_create` devuelve un número del 1 al 16, o 0 si no pudo abrirla. Las demás
funciones `window_*` reciben ese número; el 0 es la ventana actual, la última abierta o la elegida con
`window_use`. Un número que no es una ventana abierta no hace nada. Las ventanas que sigan abiertas se cierran
solas al acabar el programa.

**Los gadgets.** Botones, campos de texto, casillas, deslizadores, listas... son gadgets de GadTools. Cada
`*_create` recibe primero la ventana (el número de `window_create`, o 0 para la actual) y devuelve el número del
gadget, del 1 al 64, o 0 si no se pudo crear. Lo demás:

- `x`, `y` cuentan desde la esquina de dentro de los bordes, como los `gfx_*`.
- Con ancho o alto 0, Dash los mide con la fuente de la pantalla: el texto del botón, la opción más larga, diez
  letras en un campo.
- Una `_` en el texto subraya la letra siguiente, que hace de tecla: `"_Aceptar"` se pulsa también con la A.
- Al usarlos, el `EventLoop` recibe `On Gadget` y `gadget_id()` dice cuál fue.

**Medir para cualquier fuente.** La fuente de la pantalla puede ser de 8 puntos o de 13. `screen_font_height` y
`screen_font_text_width` miden con ella; con el flag 8 de `window_create` el tamaño es el del interior, así que no
hace falta contar los bordes.

**Programas más grandes.** Para muchas ventanas o ventanas que cambian de tamaño solas, MUI es más cómodo (ver el
grupo MUI). Los `gt_*` (GadTools) son de una sola ventana.

**Ejemplo** (`tests/test_doc_ventanas.dash`, que también es un test: se prueba con los demás):

```dash
# Ventanas: una ventana declarada, sus gadgets y su bucle de eventos.

Window Prefs
    title "Preferencias"
    width 270
    height 130
end

Main
    Prefs.open
    alto = screen_font_height() + 6                # una fila de gadgets, con la fuente de la pantalla
    gfx_pen(1)
    gfx_text_at(8, 4 + alto - 5, "Nombre")         # la etiqueta del campo, en su fila
    nombre = textfield_create(0, 70, 4, 180, alto, 40)     # 0: la ventana actual
    sonido = checkbox_create(0, 70, alto + 8, "_Sonido")
    modo = cycle_create(0, 70, 2 * alto + 12, 0, alto, "NTSC|PAL")
    aceptar = button_create(0, 70, 3 * alto + 16, 0, alto, "_Aceptar")

    textfield_set(nombre, "Amiga")
    checkbox_set(sonido, true)
    cycle_set(modo, 1)
    modos = ["NTSC", "PAL"]

    EventLoop
        On Gadget
            if gadget_id() == aceptar
                Stop
            end
        end
        On Timer 1500                              # para la prueba: sin nadie que pulse, acaba sola
            Stop
        end
        On Close
            Stop
        end
    end
    Print "nombre: #{textfield_get(nombre)}, sonido: #{checkbox_get(sonido)}, modo: #{modos[cycle_get(modo)]}"
    Prefs.close
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="intuition_expanded_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`button_create(win, x, y, w, h, label)`](#button_create) | Int | Crea un botón |  |
| [`button_disable(gad)`](#button_disable) | — | Desactiva un botón |  |
| [`button_enable(gad)`](#button_enable) | — | Activa un botón |  |
| [`checkbox_create(win, x, y, label)`](#checkbox_create) | Int | Crea una casilla |  |
| [`checkbox_get(gad)`](#checkbox_get) | Bool | Si la casilla está marcada |  |
| [`checkbox_set(gad, state)`](#checkbox_set) | — | Marca o desmarca una casilla |  |
| [`cycle_create(win, x, y, w, h, options)`](#cycle_create) | Int | Crea un gadget de opciones que cambian al pulsarlo; opciones separadas por \| (el valor es la opción, desde 0) |  |
| [`cycle_get(gad)`](#cycle_get) | Int | La opción elegida de un gadget de opciones |  |
| [`cycle_set(gad, index)`](#cycle_set) | — | Elige una opción de un gadget de opciones |  |
| [`dialog_color(title, initial)`](#dialog_color) | Int | Ventana con la paleta: da el color elegido (con un clic, o con las flechas + Return); Esc deja el inicial |  |
| [`dialog_drawer(title, initial)`](#dialog_drawer) | String | Diálogo de cajones: la ruta entera del cajón elegido ("Work:Juegos"), "" si se canceló; initial: dónde se abre ("": el cajón actual) |  |
| [`dialog_file(title, pattern, save_mode)`](#dialog_file) | String | Diálogo de ficheros: la ruta entera del fichero elegido, "" si se canceló (save_mode true: diálogo de guardar) |  |
| [`dialog_file_at(title, pattern, save_mode, drawer, file)`](#dialog_file_at) | String | dialog_file abriéndose en ese cajón con ese nombre de fichero ("": el campo vacío) |  |
| [`dialog_font(title)`](#dialog_font) | String | Diálogo de fuentes: "nombre.font/tamaño", "" si se canceló |  |
| [`dialog_screen_mode(title)`](#dialog_screen_mode) | Bool | Petición de modo de pantalla (modo, ancho, alto y profundidad), empezando en el del Workbench: cierto si se eligió uno; screen_mode_id, _width, _height y _depth lo dan |  |
| [`gadget_height(gadget)`](#gadget_height) | Int | El alto de un gadget en píxeles (también si se creó con alto 0) |  |
| [`gadget_id()`](#gadget_id) | Int | El número del último gadget usado (para el On Gadget del EventLoop) |  |
| [`gadget_width(gadget)`](#gadget_width) | Int | El ancho de un gadget en píxeles (también si se creó con ancho 0) |  |
| [`integer_create(win, x, y, w, h, value)`](#integer_create) | Int | Crea un campo de números enteros |  |
| [`integer_get(gad)`](#integer_get) | Int | El valor de un campo de números |  |
| [`integer_set(gad, value)`](#integer_set) | — | Cambia el valor de un campo de números |  |
| [`listview_add(gad, text)`](#listview_add) | — | Añade una línea a una lista |  |
| [`listview_add_lines(gad, text)`](#listview_add_lines) | — | Añade al final cada línea de text (separadas por saltos de línea), todas de una vez: mucho más rápido que listview_add una a una |  |
| [`listview_clear(gad)`](#listview_clear) | — | Vacía una lista |  |
| [`listview_create(win, x, y, w, h)`](#listview_create) | Int | Crea una lista |  |
| [`listview_selected(gad)`](#listview_selected) | Int | La línea elegida (-1 si ninguna) |  |
| [`number_create(win, x, y, w, h, value)`](#number_create) | Int | Crea una caja que enseña un número |  |
| [`number_set(gad, value)`](#number_set) | — | Cambia el número que se enseña |  |
| [`palette_create(win, x, y, w, h, depth)`](#palette_create) | Int | Crea un gadget de paleta de colores (2^depth colores) |  |
| [`palette_get(gad)`](#palette_get) | Int | El color elegido |  |
| [`palette_set(gad, color)`](#palette_set) | — | Elige un color |  |
| [`radio_create(win, x, y, options)`](#radio_create) | Int | Crea botones de radio (uno por opción, separadas por \|) |  |
| [`radio_get(gad)`](#radio_get) | Int | El botón de radio elegido |  |
| [`radio_set(gad, index)`](#radio_set) | — | Elige un botón de radio |  |
| [`screen_font_height()`](#screen_font_height) | Int | El alto de la fuente de la pantalla (la del programa, o la del Workbench): la de las barras de título y la de los gadgets de GadTools |  |
| [`screen_font_text_width(text)`](#screen_font_text_width) | Int | El ancho de un texto con la fuente de la pantalla |  |
| [`screen_mode_depth()`](#screen_mode_depth) | Int | La profundidad (planos) elegida en el último dialog_screen_mode |  |
| [`screen_mode_height()`](#screen_mode_height) | Int | El alto elegido en el último dialog_screen_mode |  |
| [`screen_mode_id()`](#screen_mode_id) | Int | El modo del último dialog_screen_mode (para screen_open_mode) |  |
| [`screen_mode_width()`](#screen_mode_width) | Int | El ancho elegido en el último dialog_screen_mode |  |
| [`screen_to_back()`](#screen_to_back) | — | Pone detrás la pantalla propia |  |
| [`screen_to_front()`](#screen_to_front) | — | Pone delante la pantalla propia |  |
| [`slider_create(win, x, y, w, h, min, max, value)`](#slider_create) | Int | Crea un deslizador |  |
| [`slider_get(gad)`](#slider_get) | Int | El valor de un deslizador |  |
| [`slider_set(gad, value)`](#slider_set) | — | Cambia el valor de un deslizador |  |
| [`textfield_create(win, x, y, w, h, maxlen)`](#textfield_create) | Int | Crea un campo de texto |  |
| [`textfield_get(gad)`](#textfield_get) | String | El texto de un campo de texto |  |
| [`textfield_set(gad, text)`](#textfield_set) | — | Cambia el texto de un campo de texto |  |
| [`window_activate(handle)`](#window_activate) | — | Activa una ventana (número 0: la actual) |  |
| [`window_border_bottom()`](#window_border_bottom) | Int | El borde de abajo de la ventana actual |  |
| [`window_border_left()`](#window_border_left) | Int | El borde izquierdo de la ventana actual |  |
| [`window_border_right()`](#window_border_right) | Int | El borde derecho de la ventana actual |  |
| [`window_border_top()`](#window_border_top) | Int | El borde de arriba de la ventana actual (con la barra de título); los gadgets cuentan desde dentro, sin él |  |
| [`window_close(handle)`](#window_close) | — | Cierra una ventana (número 0: la actual) |  |
| [`window_create(title, x, y, w, h, flags)`](#window_create) | Int | Abre una ventana; da su número 1..16 (0: no se pudo); flags: 1 se puede cambiar de tamaño, 2 sin bordes, 4 sin botón de cerrar, 8 w y h son el interior (sin los bordes), 16 el botón derecho al programa, 32 sin activarse. Pasa a ser la ventana actual |  |
| [`window_move(handle, x, y)`](#window_move) | — | Lleva una ventana a x, y (absolutas; número 0: la actual) |  |
| [`window_resize(handle, w, h)`](#window_resize) | — | Cambia el tamaño de una ventana a w x h (número 0: la actual) |  |
| [`window_title(handle, title)`](#window_title) | — | Cambia el título de una ventana (número 0: la actual) |  |
| [`window_to_back(handle)`](#window_to_back) | — | Pone una ventana detrás (número 0: la actual) |  |
| [`window_to_front(handle)`](#window_to_front) | — | Pone una ventana delante (número 0: la actual) |  |
| [`window_use(handle)`](#window_use) | Bool | Hace actual una ventana, en la que dibujan los gfx_: un número de window_create, o 0 la ventana declarada (Window X ... end) abierta la última; false si no está abierta |  |

<a id="button_create"></a>

#### [`button_create(win, x, y, w, h, label)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`: la esquina de arriba a la izquierda.
- `w`, `h`: el tamaño; 0 lo mide Dash con el texto.
- `label`: el texto; una `_` subraya la letra que lo pulsa con el teclado.

Crea un botón. Al pulsarlo llega `On Gadget` con `gadget_id()` igual al número que devuelve. Devuelve 0 si no se
pudo crear.

Ver también: [`button_disable`](#button_disable), [`gadget_id`](#gadget_id).

<a id="button_disable"></a>

#### [`button_disable(gad)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del gadget.

Desactiva el gadget: se ve en gris y no responde al ratón ni a su tecla. Vale para cualquier gadget.

Ver también: [`button_enable`](#button_enable).

<a id="button_enable"></a>

#### [`button_enable(gad)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del gadget.

Vuelve a dejar usar un gadget desactivado. Vale para cualquier gadget, no solo botones.

Ver también: [`button_disable`](#button_disable).

<a id="checkbox_create"></a>

#### [`checkbox_create(win, x, y, label)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`: dónde va la casilla; el texto va a su derecha.
- `label`: el texto; una `_` subraya su tecla.

Crea una casilla sin marcar. Cada clic, o su tecla, la marca o la desmarca y manda `On Gadget`.

Ver también: [`checkbox_get`](#checkbox_get), [`checkbox_set`](#checkbox_set).

<a id="checkbox_get"></a>

#### [`checkbox_get(gad)`](#intuition_expanded_table) → `Bool` · [índice](#indice)

- `gad`: el número de la casilla.

Devuelve `true` si está marcada.

Ver también: [`checkbox_set`](#checkbox_set).

<a id="checkbox_set"></a>

#### [`checkbox_set(gad, state)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número de la casilla.
- `state`: `true` la marca, `false` la desmarca.

No manda `On Gadget`.

Ver también: [`checkbox_get`](#checkbox_get).

<a id="cycle_create"></a>

#### [`cycle_create(win, x, y, w, h, options)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`, `w`, `h`: posición y tamaño; 0 lo mide Dash con la opción más larga.
- `options`: las opciones separadas por `|`: `"Baja|Media|Alta"`.

Crea un gadget que enseña una opción y pasa a la siguiente con cada clic. Empieza en la primera, la 0. Manda
`On Gadget` al cambiar.

Ver también: [`cycle_get`](#cycle_get), [`cycle_set`](#cycle_set), [`radio_create`](#radio_create).

<a id="cycle_get"></a>

#### [`cycle_get(gad)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gad`: el número del gadget.

Devuelve la opción elegida, desde 0. -1 si no es un gadget de opciones.

Ver también: [`cycle_set`](#cycle_set).

<a id="cycle_set"></a>

#### [`cycle_set(gad, index)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del gadget.
- `index`: la opción, desde 0.

Elige esa opción. No manda `On Gadget`.

Ver también: [`cycle_get`](#cycle_get).

<a id="dialog_color"></a>

#### [`dialog_color(title, initial)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `title`: el título de la ventana.
- `initial`: el color que sale elegido.

Abre una ventana con los colores de la pantalla y espera. Se elige con un clic, o con las flechas y Return.
Devuelve el color elegido; con Esc o el botón de cerrar, `initial`.

Ver también: [`palette_create`](#palette_create).

<a id="dialog_drawer"></a>

#### [`dialog_drawer(title, initial)`](#intuition_expanded_table) → `String` · [índice](#indice)

- `title`: el título de la petición.
- `initial`: el cajón donde se abre (`"Work:"`); `""` = el actual.

Abre la petición de cajones del sistema (ASL): solo enseña cajones, no ficheros. Devuelve la ruta entera del cajón
elegido (`"Work:Juegos"`), o `""` si se canceló. Para preguntar dónde guardar o instalar algo.

Ver también: [`dialog_file`](#dialog_file).

<a id="dialog_file"></a>

#### [`dialog_file(title, pattern, save_mode)`](#intuition_expanded_table) → `String` · [índice](#indice)

- `title`: el título de la petición.
- `pattern`: qué ficheros se ven, con los comodines de AmigaDOS: `"#?.dash"`; `""` = todos.
- `save_mode`: `true` para guardar (se puede escribir un nombre nuevo), `false` para abrir.

Abre la petición de ficheros del sistema (ASL) y espera. Devuelve la ruta entera del fichero elegido, o `""` si se
canceló. La siguiente vez se abre en el cajón de la última.

En Windows sale el diálogo de Windows, y en Linux el de `zenity` o `kdialog`: hace falta uno de los dos instalado. Si no
se puede enseñar, sale un aviso y devuelve `""`.

Ver también: [`dialog_file_at`](#dialog_file_at), [`file_open_dialog`](#file_open_dialog).

<a id="dialog_file_at"></a>

#### [`dialog_file_at(title, pattern, save_mode, drawer, file)`](#intuition_expanded_table) → `String` · [índice](#indice)

- `title`, `pattern`, `save_mode`: como en `dialog_file`.
- `drawer`: el cajón donde se abre; `""` = el de la última vez.
- `file`: el nombre que sale escrito; `""` = ninguno.

Como `dialog_file`, empezando en ese cajón y con ese nombre. Para "Guardar como..." con el nombre del fichero
abierto.

Ver también: [`dialog_file`](#dialog_file), [`dialog_drawer`](#dialog_drawer).

<a id="dialog_font"></a>

#### [`dialog_font(title)`](#intuition_expanded_table) → `String` · [índice](#indice)

- `title`: el título de la petición.

Abre la petición de fuentes del sistema y espera. Devuelve la fuente elegida como `"nombre.font/tamaño"`
(`"topaz.font/8"`), o `""` si se canceló. Para abrirla, el nombre y el tamaño van por separado en `font_open`.

Ver también: [`font_open`](#font_open).

<a id="dialog_screen_mode"></a>

#### [`dialog_screen_mode(title)`](#intuition_expanded_table) → `Bool` · [índice](#indice)

- `title`: el título de la petición.

Abre la petición de modo de pantalla del sistema, empezando en el del Workbench, y espera. Devuelve `true` si se
eligió uno: entonces `screen_mode_id`, `screen_mode_width`, `screen_mode_height` y `screen_mode_depth` lo dan, para
`screen_open_mode`. `false` si se canceló.

Ver también: [`screen_mode_id`](#screen_mode_id), [`screen_open_mode`](#screen_open_mode).

<a id="gadget_height"></a>

#### [`gadget_height(gadget)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gadget`: el número del gadget.

Devuelve su alto en píxeles, también cuando se creó con alto 0. 0 si no es un gadget.

Ver también: [`gadget_width`](#gadget_width).

<a id="gadget_id"></a>

#### [`gadget_id()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el número del último gadget usado. Se mira en el `On Gadget` del `EventLoop` y se compara con lo que
devolvió su `*_create`.

Ver también: [`button_create`](#button_create), [`event_window`](#event_window).

<a id="gadget_width"></a>

#### [`gadget_width(gadget)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gadget`: el número del gadget.

Devuelve su ancho en píxeles, también cuando se creó con ancho 0 y lo midió Dash. 0 si no es un gadget.

Ver también: [`gadget_height`](#gadget_height).

<a id="integer_create"></a>

#### [`integer_create(win, x, y, w, h, value)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`, `w`, `h`: posición y tamaño.
- `value`: el número con el que empieza.

Crea un campo que solo admite números enteros, de hasta 10 cifras. `On Gadget` llega al pulsar Return o Tab.

Ver también: [`integer_get`](#integer_get), [`integer_set`](#integer_set), [`textfield_create`](#textfield_create).

<a id="integer_get"></a>

#### [`integer_get(gad)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gad`: el número del campo.

Devuelve el número escrito, también si aún no se pulsó Return. -1 si no es un campo de números.

Ver también: [`integer_set`](#integer_set).

<a id="integer_set"></a>

#### [`integer_set(gad, value)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del campo.
- `value`: el número nuevo.

Cambia el número que enseña.

Ver también: [`integer_get`](#integer_get).

<a id="listview_add"></a>

#### [`listview_add(gad, text)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número de la lista.
- `text`: la línea.

Añade una línea al final. La lista guarda su propia copia del texto.

Ver también: [`listview_clear`](#listview_clear).

<a id="listview_add_lines"></a>

#### [`listview_add_lines(gad, text)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número de la lista.
- `text`: las líneas, separadas por saltos de línea.

Las añade al final todas de una vez: mucho más rápido que `listview_add` una a una.

Ver también: [`listview_add`](#listview_add).

<a id="listview_clear"></a>

#### [`listview_clear(gad)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número de la lista.

Quita todas las líneas y deja la lista sin ninguna elegida.

Ver también: [`listview_add`](#listview_add).

<a id="listview_create"></a>

#### [`listview_create(win, x, y, w, h)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`, `w`, `h`: posición y tamaño.

Crea una lista vacía con su barra para desplazarla. Las líneas se añaden con `listview_add`. Al elegir una llega
`On Gadget`.

Ver también: [`listview_add`](#listview_add), [`listview_selected`](#listview_selected), [`listview_clear`](#listview_clear).

<a id="listview_selected"></a>

#### [`listview_selected(gad)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gad`: el número de la lista.

Devuelve la línea elegida, contando desde 0, o -1 si no hay ninguna.

Ver también: [`listview_create`](#listview_create).

<a id="number_create"></a>

#### [`number_create(win, x, y, w, h, value)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`, `w`, `h`: posición y tamaño.
- `value`: el número que enseña.

Crea una caja con borde que enseña un número y no se puede editar. Para un contador o un resultado.

Ver también: [`number_set`](#number_set).

<a id="number_set"></a>

#### [`number_set(gad, value)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del gadget.
- `value`: el número nuevo.

Cambia el número que enseña.

Ver también: [`number_create`](#number_create).

<a id="palette_create"></a>

#### [`palette_create(win, x, y, w, h, depth)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`, `w`, `h`: posición y tamaño.
- `depth`: cuántos colores enseña: 2 elevado a `depth` (3 = 8 colores); 0 = 4 colores.

Crea un gadget con los colores de la pantalla para elegir uno. Empieza en el color 1. Manda `On Gadget` al elegir.

Ver también: [`palette_get`](#palette_get), [`palette_set`](#palette_set), [`dialog_color`](#dialog_color).

<a id="palette_get"></a>

#### [`palette_get(gad)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gad`: el número del gadget.

Devuelve el color elegido. -1 si no es un gadget de paleta.

Ver también: [`palette_set`](#palette_set).

<a id="palette_set"></a>

#### [`palette_set(gad, color)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del gadget.
- `color`: el color.

Elige ese color. No manda `On Gadget`.

Ver también: [`palette_get`](#palette_get).

<a id="radio_create"></a>

#### [`radio_create(win, x, y, options)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`: dónde va el primer botón; los demás van debajo, con su texto a la derecha.
- `options`: las opciones separadas por `|`.

Crea un grupo de botones de radio, de los que solo uno está elegido. Empieza en el primero, el 0. Manda
`On Gadget` al cambiar.

Ver también: [`radio_get`](#radio_get), [`radio_set`](#radio_set), [`cycle_create`](#cycle_create).

<a id="radio_get"></a>

#### [`radio_get(gad)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gad`: el número del grupo.

Devuelve el botón elegido, desde 0. -1 si no es un grupo de radio.

Ver también: [`radio_set`](#radio_set).

<a id="radio_set"></a>

#### [`radio_set(gad, index)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del grupo.
- `index`: el botón, desde 0.

Elige ese botón. No manda `On Gadget`.

Ver también: [`radio_get`](#radio_get).

<a id="screen_font_height"></a>

#### [`screen_font_height()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el alto en píxeles de la fuente de la pantalla: la del programa, la de la ventana actual o, sin ninguna,
la del Workbench. Es la fuente de las barras de título y de los gadgets. Una fila de gadgets cómoda mide
`screen_font_height() + 6`.

Ver también: [`screen_font_text_width`](#screen_font_text_width), [`window_create`](#window_create).

<a id="screen_font_text_width"></a>

#### [`screen_font_text_width(text)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `text`: el texto.

Devuelve cuántos píxeles de ancho ocupa el texto con la fuente de la pantalla. Sirve para dar a una ventana o a
una columna de etiquetas el ancho justo.

Ver también: [`screen_font_height`](#screen_font_height), [`gfx_text_len`](#gfx_text_len).

<a id="screen_mode_depth"></a>

#### [`screen_mode_depth()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve la profundidad elegida en el último `dialog_screen_mode`: 3 son 8 colores, 8 son 256.

Ver también: [`dialog_screen_mode`](#dialog_screen_mode).

<a id="screen_mode_height"></a>

#### [`screen_mode_height()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el alto elegido en el último `dialog_screen_mode`.

Ver también: [`dialog_screen_mode`](#dialog_screen_mode).

<a id="screen_mode_id"></a>

#### [`screen_mode_id()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el modo elegido en el último `dialog_screen_mode`, el número que pide `screen_open_mode`.

Ver también: [`dialog_screen_mode`](#dialog_screen_mode), [`screen_open_mode`](#screen_open_mode).

<a id="screen_mode_width"></a>

#### [`screen_mode_width()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el ancho elegido en el último `dialog_screen_mode`.

Ver también: [`dialog_screen_mode`](#dialog_screen_mode).

<a id="screen_to_back"></a>

#### [`screen_to_back()`](#intuition_expanded_table) · [índice](#indice)

Pone detrás la pantalla del programa, y se ve la de debajo (el Workbench). Sin pantalla propia no hace nada.

Ver también: [`screen_to_front`](#screen_to_front).

<a id="screen_to_front"></a>

#### [`screen_to_front()`](#intuition_expanded_table) · [índice](#indice)

Pone delante la pantalla del programa (la de `screen_open`). Sin pantalla propia no hace nada.

Ver también: [`screen_to_back`](#screen_to_back), [`screen_open`](#screen_open).

<a id="slider_create"></a>

#### [`slider_create(win, x, y, w, h, min, max, value)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`, `w`, `h`: posición y tamaño. Más ancho que alto es horizontal.
- `min`, `max`: el valor del principio y el del final.
- `value`: el valor con el que empieza; si se sale, se queda en `min` o `max`.

Crea un deslizador. Manda `On Gadget` mientras se arrastra, no solo al soltarlo.

Ver también: [`slider_get`](#slider_get), [`slider_set`](#slider_set).

<a id="slider_get"></a>

#### [`slider_get(gad)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `gad`: el número del deslizador.

Devuelve su valor, entre `min` y `max`.

Ver también: [`slider_set`](#slider_set).

<a id="slider_set"></a>

#### [`slider_set(gad, value)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del deslizador.
- `value`: el valor nuevo.

Mueve el deslizador. No manda `On Gadget`.

Ver también: [`slider_get`](#slider_get).

<a id="textfield_create"></a>

#### [`textfield_create(win, x, y, w, h, maxlen)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `win`: la ventana; 0, la actual.
- `x`, `y`, `w`, `h`: posición y tamaño; 0 lo mide Dash (diez letras de ancho).
- `maxlen`: cuántas letras caben como mucho; 0 = 64.

Crea un campo de texto. Lleva las teclas de edición del sistema y las de copiar y pegar. `On Gadget` llega al
pulsar Return o Tab.

Ver también: [`textfield_get`](#textfield_get), [`textfield_set`](#textfield_set), [`integer_create`](#integer_create).

<a id="textfield_get"></a>

#### [`textfield_get(gad)`](#intuition_expanded_table) → `String` · [índice](#indice)

- `gad`: el número del campo.

Devuelve lo que hay escrito, también si aún no se pulsó Return. `""` si no es un campo.

Ver también: [`textfield_set`](#textfield_set).

<a id="textfield_set"></a>

#### [`textfield_set(gad, text)`](#intuition_expanded_table) · [índice](#indice)

- `gad`: el número del campo.
- `text`: el texto nuevo.

Cambia lo que enseña el campo.

Ver también: [`textfield_get`](#textfield_get).

<a id="window_activate"></a>

#### [`window_activate(handle)`](#intuition_expanded_table) · [índice](#indice)

- `handle`: el número de la ventana; 0, la actual.

La hace la ventana activa, la que recibe el teclado. No la pone delante: para eso, `window_to_front`.

Ver también: [`window_to_front`](#window_to_front).

<a id="window_border_bottom"></a>

#### [`window_border_bottom()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el grosor del borde de abajo de la ventana actual, en píxeles; 0 sin ventana.

Ver también: [`window_border_top`](#window_border_top).

<a id="window_border_left"></a>

#### [`window_border_left()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el grosor del borde izquierdo de la ventana actual, en píxeles; 0 sin ventana.

Ver también: [`window_border_top`](#window_border_top).

<a id="window_border_right"></a>

#### [`window_border_right()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el grosor del borde derecho de la ventana actual, en píxeles; 0 sin ventana.

Ver también: [`window_border_top`](#window_border_top).

<a id="window_border_top"></a>

#### [`window_border_top()`](#intuition_expanded_table) → `Int` · [índice](#indice)

Devuelve el grosor del borde de arriba de la ventana actual, con la barra de título, en píxeles; 0 sin ventana.
Depende de la fuente de la pantalla. Hace falta para calcular el tamaño de fuera de una ventana; con el flag 8 de
`window_create` no.

Ver también: [`window_border_bottom`](#window_border_bottom), [`window_border_left`](#window_border_left), [`window_border_right`](#window_border_right), [`window_create`](#window_create).

<a id="window_close"></a>

#### [`window_close(handle)`](#intuition_expanded_table) · [índice](#indice)

- `handle`: el número de la ventana; 0, la actual.

Cierra la ventana. Si era la actual, no queda ventana actual: antes de dibujar otra vez, `window_use`. Sus gadgets
dejan de dibujarse. Cerrar una que ya está cerrada no hace nada.

Ver también: [`window_create`](#window_create), [`window_use`](#window_use), [`close_window`](#close_window).

<a id="window_create"></a>

#### [`window_create(title, x, y, w, h, flags)`](#intuition_expanded_table) → `Int` · [índice](#indice)

- `title`: el título. Con `""`, sin flag 1 y con los flags 2 y 4, la ventana no tiene barra de título.
- `x`, `y`: la posición en la pantalla.
- `w`, `h`: el tamaño, 40 x 20 como poco.
- `flags`: se suman. 1 = se puede cambiar de tamaño; 2 = sin bordes; 4 = sin botón de cerrar; 8 = `w` y `h` son
  el interior, sin los bordes; 16 = el botón derecho va al programa (`On RightClick`) en vez de a los menús;
  32 = no se activa al abrirse: la ventana activa sigue siéndolo (para un aviso que va y viene).

Abre la ventana en la pantalla del programa, si se abrió una, o en el Workbench. Devuelve su número (1 a 16) y la
hace la ventana actual: los `gfx_*` dibujan en ella. Devuelve 0 si no se pudo abrir o si ya hay 16.

Ver también: [`window_close`](#window_close), [`window_use`](#window_use), [`screen_font_height`](#screen_font_height), [`event_window`](#event_window).

<a id="window_move"></a>

#### [`window_move(handle, x, y)`](#intuition_expanded_table) · [índice](#indice)

- `handle`: el número de la ventana; 0, la actual.
- `x`, `y`: la posición nueva en la pantalla (no un desplazamiento).

Lleva la ventana a ese sitio. Intuition lo hace un momento después, no al volver de la llamada. Un
`window_resize` justo después cuenta ya con la posición nueva.

Ver también: [`window_resize`](#window_resize), [`window_create`](#window_create).

<a id="window_resize"></a>

#### [`window_resize(handle, w, h)`](#intuition_expanded_table) · [índice](#indice)

- `handle`: el número de la ventana; 0, la actual.
- `w`, `h`: el tamaño nuevo, de fuera (con los bordes).

Cambia el tamaño de la ventana. Como `window_move`, Intuition lo hace un momento después.

Ver también: [`window_move`](#window_move), [`window_border_top`](#window_border_top).

<a id="window_title"></a>

#### [`window_title(handle, title)`](#intuition_expanded_table) · [índice](#indice)

- `handle`: el número de la ventana; 0, la actual.
- `title`: el título nuevo.

Cambia el texto de la barra de título. Para enseñar un estado: el nombre del fichero, un `*` si hay cambios.

Ver también: [`window_create`](#window_create).

<a id="window_to_back"></a>

#### [`window_to_back(handle)`](#intuition_expanded_table) · [índice](#indice)

- `handle`: el número de la ventana; 0, la actual.

Pone la ventana detrás de las demás de su pantalla (delante de las de fondo y de la barra de título; una de fondo, detrás de las otras de fondo). Si ya está detrás, no hace nada: se puede llamar en cada vuelta para que una ventana se quede siempre atrás.

Ver también: [`window_to_front`](#window_to_front).

<a id="window_to_front"></a>

#### [`window_to_front(handle)`](#intuition_expanded_table) · [índice](#indice)

- `handle`: el número de la ventana; 0, la actual.

Pone la ventana delante de las demás de su pantalla; una de fondo, delante de las otras de fondo. Si ya está delante, no hace nada.

Ver también: [`window_to_back`](#window_to_back), [`window_activate`](#window_activate).

<a id="window_use"></a>

#### [`window_use(handle)`](#intuition_expanded_table) → `Bool` · [índice](#indice)

- `handle`: el número de una ventana de `window_create`, o 0 para la ventana declarada (`Window X ... end`) abierta
  la última.

La hace la ventana actual: los `gfx_*` dibujan en ella y el número 0 de las demás funciones es ella. Devuelve
`false` si esa ventana no está abierta, y entonces no cambia nada.

Ver también: [`window_create`](#window_create), [`gfx_pen`](#gfx_pen).

[Volver al índice](#indice)

<a id="menu_functions"></a>

### Menús

Los menús de la barra de la pantalla para la ventana de `gt_init`. Se describen en orden (`menu_title`, sus
`menu_item`, el siguiente `menu_title`...) y `menu_attach()` los pone. Cada opción tiene un número del programa.
Se leen con `menu_event()` en un bucle propio, o en el `On Menu` de un `EventLoop` con `menu_id()`. Los menús de
MUI van aparte (`mui_menu_*`).

<a id="menu_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`menu_attach()`](#menu_attach) | Bool | Pone los menús en la ventana (después de definirlos todos) |  |
| [`menu_check_item(label, shortcut, id)`](#menu_check_item) | — | Añade una opción de menú con una marca que cambia cada vez que se elige |  |
| [`menu_checked(id)`](#menu_checked) | Int | 1 si está puesta la marca de esa opción |  |
| [`menu_enable(id, enabled)`](#menu_enable) | — | Activa o desactiva (en gris) una opción de menú, después de menu_attach |  |
| [`menu_event()`](#menu_event) | Int | Mira si hay un evento de menú: el número de la opción, o -1/-2 |  |
| [`menu_id()`](#menu_id) | Int | En el On Menu de un EventLoop: el número de la opción elegida |  |
| [`menu_item(label, shortcut, id)`](#menu_item) | — | Añade una opción de menú con su tecla y su número |  |
| [`menu_separator()`](#menu_separator) | — | Añade una raya de separación al menú |  |
| [`menu_sub(label, shortcut, id)`](#menu_sub) | — | Añade una opción de un submenú |  |
| [`menu_title(label)`](#menu_title) | — | Añade el título de un menú |  |

<a id="menu_attach"></a>

#### [`menu_attach()`](#menu_functions_table) → `Bool` · [índice](#indice)

Pone en la ventana los menús descritos. Va después de `gt_init` y del último `menu_*`. Otro `menu_attach`
reemplaza los menús. Devuelve `false` si no se pudo.

Ver también: [`menu_title`](#menu_title), [`menu_event`](#menu_event).

<a id="menu_check_item"></a>

#### [`menu_check_item(label, shortcut, id)`](#menu_functions_table) · [índice](#indice)

- `label`: el texto.
- `shortcut`: la letra del atajo con Amiga (`"N"` = Amiga+N); `""` ninguno.
- `id`: el número que da al elegirla.

Añade una opción con marca: cada vez que se elige, la marca se pone o se quita. `menu_checked` la lee.

Ver también: [`menu_checked`](#menu_checked).

<a id="menu_checked"></a>

#### [`menu_checked(id)`](#menu_functions_table) → `Int` · [índice](#indice)

- `id`: el número de la opción.

Devuelve 1 si tiene la marca puesta, si no 0.

Ver también: [`menu_check_item`](#menu_check_item).

<a id="menu_enable"></a>

#### [`menu_enable(id, enabled)`](#menu_functions_table) · [índice](#indice)

- `id`: el número de la opción.
- `enabled`: `false` la desactiva (en gris), `true` la activa.

Va después de `menu_attach`.

Ver también: [`menu_attach`](#menu_attach).

<a id="menu_event"></a>

#### [`menu_event()`](#menu_functions_table) → `Int` · [índice](#indice)

Mira, sin esperar, si se eligió una opción. Devuelve su número, -1 si no hay nada o -2 si se pulsó el botón de
cerrar. Si se eligieron varias de una vez, salen una a una.

Ver también: [`menu_id`](#menu_id), [`gt_event`](#gt_event).

<a id="menu_id"></a>

#### [`menu_id()`](#menu_functions_table) → `Int` · [índice](#indice)

Dentro del `On Menu` de un `EventLoop`, devuelve el número de la opción elegida.

Ver también: [`menu_event`](#menu_event).

<a id="menu_item"></a>

#### [`menu_item(label, shortcut, id)`](#menu_functions_table) · [índice](#indice)

- `label`: el texto.
- `shortcut`: la letra del atajo con Amiga (`"N"` = Amiga+N); `""` ninguno.
- `id`: el número que da al elegirla.

Añade una opción al último menú.

Ver también: [`menu_sub`](#menu_sub), [`menu_check_item`](#menu_check_item), [`menu_separator`](#menu_separator).

<a id="menu_separator"></a>

#### [`menu_separator()`](#menu_functions_table) · [índice](#indice)

Añade una raya entre opciones.

Ver también: [`menu_item`](#menu_item).

<a id="menu_sub"></a>

#### [`menu_sub(label, shortcut, id)`](#menu_functions_table) · [índice](#indice)

- `label`: el texto.
- `shortcut`: la letra del atajo con Amiga (`"N"` = Amiga+N); `""` ninguno.
- `id`: el número que da al elegirla.

Añade una opción a un submenú de la última opción: esa opción pasa a abrir el submenú.

Ver también: [`menu_item`](#menu_item).

<a id="menu_title"></a>

#### [`menu_title(label)`](#menu_functions_table) · [índice](#indice)

- `label`: el título en la barra.

Empieza un menú nuevo; las opciones que siguen van en él.

Ver también: [`menu_item`](#menu_item), [`menu_attach`](#menu_attach).

[Volver al índice](#indice)

<a id="mui_functions"></a>

### MUI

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

**Ejemplo** (`tests/test_doc_mui.dash`, que también es un test: se prueba con los demás):

```dash
# MUI: una ventana con un formulario, una lista y botones, y su bucle de eventos.

const ID_GUARDAR = 1
const ID_LISTA = 2

Main
    if mui_app_begin("Ejemplo", "EJEMPLO") == 0
        Print "hace falta MUI y un 68020"
        return
    end
    win = mui_window_begin("Preferencias", 0)
        mui_columns_begin(2)                       # un formulario: etiqueta y campo en cada fila
            mui_label("Nombre:")
            nombre = mui_string("Amiga", 40)
            mui_label("Colores:")
            colores = mui_cycle("2|4|8|16")
            mui_label("Sonido:")
            sonido = mui_checkbox(true)
        mui_group_end()
        maquinas = mui_list()
        mui_hgroup_begin()
            guardar = mui_button("_Guardar")
            mui_space()
            cancelar = mui_button("_Cancelar")
        mui_group_end()
    mui_window_end()
    mui_list_add(maquinas, "A500")
    mui_list_add(maquinas, "Lorraine")
    mui_list_add(maquinas, "A1200")
    cuantos = [2, 4, 8, 16]
    mui_on_press(guardar, ID_GUARDAR)
    mui_on_change(maquinas, ID_LISTA)
    if mui_window_open(win) == 0
        Print "no se pudo abrir la ventana"
        return
    end

    mui_set_value(maquinas, 1)                     # para la prueba: elige una línea y pulsa Guardar
    mui_press(guardar)
    ev = mui_wait_event()
    while ev != -1
        if ev == ID_LISTA
            Print "elegida: " + mui_list_get(maquinas, mui_get_value(maquinas))
        elif ev == ID_GUARDAR
            n = cuantos[mui_get_value(colores)]    # la opción elegida, desde 0
            Print "guardado: " + mui_get_text(nombre) + ", #{n} colores, sonido #{mui_get_value(sonido)}"
            ev = -1
        end
        if ev != -1
            ev = mui_wait_event()
        end
    end
    mui_app_end()
    Print "fin"
end
```

**Ejemplo** (`tests/test_doc_mui_lienzo.dash`, que también es un test: se prueba con los demás):

```dash
# MUI: una zona de dibujo que MUI repinta cuando hace falta, con los gfx_, y que responde a los clics.

const ID_CLIC = 1
const ID_FIN = 2

var centro: Int = -1

# MUI la llama al abrir, al cambiar de tamaño y con mui_canvas_redraw; x, y es la esquina de la zona
func pinta(x: Int, y: Int, ancho: Int, alto: Int)
    gfx_pen(0)
    gfx_rect(x, y, x + ancho - 1, y + alto - 1)
    gfx_pen(2)
    gfx_circle_fill(x + ancho / 2, y + alto / 2, alto / 3)
    centro = gfx_pixel_read(x + ancho / 2, y + alto / 2)
end

Main
    if mui_app_begin("Lienzo", "LIENZO") == 0
        Print "hace falta MUI y un 68020"
        return
    end
    win = mui_window_begin("Lienzo", 0)
        lienzo = mui_canvas(160, 100)
    mui_window_end()
    mui_canvas_on_draw(lienzo, pinta)
    mui_canvas_on_input(lienzo, ID_CLIC)       # antes de abrir la ventana
    mui_window_open(win)
    Print "dibujada, el centro es del color #{centro}"

    mui_timer(1500, ID_FIN)                    # para la prueba: acaba sola
    ev = mui_wait_event()
    while ev != -1 and ev != ID_FIN
        if ev == ID_CLIC and mui_canvas_key(lienzo) == -1
            Print "clic en #{mui_canvas_mouse_x(lienzo)}, #{mui_canvas_mouse_y(lienzo)}"
            mui_canvas_redraw(lienzo)
        end
        ev = mui_wait_event()
    end
    Print "clic: botón #{mui_canvas_button(lienzo)}"
    mui_app_end()
    Print "fin"
end
```

**Más ejemplos**, pequeños, de unas funciones (también son tests; la ayuda del Amiga los enseña en la ficha de cada función que usan): `tests/test_doc_mui_boton.dash`, `tests/test_doc_mui_formulario.dash`, `tests/test_doc_mui_lista.dash`.

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="mui_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`mui_active_object(win)`](#mui_active_object) | Int (dirección) | El objeto de la ventana que tiene el teclado (un campo de texto donde se escribe), o 0 (Tachyon, lo contaron Alex Agauser y Ferrán García) |  |
| [`mui_app_begin(title, base)`](#mui_app_begin) | Int (dirección) | Abre muimaster.library y crea la aplicación MUI (base: el nombre ARexx); 0 si no hay MUI o la CPU es un 68000 |  |
| [`mui_app_end()`](#mui_app_end) | — | Deshace la aplicación con sus ventanas y objetos, y cierra MUI (también al acabar) |  |
| [`mui_app_field_colors(r, g, b, active_r, active_g, active_b, cursor_r, cursor_g, cursor_b)`](#mui_app_field_colors) | — | El fondo (RGB, 0-255 cada uno) de todos los campos de texto de la aplicación (string, text_editor, combo), sin el cursor y con él, y el color del cursor; lo toman las ventanas que se abran después. El texto sigue negro: un gris en el que aún se lea, como 96, 96, 104 y 120, 120, 128. MUI 4 o más: con MUI 3.8 los campos se quedan con las preferencias del usuario |  |
| [`mui_app_icon(path)`](#mui_app_icon) | Bool | El icono (ruta sin ".info", como "PROGDIR:Programa") que deja la aplicación iconificada en el Workbench; sin él, el de MUI. false si no puede leerlo |  |
| [`mui_app_iconified()`](#mui_app_iconified) | Bool | true mientras la aplicación está iconificada (sus ventanas cerradas y su icono en el Workbench) |  |
| [`mui_app_iconify(on)`](#mui_app_iconify) | — | true cierra todas las ventanas de la aplicación y deja su icono en el Workbench (con doble clic en él vuelven a abrirse, como estaban); false las abre de nuevo desde el programa. Lo mismo que HIDE y SHOW de MUI por ARexx |  |
| [`mui_app_rexx(app, func)`](#mui_app_rexx) | — | Cada orden ARexx al puerto de la aplicación (su base y ".1": "BASE.1") que MUI no contesta por sí mismo (QUIT, SHOW, HIDE, INFO...) llama a f(orden: String) -> String con la línea entera: lo que devuelve es el RESULT, y mui_rexx_fail durante la llamada pone el RC. Se ejecuta mientras mui_wait_event espera |  |
| [`mui_balance()`](#mui_balance) | Int (dirección) | Una barra que el usuario arrastra para repartir el sitio entre sus vecinos |  |
| [`mui_button(label)`](#mui_button) | Int (dirección) | Un botón (un guion bajo delante de una letra la hace su atajo de teclado); mui_set_value 1 lo deja hundido (la pestaña o la lista que se ve) y 0 lo suelta |  |
| [`mui_canvas(min_width, min_height)`](#mui_canvas) | Int (dirección) | Una zona de dibujo (crece con la ventana); se dibuja desde mui_canvas_on_draw |  |
| [`mui_canvas_buffered(canvas, on)`](#mui_canvas_buffered) | — | Dibuja la zona en un bitmap propio y la enseña de golpe al acabar (sin zona a medio dibujar; las mismas coordenadas; mui_canvas_update sigue dibujando en la ventana) |  |
| [`mui_canvas_button(canvas)`](#mui_canvas_button) | Int | 1 si lo último fue un clic izquierdo; si no, 0 |  |
| [`mui_canvas_char(canvas)`](#mui_canvas_char) | String | El carácter de la última tecla en la zona, con las mayúsculas y el mapa de teclado ("" si no hay; dashweb D31). Con Ctrl, una letra da su código de control y un signo el signo (Ctrl + "/") |  |
| [`mui_canvas_drag(canvas)`](#mui_canvas_drag) | Int | El último evento de arrastre: 1 moviéndose con el botón pulsado, 2 soltado (0 antes de ninguno) |  |
| [`mui_canvas_key(canvas)`](#mui_canvas_key) | Int | El código en bruto de la última tecla; -1 si lo último no fue una tecla |  |
| [`mui_canvas_mouse_x(canvas)`](#mui_canvas_mouse_x) | Int | La X del último clic o de la rueda, desde el borde izquierdo de la zona |  |
| [`mui_canvas_mouse_y(canvas)`](#mui_canvas_mouse_y) | Int | La Y del último clic o de la rueda, desde el borde de arriba de la zona |  |
| [`mui_canvas_on_drag(canvas, id)`](#mui_canvas_on_drag) | — | El id del evento cuando se arrastra la zona (moverse con el botón izquierdo pulsado tras pulsarlo en ella) y cuando se suelta; mui_canvas_drag dice cuál, mui_canvas_mouse_x/y dónde (puede ser fuera de la zona). Llamarla antes de abrir la ventana |  |
| [`mui_canvas_on_draw(canvas, func)`](#mui_canvas_on_draw) | — | La función f(x, y, ancho, alto) que dibuja la zona con gfx_ (MUI la llama cuando hace falta) |  |
| [`mui_canvas_on_input(canvas, id)`](#mui_canvas_on_input) | — | mui_wait_event da id con un clic, la rueda o una tecla sobre la zona (llamarla antes de abrir la ventana) |  |
| [`mui_canvas_on_move(canvas, id)`](#mui_canvas_on_move) | — | mui_wait_event da id cuando el puntero se mueve sobre la zona o sale de ella, sin clic (los movimientos que lleguen entretanto hacen uno; llamarla antes de abrir la ventana) |  |
| [`mui_canvas_pointer_inside(canvas)`](#mui_canvas_pointer_inside) | Bool | True si el puntero está ahora sobre la zona |  |
| [`mui_canvas_pointer_x(canvas)`](#mui_canvas_pointer_x) | Int | La X del puntero ahora, desde el borde izquierdo de la zona (con clic o sin él) |  |
| [`mui_canvas_pointer_y(canvas)`](#mui_canvas_pointer_y) | Int | La Y del puntero ahora, desde el borde de arriba de la zona (con clic o sin él) |  |
| [`mui_canvas_qualifiers(canvas)`](#mui_canvas_qualifiers) | Int | Las teclas pulsadas en la última tecla, clic o rueda: 1 Mayúsculas, 2 Ctrl, 4 Alt, 8 Amiga, sumadas (Mayúsculas + Ctrl = 3); q & 1 dice si había Mayúsculas |  |
| [`mui_canvas_redraw(canvas)`](#mui_canvas_redraw) | — | Dibuja otra vez la zona ya |  |
| [`mui_canvas_set_pointer(canvas, shape)`](#mui_canvas_set_pointer) | — | La forma del puntero sobre la zona: 0 normal, 1 texto (I), 2 cambiar de tamaño a los lados, 3 arriba y abajo, 4 ocupado; cambia ya si el puntero está sobre la zona (o arrastrándola) y vuelve a la normal fuera de ella (Lorraine D16) |  |
| [`mui_canvas_take_keys(canvas, on)`](#mui_canvas_take_keys) | — | La zona recibe las teclas de la ventana aunque el puntero no esté encima (necesita mui_canvas_on_input): las que no coge otra zona bajo el puntero, si no hay otro objeto activo. Esc en una zona con teclas es del programa: un cierre de la ventana justo después (una commodity de CoffinOS cierra la ventana activa con Esc) no la cierra |  |
| [`mui_canvas_take_tab(canvas, on)`](#mui_canvas_take_tab) | — | Con el puntero sobre la zona, Tab y Mayúsculas+Tab son teclas para ella (mui_canvas_key 66, Mayúsculas en mui_canvas_qualifiers; necesita mui_canvas_on_input) y no el gadget siguiente y anterior de la ventana; fuera de ella pasan de gadget en gadget como siempre (Lorraine D48) |  |
| [`mui_canvas_update(canvas)`](#mui_canvas_update) | — | Llama ya a la función de dibujo sin borrar la zona (pinta solo lo que cambió) |  |
| [`mui_canvas_update_area(canvas, x, y, w, h)`](#mui_canvas_update_area) | — | Como mui_canvas_update, solo en la parte w x h en x, y de la zona (desde su esquina): el dibujo se recorta a ella y, con mui_canvas_buffered, solo ella pasa del búfer a la ventana |  |
| [`mui_canvas_updating()`](#mui_canvas_updating) | Bool | En la función de dibujo: true si corre por un mui_canvas_update (lo demás sigue ahí) |  |
| [`mui_canvas_wheel(canvas)`](#mui_canvas_wheel) | Int | +1 / -1 si lo último fue la rueda del ratón (arriba/abajo); si no, 0 |  |
| [`mui_checkbox(checked)`](#mui_checkbox) | Int (dirección) | Una casilla |  |
| [`mui_columns_begin(columns)`](#mui_columns_begin) | Int (dirección) | Empieza un grupo en rejilla con tantas columnas (formularios: etiqueta, campo...) |  |
| [`mui_combo(text, options)`](#mui_combo) | Int (dirección) | Un campo de texto con una lista que se despliega (fuente, tamaño; opciones "A\|B"): se escribe o se elige una línea (doble clic); mui_get_text / mui_set_text, mui_list_* cambian las líneas, mui_on_ack con Return o al elegir una línea |  |
| [`mui_context_menu_begin(title)`](#mui_context_menu_begin) | Int (dirección) | Empieza un menú contextual (en cualquier sitio, no solo en una ventana): sus opciones como en un menú (mui_menu_item, mui_menu_check, mui_submenu_begin...) hasta mui_menu_end; se da a un objeto con mui_set_context_menu (Lorraine D15) |  |
| [`mui_cycle(options)`](#mui_cycle) | Int (dirección) | Un gadget de opciones que cambian al pulsarlo; opciones separadas por \| ("Uno\|Dos\|Tres") |  |
| [`mui_frame_begin(title, horizontal)`](#mui_frame_begin) | Int (dirección) | Empieza un grupo con marco y un título ("" = ninguno) |  |
| [`mui_gauge(max)`](#mui_gauge) | Int (dirección) | Una barra de progreso de 0 a max |  |
| [`mui_get_text(obj)`](#mui_get_text) | String | El texto de un campo de texto, un texto, un botón o el título de una ventana |  |
| [`mui_get_value(obj)`](#mui_get_value) | Int | El valor: casilla 1/0, opción elegida, nivel del deslizador, progreso, marca de menú 1/0, botón hundido 1/0 |  |
| [`mui_group_end()`](#mui_group_end) | — | Acaba el grupo abierto |  |
| [`mui_height(obj)`](#mui_height) | Int | El alto de un objeto en la pantalla en píxeles (0 antes de abrirse su ventana) |  |
| [`mui_help(obj, text)`](#mui_help) | — | Una ayuda en burbuja que sale cuando el puntero se para sobre el objeto |  |
| [`mui_hgroup_begin()`](#mui_hgroup_begin) | Int (dirección) | Empieza un grupo horizontal dentro del grupo abierto |  |
| [`mui_image(file)`](#mui_image) | Int (dirección) | Una imagen de un fichero con los datatypes (ILBM; PNG, JPEG, GIF si están sus datatypes); mui_set_text cambia el fichero |  |
| [`mui_image_button(file)`](#mui_image_button) | Int (dirección) | Un botón con una imagen (un icono de barra de herramientas; ILBM, o lo que lean los datatypes): mui_on_press como un botón, mui_set_text cambia la imagen |  |
| [`mui_image_toggle(file, group, selected)`](#mui_image_toggle) | Int (dirección) | Un botón con imagen que se queda pulsado (negrita, cursiva): valor 1/0 con mui_get_value / mui_set_value, mui_on_change cuando cambia; group > 0: pulsar uno suelta los demás de ese grupo (alineación), y mui_on_change solo salta en el pulsado |  |
| [`mui_label(text)`](#mui_label) | Int (dirección) | La etiqueta de una fila de un formulario (alineada a la derecha) |  |
| [`mui_list()`](#mui_list) | Int (dirección) | Una lista de textos con barra de desplazamiento; su valor es la línea elegida (-1 ninguna) |  |
| [`mui_list_add(list, text)`](#mui_list_add) | — | Añade una línea al final |  |
| [`mui_list_add_lines(list, text)`](#mui_list_add_lines) | — | Añade al final cada línea de text (separadas por saltos de línea), todas de una vez: mucho más rápido que mui_list_add una a una |  |
| [`mui_list_clear(list)`](#mui_list_clear) | — | Quita todas las líneas |  |
| [`mui_list_count(list)`](#mui_list_count) | Int | Cuántas líneas hay |  |
| [`mui_list_get(list, pos)`](#mui_list_get) | String | El texto de la línea de pos ("" fuera de la lista) |  |
| [`mui_list_insert(list, pos, text)`](#mui_list_insert) | — | Mete una línea en pos (0 = la primera) |  |
| [`mui_list_no_hbar()`](#mui_list_no_hbar) | Int (dirección) | Una mui_list que nunca enseña la barra horizontal de abajo (MUI 5; los MUI anteriores no la tienen) |  |
| [`mui_list_quiet(list, quiet)`](#mui_list_quiet) | — | Mientras está callada, la lista no se redibuja (para añadir muchas líneas) |  |
| [`mui_list_remove(list, pos)`](#mui_list_remove) | — | Quita la línea de pos |  |
| [`mui_list_stripes(list, on)`](#mui_list_stripes) | — | Filas de colores alternos, los de las preferencias de MUI (MUI 5; uno anterior no hace nada) |  |
| [`mui_menu_add(win, title)`](#mui_menu_add) | Int (dirección) | Empieza un menú nuevo al final de la barra de una ventana ya hecha (abierta o no): sus opciones como en mui_menu_begin, hasta mui_menu_end |  |
| [`mui_menu_begin(title)`](#mui_menu_begin) | Int (dirección) | Empieza un menú de la ventana que se está haciendo |  |
| [`mui_menu_check(title, key, id, checked)`](#mui_menu_check) | Int (dirección) | Una opción de menú con marca: elegirla cambia la marca y mui_wait_event da id; mui_get_value / mui_set_value leen y ponen la marca |  |
| [`mui_menu_end()`](#mui_menu_end) | — | Acaba el menú |  |
| [`mui_menu_extend(menu)`](#mui_menu_extend) | — | Abre otra vez un menú o submenú ya hecho (también uno contextual) para añadir opciones al final, hasta mui_menu_end |  |
| [`mui_menu_item(title, key, id)`](#mui_menu_item) | Int (dirección) | Una opción de menú: key = la letra de Amiga+tecla ("" ninguna); mui_wait_event da id |  |
| [`mui_menu_radio(title, key, id, checked)`](#mui_menu_radio) | Int (dirección) | Una opción de menú de un grupo: las seguidas (sin nada entre medias) son un grupo, y elegir una la marca y desmarca las otras; mui_wait_event da id; mui_get_value / mui_set_value leen y ponen la marca |  |
| [`mui_menu_remove(obj)`](#mui_menu_remove) | — | Quita una opción, un submenú o un menú entero (con sus opciones) de su ventana, también abierta; se libera y su número deja de valer |  |
| [`mui_menu_separator()`](#mui_menu_separator) | Int (dirección) | Una raya de separación en el menú; la devuelve (para mui_menu_remove) |  |
| [`mui_on_ack(obj, id)`](#mui_on_ack) | — | mui_wait_event da id cuando se pulsa Return en un campo de texto (en un mui_combo, también al elegir una línea) |  |
| [`mui_on_activate(win, id)`](#mui_on_activate) | — | mui_wait_event da id cuando la ventana pasa a ser la activa (un clic en ella, al abrirla, mui_window_activate) |  |
| [`mui_on_change(obj, id)`](#mui_on_change) | — | mui_wait_event da id cuando cambia el valor o el texto |  |
| [`mui_on_close(win, id)`](#mui_on_close) | — | mui_wait_event da id cuando se pulsa el botón de cerrar de la ventana (en la primera ventana, por defecto: -1) |  |
| [`mui_on_deactivate(win, id)`](#mui_on_deactivate) | — | mui_wait_event da id cuando la ventana deja de ser la activa (un clic en otra ventana, al cerrarla) |  |
| [`mui_on_double(list, id)`](#mui_on_double) | — | mui_wait_event da id con un doble clic en la lista |  |
| [`mui_on_drop(obj, id)`](#mui_on_drop) | — | mui_wait_event devuelve id cuando se sueltan iconos del Workbench sobre ese objeto (una ventana: en cualquier sitio de ella); app_drop da sus rutas y app_drop_x/y dónde cayeron |  |
| [`mui_on_press(obj, id)`](#mui_on_press) | — | mui_wait_event da id cuando se pulsa el botón |  |
| [`mui_poll_event()`](#mui_poll_event) | Int | Como mui_wait_event sin esperar: 0 si no hay evento |  |
| [`mui_post_event(id)`](#mui_post_event) | — | Un evento para el propio programa: mui_wait_event da id después de los que ya esperaban |  |
| [`mui_press(obj)`](#mui_press) | — | Envía el evento mui_on_press de un botón como si se hubiera pulsado |  |
| [`mui_register_begin(titles)`](#mui_register_begin) | Int (dirección) | Empieza unas pestañas ("Una\|Dos"); cada hijo es una página; valor = la página que se ve |  |
| [`mui_request(window, title, text, buttons)`](#mui_request) | Int | Pregunta con la petición de MUI sobre una ventana (0: sobre la aplicación), con sus botones separados por "\|" ("_Guardar\|_Descartar\|_Cancelar"); las ventanas de la aplicación esperan. El botón elegido: 1, 2... desde la izquierda, 0 el último (también Esc) |  |
| [`mui_request_text(window, title, text, initial, buttons)`](#mui_request_text) | String | Pide una línea de texto en una ventanita sobre otra (0: sobre la aplicación): el texto, un campo con initial y dos botones, "_Ok\|_Cancel" ("": esos). Return acepta y Esc cancela. Devuelve lo escrito, o "" si se cancela |  |
| [`mui_rexx_fail(rc)`](#mui_rexx_fail) | — | Desde la función de mui_app_rexx: el RC de la orden (5 aviso, 10 error, 20 fallo; entonces sin RESULT) |  |
| [`mui_scroll_begin()`](#mui_scroll_begin) | Int (dirección) | Empieza una zona con barras de desplazamiento (contenido más grande que la ventana) |  |
| [`mui_scrollbar(vertical)`](#mui_scrollbar) | Int (dirección) | Una barra de desplazamiento; su valor es la primera línea que se ve |  |
| [`mui_set_active(win, obj)`](#mui_set_active) | — | Hace de obj el objeto activo de la ventana: el cursor va a ese campo de texto (Amiga-L) |  |
| [`mui_set_background(obj, r, g, b)`](#mui_set_background) | — | Un fondo RGB (0-255 cada uno) para un objeto: un grupo, un texto, una etiqueta, un botón, una lista (y la lista de dentro) o una ventana (su grupo raíz); los objetos de dentro lo toman si no tienen el suyo |  |
| [`mui_set_context_menu(object, menu)`](#mui_set_context_menu) | — | El botón derecho sobre el objeto abre ese menú contextual (0: ninguno); sus opciones dan sus eventos; en un lienzo, mui_canvas_mouse_x/_y dicen dónde se pulsó y mui_canvas_button es 2 |  |
| [`mui_set_enabled(obj, enabled)`](#mui_set_enabled) | — | Activa o desactiva (en gris) un objeto, una opción de menú o un menú entero |  |
| [`mui_set_range(scrollbar, total, visible)`](#mui_set_range) | — | El tamaño del documento y de la parte que cabe |  |
| [`mui_set_string_pos(obj, pos)`](#mui_set_string_pos) | — | Pone el cursor de un campo de texto en esa posición (0 es el principio; pasado el final, al final) |  |
| [`mui_set_text(obj, text)`](#mui_set_text) | — | Cambia el texto de un campo de texto, un texto, un botón, una opción de menú o el título de una ventana |  |
| [`mui_set_text_pen(obj, r, g, b)`](#mui_set_text_pen) | — | El color (RGB, 0-255 cada uno) del texto de un texto, una etiqueta o un botón; mui_set_text lo mantiene |  |
| [`mui_set_value(obj, value)`](#mui_set_value) | — | Cambia el valor (dispara mui_on_change como lo haría el usuario) |  |
| [`mui_set_visible(obj, visible)`](#mui_set_visible) | — | Enseña u oculta un objeto (la ventana se recoloca) |  |
| [`mui_signals()`](#mui_signals) | Int | Las señales de la máscara que despertaron al último mui_wait_event_signals |  |
| [`mui_slider(min, max, value)`](#mui_slider) | Int (dirección) | Un deslizador horizontal |  |
| [`mui_space()`](#mui_space) | Int (dirección) | Un espacio vacío que ocupa lo que sobra |  |
| [`mui_string(initial, maxlen)`](#mui_string) | Int (dirección) | Un campo de texto de hasta maxlen caracteres |  |
| [`mui_string_edit(obj, what)`](#mui_string_edit) | Bool | En un campo de texto, con lo marcado: 0 cortar, 1 copiar, 2 pegar, 3 marcarlo todo. False si no puede (MUI 3.8 no marca nada); para un menú del campo (Tachyon) |  |
| [`mui_string_pos(obj)`](#mui_string_pos) | Int | Dónde está el cursor de un campo de texto: 0 delante del primer carácter, su largo al final |  |
| [`mui_submenu_begin(title)`](#mui_submenu_begin) | Int (dirección) | Empieza un submenú en el menú que se está haciendo (un nivel): sus opciones van dentro hasta mui_submenu_end |  |
| [`mui_submenu_end()`](#mui_submenu_end) | — | Acaba el submenú |  |
| [`mui_text(text)`](#mui_text) | Int (dirección) | Un texto (con los códigos de texto de MUI) |  |
| [`mui_text_editor(lines)`](#mui_text_editor) | Int (dirección) | Un campo de texto de varias líneas (el Textinput de MUI), de ese número de líneas de alto (0: tan alto como deje la ventana), con su barra: Return empieza otra línea; mui_get_text y mui_set_text lo leen y lo cambian, mui_on_ack da el evento de mandarlo (Amiga+Return en su ventana). Sin la clase Textinput, un campo de una línea |  |
| [`mui_timer(ms, id)`](#mui_timer) | — | Dentro de ms milisegundos mui_wait_event da id, una vez (otra: llamarla otra vez; 0 la cancela) |  |
| [`mui_vgroup_begin()`](#mui_vgroup_begin) | Int (dirección) | Empieza un grupo vertical dentro del grupo abierto |  |
| [`mui_wait_event()`](#mui_wait_event) | Int | Espera el siguiente evento y da su número; -1 para salir |  |
| [`mui_wait_event_signals(mask)`](#mui_wait_event_signals) | Int | Como mui_wait_event, pero también da 0 cuando llega una de las señales de mask (sockets...); mui_signals dice cuál |  |
| [`mui_weight(obj, weight)`](#mui_weight) | — | La parte del espacio libre que se lleva un objeto (100 por defecto) |  |
| [`mui_width(obj)`](#mui_width) | Int | El ancho de un objeto en la pantalla en píxeles (0 antes de abrirse su ventana) |  |
| [`mui_window_activate(win)`](#mui_window_activate) | — | Hace activa una ventana, delante de las demás (si está cerrada, la abre) |  |
| [`mui_window_active(win)`](#mui_window_active) | Int | 1 si la ventana es la activa (varias ventanas de un .dashui comparten números de evento; dashweb D32) |  |
| [`mui_window_begin(title, id)`](#mui_window_begin) | Int (dirección) | Empieza una ventana (id 1-255: MUI recuerda su tamaño y su sitio; 0 ninguno) con un grupo raíz vertical |  |
| [`mui_window_close(win)`](#mui_window_close) | — | Cierra una ventana (sigue existiendo) |  |
| [`mui_window_dispose(window)`](#mui_window_dispose) | — | Cierra una ventana, la quita de la aplicación y la libera con todos sus objetos (y los menús contextuales hechos tras ella): para ventanas que se hacen una y otra vez (una vista previa). Nada con 0 o con una ventana que ya no está; sus objetos no se pueden usar después |  |
| [`mui_window_end()`](#mui_window_end) | — | Acaba la ventana empezada con mui_window_begin |  |
| [`mui_window_fullscreen(win)`](#mui_window_fullscreen) | — | La ventana ocupa toda la pantalla: sin bordes, barra de título ni gadgets, y activa (antes de mui_window_open) |  |
| [`mui_window_modal(win)`](#mui_window_modal) | — | Hace modal la ventana (antes de mui_window_open): mientras está abierta, las demás ventanas abiertas de la aplicación duermen (puntero de ocupado, no atienden). Se pueden anidar |  |
| [`mui_window_move(win, dx, dy)`](#mui_window_move) | — | Mueve una ventana abierta dx, dy píxeles (las ventanas de un .dashui se abren en el mismo sitio) |  |
| [`mui_window_open(win)`](#mui_window_open) | Int | Abre una ventana; false si no se pudo |  |
| [`mui_window_open_back(win)`](#mui_window_open_back) | Int | Abre una ventana sin hacerla la activa: el teclado se queda donde estaba; falso si no pudo abrirse |  |
| [`mui_window_own_screen(win)`](#mui_window_own_screen) | Bool | Pantalla completa en una pantalla propia, como la pública (antes de mui_window_open; false: en la pública) |  |
| [`mui_window_screen(win, name)`](#mui_window_screen) | Bool | La ventana se abre como una ventana normal en la pantalla pública con ese nombre (la de screen_clone_wb, o la de otro programa); antes de mui_window_open; falso si no existe esa pantalla |  |
| [`mui_window_size(win, width_pct, height_pct)`](#mui_window_size) | — | El tamaño de la ventana al abrirse, en tanto por ciento de la pantalla visible, centrada (antes de mui_window_open) |  |

<a id="mui_active_object"></a>

#### [`mui_active_object(win)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `win`: la ventana.

Devuelve el objeto de la ventana que tiene el teclado, como el campo de texto donde se está escribiendo, o 0 si no
hay ninguno. En un desplegable con texto (`mui_combo`) devuelve el desplegable. Sirve para que una opción de menú
haga algo en el campo activo, como pegar donde está el cursor (lo contaron Alex Agauser y Ferrán García, en
Tachyon).

Ver también: [`mui_set_active`](#mui_set_active), [`mui_string_pos`](#mui_string_pos), [`mui_window_active`](#mui_window_active).

<a id="mui_app_begin"></a>

#### [`mui_app_begin(title, base)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`: el nombre de la aplicación, el que enseña MUI en sus preferencias y en Exchange.
- `base`: el nombre de su puerto ARexx, en mayúsculas (`"MIPROG"`); el puerto es `base` más `.1`.

Abre la `muimaster.library` y crea la aplicación. Va antes de todo lo demás de MUI. Devuelve 0 si no hay MUI o la
CPU es un 68000: el programa tiene que avisar y acabar.

Ver también: [`mui_app_end`](#mui_app_end), [`mui_window_begin`](#mui_window_begin).

<a id="mui_app_end"></a>

#### [`mui_app_end()`](#mui_functions_table) · [índice](#indice)

Deshace la aplicación con todas sus ventanas y objetos y cierra MUI. Si el programa no la llama, se hace sola al
acabar. Después ningún objeto de MUI sirve.

Ver también: [`mui_app_begin`](#mui_app_begin).

<a id="mui_app_field_colors"></a>

#### [`mui_app_field_colors(r, g, b, active_r, active_g, active_b, cursor_r, cursor_g, cursor_b)`](#mui_functions_table) · [índice](#indice)

- `r`, `g`, `b`: el fondo de los campos sin el cursor (0 a 255).
- `active_r`, `active_g`, `active_b`: el fondo del campo con el cursor.
- `cursor_r`, `cursor_g`, `cursor_b`: el color del cursor.

Los colores de todos los campos de texto de la aplicación (`mui_string`, `mui_text_editor`, `mui_combo`) en las
ventanas que se abran después. El texto sigue negro: elige fondos claros, o grises en los que se lea.

Ver también: [`mui_set_background`](#mui_set_background).

<a id="mui_app_icon"></a>

#### [`mui_app_icon(path)`](#mui_functions_table) → `Bool` · [índice](#indice)

- `path`: la ruta del icono sin ".info", como `"PROGDIR:Programa"`.

El icono que deja en el Workbench la aplicación iconificada (si no, el de MUI: `ENV:Sys/def_MUI` o el suyo). Se lee
con icon.library y dura lo que la aplicación. `false` si no se puede leer (y queda el de antes), o mientras está
iconificada.

Ver también: [`mui_app_iconify`](#mui_app_iconify).

<a id="mui_app_iconified"></a>

#### [`mui_app_iconified()`](#mui_functions_table) → `Bool` · [índice](#indice)

`true` mientras la aplicación está iconificada: sus ventanas cerradas y su icono en el Workbench. Las ventanas siguen
contando como abiertas para MUI (vuelven al salir del icono).

Ver también: [`mui_app_iconify`](#mui_app_iconify).

<a id="mui_app_iconify"></a>

#### [`mui_app_iconify(on)`](#mui_functions_table) · [índice](#indice)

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

Ver también: [`mui_app_iconified`](#mui_app_iconified), [`mui_app_icon`](#mui_app_icon).

<a id="mui_app_rexx"></a>

#### [`mui_app_rexx(app, func)`](#mui_functions_table) · [índice](#indice)

- `app`: la aplicación (lo que devolvió `mui_app_begin`).
- `func`: una función `f(orden: String) -> String`.

Cada orden ARexx que llegue al puerto de la aplicación y que MUI no conteste solo (QUIT, SHOW, HIDE, INFO...)
llama a `func` con la línea entera. Lo que devuelve es el RESULT. Corre mientras `mui_wait_event` espera.

Ver también: [`mui_rexx_fail`](#mui_rexx_fail).

<a id="mui_balance"></a>

#### [`mui_balance()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Una barra entre dos objetos que el usuario arrastra para repartir el sitio entre ellos (una lista y un texto, por
ejemplo).

Ver también: [`mui_weight`](#mui_weight).

<a id="mui_button"></a>

#### [`mui_button(label)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `label`: el texto; una `_` delante de una letra la hace su tecla.

Un botón. Al pulsarlo, el evento de `mui_on_press`.

Ver también: [`mui_on_press`](#mui_on_press), [`mui_image_button`](#mui_image_button).

<a id="mui_canvas"></a>

#### [`mui_canvas(min_width, min_height)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `min_width`, `min_height`: el tamaño mínimo en píxeles; crece con la ventana.

Una zona donde el programa dibuja con los `gfx_*`. No se dibuja en ella cuando se quiere: MUI llama a la función de
`mui_canvas_on_draw` cada vez que hace falta (al abrir, al cambiar de tamaño, al destaparse) y cuando el programa
lo pide con `mui_canvas_redraw`. Para que responda al ratón y al teclado, `mui_canvas_on_input`.

Ver también: [`mui_canvas_on_draw`](#mui_canvas_on_draw), [`mui_canvas_redraw`](#mui_canvas_redraw), [`mui_canvas_on_input`](#mui_canvas_on_input).

<a id="mui_canvas_buffered"></a>

#### [`mui_canvas_buffered(canvas, on)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `on`: `true` lo enciende.

La zona se dibuja en una imagen aparte y se enseña de golpe al acabar la función: no se ve a medio dibujar. Las
coordenadas son las mismas. Gasta la memoria de una imagen del tamaño de la zona.

Ver también: [`mui_canvas_update_area`](#mui_canvas_update_area).

<a id="mui_canvas_button"></a>

#### [`mui_canvas_button(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve 1 si lo último fue un clic izquierdo, 2 si fue el derecho con un menú contextual y 0 si no fue un clic.

Ver también: [`mui_canvas_on_input`](#mui_canvas_on_input).

<a id="mui_canvas_char"></a>

#### [`mui_canvas_char(canvas)`](#mui_functions_table) → `String` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve el carácter de la última tecla, con Mayúsculas y el mapa de teclado puestos (`"A"`, `"ñ"`); `""` si la
tecla no da ninguno.

Ver también: [`mui_canvas_key`](#mui_canvas_key).

<a id="mui_canvas_drag"></a>

#### [`mui_canvas_drag(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve el último evento de arrastre: 1 moviéndose con el botón pulsado, 2 al soltarlo, 0 antes de ninguno.

Ver también: [`mui_canvas_on_drag`](#mui_canvas_on_drag).

<a id="mui_canvas_key"></a>

#### [`mui_canvas_key(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve el código en bruto de la última tecla pulsada sobre la zona, o -1 si lo último no fue una tecla.
`mui_canvas_char` da la letra.

Ver también: [`mui_canvas_char`](#mui_canvas_char), [`mui_canvas_qualifiers`](#mui_canvas_qualifiers).

<a id="mui_canvas_mouse_x"></a>

#### [`mui_canvas_mouse_x(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve la X del último clic, rueda o arrastre, contando desde el borde izquierdo de la zona.

Ver también: [`mui_canvas_mouse_y`](#mui_canvas_mouse_y), [`mui_canvas_pointer_x`](#mui_canvas_pointer_x).

<a id="mui_canvas_mouse_y"></a>

#### [`mui_canvas_mouse_y(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve la Y del último clic, rueda o arrastre, contando desde el borde de arriba de la zona.

Ver también: [`mui_canvas_mouse_x`](#mui_canvas_mouse_x).

<a id="mui_canvas_on_drag"></a>

#### [`mui_canvas_on_drag(canvas, id)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` mientras se arrastra (se pulsa en la zona y se mueve con el botón pulsado) y al
soltar. `mui_canvas_drag` dice cuál de los dos y `mui_canvas_mouse_x`, `_y` dónde, aunque sea fuera de la zona. Se
llama antes de abrir la ventana. Lo que llega mientras el programa está ocupado (dibujando entero al pulsar) se junta
en un evento, con el estado y la posición de ahora: si ya se soltó, uno solo de soltar.

Ver también: [`mui_canvas_drag`](#mui_canvas_drag).

<a id="mui_canvas_on_draw"></a>

#### [`mui_canvas_on_draw(canvas, func)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `func`: una función `f(x: Int, y: Int, ancho: Int, alto: Int)`.

La función que dibuja la zona. `x`, `y` es la esquina de la zona dentro de la ventana y `ancho`, `alto` su tamaño
ahora: se dibuja de `x` a `x + ancho - 1`. Lo que se salga queda recortado. Dentro, los `gfx_*` dibujan en la zona.

Ver también: [`mui_canvas`](#mui_canvas), [`mui_canvas_redraw`](#mui_canvas_redraw), [`mui_canvas_updating`](#mui_canvas_updating).

<a id="mui_canvas_on_input"></a>

#### [`mui_canvas_on_input(canvas, id)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` con un clic, la rueda del ratón o una tecla sobre la zona. Después,
`mui_canvas_button`, `mui_canvas_wheel` o `mui_canvas_key` dicen qué fue, y `mui_canvas_mouse_x`, `_y` dónde. Se
llama antes de abrir la ventana.

Ver también: [`mui_canvas_button`](#mui_canvas_button), [`mui_canvas_key`](#mui_canvas_key), [`mui_canvas_mouse_x`](#mui_canvas_mouse_x).

<a id="mui_canvas_on_move"></a>

#### [`mui_canvas_on_move(canvas, id)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando el puntero se mueve sobre la zona, o sale de ella, sin pulsar. Si llegan
varios movimientos mientras el programa está ocupado, cuentan como uno. Se llama antes de abrir la ventana.

Ver también: [`mui_canvas_pointer_x`](#mui_canvas_pointer_x), [`mui_canvas_pointer_inside`](#mui_canvas_pointer_inside).

<a id="mui_canvas_pointer_inside"></a>

#### [`mui_canvas_pointer_inside(canvas)`](#mui_functions_table) → `Bool` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve `true` si el puntero está ahora sobre la zona.

Ver también: [`mui_canvas_on_move`](#mui_canvas_on_move).

<a id="mui_canvas_pointer_x"></a>

#### [`mui_canvas_pointer_x(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve la X del puntero ahora mismo, desde el borde izquierdo de la zona, haya clic o no.

Ver también: [`mui_canvas_pointer_y`](#mui_canvas_pointer_y), [`mui_canvas_on_move`](#mui_canvas_on_move).

<a id="mui_canvas_pointer_y"></a>

#### [`mui_canvas_pointer_y(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve la Y del puntero ahora mismo, desde el borde de arriba de la zona.

Ver también: [`mui_canvas_pointer_x`](#mui_canvas_pointer_x).

<a id="mui_canvas_qualifiers"></a>

#### [`mui_canvas_qualifiers(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve las teclas que estaban pulsadas en la última tecla, clic o rueda, sumadas: 1 Mayúsculas, 2 Ctrl, 4 Alt,
8 Amiga. `q & 2` dice si había Ctrl.

Ver también: [`mui_canvas_key`](#mui_canvas_key).

<a id="mui_canvas_redraw"></a>

#### [`mui_canvas_redraw(canvas)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.

Pide a MUI que la borre y la vuelva a dibujar ya, llamando a su función. Se llama desde el programa principal,
nunca desde otra tarea.

Ver también: [`mui_canvas_update`](#mui_canvas_update), [`mui_canvas_on_draw`](#mui_canvas_on_draw).

<a id="mui_canvas_set_pointer"></a>

#### [`mui_canvas_set_pointer(canvas, shape)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `shape`: 0 normal, 1 texto (una I), 2 cambiar de tamaño a los lados, 3 arriba y abajo, 4 ocupado.

La forma del puntero cuando está sobre la zona. Cambia al momento si ya está encima y vuelve a la normal al salir.

Ver también: [`mui_canvas_pointer_inside`](#mui_canvas_pointer_inside).

<a id="mui_canvas_take_keys"></a>

#### [`mui_canvas_take_keys(canvas, on)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `on`: `true` lo enciende.

La zona recibe las teclas de la ventana aunque el puntero no esté encima, como un editor que escribe mientras su
ventana está activa. Una tecla con el puntero sobre otra zona que las recibe es de esa otra. Tampoco llegan mientras
otro objeto de la ventana está activo, como un campo de texto donde se escribe. Necesita `mui_canvas_on_input`.
Salió del editor de Forja, donde F5 y F10 solo llegaban con el puntero sobre el código (lo contó David Martínez).

Ver también: [`mui_canvas_key`](#mui_canvas_key), [`mui_canvas_take_tab`](#mui_canvas_take_tab).

<a id="mui_canvas_take_tab"></a>

#### [`mui_canvas_take_tab(canvas, on)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `on`: `true` lo enciende.

Con el puntero sobre la zona, Tab y Mayúsculas+Tab llegan a la zona como teclas (código 66) en vez de pasar al
siguiente objeto de la ventana. Necesita `mui_canvas_on_input`.

Ver también: [`mui_canvas_key`](#mui_canvas_key).

<a id="mui_canvas_update"></a>

#### [`mui_canvas_update(canvas)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.

Llama a la función de dibujo sin borrar la zona antes: dentro, `mui_canvas_updating()` es `true` y basta pintar lo
que cambió. Más rápido que `mui_canvas_redraw` para un cursor o un contador.

Ver también: [`mui_canvas_updating`](#mui_canvas_updating), [`mui_canvas_update_area`](#mui_canvas_update_area).

<a id="mui_canvas_update_area"></a>

#### [`mui_canvas_update_area(canvas, x, y, w, h)`](#mui_functions_table) · [índice](#indice)

- `canvas`: la zona de dibujo.
- `x`, `y`, `w`, `h`: la parte que se repinta, contando desde la esquina de la zona.

Como `mui_canvas_update`, pero el dibujo se recorta a esa parte. Con `mui_canvas_buffered`, solo esa parte pasa a
la ventana.

Ver también: [`mui_canvas_update`](#mui_canvas_update).

<a id="mui_canvas_updating"></a>

#### [`mui_canvas_updating()`](#mui_functions_table) → `Bool` · [índice](#indice)

Dentro de la función de dibujo, devuelve `true` si la llamó `mui_canvas_update` (lo de antes sigue en la zona) y
`false` si hay que dibujarla entera.

Ver también: [`mui_canvas_update`](#mui_canvas_update).

<a id="mui_canvas_wheel"></a>

#### [`mui_canvas_wheel(canvas)`](#mui_functions_table) → `Int` · [índice](#indice)

- `canvas`: la zona de dibujo.

Devuelve 1 si lo último fue la rueda del ratón hacia arriba, -1 hacia abajo y 0 si no fue la rueda.

Ver también: [`mui_canvas_on_input`](#mui_canvas_on_input).

<a id="mui_checkbox"></a>

#### [`mui_checkbox(checked)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `checked`: si empieza marcada.

Una casilla. `mui_get_value` da 1 marcada y 0 sin marcar; `mui_on_change` avisa al cambiar.

Ver también: [`mui_get_value`](#mui_get_value), [`mui_on_change`](#mui_on_change).

<a id="mui_columns_begin"></a>

#### [`mui_columns_begin(columns)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `columns`: cuántas columnas.

Empieza un grupo en rejilla: los objetos llenan las filas de izquierda a derecha. Con 2 columnas, una etiqueta y
su campo por fila, sale un formulario con todo alineado. Se acaba con `mui_group_end`.

Ver también: [`mui_label`](#mui_label), [`mui_group_end`](#mui_group_end).

<a id="mui_combo"></a>

#### [`mui_combo(text, options)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `text`: el texto con el que empieza.
- `options`: las líneas de la lista, separadas por `|`.

Un campo de texto con una lista que se despliega: se escribe o se elige una línea. `mui_get_text` lo lee,
`mui_list_add` y las demás `mui_list_*` cambian la lista, y `mui_on_ack` avisa con Return o al elegir.

Ver también: [`mui_string`](#mui_string), [`mui_on_ack`](#mui_on_ack), [`mui_list_add`](#mui_list_add).

<a id="mui_context_menu_begin"></a>

#### [`mui_context_menu_begin(title)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`: el título del menú.

Empieza un menú contextual, en cualquier sitio del programa; sus opciones como en un menú, hasta `mui_menu_end`.
Devuelve el menú, para `mui_set_context_menu`.

Ver también: [`mui_set_context_menu`](#mui_set_context_menu), [`mui_menu_item`](#mui_menu_item).

<a id="mui_cycle"></a>

#### [`mui_cycle(options)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `options`: las opciones separadas por `|`: `"Baja|Media|Alta"`.

Un gadget que pasa a la siguiente opción con cada clic. `mui_get_value` da la elegida, desde 0.

Ver también: [`mui_get_value`](#mui_get_value), [`mui_register_begin`](#mui_register_begin).

<a id="mui_frame_begin"></a>

#### [`mui_frame_begin(title, horizontal)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`: el título del marco; `""` = sin título.
- `horizontal`: `true` pone los objetos uno al lado de otro; `false`, uno debajo de otro.

Empieza un grupo con un marco alrededor. Se acaba con `mui_group_end`.

Ver también: [`mui_group_end`](#mui_group_end).

<a id="mui_gauge"></a>

#### [`mui_gauge(max)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `max`: el valor de la barra llena.

Una barra de progreso, vacía al principio. `mui_set_value(barra, n)` la llena hasta `n`.

Ver también: [`mui_set_value`](#mui_set_value).

<a id="mui_get_text"></a>

#### [`mui_get_text(obj)`](#mui_functions_table) → `String` · [índice](#indice)

- `obj`: un campo de texto, un texto, un botón o una ventana.

Devuelve su texto (en una ventana, el título).

Ver también: [`mui_set_text`](#mui_set_text), [`mui_get_value`](#mui_get_value).

<a id="mui_get_value"></a>

#### [`mui_get_value(obj)`](#mui_functions_table) → `Int` · [índice](#indice)

- `obj`: el objeto.

Devuelve su valor: casilla 1 o 0; la opción de un ciclo o la pestaña, desde 0; el nivel de un deslizador o de una
barra; la línea elegida de una lista (-1 ninguna); la marca de una opción de menú; la posición de una barra de
desplazamiento. 0 en un objeto sin valor.

Ver también: [`mui_set_value`](#mui_set_value), [`mui_get_text`](#mui_get_text).

<a id="mui_group_end"></a>

#### [`mui_group_end()`](#mui_functions_table) · [índice](#indice)

Acaba el último grupo abierto (de cualquier clase: `mui_vgroup_begin`, `mui_frame_begin`, `mui_register_begin`...).
Los siguientes objetos van otra vez en el grupo de fuera.

Ver también: [`mui_vgroup_begin`](#mui_vgroup_begin).

<a id="mui_height"></a>

#### [`mui_height(obj)`](#mui_functions_table) → `Int` · [índice](#indice)

- `obj`: el objeto.

Devuelve su alto en la pantalla en píxeles; 0 antes de abrirse su ventana.

Ver también: [`mui_width`](#mui_width).

<a id="mui_help"></a>

#### [`mui_help(obj, text)`](#mui_functions_table) · [índice](#indice)

- `obj`: el objeto.
- `text`: la ayuda.

Una burbuja con el texto, que sale cuando el puntero se para un momento sobre el objeto.

<a id="mui_hgroup_begin"></a>

#### [`mui_hgroup_begin()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Empieza un grupo que pone sus objetos uno al lado de otro. Se acaba con `mui_group_end`. Devuelve el grupo.

Ver también: [`mui_vgroup_begin`](#mui_vgroup_begin), [`mui_group_end`](#mui_group_end).

<a id="mui_image"></a>

#### [`mui_image(file)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `file`: el fichero de la imagen: ILBM siempre; PNG, JPEG o GIF si están sus datatypes.

Una imagen. `mui_set_text` cambia el fichero.

Ver también: [`mui_image_button`](#mui_image_button), [`image_load`](#image_load).

<a id="mui_image_button"></a>

#### [`mui_image_button(file)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `file`: el fichero de la imagen.

Un botón con una imagen, como los de una barra de herramientas. Responde a `mui_on_press` como un botón;
`mui_set_text` cambia la imagen.

Ver también: [`mui_image_toggle`](#mui_image_toggle), [`mui_on_press`](#mui_on_press).

<a id="mui_image_toggle"></a>

#### [`mui_image_toggle(file, group, selected)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `file`: el fichero de la imagen.
- `group`: 0 = suelto; mayor que 0 = pulsar uno suelta los demás del mismo grupo (como la alineación).
- `selected`: si empieza pulsado.

Un botón con imagen que se queda pulsado, como negrita o cursiva. `mui_get_value` da 1 o 0 y `mui_on_change`
avisa al cambiar; en un grupo, solo salta en el que se pulsa.

Ver también: [`mui_image_button`](#mui_image_button), [`mui_on_change`](#mui_on_change).

<a id="mui_label"></a>

#### [`mui_label(text)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `text`: el texto.

La etiqueta de una fila de un formulario: alineada a la derecha, para ir delante de su campo en un
`mui_columns_begin(2)`.

Ver también: [`mui_columns_begin`](#mui_columns_begin), [`mui_text`](#mui_text).

<a id="mui_list"></a>

#### [`mui_list()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Una lista de textos con su barra de desplazamiento. Su valor (`mui_get_value`) es la línea elegida, desde 0, o -1
si no hay ninguna; `mui_on_change` avisa al elegir y `mui_on_double` con un doble clic.

Ver también: [`mui_list_add`](#mui_list_add), [`mui_on_double`](#mui_on_double), [`mui_list_no_hbar`](#mui_list_no_hbar).

<a id="mui_list_add"></a>

#### [`mui_list_add(list, text)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista (o un `mui_combo`).
- `text`: la línea; la lista guarda su copia.

Añade la línea al final.

Ver también: [`mui_list_add_lines`](#mui_list_add_lines), [`mui_list_insert`](#mui_list_insert), [`mui_list_quiet`](#mui_list_quiet).

<a id="mui_list_add_lines"></a>

#### [`mui_list_add_lines(list, text)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista (o un `mui_combo`).
- `text`: las líneas, separadas por saltos de línea (`\n`; un `\r` delante también vale). Un salto al final no
  añade una línea vacía.

Añade todas al final de una vez: la lista se redibuja una sola vez, no una por línea. Para cientos de líneas (la
salida de una orden, un fichero), mucho más rápido que `mui_list_add` una a una: 300 líneas con la ventana abierta
en un A1200 emulado, 10,6 s una a una y 0,6 s así. Una lista que el programa dejó en silencio (`mui_list_quiet`)
sigue en silencio.

Ver también: [`mui_list_add`](#mui_list_add), [`mui_list_quiet`](#mui_list_quiet).

<a id="mui_list_clear"></a>

#### [`mui_list_clear(list)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista.

Quita todas las líneas.

Ver también: [`mui_list_remove`](#mui_list_remove).

<a id="mui_list_count"></a>

#### [`mui_list_count(list)`](#mui_functions_table) → `Int` · [índice](#indice)

- `list`: la lista.

Devuelve cuántas líneas tiene.

Ver también: [`mui_list_get`](#mui_list_get).

<a id="mui_list_get"></a>

#### [`mui_list_get(list, pos)`](#mui_functions_table) → `String` · [índice](#indice)

- `list`: la lista.
- `pos`: la línea, desde 0.

Devuelve su texto; `""` si no existe esa línea.

Ver también: [`mui_list_count`](#mui_list_count), [`mui_get_value`](#mui_get_value).

<a id="mui_list_insert"></a>

#### [`mui_list_insert(list, pos, text)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista.
- `pos`: dónde, desde 0; las de después bajan.
- `text`: la línea.

Ver también: [`mui_list_add`](#mui_list_add).

<a id="mui_list_no_hbar"></a>

#### [`mui_list_no_hbar()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Como `mui_list`, pero sin la barra horizontal que MUI 5 pone abajo cuando una línea no cabe a lo ancho. Se elige al
crear la lista: después MUI no deja cambiarlo. Los MUI anteriores no tienen esa barra. En Linux y Windows es igual que
`mui_list`.

Ver también: [`mui_list`](#mui_list).

<a id="mui_list_quiet"></a>

#### [`mui_list_quiet(list, quiet)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista.
- `quiet`: `true` deja de redibujarla; `false` la redibuja con todo lo nuevo.

Para añadir muchas líneas de golpe sin que se vea cada una.

Ver también: [`mui_list_add`](#mui_list_add), [`mui_list_add_lines`](#mui_list_add_lines).

<a id="mui_list_remove"></a>

#### [`mui_list_remove(list, pos)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista.
- `pos`: la línea que se quita, desde 0.

Ver también: [`mui_list_clear`](#mui_list_clear).

<a id="mui_list_stripes"></a>

#### [`mui_list_stripes(list, on)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista (o un `mui_combo`).
- `on`: `true` para filas de colores alternos, `false` para quitarlas.

Los dos colores son los que el usuario eligió en las preferencias de MUI. Con un MUI anterior al 5 no hace nada.

Ver también: [`mui_list`](#mui_list), [`mui_list_quiet`](#mui_list_quiet).

<a id="mui_menu_add"></a>

#### [`mui_menu_add(win, title)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `win`: la ventana, ya hecha (abierta o no).
- `title`: el título del menú.

Empieza un menú nuevo al final de la barra de menús de la ventana; sus opciones como en `mui_menu_begin`, hasta
`mui_menu_end`. Sirve para menús que aparecen con el programa en marcha (el menú de una extensión). Devuelve el menú,
para `mui_menu_extend` o `mui_menu_remove`.

Con la ventana abierta, MUI 4 y 5 cambian los menús sin más; MUI 3.8 hace los menús al abrir la ventana, y Dash la
cierra y la vuelve a abrir en `mui_menu_end`.

Ver también: [`mui_menu_extend`](#mui_menu_extend), [`mui_menu_remove`](#mui_menu_remove), [`mui_menu_item`](#mui_menu_item).

<a id="mui_menu_begin"></a>

#### [`mui_menu_begin(title)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`: el título del menú en la barra.

Empieza un menú de la ventana que se está describiendo (entre `mui_window_begin` y `mui_window_end`). Sus opciones
van hasta `mui_menu_end`.

Ver también: [`mui_menu_item`](#mui_menu_item), [`mui_menu_end`](#mui_menu_end).

<a id="mui_menu_check"></a>

#### [`mui_menu_check(title, key, id, checked)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`, `key`, `id`: como en `mui_menu_item`.
- `checked`: si empieza marcada.

Una opción con marca: elegirla cambia la marca y da `id`. `mui_get_value` y `mui_set_value` leen y ponen la marca.

Ver también: [`mui_menu_item`](#mui_menu_item), [`mui_menu_radio`](#mui_menu_radio).

<a id="mui_menu_end"></a>

#### [`mui_menu_end()`](#mui_functions_table) · [índice](#indice)

Acaba el menú abierto, o el menú contextual (también los de `mui_menu_add` y `mui_menu_extend`).

Ver también: [`mui_menu_begin`](#mui_menu_begin), [`mui_context_menu_begin`](#mui_context_menu_begin), [`mui_menu_add`](#mui_menu_add).

<a id="mui_menu_extend"></a>

#### [`mui_menu_extend(menu)`](#mui_functions_table) · [índice](#indice)

- `menu`: un menú (de `mui_menu_begin`, `mui_menu_add` o `mui_context_menu_begin`) o un submenú (de
  `mui_submenu_begin`).

Lo abre otra vez para añadir opciones al final, como al hacerlo, hasta `mui_menu_end`. También con la ventana abierta.
Dentro de un submenú no se puede empezar otro.

Ver también: [`mui_menu_add`](#mui_menu_add), [`mui_menu_remove`](#mui_menu_remove).

<a id="mui_menu_item"></a>

#### [`mui_menu_item(title, key, id)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`: el texto de la opción.
- `key`: la letra del atajo con Amiga (`"S"` = Amiga+S); `""` ninguna.
- `id`: el número de evento que da al elegirla.

Una opción del menú abierto. Devuelve la opción, para `mui_set_enabled` o `mui_set_text`.

Ver también: [`mui_menu_check`](#mui_menu_check), [`mui_menu_separator`](#mui_menu_separator).

<a id="mui_menu_radio"></a>

#### [`mui_menu_radio(title, key, id, checked)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`, `key`, `id`: como en `mui_menu_item`.
- `checked`: si empieza marcada.

Una opción de un grupo: las opciones seguidas, sin nada entre medias (ni una raya), son un grupo de hasta 16. Elegir
una la marca, desmarca las otras y da `id`. `mui_get_value` dice si está marcada; `mui_set_value(opcion, 1)` la marca
y desmarca las de su grupo. En el Amiga es la exclusión de Intuition (`MUIA_Menuitem_Exclude`); en DashOS, las
opciones de su menú.

Ver también: [`mui_menu_check`](#mui_menu_check), [`mui_menu_item`](#mui_menu_item).

<a id="mui_menu_remove"></a>

#### [`mui_menu_remove(obj)`](#mui_functions_table) · [índice](#indice)

- `obj`: una opción, un submenú o un menú entero.

Lo quita de su ventana (con sus opciones) y lo libera: su número deja de valer. También con la ventana abierta. Si
ya no está, no hace nada.

Ver también: [`mui_menu_add`](#mui_menu_add), [`mui_menu_extend`](#mui_menu_extend).

<a id="mui_menu_separator"></a>

#### [`mui_menu_separator()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Una raya entre opciones del menú. Devuelve la raya: `mui_menu_remove` la quita.

Ver también: [`mui_menu_item`](#mui_menu_item), [`mui_menu_remove`](#mui_menu_remove).

<a id="mui_on_ack"></a>

#### [`mui_on_ack(obj, id)`](#mui_functions_table) · [índice](#indice)

- `obj`: un campo de texto, un `mui_text_editor` o un `mui_combo`.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` al pulsar Return en el campo (Amiga+Return en el de varias líneas; en un combo,
también al elegir una línea).

Ver también: [`mui_on_change`](#mui_on_change), [`mui_string`](#mui_string).

<a id="mui_on_activate"></a>

#### [`mui_on_activate(win, id)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando la ventana pasa a ser la activa: un clic en ella, al abrirla o con
`mui_window_activate`. Sirve para poner al día lo que enseña cuando el usuario vuelve a ella, sin mirarlo con un
temporizador.

Ver también: [`mui_on_deactivate`](#mui_on_deactivate), [`mui_window_active`](#mui_window_active), [`mui_window_activate`](#mui_window_activate).

<a id="mui_on_change"></a>

#### [`mui_on_change(obj, id)`](#mui_functions_table) · [índice](#indice)

- `obj`: el objeto.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando cambia su valor o su texto: una casilla, un ciclo, un deslizador, la línea de
una lista, la pestaña, un campo de texto.

Ver también: [`mui_get_value`](#mui_get_value), [`mui_on_ack`](#mui_on_ack).

<a id="mui_on_close"></a>

#### [`mui_on_close(win, id)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` al pulsar el botón de cerrar de esa ventana; la ventana no se cierra sola. Sin
llamarla, cerrar la primera ventana devuelve -1 (salir) y las demás se cierran sin dar evento.

Ver también: [`mui_window_close`](#mui_window_close), [`mui_wait_event`](#mui_wait_event).

<a id="mui_on_deactivate"></a>

#### [`mui_on_deactivate(win, id)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando la ventana deja de ser la activa: con un clic en otra ventana o al cerrarla.
Cada cambio da un solo evento.

Ver también: [`mui_on_activate`](#mui_on_activate), [`mui_window_active`](#mui_window_active).

<a id="mui_on_double"></a>

#### [`mui_on_double(list, id)`](#mui_functions_table) · [índice](#indice)

- `list`: la lista.
- `id`: el número de evento.

`mui_wait_event` devuelve `id` con un doble clic en una línea; `mui_get_value` dice cuál.

Ver también: [`mui_list`](#mui_list).

<a id="mui_on_drop"></a>

#### [`mui_on_drop(obj, id)`](#mui_functions_table) · [índice](#indice)

- `obj`: el objeto, o una ventana (en cualquier sitio de ella).
- `id`: el número de evento.

`mui_wait_event` devuelve `id` cuando se sueltan iconos del Workbench sobre el objeto. `app_drop` da sus rutas.

Ver también: [`app_drop`](#app_drop).

<a id="mui_on_press"></a>

#### [`mui_on_press(obj, id)`](#mui_functions_table) · [índice](#indice)

- `obj`: un botón (o un botón con imagen).
- `id`: el número de evento, mayor que 0.

Desde ahora, al pulsar el botón `mui_wait_event` devuelve `id`.

Ver también: [`mui_wait_event`](#mui_wait_event), [`mui_press`](#mui_press).

<a id="mui_poll_event"></a>

#### [`mui_poll_event()`](#mui_functions_table) → `Int` · [índice](#indice)

Como `mui_wait_event` sin esperar: devuelve 0 si no hay evento. Para un bucle que hace otras cosas a la vez; si
solo espera, `mui_wait_event` o `mui_timer` gastan menos.

Ver también: [`mui_wait_event`](#mui_wait_event).

<a id="mui_post_event"></a>

#### [`mui_post_event(id)`](#mui_functions_table) · [índice](#indice)

- `id`: el número de evento, mayor que 0.

`mui_wait_event` devolverá `id` después de los eventos que ya esperaban (MUI los guarda en orden), sin esperar a
nada. Para avisarse de algo desde otra parte del programa (una orden ARexx que pide salir) sin gastar el único
`mui_timer`.

Ver también: [`mui_wait_event`](#mui_wait_event), [`mui_timer`](#mui_timer).

<a id="mui_press"></a>

#### [`mui_press(obj)`](#mui_functions_table) · [índice](#indice)

- `obj`: un botón.

Lanza su evento de `mui_on_press` como si se hubiera pulsado. Para atajos propios y para las pruebas.

Ver también: [`mui_on_press`](#mui_on_press).

<a id="mui_register_begin"></a>

#### [`mui_register_begin(titles)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `titles`: los títulos de las pestañas separados por `|`: `"General|Avanzado"`.

Empieza un grupo de pestañas: cada hijo directo (normalmente un grupo) es una página. `mui_get_value` dice la
página que se ve, desde 0, y `mui_set_value` cambia de página. Se acaba con `mui_group_end`.

Ver también: [`mui_group_end`](#mui_group_end), [`mui_on_change`](#mui_on_change).

<a id="mui_request"></a>

#### [`mui_request(window, title, text, buttons)`](#mui_functions_table) → `Int` · [índice](#indice)

- `window`: la ventana sobre la que sale; 0 = sobre la aplicación.
- `title`: el título.
- `text`: la pregunta; admite los códigos de texto de MUI.
- `buttons`: los botones separados por `|`, con `_` para su tecla: `"_Guardar|_Descartar|_Cancelar"`.

Pregunta y espera; mientras, las ventanas de la aplicación no responden. Devuelve el botón elegido: 1, 2...
desde la izquierda, y 0 el último (también con Esc).

Ver también: [`mui_request_text`](#mui_request_text), [`mui_window_begin`](#mui_window_begin).

<a id="mui_request_text"></a>

#### [`mui_request_text(window, title, text, initial, buttons)`](#mui_functions_table) → `String` · [índice](#indice)

- `window`: la ventana sobre la que sale; 0 = sobre la aplicación.
- `title`: el título.
- `text`: lo que se pide; admite los códigos de texto de MUI.
- `initial`: lo que trae el campo al abrirse.
- `buttons`: aceptar y cancelar, separados por `|`, con `_` para su tecla: `"_Renombrar|_Cancelar"`. Con `""`,
  `"_Ok|_Cancel"`.

Pide una línea de texto y espera; mientras, las demás ventanas de la aplicación no responden. Return en el campo
acepta como el primer botón; Esc y el botón de cerrar cancelan como el último. Devuelve lo escrito, o `""` si se
cancela (también si se acepta con el campo vacío).

Ver también: [`mui_request`](#mui_request), [`mui_string`](#mui_string).

<a id="mui_rexx_fail"></a>

#### [`mui_rexx_fail(rc)`](#mui_functions_table) · [índice](#indice)

- `rc`: el código: 5 aviso, 10 error, 20 fallo.

Dentro de la función de `mui_app_rexx`, hace que la orden acabe con ese RC. Con un RC no hay RESULT.

Ver también: [`mui_app_rexx`](#mui_app_rexx).

<a id="mui_scroll_begin"></a>

#### [`mui_scroll_begin()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Empieza una zona con barras de desplazamiento, para un contenido más grande que la ventana. Se acaba con
`mui_group_end`.

Ver también: [`mui_group_end`](#mui_group_end).

<a id="mui_scrollbar"></a>

#### [`mui_scrollbar(vertical)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `vertical`: `true` vertical, `false` horizontal.

Una barra de desplazamiento suelta, para ir junto a una zona de dibujo. `mui_set_range` dice cuánto mide el
documento; su valor (`mui_get_value`) es la primera línea que se ve, y `mui_on_change` avisa al moverla.

Ver también: [`mui_set_range`](#mui_set_range), [`mui_canvas`](#mui_canvas).

<a id="mui_set_active"></a>

#### [`mui_set_active(win, obj)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana.
- `obj`: un objeto de ella, normalmente un campo de texto.

Lo hace el objeto activo: el cursor va a ese campo y se puede escribir sin hacer clic. Con un desplegable con texto
(`mui_combo`), a su campo.

Ver también: [`mui_string`](#mui_string), [`mui_active_object`](#mui_active_object).

<a id="mui_set_background"></a>

#### [`mui_set_background(obj, r, g, b)`](#mui_functions_table) · [índice](#indice)

- `obj`: un grupo, un texto, una etiqueta, un botón, una lista o una ventana.
- `r`, `g`, `b`: el color, de 0 a 255.

Un fondo de ese color. Los objetos de dentro lo toman si no tienen el suyo.

Ver también: [`mui_set_text_pen`](#mui_set_text_pen).

<a id="mui_set_context_menu"></a>

#### [`mui_set_context_menu(object, menu)`](#mui_functions_table) · [índice](#indice)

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

Ver también: [`mui_context_menu_begin`](#mui_context_menu_begin).

<a id="mui_set_enabled"></a>

#### [`mui_set_enabled(obj, enabled)`](#mui_functions_table) · [índice](#indice)

- `obj`: un objeto, una opción de menú o un menú entero.
- `enabled`: `false` lo desactiva (en gris, no responde); `true` lo vuelve a activar.

Ver también: [`mui_set_visible`](#mui_set_visible).

<a id="mui_set_range"></a>

#### [`mui_set_range(scrollbar, total, visible)`](#mui_functions_table) · [índice](#indice)

- `scrollbar`: la barra.
- `total`: el tamaño del documento (líneas, píxeles...).
- `visible`: cuánto de él cabe a la vista.

El tamaño del tirador sale de los dos.

Ver también: [`mui_scrollbar`](#mui_scrollbar).

<a id="mui_set_string_pos"></a>

#### [`mui_set_string_pos(obj, pos)`](#mui_functions_table) · [índice](#indice)

- `obj`: un campo de texto o un desplegable con texto.
- `pos`: la posición, como en `mui_string_pos`. Un número mayor que el largo lo deja al final y uno negativo, al
  principio.

Pone el cursor ahí. `mui_set_text` lo deja al final del texto nuevo, así que para pegar en medio va después.

Ver también: [`mui_string_pos`](#mui_string_pos), [`mui_set_text`](#mui_set_text).

<a id="mui_set_text"></a>

#### [`mui_set_text(obj, text)`](#mui_functions_table) · [índice](#indice)

- `obj`: un campo de texto, un texto, un botón, una opción de menú, una imagen o una ventana.
- `text`: el texto nuevo (en una imagen, el fichero).

Cambia su texto; en una ventana, el título.

Ver también: [`mui_get_text`](#mui_get_text).

<a id="mui_set_text_pen"></a>

#### [`mui_set_text_pen(obj, r, g, b)`](#mui_functions_table) · [índice](#indice)

- `obj`: un texto, una etiqueta o un botón.
- `r`, `g`, `b`: el color, de 0 a 255.

El color de su texto; se mantiene tras un `mui_set_text`.

Ver también: [`mui_set_background`](#mui_set_background).

<a id="mui_set_value"></a>

#### [`mui_set_value(obj, value)`](#mui_functions_table) · [índice](#indice)

- `obj`: el objeto.
- `value`: el valor nuevo, como en `mui_get_value`.

Cambia el valor. Lanza el evento de `mui_on_change` como si lo hubiera hecho el usuario.

Ver también: [`mui_get_value`](#mui_get_value), [`mui_on_change`](#mui_on_change).

<a id="mui_set_visible"></a>

#### [`mui_set_visible(obj, visible)`](#mui_functions_table) · [índice](#indice)

- `obj`: el objeto o el grupo.
- `visible`: `false` lo oculta, `true` lo enseña.

La ventana se recoloca para dar o quitar su sitio.

Ver también: [`mui_set_enabled`](#mui_set_enabled).

<a id="mui_signals"></a>

#### [`mui_signals()`](#mui_functions_table) → `Int` · [índice](#indice)

Devuelve las señales de la máscara que despertaron al último `mui_wait_event_signals`: se mira con `&`.

Ver también: [`mui_wait_event_signals`](#mui_wait_event_signals).

<a id="mui_slider"></a>

#### [`mui_slider(min, max, value)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `min`, `max`: los extremos.
- `value`: el valor con el que empieza.

Un deslizador horizontal. `mui_get_value` da su valor; `mui_on_change` avisa mientras se mueve.

Ver también: [`mui_gauge`](#mui_gauge), [`mui_get_value`](#mui_get_value).

<a id="mui_space"></a>

#### [`mui_space()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Un espacio vacío que se estira y ocupa lo que sobra. Entre dos botones de un grupo horizontal, los separa a los
extremos.

Ver también: [`mui_weight`](#mui_weight).

<a id="mui_string"></a>

#### [`mui_string(initial, maxlen)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `initial`: el texto con el que empieza.
- `maxlen`: cuántas letras caben como mucho.

Un campo de texto de una línea. `mui_get_text` lo lee; `mui_on_ack` avisa al pulsar Return y `mui_on_change` con
cada cambio. Ctrl o Amiga con V pegan donde está el cursor; con MUI 3.8, que no lo hace, lo pone Dash, y además C
copia todo el texto y X lo corta (lo contaron Alex Agauser y Ferrán García).

Ver también: [`mui_get_text`](#mui_get_text), [`mui_on_ack`](#mui_on_ack), [`mui_text_editor`](#mui_text_editor).

<a id="mui_string_edit"></a>

#### [`mui_string_edit(obj, what)`](#mui_functions_table) → `Bool` · [índice](#indice)

- `obj`: un campo de texto o un desplegable con texto.
- `what`: 0 cortar, 1 copiar, 2 pegar, 3 marcarlo todo.

Hace en el campo lo mismo que sus teclas, con lo que el usuario tiene marcado: es para las opciones de un menú, como el de
`mui_set_context_menu`. Si el campo no era el activo, lo hace activo. Devuelve si se ha podido: `false` con MUI 3.8, que no
marca texto, con la ventana cerrada, con otro objeto o si no había nada que copiar o pegar. Con MUI 3.8 se puede copiar
el campo entero con `mui_get_text` y `clip_write_text`.

Sin nada marcado, copia o corta el texto entero.

En el Amiga, al volver ya está hecho. En Linux y Windows se hace en la siguiente espera de eventos, y devuelve `true` si el
campo lo va a recibir. En DashOS todavía da `false`.

Ver también: [`mui_set_context_menu`](#mui_set_context_menu), [`mui_string_pos`](#mui_string_pos), [`mui_get_text`](#mui_get_text), [`clip_write_text`](#clip_write_text).

<a id="mui_string_pos"></a>

#### [`mui_string_pos(obj)`](#mui_functions_table) → `Int` · [índice](#indice)

- `obj`: un campo de texto o un desplegable con texto.

Devuelve dónde está el cursor: 0 delante del primer carácter y el largo del texto si está al final. Con otro objeto
devuelve 0.

Ver también: [`mui_set_string_pos`](#mui_set_string_pos), [`mui_active_object`](#mui_active_object), [`mui_get_text`](#mui_get_text).

<a id="mui_submenu_begin"></a>

#### [`mui_submenu_begin(title)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`: el texto de la opción que abre el submenú.

Empieza un submenú dentro del menú abierto; sus opciones van hasta `mui_submenu_end`. Un solo nivel.

Ver también: [`mui_submenu_end`](#mui_submenu_end).

<a id="mui_submenu_end"></a>

#### [`mui_submenu_end()`](#mui_functions_table) · [índice](#indice)

Acaba el submenú.

Ver también: [`mui_submenu_begin`](#mui_submenu_begin).

<a id="mui_text"></a>

#### [`mui_text(text)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `text`: el texto. Admite los códigos de MUI: `"\33c"` centrado, `"\33r"` a la derecha, `"\33b"` negrita.

Un texto que no se edita. `mui_set_text` lo cambia.

Ver también: [`mui_label`](#mui_label), [`mui_set_text`](#mui_set_text).

<a id="mui_text_editor"></a>

#### [`mui_text_editor(lines)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `lines`: cuántas líneas de alto; `0` = tan alto como deje la ventana, que crece con ella.

Un campo de texto de varias líneas, con su barra. Return empieza otra línea. `mui_get_text` y `mui_set_text` lo
leen y lo cambian entero; `mui_on_ack` avisa con Amiga+Return. Sin la clase Textinput (un MUI 3.8 sin más), es un
campo de una línea, como `mui_string`: se lee y se cambia igual y `mui_on_ack` avisa con Return.

Ver también: [`mui_string`](#mui_string).

<a id="mui_timer"></a>

#### [`mui_timer(ms, id)`](#mui_functions_table) · [índice](#indice)

- `ms`: dentro de cuántos milisegundos; 0 anula el que hubiera.
- `id`: el número de evento.

`mui_wait_event` devolverá `id` una vez pasado ese tiempo. Para que se repita, se vuelve a llamar al recibirlo.

Ver también: [`mui_wait_event`](#mui_wait_event), [`mui_post_event`](#mui_post_event).

<a id="mui_vgroup_begin"></a>

#### [`mui_vgroup_begin()`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

Empieza un grupo que pone sus objetos uno debajo de otro, dentro del grupo abierto. Se acaba con `mui_group_end`.
Devuelve el grupo, para `mui_set_visible`, `mui_weight` o `mui_set_background`.

Ver también: [`mui_hgroup_begin`](#mui_hgroup_begin), [`mui_group_end`](#mui_group_end).

<a id="mui_wait_event"></a>

#### [`mui_wait_event()`](#mui_functions_table) → `Int` · [índice](#indice)

Espera, sin gastar CPU, hasta el siguiente evento y devuelve su número; -1 para salir (el botón de cerrar de la
primera ventana sin `mui_on_close`, la orden ARexx QUIT, Exchange). Va en el bucle principal:
`while ev != -1`.

Ver también: [`mui_poll_event`](#mui_poll_event), [`mui_wait_event_signals`](#mui_wait_event_signals), [`mui_timer`](#mui_timer).

<a id="mui_wait_event_signals"></a>

#### [`mui_wait_event_signals(mask)`](#mui_functions_table) → `Int` · [índice](#indice)

- `mask`: las señales que también despiertan: `net_signal()` (red), `task_signal()` (tareas),
  `file_notify_signal()` (ficheros vigilados), sumadas con `|`.

Como `mui_wait_event`, pero devuelve 0 cuando llega una de esas señales; `mui_signals()` dice cuáles.

Ver también: [`mui_signals`](#mui_signals), [`mui_wait_event`](#mui_wait_event).

<a id="mui_weight"></a>

#### [`mui_weight(obj, weight)`](#mui_functions_table) · [índice](#indice)

- `obj`: el objeto.
- `weight`: su peso; 100 por defecto.

Qué parte del espacio libre se lleva el objeto frente a sus vecinos: con 200 crece el doble que uno de 100.

Ver también: [`mui_space`](#mui_space), [`mui_balance`](#mui_balance).

<a id="mui_width"></a>

#### [`mui_width(obj)`](#mui_functions_table) → `Int` · [índice](#indice)

- `obj`: el objeto.

Devuelve su ancho en la pantalla en píxeles; 0 antes de abrirse su ventana.

Ver también: [`mui_height`](#mui_height).

<a id="mui_window_activate"></a>

#### [`mui_window_activate(win)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana.

La pone delante y la hace la activa. Si está cerrada, la abre.

Ver también: [`mui_window_active`](#mui_window_active).

<a id="mui_window_active"></a>

#### [`mui_window_active(win)`](#mui_functions_table) → `Int` · [índice](#indice)

- `win`: la ventana.

Devuelve 1 si es la ventana activa, si no 0. Sirve cuando varias ventanas de un `.dashui` dan el mismo número de
evento.

Ver también: [`mui_window_activate`](#mui_window_activate).

<a id="mui_window_begin"></a>

#### [`mui_window_begin(title, id)`](#mui_functions_table) → `Int (dirección)` · [índice](#indice)

- `title`: el título.
- `id`: de 1 a 255 para que MUI recuerde su tamaño y su sitio de una vez a otra (cada ventana el suyo); 0 =
  ninguno.

Empieza a describir una ventana con un grupo vertical dentro: lo que se cree hasta `mui_window_end` va en ella.
Devuelve la ventana, para `mui_window_open` y las demás.

Ver también: [`mui_window_end`](#mui_window_end), [`mui_window_open`](#mui_window_open).

<a id="mui_window_close"></a>

#### [`mui_window_close(win)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana.

La cierra. Sigue existiendo con todos sus objetos y valores: `mui_window_open` la vuelve a abrir igual.

Ver también: [`mui_window_open`](#mui_window_open), [`mui_window_dispose`](#mui_window_dispose).

<a id="mui_window_dispose"></a>

#### [`mui_window_dispose(window)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana.

La cierra, la quita de la aplicación y la libera con todos sus objetos, que ya no se pueden usar. Para ventanas que
se hacen una y otra vez, como una vista previa. Con 0 o una ventana que ya no está, no hace nada.

Ver también: [`mui_window_close`](#mui_window_close).

<a id="mui_window_end"></a>

#### [`mui_window_end()`](#mui_functions_table) · [índice](#indice)

Acaba la ventana empezada con `mui_window_begin` y la añade a la aplicación. Los grupos abiertos dentro tienen que
estar cerrados con su `mui_group_end`. La ventana no se ve hasta `mui_window_open`.

Ver también: [`mui_window_begin`](#mui_window_begin).

<a id="mui_window_fullscreen"></a>

#### [`mui_window_fullscreen(win)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana, antes de abrirla.

Ocupa toda la pantalla, sin bordes, barra de título ni gadgets, y se abre activa.

Ver también: [`mui_window_own_screen`](#mui_window_own_screen).

<a id="mui_window_modal"></a>

#### [`mui_window_modal(win)`](#mui_functions_table) · [índice](#indice)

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

Ver también: [`mui_window_open`](#mui_window_open), [`mui_window_close`](#mui_window_close).

<a id="mui_window_move"></a>

#### [`mui_window_move(win, dx, dy)`](#mui_functions_table) · [índice](#indice)

- `win`: una ventana abierta.
- `dx`, `dy`: cuántos píxeles se mueve.

Desplaza la ventana. Las de un `.dashui` se abren todas en el mismo sitio: así no quedan una encima de otra.

Ver también: [`mui_window_size`](#mui_window_size).

<a id="mui_window_open"></a>

#### [`mui_window_open(win)`](#mui_functions_table) → `Int` · [índice](#indice)

- `win`: la ventana.

La abre y la hace la activa. Devuelve 0 si no pudo: no cabe en la pantalla o falta memoria.

Ver también: [`mui_window_close`](#mui_window_close), [`mui_window_open_back`](#mui_window_open_back).

<a id="mui_window_open_back"></a>

#### [`mui_window_open_back(win)`](#mui_functions_table) → `Int` · [índice](#indice)

- `win`: la ventana.

La abre sin hacerla la activa: el teclado se queda donde estaba. Devuelve 0 si no pudo.

Ver también: [`mui_window_open`](#mui_window_open).

<a id="mui_window_own_screen"></a>

#### [`mui_window_own_screen(win)`](#mui_functions_table) → `Bool` · [índice](#indice)

- `win`: la ventana, antes de abrirla.

La ventana ocupa toda una pantalla propia, igual que la pública. Devuelve `false` si no pudo; entonces se abre en
la pública.

Ver también: [`mui_window_fullscreen`](#mui_window_fullscreen).

<a id="mui_window_screen"></a>

#### [`mui_window_screen(win, name)`](#mui_functions_table) → `Bool` · [índice](#indice)

- `win`: la ventana, antes de abrirla.
- `name`: el nombre de una pantalla pública: la de `screen_clone_wb` u otra.

La ventana se abre, normal, en esa pantalla. Devuelve `false` si esa pantalla no existe.

Ver también: [`screen_clone_wb`](#screen_clone_wb), [`mui_window_own_screen`](#mui_window_own_screen).

<a id="mui_window_size"></a>

#### [`mui_window_size(win, width_pct, height_pct)`](#mui_functions_table) · [índice](#indice)

- `win`: la ventana, antes de abrirla.
- `width_pct`, `height_pct`: su tamaño en tanto por ciento de la pantalla visible.

La ventana se abre de ese tamaño y centrada. Si tiene un `id`, lo que MUI recuerde manda las veces siguientes.

Ver también: [`mui_window_fullscreen`](#mui_window_fullscreen), [`mui_window_begin`](#mui_window_begin).

[Volver al índice](#indice)

<a id="reaction_functions"></a>

### ReAction

Ventanas con las clases ReAction de AmigaOS 3.2 (`window.class`, `layout.gadget` y los gadgets): se colocan solas,
como las de MUI, y vienen con el sistema. En AmigaOS 3.1 no están: para un programa que vaya en todos, MUI o los
gadgets por número.

**El flujo:**

1. `ra_window_create(título, ancho, alto)`: una ventana, hasta 4; pasa a ser la actual (`ra_window_use` elige otra).
2. Los gadgets, en orden, dentro de grupos (`ra_layout_hgroup_begin`, `ra_layout_vgroup_begin` y
   `ra_layout_group_end`). Cada `ra_add_*` recibe primero un número de gadget que elige el programa (0 a 63).
3. Los menús, si hacen falta (`ra_menu_*`), antes de abrir.
4. `ra_window_open()` y el bucle: `ra_wait_event()` devuelve el número del gadget usado, `RA_EVENT_CLOSE()` (-1)
   si se cerró la ventana o `RA_EVENT_MENU()` si se eligió un menú (`ra_menu_id` dice cuál).
5. `ra_window_close()`.

Los valores se leen y cambian por el número del gadget: `ra_get_value`, `ra_set_value`, `ra_get_string`...

**Ejemplo** (`tests/test_doc_reaction.dash`, que también es un test: se prueba con los demás):

```dash
# ReAction (AmigaOS 3.2): una ventana que se coloca sola, con un formulario y botones, y su bucle.

const NOMBRE = 0
const SONIDO = 1
const ACEPTAR = 2
const CANCELAR = 3

Main
    v = ra_window_create("Ajustes", 260, 120)
    if v == 0
        Print "hace falta AmigaOS 3.2"
        return
    end
    Print "ventana #{v}"
    ra_add_string(NOMBRE, "Amiga", 40)
    ra_add_checkbox(SONIDO, "Sonido", true)
    ra_layout_hgroup_begin()
        ra_add_button(ACEPTAR, "_Aceptar")
        ra_add_space()
        ra_add_button(CANCELAR, "_Cancelar")
    ra_layout_group_end()
    ra_window_open()

    ev = ra_handle_events()                        # para la prueba: sin esperar a nadie
    while ev != RA_EVENT_NONE() and ev != RA_EVENT_CLOSE() and ev != ACEPTAR and ev != CANCELAR
        ev = ra_handle_events()
    end
    Print "nombre: " + ra_get_string(NOMBRE) + ", sonido: #{ra_get_value(SONIDO)}"
    ra_window_close()
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="reaction_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`ra_add_button(id, label)`](#ra_add_button) | Int | Añade un botón al layout |  |
| [`ra_add_checkbox(id, label, checked)`](#ra_add_checkbox) | Int | Añade una casilla |  |
| [`ra_add_chooser(id)`](#ra_add_chooser) | Int | Añade una lista desplegable (chooser) |  |
| [`ra_add_clicktab(id, titles)`](#ra_add_clicktab) | Int | Añade pestañas, títulos separados por \| (valor: la pestaña, desde 0) |  |
| [`ra_add_drawing_area(id, min_width, min_height)`](#ra_add_drawing_area) | Int | Añade un gadget Space para dibujar a mano |  |
| [`ra_add_fuelgauge(id, max)`](#ra_add_fuelgauge) | Int | Añade una barra de progreso de 0 a max (valor: el nivel) |  |
| [`ra_add_getfile(id, title)`](#ra_add_getfile) | Int | Añade un botón que abre un diálogo de ficheros; ra_get_string(id) da el fichero elegido |  |
| [`ra_add_integer(id, initial, min, max)`](#ra_add_integer) | Int | Añade un campo de números |  |
| [`ra_add_label(text)`](#ra_add_label) | Int | Añade una etiqueta de texto |  |
| [`ra_add_listbrowser(id)`](#ra_add_listbrowser) | Int | Añade una lista de líneas de texto (valor: la línea elegida, -1 ninguna) |  |
| [`ra_add_palette(id, depth, initial_color)`](#ra_add_palette) | Int | Añade un gadget de paleta de colores |  |
| [`ra_add_radio(id, options)`](#ra_add_radio) | Int | Añade botones de radio, opciones separadas por \| (valor: la opción) |  |
| [`ra_add_scroller(id, min, max, visible, initial)`](#ra_add_scroller) | Int | Añade una barra de desplazamiento horizontal |  |
| [`ra_add_scroller_vert(id, min, max, visible, initial)`](#ra_add_scroller_vert) | Int | Añade una barra de desplazamiento vertical |  |
| [`ra_add_slider(id, min, max, initial)`](#ra_add_slider) | Int | Añade un deslizador horizontal |  |
| [`ra_add_space()`](#ra_add_space) | — | Añade un separador horizontal |  |
| [`ra_add_string(id, initial, maxchars)`](#ra_add_string) | Int | Añade un campo de texto |  |
| [`ra_add_vspace()`](#ra_add_vspace) | — | Añade un separador vertical |  |
| [`ra_calc_drawing_area(toolbar_h, timeline_h, left_w, right_w)`](#ra_calc_drawing_area) | Int | Calcula la zona de dibujo con las medidas de la ventana (si no hay otra forma) |  |
| [`ra_canvas_enable()`](#ra_canvas_enable) | — | Activa el dibujo del lienzo (cuando todo esté preparado) |  |
| [`ra_canvas_height()`](#ra_canvas_height) | Int | El alto del lienzo, desde su función de dibujo |  |
| [`ra_canvas_left()`](#ra_canvas_left) | Int | La izquierda del lienzo, desde su función de dibujo |  |
| [`ra_canvas_top()`](#ra_canvas_top) | Int | La parte de arriba del lienzo, desde su función de dibujo |  |
| [`ra_canvas_width()`](#ra_canvas_width) | Int | El ancho del lienzo, desde su función de dibujo |  |
| [`ra_chooser_add_item(id, label)`](#ra_chooser_add_item) | Int | Añade una opción a la lista desplegable |  |
| [`ra_disable_gadget(id)`](#ra_disable_gadget) | — | Desactiva un gadget |  |
| [`ra_drawing_height()`](#ra_drawing_height) | Int | El alto de la zona de dibujo |  |
| [`ra_drawing_left()`](#ra_drawing_left) | Int | La izquierda de la zona de dibujo |  |
| [`ra_drawing_top()`](#ra_drawing_top) | Int | La parte de arriba de la zona de dibujo |  |
| [`ra_drawing_width()`](#ra_drawing_width) | Int | El ancho de la zona de dibujo |  |
| [`ra_enable_gadget(id)`](#ra_enable_gadget) | — | Activa un gadget |  |
| [`RA_EVENT_CLOSE()`](#RA_EVENT_CLOSE) | Int | El código del evento de cerrar la ventana (-1) |  |
| [`RA_EVENT_MENU()`](#RA_EVENT_MENU) | Int | Evento: se eligió una opción de menú (ra_menu_id) |  |
| [`RA_EVENT_NONE()`](#RA_EVENT_NONE) | Int | El código de ningún evento (-3) |  |
| [`ra_event_window()`](#ra_event_window) | Int | La ventana del último evento (su número de ra_window_create) |  |
| [`ra_gadget_exists(id)`](#ra_gadget_exists) | Int | Mira si existe un gadget |  |
| [`ra_get_chooser_selected(id)`](#ra_get_chooser_selected) | Int | La opción elegida de la lista desplegable |  |
| [`ra_get_drawing_bounds(id)`](#ra_get_drawing_bounds) | Int | Mira dónde está el gadget Space (después de abrir la ventana) |  |
| [`ra_get_inner_height()`](#ra_get_inner_height) | Int | El alto interior de la ventana |  |
| [`ra_get_inner_left()`](#ra_get_inner_left) | Int | El borde izquierdo interior de la ventana |  |
| [`ra_get_inner_top()`](#ra_get_inner_top) | Int | El borde de arriba interior de la ventana |  |
| [`ra_get_inner_width()`](#ra_get_inner_width) | Int | El ancho interior de la ventana |  |
| [`ra_get_palette_color(id)`](#ra_get_palette_color) | Int | El color elegido en la paleta |  |
| [`ra_get_rastport()`](#ra_get_rastport) | Int (dirección) | El RastPort para dibujar a mano (también pone _dash_rp) |  |
| [`ra_get_scroller(id)`](#ra_get_scroller) | Int | La posición de una barra de desplazamiento |  |
| [`ra_get_string(id)`](#ra_get_string) | String | El texto de un campo de texto |  |
| [`ra_get_value(id)`](#ra_get_value) | Int | El valor de un gadget (casilla 1/0, deslizador, número, paleta, selector, barra de desplazamiento) |  |
| [`ra_handle_events()`](#ra_handle_events) | Int | Atiende los eventos de la ventana (sin esperar): el número del gadget, o -1 si se cerró |  |
| [`ra_init_canvas_render()`](#ra_init_canvas_render) | — | Pone render_canvas() como la función de dibujo del lienzo |  |
| [`ra_layout_group_end()`](#ra_layout_group_end) | Int | Acaba un grupo del layout |  |
| [`ra_layout_group_end_weighted()`](#ra_layout_group_end_weighted) | Int | Acaba un grupo con peso |  |
| [`ra_layout_hgroup_begin()`](#ra_layout_hgroup_begin) | Int | Empieza un grupo horizontal del layout |  |
| [`ra_layout_hgroup_weighted(weight)`](#ra_layout_hgroup_weighted) | Int | Empieza un grupo horizontal con un peso (lo que ocupa respecto a los demás) |  |
| [`ra_layout_vgroup_begin()`](#ra_layout_vgroup_begin) | Int | Empieza un grupo vertical del layout |  |
| [`ra_layout_vgroup_weighted(weight)`](#ra_layout_vgroup_weighted) | Int | Empieza un grupo vertical con un peso |  |
| [`ra_listbrowser_add(id, text)`](#ra_listbrowser_add) | Int | Añade una línea al final de una lista |  |
| [`ra_listbrowser_add_lines(id, text)`](#ra_listbrowser_add_lines) | Int | Añade al final cada línea de text (separadas por saltos de línea), todas de una vez: mucho más rápido que ra_listbrowser_add una a una. Devuelve cuántas añadió |  |
| [`ra_listbrowser_clear(id)`](#ra_listbrowser_clear) | — | Quita todas las líneas de una lista |  |
| [`ra_listbrowser_count(id)`](#ra_listbrowser_count) | Int | Cuántas líneas tiene una lista |  |
| [`ra_menu_id()`](#ra_menu_id) | Int | El número de la opción de menú del último RA_EVENT_MENU() |  |
| [`ra_menu_item(label, key, id)`](#ra_menu_item) | — | Añade una opción de menú: key = la letra de Amiga+tecla ("" ninguna); eventos: RA_EVENT_MENU() y ra_menu_id() |  |
| [`ra_menu_separator()`](#ra_menu_separator) | — | Añade una raya de separación al menú |  |
| [`ra_menu_title(label)`](#ra_menu_title) | — | Añade un menú a la ventana ReAction (antes de ra_window_open) |  |
| [`ra_refresh_canvas(id)`](#ra_refresh_canvas) | — | Pide que se redibuje el lienzo del gadget Space (llama a su función de dibujo) |  |
| [`ra_refresh_layout()`](#ra_refresh_layout) | — | Rehace el layout de la ventana después de añadir gadgets |  |
| [`ra_set_chooser_selected(id, index)`](#ra_set_chooser_selected) | — | Elige una opción de la lista desplegable |  |
| [`ra_set_palette_color(id, color)`](#ra_set_palette_color) | — | Elige un color de la paleta |  |
| [`ra_set_scroller(id, pos)`](#ra_set_scroller) | — | Cambia la posición de una barra de desplazamiento |  |
| [`ra_set_string(id, text)`](#ra_set_string) | — | Cambia el texto de un campo de texto |  |
| [`ra_set_text(id, text)`](#ra_set_text) | — | Cambia el texto de un botón o una etiqueta |  |
| [`ra_set_value(id, value)`](#ra_set_value) | — | Cambia el valor de un gadget (los mismos que ra_get_value) |  |
| [`ra_wait_event()`](#ra_wait_event) | Int | Espera y atiende los eventos de la ventana: el número del gadget, o -1 si se cerró |  |
| [`ra_window_close()`](#ra_window_close) | — | Cierra la ventana ReAction actual y libera sus gadgets (otra abierta pasa a ser la actual) |  |
| [`ra_window_create(title, width, height)`](#ra_window_create) | Int | Crea una ventana ReAction con un layout; pasa a ser la actual. Su número (1-4), 0 si no se pudo |  |
| [`ra_window_height()`](#ra_window_height) | Int | El alto de la ventana |  |
| [`ra_window_is_open()`](#ra_window_is_open) | Int | Mira si la ventana está abierta |  |
| [`ra_window_open()`](#ra_window_open) | Int | Abre la ventana ReAction |  |
| [`ra_window_sigmask()`](#ra_window_sigmask) | Int | La máscara de señal de la ventana, para Wait() |  |
| [`ra_window_use(window)`](#ra_window_use) | — | La ventana con la que trabajan las siguientes llamadas ra_* (el número que dio ra_window_create; hasta 4 ventanas) |  |
| [`ra_window_width()`](#ra_window_width) | Int | El ancho de la ventana |  |

<a id="ra_add_button"></a>

#### [`ra_add_button(id, label)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `label`: el texto.

Un botón.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_wait_event`](#ra_wait_event), [`ra_set_text`](#ra_set_text).

<a id="ra_add_checkbox"></a>

#### [`ra_add_checkbox(id, label, checked)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `label`: el texto.
- `checked`: si empieza marcada.

Una casilla; `ra_get_value` da 1 o 0.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_value`](#ra_get_value).

<a id="ra_add_chooser"></a>

#### [`ra_add_chooser(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Una lista desplegable vacía; las opciones, con `ra_chooser_add_item`.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_chooser_add_item`](#ra_chooser_add_item).

<a id="ra_add_clicktab"></a>

#### [`ra_add_clicktab(id, titles)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `titles`: separados por `|`.

Pestañas; su valor es la pestaña, desde 0.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_value`](#ra_get_value).

<a id="ra_add_drawing_area"></a>

#### [`ra_add_drawing_area(id, min_width, min_height)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `min_width`, `min_height`: el tamaño mínimo.

Una zona (gadget Space) para dibujar a mano; crece con la ventana.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_init_canvas_render`](#ra_init_canvas_render), [`ra_get_drawing_bounds`](#ra_get_drawing_bounds).

<a id="ra_add_fuelgauge"></a>

#### [`ra_add_fuelgauge(id, max)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `max`: el valor de la barra llena.

Una barra de progreso; `ra_set_value` la llena.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_set_value`](#ra_set_value).

<a id="ra_add_getfile"></a>

#### [`ra_add_getfile(id, title)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `title`: el título de la petición.

Un botón que abre la petición de ficheros; `ra_get_string(id)` da el elegido.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_string`](#ra_get_string).

<a id="ra_add_integer"></a>

#### [`ra_add_integer(id, initial, min, max)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `initial`: el número con el que empieza.
- `min`, `max`: los límites.

Un campo de números con flechas.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_value`](#ra_get_value).

<a id="ra_add_label"></a>

#### [`ra_add_label(text)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `text`: el texto.

Una etiqueta fija: no tiene número y no se puede cambiar. Devuelve 1, o 0 si no pudo.

<a id="ra_add_listbrowser"></a>

#### [`ra_add_listbrowser(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Una lista de líneas; su valor es la línea elegida, -1 ninguna.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_listbrowser_add`](#ra_listbrowser_add).

<a id="ra_add_palette"></a>

#### [`ra_add_palette(id, depth, initial_color)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `depth`: cuántos colores: 2 elevado a `depth`.
- `initial_color`: el elegido al empezar.

Un gadget de paleta.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_palette_color`](#ra_get_palette_color).

<a id="ra_add_radio"></a>

#### [`ra_add_radio(id, options)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `options`: separadas por `|`.

Botones de radio; su valor es la opción, desde 0.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_value`](#ra_get_value).

<a id="ra_add_scroller"></a>

#### [`ra_add_scroller(id, min, max, visible, initial)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `min`, `max`: el documento.
- `visible`: cuánto se ve.
- `initial`: la posición.

Una barra de desplazamiento horizontal.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_scroller`](#ra_get_scroller), [`ra_add_scroller_vert`](#ra_add_scroller_vert).

<a id="ra_add_scroller_vert"></a>

#### [`ra_add_scroller_vert(id, min, max, visible, initial)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `min`, `max`, `visible`, `initial`: como en `ra_add_scroller`.

Una barra de desplazamiento vertical.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_add_scroller`](#ra_add_scroller).

<a id="ra_add_slider"></a>

#### [`ra_add_slider(id, min, max, initial)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `min`, `max`: los extremos.
- `initial`: el valor con el que empieza.

Un deslizador horizontal.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_value`](#ra_get_value).

<a id="ra_add_space"></a>

#### [`ra_add_space()`](#reaction_functions_table) · [índice](#indice)

Un espacio que se estira entre gadgets de un grupo horizontal.

Ver también: [`ra_add_vspace`](#ra_add_vspace).

<a id="ra_add_string"></a>

#### [`ra_add_string(id, initial, maxchars)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `initial`: el texto con el que empieza.
- `maxchars`: cuántas letras caben.

Un campo de texto.
Lo añade al grupo abierto de la ventana actual. Devuelve 1, o 0 si no pudo.

Ver también: [`ra_get_string`](#ra_get_string), [`ra_set_string`](#ra_set_string).

<a id="ra_add_vspace"></a>

#### [`ra_add_vspace()`](#reaction_functions_table) · [índice](#indice)

Un espacio que se estira entre gadgets de un grupo vertical.

Ver también: [`ra_add_space`](#ra_add_space).

<a id="ra_calc_drawing_area"></a>

#### [`ra_calc_drawing_area(toolbar_h, timeline_h, left_w, right_w)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `toolbar_h`, `timeline_h`: lo que ocupan arriba y abajo.
- `left_w`, `right_w`: lo que ocupan a los lados.

Calcula la zona de dibujo restando eso al interior de la ventana, cuando no se puede preguntar al gadget.

Ver también: [`ra_get_drawing_bounds`](#ra_get_drawing_bounds).

<a id="ra_canvas_enable"></a>

#### [`ra_canvas_enable()`](#reaction_functions_table) · [índice](#indice)

Activa el dibujo del lienzo, cuando todo lo que usa `render_canvas()` está preparado.

Ver también: [`ra_init_canvas_render`](#ra_init_canvas_render).

<a id="ra_canvas_height"></a>

#### [`ra_canvas_height()`](#reaction_functions_table) → `Int` · [índice](#indice)

Dentro de la función de dibujo del lienzo, devuelve su alto.

Ver también: [`ra_canvas_width`](#ra_canvas_width).

<a id="ra_canvas_left"></a>

#### [`ra_canvas_left()`](#reaction_functions_table) → `Int` · [índice](#indice)

Dentro de la función de dibujo del lienzo, devuelve la izquierda del lienzo.

Ver también: [`ra_canvas_top`](#ra_canvas_top).

<a id="ra_canvas_top"></a>

#### [`ra_canvas_top()`](#reaction_functions_table) → `Int` · [índice](#indice)

Dentro de la función de dibujo del lienzo, devuelve su parte de arriba.

Ver también: [`ra_canvas_left`](#ra_canvas_left).

<a id="ra_canvas_width"></a>

#### [`ra_canvas_width()`](#reaction_functions_table) → `Int` · [índice](#indice)

Dentro de la función de dibujo del lienzo, devuelve su ancho.

Ver también: [`ra_canvas_height`](#ra_canvas_height).

<a id="ra_chooser_add_item"></a>

#### [`ra_chooser_add_item(id, label)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `label`: la opción.

La añade al final de la lista desplegable.

Ver también: [`ra_get_chooser_selected`](#ra_get_chooser_selected).

<a id="ra_disable_gadget"></a>

#### [`ra_disable_gadget(id)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Lo desactiva: en gris, sin responder.

Ver también: [`ra_enable_gadget`](#ra_enable_gadget).

<a id="ra_drawing_height"></a>

#### [`ra_drawing_height()`](#reaction_functions_table) → `Int` · [índice](#indice)

Tras `ra_get_drawing_bounds`, devuelve su alto.

Ver también: [`ra_drawing_width`](#ra_drawing_width).

<a id="ra_drawing_left"></a>

#### [`ra_drawing_left()`](#reaction_functions_table) → `Int` · [índice](#indice)

Tras `ra_get_drawing_bounds`, devuelve la izquierda de la zona de dibujo.

Ver también: [`ra_drawing_top`](#ra_drawing_top).

<a id="ra_drawing_top"></a>

#### [`ra_drawing_top()`](#reaction_functions_table) → `Int` · [índice](#indice)

Tras `ra_get_drawing_bounds`, devuelve su parte de arriba.

Ver también: [`ra_drawing_left`](#ra_drawing_left).

<a id="ra_drawing_width"></a>

#### [`ra_drawing_width()`](#reaction_functions_table) → `Int` · [índice](#indice)

Tras `ra_get_drawing_bounds`, devuelve su ancho.

Ver también: [`ra_drawing_height`](#ra_drawing_height).

<a id="ra_enable_gadget"></a>

#### [`ra_enable_gadget(id)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Vuelve a dejar usarlo.

Ver también: [`ra_disable_gadget`](#ra_disable_gadget).

<a id="RA_EVENT_CLOSE"></a>

#### [`RA_EVENT_CLOSE()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve el código del evento de cerrar la ventana: -1.

Ver también: [`ra_wait_event`](#ra_wait_event).

<a id="RA_EVENT_MENU"></a>

#### [`RA_EVENT_MENU()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve el código del evento de menú; `ra_menu_id` dice qué opción.

Ver también: [`ra_menu_id`](#ra_menu_id).

<a id="RA_EVENT_NONE"></a>

#### [`RA_EVENT_NONE()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve el código de ningún evento: -3 (un gadget puede tener el número 0).

Ver también: [`ra_handle_events`](#ra_handle_events).

<a id="ra_event_window"></a>

#### [`ra_event_window()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve de qué ventana vino el último evento: su número de `ra_window_create`.

Ver también: [`ra_window_use`](#ra_window_use).

<a id="ra_gadget_exists"></a>

#### [`ra_gadget_exists(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Devuelve 1 si hay un gadget con ese número en la ventana actual.

<a id="ra_get_chooser_selected"></a>

#### [`ra_get_chooser_selected(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Devuelve la opción elegida, desde 0.

Ver también: [`ra_set_chooser_selected`](#ra_set_chooser_selected).

<a id="ra_get_drawing_bounds"></a>

#### [`ra_get_drawing_bounds(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Mira dónde quedó la zona de dibujo, después de abrir la ventana; `ra_drawing_*` lo dan.

Ver también: [`ra_drawing_left`](#ra_drawing_left).

<a id="ra_get_inner_height"></a>

#### [`ra_get_inner_height()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve el alto del interior de la ventana.

Ver también: [`ra_get_inner_width`](#ra_get_inner_width).

<a id="ra_get_inner_left"></a>

#### [`ra_get_inner_left()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve dónde empieza por la izquierda el interior de la ventana.

Ver también: [`ra_get_inner_top`](#ra_get_inner_top).

<a id="ra_get_inner_top"></a>

#### [`ra_get_inner_top()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve dónde empieza por arriba el interior de la ventana.

Ver también: [`ra_get_inner_left`](#ra_get_inner_left).

<a id="ra_get_inner_width"></a>

#### [`ra_get_inner_width()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve el ancho del interior de la ventana.

Ver también: [`ra_get_inner_height`](#ra_get_inner_height).

<a id="ra_get_palette_color"></a>

#### [`ra_get_palette_color(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Devuelve el color elegido.

Ver también: [`ra_set_palette_color`](#ra_set_palette_color).

<a id="ra_get_rastport"></a>

#### [`ra_get_rastport()`](#reaction_functions_table) → `Int (dirección)` · [índice](#indice)

Devuelve el RastPort de la ventana actual y lo hace el destino de los `gfx_*`.

Ver también: [`ra_get_inner_left`](#ra_get_inner_left).

<a id="ra_get_scroller"></a>

#### [`ra_get_scroller(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Devuelve su posición.

Ver también: [`ra_set_scroller`](#ra_set_scroller).

<a id="ra_get_string"></a>

#### [`ra_get_string(id)`](#reaction_functions_table) → `String` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Devuelve el texto de un campo de texto, o el fichero de un `ra_add_getfile`.

Ver también: [`ra_set_string`](#ra_set_string).

<a id="ra_get_value"></a>

#### [`ra_get_value(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Devuelve su valor: casilla 1 o 0, deslizador, número, paleta, selector, barra, lista, radio, pestaña o progreso.

Ver también: [`ra_set_value`](#ra_set_value).

<a id="ra_handle_events"></a>

#### [`ra_handle_events()`](#reaction_functions_table) → `Int` · [índice](#indice)

Atiende los eventos pendientes sin esperar. Devuelve el número del gadget usado, `RA_EVENT_CLOSE()` si se cerró o `RA_EVENT_NONE()` si no hay nada.

Ver también: [`ra_wait_event`](#ra_wait_event).

<a id="ra_init_canvas_render"></a>

#### [`ra_init_canvas_render()`](#reaction_functions_table) · [índice](#indice)

Hace que la zona de dibujo se pinte con una función del programa llamada `render_canvas()`, que dibuja con los
`gfx_*`: ReAction la llama cuando hace falta. Dentro, `ra_canvas_*` dicen dónde está el lienzo.

Ver también: [`ra_canvas_enable`](#ra_canvas_enable), [`ra_refresh_canvas`](#ra_refresh_canvas).

<a id="ra_layout_group_end"></a>

#### [`ra_layout_group_end()`](#reaction_functions_table) → `Int` · [índice](#indice)

Acaba el último grupo abierto.

Ver también: [`ra_layout_hgroup_begin`](#ra_layout_hgroup_begin).

<a id="ra_layout_group_end_weighted"></a>

#### [`ra_layout_group_end_weighted()`](#reaction_functions_table) → `Int` · [índice](#indice)

Acaba un grupo con peso.

Ver también: [`ra_layout_hgroup_weighted`](#ra_layout_hgroup_weighted).

<a id="ra_layout_hgroup_begin"></a>

#### [`ra_layout_hgroup_begin()`](#reaction_functions_table) → `Int` · [índice](#indice)

Empieza un grupo que pone sus gadgets uno al lado de otro, dentro del grupo abierto. Se acaba con `ra_layout_group_end`.

Ver también: [`ra_layout_vgroup_begin`](#ra_layout_vgroup_begin), [`ra_layout_group_end`](#ra_layout_group_end).

<a id="ra_layout_hgroup_weighted"></a>

#### [`ra_layout_hgroup_weighted(weight)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `weight`: cuánto espacio se lleva frente a sus vecinos.

Como `ra_layout_hgroup_begin`, con peso; se acaba con `ra_layout_group_end_weighted`.

Ver también: [`ra_layout_group_end_weighted`](#ra_layout_group_end_weighted).

<a id="ra_layout_vgroup_begin"></a>

#### [`ra_layout_vgroup_begin()`](#reaction_functions_table) → `Int` · [índice](#indice)

Empieza un grupo que pone sus gadgets uno debajo de otro. Se acaba con `ra_layout_group_end`.

Ver también: [`ra_layout_group_end`](#ra_layout_group_end).

<a id="ra_layout_vgroup_weighted"></a>

#### [`ra_layout_vgroup_weighted(weight)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `weight`: su peso.

Como `ra_layout_vgroup_begin`, con peso.

Ver también: [`ra_layout_group_end_weighted`](#ra_layout_group_end_weighted).

<a id="ra_listbrowser_add"></a>

#### [`ra_listbrowser_add(id, text)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `text`: la línea.

La añade al final.

Ver también: [`ra_listbrowser_clear`](#ra_listbrowser_clear).

<a id="ra_listbrowser_add_lines"></a>

#### [`ra_listbrowser_add_lines(id, text)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `text`: las líneas, separadas por saltos de línea.

Las añade al final todas de una vez: mucho más rápido que `ra_listbrowser_add` una a una. Devuelve cuántas añadió.

Ver también: [`ra_listbrowser_add`](#ra_listbrowser_add).

<a id="ra_listbrowser_clear"></a>

#### [`ra_listbrowser_clear(id)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Quita todas las líneas.

Ver también: [`ra_listbrowser_add`](#ra_listbrowser_add).

<a id="ra_listbrowser_count"></a>

#### [`ra_listbrowser_count(id)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Devuelve cuántas líneas tiene.

Ver también: [`ra_listbrowser_add`](#ra_listbrowser_add).

<a id="ra_menu_id"></a>

#### [`ra_menu_id()`](#reaction_functions_table) → `Int` · [índice](#indice)

Tras un `RA_EVENT_MENU()`, devuelve el número de la opción elegida.

Ver también: [`RA_EVENT_MENU`](#RA_EVENT_MENU).

<a id="ra_menu_item"></a>

#### [`ra_menu_item(label, key, id)`](#reaction_functions_table) · [índice](#indice)

- `label`: el texto.
- `key`: la letra con Amiga; `""` ninguna.
- `id`: su número.

Añade una opción al último menú.

Ver también: [`ra_menu_id`](#ra_menu_id), [`RA_EVENT_MENU`](#RA_EVENT_MENU).

<a id="ra_menu_separator"></a>

#### [`ra_menu_separator()`](#reaction_functions_table) · [índice](#indice)

Añade una raya entre opciones.

Ver también: [`ra_menu_item`](#ra_menu_item).

<a id="ra_menu_title"></a>

#### [`ra_menu_title(label)`](#reaction_functions_table) · [índice](#indice)

- `label`: el título.

Empieza un menú de la ventana actual, antes de `ra_window_open`.

Ver también: [`ra_menu_item`](#ra_menu_item).

<a id="ra_refresh_canvas"></a>

#### [`ra_refresh_canvas(id)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).

Pide que el lienzo se dibuje otra vez (llama a `render_canvas()`).

Ver también: [`ra_init_canvas_render`](#ra_init_canvas_render).

<a id="ra_refresh_layout"></a>

#### [`ra_refresh_layout()`](#reaction_functions_table) · [índice](#indice)

Rehace la colocación de la ventana después de añadir o cambiar gadgets con ella abierta.

<a id="ra_set_chooser_selected"></a>

#### [`ra_set_chooser_selected(id, index)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `index`: la opción, desde 0.

Ver también: [`ra_get_chooser_selected`](#ra_get_chooser_selected).

<a id="ra_set_palette_color"></a>

#### [`ra_set_palette_color(id, color)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `color`: el color.

Ver también: [`ra_get_palette_color`](#ra_get_palette_color).

<a id="ra_set_scroller"></a>

#### [`ra_set_scroller(id, pos)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `pos`: la posición nueva.

Ver también: [`ra_get_scroller`](#ra_get_scroller).

<a id="ra_set_string"></a>

#### [`ra_set_string(id, text)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `text`: el texto nuevo del campo.

Ver también: [`ra_get_string`](#ra_get_string).

<a id="ra_set_text"></a>

#### [`ra_set_text(id, text)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `text`: el texto nuevo de un botón.

Ver también: [`ra_add_button`](#ra_add_button).

<a id="ra_set_value"></a>

#### [`ra_set_value(id, value)`](#reaction_functions_table) · [índice](#indice)

- `id`: el número del gadget, que elige el programa (de 0 a 63).
- `value`: el valor nuevo, como en `ra_get_value`.

Ver también: [`ra_get_value`](#ra_get_value).

<a id="ra_wait_event"></a>

#### [`ra_wait_event()`](#reaction_functions_table) → `Int` · [índice](#indice)

Espera, sin gastar CPU, y devuelve el número del gadget usado, `RA_EVENT_CLOSE()` si se cerró la ventana o `RA_EVENT_MENU()` si se eligió un menú.

Ver también: [`ra_handle_events`](#ra_handle_events), [`ra_menu_id`](#ra_menu_id).

<a id="ra_window_close"></a>

#### [`ra_window_close()`](#reaction_functions_table) · [índice](#indice)

Cierra la ventana actual y libera sus gadgets; si queda otra abierta, pasa a ser la actual.

Ver también: [`ra_window_open`](#ra_window_open).

<a id="ra_window_create"></a>

#### [`ra_window_create(title, width, height)`](#reaction_functions_table) → `Int` · [índice](#indice)

- `title`: el título.
- `width`, `height`: el tamaño inicial.

Crea una ventana ReAction con su layout (vertical) y la hace la actual. Devuelve su número (1 a 4), o 0 si no pudo
(falta `window.class`: no es AmigaOS 3.2).

Ver también: [`ra_window_open`](#ra_window_open), [`ra_window_use`](#ra_window_use).

<a id="ra_window_height"></a>

#### [`ra_window_height()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve el alto de la ventana actual.

Ver también: [`ra_window_width`](#ra_window_width).

<a id="ra_window_is_open"></a>

#### [`ra_window_is_open()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve 1 si la ventana actual está abierta.

Ver también: [`ra_window_open`](#ra_window_open).

<a id="ra_window_open"></a>

#### [`ra_window_open()`](#reaction_functions_table) → `Int` · [índice](#indice)

Abre la ventana actual, con los gadgets y menús añadidos. Devuelve 0 si no pudo.

Ver también: [`ra_wait_event`](#ra_wait_event).

<a id="ra_window_sigmask"></a>

#### [`ra_window_sigmask()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve la señal de la ventana, para esperar a la vez otras cosas con código propio.

Ver también: [`ra_handle_events`](#ra_handle_events).

<a id="ra_window_use"></a>

#### [`ra_window_use(window)`](#reaction_functions_table) · [índice](#indice)

- `window`: el número de `ra_window_create`.

Las siguientes llamadas `ra_*` trabajan con esa ventana.

Ver también: [`ra_event_window`](#ra_event_window).

<a id="ra_window_width"></a>

#### [`ra_window_width()`](#reaction_functions_table) → `Int` · [índice](#indice)

Devuelve el ancho de la ventana actual.

Ver también: [`ra_window_height`](#ra_window_height).

[Volver al índice](#indice)

<a id="asl_functions"></a>

### Requesters ASL

La petición de ficheros del sistema en dos pasos: `file_open_dialog` o `file_save_dialog` la enseñan, y después
`file_get_path`, `file_get_name` y `file_fullpath` dicen qué se eligió. En un paso, `dialog_file` (grupo Intuition)
devuelve ya la ruta entera. La petición recuerda el último cajón.

<a id="asl_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`file_fullpath()`](#file_fullpath) | String | La ruta entera (cajón + fichero) del último diálogo |  |
| [`file_get_name()`](#file_get_name) | String | El nombre de fichero elegido en el último diálogo |  |
| [`file_get_path()`](#file_get_path) | String | El cajón elegido en el último diálogo |  |
| [`file_open_dialog(title, pattern)`](#file_open_dialog) | Bool | Enseña el diálogo de abrir fichero; true si se eligió uno |  |
| [`file_save_dialog(title, pattern)`](#file_save_dialog) | Bool | Enseña el diálogo de guardar fichero; true si se eligió uno |  |

<a id="file_fullpath"></a>

#### [`file_fullpath()`](#asl_functions_table) → `String` · [índice](#indice)

Devuelve la ruta entera de la última petición aceptada: el cajón y el nombre, con su `/` si hace falta.

Ver también: [`file_open_dialog`](#file_open_dialog), [`dialog_file`](#dialog_file).

<a id="file_get_name"></a>

#### [`file_get_name()`](#asl_functions_table) → `String` · [índice](#indice)

Devuelve el nombre del fichero elegido en la última petición que se aceptó, sin el cajón.

Ver también: [`file_get_path`](#file_get_path), [`file_fullpath`](#file_fullpath).

<a id="file_get_path"></a>

#### [`file_get_path()`](#asl_functions_table) → `String` · [índice](#indice)

Devuelve el cajón elegido en la última petición que se aceptó: `"Work:Imágenes"`.

Ver también: [`file_get_name`](#file_get_name), [`file_fullpath`](#file_fullpath).

<a id="file_open_dialog"></a>

#### [`file_open_dialog(title, pattern)`](#asl_functions_table) → `Bool` · [índice](#indice)

- `title`: el título de la petición.
- `pattern`: qué ficheros se ven, con comodines de AmigaDOS (`"#?.iff"`).

Enseña la petición de abrir y espera. Devuelve `true` si se eligió un fichero: `file_fullpath()` da su ruta.

Ver también: [`file_fullpath`](#file_fullpath), [`file_save_dialog`](#file_save_dialog), [`dialog_file`](#dialog_file).

<a id="file_save_dialog"></a>

#### [`file_save_dialog(title, pattern)`](#asl_functions_table) → `Bool` · [índice](#indice)

- `title`, `pattern`: como en `file_open_dialog`.

Enseña la petición de guardar, donde se puede escribir un nombre nuevo, y espera. Devuelve `true` si se eligió uno.

Ver también: [`file_open_dialog`](#file_open_dialog), [`file_fullpath`](#file_fullpath).

[Volver al índice](#indice)

<a id="otherwin_functions"></a>

### Ventanas de otros programas (pruebas)

Encontrar la ventana de otro programa por su título, ponerla delante, saber dónde están sus gadgets y leer los
colores de la pantalla. Con los `input_*`, para manejar otro programa como lo haría el usuario.

<a id="otherwin_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`cx_send(name, command)`](#cx_send) | Int | Una orden a una commodity por su nombre, como hace Exchange (15 desactivar, 17 activar, 19 enseñar, 21 ocultar, 23 quitar...): 0 hecho, -1 no hay esa commodity, -2 no tiene puerto, -99 no hay commodities.library |  |
| [`gadget_index(win, text)`](#gadget_index) | Int | El sitio (desde 0, también los gadgets de la propia ventana) del gadget cuyo texto es text en una ventana de window_find; -1 si no hay. Los botones de GadTools no guardan su texto: se cuentan desde uno de al lado |  |
| [`gadget_selected(win, n)`](#gadget_selected) | Bool | True si el gadget del sitio n (una casilla) está marcado |  |
| [`gadget_x(win, n)`](#gadget_x) | Int | La x del centro del gadget del sitio n de una ventana de window_find, desde su esquina (como cuenta input_click); -1 si no hay |  |
| [`gadget_y(win, n)`](#gadget_y) | Int | La y del centro de ese gadget, como gadget_x |  |
| [`screen_pen_rgb(n)`](#screen_pen_rgb) | Int | El color del lápiz n de la pantalla del Workbench como 0xRRGGBB: 0 detalle, 1 bloque, 2 texto, 3 brillo, 4 sombra, 5 relleno (la barra de título activa), 6 texto del relleno, 7 fondo, 8 texto resaltado, 9 detalle de la barra, 10 bloque de la barra, 11 borde de la barra; -1 si no lo tiene |  |
| [`screen_pixel(x, y)`](#screen_pixel) | Int | El color del píxel (x, y) de la pantalla de delante; -1 fuera de ella |  |
| [`screen_pixel_rgb(x, y)`](#screen_pixel_rgb) | Int | El color del píxel (x, y) de la pantalla de delante como 0xRRGGBB, la pinte quien la pinte; -1 fuera de ella. Lo que hay detrás de una ventana antes de abrirla |  |
| [`screen_save_png(filename)`](#screen_save_png) | Bool | Guarda la pantalla de delante, tal como se ve, en un fichero PNG (también la de una tarjeta gráfica): false sin memoria o si no se puede escribir el fichero |  |
| [`window_find(title)`](#window_find) | Int | La ventana de otro programa (o la del propio) cuyo título empieza por title, en cualquier pantalla: un número para window_found_* y gadget_*, 0 si no hay (no vale cuando se cierra) |  |
| [`window_found_activate(win)`](#window_found_activate) | — | Una ventana de window_find delante, con su pantalla, y activa (los input_* van a la ventana activa) |  |
| [`window_found_box(win, what)`](#window_found_box) | Int | De una ventana de window_find: 0 izquierda, 1 arriba (en su pantalla), 2 ancho, 3 alto, 4 borde izquierdo, 5 borde de arriba |  |

<a id="cx_send"></a>

#### [`cx_send(name, command)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `name`: el nombre de la commodity.
- `command`: como Exchange: 15 desactivar, 17 activar, 19 enseñar, 21 ocultar, 23 quitar.

Devuelve 0 si se hizo, -1 si no hay esa commodity, -2 si no tiene puerto, -99 sin `commodities.library`.

<a id="gadget_index"></a>

#### [`gadget_index(win, text)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `win`: la ventana de `window_find`.
- `text`: el texto del gadget.

Devuelve su sitio en la ventana, desde 0, o -1. Los botones de GadTools no guardan su texto: se busca uno de al lado
que sí lo tenga y se cuenta desde él.

Ver también: [`gadget_x`](#gadget_x), [`gadget_selected`](#gadget_selected).

<a id="gadget_selected"></a>

#### [`gadget_selected(win, n)`](#otherwin_functions_table) → `Bool` · [índice](#indice)

- `win`: la ventana de `window_find`.
- `n`: el sitio del gadget.

Devuelve `true` si está marcado (una casilla).

Ver también: [`gadget_index`](#gadget_index).

<a id="gadget_x"></a>

#### [`gadget_x(win, n)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `win`: la ventana de `window_find`.
- `n`: el sitio del gadget.

Devuelve la x de su centro, desde la esquina de la ventana, como la quiere `input_click`; -1 si no hay.

Ver también: [`gadget_y`](#gadget_y), [`input_click`](#input_click).

<a id="gadget_y"></a>

#### [`gadget_y(win, n)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `win`: la ventana de `window_find`.
- `n`: el sitio del gadget.

Devuelve la y de su centro, como `gadget_x`.

Ver también: [`gadget_x`](#gadget_x).

<a id="screen_pen_rgb"></a>

#### [`screen_pen_rgb(n)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `n`: el lápiz del Workbench: 0 detalle, 1 bloque, 2 texto, 3 brillo, 4 sombra, 5 relleno (la barra de título
  activa), 6 texto del relleno, 7 fondo, 8 texto resaltado, 9 a 11 los de la barra.

Devuelve su color como `0xRRGGBB`, o -1 si no hay ese lápiz. Para que un programa se vea como el Workbench.

Ver también: [`color_pen`](#color_pen).

<a id="screen_pixel"></a>

#### [`screen_pixel(x, y)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: el punto.

Devuelve el número de color de ese píxel de la pantalla de delante; -1 fuera de ella.

Ver también: [`screen_pixel_rgb`](#screen_pixel_rgb).

<a id="screen_pixel_rgb"></a>

#### [`screen_pixel_rgb(x, y)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `x`, `y`: el punto.

Devuelve el color de ese píxel de la pantalla de delante como `0xRRGGBB`, lo pinte quien lo pinte; -1 fuera de ella.

Ver también: [`screen_pixel`](#screen_pixel).

<a id="screen_save_png"></a>

#### [`screen_save_png(filename)`](#otherwin_functions_table) → `Bool` · [índice](#indice)

- `filename`: el fichero, por ejemplo `"RAM:captura.png"`.

Guarda la pantalla de delante tal como se ve, ventanas incluidas, en una imagen PNG en color real. Vale para una
pantalla con paleta y para la de una tarjeta gráfica. Mientras lee los píxeles, Intuition espera; después comprime
la imagen y la escribe. Necesita memoria para la imagen entera dos veces: unos 5 MB para 1024x768. Devuelve `false`
sin memoria o si no se puede escribir el fichero. Una pantalla HAM no sale con sus colores.

Ver también: [`screen_pixel_rgb`](#screen_pixel_rgb), [`bitmap_save`](#bitmap_save).

<a id="window_find"></a>

#### [`window_find(title)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `title`: el principio del título.

Busca, en todas las pantallas, la ventana cuyo título empieza así (del propio programa u otro). Devuelve un número
para `window_found_*` y `gadget_*`, o 0. Deja de valer si esa ventana se cierra.

Ver también: [`window_found_activate`](#window_found_activate), [`gadget_index`](#gadget_index).

<a id="window_found_activate"></a>

#### [`window_found_activate(win)`](#otherwin_functions_table) · [índice](#indice)

- `win`: la ventana de `window_find`.

La pone delante, con su pantalla, y la hace activa: los `input_*` van a ella.

Ver también: [`window_find`](#window_find).

<a id="window_found_box"></a>

#### [`window_found_box(win, what)`](#otherwin_functions_table) → `Int` · [índice](#indice)

- `win`: la ventana de `window_find`.
- `what`: 0 izquierda, 1 arriba (en su pantalla), 2 ancho, 3 alto, 4 borde izquierdo, 5 borde de arriba.

Ver también: [`window_find`](#window_find).

[Volver al índice](#indice)

<a id="tema_numeros"></a>

## Números

<a id="double_functions"></a>

### Double y texto

Pasar un `Double` (64 bits) a texto con los decimales que se quieran, y un texto a `Double`, sin perder cifras.

<a id="double_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`str_from_double(d, decimals)`](#str_from_double) | String | Un Double con tantos decimales (0: ninguno), su decimal más corto redondeado alejándose del cero (2.675 con 2 da 2.68); decimales < 0: el más corto que se lee igual |  |
| [`str_to_double(s)`](#str_to_double) | Double | El Double del principio del texto, como Double(s): exacto hasta 17 cifras significativas; 0.0 si no hay número |  |

<a id="str_from_double"></a>

#### [`str_from_double(d, decimals)`](#double_functions_table) → `String` · [índice](#indice)

- `d`: el número.
- `decimals`: cuántos decimales; 0 ninguno; negativo, los justos para que se lea igual.

Devuelve el número como texto, redondeando las mitades lejos del cero: `str_from_double(2.675, 2)` es `"2.68"`.

Ver también: [`str_to_double`](#str_to_double).

<a id="str_to_double"></a>

#### [`str_to_double(s)`](#double_functions_table) → `Double` · [índice](#indice)

- `s`: el texto.

Devuelve el número del principio del texto, exacto hasta 17 cifras; 0.0 si no hay número. Es `Double(s)`.

Ver también: [`str_from_double`](#str_from_double).

[Volver al índice](#indice)

<a id="math_functions"></a>

### Matemáticas de Double

Las funciones matemáticas de siempre con `Double`. Los ángulos van en radianes (180 grados son 3.14159...). Un
resultado imposible no para el programa: da `nan` (no es un número) o `inf`, que se miran con `is_nan` e `is_inf`.

<a id="math_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`abs(x)`](#abs) | Double | El valor absoluto, un Double |  |
| [`acos(x)`](#acos) | Double | El arcocoseno en radianes, de 0 a pi (nan fuera de -1..1) |  |
| [`asin(x)`](#asin) | Double | El arcoseno en radianes, de -pi/2 a pi/2 (nan fuera de -1..1) |  |
| [`atan(x)`](#atan) | Double | El arcotangente en radianes, de -pi/2 a pi/2 |  |
| [`atan2(y, x)`](#atan2) | Double | El ángulo del punto (x, y) en radianes, de -pi a pi |  |
| [`ceil(x)`](#ceil) | Double | El menor número entero que no es menor que x (un Double) |  |
| [`cos(x)`](#cos) | Double | El coseno de x radianes |  |
| [`exp(x)`](#exp) | Double | e elevado a x |  |
| [`floor(x)`](#floor) | Double | El mayor número entero que no pasa de x (un Double) |  |
| [`fmod(x, y)`](#fmod) | Double | El resto de x / y con el signo de x (nan si y es 0) |  |
| [`is_inf(x)`](#is_inf) | Bool | True si x es inf o -inf |  |
| [`is_nan(x)`](#is_nan) | Bool | True si x es nan (no es un número: sqrt(-1.0), 0.0 / 0.0) |  |
| [`log(x)`](#log) | Double | El logaritmo neperiano (-inf para 0, nan para un negativo) |  |
| [`log10(x)`](#log10) | Double | El logaritmo en base 10 |  |
| [`pow(x, y)`](#pow) | Double | x elevado a y |  |
| [`round(x)`](#round) | Double | El número entero más cercano, las mitades alejándose del cero (2.5 da 3.0, -2.5 da -3.0) |  |
| [`sin(x)`](#sin) | Double | El seno de x radianes |  |
| [`sqrt(x)`](#sqrt) | Double | La raíz cuadrada (nan para un negativo) |  |
| [`tan(x)`](#tan) | Double | La tangente de x radianes |  |
| [`trunc(x)`](#trunc) | Double | La parte entera, hacia el cero (-2.7 da -2.0) |  |

<a id="abs"></a>

#### [`abs(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el valor absoluto, un `Double`.

<a id="acos"></a>

#### [`acos(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el arcocoseno en radianes, de 0 a pi; `nan` fuera de -1..1.

Ver también: [`cos`](#cos).

<a id="asin"></a>

#### [`asin(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el arcoseno en radianes, de -pi/2 a pi/2; `nan` fuera de -1..1.

Ver también: [`sin`](#sin).

<a id="atan"></a>

#### [`atan(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el arcotangente en radianes, de -pi/2 a pi/2.

Ver también: [`atan2`](#atan2).

<a id="atan2"></a>

#### [`atan2(y, x)`](#math_functions_table) → `Double` · [índice](#indice)

- `y`, `x`: el punto (fíjate en el orden).

Devuelve el ángulo del punto en radianes, de -pi a pi: hacia dónde apunta, para girar un sprite hacia un objetivo.

Ver también: [`atan`](#atan).

<a id="ceil"></a>

#### [`ceil(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el menor entero que no es menor que `x`, como `Double`.

Ver también: [`floor`](#floor).

<a id="cos"></a>

#### [`cos(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el coseno de `x` radianes.

Ver también: [`sin`](#sin).

<a id="exp"></a>

#### [`exp(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve e elevado a `x`.

Ver también: [`log`](#log).

<a id="floor"></a>

#### [`floor(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el mayor entero que no pasa de `x`, como `Double`: `floor(-2.5)` es -3.0.

Ver también: [`ceil`](#ceil), [`round`](#round), [`trunc`](#trunc).

<a id="fmod"></a>

#### [`fmod(x, y)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`, `y`: los dos números.

Devuelve el resto de `x / y` con el signo de `x`; `nan` si `y` es 0.

<a id="is_inf"></a>

#### [`is_inf(x)`](#math_functions_table) → `Bool` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve `true` si `x` es `inf` o `-inf`, como `1.0 / 0.0`.

Ver también: [`is_nan`](#is_nan).

<a id="is_nan"></a>

#### [`is_nan(x)`](#math_functions_table) → `Bool` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve `true` si `x` es `nan`: el resultado de algo imposible, como `sqrt(-1.0)` o `0.0 / 0.0`.

Ver también: [`is_inf`](#is_inf).

<a id="log"></a>

#### [`log(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el logaritmo neperiano; `-inf` para 0, `nan` para un negativo.

Ver también: [`log10`](#log10), [`exp`](#exp).

<a id="log10"></a>

#### [`log10(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el logaritmo en base 10.

Ver también: [`log`](#log).

<a id="pow"></a>

#### [`pow(x, y)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: la base.
- `y`: el exponente.

Devuelve `x` elevado a `y`.

Ver también: [`sqrt`](#sqrt), [`exp`](#exp).

<a id="round"></a>

#### [`round(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el entero más cercano, las mitades lejos del cero: 2.5 da 3.0 y -2.5 da -3.0.

Ver también: [`floor`](#floor), [`trunc`](#trunc).

<a id="sin"></a>

#### [`sin(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve el seno de `x` radianes.

Ver también: [`cos`](#cos), [`asin`](#asin).

<a id="sqrt"></a>

#### [`sqrt(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve la raíz cuadrada; `nan` para un negativo.

Ver también: [`pow`](#pow).

<a id="tan"></a>

#### [`tan(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve la tangente de `x` radianes.

Ver también: [`atan`](#atan).

<a id="trunc"></a>

#### [`trunc(x)`](#math_functions_table) → `Double` · [índice](#indice)

- `x`: el número, un `Double`.

Devuelve la parte entera, hacia el cero: -2.7 da -2.0.

Ver también: [`floor`](#floor).

[Volver al índice](#indice)

<a id="tema_red"></a>

## Red

<a id="net_functions"></a>

### Red (TCP)

TCP y UDP con la `bsdsocket.library` de la pila TCP/IP que tenga el Amiga (Roadshow, AmiTCP, Miami, o la del
emulador). Si no hay pila en marcha, las llamadas fallan y `net_error` lo dice; `net_stack_running` lo mira sin
cargar nada.

**Un cliente:** `s = net_connect(host, puerto, espera_ms)` da un socket (-1 si falla), `net_send` envía,
`net_recv` recibe y `net_close` cierra. Los tiempos de espera van en milisegundos; -1 es esperar lo que haga falta.
`net_recv` devuelve `""` si no llegó nada a tiempo y `nil` cuando el otro lado cierra.

**Sin bloquear la ventana:** `net_connect_start` y `net_connect_poll` conectan poco a poco; `net_signal` con
`mui_wait_event_signals` despierta al programa cuando hay datos. Para varias descargas a la vez mientras el
programa hace otra cosa, el grupo "Red en una tarea aparte".

**Un servidor:** `net_listen(puerto)` y `net_accept`. **UDP:** `net_udp_open`, `net_udp_send`, `net_udp_recv`.

**HTTPS** y otros protocolos cifrados: el socket conectado pasa a TLS con `tls_connect` (grupo TLS).

**Ejemplo** (`tests/test_doc_red.dash`, que también es un test: se prueba con los demás):

```dash
# Red: un cliente TCP que manda una línea a un servidor y lee la respuesta (el de las pruebas contesta "eco: ...").

Main
    if not net_stack_running()
        Print "no hay pila TCP/IP en marcha"
        return
    end
    s = net_connect("127.0.0.1", 21831, 5000)  # como mucho 5 segundos
    if s < 0
        Print "no se pudo conectar: " + net_error()
        return
    end
    Print "conectado"
    net_send(s, "hola desde el Amiga\r\n")
    respuesta = ""
    trozo = net_recv(s, 256, 5000)
    while trozo != nil and trozo != ""             # nil: el otro lado cerró; "": nada a tiempo
        respuesta = respuesta + trozo
        trozo = net_recv(s, 256, 2000)
    end
    net_close(s)
    Print "respuesta: " + str_trim(respuesta)

    if net_connect("127.0.0.1", 21832, 2000) < 0   # nadie escucha ahí
        Print "otro puerto: " + net_error()
    end
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="net_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`net_accept(sock, timeout_ms)`](#net_accept) | Int | La siguiente conexión a un servidor de net_listen, esperando como mucho timeout_ms (-1: esperar, 0: solo mirar): su socket (net_send, net_recv...), o -1 si no llegó ninguna |  |
| [`net_close(sock)`](#net_close) | — | Cierra la conexión |  |
| [`net_connect(host, port, timeout_ms)`](#net_connect) | Int | Una conexión TCP a host:port (nombre o dirección): el socket, o -1 (ver net_error) |  |
| [`net_connect_poll(sock)`](#net_connect_poll) | Int | Sigue con net_connect_start sin esperar: 1 conectada, 0 aún no, -1 falló (el socket se cierra; ver net_error) |  |
| [`net_connect_stage(sock)`](#net_connect_stage) | Int | Qué está haciendo net_connect_start: 0 buscando el nombre, 1 conectando, 2 hecho |  |
| [`net_connect_start(host, port, timeout_ms)`](#net_connect_start) | Int | Empieza una conexión TCP sin esperar (el nombre se busca en otro proceso): el socket, o -1 (ver net_error) |  |
| [`net_error()`](#net_error) | String | Qué falló en la última llamada net_ |  |
| [`net_listen(port)`](#net_listen) | Int | Un servidor TCP en un puerto (0: uno libre cualquiera, net_port dice cuál): el socket que escucha, o -1 (ver net_error) |  |
| [`net_peer(sock)`](#net_peer) | String | La dirección ("a.b.c.d") del otro lado de una conexión TCP; nil si no hay |  |
| [`net_port(sock)`](#net_port) | Int | El puerto local de un socket (el que tocó con net_listen(0) o net_udp_open(0)); -1 si no hay |  |
| [`net_recv(sock, max, timeout_ms)`](#net_recv) | String | Hasta max bytes como texto: "" si no llegó nada en timeout_ms (-1: esperar), nil al cerrarse |  |
| [`net_recv_buffer(sock, buffer, max, timeout_ms)`](#net_recv_buffer) | Int | Hasta max bytes en un búfer: cuántos, 0 si se acabó el tiempo, -1 al cerrarse |  |
| [`net_release()`](#net_release) | — | Suelta la red ya: se cierra bsdsocket.library, con los sockets, las conexiones TLS y las búsquedas de nombres abiertos; la siguiente llamada net_ la abre otra vez (al acabar el programa también) |  |
| [`net_resolve(host)`](#net_resolve) | String | La dirección IPv4 de un nombre ("a.b.c.d"); nil si no se conoce |  |
| [`net_send(sock, text)`](#net_send) | Int | Envía el texto entero; los bytes enviados o -1 |  |
| [`net_send_buffer(sock, buffer, length)`](#net_send_buffer) | Int | Envía length bytes de un búfer; los bytes enviados o -1 |  |
| [`net_signal()`](#net_signal) | Int | La máscara de señal que dan los sockets con cada evento (conectado, datos, cerrado...), 0 si la pila TCP/IP no puede: llamarla antes de cada espera, mui_wait_event_signals(net_signal()) |  |
| [`net_stack_running()`](#net_stack_running) | Bool | True si hay una pila TCP/IP en marcha (su bsdsocket.library está en memoria), sin cargar nada para saberlo. La de Roadshow sigue en memoria tras NetShutdown: esa se abre y se cierra |  |
| [`net_udp_from()`](#net_udp_from) | String | La dirección ("a.b.c.d") de quien envió el último datagrama recibido |  |
| [`net_udp_from_port()`](#net_udp_from_port) | Int | El puerto de quien envió el último datagrama recibido (para contestarle) |  |
| [`net_udp_open(port)`](#net_udp_open) | Int | Un socket UDP en un puerto (0: uno libre cualquiera), con difusión: el socket, o -1 (se cierra con net_close) |  |
| [`net_udp_recv(sock, max, timeout_ms)`](#net_udp_recv) | String | El siguiente datagrama como texto (hasta max bytes): "" si no llegó ninguno en timeout_ms, nil si hubo un error; quién lo envió: net_udp_from, net_udp_from_port |  |
| [`net_udp_recv_buffer(sock, buffer, max, timeout_ms)`](#net_udp_recv_buffer) | Int | El siguiente datagrama en un búfer: su largo, 0 si no llegó a tiempo, -1 si hubo un error |  |
| [`net_udp_send(sock, host, port, text)`](#net_udp_send) | Int | Envía el texto como un datagrama a host:port ("255.255.255.255": toda la red local); los bytes enviados o -1 |  |
| [`net_udp_send_buffer(sock, host, port, buffer, length)`](#net_udp_send_buffer) | Int | Envía length bytes de un búfer como un datagrama a host:port; los bytes enviados o -1 |  |
| [`net_wait(sock, timeout_ms)`](#net_wait) | Int | Espera a que haya algo que leer: 1 sí, 0 se acabó el tiempo, -1 error |  |

<a id="net_accept"></a>

#### [`net_accept(sock, timeout_ms)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket de `net_listen`.
- `timeout_ms`: cuánto esperar; -1 lo que haga falta, 0 solo mirar.

Devuelve el socket de la siguiente conexión, para `net_send` y `net_recv`, o -1 si no llegó ninguna.

Ver también: [`net_listen`](#net_listen), [`net_peer`](#net_peer).

<a id="net_close"></a>

#### [`net_close(sock)`](#net_functions_table) · [índice](#indice)

- `sock`: el socket.

Cierra la conexión o el servidor. Los que queden abiertos se cierran al acabar.

Ver también: [`net_connect`](#net_connect).

<a id="net_connect"></a>

#### [`net_connect(host, port, timeout_ms)`](#net_functions_table) → `Int` · [índice](#indice)

- `host`: el nombre (`"aminet.net"`) o la dirección (`"192.168.1.10"`).
- `port`: el puerto: 80 web, 443 HTTPS, 21 FTP...
- `timeout_ms`: cuánto esperar como mucho.

Conecta por TCP y espera a que acabe. Devuelve el socket, o -1 si falló: `net_error` dice por qué.

Ver también: [`net_send`](#net_send), [`net_recv`](#net_recv), [`net_close`](#net_close), [`net_connect_start`](#net_connect_start).

<a id="net_connect_poll"></a>

#### [`net_connect_poll(sock)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
Sigue con la conexión sin esperar. Devuelve 1 si ya está, 0 si aún no y -1 si falló (el socket se cierra solo;
`net_error` dice por qué).

Ver también: [`net_connect_start`](#net_connect_start).

<a id="net_connect_stage"></a>

#### [`net_connect_stage(sock)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.

Devuelve en qué está `net_connect_start`: 0 buscando el nombre, 1 conectando, 2 hecho. Para enseñarlo en la ventana.

Ver también: [`net_connect_poll`](#net_connect_poll).

<a id="net_connect_start"></a>

#### [`net_connect_start(host, port, timeout_ms)`](#net_functions_table) → `Int` · [índice](#indice)

- `host`, `port`, `timeout_ms`: como en `net_connect`.

Empieza a conectar sin esperar; el nombre se busca en otro proceso. Devuelve el socket, o -1. Después,
`net_connect_poll` hasta que dé 1.

Ver también: [`net_connect_poll`](#net_connect_poll), [`net_connect_stage`](#net_connect_stage).

<a id="net_error"></a>

#### [`net_error()`](#net_functions_table) → `String` · [índice](#indice)

Devuelve qué falló en la última llamada `net_*` o `tls_*`, en palabras: `"conexión rechazada"`.

Ver también: [`net_connect`](#net_connect).

<a id="net_listen"></a>

#### [`net_listen(port)`](#net_functions_table) → `Int` · [índice](#indice)

- `port`: el puerto; 0 = uno libre cualquiera (`net_port` dice cuál).

Abre un servidor TCP. Devuelve el socket que escucha, o -1. Las conexiones se recogen con `net_accept`.

Ver también: [`net_accept`](#net_accept), [`net_port`](#net_port).

<a id="net_peer"></a>

#### [`net_peer(sock)`](#net_functions_table) → `String` · [índice](#indice)

- `sock`: el socket.

Devuelve la dirección del otro lado de la conexión, o `nil`.

Ver también: [`net_accept`](#net_accept).

<a id="net_port"></a>

#### [`net_port(sock)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.

Devuelve su puerto local; el que tocó con `net_listen(0)` o `net_udp_open(0)`. -1 si no hay.

Ver también: [`net_listen`](#net_listen).

<a id="net_recv"></a>

#### [`net_recv(sock, max, timeout_ms)`](#net_functions_table) → `String` · [índice](#indice)

- `sock`: el socket.
- `max`: cuántos bytes como mucho.
- `timeout_ms`: cuánto esperar; -1 lo que haga falta.

Devuelve lo que haya llegado, hasta `max` bytes, como texto: puede ser solo parte de lo que mandó el otro lado.
`""` si no llegó nada a tiempo, `nil` si la conexión se cerró.

Ver también: [`net_recv_buffer`](#net_recv_buffer), [`net_wait`](#net_wait).

<a id="net_recv_buffer"></a>

#### [`net_recv_buffer(sock, buffer, max, timeout_ms)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
- `buffer`: dónde.
- `max`: cuántos bytes como mucho.
- `timeout_ms`: cuánto esperar.

Como `net_recv`, para datos binarios. Devuelve cuántos bytes llegaron, 0 si se acabó el tiempo, -1 si se cerró.

Ver también: [`net_recv`](#net_recv).

<a id="net_release"></a>

#### [`net_release()`](#net_functions_table) · [índice](#indice)

Suelta la red ya: cierra los sockets, las conexiones TLS y la `bsdsocket.library`. La siguiente llamada `net_*` la
vuelve a abrir. Para que el usuario pueda parar la pila sin cerrar el programa.

<a id="net_resolve"></a>

#### [`net_resolve(host)`](#net_functions_table) → `String` · [índice](#indice)

- `host`: el nombre.

Devuelve su dirección IPv4 (`"a.b.c.d"`), o `nil` si no se encuentra.

Ver también: [`net_connect`](#net_connect).

<a id="net_send"></a>

#### [`net_send(sock, text)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
- `text`: lo que se envía, tal cual (los protocolos de texto suelen querer `"\r\n"` al final).

Envía todo el texto. Devuelve los bytes enviados, o -1.

Ver también: [`net_recv`](#net_recv), [`net_send_buffer`](#net_send_buffer).

<a id="net_send_buffer"></a>

#### [`net_send_buffer(sock, buffer, length)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
- `buffer`: los bytes.
- `length`: cuántos.

Para datos binarios. Devuelve los bytes enviados, o -1.

Ver también: [`net_send`](#net_send).

<a id="net_signal"></a>

#### [`net_signal()`](#net_functions_table) → `Int` · [índice](#indice)

Devuelve la señal que dan los sockets con cada novedad (conectado, datos, cerrado), para
`mui_wait_event_signals(net_signal())`. 0 si la pila no lo permite. Se llama antes de cada espera.

Ver también: [`mui_wait_event_signals`](#mui_wait_event_signals).

<a id="net_stack_running"></a>

#### [`net_stack_running()`](#net_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si hay una pila TCP/IP en marcha, sin cargar nada para saberlo. Para avisar al usuario antes de
intentar conectar.

Ver también: [`net_connect`](#net_connect).

<a id="net_udp_from"></a>

#### [`net_udp_from()`](#net_functions_table) → `String` · [índice](#indice)

Devuelve la dirección de quien envió el último datagrama recibido.

Ver también: [`net_udp_from_port`](#net_udp_from_port).

<a id="net_udp_from_port"></a>

#### [`net_udp_from_port()`](#net_functions_table) → `Int` · [índice](#indice)

Devuelve el puerto de quien envió el último datagrama, para contestarle.

Ver también: [`net_udp_from`](#net_udp_from).

<a id="net_udp_open"></a>

#### [`net_udp_open(port)`](#net_functions_table) → `Int` · [índice](#indice)

- `port`: el puerto donde recibe; 0 = uno libre.

Abre un socket UDP, que puede enviar a toda la red local. Devuelve el socket, o -1. Se cierra con `net_close`.

Ver también: [`net_udp_send`](#net_udp_send), [`net_udp_recv`](#net_udp_recv).

<a id="net_udp_recv"></a>

#### [`net_udp_recv(sock, max, timeout_ms)`](#net_functions_table) → `String` · [índice](#indice)

- `sock`: el socket.
- `max`: cuántos bytes como mucho.
- `timeout_ms`: cuánto esperar.

Devuelve el siguiente datagrama como texto, `""` si no llegó ninguno a tiempo o `nil` si hubo un error.
`net_udp_from` y `net_udp_from_port` dicen quién lo envió.

Ver también: [`net_udp_from`](#net_udp_from).

<a id="net_udp_recv_buffer"></a>

#### [`net_udp_recv_buffer(sock, buffer, max, timeout_ms)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
- `buffer`, `max`, `timeout_ms`: dónde, cuánto y cuánto esperar.

Devuelve el largo del datagrama, 0 si no llegó a tiempo, -1 si hubo un error.

Ver también: [`net_udp_recv`](#net_udp_recv).

<a id="net_udp_send"></a>

#### [`net_udp_send(sock, host, port, text)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
- `host`, `port`: el destino; `"255.255.255.255"` es toda la red local.
- `text`: el datagrama.

Lo envía. Devuelve los bytes enviados, o -1. UDP no avisa si se pierde.

Ver también: [`net_udp_recv`](#net_udp_recv).

<a id="net_udp_send_buffer"></a>

#### [`net_udp_send_buffer(sock, host, port, buffer, length)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
- `host`, `port`: el destino.
- `buffer`, `length`: los bytes.

Como `net_udp_send`, con datos binarios.

Ver también: [`net_udp_send`](#net_udp_send).

<a id="net_wait"></a>

#### [`net_wait(sock, timeout_ms)`](#net_functions_table) → `Int` · [índice](#indice)

- `sock`: el socket.
- `timeout_ms`: cuánto esperar.

Espera a que haya algo que leer. Devuelve 1 si lo hay, 0 si se acabó el tiempo, -1 si hubo un error.

Ver también: [`net_recv`](#net_recv).

[Volver al índice](#indice)

<a id="netbg_functions"></a>

### Red en una tarea aparte

Conexiones que abre y atiende una tarea propia de Dash, mientras el programa dibuja o espera al usuario: hasta 48 a
la vez, con o sin TLS. El programa pide la conexión (`net_bg_open`), deja lo que quiere enviar (`net_bg_send`) y
recoge lo que llega cuando quiere (`net_bg_recv`), sin esperar nunca. `task_signal` despierta al programa cuando
llega algo. Así carga Tachyon las imágenes de una página.

<a id="netbg_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`net_bg_close(c)`](#net_bg_close) | — | Cierra una conexión y deja libre su número |  |
| [`net_bg_error(c)`](#net_bg_error) | String | Por qué falló o se cerró una conexión; "" si no |  |
| [`net_bg_idle(ms)`](#net_bg_idle) | — | La tarea acaba sola tras tantos ms sin tráfico (2000; una conexión que el programa sigue leyendo, esperando la respuesta, cuenta como tráfico); cuando hace falta empieza otra |  |
| [`net_bg_open(host, port, timeout_ms)`](#net_bg_open) | Int | Pide una conexión TCP que una tarea propia abre, por la que envía y recibe mientras el programa está ocupado (hasta 48): su número, o -1. net_bg_state dice cómo va |  |
| [`net_bg_open_tls(host, port, timeout_ms)`](#net_bg_open_tls) | Int | net_bg_open con TLS (AmiSSL, comprobando su certificado) |  |
| [`net_bg_peer(c)`](#net_bg_peer) | String | La dirección IPv4 ("a.b.c.d") a la que llegó de verdad la conexión, ya conectada (tras buscar el nombre); "" antes |  |
| [`net_bg_pending(c)`](#net_bg_pending) | Int | Cuántos bytes han llegado y no se han leído |  |
| [`net_bg_recv(c, buffer, max)`](#net_bg_recv) | Int | Hasta max bytes de lo que ha llegado, a un búfer, sin esperar: cuántos (0: nada aún), -1 si está cerrada y no queda nada. task_signal despierta al programa cuando llega algo |  |
| [`net_bg_send(c, text)`](#net_bg_send) | Bool | Deja un texto para enviar (la tarea lo envía en cuanto la conexión esté abierta); false si no hay memoria |  |
| [`net_bg_send_buffer(c, buffer, n)`](#net_bg_send_buffer) | Bool | net_bg_send de n bytes de un búfer |  |
| [`net_bg_stage(c)`](#net_bg_stage) | Int | Mientras conecta, en qué fase está, como net_connect_stage |  |
| [`net_bg_state(c)`](#net_bg_state) | Int | 1 pedida, 2 conectando, 3 negociando la TLS, 4 abierta, 5 cerrada, 6 error (net_bg_error dice por qué) |  |
| [`net_bg_stop()`](#net_bg_stop) | — | Acaba la tarea ya (cierra lo que esté abierto) y la espera; también al acabar el programa |  |
| [`net_bg_wait(ms)`](#net_bg_wait) | Bool | Espera a que la tarea de la red mueva algo (una conexión que se abre, falla o se cierra, algo enviado o recibido), ms como mucho: true si lo movió, también si fue desde la net_bg_wait anterior |  |

<a id="net_bg_close"></a>

#### [`net_bg_close(c)`](#netbg_functions_table) · [índice](#indice)

- `c`: el número de la conexión.

Cierra la conexión y deja libre su número.

Ver también: [`net_bg_open`](#net_bg_open).

<a id="net_bg_error"></a>

#### [`net_bg_error(c)`](#netbg_functions_table) → `String` · [índice](#indice)

- `c`: el número de la conexión.

Devuelve por qué falló o se cerró, o `""`.

Ver también: [`net_bg_state`](#net_bg_state).

<a id="net_bg_idle"></a>

#### [`net_bg_idle(ms)`](#netbg_functions_table) · [índice](#indice)

- `ms`: cuántos milisegundos sin tráfico; 2000 si no se dice.

La tarea de la red acaba sola tras ese tiempo sin nada que hacer, y vuelve a empezar cuando hace falta.

Ver también: [`net_bg_stop`](#net_bg_stop).

<a id="net_bg_open"></a>

#### [`net_bg_open(host, port, timeout_ms)`](#netbg_functions_table) → `Int` · [índice](#indice)

- `host`, `port`, `timeout_ms`: como en `net_connect`.

Pide una conexión a la tarea de la red, que la abre por su cuenta. Devuelve su número (hasta 48 a la vez), o -1.
`net_bg_state` dice cómo va.

Ver también: [`net_bg_state`](#net_bg_state), [`net_bg_send`](#net_bg_send), [`net_bg_recv`](#net_bg_recv), [`net_bg_open_tls`](#net_bg_open_tls).

<a id="net_bg_open_tls"></a>

#### [`net_bg_open_tls(host, port, timeout_ms)`](#netbg_functions_table) → `Int` · [índice](#indice)

- `host`, `port`, `timeout_ms`: como en `net_connect`.

Como `net_bg_open`, con TLS y su certificado comprobado.

Ver también: [`net_bg_open`](#net_bg_open).

<a id="net_bg_peer"></a>

#### [`net_bg_peer(c)`](#netbg_functions_table) → `String` · [índice](#indice)

- `c`: el número de la conexión.

Devuelve la dirección IPv4 (`"a.b.c.d"`) a la que llegó de verdad la conexión, ya conectada (después de buscar el nombre), o `""` antes. Un navegador la mira contra el DNS rebinding: un nombre de internet que de pronto apunta a la red de casa.

Ver también: [`net_bg_state`](#net_bg_state), [`net_resolve`](#net_resolve).

<a id="net_bg_pending"></a>

#### [`net_bg_pending(c)`](#netbg_functions_table) → `Int` · [índice](#indice)

- `c`: el número de la conexión.

Devuelve cuántos bytes han llegado y aún no se han leído.

Ver también: [`net_bg_recv`](#net_bg_recv).

<a id="net_bg_recv"></a>

#### [`net_bg_recv(c, buffer, max)`](#netbg_functions_table) → `Int` · [índice](#indice)

- `c`: el número de la conexión.
- `buffer`: dónde.
- `max`: cuántos bytes como mucho.

Copia lo que haya llegado, sin esperar. Devuelve cuántos bytes, 0 si aún nada, -1 si está cerrada y no queda nada.

Ver también: [`net_bg_pending`](#net_bg_pending), [`task_signal`](#task_signal).

<a id="net_bg_send"></a>

#### [`net_bg_send(c, text)`](#netbg_functions_table) → `Bool` · [índice](#indice)

- `c`: el número de la conexión.
- `text`: lo que se envía.

Lo deja en cola: la tarea lo envía en cuanto la conexión esté abierta. Devuelve `false` sin memoria.

Ver también: [`net_bg_recv`](#net_bg_recv).

<a id="net_bg_send_buffer"></a>

#### [`net_bg_send_buffer(c, buffer, n)`](#netbg_functions_table) → `Bool` · [índice](#indice)

- `c`: el número de la conexión.
- `buffer`, `n`: los bytes.

Como `net_bg_send`, con datos binarios.

Ver también: [`net_bg_send`](#net_bg_send).

<a id="net_bg_stage"></a>

#### [`net_bg_stage(c)`](#netbg_functions_table) → `Int` · [índice](#indice)

- `c`: el número de la conexión.

Mientras conecta, en qué fase está, como `net_connect_stage`.

Ver también: [`net_bg_state`](#net_bg_state).

<a id="net_bg_state"></a>

#### [`net_bg_state(c)`](#netbg_functions_table) → `Int` · [índice](#indice)

- `c`: el número de la conexión.

Devuelve cómo va: 1 pedida, 2 conectando, 3 negociando la TLS, 4 abierta, 5 cerrada, 6 error (`net_bg_error` dice cuál).

Ver también: [`net_bg_error`](#net_bg_error), [`net_bg_stage`](#net_bg_stage).

<a id="net_bg_stop"></a>

#### [`net_bg_stop()`](#netbg_functions_table) · [índice](#indice)

Acaba la tarea de la red ya, cerrando lo que esté abierto, y la espera. Al acabar el programa se hace solo.

Ver también: [`net_bg_idle`](#net_bg_idle).

<a id="net_bg_wait"></a>

#### [`net_bg_wait(ms)`](#netbg_functions_table) → `Bool` · [índice](#indice)

- `ms`: cuántos milisegundos como mucho.

Espera a que la tarea de la red mueva algo en cualquiera de sus conexiones: una que se abre, falla o se cierra, algo que
se envía o que llega. Devuelve `true` en cuanto pasa, o `false` si se acaba el tiempo. Cuenta también lo que se movió
desde la `net_bg_wait` anterior, así que nada se pierde entre mirar y esperar; por eso la primera puede volver enseguida.
En un bucle: mira las conexiones y, si no había nada, `net_bg_wait(20)`. En Linux y Windows vuelve en el momento; en el
Amiga mira cada 20 ms.

Ver también: [`net_bg_recv`](#net_bg_recv), [`net_bg_state`](#net_bg_state), [`task_signal`](#task_signal).

[Volver al índice](#indice)

<a id="tls_functions"></a>

### TLS (AmiSSL)

Conexiones cifradas (TLS, lo de HTTPS) con AmiSSL, que tiene que estar instalado. Se conecta el socket con
`net_connect` y después `tls_connect(socket, host)` negocia la TLS comprobando el certificado del servidor. Desde
ahí se envía y recibe con `tls_send` y `tls_recv`, y al acabar `tls_close` y `net_close`.

**Un certificado que no se puede comprobar** (autofirmado, de un emisor desconocido, caducado...) hace fallar la
conexión, como debe. Para aceptarlo después de avisar al usuario, como hacen los navegadores: `tls_last_cert(host)`
da sus datos para enseñarlos, y si el usuario lo acepta, `tls_trust(tls_last_fingerprint(host))`. Desde ahí se acepta
ese certificado, y solo ese, también por `net_bg_open_tls`. Dura lo que dure el programa: para recordarlo, el programa
guarda la huella en sus ajustes y llama a `tls_trust` al arrancar.

**En un Amiga lento.** En un 68020 comprobar la cadena de certificados de un servidor puede llevar 15 s (las firmas
ECDSA), y servidores como api.github.com cuelgan si la negociación tarda más de 10 s. Por eso la cadena se comprueba
al acabar la negociación, y lo que se comprobó se apunta en `ENV:Dash/tls_verificados` (y en `ENVARC:`) durante 30
días: el certificado de cada servidor para su nombre y las CA intermedias. La siguiente conexión, de este programa o de
otro, no repite esa cuenta. Un 68000-68030 pide además certificados RSA, que se comprueban hasta 5 veces más deprisa;
con un servidor que solo tiene ECDSA, negocia otra vez y lo apunta. Borrar el fichero obliga a comprobarlo todo de
nuevo; quien puede escribir en él puede hacer pasar un certificado por bueno, como quien puede escribir en
`AmiSSL:Certs`.

Las sesiones TLS también se comparten: cada una que se guarda va a `ENV:Dash/tls_sesiones`, y un programa la retoma
en su primera conexión al mismo servidor, sin repetir la comprobación de su certificado (en un 68020, de 4 a 5 s menos
por conexión). Solo en `ENV:`, en memoria, hasta que se apaga el Amiga: una sesión es un secreto. No todos los
servidores reanudan (GitHub no).

En un 68020 o 68030 Dash hace sus propias cuentas de curvas elípticas, más rápidas que las de AmiSSL en esos
procesadores: el intercambio de claves X25519 (1 s en vez de 2,3 s) y la comprobación de firmas ECDSA de P-256 (1,8 s
en vez de 6,7 s) y P-384 (4,2 s en vez de 9,6 s). Ofrece además ChaCha20 y AES-128 en vez de AES-256, que en un 68k
cuesta más: los datos llegan un 26 % antes. Con hangar.freemem.space, una conexión pasa de 17,5 s a 13,4 s con su
certificado ECDSA y de 12,7 s a 11,2 s con el RSA. Si un servidor no acepta ChaCha20 ni AES-128, se negocia otra vez
con todo. Para volver a las cuentas de AmiSSL: `ENV:Dash/tls_rapido` con "0".

<a id="tls_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`tls_close(tls)`](#tls_close) | — | Acaba la TLS de la conexión (después, net_close del socket) |  |
| [`tls_connect(sock, host)`](#tls_connect) | Int | TLS sobre un socket conectado, comprobando el certificado de host; -1 si no (net_error) |  |
| [`tls_connect_poll(tls)`](#tls_connect_poll) | Int | Sigue con tls_connect_start: 1 hecho (certificado comprobado), 0 aún no, -1 falló (la conexión TLS se libera; ver net_error) |  |
| [`tls_connect_start(sock, host, timeout_ms)`](#tls_connect_start) | Int | TLS sobre un socket conectado sin esperar al saludo: la conexión, o -1 (ver net_error) |  |
| [`tls_last_cert(host)`](#tls_last_cert) | String | El último certificado de host ("": de cualquier servidor) que no se pudo comprobar, en líneas para enseñar al usuario: servidor, para quién, quién lo emite, fechas, huella SHA-256 y motivo; "" si no hay |  |
| [`tls_last_fingerprint(host)`](#tls_last_fingerprint) | String | La huella SHA-256 ("AB:CD:...") de tls_last_cert(host); "" si no hay |  |
| [`tls_recv(tls, max, timeout_ms)`](#tls_recv) | String | Como net_recv: "" si no llegó nada a tiempo, nil al cerrarse |  |
| [`tls_recv_buffer(tls, buffer, max, timeout_ms)`](#tls_recv_buffer) | Int | Como net_recv_buffer: cuántos, 0 si se acabó el tiempo, -1 al cerrarse |  |
| [`tls_resumed(tls)`](#tls_resumed) | Bool | True si la conexión retomó una sesión anterior con el mismo servidor (sin intercambiar claves) |  |
| [`tls_send(tls, text)`](#tls_send) | Int | Envía el texto entero; los bytes enviados o -1 |  |
| [`tls_send_buffer(tls, buffer, length)`](#tls_send_buffer) | Int | Envía length bytes de un búfer; los bytes enviados o -1 |  |
| [`tls_trust(fingerprint)`](#tls_trust) | Bool | Desde ahora, mientras dure el programa, acepta el certificado con esa huella SHA-256 aunque no se pueda comprobar (los demás se comprueban como siempre); false si no es una huella o ya hay 64 |  |
| [`tls_trust_clear()`](#tls_trust_clear) | — | Deja de aceptar todos los certificados de tls_trust |  |
| [`tls_trust_host(fingerprint, host)`](#tls_trust_host) | Bool | Como tls_trust, pero solo en las conexiones a ese servidor (el nombre que se dio a tls_connect): el mismo certificado con otro nombre se comprueba como siempre; false si no es una huella, host está vacío o ya hay 64 |  |
| [`tls_untrust(fingerprint)`](#tls_untrust) | Bool | Deja de aceptar un certificado de tls_trust o tls_trust_host, para todos los servidores (también una sesión ya guardada con él); false si no estaba aceptado |  |

<a id="tls_close"></a>

#### [`tls_close(tls)`](#tls_functions_table) · [índice](#indice)

- `tls`: la conexión TLS.

Acaba la TLS. El socket sigue abierto: después, `net_close`.

Ver también: [`net_close`](#net_close).

<a id="tls_connect"></a>

#### [`tls_connect(sock, host)`](#tls_functions_table) → `Int` · [índice](#indice)

- `sock`: un socket ya conectado con `net_connect`.
- `host`: el nombre del servidor, para comprobar su certificado.

Negocia la TLS y espera. Devuelve la conexión TLS, o -1 si falló (sin AmiSSL, certificado que no vale...):
`net_error` dice por qué.

Ver también: [`tls_send`](#tls_send), [`tls_recv`](#tls_recv), [`tls_close`](#tls_close), [`tls_connect_start`](#tls_connect_start).

<a id="tls_connect_poll"></a>

#### [`tls_connect_poll(tls)`](#tls_functions_table) → `Int` · [índice](#indice)

- `tls`: la conexión TLS.

Sigue con el saludo. Devuelve 1 si ya está (certificado comprobado), 0 si aún no, -1 si falló.

Ver también: [`tls_connect_start`](#tls_connect_start).

<a id="tls_connect_start"></a>

#### [`tls_connect_start(sock, host, timeout_ms)`](#tls_functions_table) → `Int` · [índice](#indice)

- `sock`, `host`: como en `tls_connect`.
- `timeout_ms`: cuánto puede durar el saludo.

Empieza la TLS sin esperar. Devuelve la conexión, o -1. Después, `tls_connect_poll` hasta que dé 1.

Ver también: [`tls_connect_poll`](#tls_connect_poll).

<a id="tls_last_cert"></a>

#### [`tls_last_cert(host)`](#tls_functions_table) → `String` · [índice](#indice)

- `host`: el servidor, como se le dio a `tls_connect` o `net_bg_open_tls`; `""`: el último que falló, sea cual sea.

Devuelve el último certificado de ese servidor que no se pudo comprobar, en líneas para enseñar al usuario, o `""`
si no hay ninguno:

```
Servidor: 192.168.1.10
Para: nas.local (Mi NAS)
Emitido por: nas.local (Mi NAS)
Desde: 2026-01-01 00:00 UTC
Hasta: 2036-01-01 00:00 UTC
Huella SHA-256: 92:86:4C:...:BB:77
Motivo: self-signed certificate
```

Se guarda al fallar la conexión: se puede leer después de liberarla. Guarda los de los 4 últimos servidores.

Ver también: [`tls_last_fingerprint`](#tls_last_fingerprint), [`tls_trust`](#tls_trust), [`net_error`](#net_error).

<a id="tls_last_fingerprint"></a>

#### [`tls_last_fingerprint(host)`](#tls_functions_table) → `String` · [índice](#indice)

- `host`: como en `tls_last_cert`.

Devuelve la huella SHA-256 de `tls_last_cert(host)`, en hexadecimal con dos puntos (`"92:86:4C:..."`, como la
enseñan los navegadores), o `""`.

Ver también: [`tls_trust`](#tls_trust).

<a id="tls_recv"></a>

#### [`tls_recv(tls, max, timeout_ms)`](#tls_functions_table) → `String` · [índice](#indice)

- `tls`: la conexión TLS.
- `max`, `timeout_ms`: como en `net_recv`.

Devuelve lo que llegó como texto, `""` si nada a tiempo, `nil` al cerrarse.

Ver también: [`net_recv`](#net_recv).

<a id="tls_recv_buffer"></a>

#### [`tls_recv_buffer(tls, buffer, max, timeout_ms)`](#tls_functions_table) → `Int` · [índice](#indice)

- `tls`: la conexión TLS.
- `buffer`, `max`, `timeout_ms`: como en `net_recv_buffer`.

Ver también: [`net_recv_buffer`](#net_recv_buffer).

<a id="tls_resumed"></a>

#### [`tls_resumed(tls)`](#tls_functions_table) → `Bool` · [índice](#indice)

- `tls`: la conexión TLS.

Devuelve `true` si retomó una sesión anterior con el mismo servidor, sin volver a intercambiar claves (más rápido).

<a id="tls_send"></a>

#### [`tls_send(tls, text)`](#tls_functions_table) → `Int` · [índice](#indice)

- `tls`: la conexión TLS.
- `text`: lo que se envía.

Devuelve los bytes enviados, o -1.

Ver también: [`tls_recv`](#tls_recv).

<a id="tls_send_buffer"></a>

#### [`tls_send_buffer(tls, buffer, length)`](#tls_functions_table) → `Int` · [índice](#indice)

- `tls`: la conexión TLS.
- `buffer`, `length`: los bytes.

Devuelve los bytes enviados, o -1.

Ver también: [`tls_send`](#tls_send).

<a id="tls_trust"></a>

#### [`tls_trust(fingerprint)`](#tls_functions_table) → `Bool` · [índice](#indice)

- `fingerprint`: la huella SHA-256 del certificado del servidor: 64 cifras hexadecimales, en mayúsculas o
  minúsculas, con dos puntos o sin ellos.

Desde ahora, mientras dure el programa, acepta ese certificado aunque no se pueda comprobar, en todas las conexiones
(`tls_connect`, `tls_connect_start`, `net_bg_open_tls`). Los demás certificados se comprueban como siempre. Devuelve
`false` si no es una huella o si ya hay 64 aceptadas.

```dash
if tls_connect(s, host) < 0 and tls_last_cert(host) != ""
    # enseñar tls_last_cert(host) al usuario y, si lo acepta:
    tls_trust(tls_last_fingerprint(host))
end
```

Con `tls_trust` la excepción vale para cualquier servidor que presente ese certificado; para la de un usuario que
acepta un aviso, mejor `tls_trust_host`, que la deja solo para el servidor del aviso.

Ver también: [`tls_trust_host`](#tls_trust_host), [`tls_last_cert`](#tls_last_cert), [`tls_untrust`](#tls_untrust).

<a id="tls_trust_clear"></a>

#### [`tls_trust_clear()`](#tls_functions_table) · [índice](#indice)

Deja de aceptar todos los certificados de `tls_trust` y `tls_trust_host`.

Ver también: [`tls_untrust`](#tls_untrust).

<a id="tls_trust_host"></a>

#### [`tls_trust_host(fingerprint, host)`](#tls_functions_table) → `Bool` · [índice](#indice)

- `fingerprint`: como en `tls_trust`.
- `host`: el servidor, como se le dio a `tls_connect` (`net_bg_open_tls`...): un nombre o una IP.

Como `tls_trust`, pero la excepción vale solo en las conexiones a ese servidor. El mismo certificado con otro nombre
se comprueba como siempre, también su nombre: el certificado de fábrica de un router o de un NAS (la misma clave en
todos) no vale para cualquier web. Devuelve `false` si no es una huella, si `host` está vacío o si ya hay 64
aceptadas.

```dash
if tls_connect(s, host) < 0 and tls_last_cert(host) != ""
    # enseñar tls_last_cert(host) al usuario y, si lo acepta:
    tls_trust_host(tls_last_fingerprint(host), host)
end
```

Ver también: [`tls_trust`](#tls_trust), [`tls_untrust`](#tls_untrust).

<a id="tls_untrust"></a>

#### [`tls_untrust(fingerprint)`](#tls_functions_table) → `Bool` · [índice](#indice)

- `fingerprint`: como en `tls_trust`.

Deja de aceptar ese certificado, para todos los servidores. Una sesión ya guardada con él no se retoma sin volver a comprobarlo. Devuelve `false` si no estaba aceptado.

Ver también: [`tls_trust`](#tls_trust), [`tls_trust_clear`](#tls_trust_clear).

[Volver al índice](#indice)

<a id="tema_sistema"></a>

## Sistema

<a id="args_functions"></a>

### Argumentos

Lo que recibe el programa al arrancar: los argumentos del Shell, o los iconos de proyecto con los que se abrió
desde el Workbench. Y dos cosas más de esa época del lenguaje: dónde fue el último clic y el reloj del programa.

**Ejemplo** (`tests/test_doc_varios.dash`, que también es un test: se prueba con los demás):

```dash
# Utilidades: argumentos, comprimir y descomprimir, SHA-1, UTF-8, Double, expresiones regulares, comodines, JSON y el
# portapapeles.

Main
    Print "argumentos: #{arg_count()}"

    a = buffer_alloc(3000)
    buffer_fill(a, 0, 3000, 65)                    # 3000 letras A: se comprime mucho
    c = buffer_alloc(3100)
    n = deflate(a, 3000, c, 3100, 9)
    d = buffer_alloc(3000)
    m = inflate(c, n, d, 3000)
    iguales = crc32(a, 3000, 0) == crc32(d, m, 0)
    Print "3000 bytes -> menos de 100: #{n < 100}, vuelta: #{m}, mismo crc: #{iguales}"
    buffer_free(a)
    buffer_free(c)
    buffer_free(d)

    Print "sha1 de abc: " + sha1_text("abc")

    u = latin1_to_utf8("Ñu")
    Print "Ñu en UTF-8: #{u.length} bytes, #{utf8_length(u)} caracteres, vuelta: " + utf8_to_latin1(u)

    var r: Double = sqrt(2.0)
    var med: Double = round(2.5)
    Print "raíz de 2: " + str_from_double(r, 4) + ", redondeo de 2.5: #{Int(med)}"

    texto = "pedido 4521 listo"
    p = regex_find("\\d+", texto, 0, false)        # en un literal de Dash, "\\d" es \d
    Print "número en \"#{texto}\": " + texto[p:p + regex_length()]
    Print "comodín: #{wildcard_match("*.IFF", "dibujo.iff", true)}"

    nodos = json_scan("{\"nombre\": \"Lorraine\", \"chips\": [1]}")
    Print "JSON: #{nodos} nodos, #{json_scan_name(1)} = #{json_scan_text(1)}"

    clip_write_text("Amiga")
    Print "portapapeles: " + clip_read_text()
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="args_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`arg(i)`](#arg) | String | El argumento i, desde 0 ("" si no hay); desde el Workbench, la ruta entera del icono |  |
| [`arg_count()`](#arg_count) | Int | Cuántos argumentos recibió el programa del Shell, o iconos de proyecto del Workbench (un doble clic en un documento, mayúsculas + clic en varios) |  |
| [`click_x()`](#click_x) | Int | La X del último On Click, en la ventana (dentro de sus bordes) |  |
| [`click_y()`](#click_y) | Int | La Y del último On Click, en la ventana (dentro de sus bordes) |  |
| [`time_ms()`](#time_ms) | Int | Los milisegundos desde que empezó el programa (EClock de timer.device) |  |

<a id="arg"></a>

#### [`arg(i)`](#args_functions_table) → `String` · [índice](#indice)

- `i`: el argumento, desde 0.

Devuelve ese argumento, o `""` si no lo hay. Desde el Workbench, la ruta entera del icono. Un argumento entre
comillas en el Shell llega sin ellas, como uno solo.

Ver también: [`arg_count`](#arg_count).

<a id="arg_count"></a>

#### [`arg_count()`](#args_functions_table) → `Int` · [índice](#indice)

Devuelve cuántos argumentos recibió: las palabras tras el nombre en el Shell, o los iconos de proyecto con los que
se abrió desde el Workbench (un doble clic en un documento, o Mayúsculas y clic en varios).

Ver también: [`arg`](#arg).

<a id="click_x"></a>

#### [`click_x()`](#args_functions_table) → `Int` · [índice](#indice)

Dentro de un `On Click`, devuelve la X del clic dentro de los bordes de la ventana.

Ver también: [`click_y`](#click_y).

<a id="click_y"></a>

#### [`click_y()`](#args_functions_table) → `Int` · [índice](#indice)

Dentro de un `On Click`, devuelve la Y del clic dentro de los bordes de la ventana.

Ver también: [`click_x`](#click_x).

<a id="time_ms"></a>

#### [`time_ms()`](#args_functions_table) → `Int` · [índice](#indice)

Devuelve los milisegundos desde que empezó el programa, con el reloj fino del sistema. Para medir cuánto tarda
algo o mover las cosas de un juego al mismo ritmo en cualquier máquina.

Ver también: [`time_delay`](#time_delay).

[Volver al índice](#indice)

<a id="dashos_functions"></a>

### DashOS (solo con ./dash --dashos)

Las llamadas al núcleo de DashOS, el sistema para ARM que se hace con Dash. Solo existen al compilar con
`./dash --dashos`; en el Amiga son un error de compilación.

**Llaves.** Todo lo del sistema (un canal, un temporizador, un objeto de memoria, un proceso) se maneja con una
llave: un número con derechos (1 leer, 2 escribir, 4 pasar). Una llave se puede copiar con menos derechos
(`handle_copy`), pasar a otro programa por un canal (`channel_pass`) o retirar después (`handle_revocable`). Quien
no tiene la llave no puede tocar la cosa.

**Canales.** `channel_create` da un lado y `channel_other` el otro: lo que se manda por uno se recibe por el otro,
hasta 256 bytes por mensaje y hasta 8 llaves.

**Procesos y grupos.** `process_start` lanza un programa con las llaves que se le dan (`process_give`); un grupo
(`group_create`) les pone un presupuesto de memoria y se puede acabar entero de una vez.

Los errores son números negativos; `dashos_error_text` los explica.

**Ejemplo** (`tests/dashos/test_dashos_channels.dash`, que también es un test: se prueba con los demás):

```dash
# Test (solo DashOS, A7): canales, llaves, temporizadores y memoria de DashOS. En qemu-aarch64 corre sobre la
# imitación de runtime/dashos/plat.c; en DashOS, sobre su kernel.
Main
    a = channel_create()
    b = channel_other()
    r = channel_send(b, "hola")
    m = channel_receive(a)
    Print "canal: #{m} #{r}"

    # una copia marcada de b viaja por otro canal (no por el suyo): quien la use escribe con marca 7
    x = channel_create()
    y = channel_other()
    c = handle_copy(b, 6, 7)
    channel_pass(c)
    channel_send(y, "toma")
    m = channel_receive(x)
    n = channel_handles()
    k = channel_handle(0)
    channel_send(k, "adiós")
    m2 = channel_receive(a)
    Print "llaves: #{n} recibida, marca #{channel_mark()}"
    Print "por la llave recibida: #{m2}"

    buf = buffer_alloc(16)
    buffer_set_byte(buf, 0, 1)
    buffer_set_byte(buf, 1, 2)
    buffer_set_byte(buf, 2, 3)
    channel_send_buffer(b, buf, 3)
    out = buffer_alloc(256)
    n = channel_receive_buffer(a, out, 256)
    Print "búfer: #{n} bytes, #{buffer_get_byte(out, 0)} #{buffer_get_byte(out, 1)} #{buffer_get_byte(out, 2)}"

    rv = handle_revocable(b)
    handle_revoke(handle_revoker())
    e = channel_send(rv, "x")
    Print "revocada: #{e}"

    t = timer_create(b, 20, 0)
    n = channel_receive_buffer(a, out, 256)
    Print "temporizador: #{n} bytes, #{buffer_get_byte(out, 0)} vez"
    handle_close(t)

    mem = memory_create(4096)
    p1 = memory_map(mem, true)
    p2 = memory_map(mem, false)
    buffer_set_byte(p1, 100, 42)
    Print "memoria compartida: #{buffer_get_byte(p2, 100)}"
    memory_unmap(p1)
    memory_unmap(p2)

    handle_close(b)
    handle_close(k)
    handle_close(rv)
    m = channel_receive(a)
    e = channel_error()
    Print "cerrado: #{e} #{dashos_error_text(e)}"
    e = channel_send(mem, "x")
    Print "tipo: #{e} #{dashos_error_text(e)}"
    handle_close(mem)
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="dashos_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`channel_create()`](#channel_create) | Int | Un canal nuevo: uno de sus dos lados (el otro, channel_other); o un error negativo |  |
| [`channel_error()`](#channel_error) | Int | El error del último channel_receive (0: ninguno; -4: el otro lado se cerró) |  |
| [`channel_handle(i)`](#channel_handle) | Int | La llave i (desde 0) del último mensaje recibido; 0 si no hay |  |
| [`channel_handles()`](#channel_handles) | Int | Cuántas llaves llegaron con el último mensaje recibido |  |
| [`channel_mark()`](#channel_mark) | Int | La marca de la llave que escribió el último mensaje recibido (handle_copy): quién lo mandó; 0 sin marca o el kernel (temporizadores) |  |
| [`channel_other()`](#channel_other) | Int | El otro lado del último channel_create (lo que se escribe en un lado se lee en el otro) |  |
| [`channel_pass(handle)`](#channel_pass) | Int | Mete una llave (con derecho a pasarla) en el siguiente channel_send: sale de este programa; hasta 8 por mensaje; 0, o -1 si ya hay 8 |  |
| [`channel_receive(handle)`](#channel_receive) | String | Espera el siguiente mensaje del canal y lo da como texto; nil si hay un error (channel_error); sus llaves: channel_handles, channel_handle; quién lo mandó: channel_mark |  |
| [`channel_receive_buffer(handle, buffer, max)`](#channel_receive_buffer) | Int | Espera el siguiente mensaje y lo copia en un búfer (max bytes; con 256 basta): su largo o un error negativo |  |
| [`channel_send(handle, text)`](#channel_send) | Int | Manda un texto (hasta 256 bytes) al otro lado del canal, sin esperar: 0 o un error negativo |  |
| [`channel_send_buffer(handle, buffer, length)`](#channel_send_buffer) | Int | Manda length bytes (hasta 256) de un búfer: 0 o un error negativo |  |
| [`dashos_error_text(code)`](#dashos_error_text) | String | Qué quiere decir un error negativo de DashOS, como texto |  |
| [`group_create(bytes)`](#group_create) | Int | Un grupo con un presupuesto de memoria sacado del de este programa: lo que crean sus procesos se cobra ahí: el grupo o un error negativo |  |
| [`group_kill(group)`](#group_kill) | Int | Acaba todos los procesos de un grupo y suelta todo lo que tenía: 0 o un error negativo |  |
| [`group_limit(group)`](#group_limit) | Int | El presupuesto de un grupo en bytes (0: el de este programa), o un error negativo |  |
| [`group_used(group)`](#group_used) | Int | Los bytes que lleva gastados un grupo (0: el de este programa), o un error negativo |  |
| [`handle_close(handle)`](#handle_close) | Int | Cierra una llave (la última de un lado de canal cierra ese lado): 0 o un error negativo |  |
| [`handle_copy(handle, rights, mark)`](#handle_copy) | Int | Una copia de una llave con esos derechos o menos (1 leer, 2 escribir, 4 pasar; sumados) y una marca si no tenía (0: la suya): la llave nueva o un error negativo |  |
| [`handle_revocable(handle)`](#handle_revocable) | Int | Una copia de una llave que se puede retirar (su revocador: handle_revoker): la copia o un error negativo |  |
| [`handle_revoke(revoker)`](#handle_revoke) | Int | Retira la llave de un revocador y las copias hechas de ella: desde entonces no valen: 0 o un error negativo |  |
| [`handle_revoker()`](#handle_revoker) | Int | El revocador del último handle_revocable |  |
| [`memory_create(size)`](#memory_create) | Int | Un objeto de memoria de size bytes (hasta 4 MB), a cero; se puede pasar a otro programa (memoria compartida): su llave o un error negativo |  |
| [`memory_map(handle, writable)`](#memory_map) | Int (dirección) | Proyecta un objeto de memoria en este programa, para buffer_* (writable: true para escribir): el búfer, o 0 |  |
| [`memory_unmap(buffer)`](#memory_unmap) | Int | Quita lo que dio memory_map (el objeto sigue mientras tenga llaves): 0 o un error negativo |  |
| [`process_end()`](#process_end) | Int | Cómo acabó el proceso del último process_wait: 0 salió, 1 lo mataron, 2 falló |  |
| [`process_give(handle)`](#process_give) | Int | Una llave para el siguiente process_start: el programa nuevo las recibe como llaves 1, 2... en este orden; hasta 16; 0, o -1 si ya hay 16 |  |
| [`process_group(group)`](#process_group) | — | El grupo de los siguientes procesos (0: el de este programa) |  |
| [`process_kill(process)`](#process_kill) | Int | Acaba un proceso: 0 o un error negativo |  |
| [`process_start(memory, size)`](#process_start) | Int | Lanza un programa desde el ELF de un objeto de memoria (sus primeros size bytes), con las llaves de process_give: el proceso o un error negativo |  |
| [`process_start_buffer(buffer, length)`](#process_start_buffer) | Int | process_start con un ELF en un búfer (se copia a un objeto de memoria nuevo, hasta 4 MB) |  |
| [`process_wait(process)`](#process_wait) | Int | Espera a que acabe un proceso: su código de salida (cómo acabó: process_end), o un error negativo |  |
| [`timer_create(handle, first_ms, period_ms)`](#timer_create) | Int | Un temporizador que manda un mensaje al otro lado del canal a los first_ms, y luego cada period_ms (0: una vez); pasos de 10 ms; se para al cerrar su llave: la llave o un error negativo |  |

<a id="channel_create"></a>

#### [`channel_create()`](#dashos_functions_table) → `Int` · [índice](#indice)

Crea un canal y devuelve la llave de uno de sus lados (el otro, `channel_other`), o un error negativo.

Ver también: [`channel_other`](#channel_other), [`channel_send`](#channel_send).

<a id="channel_error"></a>

#### [`channel_error()`](#dashos_functions_table) → `Int` · [índice](#indice)

Devuelve el error del último `channel_receive`: 0 ninguno, -4 el otro lado se cerró.

Ver también: [`channel_receive`](#channel_receive).

<a id="channel_handle"></a>

#### [`channel_handle(i)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `i`: la llave, desde 0.

Devuelve esa llave del último mensaje recibido; 0 si no hay.

Ver también: [`channel_handles`](#channel_handles).

<a id="channel_handles"></a>

#### [`channel_handles()`](#dashos_functions_table) → `Int` · [índice](#indice)

Devuelve cuántas llaves llegaron con el último mensaje recibido.

Ver también: [`channel_handle`](#channel_handle).

<a id="channel_mark"></a>

#### [`channel_mark()`](#dashos_functions_table) → `Int` · [índice](#indice)

Devuelve la marca de la llave con la que se escribió el último mensaje (`handle_copy`): quién lo mandó. 0 sin marca o del núcleo (los temporizadores).

Ver también: [`handle_copy`](#handle_copy).

<a id="channel_other"></a>

#### [`channel_other()`](#dashos_functions_table) → `Int` · [índice](#indice)

Devuelve la llave del otro lado del último `channel_create`.

Ver también: [`channel_create`](#channel_create).

<a id="channel_pass"></a>

#### [`channel_pass(handle)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.

La mete en el siguiente `channel_send`: sale de este programa (hace falta el derecho de pasar). Hasta 8 por mensaje. Devuelve 0, o -1 si ya hay 8.

Ver también: [`channel_send`](#channel_send), [`channel_handles`](#channel_handles).

<a id="channel_receive"></a>

#### [`channel_receive(handle)`](#dashos_functions_table) → `String` · [índice](#indice)

- `handle`: la llave.

Espera el siguiente mensaje y lo devuelve como texto, o `nil` si hubo un error (`channel_error`). Sus llaves, con `channel_handles`; quién lo mandó, con `channel_mark`.

Ver también: [`channel_handles`](#channel_handles), [`channel_mark`](#channel_mark), [`channel_error`](#channel_error).

<a id="channel_receive_buffer"></a>

#### [`channel_receive_buffer(handle, buffer, max)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.
- `buffer`, `max`: dónde y cuánto cabe (con 256 basta).

Espera el siguiente mensaje y lo copia. Devuelve su largo o un error negativo.

Ver también: [`channel_receive`](#channel_receive).

<a id="channel_send"></a>

#### [`channel_send(handle, text)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.
- `text`: hasta 256 bytes.

Lo manda al otro lado sin esperar. Devuelve 0, o un error negativo.

Ver también: [`channel_receive`](#channel_receive).

<a id="channel_send_buffer"></a>

#### [`channel_send_buffer(handle, buffer, length)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.
- `buffer`, `length`: hasta 256 bytes.

Como `channel_send`, con datos binarios. Devuelve 0, o un error negativo.

Ver también: [`channel_send`](#channel_send).

<a id="dashos_error_text"></a>

#### [`dashos_error_text(code)`](#dashos_functions_table) → `String` · [índice](#indice)

- `code`: un error negativo de DashOS.

Devuelve qué quiere decir, como texto.

<a id="group_create"></a>

#### [`group_create(bytes)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `bytes`: el presupuesto, sacado del de este programa.

Un grupo: lo que crean sus procesos se cobra ahí. Devuelve el grupo o un error negativo.

Ver también: [`process_group`](#process_group), [`group_kill`](#group_kill).

<a id="group_kill"></a>

#### [`group_kill(group)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `group`: el grupo.

Acaba todos sus procesos y suelta todo lo que tenía. Devuelve 0, o un error negativo.

Ver también: [`group_create`](#group_create).

<a id="group_limit"></a>

#### [`group_limit(group)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `group`: el grupo; 0 el de este programa.

Devuelve su presupuesto en bytes, o un error negativo.

Ver también: [`group_used`](#group_used).

<a id="group_used"></a>

#### [`group_used(group)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `group`: el grupo; 0 el de este programa.

Devuelve los bytes que lleva gastados, o un error negativo.

Ver también: [`group_limit`](#group_limit).

<a id="handle_close"></a>

#### [`handle_close(handle)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.

La cierra; la última llave de un lado de un canal cierra ese lado. Devuelve 0, o un error negativo.

Ver también: [`handle_copy`](#handle_copy).

<a id="handle_copy"></a>

#### [`handle_copy(handle, rights, mark)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.
- `rights`: los derechos de la copia, iguales o menos: 1 leer, 2 escribir, 4 pasar, sumados.
- `mark`: una marca para la copia si la llave no tenía (0: la suya).

Devuelve la llave nueva o un error negativo.

Ver también: [`channel_mark`](#channel_mark), [`handle_close`](#handle_close).

<a id="handle_revocable"></a>

#### [`handle_revocable(handle)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.

Devuelve una copia que se puede retirar después (su revocador, `handle_revoker`), o un error negativo.

Ver también: [`handle_revoker`](#handle_revoker), [`handle_revoke`](#handle_revoke).

<a id="handle_revoke"></a>

#### [`handle_revoke(revoker)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `revoker`: el revocador.

Retira la llave y todas las copias hechas de ella: desde entonces no valen. Devuelve 0, o un error negativo.

Ver también: [`handle_revocable`](#handle_revocable).

<a id="handle_revoker"></a>

#### [`handle_revoker()`](#dashos_functions_table) → `Int` · [índice](#indice)

Devuelve el revocador del último `handle_revocable`.

Ver también: [`handle_revoke`](#handle_revoke).

<a id="memory_create"></a>

#### [`memory_create(size)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `size`: hasta 4 MB.

Un objeto de memoria a cero, que se puede pasar a otro programa (memoria compartida). Devuelve su llave o un error negativo.

Ver también: [`memory_map`](#memory_map).

<a id="memory_map"></a>

#### [`memory_map(handle, writable)`](#dashos_functions_table) → `Int (dirección)` · [índice](#indice)

- `handle`: la llave.
- `writable`: `true` para escribir.

Lo pone en la memoria de este programa y devuelve un búfer para los `buffer_*`, o 0.

Ver también: [`memory_unmap`](#memory_unmap), [`buffer_get_byte`](#buffer_get_byte).

<a id="memory_unmap"></a>

#### [`memory_unmap(buffer)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `buffer`: lo que dio `memory_map`.

Lo quita; el objeto sigue mientras tenga llaves. Devuelve 0, o un error negativo.

Ver también: [`memory_map`](#memory_map).

<a id="process_end"></a>

#### [`process_end()`](#dashos_functions_table) → `Int` · [índice](#indice)

Devuelve cómo acabó el proceso del último `process_wait`: 0 salió, 1 lo mataron, 2 falló.

Ver también: [`process_wait`](#process_wait).

<a id="process_give"></a>

#### [`process_give(handle)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: la llave.

Una llave para el siguiente `process_start`: el programa nuevo las recibe como llaves 1, 2... en este orden. Hasta 16. Devuelve 0, o -1 si ya hay 16.

Ver también: [`process_start`](#process_start).

<a id="process_group"></a>

#### [`process_group(group)`](#dashos_functions_table) · [índice](#indice)

- `group`: el grupo de los siguientes procesos; 0 el de este programa.

Ver también: [`group_create`](#group_create).

<a id="process_kill"></a>

#### [`process_kill(process)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `process`: el proceso.

Lo acaba. Devuelve 0, o un error negativo.

Ver también: [`process_wait`](#process_wait).

<a id="process_start"></a>

#### [`process_start(memory, size)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `memory`: un objeto de memoria con el programa (ELF).
- `size`: sus primeros bytes que lo forman.

Lo lanza con las llaves de `process_give`. Devuelve el proceso o un error negativo.

Ver también: [`process_wait`](#process_wait), [`process_start_buffer`](#process_start_buffer).

<a id="process_start_buffer"></a>

#### [`process_start_buffer(buffer, length)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `buffer`, `length`: el ELF, hasta 4 MB.

Como `process_start`, con el programa en un búfer.

Ver también: [`process_start`](#process_start).

<a id="process_wait"></a>

#### [`process_wait(process)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `process`: el proceso.

Espera a que acabe y devuelve su código de salida (cómo acabó, `process_end`), o un error negativo.

Ver también: [`process_end`](#process_end).

<a id="timer_create"></a>

#### [`timer_create(handle, first_ms, period_ms)`](#dashos_functions_table) → `Int` · [índice](#indice)

- `handle`: un lado de un canal.
- `first_ms`: cuándo llega el primer mensaje.
- `period_ms`: cada cuánto los siguientes; 0 una sola vez. En pasos de 10 ms.

Un temporizador que manda mensajes al otro lado del canal; se para al cerrar su llave. Devuelve la llave o un error
negativo.

Ver también: [`channel_receive`](#channel_receive).

[Volver al índice](#indice)

<a id="debugger_functions"></a>

### Depurador (el programa depurado, con dash --debug)

Para escribir un depurador en Dash, como el de Forja: cargar otro programa compilado con `dash --debug`, ponerle
puntos de parada, ir línea a línea y mirar sus variables.

**El flujo:**

1. `dbg_start(programa, argumentos)`: lo carga en un proceso propio, en pausa antes de su primera línea.
2. `dbg_break(fichero, línea)`: los puntos de parada.
3. `dbg_continue()`, `dbg_step()`, `dbg_next()` o `dbg_out()`: lo ponen en marcha, y `dbg_wait` espera a que pare
   o acabe (con MUI, `dbg_signal` con `mui_wait_event_signals`).
4. Parado: `dbg_file`, `dbg_line` y `dbg_function` dicen dónde; `dbg_frames` y `dbg_frame_*`, la pila de llamadas;
   `dbg_vars`, `dbg_var_*` y `dbg_value`, las variables, y `dbg_set` las cambia.
5. Al acabar (`dbg_state()` 4), `dbg_rc` y `dbg_output`.

Solo hay un programa depurado a la vez. Las llamadas se numeran desde la de la parada: 0 donde paró, 1 la que la
llamó...

**Ejemplo** (`dashc/tests/depurar/basico.dash`, que también es un test: se prueba con los demás):

```dash
# El depurador: cargar un programa en pausa, un punto de parada, seguir hasta él, dónde está, registros y memoria,
# seguir hasta el final con su salida y su código; y un programa sin --debug.

Main
    if not dbg_start("DH0:depurado", "")
        Print "error: #{dbg_error()}"
    end
    Print "estado: #{dbg_state()}"
    ok = dbg_break("depurado.dash", 10)
    no = dbg_break("depurado.dash", 2)
    Print "punto: #{ok} #{no}"
    dbg_continue()
    e = dbg_wait(10000)
    f = dbg_file()
    es = str_ends(f, "depurado.dash")
    Print "parado: #{e} #{dbg_function()} #{dbg_line()} #{es}"
    pc = dbg_reg(16)
    # la parada: un TRAP #15 en el 68000, un bl en PowerPC
    op = dbg_peek(pc, 2)
    Print "pc en la línea: #{op == 0x4E4F or op >> 10 == 18}"
    s = dbg_output()
    Print "salida hasta aquí: [#{str_trim(s)}]"
    dbg_unbreak("depurado.dash", 10)
    dbg_continue()
    e = dbg_wait(10000)
    Print "acabado: #{e} #{dbg_rc()}"
    Print str_trim(dbg_output())
    ok = dbg_start("DH0:sin_debug", "")
    Print "sin debug: #{ok} [#{dbg_error()}]"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="debugger_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`dbg_break(file, line)`](#dbg_break) | Bool | Un punto de parada en esa línea de ese fichero ("prog.dash": el final de su ruta): falso si la línea no tiene código |  |
| [`dbg_continue()`](#dbg_continue) | Bool | Sigue (desde el principio o una parada) hasta un punto de parada o el final |  |
| [`dbg_end(ms)`](#dbg_end) | Bool | Acaba el programa (Ctrl-C y, en su siguiente línea, su final de siempre): verdadero si acabó en ms |  |
| [`dbg_error()`](#dbg_error) | String | Por qué falló el último dbg_start |  |
| [`dbg_file()`](#dbg_file) | String | El fichero de la línea donde paró el programa (su ruta entera) |  |
| [`dbg_frame_file(i)`](#dbg_frame_file) | String | El fichero de la llamada i (su ruta entera) |  |
| [`dbg_frame_function(i)`](#dbg_frame_function) | String | La función de la llamada i: 0 donde paró, 1 la que la llamó... |  |
| [`dbg_frame_line(i)`](#dbg_frame_line) | Int | La línea donde está la llamada i: 0 donde paró, 1 la de la llamada en la que la llamó... |  |
| [`dbg_frames()`](#dbg_frames) | Int | Cuántas llamadas hay abiertas donde paró: 1 en Main, 2 en una función que llamó Main... (0 si no está parado) |  |
| [`dbg_function()`](#dbg_function) | String | La función donde paró el programa ("Main", "Punto.mover"...) |  |
| [`dbg_global_name(g)`](#dbg_global_name) | String | El nombre de la global g (desde 0) |  |
| [`dbg_globals()`](#dbg_globals) | Int | Cuántas variables globales tiene el programa |  |
| [`dbg_line()`](#dbg_line) | Int | La línea donde paró el programa (0 si no está parado) |  |
| [`dbg_next()`](#dbg_next) | Bool | Sigue hasta la línea siguiente de esta función (o de la que la llamó) |  |
| [`dbg_out()`](#dbg_out) | Bool | Sigue hasta que la función vuelve: la línea siguiente de la que la llamó |  |
| [`dbg_output()`](#dbg_output) | String | Lo que ha escrito el programa hasta ahora (salida y salida de errores) |  |
| [`dbg_pause()`](#dbg_pause) | Bool | Para el programa que corre en la siguiente línea que ejecute |  |
| [`dbg_peek(addr, size)`](#dbg_peek) | Int | 1, 2 o 4 bytes de memoria en addr, sin signo |  |
| [`dbg_rc()`](#dbg_rc) | Int | El código de retorno del programa acabado |  |
| [`dbg_reg(n)`](#dbg_reg) | Int | Un registro del programa parado: 0-7 d0-d7, 8-15 a0-a7, 16 el PC |  |
| [`dbg_set(i, expr, value)`](#dbg_set) | String | Cambia el valor de expr en la llamada i (como en dbg_value: una variable o global, con .campo y [n] detrás) por value, un texto: un Int o Char (3, -1, $FF), un Bool (true, false), un Fixed o un Float (1.5); "" si se cambió, y si no, el porqué (un String, un Double o un objeto no se cambian) |  |
| [`dbg_signal()`](#dbg_signal) | Int | La señal que recibe el depurador cuando el programa para o acaba (para mui_wait_event_signals) |  |
| [`dbg_start(program, args)`](#dbg_start) | Bool | Carga un programa compilado con dash --debug y lo lanza en un proceso propio, en pausa antes de su primera línea (se ponen los puntos de parada y luego dbg_continue): falso si no pudo (dbg_error dice por qué) |  |
| [`dbg_state()`](#dbg_state) | Int | El programa depurado: 0 ninguno, 1 en pausa antes de empezar, 2 corriendo, 3 parado en una línea, 4 acabado |  |
| [`dbg_step()`](#dbg_step) | Bool | Sigue hasta la línea siguiente, entrando en las funciones a las que llama |  |
| [`dbg_unbreak(file, line)`](#dbg_unbreak) | Bool | Quita el punto de parada de esa línea |  |
| [`dbg_value(i, expr)`](#dbg_value) | String | El valor de expr en la llamada i, como texto: una variable de esa llamada o una global, con .campo y [n] detrás ("p.hijos[0].x"): 3, "hola", Punto(x: 3, y: 4), [1, 2], nil; "? " y el porqué si no se puede |  |
| [`dbg_value_type(i, expr)`](#dbg_value_type) | String | El tipo de expr en la llamada i ("" si no se puede) |  |
| [`dbg_var_name(i, k)`](#dbg_var_name) | String | El nombre de la variable k (desde 0) de la llamada i |  |
| [`dbg_var_type(i, k)`](#dbg_var_type) | String | El tipo de la variable k de la llamada i, como en Dash ("Int", "[String]", "Punto") |  |
| [`dbg_vars(i)`](#dbg_vars) | Int | Cuántas variables ve la llamada i: sus parámetros y las variables declaradas antes de su línea |  |
| [`dbg_wait(ms)`](#dbg_wait) | Int | Espera a que el programa pare o acabe, como mucho ms (0: sin tope): su estado |  |

<a id="dbg_break"></a>

#### [`dbg_break(file, line)`](#debugger_functions_table) → `Bool` · [índice](#indice)

- `file`: el fichero, por el final de su ruta: `"juego.dash"`.
- `line`: la línea.

Pone un punto de parada. Devuelve `false` si esa línea no tiene código (un comentario, una línea vacía).

Ver también: [`dbg_unbreak`](#dbg_unbreak), [`dbg_continue`](#dbg_continue).

<a id="dbg_continue"></a>

#### [`dbg_continue()`](#debugger_functions_table) → `Bool` · [índice](#indice)

Sigue, desde el principio o desde una parada, hasta un punto de parada o el final. Devuelve `false` si no hay un programa en pausa o parado. No espera: `dbg_wait`.

Ver también: [`dbg_step`](#dbg_step), [`dbg_wait`](#dbg_wait).

<a id="dbg_end"></a>

#### [`dbg_end(ms)`](#debugger_functions_table) → `Bool` · [índice](#indice)

- `ms`: cuánto esperar como mucho.

Acaba el programa: le manda Ctrl-C y, en su siguiente línea, sale con su limpieza de siempre. Devuelve `true` si
acabó a tiempo.

Ver también: [`dbg_rc`](#dbg_rc).

<a id="dbg_error"></a>

#### [`dbg_error()`](#debugger_functions_table) → `String` · [índice](#indice)

Devuelve por qué falló el último `dbg_start`.

Ver también: [`dbg_start`](#dbg_start).

<a id="dbg_file"></a>

#### [`dbg_file()`](#debugger_functions_table) → `String` · [índice](#indice)

Devuelve el fichero, con su ruta entera, de la línea donde paró.

Ver también: [`dbg_line`](#dbg_line).

<a id="dbg_frame_file"></a>

#### [`dbg_frame_file(i)`](#debugger_functions_table) → `String` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...

Devuelve el fichero de esa llamada, con su ruta entera.

Ver también: [`dbg_frame_line`](#dbg_frame_line).

<a id="dbg_frame_function"></a>

#### [`dbg_frame_function(i)`](#debugger_functions_table) → `String` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...

Devuelve la función de esa llamada.

Ver también: [`dbg_frame_line`](#dbg_frame_line).

<a id="dbg_frame_line"></a>

#### [`dbg_frame_line(i)`](#debugger_functions_table) → `Int` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...

Devuelve la línea donde está esa llamada.

Ver también: [`dbg_frame_file`](#dbg_frame_file).

<a id="dbg_frames"></a>

#### [`dbg_frames()`](#debugger_functions_table) → `Int` · [índice](#indice)

Devuelve cuántas llamadas hay abiertas donde paró: 1 en `Main`, 2 en una función que llamó `Main`...; 0 si no está parado.

Ver también: [`dbg_frame_function`](#dbg_frame_function).

<a id="dbg_function"></a>

#### [`dbg_function()`](#debugger_functions_table) → `String` · [índice](#indice)

Devuelve la función donde paró: `"Main"`, `"Punto.mover"`.

Ver también: [`dbg_frames`](#dbg_frames).

<a id="dbg_global_name"></a>

#### [`dbg_global_name(g)`](#debugger_functions_table) → `String` · [índice](#indice)

- `g`: la global, desde 0.

Devuelve su nombre.

Ver también: [`dbg_globals`](#dbg_globals).

<a id="dbg_globals"></a>

#### [`dbg_globals()`](#debugger_functions_table) → `Int` · [índice](#indice)

Devuelve cuántas variables globales tiene el programa.

Ver también: [`dbg_global_name`](#dbg_global_name).

<a id="dbg_line"></a>

#### [`dbg_line()`](#debugger_functions_table) → `Int` · [índice](#indice)

Devuelve la línea donde paró; 0 si no está parado.

Ver también: [`dbg_file`](#dbg_file), [`dbg_function`](#dbg_function).

<a id="dbg_next"></a>

#### [`dbg_next()`](#debugger_functions_table) → `Bool` · [índice](#indice)

Sigue hasta la línea siguiente de esta función, sin entrar en las que llama (o hasta la que la llamó si acaba). Devuelve `false` si no hay un programa en pausa o parado. No espera: `dbg_wait`.

Ver también: [`dbg_step`](#dbg_step).

<a id="dbg_out"></a>

#### [`dbg_out()`](#debugger_functions_table) → `Bool` · [índice](#indice)

Sigue hasta que la función vuelve: la línea siguiente de la que la llamó. Devuelve `false` si no hay un programa en pausa o parado. No espera: `dbg_wait`.

Ver también: [`dbg_step`](#dbg_step).

<a id="dbg_output"></a>

#### [`dbg_output()`](#debugger_functions_table) → `String` · [índice](#indice)

Devuelve todo lo que el programa ha escrito hasta ahora, su salida y sus errores.

Ver también: [`dbg_rc`](#dbg_rc).

<a id="dbg_pause"></a>

#### [`dbg_pause()`](#debugger_functions_table) → `Bool` · [índice](#indice)

Para el programa en marcha en la siguiente línea que ejecute. Devuelve `false` si no estaba corriendo.

Ver también: [`dbg_continue`](#dbg_continue).

<a id="dbg_peek"></a>

#### [`dbg_peek(addr, size)`](#debugger_functions_table) → `Int` · [índice](#indice)

- `addr`: la dirección.
- `size`: 1, 2 o 4 bytes.

Devuelve lo que hay en la memoria, sin signo.

Ver también: [`dbg_reg`](#dbg_reg).

<a id="dbg_rc"></a>

#### [`dbg_rc()`](#debugger_functions_table) → `Int` · [índice](#indice)

Devuelve el código de retorno del programa acabado.

Ver también: [`dbg_output`](#dbg_output).

<a id="dbg_reg"></a>

#### [`dbg_reg(n)`](#debugger_functions_table) → `Int` · [índice](#indice)

- `n`: 0 a 7 los registros d0 a d7, 8 a 15 a0 a a7, 16 el contador de programa.

Devuelve ese registro del programa parado.

Ver también: [`dbg_peek`](#dbg_peek).

<a id="dbg_set"></a>

#### [`dbg_set(i, expr, value)`](#debugger_functions_table) → `String` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...
- `expr`: como en `dbg_value`: una variable de esa llamada o una global, con `.campo` y `[n]` detrás.
- `value`: el valor nuevo, como texto: un `Int` o `Char` (`"3"`, `"-1"`, `"$FF"`, `"0x10"`), un `Bool` (`"true"`,
  `"false"`), un `Fixed` o un `Float` (`"1.5"`).

Cambia ese valor en el programa parado; al seguir, el programa usa el nuevo. Devuelve `""` si lo cambió y, si no, el
porqué. Un `String`, un `Double` o un objeto no se cambian: son memoria del programa y el depurador no puede darle
una suya.

Ver también: [`dbg_value`](#dbg_value).

<a id="dbg_signal"></a>

#### [`dbg_signal()`](#debugger_functions_table) → `Int` · [índice](#indice)

Devuelve la señal que recibe el depurador cuando el programa para o acaba, para `mui_wait_event_signals`.

Ver también: [`dbg_wait`](#dbg_wait), [`mui_wait_event_signals`](#mui_wait_event_signals).

<a id="dbg_start"></a>

#### [`dbg_start(program, args)`](#debugger_functions_table) → `Bool` · [índice](#indice)

- `program`: el ejecutable, compilado con `dash --debug`.
- `args`: sus argumentos, como en el Shell.

Lo carga y lo deja en pausa antes de su primera línea, para poner los puntos de parada. Devuelve `false` si no
pudo; `dbg_error` dice por qué (un programa sin `--debug`, por ejemplo).

Ver también: [`dbg_break`](#dbg_break), [`dbg_continue`](#dbg_continue), [`dbg_error`](#dbg_error).

<a id="dbg_state"></a>

#### [`dbg_state()`](#debugger_functions_table) → `Int` · [índice](#indice)

Devuelve cómo está el programa: 0 no hay ninguno, 1 en pausa antes de empezar, 2 corriendo, 3 parado en una línea, 4 acabado.

Ver también: [`dbg_wait`](#dbg_wait).

<a id="dbg_step"></a>

#### [`dbg_step()`](#debugger_functions_table) → `Bool` · [índice](#indice)

Sigue hasta la línea siguiente, entrando en las funciones a las que llama. Devuelve `false` si no hay un programa en pausa o parado. No espera: `dbg_wait`.

Ver también: [`dbg_next`](#dbg_next), [`dbg_out`](#dbg_out).

<a id="dbg_unbreak"></a>

#### [`dbg_unbreak(file, line)`](#debugger_functions_table) → `Bool` · [índice](#indice)

- `file`, `line`: como en `dbg_break`.

Quita ese punto de parada.

Ver también: [`dbg_break`](#dbg_break).

<a id="dbg_value"></a>

#### [`dbg_value(i, expr)`](#debugger_functions_table) → `String` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...
- `expr`: una variable de esa llamada o una global, con `.campo` y `[n]` detrás: `"p.hijos[0].x"`.

Devuelve su valor como texto: `3`, `"hola"`, `Punto(x: 3, y: 4)`, `[1, 2]`, `nil`. Si no se puede, `"? "` y el
porqué.

Ver también: [`dbg_value_type`](#dbg_value_type), [`dbg_vars`](#dbg_vars).

<a id="dbg_value_type"></a>

#### [`dbg_value_type(i, expr)`](#debugger_functions_table) → `String` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...
- `expr`: como en `dbg_value`.

Devuelve su tipo; `""` si no se puede.

Ver también: [`dbg_value`](#dbg_value).

<a id="dbg_var_name"></a>

#### [`dbg_var_name(i, k)`](#debugger_functions_table) → `String` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...
- `k`: la variable, desde 0.

Devuelve su nombre.

Ver también: [`dbg_var_type`](#dbg_var_type).

<a id="dbg_var_type"></a>

#### [`dbg_var_type(i, k)`](#debugger_functions_table) → `String` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...
- `k`: la variable.

Devuelve su tipo como se escribe en Dash: `"Int"`, `"[String]"`, `"Punto"`.

Ver también: [`dbg_var_name`](#dbg_var_name).

<a id="dbg_vars"></a>

#### [`dbg_vars(i)`](#debugger_functions_table) → `Int` · [índice](#indice)

- `i`: la llamada: 0 donde paró, 1 la que la llamó...

Devuelve cuántas variables ve: sus parámetros y las declaradas antes de su línea.

Ver también: [`dbg_var_name`](#dbg_var_name), [`dbg_value`](#dbg_value).

<a id="dbg_wait"></a>

#### [`dbg_wait(ms)`](#debugger_functions_table) → `Int` · [índice](#indice)

- `ms`: cuánto esperar como mucho; 0 sin tope.

Espera a que el programa pare o acabe y devuelve su estado, como `dbg_state`.

Ver también: [`dbg_state`](#dbg_state).

[Volver al índice](#indice)

<a id="system_functions"></a>

### Sistema y memoria

La memoria del Amiga, esperar, números al azar y lo más cercano a la máquina: leer y escribir direcciones de memoria.

**Memoria.** El Amiga tiene memoria chip, la única que ven los chips de vídeo y sonido (imágenes, sprites,
sonidos), y memoria fast, solo para el procesador. `mem_*` dicen cuánta hay. Los textos, listas y structs de Dash
salen de un pool que se libera solo al acabar; los búferes, las arenas y `amiga_alloc` no: hay que liberarlos.

**Esperar.** `time_delay` cuenta en tics de 1/50 de segundo y no gasta CPU mientras espera. `wait_vblank` espera al
siguiente fotograma de la pantalla, para animar a su ritmo.

**Lo peligroso.** `peek_*` y `poke_*` leen y escriben cualquier dirección: escribir donde no se debe cuelga el
Amiga. `retain` y `release` tocan el contador de referencias que Dash lleva solo: equivocarse libera un objeto que
se sigue usando.

**Ejemplo** (`tests/test_doc_sistema.dash`, que también es un test: se prueba con los demás):

```dash
# Sistema y memoria: cuánta memoria hay, números al azar repetibles, una arena y esperar.

Main
    Print "chip libre de la total: #{mem_chip_free() <= mem_chip_total()}"

    random_seed(1234)
    a = random_range(1, 6)
    b = random_range(1, 6)
    random_seed(1234)                          # la misma semilla, la misma serie
    iguales = random_range(1, 6) == a and random_range(1, 6) == b
    Print "dados iguales con la misma semilla: #{iguales}"
    bien = true
    i = 0
    while i < 200
        d = random_range(-3, 3)
        if d < -3 or d > 3
            bien = false
        end
        i = i + 1
    end
    Print "dentro del rango: #{bien}, y con max <= min: #{random_range(7, 2)}"

    ar = arena_new(100)
    p1 = arena_alloc(ar, 5)                    # se alinea a 4: ocupa 8
    p2 = arena_alloc(ar, 4)
    poke_long(p2, 0x12345678)
    Print "arena: #{arena_used(ar)} usados, #{arena_available(ar)} libres"
    arena_free(ar)                             # las arenas no se liberan solas

    time_delay(10)                             # una quinta parte de un segundo
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="system_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`amiga_alloc(size)`](#amiga_alloc) | Int | size bytes para estructuras de AmigaOS (@amiga struct), a cero: AllocMem(MEMF_PUBLIC \| MEMF_CLEAR) en el Amiga, memoria de la caja Amiga (por debajo de 4 GB) en DashOS; 0 si no hay memoria |  |
| [`amiga_free(addr, size)`](#amiga_free) | — | Devuelve lo que dio amiga_alloc (con el mismo tamaño) |  |
| [`arena_alloc(arena, size)`](#arena_alloc) | Int | Pide memoria de una arena (muy rápido) |  |
| [`arena_available(arena)`](#arena_available) | Int | Los bytes libres de una arena |  |
| [`arena_free(arena)`](#arena_free) | — | Libera una arena y toda su memoria |  |
| [`arena_new(size)`](#arena_new) | Int | Crea una arena (memoria que se reparte por orden) de ese tamaño en bytes |  |
| [`arena_reset(arena)`](#arena_reset) | — | Vacía una arena (reusa la memoria sin liberarla) |  |
| [`arena_used(arena)`](#arena_used) | Int | Los bytes usados de una arena |  |
| [`debug_break()`](#debug_break) | — | Para en el depurador del emulador UAE (en un Amiga de verdad no hace nada; tools/emu_run.py --debug) |  |
| [`mem_chip_free()`](#mem_chip_free) | Int | La memoria chip libre |  |
| [`mem_chip_total()`](#mem_chip_total) | Int | El tamaño de la memoria chip en bytes (libre y en uso: AvailMem con MEMF_TOTAL) |  |
| [`mem_fast_free()`](#mem_fast_free) | Int | La memoria fast libre |  |
| [`mem_fast_total()`](#mem_fast_total) | Int | El tamaño de la memoria fast en bytes (libre y en uso: AvailMem con MEMF_TOTAL) |  |
| [`mem_puddle(bytes)`](#mem_puddle) | Bool | El tamaño de los charcos del pool de memoria (de 1 KB a 1 MB; 4 KB si no); solo antes de pedir memoria |  |
| [`mem_total()`](#mem_total) | Int | La memoria libre, chip y fast (la que queda, no el tamaño de la RAM) |  |
| [`mem_trim()`](#mem_trim) | Int | Devuelve al sistema los charcos de bloques pequeños y medianos (hasta 2 KB) que están del todo libres y ordena los demás; los bytes devueltos |  |
| [`peek_byte(addr)`](#peek_byte) | Int | Lee un byte de una dirección de memoria |  |
| [`peek_long(addr)`](#peek_long) | Int | Lee un long (32 bits) de una dirección de memoria |  |
| [`peek_word(addr)`](#peek_word) | Int | Lee un word (16 bits) de una dirección de memoria |  |
| [`poke_byte(addr, value)`](#poke_byte) | — | Escribe un byte en una dirección de memoria |  |
| [`poke_long(addr, value)`](#poke_long) | — | Escribe un long (32 bits) en una dirección de memoria |  |
| [`poke_word(addr, value)`](#poke_word) | — | Escribe un word (16 bits) en una dirección de memoria |  |
| [`random()`](#random) | Int | Un número al azar |  |
| [`random_range(min, max)`](#random_range) | Int | Un número al azar entre min y max (los dos incluidos) |  |
| [`random_seed(seed)`](#random_seed) | — | Pone la semilla de los números al azar |  |
| [`refcount(obj)`](#refcount) | Int | El contador de referencias de un objeto |  |
| [`release(obj)`](#release) | — | Quita una referencia a mano (libera el objeto si llega a 0) |  |
| [`retain(obj)`](#retain) | — | Suma una referencia a mano |  |
| [`time_delay(ticks)`](#time_delay) | — | Espera tics (50 por segundo) |  |
| [`time_delay_ms(ms)`](#time_delay_ms) | — | Espera milisegundos (de 20 en 20: lo que dura un tic) |  |
| [`wait_blit()`](#wait_blit) | — | Espera a que acabe el blitter |  |
| [`wait_vblank()`](#wait_vblank) | — | Espera al retrazado vertical |  |

<a id="amiga_alloc"></a>

#### [`amiga_alloc(size)`](#system_functions_table) → `Int` · [índice](#indice)

- `size`: cuántos bytes.

Memoria a cero para estructuras de AmigaOS (`@amiga struct`) que se pasan al sistema. Devuelve la dirección, o 0
sin memoria. Se devuelve con `amiga_free` y el mismo tamaño; no se libera sola.

Ver también: [`amiga_free`](#amiga_free), [`buffer_alloc`](#buffer_alloc).

<a id="amiga_free"></a>

#### [`amiga_free(addr, size)`](#system_functions_table) · [índice](#indice)

- `addr`: lo que dio `amiga_alloc`.
- `size`: el mismo tamaño que se pidió.

Ver también: [`amiga_alloc`](#amiga_alloc).

<a id="arena_alloc"></a>

#### [`arena_alloc(arena, size)`](#system_functions_table) → `Int` · [índice](#indice)

- `arena`: la arena de `arena_new`.
- `size`: cuántos bytes.

Devuelve la dirección de un trozo nuevo, o 0 si ya no cabe. Los trozos van alineados a 4 bytes. Tras un
`arena_reset` traen lo que hubiera antes: no vienen a cero. No se liberan sueltos: se vacía toda la arena.

Ver también: [`arena_reset`](#arena_reset), [`arena_available`](#arena_available).

<a id="arena_available"></a>

#### [`arena_available(arena)`](#system_functions_table) → `Int` · [índice](#indice)

- `arena`: la arena de `arena_new`.

Devuelve cuántos bytes quedan.

Ver también: [`arena_used`](#arena_used).

<a id="arena_free"></a>

#### [`arena_free(arena)`](#system_functions_table) · [índice](#indice)

- `arena`: la arena de `arena_new`.

Devuelve su memoria al sistema.

Ver también: [`arena_new`](#arena_new).

<a id="arena_new"></a>

#### [`arena_new(size)`](#system_functions_table) → `Int` · [índice](#indice)

- `size`: cuántos bytes.

Crea una arena: un bloque de memoria que se reparte por orden, muy deprisa, y se vacía de golpe. Para muchos datos
pequeños que viven lo mismo (un fotograma, un nivel). Devuelve la arena, o 0 sin memoria. Hay que liberarla con
`arena_free`.

Ver también: [`arena_alloc`](#arena_alloc), [`arena_reset`](#arena_reset), [`arena_free`](#arena_free).

<a id="arena_reset"></a>

#### [`arena_reset(arena)`](#system_functions_table) · [índice](#indice)

- `arena`: la arena de `arena_new`.

La vacía: lo pedido ya no vale y se vuelve a repartir desde el principio.

Ver también: [`arena_alloc`](#arena_alloc).

<a id="arena_used"></a>

#### [`arena_used(arena)`](#system_functions_table) → `Int` · [índice](#indice)

- `arena`: la arena de `arena_new`.

Devuelve cuántos bytes se han repartido.

Ver también: [`arena_available`](#arena_available).

<a id="debug_break"></a>

#### [`debug_break()`](#system_functions_table) · [índice](#indice)

Para el programa en el depurador del emulador (`tools/emu_run.py --debug`). En un Amiga de verdad, o en un emulador
sin ese depurador, no hace nada.

<a id="mem_chip_free"></a>

#### [`mem_chip_free()`](#system_functions_table) → `Int` · [índice](#indice)

Devuelve los bytes de memoria chip libres ahora.

Ver también: [`mem_chip_total`](#mem_chip_total), [`mem_fast_free`](#mem_fast_free).

<a id="mem_chip_total"></a>

#### [`mem_chip_total()`](#system_functions_table) → `Int` · [índice](#indice)

Devuelve el tamaño de la memoria chip en bytes, libre y en uso: algo menos de 2 MB en un A1200.

Ver también: [`mem_chip_free`](#mem_chip_free).

<a id="mem_fast_free"></a>

#### [`mem_fast_free()`](#system_functions_table) → `Int` · [índice](#indice)

Devuelve los bytes de memoria fast libres ahora; 0 en un Amiga sin fast.

Ver también: [`mem_fast_total`](#mem_fast_total), [`mem_chip_free`](#mem_chip_free).

<a id="mem_fast_total"></a>

#### [`mem_fast_total()`](#system_functions_table) → `Int` · [índice](#indice)

Devuelve el tamaño de la memoria fast en bytes, libre y en uso.

Ver también: [`mem_fast_free`](#mem_fast_free).

<a id="mem_puddle"></a>

#### [`mem_puddle(bytes)`](#system_functions_table) → `Bool` · [índice](#indice)

- `bytes`: el tamaño de cada trozo que Dash pide al sistema para su memoria, de 1 KB a 1 MB; 4 KB si no se dice.

Solo vale antes de que el programa pida memoria: la primera línea de `Main`. Trozos grandes van mejor con muchos
datos; pequeños, en un Amiga con poca memoria. Devuelve `false` si ya es tarde o el tamaño no vale.

Ver también: [`mem_trim`](#mem_trim).

<a id="mem_total"></a>

#### [`mem_total()`](#system_functions_table) → `Int` · [índice](#indice)

Devuelve los bytes libres sumando chip y fast. Es lo que queda, no el tamaño de la memoria.

Ver también: [`mem_chip_free`](#mem_chip_free).

<a id="mem_trim"></a>

#### [`mem_trim()`](#system_functions_table) → `Int` · [índice](#indice)

Devuelve al sistema los bloques de memoria pequeña y mediana de Dash (hasta 2 KB) que han quedado del todo libres.
Devuelve cuántos bytes devolvió. Útil tras soltar muchos datos en un programa que sigue en marcha.

También ordena los bloques libres que quedan: los nuevos salen primero de los charcos más llenos, y los de los casi
vacíos quedan en reserva. Así esos charcos acaban vacíos y una llamada posterior los devuelve. Conviene llamarla de
vez en cuando, por ejemplo cada pocos segundos.

Ver también: [`mem_puddle`](#mem_puddle).

<a id="peek_byte"></a>

#### [`peek_byte(addr)`](#system_functions_table) → `Int` · [índice](#indice)

- `addr`: la dirección.

Devuelve el byte que hay en ella, de 0 a 255.

Ver también: [`poke_byte`](#poke_byte), [`buffer_get_byte`](#buffer_get_byte).

<a id="peek_long"></a>

#### [`peek_long(addr)`](#system_functions_table) → `Int` · [índice](#indice)

- `addr`: la dirección, par.

Devuelve los 32 bits que hay en ella.

Ver también: [`poke_long`](#poke_long).

<a id="peek_word"></a>

#### [`peek_word(addr)`](#system_functions_table) → `Int` · [índice](#indice)

- `addr`: la dirección, par.

Devuelve los 16 bits que hay en ella. En un 68000, una dirección impar es un error de la CPU.

Ver también: [`poke_word`](#poke_word).

<a id="poke_byte"></a>

#### [`poke_byte(addr, value)`](#system_functions_table) · [índice](#indice)

- `addr`: la dirección.
- `value`: el byte.

Lo escribe ahí. Una dirección equivocada cuelga el Amiga.

Ver también: [`peek_byte`](#peek_byte).

<a id="poke_long"></a>

#### [`poke_long(addr, value)`](#system_functions_table) · [índice](#indice)

- `addr`: la dirección, par.
- `value`: los 32 bits.

Ver también: [`peek_long`](#peek_long).

<a id="poke_word"></a>

#### [`poke_word(addr, value)`](#system_functions_table) · [índice](#indice)

- `addr`: la dirección, par.
- `value`: los 16 bits.

Ver también: [`peek_word`](#peek_word).

<a id="random"></a>

#### [`random()`](#system_functions_table) → `Int` · [índice](#indice)

Devuelve un número al azar de 0 a 32767. La serie es siempre la misma si no se cambia la semilla:
`random_seed(time_ms())` al empezar da una distinta cada vez.

Ver también: [`random_range`](#random_range), [`random_seed`](#random_seed).

<a id="random_range"></a>

#### [`random_range(min, max)`](#system_functions_table) → `Int` · [índice](#indice)

- `min`, `max`: los extremos, los dos incluidos.

Devuelve un número al azar entre ellos: `random_range(1, 6)` es un dado. Con `max` menor o igual que `min`
devuelve `min`. Para rangos de más de 32768 números, no salen todos.

Ver también: [`random`](#random), [`random_seed`](#random_seed).

<a id="random_seed"></a>

#### [`random_seed(seed)`](#system_functions_table) · [índice](#indice)

- `seed`: la semilla.

Con la misma semilla sale la misma serie de números.

Ver también: [`random`](#random).

<a id="refcount"></a>

#### [`refcount(obj)`](#system_functions_table) → `Int` · [índice](#indice)

- `obj`: una lista o un struct.

Devuelve cuántas referencias tiene: cuántas variables, campos o listas lo guardan. Para buscar fugas de memoria;
`./dash --memcheck` lo hace mejor.

Ver también: [`retain`](#retain), [`release`](#release).

<a id="release"></a>

#### [`release(obj)`](#system_functions_table) · [índice](#indice)

- `obj`: el objeto.

Le quita una referencia; si llega a 0, lo libera. Solo para deshacer un `retain`.

Ver también: [`retain`](#retain).

<a id="retain"></a>

#### [`retain(obj)`](#system_functions_table) · [índice](#indice)

- `obj`: el objeto.

Le suma una referencia, para que no se libere aunque Dash crea que nadie lo usa: por ejemplo, si solo lo guarda
código en C. Cada `retain` necesita su `release`.

Ver también: [`release`](#release), [`refcount`](#refcount).

<a id="time_delay"></a>

#### [`time_delay(ticks)`](#system_functions_table) · [índice](#indice)

- `ticks`: cuántos tics; hay 50 por segundo (`time_delay(50)` es un segundo).

Espera sin gastar CPU: los demás programas siguen.

Ver también: [`time_delay_ms`](#time_delay_ms), [`wait_vblank`](#wait_vblank).

<a id="time_delay_ms"></a>

#### [`time_delay_ms(ms)`](#system_functions_table) · [índice](#indice)

- `ms`: cuántos milisegundos.

Como `time_delay`, en milisegundos, de 20 en 20: menos de 20 no espera nada.

Ver también: [`time_delay`](#time_delay).

<a id="wait_blit"></a>

#### [`wait_blit()`](#system_functions_table) · [índice](#indice)

Espera a que el blitter acabe lo que está haciendo. Los builtins de Dash ya esperan cuando hace falta; sirve para
código propio que lee memoria que el blitter está escribiendo.

<a id="wait_vblank"></a>

#### [`wait_vblank()`](#system_functions_table) · [índice](#indice)

Espera al siguiente retrazado vertical: 50 veces por segundo en PAL, 60 en NTSC. En el bucle de un juego, una
espera por vuelta lo hace ir al ritmo de la pantalla. Con `screen_flip` no hace falta.

Ver también: [`screen_flip`](#screen_flip), [`time_delay`](#time_delay).

[Volver al índice](#indice)

<a id="sysprog_functions"></a>

### Sistema y programa

El programa y el sistema que lo rodea: la hora, el procesador, las librerías, ejecutar órdenes, variables de
entorno, ARexx y listas de lo que hay en marcha (puertos, tareas, asignaciones).

**Ejecutar órdenes.** `run_command` ejecuta y espera, con la salida de la orden en la del programa. `run_capture`
la recoge en un texto. `run_start` hace lo mismo sin esperar, para que la ventana siga respondiendo; después
`run_ready` y `run_finish`.

**ARexx.** `rexx_send` manda una orden al puerto de otro programa y espera su respuesta. Para que otros programas
manden órdenes al propio: `rexx_port`, `rexx_get` y `rexx_reply` (con MUI, `mui_app_rexx` es más cómodo).

**Listas.** `ports_read`, `tasks_read` y `assigns_read` leen una foto de lo que hay ahora y devuelven cuántos;
las funciones de cada uno los dan por número, desde 0, hasta la siguiente lectura.

**Ejemplo** (`tests/test_doc_sysprog.dash`, que también es un test: se prueba con los demás):

```dash
# Sistema y programa: el procesador, una librería, ejecutar una orden y recoger lo que escribe, una variable de
# entorno y las asignaciones.

Main
    cpu = cpu_model()                              # 68000 en un A500, 68020 en un A1200...
    Print "exec.library 40 o más: #{library_version("exec.library") >= 40}"

    salida = run_capture("Echo hola", 5000)
    Print "la orden dijo: #{str_trim(salida)}, código #{run_rc()}"

    env_set("DashPrueba", "azul", false)           # en ENV:, sin guardar en ENVARC:
    Print "variable: " + env_get("DashPrueba")
    file_delete("ENV:DashPrueba")

    hay_c = false
    n = assigns_read()
    i = 0
    while i < n
        if assign_name(i) == "C"
            hay_c = true
        end
        i = i + 1
    end
    Print "hay C:: #{hay_c}"
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="sysprog_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`assign_name(i)`](#assign_name) | String | El nombre de la asignación i del último assigns_read, sin los dos puntos |  |
| [`assign_path(i)`](#assign_path) | String | Adónde apunta la asignación i: un cajón ("Workbench:C"), varios separados por ";", o el nombre que buscará una diferida o no ligada |  |
| [`assigns_read()`](#assigns_read) | Int | Lee las asignaciones (C:, LIBS:, las de Assign): cuántas, para assign_name y assign_path, hasta el siguiente assigns_read |  |
| [`build_date()`](#build_date) | String | La fecha en que se compiló el programa, "2026-10-28" |  |
| [`build_time()`](#build_time) | String | La hora en que se compiló el programa, "20:45:10" |  |
| [`chipset_model()`](#chipset_model) | String | El chipset: "AGA", "ECS" u "OCS" |  |
| [`clock_days()`](#clock_days) | Int | Los días desde el 1 de enero de 1978 según el reloj del sistema (el ds_Days de DateStamp) |  |
| [`console_flush()`](#console_flush) | — | Saca ya lo que Print dejó en el búfer de la salida (una línea de progreso sin su final) |  |
| [`cpu_model()`](#cpu_model) | Int | El procesador: 68000, 68010, 68020, 68030, 68040 o 68060 |  |
| [`env_get(name)`](#env_get) | String | Una variable de entorno (de la Shell del programa y si no, de ENV:), hasta su primer fin de línea; "" si no existe |  |
| [`env_get_text(name)`](#env_get_text) | String | Una variable de entorno con todas sus líneas (sin el fin de línea de la última); "" si no existe |  |
| [`env_set(name, value, save)`](#env_set) | Bool | Pone una variable en ENV: (con save verdadero, también en ENVARC:, para que siga tras reiniciar); falso si no pudo |  |
| [`fpu_model()`](#fpu_model) | Int | La FPU: 68881, 68882, 68040 o 68060 (la del procesador); 0 si no hay |  |
| `int_server_add(intb, func, data)` | Int | Pone f(datos) en una cadena de interrupciones de exec (AddIntServer): 5 VBlank, 4 copper, 3 CIA-A, 13 CIA-B. f corre en la interrupción: una asm func, o código de Dash que solo hace cuentas y peek/poke (ni Print, ni textos ni listas). Se quita sola al salir. El servidor, o 0 |  |
| `int_server_remove(server)` | — | Quita de su cadena un servidor de int_server_add |  |
| [`library_revision(name)`](#library_revision) | Int | La revisión de una librería (el 3 de 47.3), como library_version; -1 si no está |  |
| [`library_version(name)`](#library_version) | Int | La versión de una librería ("muimaster.library"), cargándola si no está en memoria; -1 si no está |  |
| [`locale_language()`](#locale_language) | String | El primer idioma preferido del usuario en las preferencias de Locale ("español"); "" si no hay |  |
| [`mem_fast_largest()`](#mem_fast_largest) | Int | El bloque de memoria fast libre más grande, en bytes (0 sin fast); en el escritorio, como mem_largest |  |
| [`mem_largest()`](#mem_largest) | Int | El bloque de memoria libre más grande, chip o fast, en bytes |  |
| [`notify(title, text)`](#notify) | Bool | Un aviso para el escritorio, con el nombre del programa: a la barra de Trasfondo por ARexx (puerto TRASFONDO) o, sin ella, a su lista (ENV:Trasfondo.avisos), que enseña al arrancar. False si no llegó a ninguno de los dos |  |
| [`os_name()`](#os_name) | String | El sistema en el que corre el programa: "AmigaOS", "DashOS", "Linux", "Windows" o "macOS" |  |
| [`port_name(i)`](#port_name) | String | El nombre del puerto i (desde 0) del último ports_read |  |
| [`ports_read()`](#ports_read) | Int | Lee los nombres de los puertos públicos abiertos (los de ARexx entre ellos): cuántos, para port_name, hasta el siguiente ports_read |  |
| [`program_exit(rc)`](#program_exit) | — | Acaba el programa ya con ese código de retorno (5 aviso, 10 error, 20 fallo), tras la limpieza de siempre: ventanas, ficheros y memoria |  |
| [`program_path()`](#program_path) | String | La ruta entera del programa ("Work:Tachyon/Tachyon"), desde un Shell o desde el Workbench |  |
| [`resident_version(name)`](#resident_version) | Int | La versión de un módulo residente del sistema (FindResident: "MorphOS" dice que el programa corre en MorphOS); -1 si no hay |  |
| [`rexx_get()`](#rexx_get) | String | La siguiente orden que llegó al puerto de rexx_port ("" si ninguna): espera su rexx_reply (el siguiente rexx_get la contesta con RC 0) |  |
| [`rexx_port(name)`](#rexx_port) | Bool | Abre el puerto ARexx propio del programa con ese nombre ("ADDRESS NOMBRE" desde ARexx): false si ya hay uno, o sin rexxsyslib.library. Sus órdenes, con rexx_get |  |
| [`rexx_rc()`](#rexx_rc) | Int | El RC del último rexx_send o rexx_send_wait: 0 bien, 5, 10, 20... los del programa; -1 si no existe el puerto, -2 sin rexxsyslib.library, -3 si no contestó a tiempo |  |
| [`rexx_reply(rc, result)`](#rexx_reply) | — | Contesta la orden de rexx_get: rc (0 bien, 5, 10, 20) y, con 0, result como RESULT ("": ninguno) |  |
| [`rexx_send(port, command)`](#rexx_send) | String | Manda una orden ARexx al puerto público de otro programa ("MULTIVIEW.1"; "REXX": ejecutar un script) y espera la respuesta: su RESULT ("" si no hay), el RC en rexx_rc(). No al puerto del propio programa: se esperaría a sí mismo |  |
| [`rexx_send_wait(port, command, ms)`](#rexx_send_wait) | String | Como rexx_send, pero espera ms milisegundos como mucho (0: no espera): si no contesta a tiempo, "" y rexx_rc() -3. Dash recoge y libera la respuesta tardía |  |
| [`rexx_signal()`](#rexx_signal) | Int | La máscara de señal del puerto de rexx_port (0 sin él): mui_wait_event_signals(rexx_signal()) despierta cuando llega una orden ARexx (Tachyon D84) |  |
| [`run_break(run)`](#run_break) | — | Manda Ctrl-C a un run_start que sigue en marcha (y otra vez cada segundo hasta que acaba) |  |
| [`run_capture(command, timeout_ms)`](#run_capture) | String | Ejecuta una orden y espera a que acabe: lo que escribió, con su código de retorno en run_rc(). Con timeout_ms mayor que 0, al pasar ese tiempo la orden recibe Ctrl-C (y otra vez cada segundo hasta que acaba). Solo su salida: AmigaOS no da canal de errores a una orden lanzada así (el stderr de un programa en C va a la consola; dashc escribe sus errores por su salida en el Amiga) |  |
| [`run_command(command)`](#run_command) | Int | Ejecuta una orden y espera a que acabe, con su salida en la del programa: su código de retorno, -1 si no pudo empezar |  |
| [`run_finish(run)`](#run_finish) | String | Lo que escribió un run_start, como run_capture (espera si sigue en marcha), y lo olvida |  |
| [`run_rc()`](#run_rc) | Int | El código de retorno del último run_capture o run_finish: el de la orden, -1 si no pudo empezar, -2 si se le acabó el tiempo |  |
| [`run_ready(run)`](#run_ready) | Bool | Verdadero cuando un run_start ha acabado (no espera; también aplica el tope de tiempo) |  |
| [`run_start(command, timeout_ms)`](#run_start) | Int | run_capture sin esperar: un número para run_ready, run_break y run_finish, 0 si no pudo empezar. El programa espera al acabar a las que no terminó |  |
| [`task_entry_cli(i)`](#task_entry_cli) | Int | El número de Shell de la tarea i (el que da Status, para Break), 0 si no es un proceso de Shell |  |
| [`task_entry_command(i)`](#task_entry_command) | String | La orden que ejecuta un proceso de Shell del último tasks_read ("" si ninguna) |  |
| [`task_entry_name(i)`](#task_entry_name) | String | El nombre de la tarea i del último tasks_read ("Shell Process", "input.device"...) |  |
| [`task_entry_priority(i)`](#task_entry_priority) | Int | La prioridad de la tarea i del último tasks_read |  |
| [`task_entry_state(i)`](#task_entry_state) | String | El estado de la tarea i: "running" (el programa), "ready" o "waiting" |  |
| [`task_priority(n)`](#task_priority) | Int | Pone la prioridad del programa (-128 a 127; el Shell da 0): la que tenía |  |
| [`tasks_read()`](#tasks_read) | Int | Lee las tareas y procesos del sistema (el programa, el primero): cuántos, para las task_entry_, hasta el siguiente tasks_read |  |
| [`time_unix()`](#time_unix) | Int | El reloj del sistema en segundos desde el 1 de enero de 1970 (para fechas de HTTP y cookies) |  |
| `vblank_server(func, data)` | Int | int_server_add en el VBlank (50 veces por segundo en PAL): f(datos) en cada imagen |  |
| [`wb_open(path)`](#wb_open) | Bool | Abre un cajón, un programa o un proyecto como un doble clic en su icono (workbench.library 44, OS 3.5+); false si no pudo |  |

<a id="assign_name"></a>

#### [`assign_name(i)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve su nombre, sin los dos puntos.

Ver también: [`assign_path`](#assign_path).

<a id="assign_path"></a>

#### [`assign_path(i)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve adónde apunta: un cajón (`"Workbench:C"`), varios separados por `;`, o el nombre que buscará una asignación diferida.

Ver también: [`assign_name`](#assign_name).

<a id="assigns_read"></a>

#### [`assigns_read()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Lee las asignaciones (`C:`, `LIBS:`, las de `Assign`) y devuelve cuántas hay.

Ver también: [`assign_name`](#assign_name).

<a id="build_date"></a>

#### [`build_date()`](#sysprog_functions_table) → `String` · [índice](#indice)

Devuelve la fecha en que se compiló el programa: `"2026-10-28"`.

Ver también: [`build_time`](#build_time).

<a id="build_time"></a>

#### [`build_time()`](#sysprog_functions_table) → `String` · [índice](#indice)

Devuelve la hora en que se compiló: `"20:45:10"`.

Ver también: [`build_date`](#build_date).

<a id="chipset_model"></a>

#### [`chipset_model()`](#sysprog_functions_table) → `String` · [índice](#indice)

Devuelve el chipset del Amiga: `"AGA"` (A1200, A4000, CD32), `"ECS"` (A500+, A600, A3000) u `"OCS"` (los primeros
A500 y A2000). Un A500 con Agnus de ECS y Denise antigua da `"ECS"`. Para avisar antes de abrir una pantalla de 256
colores en un Amiga que no puede.

Ver también: [`cpu_model`](#cpu_model), [`fpu_model`](#fpu_model).

<a id="clock_days"></a>

#### [`clock_days()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve los días desde el 1 de enero de 1978, la fecha cero del Amiga, según el reloj del sistema.

Ver también: [`time_unix`](#time_unix).

<a id="console_flush"></a>

#### [`console_flush()`](#sysprog_functions_table) · [índice](#indice)

Saca ya lo que `Print` dejó en el búfer de la salida: para una línea de progreso que se escribe a trozos.

Ver también: [`console_write`](#console_write).

<a id="cpu_model"></a>

#### [`cpu_model()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve el procesador: 68000, 68010, 68020, 68030, 68040 o 68060.

Ver también: [`fpu_model`](#fpu_model).

<a id="env_get"></a>

#### [`env_get(name)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `name`: el nombre: `"Language"`, `"Forja/ejecutables"`.

Devuelve su valor, de la Shell del programa o de `ENV:`, hasta el primer fin de línea; `""` si no existe.

Ver también: [`env_set`](#env_set), [`env_get_text`](#env_get_text).

<a id="env_get_text"></a>

#### [`env_get_text(name)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `name`: el nombre, como en `env_get`.

Devuelve el valor entero, con todas sus líneas (sin el fin de línea de la última, el que deja `echo`); `""` si no existe.

Ver también: [`env_get`](#env_get), [`env_set`](#env_set).

<a id="env_set"></a>

#### [`env_set(name, value, save)`](#sysprog_functions_table) → `Bool` · [índice](#indice)

- `name`: el nombre; con `/` va en un cajón de `ENV:`.
- `value`: el valor.
- `save`: `true` lo guarda también en `ENVARC:`, para que siga tras reiniciar.

Devuelve `false` si no pudo.

Ver también: [`env_get`](#env_get).

<a id="fpu_model"></a>

#### [`fpu_model()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve el coprocesador matemático: 68881, 68882, 68040 o 68060 (el del procesador); 0 si no hay.

Ver también: [`cpu_model`](#cpu_model).

<a id="library_revision"></a>

#### [`library_revision(name)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `name`: el nombre de la librería.

Devuelve su revisión (el 3 de 47.3), o -1.

Ver también: [`library_version`](#library_version).

<a id="library_version"></a>

#### [`library_version(name)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `name`: el nombre de la librería: `"muimaster.library"`.

Devuelve su versión, cargándola del disco si no está en memoria, o -1 si no está instalada. Para avisar antes de
usar algo que necesita una versión concreta.

Ver también: [`library_revision`](#library_revision).

<a id="locale_language"></a>

#### [`locale_language()`](#sysprog_functions_table) → `String` · [índice](#indice)

Devuelve el primer idioma de las preferencias de Locale del usuario (`"español"`), o `""` si no hay.

<a id="mem_fast_largest"></a>

#### [`mem_fast_largest()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve el bloque de memoria fast libre más grande: lo más grande que cabe en la fast de una vez. 0 en un Amiga sin
fast. En el escritorio y en DashOS, lo mismo que `mem_largest`.

La memoria del programa (textos, listas, `buffer_alloc`) sale de la fast cuando la hay. Si se acaba, sale de la chip
solo mientras quede libre una reserva para la pantalla y el sonido: la cuarta parte de la chip, 2 MB como mucho. Si
no cabe, da `nil`. Antes de pedir algo grande se puede mirar aquí si cabe.

Ver también: [`mem_largest`](#mem_largest), [`mem_fast_free`](#mem_fast_free).

<a id="mem_largest"></a>

#### [`mem_largest()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve el bloque de memoria libre más grande, chip o fast. Lo más grande que se puede pedir de una vez.

Ver también: [`mem_total`](#mem_total).

<a id="notify"></a>

#### [`notify(title, text)`](#sysprog_functions_table) → `Bool` · [índice](#indice)

- `title`: el título del aviso.
- `text`: el texto.

Manda un aviso al escritorio, con el nombre del programa: a la barra de Trasfondo si está en marcha; si no, a su
lista, que enseña al arrancar. Devuelve `false` si no llegó a ninguno de los dos.

<a id="os_name"></a>

#### [`os_name()`](#sysprog_functions_table) → `String` · [índice](#indice)

Devuelve el sistema en el que corre el programa: `"AmigaOS"` en un Amiga, `"DashOS"`, y en el escritorio `"Linux"`,
`"Windows"` o `"macOS"`. Para lo que solo conviene en un sitio: Tachyon baja Font Awesome (700 KB) solo fuera del
Amiga.

Ver también: [`cpu_model`](#cpu_model), [`chipset_model`](#chipset_model).

<a id="port_name"></a>

#### [`port_name(i)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve el nombre de ese puerto del último `ports_read`.

Ver también: [`ports_read`](#ports_read).

<a id="ports_read"></a>

#### [`ports_read()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Lee los nombres de los puertos públicos abiertos (los de ARexx entre ellos) y devuelve cuántos hay.

Ver también: [`port_name`](#port_name).

<a id="program_exit"></a>

#### [`program_exit(rc)`](#sysprog_functions_table) · [índice](#indice)

- `rc`: el código de retorno: 0 bien, 5 aviso, 10 error, 20 fallo.

Acaba el programa ya, desde cualquier sitio, con la limpieza de siempre: cierra ventanas y ficheros y devuelve la
memoria. Un script del Shell puede mirar el código con `If WARN` o `If ERROR`.

<a id="program_path"></a>

#### [`program_path()`](#sysprog_functions_table) → `String` · [índice](#indice)

Devuelve la ruta entera del programa (`"Work:Juegos/Nave"`), arranque desde el Shell o desde el Workbench.

<a id="resident_version"></a>

#### [`resident_version(name)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `name`: el nombre de un módulo residente.

Devuelve su versión, o -1. `resident_version("MorphOS")` mayor que 0 dice que el programa corre en MorphOS.

Ver también: [`library_version`](#library_version).

<a id="rexx_get"></a>

#### [`rexx_get()`](#sysprog_functions_table) → `String` · [índice](#indice)

Devuelve la siguiente orden que llegó al puerto de `rexx_port`, o `""` si ninguna. No espera. Quien la mandó espera
la respuesta: `rexx_reply` (si no, el siguiente `rexx_get` la contesta con RC 0).

Ver también: [`rexx_reply`](#rexx_reply), [`rexx_signal`](#rexx_signal).

<a id="rexx_port"></a>

#### [`rexx_port(name)`](#sysprog_functions_table) → `Bool` · [índice](#indice)

- `name`: el nombre del puerto, en mayúsculas.

Abre el puerto ARexx del programa: desde ARexx, `ADDRESS NOMBRE`. Devuelve `false` si ese nombre ya existe o falta
`rexxsyslib.library`. Las órdenes se leen con `rexx_get`.

Ver también: [`rexx_get`](#rexx_get), [`rexx_reply`](#rexx_reply).

<a id="rexx_rc"></a>

#### [`rexx_rc()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve el RC del último `rexx_send` o `rexx_send_wait`: 0 bien, 5, 10, 20 los del programa; -1 si no existe el puerto, -2 sin `rexxsyslib.library`, -3 si no contestó a tiempo.

Ver también: [`rexx_send`](#rexx_send), [`rexx_send_wait`](#rexx_send_wait).

<a id="rexx_reply"></a>

#### [`rexx_reply(rc, result)`](#sysprog_functions_table) · [índice](#indice)

- `rc`: 0 bien, 5 aviso, 10 error, 20 fallo.
- `result`: con `rc` 0, el RESULT que recibe quien la mandó; `""` ninguno.

Ver también: [`rexx_get`](#rexx_get).

<a id="rexx_send"></a>

#### [`rexx_send(port, command)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `port`: el puerto ARexx de otro programa (`"MULTIVIEW.1"`); `"REXX"` ejecuta un script.
- `command`: la orden.

La manda y espera la respuesta. Devuelve su RESULT (`""` si no hay); el RC, en `rexx_rc()`. No al puerto del propio
programa: se esperaría a sí mismo.

Ver también: [`rexx_rc`](#rexx_rc), [`rexx_send_wait`](#rexx_send_wait), [`ports_read`](#ports_read).

<a id="rexx_send_wait"></a>

#### [`rexx_send_wait(port, command, ms)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `port`: el puerto ARexx de otro programa.
- `command`: la orden.
- `ms`: cuántos milisegundos espera la respuesta como mucho; 0 = no espera.

Como `rexx_send`, pero sin quedarse colgado si el otro programa no contesta: pasado ese tiempo devuelve `""` y
`rexx_rc()` da -3. La orden sigue en el otro programa: cuando conteste, Dash recoge y libera su respuesta (en el
siguiente `rexx_send` o `rexx_send_wait`, o al acabar). Si el programa acaba antes, el mensaje se queda en memoria
para que la respuesta tardía no escriba en memoria liberada.

Ver también: [`rexx_send`](#rexx_send), [`rexx_rc`](#rexx_rc).

<a id="rexx_signal"></a>

#### [`rexx_signal()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve la máscara de la señal que recibe el programa cuando llega una orden al puerto de `rexx_port`, o 0 si no lo
ha abierto. Sirve para esperar órdenes sin gastar CPU: `mui_wait_event_signals(rexx_signal())` vuelve con 0 al
llegar una, y entonces se leen con `rexx_get`. Se suma a otras máscaras con `|`, como
`task_signal() | rexx_signal()`. Lo pidió Tachyon para su puerto ARexx.

Ver también: [`rexx_port`](#rexx_port), [`rexx_get`](#rexx_get), [`mui_wait_event_signals`](#mui_wait_event_signals).

<a id="run_break"></a>

#### [`run_break(run)`](#sysprog_functions_table) · [índice](#indice)

- `run`: el número de `run_start`.

Le manda Ctrl-C, y otro cada segundo hasta que acaba.

Ver también: [`run_start`](#run_start).

<a id="run_capture"></a>

#### [`run_capture(command, timeout_ms)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `command`: la orden.
- `timeout_ms`: tiempo máximo; al pasarlo la orden recibe Ctrl-C (y otro cada segundo hasta que acaba). 0 = sin
  tope.

La ejecuta, espera y devuelve todo lo que escribió. Su código de retorno, en `run_rc()`. Solo la salida normal:
AmigaOS no da un canal de errores aparte.

Ver también: [`run_rc`](#run_rc), [`run_start`](#run_start).

<a id="run_command"></a>

#### [`run_command(command)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `command`: la orden, como en el Shell: `"Copy RAM:a TO RAM:b"`.

La ejecuta y espera a que acabe; lo que escriba sale en la salida del programa. Devuelve su código de retorno, o -1
si no pudo empezar.

Ver también: [`run_capture`](#run_capture), [`run_start`](#run_start).

<a id="run_finish"></a>

#### [`run_finish(run)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `run`: el número de `run_start`.

Devuelve lo que escribió, como `run_capture`; si sigue en marcha, espera. Hay que llamarla siempre: libera su número.

Ver también: [`run_rc`](#run_rc).

<a id="run_rc"></a>

#### [`run_rc()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve el código de retorno del último `run_capture` o `run_finish`; -1 si no pudo empezar, -2 si se le acabó el tiempo.

Ver también: [`run_capture`](#run_capture).

<a id="run_ready"></a>

#### [`run_ready(run)`](#sysprog_functions_table) → `Bool` · [índice](#indice)

- `run`: el número de `run_start`.

Devuelve `true` cuando ha acabado, sin esperar.

Ver también: [`run_finish`](#run_finish).

<a id="run_start"></a>

#### [`run_start(command, timeout_ms)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `command`, `timeout_ms`: como en `run_capture`.

La empieza sin esperar. Devuelve un número para `run_ready`, `run_break` y `run_finish`, o 0 si no pudo empezar.
Al acabar el programa se espera a las que sigan.

Ver también: [`run_ready`](#run_ready), [`run_finish`](#run_finish).

<a id="task_entry_cli"></a>

#### [`task_entry_cli(i)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve su número de Shell (el que da `Status`, para `Break`); 0 si no es un proceso de Shell.

Ver también: [`tasks_read`](#tasks_read).

<a id="task_entry_command"></a>

#### [`task_entry_command(i)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve la orden que ejecuta un proceso de Shell; `""` si ninguna.

Ver también: [`tasks_read`](#tasks_read).

<a id="task_entry_name"></a>

#### [`task_entry_name(i)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve su nombre: `"Shell Process"`, `"input.device"`.

Ver también: [`tasks_read`](#tasks_read).

<a id="task_entry_priority"></a>

#### [`task_entry_priority(i)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve su prioridad.

Ver también: [`tasks_read`](#tasks_read).

<a id="task_entry_state"></a>

#### [`task_entry_state(i)`](#sysprog_functions_table) → `String` · [índice](#indice)

- `i`: el número, desde 0.

Devuelve su estado: `"running"` (el programa), `"ready"` o `"waiting"`.

Ver también: [`tasks_read`](#tasks_read).

<a id="task_priority"></a>

#### [`task_priority(n)`](#sysprog_functions_table) → `Int` · [índice](#indice)

- `n`: la prioridad nueva, de -128 a 127; el Shell da 0.

Cambia la prioridad del programa y devuelve la que tenía. Con -1, un trabajo largo deja ir fluido a lo demás.

<a id="tasks_read"></a>

#### [`tasks_read()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Lee las tareas y procesos del sistema (el primero, el propio programa) y devuelve cuántos hay.

Ver también: [`task_entry_name`](#task_entry_name).

<a id="time_unix"></a>

#### [`time_unix()`](#sysprog_functions_table) → `Int` · [índice](#indice)

Devuelve la hora del reloj del sistema en segundos desde el 1 de enero de 1970, como las fechas de Internet.

Ver también: [`clock_days`](#clock_days), [`dir_entry_date`](#dir_entry_date).

<a id="wb_open"></a>

#### [`wb_open(path)`](#sysprog_functions_table) → `Bool` · [índice](#indice)

- `path`: un cajón, un programa o un documento.

Lo abre como un doble clic en su icono: un documento se abre con su programa. Necesita AmigaOS 3.5 o más. Devuelve
`false` si el Workbench no aceptó la orden. `true` no asegura que el programa arranque: el Workbench lo lanza después,
por su cuenta, y si falla no se entera quien llamó (se ha visto en CoffinOS con un programa que sí arranca con doble
clic). Para comprobarlo, `window_find` con el título de su ventana; si no arranca, `dir_change` a su cajón y
`run_program`.

Ver también: [`run_command`](#run_command), [`window_find`](#window_find), [`run_program`](#run_program).

[Volver al índice](#indice)

<a id="task_functions"></a>

### Tareas, reloj, traducciones y escritorio

Lo que necesitan los programas que viven en el escritorio, como Trasfondo: trabajo en otro proceso, commodities
para Exchange, el reloj y el idioma del usuario, ficheros vigilados, el fondo del escritorio, y datos del sistema
(discos, red, temperatura, CPU por tarea, ratones USB).

**Tareas.** `task_start(f, arg)` ejecuta una función en otro proceso mientras el programa sigue. La función solo
puede usar números, booleanos y builtins que no den textos ni listas (el compilador lo comprueba): los textos de
Dash no se pueden compartir entre procesos. `task_done` dice si acabó, `task_result` da lo que devolvió y
`task_free` la olvida. En AmigaOS 4 y MorphOS, las tareas de un programa de 68000 van por turnos: una tarea que
calcula sin esperar a nada (`Wait`, la red, un canal...) no deja seguir al programa hasta que acaba.

**Commodities.** `cx_broker` pone el programa en Exchange, `cx_hotkey` le da una tecla rápida y `cx_wait` espera
sus órdenes sin gastar CPU.

**Traducciones.** `tr(n, "texto")` da el texto número `n` del catálogo del programa en el idioma del usuario, o el
de dentro del programa si no hay catálogo (`@catalog` y `tools/catalogo.py`).

**Ejemplo** (`tests/test_doc_tareas.dash`, que también es un test: se prueba con los demás):

```dash
# Tareas y escritorio: un cálculo en otro proceso mientras el programa sigue, una sola copia del programa, el reloj,
# un texto traducible y los discos montados.

# Corre en otro proceso: solo números y builtins que no den textos ni listas
func sumar(hasta: Int) -> Int
    total = 0
    i = 1
    while i <= hasta
        total = total + i
        i = i + 1
    end
    return total
end

Main
    t = task_start(sumar, 1000)
    while not task_done(t)
        time_delay(1)                              # aquí el programa haría otras cosas
    end
    Print "la tarea sumó #{task_result(t)}"
    task_free(t)

    Print "única copia: #{single_instance("DOCTAREAS")}"

    clock_read()
    Print "año válido: #{clock_year() >= 1978 and clock_month() >= 1 and clock_month() <= 12}"
    Print "sin catálogo: " + tr(1, "Hola")

    hay_ram = false
    n = disks_read(2000)
    i = 0
    while i < n
        if str_upper(disk_name(i)) == "RAM DISK"     # "Ram Disk" en OS 3.1, "RAM Disk" en 3.2
            hay_ram = true
        end
        i = i + 1
    end
    Print "RAM montado: #{hay_ram}"
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="task_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`base64_to_file(text, file)`](#base64_to_file) | Int | Escribe en un fichero los bytes de un texto en base64 (sin mirar espacios ni saltos de línea, con relleno = o sin él): los bytes escritos, o -1 si el texto no es base64 (y entonces no hay fichero) o no se puede escribir |  |
| [`break_check()`](#break_check) | Bool | True si llegó un Ctrl-C ("Break" en el Shell, u otra copia: single_instance); se borra. Un programa que lo llama no recibe Ctrl-C en sus bucles: lo atiende él |  |
| [`catalog_language()`](#catalog_language) | String | El idioma del catálogo que se usa ("english"); "" si no hay |  |
| [`catalog_open(name, version)`](#catalog_open) | Bool | Abre otro catálogo ("X.catalog", versión 0: cualquiera) en los idiomas del usuario en vez del que se usa; false si no hay (tr da los textos del propio programa) |  |
| [`clock_day()`](#clock_day) | Int | El día del mes del último clock_read (1 a 31) |  |
| [`clock_hour()`](#clock_hour) | Int | La hora del último clock_read (0 a 23) |  |
| [`clock_minute()`](#clock_minute) | Int | El minuto del último clock_read |  |
| [`clock_month()`](#clock_month) | Int | El mes del último clock_read (1 a 12) |  |
| [`clock_read()`](#clock_read) | — | Toma la fecha y la hora del reloj del sistema: clock_year, clock_month... dan sus partes |  |
| [`clock_second()`](#clock_second) | Int | El segundo del último clock_read |  |
| [`clock_weekday()`](#clock_weekday) | Int | El día de la semana del último clock_read: 0 domingo, 1 lunes ... 6 sábado |  |
| [`clock_year()`](#clock_year) | Int | El año del último clock_read (1978...) |  |
| `cpu_cores()` | Int | Cuántas tareas pueden correr a la vez: los núcleos del ordenador (1 en el Amiga, una CPU) |  |
| [`cpu_sample()`](#cpu_sample) | Int | Toma una muestra: el número de tareas, con la CPU que gastó cada una desde la muestra anterior (o cpu_start), de más a menos; también engancha las tareas empezadas desde entonces |  |
| [`cpu_start()`](#cpu_start) | Bool | Empieza a contar la CPU de cada tarea (los ganchos de cambio de tarea de exec; una tarea con ganchos de otro programa no se cuenta): false sin EClock o antes del OS 2.04 |  |
| [`cpu_stop()`](#cpu_stop) | — | Quita los ganchos de las tareas (al acabar el programa también) |  |
| [`cpu_task_load(i)`](#cpu_task_load) | Int | La CPU de la tarea i de la última muestra, en tanto por mil |  |
| [`cpu_task_name(i)`](#cpu_task_name) | String | El nombre de la tarea i de la última muestra, desde 0 (de un proceso de Shell, su orden) |  |
| [`cpu_total()`](#cpu_total) | Int | La CPU de todas las tareas contadas en la última muestra, en tanto por mil (lo demás es reposo) |  |
| [`cx_broker(name, title, description, priority)`](#cx_broker) | Bool | El programa en Exchange como commodity, con Mostrar y Ocultar, activado (nombre de hasta 23 letras, título y descripción de hasta 39); false sin commodities.library o si ya hay uno con ese nombre. Se quita al acabar el programa |  |
| [`cx_command()`](#cx_command) | Int | La siguiente orden de Exchange o de la tecla rápida: 0 ninguna, 1 ocultar, 2 mostrar, 3 desactivar, 4 activar, 5 quitar, 6 tecla rápida. Desactivar y activar apagan y encienden la commodity (y su tecla) |  |
| [`cx_event_ms()`](#cx_event_ms) | Int | Cuándo fue el último evento que dio cx_command, en ms (para saber si es un doble clic: la diferencia con el anterior) |  |
| [`cx_event_x()`](#cx_event_x) | Int | Dónde estaba el puntero (x, en la pantalla del Workbench) en el último evento que dio cx_command (cx_key_add, cx_watch_add) |  |
| [`cx_event_y()`](#cx_event_y) | Int | Dónde estaba el puntero (y) en el último evento que dio cx_command |  |
| [`cx_hotkey(description)`](#cx_hotkey) | Bool | La tecla rápida de la commodity, según su descripción ("ctrl alt t"): cx_command da 6 al pulsarla; false si la descripción no vale (o no hay cx_broker); "" la quita |  |
| [`cx_key_add(description, n)`](#cx_key_add) | Bool | Una tecla rápida más para la commodity (hasta 64, n de 1 a 64; también un botón del ratón: "rawmouse lalt mouse_leftpress"): cx_command da 100 + n al pulsarla, y el evento no sigue; "" quita la tecla n; false si la descripción no vale (o no hay cx_broker) |  |
| [`cx_wait(ms)`](#cx_wait) | Int | Espera, sin gastar nada, hasta que llegue una orden (la da como cx_command), un Ctrl-C (-1, se borra) o pasen ms milisegundos (0) |  |
| [`cx_watch_add(description, n)`](#cx_watch_add) | Bool | Como cx_key_add, pero el evento sigue también a los demás programas: para mirar clics y teclas sin quitárselos (cx_command da 100 + n) |  |
| [`date_text(format)`](#date_text) | String | La fecha y la hora de ahora como dice format, con el FormatDate de locale.library en el idioma y el país del usuario: %A día, %d-%m-%Y, %b mes, %H:%M:%S... (en inglés sin locale.library) |  |
| [`desktop_canvas(x, y, width, height)`](#desktop_canvas) | Int (dirección) | Una zona del escritorio del Workbench (debajo de la barra de título de la pantalla), detrás de los iconos y sin clics, en modo fondo o no, planar o RTG; x o y negativas: desde el borde derecho o el de abajo (-1 lo toca). 0 si no se puede |  |
| [`desktop_canvas_drawing(x, y, width, height)`](#desktop_canvas_drawing) | Bool | Dentro de la función de dibujo: true si ese rectángulo llega a la parte que se dibuja (toda la zona, o la de desktop_canvas_update_area con lo que repintó el escritorio), para saltarse lo que no se vería. Fuera de ella, siempre true |  |
| [`desktop_canvas_free(canvas)`](#desktop_canvas_free) | — | Vuelve a poner el fondo de escritorio en la zona (al acabar el programa también) |  |
| [`desktop_canvas_on_draw(canvas, func)`](#desktop_canvas_on_draw) | — | La función f(x, y, ancho, alto) que dibuja la zona con gfx_ (desde 0, 0), sobre el fondo de escritorio que hay debajo |  |
| [`desktop_canvas_update(canvas)`](#desktop_canvas_update) | — | Dibuja otra vez la zona ya y enseña lo que cambió, sin tocar los iconos |  |
| [`desktop_canvas_update_area(canvas, x, y, width, height)`](#desktop_canvas_update_area) | — | desktop_canvas_update solo en esa parte de la zona: el dibujo se recorta a ella y solo se compara ella (lo demás se queda como estaba; donde el escritorio se repintó entretanto, también se dibuja) |  |
| [`desktop_canvas_veil(canvas, rgb, alpha)`](#desktop_canvas_veil) | — | El fondo de debajo del dibujo mezclado con rgb (0xRRGGBB) con alpha (0-255; 0: ninguno), una vez y otra solo donde el escritorio lo repinta: como un gfx_blend_rect sobre toda la zona en cada dibujo, sin su coste. Quita los velos de desktop_canvas_veil_rect. Se ve desde el siguiente desktop_canvas_update |  |
| [`desktop_canvas_veil_rect(canvas, x, y, width, height, rgb, alpha)`](#desktop_canvas_veil_rect) | Bool | Un velo más, solo en ese rectángulo, mezclado una vez sobre el de desktop_canvas_veil (que los quita: llamarlo antes): una caja que siempre está. Hasta 16; false si no caben más |  |
| [`disk_free_kb(i)`](#disk_free_kb) | Int | El espacio libre del volumen i en KB; -1 si no contestó a tiempo |  |
| [`disk_kb(i)`](#disk_kb) | Int | El tamaño del volumen i en KB (como lo enseña Info); -1 si no contestó a tiempo |  |
| [`disk_name(i)`](#disk_name) | String | El nombre del volumen i (de 0 a disks_read() - 1) del último disks_read, sin los dos puntos |  |
| [`disks_read(ms)`](#disks_read) | Int | Lee los volúmenes montados (con disco dentro), su tamaño y su espacio libre, preguntando a todos a la vez y esperando como mucho ms milisegundos: cuántos hay. No pide ningún disco |  |
| [`dos_requesters(on)`](#dos_requesters) | — | false: sin requesters de "Inserta el volumen" ni de errores de disco para este programa (la llamada falla en su lugar); true: como antes. Al acabar el programa vuelven |  |
| [`file_changed(n)`](#file_changed) | Bool | True si el fichero vigilado con ese número cambió desde el último file_changed |  |
| [`file_notify(path)`](#file_notify) | Int | Vigila un fichero (puede no existir aún): su número (1 a 8), 0 si no se puede vigilar. cx_wait da 7 cuando cambia; file_changed(n) dice si cambió |  |
| [`file_notify_end(n)`](#file_notify_end) | — | Deja de vigilar ese fichero (al acabar el programa se dejan todos) |  |
| [`file_notify_signal()`](#file_notify_signal) | Int | La señal de los ficheros vigilados, para mui_wait_event_signals (0 antes de un file_notify) |  |
| [`locale_date_order()`](#locale_date_order) | String | El orden de día, mes y año en la fecha corta del usuario: "DMY", "MDY" o "YMD" |  |
| [`locale_decimal_point()`](#locale_decimal_point) | String | Lo que va antes de los decimales en el país del usuario: "," en España, "." en inglés (también sin locale.library) |  |
| [`locale_gmt_offset()`](#locale_gmt_offset) | Int | Cuántos minutos va el reloj del Amiga por delante de GMT (60 en España en invierno), de Locale; 0 sin locale.library. Así guarda git sus horas ("+0100") |  |
| [`locale_group_separator()`](#locale_group_separator) | String | Lo que separa los miles en el país del usuario: "." en España (1.234,5), "," en inglés (1,234.5); puede ser "" |  |
| [`mouse_curve(emitter, factors)`](#mouse_curve) | Bool | La curva de aceleración de un ratón: el emisor 0 es el ratón del Amiga (y todo movimiento que no venga de un ratón USB); si no, uno de usb_hid_emitter. factors: una lista de centésimas (100 = tal cual), la entrada i para un movimiento de i unidades, la última desde ahí (hasta 32); [] la quita. Las fracciones que sobran se guardan. False si input.device no se abre o ya hay 16 emisores |  |
| [`mouse_curve_events(emitter)`](#mouse_curve_events) | Int | Cuántos movimientos ha escalado la curva de un emisor |  |
| [`mouse_curves_off()`](#mouse_curves_off) | — | Quita ya las curvas de input.device (al acabar el programa también); un mouse_curve las vuelve a poner. Bajo el parche de otro programa queda un puente que lo deja pasar todo |  |
| [`mouse_patch_left()`](#mouse_patch_left) | Int | Cuántos puentes quedaron bajo el parche de otro programa en input.device (lo dejan pasar todo, para siempre) |  |
| [`mouse_prefs_accel()`](#mouse_prefs_accel) | Bool | True si está puesta la aceleración del ratón del sistema (preferencias de Input) |  |
| [`mouse_prefs_set(ticks, accel)`](#mouse_prefs_set) | — | Pone la velocidad y la aceleración del ratón del sistema; vuelven a ser como eran al acabar el programa |  |
| [`mouse_prefs_ticks()`](#mouse_prefs_ticks) | Int | La velocidad del ratón del sistema (preferencias de Input): 1 la más rápida, 2, 4 la más lenta |  |
| [`net_driver_bytes_in()`](#net_driver_bytes_in) | Int | Los bytes recibidos por el driver del último net_driver_read (los 32 bits bajos), si net_driver_has_bytes |  |
| [`net_driver_bytes_out()`](#net_driver_bytes_out) | Int | Los bytes enviados por el driver del último net_driver_read, si net_driver_has_bytes |  |
| [`net_driver_has_bytes()`](#net_driver_has_bytes) | Bool | True si el driver del último net_driver_read cuenta bytes (sus paquetes IPv4, IPv6 y ARP): net_driver_bytes_in y net_driver_bytes_out |  |
| [`net_driver_name(i)`](#net_driver_name) | String | El nombre del driver i (de 0 a net_drivers_read() - 1) del último net_drivers_read ("wifipi.device") |  |
| [`net_driver_packets_in()`](#net_driver_packets_in) | Int | Los paquetes recibidos por el driver del último net_driver_read que dio 0 |  |
| [`net_driver_packets_out()`](#net_driver_packets_out) | Int | Los paquetes enviados por el driver del último net_driver_read que dio 0 |  |
| [`net_driver_read(driver, unit, ms)`](#net_driver_read) | Int | Pide a un driver SANA-II en uso sus paquetes de entrada y salida, esperando como mucho ms: los códigos de wifi_read_device (0 leído: net_driver_packets_in, net_driver_packets_out) |  |
| [`net_drivers_read()`](#net_drivers_read) | Int | Lee los drivers de red SANA-II en uso, con cualquier pila TCP/IP (los de DEVS:Networks que algo tiene abiertos): cuántos |  |
| [`net_if_bytes_in(i)`](#net_if_bytes_in) | Int | Los bytes recibidos por la interfaz i (los 32 bits bajos: la diferencia entre dos lecturas son los bytes de entretanto, aunque pase de 2 GB) |  |
| [`net_if_bytes_out(i)`](#net_if_bytes_out) | Int | Los bytes enviados por la interfaz i (los 32 bits bajos, como net_if_bytes_in) |  |
| [`net_if_name(i)`](#net_if_name) | String | El nombre de la interfaz i (de 0 a net_ifs_read() - 1) del último net_ifs_read |  |
| [`net_if_up(i)`](#net_if_up) | Bool | True si la interfaz i está levantada (conectada) |  |
| [`net_ifs_read()`](#net_ifs_read) | Int | Lee las interfaces de red de Roadshow (también lo0), su estado y sus bytes: cuántas hay; -1 sin pila TCP/IP o con una que no lo dice (AmiTCP, Miami) |  |
| [`pistorm_temperature()`](#pistorm_temperature) | Int | La temperatura de la Raspberry Pi de una PiStorm (Emu68), en décimas de grado Celsius (523: 52,3), de su firmware por el mailbox.resource de Emu68; -1 sin Emu68 |  |
| [`program_relaunch()`](#program_relaunch) | — | Al acabar el programa, lo vuelve a empezar (después de todo lo de su final, también el puerto de single_instance) como empezó: desde el Workbench (3.5+: con su icono) o desde un Shell con sus argumentos. Para actualizarse |  |
| [`program_version()`](#program_version) | String | El nombre y la versión del programa de @version ("Trasfondo 0.7"); "" sin ella |  |
| [`run_program(command)`](#run_program) | Bool | Empieza una orden ("SYS:Prefs/Font", "\"Work:Mi Prog\" arg") en otro proceso sin esperar, con su entrada y su salida en NIL:; false si no pudo empezar |  |
| [`single_instance(name)`](#single_instance) | Bool | Una sola copia a la vez: false si corre otra copia del programa (un puerto público con ese nombre), que recibe un Ctrl-C; si no, true (el puerto es del programa hasta que acaba) |  |
| [`task_done(task)`](#task_done) | Bool | True cuando la función ha acabado (no espera) |  |
| [`task_free(task)`](#task_free) | — | Olvida la tarea (la espera si sigue en marcha); al acabar, el programa espera a las que queden |  |
| [`task_result(task)`](#task_result) | Int | Una copia de lo que devolvió la función, en la memoria de quien la pide (la espera si no ha acabado); de un Task[R], un R |  |
| [`task_set_priority(task, priority)`](#task_set_priority) | — | Cambia la prioridad de una tarea en marcha, respecto a la del programa como en task_start_with (a -1 no corre nunca mientras otro programa calcula a 0); en un escritorio no cambia nada |  |
| [`task_signal()`](#task_signal) | Int | La máscara de señal que cada tarea envía al programa cuando acaba su función (para mui_wait_event_signals); 0 si no queda ninguna libre |  |
| [`task_start(func, arg)`](#task_start) | Int | Ejecuta f(valor) en otra tarea con su propia memoria: una función de Dash (el valor y el resultado viajan copiados: números, textos, listas, diccionarios, structs; sin globales, ventanas ni builtins sin revisar para tareas, el compilador lo comprueba) o una de C (@extern, @native: f(arg: Int) -> Int; malloc/free sí, textos y listas de Dash no); 128 KB de pila, la prioridad del programa: la tarea (un Task[R], R lo que devuelve f), o 0 |  |
| [`task_start_with(func, arg, stack, priority)`](#task_start_with) | Int | task_start con su pila en bytes (0: 128 KB) y su prioridad respecto a la del programa (-1: solo corre cuando el programa espera) |  |
| [`tooltype(name, default)`](#tooltype) | String | Un tooltype del programa: desde el Shell, el argumento NOMBRE=valor (también NOMBRE="a b"); si no (o desde el Workbench), el tooltype del icono de proyecto con el que se abrió (uno de WBStartup, por ejemplo) y, si no está ahí, el del icono del programa; default si no está en ninguno |  |
| [`tr(id, text)`](#tr) | String | El texto número id del catálogo del programa (@catalog) en el idioma del usuario; text (el del propio programa) sin catálogo, sin ese número o sin locale.library |  |
| [`usb_hid_emitter(i)`](#usb_hid_emitter) | Int | El emisor del dispositivo USB i: el número de la tarea de hid.class que envía sus movimientos, para mouse_curve |  |
| [`usb_hid_kind(i)`](#usb_hid_kind) | Int | Qué es el dispositivo USB i: 1 ratón, 2 teclado, 0 otra cosa (muchos trackpads) |  |
| [`usb_hid_maker(i)`](#usb_hid_maker) | String | El fabricante del dispositivo USB i |  |
| [`usb_hid_name(i)`](#usb_hid_name) | String | El nombre del producto del dispositivo USB i (de 0 a usb_hid_read() - 1) del último usb_hid_read |  |
| [`usb_hid_product(i)`](#usb_hid_product) | Int | El ProductID del dispositivo USB i |  |
| [`usb_hid_read()`](#usb_hid_read) | Int | Lee los dispositivos USB (cada interfaz) que lleva la hid.class de Poseidon: cuántos; -1 sin poseidon.library 4 |  |
| [`usb_hid_vendor(i)`](#usb_hid_vendor) | Int | El VendorID del dispositivo USB i |  |
| [`wb_let_close()`](#wb_let_close) | Bool | Cuando otro programa cierra la pantalla del Workbench (VisualPrefs, Plumage: para aplicar sus cambios), este recibe un Ctrl-C y, cuando ha acabado, sin ventanas ni bloqueos allí, la pantalla se cierra; cuando vuelve a estar abierta, el programa empieza otra vez como con program_relaunch. false sin screennotify.library: entonces la pantalla no se cierra mientras el programa tenga una ventana |  |
| [`wifi_noise()`](#wifi_noise) | Int | El nivel de ruido del último wifi_read que dio 0, en dBm |  |
| [`wifi_read(interface, ms)`](#wifi_read) | Int | Pide al driver SANA-II de una interfaz de Roadshow su señal WiFi, esperando como mucho ms milisegundos: 0 leída (wifi_signal, wifi_noise), 1 no contestó a tiempo, 2 el driver no lo dice, 3 no hay esa interfaz, 4 el driver da un error (desconectado), 5 la pila tiene el driver solo para ella, -1 sin Roadshow |  |
| [`wifi_read_device(driver, unit, ms)`](#wifi_read_device) | Int | Como wifi_read, preguntando directamente a un driver SANA-II en uso ("wifipi.device", unidad 0), con cualquier pila TCP/IP: 0 leída, 1 no contestó a tiempo, 2 el driver no lo dice, 3 no hay ese driver en uso, 4 desconectado, 5 la pila lo tiene solo para ella |  |
| [`wifi_signal()`](#wifi_signal) | Int | El nivel de señal del último wifi_read que dio 0, en dBm (-30 muy bueno, -90 muy malo) |  |

<a id="base64_to_file"></a>

#### [`base64_to_file(text, file)`](#task_functions_table) → `Int` · [índice](#indice)

- `text`: el texto en base64; los espacios y saltos de línea no cuentan.
- `file`: el fichero que se escribe.

Devuelve los bytes escritos, o -1 si el texto no es base64 (y entonces no se crea el fichero) o no se puede escribir.

<a id="break_check"></a>

#### [`break_check()`](#task_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si llegó un Ctrl-C (`Break` en el Shell, u otra copia del programa con `single_instance`), y lo borra. Para un bucle largo que se pueda parar.

Ver también: [`single_instance`](#single_instance).

<a id="catalog_language"></a>

#### [`catalog_language()`](#task_functions_table) → `String` · [índice](#indice)

Devuelve el idioma del catálogo en uso (`"english"`), o `""` si no hay.

Ver también: [`tr`](#tr).

<a id="catalog_open"></a>

#### [`catalog_open(name, version)`](#task_functions_table) → `Bool` · [índice](#indice)

- `name`: el catálogo: `"X.catalog"`.
- `version`: la versión; 0 cualquiera.

Usa ese catálogo en vez del del programa. Devuelve `false` si no hay.

Ver también: [`tr`](#tr).

<a id="clock_day"></a>

#### [`clock_day()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve el día del mes del último `clock_read`, de 1 a 31.

Ver también: [`clock_read`](#clock_read).

<a id="clock_hour"></a>

#### [`clock_hour()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la hora del último `clock_read`, de 0 a 23.

Ver también: [`clock_read`](#clock_read).

<a id="clock_minute"></a>

#### [`clock_minute()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve el minuto del último `clock_read`.

Ver también: [`clock_read`](#clock_read).

<a id="clock_month"></a>

#### [`clock_month()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve el mes del último `clock_read`, de 1 a 12.

Ver también: [`clock_read`](#clock_read).

<a id="clock_read"></a>

#### [`clock_read()`](#task_functions_table) · [índice](#indice)

Toma la fecha y la hora del reloj del sistema; `clock_year`, `clock_month` y las demás dan sus partes.

Ver también: [`clock_year`](#clock_year), [`date_text`](#date_text).

<a id="clock_second"></a>

#### [`clock_second()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve el segundo del último `clock_read`.

Ver también: [`clock_read`](#clock_read).

<a id="clock_weekday"></a>

#### [`clock_weekday()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve el día de la semana del último `clock_read`: 0 domingo, 1 lunes... 6 sábado.

Ver también: [`clock_read`](#clock_read).

<a id="clock_year"></a>

#### [`clock_year()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve el año del último `clock_read`.

Ver también: [`clock_read`](#clock_read).

<a id="cpu_sample"></a>

#### [`cpu_sample()`](#task_functions_table) → `Int` · [índice](#indice)

Toma una muestra y devuelve cuántas tareas hay, ordenadas de la que más gastó desde la muestra anterior a la que menos.

Ver también: [`cpu_task_name`](#cpu_task_name), [`cpu_task_load`](#cpu_task_load).

<a id="cpu_start"></a>

#### [`cpu_start()`](#task_functions_table) → `Bool` · [índice](#indice)

Empieza a medir la CPU que gasta cada tarea. Devuelve `false` antes de AmigaOS 2.04, sin el reloj fino del sistema, y en AmigaOS 4 y MorphOS.

Ver también: [`cpu_sample`](#cpu_sample), [`cpu_stop`](#cpu_stop).

<a id="cpu_stop"></a>

#### [`cpu_stop()`](#task_functions_table) · [índice](#indice)

Deja de medir. Al acabar el programa se hace solo.

Ver también: [`cpu_start`](#cpu_start).

<a id="cpu_task_load"></a>

#### [`cpu_task_load(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: la tarea, desde 0, de la última muestra.

Devuelve la CPU que gastó, en tanto por mil.

Ver también: [`cpu_total`](#cpu_total).

<a id="cpu_task_name"></a>

#### [`cpu_task_name(i)`](#task_functions_table) → `String` · [índice](#indice)

- `i`: la tarea, desde 0, de la última muestra.

Devuelve su nombre (de un proceso de Shell, su orden).

Ver también: [`cpu_sample`](#cpu_sample).

<a id="cpu_total"></a>

#### [`cpu_total()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la CPU de todas las tareas en la última muestra, en tanto por mil; lo demás es reposo.

Ver también: [`cpu_sample`](#cpu_sample).

<a id="cx_broker"></a>

#### [`cx_broker(name, title, description, priority)`](#task_functions_table) → `Bool` · [índice](#indice)

- `name`: el nombre en Exchange, hasta 23 letras.
- `title`, `description`: lo que enseña Exchange, hasta 39 letras cada uno.
- `priority`: la de la commodity; 0 normalmente.

Pone el programa en Exchange como commodity, con Mostrar y Ocultar, y activada. Devuelve `false` sin
`commodities.library` o si ya hay una con ese nombre.

Ver también: [`cx_hotkey`](#cx_hotkey), [`cx_wait`](#cx_wait), [`cx_command`](#cx_command).

<a id="cx_command"></a>

#### [`cx_command()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la siguiente orden de Exchange o de una tecla rápida: 0 ninguna, 1 ocultar, 2 mostrar, 3 desactivar, 4 activar, 5 quitar, 6 la tecla rápida, 100 + n las de `cx_key_add`.

Ver también: [`cx_wait`](#cx_wait).

<a id="cx_event_ms"></a>

#### [`cx_event_ms()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve cuándo fue el último evento que dio `cx_command`, en milisegundos. Solo vale la diferencia entre dos: con `wm_double_click_ms`, si dos clics son un doble clic.

Ver también: [`wm_double_click_ms`](#wm_double_click_ms).

<a id="cx_event_x"></a>

#### [`cx_event_x()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve dónde estaba el puntero (x, en la pantalla del Workbench) en el último evento que dio `cx_command`, de `cx_key_add` o `cx_watch_add`.

Ver también: [`cx_event_y`](#cx_event_y), [`cx_event_ms`](#cx_event_ms).

<a id="cx_event_y"></a>

#### [`cx_event_y()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve dónde estaba el puntero (y) en el último evento que dio `cx_command`.

Ver también: [`cx_event_x`](#cx_event_x).

<a id="cx_hotkey"></a>

#### [`cx_hotkey(description)`](#task_functions_table) → `Bool` · [índice](#indice)

- `description`: la tecla, como la escribe Exchange: `"ctrl alt t"`; `""` la quita.

La tecla rápida de la commodity: al pulsarla, `cx_command` da 6. Devuelve `false` si la descripción no vale.

Ver también: [`cx_key_add`](#cx_key_add), [`cx_command`](#cx_command).

<a id="cx_key_add"></a>

#### [`cx_key_add(description, n)`](#task_functions_table) → `Bool` · [índice](#indice)

- `description`: la tecla, o un botón del ratón (`"rawmouse lalt mouse_leftpress"`); `""` la quita.
- `n`: su número, de 1 a 64.

Una tecla rápida más: `cx_command` da 100 + `n` al pulsarla, y el evento no sigue a los demás programas.

Ver también: [`cx_hotkey`](#cx_hotkey).

<a id="cx_wait"></a>

#### [`cx_wait(ms)`](#task_functions_table) → `Int` · [índice](#indice)

- `ms`: cuánto esperar como mucho.

Espera sin gastar CPU hasta que llegue una orden (la devuelve, como `cx_command`), un Ctrl-C (-1) o pase el tiempo
(0). Un fichero vigilado que cambia da 7.

Ver también: [`cx_command`](#cx_command), [`file_notify`](#file_notify).

<a id="cx_watch_add"></a>

#### [`cx_watch_add(description, n)`](#task_functions_table) → `Bool` · [índice](#indice)

- `description`: el evento, como en `cx_key_add` (`"rawmouse mouse_leftpress"`, `"rawmouse upstroke mouse_leftpress"`).
- `n`: su número, de 1 a 64 (el mismo espacio que `cx_key_add`).

Como `cx_key_add`, pero el evento sigue también a los demás programas: sirve para mirar clics y teclas sin
quitárselos (un doble clic en la barra de título de cualquier ventana, por ejemplo). `cx_command` da 100 + `n`, y
`cx_event_x`, `cx_event_y` y `cx_event_ms` dicen dónde y cuándo fue. Devuelve `false` si la descripción no vale.

Ver también: [`cx_key_add`](#cx_key_add), [`cx_event_x`](#cx_event_x).

<a id="date_text"></a>

#### [`date_text(format)`](#task_functions_table) → `String` · [índice](#indice)

- `format`: el formato de `FormatDate`: `%A` el día de la semana, `%d-%m-%Y`, `%b` el mes abreviado, `%H:%M:%S`...

Devuelve la fecha y la hora de ahora así, en el idioma y el país del usuario (en inglés sin `locale.library`).

Ver también: [`clock_read`](#clock_read).

<a id="desktop_canvas"></a>

#### [`desktop_canvas(x, y, width, height)`](#task_functions_table) → `Int (dirección)` · [índice](#indice)

- `x`, `y`: la esquina en el escritorio del Workbench, bajo la barra de la pantalla. Negativas cuentan desde el
  borde derecho o el de abajo.
- `width`, `height`: el tamaño.

Una zona del fondo del escritorio, detrás de los iconos y sin clics, donde el programa dibuja (un reloj, un
monitor). Devuelve la zona, o 0. Se dibuja desde `desktop_canvas_on_draw`.

Ver también: [`desktop_canvas_on_draw`](#desktop_canvas_on_draw), [`desktop_canvas_update`](#desktop_canvas_update), [`desktop_canvas_free`](#desktop_canvas_free).

<a id="desktop_canvas_drawing"></a>

#### [`desktop_canvas_drawing(x, y, width, height)`](#task_functions_table) → `Bool` · [índice](#indice)

- `x`, `y`, `width`, `height`: un rectángulo.

Dentro de la función de dibujo, devuelve `true` si llega a la parte que se está dibujando: para saltarse lo que no se ve.

Ver también: [`desktop_canvas_update_area`](#desktop_canvas_update_area).

<a id="desktop_canvas_free"></a>

#### [`desktop_canvas_free(canvas)`](#task_functions_table) · [índice](#indice)

- `canvas`: la zona de `desktop_canvas`.

Vuelve a poner el fondo de escritorio en la zona. Al acabar el programa se hace solo.

Ver también: [`desktop_canvas`](#desktop_canvas).

<a id="desktop_canvas_on_draw"></a>

#### [`desktop_canvas_on_draw(canvas, func)`](#task_functions_table) · [índice](#indice)

- `canvas`: la zona de `desktop_canvas`.
- `func`: una función `f(x, y, ancho, alto)` que dibuja con los `gfx_*` desde 0, 0.

Se dibuja sobre el fondo de escritorio que hay debajo, así que lo que no se pinta deja verlo.

Ver también: [`desktop_canvas_update`](#desktop_canvas_update).

<a id="desktop_canvas_update"></a>

#### [`desktop_canvas_update(canvas)`](#task_functions_table) · [índice](#indice)

- `canvas`: la zona de `desktop_canvas`.

La dibuja otra vez ya y enseña lo que cambió, sin tocar los iconos.

Ver también: [`desktop_canvas_update_area`](#desktop_canvas_update_area).

<a id="desktop_canvas_update_area"></a>

#### [`desktop_canvas_update_area(canvas, x, y, width, height)`](#task_functions_table) · [índice](#indice)

- `canvas`: la zona de `desktop_canvas`.
- `x`, `y`, `width`, `height`: la parte.

Como `desktop_canvas_update`, solo en esa parte (y donde el escritorio se repintó entretanto).

Ver también: [`desktop_canvas_drawing`](#desktop_canvas_drawing).

<a id="desktop_canvas_veil"></a>

#### [`desktop_canvas_veil(canvas, rgb, alpha)`](#task_functions_table) · [índice](#indice)

- `canvas`: la zona de `desktop_canvas`.
- `rgb`: el color, `0xRRGGBB`.
- `alpha`: cuánto tapa, de 0 (nada) a 255.

Un velo de ese color sobre el fondo, debajo del dibujo, para que el texto se lea sobre cualquier imagen de fondo.

Ver también: [`desktop_canvas_veil_rect`](#desktop_canvas_veil_rect).

<a id="desktop_canvas_veil_rect"></a>

#### [`desktop_canvas_veil_rect(canvas, x, y, width, height, rgb, alpha)`](#task_functions_table) → `Bool` · [índice](#indice)

- `canvas`: la zona de `desktop_canvas`.
- `x`, `y`, `width`, `height`: el rectángulo.
- `rgb`, `alpha`: como en `desktop_canvas_veil`.

Un velo más, solo ahí, sobre el de `desktop_canvas_veil` (que los quita: va antes). Hasta 16; `false` si no caben.

Ver también: [`desktop_canvas_veil`](#desktop_canvas_veil).

<a id="disk_free_kb"></a>

#### [`disk_free_kb(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: el volumen, desde 0, del último `disks_read`.

Devuelve su espacio libre en KB; -1 si no contestó a tiempo.

Ver también: [`disk_kb`](#disk_kb).

<a id="disk_kb"></a>

#### [`disk_kb(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: el volumen, desde 0, del último `disks_read`.

Devuelve su tamaño en KB, como `Info`; -1 si no contestó a tiempo.

Ver también: [`disk_free_kb`](#disk_free_kb).

<a id="disk_name"></a>

#### [`disk_name(i)`](#task_functions_table) → `String` · [índice](#indice)

- `i`: el volumen, desde 0, del último `disks_read`.

Devuelve su nombre, sin los dos puntos.

Ver también: [`disks_read`](#disks_read).

<a id="disks_read"></a>

#### [`disks_read(ms)`](#task_functions_table) → `Int` · [índice](#indice)

- `ms`: cuánto esperar como mucho las respuestas.

Lee los volúmenes montados con disco dentro, su tamaño y su espacio libre, preguntando a todos a la vez. Devuelve
cuántos hay. No pide ningún disco.

Ver también: [`disk_name`](#disk_name), [`disk_free_kb`](#disk_free_kb).

<a id="dos_requesters"></a>

#### [`dos_requesters(on)`](#task_functions_table) · [índice](#indice)

- `on`: `false` quita los requesters de "Inserta el volumen" y de errores de disco para este programa (la llamada
  falla en su lugar); `true` los vuelve a poner.

Al acabar el programa vuelven como estaban.

Ver también: [`file_exists`](#file_exists).

<a id="file_changed"></a>

#### [`file_changed(n)`](#task_functions_table) → `Bool` · [índice](#indice)

- `n`: el número de `file_notify`.

Devuelve `true` si cambió desde el último `file_changed`.

Ver también: [`file_notify`](#file_notify).

<a id="file_notify"></a>

#### [`file_notify(path)`](#task_functions_table) → `Int` · [índice](#indice)

- `path`: el fichero; puede no existir aún.

Lo vigila: cada vez que cambia, `cx_wait` da 7 y `file_changed` lo dice. Devuelve su número (1 a 8), o 0 si no se
puede vigilar.

Ver también: [`file_changed`](#file_changed), [`file_notify_end`](#file_notify_end), [`file_notify_signal`](#file_notify_signal).

<a id="file_notify_end"></a>

#### [`file_notify_end(n)`](#task_functions_table) · [índice](#indice)

- `n`: el número de `file_notify`.

Deja de vigilarlo. Al acabar el programa se dejan todos.

Ver también: [`file_notify`](#file_notify).

<a id="file_notify_signal"></a>

#### [`file_notify_signal()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la señal de los ficheros vigilados, para `mui_wait_event_signals`; 0 antes de un `file_notify`.

Ver también: [`file_notify`](#file_notify).

<a id="locale_date_order"></a>

#### [`locale_date_order()`](#task_functions_table) → `String` · [índice](#indice)

Devuelve el orden de la fecha corta del usuario: `"DMY"`, `"MDY"` o `"YMD"`.

Ver también: [`date_text`](#date_text).

<a id="locale_decimal_point"></a>

#### [`locale_decimal_point()`](#task_functions_table) → `String` · [índice](#indice)

Devuelve lo que va antes de los decimales en el país del usuario: `","` en España, `"."` en inglés.

Ver también: [`locale_group_separator`](#locale_group_separator).

<a id="locale_gmt_offset"></a>

#### [`locale_gmt_offset()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve cuántos minutos va el reloj del Amiga por delante de GMT, según Locale (60 en España en invierno); 0 sin `locale.library`.

Ver también: [`time_unix`](#time_unix).

<a id="locale_group_separator"></a>

#### [`locale_group_separator()`](#task_functions_table) → `String` · [índice](#indice)

Devuelve lo que separa los miles en el país del usuario: `"."` en España, `","` en inglés; puede ser `""`.

Ver también: [`locale_decimal_point`](#locale_decimal_point).

<a id="mouse_curve"></a>

#### [`mouse_curve(emitter, factors)`](#task_functions_table) → `Bool` · [índice](#indice)

- `emitter`: 0 el ratón del Amiga (y todo movimiento que no venga de un ratón USB); si no, uno de `usb_hid_emitter`.
- `factors`: una lista de centésimas por velocidad (100 = tal cual, 200 = el doble).

Pone una curva de aceleración a ese ratón. Devuelve `false` si no pudo. Se quita al acabar el programa.

Ver también: [`mouse_curves_off`](#mouse_curves_off), [`usb_hid_emitter`](#usb_hid_emitter).

<a id="mouse_curve_events"></a>

#### [`mouse_curve_events(emitter)`](#task_functions_table) → `Int` · [índice](#indice)

- `emitter`: el emisor.

Devuelve cuántos movimientos ha escalado su curva.

Ver también: [`mouse_curve`](#mouse_curve).

<a id="mouse_curves_off"></a>

#### [`mouse_curves_off()`](#task_functions_table) · [índice](#indice)

Quita ya las curvas (al acabar el programa también); otro `mouse_curve` las vuelve a poner.

Ver también: [`mouse_curve`](#mouse_curve).

<a id="mouse_patch_left"></a>

#### [`mouse_patch_left()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve cuántos puentes quedaron en `input.device` bajo el parche de otro programa: dejan pasar todo, para siempre.

Ver también: [`mouse_curves_off`](#mouse_curves_off).

<a id="mouse_prefs_accel"></a>

#### [`mouse_prefs_accel()`](#task_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si está puesta la aceleración del ratón de las preferencias de Input.

Ver también: [`mouse_prefs_set`](#mouse_prefs_set).

<a id="mouse_prefs_set"></a>

#### [`mouse_prefs_set(ticks, accel)`](#task_functions_table) · [índice](#indice)

- `ticks`: 1, 2 o 4, como `mouse_prefs_ticks`.
- `accel`: la aceleración.

Las pone; vuelven a como estaban al acabar el programa.

Ver también: [`mouse_prefs_ticks`](#mouse_prefs_ticks).

<a id="mouse_prefs_ticks"></a>

#### [`mouse_prefs_ticks()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la velocidad del ratón de las preferencias de Input: 1 la más rápida, 2, 4 la más lenta.

Ver también: [`mouse_prefs_set`](#mouse_prefs_set).

<a id="net_driver_bytes_in"></a>

#### [`net_driver_bytes_in()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve los bytes recibidos por el driver del último `net_driver_read` (32 bits bajos).

Ver también: [`net_driver_bytes_out`](#net_driver_bytes_out).

<a id="net_driver_bytes_out"></a>

#### [`net_driver_bytes_out()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve los bytes enviados por el driver del último `net_driver_read`.

Ver también: [`net_driver_bytes_in`](#net_driver_bytes_in).

<a id="net_driver_has_bytes"></a>

#### [`net_driver_has_bytes()`](#task_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` si el driver del último `net_driver_read` cuenta también bytes.

Ver también: [`net_driver_bytes_in`](#net_driver_bytes_in).

<a id="net_driver_name"></a>

#### [`net_driver_name(i)`](#task_functions_table) → `String` · [índice](#indice)

- `i`: el driver, desde 0.

Devuelve su nombre: `"wifipi.device"`.

Ver también: [`net_drivers_read`](#net_drivers_read).

<a id="net_driver_packets_in"></a>

#### [`net_driver_packets_in()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve los paquetes recibidos por el driver del último `net_driver_read`.

Ver también: [`net_driver_packets_out`](#net_driver_packets_out).

<a id="net_driver_packets_out"></a>

#### [`net_driver_packets_out()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve los paquetes enviados por el driver del último `net_driver_read`.

Ver también: [`net_driver_packets_in`](#net_driver_packets_in).

<a id="net_driver_read"></a>

#### [`net_driver_read(driver, unit, ms)`](#task_functions_table) → `Int` · [índice](#indice)

- `driver`, `unit`, `ms`: como en `wifi_read_device`.

Pide sus contadores de paquetes. Devuelve los mismos códigos que `wifi_read_device` (0 leídos).

Ver también: [`net_driver_packets_in`](#net_driver_packets_in), [`net_driver_has_bytes`](#net_driver_has_bytes).

<a id="net_drivers_read"></a>

#### [`net_drivers_read()`](#task_functions_table) → `Int` · [índice](#indice)

Lee los drivers de red SANA-II en uso (los de `DEVS:Networks` que algo tiene abiertos), con cualquier pila, y devuelve cuántos.

Ver también: [`net_driver_name`](#net_driver_name), [`net_driver_read`](#net_driver_read).

<a id="net_if_bytes_in"></a>

#### [`net_if_bytes_in(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: la interfaz, desde 0, del último `net_ifs_read`.

Devuelve los bytes recibidos (los 32 bits bajos: la resta entre dos lecturas da lo de entretanto).

Ver también: [`net_if_bytes_out`](#net_if_bytes_out).

<a id="net_if_bytes_out"></a>

#### [`net_if_bytes_out(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: la interfaz, desde 0, del último `net_ifs_read`.

Devuelve los bytes enviados, como `net_if_bytes_in`.

Ver también: [`net_if_bytes_in`](#net_if_bytes_in).

<a id="net_if_name"></a>

#### [`net_if_name(i)`](#task_functions_table) → `String` · [índice](#indice)

- `i`: la interfaz, desde 0, del último `net_ifs_read`.

Devuelve su nombre.

Ver también: [`net_ifs_read`](#net_ifs_read).

<a id="net_if_up"></a>

#### [`net_if_up(i)`](#task_functions_table) → `Bool` · [índice](#indice)

- `i`: la interfaz, desde 0, del último `net_ifs_read`.

Devuelve `true` si está levantada.

Ver también: [`net_ifs_read`](#net_ifs_read).

<a id="net_ifs_read"></a>

#### [`net_ifs_read()`](#task_functions_table) → `Int` · [índice](#indice)

Lee las interfaces de red de Roadshow (también `lo0`), su estado y sus bytes, y devuelve cuántas hay; -1 sin pila TCP/IP o con una que no lo dice (AmiTCP, Miami).

Ver también: [`net_if_name`](#net_if_name), [`net_drivers_read`](#net_drivers_read).

<a id="pistorm_temperature"></a>

#### [`pistorm_temperature()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la temperatura de la Raspberry Pi de una PiStorm con Emu68, en décimas de grado (523 son 52,3); -1 sin Emu68.

<a id="program_relaunch"></a>

#### [`program_relaunch()`](#task_functions_table) · [índice](#indice)

Al acabar, el programa vuelve a empezar como empezó, desde el Workbench o desde el Shell con sus argumentos, después
de toda su limpieza. Para aplicar una actualización.

Ver también: [`program_exit`](#program_exit).

<a id="program_version"></a>

#### [`program_version()`](#task_functions_table) → `String` · [índice](#indice)

Devuelve el nombre y la versión de `@version` (`"Trasfondo 0.7"`), o `""` si el programa no la tiene.

<a id="run_program"></a>

#### [`run_program(command)`](#task_functions_table) → `Bool` · [índice](#indice)

- `command`: la orden: `"SYS:Prefs/Font"`, `"\"Work:Mi Prog\" arg"`.

La empieza en otro proceso sin esperar, con su entrada y su salida en `NIL:`. Devuelve `false` si no pudo empezar.
Para lanzar programas desde un menú o un dock.

Ver también: [`run_command`](#run_command), [`wb_open`](#wb_open).

<a id="single_instance"></a>

#### [`single_instance(name)`](#task_functions_table) → `Bool` · [índice](#indice)

- `name`: un nombre único para el programa.

Para que solo corra una copia: si ya hay otra, le manda un Ctrl-C y devuelve `false` (la nueva debe acabar; la
vieja lo ve con `break_check`). Si no, devuelve `true`.

Ver también: [`break_check`](#break_check).

<a id="task_done"></a>

#### [`task_done(task)`](#task_functions_table) → `Bool` · [índice](#indice)

- `task`: el número de `task_start`.

Devuelve `true` cuando la función ha acabado, sin esperar.

Ver también: [`task_result`](#task_result), [`task_signal`](#task_signal).

<a id="task_free"></a>

#### [`task_free(task)`](#task_functions_table) · [índice](#indice)

- `task`: el número de `task_start`.

La olvida y deja libre su número; si sigue en marcha, espera a que acabe.

Ver también: [`task_start`](#task_start).

<a id="task_result"></a>

#### [`task_result(task)`](#task_functions_table) → `Int` · [índice](#indice)

- `task`: el número de `task_start`.

Devuelve lo que devolvió la función; si no ha acabado, espera. Da 0 (o `nil`) si la tarea acabó con un error.

Ver también: [`task_done`](#task_done).

<a id="task_set_priority"></a>

#### [`task_set_priority(task, priority)`](#task_functions_table) · [índice](#indice)

- `task`: el número de `task_start`.
- `priority`: respecto a la del programa, como en `task_start_with`.

Cambia la prioridad de una tarea en marcha; vale también para la de `image_decode_start`, que va a -1. A -1 la tarea no
corre nunca mientras otro programa calcula a prioridad 0: si lleva un rato sin avanzar, súbela a 0. Si ya ha acabado no
hace nada, y en Linux, Windows y macOS tampoco: allí el sistema reparte los núcleos.

Ver también: [`task_start_with`](#task_start_with), [`image_decode_start`](#image_decode_start).

<a id="task_signal"></a>

#### [`task_signal()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la señal que cada tarea envía al programa al acabar, para `mui_wait_event_signals`: así la ventana sigue
respondiendo y el programa se entera en cuanto acaba. 0 si no queda ninguna señal libre.

Ver también: [`task_done`](#task_done), [`mui_wait_event_signals`](#mui_wait_event_signals).

<a id="task_start"></a>

#### [`task_start(func, arg)`](#task_functions_table) → `Int` · [índice](#indice)

- `func`: una función `f(arg: Int) -> Int` de Dash, que solo use `Int`, `Bool`, `Float` y builtins que no den textos
  ni listas; o una de C (`@native`, `@extern`).
- `arg`: el número que recibe.

La ejecuta en otro proceso, con 128 KB de pila y la prioridad del programa, y vuelve enseguida. Devuelve la tarea, o
0 si no pudo. El programa espera al acabar a las que sigan.

Ver también: [`task_done`](#task_done), [`task_result`](#task_result), [`task_free`](#task_free), [`task_start_with`](#task_start_with).

<a id="task_start_with"></a>

#### [`task_start_with(func, arg, stack, priority)`](#task_functions_table) → `Int` · [índice](#indice)

- `func`, `arg`: como en `task_start`.
- `stack`: la pila en bytes; 0 = 128 KB.
- `priority`: respecto a la del programa; -1 = solo corre cuando el programa espera.

Ver también: [`task_start`](#task_start), [`task_set_priority`](#task_set_priority).

<a id="tooltype"></a>

#### [`tooltype(name, default)`](#task_functions_table) → `String` · [índice](#indice)

- `name`: el nombre: `"DELAY"`.
- `default`: lo que devuelve si no está.

Desde el Shell, el argumento `NOMBRE=valor`; desde el Workbench, el tooltype del icono de proyecto con el que se abrió
(un icono de proyecto en WBStartup que apunta al programa, por ejemplo) y, si no está ahí, el del icono del programa,
como es costumbre en el Amiga.

Ver también: [`arg`](#arg).

<a id="tr"></a>

#### [`tr(id, text)`](#task_functions_table) → `String` · [índice](#indice)

- `id`: el número del texto en el catálogo.
- `text`: el texto en el idioma del programa.

Devuelve la traducción del catálogo del programa al idioma del usuario, o `text` si no hay catálogo, no tiene ese
número o falta `locale.library`. Sin catálogo en ninguno de los idiomas del usuario, vale el inglés.

Ver también: [`catalog_open`](#catalog_open), [`catalog_language`](#catalog_language).

<a id="usb_hid_emitter"></a>

#### [`usb_hid_emitter(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: el dispositivo, desde 0, del último `usb_hid_read`.

Devuelve su emisor, para `mouse_curve`.

Ver también: [`mouse_curve`](#mouse_curve).

<a id="usb_hid_kind"></a>

#### [`usb_hid_kind(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: el dispositivo, desde 0, del último `usb_hid_read`.

Devuelve qué es: 1 ratón, 2 teclado, 0 otra cosa (muchos trackpads salen así).

Ver también: [`usb_hid_emitter`](#usb_hid_emitter).

<a id="usb_hid_maker"></a>

#### [`usb_hid_maker(i)`](#task_functions_table) → `String` · [índice](#indice)

- `i`: el dispositivo, desde 0, del último `usb_hid_read`.

Devuelve el fabricante.

Ver también: [`usb_hid_name`](#usb_hid_name).

<a id="usb_hid_name"></a>

#### [`usb_hid_name(i)`](#task_functions_table) → `String` · [índice](#indice)

- `i`: el dispositivo, desde 0, del último `usb_hid_read`.

Devuelve el nombre del producto.

Ver también: [`usb_hid_maker`](#usb_hid_maker).

<a id="usb_hid_product"></a>

#### [`usb_hid_product(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: el dispositivo, desde 0, del último `usb_hid_read`.

Devuelve su ProductID.

Ver también: [`usb_hid_vendor`](#usb_hid_vendor).

<a id="usb_hid_read"></a>

#### [`usb_hid_read()`](#task_functions_table) → `Int` · [índice](#indice)

Lee los dispositivos USB que lleva la `hid.class` de Poseidon y devuelve cuántos; -1 sin `poseidon.library` 4.

Ver también: [`usb_hid_name`](#usb_hid_name), [`usb_hid_kind`](#usb_hid_kind).

<a id="usb_hid_vendor"></a>

#### [`usb_hid_vendor(i)`](#task_functions_table) → `Int` · [índice](#indice)

- `i`: el dispositivo, desde 0, del último `usb_hid_read`.

Devuelve su VendorID.

Ver también: [`usb_hid_product`](#usb_hid_product).

<a id="wb_let_close"></a>

#### [`wb_let_close()`](#task_functions_table) → `Bool` · [índice](#indice)

Para un programa que siempre tiene una ventana en el Workbench (un dock, una barra, un reloj). VisualPrefs, Plumage y
otros aplican sus cambios cerrando y abriendo la pantalla del Workbench, y AmigaOS no la cierra mientras un programa
tenga allí una ventana. Con esta llamada, una vez al empezar:

- cuando otro programa va a cerrarla, este recibe un Ctrl-C (`break_check`, o el bucle de eventos acaba), como el que
  manda `single_instance`, y acaba como siempre;
- cuando ya no le queda nada en la pantalla, se cierra;
- cuando vuelve a estar abierta, el programa empieza otra vez, como con `program_relaunch`. Un Ctrl-C mientras espera
  lo acaba del todo.

El aviso lo da `screennotify.library` (la llevan CoffinOS y otros). Sin ella devuelve `false` y todo sigue
como antes.

Ver también: [`program_relaunch`](#program_relaunch), [`single_instance`](#single_instance), [`break_check`](#break_check).

<a id="wifi_noise"></a>

#### [`wifi_noise()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve el ruido del último `wifi_read` que dio 0, en dBm.

Ver también: [`wifi_signal`](#wifi_signal).

<a id="wifi_read"></a>

#### [`wifi_read(interface, ms)`](#task_functions_table) → `Int` · [índice](#indice)

- `interface`: la interfaz de Roadshow.
- `ms`: cuánto esperar como mucho.

Pide al driver su señal WiFi. Devuelve 0 si la leyó (`wifi_signal`, `wifi_noise`), 1 si no contestó a tiempo, 2 si el driver no lo dice y 3 si no
hay esa interfaz o ese driver.

Ver también: [`wifi_signal`](#wifi_signal), [`wifi_read_device`](#wifi_read_device).

<a id="wifi_read_device"></a>

#### [`wifi_read_device(driver, unit, ms)`](#task_functions_table) → `Int` · [índice](#indice)

- `driver`: el driver SANA-II: `"wifipi.device"`.
- `unit`: su unidad.
- `ms`: cuánto esperar.

Como `wifi_read`, preguntando al driver directamente, con cualquier pila TCP/IP. Devuelve 0 si la leyó (`wifi_signal`, `wifi_noise`), 1 si no contestó a tiempo, 2 si el driver no lo dice y 3 si no
hay esa interfaz o ese driver.

Ver también: [`wifi_read`](#wifi_read).

<a id="wifi_signal"></a>

#### [`wifi_signal()`](#task_functions_table) → `Int` · [índice](#indice)

Devuelve la señal del último `wifi_read` que dio 0, en dBm: -30 muy buena, -90 muy mala.

Ver también: [`wifi_noise`](#wifi_noise).

[Volver al índice](#indice)

<a id="tema_sonido"></a>

## Sonido

<a id="audio_functions"></a>

### Audio

Sonido con los cuatro canales del Amiga (Paula), por el `audio.device` del sistema: efectos (`sound_*`), música de
ProTracker (`music_*`) y tonos (`tone_play`).

**Canales.** Hay 4, del 0 al 3: el 0 y el 3 suenan por la izquierda, el 1 y el 2 por la derecha. Cada canal toca un
sonido a la vez; uno nuevo en el mismo canal corta el anterior. Se reservan al primer sonido y se devuelven al
acabar el programa.

**Sonidos.** Se cargan de un fichero IFF 8SVX sin comprimir (`sound_load`) o se hacen muestra a muestra
(`sound_create` y `sound_sample`), con un número del 0 al 31. Viven en memoria chip. Todo es asíncrono:
`sound_play` vuelve enseguida y el sonido sigue mientras el programa hace otras cosas.

**Música.** `music_load` carga un módulo de ProTracker de 4 canales; mientras suena, los canales son suyos: un
`sound_*` a la vez se pisaría con ella. Los efectos más usados están (los de la tabla del manual, sección 15).
Para sincronizar una demo: `music_pos`, `music_row`, `music_tick` y `music_speed` dicen por dónde va, y `music_seek`
salta a una fila.

**Ejemplo** (`tests/test_doc_audio.dash`, que también es un test: se prueba con los demás):

```dash
# Audio: un sonido hecho muestra a muestra, que suena mientras el programa sigue, y un tono.

Main
    if not sound_create(0, 800, 8000)          # una décima de segundo a 8000 muestras por segundo
        Print "no hay memoria chip"
        return
    end
    i = 0
    while i < 800
        sound_sample(0, i, (i % 18) * 14 - 120)     # una onda de sierra de unos 440 Hz
        i = i + 1
    end
    sound_volume(0, 48)
    sound_play(0, 0)                           # vuelve enseguida
    Print "sonando: #{sound_playing(0)}"
    time_delay(20)                             # el sonido dura 5 tics
    Print "acabado: #{sound_playing(0)}"

    tone_play(1, 880, 32, 200)                 # un pitido de 880 Hz, 0,2 segundos
    time_delay(15)
    sound_free(0)
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="audio_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`music_bpm()`](#music_bpm) | Int | El tempo de la canción (125 al empezar: un tic en cada imagen en PAL) |  |
| [`music_free()`](#music_free) | — | Libera los datos de la música |  |
| [`music_load(filename)`](#music_load) | Bool | Carga un fichero MOD |  |
| [`music_pause()`](#music_pause) | — | Pausa la música |  |
| [`music_play()`](#music_play) | — | Empieza a tocar la música |  |
| [`music_playing()`](#music_playing) | Bool | true mientras la música suena (ni parada ni en pausa) |  |
| [`music_pos()`](#music_pos) | Int | La posición de la canción que suena (en la lista de orden) |  |
| [`music_position(pos)`](#music_position) | — | Pone la posición de la música |  |
| [`music_resume()`](#music_resume) | — | Sigue con la música |  |
| [`music_row()`](#music_row) | Int | La fila del patrón que suena (0-63) |  |
| [`music_seek(pos, row)`](#music_seek) | — | Mientras suena, salta a la fila row (0-63) de la posición pos, con la velocidad que tiene la canción ahí |  |
| [`music_speed()`](#music_speed) | Int | Los tics que dura una fila (la velocidad de la canción; 6 al empezar) |  |
| [`music_stop()`](#music_stop) | — | Para la música |  |
| [`music_tick()`](#music_tick) | Int | Los tics de la fila que suena que ya han sonado (0 a music_speed() - 1): la fracción de la fila |  |
| [`music_volume(vol)`](#music_volume) | — | Pone el volumen de la música (0-64) |  |
| [`sound_create(id, length, rate)`](#sound_create) | Bool | Crea un sonido en silencio en memoria chip: largo en muestras, frecuencia en muestras por segundo |  |
| [`sound_free(id)`](#sound_free) | — | Libera la memoria de un sonido |  |
| [`sound_fx(id, priority)`](#sound_fx) | Int | Toca un sonido una vez en un canal libre, o en el de menos prioridad si no es más alta (un disparo no corta una explosión); con music_play, en sus canales. El canal, o -1 si no hay |  |
| [`sound_load(id, filename)`](#sound_load) | Bool | Carga un sonido IFF 8SVX (sin comprimir) |  |
| [`sound_loop(id, channel)`](#sound_loop) | — | Toca un sonido en bucle en un canal (hasta sound_stop) |  |
| [`sound_period(channel, period)`](#sound_period) | — | Pone el periodo de un canal (el tono: cuanto más bajo, más agudo) |  |
| [`sound_play(id, channel)`](#sound_play) | — | Toca un sonido una vez en un canal (0-3) |  |
| [`sound_playing(channel)`](#sound_playing) | Bool | Mira si un canal está sonando |  |
| [`sound_sample(id, index, value)`](#sound_sample) | — | Pone una muestra (-128..127) de un sonido de sound_create |  |
| [`sound_stop(channel)`](#sound_stop) | — | Para un canal |  |
| [`sound_stream_close()`](#sound_stream_close) | — | Cierra la salida seguida; lo que faltaba por sonar ya no suena |  |
| [`sound_stream_open(rate)`](#sound_stream_open) | Bool | Abre una salida estéreo de 16 bits a ese ritmo, para el sonido que el programa calcula sobre la marcha; `false` si el sistema no la tiene (en el Amiga, de momento, nunca) |  |
| [`sound_stream_pending()`](#sound_stream_pending) | Int | Los cuadros de la salida seguida que faltan por sonar |  |
| [`sound_stream_write(buffer, frames)`](#sound_stream_write) | Int | Pone cuadros (izquierda y derecha, dos palabras cada uno) al final de la salida seguida; da cuántos han cabido |  |
| [`sound_volume(channel, vol)`](#sound_volume) | — | Pone el volumen de un canal (0-64) |  |
| [`tone_play(channel, freq, vol, duration)`](#tone_play) | — | Toca un tono senoidal: frecuencia en Hz, volumen 0-64, duración en milisegundos (vuelve en seguida) |  |

<a id="music_bpm"></a>

#### [`music_bpm()`](#audio_functions_table) → `Int` · [índice](#indice)

Devuelve el tempo de la canción (sus efectos `F` desde 32), 125 al empezar. Con 125 hay un tic en cada imagen en
PAL; con otro, `bpm / 125` tics por imagen.

Ver también: [`music_speed`](#music_speed), [`music_tick`](#music_tick).

<a id="music_free"></a>

#### [`music_free()`](#audio_functions_table) · [índice](#indice)

Para la música si sonaba y libera su memoria.

Ver también: [`music_load`](#music_load).

<a id="music_load"></a>

#### [`music_load(filename)`](#audio_functions_table) → `Bool` · [índice](#indice)

- `filename`: un módulo de ProTracker de 4 canales y 31 instrumentos (M.K., M!K!, FLT4, 4CHN).

Lo carga entero en memoria chip; la música de antes se libera. No empieza a sonar hasta `music_play`. Devuelve
`false` si no se puede leer, no es de ese tipo o no cabe.

Ver también: [`music_play`](#music_play), [`music_free`](#music_free).

<a id="music_pause"></a>

#### [`music_pause()`](#audio_functions_table) · [índice](#indice)

La deja callada donde está; `music_resume` sigue desde ahí.

Ver también: [`music_resume`](#music_resume).

<a id="music_play"></a>

#### [`music_play()`](#audio_functions_table) · [índice](#indice)

Empieza a tocar la música desde el principio. Calla los sonidos que hubiera: los canales pasan a ser suyos.

Ver también: [`music_stop`](#music_stop), [`music_pause`](#music_pause).

<a id="music_playing"></a>

#### [`music_playing()`](#audio_functions_table) → `Bool` · [índice](#indice)

Devuelve `true` mientras la música suena: tras `music_play` y sin `music_stop` ni `music_pause`.

Ver también: [`music_play`](#music_play), [`music_pause`](#music_pause).

<a id="music_pos"></a>

#### [`music_pos()`](#audio_functions_table) → `Int` · [índice](#indice)

Devuelve la posición de la lista de orden que suena ahora.

Ver también: [`music_row`](#music_row), [`music_position`](#music_position).

<a id="music_position"></a>

#### [`music_position(pos)`](#audio_functions_table) · [índice](#indice)

- `pos`: la posición en la lista de orden de la canción, desde 0; fuera de ella, 0.

Mientras suena, salta ahí, al principio del patrón: para cambiar de parte en un juego (la del menú, la del nivel).
`music_play` empieza siempre desde el principio. A una fila concreta: `music_seek`.

Ver también: [`music_pos`](#music_pos), [`music_row`](#music_row), [`music_seek`](#music_seek).

<a id="music_resume"></a>

#### [`music_resume()`](#audio_functions_table) · [índice](#indice)

Sigue tocando después de un `music_pause`.

Ver también: [`music_pause`](#music_pause).

<a id="music_row"></a>

#### [`music_row()`](#audio_functions_table) → `Int` · [índice](#indice)

Devuelve la fila del patrón que suena, de 0 a 63. Para sincronizar algo con la música.

Ver también: [`music_pos`](#music_pos).

<a id="music_seek"></a>

#### [`music_seek(pos, row)`](#audio_functions_table) · [índice](#indice)

- `pos`: la posición en la lista de orden, desde 0; fuera de ella, 0.
- `row`: la fila del patrón, de 0 a 63; fuera, 0.

Mientras suena, salta a esa fila. La velocidad y el tempo son los que tiene la canción ahí: se leen sus efectos `F`
desde el principio, siguiendo sus saltos (`B`, `D`) como al tocarla. Para ir a un momento de una demo mientras se
prepara (posición × 64 + fila).

Ver también: [`music_position`](#music_position), [`music_pos`](#music_pos), [`music_row`](#music_row).

<a id="music_speed"></a>

#### [`music_speed()`](#audio_functions_table) → `Int` · [índice](#indice)

Devuelve los tics que dura una fila: la velocidad de la canción (sus efectos `F` menores de 32), 6 al empezar.

Ver también: [`music_tick`](#music_tick), [`music_bpm`](#music_bpm).

<a id="music_stop"></a>

#### [`music_stop()`](#audio_functions_table) · [índice](#indice)

Para la música y devuelve los canales a los `sound_*`.

Ver también: [`music_play`](#music_play).

<a id="music_tick"></a>

#### [`music_tick()`](#audio_functions_table) → `Int` · [índice](#indice)

Devuelve cuántos tics de la fila que suena ya han sonado, de 0 a `music_speed() - 1`. `music_tick()` dividido por
`music_speed()` es la parte de la fila que ya pasó: para mover algo suave entre una fila y la siguiente. Un tic es
una imagen con el tempo 125 (en PAL).

Ver también: [`music_speed`](#music_speed), [`music_row`](#music_row), [`music_bpm`](#music_bpm).

<a id="music_volume"></a>

#### [`music_volume(vol)`](#audio_functions_table) · [índice](#indice)

- `vol`: de 0 a 64.

El volumen de toda la música, para bajarla bajo los efectos o hacer un fundido.

Ver también: [`music_play`](#music_play).

<a id="sound_create"></a>

#### [`sound_create(id, length, rate)`](#audio_functions_table) → `Bool` · [índice](#indice)

- `id`: el número del sonido, de 0 a 31.
- `length`: cuántas muestras, 2 como poco.
- `rate`: cuántas muestras por segundo: 8000 está bien para efectos; el Amiga llega a unas 28000.

Crea un sonido en silencio en memoria chip, para llenarlo con `sound_sample`. Devuelve `false` sin memoria.

Ver también: [`sound_sample`](#sound_sample), [`sound_play`](#sound_play).

<a id="sound_free"></a>

#### [`sound_free(id)`](#audio_functions_table) · [índice](#indice)

- `id`: el número del sonido, de 0 a 31.

Libera su memoria. No lo hagas mientras suena: `sound_stop` antes.

Ver también: [`sound_stop`](#sound_stop).

<a id="sound_fx"></a>

#### [`sound_fx(id, priority)`](#audio_functions_table) → `Int` · [índice](#indice)

- `id`: el número del sonido, de 0 a 31.
- `priority`: cuánto importa (un disparo 1, una explosión 5...).

Lo toca una vez en un canal libre; si los cuatro suenan, en el de menos prioridad, si no es más que esta (un disparo no
corta una explosión; entre dos de la misma, el más viejo). Con `music_play`, sus canales cuentan como libres: la
música deja ese canal mientras suena el efecto y lo vuelve a tomar en su siguiente nota. Lo que suena con
`sound_play`, `sound_loop` o `tone_play` no se quita. Devuelve el canal (para `sound_volume` o `sound_period`), o -1
si no hay ninguno.

Ver también: [`sound_play`](#sound_play), [`music_play`](#music_play).

<a id="sound_load"></a>

#### [`sound_load(id, filename)`](#audio_functions_table) → `Bool` · [índice](#indice)

- `id`: el número del sonido, de 0 a 31.
- `filename`: un fichero IFF 8SVX sin comprimir.

Lo carga con su frecuencia de muestreo (8363 si no la dice). Devuelve `false` si no se puede leer, está comprimido
o falta memoria chip.

Ver también: [`sound_play`](#sound_play), [`sound_free`](#sound_free).

<a id="sound_loop"></a>

#### [`sound_loop(id, channel)`](#audio_functions_table) · [índice](#indice)

- `id`: el número del sonido, de 0 a 31.
- `channel`: el canal, de 0 a 3.

Lo toca una y otra vez hasta `sound_stop`. Para un motor, la lluvia o una nota sostenida.

Ver también: [`sound_stop`](#sound_stop), [`sound_play`](#sound_play).

<a id="sound_period"></a>

#### [`sound_period(channel, period)`](#audio_functions_table) · [índice](#indice)

- `channel`: el canal, de 0 a 3.
- `period`: el periodo, de 124 a 65535: la frecuencia es 3546895 dividido por él en PAL. Cuanto más bajo, más
  agudo.

Cambia el tono de lo que suena en el canal, sin volver a empezarlo. Para un motor que acelera o una sirena.

Ver también: [`sound_volume`](#sound_volume).

<a id="sound_play"></a>

#### [`sound_play(id, channel)`](#audio_functions_table) · [índice](#indice)

- `id`: el número del sonido, de 0 a 31.
- `channel`: el canal, de 0 a 3.
Lo toca una vez en ese canal, a su frecuencia, con el volumen del canal. Vuelve enseguida. Si el canal ya sonaba,
corta lo de antes.

Ver también: [`sound_loop`](#sound_loop), [`sound_playing`](#sound_playing), [`sound_volume`](#sound_volume).

<a id="sound_playing"></a>

#### [`sound_playing(channel)`](#audio_functions_table) → `Bool` · [índice](#indice)

- `channel`: el canal, de 0 a 3.

Devuelve `true` si el canal sigue sonando.

Ver también: [`sound_play`](#sound_play).

<a id="sound_sample"></a>

#### [`sound_sample(id, index, value)`](#audio_functions_table) · [índice](#indice)

- `id`: el número del sonido, de 0 a 31.
- `index`: la muestra, desde 0.
- `value`: su valor, de -128 a 127.

Cambia una muestra de un sonido de `sound_create`. Una onda que sube y baja 440 veces por segundo suena como un
La.

Ver también: [`sound_create`](#sound_create).

<a id="sound_stop"></a>

#### [`sound_stop(channel)`](#audio_functions_table) · [índice](#indice)

- `channel`: el canal, de 0 a 3.

Calla ese canal.

Ver también: [`sound_play`](#sound_play).

<a id="sound_stream_close"></a>

#### [`sound_stream_close()`](#audio_functions_table) · [índice](#indice)

Calla y cierra la salida seguida. Al acabar el programa se cierra sola.

Ver también: [`sound_stream_open`](#sound_stream_open).

<a id="sound_stream_open"></a>

#### [`sound_stream_open(rate)`](#audio_functions_table) → `Bool` · [índice](#indice)

- `rate`: cuadros por segundo, de 4000 a 96000 (48000 es lo normal). Un cuadro son dos muestras: izquierda y derecha.

Para programas que calculan su sonido: un reproductor, un sintetizador, un emulador. Se abre una sola y suena junto a los
cuatro canales. Cabe un segundo de sonido. Da `false` si no hay sonido o el sistema no tiene esta salida: en el Amiga, de
momento, siempre (allí, `sound_play` o AHI).

Ver también: [`sound_stream_write`](#sound_stream_write), [`sound_stream_close`](#sound_stream_close).

<a id="sound_stream_pending"></a>

#### [`sound_stream_pending()`](#audio_functions_table) → `Int` · [índice](#indice)

Los cuadros escritos con `sound_stream_write` que aún no han sonado. 0 si no está abierta.

Ver también: [`sound_stream_write`](#sound_stream_write).

<a id="sound_stream_write"></a>

#### [`sound_stream_write(buffer, frames)`](#audio_functions_table) → `Int` · [índice](#indice)

- `buffer`: las muestras, de 16 bits con signo, como las deja `buffer_set_word`: izquierda, derecha, izquierda...
- `frames`: cuántos cuadros (4 bytes cada uno).

Los copia al final de lo que falta por sonar y vuelve enseguida. Devuelve cuántos han cabido. Si se acaba lo que había, hay
silencio hasta que se escriba más: mira `sound_stream_pending` a menudo y ten siempre una o dos décimas por delante.

Ver también: [`sound_stream_pending`](#sound_stream_pending).

<a id="sound_volume"></a>

#### [`sound_volume(channel, vol)`](#audio_functions_table) · [índice](#indice)

- `channel`: el canal, de 0 a 3.
- `vol`: de 0 (nada) a 64 (todo).

El volumen de ese canal, también para lo que ya suena.

Ver también: [`sound_period`](#sound_period).

<a id="tone_play"></a>

#### [`tone_play(channel, freq, vol, duration)`](#audio_functions_table) · [índice](#indice)

- `channel`: el canal, de 0 a 3.
- `freq`: la frecuencia en hercios: 440 es el La.
- `vol`: el volumen, de 0 a 64.
- `duration`: cuánto dura, en milisegundos.

Toca un tono puro (una onda senoidal) y vuelve enseguida, sin esperar a que acabe. Para pitidos y avisos sin
ningún fichero.

Ver también: [`sound_play`](#sound_play).

[Volver al índice](#indice)

<a id="tema_texto"></a>

## Texto

<a id="regex_functions"></a>

### Expresiones regulares y comodines

Expresiones regulares (la sintaxis común de ICU) y comodines de hoja de cálculo sobre textos UTF-8; las
posiciones y largos van en bytes. Un patrón mal escrito no para el programa: da `false` o -1 y `regex_error`
dice por qué. La sintaxis entera, en el manual (sección 5).

<a id="regex_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`regex_error()`](#regex_error) | String | Por qué está mal el último patrón; "" si está bien |  |
| [`regex_find(pattern, text, from, ignore_case)`](#regex_find) | Int | La posición en bytes donde empieza lo primero que encaja desde el byte from; -1 si no hay (o el patrón está mal); regex_length da su largo |  |
| [`regex_group(n)`](#regex_group) | String | El texto del grupo n de lo último que encajó (0: todo lo que encajó); "" si no participó |  |
| [`regex_group_count()`](#regex_group_count) | Int | Cuántos grupos que capturan tiene el último patrón ((?: ) no cuenta) |  |
| [`regex_group_length(n)`](#regex_group_length) | Int | El largo en bytes del grupo n de lo último que encajó (0 si no participó) |  |
| [`regex_group_parent(n)`](#regex_group_parent) | Int | El grupo que contiene al grupo n (0 si ninguno, -1 si no hay grupo n): para grupos anidados |  |
| [`regex_group_start(n)`](#regex_group_start) | Int | El byte donde empieza el grupo n de lo último que encajó; -1 si no participó |  |
| [`regex_groups()`](#regex_groups) | [String] | Los textos de los grupos de lo último que encajó, del 1 a regex_group_count(), en un [String] nuevo |  |
| [`regex_length()`](#regex_length) | Int | El largo en bytes de lo último que encajó con regex_find o regex_match (0 si nada) |  |
| [`regex_match(pattern, text, ignore_case)`](#regex_match) | Bool | True si el texto entero encaja con la expresión regular (la sintaxis común de ICU: . * + ? {m,n} [] [^] ^ $ \d \w \s \b \| grupos); false también si el patrón está mal (regex_error dice por qué) |  |
| [`wildcard_match(pattern, text, ignore_case)`](#wildcard_match) | Bool | True si el texto entero encaja con los comodines de Excel: * cualquier cosa, ? un carácter, ~ delante de un carácter lo toma tal cual (~* ~? ~~) |  |

<a id="regex_error"></a>

#### [`regex_error()`](#regex_functions_table) → `String` · [índice](#indice)

Devuelve por qué está mal el último patrón, o `""` si está bien.

Ver también: [`regex_match`](#regex_match).

<a id="regex_find"></a>

#### [`regex_find(pattern, text, from, ignore_case)`](#regex_functions_table) → `Int` · [índice](#indice)

- `pattern`, `text`, `ignore_case`: como en `regex_match`.
- `from`: desde qué byte se busca.

Devuelve dónde empieza lo primero que encaja, o -1. `regex_length` da cuánto mide.

Ver también: [`regex_length`](#regex_length), [`regex_match`](#regex_match).

<a id="regex_group"></a>

#### [`regex_group(n)`](#regex_functions_table) → `String` · [índice](#indice)

- `n`: el número del grupo, del 1 en adelante por el orden de sus `(`; 0 es todo lo que encajó.

Devuelve el texto que atrapó ese grupo en lo último que encajó (`regex_find` o `regex_match`). Si el grupo no
participó (por ejemplo, una rama de `|` que no se usó), o no hay grupo `n`, devuelve `""`. En un grupo que se
repite, queda la última vuelta. `(?: )` agrupa sin atrapar. Lo pidió David Martínez.

Ver también: [`regex_groups`](#regex_groups), [`regex_group_start`](#regex_group_start), [`regex_find`](#regex_find).

<a id="regex_group_count"></a>

#### [`regex_group_count()`](#regex_functions_table) → `Int` · [índice](#indice)

Devuelve cuántos grupos que atrapan tiene el último patrón; `(?: )` no cuenta.

Ver también: [`regex_groups`](#regex_groups).

<a id="regex_group_length"></a>

#### [`regex_group_length(n)`](#regex_functions_table) → `Int` · [índice](#indice)

- `n`: el grupo, como en `regex_group`.

Devuelve cuántos bytes mide el grupo; 0 si no participó.

Ver también: [`regex_group_start`](#regex_group_start).

<a id="regex_group_parent"></a>

#### [`regex_group_parent(n)`](#regex_functions_table) → `Int` · [índice](#indice)

- `n`: el grupo.

Devuelve el grupo que lo contiene: en `"((a)(b))"`, el 2 y el 3 están dentro del 1, y el 1 en ninguno (0). -1 si
no hay grupo `n`. Con esto se monta el árbol de los grupos anidados.

Ver también: [`regex_groups`](#regex_groups).

<a id="regex_group_start"></a>

#### [`regex_group_start(n)`](#regex_functions_table) → `Int` · [índice](#indice)

- `n`: el grupo, como en `regex_group`.

Devuelve el byte del texto donde empieza el grupo, o -1 si no participó.

Ver también: [`regex_group_length`](#regex_group_length), [`regex_group`](#regex_group).

<a id="regex_groups"></a>

#### [`regex_groups()`](#regex_functions_table) → `[String]` · [índice](#indice)

Devuelve un `[String]` nuevo con el texto de los grupos 1 a `regex_group_count()` de lo último que encajó, como
`groups()` de Python; vacía si nada encajó. Los anidados salen en su sitio por el orden de su `(`, y
`regex_group_parent` dice dentro de cuál está cada uno.

Ver también: [`regex_group`](#regex_group), [`regex_group_parent`](#regex_group_parent).

<a id="regex_length"></a>

#### [`regex_length()`](#regex_functions_table) → `Int` · [índice](#indice)

Devuelve el largo en bytes de lo último que encajó; 0 si nada.

Ver también: [`regex_find`](#regex_find).

<a id="regex_match"></a>

#### [`regex_match(pattern, text, ignore_case)`](#regex_functions_table) → `Bool` · [índice](#indice)

- `pattern`: la expresión regular.
- `text`: el texto, en UTF-8.
- `ignore_case`: `true` para no distinguir mayúsculas.

Devuelve `true` si el texto entero encaja. `false` también si el patrón está mal (`regex_error`).

Ver también: [`regex_find`](#regex_find), [`wildcard_match`](#wildcard_match).

<a id="wildcard_match"></a>

#### [`wildcard_match(pattern, text, ignore_case)`](#regex_functions_table) → `Bool` · [índice](#indice)

- `pattern`: con comodines de hoja de cálculo: `*` cualquier cosa, `?` un carácter, `~` delante de uno lo toma tal
  cual (`~*`).
- `text`, `ignore_case`: como en `regex_match`.

Devuelve `true` si el texto entero encaja. Para los comodines de AmigaDOS (`#?`), `dialog_file`.

Ver también: [`regex_match`](#regex_match).

[Volver al índice](#indice)

<a id="collate_functions"></a>

### Ordenar textos según el idioma

Ordenar textos como lo hace el idioma del usuario, no por el código de cada letra.

<a id="collate_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`str_compare_locale(a, b, ignore_case)`](#str_compare_locale) | Int | Compara dos textos UTF-8 en el orden del idioma del usuario (locale.library): -1 si a va antes, 0 si son iguales, 1 si va antes b; los acentos y las mayúsculas cuentan solo después de las letras ("árbol" antes que "barco", "apple" antes que "Banana"), y nada con ignore_case. Sin locale.library, por sus bytes Latin-1 |  |

<a id="str_compare_locale"></a>

#### [`str_compare_locale(a, b, ignore_case)`](#collate_functions_table) → `Int` · [índice](#indice)

- `a`, `b`: los dos textos, en UTF-8.
- `ignore_case`: `true` para no distinguir mayúsculas.

Devuelve -1 si `a` va antes, 0 si son iguales y 1 si va antes `b`, en el orden del idioma del usuario: los acentos
y las mayúsculas cuentan solo después de las letras ("árbol" antes que "barco").

[Volver al índice](#indice)

<a id="clip_functions"></a>

### Portapapeles

El portapapeles del sistema: copiar y pegar texto con los demás programas, y bloques propios que solo entiende el
programa (unas celdas, un dibujo) unidos a ese texto.

<a id="clip_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`clip_block_size(unit, type)`](#clip_block_size) | Int | Los bytes del bloque de ese tipo en una unidad del portapapeles; -1 si no hay o se copió otra cosa después |  |
| [`clip_read_block(unit, type, dest, max)`](#clip_read_block) | Int | Copia el bloque de ese tipo de una unidad del portapapeles al búfer dest: sus bytes, -1 si no hay o se copió otra cosa después, -2 si no cabe en max |  |
| [`clip_read_text()`](#clip_read_text) | String | El texto del portapapeles (unidad 0) en UTF-8; "" si está vacío o no tiene texto |  |
| [`clip_write_block(unit, type, buffer, n)`](#clip_write_block) | Bool | Copia n bytes de un búfer a la unidad 1-255 del portapapeles como un FORM de un tipo propio (4 caracteres, "LCLC"), después de clip_write_text: queda unido a ese texto, y si se copia otra cosa a la unidad 0, el bloque se da por perdido |  |
| [`clip_write_text(s)`](#clip_write_text) | Bool | Copia un texto UTF-8 al portapapeles (unidad 0, IFF FTXT en Latin-1, como lo leen los demás programas): lo que Latin-1 no tiene pasa a algo parecido, como utf8_to_latin1 (€ a EUR); false si no se puede escribir |  |

<a id="clip_block_size"></a>

#### [`clip_block_size(unit, type)`](#clip_functions_table) → `Int` · [índice](#indice)

- `unit`, `type`: como en `clip_write_block`.

Devuelve el tamaño del bloque, o -1 si no hay o se copió otra cosa después.

Ver también: [`clip_read_block`](#clip_read_block).

<a id="clip_read_block"></a>

#### [`clip_read_block(unit, type, dest, max)`](#clip_functions_table) → `Int` · [índice](#indice)

- `unit`, `type`: como en `clip_write_block`.
- `dest`, `max`: dónde y cuánto cabe.

Copia el bloque. Devuelve sus bytes, -1 si no hay, -2 si no cabe.

Ver también: [`clip_block_size`](#clip_block_size).

<a id="clip_read_text"></a>

#### [`clip_read_text()`](#clip_functions_table) → `String` · [índice](#indice)

Devuelve el texto del portapapeles en UTF-8 (`utf8_to_latin1` para enseñarlo); `""` si está vacío o no tiene texto.

Ver también: [`clip_write_text`](#clip_write_text).

<a id="clip_write_block"></a>

#### [`clip_write_block(unit, type, buffer, n)`](#clip_functions_table) → `Bool` · [índice](#indice)

- `unit`: una unidad del portapapeles, de 1 a 255.
- `type`: un tipo de 4 letras propio (`"CELD"`).
- `buffer`, `n`: los bytes.

Después de `clip_write_text`, guarda un bloque propio unido a ese texto: si luego se copia otra cosa, el bloque deja
de valer. Así se pegan en el mismo programa unas celdas con su formato y en otros, el texto.

Ver también: [`clip_read_block`](#clip_read_block), [`clip_block_size`](#clip_block_size).

<a id="clip_write_text"></a>

#### [`clip_write_text(s)`](#clip_functions_table) → `Bool` · [índice](#indice)

- `s`: el texto, en UTF-8 (un texto normal de Dash vale si no tiene acentos; si los tiene, `latin1_to_utf8` antes).

Lo copia al portapapeles como lo leen los demás programas. Devuelve `false` si no se puede.

Ver también: [`clip_read_text`](#clip_read_text).

[Volver al índice](#indice)

<a id="text_functions"></a>

### Texto

Buscar, cortar, cambiar y convertir textos, y leer o escribir un fichero de texto entero.

Las funciones devuelven un texto nuevo: el original no cambia. Las posiciones empiezan en 0. Además de estas, el
lenguaje tiene `s.length`, `s[i]` (un carácter), `s[a:b]` (un trozo), `+` para unir, `Int(s)` y la interpolación
`"#{x}"` (manual, sección 5).

Los textos son Latin-1, un byte por carácter: la ñ y las vocales con acento ocupan uno. Un texto acaba en el primer
byte 0, así que al pasar datos de un fichero o un búfer a un texto los bytes 0 se vuelven espacios. Para datos
binarios, los búferes. Para texto UTF-8 (de la red), el grupo UTF-8.

**Ejemplo** (`tests/test_doc_texto.dash`, que también es un test: se prueba con los demás):

```dash
# Texto y búferes: leer un fichero de ajustes "clave = valor", y la cabecera de un fichero binario en un búfer.

Main
    file_write_text("RAM:ajustes.txt", "# mis ajustes\nNombre = Lorraine\n\ncolores = 32\n")
    texto = file_read_text("RAM:ajustes.txt")
    if texto == nil
        Print "no se pudo leer"
        return
    end
    for linea in str_split(texto, "\n")
        linea = str_trim(linea)
        if linea == "" or str_starts(linea, "#")
            continue
        end
        p = str_find(linea, "=")
        clave = str_lower(str_trim(linea[:p]))
        valor = str_trim(linea[p + 1:])
        if clave == "colores"
            n = Int(valor)
            Print "#{clave} -> #{n} (0x#{str_from_int(n, 16)})"
        else
            Print "#{clave} -> #{valor}"
        end
    end

    b = buffer_alloc(12)                       # una cabecera IFF: "FORM", el largo y el tipo
    str_to_buffer("FORM", b, 0)
    buffer_set_long(b, 4, 4)
    str_to_buffer("ILBM", b, 8)
    file_save("RAM:cabecera.iff", b, 12)
    buffer_fill(b, 0, 12, 0)
    n = file_load("RAM:cabecera.iff", b, 12)
    es_iff = buffer_equals(b, 0, 4, "FORM")
    Print "es un IFF de #{n} bytes: #{es_iff}"
    buffer_free(b)                             # los búferes no se liberan solos

    file_delete("RAM:ajustes.txt")
    file_delete("RAM:cabecera.iff")
    Print "fin"
end
```

**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.

<a id="text_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`file_read_text(filename)`](#file_read_text) | String | El fichero entero como texto (los bytes 0 pasan a espacios); nil si no se puede leer |  |
| [`file_write_text(filename, text)`](#file_write_text) | Bool | Escribe el texto como el fichero entero; true si se escribió todo |  |
| [`str_char(code)`](#str_char) | String | Un texto de un carácter con ese código |  |
| [`str_code(s, i)`](#str_code) | Int | El código (0-255) del carácter en la posición i; 0 fuera del texto |  |
| [`str_contains(s, sub)`](#str_contains) | Bool | Si sub está en s ("" está en todos) |  |
| [`str_ends(s, suffix)`](#str_ends) | Bool | ¿Acaba s en suffix? |  |
| [`str_find(s, sub)`](#str_find) | Int | La posición del primer sub en s; -1 si no está |  |
| [`str_find_any(s, bytes, start)`](#str_find_any) | Int | La posición en s, desde start, del primer carácter que es uno de los de bytes; -1 si no hay |  |
| [`str_find_from(s, sub, start)`](#str_find_from) | Int | La posición del primer sub en s desde start; -1 si no está |  |
| [`str_from_buffer(buffer, offset, length)`](#str_from_buffer) | String | Un texto con length bytes de un búfer desde offset (los bytes 0 pasan a espacios) |  |
| [`str_from_int(n, base)`](#str_from_int) | String | n escrito en esa base (2-36, letras en minúscula) |  |
| [`str_join(list, sep)`](#str_join) | String | Los textos de una lista [String] uno tras otro, con sep entre cada dos; "" con la lista vacía (lo contrario de str_split) |  |
| [`str_lower(s)`](#str_lower) | String | Una copia en minúsculas (Latin-1: también las letras con acento) |  |
| [`str_replace(s, from, to)`](#str_replace) | String | Una copia con cada from cambiado por to |  |
| [`str_split(s, sep)`](#str_split) | [String] | Los trozos de s entre cada sep, en una [String] nueva; con sep "" o si no está, [s] |  |
| [`str_starts(s, prefix)`](#str_starts) | Bool | ¿Empieza s por prefix? |  |
| [`str_to_buffer(s, buffer, offset)`](#str_to_buffer) | Int | Copia los bytes de s a buffer + offset; da cuántos |  |
| [`str_to_int(s, base)`](#str_to_int) | Int | El número escrito en s en esa base (2-36); Int(s) es en base 10 |  |
| [`str_trim(s)`](#str_trim) | String | Una copia sin espacios, tabuladores ni saltos de línea a los lados |  |
| [`str_upper(s)`](#str_upper) | String | Una copia en mayúsculas (Latin-1: también las letras con acento) |  |

<a id="file_read_text"></a>

#### [`file_read_text(filename)`](#text_functions_table) → `String` · [índice](#indice)

- `filename`: la ruta.

Devuelve el fichero entero como un texto, o `nil` si no se puede leer, no cabe en la memoria o pasa de
16 MB. Los bytes 0 se vuelven espacios.

Ver también: [`file_write_text`](#file_write_text), [`str_split`](#str_split).

<a id="file_write_text"></a>

#### [`file_write_text(filename, text)`](#text_functions_table) → `Bool` · [índice](#indice)

- `filename`: la ruta; si existía, se reemplaza.
- `text`: el texto.

Escribe el texto como el fichero entero. Devuelve `true` si se escribió todo.

Ver también: [`file_read_text`](#file_read_text), [`file_write_line`](#file_write_line).

<a id="str_char"></a>

#### [`str_char(code)`](#text_functions_table) → `String` · [índice](#indice)

- `code`: un código Latin-1, de 1 a 255.

Devuelve un texto de un carácter: `str_char(65)` es `"A"`.

Ver también: [`str_code`](#str_code).

<a id="str_code"></a>

#### [`str_code(s, i)`](#text_functions_table) → `Int` · [índice](#indice)

- `s`: el texto.
- `i`: la posición, desde 0.

Devuelve el código Latin-1 (0 a 255) del carácter; 0 fuera del texto. Es `Int(s[i])`.

Ver también: [`str_char`](#str_char).

<a id="str_contains"></a>

#### [`str_contains(s, sub)`](#text_functions_table) → `Bool` · [índice](#indice)

- `s`: el texto.
- `sub`: lo que se busca.

Devuelve `true` si `sub` está en `s`. `""` está en todos.

Ver también: [`str_find`](#str_find).

<a id="str_ends"></a>

#### [`str_ends(s, suffix)`](#text_functions_table) → `Bool` · [índice](#indice)

- `s`: el texto.
- `suffix`: el final.

Devuelve `true` si `s` acaba en `suffix`: `str_ends(nombre, ".iff")`.

Ver también: [`str_starts`](#str_starts).

<a id="str_find"></a>

#### [`str_find(s, sub)`](#text_functions_table) → `Int` · [índice](#indice)

- `s`: el texto.
- `sub`: lo que se busca.

Devuelve la posición de su primera aparición, o -1 si no está. Distingue mayúsculas.

Ver también: [`str_find_from`](#str_find_from), [`str_contains`](#str_contains).

<a id="str_find_any"></a>

#### [`str_find_any(s, bytes, start)`](#text_functions_table) → `Int` · [índice](#indice)

- `s`: el texto.
- `bytes`: los caracteres que valen, juntos en un texto.
- `start`: desde qué posición; una negativa es el principio.

Devuelve la posición del primer carácter que sea cualquiera de los de `bytes`, o -1 si no hay o si `start` se pasa del
final. Es la forma rápida de partir un texto por sus signos: `str_find_any(css, "{};", i)`. Con los signos escritos ahí
mismo, entre comillas, es más rápida que con ellos en una variable.

Ver también: [`str_find_from`](#str_find_from), [`buffer_find_any`](#buffer_find_any).

<a id="str_find_from"></a>

#### [`str_find_from(s, sub, start)`](#text_functions_table) → `Int` · [índice](#indice)

- `s`: el texto.
- `sub`: lo que se busca.
- `start`: desde qué posición.

Como `str_find`, empezando en `start`. Para encontrar todas: se vuelve a buscar desde la anterior más uno.

Ver también: [`str_find`](#str_find).

<a id="str_from_buffer"></a>

#### [`str_from_buffer(buffer, offset, length)`](#text_functions_table) → `String` · [índice](#indice)

- `buffer`: el búfer.
- `offset`: la posición, en bytes desde el principio.
- `length`: cuántos bytes.

Devuelve un texto con esos bytes del búfer; los bytes 0 se vuelven espacios.

Ver también: [`str_to_buffer`](#str_to_buffer).

<a id="str_from_int"></a>

#### [`str_from_int(n, base)`](#text_functions_table) → `String` · [índice](#indice)

- `n`: el número.
- `base`: la base, de 2 a 36.

Devuelve el número escrito en esa base, con letras en minúscula: `str_from_int(255, 16)` es `"ff"`. En base 10
basta la interpolación: `"#{n}"`.

Ver también: [`str_to_int`](#str_to_int).

<a id="str_join"></a>

#### [`str_join(list, sep)`](#text_functions_table) → `String` · [índice](#indice)

- `list`: una lista `[String]`.
- `sep`: lo que va entre cada dos; `""`, nada.

Devuelve un texto nuevo con los de la lista uno tras otro: `str_join(["a", "b", "c"], ", ")` es `"a, b, c"`. Con la
lista vacía, `""`. Es lo contrario de `str_split`: `str_join(lineas, "\n")` vuelve a juntar las líneas.

Ver también: [`str_split`](#str_split).

<a id="str_lower"></a>

#### [`str_lower(s)`](#text_functions_table) → `String` · [índice](#indice)

- `s`: el texto.

Devuelve una copia en minúsculas, también las letras con acento y la Ñ.

Ver también: [`str_upper`](#str_upper).

<a id="str_replace"></a>

#### [`str_replace(s, from, to)`](#text_functions_table) → `String` · [índice](#indice)

- `s`: el texto.
- `from`: lo que se cambia.
- `to`: por qué; `""` lo quita.

Devuelve una copia con cada aparición de `from` cambiada por `to`.

Ver también: [`str_find`](#str_find).

<a id="str_split"></a>

#### [`str_split(s, sep)`](#text_functions_table) → `[String]` · [índice](#indice)

- `s`: el texto.
- `sep`: el separador.

Devuelve una lista `[String]` con los trozos de `s` entre cada `sep`. Dos separadores seguidos dan un trozo `""`.
Con `sep` vacío, o si no aparece, la lista tiene solo `s`. `str_split(texto, "\n")` da las líneas.

Ver también: [`str_join`](#str_join), [`str_trim`](#str_trim), [`file_read_text`](#file_read_text).

<a id="str_starts"></a>

#### [`str_starts(s, prefix)`](#text_functions_table) → `Bool` · [índice](#indice)

- `s`: el texto.
- `prefix`: el principio.

Devuelve `true` si `s` empieza por `prefix`.

Ver también: [`str_ends`](#str_ends).

<a id="str_to_buffer"></a>

#### [`str_to_buffer(s, buffer, offset)`](#text_functions_table) → `Int` · [índice](#indice)

- `s`: el texto.
- `buffer`: el búfer, con sitio para el texto.
- `offset`: dónde se copia.

Copia los bytes del texto, sin el 0 del final, y devuelve cuántos copió.

Ver también: [`str_from_buffer`](#str_from_buffer).

<a id="str_to_int"></a>

#### [`str_to_int(s, base)`](#text_functions_table) → `Int` · [índice](#indice)

- `s`: el texto.
- `base`: la base, de 2 a 36; otra cuenta como 10.

Devuelve el número escrito al principio del texto: salta los espacios, admite un signo y lee cifras de esa base
(letras en mayúscula o minúscula) hasta la primera que no lo es. 0 si no hay ninguna. `str_to_int("ff", 16)` es
255.

Ver también: [`str_from_int`](#str_from_int).

<a id="str_trim"></a>

#### [`str_trim(s)`](#text_functions_table) → `String` · [índice](#indice)

- `s`: el texto.

Devuelve una copia sin los espacios, tabuladores y saltos de línea del principio y del final.

Ver también: [`str_split`](#str_split).

<a id="str_upper"></a>

#### [`str_upper(s)`](#text_functions_table) → `String` · [índice](#indice)

- `s`: el texto.

Devuelve una copia en mayúsculas, también las letras con acento y la ñ.

Ver también: [`str_lower`](#str_lower).

[Volver al índice](#indice)

<a id="utf8_functions"></a>

### UTF-8

Los textos de Dash son Latin-1, pero lo que llega de la red suele ser UTF-8, donde un carácter ocupa de 1 a 4
bytes. Estas funciones recorren un texto UTF-8 carácter a carácter (las posiciones son bytes) y lo pasan a
Latin-1 y al revés.

<a id="utf8_functions_table"></a>

| Función | Devuelve | Descripción | Estado |
|---|---|---|---|
| [`latin1_to_utf8(s)`](#latin1_to_utf8) | String | Un texto Latin-1 en UTF-8 (los bytes desde 128 ocupan dos) |  |
| [`utf8_char(code)`](#utf8_char) | String | Un texto con el carácter de ese punto de código en UTF-8 ("" para 0; U+FFFD si no es uno) |  |
| [`utf8_check(buffer, from, to)`](#utf8_check) | Int | La posición del primer byte, de from a to - 1 de un búfer, que no es UTF-8 válido (o empieza una secuencia cortada por to); -1 si todos lo son |  |
| [`utf8_code(s, i)`](#utf8_code) | Int | El punto de código del carácter UTF-8 en el byte i (65533 para un byte no válido, 0 fuera del texto) |  |
| [`utf8_length(s)`](#utf8_length) | Int | Cuántos caracteres UTF-8 tiene s (cada byte no válido cuenta como uno) |  |
| [`utf8_next(s, i)`](#utf8_next) | Int | La posición del carácter UTF-8 que sigue al del byte i (el largo, al final) |  |
| [`utf8_prev(s, i)`](#utf8_prev) | Int | La posición del carácter UTF-8 anterior al byte i (0 al principio) |  |
| [`utf8_to_latin1(s)`](#utf8_to_latin1) | String | Un texto UTF-8 en Latin-1: lo que Latin-1 no tiene pasa a algo parecido (“ a ", € a EUR, … a ...) o a ?, igual que los bytes no válidos |  |

<a id="latin1_to_utf8"></a>

#### [`latin1_to_utf8(s)`](#utf8_functions_table) → `String` · [índice](#indice)

- `s`: un texto de Dash (Latin-1).

Devuelve el texto en UTF-8, para mandarlo por la red o guardarlo para otros sistemas.

Ver también: [`utf8_to_latin1`](#utf8_to_latin1).

<a id="utf8_char"></a>

#### [`utf8_char(code)`](#utf8_functions_table) → `String` · [índice](#indice)

- `code`: un número Unicode.

Devuelve ese carácter en UTF-8; `""` para 0.

Ver también: [`utf8_code`](#utf8_code).

<a id="utf8_check"></a>

#### [`utf8_check(buffer, from, to)`](#utf8_functions_table) → `Int` · [índice](#indice)

- `buffer`: el búfer.
- `from`, `to`: de `from` a `to - 1`.

Devuelve la posición del primer byte que no es UTF-8 válido (o empieza un carácter cortado por `to`); -1 si todo vale.

Ver también: [`utf8_to_latin1`](#utf8_to_latin1).

<a id="utf8_code"></a>

#### [`utf8_code(s, i)`](#utf8_functions_table) → `Int` · [índice](#indice)

- `s`: el texto UTF-8.
- `i`: la posición del carácter.

Devuelve su número Unicode; 65533 para un byte que no es UTF-8 válido, 0 fuera del texto.

Ver también: [`utf8_char`](#utf8_char).

<a id="utf8_length"></a>

#### [`utf8_length(s)`](#utf8_functions_table) → `Int` · [índice](#indice)

- `s`: el texto UTF-8.

Devuelve cuántos caracteres tiene (no bytes).

Ver también: [`utf8_next`](#utf8_next).

<a id="utf8_next"></a>

#### [`utf8_next(s, i)`](#utf8_functions_table) → `Int` · [índice](#indice)

- `s`: el texto UTF-8.
- `i`: la posición de un carácter, en bytes.

Devuelve dónde empieza el siguiente carácter; al final, el largo del texto.

Ver también: [`utf8_prev`](#utf8_prev), [`utf8_code`](#utf8_code).

<a id="utf8_prev"></a>

#### [`utf8_prev(s, i)`](#utf8_functions_table) → `Int` · [índice](#indice)

- `s`: el texto UTF-8.
- `i`: una posición en bytes.

Devuelve dónde empieza el carácter anterior; 0 al principio.

Ver también: [`utf8_next`](#utf8_next).

<a id="utf8_to_latin1"></a>

#### [`utf8_to_latin1(s)`](#utf8_functions_table) → `String` · [índice](#indice)

- `s`: el texto UTF-8.

Devuelve el texto en Latin-1, para enseñarlo con las fuentes del Amiga. Lo que Latin-1 no tiene pasa a algo
parecido (las comillas curvas a rectas, € a EUR) o a `?`.

Ver también: [`latin1_to_utf8`](#latin1_to_utf8).

[Volver al índice](#indice)
