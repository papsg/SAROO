/* Adapted from paps-g 482d27d8. Link the menu CD reader to the selected
 * MCU GETDEL/DataEnd functions; only the physical FIFO is modeled. */
#define CDC_BOUNDS_MAIN mcu_bounds_fixture_main
#include "cdc_bounds.c"
#undef CDC_BOUNDS_MAIN

static unsigned fifo_read_pos;

void mcu_transfer_prepare(const uint8_t *data, unsigned bytes)
{
    assert(bytes == 2048 || bytes == 2324);
    setup(1, 199);
    cdb.sector_size = 2048;
    memset(cdb.block[0].data, 0, 24);
    cdb.block[0].data[15] = 2;
    cdb.block[0].data[18] = bytes == 2324 ? 0x20 : 0;
    memcpy(cdb.block[0].data + 24, data, bytes);
    cdb.cr3 = cdb.cr2 = 0;
    cdb.cr4 = 1;
    fifo_words = fifo_status = fifo_read_pos = 0;
    assert(get_del_sector_data() == HIRQ_DRDY && fifo_words == bytes / 2);
    for (unsigned i = 0; i < bytes / 2; ++i)
        assert(fifo_output[i] == (data[2 * i] | (u16)data[2 * i + 1] << 8));
}

uint32_t mcu_transfer_read32(void)
{
    assert(fifo_read_pos + 2 <= fifo_words);
    uint32_t value = fifo_output[fifo_read_pos];
    value |= (uint32_t)fifo_output[fifo_read_pos + 1] << 16;
    fifo_read_pos += 2;
    return value;
}

unsigned mcu_transfer_end(unsigned consumed)
{
    assert(!(consumed & 1) && consumed / 2 == fifo_read_pos && fifo_read_pos <= fifo_words);
    fifo_status = fifo_words - consumed / 2;
    assert(end_trans() == HIRQ_EHST && !cdb.trans_type && cdb.block_free == 200);
    check_owners();
    unsigned reported = ((unsigned)(reply[0] & 255) << 16) | reply[1];
    assert(reported == fifo_words); /* DataEnd reports produced, not consumed. */
    return reported;
}
