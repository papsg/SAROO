/* Adapted from paps-g b483124c. Join selected disk wrappers, SD reset and
 * virtual-tray service. Contended acquisitions are checked host timeouts. */
#include "main.h"
#include "ff.h"
#include "diskio.h"
#include "reset-constants.inc"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned acquires, releases, resets, transfers, io_probes;
static unsigned loads, unloads, rejected_resets, sync_calls, tray_publications;
static unsigned sd_rca, sd_pending_write;
static volatile u8 sd_removed, disc_removed;
static int card_inserted = 1, held, app_held, probe_reset, probe_io;
static int identify_result, sync_error, fail_writes, next_disc = 7, mounted_disc = -1;
static osStatus_t acquisition_error;
static unsigned char owner, buffer[1024];
static osSemaphoreId_t cmd_sem = &owner;
static unsigned buf_fad_start, buf_fad_end, HIRQ;
enum { HIRQ_DCHG = 1 };
static struct { int play_type, pause_request, play_wait; } cdb;

int sd_card_insert(void)
{
    if (!card_inserted) sd_removed = 1;
    return card_inserted;
}

osSemaphoreId_t osSemaphoreNew(uint32_t max, uint32_t initial,
                              const osSemaphoreAttr_t *attr)
{
    assert(max == 1 && initial == 1 && !attr);
    return &owner;
}
osStatus_t osSemaphoreAcquire(osSemaphoreId_t sem, uint32_t timeout)
{
    assert(timeout == 100); ++acquires;
    if (!sem) return osErrorParameter;
    assert(sem == &owner);
    if (held) return osErrorTimeout;
    if (acquisition_error) return acquisition_error;
    held = 1;
    return osOK;
}
osStatus_t osSemaphoreRelease(osSemaphoreId_t sem)
{
    assert(sem == &owner && held);
    held = 0; ++releases;
    return osOK;
}
int printk(const char *format, ...) { (void)format; return 0; }
static void fs_lock(void) { assert(!app_held); app_held = 1; }
static void fs_unlock(void) { assert(app_held); app_held = 0; }
static int disable_irq(void) { return 0; }
static void restore_irq(int key) { assert(!key); }
static void publish_open_tray(void) { ++tray_publications; }
static int load_disc(int disc, int flags)
{
    assert(disc == 7 && !flags && !app_held && !held);
    ++loads; mounted_disc = disc; return 0;
}
static void unload_disc(void) { assert(!app_held); ++unloads; }

static void competing_io_attempt(void)
{
    if (!probe_io) return;
    unsigned before = transfers, prior_releases = releases, rca = sd_rca;
    assert(held && disk_read(0, buffer, 31, 2) == RES_ERROR);
    assert(held && disk_write(0, buffer, 31, 2) == RES_ERROR);
    assert(transfers == before && releases == prior_releases && sd_rca == rca);
    ++io_probes;
}
static void sd_reset_controller(unsigned clock, unsigned hold)
{
    assert(held && app_held && "runtime reset requires the disk owner");
    assert(clock == SDCLK_LOW && hold == 10);
    ++resets;
    competing_io_attempt();
}
static int sdcard_identify(void)
{
    assert(held && !sd_rca);
    /* Model competing I/O before and after relative-address publication. */
    for (unsigned step = 0; step < 8; ++step) {
        if (step == 2) sd_rca = 0x1234;
        competing_io_attempt();
    }
    if (identify_result) sd_rca = 0;
    else sd_removed = 0;
    return identify_result;
}
#include "reset.inc"
#include "tray.inc"

static int resume_save(void)
{
    fs_lock();
    int result = disk_resume();
    fs_unlock();
    return result;
}
static int sector_io(uint32_t block, int count, uint8_t *buf)
{
    assert(held && !app_held && block == 31 && count == 2 && buf == buffer);
    ++transfers;
    if (!sd_rca) return -1;
    if (probe_reset) {
        probe_reset = 0;
        unsigned prior_resets = resets, prior_releases = releases;
        disc_removed = 1;
        assert(!service_tray() && held && !app_held);
        assert(resets == prior_resets && releases == prior_releases);
        ++rejected_resets;
    }
    return 0;
}
int sd_read_sector(uint32_t block, int count, uint8_t *buf)
{ return sector_io(block, count, buf); }
int sd_write_sector(uint32_t block, int count, uint8_t *buf)
{
    int result = sector_io(block, count, buf);
    if (!result && fail_writes) { --fail_writes; return -1; }
    return result;
}
int sd_sync(void) { assert(held); ++sync_calls; return sync_error; }

int main(int argc, char **argv)
{
    assert(argc == 3);
    const char *mode = argv[1];
    int value = atoi(argv[2]);
    if (strcmp(mode, "missing-owner")) {
        sd_rca = 0x1234;
        assert(disk_initialize(0) == 0);
    }
    if (!strcmp(mode, "resume") || !strcmp(mode, "acquire-error")) sd_rca = 0;
    if (!strcmp(mode, "acquire-error") || !strcmp(mode, "missing-owner")) {
        acquisition_error = (osStatus_t)value;
        disc_removed = 1;
        assert(!service_tray() && resume_save() != 0);
        assert(acquires == (strcmp(mode, "missing-owner") ? 2u : 0u));
        assert(!resets && !transfers && !releases && !held && !app_held);
    } else if (!strcmp(mode, "sync") || !strcmp(mode, "sync-error")) {
        sync_error = !strcmp(mode, "sync-error");
        assert(disk_ioctl(0, CTRL_SYNC, NULL) == (sync_error ? RES_ERROR : RES_OK));
        assert(sync_calls == 1 && acquires == 1 && releases == 1 && !held);
    } else if (!strcmp(mode, "retry-sync") || !strcmp(mode, "retry-sync-error")) {
        fail_writes = 1;
        sync_error = !strcmp(mode, "retry-sync-error");
        assert(disk_write(0, buffer, 31, 2) == (sync_error ? RES_ERROR : RES_OK));
        assert(sync_calls == 1 && transfers == (sync_error ? 1u : 2u));
        assert(acquires == 1 && releases == 1 && !held);
    } else if (!strcmp(mode, "healthy")) {
        for (unsigned i = 0; i < 1000; ++i) assert(!resume_save());
        assert(!acquires && !resets && !releases);
    } else if (!strcmp(mode, "read-owner") || !strcmp(mode, "write-owner")) {
        probe_reset = 1;
        DRESULT result = !strcmp(mode, "read-owner") ?
                         disk_read(0, buffer, 31, 2) : disk_write(0, buffer, 31, 2);
        assert(result == RES_OK && rejected_resets == 1 && transfers == 1);
        assert(!held && !app_held && !resets && acquires == 2 && releases == 1);
        disc_removed = 1;
        assert(!service_tray() && resets == 1 && loads == 1);
        assert(acquires == 3 && releases == 2 && !held && !app_held);
    } else {
        assert(!strcmp(mode, "reset") || !strcmp(mode, "resume") ||
               !strcmp(mode, "identify-error"));
        probe_io = 1;
        identify_result = !strcmp(mode, "identify-error") ? -17 : 0;
        int result;
        if (!strcmp(mode, "resume")) result = resume_save();
        else { disc_removed = 1; result = service_tray(); }
        assert(!result && resets == 1 && io_probes == 9);
        assert(acquires == 19 && releases == 1 && !held && !app_held && !transfers);
        assert((sd_rca != 0) == !identify_result);
        probe_io = 0;
        assert(disk_read(0, buffer, 31, 2) ==
               (identify_result ? RES_ERROR : RES_OK));
        assert(transfers == (identify_result ? 4u : 1u) && releases == 2 && !held);
    }
    printf("%s: reset=%u transfer=%u probes=%u acquire=%u release=%u\n",
           mode, resets, transfers, io_probes, acquires, releases);
}
