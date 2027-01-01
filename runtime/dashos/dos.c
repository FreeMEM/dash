/* Ficheros y cajones de Dash en DashOS (docs/DASHOS_VENTANAS_LOOP.md, fase 2): lo que el runtime toma de dos.library
   (Open, Read, Write, Seek, Lock, Examine, ExNext, CreateDir, DeleteFile, Rename...), sobre el servicio "archivos" de
   DashOS (docs/referencia/servicios.md de DashOS) o, con DASH_PLAT_LINUX, sobre las llamadas de Linux (qemu-aarch64).
   Va al final de plat.c (#include): usa sus llamadas al sistema y su memoria.

   Un nombre del Amiga ("LOCALE:Catalogs/x", "lista.txt") es un sitio: una raíz y un camino desde ella. Provisional
   hasta que el runtime lea las asignaciones de DashOS (rama "asignaciones", ya en revision):
   - DashOS: SYS: y PROGDIR: son la raíz del cliente (asa 0), LOCALE: su cajón Locale; Elegido: los ficheros que eligió
     el usuario en el selector y Carpeta: los cajones (dash_plat_dialogo). Sin volumen, desde el
     cajón actual (CurrentDir; al empezar, la raíz).
   - Linux: X: es $DASH_X_DIR (DASH_RAM_DIR, DASH_T_DIR, DASH_ENV_DIR...); sin ella, LOCALE: es Locale y SYS: y
     PROGDIR: el cajón actual; los demás no están.
   Un camino que sube ("/x", "a//b") no vale. */

#define DOS_CAMINO 256

typedef struct { long root; char path[DOS_CAMINO]; } DSitio;
typedef struct { long size, date, type, prot; char comment[80]; } DInfo;

/* DashOS: el cajón actual de quien lanzó el programa (el Shell, por su canal de arranque: dash_arranque de kit-c) es el
   cajón actual al empezar, y PROGDIR: el cajón del programa (el del nombre con que se le llamó: "X/Prog" desde el
   actual, "SYS:X/Prog" tal cual; sin cajón, el actual). Sin canal (la barra, el dock), los dos son la raíz. */
#if !defined(DASH_PLAT_POSIX) && !defined(DASH_PLAT_LINUX)
int dash_arranque(char *actual, int cap, char *llamada, int cap_llamada) __attribute__((weak));
int dash_resolver(const char *camino, int capa, char *sub, int cap) __attribute__((weak));
#endif
static int dos_arranque_hecho = 0, dos_hay_inicio = 0, dos_hay_prog = 0;
static DSitio dos_inicio, dos_prog;
static int dos_sitio(const char *name, DSitio *s);

static void dos_arranque(void)
{
#if !defined(DASH_PLAT_POSIX) && !defined(DASH_PLAT_LINUX)
    static char a[DOS_CAMINO], l[DOS_CAMINO];
    char *corte;
    int i;
    if (dos_arranque_hecho) return;
    dos_arranque_hecho = 1;
    if (!dash_arranque || dash_arranque(a, sizeof a, l, sizeof l) <= 0) return;
    dos_hay_inicio = dos_sitio(a, &dos_inicio);
    corte = NULL;
    for (i = 0; l[i]; i++)
        if (l[i] == '/') corte = l + i;
        else if (l[i] == ':' && !corte) corte = l + i + 1;
    if (corte) {
        *corte = 0;
        dos_hay_prog = dos_sitio(l, &dos_prog);
    } else if (dos_hay_inicio) {
        dos_prog = dos_inicio;
        dos_hay_prog = 1;
    }
#else
    dos_arranque_hecho = 1;
#endif
}
   /* type: 1 fichero, 2 cajón, 3 enlace */

/* La protección del Amiga (fib_Protection: 0-3 d e w r puestos = no se puede; 4 a, 5 p, 6 s, 7 h) desde los permisos de
   Unix del dueño y los bits del Amiga del servicio de archivos (1 a, 2 p, 4 s, 8 h, 16 no borrar), y al revés */
static long dos_prot(long modo, long amiga)
{
    return (modo & 0400 ? 0 : 8) | (modo & 0200 ? 0 : 4) | (modo & 0100 ? 0 : 2) | (amiga & 16 ? 1 : 0) |
           (amiga & 1 ? 16 : 0) | (amiga & 2 ? 32 : 0) | (amiga & 4 ? 64 : 0) | (amiga & 8 ? 128 : 0);
}
static long dos_modo(long prot, long modo) { return (modo & 07077) | (prot & 8 ? 0 : 0400) | (prot & 4 ? 0 : 0200) | (prot & 2 ? 0 : 0100); }
static long __attribute__((unused)) dos_amiga(long prot)
{
    return (prot & 16 ? 1 : 0) | (prot & 32 ? 2 : 0) | (prot & 64 ? 4 : 0) | (prot & 128 ? 8 : 0) | (prot & 1 ? 16 : 0);
}

/* Junta base y resto en out ("a" + "b/c" = "a/b/c"), sin '/' de más; 0 si no cabe o el resto sube */
static int dos_juntar(const char *base, const char *resto, char *out)
{
    unsigned long n = 0;
    const char *p;
    if (*resto == '/') return 0;
    for (p = resto; *p; p++)
        if (*p == '/' && p[1] == '/') return 0;
    for (; *base && n + 1 < DOS_CAMINO; base++) out[n++] = *base;
    if (n && out[n - 1] != '/' && *resto && n + 1 < DOS_CAMINO) out[n++] = '/';
    for (; *resto && n + 1 < DOS_CAMINO; resto++) out[n++] = *resto;
    if (*base || *resto) return 0;
    while (n && out[n - 1] == '/') n--;
    out[n] = 0;
    return 1;
}

typedef struct DLock DLock;
static DLock *dos_actual;                 /* CurrentDir: NULL, la raíz (o el cajón actual de Linux) */
static int dos_sitio(const char *name, DSitio *s);

/* El último nombre de un camino */
static const char *dos_ultimo(const char *path)
{
    const char *u = path, *p;
    for (p = path; *p; p++)
        if (*p == '/' || *p == ':') u = p + 1;
    return u;
}

#if defined(DASH_PLAT_POSIX)
/* ======== un escritorio (Linux, macOS): la libc del sistema ========
   Un nombre con volumen del Amiga usa $DASH_X_DIR (como en Linux con qemu); sin ella, LOCALE: es Locale y SYS: y
   PROGDIR: el cajón actual. Un camino de Unix ("/home/x/y") vale tal cual; en Windows, también "C:/x" y "C:\\x".
   Windows (la ucrt, fase E6) no tiene pread, lstat ni enlaces: lo de abajo los pone. */
#include <dirent.h>
#include <fcntl.h>
#ifndef _WIN32
#include <strings.h>
#endif
#include <stdio.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <sys/utime.h>
#define mkdir(p, m) _mkdir(p)
#define lstat stat
#define S_ISLNK(m) 0
#define O_CLOEXEC (O_BINARY | O_NOINHERIT)
static long pread(int fd, void *buf, size_t n, long long off)
{
    if (_lseeki64(fd, off, SEEK_SET) < 0) return -1;
    return _read(fd, buf, (unsigned)n);
}
static long pwrite(int fd, const void *buf, size_t n, long long off)
{
    if (_lseeki64(fd, off, SEEK_SET) < 0) return -1;
    return _write(fd, buf, (unsigned)n);
}
long long dash_win_free_bytes(const char *path);   /* (win32.c) */
#else
#include <sys/statvfs.h>
#endif
#ifdef __linux__
#include <sys/xattr.h>
#endif

const char *dash_plat_getenv(const char *name) { return getenv(name); }

/* Un cajón (y los de encima) si no está */
static void p_crear(char *path)
{
    char *p;
#ifdef _WIN32
    for (p = path + (path[0] && path[1] == ':' ? 3 : 1); *p; p++)   /* (sin la unidad) */
#else
    for (p = path + 1; *p; p++)
#endif
        if (*p == '/') { *p = 0; mkdir(path, 0700); *p = '/'; }
    mkdir(path, 0700);
}

/* Dónde está un volumen del Amiga en el escritorio, sin $DASH_X_DIR: RAM:, T: y ENV:, carpetas del usuario en
   $TMPDIR (se pierden al apagar, como en el Amiga); ENVARC:, ~/.config/dash/ENVARC; PROGDIR:, la carpeta del
   ejecutable; LOCALE:, PROGDIR:Locale; SYS:, la raíz. Se crean al usarlas. NULL si no es de esos. */
static const char *p_volumen(const char *vol)
{
    static char sitios[6][DOS_CAMINO];
    static const char *nombres[6] = { "RAM", "T", "ENV", "ENVARC", "PROGDIR", "LOCALE" };
    int i;
#ifdef _WIN32
    if (!strcmp(vol, "SYS")) {                     /* (la unidad de Windows) */
        static char sys[8];
        const char *d = getenv("SystemDrive");
        snprintf(sys, sizeof sys, "%s/", d && *d ? d : "C:");
        return sys;
    }
#else
    if (!strcmp(vol, "SYS")) return "/";
#endif
    for (i = 0; i < 6 && strcmp(vol, nombres[i]); i++) ;
    if (i == 6) return NULL;
    if (!sitios[i][0]) {
        char exe[DOS_CAMINO];
        long n;
#ifdef _WIN32
        /* (%TEMP%\dash\RAM...; ENVARC: en %APPDATA%\dash\ENVARC) */
        const char *t = getenv("TEMP"), *h = getenv("APPDATA");
        char *q;
        if (!t || !*t) t = ".";
        if (i < 3) snprintf(sitios[i], DOS_CAMINO, "%s/dash/%s", t, nombres[i]);
        else if (i == 3) snprintf(sitios[i], DOS_CAMINO, "%s/dash/ENVARC", h && *h ? h : t);
#else
        const char *t = getenv("TMPDIR"), *h = getenv("HOME");
        if (!t || !*t) t = "/tmp";
        if (i < 3) snprintf(sitios[i], DOS_CAMINO, "%s/dash-%ld/%s", t, (long)getuid(), nombres[i]);
        else if (i == 3) snprintf(sitios[i], DOS_CAMINO, "%s/.config/dash/ENVARC", h && *h ? h : t);
#endif
        else {
            n = dash_plat_program_path(exe, sizeof exe);
            while (n > 0 && exe[n - 1] != '/') n--;
            exe[n > 1 ? n - 1 : n] = 0;
            snprintf(sitios[i], DOS_CAMINO, "%s%s", n ? exe : ".", i == 5 ? "/Locale" : "");
        }
#ifdef _WIN32
        /* (las \ de %TEMP% como /; aquí, no entre el if y su else: el else de PROGDIR: y LOCALE: se quedaba con el
           if del for y en Windows eran el cajón actual, no el del programa: Tachyon sin iconos ni catálogos) */
        for (q = sitios[i]; *q; q++) if (*q == '\\') *q = '/';
#endif
        if (i < 4) p_crear(sitios[i]);
    }
    return sitios[i];
}

#ifndef _WIN32
/* Un volumen que no es de esos ni de $DASH_X_DIR: una carpeta de la raíz con su nombre, sin mirar mayúsculas ("tmp:x"
   es /tmp/x, "Home:ana" /home/ana). Es lo que sale de una dirección file:///tmp/x.html en un programa del Amiga, que
   toma el primer trozo como volumen (Tachyon, Dash 3.0 E12c). */
static const char *p_raiz(const char *vol)
{
    static char sitio[DOS_CAMINO];
    DIR *d = opendir("/");
    struct dirent *e;
    struct stat st;
    const char *r = NULL;
    if (!d) return NULL;
    while (!r && (e = readdir(d)) != NULL)
        if (e->d_name[0] != '.' && !strcasecmp(e->d_name, vol)) {
            snprintf(sitio, sizeof sitio, "/%s", e->d_name);
            if (!stat(sitio, &st) && S_ISDIR(st.st_mode)) r = sitio;
        }
    closedir(d);
    return r;
}
#endif

static int dos_volumen(const char *vol, const char *resto, DSitio *s)
{
    char var[48];
    const char *base;
    if (strlen(vol) > 30) return 0;
    strcpy(var, "DASH_");
    strcat(var, vol);
    strcat(var, "_DIR");
    if (!(base = getenv(var)) && !(base = p_volumen(vol))
#ifndef _WIN32
        && !(base = p_raiz(vol))
#endif
        ) return 0;
    s->root = 0;
    return dos_juntar(base, resto, s->path);
}

static const char *p_camino(const DSitio *s) { return s->path[0] ? s->path : "."; }

static void p_info(const struct stat *st, DInfo *d)
{
    d->size = (long)st->st_size;
    d->date = (long)st->st_mtime;
    d->type = S_ISDIR(st->st_mode) ? 2 : S_ISLNK(st->st_mode) ? 3 : 1;
    d->prot = dos_prot((long)st->st_mode, 0);
    d->comment[0] = 0;
}

/* El comentario, en Linux, en el atributo extendido user.amiga.comment (si el sistema de archivos los tiene); en
   Windows, en el flujo "fichero:amiga.comment" de NTFS */
#ifdef _WIN32
static void p_flujo(const char *path, char *out)
{
    snprintf(out, DOS_CAMINO + 16, "%s:amiga.comment", path);
}
/* Windows: un fichero de solo lectura no se fecha ni se borra; en el Amiga, la protección contra escritura no lo
   impide. Le quita el "solo lectura" (devuelve el modo de antes, o -1) */
static int p_escribible(const char *path)
{
    struct stat st;
    if (stat(path, &st) < 0 || (st.st_mode & _S_IWRITE)) return -1;
    _chmod(path, _S_IREAD | _S_IWRITE);
    return (int)st.st_mode;
}
#endif
static void p_comentario(const char *path, DInfo *d)
{
#ifdef _WIN32
    char f[DOS_CAMINO + 16];
    FILE *h;
    size_t n = 0;
    p_flujo(path, f);
    if ((h = fopen(f, "rb"))) {
        n = fread(d->comment, 1, sizeof d->comment - 1, h);
        fclose(h);
    }
    d->comment[n] = 0;
#elif defined(__linux__)
    ssize_t n = getxattr(path, "user.amiga.comment", d->comment, sizeof d->comment - 1);
    d->comment[n > 0 ? n : 0] = 0;
#else
    (void)path;
    d->comment[0] = 0;
#endif
}

static long ds_stat(const DSitio *s, DInfo *d)
{
    struct stat st;
    if (stat(p_camino(s), &st) < 0) return -2;
    p_info(&st, d);
    p_comentario(p_camino(s), d);
    return 0;
}
/* modo: 0 leer, 1 nuevo (vacío), 2 leer y escribir (lo crea si no está) */
static long ds_open(const DSitio *s, int modo, long *h)
{
    struct stat st;
    int fl = modo == 0 ? O_RDONLY : modo == 1 ? O_RDWR | O_CREAT | O_TRUNC : O_RDWR | O_CREAT;
    int fd = open(p_camino(s), fl | O_CLOEXEC, 0666);
    if (fd < 0) return -errno;
    if (fstat(fd, &st) < 0 || S_ISDIR(st.st_mode)) {   /* un cajón no se abre */
        close(fd);
        return -4;
    }
    *h = fd;
    return 0;
}
static long ds_pread(long h, long off, void *buf, long n) { return (long)pread((int)h, buf, (size_t)n, (off_t)off); }
static long ds_pwrite(long h, long off, const void *buf, long n) { return (long)pwrite((int)h, buf, (size_t)n, (off_t)off); }
static long ds_size(long h)
{
    struct stat st;
    return fstat((int)h, &st) < 0 ? -1 : (long)st.st_size;
}
static void ds_close(long h) { close((int)h); }
static long ds_mkdir(const DSitio *s) { return mkdir(p_camino(s), 0777) < 0 ? -errno : 0; }
static long ds_delete(const DSitio *s)
{
#ifdef _WIN32
    p_escribible(p_camino(s));                    /* (sin volver a ponerlo: se va) */
#endif
    if (unlink(p_camino(s)) == 0) return 0;
    if (errno == EISDIR || errno == EPERM || errno == EACCES) return rmdir(p_camino(s)) < 0 ? -errno : 0;
    return -errno;
}
static long ds_rename(const DSitio *a, const DSitio *b)
{
    struct stat st;
    if (lstat(p_camino(b), &st) == 0) return -17;             /* (como en el Amiga: no sobrescribe) */
    return rename(p_camino(a), p_camino(b)) < 0 ? -errno : 0;
}
static long ds_protect(const DSitio *s, long prot)
{
    struct stat st;
    if (stat(p_camino(s), &st) < 0) return -2;
    return chmod(p_camino(s), (mode_t)dos_modo(prot, (long)st.st_mode)) < 0 ? -errno : 0;
}
static long ds_comment(const DSitio *s, const char *t)
{
#ifdef _WIN32
    char f[DOS_CAMINO + 16];
    FILE *h;
    int modo = p_escribible(p_camino(s)), r = 0;
    p_flujo(p_camino(s), f);
    if (!*t) {
        if (unlink(f) < 0 && errno != ENOENT) r = -errno;
    } else if (!(h = fopen(f, "wb")) || fwrite(t, 1, strlen(t), h) != strlen(t)) {
        r = -errno;
        if (h) fclose(h);
    } else
        fclose(h);
    if (modo >= 0) _chmod(p_camino(s), modo & (_S_IREAD | _S_IWRITE));
    return r;
#elif defined(__linux__)
    if (*t) return setxattr(p_camino(s), "user.amiga.comment", t, strlen(t), 0) < 0 ? -errno : 0;
    if (removexattr(p_camino(s), "user.amiga.comment") < 0 && errno != ENODATA) return -errno;
    return 0;
#else
    (void)s; (void)t;
    return 0;
#endif
}
static long ds_setdate(const DSitio *s, long t)
{
#ifdef _WIN32
    struct _utimbuf u;
    struct stat st;
    int modo, r;
    if (stat(p_camino(s), &st) < 0) return -2;
    u.actime = st.st_atime;                       /* el acceso igual, la modificación t */
    u.modtime = (time_t)t;
    modo = p_escribible(p_camino(s));
    r = _utime(p_camino(s), &u) < 0 ? -errno : 0;
    if (modo >= 0) _chmod(p_camino(s), modo & (_S_IREAD | _S_IWRITE));
    return r;
#else
    struct timespec ts[2] = { { 0, UTIME_OMIT }, { (time_t)t, 0 } };   /* el acceso igual, la modificación t */
    return utimensat(AT_FDCWD, p_camino(s), ts, 0) < 0 ? -errno : 0;
#endif
}

/* Lo que tiene un cajón, entrada a entrada */
typedef struct { DIR *h; char camino[DOS_CAMINO]; } DList;
static long ds_list_open(const DSitio *s, DList *l)
{
    strcpy(l->camino, p_camino(s));
    l->h = opendir(l->camino);
    return l->h ? 0 : -errno;
}
static int ds_list_next(DList *l, char *name, DInfo *d)
{
    struct dirent *e;
    while (l->h && (e = readdir(l->h))) {
        char p[DOS_CAMINO];
        struct stat st;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || strlen(e->d_name) > 107) continue;
        if (strlen(l->camino) + strlen(e->d_name) + 2 >= DOS_CAMINO) continue;
        strcpy(p, l->camino);
        strcat(p, "/");
        strcat(p, e->d_name);
        if (lstat(p, &st) < 0) continue;
        strcpy(name, e->d_name);
        p_info(&st, d);
        p_comentario(p, d);
        return 1;
    }
    return 0;
}
static void ds_list_close(DList *l) { if (l->h) closedir(l->h); l->h = NULL; }

static int ds_nombre(const DSitio *s, char *out, long cap)
{
    if (!s->path[0] || !strcmp(s->path, ".")) return getcwd(out, (size_t)cap) != NULL;
    if ((long)strlen(s->path) >= cap) return 0;
    strcpy(out, s->path);
    return 1;
}

long dash_plat_path_free_kb(const char *name)
{
    DSitio s;
    unsigned long long kb;
#ifdef _WIN32
    long long b;
    if (!dos_sitio(name, &s) || (b = dash_win_free_bytes(p_camino(&s))) < 0) return -1;
    kb = (unsigned long long)b / 1024ULL;
#else
    struct statvfs v;
    if (!dos_sitio(name, &s) || statvfs(p_camino(&s), &v) < 0) return -1;
    kb = (unsigned long long)v.f_bavail * (unsigned long long)v.f_frsize / 1024ULL;
#endif
    return kb > 0x7FFFFFFFULL ? 0x7FFFFFFFL : (long)kb;
}

#elif defined(DASH_PLAT_LINUX)
/* ======== Linux ======== */
#define L_AT_FDCWD (-100)

/* Una variable del entorno, de /proc/self/environ (el programa no guarda su pila de arranque); NULL si no está */
const char *dash_plat_getenv(const char *name)
{
    static char env[8192];
    static long len = -1;
    long i, n = (long)strlen(name);
    if (len < 0) {
        long fd = _svc(LX_OPENAT, L_AT_FDCWD, (long)"/proc/self/environ", 0, 0, 0, 0), r;   /* openat */
        len = 0;
        if (fd >= 0) {
            while (len < (long)sizeof env - 1 && (r = _svc(LX_READ, fd, (long)env + len, (long)sizeof env - 1 - len, 0, 0, 0)) > 0)
                len += r;
            _svc(LX_CLOSE, fd, 0, 0, 0, 0, 0);
        }
        env[len] = 0;
    }
    for (i = 0; i < len; i += (long)strlen(env + i) + 1)
        if (!strncmp(env + i, name, (size_t)n) && env[i + n] == '=') return env + i + n + 1;
    return NULL;
}

static int dos_volumen(const char *vol, const char *resto, DSitio *s)
{
    char var[48];
    const char *base;
    if (strlen(vol) > 30) return 0;
    strcpy(var, "DASH_");
    strcat(var, vol);
    strcat(var, "_DIR");
    if (!(base = dash_plat_getenv(var))) {
        if (!strcmp(vol, "LOCALE")) base = "Locale";
        else if (!strcmp(vol, "SYS") || !strcmp(vol, "PROGDIR")) base = ".";
        else return 0;
    }
    s->root = L_AT_FDCWD;
    return dos_juntar(base, resto, s->path);
}

static const char *l_camino(const DSitio *s) { return s->path[0] ? s->path : "."; }

#if defined(__x86_64__)
/* struct stat de Linux en x86-64 (144 bytes) */
typedef struct { unsigned long dev, ino, nlink; unsigned mode, uid, gid, pad0; unsigned long rdev; long size, blksize,
                 blocks, atime, atime_ns, mtime, mtime_ns, ctime, ctime_ns, u[3]; } LStat;
#else
/* struct stat de Linux en AArch64 (128 bytes) */
typedef struct { unsigned long dev, ino; unsigned mode, nlink, uid, gid; unsigned long rdev, pad1; long size; int blksize, pad2;
                 long blocks, atime, atime_ns, mtime, mtime_ns, ctime, ctime_ns; unsigned u4, u5; } LStat;
#endif

static void l_info(const LStat *st, DInfo *d)
{
    long t = st->mode & 0170000;
    d->size = st->size;
    d->date = st->mtime;
    d->type = t == 0040000 ? 2 : t == 0120000 ? 3 : 1;
    d->prot = dos_prot(st->mode, 0);
    d->comment[0] = 0;
}

/* El comentario, en Linux, en el atributo extendido user.amiga.comment (si el sistema de archivos los tiene) */
static void l_comentario(long dir, const char *path, DInfo *d)
{
    char p[DOS_CAMINO + 2];
    long n;
    if (dir != L_AT_FDCWD) return;
    strcpy(p, path);
    n = _svc(LX_GETXATTR, (long)p, (long)"user.amiga.comment", (long)d->comment, sizeof d->comment - 1, 0, 0);   /* getxattr */
    d->comment[n > 0 ? n : 0] = 0;
}

static long ds_stat(const DSitio *s, DInfo *d)
{
    LStat st;
    if (_svc(LX_NEWFSTATAT, s->root, (long)l_camino(s), (long)&st, 0, 0, 0) < 0) return -2;   /* newfstatat */
    l_info(&st, d);
    l_comentario(s->root, l_camino(s), d);
    return 0;
}

/* modo: 0 leer, 1 nuevo (vacío), 2 leer y escribir (lo crea si no está) */
static long ds_open(const DSitio *s, int modo, long *h)
{
    LStat st;
    long fl = modo == 0 ? 0 : modo == 1 ? 2 | 0100 | 01000 : 2 | 0100;   /* O_RDONLY, O_RDWR|O_CREAT|O_TRUNC... */
    long fd = _svc(LX_OPENAT, s->root, (long)l_camino(s), fl | 02000000, 0666, 0, 0);   /* (O_CLOEXEC) */
    if (fd < 0) return fd;
    if (_svc(LX_FSTAT, fd, (long)&st, 0, 0, 0, 0) < 0 || (st.mode & 0170000) == 0040000) {   /* un cajón no se abre */
        _svc(LX_CLOSE, fd, 0, 0, 0, 0, 0);
        return -4;
    }
    *h = fd;
    return 0;
}
static long ds_pread(long h, long off, void *buf, long n) { return _svc(LX_PREAD, h, (long)buf, n, off, 0, 0); }
static long ds_pwrite(long h, long off, const void *buf, long n) { return _svc(LX_PWRITE, h, (long)buf, n, off, 0, 0); }
static long ds_size(long h)
{
    LStat st;
    return _svc(LX_FSTAT, h, (long)&st, 0, 0, 0, 0) < 0 ? -1 : st.size;
}
static void ds_close(long h) { _svc(LX_CLOSE, h, 0, 0, 0, 0, 0); }
static long ds_mkdir(const DSitio *s) { return _svc(LX_MKDIRAT, s->root, (long)l_camino(s), 0777, 0, 0, 0); }
static long ds_delete(const DSitio *s)
{
    long r = _svc(LX_UNLINKAT, s->root, (long)l_camino(s), 0, 0, 0, 0);
    return r == -21 ? _svc(LX_UNLINKAT, s->root, (long)l_camino(s), 0x200, 0, 0, 0) : r;   /* EISDIR: AT_REMOVEDIR */
}
static long ds_rename(const DSitio *a, const DSitio *b)
{
    return _svc(LX_RENAMEAT2, a->root, (long)l_camino(a), b->root, (long)l_camino(b), 1, 0);   /* renameat2, sin sobrescribir */
}
static long ds_protect(const DSitio *s, long prot)
{
    LStat st;
    if (_svc(LX_NEWFSTATAT, s->root, (long)l_camino(s), (long)&st, 0, 0, 0) < 0) return -2;
    return _svc(LX_FCHMODAT, s->root, (long)l_camino(s), dos_modo(prot, st.mode), 0, 0, 0);   /* fchmodat */
}
static long ds_comment(const DSitio *s, const char *t)
{
    long r;
    if (*t) return _svc(LX_SETXATTR, (long)l_camino(s), (long)"user.amiga.comment", (long)t, (long)strlen(t), 0, 0);   /* setxattr */
    r = _svc(LX_REMOVEXATTR, (long)l_camino(s), (long)"user.amiga.comment", 0, 0, 0, 0);   /* removexattr */
    return r == -61 ? 0 : r;                                                    /* (ENODATA: no tenía) */
}
static long ds_setdate(const DSitio *s, long t)
{
    long ts[4] = { 0, (1L << 30) - 2, t, 0 };     /* el acceso igual (UTIME_OMIT), la modificación t */
    return _svc(LX_UTIMENSAT, s->root, (long)l_camino(s), (long)ts, 0, 0, 0);
}

/* Lo que tiene un cajón, entrada a entrada */
typedef struct { long h; unsigned char buf[4096]; long len, off; int fin; char camino[DOS_CAMINO]; } DList;
static long ds_list_open(const DSitio *s, DList *l)
{
    strcpy(l->camino, l_camino(s));
    l->h = _svc(LX_OPENAT, s->root, (long)l_camino(s), LX_O_DIRECTORY | 02000000, 0, 0, 0);
    l->len = l->off = 0;
    l->fin = 0;
    return l->h < 0 ? l->h : 0;
}
static int ds_list_next(DList *l, char *name, DInfo *d)
{
    for (;;) {
        unsigned char *e;
        LStat st;
        if (l->off >= l->len) {
            if (l->fin) return 0;
            l->len = _svc(LX_GETDENTS64, l->h, (long)l->buf, sizeof l->buf, 0, 0, 0);   /* getdents64 */
            l->off = 0;
            if (l->len <= 0) { l->fin = 1; return 0; }
        }
        e = l->buf + l->off;
        l->off += *(unsigned short *)(e + 16);
        if (!strcmp((char *)e + 19, ".") || !strcmp((char *)e + 19, "..") || strlen((char *)e + 19) > 107) continue;
        if (_svc(LX_NEWFSTATAT, l->h, (long)(e + 19), (long)&st, 0x100, 0, 0) < 0) continue;   /* (AT_SYMLINK_NOFOLLOW) */
        strcpy(name, (char *)e + 19);
        l_info(&st, d);
        if (strlen(l->camino) + strlen(name) + 2 < DOS_CAMINO) {
            char p[DOS_CAMINO];
            strcpy(p, l->camino);
            strcat(p, "/");
            strcat(p, name);
            l_comentario(L_AT_FDCWD, p, d);
        }
        return 1;
    }
}
static void ds_list_close(DList *l) { if (l->h >= 0) _svc(LX_CLOSE, l->h, 0, 0, 0, 0, 0); }

static int ds_nombre(const DSitio *s, char *out, long cap)
{
    if (!s->path[0] || !strcmp(s->path, ".")) return _svc(LX_GETCWD, (long)out, cap, 0, 0, 0, 0) > 0;   /* getcwd */
    if ((long)strlen(s->path) >= cap) return 0;
    strcpy(out, s->path);
    return 1;
}

#ifndef DASH_PLAT_POSIX
long dash_plat_dialogo(int modo, const char *titulo, const char *patron, const char *cajon, const char *nombre,
                       char *out, long cap)                  /* (el corredor de DashOS en Linux no tiene selector) */
{
    (void)modo; (void)titulo; (void)patron; (void)cajon; (void)nombre; (void)out; (void)cap;
    return -1;
}
#endif

#else
/* ======== DashOS: el servicio "archivos" ======== */
const char *dash_plat_getenv(const char *name) { (void)name; return NULL; }

/* El servicio de archivos, por la llave 2 (la de lo que lanza `sesiones` y la que da `inicio` a dash-ventana): una
   sesión con su canal de respuesta y su ventana de 64 KB. Órdenes y respuestas, en little-endian. */
#define ARCH_LLAVE 2
#define ARCH_VENTANA 0x4800000000UL
enum { A_SESION = 0, A_BUSCAR = 1, A_LEER = 2, A_ESCRIBIR = 3, A_LISTAR = 4, A_DATOS = 5, A_CERRAR = 6, A_CREAR = 7,
       A_BORRAR = 8, A_RENOMBRAR = 9, A_TAMANO = 10, A_COMENTARIO = 13, A_COMENTAR = 14, A_PROTEGER = 15, A_FECHAR = 35 };
static long arch_resp = 0;                         /* el lado que lee las respuestas; < 0, no hay servicio */
static unsigned long arch_win = 0;

/* Lo que eligió el usuario en el selector: "Elegido:3/cancion.mod" es un fichero y "Carpeta:4/Fotos" un cajón ("3" y
   "4", su sitio en esta lista, para que dos con el mismo nombre no se confundan; el nombre, el que dio el selector, para
   que el programa lo enseñe). "Elegido:" y "Carpeta:" a secas, lo último de cada clase. Con la lista llena se olvida el
   fichero más viejo; un cajón no (DashOS cede ocho como mucho). */
#define DOS_ELEGIDOS 64
typedef struct { long asa; int carpeta; unsigned long turno; char nombre[108]; } DElegido;
static DElegido dos_elegidos[DOS_ELEGIDOS];
static unsigned long dos_turno = 0;

/* El sitio de la lista que dice "3/cancion.mod..." (en *resto, lo que sigue al nombre), o NULL */
static DElegido *dos_elegido(int carpeta, const char *texto, const char **resto)
{
    DElegido *e = NULL;
    unsigned long n = 0, i;
    if (!*texto) {
        for (i = 0; i < DOS_ELEGIDOS; i++)
            if (dos_elegidos[i].asa && dos_elegidos[i].carpeta == carpeta && (!e || dos_elegidos[i].turno > e->turno)) e = &dos_elegidos[i];
        *resto = texto;
        return e;
    }
    for (i = 0; i < 2 && texto[i] >= '0' && texto[i] <= '9'; i++) n = n * 10 + (unsigned long)(texto[i] - '0');
    if (!i || texto[i] != '/' || n >= DOS_ELEGIDOS) return NULL;
    texto += i + 1;
    e = &dos_elegidos[n];
    n = strlen(e->nombre);
    if (!e->asa || e->carpeta != carpeta || strncmp(texto, e->nombre, n) || (texto[n] && (texto[n] != '/' || !carpeta))) return NULL;
    *resto = texto + n + (texto[n] == '/');
    return e;
}

static void arch_pon(unsigned char *p, unsigned long v, int n) { while (n--) { *p++ = (unsigned char)v; v >>= 8; } }
static long arch_toma(const unsigned char *p, int n)
{
    unsigned long v = 0;
    while (n--) v = v << 8 | p[n];
    return (long)v;
}

/* Una orden: el estado (0 bien, < 0 el error del servicio); en r, a, b, c y la asa de la respuesta */
static long arch_orden(unsigned orden, long asa, long a, long b, const char *nombre, long n, long r[4])
{
    unsigned char m[256], resp[64];
    long got, out[2];
    if (n < 0 || n > 224) return -1;
    memset(m, 0, 32);
    arch_pon(m, orden, 4);
    arch_pon(m + 4, (unsigned long)asa, 4);
    arch_pon(m + 8, (unsigned long)a, 8);
    arch_pon(m + 16, (unsigned long)b, 8);
    arch_pon(m + 24, (unsigned long)n, 4);
    if (n) memcpy(m + 32, nombre, (unsigned long)n);
    if (dash_os_call(4, ARCH_LLAVE, (long)m, 32 + n, 0, 0, out) < 0) return -1;
    got = dash_os_call(5, arch_resp, (long)resp, sizeof resp, 0, 0, out);
    if (got < 32) return -1;
    r[0] = arch_toma(resp + 8, 8);
    r[1] = arch_toma(resp + 16, 8);
    r[2] = arch_toma(resp + 24, 8);
    r[3] = arch_toma(resp + 4, 4);
    return (long)(int)arch_toma(resp, 4);
}

static int arch_abrir(void)
{
    long out[2], a, got;
    unsigned b, ll[4];
    unsigned char m[32], r[64];
    if (arch_resp) return arch_resp > 0;
    arch_resp = -1;
    a = dash_os_call(3, 0, 0, 0, 0, 0, out);          /* canal_crear */
    if (a <= 0) return 0;
    b = (unsigned)out[0];
    memset(m, 0, sizeof m);                          /* orden 0, la sesión: con el lado de escribir de la respuesta */
    if (dash_os_call(4, ARCH_LLAVE, (long)m, 32, (long)&b, 1, out) < 0 ||
        (got = dash_os_call(5, a, (long)r, sizeof r, (long)ll, 4, out)) < 32 || arch_toma(r, 4) != 0 || out[0] <= 0 ||
        dash_os_call(8, ll[0], (long)ARCH_VENTANA, 3, 0, 0, out) != 0) {   /* (3: leer y escribir) */
        _svc(6, a, 0, 0, 0, 0, 0);
        return 0;
    }
    arch_win = (unsigned long)arch_toma(r + 8, 8);
    arch_resp = a;
    return arch_win > 0;
}

static int dos_volumen(const char *vol, const char *resto, DSitio *s)
{
    if (!strcmp(vol, "PROGDIR") && dos_hay_prog) { s->root = dos_prog.root; return dos_juntar(dos_prog.path, resto, s->path); }
#if !defined(DASH_PLAT_POSIX) && !defined(DASH_PLAT_LINUX)
    /* Con la tabla de nombres del proceso (kit-c: la de sesiones), el primer sitio al que lleva: SYS: no es la raíz del
       cliente (la asa 0 de un programa del Shell es otra), y así valen Home:, Work:, C:... */
    if (dash_resolver && strcmp(vol, "PROGDIR") && strcmp(vol, "ELEGIDO") && strcmp(vol, "CARPETA") &&
        strlen(vol) + 1 + strlen(resto) < DOS_CAMINO) {
        char todo[DOS_CAMINO], sub[DOS_CAMINO];
        long r;
        strcpy(todo, vol);
        strcat(todo, ":");
        strcat(todo, resto);
        if ((r = dash_resolver(todo, 0, sub, sizeof sub)) >= 0) {
            s->root = r;
            strcpy(s->path, sub);
            return 1;
        }
    }
#endif
    if (!strcmp(vol, "SYS") || !strcmp(vol, "PROGDIR")) s->root = 0;
    else if (!strcmp(vol, "LOCALE")) { s->root = 0; return dos_juntar("Locale", resto, s->path); }
    else if (!strcmp(vol, "CARPETA") || !strcmp(vol, "ELEGIDO")) {
        DElegido *e = dos_elegido(*vol == 'C', resto, &resto);
        if (!e) return 0;
        s->root = e->asa;
    } else return 0;
    return dos_juntar("", resto, s->path);
}

static void a_info(const long r[4], DInfo *d)
{
    long t = (r[2] >> 16) & 0xFFFF;
    d->size = r[0];
    d->date = r[1];
    d->type = t;
    d->prot = dos_prot(r[2] & 07777, (r[2] >> 32) & 0xFFFF);
    d->comment[0] = 0;
}

/* Abre el sitio (su asa nueva en *h) */
static long a_buscar(const DSitio *s, long *h, long r[4])
{
    long e;
    if (!arch_abrir()) return -1;
    e = arch_orden(A_BUSCAR, s->root, 0, 0, s->path, (long)strlen(s->path), r);
    if (e == 0) *h = r[3];
    return e;
}

/* El cajón de arriba del sitio, abierto (*h; lo cierra quien llama) y el último nombre */
static long a_padre(const DSitio *s, long *h, const char **ultimo)
{
    DSitio p = *s;
    char *u = NULL, *q;
    long r[4];
    for (q = p.path; *q; q++)
        if (*q == '/') u = q;
    *ultimo = s->path + (u ? u - p.path + 1 : 0);
    if (!**ultimo) return -1;
    if (u) *u = 0; else p.path[0] = 0;
    return a_buscar(&p, h, r);
}

static long ds_stat(const DSitio *s, DInfo *d)
{
    long r[4], e;
    if (!arch_abrir()) return -1;
    e = arch_orden(A_BUSCAR, s->root, 1, 0, s->path, (long)strlen(s->path), r);   /* (a = 1: solo los datos) */
    if (e == 0) a_info(r, d);
    return e;
}

/* El comentario de un sitio (para Examine: listar ya lo trae) */
static void a_comentario(const DSitio *s, DInfo *d)
{
    long h, r[4], n;
    if (a_buscar(s, &h, r) != 0) return;
    if (arch_orden(A_COMENTARIO, h, 0, 0, NULL, 0, r) == 0 && (n = r[0]) > 0) {
        if (n > 79) n = 79;
        memcpy(d->comment, (void *)ARCH_VENTANA, (unsigned long)n);
        d->comment[n] = 0;
    }
    arch_orden(A_CERRAR, h, 0, 0, NULL, 0, r);
}

static long ds_open(const DSitio *s, int modo, long *h)
{
    long r[4], e = a_buscar(s, h, r), p;
    const char *u;
    if (e == 0) {
        if (((r[2] >> 16) & 0xFFFF) == 2) { arch_orden(A_CERRAR, *h, 0, 0, NULL, 0, r); return -4; }
        if (modo == 1 && r[0] && (e = arch_orden(A_TAMANO, *h, 0, 0, NULL, 0, r)) != 0)
            arch_orden(A_CERRAR, *h, 0, 0, NULL, 0, r);
        return e;
    }
    if (e != -2 || modo == 0) return e;
    if ((e = a_padre(s, &p, &u)) != 0) return e;         /* no está: se crea en su cajón */
    e = arch_orden(A_CREAR, p, 1, 0, u, (long)strlen(u), r);
    if (e == 0) *h = r[3];
    arch_orden(A_CERRAR, p, 0, 0, NULL, 0, r);
    return e;
}

static long ds_pread(long h, long off, void *buf, long n)
{
    long hecho = 0, r[4], k;
    while (hecho < n) {
        k = n - hecho > (long)arch_win ? (long)arch_win : n - hecho;
        if (arch_orden(A_LEER, h, off + hecho, k, NULL, 0, r) != 0) return hecho ? hecho : -1;
        if (r[0] <= 0) break;
        if (r[0] > k) r[0] = k;
        memcpy((char *)buf + hecho, (void *)ARCH_VENTANA, (unsigned long)r[0]);
        hecho += r[0];
        if (r[0] < k) break;
    }
    return hecho;
}
static long ds_pwrite(long h, long off, const void *buf, long n)
{
    long hecho = 0, r[4], k;
    while (hecho < n) {
        k = n - hecho > (long)arch_win ? (long)arch_win : n - hecho;
        memcpy((void *)ARCH_VENTANA, (const char *)buf + hecho, (unsigned long)k);
        if (arch_orden(A_ESCRIBIR, h, off + hecho, k, NULL, 0, r) != 0 || r[0] <= 0) return hecho ? hecho : -1;
        hecho += r[0];
    }
    return hecho;
}
static long ds_size(long h)
{
    long r[4];
    return arch_orden(A_DATOS, h, 0, 0, NULL, 0, r) == 0 ? r[0] : -1;
}
static void ds_close(long h)
{
    long r[4];
    arch_orden(A_CERRAR, h, 0, 0, NULL, 0, r);      /* (nunca la asa de dos_elegidos: a_buscar da otra) */
}

static long ds_mkdir(const DSitio *s)
{
    long p, r[4], e;
    const char *u;
    if ((e = a_padre(s, &p, &u)) != 0) return e;
    e = arch_orden(A_CREAR, p, 2, 0, u, (long)strlen(u), r);
    if (e == 0) arch_orden(A_CERRAR, r[3], 0, 0, NULL, 0, r);
    arch_orden(A_CERRAR, p, 0, 0, NULL, 0, r);
    return e;
}
static long ds_delete(const DSitio *s)
{
    long p, r[4], e;
    const char *u;
    if ((e = a_padre(s, &p, &u)) != 0) return e;
    e = arch_orden(A_BORRAR, p, 0, 0, u, (long)strlen(u), r);
    arch_orden(A_CERRAR, p, 0, 0, NULL, 0, r);
    return e;
}
static long ds_rename(const DSitio *a, const DSitio *b)
{
    long pa, pb, r[4], e, na, nb;
    const char *ua, *ub;
    char m[224];
    if ((e = a_padre(a, &pa, &ua)) != 0) return e;
    if ((e = a_padre(b, &pb, &ub)) != 0) { arch_orden(A_CERRAR, pa, 0, 0, NULL, 0, r); return e; }
    na = (long)strlen(ua);
    nb = (long)strlen(ub);
    if (na + 1 + nb > (long)sizeof m) e = -1;
    else {
        memcpy(m, ua, (unsigned long)na);
        m[na] = 0;
        memcpy(m + na + 1, ub, (unsigned long)nb);
        e = arch_orden(A_RENOMBRAR, pa, 0, pb, m, na + 1 + nb, r);
    }
    arch_orden(A_CERRAR, pa, 0, 0, NULL, 0, r);
    arch_orden(A_CERRAR, pb, 0, 0, NULL, 0, r);
    return e;
}
static long ds_protect(const DSitio *s, long prot)
{
    long h, r[4], e = a_buscar(s, &h, r);
    if (e != 0) return e;
    e = arch_orden(A_PROTEGER, h, dos_amiga(prot), dos_modo(prot, r[2] & 07777), NULL, 0, r);
    arch_orden(A_CERRAR, h, 0, 0, NULL, 0, r);
    return e;
}
static long ds_comment(const DSitio *s, const char *t)
{
    long h, r[4], e = a_buscar(s, &h, r);
    if (e != 0) return e;
    e = arch_orden(A_COMENTAR, h, 0, 0, t, (long)strlen(t), r);
    arch_orden(A_CERRAR, h, 0, 0, NULL, 0, r);
    return e;
}
static long ds_setdate(const DSitio *s, long t)       /* (FECHAR: a, segundos desde 1970; b, nanosegundos) */
{
    long h, r[4], e = a_buscar(s, &h, r);
    if (e != 0) return e;
    e = arch_orden(A_FECHAR, h, t, 0, NULL, 0, r);
    arch_orden(A_CERRAR, h, 0, 0, NULL, 0, r);
    return e;
}

/* Lo que tiene un cajón: el servicio pone en la ventana las entradas desde la número "desde", y se copian aquí */
typedef struct { long h; unsigned char *buf; long len, off, quedan, sig; int fin; } DList;
static long ds_list_open(const DSitio *s, DList *l)
{
    long r[4];
    l->buf = NULL;
    l->len = l->off = l->quedan = l->sig = 0;
    l->fin = 0;
    return a_buscar(s, &l->h, r);
}
static int ds_list_next(DList *l, char *name, DInfo *d)
{
    long r[4];
    for (;;) {
        unsigned char *e;
        long largo, lcom, total;
        if (!l->quedan) {
            if (l->fin) return 0;
            if (!l->buf && !(l->buf = AllocVec((ULONG)arch_win, MEMF_ANY))) return 0;
            if (arch_orden(A_LISTAR, l->h, l->sig, 0, NULL, 0, r) != 0 || r[0] <= 0) { l->fin = 1; return 0; }
            l->len = r[2] > (long)arch_win ? (long)arch_win : r[2];
            memcpy(l->buf, (void *)ARCH_VENTANA, (unsigned long)l->len);
            l->off = 0;
            l->quedan = r[0];
            l->sig = r[1];
            l->fin = r[1] == -1;
        }
        if (l->off + 24 > l->len) { l->quedan = 0; continue; }
        e = l->buf + l->off;
        largo = e[19];
        lcom = e[22];
        total = 24 + largo + lcom;
        if (l->off + total > l->len) { l->quedan = 0; continue; }
        l->off += (total + 7) & ~7L;
        l->quedan--;
        if (!largo || largo > 107 || (largo == 1 && e[24] == '.') || (largo == 2 && e[24] == '.' && e[25] == '.'))
            continue;
        memcpy(name, e + 24, (unsigned long)largo);
        name[largo] = 0;
        d->size = arch_toma(e, 8);
        d->date = arch_toma(e + 8, 8);
        d->type = e[18];
        d->prot = dos_prot(arch_toma(e + 16, 2) & 07777, arch_toma(e + 20, 2));
        if (lcom > 79) lcom = 79;
        memcpy(d->comment, e + 24 + largo, (unsigned long)lcom);
        d->comment[lcom] = 0;
        return 1;
    }
}
static void ds_list_close(DList *l)
{
    long r[4];
    arch_orden(A_CERRAR, l->h, 0, 0, NULL, 0, r);
    if (l->buf) FreeVec(l->buf);
}

static int ds_nombre(const DSitio *s, char *out, long cap)
{
    char vol[128];
    const char *barra = "";
    int i;
    for (i = 0; i < DOS_ELEGIDOS; i++) if (s->root && dos_elegidos[i].asa == s->root) break;
    if (i < DOS_ELEGIDOS) {
        char num[4] = { (char)('0' + i / 10), (char)('0' + i % 10), '/', 0 };
        strcpy(vol, dos_elegidos[i].carpeta ? "Carpeta:" : "Elegido:");
        strcat(vol, i > 9 ? num : num + 1);
        strcat(vol, dos_elegidos[i].nombre);
        if (s->path[0]) barra = "/";
    } else strcpy(vol, "SYS:");
    if ((long)(strlen(vol) + strlen(barra) + strlen(s->path)) >= cap) return 0;
    strcpy(out, vol);
    strcat(out, barra);
    strcat(out, s->path);
    return 1;
}

/* El selector de ficheros de DashOS (usuario/src/bin/selector.rs; el protocolo, en docs/referencia/servicios.md): el
   usuario elige en su ventana un fichero para leer o para guardar (con su nombre), o un cajón, y el programa recibe solo
   eso: una asa y el nombre, nunca el camino. El selector va por la llave que se llama "selector" (dash_llave de kit-c);
   no la tienen los programas del sistema ni los de otra persona. */
int dash_llave(const char *nombre) __attribute__((weak));

/* Lo elegido, a la lista; su sitio, o -1 si no cabe */
static int dos_apunta(long asa, int carpeta, const char *nombre, long n)
{
    int i, libre = -1;
    long r[4];
    for (i = 0; i < DOS_ELEGIDOS && libre < 0; i++) if (!dos_elegidos[i].asa) libre = i;
    if (libre < 0) {
        for (i = 0; i < DOS_ELEGIDOS; i++)
            if (!dos_elegidos[i].carpeta && (libre < 0 || dos_elegidos[i].turno < dos_elegidos[libre].turno)) libre = i;
        if (libre < 0) return -1;
        arch_orden(A_CERRAR, dos_elegidos[libre].asa, 0, 0, NULL, 0, r);
    }
    dos_elegidos[libre].asa = asa;
    dos_elegidos[libre].carpeta = carpeta;
    dos_elegidos[libre].turno = ++dos_turno;
    memcpy(dos_elegidos[libre].nombre, nombre, (unsigned long)n);
    dos_elegidos[libre].nombre[n] = 0;
    return libre;
}

/* El patrón del Amiga, si el selector lo entiende ("#?", "#?.mod"; ahí las alternativas van con ';'); si no, "" (todo) */
static const char *dos_patron(const char *p)
{
    const char *c;
    if (!p || strlen(p) > 64) return "";
    for (c = p; *c; c++) if (strchr("(|~[]'%", *c)) return "";
    return p;
}

long dash_plat_dialogo(int modo, const char *titulo, const char *patron, const char *cajon, const char *nombre,
                       char *out, long cap)
{
    unsigned char m[256];
    long ll[2], a, got, n, lp, asa;
    unsigned b;
    int llave = dash_llave ? dash_llave("selector") : 0, i;
    DSitio s;
    (void)titulo; (void)cajon;                       /* (empieza donde él diga, y enseña quién lo pide) */
    if (llave <= 0 || !arch_abrir()) return -1;
    if (modo != 1 || !nombre || strlen(nombre) > 107) nombre = "";
    patron = modo == 0 ? dos_patron(patron) : "";
    n = (long)strlen(nombre);
    lp = (long)strlen(patron);
    memset(m, 0, 16);
    memcpy(m, "SEL2", 4);
    arch_pon(m + 4, modo == 0 ? 1 : modo == 1 ? 2 : 3, 4);       /* abrir, guardar, carpeta */
    arch_pon(m + 8, (unsigned long)n, 2);
    arch_pon(m + 10, (unsigned long)lp, 2);
    memcpy(m + 16, nombre, (unsigned long)n);
    memcpy(m + 16 + n, patron, (unsigned long)lp);
    a = dash_os_call(3, 0, 0, 0, 0, 0, ll);          /* canal_crear: la respuesta */
    if (a <= 0) return -1;
    b = (unsigned)ll[0];
    if (dash_os_call(4, llave, (long)m, 16 + n + lp, (long)&b, 1, ll) < 0) {
        _svc(6, a, 0, 0, 0, 0, 0);
        return -1;
    }
    got = dash_os_call(5, a, (long)m, sizeof m, 0, 0, ll);    /* (espera: el selector caduca al minuto sin tocarlo) */
    _svc(6, a, 0, 0, 0, 0, 0);
    if (got < 16) return -1;
    if ((int)arch_toma(m, 4) != 0) return (int)arch_toma(m, 4) == -100 ? 0 : -1;    /* (-100: cancelado) */
    asa = arch_toma(m + 4, 4);
    n = arch_toma(m + 12, 4);
    if (!asa || n < 1 || n > 107 || 16 + n > got) return -1;
    for (i = 0; i < n; i++) if (m[16 + i] < 32 || strchr("/:|", m[16 + i])) return -1;     /* (un nombre, no un camino) */
    if (dos_apunta(asa, modo == 2, (const char *)m + 16, n) < 0) return -1;
    s.root = asa;
    s.path[0] = 0;
    return ds_nombre(&s, out, cap) ? 1 : -1;
}
#endif

/* ======== dos.library ======== */

/* Un nombre del Amiga como sitio: con volumen, el suyo; sin él, desde el cajón actual */
struct DLock { DSitio s; DList l; int listando; };

static int dos_sitio(const char *name, DSitio *s)
{
    const char *c = name ? strchr(name, ':') : NULL;
    char vol[32];
    unsigned long i;
    if (!name) return 0;
    if (!dos_arranque_hecho) dos_arranque();
#if defined(DASH_PLAT_POSIX) && defined(_WIN32)
    if (c == name + 1 && (c[1] == '/' || c[1] == '\\') && ((*name | 32) >= 'a' && (*name | 32) <= 'z')) c = NULL;   /* C:/x */
#endif
    if (c) {
        if ((unsigned long)(c - name) >= sizeof vol) return 0;
        for (i = 0; name + i < c; i++) vol[i] = name[i] >= 'a' && name[i] <= 'z' ? name[i] - 32 : name[i];
        vol[i] = 0;
        return dos_volumen(vol, c + 1, s);
    }
#ifdef DASH_PLAT_POSIX
#ifdef _WIN32
    if (*name == '/' || *name == '\\' || (name[0] && name[1] == ':')) {   /* un camino de Windows entero */
#else
    if (*name == '/') {                           /* un camino de Unix entero */
#endif
        if (strlen(name) >= DOS_CAMINO) return 0;
        s->root = 0;
        strcpy(s->path, name);
        return 1;
    }
#endif
    if (dos_actual) { s->root = dos_actual->s.root; return dos_juntar(dos_actual->s.path, name, s->path); }
    if (dos_hay_inicio) { s->root = dos_inicio.root; return dos_juntar(dos_inicio.path, name, s->path); }
#ifdef DASH_PLAT_LINUX
    s->root = L_AT_FDCWD;
#else
    s->root = 0;
#endif
    return dos_juntar("", name, s->path);
}

#ifdef DASH_PLAT_POSIX
/* ======== los diálogos de ficheros de un escritorio: runtime/anfitrion/dialogos.c enseña el del sistema ======== */
int dash_dialogo_sistema(int modo, const char *titulo, const char *globs, const char *cajon, const char *nombre,
                         char *out, unsigned long cap);
void dash_dialogo_aviso(const char *titulo, const char *es, const char *en);

/* Lo largo de la secuencia UTF-8 que empieza en p (1 a 4), o 0 si no lo es */
static int dos_utf8(const unsigned char *p)
{
    int n = p[0] < 0x80 ? 1 : p[0] >= 0xC2 && p[0] < 0xE0 ? 2 : (p[0] & 0xF0) == 0xE0 ? 3 : p[0] >= 0xF0 && p[0] < 0xF5 ? 4 : 0, i;
    for (i = 1; i < n; i++) if ((p[i] & 0xC0) != 0x80) return 0;
    return n;
}

/* Un texto del programa en UTF-8. En el escritorio ya suelen serlo, pero un programa puede guardar los suyos en Latin-1,
   como en el Amiga (las páginas de Tachyon): un byte que no es UTF-8 se toma por una letra de Latin-1. En una línea:
   los de control, espacios */
static void dos_texto(const char *s, char *out, unsigned long cap)
{
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    unsigned long n = 0;
    while (*p) {
        int k = dos_utf8(p);
        if (n + 5 > cap) break;
        if (!k) {
            out[n++] = (char)(0xC0 | *p >> 6);
            out[n++] = (char)(0x80 | (*p++ & 0x3F));
        } else if (*p < 32 || *p == 127) { out[n++] = ' '; p++; }
        else while (k--) out[n++] = (char)*p++;
    }
    out[n] = 0;
}

/* Un nombre de fichero para el diálogo: sin nada que lo lleve a otro cajón ni que el sistema no admita (viene a veces
   de una web: "../../x", "AC/DC.mp3") */
static void dos_nombre_limpio(char *s)
{
    char *p;
    for (p = s; *p; p++)
#ifdef _WIN32
        if (strchr("/\\:*?\"<>|", *p)) *p = '_';
#else
        if (*p == '/') *p = '_';
#endif
    if (!strcmp(s, ".") || !strcmp(s, "..")) *s = 0;
}

/* Un patrón del Amiga ("#?.(lha|zip)") como los del escritorio ("*.lha;*.zip"), en out; "" (todo) si es "#?" o usa lo que
   ahí no hay ("~(x)", "[a-z]", "#a"). Los paréntesis se abren por dentro: "a(b|c)d" son "abd" y "acd" */
static int dos_globs(const char *p, char *out, unsigned long cap)
{
    const char *c = strchr(p, ')'), *a, *q;
    unsigned long n;
    if (c) {
        char otro[256];
        for (a = c; a > p && *a != '('; a--) ;
        if (*a != '(') return 0;
        for (q = a + 1; q <= c; q = q + n + 1) {
            for (n = 0; q[n] != '|' && q[n] != ')'; n++) ;
            if ((unsigned long)snprintf(otro, sizeof otro, "%.*s%.*s%s", (int)(a - p), p, (int)n, q, c + 1) >= sizeof otro ||
                !dos_globs(otro, out, cap)) return 0;
        }
        return 1;
    }
    n = strlen(out);
    if (n && n + 2 < cap) out[n++] = ';';
    for (; *p; p++) {
        if (n + 2 >= cap || strchr("(~[]'%; ", *p) || (*p == '#' && p[1] != '?')) return 0;
        if (*p == '#') { out[n++] = '*'; p++; }
        else out[n++] = *p == '|' ? ';' : *p;
    }
    out[n] = 0;
    return 1;
}

/* ¿Un cajón que está? Le quita la '/' del final (el stat de Windows no la admite), menos a "/" y "C:/" */
static int dos_es_cajon(DSitio *s)
{
    struct stat st;
    unsigned long n = strlen(s->path);
    while (n > 1 && (s->path[n - 1] == '/' || s->path[n - 1] == '\\') && s->path[n - 2] != ':') s->path[--n] = 0;
    return stat(p_camino(s), &st) == 0 && S_ISDIR(st.st_mode);
}

long dash_plat_dialogo(int modo, const char *titulo, const char *patron, const char *cajon, const char *nombre,
                       char *out, long cap)
{
    static char ultimo[DOS_CAMINO];               /* donde se eligió el último fichero, como el requester de asl */
    char tit[1024], nom[1024], caj[1024], globs[256], entero[1024];
    DSitio s;
    long r;
    int hay;
    dos_texto(titulo, tit, sizeof tit);
    dos_texto(nombre, nom, sizeof nom);
    dos_nombre_limpio(nom);
    globs[0] = 0;
    if (patron && *patron && (!dos_globs(patron, globs, sizeof globs) || !strcmp(globs, "*"))) globs[0] = 0;
    /* el cajón: el pedido (o, en Latin-1, en UTF-8), el de la última vez, el actual */
    hay = cajon && *cajon && dos_sitio(cajon, &s) && dos_es_cajon(&s);
    if (!hay && cajon && *cajon) {
        dos_texto(cajon, caj, sizeof caj);
        hay = dos_sitio(caj, &s) && dos_es_cajon(&s);
    }
    if (!hay && modo != 2 && ultimo[0]) hay = dos_sitio(ultimo, &s) && dos_es_cajon(&s);
    if (!hay) hay = dos_sitio("", &s);
    strcpy(caj, hay ? p_camino(&s) : ".");
#ifndef _WIN32
    if (caj[0] != '/') {                          /* (entero: el diálogo es otro programa) */
        if (!getcwd(entero, sizeof entero)) strcpy(entero, "/");
        if (strcmp(caj, ".") && strlen(entero) + strlen(caj) + 2 < sizeof entero) {
            strcat(entero, "/");
            strcat(entero, caj);
        }
        strcpy(caj, entero);
    }
#else
    (void)entero;
#endif
    out[0] = 0;
    r = dash_dialogo_sistema(modo, tit, globs, caj, nom, out, (unsigned long)cap);
    if (r == 1 && strlen(out) >= DOS_CAMINO) {    /* (los ficheros de Dash no llegan a tanto: dos_sitio) */
        dash_dialogo_aviso(tit, "La ruta elegida es demasiado larga: el máximo son 255 bytes.",
                           "The chosen path is too long: 255 bytes at most.");
        r = -1;
    }
    if (r != 1) out[0] = 0;
    else if (modo != 2) {
        strcpy(ultimo, out);
        ultimo[dos_ultimo(ultimo) - ultimo] = 0;
    }
    return r;
}
#endif

/* Ficheros abiertos: con un búfer de 4 KB, para leer o escribir de poco en poco (FGetC, FPutC) sin un viaje al
   servicio cada vez. Con la memoria de los búferes de Dash (por debajo de 2 GB): file_open da el fichero a un Int, que
   en DashOS es de 32 bits */
#define DOS_BUF 4096
typedef struct { long h, pos, bpos, blen; int sucio; unsigned char buf[DOS_BUF]; } DFile;

static int dos_vaciar(DFile *f)
{
    long w = f->sucio && f->blen ? ds_pwrite(f->h, f->bpos, f->buf, f->blen) : f->blen;
    int ok = !f->sucio || w == f->blen;
    f->sucio = 0;
    f->blen = 0;
    return ok;
}

static LONG dos_flush(BPTR fh) { return fh ? dos_vaciar((DFile *)fh) : 0; }

BPTR Open(CONST_STRPTR name, LONG mode)
{
    DSitio s;
    DFile *f;
    long h;
    if (!dos_sitio((const char *)name, &s)) return 0;
    if (ds_open(&s, mode == MODE_OLDFILE ? 0 : mode == MODE_NEWFILE ? 1 : 2, &h) != 0) return 0;
    if (!(f = dash_plat_buffer_alloc(sizeof *f))) { ds_close(h); return 0; }
    f->h = h;
    return (BPTR)f;
}

LONG Close(BPTR fh)
{
    DFile *f = (DFile *)fh;
    int ok;
    if (!f || fh == 1 || fh == 2) return 0;
    ok = dos_vaciar(f);
    ds_close(f->h);
    dash_plat_buffer_free(f);
    return ok;
}

/* La entrada del programa (Input(), la asa 2): con su búfer, para FGets de carácter en carácter. Lo que hay de una
   vez (una línea del terminal) o lo que se pide, sin esperar a llenar el búfer */
static unsigned char dos_in_buf[DOS_BUF];
static long dos_in_pos, dos_in_len;

static LONG dos_in_read(unsigned char *d, LONG len)
{
    long r;
    if (dos_in_pos >= dos_in_len) {
        if (len >= DOS_BUF) return (LONG)dash_plat_read(d, len);
        if ((r = dash_plat_read(dos_in_buf, DOS_BUF)) <= 0) return (LONG)r;
        dos_in_pos = 0;
        dos_in_len = r;
    }
    r = dos_in_len - dos_in_pos;
    if (r > len) r = len;
    memcpy(d, dos_in_buf + dos_in_pos, (unsigned long)r);
    dos_in_pos += r;
    return (LONG)r;
}

LONG Read(BPTR fh, APTR buf, LONG len)
{
    DFile *f = (DFile *)fh;
    unsigned char *d = buf;
    long hecho = 0, k, r;
    if (fh == 2 && len >= 0) return dos_in_read(d, len);
    if (!f || fh == 1 || len < 0) return -1;
    if (f->sucio && !dos_vaciar(f)) return -1;
    while (hecho < len) {
        if (f->pos >= f->bpos && f->pos < f->bpos + f->blen) {
            k = f->bpos + f->blen - f->pos;
            if (k > len - hecho) k = len - hecho;
            memcpy(d + hecho, f->buf + (f->pos - f->bpos), (unsigned long)k);
            hecho += k;
            f->pos += k;
            continue;
        }
        if (len - hecho >= DOS_BUF) {                  /* mucho de una vez: sin el búfer */
            r = ds_pread(f->h, f->pos, d + hecho, len - hecho);
            if (r < 0) return hecho ? hecho : -1;
            hecho += r;
            f->pos += r;
            break;
        }
        r = ds_pread(f->h, f->pos, f->buf, DOS_BUF);
        if (r < 0) return hecho ? hecho : -1;
        f->bpos = f->pos;
        f->blen = r;
        if (!r) break;
    }
    return hecho;
}

static LONG dos_write(BPTR fh, const void *buf, LONG len)
{
    DFile *f = (DFile *)fh;
    long r;
    if (!f || len < 0) return -1;
    if (f->sucio && f->pos == f->bpos + f->blen && f->blen + len <= DOS_BUF) {
        memcpy(f->buf + f->blen, buf, (unsigned long)len);
        f->blen += len;
        f->pos += len;
        return len;
    }
    if (!dos_vaciar(f)) return -1;
    if (len >= DOS_BUF) {
        r = ds_pwrite(f->h, f->pos, buf, len);
        if (r > 0) f->pos += r;
        return r;
    }
    memcpy(f->buf, buf, (unsigned long)len);
    f->bpos = f->pos;
    f->blen = len;
    f->sucio = 1;
    f->pos += len;
    return len;
}

LONG Seek(BPTR fh, LONG pos, LONG mode)
{
    DFile *f = (DFile *)fh;
    long antes, n;
    if (!f || fh == 1 || fh == 2) return -1;
    antes = f->pos;
    if (mode == OFFSET_END) {
        if (f->sucio && !dos_vaciar(f)) return -1;
        if ((n = ds_size(f->h)) < 0) return -1;
        n += pos;
    } else n = mode == OFFSET_CURRENT ? f->pos + pos : pos;
    if (n < 0) return -1;
    f->pos = n;
    return (LONG)antes;
}

LONG FGetC(BPTR fh)
{
    unsigned char c;
    return Read(fh, &c, 1) == 1 ? c : -1;
}
LONG UnGetC(BPTR fh, LONG c)
{
    DFile *f = (DFile *)fh;
    if (fh == 2) {
        if (c == -1 || !dos_in_pos) return 0;
        dos_in_buf[--dos_in_pos] = (unsigned char)c;
        return c;
    }
    if (!f || fh == 1 || c == -1 || !f->pos) return 0;
    f->pos--;
    return c;
}
STRPTR FGets(BPTR fh, STRPTR buf, ULONG len)
{
    ULONG n = 0;
    LONG c;
    if (!len) return NULL;
    while (n + 1 < len && (c = FGetC(fh)) != -1) {
        buf[n++] = (UBYTE)c;
        if (c == '\n') break;
    }
    buf[n] = 0;
    return n ? buf : NULL;
}
LONG FPutC(BPTR fh, LONG c)
{
    unsigned char b = (unsigned char)c;
    return Write(fh, &b, 1) == 1 ? c : -1;
}
LONG FPuts(BPTR fh, CONST_STRPTR s)
{
    LONG n = (LONG)strlen((const char *)s);
    return Write(fh, s, n) == n ? 0 : -1;
}

/* Cerrojos: un sitio que existe (y, al listar, lo que lleva leído) */
BPTR Lock(CONST_STRPTR name, LONG mode)
{
    DLock *l;
    DInfo d;
    (void)mode;
    if (!(l = AllocVec(sizeof *l, MEMF_CLEAR))) return 0;
    if (!dos_sitio((const char *)name, &l->s) || ds_stat(&l->s, &d) != 0) { FreeVec(l); return 0; }
    return (BPTR)l;
}
void UnLock(BPTR lock)
{
    DLock *l = (DLock *)lock;
    if (!l) return;
    if (l->listando) ds_list_close(&l->l);
    FreeVec(l);
}
BPTR DupLock(BPTR lock)
{
    DLock *l;
    if (!lock || !(l = AllocVec(sizeof *l, MEMF_CLEAR))) return 0;
    l->s = ((DLock *)lock)->s;
    return (BPTR)l;
}
BPTR CurrentDir(BPTR lock)
{
    DLock *antes = dos_actual;
    dos_actual = (DLock *)lock;
    return (BPTR)antes;
}

APTR AllocDosObject(ULONG type, const void *tags) { (void)tags; return type == DOS_FIB ? AllocVec(sizeof(struct FileInfoBlock), MEMF_CLEAR) : NULL; }
void FreeDosObject(ULONG type, APTR p) { (void)type; if (p) FreeVec(p); }

/* La fecha de Unix (segundos desde 1970) como DateStamp (días desde 1978, minutos y tics de 1/50 s) */
static void dos_fecha(long t, struct DateStamp *ds)
{
    t -= 252460800L;
    if (t < 0) t = 0;
    ds->ds_Days = (LONG)(t / 86400);
    ds->ds_Minute = (LONG)(t % 86400 / 60);
    ds->ds_Tick = (LONG)(t % 60 * 50);
}

static void dos_fib(struct FileInfoBlock *fib, const char *name, const DInfo *d)
{
    unsigned long n = strlen(name);
    if (n > sizeof fib->fib_FileName - 1) n = sizeof fib->fib_FileName - 1;
    memcpy(fib->fib_FileName, name, n);
    fib->fib_FileName[n] = 0;
    fib->fib_DirEntryType = fib->fib_EntryType = d->type == 2 ? ST_USERDIR : d->type == 3 ? ST_SOFTLINK : ST_FILE;
    fib->fib_Size = d->type == 2 ? 0 : (LONG)d->size;
    fib->fib_NumBlocks = (LONG)((d->size + 511) / 512);
    fib->fib_Protection = (LONG)d->prot;
    dos_fecha(d->date, &fib->fib_Date);
    strcpy(fib->fib_Comment, d->comment);
}

LONG Examine(BPTR lock, struct FileInfoBlock *fib)
{
    DLock *l = (DLock *)lock;
    DInfo d;
    if (!l || !fib || ds_stat(&l->s, &d) != 0) return 0;
#if !defined(DASH_PLAT_LINUX) && !defined(DASH_PLAT_POSIX)
    a_comentario(&l->s, &d);
#endif
    if (l->listando) { ds_list_close(&l->l); l->listando = 0; }
    dos_fib(fib, *dos_ultimo(l->s.path) ? dos_ultimo(l->s.path) : "", &d);
    return 1;
}

LONG ExNext(BPTR lock, struct FileInfoBlock *fib)
{
    DLock *l = (DLock *)lock;
    DInfo d;
    char name[108];
    if (!l || !fib) return 0;
    if (!l->listando) {
        if (ds_list_open(&l->s, &l->l) != 0) return 0;
        l->listando = 1;
    }
    if (!ds_list_next(&l->l, name, &d)) return 0;
    dos_fib(fib, name, &d);
    return 1;
}

LONG NameFromLock(BPTR lock, STRPTR buf, LONG len)
{
    DSitio s;
    if (lock) return ds_nombre(&((DLock *)lock)->s, (char *)buf, len);
    return dos_sitio("", &s) && ds_nombre(&s, (char *)buf, len);
}

/* file_real_path: el nombre de un fichero o cajón como lo da su sistema de ficheros, o "" si no está. Vale hasta la
   llamada siguiente */
const char *dash_dos_real_path(const char *name)
{
    static char path[512];
    BPTR l = name && *name ? Lock((CONST_STRPTR)name, ACCESS_READ) : 0;
    path[0] = 0;
    if (l) {
        if (!NameFromLock(l, (STRPTR)path, sizeof(path))) path[0] = 0;
        UnLock(l);
    }
    return path;
}

#ifndef DASH_PLAT_POSIX                  /* (en un escritorio, los de main: HOST_ARGS_RUNTIME) */
#ifndef DASH_PLAT_LINUX
const char *dash_con_args(void) __attribute__((weak));      /* (kit-c: los del canal de arranque, tal cual) */
#endif

/* Los argumentos del programa (arg_count, arg): los parte una vez, como AmigaDOS: por espacios; entre comillas valen los
   espacios, y *" es una comilla, *n un salto de línea, *e un ESC y ** un asterisco. Con DASH_PLAT_LINUX (qemu, las
   pruebas), los de $DASH_ARGS. Lo que no quepa se pierde entero: nunca medio argumento. */
#define DOS_ARGS 64
static char dos_args_texto[2048];
static const char *dos_args[DOS_ARGS];
static int dos_args_son = -1;

static void dos_partir_args(const char *c)
{
    char *d = dos_args_texto, *const fin = dos_args_texto + sizeof dos_args_texto - 1;
    dos_args_son = 0;
    while (c && dos_args_son < DOS_ARGS) {
        char *const empieza = d;
        int comillas = 0;
        while (*c == ' ' || *c == '\t' || *c == '\n' || *c == '\r') c++;
        if (!*c) return;
        if (*c == '"') {
            comillas = 1;
            c++;
        }
        for (; *c && d < fin; c++) {
            char x = *c;
            if (comillas ? x == '"' : x == ' ' || x == '\t' || x == '\n' || x == '\r') break;
            if (comillas && x == '*' && c[1]) {
                x = *++c;
                x = x == 'n' || x == 'N' ? '\n' : x == 'e' || x == 'E' ? 27 : x;
            }
            *d++ = x;
        }
        if (d == fin && *c) return;
        if (comillas && *c == '"') c++;
        *d++ = 0;
        dos_args[dos_args_son++] = empieza;
        if (d >= fin) return;
    }
}

long dash_dos_arg_count(void)
{
    if (dos_args_son < 0) {
#ifdef DASH_PLAT_LINUX
        dos_partir_args(dash_plat_getenv("DASH_ARGS"));
#else
        dos_partir_args(dash_con_args ? dash_con_args() : NULL);
#endif
    }
    return dos_args_son;
}

const char *dash_dos_arg(long i) { return i >= 0 && i < dash_dos_arg_count() ? dos_args[i] : ""; }
#endif

BPTR CreateDir(CONST_STRPTR name)
{
    DSitio s;
    if (!dos_sitio((const char *)name, &s) || ds_mkdir(&s) != 0) return 0;
    return Lock(name, ACCESS_READ);
}
LONG DeleteFile(CONST_STRPTR name)
{
    DSitio s;
    return dos_sitio((const char *)name, &s) && ds_delete(&s) == 0;
}
LONG Rename(CONST_STRPTR a, CONST_STRPTR b)
{
    DSitio sa, sb;
    return dos_sitio((const char *)a, &sa) && dos_sitio((const char *)b, &sb) && ds_rename(&sa, &sb) == 0;
}
LONG SetProtection(CONST_STRPTR name, LONG bits)
{
    DSitio s;
    return dos_sitio((const char *)name, &s) && ds_protect(&s, bits) == 0;
}
LONG SetComment(CONST_STRPTR name, CONST_STRPTR text)
{
    DSitio s;
    return dos_sitio((const char *)name, &s) && ds_comment(&s, (const char *)text) == 0;
}
LONG SetFileDate(CONST_STRPTR name, const struct DateStamp *ds)
{
    DSitio s;
    return dos_sitio((const char *)name, &s) &&
           ds_setdate(&s, 252460800L + ds->ds_Days * 86400L + ds->ds_Minute * 60L + ds->ds_Tick / 50) == 0;
}

/* Un fichero entero en memoria de AllocVec con un 0 detrás (los catálogos); NULL si no está */
void *dash_plat_file_load(const char *path, long *size)
{
    BPTR f = Open((CONST_STRPTR)path, MODE_OLDFILE);
    unsigned char *d;
    long n;
    if (!f) return NULL;
    Seek(f, 0, OFFSET_END);
    n = Seek(f, 0, OFFSET_BEGINNING);
    if (n < 0 || n > 0x1000000L || !(d = AllocVec((ULONG)n + 1, MEMF_ANY))) { Close(f); return NULL; }
    if (Read(f, d, n) != n) { Close(f); FreeVec(d); return NULL; }
    Close(f);
    d[n] = 0;
    *size = n;
    return d;
}
