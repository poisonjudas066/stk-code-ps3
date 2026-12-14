// PS3 wrapper for <netdb.h>
// PSL1GHT keeps it under net/ and only has gethostbyname, the getaddrinfo
// family is implemented for IPv4 in ps3_compat_net.c
#ifndef HEADER_STK_PS3_COMPAT_NETDB_H
#define HEADER_STK_PS3_COMPAT_NETDB_H

#include <net/netdb.h>
#include <sys/socket.h>

#ifdef __cplusplus
extern "C" {
#endif

// Same values as glibc
#define EAI_BADFLAGS    -1
#define EAI_NONAME      -2
#define EAI_AGAIN       -3
#define EAI_FAIL        -4
#define EAI_FAMILY      -6
#define EAI_SOCKTYPE    -7
#define EAI_SERVICE     -8
#define EAI_MEMORY      -10
#define EAI_SYSTEM      -11
#define EAI_OVERFLOW    -12

#define AI_NUMERICSERV  0x0400

#define NI_NUMERICHOST  1
#define NI_NUMERICSERV  2
#define NI_NOFQDN       4
#define NI_NAMEREQD     8
#define NI_DGRAM        16

#define NI_MAXHOST      1025
#define NI_MAXSERV      32

struct protoent
{
    char*  p_name;
    char** p_aliases;
    int    p_proto;
};

struct servent* getservbyname(const char* name, const char* proto);
struct protoent* getprotobynumber(int proto);

int getaddrinfo(const char* node, const char* service,
                const struct addrinfo* hints, struct addrinfo** res);
void freeaddrinfo(struct addrinfo* res);
int getnameinfo(const struct sockaddr* addr, socklen_t addrlen,
                char* host, socklen_t hostlen,
                char* serv, socklen_t servlen, int flags);
const char* gai_strerror(int errcode);

#ifdef __cplusplus
}
#endif

#endif
