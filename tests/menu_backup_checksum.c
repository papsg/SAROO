/* Adapted from paps-g private commit 3cf8b2c3 (SSR-062). */
/* Actual checksum and complete block access; metadata uses host field layout.
 * Memory/cache/ownership admission are bounded facades, not Saturn execution. */
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
enum { BUP_BROKEN=8, BUP_NO_MATCH=7, JOURNAL_LEGACY=3, START_BLOCK=0x8000 };
static int bup_dev=1, journal_state=2;
_Alignas(4) static u8 header[1024], blocks[2][1024];
static u8 *owned;
static unsigned extent, logged, marked;
static int sums[2];
static u8 *get_block_addr(int block)
{
    if (block == (START_BLOCK | 20)) return header;
    assert(block == 8 || block == 9); return blocks[block-8];
}
static int journal_input_span(const void *data, u32 size)
{ return data == owned && size == extent; }
static void mbuf_mark(int block) { assert(block == 8 || block == 9); ++marked; }
static void printk(const char *format, ...)
{
    assert(!strcmp(format, "  sum=%08x\n") && logged < 2);
    va_list ap; va_start(ap, format); sums[logged++] = va_arg(ap, int); va_end(ap);
}
#include "checksum-actual.inc"

/* Independent native SH-2 convention: a big-endian word sum, with a final
 * odd byte in the high half and a zero low half. No caller byte is padding. */
static unsigned reference(const u8 *data, unsigned size)
{
    unsigned sum = 0;
    for (unsigned i = 0; i < size; ++i) sum += (unsigned)data[i] * (i % 2 ? 1 : 256);
    return sum;
}

int main(int argc, char **argv)
{
#ifdef BUP_CHECK
    if (argc == 2 && !strcmp(argv[1], "vectors")) {
        for (unsigned size = 0; size <= 1024; ++size)
        for (unsigned shift = 0; shift < 4; ++shift) {
            u8 *allocation = malloc((size ? size : 1) + shift); assert(allocation);
            u8 *data = allocation + shift;
            for (unsigned i = 0; i < size; ++i) data[i] = (i * 37 + size * 19) & 255;
            assert((unsigned)chksum(data, size) == reference(data, size));
            free(allocation);
        }
        puts("vectors: pass (4100 exact extents/alignment cases; native word convention)");
        return 0;
    }
#endif
    assert(argc == 4); extent = strtoul(argv[1], NULL, 0);
    int type = atoi(argv[2]); unsigned shift = atoi(argv[3]);
    assert(extent <= 1026 && (type == 0 || type == 2) && shift <= 1);
    u8 *allocation = malloc((extent ? extent : 1) + shift); assert(allocation);
    owned = allocation + shift; memset(owned, 0x37, extent);
    memset(header, 0, sizeof(header)); memcpy(header+12, &extent, 4);
    u16 a = 8, b = 9; memcpy(header+64, &a, 2); memcpy(header+66, &b, 2);
    memset(blocks, 0x71, sizeof(blocks));
    assert(access_data(20, owned, type) == 0);
    if (type == 0) {
        if (extent <= 960) assert(!memcmp(owned, header+64, extent));
        else for (unsigned i = 0; i < extent; ++i) assert(owned[i] == 0x71);
        assert(!marked);
    } else if (extent <= 960) {
        assert(!memcmp(header+64, owned, extent) && !marked);
    } else {
        assert(!memcmp(blocks, owned, extent));
        for (unsigned i = extent; i < sizeof(blocks); ++i) assert(((u8 *)blocks)[i] == 0x71);
        assert(marked == (extent+1023)/1024);
    }
#ifdef BUP_CHECK
    assert(logged == (extent <= 960 ? 0 : (extent+1023)/1024));
    for (unsigned i = 0; i < logged; ++i) {
        unsigned length = extent-i*1024; if (length > 1024) length = 1024;
        assert((unsigned)sums[i] == reference(owned+i*1024, length));
    }
#else
    assert(!logged);
#endif
    printf("access: pass extent=%u type=%d shift=%u logs=%u\n", extent, type, shift, logged);
    free(allocation);
}
