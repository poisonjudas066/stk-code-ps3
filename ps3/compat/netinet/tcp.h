// PS3 stand-in for <netinet/tcp.h>, PSL1GHT does not ship it
#ifndef HEADER_STK_PS3_COMPAT_NETINET_TCP_H
#define HEADER_STK_PS3_COMPAT_NETINET_TCP_H

// Same value as BSD, the network stack in the PS3 firmware is BSD based
#define TCP_NODELAY 0x01

#endif
