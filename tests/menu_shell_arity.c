/* Adapted from paps-g private c581f97e; run the selected WTT dispatch body. */
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t u32;
_Static_assert(sizeof(int) == sizeof(u32), "the SH-2 command slot is 32 bits");
static unsigned timer_calls, output_calls;
static char output[128];

static u32 get_timer(void) { return ++timer_calls; }
static void printk(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(output, sizeof output, format, args);
    va_end(args);
    ++output_calls;
}

#include "wtt.inc"

int main(int argc, char **argv)
{
    assert(argc == 2);
    int arg[4] = {1, 0, 0, 0}; /* A missing operand must not use stale storage. */
    if (!strcmp(argv[1], "missing")) {
        selected_wtt(0, arg);
        assert(!timer_calls && output_calls == 1);
        assert(!strcmp(output, "Missing arguments\n"));
    } else if (!strcmp(argv[1], "valid")) {
        selected_wtt(1, arg);
        assert(timer_calls == 2 && output_calls == 1);
        assert(!strcmp(output, "counter: 1  timer: 1\n"));
    } else if (!strcmp(argv[1], "high")) {
        arg[0] = INT_MIN;
        selected_wtt(1, arg);
        assert(timer_calls == 2 && output_calls == 1);
        assert(!strcmp(output, "counter: -2147483648  timer: 1\n"));
    } else assert(0);
    return 0;
}
