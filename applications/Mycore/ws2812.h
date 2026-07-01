#ifndef __WS281X_H
#define __WS281X_H

#include "tim.h"

#define WS281X_PIXEL_NUM 100

void ws281x_init(void);
HAL_StatusTypeDef ws281x_show(void);
uint32_t ws281x_color(uint8_t r, uint8_t g, uint8_t b);
void ws281x_setColor(uint16_t n, uint32_t color);
void ws281x_close(void);
void ws281x_set_brightness_percent(uint8_t percent);

HAL_StatusTypeDef ws281x_pa7_show(void);
void ws281x_pa7_setColor(uint16_t n, uint32_t color);
void ws281x_pa7_close(void);
void ws281x_pa7_set_all(uint8_t r, uint8_t g, uint8_t b);

void ws281x_test(void);

#endif
