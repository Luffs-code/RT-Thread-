/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     16579       the first version
 */
#ifndef APPLICATIONS_MYCORE_DHT11_APP_H_
#define APPLICATIONS_MYCORE_DHT11_APP_H_
#ifndef __DHT11_APP_H__
#define __DHT11_APP_H__

#include <rtthread.h>

void dht11_app_init(void);

void dht11_app_run(void);

/* 线程入口，供 thread_manager 创建 */
void dht11_thread_entry(void *parameter);
rt_bool_t dht11_app_get_latest(float *temp, float *humi);

#endif


#endif /* APPLICATIONS_MYCORE_DHT11_APP_H_ */
