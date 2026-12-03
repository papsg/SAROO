/* Adapted from paps-g 5b7729cc: selected menu channel and save binding run
 * against actual MCU save functions and real host FatFs. Disc parse/service
 * and the mailbox peer are explicit host boundaries. */
#define SAROO_SELECTED_LAUNCH_TEST 1
#include "mcu_save_selected.c"

static int media_kind, media_failure, media_calls, media_index, unload_calls;
static int lookup_failure;
static int next_disc = -1, mounted_disc = -1;
static u8 disc_removed;
static char mdisc_str[32], path_str[64];
static int disc_path[4];
static int sector_delay, play_delay, pend_delay;
static int sector_delay_force = -1, play_delay_force = -1, pend_delay_force = -1;
static FIL launch_track;
#define STAT_PAUSE 2

static int game_dir(int index, char *directory)
{
    assert(index >= 0 && index < 2);
    media_calls++; media_index = index;
    if (media_failure) return -1;
    strcpy(directory, "/SAROO/ISO");
    return 0;
}
static int find_cue_iso(char *directory, char *name)
{
    assert(!strcmp(directory, "/SAROO/ISO"));
    strcpy(name, "/SAROO/ISO/TEST.ISO");
    return 2;
}
static int pause_disc(void) { return 0; }
static int unload_disc(void)
{
    unload_calls++;
    if (launch_track.obj.fs) assert(!f_close(&launch_track));
    mounted_disc = -1;
    return 0;
}
static int parse_cue(char *name, u8 *preview) { (void)name; (void)preview; return 0; }
static int parse_iso(char *name)
{
    u8 ip[256] = {0}; UINT count;
    assert(!strcmp(name, "/SAROO/ISO/TEST.ISO"));
    if (!media_kind) {
        memcpy(ip, "SEGA SEGASATURN ", 16);
        memcpy(ip + 0x20, media_index ? key_b : key_a, 16);
    }
    FIL writer;
    assert(!f_open(&writer, name, FA_WRITE | FA_CREATE_ALWAYS));
    assert(!f_write(&writer, ip, sizeof ip, &count) && count == sizeof ip);
    assert(!f_close(&writer));
    assert(!f_open(&launch_track, name, FA_READ));
    cdb.tracks[0].fp = &launch_track;
    cdb.tracks[0].mode = media_kind ? 3 : 1;
    cdb.tracks[0].sector_size = 2048;
    cdb.tracks[0].file_offset = 0;
    return 0;
}
static int parse_config(char *name, char *key) { (void)name; (void)key; return 0; }
static int find_disc(char *name) { (void)name; return -1; }
static void set_status(int status) { (void)status; }
static int sector_overlay_mount_checked(const char *key, int checked)
{ (void)key; (void)checked; return 0; }
static int sector_overlay_action(void) { return 0; }
static void sector_overlay_publish_handoff(void) {}
#include "load-disc.inc"

static void dispatch_media(void)
{
    unsigned op = mcu_command & ~SSCMD_SAVE_ACK;
    unsigned ack = mcu_command & SSCMD_SAVE_ACK;
    int result;
    if (op == SSCMD_STARTUP) result = 0;
    else if (mcu_argument == 0xffff) result = unload_disc();
    else result = load_disc(mcu_argument, op == SSCMD_ROMDISC ? 7 :
                                          op == SSCMD_FIRSTDISC ? 3 : 1);
    if (!result && lookup_failure && op != SSCMD_STARTUP) {
        fault = "read-error"; fault_target = 0; fault_nth = 1;
        fault_seen = 0; armed = 1;
    }
    mcu_argument = (u16)result | ack;
    mcu_command = 0;
}

static void launch_case(const char *kind)
{
    journal_state = JOURNAL_LEGACY;
    assert(!load_savefile((char *)key_a));
    save_ack = file_ack = archive_ack = SSCMD_SAVE_ACK;
    menu_channel_init(1);
    assert(!menu_request(SSCMD_STARTUP, 0));
    assert(!menu_request(SSCMD_LOADDISC, 0));
    assert(journal_state == JOURNAL_READY && journal_slot == 65536);
    assert(ss_index == 1 && !memcmp(journal_key, key_a, 16));
    assert(media_calls == 1);
    if (!strcmp(kind, "busy")) {
        assert(command_enter());
        assert(menu_request(SSCMD_LOADDISC, 1) == -16);
        assert(media_calls == 1 && journal_slot == 65536);
        assert(command_leave());
        goto complete;
    }
    if (!strcmp(kind, "capability")) {
        u16 *capabilities[] = {&save_ack, &file_ack, &archive_ack};
        for (unsigned i = 0; i < 3; i++) {
            *capabilities[i] = 0;
            assert(menu_request(SSCMD_LOADDISC, 1) == -12);
            assert(media_calls == 1 && journal_slot == 65536);
            *capabilities[i] = SSCMD_SAVE_ACK;
        }
        goto complete;
    }
    if (!strcmp(kind, "pending-write0") || !strcmp(kind, "pending-write1")) {
        unsigned dev = kind[strlen(kind) - 1] - '0';
        assert(dev < 2);
        pending_save[dev].state = SAVE_WRITING;
        assert(menu_request(SSCMD_LOADDISC, 1) == -2);
        assert(pending_save[dev].state == SAVE_WRITING);
        assert(media_calls == 1 && journal_slot == 65536);
        pending_save[dev].state = 0;
        goto complete;
    }
    if (!strncmp(kind, "pending-commit", 14)) {
        unsigned dev = kind[strlen(kind) - 1] - '0';
        int fail = strstr(kind, "failure") != NULL;
        assert(dev < 2);
        BUPDIR record = selected_record(1);
        u8 original[32], changed[32];
        memset(original, 0x97, sizeof original);
        memset(changed, 0x45, sizeof changed);
        assert(!bup_format(dev));
        assert(!bup_write(dev, &record, original, 0));
        FIL *other = dev ? &ss_fp : &sm_fp;
        FSIZE_t other_size = f_size(other);
        u8 *other_before = read_archive(other);
        record.date++;
        selected_journal_reply_loss = 1;
        assert(bup_write(dev, &record, changed, 0) == BUP_BROKEN);
        assert(!selected_journal_reply_loss && journal_state == JOURNAL_RECOVER);
        if (fail) {
            fault = "write-error"; fault_target = dev; fault_nth = 1;
            fault_seen = 0; armed = 1;
            assert(menu_request(SSCMD_LOADDISC, 1) == -2);
            assert(media_calls == 1 && hits == 1);
            armed = 0;
        }
        assert(!menu_request(SSCMD_LOADDISC, 1));
        assert(journal_state == JOURNAL_READY && journal_slot == 3 * 65536);
        assert(!pending_save[dev].state);
        assert(!menu_request(SSCMD_LOADDISC, 0));
        assert(journal_slot == 65536);
        check_record(dev, &record, changed);
        assert(f_size(other) == other_size);
        u8 *other_after = read_archive(other);
        assert(!memcmp(other_before, other_after, other_size));
        free(other_before); free(other_after);
        goto complete_no_archive_compare;
    }
    if (!strcmp(kind, "lookup-failure")) lookup_failure = 1;
    if (!strcmp(kind, "audio")) media_kind = 1;
    if (!strcmp(kind, "failed")) media_failure = 1;
    int result;
    if (!strcmp(kind, "physical")) result = menu_load_save((const u8 *)key_b);
    else result = menu_request(SSCMD_LOADDISC,
                               !strcmp(kind, "stop") ? 0xffff : 1);
    if (lookup_failure) {
        assert(result == -2 && hits == 1);
        assert(journal_state == JOURNAL_RECOVER && journal_slot == ~0u);
        assert(!memcmp(journal_key, key_b, 16) && ss_index == 3);
        armed = lookup_failure = 0;
        assert(!menu_request(SSCMD_LOADDISC, 1));
        assert(journal_state == JOURNAL_READY && journal_slot == 3 * 65536);
        assert(!memcmp(journal_key, key_b, 16));
    } else if (media_failure) {
        assert(result == -1 && !journal_slot && !journal_key[0]);
        assert(ss_index == 1);
    } else if (media_kind || !strcmp(kind, "stop")) {
        assert(!result && !journal_slot && !journal_key[0]);
        assert(ss_index == 1);
    } else {
        assert(!result && journal_state == JOURNAL_READY);
        assert(journal_slot == 3 * 65536 && ss_index == 3);
        assert(!memcmp(journal_key, key_b, 16));
        assert(!memcmp((u8 *)test_save_sysinfo + 0x1c, key_b, 16));
    }
    if (media_kind || !strcmp(kind, "stop") || media_failure) {
        for (unsigned i = 0; i < 16; i++)
            assert(!((u8 *)test_save_sysinfo)[0x1c + i]);
    }
complete:
    assert_archives(slot_before, slot_size, mems_before);
complete_no_archive_compare:
    assert(!command_lock && !menu_channel.lock);
}

#ifndef SAROO_SELECTED_ROM_TEST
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
    assert(!f_mkdir("/SAROO/ISO"));
    launch_case(argv[3]);
    require_lock = 0;
    if (launch_track.obj.fs) assert(!f_close(&launch_track));
    assert(!f_close(&ss_fp) && !f_close(&sm_fp) && !f_mount(NULL, "0:", 0));
    assert(!fclose(disk));
    free(protocol_shared); free(slot_before); free(mems_before);
    printf("PASS selected launch %s %s\n", argv[2], argv[3]);
    return 0;
}
#endif
