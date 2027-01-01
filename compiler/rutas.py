"""El nombre de un fichero para lo que se queda dentro del programa: los avisos de error y los de --memcheck.

Con una ruta del PC entera ("/home/...", la que dan los empaquetadores), se vería en el ordenador de quien usa el
programa. Va desde la carpeta de Dash ("lib/json.dash") o desde la del programa ("tema.dash", "../lib/x.dash"). Una ruta
relativa se queda como se dio. En el camino directo, visible_name (dashc/src/parser.c)."""
import os

CASA = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def visible(fichero, principal):
    if not os.path.isabs(fichero):
        return fichero
    casa = os.path.normpath(os.environ.get("DASH_HOME") or CASA)
    if os.path.isabs(casa) and fichero.startswith(casa.rstrip(os.sep) + os.sep):
        nombre = fichero[len(casa.rstrip(os.sep)) + 1:]
    elif not os.path.isabs(principal):
        nombre = os.path.basename(fichero)
    else:
        try:
            nombre = os.path.relpath(fichero, os.path.dirname(principal))
        except ValueError:                       # (Windows: en otra unidad)
            nombre = os.path.basename(fichero)
    return nombre.replace(os.sep, "/")
