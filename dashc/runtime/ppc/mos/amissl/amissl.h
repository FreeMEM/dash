/* En MorphOS, TLS es la OpenSSL del sistema (openssl4.library), con las cabeceras de su SDK: mos_rt.c */
#define __PTHREAD_NOCANCELWRAP          /* (sin él, <pthread.h> cambia close, read o select por los suyos) */
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <openssl/provider.h>
#include <openssl/core.h>
#include <openssl/core_dispatch.h>
#include <openssl/core_names.h>
#include <openssl/evp.h>
