/* Dash en DashOS (AArch64, little-endian o big-endian; docs/AARCH64_LOOP.md): lo que el runtime de Dash toma de AmigaOS, sin
   AmigaOS debajo. Los tipos tienen el tamaño de los del Amiga (LONG de 32 bits) y los punteros, el del
   procesador (64 bits). Las funciones de memoria y de salida tienen el nombre y el comportamiento de las de exec
   y dos; las pone plat.c sobre las funciones de plataforma (dash_plat_*), las únicas que saben del sistema. */
#ifndef DASH_DASHOS_H
#define DASH_DASHOS_H
#define _DASH_DASHOS 1

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

typedef int32_t LONG;
typedef uint32_t ULONG;
typedef int16_t WORD;
typedef uint16_t UWORD;
typedef int8_t BYTE;
typedef uint8_t UBYTE;
typedef int16_t BOOL;
typedef void *APTR;
typedef unsigned char *STRPTR;
typedef const unsigned char *CONST_STRPTR;
typedef intptr_t BPTR;
typedef float FLOAT;
typedef double DOUBLE;
typedef void VOID;
typedef intptr_t _DashP;   /* un entero del tamaño de un puntero (en el Amiga, LONG) */
typedef uintptr_t _DashUP;  /* sin signo (ULONG) */
#define _DASH_SLOT_SH 3          /* los bytes de un elemento de lista (un _DashP) como desplazamiento */
#define CONST const
#define TRUE 1
#define FALSE 0
#ifndef NULL
#define NULL ((void *)0)
#endif

#define MEMF_ANY 0UL
#define MEMF_PUBLIC (1UL << 0)
#define MEMF_CHIP (1UL << 1)
#define MEMF_FAST (1UL << 2)
#define MEMF_CLEAR (1UL << 16)
#define MEMF_LARGEST (1UL << 17)
#define MEMF_TOTAL (1UL << 19)

/* exec */
APTR CreatePool(ULONG flags, ULONG puddle, ULONG threshold);
void DeletePool(APTR pool);
APTR AllocPooled(APTR pool, ULONG size);
void FreePooled(APTR pool, APTR mem, ULONG size);
APTR AllocMem(ULONG size, ULONG flags);
void FreeMem(APTR mem, ULONG size);
APTR AllocVec(ULONG size, ULONG flags);
void FreeVec(APTR mem);
void CopyMem(const void *src, void *dst, ULONG size);

/* dos: la salida del programa. Printf y VPrintf entienden lo de RawDoFmt que usa Dash (%s %ld %lu %lx %lX %c
   %%, ancho, relleno con 0 y "-"); un %d sin l es también un LONG (todos los argumentos lo son) */
extern APTR DOSBase, IntuitionBase;
BPTR Output(void);
/* la entrada estándar del sistema (console_read, console_read_line): Read y FGets en Input(). GetArgStr da NULL: fuera
   del Amiga los argumentos no van a la entrada */
BPTR Input(void);
STRPTR GetArgStr(void);
LONG Printf(CONST_STRPTR fmt, ...);
LONG VPrintf(CONST_STRPTR fmt, const intptr_t *args);
LONG PutStr(CONST_STRPTR s);
LONG Write(BPTR fh, const void *buf, LONG len);
LONG Flush(BPTR fh);
void Delay(LONG ticks);

/* dos: ficheros y cajones (runtime/dashos/dos.c), sobre el servicio de archivos de DashOS o, en Linux, sus llamadas */
#define MODE_OLDFILE 1005
#define MODE_NEWFILE 1006
#define MODE_READWRITE 1004
#define OFFSET_BEGINNING (-1)
#define OFFSET_CURRENT 0
#define OFFSET_END 1
#define SHARED_LOCK (-2)
#define ACCESS_READ (-2)
#define EXCLUSIVE_LOCK (-1)
#define ACCESS_WRITE (-1)
#define DOS_FIB 2
#define ST_USERDIR 2
#define ST_SOFTLINK 3
#define ST_FILE (-3)
struct DateStamp { LONG ds_Days, ds_Minute, ds_Tick; };
struct FileInfoBlock {
    LONG fib_DiskKey, fib_DirEntryType;
    char fib_FileName[108];
    LONG fib_Protection, fib_EntryType, fib_Size, fib_NumBlocks;
    struct DateStamp fib_Date;
    char fib_Comment[80];
    UWORD fib_OwnerUID, fib_OwnerGID;
    char fib_Reserved[32];
};
BPTR Open(CONST_STRPTR name, LONG mode);
LONG Close(BPTR fh);
LONG Read(BPTR fh, APTR buf, LONG len);
LONG Seek(BPTR fh, LONG pos, LONG mode);
LONG FGetC(BPTR fh);
LONG UnGetC(BPTR fh, LONG c);
STRPTR FGets(BPTR fh, STRPTR buf, ULONG len);
LONG FPutC(BPTR fh, LONG c);
LONG FPuts(BPTR fh, CONST_STRPTR s);
BPTR Lock(CONST_STRPTR name, LONG mode);
void UnLock(BPTR lock);
BPTR DupLock(BPTR lock);
BPTR CurrentDir(BPTR lock);
APTR AllocDosObject(ULONG type, const void *tags);
void FreeDosObject(ULONG type, APTR p);
LONG Examine(BPTR lock, struct FileInfoBlock *fib);
LONG ExNext(BPTR lock, struct FileInfoBlock *fib);
LONG NameFromLock(BPTR lock, STRPTR buf, LONG len);
const char *dash_dos_real_path(const char *name);       /* file_real_path */
long dash_plat_time_unix(void);                         /* time_unix: los segundos desde 1970 (UTC); 0, no se sabe */
long dash_dos_arg_count(void);                          /* arg_count, arg */
const char *dash_dos_arg(long i);
BPTR CreateDir(CONST_STRPTR name);
LONG DeleteFile(CONST_STRPTR name);
LONG Rename(CONST_STRPTR a, CONST_STRPTR b);
LONG SetProtection(CONST_STRPTR name, LONG bits);
LONG SetComment(CONST_STRPTR name, CONST_STRPTR text);
LONG SetFileDate(CONST_STRPTR name, const struct DateStamp *ds);

/* la libc que usa el runtime */
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strcpy(char *d, const char *s);
char *strchr(const char *s, int c);
char *strcat(char *d, const char *s);
char *strncpy(char *d, const char *s, size_t n);
void exit(int code) __attribute__((noreturn));
void *malloc(size_t n);
void *calloc(size_t n, size_t size);
void *realloc(void *p, size_t n);
void free(void *p);

/* Las funciones de plataforma (plat.c tiene las de DashOS y las de Linux, para qemu-aarch64; quien aloje el
   runtime de otra manera pone las suyas): */
long dash_plat_write(const void *buf, long len);      /* a la salida del programa */
long dash_plat_read(void *buf, long len);             /* de su entrada: bytes leídos, 0 al final, < 0 si falla */
void dash_plat_exit(int code) __attribute__((noreturn));
void *dash_plat_pages(unsigned long bytes);           /* páginas nuevas, a cero, alineadas a 4 KB; NULL sin memoria */
void dash_plat_sleep(unsigned long us);               /* esperar sin gastar CPU (A7: Delay) */
/* una llamada al kernel de DashOS (A7: canales, llaves, procesos...): el número y hasta 5 argumentos; da x0, y x1 y
   x2 en out[0] y out[1]. En Linux (qemu-aarch64), plat.c imita en el propio programa los canales, las llaves, los
   temporizadores y la memoria; procesos y grupos dan E_TIPO (-6) */
long dash_os_call(long n, long a, long b, long c, long d, long e, long out[2]);
/* buffer_alloc y buffer_free (A7): memoria por debajo de 2 GB, a cero, para que un búfer quepa en un Int */
void *dash_plat_buffer_alloc(unsigned long bytes);
void dash_plat_buffer_free(void *p);
/* memoria para estructuras de AmigaOS (@amiga struct: amiga_alloc), por debajo de 4 GB: la de la caja Amiga */
void *dash_plat_box_alloc(unsigned long bytes);
void dash_plat_box_free(void *p, unsigned long bytes);
/* un fichero entero, por su nombre del Amiga ("LOCALE:Catalogs/..."), en memoria de AllocVec con un 0 detrás; NULL si
   no está o no se sabe dónde (los catálogos; los nombres, en runtime/dashos/dos.c) */
void *dash_plat_file_load(const char *path, long *size);
/* los diálogos de ficheros: los del sistema en un escritorio (dos.c y runtime/anfitrion/dialogos.c) y el selector de
   DashOS en DashOS (dos.c). Modo 0 abrir, 1 guardar, 2 cajón; el patrón, el cajón y el nombre, como los da el programa. 1
   y la ruta entera en out (en DashOS, "Elegido:..." o "Carpeta:..."), 0 si se canceló, -1 si no se pudo enseñar (en un
   escritorio, con un aviso) */
long dash_plat_dialogo(int modo, const char *titulo, const char *patron, const char *cajon, const char *nombre,
                       char *out, long cap);
/* una variable del entorno (en Linux; en DashOS aún no hay: NULL) */
const char *dash_plat_getenv(const char *name);
/* la llave del compositor ("ventanas"), según las que traía el programa al nacer: 3 si las tenía, si no 1 */
long dash_plat_windows_key(void);
/* un escritorio (DASH_PLAT_POSIX): microsegundos de un reloj que no vuelve atrás (time_ms); long long, porque en
   Windows un long es de 32 bits */
unsigned long long dash_plat_now_us(void);
/* la ruta entera del ejecutable en out (cap bytes); su largo, o 0 si no se sabe */
long dash_plat_program_path(char *out, long cap);
/* la memoria libre (o con MEMF_TOTAL, toda) del sistema, como AvailMem: sin chip (MEMF_CHIP da 0); como mucho 2 GB - 1,
   porque Dash la da en un Int */
ULONG AvailMem(ULONG flags);
#ifdef DASH_PLAT_POSIX
/* hilos del sistema (task_start e image_decode_start en un escritorio): f(arg) en otro hilo con al menos esa pila (0: la
   de serie); su asa, o NULL. Desde el primero, dash_plat_threaded vale 1 y la memoria de plat.c (AllocVec, pools,
   búferes) va con cerrojo */
extern volatile int dash_plat_threaded;
void *dash_plat_thread_start(void *(*f)(void *), void *arg, unsigned long stack);
void dash_plat_thread_join(void *t);         /* espera a que acabe y lo suelta */
void dash_plat_yield(void);                  /* deja la CPU a otro hilo */
/* un cerrojo y una espera entre hilos (los canales, T3): dash_plat_cond_wait suelta el cerrojo mientras espera a un
   dash_plat_cond_wake (que despierta a todos) y vuelve con él */
void *dash_plat_lock_new(void);
void dash_plat_lock(void *l);
void dash_plat_unlock(void *l);
void dash_plat_lock_free(void *l);
void *dash_plat_cond_new(void);
void dash_plat_cond_wait(void *c, void *l);
void dash_plat_cond_wait_ms(void *c, void *l, long ms);   /* lo mismo, como mucho ms */
void dash_plat_cond_wake(void *c);
void dash_plat_cond_free(void *c);
long dash_plat_cpu_cores(void);              /* los núcleos del sistema (cpu_cores) */
#endif
/* el espacio libre en KB del volumen de un camino del Amiga o del sistema; -1 si no se sabe (runtime/dashos/dos.c) */
long dash_plat_path_free_kb(const char *name);
#define _DASH_AMIGA_ALLOC(n) ((_DashP)dash_plat_box_alloc((unsigned long)(n)))
#define _DASH_AMIGA_FREE(p, n) dash_plat_box_free((void *)(_DashP)(p), (unsigned long)(n))

#endif
