//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2026 SuperTuxKart-Team
//  SPDX-License-Identifier: GPL-3.0-or-later
//
//  POSIX network functions that PSL1GHT declares or that STK expects, but
//  that the PS3 libraries do not provide. IPv4 only, the PS3 has no IPv6.

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <net/netctl.h>

const struct in6_addr in6addr_any      = { { 0 } };
const struct in6_addr in6addr_loopback =
    { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 } };

// ----------------------------------------------------------------------------
// sendmsg and recvmsg
//
// The PS3 kernel call behind them takes a message header with 32-bit
// pointers, so instead the scattered buffers are copied into one block and
// sent with sendto, or received with recvfrom and copied back out. ENet
// packets are at most a few KB, so the copy is cheap.

#define STK_PS3_MSG_STACK_SIZE 4096

static size_t totalLength(const struct msghdr* msg)
{
    size_t total = 0;
    int i;
    for (i = 0; i < msg->msg_iovlen; i++)
        total += msg->msg_iov[i].iov_len;
    return total;
}   // totalLength

ssize_t sendmsg(int socket, const struct msghdr* msg, int flags)
{
    char stack_buffer[STK_PS3_MSG_STACK_SIZE];
    size_t total = totalLength(msg);
    char* buffer = total <= sizeof(stack_buffer) ? stack_buffer
                                                 : (char*)malloc(total);
    size_t offset = 0;
    ssize_t result;
    int i;

    if (buffer == NULL)
    {
        errno = ENOMEM;
        return -1;
    }
    for (i = 0; i < msg->msg_iovlen; i++)
    {
        memcpy(buffer + offset, msg->msg_iov[i].iov_base,
               msg->msg_iov[i].iov_len);
        offset += msg->msg_iov[i].iov_len;
    }

    // MSG_NOSIGNAL and friends are unknown to the PS3, there are no signals
    result = sendto(socket, buffer, total, 0,
                    (const struct sockaddr*)msg->msg_name,
                    msg->msg_namelen);

    if (buffer != stack_buffer)
        free(buffer);
    return result;
}   // sendmsg

// ----------------------------------------------------------------------------
ssize_t recvmsg(int socket, struct msghdr* msg, int flags)
{
    char stack_buffer[STK_PS3_MSG_STACK_SIZE];
    size_t total = totalLength(msg);
    char* buffer = total <= sizeof(stack_buffer) ? stack_buffer
                                                 : (char*)malloc(total);
    socklen_t name_length = msg->msg_namelen;
    size_t offset = 0;
    ssize_t result;
    int i;

    if (buffer == NULL)
    {
        errno = ENOMEM;
        return -1;
    }

    result = recvfrom(socket, buffer, total, 0,
                      (struct sockaddr*)msg->msg_name,
                      msg->msg_name ? &name_length : NULL);
    if (result >= 0)
    {
        msg->msg_namelen = name_length;
        msg->msg_flags   = 0;
        for (i = 0; i < msg->msg_iovlen && offset < (size_t)result; i++)
        {
            size_t left  = (size_t)result - offset;
            size_t chunk = msg->msg_iov[i].iov_len < left
                         ? msg->msg_iov[i].iov_len : left;
            memcpy(msg->msg_iov[i].iov_base, buffer + offset, chunk);
            offset += chunk;
        }
    }

    if (buffer != stack_buffer)
        free(buffer);
    return result;
}   // recvmsg

// ----------------------------------------------------------------------------
// getaddrinfo family, IPv4 only

// gethostbyname returns a pointer to one static result, so only one thread
// may use it at a time
static pthread_mutex_t g_resolver_mutex = PTHREAD_MUTEX_INITIALIZER;

static struct addrinfo* newAddrInfo(uint32_t address_be, uint16_t port_be,
                                    const struct addrinfo* hints)
{
    // One allocation holds the addrinfo and its sockaddr_in, so one free()
    // in freeaddrinfo releases both
    struct addrinfo* ai = (struct addrinfo*)calloc(1,
        sizeof(struct addrinfo) + sizeof(struct sockaddr_in));
    struct sockaddr_in* sin;

    if (ai == NULL)
        return NULL;
    sin = (struct sockaddr_in*)(ai + 1);
    sin->sin_len         = sizeof(struct sockaddr_in);
    sin->sin_family      = AF_INET;
    sin->sin_port        = port_be;
    sin->sin_addr.s_addr = address_be;

    ai->ai_family   = AF_INET;
    ai->ai_socktype = hints ? hints->ai_socktype : 0;
    ai->ai_protocol = hints ? hints->ai_protocol : 0;
    ai->ai_addrlen  = sizeof(struct sockaddr_in);
    ai->ai_addr     = (struct sockaddr*)sin;
    return ai;
}   // newAddrInfo

// ----------------------------------------------------------------------------
int getaddrinfo(const char* node, const char* service,
                const struct addrinfo* hints, struct addrinfo** res)
{
    int flags  = hints ? hints->ai_flags  : 0;
    int family = hints ? hints->ai_family : AF_UNSPEC;
    uint16_t port_be = 0;
    struct in_addr numeric;
    struct addrinfo* head = NULL;
    struct addrinfo** tail = &head;

    *res = NULL;
    if (family != AF_UNSPEC && family != AF_INET)
        return EAI_FAMILY;
    if (node == NULL && service == NULL)
        return EAI_NONAME;

    if (service != NULL)
    {
        char* end;
        long port = strtol(service, &end, 10);
        // Service names like "http" would need /etc/services, the PS3 has none
        if (*service == '\0' || *end != '\0' || port < 0 || port > 65535)
            return EAI_SERVICE;
        port_be = htons((uint16_t)port);
    }

    if (node == NULL)
    {
        uint32_t any = (flags & AI_PASSIVE) ? htonl(INADDR_ANY)
                                            : htonl(INADDR_LOOPBACK);
        *res = newAddrInfo(any, port_be, hints);
        return *res ? 0 : EAI_MEMORY;
    }

    if (inet_pton(AF_INET, node, &numeric) == 1)
    {
        *res = newAddrInfo(numeric.s_addr, port_be, hints);
        return *res ? 0 : EAI_MEMORY;
    }
    if (flags & AI_NUMERICHOST)
        return EAI_NONAME;

    pthread_mutex_lock(&g_resolver_mutex);
    {
        struct hostent* host = gethostbyname(node);
        int i;
        if (host == NULL || host->h_addrtype != AF_INET)
        {
            pthread_mutex_unlock(&g_resolver_mutex);
            return EAI_NONAME;
        }
        for (i = 0; host->h_addr_list[i] != NULL; i++)
        {
            uint32_t address_be;
            memcpy(&address_be, host->h_addr_list[i], sizeof(address_be));
            *tail = newAddrInfo(address_be, port_be, hints);
            if (*tail == NULL)
            {
                pthread_mutex_unlock(&g_resolver_mutex);
                freeaddrinfo(head);
                return EAI_MEMORY;
            }
            tail = &(*tail)->ai_next;
        }
    }
    pthread_mutex_unlock(&g_resolver_mutex);

    if (head == NULL)
        return EAI_NONAME;
    *res = head;
    return 0;
}   // getaddrinfo

// ----------------------------------------------------------------------------
void freeaddrinfo(struct addrinfo* res)
{
    while (res != NULL)
    {
        struct addrinfo* next = res->ai_next;
        free(res);
        res = next;
    }
}   // freeaddrinfo

// ----------------------------------------------------------------------------
int getnameinfo(const struct sockaddr* addr, socklen_t addrlen,
                char* host, socklen_t hostlen,
                char* serv, socklen_t servlen, int flags)
{
    const struct sockaddr_in* sin = (const struct sockaddr_in*)addr;

    if (addr == NULL || addr->sa_family != AF_INET ||
        addrlen < (socklen_t)sizeof(struct sockaddr_in))
        return EAI_FAMILY;

    if (host != NULL && hostlen > 0)
    {
        // No reverse lookups, the address is always returned as numbers
        if (flags & NI_NAMEREQD)
            return EAI_NONAME;
        if (inet_ntop(AF_INET, &sin->sin_addr, host, hostlen) == NULL)
            return EAI_OVERFLOW;
    }
    if (serv != NULL && servlen > 0)
    {
        int written = snprintf(serv, servlen, "%u",
                               (unsigned)ntohs(sin->sin_port));
        if (written < 0 || (socklen_t)written >= servlen)
            return EAI_OVERFLOW;
    }
    return 0;
}   // getnameinfo

// ----------------------------------------------------------------------------
const char* gai_strerror(int errcode)
{
    switch (errcode)
    {
    case 0:            return "Success";
    case EAI_BADFLAGS: return "Bad value for ai_flags";
    case EAI_NONAME:   return "Name or service not known";
    case EAI_AGAIN:    return "Temporary failure in name resolution";
    case EAI_FAIL:     return "Non-recoverable failure in name resolution";
    case EAI_FAMILY:   return "Address family not supported";
    case EAI_SOCKTYPE: return "Socket type not supported";
    case EAI_SERVICE:  return "Service not supported for socket type";
    case EAI_MEMORY:   return "Memory allocation failure";
    case EAI_SYSTEM:   return "System error";
    case EAI_OVERFLOW: return "Argument buffer overflow";
    default:           return "Unknown error";
    }
}   // gai_strerror

// ----------------------------------------------------------------------------
// Small stand-ins for the /etc based lookups, the PS3 has no /etc

int gethostname(char* name, size_t len)
{
    if (name == NULL || len < sizeof("ps3"))
    {
        errno = ENAMETOOLONG;
        return -1;
    }
    strcpy(name, "ps3");
    return 0;
}   // gethostname

// ----------------------------------------------------------------------------
struct servent* getservbyname(const char* name, const char* proto)
{
    // Only numeric ports are supported, see getaddrinfo
    (void)name;
    (void)proto;
    return NULL;
}   // getservbyname

// ----------------------------------------------------------------------------
struct protoent* getprotobynumber(int proto)
{
    static char udp_name[] = "udp";
    static char tcp_name[] = "tcp";
    static char* no_aliases[] = { NULL };
    static struct protoent udp = { udp_name, no_aliases, IPPROTO_UDP };
    static struct protoent tcp = { tcp_name, no_aliases, IPPROTO_TCP };

    if (proto == IPPROTO_UDP)
        return &udp;
    if (proto == IPPROTO_TCP)
        return &tcp;
    return NULL;
}   // getprotobynumber

// ----------------------------------------------------------------------------
// Network interfaces, the console has one, either wired or wireless

struct StkPs3IfAddrs
{
    struct ifaddrs     ifa;
    struct sockaddr_in addr;
    struct sockaddr_in netmask;
    struct sockaddr_in broadcast;
    char               name[8];
};

static int ipFromNetCtl(int code, struct sockaddr_in* out)
{
    union net_ctl_info info;
    memset(out, 0, sizeof(*out));
    out->sin_len    = sizeof(*out);
    out->sin_family = AF_INET;
    if (netCtlGetInfo(code, &info) < 0)
        return -1;
    // ip_address and netmask share the union and are both dotted strings
    if (inet_pton(AF_INET, info.ip_address, &out->sin_addr) != 1)
        return -1;
    return 0;
}   // ipFromNetCtl

// ----------------------------------------------------------------------------
int getifaddrs(struct ifaddrs** ifap)
{
    struct StkPs3IfAddrs* all;
    int state = 0;

    *ifap = NULL;
    // Needs netCtlInit() at startup, and an IP from DHCP or a static setup
    if (netCtlGetState(&state) < 0 || state != NET_CTL_STATE_IPObtained)
    {
        errno = ENETDOWN;
        return -1;
    }

    all = (struct StkPs3IfAddrs*)calloc(1, sizeof(struct StkPs3IfAddrs));
    if (all == NULL)
    {
        errno = ENOMEM;
        return -1;
    }
    if (ipFromNetCtl(NET_CTL_INFO_IP_ADDRESS, &all->addr) != 0 ||
        ipFromNetCtl(NET_CTL_INFO_NETMASK, &all->netmask) != 0)
    {
        free(all);
        errno = EIO;
        return -1;
    }
    all->broadcast = all->addr;
    all->broadcast.sin_addr.s_addr = all->addr.sin_addr.s_addr |
                                     ~all->netmask.sin_addr.s_addr;
    strcpy(all->name, "eth0");

    all->ifa.ifa_name      = all->name;
    all->ifa.ifa_addr      = (struct sockaddr*)&all->addr;
    all->ifa.ifa_netmask   = (struct sockaddr*)&all->netmask;
    all->ifa.ifa_broadaddr = (struct sockaddr*)&all->broadcast;
    *ifap = &all->ifa;
    return 0;
}   // getifaddrs

// ----------------------------------------------------------------------------
void freeifaddrs(struct ifaddrs* ifa)
{
    // ifa is the first member of one StkPs3IfAddrs block
    free(ifa);
}   // freeifaddrs

// ----------------------------------------------------------------------------
unsigned int if_nametoindex(const char* ifname)
{
    (void)ifname;
    return 0;
}   // if_nametoindex
