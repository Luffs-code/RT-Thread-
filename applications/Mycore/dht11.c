/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     16579       the first version
 */

#include "dht11.h"
#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>
#include <drv_common.h>

#define DHT11_PIN     GET_PIN(C, 2)

#define DHT11_HIGH    1
#define DHT11_LOW     0

static void dht11_pin_output(void)
{
    rt_pin_mode(DHT11_PIN, PIN_MODE_OUTPUT);
}

static void dht11_pin_input(void)
{
    rt_pin_mode(DHT11_PIN, PIN_MODE_INPUT_PULLUP);
}

static void dht11_write(uint8_t value)
{
    rt_pin_write(DHT11_PIN, value);
}

static uint8_t dht11_read_pin(void)
{
    return rt_pin_read(DHT11_PIN);
}

void dht11_init(void)
{
    dht11_pin_output();

    dht11_write(DHT11_HIGH);
}

static uint8_t dht11_read_byte(void)
{
    uint8_t i;
    uint8_t data = 0;
    uint32_t timeout;

    for (i = 0; i < 8; i++)
    {
        timeout = 10000;

        while (dht11_read_pin() == 0)
        {
            if (--timeout == 0)
            {
                return 0;
            }
        }

        rt_hw_us_delay(40);

        if (dht11_read_pin() == 1)
        {
            data |= (1 << (7 - i));
        }

        timeout = 10000;

        while (dht11_read_pin() == 1)
        {
            if (--timeout == 0)
            {
                return 0;
            }
        }
    }

    return data;
}

rt_err_t dht11_read(DHT11_Data_TypeDef *data)
{
    uint8_t sum;
    uint32_t timeout;
    rt_base_t level;

    dht11_pin_output();

    dht11_write(DHT11_LOW);

    rt_thread_mdelay(20);

    dht11_write(DHT11_HIGH);

    rt_hw_us_delay(30);

    dht11_pin_input();

    level = rt_hw_interrupt_disable();

    timeout = 10000;

    while (dht11_read_pin() == 1)
    {
        if (--timeout == 0)
        {
            rt_hw_interrupt_enable(level);
            return -RT_ETIMEOUT;
        }
    }

    timeout = 10000;

    while (dht11_read_pin() == 0)
    {
        if (--timeout == 0)
        {
            rt_hw_interrupt_enable(level);
            return -RT_ETIMEOUT;
        }
    }

    timeout = 10000;

    while (dht11_read_pin() == 1)
    {
        if (--timeout == 0)
        {
            rt_hw_interrupt_enable(level);
            return -RT_ETIMEOUT;
        }
    }

    data->humi_high8bit = dht11_read_byte();
    data->humi_low8bit  = dht11_read_byte();

    data->temp_high8bit = dht11_read_byte();
    data->temp_low8bit  = dht11_read_byte();

    data->check_sum     = dht11_read_byte();

    dht11_pin_output();

    dht11_write(DHT11_HIGH);

    rt_hw_interrupt_enable(level);

    data->humidity =
        data->humi_high8bit;

    data->temperature =
        data->temp_high8bit;

    sum =
        data->humi_high8bit +
        data->humi_low8bit +
        data->temp_high8bit +
        data->temp_low8bit;

    if (sum == data->check_sum)
    {
        return RT_EOK;
    }

    return -RT_ERROR;
}
