/**
 * @file test_soak.c
 * @brief GrainRTOS Host-side stress & soak test (deterministic, ASAN/UBSAN clean)
 *
 * Exercises scheduler switching, task stats, IPC wait/timeout paths,
 * mutex priority inheritance, 32-bit tick wrap-around, heap alloc/free
 * integrity, and software timer daemon deferred dispatch across 50,000 ticks.
 */

#include <stdio.h>
#include <stdlib.h>
#include "rtos/kernel.h"
#include "rtos/memory.h"
#include "rtos/timer.h"
#include "rtos/mutex.h"
#include "rtos/semaphore.h"
#include "rtos/event.h"
#include "rtos/queue.h"
#include "rtos/software_timer.h"

extern volatile hal_tick_count_t system_ticks;
extern hal_task_id_t current_task;

static hal_u8 mem_pool[4096];
static mutex_t g_mtx;
static semaphore_t g_sem;
static event_group_t g_eg;
static queue_t g_q;
static hal_u8 g_qbuf[16];
static volatile hal_u32 g_timer_hits = 0;

static void dummy_a(void) {}
static void dummy_b(void) {}
static void dummy_c(void) {}
static void dummy_d(void) {}

static void timer_cb(void) {
    g_timer_hits++;
}

static void fail(const char * msg, int line) {
    fprintf(stderr, "SOAK FAIL (line %d): %s\n", line, msg);
    exit(1);
}

#define CHECK(cond, msg) do { if (!(cond)) fail((msg), __LINE__); } while (0)

static void run_tick(void) {
    system_ticks++;
    timer_process_ticks();
    scheduler();
#if HAL_USE_TIMER_DAEMON
    (void)sw_timer_dispatch_pending();
#endif
}

int main(void) {
    hal_task_id_t id_a, id_b, id_c, id_d;
    hal_size_t free_initial;
    hal_u8 qval = 0;
    hal_u8 t_per, t_one;
    hal_u32 i;
    hal_u32 sum_switches;

    mem_init(mem_pool, sizeof(mem_pool));
    kernel_init();
    sw_timer_init();

    mutex_init(&g_mtx);
    sem_init(&g_sem, 0, 8);
    event_group_init(&g_eg);
    queue_init(&g_q, g_qbuf, sizeof(g_qbuf));

    free_initial = mem_available();
    id_a = task_create(dummy_a, 2, 128);
    id_b = task_create(dummy_b, 2, 128);
    id_c = task_create(dummy_c, 1, 128);
    id_d = task_create(dummy_d, 3, 128);
    CHECK(id_a != HAL_TASK_ID_INVALID && id_b != HAL_TASK_ID_INVALID, "task_create A/B");
    CHECK(id_c != HAL_TASK_ID_INVALID && id_d != HAL_TASK_ID_INVALID, "task_create C/D");

    t_per = sw_timer_create(10, TIMER_MODE_PERIODIC, timer_cb);
    t_one = sw_timer_create(25, TIMER_MODE_ONE_SHOT, timer_cb);
    CHECK(t_per != HAL_TASK_ID_INVALID && t_one != HAL_TASK_ID_INVALID, "sw_timer_create");
    sw_timer_start(t_per);
    sw_timer_start(t_one);

    start_rtos();
    system_ticks = (hal_tick_count_t)(~(hal_tick_count_t)0 - 15U); /* Exercise tick wrap-around early */

    for (i = 0; i < 50000UL; i++) {
        if ((i % 7UL) == 0UL) {
            current_task = id_d;
            CHECK(mutex_take(&g_mtx) == 1, "mutex_take by D");
            current_task = id_c;
            CHECK(mutex_take(&g_mtx) == 0, "mutex contention C->D");
            CHECK(task_table[id_d].priority == 1, "PI boost D to 1");
            current_task = id_d;
            CHECK(mutex_give(&g_mtx) == 1, "mutex_give by D");
            CHECK(task_table[id_d].priority == 3, "PI restore D to 3");
        }

        if ((i % 5UL) == 0UL) {
            CHECK(queue_send_timeout(&g_q, (hal_u8)(i & 0xFFU), 0) == HAL_OK, "queue_send_timeout");
            CHECK(queue_receive_timeout(&g_q, &qval, 0) == HAL_OK, "queue_receive_timeout");
            CHECK(qval == (hal_u8)(i & 0xFFU), "queue data integrity");
        }

        if ((i % 3UL) == 0UL) {
            CHECK(sem_give(&g_sem) == 1, "sem_give");
            CHECK(sem_take_timeout(&g_sem, 0) == HAL_OK, "sem_take_timeout");
        }

        if ((i % 11UL) == 0UL) {
            event_group_set(&g_eg, 0x03);
            current_task = id_a;
            CHECK(event_group_wait_timeout(&g_eg, 0x03, EVENT_WAIT_ALL, 0) == HAL_OK, "event wait all");
        }

        if ((i % 13UL) == 0UL) {
            task_delay(2);
        }

        if ((i % 19UL) == 0UL) {
            task_suspend(id_b);
            task_resume(id_b);
        }

        if ((i % 23UL) == 0UL) {
            (void)task_set_priority(id_a, (hal_priority_t)((i % 3UL) + 1UL));
        }

        run_tick();
    }

    CHECK(g_timer_hits == (50000UL / 10UL) + 1UL, "software timer exact firing count");

    /* Verify unified HAL_TIMEOUT contract on zero-timeout empty/unavailable paths */
    CHECK(sem_take_timeout(&g_sem, 0) == HAL_TIMEOUT, "sem_take_timeout returns HAL_TIMEOUT");
    CHECK(queue_receive_timeout(&g_q, &qval, 0) == HAL_TIMEOUT, "queue_receive_timeout returns HAL_TIMEOUT");

    /* Verify HAL_TICK_BEFORE / HAL_TICKS_SINCE across wrap boundary */
    {
        hal_tick_count_t before_wrap = (hal_tick_count_t)(~(hal_tick_count_t)0 - 15U);
        hal_tick_count_t after_wrap = (hal_tick_count_t)16U;
        CHECK(HAL_TICKS_SINCE(after_wrap, before_wrap) == 32UL, "tick wrap delta");
        CHECK(HAL_TICK_BEFORE(before_wrap, after_wrap) != 0, "tick wrap ordering");
    }

#if HAL_USE_TASK_STATS
    sum_switches = task_get_switch_count(id_a) + task_get_switch_count(id_b)
                 + task_get_switch_count(id_c) + task_get_switch_count(id_d);
    CHECK(sum_switches == kernel_get_total_switches(), "switch count accounting");
    CHECK(kernel_get_total_switches() > 0, "scheduler performed switches");
#else
    (void)sum_switches;
#endif

    /* Verify task deletion frees all dynamic stacks cleanly (stop scheduler first
     * so the final current_task is not deferred for self-delete reclamation). */
    rtos_running = 0;
    task_delete(id_a);
    task_delete(id_b);
    task_delete(id_c);
    task_delete(id_d);
    CHECK(mem_available() == free_initial, "heap leak check after task deletion");

    /* Verify repeated alloc/free cycles return to full pool */
    for (i = 0; i < 1000UL; i++) {
        void * p1 = mem_alloc(64);
        void * p2 = mem_alloc(96);
        CHECK(p1 != HAL_NULL && p2 != HAL_NULL, "heap stress alloc");
        mem_free(p1);
        mem_free(p2);
    }
    CHECK(mem_available() == free_initial, "heap leak check after 1000 cycles");

    printf("SOAK PASS: 50000 ticks, timer_hits=%lu, total_switches=%lu, free=%u\n",
           (unsigned long)g_timer_hits,
#if HAL_USE_TASK_STATS
           (unsigned long)kernel_get_total_switches(),
#else
           0UL,
#endif
           (unsigned int)mem_available());
    return 0;
}
