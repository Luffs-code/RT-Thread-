/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     16579       the first version
 */
#ifndef APPLICATIONS_MYCORE_BH1750_APP_H_
#define APPLICATIONS_MYCORE_BH1750_APP_H_
#ifndef __LIGHT_APP_H__
#define __LIGHT_APP_H__

#include <rtthread.h>

void light_app_init(void);
/* 线程入口，供 thread_manager 创建线程时使用 */
void light_thread_entry(void *parameter);
rt_bool_t light_get_latest(float *lux);
rt_bool_t light_get_latest_sample(float *lux, rt_uint32_t *sequence);

#endif


#endif /* APPLICATIONS_MYCORE_BH1750_APP_H_ */
