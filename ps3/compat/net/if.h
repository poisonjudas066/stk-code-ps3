// PS3 stand-in for <net/if.h>, only what STK uses
#ifndef HEADER_STK_PS3_COMPAT_NET_IF_H
#define HEADER_STK_PS3_COMPAT_NET_IF_H

#ifdef __cplusplus
extern "C" {
#endif

#define IF_NAMESIZE 16

// Interface indexes are only used for IPv6 scope ids, which the PS3 lacks,
// so this always returns 0 (no such interface)
unsigned int if_nametoindex(const char* ifname);

#ifdef __cplusplus
}
#endif

#endif
