/* Adapted from paps-g private b483124c. QEMU CPU, no SAROO devices.
 * Native ARM RTX allocation/lifecycle fixture.
 * Complete selected providers are included unchanged. Service calls are entered
 * directly; exception return and the deferred ISR queue are explicit boundaries.
 * Allocators, pool lists, saved register layouts and scheduler lists are real. */
#include <stdint.h>
#include <stddef.h>
#include "rtx_lib.h"

static unsigned cases, assertions, init_events, failed_allocs, successful_frees;
static uint32_t trace = 2166136261U;
static void output(const char *text) {
    register uint32_t operation __asm__("r0") = 4;
    register const char *argument __asm__("r1") = text;
    __asm__ volatile("bkpt 0xab" : "+r"(operation) : "r"(argument) : "memory");
}
static void number(uint32_t value) {
    char text[11] = "0x00000000";
    for (unsigned i = 0; i < 8; i++)
        text[9-i] = "0123456789abcdef"[(value >> (i*4)) & 15];
    output(text);
}
__attribute__((noreturn)) static void finish(unsigned status) {
    uint32_t block[2] = {0x20026, status};
    register uint32_t operation __asm__("r0") = 0x20;
    register uint32_t *argument __asm__("r1") = block;
    __asm__ volatile("bkpt 0xab" : "+r"(operation) : "r"(argument) : "memory");
    for (;;) {}
}
static void require(int valid, unsigned line) {
    assertions++;
    if (!valid) { output("FAIL line="); number(line); output("\n"); finish(1); }
}
#define CHECK(x) require(!!(x), __LINE__)
static void complete(unsigned tag) { cases++; trace = (trace ^ tag) * 16777619U; }
uint32_t osRtxErrorNotify(uint32_t code, void *object) {
    (void)object; output("RTX error="); number(code); finish(2);
}
static os_object_t *deferred;
/* Explicit single-slot fixture boundary. The separate IRQ/PendSV fixtures
 * exercise the real deferred ring and its saturation policy. */
uint32_t osRtxPostProcessTry(os_object_t *object) {
    if (deferred != NULL) return 0U;
    deferred = object; return 1U;
}
void osRtxPostProcess(os_object_t *object) {
    CHECK(osRtxPostProcessTry(object) != 0U);
}
void EvrRtxMemoryInit(void *mem, uint32_t size, uint32_t status) {
    (void)mem; (void)size; (void)status; init_events++;
}
void EvrRtxMemoryAlloc(void *mem, uint32_t size, uint32_t type, void *block) {
    (void)mem; (void)size; (void)type; failed_allocs += block == NULL;
}
void EvrRtxMemoryFree(void *mem, void *block, uint32_t status) {
    (void)mem; (void)block; CHECK(status == 1); successful_frees++;
}
void EvrRtxMemoryBlockFree(osRtxMpInfo_t *pool, void *block, int32_t status) {
    (void)pool; (void)block; CHECK(status == osOK); successful_frees++;
}

osRtxInfo_t osRtxInfo;
static uint64_t common_memory[32768/8];
static uint64_t fixed_stacks[2][512/8];
static os_thread_t fixed_threads[3];
static os_mutex_t fixed_mutexes[3];
static os_semaphore_t fixed_semaphores[3];
static os_mp_info_t stack_pool, thread_pool, mutex_pool, semaphore_pool;
static void *isr_data[8];
const osRtxConfig_t osRtxConfig = {
    .flags = osRtxConfigPrivilegedMode | osRtxConfigStackWatermark,
    .tick_freq = 1000, .isr_queue = {.data = isr_data, .max = 8},
    .mem = {.common_addr = common_memory, .common_size = sizeof(common_memory)},
#if TEST_FIXED_POOLS
    .mpi = {.stack = &stack_pool, .thread = &thread_pool,
            .mutex = &mutex_pool, .semaphore = &semaphore_pool},
#endif
    .thread_stack_size = 512
};

#include "selected_thread.c"
#include "selected_mutex.c"
#include "selected_semaphore.c"
#include "selected_memory.c"
#include "selected_mempool.c"
#include "kernel-initialize.inc"

static os_thread_t main_thread, waiters[3], caller_thread;
static uint64_t main_stack[128], waiter_stacks[3][128], caller_stack[128];
static void entry(void *argument) { (void)argument; CHECK(0); }
static void pool_descriptors(void) {
    stack_pool = (os_mp_info_t){.max_blocks=2, .block_size=512, .block_base=fixed_stacks};
    thread_pool = (os_mp_info_t){.max_blocks=3, .block_size=sizeof(os_thread_t), .block_base=fixed_threads};
    mutex_pool = (os_mp_info_t){.max_blocks=3, .block_size=sizeof(os_mutex_t), .block_base=fixed_mutexes};
    semaphore_pool = (os_mp_info_t){.max_blocks=3, .block_size=sizeof(os_semaphore_t), .block_base=fixed_semaphores};
}
static uint32_t used(void) { return ((mem_head_t *)common_memory)->used; }
static void idle_allocations(void) {
    CHECK(used() == sizeof(mem_head_t) + sizeof(mem_block_t));
    CHECK(stack_pool.used_blocks == 0 && thread_pool.used_blocks == 0);
    CHECK(mutex_pool.used_blocks == 0 && semaphore_pool.used_blocks == 0);
#if OS_OBJ_MEM_USAGE
    CHECK(osRtxThreadMemUsage.cnt_alloc == osRtxThreadMemUsage.cnt_free);
    CHECK(osRtxMutexMemUsage.cnt_alloc == osRtxMutexMemUsage.cnt_free);
    CHECK(osRtxSemaphoreMemUsage.cnt_alloc == osRtxSemaphoreMemUsage.cnt_free);
    CHECK(osRtxMemoryPoolMemUsage.cnt_alloc == osRtxMemoryPoolMemUsage.cnt_free);
#endif
}
static void caller_init(os_thread_t *thread, void *stack, unsigned priority) {
    memset(thread, 0, sizeof(*thread));
    thread->id = osRtxIdThread; thread->priority = thread->priority_base = priority;
    thread->stack_mem = stack; thread->stack_size = 1024;
    thread->sp = (uint32_t)stack + 1024 - 64;
    thread->stack_frame = STACK_FRAME_INIT_VAL;
    ((uint32_t *)stack)[0] = osRtxStackMagicWord;
}
static void reset(void) {
    memset(&osRtxInfo, 0, sizeof(osRtxInfo));
    memset(common_memory, 0xCC, sizeof(common_memory));
    deferred = NULL; pool_descriptors();
    unsigned before = init_events;
    CHECK(svcRtxKernelInitialize() == osOK);
    CHECK(init_events == before + 4); /* Includes three invalid/null init hooks. */
    CHECK(osRtxInfo.mem.stack == common_memory);
    CHECK(osRtxInfo.mem.mp_data == common_memory);
    CHECK(osRtxInfo.mem.mq_data == common_memory);
    CHECK(osRtxInfo.mpi.thread == osRtxConfig.mpi.thread);
    CHECK(osRtxInfo.mpi.stack == osRtxConfig.mpi.stack);
    CHECK(osRtxInfo.mpi.mutex == osRtxConfig.mpi.mutex);
    CHECK(osRtxInfo.mpi.semaphore == osRtxConfig.mpi.semaphore);
    caller_init(&main_thread, main_stack, 24);
    main_thread.state = osRtxThreadRunning;
    osRtxInfo.thread.run.curr = osRtxInfo.thread.run.next = &main_thread;
    osRtxInfo.kernel.state = osRtxKernelRunning;
    idle_allocations();
}
static void return_boundary(void) {
    osRtxInfo.thread.run.curr = osRtxInfo.thread.run.next;
    if (osRtxInfo.thread.run.curr) __set_PSP(osRtxInfo.thread.run.curr->sp);
}
static void startup(void) {
    memset(&osRtxInfo, 0, sizeof(osRtxInfo)); pool_descriptors();
    /* Configured selectors are nonnull before runtime initialization. */
    CHECK(svcRtxThreadNew(entry, NULL, NULL) == NULL);
    CHECK(svcRtxMutexNew(NULL) == NULL);
    CHECK(svcRtxSemaphoreNew(1, 0, NULL) == NULL);
    osThreadAttr_t a = {.cb_mem=&caller_thread, .cb_size=sizeof(caller_thread),
        .stack_mem=caller_stack, .stack_size=sizeof(caller_stack)};
    os_thread_t *t = svcRtxThreadNew(entry, NULL, &a);
    CHECK(t == &caller_thread && t->flags == 0);
    CHECK(svcRtxThreadTerminate(t) == osOK);
    unsigned before = init_events;
    CHECK(svcRtxKernelInitialize() == osOK && init_events == before+4);
    os_mutex_t *m = svcRtxMutexNew(NULL);
    CHECK(m != NULL);
    uint32_t allocated = used(), blocks = mutex_pool.used_blocks;
    CHECK(svcRtxKernelInitialize() == osOK && init_events == before+4);
    CHECK(used() == allocated && mutex_pool.used_blocks == blocks && m->id == osRtxIdMutex);
    osRtxInfo.kernel.state = osRtxKernelLocked;
    CHECK(svcRtxKernelInitialize() == osError && used() == allocated);
    CHECK(svcRtxMutexDelete(m) == osOK); idle_allocations(); complete(1);
}
static void lifecycle(void) {
    for (unsigned cb=0; cb<2; cb++) for (unsigned stack=0; stack<3; stack++)
    for (unsigned ending=0; ending<6; ending++) {
        reset(); memset(&caller_thread, 0xA5, sizeof(caller_thread));
        osThreadAttr_t a = {.priority=osPriorityLow,
            .attr_bits=(ending && ending<5) ? osThreadJoinable : 0};
        if (cb) { a.cb_mem=&caller_thread; a.cb_size=sizeof(caller_thread); }
        if (stack==1) a.stack_size=768;
        if (stack==2) { a.stack_mem=caller_stack; a.stack_size=sizeof(caller_stack); }
        os_thread_t *t = svcRtxThreadNew(entry, (void *)0x12345678, &a);
        CHECK(t && t->state == osRtxThreadReady);
        CHECK(!!(t->flags & osRtxFlagSystemObject) == !cb);
        CHECK(!!(t->flags & osRtxFlagSystemMemory) == (stack!=2));
        CHECK(!!(t->flags & osRtxThreadFlagDefStack) == (TEST_FIXED_POOLS && stack==0));
        CHECK(((uint32_t *)t->stack_mem)[0] == osRtxStackMagicWord);
        CHECK(osRtxThreadRegPtr(t)[0] == 0x12345678);
        CHECK(t->stack_size == (stack==0 ? 512U : stack==1 ? 768U : 1024U));
        if (ending==1) CHECK(svcRtxThreadDetach(t) == osOK);
        if (ending>=4) { /* Actual exit, after an explicit exception-return boundary. */
            osRtxThreadListRemove(t); osRtxThreadReadyPut(&main_thread);
            osRtxThreadSwitch(t); return_boundary(); svcRtxThreadExit(); return_boundary();
        } else CHECK(svcRtxThreadTerminate(t) == osOK);
        if (ending>=2 && ending<5) {
            CHECK(t->state == osRtxThreadTerminated && osRtxInfo.thread.terminate_list == t);
            CHECK(ending==3 ? svcRtxThreadDetach(t)==osOK : svcRtxThreadJoin(t)==osOK);
        }
        CHECK(osRtxInfo.thread.terminate_list == NULL);
        CHECK(osRtxInfo.thread.ready.thread_list == NULL);
        if (cb) CHECK(caller_thread.id == osRtxIdInvalid);
        idle_allocations(); complete(10+cb*100+stack*10+ending);
    }
}
static void join_and_robust_owner(void) {
    for (unsigned ending=0;ending<2;ending++) {
        reset();
        osThreadAttr_t a={.priority=osPriorityLow,.attr_bits=osThreadJoinable};
        os_thread_t *t=svcRtxThreadNew(entry,NULL,&a); CHECK(t);
        __set_PSP(main_thread.sp);
        CHECK(svcRtxThreadJoin(t)==osErrorResource);
        CHECK(t->thread_join==&main_thread && !(t->attr&osThreadJoinable));
        CHECK(main_thread.state==osRtxThreadWaitingJoin); return_boundary();
        CHECK(osRtxInfo.thread.run.curr==t);
        /* Exit requires another ready thread, independently of a join waiter. */
        caller_init(&waiters[2],waiter_stacks[2],1); osRtxThreadReadyPut(&waiters[2]);
        if(ending) { CHECK(svcRtxThreadTerminate(t)==osOK); }
        else svcRtxThreadExit();
        return_boundary();
        CHECK(osRtxInfo.thread.run.curr==&main_thread);
        CHECK(osRtxThreadRegPtr(&main_thread)[0]==osOK);
        CHECK(osRtxInfo.thread.wait_list==NULL && osRtxInfo.thread.terminate_list==NULL);
        idle_allocations(); complete(1500+ending);
    }
    reset();
    osMutexAttr_t ma={.attr_bits=osMutexPrioInherit|osMutexRobust};
    os_mutex_t *m=svcRtxMutexNew(&ma); CHECK(m);
    CHECK(svcRtxMutexAcquire(m,0)==osOK);
    caller_init(&waiters[0],waiter_stacks[0],40);
    osRtxThreadReadyPut(&main_thread); osRtxThreadSwitch(&waiters[0]); return_boundary();
    CHECK(svcRtxMutexAcquire(m,osWaitForever)==osErrorTimeout); return_boundary();
    CHECK(main_thread.priority==40 && m->thread_list==&waiters[0]);
    CHECK(osRtxInfo.thread.run.curr==&main_thread);
    caller_init(&waiters[2],waiter_stacks[2],1); osRtxThreadReadyPut(&waiters[2]);
    svcRtxThreadExit(); return_boundary();
    CHECK(osRtxInfo.thread.run.curr==&waiters[0]);
    CHECK(m->owner_thread==&waiters[0] && m->lock==1);
    CHECK(osRtxThreadRegPtr(&waiters[0])[0]==osOK);
    CHECK(svcRtxMutexDelete(m)==osOK && waiters[0].mutex_list==NULL);
    idle_allocations(); complete(1510);
}
static void failures(void) {
    reset();
    osThreadAttr_t invalid[] = {
        {.cb_mem=&caller_thread, .cb_size=sizeof(caller_thread)-1},
        {.cb_size=1}, {.stack_mem=(uint8_t *)caller_stack+1, .stack_size=1024},
        {.stack_mem=caller_stack}, {.stack_size=64}, {.stack_size=73},
        {.priority=(osPriority_t)(osPriorityISR+1)}
    };
    for (unsigned i=0;i<sizeof(invalid)/sizeof(invalid[0]);i++) {
        CHECK(svcRtxThreadNew(entry, NULL, &invalid[i]) == NULL);
        idle_allocations(); complete(1000+i);
    }
    CHECK(svcRtxThreadNew(NULL,NULL,NULL)==NULL); idle_allocations(); complete(1010);
    /* Request cannot fit: newly allocated TCB must be returned to its owner. */
    for (unsigned cb=0; cb<2; cb++) {
        osThreadAttr_t a={.stack_size=65536};
        if(cb) { a.cb_mem=&caller_thread; a.cb_size=sizeof(caller_thread); }
        CHECK(svcRtxThreadNew(entry,NULL,&a)==NULL); idle_allocations(); complete(1020+cb);
    }
#if TEST_FIXED_POOLS
    os_thread_t *t[3];
    for(unsigned cycle=0;cycle<4;cycle++) {
        t[0]=svcRtxThreadNew(entry,NULL,NULL); t[1]=svcRtxThreadNew(entry,NULL,NULL);
        CHECK(t[0] && t[1] && thread_pool.used_blocks==2 && stack_pool.used_blocks==2);
        CHECK(svcRtxThreadNew(entry,NULL,NULL)==NULL && thread_pool.used_blocks==2);
        osThreadAttr_t a={.stack_size=768}; t[2]=svcRtxThreadNew(entry,NULL,&a);
        CHECK(t[2] && thread_pool.used_blocks==3 && stack_pool.used_blocks==2);
        CHECK(svcRtxThreadNew(entry,NULL,&a)==NULL);
        for(unsigned i=0;i<3;i++) CHECK(svcRtxThreadTerminate(t[i])==osOK);
        idle_allocations(); complete(1030+cycle);
    }
#endif
    /* Actual common allocator exhaustion with small blocks, then complete reuse. */
    static void *fillers[2048]; unsigned n=0;
    while(n<2048 && (fillers[n]=osRtxMemoryAlloc(common_memory,8,0))!=NULL) n++;
    CHECK(n>100 && n<2048); uint32_t full=used();
    osThreadAttr_t a={.stack_size=768};
    CHECK(svcRtxThreadNew(entry,NULL,&a)==NULL && used()==full);
    CHECK(thread_pool.used_blocks==0);
    while(n) CHECK(osRtxMemoryFree(common_memory,fillers[--n])==1);
    idle_allocations(); complete(1040);
}
static void wait_on(os_object_t *owner, unsigned i, unsigned priority, uint8_t state) {
    caller_init(&waiters[i], waiter_stacks[i], priority);
    waiters[i].state=state;
    osRtxThreadListPut(owner,&waiters[i]);
    osRtxThreadDelayInsert(&waiters[i],osWaitForever);
}
static void synchronization(void) {
    for(unsigned caller=0;caller<2;caller++) for(unsigned depth=0;depth<4;depth++) {
        reset(); os_mutex_t caller_mutex;
        osMutexAttr_t a={.attr_bits=osMutexPrioInherit|osMutexRobust};
        if(caller) { a.cb_mem=&caller_mutex; a.cb_size=sizeof(caller_mutex); }
        os_mutex_t *m=svcRtxMutexNew(&a); CHECK(m);
        CHECK(svcRtxMutexAcquire(m,0)==osOK && m->owner_thread==&main_thread);
        for(unsigned i=0;i<depth;i++) wait_on(osRtxObject(m),i,40-i,osRtxThreadWaitingMutex);
        if(depth) main_thread.priority=40; /* Arrival's established inheritance. */
        CHECK(svcRtxMutexDelete(m)==osOK);
        CHECK(main_thread.mutex_list==NULL && main_thread.priority==24);
        for(unsigned i=0;i<depth;i++) {
            CHECK(osRtxThreadRegPtr(&waiters[i])[0]==(uint32_t)osErrorResource);
            CHECK((waiters[i].state&osRtxThreadStateMask)!=osRtxThreadBlocked);
        }
        CHECK(osRtxInfo.thread.wait_list==NULL); idle_allocations(); complete(2000+caller*10+depth);
        reset(); os_semaphore_t caller_semaphore;
        osSemaphoreAttr_t s={0};
        if(caller) { s.cb_mem=&caller_semaphore; s.cb_size=sizeof(caller_semaphore); }
        os_semaphore_t *sem=svcRtxSemaphoreNew(3,0,&s); CHECK(sem);
        for(unsigned i=0;i<depth;i++) wait_on(osRtxObject(sem),i,20-i,osRtxThreadWaitingSemaphore);
        CHECK(svcRtxSemaphoreDelete(sem)==osOK);
        for(unsigned i=0;i<depth;i++) CHECK(osRtxThreadRegPtr(&waiters[i])[0]==(uint32_t)osErrorResource);
        CHECK(osRtxInfo.thread.wait_list==NULL); idle_allocations(); complete(2100+caller*10+depth);
    }
    reset(); os_semaphore_t *s=svcRtxSemaphoreNew(1,0,NULL); CHECK(s);
    wait_on(osRtxObject(s),0,20,osRtxThreadWaitingSemaphore);
    CHECK(isrRtxSemaphoreRelease(s)==osOK && deferred==osRtxObject(s));
    CHECK(isrRtxSemaphoreRelease(s)==osErrorResource);
    CHECK(waiters[0].state==osRtxThreadWaitingSemaphore);
    CHECK(osRtxInfo.post_process.semaphore != NULL);
    osRtxInfo.post_process.semaphore(s); deferred=NULL;
    CHECK(osRtxThreadRegPtr(&waiters[0])[0]==osOK && s->thread_list==NULL);
    CHECK(s->tokens==0 && osRtxInfo.thread.wait_list==NULL);
    CHECK(svcRtxSemaphoreDelete(s)==osOK); idle_allocations(); complete(2200);
#if TEST_FIXED_POOLS
    reset(); os_mutex_t *m[3]; os_semaphore_t *sems[3];
    for(unsigned i=0;i<3;i++) { m[i]=svcRtxMutexNew(NULL); sems[i]=svcRtxSemaphoreNew(1,0,NULL); CHECK(m[i]&&sems[i]); }
    CHECK(svcRtxMutexNew(NULL)==NULL && svcRtxSemaphoreNew(1,0,NULL)==NULL);
    for(unsigned i=0;i<3;i++) { CHECK(svcRtxMutexDelete(m[i])==osOK); CHECK(svcRtxSemaphoreDelete(sems[i])==osOK); }
    idle_allocations(); complete(2210);
#endif
}
static void public_pool_provider(void) {
    reset();
    os_memory_pool_t *p=svcRtxMemoryPoolNew(3,24,NULL); CHECK(p);
    void *blocks[3];
    for(unsigned i=0;i<3;i++) { blocks[i]=svcRtxMemoryPoolAlloc(p,0); CHECK(blocks[i]); memset(blocks[i],0x50+i,24); }
    CHECK(svcRtxMemoryPoolAlloc(p,0)==NULL && p->mp_info.used_blocks==3);
    CHECK(svcRtxMemoryPoolFree(p,blocks[1])==osOK);
    CHECK(svcRtxMemoryPoolAlloc(p,0)==blocks[1]);
    for(unsigned i=0;i<3;i++) CHECK(svcRtxMemoryPoolFree(p,blocks[i])==osOK);
    CHECK(svcRtxMemoryPoolDelete(p)==osOK); idle_allocations(); complete(3000);
}
/* Rejection must leave all allocator metadata and live payloads unchanged. */
static uint8_t allocation_snapshot[sizeof(common_memory)];
static void allocation_range(void) {
    for (unsigned fragmented = 0; fragmented < 2; fragmented++) {
        reset();
        void *first = NULL, *hole = NULL, *last = NULL;
        if (fragmented) {
            first = osRtxMemoryAlloc(common_memory, 64, 0);
            hole = osRtxMemoryAlloc(common_memory, 96, 0);
            last = osRtxMemoryAlloc(common_memory, 64, 0);
            CHECK(first && hole && last);
            memset(first, 0x51, 64); memset(last, 0xA2, 64);
            CHECK(osRtxMemoryFree(common_memory, hole) == 1);
        }
        memcpy(allocation_snapshot, common_memory, sizeof(common_memory));
        for (uint32_t delta = 0; delta < 32; delta++) {
            for (uint32_t type = 0; type < 4; type++) {
                unsigned failed_before = failed_allocs;
                CHECK(osRtxMemoryAlloc(common_memory, UINT32_MAX - delta, type) == NULL);
                CHECK(failed_allocs == failed_before + 1);
                CHECK(memcmp(allocation_snapshot, common_memory, sizeof(common_memory)) == 0);
                complete(4000 + fragmented * 128 + delta * 4 + type);
            }
        }
        if (fragmented) {
            CHECK(osRtxMemoryAlloc(common_memory, 96, 0) == hole);
            CHECK(osRtxMemoryFree(common_memory, first) == 1);
            CHECK(osRtxMemoryFree(common_memory, hole) == 1);
            CHECK(osRtxMemoryFree(common_memory, last) == 1);
        }
        idle_allocations();
    }
    for (uint32_t size = 1; size <= 33; size++) {
        for (uint32_t type = 0; type < 4; type++) {
            reset();
            uint32_t before = used();
            void *block = osRtxMemoryAlloc(common_memory, size, type);
            CHECK(block != NULL && ((uintptr_t)block & 7U) == 0);
            CHECK(used() - before == ((size + 15U) & ~7U));
            memset(block, 0x59, size);
            CHECK(osRtxMemoryFree(common_memory, block) == 1);
            idle_allocations(); complete(4300 + size * 4 + type);
        }
    }
    reset();
    uint32_t capacity = sizeof(common_memory) - 24;
    memcpy(allocation_snapshot, common_memory, sizeof(common_memory));
    for (uint32_t extra = 1; extra <= 16; extra++) {
        CHECK(osRtxMemoryAlloc(common_memory, capacity + extra, 0) == NULL);
        CHECK(memcmp(allocation_snapshot, common_memory, sizeof(common_memory)) == 0);
        complete(4500 + extra);
    }
    void *full = osRtxMemoryAlloc(common_memory, capacity, 0);
    CHECK(full != NULL && used() == sizeof(common_memory));
    memset(full, 0xAB, capacity);
    memcpy(allocation_snapshot, common_memory, sizeof(common_memory));
    CHECK(osRtxMemoryAlloc(common_memory, 1, 0) == NULL);
    CHECK(memcmp(allocation_snapshot, common_memory, sizeof(common_memory)) == 0);
    CHECK(osRtxMemoryFree(common_memory, full) == 1);
    idle_allocations(); complete(4520);

    /* Exercise the real caller's failed-stack cleanup with common/fixed TCBs. */
    for (uint32_t delta = 7; delta < 32; delta += 8) {
        reset();
        osThreadAttr_t attr = {.stack_size = UINT32_MAX - delta};
        CHECK(svcRtxThreadNew(entry, NULL, &attr) == NULL);
        idle_allocations();
        attr.stack_size = 128;
        os_thread_t *thread = svcRtxThreadNew(entry, NULL, &attr);
        CHECK(thread != NULL);
        CHECK(svcRtxThreadTerminate(thread) == osOK);
        idle_allocations(); complete(4600 + delta);
    }
}
static void tests(void) {
    _Static_assert(sizeof(void *)==4,"native 32-bit pointers");
    _Static_assert(sizeof(os_thread_t)==68,"native RTX thread layout");
    _Static_assert(sizeof(mem_block_t)==8,"native allocator headers");
#if TEST_ALLOCATION_RANGE
    allocation_range();
#else
    startup(); lifecycle(); failures(); join_and_robust_owner(); synchronization(); public_pool_provider();
#endif
    output("PASS cases="); number(cases); output(" assertions="); number(assertions);
    output(" trace="); number(trace); output(" init="); number(init_events);
    output(" failed_allocs="); number(failed_allocs); output(" frees="); number(successful_frees); output("\n");
    finish(0);
}
extern uint32_t _sbss, _ebss, _sdata, _edata, _sidata;
void Reset_Handler(void) {
    for(uint32_t *p=&_sdata,*s=&_sidata;p<&_edata;) *p++=*s++;
    for(uint32_t *p=&_sbss;p<&_ebss;) *p++=0;
    SCB->CPACR |= (15UL<<20); __DSB(); __ISB(); tests();
}
void Fault_Handler(void) { output("CPU FAULT\n"); finish(3); }
__attribute__((section(".vectors"),used)) const uintptr_t vectors[16] = {
    0x20400000, (uintptr_t)Reset_Handler,
    (uintptr_t)Fault_Handler, (uintptr_t)Fault_Handler, (uintptr_t)Fault_Handler,
    (uintptr_t)Fault_Handler, (uintptr_t)Fault_Handler, 0,0,0,0,
    (uintptr_t)Fault_Handler, (uintptr_t)Fault_Handler,0,
    (uintptr_t)Fault_Handler,(uintptr_t)Fault_Handler
};
