#include "ws2812.h"
#include <rtthread.h>
#include <string.h>

#define GRB (3*8)

#define WS_TERO 30
#define WS_ONE  45

#define WS2812_RAINBOW_STEP         3
#define WS2812_REFRESH_MS           35
#define WS2812_SHOW_GAP_MS          2
#define WS2812_BREATH_MIN           8
#define WS2812_BREATH_MAX           180
#define WS2812_BREATH_STEP          4

/* pwm 占空值为uint16_t 保存，DMA传输时只要pixelBuffer是uint16_t 类型 */
uint16_t pixelBuffer[WS281X_PIXEL_NUM][GRB];
uint16_t pixelBuffer2[WS281X_PIXEL_NUM][GRB];

void ws281x_init(void)
{
  /* 初始化TIM3 pwm频率为800Khz */
  tim3_init();
}

HAL_StatusTypeDef ws281x_show(void)
{
  HAL_StatusTypeDef ret;

  ret = HAL_TIM_PWM_Start_DMA(&htim3, TIM_CHANNEL_1, (uint32_t *)pixelBuffer, WS281X_PIXEL_NUM * GRB);
  if (ret == HAL_BUSY)
  {
    HAL_TIM_PWM_Stop_DMA(&htim3, TIM_CHANNEL_1);
    HAL_TIM_PWM_Stop_DMA(&htim3, TIM_CHANNEL_2);
    ret = HAL_TIM_PWM_Start_DMA(&htim3, TIM_CHANNEL_1, (uint32_t *)pixelBuffer, WS281X_PIXEL_NUM * GRB);
  }

  return ret;
}

HAL_StatusTypeDef ws281x_pa7_show(void)
{
  HAL_StatusTypeDef ret;

  ret = HAL_TIM_PWM_Start_DMA(&htim3, TIM_CHANNEL_2, (uint32_t *)pixelBuffer2, WS281X_PIXEL_NUM * GRB);
  if (ret == HAL_BUSY)
  {
    HAL_TIM_PWM_Stop_DMA(&htim3, TIM_CHANNEL_1);
    HAL_TIM_PWM_Stop_DMA(&htim3, TIM_CHANNEL_2);
    ret = HAL_TIM_PWM_Start_DMA(&htim3, TIM_CHANNEL_2, (uint32_t *)pixelBuffer2, WS281X_PIXEL_NUM * GRB);
  }

  return ret;
}

uint32_t ws281x_color(uint8_t r, uint8_t g, uint8_t b)
{
  return (uint32_t)(g << 16 | r << 8 | b);
}

/* pixel num from 0 start */
void ws281x_setColor(uint16_t n, uint32_t color)
{
  if(n < WS281X_PIXEL_NUM)
  {
    for(uint8_t i = 0; i < GRB; ++i)
    {
      pixelBuffer[n][i] = ((color << i) & 0x800000) ? WS_ONE : WS_TERO;
    }
  }
}

void ws281x_pa7_setColor(uint16_t n, uint32_t color)
{
  if(n < WS281X_PIXEL_NUM)
  {
    for(uint8_t i = 0; i < GRB; ++i)
    {
      pixelBuffer2[n][i] = ((color << i) & 0x800000) ? WS_ONE : WS_TERO;
    }
  }
}

void ws281x_close(void)
{
  uint16_t* ptr = (uint16_t *)pixelBuffer; 
  for(uint16_t i = 0; i < WS281X_PIXEL_NUM * GRB; ++i)
  {
    *ptr++ = WS_TERO;
  }
  ws281x_show();
}

void ws281x_set_brightness_percent(uint8_t percent)
{
  uint8_t level;

  if (percent > 100)
  {
    percent = 100;
  }

  level = (uint8_t)(((uint16_t)percent * 255U) / 100U);

  for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
  {
    ws281x_setColor(i, ws281x_color(level, level, level));
  }

  ws281x_show();
}

void ws281x_pa7_close(void)
{
  uint16_t* ptr = (uint16_t *)pixelBuffer2;
  for(uint16_t i = 0; i < WS281X_PIXEL_NUM * GRB; ++i)
  {
    *ptr++ = WS_TERO;
  }
  ws281x_pa7_show();
}

void ws281x_pa7_set_all(uint8_t r, uint8_t g, uint8_t b)
{
  uint32_t color = ws281x_color(r, g, b);

  for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
  {
    ws281x_pa7_setColor(i, color);
  }

  ws281x_pa7_show();
}

static uint8_t ws281x_scale(uint8_t value, uint8_t brightness)
{
  return (uint8_t)(((uint16_t)value * brightness) / 255);
}

static uint32_t ws281x_wheel(uint8_t pos, uint8_t brightness)
{
  uint8_t r = 0;
  uint8_t g = 0;
  uint8_t b = 0;

  if (pos < 85)
  {
    r = 255 - pos * 3;
    g = pos * 3;
  }
  else if (pos < 170)
  {
    pos -= 85;
    g = 255 - pos * 3;
    b = pos * 3;
  }
  else
  {
    pos -= 170;
    r = pos * 3;
    b = 255 - pos * 3;
  }

  return ws281x_color(ws281x_scale(r, brightness),
                      ws281x_scale(g, brightness),
                      ws281x_scale(b, brightness));
}

static void ws281x_rainbow_breath_show(uint8_t offset, uint8_t brightness)
{
  for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
  {
    uint8_t color_pos = (uint8_t)(offset + i * (256 / WS281X_PIXEL_NUM));

    ws281x_setColor(i, ws281x_wheel(color_pos, brightness));
    ws281x_pa7_setColor(i, ws281x_wheel((uint8_t)(color_pos + 128U), brightness));
  }

  ws281x_show();
  rt_thread_mdelay(WS2812_SHOW_GAP_MS);
  ws281x_pa7_show();
}

static void ws281x_update_brightness(uint8_t *brightness, int8_t *direction)
{
  if (*direction > 0)
  {
    if (*brightness + WS2812_BREATH_STEP >= WS2812_BREATH_MAX)
    {
      *brightness = WS2812_BREATH_MAX;
      *direction = -1;
    }
    else
    {
      *brightness += WS2812_BREATH_STEP;
    }
  }
  else
  {
    if (*brightness <= WS2812_BREATH_MIN + WS2812_BREATH_STEP)
    {
      *brightness = WS2812_BREATH_MIN;
      *direction = 1;
    }
    else
    {
      *brightness -= WS2812_BREATH_STEP;
    }
  }
}

void ws281x_test(void)
{
  uint8_t rainbow_offset = 0;
  uint8_t breath_brightness = WS2812_BREATH_MIN;
  int8_t breath_direction = 1;

  while (1)
  {
    ws281x_rainbow_breath_show(rainbow_offset, breath_brightness);
    rainbow_offset += WS2812_RAINBOW_STEP;
    ws281x_update_brightness(&breath_brightness, &breath_direction);
    rt_thread_mdelay(WS2812_REFRESH_MS);
  }
}

/* PWM 传输完成回调，用于停止DMA */
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef* htim)
{
  if (htim->Instance == TIM3)
  {
    if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
    {
      __HAL_TIM_SetCompare(htim, TIM_CHANNEL_1, 0);
      HAL_TIM_PWM_Stop_DMA(htim, TIM_CHANNEL_1);
    }
    else if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_2)
    {
      __HAL_TIM_SetCompare(htim, TIM_CHANNEL_2, 0);
      HAL_TIM_PWM_Stop_DMA(htim, TIM_CHANNEL_2);
    }
  }
}
