// PS3 stand-in for <sys/utsname.h>, uname() is in ps3_compat_net.c
#ifndef HEADER_STK_PS3_COMPAT_SYS_UTSNAME_H
#define HEADER_STK_PS3_COMPAT_SYS_UTSNAME_H

#ifdef __cplusplus
extern "C" {
#endif

struct utsname
{
    char sysname[65];
    char nodename[65];
    char release[65];
    char version[65];
    char machine[65];
};

int uname(struct utsname* buf);

#ifdef __cplusplus
}
#endif

#endif
