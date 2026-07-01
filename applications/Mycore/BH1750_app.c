/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     16579       the first version
 */
#include <rtthread.h>

#define DBG_TAG "light"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include "BH1750_app.h"
#include "bh1750.h"
#include "tjc_screen.h"

#define LIGHT_TJC_UPDATE_MS 2000
#define LIGHT_SAMPLE_INTERVAL_MS 200

static volatile float latest_light = 0.0f;
static volatile rt_bool_t latest_light_valid = RT_FALSE;
static volatile rt_uint32_t latest_light_sequence = 0;

void light_thread_entry(void *parameter)
{
    float light;
    rt_tick_t last_tjc_update = 0;

    (void)parameter;

    MX_I2C1_Init();

    if (bh1750_init() != RT_EOK)
    {
        LOG_E("BH1750 init failed");
        return;
    }

    while (1)
    {
        light = bh1750_read_light();

        if (light >= 0.0f)
        {
            latest_light = light;
            latest_light_valid = RT_TRUE;
            latest_light_sequence++;

            if (last_tjc_update == 0 ||
                    rt_tick_get() - last_tjc_update >= rt_tick_from_millisecond(LIGHT_TJC_UPDATE_MS))
            {
                tjc_show_light(light);
                last_tjc_update = rt_tick_get();
            }
        }

        rt_thread_mdelay(LIGHT_SAMPLE_INTERVAL_MS);
    }
}

void light_app_init(void)
{
    LOG_I("light app registered (thread creation moved to thread_manager)");
}

rt_bool_t light_get_latest_sample(float *lux, rt_uint32_t *sequence)
{
    rt_uint32_t seq_before;
    rt_uint32_t seq_after;
    float value;

    if (lux == RT_NULL || latest_light_valid == RT_FALSE)
    {
        return RT_FALSE;
    }

    do
    {
        seq_before = latest_light_sequence;
        value = latest_light;
        seq_after = latest_light_sequence;
    } while (seq_before != seq_after);

    *lux = value;
    if (sequence != RT_NULL)
    {
        *sequence = seq_after;
    }

    return RT_TRUE;
}

rt_bool_t light_get_latest(float *lux)
{
    return light_get_latest_sample(lux, RT_NULL);
}
