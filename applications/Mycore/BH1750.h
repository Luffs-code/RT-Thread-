/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     16579       the first version
 */
#ifndef APPLICATIONS_MYCORE_BH1750_H_
#define APPLICATIONS_MYCORE_BH1750_H_

#ifndef __BH1750_H__
#define __BH1750_H__

#include <rtthread.h>
#include "i2c.h"
#include "stm32f4xx_hal_i2c.h"

rt_err_t bh1750_init(void);
extern I2C_HandleTypeDef hi2c1;

float bh1750_read_light(void);

#endif

#endif /* APPLICATIONS_MYCORE_BH1750_H_ */
