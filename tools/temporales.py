"""La carpeta temporal de una tanda (tests, fuzz, ./dash...), para que no queden restos en /tmp.

    import temporales
    temporales.preparar()

Desde ahí, lo temporal de este programa y de los que lanza (tempfile, clang, wine, T: y RAM: de los programas de Dash) va a
una carpeta suya, <tmp>/dash-tmp-<uid>/t-XXXXXXXX, por $TMPDIR. Se borra al acabar y también con SIGTERM o SIGHUP (timeout,
una terminal que se cierra), que en Python no pasan por los `with` ni por atexit. Con SIGKILL no hay quien limpie: cada
carpeta lleva un cerrojo que el sistema suelta al morir su dueño, y la tanda siguiente borra las que ya no lo tienen
echado. Un programa lanzado desde otro ya preparado usa la carpeta de ese.

Lo que no cabe en /tmp, que suele estar en la memoria, a otro sitio con el mismo trato: temporales.carpeta("~/.cache/x")."""
import atexit
import contextlib
import os
import shutil
import signal
import stat
import tempfile
import threading
import time

try:
    import fcntl
except ImportError:
    fcntl = None                    # (Windows: lo de siempre, cada TemporaryDirectory con su limpieza)

VAR = "DASH_TEMPORAL"
VIEJA = 3600                        # (sin cerrojo aún, o a medio borrar por otro: solo si lleva una hora así)


@contextlib.contextmanager
def cerrojo(ruta):
    """Uno solo a la vez entre programas (y entre los hilos de uno): para hacer un fichero que otro puede estar haciendo ahora
    mismo, como las bibliotecas que se guardan de una vez para otra. En Windows, o en una carpeta donde no se puede
    escribir (un paquete instalado, que lo trae todo hecho), nada"""
    try:
        f = open(ruta, "w") if fcntl else None
    except OSError:
        f = None
    if f is None:
        yield
        return
    with f:
        fcntl.flock(f, fcntl.LOCK_EX)
        yield


_mias = {}                          # carpeta: su cerrojo, abierto mientras viva el programa
_pid = None


def _barrer(cajon):
    """Borra las carpetas de las tandas que ya no viven"""
    for n in os.listdir(cajon):
        if not n.startswith(("t-", "nueva-")):
            continue
        d = os.path.join(cajon, n)
        try:
            f = open(os.path.join(d, "cerrojo"), "rb") if n.startswith("t-") else None
        except OSError:
            f = None
        try:
            if f:
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
            elif time.time() - os.lstat(d).st_mtime < VIEJA:
                continue
            shutil.rmtree(d, ignore_errors=True)
        except OSError:
            pass                    # (su dueño vive, o la ha borrado otro)
        finally:
            if f:
                f.close()


def _quitar():
    if os.getpid() == _pid:         # (y no el hijo de un fork)
        for d in _mias:
            shutil.rmtree(d, ignore_errors=True)


def _cortado(num, _):
    _quitar()
    signal.signal(num, signal.SIG_DFL)
    os.kill(os.getpid(), num)       # (y acaba como si no se hubiera tocado la señal)


def carpeta(cajon):
    """Una carpeta nueva dentro de cajon, que se borra al acabar este programa, al pararlo o, si murió de golpe, la próxima
    vez que se pida una ahí"""
    global _pid
    cajon = os.path.expanduser(str(cajon))
    os.makedirs(cajon, exist_ok=True)
    if fcntl is None:
        d = tempfile.mkdtemp(dir=cajon)
        atexit.register(shutil.rmtree, d, ignore_errors=True)
        return d
    _barrer(cajon)
    # (con el cerrojo ya echado cuando pasa a llamarse t-: quien barra a la vez no la ve a medias)
    nueva = tempfile.mkdtemp(prefix="nueva-", dir=cajon)
    cerrojo = open(os.path.join(nueva, "cerrojo"), "wb")
    fcntl.flock(cerrojo, fcntl.LOCK_EX | fcntl.LOCK_NB)
    d = os.path.join(cajon, "t-" + os.path.basename(nueva)[len("nueva-"):])
    os.rename(nueva, d)
    if not _mias:
        _pid = os.getpid()
        atexit.register(_quitar)
        if threading.current_thread() is threading.main_thread():
            for s in (signal.SIGTERM, signal.SIGHUP):
                if signal.getsignal(s) == signal.SIG_DFL:      # (con nohup, SIGHUP sigue sin hacer nada)
                    signal.signal(s, _cortado)
    _mias[d] = cerrojo
    return d


def preparar():
    """Pone la carpeta de esta tanda; no hace nada si ya está puesta, aquí o en quien lanzó este programa"""
    puesta = os.environ.get(VAR)
    if fcntl is None or (puesta and puesta == os.environ.get("TMPDIR") and os.path.isdir(puesta)):
        return
    cajon = os.path.join(tempfile.gettempdir(), f"dash-tmp-{os.getuid()}")
    try:
        os.mkdir(cajon, 0o700)
    except FileExistsError:
        s = os.lstat(cajon)
        if not stat.S_ISDIR(s.st_mode) or s.st_uid != os.getuid():
            return                  # (/tmp es de todos: si no es de fiar, como siempre)
    except OSError:
        return
    os.environ[VAR] = os.environ["TMPDIR"] = tempfile.tempdir = carpeta(cajon)
