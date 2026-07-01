#ifndef __PAJ7620U2_IIC_H
#define __PAJ7620U2_IIC_H

#include <rtdevice.h>
#include <rtthread.h>
#include "board.h"

#define GS_IIC_SCL_PIN        GET_PIN(B, 10)
#define GS_IIC_SDA_PIN        GET_PIN(B, 11)

#define GS_SDA_IN()  rt_pin_mode(GS_IIC_SDA_PIN, PIN_MODE_INPUT_PULLUP)
#define GS_SDA_OUT() rt_pin_mode(GS_IIC_SDA_PIN, PIN_MODE_OUTPUT)

#define GS_IIC_SCL(n) rt_pin_write(GS_IIC_SCL_PIN, (n) ? PIN_HIGH : PIN_LOW)
#define GS_IIC_SDA(n) rt_pin_write(GS_IIC_SDA_PIN, (n) ? PIN_HIGH : PIN_LOW)
#define GS_READ_SDA   rt_pin_read(GS_IIC_SDA_PIN)

uint8_t GS_Write_Byte(uint8_t REG_Address, uint8_t REG_data);
uint8_t GS_Read_Byte(uint8_t REG_Address);
uint8_t GS_Read_nByte(uint8_t REG_Address, uint16_t len, uint8_t *buf);
void GS_i2c_init(void);
void GS_WakeUp(void);

#endif
