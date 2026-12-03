/* Adapted from paps-g bc592d82c926e3eef34a72200dff59c4995b1c0d.
 * Selected console/save request bodies and gate are compiled separately by
 * the test driver; only the FPGA reply and SH-2 TAS/MMIO are modeled here. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define SAROO_SAVE_GENERATION 1
#define BUP_BROKEN 8
#define SSCMD_PRINTF 0x0001
#define SSCMD_LMEMS 0x000b
#define SSCMD_SAVE_ACK 0x0020
static u8 scratch[256];
#define TMPBUFF_ADDR ((uintptr_t)scratch)
static volatile u16 wire_command, wire_argument;
static u16 supplied_reply, sent, sent_argument, menu_ack, save_ack;
static unsigned commands;
static volatile u16 *wire_register(void) {
    if (wire_command) {
        commands++;
        sent = wire_command; sent_argument = wire_argument;
        wire_argument = supplied_reply; wire_command = 0;
    }
    return &wire_command;
}
#define SS_CMD (*wire_register())
#define SS_ARG wire_argument
#define COMMAND_GATE_ADDRESS (&command_lock)
#define COMMAND_READY_ADDRESS (&command_ready)
#define COMMAND_GATE_RELEASE(p) __atomic_store_n((p), 0, __ATOMIC_RELEASE)
#define COMMAND_GATE_LOAD(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define COMMAND_GATE_POISON(p) ((void)__atomic_fetch_or((p), 1, __ATOMIC_RELEASE))
#define COMMAND_GATE_READY(p) __atomic_store_n((p), 1, __ATOMIC_RELEASE)
static int command_try_lock(volatile u8 *p)
{ return __atomic_fetch_or(p, 0x80, __ATOMIC_ACQUIRE) == 0; }
static void file_cache_purge(u32 a, u32 s, int mirrored)
{ assert(a == 0x02000000 && s == 0x00100000 && !mirrored); }
static void LE32W(void *p, u32 value) { memcpy(p, &value, sizeof value); }
#include "command_gate.c"
#include "selected.inc"

static void reset(unsigned raw) {
    command_lock = command_ready = wire_command = wire_argument = 0;
    commands = sent = sent_argument = 0;
    menu_ack = save_ack = 0;
    supplied_reply = (u16)raw;
    memset(scratch, 0xa5, sizeof scratch);
}
static void console_case(unsigned version, unsigned raw) {
    reset(raw);
    menu_ack = version == 1 ? SSCMD_SAVE_ACK : 0;
    save_ack = version == 2 ? SSCMD_SAVE_ACK : 0;
    int result = stm32_puts("hello");
    int valid = !menu_ack || raw == SSCMD_SAVE_ACK;
    assert(result == (valid ? 5 : -2));
    assert(command_lock == (valid ? 0 : 0x81));
    assert(commands == 1 && sent == (SSCMD_PRINTF | menu_ack));
    assert(sent_argument == 0 && scratch[0] == 5 &&
           !scratch[1] && !scratch[2] && !scratch[3] &&
           !memcmp(scratch + 16, "hello", 6));
    if (!valid) {
        assert(!command_enter());
        assert(stm32_puts("later") == -16 && commands == 1);
    }
}
static void save_case(unsigned tag, unsigned raw) {
    reset(raw);
    save_ack = (u16)tag;
    int result = save_command(SSCMD_LMEMS, 0x4321);
    int valid = raw >= tag && raw <= tag + 19;
    assert(result == (valid ? (int)raw - (int)tag : BUP_BROKEN));
    assert(command_lock == (valid ? 0 : 0x81));
    assert(commands == 1 && sent == (SSCMD_LMEMS | tag) && sent_argument == 0x4321);
    if (!valid) {
        assert(!command_enter());
        assert(save_command(SSCMD_LMEMS, 1) == BUP_BROKEN && commands == 1);
    }
}
int main(void) {
    unsigned count = 0;
    for (unsigned version = 0; version <= 2; version++)
        for (unsigned raw = 0; raw <= UINT16_MAX; raw++) {
            console_case(version, raw); count++;
        }
    for (unsigned tag = 0; tag <= SSCMD_SAVE_ACK; tag += SSCMD_SAVE_ACK)
        for (unsigned raw = 0; raw <= UINT16_MAX; raw++) {
            save_case(tag, raw); count++;
        }
    assert(count == 5u * 65536u);
    printf("PASS selected console/save request bodies: %u cases\n", count);
}
