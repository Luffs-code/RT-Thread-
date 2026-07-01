/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-16     16579       the first version
 */
#ifndef APPLICATIONS_SOLIDWET_H_
#define APPLICATIONS_SOILDWET_H_
#ifndef __SOLIDWET_H__
#define __SOLIDWET_H__

#include <rtthread.h>
#include <rtdevice.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化土壤湿度传感器 */
rt_err_t solidwet_init(void);

/* 获取当前湿度值 */
rt_uint32_t solidwet_read(void);
void solidwet_set_target_percent(rt_uint8_t percent);
rt_uint8_t solidwet_get_target_percent(void);
rt_bool_t solidwet_get_percent(float *percent);

/* 线程入口，供 thread_manager 创建 */
void solidwet_thread_entry(void *parameter);

#ifdef __cplusplus
}
#endif

#endif /* __SOLIDWET_H__ */


#endif /* APPLICATIONS_SOLIDWET_H_ */
