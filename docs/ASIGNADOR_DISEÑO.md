# Asignador de bloques pequeños y medianos

Diseño del 2026-12-07 (lo pidió jefe-dash). Trata dos cosas: la memoria que Tachyon deja retenida en charcos casi
vacíos, y los bloques de 129 B a 2 KB, que iban al pool de exec. Se probaron dos vías: la A se descartó y la B es la
que está hecha. [English](ASIGNADOR_DISEÑO.en.md)

## Antes

- **Hasta 128 B**: 16 clases de 8 en 8. Cada clase tiene una lista de libres global, que es una pila. Los bloques
  salen de charcos propios: el primero de 16 bloques, y cada uno siguiente con el doble, hasta 4 KB. Los bloques no
  llevan cabecera y un bloque no sabe de qué charco es.
- **De 129 B a 1 KB**: van al pool de exec, en charcos de 4 KB. En 3.1, `AllocPooled` y `FreePooled` recorren la
  lista de charcos del pool en cada llamada: 2000 ciclos o más en un 68000.
- **`mem_trim`** devuelve los charcos que tienen todos sus bloques libres. Busca el charco de cada bloque libre con
  una tabla por página de 4 KB (#260).

## El problema medido (Tachyon en Linux, búsqueda de YouTube y rueda, a los 60 s)

| | |
|---|---|
| Charcos de bloques pequeños | 28.999 (82,5 MB) |
| Libre dentro de ellos | 46,2 MB (56 %) |
| Con un 10 % vivo o menos | 2.883 (8 MB) |
| Con la mitad viva o menos | 16.146 (47,8 MB) |

Las listas de libres son pilas y no miran de qué charco es cada bloque. Por eso los objetos de vida larga y los de
vida corta acaban mezclados en los mismos charcos, y basta un bloque vivo para que un charco no vuelva al sistema.

## Vía A, descartada: charcos alineados con cuenta propia

Cada charco ocupa un tamaño fijo y empieza en una dirección múltiplo de ese tamaño. Así, el charco de un bloque es
`b & ~(tamaño - 1)`. Cada charco lleva su lista de libres y su cuenta. Al soltar, el charco que se vacía vuelve al
sistema en el acto, y al pedir se toma primero de los más llenos.

Se hizo entera (rama local `asignador-a`) y se midió con `tools/bench.py`, ciclo a ciclo:

| | A500 | A1200 |
|---|---|---|
| `struct_new_field` | +18,4 % | +17,3 % |
| `array_literal_new` | +15,5 % | +16,5 % |
| `nested_struct_new` | +7,5 % | +6,5 % |
| `mem_medium_1000` | -6 % | |

- **Soltar pasa de unos 50 ciclos a unos 140.** Hay que hallar la clase, leer la máscara, tocar la cabecera, contar y
  comparar. Pedir pasa de unos 60 a unos 85.
- **Con una máscara fija y una cuenta atrás seguiría en un 5-7 %.** Cualquier cuenta por charco al soltar lo encarece,
  y el límite era un 1-2 %.
- **En un A500 sin Fast y con la memoria troceada, alinear fallaba.** Se pedía `AllocMem` del doble para buscar sitio,
  pero los huecos eran menores que eso. El programa se quedaba sin memoria y una lista salía vacía. Se habría
  arreglado buscando el hueco alineado en la lista de memoria de exec, dentro de `Forbid`.

## Vía B, la hecha: pedir y soltar como antes, y `mem_trim` ordena

**Pedir y soltar no cambian.** Siguen las pilas globales por clase, con las mismas instrucciones.

**Clases medianas.** De 129 B a 2 KB hay 16 clases más, cuatro por cada potencia de dos: 160, 192, 224, 256, 320...
2048. Van por las mismas listas que las pequeñas.
- Sus charcos empiezan en 4 bloques y doblan hasta 4 KB (8 KB con bloques de 2 KB).
- Se entregan a cero, como los del pool.
- Lo que pasa de 2 KB sigue en el pool.
- Con poca memoria al empezar (menos de 1,5 MB, un A500), lo mediano sigue en el pool, como antes.
- Soltar un bloque mediano va en una función aparte, no en línea. En línea, `_dash_obj_free` guardaba un registro
  más en cada llamada, y eso daba un +5 % en `struct_new_field`.

**`mem_trim` ordena las listas.** Ya contaba los libres de cada charco. Ahora, además:
1. Devuelve los charcos vacíos, como antes.
2. En las clases que tienen charcos casi vacíos (un 25 % vivo o menos), rehace la lista. Primero van los bloques de
   los charcos con la mitad viva o más, y luego los de los demás.
3. Los bloques de los casi vacíos van a una **reserva**. La reserva solo se usa cuando la lista y el último charco no
   tienen nada, antes de pedir un charco nuevo.

Así, lo nuevo llena los charcos llenos y los casi vacíos no reciben objetos nuevos. Cuando mueren los pocos que les
quedan, se vacían y el siguiente `mem_trim` los devuelve.

Recorre los bloques libres dos veces como mucho, y la segunda solo en las clases que hay que ordenar.

**Lo que no hace.** Solo ayuda a los programas que llaman a `mem_trim`, como Tachyon cada 2 s. No mueve los objetos
vivos: los de vida larga que ya están repartidos por muchos charcos siguen allí.

## Memoria fija

| | Antes | Vía B |
|---|---|---|
| Clases pequeñas, peor caso (las 16 usadas) | 17 KB | 17 KB |
| Clases medianas, peor caso (las 16 usadas) | en el pool | 49 KB (4 bloques de cada clase) |
| A500 con menos de 1,5 MB | | lo mediano en el pool: 17 KB |
| Cabecera de un charco | 16 B | 16 B (24 con punteros de 64 bits) |

## Medidas

`tools/bench.py`, ciclo a ciclo, main frente a la vía B:

| | A500 | A1200 |
|---|---|---|
| `struct_new_field` | +0,6 % | -2,1 % |
| `array_literal_new` | -1,0 % | +0,3 % |
| `nested_struct_new` | -1,1 % | -1,8 % |
| `string_concat_int` | 0,0 % | +0,6 % |
| `string_return` | -0,7 % | -2,2 % |
| `string_chars_26` | +3,1 % | 0,0 % |
| `mem_medium_1000` (nuevo) | -6,8 % | -5,7 % |
| `mem_trim_2000` | -4,2 % | -3,4 % |

- `string_chars_26` sube un 3 % solo en el A500 y no cambia en el A1200. Otros que no piden memoria se mueven igual en
  el A500 (`for_each_10`, +2,1 %).
- **Prueba con charcos casi vacíos** (`tests/test_mem_trim_reserva.dash`, A1200): `mem_trim` devuelve 190.800 bytes,
  frente a 93.104 en main.
- **Tachyon en Linux** (búsqueda de YouTube, rueda y vuelta a la página de inicio): no se ve diferencia. De una
  ejecución a otra cambia más que entre los dos asignadores (de 68 a 155 MB en charcos pequeños). Ahí no se cumple el
  objetivo de bajar los MB retenidos.
- **Hallazgo en Tachyon**: tras volver a la página de inicio, a los 90 s seguía habiendo entre 26 y 88 MB en charcos
  **del todo vacíos**, que `mem_trim` habría devuelto. Tachyon llama a `mem_trim` desde `tic`, y `tic` solo corre si
  hay un temporizador puesto; una página quieta no pone ninguno. Es lo más probable, pero no está comprobado. Se
  arreglaría en Tachyon, con un último `tic` al quedarse quieto.

## Pruebas

- `tests/test_mem_trim_reserva.dash` (nuevo) y `dashc/tests/memoria_reserva.dash`.
- `test_mem_trim` y `test_mem_trim_parcial`, con `--memcheck`, en A500 y A1200 y por los dos caminos.
- `tests/runtime/host_harness.c`: el runtime en el PC, también con AddressSanitizer.
- `python3 tests/run_tests.py`.
