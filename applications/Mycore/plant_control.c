#include "plant_control.h"

#include "BH1750_app.h"
#include "dht11_app.h"
#include "OLED.h"
#include "pump.h"
#include "solidwet.h"
#include "ws2812.h"
#include "tjc_screen.h"

#include <string.h>

#define PLANT_CONTROL_PERIOD_MS       100
#define PLANT_PUMP_ON_MS              3000
#define PLANT_PUMP_REST_MS            5000
#define PLANT_BREATH_MIN_LEVEL        8
#define PLANT_BREATH_STEP             4
#define PLANT_WATER_FLOW_HALF_WIDTH  10
#define PLANT_DUAL_FLOW_HALF_WIDTH   10
#define PLANT_LIGHT_LOW_LUX           300.0f
#define PLANT_TEMP_HIGH_C             35.0f
#define PLANT_TEMP_LOW_C              15.0f
#define PLANT_AMBIENT_MODE_COUNT      4
#define GROW_LIGHT_TARGET_LUX         500.0f
#define GROW_LIGHT_DEADBAND_LUX       30.0f
#define GROW_LIGHT_KP                 0.120f
#define GROW_LIGHT_KI                 0.020f
#define GROW_LIGHT_MIN_PERCENT        20U
#define GROW_LIGHT_MAX_PERCENT        100U
#define GROW_LIGHT_RAMP_PERCENT       5U
#define GROW_LIGHT_STABLE_HOLD_PERCENT 4U
#define GROW_LIGHT_BASE_R             255U
#define GROW_LIGHT_BASE_G             140U
#define GROW_LIGHT_BASE_B             190U

typedef enum
{
    PLANT_STATE_GOOD = 0,
    PLANT_STATE_NEED_WATER,
    PLANT_STATE_SEVERE_DRY,
    PLANT_STATE_TEMP_HIGH,
    PLANT_STATE_TEMP_LOW,
    PLANT_STATE_LIGHT_LOW,
    PLANT_STATE_WATERING
} plant_state_t;

typedef enum
{
    PLANT_GESTURE_NONE = 0,
    PLANT_GESTURE_UP,
    PLANT_GESTURE_DOWN,
    PLANT_GESTURE_LEFT,
    PLANT_GESTURE_RIGHT,
    PLANT_GESTURE_FORWARD,
    PLANT_GESTURE_BACKWARD,
    PLANT_GESTURE_CW,
    PLANT_GESTURE_ACW,
    PLANT_GESTURE_WAVE
} plant_gesture_t;
static rt_bool_t pump_running = RT_FALSE;
static rt_bool_t pump_resting = RT_FALSE;
static rt_tick_t pump_start_tick = 0;
static rt_tick_t pump_rest_tick = 0;
static uint8_t breath_level = PLANT_BREATH_MIN_LEVEL;
static int8_t breath_dir = 1;
static rt_bool_t flash_on = RT_FALSE;
static uint8_t flow_pos = 0;
static volatile plant_control_mode_t control_mode = PLANT_CONTROL_MODE_AUTO;
static volatile uint8_t ambient_mode = 0;
static uint8_t ambient_offset = 0;
static float grow_light_integral = 0.0f;
static rt_uint8_t grow_light_output_percent = 0;
static rt_uint32_t grow_light_last_sequence = 0;
static rt_tick_t grow_light_last_tick = 0;
static rt_bool_t pa7_color_valid = RT_FALSE;
static rt_uint8_t pa7_last_r = 0;
static rt_uint8_t pa7_last_g = 0;
static rt_uint8_t pa7_last_b = 0;
static volatile plant_gesture_t latest_gesture = PLANT_GESTURE_NONE;
static char oled_line_cache[4][17];
static rt_bool_t oled_status_ready = RT_FALSE;


void plant_control_set_gesture_name(const char *gesture_name)
{
    if (gesture_name == RT_NULL)
    {
        latest_gesture = PLANT_GESTURE_NONE;
    }
    else if (strcmp(gesture_name, "UP") == 0)
    {
        latest_gesture = PLANT_GESTURE_UP;
    }
    else if (strcmp(gesture_name, "DOWN") == 0)
    {
        latest_gesture = PLANT_GESTURE_DOWN;
    }
    else if (strcmp(gesture_name, "LEFT") == 0)
    {
        latest_gesture = PLANT_GESTURE_LEFT;
    }
    else if (strcmp(gesture_name, "RIGHT") == 0)
    {
        latest_gesture = PLANT_GESTURE_RIGHT;
    }
    else if (strcmp(gesture_name, "FORWARD") == 0 || strcmp(gesture_name, "LOCK") == 0)
    {
        latest_gesture = PLANT_GESTURE_FORWARD;
    }
    else if (strcmp(gesture_name, "BACKWARD") == 0 || strcmp(gesture_name, "UNLOCK") == 0)
    {
        latest_gesture = PLANT_GESTURE_BACKWARD;
    }
    else if (strcmp(gesture_name, "CW") == 0)
    {
        latest_gesture = PLANT_GESTURE_CW;
    }
    else if (strcmp(gesture_name, "ACW") == 0)
    {
        latest_gesture = PLANT_GESTURE_ACW;
    }
    else if (strcmp(gesture_name, "WAVE") == 0)
    {
        latest_gesture = PLANT_GESTURE_WAVE;
    }
}

static const char *gesture_text(void)
{
    switch (latest_gesture)
    {
    case PLANT_GESTURE_UP:
        return "UP";
    case PLANT_GESTURE_DOWN:
        return "DOWN";
    case PLANT_GESTURE_LEFT:
        return "LEFT";
    case PLANT_GESTURE_RIGHT:
        return "RIGHT";
    case PLANT_GESTURE_FORWARD:
        return "LOCK";
    case PLANT_GESTURE_BACKWARD:
        return "UNLOCK";
    case PLANT_GESTURE_CW:
        return "CW";
    case PLANT_GESTURE_ACW:
        return "ACW";
    case PLANT_GESTURE_WAVE:
        return "WAVE";
    case PLANT_GESTURE_NONE:
    default:
        return "NONE";
    }
}

static const char *ambient_mode_text(void)
{
    switch (ambient_mode)
    {
    case 0:
        return "RAINBRTH";
    case 1:
        return "BREATH";
    case 2:
        return "WARM";
    case 3:
    default:
        return "DUAL";
    }
}

static const char *state_text(plant_state_t state, rt_bool_t soil_valid)
{
    if (soil_valid == RT_FALSE)
    {
        return "CHECKING";
    }

    switch (state)
    {
    case PLANT_STATE_WATERING:
        return "WATERING";
    case PLANT_STATE_SEVERE_DRY:
        return "VERY DRY";
    case PLANT_STATE_NEED_WATER:
        return "DRY";
    case PLANT_STATE_TEMP_HIGH:
        return "HOT";
    case PLANT_STATE_TEMP_LOW:
        return "COLD";
    case PLANT_STATE_LIGHT_LOW:
        return "DARK";
    case PLANT_STATE_GOOD:
    default:
        return "OK";
    }
}

static const char *auto_action_text(plant_state_t state,
                                    rt_bool_t soil_valid,
                                    rt_bool_t light_valid)
{
    if (pump_is_on())
    {
        return "PUMP ON";
    }
    if (soil_valid == RT_FALSE)
    {
        return "CHECKING";
    }
    if (light_valid &&
            (state == PLANT_STATE_LIGHT_LOW || grow_light_output_percent > GROW_LIGHT_MIN_PERCENT))
    {
        return "LIGHT PI";
    }

    return "IDLE";
}

static int16_t oled_center_x(const char *text)
{
    size_t len = strlen(text);

    if (len >= 16U)
    {
        return 0;
    }

    return (int16_t)((128U - (rt_uint16_t)len * 8U) / 2U);
}

static void oled_render_line(rt_uint8_t line, const char *text, rt_bool_t centered)
{
    int16_t y = (int16_t)(line * 16U);
    int16_t x = centered ? oled_center_x(text) : 0;

    if (strcmp(oled_line_cache[line], text) == 0)
    {
        return;
    }

    OLED_ClearArea(0, y, 128, 16);
    if (text[0] != '\0')
    {
        OLED_ShowString(x, y, (char *)text, OLED_8X16);
    }
    OLED_UpdateArea(0, y, 128, 16);
    rt_snprintf(oled_line_cache[line], sizeof(oled_line_cache[line]), "%s", text);
}

static void oled_status_update(plant_state_t state,
                               rt_bool_t soil_valid,
                               rt_bool_t light_valid)
{
    char lines[4][17];

    if (oled_status_ready == RT_FALSE)
    {
        OLED_Init();
        OLED_Clear();
        OLED_Update();
        memset(oled_line_cache, 0, sizeof(oled_line_cache));
        oled_status_ready = RT_TRUE;
    }

    if (control_mode == PLANT_CONTROL_MODE_AMBIENT)
    {
        rt_snprintf(lines[0], sizeof(lines[0]), "AMBIENT");
        rt_snprintf(lines[1], sizeof(lines[1]), "GEST:%s", gesture_text());
        rt_snprintf(lines[2], sizeof(lines[2]), "MODE:%s", ambient_mode_text());
        lines[3][0] = '\0';
    }
    else
    {
        rt_snprintf(lines[0], sizeof(lines[0]), "AUTO MODE");
        rt_snprintf(lines[1], sizeof(lines[1]), "GEST:%s", gesture_text());
        rt_snprintf(lines[2], sizeof(lines[2]), "ACT:%s", auto_action_text(state, soil_valid, light_valid));
        rt_snprintf(lines[3], sizeof(lines[3]), "STATE:%s", state_text(state, soil_valid));
    }

    oled_render_line(0, lines[0], RT_TRUE);
    oled_render_line(1, lines[1], RT_FALSE);
    oled_render_line(2, lines[2], RT_FALSE);
    oled_render_line(3, lines[3], RT_FALSE);
}
static rt_bool_t tick_elapsed(rt_tick_t start, rt_uint32_t ms)
{
    return rt_tick_get() - start >= rt_tick_from_millisecond(ms);
}

static uint8_t brightness_to_level(rt_uint8_t percent)
{
    if (percent > 100)
    {
        percent = 100;
    }

    return (uint8_t)(((rt_uint16_t)percent * 255U) / 100U);
}

static uint8_t scale_u8(uint8_t value, uint8_t level)
{
    return (uint8_t)(((rt_uint16_t)value * level) / 255U);
}

static uint32_t scaled_color(uint8_t r, uint8_t g, uint8_t b, uint8_t level)
{
    return ws281x_color(scale_u8(r, level),
                        scale_u8(g, level),
                        scale_u8(b, level));
}

static float grow_light_clamp(float value, float minimum, float maximum)
{
    if (value < minimum)
    {
        return minimum;
    }
    if (value > maximum)
    {
        return maximum;
    }

    return value;
}

static void grow_light_set_rgb(rt_uint8_t r, rt_uint8_t g, rt_uint8_t b)
{
    if (pa7_color_valid && r == pa7_last_r && g == pa7_last_g && b == pa7_last_b)
    {
        return;
    }

    ws281x_pa7_set_all(r, g, b);
    pa7_last_r = r;
    pa7_last_g = g;
    pa7_last_b = b;
    pa7_color_valid = RT_TRUE;

    /* TIM3 CH2 DMA must finish before the CH1 status-light update. */
    rt_thread_mdelay(2);
}

static void grow_light_reset_pi(void)
{
    grow_light_integral = 0.0f;
    grow_light_output_percent = 0;
    grow_light_last_sequence = 0;
    grow_light_last_tick = 0;
}

static void grow_light_update(float lux, rt_bool_t valid, rt_uint32_t sequence)
{
    float error;
    float proportional;
    float output;
    float dt_seconds = 0.2f;
    rt_uint8_t desired_percent;
    rt_uint8_t percent_delta;
    rt_uint8_t level;
    rt_tick_t now;

    if (valid == RT_FALSE)
    {
        grow_light_reset_pi();
        grow_light_set_rgb(0, 0, 0);
        return;
    }

    if (sequence == 0 || sequence == grow_light_last_sequence)
    {
        return;
    }

    now = rt_tick_get();
    if (grow_light_last_tick != 0)
    {
        dt_seconds = (float)(now - grow_light_last_tick) / (float)RT_TICK_PER_SECOND;
        dt_seconds = grow_light_clamp(dt_seconds, 0.1f, 2.0f);
    }
    grow_light_last_tick = now;
    grow_light_last_sequence = sequence;

    error = GROW_LIGHT_TARGET_LUX - lux;
    if (error > -GROW_LIGHT_DEADBAND_LUX && error < GROW_LIGHT_DEADBAND_LUX)
    {
        error = 0.0f;
    }

    proportional = GROW_LIGHT_KP * error;
    output = proportional + grow_light_integral;

    if (!((output >= GROW_LIGHT_MAX_PERCENT && error > 0.0f) ||
            (output <= GROW_LIGHT_MIN_PERCENT && error < 0.0f)))
    {
        grow_light_integral += GROW_LIGHT_KI * error * dt_seconds;
        grow_light_integral = grow_light_clamp(grow_light_integral,
                                                0.0f,
                                                (float)GROW_LIGHT_MAX_PERCENT);
    }

    output = grow_light_clamp(proportional + grow_light_integral,
                              (float)GROW_LIGHT_MIN_PERCENT,
                              (float)GROW_LIGHT_MAX_PERCENT);
    desired_percent = (rt_uint8_t)(output + 0.5f);

    if (grow_light_output_percent < GROW_LIGHT_MIN_PERCENT)
    {
        grow_light_output_percent = GROW_LIGHT_MIN_PERCENT;
    }

    percent_delta = desired_percent > grow_light_output_percent ?
                    desired_percent - grow_light_output_percent :
                    grow_light_output_percent - desired_percent;
    if (percent_delta <= GROW_LIGHT_STABLE_HOLD_PERCENT)
    {
        desired_percent = grow_light_output_percent;
    }

    if (desired_percent > grow_light_output_percent + GROW_LIGHT_RAMP_PERCENT)
    {
        grow_light_output_percent += GROW_LIGHT_RAMP_PERCENT;
    }
    else if (grow_light_output_percent > desired_percent + GROW_LIGHT_RAMP_PERCENT)
    {
        grow_light_output_percent -= GROW_LIGHT_RAMP_PERCENT;
    }
    else
    {
        grow_light_output_percent = desired_percent;
    }

    level = brightness_to_level(grow_light_output_percent);
    grow_light_set_rgb(scale_u8(GROW_LIGHT_BASE_R, level),
                       scale_u8(GROW_LIGHT_BASE_G, level),
                       scale_u8(GROW_LIGHT_BASE_B, level));
}
static void stop_auto_outputs(void)
{
    pump_off();
    pump_running = RT_FALSE;
    pump_resting = RT_FALSE;
}

static void reset_effect_state(void)
{
    breath_level = PLANT_BREATH_MIN_LEVEL;
    breath_dir = 1;
    flash_on = RT_FALSE;
    flow_pos = 0;
    ambient_offset = 0;
}

void plant_control_enter_auto_mode(void)
{
    stop_auto_outputs();
    grow_light_reset_pi();
    reset_effect_state();
    control_mode = PLANT_CONTROL_MODE_AUTO;
    rt_kprintf("plant control: auto mode\r\n");
}

void plant_control_enter_ambient_mode(void)
{
    stop_auto_outputs();
    reset_effect_state();
    control_mode = PLANT_CONTROL_MODE_AMBIENT;
    rt_kprintf("plant control: ambient mode %d\r\n", ambient_mode);
}

void plant_control_ambient_next(void)
{
    ambient_mode = (uint8_t)((ambient_mode + 1U) % PLANT_AMBIENT_MODE_COUNT);
    reset_effect_state();
    rt_kprintf("plant control: ambient mode %d\r\n", ambient_mode);
}

void plant_control_ambient_prev(void)
{
    if (ambient_mode == 0)
    {
        ambient_mode = PLANT_AMBIENT_MODE_COUNT - 1U;
    }
    else
    {
        ambient_mode--;
    }

    reset_effect_state();
    rt_kprintf("plant control: ambient mode %d\r\n", ambient_mode);
}

rt_bool_t plant_control_is_ambient_mode(void)
{
    return control_mode == PLANT_CONTROL_MODE_AMBIENT ? RT_TRUE : RT_FALSE;
}

static void show_all(uint8_t r, uint8_t g, uint8_t b, uint8_t level)
{
    uint32_t color = scaled_color(r, g, b, level);

    for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
    {
        ws281x_setColor(i, color);
    }

    ws281x_show();
}

static uint32_t wheel_color(uint8_t pos, uint8_t level)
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

    return scaled_color(r, g, b, level);
}

static void show_breath(uint8_t r, uint8_t g, uint8_t b, uint8_t max_level)
{
    if (max_level == 0)
    {
        show_all(0, 0, 0, 0);
        return;
    }

    if (breath_level > max_level)
    {
        breath_level = max_level;
    }

    show_all(r, g, b, breath_level);

    if (breath_dir > 0)
    {
        if (breath_level + PLANT_BREATH_STEP >= max_level)
        {
            breath_level = max_level;
            breath_dir = -1;
        }
        else
        {
            breath_level += PLANT_BREATH_STEP;
        }
    }
    else
    {
        if (breath_level <= PLANT_BREATH_MIN_LEVEL + PLANT_BREATH_STEP)
        {
            breath_level = PLANT_BREATH_MIN_LEVEL;
            breath_dir = 1;
        }
        else
        {
            breath_level -= PLANT_BREATH_STEP;
        }
    }
}
static void show_blue_purple_breath(uint8_t max_level)
{
    if (max_level == 0)
    {
        show_all(0, 0, 0, 0);
        return;
    }

    if (breath_level > max_level)
    {
        breath_level = max_level;
    }

    for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
    {
        uint8_t mix = (uint8_t)(ambient_offset + i * (256U / WS281X_PIXEL_NUM));
        uint8_t r = (uint8_t)(((rt_uint16_t)180U * mix) / 255U);
        uint8_t g = (uint8_t)(((rt_uint16_t)80U * (255U - mix)) / 255U);

        ws281x_setColor(i, scaled_color(r, g, 255, breath_level));
    }

    ws281x_show();
    ambient_offset += 2U;

    if (breath_dir > 0)
    {
        if (breath_level + PLANT_BREATH_STEP >= max_level)
        {
            breath_level = max_level;
            breath_dir = -1;
        }
        else
        {
            breath_level += PLANT_BREATH_STEP;
        }
    }
    else
    {
        if (breath_level <= PLANT_BREATH_MIN_LEVEL + PLANT_BREATH_STEP)
        {
            breath_level = PLANT_BREATH_MIN_LEVEL;
            breath_dir = 1;
        }
        else
        {
            breath_level -= PLANT_BREATH_STEP;
        }
    }
}

static void show_flash(uint8_t r, uint8_t g, uint8_t b, uint8_t level)
{
    flash_on = flash_on == RT_FALSE ? RT_TRUE : RT_FALSE;

    if (flash_on)
    {
        show_all(r, g, b, level);
    }
    else
    {
        show_all(0, 0, 0, 0);
    }
}

static void show_water_flow(uint8_t level)
{
    uint32_t off = ws281x_color(0, 0, 0);

    for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
    {
        ws281x_setColor(i, off);
    }

    for (int8_t offset = -PLANT_WATER_FLOW_HALF_WIDTH;
            offset <= PLANT_WATER_FLOW_HALF_WIDTH;
            offset++)
    {
        int16_t pos = (int16_t)flow_pos + offset;
        uint8_t distance = (uint8_t)(offset < 0 ? -offset : offset);
        uint8_t segment_level = (uint8_t)(((rt_uint16_t)level *
                                           (PLANT_WATER_FLOW_HALF_WIDTH + 1U - distance)) /
                                          (PLANT_WATER_FLOW_HALF_WIDTH + 1U));

        while (pos < 0)
        {
            pos += WS281X_PIXEL_NUM;
        }
        while (pos >= WS281X_PIXEL_NUM)
        {
            pos -= WS281X_PIXEL_NUM;
        }

        ws281x_setColor((uint8_t)pos, scaled_color(255, 255, 255, segment_level));
    }

    ws281x_show();
    flow_pos = (uint8_t)((flow_pos + 1U) % WS281X_PIXEL_NUM);
}

static void show_dual_flow_segment(uint8_t center,
                                   uint8_t r,
                                   uint8_t g,
                                   uint8_t b,
                                   uint8_t level)
{
    for (int8_t offset = -PLANT_DUAL_FLOW_HALF_WIDTH;
            offset <= PLANT_DUAL_FLOW_HALF_WIDTH;
            offset++)
    {
        int16_t pos = (int16_t)center + offset;
        uint8_t distance = (uint8_t)(offset < 0 ? -offset : offset);
        uint8_t segment_level = (uint8_t)(((rt_uint16_t)level *
                                           (PLANT_DUAL_FLOW_HALF_WIDTH + 1U - distance)) /
                                          (PLANT_DUAL_FLOW_HALF_WIDTH + 1U));

        while (pos < 0)
        {
            pos += WS281X_PIXEL_NUM;
        }
        while (pos >= WS281X_PIXEL_NUM)
        {
            pos -= WS281X_PIXEL_NUM;
        }

        ws281x_setColor((uint8_t)pos, scaled_color(r, g, b, segment_level));
    }
}

static void show_dual_flow(uint8_t r1,
                           uint8_t g1,
                           uint8_t b1,
                           uint8_t r2,
                           uint8_t g2,
                           uint8_t b2,
                           uint8_t level)
{
    uint32_t off = ws281x_color(0, 0, 0);
    uint8_t opposite_pos = (uint8_t)((flow_pos + WS281X_PIXEL_NUM / 2U) % WS281X_PIXEL_NUM);

    for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
    {
        ws281x_setColor(i, off);
    }

    show_dual_flow_segment(flow_pos, r1, g1, b1, level);
    show_dual_flow_segment(opposite_pos, r2, g2, b2, level);

    ws281x_show();
    flow_pos = (uint8_t)((flow_pos + 1U) % WS281X_PIXEL_NUM);
}

static void show_rainbow_breath_flow(uint8_t max_level)
{
    uint8_t level;

    if (max_level == 0)
    {
        show_all(0, 0, 0, 0);
        return;
    }

    if (breath_level > max_level)
    {
        breath_level = max_level;
    }

    level = breath_level;
    for (uint8_t i = 0; i < WS281X_PIXEL_NUM; i++)
    {
        uint8_t pos = (uint8_t)(ambient_offset + i * (256U / WS281X_PIXEL_NUM));

        ws281x_setColor(i, wheel_color(pos, level));
    }

    ws281x_show();
    ambient_offset += 3U;

    if (breath_dir > 0)
    {
        if (breath_level + PLANT_BREATH_STEP >= max_level)
        {
            breath_level = max_level;
            breath_dir = -1;
        }
        else
        {
            breath_level += PLANT_BREATH_STEP;
        }
    }
    else
    {
        if (breath_level <= PLANT_BREATH_MIN_LEVEL + PLANT_BREATH_STEP)
        {
            breath_level = PLANT_BREATH_MIN_LEVEL;
            breath_dir = 1;
        }
        else
        {
            breath_level -= PLANT_BREATH_STEP;
        }
    }
}

static void show_ambient(uint8_t level)
{
    switch (ambient_mode)
    {
    case 0:
        show_rainbow_breath_flow(level);
        break;
    case 1:
        show_blue_purple_breath(level);
        break;
    case 2:
        show_breath(255, 120, 0, level);
        break;
    case 3:
    default:
        show_dual_flow(180, 0, 255, 0, 255, 180, level);
        break;
    }
}

static plant_state_t choose_state(float soil,
                                  rt_uint8_t target_soil,
                                  float temp,
                                  float light,
                                  rt_bool_t dht_valid,
                                  rt_bool_t light_valid)
{
    if (soil < (float)target_soil - 15.0f)
    {
        return PLANT_STATE_SEVERE_DRY;
    }
    else if (soil < (float)target_soil - 5.0f)
    {
        return PLANT_STATE_NEED_WATER;
    }
    else if (dht_valid && temp > PLANT_TEMP_HIGH_C)
    {
        return PLANT_STATE_TEMP_HIGH;
    }
    else if (dht_valid && temp < PLANT_TEMP_LOW_C)
    {
        return PLANT_STATE_TEMP_LOW;
    }
    else if (light_valid && light < PLANT_LIGHT_LOW_LUX)
    {
        return PLANT_STATE_LIGHT_LOW;
    }

    return PLANT_STATE_GOOD;
}

static void update_pump(float soil, rt_uint8_t target_soil, rt_bool_t soil_valid)
{
    if (soil_valid == RT_FALSE)
    {
        pump_off();
        pump_running = RT_FALSE;
        pump_resting = RT_FALSE;
        return;
    }

    if (pump_running)
    {
        if (soil >= target_soil || tick_elapsed(pump_start_tick, PLANT_PUMP_ON_MS))
        {
            pump_off();
            pump_running = RT_FALSE;
            pump_resting = RT_TRUE;
            pump_rest_tick = rt_tick_get();
        }
        return;
    }

    if (pump_resting)
    {
        if (soil >= target_soil)
        {
            pump_resting = RT_FALSE;
        }
        else if (tick_elapsed(pump_rest_tick, PLANT_PUMP_REST_MS))
        {
            pump_resting = RT_FALSE;
        }
        else
        {
            return;
        }
    }

    if (soil < (float)target_soil - 5.0f)
    {
        pump_on();
        pump_running = RT_TRUE;
        pump_start_tick = rt_tick_get();
    }
}

static void show_state(plant_state_t state, uint8_t level)
{
    switch (state)
    {
    case PLANT_STATE_WATERING:
        show_water_flow(level);
        break;
    case PLANT_STATE_SEVERE_DRY:
        show_flash(255, 0, 0, level);
        break;
    case PLANT_STATE_NEED_WATER:
        show_breath(0, 0, 255, level);
        break;
    case PLANT_STATE_LIGHT_LOW:
        show_breath(255, 200, 0, level);
        break;
    case PLANT_STATE_TEMP_HIGH:
        show_all(255, 80, 0, level);
        break;
    case PLANT_STATE_TEMP_LOW:
        show_all(0, 255, 255, level);
        break;
    case PLANT_STATE_GOOD:
    default:
        show_all(0, 255, 0, level);
        break;
    }
}

void plant_control_thread_entry(void *parameter)
{
    (void)parameter;

    pump_init();

    while (1)
    {
        float soil = 0.0f;
        float temp = 0.0f;
        float light = 0.0f;
        rt_uint32_t light_sequence = 0;
        rt_bool_t soil_valid = solidwet_get_percent(&soil);
        rt_bool_t dht_valid = dht11_app_get_latest(&temp, RT_NULL);
        rt_bool_t light_valid = light_get_latest_sample(&light, &light_sequence);
        rt_uint8_t target_soil = solidwet_get_target_percent();
        uint8_t level = brightness_to_level(tjc_get_target_led_percent());
        plant_state_t state;

        if (control_mode == PLANT_CONTROL_MODE_AMBIENT)
        {
            stop_auto_outputs();
            grow_light_set_rgb(139, 90, 43);
            oled_status_update(PLANT_STATE_GOOD, soil_valid, light_valid);
            show_ambient(level);
            rt_thread_mdelay(PLANT_CONTROL_PERIOD_MS);
            continue;
        }

        grow_light_update(light, light_valid, light_sequence);
        update_pump(soil, target_soil, soil_valid);

        if (pump_is_on())
        {
            state = PLANT_STATE_WATERING;
        }
        else if (soil_valid)
        {
            state = choose_state(soil, target_soil, temp, light, dht_valid, light_valid);
        }
        else
        {
            state = PLANT_STATE_GOOD;
        }

        oled_status_update(state, soil_valid, light_valid);


        show_state(state, level);
        rt_thread_mdelay(PLANT_CONTROL_PERIOD_MS);
    }
}
