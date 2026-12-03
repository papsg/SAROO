/* Adapted from paps-g d2a451fe: selected save-session regression cases.
 * Selected Saturn backup binding + actual MCU archive owner + real FatFs.
 * The host substitutes SH-2 registers/addresses and dispatches save opcodes
 * to the actual MCU save functions. The blankness counter is test-only.
 * No physical bus timing is modeled. */
#include <stdint.h>
#include <string.h>

#define SAROO_SAVE_GENERATION 1
#define SAROO_SELECTED_SAVE_TEST 1
#define COMMAND_GATE_ADDRESS (&command_lock)
#define COMMAND_READY_ADDRESS (&command_ready)
#define COMMAND_GATE_LOAD(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define COMMAND_GATE_RELEASE(p) __atomic_store_n((p), 0, __ATOMIC_RELEASE)
#define COMMAND_GATE_POISON(p) ((void)__atomic_fetch_or((p), 1, __ATOMIC_RELEASE))
#define COMMAND_GATE_READY(p) __atomic_store_n((p), 1, __ATOMIC_RELEASE)
static int host_try_lock(volatile uint8_t *p)
{ return __atomic_fetch_or(p, 0x80, __ATOMIC_ACQUIRE) == 0; }
#define command_try_lock host_try_lock
#define MENU_CHANNEL_ADDRESS (&menu_channel)
#define SELECT_ENTER 0x8000
#define SELECT_EXIT 0x4000
#define MS2TICK(ms) ((uint32_t)(ms) * 1000u)
static uint32_t get_timer(void) { return 0; }
static int timer_reached(uint32_t now, uint32_t deadline)
{ return (int32_t)(now - deadline) >= 0; }
#define SYSINFO_ADDR TEST_SAVE_SYSINFO_ADDR

int command_memcmp(void *a, void *b, int n) { return memcmp(a, b, n); }
int command_printk(char *fmt, ...) { (void)fmt; return 0; }
int printk(char *fmt, ...) { (void)fmt; return 0; }
int read_file_bounded(char *, int, int, void *, uint32_t);
extern int use_sys_bup;
#include "menu_save_owner.c"
#undef printk

const u8 test_game_id[16] = "ABCDEFGH00000001";
u32 test_work_pointer;
static unsigned selected_blank_inspections[2];
#include "game_save.c"
#include "save_journal.c"
#include "crc32.c"

/* These four opcodes are dispatched by the real MCU handler in firmware.
 * Reuse the actual file-owner functions and only model its mailbox reply. */
static void dispatch_save(void)
{
    unsigned op = mcu_command & ~SSCMD_SAVE_ACK;
    unsigned ack = mcu_command & SSCMD_SAVE_ACK;
    int result;
    if (op == SSCMD_SSAVE) result = flush_savefile();
    else if (op == SSCMD_SMEMS) result = flush_smems(mcu_argument);
    else if (op == SSCMD_LMEMS) result = load_smems(mcu_argument);
    else {
        assert(op == SSCMD_LSAVE);
        result = load_savefile((char *)(protocol_shared + 0xc7010));
    }
    mcu_argument = (u16)(-result) | ack;
    mcu_command = 0;
}

static BUPDIR selected_record(int date)
{
    BUPDIR dir = {0};
    memcpy(dir.file_name, "TEST0000001", 11);
    dir.data_size = 32;
    dir.date = date;
    dir.language = 1;
    return dir;
}

static void check_record(int dev, const BUPDIR *dir, const u8 *expected)
{
    u8 actual[32];
    assert(!bup_read(dev, dir->file_name, actual));
    assert(!memcmp(actual, expected, sizeof actual));
    assert(!bup_verify(dev, dir->file_name, (u8 *)expected));
    BUPDIR found = {0};
    assert(bup_dir(dev, dir->file_name, 1, &found) == 1);
    assert(found.date == dir->date && found.data_size == dir->data_size);
}

static void session_rejected(int dev)
{
    BUPDIR dir = selected_record(1), before = dir;
    BUPSTAT stat; memset(&stat, 0x5a, sizeof stat);
    BUPSTAT old_stat = stat;
    u8 bytes[32]; memset(bytes, 0xa5, sizeof bytes);
    u8 *shadow = malloc(sizeof test_shared); assert(shadow);
    memcpy(shadow, test_shared, sizeof test_shared);
    PendingSave pending[2]; memcpy(pending, pending_save, sizeof pending);
    unsigned reads = api_reads, writes = api_writes, sectors = disk_writes;
    unsigned commands = requests;
    assert(bup_sel_part(dev, 0) == BUP_BROKEN);
    assert(bup_stat(dev, 0, &stat) == BUP_BROKEN);
    assert(bup_read(dev, dir.file_name, bytes) == BUP_BROKEN);
    assert(!bup_dir(dev, dir.file_name, 1, &dir));
    assert(bup_verify(dev, dir.file_name, bytes) == BUP_BROKEN);
    assert(bup_write(dev, &dir, bytes, 0) == BUP_BROKEN);
    assert(bup_delete(dev, dir.file_name) == BUP_BROKEN);
    assert(bup_format(dev) == BUP_BROKEN);
    assert(!memcmp(&dir, &before, sizeof dir));
    assert(!memcmp(&stat, &old_stat, sizeof stat));
    for (unsigned i = 0; i < sizeof bytes; i++) assert(bytes[i] == 0xa5);
    assert(!memcmp(shadow, test_shared, sizeof test_shared));
    assert(!memcmp(pending, pending_save, sizeof pending));
    assert(api_reads == reads && api_writes == writes && disk_writes == sectors);
    assert(requests == commands);
    free(shadow);
}

static void cartridge_only(const u8 *data)
{
    BUPSTAT stat;
    assert(!bup_format(1));
    assert(!bup_sel_part(1, 0) && !bup_stat(1, 0, &stat));
    BUPDIR dir = selected_record(7);
    memcpy(dir.file_name, "CARTONLY001", 11);
    assert(!bup_write(1, &dir, (u8 *)data, 0));
    check_record(1, &dir, data);
    session_rejected(0);
}

static void session_case(const char *kind)
{
    BUPDIR target = selected_record(1);
    u8 first[32], second[32], changed[32];
    memset(first, 0x97, sizeof first);
    memset(second, 0x45, sizeof second);
    for (unsigned i = 0; i < sizeof changed; i++) changed[i] = first[i] ^ 0x5a;

    journal_state = JOURNAL_LEGACY;
    assert(!load_savefile((char *)key_a));
    assert(!bup_format(0));
    assert(!bup_write(0, &target, first, 0));
    if (!strcmp(kind, "workspace") || !strcmp(kind, "shadow")) {
        assert(!load_savefile((char *)key_b));
        assert(!bup_format(0));
        assert(!bup_write(0, &target, second, 0));
        assert(!load_savefile((char *)key_a));
    }
    assert(!journal_start() && journal_state == JOURNAL_READY && !journal_slot);
    if (!strcmp(kind, "legacy")) {
        archive_ack = 0; /* Model the pre-archive-command MCU capability. */
        assert(!journal_start() && journal_state == JOURNAL_LEGACY);
        BUPSTAT stat;
        assert(!bup_sel_part(0, 0) && !bup_stat(0, 0, &stat));
        check_record(0, &target, first);
        assert(!journal_select(test_game_id));
        archive_ack = SSCMD_SAVE_ACK;
        assert(!journal_start() && journal_state == JOURNAL_READY);
        session_rejected(0);
        return;
    }
    session_rejected(0);

    if (!strcmp(kind, "unselected")) {
        cartridge_only(first);
        assert(!journal_select(test_game_id));
        check_record(0, &target, first);
    } else if (!strcmp(kind, "init")) {
        u8 library[16384] = {0};
        u32 table[16] = {0};
        BUPCFG config[3] = {0};
        memset(test_shared, 0, 65536);
        bup_init(library, (u8 *)table, config);
        assert(test_work_pointer == (u32)(uintptr_t)table);
        assert(table[1] == (u32)(uintptr_t)bup_sel_part);
        assert(table[8] == (u32)(uintptr_t)bup_verify);
        assert(config[0].unit_id == 1 && config[1].unit_id == 2 && !config[2].unit_id);
        for (unsigned i = 0; i < 65536; i++) assert(!test_shared[i]);
        assert(!selected_blank_inspections[0]);
        session_rejected(0);
        cartridge_only(first);
        assert(!journal_select(test_game_id));
        u8 original_magic_byte = test_shared[0];
        test_shared[0] = 0; /* Valid control: a selected, damaged signature is inspected. */
        bup_init(library, (u8 *)table, config);
        assert(selected_blank_inspections[0] == 1);
        test_shared[0] = original_magic_byte;
        check_record(0, &target, first);
    } else {
        assert(!journal_select(test_game_id));
        if (!strcmp(kind, "empty")) {
            const u8 empty[16] = {0};
            assert(!journal_select(empty) && !journal_slot);
            session_rejected(0);
            cartridge_only(first);
            assert(!journal_select(test_game_id));
            check_record(0, &target, first);
        } else if (!strcmp(kind, "null") || !strcmp(kind, "null-pending")) {
            if (!strcmp(kind, "null-pending")) {
                target.date++;
                selected_journal_reply_loss = 1;
                assert(bup_write(0, &target, changed, 0) == BUP_BROKEN);
                assert(!selected_journal_reply_loss && journal_state == JOURNAL_RECOVER);
            }
            assert(journal_select(NULL) == BUP_BROKEN);
            session_rejected(0);
            session_rejected(1);
            assert(!journal_start());
            session_rejected(0);
            assert(!journal_select(test_game_id));
            check_record(0, &target, !strcmp(kind, "null-pending") ? changed : first);
        } else {
            assert(!strcmp(kind, "workspace") || !strcmp(kind, "shadow"));
            target.date++;
            selected_journal_reply_loss = 1;
            assert(bup_write(0, &target, changed, 0) == BUP_BROKEN);
            assert(!selected_journal_reply_loss && journal_state == JOURNAL_RECOVER);
            u8 *alias = !strcmp(kind, "workspace") ? JOURNAL_WORK : test_shared + 128;
            memcpy(alias, key_b, 16);
            assert(!journal_select(alias));
            assert(journal_slot == 3 * 65536 && !memcmp(journal_key, key_b, 16));
            BUPDIR original = target; original.date--;
            check_record(0, &original, second);
            assert(!journal_select(test_game_id));
            check_record(0, &target, changed);
        }
    }
}

int main(int argc, char **argv)
{
    assert(argc == 4);
    disk = fopen(argv[1], "r+b"); assert(disk); fault = "none";
    int exfat = !strcmp(argv[2], "exfat");
    assert(exfat || !strcmp(argv[2], "fat32"));
    BYTE work[32768];
    MKFS_PARM options = {.fmt=(exfat ? FM_EXFAT : FM_FAT32) | FM_SFD,
                         .n_fat=1, .au_size=exfat ? 4096 : 512};
    assert(!f_mkfs("0:", &options, work, sizeof work));
    FATFS fs; assert(!f_mount(&fs, "0:", 1));
    initialize(); require_lock = 1;
    protocol_shared = malloc(0x1000000); assert(protocol_shared);
    test_save_sysinfo[6] = ARCHIVE_IO_VERSION; latch();
    save_ack = file_ack = archive_ack = SSCMD_SAVE_ACK;
    session_case(argv[3]);
    require_lock = 0;
    assert(!f_close(&ss_fp) && !f_close(&sm_fp) && !f_mount(NULL, "0:", 0));
    assert(!fclose(disk));
    free(protocol_shared); free(slot_before); free(mems_before);
    printf("PASS selected real-FatFs session %s %s\n", argv[2], argv[3]);
    return 0;
}
