/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     16579       the first version
 */
#include <rtthread.h>

#define DBG_TAG "dht11_app"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include "dht11.h"
#include "dht11_app.h"
#include "tjc_screen.h"

static DHT11_Data_TypeDef dht11_data;
static volatile rt_bool_t dht11_data_valid = RT_FALSE;

void dht11_app_init(void)
{
    LOG_I("dht11 app registered (thread creation moved to thread_manager)");
}

void dht11_app_run(void)
{
    if (dht11_read(&dht11_data) == RT_EOK)
    {
        dht11_data_valid = RT_TRUE;
        tjc_show_temp_humi(dht11_data.temperature, dht11_data.humidity);
    }
    else
    {
        rt_kprintf("DHT11 failed\r\n");
    }
}

void dht11_thread_entry(void *parameter)
{
    (void)parameter;

    dht11_init();

    while (1)
    {
        int attempts = 0;
        rt_err_t res;

        do
        {
            res = dht11_read(&dht11_data);
            if (res == RT_EOK)
            {
                break;
            }

            attempts++;
            rt_kprintf("DHT11 read attempt %d failed\r\n", attempts);
            rt_thread_mdelay(500);
        } while (attempts < 3);

        if (res == RT_EOK)
        {
            dht11_data_valid = RT_TRUE;
            tjc_show_temp_humi(dht11_data.temperature, dht11_data.humidity);
            rt_kprintf("DHT11: T=%dC H=%d%%\r\n",
                       (int)dht11_data.temperature,
                       (int)dht11_data.humidity);
        }
        else
        {
            rt_kprintf("DHT11 read failed after %d attempts\r\n", attempts);
        }

        if (res == RT_EOK)
        {
            rt_thread_mdelay(10000);
        }
        else
        {
            rt_thread_mdelay(2000);
        }
    }
}

rt_bool_t dht11_app_get_latest(float *temp, float *humi)
{
    if (dht11_data_valid == RT_FALSE)
    {
        return RT_FALSE;
    }

    if (temp != RT_NULL)
    {
        *temp = dht11_data.temperature;
    }

    if (humi != RT_NULL)
    {
        *humi = dht11_data.humidity;
    }

    return RT_TRUE;
}
