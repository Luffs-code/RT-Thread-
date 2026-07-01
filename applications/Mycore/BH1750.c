/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     16579       the first version
 */
#include "bh1750.h"
#include <board.h>
#include <rtthread.h>
#include <rtdevice.h>


#define BH1750_ADDR        (0x23 << 1)

#define BH1750_POWER_ON    0x01
#define BH1750_RESET       0x07
#define BH1750_CONT_H_MODE 0x10

/* 初始化BH1750 */
rt_err_t bh1750_init(void)
{
    uint8_t cmd;

    cmd = BH1750_POWER_ON;

    if (HAL_I2C_Master_Transmit(&hi2c1,
                                BH1750_ADDR,
                                &cmd,
                                1,
                                100) != HAL_OK)
    {
        return -RT_ERROR;
    }

    rt_thread_mdelay(10);

    cmd = BH1750_RESET;

    HAL_I2C_Master_Transmit(&hi2c1,
                            BH1750_ADDR,
                            &cmd,
                            1,
                            100);

    rt_thread_mdelay(10);

    cmd = BH1750_CONT_H_MODE;

    if (HAL_I2C_Master_Transmit(&hi2c1,
                                BH1750_ADDR,
                                &cmd,
                                1,
                                100) != HAL_OK)
    {
        return -RT_ERROR;
    }

    return RT_EOK;
}

/* 读取光照值 */
float bh1750_read_light(void)
{
    uint8_t buf[2];
    uint16_t raw_data;
    float lux;

    if (HAL_I2C_Master_Receive(&hi2c1,
                               BH1750_ADDR,
                               buf,
                               2,
                               100) != HAL_OK)
    {
        return -1;
    }

    raw_data = (buf[0] << 8) | buf[1];

    lux = raw_data / 1.2f;

    return lux;
}
