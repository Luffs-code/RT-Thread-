#ifndef __PAJ7620U2_H
#define __PAJ7620U2_H

#include "paj7620u2_iic.h"
#include "OLED.h"

typedef enum
{
    BANK0 = 0,
    BANK1,
} bank_e;

#define PAJ7620_ID           (0x73 << 1)
#define PAJ_REGITER_BANK_SEL 0xEF
#define PAJ_BANK0            0x00
#define PAJ_BANK1            0x01

#define PAJ_SUSPEND_CMD            0x03
#define PAJ_SET_INT_FLAG1          0x41
#define PAJ_SET_INT_FLAG2          0x42
#define PAJ_GET_INT_FLAG1          0x43
#define PAJ_GET_INT_FLAG2          0x44
#define PAJ_GET_STATE              0x45
#define PAJ_SET_HIGH_THRESHOLD     0x69
#define PAJ_SET_LOW_THRESEHOLD     0x6A
#define PAJ_GET_APPROACH_STATE     0x6B
#define PAJ_GET_GESTURE_DATA       0x6C
#define PAJ_GET_OBJECT_BRIGHTNESS  0xB0
#define PAJ_GET_OBJECT_SIZE_1      0xB1
#define PAJ_GET_OBJECT_SIZE_2      0xB2

#define PAJ_SET_PS_GAIN         0x44
#define PAJ_SET_IDLE_S1_STEP_0  0x67
#define PAJ_SET_IDLE_S1_STEP_1  0x68
#define PAJ_SET_IDLE_S2_STEP_0  0x69
#define PAJ_SET_IDLE_S2_STEP_1  0x6A
#define PAJ_SET_OP_TO_S1_STEP_0 0x6B
#define PAJ_SET_OP_TO_S1_STEP_1 0x6C
#define PAJ_SET_S1_TO_S2_STEP_0 0x6D
#define PAJ_SET_S1_TO_S2_STEP_1 0x6E
#define PAJ_OPERATION_ENABLE    0x72

#define BIT(x) (1 << (x))

#define GES_UP              BIT(0)
#define GES_DOWM            BIT(1)
#define GES_LEFT            BIT(2)
#define GES_RIGHT           BIT(3)
#define GES_FORWARD         BIT(4)
#define GES_BACKWARD        BIT(5)
#define GES_CLOCKWISE       BIT(6)
#define GES_COUNT_CLOCKWISE BIT(7)
#define GES_WAVE            BIT(8)

uint8_t paj7620u2_init(void);
void Gesture_test(void);
void paj7620u2_sensor_test(void);
void gesture_app_init(void);

/* 线程入口，供 thread_manager 创建 */
void gesture_thread_entry(void *parameter);

#endif
