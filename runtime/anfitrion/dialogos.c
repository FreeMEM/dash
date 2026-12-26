/* Los diálogos de ficheros de Dash en un escritorio (dialog_file, dialog_file_at, dialog_drawer, file_open_dialog y
   file_save_dialog; Dash 3.0): el del sistema. Va aparte de plat.c porque en Windows pide windows.h. Aquí llega ya todo
   en rutas del sistema y en UTF-8: lo prepara dash_plat_dialogo, en runtime/dashos/dos.c.

   - Windows: IFileDialog, el de siempre de Windows, para abrir, guardar y elegir carpeta. ole32.dll se carga al usarlo.
   - Linux: zenity o kdialog, el que haya (kdialog antes, en KDE). Se lanzan con sus argumentos en una lista, sin
     pasar por una shell: el título y el nombre pueden venir de una web. No se usa el portal de escritorio
     (org.freedesktop.portal.FileChooser): pide D-Bus, un bucle propio para su señal de respuesta y un "backend" con
     selector, que no todos los escritorios tienen; zenity y kdialog valen también en un programa de consola y sin D-Bus.
     Si no hay ninguno, o no hay sesión gráfica, sale un aviso: un "" callado parecería "cancelado".

   dash_dialogo_sistema(modo, ...): modo 0 abrir, 1 guardar, 2 cajón; globs, los patrones separados por ';' ("" todo);
   cajon, uno que existe; nombre, el fichero ya puesto o "". 1 y la ruta en out, 0 si se canceló, -1 si no se pudo (ya
   avisado). */
#ifndef _WIN32
#define _GNU_SOURCE                               /* pipe2, strcasestr */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dash_dialogo_sistema(int modo, const char *titulo, const char *globs, const char *cajon, const char *nombre,
                         char *out, unsigned long cap);
void dash_dialogo_aviso(const char *titulo, const char *es, const char *en);

#ifdef _WIN32
/* ======== Windows ======== */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>

/* UTF-8 a UTF-16, con malloc */
static WCHAR *ancho(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    WCHAR *w = malloc(((size_t)(n > 0 ? n : 0) + 1) * sizeof(WCHAR));
    if (!w) return NULL;
    w[0] = 0;
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static int castellano(void) { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH; }

/* La ventana del programa, para que el diálogo salga encima y con ella parada: la activa o la primera que se ve */
static BOOL CALLBACK primera(HWND h, LPARAM p)
{
    if (!IsWindowVisible(h)) return TRUE;
    *(HWND *)p = h;
    return FALSE;
}
static HWND duena(void)
{
    HWND h = GetActiveWindow();
    if (!h) EnumThreadWindows(GetCurrentThreadId(), primera, (LPARAM)&h);
    return h;
}

void dash_dialogo_aviso(const char *titulo, const char *es, const char *en)
{
    const char *s = castellano() ? es : en;
    WCHAR *t = ancho(titulo && *titulo ? titulo : "Dash"), *w = ancho(s);
    fprintf(stderr, "%s\n", s);
    fflush(stderr);
    if (t && w) MessageBoxW(duena(), w, t, MB_OK | MB_ICONWARNING);
    free(t);
    free(w);
}

typedef HRESULT (WINAPI *Iniciar)(LPVOID, DWORD);
typedef void (WINAPI *Acabar)(void);
typedef HRESULT (WINAPI *Crear)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);
typedef void (WINAPI *Soltar)(LPVOID);

int dash_dialogo_sistema(int modo, const char *titulo, const char *globs, const char *cajon, const char *nombre,
                         char *out, unsigned long cap)
{
    HMODULE ole = LoadLibraryW(L"ole32.dll");
    Iniciar iniciar = ole ? (Iniciar)(void *)GetProcAddress(ole, "CoInitializeEx") : NULL;
    Acabar acabar = ole ? (Acabar)(void *)GetProcAddress(ole, "CoUninitialize") : NULL;
    Crear crear = ole ? (Crear)(void *)GetProcAddress(ole, "CoCreateInstance") : NULL;
    Soltar soltar = ole ? (Soltar)(void *)GetProcAddress(ole, "CoTaskMemFree") : NULL;
    IFileDialog *d = NULL;
    IShellItem *it = NULL;
    WCHAR *wt = ancho(titulo), *wg = ancho(globs), *wc = ancho(cajon), *wn = ancho(nombre), *ruta = NULL;
    HRESULT hr = E_FAIL, com = E_FAIL;
    int r = -1;
    if (iniciar && acabar && crear && soltar && wt && wg && wc && wn) {
        com = iniciar(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);   /* (si ya estaba, de otro modo, vale) */
        hr = crear(modo == 1 ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                   &IID_IFileDialog, (void **)&d);
    }
    if (SUCCEEDED(hr)) {
        DWORD op = 0;
        WCHAR *p, entero[1024];
        COMDLG_FILTERSPEC f[2] = { { wg, wg }, { castellano() ? L"Todos los ficheros" : L"All files", L"*.*" } };
        IFileDialog_GetOptions(d, &op);
        op |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_PATHMUSTEXIST;
        op |= modo == 0 ? FOS_FILEMUSTEXIST : modo == 1 ? FOS_OVERWRITEPROMPT : FOS_PICKFOLDERS;
        IFileDialog_SetOptions(d, op);
        if (*wt) IFileDialog_SetTitle(d, wt);
        if (modo != 2 && *wg) IFileDialog_SetFileTypes(d, 2, f);
        for (p = wc; *p; p++) if (*p == L'/') *p = L'\\';
        if (*wc && GetFullPathNameW(wc, 1024, entero, NULL) < 1024 &&
            SUCCEEDED(SHCreateItemFromParsingName(entero, NULL, &IID_IShellItem, (void **)&it))) {
            IFileDialog_SetFolder(d, it);
            IShellItem_Release(it);
            it = NULL;
        }
        if (*wn) IFileDialog_SetFileName(d, wn);
        hr = IFileDialog_Show(d, duena());
        if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) r = 0;
        else if (SUCCEEDED(hr) && SUCCEEDED(IFileDialog_GetResult(d, &it))) {
            if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &ruta))) {
                if (WideCharToMultiByte(CP_UTF8, 0, ruta, -1, out, (int)cap, NULL, NULL) > 0) {
                    char *q;
                    for (q = out; *q; q++) if (*q == '\\') *q = '/';     /* (como las demás rutas de Dash) */
                    r = 1;
                }
                soltar(ruta);
            }
            IShellItem_Release(it);
        }
        IFileDialog_Release(d);
    }
    free(wt); free(wg); free(wc); free(wn);
    if (SUCCEEDED(com)) acabar();
    if (r < 0) dash_dialogo_aviso(titulo, "Windows no ha podido abrir el diálogo de ficheros.",
                                  "Windows could not open the file dialog.");
    return r;
}

#else
/* ======== Linux (y otros con POSIX) ======== */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <strings.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

/* Las ventanas de SDL del programa, si las tiene (runtime/anfitrion/dialogo_sdl.h; sin ellas, NULL): atenderlas mientras
   el diálogo está abierto, para que el escritorio no las dé por colgadas, y un aviso en una ventana */
extern __attribute__((weak)) void dash_sdl_atiende(void);
extern __attribute__((weak)) void dash_sdl_aviso(const char *titulo, const char *texto);

/* El valor que manda para una categoría del locale: LC_ALL, la suya o LANG */
static const char *locale_de(const char *cat)
{
    const char *v = getenv("LC_ALL");
    if (!v || !*v) v = getenv(cat);
    if (!v || !*v) v = getenv("LANG");
    return v ? v : "";
}
static int castellano(void) { return !strncmp(locale_de("LC_MESSAGES"), "es", 2); }

void dash_dialogo_aviso(const char *titulo, const char *es, const char *en)
{
    const char *s = castellano() ? es : en;
    fprintf(stderr, "%s\n", s);
    fflush(stderr);
    if (dash_sdl_aviso) dash_sdl_aviso(titulo && *titulo ? titulo : "Dash", s);
}

/* Lanza argv (del PATH, sin shell) y espera a que acabe; lo que escribe, en out. Su código, o -1 si no se pudo lanzar */
static int lanza(char *const argv[], char *out, unsigned long cap)
{
    posix_spawn_file_actions_t fa;
    pid_t pid;
    int fd[2], r, st = 0;
    unsigned long n = 0;
    char **env = environ, **copia = NULL;
    const char *ct = locale_de("LC_CTYPE");
    /* (los textos van en UTF-8; con el locale "C", zenity no acepta un título con tildes) */
    if (!strcasestr(ct, "utf-8") && !strcasestr(ct, "utf8")) {
        unsigned long i, k = 0;
        for (i = 0; environ[i]; i++) ;
        if ((copia = malloc((i + 2) * sizeof *copia))) {
            for (i = 0; environ[i]; i++) if (strncmp(environ[i], "LC_ALL=", 7)) copia[k++] = environ[i];
            copia[k++] = (char *)"LC_ALL=C.UTF-8";
            copia[k] = NULL;
            env = copia;
        }
    }
    /* (CLOEXEC: otro programa que se lance a la vez no debe quedarse con la tubería) */
    if (pipe2(fd, O_CLOEXEC) < 0) { free(copia); return -1; }
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&fa, fd[1], 1);
    r = posix_spawnp(&pid, argv[0], &fa, NULL, argv, env);
    posix_spawn_file_actions_destroy(&fa);
    free(copia);
    close(fd[1]);
    if (r) { close(fd[0]); return -1; }
    for (;;) {
        struct pollfd p = { fd[0], POLLIN, 0 };
        char buf[512];
        ssize_t k;
        if (dash_sdl_atiende) dash_sdl_atiende();
        r = poll(&p, 1, dash_sdl_atiende ? 30 : -1);
        if (r == 0 || (r < 0 && errno == EINTR)) continue;
        k = read(fd[0], buf, sizeof buf);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) break;
        if (n + (unsigned long)k < cap) memcpy(out + n, buf, (size_t)k);
        n += (unsigned long)k;
    }
    close(fd[0]);
    if (n >= cap) n = 0;                          /* (no cabe: como si no se pudiera; no una ruta cortada) */
    if (n && out[n - 1] == '\n') n--;
    out[n] = 0;
    while (waitpid(pid, &st, 0) < 0)
        if (errno != EINTR) return n ? 0 : 1;     /* (el programa no guarda a sus hijos: por lo que escribió) */
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}

/* Un trozo más en b (con su tope) */
static void pon(char *b, unsigned long cap, const char *s)
{
    unsigned long n = strlen(b);
    snprintf(b + n, cap - n, "%s", s);
}

/* "*.lha;*.zip" como lo quieren: separados por espacios. En el Amiga las mayúsculas dan igual y en estos diálogos no: con
   cajas, "*.[lL][hH][aA]" (zenity); con mayus, también los mismos en mayúsculas (kdialog enseña el patrón tal cual) */
static void patrones(const char *globs, int cajas, int mayus, char *b, unsigned long cap)
{
    unsigned long n = 0;
    const char *p;
    int vuelta;
    for (vuelta = 0; vuelta <= mayus; vuelta++) {
        if (vuelta && n + 1 < cap) b[n++] = ' ';
        for (p = globs; *p && n + 5 < cap; p++) {
            int c = (unsigned char)*p, letra = c < 128 && isalpha(c);
            if (c == ';') b[n++] = ' ';
            else if (cajas && letra) {
                b[n++] = '[';
                b[n++] = (char)tolower(c);
                b[n++] = (char)toupper(c);
                b[n++] = ']';
            } else b[n++] = (char)(vuelta && letra ? toupper(c) : c);
        }
    }
    b[n] = 0;
}

int dash_dialogo_sistema(int modo, const char *titulo, const char *globs, const char *cajon, const char *nombre,
                         char *out, unsigned long cap)
{
    static char titarg[1100], inicio[2100], filtro[2400], lista[512];
    const char *todos = castellano() ? "Todos los ficheros" : "All files";
    const char *esc = getenv("XDG_CURRENT_DESKTOP"), *x = getenv("DISPLAY"), *w = getenv("WAYLAND_DISPLAY");
    int kde = esc && strstr(esc, "KDE") != NULL, i, n, r, alguno = 0;
    if (!(x && *x) && !(w && *w)) {
        dash_dialogo_aviso(titulo, "No se puede abrir el diálogo de ficheros: no hay una sesión gráfica.",
                           "Cannot open the file dialog: there is no graphical session.");
        return -1;
    }
    for (i = 0; i < 2; i++) {
        char *a[12];
        n = 0;
        inicio[0] = 0;
        if (kde ? i == 0 : i == 1) {
            a[n++] = (char *)"kdialog";
            if (*titulo) {
                snprintf(titarg, sizeof titarg, "--title=%s", titulo);
                a[n++] = titarg;
            }
            a[n++] = (char *)(modo == 0 ? "--getopenfilename" : modo == 1 ? "--getsavefilename" : "--getexistingdirectory");
            snprintf(inicio, sizeof inicio, "%s%s%s", cajon, cajon[strlen(cajon) - 1] == '/' ? "" : "/", nombre);
            a[n++] = inicio;                      /* (empieza por '/': no se toma por una opción) */
            if (modo != 2 && *globs) {
                char con[1024];
                patrones(globs, 0, 0, lista, sizeof lista);
                patrones(globs, 0, 1, con, sizeof con);
                snprintf(filtro, sizeof filtro, "%s (%s)\n%s (*)", lista, con, todos);
                a[n++] = filtro;
            }
        } else {
            a[n++] = (char *)"zenity";
            a[n++] = (char *)"--file-selection";
            if (*titulo) {
                snprintf(titarg, sizeof titarg, "--title=%s", titulo);
                a[n++] = titarg;
            }
            snprintf(inicio, sizeof inicio, "--filename=%s%s%s", cajon, cajon[strlen(cajon) - 1] == '/' ? "" : "/", nombre);
            a[n++] = inicio;
            if (modo == 1) {
                a[n++] = (char *)"--save";
                a[n++] = (char *)"--confirm-overwrite";   /* (zenity 3 no pregunta sin esto; el 4, siempre) */
            }
            if (modo == 2) a[n++] = (char *)"--directory";
            if (modo != 2 && *globs) {
                static char otro[64];
                char con[2048];
                patrones(globs, 0, 0, lista, sizeof lista);
                patrones(globs, 1, 0, con, sizeof con);
                filtro[0] = 0;
                pon(filtro, sizeof filtro, "--file-filter=");
                pon(filtro, sizeof filtro, lista);
                pon(filtro, sizeof filtro, " | ");
                pon(filtro, sizeof filtro, con);
                a[n++] = filtro;
                snprintf(otro, sizeof otro, "--file-filter=%s | *", todos);
                a[n++] = otro;
            }
        }
        a[n] = NULL;
        r = lanza(a, out, cap);
        if (r == 0 && out[0] == '/') return 1;
        if (r == 1) return 0;                     /* (los dos: 1 es "cancelar") */
        if (r >= 0) alguno = 1;                   /* (está, pero falló: se prueba el otro) */
    }
    if (alguno)
        dash_dialogo_aviso(titulo, "No se ha podido abrir el diálogo de ficheros: zenity o kdialog han fallado.",
                           "Could not open the file dialog: zenity or kdialog failed.");
    else
        dash_dialogo_aviso(titulo, "No se puede abrir el diálogo de ficheros: falta zenity o kdialog. Instala uno de los dos.",
                           "Cannot open the file dialog: zenity or kdialog is missing. Install one of them.");
    return -1;
}
#endif
