// PS3 stand-in for <ifaddrs.h>
// getifaddrs() in ps3_compat_net.c reports the one network interface of the
// console, IPv4 only, using the PSL1GHT netctl library
#ifndef HEADER_STK_PS3_COMPAT_IFADDRS_H
#define HEADER_STK_PS3_COMPAT_IFADDRS_H

#include <sys/socket.h>

#ifdef __cplusplus
extern "C" {
#endif

struct ifaddrs
{
    struct ifaddrs*  ifa_next;
    char*            ifa_name;
    unsigned int     ifa_flags;
    struct sockaddr* ifa_addr;
    struct sockaddr* ifa_netmask;
    struct sockaddr* ifa_broadaddr;
    void*            ifa_data;
};

int getifaddrs(struct ifaddrs** ifap);
void freeifaddrs(struct ifaddrs* ifa);

#ifdef __cplusplus
}
#endif

#endif
