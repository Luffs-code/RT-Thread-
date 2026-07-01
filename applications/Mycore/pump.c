#include "pump.h"
#include <rtdevice.h>
#include <board.h>
#include <drv_common.h>

#define PUMP_CTRL_PIN          GET_PIN(B, 1)
#define PUMP_ACTIVE_LEVEL      PIN_HIGH
#define PUMP_INACTIVE_LEVEL    PIN_LOW


static rt_bool_t pump_inited = RT_FALSE;
static rt_bool_t pump_state = RT_FALSE;

rt_err_t pump_init(void)
{
    rt_pin_mode(PUMP_CTRL_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(PUMP_CTRL_PIN, PUMP_INACTIVE_LEVEL);
    pump_state = RT_FALSE;
    pump_inited = RT_TRUE;

    return RT_EOK;
}

void pump_on(void)
{
    if (!pump_inited)
    {
        pump_init();
    }

    rt_pin_write(PUMP_CTRL_PIN, PUMP_ACTIVE_LEVEL);
    pump_state = RT_TRUE;
}

void pump_off(void)
{
    if (!pump_inited)
    {
        pump_init();
    }

    rt_pin_write(PUMP_CTRL_PIN, PUMP_INACTIVE_LEVEL);
    pump_state = RT_FALSE;
}

void pump_set(rt_bool_t on)
{
    if (on)
    {
        pump_on();
    }
    else
    {
        pump_off();
    }
}

rt_bool_t pump_is_on(void)
{
    return pump_state;
}

void pump_test(rt_uint32_t on_ms, rt_uint32_t off_ms, rt_uint8_t times)
{
    rt_uint8_t i;

    if (on_ms == 0)
    {
        on_ms = 500;
    }

    if (off_ms == 0)
    {
        off_ms = 500;
    }

    for (i = 0; i < times; i++)
    {
        pump_on();
        rt_thread_mdelay(on_ms);
        pump_off();
        rt_thread_mdelay(off_ms);
    }
}
