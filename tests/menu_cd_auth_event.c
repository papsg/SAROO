/* Adapted from paps-g private 5ef543a2; compile actual public menu functions. */
#include <assert.h>
#include <stdint.h>
#include <string.h>

typedef uint32_t u32;
typedef struct { uint16_t cr1, cr2, cr3, cr4; } CDCMD;
enum { HIRQ_CMOK = 1, HIRQ_DRDY = 2, HIRQ_EFLS = 0x200,
       STATUS_OPEN = 6, STATUS_NODISC = 7, STATUS_RETRY = 8,
       STATUS_ERROR = 9, STATUS_FATAL = 10 };
#define CDC_PROGRESS_TIMEOUT 10000u

static uint16_t HIRQ, CR1, CR2, CR3, CR4;
static unsigned clear_count, clear_mask, command_waits, auth_waits, status_queries;
static int fail_command;

static void clear_hirq(int mask)
{
    ++clear_count;
    clear_mask |= (unsigned)mask;
    HIRQ &= (uint16_t)~mask;
}

static int wait_hirq(int mask)
{
    if (mask == HIRQ_CMOK) {
        ++command_waits;
        assert(CR1 == 0xe000 && !CR2 && !CR3 && !CR4);
        if (fail_command) return -3;
        CR1 = 0x0100;
        HIRQ |= HIRQ_CMOK;
        return 0;
    }
    assert(mask == HIRQ_EFLS);
    ++auth_waits;
    HIRQ |= HIRQ_EFLS;
    return 0;
}

static int cdc_end_trans(int *count) { (void)count; assert(0); return -1; }
static int cdc_auth_status(int *status)
{ ++status_queries; *status = 4; return 0; }
static u32 get_timer(void) { return 0; }
static int timer_reached(u32 now, u32 deadline)
{ (void)now; (void)deadline; assert(0); return 0; }
static void printk(const char *format, ...) { (void)format; }

#include "actual.inc"

static void reset(uint16_t hirq)
{
    HIRQ = hirq;
    CR1 = 0x1234; CR2 = 0x5678; CR3 = 0x9abc; CR4 = 0xdef0;
    clear_count = clear_mask = command_waits = auth_waits = status_queries = 0;
    fail_command = 0;
}

static void busy(void)
{
    reset(HIRQ_EFLS);
    assert(cdc_auth_device() == -2);
    assert(HIRQ == HIRQ_EFLS && !clear_count);
    assert(CR1 == 0x1234 && CR2 == 0x5678 && CR3 == 0x9abc && CR4 == 0xdef0);
    assert(!command_waits && !auth_waits && !status_queries);
}

static void admitted(void)
{
    const uint16_t starts[] = {HIRQ_CMOK, HIRQ_CMOK | HIRQ_EFLS};
    for (unsigned i = 0; i < sizeof starts / sizeof *starts; ++i) {
        reset(starts[i]);
        assert(cdc_auth_device() == 4);
        assert(clear_count == 1 && clear_mask == (HIRQ_CMOK | HIRQ_EFLS));
        assert(command_waits == 1 && auth_waits == 1 && status_queries == 1);
        assert(HIRQ & HIRQ_EFLS); /* This is the newly completed command. */
    }
}

static void command_timeout(void)
{
    reset(HIRQ_CMOK | HIRQ_EFLS);
    fail_command = 1;
    assert(cdc_auth_device() == -3);
    assert(clear_count == 1 && clear_mask == (HIRQ_CMOK | HIRQ_EFLS));
    assert(command_waits == 1 && !auth_waits && !status_queries);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    if (!strcmp(argv[1], "busy")) busy();
    else if (!strcmp(argv[1], "admitted")) admitted();
    else if (!strcmp(argv[1], "command-timeout")) command_timeout();
    else assert(0);
    return 0;
}
