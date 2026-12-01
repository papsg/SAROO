/* Deterministic overlap in actual FatFs, using generated host-only media. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void run_nested(void);
static unsigned lock_depth, pending_nested, phase;

#define main unused_seek_fixture_main
#include "staged_seek.c"
#undef main

static const char *nested_name;
static FRESULT nested_result;

void yield_between_name_and_lookup(void)
{
    if (phase != 1U) return;
    phase = 2U;
    if (lock_depth) pending_nested = 1U;
    else run_nested();
}

static void run_nested(void)
{
    FILINFO info;
    nested_result = f_stat(nested_name, &info);
    phase = 3U;
}

static void create_named_file(const char *name, unsigned marker)
{
    FIL file;
    UINT written = 0;
    assert(f_open(&file, name, FA_CREATE_NEW | FA_WRITE) == FR_OK);
    assert(f_write(&file, &marker, sizeof marker, &written) == FR_OK);
    assert(written == sizeof marker && f_close(&file) == FR_OK);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    disk = fopen(argv[1], "r+b");
    assert(disk && !fseeko(disk, 0, SEEK_END));
    sectors = (LBA_t)(ftello(disk) / 512);
    media = MEDIA_READY;
    format_volume(FM_FAT32, 1, 512);

    FATFS fs;
    assert(f_mount(&fs, "0:", 1) == FR_OK);
    const char *outer = "/shared-prefix-outer-long-file.bin";
    const char *nested = "/shared-prefix-nested-long-file.bin";
    create_named_file(outer, 0x11111111U);
    create_named_file(nested, 0x22222222U);

    FILINFO info;
    assert(f_stat(outer, &info) == FR_OK);
    assert(f_stat(nested, &info) == FR_OK);

    nested_name = nested;
    nested_result = FR_INT_ERR;
    phase = 1U;
    FRESULT outer_result = f_stat(outer, &info);
    assert(phase == 3U && nested_result == FR_OK && outer_result == FR_OK);
#if EXPECT_REENTRANT
    assert(!strcmp(info.fname, outer + 1));
#else
    assert(!strcmp(info.fname, nested + 1));
#endif
    assert(f_stat(outer, &info) == FR_OK);
    assert(f_stat(nested, &info) == FR_OK);
    assert(f_mount(NULL, "0:", 0) == FR_OK && !fclose(disk));
    return 0;
}
