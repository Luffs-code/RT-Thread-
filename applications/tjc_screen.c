/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-28     16579       the first version
 */
#include "tjc_screen.h"
#include "Mycore/solidwet.h"
#include <rtdevice.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define TJC_UART_NAME   "uart2"
#define TJC_HISTORY_SIZE 121
//#define TJC_HISTORY_SPAN_MS (6U * 60U * 60U * 1000U)
#define TJC_HISTORY_SPAN_MS (60U * 1000U)
#define TJC_RECORD_INTERVAL_MS (TJC_HISTORY_SPAN_MS / (TJC_HISTORY_SIZE - 1U))
#define TJC_RECORD_CHECK_MS 1000U
#define TJC_UART_RX_BUFSZ 512
#define TJC_RX_THREAD_STACK_SIZE 4096
#define TJC_RX_THREAD_PRIORITY 18
#define TJC_RX_THREAD_TIMESLICE 10
#define TJC_RECORD_THREAD_STACK_SIZE 1024
#define TJC_RECORD_THREAD_PRIORITY 24
#define TJC_RECORD_THREAD_TIMESLICE 10
#define TJC_REDRAW_THREAD_STACK_SIZE 2048
#define TJC_REDRAW_THREAD_PRIORITY 25
#define TJC_REDRAW_THREAD_TIMESLICE 10
#define TJC_TEMP_CURVE_MIN_C 15.0f
#define TJC_TEMP_CURVE_MAX_C 40.0f
#define TJC_LIGHT_CURVE_MAX_LUX 500.0f
#define TJC_CURVE_MAX_VALUE 70.0f
#define TJC_WAVE_TEMP_ID 1
#define TJC_WAVE_HUMI_ID 2
#define TJC_WAVE_LIGHT_ID 3
#define TJC_WAVE_SOIL_ID 4

typedef enum
{
    TJC_PAGE_MAIN = 0,
    TJC_PAGE_DATA,
    TJC_PAGE_SETTING,
    TJC_PAGE_COUNT
} tjc_page_t;

static rt_device_t tjc_uart = RT_NULL;
static rt_mutex_t tjc_mutex = RT_NULL;
static rt_mutex_t tjc_data_mutex = RT_NULL;
static rt_sem_t tjc_rx_sem = RT_NULL;
static rt_sem_t tjc_redraw_sem = RT_NULL;
static rt_thread_t tjc_rx_thread = RT_NULL;
static rt_thread_t tjc_record_thread = RT_NULL;
static rt_thread_t tjc_redraw_thread = RT_NULL;

static float tjc_latest_temp = 0.0f;
static float tjc_latest_humi = 0.0f;
static float tjc_latest_light = 0.0f;
static float tjc_latest_soil = 0.0f;
static rt_uint8_t tjc_data_valid = 0;
static volatile rt_bool_t tjc_data_page_active = RT_FALSE;
static volatile rt_bool_t tjc_redraw_pending = RT_FALSE;
static volatile rt_bool_t tjc_history_redrawing = RT_FALSE;
static volatile rt_uint32_t tjc_redraw_seq = 0;
static volatile rt_uint8_t tjc_target_led_percent = 20;
static volatile tjc_page_t tjc_current_page = TJC_PAGE_MAIN;

static rt_uint8_t temp_buf[TJC_HISTORY_SIZE];
static rt_uint8_t humi_buf[TJC_HISTORY_SIZE];
static rt_uint8_t light_buf[TJC_HISTORY_SIZE];
static rt_uint8_t soil_buf[TJC_HISTORY_SIZE];
static int tjc_record_head = 0;
static int tjc_record_count = 0;

#define TJC_VALID_TEMP  (1U << 0)
#define TJC_VALID_HUMI  (1U << 1)
#define TJC_VALID_LIGHT (1U << 2)
#define TJC_VALID_SOIL  (1U << 3)
#define TJC_VALID_ALL   (TJC_VALID_TEMP | TJC_VALID_HUMI | TJC_VALID_LIGHT | TJC_VALID_SOIL)

static void tjc_handle_page_cmd(const char *cmd);

static const char *tjc_page_name(tjc_page_t page)
{
    switch (page)
    {
    case TJC_PAGE_DATA:
        return "data";
    case TJC_PAGE_SETTING:
        return "setting";
    case TJC_PAGE_MAIN:
    default:
        return "main";
    }
}

static char tjc_char_upper(char ch)
{
    if (ch >= 'a' && ch <= 'z')
    {
        return (char)(ch - 'a' + 'A');
    }

    return ch;
}

static rt_bool_t tjc_text_contains_ci(const char *text, const char *pattern)
{
    int i;
    int j;

    if (text == RT_NULL || pattern == RT_NULL || pattern[0] == '\0')
    {
        return RT_FALSE;
    }

    for (i = 0; text[i] != '\0'; i++)
    {
        for (j = 0; pattern[j] != '\0'; j++)
        {
            if (text[i + j] == '\0' ||
                    tjc_char_upper(text[i + j]) != tjc_char_upper(pattern[j]))
            {
                break;
            }
        }

        if (pattern[j] == '\0')
        {
            return RT_TRUE;
        }
    }

    return RT_FALSE;
}

static int tjc_float_to_int(float value)
{
    if (value >= 0.0f)
    {
        return (int)(value + 0.5f);
    }

    return (int)(value - 0.5f);
}

static int tjc_percent_to_int(float value)
{
    if (value < 0.0f)
    {
        value = 0.0f;
    }
    else if (value > 100.0f)
    {
        value = 100.0f;
    }

    return tjc_float_to_int(value);
}

static int tjc_curve_clamp(float value)
{
    if (value < 0.0f)
    {
        value = 0.0f;
    }
    else if (value > TJC_CURVE_MAX_VALUE)
    {
        value = TJC_CURVE_MAX_VALUE;
    }

    return tjc_float_to_int(value);
}

static int tjc_temp_to_curve(float temp)
{
    return tjc_curve_clamp((temp - TJC_TEMP_CURVE_MIN_C) *
                           TJC_CURVE_MAX_VALUE /
                           (TJC_TEMP_CURVE_MAX_C - TJC_TEMP_CURVE_MIN_C));
}

static int tjc_percent_to_curve(float percent)
{
    return tjc_curve_clamp(percent * TJC_CURVE_MAX_VALUE / 100.0f);
}

static int tjc_light_to_curve(float lux)
{
    return tjc_curve_clamp(lux * TJC_CURVE_MAX_VALUE / TJC_LIGHT_CURVE_MAX_LUX);
}

static rt_uint8_t tjc_clamp_percent_int(int value)
{
    if (value < 0)
    {
        return 0;
    }
    else if (value > 100)
    {
        return 100;
    }

    return (rt_uint8_t)value;
}

static rt_bool_t tjc_target_prefix_len(const rt_uint8_t *buf, int len, int *prefix_len)
{
    if (buf == RT_NULL || prefix_len == RT_NULL)
    {
        return RT_FALSE;
    }

    if (len >= 4 && rt_memcmp(buf, "LED=", 4) == 0)
    {
        *prefix_len = 4;
        return RT_TRUE;
    }

    if (len >= 5 && rt_memcmp(buf, "SOIL=", 5) == 0)
    {
        *prefix_len = 5;
        return RT_TRUE;
    }

    if (len >= 4 && rt_memcmp(buf, "SOI=", 4) == 0)
    {
        *prefix_len = 4;
        return RT_TRUE;
    }

    return RT_FALSE;
}

static rt_bool_t tjc_payload_is_ascii_digits(const rt_uint8_t *payload, int len)
{
    int i;

    if (payload == RT_NULL || len <= 0)
    {
        return RT_FALSE;
    }

    for (i = 0; i < len; i++)
    {
        if (payload[i] < '0' || payload[i] > '9')
        {
            return RT_FALSE;
        }
    }

    return RT_TRUE;
}

static rt_bool_t tjc_parse_target_value(const rt_uint8_t *payload, int len, int *value)
{
    int i;
    int parsed_value = 0;

    if (payload == RT_NULL || value == RT_NULL || len <= 0)
    {
        return RT_FALSE;
    }

    if (tjc_payload_is_ascii_digits(payload, len))
    {
        for (i = 0; i < len; i++)
        {
            parsed_value = parsed_value * 10 + (payload[i] - '0');
        }

        *value = parsed_value;
        return RT_TRUE;
    }

    if (len >= 4)
    {
        *value = (int)((rt_uint32_t)payload[0] |
                       ((rt_uint32_t)payload[1] << 8) |
                       ((rt_uint32_t)payload[2] << 16) |
                       ((rt_uint32_t)payload[3] << 24));
        return RT_TRUE;
    }

    return RT_FALSE;
}

void tjc_show_targets_on_oled(void)
{
    /* OLED status page is now rendered by plant_control.c. */
}

rt_uint8_t tjc_get_target_led_percent(void)
{
    return tjc_target_led_percent;
}

static void tjc_handle_target_frame(const rt_uint8_t *buf, int len)
{
    int value;
    rt_uint8_t percent;
    int prefix_len;

    if (!tjc_target_prefix_len(buf, len, &prefix_len))
    {
        return;
    }

    if (!tjc_parse_target_value(buf + prefix_len, len - prefix_len, &value))
    {
        return;
    }

    percent = tjc_clamp_percent_int(value);

    if (prefix_len == 4 && rt_memcmp(buf, "LED=", 4) == 0)
    {
        tjc_target_led_percent = percent;
        /* plant_control.c applies this target; writing here causes a white flash. */
        tjc_show_targets_on_oled();
        rt_kprintf("TJC led brightness=%d%%\r\n", percent);
    }
    else
    {
        solidwet_set_target_percent(percent);
        tjc_show_targets_on_oled();
        rt_kprintf("TJC target soil=%d%%\r\n", percent);
    }
}

static void tjc_handle_rx_frame(const rt_uint8_t *buf, int len)
{
    char text[64];
    int copy_len;

    if (buf == RT_NULL || len <= 0)
    {
        return;
    }

    tjc_handle_target_frame(buf, len);

    copy_len = len;
    if (copy_len >= (int)sizeof(text))
    {
        copy_len = sizeof(text) - 1;
    }

    rt_memcpy(text, buf, copy_len);
    text[copy_len] = '\0';
    tjc_handle_page_cmd(text);
}

static void tjc_request_redraw(void)
{
    tjc_redraw_seq++;
    tjc_history_redrawing = RT_FALSE;
    tjc_redraw_pending = RT_TRUE;

    if (tjc_redraw_sem != RT_NULL)
    {
        rt_sem_release(tjc_redraw_sem);
    }
}

static void tjc_cancel_redraw(void)
{
    tjc_redraw_seq++;
    tjc_redraw_pending = RT_FALSE;
    tjc_history_redrawing = RT_FALSE;
}

static void tjc_apply_page_state(tjc_page_t page, rt_bool_t force_redraw)
{
    tjc_current_page = page;

    if (page == TJC_PAGE_DATA)
    {
        tjc_data_page_active = RT_TRUE;
        if (force_redraw)
        {
            tjc_request_redraw();
        }
    }
    else
    {
        tjc_data_page_active = RT_FALSE;
        tjc_cancel_redraw();
    }
}

static void tjc_switch_page(tjc_page_t page)
{
    tjc_printf("page %s", tjc_page_name(page));
    tjc_apply_page_state(page, RT_TRUE);
}

void tjc_page_next(void)
{
    tjc_page_t next_page = (tjc_page_t)((tjc_current_page + 1) % TJC_PAGE_COUNT);

    tjc_switch_page(next_page);
}

void tjc_page_prev(void)
{
    tjc_page_t prev_page;

    if (tjc_current_page == TJC_PAGE_MAIN)
    {
        prev_page = TJC_PAGE_SETTING;
    }
    else
    {
        prev_page = (tjc_page_t)(tjc_current_page - 1);
    }

    tjc_switch_page(prev_page);
}

static rt_bool_t tjc_record_latest(void)
{
    rt_uint8_t temp_point = 0;
    rt_uint8_t humi_point = 0;
    rt_uint8_t light_point = 0;
    rt_uint8_t soil_point = 0;
    rt_bool_t recorded = RT_FALSE;

    if (tjc_data_mutex == RT_NULL)
    {
        return RT_FALSE;
    }

    rt_mutex_take(tjc_data_mutex, RT_WAITING_FOREVER);

    if ((tjc_data_valid & TJC_VALID_ALL) == TJC_VALID_ALL)
    {
        temp_point = tjc_temp_to_curve(tjc_latest_temp);
        humi_point = tjc_percent_to_curve(tjc_latest_humi);
        light_point = tjc_light_to_curve(tjc_latest_light);
        soil_point = tjc_percent_to_curve(tjc_latest_soil);

        temp_buf[tjc_record_head] = temp_point;
        humi_buf[tjc_record_head] = humi_point;
        light_buf[tjc_record_head] = light_point;
        soil_buf[tjc_record_head] = soil_point;

        tjc_record_head = (tjc_record_head + 1) % TJC_HISTORY_SIZE;
        if (tjc_record_count < TJC_HISTORY_SIZE)
        {
            tjc_record_count++;
        }
        recorded = RT_TRUE;
    }

    rt_mutex_release(tjc_data_mutex);

    if (recorded && tjc_data_page_active && !tjc_history_redrawing)
    {
        tjc_printf("add %d,0,%d", TJC_WAVE_TEMP_ID, temp_point);
        tjc_printf("add %d,0,%d", TJC_WAVE_HUMI_ID, humi_point);
        tjc_printf("add %d,0,%d", TJC_WAVE_LIGHT_ID, light_point);
        tjc_printf("add %d,0,%d", TJC_WAVE_SOIL_ID, soil_point);
    }

    return recorded;
}

static void tjc_redraw_data_page(rt_uint32_t seq)
{
    rt_uint8_t temp_copy[TJC_HISTORY_SIZE];
    rt_uint8_t humi_copy[TJC_HISTORY_SIZE];
    rt_uint8_t light_copy[TJC_HISTORY_SIZE];
    rt_uint8_t soil_copy[TJC_HISTORY_SIZE];
    int point_index;
    int point_count;
    int i;

    if (tjc_data_mutex == RT_NULL)
    {
        return;
    }

    rt_mutex_take(tjc_data_mutex, RT_WAITING_FOREVER);

    point_count = tjc_record_count;
    point_index = (tjc_record_head - point_count + TJC_HISTORY_SIZE) % TJC_HISTORY_SIZE;

    for (i = 0; i < point_count; i++)
    {
        int idx = (point_index + i) % TJC_HISTORY_SIZE;

        temp_copy[i] = temp_buf[idx];
        humi_copy[i] = humi_buf[idx];
        light_copy[i] = light_buf[idx];
        soil_copy[i] = soil_buf[idx];
    }

    rt_mutex_release(tjc_data_mutex);

    if (!tjc_data_page_active || seq != tjc_redraw_seq)
    {
        return;
    }

    tjc_history_redrawing = RT_TRUE;

    tjc_printf("cle %d,255", TJC_WAVE_TEMP_ID);
    tjc_printf("cle %d,255", TJC_WAVE_HUMI_ID);
    tjc_printf("cle %d,255", TJC_WAVE_LIGHT_ID);
    tjc_printf("cle %d,255", TJC_WAVE_SOIL_ID);

    for (i = 0; i < point_count; i++)
    {
        if (!tjc_data_page_active || seq != tjc_redraw_seq)
        {
            break;
        }

        tjc_printf("add %d,0,%d", TJC_WAVE_TEMP_ID, temp_copy[i]);
        tjc_printf("add %d,0,%d", TJC_WAVE_HUMI_ID, humi_copy[i]);
        tjc_printf("add %d,0,%d", TJC_WAVE_LIGHT_ID, light_copy[i]);
        tjc_printf("add %d,0,%d", TJC_WAVE_SOIL_ID, soil_copy[i]);
        rt_thread_mdelay(2);
    }

    if (seq == tjc_redraw_seq)
    {
        tjc_history_redrawing = RT_FALSE;
    }
}

static void tjc_handle_page_cmd(const char *cmd)
{
    if (cmd == RT_NULL)
    {
        return;
    }

    if (tjc_text_contains_ci(cmd, "PAGE=DATA") ||
            tjc_text_contains_ci(cmd, "page data"))
    {
        tjc_apply_page_state(TJC_PAGE_DATA, RT_TRUE);
    }
    else if (tjc_text_contains_ci(cmd, "PAGE=MAIN") ||
            tjc_text_contains_ci(cmd, "page main"))
    {
        tjc_apply_page_state(TJC_PAGE_MAIN, RT_FALSE);
    }
    else if (tjc_text_contains_ci(cmd, "PAGE=SETTING") ||
            tjc_text_contains_ci(cmd, "page setting"))
    {
        tjc_apply_page_state(TJC_PAGE_SETTING, RT_FALSE);
    }
}

static void tjc_rx_parse(rt_uint8_t ch)
{
    static rt_uint8_t rx_buf[64];
    static int rx_len = 0;
    static int ff_count = 0;
    int prefix_len;
    int payload_len;

    if (ch == 0xFF)
    {
        ff_count++;
        if (ff_count >= 3)
        {
            if (rx_len > 0)
            {
                tjc_handle_rx_frame(rx_buf, rx_len);
            }
            rx_len = 0;
            ff_count = 0;
        }
        return;
    }

    ff_count = 0;

    if (ch == '\r' || ch == '\n')
    {
        if (tjc_target_prefix_len(rx_buf, rx_len, &prefix_len))
        {
            payload_len = rx_len - prefix_len;
            if (payload_len == 0 ||
                    (payload_len > 0 &&
                     payload_len < 4 &&
                     !tjc_payload_is_ascii_digits(rx_buf + prefix_len, payload_len)))
            {
                if (rx_len < (int)sizeof(rx_buf))
                {
                    rx_buf[rx_len++] = ch;
                }

                if (rx_len - prefix_len >= 4)
                {
                    tjc_handle_rx_frame(rx_buf, rx_len);
                    rx_len = 0;
                }
                return;
            }
        }

        if (rx_len > 0)
        {
            tjc_handle_rx_frame(rx_buf, rx_len);
            rx_len = 0;
        }
        return;
    }

    if (rx_len < (int)sizeof(rx_buf))
    {
        rx_buf[rx_len++] = ch;

        if (tjc_target_prefix_len(rx_buf, rx_len, &prefix_len))
        {
            payload_len = rx_len - prefix_len;
            if (payload_len >= 4 &&
                    !tjc_payload_is_ascii_digits(rx_buf + prefix_len, payload_len))
            {
                tjc_handle_rx_frame(rx_buf, rx_len);
                rx_len = 0;
                return;
            }
        }

        if (rx_len < (int)sizeof(rx_buf))
        {
            rx_buf[rx_len] = '\0';
            if (tjc_text_contains_ci((char *)rx_buf, "PAGE=DATA") ||
                    tjc_text_contains_ci((char *)rx_buf, "PAGE=MAIN") ||
                    tjc_text_contains_ci((char *)rx_buf, "PAGE=SETTING") ||
                    tjc_text_contains_ci((char *)rx_buf, "page data") ||
                    tjc_text_contains_ci((char *)rx_buf, "page main") ||
                    tjc_text_contains_ci((char *)rx_buf, "page setting"))
            {
                tjc_handle_rx_frame(rx_buf, rx_len);
                rx_len = 0;
            }
        }
    }
    else
    {
        rx_len = 0;
    }
}

static rt_err_t tjc_rx_indicate(rt_device_t dev, rt_size_t size)
{
    (void)dev;
    (void)size;

    if (tjc_rx_sem != RT_NULL)
    {
        rt_sem_release(tjc_rx_sem);
    }

    return RT_EOK;
}

static void tjc_rx_thread_entry(void *parameter)
{
    rt_uint8_t ch;

    (void)parameter;

    while (1)
    {
        rt_sem_take(tjc_rx_sem, RT_WAITING_FOREVER);

        while (rt_device_read(tjc_uart, 0, &ch, 1) == 1)
        {
            tjc_rx_parse(ch);
        }
    }
}

static void tjc_record_thread_entry(void *parameter)
{
    rt_tick_t last_record_tick = 0;

    (void)parameter;

    while (1)
    {
        rt_tick_t now = rt_tick_get();

        if (last_record_tick == 0 ||
                now - last_record_tick >= rt_tick_from_millisecond(TJC_RECORD_INTERVAL_MS))
        {
            if (tjc_record_latest())
            {
                last_record_tick = now;
            }
        }

        rt_thread_mdelay(TJC_RECORD_CHECK_MS);
    }
}

static void tjc_redraw_thread_entry(void *parameter)
{
    (void)parameter;

    while (1)
    {
        rt_sem_take(tjc_redraw_sem, RT_WAITING_FOREVER);

        if (tjc_redraw_pending)
        {
            rt_uint32_t seq = tjc_redraw_seq;

            tjc_redraw_pending = RT_FALSE;
            rt_thread_mdelay(100);

            if (tjc_data_page_active && seq == tjc_redraw_seq)
            {
                tjc_redraw_data_page(seq);
            }
        }
    }
}

rt_err_t tjc_screen_init(void)
{
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;

    if (tjc_mutex == RT_NULL)
    {
        tjc_mutex = rt_mutex_create("tjc_mtx", RT_IPC_FLAG_PRIO);
        if (tjc_mutex == RT_NULL)
        {
            rt_kprintf("TJC mutex create failed\r\n");
            return -RT_ERROR;
        }
    }

    if (tjc_data_mutex == RT_NULL)
    {
        tjc_data_mutex = rt_mutex_create("tjc_data", RT_IPC_FLAG_PRIO);
        if (tjc_data_mutex == RT_NULL)
        {
            rt_kprintf("TJC data mutex create failed\r\n");
            return -RT_ERROR;
        }
    }

    if (tjc_rx_sem == RT_NULL)
    {
        tjc_rx_sem = rt_sem_create("tjc_rx", 0, RT_IPC_FLAG_PRIO);
        if (tjc_rx_sem == RT_NULL)
        {
            rt_kprintf("TJC rx sem create failed\r\n");
            return -RT_ERROR;
        }
    }

    if (tjc_redraw_sem == RT_NULL)
    {
        tjc_redraw_sem = rt_sem_create("tjc_rd", 0, RT_IPC_FLAG_PRIO);
        if (tjc_redraw_sem == RT_NULL)
        {
            rt_kprintf("TJC redraw sem create failed\r\n");
            return -RT_ERROR;
        }
    }

    tjc_uart = rt_device_find(TJC_UART_NAME);
    if (tjc_uart == RT_NULL)
    {
        rt_kprintf("TJC uart find failed: %s\r\n", TJC_UART_NAME);
        return -RT_ERROR;
    }

    config.baud_rate = BAUD_RATE_9600;
    config.data_bits = DATA_BITS_8;
    config.stop_bits = STOP_BITS_1;
    config.parity    = PARITY_NONE;
    config.bufsz     = TJC_UART_RX_BUFSZ;

    rt_device_control(tjc_uart, RT_DEVICE_CTRL_CONFIG, &config);

    if (rt_device_open(tjc_uart, RT_DEVICE_FLAG_RDWR | RT_DEVICE_FLAG_INT_RX) != RT_EOK)
    {
        rt_kprintf("TJC uart open failed\r\n");
        return -RT_ERROR;
    }

    rt_device_set_rx_indicate(tjc_uart, tjc_rx_indicate);

    if (tjc_rx_thread == RT_NULL)
    {
        tjc_rx_thread = rt_thread_create("tjc_rx",
                                         tjc_rx_thread_entry,
                                         RT_NULL,
                                         TJC_RX_THREAD_STACK_SIZE,
                                         TJC_RX_THREAD_PRIORITY,
                                         TJC_RX_THREAD_TIMESLICE);
        if (tjc_rx_thread != RT_NULL)
        {
            rt_thread_startup(tjc_rx_thread);
        }
        else
        {
            rt_kprintf("TJC rx thread create failed\r\n");
        }
    }

    if (tjc_record_thread == RT_NULL)
    {
        tjc_record_thread = rt_thread_create("tjc_rec",
                                             tjc_record_thread_entry,
                                             RT_NULL,
                                             TJC_RECORD_THREAD_STACK_SIZE,
                                             TJC_RECORD_THREAD_PRIORITY,
                                             TJC_RECORD_THREAD_TIMESLICE);
        if (tjc_record_thread != RT_NULL)
        {
            rt_thread_startup(tjc_record_thread);
        }
        else
        {
            rt_kprintf("TJC record thread create failed\r\n");
        }
    }

    if (tjc_redraw_thread == RT_NULL)
    {
        tjc_redraw_thread = rt_thread_create("tjc_draw",
                                             tjc_redraw_thread_entry,
                                             RT_NULL,
                                             TJC_REDRAW_THREAD_STACK_SIZE,
                                             TJC_REDRAW_THREAD_PRIORITY,
                                             TJC_REDRAW_THREAD_TIMESLICE);
        if (tjc_redraw_thread != RT_NULL)
        {
            rt_thread_startup(tjc_redraw_thread);
        }
        else
        {
            rt_kprintf("TJC redraw thread create failed\r\n");
        }
    }

    tjc_send_cmd("bkcmd=0");

    return RT_EOK;
}

rt_size_t tjc_send_cmd(const char *cmd)
{
    rt_size_t size = 0;
    const rt_uint8_t end[3] = {0xFF, 0xFF, 0xFF};

    if (tjc_uart == RT_NULL || cmd == RT_NULL)
    {
        return 0;
    }

    if (tjc_mutex != RT_NULL)
    {
        rt_mutex_take(tjc_mutex, RT_WAITING_FOREVER);
    }

    size += rt_device_write(tjc_uart, 0, cmd, rt_strlen(cmd));
    size += rt_device_write(tjc_uart, 0, end, 3);

    if (tjc_mutex != RT_NULL)
    {
        rt_mutex_release(tjc_mutex);
    }

    return size;
}

rt_size_t tjc_printf(const char *fmt, ...)
{
    char buf[128];
    va_list args;

    if (fmt == RT_NULL)
    {
        return 0;
    }

    va_start(args, fmt);
    rt_vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    return tjc_send_cmd(buf);
}

rt_size_t tjc_show_temp_humi(float temp, float humi)
{
    int display_temp = tjc_float_to_int(temp);
    int display_humi = tjc_percent_to_int(humi);

    rt_size_t size = 0;

    if (tjc_data_mutex != RT_NULL)
    {
        rt_mutex_take(tjc_data_mutex, RT_WAITING_FOREVER);
        tjc_latest_temp = temp;
        tjc_latest_humi = humi;
        tjc_data_valid |= TJC_VALID_TEMP | TJC_VALID_HUMI;
        rt_mutex_release(tjc_data_mutex);
    }

    size += tjc_printf("main.t_temp.txt=\"%dC\"", display_temp);
    size += tjc_printf("main.t_humi.txt=\"%d%%\"", display_humi);

    return size;
}

rt_size_t tjc_show_soil_wet(float percent)
{
    int display_percent;

    rt_size_t size = 0;

    display_percent = tjc_percent_to_int(percent);

    if (tjc_data_mutex != RT_NULL)
    {
        rt_mutex_take(tjc_data_mutex, RT_WAITING_FOREVER);
        tjc_latest_soil = percent;
        tjc_data_valid |= TJC_VALID_SOIL;
        rt_mutex_release(tjc_data_mutex);
    }

    size += tjc_printf("main.t_soil.txt=\"%d%%\"", display_percent);

    return size;
}

rt_size_t tjc_show_light(float lux)
{
    int display_lux;

    rt_size_t size = 0;

    if (lux < 0.0f)
    {
        lux = 0.0f;
    }

    display_lux = tjc_float_to_int(lux);

    if (tjc_data_mutex != RT_NULL)
    {
        rt_mutex_take(tjc_data_mutex, RT_WAITING_FOREVER);
        tjc_latest_light = lux;
        tjc_data_valid |= TJC_VALID_LIGHT;
        rt_mutex_release(tjc_data_mutex);
    }

    size += tjc_printf("main.t_light.txt=\"%d lx\"", display_lux);

    return size;
}
