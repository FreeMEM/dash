/* Dash en un sistema de escritorio con POSIX (Linux y macOS; Dash 3.0, docs/DASH3_LOOP.md): las funciones de
   plataforma de runtime/dashos/plat.c sobre la libc del sistema. Lo incluye plat.c con -DDASH_PLAT_POSIX; con eso
   plat.c deja a la libc el arranque, exit, malloc y lo de string.h, y pone encima lo de siempre: la memoria con los
   nombres de exec, la salida (Printf) y los ficheros (dos.c, con su parte de POSIX).

   Un búfer de Dash (buffer_alloc, file_open...) se guarda en un Int de 32 bits: va por debajo de 2 GB, como en
   DashOS. Linux y macOS de Intel dejan poner memoria ahí; macOS en ARM64 no (su __PAGEZERO ocupa los 4 GB de
   abajo): pendiente para la fase E7.

   En Windows, lo mismo sobre Win32: win32.h. */
#ifdef _WIN32
#include "win32.h"
#else
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sched.h>
#include <sys/mman.h>

long dash_plat_write(const void *buf, long len)
{
    const char *p = buf;
    long n = len;
    while (n > 0) {
        ssize_t w = write(1, p, (size_t)n);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return -1;
        p += w;
        n -= w;
    }
    return len;
}

long dash_plat_read(void *buf, long len)
{
    ssize_t r;
    while ((r = read(0, buf, (size_t)len)) < 0 && errno == EINTR) ;
    return (long)r;
}

void dash_plat_exit(int code) { exit(code); }

void dash_plat_sleep(unsigned long us)
{
    struct timespec ts = { (time_t)(us / 1000000), (long)(us % 1000000) * 1000 }, rest;
    while (nanosleep(&ts, &rest) < 0 && errno == EINTR) ts = rest;
}

/* páginas nuevas a cero; se piden cerca de 4 GB (DASH_HEAP_BASE) para que un puntero cortado a 32 bits no valga */
static unsigned long posix_heap_next;
void *dash_plat_pages(unsigned long bytes)
{
    void *p = mmap((void *)(posix_heap_next ? posix_heap_next : 0x100000000UL), bytes, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED) return NULL;
    posix_heap_next = (unsigned long)p + bytes;
    return p;
}

/* memoria en una dirección fija (los búferes por debajo de 2 GB, la caja por debajo de 4 GB); 0 si está ocupada */
static int dash_posix_map(unsigned long at, unsigned long bytes)
{
#ifdef MAP_FIXED_NOREPLACE
    int fl = MAP_PRIVATE | MAP_ANON | MAP_FIXED_NOREPLACE;
#else
    int fl = MAP_PRIVATE | MAP_ANON;
#endif
    void *p = mmap((void *)at, bytes, PROT_READ | PROT_WRITE, fl, -1, 0);
    if (p == MAP_FAILED) return 0;
    if ((unsigned long)p != at) { munmap(p, bytes); return 0; }
    return 1;
}

/* las llamadas propias de DashOS (canales, llaves, procesos...): no hay en un escritorio */
long dash_os_call(long n, long a, long b, long c, long d, long e, long out[2])
{
    (void)n; (void)a; (void)b; (void)c; (void)d; (void)e;
    if (out) out[0] = out[1] = 0;
    return -6;                                    /* E_TIPO */
}

long dash_plat_windows_key(void) { return 1; }

/* un hilo del sistema (task_start, fase E5): f(arg) con al menos esa pila; NULL si no se puede */
#include <pthread.h>
void *dash_plat_thread_start(void *(*f)(void *), void *arg, unsigned long stack)
{
    pthread_t t;
    pthread_attr_t at;
    int r;
    if (pthread_attr_init(&at)) return NULL;
    if (stack) pthread_attr_setstacksize(&at, (size_t)stack);
    dash_plat_threaded = 1;                       /* (desde ahora, la memoria con cerrojo: plat.c) */
    r = pthread_create(&t, &at, f, arg);
    pthread_attr_destroy(&at);
    return r ? NULL : (void *)t;
}

void dash_plat_thread_join(void *t) { pthread_join((pthread_t)t, NULL); }
void dash_plat_yield(void) { sched_yield(); }

/* un cerrojo y una espera entre hilos (los canales de Dash, docs/TAREAS_DISEÑO.md, T3); NULL si no hay memoria */
void *dash_plat_lock_new(void)
{
    pthread_mutex_t *m = malloc(sizeof(pthread_mutex_t));
    if (m && pthread_mutex_init(m, NULL)) { free(m); m = NULL; }
    return m;
}
void dash_plat_lock(void *l) { pthread_mutex_lock((pthread_mutex_t *)l); }
void dash_plat_unlock(void *l) { pthread_mutex_unlock((pthread_mutex_t *)l); }
void dash_plat_lock_free(void *l) { pthread_mutex_destroy((pthread_mutex_t *)l); free(l); }
void *dash_plat_cond_new(void)
{
    pthread_cond_t *c = malloc(sizeof(pthread_cond_t));
#ifdef __APPLE__
    if (c && pthread_cond_init(c, NULL)) { free(c); c = NULL; }
#else
    pthread_condattr_t a;                  /* (el reloj de dash_plat_cond_wait_ms: uno que nadie pone en hora) */
    if (pthread_condattr_init(&a)) { free(c); return NULL; }
    pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    if (c && pthread_cond_init(c, &a)) { free(c); c = NULL; }
    pthread_condattr_destroy(&a);
#endif
    return c;
}
/* suelta l, espera a un dash_plat_cond_wake de c y vuelve con l cogido */
void dash_plat_cond_wait(void *c, void *l) { pthread_cond_wait((pthread_cond_t *)c, (pthread_mutex_t *)l); }
/* lo mismo, como mucho ms milisegundos */
void dash_plat_cond_wait_ms(void *c, void *l, long ms)
{
    struct timespec t;
    if (ms < 0) ms = 0;
#ifdef __APPLE__
    t.tv_sec = ms / 1000;
    t.tv_nsec = ms % 1000 * 1000000L;
    pthread_cond_timedwait_relative_np((pthread_cond_t *)c, (pthread_mutex_t *)l, &t);
#else
    clock_gettime(CLOCK_MONOTONIC, &t);
    t.tv_sec += ms / 1000;
    t.tv_nsec += ms % 1000 * 1000000L;
    if (t.tv_nsec >= 1000000000L) { t.tv_nsec -= 1000000000L; t.tv_sec++; }
    pthread_cond_timedwait((pthread_cond_t *)c, (pthread_mutex_t *)l, &t);
#endif
}
void dash_plat_cond_wake(void *c) { pthread_cond_broadcast((pthread_cond_t *)c); }   /* (a todos los que esperan) */
void dash_plat_cond_free(void *c) { pthread_cond_destroy((pthread_cond_t *)c); free(c); }
long dash_plat_cpu_cores(void) { long n = sysconf(_SC_NPROCESSORS_ONLN); return n > 0 ? n : 1; }

long dash_plat_program_path(char *out, long cap)
{
#ifdef __linux__
    ssize_t n = readlink("/proc/self/exe", out, (size_t)cap - 1);
    if (n <= 0) return 0;
    out[n] = 0;
    return (long)n;
#else
    (void)out; (void)cap;
    return 0;                                     /* (macOS: _NSGetExecutablePath, en E7) */
#endif
}

ULONG AvailMem(ULONG flags)
{
    unsigned long long n = 0;
    if (flags & MEMF_CHIP) return 0;
#ifdef __linux__
    {
        /* /proc/meminfo: MemTotal o MemAvailable, en kB */
        const char *clave = flags & MEMF_TOTAL ? "MemTotal:" : "MemAvailable:";
        char linea[128];
        FILE *f = fopen("/proc/meminfo", "r");
        if (f) {
            while (fgets(linea, sizeof linea, f))
                if (!strncmp(linea, clave, strlen(clave))) { n = strtoull(linea + strlen(clave), NULL, 10) * 1024ULL; break; }
            fclose(f);
        }
    }
#else
    {
        long pag = sysconf(_SC_PAGESIZE), total = sysconf(_SC_PHYS_PAGES);
        if (pag > 0 && total > 0) n = (unsigned long long)pag * (unsigned long long)total / (flags & MEMF_TOTAL ? 1 : 2);
    }
#endif
    return n > 0x7FFFFFFFULL ? 0x7FFFFFFFUL : (ULONG)n;
}

unsigned long long dash_plat_now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000ULL + (unsigned long long)ts.tv_nsec / 1000ULL;
}

/* Al salir (por exit o al volver de main): lo que el programa pidió con atexit y la salida que quede en el búfer */
void _dash_atexit_run(void);
LONG Flush(BPTR fh);
static void dash_posix_fin(void)
{
    _dash_atexit_run();
    Flush(1);
}
__attribute__((constructor)) static void dash_posix_inicio(void) { atexit(dash_posix_fin); }
#endif   /* !_WIN32 */
