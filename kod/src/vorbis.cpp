// stb_vorbis av Sean Barrett (public domain), packar upp ljudbankerna.
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#endif
#include "../tredje/stb_vorbis.c"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
