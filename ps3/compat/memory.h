/* PS3 compatibility: newlib has no <memory.h>. On glibc it is an old alias
 * for <string.h> (memcpy, memset, ...), which Irrlicht relies on. */
#ifndef PS3_COMPAT_MEMORY_H
#define PS3_COMPAT_MEMORY_H
#include <string.h>
#endif
