/* La biblioteca de C de la orden dash en AmigaOS 4 (libc_os4.c, libc_num.c y arranque_os4.c): solo lo que usan dashc,
   zlib y Ryu. Con estas cabeceras, la orden no lleva nada de newlib. */
#ifndef DASH_LIBC_H
#define DASH_LIBC_H
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>

/* stdio.h */
typedef struct dash_file FILE;
extern FILE *dash_stdout, *dash_stderr;
#define stdout dash_stdout
#define stderr dash_stderr
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE *fopen(const char *n, const char *m);
int fclose(FILE *f);
size_t fread(void *p, size_t t, size_t n, FILE *f);
size_t fwrite(const void *p, size_t t, size_t n, FILE *f);
int fseek(FILE *f, long p, int d);
long ftell(FILE *f);
void rewind(FILE *f);
int fflush(FILE *f);
int fputs(const char *s, FILE *f);
int fputc(int c, FILE *f);
int puts(const char *s);
int putchar(int c);
int printf(const char *f, ...) __attribute__((format(printf, 1, 2)));
int fprintf(FILE *o, const char *f, ...) __attribute__((format(printf, 2, 3)));
int vfprintf(FILE *o, const char *f, va_list va);
int sprintf(char *o, const char *f, ...) __attribute__((format(printf, 2, 3)));
int snprintf(char *o, size_t n, const char *f, ...) __attribute__((format(printf, 3, 4)));
int vsnprintf(char *o, size_t n, const char *f, va_list va);

/* stdlib.h */
void *malloc(size_t n);
void *calloc(size_t n, size_t t);
void *realloc(void *p, size_t n);
void free(void *p);
void exit(int c) __attribute__((noreturn));
int atexit(void (*f)(void));
char *getenv(const char *n);
int atoi(const char *s);
long atol(const char *s);
long strtol(const char *s, char **fin, int base);
long long strtoll(const char *s, char **fin, int base);
double strtod(const char *s, char **fin);
void qsort(void *base, size_t n, size_t t, int (*cmp)(const void *, const void *));

/* string.h */
void *memcpy(void *a, const void *b, size_t n);
void *memmove(void *a, const void *b, size_t n);
void *memset(void *a, int c, size_t n);
void *memchr(const void *a, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
int strcasecmp(const char *a, const char *b);
#define stricmp strcasecmp
char *strcpy(char *a, const char *b);
char *strncpy(char *a, const char *b, size_t n);
char *strcat(char *a, const char *b);
char *strncat(char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *s, const char *q);
char *strtok(char *s, const char *sep);

/* ctype.h (solo ASCII, como la C de siempre) */
static inline int isdigit(int c) { return c >= '0' && c <= '9'; }
static inline int isupper(int c) { return c >= 'A' && c <= 'Z'; }
static inline int islower(int c) { return c >= 'a' && c <= 'z'; }
static inline int isalpha(int c) { return isupper(c & ~32); }
static inline int isalnum(int c) { return isalpha(c) || isdigit(c); }
static inline int isxdigit(int c) { return isdigit(c) || ((c & ~32) >= 'A' && (c & ~32) <= 'F'); }
static inline int isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
static inline int isprint(int c) { return c >= 32 && c < 127; }
static inline int toupper(int c) { return islower(c) ? c - 32 : c; }
static inline int tolower(int c) { return isupper(c) ? c + 32 : c; }

/* time.h: la hora del Amiga es la local, y no se sabe de qué zona */
typedef long time_t;
typedef unsigned long clock_t;
#define CLOCKS_PER_SEC 1000
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; };
time_t time(time_t *t);
clock_t clock(void);
struct tm *localtime(const time_t *t);
size_t strftime(char *o, size_t n, const char *f, const struct tm *t);

/* setjmp.h (arranque_os4.c) */
typedef double jmp_buf[30];
int setjmp(jmp_buf b) __attribute__((returns_twice));
void longjmp(jmp_buf b, int v) __attribute__((noreturn));

/* sys/stat.h */
int chmod(const char *n, int modo);

/* assert.h */
#define assert(x) ((void)0)

/* arranque_os4.c lo llama al acabar */
void dash_libc_ini(void);
void dash_libc_fin(void);
#endif
