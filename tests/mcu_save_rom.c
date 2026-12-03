/* Adapted from paps-g b57a578a: a staged companion ROM shares the real
 * FatFs command path with selected save binding before its late copy. BIOS,
 * fixed address mappings, hardware commands and final jumps are host seams. */
#define SAROO_SELECTED_ROM_TEST 1
#include "mcu_save_launch.c"

#define ROM_TEST_TMP_ADDR 0x220c7000u
static u8 rom_ip[0x100000];
static int rom_kind, rom_failure, rom_reads, rom_copies, rom_boots, rom_installs;
int use_sys_bup;
static int no_game_patches, skip_patch, need_bup, use_sys_load, disc_type;
static const char *rom_name;

static void *rom_bus(u32 address, unsigned size)
{
    assert(size && size <= 0x1000000u);
    if (address >= 0x22000000u && address - 0x22000000u <= 0x1000000u - size)
        return protocol_shared + (address - 0x22000000u);
    if (address >= 0x02000000u && address - 0x02000000u <= 0x1000000u - size)
        return protocol_shared + (address - 0x02000000u);
    assert(size <= sizeof rom_ip && address >= 0x06000000u &&
           address - 0x06000000u <= sizeof rom_ip - size);
    return rom_ip + (address - 0x06000000u);
}

#undef REG32
#undef REG16
#define REG32(address) (*(u32 *)rom_bus((u32)(address), 4))
#define REG16(address) (*(u16 *)rom_bus((u32)(address), 2))

static u8 rom_byte(unsigned index) { return (u8)(index * 17u + (index >> 11)); }
static int rom_read_file(char *name, int offset, int size, void *destination)
{
    assert(!strcmp(name, rom_name) && !offset && size == 0x200000);
    rom_reads++;
    return read_file(name, offset, size,
                     rom_bus((u32)(uintptr_t)destination, (unsigned)size));
}
static void card_init(void) { rom_installs++; }
static void rom_entered(void) { rom_boots++; }
static void (*rom_jump(int address))(void)
{
    assert(address == (rom_kind == 2 ? 0x06002222 : 0x06002048));
    return rom_entered;
}
static void copy_and_go(int address);
#include "rom-source.inc"
static void copy_and_go(int address) { rom_copies++; jump_copy_code(address); }

static int cdblock_off(void) { return 0; }
static int my_bios_loadcd_init(void) { return 0; }
static int my_bios_loadcd_read(void)
{
    const char *id = rom_kind == 2 ? "T-13308G" :
                     rom_kind == 1 ? "T-3101G" : "MK-81088";
    memset(rom_ip, 0, sizeof rom_ip);
    memcpy(rom_bus(0x06002020, 16), id, strlen(id));
    REG32(0x06002e28) = 0x0607cd80;
    REG32(0x06002fb4) = 0x06004000;
    return 0;
}
static int bios_loadcd_read(void) { return 0x8000; }
static void my_cdplayer(void) { assert(0); }
static int overlay_prepare_rom(int virtual_disc) { (void)virtual_disc; return 0; }
static int cdc_change_dir(int a, int b) { assert(!a && b == 0xffffff); return 0; }
static int cdc_read_file(int a, int b, int c)
{ assert(!a && b == 2 && !c); return 0; }
static void read_1st(void) {}
static int cdc_read_sector(void) { return 0; }
static void pad_suspend(void) {}
static void pad_resume(void) {}

static int rom_bios_boot(void)
{
    u8 *staged = rom_bus(ROM_IMAGE_ADDR, ROM_IMAGE_SIZE);
    for (unsigned i = 0; i < ROM_IMAGE_SIZE; i++) assert(staged[i] == rom_byte(i));
    if (disc_type > 0 && !use_sys_bup) {
        assert(journal_state == JOURNAL_READY && ss_index > 0);
        assert(journal_slot == (unsigned)ss_index * 65536);
        assert(!memcmp(journal_key, rom_ip + 0x2020, 16));
    }
    if (rom_kind == 2) ULTRAMAN_patch(); else kof95_handle();
    assert(rom_copies == 1 && rom_boots == 1 && rom_installs == 1);
    u8 *copied = rom_bus(0x22000000u, ROM_IMAGE_SIZE);
    for (unsigned i = 0; i < ROM_IMAGE_SIZE; i++) assert(copied[i] == rom_byte(i));
    return 0;
}
#include "rom-boot.inc"

static void make_rom_file(int failure)
{
    if (failure == 1) return;
    FIL file; UINT count; u8 block[4096];
    unsigned length = failure == 2 ? 0x1fffff : 0x200000;
    assert(!f_open(&file, rom_name, FA_WRITE | FA_CREATE_ALWAYS));
    for (unsigned offset = 0; offset < length;) {
        unsigned size = length - offset;
        if (size > sizeof block) size = sizeof block;
        for (unsigned i = 0; i < size; i++) block[i] = rom_byte(offset + i);
        assert(!f_write(&file, block, size, &count) && count == size);
        offset += size;
    }
    assert(!f_close(&file));
}

static void rom_case(int type)
{
    memset(protocol_shared, 0xa5, 0x1000000);
    journal_state = JOURNAL_LEGACY;
    assert(!load_savefile((char *)key_a));
    save_ack = file_ack = archive_ack = SSCMD_SAVE_ACK;
    menu_channel_init(1);
    assert(!menu_request(SSCMD_STARTUP, 0));
    assert(!menu_request(SSCMD_LOADDISC, 0));
    assert(journal_slot == 65536 && ss_index == 1);
    if (!(type & 0x7f)) {
        assert(!menu_request(SSCMD_LOADDISC, 1));
        assert(journal_slot == 3 * 65536 && ss_index == 3);
    }
    if (rom_failure == 3) {
        BUPDIR record = selected_record(1);
        u8 original[32], changed[32];
        memset(original, 0x97, sizeof original);
        memset(changed, 0x45, sizeof changed);
        assert(!bup_format(0));
        assert(!bup_write(0, &record, original, 0));
        record.date++;
        selected_journal_reply_loss = 1;
        assert(bup_write(0, &record, changed, 0) == BUP_BROKEN);
        assert(journal_state == JOURNAL_RECOVER);
        fault = "write-error"; fault_target = 0; fault_nth = 1;
        fault_seen = 0; armed = 1;
    }
    make_rom_file(rom_failure);
    int result = bios_cd_cmd(type);
    for (unsigned i = 0x400000; i < 0x800000; i++)
        assert(protocol_shared[i] == 0xa5);
    assert(rom_reads == 1);
    if (rom_failure) {
        assert(result < 0 && !rom_copies && !rom_boots && !rom_installs);
        if (rom_failure == 3) {
            assert(hits == 1 && journal_state == JOURNAL_RECOVER);
            u8 *staged = rom_bus(ROM_IMAGE_ADDR, ROM_IMAGE_SIZE);
            for (unsigned i = 0; i < ROM_IMAGE_SIZE; i++)
                assert(staged[i] == rom_byte(i));
            armed = 0;
            u8 *saved = read_archive(&sm_fp);
            assert(!memcmp(saved, mems_before, mems_size));
            free(saved);
            assert(!journal_start() && !journal_select((const u8 *)key_a));
            BUPDIR recovered = selected_record(2);
            u8 changed[32]; memset(changed, 0x45, sizeof changed);
            check_record(0, &recovered, changed);
            saved = read_archive(&ss_fp);
            assert(!memcmp(saved + 3 * 65536, slot_before + 3 * 65536, 65536));
            free(saved);
        } else assert_archives(slot_before, slot_size, mems_before);
    } else {
        assert(!result && rom_copies == 1 && rom_boots == 1 && rom_installs == 1);
        assert(f_size(&ss_fp) >= slot_size && f_size(&sm_fp) == mems_size);
        u8 *saved = read_archive(&ss_fp);
        assert(!memcmp(saved + 65536, slot_before + 65536, 65536));
        free(saved);
        saved = read_archive(&sm_fp);
        assert(!memcmp(saved, mems_before, mems_size));
        free(saved);
    }
    assert(!command_lock && !menu_channel.lock);
}

int main(int argc, char **argv)
{
    assert(argc == 6);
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
    assert(!f_mkdir("/SAROO/ISO"));
    rom_kind = atoi(argv[3]); int type = atoi(argv[4]); rom_failure = atoi(argv[5]);
    assert(rom_kind >= 0 && rom_kind < 3 && rom_failure >= 0 && rom_failure < 4);
    rom_name = rom_kind == 2 ? "/SAROO/ISO/ULTRAMAN.BIN" : "/SAROO/ISO/KOF95.BIN";
    rom_case(type);
    require_lock = 0;
    if (launch_track.obj.fs) assert(!f_close(&launch_track));
    assert(!f_close(&ss_fp) && !f_close(&sm_fp) && !f_mount(NULL, "0:", 0));
    assert(!fclose(disk));
    free(protocol_shared); free(slot_before); free(mems_before);
    printf("PASS selected ROM/save %s %d %d %d\n",
           argv[2], rom_kind, type, rom_failure);
    return 0;
}
