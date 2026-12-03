/* Exercise the production SST25 command sequence against a byte-level SPI
 * device. The state-machine fault suite mocks this lower layer separately. */
#define FPGA80_UPGRADE_TEST 1
#define FPGA80_UPGRADE_SPI_TEST 1
#define SAROO_REQUIRED_FPGA_REVISION 128
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef unsigned UINT;
typedef int FRESULT;
typedef struct { int unused; } FIL;
#define FR_OK 0
#define FR_NO_FILE 1
#define FA_READ 1
#define FA_WRITE 2
#define FA_CREATE_NEW 4
#define LEDEV_FPGA_ERROR 1
#define LEDEV_FILE_ERROR 2
#define LEDEV_BUSY 3
#define LEDEV_OK 4
#define osOK 0

static FRESULT f_open(FIL *, const char *, int);
static UINT f_size(FIL *);
static FRESULT f_read(FIL *, void *, UINT, UINT *);
static FRESULT f_write(FIL *, const void *, UINT, UINT *);
static FRESULT f_sync(FIL *);
static FRESULT f_close(FIL *);
static int printk(const char *, ...);
static void led_event(int);
static u32 osKernelGetTickFreq(void);
static u32 osKernelGetTickCount(void);
static int osDelay(u32);

#include "../Firm_MCU/Main/fpga80_upgrade.c"

static u8 flash_bytes[FLASH_SECTORS * SECTOR_BYTES];
static u8 status_reg = 0x1c;
static int write_enable, status_enable, chip_ok = 1;
static unsigned erase_count, program_count, ticks;
static struct { int active; u8 command; unsigned n; u32 address; } bus;

void fspi_setcs(int high)
{
    if (high) {
        if (!bus.active) return; /* fspi_init's initial deselect */
        if (bus.command == 0x20) assert(bus.n == 4);
        if (bus.command == 0x02) assert(bus.n == 5);
        if (bus.command == 0x01) assert(bus.n == 2);
        bus.active = 0;
    } else {
        assert(!bus.active);
        bus.active = 1;
        bus.command = 0;
        bus.n = 0;
        bus.address = 0;
    }
}

void fspi_delay(void) {}
int fspi_init(void) { fspi_setcs(1); return 0; }

int fspi_trans(int value)
{
    assert(bus.active);
    /* The unchanged GPIO byte shifter consumes only the low eight bits. */
    value = (u8)value;
    if (!bus.n++) {
        bus.command = (u8)value;
        if (value == 0x50) status_enable = 1;
        if (value == 0x06) write_enable = 1;
        return 0;
    }
    unsigned n = bus.n - 1;
    switch (bus.command) {
    case 0x05:
        assert(n == 1);
        return status_reg | (write_enable ? 2 : 0);
    case 0x90:
        assert(n <= 5);
        if (n <= 3) return 0;
        return !chip_ok ? 0xff : (n == 4 ? 0xbf : 0x8e);
    case 0x9f:
        assert(n <= 3);
        return !chip_ok ? 0xff : (n == 1 ? 0xbf : n == 2 ? 0x25 : 0x8e);
    case 0x01:
        assert(n == 1 && status_enable);
        status_reg = (u8)value;
        status_enable = 0;
        return 0;
    case 0x0b:
        if (n <= 3) { bus.address = (bus.address << 8) | (u8)value; return 0; }
        if (n == 4) return 0; /* fast-read dummy byte */
        assert(bus.address < sizeof(flash_bytes));
        return flash_bytes[bus.address++];
    case 0x20:
    case 0x02:
        if (n <= 3) { bus.address = (bus.address << 8) | (u8)value; }
        else if (bus.command == 0x20) { assert(0 && "extra erase byte"); }
        else {
            assert(n == 4 && write_enable && status_reg == 0);
            assert(bus.address < sizeof(flash_bytes));
            flash_bytes[bus.address] &= (u8)value;
            write_enable = 0;
            ++program_count;
        }
        if (bus.command == 0x20 && n == 3) {
            assert(write_enable && status_reg == 0 && bus.address % SECTOR_BYTES == 0);
            assert(bus.address + SECTOR_BYTES <= sizeof(flash_bytes));
            memset(flash_bytes + bus.address, 0xff, SECTOR_BYTES);
            write_enable = 0;
            ++erase_count;
        }
        return 0;
    default:
        assert(0 && "unexpected SST25 command or extra argument");
        return -1;
    }
}

static FRESULT f_open(FIL *f, const char *name, int flags)
{ (void)f; (void)name; (void)flags; return FR_NO_FILE; }
static UINT f_size(FIL *f) { (void)f; return 0; }
static FRESULT f_read(FIL *f, void *buf, UINT size, UINT *got)
{ (void)f; (void)buf; (void)size; *got=0; return FR_NO_FILE; }
static FRESULT f_write(FIL *f, const void *buf, UINT size, UINT *wrote)
{ (void)f; (void)buf; (void)size; *wrote=0; return FR_NO_FILE; }
static FRESULT f_sync(FIL *f) { (void)f; return FR_NO_FILE; }
static FRESULT f_close(FIL *f) { (void)f; return FR_OK; }
static int printk(const char *format, ...) { (void)format; return 0; }
static void led_event(int event) { (void)event; }
static u32 osKernelGetTickFreq(void) { return 1000; }
static u32 osKernelGetTickCount(void) { return ticks++; }
static int osDelay(u32 delay) { ticks += delay; return osOK; }

int main(void)
{
    for (unsigned i = 0; i < sizeof(flash_bytes); ++i) flash_bytes[i] = (u8)(i * 17u + 3u);
    u8 before[64], after[64];
    memcpy(before, flash_bytes + 0x1230, sizeof(before));
    assert(flash_identify() == 0);
    chip_ok = 0;
    assert(flash_identify() == -1);
    chip_ok = 1;
    assert(flash_status() == 0x1c);
    assert(flash_read(0x1230, after, sizeof(after)) == 0);
    assert(!memcmp(before, after, sizeof(before)));
    assert(flash_set_status(0) == 0);
    assert(flash_erase(0x1000) == 0 && erase_count == 1);
    for (unsigned i = 0x1000; i < 0x2000; ++i) assert(flash_bytes[i] == 0xff);
    assert(flash_program(0x1234, 0x5a) == 0 && program_count == 1);
    assert(flash_read(0x1234, after, 1) == 0 && after[0] == 0x5a);
    assert(flash_set_status(0x1c) == 0);
    assert(flash_status() == 0x1c);
    puts("Production SST25 command sequence passed byte-level SPI model");
    return 0;
}
