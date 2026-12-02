/* Adapted from paps-g 7b490a72, the SSR-036 whole-worker witness.
 * Mode 6 (a separate inherited delay finding) is deliberately not admitted. */
/* Whole current worker + real current FatFs, synthetic FAT32 only.
 * Host storage completion/100Hz timing and priority handoff are explicit models. */
#include <pthread.h>
#include <setjmp.h>
#include <string.h>
/* The maintained copy fixture installs an explicit counted-copy boundary. */
#undef memcpy
#include "drive-harness.inc"
#include "diskio.h"

#define IMAGE_BYTES (64u*1024u*1024u)
#define FILE_BYTES (1024u*1024u)
#define FIRST_FAD 620u
#define PLAY_END 650u
#define ADMITTED_END 20u

static FILE *card;
static FATFS volume;
static FIL stream;
static LBA_t card_sectors;
static unsigned media_reads,media_writes,fat_reads;
static int constructing,observe_io;
static pthread_mutex_t ff_lock;
static void fat_completion(void);

int ff_mutex_create(int vol) { assert(!vol);return !pthread_mutex_init(&ff_lock,NULL); }
void ff_mutex_delete(int vol) { assert(!vol);assert(!pthread_mutex_destroy(&ff_lock)); }
int ff_mutex_take(int vol) { assert(!vol);return !pthread_mutex_lock(&ff_lock); }
void ff_mutex_give(int vol) { assert(!vol);assert(!pthread_mutex_unlock(&ff_lock)); }
DSTATUS disk_initialize(BYTE drive) { return drive?STA_NOINIT:0; }
DSTATUS disk_status(BYTE drive) { return drive?STA_NOINIT:0; }
DRESULT disk_read(BYTE drive,BYTE *out,LBA_t sector,UINT count)
{
    assert(!drive && count && sector+count<=card_sectors);media_reads++;
    assert(!fseeko(card,(off_t)sector*512,SEEK_SET));
    assert(fread(out,512,count,card)==count);
    if(observe_io && sector>=volume.fatbase && sector<volume.fatbase+volume.fsize) {
        assert(count==1);fat_reads++;fat_completion();
    }
    return RES_OK;
}
DRESULT disk_write(BYTE drive,const BYTE *data,LBA_t sector,UINT count)
{
    assert(constructing && !drive && count && sector+count<=card_sectors);media_writes++;
    assert(!fseeko(card,(off_t)sector*512,SEEK_SET));
    assert(fwrite(data,512,count,card)==count);return RES_OK;
}
DRESULT disk_ioctl(BYTE drive,BYTE command,void *out)
{
    assert(!drive);
    if(command==CTRL_SYNC)return fflush(card)?RES_ERROR:RES_OK;
    if(command==GET_SECTOR_COUNT){*(LBA_t*)out=card_sectors;return RES_OK;}
    if(command==GET_BLOCK_SIZE){*(DWORD*)out=1;return RES_OK;}
    return RES_PARERR;
}
static u32 le32(const u8 *p) { return p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }
static void store32(u8 *p,u32 v) { for(unsigned i=0;i<4;i++)p[i]=(u8)(v>>(8*i)); }
static u8 pattern(u32 offset) { return (u8)(((offset/512)*17+(offset%512)*3+0x5a)%251); }
static void raw_read(u32 pos,void *data,unsigned bytes)
{
    assert(pos<=IMAGE_BYTES && bytes<=IMAGE_BYTES-pos);
    assert(!fseeko(card,pos,SEEK_SET));assert(fread(data,1,bytes,card)==bytes);
}
static void raw_write(u32 pos,const void *data,unsigned bytes)
{
    assert(constructing && pos<=IMAGE_BYTES && bytes<=IMAGE_BYTES-pos);
    assert(!fseeko(card,pos,SEEK_SET));assert(fwrite(data,1,bytes,card)==bytes);
}
static void create_image(const char *path)
{
    constructing=1;card=fopen(path,"w+b");assert(card);
    assert(!fseeko(card,IMAGE_BYTES-1,SEEK_SET));assert(fputc(0,card)==0);assert(!fflush(card));
    card_sectors=IMAGE_BYTES/512;
    BYTE work[32768];MKFS_PARM options={.fmt=FM_FAT32|FM_SFD,.n_fat=2,.au_size=512};
    assert(f_mkfs("0:",&options,work,sizeof work)==FR_OK);
    assert(f_mount(&volume,"0:",1)==FR_OK && volume.fs_type==3 && volume.csize==1 && volume.n_fats==2);
    assert(f_open(&stream,"/STREAM.BIN",FA_CREATE_NEW|FA_WRITE)==FR_OK);
    u8 *content=malloc(FILE_BYTES);assert(content);
    for(u32 i=0;i<FILE_BYTES;i++)content[i]=pattern(i);
    UINT count;assert(f_write(&stream,content,FILE_BYTES,&count)==FR_OK && count==FILE_BYTES);
    u32 first=stream.obj.sclust;
    u32 dir_sector=(u32)stream.dir_sect;
    unsigned dir_offset=(unsigned)(stream.dir_ptr-volume.win);
    u32 fatbase=(u32)volume.fatbase,database=(u32)volume.database,fatsize=volume.fsize,nfat=volume.n_fatent;
    assert(dir_offset<=480 && fatsize*512<8*1024*1024 && nfat>68522);
    assert(f_close(&stream)==FR_OK);assert(f_mount(NULL,"0:",0)==FR_OK);assert(!fflush(card));
    u8 *fat=malloc(fatsize*512),*mirror=malloc(fatsize*512),*used=calloc(nfat,1);
    assert(fat && mirror && used);raw_read(fatbase*512,fat,fatsize*512);
    raw_read((fatbase+fatsize)*512,mirror,fatsize*512);assert(!memcmp(fat,mirror,fatsize*512));
    unsigned clusters=FILE_BYTES/512;u32 current=first;
    for(unsigned i=0;i<clusters;i++) {
        assert(current>=3 && current<nfat && !used[current]);used[current]=1;
        u32 next=le32(fat+current*4)&0x0fffffff;
        store32(fat+current*4,le32(fat+current*4)&0xf0000000);
        if(i+1<clusters){assert(next>=3 && next<nfat);current=next;}
        else assert(next>=0x0ffffff8);
    }
    u32 *ids=malloc(clusters*sizeof *ids);assert(ids);
    for(unsigned i=0;i<clusters;i++) {
        ids[i]=3000+(i*131u)%65521u;
        assert(ids[i]<nfat && !used[ids[i]] && !(le32(fat+ids[i]*4)&0x0fffffff));used[ids[i]]=2;
    }
    for(unsigned i=0;i<clusters;i++) {
        u32 next=i+1<clusters?ids[i+1]:0x0fffffff;
        store32(fat+ids[i]*4,(le32(fat+ids[i]*4)&0xf0000000)|next);
        raw_write((database+ids[i]-2)*512,content+i*512,512);
    }
    raw_write(fatbase*512,fat,fatsize*512);raw_write((fatbase+fatsize)*512,fat,fatsize*512);
    u8 entry[32];raw_read(dir_sector*512+dir_offset,entry,sizeof entry);
    assert(!memcmp(entry,"STREAM  BIN",11) && le32(entry+28)==FILE_BYTES);
    entry[20]=(u8)(ids[0]>>16);entry[21]=(u8)(ids[0]>>24);
    entry[26]=(u8)ids[0];entry[27]=(u8)(ids[0]>>8);raw_write(dir_sector*512+dir_offset,entry,sizeof entry);
    assert(!fflush(card));assert(f_mount(&volume,"0:",1)==FR_OK);
    assert(f_open(&stream,"/STREAM.BIN",FA_READ)==FR_OK && f_size(&stream)==FILE_BYTES && stream.obj.sclust==ids[0]);
    memset(content,0,FILE_BYTES);assert(f_read(&stream,content,FILE_BYTES,&count)==FR_OK && count==FILE_BYTES);
    for(u32 i=0;i<FILE_BYTES;i++)assert(content[i]==pattern(i));
    assert(f_close(&stream)==FR_OK && f_mount(NULL,"0:",0)==FR_OK && !fclose(card));
    printf("created FAT32 sectors=%u cluster_bytes=512 file_bytes=%u fragmented_clusters=%u first=%u fat_sectors=%u mirrored=1 payload_validated=%u\n",
        (unsigned)card_sectors,FILE_BYTES,clusters,ids[0],fatsize,FILE_BYTES);
    free(ids);free(used);free(mirror);free(fat);free(content);
}

static void validate_open_file(void)
{
    assert(!observe_io && !constructing && volume.dirbase==2 && volume.fsize*512<8*1024*1024);
    u8 *fat=malloc(volume.fsize*512),*mirror=malloc(volume.fsize*512),*data=malloc(FILE_BYTES);
    assert(fat && mirror && data);
    raw_read((u32)volume.fatbase*512,fat,volume.fsize*512);
    raw_read((u32)(volume.fatbase+volume.fsize)*512,mirror,volume.fsize*512);
    assert(!memcmp(fat,mirror,volume.fsize*512));
    unsigned allocated=0;for(u32 c=2;c<volume.n_fatent;c++)allocated+=(le32(fat+c*4)&0x0fffffff)!=0;
    assert(allocated==FILE_BYTES/512+1 && (le32(fat+8)&0x0fffffff)>=0x0ffffff8);
    u32 current=stream.obj.sclust;
    for(unsigned i=0;i<FILE_BYTES/512;i++) {
        assert(current==3000+(i*131u)%65521u);
        u32 next=le32(fat+current*4)&0x0fffffff;
        if(i+1<FILE_BYTES/512)current=next;else assert(next>=0x0ffffff8);
    }
    DWORD free_clusters;FATFS *actual;
    assert(f_getfree("0:",&free_clusters,&actual)==FR_OK && actual==&volume);
    assert(free_clusters==volume.n_fatent-2-allocated);
    UINT count;assert(f_read(&stream,data,FILE_BYTES,&count)==FR_OK && count==FILE_BYTES);
    for(u32 i=0;i<FILE_BYTES;i++)assert(data[i]==pattern(i));
    assert(f_close(&stream)==FR_OK && f_open(&stream,"/STREAM.BIN",FA_READ)==FR_OK && !f_tell(&stream));
    printf("validated FAT32 mirrored=1 allocated=%u free=%u chain_clusters=%u payload=%u read_only=1\n",allocated,(unsigned)free_clusters,FILE_BYTES/512,FILE_BYTES);
    free(data);free(mirror);free(fat);
}

static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed=PTHREAD_COND_INITIALIZER;
static jmp_buf finish_worker;
static unsigned scenario,old_waits,new_waits,old_sequence,acks,disk_tokens,admitted,pressures,fs_depth;
static unsigned disk_acquires,delay_calls,delay_us,delay_at_ack;
static int io_started,old_done,boundary,new_waiting,new_done,query_requested,query_done;
static int boundary_request,helper_request,helper_result,public_status,periodic_status=-1;
static uint64_t clock_us,io_start_tick,old_timeout_tick;
static int play_delay,sector_delay,sem_wait_disc=7,mounted_disc=0,next_disc=-1;
enum { osErrorTimeout=-2 };
static int before_capture(void) { return scenario==3 || scenario==5; }
static void lock_gate(void) { assert(!pthread_mutex_lock(&gate)); }
static void unlock_gate(void) { assert(!pthread_mutex_unlock(&gate)); }
static void signal_gate(void) { assert(!pthread_cond_broadcast(&changed)); }
static void wait_gate(void) { assert(!pthread_cond_wait(&changed,&gate)); }
static uint64_t tick(void) { return clock_us/10000; }
static void old_wait(void)
{
    lock_gate();old_waits++;assert(old_waits<=500);old_sequence++;
    uint64_t deadline=tick()+2;signal_gate();while(tick()<deadline)wait_gate();unlock_gate();
}
static void new_wait(void)
{
    lock_gate();new_waits++;assert(new_waits==1);new_waiting=1;signal_gate();
    while(!acks)wait_gate();unlock_gate();
}
static void wake_disk(void)
{
    lock_gate();wakeups++;disk_tokens=1;signal_gate();unlock_gate();
}
static void acknowledged(void)
{
    lock_gate();acks++;assert(acks==1);delay_at_ack=delay_us;signal_gate();
    if(scenario!=2)while(!new_done)wait_gate();unlock_gate();
}
static void fat_completion(void)
{
    lock_gate();
    if(!io_started) {
        io_started=1;io_start_tick=tick();signal_gate();while(!old_done && !old_sequence)wait_gate();
    }
    unsigned seq=old_sequence;clock_us+=20000;signal_gate();
    while(!old_done && old_sequence==seq)wait_gate();
    unlock_gate();
}
static void *command_task(void *unused)
{
    (void)unused;
    if(scenario>=6)goto wait_for_query;
    lock_gate();while(!io_started)wait_gate();unlock_gate();
    drive_wait_hook=old_wait;
    request(0xffffff,scenario==1?0xffffff:0,scenario==1?0xff:0);
    cdb.cr1|=scenario==1?0x1000:0x1100;cdc_cmd_process();
    assert(old_waits==500 && cdb.play_type==PLAYTYPE_SECTOR && cdb.pause_request==(scenario==1?-PLAYTYPE_SECTOR:1));
    assert((reply[0]>>8)&STAT_WAIT);
    lock_gate();old_timeout_tick=tick();old_done=1;signal_gate();
    if(scenario==2){unlock_gate();return NULL;}
    while(!boundary)wait_gate();unlock_gate();
    /* Public nonincoming selector reset frees the full pool without pausing
     * the current CD input,then the actual retained PLAY supersedes SEEK. */
    assert(cdb.pause_request==(scenario==1?-PLAYTYPE_SECTOR:1));
    cdb.cr1=0x4800;cdb.cr2=0;cdb.cr3=0x0100;cdb.cr4=0;cdc_cmd_process();
    assert(cdb.block_free==MAX_BLOCKS && !cdb.part[1].numblocks);
    drive_wait_hook=new_wait;
    request(0xffffff,0xffffff,0xff);cdb.cr1|=0x1000;cdc_cmd_process();
    assert(!cdb.pause_request && cdb.play_type==PLAYTYPE_SECTOR && cdb.fad==FIRST_FAD);
    lock_gate();new_done=1;signal_gate();unlock_gate();
wait_for_query:
    lock_gate();while(!query_requested)wait_gate();unlock_gate();
    cdb.cr1=cdb.cr2=cdb.cr3=cdb.cr4=0;cdc_cmd_process();public_status=reply[0]>>8;
    lock_gate();query_done=1;signal_gate();unlock_gate();return NULL;
}
static int checkpoint_ack(void)
{
    if(scenario==2) {
        boundary_request=helper_request=cdb.pause_request;
        helper_result=acknowledge_drive_request();assert(!helper_result);return helper_result;
    }
    lock_gate();boundary_request=cdb.pause_request;
    if(!boundary){boundary=1;signal_gate();}
    while(!new_waiting)wait_gate();helper_request=cdb.pause_request;unlock_gate();
    helper_result=acknowledge_drive_request();assert(helper_result>0);return helper_result;
}
static unsigned mounted_once;
static int osSemaphoreAcquire(int semaphore,int ticks)
{
    assert(semaphore==7 && ticks>0);disk_acquires++;
    if(!mounted_once) {
        mounted_once=1;cdb.status=STAT_PAUSE;cdb.play_type=0;
        request(0x800000|FIRST_FAD,0x800000|(PLAY_END-FIRST_FAD),0);cdb.cr1|=0x1000;cdc_cmd_process();
        assert(cdb.play_type==PLAYTYPE_SECTOR && cdb.fad==FIRST_FAD);
    } else if(scenario==2 && acks) {
        assert(!cdb.play_type && cdb.status==STAT_PAUSE && admitted==0);longjmp(finish_worker,1);
    }
    lock_gate();
    assert(disk_tokens);disk_tokens=0;
    if(disk_acquires==2 && before_capture()) {
        boundary=1;signal_gate();while(!new_waiting)wait_gate();
    }
    unlock_gate();return 0;
}
static void integration_service_gate(int phase)
{
    assert(phase==1);
    if(admitted==ADMITTED_END) {
        periodic_status=reply[0]>>8;
        lock_gate();query_requested=1;signal_gate();while(!query_done)wait_gate();unlock_gate();
        longjmp(finish_worker,1);
    }
}
static int observe_delay(int us)
{
    assert(us>0);delay_calls++;delay_us+=(unsigned)us;
    lock_gate();clock_us+=(us?(((uint64_t)us+9)/10+1)*10:30);unlock_gate();
    return 0;
}
static void fs_lock(void) { assert(!fs_depth);fs_depth=1; }
static void fs_unlock(void) { assert(fs_depth==1);fs_depth=0; }
static u16 buf_fad_offset,buf_fad_size;
static u8 buf_subcode_mode;
_Alignas(4) static u8 sector_storage[0x8000];
static u8 *sector_buffer=sector_storage;
static void subcode_convert(void) { abort(); }
#include "actual-disc-read.inc"
#include "actual-sector-input.inc"
static void memcpy32(void *dest,const void *src,int bytes)
{
    assert(bytes>=0 && !(bytes&3));memcpy(dest,src,(unsigned)bytes);
}
#include "actual-filter.inc"
static int observe_filter(TRACK_INFO *track,BLOCK *block)
{
    int result=filter_sector(track,block);
    if(result==2){pressures++;assert(scenario<6 && pressures==1 && !admitted && !cdb.block_free);}
    else {assert(!result);admitted++;}
    return result;
}
int diskio_reset(void) { abort(); }
static void integration_log(const char *s,int r,int a,int b) { (void)s;(void)r;(void)a;(void)b;abort(); }
static int load_disc(int disc,int flags) { (void)disc;(void)flags;abort(); }
static void unload_disc(void) { abort(); }
static int fill_audio_buffer(u8 *data) { (void)data;abort(); }
static void spi2_flush(void) { abort(); }
static void publish_subrw(int fad) { (void)fad;assert(!buf_subcode_mode); }
static int handle_diread(void) { abort(); }
static void advance_file_unit(void) { abort(); }
static int service_tray(void) { assert(!disc_removed);return 0; }
static int scan_sector(BLOCK *block,u32 start,u32 end)
{ (void)block;(void)start;(void)end;abort(); }
#define led_event(...) ((void)0)
#define acknowledge_drive_request checkpoint_ack
#define hw_delay observe_delay
#define filter_sector observe_filter
#define disk_task whole_disk_task
#include "whole-disk-task.inc"
#undef disk_task
#undef filter_sector
#undef hw_delay
#undef acknowledge_drive_request

static int run_image(const char *path,unsigned mode)
{
    scenario=mode;assert(scenario<8 && scenario!=6);card=fopen(path,"rb");assert(card);
    assert(!fseeko(card,0,SEEK_END));card_sectors=(LBA_t)ftello(card)/512;assert(card_sectors==IMAGE_BYTES/512);
    assert(f_mount(&volume,"0:",1)==FR_OK && volume.fs_type==3 && volume.csize==1 && volume.n_fats==2);
    assert(f_open(&stream,"/STREAM.BIN",FA_READ)==FR_OK && f_size(&stream)==FILE_BYTES);
    validate_open_file();
    ready();cdb.track_num=1;media[0].fad_end=150+FILE_BYTES/2048-1;media[0].fp=&stream;
    test_track_size(&media[0],2048);
    buf_fad_start=buf_fad_end=buf_fad_offset=buf_fad_size=buf_subcode_mode=0;
    assert(TRACK_SIZE(&media[0])==2048 && !media[0].pregap && !media[0].postgap);
    cdb.play_type=0;cdb.cddev_filter=0;cdb.filter[0].mode=0;cdb.filter[0].c_true=0;cdb.filter[0].c_false=0xff;
    free_partition(&cdb.part[0]);
    for(unsigned i=0;scenario<6 && i<MAX_BLOCKS;i++) {
        BLOCK *block=alloc_block();assert(block);block->size=2048;block->fad=150+i;append_block(&cdb.part[1],block);
    }
    assert(cdb.block_free==(scenario<6?0:MAX_BLOCKS) && !cdb.part[0].numblocks);
    assert(cdb.part[1].numblocks==(scenario<6?MAX_BLOCKS:0));
    whole_wakeup_hook=copy_wakeup_hook=wake_disk;drive_ack_hook=acknowledged;
    play_delay=(scenario==4 || scenario==5)?20000:0;observe_io=1;
    if(scenario>=6)old_done=1;
    pthread_t command;assert(!pthread_create(&command,NULL,command_task,NULL));
    if(!setjmp(finish_worker))whole_disk_task(NULL);
    assert(!pthread_join(command,NULL));observe_io=0;
    assert(!fs_depth && !irq_depth && fat_reads>500);
    if(scenario<6)assert(old_waits==500 && old_timeout_tick-io_start_tick==1000 && pressures==1);
    else assert(!old_waits && !pressures && !acks);
    int valid;
    if(scenario==2) {
        assert(!cdb.play_type && admitted==0 && !new_waits && cdb.part[1].numblocks==MAX_BLOCKS);
        cdb.cr1=cdb.cr2=cdb.cr3=cdb.cr4=0;cdc_cmd_process();public_status=reply[0]>>8;
        valid=cdb.status==STAT_PAUSE && public_status==STAT_PAUSE;
    } else {
        assert(admitted==ADMITTED_END && cdb.play_type==PLAYTYPE_SECTOR && cdb.fad==FIRST_FAD+ADMITTED_END);
        assert(cdb.part[0].numblocks==ADMITTED_END && cdb.block_free==MAX_BLOCKS-ADMITTED_END && new_waits==(scenario<6?1u:0u));
        BLOCK *block=cdb.part[0].head;
        for(unsigned i=0;i<ADMITTED_END;i++,block=block->next) {
            assert(block && block->fad==FIRST_FAD+i);
            for(unsigned j=0;j<2048;j++)assert(block->data[24+j]==pattern((FIRST_FAD+i-150)*2048+j));
        }
        assert(!block);
        valid=cdb.status==STAT_PLAY && public_status==STAT_PLAY && periodic_status==(STAT_PLAY|STAT_PERI) && (scenario>=6 || delay_us==delay_at_ack);
    }
    check_owners();
    printf("mode=%u old_waits=%u timeout_ticks=%llu fat_reads=%u io_ticks=%llu before=%d boundary_request=%d helper_request=%d ack_result=%d admitted=%u pressure=%u state=%u public=%02x periodic_decimal=%d delay_total=%u delay_at_ack=%u pending_wake=%u valid=%d\n",
        scenario,old_waits,(unsigned long long)(scenario<6?old_timeout_tick-io_start_tick:0),fat_reads,(unsigned long long)(tick()-io_start_tick),before_capture(),boundary_request,helper_request,helper_result,admitted,pressures,cdb.status,public_status,periodic_status,delay_us,delay_at_ack,disk_tokens,valid);
    assert(!media_writes && f_close(&stream)==FR_OK && f_mount(NULL,"0:",0)==FR_OK && !fclose(card));free(media);
    return valid?0:42;
}
int main(int argc,char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);assert(argc>=3);
    if(!strcmp(argv[1],"create")){assert(argc==3);create_image(argv[2]);return 0;}
    assert(!strcmp(argv[1],"run") && argc==4);return run_image(argv[2],(unsigned)atoi(argv[3]));
}
