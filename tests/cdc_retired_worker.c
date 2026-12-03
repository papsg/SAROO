/* Adapted from paps-g 218dcb45: queued wakes and final-reader preemption
 * through current public drive commands and extracted worker checkpoints. */
#include "drive-harness.inc"

static u32 buf_fad_offset, buf_fad_size;
static u8 buf_subcode_mode;
static u8 sector_storage[0x8000];
static u8 *sector_buffer=sector_storage;
static unsigned startup_inputs, idle_logs, new_commands;
static int replace_on_retire;
static CDBLOCK replacement;

static int read_disc_bytes(FIL *fp, u32 position, u32 bytes)
{ (void)fp;(void)position;(void)bytes;abort(); }
static void subcode_convert(void) { abort(); }
#include "sector-input.inc"

static int startup_sector(int fad, BLOCK *block)
{
    assert(!block);
    startup_inputs++;
    return get_sector(fad,block);
}

static void completion_yield(void)
{
    if(!replace_on_retire) return;
    assert(!irq_depth && !cdb.play_type);
    int operation=replace_on_retire;
    replace_on_retire=0;
    request(0x8000c8,0x800032,0);
    if(operation==1) assert(!seek_cd());
    else assert(!play_cd());
    assert(cdb.index==2 && cdb.fad==200);
    replacement=cdb;
    new_commands++;
}

#define get_sector startup_sector
#include "retired-worker.inc"
#undef get_sector

static void initialize(void)
{
    ready();
    startup_inputs=idle_logs=new_commands=0;
    replace_on_retire=0;
}

static void queued_pause_wake(void)
{
    unsigned count=0;
    const u32 destinations[]={0,0xffffff,0x8000c8,0x102};
    for(int type=PLAYTYPE_SECTOR;type<=PLAYTYPE_DIR;++type)
    for(unsigned i=0;i<sizeof destinations/sizeof *destinations;++i) {
        initialize();cdb.play_type=type;
        request(destinations[i],0,0);
        assert(!seek_cd());
        assert(wakeups==1 && waits==1 && !cdb.pause_request && !cdb.play_type);
        CDBLOCK settled=cdb;
        assert(retired_worker_step(0)==0);
        assert(!memcmp(&settled,&cdb,sizeof cdb));
        assert(!startup_inputs && idle_logs==1);
        check_owners();count++;
    }
    assert(count==12);
    puts("pass: 12 queued pause wakes");
}

static void idle_states(void)
{
    unsigned count=0;
    const unsigned states[]={STAT_BUSY,STAT_PAUSE,STAT_STANDBY,STAT_PLAY,
        STAT_SEEK,STAT_SCAN,STAT_OPEN,STAT_NODISC,STAT_RETRY,STAT_ERROR,STAT_FATAL};
    for(unsigned s=0;s<sizeof states/sizeof *states;++s)
    for(unsigned home=0;home<2;++home) {
        initialize();cdb.play_type=0;cdb.status=states[s];
        cdb.play_track=NULL;
        if(home) cdb.fad=0xffffffff;
        CDBLOCK before=cdb;
        for(unsigned queued=0;queued<3;++queued) assert(retired_worker_step(0)==0);
        assert(!memcmp(&before,&cdb,sizeof cdb));
        assert(!startup_inputs && idle_logs==3);
        cdb.status=STAT_PAUSE;
        request(0x8000c8,0x800032,0);
        assert(!play_cd() && cdb.play_type==PLAYTYPE_SECTOR);
        assert(retired_worker_step(0)==1 && startup_inputs==1);
        assert(cdb.index==2 && cdb.fad==200);
        check_owners();count++;
    }
    assert(count==22);
    puts("pass: 22 idle status and restart cases");
}

static void retirement_preemption(void)
{
    unsigned count=0;
    for(int type=PLAYTYPE_SECTOR;type<=PLAYTYPE_FILE;++type)
    for(int operation=1;operation<=2;++operation) {
        initialize();cdb.play_type=type;
        cdb.fad=cdb.play_fad_end;cdb.index=3;
        replace_on_retire=operation;
        assert(retired_worker_step(1)==0 && new_commands==1);
        assert(!memcmp(&replacement,&cdb,sizeof cdb));
        assert(cdb.index==2 && cdb.fad==200);
        check_owners();count++;
    }
    assert(count==4);
    puts("pass: four terminal command preemptions");
}

int main(int argc, char **argv)
{
    assert(argc==2);
    switch(atoi(argv[1])) {
        case 0:queued_pause_wake();break;
        case 1:idle_states();break;
        case 2:retirement_preemption();break;
        default:abort();
    }
    return 0;
}
