#include "paj7620u2.h"
#include "paj7620u2_cfg.h"

#include "plant_control.h"
#include "tjc_screen.h"
#include <rtthread.h>
#include <stdint.h>
#include <rtdbg.h>

#define GESTURE_THREAD_STACK_SIZE 2048
#define GESTURE_THREAD_PRIORITY   25
#define GESTURE_THREAD_TIMESLICE  10
#define GESTURE_ACTION_COOLDOWN_MS 900
#define GESTURE_POLL_INTERVAL_MS 20
#define GESTURE_FLUSH_READS 3

static rt_thread_t gesture_tid = RT_NULL;

void paj7620u2_selectBank(bank_e bank)
{
    switch(bank)
    {
        case BANK0:
            GS_Write_Byte(PAJ_REGITER_BANK_SEL, PAJ_BANK0);
            break;
        case BANK1:
            GS_Write_Byte(PAJ_REGITER_BANK_SEL, PAJ_BANK1);
            break;
        default:
            break;
    }
}

uint8_t paj7620u2_wakeup(void)
{
    uint8_t data;

    GS_WakeUp();
    rt_thread_mdelay(5);
    GS_WakeUp();
    rt_thread_mdelay(5);

    paj7620u2_selectBank(BANK0);
    data = GS_Read_Byte(0x00);
    if(data != 0x20)
    {
        return 0;
    }

    return 1;
}


static void gesture_flush_pending(void)
{
    uint8_t i;
    uint8_t data[2];

    for (i = 0; i < GESTURE_FLUSH_READS; i++)
    {
        GS_Read_nByte(PAJ_GET_INT_FLAG1, 2, &data[0]);
        rt_thread_mdelay(GESTURE_POLL_INTERVAL_MS);
    }
}
uint8_t paj7620u2_init(void)
{
    uint8_t i;
    uint8_t status;

    GS_i2c_init();
    status = paj7620u2_wakeup();
    if(!status)
    {
        return 0;
    }

    paj7620u2_selectBank(BANK0);
    for(i = 0; i < INIT_SIZE; i++)
    {
        GS_Write_Byte(init_Array[i][0], init_Array[i][1]);
    }
    paj7620u2_selectBank(BANK0);

    return 1;
}

void Gesture_test(void)
{
    uint8_t i;
    uint8_t status;
    uint8_t data[2] = {0x00};
    uint16_t gesture_data;
    const char *gesture_name;
    rt_bool_t gesture_locked = RT_FALSE;

    paj7620u2_selectBank(BANK0);
    for(i = 0; i < GESTURE_SIZE; i++)
    {
        GS_Write_Byte(gesture_arry[i][0], gesture_arry[i][1]);
    }
    paj7620u2_selectBank(BANK0);

    while(1)
    {
        status = GS_Read_nByte(PAJ_GET_INT_FLAG1, 2, &data[0]);
        if(!status)
        {
            gesture_data = ((uint16_t)data[1] << 8) | data[0];
            if(gesture_data)
            {
                gesture_name = RT_NULL;

                if (gesture_locked && gesture_data != GES_BACKWARD)
                {
                    rt_kprintf("gesture locked, ignore 0x%04x\r\n", gesture_data);
                }
                else
                {
                    switch(gesture_data)
                    {
                        case GES_UP:
                            gesture_name = "UP";
                            plant_control_enter_ambient_mode();
                            break;
                        case GES_DOWM:
                            gesture_name = "DOWN";
                            plant_control_enter_auto_mode();
                            break;
                        case GES_LEFT:
                            gesture_name = "LEFT";
                            if (plant_control_is_ambient_mode())
                            {
                                plant_control_ambient_prev();
                            }
                            else
                            {
                                tjc_page_prev();
                            }
                            break;
                        case GES_RIGHT:
                            gesture_name = "RIGHT";
                            if (plant_control_is_ambient_mode())
                            {
                                plant_control_ambient_next();
                            }
                            else
                            {
                                tjc_page_next();
                            }
                            break;
                        case GES_FORWARD:
                            gesture_name = "LOCK";
                            gesture_locked = RT_TRUE;
                            break;
                        case GES_BACKWARD:
                            gesture_name = "UNLOCK";
                            gesture_locked = RT_FALSE;
                            break;
                        case GES_CLOCKWISE:
                            gesture_name = "CW";
                            break;
                        case GES_COUNT_CLOCKWISE:
                            gesture_name = "ACW";
                            break;
                        case GES_WAVE:
                            gesture_name = "WAVE";
                            break;
                        default:
                            break;
                    }
                }

                if(gesture_name != RT_NULL)
                {
                    plant_control_set_gesture_name(gesture_name);
                    rt_kprintf("%s\r\n", gesture_name);

                    if (gesture_data == GES_LEFT ||
                            gesture_data == GES_RIGHT ||
                            gesture_data == GES_UP ||
                            gesture_data == GES_DOWM ||
                            gesture_data == GES_FORWARD ||
                            gesture_data == GES_BACKWARD)
                    {
                        rt_thread_mdelay(GESTURE_ACTION_COOLDOWN_MS);
                        gesture_flush_pending();
                    }
                }
            }
        }

        rt_thread_mdelay(GESTURE_POLL_INTERVAL_MS);
    }
}


/* 手势线程 */
void gesture_thread_entry(void *parameter)
{
    (void)parameter;

    /* PAJ7620初始化 */
    if (!paj7620u2_init())
    {

        LOG_E("PAJ7620 init failed");

        return;
    }

    LOG_I("PAJ7620 init success");

    /* 进入手势检测 */
    Gesture_test();
}

/* 应用初始化 (线程由 thread_manager 创建) */
void gesture_app_init(void)
{
    LOG_I("gesture app registered (thread creation moved to thread_manager)");
}
