/* Test-only synchronous journal file and primary-archive owners. The allocator,
 * planner, record core and runtime are the public production C sources. */
#define main original_resize_main
#include "firmware_save_resize.c"
#undef main

#ifdef SAROO_SAVE_GENERATION
/* Only the command gate and external transports are modeled here. The menu
 * allocator, journal binding, public backup entries and record core are the
 * actual production sources compiled with the staged integration enabled. */
static int model_lease, model_busy, model_fault, model_leaves;
static int inject_diagnostic_fault;

int command_enter(void)
{
    if (model_busy || model_lease || model_fault) return 0;
    model_lease = 1;
    return 1;
}
int backup_enter(void) { return command_enter(); }
int command_leave(void)
{
    assert(model_lease);
    model_leaves++;
    if (model_fault) return 0;
    model_lease = 0;
    return 1;
}
int command_faulted(void) { return model_fault; }
void command_fault(void) { model_fault = 1; }
int command_reply(int tag, int minimum, int maximum)
{
    (void)tag; (void)minimum; (void)maximum;
    assert(model_lease || journal_state == JOURNAL_LEGACY);
    return test_arg;
}
int command_printk(char *fmt, ...)
{
    (void)fmt;
    if (inject_diagnostic_fault) {
        assert(model_lease);
        command_fault();
        return -2;
    }
    return 0;
}
int printk(char *fmt, ...) { (void)fmt; return 0; }
int command_memcmp(void *left, void *right, int count)
{ return memcmp(left, right, (size_t)count); }
#endif

const u8 test_game_id[16] = "TESTGAME00000001";
_Alignas(8) u8 test_work[0x100 + SJ_WRITE_BYTES];
static u8 journal_disk[SJ_MAX_BYTES];
static unsigned journal_size, journal_exists, journal_writes, primary_writes;
static int fail_body, fail_header_reply, fail_apply, fail_partial;
#ifdef SAROO_SAVE_GENERATION
static int nested_probe_enabled;
static unsigned nested_probes;

/* Adapted from paps-g e4fe5cff: every public backup entry must refuse a
 * nested request before it can touch caller output or the owned transports. */
static void probe_nested_backup(void)
{
    if (!nested_probe_enabled) return;
    assert(model_lease && !model_fault);
    BUPDIR dir = directory("NESTED00001", 1), copy = dir;
    BUPSTAT stat; memset(&stat, 0xa5, sizeof stat);
    u8 bytes[64]; memset(bytes, 0x5a, sizeof bytes);
    unsigned before_journal = journal_writes, before_primary = primary_writes;
    int before_state = journal_state;
    int before_arg = test_arg;
    for (int dev = 0; dev < 2; dev++) {
        assert(bup_sel_part(dev, 0) == BUP_BROKEN);
        assert(bup_format(dev) == BUP_BROKEN);
        assert(bup_stat(dev, 0, &stat) == BUP_BROKEN);
        assert(bup_write(dev, &dir, bytes, 0) == BUP_BROKEN);
        assert(bup_read(dev, dir.file_name, bytes) == BUP_BROKEN);
        assert(bup_delete(dev, dir.file_name) == BUP_BROKEN);
        assert(bup_dir(dev, dir.file_name, 1, &dir) == 0);
        assert(bup_verify(dev, dir.file_name, bytes) == BUP_BROKEN);
    }
    assert(save_command(SSCMD_SSAVE, 0) == BUP_BROKEN);
    assert(journal_start() == BUP_BROKEN);
    assert(journal_select((const u8 *)"TESTGAME00000001") == BUP_BROKEN);
    bup_init(bytes, bytes, bytes);
    assert(!memcmp(&dir, &copy, sizeof dir));
    for (unsigned i = 0; i < sizeof stat; i++) assert(((u8 *)&stat)[i] == 0xa5);
    for (unsigned i = 0; i < sizeof bytes; i++) assert(bytes[i] == 0x5a);
    assert(test_arg == before_arg && journal_state == before_state);
    assert(journal_writes == before_journal && primary_writes == before_primary);
    assert(model_lease);
    nested_probes++;
}
#endif

int read_file_bounded(char *name, int offset, int size, void *data, u32 capacity)
{
    assert(!strcmp(name, JOURNAL_FILE));
    assert(offset >= 0 && size >= 0 && (u32)size <= capacity);
    if (!journal_exists) return -4; /* FR_NO_FILE */
    unsigned pos = offset, count = size;
    if (pos >= journal_size) return 0;
    if (count > journal_size - pos) count = journal_size - pos;
    memcpy(data, journal_disk + pos, count);
    return count;
}

int write_file(char *name, int offset, int size, void *data)
{
    assert(!strcmp(name, JOURNAL_FILE));
    assert(size > 0 && size <= SJ_WRITE_BYTES && data);
    if (fail_body && offset == -1) { fail_body = 0; return -1; }
    if (offset == -1) { journal_size = 0; journal_exists = 1; offset = 0; }
    assert(offset >= 0 && (unsigned)offset <= SJ_MAX_BYTES - (unsigned)size);
    memcpy(journal_disk + offset, data, size);
    if (journal_size < (unsigned)offset + (unsigned)size)
        journal_size = offset + size;
    journal_writes++;
    if (fail_header_reply && !offset && size == SJ_HEADER_BYTES &&
        !memcmp(data, "SJR1", 4)) {
        fail_header_reply = 0;
        return -1; /* Durable publication, reply lost. */
    }
    return size;
}

int archive_find_slot(const u8 *key, void *workspace, u32 capacity)
{
    (void)workspace;
    assert(capacity >= 512 && capacity <= SJ_WRITE_BYTES);
    return key && !memcmp(key, test_game_id, 16) ? 65536 : -4;
}

int archive_command(unsigned device, u32 offset, void *data, int length)
{
    assert(device <= 1);
    if (!length) { assert(!offset && !data); return 0; }
    unsigned size = length < 0 ? -length : length;
    assert(size <= SJ_WRITE_BYTES && data);
    u8 *disk;
    unsigned extent;
    if (device) { disk = mems_disk; extent = sizeof(mems_disk); }
    else {
        assert(offset >= 65536);
        offset -= 65536;
        disk = slot_disk;
        extent = sizeof(slot_disk);
    }
    assert(offset <= extent && size <= extent - offset);
    if (length < 0) {
        if (fail_apply) { fail_apply = 0; return -1; }
        if (fail_partial) {
            fail_partial = 0;
            memcpy(disk + offset, data, size / 2);
            primary_writes++;
            return -1;
        }
        memcpy(disk + offset, data, size);
        primary_writes++;
    } else memcpy(data, disk + offset, size);
    return size;
}

#ifdef SAROO_SAVE_GENERATION
int read_file_bounded_owned(char *name, int offset, int size, void *data, u32 capacity)
{ assert(model_lease); probe_nested_backup(); return read_file_bounded(name, offset, size, data, capacity); }
int write_file_owned(char *name, int offset, int size, void *data)
{ assert(model_lease); probe_nested_backup(); return write_file(name, offset, size, data); }
int archive_find_slot_owned(const u8 *key, void *workspace, u32 capacity)
{ assert(model_lease); probe_nested_backup(); return archive_find_slot(key, workspace, capacity); }
int archive_command_owned(unsigned device, u32 offset, void *data, int length)
{ assert(model_lease); probe_nested_backup(); return archive_command(device, offset, data, length); }
#endif

static int operation(int dev, const char *change, BUPDIR *dir, u8 *bytes)
{
#ifdef SAROO_SAVE_GENERATION
    if (!strcmp(change, "delete")) return bup_delete(dev, dir->file_name);
    if (!strcmp(change, "format")) return bup_format(dev);
    return bup_write(dev, dir, bytes, 0);
#else
    if (!strcmp(change, "delete")) return sro_bup_delete(dev, dir->file_name);
    if (!strcmp(change, "format")) return sro_bup_format(dev);
    return sro_bup_write(dev, dir, bytes, 0);
#endif
}

static void baseline(int dev, const char *change, BUPDIR *dir, u8 *bytes,
                     u8 *before_slot, u8 *before_mems,
                     u8 *expected_slot, u8 *expected_mems)
{
    journal_state = JOURNAL_LEGACY;
    initialize();
#ifdef SAROO_NATIVE_INTERNAL_BACKUP
    if (!dev && !strcmp(change, "format")) {
        /* Format must clear the complete 64 KiB transport slot, including
         * bytes beyond native device-0's reported 32 KiB capacity. */
        memset(test_shared + 32768, 0xa5, 32768);
        memcpy(slot_disk, test_shared, sizeof(slot_disk));
    }
#endif
    BUPDIR neighbor = directory("KEEP0000001", 32);
    u8 *keep = payload(32, 7);
    assert(sro_bup_write(dev, &neighbor, keep, 0) == 0);
    if (strcmp(change, "new")) {
        BUPDIR old = directory("TEST0000001", 8192);
        u8 *old_data = payload(8192, 3);
        assert(sro_bup_write(dev, &old, old_data, 0) == 0);
        free(old_data);
    }
    reload_model();
    memcpy(before_slot, slot_disk, sizeof(slot_disk));
    memcpy(before_mems, mems_disk, sizeof(mems_disk));
    assert(operation(dev, change, dir, bytes) == 0);
#ifdef SAROO_NATIVE_INTERNAL_BACKUP
    if (!dev && !strcmp(change, "format"))
        for (unsigned i = 32768; i < sizeof(slot_disk); i++)
            assert(slot_disk[i] == 0);
#endif
    memcpy(expected_slot, slot_disk, sizeof(slot_disk));
    memcpy(expected_mems, mems_disk, sizeof(mems_disk));
    memcpy(slot_disk, before_slot, sizeof(slot_disk));
    memcpy(mems_disk, before_mems, sizeof(mems_disk));
    reload_model();
    free(keep);
}

static void exercise(int dev, int size, const char *change, const char *failure)
{
    u8 *before_slot = malloc(sizeof(slot_disk)), *before_mems = malloc(sizeof(mems_disk));
    u8 *expected_slot = malloc(sizeof(slot_disk)), *expected_mems = malloc(sizeof(mems_disk));
    assert(before_slot && before_mems && expected_slot && expected_mems);
    BUPDIR target = directory(!strcmp(change, "new") ? "NEW00000001" : "TEST0000001", size);
    target.date++;
    memcpy(target.comment, "Chapter 2 ", 10);
    target.language = 2;
    u8 *bytes = payload(size, 71);
    baseline(dev, change, &target, bytes, before_slot, before_mems,
             expected_slot, expected_mems);
    journal_exists = journal_size = journal_writes = primary_writes = 0;
    memset(journal_disk, 0, sizeof(journal_disk));
    int legacy_flushes = flushes;
    assert(journal_start() == 0 && journal_select(test_game_id) == 0);
#ifdef SAROO_SAVE_GENERATION
    /* A foreign command owner must refuse a public API call before changing
     * either the active record or the selected archive. */
    unsigned before_busy_writes = journal_writes;
    model_busy = 1;
    assert(bup_write(dev, &target, bytes, 0) == BUP_BROKEN);
    model_busy = 0;
    assert(journal_writes == before_busy_writes && !model_lease);
    BUPDIR *overlapping_dir = (BUPDIR *)(test_work + 0x200);
    memcpy(overlapping_dir, &target, sizeof(*overlapping_dir));
    assert(bup_write(dev, overlapping_dir, bytes, 0) == BUP_BROKEN);
    if (target.data_size)
        assert(bup_write(dev, &target, test_work + 0x200, 0) == BUP_BROKEN);
    assert(bup_delete(dev, (char *)(test_work + 0x200)) == BUP_BROKEN);
    assert(journal_writes == before_busy_writes && !model_lease);
#endif
    if (!strcmp(failure, "body")) fail_body = 1;
    if (!strcmp(failure, "header-reply")) fail_header_reply = 1;
    if (!strcmp(failure, "apply")) fail_apply = 1;
    if (!strcmp(failure, "partial")) fail_partial = 1;
    if (!strcmp(failure, "corrupt")) fail_apply = 1;
    int result = operation(dev, change, &target, bytes);
    if (strcmp(failure, "none")) {
        assert(result == BUP_BROKEN && journal_state == JOURNAL_RECOVER);
        assert(!memcmp(slot_disk, before_slot, sizeof(slot_disk)) ||
               !strcmp(failure, "partial"));
        assert(!memcmp(mems_disk, before_mems, sizeof(mems_disk)) ||
               !strcmp(failure, "partial"));
        if (!strcmp(failure, "corrupt")) {
            assert(journal_size > SJ_HEADER_BYTES + 8);
            journal_disk[journal_size - 1] ^= 1;
            unsigned old_writes = primary_writes;
#ifdef SAROO_SAVE_GENERATION
            assert(backup_enter());
#endif
            assert(journal_admit(1) == BUP_BROKEN);
#ifdef SAROO_SAVE_GENERATION
            assert(command_leave());
#endif
            assert(primary_writes == old_writes);
            goto done;
        }
        if (!strcmp(failure, "partial")) {
            reload_model();
            journal_state = JOURNAL_OFF;
            assert(journal_start() == 0 && journal_select(test_game_id) == 0);
        } else {
#ifdef SAROO_SAVE_GENERATION
            assert(backup_enter());
#endif
            assert(journal_admit(1) == 0);
#ifdef SAROO_SAVE_GENERATION
            assert(command_leave());
#endif
        }
        if (!strcmp(failure, "body")) {
            assert(!memcmp(slot_disk, before_slot, sizeof(slot_disk)));
            assert(!memcmp(mems_disk, before_mems, sizeof(mems_disk)));
            assert(operation(dev, change, &target, bytes) == 0);
        }
    } else assert(result == 0);
    assert(journal_writes > 0 && primary_writes > 0);
    assert(!memcmp(slot_disk, expected_slot, sizeof(slot_disk)));
    assert(!memcmp(mems_disk, expected_mems, sizeof(mems_disk)));
    SaveJournalRecovery recovered;
#ifdef SAROO_SAVE_GENERATION
    assert(backup_enter());
#endif
    assert(save_journal_load(&recovered, JOURNAL_WORK, resize_bitmap,
                             journal_read, NULL) == SJ_EMPTY);
#ifdef SAROO_SAVE_GENERATION
    assert(command_leave());
#endif
    reload_model();
#ifdef SAROO_SAVE_GENERATION
    assert(backup_enter());
#endif
    if (!strcmp(change, "delete") || !strcmp(change, "format")) {
        BUPDIR found;
        assert(sro_bup_dir(dev, target.file_name, 1, &found) == 0);
        if (!strcmp(change, "delete")) {
            BUPDIR neighbor = directory("KEEP0000001", 32);
            u8 *keep = payload(32, 7);
            check_save(dev, &neighbor, keep);
            free(keep);
        } else {
            assert(sro_bup_dir(dev, "KEEP0000001", 1, &found) == 0);
        }
    } else check_save(dev, &target, bytes);
#ifdef SAROO_SAVE_GENERATION
    assert(command_leave());
#endif
done:
    assert(flushes == legacy_flushes);
#ifdef SAROO_SAVE_GENERATION
    assert(!model_lease && model_leaves > 0);
#endif
    printf("PASS device=%d size=%d change=%s failure=%s journal=%u primary=%u\n",
           dev, size, change, failure, journal_writes, primary_writes);
    free(before_slot); free(before_mems); free(expected_slot); free(expected_mems); free(bytes);
}

#ifdef SAROO_NATIVE_INTERNAL_BACKUP
static void refuse_native_growth(int size)
{
    assert(size > 29434);
    journal_state = JOURNAL_LEGACY;
    initialize();
    BUPDIR neighbor = directory("KEEP0000001", 32);
    u8 *keep = payload(32, 7);
    assert(sro_bup_write(0, &neighbor, keep, 0) == 0);
    reload_model();
    u8 before[sizeof(slot_disk)];
    memcpy(before, slot_disk, sizeof(before));
    journal_exists = journal_size = journal_writes = primary_writes = 0;
    memset(journal_disk, 0, sizeof(journal_disk));
    assert(journal_start() == 0 && journal_select(test_game_id) == 0);
    BUPDIR target = directory("NEW00000001", size);
    u8 *bytes = payload(size, 71);
    assert(bup_write(0, &target, bytes, 0) == BUP_NOT_ENOUGH_MEMORY);
    assert(journal_writes == 0 && primary_writes == 0 && journal_size == 0);
    assert(!memcmp(slot_disk, before, sizeof(before)));
    assert(backup_enter());
    check_save(0, &neighbor, keep);
    assert(command_leave());
    printf("PASS native refusal size=%d\n", size);
    free(keep);
    free(bytes);
}
#endif

#ifdef SAROO_SAVE_GENERATION
/* Adapted from paps-g bc592d82: an owned read must not clear a command fault
 * raised by its diagnostic output, or accept another command afterward. */
static void read_diagnostic_fault(void)
{
    journal_state = JOURNAL_LEGACY;
    initialize();
    BUPDIR dir = directory("KEEP0000001", 32);
    u8 *bytes = payload(32, 7), output[32];
    assert(!sro_bup_write(0, &dir, bytes, 0));
    reload_model();
    assert(!journal_start() && !journal_select(test_game_id));
    unsigned before_journal = journal_writes, before_primary = primary_writes;
    inject_diagnostic_fault = 1;
    assert(bup_read(0, dir.file_name, output) == BUP_BROKEN);
    assert(model_fault && model_lease && !command_enter());
    assert(journal_writes == before_journal && primary_writes == before_primary);
    assert(bup_read(0, dir.file_name, output) == BUP_BROKEN);
    puts("PASS owned read diagnostic fault quarantine");
    free(bytes);
}

/* Adapted from paps-g d9ac2b5d: each protected directory or payload input
 * must be refused before recovery or archive mutation, even with an active
 * journal. The selected allocator and backup API are compiled above. */
static void protected_write_input(int dev, const char *state,
                                  const char *location_name, const char *argument)
{
    journal_state = JOURNAL_LEGACY;
    initialize();
    BUPDIR neighbor = directory("KEEP0000001", 32);
    u8 *keep = payload(32, 7);
    assert(!sro_bup_write(dev, &neighbor, keep, 0));
    reload_model();
    assert(!journal_start() && !journal_select(test_game_id));
    if (!strcmp(state, "pending")) {
        BUPDIR pending = directory("PEND0000001", 32);
        u8 bytes[32]; memset(bytes, 0x3c, sizeof bytes);
        fail_header_reply = 1;
        assert(bup_write(dev, &pending, bytes, 0) == BUP_BROKEN);
        assert(journal_state == JOURNAL_RECOVER);
    } else if (!strcmp(state, "recover")) journal_state = JOURNAL_RECOVER;
    else assert(!strcmp(state, "ready") && journal_state == JOURNAL_READY);

    u8 *location = !strcmp(location_name, "work") ? test_work + 0x200 :
                   !strcmp(location_name, "request") ? test_work + 32 :
                   !strcmp(location_name, "shadow") ? test_shared + 0xff00 :
                   !strcmp(location_name, "root") ? test_shared + 0x11f00 :
                   !strcmp(location_name, "window") ? test_shared + 0x22f00 :
                   !strcmp(location_name, "claims") ? resize_bitmap :
                   !strcmp(location_name, "blocks") ? (u8 *)resize_blocks :
                   !strcmp(location_name, "control") ? (u8 *)&bup_dev : NULL;
    assert(location);
    BUPDIR target = directory("TEST0000001", 32), *supplied_dir = &target;
    u8 bytes[32]; memset(bytes, 0xa7, sizeof bytes);
    u8 *supplied_data = bytes;
    if (!strcmp(argument, "dir")) {
        memcpy(location, &target, sizeof target);
        supplied_dir = (BUPDIR *)location;
    } else {
        assert(!strcmp(argument, "data"));
        memcpy(location, bytes, sizeof bytes);
        supplied_data = location;
    }

    u8 *slot_before = malloc(sizeof slot_disk), *mems_before = malloc(sizeof mems_disk);
    u8 *work_before = malloc(sizeof test_work), *shared_before = malloc(sizeof test_shared);
    assert(slot_before && mems_before && work_before && shared_before);
    memcpy(slot_before, slot_disk, sizeof slot_disk);
    memcpy(mems_before, mems_disk, sizeof mems_disk);
    memcpy(work_before, test_work, sizeof test_work);
    memcpy(shared_before, test_shared, sizeof test_shared);
    BackupState state_before = backup_state;
    unsigned writes = journal_writes, primaries = primary_writes;
    assert(bup_write(dev, supplied_dir, supplied_data, 0) == BUP_BROKEN);
    assert(!model_lease && !model_fault);
    assert(journal_writes == writes && primary_writes == primaries);
    assert(!memcmp(slot_disk, slot_before, sizeof slot_disk));
    assert(!memcmp(mems_disk, mems_before, sizeof mems_disk));
    assert(!memcmp(test_work, work_before, sizeof test_work));
    assert(!memcmp(test_shared, shared_before, sizeof test_shared));
    assert(!memcmp(&backup_state, &state_before, sizeof state_before));
    printf("PASS protected input dev=%d state=%s location=%s argument=%s\n",
           dev, state, location_name, argument);
    free(slot_before); free(mems_before); free(work_before); free(shared_before); free(keep);
}
#endif

int main(int argc, char **argv)
{
    assert(argc == 5);
    const char *failure = argv[4];
#ifdef SAROO_SAVE_GENERATION
    if (!strcmp(argv[2], "ready") || !strcmp(argv[2], "recover") ||
        !strcmp(argv[2], "pending")) {
        protected_write_input(atoi(argv[1]), argv[2], argv[3], argv[4]);
        return 0;
    }
    if (!strcmp(argv[3], "diagnostic-fault")) {
        read_diagnostic_fault();
        return 0;
    }
    if (!strncmp(failure, "nested-", 7)) {
        nested_probe_enabled = 1;
        failure += 7;
    }
#endif
#ifdef SAROO_NATIVE_INTERNAL_BACKUP
    if (!strcmp(argv[3], "refuse")) {
        refuse_native_growth(atoi(argv[2]));
        return 0;
    }
#endif
    exercise(atoi(argv[1]), atoi(argv[2]), argv[3], failure);
#ifdef SAROO_SAVE_GENERATION
    if (nested_probe_enabled) assert(nested_probes > 0);
#endif
    return 0;
}
