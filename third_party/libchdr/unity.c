/* Everything needed to read .chd discs, built as one file. Changed for RetroBuddy: uses the app's own miniz instead of a second copy.
   cc -O2 -c third_party/libchdr/unity.c -Ithird_party/libchdr/include -Ithird_party/libchdr/shim -Ithird_party/miniz */
#define CHDR_SYSTEM_ZLIB
#include "deps/lzma-26.02/src/LzmaDec.c"
#include "deps/zstd-1.5.7/zstddeclib.c"
#include "src/libchdr_bitstream.c"
#include "src/libchdr_cdrom.c"
#include "src/libchdr_chd.c"
#include "src/libchdr_codec_cdfl.c"
#include "src/libchdr_codec_cdlz.c"
#include "src/libchdr_codec_cdzl.c"
#include "src/libchdr_codec_cdzs.c"
#include "src/libchdr_codec_flac.c"
#include "src/libchdr_codec_huff.c"
#include "src/libchdr_codec_lzma.c"
#include "src/libchdr_codec_zlib.c"
#include "src/libchdr_codec_zstd.c"
#include "src/libchdr_flac.c"
#include "src/libchdr_huffman.c"
