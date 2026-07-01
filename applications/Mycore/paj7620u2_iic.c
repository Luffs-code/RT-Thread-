#include "paj7620u2_iic.h"
#include "paj7620u2.h"

void GS_i2c_init(void)
{
    rt_pin_mode(GS_IIC_SCL_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(GS_IIC_SDA_PIN, PIN_MODE_OUTPUT);
    GS_IIC_SCL(1);
    GS_IIC_SDA(1);
}

static void GS_IIC_Start(void)
{
    GS_SDA_OUT();
    GS_IIC_SDA(1);
    GS_IIC_SCL(1);
    rt_hw_us_delay(4);
    GS_IIC_SDA(0);
    rt_hw_us_delay(4);
    GS_IIC_SCL(0);
}

static void GS_IIC_Stop(void)
{
    GS_SDA_OUT();
    GS_IIC_SCL(0);
    GS_IIC_SDA(0);
    rt_hw_us_delay(4);
    GS_IIC_SCL(1);
    GS_IIC_SDA(1);
    rt_hw_us_delay(4);
}

static uint8_t GS_IIC_Wait_Ack(void)
{
    uint8_t ucErrTime = 0;

    GS_SDA_IN();
    GS_IIC_SDA(1);
    rt_hw_us_delay(3);
    GS_IIC_SCL(1);
    rt_hw_us_delay(3);

    while (GS_READ_SDA)
    {
        ucErrTime++;
        if (ucErrTime > 250)
        {
            GS_IIC_Stop();
            return 1;
        }
    }

    GS_IIC_SCL(0);
    return 0;
}

static void GS_IIC_Ack(void)
{
    GS_IIC_SCL(0);
    GS_SDA_OUT();
    GS_IIC_SDA(0);
    rt_hw_us_delay(3);
    GS_IIC_SCL(1);
    rt_hw_us_delay(3);
    GS_IIC_SCL(0);
}

static void GS_IIC_NAck(void)
{
    GS_IIC_SCL(0);
    GS_SDA_OUT();
    GS_IIC_SDA(1);
    rt_hw_us_delay(2);
    GS_IIC_SCL(1);
    rt_hw_us_delay(2);
    GS_IIC_SCL(0);
}

static void GS_IIC_Send_Byte(uint8_t txd)
{
    uint8_t t;

    GS_SDA_OUT();
    GS_IIC_SCL(0);

    for (t = 0; t < 8; t++)
    {
        GS_IIC_SDA((txd & 0x80) ? 1 : 0);
        txd <<= 1;
        rt_hw_us_delay(5);
        GS_IIC_SCL(1);
        rt_hw_us_delay(5);
        GS_IIC_SCL(0);
        rt_hw_us_delay(5);
    }
}

static uint8_t GS_IIC_Read_Byte(uint8_t ack)
{
    uint8_t i;
    uint8_t receive = 0;

    GS_SDA_IN();
    for (i = 0; i < 8; i++)
    {
        GS_IIC_SCL(0);
        rt_hw_us_delay(4);
        GS_IIC_SCL(1);
        receive <<= 1;
        if (GS_READ_SDA)
        {
            receive++;
        }
        rt_hw_us_delay(4);
    }

    if (!ack)
    {
        GS_IIC_NAck();
    }
    else
    {
        GS_IIC_Ack();
    }

    return receive;
}

uint8_t GS_Write_Byte(uint8_t REG_Address, uint8_t REG_data)
{
    GS_IIC_Start();
    GS_IIC_Send_Byte(PAJ7620_ID);
    if (GS_IIC_Wait_Ack())
    {
        GS_IIC_Stop();
        return 1;
    }

    GS_IIC_Send_Byte(REG_Address);
    GS_IIC_Wait_Ack();
    GS_IIC_Send_Byte(REG_data);
    GS_IIC_Wait_Ack();
    GS_IIC_Stop();

    return 0;
}

uint8_t GS_Read_Byte(uint8_t REG_Address)
{
    uint8_t REG_data;

    GS_IIC_Start();
    GS_IIC_Send_Byte(PAJ7620_ID);
    if (GS_IIC_Wait_Ack())
    {
        GS_IIC_Stop();
        return 0;
    }

    GS_IIC_Send_Byte(REG_Address);
    GS_IIC_Wait_Ack();
    GS_IIC_Start();
    GS_IIC_Send_Byte(PAJ7620_ID | 0x01);
    GS_IIC_Wait_Ack();
    REG_data = GS_IIC_Read_Byte(0);
    GS_IIC_Stop();

    return REG_data;
}

uint8_t GS_Read_nByte(uint8_t REG_Address, uint16_t len, uint8_t *buf)
{
    GS_IIC_Start();
    GS_IIC_Send_Byte(PAJ7620_ID);
    if (GS_IIC_Wait_Ack())
    {
        GS_IIC_Stop();
        return 1;
    }

    GS_IIC_Send_Byte(REG_Address);
    GS_IIC_Wait_Ack();
    GS_IIC_Start();
    GS_IIC_Send_Byte(PAJ7620_ID | 0x01);
    GS_IIC_Wait_Ack();

    while (len)
    {
        *buf = GS_IIC_Read_Byte(len == 1 ? 0 : 1);
        buf++;
        len--;
    }

    GS_IIC_Stop();
    return 0;
}

void GS_WakeUp(void)
{
    GS_IIC_Start();
    GS_IIC_Send_Byte(PAJ7620_ID);
    GS_IIC_Stop();
}
