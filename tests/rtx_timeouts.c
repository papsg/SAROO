/* Adapted from paps-g b483124c. Host test only; never linked into firmware.
 * Actual RTX types and extracted list/scheduler functions, with host boundaries
 * for IRQ acknowledgment, saved CPU registers and exception return. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rtx_os.h"
#include "rtx_evr.h"
#include "RTX_Config.h"

#define __STATIC_INLINE static inline
typedef bool bool_t;
#define FALSE ((bool_t)0)
#define TRUE ((bool_t)1)
#define os_thread_t osRtxThread_t
#define os_object_t osRtxObject_t

osRtxInfo_t osRtxInfo;
static os_thread_t threads[64];
static os_object_t owners[6];
static uint32_t registers[64][4], unblocked[64];
static unsigned cases, hooks, acknowledgments, checks, timers;
static uint32_t trace = 2166136261U;
static const uint8_t states[] = {
    osRtxThreadWaitingEventFlags, osRtxThreadWaitingMutex,
    osRtxThreadWaitingSemaphore, osRtxThreadWaitingMemoryPool,
    osRtxThreadWaitingMessageGet, osRtxThreadWaitingMessagePut,
    osRtxThreadWaitingDelay, osRtxThreadWaitingThreadFlags,
    osRtxThreadWaitingJoin
};
static const uint8_t owner_ids[] = {
    osRtxIdEventFlags, osRtxIdMutex, osRtxIdSemaphore,
    osRtxIdMemoryPool, osRtxIdMessageQueue, osRtxIdMessageQueue
};

_Static_assert(offsetof(os_thread_t, thread_next) ==
               offsetof(os_object_t, thread_list), "RTX shared list prefix");

static unsigned index_of(const os_thread_t *thread) {
    assert(thread >= threads && thread < threads + 64);
    return (unsigned)(thread - threads);
}
static void mix(uint32_t value) { trace = (trace ^ value) * 16777619U; }
static uint32_t *osRtxThreadRegPtr(const os_thread_t *thread) {
    /* Host pointers do not fit the target's 32-bit saved SP. */
    return registers[index_of(thread)];
}
static void osRtxThreadStackCheck(void) { checks++; }
static uint32_t host_irq_mask, acknowledged_tick;
/* This fixture is also included by the thread-flags harness, whose atomics
 * have their own explicit CPU boundary functions. Keep tick boundaries local
 * to the extracted scheduler code and allow the original unguarded control. */
#ifndef TEST_TICK_PUBLICATION
#define TEST_TICK_PUBLICATION 1
#endif
#if TEST_TICK_PUBLICATION
static unsigned retired;
static inline uint32_t timeout_get_primask(void) { return host_irq_mask; }
static inline void timeout_disable_irq(void) { host_irq_mask=1; }
static inline void timeout_set_primask(uint32_t value) { host_irq_mask=value; }
#endif
static void OS_Tick_AcknowledgeIRQ(void)
{
    if(TEST_TICK_PUBLICATION)assert(host_irq_mask==1);
    acknowledged_tick=osRtxInfo.kernel.tick;acknowledgments++;
}
#if TEST_TICK_PUBLICATION
static inline void osRtxSysTimerRetired(void)
{
    assert(host_irq_mask==1 && osRtxInfo.kernel.tick==acknowledged_tick+1U);
    assert(++retired==acknowledgments);
}
#endif
static void timer_tick(void) { timers++; }

/* Keep this distinct, enabled diagnostic visible in all three builds. */
void EvrRtxThreadUnblocked(osThreadId_t id, uint32_t result) {
    unsigned i = index_of(id);
    assert(unblocked[i]++ == 0);
    mix(i); mix(result);
}

#if TEST_CUSTOM_HOOKS
static void timeout_hook(void *id, unsigned kind) {
    assert(id == &owners[kind]);
    assert(owners[kind].id == owner_ids[kind]);
    /* The event must still see its owner and expiring waiter before unlink. */
    os_thread_t *thread = owners[kind].thread_list;
    bool found = false;
    unsigned bound = 0;
    while (thread) {
        assert(++bound <= 64);
        if (thread->state == states[kind] && thread->delay == 0 &&
            unblocked[index_of(thread)] == 0) found = true;
        thread = thread->thread_next;
    }
    assert(found);
    hooks++;
}
void EvrRtxEventFlagsWaitTimeout(osEventFlagsId_t id) { timeout_hook(id, 0); }
void EvrRtxMutexAcquireTimeout(osMutexId_t id) { timeout_hook(id, 1); }
void EvrRtxSemaphoreAcquireTimeout(osSemaphoreId_t id) { timeout_hook(id, 2); }
void EvrRtxMemoryPoolAllocTimeout(osMemoryPoolId_t id) { timeout_hook(id, 3); }
void EvrRtxMessageQueueGetTimeout(osMessageQueueId_t id) { timeout_hook(id, 4); }
void EvrRtxMessageQueuePutTimeout(osMessageQueueId_t id) { timeout_hook(id, 5); }
#endif

#define __get_PRIMASK timeout_get_primask
#define __disable_irq timeout_disable_irq
#define __set_PRIMASK timeout_set_primask
#include "kernel-functions.inc"
#undef __get_PRIMASK
#undef __disable_irq
#undef __set_PRIMASK

static void reset(uint32_t tick, bool locked) {
    memset(&osRtxInfo, 0, sizeof(osRtxInfo));
    memset(threads, 0, sizeof(threads));
    memset(owners, 0, sizeof(owners));
    memset(registers, 0, sizeof(registers));
    memset(unblocked, 0, sizeof(unblocked));
    for (unsigned i = 0; i < 6; i++) owners[i].id = owner_ids[i];
    for (unsigned i = 0; i < 64; i++) {
        threads[i].id = osRtxIdThread;
        registers[i][0] = (uint32_t)osErrorTimeout;
        registers[i][1] = 0x13570000U + i;
        registers[i][2] = 0x24680000U + i;
        registers[i][3] = 0x789A0000U + i;
    }
    osRtxInfo.kernel.tick = tick;
    osRtxInfo.kernel.state = locked ? osRtxKernelLocked : osRtxKernelRunning;
    threads[63].state = osRtxThreadRunning;
    threads[63].priority = 8;
    osRtxInfo.thread.run.curr = osRtxInfo.thread.run.next = &threads[63];
}
static void wait_on(unsigned i, unsigned kind, int priority, uint32_t delay) {
    threads[i].priority = (int8_t)priority;
    threads[i].state = states[kind];
    if (kind < 6) osRtxThreadListPut(&owners[kind], &threads[i]);
    osRtxThreadDelayInsert(&threads[i], delay);
}
static void tick(void) {
    unsigned before = acknowledgments;
    uint32_t before_tick = osRtxInfo.kernel.tick;
    uint32_t incoming=acknowledgments&1U;
    host_irq_mask=incoming;osRtxTick_Handler();assert(host_irq_mask==incoming);host_irq_mask=0;
    assert(acknowledgments == before + 1);
    assert(osRtxInfo.kernel.tick == before_tick + 1);
    /* Exception-return boundary, not a host simulation of ARM context save. */
    osRtxInfo.thread.run.curr = osRtxInfo.thread.run.next;
}
static unsigned object_count(os_object_t *owner) {
    unsigned count = 0;
    os_thread_t *prev = osRtxThreadObject(owner);
    for (os_thread_t *t = owner->thread_list; t; t = t->thread_next) {
        assert(++count <= 64);
        assert(t->thread_prev == prev);
        if (prev != osRtxThreadObject(owner)) assert(prev->priority >= t->priority);
        prev = t;
    }
    return count;
}
static unsigned delay_count(os_thread_t *head) {
    unsigned count = 0;
    os_thread_t *prev = NULL;
    for (os_thread_t *t = head; t; t = t->delay_next) {
        assert(++count <= 64 && t->delay_prev == prev);
        prev = t;
    }
    return count;
}
static void check_registers(unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        assert(registers[i][1] == 0x13570000U + i);
        assert(registers[i][2] == 0x24680000U + i);
        assert(registers[i][3] == 0x789A0000U + i);
    }
}
static void release_first(unsigned kind) {
    /* Actual semaphore/event delivery ordering: dequeue, then exit wait. */
    if (owners[kind].thread_list) {
        os_thread_t *thread = osRtxThreadListGet(&owners[kind]);
        osRtxThreadWaitExit(thread, (uint32_t)osOK, FALSE);
    }
}
static void timeout_lists(void) {
    const unsigned depths[] = {1, 2, 8, 32};
    for (unsigned kind = 0; kind < 6; kind++)
    for (unsigned d = 0; d < 4; d++)
    for (unsigned victim = 0; victim < depths[d]; victim++)
    for (unsigned locked = 0; locked < 2; locked++)
    for (unsigned wrap = 0; wrap < 2; wrap++) {
        unsigned depth = depths[d];
        reset(wrap ? UINT32_MAX - 1 : 100, locked);
        for (unsigned i = 0; i < depth; i++)
            wait_on(i, kind, 40 - (int)i, i == victim ? 2 : osWaitForever);
        assert(object_count(&owners[kind]) == depth);
        tick(); assert(unblocked[victim] == 0);
        tick(); assert(unblocked[victim] == 1);
        assert(object_count(&owners[kind]) == depth - 1);
        assert(osRtxInfo.thread.delay_list == NULL);
        assert(delay_count(osRtxInfo.thread.wait_list) == depth - 1);
        assert(threads[victim].state == (locked ? osRtxThreadReady : osRtxThreadRunning));
        assert(registers[victim][0] == (uint32_t)osErrorTimeout);
        for (unsigned i = 0; i < depth; i++) if (i != victim) {
            assert(unblocked[i] == 0 && threads[i].state == states[kind]);
        }
        for (unsigned i = 1; i < depth; i++) release_first(kind);
        assert(owners[kind].thread_list == NULL && osRtxInfo.thread.wait_list == NULL);
        object_count(&osRtxInfo.thread.ready);
        tick(); check_registers(depth); cases++;
    }
}
static void simultaneous(void) {
    const unsigned due[] = {2, 1, 2, 4, 1, 2, 3, 2, 4};
    const int priorities[] = {12, 20, 20, 10, 30, 30, 15, 11, 17};
    for (unsigned locked = 0; locked < 2; locked++)
    for (unsigned wrap = 0; wrap < 2; wrap++) {
        reset(wrap ? UINT32_MAX - 1 : 0, locked);
        osRtxInfo.timer.tick = timer_tick;
        unsigned timer_start = timers;
        for (unsigned i = 0; i < 9; i++) wait_on(i, i, priorities[i], due[i]);
        for (unsigned elapsed = 1; elapsed <= 5; elapsed++) {
            tick();
            unsigned remaining = 0;
            for (unsigned i = 0; i < 9; i++) {
                assert(unblocked[i] == (unsigned)(due[i] <= elapsed));
                assert(registers[i][0] == (uint32_t)osErrorTimeout);
                if (due[i] > elapsed) remaining++;
            }
            assert(delay_count(osRtxInfo.thread.delay_list) == remaining);
            unsigned deadline = elapsed;
            for (os_thread_t *t = osRtxInfo.thread.delay_list; t; t = t->delay_next) {
                deadline += t->delay;
                assert(deadline == due[index_of(t)]);
            }
            object_count(&osRtxInfo.thread.ready);
        }
        assert(timers == timer_start + 5);
        osRtxInfo.kernel.state = osRtxKernelRunning;
        osRtxThreadDispatch(NULL);
        assert(osRtxInfo.thread.run.next == &threads[4]);
        assert(osRtxInfo.thread.ready.thread_list == &threads[5]);
        check_registers(9); cases++;
    }
}
static void release_races(void) {
    for (unsigned kind = 0; kind < 6; kind++)
    for (unsigned release_at = 0; release_at < 3; release_at++)
    for (unsigned wrap = 0; wrap < 2; wrap++) {
        reset(wrap ? UINT32_MAX : 0, false);
        wait_on(0, kind, 20, 2);
        for (unsigned step = 0; step < release_at; step++) tick();
        release_first(kind);
        for (unsigned step = release_at; step < 4; step++) tick();
        assert(unblocked[0] == 1 && owners[kind].thread_list == NULL);
        assert(osRtxInfo.thread.delay_list == NULL);
        assert(registers[0][0] == (uint32_t)(release_at < 2 ? osOK : osErrorTimeout));
        assert(osRtxInfo.thread.run.curr == &threads[0]);
        check_registers(1); cases++;
    }
}
static void scheduling(void) {
    for (unsigned locked = 0; locked < 2; locked++) {
        reset(0, locked);
        threads[63].priority = 20;
        wait_on(0, 2, 20, 1); wait_on(1, 2, 20, 1);
        tick();
        assert(osRtxInfo.thread.run.curr == &threads[63]);
        assert(osRtxInfo.thread.ready.thread_list == &threads[0]);
        if (locked) {
            assert(svcRtxThreadYield() == osOK);
            assert(osRtxInfo.thread.run.next == &threads[63]);
        }
        osRtxInfo.kernel.state = osRtxKernelRunning;
        assert(svcRtxThreadYield() == osOK);
        assert(osRtxInfo.thread.run.next == &threads[0]);
        osRtxInfo.thread.run.curr = osRtxInfo.thread.run.next;
        assert(svcRtxThreadYield() == osOK);
        assert(osRtxInfo.thread.run.next == &threads[1]);
        object_count(&osRtxInfo.thread.ready);
        assert(checks > 0); cases++;
    }
}
static void round_robin(void) {
#if OS_ROBIN_ENABLE
    const unsigned quanta[] = {0, 1, 2, 5};
#else
    const unsigned quanta[] = {0};
#endif
    for (unsigned q = 0; q < sizeof(quanta) / sizeof(quanta[0]); q++)
    for (unsigned peers = 0; peers <= 4; peers++)
    for (unsigned locked = 0; locked < 2; locked++)
    for (unsigned wrap = 0; wrap < 2; wrap++) {
        unsigned quantum = quanta[q];
        reset(wrap ? UINT32_MAX - 1 : 100, locked);
        threads[63].priority = 20;
        osRtxInfo.thread.robin.timeout = quantum;
        for (unsigned i = 0; i < peers; i++) {
            threads[i].priority = 20;
            osRtxThreadReadyPut(&threads[i]);
        }
        for (unsigned step = 1; step <= 64; step++) {
            tick();
            unsigned turn = !locked && quantum ? ((step - 1) / quantum) % (peers + 1) : 0;
            unsigned expected = turn ? turn - 1 : 63;
            assert(osRtxInfo.thread.run.curr == &threads[expected]);
            assert(object_count(&osRtxInfo.thread.ready) == peers);
            mix(expected); mix(osRtxInfo.thread.robin.tick);
        }
        if (locked) {
            osRtxInfo.kernel.state = osRtxKernelRunning;
            for (unsigned step = 1; step <= 16; step++) {
                tick();
                unsigned turn = quantum ? (1 + (step - 1) / quantum) % (peers + 1) : 0;
                unsigned expected = turn ? turn - 1 : 63;
                assert(osRtxInfo.thread.run.curr == &threads[expected]);
                assert(object_count(&osRtxInfo.thread.ready) == peers);
                mix(expected); mix(osRtxInfo.thread.robin.tick);
            }
        }
        /* A higher-priority timeout preempts even with rotation disabled,
         * and enabled rotation starts that new owner with a fresh budget. */
        wait_on(10, 2, 30, 1);
        tick();
        assert(unblocked[10] == 1 && osRtxInfo.thread.run.curr == &threads[10]);
        if (quantum) {
            assert(osRtxInfo.thread.robin.thread == &threads[10]);
            assert(osRtxInfo.thread.robin.tick == quantum);
        }
        /* Explicit yield remains independent and resets an enabled budget
         * on the following tick instead of immediately switching back. */
        threads[11].priority = 30;
        osRtxThreadReadyPut(&threads[11]);
        assert(svcRtxThreadYield() == osOK && osRtxInfo.thread.run.next == &threads[11]);
        osRtxInfo.thread.run.curr = osRtxInfo.thread.run.next;
        tick();
        assert(osRtxInfo.thread.run.curr == &threads[11]);
        if (quantum) {
            assert(osRtxInfo.thread.robin.thread == &threads[11]);
            assert(osRtxInfo.thread.robin.tick == quantum);
        }
        assert(object_count(&osRtxInfo.thread.ready) == peers + 2);
        check_registers(12);
        mix(osRtxInfo.kernel.tick); cases++;
    }
}
int main(int argc, char **argv) {
    assert(argc == 2);
    if (!strcmp(argv[1], "lists")) timeout_lists();
    else if (!strcmp(argv[1], "simultaneous")) simultaneous();
    else if (!strcmp(argv[1], "release")) release_races();
    else if (!strcmp(argv[1], "scheduling")) scheduling();
    else if (!strcmp(argv[1], "round-robin")) round_robin();
    else abort();
    printf("pass cases=%u trace=%08x hooks=%u\n", cases, trace, hooks);
    return 0;
}
