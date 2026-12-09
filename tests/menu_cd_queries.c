/* Adapted from paps-g 544f2b10. Actual menu code with scripted CD responses. */
#include <assert.h>
#include <stdint.h>
#include <string.h>

typedef uint8_t u8;
typedef uint32_t u32;
typedef struct { uint16_t cr1, cr2, cr3, cr4; } CDCMD;
typedef struct { int unused; } CdcFile;
enum { HIRQ_ESEL=0x40, HIRQ_EFLS=0x200, STATUS_BUSY=0, STATUS_PAUSE=1, STATUS_SEEK=4, STATUS_OPEN=6, STATUS_NODISC=7,
       STATUS_RETRY=8, STATUS_ERROR=9, STATUS_FATAL=10 };
static unsigned raw_status, raw_reads, pause_read;
static u32 tick, tick_step;
static unsigned tick_reads;

static unsigned raw_status_read(void)
{
    assert(++raw_reads <= 4);
    if (raw_reads == pause_read) return STATUS_PAUSE << 8;
    return raw_status;
}

#define CR1 raw_status_read()

static u32 get_timer(void) __attribute__((unused));
static u32 get_timer(void)
{
    ++tick_reads;
    u32 now = tick;
    tick += tick_step;
    return now;
}
static u8 cdc_auth_hram[0x400], auth_copy[0x400];
struct step { unsigned command; int result; CDCMD reply; };
static struct step steps[100];
static unsigned step_count, position, go_count, wait_count, print_count;
static const char *last_print;
static int auth_go_result;
static int wait_failures, setup_error_at, setup_error, setup_calls;
static u32 toc_storage[102], *toc_buf = toc_storage;
static int toc_result, toc_calls, toc_show_calls, read_test_calls;

static void reset(void)
{
    step_count=position=go_count=wait_count=print_count=0;
    last_print=NULL;
    auth_go_result=0;
    wait_failures=0; setup_error_at=-1; setup_error=0; setup_calls=0;
    toc_result=toc_calls=toc_show_calls=read_test_calls=0;
    raw_status = STATUS_PAUSE << 8;
    raw_reads = pause_read = tick = tick_step = tick_reads = 0;
    memset(auth_copy, 0, sizeof auth_copy);
    memset(cdc_auth_hram, 0x5a, sizeof cdc_auth_hram);
}

static void expect(unsigned command, int result, unsigned cr1, unsigned cr2,
                   unsigned cr3, unsigned cr4)
{
    assert(step_count < sizeof steps / sizeof *steps);
    steps[step_count++]=(struct step){command,result,{cr1,cr2,cr3,cr4}};
}

static int cdc_cmd(int wait, CDCMD *cmd, CDCMD *resp, char *name)
{
    (void)wait; (void)name;
    assert(position < step_count);
    struct step *step=&steps[position++];
    assert(cmd->cr1==step->command);
    /* Deliberately fill even failed replies: callers cannot use those values. */
    *resp=step->reply;
    return step->result;
}

static int cdc_reply(int clear, int wait, CDCMD *cmd, CDCMD *resp, char *name)
{
    assert(clear == HIRQ_EFLS && !wait);
    return cdc_cmd(wait, cmd, resp, name);
}

static int wait_hirq(int mask)
{
    assert(mask==HIRQ_EFLS);
    ++wait_count;
    if (wait_failures < 0) return -3;
    if (wait_failures > 0) { --wait_failures; return -3; }
    return 0;
}
static int setup(int stage)
{
    assert(setup_calls++ == stage);
    return stage == setup_error_at ? setup_error : 0;
}
static int cdc_abort_file(void) { return setup(0); }
static int cdc_cdb_init(int n) { assert(!n); return setup(1); }
static int cdc_end_trans(int *n) { assert(!n); return setup(2); }
static int cdc_reset_selector(int n, int m)
{ assert(n == 0xfc && !m); return setup(3); }
static int cdc_get_toc(u8 *p)
{ assert(p == (u8*)toc_buf); ++toc_calls; return toc_result; }
static void show_toc(void) { ++toc_show_calls; }
static void cdc_read_test(void) { ++read_test_calls; }
static void printk(const char *format, ...)
{
    last_print=format;
    ++print_count;
}
static int auth_go(CDCMD *resp, int delay)
{
    (void)resp;
    assert(delay==100000);
    assert(!memcmp(cdc_auth_hram,auth_copy,sizeof auth_copy));
    ++go_count;
    return auth_go_result;
}

static int timer_reached(u32 now, u32 deadline) __attribute__((unused));
#include "actual.inc"

static int query(unsigned n, int *a, int *b, int *c)
{
    switch(n) {
    case 0: return cdc_get_status(a);
    case 1: return cdc_get_hwinfo(a);
    case 2: return cdc_get_cddev(a);
    case 3: return cdc_get_filter_range(23,a,b);
    case 4: return cdc_get_filter_mode(23,a);
    case 5: return cdc_get_filter_connect(23,a,b);
    case 6: return cdc_get_buffer_size(a,b,c);
    case 7: return cdc_get_numsector(23,a);
    case 8: return cdc_get_actsize(a);
    case 9: return cdc_get_sector_info(23,199,a);
    case 10: return cdc_auth_status(a);
    case 11: return cdc_get_file_scope(a,b,c);
    default: assert(0); return -99;
    }
}

static const unsigned query_commands[]={0,0x100,0x3100,0x4100,0x4500,0x4700,
                                       0x5000,0x5100,0x5300,0x5400,0xe100,0x7200};
static const int errors[]={-3,-5,-6};

static void test_errors(void)
{
    for(unsigned n=0;n<12;++n) for(unsigned e=0;e<3;++e) {
        reset();
        int a=0x11223344,b=0x55667788,c=0x12345678;
        expect(query_commands[n],errors[e],0x1256,0xabcd,0x3456,0xcdef);
        assert(query(n,&a,&b,&c)==errors[e]);
        assert(a==0x11223344 && b==0x55667788 && c==0x12345678);
        assert(position==step_count);
    }
}

static void test_success(void)
{
    for(unsigned n=0;n<12;++n) for(unsigned byte=0;byte<256;++byte) {
        reset();
        int a=-1,b=-1,c=-1;
        unsigned word=byte*257, cr1=0x1200|byte, cr3=0x3400|byte;
        expect(query_commands[n],0,cr1,word,cr3,word);
        assert(!query(n,&a,&b,&c));
        switch(n) {
        case 0: case 1: assert(a==0x12); break;
        case 2: assert(a==0x34); break;
        case 3: assert(a==(int)((byte<<16)|word) && b==a); break;
        case 4: assert(a==(int)byte); break;
        case 5: assert(a==(int)byte && b==a); break;
        case 6: assert(a==(int)word && b==0x34 && c==a); break;
        case 7: case 10: assert(a==(int)word); break;
        case 8: case 9: assert(a==(int)((byte<<16)|word)); break;
        case 11: assert(a==(int)((byte<<16)|word) && b==(int)word && c==0x34); break;
        }
        assert(position==step_count);
    }
    for(unsigned n=0;n<2;++n) for(unsigned e=0;e<4;++e) {
        reset(); int result=e?errors[e-1]:0;
        expect(query_commands[n],result,0x1256,0,0,0);
        assert(query(n,NULL,NULL,NULL)==result);
    }
}

static void test_auth(void)
{
    for(unsigned e=0;e<3;++e) {
        reset(); expect(0x6003,errors[e],0,0,0,0);
        assert(jhl_auth_hack(100000)==errors[e]);
        assert(!go_count && position==1);
        reset(); expect(0x6003,0,0,0,0,0);
        expect(0,errors[e],STATUS_PAUSE<<8,0,0,0);
        expect(0x6000,0,0,0,0,0);
        assert(jhl_auth_hack(100000)==errors[e]);
        assert(go_count==1 && position==3 && print_count==0);
    }
    for(unsigned result=0;result<10;++result) {
        reset(); expect(0x6003,0,0,0,0,0);
        expect(0,0,STATUS_SEEK<<8,0,0,0);
        expect(0,0,STATUS_PAUSE<<8,0,0,0);
        expect(0xe100,0,0,result,0,0); expect(0x6000,0,0,0,0,0);
        assert(jhl_auth_hack(100000)==(int)result);
        assert(go_count==1 && position==5 && print_count==3);
    }
    for(unsigned status=STATUS_OPEN;status<16;++status) {
        reset(); raw_status = status << 8;
        assert(jhl_auth_hack(100000)==(int)status);
        assert(!position && !go_count);
    }
}

static void test_restore(void)
{
    for(unsigned e=0;e<3;++e) for(unsigned cleanup=0;cleanup<4;++cleanup) {
        int last=cleanup?errors[cleanup-1]:0;
        reset(); expect(0x6003,0,0,0,0,0);
        expect(0,0,STATUS_PAUSE<<8,0,0,0);
        expect(0xe100,errors[e],0,4,0,0); expect(0x6000,last,0,0,0,0);
        assert(jhl_auth_hack(100000)==errors[e]);
        assert(position==4 && print_count==1);
        reset(); expect(0x6003,0,0,0,0,0);
        expect(0,0,STATUS_PAUSE<<8,0,0,0);
        expect(0xe100,0,0,4,0,0); expect(0x6000,last,0,0,0,0);
        assert(jhl_auth_hack(100000)==(last?last:4));
        assert(position==4);
        for(unsigned status=STATUS_OPEN;status<=STATUS_NODISC;++status) {
            reset(); expect(0x6003,0,0,0,0,0);
            expect(0,0,status<<8,0,0,0); expect(0x6000,last,0,0,0,0);
            assert(jhl_auth_hack(100000)==-1);
            assert(position==3);
        }
    }
}

static void test_device(void)
{
    for(unsigned e=0;e<3;++e) {
        reset(); expect(0xe000,errors[e],0,0,0,0);
        assert(cdc_auth_device()==errors[e]);
        assert(!wait_count && !print_count && position==1);
        reset(); expect(0xe000,0,0,0,0,0);
        expect(0xe100,errors[e],0,4,0,0);
        assert(cdc_auth_device()==errors[e]);
        assert(wait_count==1 && !print_count && position==2);
    }
    reset(); expect(0xe000,0,0,0,0,0); expect(0xe100,0,0,4,0,0);
    assert(cdc_auth_device()==4 && print_count==1 && wait_count==1);
}

static void test_device_timeout(int wrap)
{
    reset();
    tick = wrap ? UINT32_MAX - 1 : 0;
    tick_step = MS2TICK(5000);
    wait_failures = -1;
    expect(0xe000, 0, 0, 0, 0, 0);
    assert(cdc_auth_device() == -3);
    assert(position == 1 && wait_count == 2 && tick_reads == 3 && print_count == 1);
    assert(!strcmp(last_print, "CD authentication TIMEOUT\n"));

    reset();
    tick_step = MS2TICK(4000);
    wait_failures = 1;
    expect(0xe000, 0, 0, 0, 0, 0);
    expect(0xe100, 0, 0, 4, 0, 0);
    assert(cdc_auth_device() == 4);
    assert(position == 2 && wait_count == 2);
}

static void test_device_terminal(void)
{
    const unsigned terminal[] = {STATUS_OPEN, STATUS_NODISC, STATUS_ERROR, STATUS_FATAL};
    for (unsigned i = 0; i < sizeof terminal / sizeof *terminal; ++i) {
        reset();
        raw_status = terminal[i] << 8;
        wait_failures = -1;
        tick_step = MS2TICK(5000);
        expect(0xe000, 0, 0, 0, 0, 0);
        assert(cdc_auth_device() == -1);
        assert(position == 1 && wait_count == 1 && raw_reads == 1);
    }

    reset();
    raw_status = STATUS_RETRY << 8;
    wait_failures = 1;
    expect(0xe000, 0, 0, 0, 0, 0);
    expect(0xe100, 0, 0, 4, 0, 0);
    assert(cdc_auth_device() == 4);
    assert(wait_count == 2 && raw_reads == 1);

    reset();
    raw_status = STATUS_ERROR << 8;
    expect(0xe000, 0, 0, 0, 0, 0);
    expect(0xe100, 0, 0, 4, 0, 0);
    assert(cdc_auth_device() == 4);
    assert(wait_count == 1 && raw_reads == 0);
}

static void test_check_timeout(int wrap)
{
    reset();
    tick = wrap ? UINT32_MAX - 1 : 0;
    tick_step = MS2TICK(5000);
    expect(0, 0, STATUS_SEEK << 8, 0, 0, 0);
    expect(0, 0, STATUS_RETRY << 8, 0, 0, 0);
    assert(cdblock_check() == -3);
    assert(position == 2 && setup_calls == 4 && tick_reads == 3 && print_count == 1);
    assert(!strcmp(last_print, "CD initialization TIMEOUT\n"));
}

static void test_check_busy_timeout(int wrap)
{
    reset();
    tick = wrap ? UINT32_MAX - 1 : 0;
    tick_step = MS2TICK(5000);
    expect(0, 0, STATUS_BUSY << 8, 0, 0, 0);
    expect(0, 0, STATUS_BUSY << 8, 0, 0, 0);
    assert(cdblock_check() == -3);
    assert(position == 2 && setup_calls == 4 && tick_reads == 3);
    assert(print_count == 1 && !strcmp(last_print, "CD initialization TIMEOUT\n"));
}

static void test_check_terminal(void)
{
    const unsigned terminal[] = {STATUS_OPEN, STATUS_NODISC, STATUS_ERROR, STATUS_FATAL};
    for (unsigned i = 0; i < sizeof terminal / sizeof *terminal; ++i) {
        reset();
        expect(0, 0, terminal[i] << 8, 0, 0, 0);
        assert(cdblock_check() == -1);
        assert(position == 1 && setup_calls == 4 && !wait_count);
    }

    reset();
    expect(0, 0, STATUS_RETRY << 8, 0, 0, 0);
    expect(0, 0, STATUS_PAUSE << 8, 0, 0, 0);
    expect(0xe000, 0, 0, 0, 0, 0);
    expect(0xe100, 0, 0, 4, 0, 0);
    assert(cdblock_check() == 4);
    assert(position == step_count && setup_calls == 4);
}

static void test_check_setup_errors(void)
{
    for (int stage = 0; stage < 4; ++stage) {
        for (unsigned e = 0; e < sizeof errors / sizeof *errors; ++e) {
            reset();
            setup_error_at = stage;
            setup_error = errors[e];
            assert(cdblock_check() == errors[e]);
            assert(setup_calls == stage + 1 && !position && !wait_count);
        }
    }
}

static void test_console_init(void)
{
    for (int caller=0; caller<2; ++caller) {
        for (int stage=0; stage<4; ++stage) {
            reset();
            setup_error_at=stage; setup_error=-5;
            if (caller) cdc_file_test(); else cd_cmd();
            assert(setup_calls==stage+1 && !toc_calls && !toc_show_calls && !read_test_calls);
        }
        reset(); toc_result=-3;
        if (caller) cdc_file_test(); else cd_cmd();
        assert(setup_calls==4 && toc_calls==1 && !toc_show_calls && !read_test_calls);

        reset();
        if (caller) cdc_file_test(); else cd_cmd();
        assert(setup_calls==4 && toc_calls==1 && toc_show_calls==1);
        assert(read_test_calls==!caller);
    }
    for (int stage=0; stage<4; ++stage) {
        reset(); setup_error_at=stage; setup_error=errors[stage%3];
        assert(cdc_init()==setup_error);
        assert(setup_calls==stage+1);
    }
}

static void test_terminal_auth(void)
{
    for (unsigned flags = 0; flags < 0x80; flags += 0x10) {
        for (unsigned cleanup = 0; cleanup < 4; ++cleanup) {
            int cleanup_error = cleanup ? errors[cleanup - 1] : 0;
            reset();
            expect(0x6003, 0, 0, 0, 0, 0);
            expect(0, 0, (flags | STATUS_ERROR) << 8, 0, 0, 0);
            expect(0x6000, cleanup_error, 0, 0, 0, 0);
            assert(jhl_auth_hack(100000) == -1);
            assert(position == step_count && go_count == 1);

            reset();
            expect(0x6003, 0, 0, 0, 0, 0);
            expect(0, 0, (flags | STATUS_RETRY) << 8, 0, 0, 0);
            expect(0, 0, (flags | STATUS_FATAL) << 8, 0, 0, 0);
            expect(0xe100, 0, 0, 2, 0, 0);
            expect(0x6000, cleanup_error, 0, 0, 0, 0);
            assert(jhl_auth_hack(100000) == (cleanup_error ? cleanup_error : 2));
            assert(position == step_count && go_count == 1);
        }
    }
}

static void test_pre_timeout(int wrap)
{
    reset();
    raw_status = STATUS_SEEK << 8;
    tick = wrap ? UINT32_MAX - 1 : 0;
    tick_step = MS2TICK(5000);
    assert(jhl_auth_hack(100000) == -3);
    assert(raw_reads == 3 && tick_reads == 3 && !position && !go_count);
}

static void test_post_timeout(int wrap, int cleanup_error)
{
    reset();
    tick = wrap ? UINT32_MAX - 1 : 0;
    tick_step = MS2TICK(5000);
    expect(0x6003, 0, 0, 0, 0, 0);
    expect(0, 0, STATUS_SEEK << 8, 0, 0, 0);
    expect(0, 0, STATUS_RETRY << 8, 0, 0, 0);
    expect(0, 0, STATUS_SEEK << 8, 0, 0, 0);
    expect(0x6000, cleanup_error, 0, 0, 0, 0);
    assert(jhl_auth_hack(100000) == -3);
    assert(raw_reads == 1 && tick_reads == 3 && go_count == 1);
    assert(position == step_count);
}

static void test_slow_auth(void)
{
    reset();
    raw_status = STATUS_SEEK << 8;
    pause_read = 3;
    tick_step = MS2TICK(4000);
    expect(0x6003, 0, 0, 0, 0, 0);
    expect(0, 0, STATUS_SEEK << 8, 0, 0, 0);
    expect(0, 0, STATUS_RETRY << 8, 0, 0, 0);
    expect(0, 0, STATUS_PAUSE << 8, 0, 0, 0);
    expect(0xe100, 0, 0, 2, 0, 0);
    expect(0x6000, 0, 0, 0, 0, 0);
    assert(jhl_auth_hack(100000) == 2);
    assert(raw_reads == 3 && go_count == 1 && position == step_count);
}

static void test_auth_raw_failure(void)
{
    for (unsigned cleanup=0; cleanup<2; ++cleanup) {
        reset();
        auth_go_result=-3;
        expect(0x6003,0,0,0,0,0);
        expect(0x6000,cleanup ? -5 : 0,0,0,0,0);
        assert(jhl_auth_hack(100000)==-3);
        assert(go_count==1 && position==step_count && !print_count);
    }
}

int main(int argc, char **argv)
{
    assert(argc==2);
    if(!strcmp(argv[1],"errors")) test_errors();
    else if(!strcmp(argv[1],"success")) test_success();
    else if(!strcmp(argv[1],"auth")) test_auth();
    else if(!strcmp(argv[1],"restore")) test_restore();
    else if(!strcmp(argv[1],"device")) test_device();
    else if(!strcmp(argv[1],"device-terminal")) test_device_terminal();
    else if(!strncmp(argv[1],"device-timeout",14))
        test_device_timeout(strstr(argv[1],"-wrap") != NULL);
    else if(!strncmp(argv[1],"check-timeout",13))
        test_check_timeout(strstr(argv[1],"-wrap") != NULL);
    else if(!strncmp(argv[1],"check-busy",10))
        test_check_busy_timeout(strstr(argv[1],"-wrap") != NULL);
    else if(!strcmp(argv[1],"check-terminal")) test_check_terminal();
    else if(!strcmp(argv[1],"check-setup")) test_check_setup_errors();
    else if(!strcmp(argv[1],"console-init")) test_console_init();
    else if(!strcmp(argv[1],"terminal-auth")) test_terminal_auth();
    else if (!strncmp(argv[1], "pre-timeout", 11))
        test_pre_timeout(strstr(argv[1], "-wrap") != NULL);
    else if (!strncmp(argv[1], "post-timeout", 12))
        test_post_timeout(strstr(argv[1], "-wrap") != NULL,
                          strstr(argv[1], "-cleanup") ? -5 : 0);
    else if (!strcmp(argv[1], "slow-auth")) test_slow_auth();
    else if (!strcmp(argv[1], "auth-raw-failure")) test_auth_raw_failure();
    else assert(0);
    return 0;
}
