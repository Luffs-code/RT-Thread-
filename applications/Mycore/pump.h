#ifndef __PUMP_H__
#define __PUMP_H__

#include <rtthread.h>

#ifdef __cplusplus
extern "C" {
#endif

rt_err_t pump_init(void);
void pump_on(void);
void pump_off(void);
void pump_set(rt_bool_t on);
rt_bool_t pump_is_on(void);
void pump_test(rt_uint32_t on_ms, rt_uint32_t off_ms, rt_uint8_t times);

#ifdef __cplusplus
}
#endif

#endif
