/* Adapted from paps-g 139fd48f. The selected menu channel, foreground loop,
 * command gate and actual MCU dispatcher share one host-modeled command wire.
 * Only TAS/MMIO timing and service bodies are substituted. */
#include "integrated-mcu.inc"
#undef SS_CMD
#undef SS_ARG

static unsigned completions, sent[8], arguments[8], wire_reads;
static int automatic, injected_reply = -1;
static u32 clock_value;
static u16 *wire_register(void)
{
    wire_reads++;
    if (automatic && command_value) {
        assert(completions < 8);
        sent[completions] = command_value;
        arguments[completions++] = argument;
        request_argument = argument;
        count = 0;
        ss_cmd_handle();
        assert(!command_value);
        if (injected_reply >= 0) argument = injected_reply;
    }
    return &command_value;
}
#define SS_CMD (*wire_register())
static u16 *wire_argument(void) { return &argument; }
#define SS_ARG (*wire_argument())
#define COMMAND_GATE_ADDRESS (&command_lock)
#define COMMAND_READY_ADDRESS (&command_ready)
#define COMMAND_GATE_READY(p) __atomic_store_n((p), 1, __ATOMIC_RELEASE)
#define COMMAND_GATE_RELEASE(p) __atomic_store_n((p), 0, __ATOMIC_RELEASE)
#define COMMAND_GATE_LOAD(p) __atomic_load_n((p), __ATOMIC_RELAXED)
#define COMMAND_GATE_POISON(p) ((void)__atomic_fetch_or((p), 1, __ATOMIC_RELEASE))
static int command_try_lock(volatile u8 *p)
{ return __atomic_fetch_or(p, 0x80, __ATOMIC_ACQUIRE) == 0; }
static void file_cache_purge(u32 a, u32 n, int mirrored)
{ assert(a == 0x02000000u && n == 0x100000u && !mirrored); }
#include "command_gate.c"

#define MENU_CHANNEL_ADDRESS (&menu_channel)
#define MS2TICK(ms) ((u32)(ms) * 1000u)
static u32 get_timer(void)
{ u32 result = clock_value; clock_value += 1000000u; return result; }
static int timer_reached(u32 now, u32 deadline)
{ return (int32_t)(now - deadline) >= 0; }
#include "menu_channel.c"

typedef struct menu_desc MENU_DESC;
struct menu_desc { int (*handle)(int); };
#define MENU_EXIT 1
#define MENU_RESTART 2
static unsigned input_reads, handled, idle_ticks, gif_ticks, drawn, errors;
static int loop_mode;
static void draw_menu_frame(MENU_DESC *menu) { assert(menu->handle); drawn++; }
static void menu_error(MENU_DESC *menu, const char *format, int status)
{ assert(menu->handle && strstr(format, "%d") && status < 0); errors++; }
static void menu_timer(MENU_DESC *menu) { assert(menu->handle); idle_ticks++; }
static void menu_launch_choice_idle(MENU_DESC *menu) { assert(menu->handle); }
static void gif_timer(void) { gif_ticks++; }
static u32 conio_getc(void)
{
    assert(++input_reads <= 12);
    if (input_reads == 5) {
        automatic = 1;
        if (loop_mode == 2) assert(command_leave());
    }
    return input_reads % 3 == 0 && input_reads < 12 ? 0 : 1;
}
static int handle_input(int ctrl)
{ assert(ctrl == 1); handled++; return input_reads == 12 ? MENU_EXIT : 0; }
#include "menu-loop.inc"

static void reset(void)
{
    command_value = argument = command_lock = command_ready = 0;
    memset(&menu_channel, 0, sizeof menu_channel);
    memset(scratch, 0xa5, sizeof scratch);
    memset(sysinfo, 0, sizeof sysinfo);
    count = completions = wire_reads = clock_value = 0;
    automatic = 0; injected_reply = -1;
    operation_result = listed = pause_result = 0;
    first_pcm = second_pcm = -2;
    reader_open = 1;
    buf_fad_start = buf_fad_end = buf_fad_size = 99;
    menu_channel_init(1);
}

static void rapid_selection(void)
{
    reset();
    assert(!menu_select_notify(SELECT_ENTER | 8));
    for (unsigned i = 0; i < 1000; i++) assert(!menu_select_notify(i));
    automatic = 1;
    assert(!menu_request(SSCMD_LOADDISC, 999));
    assert(completions == 3);
    assert(sent[0] == (SSCMD_SELECT | SSCMD_SAVE_ACK));
    assert(sent[1] == (SSCMD_SELECT | SSCMD_SAVE_ACK));
    assert(sent[2] == (SSCMD_LOADDISC | SSCMD_SAVE_ACK));
    assert(arguments[0] == (SELECT_ENTER | 8));
    assert(arguments[1] == 999);
    assert(arguments[2] == 999 && !command_lock && !menu_channel.lock);
    assert(supplied == 999 && !menu_channel_poll());
    puts("PASS integrated rapid selection and MCU order");
}

static void foreground(void)
{
    for (loop_mode = 0; loop_mode < 3; loop_mode++) {
        reset();
        if (loop_mode == 1) injected_reply = 0;
        if (loop_mode == 2) assert(command_enter());
        assert(!menu_select_notify(SELECT_ENTER | 3));
        assert(!menu_select_notify(4));
        input_reads = handled = idle_ticks = gif_ticks = drawn = errors = 0;
        MENU_DESC menu = {.handle = handle_input};
        assert(!menu_run(&menu));
        assert(input_reads == 12 && handled == 9 && idle_ticks == 3);
        assert(gif_ticks == 3 && drawn == 1);
        if (loop_mode == 1) {
            assert(errors == 1 && completions == 1 && command_faulted());
        } else {
            assert(!errors && completions == (loop_mode == 2 ? 1u : 2u));
            assert(!command_lock && !menu_channel.lock && !menu_channel_poll());
        }
    }
    puts("PASS integrated foreground poll and MCU completion");
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    if (!strcmp(argv[1], "rapid")) rapid_selection();
    else { assert(!strcmp(argv[1], "foreground")); foreground(); }
    return 0;
}
