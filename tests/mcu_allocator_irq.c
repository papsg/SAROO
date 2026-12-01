/* Run the selected MCU wrappers against a provider that detects preemption. */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

static int primask, allocation_calls, free_calls;
static unsigned char pool[64];
static struct { struct { void *common; } mem; } osRtxInfo = { { pool } };

static __attribute__((unused)) int disable_irq(void)
{
    int previous = primask;
    primask = 1;
    return previous;
}

static __attribute__((unused)) void restore_irq(int previous) { primask = previous; }

void *osRtxMemoryAlloc(void *mem, uint32_t size, uint32_t type)
{
    assert(primask == 1 && mem == pool && size == 16 && type == 0);
    ++allocation_calls;
    return pool + 8;
}

uint32_t osRtxMemoryFree(void *mem, void *block)
{
    assert(primask == 1 && mem == pool && block == pool + 8);
    ++free_calls;
    return 0;
}

#include "actual.inc"

int main(void)
{
    for (int initial = 0; initial <= 1; ++initial) {
        primask = initial;
        assert(saroo_malloc(16) == pool + 8);
        assert(primask == initial);
        saroo_free(pool + 8);
        assert(primask == initial);
    }
    assert(allocation_calls == 2 && free_calls == 2);
    return 0;
}
