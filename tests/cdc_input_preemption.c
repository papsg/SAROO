/* Adapted from paps-g c3bfa9ef: real input and completion source, with a
 * deterministic higher-priority command at the final IRQ release. */
#include "sector-harness.inc"

static unsigned expected_type, failure_reports, failure_logs, completion_events;
static unsigned reentries;
static u16 hirq;
static TRACK_INFO next_track;

static void failure_event(unsigned flags)
{
    /* The register write is still under the IRQ guard; publication is the
     * following restore, where the replacement-reader hook checks retirement. */
    assert(irq_depth && cdb.play_type == (int)expected_type &&
           cdb.status == STAT_ERROR);
    assert(flags == HIRQ_EFLS && expected_type != PLAYTYPE_SECTOR);
    hirq |= flags;
    completion_events++;
}

#undef HIRQ
#define HIRQ hirq
static void failure_log(const char *format, ...)
{ if (strstr(format, "play end!")) failure_logs++; }
#undef SSLOG
#define SSLOG(category, ...) failure_log(__VA_ARGS__)
static void retire_cdda(void) { }
static void set_peri_report(void)
{
    assert(cdb.status == STAT_ERROR && cdb.play_type == (int)expected_type);
    failure_reports++;
}
#include "log-play-end.inc"
#include "finish-read.inc"

static int failed_input_step(int startup)
{
    BLOCK block;
    if (startup ? get_sector(cdb.fad, NULL) : get_sector(cdb.fad, &block))
        goto _read_error;
    return 1;
#include "read-error-exit.inc"
_restart_wait:
    return 0;
}

static void input_ready(unsigned type, unsigned failure)
{
    setup(2048, 511, 1);
    expected_type=type;
    failure_reports=failure_logs=completion_events=reentries=0;
    irq_restore_hook=NULL;
    seek_result=failure==0 ? FR_DISK_ERR : FR_OK;
    read_result=failure==1 ? FR_DISK_ERR : FR_OK;
    supplied=failure==2 ? 511 : failure==3 ? 511+2048-1 : sizeof cache;
    cdb.play_type=type;
    cdb.status=STAT_PLAY;
    cdb.fad=cdb.play_fad_start=150;
    cdb.play_fad_end=300;
    cdb.rdir_state=type==PLAYTYPE_DIR ? 2 : 3;
    cdb.cdir_pfnum=77;
    cdb.cdir_drend=1;
    hirq=HIRQ_SCDQ|HIRQ_BFUL;
    if (failure==4) { cdb.play_track=NULL; lookup_result=255; }
}

static void verify_retired(void)
{
    assert(!irq_depth && !cdb.play_type && !cdb.play_track);
    assert(cdb.status==STAT_ERROR && failure_reports==1 && failure_logs==1);
    assert(completion_events==(expected_type!=PLAYTYPE_SECTOR));
    assert(hirq==(HIRQ_SCDQ|HIRQ_BFUL|
                  (expected_type==PLAYTYPE_SECTOR ? 0 : HIRQ_EFLS)));
    assert(cdb.rdir_state==(expected_type==PLAYTYPE_DIR ? 0 : 3));
    assert(cdb.cdir_pfnum==(expected_type==PLAYTYPE_DIR ? 0 : 77));
    assert(cdb.cdir_drend==(expected_type!=PLAYTYPE_DIR));
    assert(!cdb.part[0].numblocks && cdb.block_free==0);
    assert(!locked && locks==unlocks);
}

static void next_reader(void)
{
    verify_retired();
    reentries++;
    next_track=tracks[0];
    cdb.play_track=&next_track;
    cdb.play_type=PLAYTYPE_SECTOR;
    cdb.status=STAT_SEEK;
    cdb.fad=177;
    cdb.play_fad_start=175;
    cdb.play_fad_end=333;
}

int main(int argc, char **argv)
{
    assert(argc==2);
    int preempt=atoi(argv[1]);
    assert(preempt==0 || preempt==1);
    unsigned cases=0;
    for(unsigned type=PLAYTYPE_SECTOR;type<=PLAYTYPE_DIR;++type)
    for(unsigned failure=0;failure<5;++failure) {
        input_ready(type,failure);
        if(preempt) irq_restore_hook=next_reader;
        assert(failed_input_step(failure==4)==0);
        if(preempt) {
            assert(reentries==1 && cdb.play_type==PLAYTYPE_SECTOR &&
                   cdb.status==STAT_SEEK && cdb.play_track==&next_track &&
                   cdb.fad==177 && cdb.play_fad_start==175 &&
                   cdb.play_fad_end==333);
        } else verify_retired();
        cases++;
    }
    assert(cases==15);
    puts("pass: 15 input-failure ownership cases");
    return 0;
}
