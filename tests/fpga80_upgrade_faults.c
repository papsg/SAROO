/* Compile the production admission/state machine with mocked FatFs and flash.
 * The fixture is supplied by tests/test_fpga80_upgrade.py. */
#define FPGA80_UPGRADE_TEST 1
#define SAROO_REQUIRED_FPGA_REVISION 128
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef unsigned UINT;
typedef int FRESULT;
typedef struct { unsigned position; int marker; } FIL;
#define FR_OK 0
#define FR_NO_FILE 1
#define FA_READ 1
#define FA_WRITE 2
#define FA_CREATE_NEW 4
#define LEDEV_FPGA_ERROR 1
#define LEDEV_FILE_ERROR 2
#define LEDEV_BUSY 3
#define LEDEV_OK 4

static int f_open(FIL *, const char *, int);
static unsigned f_size(FIL *);
static int f_read(FIL *, void *, UINT, UINT *);
static int f_write(FIL *, const void *, UINT, UINT *);
static int f_sync(FIL *);
static int f_close(FIL *);
static int printk(const char *, ...);
static void led_event(int);

#include "../Firm_MCU/Main/fpga80_upgrade.c"

static u8 input[FPGA80_RBF_BYTES], flash_bytes[FLASH_SECTORS*SECTOR_BYTES];
static unsigned input_len;
static int file_present, marker_present, short_read, file_read_error, close_fail, sync_fail, marker_corrupt, marker_write_fail;
static int marker_open_error;
static int id_good, flash_sr, read_fail_at, drift_at, erase_fail_at, program_fail_at;
static int status_fail_at, status_calls;
static int open_calls, read_calls, erase_calls, program_calls, led;

static void reset_case(void)
{
    file_present=1; marker_present=0; short_read=file_read_error=close_fail=sync_fail=marker_corrupt=marker_write_fail=0;
    marker_open_error=0;
    id_good=1; flash_sr=0x1c;
    read_fail_at=drift_at=erase_fail_at=program_fail_at=0;
    status_fail_at=status_calls=0;
    open_calls=read_calls=erase_calls=program_calls=led=0;
    input_len=FPGA80_RBF_BYTES;
    for (unsigned i=0; i<sizeof(flash_bytes); ++i) flash_bytes[i]=(u8)(i*37u+13u);
}

static int f_open(FIL *f, const char *path, int mode)
{
    ++open_calls;
    f->position=0;
    if (mode==FA_READ && !strcmp(path,FPGA80_ATTEMPT_FILE) && marker_open_error)
        return 2;
    if (mode==FA_READ && !strcmp(path,FPGA80_UPGRADE_FILE) && file_present) {
        f->marker=0; return FR_OK;
    }
    if (mode==FA_READ && !strcmp(path,FPGA80_ATTEMPT_FILE) && marker_present) {
        f->marker=1; return FR_OK;
    }
    if (mode==(FA_WRITE|FA_CREATE_NEW) && !strcmp(path,FPGA80_ATTEMPT_FILE)
        && !marker_present) {
        marker_present=1; f->marker=1; return FR_OK;
    }
    return 1;
}
static unsigned f_size(FIL *f)
{
    return f->marker ? sizeof("FPGA80 flash attempt; do not retry after interruption.\n")-1
                     : input_len;
}
static int f_read(FIL *f, void *dst, UINT n, UINT *got)
{
    if (f->marker) {
        static const char content[]="FPGA80 flash attempt; do not retry after interruption.\n";
        assert(n==sizeof(content)-1);
        memcpy(dst,content,n);
        if (marker_corrupt) ((u8 *)dst)[0]^=1;
        *got=n;
        return FR_OK;
    }
    assert(f->position+n<=input_len);
    if (file_read_error && ++file_read_error==2) { *got=0; return 2; }
    *got=n;
    if (short_read && ++short_read==2) *got=n-1;
    memcpy(dst,input+f->position,*got);
    f->position+=*got;
    return FR_OK;
}
static int f_write(FIL *f, const void *src, UINT n, UINT *wrote)
{
    assert(f->marker && src && n>0);
    *wrote=marker_write_fail ? n-1 : n;
    return FR_OK;
}
static int f_sync(FIL *f) { assert(f->marker); return sync_fail ? 1 : FR_OK; }
static int f_close(FIL *f) { (void)f; return close_fail ? 1 : FR_OK; }
static int printk(const char *fmt, ...) { (void)fmt; return 0; }
static void led_event(int event) { led=event; }

static int flash_identify(void) { return id_good ? 0 : -1; }
static int flash_status(void) { return flash_sr; }
static int flash_set_status(u8 value)
{
    flash_sr=value;
    return ++status_calls==status_fail_at ? -1 : 0;
}
static int flash_read(u32 address, u8 *dst, u32 count)
{
    ++read_calls;
    if (read_fail_at==read_calls) return -1;
    if (drift_at==read_calls) flash_bytes[address]^=1;
    assert(address+count<=sizeof(flash_bytes));
    memcpy(dst,flash_bytes+address,count); return 0;
}
static int flash_erase(u32 address)
{
    ++erase_calls;
    assert(flash_sr==0 && address%SECTOR_BYTES==0);
    if (erase_fail_at==erase_calls) { flash_bytes[address]=0xff; return -1; }
    memset(flash_bytes+address,0xff,SECTOR_BYTES); return 0;
}
static int flash_program(u32 address, u8 value)
{
    ++program_calls;
    assert(flash_sr==0 && address<FPGA80_FLASH_BYTES);
    flash_bytes[address]&=value;
    return program_fail_at==program_calls ? -1 : 0;
}

static void rejected_before_write(void)
{
    assert(!marker_present || sync_fail || marker_corrupt || marker_write_fail);
    assert(erase_calls==0 && program_calls==0);
}

int main(int argc, char **argv)
{
    assert(argc==2);
    FILE *fixture=fopen(argv[1],"rb"); assert(fixture);
    assert(fread(input,1,sizeof(input),fixture)==sizeof(input));
    assert(fgetc(fixture)==EOF && fclose(fixture)==0);

    u8 digest[32];
    sha_digest((const u8 *)"abc",3,digest);
    assert(matches_hex(digest,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));

    reset_case();
    assert(fpga80_upgrade_gate(0x5253,0x1280)==0 && open_calls==0);
    assert(fpga80_upgrade_gate(0x5253,0x1204)==1 && open_calls==0);
    assert(fpga80_upgrade_gate(0xffff,0xffff)==1 && open_calls==0);

    reset_case(); file_present=0;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); marker_open_error=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    assert(open_calls==1 && read_calls==0);
    reset_case(); input_len--;
    assert(fpga80_upgrade_gate(0x5253,0x1206)==1); rejected_before_write();
    reset_case(); input[0]^=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    input[0]^=1;
    reset_case(); short_read=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); file_read_error=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); close_fail=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); id_good=0;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); flash_sr=0;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); read_fail_at=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); memset(flash_bytes,0xff,SECTOR_BYTES);
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); drift_at=33;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); sync_fail=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); marker_write_fail=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); marker_corrupt=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1); rejected_before_write();
    reset_case(); status_fail_at=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1 && marker_present);
    assert(status_calls==2 && flash_sr==0x1c && erase_calls==0);

    reset_case(); erase_fail_at=1;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1 && marker_present);
    assert(erase_calls==1 && program_calls==0 && flash_sr==0x1c);
    int reads=read_calls;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1 && erase_calls==1 && read_calls==reads);

    reset_case(); program_fail_at=17;
    assert(fpga80_upgrade_gate(0x5253,0x1206)==1 && marker_present);
    assert(erase_calls==1 && program_calls==17 && flash_sr==0x1c);
    reads=read_calls;
    assert(fpga80_upgrade_gate(0x5253,0x1206)==1 && erase_calls==1 && read_calls==reads);

    reset_case(); read_fail_at=67; /* first programmed sector's readback */
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1 && marker_present);
    assert(erase_calls==1 && flash_sr==0x1c);

    reset_case();
    u8 tail[SECTOR_BYTES]; memcpy(tail,flash_bytes+FPGA80_FLASH_BYTES,SECTOR_BYTES);
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1);
    assert(marker_present && led==LEDEV_OK && flash_sr==0x1c);
    assert(memcmp(flash_bytes,staged,FPGA80_FLASH_BYTES)==0);
    assert(memcmp(flash_bytes+FPGA80_FLASH_BYTES,tail,SECTOR_BYTES)==0);
    int writes=erase_calls;
    assert(fpga80_upgrade_gate(0x5253,0x1205)==1 && erase_calls==writes);
    puts("FPGA80 transition SHA/admission/fault/replay checks passed");
    return 0;
}
