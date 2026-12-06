#ifndef CELLULAR_CRAFT_ENDIAN_PORTABLE_H
#define CELLULAR_CRAFT_ENDIAN_PORTABLE_H

#include <stdint.h>

/* Cross-platform endianness helpers */

#if defined(_WIN32)
    #include <winsock2.h>
    #include <stdlib.h>
    #define be64toh(x) _byteswap_uint64(x)
    #define htobe64(x) _byteswap_uint64(x)
    #define be32toh(x) _byteswap_ulong(x)
    #define htobe32(x) _byteswap_ulong(x)
    #define be16toh(x) _byteswap_ushort(x)
    #define htobe16(x) _byteswap_ushort(x)
#else
    #include <endian.h>
    #if __BYTE_ORDER == __LITTLE_ENDIAN
        #define be64toh(x) __builtin_bswap64(x)
        #define htobe64(x) __builtin_bswap64(x)
        #define be32toh(x) __builtin_bswap32(x)
        #define htobe32(x) __builtin_bswap32(x)
        #define be16toh(x) __builtin_bswap16(x)
        #define htobe16(x) __builtin_bswap16(x)
    #else
        #define be64toh(x) (x)
        #define htobe64(x) (x)
        #define be32toh(x) (x)
        #define htobe32(x) (x)
        #define be16toh(x) (x)
        #define htobe16(x) (x)
    #endif
#endif

#endif /* CELLULAR_CRAFT_ENDIAN_PORTABLE_H */
