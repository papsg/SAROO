/* Adapted from paps-g dfa2f1d1054fe24b3b09e3e33f08e80f35fa7fd1.
 * Actual MCU dispatch and Saturn command admission across a modeled Saturn
 * reset. The MCU keeps running; only the Saturn registers/client state reset.
 * Service bodies and bus scheduling are fixtures, not physical timing proof. */
#include "restart-mcu.inc"
#undef SS_CMD
#define SS_CMD command_value
#define COMMAND_GATE_ADDRESS (&command_lock)
#define COMMAND_READY_ADDRESS (&command_ready)
#define COMMAND_GATE_READY(p) __atomic_store_n((p), 1, __ATOMIC_RELEASE)
#define COMMAND_GATE_RELEASE(p) __atomic_store_n((p), 0, __ATOMIC_RELEASE)
#define COMMAND_GATE_LOAD(p) __atomic_load_n((p), __ATOMIC_RELAXED)
#define COMMAND_GATE_POISON(p) ((void)__atomic_fetch_or((p), 1, __ATOMIC_RELEASE))
static int command_try_lock(volatile u8 *p)
{ return __atomic_fetch_or(p, 0x80, __ATOMIC_ACQUIRE) == 0; }
static void file_cache_purge(u32 a, u32 n, int mirrored)
{ (void)a; (void)n; (void)mirrored; }
#include "command_gate.c"

static unsigned reset_at, reset_events, admitted, register_reads;
static int reset_on_capture;
static int late_publish;
static char original[sizeof scratch];

static void publish_write(void)
{
    memset(scratch, 0x5a, sizeof scratch);
    request_argument = argument = 0x4321;
    command_value = SSCMD_FILEWR | SSCMD_SAVE_ACK;
}

static void late_log(void)
{
    if (late_publish) {
        late_publish = 0;
        publish_write();
    }
}

static void fresh_client(void)
{
    command_lock = 0;
#if HAS_BOOT_GUARD
    command_ready = 0;
#endif
}

static void reset_and_try(void)
{
    reset_events++;
    /* Front-panel Reset is an NMI/BIOS restart. It clears this Saturn client's
     * BSS but does not clear the cartridge FPGA command or argument registers. */
    u16 command_before = command_value, argument_before = argument;
    fresh_client();
    if (command_enter()) {
        admitted++;
        /* A newly booted client may now reuse the request/payload and publish
         * another operation. The old MCU handler has not returned yet. */
        publish_write();
        command_leave();
    }
    if (!admitted) {
        assert(command_value == command_before);
        assert(argument == argument_before);
        assert(command_boot_pending());
    }
}

static void restart_probe(unsigned id)
{
    if (id == reset_at && !reset_events) reset_and_try();
}

static u16 *mcu_wire(void)
{
    if (!register_reads++ && reset_on_capture) reset_and_try();
    return &command_value;
}

static void reset_case(unsigned opcode, unsigned stage)
{
    fresh_client();
    /* Each operation starts with a live reader cache. Earlier cases may
     * retire it, so reestablish the pre-pause state for this case. */
    buf_fad_start = buf_fad_end = buf_fad_size = 99;
    memset(sysinfo, 0, sizeof sysinfo);
    memset(scratch, 0xa5, sizeof scratch);
    scratch[sizeof scratch - 1] = 0; /* Valid maximum-length PRINTF request. */
    memcpy(original, scratch, sizeof original);
    reset_at = stage; reset_on_capture = !stage;
    reset_events = admitted = register_reads = count = 0;
    first_pcm = second_pcm = -2;
    command_value = opcode; argument = 0;
    ss_cmd_handle();
    printf("opcode=%u stage=%u reset=%u admitted=%u command=%u payload_changed=%d ready=%u\n",
           opcode, stage, reset_events, admitted, command_value,
           memcmp(original, scratch, sizeof original) != 0, command_ready);
    fflush(stdout);
    assert(reset_events == 1 && !admitted);
    assert(!memcmp(original, scratch, sizeof original));
    assert(!command_value && !command_lock && !command_boot_pending());
    /* No MCU reset, remount, retry copy or new buffer is needed: retirement
     * permits the new client to acquire its first lease normally. */
    assert(command_enter()); command_leave();
}

static void startup_fence(void)
{
    fresh_client(); command_value = 0; argument = 0x4321;
    assert(command_enter()); command_leave();
    assert(command_ready && !command_boot_pending());

    fresh_client(); command_value = SSCMD_FILEWR | SSCMD_SAVE_ACK;
    assert(!command_enter());
    assert(!command_ready && command_boot_pending());
    assert(command_value == (SSCMD_FILEWR | SSCMD_SAVE_ACK));
    command_value = 0;
    assert(command_enter()); command_leave();
    assert(command_ready && !command_boot_pending());

    /* A same-session live lease remains ordinary contention, not a boot drain. */
    fresh_client(); command_value = 0;
    assert(command_enter() && command_ready);
    assert(!command_boot_pending());
    command_leave();
    puts("PASS persistent command startup fence and ordinary admission");
}

static void late_interrupt(void)
{
    for (unsigned before_capture = 0; before_capture < 2; before_capture++) {
        fresh_client(); command_value = argument = 0;
        reset_at = UINT32_MAX; reset_on_capture = 0;
        reset_events = admitted = register_reads = count = 0;
        assert(command_enter());
        /* The old interrupt starts after the new client observes idle. It
         * either sees the complete new command, or sees zero and logs while
         * the new client publishes. Neither case loses the new request. */
        late_publish = !before_capture;
        if (before_capture) publish_write();
        ss_cmd_handle();
        if (!before_capture) {
            assert(!count && command_value == (SSCMD_FILEWR | SSCMD_SAVE_ACK));
            assert(argument == 0x4321);
            ss_cmd_handle();
        }
        assert(count == 1 && events[0] == 7 && !command_value);
        assert(argument == SSCMD_SAVE_ACK);
        for (unsigned i = 0; i < sizeof scratch; i++) assert(scratch[i] == 0x5a);
        assert(command_leave());
    }
    puts("PASS pending interrupt and new publication orderings");
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    if (!strcmp(argv[1], "phases")) { startup_fence(); return 0; }
    if (!strcmp(argv[1], "late")) { late_interrupt(); return 0; }
    if (!strcmp(argv[1], "write")) {
        reset_case(SSCMD_FILEWR | SSCMD_SAVE_ACK, 7);
        puts("PASS file-write reset cut");
        return 0;
    }
    if (!strcmp(argv[1], "capture")) {
        reset_case(SSCMD_FILEWR | SSCMD_SAVE_ACK, 0);
    } else {
        assert(!strcmp(argv[1], "active"));
        const unsigned operations[][2] = {
            {1, 1}, {0x21, 1}, {6, 6}, {0x26, 6}, {7, 7}, {0x27, 7},
            {9, 9}, {0x29, 9}, {10, 10}, {0x2a, 10},
            {11, 11}, {0x2b, 11}, {12, 12}, {0x2c, 12},
            {0x2d, 21}, {0x2e, 14}, {0x36, 54}, {0x37, 55}
        };
        for (unsigned i = 0; i < sizeof operations / sizeof operations[0]; i++)
            reset_case(operations[i][0], operations[i][1]);
    }
    puts("PASS command restart ownership");
    return 0;
}
