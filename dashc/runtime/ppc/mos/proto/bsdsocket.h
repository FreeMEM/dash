/* En MorphOS, bsdsocket.library se llama desde <proto/socket.h> */
#ifndef DASH_MOS_BSDSOCKET_H
#define DASH_MOS_BSDSOCKET_H
#include <sys/types.h>
#include <sys/time.h>
typedef u_int32_t socklen_t;           /* (<sys/types.h> solo la da con otro estándar) */
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netdb.h>
#include <errno.h>
#include <amitcp/socketbasetags.h>
#include <proto/socket.h>
#endif
