/* Dash en Windows (Dash 3.0, docs/DASH3_LOOP.md, fase E6): las funciones de plataforma de runtime/dashos/plat.c
   sobre Win32 y la ucrt (llvm-mingw). Va aparte de plat.c porque windows.h define ULONG, BYTE... de otro modo que
   el Amiga: aquí solo tipos de C (los declara win32.h, que incluye posix.h en Windows). lo demás (arranque, exit, malloc, stdio) es de
   la ucrt, como en Linux de la libc. Los textos van en UTF-8: la consola se pone en UTF-8 al arrancar, y el
   manifiesto de cada .exe (win32.rc) pone en UTF-8 la página de códigos del programa (nombres de fichero de la
   ucrt y funciones A de Win32).

   Un búfer de Dash va por debajo de 2 GB, como en Linux: VirtualAlloc en una dirección fija. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>
#include <stdint.h>
#include <locale.h>
#include <shellapi.h>

#define MEMF_CHIP (1UL << 1)
#define MEMF_TOTAL (1UL << 19)

long dash_plat_write(const void *buf, long len)
{
    static HANDLE out;
    const char *p = buf;
    long n = len;
    if (!out) out = GetStdHandle(STD_OUTPUT_HANDLE);
    while (n > 0) {
        DWORD w = 0;
        if (!WriteFile(out, p, (DWORD)n, &w, NULL) || !w) return -1;
        p += w;
        n -= (long)w;
    }
    return len;
}

/* (el final de una tubería es ERROR_BROKEN_PIPE: el final de la entrada, como 0 bytes) */
long dash_plat_read(void *buf, long len)
{
    static HANDLE in;
    DWORD r = 0;
    if (!in) in = GetStdHandle(STD_INPUT_HANDLE);
    if (!in || in == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(in, buf, (DWORD)len, &r, NULL)) return GetLastError() == ERROR_BROKEN_PIPE ? 0 : -1;
    return (long)r;
}

void dash_plat_exit(int code) { exit(code); }

void dash_plat_sleep(unsigned long us)
{
    Sleep((DWORD)((us + 999) / 1000));
}

/* páginas nuevas a cero; se piden por encima de 4 GB para que un puntero cortado a 32 bits no valga */
static unsigned long long posix_heap_next = 0x100000000ULL;
void *dash_plat_pages(unsigned long bytes)
{
    void *p = NULL;
    int i;
    for (i = 0; i < 64 && !p; i++) {
        p = VirtualAlloc((void *)(uintptr_t)posix_heap_next, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!p) posix_heap_next += 0x10000000ULL;    /* (ocupado: 256 MB más allá) */
    }
    if (!p) p = VirtualAlloc(NULL, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!p) return NULL;
    posix_heap_next = (unsigned long long)(uintptr_t)p + bytes;
    return p;
}

/* memoria en una dirección fija (los búferes por debajo de 2 GB, la caja por debajo de 4 GB); 0 si está ocupada */
int dash_posix_map(unsigned long at, unsigned long bytes)
{
    void *p = VirtualAlloc((void *)(uintptr_t)at, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!p) return 0;
    if ((uintptr_t)p != (uintptr_t)at) { VirtualFree(p, 0, MEM_RELEASE); return 0; }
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

long dash_plat_program_path(char *out, long cap)
{
    wchar_t w[1024];
    DWORD n = GetModuleFileNameW(NULL, w, 1024);
    int m;
    if (!n || n >= 1024) return 0;
    m = WideCharToMultiByte(CP_UTF8, 0, w, (int)n, out, (int)cap - 1, NULL, NULL);
    if (m <= 0) return 0;
    out[m] = 0;
    for (n = 0; (int)n < m; n++) if (out[n] == '\\') out[n] = '/';
    return m;
}

unsigned int AvailMem(unsigned int flags)
{
    MEMORYSTATUSEX ms;
    unsigned long long n;
    if (flags & MEMF_CHIP) return 0;
    ms.dwLength = sizeof ms;
    if (!GlobalMemoryStatusEx(&ms)) return 0;
    n = flags & MEMF_TOTAL ? ms.ullTotalPhys : ms.ullAvailPhys;
    return n > 0x7FFFFFFFULL ? 0x7FFFFFFFU : (unsigned int)n;
}

unsigned long long dash_plat_now_us(void)
{
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    /* (en dos partes: c * 1000000 se saldría de 64 bits a los 21 días encendido) */
    return (unsigned long long)(c.QuadPart / f.QuadPart) * 1000000ULL +
           (unsigned long long)(c.QuadPart % f.QuadPart) * 1000000ULL / (unsigned long long)f.QuadPart;
}

/* el espacio libre del disco de un camino, en bytes; -1 si no se sabe. Windows lo pide de un cajón: de un fichero,
   el de su cajón */
long long dash_win_free_bytes(const char *path)
{
    ULARGE_INTEGER libre;
    char p[1024];
    char *c;
    if (strlen(path) >= sizeof p) return -1;
    strcpy(p, path);
    for (;;) {
        if (GetDiskFreeSpaceExA(p, &libre, NULL, NULL)) return (long long)libre.QuadPart;
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES && !(GetFileAttributesA(p) & FILE_ATTRIBUTE_DIRECTORY) &&
            ((c = strrchr(p, '/')) || (c = strrchr(p, '\\'))) && c > p) {
            *c = 0;                               /* (un fichero: su cajón) */
            continue;
        }
        return -1;
    }
}

/* "es-ES" de Windows, como en $LANG: "es_ES" */
static void como_lang(char *l, const WCHAR *w)
{
    int i;
    for (i = 0; w[i] && i < LOCALE_NAME_MAX_LENGTH - 1; i++) l[i] = w[i] == '-' ? '_' : (char)w[i];
    l[i] = 0;
}

/* el formato regional del usuario (fechas, orden de las letras); "" si no se sabe */
static const char *formato_regional(void)
{
    static char l[LOCALE_NAME_MAX_LENGTH];
    WCHAR w[LOCALE_NAME_MAX_LENGTH];
    if (!l[0] && GetUserDefaultLocaleName(w, LOCALE_NAME_MAX_LENGTH)) como_lang(l, w);
    return l;
}

/* el idioma en que el usuario tiene puesto Windows ("es_ES"), que puede no ser el de su formato regional: un Windows en
   español con las fechas de Estados Unidos. Si no se sabe, el del formato */
const char *dash_win_language(void)
{
    static char l[LOCALE_NAME_MAX_LENGTH];
    WCHAR w[512];
    ULONG n = 0, largo = 512;
    if (!l[0] && GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &n, w, &largo) && n) como_lang(l, w);
    return l[0] ? l : formato_regional();
}

/* el locale del usuario con los textos en UTF-8 (como en Linux, "es-ES.UTF-8"); los números, en "C" */
void dash_win_locale(void)
{
    char n[LOCALE_NAME_MAX_LENGTH + 8];
    const char *l = formato_regional();
    snprintf(n, sizeof n, "%s.UTF-8", l);
    if (n[2] == '_') n[2] = '-';
    if (!*l || !setlocale(LC_ALL, n)) setlocale(LC_ALL, ".UTF-8");
    setlocale(LC_NUMERIC, "C");
}

/* el orden de la fecha corta del usuario, con los códigos de strftime ("%d/%m/%Y"), como nl_langinfo(D_FMT) */
const char *dash_win_d_fmt(void)
{
    static char f[64];
    WCHAR w[80];
    int i, n = 0;
    if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SSHORTDATE, w, 80)) return "%d/%m/%Y";
    for (i = 0; w[i] && n < (int)sizeof f - 3; ) {
        WCHAR c = w[i];
        int k = 0;
        while (w[i] == c) i++, k++;
        if (c == 'd' && k <= 2) f[n++] = '%', f[n++] = 'd';
        else if (c == 'M') f[n++] = '%', f[n++] = k >= 3 ? 'b' : 'm';
        else if (c == 'y') f[n++] = '%', f[n++] = k >= 3 ? 'Y' : 'y';
        else if (c != 'd' && c != 'g' && c < 128) while (k-- && n < (int)sizeof f - 3) f[n++] = (char)c;
    }
    f[n] = 0;
    return f;
}

/* un hilo del sistema (task_start, fase E5): f(arg) con al menos esa pila; NULL si no se puede */
extern volatile int dash_plat_threaded;
void *dash_plat_thread_start(void *(*f)(void *), void *arg, unsigned long stack)
{
    dash_plat_threaded = 1;                       /* (desde ahora, la memoria con cerrojo: plat.c) */
    return CreateThread(NULL, stack, (LPTHREAD_START_ROUTINE)(void *)f, arg, 0, NULL);
}

void dash_plat_thread_join(void *t)
{
    WaitForSingleObject((HANDLE)t, INFINITE);
    CloseHandle((HANDLE)t);
}

void dash_plat_yield(void) { SwitchToThread(); }

/* un cerrojo y una espera entre hilos (los canales de Dash, T3), como los de posix.h */
void *dash_plat_lock_new(void)
{
    SRWLOCK *l = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(SRWLOCK));
    if (l) InitializeSRWLock(l);
    return l;
}
void dash_plat_lock(void *l) { AcquireSRWLockExclusive((SRWLOCK *)l); }
void dash_plat_unlock(void *l) { ReleaseSRWLockExclusive((SRWLOCK *)l); }
void dash_plat_lock_free(void *l) { HeapFree(GetProcessHeap(), 0, l); }
void *dash_plat_cond_new(void)
{
    CONDITION_VARIABLE *c = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(CONDITION_VARIABLE));
    if (c) InitializeConditionVariable(c);
    return c;
}
void dash_plat_cond_wait(void *c, void *l) { SleepConditionVariableSRW((CONDITION_VARIABLE *)c, (SRWLOCK *)l, INFINITE, 0); }
/* lo mismo, como mucho ms milisegundos */
void dash_plat_cond_wait_ms(void *c, void *l, long ms)
{
    SleepConditionVariableSRW((CONDITION_VARIABLE *)c, (SRWLOCK *)l, ms > 0 ? (DWORD)ms : 0, 0);
}
void dash_plat_cond_wake(void *c) { WakeAllConditionVariable((CONDITION_VARIABLE *)c); }
void dash_plat_cond_free(void *c) { HeapFree(GetProcessHeap(), 0, c); }
long dash_plat_cpu_cores(void)
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors > 0 ? (long)si.dwNumberOfProcessors : 1;
}

/* abre un fichero o cajón (UTF-8) con el programa que Windows tiene para él */
int dash_win_open(const char *path)
{
    WCHAR w[1024];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024)) return 0;
    return (INT_PTR)ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL) > 32;
}

/* run_program, run_start y compañía (E12c, Tachyon): una línea de órdenes de cmd.exe en otro proceso, sin ventana.
   Con out, su salida y sus errores van a un fichero temporal, cuyo nombre (UTF-8) queda en out (260 bytes). El asa
   del proceso, o NULL */
void *dash_win_spawn(const char *cmd, char *out)
{
    WCHAR wcmd[4200], wtmp[MAX_PATH], wfile[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    HANDLE f = INVALID_HANDLE_VALUE;
    int n;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    wcscpy(wcmd, L"cmd.exe /c ");
    n = (int)wcslen(wcmd);
    if (!MultiByteToWideChar(CP_UTF8, 0, cmd, -1, wcmd + n, 4200 - n)) return NULL;
    if (out) {
        if (!GetTempPathW(MAX_PATH, wtmp) || !GetTempFileNameW(wtmp, L"dsh", 0, wfile)) return NULL;
        f = CreateFileW(wfile, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_TEMPORARY, NULL);
        if (f == INVALID_HANDLE_VALUE) return NULL;
        WideCharToMultiByte(CP_UTF8, 0, wfile, -1, out, 260, NULL, NULL);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = si.hStdError = f;
    }
    if (!CreateProcessW(NULL, wcmd, NULL, NULL, out != NULL, CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP, NULL, NULL,
                        &si, &pi)) {
        if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); DeleteFileW(wfile); }
        return NULL;
    }
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

/* ¿Ha acabado? 1 y su código en rc, o 0 */
int dash_win_spawn_done(void *h, long *rc)
{
    DWORD c;
    if (WaitForSingleObject((HANDLE)h, 0) != WAIT_OBJECT_0) return 0;
    if (rc) *rc = GetExitCodeProcess((HANDLE)h, &c) ? (long)c : -1;
    return 1;
}

/* Que acabe (Ctrl-C no llega a un proceso sin consola: se termina) */
void dash_win_spawn_stop(void *h)
{
    TerminateProcess((HANDLE)h, 1);
}

void dash_win_spawn_free(void *h)
{
    CloseHandle((HANDLE)h);
}

/* la prioridad del programa, como en el Amiga (-128..127), sobre las clases de Windows; da la de antes */
int dash_win_priority(int n)
{
    DWORD old = GetPriorityClass(GetCurrentProcess());
    DWORD c = n >= 20 ? HIGH_PRIORITY_CLASS : n >= 5 ? ABOVE_NORMAL_PRIORITY_CLASS : n > -5 ? NORMAL_PRIORITY_CLASS :
              n > -20 ? BELOW_NORMAL_PRIORITY_CLASS : IDLE_PRIORITY_CLASS;
    SetPriorityClass(GetCurrentProcess(), c);
    return old == HIGH_PRIORITY_CLASS || old == REALTIME_PRIORITY_CLASS ? 20 : old == ABOVE_NORMAL_PRIORITY_CLASS ? 5 :
           old == BELOW_NORMAL_PRIORITY_CLASS ? -5 : old == IDLE_PRIORITY_CLASS ? -20 : 0;
}

/* Al salir (por exit o al volver de main): lo que el programa pidió con atexit y la salida que quede en el búfer */
void _dash_atexit_run(void);
int32_t Flush(intptr_t fh);
static void dash_posix_fin(void)
{
    _dash_atexit_run();
    Flush(1);
}
__attribute__((constructor)) static void dash_posix_inicio(void)
{
    SetConsoleOutputCP(CP_UTF8);                  /* (los textos de Dash son UTF-8) */
    setlocale(LC_CTYPE, ".UTF-8");                /* (fopen, stat... de la ucrt: los nombres en UTF-8) */
    atexit(dash_posix_fin);
}

/* Los certificados raíz en los que confía Windows (su almacén ROOT), para el TLS de Dash (E12d): OpenSSL no trae
   ninguno en Windows. Llama a add con cada uno (DER) y da cuántos hubo. Con -lcrypt32 en todos los .exe
   (tools/anfitrion.py: clang con mingw no hace caso de #pragma comment(lib)) */
#include <wincrypt.h>
int dash_win_roots(void (*add)(const unsigned char *der, long len, void *ctx), void *ctx)
{
    HCERTSTORE h = CertOpenSystemStoreW(0, L"ROOT");
    PCCERT_CONTEXT c = NULL;
    int n = 0;
    if (!h) return 0;
    while ((c = CertEnumCertificatesInStore(h, c)) != NULL) {
        add(c->pbCertEncoded, (long)c->cbCertEncoded, ctx);
        n++;
    }
    CertCloseStore(h, 0);
    return n;
}

/* ¿Da Windows por buena esta cadena de un servidor TLS para ese nombre? (E12d) La primera, la del servidor; las
   demás, las que mandó. Windows construye la cadena con su almacén y, si le falta la raíz, la baja de Windows Update
   (un Windows recién instalado trae pocas: OpenSSL solo con el almacén ROOT no verificaba menéame). 1: sí */
int dash_win_verify(const unsigned char *const *ders, const long *lens, int n, const char *host)
{
    HCERTSTORE mem = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    PCCERT_CONTEXT leaf = NULL;
    PCCERT_CHAIN_CONTEXT chain = NULL;
    CERT_CHAIN_PARA para;
    LPSTR usage[1] = { (LPSTR)szOID_PKIX_KP_SERVER_AUTH };
    int i, ok = 0;
    if (!mem || n < 1) return 0;
    for (i = 0; i < n; i++)
        CertAddEncodedCertificateToStore(mem, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, ders[i], (DWORD)lens[i],
                                         CERT_STORE_ADD_ALWAYS, i == 0 ? &leaf : NULL);
    memset(&para, 0, sizeof para);
    para.cbSize = sizeof para;
    para.RequestedUsage.dwType = USAGE_MATCH_TYPE_OR;
    para.RequestedUsage.Usage.cUsageIdentifier = 1;
    para.RequestedUsage.Usage.rgpszUsageIdentifier = usage;
    if (leaf && CertGetCertificateChain(NULL, leaf, NULL, mem, &para, 0, NULL, &chain)) {
        wchar_t whost[256];
        SSL_EXTRA_CERT_CHAIN_POLICY_PARA ex;
        CERT_CHAIN_POLICY_PARA pp;
        CERT_CHAIN_POLICY_STATUS st;
        whost[0] = 0;
        if (host) MultiByteToWideChar(CP_UTF8, 0, host, -1, whost, 256);
        memset(&ex, 0, sizeof ex);
        ex.cbSize = sizeof ex;
        ex.dwAuthType = AUTHTYPE_SERVER;
        ex.pwszServerName = whost[0] ? whost : NULL;
        memset(&pp, 0, sizeof pp);
        pp.cbSize = sizeof pp;
        pp.pvExtraPolicyPara = &ex;
        memset(&st, 0, sizeof st);
        st.cbSize = sizeof st;
        /* (el estado de la cadena, además de la política: la de wine da por buena una que no llega a una raíz) */
        ok = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &pp, &st) && st.dwError == 0 &&
             !(chain->TrustStatus.dwErrorStatus &
               (CERT_TRUST_IS_PARTIAL_CHAIN | CERT_TRUST_IS_UNTRUSTED_ROOT | CERT_TRUST_IS_NOT_SIGNATURE_VALID |
                CERT_TRUST_IS_NOT_TIME_VALID | CERT_TRUST_IS_NOT_VALID_FOR_USAGE | CERT_TRUST_IS_REVOKED |
                CERT_TRUST_IS_CYCLIC));
        CertFreeCertificateChain(chain);
    }
    if (leaf) CertFreeCertificateContext(leaf);
    CertCloseStore(mem, 0);
    return ok;
}
