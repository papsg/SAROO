/* Adapted from paps-g private db774433; exercise the actual stock reader. */
#include <assert.h>
#include <stdint.h>
#include <string.h>

typedef uint8_t u8;
static u8 shared[512];
static char input[512];
static unsigned input_at;

#define TMPBUFF_ADDR ((uintptr_t)shared)
#define printk(...) ((void)0)
#define gets shell_gets

static int sci_getc(int timeout)
{
    (void)timeout;
    return input[input_at] ? (unsigned char)input[input_at++] : '\n';
}

#include "actual.inc"

static void serial(void)
{
    struct { char buf[128]; char guard; } out;
    memset(&out, 0x7a, sizeof out);
    memset(input, 'a', 127);
    input[127] = '\n'; input[128] = 0; input_at = 0;
    assert(shell_gets(out.buf, sizeof out.buf) == 127);
    assert(out.buf[127] == 0 && out.guard == 'z');

    memset(input, 'b', 128);
    input[128] = '\n'; input[129] = 'c'; input[130] = '\n'; input[131] = 0;
    input_at = 0;
    assert(shell_gets(out.buf, sizeof out.buf) == -1);
    assert(out.guard == 'z');
    assert(shell_gets(out.buf, sizeof out.buf) == 1);
    assert(!strcmp(out.buf, "c"));
    assert(shell_gets(out.buf, 0) == -1);
}

static void shared_length(void)
{
    struct { char buf[128]; char guard; } out;
    memset(&out, 0x7a, sizeof out);
    gets_from_stm32 = 1;
    shared[0] = 200;
    memset(shared + 0x10, 'x', 200);
    shared[0x10 + 200] = 0;
    assert(shell_gets(out.buf, sizeof out.buf) == -1);
    assert(out.guard == 'z' && shared[0] == 0);

    shared[0] = 4;
    memcpy(shared + 0x10, "testx", 5);
    shared[0x15] = 0;
    assert(shell_gets(out.buf, sizeof out.buf) == 4);
    assert(!strcmp(out.buf, "test") && shared[0] == 0);
}

static void numbers(void)
{
    int args[5] = {0, 0, 0, 0, 0x12345678};
    assert(str2hex("1 2 3 4 ", args) == 4);
    assert(args[0] == 1 && args[1] == 2 && args[2] == 3 && args[3] == 4);
    assert(args[4] == 0x12345678);
    assert(str2hex("1 2 3 4 5", args) == -1);
    assert(args[4] == 0x12345678);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    if (!strcmp(argv[1], "serial")) serial();
    else if (!strcmp(argv[1], "shared")) shared_length();
    else if (!strcmp(argv[1], "numbers")) numbers();
    else assert(0);
    return 0;
}
