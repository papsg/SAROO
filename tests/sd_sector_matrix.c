/* Adapted from paps-g 99cc7e7e (SSR-035). The selected SD wrapper runs
 * against an independent transfer/copy event oracle, not historical patches. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t u32;
typedef uint8_t u8;
enum { CMD_17 = 17, CMD_24 = 24, MAX_SECTORS = 32768, EVENT_CAP = 96 };

static u8 *window;
static u8 bounce[8 * 512];
static u8 *sdbuf = bounce;
static u32 synthetic_address;
static unsigned sd_rca, media_admitted = 1, is_sdhc = 1;
static unsigned transfers, fail_at;

struct event { unsigned kind, block, count; uintptr_t to, from; };
static struct event events[EVENT_CAP], expected[EVENT_CAP];
static unsigned used, expected_used;

static u32 model_sd_address(u8 *buf)
{
    assert(buf >= window && buf <= window + MAX_SECTORS * 512);
    return synthetic_address + (u32)(buf - window);
}

static __attribute__((unused)) int sdio_ready(void) { return sd_rca && media_admitted; }

static void record(struct event *list, unsigned *length, struct event value)
{
    assert(*length < EVENT_CAP);
    list[(*length)++] = value;
}

static void *record_copy(void *to, const void *from, size_t bytes)
{
    record(events, &used, (struct event){0, 0, (unsigned)bytes,
                                         (uintptr_t)to, (uintptr_t)from});
    return to;
}

static int sd_blocks(u32 block, int count, u8 *buf, u32 command)
{
    assert(command == CMD_17 || command == CMD_24);
    record(events, &used, (struct event){command, block, (unsigned)count,
                                         (uintptr_t)buf, 0});
    return ++transfers == fail_at ? -17 : 0;
}

#undef memcpy
#define memcpy record_copy
#include "sector_matrix.inc"
#undef memcpy

static void expected_event(unsigned kind, unsigned block, unsigned count,
                           uintptr_t to, uintptr_t from)
{
    record(expected, &expected_used, (struct event){kind, block, count, to, from});
}

static int oracle(u32 start, int count, u8 *buf, unsigned writing)
{
    if (count <= 0 || !sd_rca || !media_admitted) return -1;
    uint64_t last = (uint64_t)start + (unsigned)count - 1;
    if (last > UINT32_MAX || (!is_sdhc && last >= 0x800000)) return -1;

    unsigned region = synthetic_address >> 24;
    unsigned direct = !(synthetic_address & 3) && (region == 0x24 || region == 0x61);
    unsigned remaining = (unsigned)count, done = 0, commands = 0;
    while (remaining) {
        unsigned chunk = remaining > (direct ? SD_DIRECT_MAX_SECTORS : SDBUF_SIZE)
                       ? (direct ? SD_DIRECT_MAX_SECTORS : SDBUF_SIZE) : remaining;
        u8 *current = buf + (size_t)done * 512;
        if (!direct && writing)
            expected_event(0, 0, chunk * 512, (uintptr_t)sdbuf, (uintptr_t)current);
        expected_event(writing ? CMD_24 : CMD_17, start + done, chunk,
                       (uintptr_t)(direct ? current : sdbuf), 0);
        ++commands;
        if (commands == fail_at) return -17;
        if (!direct && !writing)
            expected_event(0, 0, chunk * 512, (uintptr_t)current, (uintptr_t)sdbuf);
        done += chunk;
        remaining -= chunk;
    }
    return 0;
}

static void check_events(void)
{
    assert(used == expected_used);
    for (unsigned i = 0; i < used; ++i) {
        assert(events[i].kind == expected[i].kind);
        assert(events[i].block == expected[i].block);
        assert(events[i].count == expected[i].count);
        assert(events[i].to == expected[i].to);
        assert(events[i].from == expected[i].from);
    }
}

static void check(u32 start, int count, u32 address, unsigned writing,
                  unsigned rca, unsigned admitted, unsigned high_capacity,
                  unsigned failure)
{
    synthetic_address = address;
    sd_rca = rca;
    media_admitted = admitted;
    is_sdhc = high_capacity;
    fail_at = failure;
    used = expected_used = transfers = 0;
    int want = oracle(start, count, window, writing);
    int got = writing ? sd_write_sector(start, count, window)
                      : sd_read_sector(start, count, window);
    assert(got == want);
    check_events();
}

static void matrix(void)
{
    const int counts[] = {1, 7, 8, 9, 16, 17, 31, 32, 33, 127, 128, 129};
    const u32 addresses[] = {0x20000103, 0x24002000, 0x61000004, 0x22001000};
    const u32 starts[] = {0, 123, 0xffffff00};
    unsigned cases = 0;
    for (unsigned ready = 0; ready < 2; ++ready)
    for (unsigned writing = 0; writing < 2; ++writing)
    for (unsigned n = 0; n < sizeof counts / sizeof *counts; ++n)
    for (unsigned a = 0; a < sizeof addresses / sizeof *addresses; ++a)
    for (unsigned s = 0; s < sizeof starts / sizeof *starts; ++s)
    for (unsigned failure = 0; failure < 19; ++failure) {
        check(starts[s], counts[n], addresses[a], writing,
              ready ? 0xffff : 0, 1, 1, failure);
        ++cases;
    }
    const int large[] = {4095, 4096, 4097, 8192, 32768};
    for (unsigned writing = 0; writing < 2; ++writing)
    for (unsigned a = 1; a <= 2; ++a)
    for (unsigned n = 0; n < sizeof large / sizeof *large; ++n)
    for (unsigned failure = 0; failure <= ((unsigned)large[n] + 4095) / 4096; ++failure) {
        check(123, large[n], addresses[a], writing, 0xffff, 1, 1, failure);
        ++cases;
    }
    assert(cases == 11020);
    printf("%u sector event comparisons pass\n", cases);
}

static void unaligned(void)
{
    unsigned cases = 0;
    for (unsigned region = 0; region < 2; ++region)
    for (unsigned offset = 1; offset <= 3; ++offset)
    for (unsigned writing = 0; writing < 2; ++writing)
    for (unsigned failure = 0; failure <= 3; ++failure) {
        check(123, 17, (region ? 0x61001000 : 0x24002000) + offset,
              writing, 0xffff, 1, 1, failure);
        ++cases;
    }
    assert(cases == 48);
    printf("%u unaligned event controls pass\n", cases);
}

static void refusals(void)
{
    const struct { u32 start; int count; unsigned high_capacity, rca, admitted; } cases[] = {
        {0, 0, 1, 0xffff, 1}, {0, -1, 1, 0xffff, 1},
        {0, INT32_MIN, 1, 0xffff, 1},
        {0xfffffff0, 17, 1, 0xffff, 1},
        {0x7fffff, 2, 0, 0xffff, 1}, {0x800000, 1, 0, 0xffff, 1},
        {123, 17, 1, 0xffff, 0}, {123, 4097, 1, 0xffff, 0},
        {123, 17, 1, 0, 1},
    };
    unsigned checked = 0;
    for (unsigned writing = 0; writing < 2; ++writing)
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        check(cases[i].start, cases[i].count, 0x24002000, writing,
              cases[i].rca, cases[i].admitted, cases[i].high_capacity, 0);
        assert(used == 0 && transfers == 0);
        ++checked;
    }
    assert(checked == 18);
    printf("%u whole-request refusal controls pass\n", checked);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    window = malloc((size_t)MAX_SECTORS * 512 + 16);
    assert(window);
    if (!strcmp(argv[1], "matrix")) matrix();
    else if (!strcmp(argv[1], "unaligned")) unaligned();
    else if (!strcmp(argv[1], "refusals")) refusals();
    else abort();
    free(window);
    return 0;
}
