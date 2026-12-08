/* Exercise the production MCU formatter with bounded transport stubs. */
#include <assert.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "main.h"

static char transmitted[256];
static unsigned sends;

static void capture(char *text)
{
    /* The real UART calls strlen too. ASan catches an unterminated buffer. */
    size_t size = strlen(text);
    assert(size < sizeof transmitted);
    memcpy(transmitted, text, size + 1);
    sends++;
}

void uart4_puts(char *text) { capture(text); }
void _puts(char *text) { capture(text); }

static int format(char *out, int capacity, char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int count = vsnprintk(out, capacity, fmt, args);
    va_end(args);
    return count;
}

/* Adapted from paps-g c5c8df3: compare every stored prefix, including the
 * terminator and guard bytes, across signed and unsigned 32-bit formats. */
static void expect_integer(char *fmt, int value)
{
    char expected[256],actual[258];
    int unsigned_format=strpbrk(fmt,"xXou")!=NULL;
    int full=unsigned_format ? snprintf(expected,sizeof expected,fmt,(unsigned)value)
                             : snprintf(expected,sizeof expected,fmt,value);
    assert(full>=0 && full<(int)sizeof expected);
    for(int capacity=1;capacity<96;capacity++) {
        memset(actual,0xa5,sizeof actual);
        int count=format(actual+1,capacity,fmt,value);
        int stored=full<capacity-1 ? full : capacity-1;
        assert(count==stored+1);
        assert(!memcmp(actual+1,expected,stored));
        assert(actual[stored+1]==0);
        assert((unsigned char)actual[0]==0xa5);
        assert((unsigned char)actual[capacity+1]==0xa5);
    }
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const int scenario = atoi(argv[1]);
    char out[64];

    if (scenario == 0) {
        assert(printk("Load %s", "ok") == (int)sizeof "Load ok");
        assert(sends == 1 && strcmp(transmitted, "Load ok") == 0);
        assert(format(out, sizeof out, "%08x", 0x1234) == 9);
        assert(strcmp(out, "00001234") == 0);
    } else if (scenario == 1) {
        char path[246];
        memset(path, 'x', sizeof path - 1);
        path[sizeof path - 1] = 0;
        assert(printk("Load disc: {%s}", path) == 256);
        assert(sends == 1 && strlen(transmitted) == 255);
    } else if (scenario == 2) {
        assert(format(out, sizeof out, "%d", INT_MIN) == 12);
        assert(strcmp(out, "-2147483648") == 0);
    } else if (scenario == 3) {
        assert(format(out, sizeof out, "%-5d", -3) == 6);
        assert(strcmp(out, "-3   ") == 0);
        assert(format(out, sizeof out, "%+05d", 3) == 6);
        assert(strcmp(out, "+0003") == 0);
    } else if (scenario == 4) {
        memset(out, 0xa5, sizeof out);
        assert(format(out, 8, "%9999999999d", 3) == 8);
        assert(out[7] == 0);
        assert((unsigned char)out[8] == 0xa5);
    } else if (scenario == 5) {
        memset(out, 0xa5, sizeof out);
        assert(format(out, 1, "%s", "abc") == 1 && out[0] == 0);
        assert((unsigned char)out[1] == 0xa5);
        assert(format(out, 0, "%s", "abc") == 0);
        assert(format(out, -1, "%s", "abc") == 0);
        assert(format(NULL, 1, "%s", "abc") == 0);
        assert(format(out, 8, NULL) == 0);
        assert(printk(NULL) == 0 && sends == 0);
    } else if (scenario == 6) {
        char *short_prefix = malloc(7);
        char *wide_prefix = malloc(10);
        assert(short_prefix && wide_prefix);
        memset(short_prefix, 'x', 7);
        memset(wide_prefix, 'y', 10);
        assert(format(out, 8, "%s", short_prefix) == 8);
        assert(strcmp(out, "xxxxxxx") == 0);
        assert(format(out, 8, "%-10s", short_prefix) == 8);
        assert(strcmp(out, "xxxxxxx") == 0);
        assert(format(out, 8, "%10s", wide_prefix) == 8);
        assert(strcmp(out, "yyyyyyy") == 0);
        assert(format(out, 8, "%8s", "ab") == 8);
        assert(strcmp(out, "      a") == 0);
        free(short_prefix);
        free(wide_prefix);
    } else if (scenario == 7) {
        const int values[]={INT_MIN,INT_MIN+1,-12345,-1,0,1,12345,INT_MAX};
        for(unsigned i=0;i<sizeof values/sizeof values[0];i++)
            expect_integer("%d",values[i]);
        char *formats[]={"%d","%10d","%010d","%+010d","%-10d","%+-10d",
                         "%-010d","% 10d","%64d","A%10dZ","%08x","%10X","%10o","%u"};
        const int common[]={-1234,-1,0,1,1234,INT_MAX};
        for(unsigned f=0;f<sizeof formats/sizeof formats[0];f++)
            for(unsigned i=0;i<sizeof common/sizeof common[0];i++)
                expect_integer(formats[f],common[i]);
    } else {
        return 2;
    }

    puts("pass");
    return 0;
}
