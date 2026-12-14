//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2026 SuperTuxKart-Team
//  SPDX-License-Identifier: GPL-3.0-or-later
//
//  POSIX system functions that the PS3 libraries do not provide.

#include <sys/utsname.h>

#include <errno.h>
#include <string.h>
#include <unistd.h>

// ----------------------------------------------------------------------------
pid_t getppid(void)
{
    // Homebrew is not started by a parent process STK could track
    return 0;
}   // getppid

// ----------------------------------------------------------------------------
ssize_t readlink(const char* path, char* buf, size_t bufsiz)
{
    // The PS3 file systems have no symbolic links
    (void)path;
    (void)buf;
    (void)bufsiz;
    errno = EINVAL;
    return -1;
}   // readlink

// ----------------------------------------------------------------------------
int uname(struct utsname* buf)
{
    memset(buf, 0, sizeof(*buf));
    strcpy(buf->sysname, "PS3");
    strcpy(buf->nodename, "ps3");
    strcpy(buf->release, "lv2");
    strcpy(buf->version, "PSL1GHT");
    strcpy(buf->machine, "ppc64");
    return 0;
}   // uname
