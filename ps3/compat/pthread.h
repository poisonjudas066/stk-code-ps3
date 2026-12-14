// PS3 wrapper for <pthread.h>
// The PSL1GHT pthreads (PTE) header has no extern "C" of its own, so C++
// code would look for C++ mangled pthread functions that do not exist
#ifndef HEADER_STK_PS3_COMPAT_PTHREAD_H
#define HEADER_STK_PS3_COMPAT_PTHREAD_H

// The C headers it pulls in handle C++ themselves, include them first
#include <limits.h>
#include <setjmp.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#include_next <pthread.h>

#ifdef __cplusplus
}
#endif

#endif
