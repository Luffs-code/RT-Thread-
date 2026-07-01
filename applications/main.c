/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-07     RT-Thread    first version
 */

#include <rtthread.h>

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include "paj7620u2.h"
#include "tjc_screen.h"
#include "bh1750.h"
#include "OLED.h"
#include "Mycore/dht11_app.h"
#include "Mycore/pump.h"
#include "Mycore/thread_manager.h"
#include "Mycore/ws2812.h"
int main(void)
{
    if (tjc_screen_init() == RT_EOK)
    {
        rt_thread_mdelay(200);
//        tjc_printf("page main");
//        rt_thread_mdelay(100);
 //        tjc_printf("main.t_humi.txt=\"60%%\"");
//        tjc_printf("main.t_light.txt=\"123 lx\"");
//        tjc_printf("main.t_soil.txt=\"77%%\"");
//        tjc_printf("main.t_gesture.txt=\"NONE\"");
    }

    dht11_app_init();
    pump_init();
//    pump_always_on_test();
//    pump_test(500, 500, 3);
    ws281x_init();
    ws281x_set_brightness_percent(20);
    rt_thread_mdelay(2);
    ws281x_pa7_close();
    thread_manager_init();

    return RT_EOK;
}
