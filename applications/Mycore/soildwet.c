/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-16     16579       the first version
 */
#include "solidwet.h"
#include "tjc_screen.h"

#define DBG_TAG "solidwet"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#define SOLIDWET_TJC_UPDATE_MS 2000
#define SOLIDWET_ADC_AIR              1000.0f
#define SOLIDWET_ADC_WET              4095.0f
#define SOLIDWET_FILTER_ALPHA         0.25f

static rt_adc_device_t adc_dev = RT_NULL;
static rt_uint32_t adc_val = 0;
static float Soilwet_val = 0;
static volatile rt_bool_t soilwet_valid = RT_FALSE;
static volatile rt_uint8_t target_soil_percent = 20;

static float solidwet_adc_to_percent(rt_uint32_t adc)
{
    float percent = ((float)adc - SOLIDWET_ADC_AIR) * 100.0f /
                    (SOLIDWET_ADC_WET - SOLIDWET_ADC_AIR);

    if (percent < 0.0f)
    {
        percent = 0.0f;
    }
    else if (percent > 100.0f)
    {
        percent = 100.0f;
    }

    return percent;
}

void solidwet_thread_entry(void *parameter)
{
    rt_tick_t last_tjc_update = 0;

    (void)parameter;

    while (1)
    {
        rt_uint32_t sum = 0;
        int i;

        for (i = 0; i < 1000; i++)
        {
            sum += rt_adc_read(adc_dev, 1);
            rt_thread_mdelay(1);
        }

        adc_val = sum / 1000;
        if (soilwet_valid == RT_FALSE)
        {
            Soilwet_val = solidwet_adc_to_percent(adc_val);
        }
        else
        {
            Soilwet_val = Soilwet_val * (1.0f - SOLIDWET_FILTER_ALPHA) +
                          solidwet_adc_to_percent(adc_val) * SOLIDWET_FILTER_ALPHA;
        }
        soilwet_valid = RT_TRUE;

        if (last_tjc_update == 0 ||
                rt_tick_get() - last_tjc_update >= rt_tick_from_millisecond(SOLIDWET_TJC_UPDATE_MS))
        {
            tjc_show_soil_wet(Soilwet_val);
            last_tjc_update = rt_tick_get();
        }
    }
}

rt_err_t solidwet_init(void)
{
    rt_err_t ret = RT_EOK;

    adc_dev = (rt_adc_device_t)rt_device_find("adc1");
    if (adc_dev == RT_NULL)
    {
        LOG_E("rt_device_find failed");
        return -RT_ERROR;
    }

    ret = rt_adc_enable(adc_dev, 1);
    if (ret < 0)
    {
        LOG_E("adc1 enable failed");
        return ret;
    }

    return RT_EOK;
}

rt_uint32_t solidwet_read(void)
{
    return adc_val;
}

void solidwet_set_target_percent(rt_uint8_t percent)
{
    if (percent > 100)
    {
        percent = 100;
    }

    target_soil_percent = percent;
}

rt_uint8_t solidwet_get_target_percent(void)
{
    return target_soil_percent;
}

rt_bool_t solidwet_get_percent(float *percent)
{
    if (percent == RT_NULL || soilwet_valid == RT_FALSE)
    {
        return RT_FALSE;
    }

    *percent = Soilwet_val;
    return RT_TRUE;
}
