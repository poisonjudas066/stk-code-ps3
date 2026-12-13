/* ==========================================================================
 * Copyright (c) 2026 SuperTuxKart-Team
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to permit
 * persons to whom the Software is furnished to do so, subject to the
 * following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN
 * NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
 * USE OR OTHER DEALINGS IN THE SOFTWARE.
 * ==========================================================================
 */

#ifndef HEADER_GE_ENDIAN_HPP
#define HEADER_GE_ENDIAN_HPP

#include <IReadFile.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <algorithm>

/** Helpers for reading little-endian binary assets (e.g. .spm) on any host.
 *  STK's binary formats are little-endian, so big-endian hosts such as the PS3
 *  PPU must byte-swap every multi-byte field after reading it. */
namespace Endian
{
    // ------------------------------------------------------------------------
    /** True when compiled for a big-endian target (GCC/Clang predefine this). */
    constexpr bool isBigEndianHost()
    {
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
        return true;
#else
        return false;
#endif
    }   // isBigEndianHost

    // ------------------------------------------------------------------------
    /** Reverses the byte order of a value of 1, 2, 4 or 8 bytes.
     *  Works for integers and floats (floats must be swapped as raw bytes,
     *  never through an integer conversion that changes the value). */
    template<typename T>
    inline T swapBytes(T value)
    {
        static_assert(std::is_trivially_copyable<T>::value,
                      "swapBytes needs a plain value type");
        unsigned char buf[sizeof(T)];
        memcpy(buf, &value, sizeof(T));
        std::reverse(buf, buf + sizeof(T));
        memcpy(&value, buf, sizeof(T));
        return value;
    }   // swapBytes

    // ------------------------------------------------------------------------
    /** Reads `count` little-endian values of type T from `file` into `out`
     *  and converts them to host byte order.
     *  \return true if all bytes were read. */
    template<typename T>
    inline bool readLE(irr::io::IReadFile* file, T* out, size_t count = 1)
    {
        const size_t bytes = sizeof(T) * count;
        if ((size_t)file->read(out, (irr::u32)bytes) != bytes)
            return false;
        if (isBigEndianHost() && sizeof(T) > 1)
        {
            for (size_t i = 0; i < count; i++)
                out[i] = swapBytes(out[i]);
        }
        return true;
    }   // readLE

}   // namespace Endian

#endif
