#ifndef APPLICATIONS_MYCORE_PLANT_CONTROL_H_
#define APPLICATIONS_MYCORE_PLANT_CONTROL_H_

#include <rtthread.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    PLANT_CONTROL_MODE_AUTO = 0,
    PLANT_CONTROL_MODE_AMBIENT
} plant_control_mode_t;

void plant_control_thread_entry(void *parameter);
void plant_control_enter_auto_mode(void);
void plant_control_enter_ambient_mode(void);
void plant_control_ambient_next(void);
void plant_control_ambient_prev(void);
rt_bool_t plant_control_is_ambient_mode(void);
void plant_control_set_gesture_name(const char *gesture_name);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATIONS_MYCORE_PLANT_CONTROL_H_ */
