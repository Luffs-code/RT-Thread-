#include <rtthread.h>
#include <rtdbg.h>
#include <stdio.h>

#include "BH1750_app.h"
#include "paj7620u2.h"
#include "solidwet.h"
#include "dht11_app.h"
#include "plant_control.h"
#include "thread_manager.h"

#define TAG "thread_manager"

/* 与各模块使用相同的栈/优先级设置 */
#define LIGHT_STACK_SIZE    2048
#define LIGHT_PRIORITY      20
#define LIGHT_TIMESLICE     10

#define GESTURE_STACK_SIZE  2048
#define GESTURE_PRIORITY    25
#define GESTURE_TIMESLICE   10

#define SOLIDWET_STACK_SIZE 1024
#define SOLIDWET_PRIORITY   10
#define SOLIDWET_TIMESLICE  5

#define DHT11_STACK_SIZE    1024
#define DHT11_PRIORITY      15
#define DHT11_TIMESLICE     10

#define PLANT_CTRL_STACK_SIZE 2048
#define PLANT_CTRL_PRIORITY   22
#define PLANT_CTRL_TIMESLICE  10

void thread_manager_init(void)
{
    rt_thread_t tid;

    /* Solidwet: initialize hardware first, then create thread */
    if (solidwet_init() == RT_EOK)
    {
        tid = rt_thread_create("solidwet",
                               solidwet_thread_entry,
                               RT_NULL,
                               SOLIDWET_STACK_SIZE,
                               SOLIDWET_PRIORITY,
                               SOLIDWET_TIMESLICE);
        if (tid != RT_NULL)
        {
            rt_thread_startup(tid);
            rt_kprintf("thread_manager: solidwet started\r\n");
        }
        else
        {
            rt_kprintf("thread_manager: solidwet create failed\r\n");
        }
    }
    else
    {
        rt_kprintf("thread_manager: solidwet init failed\r\n");
    }

    /* Gesture */
    gesture_app_init(); /* registers app; keep for compatibility */
    tid = rt_thread_create("gesture",
                           gesture_thread_entry,
                           RT_NULL,
                           GESTURE_STACK_SIZE,
                           GESTURE_PRIORITY,
                           GESTURE_TIMESLICE);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
        rt_kprintf("thread_manager: gesture started\r\n");
    }
    else
    {
        rt_kprintf("thread_manager: gesture create failed\r\n");
    }

    /* Light */
    light_app_init(); /* registers app; keep for compatibility */
    tid = rt_thread_create("light",
                           light_thread_entry,
                           RT_NULL,
                           LIGHT_STACK_SIZE,
                           LIGHT_PRIORITY,
                           LIGHT_TIMESLICE);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
        rt_kprintf("thread_manager: light started\r\n");
    }
    else
    {
        rt_kprintf("thread_manager: light create failed\r\n");
    }

    rt_kprintf("thread_manager: all thread create attempts finished\r\n");

    /* DHT11 */
    dht11_app_init(); /* register */
    tid = rt_thread_create("dht11",
                           dht11_thread_entry,
                           RT_NULL,
                           DHT11_STACK_SIZE,
                           DHT11_PRIORITY,
                           DHT11_TIMESLICE);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
        rt_kprintf("thread_manager: dht11 started\r\n");
    }
    else
    {
        rt_kprintf("thread_manager: dht11 create failed\r\n");
    }

    tid = rt_thread_create("plantctl",
                           plant_control_thread_entry,
                           RT_NULL,
                           PLANT_CTRL_STACK_SIZE,
                           PLANT_CTRL_PRIORITY,
                           PLANT_CTRL_TIMESLICE);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
        rt_kprintf("thread_manager: plant control started\r\n");
    }
    else
    {
        rt_kprintf("thread_manager: plant control create failed\r\n");
    }
}
