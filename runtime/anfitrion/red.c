/* La red de un escritorio para net_* de Dash (Dash 3.0, E12c): los sockets del sistema (POSIX, o Winsock en
   Windows) tras una API llana, de números y textos, para que el C del programa no lleve las cabeceras del sistema
   (las de Windows chocan con los tipos del Amiga). La usa HOST_NET_RUNTIME de compiler/codegen.py. Solo IPv4,
   como bsdsocket.library: una dirección es un unsigned en el orden de la red. */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#define CERRAR closesocket
#define ERR() WSAGetLastError()
#define EN_CURSO(e) ((e) == WSAEWOULDBLOCK || (e) == WSAEINPROGRESS)
#define INTERRUMPIDO(e) ((e) == WSAEINTR)
typedef SOCKET sock_t;
#else
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#define CERRAR close
#define ERR() errno
#define EN_CURSO(e) ((e) == EINPROGRESS || (e) == EWOULDBLOCK)
#define INTERRUMPIDO(e) ((e) == EINTR)
typedef int sock_t;
#endif
#include <string.h>

/* 0 si la red está lista (Winsock arrancado; en POSIX, SIGPIPE ignorado: escribir en un socket cerrado da error,
   no acaba el programa) */
int dash_red_iniciar(void)
{
    static int hecho = 0, bien = 0;
    if (hecho) return bien ? 0 : -1;
    hecho = 1;
#ifdef _WIN32
    {
        WSADATA w;
        bien = WSAStartup(MAKEWORD(2, 2), &w) == 0;
    }
#else
    signal(SIGPIPE, SIG_IGN);
    bien = 1;
#endif
    return bien ? 0 : -1;
}

/* Un socket TCP (udp 0) o UDP (1); -1 si no hay */
long dash_red_socket(int udp)
{
    sock_t s = socket(AF_INET, udp ? SOCK_DGRAM : SOCK_STREAM, 0);
#ifdef _WIN32
    if (s == INVALID_SOCKET) return -1;
#else
    if (s < 0) return -1;
#endif
    return (long)s;
}

void dash_red_cerrar(long s)
{
    if (s >= 0) CERRAR((sock_t)s);
}

/* Sin esperar (on 1) o esperando (0) */
void dash_red_sin_espera(long s, int on)
{
#ifdef _WIN32
    u_long v = on ? 1 : 0;
    ioctlsocket((sock_t)s, FIONBIO, &v);
#else
    int v = on ? 1 : 0;
    ioctl((sock_t)s, FIONBIO, &v);
#endif
}

static void direccion(struct sockaddr_in *sa, unsigned ip, int puerto)
{
    memset(sa, 0, sizeof(*sa));
    sa->sin_family = AF_INET;
    sa->sin_port = htons((unsigned short)puerto);
    sa->sin_addr.s_addr = ip;
}

/* connect: 0 conectado, 1 en curso (sin espera), -1 rechazado */
int dash_red_conectar(long s, unsigned ip, int puerto)
{
    struct sockaddr_in sa;
    direccion(&sa, ip, puerto);
    if (connect((sock_t)s, (struct sockaddr *)&sa, sizeof(sa)) == 0) return 0;
    return EN_CURSO(ERR()) ? 1 : -1;
}

/* Espera a poder leer (o escribir) como mucho ms (-1: sin límite): 1 listo, 0 tiempo agotado, -1 error */
int dash_red_esperar(long s, int escribir, long ms)
{
#ifdef _WIN32
    fd_set set;
    struct timeval tv;
    int r;
    FD_ZERO(&set);
    FD_SET((sock_t)s, &set);
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    if (escribir) {
        fd_set ex;                  /* (un connect que falla sale en las excepciones, no en escribir) */
        FD_ZERO(&ex);
        FD_SET((sock_t)s, &ex);
        r = select(0, NULL, &set, &ex, ms < 0 ? NULL : &tv);
    } else
        r = select(0, &set, NULL, NULL, ms < 0 ? NULL : &tv);
    return r > 0 ? 1 : r == 0 ? 0 : -1;
#else
    struct pollfd p;
    int r;
    p.fd = (sock_t)s;
    p.events = escribir ? POLLOUT : POLLIN;
    p.revents = 0;
    do r = poll(&p, 1, ms < 0 ? -1 : (int)ms); while (r < 0 && INTERRUMPIDO(ERR()));
    return r > 0 ? 1 : r == 0 ? 0 : -1;
#endif
}

/* La espera del hilo de net_bg_* (uno solo): a sus conexiones y a un aviso de otro hilo. El aviso es una tubería;
   en Windows, donde select solo mira sockets, un socket UDP conectado consigo mismo. */
static sock_t aviso_lee, aviso_da;
static int aviso_hay = 0;              /* 1 abierto, -1 no se pudo */
static int aviso_dado = 0;             /* (uno pendiente basta) */

static void aviso_abrir(void)
{
    int bien = 0;
#ifdef _WIN32
    struct sockaddr_in sa;
    int l = sizeof sa;
    u_long uno = 1;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    aviso_lee = socket(AF_INET, SOCK_DGRAM, 0);
    if (aviso_lee != INVALID_SOCKET) {
        bien = bind(aviso_lee, (struct sockaddr *)&sa, sizeof sa) == 0 &&
               getsockname(aviso_lee, (struct sockaddr *)&sa, &l) == 0 &&
               connect(aviso_lee, (struct sockaddr *)&sa, sizeof sa) == 0 && ioctlsocket(aviso_lee, FIONBIO, &uno) == 0;
        if (!bien) closesocket(aviso_lee);
    }
    aviso_da = aviso_lee;
#else
    int p[2], i;
    if (pipe(p) == 0) {
        for (i = 0; i < 2; i++) {
            fcntl(p[i], F_SETFL, O_NONBLOCK);
            fcntl(p[i], F_SETFD, FD_CLOEXEC);
        }
        aviso_lee = p[0];
        aviso_da = p[1];
        bien = 1;
    }
#endif
    __atomic_store_n(&aviso_hay, bien ? 1 : -1, __ATOMIC_SEQ_CST);
}

/* Despierta a dash_red_vigilar (o a la siguiente, si ahora no espera). Lo que tenga que ver, puesto antes */
void dash_red_avisar(void)
{
    char c = 0;
    if (__atomic_load_n(&aviso_hay, __ATOMIC_SEQ_CST) != 1 || __atomic_exchange_n(&aviso_dado, 1, __ATOMIC_SEQ_CST)) return;
#ifdef _WIN32
    send(aviso_da, &c, 1, 0);
#else
    { ssize_t r = write(aviso_da, &c, 1); (void)r; }
#endif
}

/* Espera, como mucho ms, a que se pueda leer de alguno de los n sockets (escribir en él, si escribir[i]) o a
   dash_red_avisar. Sin aviso (no se pudo abrir), 2 ms como mucho: lo que ponga otro hilo no la despierta */
void dash_red_vigilar(const long *s, const char *escribir, int n, long ms)
{
    int i, hay, toca = 0;
    if (!aviso_hay) aviso_abrir();
    hay = aviso_hay == 1;
    if (!hay && ms > 2) ms = 2;
#ifdef _WIN32
    {
        fd_set lee, da, ex;
        struct timeval tv;
        FD_ZERO(&lee);
        FD_ZERO(&da);
        FD_ZERO(&ex);
        if (hay) FD_SET(aviso_lee, &lee);
        for (i = 0; i < n && i < FD_SETSIZE - 1; i++) {
            if (!escribir[i]) { FD_SET((sock_t)s[i], &lee); continue; }
            FD_SET((sock_t)s[i], &da);
            FD_SET((sock_t)s[i], &ex);      /* (un connect que falla sale en las excepciones) */
        }
        tv.tv_sec = ms / 1000;
        tv.tv_usec = (ms % 1000) * 1000;
        if (!hay && !n) Sleep((DWORD)ms);   /* (select sin ninguno es un error) */
        else if (select(0, &lee, &da, &ex, &tv) > 0) toca = hay && FD_ISSET(aviso_lee, &lee);
    }
#else
    {
        struct pollfd p[65];
        if (n > 64) n = 64;
        for (i = 0; i < n; i++) {
            p[i].fd = (sock_t)s[i];
            p[i].events = escribir[i] ? POLLOUT : POLLIN;
            p[i].revents = 0;
        }
        p[n].fd = hay ? aviso_lee : -1;
        p[n].events = POLLIN;
        p[n].revents = 0;
        if (poll(p, n + 1, (int)ms) > 0) toca = p[n].revents != 0;
    }
#endif
    if (toca) {
        char b[16];
#ifdef _WIN32
        while (recv(aviso_lee, b, sizeof b, 0) > 0) ;
#else
        while (read(aviso_lee, b, sizeof b) > 0) ;
#endif
        __atomic_store_n(&aviso_dado, 0, __ATOMIC_SEQ_CST);   /* (quien llama mira todo después) */
    }
}

/* El error pendiente de un socket (SO_ERROR): 0 si no hay */
int dash_red_error_pendiente(long s)
{
    int e = 0;
#ifdef _WIN32
    int n = sizeof(e);
    if (getsockopt((sock_t)s, SOL_SOCKET, SO_ERROR, (char *)&e, &n) < 0) return -1;
#else
    socklen_t n = sizeof(e);
    if (getsockopt((sock_t)s, SOL_SOCKET, SO_ERROR, &e, &n) < 0) return -1;
#endif
    return e;
}

long dash_red_enviar(long s, const void *datos, long n)
{
    return (long)send((sock_t)s, (const char *)datos, (int)n, 0);
}

long dash_red_recibir(long s, void *buf, long max)
{
    long n;
    do n = (long)recv((sock_t)s, (char *)buf, (int)max, 0); while (n < 0 && INTERRUMPIDO(ERR()));
    return n;
}

/* Lo ata al puerto (0: uno libre) en todas las direcciones, con REUSEADDR (y BROADCAST si es UDP); 0 o -1 */
int dash_red_atar(long s, int puerto, int udp)
{
    struct sockaddr_in sa;
    int on = 1;
#ifndef _WIN32                      /* (en Windows, REUSEADDR deja que otro robe el puerto: no) */
    setsockopt((sock_t)s, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof(on));
#endif
    if (udp) setsockopt((sock_t)s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof(on));
    direccion(&sa, htonl(INADDR_ANY), puerto);
    return bind((sock_t)s, (struct sockaddr *)&sa, sizeof(sa)) == 0 ? 0 : -1;
}

int dash_red_escuchar(long s)
{
    return listen((sock_t)s, 5) == 0 ? 0 : -1;
}

long dash_red_aceptar(long s)
{
    sock_t c = accept((sock_t)s, NULL, NULL);
#ifdef _WIN32
    if (c == INVALID_SOCKET) return -1;
#else
    if (c < 0) return -1;
#endif
    return (long)c;
}

/* La dirección del otro lado (otro 1) o la propia (0) y su puerto; -1 si no la hay */
int dash_red_extremo(long s, int otro, unsigned *ip, int *puerto)
{
    struct sockaddr_in sa;
#ifdef _WIN32
    int n = sizeof(sa);
#else
    socklen_t n = sizeof(sa);
#endif
    if ((otro ? getpeername((sock_t)s, (struct sockaddr *)&sa, &n) : getsockname((sock_t)s, (struct sockaddr *)&sa, &n)) < 0)
        return -1;
    if (ip) *ip = sa.sin_addr.s_addr;
    if (puerto) *puerto = ntohs(sa.sin_port);
    return 0;
}

long dash_red_enviar_a(long s, unsigned ip, int puerto, const void *datos, long n)
{
    struct sockaddr_in sa;
    direccion(&sa, ip, puerto);
    return (long)sendto((sock_t)s, (const char *)datos, (int)n, 0, (struct sockaddr *)&sa, sizeof(sa));
}

long dash_red_recibir_de(long s, void *buf, long max, unsigned *ip, int *puerto)
{
    struct sockaddr_in sa;
#ifdef _WIN32
    int n = sizeof(sa);
#else
    socklen_t n = sizeof(sa);
#endif
    long r = (long)recvfrom((sock_t)s, (char *)buf, (int)max, 0, (struct sockaddr *)&sa, &n);
    if (r >= 0) {
        if (ip) *ip = sa.sin_addr.s_addr;
        if (puerto) *puerto = ntohs(sa.sin_port);
    }
    return r;
}

/* "a.b.c.d" a su dirección; 0xFFFFFFFF si no es una */
unsigned dash_red_numero(const char *texto)
{
    struct in_addr a;
    if (!texto || inet_pton(AF_INET, texto, &a) != 1) return 0xFFFFFFFFu;
    return a.s_addr;
}

/* Un nombre (o una dirección escrita) a su dirección IPv4: 0 bien, -1 no se encuentra. Espera al servidor de
   nombres: los net_connect_start lo llaman desde un hilo */
int dash_red_buscar(const char *nombre, unsigned *ip)
{
    struct addrinfo pista, *res = NULL;
    unsigned n = dash_red_numero(nombre);
    if (n != 0xFFFFFFFFu) { *ip = n; return 0; }
    memset(&pista, 0, sizeof(pista));
    pista.ai_family = AF_INET;
    pista.ai_socktype = SOCK_STREAM;
    if (!nombre || getaddrinfo(nombre, NULL, &pista, &res) != 0 || !res) return -1;
    *ip = ((struct sockaddr_in *)res->ai_addr)->sin_addr.s_addr;
    freeaddrinfo(res);
    return 0;
}

/* La dirección como texto "a.b.c.d" en out (16 bytes) */
void dash_red_texto(unsigned ip, char *out)
{
    unsigned char *b = (unsigned char *)&ip;
    int i, k = 0;
    for (i = 0; i < 4; i++) {
        int v = b[i];
        if (v >= 100) out[k++] = (char)('0' + v / 100);
        if (v >= 10) out[k++] = (char)('0' + v / 10 % 10);
        out[k++] = (char)('0' + v % 10);
        if (i < 3) out[k++] = '.';
    }
    out[k] = 0;
}

unsigned dash_red_difusion(void)
{
    return htonl(INADDR_BROADCAST);
}
