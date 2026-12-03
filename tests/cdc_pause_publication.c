/* Adapted from paps-g c6dc9847: exercise replacement commands while the
 * current public worker decides and publishes a timed-out pause request. */
#include <pthread.h>
static void publication_boundary(int point);
#include "drive-harness.inc"

static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed=PTHREAD_COND_INITIALIZER;
static int boundary,stopped,release_worker,command_done,worker_done;
static unsigned acknowledgments,observed_acks,actual_steps,masked_boundaries;

static void after_publication_irq(void) { publication_boundary(2); }

static void publication_boundary(int point)
{
    if(boundary!=point) return;
    if(irq_depth) {
        assert(point==2 && !irq_restore_hook);
        irq_restore_hook=after_publication_irq;
        masked_boundaries++;
        return;
    }
    assert(!pthread_mutex_lock(&gate));
    boundary=0;stopped=1;
    assert(!pthread_cond_broadcast(&changed));
    while(!release_worker) assert(!pthread_cond_wait(&changed,&gate));
    assert(!pthread_mutex_unlock(&gate));
}

static void later_command_wait(void)
{
    assert(!pthread_mutex_lock(&gate));
    release_worker=1;
    assert(!pthread_cond_broadcast(&changed));
    while(observed_acks==acknowledgments && !worker_done)
        assert(!pthread_cond_wait(&changed,&gate));
    assert(observed_acks!=acknowledgments);
    observed_acks=acknowledgments;
    assert(!pthread_mutex_unlock(&gate));
}

static void actual_ack(void)
{
    assert(!irq_depth);
    assert(!pthread_mutex_lock(&gate));
    acknowledgments++;
    unsigned command_wait=waits;
    assert(!pthread_cond_broadcast(&changed));
    while(!command_done && waits==command_wait)
        assert(!pthread_cond_wait(&changed,&gate));
    assert(!pthread_mutex_unlock(&gate));
}

static void *late_worker(void *unused)
{
    (void)unused;
    do {
        worker_pause_step();actual_steps++;
        assert(actual_steps<=2);
        pause_active=0; /* A queued wake enters the restart checkpoint. */
    } while(cdb.pause_request);
    assert(!pthread_mutex_lock(&gate));
    worker_done=1;
    assert(!pthread_cond_broadcast(&changed));
    assert(!pthread_mutex_unlock(&gate));
    return NULL;
}

static pthread_t start_late_worker(int point,int entry)
{
    boundary=point;stopped=release_worker=command_done=worker_done=0;
    acknowledgments=observed_acks=actual_steps=masked_boundaries=0;
    pause_active=entry==1;waits=0;
    drive_wait_hook=later_command_wait;drive_ack_hook=actual_ack;
    pthread_t thread;
    assert(!pthread_create(&thread,NULL,late_worker,NULL));
    assert(!pthread_mutex_lock(&gate));
    while(!stopped && !worker_done) assert(!pthread_cond_wait(&changed,&gate));
    assert(stopped);
    assert(!pthread_mutex_unlock(&gate));
    return thread;
}

static void finish_late_worker(pthread_t thread)
{
    assert(!pthread_mutex_lock(&gate));
    command_done=release_worker=1;
    assert(!pthread_cond_broadcast(&changed));
    assert(!pthread_mutex_unlock(&gate));
    assert(!pthread_join(thread,NULL));
    assert(!irq_depth && !cdb.pause_request && !irq_restore_hook);
    assert(cdb.part[0].numblocks==2);
    assert(buf_fad_start==123 && buf_fad_end==456);
    check_owners();
}

static void changed_request(void)
{
    unsigned cases=0;
    for(int entry=1;entry<=2;++entry)
    for(int next=0;next<3;++next) {
        ready();cdb.play_type=PLAYTYPE_SECTOR;
        request(0xffffff,0xffffff,0x80);acknowledge_after=-1;
        assert(!play_cd() && waits==500 && cdb.pause_request==-PLAYTYPE_SECTOR);
        pthread_t thread=start_late_worker(1,entry);
        request(next==0?0:next==1?0x8000c8:0x8000fa,0x800032,0);
        assert(!(next==2?play_cd():seek_cd()));
        finish_late_worker(thread);
        assert(cdb.play_type==(next==2?PLAYTYPE_SECTOR:0));
        assert(cdb.fad==(next==0?0xffffffffu:next==1?200u:250u));
        assert(acknowledgments==1 && actual_steps==1);
        cases++;
    }
    assert(cases==6);
    puts("pass: six replaced-request decisions");
}

static void idle_gap(void)
{
    unsigned cases=0;
    for(int type=PLAYTYPE_SECTOR;type<=PLAYTYPE_DIR;++type)
    for(int entry=1;entry<=2;++entry)
    for(unsigned mode=0;mode<=0x80;mode+=0x80)
    for(unsigned home=0;home<2;++home) {
        ready();cdb.play_type=type;
        request(0,0,0);acknowledge_after=-1;
        assert(!seek_cd() && waits==500 && cdb.pause_request==1);
        pthread_t thread=start_late_worker(2,entry);
        assert(!cdb.play_type);
        request(0x8000c8,0x800032,mode);
        assert(!play_cd() && cdb.play_type==PLAYTYPE_SECTOR);
        request(home?0:0x8000e1,0,0);
        assert(!seek_cd());
        finish_late_worker(thread);
        assert(!cdb.play_type && cdb.fad==(home?0xffffffffu:225u));
        assert(cdb.status==(home?STAT_STANDBY:STAT_PAUSE));
        cases++;
    }
    assert(cases==24);
    puts("pass: 24 idle-publication and late-ack sequences");
}

int main(int argc,char **argv)
{
    assert(argc==2);
    if(atoi(argv[1])) idle_gap();else changed_request();
    free(media);
    return 0;
}
