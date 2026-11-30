/**
  ******************************************************************************
  * @file    sx1278_spi.c
  * @brief   Hardware abstraction layer implementation for SX1278
  ******************************************************************************
  */

#include "sx1278_spi.h"

/* SysTick millisecond counter */
static volatile uint32_t s_msTicks = 0;

/* Callback pointer for DIO0 interrupt */
static SX1278_DIO0_Callback_t s_dio0Callback = 0;

/**
  * @brief  SysTick Handler: increments millisecond counter
  */
void SysTick_Handler(void)
{
    s_msTicks++;
}

/**
  * @brief  Initializes SysTick timer for 1ms interrupts
  */
void Delay_Init(void)
{
    /* Configure SysTick to trigger interrupt every 1ms */
    if (SysTick_Config(SystemCoreClock / 1000))
    {
        /* Capture error if configuration fails */
        while (1);
    }
}

/**
  * @brief  Blocking delay in milliseconds
  * @param  ms: number of milliseconds to delay
  */
void Delay_ms(uint32_t ms)
{
    uint32_t start = s_msTicks;
    while ((s_msTicks - start) < ms);
}

/**
  * @brief  Blocking delay in microseconds (busy-wait calibrated for 72MHz)
  * @param  us: number of microseconds to delay
  */
void Delay_us(uint32_t us)
{
    uint32_t count = us * (SystemCoreClock / 1000000) / 7;
    while (count--)
    {
        __NOP();
    }
}

/**
  * @brief  Initializes GPIOs, SPI1, and EXTI1 for SX1278
  */
void SX1278_HW_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    SPI_InitTypeDef  SPI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 1. Enable peripheral clocks */
    RCC_APB2PeriphClockCmd(SX1278_SPI_GPIO_CLK | SX1278_RESET_GPIO_CLK |
                           SX1278_SPI_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* 2. Configure NSS (PA4) as Output Push-Pull, default HIGH */
    GPIO_InitStructure.GPIO_Pin   = SX1278_NSS_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(SX1278_NSS_GPIO_PORT, &GPIO_InitStructure);
    SX1278_NSS_High();

    /* 3. Configure RESET (PB0) as Output Push-Pull, default HIGH */
    GPIO_InitStructure.GPIO_Pin   = SX1278_RESET_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(SX1278_RESET_GPIO_PORT, &GPIO_InitStructure);
    GPIO_SetBits(SX1278_RESET_GPIO_PORT, SX1278_RESET_PIN);

    /* 4. Configure SPI1 SCK (PA5) and MOSI (PA7) as Alternate Function Push-Pull */
    GPIO_InitStructure.GPIO_Pin   = SX1278_SCK_PIN | SX1278_MOSI_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(SX1278_SPI_GPIO_PORT, &GPIO_InitStructure);

    /* 5. Configure SPI1 MISO (PA6) as Input Floating */
    GPIO_InitStructure.GPIO_Pin   = SX1278_MISO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(SX1278_SPI_GPIO_PORT, &GPIO_InitStructure);

    /* 6. Configure DIO0 (PB1) as Input Pull-Down */
    GPIO_InitStructure.GPIO_Pin   = SX1278_DIO0_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPD;
    GPIO_Init(SX1278_DIO0_GPIO_PORT, &GPIO_InitStructure);

    /* 7. Configure SPI1 */
    SPI_InitStructure.SPI_Direction         = SPI_Direction_2Lines_FullDuplex;
    SPI_InitStructure.SPI_Mode              = SPI_Mode_Master;
    SPI_InitStructure.SPI_DataSize          = SPI_DataSize_8b;
    SPI_InitStructure.SPI_CPOL              = SPI_CPOL_Low;       /* Mode 0: CPOL=0 */
    SPI_InitStructure.SPI_CPHA              = SPI_CPHA_1Edge;     /* Mode 0: CPHA=0 */
    SPI_InitStructure.SPI_NSS               = SPI_NSS_Soft;
    SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_16; /* 72MHz / 16 = 4.5MHz */
    SPI_InitStructure.SPI_FirstBit          = SPI_FirstBit_MSB;
    SPI_InitStructure.SPI_CRCPolynomial     = 7;
    SPI_Init(SX1278_SPI, &SPI_InitStructure);
    SPI_Cmd(SX1278_SPI, ENABLE);

    /* 8. Configure EXTI1 for DIO0 (PB1) */
    GPIO_EXTILineConfig(SX1278_DIO0_PORT_SOURCE, SX1278_DIO0_PIN_SOURCE);

    EXTI->IMR  |= SX1278_DIO0_EXTI_LINE;   /* Enable interrupt on Line 1 */
    EXTI->EMR  &= ~SX1278_DIO0_EXTI_LINE;  /* Disable event on Line 1 */
    EXTI->RTSR |= SX1278_DIO0_EXTI_LINE;   /* Trigger on Rising edge */
    EXTI->FTSR &= ~SX1278_DIO0_EXTI_LINE;  /* Disable Falling edge */

    /* 9. Configure NVIC for EXTI1 */
    NVIC_InitStructure.NVIC_IRQChannel                   = SX1278_DIO0_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

/**
  * @brief  Hardware reset pulse for SX1278
  */
void SX1278_Reset(void)
{
    GPIO_ResetBits(SX1278_RESET_GPIO_PORT, SX1278_RESET_PIN);
    Delay_ms(5);
    GPIO_SetBits(SX1278_RESET_GPIO_PORT, SX1278_RESET_PIN);
    Delay_ms(10);
}

/**
  * @brief  Asserts NSS pin LOW (select slave)
  */
void SX1278_NSS_Low(void)
{
    GPIO_ResetBits(SX1278_NSS_GPIO_PORT, SX1278_NSS_PIN);
}

/**
  * @brief  De-asserts NSS pin HIGH (deselect slave)
  */
void SX1278_NSS_High(void)
{
    GPIO_SetBits(SX1278_NSS_GPIO_PORT, SX1278_NSS_PIN);
}

/**
  * @brief  Transfers a byte over SPI1 full-duplex
  * @param  data: Byte to send
  * @return Received byte
  */
uint8_t SX1278_SPI_Transfer(uint8_t data)
{
    uint32_t timeout = 100000;

    while (SPI_I2S_GetFlagStatus(SX1278_SPI, SPI_I2S_FLAG_TXE) == RESET)
    {
        if (--timeout == 0) return 0xFF;
    }

    SPI_I2S_SendData(SX1278_SPI, data);

    timeout = 100000;
    while (SPI_I2S_GetFlagStatus(SX1278_SPI, SPI_I2S_FLAG_RXNE) == RESET)
    {
        if (--timeout == 0) return 0xFF;
    }

    return (uint8_t)SPI_I2S_ReceiveData(SX1278_SPI);
}

/**
  * @brief  Writes single byte to a register
  */
void SX1278_WriteReg(uint8_t reg, uint8_t value)
{
    SX1278_NSS_Low();
    SX1278_SPI_Transfer(reg | 0x80); /* Bit 7 = 1 for write */
    SX1278_SPI_Transfer(value);
    SX1278_NSS_High();
}

/**
  * @brief  Reads single byte from a register
  */
uint8_t SX1278_ReadReg(uint8_t reg)
{
    uint8_t value;
    SX1278_NSS_Low();
    SX1278_SPI_Transfer(reg & 0x7F); /* Bit 7 = 0 for read */
    value = SX1278_SPI_Transfer(0x00);
    SX1278_NSS_High();
    return value;
}

/**
  * @brief  Writes multiple bytes into a register or FIFO
  */
void SX1278_WriteBurst(uint8_t reg, const uint8_t *buffer, uint8_t length)
{
    uint8_t i;
    SX1278_NSS_Low();
    SX1278_SPI_Transfer(reg | 0x80);
    for (i = 0; i < length; i++)
    {
        SX1278_SPI_Transfer(buffer[i]);
    }
    SX1278_NSS_High();
}

/**
  * @brief  Reads multiple bytes from a register or FIFO
  */
void SX1278_ReadBurst(uint8_t reg, uint8_t *buffer, uint8_t length)
{
    uint8_t i;
    SX1278_NSS_Low();
    SX1278_SPI_Transfer(reg & 0x7F);
    for (i = 0; i < length; i++)
    {
        buffer[i] = SX1278_SPI_Transfer(0x00);
    }
    SX1278_NSS_High();
}

/**
  * @brief  Reads logic level of DIO0 (PB1)
  * @return 1 if HIGH, 0 if LOW
  */
uint8_t SX1278_ReadDIO0(void)
{
    return (GPIO_ReadInputDataBit(SX1278_DIO0_GPIO_PORT, SX1278_DIO0_PIN) == Bit_SET) ? 1 : 0;
}

/**
  * @brief  Registers user callback for DIO0 interrupt
  */
void SX1278_SetDIO0_Callback(SX1278_DIO0_Callback_t callback)
{
    s_dio0Callback = callback;
}

/**
  * @brief  EXTI1 Interrupt Handler for DIO0 (PB1)
  */
void EXTI1_IRQHandler(void)
{
    if ((EXTI->PR & SX1278_DIO0_EXTI_LINE) != 0)
    {
        if (s_dio0Callback != 0)
        {
            s_dio0Callback();
        }
        EXTI->PR = SX1278_DIO0_EXTI_LINE; /* Clear pending flag by writing 1 */
    }
}
