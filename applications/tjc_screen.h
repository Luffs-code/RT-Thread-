/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-28     16579       the first version
 */
#ifndef APPLICATIONS_TJC_SCREEN_H_
#define APPLICATIONS_TJC_SCREEN_H_
#ifndef __TJC_SCREEN_H__
#define __TJC_SCREEN_H__

#include <rtthread.h>

rt_err_t tjc_screen_init(void);
rt_size_t tjc_send_cmd(const char *cmd);
rt_size_t tjc_printf(const char *fmt, ...);
rt_size_t tjc_show_temp_humi(float temp, float humi);
rt_size_t tjc_show_soil_wet(float percent);
rt_size_t tjc_show_light(float lux);
void tjc_show_targets_on_oled(void);
rt_uint8_t tjc_get_target_led_percent(void);
void tjc_page_next(void);
void tjc_page_prev(void);

#endif


#endif /* APPLICATIONS_TJC_SCREEN_H_ */
