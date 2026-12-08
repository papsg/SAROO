/* Adapted from paps-g e4fe5cff: exercise the actual selected menu formatter
 * and both output entry points. Only the STM32 transport is modeled. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "printk.inc"

static int formatter_owned;
static char transmitted[128];
static unsigned output_calls, ordinary_calls, owned_calls;
static unsigned output_chars;
static void capture_char(int ch)
{
    assert(output_chars<sizeof transmitted-1);
    transmitted[output_chars++]=(char)ch;
    transmitted[output_chars]=0;
}

int stm32_puts(char *text)
{
    if (formatter_owned) return -16;
    assert(memchr(text, 0, sizeof transmitted));
    strcpy(transmitted, text);
    output_calls++; ordinary_calls++;
    return strlen(text);
}

int stm32_puts_owned(char *text)
{
    assert(formatter_owned);
    assert(memchr(text, 0, sizeof transmitted));
    strcpy(transmitted, text);
    output_calls++; owned_calls++;
    return strlen(text);
}

static void capture_console(char *text)
{
    assert(memchr(text, 0, sizeof transmitted));
    strcpy(transmitted, text);
    output_calls++;
}

int main(void)
{
    to_stm32 = 1;
    assert(printk("public %d", 7) == 9 && !strcmp(transmitted, "public 7"));
    formatter_owned = 1;
    assert(printk("busy %d", 9) == -16 && output_calls == 1);
    assert(command_printk("owned %08x %s", 0x1234, "save") == 20);
    assert(output_calls == 2 && !strcmp(transmitted, "owned 00001234 save"));
    char long_text[512]; memset(long_text, 'x', sizeof long_text); long_text[511] = 0;
    assert(command_printk("%s", long_text) == 128 && strlen(transmitted) == 127);
    assert(command_printk(NULL) == 0 && output_calls == 3);
    to_stm32 = 0; printk_puts = capture_console;
    assert(command_printk("console") == 8 && !strcmp(transmitted, "console"));
    formatter_owned = 0;
    assert(printk("ordinary") == 9 && !strcmp(transmitted, "ordinary"));
    assert(ordinary_calls == 1 && owned_calls == 2);
    /* Adapted from paps-g's Saturn formatter callback case. */
    printk_puts = NULL; printk_putc = capture_char;
    assert(printk("%s", long_text) == 128 && output_chars == 127);
    assert(strlen(transmitted) == 127 && output_calls == 5);
    puts("PASS owned menu formatter");
    return 0;
}
