#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(demo, LOG_LEVEL_DBG);

#define STACK_SIZE 1024

/*
 * Observation: the COOP thread starts first and runs uninterrupted until
 * it yields - nothing of equal or higher priority exists to preempt it.
 *
 * HIGH logs more often than MED/LOW because of its shorter k_msleep
 * (100 vs 200/300 ms), not because of its higher priority. Priority only
 * decides which ready thread runs first when more than one of them wakes
 * up at the same instant; it doesn't change how often each one logs.
 */

#define PRIO_LOW 7
#define PRIO_MED 5
#define PRIO_HIGH 3
#define PRIO_COOP -1

void t_coop_fn(void *p1, void *p2, void *p3){
    LOG_INF("Starting the COOP thread... ");
    for(int i = 0; i <= 4; i++){
        k_busy_wait(5000);
        LOG_INF("[COOP] Step %d, time %d", i, k_uptime_get_32());                     
    }
    LOG_INF("[COOP] Yielding the COOP thread");
    /* k_yield() only lets other threads of the same or higher priority runs. 
    High, med and low priority threads are lower priority than the COOP thread so this yield does not affect them.
    They start running only after the t_coop_fn returns. */
    k_yield();
    LOG_INF("[COOP] Done");
}

void t_low_fn(void *p1, void *p2, void *p3)
{
    int step = 0;
    while (true) {
        LOG_INF("[LOW] Step %d, time %d", step++, k_uptime_get_32());
        k_msleep(300);	
        
    }
}

void t_med_fn(void *p1, void *p2, void *p3)
{
    int step = 0;
    while (true) {
        LOG_INF("[MED] Step %d, time %d", step++, k_uptime_get_32());
        k_msleep(200);
    }
}

void t_high_fn(void *p1, void *p2, void *p3)
{
    int step = 0;
    while (true) {
        LOG_INF("[HIGH] Step %d, time %d", step++, k_uptime_get_32());
        k_msleep(100);
    }
}

K_THREAD_DEFINE(thread_coop, STACK_SIZE, t_coop_fn,
                NULL, NULL, NULL, PRIO_COOP, 0, 0);

K_THREAD_DEFINE(thread_low, STACK_SIZE, t_low_fn,
                NULL, NULL, NULL, PRIO_LOW, 0, 0);

K_THREAD_DEFINE(thread_med, STACK_SIZE, t_med_fn,
                NULL, NULL, NULL, PRIO_MED, 0, 0);

K_THREAD_DEFINE(thread_high, STACK_SIZE, t_high_fn,
                NULL, NULL, NULL, PRIO_HIGH, 0, 0);

                
int main(void)
{
    return 0;
}

