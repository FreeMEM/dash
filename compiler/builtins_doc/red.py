"""Red (NET_FUNCTIONS), TLS (TLS_FUNCTIONS) y red en una tarea aparte (NETBG_FUNCTIONS)."""

GROUPS = {
    "NET_FUNCTIONS": {
        "es": """\
TCP y UDP con la `bsdsocket.library` de la pila TCP/IP que tenga el Amiga (Roadshow, AmiTCP, Miami, o la del
emulador). Si no hay pila en marcha, las llamadas fallan y `net_error` lo dice; `net_stack_running` lo mira sin
cargar nada.

**Un cliente:** `s = net_connect(host, puerto, espera_ms)` da un socket (-1 si falla), `net_send` envía,
`net_recv` recibe y `net_close` cierra. Los tiempos de espera van en milisegundos; -1 es esperar lo que haga falta.
`net_recv` devuelve `""` si no llegó nada a tiempo y `nil` cuando el otro lado cierra.

**Sin bloquear la ventana:** `net_connect_start` y `net_connect_poll` conectan poco a poco; `net_signal` con
`mui_wait_event_signals` despierta al programa cuando hay datos. Para varias descargas a la vez mientras el
programa hace otra cosa, el grupo "Red en una tarea aparte".

**Un servidor:** `net_listen(puerto)` y `net_accept`. **UDP:** `net_udp_open`, `net_udp_send`, `net_udp_recv`.

**HTTPS** y otros protocolos cifrados: el socket conectado pasa a TLS con `tls_connect` (grupo TLS).
""",
        "en": """\
TCP and UDP with the `bsdsocket.library` of whatever TCP/IP stack the Amiga has (Roadshow, AmiTCP, Miami, or the
emulator's). If no stack is running, calls fail and `net_error` says so; `net_stack_running` checks without loading
anything.

**A client:** `s = net_connect(host, port, wait_ms)` gives a socket (-1 on failure), `net_send` sends, `net_recv`
receives and `net_close` closes. Waits are in milliseconds; -1 means wait as long as needed. `net_recv` returns
`""` if nothing arrived in time and `nil` when the other side closes.

**Without blocking the window:** `net_connect_start` and `net_connect_poll` connect bit by bit; `net_signal` with
`mui_wait_event_signals` wakes the program when data arrives. For several downloads at once while the program does
something else, the "Network in a task of its own" group.

**A server:** `net_listen(port)` and `net_accept`. **UDP:** `net_udp_open`, `net_udp_send`, `net_udp_recv`.

**HTTPS** and other encrypted protocols: the connected socket switches to TLS with `tls_connect` (TLS group).
""",
        "example": "tests/test_doc_red.dash",
    },
    "TLS_FUNCTIONS": {
        "es": """\
Conexiones cifradas (TLS, lo de HTTPS) con AmiSSL, que tiene que estar instalado. Se conecta el socket con
`net_connect` y después `tls_connect(socket, host)` negocia la TLS comprobando el certificado del servidor. Desde
ahí se envía y recibe con `tls_send` y `tls_recv`, y al acabar `tls_close` y `net_close`.

**Un certificado que no se puede comprobar** (autofirmado, de un emisor desconocido, caducado...) hace fallar la
conexión, como debe. Para aceptarlo después de avisar al usuario, como hacen los navegadores: `tls_last_cert(host)`
da sus datos para enseñarlos, y si el usuario lo acepta, `tls_trust(tls_last_fingerprint(host))`. Desde ahí se acepta
ese certificado, y solo ese, también por `net_bg_open_tls`. Dura lo que dure el programa: para recordarlo, el programa
guarda la huella en sus ajustes y llama a `tls_trust` al arrancar.

**En un Amiga lento.** En un 68020 comprobar la cadena de certificados de un servidor puede llevar 15 s (las firmas
ECDSA), y servidores como api.github.com cuelgan si la negociación tarda más de 10 s. Por eso la cadena se comprueba
al acabar la negociación, y lo que se comprobó se apunta en `ENV:Dash/tls_verificados` (y en `ENVARC:`) durante 30
días: el certificado de cada servidor para su nombre y las CA intermedias. La siguiente conexión, de este programa o de
otro, no repite esa cuenta. Un 68000-68030 pide además certificados RSA, que se comprueban hasta 5 veces más deprisa;
con un servidor que solo tiene ECDSA, negocia otra vez y lo apunta. Borrar el fichero obliga a comprobarlo todo de
nuevo; quien puede escribir en él puede hacer pasar un certificado por bueno, como quien puede escribir en
`AmiSSL:Certs`.

Las sesiones TLS también se comparten: cada una que se guarda va a `ENV:Dash/tls_sesiones`, y un programa la retoma
en su primera conexión al mismo servidor, sin repetir la comprobación de su certificado (en un 68020, de 4 a 5 s menos
por conexión). Solo en `ENV:`, en memoria, hasta que se apaga el Amiga: una sesión es un secreto. No todos los
servidores reanudan (GitHub no).

En un 68020 o 68030 Dash hace sus propias cuentas de curvas elípticas, más rápidas que las de AmiSSL en esos
procesadores: el intercambio de claves X25519 (1 s en vez de 2,3 s) y la comprobación de firmas ECDSA de P-256 (1,8 s
en vez de 6,7 s) y P-384 (4,2 s en vez de 9,6 s). Ofrece además ChaCha20 y AES-128 en vez de AES-256, que en un 68k
cuesta más: los datos llegan un 26 % antes. Con hangar.freemem.space, una conexión pasa de 17,5 s a 13,4 s con su
certificado ECDSA y de 12,7 s a 11,2 s con el RSA. Si un servidor no acepta ChaCha20 ni AES-128, se negocia otra vez
con todo. Para volver a las cuentas de AmiSSL: `ENV:Dash/tls_rapido` con "0".
""",
        "en": """\
Encrypted connections (TLS, what HTTPS uses) with AmiSSL, which must be installed. Connect the socket with
`net_connect` and then `tls_connect(socket, host)` negotiates TLS checking the server's certificate. From then on,
send and receive with `tls_send` and `tls_recv`, and at the end `tls_close` and `net_close`.

**A certificate that cannot be verified** (self-signed, from an unknown issuer, expired...) makes the connection fail,
as it should. To accept it after warning the user, as browsers do: `tls_last_cert(host)` gives its details to show,
and if the user accepts it, `tls_trust(tls_last_fingerprint(host))`. From then on that certificate, and only that one,
is accepted, also through `net_bg_open_tls`. It lasts while the program runs: to remember it, the program keeps the
fingerprint in its settings and calls `tls_trust` at start.

**On a slow Amiga.** On a 68020 checking a server's certificate chain can take 15 s (ECDSA signatures), and servers
such as api.github.com hang up if the handshake takes more than 10 s. So the chain is checked once the handshake is
done, and what verified is written down in `ENV:Dash/tls_verificados` (and in `ENVARC:`) for 30 days: each server's
certificate for its name and the intermediate CAs. The next connection, from this program or another one, does not
repeat that work. A 68000-68030 also asks for RSA certificates, which verify up to 5 times faster; with a server that
only has ECDSA, it negotiates again and writes that down. Deleting the file makes everything be checked again; whoever
can write to it can make a certificate pass as good, like whoever can write to `AmiSSL:Certs`.

TLS sessions are shared too: each one kept goes to `ENV:Dash/tls_sesiones`, and a program resumes it on its first
connection to the same server, without checking its certificate again (on a 68020, 4 to 5 s less per connection).
Only in `ENV:`, in memory, until the Amiga is switched off: a session is a secret. Not every server resumes (GitHub
does not).

On a 68020 or 68030 Dash does its own elliptic curve arithmetic, faster than AmiSSL's on those CPUs: the X25519 key
exchange (1 s instead of 2.3 s) and checking ECDSA signatures of P-256 (1.8 s instead of 6.7 s) and P-384 (4.2 s
instead of 9.6 s). It also offers ChaCha20 and AES-128 instead of AES-256, which costs more on a 68k: data arrive 26 %
sooner. With hangar.freemem.space, a connection goes from 17.5 s to 13.4 s with its ECDSA certificate and from 12.7 s
to 11.2 s with the RSA one. If a server takes neither ChaCha20 nor AES-128, the handshake starts again with
everything. To go back to AmiSSL's arithmetic: `ENV:Dash/tls_rapido` set to "0".
""",
    },
    "NETBG_FUNCTIONS": {
        "es": """\
Conexiones que abre y atiende una tarea propia de Dash, mientras el programa dibuja o espera al usuario: hasta 48 a
la vez, con o sin TLS. El programa pide la conexión (`net_bg_open`), deja lo que quiere enviar (`net_bg_send`) y
recoge lo que llega cuando quiere (`net_bg_recv`), sin esperar nunca. `task_signal` despierta al programa cuando
llega algo. Así carga Tachyon las imágenes de una página.
""",
        "en": """\
Connections opened and served by a task of Dash's own, while the program draws or waits for the user: up to 48 at
once, with or without TLS. The program asks for the connection (`net_bg_open`), leaves what it wants to send
(`net_bg_send`) and picks up what arrives whenever it likes (`net_bg_recv`), never waiting. `task_signal` wakes the
program when something arrives. That is how Tachyon loads a page's pictures.
""",
    },
}


def _f(es, en, see=()):
    return {"es": es, "en": en, "see": list(see)}


_S_ES = "- `sock`: el socket.\n"
_S_EN = "- `sock`: the socket.\n"
_T_ES = "- `tls`: la conexión TLS.\n"
_T_EN = "- `tls`: the TLS connection.\n"
_C_ES = "- `c`: el número de la conexión.\n"
_C_EN = "- `c`: the connection's number.\n"

FUNCS = {
    "net_connect": _f("""\
- `host`: el nombre (`"aminet.net"`) o la dirección (`"192.168.1.10"`).
- `port`: el puerto: 80 web, 443 HTTPS, 21 FTP...
- `timeout_ms`: cuánto esperar como mucho.

Conecta por TCP y espera a que acabe. Devuelve el socket, o -1 si falló: `net_error` dice por qué.
""", """\
- `host`: the name (`"aminet.net"`) or the address (`"192.168.1.10"`).
- `port`: the port: 80 web, 443 HTTPS, 21 FTP...
- `timeout_ms`: the longest to wait.

Connects over TCP and waits until done. Returns the socket, or -1 on failure: `net_error` says why.
""", ["net_send", "net_recv", "net_close", "net_connect_start"]),
    "net_connect_start": _f("""\
- `host`, `port`, `timeout_ms`: como en `net_connect`.

Empieza a conectar sin esperar; el nombre se busca en otro proceso. Devuelve el socket, o -1. Después,
`net_connect_poll` hasta que dé 1.
""", """\
- `host`, `port`, `timeout_ms`: as in `net_connect`.

Starts connecting without waiting; the name is looked up in another process. Returns the socket, or -1. Then
`net_connect_poll` until it gives 1.
""", ["net_connect_poll", "net_connect_stage"]),
    "net_connect_poll": _f(_S_ES + """\
Sigue con la conexión sin esperar. Devuelve 1 si ya está, 0 si aún no y -1 si falló (el socket se cierra solo;
`net_error` dice por qué).
""", _S_EN + """\
Carries on with the connection without waiting. Returns 1 when done, 0 if not yet and -1 on failure (the socket
closes itself; `net_error` says why).
""", ["net_connect_start"]),
    "net_connect_stage": _f(_S_ES + "\nDevuelve en qué está `net_connect_start`: 0 buscando el nombre, 1 conectando, 2 hecho. Para enseñarlo en la ventana.\n",
                            _S_EN + "\nReturns what `net_connect_start` is doing: 0 looking up the name, 1 connecting, 2 done. To show it in the window.\n",
                            ["net_connect_poll"]),
    "net_send": _f(_S_ES + "- `text`: lo que se envía, tal cual (los protocolos de texto suelen querer `\"\\r\\n\"` al final).\n\nEnvía todo el texto. Devuelve los bytes enviados, o -1.\n",
                   _S_EN + "- `text`: what to send, as it is (text protocols usually want `\"\\r\\n\"` at the end).\n\nSends the whole text. Returns the bytes sent, or -1.\n",
                   ["net_recv", "net_send_buffer"]),
    "net_send_buffer": _f(_S_ES + "- `buffer`: los bytes.\n- `length`: cuántos.\n\nPara datos binarios. Devuelve los bytes enviados, o -1.\n",
                          _S_EN + "- `buffer`: the bytes.\n- `length`: how many.\n\nFor binary data. Returns the bytes sent, or -1.\n",
                          ["net_send"]),
    "net_recv": _f(_S_ES + """\
- `max`: cuántos bytes como mucho.
- `timeout_ms`: cuánto esperar; -1 lo que haga falta.

Devuelve lo que haya llegado, hasta `max` bytes, como texto: puede ser solo parte de lo que mandó el otro lado.
`""` si no llegó nada a tiempo, `nil` si la conexión se cerró.
""", _S_EN + """\
- `max`: how many bytes at most.
- `timeout_ms`: how long to wait; -1 as long as needed.

Returns what has arrived, up to `max` bytes, as a text: it may be only part of what the other side sent. `""` if
nothing arrived in time, `nil` if the connection closed.
""", ["net_recv_buffer", "net_wait"]),
    "net_recv_buffer": _f(_S_ES + """\
- `buffer`: dónde.
- `max`: cuántos bytes como mucho.
- `timeout_ms`: cuánto esperar.

Como `net_recv`, para datos binarios. Devuelve cuántos bytes llegaron, 0 si se acabó el tiempo, -1 si se cerró.
""", _S_EN + """\
- `buffer`: where.
- `max`: how many bytes at most.
- `timeout_ms`: how long to wait.

Like `net_recv`, for binary data. Returns how many bytes arrived, 0 on timeout, -1 if it closed.
""", ["net_recv"]),
    "net_wait": _f(_S_ES + "- `timeout_ms`: cuánto esperar.\n\nEspera a que haya algo que leer. Devuelve 1 si lo hay, 0 si se acabó el tiempo, -1 si hubo un error.\n",
                   _S_EN + "- `timeout_ms`: how long to wait.\n\nWaits until there is something to read. Returns 1 if there is, 0 on timeout, -1 on an error.\n",
                   ["net_recv"]),
    "net_close": _f(_S_ES + "\nCierra la conexión o el servidor. Los que queden abiertos se cierran al acabar.\n",
                    _S_EN + "\nCloses the connection or the server. Any left open close at the end.\n", ["net_connect"]),
    "net_resolve": _f("- `host`: el nombre.\n\nDevuelve su dirección IPv4 (`\"a.b.c.d\"`), o `nil` si no se encuentra.\n",
                      "- `host`: the name.\n\nReturns its IPv4 address (`\"a.b.c.d\"`), or `nil` if not found.\n", ["net_connect"]),
    "net_error": _f("Devuelve qué falló en la última llamada `net_*` o `tls_*`, en palabras: `\"conexión rechazada\"`.\n",
                    "Returns what went wrong in the last `net_*` or `tls_*` call, in words: `\"conexión rechazada\"`.\n",
                    ["net_connect"]),
    "net_listen": _f("""\
- `port`: el puerto; 0 = uno libre cualquiera (`net_port` dice cuál).

Abre un servidor TCP. Devuelve el socket que escucha, o -1. Las conexiones se recogen con `net_accept`.
""", """\
- `port`: the port; 0 = any free one (`net_port` says which).

Opens a TCP server. Returns the listening socket, or -1. Connections are picked up with `net_accept`.
""", ["net_accept", "net_port"]),
    "net_accept": _f("""\
- `sock`: el socket de `net_listen`.
- `timeout_ms`: cuánto esperar; -1 lo que haga falta, 0 solo mirar.

Devuelve el socket de la siguiente conexión, para `net_send` y `net_recv`, o -1 si no llegó ninguna.
""", """\
- `sock`: the `net_listen` socket.
- `timeout_ms`: how long to wait; -1 as long as needed, 0 just look.

Returns the socket of the next connection, for `net_send` and `net_recv`, or -1 if none arrived.
""", ["net_listen", "net_peer"]),
    "net_peer": _f(_S_ES + "\nDevuelve la dirección del otro lado de la conexión, o `nil`.\n",
                   _S_EN + "\nReturns the address of the other end of the connection, or `nil`.\n", ["net_accept"]),
    "net_port": _f(_S_ES + "\nDevuelve su puerto local; el que tocó con `net_listen(0)` o `net_udp_open(0)`. -1 si no hay.\n",
                   _S_EN + "\nReturns its local port; the one picked by `net_listen(0)` or `net_udp_open(0)`. -1 if none.\n",
                   ["net_listen"]),
    "net_udp_open": _f("""\
- `port`: el puerto donde recibe; 0 = uno libre.

Abre un socket UDP, que puede enviar a toda la red local. Devuelve el socket, o -1. Se cierra con `net_close`.
""", """\
- `port`: the port it receives on; 0 = a free one.

Opens a UDP socket, which may broadcast to the local network. Returns the socket, or -1. It closes with
`net_close`.
""", ["net_udp_send", "net_udp_recv"]),
    "net_udp_send": _f(_S_ES + """\
- `host`, `port`: el destino; `"255.255.255.255"` es toda la red local.
- `text`: el datagrama.

Lo envía. Devuelve los bytes enviados, o -1. UDP no avisa si se pierde.
""", _S_EN + """\
- `host`, `port`: the destination; `"255.255.255.255"` is the whole local network.
- `text`: the datagram.

Sends it. Returns the bytes sent, or -1. UDP does not tell if it gets lost.
""", ["net_udp_recv"]),
    "net_udp_send_buffer": _f(_S_ES + "- `host`, `port`: el destino.\n- `buffer`, `length`: los bytes.\n\nComo `net_udp_send`, con datos binarios.\n",
                              _S_EN + "- `host`, `port`: the destination.\n- `buffer`, `length`: the bytes.\n\nLike `net_udp_send`, with binary data.\n",
                              ["net_udp_send"]),
    "net_udp_recv": _f(_S_ES + """\
- `max`: cuántos bytes como mucho.
- `timeout_ms`: cuánto esperar.

Devuelve el siguiente datagrama como texto, `""` si no llegó ninguno a tiempo o `nil` si hubo un error.
`net_udp_from` y `net_udp_from_port` dicen quién lo envió.
""", _S_EN + """\
- `max`: how many bytes at most.
- `timeout_ms`: how long to wait.

Returns the next datagram as a text, `""` if none arrived in time or `nil` on an error. `net_udp_from` and
`net_udp_from_port` say who sent it.
""", ["net_udp_from"]),
    "net_udp_recv_buffer": _f(_S_ES + "- `buffer`, `max`, `timeout_ms`: dónde, cuánto y cuánto esperar.\n\nDevuelve el largo del datagrama, 0 si no llegó a tiempo, -1 si hubo un error.\n",
                              _S_EN + "- `buffer`, `max`, `timeout_ms`: where, how much and how long to wait.\n\nReturns the datagram's length, 0 if none arrived in time, -1 on an error.\n",
                              ["net_udp_recv"]),
    "net_udp_from": _f("Devuelve la dirección de quien envió el último datagrama recibido.\n",
                       "Returns the address of whoever sent the last datagram received.\n", ["net_udp_from_port"]),
    "net_udp_from_port": _f("Devuelve el puerto de quien envió el último datagrama, para contestarle.\n",
                            "Returns the port of whoever sent the last datagram, to reply to them.\n", ["net_udp_from"]),
    "net_stack_running": _f("""\
Devuelve `true` si hay una pila TCP/IP en marcha, sin cargar nada para saberlo. Para avisar al usuario antes de
intentar conectar.
""", """\
Returns `true` if a TCP/IP stack is running, without loading anything to find out. To warn the user before trying
to connect.
""", ["net_connect"]),
    "net_release": _f("""\
Suelta la red ya: cierra los sockets, las conexiones TLS y la `bsdsocket.library`. La siguiente llamada `net_*` la
vuelve a abrir. Para que el usuario pueda parar la pila sin cerrar el programa.
""", """\
Lets go of the network now: closes the sockets, the TLS connections and `bsdsocket.library`. The next `net_*` call
opens it again. So the user can stop the stack without quitting the program.
""", []),
    "net_signal": _f("""\
Devuelve la señal que dan los sockets con cada novedad (conectado, datos, cerrado), para
`mui_wait_event_signals(net_signal())`. 0 si la pila no lo permite. Se llama antes de cada espera.
""", """\
Returns the signal sockets give on every change (connected, data, closed), for
`mui_wait_event_signals(net_signal())`. 0 if the stack cannot. Call it before each wait.
""", ["mui_wait_event_signals"]),
    # ------------------------------------------------------------ TLS
    "tls_connect": _f("""\
- `sock`: un socket ya conectado con `net_connect`.
- `host`: el nombre del servidor, para comprobar su certificado.

Negocia la TLS y espera. Devuelve la conexión TLS, o -1 si falló (sin AmiSSL, certificado que no vale...):
`net_error` dice por qué.
""", """\
- `sock`: a socket already connected with `net_connect`.
- `host`: the server's name, to check its certificate.

Negotiates TLS and waits. Returns the TLS connection, or -1 on failure (no AmiSSL, a certificate that is not
valid...): `net_error` says why.
""", ["tls_send", "tls_recv", "tls_close", "tls_connect_start"]),
    "tls_connect_start": _f("""\
- `sock`, `host`: como en `tls_connect`.
- `timeout_ms`: cuánto puede durar el saludo.

Empieza la TLS sin esperar. Devuelve la conexión, o -1. Después, `tls_connect_poll` hasta que dé 1.
""", """\
- `sock`, `host`: as in `tls_connect`.
- `timeout_ms`: how long the handshake may take.

Starts TLS without waiting. Returns the connection, or -1. Then `tls_connect_poll` until it gives 1.
""", ["tls_connect_poll"]),
    "tls_connect_poll": _f(_T_ES + "\nSigue con el saludo. Devuelve 1 si ya está (certificado comprobado), 0 si aún no, -1 si falló.\n",
                           _T_EN + "\nCarries on with the handshake. Returns 1 when done (certificate checked), 0 if not yet, -1 on failure.\n",
                           ["tls_connect_start"]),
    "tls_send": _f(_T_ES + "- `text`: lo que se envía.\n\nDevuelve los bytes enviados, o -1.\n",
                   _T_EN + "- `text`: what to send.\n\nReturns the bytes sent, or -1.\n", ["tls_recv"]),
    "tls_send_buffer": _f(_T_ES + "- `buffer`, `length`: los bytes.\n\nDevuelve los bytes enviados, o -1.\n",
                          _T_EN + "- `buffer`, `length`: the bytes.\n\nReturns the bytes sent, or -1.\n", ["tls_send"]),
    "tls_recv": _f(_T_ES + "- `max`, `timeout_ms`: como en `net_recv`.\n\nDevuelve lo que llegó como texto, `\"\"` si nada a tiempo, `nil` al cerrarse.\n",
                   _T_EN + "- `max`, `timeout_ms`: as in `net_recv`.\n\nReturns what arrived as a text, `\"\"` if nothing in time, `nil` once closed.\n",
                   ["net_recv"]),
    "tls_recv_buffer": _f(_T_ES + "- `buffer`, `max`, `timeout_ms`: como en `net_recv_buffer`.\n",
                          _T_EN + "- `buffer`, `max`, `timeout_ms`: as in `net_recv_buffer`.\n", ["net_recv_buffer"]),
    "tls_close": _f(_T_ES + "\nAcaba la TLS. El socket sigue abierto: después, `net_close`.\n",
                    _T_EN + "\nEnds TLS. The socket stays open: afterwards, `net_close`.\n", ["net_close"]),
    "tls_resumed": _f(_T_ES + "\nDevuelve `true` si retomó una sesión anterior con el mismo servidor, sin volver a intercambiar claves (más rápido).\n",
                      _T_EN + "\nReturns `true` if it resumed an earlier session with the same server, without exchanging keys again (faster).\n",
                      []),
    "tls_last_cert": _f("""\
- `host`: el servidor, como se le dio a `tls_connect` o `net_bg_open_tls`; `""`: el último que falló, sea cual sea.

Devuelve el último certificado de ese servidor que no se pudo comprobar, en líneas para enseñar al usuario, o `""`
si no hay ninguno:

```
Servidor: 192.168.1.10
Para: nas.local (Mi NAS)
Emitido por: nas.local (Mi NAS)
Desde: 2026-01-01 00:00 UTC
Hasta: 2036-01-01 00:00 UTC
Huella SHA-256: 92:86:4C:...:BB:77
Motivo: self-signed certificate
```

Se guarda al fallar la conexión: se puede leer después de liberarla. Guarda los de los 4 últimos servidores.
""", """\
- `host`: the server, as given to `tls_connect` or `net_bg_open_tls`; `""`: the last one that failed, whichever.

Returns the last certificate of that server that could not be verified, in lines to show the user, or `""` if there
is none:

```
Servidor: 192.168.1.10
Para: nas.local (My NAS)
Emitido por: nas.local (My NAS)
Desde: 2026-01-01 00:00 UTC
Hasta: 2036-01-01 00:00 UTC
Huella SHA-256: 92:86:4C:...:BB:77
Motivo: self-signed certificate
```

(Server, subject, issuer, valid from, valid until, SHA-256 fingerprint and reason.) It is kept when the connection
fails: it can be read after the connection is freed. The ones of the last 4 servers are kept.
""", ["tls_last_fingerprint", "tls_trust", "net_error"]),
    "tls_last_fingerprint": _f("""\
- `host`: como en `tls_last_cert`.

Devuelve la huella SHA-256 de `tls_last_cert(host)`, en hexadecimal con dos puntos (`"92:86:4C:..."`, como la
enseñan los navegadores), o `""`.
""", """\
- `host`: as in `tls_last_cert`.

Returns the SHA-256 fingerprint of `tls_last_cert(host)`, in hexadecimal with colons (`"92:86:4C:..."`, as browsers
show it), or `""`.
""", ["tls_trust"]),
    "tls_trust": _f("""\
- `fingerprint`: la huella SHA-256 del certificado del servidor: 64 cifras hexadecimales, en mayúsculas o
  minúsculas, con dos puntos o sin ellos.

Desde ahora, mientras dure el programa, acepta ese certificado aunque no se pueda comprobar, en todas las conexiones
(`tls_connect`, `tls_connect_start`, `net_bg_open_tls`). Los demás certificados se comprueban como siempre. Devuelve
`false` si no es una huella o si ya hay 64 aceptadas.

```dash
if tls_connect(s, host) < 0 and tls_last_cert(host) != ""
    # enseñar tls_last_cert(host) al usuario y, si lo acepta:
    tls_trust(tls_last_fingerprint(host))
end
```

Con `tls_trust` la excepción vale para cualquier servidor que presente ese certificado; para la de un usuario que
acepta un aviso, mejor `tls_trust_host`, que la deja solo para el servidor del aviso.
""", """\
- `fingerprint`: the SHA-256 fingerprint of the server's certificate: 64 hexadecimal digits, upper or lower case,
  with colons or without.

From now on, while the program runs, accept that certificate although it cannot be verified, in every connection
(`tls_connect`, `tls_connect_start`, `net_bg_open_tls`). Other certificates are checked as always. Returns `false`
if it is not a fingerprint or 64 are accepted already.

```dash
if tls_connect(s, host) < 0 and tls_last_cert(host) != ""
    # show tls_last_cert(host) to the user and, if they accept it:
    tls_trust(tls_last_fingerprint(host))
end
```

With `tls_trust` the exception holds for any server that shows that certificate; for a user who accepts a warning,
better `tls_trust_host`, which keeps it for the server of the warning.
""", ["tls_trust_host", "tls_last_cert", "tls_untrust"]),
    "tls_trust_host": _f("""\
- `fingerprint`: como en `tls_trust`.
- `host`: el servidor, como se le dio a `tls_connect` (`net_bg_open_tls`...): un nombre o una IP.

Como `tls_trust`, pero la excepción vale solo en las conexiones a ese servidor. El mismo certificado con otro nombre
se comprueba como siempre, también su nombre: el certificado de fábrica de un router o de un NAS (la misma clave en
todos) no vale para cualquier web. Devuelve `false` si no es una huella, si `host` está vacío o si ya hay 64
aceptadas.

```dash
if tls_connect(s, host) < 0 and tls_last_cert(host) != ""
    # enseñar tls_last_cert(host) al usuario y, si lo acepta:
    tls_trust_host(tls_last_fingerprint(host), host)
end
```
""", """\
- `fingerprint`: as in `tls_trust`.
- `host`: the server, as given to `tls_connect` (`net_bg_open_tls`...): a name or an IP.

As `tls_trust`, but the exception holds only on the connections to that server. The same certificate on another name
is checked as always, also its name: a router's or a NAS's factory certificate (the same key in all of them) does not
stand for any web. Returns `false` if it is not a fingerprint, `host` is empty or 64 are accepted already.

```dash
if tls_connect(s, host) < 0 and tls_last_cert(host) != ""
    # show tls_last_cert(host) to the user and, if they accept it:
    tls_trust_host(tls_last_fingerprint(host), host)
end
```
""", ["tls_trust", "tls_untrust"]),
    "tls_untrust": _f("- `fingerprint`: como en `tls_trust`.\n\nDeja de aceptar ese certificado, para todos los servidores. Una sesión ya guardada con "
                      "él no se retoma sin volver a comprobarlo. Devuelve `false` si no estaba aceptado.\n",
                      "- `fingerprint`: as in `tls_trust`.\n\nStop accepting that certificate, for every server. A session already kept with "
                      "it is not resumed without checking it again. Returns `false` if it was not accepted.\n",
                      ["tls_trust", "tls_trust_clear"]),
    "tls_trust_clear": _f("Deja de aceptar todos los certificados de `tls_trust` y `tls_trust_host`.\n",
                          "Stop accepting every certificate of `tls_trust` and `tls_trust_host`.\n", ["tls_untrust"]),
    # ------------------------------------------------------------ red en una tarea
    "net_bg_open": _f("""\
- `host`, `port`, `timeout_ms`: como en `net_connect`.

Pide una conexión a la tarea de la red, que la abre por su cuenta. Devuelve su número (hasta 48 a la vez), o -1.
`net_bg_state` dice cómo va.
""", """\
- `host`, `port`, `timeout_ms`: as in `net_connect`.

Asks the network task for a connection, which it opens on its own. Returns its number (up to 48 at once), or -1.
`net_bg_state` says how it is going.
""", ["net_bg_state", "net_bg_send", "net_bg_recv", "net_bg_open_tls"]),
    "net_bg_open_tls": _f("- `host`, `port`, `timeout_ms`: como en `net_connect`.\n\nComo `net_bg_open`, con TLS y su certificado comprobado.\n",
                          "- `host`, `port`, `timeout_ms`: as in `net_connect`.\n\nLike `net_bg_open`, with TLS and its certificate checked.\n",
                          ["net_bg_open"]),
    "net_bg_state": _f(_C_ES + "\nDevuelve cómo va: 1 pedida, 2 conectando, 3 negociando la TLS, 4 abierta, 5 cerrada, 6 error (`net_bg_error` dice cuál).\n",
                       _C_EN + "\nReturns how it is going: 1 requested, 2 connecting, 3 negotiating TLS, 4 open, 5 closed, 6 error (`net_bg_error` says which).\n",
                       ["net_bg_error", "net_bg_stage"]),
    "net_bg_stage": _f(_C_ES + "\nMientras conecta, en qué fase está, como `net_connect_stage`.\n",
                       _C_EN + "\nWhile connecting, which stage it is at, like `net_connect_stage`.\n", ["net_bg_state"]),
    "net_bg_error": _f(_C_ES + "\nDevuelve por qué falló o se cerró, o `\"\"`.\n", _C_EN + "\nReturns why it failed or closed, or `\"\"`.\n",
                       ["net_bg_state"]),
    "net_bg_peer": _f(_C_ES + "\nDevuelve la dirección IPv4 (`\"a.b.c.d\"`) a la que llegó de verdad la conexión, ya conectada (después de buscar el nombre), o `\"\"` antes. Un navegador la mira contra el DNS rebinding: un nombre de internet que de pronto apunta a la red de casa.\n",
                      _C_EN + "\nReturns the IPv4 address (`\"a.b.c.d\"`) the connection really reached once connected (after the name lookup), or `\"\"` before. A browser checks it against DNS rebinding: an internet name that suddenly points at the home network.\n",
                      ["net_bg_state", "net_resolve"]),
    "net_bg_send": _f(_C_ES + "- `text`: lo que se envía.\n\nLo deja en cola: la tarea lo envía en cuanto la conexión esté abierta. Devuelve `false` sin memoria.\n",
                      _C_EN + "- `text`: what to send.\n\nQueues it: the task sends it as soon as the connection is open. Returns `false` without memory.\n",
                      ["net_bg_recv"]),
    "net_bg_send_buffer": _f(_C_ES + "- `buffer`, `n`: los bytes.\n\nComo `net_bg_send`, con datos binarios.\n",
                             _C_EN + "- `buffer`, `n`: the bytes.\n\nLike `net_bg_send`, with binary data.\n", ["net_bg_send"]),
    "net_bg_recv": _f(_C_ES + """\
- `buffer`: dónde.
- `max`: cuántos bytes como mucho.

Copia lo que haya llegado, sin esperar. Devuelve cuántos bytes, 0 si aún nada, -1 si está cerrada y no queda nada.
""", _C_EN + """\
- `buffer`: where.
- `max`: how many bytes at most.

Copies whatever has arrived, without waiting. Returns how many bytes, 0 if nothing yet, -1 if it is closed and
nothing is left.
""", ["net_bg_pending", "task_signal"]),
    "net_bg_pending": _f(_C_ES + "\nDevuelve cuántos bytes han llegado y aún no se han leído.\n",
                         _C_EN + "\nReturns how many bytes have arrived and not been read yet.\n", ["net_bg_recv"]),
    "net_bg_wait": _f("""\
- `ms`: cuántos milisegundos como mucho.

Espera a que la tarea de la red mueva algo en cualquiera de sus conexiones: una que se abre, falla o se cierra, algo que
se envía o que llega. Devuelve `true` en cuanto pasa, o `false` si se acaba el tiempo. Cuenta también lo que se movió
desde la `net_bg_wait` anterior, así que nada se pierde entre mirar y esperar; por eso la primera puede volver enseguida.
En un bucle: mira las conexiones y, si no había nada, `net_bg_wait(20)`. En Linux y Windows vuelve en el momento; en el
Amiga mira cada 20 ms.
""", """\
- `ms`: how many milliseconds at most.

Waits until the network task moves something in any of its connections: one that opens, fails or closes, something sent
or received. Returns `true` as soon as it happens, or `false` if the time runs out. What moved since the last
`net_bg_wait` counts too, so nothing is lost between looking and waiting; that is why the first one may return at once.
In a loop: look at the connections and, if there was nothing, `net_bg_wait(20)`. On Linux and Windows it returns
right away; on the Amiga it looks every 20 ms.
""", ["net_bg_recv", "net_bg_state", "task_signal"]),
    "net_bg_close": _f(_C_ES + "\nCierra la conexión y deja libre su número.\n", _C_EN + "\nCloses the connection and frees its number.\n",
                       ["net_bg_open"]),
    "net_bg_idle": _f("""\
- `ms`: cuántos milisegundos sin tráfico; 2000 si no se dice.

La tarea de la red acaba sola tras ese tiempo sin nada que hacer, y vuelve a empezar cuando hace falta.
""", """\
- `ms`: how many milliseconds without traffic; 2000 if not set.

The network task ends by itself after that long with nothing to do, and starts again when needed.
""", ["net_bg_stop"]),
    "net_bg_stop": _f("Acaba la tarea de la red ya, cerrando lo que esté abierto, y la espera. Al acabar el programa se hace solo.\n",
                      "Ends the network task now, closing whatever is open, and waits for it. It happens on its own when the program ends.\n",
                      ["net_bg_idle"]),
}
