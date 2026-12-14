// PS3 wrapper for <unistd.h>, newlib only declares gethostname() for
// Cygwin and RTEMS, ps3_compat_net.c provides it
#ifndef HEADER_STK_PS3_COMPAT_UNISTD_H
#define HEADER_STK_PS3_COMPAT_UNISTD_H

#include_next <unistd.h>

#ifdef __cplusplus
extern "C" {
#endif

int gethostname(char* name, size_t len);

#ifdef __cplusplus
}
#endif

#endif
