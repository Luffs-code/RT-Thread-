/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     16579       the first version
 */
#ifndef APPLICATIONS_MYCORE_DHT11_H_
#define APPLICATIONS_MYCORE_DHT11_H_
#ifndef __DHT11_H__
#define __DHT11_H__

#include <rtthread.h>

typedef struct
{
    uint8_t humi_high8bit;
    uint8_t humi_low8bit;
    uint8_t temp_high8bit;
    uint8_t temp_low8bit;
    uint8_t check_sum;

    float humidity;
    float temperature;

} DHT11_Data_TypeDef;

void dht11_init(void);

rt_err_t dht11_read(DHT11_Data_TypeDef *data);

#endif


#endif /* APPLICATIONS_MYCORE_DHT11_H_ */
