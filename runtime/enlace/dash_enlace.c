/* Los nombres del runtime de ./dash (el directo) que puede pedir un C de @link, para que enlace también con
   ./dash --gcc: ahí el fin de Main, exit() y abort() van por la lista de salida de libnix, que es la que limpia.
   Va en una biblioteca: solo entra en el programa que los pide (el libvideo.a de Tachyon). */
#include <stdlib.h>

/* acaba el programa con ese código y su limpieza */
void _dash_quit(int code)
{
    exit(code);
}

/* la limpieza de _dash_quit: aquí la hace exit() */
void _dash_finish(void)
{
}
