/* Adapted from paps-g 6ff1e686/d4847f56. Actual selected FatFs and SJR1
 * core; host files model card sectors. No physical power or torn-sector model. */
#include "ff.h"
#include "diskio.h"
#include "save_journal.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *card;
static unsigned sectors_written, cut_after;
static unsigned boundaries[256], boundary_count;
static int cutting;
static const char *const primary_name = "/SAROO/PRIMARY.BIN";
static const char *const journal_name = "/SAROO/SAVEJRN.BIN";
static const char *const neighbor_name = "/SAROO/KEEP.BIN";
static unsigned primary_size;
static uint8_t *new_primary;
static uint8_t workspace[SJ_WRITE_BYTES], claims[SJ_BITMAP_BYTES];
static const uint8_t game_id[16] = "TESTGAME00000001";
static pthread_mutex_t volume_mutex;

static void boundary(void)
{
    assert(boundary_count < sizeof boundaries / sizeof boundaries[0]);
    boundaries[boundary_count++] = sectors_written;
}

int ff_mutex_create(int volume) { assert(!volume); return !pthread_mutex_init(&volume_mutex, NULL); }
void ff_mutex_delete(int volume) { assert(!volume && !pthread_mutex_destroy(&volume_mutex)); }
int ff_mutex_take(int volume) { assert(!volume); return !pthread_mutex_lock(&volume_mutex); }
void ff_mutex_give(int volume) { assert(!volume && !pthread_mutex_unlock(&volume_mutex)); }
DSTATUS disk_initialize(BYTE drive) { return drive ? STA_NOINIT : 0; }
DSTATUS disk_status(BYTE drive) { return drive ? STA_NOINIT : 0; }
DRESULT disk_read(BYTE drive, BYTE *data, LBA_t sector, UINT count)
{
    assert(!drive && count && sector + count <= 131072);
    assert(!fseek(card, (long)sector * 512, SEEK_SET));
    return fread(data, 512, count, card) == count ? RES_OK : RES_ERROR;
}
DRESULT disk_write(BYTE drive, const BYTE *data, LBA_t sector, UINT count)
{
    assert(!drive && count && sector + count <= 131072);
    for (UINT i = 0; i < count; i++) {
        assert(!fseek(card, (long)(sector + i) * 512, SEEK_SET));
        assert(fwrite(data + i * 512, 512, 1, card) == 1);
        if (cutting && ++sectors_written == cut_after) {
            assert(!fflush(card));
            _Exit(77);
        }
    }
    return RES_OK;
}
DRESULT disk_ioctl(BYTE drive, BYTE command, void *data)
{
    assert(!drive);
    if (command == GET_SECTOR_COUNT) { *(LBA_t *)data = 131072; return RES_OK; }
    if (command == GET_SECTOR_SIZE) { *(WORD *)data = 512; return RES_OK; }
    if (command == GET_BLOCK_SIZE) { *(DWORD *)data = 1; return RES_OK; }
    assert(command == CTRL_SYNC);
    return fflush(card) ? RES_ERROR : RES_OK;
}

static uint8_t old_byte(unsigned i) { return (uint8_t)((i * 17u + i / 1024u * 7u) % 251u); }
static uint8_t new_byte(unsigned i) { return (uint8_t)(old_byte(i) ^ 0xa5u); }
static uint8_t keep_byte(unsigned i) { return (uint8_t)((i * 13u + 37u) % 251u); }

static void fill_new(void)
{
    new_primary = malloc(primary_size);
    assert(new_primary);
    for (unsigned i = 0; i < primary_size; i++) new_primary[i] = new_byte(i);
}

static void initialize(void)
{
    assert(f_mkdir("/SAROO") == FR_OK);
    FIL file; UINT count;
    assert(!f_open(&file, primary_name, FA_CREATE_ALWAYS | FA_WRITE));
    uint8_t buffer[4096];
    for (unsigned at = 0; at < primary_size; at += sizeof buffer) {
        unsigned size = primary_size - at < sizeof buffer ? primary_size - at : sizeof buffer;
        for (unsigned i = 0; i < size; i++) buffer[i] = old_byte(at + i);
        assert(!f_write(&file, buffer, size, &count) && count == size);
    }
    assert(!f_sync(&file) && !f_close(&file));
    assert(!f_open(&file, neighbor_name, FA_CREATE_ALWAYS | FA_WRITE));
    for (unsigned i = 0; i < sizeof buffer; i++) buffer[i] = keep_byte(i);
    assert(!f_write(&file, buffer, sizeof buffer, &count) && count == sizeof buffer);
    assert(!f_sync(&file) && !f_close(&file));
}

static int file_write(void *context, int offset, const uint8_t *data, uint32_t size)
{
    (void)context;
    FIL file; UINT count = 0;
    boundary();
    FRESULT result = f_open(&file, journal_name,
                            FA_WRITE | (offset < 0 ? FA_CREATE_ALWAYS : 0));
    if (result) return -result;
    result = f_lseek(&file, offset < 0 ? 0 : (unsigned)offset);
    if (!result) result = f_write(&file, data, size, &count);
    if (!result) result = f_sync(&file);
    FRESULT closed = f_close(&file);
    boundary();
    return result ? -result : closed ? -closed : (int)count;
}

static int file_read(void *context, uint32_t offset, uint8_t *data, uint32_t size)
{
    (void)context;
    assert(size <= SJ_REPLAY_BYTES);
    FIL file; UINT count = 0;
    FRESULT result = f_open(&file, journal_name, FA_READ);
    if (result == FR_NO_FILE && !offset) return 0;
    if (result) return -result;
    result = f_lseek(&file, offset);
    if (!result) result = f_read(&file, data, size, &count);
    FRESULT closed = f_close(&file);
    return result ? -result : closed ? -closed : (int)count;
}

static int file_apply(void *context, uint32_t offset, const uint8_t *data, uint32_t size)
{
    FIL *file = context; UINT count = 0;
    FRESULT result;
    boundary();
    if (!size) result = f_sync(file);
    else {
        result = f_lseek(file, offset);
        if (!result) result = f_write(file, data, size, &count);
    }
    boundary();
    return result ? -result : (int)count;
}

static void build_record(SaveJournalParts *parts)
{
    SaveJournalBuilder builder;
    unsigned count = primary_size == 65536 ? 1 : 481;
    assert(save_journal_begin(&builder, workspace, sizeof workspace, claims,
                              count == 1 ? 0 : 1, game_id, count) == SJ_READY);
    if (count == 1) {
        assert(save_journal_reference(&builder, 0, 65536) == SJ_READY);
        assert(save_journal_seal_parts(&builder, new_primary, parts) == SJ_READY);
    } else {
        assert(save_journal_append(&builder, 0, new_primary, 8192) == SJ_READY);
        for (unsigned i = 0; i < 480; i++)
            assert(save_journal_reference(&builder, 8192 + i * 1024, 1024) == SJ_READY);
        assert(save_journal_seal_parts(&builder, new_primary + 8192, parts) == SJ_READY);
    }
    assert(save_journal_validate_parts(parts, claims) == SJ_READY);
}

static void apply_expected(FIL *file)
{
    UINT count;
    for (unsigned at = 0; at < primary_size; at += 65536) {
        unsigned size = primary_size - at < 65536 ? primary_size - at : 65536;
        boundary();
        assert(!f_lseek(file, at));
        assert(!f_write(file, new_primary + at, size, &count) && count == size);
        boundary();
    }
    boundary();
    assert(!f_sync(file));
    boundary();
}

static void publish(FIL *file, int park)
{
    SaveJournalParts parts;
    build_record(&parts);
    cutting = 1;
    boundary();
    assert(save_journal_publish_parts(&parts, claims, file_write, NULL) == SJ_READY);
    boundary();
    if (!park) {
        apply_expected(file);
        boundary();
        assert(save_journal_clear(workspace, file_write, NULL) == SJ_EMPTY);
        boundary();
    }
}

static void recover(FIL *file)
{
    SaveJournalRecovery record;
    cutting = 1;
    boundary();
    int result = save_journal_load(&record, workspace, claims, file_read, NULL);
    assert(result == SJ_EMPTY || result == SJ_READY);
    if (result == SJ_READY) {
        assert(record.device == (primary_size == 65536 ? 0u : 1u));
        assert(!memcmp(record.workspace + SJ_REPLAY_BYTES + 16, game_id, 16));
        assert(save_journal_replay(&record, file_read, file_apply, file) == SJ_READY);
        boundary();
        assert(save_journal_clear(workspace, file_write, NULL) == SJ_EMPTY);
        boundary();
    }
}

static void inspect(void)
{
    FIL file; UINT count;
    assert(!f_open(&file, primary_name, FA_READ));
    assert(f_size(&file) == primary_size);
    uint8_t buffer[4096]; int old = 1, newer = 1;
    for (unsigned at = 0; at < primary_size; at += sizeof buffer) {
        unsigned size = primary_size - at < sizeof buffer ? primary_size - at : sizeof buffer;
        assert(!f_read(&file, buffer, size, &count) && count == size);
        for (unsigned i = 0; i < size; i++) {
            old &= buffer[i] == old_byte(at + i);
            newer &= buffer[i] == new_byte(at + i);
        }
    }
    assert(!f_close(&file));
    assert(!f_open(&file, neighbor_name, FA_READ));
    assert(f_size(&file) == sizeof buffer);
    assert(!f_read(&file, buffer, sizeof buffer, &count) && count == sizeof buffer);
    for (unsigned i = 0; i < sizeof buffer; i++) assert(buffer[i] == keep_byte(i));
    assert(!f_close(&file));
    printf("{\"old\":%d,\"new\":%d}\n", old, newer);
    assert(old || newer);
}

int main(int argc, char **argv)
{
    assert(argc == 5);
    const char *mode = argv[2];
    int device = atoi(argv[3]); assert(device == 0 || device == 1);
    cut_after = (unsigned)atoi(argv[4]);
    primary_size = device ? 8192 + 480 * 1024 : 65536;
    card = fopen(argv[1], "r+b"); assert(card);
    FATFS fs; assert(!f_mount(&fs, "0:", 1));
    if (!strcmp(mode, "init")) initialize();
    else if (!strcmp(mode, "inspect")) inspect();
    else {
        FIL primary;
        assert(!f_open(&primary, primary_name, FA_READ | FA_WRITE));
        if (!strcmp(mode, "commit") || !strcmp(mode, "park")) {
            fill_new();
            publish(&primary, !strcmp(mode, "park"));
        } else { assert(!strcmp(mode, "recover")); recover(&primary); }
        assert(!f_close(&primary));
    }
    assert(!f_mount(NULL, "0:", 0) && !fclose(card));
    printf("{\"sectors\":%u,\"boundaries\":[", sectors_written);
    for (unsigned i = 0; i < boundary_count; i++)
        printf("%s%u", i ? "," : "", boundaries[i]);
    puts("]}");
    free(new_primary);
    return 0;
}
