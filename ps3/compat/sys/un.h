// PS3 stand-in for <sys/un.h>
// PSL1GHT defines AF_UNIX but has no Unix domain sockets. dnsc only needs
// the type to compile, using it on the PS3 just fails at runtime.
#ifndef HEADER_STK_PS3_COMPAT_SYS_UN_H
#define HEADER_STK_PS3_COMPAT_SYS_UN_H

#include <sys/socket.h>
#include <stdint.h>

struct sockaddr_un
{
    uint8_t     sun_len;
    sa_family_t sun_family;
    char        sun_path[104];
};

#endif
