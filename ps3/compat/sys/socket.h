// PS3 wrapper for <sys/socket.h>, adds what PSL1GHT leaves out
#ifndef HEADER_STK_PS3_COMPAT_SYS_SOCKET_H
#define HEADER_STK_PS3_COMPAT_SYS_SOCKET_H

#include_next <sys/socket.h>
#include <net/socket.h>
#include <stdint.h>

#include <net/select.h>

#ifndef SOMAXCONN
#define SOMAXCONN 128
#endif

// The PS3 has no SIGPIPE to suppress
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

// Big enough and aligned enough for any address type, 128 bytes like BSD
struct sockaddr_storage
{
    uint8_t     ss_len;
    sa_family_t ss_family;
    char        ss_pad1[6];
    int64_t     ss_align;
    char        ss_pad2[112];
};

// sendmsg() and recvmsg() are declared by PSL1GHT but not implemented, the
// versions in ps3_compat_net.c fill that gap

#endif
