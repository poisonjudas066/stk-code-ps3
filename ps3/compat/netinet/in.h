// PS3 wrapper for <netinet/in.h>
// PSL1GHT has no IPv6. STK and ENet still compile their IPv6 code paths and
// only pick them at runtime when IPv6 works, so the types and constants are
// declared here. Creating an AF_INET6 socket on the PS3 just fails.
#ifndef HEADER_STK_PS3_COMPAT_NETINET_IN_H
#define HEADER_STK_PS3_COMPAT_NETINET_IN_H

#include_next <netinet/in.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef IPPROTO_IPV6
#define IPPROTO_IPV6        41
#endif
#define IPV6_V6ONLY         27
#define INET6_ADDRSTRLEN    46

struct in6_addr
{
    uint8_t s6_addr[16];
};

struct sockaddr_in6
{
    uint8_t         sin6_len;
    sa_family_t     sin6_family;
    in_port_t       sin6_port;
    uint32_t        sin6_flowinfo;
    struct in6_addr sin6_addr;
    uint32_t        sin6_scope_id;
};

extern const struct in6_addr in6addr_any;
extern const struct in6_addr in6addr_loopback;

#ifdef __cplusplus
}
#endif

#endif
